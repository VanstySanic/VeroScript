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
		if business in ('Rust', 'VisualBasic'):
			return tuple(sorted((*NATIVE_TARGETS, *MOBILE_TARGETS)))
		return tuple(sorted(NATIVE_TARGETS))
	for target in NATIVE_TARGETS:
		if filename in host_artifacts(business, version, target):
			return (target,)
	raise ValueError('Invalid language distribution filename/version: ' + filename)


def interop_member(filename, business, version):
	if business not in ('JavaScript', 'Lua', 'Java'):
		return None
	if business == 'Java':
		support = language_support(filename, business, version)
		if len(support) == 1 and filename.endswith('.jar'):
			target = support[0]
			library = _INTEROP_NAMES[NATIVE_TARGETS[target][0]]
			return f'org/veroscript/natives/{target}/{library}'
		return None
	target, = language_support(filename, business, version)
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
		entries = archive_entries(path, max_entry_bytes=128 * 1024)
		if not entries:
			raise ValueError('Empty mobile Lua distribution: ' + path.name)
		blocked = {'.git', '.tmp', '__pycache__', 'node_modules', '.pytest_cache', '.venv'}
		if any(blocked.intersection(name.split('/')) for name in entries):
			raise ValueError('Temporary content in mobile Lua distribution: ' + path.name)
		verify_functional_payload(entries)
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
				frameworks = {'net8.0', 'net9.0'}
				if {group.get('targetFramework') for group in groups} != frameworks or len(groups) != len(frameworks):
					raise ValueError('Missing Visual Basic NuGet framework metadata')
				for group in groups:
					framework = group.get('targetFramework')
					if not any(name.startswith(f'lib/{framework}/') and name.endswith('.dll') for name in entries):
						raise ValueError('Missing Visual Basic NuGet framework assembly: ' + framework)
					pins = {node.get('id'): node.get('version') for node in group
						if (node.get('id') or '').startswith('VeroScript.CSharp')}
					if expected is not None and pins != {expected: f'[{version}]'}:
						raise ValueError('Visual Basic NuGet requires the exact matching C# SDK')
	elif business == 'Java' and path.suffix == '.jar':
		license_file('META-INF/LICENSE')
		if target is not None:
			prefix = f'org/veroscript/natives/{target}/'
			require(prefix + 'native.properties', prefix + 'manifest.txt')
			meta = _properties(entries[prefix + 'native.properties'][0])
			if meta.get('version') != version or meta.get('target') != target or meta.get('schemaVersion') != '1':
				raise ValueError('Invalid Java native classifier metadata: ' + path.name)
			native(prefix + _JAVA_JNI_NAMES[identity[0]])
			native(interop_member(path.name, business, version))
		elif path.name == f'veroscript-java-{version}.jar':
			require('META-INF/veroscript/sdk.properties', 'META-INF/veroscript/build.properties',
				'org/veroscript/VeroScriptRuntime.class', 'org/veroscript/assets/manifest.txt',
				'org/veroscript/assets/stdlib/concurrent.vs', 'org/veroscript/assets/localization/en-US/runtime.json')
			meta = _properties(entries['META-INF/veroscript/sdk.properties'][0])
			if meta.get('version') != version or meta.get('schemaVersion') != '1' or meta.get('bridgeAbi') != '1':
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


def verify_language_inventory(business, version, filenames):
	names = set(filenames)
	portable = set(portable_artifacts(business, version))
	for name in names:
		language_support(name, business, version)
	if business not in LANGUAGE_DISTRIBUTIONS or not portable.issubset(names):
		raise ValueError('Missing ecosystem downloads for ' + business)
	if business in ('JavaScript', 'Lua', 'TypeScript', 'Java') and not names - portable:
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
