// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const { version } = require('../package.json');

class SourceError extends Error {
	constructor(code, message, location) {
		super(location ? location.file + ':' + location.line + ':' + location.column + ' ' + message : message);
		this.name = 'VeroScriptJavaScriptSourceError';
		this.code = code;
		this.location = location;
	}
}

function openSource(source, { fileName = 'input.js', typescript } = {}) {
	if (typeof source !== 'string')
	{
		throw new TypeError('Expected JavaScript source text');
	}
	let ts = typescript;
	if (ts === undefined) {
		try { ts = require('typescript'); }
		catch (error)
		{
			if (error.code !== 'MODULE_NOT_FOUND')
			{
				throw error;
			}
			throw new Error('The JavaScript source tools require TypeScript 5.9 as a parser', { cause: error });
		}
	}
	if (!ts || typeof ts.createSourceFile !== 'function')
	{
		throw new TypeError('Expected the TypeScript parser API');
	}
	const file = ts.createSourceFile(fileName, source, ts.ScriptTarget.ESNext, true, ts.ScriptKind.JS);
	function location(nodeOrOffset) {
		const start = typeof nodeOrOffset === 'number' ? nodeOrOffset : nodeOrOffset.getStart(file);
		const { line, character } = file.getLineAndCharacterOfPosition(start);
		return { file: fileName, line: line + 1, column: character + 1, start,
			end: typeof nodeOrOffset === 'number' ? start : nodeOrOffset.end };
	}
	function fail(node, message, code = 'VJS1002') {
		throw new SourceError(code, message, location(node));
	}
	const first = file.parseDiagnostics[0];
	if (first)
	{
		fail(first.start ?? 0, ts.flattenDiagnosticMessageText(first.messageText, '\n'), 'VJS1001');
	}
	return { ts, file, location, fail };
}

const identifier = /^[A-Za-z_][A-Za-z0-9_]*$/u;
const has = (node, kind) => node.modifiers?.some(item => item.kind === kind) ?? false;

function readFrontend(source, options) {
	const context = openSource(source, options);
	const { ts, file, location, fail } = context;
	const k = ts.SyntaxKind;
	const declarations = [];
	const declaredNames = new Set();
	const info = new Map();
	const imports = [];
	const types = new Map([
		[k.NumberKeyword, 'number'], [k.BooleanKeyword, 'boolean'], [k.StringKeyword, 'string'],
		[k.BigIntKeyword, 'bigint'], [k.VoidKeyword, 'void'],
	]);

	function name(node) {
		if (!node || !ts.isIdentifier(node) || !identifier.test(node.text))
		{
			fail(node ?? file, 'Expected a portable identifier');
		}
		return node.text;
	}
	function type(node) {
		if (!node) return undefined;
		if (types.has(node.kind)) return { name: types.get(node.kind) };
		if (ts.isArrayTypeNode(node)) return { name: 'Array', arguments: [type(node.elementType)] };
		if (ts.isTypeReferenceNode(node)) {
			return { name: name(node.typeName), arguments: node.typeArguments?.map(type) ?? [] };
		}
		fail(node, 'Unsupported JSDoc type ' + node.getText(file));
	}
	function doc(node) {
		const comment = node.jsDoc?.at(-1)?.comment;
		return typeof comment === 'string' ? comment : '';
	}
	function simple(node, fallback) {
		const annotated = type(ts.getJSDocType(node));
		if (annotated) return annotated;
		const init = node.initializer;
		if (init) {
			if (ts.isNumericLiteral(init)) return { name: 'number' };
			if (ts.isBigIntLiteral(init)) return { name: 'bigint' };
			if (ts.isStringLiteralLike(init)) return { name: 'string' };
			if (init.kind === k.TrueKeyword || init.kind === k.FalseKeyword) return { name: 'boolean' };
			if (ts.isNewExpression(init) && ts.isIdentifier(init.expression)) return { name: name(init.expression) };
		}
		return fallback;
	}
	function callable(node, kind, declaredName) {
		if (node.type || node.typeParameters?.length || node.asteriskToken || has(node, k.AsyncKeyword))
		{
			fail(node, 'Expected a synchronous JavaScript declaration with JSDoc types');
		}
		const parameters = node.parameters.map(param => {
			if (param.type || param.questionToken || param.initializer || param.dotDotDotToken)
			{
				fail(param, 'Default, optional, destructured and rest parameters are outside the typed subset');
			}
			const paramName = name(param.name);
			const declared = type(ts.getJSDocType(param));
			if (!declared)
			{
				fail(param, 'Missing @param type for ' + paramName, 'VJS1003');
			}
			return { name: paramName, type: declared, location: location(param) };
		});
		let returns = type(ts.getJSDocReturnType(node));
		if (!returns && (kind === 'constructor' || kind === 'setter'))
		{
			returns = { name: 'void' };
		}
		if (!returns)
		{
			fail(node, 'Missing @returns type for ' + declaredName, 'VJS1003');
		}
		return { kind, name: declaredName, parameters, returns, documentation: doc(node), location: location(node) };
	}
	for (const node of file.statements) {
		let declaration;
		if (ts.isImportDeclaration(node)) {
			const bindings = node.importClause?.namedBindings;
			const specifier = node.moduleSpecifier;
			if (!node.importClause || node.importClause.name || node.importClause.isTypeOnly || node.attributes ||
				!bindings || !ts.isNamedImports(bindings) || !ts.isStringLiteral(specifier) ||
				!specifier.text.startsWith('./') && !specifier.text.startsWith('../')) {
				fail(node, 'Expected a relative named JavaScript import');
			}
			imports.push({ specifier: specifier.text, location: location(node),
				names: bindings.elements.map(item => ({ imported: name(item.propertyName ?? item.name), local: name(item.name) })) });
			continue;
		}
		if (has(node, k.DefaultKeyword))
		{
			fail(node, 'Use named exports in the typed subset');
		}
		if (ts.isFunctionDeclaration(node)) {
			declaration = callable(node, 'function', name(node.name));
		}
		else if (ts.isClassDeclaration(node))
		{
			if (node.typeParameters?.length)
			{
				fail(node, 'Use ordinary JavaScript classes');
			}
			const className = name(node.name);
			const members = [];
			const memberKinds = new Map();
			for (const member of node.members) {
				let data;
				if (ts.isConstructorDeclaration(member)) {
					data = callable(member, 'constructor', className);
				}
				else if (member.name && ts.isPrivateIdentifier(member.name))
				{
					data = { kind: 'private', name: member.name.text, location: location(member) };
				}
				else if (ts.isMethodDeclaration(member) || ts.isGetAccessorDeclaration(member) || ts.isSetAccessorDeclaration(member))
				{
					const kind = ts.isGetAccessorDeclaration(member) ? 'getter' : ts.isSetAccessorDeclaration(member) ? 'setter' :
						has(member, k.StaticKeyword) ? 'staticMethod' : 'method';
					data = callable(member, kind, name(member.name));
					data.static = has(member, k.StaticKeyword);
				}
				else if (ts.isPropertyDeclaration(member))
				{
					if (member.type)
					{
						fail(member, 'Use JSDoc on JavaScript fields');
					}
					const declared = simple(member);
					if (!declared)
					{
						fail(member, 'Missing @type for ' + name(member.name), 'VJS1003');
					}
					data = { kind: 'field', name: name(member.name), type: declared, static: has(member, k.StaticKeyword),
						readOnly: ts.getJSDocTags(member).some(tag => tag.tagName.text === 'readonly'),
						documentation: doc(member), location: location(member) };
				}
				else
				{
					fail(member, 'Unsupported class member');
				}
				if (data.kind !== 'private') {
					const key = data.kind === 'constructor' ? 'constructor' : (data.static ? 'static:' : 'instance:') + data.name;
					const previous = memberKinds.get(key);
					if (previous && !(previous === 'getter' && data.kind === 'setter' ||
						previous === 'setter' && data.kind === 'getter')) {
						fail(member, 'Duplicate class member ' + data.name, 'VJS1004');
					}
					memberKinds.set(key, previous ? 'accessor' : data.kind);
				}
				info.set(member, data);
				members.push(data);
			}
			declaration = { kind: 'class', name: className, extends: Boolean(node.heritageClauses?.length),
				members, documentation: doc(node), location: location(node) };
		}
		else if (ts.isVariableStatement(node))
		{
			if (has(node, k.ExportKeyword))
			{
				fail(node, 'Exported variables are outside the typed subset');
			}
			continue;
		}
		else if (ts.isEmptyStatement(node) ||
			ts.isExpressionStatement(node) && ts.isStringLiteral(node.expression) && node.expression.text === 'use strict')
		{
			continue;
		}
		else
		{
			fail(node, 'Unsupported top-level statement ' + k[node.kind]);
		}
		declaration.exported = has(node, k.ExportKeyword);
		if (declaredNames.has(declaration.name))
		{
			fail(node, 'Duplicate declaration ' + declaration.name, 'VJS1004');
		}
		declaredNames.add(declaration.name);
		info.set(node, declaration);
		declarations.push(declaration);
	}
	return { ...context, info, simple, name, type,
		module: { kind: 'veroscript.javascript-frontend', version, fileName: file.fileName, imports, declarations } };
}

function parseSource(source, options) {
	return readFrontend(source, options).module;
}

module.exports = { SourceError, parseSource, readFrontend, identifier };
