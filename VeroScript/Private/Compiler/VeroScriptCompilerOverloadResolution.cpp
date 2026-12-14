// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerDeclarationLookup.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptCompilerTemplateBinding.h"
#include "VeroScriptCompilerVariantInternal.h"
#include "VeroScriptCompilerTemplateOrdering.h"

#include "VeroScriptAst.h"
#include "VeroScriptBuiltins.h"
#include "VeroScriptMemberAccess.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <tuple>
#include <unordered_set>

namespace VeroScript
{
	const FFunctionDecl* VeroScriptCompiler::SpecializeFunctionPackSignature(
	    const FFunctionDecl& Declaration,
	    const std::vector<std::string>& ConcreteTypes) const
	{
		if (!CompilerDetail::HasParameterPackInParams(Declaration.Parameters))
		{
			return &Declaration;
		}
		const std::string BaseLinkage =
		    GetSymbolLinkageName(Declaration.ModulePath, Declaration.bExported, Declaration.Name);
		std::unordered_map<std::string, std::string> SymbolicParams;
		const auto& ParamNames = TemplateParameterNames(Declaration);
		for (std::size_t I = 0; I < ParamNames.size(); ++I)
		{
			SymbolicParams.emplace(ParamNames[I], "@type_parameter_" + std::to_string(I));
		}
		const std::string Key = MangleGenericInstanceName(BaseLinkage, ConcreteTypes) +
		                        EncodeMethodParamSuffix(CanonicalParamTypeNames(Declaration.Parameters, Declaration.ModulePath, SymbolicParams));
		if (const auto Existing = FunctionPackSpecializations.find(Key);
		    Existing != FunctionPackSpecializations.end())
		{
			return Existing->second.Signature.get();
		}
		std::unordered_map<std::string, std::string> FunctionSubst;
		for (std::size_t I = 0; I < ParamNames.size() && I < ConcreteTypes.size(); ++I)
		{
			FunctionSubst.emplace(ParamNames[I], ConcreteTypes[I]);
		}
		std::vector<FFunctionParam> ExpandedParams;
		std::string PackErr;
		if (!CompilerDetail::ExpandFunctionParameterList(
		        Declaration.Parameters, FunctionSubst,
		        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
		        {
			        return SubstituteTypeNameWith(T, S);
		        },
		        ExpandedParams, FunctionSubst, PackErr))
		{
			return &Declaration;
		}
		FFunctionPackSpecialization Spec;
		Spec.Declaration = &Declaration;
		Spec.ConcreteTypes = ConcreteTypes;
		Spec.Signature = std::make_unique<FFunctionDecl>();
		auto& Closed = *Spec.Signature;
		Closed.Name = Declaration.Name;
		Closed.ModulePath = Declaration.ModulePath;
		Closed.bExported = Declaration.bExported;
		Closed.bDeleted = Declaration.bDeleted;
		Closed.bConstexpr = Declaration.bConstexpr;
		Closed.ReturnType = SubstituteTypeNameWith(Declaration.ReturnType, FunctionSubst);
		Closed.TypeParams = Declaration.TypeParams;
		Closed.TypeParamDefaults = Declaration.TypeParamDefaults;
		Closed.TemplateParameters = Declaration.TemplateParameters;
		Closed.Bounds = Declaration.Bounds;
		Closed.DeclMeta = Declaration.DeclMeta;
		Closed.Location = Declaration.Location;
		Closed.Parameters = std::move(ExpandedParams);
		const FFunctionDecl* Result = Spec.Signature.get();
		FunctionPackSpecializations.emplace(Key, std::move(Spec));
		FunctionPackSpecializationKeys.emplace(Result, Key);
		return Result;
	}

	const FFunctionDecl* VeroScriptCompiler::FindFunctionDeclForReference(
	    const std::string& Name,
	    const std::string& ReferenceModulePath) const
	{
		if (!ActiveProgram)
		{
			return nullptr;
		}

		const FFunctionDecl* SelectedFunction = nullptr;
		const std::vector<std::string> LookupNames =
		    BuildFreeFunctionLookupNames(Name, ReferenceModulePath);
		std::vector<std::size_t> MergedIndices;
		for (const auto Index : FindDeclarationCandidates(SourceFunctionNames, LookupNames, MergedIndices))
		{
			const auto& Function = ActiveProgram->Functions[Index];
			if (!CanAccessSymbol(Function.ModulePath, Function.bExported, ReferenceModulePath))
			{
				continue;
			}
			if (Function.ModulePath == ReferenceModulePath)
			{
				return &Function;
			}
			if (!SelectedFunction)
			{
				SelectedFunction = &Function;
			}
		}
		return SelectedFunction;
	}

	const FFunctionDecl* VeroScriptCompiler::FindGenericFreeFunctionDecl(
	    const std::string& Name,
	    const std::string& ReferenceModulePath,
	    const std::vector<std::string>& TypeArgs,
	    const std::vector<std::string>& ArgTypeNames,
	    bool* OutAmbiguous) const
	{
		if (OutAmbiguous)
		{
			*OutAmbiguous = false;
		}
		if (!ActiveProgram || Name.empty())
		{
			return nullptr;
		}
		std::vector<const FFunctionDecl*> Candidates;
		const std::vector<std::string> LookupNames =
		    BuildFreeFunctionLookupNames(Name, ReferenceModulePath);
		std::vector<std::size_t> MergedIndices;
		for (const auto Index : FindDeclarationCandidates(SourceFunctionNames, LookupNames, MergedIndices))
		{
			const auto& Function = ActiveProgram->Functions[Index];
			const bool bHasTemplatePack = !Function.TemplateParameters.IsEmpty() &&
			                              Function.TemplateParameters.HasOwnParameterPack();
			const bool bHasParamPack = CompilerDetail::HasParameterPackInParams(Function.Parameters);
			const bool bArityOk = bHasParamPack
			    ? ArgTypeNames.size() >= CompilerDetail::FixedParamCountIncludingPack(Function.Parameters)
			    : ParamsAcceptArgCount(Function.Parameters, ArgTypeNames.size());
			if ((!bHasTemplatePack && TypeArgs.size() > TemplateParameterNames(Function).size()) ||
			    TemplateParameterNames(Function).empty() || !bArityOk ||
			    !CanAccessSymbol(Function.ModulePath, Function.bExported, ReferenceModulePath))
			{
				continue;
			}
			Candidates.push_back(&Function);
		}
		const bool bHasLocal = std::any_of(
		    Candidates.begin(),
		    Candidates.end(),
		    [&](const FFunctionDecl* Function)
		{
			return Function->ModulePath == ReferenceModulePath;
		});
		if (bHasLocal)
		{
			Candidates.erase(
			    std::remove_if(
			        Candidates.begin(),
			        Candidates.end(),
			        [&](const FFunctionDecl* Function)
			{
				return Function->ModulePath != ReferenceModulePath;
			}),
			    Candidates.end());
		}
		struct FScoredCandidate
		{
			const FFunctionDecl* Function = nullptr;
			int Score = -1;
		};
		std::vector<FScoredCandidate> Scored;
		std::vector<FScoredCandidate> BoundRejected;
		for (const FFunctionDecl* const Function : Candidates)
		{
			std::vector<std::string> ConcreteTypes;
			if (!TryInferGenericFunctionTypeParams(
			        *Function, ArgTypeNames, TypeArgs, ConcreteTypes))
			{
				continue;
			}
			const auto ConstraintCheck = CheckDeclarationConstraints(
			    Function->TemplateParameters,
			    Function->TypeParams,
			    Function->Bounds,
			    Function->RequiresClause,
			    ConcreteTypes,
			    Function->ModulePath,
			    Function->Name.rfind('.') == std::string::npos ? std::string{} : Function->Name.substr(0, Function->Name.rfind('.')),
			    Function->Name,
			    Function->Location,
			    CurrentEmitLocation);
			if (ConstraintCheck.Status == EConstraintCheckStatus::HardError)
			{
				const_cast<VeroScriptCompiler*>(this)->ReportError(
				    ConstraintCheck.Reason,
				    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : CurrentEmitLocation);
				return nullptr;
			}
			const bool bBoundsSatisfied = ConstraintCheck.Status == EConstraintCheckStatus::Satisfied;
			// RET-04 SFINAE (T9): dependent trailing return substitution failure eliminates this candidate.
			if (bBoundsSatisfied && Function->bHasTrailingReturn &&
			    Function->ReturnType.find("decltype(") != std::string::npos)
			{
				std::unordered_map<std::string, std::string> ProbeSubst;
				const auto& ParamNames = TemplateParameterNames(*Function);
				for (std::size_t PIdx = 0; PIdx < ParamNames.size() && PIdx < ConcreteTypes.size(); ++PIdx)
				{
					ProbeSubst.emplace(ParamNames[PIdx], ConcreteTypes[PIdx]);
				}
				std::string ProbedRet;
				if (!ResolveFunctionReturnType(*Function, ProbeSubst, ProbedRet, false, &ConcreteTypes))
				{
					continue;
				}
			}
			const int Score = ScoreSpecializedGenericCall(
			    *Function, ArgTypeNames, ConcreteTypes);
			if (Score >= 0)
			{
				auto& Destination = bBoundsSatisfied
				    ? Scored
				    : BoundRejected;
				Destination.push_back(FScoredCandidate{
				    Function,
				    Score});
			}
		}
		// Constraints participate in viability. If every otherwise-compatible
		// candidate fails them, keep the best rejected declaration so the normal
		// instantiation path can report the precise failed `where` clause instead
		// of degrading to "unknown function".
		if (Scored.empty())
		{
			Scored = std::move(BoundRejected);
			if (Scored.empty())
			{
				return nullptr;
			}
		}
		CompilerDetail::DiscardBoxingFallbacks(Scored, [](const auto& C)
		{
			return C.Score;
		}, [&](const auto& C)
		{
			std::vector<std::string> Concrete;
			return TryInferGenericFunctionTypeParams(*C.Function, ArgTypeNames, TypeArgs, Concrete) && CompilerDetail::NeedsVariantBoxing(ArgTypeNames, SpecializedFreeFunctionParamTypes(*C.Function, Concrete));
		});

		const auto Original = Scored;
		Scored.erase(std::remove_if(Scored.begin(), Scored.end(), [&](const auto& Candidate)
		{
			std::vector<std::string> Concrete;
			TryInferGenericFunctionTypeParams(*Candidate.Function, ArgTypeNames, TypeArgs, Concrete);
			const auto Parameters = CompilerDetail::CallParameterTypes(ArgTypeNames, SpecializedFreeFunctionParamTypes(*Candidate.Function, Concrete),
			    [&](const auto& Argument, const auto& Parameter, int& Score)
			{
				return TryScoreArgParamTypes(Argument, Parameter, Score);
			},
			    [&](const auto& Element)
			{
				return MakeDynamicArrayTypeName(Element);
			});
			return std::any_of(Original.begin(), Original.end(), [&](const auto& Other)
			{
				if (Other.Function == Candidate.Function) return false;
				std::vector<std::string> OtherConcrete;
				TryInferGenericFunctionTypeParams(*Other.Function, ArgTypeNames, TypeArgs, OtherConcrete);
				const auto OtherParameters = CompilerDetail::CallParameterTypes(ArgTypeNames, SpecializedFreeFunctionParamTypes(*Other.Function, OtherConcrete),
				    [&](const auto& Argument, const auto& Parameter, int& Score)
				{
					return TryScoreArgParamTypes(Argument, Parameter, Score);
				},
				    [&](const auto& Element)
				{
					return MakeDynamicArrayTypeName(Element);
				});
				if (PreferOperatorReferenceOverload(ArgTypeNames, OtherParameters, Parameters)) return true;
				if (PreferOperatorReferenceOverload(ArgTypeNames, Parameters, OtherParameters)) return false;
				for (std::size_t Index = 0; Index < ArgTypeNames.size(); ++Index)
				{
					if (Index >= OtherParameters.size() || Index >= Parameters.size()) return false;
					int OtherScore = 0, Score = 0;
					if (!TryScoreArgParamTypes(ArgTypeNames[Index], OtherParameters[Index], OtherScore) || !TryScoreArgParamTypes(ArgTypeNames[Index], Parameters[Index], Score) || OtherScore != Score)
					{
						return false;
					}
				}
				const bool bOtherParamPack = CompilerDetail::HasParameterPackInParams(Other.Function->Parameters);
				const bool bCandParamPack = CompilerDetail::HasParameterPackInParams(Candidate.Function->Parameters);
				if (bOtherParamPack != bCandParamPack)
				{
					// Section 4.2: fixed parameters and homogeneous variadic beat open parameter pack.
					return !bOtherParamPack;
				}
				if (bOtherParamPack && bCandParamPack)
				{
					const std::size_t OtherFixed = CompilerDetail::FixedParamCountIncludingPack(Other.Function->Parameters);
					const std::size_t CandFixed = CompilerDetail::FixedParamCountIncludingPack(Candidate.Function->Parameters);
					if (OtherFixed != CandFixed)
					{
						return OtherFixed > CandFixed;
					}
					// Both have same fixed prefix count: compare pack element pattern specificity.
					return CompilerDetail::MoreSpecializedTemplatePattern(TemplateParameterNames(*Other.Function),
					    CompilerDetail::TemplateFunctionPatterns(*Other.Function), TemplateParameterNames(*Candidate.Function),
					    CompilerDetail::TemplateFunctionPatterns(*Candidate.Function),
					    [&](const auto& Pattern, const auto& Argument, const auto& Parameter, auto& Binding)
					{
						return TryMatchTypeParam(Pattern, Argument, Parameter, Binding);
					});
				}
				return CompilerDetail::MoreSpecializedTemplatePattern(TemplateParameterNames(*Other.Function),
				    CompilerDetail::TemplateFunctionPatterns(*Other.Function), TemplateParameterNames(*Candidate.Function),
				    CompilerDetail::TemplateFunctionPatterns(*Candidate.Function),
				    [&](const auto& Pattern, const auto& Argument, const auto& Parameter, auto& Binding)
				{
					return TryMatchTypeParam(Pattern, Argument, Parameter, Binding);
				});
			});
		}),
		    Scored.end());
		if (Scored.size() == 1)
		{
			return Scored.front().Function;
		}
		if (OutAmbiguous)
		{
			*OutAmbiguous = true;
		}
		return nullptr;
	}

	namespace
	{
		std::string FormatW4ArgType(std::string_view Raw)
		{
			bool bExplicitRef = false;
			bool bConstLvalue = false;
			if (Raw.rfind("explicit ref ", 0) == 0)
			{
				bExplicitRef = true;
				Raw.remove_prefix(13);
			}
			if (Raw.rfind("const lvalue ", 0) == 0)
			{
				bConstLvalue = true;
				Raw.remove_prefix(13);
			}
			else if (Raw.rfind("lvalue ", 0) == 0)
			{
				Raw.remove_prefix(7);
			}
			else if (Raw.rfind("rvalue ", 0) == 0)
			{
				Raw.remove_prefix(7);
			}
			std::string Out;
			if (bExplicitRef)
			{
				Out += "&";
			}
			if (bConstLvalue && Raw.rfind("const ", 0) != 0)
			{
				Out += "const ";
			}
			Out.append(Raw.data(), Raw.size());
			return Out;
		}

		struct FW4TiedCandidate
		{
			std::string Signature;
			std::vector<int> PerArgScores;
		};

		std::string BuildW4AmbiguitySummary(
		    std::vector<FW4TiedCandidate> Candidates,
		    bool& OutIndistinguishable)
		{
			std::sort(Candidates.begin(), Candidates.end(),
			    [](const FW4TiedCandidate& A, const FW4TiedCandidate& B)
			    {
				    return A.Signature < B.Signature;
			    });
			Candidates.erase(std::unique(Candidates.begin(), Candidates.end(),
			    [](const FW4TiedCandidate& A, const FW4TiedCandidate& B)
			    {
				    return A.Signature == B.Signature;
			    }),
			    Candidates.end());

			bool bAnyBetter = false;
			std::vector<std::vector<std::size_t>> BetterPositions(Candidates.size());
			for (std::size_t I = 0; I < Candidates.size(); ++I)
			{
				const std::size_t ArgCount = Candidates[I].PerArgScores.size();
				for (std::size_t K = 0; K < ArgCount; ++K)
				{
					bool bStrictlyBetterThanSome = false;
					for (std::size_t J = 0; J < Candidates.size(); ++J)
					{
						if (I == J || K >= Candidates[J].PerArgScores.size()) continue;
						if (Candidates[I].PerArgScores[K] > Candidates[J].PerArgScores[K])
						{
							bStrictlyBetterThanSome = true;
							break;
						}
					}
					if (bStrictlyBetterThanSome)
					{
						BetterPositions[I].push_back(K + 1);
						bAnyBetter = true;
					}
				}
			}

			OutIndistinguishable = !bAnyBetter;
			std::string Summary;
			for (std::size_t I = 0; I < Candidates.size(); ++I)
			{
				if (I > 0) Summary += "; ";
				Summary += Candidates[I].Signature;
				if (!BetterPositions[I].empty())
				{
					Summary += " [better at arg ";
					for (std::size_t P = 0; P < BetterPositions[I].size(); ++P)
					{
						if (P > 0) Summary += ", ";
						Summary += std::to_string(BetterPositions[I][P]);
					}
					Summary += "]";
				}
			}
			return Summary;
		}
	}

	bool VeroScriptCompiler::ResolveGenericFreeFunctionForCall(
	    const std::string& Name,
	    const std::vector<std::string>& TypeArgs,
	    const std::vector<std::string>& ArgTypeNames,
	    const FFunctionDecl*& OutFunction,
	    const FSourceLocation& Location,
	    const bool bExplicitTemplateArguments)
	{
		const auto ReportW4AmbiguityOrNoMatch = [&](const bool bGenericOnly, const bool bFallbackNoGeneric = false)
		{
			const std::vector<std::string> LookupNames =
			    BuildFreeFunctionLookupNames(Name, CurrentModulePath);
			std::vector<std::size_t> MergedIndices;
			const auto& Indices = FindDeclarationCandidates(
			    SourceFunctionNames, LookupNames, MergedIndices, &SourceOperatorAliases);

			auto FormatSig = [&](const FFunctionDecl& Fn, const std::vector<std::string>& Params) -> std::string
			{
				std::string Sig = Fn.Name + "(";
				for (std::size_t I = 0; I < Params.size(); ++I)
				{
					if (I > 0) Sig += ", ";
					Sig += DisplayTypeName(Params[I]);
				}
				Sig += ")";
				return Sig;
			};

			auto ScoreOneArg = [&](const std::string& ArgT, const std::string& ParamT) -> int
			{
				int Score = -1;
				if (!TryScoreArgParamTypes(ArgT, ParamT, Score))
				{
					return -1;
				}
				// Distinguish value vs ref tie-breakers per argument (Z2: f(int, int&) vs f(int&, int)).
				const bool bParamRef = ParamT.rfind("ref ", 0) == 0 || ParamT.rfind("const ref ", 0) == 0;
				const bool bArgExplicitRef = ArgT.rfind("explicit ref ", 0) == 0;
				int Adjusted = Score * 4;
				if (bArgExplicitRef && bParamRef) Adjusted += 2;
				else if (!bArgExplicitRef && !bParamRef) Adjusted += 1;
				return Adjusted;
			};

			std::vector<FW4TiedCandidate> Viable;
			std::vector<std::string> RejectionReasons;
			for (const auto Index : Indices)
			{
				const auto& Fn = ActiveProgram->Functions[Index];
				if (!CanAccessSymbol(Fn.ModulePath, Fn.bExported, CurrentModulePath))
				{
					continue;
				}
				const bool bIsGeneric = !TemplateParameterNames(Fn).empty();
				if (bGenericOnly && !bIsGeneric)
				{
					continue;
				}

				std::vector<std::string> ParamTypes;
				if (bIsGeneric)
				{
					std::vector<std::string> ConcreteTypes;
					if (!TryInferGenericFunctionTypeParams(Fn, ArgTypeNames, TypeArgs, ConcreteTypes))
					{
						RejectionReasons.push_back(
						    Fn.Name + "<...>(...): template argument deduction failed");
						continue;
					}
					const auto ConstraintCheck = CheckDeclarationConstraints(
					    Fn.TemplateParameters, Fn.TypeParams, Fn.Bounds, Fn.RequiresClause,
					    ConcreteTypes, Fn.ModulePath,
					    Fn.Name.rfind('.') == std::string::npos ? std::string{} : Fn.Name.substr(0, Fn.Name.rfind('.')),
					    Fn.Name, Fn.Location, CurrentEmitLocation);
					if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
					{
						std::string Reason = ConstraintCheck.Reason.empty()
						    ? "constraint not satisfied"
						    : ConstraintCheck.Reason;
						RejectionReasons.push_back(Fn.Name + "<...>(...): " + Reason);
						continue;
					}
					if (Fn.bHasTrailingReturn && Fn.ReturnType.find("decltype(") != std::string::npos)
					{
						std::unordered_map<std::string, std::string> ProbeSubst;
						const auto& ParamNames = TemplateParameterNames(Fn);
						for (std::size_t PIdx = 0; PIdx < ParamNames.size() && PIdx < ConcreteTypes.size(); ++PIdx)
						{
							ProbeSubst.emplace(ParamNames[PIdx], ConcreteTypes[PIdx]);
						}
						std::string ProbedRet;
						if (!ResolveFunctionReturnType(Fn, ProbeSubst, ProbedRet, false, &ConcreteTypes))
						{
							RejectionReasons.push_back(
							    Fn.Name + "<...>(...): trailing return substitution failed");
							continue;
						}
					}
					ParamTypes = SpecializedFreeFunctionParamTypes(Fn, ConcreteTypes);
				}
				else
				{
					if (!ParamsAcceptArgCount(Fn.Parameters, ArgTypeNames.size()))
					{
						const auto RawParams = CanonicalParamTypeNames(Fn.Parameters, Fn.ModulePath, {});
						RejectionReasons.push_back(
						    FormatSig(Fn, RawParams) + ": expected " +
						    std::to_string(Fn.Parameters.size()) + " argument(s), got " +
						    std::to_string(ArgTypeNames.size()));
						continue;
					}
					ParamTypes = CanonicalParamTypeNames(Fn.Parameters, Fn.ModulePath, {});
				}

				const std::size_t CompareCount = (std::min)(ArgTypeNames.size(), ParamTypes.size());
				std::vector<int> Scores;
				Scores.reserve(CompareCount);
				bool bFailed = false;
				std::size_t FailedPos = 0;
				for (std::size_t K = 0; K < CompareCount; ++K)
				{
					const int S = ScoreOneArg(ArgTypeNames[K], ParamTypes[K]);
					if (S < 0)
					{
						bFailed = true;
						FailedPos = K;
						break;
					}
					Scores.push_back(S);
				}
				if (bFailed)
				{
					RejectionReasons.push_back(
					    FormatSig(Fn, ParamTypes) + ": arg #" + std::to_string(FailedPos + 1) +
					    " expected '" + DisplayTypeName(ParamTypes[FailedPos]) + "', got '" +
					    FormatW4ArgType(DisplayTypeName(ArgTypeNames[FailedPos])) + "'");
				}
				else
				{
					Viable.push_back({FormatSig(Fn, ParamTypes), std::move(Scores)});
				}
			}

			if (Viable.size() >= 2)
			{
				bool bIndistinguishable = false;
				const std::string Summary = BuildW4AmbiguitySummary(std::move(Viable), bIndistinguishable);
				ReportErrorId(
				    bIndistinguishable ? "diag.ambiguous_call_to_indistinguishable" : "diag.ambiguous_call_to_details",
				    Location,
				    {Name, Summary});
				return;
			}
			if (!RejectionReasons.empty())
			{
				std::sort(RejectionReasons.begin(), RejectionReasons.end());
				RejectionReasons.erase(std::unique(RejectionReasons.begin(), RejectionReasons.end()), RejectionReasons.end());
				std::string Summary;
				const std::size_t Limit = (std::min)(RejectionReasons.size(), static_cast<std::size_t>(4));
				for (std::size_t I = 0; I < Limit; ++I)
				{
					if (I > 0) Summary += "; ";
					Summary += RejectionReasons[I];
				}
				ReportErrorId("diag.no_matching_overload_details", Location, {Name, Summary});
				return;
			}
			if (bFallbackNoGeneric)
			{
				const std::string TypeArgCount = std::to_string(TypeArgs.size());
				ReportErrorId("diag.no_generic_function", Location, {Name, TypeArgCount});
				return;
			}
			ReportErrorId(bGenericOnly ? "diag.ambiguous_generic_function_call" : "diag.ambiguous_call_to", Location, {Name});
		};

		OutFunction = nullptr;
		if (!ActiveProgram)
		{
			return false;
		}
		if (TypeArgs.empty() && !bExplicitTemplateArguments)
		{
			bool bConcreteAmbiguous = false;
			const auto* Concrete = SelectFreeFunctionOverload(Name, ArgTypeNames, &bConcreteAmbiguous, false);
			if (bConcreteAmbiguous)
			{
				ReportW4AmbiguityOrNoMatch(false);
				return false;
			}
			if (Concrete && !CompilerDetail::NeedsVariantBoxing(ArgTypeNames, CanonicalParamTypeNames(Concrete->Parameters, Concrete->ModulePath, {})))
			{
				// H4: Non-generic overload wins over a template ONLY when conversion quality
				// is equal or better; if a generic overload is a strictly better conversion
				// (e.g., `f(2.5)` matching `f(auto)` exactly vs `f(int)` narrowing), prefer the generic.
				std::vector<std::string> ProbeConcreteTypes;
				bool bProbeAmbiguous = false;
				const auto* ProbeGeneric = SelectGenericFreeFunctionOverload(
				    Name, ArgTypeNames, ProbeConcreteTypes, &bProbeAmbiguous, false);
				if (!ProbeGeneric)
				{
					return false;
				}
				const auto ConcreteParams = CanonicalParamTypeNames(Concrete->Parameters, Concrete->ModulePath, {});
				const auto GenericParams = SpecializedFreeFunctionParamTypes(*ProbeGeneric, ProbeConcreteTypes);
				if (!PreferOperatorReferenceOverload(ArgTypeNames, GenericParams, ConcreteParams))
				{
					return false;
				}
			}
		}
		if (!TypeArgs.empty() || bExplicitTemplateArguments)
		{
			bool bAmbiguous = false;
			OutFunction = FindGenericFreeFunctionDecl(
			    Name,
			    CurrentModulePath,
			    TypeArgs,
			    ArgTypeNames,
			    &bAmbiguous);
			if (!OutFunction)
			{
				if (bAmbiguous)
				{
					ReportW4AmbiguityOrNoMatch(true, false);
					return false;
				}
				ReportW4AmbiguityOrNoMatch(true, true);
				return false;
			}
			if (CompilerDetail::HasParameterPackInParams(OutFunction->Parameters))
			{
				std::vector<std::string> ConcreteTypes;
				if (TryInferGenericFunctionTypeParams(*OutFunction, ArgTypeNames, TypeArgs, ConcreteTypes))
				{
					OutFunction = SpecializeFunctionPackSignature(*OutFunction, ConcreteTypes);
				}
			}
			return true;
		}

		std::vector<std::string> ConcreteTypes;
		bool bAmbiguous = false;
		OutFunction = SelectGenericFreeFunctionOverload(
		    Name, ArgTypeNames, ConcreteTypes, &bAmbiguous, true);
		if (OutFunction)
		{
			if (CompilerDetail::HasParameterPackInParams(OutFunction->Parameters))
			{
				OutFunction = SpecializeFunctionPackSignature(*OutFunction, ConcreteTypes);
			}
			return true;
		}
		if (bAmbiguous)
		{
			ReportW4AmbiguityOrNoMatch(true);
		}
		return false;
	}

	bool VeroScriptCompiler::ResolveFunctionForCall(
	    const std::string& Name,
	    const std::vector<std::string>& ArgTypeNames,
	    const FFunctionDecl*& OutFunction,
	    const FSourceLocation& Location)
	{
		OutFunction = nullptr;
		bool bAmbiguous = false;
		OutFunction = SelectFreeFunctionOverload(Name, ArgTypeNames, &bAmbiguous);
		if (bAmbiguous)
		{
			// Delegate to detailed W4 ambiguity/no-match reporter by forcing the
			// type-mismatch/ambiguity path in ResolveGenericFreeFunctionForCall.
			const std::vector<std::string> LookupNames =
			    BuildFreeFunctionLookupNames(Name, CurrentModulePath);
			std::vector<std::size_t> MergedIndices;
			const auto& Indices = FindDeclarationCandidates(
			    SourceFunctionNames, LookupNames, MergedIndices, &SourceOperatorAliases);

			auto FormatSig = [&](const FFunctionDecl& Fn, const std::vector<std::string>& Params) -> std::string
			{
				std::string Sig = Fn.Name + "(";
				for (std::size_t I = 0; I < Params.size(); ++I)
				{
					if (I > 0) Sig += ", ";
					Sig += DisplayTypeName(Params[I]);
				}
				Sig += ")";
				return Sig;
			};

			std::vector<FW4TiedCandidate> Viable;
			std::vector<std::string> RejectionReasons;
			for (const auto Index : Indices)
			{
				const auto& Fn = ActiveProgram->Functions[Index];
				if (!TemplateParameterNames(Fn).empty() ||
				    !CanAccessSymbol(Fn.ModulePath, Fn.bExported, CurrentModulePath) ||
				    !ParamsAcceptArgCount(Fn.Parameters, ArgTypeNames.size()))
				{
					continue;
				}
				const auto ParamTypes = CanonicalParamTypeNames(Fn.Parameters, Fn.ModulePath, {});
				const std::size_t CompareCount = (std::min)(ArgTypeNames.size(), ParamTypes.size());
				std::vector<int> Scores;
				Scores.reserve(CompareCount);
				bool bFailed = false;
				std::size_t FailedPos = 0;
				for (std::size_t K = 0; K < CompareCount; ++K)
				{
					int S = -1;
					if (!TryScoreArgParamTypes(ArgTypeNames[K], ParamTypes[K], S))
					{
						bFailed = true;
						FailedPos = K;
						break;
					}
					const bool bParamRef = ParamTypes[K].rfind("ref ", 0) == 0 || ParamTypes[K].rfind("const ref ", 0) == 0;
					const bool bArgExplicitRef = ArgTypeNames[K].rfind("explicit ref ", 0) == 0;
					int Adjusted = S * 4;
					if (bArgExplicitRef && bParamRef) Adjusted += 2;
					else if (!bArgExplicitRef && !bParamRef) Adjusted += 1;
					Scores.push_back(Adjusted);
				}
				if (bFailed)
				{
					RejectionReasons.push_back(
					    FormatSig(Fn, ParamTypes) + ": arg #" + std::to_string(FailedPos + 1) +
					    " expected '" + DisplayTypeName(ParamTypes[FailedPos]) + "', got '" +
					    FormatW4ArgType(DisplayTypeName(ArgTypeNames[FailedPos])) + "'");
				}
				else
				{
					Viable.push_back({FormatSig(Fn, ParamTypes), std::move(Scores)});
				}
			}

			if (Viable.size() >= 2)
			{
				bool bIndistinguishable = false;
				const std::string Summary = BuildW4AmbiguitySummary(std::move(Viable), bIndistinguishable);
				ReportErrorId(
				    bIndistinguishable ? "diag.ambiguous_call_to_indistinguishable" : "diag.ambiguous_call_to_details",
				    Location,
				    {Name, Summary});
				return false;
			}
			if (!RejectionReasons.empty())
			{
				std::sort(RejectionReasons.begin(), RejectionReasons.end());
				RejectionReasons.erase(std::unique(RejectionReasons.begin(), RejectionReasons.end()), RejectionReasons.end());
				std::string Summary;
				const std::size_t Limit = (std::min)(RejectionReasons.size(), static_cast<std::size_t>(4));
				for (std::size_t I = 0; I < Limit; ++I)
				{
					if (I > 0) Summary += "; ";
					Summary += RejectionReasons[I];
				}
				ReportErrorId("diag.no_matching_overload_details", Location, {Name, Summary});
				return false;
			}
			ReportErrorId("diag.ambiguous_call_to", Location, {Name});
			return false;
		}
		if (OutFunction && OutFunction->bDeleted)
		{
			ReportErrorId("diag.use_of_deleted_declaration", Location, {Name});
			OutFunction = nullptr;
			return false;
		}
		return OutFunction != nullptr;
	}

	const FFunctionDecl* VeroScriptCompiler::SelectFreeFunctionOverload(
	    const std::string& Name,
	    const std::vector<std::string>& ArgTypeNames,
	    bool* OutAmbiguous,
	    const bool bAllowTypeMismatchCandidate) const
	{
		if (OutAmbiguous)
		{
			*OutAmbiguous = false;
		}
		if (!ActiveProgram)
		{
			return nullptr;
		}
		const std::size_t ArgCount = ArgTypeNames.size();
		const std::vector<std::string> LookupNames =
		    BuildFreeFunctionLookupNames(Name, CurrentModulePath);
		std::vector<std::size_t> MergedIndices;
		const auto& Indices = FindDeclarationCandidates(
		    SourceFunctionNames, LookupNames, MergedIndices, &SourceOperatorAliases);
		const auto ScoreCandidate =
		    [&](const FFunctionDecl& Function, bool& Boxing) -> int
		{
			if (!TemplateParameterNames(Function).empty() || !ParamsAcceptArgCount(Function.Parameters, ArgCount) || !CanAccessSymbol(Function.ModulePath, Function.bExported, CurrentModulePath))
			{
				return -1;
			}
			const std::vector<std::string> ParamTypes =
			    CanonicalParamTypeNames(Function.Parameters, Function.ModulePath, {});
			Boxing = CompilerDetail::NeedsVariantBoxing(ArgTypeNames, ParamTypes);
			const bool bVariadic = IsVariadicParamList(Function.Parameters);
			const std::size_t FixedCount = FixedParamCount(Function.Parameters);
			int Score = 0;
			bool bAnyTypedArg = false;
			bool bTypeMismatch = false;
			const auto ScorePair =
			    [&](const std::string& ArgTypeName, const std::string& ParamCanonical)
			{
				if (ArgTypeName.empty())
				{
					return;
				}
				bAnyTypedArg = true;
				int Contribution = 0;
				if (!TryScoreArgParamTypes(ArgTypeName, ParamCanonical, Contribution))
				{
					bTypeMismatch = true;
					return;
				}
				Score += Contribution;
			};
			const std::size_t FixedCompare = (std::min)(ArgCount, FixedCount);
			for (std::size_t Index = 0; Index < FixedCompare; ++Index)
			{
				ScorePair(ArgTypeNames[Index], ParamTypes[Index]);
			}
			if (bVariadic && ArgCount > FixedCount)
			{
				std::string ElementType = Function.Parameters.back().TypeName;
				ElementType = CanonicalTypeNameForCoercion(
				    QualifyTypeName(
				        NormalizeTypeAlias(ElementType, Function.ModulePath),
				        Function.ModulePath));
				const std::string ArrayType = MakeDynamicArrayTypeName(ElementType);
				if (ArgCount == FixedCount + 1)
				{
					const std::string& RestArg = ArgTypeNames[FixedCount];
					if (!RestArg.empty())
					{
						bAnyTypedArg = true;
						int Contribution = 0;
						if (TryScoreArgParamTypes(RestArg, ArrayType, Contribution) || TryScoreArgParamTypes(RestArg, ElementType, Contribution))
						{
							// Preserve historic strength: pack rest accepts element or array.
							Score += 2;
						}
						else
						{
							bTypeMismatch = true;
						}
					}
				}
				else
				{
					for (std::size_t Index = FixedCount; Index < ArgCount; ++Index)
					{
						ScorePair(ArgTypeNames[Index], ElementType);
					}
				}
			}
			if (bTypeMismatch)
			{
				return -2;
			}
			if (!bAnyTypedArg)
			{
				return 0;
			}
			return Score;
		};

		struct FScoredCandidate
		{
			int first;
			const FFunctionDecl* second;
			bool Boxing;
			FScoredCandidate(int Score, const FFunctionDecl* Function, bool NeedsBoxing) : first(Score), second(Function), Boxing(NeedsBoxing)
			{
			}
		};
		std::vector<FScoredCandidate> Scored;
		for (const auto Index : Indices)
		{
			const auto& Function = ActiveProgram->Functions[Index];
			bool Boxing = false;
			const int Score = ScoreCandidate(Function, Boxing);
			if (Score >= 0 || Score == -2)
			{
				Scored.emplace_back(Score, &Function, Boxing);
			}
		}
		if (Scored.empty())
		{
			return nullptr;
		}
		CompilerDetail::DiscardBoxingFallbacks(Scored, [](const auto& C)
		{
			return C.first;
		}, [&](const auto& C)
		{
			return C.Boxing;
		});
		struct FUnifiedCandidate
		{
			const FFunctionDecl* Function;
			std::vector<std::string> Arguments, Parameters;
			int Score;
			bool Generic;
		};
		std::vector<FUnifiedCandidate> Unified;
		for (const auto& Candidate : Scored)
		{
			if (Candidate.first >= 0)
			{
				Unified.push_back({Candidate.second, {}, CanonicalParamTypeNames(Candidate.second->Parameters, Candidate.second->ModulePath, {}), Candidate.first, false});
			}
		}
		for (const auto Index : Indices)
		{
			const auto& Function = ActiveProgram->Functions[Index];
			if (TemplateParameterNames(Function).empty() || !CanAccessSymbol(Function.ModulePath, Function.bExported, CurrentModulePath))
			{
				continue;
			}
			std::vector<std::string> Arguments;
			if (!TryInferGenericFunctionTypeParams(Function, ArgTypeNames, Arguments))
			{
				continue;
			}
			const auto ConstraintCheck = CheckDeclarationConstraints(
			    Function.TemplateParameters,
			    Function.TypeParams,
			    Function.Bounds,
			    Function.RequiresClause,
			    Arguments,
			    Function.ModulePath,
			    Function.Name.rfind('.') == std::string::npos ? std::string{} : Function.Name.substr(0, Function.Name.rfind('.')),
			    Function.Name,
			    Function.Location,
			    CurrentEmitLocation);
			if (ConstraintCheck.Status == EConstraintCheckStatus::HardError)
			{
				const_cast<VeroScriptCompiler*>(this)->ReportError(
				    ConstraintCheck.Reason,
				    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : CurrentEmitLocation);
				return nullptr;
			}
			if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
			{
				continue;
			}
			// RET-04 SFINAE (T9): dependent trailing return substitution failure eliminates this candidate.
			if (Function.bHasTrailingReturn &&
			    Function.ReturnType.find("decltype(") != std::string::npos)
			{
				std::unordered_map<std::string, std::string> ProbeSubst;
				const auto& ParamNames = TemplateParameterNames(Function);
				for (std::size_t PIdx = 0; PIdx < ParamNames.size() && PIdx < Arguments.size(); ++PIdx)
				{
					ProbeSubst.emplace(ParamNames[PIdx], Arguments[PIdx]);
				}
				std::string ProbedRet;
				if (!ResolveFunctionReturnType(Function, ProbeSubst, ProbedRet, false, &Arguments))
				{
					continue;
				}
			}
			const int Score = ScoreSpecializedGenericCall(Function, ArgTypeNames, Arguments);
			if (Score >= 0)
			{
				auto Parameters = SpecializedFreeFunctionParamTypes(Function, Arguments);
				Unified.push_back({&Function, std::move(Arguments), std::move(Parameters), Score, true});
			}
		}
		if (!Unified.empty())
		{
			CompilerDetail::DiscardBoxingFallbacks(Unified, [](const auto& Candidate)
			{
				return Candidate.Score;
			}, [&](const auto& Candidate)
			{
				return CompilerDetail::NeedsVariantBoxing(ArgTypeNames, Candidate.Parameters);
			});
			for (auto& Candidate : Unified)
			{
				Candidate.Parameters = CompilerDetail::CallParameterTypes(ArgTypeNames, std::move(Candidate.Parameters),
				    [&](const auto& Argument, const auto& Parameter, int& Score)
				{
					return TryScoreArgParamTypes(Argument, Parameter, Score);
				},
				    [&](const auto& Element)
				{
					return MakeDynamicArrayTypeName(Element);
				});
			}
			const auto Original = Unified;
			Unified.erase(std::remove_if(Unified.begin(), Unified.end(), [&](const auto& Candidate)
			{
				return std::any_of(Original.begin(), Original.end(), [&](const auto& Other)
				{
					if (Other.Function == Candidate.Function) return false;
					if (PreferOperatorReferenceOverload(ArgTypeNames, Other.Parameters, Candidate.Parameters)) return true;
					if (PreferOperatorReferenceOverload(ArgTypeNames, Candidate.Parameters, Other.Parameters)) return false;
					for (std::size_t Index = 0; Index < ArgTypeNames.size(); ++Index)
					{
						if (Index >= Candidate.Parameters.size() || Index >= Other.Parameters.size()) return false;
						int Left = 0, Right = 0;
						if (!TryScoreArgParamTypes(ArgTypeNames[Index], Other.Parameters[Index], Left) || !TryScoreArgParamTypes(ArgTypeNames[Index], Candidate.Parameters[Index], Right) || Left != Right)
						{
							return false;
						}
					}
					if (Other.Generic != Candidate.Generic) return !Other.Generic;
					if (Other.Generic)
					{
						const bool bOtherParamPack = CompilerDetail::HasParameterPackInParams(Other.Function->Parameters);
						const bool bCandParamPack = CompilerDetail::HasParameterPackInParams(Candidate.Function->Parameters);
						if (bOtherParamPack != bCandParamPack)
						{
							return !bOtherParamPack;
						}
						if (bOtherParamPack && bCandParamPack)
						{
							const std::size_t OtherFixed = CompilerDetail::FixedParamCountIncludingPack(Other.Function->Parameters);
							const std::size_t CandFixed = CompilerDetail::FixedParamCountIncludingPack(Candidate.Function->Parameters);
							if (OtherFixed != CandFixed)
							{
								return OtherFixed > CandFixed;
							}
						}
						return CompilerDetail::MoreSpecializedTemplatePattern(TemplateParameterNames(*Other.Function), CompilerDetail::TemplateFunctionPatterns(*Other.Function), TemplateParameterNames(*Candidate.Function), CompilerDetail::TemplateFunctionPatterns(*Candidate.Function), [&](const auto& Pattern, const auto& Argument, const auto& Parameter, auto& Binding)
						{
							return TryMatchTypeParam(Pattern, Argument, Parameter, Binding);
						});
					}
					return false;
				});
			}),
			    Unified.end());
			if (Unified.size() != 1)
			{
				if (OutAmbiguous)
				{
					*OutAmbiguous = true;
				}
				return nullptr;
			}
			return Unified.front().Generic ? nullptr : Unified.front().Function;
		}
		int Best = std::numeric_limits<int>::min();
		for (const auto& Entry : Scored)
		{
			Best = std::max(Best, Entry.first);
		}
		if (bAllowTypeMismatchCandidate && Best == -2)
		{
			std::vector<const FFunctionDecl*> Weak;
			for (const auto& Entry : Scored)
			{
				if (Entry.first == -2)
				{
					Weak.push_back(Entry.second);
				}
			}
			if (Weak.size() == 1)
			{
				return Weak[0];
			}
			// Multiple arity-matched but type-mismatched overloads (e.g. nullptr to A|B).
			if (OutAmbiguous)
			{
				*OutAmbiguous = true;
			}
			return nullptr;
		}
		return nullptr;
	}

	bool VeroScriptCompiler::TryInferGenericFunctionTypeParams(
	    const FFunctionDecl& Function,
	    const std::vector<std::string>& ArgTypeNames,
	    std::vector<std::string>& OutConcreteTypes) const
	{
		return TryInferGenericFunctionTypeParams(
		    Function, ArgTypeNames, {}, OutConcreteTypes);
	}

	bool VeroScriptCompiler::TryInferGenericFunctionTypeParams(
	    const FFunctionDecl& Function,
	    const std::vector<std::string>& ArgTypeNames,
	    const std::vector<std::string>& ExplicitTypeArgs,
	    std::vector<std::string>& OutConcreteTypes,
	    const std::unordered_map<std::string, std::string>* EnclosingBindings) const
	{
		OutConcreteTypes.clear();
		if (const auto PackSpecIt = FunctionPackSpecializationKeys.find(&Function);
		    PackSpecIt != FunctionPackSpecializationKeys.end())
		{
			OutConcreteTypes = FunctionPackSpecializations.at(PackSpecIt->second).ConcreteTypes;
			return true;
		}
		const auto& ParamNames = TemplateParameterNames(Function);
		const bool bHasTemplatePack = !Function.TemplateParameters.IsEmpty() &&
		                              Function.TemplateParameters.HasOwnParameterPack();
		const bool bHasParamPack = CompilerDetail::HasParameterPackInParams(Function.Parameters);
		const bool bArityOk = bHasParamPack
		    ? ArgTypeNames.size() >= CompilerDetail::FixedParamCountIncludingPack(Function.Parameters)
		    : ParamsAcceptArgCount(Function.Parameters, ArgTypeNames.size());
		if (ParamNames.empty() || (!bHasTemplatePack && ExplicitTypeArgs.size() > ParamNames.size()) || !bArityOk)
		{
			return false;
		}
		OutConcreteTypes.resize(ParamNames.size());
		std::vector<std::pair<std::size_t, std::string>> AdditionalValues;
		const std::size_t PackParamIndex = bHasTemplatePack ? ParamNames.size() - 1 : ParamNames.size();
		std::vector<std::string> ExplicitPackArgs;
		for (std::size_t Index = 0; Index < ExplicitTypeArgs.size(); ++Index)
		{
			if (bHasTemplatePack && Index >= PackParamIndex)
			{
				const bool bValuePack = Function.TemplateParameters.GetParameters()[PackParamIndex].Kind == ETemplateParameterKind::Value;
				if (bValuePack)
				{
					ExplicitPackArgs.push_back(ExplicitTypeArgs[Index]);
				}
				else
				{
					std::string Qualified = QualifyTypeName(SubstituteTypeName(ExplicitTypeArgs[Index]), CurrentModulePath);
					if (Qualified.empty())
					{
						return false;
					}
					ExplicitPackArgs.push_back(std::move(Qualified));
				}
				continue;
			}
			const bool Value = !Function.TemplateParameters.IsEmpty() && Function.TemplateParameters.GetParameters()[Index].Kind == ETemplateParameterKind::Value;
			OutConcreteTypes[Index] = Value ? ExplicitTypeArgs[Index]
			                                : QualifyTypeName(SubstituteTypeName(ExplicitTypeArgs[Index]), CurrentModulePath);
			if (!Value && Function.TemplateParameters.IsEmpty())
			{
				OutConcreteTypes[Index] = CanonicalTypeNameForCoercion(OutConcreteTypes[Index]);
			}
			if (OutConcreteTypes[Index].empty())
			{
				return false;
			}
		}
		const bool bVariadic = IsVariadicParamList(Function.Parameters);
		const std::size_t FixedCount = bHasParamPack
		    ? CompilerDetail::FixedParamCountIncludingPack(Function.Parameters)
		    : FixedParamCount(Function.Parameters);
		const auto StripRefPrefix = [](const std::string& TypeName) -> std::string
		{
			if (TypeName.rfind("const lvalue ", 0) == 0) return TypeName.substr(13);
			if (TypeName.rfind("lvalue ", 0) == 0 || TypeName.rfind("rvalue ", 0) == 0)
			{
				return TypeName.substr(7);
			}
			if (TypeName.rfind("const ref ", 0) == 0)
			{
				return TypeName.substr(10);
			}
			if (TypeName.rfind("ref ", 0) == 0)
			{
				return TypeName.substr(4);
			}
			return TypeName;
		};
		std::vector<std::string> DeducedPackArgs;
		if (bHasTemplatePack)
		{
			const auto& PackRecord = Function.TemplateParameters.GetParameters()[PackParamIndex];
			if (bHasParamPack && PackRecord.Kind == ETemplateParameterKind::Type)
			{
				const std::size_t PackArgCount = ArgTypeNames.size() - FixedCount;
				// Explicit pack prefix binds the first ExplicitPackArgs.size() pack elements;
				// missing function arguments for explicitly bound pack elements must fail (e.g. `count<int>()`).
				if (PackArgCount < ExplicitPackArgs.size())
				{
					return false;
				}
				DeducedPackArgs = ExplicitPackArgs;
				const std::string RawPackPattern = StripRefPrefix(Function.Parameters.back().TypeName);
				std::string PackPattern;
				{
					std::unordered_map<std::string, std::string> IdentityBindings = ActiveTypeSubst;
					for (const std::string& ParamName : ParamNames)
					{
						IdentityBindings[ParamName] = ParamName;
					}
					CompilerDetail::FTemplateBindingScope Scope(
					    const_cast<VeroScriptCompiler*>(this)->ActiveTypeSubst, IdentityBindings);
					PackPattern = ExpandUserTypeAlias(
					    RawPackPattern, Function.ModulePath.empty() ? CurrentModulePath : Function.ModulePath);
					PackPattern.assign(Runtime::StripTrailingConstQualifier(PackPattern));
				}
				for (std::size_t PackElemIdx = ExplicitPackArgs.size(); PackElemIdx < PackArgCount; ++PackElemIdx)
				{
					const std::string& ArgTypeName = ArgTypeNames[FixedCount + PackElemIdx];
					if (ArgTypeName.empty())
					{
						return false;
					}
					const std::string ArgType = CanonicalTypeNameForCoercion(StripRefPrefix(ArgTypeName));
					std::string Candidate;
					if (!TryMatchTypeParam(PackPattern, ArgType, PackRecord.Name, Candidate))
					{
						return false;
					}
					Candidate = CanonicalTypeNameForCoercion(Candidate);
					if (Candidate.empty())
					{
						return false;
					}
					DeducedPackArgs.push_back(std::move(Candidate));
				}
				OutConcreteTypes[PackParamIndex] = CompilerDetail::EncodePackBinding(DeducedPackArgs);
			}
			else
			{
				OutConcreteTypes[PackParamIndex] = CompilerDetail::EncodePackBinding(ExplicitPackArgs);
			}
		}
		const std::size_t FixedArgLimit = bHasParamPack ? FixedCount : ArgTypeNames.size();
		for (std::size_t ArgumentIndex = 0; ArgumentIndex < FixedArgLimit; ++ArgumentIndex)
		{
			const std::string& ArgTypeName = ArgTypeNames[ArgumentIndex];
			if (ArgTypeName.empty())
			{
				return false;
			}
			const bool bVariadicArgument = bVariadic && ArgumentIndex >= FixedCount;
			if (!bVariadicArgument && ArgumentIndex >= Function.Parameters.size())
			{
				return false;
			}
			const std::string RawParamPattern = StripRefPrefix(
			    EffectiveParamTypeName(
			        bVariadicArgument
			            ? Function.Parameters.back()
			            : Function.Parameters[ArgumentIndex]));
			std::string ParamPattern;
			{
				std::unordered_map<std::string, std::string> IdentityBindings = ActiveTypeSubst;
				for (const std::string& ParamName : ParamNames)
				{
					IdentityBindings[ParamName] = ParamName;
				}
				CompilerDetail::FTemplateBindingScope Scope(
				    const_cast<VeroScriptCompiler*>(this)->ActiveTypeSubst, IdentityBindings);
				ParamPattern = ExpandUserTypeAlias(
				    RawParamPattern, Function.ModulePath.empty() ? CurrentModulePath : Function.ModulePath);
				ParamPattern.assign(Runtime::StripTrailingConstQualifier(ParamPattern));
			}
			const std::string ArgType = CanonicalTypeNameForCoercion(
			    StripRefPrefix(ArgTypeName));
			for (std::size_t TypeIndex = 0; TypeIndex < PackParamIndex; ++TypeIndex)
			{
				if (TypeIndex < ExplicitTypeArgs.size())
				{
					continue;
				}
				std::string Candidate;
				bool bMatched = false;
				if (bVariadicArgument && ArgTypeNames.size() == FixedCount + 1)
				{
					bMatched = TryMatchTypeParam(
					    MakeDynamicArrayTypeName(ParamPattern),
					    ArgType,
					    ParamNames[TypeIndex],
					    Candidate);
				}
				if (!bMatched)
				{
					bMatched = TryMatchTypeParam(
					    ParamPattern,
					    ArgType,
					    ParamNames[TypeIndex],
					    Candidate);
				}
				if (!bMatched)
				{
					continue;
				}
				Candidate = CanonicalTypeNameForCoercion(Candidate);
				if (OutConcreteTypes[TypeIndex].empty())
				{
					OutConcreteTypes[TypeIndex] = std::move(Candidate);
				}
				else if (OutConcreteTypes[TypeIndex] != Candidate)
				{
					if (Function.TemplateParameters.IsEmpty() || Function.TemplateParameters.GetParameters()[TypeIndex].Kind != ETemplateParameterKind::Value)
					{
						return false;
					}
					AdditionalValues.emplace_back(TypeIndex, std::move(Candidate));
				}
			}
		}
		if (!Function.TemplateParameters.IsEmpty())
		{
			if (!CompleteTemplateArguments(Function.TemplateParameters, Function.ModulePath,
			        OutConcreteTypes, Function.Location, false, EnclosingBindings, true))
			{
				return false;
			}
			for (const auto& Candidate : AdditionalValues)
			{
				FTemplateArgument Expected;
				if (!DecodeTemplateArgument(std::string_view(OutConcreteTypes[Candidate.first]).substr(7), Expected)) return false;
				auto Value = EvaluateTemplateSource(Candidate.second, CurrentModulePath, ActiveTypeSubst, Function.Location);
				if (!Value.Succeeded()) return false;
				Value = ConvertTemplateConstant(Value.Value, Expected.Value.Type);
				if (!Value.Succeeded() || Value.Value.Bits != Expected.Value.Bits) return false;
			}
			return true;
		}
		if (!TemplateParameterDefaults(Function).empty() && TemplateParameterDefaults(Function).size() != TemplateParameterNames(Function).size())
		{
			return false;
		}
		std::unordered_map<std::string, std::string> Subst;
		Subst.reserve(TemplateParameterNames(Function).size());
		for (std::size_t Index = 0; Index < TemplateParameterNames(Function).size(); ++Index)
		{
			std::string& ConcreteType = OutConcreteTypes[Index];
			if (ConcreteType.empty())
			{
				const std::string DefaultType =
				    Index < TemplateParameterDefaults(Function).size()
				    ? TemplateParameterDefaults(Function)[Index]
				    : std::string{};
				if (DefaultType.empty())
				{
					return false;
				}
				ConcreteType = CanonicalTypeNameForCoercion(
				    QualifyTypeName(
				        SubstituteTypeNameWith(
				            DefaultType, Subst),
				        Function.ModulePath));
				if (ConcreteType.empty())
				{
					return false;
				}
			}
			Subst.emplace(TemplateParameterNames(Function)[Index], ConcreteType);
		}
		return true;
	}

	int VeroScriptCompiler::ScoreSpecializedGenericCall(
	    const FFunctionDecl& Function,
	    const std::vector<std::string>& ArgTypeNames,
	    const std::vector<std::string>& ConcreteTypes) const
	{
		const bool bHasParamPack = CompilerDetail::HasParameterPackInParams(Function.Parameters);
		const bool bArityOk = bHasParamPack
		    ? ArgTypeNames.size() >= CompilerDetail::FixedParamCountIncludingPack(Function.Parameters)
		    : ParamsAcceptArgCount(Function.Parameters, ArgTypeNames.size());
		if (!bArityOk)
		{
			return -1;
		}
		const std::vector<std::string> ParamTypes =
		    SpecializedFreeFunctionParamTypes(Function, ConcreteTypes);
		if (bHasParamPack)
		{
			if (ParamTypes.size() != ArgTypeNames.size())
			{
				return -1;
			}
			int Score = 0;
			for (std::size_t Index = 0; Index < ArgTypeNames.size(); ++Index)
			{
				if (ArgTypeNames[Index].empty())
				{
					continue;
				}
				int Contribution = 0;
				if (!TryScoreArgParamTypes(ArgTypeNames[Index], ParamTypes[Index], Contribution))
				{
					return -1;
				}
				Score += Contribution;
			}
			return Score;
		}
		if (ParamTypes.size() != Function.Parameters.size())
		{
			return -1;
		}
		const bool bVariadic = IsVariadicParamList(Function.Parameters);
		const std::size_t FixedCount = FixedParamCount(Function.Parameters);
		int Score = 0;
		const auto AddScore = [&](const std::string& ArgType, const std::string& ParamType) -> bool
		{
			if (ArgType.empty())
			{
				return true;
			}
			int Contribution = 0;
			if (!TryScoreArgParamTypes(ArgType, ParamType, Contribution))
			{
				return false;
			}
			Score += Contribution;
			return true;
		};
		for (std::size_t Index = 0;
		    Index < (std::min)(ArgTypeNames.size(), FixedCount);
		    ++Index)
		{
			if (!AddScore(ArgTypeNames[Index], ParamTypes[Index]))
			{
				return -1;
			}
		}
		if (!bVariadic || ArgTypeNames.size() <= FixedCount)
		{
			return Score;
		}
		std::string ElementType = ParamTypes.back();
		if (ElementType.size() >= 3 && ElementType.compare(ElementType.size() - 3, 3, "...") == 0)
		{
			ElementType.resize(ElementType.size() - 3);
		}
		if (ArgTypeNames.size() == FixedCount + 1)
		{
			int ElementContribution = 0;
			int ArrayContribution = 0;
			const bool bElement = TryScoreArgParamTypes(
			    ArgTypeNames[FixedCount], ElementType, ElementContribution);
			const bool bArray = TryScoreArgParamTypes(
			    ArgTypeNames[FixedCount],
			    MakeDynamicArrayTypeName(ElementType),
			    ArrayContribution);
			if (!bElement && !bArray)
			{
				return -1;
			}
			return Score + (std::max)(ElementContribution, ArrayContribution);
		}
		for (std::size_t Index = FixedCount; Index < ArgTypeNames.size(); ++Index)
		{
			if (!AddScore(ArgTypeNames[Index], ElementType))
			{
				return -1;
			}
		}
		return Score;
	}

	bool VeroScriptCompiler::SatisfiesTypeParamBounds(
	    const std::vector<std::string>& TypeParams,
	    const std::vector<FTypeParamBound>& Bounds,
	    const std::vector<std::string>& ConcreteTypes,
	    const std::string& ModulePath) const
	{
		if (Bounds.empty())
		{
			return true;
		}
		if (TypeParams.size() != ConcreteTypes.size())
		{
			return false;
		}
		std::unordered_map<std::string, std::string> LocalSubst;
		LocalSubst.reserve(TypeParams.size());
		for (std::size_t Index = 0; Index < TypeParams.size(); ++Index)
		{
			LocalSubst[TypeParams[Index]] = ConcreteTypes[Index];
		}
		const std::string PreviousModulePath = CurrentModulePath;
		CurrentModulePath = ModulePath;
		const bool PreviousHasError = bHasError;
		const FScriptError PreviousError = Error;
		const std::size_t PreviousDiagCount = Diagnostics.size();
		const auto RestoreSilentState = [&]()
		{
			bHasError = PreviousHasError;
			Error = PreviousError;
			if (Diagnostics.size() > PreviousDiagCount)
			{
				Diagnostics.resize(PreviousDiagCount);
			}
		};
		bool bSatisfied = true;
		for (const FTypeParamBound& Bound : Bounds)
		{
			std::size_t ParamIndex = static_cast<std::size_t>(-1);
			for (std::size_t Index = 0; Index < TypeParams.size(); ++Index)
			{
				if (TypeParams[Index] == Bound.TypeParam)
				{
					ParamIndex = Index;
					break;
				}
			}
			if (ParamIndex == static_cast<std::size_t>(-1))
			{
				bSatisfied = false;
				break;
			}
			const std::string& Concrete = ConcreteTypes[ParamIndex];
			std::vector<std::string> ElementsToCheck;
			if (CompilerDetail::IsPackBinding(Concrete))
			{
				if (!CompilerDetail::DecodePackBinding(Concrete, ElementsToCheck))
				{
					RestoreSilentState();
					bSatisfied = false;
					break;
				}
				if (ElementsToCheck.empty())
				{
					continue;
				}
			}
			else
			{
				ElementsToCheck.push_back(Concrete);
			}
			for (const std::string& ElementConcrete : ElementsToCheck)
			{
				auto ElemSubst = LocalSubst;
				ElemSubst[Bound.TypeParam] = ElementConcrete;
				const std::string BoundAsWritten = SubstituteTypeNameWith(
				    Bound.InterfaceTypeName,
				    ElemSubst);
				std::string ResolvedIface;
				// Ensure may instantiate generic interfaces into Module (non-const).
				// Failures must not leak diagnostics — this helper is silent by contract.
				if (!const_cast<VeroScriptCompiler*>(this)->EnsureInterfaceTypeResolved(
				        QualifyTypeName(
				            NormalizeTypeAlias(BoundAsWritten, ModulePath),
				            ModulePath),
				        ResolvedIface,
				        nullptr,
				        {}))
				{
					RestoreSilentState();
					bSatisfied = false;
					break;
				}
				const std::string ConcreteCanonical = CanonicalTypeNameForCoercion(
				    QualifyTypeName(
				        NormalizeTypeAlias(ElementConcrete, PreviousModulePath),
				        PreviousModulePath));
				const std::string InterfaceCanonical = CanonicalTypeNameForCoercion(ResolvedIface);
				if (!IsSubtypeOf(ConcreteCanonical, InterfaceCanonical))
				{
					RestoreSilentState();
					bSatisfied = false;
					break;
				}
			}
			if (!bSatisfied)
			{
				break;
			}
		}
		CurrentModulePath = PreviousModulePath;
		RestoreSilentState();
		return bSatisfied;
	}

	const FFunctionDecl* VeroScriptCompiler::SelectGenericFreeFunctionOverload(
	    const std::string& Name,
	    const std::vector<std::string>& ArgTypeNames,
	    std::vector<std::string>& OutConcreteTypes,
	    bool* OutAmbiguous,
	    const bool bIncludeBoundRejected) const
	{
		OutConcreteTypes.clear();
		const auto* Function = FindGenericFreeFunctionDecl(Name, CurrentModulePath, {}, ArgTypeNames, OutAmbiguous);
		if (!Function || !TryInferGenericFunctionTypeParams(*Function, ArgTypeNames, OutConcreteTypes)) return nullptr;
		if (!bIncludeBoundRejected)
		{
			const auto ConstraintCheck = CheckDeclarationConstraints(
			    Function->TemplateParameters,
			    Function->TypeParams,
			    Function->Bounds,
			    Function->RequiresClause,
			    OutConcreteTypes,
			    Function->ModulePath,
			    Function->Name.rfind('.') == std::string::npos ? std::string{} : Function->Name.substr(0, Function->Name.rfind('.')),
			    Function->Name,
			    Function->Location,
			    CurrentEmitLocation);
			if (ConstraintCheck.Status == EConstraintCheckStatus::HardError)
			{
				const_cast<VeroScriptCompiler*>(this)->ReportError(
				    ConstraintCheck.Reason,
				    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : CurrentEmitLocation);
				return nullptr;
			}
			if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
			{
				return nullptr;
			}
		}
		return Function;
	}

	bool VeroScriptCompiler::HasExtensionMethodCandidate(
	    const std::string& Name,
	    const std::vector<std::string>& TypeArgs,
	    const std::vector<std::string>& ArgTypeNames) const
	{
		bool bAmbiguous = false;
		if (!TypeArgs.empty())
		{
			return FindGenericFreeFunctionDecl(
			           Name,
			           CurrentModulePath,
			           TypeArgs,
			           ArgTypeNames,
			           &bAmbiguous) != nullptr ||
			    bAmbiguous;
		}

		if (SelectFreeFunctionOverload(
		        Name,
		        ArgTypeNames,
		        &bAmbiguous,
		        false) != nullptr ||
		    bAmbiguous)
		{
			return true;
		}

		std::vector<std::string> ConcreteTypes;
		return SelectGenericFreeFunctionOverload(
		           Name,
		           ArgTypeNames,
		           ConcreteTypes,
		           &bAmbiguous) != nullptr ||
		    bAmbiguous;
	}

	bool VeroScriptCompiler::ResolveFreeOperatorOverload(
	    const std::string& Name,
	    const std::vector<std::string>& ArgTypeNames,
	    const FFunctionDecl*& OutFunction,
	    std::vector<std::string>& OutGenericConcreteTypes,
	    bool* OutAmbiguous,
	    const bool bAllowTypeMismatchCandidate) const
	{
		OutFunction = nullptr;
		OutGenericConcreteTypes.clear();
		OutFunction = SelectFreeFunctionOverload(
		    Name,
		    ArgTypeNames,
		    OutAmbiguous,
		    bAllowTypeMismatchCandidate);
		if (OutFunction || (OutAmbiguous && *OutAmbiguous))
		{
			return OutFunction != nullptr;
		}
		OutFunction = SelectGenericFreeFunctionOverload(
		    Name,
		    ArgTypeNames,
		    OutGenericConcreteTypes,
		    OutAmbiguous);
		return OutFunction != nullptr;
	}

	std::vector<std::string> VeroScriptCompiler::SpecializedFreeFunctionParamTypes(
	    const FFunctionDecl& Function,
	    const std::vector<std::string>& GenericConcreteTypes) const
	{
		auto& Compiler = *const_cast<VeroScriptCompiler*>(this);
		FFunctionDeclarationLookupScope Lookup(Compiler.Scopes, Compiler.LocalTypeAliasScopes, Compiler.CurrentFunction,
		    Compiler.CurrentModulePath, Compiler.CurrentNamespacePrefix, Compiler.CurrentOwnerTypeLinkage,
		    Compiler.CurrentAccessFunctionLinkage, Compiler.CurrentEmitLocation, Function);

		std::vector<std::string> ParamTypes;
		if (TemplateParameterNames(Function).empty() || GenericConcreteTypes.size() != TemplateParameterNames(Function).size())
		{
			return CanonicalParamTypeNames(Function.Parameters, Function.ModulePath, {});
		}
		std::unordered_map<std::string, std::string> FunctionSubst;
		for (std::size_t TypeIndex = 0; TypeIndex < TemplateParameterNames(Function).size(); ++TypeIndex)
		{
			FunctionSubst.emplace(TemplateParameterNames(Function)[TypeIndex], GenericConcreteTypes[TypeIndex]);
		}
		if (CompilerDetail::HasParameterPackInParams(Function.Parameters))
		{
			std::vector<FFunctionParam> ExpandedParams;
			std::string PackErr;
			if (!CompilerDetail::ExpandFunctionParameterList(
			        Function.Parameters, FunctionSubst,
			        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
			        {
				        return SubstituteTypeNameWith(T, S);
			        },
			        ExpandedParams, FunctionSubst, PackErr))
			{
				return {};
			}
			return CanonicalParamTypeNames(ExpandedParams, Function.ModulePath, FunctionSubst);
		}
		// Keep encoding in sync with CanonicalParamTypeNames (ref / const ref / ...).
		return CanonicalParamTypeNames(Function.Parameters, Function.ModulePath, FunctionSubst);
	}

	std::string VeroScriptCompiler::MakeFreeFunctionLinkageName(const FFunctionDecl& Function) const
	{
		const std::string Base =
		    GetSymbolLinkageName(Function.ModulePath, Function.bExported, Function.Name);
		if (!TemplateParameterNames(Function).empty())
		{
			return Base;
		}
		return MakeFreeFunctionName(
		    Base,
		    SpecializedFreeFunctionParamTypes(Function, {}));
	}

	bool VeroScriptCompiler::IsClassOrStructType(const std::string& TypeName) const
	{
		if (TypeName.empty() || !ActiveProgram || TypeName == "void" || Runtime::IsPrimitiveValueTypeName(TypeName))
		{
			return false;
		}
		if (IsStructType(TypeName))
		{
			return true;
		}
		if (Module)
		{
			std::string GenericBase;
			std::vector<std::string> GenericArgs;
			const std::string Qualified = SplitUserGenericTypeApp(TypeName, GenericBase, GenericArgs)
			    ? QualifyTypeName(TypeName, CurrentModulePath)
			    : TypeName;
			for (const auto Index : {FindRegisteredTypeIndex(TypeName), FindRegisteredTypeIndex(Qualified)})
			{
				if (Index < Module->Types.size() && Module->Types[Index].Kind == EScriptObjectKind::Class)
				{
					return true;
				}
			}
		}
		std::string LinkageName = ResolveTypeLinkageName(TypeName, CurrentModulePath);
		std::string GenericBase;
		std::vector<std::string> GenericArgs;
		if (LinkageName.empty() && SplitUserGenericTypeApp(TypeName, GenericBase, GenericArgs))
		{
			LinkageName = ResolveTypeLinkageName(GenericBase, CurrentModulePath);
		}
		if (LinkageName.empty())
		{
			const std::string TemplateBase = GenericTemplateBaseLinkage(TypeName);
			if (!TemplateBase.empty())
			{
				LinkageName = TemplateBase.find('\x1F') != std::string::npos
				    ? TemplateBase
				    : ResolveTypeLinkageName(TemplateBase, CurrentModulePath);
			}
		}
		if (LinkageName.empty())
		{
			return false;
		}
		const std::string TemplateBase = [&]() -> std::string
		{
			const std::string Base = GenericTemplateBaseLinkage(LinkageName);
			return Base.empty() ? LinkageName : Base;
		}();
		const std::size_t WantedArity = TypeParamArityFromLinkage(
		    FindGenericTypeMarker(TypeName) != std::string::npos ? TypeName : LinkageName);
		for (const auto Index : FindDeclarationCandidates(SourceClassIndices, TemplateBase))
		{
			const FClassDecl& ClassDecl = ActiveProgram->Classes[Index];
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) == TemplateBase && TemplateParameterNames(ClassDecl).size() == WantedArity)
			{
				return true;
			}
		}
		for (const FClassDecl& ClassDecl : BuiltinClassTemplates)
		{
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) == TemplateBase && TemplateParameterNames(ClassDecl).size() == WantedArity)
			{
				return true;
			}
			std::string AppBase;
			std::vector<std::string> AppArgs;
			if (SplitUserGenericTypeApp(TypeName, AppBase, AppArgs) && AppBase == ClassDecl.Name && AppArgs.size() == TemplateParameterNames(ClassDecl).size())
			{
				return true;
			}
		}
		return false;
	}

	bool VeroScriptCompiler::TypeSupportsOperatorOverload(const std::string& TypeName) const
	{
		const std::string Unconst(Runtime::StripAllConstQualifiers(TypeName));
		if (IsClassOrStructType(Unconst) || IsInterfaceTypeName(Unconst))
		{
			return true;
		}
		if (!ActiveBindings)
		{
			return false;
		}
		const FHostTypeDesc* const HostType = ActiveBindings->FindType(Unconst);
		return HostType && (HostType->Kind == EHostTypeKind::Struct || HostType->Kind == EHostTypeKind::Class);
	}

	const char* VeroScriptCompiler::BinaryOperatorMethodName(const EBinaryOp Op) const
	{
		switch (Op)
		{
		case EBinaryOp::Add:
			return "operator+";
		case EBinaryOp::Subtract:
			return "operator-";
		case EBinaryOp::Multiply:
			return "operator*";
		case EBinaryOp::Divide:
			return "operator/";
		case EBinaryOp::Modulo:
			return "operator%";
		case EBinaryOp::Equal:
			return "operator==";
		case EBinaryOp::NotEqual:
			return "operator!=";
		case EBinaryOp::Less:
			return "operator<";
		case EBinaryOp::LessEqual:
			return "operator<=";
		case EBinaryOp::Greater:
			return "operator>";
		case EBinaryOp::GreaterEqual:
			return "operator>=";
		case EBinaryOp::LogicalAnd:
			return "operator&&";
		case EBinaryOp::LogicalOr:
			return "operator||";
		case EBinaryOp::BitAnd:
			return "operator&";
		case EBinaryOp::BitOr:
			return "operator|";
		case EBinaryOp::BitXor:
			return "operator^";
		case EBinaryOp::ShiftLeft:
			return "operator<<";
		case EBinaryOp::ShiftRight:
			return "operator>>";
		default:
			return nullptr;
		}
	}

	const char* VeroScriptCompiler::CompoundOperatorMethodName(const EBinaryOp Op) const
	{
		switch (Op)
		{
		case EBinaryOp::Add:
			return "operator+=";
		case EBinaryOp::Subtract:
			return "operator-=";
		case EBinaryOp::Multiply:
			return "operator*=";
		case EBinaryOp::Divide:
			return "operator/=";
		case EBinaryOp::Modulo:
			return "operator%=";
		default:
			return nullptr;
		}
	}

	const char* VeroScriptCompiler::UnaryOperatorMethodName(const EUnaryOp Op) const
	{
		switch (Op)
		{
		case EUnaryOp::Negate:
			return "operator-";
		case EUnaryOp::Not:
			return "operator!";
		case EUnaryOp::BitNot:
			return "operator~";
		default:
			return nullptr;
		}
	}

	std::optional<EBinaryOp> VeroScriptCompiler::MakeMirrorBinaryOp(const EBinaryOp Op) const
	{
		switch (Op)
		{
		case EBinaryOp::Greater:
			return EBinaryOp::Less;
		case EBinaryOp::Less:
			return EBinaryOp::Greater;
		case EBinaryOp::GreaterEqual:
			return EBinaryOp::LessEqual;
		case EBinaryOp::LessEqual:
			return EBinaryOp::GreaterEqual;
		default:
			return std::nullopt;
		}
	}

	std::string VeroScriptCompiler::ConversionOperatorMethodName(const std::string& TargetTypeName) const
	{
		return "operator conv " + TargetTypeName;
	}

}
