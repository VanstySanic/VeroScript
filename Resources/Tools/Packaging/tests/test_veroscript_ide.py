# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import stat
import tempfile
import unittest
import zipfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from veroscript_ide import check_ide_prerequisites, check_ide_sources, verify_ide_artifact, verify_jetbrains_pair
from veroscript_products import IDE_PRODUCTS
from veroscript_locale_registry import REGISTRY, load_locale_registry
from veroscript_release import digest, verify_release, write_manifest
from veroscript_business_release import ALL_BUSINESSES, publish_businesses, publish_component, verify_collection
from veroscript_vscode_locales import DISPLAY_LOCALES, vscode_locales


def vsix(path, version='0.1.1', extra=None):
	path.parent.mkdir(parents=True, exist_ok=True)
	files = {'extension/package.json': json.dumps({'name': 'veroscript', 'publisher': 'VanstySanic',
			  'version': version, 'main': './dist/extension.cjs'}),
			 'extension.vsixmanifest': f'<PackageManifest><Metadata><Identity Id="veroscript" Publisher="VanstySanic" Version="{version}"/></Metadata></PackageManifest>',
			 '[Content_Types].xml': '<Types/>', 'extension/dist/extension.cjs': 'exports.activate = () => {};',
			 'extension/readme.md': '# VeroScript\n\nInstall a matching Runtime to run and debug scripts.',
			 'extension/LICENSE.txt': 'MIT', 'extension/THIRD-PARTY-NOTICES.txt': 'Dependency notices'}
	files.update(extra or {})
	with zipfile.ZipFile(path, 'w') as archive:
		for name, value in files.items():
			archive.writestr(name, value)


class IdeReleaseTests(unittest.TestCase):
	def setUp(self):
		temporary = tempfile.TemporaryDirectory()
		self.addCleanup(temporary.cleanup)
		self.repo = Path(temporary.name).resolve()
		(self.repo / '.tmp').mkdir()
		self.candidate = self.repo / '.tmp/candidate'
		self.artifact = self.candidate / 'ide/VeroScriptVSCode-0.1.1.vsix'
		vsix(self.artifact)
		self.versions = {business: '0.1.1' for business in ALL_BUSINESSES}

	def manifest(self, target='win-x64'):
		write_manifest(self.candidate, '0.1.1', target, digest(self.artifact), business_versions=self.versions)
		path = self.candidate / 'release-manifest.json'
		manifest = json.loads(path.read_text())
		manifest.update(selectedBusinesses=['VSCode'], businessBuildIds={'VSCode': digest(self.artifact)})
		path.write_text(json.dumps(manifest))

	def test_portable_plugin_publication_keeps_independent_identity_on_both_targets(self):
		root = self.repo / '.tmp/collection'
		original = verify_release
		with patch('veroscript_release.verify_release', side_effect=lambda path, repo=None, **kw: original(path, **kw)):
			for target in ('win-x64', 'linux-x64'):
				self.manifest(target)
				publish_businesses(self.repo, self.candidate, root)
		self.assertEqual({file.stem for file in (root / 'indexes').glob('*.json')}, {'any', 'win-x64', 'linux-x64'})
		for target in ('win-x64', 'linux-x64'):
			index = verify_collection(root, target)
			self.assertEqual(set(index['businesses']), {'VSCode'})
			leaf = root / 'Extensions/Editor/VSCode/VSCode' / 'any' / '0.1.1'
			self.assertEqual(digest(leaf / 'packages' / self.artifact.name), digest(self.artifact))
			manifest = json.loads((leaf / 'release-manifest.json').read_text())
			self.assertEqual(manifest['buildId'], digest(self.artifact))
			self.assertNotIn('partial', manifest)

	def test_rehashed_vsix_with_mismatched_metadata_is_rejected(self):
		vsix(self.artifact, version='9.9.9')
		self.manifest()
		with self.assertRaisesRegex(ValueError, 'identity mismatch'):
			verify_release(self.candidate, businesses={'VSCode'})

	def test_default_audit_honors_declared_plugin_selection(self):
		self.manifest()
		verify_release(self.candidate)
		path = self.candidate / 'release-manifest.json'
		manifest = json.loads(path.read_text())
		manifest['selectedBusinesses'] = ['VSCode', 'VSCode']
		path.write_text(json.dumps(manifest))
		with self.assertRaisesRegex(ValueError, 'Invalid release business selection'):
			verify_release(self.candidate)

	def test_full_publication_audit_rejects_a_valid_plugin_only_collection(self):
		self.manifest()
		root = self.repo / '.tmp/collection'
		original = verify_release
		with patch('veroscript_release.verify_release', side_effect=lambda path, repo=None, **kw: original(path, **kw)):
			publish_businesses(self.repo, self.candidate, root)
		verify_collection(root, 'win-x64')
		with self.assertRaisesRegex(ValueError, 'Incomplete publication: missing businesses'):
			verify_collection(root, 'win-x64', require_complete=True)

	def test_full_publication_audit_rejects_partial_even_with_complete_coverage(self):
		self.manifest()
		root = self.repo / '.tmp/collection'
		original = verify_release
		with patch('veroscript_release.verify_release', side_effect=lambda path, repo=None, **kw: original(path, **kw)):
			publish_businesses(self.repo, self.candidate, root)
		leaf = root / 'Extensions/Editor/VSCode/VSCode/any/0.1.1'
		manifest_path = leaf / 'release-manifest.json'
		manifest = json.loads(manifest_path.read_text())
		manifest['partial'] = True
		manifest_path.write_text(json.dumps(manifest))
		root_entry = root / 'release-index.json'
		metadata = json.loads(root_entry.read_text())
		with patch('veroscript_business_release.target_businesses', return_value=('VSCode',)):
			from veroscript_business_release import _index_state
			for file in (root / 'indexes').glob('*.json'):
				value = json.loads(file.read_text())
				for ref in value['businesses']['VSCode']['manifests']:
					ref['sha256'] = digest(manifest_path)
				# Keep the fixture valid up to the explicit full-publication check.
				# Both inventory fields and hashes must reflect the modified manifest.
				value.update(_index_state(root, file.stem, value['businesses']))
				file.write_text(json.dumps(value))
				metadata['indexes'][file.stem]['sha256'] = digest(file)
			root_entry.write_text(json.dumps(metadata))
			with self.assertRaisesRegex(ValueError, 'Incomplete publication: partial businesses'):
				verify_collection(root, 'win-x64', require_complete=True)

	def test_native_or_private_payload_is_rejected(self):
		for entry in ('extension/Private/source.ts', 'extension/veroscript.exe', 'extension/dist/extension.cjs.map'):
			with self.subTest(entry=entry):
				vsix(self.artifact, extra={entry: 'unexpected'})
				with self.assertRaisesRegex(ValueError, 'build inputs'):
					verify_ide_artifact(self.artifact, 'VSCode', '0.1.1')

	def test_details_readme_is_functional_but_other_guides_are_rejected(self):
		verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', functional_only=True)
		for entry in ('extension/Resources/Docs/User/guide.md', 'extension/notes/README.md',
					  'extension/README.md', 'extension/CHANGELOG.md'):
			with self.subTest(entry=entry):
				vsix(self.artifact, extra={entry: 'Repository-only documentation'})
				message = 'Colliding archive paths' if entry == 'extension/README.md' else 'Non-functional'
				with self.assertRaisesRegex(ValueError, message):
					verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', functional_only=True)

	def test_vsix_manifest_cannot_install_under_a_different_extension_identity(self):
		for attribute, value in (('Id', 'other-extension'), ('Publisher', 'other-publisher')):
			with self.subTest(attribute=attribute):
				descriptor = '<PackageManifest><Metadata><Identity Id="veroscript" Publisher="VanstySanic" Version="0.1.1"/></Metadata></PackageManifest>'
				original = 'veroscript' if attribute == 'Id' else 'VanstySanic'
				descriptor = descriptor.replace(f'{attribute}="{original}"', f'{attribute}="{value}"')
				vsix(self.artifact, extra={'extension.vsixmanifest': descriptor})
				self.manifest()
				with self.assertRaisesRegex(ValueError, 'VSIX identity'):
					verify_release(self.candidate)

	def test_case_variant_and_versioned_native_leaks_are_rejected(self):
		for entry in ('extension/PRIVATE/secret.ts', 'extension/Native.DLL', 'extension/libnative.so.1'):
			with self.subTest(entry=entry):
				vsix(self.artifact, extra={entry: 'unexpected'})
				with self.assertRaisesRegex(ValueError, 'build inputs'):
					verify_ide_artifact(self.artifact, 'VSCode', '0.1.1')

	def jetbrains_archive(self, extra=None):
		path = self.candidate / 'ide/VeroScriptJetBrains-0.1.1.zip'
		path.parent.mkdir(parents=True, exist_ok=True)
		jar = io.BytesIO()
		with zipfile.ZipFile(jar, 'w') as archive:
			archive.writestr('META-INF/plugin.xml', '<idea-plugin><id>com.vanstysanic.veroscript</id><version>0.1.1</version><idea-version since-build="262.10315.191"/></idea-plugin>')
			archive.writestr('META-INF/LICENSE', 'MIT')
			archive.writestr('com/vanstysanic/veroscript/Plugin.class', 'compiled class')
			for name, data in extra or []:
				archive.writestr(name, data)
		with zipfile.ZipFile(path, 'w') as archive:
			archive.writestr('VeroScriptJetBrains/lib/VeroScriptJetBrains-0.1.1.jar', jar.getvalue())
		return path

	def test_nested_jar_rejects_native_payload_and_symbolic_links(self):
		linked = zipfile.ZipInfo('com/vanstysanic/veroscript/Linked.class')
		linked.create_system = 3
		linked.external_attr = (stat.S_IFLNK | 0o777) << 16
		for entry in ('native/backend.DLL', 'native/libbackend.so.2', linked):
			with self.subTest(entry=str(entry)):
				path = self.jetbrains_archive([(entry, 'unexpected')])
				with self.assertRaisesRegex(ValueError, 'build inputs|ZIP link'):
					verify_ide_artifact(path, 'JetBrains', '0.1.1')

	def test_compiled_nested_jar_is_accepted(self):
		verify_ide_artifact(self.jetbrains_archive(), 'JetBrains', '0.1.1')

	def test_empty_nested_jar_cannot_count_as_a_complete_plugin(self):
		path = self.jetbrains_archive()
		for files in ({}, {'META-INF/plugin.xml': '  '}):
			with self.subTest(files=files):
				jar = io.BytesIO()
				with zipfile.ZipFile(jar, 'w') as stream:
					for name, data in files.items():
						stream.writestr(name, data)
				with zipfile.ZipFile(path, 'w') as stream:
					stream.writestr('VeroScriptJetBrains/lib/VeroScriptJetBrains-0.1.1.jar', jar.getvalue())
				with self.assertRaisesRegex(ValueError, 'Missing/empty IDE payload'):
					verify_ide_artifact(path, 'JetBrains', '0.1.1')

	def test_missing_plugin_and_stale_build_identity_are_rejected(self):
		self.manifest()
		with self.assertRaisesRegex(ValueError, 'missing release products'):
			verify_release(self.candidate, businesses={'VSCode', 'JetBrains'})
		manifest_path = self.candidate / 'release-manifest.json'
		manifest = json.loads(manifest_path.read_text())
		manifest['businessBuildIds']['VSCode'] = '0' * 64
		manifest_path.write_text(json.dumps(manifest))
		with self.assertRaisesRegex(ValueError, 'build identity mismatch'):
			verify_release(self.candidate, businesses={'VSCode'})

	def test_nested_jetbrains_descriptor_version_is_checked(self):
		path = self.candidate / 'ide/VeroScriptJetBrains-0.1.1.zip'
		jar = io.BytesIO()
		with zipfile.ZipFile(jar, 'w') as archive:
			archive.writestr('META-INF/plugin.xml', '<idea-plugin><id>com.vanstysanic.veroscript</id><version>9.9.9</version></idea-plugin>')
		with zipfile.ZipFile(path, 'w') as archive:
			archive.writestr('VeroScriptJetBrains/lib/VeroScriptJetBrains-0.1.1.jar', jar.getvalue())
		with self.assertRaisesRegex(ValueError, 'identity/version mismatch'):
			verify_ide_artifact(path, 'JetBrains', '0.1.1')

	def test_portable_jetbrains_zip_checks_optional_descriptor_range_and_java(self):
		product = IDE_PRODUCTS['GuiJetBrains']
		path = self.candidate / 'ide/VeroScriptGuiJetBrains-0.1.1.zip'
		for mode, error in (
			('valid', None),
			('strict-only-262', None),
			('conflicting-limits', 'Conflicting portable JetBrains build limits'),
			('missing-optional', 'optional JetBrains Rider descriptor'),
			('required-rider', 'minimum Rider build mismatch'),
			('optional-base', 'required base plugin dependency'),
			('root-rider-extension', 'Rider extensions must live'),
			('strict-only-251', 'before 253 require until-build'),
			('java-25', 'does not target Java 21'),
		):
			base = '<depends>com.vanstysanic.veroscript</depends>'
			rider = '<depends optional="true" config-file="vero-rider.xml">com.intellij.modules.rider</depends>'
			range_xml = '<idea-version since-build="251.1234.5" until-build="251.*"/>'
			root_extension = ''
			if mode == 'optional-base':
				base = base.replace('<depends>', '<depends optional="true">')
			if mode == 'required-rider':
				rider = '<depends>com.intellij.modules.rider</depends>'
			if mode == 'strict-only-251':
				range_xml = '<idea-version since-build="251.1234.5" strict-until-build="251.*"/>'
			if mode == 'strict-only-262':
				range_xml = '<idea-version since-build="262.10315.191" strict-until-build="262.*"/>'
			if mode == 'conflicting-limits':
				range_xml = '<idea-version since-build="262.10315.191" until-build="262.*" strict-until-build="263.*"/>'
			if mode == 'root-rider-extension':
				root_extension = '<extensions defaultExtensionNs="com.intellij"><rider.completion.preselectionStrategy/></extensions>'
			xml = (f'<idea-plugin><id>{product["id"]}</id><version>0.1.1</version>'
				   f'{range_xml}{base}{rider}{root_extension}</idea-plugin>')
			jar = io.BytesIO()
			with zipfile.ZipFile(jar, 'w') as stream:
				stream.writestr('META-INF/plugin.xml', xml)
				stream.writestr('META-INF/LICENSE', 'MIT')
				if mode != 'missing-optional':
					stream.writestr('META-INF/vero-rider.xml', '<idea-plugin/>')
				stream.writestr(product['namespace'] + 'Plugin.class',
								b'\xca\xfe\xba\xbe\0\0\0' + bytes([69 if mode == 'java-25' else 65]))
			with zipfile.ZipFile(path, 'w') as stream:
				stream.writestr('VeroScriptGuiJetBrains/lib/VeroScriptGuiJetBrains-0.1.1.jar', jar.getvalue())
			with self.subTest(mode=mode):
				if error:
					with self.assertRaisesRegex(ValueError, error):
						verify_ide_artifact(path, 'GuiJetBrains', '0.1.1')
				else:
					window = verify_ide_artifact(path, 'GuiJetBrains', '0.1.1')
					expected = (262, 10315, 191) if mode == 'strict-only-262' else (251, 1234, 5)
					self.assertEqual(window, (expected, (expected[0], float('inf'))))

	def test_portable_jetbrains_matrix_binds_exact_ide_and_both_zip_bytes(self):
		builds = ('IU-261.24374.151', 'RD-261.24374.153', 'IU-262.10315.181', 'RD-262.10315.191')
		rows = []
		for identity in builds:
			code, build = identity.split('-', 1)
			ide = self.repo / identity
			ide.mkdir()
			(ide / 'product-info.json').write_text(json.dumps({'productCode': code, 'buildNumber': build}), encoding='utf-8')
			rows.append({'productCode': code, 'buildNumber': build, 'path': str(ide)})
		matrix = self.repo / 'matrix.json'
		verifier = self.repo / 'verifier.jar'
		verifier.touch()
		env = {'VEROSCRIPT_JETBRAINS_MATRIX': str(matrix), 'VEROSCRIPT_JETBRAINS_VERIFIER_JAR': str(verifier)}
		products = ('JetBrains', 'GuiJetBrains')
		artifacts = {name: self.candidate / 'ide' / (IDE_PRODUCTS[name]['artifact'] + '-0.1.1.zip') for name in products}
		for name, path in artifacts.items():
			path.write_bytes(name.encode())
		preflight_failures = ('build-mismatch', 'one-product', 'range-without-evidence', 'diagonal', 'missing-rider-low', 'missing-idea-high')
		for mode in ('valid', *preflight_failures, 'wrong-report-build', 'missing-gui', 'different-base'):
			entries = [dict(row) for row in rows]
			if mode == 'build-mismatch':
				entries[0]['buildNumber'] = '261.24374.159'
			if mode == 'one-product':
				entries = entries[::2]
			if mode == 'diagonal':
				entries = [entries[0], entries[-1]]
			if mode == 'missing-rider-low':
				del entries[1]
			if mode == 'missing-idea-high':
				del entries[2]
			matrix.write_text(json.dumps(entries), encoding='utf-8')
			def run(command, **kwargs):
				self.assertIn('-offline', command)
				identity = Path(command[command.index('-verification-reports-dir') - 1]).name
				roots = Path(command[command.index('-verification-reports-dir') + 1])
				if mode == 'wrong-report-build':
					identity += '0'
				for name in products:
					if mode == 'missing-gui' and name == 'GuiJetBrains':
						continue
					report = roots / identity / 'plugins' / IDE_PRODUCTS[name]['id'] / '0.1.1'
					report.mkdir(parents=True)
					(report / 'verification-verdict.txt').write_text('Compatible.', encoding='utf-8')
					base_id = 'other.com.vanstysanic.veroscript' if mode == 'different-base' else 'com.vanstysanic.veroscript'
					(report / 'dependencies.txt').write_text(base_id + ':0.1.1\n', encoding='utf-8')
				return subprocess.CompletedProcess(command, 0, '', '')
			earliest = (261, 24374, 150 if mode == 'range-without-evidence' else 151)
			window = (earliest, (262, float('inf')))
			with self.subTest(mode=mode), patch('veroscript_ide._java_executable', return_value='java'), \
					patch('veroscript_ide.verify_ide_artifact', return_value=window), \
					patch('veroscript_ide.subprocess.run', side_effect=run) as subprocess_run:
				if mode == 'valid':
					verify_jetbrains_pair(self.repo, artifacts, self.versions, env)
					self.assertEqual(subprocess_run.call_count, len(builds))
					receipt_path, = (self.repo / '.tmp').glob('veroscript-ide-verification-*/inputs.json')
					receipt = json.loads(receipt_path.read_text(encoding='utf-8'))
					self.assertEqual(receipt['ideBuilds'], list(builds))
					self.assertEqual(receipt['sha256'], {name: digest(path) for name, path in artifacts.items()})
				else:
					with self.assertRaises(ValueError):
						verify_jetbrains_pair(self.repo, artifacts, self.versions, env)
					if mode in preflight_failures:
						subprocess_run.assert_not_called()

	def test_portable_jetbrains_preflight_requires_the_pinned_rider_for_compilation(self):
		marker = self.repo / 'VeroScript/Public/VeroScriptVersion.h'
		marker.parent.mkdir(parents=True)
		marker.touch()
		source = self.repo / IDE_PRODUCTS['JetBrains']['source']
		source.mkdir(parents=True)
		(source / 'gradle.properties').write_text('platformVersion=2025.1.7\n', encoding='utf-8')
		matrix = self.repo / 'matrix.json'
		verifier = self.repo / 'verifier.jar'
		verifier.touch()
		rows = []
		for label, code, build, version in (
			('idea', 'IU', '251.1234.5', '2025.1.7'),
			('pinned-rider', 'RD', '251.4321.6', '2025.1.7'),
			('other-rider', 'RD', '262.10315.191', '2026.2.2'),
		):
			ide = self.repo / label
			ide.mkdir()
			(ide / 'product-info.json').write_text(json.dumps({'productCode': code, 'buildNumber': build, 'version': version}), encoding='utf-8')
			rows.append({'productCode': code, 'buildNumber': build, 'path': str(ide)})
		matrix.write_text(json.dumps(rows), encoding='utf-8')
		env = {'VEROSCRIPT_JETBRAINS_MATRIX': str(matrix), 'VEROSCRIPT_JETBRAINS_VERIFIER_JAR': str(verifier)}
		with patch('veroscript_ide._java_executable', return_value='java'), patch('veroscript_ide.subprocess.run') as run:
			for label, error in (('idea', 'Rider compilation SDK'), ('other-rider', 'platformVersion'), ('pinned-rider', None)):
				env['VEROSCRIPT_JETBRAINS_IDE_PATH'] = str(self.repo / label)
				with self.subTest(label=label):
					if error:
						with self.assertRaisesRegex(ValueError, error):
							check_ide_prerequisites(self.repo, ['GuiJetBrains'], env)
					else:
						check_ide_prerequisites(self.repo, ['GuiJetBrains'], env)
			run.assert_not_called()

	def test_source_preflight_rejects_a_stale_lockfile_version(self):
		source = self.repo / 'Extensions/Editor/VSCode/VeroScriptVSCode'
		source.mkdir(parents=True)
		(source / 'package.json').write_text(json.dumps({'version': '0.1.1'}))
		lock = source / 'package-lock.json'
		lock.write_text(json.dumps({'version': '0.1.1', 'packages': {'': {'version': '0.1.0'}}}))
		with patch('veroscript_ide.module_root', return_value=self.repo):
			with self.assertRaisesRegex(ValueError, 'package-lock'):
				check_ide_sources(self.repo, self.versions, ['VSCode'])
			lock.write_text(json.dumps({'version': '0.1.1', 'packages': {'': {'version': '0.1.1'}}}))
			check_ide_sources(self.repo, self.versions, ['VSCode'])

	def test_vscode_projects_host_locales_and_rejects_conflicts(self):
		registry = load_locale_registry()
		settings = self.repo / REGISTRY
		settings.parent.mkdir(parents=True, exist_ok=True)
		display = self.repo / DISPLAY_LOCALES
		display.parent.mkdir(parents=True)
		display.write_bytes((Path(__file__).resolve().parents[4] / DISPLAY_LOCALES).read_bytes())
		helper = Path(__file__).resolve().parents[1] / 'veroscript_vscode_locales.mjs'

		def write_tags(*tags):
			records = [{**registry['en-US'], 'tag': tag} for tag in ('en-US', *tags)]
			settings.write_text(json.dumps({'schemaVersion': 1, 'locales': records}), encoding='utf-8')

		def node_projection():
			return subprocess.run(['node', '--input-type=module', '-e',
				f'import {{ readVscodeLocales }} from {json.dumps(helper.as_uri())}; '
				'try { console.log(JSON.stringify(Object.fromEntries(await readVscodeLocales(process.argv[1])))); } '
				'catch (error) { console.error(error.message); process.exitCode = 1; }', str(self.repo)],
				capture_output=True, text=True, timeout=20)

		write_tags('fr-FR', 'de-DE', 'pt-BR', 'zh-CN', 'zh-TW')
		expected = {'en-US': '', 'fr-FR': 'fr', 'de-DE': 'de', 'pt-BR': 'pt-br', 'zh-CN': 'zh-cn', 'zh-TW': 'zh-tw'}
		self.assertEqual(expected, vscode_locales(self.repo))
		if shutil.which('node'):
			result = node_projection()
			self.assertEqual(0, result.returncode, result.stderr)
			self.assertEqual(expected, json.loads(result.stdout))
		for tags, error in [
			(('fr-FR', 'fr-CA'), 'VS Code locale conflict for fr'),
			(('en-GB',), 'VS Code locale conflict for en'),
			(('qaa-QM',), 'No VS Code display locale for qaa-QM'),
		]:
			with self.subTest(tags=tags):
				write_tags(*tags)
				with self.assertRaisesRegex(ValueError, error):
					vscode_locales(self.repo)
				if shutil.which('node'):
					result = node_projection()
					self.assertNotEqual(0, result.returncode)
					self.assertIn(error, result.stderr)

	def vscode_translations(self, source):
		registry = load_locale_registry()
		locales = [registry['en-US'], registry['zh-CN']]
		settings = self.repo / REGISTRY
		settings.parent.mkdir(parents=True, exist_ok=True)
		settings.write_text(json.dumps({'schemaVersion': 1, 'locales': locales}), encoding='utf-8')
		display = self.repo / DISPLAY_LOCALES
		display.parent.mkdir(parents=True)
		display.write_text(json.dumps(['en', 'zh-cn']), encoding='utf-8')
		translations = {}
		for tag, suffix in [('en-US', ''), ('zh-CN', '.zh-cn')]:
			folder = source / 'Resources/Localization' / tag
			folder.mkdir(parents=True)
			for source_file, output, key in [
				('manifest.json', f'package.nls{suffix}.json', 'setting'),
				('messages.json', f'dist/l10n/bundle.l10n{suffix}.json', 'message'),
			]:
				data = json.dumps({key: tag}).encode('utf-8')
				(folder / source_file).write_bytes(data)
				translations[f'extension/{output}'] = data
		return translations

	def test_detached_release_checks_vscode_localization(self):
		source = self.repo / 'extension-source'
		translations = self.vscode_translations(source)
		package = {'name': 'veroscript', 'publisher': 'VanstySanic', 'version': '0.1.1',
				   'main': './dist/extension.cjs', 'l10n': './dist/l10n'}
		extension = {**translations, 'extension/package.json': json.dumps(package)}
		vsix(self.artifact, extra=extension)
		self.manifest()
		verify_release(self.candidate)

		for entry, content, error in (
			('extension/dist/l10n/bundle.l10n.json', None, 'Missing default VS Code localization'),
			('extension/dist/l10n/bundle.l10n.zh-cn.json', None, 'manifest language inventory'),
			('extension/package.nls.zh-cn.json', b'{"setting":"bad \xff"}', 'Invalid VS Code translation catalog'),
			('extension/package.nls.zh-cn.json', b'{"other":"setting"}', 'keys or placeholders differ'),
			('extension/dist/l10n/bundle.l10n.zh-cn.json', b'{"message":"message {0}"}', 'keys or placeholders differ'),
			('extension/Resources/Localization/en-US/messages.json', b'{"message":"message"}', 'authored localization'),
		):
			with self.subTest(entry=entry, error=error):
				corrupted = extension.copy()
				if content is None:
					del corrupted[entry]
				else:
					corrupted[entry] = content
				vsix(self.artifact, extra=corrupted)
				self.manifest()
				with self.assertRaisesRegex(ValueError, error):
					verify_release(self.candidate)

	@unittest.skipUnless(shutil.which('node'), 'requires Node.js')
	def test_vscode_generation_replaces_outputs_and_preserves_existing_files_on_invalid_input(self):
		source = self.repo / 'extension-source'
		translations = self.vscode_translations(source)
		(source / 'package.json').write_text('{"l10n":"./dist/l10n"}', encoding='utf-8')
		helper = Path(__file__).resolve().parents[1] / 'veroscript_vscode_locales.mjs'
		output = self.repo / 'generated'
		bundles = output / 'dist/l10n'
		bundles.mkdir(parents=True)
		original = self.repo / 'source-sentinel'
		original.write_bytes(b'keep original bytes')
		try:
			(output / 'package.nls.json').hardlink_to(original)
		except OSError as error:
			self.skipTest(f'Test filesystem does not support hard links: {error}')
		(output / 'PACKAGE.NLS.ZH-CN.JSON').write_text('old name', encoding='utf-8')
		(bundles / 'bundle.l10n.fr.json').write_text('stale', encoding='utf-8')

		def generate():
			return subprocess.run(['node', '--input-type=module', '-e',
				f'import {{ writeVscodeLocalization }} from {json.dumps(helper.as_uri())}; '
				'await writeVscodeLocalization(...process.argv.slice(1));', str(self.repo), str(source), str(output)],
				capture_output=True, text=True, timeout=20)

		def generated():
			return {'extension/' + path.relative_to(output).as_posix(): path.read_bytes()
					for path in output.rglob('*') if path.is_file()}

		result = generate()
		self.assertEqual(0, result.returncode, result.stderr)
		self.assertEqual(b'keep original bytes', original.read_bytes())
		self.assertEqual(translations, generated())
		self.assertFalse(list(output.rglob('.l10n-*')))

		(source / 'Resources/Localization/zh-CN/messages.json').write_bytes(b'{"message":"bad \xff"}')
		result = generate()
		self.assertNotEqual(0, result.returncode)
		self.assertIn('Invalid VS Code translation catalog', result.stderr)
		self.assertEqual(translations, generated())
		self.assertFalse(list(output.rglob('.l10n-*')))

	def test_source_audit_accepts_functional_vsix_and_checks_retained_resources(self):
		source = self.repo / 'Extensions/Editor/VSCode/VeroScriptVSCode'
		source.mkdir(parents=True)
		(self.repo / 'LICENSE').write_text('MIT')
		package = {'name': 'veroscript', 'publisher': 'VanstySanic',
				   'version': '0.1.1', 'main': './dist/extension.cjs', 'l10n': './dist/l10n'}
		(source / 'package.json').write_text(json.dumps(package))
		readme = source / 'README.md'
		readme.write_text('# VeroScript\n\nUse Select Runtime before running a script.')
		asset = source / 'Resources/Assets/icon.svg'
		asset.parent.mkdir(parents=True)
		asset.write_text('<svg/>')
		(asset.parent / 'CHANGELOG.zh-CN.md').write_text('Source asset history.')
		translations = self.vscode_translations(source)
		bundle = source / 'Resources/Localization/zh-CN/messages.json'
		with zipfile.ZipFile(self.artifact) as archive:
			files = {item.filename: archive.read(item) for item in archive.infolist()}
		files.update({**translations, 'extension/Resources/Assets/icon.svg': asset.read_bytes(),
					  'extension/package.json': json.dumps(package), 'extension/readme.md': readme.read_bytes()})

		def save():
			with zipfile.ZipFile(self.artifact, 'w') as archive:
				for name, data in files.items():
					archive.writestr(name, data)

		save()
		with patch('veroscript_ide.module_root', return_value=self.repo):
			verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			readme.write_text('# Changed instructions')
			with self.assertRaisesRegex(ValueError, 'Stale VS Code resource'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			readme.write_bytes(files['extension/readme.md'])
			original_readme = files.pop('extension/readme.md')
			save()
			with self.assertRaisesRegex(ValueError, 'Missing/empty IDE payload'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			files['extension/readme.md'] = original_readme
			save()
			bundle.write_text('{"message": "changed"}')
			with self.assertRaisesRegex(ValueError, 'Stale VS Code resource'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			bundle.write_bytes(translations['extension/dist/l10n/bundle.l10n.zh-cn.json'])
			authored = 'extension/Resources/Localization/zh-CN/messages.json'
			files[authored] = bundle.read_bytes()
			save()
			with self.assertRaisesRegex(ValueError, 'includes authored localization catalogs'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			del files[authored]
			files['extension/package.nls.de.json'] = b'{}'
			save()
			with self.assertRaisesRegex(ValueError, 'manifest language inventory'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			del files['extension/package.nls.de.json']
			del files['extension/Resources/Assets/icon.svg']
			save()
			with self.assertRaisesRegex(ValueError, 'Missing/empty IDE payload'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)

	def test_component_publication_accepts_vsix_as_a_complete_independent_business(self):
		tools = self.repo / 'Resources/Tools/Packaging'
		tools.mkdir(parents=True)
		(tools / 'ReleaseVersions.json').write_text(json.dumps({
			'schemaVersion': 1, 'nativeVersion': '0.1.1', 'businesses': self.versions}))
		root = self.repo / '.tmp/collection'
		original = verify_release
		with patch('veroscript_business_release.module_root', return_value=self.repo), \
			 patch('veroscript_release.verify_release', side_effect=lambda path, repo=None, **kw: original(path, **kw)):
			publish_component(self.repo, self.artifact.parent, root, 'VSCode', '0.1.1', 'win-x64')
		manifest = json.loads((root / 'Extensions/Editor/VSCode/VSCode/any/0.1.1/release-manifest.json').read_text())
		self.assertEqual(manifest['buildId'], digest(self.artifact))
		self.assertNotIn('partial', manifest)
		verify_collection(root, 'win-x64')

	def test_source_audit_checks_generated_product_png_against_the_official_resource(self):
		source = self.repo / 'Extensions/Editor/VSCode/VeroScriptVSCode'
		source.mkdir(parents=True)
		(self.repo / 'LICENSE').write_text('MIT')
		official = self.repo / 'Resources/Assets/icons/veroscript-icon-256.png'
		official.parent.mkdir(parents=True)
		png = (Path(__file__).resolve().parents[4] / 'Resources/Assets/icons/veroscript-icon-256.png').read_bytes()
		official.write_bytes(png)
		from veroscript_products import IDE_PRODUCTS
		publisher = IDE_PRODUCTS['VSCode']['id'].rsplit('.', 1)[0]
		package = {'name': 'veroscript', 'publisher': publisher, 'version': '0.1.1',
			'main': './dist/extension.cjs', 'icon': './Resources/Assets/Icons/product.png', 'l10n': './dist/l10n'}
		(source / 'package.json').write_text(json.dumps(package))
		base = {**self.vscode_translations(source), 'extension/package.json': json.dumps(package)}
		name = 'extension/Resources/Assets/Icons/product.png'
		# A clean checkout has no build-generated product.png to compare against.
		self.assertFalse((source / 'Resources/Assets/Icons/product.png').exists())
		with patch('veroscript_ide.module_root', return_value=self.repo), patch('veroscript_icons.module_root', return_value=self.repo):
			vsix(self.artifact, extra={**base, name: png})
			verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			vsix(self.artifact, extra={**base, name: png.replace(b'\r\n', b'\n')})
			with self.assertRaisesRegex(ValueError, 'Stale VS Code product icon'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1', self.repo)
			vsix(self.artifact, extra=base)
			with self.assertRaisesRegex(ValueError, 'Missing/empty IDE payload'):
				verify_ide_artifact(self.artifact, 'VSCode', '0.1.1')


if __name__ == '__main__':
	unittest.main()
