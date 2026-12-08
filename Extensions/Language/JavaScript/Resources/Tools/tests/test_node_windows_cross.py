# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import importlib.util
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch


TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
spec = importlib.util.spec_from_file_location('node_sdk_packaging_test', TOOLS / 'package-node-sdks.py')
producer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(producer)
from node_windows_sdk import _node_imports


class WindowsArm64CrossTests(unittest.TestCase):
	def test_host_routing_keeps_native_and_apple_cross_builds(self):
		for target, host, apple_cross in (
			('win-x86', 'win32/ia32', False), ('win-x64', 'win32/x64', False),
			('win-arm64', 'win32/arm64', False), ('macos-arm64', 'darwin/arm64', False),
			('macos-arm64', 'darwin/x64', True)):
			with self.subTest(target=target, host=host):
				args = SimpleNamespace(target=target, cross_windows_arm64=None, cross_macos_arm64=apple_cross, cross_linux_arm64=None)
				producer.check_native_host(args, host)

	def test_windows_cross_requires_x64_host_and_arm64_target(self):
		args = SimpleNamespace(target='win-arm64', cross_windows_arm64=Path('node-release'), cross_macos_arm64=False, cross_linux_arm64=None)
		producer.check_native_host(args, 'win32/x64')
		for host in ('win32/ia32', 'win32/arm64', 'darwin/x64'):
			with self.subTest(host=host), self.assertRaisesRegex(ValueError, 'requires win-arm64'):
				producer.check_native_host(args, host)
		args.target = 'win-x64'
		with self.assertRaisesRegex(ValueError, 'requires win-arm64'):
			producer.check_native_host(args, 'win32/x64')
		args.target, args.cross_windows_arm64 = 'win-arm64', None
		with self.assertRaisesRegex(ValueError, 'expected win32/arm64'):
			producer.check_native_host(args, 'win32/x64')

	def test_windows_cross_selects_explicit_compiler_route(self):
		with TemporaryDirectory() as temporary, patch.object(producer.subprocess, 'run') as execute:
			root = Path(temporary)
			args = SimpleNamespace(target='win-arm64', cmake='cmake', jobs=1,
				cmake_generator='Visual Studio 18 2026', cmake_toolchain_file=None)
			producer.build_component(args, root, 'fixture', root / 'vs', [])
			configure = execute.call_args_list[0].args[0]
			index = configure.index('-A')
			self.assertEqual(configure[index + 1], 'ARM64')
			execute.reset_mock()
			args.cmake_generator, args.cmake_toolchain_file = 'Ninja', root / 'arm64.cmake'
			producer.build_component(args, root, 'fixture', root / 'ninja', [])
			configure = execute.call_args_list[0].args[0]
			self.assertNotIn('-A', configure)
			self.assertIn(f'-DCMAKE_TOOLCHAIN_FILE:FILEPATH={args.cmake_toolchain_file.as_posix()}', configure)

	def test_import_archive_checks_member_machine_and_library(self):
		def short_import(machine, target):
			strings = b'napi_type_tag_object\0' + target + b'\0'
			payload = struct.pack('<HHHHIIHH', 0, 0xffff, 0, machine, 0, len(strings), 0, 0) + strings
			return b'member'.ljust(48) + str(len(payload)).encode().ljust(10) + b'\x60\n' + payload + (b'\n' if len(payload) % 2 else b'')

		with TemporaryDirectory() as temporary:
			library = Path(temporary) / 'node.lib'
			matching = short_import(0xaa64, b'node.exe')
			library.write_bytes(b'!<arch>\n' + matching)
			self.assertEqual(_node_imports(library), {'napi_type_tag_object'})
			for machine, target in ((0x8664, b'node.exe'), (0xaa64, b'node.dll')):
				with self.subTest(machine=machine, target=target):
					library.write_bytes(b'!<arch>\n' + matching + short_import(machine, target))
					with self.assertRaisesRegex(ValueError, 'ARM64 node.exe'):
						_node_imports(library)


if __name__ == '__main__':
	unittest.main()
