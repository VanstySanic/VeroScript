// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const { isAsyncFunction, isGeneratorFunction } = require('node:util').types;
const bindPreparedPrototype = Symbol('bindPreparedPrototype');

function requireSynchronousFunction(callback, description) {
	if (typeof callback !== 'function' || isAsyncFunction(callback) || isGeneratorFunction(callback))
	{
		throw new TypeError('Expected a synchronous JavaScript ' + description);
	}
}

function preparePrototype(constructor, definition) {
	if (typeof constructor !== 'function' || !constructor.prototype || typeof constructor.prototype !== 'object')
	{
		throw new TypeError('Expected a JavaScript class');
	}
	const constructors = structuredClone(definition.constructors ?? []);
	const members = structuredClone(definition.members ?? []).map(member => {
		const { kind, name, source = name } = member;
		if (kind === 'field') return { ...member, source };
		if (!['method', 'staticMethod', 'getter', 'setter'].includes(kind))
		{
			throw new TypeError('Invalid JavaScript member kind ' + kind);
		}
		const target = kind === 'staticMethod' ? constructor : constructor.prototype;
		let descriptor;
		for (let current = target; current && !descriptor && current !== Object.prototype && current !== Function.prototype;
			current = Object.getPrototypeOf(current)) {
			descriptor = Object.getOwnPropertyDescriptor(current, source);
		}
		const method = descriptor?.[kind === 'getter' ? 'get' : kind === 'setter' ? 'set' : 'value'];
		requireSynchronousFunction(method, 'member ' + source);
		return { ...member, method };
	});
	return { constructor, constructors, members };
}

module.exports = { bindPreparedPrototype, preparePrototype, requireSynchronousFunction };
