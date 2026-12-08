# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import io
import json
from pathlib import Path
import shutil
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from test_veroscript_release import CORE_BUILD_ID, elf
from veroscript_business_release import artifact_business, artifact_scope, destination_name, publish_businesses, verify_collection
from veroscript_language_distributions import host_artifacts, language_source, language_support, verify_language_artifact, verify_language_inventory
from veroscript_qualification import record_qualifications
from veroscript_release import digest, write_manifest


class LanguageDistributionTests(unittest.TestCase):
	def test_language_formats_are_classified_separately_from_python(self):
		for name, business, role in (
			('veroscript-0.3.1-win-x64.tgz', 'JavaScript', 'packages'),
			('veroscript-typescript-0.3.1.tgz', 'TypeScript', 'packages'),
			('VeroScriptTypeScriptTools-0.3.1-linux-x64.tar.gz', 'TypeScript', 'sdks'),
			('VeroScriptLuaSDK-0.3.1-macos-x64.tar.gz', 'Lua', 'sdks'),
			('veroscript-0.3.1.crate', 'Rust', 'packages'),
			('VeroScript.VisualBasic.0.3.1.snupkg', 'VisualBasic', 'symbols'),
		):
			with self.subTest(name=name):
				self.assertEqual(artifact_business(name), business)
				self.assertEqual(artifact_scope(name, business, 'win-x64'), 'any')
				self.assertEqual(destination_name(name, business), f'{role}/{name}')
		self.assertEqual(artifact_business('veroscript-0.3.1.tar.gz'), 'Python')
		self.assertEqual(language_support('veroscript-0.3.1-linux-x64.tgz', 'JavaScript', '0.3.1'), ('linux-x64',))
		with self.assertRaisesRegex(ValueError, 'filename/version'):
			language_support('veroscript-0.3.1-macos-x86.tgz', 'JavaScript', '0.3.1')

	def test_typescript_requires_the_portable_package_and_aot_tool(self):
		portable = 'veroscript-typescript-0.3.1.tgz'
		tool = 'VeroScriptTypeScriptTools-0.3.1-win-x64.zip'
		verify_language_inventory('TypeScript', '0.3.1', [portable, tool])
		with self.assertRaisesRegex(ValueError, 'native host download'):
			verify_language_inventory('TypeScript', '0.3.1', [portable])
		with self.assertRaisesRegex(ValueError, 'ecosystem downloads'):
			verify_language_inventory('TypeScript', '0.3.1', [tool])

	def test_type_script_tarball_reads_metadata_from_the_payload(self):
		with tempfile.TemporaryDirectory() as temporary:
			package = Path(temporary) / 'veroscript-typescript-0.3.1.tgz'
			meta = {'name': 'veroscript-typescript', 'version': '0.3.1', 'license': 'MIT',
				'main': 'index.cjs', 'types': 'index.d.cts', 'dependencies': {'typescript': '5.9.3'},
				'peerDependencies': {'veroscript': '0.3.1'}}

			def write():
				files = {'LICENSE': b'mit', 'package.json': json.dumps(meta).encode(),
					'index.cjs': b'exports.runtime = {}', 'index.d.cts': b'declare const runtime: object'}
				with tarfile.open(package, 'w:gz') as archive:
					for name, data in files.items():
						item = tarfile.TarInfo('package/' + name)
						item.size = len(data)
						archive.addfile(item, io.BytesIO(data))

			write()
			self.assertIn('linux-x64', verify_language_artifact(package, 'TypeScript', '0.3.1'))
			meta['version'] = '0.3.2'
			write()
			with self.assertRaisesRegex(ValueError, 'metadata'):
				verify_language_artifact(package, 'TypeScript', '0.3.1')


class LanguagePublicationTests(unittest.TestCase):
	version = '0.3.1'
	x64 = 'linux-x64'
	arm64 = 'linux-arm64'

	def setUp(self):
		temporary = tempfile.TemporaryDirectory()
		self.addCleanup(temporary.cleanup)
		self.repo = Path(temporary.name).resolve()
		self.root = self.repo / 'Release'
		self.license = (Path(__file__).resolve().parents[4] / 'LICENSE').read_bytes()
		(self.repo / 'LICENSE').write_bytes(self.license)
		header = self.repo / 'VeroScript/Public/VeroScriptVersion.h'
		header.parent.mkdir(parents=True)
		header.write_text('// packaging fixture\n', encoding='utf-8')
		interop = self.repo / 'VeroScriptInterop/Public/VeroScriptInterop.h'
		interop.parent.mkdir(parents=True)
		interop.write_bytes(b'fixture')

	def archive(self, path, prefix, files):
		path.parent.mkdir(parents=True, exist_ok=True)
		with tarfile.open(path, 'w:gz') as archive:
			for member, data in {'LICENSE': self.license, **files}.items():
				item = tarfile.TarInfo(prefix + '/' + member)
				item.size, item.mode = len(data), 0o755
				archive.addfile(item, io.BytesIO(data))
		return path

	def language_downloads(self, business, release_version, targets):
		directory = self.repo / '.tmp/downloads'
		typescript = business == 'TypeScript'
		files = {'index.cjs': b'exports.runtime = {}', 'index.d.cts': b'declare const runtime: object'}
		metadata = {'name': 'veroscript-typescript' if typescript else 'veroscript', 'version': release_version,
			'license': 'MIT', 'main': 'index.cjs', 'types': 'index.d.cts'}
		if typescript:
			metadata.update(peerDependencies={'veroscript': release_version}, dependencies={'typescript': '5.9.3'})
			yield self.archive(directory / f'veroscript-typescript-{release_version}.tgz', 'package',
				{**files, 'package.json': json.dumps(metadata).encode()})
		for target in targets:
			name, = host_artifacts(business, release_version, target)
			native = elf(target.split('-')[1])
			if typescript:
				yield self.archive(directory / name, name.removesuffix('.tar.gz'), {'bin/VeroScriptTypeScriptAot': native})
			else:
				metadata.update(os=['linux'], cpu=[target.split('-')[1]])
				yield self.archive(directory / name, 'package', {**files, 'package.json': json.dumps(metadata).encode(),
					'veroscript.node': native, 'libVeroScriptInterop.so': native, 'veroscript-js-aot': native,
					'stdlib/concurrent.vs': b'fixture', 'localization/en-US/runtime.json': b'{}'})

	def publish_interop(self, release_version, target):
		candidate = self.repo / '.tmp' / f'interop-{target}-{release_version}'
		prefix = f'VeroScriptInteropSDK-{release_version}-{target}'
		config_dir = 'lib/cmake/VeroScriptInterop'
		self.archive(candidate / 'interop' / (prefix + '.tar.gz'), prefix, {
			'lib/libVeroScriptInterop.so': elf(target.split('-')[1]),
			'include/VeroScript/VeroScriptInterop.h': b'fixture',
			f'{config_dir}/VeroScriptInteropConfig.cmake': f'set(VeroScriptInterop_VERSION "{release_version}")'.encode(),
			f'{config_dir}/VeroScriptInteropConfigVersion.cmake': f'set(PACKAGE_VERSION "{release_version}")'.encode(),
		})
		self.seal(candidate, target, {'Interop': release_version}, partialBusinesses=['Interop'])
		publish_businesses(self.repo, candidate, self.root)

	def seal(self, candidate, target, versions, **metadata):
		write_manifest(candidate, self.version, target, CORE_BUILD_ID, business_versions=versions)
		file = candidate / 'release-manifest.json'
		manifest = json.loads(file.read_bytes())
		manifest.update(selectedBusinesses=list(versions), **metadata)
		file.write_text(json.dumps(manifest), encoding='utf-8')

	@staticmethod
	def checks(status, reason):
		return {'checks': {'build': {'status': 'passed', 'reason': 'Fixture build'},
			'target-runtime': {'status': status, 'reason': reason},
			'consumer-smoke': {'status': status, 'reason': reason}}}

	def stage(self, name, target, versions, downloads, **reports):
		candidate = self.repo / '.tmp' / name
		for business, files in downloads.items():
			for artifact in files:
				destination = candidate / language_source(business, artifact.name)
				destination.parent.mkdir(parents=True, exist_ok=True)
				shutil.copyfile(artifact, destination)
		self.seal(candidate, target, versions, businessQualifications=reports)
		return candidate

	def entry(self, target, business='TypeScript'):
		return verify_collection(self.root, target)['businesses'][business]

	def replace_index_qualification(self, target, report):
		index = self.root / 'indexes' / (target + '.json')
		value = json.loads(index.read_bytes())
		value['businesses']['TypeScript']['qualification'] = report
		index.write_text(json.dumps(value), encoding='utf-8')
		root = self.root / 'release-index.json'
		metadata = json.loads(root.read_bytes())
		metadata['indexes'][target]['sha256'] = digest(index)
		root.write_text(json.dumps(metadata), encoding='utf-8')

	def test_republishing_keeps_other_target_failures_and_uses_only_shared_build_checks(self):
		versions = dict.fromkeys(('JavaScript', 'TypeScript'), self.version)
		self.publish_interop(self.version, self.x64)
		downloads = {'JavaScript': list(self.language_downloads('JavaScript', self.version, [self.x64])),
			'TypeScript': list(self.language_downloads('TypeScript', self.version, [self.x64, self.arm64]))}
		initial = self.stage('initial', self.x64, versions, downloads)
		publish_businesses(self.repo, initial, self.root, shared_consumers=(self.arm64,))
		record_qualifications(self.repo, self.root, self.arm64,
			{'TypeScript': self.checks('failed', 'ARM64 fixture failed')})
		prior = self.entry(self.arm64)['qualification']
		report = self.checks('passed', 'x64 fixture passed')
		update = self.stage('x64-pass', self.x64, versions, downloads, TypeScript=report)
		publish_businesses(self.repo, update, self.root, shared_consumers=(self.arm64,))
		current = self.entry(self.x64)['qualification']
		self.assertEqual(current['target'], self.x64)
		self.assertEqual(current['checks']['target-runtime']['status'], 'passed')
		self.assertEqual(current['runtimeDependencies'][0]['sha256'], self.entry(self.x64, 'JavaScript')['manifests'][0]['sha256'])
		self.assertEqual(self.entry(self.arm64)['qualification'], prior)
		shared = self.entry('any')['qualification']
		self.assertEqual(shared['target'], 'any')
		self.assertEqual(shared['checks']['target-runtime']['status'], 'not-applicable')
		self.assertNotIn('consumer-smoke', shared['checks'])
		self.assertNotIn('runtimeDependencies', shared)

		index = self.root / 'release-index.json'
		prior_root = index.read_bytes()
		with self.assertRaisesRegex(ValueError, 'same-version JavaScript package'):
			record_qualifications(self.repo, self.root, self.arm64, {'TypeScript': report})
		with self.assertRaisesRegex(ValueError, 'Shared language downloads'):
			record_qualifications(self.repo, self.root, 'any', {'TypeScript': report})
		self.assertEqual(index.read_bytes(), prior_root)
		stale = {**current, 'runtimeDependencies': [
			{**current['runtimeDependencies'][0], 'sha256': '0' * 64}]}
		self.replace_index_qualification(self.x64, stale)
		with self.assertRaisesRegex(ValueError, 'different JavaScript dependency'):
			verify_collection(self.root, self.x64)
		self.replace_index_qualification(self.x64, current)
		self.replace_index_qualification(self.arm64, current)
		with self.assertRaisesRegex(ValueError, 'different target'):
			verify_collection(self.root, self.arm64)

	def test_typescript_requires_aot_and_same_version_javascript_on_the_target(self):
		versions = dict.fromkeys(('JavaScript', 'TypeScript'), self.version)
		for target in (self.x64, self.arm64):
			self.publish_interop(self.version, target)
		downloads = {'JavaScript': list(self.language_downloads('JavaScript', self.version, [self.x64, self.arm64])),
			'TypeScript': list(self.language_downloads('TypeScript', self.version, [self.x64]))}
		report = self.checks('passed', 'x64 installed package and tool')
		candidate = self.stage('x64-only-tool', self.x64, versions, downloads, TypeScript=report)
		publish_businesses(self.repo, candidate, self.root, shared_consumers=(self.arm64,))
		arm64 = self.entry(self.arm64)['qualification']
		self.assertEqual(arm64['checks']['target-runtime']['status'], 'not-run')
		self.assertNotIn('consumer-smoke', arm64['checks'])
		with self.assertRaisesRegex(ValueError, 'target AOT tool'):
			record_qualifications(self.repo, self.root, self.arm64, {'TypeScript': report})
		prior = (self.root / 'release-index.json').read_bytes()
		invalid = self.stage('arm64-claim-without-tool', self.arm64, versions, downloads, TypeScript=report)
		with self.assertRaisesRegex(ValueError, 'target AOT tool'):
			publish_businesses(self.repo, invalid, self.root, shared_consumers=(self.x64,))
		self.assertEqual((self.root / 'release-index.json').read_bytes(), prior)

		next_version = '0.3.2'
		self.publish_interop(next_version, self.x64)
		self.assertTrue((self.root / 'Interop' / self.x64 / self.version / 'release-manifest.json').is_file())
		javascript = list(self.language_downloads('JavaScript', next_version, [self.x64]))
		update = self.stage('javascript-update', self.x64, {'JavaScript': next_version}, {'JavaScript': javascript})
		publish_businesses(self.repo, update, self.root, shared_consumers=(self.arm64,))
		stale = self.entry(self.x64)['qualification']
		self.assertEqual(stale['checks']['target-runtime']['status'], 'not-run')
		self.assertNotIn('runtimeDependencies', stale)
		self.assertNotIn('consumer-smoke', stale['checks'])
		with self.assertRaisesRegex(ValueError, 'same-version JavaScript package'):
			record_qualifications(self.repo, self.root, self.x64, {'TypeScript': report})
		self.assertEqual(self.entry(self.arm64)['qualification'], arm64)

	def test_typescript_tools_require_the_actual_executable_and_target(self):
		name, = host_artifacts('TypeScript', self.version, self.arm64)
		path = self.repo / name
		stem = name.removesuffix('.tar.gz')
		member = stem + '/bin/VeroScriptTypeScriptAot'
		for executable, binary, reason in (
			(False, elf('arm64'), 'not executable'),
			(True, elf('x64'), 'different host'),
		):
			with self.subTest(executable=executable):
				with tarfile.open(path, 'w:gz') as archive:
					for filename, data in ((stem + '/LICENSE', self.license), (member, binary)):
						item = tarfile.TarInfo(filename)
						item.size, item.mode = len(data), 0o755 if executable else 0o644
						archive.addfile(item, io.BytesIO(data))
				with self.assertRaisesRegex(ValueError, reason):
					verify_language_artifact(path, 'TypeScript', self.version)

	def test_new_payload_drops_old_evidence_and_same_payload_retains_target_pass(self):
		for target in (self.x64, self.arm64):
			self.publish_interop(self.version, target)
		versions = dict.fromkeys(('JavaScript', 'TypeScript'), self.version)
		downloads = {business: list(self.language_downloads(business, self.version, [self.x64, self.arm64]))
			for business in versions}
		report = self.checks('passed', 'native runtime and AOT completed')
		with_evidence = self.stage('qualified', self.x64, versions, downloads, TypeScript=report)
		publish_businesses(self.repo, with_evidence, self.root, shared_consumers=(self.arm64,))
		record_qualifications(self.repo, self.root, self.arm64, {'TypeScript': report})
		previous_arm = self.entry(self.arm64)['qualification']
		publish_businesses(self.repo, with_evidence, self.root, shared_consumers=(self.arm64,))
		self.assertEqual(self.entry(self.arm64)['qualification'], previous_arm)

		next_version = '0.3.2'
		update = self.stage('typescript-update', self.x64, {'TypeScript': next_version},
			{'TypeScript': list(self.language_downloads('TypeScript', next_version, [self.x64, self.arm64]))})
		publish_businesses(self.repo, update, self.root, shared_consumers=(self.arm64,))
		for target in (self.x64, self.arm64, 'any'):
			entry = self.entry(target)
			self.assertEqual(entry['version'], next_version)
			self.assertNotIn('qualification', entry)
