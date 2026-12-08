# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import importlib.util
from pathlib import Path
from types import SimpleNamespace
import sys
import unittest
from unittest.mock import patch


TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
spec = importlib.util.spec_from_file_location('node_linux_packaging_test', TOOLS / 'package-node-sdks.py')
producer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(producer)
import node_linux_sdk


class LinuxArm64CrossTests(unittest.TestCase):
	def test_native_arm64_and_explicit_x64_cross_routes(self):
		args = SimpleNamespace(target='linux-arm64', cross_windows_arm64=None,
			cross_macos_arm64=False, cross_linux_arm64=None)
		producer.check_native_host(args, 'linux/arm64')
		with self.assertRaisesRegex(ValueError, 'expected linux/arm64'):
			producer.check_native_host(args, 'linux/x64')
		args.cross_linux_arm64 = Path('node-release')
		producer.check_native_host(args, 'linux/x64')
		for target, host in (('linux-arm64', 'linux/arm64'), ('linux-arm64', 'win32/x64'), ('linux-x64', 'linux/x64')):
			with self.subTest(target=target, host=host), self.assertRaisesRegex(ValueError, 'requires linux-arm64'):
				args.target = target
				producer.check_native_host(args, host)

	def test_elf_contract_parses_real_loader_tags_and_versioned_symbols(self):
		output = """ 0x0000000000000001 (NEEDED) Shared library: [libVeroScriptInterop.so]
 0x000000000000001d (RUNPATH) Library runpath: [$ORIGIN]
 8: 0000000000000000     0 FUNC GLOBAL DEFAULT  UND napi_get_version
 9: 0000000000000000     0 FUNC GLOBAL DEFAULT  UND vs_interop_get_abi_version@VeroScript_1
33: 0000000000001000    16 FUNC GLOBAL DEFAULT   11 napi_register_module_v1
34: 0000000000001020    16 FUNC GLOBAL DEFAULT   11 node_api_module_get_api_version_v1
"""
		with patch.object(node_linux_sdk, 'binary_prefix', return_value=b'elf'), \
				patch.object(node_linux_sdk, 'native_identity', return_value=('linux', 'arm64')), \
				patch.object(node_linux_sdk.subprocess, 'check_output', return_value=output) as readelf:
			exports, imports, tags = node_linux_sdk._elf_contract(Path('veroscript.node'))
			self.assertEqual(exports, {'napi_register_module_v1', 'node_api_module_get_api_version_v1'})
			self.assertEqual(imports, {'napi_get_version', 'vs_interop_get_abi_version'})
			self.assertEqual(tags['needed'], ['libVeroScriptInterop.so'])
			self.assertEqual(tags['runpath'], ['$ORIGIN'])
			self.assertEqual(readelf.call_args.kwargs['env']['LC_ALL'], 'C')

	def test_addon_requires_target_node_and_adjacent_interop(self):
		exports = {'napi_register_module_v1', 'node_api_module_get_api_version_v1'}
		imports = {'napi_get_version', 'vs_interop_get_abi_version'}
		interop = ({'vs_interop_get_abi_version'}, set(), {'soname': ['libVeroScriptInterop.so']})
		tags = {'needed': ['libVeroScriptInterop.so', 'libc.so.6'], 'runpath': ['$ORIGIN'], 'rpath': []}
		addon, library = Path('veroscript.node'), Path('libVeroScriptInterop.so')
		with patch.object(node_linux_sdk, '_elf_contract', side_effect=((exports, imports, tags), interop)):
			self.assertEqual(node_linux_sdk.verify_linux_arm64_addon(addon, library, {'napi_get_version'}),
				['libVeroScriptInterop.so', 'libc.so.6'])
		for wrong_tags, node in ((tags, set()), ({**tags, 'runpath': ['/host/lib']}, {'napi_get_version'}),
								({**tags, 'needed': ['libc.so.6']}, {'napi_get_version'})):
			with self.subTest(wrong_tags=wrong_tags, node=node), \
					patch.object(node_linux_sdk, '_elf_contract', side_effect=((exports, imports, wrong_tags), interop)), \
					self.assertRaisesRegex(ValueError, 'selected Node and adjacent Interop'):
				node_linux_sdk.verify_linux_arm64_addon(addon, library, node)
		with patch.object(node_linux_sdk, '_elf_contract', return_value=(set(), set(), tags)), \
				self.assertRaisesRegex(ValueError, 'standalone executable'):
			node_linux_sdk.verify_linux_arm64_aot(Path('veroscript-aot'))


if __name__ == '__main__':
	unittest.main()
