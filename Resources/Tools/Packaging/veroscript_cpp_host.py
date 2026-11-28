# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Stage and verify the optional desktop C++ shared host in the C++ SDK."""
import argparse
import hashlib
import os
from pathlib import Path, PurePosixPath
import re
import subprocess

from veroscript_products import NATIVE_TARGETS


CPP_HOST_OPTION = 'VEROSCRIPT_BUILD_CPP_HOST_LIBRARY'
CPP_HOST_HEADER = 'VeroScriptCppHost.h'
CPP_SOURCE = 'Extensions/Language/Cpp/VeroScriptCpp'
SHARED_HOST_LIBRARY = {
	'windows': 'bin/VeroScriptCppHost.dll',
	'linux': 'lib/libVeroScriptCppHost.so',
	'macos': 'lib/libVeroScriptCppHost.dylib',
}
HOST_EXPORT = 'lib/cmake/VeroScriptCppHost/VeroScriptCppHost'
EXECUTION_EXPORT = 'lib/cmake/VeroScriptExecutionContract/VeroScriptExecutionContract'


def contains_cpp_host(paths):
	return any(part.casefold().startswith(('veroscriptcpphost', 'libveroscriptcpphost'))
			   for path in paths for part in PurePosixPath(path).parts)


def stage_cpp_runtime(repo, build, runtime, symbols, target):
	from veroscript_jit import build_cache, cmake_enabled
	from veroscript_paths import module_root
	from veroscript_release import binary_prefix, copy_tree, native_identity

	copy_tree(module_root(repo) / CPP_SOURCE / 'Public', runtime / 'include/Cpp', exclude_root=(CPP_HOST_HEADER,))
	settings = build_cache(build)
	if not cmake_enabled(settings, CPP_HOST_OPTION):
		return
	cmake = settings.get('CMAKE_COMMAND', 'cmake')
	for component in ('VeroScriptExecutionContract', 'VeroScriptCppHost'):
		subprocess.run([cmake, '--install', str(build), '--config', 'Release', '--prefix', str(runtime),
						'--component', component], check=True)
	identity = NATIVE_TARGETS[target]
	library = runtime / SHARED_HOST_LIBRARY[identity[0]]
	if not library.is_file() or native_identity(binary_prefix(library)) != identity:
		raise ValueError('Missing or wrong-target C++ shared host: ' + str(library))
	if identity[0] == 'windows':
		from veroscript_pdb import export_windows_symbols
		inputs = [folder / library.name for folder in (build / 'bin/Release', build / 'bin')]
		source = next((path for path in inputs if path.is_file()), None)
		if source is None:
			raise ValueError('Missing original C++ shared host DLL in the build')
		files, _ = export_windows_symbols(source, library, symbols,
										  {'buildDirectory': str(build), 'pdbCandidates': [str(source.with_suffix('.pdb'))]})
		if not files:
			raise ValueError('Missing paired C++ shared host PDB')


def verify_cpp_host_payload(entries, identity, *, native_version=None):
	"""Check the shared library, execution contract and CMake imports as one unit."""
	if not contains_cpp_host(entries):
		return False
	from veroscript_release import native_identity, verify_windows_runtime

	platform = identity[0]
	library = SHARED_HOST_LIBRARY[platform]
	headers = ['include/Cpp/' + name for name in (CPP_HOST_HEADER, 'VeroScriptHost.h')]
	imports = [library]
	if platform == 'windows':
		imports.append('lib/VeroScriptCppHost.lib')
	required = [*headers, *imports, 'include/Script/VeroScriptJitBuild.h',
				'include/Script/VeroScriptNativeExtensionLoader.h', 'include/Script/VeroScriptRun.h',
				'include/Script/VeroScriptConsole.h', HOST_EXPORT + 'Targets-release.cmake']
	for export in (HOST_EXPORT, EXECUTION_EXPORT):
		required.extend(export + suffix for suffix in ('Config.cmake', 'ConfigVersion.cmake', 'Targets.cmake'))
	for path in required:
		if not entries.get(path, (b'', 0))[0]:
			raise ValueError('Incomplete C++ shared host payload: ' + path)
	if native_identity(entries[library][0][:4096]) != identity:
		raise ValueError('C++ shared host target architecture mismatch')
	if platform == 'windows':
		if not entries['lib/VeroScriptCppHost.lib'][0].startswith(b'!<arch>\n'):
			raise ValueError('Invalid C++ shared host import library')
		verify_windows_runtime(entries, identity)

	versions = [re.findall(rb'^set\(PACKAGE_VERSION "(\d+\.\d+\.\d+)"\)\r?$', entries[export + 'ConfigVersion.cmake'][0], re.M)
				for export in (HOST_EXPORT, EXECUTION_EXPORT)]
	if len(versions[0]) != 1 or versions[0] != versions[1]:
		raise ValueError('C++ shared host and execution contract native versions differ')
	if native_version is not None and versions[0] != [native_version.encode('ascii')]:
		raise ValueError('C++ shared host native version differs from the release')
	dependency = b'find_dependency(VeroScriptExecutionContract ' + versions[0][0] + b' EXACT CONFIG)'
	layout = ''.join(hashlib.sha256(entries[path][0].replace(b'\r\n', b'\n')).hexdigest() for path in headers)
	expected_layout = hashlib.sha256(layout.encode('ascii')).hexdigest().encode('ascii')
	if (dependency not in entries[HOST_EXPORT + 'Config.cmake'][0]
			or expected_layout not in entries[HOST_EXPORT + 'Targets.cmake'][0]
			or any(b'${_IMPORT_PREFIX}/' + path.encode() not in entries[HOST_EXPORT + 'Targets-release.cmake'][0] for path in imports)):
		raise ValueError('C++ shared host CMake dependency, layout or import mismatch')
	return True


def verify_cpp_host_consumer(repo, build, runtime, work, target, jobs=2):
	if not (runtime / (HOST_EXPORT + 'Config.cmake')).is_file():
		return
	from veroscript_jit import build_cache
	from veroscript_paths import module_root

	settings = build_cache(build)
	cmake = settings.get('CMAKE_COMMAND', 'cmake')
	ctest = Path(cmake).with_name('ctest.exe' if os.name == 'nt' else 'ctest')
	source = module_root(repo) / CPP_SOURCE / 'Resources/Tests/SharedHost'
	generator = settings['CMAKE_GENERATOR']
	arguments = [cmake, '-S', str(source), '-B', str(work), '-G', generator, '-DCMAKE_BUILD_TYPE=Release',
		f"-DCMAKE_CXX_STANDARD={settings.get('CMAKE_CXX_STANDARD', '17')}",
		f'-DVeroScriptCppHost_DIR={runtime / HOST_EXPORT.rsplit("/", 1)[0]}',
		f'-DVeroScriptExecutionContract_DIR={runtime / EXECUTION_EXPORT.rsplit("/", 1)[0]}']
	for key, option in (('CMAKE_GENERATOR_PLATFORM', '-A'), ('CMAKE_GENERATOR_TOOLSET', '-T')):
		if settings.get(key):
			arguments += [option, settings[key]]
	if not generator.startswith('Visual Studio') and generator != 'Xcode' and settings.get('CMAKE_CXX_COMPILER'):
		arguments.append('-DCMAKE_CXX_COMPILER=' + settings['CMAKE_CXX_COMPILER'])
	if generator.startswith('Ninja') and settings.get('CMAKE_MAKE_PROGRAM'):
		arguments.append('-DCMAKE_MAKE_PROGRAM=' + settings['CMAKE_MAKE_PROGRAM'])
	subprocess.run(arguments, check=True)
	subprocess.run([cmake, '--build', str(work), '--config', 'Release', '--parallel', str(jobs)], check=True)
	env = os.environ.copy()
	if target.startswith('win-'):
		env['PATH'] = str(runtime / 'bin') + os.pathsep + env.get('PATH', '')
	subprocess.run([str(ctest), '--test-dir', str(work), '-C', 'Release', '--output-on-failure', '--no-tests=error'],
				   check=True, env=env)


if __name__ == '__main__':
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--repo-root', type=Path, required=True)
	parser.add_argument('--build', type=Path, required=True)
	parser.add_argument('--runtime', type=Path, required=True)
	parser.add_argument('--target', choices=NATIVE_TARGETS, required=True)
	group = parser.add_mutually_exclusive_group(required=True)
	group.add_argument('--symbols', type=Path)
	group.add_argument('--consumer-work', type=Path)
	args = parser.parse_args()
	if args.consumer_work:
		verify_cpp_host_consumer(args.repo_root, args.build, args.runtime, args.consumer_work, args.target)
	else:
		stage_cpp_runtime(args.repo_root, args.build, args.runtime, args.symbols, args.target)
