// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerVariantInternal.h"
#include "VeroScriptNumericBindings.h"

#include <algorithm>
#include <limits>

namespace VeroScript
{
	bool VeroScriptCompiler::CanBorrowNativeStructBase(const std::string& SourceType, const std::string& BaseType) const
	{
		const auto* Base = ActiveBindings ? ActiveBindings->FindType(BaseType) : nullptr;
		if (!Base || Base->Kind != EHostTypeKind::Struct || !Module) return false;
		const auto Source = FindRegisteredTypeIndex(SourceType);
		return Source < Module->Types.size() && Module->Types[Source].Kind == EScriptObjectKind::Struct &&
		    Module->Types[Source].HostBaseTypeName == Base->Name;
	}

	const FNativeFunction* VeroScriptCompiler::FindNativeForCall(const std::string& Name,
	    FExprArgumentView Arguments, std::uint16_t& OutIndex, const FSourceLocation& Location,
	    const bool bReportErrors, const int ReceiverMode, const bool bReceiverIsConst) const
	{
		OutIndex = 0xFFFF;
		if (!ActiveNatives) return nullptr;
		struct FCandidate
		{
			std::uint16_t Index;
			std::size_t First;
			bool Const = false;
		};
		std::vector<FCandidate> Candidates;
		bool FoundName = false;
		auto LookupNames = !Name.empty() && Name.front() == '\x1f'
		    ? std::vector<std::string>{Name}
		    : BuildFreeFunctionLookupNames(Name, CurrentModulePath);
		if (LookupNames.empty())
		{
			LookupNames.push_back(Name);
		}
		std::vector<std::size_t> MergedIndices;
		for (const auto I : FindDeclarationCandidates(NativeFunctionNames, LookupNames, MergedIndices))
		{
			const auto& N = (*ActiveNatives)[I];
			if (!CanAccessNativeBinding(N.Origin, !N.Name.empty() && N.Name.front() == '\x1f' ? N.HostTypeName : std::string{}))
			{
				continue;
			}
			FoundName = true;
			const bool Static = !NativeHasImplicitHostReceiver(N);
			if (ReceiverMode == 1 && !Static)
			{
				continue;
			}
			bool Const = false;
			if (ReceiverMode >= 0 && !Static && ActiveBindings)
			{
				if (const auto* Owner = ActiveBindings->FindType(N.HostTypeName))
				{
					for (const auto& M : Owner->Members)
					{
						if (!M.bOperator && M.Kind == EHostMemberKind::Method && M.NativeName == N.Name)
						{
							Const = M.bConstMethod;
							break;
						}
					}
				}
				if (bReceiverIsConst && !Const)
				{
					continue;
				}
			}
			Candidates.push_back({static_cast<std::uint16_t>(I), ReceiverMode >= 0 && !Static ? 1u : 0u, Const});
		}
		// Keep the existing diagnostics and special intrinsic contracts for a
		// single signature. Overloaded names always go through typed selection.
		if (Candidates.size() == 1)
		{
			bool HasNullArgument = false;
			for (const auto* Argument : Arguments)
			{
				if (Argument && Argument->Kind == EExprKind::NullptrLiteral)
				{
					HasNullArgument = true;
					break;
				}
			}
			if (!HasNullArgument)
			{
				OutIndex = Candidates.front().Index;
				return &(*ActiveNatives)[OutIndex];
			}
		}
		if (Candidates.empty())
		{
			if (FoundName && bReportErrors)
			{
				ReportErrorId("diag.no_matching_native_overload", Location,
				    {ReceiverMode >= 0 ? Name.substr(Name.find_last_of('.') + 1) : Name});
			}
			return nullptr;
		}
		std::vector<std::string> Types;
		for (const FExpr* Arg : Arguments)
		{
			Types.push_back(Arg ? EncodeOperatorArgType(*Arg) : std::string{});
		}
		struct FViableNative
		{
			FCandidate Candidate;
			std::vector<std::string> Params;
			bool Boxing = false;
			int BaseBorrowPenalty = 0;
		};
		std::vector<FViableNative> ViableList;
		for (const auto& C : Candidates)
		{
			const auto& N = (*ActiveNatives)[C.Index];
			if (N.ParamTypes.size() != Types.size() + C.First)
			{
				continue;
			}
			std::vector<std::string> Params;
			bool Viable = true;
			int BaseBorrowPenalty = 0;
			for (std::size_t I = 0; I < Types.size(); ++I)
			{
				const auto P = I + C.First;
				std::string Type = ResolveNativeParamTypeName(N, P);
				const auto Flags = NativeParamFlagAt(N, P);
				const bool bExplicitRefArg = Types[I].rfind("ref ", 0) == 0 || Types[I].rfind("const ref ", 0) == 0;
				if (NativeParamFlagIsRef(Flags))
				{
					if (bExplicitRefArg)
					{
						const auto ArgumentType = CanonicalTypeNameForCoercion(std::string(Runtime::StripReferenceTypeName(Types[I])));
						if (NativeParamFlagIsMutableRef(Flags) && ArgumentType != CanonicalTypeNameForCoercion(Type))
						{
							if (N.ParamTypes[P] != ENativeType::HostObject || Runtime::IsConstReferenceTypeName(Types[I]) ||
							    !CanBorrowNativeStructBase(ArgumentType, CanonicalTypeNameForCoercion(Type)))
							{
								Viable = false;
								break;
							}
							Type = ArgumentType;
							BaseBorrowPenalty += 1;
						}
					}
					Type = ((Flags & NativeParamFlagConstRef) ? "const ref " : "ref ") + Type;
				}
				else if (bExplicitRefArg)
				{
					Viable = false;
					break;
				}
				int Contribution = 0;
				std::string NumericCheckType = Types[I];
				if (NumericCheckType.rfind("const lvalue ", 0) == 0) NumericCheckType.erase(0, 13);
				else if (NumericCheckType.rfind("lvalue ", 0) == 0) NumericCheckType.erase(0, 7);
				else if (NumericCheckType.rfind("rvalue ", 0) == 0) NumericCheckType.erase(0, 7);
				const bool NullHostArgument = NumericCheckType == "nullptr" && N.ParamTypes[P] == ENativeType::HostObject;
				const bool Matches = NullHostArgument
				    ? !NativeParamFlagIsMutableRef(Flags) && NativeHostParameterAllowsNull(ActiveBindings, N, P, Type)
				    : !Types[I].empty() && Numerics::ValidateArgumentType(N, P, CanonicalTypeNameForCoercion(NumericCheckType)) &&
				        TryScoreArgParamTypes(Types[I], Type, Contribution);
				if (!Matches)
				{
					Viable = false;
					break;
				}
				Params.push_back(std::move(Type));
			}
			if (!Viable)
			{
				continue;
			}
			const bool Boxing = CompilerDetail::NeedsVariantBoxing(Types, Params);
			ViableList.push_back({C, std::move(Params), Boxing, BaseBorrowPenalty});
		}
		if (std::any_of(ViableList.begin(), ViableList.end(), [](const FViableNative& V) { return !V.Boxing; }))
		{
			ViableList.erase(std::remove_if(ViableList.begin(), ViableList.end(),
			                     [](const FViableNative& V) { return V.Boxing; }),
			    ViableList.end());
		}
		const auto OriginalViable = ViableList;
		ViableList.erase(std::remove_if(ViableList.begin(), ViableList.end(), [&](const FViableNative& Candidate)
		{
			return std::any_of(OriginalViable.begin(), OriginalViable.end(), [&](const FViableNative& Other)
			{
				if (Other.Candidate.Index == Candidate.Candidate.Index) return false;
				if (PreferOperatorReferenceOverload(Types, Other.Params, Candidate.Params)) return true;
				if (PreferOperatorReferenceOverload(Types, Candidate.Params, Other.Params)) return false;
				if (Other.Params == Candidate.Params && Other.BaseBorrowPenalty < Candidate.BaseBorrowPenalty) return true;
				return false;
			});
		}),
		    ViableList.end());
		std::vector<FCandidate> Best;
		Best.reserve(ViableList.size());
		for (const auto& V : ViableList)
		{
			Best.push_back(V.Candidate);
		}
		// Receiver constness breaks ties only between instance methods. A static
		// method has no receiver conversion and must not silently win that tie.
		if (!bReceiverIsConst && std::any_of(Best.begin(), Best.end(), [](const FCandidate& C)
		{
			return C.First != 0 && !C.Const;
		}))
		{
			Best.erase(std::remove_if(Best.begin(), Best.end(),
			               [](const FCandidate& C)
			{
				return C.First != 0 && C.Const;
			}),
			    Best.end());
		}
		if (Best.size() != 1)
		{
			OutIndex = 0xFFFF;
			if (bReportErrors && FoundName)
			{
				ReportErrorId(Best.empty() ? "diag.no_matching_native_overload" : "diag.ambiguous_call_to", Location,
				    {ReceiverMode >= 0 ? Name.substr(Name.find_last_of('.') + 1) : Name});
			}
			return nullptr;
		}
		OutIndex = Best.front().Index;
		return &(*ActiveNatives)[OutIndex];
	}
}
