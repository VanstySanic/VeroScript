// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const path = require('node:path').posix;
const { readFrontend, SourceError, identifier } = require('./frontend.cjs');

const scalars = new Map([
	['number', 'double'], ['boolean', 'bool'], ['string', 'string'], ['void', 'void'],
	['int8', 'int8'], ['uint8', 'uint8'], ['int16', 'int16'], ['uint16', 'uint16'],
	['int', 'int'], ['int32', 'int'], ['uint32', 'unsigned int'], ['int64', 'int64'], ['uint64', 'uint64'],
	['float', 'float'], ['double', 'double'],
]);
const fixedWideIntegers = new Set(['int64', 'uint64']);
const integerTypes = new Set(['int8', 'uint8', 'int16', 'uint16', 'int', 'int32', 'uint32', 'int64', 'uint64']);
const strictComparables = new Set(['number', 'bigint', 'boolean', 'string', 'null']);
const arithmetic = new Set(['+', '-', '*', '/', '%', '+=', '-=', '*=']);
const orderedComparisons = new Set(['<', '<=', '>', '>=']);
const binary = new Map([
	['+', '+'], ['-', '-'], ['*', '*'], ['/', '/'], ['%', '%'], ['<', '<'], ['<=', '<='], ['>', '>'], ['>=', '>='],
	['===', '=='], ['!==', '!='], ['&&', '&&'], ['||', '||'], ['=', '='], ['+=', '+='], ['-=', '-='], ['*=', '*='],
]);

function quote(value) {
	if (Buffer.from(value).toString('utf8') !== value)
	{
		throw new TypeError('Unpaired UTF-16 surrogates are outside the script subset');
	}
	return '"' + value.replace(/["\\\x00-\x1f\x7f]/gu, character => {
		if (character === '"' || character === '\\') return '\\' + character;
		return '\\x' + character.charCodeAt(0).toString(16).padStart(2, '0');
	}) + '"';
}

function relativeSource(file) {
	const normalized = path.normalize(file.replaceAll('\\', '/'));
	if (!/\.(?:js|mjs|cjs)$/u.test(normalized) || normalized.startsWith('../') ||
		path.isAbsolute(normalized) || normalized.includes(':') || normalized.includes('\0')) {
		throw new TypeError('Expected a project-relative JavaScript file path');
	}
	return normalized;
}

function emit(context, resolveImports, namespace) {
	const { ts, file, info, simple, name, location, fail, module } = context;
	const k = ts.SyntaxKind;
	const lines = [];
	const sourceMap = [];
	const declarations = new Map(module.declarations.map(item => [item.name, item]));
	const classes = new Map(module.declarations.filter(item => item.kind === 'class').map(item => [item.name, item]));
	const imports = new Map();
	const references = new WeakMap();
	const scopes = [];
	let ownerClass;
	let globalBindings;
	let initializingGlobal = false;
	let usesArrayIndexHelper = false;
	const arrayWriteHelpers = new Map();

	function line(text, depth, node) {
		lines.push('\t'.repeat(depth) + text);
		if (node)
		{
			sourceMap.push({ generatedLine: lines.length, source: location(node) });
		}
	}
	for (const imported of module.imports) {
		const target = resolveImports(imported);
		if (!target)
		{
			throw new SourceError('VJS2001', 'Cannot resolve ' + imported.specifier, imported.location);
		}
		line('import ' + quote(target.path) + ';', 0);
		for (const binding of imported.names) {
			const declaration = target.declarations.find(item => item.exported && item.name === binding.imported);
			if (!declaration)
			{
				throw new SourceError('VJS2002', 'Missing export ' + binding.imported, imported.location);
			}
			if (imports.has(binding.local) || module.declarations.some(item => item.name === binding.local))
			{
				throw new SourceError('VJS2002', 'Duplicate import name ' + binding.local, imported.location);
			}
			imports.set(binding.local, { name: target.namespace + '::' + binding.imported, declaration });
		}
	}
	function binding(value) {
		for (let index = scopes.length - 1; index >= 0; --index) {
			const scope = scopes[index];
			if (scope.has(value)) return { scope, entry: scope.get(value) };
		}
		return {};
	}
	function local(value) {
		return binding(value).entry !== undefined;
	}
	function symbol(value, node) {
		const { scope, entry } = binding(value);
		if (entry && !entry.ready && (scope !== globalBindings || initializingGlobal))
		{
			fail(node, 'Cannot read a binding before its initialization', 'VJS2005');
		}
		return entry ? value : imports.get(value)?.name ?? value;
	}
	function scriptType(type, node) {
		if (!type)
		{
			fail(node, 'An explicit @type is required when the initializer type is ambiguous', 'VJS2003');
		}
		if (type.name === 'Array' && type.arguments?.length === 1)
		{
			return 'array<' + scriptType(type.arguments[0], node) + '>';
		}
		if (type.arguments?.length)
		{
			fail(node, 'Unsupported type arguments for ' + type.name);
		}
		const imported = imports.get(type.name);
		if (imported?.declaration.kind === 'class') return imported.name;
		if (type.name === 'bigint')
		{
			fail(node, 'JavaScript bigint has arbitrary precision. Use an explicit int64 or uint64 type for fixed-width storage', 'VJS2005');
		}
		if (scalars.has(type.name)) return scalars.get(type.name);
		if (classes.has(type.name)) return type.name;
		fail(node, 'Unknown script type ' + type.name);
	}
	function reference(node) {
		if (!references.has(node))
		{
			references.set(node, inferReference(node));
		}
		return references.get(node);
	}
	function inferReference(node) {
		if (ts.isIdentifier(node)) return binding(node.text).entry?.type;
		if (node.kind === k.ThisKeyword) return ownerClass && { name: ownerClass.name };
		if (node.kind === k.NullKeyword) return { name: 'null' };
		if (node.kind === k.TrueKeyword || node.kind === k.FalseKeyword) return { name: 'boolean' };
		if (ts.isNumericLiteral(node)) return { name: 'number' };
		if (ts.isBigIntLiteral(node)) return { name: 'bigint' };
		if (ts.isStringLiteralLike(node)) return { name: 'string' };
		if (ts.isParenthesizedExpression(node)) return reference(node.expression);
		if (ts.isNewExpression(node) && ts.isIdentifier(node.expression)) return { name: node.expression.text };
		if (ts.isPrefixUnaryExpression(node) || ts.isPostfixUnaryExpression(node))
		{
			return node.operator === k.ExclamationToken ? { name: 'boolean' } : reference(node.operand);
		}
		if (ts.isElementAccessExpression(node)) {
			const type = reference(node.expression);
			return type?.name === 'Array' ? type.arguments?.[0] : undefined;
		}
		if (ts.isPropertyAccessExpression(node)) {
			const receiver = reference(node.expression);
			return getMember(node, receiver)?.type;
		}
		if (ts.isCallExpression(node)) {
			const callee = node.expression;
			if (ts.isIdentifier(callee) && !local(callee.text))
			{
				return (imports.get(callee.text)?.declaration ?? declarations.get(callee.text))?.returns;
			}
			if (ts.isPropertyAccessExpression(callee))
			{
				return getMember(callee, reference(callee.expression))?.returns;
			}
		}
		if (ts.isConditionalExpression(node)) {
			const left = reference(node.whenTrue);
			const right = reference(node.whenFalse);
			return domain(left) === domain(right) ? left : undefined;
		}
		if (ts.isBinaryExpression(node)) {
			const operator = node.operatorToken.getText(file);
			if (operator === '===' || operator === '!==' || orderedComparisons.has(operator) || operator === '&&' || operator === '||')
			{
				return { name: 'boolean' };
			}
			const left = reference(node.left);
			const right = reference(node.right);
			if (operator === '=') return left;
			if (domain(left) === domain(right)) {
				if (arithmetic.has(operator) && left?.name === 'bigint' && fixedWideIntegers.has(right?.name))
				{
					return right;
				}
				return left;
			}
		}
	}
	function getMember(node, receiver) {
		const target = node.expression;
		const staticName = ts.isIdentifier(target) && !local(target.text) ? target.text : undefined;
		const typeName = receiver?.name ?? staticName;
		const owner = classes.get(typeName) ?? imports.get(typeName)?.declaration;
		const isStatic = receiver === undefined;
		return owner?.kind === 'class' ? owner.members.find(item =>
			item.name === node.name.text && Boolean(item.static) === isStatic) : undefined;
	}
	function domain(type) {
		const name = type?.name;
		if (name === 'bigint' || fixedWideIntegers.has(name)) return 'bigint';
		if (name === 'bool' || name === 'boolean') return 'boolean';
		if (name === 'string' || name === 'null') return name;
		if (name !== 'void' && scalars.has(name)) return 'number';
	}
	function nonzeroNumberLiteral(node) {
		if (ts.isParenthesizedExpression(node)) return nonzeroNumberLiteral(node.expression);
		if (ts.isPrefixUnaryExpression(node) && node.operator === k.MinusToken) return nonzeroNumberLiteral(node.operand);
		return ts.isNumericLiteral(node) && Number.isFinite(Number(node.text)) && Number(node.text) !== 0;
	}
	function integerLiteral(value, node) {
		if (value < -(1n << 63n) || value >= (1n << 63n))
		{
			fail(node, 'BigInt literal is outside the supported signed int64 range', 'VJS2005');
		}
		if (value === -(1n << 63n)) return '(-9223372036854775807i64 - 1i64)';
		return value + 'i64';
	}
	function unsignedOperand(node) {
		if (reference(node)?.name !== 'bigint') return expression(node);
		let literal = node;
		while (ts.isParenthesizedExpression(literal))
		{
			literal = literal.expression;
		}
		if (!ts.isBigIntLiteral(literal))
		{
			fail(node, 'A uint64 operand requires a nonnegative BigInt literal or an explicit uint64 expression', 'VJS2005');
		}
		const value = BigInt(literal.text.slice(0, -1));
		if (value >= (1n << 64n))
		{
			fail(node, 'BigInt literal exceeds uint64', 'VJS2005');
		}
		return value + 'u64';
	}
	function writable(node) {
		return ts.isIdentifier(node) || ts.isPropertyAccessExpression(node) || ts.isElementAccessExpression(node);
	}
	function arrayIndex(node) {
		let inner = node;
		while (ts.isParenthesizedExpression(inner))
		{
			inner = inner.expression;
		}
		if (ts.isNumericLiteral(inner) || (ts.isPrefixUnaryExpression(inner) && inner.operator === k.MinusToken && ts.isNumericLiteral(inner.operand)))
		{
			const raw = ts.isNumericLiteral(inner) ? Number(inner.text) : -Number(inner.operand.text);
			if (!Number.isInteger(raw) || raw < 0 || raw > 2147483647)
			{
				fail(node, 'Array index must be a non-negative 32-bit integer', 'VJS2005');
			}
			return String(raw);
		}
		const indexType = reference(node);
		if (indexType && integerTypes.has(indexType.name))
		{
			return expression(node);
		}
		if (domain(indexType) === 'number')
		{
			usesArrayIndexHelper = true;
			return 'vs_js_array_index(cast<double>(' + expression(node) + '))';
		}
		fail(node, 'Array index must be a number or integer', 'VJS2005');
	}
	function expression(node) {
		if (ts.isIdentifier(node)) return symbol(name(node), node);
		if (node.kind === k.ThisKeyword) return 'this';
		if (node.kind === k.TrueKeyword) return 'true';
		if (node.kind === k.FalseKeyword) return 'false';
		if (node.kind === k.NullKeyword) return 'nullptr';
		if (ts.isNumericLiteral(node)) {
			const value = Number(node.text);
			if (!Number.isFinite(value))
			{
				fail(node, 'Numeric literal is not finite');
			}
			const spelling = String(value);
			return /^[0-9]+$/u.test(spelling) ? spelling + '.0' : spelling;
		}
		if (ts.isBigIntLiteral(node)) return integerLiteral(BigInt(node.text.slice(0, -1)), node);
		if (ts.isStringLiteral(node) || ts.isNoSubstitutionTemplateLiteral(node)) {
			try { return quote(node.text); }
			catch (error)
			{
				fail(node, error.message);
			}
		}
		if (ts.isParenthesizedExpression(node)) return '(' + expression(node.expression) + ')';
		if (ts.isBinaryExpression(node)) {
			const operator = node.operatorToken.getText(file);
			if (!binary.has(operator))
			{
				fail(node.operatorToken, 'Unsupported operator ' + operator);
			}
			if (['=', '+=', '-=', '*='].includes(operator) && !writable(node.left))
			{
				fail(node.left, 'Expected an assignable expression');
			}
			let useUnsignedOperands = false;
			let castDivisionOperand = false;
			if (operator === '===' || operator === '!==' || arithmetic.has(operator) || orderedComparisons.has(operator)) {
				const leftType = reference(node.left);
				const rightType = reference(node.right);
				const lhs = domain(leftType);
				const rhs = domain(rightType);
				if (lhs === 'bigint' && rhs === 'bigint') {
					const leftFixed = fixedWideIntegers.has(leftType.name);
					const rightFixed = fixedWideIntegers.has(rightType.name);
					if (leftFixed && rightFixed && leftType.name !== rightType.name)
					{
						fail(node.operatorToken, 'Cannot mix int64 and uint64 operands', 'VJS2005');
					}
					if (arithmetic.has(operator) && !leftFixed && !rightFixed)
					{
						fail(node, 'BigInt arithmetic requires an explicitly typed int64 or uint64 operand', 'VJS2005');
					}
					useUnsignedOperands = leftType.name === 'uint64' || rightType.name === 'uint64';
				}
				if (operator === '===' || operator === '!==') {
					if (lhs !== rhs || !strictComparables.has(lhs))
					{
						fail(node, 'Strict comparison requires two values in the same known scalar domain', 'VJS2005');
					}
				}
				else if (orderedComparisons.has(operator))
				{
					if (lhs !== rhs || lhs !== 'number' && lhs !== 'bigint')
					{
						fail(node, 'Ordered comparison requires two numbers or two bigint values', 'VJS2005');
					}
				}
				else if (lhs !== rhs || lhs !== 'number' && lhs !== 'bigint' &&
					!(lhs === 'string' && (operator === '+' || operator === '+=')))
				{
					fail(node, 'Arithmetic requires two numbers or two bigint values; string concatenation requires two strings', 'VJS2005');
				}
				else if (lhs === 'number')
				{
					if (operator === '%' || operator === '/' && !nonzeroNumberLiteral(node.right))
					{
						fail(node, 'Number division requires a nonzero literal divisor, and remainder requires bigint operands', 'VJS2005');
					}
					castDivisionOperand = operator === '/';
				}
			}
			const emitOperand = useUnsignedOperands ? unsignedOperand : expression;
			if (['=', '+=', '-=', '*='].includes(operator) && ts.isElementAccessExpression(node.left) && !node.left.questionDotToken && !ts.isIdentifier(node.left.expression))
			{
				const receiverType = reference(node.left.expression);
				if (receiverType?.name !== 'Array')
				{
					fail(node.left, 'Element access requires a known Array receiver', 'VJS2005');
				}
				const helperTag = { '=': 'set', '+=': 'add_assign', '-=': 'sub_assign', '*=': 'mul_assign' }[operator];
				const helperName = 'vs_js_array_' + helperTag;
				arrayWriteHelpers.set(helperName, operator);
				return helperName + '(' + expression(node.left.expression) + ', ' + arrayIndex(node.left.argumentExpression) + ', ' + emitOperand(node.right) + ')';
			}
			const left = emitOperand(node.left);
			const right = emitOperand(node.right);
			if (castDivisionOperand) return '(cast<double>(' + left + ') / ' + right + ')';
			return '(' + left + ' ' + binary.get(operator) + ' ' + right + ')';
		}
		if (ts.isPrefixUnaryExpression(node) || ts.isPostfixUnaryExpression(node)) {
			const operators = new Map([[k.ExclamationToken, '!'], [k.MinusToken, '-'], [k.PlusPlusToken, '++'], [k.MinusMinusToken, '--']]);
			const operator = operators.get(node.operator);
			if (!operator)
			{
				fail(node, 'Unsupported unary operator');
			}
			if (node.operator === k.MinusToken && ts.isBigIntLiteral(node.operand))
			{
				return integerLiteral(-BigInt(node.operand.text.slice(0, -1)), node);
			}
			if (node.operator !== k.ExclamationToken && reference(node.operand)?.name === 'bigint')
			{
				fail(node, 'BigInt arithmetic requires an explicitly typed int64 or uint64 operand', 'VJS2005');
			}
			const operand = expression(node.operand);
			return '(' + (ts.isPrefixUnaryExpression(node) ? operator + operand : operand + operator) + ')';
		}
		if (ts.isConditionalExpression(node))
		{
			return '(' + expression(node.condition) + ' ? ' + expression(node.whenTrue) + ' : ' + expression(node.whenFalse) + ')';
		}
		if (ts.isPropertyAccessExpression(node) && !node.questionDotToken) {
			const target = node.expression;
			const isClass = ts.isIdentifier(target) && !local(target.text) &&
				(classes.has(target.text) || imports.get(target.text)?.declaration.kind === 'class');
			return expression(target) + (isClass ? '::' : '.') + name(node.name);
		}
		if (ts.isElementAccessExpression(node) && !node.questionDotToken)
		{
			const receiverType = reference(node.expression);
			if (receiverType?.name !== 'Array')
			{
				fail(node, 'Element access requires a known Array receiver', 'VJS2005');
			}
			return expression(node.expression) + '[' + arrayIndex(node.argumentExpression) + ']';
		}
		if (ts.isCallExpression(node) || ts.isNewExpression(node)) {
			if (node.questionDotToken || node.typeArguments || node.arguments?.some(ts.isSpreadElement))
			{
				fail(node, 'Optional, generic and spread calls are outside the typed subset');
			}
			const callee = node.expression;
			const isClass = ts.isIdentifier(callee) && !local(callee.text) &&
				(classes.has(callee.text) || imports.get(callee.text)?.declaration.kind === 'class');
			if (ts.isNewExpression(node) && !isClass)
			{
				fail(node, 'Construction requires a declared class');
			}
			if (ts.isCallExpression(node) && isClass)
			{
				fail(node, 'A class can only be invoked through new', 'VJS2005');
			}
			return expression(node.expression) + '(' + (node.arguments ?? []).map(expression).join(', ') + ')';
		}
		if (ts.isArrayLiteralExpression(node) && !node.elements.some(item => ts.isSpreadElement(item) || ts.isOmittedExpression(item)))
		{
			return '{' + node.elements.map(expression).join(', ') + '}';
		}
		fail(node, 'Unsupported expression ' + k[node.kind]);
	}
	function variableInfo(list, declarationNode = list) {
		if (!(list.flags & ts.NodeFlags.BlockScoped) || list.flags & ts.NodeFlags.Using || list.declarations.length !== 1)
		{
			fail(list, 'Use one let or const declaration with an initializer');
		}
		const item = list.declarations[0];
		if (item.type || !item.initializer)
		{
			fail(item, 'Use JSDoc and initialize the variable');
		}
		const binding = name(item.name);
		const type = simple(item, simple(declarationNode));
		const outputType = scriptType(type, item);
		const isConst = Boolean(list.flags & ts.NodeFlags.Const);
		if (isConst && !scalars.has(type.name))
		{
			fail(item, 'Use let for reference and container bindings');
		}
		return { item, binding, type, outputType, isConst };
	}
	function addVariable(scope, list, declarationNode) {
		const entry = variableInfo(list, declarationNode);
		if (scope.has(entry.binding))
		{
			fail(entry.item, 'Duplicate declaration ' + entry.binding);
		}
		scope.set(entry.binding, { ...entry, ready: false });
	}
	function blockBindings(statements) {
		const scope = new Map();
		for (const node of statements)
		{
			if (ts.isVariableStatement(node))
			{
				addVariable(scope, node.declarationList, node);
			}
		}
		return scope;
	}
	function variable(list) {
		const nameText = name(list.declarations[0].name);
		const entry = scopes.at(-1).get(nameText);
		const { item, outputType, isConst } = entry;
		const value = expression(item.initializer);
		entry.ready = true;
		return (isConst ? 'const ' : '') + outputType + ' ' + nameText + ' = ' + value;
	}
	function block(node, depth) {
		line('{', depth, node);
		const children = ts.isBlock(node) ? node.statements : [node];
		scopes.push(blockBindings(children));
		for (const child of children)
		{
			statement(child, depth + 1);
		}
		scopes.pop();
		line('}', depth);
	}
	function statement(node, depth) {
		if (ts.isBlock(node)) return block(node, depth);
		if (ts.isVariableStatement(node)) return line(variable(node.declarationList) + ';', depth, node);
		if (ts.isExpressionStatement(node)) return line(expression(node.expression) + ';', depth, node);
		if (ts.isReturnStatement(node)) return line('return' + (node.expression ? ' ' + expression(node.expression) : '') + ';', depth, node);
		if (ts.isIfStatement(node)) {
			line('if (' + expression(node.expression) + ')', depth, node);
			block(node.thenStatement, depth);
			if (node.elseStatement) { line('else', depth); block(node.elseStatement, depth); }
			return;
		}
		if (ts.isWhileStatement(node)) {
			line('while (' + expression(node.expression) + ')', depth, node);
			return block(node.statement, depth);
		}
		if (ts.isForStatement(node)) {
			const loop = new Map();
			if (node.initializer && ts.isVariableDeclarationList(node.initializer))
			{
				addVariable(loop, node.initializer);
			}
			scopes.push(loop);
			const init = node.initializer ? ts.isVariableDeclarationList(node.initializer) ? variable(node.initializer) :
				expression(node.initializer) : '';
			line('for (' + init + '; ' + (node.condition ? expression(node.condition) : 'true') + '; ' +
				(node.incrementor ? expression(node.incrementor) : '') + ')', depth, node);
			block(node.statement, depth);
			scopes.pop();
			return;
		}
		if ((ts.isBreakStatement(node) || ts.isContinueStatement(node)) && !node.label)
		{
			return line(ts.isBreakStatement(node) ? 'break;' : 'continue;', depth, node);
		}
		if (ts.isEmptyStatement(node)) return;
		fail(node, 'Unsupported statement ' + k[node.kind]);
	}
	function signature(node, data, constructor) {
		return (constructor ? '' : scriptType(data.returns, node) + ' ') + data.name + '(' + data.parameters.map(param =>
			scriptType(param.type, node) + ' ' + param.name).join(', ') + ')';
	}
	function callable(node, data, prefix, depth, constructor = false) {
		if (!node.body)
		{
			fail(node, 'Missing function body');
		}
		scopes.push(new Map(data.parameters.map(item => [item.name, { type: item.type, ready: true }])));
		line(prefix + signature(node, data, constructor), depth, node);
		block(node.body, depth);
		scopes.pop();
	}
	if (namespace)
	{
		line('namespace ' + namespace + ' {', 0);
	}
	const depth = namespace ? 1 : 0;
	globalBindings = blockBindings(file.statements);
	for (const [nameText, entry] of globalBindings)
	{
		if (declarations.has(nameText) || imports.has(nameText))
		{
			fail(entry.item, 'Duplicate declaration ' + nameText);
		}
	}
	scopes.push(globalBindings);
	for (const node of file.statements) {
		const data = info.get(node);
		const exported = data?.exported && (namespace || data.name !== 'main') ? 'export ' : '';
		if (ts.isFunctionDeclaration(node)) {
			callable(node, data, exported, depth);
		}
		else if (ts.isClassDeclaration(node))
		{
			if (data.extends)
			{
				fail(node, 'Class inheritance is outside the source transpiler subset');
			}
			line(exported + 'class ' + data.name + ' {', depth, node);
			line('public:', depth);
			ownerClass = data;
			for (const member of node.members) {
				const entry = info.get(member);
				if (entry.kind === 'field') {
					if (!member.initializer)
					{
						fail(member, 'The transpiler requires a field initializer');
					}
					line((entry.static ? 'static ' : '') + (entry.readOnly ? 'const ' : '') +
						scriptType(entry.type, member) + ' ' + entry.name + ' = ' + expression(member.initializer) + ';', depth + 1, member);
				}
				else if (entry.kind === 'method' || entry.kind === 'staticMethod' || entry.kind === 'constructor')
				{
					callable(member, entry, entry.static ? 'static ' : '', depth + 1, entry.kind === 'constructor');
				}
				else
				{
					fail(member, 'Accessor and private declarations are outside the source transpiler subset');
				}
			}
			ownerClass = undefined;
			line('};', depth);
		}
		else if (ts.isVariableStatement(node))
		{
			initializingGlobal = true;
			try { statement(node, depth); }
			finally
			{
				initializingGlobal = false;
			}
		}
	}
	scopes.pop();
	if (usesArrayIndexHelper)
	{
		line('int vs_js_array_index(double value) {', depth);
		line('assert(value >= 0.0 && value <= 2147483647.0, "Array index must be a non-negative integer");', depth + 1);
		line('int index = cast<int>(value);', depth + 1);
		line('assert(cast<double>(index) == value, "Array index must be an integer");', depth + 1);
		line('return index;', depth + 1);
		line('}', depth);
	}
	for (const [helperName, operator] of arrayWriteHelpers)
	{
		line('template <typename T>', depth);
		line('T ' + helperName + '(array<T> target, int index, T value) {', depth);
		line('target[index] ' + operator + ' value;', depth + 1);
		line('return target[index];', depth + 1);
		line('}', depth);
	}
	if (namespace)
	{
		line('}', 0);
	}
	return { source: lines.join('\n') + '\n', sourceMap };
}

function transpileSource(source, options = {}) {
	const context = readFrontend(source, options);
	if (options.moduleName !== undefined && !identifier.test(options.moduleName))
	{
		throw new TypeError('Invalid module name');
	}
	return emit(context, () => undefined, options.moduleName);
}

function transpileProject(inputs, entry, options = {}) {
	const entryPath = relativeSource(entry);
	const files = new Map();
	for (const item of inputs) {
		const file = relativeSource(item.path);
		if (files.has(file))
		{
			throw new TypeError('Duplicate source file ' + file);
		}
		files.set(file, readFrontend(item.source, { ...options, fileName: file }));
	}
	if (!files.has(entryPath))
	{
		throw new TypeError('Missing project entry ' + entryPath);
	}
	const outputs = new Map();
	[...files.keys()].sort().forEach((file, index) => {
		const output = file.replace(/\.(?:js|mjs|cjs)$/u, '.vs');
		if ([...outputs.values()].some(item => item.path === output))
		{
			throw new TypeError('Duplicate output ' + output);
		}
		outputs.set(file, { path: output, namespace: file === entryPath ? '' : 'jsModule' + index });
	});
	const visiting = new Set();
	const visited = new Set();
	function traverse(file) {
		if (visited.has(file)) return;
		visiting.add(file);
		const context = files.get(file);
		const output = outputs.get(file);
		const result = emit(context, imported => {
			let target;
			try { target = relativeSource(path.join(path.dirname(file), imported.specifier)); }
			catch
			{
				return undefined;
			}
			if (!files.has(target)) return undefined;
			if (visiting.has(target))
			{
				throw new SourceError('VJS2004', 'Circular JavaScript import', imported.location);
			}
			traverse(target);
			const resolved = outputs.get(target);
			return { ...resolved, path: path.relative(path.dirname(output.path), resolved.path),
				declarations: files.get(target).module.declarations };
		}, output.namespace);
		Object.assign(output, result);
		visiting.delete(file);
		visited.add(file);
	}
	traverse(entryPath);
	return { entry: outputs.get(entryPath).path, files: [...visited].map(file => outputs.get(file)) };
}

module.exports = { transpileSource, transpileProject };
