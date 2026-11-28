# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from installer_fixtures import installer_apphost
from test_veroscript_release import elf, pe
from veroscript_cpp_host import (CPP_HOST_HEADER, CPP_HOST_OPTION, CPP_SOURCE, EXECUTION_EXPORT, HOST_EXPORT,
	stage_cpp_runtime, verify_cpp_host_payload)
from veroscript_foundation import cpp_contract
from veroscript_installer import _verify_payload_manifest, verify_installer_download
from veroscript_mobile_native import verify_native_cmake_sdk
from veroscript_products import NATIVE_TARGETS, installer_filename
from veroscript_release import WINDOWS_RUNTIME_DLLS, digest


def cpp_installer_payload(files, target):
	platform, architecture = NATIVE_TARGETS[target]
	manifest = {'schemaVersion': 1, 'profileId': 'cpp', 'productId': 'dev.veroscript.cpp',
		'productVersion': '0.1.2', 'platform': platform, 'architecture': architecture,
		'components': [{'id': 'cpp-runtime', 'payloadDirectory': 'payload', 'files': [
			{'path': path, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
			for path, data in files.items()]}]}
	payload = io.BytesIO()
	with zipfile.ZipFile(payload, 'w') as archive:
		archive.writestr('manifest.json', json.dumps(manifest))
		for path, data in files.items():
			archive.writestr('payload/' + path, data)
	return payload


class CppHostPackagingTests(unittest.TestCase):
	def test_desktop_header_staging_follows_the_build_option(self):
		with tempfile.TemporaryDirectory() as directory:
			repo = Path(directory)
			marker = repo / 'VeroScript/Public/VeroScriptVersion.h'
			marker.parent.mkdir(parents=True)
			marker.touch()
			public = repo / CPP_SOURCE / 'Public'
			public.mkdir(parents=True)
			(public / 'VeroScriptHost.h').write_bytes(b'host')
			(public / CPP_HOST_HEADER).write_bytes(b'shared host')
			build = repo / 'build'
			build.mkdir()
			cache = build / 'CMakeCache.txt'
			for option in ('OFF', 'ON'):
				with self.subTest(option=option):
					cache.write_text(f'{CPP_HOST_OPTION}:BOOL={option}\n', encoding='utf-8')
					runtime = repo / option

					def install(arguments, **_):
						self.assertEqual(arguments[1:3], ['--install', str(build)])
						self.assertEqual(arguments[arguments.index('--prefix') + 1], str(runtime))
						if arguments[-1] == 'VeroScriptCppHost':
							(runtime / 'lib').mkdir()
							(runtime / 'lib/libVeroScriptCppHost.so').write_bytes(elf())
							(runtime / 'include/Cpp' / CPP_HOST_HEADER).write_bytes(b'shared host')

					with patch('veroscript_cpp_host.subprocess.run', side_effect=install) as runner:
						stage_cpp_runtime(repo, build, runtime, repo / 'symbols', 'linux-x64')
					self.assertTrue((runtime / 'include/Cpp/VeroScriptHost.h').is_file())
					self.assertEqual((runtime / 'include/Cpp' / CPP_HOST_HEADER).is_file(), option == 'ON')
					self.assertEqual([call.args[0][-1] for call in runner.call_args_list],
						['VeroScriptExecutionContract', 'VeroScriptCppHost'] if option == 'ON' else [])

	def test_shared_host_must_ship_the_matching_contract_and_import(self):
		headers = {f'include/Cpp/{CPP_HOST_HEADER}': b'shared host', 'include/Cpp/VeroScriptHost.h': b'host'}
		parts = {
			**headers, 'include/Script/VeroScriptJitBuild.h': b'ABI',
			'include/Script/VeroScriptNativeExtensionLoader.h': b'loader',
			'include/Script/VeroScriptRun.h': b'run', 'include/Script/VeroScriptConsole.h': b'console',
			'lib/libVeroScriptCppHost.so': elf(),
			HOST_EXPORT + 'Config.cmake': b'find_dependency(VeroScriptExecutionContract 0.1.2 EXACT CONFIG)',
			HOST_EXPORT + 'Targets-release.cmake': b'${_IMPORT_PREFIX}/lib/libVeroScriptCppHost.so',
			EXECUTION_EXPORT + 'Config.cmake': b'contract',
			EXECUTION_EXPORT + 'Targets.cmake': b'contract exports',
		}
		for export in (HOST_EXPORT, EXECUTION_EXPORT):
			parts[export + 'ConfigVersion.cmake'] = b'set(PACKAGE_VERSION "0.1.2")\n'
		layout = ''.join(hashlib.sha256(data).hexdigest() for data in headers.values())
		parts[HOST_EXPORT + 'Targets.cmake'] = hashlib.sha256(layout.encode()).hexdigest().encode()
		entries = {path: (data, 0o644) for path, data in parts.items()}
		self.assertTrue(verify_cpp_host_payload(entries, ('linux', 'x64'), native_version='0.1.2'))
		self.assertFalse(verify_cpp_host_payload({'include/Cpp/VeroScriptHost.h': (b'host', 0o644)}, ('linux', 'x64')))
		for member, content, error in (
				(EXECUTION_EXPORT + 'Targets.cmake', b'', 'Incomplete'),
				(HOST_EXPORT + 'Targets.cmake', b'different layout', 'layout or import'),
				(EXECUTION_EXPORT + 'ConfigVersion.cmake', b'set(PACKAGE_VERSION "0.1.1")', 'native versions differ'),
				('lib/libVeroScriptCppHost.so', elf('arm64'), 'architecture mismatch')):
			with self.subTest(member=member):
				with self.assertRaisesRegex(ValueError, error):
					verify_cpp_host_payload(entries | {member: (content, 0o644)}, ('linux', 'x64'))

		entries.pop('lib/libVeroScriptCppHost.so')
		imports = ['bin/VeroScriptCppHost.dll', 'lib/VeroScriptCppHost.lib']
		entries[HOST_EXPORT + 'Targets-release.cmake'] = (
			'\n'.join('${_IMPORT_PREFIX}/' + path for path in imports).encode(), 0o644)
		entries[imports[0]] = (pe(0x8664), 0o644)
		entries[imports[1]] = (b'!<arch>\n', 0o644)
		for library in WINDOWS_RUNTIME_DLLS:
			entries['bin/' + library] = (pe(0x8664), 0o644)
		notice = 'bin/licenses/MicrosoftVisualCpp/NOTICE.txt'
		entries[notice] = (b'notice', 0o644)
		self.assertTrue(verify_cpp_host_payload(entries, ('windows', 'x64'), native_version='0.1.2'))
		with tempfile.TemporaryDirectory() as directory:
			program = Path(directory) / installer_filename('Cpp', '0.1.2', 'win-x64')
			payload = cpp_installer_payload({path: data for path, (data, _) in entries.items()}, 'win-x64')
			program.write_bytes(installer_apphost(pe(0x8664), payload.getvalue()))
			arguments = (program, 'Cpp', '0.1.2', 'win-x64', digest(program))
			verify_installer_download(*arguments, native_version='0.1.2')
			with self.assertRaisesRegex(ValueError, 'native version differs from the release'):
				verify_installer_download(*arguments, native_version='0.1.1')
		entries.pop(notice)
		with self.assertRaisesRegex(ValueError, 'Missing Windows runtime notice'):
			verify_cpp_host_payload(entries, ('windows', 'x64'))

	def test_gui_accepts_the_static_cpp_sdk_without_the_optional_header(self):
		with tempfile.TemporaryDirectory() as directory:
			repo = Path(directory)
			public = repo / CPP_SOURCE / 'Public'
			installed = repo / 'sdk/include/Cpp'
			for folder in (public, installed):
				folder.mkdir(parents=True)
				(folder / 'VeroScriptHost.h').write_bytes(b'host')
			(public / CPP_HOST_HEADER).write_bytes(b'optional header')
			config = repo / 'sdk/lib/cmake/VeroScriptCpp/VeroScriptCppConfig.cmake'
			config.parent.mkdir(parents=True)
			build_id = 'a' * 64
			config.write_text(f'set(VeroScriptCpp_BUILD_ID "{build_id}")\nset(VeroScriptCpp_VERSION "0.1.2")\n', encoding='utf-8')
			library = repo / 'sdk/lib/VeroScriptCpp.lib'
			library.write_bytes(b'cpp library')
			self.assertEqual(cpp_contract(repo, {'Cpp': library}, repo / 'sdk', 'win-x64', {'buildId': build_id}),
				{'version': '0.1.2', 'buildId': build_id})

	def test_installer_rejects_shared_header_without_the_runtime(self):
		relative = 'include/Cpp/' + CPP_HOST_HEADER
		payload = cpp_installer_payload({relative: b'shared host header'}, 'linux-x64')
		with self.assertRaisesRegex(ValueError, r'Incomplete C\+\+ shared host payload'):
			_verify_payload_manifest(payload, 'linux-x64', 'Cpp', '0.1.2')

	def test_mobile_sdk_rejects_a_resealed_desktop_shared_header(self):
		with tempfile.TemporaryDirectory() as directory:
			sdk = Path(directory)
			relative = 'slices/android-arm64-v8a/include/Cpp/' + CPP_HOST_HEADER
			path = sdk / relative
			path.parent.mkdir(parents=True)
			path.write_bytes(b'shared host header')
			(sdk / 'mobile-native-sdk.json').write_text(json.dumps({'schemaVersion': 1,
				'files': {relative: hashlib.sha256(path.read_bytes()).hexdigest()}}), encoding='utf-8')
			with self.assertRaisesRegex(ValueError, r'Desktop C\+\+ shared host'):
				verify_native_cmake_sdk(sdk, 'Cpp', 'android', '0.1.2', require_consumer=False)
