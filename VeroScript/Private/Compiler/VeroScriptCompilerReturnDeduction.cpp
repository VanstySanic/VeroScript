// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerAnalysis.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace VeroScript
{
	bool VeroScriptCompiler::ParsePlaceholderSpecFromTypeName(
	    const std::string_view TypeName,
	    FPlaceholderSpec& OutPlaceholder) noexcept
	{
		OutPlaceholder = {};
		if (TypeName == "decltype(auto)")
		{
			OutPlaceholder.Kind = EPlaceholderKind::DecltypeAuto;
			return true;
		}
		if (TypeName == "auto")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			return true;
		}
		if (TypeName == "const auto")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bLeadingConst = true;
			return true;
		}
		if (TypeName == "auto const")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bTrailingConst = true;
			return true;
		}
		if (TypeName == "const auto const")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bLeadingConst = true;
			OutPlaceholder.bTrailingConst = true;
			return true;
		}
		if (TypeName == "ref auto")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bIsRef = true;
			return true;
		}
		if (TypeName == "ref const auto")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bLeadingConst = true;
			OutPlaceholder.bIsRef = true;
			return true;
		}
		if (TypeName == "const ref auto")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bTrailingConst = true;
			OutPlaceholder.bIsRef = true;
			return true;
		}
		if (TypeName == "const ref const auto")
		{
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bLeadingConst = true;
			OutPlaceholder.bTrailingConst = true;
			OutPlaceholder.bIsRef = true;
			return true;
		}
		return false;
	}

	void VeroScriptCompiler::SyncReturnDeductionCacheOwner() const
	{
		if (CacheOwnerProgram != ActiveProgram || CacheOwnerModule != Module.get())
		{
			DeducedReturnCache.clear();
			ActiveReturnDeductionStack.clear();
			ActiveDecltypeStack.clear();
			ParsedDecltypeCache.clear();
			ConstructorSpecializations.clear();
			GenericLambdaSpecializations.clear();
			NextGenericLambdaEnvId = 0;
			CacheOwnerProgram = ActiveProgram;
			CacheOwnerModule = Module.get();
		}
	}

	bool VeroScriptCompiler::TryGetSettledDeducedReturnType(
	    const std::string& InstanceKey,
	    std::string& OutReturnType) const
	{
		SyncReturnDeductionCacheOwner();
		const auto It = DeducedReturnCache.find(InstanceKey);
		if (It != DeducedReturnCache.end() && It->second.State == EReturnDeductionState::Settled)
		{
			OutReturnType = It->second.DeducedType;
			return true;
		}
		return false;
	}

	bool VeroScriptCompiler::ValidateReferenceReturnLifetime(
	    const FExpr& ReturnExpression,
	    const FSourceLocation& Location,
	    const bool bReportErrors) const
	{
		const FExpr& CandidateExpr = UnwrapRefOperand(ReturnExpression);

		const auto IsReferenceLocal = [this](const std::string& Name) -> bool
		{
			for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It)
			{
				if (It->StaticLocals.find(Name) != It->StaticLocals.end())
				{
					return true;
				}
				if (It->Locals.find(Name) != It->Locals.end())
				{
					const auto Slot = It->Locals.at(Name);
					const bool bRefParam = CurrentFunction &&
					    Slot < CurrentFunction->ParamFlags.size() &&
					    (CurrentFunction->ParamFlags[Slot] & (BytecodeParamFlagRef | BytecodeParamFlagConstRef)) != 0;
					const bool bCapture = CurrentFunction &&
					    Slot >= CurrentFunction->ParamCount &&
					    Slot - CurrentFunction->ParamCount < CurrentFunction->Captures.size();
					return bRefParam || bCapture || It->LocalRefs.find(Name) != It->LocalRefs.end();
				}
			}
			return false;
		};

		const auto HasStableRoot = [this, &IsReferenceLocal](
		                               const FExpr& Candidate,
		                               const auto& Self) -> bool
		{
			std::string RawType;
			if (TryResolveExprRawTypeName(Candidate, RawType) && Runtime::IsReferenceTypeName(RawType))
			{
				return true;
			}
			switch (Candidate.Kind)
			{
			case EExprKind::This:
				return true;
			case EExprKind::Call:
			case EExprKind::MethodCall:
				// Only reference-returning calls (handled above) have a stable root.
				// Value-returning calls produce temporaries whose storage/fields cannot be returned by ref.
				return false;
			case EExprKind::Identifier:
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(Candidate).Name;
					std::uint16_t Slot = 0;
					if (ResolveLocal(Name, Slot))
					{
						return IsReferenceLocal(Name);
					}
					if (!ResolveLocalStaticLinkageName(Name).empty())
					{
						return true;
					}
					std::uint16_t FieldIdx = 0;
					if (ResolveThisField(Name, FieldIdx))
					{
						return true;
					}
					const std::string GlobalLinkage = ResolveGlobalLinkageName(Name, CurrentModulePath);
					return !GlobalLinkage.empty() && GlobalVarTypes.count(GlobalLinkage) != 0;
				}
			case EExprKind::MemberAccess:
				{
					const auto& Member = static_cast<const FMemberAccessExpr&>(Candidate);
					if (!Member.Object)
					{
						return false;
					}
					std::string GlobalName, StaticType, AccessOwner;
					bool bStaticConst = false, bTypeReceiver = false;
					if (TryResolveStaticField(*Member.Object, Member.Member, GlobalName, StaticType,
					        bStaticConst, AccessOwner, bTypeReceiver) ||
					    TryResolveNamespaceQualifiedGlobal(*Member.Object, Member.Member, GlobalName))
					{
						return true;
					}
					return Self(*Member.Object, Self);
				}
			case EExprKind::IndexAccess:
				{
					const auto& Index = static_cast<const FIndexAccessExpr&>(Candidate);
					return Index.Object && Self(*Index.Object, Self);
				}
			default:
				return false;
			}
		};

		if (!HasStableRoot(CandidateExpr, HasStableRoot))
		{
			if (bReportErrors)
			{
				if (CandidateExpr.Kind == EExprKind::Identifier)
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(CandidateExpr).Name;
					std::uint16_t Slot = 0;
					if (ResolveLocal(Name, Slot))
					{
						ReportError("cannot return a reference to an ordinary stack local", Location);
						return false;
					}
				}
				ReportError("reference return would outlive stack-owned or temporary storage", Location);
			}
			return false;
		}
		return true;
	}

	bool VeroScriptCompiler::DeduceReturnTypeFromBody(
	    const FBlockStmt& Body,
	    const FPlaceholderSpec& Placeholder,
	    const std::string& InstanceKey,
	    const std::string& DisplayName,
	    const std::string& DeclModulePath,
	    const std::string& DeclNamespace,
	    const std::string& OwnerTypeLinkage,
	    const bool bIsConstMethod,
	    const std::vector<FFunctionParam>& Parameters,
	    const std::unordered_map<std::string, std::string>& TypeSubst,
	    std::string& OutDeducedType,
	    const FSourceLocation& FallbackLocation,
	    const bool bAllowEmptyAsVoid,
	    const bool bCheckExportVisibility,
	    const std::vector<FBytecodeCapture>* Captures,
	    const std::uint16_t OwnerTypeIndex,
	    const std::string* LexicalAccessLinkage,
	    const bool bBypassCache) const
	{
		OutDeducedType.clear();
		if (!ActiveProgram)
		{
			return false;
		}
		SyncReturnDeductionCacheOwner();
		CheckAnalysisCancellation();

		// Pure signature queries (e.g. FTemplateCallTypeQuery) may ONLY read already-settled results.
		if (bInPureSignatureQuery)
		{
			return bBypassCache ? false : TryGetSettledDeducedReturnType(InstanceKey, OutDeducedType);
		}

		// Check cache state (when caching is enabled).
		if (!bBypassCache)
		{
			if (const auto It = DeducedReturnCache.find(InstanceKey); It != DeducedReturnCache.end())
			{
				const FDeducedReturnEntry& Existing = It->second;
				if (Existing.State == EReturnDeductionState::Settled)
				{
					OutDeducedType = Existing.DeducedType;
					return true;
				}
				if (Existing.State == EReturnDeductionState::Failed)
				{
					if (!HasError() && !Existing.ErrorMessage.empty())
					{
						ReportError(Existing.ErrorMessage,
						    Existing.ErrorLocation.Line > 0 ? Existing.ErrorLocation : FallbackLocation);
					}
					return false;
				}
				if (Existing.State == EReturnDeductionState::InProgress)
				{
					// R11: Direct self-recursion is allowed after at least one independent return
					// has established a tentative type for this exact instance.
					if (!ActiveReturnDeductionStack.empty() &&
					    ActiveReturnDeductionStack.back() == InstanceKey &&
					    !Existing.TentativeType.empty())
					{
						OutDeducedType = Existing.TentativeType;
						return true;
					}
					std::string Chain;
					for (const auto& EntryKey : ActiveReturnDeductionStack)
					{
						if (!Chain.empty()) Chain += " -> ";
						Chain += EntryKey;
					}
					if (!Chain.empty()) Chain += " -> ";
					Chain += InstanceKey;
					ReportError(
					    "cannot deduce return type due to recursive or cyclic dependency (" + Chain +
					        "); specify an explicit return type",
					    FallbackLocation);
					return false;
				}
			}
		}

		// Mark InProgress with RAII rollback guard so cancellation never leaves half-baked cache entries.
		FDeducedReturnEntry LocalEntry;
		FDeducedReturnEntry& CacheEntry = bBypassCache ? LocalEntry : DeducedReturnCache[InstanceKey];
		CacheEntry.State = EReturnDeductionState::InProgress;
		if (!bBypassCache)
		{
			ActiveReturnDeductionStack.push_back(InstanceKey);
		}

		bool bCompletedNormally = false;
		struct FDeductionRollbackGuard
		{
			std::unordered_map<std::string, FDeducedReturnEntry>& Cache;
			std::vector<std::string>& Stack;
			const std::string& Key;
			bool& bCommitted;
			bool bBypass;
			~FDeductionRollbackGuard()
			{
				if (bBypass)
				{
					return;
				}
				if (!Stack.empty() && Stack.back() == Key)
				{
					Stack.pop_back();
				}
				if (!bCommitted)
				{
					Cache.erase(Key);
				}
			}
		} RollbackGuard{DeducedReturnCache, ActiveReturnDeductionStack, InstanceKey, bCompletedNormally, bBypassCache};

		// Save compiler lexical/type state and set up a clean analysis environment (no bytecode emission).
		auto& MutableSelf = *const_cast<VeroScriptCompiler*>(this);
		struct FStateGuard
		{
			VeroScriptCompiler& C;
			FBytecodeFunction* SavedFunction;
			std::vector<FScope> SavedScopes;
			std::vector<std::unordered_map<std::string, std::string>> SavedLocalAliases;
			std::string SavedModulePath;
			std::string SavedNamespace;
			std::string SavedOwnerLinkage;
			std::string SavedAccessLinkage;
			std::string SavedReturnType;
			std::string SavedExpectedType;
			std::unordered_map<std::string, std::string> SavedSubst;
			std::uint16_t SavedNextLocalSlot;
			std::uint32_t SavedFinallyDepth;
			FSourceLocation SavedEmitLoc;

			explicit FStateGuard(VeroScriptCompiler& InC)
			    : C(InC)
			    , SavedFunction(InC.CurrentFunction)
			    , SavedScopes(std::move(InC.Scopes))
			    , SavedLocalAliases(std::move(InC.LocalTypeAliasScopes))
			    , SavedModulePath(InC.CurrentModulePath)
			    , SavedNamespace(InC.CurrentNamespacePrefix)
			    , SavedOwnerLinkage(InC.CurrentOwnerTypeLinkage)
			    , SavedAccessLinkage(InC.CurrentAccessFunctionLinkage)
			    , SavedReturnType(InC.CurrentFunctionReturnType)
			    , SavedExpectedType(InC.ExpressionExpectedType)
			    , SavedSubst(InC.ActiveTypeSubst)
			    , SavedNextLocalSlot(InC.NextLocalSlot)
			    , SavedFinallyDepth(InC.ActiveFinallyDepth)
			    , SavedEmitLoc(InC.CurrentEmitLocation)
			{
			}
			~FStateGuard()
			{
				C.CurrentFunction = SavedFunction;
				C.Scopes = std::move(SavedScopes);
				C.LocalTypeAliasScopes = std::move(SavedLocalAliases);
				C.CurrentModulePath = std::move(SavedModulePath);
				C.CurrentNamespacePrefix = std::move(SavedNamespace);
				C.CurrentOwnerTypeLinkage = std::move(SavedOwnerLinkage);
				C.CurrentAccessFunctionLinkage = std::move(SavedAccessLinkage);
				C.CurrentFunctionReturnType = std::move(SavedReturnType);
				C.ExpressionExpectedType = std::move(SavedExpectedType);
				C.ActiveTypeSubst = std::move(SavedSubst);
				C.NextLocalSlot = SavedNextLocalSlot;
				C.ActiveFinallyDepth = SavedFinallyDepth;
				C.CurrentEmitLocation = SavedEmitLoc;
			}
		} StateGuard(MutableSelf);

		FBytecodeFunction SynthFunc;
		SynthFunc.Name = InstanceKey;
		SynthFunc.ModulePath = DeclModulePath;
		SynthFunc.bIsMethod = !OwnerTypeLinkage.empty() || OwnerTypeIndex != static_cast<std::uint16_t>(-1);
		SynthFunc.bIsConstMethod = bIsConstMethod;
		SynthFunc.OwnerTypeIndex = OwnerTypeIndex;
		if (SynthFunc.OwnerTypeIndex == static_cast<std::uint16_t>(-1) && !OwnerTypeLinkage.empty() && Module)
		{
			for (std::uint16_t TI = 0; TI < static_cast<std::uint16_t>(Module->Types.size()); ++TI)
			{
				if (Module->Types[TI].Name == OwnerTypeLinkage)
				{
					SynthFunc.OwnerTypeIndex = TI;
					break;
				}
			}
		}
		SynthFunc.ParamCount = static_cast<std::uint8_t>((std::min)(Parameters.size(), std::size_t{255}));
		SynthFunc.ParamFlags.reserve(Parameters.size());
		if (Captures)
		{
			SynthFunc.Captures = *Captures;
		}

		MutableSelf.CurrentFunction = &SynthFunc;
		MutableSelf.Scopes.clear();
		MutableSelf.LocalTypeAliasScopes.clear();
		MutableSelf.CurrentModulePath = Body.DefinitionModulePath.empty() ? DeclModulePath : Body.DefinitionModulePath;
		MutableSelf.CurrentNamespacePrefix = Body.DefinitionModulePath.empty() ? DeclNamespace : Body.DefinitionNamespace;
		MutableSelf.CurrentOwnerTypeLinkage = OwnerTypeLinkage;
		MutableSelf.CurrentAccessFunctionLinkage = (LexicalAccessLinkage && !LexicalAccessLinkage->empty()) ? *LexicalAccessLinkage : InstanceKey;
		MutableSelf.CurrentFunctionReturnType.clear();
		MutableSelf.ExpressionExpectedType.clear();
		MutableSelf.ActiveTypeSubst = TypeSubst;
		MutableSelf.NextLocalSlot = 0;
		MutableSelf.ActiveFinallyDepth = 0;
		MutableSelf.CurrentEmitLocation = FallbackLocation;

		// Bind parameters into the analysis scope.
		MutableSelf.BeginScope();
		for (std::size_t Idx = 0; Idx < Parameters.size(); ++Idx)
		{
			const FFunctionParam& Param = Parameters[Idx];
			const std::string& LocalName = Body.DefinitionParameterNames.empty()
			    ? Param.Name
			    : (Idx < Body.DefinitionParameterNames.size() ? Body.DefinitionParameterNames[Idx] : Param.Name);
			MutableSelf.AllocateLocal(LocalName);
			const std::string RawParamType = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeName(EffectiveParamTypeName(Param)), DeclModulePath),
			    DeclModulePath);
			const auto Norm = NormalizeTypeQualifiers(RawParamType, Param.bIsConst, DeclModulePath);
			std::string LocalType = Param.bIsVariadic
			    ? MakeDynamicArrayTypeName(Norm.CanonicalElementType())
			    : Norm.ValueType();
			MutableSelf.Scopes.back().LocalTypes.emplace(LocalName, std::move(LocalType));
			std::uint8_t Flag = 0;
			if (!Param.bIsVariadic && Norm.bSlotConst)
			{
				MutableSelf.Scopes.back().LocalConsts.insert(LocalName);
			}
			if (Param.bIsRef)
			{
				MutableSelf.Scopes.back().LocalRefs.insert(LocalName);
				Flag |= BytecodeParamFlagRef;
				if (Norm.bSlotConst)
				{
					Flag |= BytecodeParamFlagConstRef;
				}
			}
			SynthFunc.ParamFlags.push_back(Flag);
		}
		if (Captures)
		{
			for (const FBytecodeCapture& Capture : *Captures)
			{
				MutableSelf.AllocateLocal(Capture.Name);
				MutableSelf.Scopes.back().LocalTypes.emplace(Capture.Name, Capture.TypeName);
				if (!Capture.bWritable)
				{
					MutableSelf.Scopes.back().LocalConsts.insert(Capture.Name);
				}
				if (Capture.Mode == EClosureCaptureMode::Reference)
				{
					MutableSelf.Scopes.back().LocalRefs.insert(Capture.Name);
				}
			}
		}

		// Lower `if constexpr` branches so discarded branches do NOT participate in return deduction.
		std::unique_ptr<FBlockStmt> LoweredBody;
		if (!MutableSelf.LowerConstantBranches(Body, LoweredBody, &Parameters))
		{
			CacheEntry.State = EReturnDeductionState::Failed;
			CacheEntry.ErrorMessage = HasError() ? Error.Message : "failed to evaluate if constexpr during return deduction";
			CacheEntry.ErrorLocation = HasError()
			    ? FSourceLocation{Error.Location.FileLabel, Error.Location.Line, Error.Location.Column}
			    : FallbackLocation;
			bCompletedNormally = true;
			return false;
		}
		const FBlockStmt& EffectiveBody = LoweredBody ? *LoweredBody : Body;

		bool bHasAnyReturn = false;
		std::string DeducedType;
		FSourceLocation FirstReturnLoc = {};
		std::string FailureMsg;
		FSourceLocation FailureLoc = FallbackLocation;

		const auto FailDeduction = [&](std::string Msg, const FSourceLocation& Loc) -> bool
		{
			FailureMsg = std::move(Msg);
			FailureLoc = Loc.Line > 0 ? Loc : FallbackLocation;
			ReportError(FailureMsg, FailureLoc);
			return false;
		};

		// Deduce type of a single `return` statement according to Placeholder.
		const auto DeduceSingleReturn = [&](const FReturnStmt& ReturnStmt, std::string& OutType) -> bool
		{
			OutType.clear();
			const FSourceLocation RetLoc = ReturnStmt.Location.Line > 0 ? ReturnStmt.Location : FallbackLocation;
			if (MutableSelf.ActiveFinallyDepth != 0)
			{
				return FailDeduction("return cannot leave a finally block", RetLoc);
			}

			// Case 1: Bare `return;`
			if (!ReturnStmt.Value)
			{
				const bool bAllowsVoid =
				    (Placeholder.Kind == EPlaceholderKind::DecltypeAuto) ||
				    (Placeholder.Kind == EPlaceholderKind::Auto &&
				        !Placeholder.bLeadingConst && !Placeholder.bTrailingConst && !Placeholder.bIsRef);
				if (!bAllowsVoid)
				{
					return FailDeduction(
					    "cannot deduce qualified or reference return type from bare 'return;'",
					    RetLoc);
				}
				OutType = "void";
				return true;
			}

			const FExpr& ValExpr = *ReturnStmt.Value;

			// Reject contextless expressions (R4 / Section 5.2.5)
			if (ValExpr.Kind == EExprKind::NullptrLiteral)
			{
				return FailDeduction(
				    "cannot deduce return type from untyped null literal; specify an explicit type",
				    RetLoc);
			}
			if (ValExpr.Kind == EExprKind::ArrayInit &&
			    static_cast<const FArrayInitExpr&>(ValExpr).TypeName.empty())
			{
				return FailDeduction(
				    "cannot deduce return type from untyped braced-init-list; specify an explicit type",
				    RetLoc);
			}
			if (ValExpr.Kind == EExprKind::MapInit &&
			    static_cast<const FMapInitExpr&>(ValExpr).TypeName.empty())
			{
				return FailDeduction(
				    "cannot deduce return type from untyped map-init-list; specify an explicit type",
				    RetLoc);
			}
			if (ValExpr.Kind == EExprKind::Lambda)
			{
				const auto& Lam = static_cast<const FLambdaExpr&>(ValExpr);
				for (const auto& P : Lam.Parameters)
				{
					if (P.TypeName.empty())
					{
						return FailDeduction(
						    "cannot deduce return type from context-dependent lambda with untyped parameters",
						    RetLoc);
					}
				}
			}

			// Case 2a: `decltype(auto)` (RET-05)
			if (Placeholder.Kind == EPlaceholderKind::DecltypeAuto)
			{
				const bool bParen = IsExpressionParenthesized(ValExpr);
				std::string ExactType;
				if (!ResolveDecltypeExpression(ValExpr, bParen, ExactType, RetLoc, true))
				{
					FailureMsg = HasError() ? Error.Message : "cannot deduce decltype(auto) return type";
					FailureLoc = HasError()
					    ? FSourceLocation{Error.Location.FileLabel, Error.Location.Line, Error.Location.Column}
					    : RetLoc;
					return false;
				}
				if (Runtime::IsReferenceTypeName(ExactType))
				{
					if (!ValidateReferenceReturnLifetime(ValExpr, RetLoc, true))
					{
						FailureMsg = HasError() ? Error.Message : "reference return would outlive storage";
						FailureLoc = RetLoc;
						return false;
					}
				}
				else if (ExactType != "void")
				{
					// By-value decltype(auto) return normalizes top-level slot const like explicit by-value return.
					const auto Norm = NormalizeTypeQualifiers(ExactType, false, CurrentModulePath);
					ExactType = Norm.ValueType();
				}
				OutType = QualifyTypeName(ExactType, CurrentModulePath);
				return true;
			}

			// Case 2b: By-value `auto`, `const auto`, `auto const`, `const auto const`
			if (!Placeholder.bIsRef)
			{
				std::string ExprType;
				if (!TryResolveExprTypeName(ValExpr, ExprType) || ExprType.empty())
				{
					if (HasError())
					{
						FailureMsg = Error.Message;
						FailureLoc = FSourceLocation{Error.Location.FileLabel, Error.Location.Line, Error.Location.Column};
						return false;
					}
					return FailDeduction(
					    "cannot deduce return type from expression in '" + DisplayName + "'",
					    RetLoc);
				}
				if (ExprType == "nullptr")
				{
					return FailDeduction(
					    "cannot deduce return type from untyped null literal; specify an explicit type",
					    RetLoc);
				}
				if (ExprType == "void")
				{
					if (Placeholder.bLeadingConst || Placeholder.bTrailingConst)
					{
						return FailDeduction(
						    "cannot deduce qualified 'auto' return type from void expression",
						    RetLoc);
					}
					OutType = "void";
					return true;
				}
				// Apply Section 5.3 by-value qualifier matrix:
				// - Non-object-handle types strip top-level slot const (int / const auto -> int).
				// - Object-handle types preserve source object-const, apply leading const, strip slot const.
				const auto Norm = NormalizeTypeQualifiers(ExprType, false, CurrentModulePath);
				if (Norm.bIsObjectHandle)
				{
					const bool bFinalObjConst = Norm.bObjectConst || Placeholder.bLeadingConst;
					OutType = bFinalObjConst ? ("const " + Norm.BaseType) : Norm.BaseType;
				}
				else
				{
					OutType = Norm.BaseType;
				}
				OutType = QualifyTypeName(OutType, CurrentModulePath);
				return true;
			}

			// Case 2c: By-reference `auto&`, `const auto&`, `auto const&`, `const auto const&`
			std::string RawType;
			if (!TryResolveExprRawTypeName(ValExpr, RawType) || RawType.empty())
			{
				if (HasError())
				{
					FailureMsg = Error.Message;
					FailureLoc = FSourceLocation{Error.Location.FileLabel, Error.Location.Line, Error.Location.Column};
					return false;
				}
				return FailDeduction(
				    "cannot deduce reference return type from expression in '" + DisplayName + "'",
				    RetLoc);
			}
			if (RawType == "void")
			{
				return FailDeduction("cannot deduce reference return type from void expression", RetLoc);
			}
			if (!Runtime::IsReferenceTypeName(RawType) && !CanBindImplicitRefArgument(ValExpr, false))
			{
				return FailDeduction("cannot deduce reference return type from non-lvalue expression", RetLoc);
			}
			if (!ValidateReferenceReturnLifetime(ValExpr, RetLoc, true))
			{
				FailureMsg = HasError() ? Error.Message : "reference return would outlive storage";
				FailureLoc = RetLoc;
				return false;
			}

			const bool bSrcSlotConst = Runtime::IsReferenceTypeName(RawType)
			    ? Runtime::IsConstReferenceTypeName(RawType)
			    : IsConstAssignTarget(ValExpr);
			const std::string UnrefRaw = Runtime::IsReferenceTypeName(RawType)
			    ? std::string(Runtime::StripReferenceTypeName(RawType))
			    : RawType;
			const auto Norm = NormalizeTypeQualifiers(UnrefRaw, bSrcSlotConst, CurrentModulePath);

			if (Norm.bIsObjectHandle)
			{
				const bool bFinalObjConst = Norm.bObjectConst || Placeholder.bLeadingConst;
				const bool bFinalSlotConst = Norm.bSlotConst || Placeholder.bTrailingConst;
				// Section 5.3: widening `C` -> `const C` by reference requires a temporary conversion slot,
				// which cannot be returned from a function.
				if (!Norm.bObjectConst && bFinalObjConst)
				{
					return FailDeduction(
					    "cannot return reference that requires temporary object-const conversion slot for '" +
					        Norm.BaseType + "'",
					    RetLoc);
				}
				const std::string ValuePart = bFinalObjConst ? ("const " + Norm.BaseType) : Norm.BaseType;
				OutType = bFinalSlotConst ? ("const ref " + ValuePart) : ("ref " + ValuePart);
			}
			else
			{
				const bool bFinalSlotConst = Norm.bSlotConst || Placeholder.bLeadingConst || Placeholder.bTrailingConst;
				OutType = bFinalSlotConst ? ("const ref " + Norm.BaseType) : ("ref " + Norm.BaseType);
			}
			OutType = QualifyTypeName(OutType, CurrentModulePath);
			return true;
		};

		// Register a local variable declaration in the analysis scope without emitting bytecode.
		const auto RegisterLocalVarDecl = [&](const FVarDeclStmt& VarDecl) -> bool
		{
			std::string EffType = SubstituteTypeName(VarDecl.TypeName);
			bool bIsRef = VarDecl.bIsRef;
			bool bIsConst = VarDecl.bIsConst;

			if (EffType == "decltype(auto)" || VarDecl.TypePlaceholder.Kind == EPlaceholderKind::DecltypeAuto)
			{
				if (!VarDecl.Initializer)
				{
					return FailDeduction("'decltype(auto)' variable requires an initializer", VarDecl.Location);
				}
				const bool bParen = IsExpressionParenthesized(*VarDecl.Initializer);
				std::string Resolved;
				if (!ResolveDecltypeExpression(*VarDecl.Initializer, bParen, Resolved, VarDecl.Location, true))
				{
					FailureMsg = HasError() ? Error.Message : "cannot deduce decltype(auto) variable type";
					FailureLoc = VarDecl.Location;
					return false;
				}
				if (Runtime::IsReferenceTypeName(Resolved))
				{
					bIsRef = true;
					bIsConst = Runtime::IsConstReferenceTypeName(Resolved);
					EffType = std::string(Runtime::StripReferenceTypeName(Resolved));
				}
				else
				{
					const auto Norm = NormalizeTypeQualifiers(Resolved, false, CurrentModulePath);
					bIsConst = Norm.bSlotConst;
					EffType = Norm.ValueType();
				}
			}
			else if (EffType == "auto" || EffType == "const auto")
			{
				const bool bLeadingConstAuto = (EffType == "const auto");
				if (VarDecl.Initializer)
				{
					std::string Inferred;
					if (TryResolveExprTypeName(*VarDecl.Initializer, Inferred) && !Inferred.empty() && Inferred != "nullptr")
					{
						if (bLeadingConstAuto)
						{
							const auto Norm = NormalizeTypeQualifiers(Inferred, false, CurrentModulePath);
							if (Norm.bIsObjectHandle)
							{
								EffType = "const " + Norm.BaseType;
							}
							else
							{
								EffType = Norm.BaseType;
								bIsConst = true;
							}
						}
						else
						{
							EffType = Inferred;
						}
					}
				}
			}
			else
			{
				EffType = QualifyTypeName(NormalizeTypeAlias(EffType, CurrentModulePath), CurrentModulePath);
				if (Runtime::IsReferenceTypeName(EffType))
				{
					bIsRef = true;
					bIsConst = bIsConst || Runtime::IsConstReferenceTypeName(EffType);
					EffType = std::string(Runtime::StripReferenceTypeName(EffType));
				}
			}

			if (!EffType.empty() && EffType != "auto" && EffType != "const auto")
			{
				const auto Norm = NormalizeTypeQualifiers(EffType, bIsConst, CurrentModulePath);
				MutableSelf.AllocateLocal(VarDecl.Name);
				MutableSelf.Scopes.back().LocalTypes[VarDecl.Name] = Norm.ValueType();
				if (Norm.bSlotConst)
				{
					MutableSelf.Scopes.back().LocalConsts.insert(VarDecl.Name);
				}
				if (bIsRef)
				{
					MutableSelf.Scopes.back().LocalRefs.insert(VarDecl.Name);
				}
				if (VarDecl.bConstexpr && VarDecl.Initializer)
				{
					const auto Eval = EvaluateTemplateExpression(*VarDecl.Initializer, CurrentModulePath, ActiveTypeSubst, CurrentNamespacePrefix, true);
					if (Eval.Succeeded())
					{
						MutableSelf.Scopes.back().TemplateConstants[VarDecl.Name] = Eval.Value;
					}
				}
			}
			return true;
		};

		// Walk statements in source order, collecting all participating `return` statements.
		std::function<bool(const FStmt&)> WalkStmt = [&](const FStmt& Stmt) -> bool
		{
			CheckAnalysisCancellation();
			MutableSelf.CurrentEmitLocation = Stmt.Location;
			switch (Stmt.Kind)
			{
			case EStmtKind::Block:
				{
					const auto& Blk = static_cast<const FBlockStmt&>(Stmt);
					MutableSelf.BeginScope();
					for (const auto& Child : Blk.Statements)
					{
						if (Child && !WalkStmt(*Child))
						{
							MutableSelf.EndScope();
							return false;
						}
					}
					MutableSelf.EndScope();
					return true;
				}
			case EStmtKind::VarDecl:
				return RegisterLocalVarDecl(static_cast<const FVarDeclStmt&>(Stmt));
			case EStmtKind::VarDeclGroup:
				{
					const auto& Group = static_cast<const FVarDeclGroupStmt&>(Stmt);
					for (const auto& Decl : Group.Declarations)
					{
						if (Decl && !RegisterLocalVarDecl(*Decl))
						{
							return false;
						}
					}
					return true;
				}
			case EStmtKind::TypeAlias:
				{
					const auto& Alias = static_cast<const FTypeAliasStmt&>(Stmt);
					std::string Target = QualifyTypeName(
					    NormalizeTypeAlias(SubstituteTypeName(Alias.TypeName), CurrentModulePath),
					    CurrentModulePath);
					if (!MutableSelf.LocalTypeAliasScopes.empty())
					{
						MutableSelf.LocalTypeAliasScopes.back()[Alias.Name] = std::move(Target);
					}
					return true;
				}
			case EStmtKind::If:
				{
					const auto& IfStmt = static_cast<const FIfStmt&>(Stmt);
					MutableSelf.BeginScope();
					if (IfStmt.Init && !WalkStmt(*IfStmt.Init))
					{
						MutableSelf.EndScope();
						return false;
					}
					if (IfStmt.ThenBranch && !WalkStmt(*IfStmt.ThenBranch))
					{
						MutableSelf.EndScope();
						return false;
					}
					if (IfStmt.ElseBranch && !WalkStmt(*IfStmt.ElseBranch))
					{
						MutableSelf.EndScope();
						return false;
					}
					MutableSelf.EndScope();
					return true;
				}
			case EStmtKind::While:
				{
					const auto& WhileStmt = static_cast<const FWhileStmt&>(Stmt);
					return !WhileStmt.Body || WalkStmt(*WhileStmt.Body);
				}
			case EStmtKind::DoWhile:
				{
					const auto& DoStmt = static_cast<const FDoWhileStmt&>(Stmt);
					return !DoStmt.Body || WalkStmt(*DoStmt.Body);
				}
			case EStmtKind::For:
				{
					const auto& ForStmt = static_cast<const FForStmt&>(Stmt);
					MutableSelf.BeginScope();
					if (ForStmt.Init && !WalkStmt(*ForStmt.Init))
					{
						MutableSelf.EndScope();
						return false;
					}
					const bool bOk = !ForStmt.Body || WalkStmt(*ForStmt.Body);
					MutableSelf.EndScope();
					return bOk;
				}
			case EStmtKind::ForEach:
				{
					const auto& ForEach = static_cast<const FForEachStmt&>(Stmt);
					MutableSelf.BeginScope();
					if (ForEach.Collection && !ForEach.ElementName.empty())
					{
						std::string IterType;
						if (TryResolveExprTypeName(*ForEach.Collection, IterType) && !IterType.empty())
						{
							std::string ElemType;
							const std::string Bare(Runtime::StripAllConstQualifiers(IterType));
							if (Runtime::IsDynamicArrayTypeName(Bare) || Runtime::IsNativeArrayTypeName(Bare))
							{
								TryResolveIndexElementTypeName(*ForEach.Collection, ElemType);
							}
							if (!ElemType.empty())
							{
								MutableSelf.AllocateLocal(ForEach.ElementName);
								MutableSelf.Scopes.back().LocalTypes[ForEach.ElementName] = ElemType;
								if (ForEach.bIsRef)
								{
									MutableSelf.Scopes.back().LocalRefs.insert(ForEach.ElementName);
								}
								if (ForEach.bIsConst)
								{
									MutableSelf.Scopes.back().LocalConsts.insert(ForEach.ElementName);
								}
							}
						}
					}
					const bool bOk = !ForEach.Body || WalkStmt(*ForEach.Body);
					MutableSelf.EndScope();
					return bOk;
				}
			case EStmtKind::Switch:
				{
					const auto& SwitchStmt = static_cast<const FSwitchStmt&>(Stmt);
					MutableSelf.BeginScope();
					if (SwitchStmt.Init && !WalkStmt(*SwitchStmt.Init))
					{
						MutableSelf.EndScope();
						return false;
					}
					for (const auto& Case : SwitchStmt.Cases)
					{
						if (Case.Body && !WalkStmt(*Case.Body))
						{
							MutableSelf.EndScope();
							return false;
						}
					}
					MutableSelf.EndScope();
					return true;
				}
			case EStmtKind::Try:
				{
					const auto& TryStmt = static_cast<const FTryStmt&>(Stmt);
					if (TryStmt.TryBlock && !WalkStmt(*TryStmt.TryBlock))
					{
						return false;
					}
					for (const auto& Catch : TryStmt.Catches)
					{
						MutableSelf.BeginScope();
						if (!Catch.Name.empty() && !Catch.TypeName.empty())
						{
							MutableSelf.AllocateLocal(Catch.Name);
							MutableSelf.Scopes.back().LocalTypes[Catch.Name] = QualifyTypeName(
							    NormalizeTypeAlias(SubstituteTypeName(Catch.TypeName), CurrentModulePath),
							    CurrentModulePath);
						}
						const bool bOk = !Catch.Body || WalkStmt(*Catch.Body);
						MutableSelf.EndScope();
						if (!bOk)
						{
							return false;
						}
					}
					if (TryStmt.FinallyBlock)
					{
						++MutableSelf.ActiveFinallyDepth;
						const bool bOk = WalkStmt(*TryStmt.FinallyBlock);
						--MutableSelf.ActiveFinallyDepth;
						if (!bOk)
						{
							return false;
						}
					}
					return true;
				}
			case EStmtKind::Return:
				{
					const auto& ReturnStmt = static_cast<const FReturnStmt&>(Stmt);
					std::string CandidateType;
					if (!DeduceSingleReturn(ReturnStmt, CandidateType))
					{
						return false;
					}
					if (!bHasAnyReturn)
					{
						bHasAnyReturn = true;
						DeducedType = CandidateType;
						FirstReturnLoc = ReturnStmt.Location;
						// Publish tentative type for direct self-recursion (R11).
						CacheEntry.TentativeType = DeducedType;
						CacheEntry.FirstReturnLocation = FirstReturnLoc;
					}
					else if (CandidateType != DeducedType)
					{
						return FailDeduction(
						    "inconsistent deduced return types in '" + DisplayName + "': '" +
						        MutableSelf.DisplayTypeName(DeducedType) + "' (at line " +
						        std::to_string(FirstReturnLoc.Line) + ") vs '" +
						        MutableSelf.DisplayTypeName(CandidateType) + "'",
						    ReturnStmt.Location);
					}
					return true;
				}
			default:
				return true;
			}
		};

		// Walk the body statements directly in the parameter scope.
		bool bWalkOk = true;
		for (const auto& Child : EffectiveBody.Statements)
		{
			if (Child && !WalkStmt(*Child))
			{
				bWalkOk = false;
				break;
			}
		}

		if (!bWalkOk)
		{
			CacheEntry.State = EReturnDeductionState::Failed;
			CacheEntry.ErrorMessage = FailureMsg;
			CacheEntry.ErrorLocation = FailureLoc;
			bCompletedNormally = true;
			return false;
		}

		if (!bHasAnyReturn)
		{
			const bool bAllowsVoid = bAllowEmptyAsVoid &&
			    ((Placeholder.Kind == EPlaceholderKind::DecltypeAuto) ||
			        (Placeholder.Kind == EPlaceholderKind::Auto &&
			            !Placeholder.bLeadingConst && !Placeholder.bTrailingConst && !Placeholder.bIsRef));
			if (!bAllowsVoid)
			{
				CacheEntry.State = EReturnDeductionState::Failed;
				CacheEntry.ErrorMessage = "cannot deduce qualified or reference return type with no return statements";
				CacheEntry.ErrorLocation = FallbackLocation;
				ReportError(CacheEntry.ErrorMessage, FallbackLocation);
				bCompletedNormally = true;
				return false;
			}
			DeducedType = "void";
		}

		// R12 / Section 5.4: An exported function's deduced return type must not leak a module-private type.
		if (bCheckExportVisibility && DeducedType != "void" && !DeclModulePath.empty())
		{
			if (DeducedType.find('\x1F') != std::string::npos)
			{
				CacheEntry.State = EReturnDeductionState::Failed;
				CacheEntry.ErrorMessage = "exported function '" + DisplayName +
				    "' cannot deduce private return type '" + MutableSelf.DisplayTypeName(DeducedType) + "'";
				CacheEntry.ErrorLocation = FallbackLocation;
				ReportError(CacheEntry.ErrorMessage, FallbackLocation);
				bCompletedNormally = true;
				return false;
			}
		}

		CacheEntry.State = EReturnDeductionState::Settled;
		CacheEntry.DeducedType = DeducedType;
		bCompletedNormally = true;
		OutDeducedType = std::move(DeducedType);

		// If a bytecode stub already exists for this function, keep its signature metadata in sync.
		if (Module)
		{
			const std::uint16_t FuncIdx = FindFunctionIndex(InstanceKey);
			if (FuncIdx != static_cast<std::uint16_t>(-1) && FuncIdx < Module->Functions.size())
			{
				FBytecodeFunction& Fn = Module->Functions[FuncIdx];
				Fn.bReturnsVoid = (OutDeducedType == "void");
				Fn.bReturnsRef = Runtime::IsReferenceTypeName(OutDeducedType);
				std::vector<std::string> ExistingParams;
				std::string ExistingRet;
				if (Runtime::ParseFunctionType(Fn.ClosureTypeName, ExistingParams, ExistingRet))
				{
					Fn.ClosureTypeName = Runtime::MakeFunctionTypeName(ExistingParams, OutDeducedType);
				}
			}
		}
		return true;
	}

	bool VeroScriptCompiler::ResolveFunctionReturnType(
	    const FFunctionDecl& Function,
	    const std::unordered_map<std::string, std::string>& TypeSubst,
	    std::string& OutReturnType,
	    const bool bReportErrors,
	    const std::vector<std::string>* ConcreteTypes) const
	{
		OutReturnType.clear();
		const std::string DeclNamespace = Function.Name.rfind('.') == std::string::npos
		    ? std::string{}
		    : Function.Name.substr(0, Function.Name.rfind('.'));

		FPlaceholderSpec Placeholder = Function.ReturnPlaceholder;
		if (!Placeholder.IsPlaceholder())
		{
			ParsePlaceholderSpecFromTypeName(Function.ReturnType, Placeholder);
		}

		// Case 1: Deduced return type (`auto`, `const auto`, `auto&`, `decltype(auto)`, etc.)
		if (Placeholder.IsPlaceholder() && !Function.bHasTrailingReturn)
		{
			if (!Function.Body)
			{
				if (bReportErrors)
				{
					ReportError("cannot deduce return type of function without definition: " + Function.Name,
					    Function.Location);
				}
				return false;
			}
			std::string InstanceKey = MakeFreeFunctionLinkageName(Function);
			if (ConcreteTypes && !ConcreteTypes->empty())
			{
				InstanceKey = MangleGenericInstanceName(InstanceKey, *ConcreteTypes);
			}
			else if (!TemplateParameterNames(Function).empty() && !TypeSubst.empty())
			{
				std::vector<std::string> DerivedConcrete;
				for (const auto& PName : TemplateParameterNames(Function))
				{
					const auto It = TypeSubst.find(PName);
					if (It != TypeSubst.end())
					{
						DerivedConcrete.push_back(It->second);
					}
				}
				if (DerivedConcrete.size() == TemplateParameterNames(Function).size())
				{
					InstanceKey = MangleGenericInstanceName(InstanceKey, DerivedConcrete);
				}
			}

			if (bInPureSignatureQuery)
			{
				return TryGetSettledDeducedReturnType(InstanceKey, OutReturnType);
			}
			if (TryGetSettledDeducedReturnType(InstanceKey, OutReturnType))
			{
				return true;
			}

			// Expand parameter packs in parameters & body if needed before deduction.
			std::unordered_map<std::string, std::string> ExpandedSubst = TypeSubst;
			std::vector<FFunctionParam> EffectiveParams = Function.Parameters;
			std::unique_ptr<FBlockStmt> ExpandedBodyOwner;
			const FBlockStmt* EffectiveBody = Function.Body.get();

			if (CompilerDetail::HasParameterPackInParams(Function.Parameters) ||
			    CompilerDetail::HasAnyPackInBindings(TypeSubst))
			{
				if (CompilerDetail::HasParameterPackInParams(Function.Parameters))
				{
					EffectiveParams.clear();
					std::string PackErr;
					if (!CompilerDetail::ExpandFunctionParameterList(
					        Function.Parameters, ExpandedSubst,
					        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
					        {
						        return SubstituteTypeNameWith(T, S);
					        },
					        EffectiveParams, ExpandedSubst, PackErr))
					{
						if (bReportErrors) ReportError(PackErr, Function.Location);
						return false;
					}
				}
				CompilerDetail::FPackExpansionCallbacks Callbacks;
				Callbacks.SubstituteType = [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
				{
					return SubstituteTypeNameWith(T, S);
				};
				Callbacks.ReportError = [this, bReportErrors](const std::string& Msg, const FSourceLocation& Loc)
				{
					if (bReportErrors) ReportError(Msg, Loc);
				};
				bool bExpandOk = true;
				ExpandedBodyOwner = CompilerDetail::ExpandPackSyntaxInBlock(*Function.Body, ExpandedSubst, Callbacks, bExpandOk);
				if (!bExpandOk || !ExpandedBodyOwner)
				{
					return false;
				}
				EffectiveBody = ExpandedBodyOwner.get();
			}

			return DeduceReturnTypeFromBody(
			    *EffectiveBody,
			    Placeholder,
			    InstanceKey,
			    Function.Name,
			    Function.ModulePath,
			    DeclNamespace,
			    std::string{},
			    false,
			    EffectiveParams,
			    ExpandedSubst,
			    OutReturnType,
			    Function.Location,
			    true,
			    Function.bExported);
		}

		// Case 2: Explicit trailing return type or return type containing `decltype(...)` (RET-04)
		std::string SubstRet = SubstituteTypeNameWith(Function.ReturnType, TypeSubst);
		if (Function.bHasTrailingReturn || SubstRet.find("decltype(") != std::string::npos)
		{
			auto& MutableSelf = *const_cast<VeroScriptCompiler*>(this);
			const auto SavedScopes = std::move(MutableSelf.Scopes);
			const auto SavedSubst = MutableSelf.ActiveTypeSubst;
			const auto SavedModule = MutableSelf.CurrentModulePath;
			const auto SavedNs = MutableSelf.CurrentNamespacePrefix;
			const auto SavedNextLocal = MutableSelf.NextLocalSlot;

			MutableSelf.Scopes.clear();
			MutableSelf.ActiveTypeSubst = TypeSubst;
			MutableSelf.CurrentModulePath = Function.ModulePath;
			MutableSelf.CurrentNamespacePrefix = DeclNamespace;
			MutableSelf.NextLocalSlot = 0;

			// Expand parameter packs if present so `decltype((args + ...))` can see expanded params.
			std::vector<FFunctionParam> EffectiveParams = Function.Parameters;
			if (CompilerDetail::HasParameterPackInParams(Function.Parameters))
			{
				EffectiveParams.clear();
				std::string PackErr;
				CompilerDetail::ExpandFunctionParameterList(
				    Function.Parameters, MutableSelf.ActiveTypeSubst,
				    [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
				    {
					    return SubstituteTypeNameWith(T, S);
				    },
				    EffectiveParams, MutableSelf.ActiveTypeSubst, PackErr);
			}

			MutableSelf.BeginScope();
			for (const FFunctionParam& Param : EffectiveParams)
			{
				MutableSelf.AllocateLocal(Param.Name);
				const std::string RawParamType = QualifyTypeName(
				    NormalizeTypeAlias(SubstituteTypeName(EffectiveParamTypeName(Param)), Function.ModulePath),
				    Function.ModulePath);
				const auto Norm = NormalizeTypeQualifiers(RawParamType, Param.bIsConst, Function.ModulePath);
				MutableSelf.Scopes.back().LocalTypes[Param.Name] = Param.bIsVariadic
				    ? MakeDynamicArrayTypeName(Norm.CanonicalElementType())
				    : Norm.ValueType();
				if (!Param.bIsVariadic && Norm.bSlotConst)
				{
					MutableSelf.Scopes.back().LocalConsts.insert(Param.Name);
				}
				if (Param.bIsRef)
				{
					MutableSelf.Scopes.back().LocalRefs.insert(Param.Name);
				}
			}

			bool bResolved = ResolveDecltypeInCompoundType(
			    SubstRet, Function.ModulePath, Function.Location, bReportErrors);
			if (bResolved)
			{
				OutReturnType = QualifyTypeName(
				    NormalizeTypeAlias(SubstRet, Function.ModulePath),
				    Function.ModulePath);
			}

			MutableSelf.Scopes = std::move(const_cast<std::vector<FScope>&>(SavedScopes));
			MutableSelf.ActiveTypeSubst = SavedSubst;
			MutableSelf.CurrentModulePath = SavedModule;
			MutableSelf.CurrentNamespacePrefix = SavedNs;
			MutableSelf.NextLocalSlot = SavedNextLocal;
			return bResolved;
		}

		// Case 3: Standard explicit return type
		OutReturnType = QualifyTypeName(
		    NormalizeTypeAlias(SubstRet, Function.ModulePath),
		    Function.ModulePath);
		return true;
	}

	bool VeroScriptCompiler::ResolveMethodReturnType(
	    const FMethodDecl& Method,
	    const std::string& OwnerLinkage,
	    const std::string& DeclModulePath,
	    const std::unordered_map<std::string, std::string>& TypeSubst,
	    std::string& OutReturnType,
	    const bool bReportErrors) const
	{
		OutReturnType.clear();
		const std::string DeclNamespace = OwnerLinkage.rfind('.') == std::string::npos
		    ? std::string{}
		    : OwnerLinkage.substr(0, OwnerLinkage.rfind('.'));

		FPlaceholderSpec Placeholder = Method.ReturnPlaceholder;
		if (!Placeholder.IsPlaceholder())
		{
			ParsePlaceholderSpecFromTypeName(Method.ReturnType, Placeholder);
		}

		// Case 1: Deduced return type on method
		if (Placeholder.IsPlaceholder() && !Method.bHasTrailingReturn)
		{
			if (Method.bVirtual || Method.bOverride || Method.bPureVirtual)
			{
				if (bReportErrors)
				{
					ReportError("virtual or override method cannot have deduced return type: " + Method.Name,
					    Method.Location);
				}
				return false;
			}
			// If this is a specialized method template signature, locate the original declaration for its Body.
			const FMethodDecl* BodyDecl = &Method;
			std::unordered_map<std::string, std::string> EffectiveSubst = TypeSubst;
			std::string EffectiveModule = DeclModulePath;
			if (!BodyDecl->Body)
			{
				if (const auto KeyIt = MethodSpecializationKeys.find(&Method); KeyIt != MethodSpecializationKeys.end())
				{
					if (const auto SpecIt = MethodSpecializations.find(KeyIt->second); SpecIt != MethodSpecializations.end())
					{
						BodyDecl = SpecIt->second.Declaration;
						EffectiveSubst = SpecIt->second.Bindings;
						EffectiveModule = SpecIt->second.ModulePath;
					}
				}
			}
			if (!BodyDecl || !BodyDecl->Body)
			{
				if (bReportErrors)
				{
					ReportError("cannot deduce return type of method without definition: " + Method.Name,
					    Method.Location);
				}
				return false;
			}

			const std::string InstanceKey = OwnerLinkage + "::" +
			    MakeMethodCallLeafName(Method.Name, Method, EffectiveModule, EffectiveSubst);

			if (bInPureSignatureQuery)
			{
				return TryGetSettledDeducedReturnType(InstanceKey, OutReturnType);
			}
			if (TryGetSettledDeducedReturnType(InstanceKey, OutReturnType))
			{
				return true;
			}

			std::vector<FFunctionParam> EffectiveParams = Method.Parameters;
			std::unique_ptr<FBlockStmt> ExpandedBodyOwner;
			const FBlockStmt* EffectiveBody = BodyDecl->Body.get();

			if (CompilerDetail::HasParameterPackInParams(Method.Parameters) ||
			    CompilerDetail::HasAnyPackInBindings(EffectiveSubst))
			{
				if (CompilerDetail::HasParameterPackInParams(Method.Parameters))
				{
					EffectiveParams.clear();
					std::string PackErr;
					if (!CompilerDetail::ExpandFunctionParameterList(
					        Method.Parameters, EffectiveSubst,
					        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
					        {
						        return SubstituteTypeNameWith(T, S);
					        },
					        EffectiveParams, EffectiveSubst, PackErr))
					{
						if (bReportErrors) ReportError(PackErr, Method.Location);
						return false;
					}
				}
				CompilerDetail::FPackExpansionCallbacks Callbacks;
				Callbacks.SubstituteType = [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
				{
					return SubstituteTypeNameWith(T, S);
				};
				Callbacks.ReportError = [this, bReportErrors](const std::string& Msg, const FSourceLocation& Loc)
				{
					if (bReportErrors) ReportError(Msg, Loc);
				};
				bool bExpandOk = true;
				ExpandedBodyOwner = CompilerDetail::ExpandPackSyntaxInBlock(*BodyDecl->Body, EffectiveSubst, Callbacks, bExpandOk);
				if (!bExpandOk || !ExpandedBodyOwner)
				{
					return false;
				}
				EffectiveBody = ExpandedBodyOwner.get();
			}

			return DeduceReturnTypeFromBody(
			    *EffectiveBody,
			    Placeholder,
			    InstanceKey,
			    OwnerLinkage + "::" + Method.Name,
			    EffectiveModule,
			    DeclNamespace,
			    Method.bIsStatic ? std::string{} : OwnerLinkage,
			    Method.bIsConst,
			    EffectiveParams,
			    EffectiveSubst,
			    OutReturnType,
			    Method.Location,
			    true,
			    false);
		}

		// Case 2: Explicit trailing return type or `decltype(...)` on method (RET-04)
		std::string SubstRet = SubstituteTypeNameWith(Method.ReturnType, TypeSubst);
		if (Method.bHasTrailingReturn || SubstRet.find("decltype(") != std::string::npos)
		{
			auto& MutableSelf = *const_cast<VeroScriptCompiler*>(this);
			const auto SavedScopes = std::move(MutableSelf.Scopes);
			const auto SavedSubst = MutableSelf.ActiveTypeSubst;
			const auto SavedModule = MutableSelf.CurrentModulePath;
			const auto SavedNs = MutableSelf.CurrentNamespacePrefix;
			const auto SavedOwner = MutableSelf.CurrentOwnerTypeLinkage;
			const auto SavedFunc = MutableSelf.CurrentFunction;
			const auto SavedNextLocal = MutableSelf.NextLocalSlot;

			FBytecodeFunction SynthFunc;
			SynthFunc.bIsMethod = !Method.bIsStatic;
			SynthFunc.bIsConstMethod = Method.bIsConst;

			MutableSelf.CurrentFunction = &SynthFunc;
			MutableSelf.Scopes.clear();
			MutableSelf.ActiveTypeSubst = TypeSubst;
			MutableSelf.CurrentModulePath = DeclModulePath;
			MutableSelf.CurrentNamespacePrefix = DeclNamespace;
			MutableSelf.CurrentOwnerTypeLinkage = OwnerLinkage;
			MutableSelf.NextLocalSlot = 0;

			MutableSelf.BeginScope();
			for (const FFunctionParam& Param : Method.Parameters)
			{
				MutableSelf.AllocateLocal(Param.Name);
				const std::string RawParamType = QualifyTypeName(
				    NormalizeTypeAlias(SubstituteTypeName(Param.TypeName), DeclModulePath),
				    DeclModulePath);
				const auto Norm = NormalizeTypeQualifiers(RawParamType, Param.bIsConst, DeclModulePath);
				MutableSelf.Scopes.back().LocalTypes[Param.Name] = Param.bIsVariadic
				    ? MakeDynamicArrayTypeName(Norm.CanonicalElementType())
				    : Norm.ValueType();
				if (!Param.bIsVariadic && Norm.bSlotConst)
				{
					MutableSelf.Scopes.back().LocalConsts.insert(Param.Name);
				}
				if (Param.bIsRef)
				{
					MutableSelf.Scopes.back().LocalRefs.insert(Param.Name);
				}
			}

			bool bResolved = ResolveDecltypeInCompoundType(
			    SubstRet, DeclModulePath, Method.Location, bReportErrors);
			if (bResolved)
			{
				OutReturnType = QualifyTypeName(
				    NormalizeTypeAlias(SubstRet, DeclModulePath),
				    DeclModulePath);
			}

			MutableSelf.CurrentFunction = SavedFunc;
			MutableSelf.Scopes = std::move(const_cast<std::vector<FScope>&>(SavedScopes));
			MutableSelf.ActiveTypeSubst = SavedSubst;
			MutableSelf.CurrentModulePath = SavedModule;
			MutableSelf.CurrentNamespacePrefix = SavedNs;
			MutableSelf.CurrentOwnerTypeLinkage = SavedOwner;
			MutableSelf.NextLocalSlot = SavedNextLocal;
			return bResolved;
		}

		// Case 3: Standard explicit return type (preserve method namespace & owner subst via QualifyMethodTypeName)
		OutReturnType = QualifyMethodTypeName(Method, Method.ReturnType, DeclModulePath, TypeSubst);
		return true;
	}
}
