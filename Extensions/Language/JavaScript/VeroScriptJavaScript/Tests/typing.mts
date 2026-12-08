// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { Session, Value, localization, runtimeInfo, type RunResult, type NativeType, type VeroScriptError } from 'veroscript';
import sdk = require('veroscript');
import { parseSource, generateBindings, type BindingSpec } from 'veroscript/tools';

const session: sdk.Session = new Session({ maxInstructions: 10_000n, backend: 'vm' });
const host = session.registerClass('NamedHost');
const type: NativeType = host.type;
host.registerConstructor(['string'], ([name]) => ({ name: name.value }));
host.registerMember('method', 'identity', type, [type], ([other]) => other);
session.registerFunction('JS::double', 'int', [{ type: 'int', mode: 'ref' }], ([input]) => {
	const value = Number(input.value) * 2;
	input.set(value);
	return value;
});
session.registerFunction('JS::invoke', 'int', [{ kind: 'function' }], ([callable], context) => {
	try {
		const zero: Value = context.call('zero');
		zero.dispose();
		return context.invoke(callable);
	}
	catch (error)
	{
		const exitCode: number | undefined = (error as VeroScriptError).exitCode;
		if (exitCode !== undefined) throw error;
		return 0;
	}
});
const result: RunResult = session.loadSource('int main() { return 0; }');
const source: readonly string[] = result.diagnostics.flatMap(item => item.arguments);
const number: number | bigint | boolean | string | null | undefined = new sdk.Value(42n).value;
const nativeVersion: string = runtimeInfo().version;
const locale: string = localization.language;
const parsed = parseSource('/** @returns {number} */ function answer() { return 42; }');
const bindings: BindingSpec = generateBindings('export class Host {}').spec;
// @ts-expect-error Unknown execution mode.
session.run('async');
// @ts-expect-error A package is a byte vector.
session.loadPackage('example', 'example.vsapp');
// @ts-expect-error Unregistered values must be primitives or Value handles.
new Value({});
session.close();
void [source, number, nativeVersion, locale, parsed, bindings];
