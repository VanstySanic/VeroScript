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
from veroscript_language_distributions import verify_language_artifact
from veroscript_mobile import strip_mobile_debug
from veroscript_mobile_native import SLICES, selector, validate_ndk
from veroscript_mobile_release import verify_lua_mobile_sdk
from veroscript_products import MOBILE_TARGETS, NATIVE_TARGETS
from veroscript_release import (
	archive_entries, archive_tree, binary_prefix, digest, host_target, native_identity, source_native_version,
)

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
		require_native(path, target)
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


def require_native(path: Path, target: str) -> None:
	if native_identity(binary_prefix(path)) != NATIVE_TARGETS[target]:
		raise ValueError(f'Unexpected package architecture: {path}')


def check_windows_runtime_notices(sdk: Path, module_dir: Path) -> None:
	for directory in (sdk / 'bin', module_dir):
		notice = directory / 'licenses/MicrosoftVisualCpp/NOTICE.txt'
		if not notice.is_file() or not notice.stat().st_size:
			raise ValueError(f'Missing redistributable runtime notice: {directory}')


def windows_imports(dumpbin: Path, image: Path) -> set[str]:
	output = subprocess.check_output([dumpbin, '/nologo', '/dependents', image], text=True)
	return {name.casefold() for name in re.findall(r'^\s+([\w.-]+\.dll)\s*$', output, re.I | re.M)}


def check_windows_arm64_linkage(sdk: Path, module: Path, interop: Path, source_bin: Path, dumpbin: Path) -> None:
	target = 'win-arm64'
	bin_dir = sdk / 'bin'
	module_dir = module.parent
	interpreter = bin_dir / 'VeroScriptLuaInterpreter.exe'
	lua = bin_dir / 'lua54.dll'
	check_windows_runtime_notices(sdk, module_dir)
	crt_families = ('msvcp', 'vcruntime', 'concrt', 'vccorlib')
	for directory in (bin_dir, module_dir):
		for image in directory.glob('*.dll'):
			require_native(image, target)
			if image.name.lower().startswith(crt_families) and digest(image) != digest(source_bin / image.name):
				raise ValueError(f'Packaged CRT differs from the published Interop SDK: {image}')
	require_native(interpreter, target)

	lua_imports = {module: {lua.name, interop.name.lower()}, interpreter: {lua.name}, lua: set()}
	images = {**lua_imports, interop: set()}
	images.update((image, set()) for directory in (bin_dir, module_dir)
		for image in directory.glob('*.dll') if image.name.lower().startswith(crt_families))
	for image, required in images.items():
		imports = windows_imports(dumpbin, image)
		if not imports or not required.issubset(imports):
			raise ValueError(f'Unexpected DLL dependencies for {image.name}: {sorted(imports)}')
		for name in imports:
			if name.startswith(crt_families):
				if not (image.parent / name).is_file():
					raise ValueError(f'Missing local CRT dependency for {image.name}: {name}')
			elif (image in lua_imports and name not in required
					and name not in {'kernel32.dll', 'kernelbase.dll', 'ucrtbase.dll', 'msvcrt.dll'}
					and not name.startswith(('api-ms-win-', 'ext-ms-win-'))):
				raise ValueError(f'Unpackaged Lua dependency for {image.name}: {name}')

	exports = subprocess.check_output([dumpbin, '/nologo', '/exports', module], text=True)
	if not re.search(r'^\s*\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+luaopen_veroscript(?:\s*=\s*[^\r\n]+)?\s*$', exports, re.I | re.M):
		raise ValueError('The Lua module does not export luaopen_veroscript')


def check_installation(sdk: Path, module: Path, interpreter: Path, target: str, version: str,
		runner: tuple[str | Path, ...] = ()) -> None:
	system = NATIVE_TARGETS[target][0]
	module_dir = module.parent
	require_native(interpreter, target)
	if system == 'windows':
		check_windows_runtime_notices(sdk, module_dir)
	env = os.environ.copy()
	for key in ('PATH', 'LD_LIBRARY_PATH', 'DYLD_LIBRARY_PATH', 'DYLD_FALLBACK_LIBRARY_PATH', 'VEROSCRIPT_STDLIB_DIR',
			'VERO_LOCALIZATION_DIR',
			'LUA_INIT', 'LUA_INIT_5_4', 'LUA_PATH_5_4', 'LUA_CPATH_5_4'):
		env.pop(key, None)
	if runner:
		for key in tuple(env):
			if key.startswith('QEMU_') or key in ('LD_PRELOAD', 'LD_AUDIT'):
				env.pop(key)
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
	subprocess.run([*runner, interpreter, '-e', program], cwd=sdk, env=env, check=True, timeout=120)
	tool_version = subprocess.check_output([*runner, interpreter, tools / 'vs-lua.lua', '--version'],
		cwd=sdk, env=env, text=True, timeout=120)
	if tool_version.strip() != version:
		raise ValueError('The installed Lua source tools have a different version')


def resolve_program(name: str) -> Path:
	return Path(shutil.which(name) or name).resolve(strict=True)


def resolve_mobile_interop(interop_path: Path, destination: Path, version: str, target: str) -> tuple[Path, str]:
	expected_name = f'VeroScriptInteropMobileSDK-{version}-{target}.zip'
	if interop_path.is_file():
		if interop_path.name != expected_name:
			raise ValueError(f'Expected {expected_name}, got: {interop_path.name}')
		return unpack(interop_path, destination, interop_path.stem), digest(interop_path)
	if (interop_path / 'release-manifest.json').is_file():
		return release_input(interop_path, destination, 'Interop', 'sdks', version, target)
	candidate = interop_path / expected_name
	if candidate.is_file():
		return unpack(candidate, destination, candidate.stem), digest(candidate)
	if (interop_path / 'lib/cmake/VeroScriptInterop/VeroScriptInteropConfig.cmake').is_file():
		return interop_path.resolve(strict=True), ''
	raise ValueError(f'Expected {expected_name} or unpacked mobile Interop SDK: {interop_path}')


def mobile_slice_cmake_args(
	target: str,
	slice_name: str,
	interop_sdk: Path,
	lua_source_dir: Path,
	*,
	ndk: Path | None = None,
	generator: str | None = None,
) -> list[str]:
	if target not in MOBILE_TARGETS or slice_name not in SLICES[target]:
		raise ValueError(f'Unsupported mobile Lua target/slice: {target}/{slice_name}')
	arch, variant = SLICES[target][slice_name]
	if target == 'android':
		if ndk is None:
			raise ValueError('Android mobile Lua builds require --ndk')
		flags = [
			'-G', generator or 'Ninja',
			f'-DCMAKE_TOOLCHAIN_FILE={ndk / "build/cmake/android.toolchain.cmake"}',
			f'-DCMAKE_ANDROID_NDK={ndk}',
			'-DCMAKE_SYSTEM_NAME=Android',
			f'-DANDROID_ABI={arch}',
			'-DANDROID_PLATFORM=android-26',
			'-DANDROID_STL=c++_shared',
		]
	else:
		sysroot = 'iphonesimulator' if variant == 'simulator' else 'iphoneos'
		osx_arch = 'x86_64' if arch == 'x64' else arch
		flags = [
			'-G', generator or 'Xcode',
			'-DCMAKE_SYSTEM_NAME=iOS',
			f'-DCMAKE_OSX_SYSROOT={sysroot}',
			f'-DCMAKE_OSX_ARCHITECTURES={osx_arch}',
			'-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0',
			'-DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO',
			'-DCMAKE_XCODE_ATTRIBUTE_ENABLE_BITCODE=NO',
		]
	flags += [
		f'-DCMAKE_PREFIX_PATH={interop_sdk}',
		f'-DCMAKE_FIND_ROOT_PATH={interop_sdk}',
		'-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY',
		f'-DVEROSCRIPT_LUA_SOURCE_DIR={lua_source_dir}',
		'-DVEROSCRIPT_LUA_STATIC=ON',
		'-DBUILD_TESTING=OFF',
		'-DCMAKE_BUILD_TYPE=Release',
		'-DCMAKE_INSTALL_LIBDIR=lib',
		'-DCMAKE_INSTALL_BINDIR=bin',
		'-DCMAKE_INSTALL_DATADIR=share',
	]
	return flags


def find_ndk_strip(ndk: Path) -> Path:
	candidates = sorted(
		path for pattern in (
			'toolchains/llvm/prebuilt/*/bin/llvm-strip.exe',
			'toolchains/llvm/prebuilt/*/bin/llvm-strip',
		)
		for path in ndk.glob(pattern)
		if path.is_file()
	)
	if not candidates:
		raise ValueError(f'Missing llvm-strip in Android NDK: {ndk}')
	return candidates[0]


def package_mobile(parser: argparse.ArgumentParser, args: argparse.Namespace, version: str) -> None:
	target = args.mobile
	if args.runtime is not None:
		parser.error('--runtime is not used with --mobile')
	if args.toolchain or args.sysroot or args.dumpbin:
		parser.error('--toolchain, --sysroot and --dumpbin are desktop cross options; use --ndk for --mobile android')
	if target == 'android':
		if args.ndk is None:
			parser.error('--mobile android requires --ndk')
		ndk = validate_ndk(args.ndk)
		strip_tool = find_ndk_strip(ndk)
	else:
		if args.ndk is not None:
			parser.error('--ndk belongs to --mobile android')
		ndk = None
		strip_tool = None
	cmake = resolve_program(args.cmake)
	stem = f'VeroScriptLuaMobileSDK-{version}-{target}'
	archive_name = stem + '.zip'
	output = args.out_root.absolute()
	guard_tree(output)
	if any((parent / 'release-index.json').exists() for parent in (output, *output.parents)):
		raise ValueError('Use a separate staging directory for the Lua artifact')
	output.mkdir(parents=True, exist_ok=True)
	artifact = output / archive_name
	if artifact.exists():
		raise FileExistsError(artifact)
	with tempfile.TemporaryDirectory(prefix='lua-mobile-release-', dir=output.parent, ignore_cleanup_errors=True) as directory:
		work = Path(directory)
		interop, interop_sha = resolve_mobile_interop(args.interop, work / 'interop', version, target)
		with tarfile.open(args.lua_source, 'r:gz') as archive:
			archive.extractall(work, filter='data')
		lua_src = work / 'lua-5.4.9/src'
		prefix = work / stem
		prefix.mkdir(parents=True, exist_ok=True)
		slices = tuple(SLICES[target])
		for slice_name in slices:
			build = work / 'build' / slice_name
			slice_prefix = prefix / 'slices' / slice_name
			cmake_args = mobile_slice_cmake_args(
				target, slice_name, interop, lua_src, ndk=ndk, generator=args.generator,
			)
			subprocess.run([cmake, '-S', SOURCE / 'VeroScriptLua', '-B', build, *cmake_args], check=True)
			subprocess.run([cmake, '--build', build, '--config', 'Release', '--parallel', str(args.jobs)], check=True)
			subprocess.run([cmake, '--install', build, '--config', 'Release', '--component', 'VeroScriptLua',
				'--prefix', slice_prefix], check=True)
			for static_lib in sorted((slice_prefix / 'lib').rglob('*.a')):
				strip_mobile_debug(static_lib, target, strip_tool)
		first_slice = prefix / 'slices' / slices[0]
		shutil.copy2(REPO / 'LICENSE', prefix / 'LICENSE')
		shutil.copytree(first_slice / 'include', prefix / 'include')
		cmake_dir = prefix / 'lib/cmake/VeroScriptLua'
		cmake_dir.mkdir(parents=True, exist_ok=True)
		(cmake_dir / 'VeroScriptLuaConfig.cmake').write_text(selector('VeroScriptLua', target), encoding='utf-8')
		shutil.copy2(first_slice / 'lib/cmake/VeroScriptLua/VeroScriptLuaConfigVersion.cmake',
			cmake_dir / 'VeroScriptLuaConfigVersion.cmake')
		candidate = work / archive_name
		archive_tree(prefix, candidate)
		audit = verify_lua_mobile_sdk(candidate, target, version)
		artifact.hardlink_to(candidate)
	print(json.dumps({
		'artifact': artifact.name,
		'sha256': digest(artifact),
		'target': target,
		'version': version,
		'interopArchiveSha256': interop_sha,
		'mobile': True,
		'slices': list(slices),
		'archives': audit['archives'],
		'objects': audit['objects'],
	}))


def cross_options(
	parser: argparse.ArgumentParser, args: argparse.Namespace, host: str,
) -> tuple[str, list[str], tuple[str | Path, ...], Path | None]:
	if getattr(args, 'ndk', None):
		parser.error('--ndk requires --mobile android')
	if (args.toolchain and not (args.cross_windows_arm64 or args.cross_linux_arm64)
		or args.sysroot and not args.cross_linux_arm64
		or args.dumpbin and not args.cross_windows_arm64):
		parser.error('Cross toolchain, sysroot and dumpbin options require the matching cross mode')
	flags = ['-G', args.generator] if args.generator else []
	if getattr(args, 'cross_windows_x86', False):
		if host != 'win-x64':
			parser.error('--cross-windows-x86 requires an x64 Windows host')
		if args.generator and 'Visual Studio' not in args.generator:
			parser.error('--cross-windows-x86 requires a Visual Studio generator (supports -A Win32)')
		return 'win-x86', [*flags, '-A', 'Win32'], (), None
	if args.cross_windows_arm64:
		if host != 'win-x64' or args.generator not in (None, 'Ninja'):
			parser.error('--cross-windows-arm64 requires an x64 Windows host and the Ninja generator')
		toolchain = args.toolchain or Path(__file__).with_name('windows-arm64-msvc.cmake')
		return ('win-arm64', ['-G', 'Ninja', f'-DCMAKE_TOOLCHAIN_FILE={toolchain.resolve(strict=True)}'],
			(), resolve_program(args.dumpbin or 'dumpbin'))
	if args.cross_linux_arm64:
		if host != 'linux-x64' or not args.toolchain or not args.sysroot:
			parser.error('--cross-linux-arm64 requires an x64 Linux host, --toolchain and --sysroot')
		sysroot = args.sysroot.resolve(strict=True)
		if not sysroot.is_dir():
			parser.error('--sysroot must name an ARM64 Linux sysroot directory')
		flags += [f'-DCMAKE_TOOLCHAIN_FILE={args.toolchain.resolve(strict=True)}',
			'-DVEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER=ON']
		return 'linux-arm64', flags, (resolve_program('qemu-aarch64'), '-L', sysroot), None
	if args.cross_macos_arm64:
		if host != 'macos-x64':
			parser.error('--cross-macos-arm64 requires Intel macOS')
		return 'macos-arm64', flags, (), None
	return host, flags, (), None


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--interop', required=True, type=Path,
		help='Published Interop business version directory (or VeroScriptInteropMobileSDK zip/dir with --mobile)')
	parser.add_argument('--runtime', type=Path, help='Matching published Runtime business version directory (desktop only)')
	parser.add_argument('--lua-source', required=True, type=Path, help='Official lua-5.4.9.tar.gz source archive')
	parser.add_argument('--out-root', required=True, type=Path, help='Dedicated artifact staging directory')
	parser.add_argument('--cmake', default='cmake')
	parser.add_argument('--ctest')
	parser.add_argument('--generator')
	parser.add_argument('--jobs', type=int, default=1)
	cross = parser.add_mutually_exclusive_group()
	cross.add_argument('--mobile', choices=('android', 'ios'),
		help='Build static PUC Lua 5.4 + VeroScriptLua mobile SDK for all Android or iOS slices')
	cross.add_argument('--cross-macos-arm64', action='store_true',
		help='Build the Apple Silicon archive on Intel macOS and verify linkage without execution')
	cross.add_argument('--cross-windows-x86', action='store_true',
		help='Build the 32-bit Windows (win-x86) archive on x64 Windows using -A Win32')
	cross.add_argument('--cross-windows-arm64', action='store_true',
		help='Use an activated x64-hosted ARM64 MSVC environment and verify the archive without execution')
	cross.add_argument('--cross-linux-arm64', action='store_true',
		help='Cross-build on x64 Linux and run the installed smoke under qemu-aarch64 from PATH')
	parser.add_argument('--ndk', type=Path, help='Pinned Android NDK r28c directory (required for --mobile android)')
	parser.add_argument('--toolchain', type=Path, help='CMake toolchain file for Windows or Linux ARM64')
	parser.add_argument('--sysroot', type=Path, help='ARM64 Linux sysroot passed to QEMU')
	parser.add_argument('--dumpbin', help='Path to dumpbin for Windows ARM64 linkage checks (default: from PATH)')
	args = parser.parse_args()
	if args.jobs < 1:
		parser.error('--jobs must be positive')
	if digest(args.lua_source) != LUA_SOURCE_SHA256:
		raise ValueError('The PUC Lua 5.4.9 input SHA-256 differs from the pinned archive')
	version = source_native_version(REPO)
	if args.mobile:
		package_mobile(parser, args, version)
		return
	if args.runtime is None:
		parser.error('--runtime is required for desktop packaging')
	host = host_target()
	target, flags, runner, dumpbin = cross_options(parser, args, host)
	cross_linked = host != target
	native_runnable = not cross_linked or (host == 'win-x64' and target == 'win-x86')
	execution = 'qemu-user' if runner else ('native' if native_runnable else 'none')
	cmake = resolve_program(args.cmake)
	ctest = args.ctest or cmake.with_name('ctest' + cmake.suffix)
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
		if target.startswith('macos-'):
			architecture = 'x86_64' if target == 'macos-x64' else 'arm64'
			flags += ['-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0', f'-DCMAKE_OSX_ARCHITECTURES={architecture}']
		sdk_flags = [f'-DCMAKE_PREFIX_PATH={interop}']
		if cross_linked and not args.cross_macos_arm64:
			configs = list(interop.rglob('VeroScriptInteropConfig.cmake'))
			if len(configs) != 1:
				raise ValueError('Expected one CMake configuration in the target Interop SDK')
			sdk_flags.append(f'-DVeroScriptInterop_DIR={configs[0].parent}')
		subprocess.run([cmake, '-S', SOURCE / 'VeroScriptLua', '-B', build, *flags, *sdk_flags,
			f'-DVEROSCRIPT_LUA_SOURCE_DIR={work / "lua-5.4.9/src"}',
			f'-DVEROSCRIPT_LUA_STDLIB={runtime / "stdlib"}', f'-DVEROSCRIPT_LUA_TEST_CLI={cli}',
			'-DCMAKE_INSTALL_LIBDIR=lib', '-DCMAKE_INSTALL_BINDIR=bin', '-DCMAKE_INSTALL_DATADIR=share',
			'-DBUILD_TESTING=' + ('OFF' if cross_linked else 'ON'), '-DCMAKE_BUILD_TYPE=Release'], check=True)
		subprocess.run([cmake, '--build', build, '--config', 'Release', '--parallel', str(args.jobs)], check=True)
		if not cross_linked:
			subprocess.run([ctest, '--test-dir', build, '-C', 'Release', '--output-on-failure', '--parallel', '1'], check=True)
		prefix = work / stem
		subprocess.run([cmake, '--install', build, '--config', 'Release', '--component', 'VeroScriptLua', '--prefix', prefix], check=True)
		candidate = work / archive_name
		archive_tree(prefix, candidate)
		verify_language_artifact(candidate, "Lua", version, repo=REPO)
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
		elif dumpbin is not None:
			check_windows_arm64_linkage(sdk, module, packaged_interop, source_interop.parent, dumpbin)
		else:
			if target.startswith('win-'):
				interpreter = sdk / 'bin/VeroScriptLuaInterpreter.exe'
			else:
				interpreter = next(path for path in (
					build / 'VeroScriptLuaInterpreter', build / 'Release/VeroScriptLuaInterpreter') if path.is_file())
			check_installation(sdk, module, interpreter, target, version, runner)
		artifact.hardlink_to(candidate)
	print(json.dumps({'artifact': artifact.name, 'sha256': digest(artifact), 'target': target, 'version': version,
		'interopArchiveSha256': interop_sha, 'runtimeArchiveSha256': runtime_sha, 'interopSha256': interop_binary_sha,
		'crossLinked': cross_linked, 'runtimeExecuted': execution != 'none', 'executionKind': execution,
		'minimumMacOS': minimum_macos}))


if __name__ == '__main__':
	main()
