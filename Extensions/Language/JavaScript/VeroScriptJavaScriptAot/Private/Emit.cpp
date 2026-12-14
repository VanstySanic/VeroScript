// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include <VeroScriptAst.h>
#include <VeroScriptCodegen.h>
#include <VeroScriptCompiler.h>
#include <VeroScriptModuleLoader.h>
#include <VeroScriptPath.h>
#include <VeroScriptVersion.h>

#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>

namespace
{
	using namespace VeroScript;

	constexpr const char* Runtime =
#include "Runtime.inl"
		;

	std::string Quote(std::string_view Text)
	{
		constexpr char Hex[] = "0123456789abcdef";
		std::string Out = "\"";
		for (const unsigned char Byte : Text)
		{
			if (Byte >= 32 && Byte <= 126 && Byte != '\\' && Byte != '"')
			{
				Out += static_cast<char>(Byte);
			}
			else
			{
				Out += "\\x";
				Out += Hex[Byte >> 4];
				Out += Hex[Byte & 15];
			}
		}
		Out += '"';
		return Out;
	}

	std::string Constant(const FBytecodeModule& Module, unsigned Index)
	{
		const auto& Value = Module.Constants.at(Index);
		switch (Value.Kind)
		{
		case EConstantKind::I32: return std::to_string(Value.I32);
		case EConstantKind::I64: return std::to_string(Value.I64) + "n";
		case EConstantKind::Bool: return Value.Bool ? "true" : "false";
		case EConstantKind::Str: return Quote(Module.StringPool.at(Value.StringIndex));
		case EConstantKind::F64:
		{
			std::ostringstream Number;
			Number.imbue(std::locale::classic());
			if (std::isnan(Value.F64))
			{
				Number << (std::signbit(Value.F64) ? "-NaN" : "NaN");
			}
			else if (std::isinf(Value.F64))
			{
				Number << (std::signbit(Value.F64) ? "-Infinity" : "Infinity");
			}
			else
			{
				Number << std::setprecision(std::numeric_limits<double>::max_digits10) << Value.F64;
			}
			return "new Real(" + Number.str() + ")";
		}
		default:
			{
				throw std::runtime_error("Unsupported constant type in standalone JavaScript AOT");
			}
		}
	}

	struct FFunctionEmitter
	{
		const FBytecodeModule& Module;
		const std::vector<uint8_t>& Code;
		const std::string Name;
		const unsigned Locals;
		const unsigned Parameters;
		std::vector<std::size_t>& Called;
		std::set<std::size_t> Targets{0};

		[[noreturn]] void Unsupported(std::size_t Offset, const std::string& Reason) const
		{
			throw std::runtime_error("JavaScript AOT " + Name + " at bytecode " +
				std::to_string(Offset) + ": " + Reason);
		}

		std::size_t BranchTarget(std::size_t Offset, std::size_t Size, const uint8_t* Operand) const
		{
			const auto Target = static_cast<int64_t>(Offset + Size) + Bytecode::ReadI32LE(Operand);
			if (Target < 0 || static_cast<uint64_t>(Target) > Code.size())
			{
				Unsupported(Offset, "invalid branch target");
			}
			return static_cast<std::size_t>(Target);
		}

		void EmitInstruction(std::ostream& Out, std::size_t Offset, EOpcode Op, std::size_t Size) const
		{
			const uint8_t* Data = Code.data() + Offset + 1;
			const auto Slot = [&] { return Bytecode::ReadU16LE(Data); };
			const auto Binary = [&](const char* Operator) { Out << "binary(s," << Quote(Operator) << ");"; };
			switch (Op)
			{
			case EOpcode::Nop: return;
			case EOpcode::ConstI32:
			case EOpcode::ConstF64:
			case EOpcode::ConstStr:
				{
					Out << "s.push(" << Constant(Module, Slot()) << ");"; return;
				}
			case EOpcode::ConstBool:
				{
					Out << "s.push(" << (*Data ? "true" : "false") << ");";
					return;
				}
			case EOpcode::ConstNull:
				{
					Out << "s.push(null);";
					return;
				}
			case EOpcode::LoadLocal:
				{
					Out << "s.push(l[" << Slot() << "]);";
					return;
				}
			case EOpcode::StoreLocal:
				{
					Out << "l[" << Slot() << "]=s.pop();";
					return;
				}
			case EOpcode::LoadGlobal:
				{
					Out << "s.push(g[" << Slot() << "]);";
					return;
				}
			case EOpcode::StoreGlobal:
				{
					Out << "g[" << Slot() << "]=s.pop();";
					return;
				}
			case EOpcode::IncLocal:
			case EOpcode::AddLocalImm:
				{
					Out << "l[" << Slot() << "]=calculation('+',l[" << Slot() << "],"
						<< (Op == EOpcode::IncLocal ? 1 : Bytecode::ReadI32LE(Data + 2)) << ");";
					return;
				}
			case EOpcode::AddLocalLocal:
				{
					Out << "l[" << Slot() << "]=calculation('+',l[" << Slot() << "],l["
						<< Bytecode::ReadU16LE(Data + 2) << "]);"; return;
				}
			case EOpcode::JmpIfLocalGeImm:
				{
					Out << "if(!calculation('<',l[" << Slot() << "]," << Bytecode::ReadI32LE(Data + 2) << ")){pc="
						<< BranchTarget(Offset, Size, Data + 6) << ";continue;}"; return;
				}
			case EOpcode::Add:
				{
					Binary("+");
					return;
				}
			case EOpcode::Sub:
				{
					Binary("-");
					return;
				}
			case EOpcode::Mul:
				{
					Binary("*");
					return;
				}
			case EOpcode::Div:
				{
					Binary("/");
					return;
				}
			case EOpcode::Mod:
				{
					Binary("%");
					return;
				}
			case EOpcode::Eq:
				{
					Binary("==");
					return;
				}
			case EOpcode::Ne:
				{
					Binary("!=");
					return;
				}
			case EOpcode::Lt:
				{
					Binary("<");
					return;
				}
			case EOpcode::Le:
				{
					Binary("<=");
					return;
				}
			case EOpcode::Gt:
				{
					Binary(">");
					return;
				}
			case EOpcode::Ge:
				{
					Binary(">=");
					return;
				}
			case EOpcode::Neg:
				{
					Out << "s.push(negate(s.pop()));";
					return;
				}
			case EOpcode::Not:
				{
					Out << "s.push(!condition(s.pop()));";
					return;
				}
			case EOpcode::Jmp:
				{
					Out << "pc=" << BranchTarget(Offset, Size, Data) << ";continue;"; return;
				}
			case EOpcode::JmpIfFalse:
				{
					Out << "if(!condition(s.pop())){pc=" << BranchTarget(Offset, Size, Data) << ";continue;}"; return;
				}
			case EOpcode::Pop:
				{
					Out << "s.pop();";
					return;
				}
			case EOpcode::Dup:
				{
					Out << "s.push(s[s.length-1]);";
					return;
				}
			case EOpcode::TakeLocal:
				{
					Out << "s.push(l[" << Slot() << "]);l[" << Slot() << "]=null;"; return;
				}
			case EOpcode::Return:
				{
					Out << "return s.pop();";
					return;
				}
			case EOpcode::Call:
			{
				const auto Target = Slot();
				const auto Count = static_cast<unsigned>(Data[2]);
				if (Target >= Module.Functions.size() || Module.Functions[Target].Code.empty() ||
					Module.Functions[Target].ParamCount != Count)
				{
					Unsupported(Offset, "unavailable or incompatible function target");
				}
				Called.push_back(Target);
				const bool ReturnsValue = !Module.Functions[Target].bReturnsVoid;
				if (ReturnsValue)
				{
					Out << "s.push(";
				}
				Out << "f" << Target << "(s.splice(s.length-" << Count << "))";
				Out << (ReturnsValue ? ");" : ";");
				return;
			}
			case EOpcode::CheckedCast:
			{
				const auto& Type = Module.StringPool.at(Slot());
				if (Type != "int" && Type != "int64" && Type != "double")
				{
					Unsupported(Offset, "unsupported cast to " + Type);
				}
				Out << "s.push(convert(s.pop()," << Quote(Type) << "));";
				return;
			}
			case EOpcode::CallBuiltin:
			{
				const auto Builtin = static_cast<EBuiltinId>(Data[0]);
				if (Data[1] != 1)
				{
					Unsupported(Offset, "standalone JavaScript AOT builtin requires one argument");
				}
				switch (Builtin)
				{
				case EBuiltinId::Print:
					{
						Out << "print(s.pop(),process.stdout);";
						return;
					}
				case EBuiltinId::Eprint:
					{
						Out << "print(s.pop(),process.stderr);";
						return;
					}
				case EBuiltinId::Len:
					{
						Out << "s.push(length(s.pop()));";
						return;
					}
				case EBuiltinId::ToInt:
					{
						Out << "s.push(convert(s.pop(),'int'));";
						return;
					}
				case EBuiltinId::ToInt64:
					{
						Out << "s.push(convert(s.pop(),'int64'));";
						return;
					}
				case EBuiltinId::ToDouble:
					{
						Out << "s.push(convert(s.pop(),'double'));";
						return;
					}
				case EBuiltinId::Exit:
					{
						Out << "throw new ScriptExit(signed32(s.pop()));";
						return;
					}
				default:
					{
						Unsupported(Offset, "unsupported builtin " + std::to_string(Data[0]));
					}
				}
			}
			default:
				{
					Unsupported(Offset, "unsupported opcode " + std::to_string(static_cast<unsigned>(Op)));
				}
			}
		}

		void Emit(std::ostream& Out)
		{
			if (Code.empty())
			{
				return;
			}
			std::set<std::size_t> Instructions;
			for (std::size_t Offset = 0; Offset < Code.size();)
			{
				Instructions.insert(Offset);
				const auto Op = static_cast<EOpcode>(Code[Offset]);
				const auto Size = Bytecode::InstructionSize(Op);
				if (Size > Code.size() - Offset)
				{
					Unsupported(Offset, "truncated instruction");
				}
				if (Op == EOpcode::Jmp || Op == EOpcode::JmpIfFalse || Op == EOpcode::JmpIfLocalGeImm)
				{
					const auto Operand = Op == EOpcode::JmpIfLocalGeImm ? 7u : 1u;
					Targets.insert(BranchTarget(Offset, Size, Code.data() + Offset + Operand));
				}
				Offset += Size;
			}
			for (const auto Offset : Targets)
			{
				if (Offset != Code.size() && !Instructions.count(Offset))
				{
					Unsupported(Offset, "branch enters an instruction");
				}
			}

			Out << "function " << Name << "(args){\nconst l=Array(" << Locals
				<< ").fill(null),s=[];\nfor(let i=0;i<" << Parameters << ";++i)l[i]=args[i];\n"
				<< "let pc=0;\nfor(;;){switch(pc){\n";
			for (const auto Offset : Instructions)
			{
				if (Targets.count(Offset))
				{
					Out << "case " << Offset << ":\n";
				}
				const auto Op = static_cast<EOpcode>(Code[Offset]);
				EmitInstruction(Out, Offset, Op, Bytecode::InstructionSize(Op));
				Out << '\n';
			}
			Out << "case " << Code.size() << ": return null;\n"
				<< "default: throw new Error('Invalid VeroScript AOT branch');\n}}}\n";
		}
	};

	std::string EmitJavaScript(const FBytecodeModule& Module)
	{
		if (Module.bContainsPackageDependencies || !Module.RequiredExternalDependencies.empty())
		{
			throw std::runtime_error("Standalone JavaScript AOT does not support binary module dependencies");
		}
		for (const auto& Range : Module.GlobalInitRanges)
		{
			if (Range.bDemandInitialized)
			{
				throw std::runtime_error("Standalone JavaScript AOT does not support demand-initialized globals");
			}
		}

		std::ostringstream Out;
		Out.imbue(std::locale::classic());
		Out << Runtime << "\nfunction run(){\nconst g=Array(" << Module.GlobalNames.size() << ").fill(null);\n";
		std::vector<std::size_t> Called;
		std::vector<std::size_t> Targets;
		if (Module.MainFunctionIndex >= 0)
		{
			Targets.push_back(static_cast<std::size_t>(Module.MainFunctionIndex));
		}
		FFunctionEmitter{Module, Module.InitCode, "init", Module.InitLocalCount, 0, Called}.Emit(Out);
		Targets.insert(Targets.end(), Called.begin(), Called.end());
		std::set<std::size_t> Emitted;
		for (std::size_t Position = 0; Position < Targets.size(); ++Position)
		{
			const auto Index = Targets[Position];
			if (!Emitted.insert(Index).second)
			{
				continue;
			}
			const auto& Entry = Module.Functions.at(Index);
			if (!Entry.ExceptionRegions.empty() || Entry.bReturnsRef || BytecodeFunctionHasRefParams(Entry) ||
				!Entry.Captures.empty() || Entry.bIsMethod || Entry.bUsesLocalStaticStorage)
			{
				throw std::runtime_error("Unsupported standalone JavaScript AOT function " + Entry.Name);
			}
			Called.clear();
			FFunctionEmitter{Module, Entry.Code, "f" + std::to_string(Index), Entry.LocalCount, Entry.ParamCount, Called}.Emit(Out);
			Targets.insert(Targets.end(), Called.begin(), Called.end());
		}
		Out << "try{\n";
		if (!Module.InitCode.empty())
		{
			Out << "init([]);\n";
		}
		if (Module.MainFunctionIndex >= 0)
		{
			const auto Index = static_cast<std::size_t>(Module.MainFunctionIndex);
			const auto& Entry = Module.Functions.at(Index);
			if (Entry.ParamCount || Entry.Code.empty())
			{
				throw std::runtime_error("Standalone JavaScript AOT expects a zero-argument main");
			}
			Out << "const code=f" << Index << "([]);\n"
				<< "return {exitCode:" << (Entry.bReturnsVoid ? "0" : "signed32(code)") << ",exitRequested:false};\n";
		}
		else
		{
			Out << "return {exitCode:0,exitRequested:false};\n";
		}
		Out << "}catch(error){if(error instanceof ScriptExit)return {exitCode:error.code,exitRequested:true};throw error;}\n}\n"
			<< "module.exports={run};\nif(require.main===module)process.exitCode=run().exitCode;\n";
		return Out.str();
	}

	std::runtime_error Diagnostic(const FScriptError& Error)
	{
		return std::runtime_error(Error.Location.FileLabel + ":" + std::to_string(Error.Location.Line) + ":" +
			std::to_string(Error.Location.Column) + " " + Error.Message);
	}

	int Run(const std::vector<std::string>& Arguments)
	{
		try
		{
			if (Arguments.size() == 2 && Arguments[1] == "--version")
			{
				std::cout << FormatVersion(VEROSCRIPT_VERSION) << '\n';
				return 0;
			}
			std::string Source;
			std::vector<std::string> Imports, Stdlib, Defines;
			for (std::size_t Index = 1; Index < Arguments.size(); ++Index)
			{
				const auto& Argument = Arguments[Index];
				auto* List = Argument == "-I" ? &Imports : Argument == "-D" ? &Defines :
					Argument == "--stdlib-path" ? &Stdlib : nullptr;
				if (List && Index + 1 < Arguments.size())
				{
					List->push_back(Arguments[++Index]);
				}
				else if (!List && !Argument.empty() && Argument.front() != '-' && Source.empty())
				{
					Source = Argument;
				}
				else
				{
					throw std::invalid_argument("Use veroscript-js-aot [-I dir] [-D define] [--stdlib-path dir] source.vs");
				}
			}
			if (Source.empty())
			{
				throw std::invalid_argument("Source path is required");
			}
			const auto Absolute = PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Source)));
			VeroScriptModuleLoader Loader(Absolute);
			for (const auto& Import : Imports)
			{
				Loader.AddImportPath(Import);
			}
			for (const auto& Root : Stdlib)
			{
				Loader.AddStdlibSearchRoot(Root);
			}
			Loader.SetDefines(std::move(Defines));
			auto Program = Loader.LoadMainModule();
			if (!Program)
			{
				throw Diagnostic(Loader.GetError());
			}
			std::string Error;
			auto Prepared = PrepareCodegenProgram(std::move(Program), {}, nullptr, Error);
			if (!Prepared)
			{
				throw std::runtime_error(Error);
			}
			VeroScriptCompiler Compiler;
			auto Module = Compiler.Compile(*Prepared);
			if (!Module)
			{
				throw Diagnostic(Compiler.GetError());
			}
			const auto Output = EmitJavaScript(*Module);
			std::cout << Output;
			return std::cout ? 0 : 1;
		}
		catch (const std::exception& Error)
		{
			std::cerr << Error.what() << '\n';
			return 2;
		}
	}
}

#if defined(_WIN32)
int wmain(int Count, wchar_t* Arguments[])
{
	std::vector<std::string> Utf8;
	Utf8.reserve(static_cast<std::size_t>(Count));
	for (int Index = 0; Index < Count; ++Index)
	{
		Utf8.push_back(VeroScript::PathUtil::ToUtf8(std::filesystem::path(Arguments[Index])));
	}
	return Run(Utf8);
}
#else
int main(int Count, char* Arguments[])
{
	return Run(std::vector<std::string>(Arguments, Arguments + Count));
}
#endif
