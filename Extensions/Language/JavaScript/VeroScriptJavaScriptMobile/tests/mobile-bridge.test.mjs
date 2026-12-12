// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import test from 'node:test';
import assert from 'node:assert/strict';
import {
	INT64_MAX,
	INT64_MIN,
	MobileSession,
	MobileValue,
	UINT64_MAX,
	VeroScriptMobileError,
	decodeBytesBase64,
	destroyAllSessions,
	encodeBytesBase64,
	formatInt64,
	formatUint64,
	runtimeInfo,
	setNativeBridgeForTesting,
} from '../src/index.ts';

function createMockBridge() {
	let nextId = 1;
	const sessions = new Map();
	return {
		sessions,
		runtimeInfo() {
			return {
				version: '0.5.1',
				platform: 'android-arm64-v8a',
				abiVersion: 0x00010002,
				capabilities: '1',
				executionBackend: 'vm',
			};
		},
		getLanguage() { return 'en-US'; },
		setLanguage() {},
		loadCatalogs() {},
		createSession(config) {
			const id = nextId++;
			sessions.set(id, { config, callbacks: new Map(), events: [], output: [], closed: false });
			return id;
		},
		destroySession(id) {
			const s = sessions.get(id);
			if (s) s.closed = true;
			sessions.delete(id);
		},
		destroyAllSessions() {
			sessions.clear();
		},
		loadSource(id, source) {
			assert.ok(sessions.has(id));
			return { success: true, exitRequested: false, exitCode: 0, diagnostics: [], source };
		},
		run(id) {
			assert.ok(sessions.has(id));
			return { success: true, exitRequested: false, exitCode: 0, diagnostics: [] };
		},
		registerSyncCallback(id, spec, handler) {
			sessions.get(id).callbacks.set(spec.name, { spec, handler });
		},
		callFunction(id, name, args) {
			const s = sessions.get(id);
			if (name === 'echo64') return args[0];
			if (name === 'trigger_callback') {
				const entry = s.callbacks.get('host_step');
				let refValue = args[0];
				return entry.handler({
					callbackId: 1,
					arguments: args,
					setRefArgument(_idx, val) { refValue = val; },
					callNested(_nestedName, nestedArgs) {
						return { kind: 'int64', int64Value: (BigInt(nestedArgs[0].int64Value) * 2n).toString(10) };
					},
				});
			}
			return { kind: 'undefined' };
		},
		drainOutput(id) { return sessions.get(id).output.splice(0); },
		drainAsyncEvents(id) { return sessions.get(id).events.splice(0); },
	};
}

test('64-bit signed/unsigned integers round-trip losslessly beyond IEEE-754 safe range', () => {
	assert.equal(formatInt64(INT64_MIN), '-9223372036854775808');
	assert.equal(formatInt64(INT64_MAX), '9223372036854775807');
	assert.equal(formatUint64(UINT64_MAX), '18446744073709551615');
	assert.throws(() => formatInt64(INT64_MAX + 1n), RangeError);
	assert.throws(() => formatUint64(-1n), RangeError);

	const minVal = MobileValue.int64(INT64_MIN);
	const maxVal = MobileValue.uint64(UINT64_MAX);
	assert.equal(minVal.value, INT64_MIN);
	assert.equal(maxVal.value, UINT64_MAX);
});

test('Base64 byte payload round-trips arbitrary binary data and distinguishes strings', () => {
	const empty = new Uint8Array(0);
	const mvEmpty = MobileValue.fromBytes(empty);
	assert.equal(mvEmpty.kind, 'bytes');
	assert.deepEqual(mvEmpty.bytes, empty);

	const payload = new Uint8Array([0x00, 0x01, 0x7f, 0x80, 0xfe, 0xff, 0x42]);
	const encoded = encodeBytesBase64(payload);
	const decoded = decodeBytesBase64(encoded);
	assert.deepEqual(decoded, payload);

	const mv = MobileValue.fromBytes(payload);
	assert.equal(mv.kind, 'bytes');
	assert.deepEqual(mv.bytes, payload);

	const textLookingLikeBase64 = MobileValue.from(encoded);
	assert.equal(textLookingLikeBase64.kind, 'string');
	assert.equal(textLookingLikeBase64.value, encoded);
	assert.throws(() => textLookingLikeBase64.bytes, TypeError);
});

test('Session enforces synchronous callback reentrancy guard and clean teardown', () => {
	const mock = createMockBridge();
	setNativeBridgeForTesting(mock);
	try {
		assert.equal(runtimeInfo().executionBackend, 'vm');
		const session = new MobileSession({ stdlibPaths: ['/assets/stdlib'] });
		assert.equal(mock.sessions.size, 1);

		let directReentryBlocked = false;
		session.registerFunction('host_step', 'int64', ['int64', 'int64'], (args, ctx) => {
			assert.throws(() => session.call('echo64', args[0]), VeroScriptMobileError);
			directReentryBlocked = true;
			const updated = args[0].value + args[1].value;
			ctx.setRefArgument(0, MobileValue.int64(updated));
			return ctx.call('script_double', MobileValue.int64(updated));
		}, [0]);

		const res = session.call('trigger_callback', MobileValue.int64(9007199254740993n), MobileValue.int64(5n));
		assert.equal(directReentryBlocked, true);
		assert.equal(res.value, 18014398509481996n);

		session.close();
		assert.equal(mock.sessions.size, 0);
		assert.throws(() => session.run(), VeroScriptMobileError);

		const s2 = new MobileSession();
		assert.equal(mock.sessions.size, 1);
		destroyAllSessions();
		assert.equal(mock.sessions.size, 0);
		assert.ok(s2);
	}
	finally
	{
		setNativeBridgeForTesting(null);
	}
});
