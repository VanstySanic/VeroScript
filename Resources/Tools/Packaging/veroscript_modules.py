# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Native module SDK staging and release contracts."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import re
import tempfile
import tarfile
import zipfile

from veroscript_products import (ALL_FOUNDATION_BUSINESSES, ALL_SDK_MODULE_BUSINESSES,
	FEATURE_BACKEND_BUSINESSES, FEATURE_MODULE_BUSINESSES, FOUNDATION_BUSINESSES,
	MODULE_PACKAGE_NAMES, MODULE_SOURCE_DIRECTORIES, SDK_MODULE_BUSINESSES, clean_functional_payload, verify_module_payload)
from veroscript_release import TARGETS, binary_prefix, digest, native_identity, verify_windows_runtime
from veroscript_locale_registry import load_locale_registry
from veroscript_native_symbols import strip_linux_tree
from veroscript_cmake_exports import normalize_curl_exports, verify_curl_export_entries


def module_version_options(versions, selected=SDK_MODULE_BUSINESSES):
	return {f'VS_VEROSCRIPT_{business.upper()}_VERSION': versions[business] for business in ALL_SDK_MODULE_BUSINESSES
		if business in selected}


def assemble_modules(repo, builds, destination, versions, target, selected, *, bindings=True, core_sdk=None, package_tool=None, cpp_sdk=None, symbol_status=None):
	from veroscript_release import archive_tree, scratch_directory
	identities = {}
	foundation = [name for name in selected if name in ALL_FOUNDATION_BUSINESSES]
	if foundation:
		from veroscript_foundation import assemble_foundation
		identities.update(assemble_foundation(repo, builds, destination, versions, target, foundation,
											 bindings=bindings, core_sdk=core_sdk, cpp_sdk=cpp_sdk, package_tool=package_tool))
	with tempfile.TemporaryDirectory(prefix='veroscript-module-stage-', dir=scratch_directory(repo)) as temporary:
		roots = {}
		for business in module_selection(selected, builds):
			if business in ALL_FOUNDATION_BUSINESSES:
				continue
			name = MODULE_PACKAGE_NAMES[business] + '-' + versions[business] + '-' + target
			package = Path(temporary) / name
			metadata = stage_module(repo, builds[business], package, business, target, versions, bindings=bindings)
			identities[business] = metadata['payloadId']
			roots[business] = package
			suffix = '.zip' if target.startswith('win-') else '.tar.gz'
			archive_tree(package, destination / 'modules' / (name + suffix))
		if bindings and roots:
			from veroscript_module_packages import create_installable_modules, package_tool as locate_tool
			create_installable_modules(repo, roots, destination, versions, target, locate_tool(builds, package_tool))
	from veroscript_module_symbols import assemble_module_symbols
	status = assemble_module_symbols(repo, builds, destination, versions, target, list(identities))
	if symbol_status is not None:
		symbol_status.update(status)
	return identities

MODULE_SOURCES = {business: MODULE_SOURCE_DIRECTORIES[business] for business in FEATURE_MODULE_BUSINESSES}


def read_module_metadata(archive):
	"""Read the manifest after the normal archive/outer checksum audit."""
	archive = Path(archive)
	prefix = archive.name.removesuffix('.tar.gz').removesuffix('.zip')
	member = ('' if archive.suffix == '.vspkg' else prefix + '/') + 'veroscript-module.json'
	if archive.suffix in ('.zip', '.vspkg'):
		with zipfile.ZipFile(archive) as reader:
			return json.loads(reader.read(member))
	with tarfile.open(archive) as reader:
		return json.loads(reader.extractfile(member).read())


def feature_sdk_core_contract(archive, business):
	"""Read the exact Core dependency of the optional installed Bindings."""
	archive = Path(archive)
	prefix = archive.name.removesuffix('.tar.gz').removesuffix('.zip')
	base = 'VeroScript' + business
	config = f'{prefix}/lib/cmake/{base}/{base}Config.cmake'
	bindings = f'{prefix}/lib/cmake/{base}/{base}BindingsTargets.cmake'
	if archive.suffix == '.zip':
		with zipfile.ZipFile(archive) as reader:
			if bindings not in reader.namelist():
				return None
			with reader.open(config) as stream:
				content = stream.read(64 * 1024 + 1)
	else:
		with tarfile.open(archive) as reader:
			if bindings not in reader.getnames():
				return None
			if not reader.getmember(config).isfile():
				raise ValueError('Invalid feature SDK CMake configuration')
			with reader.extractfile(config) as stream:
				content = stream.read(64 * 1024 + 1)
	if len(content) > 64 * 1024:
		raise ValueError('Feature SDK CMake configuration is too large')
	return feature_binding_contract(content, business)


def feature_binding_contract(content, business):
	from veroscript_release import version
	text = content.decode('utf-8')
	matches = re.findall(r'(?m)^[ \t]*find_dependency\([ \t]*VeroScript[ \t]+([0-9.]+)[ \t]+EXACT[ \t]+CONFIG[ \t]*\)',
						  text)
	if len(matches) != 1:
		raise ValueError('Feature SDK Bindings must declare their Core version: ' + business)
	builds = re.findall(r'(?m)^[ \t]*if\(NOT _veroscript_core_build STREQUAL "([0-9a-f]{64})"\)', text)
	if len(builds) > 1:
		raise ValueError('Feature SDK Bindings declare conflicting Core builds: ' + business)
	return version(matches[0]), next(iter(builds), None)


def module_selection(businesses, builds=None):
	"""Contract packages are independent; providers declare their actual service dependencies."""
	selected = set(businesses)
	if not selected or not selected.issubset(ALL_SDK_MODULE_BUSINESSES):
		raise ValueError('Select a registered SDK module business')
	if selected.intersection({'Http', 'WebSocket', 'P2P', 'Boost', 'Curl', 'DataChannel'}):
		selected.add('Network')
	if 'DataChannel' in selected:
		selected.add('P2P')
	if 'Curl' in selected:
		selected.add('Http')
	if 'Boost' in selected and builds:
		flags = build_cache(builds['Boost'])
		if enabled(flags.get('VEROSCRIPT_BOOST_HAS_HTTP_SERVER', 'OFF')):
			selected.add('Http')
		if enabled(flags.get('VEROSCRIPT_BOOST_HAS_WEBSOCKET', 'OFF')):
			selected.add('WebSocket')
	return [name for name in ALL_SDK_MODULE_BUSINESSES if name in selected]


def build_cache(build: Path):
	result = {}
	for line in (build / 'CMakeCache.txt').read_text(encoding='utf-8-sig').splitlines():
		if not line.startswith(('#', '//')) and ':' in line and '=' in line:
			key, value = line.split('=', 1)
			result[key.split(':', 1)[0]] = value
	return result


def enabled(value):
	return value.upper() in {'ON', '1', 'TRUE', 'YES', 'Y'}


def backend_services(business, flags=None):
	flags = flags or {}
	if business == 'Curl':
		return ['http-client']
	if business == 'DataChannel':
		return ['p2p']
	if business != 'Boost':
		return []
	services = ['network']
	if enabled(flags.get('VEROSCRIPT_BOOST_HAS_HTTP_SERVER', 'OFF')):
		services.append('http-server')
	if enabled(flags.get('VEROSCRIPT_BOOST_HAS_WEBSOCKET', 'OFF')):
		services += ['websocket-client', 'websocket-server']
	return services


def verify_backend_identity(metadata, business):
	if business != 'Json' and (not isinstance(metadata.get('networkImplementationId'), str) or
			not re.fullmatch('[0-9a-f]{64}', metadata['networkImplementationId'])):
		raise ValueError('Missing/invalid Network foundation implementation identity')
	services = metadata.get('backendServices', [])
	if not isinstance(services, list) or not all(isinstance(service, str) for service in services):
		raise ValueError('Invalid backend services')
	if business == 'Boost':
		if (not isinstance(metadata.get('nativeTls'), bool) or not isinstance(metadata.get('websocketCompression'), bool)
				or (metadata['websocketCompression'] and 'websocket-client' not in services)):
			raise ValueError('Invalid Boost build capabilities')
		if (len(services) != len(set(services)) or 'network' not in services
				or not set(services) <= {'network', 'http-server', 'websocket-client', 'websocket-server'}
				or (('websocket-client' in services) != ('websocket-server' in services))
				or not isinstance(metadata.get('boostRuntimeId'), str)
				or not re.fullmatch('[0-9a-f]{64}', metadata['boostRuntimeId'])):
			raise ValueError('Invalid Boost runtime/services identity')
	elif business == 'Curl':
		if services != ['http-client']:
			raise ValueError('Invalid curl service identity')
	elif business == 'DataChannel':
		if services != ['p2p']:
			raise ValueError('Invalid DataChannel service identity')
	elif services:
		raise ValueError('Frontend modules cannot advertise backend services')
	if business != 'Boost' and 'boostRuntimeId' in metadata:
		raise ValueError('Only Boost may declare its runtime identity')
	if 'networkRuntimeId' in metadata:
		raise ValueError('Obsolete Network runtime identity')


def required_notices(business, metadata):
	if business == 'Json':
		return ['licenses/VeroScriptJson/jsoncons/LICENSE', 'licenses/VeroScriptJson/quickjs-regexp/LICENSE']
	if business == 'Curl':
		return ['licenses/VeroScriptCurl/curl/COPYING']
	if business == 'DataChannel':
		return ['licenses/VeroScriptDataChannel/' + path for path in (
			'libdatachannel/LICENSE', 'libjuice/LICENSE', 'usrsctp/LICENSE.md', 'usrsctp/NOTICE.txt', 'plog/LICENSE',
			'openssl/OpenSSL-LICENSE.txt', 'sources.json', 'patches/rtc-cleanup-thread-exit.patch', 'patches/rtc-relay-only.patch', 'patches/rtc-send-buffering.patch')]
	if business == 'Boost':
		return ['licenses/VeroScriptBoost/boost/LICENSE_1_0.txt'] + ([
			'licenses/VeroScriptBoost/openssl/OpenSSL-LICENSE.txt',
			'licenses/VeroScriptBoost/openssl/openssl-source.json'] if metadata.get('nativeTls') else [])
	return []


def dependency_names(business, services=()):
	dependencies = {'Network'} if business in {'Http', 'WebSocket', 'P2P', 'Boost', 'Curl', 'DataChannel'} else set()
	if business == 'DataChannel':
		dependencies.add('P2P')
	if business == 'Curl' or 'http-server' in services:
		dependencies.add('Http')
	if any(service.startswith('websocket-') for service in services):
		dependencies.add('WebSocket')
	return dependencies


def module_dependencies(business, versions, flags=None):
	return {name: versions[name] for name in sorted(dependency_names(business, backend_services(business, flags)))}


def matches_feature_version(value, requirement):
	from veroscript_release import version
	parse = lambda text: tuple(map(int, version(text).split('.')))
	if not isinstance(requirement, str):
		return False
	match = re.fullmatch(r'>=([0-9.]+)(?: <([0-9.]+))?', requirement)
	if match:
		actual = parse(value)
		return parse(match[1]) <= actual and (match[2] is None or actual < parse(match[2]))
	return version(value) == version(requirement)


def feature_requirements(metadata):
	requirements = metadata.get('requirements')
	if requirements is None:
		return None
	dependencies = metadata['dependencies']
	build = metadata.get('bindingCoreBuild')
	if (not isinstance(requirements, dict) or set(requirements) != {'core', 'dependencies'}
			or not isinstance(requirements['dependencies'], dict)
			or set(requirements['dependencies']) != set(dependencies)
			or not isinstance(build, str) or not re.fullmatch('[0-9a-f]{64}', build)
			or not matches_feature_version(binding_core_native_version(metadata), requirements['core'])
			or any(not matches_feature_version(value, requirements['dependencies'][name])
				   for name, value in dependencies.items())):
		raise ValueError('Feature module requirements differ from its actual build dependencies')
	return requirements


def binding_core_native_version(metadata):
	return metadata.get('bindingCoreNativeVersion', metadata.get('bindingCoreVersion', ''))


def verify_official_feature_core(metadata, native_version):
	if metadata['profile'] != 'native-script-sdk':
		return
	requirements = feature_requirements(metadata)
	if (requirements is None or requirements['core'] != native_version
			or binding_core_native_version(metadata) != native_version):
		raise ValueError('Official feature module Bindings require exact Core ' + native_version)


def datachannel_runtime_path(target):
	system = TARGETS[target][0]
	prefix, suffix = {'windows': ('', '.dll'), 'macos': ('lib', '.dylib'), 'linux': ('lib', '.so')}[system]
	return f'lib/veroscript/modules/{prefix}VeroScriptDataChannel{suffix}'


def verify_module_entries(entries, business, package_version, target, repo=None, *, file_digests=None):
	"""Validate independent package contents, including native target and notices."""
	if business in ALL_FOUNDATION_BUSINESSES:
		from veroscript_foundation import verify_foundation_entries
		return verify_foundation_entries(entries, business, package_version, target, repo, file_digests=file_digests)
	if business not in FEATURE_MODULE_BUSINESSES:
		raise ValueError('Unknown feature module')
	verify_curl_export_entries(entries)
	verify_module_payload(entries)
	try:
		meta = json.loads(entries['veroscript-module.json'][0])
	except (KeyError, ValueError) as error:
		raise ValueError('Missing/invalid feature module manifest') from error
	if (meta.get('schemaVersion') != 1 or meta.get('business') != business
			or meta.get('version') != package_version or meta.get('target') != target
			or meta.get('profile') not in {'native-data-sdk', 'native-script-sdk'}):
		raise ValueError('Feature module identity mismatch')
	verify_backend_identity(meta, business)
	dependencies = meta.get('dependencies')
	if not isinstance(dependencies, dict) or set(dependencies) != dependency_names(business, meta.get('backendServices', [])):
		raise ValueError('Feature module dependency mismatch')
	from veroscript_release import version
	for dependency_version in dependencies.values():
		version(dependency_version)
	requirements = feature_requirements(meta)
	base = 'VeroScript' + business
	system, architecture = TARGETS[target]
	static = 'lib/' + (base + '.lib' if system == 'windows' else 'lib' + base + '.a')
	required = ['LICENSE', 'include/' + base + '/' + base + '.h',
				'lib/cmake/' + base + '/' + base + 'Config.cmake',
				'lib/cmake/' + base + '/' + base + 'ConfigVersion.cmake']
	if business != 'DataChannel' or system == 'windows':
		required.append(static)
	if business == 'DataChannel':
		required.append(datachannel_runtime_path(target))
	catalogs = []
	if business not in FEATURE_BACKEND_BUSINESSES:
		prefix = f'share/{base}/Resources/Localization/'
		filename = business.lower() + '.json'
		if repo is None:
			# Archived packages retain the catalogs they shipped. Current sources govern new packages.
			required.append(f'{prefix}en-US/{filename}')
			catalogs = [path for path in entries if path.startswith(prefix) and path.endswith('.json')]
		else:
			catalogs = [f'{prefix}{locale}/{filename}' for locale in load_locale_registry(repo)]
			required += catalogs
	if business == 'Boost':
		required += ['lib/veroscript/modules/' + ('' if system == 'windows' else 'lib')
					 + 'VeroScriptBoostRuntime' + ('.dll' if system == 'windows' else '.dylib' if system == 'macos' else '.so')]
	required += required_notices(business, meta)
	if meta['profile'] == 'native-script-sdk':
		required += ['include/' + base + '/' + base + 'Module.h',
					 'lib/cmake/' + base + '/' + base + 'BindingsTargets.cmake']
		dynamic = ('lib/veroscript/modules/' + ('' if system == 'windows' else 'lib')
				   + base + 'Module' + ('.dll' if system == 'windows' else '.dylib' if system == 'macos' else '.so'))
		required.append(dynamic)
	for path in required:
		if path not in entries or not entries[path][0]:
			raise ValueError('Missing feature module payload: ' + path)
	if requirements is not None:
		config = 'lib/cmake/' + base + '/' + base + 'Config.cmake'
		if (meta['profile'] != 'native-script-sdk' or
				feature_binding_contract(entries[config][0], business) != (meta['bindingCoreVersion'], meta['bindingCoreBuild'])):
			raise ValueError('Feature SDK Bindings differ from the recorded Core build: ' + business)
	for path in catalogs:
		try:
			catalog = json.loads(entries[path][0])
		except (ValueError, UnicodeError) as error:
			raise ValueError('Invalid feature module localization: ' + path) from error
		if not isinstance(catalog, dict) or not catalog or not all(isinstance(text, str) and text for text in catalog.values()):
			raise ValueError('Invalid feature module localization: ' + path)
	if business != 'Boost' and any('VeroScriptBoostRuntime' in path for path in entries):
		raise ValueError('Only Boost may distribute its runtime')
	if business != 'DataChannel' and datachannel_runtime_path(target) in entries:
		raise ValueError('Only DataChannel may distribute its runtime')
	if any('VeroScriptNetworkRuntime' in path for path in entries):
		raise ValueError('Obsolete Network runtime payload')
	for path, (data, _) in entries.items():
		if data.startswith((b'MZ', b'\x7fELF', b'\xcf\xfa\xed\xfe', b'\xfe\xed\xfa\xcf')):
			if native_identity(data[:4096]) != (system, architecture):
				raise ValueError('Feature module native target mismatch: ' + path)
	if system == 'windows':
		verify_windows_runtime(entries, (system, architecture))
	if repo is not None:
		source_root = repo / MODULE_SOURCES[business] / 'Resources/Localization'
		for source in source_root.rglob('*.json'):
			path = 'share/' + base + '/Resources/Localization/' + source.relative_to(source_root).as_posix()
			if path not in entries or entries[path][0] != source.read_bytes():
				raise ValueError('Stale feature module localization: ' + path)
		for header in (repo / MODULE_SOURCES[business] / 'Public').rglob('*'):
			if not header.is_file():
				continue
			path = 'include/' + base + '/' + header.relative_to(repo / MODULE_SOURCES[business] / 'Public').as_posix()
			# The data-only profile intentionally omits the registration header.
			if path.endswith(('Module.h', 'Providers.h', 'ProviderHost.h')) and meta['profile'] == 'native-data-sdk':
				continue
			if path not in entries or entries[path][0] != header.read_bytes():
				raise ValueError('Stale feature module public header: ' + path)
		hooks = {'Network': ('NetworkProvider.h', 'NetworkStream.h', 'NetworkDiagnostics.h', 'NetworkUpgrade.h'),
				 'Http': ('HttpClientHistory.h',), 'WebSocket': ('WebSocketProtocols.h',)}
		for filename in hooks.get(business, ()):
			source = repo / MODULE_SOURCES[business] / 'Internal' / filename
			path = 'include/' + base + '/Backend/' + filename
			if path not in entries or entries[path][0] != source.read_bytes():
				raise ValueError('Stale feature module provider contract: ' + path)
	return meta


def stage_module(repo, build, destination, business, target, versions, *, bindings=True, config='Release'):
	"""Install only the selected module component; never install an entire root build."""
	repo, build, destination = Path(repo).resolve(), Path(build).resolve(), Path(destination).resolve()
	if destination.exists() and any(destination.iterdir()):
		raise ValueError('Feature module staging requires an empty directory')
	settings = build_cache(build)
	expected_source = repo / ('Modules/Network/VeroScriptJson' if business == 'Json' else MODULE_SOURCES[business] if business in FEATURE_BACKEND_BUSINESSES else 'Modules/Network')
	allowed_sources = {repo, expected_source, repo / 'Modules/Network'}
	if business in {'Network', 'Http', 'WebSocket'}:
		allowed_sources.update(repo / MODULE_SOURCES[name] for name in FEATURE_BACKEND_BUSINESSES)
	if Path(settings['CMAKE_HOME_DIRECTORY']).resolve() not in allowed_sources:
		raise ValueError('Feature module build belongs to another source tree')
	binding_option = 'VEROSCRIPT_JSON_BUILD_BINDINGS' if business == 'Json' else 'VEROSCRIPT_NETWORK_BUILD_BINDINGS'
	if bindings and not enabled(settings.get(binding_option, 'OFF')):
		raise ValueError('Script SDK requested from a data-only build')
	if business in {'Http', 'WebSocket', 'P2P', 'DataChannel'} and not enabled(settings.get('VEROSCRIPT_BUILD_' + business.upper(), 'OFF')):
		if business != 'P2P' or not enabled(settings.get('VEROSCRIPT_BUILD_DATACHANNEL', 'OFF')):
			raise ValueError('Requested protocol is disabled in the build')
	cmake = settings.get('CMAKE_COMMAND', 'cmake')
	destination.mkdir(parents=True, exist_ok=True)
	for component in ['VeroScript' + business] + (['VeroScript' + business + 'Bindings'] if bindings else []):
		subprocess.run([cmake, '--install', str(build), '--config', config, '--component', component,
						'--prefix', str(destination)], check=True)
	package = 'VeroScript' + business
	version_file = destination / 'lib/cmake' / package / (package + 'ConfigVersion.cmake')
	configured_versions = re.findall(r'(?m)^set\(PACKAGE_VERSION "([^"\r\n]+)"\)', version_file.read_text(encoding='utf-8'))
	if configured_versions != [versions[business]]:
		raise ValueError('Installed feature SDK version differs from its release version: ' + business)
	# curl's own install/export is self-contained. Run only its subproject's
	# installer, which also works when curl was shared with the package manager.
	bundled_curl = enabled(settings.get('VEROSCRIPT_CURL_BUNDLED', 'OFF'))
	if business == 'Curl' and bundled_curl:
		curl_build = Path(settings.get('CURL_BINARY_DIR', ''))
		if not curl_build.is_absolute() or not (curl_build / 'cmake_install.cmake').is_file():
			raise ValueError('Bundled curl install tree is missing')
		subprocess.run([cmake, '--install', str(curl_build), '--config', config,
						'--prefix', str(destination)], check=True)
		# These curl helper files embed the original configure-time prefix.
		# The module SDK consumes curl through its relocatable CMake exports.
		for helper in ('bin/curl-config', 'lib/pkgconfig/libcurl.pc'):
			(destination / helper).unlink(missing_ok=True)
	normalize_curl_exports(destination)
	shutil.copy2(repo / 'LICENSE', destination / 'LICENSE')
	clean_functional_payload(destination)
	if target.startswith('linux-'):
		strip_linux_tree(destination, settings.get('CMAKE_OBJCOPY', 'objcopy'))
	elif target.startswith('macos-'):
		from veroscript_native_symbols import strip_macos_tree
		strip_macos_tree(destination, settings.get('CMAKE_STRIP', 'strip'))
	metadata = {'schemaVersion': 1, 'business': business, 'name': MODULE_PACKAGE_NAMES[business],
				'version': versions[business], 'target': target,
				'profile': 'native-script-sdk' if bindings else 'native-data-sdk',
				'dependencies': module_dependencies(business, versions, settings),
				'systemDependencies': ['CURL >= 8.13'] if business == 'Curl' and
					not bundled_curl else []}
	configured = build / f'veroscript-feature-{business}.json'
	if bindings:
		if not configured.is_file():
			raise ValueError('Missing configured Core contract for feature Bindings: ' + business)
		actual = json.loads(configured.read_text(encoding='utf-8'))
		if actual.get('version') != versions[business]:
			raise ValueError('Configured feature module version differs from its release version: ' + business)
		metadata['bindingCoreVersion'] = actual['coreVersion']
		metadata['bindingCoreNativeVersion'] = actual.get('coreNativeVersion', actual['coreVersion'])
		metadata['bindingCoreBuild'] = actual.get('coreBuild')
		metadata['requirements'] = actual['requirements']
		from veroscript_release import source_native_version
		verify_official_feature_core(metadata, source_native_version(repo))
	if business != 'Json':
		identity = build / ('veroscript-network-identity-' + config + '.txt')
		metadata['networkImplementationId'] = digest(identity)
	if business in FEATURE_BACKEND_BUSINESSES:
		metadata['backendServices'] = backend_services(business, settings)
	if business == 'Boost':
		metadata['nativeTls'] = enabled(settings.get('VEROSCRIPT_NETWORK_TLS', 'OFF'))
		metadata['websocketCompression'] = enabled(settings.get('VEROSCRIPT_BOOST_HAS_WEBSOCKET', 'OFF')) and enabled(settings.get('VEROSCRIPT_WEBSOCKET_COMPRESSION', 'OFF'))
		runtime = Path((build / ('veroscript-boost-runtime-' + config + '.txt')).read_text(encoding='utf-8').strip())
		metadata['boostRuntimeId'] = digest(runtime)
	static_ssl = enabled(settings.get('OPENSSL_USE_STATIC_LIBS', 'ON' if target.startswith('win-') else 'OFF'))
	if ((business == 'Boost' and enabled(settings.get('VEROSCRIPT_NETWORK_TLS', 'OFF')) and not static_ssl)
			or (business == 'Curl' and bundled_curl and not target.startswith('win-'))
			or (business == 'DataChannel' and not static_ssl)):
		metadata['systemDependencies'].append('OpenSSL >= 3.0')
	# This is an identity of the actual package payload, independent of the
	# compiler/build directory. The enclosing release also hashes the archive.
	metadata['payloadId'] = hashlib.sha256('\n'.join(
		path.relative_to(destination).as_posix() + ':' + digest(path)
		for path in sorted(destination.rglob('*')) if path.is_file()).encode('utf-8')).hexdigest()
	(destination / 'veroscript-module.json').write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
	entries = {path.relative_to(destination).as_posix(): (binary_prefix(path) if path.stat().st_size > 1024 * 1024
				else path.read_bytes(), path.stat().st_mode) for path in destination.rglob('*') if path.is_file()}
	verify_module_entries(entries, business, versions[business], target, repo)
	return metadata
