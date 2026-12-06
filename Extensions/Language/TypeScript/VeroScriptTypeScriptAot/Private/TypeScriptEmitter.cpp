// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "TypeScriptEmitter.h"

#include <VeroScriptAst.h>
#include <VeroScriptStandardLibraryServices.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace
{
	using namespace VeroScript;

	enum class EScalar { Int, Double, Bool, String, Void, Class };

	struct FType
	{
		EScalar Kind;
		const FClassDecl* Class = nullptr;

		FType(EScalar InKind, const FClassDecl* InClass = nullptr) : Kind(InKind), Class(InClass) {}
		friend bool operator==(FType A, FType B) { return A.Kind == B.Kind && A.Class == B.Class; }
		friend bool operator!=(FType A, FType B) { return !(A == B); }
	};

	[[noreturn]] void Fail(const FSourceLocation& Location, const std::string& Message)
	{
		throw std::runtime_error(std::string(Location.FileLabel) + ":" + std::to_string(Location.Line) + ":" +
		    std::to_string(Location.Column) + ": " + Message);
	}

	EScalar Scalar(std::string_view Type, const FSourceLocation& Location)
	{
		if (Type == "int" || Type == "int32") return EScalar::Int;
		if (Type == "double") return EScalar::Double;
		if (Type == "bool") return EScalar::Bool;
		if (Type == "string") return EScalar::String;
		if (Type == "void") return EScalar::Void;
		Fail(Location, "TypeScript AOT does not support type " + std::string(Type));
	}

	std::string_view TypeScriptType(EScalar Type)
	{
		switch (Type)
		{
		case EScalar::Int:
		case EScalar::Double: return "number";
		case EScalar::Bool: return "boolean";
		case EScalar::String: return "string";
		case EScalar::Void: return "void";
		case EScalar::Class:
			{
				break;
			}
		default:
			{
				break;
			}
		}
		throw std::logic_error("unknown scalar type");
	}

	std::string Quote(std::string_view Text)
	{
		std::string Result = "\"";
		for (const auto Byte : Text)
		{
			if (Byte == '"' || Byte == '\\')
			{
				Result += '\\';
			}
			if (static_cast<unsigned char>(Byte) < 32)
			{
				const auto Index = static_cast<unsigned char>(Byte);
				Result += "\\u00";
				Result += "0123456789abcdef"[Index / 16];
				Result += "0123456789abcdef"[Index % 16];
			}
			else
			{
				Result += Byte;
			}
		}
		return Result + '"';
	}

	struct FValue
	{
		std::string Code;
		FType Type;
	};

	void Require(const FValue& Value, FType Type, const FSourceLocation& Location)
	{
		if (Value.Type == Type || (Type == EScalar::Double && Value.Type == EScalar::Int)) return;
		Fail(Location, "unsupported implicit conversion in TypeScript AOT");
	}

	bool Numeric(FType Type)
	{
		return Type == EScalar::Int || Type == EScalar::Double;
	}

	struct FFunction
	{
		const FFunctionDecl* Declaration;
		std::string Name;
		FType Result;
	};

	struct FClass
	{
		const FClassDecl* Declaration;
		std::string Name;
		std::unordered_map<std::string, const FFieldDecl*> Fields;
		std::unordered_map<std::string, const FMethodDecl*> Methods;
	};

	class FEmitter
	{
	public:
		explicit FEmitter(const FProgram& Program)
		{
			if (!Program.Imports.empty() || !Program.Namespaces.empty() || !Program.UsingNamespaces.empty() ||
			    !Program.Structs.empty() || !Program.Interfaces.empty() ||
			    !Program.Enums.empty() || !Program.TypeAliases.empty() || !Program.TopLevelStatements.empty())
			{
				Fail({Program.EntryModulePath, 1, 1}, "TypeScript AOT supports one module containing functions and plain classes");
			}
			for (const auto& Decl : Program.Classes)
			{
				if (Decl.bIsStatic || Decl.bPrecompiledPackage || !Decl.TypeParams.empty() ||
				    !Decl.TemplateParameters.GetParameters().empty() || !Decl.BaseTypeNames.empty() ||
				    !Decl.InterfaceTypeNames.empty() || Decl.Destructor || Decl.ClassDefaults || !Decl.UsingMembers.empty() ||
				    !Decl.Friends.empty() || Decl.Constructors.size() > 1 || !PlainName(Decl.Name))
				{
					Fail(Decl.Location, "TypeScript AOT requires a non-generic class without inheritance or a destructor");
				}
				ClassesByName.emplace(Decl.Name, Classes.size());
				Classes.push_back({&Decl, "vs_class_" + std::to_string(Classes.size()), {}, {}});
			}
			for (auto& Class : Classes)
			{
				ValidateClass(Class);
			}
			for (const auto& Decl : Program.Functions)
			{
				if (!Decl.Body || Decl.bDeleted || Decl.bConstexpr || Decl.bPrecompiledPackage ||
				    !Decl.TypeParams.empty() || !Decl.TemplateParameters.GetParameters().empty() ||
				    !Decl.Bounds.empty() || !PlainName(Decl.Name))
				{
					Fail(Decl.Location, "TypeScript AOT requires a plain non-generic function");
				}
				FFunction Function{&Decl, "vs_fn_" + std::to_string(Functions.size()), Type(Decl.ReturnType, Decl.Location)};
				if (!ByName.emplace(Decl.Name, Functions.size()).second)
				{
					Fail(Decl.Location, "TypeScript AOT does not support overloads");
				}
				Functions.push_back(std::move(Function));
			}
		}

		std::string Emit()
		{
			for (const auto& Class : Classes)
			{
				EmitClass(Class);
			}
			for (const auto& Function : Functions)
			{
				const auto& Decl = *Function.Declaration;
				Scopes.emplace_back();
				std::vector<std::string> Prologue;
				const auto Params = Parameters(Decl.Parameters, Decl.Location, Prologue);
				Line("function " + Function.Name + "(" + Params + "): " + JsType(Function.Result) + " {");
				CallableBody(*Decl.Body, Function.Result, Prologue);
				Scopes.pop_back();
				if (Decl.bExported || Decl.Name == "main")
				{
					Line("export { " + Function.Name + " as " + Decl.Name + " };");
				}
				Line("");
			}
			Line("export {};");
			std::string Helpers;
			if (bUsesCheckedInt)
			{
				Helpers += "function vs_i32(value: number): number {\n"
				    "\tif (!Number.isInteger(value) || value < -2147483648 || value > 2147483647) {\n"
				    "\t\tthrow new RangeError(\"integer overflow\");\n\t}\n"
				    "\treturn value | 0;\n}\n\n";
			}
			if (bUsesDivision)
			{
				Helpers += "function vs_div(left: number, right: number): number {\n"
				    "\tif (right === 0) throw new RangeError(\"division by zero\");\n"
				    "\treturn left / right;\n}\n\n";
			}
			return Helpers + Out.str();
		}

	private:
		std::ostringstream Out;
		std::vector<FFunction> Functions;
		std::unordered_map<std::string, std::size_t> ByName;
		std::vector<FClass> Classes;
		std::unordered_map<std::string, std::size_t> ClassesByName;
		const FClass* Receiver = nullptr;
		const FClass* ActiveClass = nullptr;
		std::vector<std::unordered_map<std::string, FValue>> Scopes;
		std::size_t NextLocal = 0;
		std::size_t Indent = 0;
		FType ReturnType = EScalar::Void;
		bool bUsesCheckedInt = false;
		bool bUsesDivision = false;

		std::string CheckedInt(const std::string& Expression)
		{
			bUsesCheckedInt = true;
			return "vs_i32(" + Expression + ")";
		}

		static bool PlainName(std::string_view Name)
		{
			return !Name.empty() && Name.find_first_not_of(
			    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string_view::npos;
		}

		const FClass* FindClass(std::string_view Name) const
		{
			const auto Found = ClassesByName.find(std::string(Name));
			return Found == ClassesByName.end() ? nullptr : &Classes[Found->second];
		}

		FType Type(std::string_view Name, const FSourceLocation& Location) const
		{
			if (const auto* Class = FindClass(Name)) return {EScalar::Class, Class->Declaration};
			return Scalar(Name, Location);
		}

		FType ParameterType(const FFunctionParam& Parameter, const FSourceLocation& Location) const
		{
			if (Parameter.bIsRef || Parameter.bIsVariadic || Parameter.DefaultValue)
			{
				Fail(Location, "TypeScript AOT requires ordinary value parameters");
			}
			const auto Result = Type(Parameter.TypeName, Location);
			if (Result == EScalar::Void)
			{
				Fail(Location, "invalid void parameter");
			}
			return Result;
		}

		std::string JsType(FType Type) const
		{
			if (Type.Class) return FindClass(Type.Class->Name)->Name;
			return std::string(TypeScriptType(Type.Kind));
		}

		static std::string Access(EMemberAccess Access)
		{
			switch (Access)
			{
			case EMemberAccess::Public: return "public ";
			case EMemberAccess::Protected: return "protected ";
			case EMemberAccess::Private: return "private ";
			default:
				{
					break;
				}
			}
			throw std::logic_error("unknown member access");
		}

		void ValidateClass(FClass& Class) const
		{
			const auto& Decl = *Class.Declaration;
			if (Decl.bFinal)
			{
				Fail(Decl.Location, "TypeScript AOT does not support final classes");
			}
			for (const auto& Field : Decl.Fields)
			{
				if (!PlainName(Field.Name) || Field.Name == "constructor" || Field.bIsStatic ||
				    Field.bIsMutable || Field.bConstexpr || !Class.Fields.emplace(Field.Name, &Field).second)
				{
					Fail(Field.Location, "unsupported field in TypeScript AOT");
				}
			}
			for (const auto& Method : Decl.Methods)
			{
				if (!PlainName(Method.Name) || Method.Name == "constructor" ||
				    (Method.bIsStatic && (Method.Name == "name" || Method.Name == "length" || Method.Name == "prototype")) ||
				    !Method.Body || Method.bVirtual || Method.bOverride || Method.bFinal || Method.bPureVirtual ||
				    Method.bDeleted || Method.bDefaulted || Method.bConstexpr || !Method.TypeParams.empty() ||
				    !Method.TemplateParameters.GetParameters().empty() || !Method.Bounds.empty() ||
				    !Class.Methods.emplace(Method.Name, &Method).second)
				{
					Fail(Method.Location, "TypeScript AOT requires a plain method without overloads");
				}
			}
			if (!Decl.Constructors.empty())
			{
				const auto& Ctor = Decl.Constructors.front();
				if (Ctor.bDeleted || Ctor.bDefaulted || !Ctor.Body || !Ctor.BaseInits.empty())
				{
					Fail(Ctor.Location, "unsupported constructor in TypeScript AOT");
				}
				for (const auto& Field : Ctor.FieldInits)
				{
					if (Field.Args.size() != 1 || Field.Args[0]->Kind != EExprKind::Identifier ||
					    !Class.Fields.count(Field.FieldName))
					{
						Fail(Field.Location, "TypeScript AOT field initializer must use a constructor parameter");
					}
				}
			}
		}

		FValue Field(const std::string& Target, const FClass& Class, const std::string& Name, const FSourceLocation& Location) const
		{
			const auto Found = Class.Fields.find(Name);
			if (Found == Class.Fields.end())
			{
				Fail(Location, "unsupported class field in TypeScript AOT");
			}
			const auto& Decl = *Found->second;
			const auto FieldType = Type(Decl.TypeName, Location);
			if (ActiveClass == &Class && NeedsCheckedSetter(Decl, FieldType))
			{
				return {Target + "." + IntegerStorage(Decl), FieldType};
			}
			return {Target + "[" + Quote(Name) + "]", FieldType};
		}

		static bool NeedsCheckedSetter(const FFieldDecl& Field, FType FieldType)
		{
			// TypeScript's number also accepts fractions and values outside int32.
			return FieldType == EScalar::Int && !Field.bIsConst && Field.Access != EMemberAccess::Private;
		}

		static std::string IntegerStorage(const FFieldDecl& Field) { return "#vs_int_" + Field.Name; }

		std::string Parameters(const std::vector<FFunctionParam>& Params, const FSourceLocation& Location,
		    std::vector<std::string>& Guards)
		{
			std::string Result;
			for (const auto& Param : Params)
			{
				if (!Result.empty())
				{
					Result += ", ";
				}
				const auto Value = Bind(Param.Name, ParameterType(Param, Location));
				Result += Value.Code + ": " + JsType(Value.Type);
				if (Value.Type == EScalar::Int)
				{
					Guards.push_back(Value.Code + " = " + CheckedInt(Value.Code) + ";");
				}
			}
			return Result;
		}

		void CallableBody(const FBlockStmt& Body, FType Result, const std::vector<std::string>& Prologue)
		{
			++Indent;
			for (const auto& Guard : Prologue)
			{
				Line(Guard);
			}
			ReturnType = Result;
			for (const auto& Statement : Body.Statements)
			{
				StatementCode(*Statement);
			}
			--Indent;
			Line("}");
		}

		void EmitClass(const FClass& Class)
		{
			const auto& Decl = *Class.Declaration;
			Line("class " + Class.Name + " {");
			++Indent;
			const auto* Ctor = Decl.Constructors.empty() ? nullptr : &Decl.Constructors.front();
			for (const auto& Field : Decl.Fields)
			{
				const auto FieldType = Type(Field.TypeName, Field.Location);
				const auto* FieldInit = Ctor ? &Ctor->FieldInits : nullptr;
				const bool bFromConstructor = FieldInit && std::any_of(FieldInit->begin(), FieldInit->end(),
				    [&](const auto& Init) { return Init.FieldName == Field.Name; });
				std::string Initializer;
				if (Field.DefaultValue)
				{
					const auto Value = Expression(*Field.DefaultValue);
					Require(Value, FieldType, Field.Location);
					Initializer = " = " + Value.Code;
				}
				else if (!bFromConstructor)
				{
					if (Numeric(FieldType))
					{
						Initializer = " = 0";
					}
					else if (FieldType == EScalar::Bool)
					{
						Initializer = " = false";
					}
					else if (FieldType == EScalar::String)
					{
						Initializer = " = \"\"";
					}
					else
					{
						Fail(Field.Location, "TypeScript AOT class fields of object type require an initializer");
					}
				}
				const auto Name = "[" + Quote(Field.Name) + "]";
				const auto Visibility = Access(Field.Access);
				if (NeedsCheckedSetter(Field, FieldType))
				{
					const auto Storage = IntegerStorage(Field);
					Line(Storage + ": number" + Initializer + ";");
					Line(Visibility + "get " + Name + "(): number { return this." + Storage + "; }");
					Line(Visibility + "set " + Name + "(value: number) { this." + Storage + " = " + CheckedInt("value") + "; }");
				}
				else
				{
					Line(Visibility + (Field.bIsConst ? "readonly " : "") + Name + ": " + JsType(FieldType) + Initializer + ";");
				}
			}
			ActiveClass = &Class;
			if (Ctor)
			{
				Scopes.emplace_back();
				std::vector<std::string> Prologue;
				const auto Params = Parameters(Ctor->Parameters, Ctor->Location, Prologue);
				for (const auto& Init : Ctor->FieldInits)
				{
					const auto Target = Field("this", Class, Init.FieldName, Init.Location);
					const auto Value = Expression(*Init.Args[0]);
					Require(Value, Target.Type, Init.Location);
					Prologue.push_back(Target.Code + " = " + Value.Code + ";");
				}
				Line(Access(Ctor->Access) + "constructor(" + Params + ") {");
				Receiver = &Class;
				CallableBody(*Ctor->Body, EScalar::Void, Prologue);
				Receiver = nullptr;
				Scopes.pop_back();
			}
			for (const auto& Method : Decl.Methods)
			{
				Scopes.emplace_back();
				std::vector<std::string> Prologue;
				const auto Params = Parameters(Method.Parameters, Method.Location, Prologue);
				const auto Result = Type(Method.ReturnType, Method.Location);
				Line(Access(Method.Access) + (Method.bIsStatic ? "static " : "") + "[" + Quote(Method.Name) + "](" +
				    Params + "): " + JsType(Result) + " {");
				Receiver = Method.bIsStatic ? nullptr : &Class;
				CallableBody(*Method.Body, Result, Prologue);
				Receiver = nullptr;
				Scopes.pop_back();
			}
			ActiveClass = nullptr;
			--Indent;
			Line("}");
			if (Decl.bExported)
			{
				Line("export { " + Class.Name + " as " + Decl.Name + " };");
			}
			Line("");
		}

		void Line(const std::string& Text) { Out << std::string(Indent, '\t') << Text << '\n'; }

		FValue Bind(const std::string& Name, FType Type)
		{
			FValue Value{"vs_local_" + std::to_string(NextLocal++), Type};
			Scopes.back().emplace(Name, Value);
			return Value;
		}

		FValue Local(const FIdentifierExpr& Node) const
		{
			if (const auto* Value = FindLocal(Node.Name)) return *Value;
			if (Receiver && Receiver->Fields.count(Node.Name)) return Field("this", *Receiver, Node.Name, Node.Location);
			Fail(Node.Location, "TypeScript AOT supports only local values and class fields");
		}

		const FValue* FindLocal(const std::string& Name) const
		{
			for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It)
			{
				const auto Found = It->find(Name);
				if (Found != It->end()) return &Found->second;
			}
			return nullptr;
		}

		FValue Binary(EBinaryOp Op, const FValue& Left, const FValue& Right, const FSourceLocation& Location)
		{
			const bool bNumeric = Numeric(Left.Type) && Numeric(Right.Type);
			const bool bInt = Left.Type == EScalar::Int && Right.Type == EScalar::Int;
			const auto Join = [&](std::string_view Symbol)
			{
				return "(" + Left.Code + " " + std::string(Symbol) + " " + Right.Code + ")";
			};
			const auto Arithmetic = [&](std::string_view Symbol) -> FValue
			{
				if (!bNumeric)
				{
					Fail(Location, "TypeScript AOT expects numeric operands");
				}
				auto Code = Join(Symbol);
				if (bInt) return {CheckedInt(Code), EScalar::Int};
				return {std::move(Code), EScalar::Double};
			};
			switch (Op)
			{
			case EBinaryOp::Add:
				{
					if (Left.Type == EScalar::String && Right.Type == EScalar::String)
					{
						return {Join("+"), EScalar::String};
					}
					return Arithmetic("+");
				}
			case EBinaryOp::Subtract: return Arithmetic("-");
			case EBinaryOp::Multiply: return Arithmetic("*");
			case EBinaryOp::Divide:
				{
					if (bNumeric)
					{
						bUsesDivision = true;
						const auto Code = "vs_div(" + Left.Code + ", " + Right.Code + ")";
						return bInt ? FValue{CheckedInt("Math.trunc(" + Code + ")"), EScalar::Int} : FValue{Code, EScalar::Double};
					}
					break;
				}
			case EBinaryOp::Equal:
			case EBinaryOp::NotEqual:
				{
					if (bNumeric || (Left.Type == Right.Type && Left.Type != EScalar::Void && !Left.Type.Class))
					{
						return {Join(Op == EBinaryOp::Equal ? "===" : "!=="), EScalar::Bool};
					}
					break;
				}
			case EBinaryOp::Less:
				{
					if (bNumeric) return {Join("<"), EScalar::Bool};
					break;
				}
			case EBinaryOp::LessEqual:
				{
					if (bNumeric) return {Join("<="), EScalar::Bool};
					break;
				}
			case EBinaryOp::Greater:
				{
					if (bNumeric) return {Join(">"), EScalar::Bool};
					break;
				}
			case EBinaryOp::GreaterEqual:
				{
					if (bNumeric) return {Join(">="), EScalar::Bool};
					break;
				}
			case EBinaryOp::LogicalAnd:
			case EBinaryOp::LogicalOr:
				{
					if (Left.Type == EScalar::Bool && Right.Type == EScalar::Bool)
					{
						return {Join(Op == EBinaryOp::LogicalAnd ? "&&" : "||"), EScalar::Bool};
					}
					break;
				}
			default:
				{
					break;
				}
			}
			Fail(Location, "unsupported binary expression in TypeScript AOT");
		}

		std::string Arguments(const std::vector<std::unique_ptr<FExpr>>& Arguments,
		    const std::vector<FFunctionParam>& Params, const FSourceLocation& Location)
		{
			if (Arguments.size() != Params.size())
			{
				Fail(Location, "unsupported argument list in TypeScript AOT");
			}
			std::string Code;
			for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
			{
				if (Index)
				{
					Code += ", ";
				}
				const auto Value = Expression(*Arguments[Index]);
				Require(Value, ParameterType(Params[Index], Location), Location);
				Code += Value.Code;
			}
			return "(" + Code + ")";
		}

		FValue Method(const FClass& Class, const std::string& Name, const std::string& Target, bool bStatic,
		    const std::vector<std::unique_ptr<FExpr>>& Args, const FSourceLocation& Location)
		{
			const auto Found = Class.Methods.find(Name);
			if (Found == Class.Methods.end() || Found->second->bIsStatic != bStatic)
			{
				Fail(Location, "unsupported class method in TypeScript AOT");
			}
			const auto& Decl = *Found->second;
			return {Target + "[" + Quote(Name) + "]" + Arguments(Args, Decl.Parameters, Location), Type(Decl.ReturnType, Location)};
		}

		FValue Call(const FCallExpr& Call)
		{
			const auto& Location = Call.Location;
			if (Call.CalleeExpr || Call.bExplicitTemplateArguments || Call.bStandardLibraryQualified)
			{
				Fail(Location, "unsupported call in TypeScript AOT");
			}
			const auto Global = ByName.find(Call.Callee);
			const auto* Class = FindClass(Call.Callee);
			const bool bMember = ActiveClass && ActiveClass->Methods.count(Call.Callee);
			if ((Class && Global != ByName.end()) || (bMember && (Class || Global != ByName.end())))
			{
				Fail(Location, "ambiguous call in TypeScript AOT");
			}
			if (Class)
			{
				const auto& Constructors = Class->Declaration->Constructors;
				if (Constructors.empty() && !Call.Arguments.empty())
				{
					Fail(Location, "unexpected constructor arguments");
				}
				const auto Args = Constructors.empty() ? "()" : Arguments(Call.Arguments, Constructors.front().Parameters, Location);
				return {"(new " + Class->Name + Args + ")", {EScalar::Class, Class->Declaration}};
			}
			if (Global != ByName.end())
			{
				const auto& Function = Functions[Global->second];
				return {Function.Name + Arguments(Call.Arguments, Function.Declaration->Parameters, Location), Function.Result};
			}
			if (bMember)
			{
				const bool bStatic = ActiveClass->Methods.at(Call.Callee)->bIsStatic;
				if (bStatic || Receiver)
				{
					return Method(*ActiveClass, Call.Callee, bStatic ? ActiveClass->Name : "this",
					    bStatic, Call.Arguments, Location);
				}
			}
			const auto Scope = Call.Callee.find_first_of(".:");
			if (Scope != std::string::npos)
			{
				const auto* Owner = FindClass(std::string_view(Call.Callee).substr(0, Scope));
				const auto Offset = Call.Callee.compare(Scope, 2, "::") == 0 ? 2 : 1;
				if (Owner) return Method(*Owner, Call.Callee.substr(Scope + Offset), Owner->Name, true, Call.Arguments, Location);
			}
			Fail(Location, "unsupported call in TypeScript AOT");
		}

		FValue Expression(const FExpr& Node)
		{
			switch (Node.Kind)
			{
			case EExprKind::IntegerLiteral:
			{
				const auto& Literal = static_cast<const FIntegerLiteralExpr&>(Node);
				if (Literal.bUnsigned || Literal.bIs64)
				{
					Fail(Node.Location, "TypeScript AOT supports signed 32-bit integer literals");
				}
				return {std::to_string(Literal.Value), EScalar::Int};
			}
			case EExprKind::FloatLiteral:
			{
				const auto& Literal = static_cast<const FFloatLiteralExpr&>(Node);
				if (Literal.bFloat32 || !std::isfinite(Literal.Value))
				{
					Fail(Node.Location, "TypeScript AOT requires finite double literals");
				}
				std::ostringstream Text;
				Text.imbue(std::locale::classic());
				Text << std::setprecision(std::numeric_limits<double>::max_digits10) << Literal.Value;
				return {Text.str(), EScalar::Double};
			}
			case EExprKind::BooleanLiteral: return {static_cast<const FBooleanLiteralExpr&>(Node).Value ? "true" : "false", EScalar::Bool};
			case EExprKind::StringLiteral:
			{
				const auto& Value = static_cast<const FStringLiteralExpr&>(Node).Value;
				if (!StandardLibrary::ValidateUtf8(Value))
				{
					Fail(Node.Location, "TypeScript AOT requires UTF-8 string literals");
				}
				return {Quote(Value), EScalar::String};
			}
			case EExprKind::Identifier: return Local(static_cast<const FIdentifierExpr&>(Node));
			case EExprKind::This:
				{
					if (Receiver) return {"this", {EScalar::Class, Receiver->Declaration}};
					break;
				}
			case EExprKind::MemberAccess:
			{
				const auto& Member = static_cast<const FMemberAccessExpr&>(Node);
				const auto Value = Expression(*Member.Object);
				if (!Value.Type.Class || Member.bExplicitTemplateArguments)
				{
					break;
				}
				return Field("(" + Value.Code + ")", *FindClass(Value.Type.Class->Name), Member.Member, Node.Location);
			}
			case EExprKind::MethodCall:
			{
				const auto& Expr = static_cast<const FMethodCallExpr&>(Node);
				if (Expr.bExplicitTemplateArguments)
				{
					break;
				}
				if (Expr.Object->Kind == EExprKind::Identifier)
				{
					const auto& Name = static_cast<const FIdentifierExpr&>(*Expr.Object).Name;
					if (const auto* Class = FindClass(Name); Class && !FindLocal(Name) &&
					    (!Receiver || !Receiver->Fields.count(Name)))
					{
						return Method(*Class, Expr.Method, Class->Name, true, Expr.Arguments, Node.Location);
					}
				}
				const auto Value = Expression(*Expr.Object);
				if (!Value.Type.Class)
				{
					break;
				}
				const auto& Class = *FindClass(Value.Type.Class->Name);
				const auto MethodFound = Class.Methods.find(Expr.Method);
				if (MethodFound != Class.Methods.end() && MethodFound->second->bIsStatic)
				{
					Fail(Node.Location, "TypeScript AOT requires a class name for static method calls");
				}
				return Method(Class, Expr.Method, "(" + Value.Code + ")", false, Expr.Arguments, Node.Location);
			}
			case EExprKind::Unary:
			{
				const auto& Unary = static_cast<const FUnaryExpr&>(Node);
				const auto Operand = Expression(*Unary.Operand);
				if (Unary.Op == EUnaryOp::Not && Operand.Type == EScalar::Bool)
				{
					return {"(!(" + Operand.Code + "))", EScalar::Bool};
				}
				if (Unary.Op == EUnaryOp::Negate && Numeric(Operand.Type))
				{
					const auto Code = "-(" + Operand.Code + ")";
					return {Operand.Type == EScalar::Int ? CheckedInt(Code) : "(" + Code + ")", Operand.Type};
				}
				break;
			}
			case EExprKind::Binary:
			{
				const auto& Expr = static_cast<const FBinaryExpr&>(Node);
				return Binary(Expr.Op, Expression(*Expr.Left), Expression(*Expr.Right), Node.Location);
			}
			case EExprKind::Assign:
			{
				const auto& Assign = static_cast<const FAssignExpr&>(Node);
				if (Assign.bFromPostfixIncDec || Assign.bFromPrefixIncDec ||
				    (Assign.Target->Kind != EExprKind::Identifier && Assign.Target->Kind != EExprKind::MemberAccess))
				{
					break;
				}
				if (Assign.bIsCompound && Assign.Target->Kind == EExprKind::MemberAccess)
				{
					const auto& Object = static_cast<const FMemberAccessExpr&>(*Assign.Target).Object;
					if (Object->Kind != EExprKind::This && Object->Kind != EExprKind::Identifier)
					{
						break;
					}
				}
				const auto Left = Expression(*Assign.Target);
				auto Right = Expression(*Assign.Value);
				if (Assign.bIsCompound)
				{
					Right = Binary(Assign.CompoundOp, Left, Right, Node.Location);
				}
				Require(Right, Left.Type, Node.Location);
				return {"(" + Left.Code + " = " + Right.Code + ")", Left.Type};
			}
			case EExprKind::Conditional:
			{
				const auto& Expr = static_cast<const FConditionalExpr&>(Node);
				const auto Cond = Condition(*Expr.Condition);
				const auto Then = Expression(*Expr.ThenExpr);
				const auto Else = Expression(*Expr.ElseExpr);
				if (Then.Type != Else.Type || Then.Type == EScalar::Void)
				{
					break;
				}
				return {"(" + Cond + " ? " + Then.Code + " : " + Else.Code + ")", Then.Type};
			}
			case EExprKind::Call: return Call(static_cast<const FCallExpr&>(Node));
			default:
				{
					break;
				}
			}
			Fail(Node.Location, "unsupported expression in TypeScript AOT");
		}

		std::string Condition(const FExpr& Node)
		{
			const auto Value = Expression(Node);
			Require(Value, EScalar::Bool, Node.Location);
			return Value.Code;
		}

		std::string Variable(const FVarDeclStmt& Decl)
		{
			if (Decl.bIsLocalStatic || Decl.bIsRef || Decl.bConstexpr || !Decl.Initializer)
			{
				Fail(Decl.Location, "TypeScript AOT requires an ordinary initialized local variable");
			}
			const auto Initializer = Expression(*Decl.Initializer);
			const auto ValueType = Decl.TypeName == "auto" ? Initializer.Type : Type(Decl.TypeName, Decl.Location);
			Require(Initializer, ValueType, Decl.Location);
			const auto Value = Bind(Decl.Name, ValueType);
			return std::string(Decl.bIsConst ? "const " : "let ") + Value.Code + ": " +
			    JsType(ValueType) + " = " + Initializer.Code;
		}

		void Block(const FStmt& Node)
		{
			Line("{");
			Scopes.emplace_back();
			++Indent;
			if (Node.Kind == EStmtKind::Block)
			{
				for (const auto& Statement : static_cast<const FBlockStmt&>(Node).Statements)
				{
					StatementCode(*Statement);
				}
			}
			else
			{
				StatementCode(Node);
			}
			--Indent;
			Scopes.pop_back();
			Line("}");
		}

		void StatementCode(const FStmt& Node)
		{
			switch (Node.Kind)
			{
			case EStmtKind::Block:
				{
					Block(Node); return;
				}
			case EStmtKind::Expr:
				{
					Line(Expression(*static_cast<const FExprStmt&>(Node).Expression).Code + ";"); return;
				}
			case EStmtKind::VarDecl:
				{
					Line(Variable(static_cast<const FVarDeclStmt&>(Node)) + ";"); return;
				}
			case EStmtKind::Return:
			{
				const auto& Return = static_cast<const FReturnStmt&>(Node);
				if (!Return.Value)
				{
					Line("return;");
				}
				else
				{
					const auto Value = Expression(*Return.Value);
					Require(Value, ReturnType, Node.Location);
					Line("return " + Value.Code + ";");
				}
				return;
			}
			case EStmtKind::If:
			{
				const auto& If = static_cast<const FIfStmt&>(Node);
				if (If.bConstexpr)
				{
					break;
				}
				Line("if (" + Condition(*If.Condition) + ")");
				Block(*If.ThenBranch);
				if (If.ElseBranch)
				{
					Line("else");
					Block(*If.ElseBranch);
				}
				return;
			}
			case EStmtKind::While:
			{
				const auto& Loop = static_cast<const FWhileStmt&>(Node);
				Line("while (" + Condition(*Loop.Condition) + ")");
				Block(*Loop.Body);
				return;
			}
			case EStmtKind::DoWhile:
			{
				const auto& Loop = static_cast<const FDoWhileStmt&>(Node);
				Line("do");
				Block(*Loop.Body);
				Line("while (" + Condition(*Loop.Condition) + ");");
				return;
			}
			case EStmtKind::For:
			{
				const auto& Loop = static_cast<const FForStmt&>(Node);
				if (!Loop.InitExpressions.empty() || !Loop.StepExpressions.empty())
				{
					break;
				}
				Scopes.emplace_back();
				std::string Init;
				if (Loop.Init)
				{
					if (Loop.Init->Kind == EStmtKind::VarDecl)
					{
						Init = Variable(static_cast<const FVarDeclStmt&>(*Loop.Init));
					}
					else if (Loop.Init->Kind == EStmtKind::Expr)
					{
						Init = Expression(*static_cast<const FExprStmt&>(*Loop.Init).Expression).Code;
					}
					else
					{
						Fail(Node.Location, "unsupported for initializer in TypeScript AOT");
					}
				}
				Line("for (" + Init + "; " + (Loop.Condition ? Condition(*Loop.Condition) : "") + "; " +
				    (Loop.Step ? Expression(*Loop.Step).Code : "") + ")");
				Block(*Loop.Body);
				Scopes.pop_back();
				return;
			}
			case EStmtKind::Break:
				{
					Line("break;"); return;
				}
			case EStmtKind::Continue:
				{
					Line("continue;"); return;
				}
			default:
				{
					break;
				}
			}
			Fail(Node.Location, "unsupported statement in TypeScript AOT");
		}
	};
}

std::string EmitTypeScript(const VeroScript::FProgram& Program)
{
	return FEmitter(Program).Emit();
}
