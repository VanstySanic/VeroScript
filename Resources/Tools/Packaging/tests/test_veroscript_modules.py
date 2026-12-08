# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import json
import copy
import io
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import test_veroscript_release as release_tests
import test_veroscript_business_release as business_tests
from veroscript_package_format import package_manifest_format
from veroscript_modules import module_selection, verify_module_entries, backend_services, module_dependencies, required_notices
from veroscript_products import FEATURE_MODULE_BUSINESSES, MODULE_PACKAGE_NAMES, MODULE_ENTRY_IDS, INSTALLER_BUSINESSES, business_route
from veroscript_release import archive_entries


class ModuleReleaseVersionTests(unittest.TestCase):
	def test_single_module_override_keeps_its_required_dependency_version(self):
		from veroscript_business_release import load_versions
		from veroscript_mobile_release import load_tool
		repo = Path(__file__).resolve().parents[4]
		tool = load_tool('Resources/Tools/Packaging/package-veroscript-modules.py', repo)
		with tempfile.TemporaryDirectory() as temporary:
			work = Path(temporary)
			build = work / 'build'
			build.mkdir()
			(build / 'CMakeCache.txt').write_text(f'CMAKE_HOME_DIRECTORY:INTERNAL={repo.as_posix()}\n', encoding='utf-8')
			arguments = ['package-veroscript-modules.py', '--repo-root', str(repo), '--build-directory',
				str(build), '--business', 'Http', '--version', '9.5.7', '--data-only']
			with patch.object(sys, 'argv', arguments), patch.object(tool, 'host_target', return_value='linux-x64'), \
					patch.object(tool, 'collection_root', return_value=work / 'Release'), \
					patch.object(tool, 'scratch_directory', return_value=work), patch.object(tool.subprocess, 'run') as cmake, \
					patch.object(tool, 'assemble_modules', side_effect=ValueError('stop after checking build configuration')) as assemble:
				with self.assertRaisesRegex(ValueError, 'stop after checking build configuration'):
					tool.main()
			versions = assemble.call_args.args[3]
			self.assertEqual(versions['Http'], '9.5.7')
			self.assertEqual(versions['Network'], load_versions(repo)['businesses']['Network'])
			options = cmake.call_args_list[0].args[0]
			self.assertIn('-DVS_VEROSCRIPT_HTTP_VERSION:STRING=9.5.7', options)
			self.assertIn('-DVS_VEROSCRIPT_NETWORK_VERSION:STRING=' + versions['Network'], options)


class CompatibleRuntimeTests(unittest.TestCase):
	def test_official_core_binding_matches_source_version_target_abi_and_exact_build(self):
		from veroscript_module_packages import COMPAT_ABI, verify_installable_runtime
		from veroscript_modules import verify_official_feature_core
		current, previous = '0.4.1', '0.3.1'
		build = 'a' * 64
		metadata = {'profile': 'native-script-sdk', 'dependencies': {}, 'bindingCoreVersion': '6.0.0',
			'bindingCoreNativeVersion': current, 'bindingCoreBuild': build,
			'requirements': {'core': current, 'dependencies': {}}}
		verify_official_feature_core(metadata, current)
		with self.assertRaisesRegex(ValueError, 'require exact Core'):
			verify_official_feature_core({**metadata, 'requirements': {'core': '>=' + previous, 'dependencies': {}}}, current)
		with self.assertRaisesRegex(ValueError, 'require exact Core'):
			verify_official_feature_core({**metadata, 'requirements': None}, current)
		target = {'os': 'linux', 'arch': 'x64', 'environment': 'desktop',
			'abis': {COMPAT_ABI: f'native-extension:compat:{"b" * 64}:fixture'}, 'coreBuild': build}
		manifest = {'name': 'vs-json', 'version': current, 'requires': {'core': current}, 'target': target}
		modules = {'vs-json': (manifest, 'c' * 64)}
		host = {**target, 'core': current}
		verify_installable_runtime(modules, host)
		for incompatible in ({'core': previous}, {'coreBuild': 'd' * 64}, {'arch': 'arm64'}):
			with self.subTest(incompatible=incompatible), self.assertRaisesRegex(ValueError, 'incompatible.*Runtime'):
				verify_installable_runtime(modules, {**host, **incompatible})
		old_target = {key: value for key, value in target.items() if key != 'coreBuild'}
		old_target['abis'] = {COMPAT_ABI: f'native-extension:compat:{"e" * 64}:fixture'}
		old_package = {**manifest, 'version': previous, 'requires': {'core': '>=0.2.1'}, 'target': old_target}
		verify_installable_runtime({'vs-json': (old_package, 'f' * 64)}, {**old_target, 'core': previous})
		with self.assertRaisesRegex(ValueError, 'incompatible.*Runtime'):
			verify_installable_runtime({'vs-json': (old_package, 'f' * 64)}, host)

	def test_runtime_bundle_checks_resource_and_exact_backend_requirements(self):
		from veroscript_module_packages import NATIVE_DEPENDENCIES, verify_installable_runtime
		target = {'os': 'linux', 'arch': 'x64', 'environment': 'desktop'}
		context = {**target, 'core': '0.1.3', 'coreBuild': 'a' * 64, 'abis': {'vm': 'vm-abi'}}
		platform = {'name': 'vs-platform', 'version': '0.1.1', 'target': target}
		graphics = {'name': 'vs-graphics', 'version': '0.1.1', 'target': target,
			'dependencies': {'vs-platform': {'version': '0.1.1'}},
			'extensions': {NATIVE_DEPENDENCIES: {'vs-platform': 'b' * 64}}}
		vm = {'name': 'vs-bytecode-vm', 'version': '0.1.2', 'requires': {'core': '0.1.3'},
			'target': {**target, 'coreBuild': context['coreBuild'], 'abis': context['abis']}}
		modules = {'vs-platform': (platform, 'b' * 64), 'vs-graphics': (graphics, 'c' * 64),
			'vs-bytecode-vm': (vm, 'd' * 64)}
		verify_installable_runtime(modules, context, check_all=True)
		with self.assertRaisesRegex(ValueError, 'native dependency mismatch: vs-graphics/vs-platform'):
			verify_installable_runtime({**modules, 'vs-platform': (platform, 'e' * 64)}, context, check_all=True)
		with self.assertRaisesRegex(ValueError, 'incompatible with the selected Runtime: vs-bytecode-vm'):
			verify_installable_runtime(modules, {**context, 'coreBuild': 'e' * 64}, check_all=True)

	def test_original_module_archive_is_bound_to_runtime_abi_and_actual_dependencies(self):
		from veroscript_module_packages import COMPAT_ABI, NATIVE_DEPENDENCIES, verify_installable_runtime
		target = {'os': 'linux', 'arch': 'x64', 'environment': 'desktop', 'abis': {COMPAT_ABI: 'compat'}}
		target.update(capabilities=['dynamic-native'], minimumVersions={'os': '1.2.0'})
		context = {**target, 'core': '0.2.1', 'coreBuild': 'a' * 64, 'minimumVersions': {'os': '1.3.0'}}
		network = {'name': 'vs-network', 'version': '0.2.1', 'requires': {'core': '>=0.2.1'}, 'target': target}
		http = {**network, 'name': 'vs-http', 'dependencies': {'vs-network': {'version': '>=0.2.1'}},
			'extensions': {NATIVE_DEPENDENCIES: {'vs-network': 'b' * 64}}}
		modules = {'vs-network': (network, 'b' * 64), 'vs-http': (http, 'c' * 64)}
		verify_installable_runtime(modules, context)
		verify_installable_runtime(modules, {**context, 'core': '1.0.0', 'coreBuild': 'e' * 64})
		with self.assertRaisesRegex(ValueError, 'incompatible.*Runtime'):
			verify_installable_runtime(modules, {**context, 'core': '0.2.0'})
		with self.assertRaisesRegex(ValueError, 'incompatible.*Runtime'):
			verify_installable_runtime(modules, {**context, 'abis': {COMPAT_ABI: 'other'}})
		with self.assertRaisesRegex(ValueError, 'incompatible.*Runtime'):
			verify_installable_runtime(modules, {**context, 'minimumVersions': {'os': '1.1.0'}})
		with self.assertRaisesRegex(ValueError, 'incompatible.*Runtime'):
			verify_installable_runtime(modules, {**context, 'capabilities': []})
		with self.assertRaisesRegex(ValueError, 'native dependency mismatch'):
			verify_installable_runtime({**modules, 'vs-network': (network, 'd' * 64)}, context)

	def test_release_resolves_the_retained_dependency_instead_of_the_current_version(self):
		from veroscript_business_release import _installable_dependency_records
		from veroscript_module_packages import COMPAT_ABI, NATIVE_DEPENDENCIES, verify_installable_runtime
		from veroscript_release import digest
		scope = 'linux-x64'
		target = {'os': 'linux', 'arch': 'x64', 'environment': 'desktop', 'abis': {COMPAT_ABI: 'compatible'}}
		context = {**target, 'core': '0.1.3'}
		network = {'name': 'vs-network', 'version': '0.1.2', 'target': target, 'requires': {'core': '>=0.1.3 <0.2.0'}}
		new_network = {**network, 'version': '0.1.3', 'requires': {'core': '>=0.1.2 <0.2.0'}}
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			retained = {}
			def record(business, manifest, dependencies):
				version = manifest['version']
				archive = root / f'{business}-{version}.vspkg'
				with zipfile.ZipFile(archive, 'w') as writer:
					writer.writestr('veroscript-package.json', json.dumps(manifest))
				checksum = digest(archive)
				retained[(business, scope, version)] = (root, {
					'artifacts': [{'path': archive.name, 'sha256': checksum}], 'dependencies': dependencies})
				return manifest, checksum
			_, original_digest = record('Network', network, {})
			http = {**new_network, 'name': 'vs-http', 'version': '0.1.2', 'dependencies': {'vs-network': {'version': '0.1.2'}},
					'extensions': {NATIVE_DEPENDENCIES: {'vs-network': original_digest}}}
			current = {
				'vs-network': record('Network', new_network, {}),
				'vs-http': record('Http', http, {'Network': {'version': '0.1.2'}})}
			with self.assertRaisesRegex(ValueError, 'native dependency mismatch'):
				verify_installable_runtime(current, context)
			resolved = _installable_dependency_records(retained, scope)
			verify_installable_runtime(current, context, resolved_dependencies=resolved)
			with self.assertRaisesRegex(ValueError, 'incompatible with the selected Runtime: vs-network'):
				verify_installable_runtime(current, {**context, 'core': '0.1.2'}, resolved_dependencies=resolved)
			retained[('Http', scope, '0.1.2')][1]['dependencies']['Network']['version'] = '0.1.3'
			with self.assertRaisesRegex(ValueError, 'native dependency mismatch'):
				_installable_dependency_records(retained, scope)


class ModuleReleaseTests(unittest.TestCase):
	def setUp(self):
		self.fixture = business_tests.BusinessReleaseTests()
		self.fixture.setUp()
		self.addCleanup(self.fixture.doCleanups)

	def entries(self, business):
		root = self.fixture.repo / ('.tmp/module-fixture-' + business)
		if not root.exists():
			self.fixture.fixture.make_release(root)
		archive = root / 'modules' / f'{MODULE_PACKAGE_NAMES[business]}-1.0.0-linux-x64.tar.gz'
		prefix = archive.name.removesuffix('.tar.gz') + '/'
		return {path[len(prefix):]: value for path, value in archive_entries(archive).items()}

	def test_dependency_closure_and_distribution_policy(self):
		self.assertEqual(module_selection(['WebSocket']), ['Network', 'WebSocket'])
		self.assertEqual(module_selection(['Http', 'Json', 'Http']), ['Json', 'Network', 'Http'])
		self.assertEqual(module_selection(['Network']), ['Network'])
		self.assertEqual(module_selection(['Boost']), ['Network', 'Boost'])
		self.assertEqual(module_selection(['Curl']), ['Network', 'Http', 'Curl'])
		self.assertEqual(module_selection(['DataChannel']), ['Network', 'P2P', 'DataChannel'])
		self.assertEqual(MODULE_PACKAGE_NAMES['Boost'], 'vs-boost')
		self.assertEqual(MODULE_PACKAGE_NAMES['Curl'], 'vs-curl')
		self.assertEqual(MODULE_PACKAGE_NAMES['Network'], 'vs-network')
		self.assertEqual(MODULE_ENTRY_IDS['Network'], 'network')
		self.assertEqual(business_route('Network'), 'Modules/Network/Network')
		self.assertTrue(set(FEATURE_MODULE_BUSINESSES).isdisjoint(INSTALLER_BUSINESSES))
		self.assertEqual(business_route('Http'), 'Modules/Network/Http')
		with self.assertRaises(ValueError):
			module_selection(['Unknown'])

	def test_contract_sdk_is_backend_free_and_boost_owns_runtime(self):
		entries = self.entries('Network')
		verify_module_entries(entries, 'Network', '1.0.0', 'linux-x64')
		self.assertFalse(any('Runtime' in path or '/boost/' in path or '/curl/' in path for path in entries))
		entries = self.entries('Boost')
		verify_module_entries(entries, 'Boost', '1.0.0', 'linux-x64')
		for path in ('lib/veroscript/modules/libVeroScriptBoostRuntime.so',
					 'licenses/VeroScriptBoost/boost/LICENSE_1_0.txt'):
			broken = dict(entries)
			del broken[path]
			with self.assertRaisesRegex(ValueError, 'Missing feature module payload'):
				verify_module_entries(broken, 'Boost', '1.0.0', 'linux-x64')

	def test_boost_dependencies_follow_built_capabilities(self):
		flags = {'VEROSCRIPT_BOOST_HAS_HTTP_SERVER': 'ON', 'VEROSCRIPT_BOOST_HAS_WEBSOCKET': 'ON'}
		with patch('veroscript_modules.build_cache', return_value=flags):
			self.assertEqual(module_selection(['Boost'], {'Boost': Path('configured')}),
							 ['Network', 'Http', 'WebSocket', 'Boost'])
		self.assertEqual(backend_services('Boost'), ['network'])
		self.assertEqual(backend_services('Curl'), ['http-client'])
	def test_curl_vendor_exports_reject_absolute_private_library_paths(self):
		entries = self.entries('Curl')
		path = 'lib/cmake/CURL/CURLConfig.cmake'
		entries[path] = (b'set(CURL_LIBRARIES_PRIVATE "/builder/libssl.so")\n', 0o644)
		with self.assertRaisesRegex(ValueError, 'Non-relocatable'):
			verify_module_entries(entries, 'Curl', '1.0.0', 'linux-x64')

	def test_backend_identity_and_service_inventory_are_required(self):
		for business, field, value in (('Network', 'networkImplementationId', ''),
									   ('Boost', 'backendServices', ['network', 'websocket-client']),
									   ('Boost', 'boostRuntimeId', ''),
									   ('Curl', 'backendServices', [])):
			entries = self.entries(business)
			metadata = json.loads(entries['veroscript-module.json'][0])
			metadata[field] = value
			entries['veroscript-module.json'] = (json.dumps(metadata).encode(), 0)
			with self.subTest(business=business, field=field), self.assertRaises(ValueError):
				verify_module_entries(entries, business, '1.0.0', 'linux-x64')

	def test_module_identity_and_target_are_checked(self):
		entries = self.entries('Network')
		with self.assertRaisesRegex(ValueError, 'identity mismatch'):
			verify_module_entries(entries, 'Network', '9.0.0', 'linux-x64')
		broken = dict(entries)
		broken['lib/libVeroScriptNetwork.a'] = (release_tests.elf('arm64'), 0)
		with self.assertRaisesRegex(ValueError, 'native target mismatch'):
			verify_module_entries(broken, 'Network', '1.0.0', 'linux-x64')

	def test_module_localization_is_required_and_parsed(self):
		entries = self.entries('Json')
		path = 'share/VeroScriptJson/Resources/Localization/ja-JP/json.json'
		for content in (None, b'[]', b'{}', b'{"key":0}', b'{"key":""}', b'{'):
			with self.subTest(content=content):
				broken = dict(entries)
				if content is None:
					del broken[path]
				else:
					broken[path] = (content, 0)
				with self.assertRaisesRegex(ValueError, 'feature module (payload|localization)'):
					verify_module_entries(broken, 'Json', '1.0.0', 'linux-x64', Path(__file__).resolve().parents[4])

	def test_historical_module_localization_is_independent_of_the_current_registry(self):
		from veroscript_locale_registry import load_locale_registry

		entries = self.entries('Json')
		registry = {**load_locale_registry(), 'de-DE': {}}
		with patch('veroscript_modules.load_locale_registry', return_value=registry):
			verify_module_entries(entries, 'Json', '1.0.0', 'linux-x64')
			with self.assertRaisesRegex(ValueError, 'de-DE/json.json'):
				verify_module_entries(entries, 'Json', '1.0.0', 'linux-x64', Path(__file__).resolve().parents[4])
		del entries['share/VeroScriptJson/Resources/Localization/en-US/json.json']
		with self.assertRaisesRegex(ValueError, 'en-US/json.json'):
			verify_module_entries(entries, 'Json', '1.0.0', 'linux-x64')

	def test_source_release_audit_requires_the_bindings_core_version(self):
		from veroscript_release import verify_release, write_manifest
		repo = Path(__file__).resolve().parents[4]
		entries = self.entries('Json')
		native_version, sdk_version, build = '0.4.1', '6.0.0', 'a' * 64
		metadata = json.loads(entries['veroscript-module.json'][0])
		metadata.update(profile='native-script-sdk', bindingCoreVersion=sdk_version,
			bindingCoreNativeVersion=native_version, bindingCoreBuild=build)
		exports = 'lib/cmake/VeroScriptJson/VeroScriptJson'
		entries[exports + 'Config.cmake'] = (f'find_dependency(VeroScript {sdk_version} EXACT CONFIG)\n'
			f'if(NOT _veroscript_core_build STREQUAL "{build}")\nendif()\n'.encode(), 0o644)
		entries[exports + 'BindingsTargets.cmake'] = (b'# Bindings targets fixture', 0o644)
		entries['include/VeroScriptJson/VeroScriptJsonModule.h'] = (b'// Bindings fixture', 0o644)
		entries['lib/veroscript/modules/libVeroScriptJsonModule.so'] = (release_tests.elf(), 0o755)
		source = repo / 'Modules/Network/VeroScriptJson'
		for origin, destination in (('Public', 'include/VeroScriptJson'),
				('Resources/Localization', 'share/VeroScriptJson/Resources/Localization')):
			root = source / origin
			for asset in root.rglob('*'):
				if asset.is_file():
					entries[destination + '/' + asset.relative_to(root).as_posix()] = (asset.read_bytes(), 0o644)
		candidate = self.fixture.repo / '.tmp' / 'official-core-pin'
		archive = candidate / 'modules/vs-json-1.0.0-linux-x64.tar.gz'
		archive.parent.mkdir(parents=True)
		for requirement in (native_version, '>=0.2.1'):
			metadata['requirements'] = {'core': requirement, 'dependencies': {}}
			entries['veroscript-module.json'] = (json.dumps(metadata).encode(), 0o644)
			with tarfile.open(archive, 'w:gz') as output:
				for name, (data, mode) in entries.items():
					member = tarfile.TarInfo(archive.name.removesuffix('.tar.gz') + '/' + name)
					member.size, member.mode = len(data), mode
					output.addfile(member, io.BytesIO(data))
			write_manifest(candidate, native_version, 'linux-x64', build,
				business_versions={'Json': '1.0.0'}, native_version=native_version)
			verify_release(candidate, businesses={'Json'})
			if requirement == native_version:
				verify_release(candidate, repo, businesses={'Json'})
			else:
				with self.assertRaisesRegex(ValueError, 'require exact Core'):
					verify_release(candidate, repo, businesses={'Json'})

	def test_protocol_cannot_bundle_a_second_runtime(self):
		entries = self.entries('Http')
		entries['lib/veroscript/modules/libVeroScriptBoostRuntime.so'] = (release_tests.elf(), 0)
		with self.assertRaisesRegex(ValueError, 'Only Boost'):
			verify_module_entries(entries, 'Http', '1.0.0', 'linux-x64')

	def test_missing_network_prevents_protocol_publication(self):
		candidate = self.fixture.candidate('without-network')
		with self.assertRaisesRegex(ValueError, 'Business Network dependency version/build is missing'):
			self.fixture.publish(candidate, ['Http'])
		self.assertFalse((self.fixture.root / business_route('Http')).exists())

	def test_protocol_build_mismatch_preserves_previous_publication(self):
		candidate = self.fixture.candidate('original')
		self.fixture.publish(candidate, ['Network', 'Http'])
		# Use the real collection index name returned by its public helper.
		from veroscript_business_release import collection_index
		index = collection_index(self.fixture.root, 'linux-x64')
		before = index.read_bytes()
		changed = self.fixture.candidate('changed')
		path = changed / 'release-manifest.json'
		manifest = json.loads(path.read_text())
		manifest['businessBuildIds'] = {'Network': 'a' * 64}
		path.write_text(json.dumps(manifest))
		with self.assertRaisesRegex(ValueError, 'dependency version/build mismatch'):
			self.fixture.publish(changed, ['Http'])
		self.assertEqual(index.read_bytes(), before)

	def test_standalone_protocol_keeps_the_published_network_build(self):
		from veroscript_business_release import publish_component, read_business, verify_collection
		from veroscript_release import verify_release
		candidate = self.fixture.candidate('standalone-protocol')
		path = candidate / 'release-manifest.json'
		manifest = json.loads(path.read_text())
		network_build = 'a' * 64
		manifest['businessBuildIds']['Network'] = network_build
		path.write_text(json.dumps(manifest))
		self.fixture.publish(candidate, ['Network', 'Http'])
		target = 'linux-x64'
		version = self.fixture.versions['Http']
		leaf = self.fixture.root / business_route('Http') / target / version
		with patch('veroscript_release.verify_release', side_effect=lambda root, repo=None, **kw: verify_release(root, **kw)):
			publish_component(self.fixture.repo, leaf / 'sdks', self.fixture.root, 'Http', version, target)
		verify_collection(self.fixture.root, target)
		self.assertEqual(read_business(leaf, target)['dependencies']['Network'],
			{'version': self.fixture.versions['Network'], 'buildId': network_build})

	def test_required_network_version_is_retained_during_update(self):
		from veroscript_business_release import obsolete_business_versions
		self.fixture.publish(self.fixture.candidate('original'), ['Network', 'Http'])
		old = self.fixture.versions['Network']
		versions = {**self.fixture.versions, 'Network': '99.0.0'}
		self.fixture.publish(self.fixture.candidate('network-update', versions=versions), ['Network'])
		from veroscript_business_release import verify_collection
		index = verify_collection(self.fixture.root, 'linux-x64')
		self.assertTrue((self.fixture.root / business_route('Network') / 'linux-x64' / old).is_dir())
		self.assertFalse(any(path.name == old and path.parent.name == 'linux-x64'
							 for path in obsolete_business_versions(self.fixture.root, 'linux-x64', index)))

	def installable(self, business):
		name = MODULE_PACKAGE_NAMES[business]
		path = f'lib/veroscript/modules/libVeroScript{business}Module.so'
		meta = {'schemaVersion': 1, 'name': name, 'business': business, 'version': '1.0.0',
				'target': 'linux-x64', 'profile': 'native-script-sdk', 'payloadId': 'a' * 64,
				'dependencies': module_dependencies(business, {name: '1.0.0' for name in MODULE_PACKAGE_NAMES})}
		if business != 'Json':
			meta['networkImplementationId'] = 'e' * 64
		if business in {'Boost', 'Curl', 'DataChannel'}:
			meta['backendServices'] = backend_services(business)
		if business == 'Boost':
			meta['boostRuntimeId'] = '0' * 64
			meta.update(nativeTls=False, websocketCompression=False)
		native = {'id': business.lower(), 'path': path, 'linkage': 'dynamic', 'componentVersion': '1.0.0',
				  'roles': ['bindings', 'compiler'] if business == 'Json' else ['provider'] if business in {'Boost', 'Curl', 'DataChannel'} else ['bindings'],
				  'catalog': 'catalog/bindings.json', 'libraries': []}
		manifest = {'format': 'veroscript-package', 'formatVersion': package_manifest_format(), 'name': name, 'version': '1.0.0',
					'licenseFile': 'LICENSE', 'target': {'os': 'linux', 'arch': 'x64', 'environment': 'test',
						'coreBuild': 'a' * 64, 'abis': {'native-extension': 'test'}},
					'entries': {'native': [native], 'libraries': []}}
		entries = {'LICENSE': (b'notice', 0), path: (release_tests.elf(), 0),
				   'catalog/bindings.json': (b'{"version":1}', 0)}
		entries.update({path: (b'original notice', 0) for path in required_notices(business, meta)})
		if business == 'Boost':
			runtime = 'lib/veroscript/modules/libVeroScriptBoostRuntime.so'
			manifest['entries']['libraries'] = [{'id': 'boost-runtime', 'path': runtime, 'linkage': 'dynamic'}]
			entries[runtime] = (release_tests.elf(), 0)
			native['libraries'] = ['boost-runtime']
		if business == 'DataChannel':
			runtime = 'lib/veroscript/modules/libVeroScriptDataChannel.so'
			manifest['entries']['libraries'] = [{'id': 'datachannel-runtime', 'path': runtime, 'linkage': 'dynamic'}]
			entries[runtime] = (release_tests.elf(), 0)
			native['libraries'] = ['datachannel-runtime']
		manifest['dependencies'] = {MODULE_PACKAGE_NAMES[key]: {'version': value, 'usage': ['runtime', 'compile']}
									for key, value in meta['dependencies'].items()}
		if business in {'Boost', 'Curl', 'DataChannel'}:
			manifest['entries']['backends'] = [{'service': service, 'id': business.lower(), 'module': business.lower()}
												for service in meta['backendServices']]
		def encode(value):
			result = dict(entries)
			result['veroscript-module.json'] = (json.dumps(meta).encode(), 0)
			result['veroscript-package.json'] = (json.dumps(value).encode(), 0)
			return result
		return manifest, encode

	def test_installable_identity_catalog_and_dependencies(self):
		from veroscript_module_packages import verify_installable_entries
		for business in FEATURE_MODULE_BUSINESSES:
			manifest, encode = self.installable(business)
			verify_installable_entries(encode(manifest), business, '1.0.0', 'linux-x64')
			mutations = [lambda m: m.update(name='old-name'),
						 lambda m: m['entries']['native'][0].update(id='VeroScript' + business),
						 lambda m: m['entries']['native'][0].update(catalog='missing.json'),
						 lambda m: m['target'].update(arch='arm64')]
			if business in ('Http', 'WebSocket', 'P2P', 'Boost', 'Curl', 'DataChannel'):
				mutations += [lambda m: m.update(dependencies={}),
							  lambda m: m['dependencies']['vs-network'].update(version='2.0.0'),
							  lambda m: m['dependencies']['vs-network'].update(usage=['compile'])]
			if business in {'Boost', 'DataChannel'}:
				mutations += [lambda m: m['entries']['native'][0].update(libraries=[])]
			if business in {'Boost', 'Curl', 'DataChannel'}:
				mutations += [lambda m: m['entries'].update(backends=[]),
							  lambda m: m['entries']['backends'][0].update(id='unknown')]
			for mutate in mutations:
				broken = copy.deepcopy(manifest)
				mutate(broken)
				with self.subTest(business=business, broken=broken), self.assertRaises(ValueError):
					verify_installable_entries(encode(broken), business, '1.0.0', 'linux-x64')

	def test_datachannel_requires_usrsctp_source_notices(self):
		from veroscript_module_packages import verify_installable_entries

		business, version, target = 'DataChannel', '1.0.0', 'linux-x64'
		path = 'licenses/VeroScriptDataChannel/usrsctp/NOTICE.txt'
		manifest, encode = self.installable(business)
		for verify, entries, message in (
				(verify_module_entries, self.entries(business), path),
				(verify_installable_entries, encode(manifest), 'Missing installable module third-party notices')):
			verify(entries, business, version, target)
			for empty in (False, True):
				broken = dict(entries)
				if empty:
					broken[path] = (b'', 0)
				else:
					del broken[path]
				with self.subTest(verify=verify.__name__, empty=empty), self.assertRaisesRegex(ValueError, message):
					verify(broken, business, version, target)

	def test_installable_rejects_sdk_and_duplicate_runtime(self):
		from veroscript_module_packages import verify_installable_entries
		manifest, encode = self.installable('Http')
		for path in ('include/Header.h', 'lib/libExample.a', 'lib/veroscript/modules/libVeroScriptBoostRuntime.so',
					 'lib/veroscript/modules/libVeroScriptDataChannel.so'):
			entries = encode(manifest)
			entries[path] = (release_tests.elf(), 0)
			with self.subTest(path=path), self.assertRaises(ValueError):
				verify_installable_entries(entries, 'Http', '1.0.0', 'linux-x64')

	def test_compatible_release_checks_the_original_core_and_dependency_digests(self):
		from veroscript_module_packages import COMPAT_ABI, NATIVE_DEPENDENCIES, verify_installable_entries
		manifest, encode = self.installable('Http')
		build = manifest['target'].pop('coreBuild')
		manifest['target']['abis'] = {COMPAT_ABI: f'native-extension:compat:{build}:fixture'}
		manifest['entries']['native'][0]['coreBuild'] = build
		manifest['requires'] = {'core': '>=1.0.0 <2.0.0'}
		manifest['extensions'] = {NATIVE_DEPENDENCIES: {'vs-network': 'b' * 64}}

		def entries(value):
			result = encode(value)
			metadata = json.loads(result['veroscript-module.json'][0])
			metadata.update(bindingCoreVersion='3.0.0', bindingCoreNativeVersion='1.0.0', bindingCoreBuild=build,
				requirements={'core': '>=1.0.0 <2.0.0', 'dependencies': metadata['dependencies']})
			result['veroscript-module.json'] = (json.dumps(metadata).encode(), 0)
			return result

		verify_installable_entries(entries(manifest), 'Http', '1.0.0', 'linux-x64')
		with self.assertRaisesRegex(ValueError, 'compatibility ABI or native dependency identity'):
			verify_installable_entries(entries({**manifest, 'target': {**manifest['target'], 'coreBuild': 'd' * 64}}),
				'Http', '1.0.0', 'linux-x64')
		modified = copy.deepcopy(manifest)
		modified['entries']['native'][0]['coreBuild'] = 'c' * 64
		with self.assertRaisesRegex(ValueError, 'compatibility ABI or native dependency identity'):
			verify_installable_entries(entries(modified), 'Http', '1.0.0', 'linux-x64')
		modified = copy.deepcopy(manifest)
		modified['dependencies']['vs-network']['sha256'] = 'c' * 64
		with self.assertRaisesRegex(ValueError, 'digest conflicts'):
			verify_installable_entries(entries(modified), 'Http', '1.0.0', 'linux-x64')

	def test_installable_profile_requires_an_archive_in_inventory(self):
		from veroscript_release import verify_release
		candidate = self.fixture.candidate('missing-installable')
		path = candidate / 'release-manifest.json'
		manifest = json.loads(path.read_text())
		manifest['installableModuleBusinesses'] = ['Json']
		path.write_text(json.dumps(manifest))
		with self.assertRaisesRegex(ValueError, 'Unexpected/missing release products'):
			verify_release(candidate)


if __name__ == '__main__':
	unittest.main()
