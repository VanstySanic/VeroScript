# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build the Node.js and TypeScript distributions from installed desktop SDKs."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile


REPOSITORY = Path(__file__).resolve().parents[5]
sys.path.insert(0, str(REPOSITORY / 'Resources/Tools/Packaging'))
from veroscript_release import archive_tree, binary_prefix, digest, native_identity, version
from veroscript_products import NATIVE_TARGETS
from node_windows_sdk import verify_windows_arm64_addon, verify_windows_arm64_aot, verify_windows_arm64_sdk
from node_linux_sdk import verify_linux_arm64_addon, verify_linux_arm64_aot, verify_linux_arm64_sdk


LANGUAGES = REPOSITORY / 'Extensions/Language'
JAVASCRIPT = LANGUAGES / 'JavaScript/VeroScriptJavaScript'
TYPESCRIPT = LANGUAGES / 'TypeScript'
NODE_TARGETS = {
	'win-x86': ('win32', 'ia32', 'Win32'),
	'win-x64': ('win32', 'x64', 'x64'),
	'win-arm64': ('win32', 'arm64', 'ARM64'),
	'linux-x64': ('linux', 'x64', 'x86_64'),
	'linux-arm64': ('linux', 'arm64', 'aarch64'),
	'macos-x64': ('darwin', 'x64', 'x86_64'),
	'macos-arm64': ('darwin', 'arm64', 'arm64'),
}


def manifest_version(source: Path, npm_name: str) -> str:
	manifest = json.loads((source / 'package.json').read_text(encoding='utf-8'))
	if manifest['name'] != npm_name:
		raise ValueError(f'Unexpected npm package identity: {source}')
	return version(manifest['version'])


def package_config(sdk: Path, package: str) -> Path:
	configs = list(sdk.rglob(package + 'Config.cmake'))
	if len(configs) != 1:
		raise ValueError(f'Expected one {package} package configuration in {sdk}')
	return configs[0].parent


def build_component(args, source: Path, component: str, work: Path, settings: list[str]) -> Path:
	work.mkdir()
	build = work / 'build'
	install = work / 'install'
	node_platform, _, architecture = NODE_TARGETS[args.target]
	configure = [args.cmake, '-S', str(source), '-B', str(build),
		'-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_INSTALL_BINDIR=bin', '-DBUILD_TESTING=OFF']
	if args.cmake_generator:
		configure.extend(('-G', args.cmake_generator))
	if args.cmake_generator and args.cmake_generator.startswith('Visual Studio'):
		configure.extend(('-A', architecture))
	if args.cmake_toolchain_file:
		configure.append(f'-DCMAKE_TOOLCHAIN_FILE:FILEPATH={args.cmake_toolchain_file.as_posix()}')
	if node_platform == 'darwin':
		configure.extend((f'-DCMAKE_OSX_ARCHITECTURES={architecture}', '-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0'))
	subprocess.run([*configure, *settings], check=True, cwd=work)
	subprocess.run([args.cmake, '--build', str(build), '--config', 'Release', '--parallel', str(args.jobs)],
		check=True, cwd=work)
	subprocess.run([args.cmake, '--install', str(build), '--prefix', str(install),
		'--config', 'Release', '--component', component], check=True, cwd=work)
	return install


def pack_npm(args, source: Path, destination: Path, required: set[str], *,
		platform: tuple[str, str] | None = None, interop: Path | None = None) -> None:
	command = [args.node, str(args.npm_cli), 'pack', '--ignore-scripts', '--offline',
		'--json', '--pack-destination', str(destination.parent)]
	if args.npm_cache:
		command.extend(('--cache', str(args.npm_cache)))
	packed = subprocess.run(command, cwd=source, check=True, stdout=subprocess.PIPE, text=True)
	expected = json.loads((source / 'package.json').read_text(encoding='utf-8'))
	records = json.loads(packed.stdout)
	filename = f"{expected['name']}-{expected['version']}.tgz"
	if len(records) != 1 or records[0]['filename'] != filename:
		raise ValueError('npm did not create the expected distribution')
	archive_path = destination.parent / filename
	with tarfile.open(archive_path, 'r:gz') as archive:
		members = archive.getmembers()
		files = {member.name.removeprefix('package/'): member for member in members
			if member.isfile() and member.name.startswith('package/')}
		if len(files) != len(members) or not required.issubset(files):
			raise ValueError(f'Incomplete or inconsistent npm package: {filename}')
		with archive.extractfile(files['package.json']) as manifest_file:
			manifest = json.load(manifest_file)
		if any(manifest.get(key) != expected[key] for key in ('name', 'version')) or manifest.get('private'):
			raise ValueError(f'Incorrect release identity in {filename}')
		if platform is None:
			if 'os' in manifest or 'cpu' in manifest:
				raise ValueError('TypeScript is a platform-independent npm package')
		elif (manifest.get('os'), manifest.get('cpu')) != ([platform[0]], [platform[1]]):
			raise ValueError(f'Incorrect native npm platform metadata: {manifest.get("os")}, {manifest.get("cpu")}')
		if interop:
			with archive.extractfile(files[interop.name]) as library:
				if hashlib.file_digest(library, 'sha256').hexdigest() != digest(interop):
					raise ValueError('The npm Interop library differs from the supplied SDK')
			for resource in ('stdlib/', 'localization/', 'licenses/'):
				if not any(name.startswith(resource) for name in files):
					raise ValueError(f'Missing npm package resources: {resource}')
	if archive_path != destination:
		archive_path.rename(destination)


def check_native_host(args, actual):
	plat, cpu, _ = NODE_TARGETS[args.target]
	if args.cross_windows_arm64:
		if args.target != 'win-arm64' or actual != 'win32/x64':
			raise ValueError('--cross-windows-arm64 requires win-arm64 output and x64 Windows Node.js')
	elif args.cross_linux_arm64:
		if args.target != 'linux-arm64' or actual != 'linux/x64':
			raise ValueError('--cross-linux-arm64 requires linux-arm64 output and x64 Linux Node.js')
	elif args.cross_macos_arm64:
		if args.target != 'macos-arm64' or actual != 'darwin/x64':
			raise ValueError('--cross-macos-arm64 requires macos-arm64 output and Intel macOS Node.js')
	elif actual != f'{plat}/{cpu}':
		raise ValueError(f'Node.js runs on {actual}, expected {plat}/{cpu} for {args.target}')


def package_native(args, work: Path, output: Path) -> None:
	plat, cpu, _ = NODE_TARGETS[args.target]
	host = subprocess.check_output([args.node, '-p', 'process.platform+"/"+process.arch'], text=True).strip()
	check_native_host(args, host)
	if not (args.node_headers / 'node_api.h').is_file():
		raise ValueError('The Node.js SDK directory must contain node_api.h')
	if plat == 'win32' and (not args.node_library or not args.node_library.is_file()):
		raise ValueError('Windows requires a Node.js import library for the selected target')
	release = manifest_version(JAVASCRIPT, 'veroscript')
	if manifest_version(TYPESCRIPT, 'veroscript-typescript') != release:
		raise ValueError('JavaScript and TypeScript distribution versions must match')
	cross_checks = None
	if args.cross_windows_arm64 or args.cross_linux_arm64:
		build_definition = (JAVASCRIPT / 'CMakeLists.txt').read_text(encoding='utf-8')
		napi = int(re.search(r'\bNAPI_VERSION=(\d+)\b', build_definition)[1])
		engines = [json.loads((module / 'package.json').read_bytes())['engines']['node']
				   for module in (JAVASCRIPT, TYPESCRIPT)]
		if args.cross_windows_arm64:
			node_version, node_abi, node_symbols = verify_windows_arm64_sdk(args.cross_windows_arm64,
				args.node_shasums_sha256, args.node_headers, args.node_library, napi, engines)
			check_addon, check_aot = verify_windows_arm64_addon, verify_windows_arm64_aot
		else:
			node_version, node_abi, node_symbols = verify_linux_arm64_sdk(args.cross_linux_arm64,
				args.node_shasums_sha256, args.node_headers, napi, engines, work)
			check_addon, check_aot = verify_linux_arm64_addon, verify_linux_arm64_aot
		cross_checks = {'host': host, 'target': args.target, 'nodeVersion': node_version,
						'nodeModuleAbi': node_abi, 'napi': napi, 'targetRuntime': 'not-run'}
	suffix = '.exe' if plat == 'win32' else ''
	library_name = {'win32': 'VeroScriptInterop.dll', 'linux': 'libVeroScriptInterop.so',
		'darwin': 'libVeroScriptInterop.dylib'}[plat]
	libraries = list(args.interop_sdk.rglob(library_name))
	if len(libraries) != 1:
		raise ValueError(f'Expected one target Interop library in the supplied SDK: {library_name}')
	if cross_checks is not None and native_identity(binary_prefix(libraries[0])) != NATIVE_TARGETS[args.target]:
		raise ValueError(f'The supplied Interop SDK must match {args.target}')
	core_settings = [f'-DVeroScript_DIR={package_config(args.core_sdk, "VeroScript")}',
		f'-DVeroScript_SOURCE_NATIVE_MINIMUM={release}', '-DVeroScript_SOURCE_NATIVE_EXACT=ON']
	interop_config = package_config(args.interop_sdk, 'VeroScriptInterop')
	interop_version = (interop_config / 'VeroScriptInteropConfigVersion.cmake').read_text(encoding='utf-8')
	if f'set(PACKAGE_VERSION "{release}")' not in interop_version.splitlines():
		raise ValueError(f'The selected Interop SDK must be version {release}')
	interop_setting = f'-DVeroScriptInterop_DIR={interop_config}'
	js_compiler = build_component(args, JAVASCRIPT.parent / 'VeroScriptJavaScriptAot',
		'VeroScriptJavaScriptAot', work / 'javascript-aot', core_settings) / 'bin' / f'veroscript-js-aot{suffix}'
	if not js_compiler.is_file():
		raise ValueError('The JavaScript AOT compiler was not installed')
	settings = [interop_setting, f'-DVEROSCRIPT_NODE_INCLUDE_DIR={args.node_headers}',
		f'-DVEROSCRIPT_JAVASCRIPT_STDLIB={REPOSITORY / "VeroScript/Resources/Scripts/stdlib"}',
		f'-DVEROSCRIPT_JAVASCRIPT_AOT_COMPILER={js_compiler}', '-DVEROSCRIPT_JAVASCRIPT_INSTALL_DIR=package']
	if args.node_library:
		settings.append(f'-DVEROSCRIPT_NODE_LIBRARY={args.node_library}')
	package = build_component(args, JAVASCRIPT, 'VeroScriptJavaScript', work / 'javascript', settings) / 'package'
	for native_image in (package / 'veroscript.node', package / library_name, package / js_compiler.name):
		if native_identity(binary_prefix(native_image)) != NATIVE_TARGETS[args.target]:
			raise ValueError(f'Native binary architecture does not match {args.target}: {native_image.name}')
	if cross_checks is not None:
		cross_checks['addonImports'] = check_addon(package / 'veroscript.node', libraries[0], node_symbols)
		cross_checks['javascriptAotImports'] = check_aot(js_compiler)
	pack_npm(args, package, output / f'veroscript-{release}-{args.target}.tgz', {
		'package.json', 'LICENSE', 'index.cjs', 'index.mjs', 'index.d.ts', 'index.d.cts',
		'binding-definition.cjs', 'Tools/cli.cjs', 'veroscript.node', library_name, js_compiler.name,
	}, platform=(plat, cpu), interop=libraries[0])
	ts_compiler_name = f'VeroScriptTypeScriptAot{suffix}'
	ts_settings = core_settings.copy()
	if cross_checks is not None or args.cross_macos_arm64:
		ts_settings.append('-DVEROSCRIPT_TYPESCRIPT_AOT_TARGET_TOOL=ON')
	ts_install = build_component(args, TYPESCRIPT / 'VeroScriptTypeScriptAot',
		'VeroScriptTypeScriptTools', work / 'typescript-aot', ts_settings)
	ts_compiler = ts_install / 'bin' / ts_compiler_name
	if native_identity(binary_prefix(ts_compiler)) != NATIVE_TARGETS[args.target]:
		raise ValueError(f'TypeScript AOT generator architecture does not match {args.target}')
	if cross_checks is not None:
		cross_checks['typescriptAotImports'] = check_aot(ts_compiler)
	tool_root = work / f'VeroScriptTypeScriptTools-{release}-{args.target}'
	(tool_root / 'bin').mkdir(parents=True)
	shutil.copy2(ts_compiler, tool_root / 'bin' / ts_compiler_name)
	shutil.copy2(TYPESCRIPT / 'LICENSE', tool_root / 'LICENSE')
	archive_suffix = '.zip' if plat == 'win32' else '.tar.gz'
	archive_tree(tool_root, output / (tool_root.name + archive_suffix))
	if cross_checks is not None:
		print(json.dumps(cross_checks, sort_keys=True), file=sys.stderr)


def package_portable(args, work: Path, output: Path) -> None:
	release = manifest_version(TYPESCRIPT, 'veroscript-typescript')
	stage = work / 'typescript'
	stage.mkdir()
	manifest = json.loads((TYPESCRIPT / 'package.json').read_text(encoding='utf-8'))
	manifest.pop('private', None)
	(stage / 'package.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
	for name in (*manifest['files'], 'LICENSE'):
		source = TYPESCRIPT / name
		destination = stage / name
		if source.is_dir():
			shutil.copytree(source, destination)
		else:
			destination.parent.mkdir(parents=True, exist_ok=True)
			shutil.copy2(source, destination)
	pack_npm(args, stage, output / f'veroscript-typescript-{release}.tgz', {
		'package.json', 'LICENSE', 'Tools/cli.mjs', 'VeroScriptTypeScript/index.cjs',
		'VeroScriptTypeScript/index.mjs', 'VeroScriptTypeScript/index.d.cts', 'VeroScriptTypeScript/index.d.mts',
		'VeroScriptTypeScriptFrontend/index.mjs', 'VeroScriptTypeScriptTranspiler/index.mjs',
		'VeroScriptTypeScriptBindGen/index.mjs', 'VeroScriptTypeScriptAot/index.mjs',
	})


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--node', default='node', help='Node.js executable for the npm tool and native target')
	parser.add_argument('--npm-cli', type=Path, required=True, help='Absolute path to the installed npm-cli.js')
	parser.add_argument('--npm-cache', type=Path)
	parser.add_argument('--out-root', type=Path, required=True, help='New directory for the finished artifacts')
	modes = parser.add_subparsers(dest='mode', required=True)
	modes.add_parser('portable', help='Build the platform-independent TypeScript npm tarball')
	native = modes.add_parser('native', help='Build the JavaScript SDK and TypeScript AOT tools for one desktop target')
	native.add_argument('--target', choices=NODE_TARGETS, required=True)
	native.add_argument('--core-sdk', type=Path, required=True)
	native.add_argument('--interop-sdk', type=Path, required=True)
	native.add_argument('--node-headers', type=Path, required=True)
	native.add_argument('--node-library', type=Path)
	native.add_argument('--cmake', default='cmake')
	native.add_argument('--cmake-generator')
	native.add_argument('--jobs', type=int, default=2)
	cross = native.add_mutually_exclusive_group()
	cross.add_argument('--cross-macos-arm64', action='store_true',
		help='Cross-build Apple Silicon artifacts on Intel macOS. Run installed tests on an Apple Silicon host.')
	cross.add_argument('--cross-windows-arm64', type=Path, metavar='NODE_RELEASE_DIR',
		help='Cross-build on Windows x64 using a verified ARM64 Node release. Run installed tests on Windows ARM64.')
	cross.add_argument('--cross-linux-arm64', type=Path, metavar='NODE_RELEASE_DIR',
		help='Cross-build on Linux x64 using a verified Linux ARM64 Node release. Run installed target tests separately.')
	native.add_argument('--node-shasums-sha256', help='Pinned SHA-256 of the official Node SHASUMS256.txt')
	native.add_argument('--cmake-toolchain-file', type=Path,
		help='CMake ARM64 toolchain for a Windows or Linux cross-build')
	args = parser.parse_args()
	if args.mode == 'native':
		if args.jobs < 1:
			parser.error('--jobs must be positive')
		if args.cross_windows_arm64 or args.cross_linux_arm64:
			if not args.node_shasums_sha256:
				parser.error('ARM64 cross-build requires --node-shasums-sha256')
			if not args.cmake_generator:
				parser.error('ARM64 cross-build requires --cmake-generator')
			if args.cmake_toolchain_file and not args.cmake_toolchain_file.is_file():
				parser.error('--cmake-toolchain-file must identify an existing file')
			if args.cross_windows_arm64:
				if not args.node_library:
					parser.error('--cross-windows-arm64 requires --node-library')
				if not args.cmake_generator.startswith('Visual Studio') and not args.cmake_toolchain_file:
					parser.error('Windows ARM64 cross-build requires a Visual Studio generator or an explicit toolchain')
			else:
				if not args.cmake_toolchain_file or not shutil.which('readelf'):
					parser.error('Linux ARM64 cross-build requires --cmake-toolchain-file and GNU readelf')
				if args.node_library:
					parser.error('--node-library is a Windows target input')
		elif args.node_shasums_sha256 or args.cmake_toolchain_file:
			parser.error('Target Node checksums and toolchain require a Windows or Linux ARM64 cross-build')
	for key in ('node', 'cmake') if args.mode == 'native' else ('node',):
		executable = shutil.which(getattr(args, key))
		if not executable:
			parser.error(f'--{key} must identify an executable')
		setattr(args, key, str(Path(executable).resolve()))
	for key in ('npm_cli', 'npm_cache', 'core_sdk', 'interop_sdk', 'node_headers', 'node_library',
				'cross_windows_arm64', 'cross_linux_arm64', 'cmake_toolchain_file'):
		if (path := getattr(args, key, None)) is not None:
			setattr(args, key, path.resolve())
	output = args.out_root.absolute()
	if output.exists() or output.is_symlink():
		parser.error('--out-root must be a new directory')
	output.parent.mkdir(parents=True, exist_ok=True)
	with tempfile.TemporaryDirectory(prefix='vs-node-release-', dir=output.parent) as temp:
		work = Path(temp)
		artifacts = work / 'artifacts'
		artifacts.mkdir()
		if args.mode == 'native':
			package_native(args, work, artifacts)
		else:
			package_portable(args, work, artifacts)
		artifacts.rename(output)
	for artifact in sorted(output.iterdir()):
		print(f'{digest(artifact)}  {artifact}')


if __name__ == '__main__':
	main()
