# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build and verify a Lua SDK archive against the published native SDK."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

SOURCE = Path(__file__).resolve().parents[3]
REPO = SOURCE.parents[2]
sys.path.insert(0, str(REPO / 'Resources/Tools/Packaging'))
from veroscript_business_release import guard_tree, verify_business_inventory
from veroscript_products import NATIVE_TARGETS
from veroscript_release import archive_entries, archive_tree, binary_prefix, digest, host_target, native_identity, source_native_version

LUA_SOURCE_SHA256 = '2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6'


def unpack(archive: Path, destination: Path, enclosing: str) -> Path:
	for name, (data, mode) in archive_entries(archive).items():
		if not name.startswith(enclosing + '/'):
			raise ValueError(f'Missing canonical enclosing directory in {archive.name}: {name}')
		path = destination / name
		path.parent.mkdir(parents=True, exist_ok=True)
		path.write_bytes(data)
		path.chmod(0o755 if mode & 0o111 else 0o644)
	return destination / enclosing


def release_input(directory: Path, destination: Path, business: str, role: str, version: str, target: str) -> tuple[Path, str]:
	manifest = verify_business_inventory(directory)
	if (manifest['business'], manifest['version'], manifest['target'], manifest['nativeVersion']) != (business, version, target, version):
		raise ValueError(f'Expected matching {business} {version} {target}: {directory}')
	items = [item for item in manifest['artifacts'] if item['role'] == role]
	if len(items) != 1:
		raise ValueError(f'Expected one published {business} {role} artifact')
	item = items[0]
	file = directory / item['path']
	enclosing = file.name.removesuffix('.tar.gz').removesuffix('.zip')
	return unpack(file, destination, enclosing), item['sha256']


def check_module(sdk: Path, target: str, expected_interop: str) -> tuple[Path, Path]:
	system = NATIVE_TARGETS[target][0]
	suffix = '.dll' if system == 'windows' else '.so'
	libraries = {'windows': 'VeroScriptInterop.dll', 'linux': 'libVeroScriptInterop.so',
		'macos': 'libVeroScriptInterop.dylib'}
	module_dir = sdk / 'lib/lua/5.4'
	interop = module_dir / libraries[system]
	module = module_dir / ('veroscript' + suffix)
	if digest(interop) != expected_interop:
		raise ValueError('The packaged Interop binary differs from the published SDK')
	for path in (interop, module):
		if native_identity(binary_prefix(path)) != NATIVE_TARGETS[target]:
			raise ValueError(f'Unexpected package architecture: {path}')
	return module, interop


def check_macos_arm64_linkage(module: Path, interop: Path) -> str:
	for image in (module, interop):
		deployment = subprocess.check_output(['xcrun', 'vtool', '-show-build', image], text=True)
		if (not re.search(r'^\s*platform\s+MACOS\s*$', deployment, re.MULTILINE)
				or not re.search(r'^\s*minos\s+11\.0(?:\.0)?\s*$', deployment, re.MULTILINE)):
			raise ValueError(f'Invalid macOS ARM64 minimum deployment for {image.name}: {deployment}')
	dependencies = subprocess.check_output(['xcrun', 'otool', '-L', module], text=True)
	links = [line.split(' (', 1)[0].strip() for line in dependencies.splitlines()[1:]]
	loader_link = f'@loader_path/{interop.name}'
	rpath_link = f'@rpath/{interop.name}'
	if loader_link not in links:
		commands = subprocess.check_output(['xcrun', 'otool', '-l', module], text=True)
		if rpath_link not in links or 'path @loader_path ' not in commands:
			raise ValueError('The Lua module does not resolve its bundled Interop library')
	if any(link not in (loader_link, rpath_link) and not link.startswith(('/usr/lib/', '/System/Library/')) for link in links):
		raise ValueError(f'The Lua module has a dependency outside the archive: {links}')
	return '11.0'


def check_installation(sdk: Path, module: Path, interpreter: Path, target: str, version: str) -> None:
	system = NATIVE_TARGETS[target][0]
	module_dir = module.parent
	if native_identity(binary_prefix(interpreter)) != NATIVE_TARGETS[target]:
		raise ValueError(f'Unexpected Lua interpreter architecture: {interpreter}')
	if system == 'windows':
		for directory in (sdk / 'bin', module_dir):
			if not (directory / 'licenses/MicrosoftVisualCpp/NOTICE.txt').is_file():
				raise ValueError(f'Missing redistributable runtime notice: {directory}')
	env = os.environ.copy()
	for key in ('PATH', 'LD_LIBRARY_PATH', 'DYLD_LIBRARY_PATH', 'DYLD_FALLBACK_LIBRARY_PATH', 'VEROSCRIPT_STDLIB_DIR',
			'VERO_LOCALIZATION_DIR',
			'LUA_INIT', 'LUA_INIT_5_4', 'LUA_PATH_5_4', 'LUA_CPATH_5_4'):
		env.pop(key, None)
	tools = sdk / 'share/lua/5.4'
	env['LUA_PATH'] = (tools / '?.lua').as_posix()
	env['LUA_CPATH'] = (module_dir / ('?' + module.suffix)).as_posix()
	program = f'''
		assert(_VERSION == 'Lua 5.4')
		local vs = require('veroscript')
		assert(vs._VERSION == '{version}')
		assert(vs.runtime_info().version:match('^'..vs._VERSION:gsub('%.', '%%.')..'%f[%W]'))
		local session <close> = vs.new({{backend='vm'}})
		assert(session:vm_info().id ~= '')
		assert(session:load_source('int main() {{ print("{{}}", 42); return 42; }}', 'installed.vs').success)
		local result = session:run()
		assert(result.success and result.exit_code == 42 and session:take_output() == '42\\n')
		local worker <close> = vs.new({{ timeout_milliseconds = 3000 }})
		worker:register_function('lua_sync_only', 'int', {{}}, function() error('callback must remain on its creator thread') end)
		assert(worker:load_source([[
			import "concurrent.vs";
			int job() {{ return lua_sync_only(); }}
			int main() {{
				task<int> work = std::concurrent::spawn_task<int>(job);
				return work.await();
			}}
		]], 'installed-diagnostic.vs').success)
		local ok, message = pcall(worker.run, worker)
		assert(not ok and message:find('Lua native callbacks require', 1, true), message)
	'''
	subprocess.run([interpreter, '-e', program], cwd=sdk, env=env, check=True)
	tool_version = subprocess.check_output([interpreter, tools / 'vs-lua.lua', '--version'], cwd=sdk, env=env, text=True)
	if tool_version.strip() != version:
		raise ValueError('The installed Lua source tools have a different version')


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--interop', required=True, type=Path, help='Published Interop business version directory')
	parser.add_argument('--runtime', required=True, type=Path, help='Matching published Runtime business version directory')
	parser.add_argument('--lua-source', required=True, type=Path, help='Official lua-5.4.9.tar.gz source archive')
	parser.add_argument('--out-root', required=True, type=Path, help='Dedicated artifact staging directory')
	parser.add_argument('--cmake', default='cmake')
	parser.add_argument('--ctest')
	parser.add_argument('--generator')
	parser.add_argument('--jobs', type=int, default=1)
	parser.add_argument('--cross-macos-arm64', action='store_true',
		help='Build the Apple Silicon archive on Intel macOS and verify linkage without execution')
	args = parser.parse_args()
	if args.jobs < 1:
		parser.error('--jobs must be positive')
	if digest(args.lua_source) != LUA_SOURCE_SHA256:
		raise ValueError('The PUC Lua 5.4.9 input SHA-256 differs from the pinned archive')
	cmake = Path(shutil.which(args.cmake) or args.cmake).resolve(strict=True)
	ctest = args.ctest or cmake.with_name('ctest' + cmake.suffix)
	version, target = source_native_version(REPO), host_target()
	if args.cross_macos_arm64:
		if target != 'macos-x64':
			parser.error('--cross-macos-arm64 requires Intel macOS')
		target = 'macos-arm64'
	stem = f'VeroScriptLuaSDK-{version}-{target}'
	archive_name = stem + ('.zip' if target.startswith('win-') else '.tar.gz')
	output = args.out_root.absolute()
	guard_tree(output)
	if any((parent / 'release-index.json').exists() for parent in (output, *output.parents)):
		raise ValueError('Use a separate staging directory for the Lua artifact')
	output.mkdir(parents=True, exist_ok=True)
	artifact = output / archive_name
	if artifact.exists():
		raise FileExistsError(artifact)
	with tempfile.TemporaryDirectory(prefix='lua-release-', dir=output.parent, ignore_cleanup_errors=True) as directory:
		work = Path(directory)
		interop, interop_sha = release_input(args.interop, work, 'Interop', 'sdks', version, target)
		runtime, runtime_sha = release_input(args.runtime, work, 'Runtime', 'archives', version, target)
		with tarfile.open(args.lua_source, 'r:gz') as archive:
			archive.extractall(work, filter='data')
		build = work / 'build'
		cli = runtime / ('veroscript.exe' if target.startswith('win-') else 'veroscript')
		flags = ['-G', args.generator] if args.generator else []
		if target.startswith('macos-'):
			architecture = 'x86_64' if target == 'macos-x64' else 'arm64'
			flags += ['-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0', f'-DCMAKE_OSX_ARCHITECTURES={architecture}']
		subprocess.run([cmake, '-S', SOURCE / 'VeroScriptLua', '-B', build, *flags,
			f'-DCMAKE_PREFIX_PATH={interop}', f'-DVEROSCRIPT_LUA_SOURCE_DIR={work / "lua-5.4.9/src"}',
			f'-DVEROSCRIPT_LUA_STDLIB={runtime / "stdlib"}', f'-DVEROSCRIPT_LUA_TEST_CLI={cli}',
			'-DCMAKE_INSTALL_LIBDIR=lib', '-DCMAKE_INSTALL_BINDIR=bin', '-DCMAKE_INSTALL_DATADIR=share',
			'-DBUILD_TESTING=' + ('OFF' if args.cross_macos_arm64 else 'ON'), '-DCMAKE_BUILD_TYPE=Release'], check=True)
		subprocess.run([cmake, '--build', build, '--config', 'Release', '--parallel', str(args.jobs)], check=True)
		if not args.cross_macos_arm64:
			subprocess.run([ctest, '--test-dir', build, '-C', 'Release', '--output-on-failure', '--parallel', '1'], check=True)
		prefix = work / stem
		subprocess.run([cmake, '--install', build, '--config', 'Release', '--component', 'VeroScriptLua', '--prefix', prefix], check=True)
		candidate = work / archive_name
		archive_tree(prefix, candidate)
		sdk = unpack(candidate, work / 'consumer', stem)
		if target.startswith('win-'):
			source_interop = interop / 'bin/VeroScriptInterop.dll'
		else:
			source_interop = interop / ('lib/libVeroScriptInterop.dylib' if target.startswith('macos-') else 'lib/libVeroScriptInterop.so')
		interop_binary_sha = digest(source_interop)
		module, packaged_interop = check_module(sdk, target, interop_binary_sha)
		minimum_macos = None
		if args.cross_macos_arm64:
			minimum_macos = check_macos_arm64_linkage(module, packaged_interop)
		else:
			if target.startswith('win-'):
				interpreter = sdk / 'bin/VeroScriptLuaInterpreter.exe'
			else:
				interpreter = next(path for path in (build / 'VeroScriptLuaInterpreter', build / 'Release/VeroScriptLuaInterpreter') if path.is_file())
			check_installation(sdk, module, interpreter, target, version)
		artifact.hardlink_to(candidate)
	print(json.dumps({'artifact': artifact.name, 'sha256': digest(artifact), 'target': target, 'version': version,
		'interopArchiveSha256': interop_sha, 'runtimeArchiveSha256': runtime_sha, 'interopSha256': interop_binary_sha,
		'crossLinked': args.cross_macos_arm64, 'runtimeExecuted': not args.cross_macos_arm64,
		'minimumMacOS': minimum_macos}))


if __name__ == '__main__':
	main()
