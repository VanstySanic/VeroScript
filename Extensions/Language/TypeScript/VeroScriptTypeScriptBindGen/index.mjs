// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export { generateHostBindings } from './Host.mjs';

const scalarNames = new Map([
	['bool', 'bool'], ['string', 'string'], ['int', 'int'], ['int32', 'int'],
	['uint', 'uint'], ['uint32', 'uint'], ['unsigned int', 'uint'],
	['int8', 'int8'], ['uint8', 'uint8'], ['int16', 'int16'], ['uint16', 'uint16'],
	['int64', 'int64'], ['uint64', 'uint64'], ['float', 'float'], ['double', 'double']
]);

function signature(record, label, bindingType) {
	const { parameterTypes, parameterFlags, returnType } = record;
	const type = record.returnsVoid ? 'void' : bindingType(returnType);
	if (record.returnsRef || record.returnsConstRef || !type ||
		!Array.isArray(parameterTypes) || parameterTypes.length !== record.parameterCount ||
		!Array.isArray(parameterFlags) || parameterFlags.length !== parameterTypes.length ||
		parameterFlags.some(flag => flag !== 0))
	{
		throw new TypeError('Unsupported signature: ' + label);
	}
	const parameters = parameterTypes.map(parameter => {
		const result = bindingType(parameter);
		if (!result)
		{
			throw new TypeError('Unsupported parameter type ' + parameter + ' in ' + label);
		}
		return result;
	});
	return { type, parameters };
}

function selectFunctions(freeFunctions, functions) {
	const wanted = functions && new Set(functions);
	const selected = new Map();
	const counts = new Map();
	const found = new Set();
	for (const record of freeFunctions) {
		if (record?.exported !== true || record.deleted === true)
		{
			continue;
		}
		const linkage = record.linkageName;
		const suffix = typeof linkage === 'string' ? linkage.indexOf('#fn#') : -1;
		if (suffix <= 0)
		{
			continue;
		}
		const name = linkage.slice(0, suffix);
		if (wanted && !wanted.has(linkage) && !wanted.has(name))
		{
			continue;
		}
		if (selected.has(linkage))
		{
			throw new TypeError('Duplicate exported signature: ' + linkage);
		}
		selected.set(linkage, { name, record });
		counts.set(name, (counts.get(name) ?? 0) + 1);
		found.add(name);
		found.add(linkage);
	}
	if (wanted)
	{
		for (const name of wanted) {
			if (!found.has(name))
			{
				throw new TypeError('Unknown exported function: ' + name);
			}
		}
	}
	return [...selected.entries()].map(([linkage, { name, record }]) =>
		({ linkage, key: counts.get(name) === 1 ? name : linkage, record }));
}

const literal = JSON.stringify;
const property = name => '[' + literal(name) + ']';
const args = (...values) => ', ' + values.map(value => literal(value)).join(', ');
const overload = record => '(' + record.parameterTypes.join(', ') + ')';

function emitClass(lines, helpers, spec, type, bindingType) {
	const prefix = args(spec.name);
	lines.push('\t\t' + property(spec.name) + ': {');
	if (spec.construct) {
		if (type.static || type.abstract)
		{
			throw new TypeError('Class cannot be constructed: ' + spec.name);
		}
		const declared = type.methods.filter(record => record.constructor === true);
		const available = declared.filter(record => !record.deleted);
		if (declared.length && !available.length)
		{
			throw new TypeError('No usable constructor for ' + spec.name);
		}
		helpers.add('bindScriptConstructor');
		lines.push('\t\t\tconstructors: {');
		if (!declared.length) {
			lines.push('\t\t\t\t["()"]: bindScriptConstructor(session' + prefix + ', []),');
		}
		const keys = new Set();
		for (const record of available) {
			const { parameters } = signature(record, spec.name + ' constructor', bindingType);
			const key = overload(record);
			if (keys.has(key))
			{
				throw new TypeError('Ambiguous constructor in ' + spec.name);
			}
			keys.add(key);
			lines.push('\t\t\t\t' + property(key) + ': bindScriptConstructor(session' + prefix + args(parameters) + '),');
		}
		lines.push('\t\t\t},');
	}
	if (spec.fields?.length) {
		helpers.add('bindScriptField');
		lines.push('\t\t\tfields: {');
		const fields = new Map();
		for (const field of spec.fields) {
			if (fields.has(field.name))
			{
				throw new TypeError('Duplicate field selection: ' + field.name);
			}
			const matches = type.fields.filter(item => !item.static && item.name === field.name);
			if (matches.length !== 1)
			{
				throw new TypeError('Unknown or ambiguous field: ' + spec.name + '.' + field.name);
			}
			const result = bindingType(matches[0].declaredType);
			if (!result || field.writable && matches[0].constexpr) {
				throw new TypeError('Unsupported field selection: ' + spec.name + '.' + field.name);
			}
			fields.set(field.name, result);
			const options = field.writable ? { writable: true } : {};
			lines.push('\t\t\t\t' + property(field.name) + ': bindScriptField(session' +
				prefix + args(field.name, result, options) + '),');
		}
		lines.push('\t\t\t},');
	}
	for (const [group, names, records] of [
		['methods', spec.methods, type.methods.filter(record => record.constructor !== true && !record.destructor)],
		['staticMethods', spec.staticMethods, type.staticMethods]
	]) {
		if (!names?.length)
		{
			continue;
		}
		const instance = group === 'methods';
		const helper = instance ? 'bindScriptMethod' : 'bindScriptFunction';
		helpers.add(helper);
		lines.push('\t\t\t' + group + ': {');
		const keys = new Set();
		for (const name of new Set(names)) {
			const matches = records.filter(record => record.name === name && !record.deleted);
			if (!matches.length)
			{
				throw new TypeError('Unknown method: ' + spec.name + '.' + name);
			}
			for (const record of matches) {
				const { type: result, parameters } = signature(record, spec.name + '.' + name, bindingType);
				const key = name + (matches.length === 1 ? '' : overload(record));
				if (keys.has(key))
				{
					throw new TypeError('Ambiguous method: ' + spec.name + '.' + key);
				}
				keys.add(key);
				if (!instance && !record.linkageName)
				{
					throw new TypeError('Missing static method linkage: ' + spec.name + '.' + key);
				}
				const suffix = instance ? prefix + args(name, result, parameters) : args(record.linkageName, result, parameters);
				lines.push('\t\t\t\t' + property(key) + ': ' + helper + '(session' + suffix + '),');
			}
		}
		lines.push('\t\t\t},');
	}
	lines.push('\t\t},');
}

export function generateScriptBindings(reflection, { functions, classes = [] } = {}) {
	if (reflection?.version !== 1 || !Array.isArray(reflection.freeFunctions)) {
		throw new TypeError('Expected a VeroScript reflection export with format version 1');
	}
	if (!Array.isArray(classes) || classes.some(spec => typeof spec?.name !== 'string' || !spec.name)) {
		throw new TypeError('Expected class selections with class names');
	}
	const scriptClasses = new Map((reflection.types ?? []).filter(type => type.kind === 'class').map(type => [type.name, type]));
	const bindingType = type => scalarNames.get(type) ?? (scriptClasses.has(type) ? { className: type } : undefined);
	const selectedFunctions = selectFunctions(reflection.freeFunctions, functions);
	const helpers = new Set();
	if (selectedFunctions.length)
	{
		helpers.add('bindScriptFunction');
	}
	const lines = [
		'export function bindScript(' + (selectedFunctions.length ? 'session' : '_session') + ': Session) {', '\treturn {'
	];
	for (const { linkage, key, record } of selectedFunctions) {
		const { type, parameters } = signature(record, linkage, bindingType);
		lines.push('\t\t' + property(key) + ': bindScriptFunction(session' + args(linkage, type, parameters) + '),');
	}
	lines.push('\t} as const;', '}', '');
	if (classes.length) {
		const usesSession = classes.some(spec => spec.construct || spec.fields?.length || spec.methods?.length || spec.staticMethods?.length);
		lines.push('export function bindClasses(' + (usesSession ? 'session' : '_session') + ': Session) {', '\treturn {');
		const selected = new Set();
		for (const spec of classes) {
			const type = scriptClasses.get(spec.name);
			if (!type || !Array.isArray(type.methods) || !Array.isArray(type.fields) || !Array.isArray(type.staticMethods)) {
				throw new TypeError('Unknown script class: ' + spec.name);
			}
			if (selected.has(spec.name))
			{
				throw new TypeError('Duplicate class selection: ' + spec.name);
			}
			selected.add(spec.name);
			emitClass(lines, helpers, spec, type, bindingType);
		}
		lines.push('\t} as const;', '}', '');
	}
	const imports = helpers.size ? 'import { ' + [...helpers].join(', ') + ', type Session }' : 'import type { Session }';
	return [imports + ' from "veroscript-typescript";', '', ...lines].join('\n');
}
