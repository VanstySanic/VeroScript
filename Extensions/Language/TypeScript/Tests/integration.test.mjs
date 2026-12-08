// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { join, resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { test } from 'node:test';

import { bindScriptConstructor, bindScriptField, bindScriptFunction, bindScriptMethod,
	registerHostFunction, runtimeInfo, Session, version } from 'veroscript-typescript';
import { inspectDeclarations, prepareProject, TypeScriptSourceError } from 'veroscript-typescript/frontend';
import { transpileProject } from 'veroscript-typescript/transpiler';
import { generateHostBindings, generateScriptBindings } from 'veroscript-typescript/bindgen';
import { emitTypeScript } from 'veroscript-typescript/aot';

const require = createRequire(import.meta.url);
const tsc = require.resolve('typescript/bin/tsc');
const packageDirectory = join(require.resolve('veroscript-typescript'), '../..');
const cli = join(packageDirectory, 'Tools/cli.mjs');
const expectedVersion = require(join(packageDirectory, 'package.json')).version;
const vmBackend = process.env.VS_TS_VM;
const jitBackend = process.env.VS_TS_JIT;
const aot = process.env.VS_TS_AOT;
const checkCli = process.env.VS_TS_CLI;
const backends = jitBackend ? ['vm', 'mixed', 'jit'] : ['vm'];

function exec(executable, args, options = {}) {
	const result = spawnSync(executable, args, { encoding: 'utf8', timeout: 30_000, windowsHide: true });
	if (result.error)
	{
		throw result.error;
	}
	assert.equal(result.status === 0, options.success ?? true, result.stderr + result.stdout);
	return result;
}

function typecheck(...files) {
	exec(process.execPath, [tsc, '--target', 'ES2022', '--module', 'NodeNext', '--strict', '--noEmitOnError', ...files]);
}

async function fixture(fn) {
	const root = mkdtempSync(resolve(process.env.VS_TS_TEST_WORK ?? '.', 'vs-ts-'));
	try {
		await fn(root, (name, contents) => {
			const path = join(root, name);
			writeFileSync(path, contents, 'utf8');
			return path;
		});
	}
	finally
	{
		rmSync(root, { recursive: true, force: true });
	}
}

function load(session, source, label) {
	const result = session.loadSource(source, label);
	assert.equal(result.success, true, JSON.stringify(result.diagnostics));
}

async function withSession(backend, body) {
	const session = new Session({ backend, vmBackend, jitBackend });
	try { return await body(session); }
	finally
	{
		session.close();
	}
}

test('installed ESM and CommonJS share the Node binding and package version', () => {
	const sdk = require('veroscript-typescript');
	assert.equal(sdk.Session, Session);
	assert.equal(sdk.version, version);
	assert.equal(version, expectedVersion);
	assert.equal(runtimeInfo().version.split(' ', 1)[0], expectedVersion);
	assert.equal(exec(process.execPath, [cli, '--version']).stdout.trim(), expectedVersion);
});

test('strict TypeScript declarations are usable in ESM and CommonJS', async () => {
	await fixture(async (_, file) => {
		const code = [
			'const session = new Session({ backend: "vm", maxInstructions: 800n });',
			'const f = bindScriptFunction(session, "sum", "int64", ["int64", "int"]);',
			'const result: bigint = f(2n, 3);',
			'session.registerFunction("Host.callBack", "int", [], (_, context) => {',
			'  try { return context.call("entry"); }',
			'  catch (error) {',
			'    const exitCode: number | undefined = (error as import("veroscript-typescript").VeroScriptError).exitCode;',
			'    if (exitCode !== undefined) throw error;',
			'    return 0;',
			'  }',
			'});',
			'registerHostFunction(session, "Host.eq", "bool", ["string", "string"], (a, b) => a === b);',
			'const values: number[] = [];',
			'registerHostFunction(session, "Host.push", "void", ["int"], n => { values.push(n); });',
			'registerHostFunction(session, "Host.ignored", "void", ["int"], n => values.push(n));',
			'registerHostFunction(session, "Host.combine", "int64", ["int64", "bool"], (n, enabled) => enabled ? n + 1n : 0n);',
			'declare const thenable: PromiseLike<void>;',
			'// @ts-expect-error async callback is also invalid when the binding returns void',
			'registerHostFunction(session, "Host.async", "void", ["int"], async n => { values.push(n); });',
			'// @ts-expect-error an ordinary synchronous function returning a promise is invalid',
			'registerHostFunction(session, "Host.promise", "void", [], () => Promise.resolve());',
			'// @ts-expect-error PromiseLike is invalid without a concrete Promise',
			'registerHostFunction(session, "Host.thenable", "void", [], () => thenable);',
			'// @ts-expect-error a union including a Promise is invalid',
			'registerHostFunction(session, "Host.union", "void", ["bool"], ok => ok ? undefined : Promise.resolve());',
			'// @ts-expect-error non-void async callback is invalid',
			'registerHostFunction(session, "Host.asyncValue", "int", [], async () => 7);',
			'// @ts-expect-error Wrong argument type',
			'f(2, 3);',
			'// @ts-expect-error Wrong callback result',
			'registerHostFunction(session, "Host.bad", "bool", [], () => 42);',
			'void result;'
		].join('\n');
		const m = file('esm.mts', 'import { Session, bindScriptFunction, registerHostFunction } from "veroscript-typescript";\n' + code);
		const c = file('cjs.cts', 'import sdk = require("veroscript-typescript");\nconst { Session, bindScriptFunction, registerHostFunction } = sdk;\n' + code);
		typecheck(m, c);
		exec(process.execPath, [tsc, '--strict', '--target', 'ES2022', '--module', 'commonjs',
			'--moduleResolution', 'node', '--noEmit', c]);
	});
});

test('frontend reports physical diagnostics and rejects import outside project', async () => {
	await fixture(async (root, file) => {
		const bad = file('bad.mts', 'export function test(): number { return "bad"; }');
		assert.throws(() => prepareProject(bad), error =>
			error instanceof TypeScriptSourceError && error.diagnostics[0].code === 2322 &&
			error.diagnostics[0].line === 1 && resolve(error.diagnostics[0].file) === bad);
		file('effects.mts', 'class Base {} export class Unsupported extends Base {}');
		assert.throws(() => transpileProject(join(root, 'effects.mts')), /without inheritance/);
		const div = file('division.mts', 'export function f(x: number, y: number): number { return x / y; }');
		assert.throws(() => transpileProject(div), /Unsupported operator/);
		const text = file('text.mts', 'export function f(): string { return "\\uD800"; }');
		assert.throws(() => transpileProject(text), /Unpaired surrogate/);
		const narrowed = file('narrowed.mts', 'export function f(x: 1): number { return x; }');
		assert.throws(() => transpileProject(narrowed), /primitive/);
		const exportList = file('export-list.mts', 'function get(): number { return 1; } export { get };');
		assert.throws(() => inspectDeclarations(exportList), /Export bound declarations directly/);
		assert.throws(() => generateHostBindings(exportList, { moduleSpecifier: './export-list.mjs' }),
			/Export bound declarations directly/);
		file('math.mts', 'export function id(x: number): number { return x; }');
		const nested = join(root, 'nested');
		mkdirSync(nested);
		const a = file('nested/entry.mts', 'import { id } from "../math.mjs"; export function f(): number { return id(1); }');
		assert.throws(() => prepareProject(a), /outside the project root/);
		assert.equal(prepareProject(a, { projectRoot: root }).modules.size, 2);
	});
});

test('explicit tsconfig resolves implementation aliases and type-only declaration files', async () => {
	await fixture(async (root, file) => {
		mkdirSync(join(root, 'models'));
		mkdirSync(join(root, 'src'));
		file('models/math.mts', 'export function increment(n: number): number { return n + 1; }');
		file('src/types.d.ts', 'export type Count = number;');
		const entry = file('src/main.mts', [
			'import { increment } from "@models/math.mjs";',
			'import type { Count } from "./types.js";',
			'export function compute(value: Count): number { return increment(value); }'
		].join('\n'));
		file('base.json', JSON.stringify({
			compilerOptions: {
				target: 'ES2022', module: 'ESNext', moduleResolution: 'Bundler', strict: true,
				baseUrl: '.', paths: { '@models/*': ['models/*'] }
			}
		}));
		const tsconfig = file('tsconfig.json', JSON.stringify({ extends: './base.json', files: ['src/main.mts'] }));
		exec(process.execPath, [tsc, '-p', tsconfig, '--noEmit']);
		assert.throws(() => prepareProject(entry), error =>
			error instanceof TypeScriptSourceError && error.diagnostics.some(item => item.code === 2307));
		const project = prepareProject(entry, { tsconfig });
		assert.equal(project.root, root);
		assert.equal(project.modules.size, 2);
		assert.equal(project.modules.get(project.source).filter(item => item.target.isDeclarationFile).length, 1);
		assert.equal(inspectDeclarations(entry, { tsconfig })[0].parameters[0].type, 'double');
		assert.equal(generateHostBindings(entry, { tsconfig, moduleSpecifier: './main.mjs' }).catalog.functions[0].name, 'compute');
		const result = transpileProject(entry, { tsconfig });
		assert.equal(result.modules.length, 2);
		for (const module of result.modules)
		{
			file(module.fileName, module.code);
		}
		if (checkCli)
		{
			exec(checkCli, ['--check', join(root, result.entry)]);
		}
		const cliResult = exec(process.execPath, [cli, 'frontend', entry, '--tsconfig', tsconfig]);
		assert.equal(JSON.parse(cliResult.stdout).modules.length, 2);
		const generated = join(root, 'translated');
		exec(process.execPath, [cli, 'transpile', entry, '--tsconfig', tsconfig, '--output-dir', generated]);
		const manifest = JSON.parse(readFileSync(join(generated, 'typescript.manifest.json'), 'utf8'));
		assert.equal(manifest.modules.length, 2);
		const bindings = join(root, 'host');
		exec(process.execPath, [cli, 'bind-host', entry, '--tsconfig', tsconfig, '--module-specifier', './main.mjs',
			'--output-dir', bindings]);
		assert.equal(JSON.parse(readFileSync(join(bindings, 'bindings.json'), 'utf8')).functions[0].name, 'compute');
		const inferred = file('src/inferred.mts', [
			'import { Count } from "./types.js";',
			'export function compute(value: Count): Count { return value; }'
		].join('\n'));
		assert.equal(transpileProject(inferred, { tsconfig }).modules.length, 1);

		file('src/declared.d.ts', 'export function consume(value: number): number;');
		const valueUse = file('src/value.mts', [
			'import { consume } from "./declared.js";',
			'export function compute(value: number): number { return consume(value); }'
		].join('\n'));
		assert.equal(prepareProject(valueUse, { tsconfig }).modules.size, 1);
		assert.throws(() => transpileProject(valueUse, { tsconfig }), /Declaration files can only be used by type-only imports/);
	});
});

test('transpilation preserves results for modules, loops, branching and Unicode', async () => {
	await fixture(async (root, file) => {
		const dep = file('数值.mts', [
			'function adjust(x: number): number { return x / 2; }',
			'export function add(x: number, y: number): number { return adjust(x + y); }'
		].join('\n'));
		const input = file('main.mts', [
			'import { add as calculate } from "./数值.mjs";',
			'export function total(n: number): number {',
			'  let sum = 0;',
			'  for (let i = 0; i < n; i++) {',
			'    if (i === 2) continue;',
			'    sum += calculate(i, n);',
			'  }',
			'  return sum;',
			'}',
			'export function text(value: string, upper: boolean): string {',
			'  return upper ? value + "😀" : "\\u0000" + value;',
			'}'
		].join('\n'));
		typecheck(dep, input);
		const native = await import(pathToFileURL(join(root, 'main.mjs')).href);
		const dest = join(root, 'generated');
		exec(process.execPath, [cli, 'transpile', input, '--output-dir', dest]);
		const manifest = JSON.parse(readFileSync(join(dest, 'typescript.manifest.json'), 'utf8'));
		assert.equal(manifest.modules.length, 2);
		assert.ok(manifest.modules[0].mappings.some(mapping => resolve(mapping.source) === input && mapping.line === 4));
		assert.match(exec(process.execPath, [cli, 'transpile', input, '--output-dir', dest], { success: false }).stderr, /already exists/);
		for (const backend of backends)
		{
			await withSession(backend, session => {
				const result = session.loadFile(join(dest, manifest.entry));
				assert.equal(result.success, true, backend + ' ' + JSON.stringify(result.diagnostics));
				const total = bindScriptFunction(session, manifest.exports[0].scriptName, 'double', ['double']);
				const text = bindScriptFunction(session, manifest.exports[1].scriptName, 'string', ['string', 'bool']);
				for (const n of [-2, 0, 1, 3, 4.25, 71])
				{
					assert.equal(total(n), native.total(n), backend);
				}
				for (const s of ['', '字形'])
				{
					for (const upper of [false, true])
					{
						assert.equal(text(s, upper), native.text(s, upper), backend);
					}
				}
			});
		}
		const earlier = readFileSync(input, 'utf8');
		file('main.mts', earlier.replace('export function total', 'function helper(): void {}\nexport function total'));
		const edited = transpileProject(input);
		assert.deepEqual(edited.exports.map(item => item.scriptName), manifest.exports.map(item => item.scriptName));
		assert.notEqual(transpileProject(input, { moduleName: 'OtherProject' }).exports[0].scriptName, edited.exports[0].scriptName);
	});
});

test('typed bindings handle overloads, uint64, synchronous host callbacks and catalog generation', async () => {
	await fixture(async (root, file) => {
		const implementation = file('host.mts', 'export function doubleIt(input: number): number { return input * 2; }\n');
		const generated = generateHostBindings(implementation, { moduleSpecifier: './host.mjs', namespace: 'Host' });
		const host = file('bind-host.mts', generated.code);
		const catalog = file('bindings.json', JSON.stringify(generated.catalog));
		if (checkCli)
		{
			exec(checkCli, ['bindings', 'validate', catalog]);
		}
		typecheck(implementation, host);
		const bridge = await import(pathToFileURL(join(root, 'bind-host.mjs')).href);
		const session = new Session({ vmBackend });
		try {
			bridge.registerBindings(session);
			assert.throws(() => registerHostFunction(session, 'Host.async', 'void', [], async () => {}), /synchronous/);
			registerHostFunction(session, 'Host.signed', 'int64', ['int64'], value => value + 1n);
			load(session, [
				'namespace N {',
				'  export int add(int x) { return x + 1; }',
				'  export double add(double x) { return Host::doubleIt(x); }',
				'}',
				'export uint64 echo(uint64 n) { return n; }',
				'export int64 signedEcho(int64 n) { return Host::signed(n); }',
				'export void noop() {}',
				'int privateFunction() { return 1; }'
			].join('\n'));
			const reflection = session.exportReflection();
			const output = generateScriptBindings(reflection, { functions: ['N.add', 'echo', 'signedEcho', 'noop'] });
			const script = file('bind-script.mts', output);
			typecheck(script);
			const { bindScript } = await import(pathToFileURL(join(root, 'bind-script.mjs')).href);
			const typed = bindScript(session);
			const group = reflection.freeFunctions.filter(entry => entry.name === 'add');
			assert.equal(typed[group.find(entry => entry.returnType === 'int').linkageName](6), 7);
			assert.equal(typed[group.find(entry => entry.returnType === 'double').linkageName](3.5), 7);
			assert.equal(typed.echo(18446744073709551615n), 18446744073709551615n);
			assert.throws(() => typed.echo(1), /Expected bigint/);
			assert.throws(() => typed.echo(18446744073709551616n), RangeError);
			assert.equal(typed.signedEcho(5n), 6n);
			assert.equal(typed.noop(), undefined);
			assert.throws(() => generateScriptBindings(reflection, { functions: ['privateFunction'] }), /Unknown exported/);
		}
		finally
		{
			session.close();
		}
	});
});

test('AOT is compiled by TypeScript and matches VeroScript evaluation and errors', { skip: !aot }, async () => {
	await fixture(async (root, file) => {
		const source = [
			'int square(int n) { return n * n; }',
			'export int total(int n) {',
			'  int result = 0;',
			'  for (int i = 0; i < n; i = i + 1) {',
			'    if (i == 2) continue;',
			'    result += square(i);',
			'  }',
			'  return result;',
			'}',
			'export int divide(int a, int b) { return a / b; }',
			'export double ratio(double a, double b) { return a / b; }',
			'export string text(string prefix, bool active) {',
			'  return active ? prefix + "字形" : "";',
			'}'
		].join('\n');
		const script = file('动画.vs', source);
		const output = join(root, 'native.mts');
		exec(process.execPath, [cli, 'aot', script, '--generator', aot, '--output', output]);
		typecheck(output);
		const native = await import(pathToFileURL(join(root, 'native.mjs')).href);
		for (const backend of backends)
		{
			await withSession(backend, session => {
				load(session, source, script);
				const total = bindScriptFunction(session, 'total', 'int', ['int']);
				const divide = bindScriptFunction(session, 'divide', 'int', ['int', 'int']);
				const ratio = bindScriptFunction(session, 'ratio', 'double', ['double', 'double']);
				const text = bindScriptFunction(session, 'text', 'string', ['string', 'bool']);
				for (const n of [-5, 0, 3, 23])
				{
					assert.equal(native.total(n), total(n), backend);
				}
				for (const [a, b] of [[-1, 2], [23, -3], [0, 10], [7, 2]]) {
					assert.equal(native.divide(a, b), divide(a, b), backend);
					assert.equal(native.ratio(a, b), ratio(a, b), backend);
				}
				assert.equal(native.text('值', true), text('值', true), backend);
				assert.throws(() => native.divide(-2147483648, -1), /integer overflow/);
				assert.throws(() => divide(-2147483648, -1), /overflow/);
				assert.throws(() => native.ratio(1, 0), /division by zero/);
				assert.throws(() => ratio(1, 0), /division[ _]by[ _]zero/);
			});
		}
		const unsupported = file('unsupported.vs', 'int f() { static int i = 0; return i; }');
		assert.throws(() => emitTypeScript(unsupported, { generator: aot }), /unsupported.vs:1:.+: TypeScript AOT requires an ordinary initialized local variable/);
	});
});

test('generated host classes preserve identity and expose selected TypeScript members', async () => {
	await fixture(async (root, file) => {
		const input = file('implementation.mts', [
			'export class Counter {',
			'  #value: number;',
			'  label: string = "";',
			'  readonly kind: string = "counter";',
			'  constructor(value: number) { this.#value = value; }',
			'  get value(): number { return this.#value; }',
			'  set value(next: number) { this.#value = next; }',
			'  add(n: number): number { return this.#value += n; }',
			'  link(other: Holder): Holder { return other; }',
			'  static create(n: number): Counter { return new Counter(n); }',
			'}',
			'export class Holder {',
			'  constructor() {}',
			'  copy(value: Counter): Counter { return value; }',
			'}',
			'export function get(counter: Counter): number { return counter.value; }',
		].join('\n'));
		const native = generateHostBindings(input, { moduleSpecifier: './implementation.mjs', namespace: 'Api' });
		const inspected = inspectDeclarations(input);
		assert.deepEqual(inspected.map(item => item.name), ['Counter', 'Holder', 'get']);
		assert.ok(inspected[0].members.some(member => member.kind === 'getter' && member.name === 'value'));
		const hostOutput = file('bind-host.mts', native.code);
		const catalogPath = file('bindings.json', JSON.stringify(native.catalog));
		if (checkCli)
		{
			exec(checkCli, ['bindings', 'validate', catalogPath]);
		}
		const script = [
			'export double update(Api::Counter owner) {',
			'  owner.value = 7.0;',
			'  owner.label = "changed";',
			'  Api::Holder cell = Api::Holder();',
			'  return Api::get(cell.copy(owner)) + owner.link(cell).copy(owner).add(2.0);',
			'}',
			'export Api::Counter create() { return Api::Counter::create(12.0); }'
		].join('\n');
		const scriptFile = file('host-use.vs', script);
		if (checkCli)
		{
			exec(checkCli, ['--check', '--binding-catalog', catalogPath, scriptFile]);
		}
		typecheck(input, hostOutput);
		const bridge = await import(pathToFileURL(join(root, 'bind-host.mjs')).href);
		const { Counter } = await import(pathToFileURL(join(root, 'implementation.mjs')).href);
		for (const backend of backends)
		{
			await withSession(backend, session => {
				const bindings = bridge.registerBindings(session);
				const object = new Counter(1);
				const instance = bindings.Counter.bind(object);
				const duplicate = bindings.Counter.bind(object);
				try {
					load(session, script);
					assert.equal(bindings.Counter.get(instance), object);
					assert.equal(bindings.Counter.get(duplicate), object);
					assert.equal(session.call('update', instance).value, 16);
					assert.equal(object.value, 9);
					assert.equal(object.label, 'changed');
					assert.equal(object.kind, 'counter');
					const made = session.call('create');
					try { assert.equal(bindings.Counter.get(made).value, 12); }
					finally
					{
						made.dispose();
					}
				}
				finally
				{
					duplicate.dispose();
					instance.dispose();
				}
			});
		}
	});
});

test('script class bindings dispatch methods, type arguments and retained instances', async () => {
	await fixture(async (root, file) => {
		await withSession('vm', async session => {
			load(session, [
				'namespace Model {',
				'  export class Counter {',
				'  public:',
				'    int value = 0;',
				'    int add(int delta) { value += delta; return value; }',
				'    double add(double delta) { return delta + 0.5; }',
				'    Counter(int initial) { value = initial; }',
				'    Counter keep(Counter other) { return other; }',
				'    static int start() { return 8; }',
				'  private: int hidden = 101;',
				'  };',
				'  export int answer() { return 42; }',
				'}',
				'export Model::Counter identity(Model::Counter obj) { return obj; }',
				'export class Other { public: int value = 22; };'
			].join('\n'));
			const output = generateScriptBindings(session.exportReflection(), {
				functions: ['identity'],
				classes: [{ name: 'Model.Counter', construct: true, methods: ['add', 'keep'], staticMethods: ['start'],
					fields: [{ name: 'value', writable: true }] }]
			});
			assert.doesNotMatch(output, /hidden/);
			const bridge = file('classes.mts', output);
			typecheck(bridge);
			const reflection = file('reflection.json', JSON.stringify(session.exportReflection()));
			const spec = file('selection.json', JSON.stringify([{ name: 'Model.Counter', fields: [{ name: 'value' }] }]));
			const classOnly = join(root, 'class-only.mts');
			exec(process.execPath, [cli, 'bind-script', reflection, '--class-spec', spec, '--no-functions', '--output', classOnly]);
			typecheckGenerated(classOnly);
			const bindings = await import(pathToFileURL(join(root, 'classes.mjs')).href);
			const tools = bindings.bindClasses(session)['Model.Counter'];
			const value = tools.constructors['(int)'](10);
			const other = session.construct('Other');
			try {
				assert.equal(bindScriptFunction(session, 'Model::answer', 'int', [])(), 42);
				const qualified = bindScriptConstructor(session, 'Model::Counter', ['int'])(2);
				try {
					const field = bindScriptField(session, 'Model::Counter', 'value', 'int');
					assert.equal(bindScriptMethod(session, 'Model::Counter', 'add', 'int', ['int'])(qualified, 3), 5);
					assert.equal(field.get(qualified), 5);
				}
				finally
				{
					qualified.dispose();
				}
				assert.equal(tools.staticMethods.start(), 8);
				assert.equal(tools.methods['add(double)'](value, 2.25), 2.75);
				assert.equal(tools.methods['add(int)'](value, 2), 12);
				assert.throws(() => tools.fields.value.get(other), /Model.Counter/);
				const retained = bindings.bindScript(session).identity(value);
				try {
					const alias = tools.methods.keep(value, retained);
					try { tools.fields.value.set(alias, 80); }
					finally
					{
						alias.dispose();
					}
					assert.equal(tools.fields.value.get(value), 80);
				}
				finally
				{
					retained.dispose();
				}
			}
			finally
			{
				value.dispose();
				other.dispose();
			}
		});
	});
});

test('transpiler preserves class construction, access and reference semantics', async () => {
	await fixture(async (root, file) => {
		const input = file('objects.mts', [
			'export class Counter {',
			'  private count: number;',
			'  readonly initial: number;',
			'  label: string = "tag";',
			'  constructor(start: number) { this.count = start; this.initial = start; }',
			'  add(delta: number): number { this.count += delta; return this.count; }',
			'  static echo(x: number): number { return x; }',
			'}',
			'export function run(n: number): number {',
			'  const primary = new Counter(n);',
			'  const alias = primary;',
			'  alias.add(2);',
			'  return primary.initial + Counter.echo(primary.add(1));',
			'}',
			'export function make(n: number): Counter { return new Counter(n); }'
		].join('\n'));
		typecheck(input);
		const js = await import(pathToFileURL(join(root, 'objects.mjs')).href);
		const result = transpileProject(input);
		assert.deepEqual(result.classes[0].members.map(member => member.name), ['initial', 'label', 'add', 'echo']);
		for (const module of result.modules)
		{
			file(module.fileName, module.code);
		}
		for (const backend of backends)
		{
			await withSession(backend, session => {
				const loaded = session.loadFile(join(root, result.entry));
				assert.ok(loaded.success, JSON.stringify(loaded.diagnostics));
				const run = result.exports.find(item => item.name === 'run');
				for (const n of [-1, 0, 6.25]) {
					assert.equal(bindScriptFunction(session, run.scriptName, run.returnType, ['double'])(n), js.run(n));
				}
				const make = result.exports.find(item => item.name === 'make');
				const value = bindScriptFunction(session, make.scriptName, make.returnType, ['double'])(4);
				try {
					const name = result.classes[0].members.find(member => member.name === 'initial').scriptName;
					assert.equal(session.getField(value, name).value, 4);
				}
				finally
				{
					value.dispose();
				}
			});
		}
	});
});

test('AOT exports classes and matches native constructor, field and method results', { skip: !aot }, async () => {
	await fixture(async (root, file) => {
		const code = [
			'export class Counter {',
			'private:',
			'  int count;',
			'public:',
			'  const int first;',
			'  int exposed;',
			'  Counter(int n) : first(n), exposed(n) { count = n; }',
			'  int add(int delta) { this.count += delta; return count; }',
			'  int readExposed() { return exposed; }',
			'  Counter keep(Counter other) { return other; }',
			'  static Counter make(int n) { return Counter(n); }',
			'};',
			'export int run(int n) {',
			'  auto item = Counter::make(n);',
			'  Counter alias = item;',
			'  alias.add(5);',
			'  return item.keep(alias).add(1) + item.first;',
			'}',
			'export int read(Counter item) { return item.first; }'
		].join('\n');
		const input = file('class.vs', code);
		const output = file('aot.mts', emitTypeScript(input, { generator: aot }));
		const consumer = file('consume.mts', [
			'import { Counter, read, run } from "./aot.mjs";',
			'const item = new Counter(14);',
			'if (run(3) !== 12 || item.add(1) !== 15 || read(item) !== 14) throw Error("bad AOT result");',
			'if (item.readExposed() !== 14) throw Error("bad field initializer");',
			'item.exposed = 40;',
			'if (item.readExposed() !== 40) throw Error("bad field write");',
			'for (const bad of [0.25, 2147483648, NaN]) {',
			'  let rejected = false;',
			'  try { item.exposed = bad; } catch (e) { rejected = e instanceof RangeError; }',
			'  if (!rejected || item.readExposed() !== 40) throw Error("incorrect int32 field write");',
			'}',
			'// @ts-expect-error Private field stays private',
			'if (false) item.count = 0;',
			'// @ts-expect-error Const field stays readonly',
			'if (false) item.first = 0;'
		].join('\n'));
		typecheck(output, consumer);
		const native = await import(pathToFileURL(join(root, 'aot.mjs')).href);
		await import(pathToFileURL(join(root, 'consume.mjs')).href);
		for (const backend of backends)
		{
			await withSession(backend, session => {
				load(session, code, input);
				const run = bindScriptFunction(session, 'run', 'int', ['int']);
				for (const value of [-4, 0, 2, 73])
				{
					assert.equal(native.run(value), run(value), backend);
				}
			});
		}
	});
});

// Some TypeScript settings flag unused imports or helpers in generated files.
function typecheckGenerated(...files) {
	exec(process.execPath, [tsc, '--target', 'ES2022', '--module', 'NodeNext', '--strict',
		'--verbatimModuleSyntax', '--noUnusedLocals', '--noUnusedParameters', '--noEmitOnError', ...files]);
}

test('type-only class aliases retain native imports and source positions', async () => {
	await fixture(async (root, file) => {
		file('alias.mts', 'import type { Counter } from "./classes.mjs"; export type Shared = Counter;');
		file('classes.mts', 'export class Counter { count: number = 5; get(): number { return this.count; } }');
		const entry = file('main.mts', [
			'"use strict";',
			'import type { Shared } from "./alias.mjs";',
			'export function get(item: Shared): number { return item.get(); }'
		].join('\n'));
		const result = transpileProject(entry);
		const generated = result.modules.find(item => item.fileName === result.entry);
		assert.equal((generated.code.match(/^import /gm) ?? []).length, 1);
		assert.equal(generated.mappings[0].line, 3);
		assert.ok(generated.mappings.some(m => m.line === 3 && m.generatedLine > 1));
		for (const module of result.modules)
		{
			file(module.fileName, module.code);
		}
		for (const backend of backends)
		{
			await withSession(backend, session => {
				const loaded = session.loadFile(join(root, result.entry));
				assert.ok(loaded.success, JSON.stringify(loaded.diagnostics));
				const value = session.construct(result.classes[0].scriptName);
				try {
					const fn = result.exports.find(item => item.name === 'get');
					assert.equal(bindScriptFunction(session, fn.scriptName, fn.returnType, fn.parameters.map(p => p.type))(value), 5);
				}
				finally
				{
					value.dispose();
				}
			});
		}
	});
});

test('a private class cannot become an unusable public manifest type', async () => {
	await fixture(async (_, file) => {
		const input = file('private.mts', 'class Internal {} export function make(): Internal { return new Internal(); }');
		assert.throws(() => transpileProject(input), error => error instanceof TypeScriptSourceError &&
			error.diagnostics[0].line === 1 && /Export the class used by this public signature/.test(error.message));
	});
});

test('a rejected Promise returned by a synchronous host callback does not terminate Node', async () => {
	await fixture(async (_, file) => {
		const child = file('callback.cjs', [
			'const assert = require("node:assert/strict");',
			'const { Session, registerHostFunction } = require("veroscript-typescript");',
			'const session = new Session({ vmBackend: process.env.VS_TS_VM });',
			'try {',
			'  registerHostFunction(session, "Host.bad", "void", [], () => Promise.reject(new Error("unexpected rejection")));',
			'  assert.ok(session.loadSource("export void run() { Host::bad(); } export int read() { return 7; }").success);',
			'  assert.throws(() => session.call("run"), /cannot return a promise/);',
			'  const result = session.call("read");',
			'  try { assert.equal(result.value, 7); } finally { result.dispose(); }',
			'} finally { session.close(); }',
			'setImmediate(() => console.log("host process survived"));'
		].join('\n'));
		assert.equal(exec(process.execPath, ['--unhandled-rejections=strict', child]).stdout.trim(), 'host process survived');
	});
});

test('a thenable from an untyped callback is rejected without running it', async () => {
	await withSession('vm', session => {
		let called = false;
		registerHostFunction(session, 'Host.thenable', 'void', [], () => ({ then() { called = true; } }));
		load(session, 'export void run() { Host::thenable(); }');
		assert.throws(() => session.call('run'), /cannot return a thenable/);
		assert.equal(called, false);
	});
});

test('AOT output uses only the generated helpers needed by the source', { skip: !aot }, async () => {
	await fixture(async (_, file) => {
		const input = file('scalars.vs', 'export double transit(double n) { return n + 2.0; }');
		const code = emitTypeScript(input, { generator: aot });
		assert.doesNotMatch(code, /\bvs_i32\b|\bvs_div\b|\r/);
		typecheckGenerated(file('scalars.mts', code));
	});
});
