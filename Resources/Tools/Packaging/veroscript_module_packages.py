# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Produce and consume installable official feature modules using the real client."""
from pathlib import Path
import json
import re
import shutil
import subprocess
import tempfile

from veroscript_package_format import package_manifest_format
from veroscript_products import FEATURE_BACKEND_BUSINESSES, FEATURE_MODULE_BUSINESSES, MODULE_PACKAGE_NAMES, MODULE_ENTRY_IDS, verify_module_payload
from veroscript_modules import (binding_core_native_version, datachannel_runtime_path, dependency_names,
	feature_requirements, matches_feature_version, verify_backend_identity, required_notices, verify_official_feature_core)
from veroscript_release import TARGETS, digest, native_identity, scratch_directory, verify_windows_runtime

COMPAT_ABI = 'native-extension-compat'
NATIVE_DEPENDENCIES = 'veroscript.native-dependencies'


def package_tool(builds, supplied=None):
	if supplied:
		if hasattr(supplied,'packaging_output') and hasattr(supplied,'packaging_run'):
			return supplied
		path = Path(supplied).resolve()
		if not path.is_file():
			raise ValueError('Missing module package tool: ' + str(path))
		return path
	for build in dict.fromkeys(builds.values()):
		for directory in (build / 'bin/Release', build / 'bin'):
			for name in ('VeroScriptModulePackageTool.exe', 'VeroScriptModulePackageTool'):
				if (directory / name).is_file():
					return directory / name
	raise ValueError('Build VeroScriptModulePackageTool with VEROSCRIPT_BUILD_PACKAGE_MANAGER=ON, '
					 'or supply --package-tool from the matching Core build')


def native_library(root, business, target):
	system = TARGETS[target][0]
	filename = ('' if system == 'windows' else 'lib') + 'VeroScript' + business + 'Module' + (
		'.dll' if system == 'windows' else '.dylib' if system == 'macos' else '.so')
	return root / 'lib/veroscript/modules' / filename


def is_shared_library(path):
	return path.suffix.lower() in ('.dll', '.dylib') or re.search(r'\.so(?:\.[0-9]+)*$', path.name) is not None


def shared_files(root, *, aliases=False):
	result = sorted(p for p in root.rglob('*') if p.is_file() and is_shared_library(p))
	# Materialize internal SONAME aliases as ordinary files in the archive.
	# Omitting libSDL3.so.0 while copying its versioned target breaks dlopen.
	if any(not p.resolve().is_relative_to(root.resolve()) for p in result):
		raise ValueError('Runtime library link escapes its package root')
	return result if aliases else [p for p in result if not p.is_symlink()]


def create_installable_modules(repo, roots, destination, versions, target, tool):
	"""SDK stages are retained together so protocol descriptors can load their Network dependency."""
	archive_digests, built_metadata = {}, {}
	for business in FEATURE_MODULE_BUSINESSES:
		if business not in roots:
			continue
		sdk = roots[business]
		name = MODULE_PACKAGE_NAMES[business]
		metadata = json.loads((sdk / 'veroscript-module.json').read_text(encoding='utf-8'))
		requirements = feature_requirements(metadata)
		abi_key = COMPAT_ABI if requirements is not None else 'native-extension'
		with tempfile.TemporaryDirectory(prefix='veroscript-installable-module-', dir=scratch_directory(repo)) as temporary:
			stage = Path(temporary)
			library = native_library(sdk, business, target)
			for path in shared_files(sdk, aliases=True):
				output = stage / path.relative_to(sdk)
				output.parent.mkdir(parents=True, exist_ok=True)
				shutil.copy2(path, output)
			for directory in ('licenses', 'share', 'lib/veroscript/modules/licenses', 'lib/licenses', 'bin/licenses'):
				if (sdk / directory).is_dir():
					shutil.copytree(sdk / directory, stage / directory)
			shutil.copy2(sdk / 'LICENSE', stage / 'LICENSE')
			shutil.copy2(sdk / 'veroscript-module.json', stage / 'veroscript-module.json')
			catalog = stage / 'catalog/bindings.json'
			catalog.parent.mkdir()
			command = [str(tool), 'describe', str(library), name, digest(library), str(catalog)]
			if business in ('Http', 'WebSocket'):
				command.append(str(native_library(roots['Network'], 'Network', target)))
			from veroscript_tool_runner import output as tool_output, run as tool_run
			descriptor = json.loads(tool_output(tool,*command[1:]))
			context = descriptor['target']
			verify_official_feature_core(metadata, context['core'])
			if ((context['os'], context['arch']) != TARGETS[target]
					or descriptor['id'] != MODULE_ENTRY_IDS[business]
					or descriptor['componentVersion'] != versions[business]
					or descriptor['abi'] != context['abis'].get(abi_key)
					or descriptor['coreBuild'] != context['coreBuild']):
				raise ValueError('Module descriptor and package tool do not match: ' + business)
			if requirements is not None and (binding_core_native_version(metadata) != context['core']
					or metadata['bindingCoreBuild'] != descriptor['coreBuild']):
				raise ValueError('Module descriptor differs from the Core used to build its SDK: ' + business)
			owned = []
			for index, original in enumerate(shared_files(sdk)):
				path = stage / original.relative_to(sdk)
				if original.resolve() == library.resolve():
					continue
				if business == 'DataChannel' and path.relative_to(stage).as_posix() == datachannel_runtime_path(target):
					identity = 'datachannel-runtime'
				else:
					identity = 'boost-runtime' if 'VeroScriptBoostRuntime' in path.name else f'dependency-{index}'
				owned.append({'id': identity, 'path': path.relative_to(stage).as_posix(), 'linkage': 'dynamic'})
			references = [entry['id'] for entry in owned]
			native = {'id': descriptor['id'], 'path': library.relative_to(sdk).as_posix(), 'linkage': 'dynamic',
					  'roles': descriptor['roles'], 'catalog': 'catalog/bindings.json',
					  'componentVersion': descriptor['componentVersion'], 'libraries': references}
			manifest = {'format': 'veroscript-package', 'formatVersion': package_manifest_format(),
						'name': name, 'version': versions[business], 'license': 'MIT', 'licenseFile': 'LICENSE',
						'requires': {'core': context['core']},
						'target': {key: context[key] for key in ('os', 'arch', 'environment', 'coreBuild')},
						'entries': {'native': [native], 'libraries': owned},
						'resources': ({'localization': f'share/VeroScript{business}/Resources/Localization'}
									  if business not in FEATURE_BACKEND_BUSINESSES else {})}
			manifest['target']['abis'] = {abi_key: descriptor['abi']}
			dependency_versions = metadata['dependencies']
			if requirements is not None:
				manifest['requires']['core'] = requirements['core']
				native['coreBuild'] = descriptor['coreBuild']
				dependency_versions = requirements['dependencies']
				pins = {}
				for key, actual in metadata['dependencies'].items():
					if (key not in built_metadata or built_metadata[key]['version'] != actual
							or metadata.get('networkImplementationId') != built_metadata[key].get('networkImplementationId')):
						raise ValueError(f'Actual native dependency is missing or mismatched: {business}/{key}')
					pins[MODULE_PACKAGE_NAMES[key]] = archive_digests[key]
				if pins:
					manifest['extensions'] = {NATIVE_DEPENDENCIES: pins}
			manifest['dependencies'] = {MODULE_PACKAGE_NAMES[key]: {'version': value, 'usage': ['runtime', 'compile']}
										for key, value in dependency_versions.items()}
			if business in FEATURE_BACKEND_BUSINESSES:
				backends = descriptor.get('backends', [])
				if {item['service'] for item in backends} != set(metadata.get('backendServices', [])):
					raise ValueError('Backend descriptor/service inventory mismatch')
				manifest['entries']['backends'] = backends
			(stage / 'veroscript-package.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
			verify_module_payload(p.relative_to(stage).as_posix() for p in stage.rglob('*') if p.is_file())
			archive = destination / 'modules' / f'{name}-{versions[business]}-{target}.vspkg'
			tool_run(tool,'command','pack',stage,'--output='+str(archive))
			archive_digests[business] = digest(archive)
			built_metadata[business] = metadata


def verify_installable_entries(entries, business, package_version, target):
	"""Release contract, followed by actual package client installation/analysis/execution."""
	verify_module_payload(entries)
	if any(path.startswith(('include/', 'lib/cmake/')) or Path(path).suffix.lower() in ('.a', '.lib') for path in entries):
		raise ValueError('SDK-only content in installable module')
	try:
		manifest = json.loads(entries['veroscript-package.json'][0])
		metadata = json.loads(entries['veroscript-module.json'][0])
		native = manifest['entries']['native'][0]
		catalog = json.loads(entries[native['catalog']][0])
	except (KeyError, ValueError, IndexError, TypeError) as error:
		raise ValueError('Missing/invalid installable module metadata/catalog') from error
	if (manifest.get('format') != 'veroscript-package' or manifest.get('formatVersion') != package_manifest_format()
			or manifest.get('name') != MODULE_PACKAGE_NAMES[business] or manifest.get('version') != package_version
			or (manifest['target'].get('os'), manifest['target'].get('arch')) != TARGETS[target]
			or not manifest['target'].get('environment')
			or native.get('id') != MODULE_ENTRY_IDS[business] or native.get('componentVersion') != package_version
			or native.get('linkage') != 'dynamic' or not native.get('roles')
			or len(manifest['entries']['native']) != 1 or catalog.get('version') != 1
			or metadata.get('schemaVersion') != 1 or metadata.get('profile') != 'native-script-sdk'
			or not re.fullmatch('[0-9a-f]{64}', metadata.get('payloadId', ''))
			or metadata.get('business') != business or metadata.get('version') != package_version
			or metadata.get('target') != target or metadata.get('name') != manifest['name']):
		raise ValueError('Installable module identity mismatch')
	if (native.get('roles') != (['bindings', 'compiler'] if business == 'Json' else ['provider'] if business in FEATURE_BACKEND_BUSINESSES else ['bindings'])
			or not native['path'] in entries or manifest.get('licenseFile') != 'LICENSE' or 'LICENSE' not in entries):
		raise ValueError('Installable module entry/role/license mismatch')
	verify_backend_identity(metadata, business)
	requirements = feature_requirements(metadata)
	abis = manifest['target'].get('abis', {})
	pins = manifest.get('extensions', {}).get(NATIVE_DEPENDENCIES, {})
	if requirements is None:
		if (not abis.get('native-extension') or COMPAT_ABI in abis or not manifest['target'].get('coreBuild')
				or 'coreBuild' in native or pins):
			raise ValueError('Installable module exact ABI/build mismatch')
	else:
		if (not re.fullmatch(r'native-extension:compat:[a-f0-9]{64}:[^\x00]+', abis.get(COMPAT_ABI, ''))
				or 'native-extension' in abis or len(abis[COMPAT_ABI]) >= 768
				or native.get('coreBuild') != metadata['bindingCoreBuild']
				or manifest.get('requires', {}).get('core') != requirements['core']
				or 'coreBuild' in manifest['target'] and manifest['target']['coreBuild'] != native['coreBuild']
				or set(pins) != {MODULE_PACKAGE_NAMES[key] for key in metadata['dependencies']}
				or any(not re.fullmatch('[0-9a-f]{64}', value) for value in pins.values())):
			raise ValueError('Installable module compatibility ABI or native dependency identity mismatch')
	if any(path not in entries or not entries[path][0] for path in required_notices(business, metadata)):
		raise ValueError('Missing installable module third-party notices')
	dependencies = manifest.get('dependencies', {})
	declared = requirements['dependencies'] if requirements is not None else metadata['dependencies']
	expected = {MODULE_PACKAGE_NAMES[name]: value for name, value in declared.items()}
	if set(metadata.get('dependencies', {})) != dependency_names(business, metadata.get('backendServices', [])):
		raise ValueError('Installable module dependency contract mismatch')
	if set(dependencies) != set(expected):
		raise ValueError('Installable module dependencies mismatch')
	for name, release_version in expected.items():
		if (dependencies[name].get('version') != release_version or
				set(dependencies[name].get('usage', [])) != {'runtime', 'compile'}):
			raise ValueError('Module dependency version/usage mismatch')
		if name in pins and dependencies[name].get('sha256', pins[name]) != pins[name]:
			raise ValueError('Module dependency archive digest conflicts with its target pin')
	if business in FEATURE_BACKEND_BUSINESSES:
		backends = manifest['entries'].get('backends', [])
		if ({item.get('service') for item in backends} != set(metadata.get('backendServices', [])) or
				len(backends) != len(metadata.get('backendServices', [])) or
				any(item.get('id') != business.lower() or item.get('module') != native['id'] for item in backends)):
			raise ValueError('Installable backend service inventory mismatch')
	elif manifest['entries'].get('backends'):
		raise ValueError('Frontend package cannot register backend services')
	for path, (data, _) in entries.items():
		if data.startswith((b'MZ', b'\x7fELF', b'\xcf\xfa\xed\xfe', b'\xfe\xed\xfa\xcf')):
			if native_identity(data[:4096]) != TARGETS[target]:
				raise ValueError('Installable module native target mismatch: ' + path)
	if target.startswith('win-'):
		verify_windows_runtime(entries, TARGETS[target])
	owned = manifest['entries'].get('libraries', [])
	for library in owned:
		if library.get('linkage') != 'dynamic' or library.get('path') not in entries:
			raise ValueError('Missing installable module library')
	own_ids = {library['id'] for library in owned}
	if len(own_ids) != len(owned) or any(reference not in own_ids for reference in native.get('libraries', [])):
		raise ValueError('Invalid installable module library reference')
	if business == 'Boost':
		if ('boost-runtime' not in native.get('libraries', []) or
				not any(library['id'] == 'boost-runtime' and 'VeroScriptBoostRuntime' in library['path'] for library in owned)):
			raise ValueError('Missing shared Boost runtime entry')
	elif any('VeroScriptBoostRuntime' in key for key in entries):
		raise ValueError('Only Boost may distribute its runtime')
	if business == 'DataChannel':
		if ('datachannel-runtime' not in native.get('libraries', []) or
				not any(library['id'] == 'datachannel-runtime' and library['path'] == datachannel_runtime_path(target) for library in owned)):
			raise ValueError('Missing shared DataChannel runtime entry')
	elif datachannel_runtime_path(target) in entries:
		raise ValueError('Only DataChannel may distribute its runtime')
	if any('VeroScriptNetworkRuntime' in key for key in entries):
		raise ValueError('Obsolete Network runtime payload')
	return metadata


def verify_installable_dependencies(manifest, modules, *, complete=False):
	pins = manifest.get('extensions', {}).get(NATIVE_DEPENDENCIES, {})
	for dependency, spec in manifest.get('dependencies', {}).items():
		selected = modules.get(dependency)
		expected = pins.get(dependency, spec.get('sha256'))
		if not complete and (not expected or selected is None):
			continue
		if (not selected or not matches_feature_version(selected[0]['version'], spec['version'])
				or (expected is not None and selected[1] != expected)):
			raise ValueError(f'Published module native dependency mismatch: {manifest["name"]}/{dependency}')


def verify_installable_runtime(modules, context, *, check_all=False, resolved_dependencies=None):
	"""Validate published archives against the consuming Runtime's actual target."""
	from veroscript_release import version
	def numeric(value):
		return tuple(map(int, version(value).split('.')))
	pending = [manifest for manifest, _ in modules.values()
		if check_all or COMPAT_ABI in manifest['target'].get('abis', {})]
	verified = set()
	while pending:
		manifest = pending.pop()
		name = manifest['name']
		key = (name, manifest['version'])
		if key in verified:
			continue
		target = manifest['target']
		abis = target.get('abis', {})
		core = manifest.get('requires', {}).get('core')
		if (not context
				or any(context.get(field) != target[field] for field in ('os', 'arch', 'environment', 'coreBuild') if field in target)
				or any(context.get('abis', {}).get(key) != value for key, value in abis.items())
				or not set(target.get('capabilities', ())).issubset(context.get('capabilities', ()))
				or any(key not in context.get('minimumVersions', {})
					or numeric(context['minimumVersions'][key]) < numeric(minimum)
					for key, minimum in target.get('minimumVersions', {}).items())
				or (core is not None and not matches_feature_version(context['core'], core))):
			raise ValueError('Published module is incompatible with the selected Runtime: ' + name)
		dependencies = modules if resolved_dependencies is None else resolved_dependencies[key]
		verify_installable_dependencies(manifest, dependencies, complete=True)
		verified.add(key)
		pending.extend(dependencies[dependency][0] for dependency in manifest.get('dependencies', {}))


def verify_installable_consumers(repo, candidate, builds, selected, target, supplied_tool=None, *, reuse_tool=None,
								gui_fixture_root=None):
	from veroscript_products import ALL_FOUNDATION_BUSINESSES
	foundation = [name for name in selected if name in ALL_FOUNDATION_BUSINESSES]
	if gui_fixture_root and not {'Gui', 'RmlUi'}.issubset(foundation):
		raise ValueError('GuiVSCode acceptance requires installable Gui and RmlUi packages from the same candidate')
	gui_project = None
	if foundation:
		from veroscript_foundation_packages import verify_installable_foundation_consumers
		gui_project = verify_installable_foundation_consumers(repo, candidate, builds, foundation, target, supplied_tool,
															 fixture_root=gui_fixture_root)
		selected = [name for name in selected if name not in ALL_FOUNDATION_BUSINESSES]
		if not selected:
			return gui_project
	tool = package_tool(builds, supplied_tool)
	with tempfile.TemporaryDirectory(prefix='veroscript-installed-packages-模块 ', dir=scratch_directory(repo)) as temporary:
		work = Path(temporary)
		archives = {}
		for business in selected:
			matches = list((candidate / 'modules').glob(MODULE_PACKAGE_NAMES[business] + '-*.vspkg'))
			if len(matches) != 1:
				raise ValueError('Missing/ambiguous installable module: ' + business)
			local = work / 'archives' / matches[0].name
			local.parent.mkdir(exist_ok=True)
			shutil.copy2(matches[0], local)
			archives[business] = local
		# Every root declares its local source, including the shared dependency.
		# Merely putting neighbouring ZIPs on disk is not an implicit registry.
		requirements = {'format': 'veroscript-project', 'formatVersion': '0.1.1',
						'name': 'installed-modules-consumer', 'version': '0.1.1', 'dependencies': {}}
		import zipfile
		for business, path in archives.items():
			with zipfile.ZipFile(path) as reader:
				manifest = json.loads(reader.read('veroscript-package.json'))
			requirements['dependencies'][manifest['name']] = {'version': manifest['version'],
				'archive': path.relative_to(work).as_posix(), 'sha256': digest(path)}
		(work / 'veroscript-project.json').write_text(json.dumps(requirements), encoding='utf-8')
		def command(*arguments):
			subprocess.run([str(tool), 'command', *map(str, arguments), '--path=' + str(work)], check=True)
		command('install', '--offline', '--cache-dir=' + str(work / '.test-cache'))
		command('verify')
		command('install', '--offline', '--locked', '--cache-dir=' + str(work / '.test-cache'))
		runtime = ['struct PackageRecord { public: int count=7; };', 'int main(){'] if 'Json' in selected else ['int main(){']
		analysis = ['int main(){']
		if 'Json' in selected:
			runtime += ['assert(VS::Json::parse("7").as_int64()==7);',
						'PackageRecord record=PackageRecord();VS::Json::value encoded=VS::Json::converter<PackageRecord>::write(ref record);',
						'PackageRecord copy=VS::Json::converter<PackageRecord>::read(encoded);assert(copy.count==7);']
			analysis += ['VS::Json::value j=VS::Json::from_int(7);']
		if 'Network' in selected and 'Boost' in selected:
			runtime += ['VS::Network::context c=VS::Network::create_context(false);VS::Network::operation n=VS::Network::resolve(c,"localhost",80,5000);',
						'n.cancel();n.wait(10000);assert(n.done());',
						'VS::Network::context explicit_context=VS::Network::create_context_with_backend("boost",true);explicit_context.shutdown();']
			analysis += ['VS::Network::context c=VS::Network::create_context(true);']
		if 'Http' in selected and 'Curl' in selected and 'Boost' in selected:
			runtime += ['VS::Http::client client=VS::Http::create_client(c);VS::Http::request request=VS::Http::create_request("GET","http://127.0.0.1/");']
			runtime += ['VS::Http::client_options selected_client=VS::Http::make_client_options();selected_client.set_backend("curl");',
						'VS::Http::client explicit_client=VS::Http::create_client_with_options(c,selected_client);']
			analysis += ['VS::Http::client client=VS::Http::create_client(c);']
		if 'WebSocket' in selected:
			runtime += ['VS::WebSocket::options options=VS::WebSocket::make_options();']
			analysis += ['VS::WebSocket::options options=VS::WebSocket::make_options();']
		if 'Network' in selected and 'Boost' in selected:
			runtime += ['c.shutdown();']
		for name, source, suffix in (('run.vs', runtime, []), ('analysis.vs', analysis, ['--analysis'])):
			path = work / name
			path.write_text('\n'.join(source + ['return 0;}']), encoding='utf-8')
			subprocess.run([str(tool), 'run', str(work), str(path), *suffix], check=True)
		p2p_test = None
		if 'P2P' in selected and 'DataChannel' in selected:
			p2p_test = work / 'p2p.vs'
			p2p_source = repo / 'Modules/Network/VeroScriptP2P/Resources/Tests/PeerExchange.vs'
			p2p_test.write_text(p2p_source.read_text(encoding='utf-8') +
				'\nint main() { return p2p_round_trip("", "datachannel"); }\n', encoding='utf-8')
			for arguments in (['--analysis'], []):
				subprocess.run([str(tool), 'run', str(work), str(p2p_test), *arguments], check=True, timeout=30)
		defaults = {}
		for path in archives.values():
			with zipfile.ZipFile(path) as reader:
				manifest = json.loads(reader.read('veroscript-package.json'))
			for backend in manifest['entries'].get('backends', []):
				defaults[backend['service']] = {'backend': backend['id']}
		if defaults:
			requirements['services'] = defaults
			(work / 'veroscript-project.json').write_text(json.dumps(requirements), encoding='utf-8')
			command('install', '--offline', '--cache-dir=' + str(work / '.test-cache'))
			subprocess.run([str(tool), 'run', str(work), str(work / 'run.vs')], check=True)
			if p2p_test is not None:
				subprocess.run([str(tool), 'run', str(work), str(p2p_test)], check=True, timeout=30)
		# Validate the installed state after both native loading and catalog-only analysis.
		command('verify')
		if 'Json' in selected:
			command('disable', 'vs-json')
			command('enable', 'vs-json')
			command('uninstall', 'vs-json')
			# Restore the explicit local source after uninstall removes the root.
			(work / 'veroscript-project.json').write_text(json.dumps(requirements), encoding='utf-8')
			command('install', '--offline', '--cache-dir=' + str(work / '.test-cache'))
			subprocess.run([str(tool), 'run', str(work), str(work / 'run.vs')], check=True)
		if set(selected).intersection(('Http', 'WebSocket', 'P2P')):
			result = subprocess.run([str(tool), 'command', 'disable', 'vs-network', '--path=' + str(work)],
									capture_output=True, text=True, encoding='utf-8')
			if result.returncode == 0 or 'disabled-dependency' not in result.stderr:
				raise ValueError('Disabling the shared Network dependency must fail explicitly')
			# A protocol archive alone cannot invent an offline source for Network.
			missing = work / 'missing dependency'
			missing.mkdir()
			protocol = next(name for name in ('Http', 'WebSocket', 'P2P') if name in selected)
			dependency = dict(requirements['dependencies'][MODULE_PACKAGE_NAMES[protocol]])
			dependency['archive'] = '../' + dependency['archive']
			subset = {**requirements, 'dependencies': {MODULE_PACKAGE_NAMES[protocol]: dependency}}
			(missing / 'veroscript-project.json').write_text(json.dumps(subset), encoding='utf-8')
			result = subprocess.run([str(tool), 'command', 'install', '--offline', '--path=' + str(missing),
									 '--cache-dir=' + str(missing / 'cache')], capture_output=True, text=True, encoding='utf-8')
			if result.returncode == 0:
				raise ValueError('Missing offline Network source must prevent installation')
		command('verify')
		if reuse_tool:
			verify_cross_core_consumers(tool, Path(reuse_tool).resolve(), work, requirements, archives.values())
		else:
			for business in reversed(FEATURE_MODULE_BUSINESSES):
				if business in archives:
					command('uninstall', MODULE_PACKAGE_NAMES[business], '--offline')
			command('verify')
		print('Official module packages: installation, locked offline reuse, execution, analysis and removal passed')
	return gui_project


def verify_cross_core_consumers(original_tool, new_tool, work, requirements, archives):
	"""Exercise actual independent Cores while retaining the original package bytes."""
	import zipfile
	def run(tool, *arguments, error=None):
		result = subprocess.run([str(tool), *map(str, arguments)], cwd=work, capture_output=True,
			text=True, encoding='utf-8', timeout=120)
		if error is not None:
			if not result.returncode or error not in result.stderr:
				raise ValueError(f'Expected {error} for {arguments}: {result.stdout}{result.stderr}')
		elif result.returncode:
			raise ValueError(f'{tool.name} {arguments}: {result.stdout}{result.stderr}')
		return result.stdout
	before = json.loads(run(original_tool, 'target'))
	after = json.loads(run(new_tool, 'target'))
	if (any(before[field] != after[field] for field in ('os', 'arch', 'environment'))
			or before['coreBuild'] == after['coreBuild']):
		raise ValueError('Cross-Core acceptance requires distinct Core builds for the same target')
	modules = {}
	for path in archives:
		with zipfile.ZipFile(path) as reader:
			manifest = json.loads(reader.read('veroscript-package.json'))
		modules[manifest['name']] = (manifest, digest(path))
		if manifest['entries']['native'][0]['coreBuild'] != before['coreBuild']:
			raise ValueError(f'Unexpected original Core provenance: {path}')
	verify_installable_runtime(modules, before)
	lock = work / 'veroscript.lock'
	state = work / '.veroscript/state.json'
	old_lock = lock.read_bytes()
	old_state = state.read_bytes()
	install = ('command', 'install', '--offline', '--path=' + str(work), '--cache-dir=' + str(work / '.test-cache'))
	if any(manifest['target'].get('coreBuild') for manifest, _ in modules.values()):
		run(new_tool, *install, error='target-unavailable')
		if lock.read_bytes() != old_lock or state.read_bytes() != old_state:
			raise ValueError('Failed Core build comparison modified the original environment')
		return
	if before['core'] == after['core'] or before['abis'][COMPAT_ABI] != after['abis'][COMPAT_ABI]:
		raise ValueError('Cross-Core reuse requires distinct versions with a matching compatibility ABI')
	verify_installable_runtime(modules, after)
	original_deployment = work / 'original-deployment'
	run(original_tool, 'command', 'deploy', '--path=' + str(work), '--output=' + str(original_deployment))
	run(new_tool, 'run', original_deployment, work / 'run.vs', error='deployment-target')
	run(new_tool, *install, '--locked', error='locked-change')
	if lock.read_bytes() != old_lock or state.read_bytes() != old_state:
		raise ValueError('Failed lock upgrade modified the original environment')
	# An installed snapshot with verified receipts can outlive its download.
	local_sources = [(path, path.with_suffix('.saved')) for path in archives]
	try:
		for path, saved in local_sources:
			path.rename(saved)
		run(new_tool, *install)
	finally:
		for path, saved in local_sources:
			if saved.is_file():
				saved.rename(path)
	old, new = json.loads(old_lock), json.loads(lock.read_bytes())
	if old['packages'] != new['packages'] or new['target']['coreBuild'] != after['coreBuild']:
		raise ValueError('Core upgrade changed the resolved archive identities or retained the old target')
	run(new_tool, 'command', 'verify', '--path=' + str(work))
	run(new_tool, 'run', work, work / 'run.vs')
	run(new_tool, 'run', work, work / 'analysis.vs', '--analysis')
	deployment = work / 'reused-deployment'
	run(new_tool, 'command', 'deploy', '--path=' + str(work), '--output=' + str(deployment))
	shutil.copy2(work / 'run.vs', deployment / 'run.vs')
	run(new_tool, 'run', deployment, deployment / 'run.vs')
	fresh = work / 'fresh-new-core'
	fresh.mkdir()
	project = {**requirements, 'dependencies': {name: {**spec, 'archive': '../' + spec['archive']}
		for name, spec in requirements['dependencies'].items()}}
	(fresh / 'veroscript-project.json').write_text(json.dumps(project), encoding='utf-8')
	run(new_tool, 'command', 'install', '--offline', '--path=' + str(fresh), '--cache-dir=' + str(work / '.test-cache'))
	shutil.copy2(work / 'run.vs', fresh / 'run.vs')
	run(new_tool, 'run', fresh, fresh / 'run.vs')
	for business in reversed(FEATURE_MODULE_BUSINESSES):
		name = MODULE_PACKAGE_NAMES[business]
		if name in modules:
			run(new_tool, 'command', 'uninstall', name, '--offline', '--path=' + str(fresh))
	run(new_tool, 'command', 'verify', '--path=' + str(fresh))
	for path in archives:
		with zipfile.ZipFile(path) as reader:
			manifest = json.loads(reader.read('veroscript-package.json'))
			entry = manifest['entries']['native'][0]
			raw = work / 'raw' / manifest['name']
			raw.mkdir(parents=True)
			# Keep SONAME aliases and relative library lookup paths from the package.
			for member in reader.namelist():
				if is_shared_library(Path(member)):
					output = raw / member
					output.parent.mkdir(parents=True, exist_ok=True)
					output.write_bytes(reader.read(member))
			library = raw / entry['path']
			run(new_tool, 'describe', library, manifest['name'], digest(library), raw / 'catalog.json',
				error='ABI/build/platform mismatch')
		if digest(path) != modules[manifest['name']][1]:
			raise ValueError(f'Cross-Core test changed an archive: {path}')
	if any('vs-network' in manifest.get('extensions', {}).get(NATIVE_DEPENDENCIES, {}) for manifest, _ in modules.values()):
		network = work / 'wrong-native-dependency.vspkg'
		shutil.copy2(work / requirements['dependencies']['vs-network']['archive'], network)
		with zipfile.ZipFile(network, 'a') as archive:
			archive.comment = b'Same module version, different archive identity'
		wrong_project = {**requirements, 'dependencies': {**requirements['dependencies'], 'vs-network': {
			**requirements['dependencies']['vs-network'], 'archive': network.name, 'sha256': digest(network)}}}
		project_file = work / 'veroscript-project.json'
		original_project = project_file.read_bytes()
		updated_lock, updated_state = lock.read_bytes(), state.read_bytes()
		try:
			project_file.write_text(json.dumps(wrong_project), encoding='utf-8')
			run(new_tool, *install, error='dependency-conflict')
			if lock.read_bytes() != updated_lock or state.read_bytes() != updated_state:
				raise ValueError('Rejected dependency archive modified the installed environment')
		finally:
			project_file.write_bytes(original_project)
		run(new_tool, 'command', 'verify', '--path=' + str(work))
	print(f'Original module archives accepted by Core {before["core"]} and Core {after["core"]} ({len(modules)} archives)')
