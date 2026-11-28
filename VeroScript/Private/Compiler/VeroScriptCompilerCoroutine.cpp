// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptRuntime.h"

#include <algorithm>

namespace VeroScript
{
	bool VeroScriptCompiler::ResolveAwaitType(const FCallExpr& Call, std::string& ResultType) const
	{
		std::string Type;
		const auto Args = Call.GetArguments();
		if (Args.size() != 1 || !TryResolveExprTypeName(*Args[0], Type)) return false;
		Type = QualifyTypeName(NormalizeTypeAlias(SubstituteTypeName(Type)), CurrentModulePath);
		std::string Base;
		std::vector<std::string> Arguments;
		if (!SplitUserGenericTypeApp(Type, Base, Arguments))
		{
			Base = GenericTemplateBaseLinkage(Type);
			Arguments = DecodeGenericConcreteTypes(Type);
		}
		if (Base != "task" || Arguments.size() != 1) return false;
		const auto* Task = FindGenericClassDecl(Base, CurrentModulePath, 1);
		if (!Task || !Task->bExported ||
		    std::none_of(Task->Fields.begin(), Task->Fields.end(), [](const auto& Field)
		{
			return Field.Name == "task_id" && Field.TypeName == "int";
		}) ||
		    std::none_of(Task->Fields.begin(), Task->Fields.end(), [&](const auto& Field)
		{
			return Field.Name == "result" && Field.TypeName == "channel<" + TemplateParameterNames(*Task).front() + ">";
		}))
		{
			return false;
		}
		ResultType = CanonicalTypeNameForCoercion(Arguments.front());
		return NativeChannelElementTypeIsValid(ResultType);
	}

	bool VeroScriptCompiler::IsNonSuspendingCallable(const FBytecodeFunction& Function) const
	{
		if (Function.bConstexpr) return true;
		if (!Function.bIsMethod || Function.OwnerTypeIndex >= Module->Types.size()) return false;
		const auto Leaf = MethodLinkageBareLeaf(Function.Name);
		return !Leaf.empty() && (Leaf.front() == '~' ||
		    Leaf == Module->Types[Function.OwnerTypeIndex].Scope.SimpleName);
	}

	bool VeroScriptCompiler::CompileSuspension(const FCallExpr& Call, FEmitter& Emitter, const bool bYield)
	{
		const bool StaticInitializer = CurrentInitializerStatement &&
		    CurrentInitializerStatement->Kind == EStmtKind::VarDecl &&
		    static_cast<const FVarDeclStmt&>(*CurrentInitializerStatement).bIsLocalStatic;
		if (!CurrentFunction || ActiveFinallyDepth != 0 || CurrentInitializerField || StaticInitializer ||
		    IsNonSuspendingCallable(*CurrentFunction))
		{
			ReportErrorId("diag.coroutine_invalid_context", Call.Location);
			return false;
		}
		if (!bEmitCoroutineBytecode)
		{
			ReportErrorId("diag.coroutine_requires_driver", Call.Location);
			return false;
		}
		const auto Args = Call.GetArguments();
		if (bYield)
		{
			if (!Args.empty())
			{
				std::string Type;
				if (!TryResolveExprTypeName(*Args[0], Type) || Type.empty() || Type == "void")
				{
					ReportErrorId("diag.coroutine_invalid_yield", Call.Location);
					return false;
				}
				if (!CompileExpression(*Args[0])) return false;
				Type = CanonicalTypeNameForCoercion(Type);
				if (NeedsPassByValueCopy(Type) && !CanTransferCoercedValue(*Args[0], Type))
				{
					EmitValueCopy(Emitter, Type);
				}
			}
			CurrentEmitLocation = Call.Location;
			Emitter.EmitU8Operand(EOpcode::SuspendYield, Args.empty() ? 0 : 1);
		}
		else
		{
			std::string ResultType;
			if (!ResolveAwaitType(Call, ResultType))
			{
				ReportErrorId("diag.coroutine_invalid_await", Call.Location);
				return false;
			}
			if (!CompileExpression(*Args[0])) return false;
			CurrentEmitLocation = Call.Location;
			Emitter.EmitU16Operand(EOpcode::SuspendAwait, AddString(ResultType));
		}
		bEmittedCoroutineBytecode = true;
		return true;
	}

	bool VeroScriptCompiler::ValidateCoroutineCalls()
	{
		const auto Count = Module->Functions.size();
		std::vector<std::vector<std::size_t>> Callers(Count);
		std::vector<std::uint8_t> MaySuspend(Count, 0);
		std::vector<std::size_t> Queue;
		const auto EachInstruction = [](const auto& Code, const auto& Visit)
		{
			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				const auto Op = static_cast<EOpcode>(Code[Ip]);
				const auto Size = Bytecode::InstructionSize(Op);
				if (Size > Code.size() - Ip) return;
				Visit(Op, Ip);
				Ip += Size;
			}
		};
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			CheckAnalysisCancellation();
			const auto& Function = Module->Functions[Index];
			EachInstruction(Function.Code, [&](EOpcode Op, std::size_t Ip)
			{
				if (Op == EOpcode::SuspendYield || Op == EOpcode::SuspendAwait)
				{
					if (!MaySuspend[Index])
					{
						MaySuspend[Index] = 1;
						Queue.push_back(Index);
					}
				}
				else if (Op == EOpcode::Call || Op == EOpcode::CallBoundMethod)
				{
					const auto Target = Bytecode::ReadU16LE(Function.Code.data() + Ip + 1);
					if (Target < Count)
					{
						Callers[Target].push_back(Index);
					}
				}
			});
		}
		for (std::size_t Position = 0; Position < Queue.size(); ++Position)
		{
			CheckAnalysisCancellation();
			for (const auto Caller : Callers[Queue[Position]])
			{
				if (!MaySuspend[Caller])
				{
					MaySuspend[Caller] = 1;
					Queue.push_back(Caller);
				}
			}
		}
		const auto Check = [&](const auto& Code, const auto& Forbidden, const FSourceLocation& Location)
		{
			bool Valid = true;
			EachInstruction(Code, [&](EOpcode Op, std::size_t Ip)
			{
				if (!Valid || !Forbidden(Ip)) return;
				bool Suspends = Op == EOpcode::SuspendYield || Op == EOpcode::SuspendAwait;
				if (Op == EOpcode::Call || Op == EOpcode::CallBoundMethod)
				{
					const auto Target = Bytecode::ReadU16LE(Code.data() + Ip + 1);
					Suspends = Target < MaySuspend.size() && MaySuspend[Target];
				}
				if (Suspends)
				{
					ReportErrorId("diag.coroutine_restricted_call", Location);
					Valid = false;
				}
			});
			return Valid;
		};
		const auto All = [](std::size_t)
		{
			return true;
		};
		if (!Check(Module->InitCode, All, {})) return false;
		for (const auto& Function : Module->Functions)
		{
			CheckAnalysisCancellation();
			const bool Restricted = IsNonSuspendingCallable(Function);
			if (!Restricted && Function.ExceptionRegions.empty() && Function.LocalStaticInitializers.empty())
			{
				continue;
			}
			if (!Check(Function.Code, [&](std::size_t Ip)
			{
				return Restricted || std::any_of(Function.ExceptionRegions.begin(), Function.ExceptionRegions.end(),
				    [Ip](const auto& Region)
				{
					return Ip >= Region.FinallyOffset && Ip < Region.FinallyEndOffset;
				}) || std::any_of(Function.LocalStaticInitializers.begin(), Function.LocalStaticInitializers.end(),
				    [Ip](const auto& Initializer)
				{
					return Ip >= Initializer.BeginOffset && Ip < Initializer.EndOffset;
				});
			}, Function.Location))
			{
				return false;
			}
		}
		for (const auto& Type : Module->Types)
		{
			for (const auto& Field : Type.Fields)
			{
				if (!Check(Field.InitCode, All, {})) return false;
			}
		}
		return true;
	}
}
