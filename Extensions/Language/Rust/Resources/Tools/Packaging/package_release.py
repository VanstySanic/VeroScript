# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build Cargo distributions and test a relocated, offline Rust SDK."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import tomllib

SOURCE = Path(__file__).resolve().parents[3]
REPO = SOURCE.parents[2]
sys.path.insert(0, str(REPO / 'Resources/Tools/Packaging'))
from veroscript_business_release import guard_tree, verify_business_inventory
from veroscript_release import archive_entries, archive_tree, digest, host_target, source_native_version

CRATES = {'VeroScriptRust': 'veroscript', 'VeroScriptRustSys': 'veroscript-sys',
	'VeroScriptRustTools': 'veroscript-rust-tools'}


def unpack(archive: Path, destination: Path, enclosing: str) -> Path:
	for name, (data, mode) in archive_entries(archive).items():
		if not name.startswith(enclosing + '/'):
			raise ValueError(f'Missing canonical enclosing directory in {archive.name}: {name}')
		path = destination / name
		path.parent.mkdir(parents=True, exist_ok=True)
		path.write_bytes(data)
		path.chmod(0o755 if mode & 0o111 else 0o644)
	return destination / enclosing


def release_input(directory: Path, destination: Path, business: str, role: str, version: str, target: str) -> Path:
	manifest = verify_business_inventory(directory)
	if (manifest['business'], manifest['version'], manifest['target'], manifest['nativeVersion']) != (business, version, target, version):
		raise ValueError(f'Expected matching {business} {version} {target}: {directory}')
	items = [item for item in manifest['artifacts'] if item['role'] == role]
	if len(items) != 1:
		raise ValueError(f'Expected one published {business} {role} artifact')
	file = directory / items[0]['path']
	return unpack(file, destination, file.name.removesuffix('.tar.gz').removesuffix('.zip'))


def copy_workspace(destination: Path) -> None:
	for filename in ('Cargo.toml', 'Cargo.lock', 'CMakeLists.txt'):
		shutil.copy2(SOURCE / filename, destination / filename)
	shutil.copy2(REPO / 'LICENSE', destination / 'LICENSE')
	for directory in CRATES:
		crate = SOURCE / directory
		guard_tree(crate)
		output = destination / directory
		output.mkdir()
		for filename in ('Cargo.toml', 'LICENSE', 'build.rs'):
			if filename != 'build.rs' or (crate / filename).is_file():
				shutil.copy2(crate / filename, output / filename)
		shutil.copytree(crate / 'src', output / 'src')
	aot = SOURCE / 'VeroScriptRustAot'
	guard_tree(aot)
	shutil.copytree(aot, destination / aot.name)


def inspect_crate(archive: Path, crate: str, version: str, root: Path) -> Path:
	directory = f'{crate}-{version}'
	with tarfile.open(archive, 'r:gz') as package:
		for name in ('Cargo.toml', 'Cargo.toml.orig', 'LICENSE'):
			if not package.getmember(directory + '/' + name).isfile():
				raise ValueError(f'Invalid Cargo archive member: {archive.name}/{name}')
		manifest = tomllib.loads(package.extractfile(directory + '/Cargo.toml').read().decode('utf-8'))
		if (manifest['package']['name'], manifest['package']['version']) != (crate, version):
			raise ValueError(f'Cargo archive name/version mismatch: {archive.name}')
		package.extractall(root, filter='data')
	return root / directory


def check_installation(cargo: Path, sdk: Path, crates: dict[str, Path], work: Path, interop: Path, runtime: Path,
					   target: str, jobs: str) -> None:
	win = target.startswith('win-')
	mac = target.startswith('macos-')
	suffix = '.exe' if win else ''
	loader = 'PATH' if win else 'DYLD_LIBRARY_PATH' if mac else 'LD_LIBRARY_PATH'
	env = os.environ.copy()
	for key in ('VEROSCRIPT_INTEROP_STATIC_ARCHIVE', 'CARGO_BUILD_TARGET', 'VEROSCRIPT_TEST_JIT_BACKEND'):
		env.pop(key, None)
	env.update(CARGO_HOME=str(work / 'empty-cargo-home'), CARGO_TARGET_DIR=str(work / 'consumer-target'),
		CARGO=str(cargo), RUSTC=str(cargo.with_name('rustc' + suffix)), VEROSCRIPT_INTEROP_LIB_DIR=str(interop / 'lib'),
		VEROSCRIPT_INTEROP_LINK_KIND='dylib', VEROSCRIPT_STDLIB_DIR=str(runtime / 'stdlib'),
		VEROSCRIPT_RUST_TEST_CLI=str(runtime / ('veroscript' + suffix)))
	if win:
		env['PATH'] = os.pathsep.join([str(interop / 'bin'), str(cargo.parent), env.get('PATH', '')])
	else:
		env['PATH'] = os.pathsep.join([str(cargo.parent), env.get('PATH', '')])
		env[loader] = str(interop / 'lib')
	for directory in CRATES:
		for name in ('examples', 'tests'):
			fixtures = SOURCE / directory / name
			if fixtures.is_dir():
				shutil.copytree(fixtures, sdk / directory / name)
	subprocess.run([cargo, 'test', '--offline', '--locked', '--release', '--workspace', '--all-targets', '--jobs', jobs],
		cwd=sdk, env=env, check=True)
	installed = work / 'installed-tools'
	subprocess.run([cargo, '--config', sdk / '.cargo/config.toml', 'install', '--offline', '--locked', '--jobs', jobs, '--root', installed,
		'--path', crates['veroscript-rust-tools']], cwd=sdk, env=env, check=True)
	tool = installed / 'bin' / ('veroscript-rust' + suffix)
	version = tomllib.loads((sdk / 'Cargo.toml').read_text(encoding='utf-8'))['workspace']['package']['version']
	if subprocess.check_output([tool, '--version'], cwd=sdk, env=env, text=True).strip() != f'veroscript-rust {version}':
		raise ValueError('Installed Rust source tool version differs from the SDK')
	consumer = work / 'downstream-consumer'
	(consumer / 'src').mkdir(parents=True)
	(consumer / 'Cargo.toml').write_text(f'''[package]
name = "veroscript-installed-consumer"
version = "0.1.0"
edition = "2024"

[dependencies]
veroscript = {{ path = {json.dumps(crates['veroscript'].as_posix())} }}

[patch.crates-io]
veroscript-sys = {{ path = {json.dumps(crates['veroscript-sys'].as_posix())} }}
''', encoding='utf-8')
	shutil.copy2(SOURCE / 'VeroScriptRust/examples/embed.rs', consumer / 'src/main.rs')
	answer = subprocess.check_output([cargo, 'run', '--offline', '--quiet', '--release', '--jobs', jobs],
		cwd=consumer, env=env, text=True)
	if answer.strip() != '42':
		raise ValueError('The external Cargo application did not run the installed SDK')


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--interop', required=True, type=Path, help='Published Interop business version directory')
	parser.add_argument('--runtime', required=True, type=Path, help='Matching published Runtime business version directory')
	parser.add_argument('--out-root', required=True, type=Path, help='Dedicated artifact staging directory')
	parser.add_argument('--cargo', default='cargo')
	parser.add_argument('--offline', action='store_true', help='Use the local cache when creating Cargo packages and vendoring crates')
	parser.add_argument('--jobs', type=int, default=1)
	args = parser.parse_args()
	if args.jobs < 1:
		parser.error('--jobs must be positive')
	cargo = Path(shutil.which(args.cargo) or args.cargo).resolve(strict=True)
	target = host_target()
	version = source_native_version(REPO)
	stem = f'VeroScriptRustSDK-{version}-any'
	archive_name = stem + '.zip'
	output = args.out_root.absolute()
	guard_tree(output)
	if any((parent / 'release-index.json').exists() for parent in (output, *output.parents)):
		raise ValueError('Use a separate staging directory for the Rust artifacts')
	output.mkdir(parents=True, exist_ok=True)
	crate_names = {f'{crate}-{version}.crate' for crate in CRATES.values()}
	for name in (archive_name, *sorted(crate_names)):
		if (output / name).exists():
			raise FileExistsError(output / name)
	with tempfile.TemporaryDirectory(prefix='rust-release-', dir=output.parent, ignore_cleanup_errors=True) as directory:
		work = Path(directory)
		workspace = work / stem
		workspace.mkdir()
		copy_workspace(workspace)
		if tomllib.loads((workspace / 'Cargo.toml').read_text(encoding='utf-8'))['workspace']['package']['version'] != version:
			raise ValueError('The Rust workspace version differs from the release')
		cargo_target = work / 'cargo-output'
		env = os.environ.copy()
		env.update(CARGO_TARGET_DIR=str(cargo_target), CARGO=str(cargo),
			RUSTC=str(cargo.with_name('rustc' + cargo.suffix)))
		offline = ['--offline'] if args.offline else []
		subprocess.run([cargo, 'package', '--workspace', '--locked', '--no-verify', *offline], cwd=workspace, env=env, check=True)
		packages = cargo_target / 'package'
		if {file.name for file in packages.glob('*.crate')} != crate_names:
			raise ValueError('Cargo emitted a different package inventory')
		crate_root = work / 'crate-consumer'
		crate_root.mkdir()
		crates = {crate: inspect_crate(packages / f'{crate}-{version}.crate', crate, version, crate_root) for crate in CRATES.values()}
		config = subprocess.check_output([cargo, 'vendor', '--locked', *offline, 'vendor'], cwd=workspace, env=env)
		(workspace / '.cargo').mkdir()
		(workspace / '.cargo/config.toml').write_bytes(config)
		candidate = work / archive_name
		archive_tree(workspace, candidate)
		sdk = unpack(candidate, work / 'sdk-consumer', stem)
		interop = release_input(args.interop, work, 'Interop', 'sdks', version, target)
		runtime = release_input(args.runtime, work, 'Runtime', 'archives', version, target)
		check_installation(cargo, sdk, crates, work, interop, runtime, target, str(args.jobs))
		files = [candidate, *[packages / name for name in sorted(crate_names)]]
		for artifact in files:
			(output / artifact.name).hardlink_to(artifact)
	print(json.dumps({'version': version, 'consumerTarget': target,
		'artifacts': {name: digest(output / name) for name in [archive_name, *sorted(crate_names)]}}))


if __name__ == '__main__':
	main()
