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
	defaults = dict(cross_windows_x86=False, cross_windows_arm64=False, cross_linux_arm64=False,
		cross_macos_arm64=False, mobile=None, ndk=None, generator=None, toolchain=None, sysroot=None, dumpbin=None)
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
		self.assertEqual(release.cross_options(parser, options(cross_windows_x86=True), 'win-x64'),
			('win-x86', ['-A', 'Win32'], (), None))
		self.assertEqual(release.cross_options(parser,
			options(cross_windows_x86=True, generator='Visual Studio 18 2026'), 'win-x64'),
			('win-x86', ['-G', 'Visual Studio 18 2026', '-A', 'Win32'], (), None))
		self.assertEqual(release.cross_options(parser, options(cross_macos_arm64=True), 'macos-x64'),
			('macos-arm64', [], (), None))
		for host, args in (('win-arm64', options(cross_windows_arm64=True)),
				('win-arm64', options(cross_windows_x86=True)),
				('win-x64', options(cross_windows_x86=True, generator='Ninja')),
				('win-x64', options(cross_windows_arm64=True, generator='Visual Studio 18 2026')),
				('linux-x64', options(cross_linux_arm64=True)),
				('linux-x64', options(sysroot=Path('/somewhere'))),
				('win-x64', options(ndk=Path('/some/ndk')))):
			with self.subTest(host=host, args=args), contextlib.redirect_stderr(io.StringIO()):
				with self.assertRaises(SystemExit):
					release.cross_options(parser, args, host)

	def test_mobile_slice_cmake_args_and_package_mobile(self):
		import tarfile
		with tempfile.TemporaryDirectory() as directory:
			root = Path(directory)
			ndk = root / 'ndk'
			(ndk / 'build/cmake').mkdir(parents=True)
			(ndk / 'build/cmake/android.toolchain.cmake').write_text('# toolchain\n', encoding='utf-8')
			(ndk / 'source.properties').write_text('Pkg.Revision = 28.2.13676358\n', encoding='utf-8')
			strip_bin = ndk / 'toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip'
			strip_bin.parent.mkdir(parents=True)
			strip_bin.write_text('#!/bin/sh\n', encoding='utf-8')
			interop = root / 'interop'
			(interop / 'lib/cmake/VeroScriptInterop').mkdir(parents=True)
			(interop / 'lib/cmake/VeroScriptInterop/VeroScriptInteropConfig.cmake').write_text('# interop\n', encoding='utf-8')
			lua_src_dir = root / 'lua-5.4.9/src'
			lua_src_dir.mkdir(parents=True)
			(lua_src_dir / 'lua.h').write_text('#define LUA_VERSION_NUM 504\n', encoding='utf-8')
			lua_tar = root / 'lua-5.4.9.tar.gz'
			with tarfile.open(lua_tar, 'w:gz') as archive:
				archive.add(root / 'lua-5.4.9', arcname='lua-5.4.9')

			android_flags = release.mobile_slice_cmake_args('android', 'android-arm64-v8a', interop, lua_src_dir, ndk=ndk)
			self.assertIn('-DVEROSCRIPT_LUA_STATIC=ON', android_flags)
			self.assertIn('-DANDROID_ABI=arm64-v8a', android_flags)
			self.assertIn('-DANDROID_PLATFORM=android-26', android_flags)
			self.assertIn('-DANDROID_STL=c++_shared', android_flags)

			ios_sim_flags = release.mobile_slice_cmake_args('ios', 'ios-simulator-x64', interop, lua_src_dir)
			self.assertIn('-DVEROSCRIPT_LUA_STATIC=ON', ios_sim_flags)
			self.assertIn('-DCMAKE_SYSTEM_NAME=iOS', ios_sim_flags)
			self.assertIn('-DCMAKE_OSX_SYSROOT=iphonesimulator', ios_sim_flags)
			self.assertIn('-DCMAKE_OSX_ARCHITECTURES=x86_64', ios_sim_flags)
			self.assertIn('-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0', ios_sim_flags)

			def minimal_ar(payload: bytes) -> bytes:
				hdr = ('lua.o/'.ljust(16) + '0'.ljust(12) + '0'.ljust(6) + '0'.ljust(6)
					+ '100644'.ljust(8) + str(len(payload)).ljust(10) + '`\n').encode('ascii')
				return b'!<arch>\n' + hdr + payload + (b'\n' if len(payload) & 1 else b'')

			def fake_obj(target: str, slice_name: str) -> bytes:
				if target == 'android':
					machine = 183 if 'arm64' in slice_name else 62
					data = bytearray(64)
					data[:7] = b'\x7fELF\x02\x01\x01'
					struct.pack_into('<HHI', data, 16, 1, machine, 1)
					return bytes(data)
				cpu = 0x1000007 if 'x64' in slice_name else 0x100000C
				plat = 7 if 'simulator' in slice_name else 2
				return struct.pack('<IIIIIIIIIIIIII', 0xFEEDFACF, cpu, 0, 1, 1, 24, 0, 0,
					0x32, 24, plat, 15 << 16, 18 << 16, 0)

			for target in ('android', 'ios'):
				out_root = root / f'out-{target}'
				def fake_run(cmd, check=True, **kwargs):
					if '--install' in cmd:
						prefix = Path(cmd[cmd.index('--prefix') + 1])
						slice_name = prefix.name
						(prefix / 'lib/cmake/VeroScriptLua').mkdir(parents=True, exist_ok=True)
						(prefix / 'include/VeroScriptLua').mkdir(parents=True, exist_ok=True)
						(prefix / 'lib/libVeroScriptLua.a').write_bytes(minimal_ar(fake_obj(target, slice_name)))
						(prefix / 'lib/liblua54.a').write_bytes(minimal_ar(fake_obj(target, slice_name)))
						(prefix / 'include/VeroScriptLua/VeroScriptLua.h').write_text('#pragma once\n', encoding='utf-8')
						(prefix / 'lib/cmake/VeroScriptLua/VeroScriptLuaConfig.cmake').write_text('# cfg\n', encoding='utf-8')
						(prefix / 'lib/cmake/VeroScriptLua/VeroScriptLuaConfigVersion.cmake').write_text('set(PACKAGE_VERSION "0.6.1")\n', encoding='utf-8')
						(prefix / 'lib/cmake/VeroScriptLua/VeroScriptLuaTargets.cmake').write_text('# targets\n', encoding='utf-8')

				parser = argparse.ArgumentParser()
				mobile_args = options(
					mobile=target,
					interop=interop,
					runtime=None,
					lua_source=lua_tar,
					out_root=out_root,
					cmake='cmake',
					jobs=1,
					ndk=ndk if target == 'android' else None,
				)
				with (patch.object(release, 'resolve_program', return_value=Path('cmake')),
						patch.object(release.subprocess, 'run', side_effect=fake_run),
						contextlib.redirect_stdout(io.StringIO()) as buf):
					release.package_mobile(parser, mobile_args, '0.6.1')
				expected_zip = out_root / f'VeroScriptLuaMobileSDK-0.6.1-{target}.zip'
				self.assertTrue(expected_zip.is_file())
				self.assertIn(expected_zip.name, buf.getvalue())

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
