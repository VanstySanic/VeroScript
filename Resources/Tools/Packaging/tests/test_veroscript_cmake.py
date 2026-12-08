# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Exercise source integration without building the runtime test suite."""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[4]
CMAKE = shutil.which('cmake')


@unittest.skipUnless(CMAKE, 'CMake is required for native integration checks')
class CMakeIntegrationTests(unittest.TestCase):
	def setUp(self):
		self.temporary = tempfile.TemporaryDirectory(prefix='veroscript-cmake-')
		self.addCleanup(self.temporary.cleanup)
		self.work = Path(self.temporary.name).resolve()

	def run_cmake(self, *arguments):
		result = subprocess.run([CMAKE, *map(str, arguments)], cwd=self.work,
								capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=180)
		self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
		return result

	def test_in_source_build_is_rejected_before_generation(self):
		source = self.work / 'source'
		source.mkdir()
		shutil.copy2(ROOT / 'CMakeLists.txt', source / 'CMakeLists.txt')
		result = subprocess.run([CMAKE, '-S', str(source), '-B', str(source)],
								capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60)
		self.assertNotEqual(result.returncode, 0)
		self.assertIn('requires an out-of-source build', result.stdout + result.stderr)





	def test_visual_aggregate_install_preserves_other_components(self):
		source, build = self.work / 'source', self.work / 'build'
		source.mkdir()
		(source / 'payload.txt').write_text('installed payload', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.25)
project(InstallComponents NONE)
include("{(ROOT / 'Resources/Tools/CMake/VeroScriptFoundationSdk.cmake').as_posix()}")
install(FILES payload.txt DESTINATION platform COMPONENT VeroScriptPlatform)
set(VEROSCRIPT_VISUAL_COMPONENTS Platform)
vs_configure_foundation_release()
install(FILES payload.txt DESTINATION later COMPONENT LaterModule)
''', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build)
		for component, platform, later in ((None, True, True), ('VeroScriptVisual', True, False), ('LaterModule', False, True)):
			with self.subTest(component=component):
				prefix = self.work / (component or 'all')
				arguments = ['--install', build, '--prefix', prefix]
				if component:
					arguments += ['--component', component]
				self.run_cmake(*arguments)
				self.assertEqual((prefix / 'platform/payload.txt').is_file(), platform)
				self.assertEqual((prefix / 'later/payload.txt').is_file(), later)
				manifest = build / ('install_manifest_' + component + '.txt' if component else 'install_manifest.txt')
				installed = {Path(path) for path in manifest.read_text(encoding='utf-8').splitlines()}
				self.assertEqual(prefix / 'platform/payload.txt' in installed, platform)
				self.assertEqual(prefix / 'later/payload.txt' in installed, later)

	def test_core_cli_regressions_keep_their_host_policy_with_optional_gui(self):
		for gui, scripting in (('ON', 'ON'), ('OFF', 'ON'), ('ON', 'OFF'), ('ON', None)):
			with self.subTest(gui=gui, scripting=scripting):
				source = self.work / f'cli-{gui}-{scripting}'
				source.mkdir()
				(source / 'dummy.cpp').write_text('int dummy(){return 0;}\n', encoding='utf-8')
				(source / 'main.cpp').write_text(
					'#ifndef VEROSCRIPT_WITH_PACKAGE_MANAGER\n#error missing package client\n#endif\n'
					'#ifndef VEROSCRIPT_RUNTIME_HAS_VM\n#error missing VM host\n#endif\n'
					'#ifdef VEROSCRIPT_WITH_GUI\n#error GUI leaked into Core host\n#endif\n'
					'int main(){return 0;}\n', encoding='utf-8')
				setting = f'set(VEROSCRIPT_GUI_SCRIPTING {scripting})\n' if scripting else ''
				separate = gui == 'ON' and scripting != 'OFF'
				target = 'VeroScriptCliCoreTests' if separate else 'VeroScriptCli'
				(source / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.25)
project(CliProfile LANGUAGES CXX)
enable_testing()
set(BUILD_TESTING ON)
set(VEROSCRIPT_BUILD_GUI {gui})
{setting}set(VEROSCRIPT_MODULE_ROOT "{ROOT.as_posix()}")
set(CMAKE_DISABLE_FIND_PACKAGE_Python3 TRUE)
function(vs_apply_cxx_defaults target)
  target_compile_features(${{target}} PRIVATE cxx_std_17)
endfunction()
function(vs_set_solution_folder target folder)
endfunction()
function(vs_add_cli_executable target)
  cmake_parse_arguments(ARG "" "" "SOURCES;LINK_LIBRARIES" ${{ARGN}})
  if(target STREQUAL "VeroScriptCliCoreTests")
    add_executable(${{target}} ${{ARG_SOURCES}})
  else()
    add_executable(${{target}} "{(source / 'main.cpp').as_posix()}")
  endif()
  target_link_libraries(${{target}} PRIVATE ${{ARG_LINK_LIBRARIES}})
endfunction()
add_library(VeroScript STATIC dummy.cpp)
add_library(VeroScriptPackageManager STATIC dummy.cpp)
foreach(target VeroScriptCpp VeroScriptCppFrontend VeroScriptCppAot VeroScriptCSharpAot VeroScriptPythonAot VeroScriptTooling)
  add_library(${{target}} INTERFACE)
endforeach()
add_custom_target(VeroScriptBytecodeVmBackend)
add_custom_target(VeroScriptRuntimeVmAssets)
add_subdirectory("{(ROOT / 'VeroScriptCli').as_posix()}" cli)
get_target_property(actual VeroScriptTestCli ALIASED_TARGET)
if(NOT actual STREQUAL "{target}")
  message(FATAL_ERROR "Wrong CLI test host: ${{actual}}")
endif()
''', encoding='utf-8')
				if separate:
					with (source / 'CMakeLists.txt').open('a', encoding='utf-8') as output:
						output.write('target_compile_definitions(VeroScriptCli PRIVATE VEROSCRIPT_WITH_GUI=1)\n')
				build = source / 'build'
				self.run_cmake('-S', source, '-B', build)
				self.run_cmake('--build', build, '--config', 'Release', '--target', target)

	def test_project_init_cli_tests_run_only_on_build_host(self):
		for cross in (False, True):
			for build_services in (False, True):
				with self.subTest(cross=cross, build_services=build_services):
					source = self.work / f'project-init-{cross}-{build_services}'
					source.mkdir()
					(source / 'dummy.cpp').write_text('int main(){return 0;}\n', encoding='utf-8', newline='\n')
					(source / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.25)
project(ProjectInitialization LANGUAGES CXX)
enable_testing()
set(BUILD_TESTING ON)
set(CMAKE_CROSSCOMPILING {'TRUE' if cross else 'FALSE'})
set(Python3_EXECUTABLE "{Path(sys.executable).as_posix()}")
set(VEROSCRIPT_MODULE_ROOT "{ROOT.as_posix()}")
function(vs_apply_cxx_defaults target)
endfunction()
function(vs_set_solution_folder target folder)
endfunction()
function(vs_add_cli_executable target)
  add_executable(${{target}} "{(source / 'dummy.cpp').as_posix()}")
endfunction()
add_library(VeroScript STATIC dummy.cpp)
foreach(target VeroScriptCpp VeroScriptCppAot VeroScriptCSharpAot VeroScriptPythonAot VeroScriptTooling)
  add_library(${{target}} INTERFACE)
endforeach()
add_custom_target(VeroScriptBytecodeVmBackend)
add_custom_target(VeroScriptRuntimeVmAssets)
if({'TRUE' if build_services else 'FALSE'})
  add_library(VeroScriptBuild INTERFACE)
endif()
add_subdirectory("{(ROOT / 'VeroScriptCli').as_posix()}" cli)
''', encoding='utf-8', newline='\n')
					build = source / 'build'
					self.run_cmake('-S', source, '-B', build)
					lines = (build / 'cli/CTestTestfile.cmake').read_text(encoding='utf-8').splitlines()
					commands = [line for line in lines if line.lstrip().startswith('add_test(')
						and 'VeroScriptProjectInitCliTests' in line and 'NOT_AVAILABLE' not in line]
					self.assertEqual(bool(commands), not cross)
					for command in commands:
						self.assertEqual('--build' in command, build_services)

	def test_project_init_compiles_with_cpp17_and_cpp20(self):
		source = self.work / 'project-init-standards'
		source.mkdir()
		(source / 'main.cpp').write_text('''
#include "VeroScriptCliProject.h"
#include <sstream>
int main()
{
	std::ostringstream output, errors;
	return VeroScript::Cli::RunProject({"--help"}, {}, output, errors);
}
''', encoding='utf-8', newline='\n')
		(source / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.25)
project(ProjectInitializationStandards LANGUAGES CXX)
enable_testing()
foreach(standard 17 20)
  add_executable(init${{standard}} main.cpp "{(ROOT / 'VeroScriptCli/Private/VeroScriptCliProject.cpp').as_posix()}")
  target_include_directories(init${{standard}} PRIVATE
    "{(ROOT / 'VeroScriptCli/Private').as_posix()}"
    "{(ROOT / 'VeroScriptPackageManager/Public').as_posix()}")
  set_target_properties(init${{standard}} PROPERTIES CXX_STANDARD ${{standard}} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(init${{standard}} PRIVATE /W4 /WX /utf-8 /permissive-)
  else()
    target_compile_options(init${{standard}} PRIVATE -Wall -Wextra -Werror -pedantic)
  endif()
  add_test(NAME init${{standard}} COMMAND init${{standard}})
endforeach()
''', encoding='utf-8', newline='\n')
		build = source / 'build'
		self.run_cmake('-S', source, '-B', build)
		self.run_cmake('--build', build, '--config', 'Release', '--parallel', '1')
		ctest = Path(CMAKE).with_name('ctest.exe' if sys.platform == 'win32' else 'ctest')
		result = subprocess.run([str(ctest), '--test-dir', str(build), '-C', 'Release', '--output-on-failure', '--no-tests=error'],
			capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60)
		self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

	def test_cpp17_requirement_reaches_consumer(self):
		source, build = self.work / 'source', self.work / 'build'
		module = source / 'module'
		(module / 'Public').mkdir(parents=True)
		(module / 'Private').mkdir()
		(module / 'Public/Example.h').write_text(
			'#include <string_view>\nstd::string_view example();\n', encoding='utf-8')
		(module / 'Private/Example.cpp').write_text(
			'#include "Example.h"\nstd::string_view example() { return "ready"; }\n', encoding='utf-8')
		(module / 'CMakeLists.txt').write_text('vs_add_module_library(Example)\n', encoding='utf-8')
		(source / 'main.cpp').write_text(
			'#include "Example.h"\nint main() { return example() == "ready" ? 0 : 1; }\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(CxxConsumer LANGUAGES CXX)\n'
			'set(CMAKE_CXX_STANDARD 11)\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptHelpers.cmake").as_posix()}")\n'
			'add_subdirectory(module)\n'
			'add_executable(consumer main.cpp)\n'
			'target_link_libraries(consumer PRIVATE Example)\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release')
		self.run_cmake('--build', build, '--config', 'Release', '--target', 'consumer', '--parallel', '2')

	def test_shared_private_headers_are_core_free_and_do_not_leak(self):
		source, build = self.work / 'renamed source', self.work / 'build'
		helpers = source / 'Resources/Tools/CMake'
		helpers.mkdir(parents=True)
		shutil.copy2(ROOT / 'Resources/Tools/CMake/VeroScriptHelpers.cmake', helpers)
		shared = source / 'Shared/Private'
		shared.mkdir(parents=True)
		for name in ('VeroScriptFloatParsing.h', 'VeroScriptFloatFormatting.h', 'VeroScriptJsonString.h'):
			shutil.copy2(ROOT / 'Shared/Private' / name, shared)
		module = source / 'module'
		(module / 'Public').mkdir(parents=True)
		(module / 'Private').mkdir()
		(module / 'Public/Example.h').write_text('double shared_number();\n', encoding='utf-8')
		(module / 'Private/Example.cpp').write_text(
			'#include "Example.h"\n#include "VeroScriptFloatParsing.h"\n'
			'#include "VeroScriptFloatFormatting.h"\n'
			'#include "VeroScriptJsonString.h"\n'
			'double shared_number() { double value = 0.;\n'
			'auto parsed = VeroScript::FloatParsingDetail::FromCharsDecimalFallback("1.5", value);\n'
			'char text[32]; auto formatted = VeroScript::FloatFormattingDetail::ToCharsGeneral(text, text + sizeof(text), value);\n'
			'auto escaped = VeroScript::JsonStringDetail::Escape("text",\n'
			'VeroScript::JsonStringDetail::EControlEscapeStyle::Unicode);\n'
			'return parsed.ec == std::errc{} && formatted.ec == std::errc{} && escaped == "text" ? value : 0.; }\n', encoding='utf-8')
		(module / 'CMakeLists.txt').write_text(
			'vs_add_module_library(Example)\nvs_use_shared_private_headers(Example)\n'
			'get_target_property(public_includes Example INTERFACE_INCLUDE_DIRECTORIES)\n'
			'if(public_includes MATCHES "Shared/Private")\n'
			'  message(FATAL_ERROR "Private support leaked into the exported interface")\n'
			'endif()\n', encoding='utf-8')
		(source / 'main.cpp').write_text(
			'#include "Example.h"\nint main() { return shared_number() == 1.5 ? 0 : 1; }\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\nproject(PrivateSupport LANGUAGES CXX)\n'
			'include(Resources/Tools/CMake/VeroScriptHelpers.cmake)\nadd_subdirectory(module)\n'
			'add_executable(consumer main.cpp)\ntarget_link_libraries(consumer PRIVATE Example)\n'
			'if(TARGET VeroScript)\nmessage(FATAL_ERROR "Private support pulled in Core")\nendif()\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release')
		self.run_cmake('--build', build, '--config', 'Release', '--target', 'consumer', '--parallel', '2')

	def test_nested_project_has_own_build_and_runtime_assets(self):
		source, build = self.work / 'host source', self.work / 'host build'
		source.mkdir()
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(Host LANGUAGES CXX)\n'
			f'add_subdirectory("{ROOT.as_posix()}" embedded)\n'
			'get_target_property(core_binary VeroScript BINARY_DIR)\n'
			'if(NOT core_binary STREQUAL "${CMAKE_BINARY_DIR}/embedded/VeroScript")\n'
			'  message(FATAL_ERROR "Core escaped its binary directory: ${core_binary}")\n'
			'endif()\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build, '-DBUILD_TESTING=OFF',
					   '-DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON',
					   '-DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF',
					   '-DVEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF', '-DCMAKE_BUILD_TYPE=Release')
		self.run_cmake('--build', build, '--config', 'Release', '--target', 'VeroScriptRuntimeAssets')
		output = build / 'embedded/bin'
		catalogs = list(output.rglob('localization/**/*.json'))
		self.assertTrue(catalogs, 'No localization catalogs were deployed')
		self.assertTrue(list(output.rglob('stdlib/delegate.vs')), 'No standard library was deployed')
		self.assertFalse((source / 'VeroScript').exists(), 'Build wrote into the host source tree')

	def test_json_test_setup_reuses_helper_from_a_sibling_directory(self):
		source, build = self.work / 'source', self.work / 'build'
		preload = source / 'preload'
		preload.mkdir(parents=True)
		(source / 'main.cpp').write_text('int main() { return 0; }\n', encoding='utf-8')
		(preload / 'CMakeLists.txt').write_text(
			f'set(VEROSCRIPT_MODULE_ROOT "{ROOT.as_posix()}")\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptVmTests.cmake").as_posix()}")\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(JsonTestSetup LANGUAGES C CXX)\n'
			'set(BUILD_TESTING ON)\n'
			'add_library(VeroScript INTERFACE IMPORTED GLOBAL)\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptNativeVersion.cmake").as_posix()}")\n'
			'vs_read_native_version(VeroScript_VERSION)\n'
			'string(SHA256 core_contract "JSON test Core interface")\n'
			'string(SHA256 core_implementation "JSON test Core implementation")\n'
			'set_target_properties(VeroScript PROPERTIES\n'
			'  VEROSCRIPT_CORE_TARGET_VERSION "${VeroScript_VERSION}"\n'
			'  VEROSCRIPT_CORE_TARGET_NATIVE_VERSION "${VeroScript_VERSION}"\n'
			'  VEROSCRIPT_CORE_TARGET_NATIVE_CONTRACT "${core_contract}"\n'
			'  VEROSCRIPT_CORE_TARGET_IMPLEMENTATION "${core_implementation}")\n'
			'add_library(VeroScript::VeroScript ALIAS VeroScript)\n'
			f'target_include_directories(VeroScript INTERFACE "{(ROOT / "VeroScript/Public").as_posix()}")\n'
			'add_library(VeroScriptBytecodeVmBackend MODULE main.cpp)\n'
			'add_subdirectory(preload)\n'
			f'add_subdirectory("{(ROOT / "Modules/Network/VeroScriptJson").as_posix()}" json)\n'
			'get_target_property(includes VeroScriptJsonBindingTests INCLUDE_DIRECTORIES)\n'
			f'if(NOT "{(ROOT / "VeroScript/Private/Tests").as_posix()}" IN_LIST includes)\n'
			'  message(FATAL_ERROR "JSON binding tests lost their Core test include directory")\n'
			'endif()\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build)

	def test_source_image_bindings_pin_the_newer_core_sdk_used_for_configuration(self):
		header = (ROOT / 'VeroScript/Public/VeroScriptVersion.h').read_text(encoding='utf-8')
		native = header.split('VEROSCRIPT_VERSION', 1)[1].split('{', 1)[1].split('}', 1)[0]
		major, minor, patch = map(int, native.split(','))
		minimum = f'{major}.{minor}.{patch}'
		version = f'{major + 1}.0.0'
		sdk = self.work / 'sdk'
		sdk.mkdir()
		(sdk / 'VeroScriptConfig.cmake').write_text(
			'add_library(VeroScript::VeroScript INTERFACE IMPORTED)\n', encoding='utf-8')
		self.run_cmake('-DOUTPUT_FILE=' + str(sdk / 'VeroScriptConfigVersion.cmake'),
			'-DPACKAGE_SEMANTIC_VERSION=' + version, '-DPACKAGE_NATIVE_VERSION=' + version,
			'-DPACKAGE_POINTER_SIZE=' + str(struct.calcsize('P')),
			'-P', ROOT / 'Resources/Tools/CMake/write-cmake-package-version.cmake')
		build = self.work / 'image'
		self.run_cmake('-S', ROOT / 'Modules/Multimedia/VeroScriptImage', '-B', build,
			'-DBUILD_TESTING=OFF', '-DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=ON',
			f'-DVeroScript_DIR={sdk}')
		config = (build / 'VeroScriptImageConfig.cmake').read_text(encoding='utf-8')
		self.assertIn(f'find_dependency(VeroScript {version} EXACT CONFIG)', config)

		# A preselected Core still has to meet the source minimum.
		source = self.work / 'incompatible-source'
		source.mkdir()
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(IncompatibleCore LANGUAGES NONE)\n'
			'add_library(VeroScript::VeroScript INTERFACE IMPORTED)\n'
			'set(VeroScript_VERSION "0.0.0")\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptNativeVersion.cmake").as_posix()}")\n'
			'vs_select_source_core(selected target)\n', encoding='utf-8')
		rejected = subprocess.run([CMAKE, '-S', str(source), '-B', str(self.work / 'incompatible')],
			cwd=self.work, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60)
		self.assertNotEqual(rejected.returncode, 0)
		self.assertIn(f'requires Core >={minimum}', rejected.stdout + rejected.stderr)

	def test_source_core_honors_an_alias_and_requires_imported_version_metadata(self):
		source = self.work / 'source'
		source.mkdir()
		library = self.work / 'Core.fixture'
		library.write_bytes(b'older installed Core SDK')
		build_id = hashlib.sha256(library.read_bytes()).hexdigest()
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(ImportedCore LANGUAGES NONE)\n'
			'add_library(FixtureCore STATIC IMPORTED)\n'
			f'set_property(TARGET FixtureCore PROPERTY IMPORTED_LOCATION "{library.as_posix()}")\n'
			'add_library(VeroScript::VeroScript ALIAS FixtureCore)\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptNativeVersion.cmake").as_posix()}")\n'
			'if(USE_VERSION)\n'
			'  vs_read_native_version(VeroScript_VERSION)\n'
			'endif()\n'
			f'set(VeroScript_BUILD_ID "{build_id}")\n'
			'if(WRONG_BUILD)\n'
			f'  set(VeroScript_BUILD_ID "{"0" * 64}")\n'
			'endif()\n'
			'vs_select_source_core(selected target selected_build)\n'
			'add_library(VeroScript ALIAS "${target}")\n'
			f'if(NOT selected VERSION_EQUAL VeroScript_VERSION OR NOT selected_build STREQUAL "{build_id}")\n'
			'  message(FATAL_ERROR "Incorrect selected Core identity")\n'
			'endif()\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', self.work / 'stamped', '-DUSE_VERSION=ON')
		rejected = subprocess.run([CMAKE, '-S', str(source), '-B', str(self.work / 'unstamped')],
			cwd=self.work, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60)
		self.assertNotEqual(rejected.returncode, 0)
		self.assertIn('does not declare its VeroScript SDK version', ' '.join((rejected.stdout + rejected.stderr).split()))
		wrong_build = subprocess.run([CMAKE, '-S', str(source), '-B', str(self.work / 'wrong-build'),
			'-DUSE_VERSION=ON', '-DWRONG_BUILD=ON'], cwd=self.work, capture_output=True, text=True,
			encoding='utf-8', errors='replace', timeout=60)
		self.assertNotEqual(wrong_build.returncode, 0)
		self.assertIn('does not match the selected VeroScript SDK build', ' '.join((wrong_build.stdout + wrong_build.stderr).split()))

	def test_cpp_sdk_version_file_rejects_same_major_version_substitution(self):
		writer = ROOT / 'Resources/Tools/CMake/write-cmake-package-version.cmake'
		source = self.work / 'source'
		source.mkdir()
		for label, installed, incompatible in (
				('current', '0.4.1', '0.3.1'), ('older', '0.3.1', '0.4.1'), ('independent', '7.8.2', '7.8.1')):
			with self.subTest(installed=installed, incompatible=incompatible):
				prefix = self.work / label
				prefix.mkdir()
				(prefix / 'VeroScriptCppConfig.cmake').write_text(
					f'set(VeroScriptCpp_VERSION "{installed}")\n', encoding='utf-8')
				self.run_cmake('-DOUTPUT_FILE=' + str(prefix / 'VeroScriptCppConfigVersion.cmake'),
					'-DPACKAGE_SEMANTIC_VERSION=' + installed, '-DPACKAGE_POINTER_SIZE=' + str(struct.calcsize('P')),
					'-DPACKAGE_EXACT_VERSION:BOOL=ON', '-P', writer)
				(source / 'CMakeLists.txt').write_text(
					'cmake_minimum_required(VERSION 3.25)\nproject(CppSdkVersion LANGUAGES NONE)\n'
					f'find_package(VeroScriptCpp {incompatible} QUIET CONFIG NO_DEFAULT_PATH PATHS "{prefix.as_posix()}")\n'
					'if(VeroScriptCpp_FOUND)\n'
					'  message(FATAL_ERROR "Accepted a different C++ SDK product version")\n'
					'endif()\n'
					f'find_package(VeroScriptCpp {installed} EXACT CONFIG REQUIRED NO_DEFAULT_PATH PATHS "{prefix.as_posix()}")\n',
					encoding='utf-8')
				self.run_cmake('-S', source, '-B', self.work / ('build-' + label))

	def test_installed_cpp_keeps_core_identity_and_package_prefix(self):
		core_template = (ROOT / 'VeroScript/Resources/Tools/CMake/VeroScriptConfig.cmake.in').read_text(encoding='utf-8')
		cpp_template = (ROOT / 'Extensions/Language/Cpp/VeroScriptCpp/Resources/Tools/CMake/VeroScriptCppConfig.cmake.in').read_text(encoding='utf-8')
		native_version = '0.1.2'

		def render(template, package_version, build_id):
			values = {'VERSION': package_version, 'BUILD_ID': build_id, 'CORE_VERSION': native_version,
					  'NATIVE_VERSION': native_version,
					  'STATIC_PREFIX': '', 'STATIC_SUFFIX': '.fixture', 'EXE_SUFFIX': '', 'APPLICATION_ENABLED': 'OFF'}
			for name, value in values.items():
				template = template.replace(f'@{name}@', value)
			return template

		first_library, second_library = b'first core SDK', b'different core SDK'
		first_id, second_id = (hashlib.sha256(library).hexdigest() for library in (first_library, second_library))
		for name, library, build_id in (('core-first', first_library, first_id), ('core-second', second_library, second_id)):
			for legacy in ('', '-legacy'):
				prefix = self.work / (name + legacy)
				config = prefix / 'lib/cmake/VeroScript'
				config.mkdir(parents=True)
				path = prefix / 'lib/VeroScript.fixture'
				path.write_bytes(library)
				current_config = render(core_template, native_version, build_id)
				if legacy:
					current_config = (
						'if(NOT TARGET VeroScript::VeroScript)\n'
						'  add_library(VeroScript::VeroScript STATIC IMPORTED)\n'
						f'  set_property(TARGET VeroScript::VeroScript PROPERTY IMPORTED_LOCATION "{path.as_posix()}")\n'
						'endif()\n'
						f'set(VeroScript_VERSION "{native_version}")\nset(VeroScript_BUILD_ID "{build_id}")\n')
				(config / 'VeroScriptConfig.cmake').write_text(current_config, encoding='utf-8')
				(config / 'VeroScriptConfigVersion.cmake').write_text(
					f'set(PACKAGE_VERSION "{native_version}")\nset(PACKAGE_VERSION_EXACT TRUE)\n'
					'set(PACKAGE_VERSION_COMPATIBLE TRUE)\n', encoding='utf-8')

		for name, product_version, build_id in (('cpp-first', '3.5.7', first_id),
				('cpp-second', '3.5.7', second_id), ('cpp-renewed', '3.5.8', first_id),
				('cpp-other', '3.5.7', first_id), ('cpp-tools-only', '3.5.7', first_id)):
			prefix = self.work / name / 'Runtime'
			config = prefix / 'lib/cmake/VeroScriptCpp'
			config.mkdir(parents=True)
			(config / 'VeroScriptCppConfig.cmake').write_text(render(cpp_template, product_version, build_id), encoding='utf-8')
			if name != 'cpp-tools-only':
				(prefix / 'include/Cpp').mkdir(parents=True)
				(prefix / 'include/Cpp/VeroScriptCpp.h').touch()
				(prefix / 'lib/VeroScriptCpp.fixture').touch()
			if name in ('cpp-other', 'cpp-tools-only'):
				for file in (
					'Tools/include/CppFrontend/VeroScriptCppFrontend.h',
					'Tools/include/CppBindGen/VeroScriptCppBindGen.h',
					'Tools/include/CppTranspiler/VeroScriptCppTranspiler.h',
					'Tools/lib/VeroScriptCppFrontend.fixture', 'Tools/lib/VeroScriptCppBindGenLib.fixture',
					'Tools/lib/VeroScriptCppTranspilerLib.fixture', 'Tools/bin/VeroScriptCppBindGen',
					'Tools/bin/VeroScriptCppTranspiler', 'Aot/include/CppAot/VeroScriptCppAot.h',
					'Aot/lib/VeroScriptCppAot.fixture',
				):
					path = prefix.parent / file
					path.parent.mkdir(parents=True, exist_ok=True)
					path.touch()

		source = self.work / 'consumer'
		source.mkdir()
		(source / 'full').mkdir()
		(source / 'full/CMakeLists.txt').write_text(
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-other/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG REQUIRED COMPONENTS Runtime Tools Aot)\n'
			'if(NOT TARGET VeroScript::VeroScriptCppBindGenCli OR NOT TARGET VeroScript::VeroScriptCppAot)\n'
			'  message(FATAL_ERROR "The complete C++ SDK did not register all required components")\n'
			'endif()\n', encoding='utf-8')
		(source / 'legacy').mkdir()
		(source / 'legacy/CMakeLists.txt').write_text(
			f'set(VeroScript_DIR "{(self.work / "core-first-legacy/lib/cmake/VeroScript").as_posix()}")\n'
			'find_package(VeroScript CONFIG REQUIRED)\n'
			f'set(VeroScript_DIR "{(self.work / "core-second-legacy/lib/cmake/VeroScript").as_posix()}")\n'
			'find_package(VeroScript CONFIG REQUIRED)\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-second/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG QUIET COMPONENTS Runtime)\n'
			'if(VeroScriptCpp_FOUND OR TARGET VeroScript::VeroScriptCpp)\n'
			'  message(FATAL_ERROR "The C++ SDK accepted relabeled Core metadata over an older import")\n'
			'endif()\n'
			f'set(VeroScript_DIR "{(self.work / "core-first-legacy/lib/cmake/VeroScript").as_posix()}")\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-first/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG REQUIRED COMPONENTS Runtime)\n'
			'get_target_property(core_build VeroScript::VeroScript VEROSCRIPT_CORE_TARGET_BUILD_ID)\n'
			f'if(NOT core_build STREQUAL "{first_id}")\n'
			'  message(FATAL_ERROR "The validated legacy Core target did not retain its build identity")\n'
			'endif()\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\nproject(ExistingCore LANGUAGES CXX)\n'
			f'set(VeroScript_DIR "{(self.work / "core-first/lib/cmake/VeroScript").as_posix()}")\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-tools-only/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG QUIET COMPONENTS Tools Aot)\n'
			'if(VeroScriptCpp_FOUND OR TARGET VeroScript::VeroScriptCppFrontend OR '
			'TARGET VeroScript::VeroScriptCppAot OR TARGET VeroScript::VeroScript)\n'
			'  message(FATAL_ERROR "An incomplete C++ SDK registered package targets")\n'
			'endif()\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-first/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG QUIET COMPONENTS Runtime Tools)\n'
			'if(VeroScriptCpp_FOUND OR TARGET VeroScript::VeroScriptCpp OR TARGET VeroScript::VeroScript)\n'
			'  message(FATAL_ERROR "A C++ SDK missing a required component registered package targets")\n'
			'endif()\n'
			'add_subdirectory(full)\n'
			'add_subdirectory(legacy)\n'
			f'set(VeroScript_DIR "{(self.work / "core-first/lib/cmake/VeroScript").as_posix()}")\n'
			'if(LEGACY_EXPORTS)\n'
			'  add_library(VeroScript::VeroScript STATIC IMPORTED)\n'
			f'  set_property(TARGET VeroScript::VeroScript PROPERTY IMPORTED_LOCATION "{(self.work / "core-first/lib/VeroScript.fixture").as_posix()}")\n'
			f'  set(VeroScript_BUILD_ID "{second_id}")\n'
			'endif()\n'
			'find_package(VeroScript CONFIG REQUIRED)\n'
			'get_property(first_core_links TARGET VeroScript::VeroScript PROPERTY INTERFACE_LINK_LIBRARIES)\n'
			f'set(VeroScript_DIR "{(self.work / "core-second/lib/cmake/VeroScript").as_posix()}")\n'
			'find_package(VeroScript CONFIG QUIET)\n'
			'if(VeroScript_FOUND)\n'
			'  message(FATAL_ERROR "Core SDK accepted a different build over the first imported target")\n'
			'endif()\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-second/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG QUIET COMPONENTS Runtime)\n'
			'if(VeroScriptCpp_FOUND)\n'
			'  message(FATAL_ERROR "C++ SDK accepted a different Core build while using the first target")\n'
			'endif()\n'
			f'if(NOT VeroScript_BUILD_ID STREQUAL "{first_id}")\n'
			'  message(FATAL_ERROR "Rejected package lookup changed the selected Core build ID")\n'
			'endif()\n'
			f'set(VeroScript_DIR "{(self.work / "core-first/lib/cmake/VeroScript").as_posix()}")\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-first/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'if(LEGACY_EXPORTS)\n'
			'  add_library(VeroScript::VeroScriptCpp STATIC IMPORTED)\n'
			f'  set_property(TARGET VeroScript::VeroScriptCpp PROPERTY IMPORTED_LOCATION "{(self.work / "cpp-first/Runtime/lib/VeroScriptCpp.fixture").as_posix()}")\n'
			f'  set(VeroScriptCpp_BUILD_ID "{first_id}")\n'
			'endif()\n'
			'find_package(VeroScriptCpp CONFIG REQUIRED COMPONENTS Runtime)\n'
			'find_package(VeroScriptCpp CONFIG REQUIRED COMPONENTS Runtime OPTIONAL_COMPONENTS Tools Aot)\n'
			'get_property(current_core_links TARGET VeroScript::VeroScript PROPERTY INTERFACE_LINK_LIBRARIES)\n'
			'if(NOT "${first_core_links}" STREQUAL "${current_core_links}")\n'
			'  message(FATAL_ERROR "Repeated C++ SDK discovery changed the existing Core link interface")\n'
			'endif()\n'
			'if(VeroScriptCpp_Tools_FOUND OR VeroScriptCpp_Aot_FOUND)\n'
			'  message(FATAL_ERROR "Missing optional components were marked as available")\n'
			'endif()\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-renewed/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG QUIET COMPONENTS Runtime)\n'
			'if(VeroScriptCpp_FOUND)\n'
			'  message(FATAL_ERROR "A different C++ SDK product version was applied to the first imported target")\n'
			'endif()\n'
			f'set(VeroScriptCpp_DIR "{(self.work / "cpp-other/Runtime/lib/cmake/VeroScriptCpp").as_posix()}")\n'
			'find_package(VeroScriptCpp CONFIG QUIET COMPONENTS Runtime Tools Aot)\n'
			'if(VeroScriptCpp_FOUND OR TARGET VeroScript::VeroScriptCppFrontend OR TARGET VeroScript::VeroScriptCppAot)\n'
			'  message(FATAL_ERROR "C++ SDK components were mixed from separate installed prefixes")\n'
			'endif()\n', encoding='utf-8')
		for legacy in ('OFF', 'ON'):
			with self.subTest(legacy=legacy):
				self.run_cmake('-S', source, '-B', self.work / ('build-' + legacy), f'-DLEGACY_EXPORTS={legacy}')

	def test_installed_image_and_font_check_an_existing_core_target(self):
		core = self.work / 'core'
		core.mkdir()
		(core / 'VeroScriptConfig.cmake').write_text(
			'if(NOT TARGET VeroScript::VeroScript)\n'
			'  add_library(VeroScript::VeroScript INTERFACE IMPORTED)\n'
			'  set_property(TARGET VeroScript::VeroScript PROPERTY VEROSCRIPT_CORE_TARGET_VERSION 0.1.2)\n'
			'endif()\n', encoding='utf-8')
		(core / 'VeroScriptConfigVersion.cmake').write_text(
			'set(PACKAGE_VERSION "0.1.2")\n'
			'if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)\n'
			'  set(PACKAGE_VERSION_EXACT TRUE)\n'
			'  set(PACKAGE_VERSION_COMPATIBLE TRUE)\n'
			'endif()\n', encoding='utf-8')

		source = self.work / 'consumer'
		source.mkdir()
		for module in ('Image', 'Font'):
			package = 'VeroScript' + module
			template = ROOT / 'Modules/Multimedia' / package / 'Resources/Tools/CMake' / f'{package}Config.cmake.in'
			for version in ('0.1.1', '0.1.2'):
				prefix = self.work / package / version
				prefix.mkdir(parents=True)
				(prefix / f'{package}Config.cmake').write_text(
					template.read_text(encoding='utf-8').replace('@PACKAGE_INIT@', '')
					.replace('@VS_VEROSCRIPT_NATIVE_VERSION@', version), encoding='utf-8')
				(prefix / f'{package}Targets.cmake').write_text(
					f'if(NOT TARGET VeroScript::{module})\n'
					f'  add_library(VeroScript::{module} INTERFACE IMPORTED)\n'
					'endif()\n', encoding='utf-8')
				(prefix / f'{package}BindingsTargets.cmake').write_text(
					f'add_library(VeroScript::{module}Bindings INTERFACE IMPORTED)\n', encoding='utf-8')

		base = self.work.as_posix()
		for first, second in (('Image', 'Font'), ('Font', 'Image')):
			folder = source / first
			folder.mkdir()
			(folder / 'CMakeLists.txt').write_text(
				f'set(VeroScript{first}_DIR "{base}/VeroScript{first}/0.1.2")\n'
				f'find_package(VeroScript{first} CONFIG REQUIRED COMPONENTS Bindings)\n'
				f'set(VeroScript{second}_DIR "{base}/VeroScript{second}/0.1.1")\n'
				f'find_package(VeroScript{second} CONFIG QUIET COMPONENTS Bindings)\n'
				f'if(VeroScript{second}_FOUND OR TARGET VeroScript::{second}Bindings OR TARGET VeroScript::{second})\n'
				f'  message(FATAL_ERROR "{second} bindings accepted an incompatible existing Core target")\n'
				'endif()\n'
				f'set(VeroScript{second}_DIR "{base}/VeroScript{second}/0.1.2")\n'
				f'find_package(VeroScript{second} CONFIG REQUIRED COMPONENTS Bindings)\n'
				f'if(NOT TARGET VeroScript::{second}Bindings)\n'
				f'  message(FATAL_ERROR "{second} bindings rejected the matching Core target")\n'
				'endif()\n', encoding='utf-8')
		embedded = source / 'embedded'
		embedded.mkdir()
		(embedded / 'CMakeLists.txt').write_text(
			'add_library(CoreSource INTERFACE)\n'
			'set_property(TARGET CoreSource PROPERTY VEROSCRIPT_CORE_TARGET_VERSION 0.1.2)\n'
			'add_library(VeroScript::Core ALIAS CoreSource)\n'
			'set(CMAKE_DISABLE_FIND_PACKAGE_VeroScript TRUE)\n'
			f'set(VeroScriptImage_DIR "{base}/VeroScriptImage/0.1.2")\n'
			f'set(VeroScriptFont_DIR "{base}/VeroScriptFont/0.1.2")\n'
			'find_package(VeroScriptImage CONFIG REQUIRED COMPONENTS Bindings)\n'
			'find_package(VeroScriptFont CONFIG REQUIRED COMPONENTS Bindings)\n', encoding='utf-8')
		detached = source / 'detached'
		detached.mkdir()
		(detached / 'CMakeLists.txt').write_text(
			'add_library(DetachedCore INTERFACE IMPORTED)\n'
			'add_library(VeroScript::Core ALIAS DetachedCore)\n'
			f'set(VeroScriptImage_DIR "{base}/VeroScriptImage/0.1.2")\n'
			f'set(VeroScriptFont_DIR "{base}/VeroScriptFont/0.1.2")\n'
			'foreach(module Image Font)\n'
			'  find_package(VeroScript${module} CONFIG QUIET COMPONENTS Bindings)\n'
			'  if(VeroScript${module}_FOUND OR TARGET VeroScript::${module}Bindings OR TARGET VeroScript::${module})\n'
			'    message(FATAL_ERROR "${module} bindings accepted a detached, unstamped Core alias")\n'
			'  endif()\n'
			'  set(CMAKE_DISABLE_FIND_PACKAGE_VeroScript TRUE)\n'
			'  find_package(VeroScript${module} CONFIG REQUIRED)\n'
			'  if(NOT TARGET VeroScript::${module})\n'
			'    message(FATAL_ERROR "Native ${module} unexpectedly requires Core bindings")\n'
			'  endif()\n'
			'  unset(CMAKE_DISABLE_FIND_PACKAGE_VeroScript)\n'
			'endforeach()\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\nproject(CoreBindings LANGUAGES CXX)\n'
			'macro(check_required_components package)\nendmacro()\n'
			f'set(VeroScript_DIR "{core.as_posix()}")\n'
			'add_subdirectory(Image)\nadd_subdirectory(Font)\nadd_subdirectory(detached)\nadd_subdirectory(embedded)\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', self.work / 'build')

	def test_gui_requires_matching_core_build_with_independent_cpp_product_version(self):
		core = self.work / 'core'
		cpp = self.work / 'cpp'
		core.mkdir()
		cpp.mkdir()
		build_id = hashlib.sha256(b'').hexdigest()
		cpp_version = '3.5.7'
		(core / 'fixture.lib').touch()
		(cpp / 'fixture.lib').touch()
		(core / 'VeroScriptConfig.cmake').write_text(
			'add_library(VeroScript::VeroScript STATIC IMPORTED)\n'
			f'set_property(TARGET VeroScript::VeroScript PROPERTY IMPORTED_LOCATION "{(core / "fixture.lib").as_posix()}")\n'
			f'set(VeroScript_BUILD_ID "{build_id}")\n', encoding='utf-8')
		writer = self.work / 'core-version.cmake'
		writer.write_text(
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptNativeVersion.cmake").as_posix()}")\n'
			'vs_read_native_version(native_version)\n'
			'include(CMakePackageConfigHelpers)\n'
			f'write_basic_package_version_file("{(core / "VeroScriptConfigVersion.cmake").as_posix()}" '
			'VERSION "${native_version}" COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)\n', encoding='utf-8')
		self.run_cmake('-P', writer)
		(cpp / 'VeroScriptCppConfig.cmake').write_text(
			'add_library(VeroScript::VeroScriptCpp STATIC IMPORTED)\n'
			'set_target_properties(VeroScript::VeroScriptCpp PROPERTIES\n'
			f'  IMPORTED_LOCATION "{(cpp / "fixture.lib").as_posix()}"\n'
			f'  VEROSCRIPT_CPP_TARGET_VERSION "{cpp_version}"\n'
			'  VEROSCRIPT_CORE_TARGET_BUILD_ID "${TEST_CPP_BUILD_ID}")\n', encoding='utf-8')
		options = ('-S', str(ROOT / 'Modules/Multimedia/VeroScriptGui'),
			'-DBUILD_TESTING=OFF', '-DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=ON',
			'-DVEROSCRIPT_GUI_SCRIPTING=ON', '-DVEROSCRIPT_GUI_BUILD_RMLUI=OFF',
			'-DVEROSCRIPT_GUI_BUILD_RESOURCE_BACKENDS=OFF', f'-DVeroScript_DIR={core}',
			f'-DVeroScriptCpp_DIR={cpp}')
		staged = self.work / 'gui'
		self.run_cmake(*options, '-B', staged, f'-DTEST_CPP_BUILD_ID={build_id}')
		config = (staged / 'VeroScriptGuiConfig.cmake').read_text(encoding='utf-8')
		self.assertIn(f'find_dependency(VeroScriptCpp {cpp_version} EXACT CONFIG COMPONENTS Runtime)', config)

		bad_id = 'b' * 64
		rejected = subprocess.run([CMAKE, *options, '-B', str(self.work / 'unmatched'),
			f'-DTEST_CPP_BUILD_ID={bad_id}'], cwd=self.work, capture_output=True, text=True,
			encoding='utf-8', errors='replace', timeout=60)
		self.assertNotEqual(rejected.returncode, 0)
		self.assertIn('requires the C++ Runtime SDK built with the selected Core',
			' '.join((rejected.stdout + rejected.stderr).split()))

	def test_interop_minimal_helpers_keep_shared_headers_private(self):
		source, build = self.work / 'source', self.work / 'build'
		source.mkdir()
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(InteropFallback LANGUAGES CXX)\n'
			'set(BUILD_TESTING OFF)\nset(VEROSCRIPT_INTEROP_STATIC ON)\n'
			'set(VEROSCRIPT_INTEROP_DEFAULT_VM OFF)\n'
			f'set(VEROSCRIPT_MODULE_ROOT "{ROOT.as_posix()}")\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptLocalization.cmake").as_posix()}")\n'
			'add_library(VeroScriptCpp INTERFACE)\n'
			f'add_subdirectory("{(ROOT / "VeroScriptInterop").as_posix()}" interop)\n'
			'get_target_property(includes VeroScriptInterop INCLUDE_DIRECTORIES)\n'
			'set(found OFF)\nforeach(directory IN LISTS includes)\n'
			'  if(EXISTS "${directory}/VeroScriptJsonString.h")\nset(found ON)\nendif()\n'
			'endforeach()\nif(NOT found)\nmessage(FATAL_ERROR "Missing private shared header")\nendif()\n'
			'get_target_property(public_includes VeroScriptInterop INTERFACE_INCLUDE_DIRECTORIES)\n'
			'if(public_includes MATCHES "Shared/Private")\n'
			'  message(FATAL_ERROR "Private support leaked into the exported interface")\n'
			'endif()\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build)

	def test_feature_selects_by_native_version_and_records_sdk_product_version(self):
		source = self.work / 'source'
		source.mkdir()
		template = (ROOT / 'VeroScript/Resources/Tools/CMake/VeroScriptConfig.cmake.in').read_text(encoding='utf-8')
		writer = ROOT / 'Resources/Tools/CMake/write-cmake-package-version.cmake'
		native = json.loads((ROOT / 'Resources/Tools/Packaging/ReleaseVersions.json').read_text(encoding='utf-8'))['nativeVersion']
		major, minor, patch = map(int, native.split('.'))
		next_patch = f'{major}.{minor}.{patch + 1}'
		next_minor = f'{major}.{minor + 1}.0'
		old_native = '0.2.1'
		prefixes = []
		pointer_size = struct.calcsize('P')
		other_pointer_size = 4 if pointer_size == 8 else 8
		for sdk_version, native_version, sdk_pointer_size in (
				('0.1.2', None, pointer_size), ('9.0.0', '0.2.0', pointer_size),
				('8.0.0', next_minor, pointer_size), ('7.1.0', next_patch, other_pointer_size),
				('7.0.0', next_patch, pointer_size), ('6.0.0', native, pointer_size),
				('5.0.0', old_native, pointer_size)):
			prefix = self.work / sdk_version
			prefixes.append(prefix.as_posix())
			directory = prefix / 'lib/cmake/VeroScript'
			directory.mkdir(parents=True)
			public = prefix / 'include/Script'
			public.mkdir(parents=True)
			(prefix / 'include/Tooling').mkdir()
			(public / 'VeroScriptJitBuild.h').write_text(
				f'#define VEROSCRIPT_NATIVE_EXTENSION_CONTRACT "{"a" * 64}"\n'
				f'#define VEROSCRIPT_CORE_IMPLEMENTATION_ID "{"b" * 64}"\n', encoding='utf-8')
			config = template
			for key, value in {'VERSION': sdk_version, 'NATIVE_VERSION': native_version or sdk_version, 'BUILD_ID': 'c' * 64,
							   'STATIC_PREFIX': '', 'STATIC_SUFFIX': '.fixture'}.items():
				config = config.replace(f'@{key}@', value)
			(directory / 'VeroScriptConfig.cmake').write_text(config, encoding='utf-8')
			self.run_cmake('-DOUTPUT_FILE=' + str(directory / 'VeroScriptConfigVersion.cmake'),
				'-DPACKAGE_SEMANTIC_VERSION=' + sdk_version, '-DPACKAGE_POINTER_SIZE=' + str(sdk_pointer_size),
				*(['-DPACKAGE_NATIVE_VERSION=' + native_version] if native_version else []), '-P', writer)
		(source / 'source.cpp').write_text('int example;\n', encoding='utf-8')
		helper = (ROOT / 'Resources/Tools/CMake/VeroScriptNativeVersion.cmake').as_posix()
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\nproject(FeatureSDK LANGUAGES CXX)\n'
			f'include("{helper}")\n'
			'if(CHECK_WITHOUT_POINTER_SIZE)\n  unset(CMAKE_SIZEOF_VOID_P)\nendif()\n'
			'add_library(sample STATIC source.cpp)\nvs_feature_bindings(sample Json)\n'
			'find_package(VeroScript ${EXPECTED_SDK_VERSION} EXACT CONFIG REQUIRED)\n'
			'vs_select_source_core(selected_sdk selected_core)\n', encoding='utf-8')
		for mode, requirement, expected_sdk, expected_native in (
				('official', '', '6.0.0', native),
				('custom-minimum', f'>={native}', '8.0.0', next_minor),
				('bounded', f'>={native} <{next_minor}', '7.0.0', next_patch),
				('exact', native, '6.0.0', native)):
			with self.subTest(mode=mode):
				build = self.work / mode
				args = ['-DVEROSCRIPT_JSON_CORE_REQUIREMENT=' + requirement] if requirement else [
					'-DCHECK_WITHOUT_POINTER_SIZE=ON']
				self.run_cmake('-S', source, '-B', build, '-DCMAKE_PREFIX_PATH=' + ';'.join(prefixes),
					'-DEXPECTED_SDK_VERSION=' + expected_sdk, '-DVS_VEROSCRIPT_JSON_VERSION=0.2.7', *args)
				receipt = json.loads((build / 'veroscript-feature-Json.json').read_text(encoding='utf-8'))
				self.assertEqual((receipt['coreVersion'], receipt['coreNativeVersion']), (expected_sdk, expected_native))
				self.assertEqual(receipt['requirements']['core'], requirement or native)
				self.assertEqual(receipt['version'], '0.2.7')
		result = subprocess.run([CMAKE, '-S', str(source), '-B', str(self.work / 'below-source-minimum'),
			'-DCMAKE_PREFIX_PATH=' + str(self.work / '5.0.0'), '-DEXPECTED_SDK_VERSION=5.0.0',
			'-DVEROSCRIPT_JSON_CORE_REQUIREMENT=' + old_native], cwd=self.work, text=True,
			capture_output=True, encoding='utf-8', errors='replace', timeout=180)
		self.assertNotEqual(result.returncode, 0)
		self.assertIn(f'VeroScript source requires Core >={native}; selected {old_native}', result.stdout + result.stderr)

	def test_root_bindings_use_the_selected_sdk_product_versions(self):
		build = self.work / 'root'
		native_version = json.loads((ROOT / 'Resources/Tools/Packaging/ReleaseVersions.json').read_text(encoding='utf-8'))['nativeVersion']
		self.run_cmake('-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=OFF',
			'-DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON', '-DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF',
			'-DVEROSCRIPT_BUILD_JSON=ON', '-DVEROSCRIPT_JSON_BUILD_BINDINGS=ON', '-DVEROSCRIPT_BUILD_GUI=ON',
			'-DVEROSCRIPT_GUI_SCRIPTING=ON', '-DVEROSCRIPT_GUI_BUILD_RMLUI=OFF',
			'-DVS_VEROSCRIPT_CORESDK_VERSION=7.0.0', '-DVS_VEROSCRIPT_CPP_VERSION=8.0.0')
		receipt = json.loads((build / 'veroscript-feature-Json.json').read_text(encoding='utf-8'))
		self.assertEqual((receipt['coreVersion'], receipt['coreNativeVersion']), ('7.0.0', native_version))
		json_config = build / 'Modules/Network/VeroScriptJson/VeroScriptJsonConfig.cmake'
		gui_config = build / 'Modules/Multimedia/VeroScriptGui/VeroScriptGuiConfig.cmake'
		self.assertIn('find_dependency(VeroScript 7.0.0 EXACT CONFIG)', json_config.read_text(encoding='utf-8'))
		self.assertIn('find_dependency(VeroScriptCpp 8.0.0 EXACT CONFIG COMPONENTS Runtime)',
			gui_config.read_text(encoding='utf-8'))

	def test_module_sdk_rejects_a_conflicting_imported_target_version(self):
		source, prefix = self.work / 'source', self.work / 'sdk'
		source.mkdir()
		helper = (ROOT / 'Resources/Tools/CMake/VeroScriptNativeVersion.cmake').as_posix()
		template = (ROOT / 'Modules/Network/VeroScriptJson/Resources/Tools/CMake/VeroScriptJsonConfig.cmake.in').as_posix()
		(source / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.25)
project(ExportFixture LANGUAGES NONE)
include("{helper}")
include(CMakePackageConfigHelpers)
add_library(VeroScriptJson INTERFACE)
set_target_properties(VeroScriptJson PROPERTIES EXPORT_NAME Json)
vs_prepare_sdk_version_check(VeroScriptJson 0.1.4)
configure_package_config_file("{template}" "${{CMAKE_BINARY_DIR}}/VeroScriptJsonConfig.cmake"
	INSTALL_DESTINATION .)
write_basic_package_version_file("${{CMAKE_BINARY_DIR}}/VeroScriptJsonConfigVersion.cmake"
	VERSION 0.1.4 COMPATIBILITY ExactVersion ARCH_INDEPENDENT)
export(TARGETS VeroScriptJson NAMESPACE VeroScript:: FILE "${{CMAKE_BINARY_DIR}}/VeroScriptJsonTargets.cmake")
''', encoding='utf-8')
		self.run_cmake('-S', source, '-B', prefix)
		consumer = self.work / 'consumer'
		consumer.mkdir()
		(consumer / 'CMakeLists.txt').write_text('''
cmake_minimum_required(VERSION 3.25)
project(ConsumeFixture LANGUAGES NONE)
if(TEST_CONFLICT)
	add_library(VeroScript::Json INTERFACE IMPORTED)
	set_property(TARGET VeroScript::Json PROPERTY VEROSCRIPT_SDK_TARGET_VERSION 0.1.2)
	set(expected 0.1.2)
	find_package(VeroScriptJson 0.1.4 EXACT CONFIG QUIET)
	if(VeroScriptJson_FOUND OR NOT VeroScriptJson_NOT_FOUND_MESSAGE MATCHES "SDK version is already imported")
		message(FATAL_ERROR "An incompatible SDK target was accepted")
	endif()
else()
	set(expected 0.1.4)
	find_package(VeroScriptJson 0.1.4 EXACT CONFIG REQUIRED)
	find_package(VeroScriptJson 0.1.4 EXACT CONFIG REQUIRED)
endif()
get_target_property(actual VeroScript::Json VEROSCRIPT_SDK_TARGET_VERSION)
if(NOT actual STREQUAL expected)
	message(FATAL_ERROR "The imported target lost its actual SDK version")
endif()
''', encoding='utf-8')
		for conflict in ('OFF', 'ON'):
			self.run_cmake('-S', consumer, '-B', self.work / ('consume-' + conflict),
				'-DVeroScriptJson_DIR=' + prefix.as_posix(), '-DTEST_CONFLICT=' + conflict)

	def test_native_sdk_preparation_builds_product_and_optional_backend(self):
		source = self.work / 'source'
		source.mkdir()
		(source / 'main.cpp').write_text('int main() { return 0; }\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\nproject(SdkPrerequisites LANGUAGES CXX)\n'
			'add_library(VeroScriptInterop MODULE main.cpp)\n'
			'file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/product-$<CONFIG>.txt" '
			'CONTENT "$<TARGET_FILE:VeroScriptInterop>")\n'
			'if(TEST_BACKEND)\nadd_library(VeroScriptAsmJitBackend MODULE main.cpp)\n'
			'file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/backend-$<CONFIG>.txt" '
			'CONTENT "$<TARGET_FILE:VeroScriptAsmJitBackend>")\nendif()\n', encoding='utf-8')
		script = (ROOT / 'Resources/Tools/CMake/VeroScriptInteropNativeSdkTest.cmake').read_text(encoding='utf-8')
		setup = script.split('execute_process(COMMAND "${CMAKE_COMMAND}" --install', 1)[0]
		(source / 'prepare.cmake').write_text(setup, encoding='utf-8')
		for use_backend in (False, True):
			with self.subTest(jit=use_backend):
				build = self.work / ('with-backend' if use_backend else 'without-backend')
				self.run_cmake('-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
					'-DTEST_BACKEND=' + ('ON' if use_backend else 'OFF'))
				arguments = ['-DBUILD=' + str(build), '-DCONFIG=Release']
				if use_backend:
					arguments.append('-DJIT_BACKEND_TARGET=VeroScriptAsmJitBackend')
				self.run_cmake(*arguments, '-P', source / 'prepare.cmake')
				self.assertTrue(Path((build / 'product-Release.txt').read_text(encoding='utf-8')).is_file())
				if use_backend:
					self.assertTrue(Path((build / 'backend-Release.txt').read_text(encoding='utf-8')).is_file())

	def test_interop_test_builds_its_configured_jit_backend(self):
		source, build = self.work / 'source', self.work / 'build'
		source.mkdir()
		(source / 'main.cpp').write_text('int main() { return 0; }\n', encoding='utf-8')
		interop = (ROOT / 'VeroScriptInterop/CMakeLists.txt').read_text(encoding='utf-8')
		setup = interop[interop.index('if(BUILD_TESTING AND TARGET VeroScriptAsmJitBackend)'):]
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(InteropBackendDependency LANGUAGES CXX)\n'
			'enable_testing()\nset(BUILD_TESTING ON)\nset(VEROSCRIPT_INTEROP_STATIC ON)\n'
			'add_library(VeroScriptAsmJitBackend MODULE main.cpp)\n'
			'foreach(name Tests ExtendedTests MemoryTests LanguageStateTests)\n'
			'  add_executable(VeroScriptInterop${name} main.cpp)\n'
			'  add_test(NAME VeroScriptInterop${name} COMMAND VeroScriptInterop${name})\n'
			'endforeach()\n'
			'file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/backend-$<CONFIG>.txt" '
			'CONTENT "$<TARGET_FILE:VeroScriptAsmJitBackend>")\n' + setup, encoding='utf-8')
		self.run_cmake('-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release')
		self.run_cmake('--build', build, '--config', 'Release', '--target', 'VeroScriptInteropTests', '--parallel', '2')
		backend = Path((build / 'backend-Release.txt').read_text(encoding='utf-8'))
		self.assertTrue(backend.is_file(), 'Building the test must produce its configured dynamic backend')

	def test_vm_setup_reaches_tests_declared_with_relative_filenames(self):
		source, build = self.work / 'source', self.work / 'build'
		tests = source / 'Resources/Tests'
		tests.mkdir(parents=True)
		(tests / 'main.cpp').write_text('int main() { return 0; }\n', encoding='utf-8')
		(tests / 'CMakeLists.txt').write_text(
			'add_executable(relative-test main.cpp)\n'
			'add_custom_target(test-assets)\n'
			'add_library(test-contract INTERFACE)\n', encoding='utf-8')
		(source / 'main.cpp').write_text('int main() { return 0; }\n', encoding='utf-8')
		(source / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(VmTestSetup LANGUAGES CXX)\n'
			'set(BUILD_TESTING ON)\n'
			f'set(VEROSCRIPT_MODULE_ROOT "{ROOT.as_posix()}")\n'
			'add_library(VeroScriptBytecodeVmBackend MODULE main.cpp)\n'
			'add_executable(production main.cpp)\n'
			'add_executable(explicit-test Resources/Tests/main.cpp)\n'
			f'include("{(ROOT / "Resources/Tools/CMake/VeroScriptVmTests.cmake").as_posix()}")\n'
			'add_subdirectory(Resources/Tests)\n'
			'function(check_vm_tests)\n'
			'  foreach(target relative-test explicit-test)\n'
			'    get_target_property(includes ${target} INCLUDE_DIRECTORIES)\n'
			'    get_target_property(definitions ${target} COMPILE_DEFINITIONS)\n'
			'    get_target_property(dependencies ${target} MANUALLY_ADDED_DEPENDENCIES)\n'
			'    if(NOT "${VEROSCRIPT_MODULE_ROOT}/VeroScript/Private/Tests" IN_LIST includes OR\n'
			'        NOT definitions MATCHES "VEROSCRIPT_TEST_VM_LIBRARY=" OR\n'
			'        NOT "VeroScriptBytecodeVmBackend" IN_LIST dependencies)\n'
			'      message(FATAL_ERROR "Missing explicit VM setup for ${target}")\n'
			'    endif()\n'
			'  endforeach()\n'
			'  get_target_property(definitions production COMPILE_DEFINITIONS)\n'
			'  if(definitions MATCHES "VEROSCRIPT_TEST_VM_LIBRARY")\n'
			'    message(FATAL_ERROR "VM test setup leaked into a production target")\n'
			'  endif()\n'
			'endfunction()\n'
			'cmake_language(DEFER CALL check_vm_tests)\n', encoding='utf-8')
		self.run_cmake('-S', source, '-B', build)


if __name__ == '__main__':
	unittest.main()
