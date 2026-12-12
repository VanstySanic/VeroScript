# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Packaged desktop language distributions and ecosystem identity checks."""

import hashlib
import json
from pathlib import Path
import re
import tomllib
import xml.etree.ElementTree as ET

from veroscript_products import LANGUAGE_DISTRIBUTIONS, MOBILE_TARGETS, NATIVE_TARGETS, verify_functional_payload

VISUAL_BASIC_IDS = ('VeroScript.VisualBasic', *(
	'VeroScript.VisualBasic' + component for component in ('Frontend', 'BindGen', 'Transpiler', 'Aot', 'Tools')))
RUST_CRATES = ('veroscript', 'veroscript-sys', 'veroscript-rust-tools')
_NODE_TARGETS = {'windows': 'win32', 'linux': 'linux', 'macos': 'darwin'}
_NODE_ARCHITECTURES = {'x86': 'ia32', 'x64': 'x64', 'arm64': 'arm64'}
_INTEROP_NAMES = {'windows': 'VeroScriptInterop.dll', 'linux': 'libVeroScriptInterop.so',
	'macos': 'libVeroScriptInterop.dylib'}
_JAVA_JNI_NAMES = {'windows': 'VeroScriptJava.dll', 'linux': 'libVeroScriptJava.so',
	'macos': 'libVeroScriptJava.dylib'}
JAVA_SHARED_METADATA_KEYS = ('schemaVersion', 'version', 'sourceIdentity', 'interopAbi', 'bridgeAbi', 'jniContract')


def _properties(data: bytes) -> dict[str, str]:
	return dict(line.split('=', 1) for line in data.decode('utf-8').splitlines() if '=' in line)


def language_artifact(filename):
	"""Identify the registered business independently from the directory."""
	if filename.endswith('.tgz'):
		if filename.startswith('veroscript-typescript-'):
			return 'TypeScript'
		if filename.startswith('veroscript-'):
			return 'JavaScript'
	if filename.startswith('VeroScriptTypeScriptTools-'):
		return 'TypeScript'
	if filename.startswith(('VeroScriptLuaSDK-', 'VeroScriptLuaMobileSDK-')):
		return 'Lua'
	if filename.startswith('VeroScriptRustSDK-') or filename.endswith('.crate') and filename.startswith('veroscript-'):
		return 'Rust'
	if filename.startswith('VeroScript.VisualBasic') and filename.endswith(('.nupkg', '.snupkg')):
		return 'VisualBasic'
	if filename.startswith('veroscript-java-') and filename.endswith(('.jar', '.pom')):
		return 'Java'
	if filename.startswith('VeroScriptJavaTools-'):
		return 'Java'
	return None


def language_source(business, filename):
	return f'distributions/{business.lower()}/{filename}'


def host_artifacts(business, version, target):
	suffix = '.zip' if target.startswith('win-') else '.tar.gz'
	if business == 'JavaScript':
		return (f'veroscript-{version}-{target}.tgz',)
	if business == 'TypeScript':
		return (f'VeroScriptTypeScriptTools-{version}-{target}{suffix}',)
	if business == 'Lua':
		return (f'VeroScriptLuaSDK-{version}-{target}{suffix}',)
	if business == 'Java':
		return (f'veroscript-java-{version}-{target}.jar', f'VeroScriptJavaTools-{version}-{target}{suffix}')
	return ()


def portable_artifacts(business, version):
	if business == 'TypeScript':
		return (f'veroscript-typescript-{version}.tgz',)
	if business == 'Rust':
		return (f'VeroScriptRustSDK-{version}-any.zip', *(f'{name}-{version}.crate' for name in RUST_CRATES))
	if business == 'VisualBasic':
		return tuple(f'{name}.{version}.{suffix}' for name in VISUAL_BASIC_IDS for suffix in ('nupkg', 'snupkg'))
	if business == 'Java':
		return (
			f'veroscript-java-{version}.jar', f'veroscript-java-{version}.pom',
			f'veroscript-java-tools-{version}.jar', f'veroscript-java-tools-{version}.pom',
		)
	return ()


def typescript_target_downloads(version, target):
	return {
		'TypeScript': (*portable_artifacts('TypeScript', version), *host_artifacts('TypeScript', version, target)),
		'JavaScript': host_artifacts('JavaScript', version, target),
	}


def language_support(filename, business, version):
	if business in ('JavaScript', 'TypeScript') and filename == f'veroscript-react-native-{version}.tgz':
		return tuple(sorted(MOBILE_TARGETS))
	if business == 'Lua':
		for target in MOBILE_TARGETS:
			if filename == f'VeroScriptLuaMobileSDK-{version}-{target}.zip':
				return (target,)
	if filename in portable_artifacts(business, version):
		if business == 'Java':
			return ()
		if business in ('Rust', 'VisualBasic'):
			return tuple(sorted((*NATIVE_TARGETS, *MOBILE_TARGETS)))
		return tuple(sorted(NATIVE_TARGETS))
	for target in NATIVE_TARGETS:
		if filename in host_artifacts(business, version, target):
			return (target,)
	raise ValueError('Invalid language distribution filename/version: ' + filename)


def visualbasic_package_targets(path: Path, entries: dict | None = None) -> tuple[str, ...]:
	"""Derive supported desktop/mobile targets strictly from the package's actual TFMs."""
	from veroscript_release import archive_entries
	if entries is None:
		entries = archive_entries(path, max_entry_bytes=128 * 1024)
	nuspecs = [data for name, (data, _) in entries.items() if name.endswith('.nuspec') and '/' not in name]
	if len(nuspecs) != 1:
		raise ValueError('Expected exactly one Visual Basic NuGet metadata document: ' + path.name)
	meta = ET.fromstring(nuspecs[0])
	values = {node.tag.split('}')[-1]: node.text for node in meta.iter()}
	if (values.get('id') or '').endswith('.VisualBasicTools'):
		return tuple(sorted(NATIVE_TARGETS))
	frameworks = {name.split('/')[1] for name in entries if name.startswith('lib/') and len(name.split('/')) > 2}
	if not frameworks:
		frameworks = {node.get('targetFramework', '') for node in meta.iter()
			if node.tag.split('}')[-1] == 'group' and node.get('targetFramework')}
	targets = set(NATIVE_TARGETS) if any('android' not in fw and 'ios' not in fw for fw in frameworks) else set()
	for mobile in ('android', 'ios'):
		if any(mobile in fw for fw in frameworks):
			targets.add(mobile)
	if not targets:
		raise ValueError('Visual Basic NuGet package has no declared supported framework: ' + path.name)
	return tuple(sorted(targets))


def interop_member(filename, business, version):
	if business not in ('JavaScript', 'Lua', 'Java'):
		return None
	if business == 'JavaScript' and filename == f'veroscript-react-native-{version}.tgz':
		return None
	if business == 'Lua' and filename.startswith('VeroScriptLuaMobileSDK-'):
		return None
	if business == 'Java':
		support = language_support(filename, business, version)
		if len(support) == 1 and filename.endswith('.jar'):
			target = support[0]
			library = _INTEROP_NAMES[NATIVE_TARGETS[target][0]]
			return f'org/veroscript/natives/{target}/{library}'
		return None
	target, = language_support(filename, business, version)
	if target not in NATIVE_TARGETS:
		return None
	library = _INTEROP_NAMES[NATIVE_TARGETS[target][0]]
	if business == 'JavaScript':
		return f'package/{library}'
	return f'{filename.removesuffix(".zip").removesuffix(".tar.gz")}/lib/lua/5.4/{library}'


def verify_language_artifact(path, business, version, *, repo=None):
	from veroscript_release import archive_entries, native_identity
	if business in ('JavaScript', 'TypeScript') and path.name == f'veroscript-react-native-{version}.tgz':
		from veroscript_mobile_release import verify_react_native_mobile_package
		verify_react_native_mobile_package(path, version)
		return language_support(path.name, business, version)
	if language_artifact(path.name) != business:
		raise ValueError('Language artifact is in the wrong business: ' + path.name)
	support = language_support(path.name, business, version)
	target = support[0] if len(support) == 1 else None
	identity = NATIVE_TARGETS.get(target) if target else None
	if business == 'Lua' and target in MOBILE_TARGETS:
		from veroscript_mobile_release import verify_lua_mobile_sdk
		verify_lua_mobile_sdk(path, target, version)
		return support
	if business == 'Java' and path.suffix == '.pom':
		document = ET.fromstring(path.read_bytes())
		def text(tag):
			node = next((item for item in document if item.tag.split('}')[-1] == tag), None)
			return node.text if node is not None else None
		expected_artifact = 'veroscript-java-tools' if path.name.startswith('veroscript-java-tools-') else 'veroscript-java'
		licenses = [node.text for node in document.iter() if node.tag.split('}')[-1] == 'name']
		if text('groupId') != 'org.veroscript' or text('artifactId') != expected_artifact or text('version') != version or 'MIT' not in licenses:
			raise ValueError('Invalid Java Maven POM metadata: ' + path.name)
		if expected_artifact == 'veroscript-java-tools':
			deps = [node for node in document.iter() if node.tag.split('}')[-1] == 'dependency']
			if not any(
				any(c.tag.split('}')[-1] == 'artifactId' and c.text == 'veroscript-java' for c in dep)
				and any(c.tag.split('}')[-1] == 'version' and c.text == version for c in dep)
				for dep in deps
			):
				raise ValueError('Java tools POM requires the exact matching veroscript-java version: ' + path.name)
		return support
	entries = archive_entries(path, max_entry_bytes=128 * 1024)
	if not entries:
		raise ValueError('Empty language distribution: ' + path.name)
	blocked = {'.git', '.tmp', '__pycache__', 'node_modules', '.pytest_cache', '.venv'}
	if any(blocked.intersection(name.split('/')) for name in entries):
		raise ValueError('Temporary content in language distribution: ' + path.name)

	def require(*members):
		for member in members:
			if member not in entries or not entries[member][0]:
				raise ValueError(f'Missing language package member {member}: {path.name}')

	def rooted(prefix):
		if any(not member.startswith(prefix) for member in entries):
			raise ValueError('Unexpected language package root: ' + path.name)

	def native(member):
		require(member)
		if native_identity(entries[member][0]) != identity:
			raise ValueError(f'Native language package member targets a different host: {member}')

	def license_file(member):
		require(member)
		if repo is not None:
			from veroscript_paths import module_root
			root_license = (module_root(repo) / 'LICENSE').read_text(encoding='utf-8-sig').strip()
			if entries[member][0].decode('utf-8-sig').replace('\r\n', '\n').strip() != root_license:
				raise ValueError('Language release has a stale license: ' + path.name)

	if path.name.endswith('.tgz'):
		prefix = 'package/'
		rooted(prefix)
		license_file(prefix + 'LICENSE')
		require(prefix + 'package.json')
		meta = json.loads(entries[prefix + 'package.json'][0])
		expected_name = 'veroscript' if business == 'JavaScript' else 'veroscript-typescript'
		if meta.get('name') != expected_name or meta.get('version') != version or meta.get('private') is True or meta.get('license') != 'MIT':
			raise ValueError('Invalid npm release metadata: ' + path.name)
		for field in ('main', 'types'):
			member = meta[field].removeprefix('./')
			require(prefix + member)
		for member in meta.get('bin', {}).values():
			require(prefix + member.removeprefix('./'))
		if business == 'JavaScript':
			os_name, arch = identity
			if meta.get('os') != [_NODE_TARGETS[os_name]] or meta.get('cpu') != [_NODE_ARCHITECTURES[arch]]:
				raise ValueError('Native npm artifact has incorrect Node platform metadata')
			native(prefix + 'veroscript.node')
			native(interop_member(path.name, business, version))
			native(prefix + ('veroscript-js-aot.exe' if os_name == 'windows' else 'veroscript-js-aot'))
			require(prefix + 'stdlib/concurrent.vs', prefix + 'localization/en-US/runtime.json')
		elif (meta.get('os') or meta.get('cpu') or meta.get('peerDependencies', {}).get('veroscript') != version
				or not re.fullmatch(r'[0-9]+(?:\.[0-9]+){2}', meta.get('dependencies', {}).get('typescript', ''))):
			raise ValueError('Portable TypeScript npm artifact has invalid dependency or host metadata')
	elif business == 'VisualBasic':
		nuspecs = [data for name, (data, _) in entries.items() if name.endswith('.nuspec') and '/' not in name]
		if len(nuspecs) != 1:
			raise ValueError('Expected exactly one Visual Basic NuGet metadata document')
		meta = ET.fromstring(nuspecs[0])
		values = {node.tag.split('}')[-1]: node.text for node in meta.iter()}
		if path.name != f"{values.get('id')}.{values.get('version')}{path.suffix}" or values.get('version') != version:
			raise ValueError('Visual Basic NuGet package identity differs from its filename')
		if path.suffix == '.snupkg':
			if not any(name.endswith('.pdb') for name in entries):
				raise ValueError('Missing Visual Basic NuGet debug symbols')
		else:
			license_file('LICENSE')
			if values['id'].endswith('.VisualBasicTools'):
				tool_root = 'tools/net8.0/any/'
				settings = tool_root + 'DotnetToolSettings.xml'
				require(settings, tool_root + 'licenses/Roslyn-LICENSE.txt',
					tool_root + 'licenses/Roslyn-ThirdPartyNotices.rtf')
				command = ET.fromstring(entries[settings][0]).find('./Commands/Command')
				if command is None or command.get('Name') != 'vs-vb' or command.get('Runner') != 'dotnet':
					raise ValueError('Invalid Visual Basic .NET tool entry point')
				require(tool_root + command.get('EntryPoint', ''))
			else:
				expected = {'VeroScript.VisualBasic': 'VeroScript.CSharp',
					'VeroScript.VisualBasicFrontend': 'VeroScript.CSharpFrontend',
					'VeroScript.VisualBasicBindGen': 'VeroScript.CSharpBindGen'}.get(values['id'])
				groups = [node for node in meta.iter() if node.tag.split('}')[-1] == 'group']
				group_frameworks = [group.get('targetFramework') for group in groups]
				if len(group_frameworks) != len(set(group_frameworks)):
					raise ValueError('Duplicate Visual Basic NuGet framework metadata')
				actual_frameworks = set(group_frameworks)
				desktop_frameworks = {'net8.0', 'net9.0'}
				extra_frameworks = actual_frameworks - desktop_frameworks
				android_frameworks = {fw for fw in extra_frameworks if isinstance(fw, str) and re.fullmatch(r'net10\.0-android(?:\d+(?:\.\d+)*)?', fw)}
				ios_frameworks = {fw for fw in extra_frameworks if isinstance(fw, str) and re.fullmatch(r'net10\.0-ios(?:\d+(?:\.\d+)*)?', fw)}
				valid_mobile_combo = (values['id'] == 'VeroScript.VisualBasic'
					and len(android_frameworks) == 1 and len(ios_frameworks) == 1
					and extra_frameworks == (android_frameworks | ios_frameworks))
				if not desktop_frameworks.issubset(actual_frameworks) or (extra_frameworks and not valid_mobile_combo):
					raise ValueError('Missing Visual Basic NuGet framework metadata')
				for group in groups:
					framework = group.get('targetFramework')
					if not any(name.startswith(f'lib/{framework}/') and name.endswith('.dll') for name in entries):
						raise ValueError('Missing Visual Basic NuGet framework assembly: ' + framework)
					pins = {node.get('id'): node.get('version') for node in group
						if (node.get('id') or '').startswith('VeroScript.CSharp')}
					if expected is not None and pins != {expected: f'[{version}]'}:
						raise ValueError('Visual Basic NuGet requires the exact matching C# SDK')
		return visualbasic_package_targets(path, entries)
	elif business == 'Java' and path.suffix == '.jar':
		license_file('META-INF/LICENSE')
		if target is not None:
			prefix = f'org/veroscript/natives/{target}/'
			require(prefix + 'native.properties', prefix + 'manifest.txt')
			meta = _properties(entries[prefix + 'native.properties'][0])
			if (meta.get('version') != version or meta.get('target') != target or meta.get('schemaVersion') != '1'
					or meta.get('bridgeAbi') != '1'
					or any(not (meta.get(key) or '').strip() for key in ('sourceIdentity', 'interopAbi', 'jniContract'))):
				raise ValueError('Invalid Java native classifier metadata: ' + path.name)
			native(prefix + _JAVA_JNI_NAMES[identity[0]])
			native(interop_member(path.name, business, version))
		elif path.name == f'veroscript-java-{version}.jar':
			require('META-INF/veroscript/sdk.properties', 'META-INF/veroscript/build.properties',
				'org/veroscript/VeroScriptRuntime.class', 'org/veroscript/assets/manifest.txt',
				'org/veroscript/assets/stdlib/concurrent.vs', 'org/veroscript/assets/localization/en-US/runtime.json')
			meta = _properties(entries['META-INF/veroscript/sdk.properties'][0])
			if (meta.get('version') != version or meta.get('schemaVersion') != '1' or meta.get('bridgeAbi') != '1'
					or any(not (meta.get(key) or '').strip() for key in ('sourceIdentity', 'interopAbi', 'jniContract'))):
				raise ValueError('Invalid Java SDK JAR metadata: ' + path.name)
		elif path.name == f'veroscript-java-tools-{version}.jar':
			require('org/veroscript/tools/JavaTools.class', 'org/veroscript/frontend/JavaFrontend.class',
				'org/veroscript/bindgen/JavaBindGen.class', 'org/veroscript/transpiler/JavaTranspiler.class')
		else:
			raise ValueError('Unknown Java JAR artifact: ' + path.name)
	elif path.suffix == '.crate':
		prefix = path.name.removesuffix('.crate') + '/'
		rooted(prefix)
		require(prefix + 'Cargo.toml')
		license_file(prefix + 'LICENSE')
		package = tomllib.loads(entries[prefix + 'Cargo.toml'][0].decode('utf-8'))['package']
		if path.name != f"{package['name']}-{package['version']}.crate" or package.get('license') != 'MIT':
			raise ValueError('Invalid Cargo package ecosystem metadata')
		crate_name = package['name']
		required_sources = {
			'veroscript': ('src/lib.rs',),
			'veroscript-sys': ('src/lib.rs', 'build.rs'),
			'veroscript-rust-tools': ('src/lib.rs', 'src/main.rs'),
		}.get(crate_name)
		if required_sources is not None:
			require(*(prefix + member for member in required_sources))
		elif not any(name.startswith(prefix + 'src/') and name.endswith('.rs') and entries[name][0] for name in entries):
			raise ValueError('Rust crate is missing source files: ' + path.name)
	else:
		prefix = path.name.removesuffix('.tar.gz').removesuffix('.zip') + '/'
		rooted(prefix)
		if business == 'TypeScript':
			license_file(prefix + 'LICENSE')
			tool = prefix + ('bin/VeroScriptTypeScriptAot.exe' if identity[0] == 'windows' else 'bin/VeroScriptTypeScriptAot')
			native(tool)
			if identity[0] != 'windows' and not entries[tool][1] & 0o111:
				raise ValueError('TypeScript AOT tool is not executable: ' + path.name)
		elif business == 'Lua':
			native(prefix + 'lib/lua/5.4/veroscript' + ('.dll' if identity[0] == 'windows' else '.so'))
			native(interop_member(path.name, business, version))
			license_file(prefix + 'lib/lua/5.4/LICENSE')
			require(prefix + 'share/lua/5.4/vs-lua.lua', prefix + 'share/lua/5.4/VeroScriptLuaAot.cmake',
				prefix + 'lib/lua/5.4/stdlib/concurrent.vs', prefix + 'lib/lua/5.4/localization/en-US/runtime.json')
			if identity[0] == 'windows':
				native(prefix + 'bin/VeroScriptLuaInterpreter.exe')
				native(prefix + 'bin/lua54.dll')
		elif business == 'Rust':
			require(*(prefix + member for member in ('Cargo.toml', 'Cargo.lock', '.cargo/config.toml',
				'VeroScriptRust/Cargo.toml', 'VeroScriptRustSys/Cargo.toml', 'VeroScriptRustTools/Cargo.toml')))
			for project in ('VeroScriptRust', 'VeroScriptRustSys', 'VeroScriptRustTools'):
				license_file(f'{prefix}{project}/LICENSE')
			if not any(member.startswith(prefix + 'vendor/') for member in entries):
				raise ValueError('The Rust SDK is missing its locked vendored dependencies')
		elif business == 'Java':
			license_file(prefix + 'LICENSE')
			tool = prefix + ('bin/VeroScriptJavaAotGenerate.exe' if identity[0] == 'windows' else 'bin/VeroScriptJavaAotGenerate')
			native(tool)
			if identity[0] != 'windows' and not entries[tool][1] & 0o111:
				raise ValueError('Java AOT tool is not executable: ' + path.name)
		else:
			raise ValueError('Unknown language distribution archive: ' + path.name)
	return support


def verify_java_bundle(paths, version) -> tuple[str, ...]:
	"""Validate Java common + JNI classifier metadata consistency and matching native AOT tool archives."""
	from veroscript_release import archive_entries
	by_name = {Path(path).name: Path(path) for path in paths}
	common_name = f'veroscript-java-{version}.jar'
	if common_name not in by_name:
		raise ValueError('Missing Java common SDK JAR: ' + common_name)
	common_entries = archive_entries(by_name[common_name], max_entry_bytes=128 * 1024)
	if 'META-INF/veroscript/sdk.properties' not in common_entries:
		raise ValueError('Missing Java common sdk.properties: ' + common_name)
	common_meta = _properties(common_entries['META-INF/veroscript/sdk.properties'][0])
	classifier_targets = set()
	aot_targets = set()
	for target in NATIVE_TARGETS:
		jar_name = f'veroscript-java-{version}-{target}.jar'
		suffix = '.zip' if target.startswith('win-') else '.tar.gz'
		aot_name = f'VeroScriptJavaTools-{version}-{target}{suffix}'
		if jar_name in by_name:
			classifier_targets.add(target)
			entries = archive_entries(by_name[jar_name], max_entry_bytes=128 * 1024)
			prop_path = f'org/veroscript/natives/{target}/native.properties'
			if prop_path not in entries:
				raise ValueError('Missing Java native classifier metadata: ' + jar_name)
			native_meta = _properties(entries[prop_path][0])
			for key in JAVA_SHARED_METADATA_KEYS:
				expected = (common_meta.get(key) or '').strip()
				actual = (native_meta.get(key) or '').strip()
				if not expected or actual != expected:
					raise ValueError(f'Java common and {target} classifier JARs disagree on {key}')
		if aot_name in by_name:
			aot_targets.add(target)
	if not classifier_targets:
		raise ValueError('Missing a qualified native host download for Java')
	if classifier_targets != aot_targets:
		missing_aot = sorted(classifier_targets - aot_targets)
		missing_jni = sorted(aot_targets - classifier_targets)
		raise ValueError(
			f'Java native JNI classifiers and AOT tool archives must match per target '
			f'(missing AOT: {missing_aot}, missing JNI: {missing_jni})'
		)
	return tuple(sorted(classifier_targets))


def verify_language_inventory(business, version, filenames, *, scope='any'):
	names = set(filenames)
	if business not in LANGUAGE_DISTRIBUTIONS:
		raise ValueError('Missing ecosystem downloads for ' + business)
	if scope in MOBILE_TARGETS:
		from veroscript_mobile_release import artifact_names, optional_artifact_names
		expected = set(artifact_names(business, scope, version))
		allowed = expected | set(optional_artifact_names(business, scope, version))
		if not expected.issubset(names) or not names.issubset(allowed):
			raise ValueError(f'Invalid mobile ecosystem downloads for {business} ({scope})')
		return
	portable = set(portable_artifacts(business, version))
	for name in names:
		language_support(name, business, version)
	if not portable.issubset(names):
		raise ValueError('Missing ecosystem downloads for ' + business)
	if business == 'Java':
		classifier_targets = {t for t in NATIVE_TARGETS if f'veroscript-java-{version}-{t}.jar' in names}
		aot_targets = {t for t in NATIVE_TARGETS
			if f'VeroScriptJavaTools-{version}-{t}{".zip" if t.startswith("win-") else ".tar.gz"}' in names}
		if not classifier_targets:
			raise ValueError('Missing a qualified native host download for Java')
		if classifier_targets != aot_targets:
			raise ValueError('Java requires both native JNI classifier JAR and native AOT tool archive for each target')
		return
	if business in ('JavaScript', 'Lua', 'TypeScript') and not names - portable:
		raise ValueError('Missing a qualified native host download for ' + business)


def verify_bound_interop(package, business, version, collection, *, interop_root=None):
	"""Compare the bundled loader image with the same target's published SDK."""
	from veroscript_release import open_archive_member, digest
	member = interop_member(package.name, business, version)
	if member is None:
		return
	target, = language_support(package.name, business, version)
	base = interop_root if interop_root is not None else collection / 'Interop' / target / version
	manifest = json.loads((base / 'release-manifest.json').read_text(encoding='utf-8'))
	items = [item for item in manifest['artifacts'] if item['role'] == 'sdks']
	if len(items) != 1 or manifest.get('target') != target or manifest.get('version') != version:
		raise ValueError('Missing the published Interop SDK for ' + target)
	sdk = base / items[0]['path']
	if digest(sdk) != items[0]['sha256']:
		raise ValueError('Published Interop SDK differs from its manifest')
	stem = sdk.name.removesuffix('.zip').removesuffix('.tar.gz')
	directory = 'bin' if target.startswith('win-') else 'lib'
	with open_archive_member(package, member) as bundled, open_archive_member(
			sdk, f'{stem}/{directory}/{Path(member).name}') as official:
		if hashlib.file_digest(bundled, 'sha256').digest() != hashlib.file_digest(official, 'sha256').digest():
			raise ValueError('Language package does not use the matching published Interop SDK: ' + package.name)
