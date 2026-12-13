// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.transpiler;

/** Java signed arithmetic wraps; Vero signed arithmetic is checked. Keep the conversion explicit. */
final class JavaArithmetic {
	static final String PREFIX = "vs_java_generated_";
	static String source() {
		StringBuilder result = new StringBuilder("""
			unsigned int __vs_java_bits(int x) { return x >= 0 ? cast<unsigned int>(x) : 2147483648u + cast<unsigned int>(x - (-2147483647 - 1)); }
			int __vs_java_signed(unsigned int x) { return x <= 2147483647u ? cast<int>(x) : (-2147483647 - 1) + cast<int>(x - 2147483648u); }
			uint64 __vs_java_bits(int64 x) { return x >= 0i64 ? cast<uint64>(x) : 9223372036854775808u64 + cast<uint64>(x - (-9223372036854775807i64 - 1i64)); }
			int64 __vs_java_signed(uint64 x) { return x <= 9223372036854775807u64 ? cast<int64>(x) : (-9223372036854775807i64 - 1i64) + cast<int64>(x - 9223372036854775808u64); }
			int __vs_java_to_int(int64 x) { return __vs_java_signed(cast<unsigned int>(__vs_java_bits(x) & 4294967295u64)); }
			int8 __vs_java_to_byte(int64 x) {
				int bits = cast<int>(__vs_java_bits(x) & 255u64);
				return cast<int8>(bits < 128 ? bits : bits - 256);
			}
			int16 __vs_java_to_short(int64 x) {
				int bits = cast<int>(__vs_java_bits(x) & 65535u64);
				return cast<int16>(bits < 32768 ? bits : bits - 65536);
			}
			uint16 __vs_java_to_char(int64 x) { return cast<uint16>(__vs_java_bits(x) & 65535u64); }
			T __vs_java_discard_then<R, T>(R ignored, T value) { return value; }
			array<T> __vs_java_array<T>(int count, T initial) {
				array<T> values = array<T>{};
				values.reserve(count);
				for (int index = 0; index < count; index += 1) values.push(initial);
				return values;
			}
			""");
		for (String type : new String[]{"int", "int64"}) {
			for (String[] operation : new String[][]{{"add", "+"}, {"sub", "-"}, {"mul", "*"}, {"and", "&"}, {"or", "|"}, {"xor", "^"}})
				result.append(type).append(" __vs_java_").append(operation[0]).append('(').append(type).append(" a, ").append(type).append(" b) { return __vs_java_signed(__vs_java_bits(a) ").append(operation[1]).append(" __vs_java_bits(b)); }\n");
			String min = type.equals("int") ? "(-2147483647 - 1)" : "(-9223372036854775807i64 - 1i64)";
			String one = type.equals("int") ? "1" : "1i64";
			result.append(type).append(" __vs_java_div(").append(type).append(" a, ").append(type).append(" b) { return a == ").append(min).append(" && b == -").append(one).append(" ? ").append(min).append(" : a / b; }\n");
			result.append(type).append(" __vs_java_mod(").append(type).append(" a, ").append(type).append(" b) { return a == ").append(min).append(" && b == -").append(one).append(" ? ").append(type.equals("int") ? "0" : "0i64").append(" : a % b; }\n");
			result.append(type).append(" __vs_java_step(").append(type).append("& x, bool post, ").append(type).append(" delta) { ").append(type).append(" old = x; x = __vs_java_add(x, delta); return post ? old : x; }\n");
			String mask = type.equals("int") ? "31i64" : "63i64";
			result.append(type).append(" __vs_java_shl(").append(type).append(" x, int64 n) { return __vs_java_signed(__vs_java_bits(x) << (n & ").append(mask).append(")); }\n");
			result.append(type).append(" __vs_java_shr(").append(type).append(" x, int64 n) { return x >> (n & ").append(mask).append("); }\n");
			result.append(type).append(" __vs_java_ushr(").append(type).append(" x, int64 n) { return __vs_java_signed(__vs_java_bits(x) >> (n & ").append(mask).append(")); }\n");
		}
		result.append("""
			bool __vs_java_and(bool a, bool b) { return a && b; }
			bool __vs_java_or(bool a, bool b) { return a || b; }
			bool __vs_java_xor(bool a, bool b) { return a != b; }
			""");
		return result.toString().replace("__vs_java_", PREFIX);
	}
	private JavaArithmetic() {}
}
