# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Keep stale stages and incompatible CPython ABIs out of desktop releases."""
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

TOOLS=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(TOOLS))
from veroscript_mobile_release import load_tool
from veroscript_release import digest, host_target
from veroscript_business_release import load_versions
from veroscript_desktop_cross_wheels import compiler_arguments,verify_target_python_abi,stage_extension


class DesktopCrossStagingTests(unittest.TestCase):
	def test_nonempty_work_is_rejected_without_touching_either_directory(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			repo=Path(temporary)
			output=repo/'.tmp/candidate'
			work=repo/'.tmp/work'
			work.mkdir(parents=True)
			marker=work/'old-platform.dll'
			marker.write_bytes(b'preserve the previous input')
			args=SimpleNamespace(repo_root=repo,build_directory=repo/'build',target='win-arm64',output=output,work_directory=work)
			settings={'CMAKE_HOME_DIRECTORY':str(repo),'VS_VEROSCRIPT_CSHARP_VERSION':'0.1.1',
				'VEROSCRIPT_INTEROP_DEFAULT_VM':'ON','VEROSCRIPT_BUILD_APPLICATION':'ON'}
			versions={'businesses':{'CSharp':'0.1.1'},'nativeVersion':'0.1.1'}
			with patch.object(entry,'build_cache',return_value=settings), patch.object(entry,'load_versions',return_value=versions), \
					patch.object(entry,'safe_output',side_effect=lambda repo,path,**kw:path):
				with self.assertRaisesRegex(ValueError,'work directory must be empty'):
					entry.DesktopCrossRelease(args)
			self.assertEqual(marker.read_bytes(),b'preserve the previous input')
			self.assertFalse(output.exists())

	def test_cross_rejects_csharp_build_version_mismatch_before_staging(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			repo=Path(temporary)
			output=repo/'.tmp/candidate'
			work=repo/'.tmp/work'
			args=SimpleNamespace(repo_root=repo,build_directory=repo/'build',target='win-arm64',output=output,work_directory=work)
			settings={'CMAKE_HOME_DIRECTORY':str(repo),'VS_VEROSCRIPT_CSHARP_VERSION':'0.1.1'}
			versions={'businesses':{'CSharp':'0.1.2'},'nativeVersion':'0.1.1'}
			with patch.object(entry,'build_cache',return_value=settings), patch.object(entry,'load_versions',return_value=versions), \
					patch.object(entry,'safe_output',side_effect=lambda repo,path,**kw:path):
				with self.assertRaisesRegex(ValueError,'C# build/package version mismatch'):
					entry.DesktopCrossRelease(args)
			self.assertFalse(output.exists())
			self.assertFalse(work.exists())

	def test_incompatible_desktop_build_is_rejected_before_staging(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			repo=Path(temporary)
			args=SimpleNamespace(repo_root=repo,build_directory=repo/'build',target='linux-x64',
				output=repo/'.tmp/candidate',work_directory=repo/'.tmp/work')
			base={'CMAKE_HOME_DIRECTORY':str(repo),'VS_VEROSCRIPT_CSHARP_VERSION':'0.1.1',
				'VEROSCRIPT_INTEROP_DEFAULT_VM':'ON','VEROSCRIPT_BUILD_APPLICATION':'ON'}
			versions={'businesses':{'CSharp':'0.1.1'},'nativeVersion':'0.1.1'}
			for key, value, required in (
				('VEROSCRIPT_INTEROP_STATIC','ON','OFF'),
				('VEROSCRIPT_INTEROP_DEFAULT_VM','OFF','ON'),
				('VEROSCRIPT_BUILD_APPLICATION','OFF','ON'),
				('VEROSCRIPT_BUILD_APPLICATION',None,'ON'),
				('CMAKE_INSTALL_BINDIR','exec','bin'),
				('CMAKE_INSTALL_LIBDIR','lib64','lib'),
				('CMAKE_INSTALL_INCLUDEDIR','headers','include'),
			):
				settings={**base,key:value}
				if value is None:
					del settings[key]
				with self.subTest(setting=key, value=value), patch.object(entry,'build_cache',return_value=settings), \
						patch.object(entry,'load_versions',return_value=versions), patch.object(entry,'safe_output') as stage:
					with self.assertRaisesRegex(ValueError,f'{key}={required}'):
						entry.DesktopCrossRelease(args)
					stage.assert_not_called()
			self.assertFalse(args.output.exists())
			self.assertFalse(args.work_directory.exists())

	def test_compiler_is_explicit_or_selected_by_the_cross_toolchain(self):
		base={'CMAKE_GENERATOR':'Ninja'}
		with self.assertRaisesRegex(ValueError,'compiler or an explicit cross toolchain'):
			compiler_arguments(base,'linux-arm64')
		self.assertIn('-DCMAKE_TOOLCHAIN_FILE=target.cmake',compiler_arguments({**base,'CMAKE_TOOLCHAIN_FILE':'target.cmake'},'linux-arm64'))
		self.assertIn('-DCMAKE_SYSTEM_PROCESSOR=ARM64',compiler_arguments({**base,'CMAKE_CXX_COMPILER':'target-cl'},'win-arm64'))
	def test_cross_csharp_publish_uses_the_release_version_for_both_tools(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			root=Path(temporary)
			candidate=entry.DesktopCrossRelease.__new__(entry.DesktopCrossRelease)
			candidate.repo=TOOLS.parents[2]
			candidate.root=root/'candidate'
			candidate.work=root/'work'
			candidate.lib=root/'lib'
			candidate.build=root/'build'
			candidate.args=SimpleNamespace(csharp_packages=root/'nuget')
			candidate.platform='macos'
			candidate.arch='arm64'
			candidate.windows=False
			candidate.shared='libVeroScriptInterop.dylib'
			candidate.interop=root/candidate.shared
			candidate.interop.touch()
			candidate.native_symbols=None
			candidate.versions={'CSharp':'7.8.9'}
			with patch.object(entry,'run') as run, patch.object(entry,'stage_csharp_packages'), \
					patch.object(entry,'stage_localization'), patch.object(candidate,'install'), \
					patch.object(candidate,'symbols'), patch.object(candidate,'archive'), patch.object(candidate,'installer'):
				candidate.language('csharp')
			self.assertEqual(run.call_count,2)
			projects=('VeroScriptCSharpBindGen.Cli.csproj','VeroScriptCSharpTranspiler.Cli.csproj')
			for call,project in zip(run.call_args_list,projects,strict=True):
				args=call.args
				self.assertEqual(args[:2],('dotnet','publish'))
				self.assertEqual(args[2].name,project)
				self.assertEqual(args[args.index('-r')+1],'osx-arm64')
				self.assertIn('-p:Version=7.8.9',args)

	def test_compiler_configuration_preserves_architecture_and_sysroot(self):
		visual_studio={'CMAKE_GENERATOR':'Visual Studio 18 2026','CMAKE_GENERATOR_PLATFORM':'Win32','CMAKE_GENERATOR_TOOLSET':'host=x64'}
		command=compiler_arguments(visual_studio,'win-x86')
		self.assertEqual(command[command.index('-A')+1],'Win32')
		self.assertEqual(command[command.index('-T')+1],'host=x64')
		command=compiler_arguments({'CMAKE_GENERATOR':'Visual Studio 18 2026'},'win-arm64')
		self.assertEqual(command[command.index('-A')+1],'ARM64')
		linux={'CMAKE_GENERATOR':'Ninja','CMAKE_CXX_COMPILER':'clang++','CMAKE_CXX_COMPILER_TARGET':'aarch64-linux-gnu',
			'CMAKE_SYSROOT':'/target/sysroot','CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN':'/target/toolchain'}
		command=compiler_arguments(linux,'linux-arm64')
		for key in ('CMAKE_CXX_COMPILER_TARGET','CMAKE_SYSROOT','CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN'):
			self.assertIn(f'-D{key}={linux[key]}',command)

	def test_cross_candidate_is_verified_before_recording_acceptance(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			root=Path(temporary)
			candidate=entry.DesktopCrossRelease.__new__(entry.DesktopCrossRelease)
			candidate.repo=TOOLS.parents[2]
			candidate.root=root/'candidate'
			candidate.root.mkdir()
			candidate.target='win-x86'
			candidate.versions=load_versions(candidate.repo)['businesses']
			candidate.native_version='0.1.1'
			candidate.build_id='0'*64
			candidate.build_ids={}
			candidate.module_symbol_status={}
			candidate.context=SimpleNamespace(contract={})
			(root/'shared-metadata.json').write_text('{"ideDependencies":{}}',encoding='utf-8')
			manifest_file=candidate.root/'release-manifest.json'
			def audit(*args, businesses):
				manifest=json.loads(manifest_file.read_text(encoding='utf-8'))
				self.assertEqual(businesses,set(entry.DESKTOP_BUSINESSES))
				self.assertNotIn('businessQualifications',manifest)
			with patch.object(candidate,'wheels'), patch.object(entry,'verify_release',side_effect=audit) as verify:
				candidate.complete(root/'interop',root)
			verify.assert_called_once()
			checks=json.loads(manifest_file.read_text(encoding='utf-8'))['businessQualifications']['CoreSDK']['checks']
			self.assertEqual(checks['target-runtime']['status'],'not-run')

	def test_cross_candidate_includes_optional_media_browser_businesses_when_selected(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			root=Path(temporary)
			candidate=entry.DesktopCrossRelease.__new__(entry.DesktopCrossRelease)
			candidate.repo=TOOLS.parents[2]
			candidate.root=root/'candidate'
			candidate.root.mkdir()
			candidate.target='linux-arm64'
			candidate.versions=load_versions(candidate.repo)['businesses']
			candidate.native_version='0.6.1'
			candidate.build_id='0'*64
			candidate.build_ids={}
			candidate.module_symbol_status={}
			candidate.optional_businesses=tuple(entry.expand_optional_media_browser_businesses(['GuiMedia']))
			self.assertEqual(candidate.optional_businesses,('Media','GuiMedia'))
			candidate.context=SimpleNamespace(contract={})
			(root/'shared-metadata.json').write_text('{"ideDependencies":{}}',encoding='utf-8')
			manifest_file=candidate.root/'release-manifest.json'
			def audit(*args, businesses):
				self.assertEqual(businesses,set(entry.DESKTOP_BUSINESSES)|{'Media','GuiMedia'})
			with patch.object(candidate,'wheels'), patch.object(entry,'verify_release',side_effect=audit) as verify:
				candidate.complete(root/'interop',root)
			verify.assert_called_once()
			manifest=json.loads(manifest_file.read_text(encoding='utf-8'))
			self.assertIn('Media',manifest['selectedBusinesses'])
			self.assertIn('GuiMedia',manifest['selectedBusinesses'])
			self.assertIn('GuiMedia',manifest['installableModuleBusinesses'])
			self.assertIn('GuiMedia',manifest['businessQualifications'])

	def test_cross_wheel_build_matrix_writes_interop_identity_and_verifies(self):
		import veroscript_desktop_cross_wheels as cross_wheels
		import zipfile
		with tempfile.TemporaryDirectory() as temporary:
			root=Path(temporary)
			repo=root/'repo'
			(repo/'VeroScript/Public').mkdir(parents=True)
			(repo/'VeroScript/Public/VeroScriptVersion.h').write_text('// fixture\n',encoding='utf-8')
			(repo/'VeroScriptInterop/Public').mkdir(parents=True)
			(repo/'VeroScriptInterop/Public/VeroScriptInterop.h').write_text(
				'#define VS_INTEROP_ABI_VERSION UINT32_C(0x00000102)\n',encoding='utf-8')
			(repo/'Extensions/Language/Python/VeroScriptPython/python/veroscript').mkdir(parents=True)
			(repo/'Extensions/Language/Python/VeroScriptPython/python/veroscript/__init__.py').write_text('',encoding='utf-8')
			(repo/'VeroScript/Resources/Scripts/stdlib').mkdir(parents=True)
			for module,name in [('VeroScriptPythonFrontend','frontend'),('VeroScriptPythonBindGen','bindgen'),
					('VeroScriptPythonTranspiler','transpiler'),('VeroScriptPythonAot','aot')]:
				d=repo/'Extensions/Language/Python'/module/'python'/('veroscript_python_'+name)
				d.mkdir(parents=True)
				(d/'__init__.py').write_text('',encoding='utf-8')
			for vendor,fname in [('miniz','LICENSE'),('json','LICENSE.MIT'),('sha256','LICENSE')]:
				p=repo/'VeroScriptApplication/ThirdParty'/vendor/fname
				p.parent.mkdir(parents=True,exist_ok=True)
				p.write_text('license',encoding='utf-8')
			interop=root/'interop'
			(interop/'lib').mkdir(parents=True)
			elf_bytes=b'\x7fELF\x02\x01\x01'+(b'\x00'*11)+struct.pack('<H',0xb7)+(b'\x00'*44)
			interop_so=interop/'lib/libVeroScriptInterop.so'
			interop_so.write_bytes(elf_bytes)
			sdk_file=root/'sdk-311.json'
			sdk_file.write_text(json.dumps({'pythonVersion':'3.11.9','pointerSize':8,'includeDirectory':str(root),
				'extensionSuffix':'.cpython-311-aarch64-linux-gnu.so'}),encoding='utf-8')
			output=root/'out'
			output.mkdir()
			work=root/'work'
			def fake_cmake(command, check=True):
				if '--build' in command:
					ext_dir=Path(command[2])/'extension'
					ext_dir.mkdir(parents=True,exist_ok=True)
					(ext_dir/'_veroscript.cpython-311-aarch64-linux-gnu.so').write_bytes(elf_bytes)
			settings={'CMAKE_GENERATOR':'Ninja','CMAKE_CXX_COMPILER':'aarch64-linux-gnu-g++'}
			meta={'veroscript-1.0.0.dist-info/METADATA':b'Name: veroscript\nVersion: 1.0.0\n'}
			with patch.object(cross_wheels,'build_cache',return_value=settings), \
					patch.object(cross_wheels,'supported_versions',return_value=('3.11',)), \
					patch.object(cross_wheels,'reference_metadata',return_value=meta), \
					patch.object(cross_wheels,'verify_target_python_abi'), \
					patch.object(cross_wheels,'stage_localization'), \
					patch.object(cross_wheels,'stage_extension',side_effect=lambda src,dst,*a,**kw: shutil.copy2(src,dst)), \
					patch.object(cross_wheels.subprocess,'run',side_effect=fake_cmake), \
					patch.object(cross_wheels,'verify_matrix') as verify:
				cross_wheels.build_matrix(repo,root/'build',interop,[sdk_file],root/'ref.whl',output,work,
					'linux-arm64','1.0.0',interop_version='0.6.1',native_version='0.6.1')
			wheels=list(output.glob('*.whl'))
			self.assertEqual(len(wheels),1)
			with zipfile.ZipFile(wheels[0]) as archive:
				identity=json.loads(archive.read('veroscript/interop-identity.json'))
				record=archive.read('veroscript-1.0.0.dist-info/RECORD').decode('utf-8')
			self.assertEqual(identity,{'schemaVersion':1,'abiVersion':'0x00000102','nativeVersion':'0.6.1',
				'target':'linux-arm64','interopSha256':digest(interop_so)})
			self.assertIn('veroscript/interop-identity.json,',record)
			verify.assert_called_once()
			self.assertEqual(verify.call_args.kwargs['expected_native_version'],'0.6.1')
			self.assertEqual(verify.call_args.kwargs['expected_interop_sha256'],digest(interop_so))
			self.assertTrue(verify.call_args.kwargs['require_interop_identity'])

	def test_windows_symbols_copy_matching_pdbs_instead_of_static_libs(self):
		entry=load_tool('Resources/Tools/Packaging/package-veroscript-desktop-cross.py',TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			root=Path(temporary)
			build=root/'build'
			(build/'bin').mkdir(parents=True)
			(build/'lib').mkdir(parents=True)
			(build/'VeroScript/CMakeFiles/VeroScript.dir').mkdir(parents=True)
			(build/'Modules/Gui').mkdir(parents=True)
			exe=build/'bin/veroscript.exe'
			exe_pdb=build/'bin/veroscript.pdb'
			lib=build/'lib/VeroScript.lib'
			lib_pdb=build/'VeroScript/CMakeFiles/VeroScript.dir/VeroScript.pdb'
			unrelated_pdb=build/'Modules/Gui/VeroScriptGui.pdb'
			exe.write_bytes(b'exe')
			exe_pdb.write_bytes(b'exe-pdb')
			lib.write_bytes(b'huge-static-lib')
			lib_pdb.write_bytes(b'lib-pdb')
			unrelated_pdb.write_bytes(b'module-pdb')
			candidate=entry.DesktopCrossRelease.__new__(entry.DesktopCrossRelease)
			candidate.build=build
			candidate.native_symbols=None
			candidate.platform='windows'
			candidate.windows=True
			out=root/'symbols'
			candidate.symbols(out/'bin',[exe])
			candidate.symbols(out/'lib',[lib])
			self.assertTrue((out/'bin/veroscript.pdb').is_file())
			self.assertTrue((out/'lib/VeroScript.pdb').is_file())
			self.assertFalse((out/'lib/VeroScript.lib').exists())
			self.assertEqual(sorted(p.name for p in out.rglob('*') if p.is_file()),['VeroScript.pdb','veroscript.pdb'])


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('c++') and shutil.which('objcopy') and shutil.which('objdump'), 'ELF C++ toolchain required')
class CrossWheelSymbolTests(unittest.TestCase):
	def test_functional_extension_is_loadable_without_embedded_debug_and_keeps_original_symbols(self):
		import ctypes
		with tempfile.TemporaryDirectory(prefix='vero wheel symbols ') as temporary:
			root=Path(temporary)
			source=root/'binding.cpp'
			source.write_text('extern "C" int vero_wheel_value() { return 42; }\n')
			built=root/'_veroscript.so'
			subprocess.run(['c++','-g','-shared','-fPIC',str(source),'-o',str(built)],check=True)
			before=digest(built)
			self.assertIn('.debug_info',subprocess.check_output(['objdump','-h',built],text=True))
			staged=root/'wheel/_veroscript.so'
			staged.parent.mkdir()
			stage_extension(built,staged,{},host_target(),root/'symbols')
			self.assertEqual(digest(built),before)
			self.assertNotIn('.debug_info',subprocess.check_output(['objdump','-h',staged],text=True))
			self.assertEqual(ctypes.CDLL(str(staged)).vero_wheel_value(),42)
			debug=list((root/'symbols').rglob('*.debug'))
			self.assertEqual(len(debug),1)
			self.assertIn('.debug_info',subprocess.check_output(['objdump','-h',debug[0]],text=True))
			self.assertLess(staged.stat().st_size,built.stat().st_size)


class TargetPythonImportLibraryTests(unittest.TestCase):
	def test_windows_import_library_matches_target_minor_and_architecture(self):
		tool = load_tool('Extensions/Language/Python/Resources/Tools/Desktop/desktop_sdk.py', TOOLS.parents[2])
		with tempfile.TemporaryDirectory() as temporary:
			library = Path(temporary) / 'renamed-python.lib'
			cases = (
				('x86', 0x014C, b'python314.dll', True),
				('x64', 0x8664, b'PYTHON314.DLL', True),
				('arm64', 0xAA64, b'python314.dll', True),
				('x64', 0x8664, b'python313.dll', False),
				('x64', 0x8664, b'python314_d.dll', False),
				('arm64', 0x8664, b'python314.dll', False),
			)
			for architecture, machine, dll, valid in cases:
				with self.subTest(architecture=architecture, machine=machine, dll=dll):
					names = b'Py_Initialize\0' + dll + b'\0'
					member = struct.pack('<HHHHIIHH', 0, 0xFFFF, 0, machine, 0, len(names), 0, 0) + names
					header = b'import.obj/     0           0     0     0       ' + f'{len(member):<10}'.encode() + b'`\n'
					assert len(header) == 60
					library.write_bytes(b'!<arch>\n' + header + member + (b'\n' if len(member) % 2 else b''))
					if valid:
						tool.verify_windows_import_library(library, '14', architecture)
					else:
						with self.assertRaisesRegex(ValueError, 'must import python314.dll'):
							tool.verify_windows_import_library(library, '14', architecture)


@unittest.skipUnless(shutil.which('cmake') and shutil.which('c++'),'A native C++ compiler and CMake are required for header ABI compilation')
class TargetPythonAbiTests(unittest.TestCase):
	def setUp(self):
		self.temporary=tempfile.TemporaryDirectory(prefix='vero sdk ABI ')
		self.addCleanup(self.temporary.cleanup)
		self.root=Path(self.temporary.name)
		self.include=self.root/'include'
		self.include.mkdir()
		(self.include/'Python.h').write_text('#include "pyconfig.h"\n#define PY_MAJOR_VERSION 3\n#define PY_MINOR_VERSION 15\n#define PY_MICRO_VERSION 0\n')
		self.sdk={'pythonVersion':'3.15.0','pointerSize':struct.calcsize('P'),'includeDirectory':str(self.include)}
		self.settings={'CMAKE_GENERATOR':'Ninja' if shutil.which('ninja') else 'Unix Makefiles','CMAKE_CXX_COMPILER':shutil.which('c++'),'CMAKE_COMMAND':shutil.which('cmake')}
		self.target=host_target()

	def check(self,name,configuration,sdk=None):
		(self.include/'pyconfig.h').write_text(configuration)
		verify_target_python_abi(self.settings,sdk or self.sdk,self.root/name,self.target)

	def test_normal_release_and_inactive_debug_definition_are_accepted(self):
		self.check('normal','#if 0\n#define Py_DEBUG 1\n#endif\n')

	def test_debug_free_threaded_and_trace_ref_headers_are_rejected(self):
		for macro in ('Py_DEBUG','Py_GIL_DISABLED','Py_TRACE_REFS'):
			with self.subTest(macro=macro),self.assertRaises(subprocess.CalledProcessError):
				self.check(macro,'#define '+macro+' 1\n')

	def test_pointer_size_is_checked_by_the_actual_compiler(self):
		with self.assertRaises(subprocess.CalledProcessError):
			self.check('wrong-pointer','',dict(self.sdk,pointerSize=4 if self.sdk['pointerSize']==8 else 8))

	def test_actual_preprocessor_version_must_match_sdk(self):
		with self.assertRaises(subprocess.CalledProcessError):
			self.check('wrong-version','',dict(self.sdk,pythonVersion='3.15.1'))


if __name__=='__main__':
	unittest.main()
