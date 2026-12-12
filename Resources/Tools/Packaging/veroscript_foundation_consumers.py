# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build and run consumers of independently unpacked foundation SDKs."""
from pathlib import Path
import json
import os
import subprocess
import sys
import tempfile
import tarfile
import zipfile

from veroscript_modules import build_cache
from veroscript_release import scratch_directory
from veroscript_business_release import artifact_business
from veroscript_products import (ALL_FOUNDATION_BUSINESSES, ALL_FOUNDATION_MODULE_DIRECTORIES,
	FOUNDATION_BUSINESSES, FOUNDATION_MODULE_DIRECTORIES, MEDIA_BROWSER_BUSINESSES)
from veroscript_foundation import foundation_dependencies


def verify_foundation_consumers(repo, candidate, builds, selected, target, core_sdk=None, *, bindings=True, jobs=2, cpp_sdk=None):
	selected = [name for name in selected if name in ALL_FOUNDATION_BUSINESSES]
	if not selected:
		return
	has_bindings = bindings and any(name != 'Sdl3' and name not in MEDIA_BROWSER_BUSINESSES for name in selected)
	with tempfile.TemporaryDirectory(prefix='veroscript-foundation-独立 SDK-', dir=scratch_directory(repo)) as temporary:
		work = Path(temporary)
		prefixes, package_prefixes, package_versions = [], {}, {}
		for archive in sorted((candidate / 'modules').iterdir()):
			if archive.suffix == '.vspkg':
				continue
			if artifact_business(archive.name) not in selected:
				continue
			if archive.suffix == '.zip':
				with zipfile.ZipFile(archive) as reader:
					reader.extractall(work)
			else:
				with tarfile.open(archive) as reader:
					reader.extractall(work, filter='data')
			prefix = work / archive.name.removesuffix('.tar.gz').removesuffix('.zip')
			prefixes.append(prefix)
			package_prefixes[artifact_business(archive.name)] = prefix
			metadata = json.loads((prefix / 'veroscript-module.json').read_text(encoding='utf-8'))
			package_versions[metadata['business']] = metadata['version']
		if has_bindings:
			if core_sdk is None:
				raise ValueError('Foundation script SDK consumption requires --core-sdk')
			prefixes.append(Path(core_sdk).resolve())
		if bindings and 'Gui' in selected:
			if cpp_sdk is None:
				raise ValueError('Gui script SDK consumption requires --cpp-sdk')
			prefixes.append(Path(cpp_sdk).resolve())
		settings = build_cache(builds[selected[0]])
		cmake = settings.get('CMAKE_COMMAND', 'cmake')
		ctest = str(Path(cmake).with_name('ctest.exe' if target.startswith('win-') else 'ctest'))
		def configure_command(label, modules, search, script, *, framework_only=False):
			command = [cmake, '-S', str(repo / 'Resources/Tools/Packaging/Consumer/Foundation'), '-B', str(work / label),
					   '-G', settings['CMAKE_GENERATOR'], '-DCMAKE_BUILD_TYPE=Release',
					   '-DCMAKE_PREFIX_PATH=' + ';'.join(str(path) for path in search),
					   '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF', '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF',
					   '-DVEROSCRIPT_FOUNDATION_MODULES=' + ';'.join(modules),
					   '-DVEROSCRIPT_TEST_BINDINGS=' + ('ON' if script else 'OFF'),
					   '-DVEROSCRIPT_PACKAGING_PYTHON=' + sys.executable]
			command += ['-DVEROSCRIPT_REQUIRED_' + business + '_VERSION=' + value
				for business, value in package_versions.items()]
			if framework_only:
				command += ['-DVEROSCRIPT_TEST_GUI_FRAMEWORK_ONLY=ON']
			if core_sdk is not None:
				command += ['-DVEROSCRIPT_GUI_TEST_STDLIB=' + str(Path(core_sdk).resolve() / 'assets/stdlib')]
			if script and set(modules).difference(('Image', 'Font', 'Stb', 'FontBackend', *MEDIA_BROWSER_BUSINESSES)):
				info = json.loads((builds[selected[0]] / 'veroscript-foundation-Release.json').read_text(encoding='utf-8'))
				vm = info.get('TestVmBackend') or settings.get('VEROSCRIPT_TEST_VM_LIBRARY')
				if not vm or not Path(vm).is_file():
					raise ValueError('Foundation script consumers require an explicit matching test VM backend; rebuild with a VM backend or set VEROSCRIPT_TEST_VM_LIBRARY')
				command += ['-DVEROSCRIPT_MODULE_ROOT=' + str(repo.resolve()),
							'-DVEROSCRIPT_TEST_VM_LIBRARY=' + Path(vm).resolve().as_posix()]
			command += ['-DVEROSCRIPT_FOUNDATION_SOURCE_' + name.upper() + '=' + str(repo / directory)
						for name, directory in ALL_FOUNDATION_MODULE_DIRECTORIES.items()]
			for sdk_root_key in ('VEROSCRIPT_GSTREAMER_ROOT', 'VEROSCRIPT_CEF_ROOT', 'VEROSCRIPT_WEBVIEW2_ROOT'):
				sdk_root_val = settings.get(sdk_root_key)
				if sdk_root_val:
					command += [f'-D{sdk_root_key}:PATH={sdk_root_val}']
			if settings.get('CMAKE_GENERATOR_PLATFORM'):
				command += ['-A', settings['CMAKE_GENERATOR_PLATFORM']]
			return command

		def consume(label, modules, search, script):
			subprocess.run(configure_command(label, modules, search, script), check=True)
			build = work / label
			subprocess.run([cmake, '--build', str(build), '--config', 'Release', '--parallel', str(jobs)], check=True)
			test_env = os.environ.copy()
			if target.startswith('win-'):
				extra_bins = [str(Path(prefix) / 'bin') for prefix in search if (Path(prefix) / 'bin').is_dir()]
				gst_root = settings.get('VEROSCRIPT_GSTREAMER_ROOT')
				if gst_root:
					arch_tag = 'arm64' if target == 'win-arm64' else ('x86' if target == 'win-x86' else 'x86_64')
					pfiles = 'PFiles' if arch_tag == 'x86' else 'PFiles64'
					for cand_root in (
						Path(gst_root) / '1.0' / f'msvc_{arch_tag}',
						Path(gst_root) / pfiles / 'gstreamer' / '1.0' / f'msvc_{arch_tag}',
						Path(gst_root) / f'msvc_{arch_tag}',
						Path(gst_root),
					):
						if (cand_root / 'bin').is_dir():
							extra_bins.append(str(cand_root / 'bin'))
							plugin_dir = cand_root / 'lib' / 'gstreamer-1.0'
							if plugin_dir.is_dir() and 'GST_PLUGIN_PATH' not in test_env:
								test_env['GST_PLUGIN_PATH'] = str(plugin_dir)
							scanner = cand_root / 'libexec' / 'gstreamer-1.0' / 'gst-plugin-scanner.exe'
							if scanner.is_file() and 'GST_PLUGIN_SCANNER' not in test_env:
								test_env['GST_PLUGIN_SCANNER'] = str(scanner)
							break
				cef_root = settings.get('VEROSCRIPT_CEF_ROOT')
				if cef_root and (Path(cef_root) / 'Release').is_dir():
					extra_bins.append(str(Path(cef_root) / 'Release'))
				if extra_bins:
					test_env['PATH'] = os.pathsep.join(extra_bins) + os.pathsep + test_env.get('PATH', '')
			subprocess.run([ctest, '--test-dir', str(build), '-C', 'Release', '--output-on-failure', '--no-tests=error'],
						   check=True, env=test_env)

		if len(selected) > 1 or bindings:
			for business in selected:
				if business != 'Sdl3':
					needed, pending = {business}, [business]
					while pending:
						item = pending.pop()
						dependencies = set(foundation_dependencies(item, build_cache(builds[item]), False,
							windows=target.startswith('win-'))) - needed
						needed.update(dependencies)
						pending.extend(dependencies)
					consume('isolated ' + business, [business], [package_prefixes[name] for name in sorted(needed)], False)
		consume('consumer build', selected, prefixes, has_bindings)
		if 'Gui' in selected and 'RmlUi' in selected:
			subprocess.run(configure_command('legacy GUI discovery', ['Gui', 'RmlUi'], prefixes, bindings,
											framework_only=True), check=True)
			if bindings:
				pin = package_prefixes['RmlUi'] / 'lib/cmake/VeroScriptRmlUi/VeroScriptRmlUiRelease.cmake'
				original = pin.read_bytes()
				try:
					metadata = json.loads((package_prefixes['RmlUi'] / 'veroscript-module.json').read_text(encoding='utf-8'))
					identity = metadata['dependencyBuildIds']['CoreSDK'].encode('ascii')
					replacement = b'0' * 64 if identity != b'0' * 64 else b'1' * 64
					pin.write_bytes(original.replace(identity, replacement))
					probe = subprocess.run(configure_command('mismatched legacy GUI dependency', ['Gui', 'RmlUi'],
						prefixes, True, framework_only=True), capture_output=True, text=True, encoding='utf-8', errors='replace')
					if probe.returncode == 0 or 'version/build differs' not in probe.stdout + probe.stderr:
						raise ValueError('Legacy GUI discovery failed to check the RmlUi Core build')
				finally:
					pin.write_bytes(original)
		if 'Gui' in selected:
			pin = package_prefixes['Image'] / 'lib/cmake/VeroScriptImage/VeroScriptImageRelease.cmake'
			original = pin.read_bytes()
			try:
				pin.write_bytes(original + b'\nset(VeroScriptImage_PAYLOAD_ID "wrong-build")\n')
				probe = subprocess.run(configure_command('mismatched GUI dependency', ['Gui'], prefixes, False),
									   capture_output=True, text=True, encoding='utf-8', errors='replace')
				if probe.returncode == 0 or 'version/build differs' not in probe.stdout + probe.stderr:
					raise ValueError('Installed Gui SDK failed to reject a mismatched Image build')
			finally:
				pin.write_bytes(original)
		if 'Sdl3' in selected:
			pin = package_prefixes['Platform'] / 'lib/cmake/VeroScriptPlatform/VeroScriptPlatformRelease.cmake'
			original = pin.read_bytes()
			try:
				pin.write_bytes(original + b'\nset(VeroScriptPlatform_PAYLOAD_ID "wrong-build")\n')
				probe = subprocess.run(configure_command('mismatched dependency', ['Sdl3'], prefixes, False),
									   capture_output=True, text=True, encoding='utf-8', errors='replace')
				if probe.returncode == 0 or 'version/build differs' not in probe.stdout + probe.stderr:
					raise ValueError('Installed SDL3 SDK failed to reject a mismatched Platform build')
			finally:
				pin.write_bytes(original)
