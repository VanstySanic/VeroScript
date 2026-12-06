// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const { version } = require('../package.json');
const { bindPreparedPrototype, preparePrototype, requireSynchronousFunction } = require('../binding-definition.cjs');
const { parseSource, SourceError, identifier } = require('./frontend.cjs');

const primitive = new Map([
	['number', 'double'], ['boolean', 'bool'], ['string', 'string'], ['void', 'void'], ['bigint', 'int64'],
	['int8', 'int8'], ['uint8', 'uint8'], ['int16', 'int16'], ['uint16', 'uint16'], ['int', 'int'],
	['int32', 'int'], ['uint32', 'uint'], ['int64', 'int64'], ['uint64', 'uint64'],
	['float', 'float'], ['double', 'double'],
]);

function bindingSpec(source, options = {}) {
	const ast = parseSource(source, options);
	const namespace = options.namespace ?? '';
	if (typeof namespace !== 'string' || namespace.split('::').some(part => !identifier.test(part)) && namespace)
	{
		throw new TypeError('Invalid VeroScript binding namespace');
	}
	const exported = ast.declarations.filter(item => item.exported);
	const qualified = name => namespace ? namespace + '::' + name : name;
	const classes = new Set(exported.filter(item => item.kind === 'class').map(item => item.name));

	function nativeType(type, location) {
		if (type.name === 'Array' && type.arguments?.length === 1)
		{
			return { kind: 'array', typeArguments: [nativeType(type.arguments[0], location)] };
		}
		if (!type.arguments?.length) {
			if (primitive.has(type.name)) return primitive.get(type.name);
			if (classes.has(type.name)) return { kind: 'hostObject', name: qualified(type.name) };
		}
		throw new SourceError('VJS3001', 'Unsupported host binding type ' + type.name, location);
	}
	function parameters(entry) {
		return entry.parameters.map(parameter => ({
			name: parameter.name, type: nativeType(parameter.type, parameter.location),
		}));
	}

	const functions = [];
	const types = [];
	const names = new Set();
	for (const entry of exported) {
		if (names.has(entry.name))
		{
			throw new SourceError('VJS3002', 'Duplicate host export ' + entry.name, entry.location);
		}
		names.add(entry.name);
		const common = { name: qualified(entry.name), source: entry.name, documentation: entry.documentation };
		if (entry.kind === 'function') {
			functions.push({ ...common, type: nativeType(entry.returns, entry.location), parameters: parameters(entry) });
			continue;
		}
		const constructors = [];
		const members = [];
		for (const member of entry.members) {
			if (member.kind === 'private')
			{
				continue;
			}
			if (member.static && member.kind !== 'staticMethod')
			{
				throw new SourceError('VJS3003', 'Static fields and accessors are outside the host generator subset', member.location);
			}
			if (member.kind === 'constructor') {
				constructors.push({ parameters: parameters(member), documentation: member.documentation });
			}
			else if (member.kind === 'field')
			{
				members.push({ kind: member.kind, name: member.name, type: nativeType(member.type, member.location),
					readOnly: member.readOnly, documentation: member.documentation });
			}
			else
			{
				const params = parameters(member);
				if (member.kind === 'getter' && params.length !== 0 || member.kind === 'setter' && params.length !== 1)
				{
					throw new SourceError('VJS3003', 'Invalid accessor signature', member.location);
				}
				members.push({ kind: member.kind, name: member.name, type: nativeType(member.returns, member.location),
					parameters: params, const: member.kind === 'getter', documentation: member.documentation });
			}
		}
		if (constructors.length === 0 && !entry.extends)
		{
			constructors.push({ parameters: [] });
		}
		types.push({ ...common, constructors, members });
	}
	return { kind: 'veroscript.javascript-host-bindings', version, functions, types };
}

function applyBindings(session, spec, hostModule) {
	if (spec?.kind !== 'veroscript.javascript-host-bindings' || spec.version !== version)
	{
		throw new TypeError('Unsupported JavaScript binding specification');
	}
	if (!hostModule || typeof hostModule !== 'object')
	{
		throw new TypeError('Expected the host module exports');
	}
	const callback = source => {
		const descriptor = Object.getOwnPropertyDescriptor(hostModule, source);
		if (typeof descriptor?.value !== 'function')
		{
			throw new TypeError('Missing JavaScript export ' + source);
		}
		return descriptor.value;
	};
	const classNames = new Set();
	const declarations = spec.types.map(entry => {
		if (classNames.has(entry.name) || session.registeredClass(entry.name))
		{
			throw new TypeError('A host class is already registered as ' + entry.name);
		}
		classNames.add(entry.name);
		return [entry, preparePrototype(callback(entry.source), entry)];
	});
	const functions = spec.functions.map(entry => {
		const fn = callback(entry.source);
		requireSynchronousFunction(fn, 'export ' + entry.source);
		return [entry, fn];
	});
	const classes = new Map();
	for (const [entry] of declarations)
	{
		classes.set(entry.name, session.registerClass(entry.name, entry));
	}
	for (const [entry, prepared] of declarations)
	{
		classes.get(entry.name)[bindPreparedPrototype](prepared);
	}
	for (const [entry, fn] of functions)
	{
		session.bindFunction(entry.name, entry.type, entry.parameters, fn, entry);
	}
	return classes;
}

function bindingCatalog(session, spec) {
	const unused = () => { throw new Error('Binding catalog declarations cannot be executed'); };
	for (const entry of spec.types)
	{
		session.registerClass(entry.name, entry);
	}
	for (const entry of spec.types) {
		const type = session.registeredClass(entry.name);
		for (const constructor of entry.constructors)
		{
			type.registerConstructor(constructor.parameters, unused, constructor);
		}
		for (const member of entry.members) {
			if (member.kind === 'field') {
				type.registerMember('getter', member.name, member.type, [], unused, { ...member, const: true });
				if (!member.readOnly)
				{
					type.registerMember('setter', member.name, 'void', [member.type], unused, member);
				}
			}
			else
			{
				type.registerMember(member.kind, member.name, member.type, member.parameters, unused, member);
			}
		}
	}
	for (const entry of spec.functions)
	{
		session.registerFunction(entry.name, entry.type, entry.parameters, unused, entry);
	}
	return session.exportBindings();
}

function generateBindings(source, options = {}) {
	const spec = bindingSpec(source, options);
	const toolsModule = options.toolsModule ?? 'veroscript/tools';
	if (typeof toolsModule !== 'string' || !toolsModule)
	{
		throw new TypeError('Invalid tools module specifier');
	}
	const generated = "'use strict';\n\nconst { applyBindings } = require(" + JSON.stringify(toolsModule) + ");\n" +
		'const spec = ' + JSON.stringify(spec, null, '\t') + ';\n\n' +
		'module.exports = { register: (session, hostModule) => applyBindings(session, spec, hostModule) };\n';
	return { spec, source: generated };
}

module.exports = { bindingSpec, applyBindings, bindingCatalog, generateBindings };
