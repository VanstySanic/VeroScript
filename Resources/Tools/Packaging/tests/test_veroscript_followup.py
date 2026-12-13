# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Release source coverage, independent versions and GUI plugin contracts."""
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import zipfile

TOOLS = Path(__file__).resolve().parents[1]
REPO = TOOLS.parents[2]
sys.path.insert(0, str(TOOLS))
from veroscript_products import ALL_BUSINESSES, IDE_PRODUCTS, check_product_inventory, business_route
from veroscript_ide import ide_build_selection, stage_ide, verify_ide_artifact, verify_jetbrains_pair
from veroscript_module_packages import verify_installable_consumers
from veroscript_products import FOUNDATION_PACKAGE_NAMES
from veroscript_applications import finalize_application_sdk, verify_application_payload
from veroscript_vm import stage_backend
from test_veroscript_ide import vsix


class FollowupTests(unittest.TestCase):
	def setUp(self):
		self.temp = tempfile.TemporaryDirectory(prefix='vero-release-contract-')
		self.addCleanup(self.temp.cleanup)
		self.root = Path(self.temp.name).resolve()

	def test_inventory_rejects_an_unregistered_product_source(self):
		routes = [('Extensions/Editor/VSCode/FutureEditor', 'package.json'),
				  ('Extensions/Platform/Mobile/VeroScriptFuture', 'CMakeLists.txt'),
				  ('Extensions/Language/FutureLanguage', 'CMakeLists.txt'),
				  ('Modules/Future/VeroScriptExtra', 'CMakeLists.txt')]
		for index, (route, marker) in enumerate(routes):
			with self.subTest(route=route):
				root = self.root / str(index)
				file = root / route / marker
				file.parent.mkdir(parents=True)
				file.write_text('{}')
				if marker == 'CMakeLists.txt':
					(file.parent / 'Public').mkdir()
				if route.startswith('Extensions/Language/'):
					(root / 'Extensions/Language/Rust').mkdir()
				with patch('veroscript_paths.module_root', return_value=root):
					with self.assertRaisesRegex(ValueError, 'Unregistered release product') as error:
						check_product_inventory(root)
					self.assertIn(route, str(error.exception))

	def test_inventory_registers_the_desktop_language_distributions(self):
		languages = ('Java', 'JavaScript', 'Lua', 'Rust', 'TypeScript', 'VisualBasic')
		for name in languages:
			(self.root / 'Extensions/Language' / name).mkdir(parents=True)
		with patch('veroscript_paths.module_root', return_value=self.root):
			self.assertEqual(check_product_inventory(self.root),
				{'businesses': len(ALL_BUSINESSES), 'moduleSources': 28, 'editorSources': 4})
		self.assertEqual(len(ALL_BUSINESSES), 48)
		for name in languages:
			with self.subTest(name=name):
				self.assertEqual(business_route(name), 'Extensions/Language/' + name)

	def test_inventory_rejects_a_language_that_is_both_staged_and_registered(self):
		with patch('veroscript_paths.module_root', return_value=self.root), \
				patch('veroscript_products.STAGED_LANGUAGE_SOURCE_DIRECTORIES', {'Extensions/Language/Cpp'}):
			with self.assertRaisesRegex(ValueError, 'Released language sources must be removed'):
				check_product_inventory(self.root)

	def test_real_inventory_and_gui_routes_are_complete(self):
		self.assertEqual(check_product_inventory(REPO), {'businesses': len(ALL_BUSINESSES), 'moduleSources': 28, 'editorSources': 4})
		for business in ('GuiVSCode', 'GuiJetBrains'):
			family = 'VSCode' if business == 'GuiVSCode' else 'JetBrains'
			self.assertEqual(business_route(business), 'Extensions/Editor/' + family + '/' + business)
		self.assertEqual(ide_build_selection(['GuiVSCode']), ['VSCode', 'GuiVSCode'])
		self.assertEqual(ide_build_selection(['GuiJetBrains']), ['JetBrains', 'GuiJetBrains'])

	def test_gui_vsix_requires_its_base_and_retains_editor_schemas(self):
		artifact = self.root / 'VeroScriptGuiVSCode-2.3.4.vsix'
		package = {'name': 'veroscript-gui', 'publisher': 'VanstySanic', 'version': '2.3.4',
				   'main': './dist/extension.cjs', 'extensionDependencies': ['VanstySanic.veroscript']}
		def write():
			vsix(artifact, '2.3.4', {'extension/package.json': json.dumps(package),
				'extension.vsixmanifest': '<PackageManifest><Metadata><Identity Id="veroscript-gui" Publisher="VanstySanic" Version="2.3.4"/></Metadata></PackageManifest>'})
		write()
		verify_ide_artifact(artifact, 'GuiVSCode', '2.3.4')
		package['extensionDependencies'] = []
		write()
		with self.assertRaisesRegex(ValueError, 'base extension dependency'):
			verify_ide_artifact(artifact, 'GuiVSCode', '2.3.4')

	def test_gui_jetbrains_jar_has_an_independent_identity_and_dependency(self):
		artifact = self.root / 'VeroScriptGuiJetBrains-2.3.4.zip'
		def write(depends):
			data = io.BytesIO()
			with zipfile.ZipFile(data, 'w') as jar:
				jar.writestr('META-INF/plugin.xml', '<idea-plugin><id>com.vanstysanic.veroscript.gui</id><version>2.3.4</version><idea-version since-build="262.10315.191"/>' + depends + '</idea-plugin>')
				jar.writestr('META-INF/LICENSE', 'MIT')
				jar.writestr('com/vanstysanic/veroscript/gui/jetbrains/Gui.class', 'compiled')
			with zipfile.ZipFile(artifact, 'w') as archive:
				archive.writestr('VeroScriptGuiJetBrains/lib/VeroScriptGuiJetBrains-2.3.4.jar', data.getvalue())
		write('<depends>com.vanstysanic.veroscript</depends>')
		verify_ide_artifact(artifact, 'GuiJetBrains', '2.3.4')
		write('')
		with self.assertRaisesRegex(ValueError, 'base plugin dependency'):
			verify_ide_artifact(artifact, 'GuiJetBrains', '2.3.4')

	def test_vm_uses_its_configured_product_version_and_rejects_a_stale_binary(self):
		build = self.root / 'build'
		build.mkdir()
		(build / 'CMakeCache.txt').write_text('VS_VEROSCRIPT_VM_VERSION:STRING=2.3.4\n')
		descriptor = {'id': 'vs-bytecode', 'version': '2.3.4', 'target': {'os': 'windows', 'arch': 'x64',
			'environment': 'msvc', 'coreBuild': 'a' * 64, 'core': '0.1.1', 'abis': {'vm': 'abi'}}}
		def install(build, destination, component, config):
			destination.mkdir()
			(destination / 'VeroScriptVmBytecode.dll').write_bytes(b'fixture')
		with patch('veroscript_vm.install', side_effect=install), patch('veroscript_vm.subprocess.check_output', side_effect=lambda *a, **k: json.dumps(descriptor)):
			output = self.root / 'backend'
			stage_backend(build, output, self.root / 'tool')
			self.assertEqual(json.loads((output / 'veroscript-package.json').read_text())['version'], '2.3.4')
			descriptor['version'] = '0.1.1'
			with self.assertRaisesRegex(ValueError, 'identity does not match'):
				stage_backend(build, self.root / 'stale', self.root / 'tool', package_version='2.3.4')

	def test_layout_preview_uses_registered_versions_and_does_not_publish(self):
		from veroscript_release_plan import release_plan
		config = {'businesses': {name: '0.1.1' for name in ALL_BUSINESSES}}
		config['businesses'].update(CoreSDK='2.3.4', GuiVSCode='3.4.5')
		before = set(self.root.iterdir())
		plan = release_plan(REPO, config, ['win-x64', 'linux-x64'])
		tree = plan['directories']['Release']
		self.assertTrue(plan['previewOnly'])
		self.assertIn('VeroScriptGuiVSCode-3.4.5.vsix', tree['Extensions']['Editor']['VSCode']['GuiVSCode']['any']['3.4.5']['packages'])
		self.assertIn('VeroScriptSDK-2.3.4-win-x64.zip', tree['CoreSDK']['win-x64']['2.3.4']['sdks'])
		self.assertIn('vs-bytecode-vm-0.1.1-linux-x64.vspkg', tree['Modules']['Execution']['Vm']['linux-x64']['0.1.1']['packages'])
		self.assertNotIn('Installer', json.dumps(tree['Modules']))
		self.assertEqual(set(self.root.iterdir()), before)

	def test_runtime_receipt_checks_complete_members_even_when_audit_entries_are_truncated(self):
		import hashlib
		from veroscript_release import archive_entries
		from application_fixtures import application_archive
		source = self.root / 'RuntimeFixture'
		source.mkdir()
		payload = b'large-runtime-payload' * 100000
		(source / 'veroscript-runtime').write_bytes(payload)
		(source / 'veroscript-launcher').write_bytes(b'launcher')
		(source / 'runtime-manifest.json').write_text('{"application":true}')
		for name in ('licenses/application/json/LICENSE.MIT', 'licenses/application/miniz/LICENSE', 'licenses/application/sha256/LICENSE', 'LICENSE', 'Vm/libVeroScriptVmBytecode.so', 'stdlib/core.vs'):
			file = source / name
			file.parent.mkdir(parents=True, exist_ok=True)
			file.write_bytes(b'functional fixture')
		receipt = {'format': 'veroscript-runtime', 'formatVersion': '0.1.1', 'applicationProtocol': '0.1.1',
			'target': {'os': 'linux', 'arch': 'x64', 'environment': 'gnu', 'core': '0.1.1', 'coreBuild': 'a'*64,
				'abis': {'vm':'abi'}, 'minimumVersions': {}, 'capabilities': []},
			'executable': 'veroscript-runtime', 'stdlib': ['stdlib'], 'extensions': {},
			'files': [{'path': 'veroscript-runtime', 'bytes': str(len(payload)), 'sha256': hashlib.sha256(payload).hexdigest(), 'mode': '0755'}]}
		for name in ('LICENSE', 'Vm/libVeroScriptVmBytecode.so', 'stdlib/core.vs',
			'licenses/application/json/LICENSE.MIT', 'licenses/application/miniz/LICENSE', 'licenses/application/sha256/LICENSE'):
			data = (source / name).read_bytes()
			receipt['files'].append({'path': name, 'bytes': str(len(data)), 'sha256': hashlib.sha256(data).hexdigest(), 'mode': '0644'})
		for suffix in ('.zip', '.tar.gz'):
			for stale in (False, True):
				with self.subTest(suffix=suffix, stale=stale):
					receipt['files'][0]['sha256'] = 'b'*64 if stale else hashlib.sha256(payload).hexdigest()
					(source / 'veroscript-runtime.json').write_text(json.dumps(receipt))
					archive = self.root / ('RuntimeFixture' + suffix)
					application_archive(source, archive, 'veroscript-runtime')
					entries = archive_entries(archive, max_entry_bytes=4096)
					arguments = (archive, entries, 'RuntimeFixture/', 'runtime', ('linux', 'x64'), None, 'a'*64, '0.1.1')
					if stale:
						with self.assertRaisesRegex(ValueError, 'receipt differs'):
							verify_application_payload(*arguments)
					else:
						verify_application_payload(*arguments)

	def test_readonly_package_runtime_sdk_requires_its_exports_and_exact_core_identity(self):
		prefix = 'SDK/'
		folder = 'lib/cmake/VeroScriptPackageRuntime/'
		config = folder + 'VeroScriptPackageRuntimeConfig.cmake'
		pin = folder + 'VeroScriptPackageRuntimeCoreBuild.cmake'
		entries = {prefix + name: (b'functional fixture', 0o644) for name in (
			'include/PackageManager/VeroScriptPackageManager.h',
			'lib/libVeroScriptPackageRuntime.a', 'lib/libVeroScriptPackageZip.a',
			folder + 'VeroScriptPackageRuntimeTargets.cmake', folder + 'VeroScriptPackageRuntimeConfigVersion.cmake',
			'licenses/package-runtime/json/LICENSE.MIT', 'licenses/package-runtime/miniz/LICENSE',
			'licenses/package-runtime/sha256/LICENSE')}
		entries[prefix + 'sdk-manifest.json'] = (b'{"application":false,"packageRuntime":true,"buildSystem":false}', 0o644)
		from veroscript_package_format import SDK_HEADER
		header = REPO / 'VeroScriptPackageManager/Public/VeroScriptPackageContracts.h'
		entries[prefix + SDK_HEADER] = (header.read_bytes(), 0o644)
		entries[prefix + config] = (b'find_dependency(VeroScript 2.3.4 EXACT CONFIG)', 0o644)
		entries[prefix + pin] = (('set(VeroScriptPackageRuntime_CORE_BUILD_ID "' + 'a'*64 + '")').encode(), 0o644)
		def verify(payload):
			verify_application_payload(self.root / 'unused.zip', payload, prefix, 'core-sdk', ('linux', 'x64'), '2.3.4', 'a'*64, '0.1.1')
		verify(entries)
		for missing in ('lib/libVeroScriptPackageZip.a', folder + 'VeroScriptPackageRuntimeTargets.cmake',
						'licenses/package-runtime/miniz/LICENSE', config, SDK_HEADER):
			with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, 'payload|declared feature'):
				verify({name: value for name, value in entries.items() if name != prefix + missing})
		for name, data in ((config, b'find_dependency(VeroScript 0.1.1 EXACT CONFIG)'),
						   (pin, ('set(VeroScriptPackageRuntime_CORE_BUILD_ID "' + 'b'*64 + '")').encode())):
			with self.subTest(stale=name), self.assertRaisesRegex(ValueError, 'Core version/build identity mismatch'):
				verify({**entries, prefix + name: (data, 0o644)})

	def test_gui_only_staging_builds_the_base_but_collects_only_the_selected_addon(self):
		for addon, base in (('GuiVSCode', 'VSCode'), ('GuiJetBrains', 'JetBrains')):
			with self.subTest(addon=addon):
				repo = self.root / addon
				runtime = repo / 'runtime'
				runtime.mkdir(parents=True)
				(runtime / ('veroscript.exe' if sys.platform == 'win32' else 'veroscript')).write_bytes(b'fixture')
				(runtime / ('veroscript-lsp.exe' if sys.platform == 'win32' else 'veroscript-lsp')).write_bytes(b'fixture')
				project = repo / 'installed GUI 中文'
				(project / '.veroscript').mkdir(parents=True)
				(project / 'veroscript-project.json').write_text('{}')
				versions = {base: '2.3.4', addon: '3.4.5'}
				for business in (base, addon):
					product = IDE_PRODUCTS[business]
					source = repo / product['source']
					source.mkdir(parents=True)
					if product['family'] == 'vscode':
						(source / 'package.json').write_text(json.dumps({'name': product['package'], 'version': versions[business]}))
						artifact = source / 'out' / (product['package'] + '-' + versions[business] + '.vsix')
					else:
						artifact = source / 'build/distributions' / (product['artifact'] + '-' + versions[business] + '.zip')
					artifact.parent.mkdir(parents=True)
					artifact.write_bytes(b'fixture archive')
				calls = []
				def run(command, **kwargs):
					calls.append((command, kwargs['cwd'], dict(kwargs['env'])))
					return subprocess.CompletedProcess(command, 0)
				with patch('veroscript_ide.module_root', return_value=repo), patch('veroscript_ide.check_ide_sources'), \
						patch('veroscript_ide.shutil.which', side_effect=lambda name: str(repo / name)), \
						patch('veroscript_ide.subprocess.run', side_effect=run), patch('veroscript_ide.verify_ide_artifact', return_value=None), \
						patch('veroscript_ide.verify_jetbrains_pair') as pair, \
						patch('veroscript_ide.os', SimpleNamespace(name=os.name, environ={
							'VEROSCRIPT_JETBRAINS_IDE_PATH': str(repo / 'rider'),
							'VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH': str(repo / 'stale-fixture')})):
					pins = {}
					result = stage_ide(repo, repo / 'candidate', versions, [addon], runtime,
									   dependency_pins=pins, gui_test_project=project if addon == 'GuiVSCode' else None)
					if addon == 'GuiJetBrains':
						self.assertEqual(set(pair.call_args.args[1]), {base, addon})
					else:
						self.assertFalse(pair.called)
				self.assertEqual(set(result), {addon})
				self.assertEqual(pins[addon][base]['version'], versions[base])
				self.assertEqual(pins[addon][base]['buildId'], hashlib.sha256(b'fixture archive').hexdigest())
				self.assertEqual(len(list((repo / 'candidate/ide').iterdir())), 1)
				self.assertEqual({cwd for _, cwd, _ in calls}, {repo / IDE_PRODUCTS[name]['source'] for name in (base, addon)})
				if addon == 'GuiVSCode':
					self.assertTrue(any('--folderless' in command for command, _, _ in calls))
					gui_tests = [env for command, cwd, env in calls
						if '--packaged' in command and cwd == repo / IDE_PRODUCTS[addon]['source']]
					self.assertEqual(len(gui_tests), 1)
					test_env = gui_tests[0]
					self.assertEqual(test_env['VEROSCRIPT_GUI_TEST_NATIVE'], '1')
					self.assertEqual(test_env['VEROSCRIPT_GUI_TEST_LSP'], '1')
					self.assertEqual(test_env['VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH'], str(project))
					self.assertEqual(test_env['VEROSCRIPT_TEST_RUNTIME'], str(runtime))
					test_directory = Path(test_env['VEROSCRIPT_TEST_DIRECTORY'])
					self.assertEqual(test_directory.parent, project)
					self.assertFalse(test_directory.exists())
				else:
					for command, _, env in calls:
						self.assertIn(':buildPlugin', command)
						self.assertNotIn(':verifyPlugin', command)
						self.assertEqual(env['VEROSCRIPT_TEST_RUNTIME'], str(runtime))
						self.assertNotIn('VEROSCRIPT_GUI_TEST_LSP', env)

	def test_gui_vscode_requires_an_installed_project_and_runtime_lsp_before_building(self):
		runtime = self.root / 'runtime'
		runtime.mkdir()
		(runtime / ('veroscript.exe' if sys.platform == 'win32' else 'veroscript')).write_bytes(b'fixture')
		project = self.root / 'project'
		(project / '.veroscript').mkdir(parents=True)
		environment = {}
		with patch('veroscript_ide.check_ide_sources'), \
				patch('veroscript_ide.os', SimpleNamespace(name=os.name, environ=environment)):
			args = (self.root, self.root / 'candidate', {}, ['GuiVSCode'], runtime)
			with self.assertRaisesRegex(ValueError, 'GuiVSCode acceptance requires an absolute'):
				stage_ide(*args)
			with self.assertRaisesRegex(ValueError, 'GuiVSCode acceptance requires an installed package project'):
				stage_ide(*args, gui_test_project=project)
			(project / 'veroscript-project.json').write_text('{}')
			environment['VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH'] = str(project)
			with self.assertRaisesRegex(ValueError, 'GuiVSCode acceptance requires veroscript-lsp'):
				stage_ide(*args)

	def test_installable_consumers_leave_the_requested_gui_fixture_ready(self):
		candidate = self.root / 'release'
		(candidate / 'modules').mkdir(parents=True)
		build = self.root / 'build'
		(build / 'bin').mkdir(parents=True)
		(build / 'bin/veroscript.exe').touch()
		tool = build / 'bin/package-tool.exe'
		tool.touch()
		components = {'Gui': ('application-prepare', 'gui'), 'RmlUi': ('gui', 'rmlui')}
		for business, (service, backend) in components.items():
			name = FOUNDATION_PACKAGE_NAMES[business]
			with zipfile.ZipFile(candidate / 'modules' / f'{name}-0.3.1-win-x64.vspkg', 'w') as archive:
				archive.writestr('veroscript-package.json', json.dumps({'name': name, 'version': '0.3.1',
					'entries': {'backends': [{'service': service, 'id': backend}]}}))
		fixture = self.root / 'gui fixture'
		project = fixture / 'project'
		configuration = project / 'veroscript-project.json'
		commands = []
		def run(command, **options):
			if command[0] == str(tool) and command[1] == 'command':
				commands.append(command[2])
				target_project = Path(next(arg.split('=', 1)[1] for arg in command if arg.startswith('--path=')))
				if command[2] == 'install':
					(target_project / '.veroscript').mkdir(exist_ok=True)
				elif command[2] == 'uninstall':
					(target_project / 'veroscript-project.json').write_text('{}')
			return subprocess.CompletedProcess(command, int(options.get('capture_output', False)))
		with self.assertRaisesRegex(ValueError, 'GuiVSCode acceptance requires installable Gui and RmlUi'):
			verify_installable_consumers(self.root, candidate, {'Gui': build}, ['Gui'], 'win-x64', tool, gui_fixture_root=fixture)
		with patch('veroscript_foundation_packages.subprocess.run', side_effect=run), \
				patch('veroscript_foundation_packages.subprocess.check_output',
					  return_value='provider application-prepare/gui\nprovider gui/rmlui\n'):
			self.assertEqual(verify_installable_consumers(self.root, candidate, dict.fromkeys(components, build),
				list(components), 'win-x64', tool, gui_fixture_root=fixture), project)
		self.assertEqual(commands, ['install', 'verify', 'install', 'disable', 'enable', 'uninstall', 'verify', 'install', 'verify'])
		self.assertEqual(set(json.loads(configuration.read_text())['dependencies']),
						 {FOUNDATION_PACKAGE_NAMES[name] for name in components})

	def test_joint_staging_retains_base_bytes_when_the_included_project_overwrites_its_output(self):
		products = ('JetBrains', 'GuiJetBrains')
		versions = {business: '0.1.1' for business in products}
		payloads = {business: (business + ' standalone build').encode() for business in products}
		artifacts = {}
		for business in products:
			source = self.root / IDE_PRODUCTS[business]['source']
			artifact = source / 'build/distributions' / (IDE_PRODUCTS[business]['artifact'] + '-0.1.1.zip')
			artifact.parent.mkdir(parents=True)
			artifact.write_bytes(payloads[business])
			artifacts[business] = artifact
		runtime = self.root / 'runtime'
		runtime.mkdir()
		(runtime / ('veroscript.exe' if sys.platform == 'win32' else 'veroscript')).write_bytes(b'fixture')
		def run(command, **kwargs):
			if kwargs['cwd'] == self.root / IDE_PRODUCTS['GuiJetBrains']['source']:
				artifacts['JetBrains'].write_bytes(b'included project rebuild')
			return subprocess.CompletedProcess(command, 0)
		def verify_pair(repo, selected, release_versions, env):
			for business in products:
				self.assertEqual(selected[business].read_bytes(), payloads[business])
		with patch('veroscript_ide.module_root', return_value=self.root), patch('veroscript_ide.check_ide_sources'), \
				patch('veroscript_ide.subprocess.run', side_effect=run), patch('veroscript_ide.verify_ide_artifact', return_value=None), \
				patch('veroscript_ide.verify_jetbrains_pair', side_effect=verify_pair) as pair, \
				patch('os.environ', dict(os.environ, VEROSCRIPT_JETBRAINS_IDE_PATH=str(self.root / 'rider'))):
			output = self.root / 'candidate'
			stage_ide(self.root, output, versions, products, runtime)
			pair.assert_called_once()
		for business in products:
			self.assertEqual((output / 'ide' / artifacts[business].name).read_bytes(), payloads[business])
		self.assertEqual(artifacts['JetBrains'].read_bytes(), b'included project rebuild')

	def test_joint_verifier_checks_both_results_and_the_selected_local_dependency(self):
		ide = self.root / 'rider'
		ide.mkdir()
		(ide / 'product-info.json').write_text(json.dumps({'productCode': 'RD', 'version': '2026.2.2'}))
		source = self.root / IDE_PRODUCTS['GuiJetBrains']['source']
		source.mkdir(parents=True)
		(source / 'gradle.properties').write_text('platformVersion=2026.2.2\n')
		tool = self.root / 'verifier-all.jar'
		tool.write_bytes(b'fixture')
		env = {'VEROSCRIPT_JETBRAINS_IDE_PATH': str(ide), 'VEROSCRIPT_JETBRAINS_VERIFIER_JAR': str(tool)}
		versions = {'JetBrains': '2.3.4', 'GuiJetBrains': '3.4.5'}
		artifacts = {name: self.root / (name + '.zip') for name in versions}
		for artifact in artifacts.values():
			artifact.write_bytes(b'fixture')
		for mode in ('success', 'wrong-base-version', 'incompatible', 'problem-report', 'missing-verdict'):
			def run(command, **kwargs):
				pair = Path(next(arg[1:] for arg in command if arg.startswith('@'))).read_text(encoding='utf-8')
				self.assertIn('path:' + str(artifacts['JetBrains']), pair)
				self.assertIn('path:' + str(artifacts['GuiJetBrains']), pair)
				report = Path(command[command.index('-verification-reports-dir') + 1])
				for name, version in versions.items():
					directory = report / 'RD-build/plugins' / IDE_PRODUCTS[name]['id'] / version
					directory.mkdir(parents=True)
					if mode != 'missing-verdict':
						(directory / 'verification-verdict.txt').write_text('Not compatible' if mode == 'incompatible' else 'Compatible. 1 usage of deprecated API')
					if mode == 'problem-report':
						(directory / 'compatibility-problems.txt').write_text('broken ABI')
					dependency = '2.3.0' if mode == 'wrong-base-version' else versions['JetBrains']
					(directory / 'dependencies.txt').write_text('com.vanstysanic.veroscript:' + dependency + '\n')
				return subprocess.CompletedProcess(command, 0, 'checked', '')
			with self.subTest(mode=mode), patch('veroscript_ide.module_root', return_value=self.root), patch('veroscript_ide.shutil.which', return_value='java'), patch('veroscript_ide.subprocess.run', side_effect=run):
				if mode == 'success':
					verify_jetbrains_pair(self.root, artifacts, versions, env)
				else:
					with self.assertRaisesRegex(ValueError, 'Verifier|verification|verified'):
						verify_jetbrains_pair(self.root, artifacts, versions, env)

	@unittest.skipUnless(shutil.which('cmake'), 'CMake is required for VM version configuration')
	def test_vm_configures_an_independent_version_without_building_a_backend(self):
		prefix = self.root / 'contract/lib/cmake/VeroScriptExecutionContract'
		prefix.mkdir(parents=True)
		(prefix / 'VeroScriptExecutionContractConfig.cmake').write_text('add_library(VeroScript::VeroScriptExecutionContract INTERFACE IMPORTED)\n')
		(prefix / 'VeroScriptExecutionContractConfigVersion.cmake').write_text('set(PACKAGE_VERSION "0.1.1")\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\nset(PACKAGE_VERSION_EXACT TRUE)\n')
		build = self.root / 'vm-configure'
		result = subprocess.run(['cmake', '-S', str(REPO / 'Modules/Execution/VeroScriptBytecodeVm'), '-B', str(build),
			'-DCMAKE_PREFIX_PATH=' + str(self.root / 'contract'), '-DVS_VEROSCRIPT_VM_VERSION=2.3.4', '-DBUILD_TESTING=OFF'],
			capture_output=True, text=True, timeout=120)
		self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
		self.assertIn('#define VEROSCRIPT_VM_VERSION "2.3.4"', (build / 'Generated/VeroScriptVmBuild.h').read_text())
		self.assertIn('set(VeroScriptBytecodeVm_VERSION "2.3.4")', (build / 'VeroScriptBytecodeVmConfig.cmake').read_text())
		self.assertFalse(list(build.glob('**/VeroScriptVmBytecode.dll')))
		# Configure the real external SDK consumer with independently versioned
		# Core and VM exports. Imported fixture targets require no native build.
		vm = prefix.parent / 'VeroScriptBytecodeVm'
		vm.mkdir()
		for name in ('VeroScriptBytecodeVmConfig.cmake', 'VeroScriptBytecodeVmConfigVersion.cmake'):
			shutil.copy2(build / name, vm / name)
		(vm / 'VeroScriptBytecodeVmTargets.cmake').write_text('add_library(VeroScript::VeroScriptBytecodeVm INTERFACE IMPORTED)\n')
		core = prefix.parent / 'VeroScript'
		core.mkdir()
		(core / 'VeroScriptConfig.cmake').write_text('add_library(VeroScript::VeroScript INTERFACE IMPORTED)\nadd_library(VeroScript::VeroScriptTooling INTERFACE IMPORTED)\n')
		(core / 'VeroScriptConfigVersion.cmake').write_text('set(PACKAGE_VERSION "3.4.5")\nif(PACKAGE_FIND_VERSION VERSION_EQUAL PACKAGE_VERSION)\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\nset(PACKAGE_VERSION_EXACT TRUE)\nendif()\n')
		consumer = subprocess.run(['cmake', '-S', str(REPO / 'VeroScript/Resources/Examples/EmbedMinimal'),
			'-B', str(self.root / 'sdk-consumer'), '-DCMAKE_PREFIX_PATH=' + str(self.root / 'contract'),
			'-DVEROSCRIPT_SDK_PACKAGE_VERSION=3.4.5'], capture_output=True, text=True, timeout=120)
		self.assertEqual(consumer.returncode, 0, consumer.stdout + consumer.stderr)

	@unittest.skipUnless(shutil.which('cmake'), 'CMake is required for export consumption')
	def test_application_exports_consume_an_independently_versioned_core_sdk(self):
		import hashlib
		from veroscript_release import source_native_version
		stage = self.root / 'sdk'
		lib = stage / 'lib'
		lib.mkdir(parents=True)
		(lib / 'VeroScript.lib').write_bytes(b'published core')
		core = lib / 'cmake/VeroScript'
		core.mkdir(parents=True)
		(core / 'VeroScriptConfig.cmake').write_text('set(VeroScript_BUILD_ID "' + hashlib.sha256(b'published core').hexdigest() + '")\n')
		(core / 'VeroScriptConfigVersion.cmake').write_text('set(PACKAGE_VERSION "2.3.4")\nif(PACKAGE_FIND_VERSION VERSION_EQUAL PACKAGE_VERSION)\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\nset(PACKAGE_VERSION_EXACT TRUE)\nendif()\n')
		for name, owner in [('VeroScriptApplication', 'VeroScriptApplication'), ('VeroScriptPackageRuntime', 'VeroScriptPackageManager')]:
			folder = lib / 'cmake' / name
			folder.mkdir()
			source = REPO / owner / 'Resources/Tools/CMake' / (name + 'Config.cmake.in')
			configured = source.read_text().replace('@PACKAGE_INIT@', '').replace(
				'@VS_VEROSCRIPT_NATIVE_VERSION@', source_native_version(REPO))
			(folder / (name + 'Config.cmake')).write_text(configured)
			(folder / (name + 'Targets.cmake')).write_text('# fixture targets')
		finalize_application_sdk(stage, '2.3.4')
		version_config = (core / 'VeroScriptConfigVersion.cmake').read_text()
		application = lib / 'cmake/VeroScriptApplication'
		(application / 'VeroScriptApplicationConfigVersion.cmake').write_text(version_config.replace('2.3.4', '0.1.1'))
		(application / 'VeroScriptApplicationTargets.cmake').write_text(
			'add_library(VeroScript::VeroScriptApplication INTERFACE IMPORTED)\n')

		cpp_runtime = self.root / 'Cpp/Runtime'
		cpp = cpp_runtime / 'lib/cmake/VeroScriptCpp'
		cpp.mkdir(parents=True)
		cpp_headers = cpp_runtime / 'include/Cpp'
		cpp_headers.mkdir(parents=True)
		(cpp_headers / 'VeroScriptCpp.h').touch()
		(cpp_runtime / 'lib/VeroScriptCpp.lib').touch()
		template = REPO / 'Extensions/Language/Cpp/VeroScriptCpp/Resources/Tools/CMake/VeroScriptCppConfig.cmake.in'
		config = template.read_text(encoding='utf-8-sig')
		values = {'VERSION': '3.4.5', 'CORE_VERSION': '2.3.4', 'BUILD_ID': hashlib.sha256(b'published core').hexdigest(),
			'APPLICATION_ENABLED': '1', 'STATIC_PREFIX': '', 'STATIC_SUFFIX': '.lib', 'EXE_SUFFIX': '.exe'}
		for name, value in values.items():
			config = config.replace(f'@{name}@', value)
		(cpp / 'VeroScriptCppConfig.cmake').write_text(config)
		(cpp / 'VeroScriptCppConfigVersion.cmake').write_text(version_config.replace('2.3.4', '3.4.5'))

		consumer = self.root / 'consumer'
		consumer.mkdir()
		(consumer / 'CMakeLists.txt').write_text(
			'cmake_minimum_required(VERSION 3.25)\n'
			'project(ExportConsumer NONE)\n'
			'macro(check_required_components name)\nendmacro()\n'
			'find_package(VeroScriptCpp 3.4.5 EXACT CONFIG REQUIRED COMPONENTS Runtime)\n'
			'find_package(VeroScriptPackageRuntime CONFIG REQUIRED)\n'
			'if(NOT TARGET VeroScript::VeroScriptApplication OR NOT TARGET VeroScript::VeroScriptCpp)\n'
			'\tmessage(FATAL_ERROR "C++ Runtime must import its Application dependency")\n'
			'endif()\n')

		def configure(name):
			return subprocess.run(['cmake', '-S', str(consumer), '-B', str(self.root / name),
				'-DCMAKE_PREFIX_PATH=' + str(cpp_runtime) + ';' + str(stage),
				'-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF', '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF'],
				capture_output=True, text=True, timeout=60)

		result = configure('matching')
		self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
		(application / 'VeroScriptApplicationCoreBuild.cmake').write_text(
			f'set(VeroScriptApplication_CORE_BUILD_ID "{"0" * 64}")\n')
		result = configure('wrong-build')
		self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
		self.assertIn('Application requires the matching Core SDK library build', result.stderr)
		finalize_application_sdk(stage, '2.3.5')
		result = configure('wrong-version')
		self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
		self.assertIn('2.3.5', result.stderr)
		self.assertRegex(result.stderr, r'exactly\s+matches requested version\s+"2\.3\.5"')


if __name__ == '__main__':
	unittest.main()
