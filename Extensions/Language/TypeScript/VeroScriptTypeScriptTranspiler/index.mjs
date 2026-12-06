// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import ts from 'typescript';
import { createHash } from 'node:crypto';
import { relative, sep } from 'node:path';
import { prepareProject, symbolOf, unsupported } from '../VeroScriptTypeScriptFrontend/index.mjs';
import { hasModifier, projectDeclarations } from '../VeroScriptTypeScriptFrontend/Declarations.mjs';

const K = ts.SyntaxKind;
const comparisons = new Map([
	[K.EqualsEqualsEqualsToken, '=='], [K.ExclamationEqualsEqualsToken, '!='],
	[K.LessThanToken, '<'], [K.LessThanEqualsToken, '<='],
	[K.GreaterThanToken, '>'], [K.GreaterThanEqualsToken, '>=']
]);
const numeric = new Map([[K.PlusToken, '+'], [K.MinusToken, '-'], [K.AsteriskToken, '*']]);
const assignments = new Map([
	[K.EqualsToken, '='], [K.PlusEqualsToken, '+='], [K.MinusEqualsToken, '-='], [K.AsteriskEqualsToken, '*=']
]);

function doubleLiteral(node) {
	const value = Number(node.text);
	if (!Number.isFinite(value))
	{
		unsupported(node, 'Numeric literals must be finite');
	}
	const text = String(value);
	const exponent = text.search(/e/i);
	const mantissa = exponent < 0 ? text : text.slice(0, exponent);
	return mantissa + (mantissa.includes('.') ? '' : '.0') + (exponent < 0 ? '' : text.slice(exponent));
}

function isTypeOnlyDeclarationImport(clause, checker) {
	if (!clause) return false;
	if (clause.isTypeOnly) return true;
	const isType = name => {
		const symbol = symbolOf(checker, name);
		return symbol && !(symbol.flags & ts.SymbolFlags.Value);
	};
	if (clause.name && !isType(clause.name)) return false;
	const bindings = clause.namedBindings;
	return !bindings || (ts.isNamedImports(bindings) && bindings.elements.length > 0 &&
		bindings.elements.every(item => item.isTypeOnly || isType(item.name)));
}

function emitModule(module, symbols, types, checker, declarations, classRecords) {
	const lines = [];
	const mappings = [];
	const imports = new Map();
	for (const { node, module: target } of module.imports) {
		const { importClause } = node;
		const elements = importClause.namedBindings.elements;
		if (!importClause.isTypeOnly && (!elements.length || elements.some(element => !element.isTypeOnly))) {
			imports.set(target.fileName, node);
		}
	}
	let indentation = 0;
	let receiver;
	const locals = new Map();
	const typeOf = node => node.kind === K.ThisKeyword && receiver ? receiver.node : declarations.readType(node);
	const typeName = (type, location) => {
		if (typeof type === 'string') return type;
		const record = classRecords.get(type);
		if (record.module !== module) {
			if (!record.exported)
			{
				unsupported(location, 'The referenced class must be exported from its TypeScript module');
			}
			const file = record.module.fileName;
			if (!imports.has(file))
			{
				imports.set(file, location);
			}
		}
		return record.qualified;
	};
	const find = node => symbolOf(checker, node);
	const bind = node => {
		const name = 'ts_local_' + locals.size;
		locals.set(find(node), name);
		return name;
	};
	const local = node => {
		const name = locals.get(find(node));
		if (!name)
		{
			unsupported(node, 'Only parameters and local variables can be used as values');
		}
		return name;
	};
	const requireType = (node, type) => {
		if (typeOf(node) !== type)
		{
			unsupported(node, 'Expected ' + typeName(type, node) + ' expression');
		}
	};
	const mapping = (node, generatedLine) => {
		const source = node.getSourceFile();
		const offset = source.getLineAndCharacterOfPosition(node.getStart(source));
		return { generatedLine, source: source.fileName, line: offset.line + 1, column: offset.character + 1 };
	};
	const line = (code, node) => {
		if (node)
		{
			mappings.push(mapping(node, lines.length + 1));
		}
		lines.push('\t'.repeat(indentation) + code);
	};
	const quote = (node, value) => {
		// The VeroScript string model uses UTF-8. Reject unpaired UTF-16 surrogates.
		if (Buffer.from(value, 'utf8').toString('utf8') !== value)
		{
			unsupported(node, 'Unpaired surrogate in string');
		}
		return JSON.stringify(value);
	};

	function property(node, kind) {
		if (node.questionDotToken)
		{
			unsupported(node, 'Optional member access is unsupported');
		}
		const owner = ts.isIdentifier(node.expression) && declarations.classes.get(find(node.expression));
		const record = classRecords.get(owner || typeOf(node.expression));
		const member = record?.members.find(item => item.kind === kind && item.name === node.name.text && item.isStatic === !!owner);
		if (!member)
		{
			unsupported(node, 'Expected a translated class ' + kind);
		}
		const qualified = typeName(record.node, node.expression);
		return { member, code: (owner ? qualified + '::' : '(' + expression(node.expression) + ').') + member.scriptName };
	}

	function argumentsCode(node, parameters) {
		const args = node.arguments ?? [];
		if (args.length !== parameters.length)
		{
			unsupported(node, 'Wrong number of arguments');
		}
		return args.map((argument, i) => {
			requireType(argument, parameters[i].type);
			return expression(argument);
		}).join(', ');
	}

	function binary(node) {
		const { left, right } = node;
		const op = node.operatorToken.kind;
		const leftType = typeOf(left);
		requireType(right, leftType);
		if (leftType === 'void')
		{
			unsupported(node, 'A void expression cannot be an operand');
		}
		let symbol = assignments.get(op);
		if (symbol) {
			const field = ts.isPropertyAccessExpression(left) && property(left, 'field');
			if (!field && !ts.isIdentifier(left))
			{
				unsupported(left, 'Expected a local variable or class field');
			}
			if (field && field.member.readOnly)
			{
				unsupported(left, 'Readonly fields must be initialized before the constructor body');
			}
			if (field && symbol !== '=' && !ts.isIdentifier(left.expression) && left.expression.kind !== K.ThisKeyword) {
				unsupported(left, 'Compound field assignment requires a local receiver');
			}
			if (symbol !== '=' && leftType !== 'double' && !(symbol === '+=' && leftType === 'string')) {
				unsupported(node, 'Unsupported compound assignment');
			}
			return '(' + (field ? field.code : local(left)) + ' ' + symbol + ' ' + expression(right) + ')';
		}
		symbol = comparisons.get(op);
		if (symbol && typeof leftType === 'string' &&
			(op === K.EqualsEqualsEqualsToken || op === K.ExclamationEqualsEqualsToken || leftType === 'double')) {
			return '(' + expression(left) + ' ' + symbol + ' ' + expression(right) + ')';
		}
		symbol = numeric.get(op);
		if (symbol && (leftType === 'double' || (symbol === '+' && leftType === 'string'))) {
			return '(' + expression(left) + ' ' + symbol + ' ' + expression(right) + ')';
		}
		if (op === K.SlashToken && leftType === 'double' && ts.isNumericLiteral(right) && Number(right.text) !== 0) {
			return '(' + expression(left) + ' / ' + expression(right) + ')';
		}
		if ((op === K.AmpersandAmpersandToken || op === K.BarBarToken) && leftType === 'bool') {
			return '(' + expression(left) + (op === K.AmpersandAmpersandToken ? ' && ' : ' || ') + expression(right) + ')';
		}
		unsupported(node, 'Unsupported operator for translated operands');
	}

	function expression(node) {
		if (ts.isParenthesizedExpression(node)) return '(' + expression(node.expression) + ')';
		if (node.kind === K.ThisKeyword) {
			if (!receiver)
			{
				unsupported(node, 'Expected an instance method or constructor receiver');
			}
			return 'this';
		}
		if (ts.isIdentifier(node)) return local(node);
		if (ts.isPropertyAccessExpression(node)) return property(node, 'field').code;
		if (ts.isNumericLiteral(node)) return doubleLiteral(node);
		if (ts.isStringLiteral(node) || ts.isNoSubstitutionTemplateLiteral(node)) return quote(node, node.text);
		if (node.kind === K.TrueKeyword || node.kind === K.FalseKeyword) return node.kind === K.TrueKeyword ? 'true' : 'false';
		if (ts.isBinaryExpression(node)) return binary(node);
		if (ts.isConditionalExpression(node)) {
			requireType(node.condition, 'bool');
			requireType(node.whenFalse, typeOf(node.whenTrue));
			return '(' + expression(node.condition) + ' ? ' + expression(node.whenTrue) + ' : ' + expression(node.whenFalse) + ')';
		}
		if (ts.isCallExpression(node) && !node.questionDotToken && !node.typeArguments) {
			if (ts.isIdentifier(node.expression)) {
				const id = find(node.expression);
				const symbol = symbols.get(id);
				const signature = types.get(id);
				if (symbol && signature) return symbol + '(' + argumentsCode(node, signature.parameters) + ')';
			}
			if (ts.isPropertyAccessExpression(node.expression)) {
				const { code, member } = property(node.expression, 'method');
				return code + '(' + argumentsCode(node, member.parameters) + ')';
			}
			unsupported(node, 'Expected a direct call to a project function or method');
		}
		if (ts.isNewExpression(node) && ts.isIdentifier(node.expression) && !node.typeArguments) {
			const record = classRecords.get(declarations.classes.get(find(node.expression)));
			if (!record?.constructor)
			{
				unsupported(node, 'Expected a translated class constructor');
			}
			return typeName(record.node, node) + '(' + argumentsCode(node, record.constructor.parameters) + ')';
		}
		if (ts.isPrefixUnaryExpression(node) || ts.isPostfixUnaryExpression(node)) {
			const { operator, operand } = node;
			if (operator === K.ExclamationToken || operator === K.MinusToken) {
				requireType(operand, operator === K.ExclamationToken ? 'bool' : 'double');
				return '(' + (operator === K.ExclamationToken ? '!' : '-') + expression(operand) + ')';
			}
			if ((operator === K.PlusPlusToken || operator === K.MinusMinusToken) && ts.isIdentifier(operand)) {
				requireType(operand, 'double');
				const op = operator === K.PlusPlusToken ? '++' : '--';
				return '(' + (ts.isPrefixUnaryExpression(node) ? op + local(operand) : local(operand) + op) + ')';
			}
		}
		unsupported(node, 'Unsupported expression: ' + K[node.kind]);
	}

	function variable(list) {
		if (list.declarations.length !== 1 || !(list.flags & (ts.NodeFlags.Let | ts.NodeFlags.Const)) ||
			list.flags & ts.NodeFlags.Using) {
			unsupported(list, 'Expected a single let or const declaration');
		}
		const item = list.declarations[0];
		if (!ts.isIdentifier(item.name) || !item.initializer)
		{
			unsupported(item, 'A simple initialized local variable is required');
		}
		const type = typeOf(item.type ?? item.name);
		if (type === 'void')
		{
			unsupported(item, 'A variable cannot have type void');
		}
		requireType(item.initializer, type);
		const initializer = expression(item.initializer);
		return (list.flags & ts.NodeFlags.Const && typeof type === 'string' ? 'const ' : '') +
			typeName(type, item.type ?? item.name) + ' ' + bind(item.name) + ' = ' + initializer;
	}

	function body(node, returnType, skip = 0) {
		line('{', node);
		++indentation;
		if (ts.isBlock(node))
		{
			for (const item of node.statements.slice(skip))
			{
				statement(item, returnType);
			}
		}
		else
		{
			statement(node, returnType);
		}
		--indentation;
		line('}');
	}

	function parameterList(parameters) {
		locals.clear();
		return parameters.map(parameter => typeName(parameter.type, parameter.node.type) + ' ' + bind(parameter.node.name)).join(', ');
	}

	function emitClass(record) {
		line((record.exported ? 'export ' : '') + 'class ' + record.scriptName, record.node);
		line('{');
		const fields = record.members.filter(member => member.kind === 'field');
		const pending = new Map();
		let access;
		function setAccess(next) {
			if (access !== next) {
				access = next;
				line(access + ':');
			}
		}
		++indentation;
		for (const field of fields) {
			setAccess(field.access);
			if (field.isStatic || (field.readOnly && typeof field.type !== 'string')) {
				unsupported(field.node, 'Static fields and readonly class references are unsupported');
			}
			const init = field.node.initializer;
			if (init)
			{
				requireType(init, field.type);
			}
			else
			{
				pending.set(field.name, field);
			}
			line((field.readOnly ? 'const ' : '') + typeName(field.type, field.node.type ?? field.node.name) + ' ' + field.scriptName +
				(init ? ' = ' + expression(init) : '') + ';', field.node);
		}
		const ctor = record.constructor;
		if (ctor?.node) {
			setAccess(ctor.access);
			const params = parameterList(ctor.parameters);
			const init = [];
			let skip = 0;
			while (pending.size) {
				const stmt = ctor.node.body.statements[skip++];
				const expr = stmt && ts.isExpressionStatement(stmt) && stmt.expression;
				const field = expr && ts.isBinaryExpression(expr) && expr.operatorToken.kind === K.EqualsToken &&
					ts.isPropertyAccessExpression(expr.left) && expr.left.expression.kind === K.ThisKeyword && pending.get(expr.left.name.text);
				const argument = expr && expr.right;
				if (!field || !argument || !ts.isIdentifier(argument) || !locals.has(find(argument))) {
					unsupported(ctor.node, 'Assign fields without defaults from constructor parameters before other statements');
				}
				requireType(argument, field.type);
				init.push(field.scriptName + '(' + expression(argument) + ')');
				pending.delete(field.name);
			}
			line(record.scriptName + '(' + params + ')' + (init.length ? ' : ' + init.join(', ') : ''), ctor.node);
			receiver = record;
			body(ctor.node.body, 'void', skip);
			receiver = undefined;
		}
		else if (pending.size)
		{
			unsupported(record.node, 'An initializer is required for each field');
		}
		for (const method of record.members) {
			if (method.kind === 'field')
			{
				continue;
			}
			if (method.kind !== 'method')
			{
				unsupported(method.node, 'Accessor translation is unsupported');
			}
			setAccess(method.access);
			line((method.isStatic ? 'static ' : '') + typeName(method.returnType, method.node.type) + ' ' + method.scriptName +
				'(' + parameterList(method.parameters) + ')', method.node);
			receiver = method.isStatic ? undefined : record;
			body(method.node.body, method.returnType);
			receiver = undefined;
		}
		--indentation;
		line('};');
	}

	function condition(node) {
		requireType(node, 'bool');
		return '(' + expression(node) + ')';
	}

	function statement(node, returnType) {
		if (ts.isBlock(node))
		{
			body(node, returnType);
		}
		else if (ts.isVariableStatement(node) && !node.modifiers?.length)
		{
			line(variable(node.declarationList) + ';', node);
		}
		else if (ts.isExpressionStatement(node))
		{
			line(expression(node.expression) + ';', node);
		}
		else if (ts.isReturnStatement(node))
		{
			if (node.expression)
			{
				requireType(node.expression, returnType);
			}
			line(node.expression ? 'return ' + expression(node.expression) + ';' : 'return;', node);
		}
		else if (ts.isIfStatement(node))
		{
			line('if ' + condition(node.expression), node);
			body(node.thenStatement, returnType);
			if (node.elseStatement) {
				line('else', node.elseStatement);
				body(node.elseStatement, returnType);
			}
		}
		else if (ts.isWhileStatement(node))
		{
			line('while ' + condition(node.expression), node);
			body(node.statement, returnType);
		}
		else if (ts.isDoStatement(node))
		{
			line('do', node);
			body(node.statement, returnType);
			line('while ' + condition(node.expression) + ';', node.expression);
		}
		else if (ts.isForStatement(node))
		{
			const initializer = node.initializer && (ts.isVariableDeclarationList(node.initializer) ?
				variable(node.initializer) : expression(node.initializer));
			line('for (' + (initializer ?? '') + '; ' + (node.condition ? condition(node.condition) : '') +
				'; ' + (node.incrementor ? expression(node.incrementor) : '') + ')', node);
			body(node.statement, returnType);
		}
		else if (ts.isBreakOrContinueStatement(node) && !node.label)
		{
			line(node.kind === K.BreakStatement ? 'break;' : 'continue;', node);
		}
		else if (!ts.isEmptyStatement(node))
		{
			unsupported(node, 'Unsupported statement: ' + K[node.kind]);
		}
	}

	line('namespace ' + module.name);
	line('{');
	++indentation;
	for (const record of module.classes)
	{
		emitClass(record);
	}
	for (const { node, signature, name } of module.functions) {
		const parameters = parameterList(signature.parameters);
		line((signature.exported ? 'export ' : '') + typeName(signature.returnType, node.type) + ' ' + name + '(' + parameters + ')', node);
		body(node.body, signature.returnType);
	}
	--indentation;
	line('}');
	const importsCode = [];
	const importsMappings = [];
	for (const [file, node] of imports) {
		importsCode.push('import ' + JSON.stringify(file) + ';');
		importsMappings.push(mapping(node, importsCode.length));
	}
	for (const entry of mappings)
	{
		entry.generatedLine += importsCode.length;
	}
	return { fileName: module.fileName, code: [...importsCode, ...lines].join('\n') + '\n',
		mappings: importsMappings.concat(mappings) };
}

export function transpileProject(entryPath, options = {}) {
	const project = prepareProject(entryPath, options);
	const { root, source, modules, checker } = project;
	const declarations = projectDeclarations(project);
	const logicalPath = file => relative(root, file.fileName).split(sep).join('/');
	const digest = value => createHash('sha256').update(value).digest('hex').slice(0, 16);
	const projectId = options.moduleName ?? logicalPath(source);
	if (typeof projectId !== 'string' || !projectId.trim())
	{
		throw new TypeError('Expected a nonempty module name');
	}
	const projectKey = digest(projectId);
	const records = new Map(Array.from(modules.keys(), file => {
		const fileKey = digest(logicalPath(file));
		return [file, { name: 'vs_ts_' + projectKey + '_' + fileKey,
			fileName: 'module-' + fileKey + '.vs', functions: [], imports: [], classes: [] }];
	}));
	const symbols = new Map();
	const signatures = new Map();
	const exports = [];
	const classRecords = new Map();
	const classExports = [];
	for (const node of declarations.classes.values()) {
		const module = records.get(node.getSourceFile());
		const info = declarations.classInfo(node);
		const scriptName = 'ts_class_' + digest(info.name);
		const record = { ...info, module, scriptName, qualified: module.name + '::' + scriptName };
		for (const member of info.members) {
			member.scriptName = (member.isStatic ? 'ts_static_' : 'ts_member_') + digest(member.name);
		}
		classRecords.set(node, record);
		module.classes.push(record);
	}
	const nativeType = (type, location) => {
		if (typeof type === 'string') return type;
		const record = classRecords.get(type);
		if (!record.exported)
		{
			unsupported(location, 'Export the class used by this public signature');
		}
		return { className: record.qualified.replace('::', '.') };
	};
	const manifestParameters = params => params.map(({ name, type, node }) => ({ name, type: nativeType(type, node.type) }));
	for (const type of classRecords.values())
	{
		if (type.exported) {
			classExports.push({
				source: type.node.getSourceFile().fileName, name: type.name,
				scriptName: nativeType(type.node).className,
				constructorParameters: type.constructor?.access === 'public' ?
					manifestParameters(type.constructor.parameters) : undefined,
				members: type.members.filter(member => member.access === 'public').map(member => {
					const entry = { kind: member.kind, name: member.name, scriptName: member.scriptName, static: member.isStatic };
					if (member.kind === 'field') {
						return { ...entry, type: nativeType(member.type, member.node.type ?? member.node.name), readOnly: member.readOnly };
					}
					if (member.kind !== 'method')
					{
						unsupported(member.node, 'Accessor translation is unsupported');
					}
					return { ...entry, parameters: manifestParameters(member.parameters),
						returnType: nativeType(member.returnType, member.node.type) };
				})
			});
		}
	}
	for (const [file, imports] of modules) {
		const record = records.get(file);
		for (const { node, target } of imports) {
			const clause = node.importClause;
			if (target.isDeclarationFile) {
				if (isTypeOnlyDeclarationImport(clause, checker))
				{
					continue;
				}
				unsupported(node, 'Declaration files can only be used by type-only imports in translation');
			}
			if (!clause || clause.name || !clause.namedBindings || !ts.isNamedImports(clause.namedBindings) ||
				node.attributes)
			{
				unsupported(node, 'Only named project imports are supported');
			}
			record.imports.push({ node, module: records.get(target) });
		}
		let inDirectivePrologue = true;
		for (const node of file.statements) {
			if (inDirectivePrologue && ts.isExpressionStatement(node) && ts.isStringLiteral(node.expression) &&
				node.expression.text === 'use strict')
			{
				continue;
			}
			inDirectivePrologue = false;
			if (ts.isImportDeclaration(node) || ts.isEmptyStatement(node) || ts.isClassDeclaration(node) ||
				ts.isTypeAliasDeclaration(node) || ts.isInterfaceDeclaration(node) ||
				(ts.isExportDeclaration(node) && !node.moduleSpecifier &&
					node.exportClause && ts.isNamedExports(node.exportClause) && !node.exportClause.elements.length))
			{
				continue;
			}
			if (!ts.isFunctionDeclaration(node) || !node.name) {
				unsupported(node, 'Expected a named function, class or import at module scope');
			}
			const signature = {
				...declarations.signature(node, { allowedModifiers: [K.ExportKeyword] }),
				name: node.name.text, exported: hasModifier(node, K.ExportKeyword)
			};
			const name = 'ts_function_' + digest(signature.name);
			const qualified = record.name + '::' + name;
			const id = symbolOf(checker, node.name);
			if (symbols.has(id))
			{
				unsupported(node, 'Function overloads are not supported by the transpiler');
			}
			symbols.set(id, qualified);
			signatures.set(id, signature);
			record.functions.push({ node, signature, name });
			if (signature.exported)
			{
				exports.push({
					source: file.fileName, module: record.fileName, name: signature.name, scriptName: qualified.replace('::', '.'),
					parameters: manifestParameters(signature.parameters),
					returnType: nativeType(signature.returnType, node.type)
				});
			}
		}
	}
	return {
		entry: records.get(source).fileName,
		modules: Array.from(records.values(), record => emitModule(record, symbols, signatures, checker, declarations, classRecords)),
		exports, classes: classExports
	};
}
