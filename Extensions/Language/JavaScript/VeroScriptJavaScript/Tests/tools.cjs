// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { execFileSync, spawnSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const root = process.env.VS_JS_PACKAGE;
const tools = require(path.join(root, 'Tools', 'index.cjs'));
const { Session, Value } = require(root);
const parserPath = process.env.VEROSCRIPT_JS_TYPESCRIPT;
const options = { typescript: parserPath ? require(parserPath) : undefined };
const aotCompiler = process.env.VEROSCRIPT_JS_AOT;
const temp = fs.mkdtempSync(path.join(root, '.source-tools-'));
test.after(() => fs.rmSync(temp, { recursive: true }));

const hostSource = [
	'/** @param {number} value @returns {number} */',
	'export function square(value) { return value * value; }',
	'/** @param {number[]} values @returns {number[]} */',
	'export function doubled(values) { return values.map(value => value * 2); }',
	'export class Counter {',
	'  #base = 0;',
	'  /** @type {number} */ count = 0;',
	'  /** @param {number} initial */',
	'  constructor(initial) { this.count = initial; this.#base = initial; }',
	'  /** @param {number} extra @returns {number} */',
	'  add(extra) { this.count += extra; return this.count; }',
	'  /** @returns {number} */',
	'  static start() { return 4; }',
	'  /** @returns {number} */',
	'  get initial() { return this.#base; }',
	'  /** @param {number} v */',
	'  set initial(v) { this.#base = v; }',
	'  /** @returns {Counter} */',
	'  identity() { return this; }',
	'}',
].join('\n');

function success(result) {
	assert.equal(result.success, true, JSON.stringify(result.diagnostics));
	return result;
}

function withSession(work) {
	const session = new Session({ backend: 'vm' });
	try { return work(session); }
	finally
	{
		session.close();
	}
}

test('frontend reads JSDoc types and physical source ranges without executing code', () => {
	const ast = tools.parseSource(hostSource, { ...options, fileName: 'host.js' });
	assert.equal(ast.version, require('../package.json').version);
	assert.equal(ast.declarations[0].parameters[0].type.name, 'number');
	assert.equal(ast.declarations[0].location.file, 'host.js');
	assert.equal(ast.declarations[0].location.line, 2);
	assert.equal(ast.declarations[2].members[0].kind, 'private');
	assert.throws(() => tools.parseSource('export function (', options), { code: 'VJS1001' });
	assert.throws(() => tools.parseSource('export function untyped(n) { return n; }', options), { code: 'VJS1003' });
	assert.throws(() => tools.parseSource('import a from "other";', options), { code: 'VJS1002' });
	assert.throws(() => tools.parseSource([
		'export class Item {',
		'/** @returns {number} */ read() { return 1; }',
		'/** @returns {number} */ read() { return 2; }',
		'}',
	].join('\n'), options), { code: 'VJS1004' });
});

test('transpiler reports JavaScript operations that Core would interpret differently', () => {
	for (const body of [
		'return 0 === 0n ? 42 : 0;',
		'return 7 % 3;',
		'return 1 / 0;',
		'return 1 / divisor();',
		'return 2 + 3n;',
		'return 9007199254740993n > 9007199254740992 ? 42 : 0;',
		'return "a" + 1e-7;',
		'let x = 1; {\n/** @type {number} */\nlet x = x; return x; }',
	]) {
		const source = '/** @returns {number} */ function divisor() { return 0; }\n' +
			'/** @returns {number} */ export function test() { ' + body + ' }';
		assert.throws(() => tools.transpileSource(source, { ...options, fileName: 'typed.js' }),
			error => error.code === 'VJS2005' && error.location.file === 'typed.js');
	}
	const source = [
		'/** @returns {number} */ export function divide() { return 1 / 2; }',
		'/** @returns {boolean} */ export function compare() { return 2n !== 3n; }',
		'/** @param {int64} value @returns {int64} */ export function rem(value) { return value % 3n; }',
		'/** @returns {int64} */ export function min() { return -9223372036854775808n; }',
		'/** @returns {int64} */ export function max() { return 9223372036854775807n; }',
		'/** @returns {string} */ export function concat() { return "a" + "b"; }',
	].join('\n');
	withSession(session => {
		success(session.loadSource(tools.transpileSource(source, options).source));
		assert.equal(session.call('divide').value, 0.5);
		assert.equal(session.call('compare').value, true);
		assert.equal(session.call('rem', 7n).value, 1n);
		assert.equal(session.call('min').value, -9223372036854775808n);
		assert.equal(session.call('max').value, 9223372036854775807n);
		assert.equal(session.call('concat').value, 'ab');
	});
});

test('unbounded JavaScript bigint receives a source diagnostic instead of fixed-width execution', async () => {
	const source = '/** @returns {boolean} */\n' +
		'export function f() { let x = 9223372036854775807n; return x + 1n > x; }';
	const { f } = await import('data:text/javascript,' + encodeURIComponent(source));
	assert.equal(f(), true);
	for (const script of [
		source,
		'/** @returns {int64} */ function f() { return 9223372036854775807n + 1n; }',
		'/** @returns {int64} */ function f() { return -(-9223372036854775808n); }',
		'/** @returns {bigint} */ function f() { return 1n; }',
		'/** @param {bigint} x @returns {boolean} */ function f(x) { return x === 1n; }',
	]) {
		assert.throws(() => tools.transpileSource(script, { ...options, fileName: 'wide.js' }),
			error => error.code === 'VJS2005' && error.location.file === 'wide.js');
	}
	const explicit = [
		'/** @param {int64} value @returns {int64} */ export function advanceSigned(value) { return value + 1n; }',
		'/** @param {uint64} value @returns {uint64} */ export function doubleUnsigned(value) { return value + value; }',
	].join('\n');
	const js = await import('data:text/javascript,' + encodeURIComponent(explicit));
	withSession(session => {
		success(session.loadSource(tools.transpileSource(explicit, options).source));
		assert.equal(session.call('advanceSigned', 9223372036854775806n).value, js.advanceSigned(9223372036854775806n));
		const value = new Value(9223372036854775807n, 'uint64');
		try {
			assert.equal(session.call('doubleUnsigned', value).value, js.doubleUnsigned(9223372036854775807n));
		}
		finally
		{
			value.dispose();
		}
		assert.throws(() => session.call('advanceSigned', 9223372036854775807n), { status: 4 });
		assert.ok(session.diagnostics.some(item => item.messageId === 'diag.integer_overflow'));
	});
});

test('uint64 uses exact BigInt literals and diagnoses unsupported mixed widths in source', async () => {
	const source = [
		'/** @param {uint64} a @returns {uint64} */',
		'export function advance(a) { a += 1n; return (1n + a) + 1n; }',
		'/** @param {uint64} a @returns {boolean} */',
		'export function isLimit(a) { return 18446744073709551615n === a && a > (1n); }',
		'/** @param {uint64} a @returns {uint64} */',
		'export function assign(a) { a = 1n; return a; }',
	].join('\n');
	const js = await import('data:text/javascript,' + encodeURIComponent(source));
	withSession(session => {
		success(session.loadSource(tools.transpileSource(source, options).source));
		const limit = 18446744073709551615n;
		const input = new Value(limit, 'uint64');
		const counter = new Value(limit - 3n, 'uint64');
		try {
			assert.equal(session.call('advance', counter).value, js.advance(limit - 3n));
			assert.equal(session.call('isLimit', input).value, js.isLimit(limit));
			assert.equal(session.call('isLimit', counter).value, js.isLimit(limit - 3n));
			assert.equal(session.call('assign', input).value, js.assign(limit));
		}
		finally
		{
			counter.dispose();
			input.dispose();
		}
	});
	for (const expression of ['a === b', 'b < a', 'a + b', 'a += b']) {
		const mixed = '/** @param {uint64} a @param {int64} b @returns {boolean} */\n' +
			'function check(a, b) { return ' + expression + '; }';
		assert.throws(() => tools.transpileSource(mixed, { ...options, fileName: 'mixed.js' }),
			error => error.code === 'VJS2005' && error.location.file === 'mixed.js' &&
				error.location.line === 2 && /Cannot mix int64 and uint64/.test(error.message));
	}
	for (const literal of ['-1n', '18446744073709551616n']) {
		const invalid = '/** @param {uint64} a @returns {boolean} */ function check(a) { return a > ' + literal + '; }';
		assert.throws(() => tools.transpileSource(invalid, options), { code: 'VJS2005' });
	}
	const loose = '/** @param {uint64} a @returns {boolean} */ function check(a) { return a == 1n; }';
	assert.throws(() => tools.transpileSource(loose, options), /Unsupported operator ==/);
});

test('transpilation validates and runs numeric functions, control flow, classes and source maps', () => {
	const source = [
		'export class Tracker {',
		'  count = 0;',
		'  /** @param {number} initial */',
		'  constructor(initial) { this.count = initial; }',
		'  /** @returns {number} */',
		'  value() { return this.count; }',
		'}',
		'/** @param {number} limit @returns {number} */',
		'export function work(limit) {',
		'  let tracker = new Tracker(1);',
		'  for (let i = 0; i < limit; i++) { if (i !== 2) tracker.count += i; }',
		'  return tracker.value();',
		'}',
	].join('\n');
	const output = tools.transpileSource(source, options);
	assert.match(output.source, /export class Tracker/);
	assert.ok(output.sourceMap.some(item => item.source.line === 11));
	withSession(session => {
		success(session.loadSource(output.source, path.join(temp, 'translated.vs')));
		assert.equal(session.call('work', 5).value, 9);
	});
	assert.throws(() => tools.transpileSource(
		'/** @returns {number} */ function f() { return Math?.random(); }', options), { code: 'VJS1002' });
});

test('project transpiler resolves named imports with aliases and detects cycles', () => {
	const helper = { path: 'helpers/count.mjs', source:
		'/** @param {number} n @returns {number} */\nexport function plus(n) { return n + 2; }' };
	const entry = { path: 'main.js', source:
		'import { plus as sum } from "./helpers/count.mjs";\n/** @returns {number} */\nexport function work() { return sum(40); }' };
	const result = tools.transpileProject([entry, helper], entry.path, options);
	assert.equal(result.entry, 'main.vs');
	assert.equal(result.files.length, 2);
	const sources = result.files.map(file => ({ path: path.join(temp, file.path), source: file.source }));
	withSession(session => {
		session.configure({ sourceOverlays: sources });
		const main = sources.find(file => file.path.endsWith('main.vs'));
		success(session.loadSource(main.source, main.path));
		assert.equal(session.call('work').value, 42);
	});
	assert.throws(() => tools.transpileProject([entry, {
		...helper, source: 'import { work } from "../main.js";\n' + helper.source,
	}], entry.path, options), { code: 'VJS2004' });
});

test('generated registrar and Core catalog agree for functions, classes and existing JS instances', async () => {
	const generated = tools.generateBindings(hostSource, { ...options, toolsModule: path.join(root, 'Tools', 'index.cjs') });
	const host = path.join(temp, 'host.mjs');
	const registrar = path.join(temp, 'registration.cjs');
	fs.writeFileSync(host, hostSource);
	fs.writeFileSync(registrar, generated.source);
	const hostModule = await import(require('node:url').pathToFileURL(host).href);
	const catalog = withSession(session => tools.bindingCatalog(session, generated.spec));
	assert.equal(catalog.functions[0].paramNames[0], 'value');

	withSession(session => {
		const bindings = require(registrar).register(session, hostModule);
		assert.deepEqual(session.exportBindings(), catalog);
		const original = new hostModule.Counter(7);
		const hostType = bindings.get('Counter');
		const boxed = hostType.bind(original);
		const second = hostType.bind(original);
		assert.throws(() => hostType.bind({}), /Expected an instance/);
		success(session.loadSource([
			'double work(Counter counter) {',
			'  counter.count = counter.add(Counter::start());',
			'  counter.initial = 3.0;',
			'  return square(counter.count) + counter.initial;',
			'}',
			'Counter identity(Counter counter) { return counter.identity(); }',
			'bool same(Counter first, Counter other) { return first == other; }',
			'double useArray() { array<double> values = {1.5, 2.5}; return doubled(values)[1]; }',
		].join('\n')));
		assert.equal(session.call('same', boxed, second).value, true);
		assert.equal(session.call('work', boxed).value, 124);
		assert.equal(session.call('useArray').value, 5);
		const returned = session.call('identity', boxed);
		assert.equal(session.getHostObject(returned), original);
		assert.equal(original.count, 11);
		boxed.dispose();
		assert.equal(session.getHostObject(second), original);
		second.dispose();
		returned.dispose();
	});
});

test('generated binding namespaces apply to classes, signatures and calls', async () => {
	const generated = tools.generateBindings(hostSource, { ...options, namespace: 'Demo::Host' });
	const input = path.join(temp, 'namespaced.mjs');
	fs.writeFileSync(input, hostSource);
	const exports = await import(require('node:url').pathToFileURL(input).href);
	withSession(session => {
		tools.applyBindings(session, generated.spec, exports);
		success(session.loadSource([
			'double work() {',
			'  Demo::Host::Counter counter = Demo::Host::Counter(5.0);',
			'  return Demo::Host::square(counter.add(2.0));',
			'}',
		].join('\n')));
		assert.equal(session.call('work').value, 49);
	});
});

test('a mismatched JavaScript export leaves generated class registrations untouched and can be retried', () => {
	const spec = tools.bindingSpec([
		'export class First {}',
		'export class Second {',
		'/** @returns {number} */',
		'read() { return 6; }',
		'}',
	].join('\n'), options);
	class First {}
	class Incomplete {}
	class Second { read() { return 6; } }
	withSession(session => {
		assert.throws(() => tools.applyBindings(session, spec, { First, Second: Incomplete }), /member read/);
		assert.equal(session.registeredClass('First'), undefined);
		assert.equal(session.registeredClass('Second'), undefined);
		assert.equal(tools.applyBindings(session, spec, { First, Second }).size, 2);
		success(session.loadSource('double read() { return Second().read(); }'));
		assert.equal(session.call('read').value, 6);
	});
});

test('source tool CLI validates outputs, writes maps and emits an ordinary Core catalog', () => {
	const cli = path.join(root, 'Tools', 'cli.cjs');
	const typed = path.join(temp, 'typed.js');
	const result = path.join(temp, 'result.vs');
	fs.writeFileSync(typed, '/** @returns {number} */\nexport function answer() { return 42; }\n');
	execFileSync(process.execPath, [cli, 'frontend', typed, '-o', result + '.ast.json']);
	execFileSync(process.execPath, [cli, 'transpile', typed, '-o', result, '--source-map', result + '.map.json']);
	execFileSync(process.execPath, [cli, 'bindgen', typed, '-o', result + '.cjs', '--catalog', result + '.bindings.json']);
	assert.equal(JSON.parse(fs.readFileSync(result + '.ast.json')).declarations[0].name, 'answer');
	assert.ok(JSON.parse(fs.readFileSync(result + '.map.json')).length > 0);
	assert.equal(JSON.parse(fs.readFileSync(result + '.bindings.json')).functions[0].name, 'answer');
	const previous = fs.readFileSync(result, 'utf8');
	fs.writeFileSync(typed, '/** @returns {number} */\nfunction answer() { return missing(); }\n');
	assert.equal(spawnSync(process.execPath, [cli, 'transpile', typed, '-o', result]).status, 2);
	assert.equal(fs.readFileSync(result, 'utf8'), previous);
	const missing = path.join(temp, 'missing', 'result.json');
	fs.writeFileSync(typed, '/** @returns {number} */\nexport function answer() { return 43; }\n');
	assert.equal(spawnSync(process.execPath, [cli, 'transpile', typed, '-o', result, '--source-map', missing]).status, 2);
	assert.equal(fs.readFileSync(result, 'utf8'), previous);
	const registrar = fs.readFileSync(result + '.cjs', 'utf8');
	assert.equal(spawnSync(process.execPath, [cli, 'bindgen', typed, '-o', result + '.cjs', '--catalog', missing]).status, 2);
	assert.equal(fs.readFileSync(result + '.cjs', 'utf8'), registrar);
	assert.equal(spawnSync(process.execPath, [cli, 'bindgen', typed, '-o', result + '.mjs']).status, 2);
	assert.equal(fs.existsSync(result + '.mjs'), false);
});

test('standalone AOT runs Core-checked scalar bytecode lowering in Node without the addon', { skip: !aotCompiler }, () => {
	const source = path.join(temp, '标量.vs');
	const output = path.join(temp, 'standalone.cjs');
	const code = [
		'import "helpers.vs";',
		'int base = OFFSET;',
		'int main() {',
		'  int sum = 0;',
		'  for (int i=0; i<5; ++i) { sum += i; }',
		'  return fib(8) + base + sum + len("晴");',
		'}',
	].join('\n');
	fs.writeFileSync(path.join(temp, 'helpers.vs'),
		'export int fib(int n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2); }');
	fs.writeFileSync(source, code);
	fs.writeFileSync(output, tools.compileAot(source, { executable: aotCompiler, defines: ['OFFSET=2'] }));
	const lowered = require(output);
	withSession(session => {
		session.configure({ defines: ['OFFSET=2'] });
		success(session.loadFile(source));
		assert.deepEqual(lowered.run(), { exitCode: success(session.run()).exitCode, exitRequested: false });
		assert.deepEqual(lowered.run(), { exitCode: 36, exitRequested: false });
	});
	assert.equal(spawnSync(process.execPath, [output]).status, 36);
	fs.writeFileSync(source, 'int main() { exit(31); return 0; }');
	fs.writeFileSync(output + '.exit.cjs', tools.compileAot(source, { executable: aotCompiler }));
	assert.deepEqual(require(output + '.exit.cjs').run(), { exitCode: 31, exitRequested: true });
	fs.writeFileSync(source, ['int main() {', '  print("晴");', '  print(-0.0);', '  print(0.000123);',
		'  print(1.2e-7);', '  print(123456789012345.5);', '  print(len("晴") + 2147483647);', '  return 0;', '}'].join('\n'));
	const printOutput = output + '.print.cjs';
	fs.writeFileSync(printOutput, tools.compileAot(source, { executable: aotCompiler }));
	const printed = spawnSync(process.execPath, [printOutput], { encoding: 'utf8' });
	assert.equal(printed.status, 0, printed.stderr);
	withSession(session => {
		success(session.loadFile(source));
		success(session.run());
		assert.equal(printed.stdout, session.drainOutput().join('\n') + '\n');
	});
	fs.writeFileSync(source, 'class Item { public: int Read() { return 5; } }; int main() { return Item().Read(); }');
	assert.throws(() => tools.compileAot(source, { executable: aotCompiler }), /unsupported opcode/i);
});

test('compiled bytecode launcher retains runtime object semantics', () => {
	const source = path.join(temp, 'object.vs');
	const launcher = path.join(temp, 'packaged-object.cjs');
	fs.writeFileSync(source, 'class Item { public: int Count() { return 42; } }; int main() { return Item().Count(); }');
	const bytes = withSession(session => success(session.buildPackage(source)).bytes);
	fs.writeFileSync(launcher, tools.packageLauncher(bytes));
	assert.equal(require(launcher).run().exitCode, 42);
});

test('standalone AOT discards void call results like the VM', { skip: !aotCompiler }, () => {
	const source = path.join(temp, 'void-calls.vs');
	const output = path.join(temp, 'void-calls.cjs');
	fs.writeFileSync(source, [
		'int Total = 0;',
		'void step() { Total += 1; }',
		'int main() { for (int i = 0; i < 10000; ++i) step(); return Total; }',
	].join('\n'));
	const emitted = tools.compileAot(source, { executable: aotCompiler });
	assert.doesNotMatch(emitted, /s\.push\(f\d+\(/u);
	fs.writeFileSync(output, emitted);
	withSession(session => {
		success(session.loadFile(source));
		assert.equal(require(output).run().exitCode, success(session.run()).exitCode);
	});
});

test('known array indexing emits integer indices, validates dynamic numbers and rejects invalid accesses', () => {
	const positive = {
		read: 'return a[0];',
		write: 'a[0] = 3; return a[0];',
		compound: 'a[1] += 7; return a[1];',
		variable: '/** @type {number} */ let i = 1;\nreturn a[i];',
	};
	const expected = { read: 1, write: 3, compound: 9, variable: 2 };
	for (const [name, body] of Object.entries(positive)) {
		const source = '/** @returns {number} */\nexport function run() {\n  /** @type {number[]} */ let a = [1, 2];\n  ' + body + '\n}';
		const reference = new Function(source.replace('export ', '') + '\nreturn run();')();
		assert.equal(reference, expected[name]);
		const emitted = tools.transpileSource(source, options);
		assert.doesNotMatch(emitted.source, /\[0\.0\]|\[1\.0\]/u);
		withSession(session => {
			success(session.loadSource(emitted.source));
			assert.equal(session.call('run').value, reference, name);
		});
	}
	const evalOrder = [
		'/** @type {number} */ let trace = 0;',
		'/** @param {number[]} target @returns {number[]} */ function pick(target) { trace = trace * 10 + 1; return target; }',
		'/** @returns {number} */ function idx() { trace = trace * 10 + 2; return 1; }',
		'/** @returns {number} */ function rhs() { trace = trace * 10 + 3; return 5; }',
		'/** @returns {number} */ export function checkOrder() {',
		'  trace = 0;',
		'  /** @type {number[]} */ let a = [10, 20];',
		'  pick(a)[idx()] += rhs();',
		'  return trace * 100 + a[1];',
		'}',
	].join('\n');
	const orderRef = new Function(evalOrder.replace('export ', '') + '\nreturn checkOrder();')();
	withSession(session => {
		success(session.loadSource(tools.transpileSource(evalOrder, options).source));
		assert.equal(session.call('checkOrder').value, orderRef);
	});
	for (const bad of [
		'/** @returns {number} */ function f() {\n/** @type {number[]} */\nlet a = [1, 2];\nreturn a[1.5];\n}',
		'/** @returns {number} */ function f() {\n/** @type {number[]} */\nlet a = [1, 2];\nreturn a[-1];\n}',
		'/** @returns {number} */ function f() {\n/** @type {string} */\nlet s = "ab";\nreturn s[0];\n}',
	]) {
		assert.throws(() => tools.transpileSource(bad, { ...options, fileName: 'bad-index.js' }),
			error => error.code === 'VJS2005' && error.location.file === 'bad-index.js');
	}
	const runtimeBad = [
		'/** @param {number} i @returns {number} */ export function at(i) {\n/** @type {number[]} */\nlet a = [1, 2];\nreturn a[i];\n}',
		'/** @param {number} i @returns {number} */ export function put(i) {\n/** @type {number[]} */\nlet a = [1, 2];\na[i] = 9;\nreturn a[0];\n}',
	].join('\n');
	withSession(session => {
		success(session.loadSource(tools.transpileSource(runtimeBad, options).source));
		assert.throws(() => session.call('at', 1.5));
		assert.throws(() => session.call('at', -1));
		assert.throws(() => session.call('at', 5));
		assert.throws(() => session.call('put', 5));
	});
});
