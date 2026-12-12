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
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from test_veroscript_release import CORE_BUILD_ID, elf
from veroscript_business_release import artifact_business, artifact_scope, destination_name, publish_businesses, verify_collection
from veroscript_language_distributions import (host_artifacts, interop_member, language_source, language_support,
	portable_artifacts, verify_bound_interop, verify_language_artifact, verify_language_inventory)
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
			('veroscript-java-0.4.1.jar', 'Java', 'packages'),
			('veroscript-java-0.4.1.pom', 'Java', 'packages'),
			('veroscript-java-tools-0.4.1.jar', 'Java', 'packages'),
			('veroscript-java-tools-0.4.1.pom', 'Java', 'packages'),
			('veroscript-java-0.4.1-linux-x64.jar', 'Java', 'packages'),
			('VeroScriptJavaTools-0.4.1-linux-x64.tar.gz', 'Java', 'sdks'),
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

	def test_java_distribution_artifacts_inventory_and_metadata(self):
		ver = '0.4.1'
		portable = list(portable_artifacts('Java', ver))
		host = list(host_artifacts('Java', ver, 'linux-x64'))
		verify_language_inventory('Java', ver, [*portable, *host])
		with self.assertRaisesRegex(ValueError, 'native host download'):
			verify_language_inventory('Java', ver, portable)
		with self.assertRaisesRegex(ValueError, 'ecosystem downloads'):
			verify_language_inventory('Java', ver, host)
		self.assertEqual(interop_member(f'veroscript-java-{ver}-linux-x64.jar', 'Java', ver),
			'org/veroscript/natives/linux-x64/libVeroScriptInterop.so')
		self.assertIsNone(interop_member(f'veroscript-java-{ver}.jar', 'Java', ver))
		self.assertIsNone(interop_member(f'VeroScriptJavaTools-{ver}-linux-x64.tar.gz', 'Java', ver))
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			pom = root / f'veroscript-java-tools-{ver}.pom'
			pom.write_text(
				f'<?xml version="1.0" encoding="UTF-8"?>\n'
				f'<project xmlns="http://maven.apache.org/POM/4.0.0"><groupId>org.veroscript</groupId>'
				f'<artifactId>veroscript-java-tools</artifactId><version>{ver}</version>'
				f'<licenses><license><name>MIT</name></license></licenses>'
				f'<dependencies><dependency><groupId>org.veroscript</groupId><artifactId>veroscript-java</artifactId>'
				f'<version>{ver}</version></dependency></dependencies></project>\n',
				encoding='utf-8',
			)
			self.assertEqual(verify_language_artifact(pom, 'Java', ver), ())
			common = root / f'veroscript-java-{ver}.jar'
			common_props = f'schemaVersion=1\nversion={ver}\nsourceIdentity=src-abc\ninteropAbi=0x00000102\nbridgeAbi=1\njniContract=1\n'
			with zipfile.ZipFile(common, 'w') as jar:
				jar.writestr('META-INF/LICENSE', b'MIT')
				jar.writestr('META-INF/veroscript/sdk.properties', common_props)
				jar.writestr('META-INF/veroscript/build.properties', f'version={ver}\njniContract=1\n')
				jar.writestr('org/veroscript/VeroScriptRuntime.class', b'class')
				jar.writestr('org/veroscript/assets/manifest.txt', b'hash stdlib/concurrent.vs\n')
				jar.writestr('org/veroscript/assets/stdlib/concurrent.vs', b'fixture')
				jar.writestr('org/veroscript/assets/localization/en-US/runtime.json', b'{}')
			self.assertEqual(verify_language_artifact(common, 'Java', ver), ())
			native_jar = root / f'veroscript-java-{ver}-linux-x64.jar'
			with zipfile.ZipFile(native_jar, 'w') as jar:
				jar.writestr('META-INF/LICENSE', b'MIT')
				jar.writestr('org/veroscript/natives/linux-x64/native.properties',
					common_props + 'target=linux-x64\n')
				jar.writestr('org/veroscript/natives/linux-x64/manifest.txt', b'hash libVeroScriptInterop.so\n')
				jar.writestr('org/veroscript/natives/linux-x64/libVeroScriptJava.so', elf('x64'))
				jar.writestr('org/veroscript/natives/linux-x64/libVeroScriptInterop.so', elf('x64'))
			self.assertEqual(verify_language_artifact(native_jar, 'Java', ver), ('linux-x64',))
			tools_archive = root / f'VeroScriptJavaTools-{ver}-linux-x64.tar.gz'
			stem = f'VeroScriptJavaTools-{ver}-linux-x64'
			with tarfile.open(tools_archive, 'w:gz') as archive:
				for member, data, mode in (
					(f'{stem}/LICENSE', b'MIT', 0o644),
					(f'{stem}/bin/VeroScriptJavaAotGenerate', elf('x64'), 0o755),
				):
					item = tarfile.TarInfo(member)
					item.size, item.mode = len(data), mode
					archive.addfile(item, io.BytesIO(data))
			self.assertEqual(verify_language_artifact(tools_archive, 'Java', ver), ('linux-x64',))
			from veroscript_language_distributions import verify_java_bundle
			self.assertEqual(verify_java_bundle([common, native_jar, tools_archive], ver), ('linux-x64',))

	def test_rel06_java_rejects_mismatched_metadata_missing_aot_and_unclassified_targets(self):
		from veroscript_language_distributions import verify_java_bundle
		ver = '0.5.1'
		portable = list(portable_artifacts('Java', ver))
		# Missing AOT tool archive for linux-x64 classifier must be rejected.
		with self.assertRaisesRegex(ValueError, 'native AOT tool archive'):
			verify_language_inventory('Java', ver, [*portable, f'veroscript-java-{ver}-linux-x64.jar'])
		# Orphan AOT tool archive without JNI classifier must be rejected.
		with self.assertRaisesRegex(ValueError, 'native host download'):
			verify_language_inventory('Java', ver, [*portable, f'VeroScriptJavaTools-{ver}-linux-x64.tar.gz'])
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			common_props = f'schemaVersion=1\nversion={ver}\nsourceIdentity=src-good\ninteropAbi=0x00000102\nbridgeAbi=1\njniContract=1\n'
			common = root / f'veroscript-java-{ver}.jar'
			with zipfile.ZipFile(common, 'w') as jar:
				jar.writestr('META-INF/LICENSE', b'MIT')
				jar.writestr('META-INF/veroscript/sdk.properties', common_props)
				jar.writestr('META-INF/veroscript/build.properties', f'version={ver}\njniContract=1\n')
				jar.writestr('org/veroscript/VeroScriptRuntime.class', b'class')
				jar.writestr('org/veroscript/assets/manifest.txt', b'hash stdlib/concurrent.vs\n')
				jar.writestr('org/veroscript/assets/stdlib/concurrent.vs', b'fixture')
				jar.writestr('org/veroscript/assets/localization/en-US/runtime.json', b'{}')
			tools = root / f'VeroScriptJavaTools-{ver}-linux-x64.tar.gz'
			with tarfile.open(tools, 'w:gz') as archive:
				for member, data, mode in ((f'VeroScriptJavaTools-{ver}-linux-x64/LICENSE', b'MIT', 0o644),
						(f'VeroScriptJavaTools-{ver}-linux-x64/bin/VeroScriptJavaAotGenerate', elf('x64'), 0o755)):
					item = tarfile.TarInfo(member)
					item.size, item.mode = len(data), mode
					archive.addfile(item, io.BytesIO(data))
			for bad_key, bad_val in (
				('sourceIdentity', 'src-other'),
				('interopAbi', '0x00000101'),
				('bridgeAbi', '2'),
				('jniContract', '99'),
			):
				with self.subTest(mismatched=bad_key):
					bad_props = common_props.replace(
						f'{bad_key}={dict(line.split("=", 1) for line in common_props.splitlines())[bad_key]}',
						f'{bad_key}={bad_val}',
					)
					native_jar = root / f'veroscript-java-{ver}-linux-x64.jar'
					with zipfile.ZipFile(native_jar, 'w') as jar:
						jar.writestr('META-INF/LICENSE', b'MIT')
						jar.writestr('org/veroscript/natives/linux-x64/native.properties', bad_props + 'target=linux-x64\n')
						jar.writestr('org/veroscript/natives/linux-x64/manifest.txt', b'hash libVeroScriptInterop.so\n')
						jar.writestr('org/veroscript/natives/linux-x64/libVeroScriptJava.so', elf('x64'))
						jar.writestr('org/veroscript/natives/linux-x64/libVeroScriptInterop.so', elf('x64'))
					with self.assertRaisesRegex(ValueError, bad_key):
						verify_java_bundle([common, native_jar, tools], ver)

	def test_rel04_desktop_language_verifier_rejects_ios_macho_and_android_elf(self):
		from test_veroscript_mobile import elf as android_elf, macho as ios_macho
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			# iOS device and simulator arm64 Mach-O must NOT pass as macos-arm64 TypeScript AOT tool.
			for plat in (2, 7):
				bad_tool = root / f'VeroScriptTypeScriptTools-0.5.1-macos-arm64.tar.gz'
				stem = 'VeroScriptTypeScriptTools-0.5.1-macos-arm64'
				with tarfile.open(bad_tool, 'w:gz') as archive:
					for member, data, mode in (
						(f'{stem}/LICENSE', b'MIT', 0o644),
						(f'{stem}/bin/VeroScriptTypeScriptAot', ios_macho(platform=plat), 0o755),
					):
						item = tarfile.TarInfo(member)
						item.size, item.mode = len(data), mode
						archive.addfile(item, io.BytesIO(data))
				with self.assertRaisesRegex(ValueError, 'different host'):
					verify_language_artifact(bad_tool, 'TypeScript', '0.5.1')
			# Android arm64 ELF (with PT_NOTE Android ident) must NOT pass as linux-arm64 TypeScript AOT tool.
			bad_linux = root / 'VeroScriptTypeScriptTools-0.5.1-linux-arm64.tar.gz'
			stem = 'VeroScriptTypeScriptTools-0.5.1-linux-arm64'
			with tarfile.open(bad_linux, 'w:gz') as archive:
				for member, data, mode in (
					(f'{stem}/LICENSE', b'MIT', 0o644),
					(f'{stem}/bin/VeroScriptTypeScriptAot', android_elf(machine=183), 0o755),
				):
					item = tarfile.TarInfo(member)
					item.size, item.mode = len(data), mode
					archive.addfile(item, io.BytesIO(data))
			with self.assertRaisesRegex(ValueError, 'different host'):
				verify_language_artifact(bad_linux, 'TypeScript', '0.5.1')

	def test_visualbasic_mobile_tfm_regex_accepts_integer_and_three_part_versions(self):
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			nupkg = root / 'VeroScript.VisualBasic.0.6.1.nupkg'
			frameworks = ('net8.0', 'net9.0', 'net10.0-android35', 'net10.0-ios18.0.1')
			groups = ''.join(
				f'<group targetFramework="{fw}"><dependency id="VeroScript.CSharp" version="[0.6.1]" /></group>'
				for fw in frameworks
			)
			nuspec = f'<package><metadata><id>VeroScript.VisualBasic</id><version>0.6.1</version><dependencies>{groups}</dependencies></metadata></package>'
			with zipfile.ZipFile(nupkg, 'w') as archive:
				archive.writestr('VeroScript.VisualBasic.nuspec', nuspec)
				archive.writestr('LICENSE', 'MIT\n')
				for fw in frameworks:
					archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.dll', b'MZ')
			support = set(verify_language_artifact(nupkg, 'VisualBasic', '0.6.1'))
			self.assertIn('android', support)
			self.assertIn('ios', support)

	def test_package_java_rejects_missing_aot_tool_directory_or_binary(self):
		import importlib.util
		from unittest.mock import patch
		repo = Path(__file__).resolve().parents[4]
		spec = importlib.util.spec_from_file_location(
			'package_java', repo / 'Extensions/Language/Java/Resources/Tools/Packaging/package_java.py',
		)
		pkg_java = importlib.util.module_from_spec(spec)
		spec.loader.exec_module(pkg_java)
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			build = root / 'build'
			build.mkdir()
			ver = '0.6.1'

			def fake_install(cmd, check):
				prefix = Path(cmd[cmd.index('--prefix') + 1])
				if cmd[cmd.index('--component') + 1] != 'VeroScriptJava':
					return
				java_dir = prefix / 'java'
				(java_dir / 'native').mkdir(parents=True, exist_ok=True)
				with zipfile.ZipFile(java_dir / f'veroscript-java-{ver}.jar', 'w') as jar:
					jar.writestr('META-INF/veroscript/build.properties', f'version={ver}\nsourceIdentity=abc\njniContract=1\n')
				with zipfile.ZipFile(java_dir / f'veroscript-java-tools-{ver}.jar', 'w') as jar:
					jar.writestr('org/veroscript/tools/JavaTools.class', b'class')
				(java_dir / 'native/libVeroScriptJava.so').write_bytes(elf('x64'))
				(java_dir / 'native/libVeroScriptInterop.so').write_bytes(elf('x64'))

			with patch.object(pkg_java.subprocess, 'run', side_effect=fake_install):
				with self.assertRaisesRegex(ValueError, 'VeroScriptJavaAotGenerate'):
					pkg_java.package(build, root / 'out', 'linux-x64', 'Release', 'cmake', ver)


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

	def test_java_bound_interop_matches_published_interop_sdk(self):
		self.publish_interop(self.version, self.x64)
		jar_path = self.repo / '.tmp' / f'veroscript-java-{self.version}-{self.x64}.jar'
		jar_path.parent.mkdir(parents=True, exist_ok=True)
		def write_jar(interop_bytes):
			with zipfile.ZipFile(jar_path, 'w') as jar:
				jar.writestr('META-INF/LICENSE', self.license)
				jar.writestr(f'org/veroscript/natives/{self.x64}/native.properties',
					f'schemaVersion=1\nversion={self.version}\ntarget={self.x64}\n')
				jar.writestr(f'org/veroscript/natives/{self.x64}/manifest.txt', b'hash libVeroScriptInterop.so\n')
				jar.writestr(f'org/veroscript/natives/{self.x64}/libVeroScriptJava.so', elf('x64'))
				jar.writestr(f'org/veroscript/natives/{self.x64}/libVeroScriptInterop.so', interop_bytes)
		write_jar(elf('x64'))
		verify_bound_interop(jar_path, 'Java', self.version, self.root)
		write_jar(elf('x64') + b'mismatch')
		with self.assertRaisesRegex(ValueError, 'matching published Interop SDK'):
			verify_bound_interop(jar_path, 'Java', self.version, self.root)
