# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build and audit IDE distributions using their owned, pinned toolchains."""
from __future__ import annotations
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import xml.etree.ElementTree as ET

from veroscript_locale_registry import REGISTRY, read_locale_registry
from veroscript_paths import module_root
from veroscript_release import archive_entries, digest, scratch_directory
from veroscript_products import IDE_PRODUCTS, check_product_inventory
from veroscript_vscode_locales import verify_vscode_localization

IDE_ARTIFACTS = {name: (info['artifact'], '.vsix' if info['family'] == 'vscode' else '.zip')
				 for name, info in IDE_PRODUCTS.items()}
IDE_MODULES = {name: info['source'] for name, info in IDE_PRODUCTS.items()}


def ide_build_selection(businesses):
	selected = set(businesses)
	if not selected or not selected.issubset(IDE_PRODUCTS):
		raise ValueError('Select registered IDE businesses')
	for business in tuple(selected):
		if 'base' in IDE_PRODUCTS[business]:
			selected.add(IDE_PRODUCTS[business]['base'])
	return [business for business in IDE_PRODUCTS if business in selected]


def verify_ide_dependencies(dependencies, selected, versions, identities, *, allow_historical=False):
	"""Bind GUI acceptance to the exact base artifact used by its tests."""
	from veroscript_release import version
	addons = {name for name in selected if IDE_PRODUCTS.get(name, {}).get('base')}
	if not isinstance(dependencies, dict) or set(dependencies) != addons:
		raise ValueError('GUI IDE releases require their verified base dependencies')
	for addon in addons:
		base = IDE_PRODUCTS[addon]['base']
		pins = dependencies[addon]
		if not isinstance(pins, dict) or set(pins) != {base}:
			raise ValueError('Invalid GUI IDE base dependency: ' + addon)
		pin = pins[base]
		if (not isinstance(pin, dict) or set(pin) != {'version', 'buildId'}
				or not isinstance(pin.get('version'), str) or not isinstance(pin.get('buildId'), str)
				or not re.fullmatch(r'[0-9a-f]{64}', pin['buildId'])):
			raise ValueError('Invalid GUI IDE base dependency identity: ' + addon)
		version(pin['version'])
		if base in selected:
			if allow_historical and pin['version'] != versions[base]:
				continue  # Collection validation has checked the retained pinned base.
			if pin != {'version': versions[base], 'buildId': identities.get(base)}:
				raise ValueError('GUI IDE base dependency version/build mismatch: ' + addon + '/' + base)


def _verify_payload_name(name: str):
	forbidden = {'node_modules', 'private', '.gradle', '.idea', 'out', 'build', '__pycache__'}
	lowered = name.casefold()
	if (forbidden.intersection(Path(lowered).parts)
			or lowered.endswith(('.map', '.pdb', '.exe', '.dll', '.dylib', '.pyd', '.lib', '.a'))
			or re.search(r'\.so(?:\.\d+)*$', lowered)):
		raise ValueError('IDE archive contains build inputs, caches or native payloads')


def _jar_entries(data: bytes):
	"""Apply the outer archive's path/link/CRC gates to nested plugin JARs."""
	import zipfile
	from veroscript_release import safe_member
	entries, seen = {}, set()
	with zipfile.ZipFile(io.BytesIO(data)) as jar:
		for item in jar.infolist():
			name = safe_member(item.filename.rstrip('/'))
			if name in seen:
				raise ValueError('Duplicate nested plugin JAR entry')
			seen.add(name)
			if stat.S_ISLNK(item.external_attr >> 16):
				raise ValueError(f'ZIP link is not supported: {name}')
			_verify_payload_name(name)
			if not item.is_dir():
				entries[name] = jar.read(item)  # Reading to EOF validates the CRC.
	return entries


def check_ide_sources(repo: Path, versions: dict, businesses):
	check_product_inventory(repo)
	for business in ide_build_selection(businesses) if businesses else ():
		product = IDE_PRODUCTS[business]
		source = module_root(repo) / IDE_MODULES[business]
		if product['family'] == 'vscode':
			package = json.loads((source / 'package.json').read_text(encoding='utf-8'))
			lock = json.loads((source / 'package-lock.json').read_text(encoding='utf-8'))
			if any(value != versions[business] for value in
				   (package['version'], lock.get('version'), lock.get('packages', {}).get('', {}).get('version'))):
				raise ValueError('Align VS Code package.json/package-lock.json with ReleaseVersions before packaging')
			if product.get('base') and IDE_PRODUCTS[product['base']]['id'] not in package.get('extensionDependencies', []):
				raise ValueError('GUI VS Code package must declare its base extension dependency')
		else:
			properties = (source / 'gradle.properties').read_text(encoding='utf-8')
			if not re.search(r'^pluginVersion=' + re.escape(versions[business]) + r'\s*$', properties, re.MULTILINE):
				raise ValueError('Align JetBrains gradle.properties with ReleaseVersions before packaging')
			if product.get('base'):
				base_source = module_root(repo) / IDE_MODULES[product['base']]
				base_properties = (base_source / 'gradle.properties').read_text(encoding='utf-8')
				platform = re.findall(r'^platformVersion=(\S+)\s*$', properties, re.MULTILINE)
				if not platform or platform != re.findall(r'^platformVersion=(\S+)\s*$', base_properties, re.MULTILINE):
					raise ValueError('Base and GUI JetBrains plugins require the same IntelliJ Platform SDK')
				descriptor = ET.parse(source / 'Resources/META-INF/plugin.xml').getroot()
				if IDE_PRODUCTS[product['base']]['id'] not in [node.text for node in descriptor.findall('depends')]:
					raise ValueError('GUI JetBrains source must declare its base plugin dependency')


def _jetbrains_build_number(value):
	if not isinstance(value, str) or not re.fullmatch(r'[1-9][0-9]{2,3}(?:\.[0-9]+)+', value):
		raise ValueError(f'Expected a full JetBrains build number: {value!r}')
	return tuple(int(part) for part in value.split('.'))


def _portable_jetbrains_range(document, jar):
	"""Validate the load boundary in the actual plugin JAR."""
	rider = [node for node in document.findall('depends') if (node.text or '').strip() == 'com.intellij.modules.rider']
	if not any(node.get('optional') == 'true' for node in rider):
		return None
	if len(rider) != 1:
		raise ValueError('JetBrains Rider integration must have one optional dependency')
	config = rider[0].get('config-file', '')
	member = 'META-INF/' + config
	if (not re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9_.-]*\.xml', config) or config.casefold() == 'plugin.xml'
			or member not in jar or sum(name.casefold() == member.casefold() for name in jar) != 1
			or ET.fromstring(jar[member]).tag != 'idea-plugin'):
		raise ValueError('Missing or invalid optional JetBrains Rider descriptor')
	for extensions in document.findall('extensions'):
		namespace = extensions.get('defaultExtensionNs', '')
		if namespace == 'rider' or namespace.startswith('rider.') or any(child.tag.startswith('rider.') for child in extensions):
			raise ValueError('Rider extensions must live in the optional descriptor')
	idea = document.find('idea-version')
	if idea is None:
		raise ValueError('Missing portable JetBrains build range')
	start = _jetbrains_build_number(idea.get('since-build'))
	end = idea.get('until-build')
	strict_end = idea.get('strict-until-build')
	if end is None:
		if start[0] < 253:
			raise ValueError('Portable JetBrains builds before 253 require until-build')
		end = strict_end
	elif strict_end is not None and strict_end != end:
		raise ValueError('Conflicting portable JetBrains build limits')
	if end is None:
		raise ValueError('Missing portable JetBrains build limit')
	if re.fullmatch(r'[1-9][0-9]{2,3}\.\*', end):
		upper = (int(end[:-2]), float('inf'))
	else:
		upper = _jetbrains_build_number(end)
	if upper < start:
		raise ValueError('Invalid portable JetBrains build range')
	if start[0] <= 261:
		for name, data in jar.items():
			if name.endswith('.class') and (len(data) < 8 or data[:4] != b'\xca\xfe\xba\xbe'
					or int.from_bytes(data[6:8], 'big') > 65 or data[4:6] == b'\xff\xff'):
				raise ValueError('Class file does not target Java 21: ' + name)
	return start, upper


def verify_ide_artifact(path: Path, business: str, release_version: str, repo: Path | None = None, *, functional_only=False):
	prefix, suffix = IDE_ARTIFACTS[business]
	if path.name != f'{prefix}-{release_version}{suffix}':
		raise ValueError('IDE artifact filename/version mismatch')
	entries = archive_entries(path)
	if functional_only or repo:
		from veroscript_products import verify_functional_payload
		# VS Code renders this exact root README as its extension Details page.
		verify_functional_payload(name for name in entries
			if not (IDE_PRODUCTS[business]['family'] == 'vscode' and name == 'extension/readme.md'))
	for name in entries:
		_verify_payload_name(name)
	module = module_root(repo) if repo else None
	source = module / IDE_MODULES[business] if module else None
	license_text = (repo / 'LICENSE').read_bytes() if repo else None

	def require(name):
		if name not in entries or not entries[name][0].strip():
			raise ValueError(f'Missing/empty IDE payload: {name}')
		return entries[name][0]

	def same(left, right):
		return left.replace(b'\r\n', b'\n').strip() == right.replace(b'\r\n', b'\n').strip()

	product = IDE_PRODUCTS[business]
	if product['family'] == 'vscode':
		for name in ('extension.vsixmanifest', '[Content_Types].xml', 'extension/dist/extension.cjs',
					 'extension/readme.md', 'extension/LICENSE.txt', 'extension/THIRD-PARTY-NOTICES.txt'):
			require(name)
		package = json.loads(require('extension/package.json'))
		if (package.get('version') != release_version or package.get('name') != product['package']
				or f"{package.get('publisher')}.{package.get('name')}" != product['id']
				or package.get('main') != './dist/extension.cjs'):
			raise ValueError('VS Code package identity mismatch')
		if product.get('base') and IDE_PRODUCTS[product['base']]['id'] not in package.get('extensionDependencies', []):
			raise ValueError('GUI VS Code package is missing its base extension dependency')
		if package.get('icon'):
			from veroscript_release import safe_member
			icon = require('extension/' + safe_member(package['icon']))
			if source:
				from veroscript_icons import source_icon_files
				official = source_icon_files(repo)['icons/veroscript-icon-256.png']
				if icon != official.read_bytes():
					raise ValueError('Stale VS Code product icon')
		manifest = ET.fromstring(require('extension.vsixmanifest'))
		identities = [node for node in manifest.iter() if node.tag.split('}')[-1] == 'Identity']
		if (len(identities) != 1 or identities[0].get('Version') != release_version
				or identities[0].get('Id') != package['name']
				or identities[0].get('Publisher') != package['publisher'] or identities[0].get('TargetPlatform')):
			raise ValueError('VSIX identity/version/platform mismatch')
		if license_text and not same(require('extension/LICENSE.txt'), license_text):
			raise ValueError('Stale IDE project license')
		if source and package != json.loads((source / 'package.json').read_text(encoding='utf-8')):
			raise ValueError('Stale VS Code package contract')
		verify_vscode_localization(entries, package, module, source)
		if source:
			files = [file for file in [source / 'README.md'] if file.is_file()]
			for directory in ('Resources/Assets', 'Resources/Language', 'Resources/Syntaxes', 'Resources/Snippets', 'Resources/Schemas'):
				files += [file for file in (source / directory).rglob('*') if file.is_file()]
			for file in files:
				relative = file.relative_to(source).as_posix()
				from veroscript_products import auxiliary_content
				if relative != 'README.md' and auxiliary_content(relative):
					continue
				name = 'readme.md' if relative == 'README.md' else relative
				shipped, original = require('extension/' + name), file.read_bytes()
				equal = shipped == original if file.suffix.casefold() in {'.png', '.ico', '.icns'} else same(shipped, original)
				if not equal:
					raise ValueError(f'Stale VS Code resource: {file}')
	else:
		plugin = product['artifact']
		main_jar = f'{plugin}/lib/{plugin}-{release_version}.jar'
		search_jar = f'{plugin}/lib/{plugin}-{release_version}-searchableOptions.jar'
		if main_jar not in entries or not set(entries).issubset({main_jar, search_jar}):
			raise ValueError('Unexpected JetBrains plugin distribution layout')
		if search_jar in entries:
			search = _jar_entries(require(search_jar))
			if any(name != 'META-INF/MANIFEST.MF' and not name.endswith(('.xml', '.json')) for name in search):
				raise ValueError('Unexpected searchable options JAR entry')
		jar = _jar_entries(require(main_jar))
		if functional_only or repo:
			from veroscript_products import verify_functional_payload
			verify_functional_payload(jar)
		if not jar.get('META-INF/plugin.xml', b'').strip():
			raise ValueError('Missing/empty IDE payload: META-INF/plugin.xml')
		document = ET.fromstring(jar['META-INF/plugin.xml'])
		if document.findtext('id') != product['id'] or document.findtext('version') != release_version:
			raise ValueError('JetBrains plugin identity/version mismatch')
		if product.get('base'):
			base_id = IDE_PRODUCTS[product['base']]['id']
			dependencies = [node for node in document.findall('depends') if (node.text or '').strip() == base_id]
			if len(dependencies) != 1 or dependencies[0].get('optional', 'false') != 'false' or dependencies[0].get('config-file'):
				raise ValueError('GUI JetBrains package is missing its required base plugin dependency')
		portable_range = _portable_jetbrains_range(document, jar)
		idea = document.find('idea-version')
		if portable_range is None and (idea is None or idea.get('since-build') != '262.10315.191'):
			raise ValueError('JetBrains minimum Rider build mismatch')
		if not any(name.endswith('.class') and name.startswith(product['namespace']) for name in jar):
			raise ValueError('Missing compiled JetBrains plugin')
		if not jar.get('META-INF/LICENSE', b'').strip():
			raise ValueError('Missing/empty IDE payload: META-INF/LICENSE')
		if license_text and not same(jar['META-INF/LICENSE'], license_text):
			raise ValueError('Stale IDE project license')
		if source:
			stem = 'VeroScriptGuiBundle' if product.get('base') else 'VeroScriptBundle'
			bundles = set()
			for tag in read_locale_registry(module / REGISTRY):
				suffix = '' if tag == 'en-US' else '_' + tag.replace('-', '_')
				bundles.add(f'Localization/messages/{stem}{suffix}.properties')
			if bundles != {name for name in jar if name.startswith('Localization/messages/')}:
				raise ValueError('JetBrains language inventory differs from the official locale registry')
			if (source / 'Resources/Catalog').is_dir():
				for file in (source / 'Resources/Catalog').rglob('*'):
					if file.is_file() and jar.get(file.relative_to(source / 'Resources').as_posix()) != file.read_bytes():
						raise ValueError(f'Stale JetBrains catalog: {file}')
			for file in (source / 'Resources/Localization').rglob('*'):
				if file.is_file() and not same(jar.get(file.relative_to(source / 'Resources').as_posix(), b''), file.read_bytes()):
					raise ValueError(f'Stale JetBrains resource: {file}')
			for file in (source / 'Resources/Assets/Icons').rglob('*'):
				if file.is_file():
					name = ('META-INF/' + file.name if file.name.startswith('pluginIcon') else
							'Icons/' + file.relative_to(source / 'Resources/Assets/Icons').as_posix())
					if jar.get(name) != file.read_bytes():
						raise ValueError('Stale JetBrains icon: ' + name)
			original = ET.parse(source / 'Resources/META-INF/plugin.xml').getroot()
			# Patching changes whitespace, so compare element content recursively.
			def tree(node):
				return (node.tag, node.attrib, (node.text or '').strip(), [tree(child) for child in node])
			for tag in ('id', 'name', 'vendor', 'description', 'resource-bundle', 'extensions', 'actions', 'depends'):
				if [tree(n) for n in original.findall(tag)] != [tree(n) for n in document.findall(tag)]:
					raise ValueError(f'Stale JetBrains plugin contract: {tag}')
			if portable_range:
				for node in original.findall('depends'):
					if node.get('optional') == 'true' and node.get('config-file'):
						member = 'META-INF/' + node.get('config-file')
						if member not in jar or tree(ET.fromstring(jar[member])) != tree(ET.parse(source / 'Resources' / member).getroot()):
							raise ValueError('Stale JetBrains optional descriptor: ' + member)
		return portable_range


def _jetbrains_ide_path(value):
	ide = Path(value).resolve()
	return ide / 'Contents' if (ide / 'Contents/product-info.json').is_file() else ide


def _jetbrains_matrix(env):
	config = env.get('VEROSCRIPT_JETBRAINS_MATRIX')
	if not config:
		return {}
	result = {}
	rows = json.loads(Path(config).read_text(encoding='utf-8-sig'))
	if not isinstance(rows, list) or not rows:
		raise ValueError('The JetBrains verification matrix must contain local IDE entries')
	for row in rows:
		if not isinstance(row, dict) or set(row) != {'productCode', 'buildNumber', 'path'}:
			raise ValueError('JetBrains matrix rows require productCode, buildNumber and path')
		code, build, local_path = row['productCode'], row['buildNumber'], row['path']
		_jetbrains_build_number(build)
		if not isinstance(code, str) or not re.fullmatch(r'[A-Z]{2,4}', code):
			raise ValueError('Invalid JetBrains IDE product code')
		identity = f'{code}-{build}'
		if not isinstance(local_path, str) or not Path(local_path).is_absolute() or identity in result:
			raise ValueError('JetBrains matrix requires absolute IDE paths and unique builds: ' + identity)
		ide = _jetbrains_ide_path(local_path)
		info = json.loads((ide / 'product-info.json').read_text(encoding='utf-8'))
		if info.get('productCode') != code or info.get('buildNumber') not in {build, identity}:
			raise ValueError('Unexpected product or build number in JetBrains SDK: ' + identity)
		result[identity] = ide
	codes = {identity.split('-')[0] for identity in result}
	if 'RD' not in codes or codes.isdisjoint({'IU', 'IC'}):
		raise ValueError('The JetBrains matrix requires both IntelliJ IDEA and Rider')
	return result


def _jetbrains_verifier_tools(repo, env):
	targets = _jetbrains_matrix(env)
	if not targets:
		targets = {'': _legacy_rider_sdk(repo, env)}

	jar = env.get('VEROSCRIPT_JETBRAINS_VERIFIER_JAR')
	if not jar:
		home = Path(env.get('GRADLE_USER_HOME', Path.home() / '.gradle'))
		candidates = list((home / 'caches/modules-2/files-2.1/org.jetbrains.intellij.plugins/verifier-cli').glob('*/*/*-all.jar'))
		if candidates:
			jar = max(candidates, key=lambda path: path.stat().st_mtime_ns)
	if not jar or not Path(jar).is_file():
		raise ValueError('Set VEROSCRIPT_JETBRAINS_VERIFIER_JAR to the official verifier CLI, or use its populated GRADLE_USER_HOME')
	java = _java_executable(env)
	if not java:
		raise ValueError('Java is required for joint JetBrains verification')
	return targets, Path(jar).resolve(), java


def _legacy_rider_sdk(repo, env):
	local = env.get('VEROSCRIPT_JETBRAINS_IDE_PATH')
	if not local:
		raise ValueError('GUI JetBrains verification requires VEROSCRIPT_JETBRAINS_IDE_PATH')
	ide = _jetbrains_ide_path(local)
	_verify_rider_sdk_version(repo, 'GuiJetBrains', ide)
	return ide


def _verify_rider_sdk_version(repo, business, ide):
	if not (ide / 'product-info.json').is_file():
		raise ValueError('The selected Rider SDK is missing product-info.json')
	info = json.loads((ide / 'product-info.json').read_text(encoding='utf-8'))
	properties = (module_root(repo) / IDE_MODULES[business] / 'gradle.properties').read_text(encoding='utf-8')
	expected = re.search(r'^platformVersion=(\S+)\s*$', properties, re.MULTILINE)
	if not expected or info.get('productCode') != 'RD' or info.get('version') != expected[1]:
		raise ValueError('JetBrains packaging requires the configured matching Rider SDK (platformVersion)')


def _java_executable(env):
	if env.get('JAVA_HOME'):
		java = Path(env['JAVA_HOME']) / 'bin' / ('java.exe' if os.name == 'nt' else 'java')
		if not java.is_file():
			raise ValueError('JAVA_HOME does not contain a Java executable')
		return str(java)
	return shutil.which('java')


def check_ide_prerequisites(repo, businesses, env=None):
	"""Fail before a native build when required IDE tools are unavailable."""
	selected = [name for name in businesses if name in IDE_PRODUCTS]
	if not selected:
		return
	selected = ide_build_selection(selected)
	env = os.environ if env is None else env
	if any(IDE_PRODUCTS[name]['family'] == 'vscode' for name in selected):
		node = shutil.which('node')
		if not node or not ((Path(node).parent / 'node_modules/npm/bin/npm-cli.js').is_file() or shutil.which('npm')):
			raise ValueError('Node.js and npm are required for IDE packaging')
	if any(IDE_PRODUCTS[name]['family'] == 'jetbrains' for name in selected) and not _java_executable(env):
		raise ValueError('Java is required for JetBrains packaging')
	matrix = env.get('VEROSCRIPT_JETBRAINS_MATRIX')
	if 'JetBrains' in selected and not matrix:
		for name in (name for name in selected if IDE_PRODUCTS[name]['family'] == 'jetbrains'):
			descriptor = module_root(repo) / IDE_MODULES[name] / 'Resources/META-INF/plugin.xml'
			if descriptor.is_file() and any(node.get('optional') == 'true' and (node.text or '').strip() == 'com.intellij.modules.rider'
											for node in ET.parse(descriptor).getroot().findall('depends')):
				raise ValueError('Portable JetBrains packages require VEROSCRIPT_JETBRAINS_MATRIX')
	if 'GuiJetBrains' in selected or ('JetBrains' in selected and matrix):
		targets, _, _ = _jetbrains_verifier_tools(repo, env)
		if '' not in targets:
			_require_jetbrains_compile_sdk(repo, targets, env)


def _require_jetbrains_compile_sdk(repo, targets, env):
	local = env.get('VEROSCRIPT_JETBRAINS_IDE_PATH')
	ide = _jetbrains_ide_path(local) if local else None
	if not any(identity.startswith('RD-') and path == ide for identity, path in targets.items()):
		raise ValueError('Select a local Rider compilation SDK from the JetBrains verification matrix')
	_verify_rider_sdk_version(repo, 'JetBrains', ide)


def verify_jetbrains_pair(repo, artifacts, versions, env):
	"""Verify the same local ZIPs against the declared IDEs without rebuilding them."""
	targets, jar, java = _jetbrains_verifier_tools(repo, env)
	businesses = [name for name in ('JetBrains', 'GuiJetBrains') if name in artifacts]
	portable = '' not in targets
	if not businesses or ('GuiJetBrains' in businesses and 'JetBrains' not in businesses):
		raise ValueError('Joint JetBrains verification requires the exact local base plugin')
	work = Path(tempfile.mkdtemp(prefix='veroscript-ide-verification-', dir=scratch_directory(repo)))
	plugins = work / 'plugins.txt'
	paths = [str(artifacts[business].resolve()) for business in businesses]
	if any('\n' in path or '\r' in path for path in paths):
		raise ValueError('Plugin Verifier paths cannot contain newlines')
	hashes = {name: digest(artifacts[name]) for name in businesses}
	plugins.write_text(''.join('path:' + path + '\n' for path in paths), encoding='utf-8')
	if portable:
		ranges = {name: verify_ide_artifact(artifacts[name], name, versions[name], repo) for name in businesses}
		builds_by_product = {}
		for identity in targets:
			product, build = identity.split('-', 1)
			builds_by_product.setdefault(product, []).append(_jetbrains_build_number(build))
		first = min(min(builds) for builds in builds_by_product.values())
		last = max(max(builds) for builds in builds_by_product.values())
		for name, window in ranges.items():
			if window is None or window[0] != first:
				raise ValueError('JetBrains since-build must match the earliest verified build: ' + name)
			upper = window[1]
			if last != upper and not (upper[-1] == float('inf') and last[0] == upper[0]):
				raise ValueError('JetBrains until-build must match the latest verified build or branch: ' + name)
		# Full build numbers vary between products. Each advertised product needs a
		# real target on both boundary branches, with each target inside both ranges.
		edge_branches = {first[0], last[0]}
		missing = [f'{product}-{branch}' for product, builds in builds_by_product.items()
				   for branch in sorted(edge_branches - {build[0] for build in builds})]
		if missing:
			raise ValueError('JetBrains matrix is missing compatibility boundary coverage: ' + ', '.join(missing))
	for identity, ide in targets.items():
		report_root = work / (identity or 'rider')
		report_root.mkdir()
		reports = report_root / 'reports'
		command = [java]
		if portable:
			command.append(f'-Dplugin.verifier.home.dir={work / "verifier-cache"}')
		command.extend(['-jar', str(jar), 'check-plugin', '@' + str(plugins), str(ide),
						'-verification-reports-dir', str(reports), '-verification-reports-formats', 'plain'])
		if portable:
			command.append('-offline')
		result = subprocess.run(command, env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
		(report_root / 'verifier.log').write_text(result.stdout + result.stderr, encoding='utf-8')
		if result.returncode:
			raise ValueError('Joint JetBrains verification failed; reports: ' + str(report_root))
		_check_jetbrains_reports(reports, businesses, versions, identity)
	if any(digest(artifacts[name]) != hashes[name] for name in businesses):
		raise ValueError('JetBrains ZIP changed during verification')
	receipt = {'ideBuilds': list(targets) if portable else [], 'sha256': hashes, 'verifierSha256': digest(jar)}
	(work / 'inputs.json').write_text(json.dumps(receipt, indent=2) + '\n', encoding='utf-8')
	print('Joint JetBrains verification reports:', work, flush=True)


def _check_jetbrains_reports(reports, businesses, versions, identity):
	for business in businesses:
		plugin_id = IDE_PRODUCTS[business]['id']
		if identity:
			verdict = reports / identity / 'plugins' / plugin_id / versions[business] / 'verification-verdict.txt'
			matches = [verdict] if verdict.is_file() else []
		else:
			matches = [path for path in reports.rglob('verification-verdict.txt')
					   if path.parent.name == versions[business] and path.parent.parent.name == plugin_id]
		if len(matches) != 1 or not re.match(r'^Compatible(?:\.|\s|$)', matches[0].read_text(encoding='utf-8').strip()):
			raise ValueError('Plugin Verifier did not confirm compatibility for ' + business + '; reports: ' + str(reports))
		for name in ('compatibility-problems.txt', 'invalid-plugin.txt', 'missing-dependencies.txt'):
			path = matches[0].with_name(name)
			if path.is_file() and path.read_text(encoding='utf-8').strip():
				raise ValueError('Plugin Verifier reported ' + name + '; reports: ' + str(reports))
		if business == 'GuiJetBrains':
			dependency_file = matches[0].with_name('dependencies.txt')
			if not dependency_file.is_file():
				raise ValueError('Plugin Verifier did not report GUI dependencies; reports: ' + str(reports))
			dependencies = dependency_file.read_text(encoding='utf-8')
			base = re.escape(IDE_PRODUCTS['JetBrains']['id'] + ':' + versions['JetBrains'])
			if not re.search(r'(?:^|\s)' + base + r'(?:\s|$)', dependencies):
				raise ValueError('GUI plugin was not verified with the selected base plugin; reports: ' + str(reports))


def stage_ide(repo: Path, output: Path, versions: dict, businesses, runtime: Path, jit_backend: Path | None = None,
			  *, dependency_pins: dict | None = None, gui_test_project: Path | None = None):
	selected = [business for business in IDE_ARTIFACTS if business in businesses]
	if not selected:
		return {}
	check_ide_sources(repo, versions, selected)
	build_selection = ide_build_selection(selected)
	runtime = runtime.resolve()
	executable = runtime / ('veroscript.exe' if os.name == 'nt' else 'veroscript')
	if not executable.is_file():
		raise ValueError('IDE acceptance requires an extracted Runtime directory')
	env = os.environ.copy()
	env['VEROSCRIPT_TEST_RUNTIME'] = str(runtime)
	if jit_backend:
		env['VEROSCRIPT_TEST_JIT_BACKEND'] = str(jit_backend.resolve())
	if 'GuiVSCode' in selected:
		if gui_test_project is None and env.get('VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH'):
			gui_test_project = Path(env['VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH'])
		if gui_test_project is None or not gui_test_project.is_absolute():
			raise ValueError('GuiVSCode acceptance requires an absolute --gui-test-project or VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH')
		gui_test_project = gui_test_project.resolve()
		if not (gui_test_project / 'veroscript-project.json').is_file() or not (gui_test_project / '.veroscript').is_dir():
			raise ValueError(f'GuiVSCode acceptance requires an installed package project: {gui_test_project}')
		lsp = runtime / ('veroscript-lsp.exe' if os.name == 'nt' else 'veroscript-lsp')
		if not lsp.is_file():
			raise ValueError('GuiVSCode acceptance requires veroscript-lsp from the same extracted Runtime')
	if 'JetBrains' in build_selection and env.get('VEROSCRIPT_JETBRAINS_MATRIX'):
		_require_jetbrains_compile_sdk(repo, _jetbrains_matrix(env), env)
	elif 'GuiJetBrains' in selected and not env.get('VEROSCRIPT_JETBRAINS_IDE_PATH'):
		raise ValueError('Set VEROSCRIPT_JETBRAINS_IDE_PATH for local base/GUI plugin verification')
	with tempfile.TemporaryDirectory(prefix='veroscript-ide-artifacts-', dir=scratch_directory(repo)) as temporary:
		identities = {}
		artifacts = {}
		# Base products are prepared first, including when only their add-on is published.
		for business in build_selection:
			source = module_root(repo) / IDE_MODULES[business]
			def run(*args, test_env=env):
				print('+', ' '.join(map(str, args)), flush=True)
				subprocess.run(list(map(str, args)), cwd=source, env=test_env, check=True)
			if IDE_PRODUCTS[business]['family'] == 'vscode':
				package = json.loads((source / 'package.json').read_text(encoding='utf-8'))
				# Resolve npm through Node on Windows, avoiding cmd shell quoting and npm.ps1 policy.
				node = shutil.which('node')
				if not node:
					raise ValueError('Node.js and npm are required for IDE packaging')
				npm = Path(node).parent / 'node_modules/npm/bin/npm-cli.js'
				npm_command = [node, npm] if npm.is_file() else [shutil.which('npm') or 'npm']
				run(*npm_command, 'ci', '--no-audit', '--no-fund', '--engine-strict')
				run(*npm_command, 'run', 'test:unit')
				run(*npm_command, 'run', 'package')
				if business == 'GuiVSCode':
					# Generated sources must belong to the installed project.
					with tempfile.TemporaryDirectory(prefix='.ide-tests-', dir=gui_test_project) as tests:
						test_env = dict(env, VEROSCRIPT_GUI_TEST_NATIVE='1', VEROSCRIPT_GUI_TEST_LSP='1',
										VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH=str(gui_test_project),
										VEROSCRIPT_TEST_DIRECTORY=tests)
						run(node, 'Resources/Tools/test.mjs', '--packaged', '--skip-build', test_env=test_env)
				else:
					run(node, 'Resources/Tools/test.mjs', '--packaged', '--skip-build')
					run(node, 'Resources/Tools/test.mjs', '--packaged', '--folderless', '--skip-build')
				artifact = source / 'out' / f"{package['name']}-{package['version']}.vsix"
			else:
				wrapper = source / ('gradlew.bat' if os.name == 'nt' else 'gradlew')
				command = [wrapper] if os.name == 'nt' else ['bash', wrapper]
				local_ide = env.get('VEROSCRIPT_JETBRAINS_IDE_PATH')
				if local_ide:
					command.append('-PlocalIdePath=' + local_ide)
				# The GUI Gradle project includes the base as a subproject. Select root
				# tasks explicitly; the base has already completed its own acceptance.
				tasks = [':test', ':verifyPluginProjectConfiguration', ':verifyPluginStructure', ':buildPlugin']
				if 'GuiJetBrains' not in build_selection and not env.get('VEROSCRIPT_JETBRAINS_MATRIX'):
					tasks.append(':verifyPlugin')
				run(*command, '--no-daemon', *tasks)
				artifact = source / 'build/distributions' / f'{IDE_PRODUCTS[business]["artifact"]}-{versions[business]}.zip'
			# The GUI's included base project shares build outputs with the standalone
			# project. Retain verified bytes before another product can replace them.
			prefix, suffix = IDE_ARTIFACTS[business]
			snapshot = Path(temporary) / business / f'{prefix}-{versions[business]}{suffix}'
			snapshot.parent.mkdir()
			shutil.copy2(artifact, snapshot)
			window = verify_ide_artifact(snapshot, business, versions[business], repo)
			if IDE_PRODUCTS[business]['family'] == 'jetbrains' and window is not None and not env.get('VEROSCRIPT_JETBRAINS_MATRIX'):
				raise ValueError('Portable JetBrains packages require VEROSCRIPT_JETBRAINS_MATRIX')
			artifacts[business] = snapshot
		if 'GuiJetBrains' in selected or ('JetBrains' in selected and env.get('VEROSCRIPT_JETBRAINS_MATRIX')):
			verify_jetbrains_pair(repo, artifacts, versions, env)
		if dependency_pins is not None:
			for business in selected:
				base = IDE_PRODUCTS[business].get('base')
				if base:
					dependency_pins[business] = {base: {'version': versions[base], 'buildId': digest(artifacts[base])}}
		for business in selected:
			artifact = artifacts[business]
			prefix, suffix = IDE_ARTIFACTS[business]
			destination = output / 'ide' / f'{prefix}-{versions[business]}{suffix}'
			destination.parent.mkdir(parents=True, exist_ok=True)
			shutil.copy2(artifact, destination)
			verify_ide_artifact(destination, business, versions[business], repo)
			identities[business] = digest(destination)
		return identities
