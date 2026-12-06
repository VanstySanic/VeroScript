// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const native = require('./veroscript.node');
const { version } = require('./package.json');
const { isPromise, isUint8Array } = require('node:util').types;
const { existsSync } = require('node:fs');
const { basename, extname, join } = require('node:path');
const { bindPreparedPrototype, preparePrototype, requireSynchronousFunction } = require('./binding-definition.cjs');
const bundledStdlib = join(__dirname, 'stdlib');
const values = new WeakMap();
const valueOwners = new WeakMap();
const hostAnchors = new WeakMap();
const callbacks = new WeakMap();
const hostObjects = new WeakMap();
const hostClasses = new WeakMap();
const internal = Symbol('VeroScript');
const sequenceKinds = new Set(['array', 'queue', 'stack', 'deque', 'priorityQueue']);
const mapKinds = new Set(['map', 'orderedMap', 'multiMap', 'orderedMultiMap']);
const setKinds = new Set(['set', 'multiSet', 'orderedMultiSet']);
const hostAnchorFinalizers = new FinalizationRegistry(releaseHostAnchor);

function unwrap(value) {
	return values.get(value) ?? value;
}

function handle(value) {
	const result = values.get(value);
	if (result === undefined)
	{
		throw new TypeError('Expected a VeroScript Value');
	}
	return result;
}

function wrap(value, owner) {
	const result = new Value(value, internal);
	if (owner !== undefined)
	{
		valueOwners.set(result, new WeakRef(owner));
	}
	return result;
}

function argumentsFor(items) {
	return items.map(unwrap);
}

function collectHostObjects(owner) {
	const store = hostObjects.get(owner);
	if (!store?.items.size) return;
	for (const id of native.sessionRetiredHostObjects(owner))
	{
		store.items.delete(id);
	}
}

function releaseHostAnchor(anchor) {
	if (--anchor.aliases !== 0) return;
	native.valueDispose(anchor.value);
	anchor.value = undefined;
	const owner = anchor.owner.deref();
	if (owner)
	{
		collectHostObjects(owner);
	}
}

function setHostAnchor(value, anchor) {
	const previous = hostAnchors.get(value);
	if (previous === anchor) return;
	if (previous !== undefined) {
		hostAnchorFinalizers.unregister(value);
		hostAnchors.delete(value);
		releaseHostAnchor(previous);
	}
	if (anchor !== undefined) {
		++anchor.aliases;
		hostAnchors.set(value, anchor);
		hostAnchorFinalizers.register(value, anchor, value);
	}
}

function registerCallback(owner, callback, register) {
	requireSynchronousFunction(callback, 'host callback');
	const owned = callbacks.get(owner);
	if (owned === undefined)
	{
		throw new Error('The VeroScript session is closed');
	}
	const adapter = (args, context, receiver) => {
		const call = new CallContext(internal, context, owner, hostObjects.get(owner)?.items.get(receiver));
		try {
			return unwrap(syncResult(callback(args.map(value => wrap(value, owner)), call)));
		}
		finally
		{
			call[internal]();
		}
	};
	owned.push(adapter);
	try {
		register(adapter);
	}
	catch (error)
	{
		const index = owned.indexOf(adapter);
		owned.splice(index, 1);
		throw error;
	}
}

function syncResult(result) {
	if (isPromise(result)) {
		Promise.prototype.then.call(result, undefined, () => {});
		throw new TypeError('Host callbacks must return synchronously');
	}
	return result;
}

function copyBytes(bytes) {
	if (!isUint8Array(bytes))
	{
		throw new TypeError('Expected a Uint8Array');
	}
	return Buffer.from(bytes);
}

class Value {
	constructor(value, kind) {
		values.set(this, kind === internal ? value : native.valueCreate(unwrap(value), kind));
		if (kind !== internal && valueOwners.has(value))
		{
			valueOwners.set(this, valueOwners.get(value));
		}
		if (kind === undefined)
		{
			setHostAnchor(this, hostAnchors.get(value));
		}
	}

	static enumeration(typeName, value) {
		return wrap(native.valueEnum(typeName, value));
	}

	static fromBytes(bytes) {
		return wrap(native.valueFromBytes(copyBytes(bytes)));
	}

	static sequence(kind, elementType, items = []) {
		if (!sequenceKinds.has(kind))
		{
			throw new TypeError('Expected a sequence kind');
		}
		return wrap(native.valueContainer(kind, elementType, argumentsFor(items), undefined));
	}

	static set(kind, elementType, items = []) {
		if (!setKinds.has(kind))
		{
			throw new TypeError('Expected a set kind');
		}
		return wrap(native.valueContainer(kind, elementType, argumentsFor(items), undefined));
	}

	static map(kind, keyType, valueType, entries = []) {
		if (!mapKinds.has(kind))
		{
			throw new TypeError('Expected a map kind');
		}
		const keys = [];
		const items = [];
		for (const [key, value] of entries) {
			keys.push(unwrap(key));
			items.push(unwrap(value));
		}
		return wrap(native.valueContainer(kind, keyType, keys, valueType, items));
	}

	get kind() { return this.inspect().kind; }
	get typeName() { return this.inspect().typeName; }
	get isNull() { return this.inspect().isNull; }
	get value() { return native.valueRead(handle(this)); }
	set value(value) { this.set(value); }
	get bytes() { return native.valueBytes(handle(this)); }

	get size() {
		const kind = this.kind;
		const category = mapKinds.has(kind) ? 'map' : setKinds.has(kind) ? 'set' : 'sequence';
		return native.valueCount(handle(this), category);
	}

	inspect() { return native.valueInspect(handle(this)); }
	set(value, kind) {
		native.valueWrite(handle(this), unwrap(value), kind);
		setHostAnchor(this, kind === undefined ? hostAnchors.get(value) : undefined);
	}
	dispose() {
		native.valueDispose(handle(this));
		setHostAnchor(this, undefined);
		const owner = valueOwners.get(this)?.deref();
		if (owner)
		{
			collectHostObjects(owner);
		}
	}
	clone() { return new Value(this); }

	at(index) { return wrap(native.valueAt(handle(this), index), valueOwners.get(this)?.deref()); }

	lookup(key) {
		const value = native.valueLookup(handle(this), unwrap(key), false);
		return value === undefined ? undefined : wrap(value, valueOwners.get(this)?.deref());
	}

	has(key) {
		if (setKinds.has(this.kind)) return native.valueLookup(handle(this), unwrap(key), true);
		const item = this.lookup(key);
		if (item === undefined) return false;
		item.dispose();
		return true;
	}

	unpackVariant() {
		const item = native.valueUnpackVariant(handle(this));
		return item === undefined ? undefined : { typeName: item.typeName, value: wrap(item.value, valueOwners.get(this)?.deref()) };
	}
}

class CallContext {
	#handle;
	#owner;
	#receiver;

	constructor(key, token, owner, receiver) {
		if (key !== internal)
		{
			throw new TypeError('CallContext is provided by VeroScript');
		}
		this.#handle = token;
		this.#owner = new WeakRef(owner);
		this.#receiver = receiver;
	}

	get receiver() { return this.#receiver; }
	getHostObject(value) {
		const owner = this.#owner?.deref();
		if (!owner)
		{
			throw new Error('The VeroScript callback has returned');
		}
		const key = native.sessionReadHostObject(owner, handle(value));
		return hostObjects.get(owner)?.items.get(key);
	}

	[internal]() {
		this.#owner = undefined;
		this.#receiver = undefined;
	}

	call(name, ...args) {
		return wrap(native.contextCall(this.#handle, name, argumentsFor(args)), this.#owner?.deref());
	}

	invoke(callable, ...args) {
		return wrap(native.contextInvoke(this.#handle, handle(callable), argumentsFor(args)), this.#owner?.deref());
	}
}

class Callable {
	#handle;
	#owner;

	constructor(key, token, owner) {
		if (key !== internal)
		{
			throw new TypeError('Use Session.retainCallable()');
		}
		this.#handle = token;
		this.#owner = owner;
	}

	get isValid() { return native.callableValid(this.#handle); }
	dispose() { native.callableDispose(this.#handle); }

	invoke(...args) {
		try {
			return wrap(native.callableInvoke(this.#handle, this.#owner, argumentsFor(args)), this.#owner);
		}
		finally
		{
			collectHostObjects(this.#owner);
		}
	}
}

class HostClass {
	#owner;
	#id;
	#name;
	#instances = new WeakMap();
	#hostConstructor;

	constructor(key, owner, id, name) {
		if (key !== internal)
		{
			throw new TypeError('Use Session.registerClass()');
		}
		this.#owner = owner;
		this.#id = id;
		this.#name = name;
	}

	get name() { return this.#name; }
	get type() { return { kind: 'hostObject', name: this.#name }; }

	create(object) {
		if (object === null || (typeof object !== 'object' && typeof object !== 'function')) {
			throw new TypeError('Expected a JavaScript host object');
		}
		if (this.#hostConstructor && !Object.prototype.isPrototypeOf.call(this.#hostConstructor.prototype, object)) {
			throw new TypeError('Expected an instance of ' + this.#name);
		}
		if (!callbacks.has(this.#owner))
		{
			throw new Error('The VeroScript session is closed');
		}
		collectHostObjects(this.#owner);
		let store = hostObjects.get(this.#owner);
		if (store === undefined) {
			store = { next: 1n, items: new Map() };
			hostObjects.set(this.#owner, store);
		}
		const existing = this.#instances.get(object)?.deref();
		if (existing?.value !== undefined) return this.#copyInstance(existing);
		const id = store.next++;
		store.items.set(id, object);
		try {
			const anchor = { value: native.sessionCreateHostObject(this.#owner, this.#id, this.#name, id),
				aliases: 0, owner: new WeakRef(this.#owner) };
			this.#instances.set(object, new WeakRef(anchor));
			return this.#copyInstance(anchor);
		}
		catch (error)
		{
			store.items.delete(id);
			throw error;
		}
	}

	#copyInstance(anchor) {
		const result = wrap(native.valueCreate(anchor.value), this.#owner);
		setHostAnchor(result, anchor);
		return result;
	}

	bind(instance) { return this.create(instance); }

	bindPrototype(constructor, definition = {}) {
		return this[bindPreparedPrototype](preparePrototype(constructor, definition));
	}

	[bindPreparedPrototype]({ constructor, constructors, members }) {
		if (this.#hostConstructor)
		{
			throw new Error('A JavaScript class is already bound to ' + this.#name);
		}
		this.#hostConstructor = constructor;
		for (const signature of constructors) {
			this.registerConstructor(signature.parameters ?? [], (args, context) =>
				Reflect.construct(constructor, marshalArguments(args, signature.parameters ?? [], context)), signature);
		}
		for (const member of members) {
			const { kind, name, type, source, method, parameters = [] } = member;
			if (kind === 'field') {
				this.registerMember('getter', name, type, [], (_, context) =>
					marshalReturn(this.#owner, type, context.receiver[source]), { ...member, const: true });
				if (!member.readOnly)
				{
					this.registerMember('setter', name, 'void', [type], (args, context) => {
						if (!Reflect.set(context.receiver, source, marshalArguments(args, [type], context)[0]))
						{
							throw new TypeError('JavaScript field ' + source + ' is not writable');
						}
					}, member);
				}
				continue;
			}
			this.registerMember(kind, name, type, parameters, (args, context) => marshalReturn(this.#owner, type,
				Reflect.apply(method, kind === 'staticMethod' ? constructor : context.receiver,
					marshalArguments(args, parameters, context))), member);
		}
		return this;
	}

	registerConstructor(parameters, construct, options = {}) {
		requireSynchronousFunction(construct, 'constructor callback');
		this.registerMember('constructor', '', this.type, parameters,
			(args, context) => this.create(syncResult(construct(args, context))), options);
	}

	registerMember(kind, name, returnType, parameters, callback, options = {}) {
		registerCallback(this.#owner, callback, adapter =>
			native.sessionRegisterMember(this.#owner, this.#id, kind, name, returnType, parameters, adapter, options));
	}
}

function parameterType(parameter) { return parameter?.type ?? parameter; }

const scalarValueKind = new Map([
	['bool', 'boolean'], ['int', 'int32'], ['uint', 'uint32'], ['double', 'double'],
	['float', 'float'], ['int8', 'int8'], ['uint8', 'uint8'], ['int16', 'int16'],
	['uint16', 'uint16'], ['int64', 'int64'], ['uint64', 'uint64'], ['string', 'string'],
]);

function nativeKind(type) { return typeof type === 'string' ? type : type?.kind; }

function arrayElement(type) {
	if (type.typeArguments?.length !== 1)
	{
		throw new TypeError('Expected one typed array element');
	}
	return type.typeArguments[0];
}

function valueTypeName(type) {
	const kind = nativeKind(type);
	if (scalarValueKind.has(kind)) return kind === 'uint' ? 'unsigned int' : kind;
	if (type?.kind === 'hostObject') return type.name;
	if (type?.kind === 'array') return 'array<' + valueTypeName(arrayElement(type)) + '>';
	throw new TypeError('Unsupported JavaScript array element type');
}

function marshalInput(value, type, context) {
	if (type?.kind === 'hostObject') return value.isNull ? null : context.getHostObject(value);
	if (type?.kind === 'array' && type.typeArguments?.length === 1) {
		const element = arrayElement(type);
		valueTypeName(element);
		const size = value.size;
		if (size > 0xffffffffn)
		{
			throw new RangeError('Array exceeds the JavaScript length limit');
		}
		const result = new Array(Number(size));
		for (let index = 0; index < result.length; ++index) {
			const item = value.at(index);
			try { result[index] = marshalInput(item, element, context); }
			finally
			{
				item.dispose();
			}
		}
		return result;
	}
	return scalarValueKind.has(nativeKind(type)) ? value.value : value;
}

function marshalArguments(args, parameters, context) {
	return args.map((argument, index) => {
		const parameter = parameters[index];
		if (parameter?.mode === 'ref' || parameter?.mode === 'constRef') return argument;
		return marshalInput(argument, parameterType(parameter), context);
	});
}

function marshalReturn(owner, type, result) {
	result = syncResult(result);
	if (type?.kind === 'array' && Array.isArray(result)) {
		const element = arrayElement(type);
		const elementName = valueTypeName(element);
		const scalar = scalarValueKind.get(nativeKind(element));
		const items = result.map(item => {
			if (scalar && !values.has(item)) return new Value(item, scalar);
			return marshalReturn(owner, element, item);
		});
		return Value.sequence('array', elementName, items);
	}
	if (type?.kind !== 'hostObject' || result === null || values.has(result)) return result;
	const target = hostClasses.get(owner)?.get(type.name);
	if (target === undefined)
	{
		throw new TypeError('Unknown JavaScript host class ' + type.name);
	}
	return target.create(result);
}

class Session {
	#handle;

	constructor(options = {}) {
		this.#handle = native.sessionCreate();
		callbacks.set(this.#handle, []);
		hostClasses.set(this.#handle, new Map());
		try {
			this.configure(options);
			const { vmBackend, jitBackend, hotReload } = options;
			if (vmBackend !== undefined)
			{
				this.setVmBackend(vmBackend);
			}
			if (jitBackend !== undefined)
			{
				this.setJitBackend(jitBackend);
			}
			if (hotReload !== undefined)
			{
				this.setHotReload(hotReload);
			}
		}
		catch (error)
		{
			this.close();
			throw error;
		}
	}

	close() {
		native.sessionClose(this.#handle);
		callbacks.delete(this.#handle);
		hostObjects.delete(this.#handle);
		hostClasses.delete(this.#handle);
	}

	#perform(operation, ...args) {
		try {
			return operation(this.#handle, ...args);
		}
		finally
		{
			collectHostObjects(this.#handle);
		}
	}

	configure(options = {}) {
		if (options === null || typeof options !== 'object')
		{
			throw new TypeError('Expected session options');
		}
		const config = { ...options };
		if (config.stdlibPaths === undefined && existsSync(bundledStdlib))
		{
			config.stdlibPaths = [bundledStdlib];
		}
		native.sessionConfigure(this.#handle, config);
	}
	clear() { this.#perform(native.sessionClear); }
	loadSource(source, fileLabel = '<javascript>') { return this.#perform(native.sessionLoadSource, source, fileLabel); }
	loadFile(path) { return this.#perform(native.sessionLoadFile, path); }
	run(mode = 'script') { return this.#perform(native.sessionRun, mode); }
	reload() { return this.#perform(native.sessionReload); }
	get reloadStatus() { return native.sessionReloadStatus(this.#handle); }
	get isLoaded() { return native.sessionIsLoaded(this.#handle); }
	get diagnostics() { return native.sessionDiagnostics(this.#handle); }
	setHotReload(enabled) { native.sessionSetHotReload(this.#handle, enabled); }
	setInput(input) { native.sessionSetInput(this.#handle, input); }
	drainOutput() { return native.sessionDrainOutput(this.#handle); }
	requestCancel() { native.sessionCancel(this.#handle); }
	setVmBackend(selection) { native.sessionSetVm(this.#handle, selection); }
	setJitBackend(selection) { native.sessionSetJit(this.#handle, selection); }
	get vmBackend() { return native.sessionVmInfo(this.#handle); }
	get jitBackend() { return native.sessionJitInfo(this.#handle); }
	get jitStatistics() { return native.sessionJitStats(this.#handle); }

	loadPackage(bytes, logicalPath) { return this.#perform(native.sessionLoadPackage, copyBytes(bytes), logicalPath); }
	reloadPackage(bytes, logicalPath) { return this.#perform(native.sessionReloadPackage, copyBytes(bytes), logicalPath); }
	buildPackage(path, { kind = 'application', name = basename(path, extname(path)), version = 0n, stripDebugInfo = false } = {}) {
		return this.#perform(native.sessionBuildPackage, path, kind, name, version, stripDebugInfo);
	}

	call(name, ...args) { return wrap(this.#perform(native.sessionCall, name, argumentsFor(args)), this.#handle); }
	construct(typeName, ...args) { return wrap(this.#perform(native.sessionConstruct, typeName, argumentsFor(args)), this.#handle); }
	callMethod(object, method, ...args) {
		return wrap(this.#perform(native.sessionCallMethod, handle(object), method, argumentsFor(args)), this.#handle);
	}
	getField(object, name) { return wrap(this.#perform(native.sessionGetField, handle(object), name), this.#handle); }
	setField(object, name, value) { this.#perform(native.sessionSetField, handle(object), name, unwrap(value)); }
	getGlobal(name) { return wrap(this.#perform(native.sessionGetGlobal, name), this.#handle); }
	setGlobal(name, value) { this.#perform(native.sessionSetGlobal, name, unwrap(value)); }
	variant(typeName, payload) { return wrap(this.#perform(native.sessionVariant, typeName, unwrap(payload)), this.#handle); }
	exportReflection() { return JSON.parse(native.sessionReflection(this.#handle)); }
	exportBindings() { return JSON.parse(native.sessionBindings(this.#handle)); }

	registerFunction(name, returnType, parameters, callback, options = {}) {
		if (typeof name !== 'string')
		{
			throw new TypeError('Expected a function name');
		}
		registerCallback(this.#handle, callback, adapter =>
			native.sessionRegisterFunction(this.#handle, name.replaceAll('::', '.'), returnType, parameters, adapter, options));
	}

	bindFunction(name, returnType, parameters, callback, options = {}) {
		requireSynchronousFunction(callback, 'function');
		const signature = structuredClone({ returnType, parameters });
		this.registerFunction(name, signature.returnType, signature.parameters, (args, context) =>
			marshalReturn(this.#handle, signature.returnType, Reflect.apply(callback, undefined,
				marshalArguments(args, signature.parameters, context))), options);
	}

	registerClass(name, { documentation = '' } = {}) {
		const id = native.sessionRegisterClass(this.#handle, name, documentation);
		const hostClass = new HostClass(internal, this.#handle, id, name);
		hostClasses.get(this.#handle).set(name, hostClass);
		return hostClass;
	}

	bindClass(name, constructor, definition = {}) {
		const prepared = preparePrototype(constructor, definition);
		return this.registerClass(name, definition)[bindPreparedPrototype](prepared);
	}

	registeredClass(name) { return hostClasses.get(this.#handle)?.get(name); }

	getHostObject(value) {
		const key = native.sessionReadHostObject(this.#handle, handle(value));
		return hostObjects.get(this.#handle)?.items.get(key);
	}

	retainCallable(value, { weakThis = false } = {}) {
		const token = native.sessionRetainCallable(this.#handle, handle(value), weakThis);
		return new Callable(internal, token, this.#handle);
	}
}

const localization = Object.freeze({
	get language() { return native.getLanguage(); },
	setLanguage: native.setLanguage,
	availableLanguages() { return JSON.parse(native.availableLanguages()); },
	loadCatalogs(directory = join(__dirname, 'localization')) { native.loadCatalogs(directory); },
});

module.exports = { Session, Value, Callable, CallContext, HostClass, localization, runtimeInfo: native.runtimeInfo, version };
