# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Installable GUI resources/providers for hosts exposing the foundation services.

The SDK archives remain complete development products. These packages deploy
runtime data and optional providers; they never embed a private Core or replace
the GUI adapter explicitly selected by the embedding host.
"""
import json
from contextlib import nullcontext
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

from veroscript_package_format import package_manifest_format
from veroscript_module_packages import NATIVE_DEPENDENCIES, shared_files
from veroscript_products import ALL_FOUNDATION_PACKAGE_NAMES, FOUNDATION_PACKAGE_NAMES, verify_module_payload
from veroscript_release import TARGETS, digest, native_identity, scratch_directory, verify_windows_runtime, version as release_version

PROVIDERS = {'Gui': 'VeroScriptGuiToolsModule', 'Sdl3': 'VeroScriptSdl3',
			 'Stb': 'VeroScriptStbModule', 'FontBackend': 'VeroScriptFontBackendModule',
			 'RmlUi': 'VeroScriptRmlUiModule'}
ENTRY_IDS = {'Gui': 'veroscript-gui-tools', 'FontBackend': 'veroscript-font-backend',
			 **{key: 'veroscript-' + key.lower() for key in ('Sdl3', 'Stb', 'RmlUi')}}
GUI_PUBLIC_MODULES = {'VeroScriptGui.vs': 'share/VeroScriptGui/Resources/Scripts/VeroScriptGui.vs'}
GUI_COMMAND_LINE = {'commands': ['gui-check', 'gui-compile', 'gui-preview'],
					'compileOnly': ['gui-check', 'gui-compile']}
GUI_SOURCE_EXTENSIONS = {'.vswml': ['VeroScriptGui.vs']}
GUI_ANALYSIS_IMPORTS = {'Gui': ['VeroScriptGui.vs']}
GUI_BACKEND_OPTIONS = {f'{service}-backend': service for service in
					   ('platform', 'graphics', 'gui', 'image', 'font', 'text-layout')}
GUI_PREPARATION = {'service': 'application-prepare', 'id': 'gui', 'module': ENTRY_IDS['Gui']}


def gui_has_package_adapter(package_version):
	return tuple(map(int, release_version(package_version).split('.'))) >= (0, 3, 1)


def native_roles(business, package_version):
	if business == 'Gui':
		return ['bindings', 'compiler', 'provider', 'cli'] if gui_has_package_adapter(package_version) else ['cli']
	return ['bindings', 'provider'] if business in {'Sdl3', 'FontBackend'} else ['provider']


def verify_gui_package_adapter(entries, native, read):
	if (entries.get('modules') != GUI_PUBLIC_MODULES or entries.get('backendOptions') != GUI_BACKEND_OPTIONS
			or native.get('commandLine') != GUI_COMMAND_LINE
			or native.get('sourceExtensions') != GUI_SOURCE_EXTENSIONS
			or native.get('analysisImports') != GUI_ANALYSIS_IMPORTS or native.get('analysisSafe') is not True
			or entries.get('backends') != [GUI_PREPARATION]):
		raise ValueError('Installable GUI adapter declarations mismatch')
	if not all(read(path).strip() for path in GUI_PUBLIC_MODULES.values()):
		raise ValueError('Installable GUI package requires a public script module')
	catalog = json.loads(read(native['catalog']))
	if (catalog.get('version') != 1 or not any(entry.get('name') == 'VS.Gui.__NativeWidget' and entry.get('members')
			for entry in catalog.get('types', []))):
		raise ValueError('Installable GUI package requires a nonempty GUI binding catalog')


def native_path(business, target):
	base = PROVIDERS[business]
	return 'bin/' + base + '.dll' if target.startswith('win-') else 'lib/lib' + base + (
		'.dylib' if target.startswith('macos-') else '.so')


def create_installable_foundation(repo, roots, destination, versions, target, tool):
	from veroscript_tool_runner import output as tool_output, run as tool_run
	context = json.loads(tool_output(tool,'target'))
	if (context['os'], context['arch']) != TARGETS[target]:
		raise ValueError('Foundation package tool target mismatch')
	archives = {}
	for business in ALL_FOUNDATION_PACKAGE_NAMES:
		if business not in roots:
			continue
		sdk = roots[business]
		metadata = json.loads((sdk / 'veroscript-module.json').read_text(encoding='utf-8'))
		with tempfile.TemporaryDirectory(prefix='veroscript-foundation-installable-', dir=scratch_directory(repo)) as temporary:
			stage = Path(temporary)
			for path in shared_files(sdk, aliases=True):
				output = stage / path.relative_to(sdk)
				output.parent.mkdir(parents=True, exist_ok=True)
				shutil.copy2(path, output)
			for directory in ('licenses', 'share', 'bin/licenses', 'lib/licenses'):
				if (sdk / directory).is_dir():
					shutil.copytree(sdk / directory, stage / directory)
			for name in ('LICENSE', 'veroscript-module.json'):
				shutil.copy2(sdk / name, stage / name)
			if business == 'CEF':
				helper_name = 'VeroScriptCefHelper.exe' if target.startswith('win-') else 'VeroScriptCefHelper'
				helper = sdk / 'bin' / helper_name
				if helper.is_file():
					(stage / 'bin').mkdir(parents=True, exist_ok=True)
					shutil.copy2(helper, stage / 'bin' / helper_name)
				bin_dir = sdk / 'bin'
				if bin_dir.is_dir():
					for resource in sorted(bin_dir.iterdir()):
						if resource.is_file() and resource.suffix.lower() in {'.bin', '.pak', '.dat'}:
							(stage / 'bin').mkdir(parents=True, exist_ok=True)
							shutil.copy2(resource, stage / 'bin' / resource.name)
					if (bin_dir / 'locales').is_dir():
						shutil.copytree(bin_dir / 'locales', stage / 'bin/locales', dirs_exist_ok=True)
				if (sdk / 'locales').is_dir():
					shutil.copytree(sdk / 'locales', stage / 'locales', dirs_exist_ok=True)
				cef_framework = sdk / 'lib' / 'Chromium Embedded Framework.framework'
				if cef_framework.is_dir():
					shutil.copytree(cef_framework, stage / 'lib' / 'Chromium Embedded Framework.framework',
									symlinks=True, dirs_exist_ok=True)
			entries = {'libraries': []}
			native = None
			if business in PROVIDERS:
				library = native_path(business, target)
				catalog = stage / 'catalog/bindings.json'
				catalog.parent.mkdir()
				descriptor = json.loads(tool_output(tool,'describe',sdk/library,ALL_FOUNDATION_PACKAGE_NAMES[business],digest(sdk/library),catalog))
				if (descriptor['id'] != ENTRY_IDS[business] or descriptor['componentVersion'] != versions[business]
						or descriptor['target'] != context or descriptor['coreBuild'] != context['coreBuild']
						or descriptor['abi'] != context['abis']['native-extension']
						or descriptor['roles'] != native_roles(business, versions[business])):
					raise ValueError('Foundation module descriptor mismatch: ' + business)
				native = {'id': descriptor['id'], 'path': library, 'linkage': 'dynamic',
						  'componentVersion': descriptor['componentVersion'], 'roles': descriptor['roles'],
						  'catalog': 'catalog/bindings.json', 'libraries': []}
				entries['native'] = [native]
				entries['backends'] = descriptor['backends']
				if business == 'Gui' and gui_has_package_adapter(versions[business]):
					entries['modules'] = GUI_PUBLIC_MODULES
					entries['backendOptions'] = GUI_BACKEND_OPTIONS
					native['commandLine'] = GUI_COMMAND_LINE
					native['sourceExtensions'] = GUI_SOURCE_EXTENSIONS
					native['analysisImports'] = GUI_ANALYSIS_IMPORTS
					native['analysisSafe'] = True
					verify_gui_package_adapter(entries, native, lambda path: (stage / path).read_bytes())
			for index, path in enumerate(shared_files(sdk)):
				relative = path.relative_to(sdk).as_posix()
				if native and path.resolve() == (sdk / native['path']).resolve():
					continue
				entries['libraries'].append({'id': f'runtime-{index}', 'path': relative, 'linkage': 'dynamic'})
			if native:
				native['libraries'] = [item['id'] for item in entries['libraries']]
			dependencies = {ALL_FOUNDATION_PACKAGE_NAMES[key]: {'version': value, 'usage': ['runtime', 'compile']}
							for key, value in metadata['dependencies'].items() if key in ALL_FOUNDATION_PACKAGE_NAMES}
			pins = {}
			for key, selected_version in metadata['dependencies'].items():
				if key not in ALL_FOUNDATION_PACKAGE_NAMES:
					continue
				selected = archives.get(key)
				if selected is None or selected[:2] != (selected_version, metadata['dependencyBuildIds'][key]):
					raise ValueError(f'Foundation runtime dependency build mismatch: {business}/{key}')
				pins[ALL_FOUNDATION_PACKAGE_NAMES[key]] = selected[2]
			resources = {}
			resource_root = stage / 'share' / ('VeroScript' + business) / 'Resources'
			if resource_root.is_dir():
				for group in sorted(resource_root.iterdir()):
					if group.is_dir():
						resources[group.name.lower()] = group.relative_to(stage).as_posix()
			manifest = {'format': 'veroscript-package', 'formatVersion': package_manifest_format(),
						'name': ALL_FOUNDATION_PACKAGE_NAMES[business], 'version': versions[business],
						'description': 'VeroScript ' + business + ' runtime resources and optional native providers.',
						'licenseFile': 'LICENSE',
						'target': {key: context[key] for key in ('os', 'arch', 'environment')},
						'entries': entries, 'resources': resources, 'dependencies': dependencies}
			if native or entries['libraries']:
				manifest['requires'] = {'core': context['core']}
				manifest['target']['coreBuild'] = context['coreBuild']
			if native:
				manifest['target']['abis'] = {'native-extension': context['abis']['native-extension']}
			if pins:
				manifest['extensions'] = {NATIVE_DEPENDENCIES: pins}
			(stage / 'veroscript-package.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
			verify_module_payload(p.relative_to(stage).as_posix() for p in stage.rglob('*') if p.is_file())
			archive = destination / 'modules' / f'{ALL_FOUNDATION_PACKAGE_NAMES[business]}-{versions[business]}-{target}.vspkg'
			tool_run(tool,'command','pack',stage,'--output='+str(archive))
			archives[business] = (versions[business], metadata['payloadId'], digest(archive))


def verify_installable_foundation(entries, business, version, target):
	verify_module_payload(entries)
	if any(path.startswith(('include/', 'lib/cmake/')) or Path(path).suffix.lower() in {'.a', '.lib', '.pc'} for path in entries):
		raise ValueError('SDK-only content in installable foundation package')
	try:
		manifest = json.loads(entries['veroscript-package.json'][0])
		metadata = json.loads(entries['veroscript-module.json'][0])
		if (manifest.get('format') != 'veroscript-package' or manifest.get('formatVersion') != package_manifest_format()
				or manifest.get('name') != ALL_FOUNDATION_PACKAGE_NAMES[business] or manifest.get('version') != version
				or (manifest['target'].get('os'), manifest['target'].get('arch')) != TARGETS[target]
				or not manifest['target'].get('environment')
				or metadata.get('business') != business or metadata.get('version') != version or metadata.get('target') != target
				or metadata.get('name') != manifest['name'] or not re.fullmatch('[0-9a-f]{64}', metadata.get('payloadId', ''))
				or manifest.get('licenseFile') != 'LICENSE' or not entries['LICENSE'][0]):
			raise ValueError('Installable foundation identity mismatch')
		expected = {ALL_FOUNDATION_PACKAGE_NAMES[key]: {'version': value, 'usage': ['runtime', 'compile']}
					for key, value in metadata['dependencies'].items() if key in ALL_FOUNDATION_PACKAGE_NAMES}
		if manifest.get('dependencies') != expected:
			raise ValueError('Installable foundation dependencies mismatch')
		libraries = manifest['entries']['libraries']
		if (business in PROVIDERS or libraries) and (not re.fullmatch('[0-9a-f]{64}', manifest['target'].get('coreBuild', ''))
				or not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', manifest.get('requires', {}).get('core', ''))):
			raise ValueError('Foundation native payload requires its exact Core version and build')
		pins = manifest.get('extensions', {}).get(NATIVE_DEPENDENCIES)
		if pins is not None and (not isinstance(pins, dict) or not pins or pins.keys() != expected.keys()
				or any(not isinstance(value, str) or not re.fullmatch('[0-9a-f]{64}', value) for value in pins.values())):
			raise ValueError('Installable foundation dependency archive identities mismatch')
		if (len({item['id'] for item in libraries}) != len(libraries)
				or any(item.get('linkage') != 'dynamic' or not entries[item['path']][0] for item in libraries)):
			raise ValueError('Invalid installable foundation runtime library')
		if business in PROVIDERS:
			native = manifest['entries']['native']
			if (len(native) != 1 or native[0].get('id') != ENTRY_IDS[business]
					or native[0].get('path') != native_path(business, target)
					or native[0].get('componentVersion') != version or native[0].get('linkage') != 'dynamic'
						or native[0].get('roles') != native_roles(business, version)
					or native[0].get('libraries') != [item['id'] for item in libraries]
					or not entries[native[0]['path']][0] or not manifest['target'].get('abis', {}).get('native-extension')
					or json.loads(entries[native[0]['catalog']][0]).get('version') != 1):
				raise ValueError('Installable foundation native entry mismatch')
			backends = manifest['entries']['backends']
			if any(item.get('module') != native[0]['id'] for item in backends):
				raise ValueError('Invalid installable foundation provider reference')
			if business == 'Gui':
				if gui_has_package_adapter(version):
					verify_gui_package_adapter(manifest['entries'], native[0], lambda path: entries[path][0])
				elif backends:
					raise ValueError('Invalid legacy installable GUI provider reference')
			elif not backends:
				raise ValueError('Missing installable foundation providers')
		for path, (data, _) in entries.items():
			if data.startswith((b'MZ', b'\x7fELF', b'\xcf\xfa\xed\xfe', b'\xfe\xed\xfa\xcf')):
				if native_identity(data[:4096]) != TARGETS[target]:
					raise ValueError('Installable foundation native target mismatch: ' + path)
		for key in metadata.get('payloadFiles', {}):
			if key.startswith('licenses/') and not entries.get(key, (b'', 0))[0]:
				raise ValueError('Missing installable foundation license: ' + key)
		if business in {'Font', 'RmlUi'}:
			from veroscript_foundation import verify_unicode_notices
			verify_unicode_notices(entries, label=f'{ALL_FOUNDATION_PACKAGE_NAMES[business]} package')
		if business == 'CEF':
			helper_path = 'bin/VeroScriptCefHelper.exe' if target.startswith('win-') else 'bin/VeroScriptCefHelper'
			has_cef_sdk_runtime = any(
				Path(path).name in {'libcef.dll', 'libcef.so'}
				or path.startswith('lib/Chromium Embedded Framework.framework/')
				for path in entries
			)
			if helper_path in entries and not entries[helper_path][0]:
				raise ValueError('Empty CEF helper executable in installable package')
			if has_cef_sdk_runtime and not entries.get(helper_path, (b'', 0))[0]:
				raise ValueError('Installable CEF package with CEF runtime requires ' + helper_path)
		if target.startswith('win-') and (business in PROVIDERS or libraries):
			verify_windows_runtime(entries, TARGETS[target])
		return metadata
	except (KeyError, TypeError, IndexError) as error:
		raise ValueError('Missing/invalid installable foundation metadata') from error


def _prepare_foundation_project(candidate, selected, destination, tool):
	from veroscript_business_release import artifact_business
	work = Path(destination)
	work.mkdir(parents=True, exist_ok=True)
	project = work / 'project'
	project.mkdir()
	requirements = {'format': 'veroscript-project', 'formatVersion': '0.1.1', 'name': 'foundation-consumer',
					'version': '0.1.1', 'dependencies': {}, 'services': {}}
	for business in selected:
		matches = [path for path in (candidate / 'modules').glob('*.vspkg') if artifact_business(path.name) == business]
		if len(matches) != 1:
			raise ValueError('Missing/ambiguous installable foundation package: ' + business)
		local = work / matches[0].name
		shutil.copy2(matches[0], local)
		with zipfile.ZipFile(local) as reader:
			manifest = json.loads(reader.read('veroscript-package.json'))
		requirements['dependencies'][manifest['name']] = {'version': manifest['version'],
			'archive': '../' + local.name, 'sha256': digest(local)}
		for backend in manifest['entries'].get('backends', []):
			requirements['services'][backend['service']] = {'backend': backend['id']}
	configuration = project / 'veroscript-project.json'
	configuration.write_text(json.dumps(requirements), encoding='utf-8')
	cache = work / 'cache'
	def command(*arguments):
		subprocess.run([str(tool), 'command', *map(str, arguments), '--path=' + str(project),
						'--cache-dir=' + str(cache)], check=True, timeout=120)
	command('install', '--offline')
	return work, project, requirements, configuration, command


def verify_installable_foundation_consumers(repo, candidate, builds, selected, target, supplied_tool=None,
											fixture_root=None):
	from veroscript_module_packages import package_tool
	tool = package_tool(builds, supplied_tool)
	with tempfile.TemporaryDirectory(prefix='veroscript-gui-installed-空间 ', dir=scratch_directory(repo)) as temporary:
		work, project, requirements, configuration, command = _prepare_foundation_project(
			candidate, selected, temporary, tool)
		for ext_business in ('GuiMedia', 'GuiCEF', 'GuiWebView'):
			if ext_business in selected:
				ext_pkg = ALL_FOUNDATION_PACKAGE_NAMES[ext_business]
				lib_name = (f'VeroScript{ext_business}Module.dll' if target.startswith('win-') else
							f'libVeroScript{ext_business}Module.' + ('dylib' if target.startswith('macos-') else 'so'))
				installed_libs = [p for p in (project / '.veroscript').rglob(lib_name) if p.is_file()]
				if not installed_libs:
					raise ValueError(f'Installed {ext_pkg} package is missing {lib_name}')
				ext_resources = [p for p in (project / '.veroscript').rglob(f'VeroScript{ext_business}/Resources') if p.is_dir()]
				if not ext_resources:
					raise ValueError(f'Installed {ext_pkg} package is missing runtime resources')
		command('verify')
		# Recreate a missing environment from its exact lock and explicit local
		# archives without registry access. No process retains the old environment.
		(project / '.veroscript').rename(project / 'saved-environment')
		command('install', '--offline', '--locked')
		source = project / 'run.vs'
		source.write_text('int main(){return 0;}', encoding='utf-8')
		output = subprocess.check_output([str(tool), 'run', str(project), str(source), '--providers'],
										 text=True, encoding='utf-8', timeout=120)
		for service, selection in requirements['services'].items():
			if f'provider {service}/{selection["backend"]}' not in output:
				raise ValueError('Installed provider was not instantiated: ' + service)
		subprocess.run([str(tool), 'run', str(project), str(source), '--analysis'], check=True, timeout=120)
		if 'Gui' in selected:
			cli_name = 'veroscript.exe' if target.startswith('win-') else 'veroscript'
			cli = next((build / directory / cli_name for build in dict.fromkeys(builds.values())
						for directory in ('bin/Release', 'bin') if (build / directory / cli_name).is_file()), None)
			if not cli:
				raise ValueError('Installable GUI verification needs a matching desktop CLI')
			analysis_source = project / 'gui-analysis.vs'
			analysis_source.write_text('import "VeroScriptGui.vs";\n'
				'void Subscribe(VS::Gui::Button button){'
				'button.AddClicked([](VS::Gui::Button sender)->void{});}\n'
				'void main(){VS::Gui::Widget widget=VS::Gui::Widget::Create();}', encoding='utf-8')
			subprocess.run([str(tool), 'run', str(project), str(analysis_source), '--analysis'],
						   check=True, timeout=600)
			source.write_text('void main(){VS::Gui::Widget w=VS::Gui::Widget::Create().Gap(6);'
							  'auto read_gap=[w]()->double{return w.GetGap();};'
							  'assert(w.GetGap()==6&&read_gap()==6);'
							  'VS::Gui::ListView list=VS::Gui::ListView::Create().SelectedKey("a")'
							  '[{VS::Gui::ListItem::Create().Key("a").Text("Alpha")}];'
							  'list.Initialize();assert(list.GetActualSelectedKey()=="a");'
							  'VS::Gui::ComboBox combo=VS::Gui::ComboBox::Create().SelectedKey("a")'
							  '[{VS::Gui::ListItem::Create().Key("a").Text("Alpha")}];'
							  'combo.Initialize();assert(combo.GetText()=="Alpha");'
							  'VS::Gui::Dialog dialog=VS::Gui::Dialog::Create();'
							  'dialog.Initialize();dialog.Show();dialog.Close("done");'
							  'assert(dialog.GetModal()&&dialog.GetResult()=="done");'
							  'array<string> labels=array<string>();'
							  'for(int64 index=0;index<1000;index++)labels.push(to_string(index));'
							  'VS::Gui::ListView virtualList=VS::Gui::ListView::Create();'
							  'virtualList.SetVirtualItems(labels,28);'
							  'assert(virtualList.GetItemCount()==1000&&virtualList.GetRealizedItemCount()<32);'
							  'virtualList.Dispose();'
							  'dialog.Dispose();combo.Dispose();list.Dispose();w.Dispose();}', encoding='utf-8')
			common = [str(cli), '--path=' + str(project), '--stdlib-path', str(repo / 'VeroScript/Resources/Scripts/stdlib')]
			for arguments in ([str(source)], ['--check', str(source)]):
				subprocess.run([*common, *arguments], check=True, timeout=600)
			if 'RmlUi' in selected:
				subprocess.run([*common, '--gui-backend=rmlui', str(source)], check=True, timeout=600)
				command('disable', 'vs-rmlui')
				failed = subprocess.run([*common, '--gui-backend=rmlui', str(source)], capture_output=True, timeout=120)
				if failed.returncode == 0:
					raise ValueError('Disabled GUI provider remains selectable')
				command('enable', 'vs-rmlui')
				command('uninstall', 'vs-rmlui')
				failed = subprocess.run([*common, '--gui-backend=rmlui', str(source)], capture_output=True, timeout=120)
				if failed.returncode == 0:
					raise ValueError('Uninstalled GUI provider remains selectable')
		for ext_business in ('GuiMedia', 'GuiCEF', 'GuiWebView'):
			if ext_business in selected:
				ext_pkg = ALL_FOUNDATION_PACKAGE_NAMES[ext_business]
				lib_name = (f'VeroScript{ext_business}Module.dll' if target.startswith('win-') else
							f'libVeroScript{ext_business}Module.' + ('dylib' if target.startswith('macos-') else 'so'))
				installed_libs = [p for p in (project / '.veroscript').rglob(lib_name) if p.is_file()]
				if not installed_libs:
					raise ValueError(f'Installed {ext_pkg} package is missing {lib_name}')
				ext_resources = [p for p in (project / '.veroscript').rglob(f'VeroScript{ext_business}/Resources') if p.is_dir()]
				if not ext_resources:
					raise ValueError(f'Installed {ext_pkg} package is missing runtime resources')
		command('verify')
		print('Foundation .vspkg install, offline lock restore, provider creation, GUI use and analysis passed')
	if fixture_root:
		# Keep the IDE acceptance fixture lean with core foundation packages so LSP
		# project preparation does not hash hundreds of megabytes of optional CEF/GStreamer payloads.
		core_foundation = [business for business in selected if business in FOUNDATION_PACKAGE_NAMES]
		_, ide_project, _, _, ide_command = _prepare_foundation_project(candidate, core_foundation, fixture_root, tool)
		ide_command('verify')
		return ide_project
