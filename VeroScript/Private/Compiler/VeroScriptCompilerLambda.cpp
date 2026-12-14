// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerAnalysis.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptCompilerTemplateBinding.h"

#include "VeroScriptAst.h"
#include "VeroScriptAstClone.h"
#include "ConstantEvaluation/VeroScriptConstantBranches.h"
#include "VeroScriptBuiltins.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <tuple>
#include <unordered_set>

namespace VeroScript
{

	bool VeroScriptCompiler::IsGenericLambdaExpr(const FLambdaExpr& Lambda) noexcept
	{
		if (Lambda.bHasExplicitTemplateHeader || !Lambda.TemplateParameters.GetParameters().empty() || !Lambda.TypeParams.empty())
		{
			return true;
		}
		for (const FFunctionParam& Param : Lambda.Parameters)
		{
			if (Param.bIsShorthandAuto || Param.bIsParameterPack)
			{
				return true;
			}
		}
		return false;
	}

	bool VeroScriptCompiler::ResolveLambdaCaptures(
	    const FLambdaExpr& Lambda,
	    const std::vector<FFunctionParam>& Parameters,
	    std::vector<FBytecodeCapture>& OutCaptures,
	    std::unordered_map<std::string, const FLambdaCapture*>& OutCaptureSources,
	    bool& OutNeedsThis,
	    const bool bPreserveBindingIdentity,
	    const bool bReportErrors)
	{
		OutCaptures.clear();
		OutCaptureSources.clear();
		OutNeedsThis = false;

		const bool bSavedHasError = bHasError;
		const auto SavedError = Error;
		const auto RestoreIfSilent = [&]()
		{
			if (!bReportErrors)
			{
				bHasError = bSavedHasError;
				Error = SavedError;
			}
		};

		std::vector<std::pair<std::string, std::string>> UsedCaptures;
		if (!CollectLambdaCaptures(Lambda, UsedCaptures, OutNeedsThis, Lambda.Location))
		{
			RestoreIfSilent();
			return false;
		}
		Lambda.bCapturesThis.store(OutNeedsThis, std::memory_order_release);
		if (Lambda.CaptureKind == ELambdaCaptureKind::None && (OutNeedsThis || !UsedCaptures.empty()))
		{
			if (bReportErrors)
			{
				ReportErrorId("diag.lambda_captureless_context", Lambda.Location);
			}
			else
			{
				RestoreIfSilent();
			}
			return false;
		}
		std::unordered_set<std::string> ExplicitNames;
		for (const auto& Source : Lambda.Captures)
		{
			if (!ExplicitNames.insert(Source.Name).second)
			{
				if (bReportErrors) ReportErrorId("diag.duplicate_capture_name", Source.Location, {Source.Name});
				else RestoreIfSilent();
				return false;
			}
			for (const auto& Parameter : Parameters)
			{
				if (Parameter.Name == Source.Name)
				{
					if (bReportErrors) ReportErrorId("diag.lambda_capture_parameter_conflict", Source.Location, {Source.Name});
					else RestoreIfSilent();
					return false;
				}
			}
			if (!Source.Initializer && ((Lambda.CaptureKind == ELambdaCaptureKind::Implicit && !Source.bByReference) || (Lambda.CaptureKind == ELambdaCaptureKind::Reference && Source.bByReference)))
			{
				if (bReportErrors) ReportErrorId("diag.lambda_redundant_capture_default", Source.Location);
				else RestoreIfSilent();
				return false;
			}
			std::string Type;
			bool bConst = false;
			if (Source.Initializer)
			{
				struct FRestoreExpectedType
				{
					std::string& Current;
					std::string Previous;
					~FRestoreExpectedType()
					{
						Current = std::move(Previous);
					}
				} RestoreExpected{ExpressionExpectedType, std::move(ExpressionExpectedType)};
				ExpressionExpectedType.clear();
				if (!TryResolveExprRawTypeName(*Source.Initializer, Type))
				{
					if (bReportErrors) ReportErrorId("diag.lambda_capture_type", Source.Location, {Source.Name});
					else RestoreIfSilent();
					return false;
				}
				bConst = Source.bByReference && (Runtime::IsConstReferenceTypeName(Type) || IsConstAssignTarget(*Source.Initializer));
			}
			else
			{
				std::uint16_t Slot = 0;
				if (!ResolveLocal(Source.Name, Slot))
				{
					std::uint16_t Field = 0;
					const auto Global = ResolveGlobalLinkageName(Source.Name, CurrentModulePath);
					if (ResolveThisField(Source.Name, Field) || (!Global.empty() && ResolveGlobal(Global, Slot)))
					{
						continue;
					}
					if (bReportErrors) ReportErrorId("diag.undeclared_capture_name", Source.Location, {Source.Name});
					else RestoreIfSilent();
					return false;
				}
				if (!TryResolveVariableTypeName(Source.Name, Type))
				{
					RestoreIfSilent();
					return false;
				}
				bConst = IsConstBinding(Source.Name);
			}
			Type = CanonicalTypeNameForCoercion(std::string(Runtime::StripReferenceTypeName(Type)));
			if (Type.empty() || Type == "void")
			{
				if (bReportErrors) ReportErrorId("diag.lambda_capture_value_type", Source.Location, {Source.Name});
				else RestoreIfSilent();
				return false;
			}
			const auto Mode = Source.bByReference ? EClosureCaptureMode::Reference
			                                      : (Lambda.bMutable && !bConst && !bPreserveBindingIdentity ? EClosureCaptureMode::MutableValue : EClosureCaptureMode::Value);
			OutCaptures.push_back({Source.Name, Type, Mode, !bConst && (Source.bByReference || Lambda.bMutable)});
			OutCaptureSources.emplace(Source.Name, &Source);
		}
		for (const auto& Used : UsedCaptures)
		{
			if (ExplicitNames.count(Used.first))
			{
				continue;
			}
			if (Lambda.CaptureKind == ELambdaCaptureKind::Explicit)
			{
				if (bReportErrors) ReportErrorId("diag.lambda_body_uses_unlisted_capture", Lambda.Location, {Used.first});
				else RestoreIfSilent();
				return false;
			}
			const bool bReference = Lambda.CaptureKind == ELambdaCaptureKind::Reference;
			const bool bConst = IsConstBinding(Used.first);
			OutCaptures.push_back({Used.first, std::string(Runtime::StripReferenceTypeName(Used.second)),
			    bReference ? EClosureCaptureMode::Reference
			               : (Lambda.bMutable && !bConst && !bPreserveBindingIdentity ? EClosureCaptureMode::MutableValue : EClosureCaptureMode::Value),
			    !bConst && (bReference || Lambda.bMutable)});
		}
		if (!bReportErrors)
		{
			bHasError = bSavedHasError;
			Error = SavedError;
		}
		return true;
	}

	bool VeroScriptCompiler::ResolveLambdaExplicitReturnType(
	    const FLambdaExpr& Lambda,
	    const std::vector<FFunctionParam>& Parameters,
	    const std::vector<FBytecodeCapture>& Captures,
	    const bool bNeedsThis,
	    const std::unordered_map<std::string, std::string>& TypeSubst,
	    std::string& OutReturnType,
	    const bool bReportErrors) const
	{
		OutReturnType = Lambda.ReturnType;
		if (OutReturnType.empty())
		{
			return false;
		}
		if (OutReturnType.find("decltype(") == std::string::npos)
		{
			OutReturnType = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(OutReturnType, TypeSubst)),
			    CurrentModulePath);
			return true;
		}

		auto& MutableSelf = *const_cast<VeroScriptCompiler*>(this);
		struct FDecltypeScopeGuard
		{
			VeroScriptCompiler& C;
			FBytecodeFunction* SavedFunc;
			std::vector<FScope> SavedScopes;
			std::unordered_map<std::string, std::string> SavedSubst;
			std::uint16_t SavedNextSlot;
			std::string SavedExpected;
			explicit FDecltypeScopeGuard(VeroScriptCompiler& InC)
			    : C(InC)
			    , SavedFunc(InC.CurrentFunction)
			    , SavedScopes(std::move(InC.Scopes))
			    , SavedSubst(InC.ActiveTypeSubst)
			    , SavedNextSlot(InC.NextLocalSlot)
			    , SavedExpected(InC.ExpressionExpectedType)
			{
			}
			~FDecltypeScopeGuard()
			{
				C.CurrentFunction = SavedFunc;
				C.Scopes = std::move(SavedScopes);
				C.ActiveTypeSubst = std::move(SavedSubst);
				C.NextLocalSlot = SavedNextSlot;
				C.ExpressionExpectedType = std::move(SavedExpected);
			}
		} Guard(MutableSelf);

		FBytecodeFunction SynthFunc;
		SynthFunc.Name = "$lambda_decltype";
		SynthFunc.ModulePath = CurrentModulePath;
		SynthFunc.bIsMethod = bNeedsThis;
		SynthFunc.bIsConstMethod = bNeedsThis && Guard.SavedFunc && Guard.SavedFunc->bIsConstMethod;
		SynthFunc.OwnerTypeIndex = bNeedsThis && Guard.SavedFunc
		    ? Guard.SavedFunc->OwnerTypeIndex
		    : static_cast<std::uint16_t>(-1);
		SynthFunc.ParamCount = static_cast<std::uint8_t>((std::min)(Parameters.size(), std::size_t{255}));
		SynthFunc.Captures = Captures;

		MutableSelf.CurrentFunction = &SynthFunc;
		MutableSelf.Scopes.clear();
		MutableSelf.ActiveTypeSubst = TypeSubst;
		MutableSelf.NextLocalSlot = 0;
		MutableSelf.ExpressionExpectedType.clear();
		MutableSelf.BeginScope();
		for (const FFunctionParam& Param : Parameters)
		{
			MutableSelf.AllocateLocal(Param.Name);
			const std::string RawParamType = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(Param.TypeName, TypeSubst)),
			    CurrentModulePath);
			const auto Norm = NormalizeTypeQualifiers(RawParamType, Param.bIsConst, CurrentModulePath);
			std::string LocalType = Param.bIsVariadic
			    ? MakeDynamicArrayTypeName(Norm.CanonicalElementType())
			    : Norm.ValueType();
			MutableSelf.Scopes.back().LocalTypes.emplace(Param.Name, std::move(LocalType));
			std::uint8_t Flag = 0;
			if (!Param.bIsVariadic && Norm.bSlotConst)
			{
				MutableSelf.Scopes.back().LocalConsts.insert(Param.Name);
			}
			if (Param.bIsRef)
			{
				MutableSelf.Scopes.back().LocalRefs.insert(Param.Name);
				Flag |= BytecodeParamFlagRef;
				if (Norm.bSlotConst) Flag |= BytecodeParamFlagConstRef;
			}
			SynthFunc.ParamFlags.push_back(Flag);
		}
		for (const FBytecodeCapture& Capture : Captures)
		{
			MutableSelf.AllocateLocal(Capture.Name);
			MutableSelf.Scopes.back().LocalTypes.emplace(Capture.Name, Capture.TypeName);
			if (!Capture.bWritable) MutableSelf.Scopes.back().LocalConsts.insert(Capture.Name);
			if (Capture.Mode == EClosureCaptureMode::Reference) MutableSelf.Scopes.back().LocalRefs.insert(Capture.Name);
		}

		std::string Resolved = OutReturnType;
		if (!ResolveDecltypeInCompoundType(Resolved, CurrentModulePath, Lambda.Location, bReportErrors))
		{
			return false;
		}
		OutReturnType = QualifyTypeName(
		    NormalizeTypeAlias(SubstituteTypeNameWith(Resolved, TypeSubst)),
		    CurrentModulePath);
		return true;
	}

	bool VeroScriptCompiler::DeduceLambdaReturnType(
	    const FLambdaExpr& Lambda,
	    const std::vector<FFunctionParam>& Parameters,
	    const std::vector<FBytecodeCapture>& Captures,
	    const bool bNeedsThis,
	    const std::unordered_map<std::string, std::string>& TypeSubst,
	    std::string& OutReturnType,
	    const bool bReportErrors) const
	{
		OutReturnType.clear();
		if (!Lambda.Body)
		{
			return false;
		}
		FPlaceholderSpec Placeholder;
		if (Lambda.ReturnPlaceholder.Kind == EPlaceholderKind::DecltypeAuto ||
		    Lambda.ReturnType == "decltype(auto)")
		{
			Placeholder.Kind = EPlaceholderKind::DecltypeAuto;
		}
		else
		{
			Placeholder.Kind = EPlaceholderKind::Auto;
		}
		const std::uint16_t OwnerTypeIndex = bNeedsThis && CurrentFunction
		    ? CurrentFunction->OwnerTypeIndex
		    : static_cast<std::uint16_t>(-1);
		const std::string OwnerLinkage = (bNeedsThis && OwnerTypeIndex < Module->Types.size())
		    ? Module->Types[OwnerTypeIndex].Name
		    : std::string{};
		const bool bIsConstMethod = bNeedsThis && CurrentFunction && CurrentFunction->bIsConstMethod;
		const std::string InstanceKey = "$lambda_deduce$" +
		    std::to_string(reinterpret_cast<std::uintptr_t>(&Lambda)) + ":" +
		    std::to_string(Lambda.Location.Line) + ":" + std::to_string(Lambda.Location.Column);

		auto& MutableSelf = *const_cast<VeroScriptCompiler*>(this);
		const bool bSavedHasError = MutableSelf.bHasError;
		const auto SavedError = MutableSelf.Error;
		const bool bOk = DeduceReturnTypeFromBody(
		    *Lambda.Body,
		    Placeholder,
		    InstanceKey,
		    "lambda",
		    CurrentModulePath,
		    CurrentNamespacePrefix,
		    OwnerLinkage,
		    bIsConstMethod,
		    Parameters,
		    TypeSubst,
		    OutReturnType,
		    Lambda.Location,
		    /*bAllowEmptyAsVoid=*/true,
		    /*bCheckExportVisibility=*/false,
		    &Captures,
		    OwnerTypeIndex,
		    &CurrentAccessFunctionLinkage,
		    /*bBypassCache=*/true);
		if (!bReportErrors)
		{
			MutableSelf.bHasError = bSavedHasError;
			MutableSelf.Error = SavedError;
		}
		return bOk;
	}

	bool VeroScriptCompiler::CompileLambdaExpression(const FLambdaExpr& SourceLambda, FEmitter& Emitter,
	    const bool bPreserveBindingIdentity)
	{
		FConstantBranchSelectionScope BranchScope(ConstantBranchState);
		if (ConstantBranchState && SourceLambda.Body)
		{
			ConstantBranchState->SelectEnclosing(SourceLambda.Body->ScopeId);
		}
		std::unique_ptr<FBlockStmt> SpecializedBody;
		if (SourceLambda.Body && !LowerConstantBranches(*SourceLambda.Body, SpecializedBody, &SourceLambda.Parameters)) return false;
		std::unique_ptr<FExpr> SpecializedLambda;
		if (SpecializedBody)
		{
			SpecializedLambda = CloneExpression(SourceLambda);
			static_cast<FLambdaExpr&>(*SpecializedLambda).Body = std::move(SpecializedBody);
		}
		const auto& Lambda = SpecializedLambda ? static_cast<const FLambdaExpr&>(*SpecializedLambda) : SourceLambda;
		if (!Lambda.Body)
		{
			ReportErrorId("diag.lambda_requires_a_body", Lambda.Location);
			return false;
		}

		std::vector<FFunctionParam> Parameters = Lambda.Parameters;
		std::string InferredReturnType = Lambda.ReturnType;
		const bool bDecltypeAutoReturn =
		    Lambda.ReturnPlaceholder.Kind == EPlaceholderKind::DecltypeAuto ||
		    InferredReturnType == "decltype(auto)";
		std::vector<std::string> ExpectedParamTypes;
		std::string ExpectedReturnType;
		const bool bHaveExpectedFn = !ExpressionExpectedType.empty() && Runtime::ParseFunctionType(ExpressionExpectedType, ExpectedParamTypes, ExpectedReturnType);
		bool bHasUntypedParam = false;
		for (const FFunctionParam& Parameter : Parameters)
		{
			if (Parameter.TypeName.empty())
			{
				bHasUntypedParam = true;
				break;
			}
		}
		const bool bNeedsContext = bHasUntypedParam || (InferredReturnType.empty() && bHaveExpectedFn);
		if (bHasUntypedParam && !bHaveExpectedFn)
		{
			ReportErrorId(
			    "diag.cannot_infer_lambda_parameter_return_types_without_function_typed_context",
			    Lambda.Location);
			return false;
		}
		if (bHaveExpectedFn)
		{
			if (Parameters.size() != ExpectedParamTypes.size())
			{
				ReportErrorId(
				    "diag.lambda_parameter_count_does_not_match_expected_function_type",
				    Lambda.Location);
				return false;
			}
			for (std::size_t Index = 0; Index < Parameters.size(); ++Index)
			{
				std::string ExpectedParamType = ExpectedParamTypes[Index];
				const bool bExpectedConstRef =
				    ExpectedParamType.rfind("const ref ", 0) == 0;
				const bool bExpectedRef = bExpectedConstRef || ExpectedParamType.rfind("ref ", 0) == 0;
				if (bExpectedConstRef)
				{
					ExpectedParamType.erase(0, 10);
				}
				else if (bExpectedRef)
				{
					ExpectedParamType.erase(0, 4);
				}
				if (Parameters[Index].TypeName.empty())
				{
					if (!bNeedsContext)
					{
						continue;
					}
					Parameters[Index].TypeName = ExpectedParamType;
					Parameters[Index].bIsRef = bExpectedRef;
					Parameters[Index].bIsConst = bExpectedConstRef;
					continue;
				}
				std::string WrittenBase = QualifyTypeName(
				    NormalizeTypeAlias(SubstituteTypeName(Parameters[Index].TypeName)),
				    CurrentModulePath);
				if (Parameters[Index].bIsVariadic)
				{
					const auto Norm = NormalizeTypeQualifiers(WrittenBase, Parameters[Index].bIsConst, CurrentModulePath);
					WrittenBase = MakeDynamicArrayTypeName(Norm.CanonicalElementType());
				}
				const std::string& Written = WrittenBase;
				const std::string Expected = QualifyTypeName(
				    NormalizeTypeAlias(SubstituteTypeName(ExpectedParamType)),
				    CurrentModulePath);
				// Fully written params: require exact match against expected fn type.
				// Partial fill (contextual): allow related types via bidirectional subtype.
				const bool bDirectionMatches =
				    Parameters[Index].bIsRef == bExpectedRef && (!bExpectedRef || Parameters[Index].bIsConst == bExpectedConstRef);
				const bool bCompatible = bDirectionMatches && (Written == Expected || (bNeedsContext && (IsSubtypeOf(Written, Expected) || IsSubtypeOf(Expected, Written))));
				if (!bCompatible)
				{
					const std::string WrittenRaw = Parameters[Index].bIsRef
					    ? (Parameters[Index].bIsConst ? "const ref " : "ref ") + Written
					    : Written;
					const std::string ExpectedRaw = bExpectedRef
					    ? (bExpectedConstRef ? "const ref " : "ref ") + Expected
					    : Expected;
					auto [WrittenDisplay, ExpectedDisplay] = CompilerDetail::FormatDisambiguatedTypeNamePair(
					    WrittenRaw, ExpectedRaw,
					    DisplayTypeName(WrittenRaw), DisplayTypeName(ExpectedRaw));
					ReportErrorId(
					    "diag.lambda_parameter_type_conflicts_with_expected",
					    Lambda.Location,
					    {std::move(WrittenDisplay), std::move(ExpectedDisplay)});
					return false;
				}
			}
			if (InferredReturnType.empty())
			{
				InferredReturnType = ExpectedReturnType;
			}
		}

		std::vector<FBytecodeCapture> Captures;
		std::unordered_map<std::string, const FLambdaCapture*> CaptureSources;
		bool bNeedsThis = false;
		if (!ResolveLambdaCaptures(Lambda, Parameters, Captures, CaptureSources, bNeedsThis, bPreserveBindingIdentity, true))
		{
			return false;
		}
		if (IsolatedCallableLambda == &Lambda)
		{
			for (const auto& Capture : Captures)
			{
				if (Capture.Mode == EClosureCaptureMode::Reference || !Runtime::IsAllowedChannelElementType(Capture.TypeName))
				{
					ReportErrorId("diag.lambda_capture_not_transferable", Lambda.Location, {Capture.Name});
					return false;
				}
			}
		}

		// LAM-01 / RET-05: Deduce return type when omitted without context or when `-> decltype(auto)`.
		if (bDecltypeAutoReturn || InferredReturnType.empty())
		{
			if (!DeduceLambdaReturnType(Lambda, Parameters, Captures, bNeedsThis, ActiveTypeSubst, InferredReturnType, true))
			{
				return false;
			}
		}
		else if (InferredReturnType.find("decltype(") != std::string::npos)
		{
			if (!ResolveLambdaExplicitReturnType(Lambda, Parameters, Captures, bNeedsThis, ActiveTypeSubst, InferredReturnType, true))
			{
				return false;
			}
		}

		if (bHaveExpectedFn && (!Lambda.ReturnType.empty() || bDecltypeAutoReturn))
		{
			const std::string Written = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeName(InferredReturnType)),
			    CurrentModulePath);
			const std::string Expected = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeName(ExpectedReturnType)),
			    CurrentModulePath);
			const bool bCompatible = Written == Expected || IsSubtypeOf(Written, Expected) || (bNeedsContext && IsSubtypeOf(Expected, Written));
			if (!bCompatible)
			{
				auto [WrittenDisplay, ExpectedDisplay] = CompilerDetail::FormatDisambiguatedTypeNamePair(
				    Written, Expected,
				    DisplayTypeName(Written), DisplayTypeName(Expected));
				ReportErrorId(
				    "diag.lambda_return_type_conflicts_with_expected",
				    Lambda.Location,
				    {std::move(WrittenDisplay), std::move(ExpectedDisplay)});
				return false;
			}
		}

		std::vector<std::string> ParamTypes;
		ParamTypes.reserve(Parameters.size());
		for (const FFunctionParam& Parameter : Parameters)
		{
			if (!ValidateFieldTypeName(Parameter.TypeName, Lambda.Location))
			{
				return false;
			}
			std::string ParamType = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeName(Parameter.TypeName)),
			    CurrentModulePath);
			if (Parameter.bIsVariadic)
			{
				const auto Norm = NormalizeTypeQualifiers(ParamType, Parameter.bIsConst, CurrentModulePath);
				ParamType = MakeDynamicArrayTypeName(Norm.CanonicalElementType());
			}
			else if (Parameter.bIsRef)
			{
				ParamType = Parameter.bIsConst
				    ? "const ref " + ParamType
				    : "ref " + ParamType;
			}
			ParamTypes.push_back(std::move(ParamType));
		}
		if (InferredReturnType != "void" && !ValidateFieldTypeName(std::string(Runtime::StripReferenceTypeName(InferredReturnType)), Lambda.Location))
		{
			return false;
		}
		const std::string ReturnType = QualifyTypeName(
		    NormalizeTypeAlias(SubstituteTypeName(InferredReturnType)),
		    CurrentModulePath);
		const std::string FunctionTypeName = Runtime::MakeFunctionTypeName(ParamTypes, ReturnType);
		std::string LambdaOwner = CurrentFunction ? CurrentFunction->Name : CurrentModulePath + "$init";
		if (!CurrentFunction && CurrentInitializerStatement && CurrentInitializerStatement->Kind == EStmtKind::VarDecl)
		{
			const auto& Declaration = static_cast<const FVarDeclStmt&>(*CurrentInitializerStatement);
			LambdaOwner = "$global$" + (Declaration.ModulePath.empty() ? Declaration.Name : GetSymbolLinkageName(Declaration.ModulePath, Declaration.bExported, Declaration.Name));
		}
		else if (!CurrentFunction && CurrentInitializerField)
		{
			LambdaOwner = "$field$" + CurrentOwnerTypeLinkage + "$" + CurrentInitializerField->Name;
		}
		const auto ParentIdentity = ComputeLambdaParentIdentity(LambdaOwner);
		const auto EncodeIdentity = [](std::uint64_t Value)
		{
			constexpr char Digits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
			char Buffer[11];
			auto* End = Buffer + sizeof(Buffer);
			auto* Begin = End;
			do
			{
				*--Begin = Digits[Value % 62u];
				Value /= 62u;
			}
			while (Value != 0);
			return std::string(Begin, End);
		};
		// The owner and lexical ordinal give stable names across unrelated edits.
		// Compact names also keep ordinary closure creation within string's small buffer.
		auto OwnerIdentity = Runtime::Fnv1a64(14695981039346656037ull, LambdaOwner);
		if (!bPreserveBindingIdentity && (Lambda.bMutable || std::any_of(Lambda.Captures.begin(), Lambda.Captures.end(), [](const auto& Capture)
		{
			return Capture.Initializer != nullptr;
		})))
		{
			OwnerIdentity = Runtime::Fnv1a64(OwnerIdentity, std::to_string(ParentIdentity));
		}
		const std::string LambdaName = "$L" + EncodeIdentity(OwnerIdentity) + "_" + EncodeIdentity(LambdaOrdinals[LambdaOwner]++);
		LambdaOwnerIdentities[LambdaName].ParentIdentity = ParentIdentity;

		const bool bCompileAsMethod = bNeedsThis;
		const bool bConstThis = bNeedsThis && CurrentFunction && CurrentFunction->bIsConstMethod;
		const std::uint16_t OwnerTypeIndex = bNeedsThis && CurrentFunction
		    ? CurrentFunction->OwnerTypeIndex
		    : static_cast<std::uint16_t>(-1);
		const std::string PreviousExpectedType = ExpressionExpectedType;
		const std::string LexicalAccessFunctionLinkage = CurrentAccessFunctionLinkage;
		ExpressionExpectedType.clear();
		const bool bBodyOk = CompileFunction(
		    LambdaName,
		    InferredReturnType,
		    Parameters,
		    *Lambda.Body,
		    bCompileAsMethod,
		    OwnerTypeIndex,
		    CurrentModulePath,
		    Lambda.Location,
		    false,
		    &Captures,
		    bConstThis,
		    nullptr,
		    &LexicalAccessFunctionLinkage);
		ExpressionExpectedType = PreviousExpectedType;
		if (!bBodyOk)
		{
			return false;
		}

		const std::uint16_t FunctionIndex = FindFunctionIndex(LambdaName);
		if (FunctionIndex == static_cast<std::uint16_t>(-1))
		{
			ReportErrorId("diag.failed_to_compile_lambda", Lambda.Location);
			return false;
		}
		auto& CompiledCaptures = Module->Functions[FunctionIndex].Captures;
		auto& StaticIdentity = Module->Functions[FunctionIndex].LocalStaticSemanticIdentity;
		if (!Module->Functions[FunctionIndex].LocalStaticInitializers.empty())
		{
			StaticIdentity = Runtime::Fnv1a64(ParentIdentity, std::to_string(StaticIdentity));
			if (StaticIdentity == 0)
			{
				StaticIdentity = 1;
			}
		}
		for (std::size_t Ip = 0; Ip < Module->Functions[FunctionIndex].Code.size();)
		{
			const auto& Code = Module->Functions[FunctionIndex].Code;
			const auto Op = static_cast<EOpcode>(Code[Ip]);
			if (Op == EOpcode::MakeLocalRef)
			{
				const auto Slot = Bytecode::ReadU16LE(Code.data() + Ip + 1u);
				if (Slot >= Parameters.size() && Slot - Parameters.size() < CompiledCaptures.size())
				{
					auto& Capture = CompiledCaptures[Slot - Parameters.size()];
					if (bPreserveBindingIdentity && Capture.Mode == EClosureCaptureMode::Value && Capture.bWritable)
					{
						ReportError("generated method binding cannot borrow its receiver binding", Lambda.Location);
						return false;
					}
					Capture.bStableStorage = Capture.Mode == EClosureCaptureMode::Value;
				}
			}
			Ip += Bytecode::InstructionSize(Op);
		}

		if (Captures.size() > 255)
		{
			ReportErrorId("diag.too_many_lambda_captures", Lambda.Location);
			return false;
		}
		for (const FBytecodeCapture& Capture : Captures)
		{
			const auto Found = CaptureSources.find(Capture.Name);
			const FExpr* Initializer = Found != CaptureSources.end() ? Found->second->Initializer.get() : nullptr;
			FIdentifierExpr Source(Capture.Name);
			Source.Location = Lambda.Location;
			const FExpr& Expression = Initializer ? *Initializer : Source;
			if (Capture.Mode == EClosureCaptureMode::Reference)
			{
				if (!CompileRefArgument(Emitter, Expression, Expression.Location, Capture.bWritable)) return false;
			}
			else
			{
				const auto PreviousExpected = ExpressionExpectedType;
				ExpressionExpectedType = Capture.TypeName;
				const bool bCompiled = CompileExpression(Expression) && EmitValueCoercionForTarget(Emitter, Capture.TypeName, Expression, Expression.Location);
				ExpressionExpectedType = PreviousExpected;
				if (!bCompiled) return false;
				if (NeedsPassByValueCopy(Capture.TypeName) && !CanTransferCoercedValue(Expression, Capture.TypeName))
				{
					EmitValueCopy(Emitter, Capture.TypeName);
				}
			}
		}

		if (bNeedsThis && OwnerTypeIndex < Module->Types.size() && Module->Types[OwnerTypeIndex].Kind == EScriptObjectKind::Struct)
		{
			CopyRequirements.push_back({Module->Types[OwnerTypeIndex].Name,
			    CurrentFunction ? CurrentFunction->Name : "", Lambda.Location, false, CurrentAccessFunctionLinkage});
		}
		Emitter.EmitMakeClosure(FunctionIndex, static_cast<std::uint8_t>(Captures.size()));
		(void)FunctionTypeName;
		return true;
	}
	bool VeroScriptCompiler::CollectLambdaCaptures(
	    const FLambdaExpr& Lambda,
	    std::vector<std::pair<std::string, std::string>>& OutCaptures,
	    bool& OutNeedsThis,
	    const FSourceLocation& Location)
	{
		OutCaptures.clear();
		OutNeedsThis = false;
		std::unordered_set<std::string> ParamNames;
		for (const FFunctionParam& Parameter : Lambda.Parameters)
		{
			ParamNames.insert(Parameter.Name);
		}
		// Scoped declaration stacks so nested lambdas / blocks do not suppress outer captures.
		std::vector<std::unordered_set<std::string>> DeclaredStack(1);
		for (const auto& Capture : Lambda.Captures)
		{
			if (Capture.Initializer)
			{
				DeclaredStack.front().insert(Capture.Name);
			}
		}
		std::unordered_set<std::string> SeenCaptures;

		const auto IsDeclaredInside = [&](const std::string& Name) -> bool
		{
			if (ParamNames.find(Name) != ParamNames.end())
			{
				return true;
			}
			for (const std::unordered_set<std::string>& Frame : DeclaredStack)
			{
				if (Frame.find(Name) != Frame.end())
				{
					return true;
				}
			}
			return false;
		};

		const auto PushDeclaredScope = [&]()
		{
			DeclaredStack.emplace_back();
		};
		const auto PopDeclaredScope = [&]()
		{
			if (DeclaredStack.size() > 1)
			{
				DeclaredStack.pop_back();
			}
		};
		const auto DeclareInside = [&](const std::string& Name)
		{
			DeclaredStack.back().insert(Name);
		};

		const auto RequireThisContext = [&]() -> bool
		{
			if (CurrentFunction && (CurrentFunction->bIsMethod || !CurrentInterfaceOwnerLinkage.empty()))
			{
				return true;
			}
			ReportErrorId("diag.lambda_this_capture_requires_enclosing_method", Location);
			return false;
		};

		const auto ConsiderIdentifier = [&](const std::string& Name) -> bool
		{
			if (IsDeclaredInside(Name))
			{
				return true;
			}
			if (!ResolveLocalEnumConstantLinkageName(Name).empty()) return true;
			std::uint16_t Slot = 0;
			if (!ResolveLocal(Name, Slot))
			{
				std::uint16_t FieldIndex = 0;
				if (ResolveThisField(Name, FieldIndex))
				{
					OutNeedsThis = true;
					return RequireThisContext();
				}
				const auto HostBase = CurrentMethodHostBaseTypeName();
				if (!HostBase.empty() && ResolveGlobalLinkageName(Name, CurrentModulePath).empty() &&
				    ResolveEnumConstantLinkageName(Name, CurrentModulePath).empty() &&
				    !FindUniqueFreeFunction(Name, CurrentModulePath) && !IsForbiddenRuntimeCapture(Name))
				{
					std::uint16_t Getter = 0;
					if (FindNative(MakeHostPropertyGetterNativeName(HostBase, Name), Getter))
					{
						OutNeedsThis = true;
						return RequireThisContext();
					}
				}
				return true;
			}
			if (SeenCaptures.insert(Name).second)
			{
				std::string TypeName;
				if (!TryResolveVariableTypeName(Name, TypeName))
				{
					ReportErrorId("diag.cannot_resolve_capture_type", Location, {Name});
					return false;
				}
				OutCaptures.emplace_back(Name, TypeName);
			}
			return true;
		};

		std::function<bool(const FExpr&)> WalkExpr;
		std::function<bool(const FStmt&)> WalkStmt;
		const auto WalkReceiver = [&](const FExpr& Receiver) -> bool
		{
			if (IsSuperReceiver(Receiver) && !IsDeclaredInside(static_cast<const FIdentifierExpr&>(Receiver).Name))
			{
				OutNeedsThis = true;
				return RequireThisContext();
			}
			return WalkExpr(Receiver);
		};

		WalkExpr = [&](const FExpr& Expression) -> bool
		{
			switch (Expression.Kind)
			{
			case EExprKind::Identifier:
				return ConsiderIdentifier(static_cast<const FIdentifierExpr&>(Expression).Name);
			case EExprKind::Unary:
				return WalkExpr(*static_cast<const FUnaryExpr&>(Expression).Operand);
			case EExprKind::Binary:
				{
					const FBinaryExpr& Binary = static_cast<const FBinaryExpr&>(Expression);
					return WalkExpr(*Binary.Left) && WalkExpr(*Binary.Right);
				}
			case EExprKind::Assign:
				{
					const FAssignExpr& Assign = static_cast<const FAssignExpr&>(Expression);
					return WalkExpr(*Assign.Target) && WalkExpr(*Assign.Value);
				}
			case EExprKind::Conditional:
				{
					const FConditionalExpr& Conditional = static_cast<const FConditionalExpr&>(Expression);
					return WalkExpr(*Conditional.Condition) && WalkExpr(*Conditional.ThenExpr) && WalkExpr(*Conditional.ElseExpr);
				}
			case EExprKind::Ref:
				return WalkExpr(*static_cast<const FRefExpr&>(Expression).Operand);
			case EExprKind::Call:
				{
					const FCallExpr& Call = static_cast<const FCallExpr&>(Expression);
					if (Call.CalleeExpr)
					{
						if (!WalkExpr(*Call.CalleeExpr))
						{
							return false;
						}
					}
					else
					{
						// Locals used as `a(...)` may be fn values or types with operator().
						const bool bDeclaredInside = IsDeclaredInside(Call.Callee);
						if (!ConsiderIdentifier(Call.Callee))
						{
							return false;
						}
						if (!bDeclaredInside && BareCallNeedsImplicitThisCapture(Call))
						{
							OutNeedsThis = true;
							if (!RequireThisContext())
							{
								return false;
							}
						}
					}
					for (const FExpr* Argument : Call.GetArguments())
					{
						if (Argument && !WalkExpr(*Argument))
						{
							return false;
						}
					}
					return true;
				}
			case EExprKind::This:
				{
					OutNeedsThis = true;
					return RequireThisContext();
				}
			case EExprKind::MemberAccess:
				return WalkReceiver(*static_cast<const FMemberAccessExpr&>(Expression).Object);
			case EExprKind::MethodCall:
				{
					const FMethodCallExpr& MethodCall = static_cast<const FMethodCallExpr&>(Expression);
					if (MethodCall.Separator == EMemberAccessSeparator::Scope && MethodCall.Object)
					{
						std::string StaticObjName;
						if (TryResolveTypeNameReceiver(*MethodCall.Object, StaticObjName) &&
						    !IsEnumTypeName(StaticObjName) &&
						    CurrentFunction && CurrentFunction->bIsMethod && Module &&
						    CurrentFunction->OwnerTypeIndex < Module->Types.size() &&
						    IsSubtypeOf(Module->Types[CurrentFunction->OwnerTypeIndex].Name, StaticObjName))
						{
							std::string ResolvedOwner;
							const FMethodDecl* MethodDecl = nullptr;
							if (ResolveMethodForCall(StaticObjName, MethodCall.Method, {}, ResolvedOwner, MethodDecl,
							        MethodCall.Location, true, false, nullptr, CurrentFunction->bIsConstMethod) &&
							    MethodDecl && !MethodDecl->bIsStatic)
							{
								OutNeedsThis = true;
								if (!RequireThisContext())
								{
									return false;
								}
							}
						}
					}
					if (!WalkReceiver(*MethodCall.Object))
					{
						return false;
					}
					for (const FExpr* Argument : MethodCall.GetArguments())
					{
						if (Argument && !WalkExpr(*Argument))
						{
							return false;
						}
					}
					return true;
				}
			case EExprKind::IndexAccess:
				{
					const FIndexAccessExpr& IndexAccess = static_cast<const FIndexAccessExpr&>(Expression);
					return WalkExpr(*IndexAccess.Object) && WalkExpr(*IndexAccess.Index);
				}
			case EExprKind::ArrayInit:
				{
					const FArrayInitExpr& ArrayInit = static_cast<const FArrayInitExpr&>(Expression);
					for (const std::unique_ptr<FExpr>& Element : ArrayInit.Elements)
					{
						if (Element && !WalkExpr(*Element))
						{
							return false;
						}
					}
					return true;
				}
			case EExprKind::MapInit:
				{
					const FMapInitExpr& MapInit = static_cast<const FMapInitExpr&>(Expression);
					for (const FMapInitEntry& Entry : MapInit.Entries)
					{
						if ((Entry.Key && !WalkExpr(*Entry.Key)) || (Entry.Value && !WalkExpr(*Entry.Value)))
						{
							return false;
						}
					}
					return true;
				}
			case EExprKind::Lambda:
				{
					// Walk nested bodies so grandparent free names used ONLY inside
					// nested lambdas are packed into the outer closure
					// (`[=]{ [=]() => x }` needs outer to capture x). Nested params/
					// locals are declared inside so they do not suppress or steal
					// outer captures. Captureless `[] { [=]{ x } }` correctly fails
					// because empty `[]` cannot forward those slots.
					const FLambdaExpr& Nested = static_cast<const FLambdaExpr&>(Expression);
					for (const auto& Capture : Nested.Captures)
					{
						if (Capture.Initializer)
						{
							if (!WalkExpr(*Capture.Initializer)) return false;
						}
						else if (!ConsiderIdentifier(Capture.Name))
						{
							return false;
						}
					}
					PushDeclaredScope();
					for (const auto& Capture : Nested.Captures)
					{
						if (Capture.Initializer)
						{
							DeclareInside(Capture.Name);
						}
					}
					for (const FFunctionParam& Parameter : Nested.Parameters)
					{
						DeclareInside(Parameter.Name);
					}
					bool bOk = true;
					if (Nested.Body)
					{
						bOk = WalkStmt(*Nested.Body);
					}
					if (bOk && Nested.ExpressionBody)
					{
						bOk = WalkExpr(*Nested.ExpressionBody);
					}
					PopDeclaredScope();
					return bOk;
				}
			case EExprKind::PackExpansion:
				{
					const auto& Expansion = static_cast<const FPackExpansionExpr&>(Expression);
					return !Expansion.Pattern || WalkExpr(*Expansion.Pattern);
				}
			case EExprKind::Fold:
				{
					const auto& Fold = static_cast<const FFoldExpr&>(Expression);
					return (!Fold.PackPattern || WalkExpr(*Fold.PackPattern)) &&
					       (!Fold.Init || WalkExpr(*Fold.Init));
				}
			case EExprKind::SizeofPack:
				return true;
			default:
				return true;
			}
		};

		WalkStmt = [&](const FStmt& Statement) -> bool
		{
			switch (Statement.Kind)
			{
			case EStmtKind::Expr:
				return WalkExpr(*static_cast<const FExprStmt&>(Statement).Expression);
			case EStmtKind::TypeAlias:
				{
					if (const auto& Alias = static_cast<const FTypeAliasStmt&>(Statement); Alias.bTypeDefinition)
					{
						if (const auto* Enum = FindEnumDeclaration(Alias.TypeName); Enum && !Enum->bScoped)
						{
							for (const auto& Member : Enum->Members)
							{
								DeclareInside(Member.Name);
							}
						}
					}
					return true;
				}
			case EStmtKind::VarDecl:
				{
					const FVarDeclStmt& VarDecl = static_cast<const FVarDeclStmt&>(Statement);
					if (VarDecl.Initializer && !WalkExpr(*VarDecl.Initializer))
					{
						return false;
					}
					DeclareInside(VarDecl.Name);
					return true;
				}
			case EStmtKind::VarDeclGroup:
				{
					const FVarDeclGroupStmt& Group = static_cast<const FVarDeclGroupStmt&>(Statement);
					for (const std::unique_ptr<FVarDeclStmt>& Declaration : Group.Declarations)
					{
						if (!Declaration)
						{
							return false;
						}
						if (Declaration->Initializer && !WalkExpr(*Declaration->Initializer))
						{
							return false;
						}
						// Capture analysis follows the same source-order visibility rule as
						// statement compilation.
						DeclareInside(Declaration->Name);
					}
					return true;
				}
			case EStmtKind::StructuredBinding:
				{
					const FStructuredBindingStmt& Binding = static_cast<const FStructuredBindingStmt&>(Statement);
					if (Binding.Initializer && !WalkExpr(*Binding.Initializer))
					{
						return false;
					}
					for (const FStructuredBindingName& Entry : Binding.Names)
					{
						DeclareInside(Entry.Name);
					}
					return true;
				}
			case EStmtKind::Return:
				{
					const FReturnStmt& Return = static_cast<const FReturnStmt&>(Statement);
					return !Return.Value || WalkExpr(*Return.Value);
				}
			case EStmtKind::Throw:
				{
					const FThrowStmt& ThrowStmt = static_cast<const FThrowStmt&>(Statement);
					return !ThrowStmt.Value || WalkExpr(*ThrowStmt.Value);
				}
			case EStmtKind::Try:
				{
					const FTryStmt& TryStmt = static_cast<const FTryStmt&>(Statement);
					if (TryStmt.TryBlock && !WalkStmt(*TryStmt.TryBlock))
					{
						return false;
					}
					for (const FCatchClause& Clause : TryStmt.Catches)
					{
						PushDeclaredScope();
						if (!Clause.Name.empty())
						{
							DeclareInside(Clause.Name);
						}
						const bool bOk = !Clause.Body || WalkStmt(*Clause.Body);
						PopDeclaredScope();
						if (!bOk)
						{
							return false;
						}
					}
					return !TryStmt.FinallyBlock || WalkStmt(*TryStmt.FinallyBlock);
				}
			case EStmtKind::Block:
				{
					PushDeclaredScope();
					bool bOk = true;
					for (const std::unique_ptr<FStmt>& Child : static_cast<const FBlockStmt&>(Statement).Statements)
					{
						if (Child && !WalkStmt(*Child))
						{
							bOk = false;
							break;
						}
					}
					PopDeclaredScope();
					return bOk;
				}
			case EStmtKind::If:
				{
					const FIfStmt& IfStmt = static_cast<const FIfStmt&>(Statement);
					if (IfStmt.Init)
					{
						PushDeclaredScope();
						if (!WalkStmt(*IfStmt.Init))
						{
							PopDeclaredScope();
							return false;
						}
					}
					if (!WalkExpr(*IfStmt.Condition))
					{
						if (IfStmt.Init) PopDeclaredScope();
						return false;
					}
					if (IfStmt.ThenBranch)
					{
						PushDeclaredScope();
						if (!WalkStmt(*IfStmt.ThenBranch))
						{
							PopDeclaredScope();
							if (IfStmt.Init) PopDeclaredScope();
							return false;
						}
						PopDeclaredScope();
					}
					if (IfStmt.ElseBranch)
					{
						PushDeclaredScope();
						if (!WalkStmt(*IfStmt.ElseBranch))
						{
							PopDeclaredScope();
							if (IfStmt.Init) PopDeclaredScope();
							return false;
						}
						PopDeclaredScope();
					}
					if (IfStmt.Init) PopDeclaredScope();
					return true;
				}
			case EStmtKind::While:
				{
					const FWhileStmt& WhileStmt = static_cast<const FWhileStmt&>(Statement);
					if (!WalkExpr(*WhileStmt.Condition))
					{
						return false;
					}
					if (!WhileStmt.Body)
					{
						return true;
					}
					PushDeclaredScope();
					const bool bOk = WalkStmt(*WhileStmt.Body);
					PopDeclaredScope();
					return bOk;
				}
			case EStmtKind::DoWhile:
				{
					const FDoWhileStmt& DoWhileStmt = static_cast<const FDoWhileStmt&>(Statement);
					if (DoWhileStmt.Body)
					{
						PushDeclaredScope();
						const bool bBodyOk = WalkStmt(*DoWhileStmt.Body);
						PopDeclaredScope();
						if (!bBodyOk)
						{
							return false;
						}
					}
					return !DoWhileStmt.Condition || WalkExpr(*DoWhileStmt.Condition);
				}
			case EStmtKind::For:
				{
					const FForStmt& ForStmt = static_cast<const FForStmt&>(Statement);
					PushDeclaredScope();
					bool bOk = true;
					if (ForStmt.Init && !WalkStmt(*ForStmt.Init))
					{
						bOk = false;
					}
					for (const std::unique_ptr<FExpr>& InitExpression : ForStmt.InitExpressions)
					{
						if (bOk && InitExpression && !WalkExpr(*InitExpression))
						{
							bOk = false;
						}
					}
					if (bOk && ForStmt.Condition && !WalkExpr(*ForStmt.Condition))
					{
						bOk = false;
					}
					if (bOk && ForStmt.Step && !WalkExpr(*ForStmt.Step))
					{
						bOk = false;
					}
					for (const std::unique_ptr<FExpr>& StepExpression : ForStmt.StepExpressions)
					{
						if (bOk && StepExpression && !WalkExpr(*StepExpression))
						{
							bOk = false;
						}
					}
					if (bOk && ForStmt.Body && !WalkStmt(*ForStmt.Body))
					{
						bOk = false;
					}
					PopDeclaredScope();
					return bOk;
				}
			case EStmtKind::ForEach:
				{
					const FForEachStmt& ForEachStmt = static_cast<const FForEachStmt&>(Statement);
					if (ForEachStmt.Collection && !WalkExpr(*ForEachStmt.Collection))
					{
						return false;
					}
					PushDeclaredScope();
					if (!ForEachStmt.StructuredBindings.empty())
					{
						for (const FStructuredBindingName& Entry : ForEachStmt.StructuredBindings)
						{
							DeclareInside(Entry.Name);
						}
					}
					else
					{
						DeclareInside(ForEachStmt.ElementName);
						if (ForEachStmt.bHasKeyBinding)
						{
							DeclareInside(ForEachStmt.KeyName);
						}
					}
					const bool bOk = !ForEachStmt.Body || WalkStmt(*ForEachStmt.Body);
					PopDeclaredScope();
					return bOk;
				}
			case EStmtKind::Switch:
				{
					const FSwitchStmt& SwitchStmt = static_cast<const FSwitchStmt&>(Statement);
					if (SwitchStmt.Init)
					{
						PushDeclaredScope();
						if (!WalkStmt(*SwitchStmt.Init))
						{
							PopDeclaredScope();
							return false;
						}
					}
					if (SwitchStmt.Discriminant && !WalkExpr(*SwitchStmt.Discriminant))
					{
						if (SwitchStmt.Init) PopDeclaredScope();
						return false;
					}
					for (const FSwitchCase& Case : SwitchStmt.Cases)
					{
						for (const std::unique_ptr<FExpr>& Label : Case.Labels)
						{
							if (Label && !WalkExpr(*Label))
							{
								if (SwitchStmt.Init) PopDeclaredScope();
								return false;
							}
						}
						if (Case.Body)
						{
							PushDeclaredScope();
							if (!WalkStmt(*Case.Body))
							{
								PopDeclaredScope();
								if (SwitchStmt.Init) PopDeclaredScope();
								return false;
							}
							PopDeclaredScope();
						}
					}
					if (SwitchStmt.Init) PopDeclaredScope();
					return true;
				}
			case EStmtKind::Fallthrough:
			case EStmtKind::Break:
			case EStmtKind::Continue:
			case EStmtKind::Goto:
			case EStmtKind::Label:
				return true;
			default:
				return true;
			}
		};

		if (Lambda.Body && !WalkStmt(*Lambda.Body))
		{
			return false;
		}
		if (Lambda.ExpressionBody && !WalkExpr(*Lambda.ExpressionBody))
		{
			return false;
		}
		return true;
	}

	const VeroScriptCompiler::FScope::FVariadicLambdaInfo* VeroScriptCompiler::FindLocalVariadicLambda(
	    const std::string& Name) const
	{
		for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It)
		{
			if (const auto Found = It->LocalVariadicLambdas.find(Name); Found != It->LocalVariadicLambdas.end())
			{
				return &Found->second;
			}
			if (It->Locals.find(Name) != It->Locals.end())
			{
				return nullptr;
			}
		}
		return nullptr;
	}

	const VeroScriptCompiler::FScope::FGenericLambdaBinding* VeroScriptCompiler::FindLocalGenericLambda(
	    const std::string& Name) const
	{
		for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It)
		{
			if (const auto Found = It->LocalGenericLambdas.find(Name); Found != It->LocalGenericLambdas.end())
			{
				return &Found->second;
			}
			if (It->Locals.find(Name) != It->Locals.end())
			{
				return nullptr;
			}
		}
		return nullptr;
	}

	namespace
	{
		void RewriteIdentifiersToEnvFields(
		    FBlockStmt& RootBlock,
		    const std::unordered_set<std::string>& CapturedNames,
		    const std::unordered_set<std::string>& InitialShadowed,
		    const std::string& EnvVarName)
		{
			if (CapturedNames.empty())
			{
				return;
			}
			std::vector<std::unordered_set<std::string>> ShadowStack;
			ShadowStack.push_back(InitialShadowed);

			const auto IsShadowed = [&](const std::string& Name) -> bool
			{
				for (const auto& Frame : ShadowStack)
				{
					if (Frame.count(Name) != 0) return true;
				}
				return false;
			};

			std::function<void(std::unique_ptr<FExpr>&)> RewriteExpr;
			std::function<void(FStmt&)> RewriteStmt;

			RewriteExpr = [&](std::unique_ptr<FExpr>& ExprPtr)
			{
				if (!ExprPtr) return;
				FExpr& Expr = *ExprPtr;
				switch (Expr.Kind)
				{
				case EExprKind::Identifier:
					{
						auto& Ident = static_cast<FIdentifierExpr&>(Expr);
						if (!Ident.bExplicitTemplateArguments &&
						    CapturedNames.count(Ident.Name) != 0 &&
						    !IsShadowed(Ident.Name))
						{
							auto EnvIdent = std::make_unique<FIdentifierExpr>(EnvVarName);
							EnvIdent->Location = Ident.Location;
							auto Member = std::make_unique<FMemberAccessExpr>(std::move(EnvIdent), Ident.Name);
							Member->Location = Ident.Location;
							Member->SourceRange = Ident.SourceRange;
							ExprPtr = std::move(Member);
						}
						return;
					}
				case EExprKind::Unary:
					RewriteExpr(static_cast<FUnaryExpr&>(Expr).Operand);
					return;
				case EExprKind::Binary:
					{
						auto& Bin = static_cast<FBinaryExpr&>(Expr);
						RewriteExpr(Bin.Left);
						RewriteExpr(Bin.Right);
						return;
					}
				case EExprKind::Assign:
					{
						auto& Assign = static_cast<FAssignExpr&>(Expr);
						RewriteExpr(Assign.Target);
						RewriteExpr(Assign.Value);
						return;
					}
				case EExprKind::Conditional:
					{
						auto& Cond = static_cast<FConditionalExpr&>(Expr);
						RewriteExpr(Cond.Condition);
						RewriteExpr(Cond.ThenExpr);
						RewriteExpr(Cond.ElseExpr);
						return;
					}
				case EExprKind::Ref:
					RewriteExpr(static_cast<FRefExpr&>(Expr).Operand);
					return;
				case EExprKind::Call:
					{
						auto& Call = static_cast<FCallExpr&>(Expr);
						if (Call.CalleeExpr)
						{
							RewriteExpr(Call.CalleeExpr);
						}
						else if (!Call.bStandardLibraryQualified && !Call.bImplementationBuiltinAccess &&
						         CapturedNames.count(Call.Callee) != 0 && !IsShadowed(Call.Callee))
						{
							auto EnvIdent = std::make_unique<FIdentifierExpr>(EnvVarName);
							EnvIdent->Location = Call.Location;
							auto Member = std::make_unique<FMemberAccessExpr>(std::move(EnvIdent), Call.Callee);
							Member->Location = Call.Location;
							Call.CalleeExpr = std::move(Member);
							Call.Callee.clear();
						}
						for (auto& Arg : Call.Arguments)
						{
							RewriteExpr(Arg);
						}
						return;
					}
				case EExprKind::MemberAccess:
					RewriteExpr(static_cast<FMemberAccessExpr&>(Expr).Object);
					return;
				case EExprKind::MethodCall:
					{
						auto& MC = static_cast<FMethodCallExpr&>(Expr);
						RewriteExpr(MC.Object);
						for (auto& Arg : MC.Arguments)
						{
							RewriteExpr(Arg);
						}
						return;
					}
				case EExprKind::IndexAccess:
					{
						auto& Idx = static_cast<FIndexAccessExpr&>(Expr);
						RewriteExpr(Idx.Object);
						RewriteExpr(Idx.Index);
						return;
					}
				case EExprKind::ArrayInit:
					{
						auto& Arr = static_cast<FArrayInitExpr&>(Expr);
						for (auto& Elem : Arr.Elements) RewriteExpr(Elem);
						for (auto& Entry : Arr.DesignatedEntries) RewriteExpr(Entry.Value);
						return;
					}
				case EExprKind::MapInit:
					{
						auto& Map = static_cast<FMapInitExpr&>(Expr);
						for (auto& Entry : Map.Entries)
						{
							RewriteExpr(Entry.Key);
							RewriteExpr(Entry.Value);
						}
						return;
					}
				case EExprKind::PackExpansion:
					RewriteExpr(static_cast<FPackExpansionExpr&>(Expr).Pattern);
					return;
				case EExprKind::Fold:
					{
						auto& Fold = static_cast<FFoldExpr&>(Expr);
						RewriteExpr(Fold.PackPattern);
						RewriteExpr(Fold.Init);
						return;
					}
				case EExprKind::Lambda:
					{
						auto& Nested = static_cast<FLambdaExpr&>(Expr);
						for (auto& Cap : Nested.Captures)
						{
							if (Cap.Initializer) RewriteExpr(Cap.Initializer);
						}
						ShadowStack.emplace_back();
						for (const auto& Cap : Nested.Captures)
						{
							if (Cap.Initializer) ShadowStack.back().insert(Cap.Name);
						}
						for (const auto& P : Nested.Parameters) ShadowStack.back().insert(P.Name);
						if (Nested.Body) RewriteStmt(*Nested.Body);
						if (Nested.ExpressionBody) RewriteExpr(Nested.ExpressionBody);
						ShadowStack.pop_back();
						return;
					}
				default:
					return;
				}
			};

			RewriteStmt = [&](FStmt& Stmt)
			{
				switch (Stmt.Kind)
				{
				case EStmtKind::Expr:
					RewriteExpr(static_cast<FExprStmt&>(Stmt).Expression);
					return;
				case EStmtKind::VarDecl:
					{
						auto& VD = static_cast<FVarDeclStmt&>(Stmt);
						RewriteExpr(VD.Initializer);
						ShadowStack.back().insert(VD.Name);
						return;
					}
				case EStmtKind::VarDeclGroup:
					{
						auto& Grp = static_cast<FVarDeclGroupStmt&>(Stmt);
						for (auto& D : Grp.Declarations)
						{
							if (D)
							{
								RewriteExpr(D->Initializer);
								ShadowStack.back().insert(D->Name);
							}
						}
						return;
					}
				case EStmtKind::Return:
					RewriteExpr(static_cast<FReturnStmt&>(Stmt).Value);
					return;
				case EStmtKind::Throw:
					RewriteExpr(static_cast<FThrowStmt&>(Stmt).Value);
					return;
				case EStmtKind::Block:
					{
						ShadowStack.emplace_back();
						for (auto& Child : static_cast<FBlockStmt&>(Stmt).Statements)
						{
							if (Child) RewriteStmt(*Child);
						}
						ShadowStack.pop_back();
						return;
					}
				case EStmtKind::If:
					{
						auto& If = static_cast<FIfStmt&>(Stmt);
						ShadowStack.emplace_back();
						if (If.Init) RewriteStmt(*If.Init);
						RewriteExpr(If.Condition);
						if (If.ThenBranch) RewriteStmt(*If.ThenBranch);
						if (If.ElseBranch) RewriteStmt(*If.ElseBranch);
						ShadowStack.pop_back();
						return;
					}
				case EStmtKind::While:
					{
						auto& W = static_cast<FWhileStmt&>(Stmt);
						RewriteExpr(W.Condition);
						if (W.Body)
						{
							ShadowStack.emplace_back();
							RewriteStmt(*W.Body);
							ShadowStack.pop_back();
						}
						return;
					}
				case EStmtKind::DoWhile:
					{
						auto& DW = static_cast<FDoWhileStmt&>(Stmt);
						if (DW.Body)
						{
							ShadowStack.emplace_back();
							RewriteStmt(*DW.Body);
							ShadowStack.pop_back();
						}
						RewriteExpr(DW.Condition);
						return;
					}
				case EStmtKind::For:
					{
						auto& F = static_cast<FForStmt&>(Stmt);
						ShadowStack.emplace_back();
						if (F.Init) RewriteStmt(*F.Init);
						for (auto& IE : F.InitExpressions) RewriteExpr(IE);
						RewriteExpr(F.Condition);
						RewriteExpr(F.Step);
						for (auto& SE : F.StepExpressions) RewriteExpr(SE);
						if (F.Body) RewriteStmt(*F.Body);
						ShadowStack.pop_back();
						return;
					}
				case EStmtKind::ForEach:
					{
						auto& FE = static_cast<FForEachStmt&>(Stmt);
						RewriteExpr(FE.Collection);
						ShadowStack.emplace_back();
						ShadowStack.back().insert(FE.ElementName);
						if (FE.bHasKeyBinding) ShadowStack.back().insert(FE.KeyName);
						if (FE.Body) RewriteStmt(*FE.Body);
						ShadowStack.pop_back();
						return;
					}
				case EStmtKind::Switch:
					{
						auto& SW = static_cast<FSwitchStmt&>(Stmt);
						ShadowStack.emplace_back();
						if (SW.Init) RewriteStmt(*SW.Init);
						RewriteExpr(SW.Discriminant);
						for (auto& Case : SW.Cases)
						{
							for (auto& L : Case.Labels) RewriteExpr(L);
							if (Case.Body)
							{
								ShadowStack.emplace_back();
								RewriteStmt(*Case.Body);
								ShadowStack.pop_back();
							}
						}
						ShadowStack.pop_back();
						return;
					}
				case EStmtKind::Try:
					{
						auto& T = static_cast<FTryStmt&>(Stmt);
						if (T.TryBlock) RewriteStmt(*T.TryBlock);
						for (auto& C : T.Catches)
						{
							ShadowStack.emplace_back();
							if (!C.Name.empty()) ShadowStack.back().insert(C.Name);
							if (C.Body) RewriteStmt(*C.Body);
							ShadowStack.pop_back();
						}
						if (T.FinallyBlock) RewriteStmt(*T.FinallyBlock);
						return;
					}
				default:
					return;
				}
			};

			RewriteStmt(RootBlock);
		}
	}

	bool VeroScriptCompiler::CompileGenericLambdaVarDecl(
	    const FVarDeclStmt& VarDecl,
	    const FLambdaExpr& Lambda,
	    FEmitter& Emitter)
	{
		if (!Lambda.Body)
		{
			ReportErrorId("diag.lambda_requires_a_body", Lambda.Location);
			return false;
		}
		std::vector<FBytecodeCapture> Captures;
		std::unordered_map<std::string, const FLambdaCapture*> CaptureSources;
		bool bNeedsThis = false;
		if (!ResolveLambdaCaptures(Lambda, Lambda.Parameters, Captures, CaptureSources, bNeedsThis, false, true))
		{
			return false;
		}

		FScope::FGenericLambdaBinding Binding;
		Binding.Lambda = &Lambda;
		Binding.Captures = Captures;
		Binding.bNeedsThis = bNeedsThis;
		Binding.OwnerModulePath = CurrentModulePath;
		Binding.OwnerNamespace = CurrentNamespacePrefix;
		Binding.LexicalAccessFunctionLinkage = CurrentAccessFunctionLinkage;
		Binding.EnclosingTypeSubst = ActiveTypeSubst;
		const std::uint64_t DeterministicLambdaOrdinal = NextGenericLambdaEnvId++;
		Binding.IdentityKey = "$GL|" + CurrentModulePath + "|" +
		    (CurrentFunction ? CurrentFunction->Name : std::string{}) + "|" +
		    VarDecl.Name + "|" + std::to_string(Lambda.Location.Line) + ":" +
		    std::to_string(Lambda.Location.Column) + "#" +
		    std::to_string(DeterministicLambdaOrdinal);

		// Separate value captures (stored in a shared heap RC class `$GLenv_N`)
		// and reference captures (stored in enclosing hidden ref slots).
		std::vector<const FBytecodeCapture*> ValueCaptures;
		for (const auto& Cap : Captures)
		{
			if (Cap.Mode != EClosureCaptureMode::Reference)
			{
				ValueCaptures.push_back(&Cap);
			}
		}

		const std::uint16_t LocalSlot = AllocateLocal(VarDecl.Name);
		Binding.EnvLocalSlot = LocalSlot;

		if (!ValueCaptures.empty())
		{
			const std::string EnvName = "$GLenv_" + std::to_string(DeterministicLambdaOrdinal);
			FBytecodeTypeDesc EnvDesc;
			EnvDesc.Name = EnvName;
			EnvDesc.Kind = EScriptObjectKind::Class;
			for (const auto* Cap : ValueCaptures)
			{
				FBytecodeFieldDesc Field;
				Field.Name = Cap->Name;
				Field.TypeName = Cap->TypeName;
				Field.bIsConst = !Cap->bWritable;
				EnvDesc.Fields.push_back(std::move(Field));
			}
			Module->Types.push_back(std::move(EnvDesc));
			const std::uint16_t EnvTypeIndex = static_cast<std::uint16_t>(Module->Types.size() - 1);
			Binding.EnvTypeName = EnvName;
			Binding.EnvTypeIndex = EnvTypeIndex;

			Emitter.EmitU16Operand(EOpcode::NewObject, EnvTypeIndex);
			Emitter.EmitU16Operand(EOpcode::StoreLocal, LocalSlot);

			for (const auto* Cap : ValueCaptures)
			{
				const auto Found = CaptureSources.find(Cap->Name);
				const FExpr* Initializer = Found != CaptureSources.end() ? Found->second->Initializer.get() : nullptr;
				FIdentifierExpr Source(Cap->Name);
				Source.Location = Lambda.Location;
				const FExpr& Expression = Initializer ? *Initializer : Source;

				Emitter.EmitU16Operand(EOpcode::LoadLocal, LocalSlot);
				const std::string PreviousExpected = ExpressionExpectedType;
				ExpressionExpectedType = Cap->TypeName;
				const bool bCompiled = CompileExpression(Expression) && EmitValueCoercionForTarget(Emitter, Cap->TypeName, Expression, Expression.Location);
				ExpressionExpectedType = PreviousExpected;
				if (!bCompiled) return false;
				if (NeedsPassByValueCopy(Cap->TypeName) && !CanTransferCoercedValue(Expression, Cap->TypeName))
				{
					EmitValueCopy(Emitter, Cap->TypeName);
				}
				Emitter.EmitU16Operand(EOpcode::StoreField, AddString(Cap->Name));
				Emitter.Emit(EOpcode::Pop);
			}
		}
		else
		{
			FBytecodeConstant Zero;
			Zero.Kind = EConstantKind::I32;
			Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(Zero));
			Emitter.EmitU16Operand(EOpcode::StoreLocal, LocalSlot);
		}

		for (const auto& Cap : Captures)
		{
			if (Cap.Mode == EClosureCaptureMode::Reference)
			{
				const auto Found = CaptureSources.find(Cap.Name);
				const FExpr* Initializer = Found != CaptureSources.end() ? Found->second->Initializer.get() : nullptr;
				FIdentifierExpr Source(Cap.Name);
				Source.Location = Lambda.Location;
				const FExpr& Expression = Initializer ? *Initializer : Source;
				const std::uint16_t RefSlot = AllocateLocal("$gl_ref_" + std::to_string(NextAssignTempId++));
				if (!CompileRefArgument(Emitter, Expression, Expression.Location, Cap.bWritable))
				{
					return false;
				}
				Emitter.EmitU16Operand(EOpcode::StoreLocal, RefSlot);
				Binding.RefCaptureSlots[Cap.Name] = RefSlot;
			}
		}

		Scopes.back().LocalTypes.emplace(VarDecl.Name, "@generic_lambda:" + Binding.IdentityKey);
		if (VarDecl.bIsConst)
		{
			Scopes.back().LocalConsts.insert(VarDecl.Name);
		}
		Scopes.back().LocalGenericLambdas.emplace(VarDecl.Name, std::move(Binding));
		return true;
	}

	bool VeroScriptCompiler::CompileGenericLambdaCopyVarDecl(
	    const FVarDeclStmt& VarDecl,
	    const FScope::FGenericLambdaBinding& SourceBinding,
	    FEmitter& Emitter)
	{
		FScope::FGenericLambdaBinding Copy = SourceBinding;
		const std::uint16_t LocalSlot = AllocateLocal(VarDecl.Name);
		Copy.EnvLocalSlot = LocalSlot;

		Emitter.EmitU16Operand(EOpcode::LoadLocal, SourceBinding.EnvLocalSlot);
		Emitter.EmitU16Operand(EOpcode::StoreLocal, LocalSlot);

		Scopes.back().LocalTypes.emplace(VarDecl.Name, "@generic_lambda:" + Copy.IdentityKey);
		if (VarDecl.bIsConst)
		{
			Scopes.back().LocalConsts.insert(VarDecl.Name);
		}
		Scopes.back().LocalGenericLambdas.emplace(VarDecl.Name, std::move(Copy));
		return true;
	}

	bool VeroScriptCompiler::InstantiateGenericLambda(
	    const FLambdaExpr& Lambda,
	    const FScope::FGenericLambdaBinding* Binding,
	    const std::vector<std::string>& ArgTypeNames,
	    const std::string* ExpectedReturnType,
	    std::uint16_t& OutFunctionIndex,
	    std::string& OutClosedFnType,
	    std::vector<FFunctionParam>& OutClosedParams,
	    std::vector<FBytecodeCapture>& OutCompiledCaptures,
	    const FSourceLocation& CallLocation,
	    const bool bReportErrors,
	    const bool bCompileBody) const
	{
		OutFunctionIndex = static_cast<std::uint16_t>(-1);
		OutClosedFnType.clear();
		OutClosedParams.clear();
		OutCompiledCaptures.clear();
		if (!Lambda.Body)
		{
			if (bReportErrors)
			{
				const_cast<VeroScriptCompiler*>(this)->ReportErrorId("diag.lambda_requires_a_body", Lambda.Location);
			}
			return false;
		}

		auto& MutableSelf = *const_cast<VeroScriptCompiler*>(this);
		const bool bSavedHasError = MutableSelf.bHasError;
		const auto SavedError = MutableSelf.Error;
		const auto Fail = [&](const std::string& Msg, const FSourceLocation& Loc) -> bool
		{
			if (bReportErrors)
			{
				if (!MutableSelf.HasError())
				{
					MutableSelf.ReportError(Msg, Loc.Line > 0 ? Loc : CallLocation);
				}
			}
			else
			{
				MutableSelf.bHasError = bSavedHasError;
				MutableSelf.Error = SavedError;
			}
			return false;
		};

		const std::string DeclModule = Binding ? Binding->OwnerModulePath : CurrentModulePath;
		const std::string DeclNamespace = Binding ? Binding->OwnerNamespace : CurrentNamespacePrefix;
		const std::unordered_map<std::string, std::string> EnclosingSubst =
		    Binding ? Binding->EnclosingTypeSubst : ActiveTypeSubst;

		FFunctionDecl Signature;
		Signature.Name = "$generic_lambda";
		Signature.ModulePath = DeclModule;
		Signature.TemplateParameters = Lambda.TemplateParameters;
		Signature.TypeParams = Lambda.TypeParams;
		Signature.TypeParamDefaults = Lambda.TypeParamDefaults;
		Signature.Bounds = Lambda.Bounds;
		Signature.Location = Lambda.Location;
		for (const auto& P : Lambda.Parameters)
		{
			Signature.Parameters.push_back(CloneFunctionParameter(P));
		}

		std::vector<std::string> ConcreteTypes;
		if (!TryInferGenericFunctionTypeParams(Signature, ArgTypeNames, {}, ConcreteTypes, &EnclosingSubst))
		{
			// G6: Report which template parameter could not be deduced when reporting errors.
			std::string MissingName;
			const auto& TNames = TemplateParameterNames(Signature);
			for (std::size_t I = 0; I < TNames.size(); ++I)
			{
				if (!Signature.TemplateParameters.IsEmpty() &&
				    I < Signature.TemplateParameters.GetParameters().size() &&
				    !Signature.TemplateParameters.GetParameters()[I].bIsAnonymousShorthand)
				{
					MissingName = TNames[I];
					break;
				}
			}
			if (!MissingName.empty())
			{
				return Fail("cannot deduce lambda template parameter '" + MissingName + "' from call arguments", CallLocation);
			}
			return Fail("cannot deduce generic lambda parameter types from call arguments", CallLocation);
		}

		const auto ConstraintCheck = CheckDeclarationConstraints(
		    Lambda.TemplateParameters,
		    Lambda.TypeParams,
		    Lambda.Bounds,
		    Lambda.RequiresClause,
		    ConcreteTypes,
		    DeclModule,
		    DeclNamespace,
		    "lambda",
		    Lambda.Location,
		    CallLocation);
		if (ConstraintCheck.Status == EConstraintCheckStatus::HardError)
		{
			return Fail(ConstraintCheck.Reason,
			    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : CallLocation);
		}
		if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
		{
			return Fail(ConstraintCheck.Reason.empty() ? "generic lambda constraints not satisfied" : ConstraintCheck.Reason,
			    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : CallLocation);
		}

		std::unordered_map<std::string, std::string> CombinedSubst = EnclosingSubst;
		const auto& TNames = TemplateParameterNames(Signature);
		for (std::size_t I = 0; I < TNames.size() && I < ConcreteTypes.size(); ++I)
		{
			CombinedSubst[TNames[I]] = ConcreteTypes[I];
		}

		// Expand parameter packs if any.
		std::vector<FFunctionParam> ExpandedParams;
		if (CompilerDetail::HasParameterPackInParams(Lambda.Parameters))
		{
			std::string PackErr;
			if (!CompilerDetail::ExpandFunctionParameterList(
			        Lambda.Parameters, CombinedSubst,
			        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
			        {
				        return SubstituteTypeNameWith(T, S);
			        },
			        ExpandedParams, CombinedSubst, PackErr))
			{
				return Fail(PackErr.empty() ? "failed to expand lambda parameter pack" : PackErr, CallLocation);
			}
		}
		else
		{
			for (const auto& P : Lambda.Parameters)
			{
				ExpandedParams.push_back(CloneFunctionParameter(P));
			}
		}

		// Substitute shorthand auto and template parameters into concrete closed parameters.
		OutClosedParams.reserve(ExpandedParams.size());
		std::vector<std::string> ClosedParamTypes;
		ClosedParamTypes.reserve(ExpandedParams.size());
		for (auto& P : ExpandedParams)
		{
			const std::string EffType = EffectiveParamTypeName(P);
			std::string ClosedType = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(EffType, CombinedSubst), DeclModule),
			    DeclModule);
			P.TypeName = ClosedType;
			P.bIsShorthandAuto = false;
			P.ShorthandParamName.clear();
			const auto Norm = NormalizeTypeQualifiers(ClosedType, P.bIsConst, DeclModule);
			std::string SigType;
			if (P.bIsVariadic)
			{
				SigType = MakeDynamicArrayTypeName(Norm.CanonicalElementType());
			}
			else if (P.bIsRef)
			{
				SigType = Norm.bSlotConst ? ("const ref " + Norm.ValueType()) : ("ref " + Norm.ValueType());
			}
			else
			{
				SigType = Norm.ValueType();
			}
			ClosedParamTypes.push_back(std::move(SigType));
			OutClosedParams.push_back(std::move(P));
		}

		// Determine captures for the compiled specialization function.
		std::unordered_set<std::string> ValueCaptureNames;
		bool bNeedsThis = false;
		if (Binding)
		{
			bNeedsThis = Binding->bNeedsThis;
			if (!Binding->EnvTypeName.empty())
			{
				const std::string EnvCapType = Lambda.bMutable
				    ? Binding->EnvTypeName
				    : ("const " + Binding->EnvTypeName);
				OutCompiledCaptures.push_back({"$gl_env", EnvCapType, EClosureCaptureMode::Value, false});
				for (const auto& Cap : Binding->Captures)
				{
					if (Cap.Mode != EClosureCaptureMode::Reference)
					{
						ValueCaptureNames.insert(Cap.Name);
					}
				}
			}
			for (const auto& Cap : Binding->Captures)
			{
				if (Cap.Mode == EClosureCaptureMode::Reference)
				{
					OutCompiledCaptures.push_back(Cap);
				}
			}
		}
		else
		{
			std::unordered_map<std::string, const FLambdaCapture*> CaptureSources;
			if (!MutableSelf.ResolveLambdaCaptures(Lambda, OutClosedParams, OutCompiledCaptures, CaptureSources, bNeedsThis, false, bReportErrors))
			{
				return false;
			}
		}

		// Clone & rewrite body if value captures live in `$gl_env`, and lower `if constexpr`.
		std::unique_ptr<FExpr> ClonedLambdaExpr = CloneExpression(Lambda);
		auto& ClonedLambda = static_cast<FLambdaExpr&>(*ClonedLambdaExpr);
		ClonedLambda.Parameters.clear();
		for (const auto& P : OutClosedParams)
		{
			ClonedLambda.Parameters.push_back(CloneFunctionParameter(P));
		}
		if (!ValueCaptureNames.empty() && ClonedLambda.Body)
		{
			std::unordered_set<std::string> InitialShadowed;
			for (const auto& P : OutClosedParams) InitialShadowed.insert(P.Name);
			RewriteIdentifiersToEnvFields(*ClonedLambda.Body, ValueCaptureNames, InitialShadowed, "$gl_env");
		}
		{
			CompilerDetail::FTemplateBindingScope SubstScope(MutableSelf.ActiveTypeSubst, CombinedSubst);
			std::unique_ptr<FBlockStmt> LoweredBody;
			if (ClonedLambda.Body && !MutableSelf.LowerConstantBranches(*ClonedLambda.Body, LoweredBody, &OutClosedParams))
			{
				return Fail("failed to evaluate if constexpr in generic lambda", CallLocation);
			}
			if (LoweredBody)
			{
				ClonedLambda.Body = std::move(LoweredBody);
			}
		}

		// Determine closed return type.
		std::string ClosedReturnType;
		const bool bDecltypeAutoReturn =
		    Lambda.ReturnPlaceholder.Kind == EPlaceholderKind::DecltypeAuto ||
		    Lambda.ReturnType == "decltype(auto)";
		if (bDecltypeAutoReturn || Lambda.ReturnType.empty())
		{
			if (!DeduceLambdaReturnType(ClonedLambda, OutClosedParams, OutCompiledCaptures, bNeedsThis, CombinedSubst, ClosedReturnType, bReportErrors))
			{
				return Fail("cannot deduce generic lambda return type", CallLocation);
			}
		}
		else
		{
			if (!ResolveLambdaExplicitReturnType(ClonedLambda, OutClosedParams, OutCompiledCaptures, bNeedsThis, CombinedSubst, ClosedReturnType, bReportErrors))
			{
				return Fail("cannot resolve generic lambda return type", CallLocation);
			}
		}

		if (ExpectedReturnType && !ExpectedReturnType->empty())
		{
			const std::string Written = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(ClosedReturnType, CombinedSubst), DeclModule),
			    DeclModule);
			const std::string Expected = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(*ExpectedReturnType, CombinedSubst), DeclModule),
			    DeclModule);
			if (Written != Expected && !IsSubtypeOf(Written, Expected))
			{
				if (bReportErrors)
				{
					auto [WD, ED] = CompilerDetail::FormatDisambiguatedTypeNamePair(
					    Written, Expected,
					    MutableSelf.DisplayTypeName(Written), MutableSelf.DisplayTypeName(Expected));
					MutableSelf.ReportErrorId(
					    "diag.lambda_return_type_conflicts_with_expected",
					    CallLocation,
					    {std::move(WD), std::move(ED)});
				}
				else
				{
					MutableSelf.bHasError = bSavedHasError;
					MutableSelf.Error = SavedError;
				}
				return false;
			}
		}

		OutClosedFnType = Runtime::MakeFunctionTypeName(ClosedParamTypes, ClosedReturnType);
		if (!bCompileBody)
		{
			if (!bReportErrors)
			{
				MutableSelf.bHasError = bSavedHasError;
				MutableSelf.Error = SavedError;
			}
			return true;
		}

		// Specialization key includes lambda identity + concrete template args so:
		// - Calling the same specialization twice reuses bytecode & local statics (G3)
		// - Different type args get isolated functions & isolated local statics (G3)
		std::string Identity;
		if (Binding)
		{
			Identity = Binding->IdentityKey;
		}
		else
		{
			Identity = "$GL_imm|" + std::string(DeclModule) + "|" +
			    (CurrentFunction ? CurrentFunction->Name : std::string{}) + "|" +
			    std::string(Lambda.Location.FileLabel) + "|" + std::to_string(Lambda.Location.Line) + ":" +
			    std::to_string(Lambda.Location.Column) + "|" + std::to_string(Lambda.Parameters.size()) +
			    "|" + (Lambda.bMutable ? "m" : "c") + "|" + Lambda.ReturnType;
			for (const auto& Tp : Lambda.TemplateParameters.GetParameters())
			{
				Identity += "|" + Tp.Name;
			}
			for (const auto& Param : Lambda.Parameters)
			{
				Identity += "|" + Param.TypeName + ":" + Param.Name;
			}
			Identity += "|" + std::to_string(ComputeCallableSemanticIdentity(
			    Lambda.Body.get(), Lambda.ExpressionBody.get(), false));
		}
		const std::string SpecKey = MangleGenericInstanceName(Identity, ConcreteTypes) +
		    "|" + (Binding ? Binding->EnvTypeName : std::string{});
		if (const auto Found = GenericLambdaSpecializations.find(SpecKey); Found != GenericLambdaSpecializations.end())
		{
			OutFunctionIndex = Found->second;
			if (!bReportErrors)
			{
				MutableSelf.bHasError = bSavedHasError;
				MutableSelf.Error = SavedError;
			}
			return true;
		}

		const std::string SpecFuncName = "$GLfn_" + std::to_string(GenericLambdaSpecializations.size()) + "_" +
		    std::to_string(Runtime::Fnv1a64(14695981039346656037ull, SpecKey));
		const bool bCompileAsMethod = bNeedsThis;
		const bool bConstThis = bNeedsThis && CurrentFunction && CurrentFunction->bIsConstMethod;
		const std::uint16_t OwnerTypeIndex = bNeedsThis && CurrentFunction
		    ? CurrentFunction->OwnerTypeIndex
		    : static_cast<std::uint16_t>(-1);
		const std::string LexicalAccess = Binding ? Binding->LexicalAccessFunctionLinkage : CurrentAccessFunctionLinkage;
		const std::string PreviousExpectedType = MutableSelf.ExpressionExpectedType;
		MutableSelf.ExpressionExpectedType.clear();
		bool bBodyOk = false;
		{
			CompilerDetail::FTemplateBindingScope SubstScope(MutableSelf.ActiveTypeSubst, CombinedSubst);
			bBodyOk = MutableSelf.CompileFunction(
			    SpecFuncName,
			    ClosedReturnType,
			    OutClosedParams,
			    *ClonedLambda.Body,
			    bCompileAsMethod,
			    OwnerTypeIndex,
			    DeclModule,
			    Lambda.Location,
			    false,
			    &OutCompiledCaptures,
			    bConstThis,
			    nullptr,
			    &LexicalAccess);
		}
		MutableSelf.ExpressionExpectedType = PreviousExpectedType;
		if (!bBodyOk)
		{
			if (!bReportErrors)
			{
				MutableSelf.bHasError = bSavedHasError;
				MutableSelf.Error = SavedError;
			}
			return false;
		}

		OutFunctionIndex = MutableSelf.FindFunctionIndex(SpecFuncName);
		if (OutFunctionIndex == static_cast<std::uint16_t>(-1))
		{
			return Fail("failed to compile generic lambda specialization", CallLocation);
		}
		GenericLambdaSpecializations.emplace(SpecKey, OutFunctionIndex);
		if (!bReportErrors)
		{
			MutableSelf.bHasError = bSavedHasError;
			MutableSelf.Error = SavedError;
		}
		return true;
	}

	bool VeroScriptCompiler::TryResolveGenericLambdaCallReturnType(
	    const FLambdaExpr& Lambda,
	    const FScope::FGenericLambdaBinding* Binding,
	    const std::vector<const FExpr*>& Arguments,
	    std::string& OutReturnType) const
	{
		OutReturnType.clear();
		std::vector<std::string> ArgTypeNames;
		ArgTypeNames.reserve(Arguments.size());
		for (const FExpr* Arg : Arguments)
		{
			std::string Encoded = Arg ? EncodeOperatorArgType(*Arg) : std::string{};
			if (Encoded.empty())
			{
				return false;
			}
			ArgTypeNames.push_back(std::move(Encoded));
		}
		std::uint16_t DummyIdx = static_cast<std::uint16_t>(-1);
		std::string ClosedFnType;
		std::vector<FFunctionParam> ClosedParams;
		std::vector<FBytecodeCapture> CompiledCaptures;
		if (!InstantiateGenericLambda(
		        Lambda, Binding, ArgTypeNames, nullptr,
		        DummyIdx, ClosedFnType, ClosedParams, CompiledCaptures,
		        Lambda.Location, false, false))
		{
			return false;
		}
		std::vector<std::string> DummyParams;
		return Runtime::ParseFunctionType(ClosedFnType, DummyParams, OutReturnType);
	}

	bool VeroScriptCompiler::CompileGenericLambdaCall(
	    const FLambdaExpr& Lambda,
	    const FScope::FGenericLambdaBinding* Binding,
	    const std::vector<const FExpr*>& Arguments,
	    FEmitter& Emitter,
	    const FSourceLocation& CallLocation)
	{
		std::vector<std::string> ArgTypeNames;
		ArgTypeNames.reserve(Arguments.size());
		for (const FExpr* Arg : Arguments)
		{
			std::string Encoded = Arg ? EncodeOperatorArgType(*Arg) : std::string{};
			if (Encoded.empty())
			{
				ReportError("cannot resolve argument type for generic lambda call",
				    Arg ? Arg->Location : CallLocation);
				return false;
			}
			ArgTypeNames.push_back(std::move(Encoded));
		}
		std::uint16_t FunctionIndex = static_cast<std::uint16_t>(-1);
		std::string ClosedFnType;
		std::vector<FFunctionParam> ClosedParams;
		std::vector<FBytecodeCapture> CompiledCaptures;
		if (!InstantiateGenericLambda(
		        Lambda, Binding, ArgTypeNames, nullptr,
		        FunctionIndex, ClosedFnType, ClosedParams, CompiledCaptures,
		        CallLocation, true, true))
		{
			return false;
		}
		std::vector<std::string> ClosedParamTypes;
		std::string ClosedReturnType;
		if (!Runtime::ParseFunctionType(ClosedFnType, ClosedParamTypes, ClosedReturnType))
		{
			ReportError("invalid generic lambda signature", CallLocation);
			return false;
		}

		// Emit arguments (handling variadic trailing parameter if present).
		const bool bVariadic = IsVariadicParamList(ClosedParams);
		if (bVariadic)
		{
			const std::size_t FixedCount = FixedParamCount(ClosedParams);
			const auto Norm = NormalizeTypeQualifiers(ClosedParams.back().TypeName, ClosedParams.back().bIsConst, CurrentModulePath);
			FScope::FVariadicLambdaInfo VarInfo;
			VarInfo.FixedCount = FixedCount;
			VarInfo.ElementType = Norm.CanonicalElementType();
			VarInfo.ArrayType = MakeDynamicArrayTypeName(VarInfo.ElementType);
			return CompileVariadicLambdaCall(
			    ClosedParamTypes, VarInfo, Arguments,
			    [&]() -> bool
			    {
				    if (Binding)
				    {
					    if (!Binding->EnvTypeName.empty())
					    {
						    Emitter.EmitU16Operand(EOpcode::LoadLocal, Binding->EnvLocalSlot);
					    }
					    for (const auto& Cap : CompiledCaptures)
					    {
						    if (Cap.Mode == EClosureCaptureMode::Reference)
						    {
							    const auto SlotIt = Binding->RefCaptureSlots.find(Cap.Name);
							    if (SlotIt == Binding->RefCaptureSlots.end()) return false;
							    Emitter.EmitU16Operand(EOpcode::LoadLocal, SlotIt->second);
						    }
					    }
				    }
				    else
				    {
					    std::vector<FBytecodeCapture> ImmCaps;
					    std::unordered_map<std::string, const FLambdaCapture*> ImmSources;
					    bool bImmThis = false;
					    if (!ResolveLambdaCaptures(Lambda, ClosedParams, ImmCaps, ImmSources, bImmThis, false, true)) return false;
					    for (const auto& Cap : ImmCaps)
					    {
						    const auto Found = ImmSources.find(Cap.Name);
						    const FExpr* Init = Found != ImmSources.end() ? Found->second->Initializer.get() : nullptr;
						    FIdentifierExpr Src(Cap.Name);
						    Src.Location = Lambda.Location;
						    const FExpr& Expr = Init ? *Init : Src;
						    if (Cap.Mode == EClosureCaptureMode::Reference)
						    {
							    if (!CompileRefArgument(Emitter, Expr, Expr.Location, Cap.bWritable)) return false;
						    }
						    else
						    {
							    const auto Prev = ExpressionExpectedType;
							    ExpressionExpectedType = Cap.TypeName;
							    const bool bOk = CompileExpression(Expr) && EmitValueCoercionForTarget(Emitter, Cap.TypeName, Expr, Expr.Location);
							    ExpressionExpectedType = Prev;
							    if (!bOk) return false;
							    if (NeedsPassByValueCopy(Cap.TypeName) && !CanTransferCoercedValue(Expr, Cap.TypeName)) EmitValueCopy(Emitter, Cap.TypeName);
						    }
					    }
				    }
				    Emitter.EmitMakeClosure(FunctionIndex, static_cast<std::uint8_t>(CompiledCaptures.size()));
				    return true;
			    },
			    Emitter, CallLocation);
		}

		if (Arguments.size() != ClosedParamTypes.size())
		{
			ReportError("wrong argument count for generic lambda call", CallLocation);
			return false;
		}
		for (std::size_t I = 0; I < Arguments.size(); ++I)
		{
			if (!CompileOperatorArgument(Emitter, *Arguments[I], ClosedParamTypes[I], CallLocation))
			{
				return false;
			}
		}

		// Emit closure captures + MakeClosure + CallIndirect.
		if (Binding)
		{
			if (!Binding->EnvTypeName.empty())
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, Binding->EnvLocalSlot);
			}
			for (const auto& Cap : CompiledCaptures)
			{
				if (Cap.Mode == EClosureCaptureMode::Reference)
				{
					const auto SlotIt = Binding->RefCaptureSlots.find(Cap.Name);
					if (SlotIt == Binding->RefCaptureSlots.end())
					{
						ReportError("missing reference capture slot for generic lambda", CallLocation);
						return false;
					}
					Emitter.EmitU16Operand(EOpcode::LoadLocal, SlotIt->second);
				}
			}
		}
		else
		{
			std::vector<FBytecodeCapture> ImmCaps;
			std::unordered_map<std::string, const FLambdaCapture*> ImmSources;
			bool bImmThis = false;
			if (!ResolveLambdaCaptures(Lambda, ClosedParams, ImmCaps, ImmSources, bImmThis, false, true))
			{
				return false;
			}
			for (const auto& Cap : ImmCaps)
			{
				const auto Found = ImmSources.find(Cap.Name);
				const FExpr* Init = Found != ImmSources.end() ? Found->second->Initializer.get() : nullptr;
				FIdentifierExpr Src(Cap.Name);
				Src.Location = Lambda.Location;
				const FExpr& Expr = Init ? *Init : Src;
				if (Cap.Mode == EClosureCaptureMode::Reference)
				{
					if (!CompileRefArgument(Emitter, Expr, Expr.Location, Cap.bWritable)) return false;
				}
				else
				{
					const auto Prev = ExpressionExpectedType;
					ExpressionExpectedType = Cap.TypeName;
					const bool bOk = CompileExpression(Expr) && EmitValueCoercionForTarget(Emitter, Cap.TypeName, Expr, Expr.Location);
					ExpressionExpectedType = Prev;
					if (!bOk) return false;
					if (NeedsPassByValueCopy(Cap.TypeName) && !CanTransferCoercedValue(Expr, Cap.TypeName))
					{
						EmitValueCopy(Emitter, Cap.TypeName);
					}
				}
			}
		}
		Emitter.EmitMakeClosure(FunctionIndex, static_cast<std::uint8_t>(CompiledCaptures.size()));
		Emitter.EmitCallIndirect(static_cast<std::uint8_t>(Arguments.size()));
		return true;
	}

	bool VeroScriptCompiler::CompileGenericLambdaToFunctionValue(
	    const FLambdaExpr& Lambda,
	    const FScope::FGenericLambdaBinding* Binding,
	    FEmitter& Emitter,
	    const FSourceLocation& Location)
	{
		std::vector<std::string> ExpectedParams;
		std::string ExpectedReturn;
		if (ExpressionExpectedType.empty() ||
		    !Runtime::ParseFunctionType(ExpressionExpectedType, ExpectedParams, ExpectedReturn))
		{
			ReportError("generic lambda requires a concrete function type target", Location);
			return false;
		}
		std::uint16_t FunctionIndex = static_cast<std::uint16_t>(-1);
		std::string ClosedFnType;
		std::vector<FFunctionParam> ClosedParams;
		std::vector<FBytecodeCapture> CompiledCaptures;
		if (!InstantiateGenericLambda(
		        Lambda, Binding, ExpectedParams, &ExpectedReturn,
		        FunctionIndex, ClosedFnType, ClosedParams, CompiledCaptures,
		        Location, true, true))
		{
			return false;
		}
		if (Binding)
		{
			if (!Binding->EnvTypeName.empty())
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, Binding->EnvLocalSlot);
			}
			for (const auto& Cap : CompiledCaptures)
			{
				if (Cap.Mode == EClosureCaptureMode::Reference)
				{
					const auto SlotIt = Binding->RefCaptureSlots.find(Cap.Name);
					if (SlotIt == Binding->RefCaptureSlots.end())
					{
						ReportError("missing reference capture slot for generic lambda", Location);
						return false;
					}
					Emitter.EmitU16Operand(EOpcode::LoadLocal, SlotIt->second);
				}
			}
		}
		else
		{
			std::vector<FBytecodeCapture> ImmCaps;
			std::unordered_map<std::string, const FLambdaCapture*> ImmSources;
			bool bImmThis = false;
			if (!ResolveLambdaCaptures(Lambda, ClosedParams, ImmCaps, ImmSources, bImmThis, false, true))
			{
				return false;
			}
			for (const auto& Cap : ImmCaps)
			{
				const auto Found = ImmSources.find(Cap.Name);
				const FExpr* Init = Found != ImmSources.end() ? Found->second->Initializer.get() : nullptr;
				FIdentifierExpr Src(Cap.Name);
				Src.Location = Lambda.Location;
				const FExpr& Expr = Init ? *Init : Src;
				if (Cap.Mode == EClosureCaptureMode::Reference)
				{
					if (!CompileRefArgument(Emitter, Expr, Expr.Location, Cap.bWritable)) return false;
				}
				else
				{
					const auto Prev = ExpressionExpectedType;
					ExpressionExpectedType = Cap.TypeName;
					const bool bOk = CompileExpression(Expr) && EmitValueCoercionForTarget(Emitter, Cap.TypeName, Expr, Expr.Location);
					ExpressionExpectedType = Prev;
					if (!bOk) return false;
					if (NeedsPassByValueCopy(Cap.TypeName) && !CanTransferCoercedValue(Expr, Cap.TypeName))
					{
						EmitValueCopy(Emitter, Cap.TypeName);
					}
				}
			}
		}
		Emitter.EmitMakeClosure(FunctionIndex, static_cast<std::uint8_t>(CompiledCaptures.size()));
		return true;
	}

	bool VeroScriptCompiler::CanGenericLambdaConvertToFunctionType(
	    const FLambdaExpr& Lambda,
	    const FScope::FGenericLambdaBinding* Binding,
	    const std::string& TargetFnType) const
	{
		std::vector<std::string> ExpectedParams;
		std::string ExpectedReturn;
		if (!Runtime::ParseFunctionType(TargetFnType, ExpectedParams, ExpectedReturn))
		{
			return false;
		}
		// G2: During overload resolution, check ONLY parameter deduction, constraints,
		// and explicit (non-deduced) return type; do NOT compile or deduce body return
		// type to break ties between e.g. `fn(int)->int` and `fn(int)->string`.
		const std::string DeclModule = Binding ? Binding->OwnerModulePath : CurrentModulePath;
		const std::string DeclNamespace = Binding ? Binding->OwnerNamespace : CurrentNamespacePrefix;
		const std::unordered_map<std::string, std::string> EnclosingSubst =
		    Binding ? Binding->EnclosingTypeSubst : ActiveTypeSubst;

		FFunctionDecl Signature;
		Signature.Name = "$generic_lambda";
		Signature.ModulePath = DeclModule;
		Signature.TemplateParameters = Lambda.TemplateParameters;
		Signature.TypeParams = Lambda.TypeParams;
		Signature.TypeParamDefaults = Lambda.TypeParamDefaults;
		Signature.Bounds = Lambda.Bounds;
		Signature.Location = Lambda.Location;
		for (const auto& P : Lambda.Parameters)
		{
			Signature.Parameters.push_back(CloneFunctionParameter(P));
		}

		std::vector<std::string> ConcreteTypes;
		if (!TryInferGenericFunctionTypeParams(Signature, ExpectedParams, {}, ConcreteTypes, &EnclosingSubst))
		{
			return false;
		}
		const auto ConstraintCheck = CheckDeclarationConstraints(
		    Lambda.TemplateParameters,
		    Lambda.TypeParams,
		    Lambda.Bounds,
		    Lambda.RequiresClause,
		    ConcreteTypes,
		    DeclModule,
		    DeclNamespace,
		    "lambda",
		    Lambda.Location,
		    Lambda.Location);
		if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
		{
			return false;
		}
		// If the lambda has a concrete explicit return type (not omitted, not decltype(auto), not decltype(expr)),
		// verify it matches ExpectedReturn.
		const bool bDecltypeAuto = Lambda.ReturnPlaceholder.Kind == EPlaceholderKind::DecltypeAuto ||
		    Lambda.ReturnType == "decltype(auto)";
		if (!Lambda.ReturnType.empty() && !bDecltypeAuto && Lambda.ReturnType.find("decltype(") == std::string::npos)
		{
			std::unordered_map<std::string, std::string> CombinedSubst = EnclosingSubst;
			const auto& TNames = TemplateParameterNames(Signature);
			for (std::size_t I = 0; I < TNames.size() && I < ConcreteTypes.size(); ++I)
			{
				CombinedSubst[TNames[I]] = ConcreteTypes[I];
			}
			const std::string Written = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(Lambda.ReturnType, CombinedSubst), DeclModule),
			    DeclModule);
			const std::string Expected = QualifyTypeName(
			    NormalizeTypeAlias(SubstituteTypeNameWith(ExpectedReturn, CombinedSubst), DeclModule),
			    DeclModule);
			if (Written != Expected && !IsSubtypeOf(Written, Expected))
			{
				return false;
			}
		}
		return true;
	}

	bool VeroScriptCompiler::CompileVariadicLambdaCall(
	    const std::vector<std::string>& ParamTypes,
	    const FScope::FVariadicLambdaInfo& VariadicInfo,
	    const std::vector<const FExpr*>& Arguments,
	    const std::function<bool()>& EmitCallee,
	    FEmitter& Emitter,
	    const FSourceLocation& Location)
	{
		if (Arguments.size() < VariadicInfo.FixedCount)
		{
			ReportError("too few arguments for variadic lambda call", Location);
			return false;
		}
		for (std::size_t I = 0; I < VariadicInfo.FixedCount; ++I)
		{
			if (!CompileOperatorArgument(Emitter, *Arguments[I], ParamTypes[I], Location))
			{
				return false;
			}
		}
		// V2: Direct variadic lambda call always packs elements into a dynamic array
		// and checks each argument against ElementType (never implicitly unpacking an array).
		Emitter.EmitU16Operand(EOpcode::NewDynamicArray, AddString(VariadicInfo.ArrayType));
		for (std::size_t I = VariadicInfo.FixedCount; I < Arguments.size(); ++I)
		{
			const FExpr& RawArg = *Arguments[I];
			if (RawArg.Kind == EExprKind::Ref)
			{
				ReportError("variadic arguments cannot be ref", RawArg.Location);
				return false;
			}
			const FExpr& Arg = UnwrapRefOperand(RawArg);
			std::string ArgType;
			if (TryResolveExprTypeName(Arg, ArgType))
			{
				const std::string ArgCanonical = CanonicalTypeNameForCoercion(QualifyTypeName(ArgType, CurrentModulePath));
				const std::string ElemCanonical = CanonicalTypeNameForCoercion(VariadicInfo.ElementType);
				if (ArgCanonical != ElemCanonical && ArgCanonical != "nullptr" &&
				    !IsSubtypeOf(ArgCanonical, ElemCanonical) &&
				    !CanAssignBetweenTypes(ElemCanonical, ArgCanonical, true))
				{
					ReportErrorId("diag.variadic_argument_type_mismatch_expected", Arg.Location,
					    {DisplayTypeName(VariadicInfo.ElementType)});
					return false;
				}
			}
			if (!ValidateDynamicArrayAssignment(VariadicInfo.ElementType, Arg, Location))
			{
				return false;
			}
			Emitter.Emit(EOpcode::Dup);
			const std::string PrevExpected = ExpressionExpectedType;
			ExpressionExpectedType = VariadicInfo.ElementType;
			const bool bCompiled = CompileExpression(Arg);
			const bool bCoerced = bCompiled && EmitValueCoercionForTarget(Emitter, VariadicInfo.ElementType, Arg, Location);
			ExpressionExpectedType = PrevExpected;
			if (!bCompiled || !bCoerced)
			{
				return false;
			}
			if (NeedsPassByValueCopy(VariadicInfo.ElementType) && !CanTransferCoercedValue(Arg, VariadicInfo.ElementType))
			{
				EmitValueCopy(Emitter, VariadicInfo.ElementType);
			}
			Emitter.EmitCallMethod(AddString("push"), 1);
			Emitter.Emit(EOpcode::Pop);
		}
		if (!EmitCallee())
		{
			return false;
		}
		Emitter.EmitCallIndirect(static_cast<std::uint8_t>(VariadicInfo.FixedCount + 1));
		return true;
	}

}
