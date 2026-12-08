# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Exercise public-only native CLI modules through the actual executable."""
import argparse
import json
from pathlib import Path
import queue
import shutil
import subprocess
import sys
import tempfile
import threading

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / 'VeroScriptTooling/Private/Tests'))
from VeroScriptLspInteractionTests import frame, read_frame


def check_dap_launch(executable, startup, expected_output=None, expected_error=None, **launch_arguments):
	process = subprocess.Popen([executable], cwd=startup, stdin=subprocess.PIPE,
		stdout=subprocess.PIPE, stderr=subprocess.PIPE)
	incoming = queue.Queue()
	messages = []

	def read():
		try:
			while True:
				incoming.put(read_frame(process.stdout))
		except Exception as error:
			incoming.put(error)

	reader = threading.Thread(target=read, daemon=True)
	reader.start()

	def receive(predicate):
		while True:
			message = incoming.get(timeout=15)
			if isinstance(message, Exception):
				raise RuntimeError(messages) from message
			messages.append(message)
			if predicate(message):
				return message

	def request(seq, command, **arguments):
		process.stdin.write(frame({'type': 'request', 'seq': seq,
			'command': command, 'arguments': arguments}))
		process.stdin.flush()
		return receive(lambda message: message.get('request_seq') == seq)

	try:
		assert request(1, 'initialize', adapterID='veroscript', locale='en-US')['success'], messages
		launch = request(2, 'launch', **launch_arguments)
		if expected_error:
			assert not launch['success'] and expected_error in launch['message'], messages
			return
		assert launch['success'], messages
		assert request(3, 'configurationDone')['success'], messages
		exited = receive(lambda message: message.get('event') == 'exited')
		assert exited['body']['exitCode'] == 0, messages
		output = ''.join(message['body']['output'] for message in messages
			if message.get('event') == 'output' and message['body']['category'] == 'stdout')
		assert output.strip() == expected_output, messages
		assert request(4, 'disconnect', terminateDebuggee=False)['success'], messages
	finally:
		process.stdin.close()
		try:
			process.wait(timeout=5)
		except subprocess.TimeoutExpired:
			process.kill()
			process.wait(timeout=5)
		reader.join(timeout=5)
		process.stdout.close()
		process.stderr.close()


def main():
	parser = argparse.ArgumentParser()
	parser.add_argument('--cli', type=Path, required=True)
	parser.add_argument('--version', required=True)
	parser.add_argument('--module', type=Path, required=True)
	parser.add_argument('--conflict', type=Path, required=True)
	parser.add_argument('--throw-query', type=Path, required=True)
	parser.add_argument('--throw-create', type=Path, required=True)
	parser.add_argument('--deferred', type=Path, required=True)
	parser.add_argument('--example', type=Path, required=True)
	parser.add_argument('--dap', type=Path, required=True)
	parser.add_argument('--packages', default='1')
	args = parser.parse_args()
	for field in ("cli", "module", "conflict", "example", "throw_query", "throw_create", "deferred"):
		setattr(args, field, getattr(args, field).resolve())
	checks = 0
	with tempfile.TemporaryDirectory(prefix='vero-cli-modules-') as temporary:
		root = Path(temporary)

		def run(*tokens, code=0, contains='', cwd=root):
			nonlocal checks
			result = subprocess.run([str(args.cli), *map(str, tokens)], cwd=cwd,
									capture_output=True, encoding='utf-8', timeout=45)
			assert result.returncode == code, (tokens, result.returncode, result.stdout, result.stderr)
			assert contains in result.stdout + result.stderr, (tokens, result.stdout, result.stderr)
			checks += 1
			return result

		prefix = ('--cli-module', args.module)
		run(*prefix, 'cli-echo', 'hello world', '中文', '--module-message', 'script argument',
			contains='arg=hello world\narg=中文\narg=--module-message\narg=script argument\n')
		run(*prefix, '--module-message=你好', '--module-flag', '--module-item', 'one',
			'--module-item=two', 'cli-echo', contains='你好:on\nitem=one\nitem=two\n')
		run(*prefix, '--module-message', '--', 'cli-echo', code=2, contains='missing value')
		run(*prefix, '--module-message', code=2, contains='missing value')
		run(*prefix, '--module-message=a', '--module-message=b', 'cli-echo', code=2, contains='duplicate')
		run(*prefix, '--module-flag=yes', 'cli-echo', code=2, contains='does not accept a value')
		run(*prefix, '--module-message=invalid', 'cli-echo', code=2, contains='configuration rejected')
		run(*prefix, '--module-message=throw', 'cli-echo', code=2, contains='configure exception')
		run(*prefix, 'cli-echo', 'throw', code=1, contains='command exception')
		run(*prefix, 'cli-echo', 'exit', code=7)
		run(*prefix, '--module-message=invalid', 'cli-echo', '--help', contains='Usage: veroscript cli-echo')
		run(*prefix, '--help', contains='--module-message <text>')
		run(*prefix, '--version', contains=f'VeroScript {args.version} (')
		run(*prefix, '--cli-module', args.module, 'cli-echo', code=2, contains='duplicate')
		run('--cli-module', args.conflict, 'cli-echo', code=2, contains='reserved')
		for module in (args.throw_query, args.throw_create):
			run('--cli-module', module, 'cli-echo', code=2, contains='fixture native initialization exception')
		run('--cli-module', 'missing-library', 'cli-echo', code=2)
		run('--cli-module', code=2)
		unicode_directory = root / '模块 with spaces'
		unicode_directory.mkdir()
		unicode_module = unicode_directory / args.module.name
		shutil.copy2(args.module, unicode_module)
		run('--cli-module', unicode_module.relative_to(root), 'cli-echo', contains='default:off')
		run('--cli-module=' + str(unicode_module), 'cli-echo', contains='default:off')
		run('--cli-module', args.example, '--greeting=你好', 'greet', 'Vero', contains='你好, Vero!')
		run(*prefix, '--cli-module', args.example, '--greeting=Hello', 'greet', 'world', contains='Hello, world!')
		run(*prefix, '--module-message', '-h', code=2, contains='missing value')
		for option in ('-e', '-i', '-I', '-D', '-DNAME=1'):
			run(*prefix, '--module-message', option, code=2, contains='missing value')
		run(*prefix, '--module-message=-e', 'cli-echo', contains='-e:off')
		run(*prefix, '--module-message', '-42', 'cli-echo', contains='-42:off')
		run(*prefix, '--check', 'cli-echo', code=2, contains='cannot be combined')
		for option in ('--repl-strict', '--dap-port=12345', '--dap-bind=127.0.0.1'):
			run(*prefix, option, 'cli-echo', code=2, contains='cannot be combined')
		run('--module-message=test', '-e', 'print(1);', code=2, contains='unknown option')
		script = root / 'args.vs'
		script.write_text('int main(string[] args){print(args[0]);return 0;}', encoding='utf-8')
		run(*prefix, script, '--module-message=literal', contains='--module-message=literal')
		if args.packages != '0':
			plain = root / 'plain.vs'
			plain.write_text('int main(){print("plain");return 0;}', encoding='utf-8')
			check_dap_launch(args.dap.resolve(), root, program=str(plain), expected_output='plain')
			fresh = root / 'fresh-project'
			fresh.mkdir()
			(fresh / 'veroscript-project.json').write_text(json.dumps({
				'format': 'veroscript-project', 'formatVersion': '0.1.1', 'name': 'fresh-project',
				'version': '0.1.1', 'dependencies': {'not-yet-installed': {'version': '0.1.1'}}}), encoding='utf-8')
			run('--help', cwd=fresh, contains='Usage:')
			run(*prefix, '--help', cwd=fresh, contains='cli-echo')
			run(*prefix, 'cli-echo', 'local', cwd=fresh, contains='arg=local')
			run(*prefix, '--module-message=local', 'cli-echo', cwd=fresh, contains='local:off')
			run(*prefix, '--module-message', '-e', 'print(1);', cwd=fresh, code=2, contains='missing value')
			run(*prefix, '--module-message=local', '-e', 'print(1);', cwd=fresh, code=2, contains='not installed')
			fresh_script = fresh / 'main.vs'
			fresh_script.write_text('int main(){return 0;}', encoding='utf-8')
			check_dap_launch(args.dap.resolve(), root, program=str(fresh_script),
				expected_error='environment-uninstalled')
			project = root / 'project'
			project.mkdir()
			target = json.loads(run('env', '--json', cwd=project).stdout)['target']
			target.pop('core', None)
			target['abis'] = {'native-extension': target['abis']['native-extension']}
			vendor = root / 'vendor'
			(vendor / 'native').mkdir(parents=True)
			shutil.copy2(args.module, vendor / 'native' / args.module.name)
			manifest = {'format': 'veroscript-package', 'formatVersion': '0.2.1',
						'name': 'cli-fixture-package', 'version': '0.1.1', 'target': target,
						'entries': {'native': [{'id': 'cli-fixture', 'path': 'native/' + args.module.name,
							'linkage': 'dynamic', 'componentVersion': '0.1.1', 'roles': ['bindings', 'cli']}]}}
			manifest_path = vendor / 'veroscript-package.json'
			manifest_path.write_text(json.dumps(manifest), encoding='utf-8')
			run('install', vendor, '--offline', cwd=project, code=1, contains='cli role requires commandLine')
			assert not (project / 'veroscript.lock').exists()
			manifest['entries']['native'][0]['commandLine'] = {
				'commands': ['cli-echo'],
				'options': {'module-message': True, 'module-flag': False, 'module-item': True}}
			manifest_path.write_text(json.dumps(manifest), encoding='utf-8')
			run('install', vendor, '--offline', cwd=project)
			debug_script = project / 'native.vs'
			debug_script.write_text('int main(){print(native_cli_value());return 0;}', encoding='utf-8')
			check_dap_launch(args.dap.resolve(), root, program=debug_script.name,
				cwd=str(project), workspace=str(project), expected_output='default')
			check_dap_launch(args.dap.resolve(), fresh, program=str(debug_script), expected_output='default')
			run('cli-echo', 'installed', cwd=project, contains='arg=installed')
			run('--help', cwd=project, contains='cli-echo (cli-fixture-package)')
			run('--module-message=package-value', '-e', 'print(native_cli_value());',
				cwd=project, contains='package-value')
			run('--path', project, '--module-message=selected', 'cli-echo', contains='selected:off')
			run('--module-flag', '--path', project, 'cli-echo', cwd=project, code=2, contains='must precede')
			run('disable', 'cli-fixture-package', cwd=project)
			run('--module-message=disabled', 'cli-echo', cwd=project, code=2, contains='unknown option')
			run('enable', 'cli-fixture-package', cwd=project)
			run('cli-echo', '--help', cwd=project, contains='Usage: veroscript cli-echo')
			# A CLI-only package must work without inventing runtime bindings,
			# and must not load its CLI factory during AOT preparation.
			pure_project = root / 'pure-cli-project'
			pure_project.mkdir()
			pure_vendor = root / 'pure-cli-vendor'
			(pure_vendor / 'native').mkdir(parents=True)
			shutil.copy2(args.example, pure_vendor / 'native' / args.example.name)
			manifest['name'] = 'cli-example-package'
			manifest['entries']['native'][0].update(
				id='cli-example', path='native/' + args.example.name, roles=['cli'],
				commandLine={'commands': ['greet'], 'options': {'greeting': True}})
			(pure_vendor / 'veroscript-package.json').write_text(json.dumps(manifest), encoding='utf-8')
			run('install', pure_vendor, '--offline', cwd=pure_project)
			run('--help', cwd=pure_project, contains='greet (cli-example-package)')
			run('--greeting=Package', 'greet', 'user', cwd=pure_project, contains='Package, user!')
			shadow = pure_project / 'greet'
			shadow.mkdir()
			run('greet', 'user', cwd=pure_project, contains='Hello, user!')
			shadow.rmdir()
			shadow.write_text('int main(){print("explicit script");return 0;}', encoding='utf-8')
			run('greet', 'user', cwd=pure_project, contains='Hello, user!')
			run('./greet', cwd=pure_project, contains='explicit script')
			run('-e', 'print(23);', cwd=pure_project, contains='23')
			(pure_project / 'main.vs').write_text('int main(){return 0;}', encoding='utf-8')
			run('aot', '--target=cpp', 'main.vs', '-o', 'main.cpp', cwd=pure_project)
			assert (pure_project / 'main.cpp').is_file()

			broken_vendor = root / 'broken-cli-vendor'
			(broken_vendor / 'native').mkdir(parents=True)
			shutil.copy2(args.throw_create, broken_vendor / 'native' / args.throw_create.name)
			manifest['name'] = 'broken-cli-package'
			manifest['entries']['native'][0].update(
				id='cli-broken', path='native/' + args.throw_create.name,
				commandLine={'commands': ['cli-broken'], 'options': {'broken-message': True}})
			(broken_vendor / 'veroscript-package.json').write_text(json.dumps(manifest), encoding='utf-8')
			run('install', broken_vendor, '--offline', cwd=pure_project)
			run('--help', cwd=pure_project, contains='cli-broken (broken-cli-package)')
			run('--check', 'main.vs', cwd=pure_project)
			run('main.vs', cwd=pure_project)
			run('--greeting', '-42', 'greet', 'user', cwd=pure_project, contains='-42, user!')
			run('cli-broken', cwd=pure_project, code=2, contains='fixture native initialization exception')
			run('--broken-message=test', 'main.vs', cwd=pure_project, code=2,
				contains='fixture native initialization exception')
			run('main.vs', cwd=pure_project)
			run('install', vendor, '--offline', cwd=pure_project)
			fixture_shadow = pure_project / 'cli-echo'
			fixture_shadow.write_text('int main(){print("explicit fixture shadow");return 0;}', encoding='utf-8')
			run('cli-echo', 'fixture', cwd=pure_project, contains='arg=fixture')
			run('./cli-echo', cwd=pure_project, contains='explicit fixture shadow')
			run('--', 'cli-echo', cwd=pure_project, contains='explicit fixture shadow')
			run('--check', 'main.vs', cwd=pure_project)
			run('main.vs', cwd=pure_project)
			run('--module-message=fixture', 'cli-echo', cwd=pure_project, contains='fixture:off')
			run('--greeting=selected', '--module-message=fixture', 'greet', 'user',
				cwd=pure_project, contains='selected, user!')
			run('--greeting', 'selected', '--module-message', 'fixture value', 'greet', 'user',
				cwd=pure_project, contains='selected, user!')
			run('--module-message', 'fixture value', 'greet', 'user', cwd=pure_project, contains='Hello, user!')
			run('--module-message', 'cli-broken', '--greeting', 'selected', 'greet', 'user',
				cwd=pure_project, contains='selected, user!')
			run('--module-message=--broken-message', 'cli-echo', cwd=pure_project,
				contains='--broken-message:off')
			run('--module-message', 'fixture', 'main.vs', '--broken-message=fake', 'cli-broken', cwd=pure_project)
			run('--module-message', 'fixture', '--', 'main.vs', '--broken-message=fake', 'cli-broken', cwd=pure_project)
			run('--module-message', 'fixture', '--', 'cli-echo', cwd=pure_project, contains='explicit fixture shadow')
			run('--module-message', '--', 'greet', 'user', cwd=pure_project, code=2, contains='missing value')
			run('--module-message', 'fixture', '--broken-message', '--', 'main.vs',
				cwd=pure_project, code=2, contains='missing value')
			run('--module-message', 'fixture', 'cli-broken', cwd=pure_project, code=2,
				contains='fixture native initialization exception')
			run('cli-broken', cwd=pure_project, code=2, contains='fixture native initialization exception')
			# With empty advertisements a CLI-only library is never needed.
			empty_project = root / 'empty-cli-project'
			empty_project.mkdir()
			empty_vendor = root / 'empty-cli-vendor'
			shutil.copytree(broken_vendor, empty_vendor)
			manifest['entries']['native'][0]['commandLine'] = {'commands': [], 'options': {}}
			(empty_vendor / 'veroscript-package.json').write_text(json.dumps(manifest), encoding='utf-8')
			run('install', empty_vendor, '--offline', cwd=empty_project)
			assert 'cli-broken' not in run('--help', cwd=empty_project).stdout
			run('-e', 'print(23);', cwd=empty_project, contains='23')
			run('--broken-message=test', '-e', 'print(23);', cwd=empty_project, code=2, contains='unknown option')

			# Binding registration still follows dependency order when both modules
			# advertise CLI inputs. Only the selected CLI registrars are activated.
			mixed_project = root / 'mixed-dependency-project'
			mixed_project.mkdir()
			mixed_vendor = root / 'mixed-vendor'
			(mixed_vendor / 'native').mkdir(parents=True)
			shutil.copy2(args.deferred, mixed_vendor / 'native' / args.deferred.name)
			mixed_manifest = {
				'format': 'veroscript-package', 'formatVersion': '0.2.1',
				'name': 'cli-mixed-package', 'version': '0.1.1', 'target': target,
				'entries': {'native': [{'id': 'cli-mixed', 'path': 'native/' + args.deferred.name,
					'linkage': 'dynamic', 'componentVersion': '0.1.1', 'roles': ['bindings', 'cli'],
					'commandLine': {'commands': ['mixed-echo'], 'options': {'mixed-message': True}}}]}}
			(mixed_vendor / 'veroscript-package.json').write_text(json.dumps(mixed_manifest), encoding='utf-8')
			fixture_manifest_path = vendor / 'veroscript-package.json'
			fixture_manifest = json.loads(fixture_manifest_path.read_text(encoding='utf-8'))
			fixture_manifest['dependencies'] = {'cli-mixed-package': {'version': '0.1.1'}}
			fixture_manifest_path.write_text(json.dumps(fixture_manifest), encoding='utf-8')
			(mixed_project / 'veroscript-project.json').write_text(json.dumps({
				'format': 'veroscript-project', 'formatVersion': '0.1.1',
				'name': 'cli-mixed-test', 'version': '0.1.1',
				'dependencies': {'cli-fixture-package': {'version': '0.1.1', 'directory': '../vendor'},
					'cli-mixed-package': {'version': '0.1.1', 'directory': '../mixed-vendor'}}}), encoding='utf-8')
			run('install', '--offline', cwd=mixed_project)
			run('-e', 'print(native_mixed_value());', cwd=mixed_project, contains='default:dormant')
			run('--module-message', 'mixed-echo', '-e', 'print(native_mixed_value());',
				cwd=mixed_project, contains='default:dormant')
			run('--module-message', 'fixture', 'mixed-echo', 'selected',
				cwd=mixed_project, contains='arg=selected')
			run('--module-message', 'fixture', '--mixed-message', 'configured', '-e', 'print(native_mixed_value());',
				cwd=mixed_project, contains='configured:active')
			run('--mixed-message', 'reverse', '--module-message', 'fixture', '-e', 'print(native_mixed_value());',
				cwd=mixed_project, contains='reverse:active')
		print(f'CLI module checks passed: {checks}')


if __name__ == '__main__':
	main()
