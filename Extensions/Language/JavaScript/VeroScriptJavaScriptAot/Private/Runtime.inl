// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

R"JS('use strict';

class Real {
	constructor(value) { this.value = value; }
}
class ScriptExit {
	constructor(code) { this.code = code; }
}
function condition(value) {
	if (typeof value !== 'boolean') throw new TypeError('Expected a boolean condition');
	return value;
}
function signed32(value) {
	if (!Number.isInteger(value) || value < -2147483648 || value > 2147483647)
		throw new RangeError('VeroScript int overflow');
	return value === 0 ? 0 : value;
}
function signed64(value) {
	if (value < -9223372036854775808n || value > 9223372036854775807n)
		throw new RangeError('VeroScript int64 overflow');
	return value;
}
function calculation(op, a, b) {
	const real = a instanceof Real || b instanceof Real;
	const wide = !real && (typeof a === 'bigint' || typeof b === 'bigint');
	if (typeof a === 'boolean' || typeof b === 'boolean' || a === null || b === null) {
		if (op === '==') return a === b;
		if (op === '!=') return a !== b;
		throw new TypeError('Unsupported scalar operands');
	}
	if (typeof a === 'string' || typeof b === 'string') {
		if (typeof a !== 'string' || typeof b !== 'string')
			throw new TypeError('Expected two VeroScript strings');
		if (op === '+') return a + b;
		if (op === '==') return a === b;
		if (op === '!=') return a !== b;
		throw new TypeError('Comparison operands must be numeric');
	} else if (real) {
		a = a instanceof Real ? a.value : Number(a);
		b = b instanceof Real ? b.value : Number(b);
	} else if (wide) {
		a = BigInt(a);
		b = BigInt(b);
	}
	switch (op) {
	case '==': return a === b;
	case '!=': return a !== b;
	case '<': return a < b;
	case '<=': return a <= b;
	case '>': return a > b;
	case '>=': return a >= b;
	}
	let value;
	switch (op) {
	case '+': value = a + b; break;
	case '-': value = a - b; break;
	case '*': value = a * b; break;
	case '/':
		if (b === 0 || b === 0n) throw new RangeError('VeroScript division by zero');
		value = wide || real ? a / b : Math.trunc(a / b);
		break;
	case '%':
		if (real) throw new TypeError('Modulo is only defined for integers');
		if (b === 0 || b === 0n) throw new RangeError('VeroScript division by zero');
		if ((a === -2147483648 && b === -1) || (a === -9223372036854775808n && b === -1n))
			throw new RangeError('VeroScript integer overflow');
		value = a % b;
		break;
	default: throw new TypeError('Unknown VeroScript scalar operation');
	}
	return real ? new Real(value) : wide ? signed64(value) : signed32(value);
}
function negate(value) {
	if (value instanceof Real) return new Real(-value.value);
	return typeof value === 'bigint' ? signed64(-value) : signed32(-value);
}
function binary(stack, op) {
	const right = stack.pop();
	stack.push(calculation(op, stack.pop(), right));
}
function convert(value, type) {
	const number = value instanceof Real ? value.value : typeof value === 'boolean' ? Number(value) : value;
	if (!['number', 'bigint'].includes(typeof number)) throw new TypeError('Expected a numeric conversion');
	if (type === 'double') return value instanceof Real ? value : new Real(Number(number));
	if (type === 'int64') return signed64(BigInt(typeof number === 'number' ? Math.trunc(number) : number));
	return signed32(typeof number === 'bigint' ? Number(number) : Math.trunc(number));
}
function length(value) {
	if (typeof value !== 'string') throw new TypeError('Expected a VeroScript string');
	return BigInt(value.length);
}
function realText(value) {
	const bits = new DataView(new ArrayBuffer(8));
	bits.setFloat64(0, value);
	const encoded = bits.getBigUint64(0);
	const sign = encoded >> 63n ? '-' : '';
	if (Number.isNaN(value)) return sign + 'nan';
	if (!Number.isFinite(value)) return sign + 'inf';
	if (value === 0) return sign + '0';

	// Match the Core stream's defaultfloat with 15 significant digits and
	// nearest-even rounding using the exact binary64 rational.
	const exponent = Number((encoded >> 52n) & 0x7ffn);
	const exponent2 = exponent === 0 ? -1074 : exponent - 1075;
	let numerator = (encoded & ((1n << 52n) - 1n)) | (exponent === 0 ? 0n : 1n << 52n);
	let denominator = 1n;
	if (exponent2 < 0) denominator <<= BigInt(-exponent2);
	else numerator <<= BigInt(exponent2);
	const powerOfTen = exp => 10n ** BigInt(exp);
	let exponent10 = Number(Math.abs(value).toExponential().split('e')[1]);
	const belowPower = exponent10 < 0 ? numerator * powerOfTen(-exponent10) < denominator :
		numerator < denominator * powerOfTen(exponent10);
	if (belowPower) --exponent10;
	const shift = 14 - exponent10;
	if (shift >= 0) numerator *= powerOfTen(shift);
	else denominator *= powerOfTen(-shift);
	let rounded = numerator / denominator;
	const twiceRemainder = 2n * (numerator % denominator);
	if (twiceRemainder > denominator || twiceRemainder === denominator && (rounded & 1n)) ++rounded;
	if (rounded === 1000000000000000n) { rounded /= 10n; ++exponent10; }
	const digits = rounded.toString().replace(/0+$/u, '');
	if (exponent10 < -4 || exponent10 >= 15)
		return sign + digits[0] + (digits.length > 1 ? '.' + digits.slice(1) : '') +
			'e' + (exponent10 < 0 ? '-' : '+') + String(Math.abs(exponent10)).padStart(2, '0');
	const point = exponent10 + 1;
	if (point <= 0) return sign + '0.' + '0'.repeat(-point) + digits;
	if (point >= digits.length) return sign + digits + '0'.repeat(point - digits.length);
	return sign + digits.slice(0, point) + '.' + digits.slice(point);
}
function print(value, stream) {
	const text = value instanceof Real ? realText(value.value) : value === null ? 'nullptr' : String(value);
	stream.write(Buffer.from(text + '\n', 'latin1'));
}
)JS"
