// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import ts from 'typescript';
import { prepareProject, unsupported } from '../VeroScriptTypeScriptFrontend/index.mjs';
import { bindingDeclarations, projectDeclarations } from '../VeroScriptTypeScriptFrontend/Declarations.mjs';

const identifier = /^[A-Za-z_][A-Za-z_0-9]*$/;
const K = ts.SyntaxKind;

export function generateHostBindings(entryPath, options) {
	const { namespace = '', moduleSpecifier } = options;
	if (typeof moduleSpecifier !== 'string' || !moduleSpecifier || /[\r\n\0]/.test(moduleSpecifier)) {
		throw new TypeError('An implementation module specifier is required');
	}
	const qualified = namespace.replaceAll('::', '.');
	if (qualified && !qualified.split('.').every(part => identifier.test(part))) {
		throw new TypeError('Invalid VeroScript namespace: ' + namespace);
	}
	const nameOf = name => qualified ? qualified + '.' + name : name;
	const project = prepareProject(entryPath, options);
	const { signature, classInfo } = projectDeclarations(project);
	const classes = new Map();
	const functions = [];

	for (const node of bindingDeclarations(project.source)) {
		if (!node.name || !ts.isIdentifier(node.name) || !identifier.test(node.name.text)) {
			unsupported(node, 'Invalid VeroScript binding identifier');
		}
		const name = node.name.text;
		if (ts.isClassDeclaration(node)) {
			classes.set(node, { ...classInfo(node, { publicOnly: true }), qualified: nameOf(name) });
		}
		else
		{
			functions.push({ name, node, ...signature(node, { allowedModifiers: [K.ExportKeyword] }) });
		}
	}

	function nativeType(type, node) {
		if (typeof type === 'string') return type;
		const info = classes.get(type);
		if (!info)
		{
			unsupported(node, 'Export the referenced host class from the binding entry module');
		}
		return { kind: 'hostObject', name: info.qualified };
	}

	function catalogSignature(returns, params, node) {
		const result = nativeType(returns, node);
		const types = params.map(parameter => nativeType(parameter.type, parameter.node ?? node));
		const catalogType = type => typeof type === 'string' ? type : 'object';
		return {
			returnType: catalogType(result), returnHostTypeName: result.name ?? '',
			paramTypes: types.map(catalogType), paramHostTypeNames: types.map(type => type.name ?? ''),
			paramNames: params.map(parameter => parameter.name)
		};
	}

	const lines = [
		'import * as impl from ' + JSON.stringify(moduleSpecifier) + ';',
		classes.size ? 'import { bindHostClass, type Session } from "veroscript-typescript";' :
			'import type { Session } from "veroscript-typescript";',
		'', 'export function registerBindings(session: Session) {'
	];
	if (!classes.size && !functions.length) {
		const code = 'import type { Session } from "veroscript-typescript";\n\nexport function registerBindings(_session: Session): void {}\n';
		return { code, catalog: { version: 1, functions: [], types: [] } };
	}
	let next = 0;
	for (const info of classes.values()) {
		info.binding = 'host_' + next++;
		lines.push('\tconst ' + info.binding + ' = session.registerClass(' + JSON.stringify(info.qualified) + ');');
	}

	const types = [];
	for (const [node, info] of classes) {
		const members = [];
		const constructors = [];
		const catalogMembers = [];
		if (info.constructor) {
			const { parameters } = info.constructor;
			constructors.push({ parameters: parameters.map(parameter => nativeType(parameter.type, parameter.node)) });
			catalogMembers.push({ kind: 'constructor', name: info.qualified, ...catalogSignature(node, parameters, node) });
		}
		for (const member of info.members) {
			const { kind, name, isStatic } = member;
			if (!identifier.test(name))
			{
				unsupported(member.node, 'Invalid VeroScript member identifier');
			}
			if (isStatic && kind !== 'method')
			{
				unsupported(member.node, 'Static host properties are unsupported');
			}
			if (kind === 'field') {
				members.push({ kind, name, type: nativeType(member.type, member.node), readOnly: member.readOnly });
				catalogMembers.push({ kind: 'propertyGetter', name, constMethod: true, ...catalogSignature(member.type, [], member.node) });
				if (!member.readOnly)
				{
					catalogMembers.push({
						kind: 'propertySetter', name, ...catalogSignature('void', [{ name: 'value', type: member.type }], member.node)
					});
				}
			}
			else
			{
				const mapped = isStatic ? 'staticMethod' : kind;
				members.push({ kind: mapped, name, type: nativeType(member.returnType, member.node),
					parameters: member.parameters.map(parameter => nativeType(parameter.type, parameter.node)) });
				const catalogKind = kind === 'getter' ? 'propertyGetter' : kind === 'setter' ? 'propertySetter' : mapped;
				catalogMembers.push({ kind: catalogKind, name, ...catalogSignature(member.returnType, member.parameters, member.node) });
			}
		}
		const spec = JSON.stringify({ constructors, members });
		lines.push('\tconst bound_' + info.binding + ' = bindHostClass(session, ' + info.binding + ', impl[' +
			JSON.stringify(info.name) + '], ' + spec + ');');
		types.push({ name: info.qualified, kind: 'class', members: catalogMembers });
	}

	const catalogFunctions = functions.map(fn => {
		const name = nameOf(fn.name);
		lines.push('\tsession.bindFunction(' + JSON.stringify(name) + ', ' +
			JSON.stringify(nativeType(fn.returnType, fn.node)) + ', ' +
			JSON.stringify(fn.parameters.map(parameter => nativeType(parameter.type, parameter.node))) +
			', impl[' + JSON.stringify(fn.name) + ']);');
		return { name, ...catalogSignature(fn.returnType, fn.parameters, fn.node) };
	});
	if (classes.size) {
		lines.push('\treturn {');
		for (const info of classes.values()) {
			lines.push('\t\t[' + JSON.stringify(info.name) + ']: bound_' + info.binding + ',');
		}
		lines.push('\t} as const;');
	}
	lines.push('}', '');
	return { code: lines.join('\n'), catalog: { version: 1, functions: catalogFunctions, types } };
}
