// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import ts from 'typescript';
import { callableSignature, prepareProject, primitiveSignatureType, scalarType, symbolOf, unsupported } from './Project.mjs';

const K = ts.SyntaxKind;
export const hasModifier = (node, kind) => node.modifiers?.some(modifier => modifier.kind === kind) ?? false;

export function accessOf(node) {
	if (hasModifier(node, K.PrivateKeyword)) return 'private';
	if (hasModifier(node, K.ProtectedKeyword)) return 'protected';
	return 'public';
}

function named(node) {
	if (!node.name || !ts.isIdentifier(node.name))
	{
		unsupported(node, 'Expected a named declaration');
	}
	return node.name.text;
}

export function bindingDeclarations(source) {
	const declarations = [];
	for (const node of source.statements) {
		if (ts.isExportDeclaration(node)) {
			const names = node.exportClause;
			if (node.isTypeOnly || names && ts.isNamedExports(names) && names.elements.every(name => name.isTypeOnly))
			{
				continue;
			}
			unsupported(node, 'Export bound declarations directly in the entry module');
		}
		if (ts.isExportAssignment(node))
		{
			unsupported(node, 'Default exports are unsupported in bindings');
		}
		if (!hasModifier(node, K.ExportKeyword) || ts.isTypeAliasDeclaration(node) || ts.isInterfaceDeclaration(node))
		{
			continue;
		}
		if (!ts.isClassDeclaration(node) && !ts.isFunctionDeclaration(node)) {
			unsupported(node, 'Only exported functions and classes are eligible for bindings');
		}
		declarations.push(node);
	}
	return declarations;
}

export function projectDeclarations(project) {
	const { checker, modules } = project;
	const classes = new Map();
	for (const [file] of modules) {
		for (const node of file.statements)
		{
			if (ts.isClassDeclaration(node) && node.name) {
				classes.set(symbolOf(checker, node.name), node);
			}
		}
	}

	function readType(node, exact = false) {
		const type = checker.getTypeAtLocation(node);
		const target = classes.get(type.getSymbol());
		if (target) return target;
		return exact ? primitiveSignatureType(checker, node) : scalarType(checker, node);
	}

	function signature(node, options) {
		return callableSignature(node, type => readType(type, true), options);
	}

	function classInfo(node, { publicOnly = false } = {}) {
		const name = named(node);
		if (node.typeParameters?.length || node.heritageClauses?.length ||
			node.modifiers?.some(modifier => modifier.kind !== K.ExportKeyword)) {
			unsupported(node, 'Expected a named non-generic class without inheritance');
		}
		const members = [];
		let constructor;
		const modifiers = [K.PublicKeyword, K.ProtectedKeyword, K.PrivateKeyword, K.StaticKeyword];
		for (const member of node.members) {
			if (ts.isSemicolonClassElement(member))
			{
				continue;
			}
			const access = accessOf(member);
			const visibility = member.name && ts.isPrivateIdentifier(member.name) ? 'private' : access;
			if (publicOnly && visibility !== 'public')
			{
				continue;
			}
			if (ts.isConstructorDeclaration(member)) {
				if (constructor)
				{
					unsupported(member, 'Constructor overloads are unsupported');
				}
				constructor = { node: member, access, ...signature(member, { isConstructor: true, allowedModifiers: modifiers }) };
				continue;
			}
			const name = named(member);
			const isStatic = hasModifier(member, K.StaticKeyword);
			if (ts.isPropertyDeclaration(member)) {
				if (member.questionToken || member.exclamationToken ||
					member.modifiers?.some(modifier => modifier.kind !== K.ReadonlyKeyword && !modifiers.includes(modifier.kind))) {
					unsupported(member, 'Unsupported field declaration');
				}
				const type = readType(member.type ?? member.name, !!member.type);
				if (type === 'void')
				{
					unsupported(member, 'A field cannot have type void');
				}
				members.push({ kind: 'field', node: member, name, access, type, isStatic,
					readOnly: hasModifier(member, K.ReadonlyKeyword) });
				continue;
			}
			const kind = ts.isMethodDeclaration(member) ? 'method' : ts.isGetAccessorDeclaration(member) ? 'getter' :
				ts.isSetAccessorDeclaration(member) ? 'setter' : undefined;
			if (!kind || member.questionToken)
			{
				unsupported(member, 'Unsupported class member');
			}
			const callable = signature(member, { allowedModifiers: modifiers, isSetter: kind === 'setter' });
			if (kind === 'getter' && (callable.returnType === 'void' || callable.parameters.length !== 0) ||
				kind === 'setter' && callable.parameters.length !== 1)
			{
				unsupported(member, 'Invalid accessor signature');
			}
			members.push({ kind, node: member, name, access, isStatic, ...callable });
		}
		const hasConstructor = node.members.some(ts.isConstructorDeclaration);
		if (!hasConstructor)
		{
			constructor = { node: undefined, access: 'public', parameters: [] };
		}
		const names = new Set();
		for (const member of members) {
			const key = [member.name, member.isStatic, member.kind].join(':');
			if (names.has(key))
			{
				unsupported(member.node, 'Class member overloads are unsupported');
			}
			names.add(key);
		}
		return { name, node, members, constructor, exported: hasModifier(node, K.ExportKeyword) };
	}

	return { classes, readType, signature, classInfo };
}

export function inspectDeclarations(entryPath, options) {
	const project = prepareProject(entryPath, options);
	const { signature, classInfo } = projectDeclarations(project);
	const typeName = type => typeof type === 'string' ? type : type.name.text;
	const parameters = list => list.map(({ name, type }) => ({ name, type: typeName(type) }));
	const declarations = [];
	for (const node of bindingDeclarations(project.source)) {
		if (ts.isFunctionDeclaration(node)) {
			const callable = signature(node, { allowedModifiers: [K.ExportKeyword] });
			declarations.push({ kind: 'function', name: named(node), parameters: parameters(callable.parameters),
				returnType: typeName(callable.returnType) });
		}
		else if (ts.isClassDeclaration(node))
		{
			const type = classInfo(node, { publicOnly: true });
			declarations.push({ kind: 'class', name: type.name, constructorParameters: type.constructor &&
				parameters(type.constructor.parameters), members: type.members.map(member => member.kind === 'field' ?
					{ kind: 'field', name: member.name, static: member.isStatic, type: typeName(member.type), readOnly: member.readOnly } :
					{ kind: member.kind, name: member.name, static: member.isStatic,
						parameters: parameters(member.parameters), returnType: typeName(member.returnType) }) });
		}
	}
	return declarations;
}
