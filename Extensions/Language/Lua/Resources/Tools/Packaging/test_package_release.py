# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import argparse
import contextlib
import io
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import package_release as release


def options(**overrides):
	defaults = dict(cross_windows_arm64=False, cross_linux_arm64=False, cross_macos_arm64=False,
		generator=None, toolchain=None, sysroot=None, dumpbin=None)
	return argparse.Namespace(**(defaults | overrides))


def pe(path, machine=0xaa64):
	header = bytearray(70)
	header[:2] = b'MZ'
	struct.pack_into('<I', header, 60, 64)
	struct.pack_into('<4sH', header, 64, b'PE\0\0', machine)
	path.parent.mkdir(parents=True, exist_ok=True)
	path.write_bytes(header)
	return path


class PackagingTests(unittest.TestCase):
	def test_cross_options(self):
		parser = argparse.ArgumentParser()
		dumpbin = Path('known-dumpbin')
		qemu = Path('/usr/bin/qemu-aarch64')
		with tempfile.TemporaryDirectory() as directory:
			sysroot = Path(directory).resolve()
			toolchain = sysroot / 'toolchain.cmake'
			toolchain.touch()
			with patch.object(release, 'resolve_program', side_effect=[dumpbin, qemu]):
				win, flags, runner, executable = release.cross_options(parser, options(cross_windows_arm64=True), 'win-x64')
				self.assertEqual((win, flags[:2], runner, executable), ('win-arm64', ['-G', 'Ninja'], (), dumpbin))
				self.assertTrue(flags[2].endswith('windows-arm64-msvc.cmake'))
				linux, flags, runner, executable = release.cross_options(parser,
					options(cross_linux_arm64=True, toolchain=toolchain, sysroot=sysroot), 'linux-x64')
				self.assertEqual((linux, runner, executable), ('linux-arm64', (qemu, '-L', sysroot), None))
				self.assertIn(f'-DCMAKE_TOOLCHAIN_FILE={toolchain}', flags)
				self.assertIn('-DVEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER=ON', flags)
		self.assertEqual(release.cross_options(parser, options(), 'win-arm64'), ('win-arm64', [], (), None))
		self.assertEqual(release.cross_options(parser, options(cross_macos_arm64=True), 'macos-x64'),
			('macos-arm64', [], (), None))
		for host, args in (('win-arm64', options(cross_windows_arm64=True)),
				('win-x64', options(cross_windows_arm64=True, generator='Visual Studio 18 2026')),
				('linux-x64', options(cross_linux_arm64=True)),
				('linux-x64', options(sysroot=Path('/somewhere')))):
			with self.subTest(host=host, args=args), contextlib.redirect_stderr(io.StringIO()):
				with self.assertRaises(SystemExit):
					release.cross_options(parser, args, host)

	def test_windows_output_and_imports(self):
		with tempfile.TemporaryDirectory() as directory:
			sdk = Path(directory)
			bin_dir = sdk / 'bin'
			module_dir = sdk / 'lib/lua/5.4'
			source = sdk / 'sdk/bin'
			module = pe(module_dir / 'veroscript.dll')
			interop = pe(module_dir / 'VeroScriptInterop.dll')
			loader = pe(bin_dir / 'VeroScriptLuaInterpreter.exe')
			lua = pe(bin_dir / 'lua54.dll')
			pe(source / 'vcruntime140.dll')
			for path in (bin_dir, module_dir):
				pe(path / 'vcruntime140.dll')
				notice = path / 'licenses/MicrosoftVisualCpp/NOTICE.txt'
				notice.parent.mkdir(parents=True)
				notice.write_text('Runtime notice', encoding='utf-8')

			imports = {module: ['LUA54.dll', 'VeroScriptInterop.dll', 'VCRUNTIME140.dll'],
				loader: ['lua54.dll'], lua: ['VCRUNTIME140.dll'], interop: ['VCRUNTIME140.dll']}

			def dump(command, *, text):
				if command[2] == '/exports':
					return '\n      1    0 00001000 luaopen_veroscript\n'
				return '\n    KERNEL32.dll\n' + ''.join(f'    {dll}\n' for dll in imports.get(command[3], []))

			with patch.object(release.subprocess, 'check_output', side_effect=dump) as dumpbin:
				release.check_windows_arm64_linkage(sdk, module, interop, source, Path('dumpbin'))
				self.assertEqual(dumpbin.call_count, 7)
				imports[loader] = ['LUA53.dll']
				with self.assertRaisesRegex(ValueError, 'Unexpected DLL dependencies'):
					release.check_windows_arm64_linkage(sdk, module, interop, source, Path('dumpbin'))
				imports[loader] = ['LUA54.dll', 'missing.dll']
				with self.assertRaisesRegex(ValueError, 'Unpackaged Lua dependency'):
					release.check_windows_arm64_linkage(sdk, module, interop, source, Path('dumpbin'))
				pe(lua, 0x8664)
				with self.assertRaisesRegex(ValueError, 'Unexpected package architecture'):
					release.check_windows_arm64_linkage(sdk, module, interop, source, Path('dumpbin'))

	def test_qemu_runs_both_checks_against_the_unpacked_sdk(self):
		sdk = Path('/unpacked/lua-sdk')
		module = sdk / 'lib/lua/5.4/veroscript.so'
		interpreter = Path('/build/VeroScriptLuaInterpreter')
		runner = (Path('/usr/bin/qemu-aarch64'), '-L', Path('/target/sysroot'))
		with (patch.object(release, 'require_native') as identity,
				patch.object(release.subprocess, 'run') as smoke,
				patch.object(release.subprocess, 'check_output', return_value='0.4.1\n') as version,
				patch.dict(os.environ, {'LD_LIBRARY_PATH': '/host/lib', 'QEMU_SET_ENV': 'X=Y'})):
			release.check_installation(sdk, module, interpreter, 'linux-arm64', '0.4.1', runner)
		identity.assert_called_once_with(interpreter, 'linux-arm64')
		for check in (smoke, version):
			self.assertEqual(check.call_args.args[0][:4], [*runner, interpreter])
			self.assertEqual(check.call_args.kwargs['cwd'], sdk)
			env = check.call_args.kwargs['env']
			self.assertNotIn('LD_LIBRARY_PATH', env)
			self.assertNotIn('QEMU_SET_ENV', env)
			self.assertEqual(env['LUA_CPATH'], (module.parent / '?.so').as_posix())


if __name__ == '__main__':
	unittest.main()
