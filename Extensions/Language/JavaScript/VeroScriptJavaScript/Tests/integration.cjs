// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { Worker } = require('node:worker_threads');
const { pathToFileURL } = require('node:url');

const root = process.env.VS_JS_PACKAGE;
const expectedVersion = require('../package.json').version;
const { Session, Value, localization, version, runtimeInfo } = require(root);
const options = {
	backend: process.env.VS_JS_BACKEND || 'vm',
	jitBackend: process.env.VS_JS_BACKEND === 'vm' ? undefined : process.env.VS_JS_JIT || undefined,
	stdlibPaths: process.env.VS_JS_STDLIB ? [process.env.VS_JS_STDLIB] : [],
};

function fixture(extra, work) {
	const session = new Session({ ...options, ...extra });
	try {
		return work(session);
	}
	finally
	{
		session.close();
	}
}

function succeeds(result) {
	assert.equal(result.success, true, JSON.stringify(result.diagnostics));
	return result;
}

test('CommonJS and ESM load the same native SDK', async () => {
	assert.equal(version, expectedVersion);
	const manifest = require(path.join(root, 'package.json'));
	assert.equal(manifest.version, expectedVersion);
	assert.deepEqual(manifest.os, [process.platform]);
	assert.ok(!manifest.cpu || manifest.cpu.includes(process.arch));
	assert.equal(runtimeInfo().version.split(' ', 1)[0], expectedVersion);
	assert.equal(typeof runtimeInfo().capabilities, 'bigint');
	assert.equal((await import(pathToFileURL(path.join(root, 'index.mjs')))).Session, Session);
});

test('typed values preserve numeric ranges, Unicode and container types', () => {
	assert.equal(new Value(-9223372036854775808n).value, -9223372036854775808n);
	assert.equal(new Value(18446744073709551615n, 'uint64').value, 18446744073709551615n);
	assert.throws(() => new Value(18446744073709551616n, 'uint64'), RangeError);
	assert.throws(() => new Value(2 ** 53), RangeError);
	assert.throws(() => new Value(256, 'uint8'), RangeError);
	assert.equal(new Value('a\0字🪁').value, 'a\0字🪁');
	assert.equal(new Value('a\0字🪁', 'wstring').value, 'a\0字🪁');
	assert.deepEqual([...Value.fromBytes(Uint8Array.of(0, 0xff, 0x80)).bytes], [0, 0xff, 0x80]);
	assert.equal(new Value('🌱\ufffd').value, '🌱\ufffd');
	assert.throws(() => new Value('a\ud800b'), /Unpaired UTF-16 surrogate/);
	assert.equal(new Value('a\ud800b', 'wstring').value, 'a\ud800b');
	assert.ok(Object.is(new Value(-0).value, -0));
	assert.equal(new Value(null).isNull, true);
	assert.equal(new Value().kind, 'undefined');
	const empty = new Value();
	assert.equal(empty.clone().value, undefined);
	const replaced = new Value(42);
	replaced.set(empty);
	assert.equal(replaced.kind, 'undefined');
	empty.dispose();
	assert.throws(() => empty.clone(), { status: 11 });

	const sequence = Value.sequence('deque', 'int', [11, 22]);
	assert.equal(sequence.size, 2n);
	assert.equal(sequence.at(1).value, 22);
	assert.throws(() => sequence.at(2));
	const map = Value.map('orderedMap', 'string', 'int', [['值', 27]]);
	assert.equal(map.lookup('值').value, 27);
	assert.equal(map.lookup('missing'), undefined);
	assert.equal(map.has('missing'), false);
	assert.equal(Value.set('set', 'int', [1, 1, 2]).size, 2n);
	assert.equal(Value.set('set', 'int', [1, 2]).has(2), true);
	const clone = sequence.clone();
	sequence.dispose();
	sequence.dispose();
	assert.throws(() => sequence.value, { status: 11 });
	assert.equal(clone.at(0).value, 11);
});

test('persistent session, object fields and call write-back', () => fixture({ hotReload: true }, session => {
	assert.equal(session.isLoaded, false);
	succeeds(session.loadSource(`
		int Counter = 10;
		class Item {
		public:
			int number = 7;
			int read(int extra) { return number + extra; }
		};
		void increment(ref int output) { output += 2; }
		int main() { print("hello {}", Counter); return 5; }
	`));
	assert.equal(session.isLoaded, true);
	assert.equal(succeeds(session.run()).exitCode, 5);
	assert.deepEqual(session.drainOutput(), ['hello 10']);
	assert.deepEqual(session.drainOutput(), []);
	const item = session.construct('Item');
	assert.equal(session.getField(item, 'number').value, 7);
	session.setField(item, 'number', 31);
	assert.equal(session.callMethod(item, 'read', 2).value, 33);
	session.setGlobal('Counter', 18);
	assert.equal(session.getGlobal('Counter').value, 18);
	const ref = new Value(3);
	session.call('increment', ref).dispose();
	assert.equal(ref.value, 5);
	assert.equal(typeof session.exportReflection(), 'object');
	assert.equal(typeof session.exportBindings(), 'object');
	assert.equal(session.vmBackend.id, 'vs-bytecode');
	assert.equal(typeof session.jitStatistics.dispatches, 'bigint');
	const variant = session.variant('int', 51);
	const unpacked = variant.unpackVariant();
	assert.equal(unpacked.typeName, 'int');
	assert.equal(unpacked.value.value, 51);
	assert.equal(session.variant().unpackVariant(), undefined);
	assert.throws(() => session.clear(), /release external value roots/i);
	item.dispose();
	variant.dispose();
	unpacked.value.dispose();
	session.clear();
	assert.equal(session.isLoaded, false);
}));

test('host callbacks can call script, update refs and report exceptions', () => fixture({}, session => {
	let returnedContext;
	let returnedArgument;
	session.registerFunction('Host::Evaluate', 'int', [{ type: 'int', mode: 'ref' }], ([argument], context) => {
		returnedContext = context;
		returnedArgument = argument;
		const value = context.call('doubleValue', argument.value).value;
		argument.value = value;
		return value + 1;
	});
	session.registerFunction('Host::Fail', 'void', [], () => { throw new Error('host failed'); });
	session.registerFunction('Host::Reenter', 'void', [], () => session.clear());
	succeeds(session.loadSource(`
		int doubleValue(int a) { return a * 2; }
		int main() { int x = 5; int result = Host::Evaluate(ref x); return result + x; }
		void fail() { Host::Fail(); }
		void reenter() { Host::Reenter(); }
	`));
	assert.equal(succeeds(session.run()).exitCode, 21);
	assert.throws(() => returnedArgument.value, { status: 11 });
	assert.throws(() => returnedContext.call('doubleValue', 2), { status: 11 });
	assert.throws(() => session.call('fail'), /host failed/i);
	assert.throws(() => session.call('reenter'), /session is executing/i);
	assert.equal(session.call('doubleValue', 4).value, 8);
}));

test('retained script callables survive release of the value wrapper', () => fixture({}, session => {
	succeeds(session.loadSource(`
		int twice(int value) { return value * 2; }
		function(int)->int makeCallable() { return twice; }
	`));
	const value = session.call('makeCallable');
	const callable = session.retainCallable(value);
	value.dispose();
	assert.equal(callable.isValid, true);
	assert.equal(callable.invoke(21).value, 42);
	callable.dispose();
	assert.equal(callable.isValid, false);
	assert.throws(() => callable.invoke(2), { status: 11 });
}));

test('value-returning invocations report script exit without committing reference arguments', () => fixture({}, session => {
	succeeds(session.loadSource(`
		int stop(ref int value) { value = 101; exit(0); return 99; }
		class Item { public: int stop(ref int value) { value = 102; exit(23); return 99; } };
		class Stopped { public: Stopped() { exit(24); } };
		int stopCallable() { exit(25); return 99; }
		function()->int makeCallable() { return stopCallable; }
		int answer() { return 42; }
		int main() { exit(26); return 99; }
	`));
	const value = new Value(40);
	const item = session.construct('Item');
	const functionValue = session.call('makeCallable');
	const callable = session.retainCallable(functionValue);
	try {
		assert.throws(() => session.call('stop', value), /Script requested exit with code 0$/u);
		assert.equal(value.value, 40);
		assert.throws(() => session.callMethod(item, 'stop', value), /Script requested exit with code 23$/u);
		assert.equal(value.value, 40);
		assert.throws(() => session.construct('Stopped'), /Script requested exit with code 24$/u);
		assert.throws(() => callable.invoke(), /Script requested exit with code 25$/u);
		const answer = session.call('answer');
		assert.equal(answer.value, 42);
		answer.dispose();
		assert.deepEqual(session.run(), { success: true, exitRequested: true, exitCode: 26, diagnostics: [] });
	}
	finally
	{
		callable.dispose();
		functionValue.dispose();
		item.dispose();
		value.dispose();
	}
}));

test('nested named and callable invocations report exits and only commit refs on return', () => fixture({}, session => {
	let target;
	let callable;
	let observed;
	session.registerFunction('Host::Probe', 'int', [{ type: 'int', mode: 'ref' }], ([argument], context) => {
		observed = {};
		try {
			const result = callable ? context.invoke(callable, argument) : context.call(target, argument);
			observed.value = result.value;
			result.dispose();
			return observed.value;
		}
		catch (error)
		{
			observed.error = error;
			if (error.exitCode !== undefined)
			{
				try
				{
					context.call('mustNotRun').dispose();
				}
				catch (pending)
				{
					observed.pendingExitCode = pending.exitCode;
				}
			}
			throw error;
		}
		finally
		{
			observed.ref = argument.value;
		}
	});
	succeeds(session.loadSource(`
		int returnZero(ref int value) { value = 91; return 0; }
		int exitZero(ref int value) { value = 91; exit(0); return 99; }
		int exitThirteen(ref int value) { value = 91; exit(13); return 99; }
		int failNested(ref int value) { value = 91; assert(value == 0); return 99; }
		function(ref int)->int getCallable(int index) {
			if (index == 0) return returnZero;
			if (index == 1) return exitZero;
			if (index == 2) return exitThirteen;
			return failNested;
		}
		int mustNotRun() { exit(99); return 99; }
		int entry(ref int value) { return Host::Probe(ref value); }
		int main() { int value = 7; return entry(ref value); }
		int reuse() { return 42; }
	`));

	const targets = [
		{ name: 'returnZero', ref: 91 },
		{ name: 'exitZero', ref: 7, exitCode: 0 },
		{ name: 'exitThirteen', ref: 7, exitCode: 13 },
		{ name: 'failNested', ref: 7, failure: true }
	];
	for (const byCallable of [false, true])
	{
		for (const [index, expected] of targets.entries())
		{
			target = expected.name;
			observed = undefined;
			const input = new Value(7);
			try {
				callable = byCallable ? session.call('getCallable', index) : undefined;
				if (expected.exitCode !== undefined)
				{
					assert.throws(() => session.call('entry', input), {
						name: 'VeroScriptError', status: 4, exitCode: expected.exitCode
					});
					assert.equal(observed.error.exitCode, expected.exitCode);
					assert.equal(observed.pendingExitCode, expected.exitCode);
					assert.deepEqual(session.run(), {
						success: true, exitRequested: true, exitCode: expected.exitCode, diagnostics: []
					});
				}
				else if (expected.failure)
				{
					assert.throws(() => session.call('entry', input), { name: 'VeroScriptError', status: 4 });
					assert.equal(observed.error.status, 4);
					assert.equal('exitCode' in observed.error, false);
				}
				else
				{
					const result = session.call('entry', input);
					assert.equal(result.value, 0);
					result.dispose();
					assert.equal(observed.value, 0);
				}
				assert.equal(observed.ref, expected.ref);
				assert.equal(input.value, expected.ref);
				const after = session.call('reuse');
				assert.equal(after.value, 42);
				after.dispose();
			}
			finally
			{
				input.dispose();
				callable?.dispose();
			}
		}
	}
}));

test('destructor callbacks cannot close their session during value disposal', () => fixture({}, session => {
	let released = 0;
	session.registerFunction('releaseFromScript', 'void', [], () => {
		++released;
		assert.throws(() => session.close(), { status: 13 });
	});
	succeeds(session.loadSource(`
		class Resource { public: ~Resource() { releaseFromScript(); } };
		Resource openResource() { return Resource(); }
		int answer() { return 42; }
	`));
	const resource = session.call('openResource');
	assert.equal(released, 0);
	resource.dispose();
	assert.equal(released, 1);
	assert.equal(session.call('answer').value, 42);
}));

test('JavaScript host classes support constructors, methods and receiver identity', () => fixture({}, session => {
	const type = session.registerClass('JavaScriptCounter', { documentation: 'Counter owned by Node.js' });
	type.registerConstructor(['int'], ([initial]) => ({ count: initial.value }));
	type.registerMember('method', 'add', 'int', ['int'], ([increment], { receiver }) => receiver.count += increment.value);
	type.registerMember('method', 'read', 'int', [], (_, { receiver }) => receiver.count, { const: true });
	type.registerMember('staticMethod', 'initial', 'int', [], () => 25);
	type.registerMember('getter', 'count', 'int', [], (_, { receiver }) => receiver.count, { const: true });
	type.registerMember('setter', 'count', 'void', ['int'], ([value], { receiver }) => { receiver.count = value.value; });
	succeeds(session.loadSource(`
		int main() {
			JavaScriptCounter counter = JavaScriptCounter(JavaScriptCounter::initial());
			counter.add(15);
			counter.count = counter.count + 2;
			return counter.read();
		}
		int useCounter(JavaScriptCounter counter) { return counter.add(3); }
	`));
	assert.equal(succeeds(session.run()).exitCode, 42);
	const js = { count: 4 };
	const boxed = type.create(js);
	assert.equal(session.getHostObject(boxed), js);
	assert.equal(session.call('useCounter', boxed).value, 7);
	assert.equal(js.count, 7);
	fixture({}, foreign => assert.throws(() => foreign.getHostObject(boxed), /does not belong/));
	boxed.dispose();
}));

test('disposing the final bound Value releases its JavaScript instance in an idle session', async () => {
	const session = new Session(options);
	try {
		const host = session.registerClass('Resource');
		succeeds(session.loadSource('bool same(Resource first, Resource second) { return first == second; }'));
		function bindAndDispose() {
			const object = {};
			const ref = new WeakRef(object);
			const first = host.bind(object);
			const second = first.clone();
			first.dispose();
			const third = host.bind(object);
			assert.equal(session.call('same', second, third).value, true);
			second.dispose();
			third.dispose();
			return ref;
		}
		const object = bindAndDispose();
		await new Promise(resolve => setImmediate(resolve));
		global.gc();
		await new Promise(resolve => setImmediate(resolve));
		assert.equal(object.deref(), undefined);
		assert.equal(session.isLoaded, true);
	}
	finally
	{
		session.close();
	}
});

test('class binding can be retried after a bad member and owns its signatures', () => fixture({}, session => {
	class Counter {
		read(increment) { return increment + 1; }
	}
	const parameters = [{ name: 'increment', type: 'int' }];
	assert.throws(() => session.bindClass('RetryCounter', Counter, {
		members: [{ kind: 'method', name: 'missing', type: 'int', parameters }],
	}), /missing/);
	assert.equal(session.registeredClass('RetryCounter'), undefined);
	const host = session.bindClass('RetryCounter', Counter, {
		constructors: [{}],
		members: [{ kind: 'method', name: 'read', type: 'int', parameters }],
	});
	parameters[0].type = 'string';
	succeeds(session.loadSource('int main() { return RetryCounter().read(41); }'));
	assert.equal(succeeds(session.run()).exitCode, 42);
	const value = host.bind(new Counter());
	assert.ok(session.getHostObject(value) instanceof Counter);
	value.dispose();
}));

test('structured scalar descriptors marshal like scalar names', () => fixture({}, session => {
	const array = { kind: 'array', typeArguments: [{ kind: 'double' }] };
	session.bindFunction('sumOf', { kind: 'double' }, ['double', array, { kind: 'double' }],
		(first, items, last) => first + items.reduce((sum, item) => sum + item, 0) + last);
	session.bindFunction('sample', array, [], () => [0.5, 1.5]);
	succeeds(session.loadSource(`
		double answer() {
			double total = sumOf(1.25, sample(), 2.25);
			return total;
		}
	`));
	assert.equal(session.call('answer').value, 5.5);
}));

test('host registration rejects functions that cannot run synchronously', () => fixture({}, session => {
	const type = session.registerClass('HostType');
	assert.throws(() => type.registerConstructor([], function* () {}), /synchronous/);
	assert.throws(() => session.registerFunction('answer', 'void', [], function* () {}), /synchronous/);
	assert.throws(() => session.bindFunction('answer', 'int', [], async () => 41), /synchronous/);
	session.bindFunction('answer', 'int', [], () => 42);
	succeeds(session.loadSource('int main() { return answer(); }'));
	assert.equal(succeeds(session.run()).exitCode, 42);
}));

test('compile diagnostics and execution limits stay structured', () => fixture({ maxInstructions: 100, executionControl: true }, session => {
	const invalid = session.loadSource('int main() { return Missing; }', 'example.vs');
	assert.equal(invalid.success, false);
	assert.ok(invalid.diagnostics.some(item => item.line === 1 && item.fileLabel.endsWith('example.vs')));
	succeeds(session.loadSource('int main() { while (true) {} return 0; }'));
	assert.equal(session.run().success, false);
	session.configure({ ...options, executionControl: true });
	succeeds(session.loadSource('int main() { return 19; }'));
	assert.equal(succeeds(session.run()).exitCode, 19);
}));

test('a JavaScript host callback can cancel and the session can run again after cleanup', () =>
	fixture({ executionControl: true, timeoutMilliseconds: 1500, hotReload: true }, session => {
		session.registerFunction('cancelFromJavaScript', 'void', [], () => session.requestCancel());
		succeeds(session.loadSource(`
			int Cleaned = 0;
			int readCleaned() { return Cleaned; }
			int main() {
				try {
					cancelFromJavaScript();
					while (true) {}
				} finally {
					Cleaned = 1;
				}
				return 0;
			}
		`));
		const result = session.run();
		assert.equal(result.success, false);
		assert.ok(result.diagnostics.some(item => item.messageId === 'diag.execution_cancelled_by_host'));
		session.configure({ ...options, executionControl: true });
		assert.equal(session.call('readCleaned').value, 1);
	}));

test('explicit external VM and JIT selections use real backends', () => {
	const jitMode = options.backend !== 'vm';
	const vmBackend = process.env.VS_JS_VM || undefined;
	fixture({ vmBackend }, session => {
		if (vmBackend)
		{
			assert.ok(session.vmBackend.libraryPath.endsWith(path.basename(vmBackend)));
		}
		if (jitMode)
		{
			assert.equal(session.jitBackend.nativeCode, true);
		}
		succeeds(session.loadSource('int square(int n) { return n * n; } int main() { return square(9); }'));
		assert.equal(succeeds(session.run()).exitCode, 81);
		for (let index = 0; index < 20; ++index)
		{
			assert.equal(session.call('square', index).value, index * index);
		}
		if (options.backend === 'jit') {
			const stats = session.jitStatistics;
			assert.ok(stats.native_leaf_executions + stats.native_cfg_executions + stats.linear_executions > 0n);
		}
	});
});

test('invalid backend selections report the cause and preserve the active VM', () => fixture({}, session => {
	const missing = path.join(root, 'nonexistent-backend');
	assert.throws(() => session.setJitBackend(missing),
		error => error.status === 1 && error.message !== 'Select JIT backend (Interop status 1)');
	assert.throws(() => session.setVmBackend(missing),
		error => error.status === 1 && error.message !== 'Select VM backend (Interop status 1)');
	assert.throws(() => session.setJitBackend('bad\0backend'), /null character/);
	succeeds(session.loadSource('int main() { return 42; }'));
	assert.equal(succeeds(session.run()).exitCode, 42);
}));

test('file reload and compiled package round trip', () => {
	const workspace = fs.mkdtempSync(path.join(root, '.test-'));
	try {
		const filename = path.join(workspace, '脚本.vs');
		fs.writeFileSync(filename, 'int main() { return 23; }');
		fixture({ hotReload: true }, session => {
			succeeds(session.loadFile(filename));
			assert.equal(succeeds(session.run()).exitCode, 23);
			fs.writeFileSync(filename, 'int main() { return 24; }');
			succeeds(session.reload());
			assert.equal(succeeds(session.run()).exitCode, 24);
			fs.writeFileSync(filename, 'int main() { return Missing; }');
			assert.equal(session.reload().success, false);
			assert.equal(succeeds(session.run()).exitCode, 24);
		});
		fs.writeFileSync(filename, 'int main() { return 25; }');
		const packageBytes = fixture({}, session => {
			const result = succeeds(session.buildPackage(filename, { name: 'javascript-test', version: 1n }));
			assert.ok(Buffer.isBuffer(result.bytes));
			return result.bytes;
		});
		fixture({}, session => {
			succeeds(session.loadPackage(packageBytes, path.join(workspace, '测试.vsapp')));
			assert.equal(succeeds(session.run()).exitCode, 25);
		});
	}
	finally
	{
		fs.rmSync(workspace, { recursive: true });
	}
});

test('isolated Worker loads its own Session and can exit with live values', async () => {
	const code = `
		const { workerData, parentPort } = require('node:worker_threads');
		const { Session } = require(workerData);
		const session = new Session();
		session.registerFunction('Test::Answer', 'int', [], () => 42);
		session.loadSource('int main() { return Test::Answer(); }');
		parentPort.postMessage(session.run().exitCode);
	`;
	await new Promise((resolve, reject) => {
		const worker = new Worker(code, { eval: true, workerData: root });
		let answer;
		worker.on('message', value => { answer = value; });
		worker.on('error', reject);
		worker.on('exit', code => {
			if (code !== 0 || answer !== 42)
			{
				reject(new Error(`Worker exit ${code}, answer ${answer}`));
			}
			else
			{
				resolve();
			}
		});
	});
});

test('VM-worker script tasks reject synchronous JavaScript callbacks without blocking', () => {
	if (!process.env.VS_JS_STDLIB) return;
	fixture({}, session => {
		let calls = 0;
		session.registerFunction('fromJavaScript', 'int', [], () => { ++calls; return 42; });
		succeeds(session.loadSource(`
			import "concurrent.vs";
			int work() { return fromJavaScript(); }
			int main() { task<int> job = std::concurrent::spawn_task<int>(work); return job.await(); }
		`));
		const result = session.run();
		assert.equal(result.success, false);
		assert.match(result.diagnostics.flatMap(item => [item.formattedMessage, ...item.arguments]).join('\n'),
			/require the Session's Node\.js thread/);
		assert.equal(calls, 0);
		assert.equal(session.call('work').value, 42);
	});
});

test('bundled stdlib and locale catalogs can be used without configuration', () => {
	const catalogPath = path.join(root, 'localization');
	if (fs.existsSync(catalogPath)) {
		localization.loadCatalogs();
		assert.ok(localization.availableLanguages().includes('en-US'));
		const language = localization.language;
		try {
			localization.setLanguage('zh-CN');
			assert.equal(localization.language, 'zh-CN');
		}
		finally
		{
			localization.setLanguage(language);
		}
	}
	if (fs.existsSync(path.join(root, 'stdlib'))) {
		const session = new Session();
		try {
			succeeds(session.loadSource('import "concurrent.vs"; int main() { return 29; }'));
			assert.equal(succeeds(session.run()).exitCode, 29);
		}
		finally
		{
			session.close();
		}
	}
});

test('idle cycles through registered callbacks can be collected', async () => {
	function createCycle() {
		const session = new Session();
		session.registerFunction('Cycle', 'void', [], () => session.isLoaded);
		return new WeakRef(session);
	}
	const cycle = createCycle();
	await new Promise(resolve => setImmediate(resolve));
	global.gc();
	await new Promise(resolve => setImmediate(resolve));
	assert.equal(cycle.deref(), undefined);
});
