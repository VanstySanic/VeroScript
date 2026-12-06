# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Exercise the optional root CLI's GUI tasks and ordinary package dispatch."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile
from unittest.mock import patch
from xml.sax.saxutils import escape


# GUI source commands may cold-compile the complete script framework.
COMPILE_TIMEOUT = 600
# Imported and open GUI documents can share a queue of 60-second analysis jobs.
LSP_DIAGNOSTICS_TIMEOUT = 130


def bundle_application_environment(source, destination, deployment):
	with zipfile.ZipFile(source) as archive:
		inventory = json.loads(archive.read('veroscript-app.files.json'))
		files = {entry['path']: (archive.read(entry['path']), entry['mode']) for entry in inventory['files']}
		metadata = json.loads(files['veroscript-app.json'][0])
	metadata['environment'] = {'mode': 'bundled', 'path': 'environment'}
	files['veroscript-app.json'] = json.dumps(metadata).encode('utf-8'), '0644'
	for path in deployment.rglob('*'):
		if path.is_file():
			mode = '0755' if path.stat().st_mode & 0o111 else '0644'
			files['environment/' + path.relative_to(deployment).as_posix()] = path.read_bytes(), mode
	inventory['files'] = [{'path': path, 'bytes': str(len(data)), 'sha256': hashlib.sha256(data).hexdigest(), 'mode': mode}
						  for path, (data, mode) in sorted(files.items())]
	files['veroscript-app.files.json'] = json.dumps(inventory).encode('utf-8'), '0644'
	with zipfile.ZipFile(destination, 'w') as archive:
		for path, (data, mode) in sorted(files.items()):
			entry = zipfile.ZipInfo(path)
			entry.create_system = 3
			entry.external_attr = (0o100000 | int(mode, 8)) << 16
			archive.writestr(entry, data)


def main():
	parser = argparse.ArgumentParser()
	parser.add_argument('--cli', type=Path, required=True)
	parser.add_argument('--stdlib', type=Path, required=True)
	parser.add_argument('--application', choices=('ON', 'OFF'), default='OFF')
	parser.add_argument('--runtime', type=Path)
	parser.add_argument('--sdk-baker', type=Path, help='Use the linked GUI SDK to bake an installed Runtime fixture')
	parser.add_argument('--lsp', type=Path)
	parser.add_argument('--reader-project', type=Path, help='Also analyze an unmodified Reader Theme.vs and Text.vs')
	parser.add_argument('--incompatible-vm', type=Path, help='Exercise a selected VM that cannot load')
	parser.add_argument('--analysis-load-probe', type=Path, help='Probe package analysis for unintended native loads')
	parser.add_argument('--project', type=Path, help='Use an installed GUI project environment')
	parser.add_argument('--fixture', type=Path, help='Read the installed project path from the package test fixture')
	parser.add_argument('--runtime-project', type=Path, help='Use a separate runtime-only deployment environment')
	parser.add_argument('--window-smoke', action='store_true', help='Open, render and close a real window from source and a compiled app')
	parser.add_argument('--scenario', choices=('all', 'source', 'artifact', 'dispatch', 'metadata'), default='all')
	args = parser.parse_args()
	if args.fixture:
		if args.project:
			parser.error('--fixture and --project are mutually exclusive')
		args.project = Path(args.fixture.read_text(encoding='utf-8').strip())
	if args.runtime_project and not args.runtime:
		parser.error('--runtime-project requires --runtime')
	if args.sdk_baker and not args.runtime:
		parser.error('--sdk-baker requires --runtime')
	if args.window_smoke and (not args.project or not args.runtime or args.application != 'ON'):
		parser.error('--window-smoke requires --project, --runtime and --application ON')
	if args.reader_project and not args.lsp:
		parser.error('--reader-project requires --lsp')
	cli = args.cli.resolve()
	stdlib = args.stdlib.resolve()
	project = args.project.resolve(strict=True) if args.project else None
	project_options = ['--path', str(project)] if project else []
	runtime_project = args.runtime_project.resolve(strict=True) if args.runtime_project else project
	runtime_options = ['--path', str(runtime_project)] if runtime_project else []

	def run(arguments, expected=0, cwd=None, root_environment=False, selected_project=None):
		print('GUI CLI command: ' + ' '.join(map(str, arguments)), flush=True)
		selection = (['--path', str(selected_project)] if selected_project else
					 ['--root'] if root_environment else project_options)
		options = [] if arguments[:2] == ['package', 'inspect'] else [*selection, '--stdlib-path', str(stdlib)]
		result = subprocess.run([str(cli), *options, *map(str, arguments)],
								cwd=cwd,
								capture_output=True, text=True, encoding='utf-8', errors='replace',
								timeout=COMPILE_TIMEOUT)
		if (expected is None and not result.returncode) or (expected is not None and result.returncode != expected):
			raise AssertionError(f'{arguments}: {result.returncode}\n{result.stdout}\n{result.stderr}')
		return result

	def run_runtime(arguments):
		print('GUI Runtime command: ' + ' '.join(map(str, arguments)), flush=True)
		result = subprocess.run([str(args.runtime.resolve()), *runtime_options, *map(str, arguments)],
								capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=COMPILE_TIMEOUT)
		if result.returncode:
			raise AssertionError(f'{arguments}: {result.returncode}\n{result.stdout}\n{result.stderr}')
		return result

	def package_command(*arguments, cwd=None):
		result = subprocess.run([str(cli), *map(str, arguments)], cwd=cwd, check=True,
								capture_output=True, text=True, encoding='utf-8', timeout=COMPILE_TIMEOUT)
		return result.stdout

	def install_analysis_fallback(destination):
		destination.mkdir()
		profile = json.loads((project / 'veroscript-project.json').read_text(encoding='utf-8'))
		profile['name'] = 'gui-metadata-analysis'
		profile['dependencies'].pop('vs-rmlui', None)
		profile.get('services', {}).pop('gui', None)
		for dependency in profile['dependencies'].values():
			dependency['archive'] = str((project / dependency['archive']).resolve())
		gui_dependency = profile['dependencies']['vs-gui']
		payload = destination / 'payload'
		with zipfile.ZipFile(gui_dependency['archive']) as archive:
			archive.extractall(payload)
		manifest_path = payload / 'veroscript-package.json'
		manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
		native = manifest['entries']['native'][0]
		native.pop('analysisSafe')
		manifest_path.write_text(json.dumps(manifest), encoding='utf-8')
		archive_path = destination / 'vs-gui-metadata.vspkg'
		package_command('pack', payload, '--output', archive_path, cwd=destination)
		gui_dependency.update(archive=str(archive_path), sha256=hashlib.sha256(archive_path.read_bytes()).hexdigest())
		(destination / 'veroscript-project.json').write_text(json.dumps(profile), encoding='utf-8')
		package_command('install', '--offline', cwd=destination)

	def install_analysis_claim(destination):
		original = json.loads((destination / 'payload/veroscript-package.json').read_text(encoding='utf-8'))
		payload = destination / 'overlap'
		payload.mkdir()
		(payload / 'compiler.lib').write_bytes(b'Catalog-only analysis test fixture')
		(payload / 'catalog.json').write_text('{"version":1}', encoding='utf-8')
		entry = {'id': 'gui-test-claim', 'path': 'compiler.lib', 'linkage': 'static',
				 'roles': ['compiler'], 'componentVersion': original['version'],
				 'catalog': 'catalog.json', 'sourceExtensions': {'.vs': []}}
		manifest = {'format': 'veroscript-package', 'formatVersion': '0.1.1', 'name': 'gui-test-claim',
					'version': original['version'], 'target': original['target'],
					'requires': original['requires'], 'entries': {'native': [entry]}}
		path = payload / 'veroscript-package.json'
		output = destination / 'overlap.vspkg'
		path.write_text(json.dumps(manifest), encoding='utf-8')
		try:
			package_command('pack', payload, '--output', output, cwd=destination)
		except subprocess.CalledProcessError as error:
			if 'cannot claim Core format .vs' not in error.stderr:
				raise
		else:
			raise AssertionError('Package accepted a compiler claim for the Core source format')
		entry['sourceExtensions'] = {'.vswml': []}
		path.write_text(json.dumps(manifest), encoding='utf-8')
		package_command('pack', payload, '--output', output, cwd=destination)
		package_command('install', output, '--offline', cwd=destination)

	def install_unapproved_analysis_probe(destination):
		library = args.analysis_load_probe.resolve(strict=True)
		original = json.loads((destination / 'payload/veroscript-package.json').read_text(encoding='utf-8'))
		payload = destination / 'unapproved'
		payload.mkdir()
		shutil.copy2(library, payload / library.name)
		(payload / 'catalog.json').write_text('{"version":1}', encoding='utf-8')
		entry = {'id': 'gui-test-unapproved', 'path': library.name, 'linkage': 'dynamic',
				 'roles': ['compiler'], 'componentVersion': original['version'], 'analysisSafe': True,
				 'catalog': 'catalog.json', 'sourceExtensions': {'.probe': []}}
		manifest = {'format': 'veroscript-package', 'formatVersion': '0.1.1', 'name': 'gui-test-unapproved',
					'version': original['version'], 'target': original['target'],
					'requires': original['requires'], 'entries': {'native': [entry]}}
		(payload / 'veroscript-package.json').write_text(json.dumps(manifest), encoding='utf-8')
		output = destination / 'unapproved.vspkg'
		package_command('pack', payload, '--output', output, cwd=destination)
		package_command('install', output, '--offline', cwd=destination)
		(destination / 'unapproved.probe').write_text('<Probe/>', encoding='utf-8')
		control_source = destination / 'control.vs'
		control_source.write_text('int main(){return 0;}', encoding='utf-8')
		control = destination / 'control-loaded.txt'
		result = subprocess.run([str(cli), '--path', str(destination), str(control_source)], cwd=destination,
								capture_output=True, timeout=COMPILE_TIMEOUT,
								env={**os.environ, 'VEROSCRIPT_GUI_TEST_LOAD_MARKER': str(control)})
		if not result.returncode or not control.exists() or control.read_bytes() != b'initialized\n':
			raise AssertionError(f'Regular CLI did not exercise the native initializer: {result.stderr!r}')

	with tempfile.TemporaryDirectory(prefix='VeroScriptGuiCli-', dir=project) as temporary:
		root = Path(temporary)
		sources = root / 'sources'
		sources.mkdir()
		page = sources / 'page.vswml'
		page.write_text('<Widget><script>public: double Count=3;</script>'
						'<style src="page.vswcss"/>'
						'<Widget id="part" bind:gap="{ context.Count }"/></Widget>', encoding='utf-8')
		(sources / 'page.vswcss').write_text('#part { padding: 7px; }', encoding='utf-8')
		entry = sources / 'main.vs'
		entry_source = ('import "page.vswml";void main(){'
						'auto root=VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml").Create();'
						'assert(root.GetChild(0).GetGap()==3);')
		entry.write_text(entry_source + '}', encoding='utf-8')
		plain = root / 'plain.vs'
		plain.write_text('class GuiCliState{public:VS::Gui::Observable<double> Value='
						 'VS::Gui::Observable<double>(0.25);};'
						 'void main(){VS::Gui::Widget w=VS::Gui::Widget::Create().Gap(6);'
						 'assert(w.GetGap()==6);GuiCliState state=GuiCliState();'
						 'auto shared=state.Value.AsBinding();'
						 'VS::Gui::ProgressBar first=VS::Gui::ProgressBar::Create().Value(shared);'
						 'assert(first.GetValue()==0.25);state.Value.Set(0.75);'
						 'VS::Gui::ProgressBar second=VS::Gui::ProgressBar::Create().Value(shared);'
						 'assert(second.GetValue()==0.75);}', encoding='utf-8')
		if args.window_smoke:
			window = sources / 'window.vs'
			window.write_text('void main(){auto options=VS::Gui::ApplicationOptions();'
							  'options.Title="GUI package smoke";options.Width=320;options.Height=200;'
							  'options.WaitMilliseconds=0;auto app=VS::Gui::Application(options);'
							  'try{app.SetRoot(VS::Gui::Text::Create().Text("GUI"));app.Tick();assert(app.IsOpen());}'
							  'finally{app.Close();}print("gui-window-smoke");}', encoding='utf-8')
			window_artifact = root / 'window.vsapp'
			if 'gui-window-smoke' not in run(['--gui-backend', 'rmlui', window]).stdout:
				raise AssertionError('GUI source exited before the window smoke checkpoint')
			run(['gui-compile', window, '--output', window_artifact])
			window.unlink()
			result = run_runtime(['--gui-backend', 'rmlui', '--application-file', window_artifact])
			if 'gui-window-smoke' not in result.stdout:
				raise AssertionError('Compiled GUI application exited before the window smoke checkpoint')
		if args.scenario in ('all', 'metadata'):
			# The embedded framework uses the working directory in its source
			# identities. Repeated paths must not exhaust the metadata budget.
			working = root / ('metadata-' + 'nested-' * 14)
			working.mkdir()
			minimal = working / 'hello.vswml'
			minimal.write_text('<Stack><Text Text="Hello, GUI!" /></Stack>', encoding='utf-8')
			run(['gui-check', minimal], cwd=working)
			if args.application == 'ON':
				artifact = working / 'hello.vsapp'
				run(['gui-compile', minimal, '--output', artifact], cwd=working)
				with zipfile.ZipFile(artifact) as container:
					if not {'veroscript-app.json', 'veroscript-app.files.json', 'program/entry.bin'}.issubset(container.namelist()):
						raise AssertionError('Minimal GUI metadata regression did not produce an application container')
				minimal.unlink()
				run(['gui-check', artifact], cwd=working)
				run(['--check', artifact], cwd=working)

		if args.scenario in ('all', 'source'):
			print('GUI CLI source scenario', flush=True)
			if project:
				empty = root / 'without-packages'
				empty.mkdir()
				(empty / 'veroscript-project.json').write_text(json.dumps({
					'format': 'veroscript-project', 'formatVersion': '0.1.1',
					'name': 'gui-absent', 'version': '0.1.1', 'dependencies': {}}), encoding='utf-8')
				subprocess.run([str(cli), 'install', '--path=' + str(empty), '--offline',
								'--cache-dir=' + str(empty / 'cache')], check=True, timeout=COMPILE_TIMEOUT)
				plain_without_package = empty / 'plain.vs'
				plain_without_package.write_text('void main(){print("plain-runtime-smoke");}', encoding='utf-8')
				if 'gui-compile' in run(['--help'], selected_project=empty).stdout:
					raise AssertionError('The base Runtime must expose no GUI commands before selecting the installed project')
				if 'plain-runtime-smoke' not in run([plain_without_package], selected_project=empty).stdout:
					raise AssertionError('Plain script failed in a project without GUI')
				without_gui = empty / 'gui.vs'
				without_gui.write_text('import "VeroScriptGui.vs";void main(){}', encoding='utf-8')
				run(['--check', without_gui], expected=None, selected_project=empty)
				run(['gui-check', without_gui], expected=None, selected_project=empty)
				standalone = root / 'standalone.vs'
				standalone.write_text('void main(){print("plain-runtime-smoke");}', encoding='utf-8')
				if 'plain-runtime-smoke' not in run([standalone]).stdout:
					raise AssertionError('Plain script stopped working after GUI package selection')
				if args.fixture:
					with tempfile.TemporaryDirectory(prefix='gui-disabled-', dir=project.parent) as inactive:
						inactive = Path(inactive)
						profile = json.loads((project / 'veroscript-project.json').read_text(encoding='utf-8'))
						profile.update(name='gui-disabled', services={})
						(inactive / 'veroscript-project.json').write_text(json.dumps(profile), encoding='utf-8')
						def manage(*command):
							subprocess.run([str(cli), *command, '--path=' + str(inactive), '--offline',
											'--cache-dir=' + str(project.parent / 'cache')],
										   check=True, timeout=COMPILE_TIMEOUT)
						manage('install')
						if 'vs-rmlui' in profile['dependencies']:
							manage('disable', 'vs-rmlui')
						manage('disable', 'vs-gui')
						shutil.copy2(plain_without_package, inactive / 'plain.vs')
						shutil.copy2(without_gui, inactive / 'gui.vs')
						if 'plain-runtime-smoke' not in run([inactive / 'plain.vs'], selected_project=inactive).stdout:
							raise AssertionError('Plain script stopped working with GUI disabled')
						run(['--check', inactive / 'gui.vs'], expected=None, selected_project=inactive)
						run(['gui-check', inactive / 'gui.vs'], expected=None, selected_project=inactive)
						if args.incompatible_vm:
							library = args.incompatible_vm.resolve(strict=True)
							vm_source = root / 'vm-package'
							vm_source.mkdir()
							shutil.copy2(library, vm_source / library.name)
							environment = json.loads(package_command('env', '--json', cwd=inactive))['target']
							target = {key: environment[key] for key in ('os', 'arch', 'environment', 'coreBuild')}
							target['abis'] = {'vm': environment['abis']['vm']}
							(vm_source / 'veroscript-package.json').write_text(json.dumps({
								'format': 'veroscript-package', 'formatVersion': '0.1.1', 'name': 'gui-test-vm',
								'version': '0.1.1', 'target': target,
								'entries': {'backends': [{'service': 'vm', 'id': 'gui-test-vm',
														 'contract': 'vm', 'path': library.name}]}
							}), encoding='utf-8')
							archive = root / 'vm.vspkg'
							package_command('pack', vm_source, '--output', archive, cwd=inactive)
							manage('enable', 'vs-gui')
							manage('install', archive)
							path = inactive / 'veroscript-project.json'
							settings = json.loads(path.read_text(encoding='utf-8'))
							settings.setdefault('services', {})['vm'] = {'backend': 'gui-test-vm'}
							path.write_text(json.dumps(settings), encoding='utf-8')
							shutil.copytree(sources, inactive / 'sources')
							for source in ('plain.vs', 'sources/page.vswml'):
								run(['gui-check', inactive / source], selected_project=inactive)
								if args.application == 'ON':
									output = inactive / (Path(source).stem + '.vsapp')
									run(['gui-compile', inactive / source, '--output', output],
										selected_project=inactive)
							explicit = run(['--vm-backend=gui-test-vm', 'gui-check', inactive / 'plain.vs'],
										   expected=None, selected_project=inactive)
							if 'ABI is incompatible' not in explicit.stderr:
								raise AssertionError(explicit.stderr)
							(inactive / 'needs-vm.vs').write_text('import compiler "./extension.vs";int main(){return 0;}',
																encoding='utf-8')
							(inactive / 'extension.vs').write_text('int main(){return 0;}', encoding='utf-8')
							dependency = run(['gui-check', inactive / 'needs-vm.vs'], expected=None, selected_project=inactive)
							if 'ABI is incompatible' not in dependency.stderr:
								raise AssertionError(dependency.stderr)
				if args.lsp:
					tooling_tests = Path(__file__).resolve().parents[5] / 'VeroScriptTooling/Private/Tests'
					sys.path.insert(0, str(tooling_tests))
					from VeroScriptLspProjectEnvironmentTests import (
						Wire, ask, definition, diagnostics, initialize, open_document, point, wait_for)
					client = Wire(args.lsp.resolve(), project)
					try:
						initialize(client, [project, empty])
						client.send('initialized')
						empty_uri = open_document(client, plain_without_package,
							plain_without_package.read_text(encoding='utf-8'))
						diagnostics(client, empty_uri, lambda items: not items)
						def check_public_types(path, source):
							uri = open_document(client, path, source)
							diagnostics(client, uri, lambda items: not items, timeout=LSP_DIAGNOSTICS_TIMEOUT)
							for name, target in {'Widget': 'Gui/Widget.vs', 'Text': 'Gui/Controls.vs'}.items():
								qualified = f'VS::Gui::{name}'
								offset = source.index(qualified) + len('VS::Gui::') + 1
								locations = ask(client, 'textDocument/definition', {
									'textDocument': {'uri': uri}, 'position': point(source, offset)})
								if len(locations) != 1 or not locations[0]['uri'].endswith(target):
									raise AssertionError(f'{qualified} did not resolve to its installed GUI declaration: {locations}')
							return uri

						theme_source = ('namespace Reader::UI {\n'
							'export void Contents(VS::Gui::Widget parent, VS::Gui::Widget... items) '
							'{ parent.SetChildren(items); }\n'
							'export VS::Gui::Text Label(string text) '
							'{ return VS::Gui::Text::Create().Text(text).FontSize(14); }\n}')
						theme_uri = check_public_types(root / 'reader-theme.vs', theme_source)
						setter = point(theme_source, theme_source.index('.Text(text)') + 2)
						locations = ask(client, 'textDocument/definition', {
							'textDocument': {'uri': theme_uri}, 'position': setter})
						keys = {(location['uri'], json.dumps(location['range'], sort_keys=True)) for location in locations}
						controls_ranges = {span for uri, span in keys if uri.endswith('Gui/Controls.vs')}
						if len(keys) != len(locations) or len(controls_ranges) < 2:
							raise AssertionError(f'Text setter did not return distinct installed definitions: {locations}')
						if args.reader_project:
							reader = args.reader_project.resolve(strict=True)
							(root / 'UI').mkdir()
							shutil.copy2(reader / 'Text.vs', root / 'Text.vs')
							theme = Path(shutil.copy2(reader / 'UI/Theme.vs', root / 'UI/Theme.vs'))
							check_public_types(theme, theme.read_text(encoding='utf-8'))

						markup_source = entry.read_text(encoding='utf-8')
						markup_uri = open_document(client, entry, markup_source)
						diagnostics(client, markup_uri, lambda items: not items, timeout=LSP_DIAGNOSTICS_TIMEOUT)
						if not definition(client, markup_uri, markup_source, 'Widget').endswith('Gui/Widget.vs'):
							raise AssertionError('Markup source could not navigate to its installed Widget declaration')
						probe = sources / 'analysis-live.vswml'
						initial = '<component type="AnalysisProbe::Panel" base="Widget">\n' \
								  '  <script>public: int Initial(){return 6;}</script>\n' \
								  '  <template><Text Text="live" /></template>\n</component>'
						probe.write_text(initial, encoding='utf-8')
						uri = open_document(client, probe, initial)
						diagnostics(client, uri, lambda items: not items, timeout=LSP_DIAGNOSTICS_TIMEOUT)
						invalid = initial.replace('Text="live"', 'NoSuchProperty="live"')
						client.send('textDocument/didChange', {'textDocument': {'uri': uri, 'version': 2},
															  'contentChanges': [{'text': invalid}]})
						bad = wait_for(client, 'textDocument/publishDiagnostics', lambda notice:
							notice['uri'] == uri and notice.get('version') == 2 and any(
								'gui.unknown_property: NoSuchProperty' in item['message']
								for item in notice['diagnostics']), timeout=LSP_DIAGNOSTICS_TIMEOUT)
						location = next(item['range']['start'] for item in bad['diagnostics']
										if 'gui.unknown_property: NoSuchProperty' in item['message'])
						if location != {'line': 2, 'character': invalid.splitlines()[2].index('NoSuchProperty')}:
							raise AssertionError(f'ML diagnostic lost the source position: {bad}')
						updated = '\n\n' + initial.replace('Initial', 'Current').replace('AnalysisProbe::', 'AnalysisProbe&#58;:')
						client.send('textDocument/didChange', {'textDocument': {'uri': uri, 'version': 3},
															  'contentChanges': [{'text': updated}]})
						wait_for(client, 'textDocument/publishDiagnostics', lambda notice:
							notice['uri'] == uri and notice.get('version') == 3 and not notice['diagnostics'],
							timeout=LSP_DIAGNOSTICS_TIMEOUT)
						importer = 'import "analysis-live.vswml";\n' \
								   'int Read(AnalysisProbe::Panel panel){return panel.Current();}'
						importer_uri = open_document(client, sources / 'generated-import.vs', importer)
						diagnostics(client, importer_uri, lambda items: not items, timeout=LSP_DIAGNOSTICS_TIMEOUT)
						locations = ask(client, 'textDocument/definition', {
							'textDocument': {'uri': importer_uri}, 'position': point(importer, importer.index('Panel') + 1)})
						expected = point(updated, updated.index('Panel'))
						if len(locations) != 1 or locations[0]['uri'] != uri or locations[0]['range']['start'] != expected:
							raise AssertionError(f'Generated class did not navigate to its ML type name at {expected}: {locations}')
						if probe.read_text(encoding='utf-8') != initial:
							raise AssertionError('LSP changed the on-disk ML source')
						unrelated = open_document(client, root / 'ordinary-analysis.vs', 'int main(){return 42;}')
						diagnostics(client, unrelated, lambda items: not items, timeout=LSP_DIAGNOSTICS_TIMEOUT)
					finally:
						client.close()
					if args.fixture:
						fallback = root / 'analysis-fallback'
						install_analysis_fallback(fallback)
						marker = fallback / 'unexpected-native-load.txt'
						if args.analysis_load_probe:
							install_unapproved_analysis_probe(fallback)
						shutil.copy2(page, fallback / page.name)
						shutil.copy2(sources / 'page.vswcss', fallback / 'page.vswcss')
						with patch.dict(os.environ, VEROSCRIPT_GUI_TEST_LOAD_MARKER=str(marker)):
							client = Wire(args.lsp.resolve(), project)
						try:
							initialize(client, [project, fallback])
							client.send('initialized')
							fallback_uri = open_document(client, fallback / 'importer.vs', markup_source)
							fallback_page_uri = (fallback / page.name).as_uri()

							# The importer and its dependency can publish in either order.
							importer_reported = warning_reported = False

							def check_fallback_diagnostics(notice):
								nonlocal importer_reported, warning_reported
								if notice['uri'] not in (fallback_uri, fallback_page_uri):
									return False
								if any(item['severity'] == 1 for item in notice['diagnostics']):
									raise AssertionError(f'Fallback analysis reported an error: {notice}')
								importer_reported = importer_reported or notice['uri'] == fallback_uri
								warning_reported = warning_reported or any(
									'vs-gui' in item['message'] and 'native compiler' in item['message'].lower()
									and item['severity'] == 2 for item in notice['diagnostics'])
								return importer_reported and warning_reported

							wait_for(client, 'textDocument/publishDiagnostics', check_fallback_diagnostics,
								timeout=LSP_DIAGNOSTICS_TIMEOUT)
							if not definition(client, fallback_uri, markup_source, 'Widget').endswith('Gui/Widget.vs'):
								raise AssertionError('Fallback did not preserve the installed public declarations')
							approved_source = 'import "analysis-live.vswml";\n' \
											  'int Read(AnalysisProbe::Panel panel){return panel.Initial();}'
							approved_uri = open_document(client, sources / 'approved-isolation.vs', approved_source)
							diagnostics(client, approved_uri, lambda items: not items, timeout=LSP_DIAGNOSTICS_TIMEOUT)
							if not definition(client, approved_uri, approved_source, 'Panel').endswith('/analysis-live.vswml'):
								raise AssertionError('The other project did not retain its GUI compiler')
							if args.analysis_load_probe:
								open_document(client, fallback / 'probe.vs', 'import "unapproved.probe";int main(){return 0;}')
								wait_for(client, 'textDocument/publishDiagnostics', lambda notice: any(
									'gui-test-unapproved' in item['message'] and 'no approved compiler' in item['message']
									for item in notice['diagnostics']), timeout=LSP_DIAGNOSTICS_TIMEOUT)
							if marker.exists():
								raise AssertionError('LSP mapped an unapproved native package library')
						finally:
							client.close()
						install_analysis_claim(fallback)
						with patch.dict(os.environ, VEROSCRIPT_GUI_TEST_LOAD_MARKER=str(marker)):
							client = Wire(args.lsp.resolve(), fallback)
						try:
							initialize(client, [fallback])
							client.send('initialized')
							open_document(client, fallback / 'conflicting-claims.vs', 'int main(){return 0;}')
							conflict = wait_for(client, 'veroscript/projectEnvironment', lambda notice:
								notice['project'] == fallback.as_uri() and notice['code'] == 'analysis-source-extension-conflict',
								timeout=LSP_DIAGNOSTICS_TIMEOUT)
							if not all(part in conflict['message'] for part in ('.vswml', 'gui-test-claim', 'vs-gui')):
								raise AssertionError(f'Unexpected analysis source extension conflict: {conflict}')
							if marker.exists():
								raise AssertionError('LSP loaded a native package before rejecting conflicting claims')
						finally:
							client.close()
			if 'gui-compile' not in run(['--help']).stdout:
				raise AssertionError('GUI command help is missing')
			if project:
				native_type = root / 'native-type.vs'
				native_type.write_text('void Use(VS::Font::Face face){} void main(){}', encoding='utf-8')
				run(['--check', native_type])
				native_argument = root / 'native-type-argument.vs'
				native_argument.write_text('import "attribute.vs";\n'
					'VS::Font::Face Use(VS::Font::Face face){'
					'auto value=std::attribute<VS::Font::Face>(face);return value.get();} void main(){}',
					encoding='utf-8')
				run(['--check', native_argument])
				unavailable = Path(shutil.copy2(native_argument, empty / native_argument.name))
				run(['--check', unavailable], expected=None, selected_project=empty)
			ordinary = root / 'ordinary.vs'
			ordinary.write_text('import "math.vs"; // VS::Gui @GuiWidget\n'
								'int main(){string label="Gui @GuiWidget";return 42;}', encoding='utf-8')
			run(['--check', ordinary])
			run(['gui-check', page])
			run(['gui-check', entry])
			run([entry])

		if args.scenario in ('all', 'artifact'):
			print('GUI CLI artifact scenario', flush=True)
			before = entry.read_bytes()
			run(['gui-compile', entry, '--output', entry], expected=2)
			if entry.read_bytes() != before:
				raise AssertionError('GUI compile overwrote its input')
			deployed = root / 'relocated 空间'
			deployed.mkdir()
			artifact = deployed / 'app.vsapp'
			if args.application == 'OFF':
				run(['gui-compile', entry, '--output', artifact], expected=2)
				if artifact.exists():
					raise AssertionError('GUI compilation wrote a raw .vsapp without Application support')
				return
			asset_options = []
			if project and args.runtime:
				styles = sources / 'styles'
				styles.mkdir()
				stylesheet = styles / 'page.vswcss'
				(sources / 'page.vswcss').rename(stylesheet)
				sample = styles / 'sample.tga'
				shutil.copy2(Path(__file__).resolve().parents[1] / 'Examples/Content/sample.tga', sample)
				explicit = root / 'host 资源' / 'sample.tga'
				explicit.parent.mkdir()
				shutil.copy2(sample, explicit)
				explicit_url = 'url(' + json.dumps(explicit.as_posix(), ensure_ascii=False) + ')'
				with stylesheet.open('a', encoding='utf-8') as style:
					style.write('\n#part { background-image: url("sample.tga"); }\n')
					style.write(f'#explicitExternal {{ background-image: {explicit_url}; }}\n')
				inline = escape(f'#explicitInline {{ background-image: {explicit_url}; }}')
				markup = page.read_text(encoding='utf-8').replace(
					'<style src="page.vswcss"/>', f'<style src="styles/page.vswcss"/><style>{inline}</style>')
				page.write_text(markup.removesuffix('</Widget>') +
								'<Widget id="explicitExternal"/><Widget id="explicitInline"/></Widget>', encoding='utf-8')
				asset_options = ['--name', 'gui.css-artifact', '--asset', sample]
				entry.write_text('import "string.vs";' + entry_source +
								 'string asset=VS::Gui::__NativeResources::Resolve("styles/sample.tga");'
								 'assert(std::strings::starts_with(asset,"veroscript.gui.baked:gui.css-artifact@") &&'
								 'std::strings::ends_with(asset,"/styles/sample.tga"));'
								 'VS::Gui::Context gui=VS::Gui::Context("rmlui",100,100);'
								 'gui.SetRoot(root);gui.Update(0);'
								 'assert(root.GetChild(0).GetBackgroundImage()=="url(\\""+asset+"\\")",'
								 '"relative CSS image did not resolve to the baked asset");'
								 f'string explicitUrl={json.dumps(explicit_url, ensure_ascii=False)};'
								 'assert(root.GetChild(1).GetBackgroundImage()==explicitUrl,'
								 '"absolute URL in external CSS changed");'
								 'assert(root.GetChild(2).GetBackgroundImage()==explicitUrl,'
								 '"absolute URL in inline CSS changed");gui.Close();}', encoding='utf-8')
			run(['gui-compile', entry, '--output', artifact, *asset_options])
			with zipfile.ZipFile(artifact) as container:
				if not {'veroscript-app.json', 'veroscript-app.files.json', 'program/entry.bin'}.issubset(container.namelist()):
					raise AssertionError('GUI compilation did not produce the standard application container')
			shutil.rmtree(sources)
			run(['gui-check', artifact])
			run(['gui-preview', artifact])
			run(['package', 'inspect', artifact])
			run(['--check', artifact])
			run([artifact])
			if args.runtime:
				runtime_cases = [['--check'], [], ['--check', '--vm-backend', 'auto'],
								 ['--check', '--jit-backend', 'none'],
								 ['--vm-backend', 'auto', '--jit-backend', 'none']]
				for library in (args.runtime.parent / 'VeroScriptJitAsmJit.dll',
								args.runtime.parent.parent / 'lib' / 'libVeroScriptJitAsmJit.so'):
					if library.is_file():
						runtime_cases.append(['--jit-backend', str(library.resolve())])
						break
				for options in runtime_cases:
					run_runtime([*options, artifact])
			if project:
				deployment = root / 'preview-deployment'
				subprocess.run([str(cli), 'deploy', '--path=' + str(project), '--output=' + str(deployment)],
							   check=True, timeout=COMPILE_TIMEOUT)
				bundled = root / 'bundled-preview.vsapp'
				bundle_application_environment(artifact, bundled, deployment)
				shutil.rmtree(deployment)
				run(['gui-preview', bundled])
			if args.sdk_baker and project:
				sdk_fixture = root / 'sdk-bake'
				sdk_fixture.mkdir()
				sdk_source = sdk_fixture / 'sdk-bake.vs'
				sample = sdk_fixture / 'sample.tga'
				shutil.copy2(Path(__file__).resolve().parents[1] / 'Examples/Content/sample.tga', sample)
				dependencies = json.loads((project / 'veroscript-project.json').read_text(encoding='utf-8'))['dependencies']
				decode = ('auto image=VS::Image::Service::Create("stb").Load(asset);'
						  'assert(image.GetWidth()>0 && image.GetHeight()>0);' if 'vs-stb' in dependencies else '')
				sdk_source.write_text('void main(){string asset=VS::Gui::__NativeResources::Resolve("sample.tga");'
								  'assert(asset=="veroscript.gui.baked:gui.sdk-bake@1/sample.tga");'
								  + decode + 'print("gui-sdk-baked-asset");}', encoding='utf-8')
				subprocess.run([str(args.sdk_baker.resolve()), '--bake-sdk-fixture'], cwd=sdk_fixture,
							   check=True, timeout=COMPILE_TIMEOUT)
				sdk_source.unlink()
				sample.unlink()
				if 'gui-sdk-baked-asset' not in run_runtime([sdk_fixture / 'sdk-bake.vsapp']).stdout:
					raise AssertionError('Installed Runtime did not resolve the asset baked by the static GUI SDK')

		if args.scenario in ('all', 'dispatch'):
			print('GUI CLI dispatch scenario', flush=True)
			run(['--gui-backend', 'rmlui', plain])
			if args.application == 'ON':
				container = root / 'container.vsapp'
				run(['--emit-package', container, plain])
				# A relative stdlib path must not duplicate the absolute root supplied
				# by the package/application environment.
				relative = stdlib.name
				print('GUI CLI dispatch: running package with relative stdlib', flush=True)
				result = subprocess.run([str(cli), *project_options, '--stdlib-path', relative, str(container)],
										cwd=stdlib.parent, capture_output=True, text=True,
										encoding='utf-8', errors='replace', timeout=COMPILE_TIMEOUT)
				if result.returncode:
					raise AssertionError(result.stdout + result.stderr)
	if args.scenario == 'all':
		print('GUI CLI checks, source-free relocated artifacts and ordinary dispatch passed', flush=True)
	else:
		print(f'GUI CLI {args.scenario} scenario passed', flush=True)


if __name__ == '__main__':
	main()
