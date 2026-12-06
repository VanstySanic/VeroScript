// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { realpathSync } from 'node:fs';
import { dirname, isAbsolute, relative, resolve, sep } from 'node:path';
import ts from 'typescript';

export class TypeScriptSourceError extends Error {
	constructor(diagnostics) {
		super(diagnostics.map(({ file, line, column, message }) =>
			file ? file + ':' + line + ':' + column + ': ' + message : message).join('\n'));
		this.name = 'TypeScriptSourceError';
		this.diagnostics = diagnostics;
	}
}

export function unsupported(node, message) {
	const file = node.getSourceFile();
	const { line, character } = file.getLineAndCharacterOfPosition(node.getStart(file));
	throw new TypeScriptSourceError([{ file: file.fileName, line: line + 1, column: character + 1, message }]);
}

function compilerDiagnostic(diagnostic) {
	const message = ts.flattenDiagnosticMessageText(diagnostic.messageText, '\n');
	if (!diagnostic.file || diagnostic.start === undefined) return { message, code: diagnostic.code };
	const { line, character } = diagnostic.file.getLineAndCharacterOfPosition(diagnostic.start);
	return { file: diagnostic.file.fileName, line: line + 1, column: character + 1, message, code: diagnostic.code };
}

function inside(root, file) {
	const path = relative(root, file);
	return path !== '..' && !path.startsWith('..' + sep) && !isAbsolute(path);
}

function configOptions(path) {
	const diagnostics = [];
	const config = ts.getParsedCommandLineOfConfigFile(path, { noEmit: true }, {
		...ts.sys,
		onUnRecoverableConfigFileDiagnostic: error => diagnostics.push(error)
	});
	const errors = diagnostics.concat(config?.errors ?? []).filter(error => error.category === ts.DiagnosticCategory.Error);
	if (errors.length)
	{
		throw new TypeScriptSourceError(errors.map(compilerDiagnostic));
	}
	if (!config)
	{
		throw new TypeScriptSourceError([{ file: path, message: 'Cannot read TypeScript project configuration' }]);
	}
	return config;
}

const declarationFileName = /\.d\.(ts|mts|cts)$/;

export function prepareProject(entryPath, { projectRoot, tsconfig } = {}) {
	const entry = realpathSync(resolve(entryPath));
	const configPath = tsconfig === undefined ? undefined : resolve(tsconfig);
	const root = realpathSync(projectRoot === undefined ? dirname(configPath ?? entry) : resolve(projectRoot));
	if (!inside(root, entry) || !/\.(ts|mts)$/.test(entry) || declarationFileName.test(entry)) {
		throw new TypeScriptSourceError([{ message: 'Entry must be a TypeScript implementation file inside the project root' }]);
	}
	const config = configPath && configOptions(configPath);
	const options = config?.options ?? {
		target: ts.ScriptTarget.ES2022, module: ts.ModuleKind.ESNext,
		moduleResolution: ts.ModuleResolutionKind.Bundler,
		strict: true, noImplicitReturns: true, allowImportingTsExtensions: true,
		noEmit: true, types: [], lib: ['lib.es2022.d.ts']
	};
	const ambient = config?.fileNames.filter(file => declarationFileName.test(file)) ?? [];
	const program = ts.createProgram({
		rootNames: [entry, ...ambient],
		options,
		projectReferences: config?.projectReferences
	});
	const diagnostics = ts.getPreEmitDiagnostics(program).filter(item => item.category === ts.DiagnosticCategory.Error);
	if (diagnostics.length)
	{
		throw new TypeScriptSourceError(diagnostics.map(compilerDiagnostic));
	}
	const checker = program.getTypeChecker();
	const modules = new Map();

	function add(source) {
		if (modules.has(source)) return;
		const physical = realpathSync(source.fileName);
		if (!inside(root, physical))
		{
			unsupported(source, 'Source module is outside the project root');
		}
		const imports = [];
		modules.set(source, imports);
		for (const node of source.statements) {
			if (!ts.isImportDeclaration(node))
			{
				continue;
			}
			if (!ts.isStringLiteral(node.moduleSpecifier))
			{
				unsupported(node, 'Expected a string module specifier');
			}
			const specifier = node.moduleSpecifier.text;
			if (!config && !specifier.startsWith('./') && !specifier.startsWith('../')) {
				unsupported(node, 'Only relative TypeScript project imports are supported');
			}
			const symbol = checker.getSymbolAtLocation(node.moduleSpecifier);
			const target = symbol?.valueDeclaration ?? symbol?.declarations?.find(ts.isSourceFile);
			if (!target || !ts.isSourceFile(target) ||
				(target.isDeclarationFile ? !config : !/\.(ts|mts)$/.test(target.fileName))) {
				unsupported(node, 'Expected a TypeScript implementation module');
			}
			imports.push({ node, target });
			if (!target.isDeclarationFile)
			{
				add(target);
			}
		}
	}
	const source = program.getSourceFile(entry);
	add(source);
	return { root, source, modules, checker };
}

export function symbolOf(checker, node) {
	const symbol = checker.getSymbolAtLocation(node);
	return symbol && (symbol.flags & ts.SymbolFlags.Alias) ? checker.getAliasedSymbol(symbol) : symbol;
}

export function scalarType(checker, node) {
	const flags = checker.getTypeAtLocation(node).flags;
	if (flags & ts.TypeFlags.NumberLike) return 'double';
	if (flags & ts.TypeFlags.StringLike) return 'string';
	if (flags & ts.TypeFlags.BooleanLike) return 'bool';
	if (flags & ts.TypeFlags.Void) return 'void';
	unsupported(node, 'Expected number, string, boolean or void');
}

export function primitiveSignatureType(checker, type) {
	const flags = checker.getTypeAtLocation(type).flags;
	if (flags & (ts.TypeFlags.Number | ts.TypeFlags.String | ts.TypeFlags.Boolean | ts.TypeFlags.Void)) {
		return scalarType(checker, type);
	}
	unsupported(type, 'Use a primitive number, string, boolean or void in the function signature');
}

export function callableSignature(node, readType, { isConstructor = false, isSetter = false, allowedModifiers = [] } = {}) {
	if (!node.body || node.typeParameters || node.asteriskToken ||
		node.modifiers?.some(modifier => !allowedModifiers.includes(modifier.kind))) {
		unsupported(node, 'Expected a synchronous non-generic implementation');
	}
	if (!isConstructor && !isSetter && !node.type)
	{
		unsupported(node, 'An explicit return type is required');
	}
	const parameters = node.parameters.map(parameter => {
		if (!ts.isIdentifier(parameter.name) || parameter.name.text === 'this' || !parameter.type ||
			parameter.dotDotDotToken || parameter.questionToken || parameter.initializer || parameter.modifiers?.length) {
			unsupported(parameter, 'Expected an explicitly typed required parameter');
		}
		const type = readType(parameter.type);
		if (type === 'void')
		{
			unsupported(parameter, 'A parameter cannot have type void');
		}
		return { name: parameter.name.text, type, node: parameter };
	});
	return { parameters, returnType: isConstructor || isSetter ? 'void' : readType(node.type) };
}

export function functionSignature(checker, node) {
	if (!node.name)
	{
		unsupported(node, 'Expected a named function');
	}
	const { parameters, returnType } = callableSignature(node, type => primitiveSignatureType(checker, type),
		{ allowedModifiers: [ts.SyntaxKind.ExportKeyword] });
	return {
		name: node.name.text,
		parameters: parameters.map(({ name, type }) => ({ name, type })),
		returnType,
		exported: node.modifiers?.some(value => value.kind === ts.SyntaxKind.ExportKeyword) ?? false
	};
}
