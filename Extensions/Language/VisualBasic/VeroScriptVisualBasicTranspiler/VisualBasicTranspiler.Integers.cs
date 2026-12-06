// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Globalization;
using System.Numerics;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Operations;

namespace VeroScript.VisualBasic;

public static partial class VisualBasicTranspiler
{
	private sealed partial class Emitter
	{
		private readonly SortedDictionary<string, string> helpers = new(StringComparer.Ordinal);
		private const string Overflow = "throw \"Visual Basic integer overflow.\";";

		private readonly record struct IntegerType(string ScriptType, string Suffix, int Bits, bool Signed)
		{
			internal BigInteger Min => Signed ? -(BigInteger.One << (Bits - 1)) : BigInteger.Zero;
			internal BigInteger Max => (BigInteger.One << (Signed ? Bits - 1 : Bits)) - BigInteger.One;
			internal string MinLiteral => IntegerLiteral(Min.ToString(CultureInfo.InvariantCulture), Signed);
			internal string MaxLiteral => IntegerLiteral(Max.ToString(CultureInfo.InvariantCulture), Signed);
			internal string WideType => Signed ? "int64" : "uint64";
		}

		private static bool TryInteger(SpecialType type, out IntegerType integer)
		{
			integer = type switch
			{
				SpecialType.System_SByte => new("int8", "i8", 8, true),
				SpecialType.System_Byte => new("uint8", "u8", 8, false),
				SpecialType.System_Int16 => new("int16", "i16", 16, true),
				SpecialType.System_UInt16 or SpecialType.System_Char => new("uint16", "u16", 16, false),
				SpecialType.System_Int32 => new("int", "i32", 32, true),
				SpecialType.System_UInt32 => new("unsigned int", "u32", 32, false),
				SpecialType.System_Int64 => new("int64", "i64", 64, true),
				SpecialType.System_UInt64 => new("uint64", "u64", 64, false),
				_ => default
			};
			return integer.Bits != 0;
		}

		private static string IntegerLiteral(string value, bool signed) =>
			value == "-9223372036854775808" ? "(-9223372036854775807L - 1L)" : value + (signed ? "L" : "UL");

		private string Helper(string name, string body)
		{
			helpers.TryAdd(name, body);
			return "vbgen_support::" + name;
		}

		private void EmitHelpers()
		{
			if (helpers.Count == 0) return;
			WriteLine("namespace vbgen_support");
			WriteLine("{");
			++indentation;
			foreach (string helper in helpers.Values)
			{
				WriteLine(helper);
			}
			--indentation;
			WriteLine("}");
		}

		private string ToBits(string value, IntegerType type)
		{
			if (!type.Signed) return Coerce("uint64", value);
			string helper = Helper("bits", "uint64 bits(int64 value) { if (value >= 0L) return to_uint64(value); "
				+ "return to_uint64((value + 9223372036854775807L) + 1L) + 9223372036854775808UL; }");
			return helper + "(" + Coerce("int64", value) + ")";
		}

		private string FromBits(string value, IntegerType type)
		{
			if (!type.Signed && type.Bits == 64) return value;
			string name = "from_" + type.Suffix;
			string body;
			if (type.Bits == 64)
			{
				body = "if (value <= 9223372036854775807UL) return to_int64(value); "
					+ "return (to_int64(value - 9223372036854775808UL) - 9223372036854775807L) - 1L;";
			}
			else
			{
				ulong modulus = 1UL << type.Bits;
				body = FormattableString.Invariant($"uint64 low = value & {modulus - 1}UL; ");
				string result = type.Signed
					? FormattableString.Invariant($"(low < {modulus / 2}UL ? to_int64(low) : to_int64(low) - {modulus}L)")
					: "low";
				body += "return " + Coerce(type.ScriptType, result) + ";";
			}
			return Helper(name, $"{type.ScriptType} {name}(uint64 value) {{ {body} }}") + $"({value})";
		}

		private string ConvertInteger(string value, IntegerType source, IntegerType target, bool check)
		{
			if (source.Min >= target.Min && source.Max <= target.Max) return Coerce(target.ScriptType, value);
			if (!check) return FromBits(ToBits(value, source), target);

			string name = "convert_" + source.Suffix + "_" + target.Suffix;
			var guards = new List<string>(2);
			if (source.Min < target.Min)
			{
				guards.Add("value < " + IntegerLiteral(target.Min.ToString(CultureInfo.InvariantCulture), source.Signed));
			}
			if (source.Max > target.Max)
			{
				guards.Add("value > " + IntegerLiteral(target.Max.ToString(CultureInfo.InvariantCulture), source.Signed));
			}
			return Helper(name, $"{target.ScriptType} {name}({source.ScriptType} value) {{ if ({string.Join(" || ", guards)}) {Overflow} "
				+ "return " + Coerce(target.ScriptType, "value") + "; }") + $"({value})";
		}

		private static bool IsIntegerOperator(BinaryOperatorKind kind) =>
			kind is BinaryOperatorKind.Add or BinaryOperatorKind.Subtract or BinaryOperatorKind.Multiply
				or BinaryOperatorKind.IntegerDivide or BinaryOperatorKind.Remainder
				or BinaryOperatorKind.And or BinaryOperatorKind.Or or BinaryOperatorKind.ExclusiveOr
				or BinaryOperatorKind.LeftShift or BinaryOperatorKind.RightShift;

		private string BinaryInteger(BinaryOperatorKind kind, IntegerType type, string left, string right, bool check)
		{
			string op = Token(kind);
			if (kind is BinaryOperatorKind.LeftShift or BinaryOperatorKind.RightShift)
			{
				string amount = "(" + right + " & " + (type.Bits - 1).ToString(CultureInfo.InvariantCulture) + ")";
				return kind == BinaryOperatorKind.LeftShift
					? FromBits(Infix(ToBits(left, type), "<<", amount), type)
					: Coerce(type.ScriptType, Infix(left, ">>", amount));
			}
			if (kind is BinaryOperatorKind.And or BinaryOperatorKind.Or or BinaryOperatorKind.ExclusiveOr
				|| !check && kind is BinaryOperatorKind.Add or BinaryOperatorKind.Subtract or BinaryOperatorKind.Multiply)
			{
				return FromBits(Infix(ToBits(left, type), op, ToBits(right, type)), type);
			}

			bool division = kind is BinaryOperatorKind.IntegerDivide or BinaryOperatorKind.Remainder;
			string checks;
			if (division)
			{
				string zero = type.Signed ? "0L" : "0UL";
				checks = $"if (b == {zero}) throw \"Visual Basic division by zero.\"; ";
				if (type.Signed && (type.Bits >= 32 || check && kind == BinaryOperatorKind.IntegerDivide))
				{
					checks += $"if (a == {type.MinLiteral} && b == -1) {Overflow} ";
				}
			}
			else
			{
				checks = $"if ({OverflowCondition(kind, type)}) {Overflow} ";
			}

			string operation = kind switch
			{
				BinaryOperatorKind.Add => "add",
				BinaryOperatorKind.Subtract => "sub",
				BinaryOperatorKind.Multiply => "mul",
				BinaryOperatorKind.IntegerDivide => check ? "checked_div" : "div",
				_ => "mod"
			};
			string name = operation + "_" + type.Suffix;
			string calculation = Infix("a", op, "b");
			string result = division && !check && type.Bits < 32 && kind == BinaryOperatorKind.IntegerDivide
				? FromBits(ToBits(calculation, new("int64", "i64", 64, true)), type)
				: Coerce(type.ScriptType, calculation);
			string helper = Helper(name, $"{type.ScriptType} {name}({type.WideType} a, {type.WideType} b) {{ {checks}return {result}; }}");
			return helper + $"({Coerce(type.WideType, left)}, {Coerce(type.WideType, right)})";
		}

		private static string OverflowCondition(BinaryOperatorKind kind, IntegerType type)
		{
			string min = type.MinLiteral;
			string max = type.MaxLiteral;
			if (!type.Signed)
			{
				return kind switch
				{
					BinaryOperatorKind.Add => $"a > {max} - b",
					BinaryOperatorKind.Subtract => "a < b",
					_ => $"b != 0UL && a > {max} / b"
				};
			}
			return kind switch
			{
				BinaryOperatorKind.Add => $"(b > 0 && a > {max} - b) || (b < 0 && a < {min} - b)",
				BinaryOperatorKind.Subtract => $"(b < 0 && a > {max} + b) || (b > 0 && a < {min} + b)",
				_ => $"(a > 0 && (b > 0 ? a > {max} / b : b < {min} / a)) || "
					+ $"(a < 0 && (b > 0 ? a < {min} / b : b < 0 && a < {max} / b))"
			};
		}
	}
}
