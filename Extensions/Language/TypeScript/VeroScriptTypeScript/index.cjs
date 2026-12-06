// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const { isAsyncFunction, isPromise } = require('node:util').types;
const version = require('../package.json').version;
const runtimeRequirement = 'VeroScript TypeScript host bindings need the matching veroscript JavaScript SDK ' + version +
	' for this platform. Install it alongside veroscript-typescript.';
let runtimePath;
try {
	runtimePath = require.resolve('veroscript');
}
catch (error)
{
	if (error.code !== 'MODULE_NOT_FOUND')
	{
		throw error;
	}
	throw new Error(runtimeRequirement, { cause: error });
}
const sdk = require(runtimePath);
if (sdk.version !== version || typeof sdk.Session?.prototype?.bindClass !== 'function' ||
	typeof sdk.Session?.prototype?.bindFunction !== 'function')
{
	throw new Error(runtimeRequirement);
}
const valueKinds = new Map([
	['bool', ['boolean', 'boolean']], ['string', ['string', 'string']],
	['int', ['int32', 'number']], ['uint', ['uint32', 'number']],
	['int8', ['int8', 'number']], ['uint8', ['uint8', 'number']],
	['int16', ['int16', 'number']], ['uint16', ['uint16', 'number']],
	['int64', ['int64', 'bigint']], ['uint64', ['uint64', 'bigint']],
	['float', ['float', 'number']], ['double', ['double', 'number']]
]);

const qualifiedName = name => name.replaceAll('::', '.');

function descriptor(type) {
	if (type && typeof type === 'object' && typeof type.className === 'string' && type.className) {
		return ['object', qualifiedName(type.className)];
	}
	const kind = valueKinds.get(type);
	if (!kind)
	{
		throw new TypeError('Unsupported VeroScript binding type: ' + type);
	}
	return kind;
}

function scriptObject(value, name) {
	if (!(value instanceof sdk.Value) || value.kind !== 'object' || value.isNull || value.typeName !== name) {
		throw new TypeError('Expected a live VeroScript instance of ' + name);
	}
	return value;
}

function read(value, [kind, type]) {
	if (kind === 'object') return scriptObject(value, type);
	if (value.kind !== kind)
	{
		throw new TypeError('Expected VeroScript ' + kind + ', got ' + value.kind);
	}
	const scalar = value.value;
	// The native binding can expose exactly representable 64-bit integers as number.
	return type === 'bigint' ? BigInt(scalar) : scalar;
}

function box(value, [kind, type], owned) {
	if (kind === 'object') return scriptObject(value, type);
	if (typeof value !== type)
	{
		throw new TypeError('Expected ' + type + ' for VeroScript ' + kind);
	}
	// Native Value applies the signedness, bit width and integer range.
	const boxed = new sdk.Value(value, kind);
	owned.push(boxed);
	return boxed;
}

function makeScriptCall(invoke, name, returnType, parameterTypes) {
	const parameters = parameterTypes.map(descriptor);
	const resultType = returnType === 'void' ? undefined : descriptor(returnType);
	return (...values) => {
		if (values.length !== parameters.length)
		{
			throw new TypeError('Wrong number of arguments for ' + name);
		}
		const owned = [];
		try {
			const args = parameters.map((parameter, i) => box(values[i], parameter, owned));
			return readResult(invoke(args), resultType);
		}
		finally
		{
			for (const arg of owned)
			{
				arg.dispose();
			}
		}
	};
}

function readResult(result, resultType) {
	let transfer = false;
	try {
		const value = resultType && read(result, resultType);
		transfer = value === result;
		return value;
	}
	finally
	{
		if (!transfer)
		{
			result.dispose();
		}
	}
}

function bindScriptFunction(session, name, returnType, parameterTypes) {
	// Reflected linkage names encode the static-member separator and signature.
	const target = name.includes('#') ? name : qualifiedName(name);
	return makeScriptCall(args => session.call(target, ...args), name, returnType, parameterTypes);
}

function bindScriptConstructor(session, className, parameterTypes) {
	const target = qualifiedName(className);
	return makeScriptCall(args => session.construct(target, ...args), className, { className }, parameterTypes);
}

function bindScriptMethod(session, className, name, returnType, parameterTypes) {
	const parameters = [{ className }, ...parameterTypes];
	return makeScriptCall(([instance, ...args]) => session.callMethod(instance, name, ...args), name, returnType, parameters);
}

function bindScriptField(session, className, name, type, options = {}) {
	const target = qualifiedName(className);
	const fieldType = descriptor(type);
	const get = instance => readResult(session.getField(scriptObject(instance, target), name), fieldType);
	if (!options.writable) return Object.freeze({ get });
	const set = (instance, value) => {
		const owned = [];
		try {
			session.setField(scriptObject(instance, target), name, box(value, fieldType, owned));
		}
		finally
		{
			for (const item of owned)
			{
				item.dispose();
			}
		}
	};
	return Object.freeze({ get, set });
}

function bindHostClass(session, name, constructor, definition = {}) {
	if (typeof name !== 'string' && session.registeredClass(name.name) !== name) {
		throw new TypeError('The host class belongs to a different session');
	}
	const binding = typeof name === 'string' ? session.bindClass(qualifiedName(name), constructor, definition) :
		name.bindPrototype(constructor, definition);
	return Object.freeze({
		name: binding.name,
		type: binding.type,
		bind(instance) { return binding.bind(instance); },
		get(value) {
			if (!(value instanceof sdk.Value) || value.kind !== 'hostObject' || value.isNull ||
				value.typeName !== binding.name)
			{
				throw new TypeError('Expected a live host instance of ' + binding.name);
			}
			const instance = session.getHostObject(value);
			if (!(instance instanceof constructor))
			{
				throw new TypeError('Invalid host instance of ' + binding.name);
			}
			return instance;
		}
	});
}

function registerHostFunction(session, name, returnType, parameterTypes, callback) {
	if (typeof callback !== 'function' || isAsyncFunction(callback)) {
		throw new TypeError('A synchronous host callback is required');
	}
	const types = [...parameterTypes];
	const parameters = types.map(descriptor);
	const resultType = returnType === 'void' ? undefined : descriptor(returnType);
	session.registerFunction(name, returnType, types, values => {
		const result = callback(...parameters.map((type, i) => read(values[i], type)));
		if (isPromise(result)) {
			// Observe a later rejection before reporting the synchronous call error.
			// Otherwise it can become an unhandled rejection in the host process.
			Promise.prototype.then.call(result, undefined, () => {});
			throw new TypeError('A host callback cannot return a promise');
		}
		if (result != null && (typeof result === 'object' || typeof result === 'function') && typeof result.then === 'function') {
			throw new TypeError('A host callback cannot return a thenable');
		}
		if (!resultType) return;
		if (typeof result !== resultType[1])
		{
			throw new TypeError('Unexpected host result for ' + returnType);
		}
		return result;
	});
}

module.exports = {
	...sdk, bindScriptFunction, bindScriptConstructor, bindScriptMethod, bindScriptField,
	bindHostClass, registerHostFunction
};
