// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptTemplate.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace VeroScript
{
	namespace
	{
		std::string ConceptNamespaceOf(const std::string& Name)
		{
			const std::size_t Dot = Name.rfind('.');
			return Dot == std::string::npos ? std::string{} : Name.substr(0, Dot);
		}

		std::string NormalizeScopeSeparators(std::string_view Name, bool& bOutRootQualified)
		{
			bOutRootQualified = false;
			if (Name.rfind("::", 0) == 0)
			{
				bOutRootQualified = true;
				Name.remove_prefix(2);
			}
			std::string Result(Name);
			for (std::size_t Pos = 0; (Pos = Result.find("::", Pos)) != std::string::npos;)
			{
				Result.replace(Pos, 2, ".");
				Pos += 1;
			}
			return Result;
		}

		std::string FormatConceptArgumentsForDiagnostic(const std::vector<std::string>& Args)
		{
			std::string Out;
			for (std::size_t I = 0; I < Args.size(); ++I)
			{
				if (I > 0) Out += ", ";
				if (Args[I].rfind("@value:", 0) == 0)
				{
					FTemplateArgument Decoded;
					if (DecodeTemplateArgument(std::string_view(Args[I]).substr(7), Decoded))
					{
						Out += FormatTemplateArgument(Decoded);
						continue;
					}
				}
				Out += Args[I];
			}
			return Out;
		}

		std::string FormatLocationShort(const FSourceLocation& Loc)
		{
			if (Loc.FileLabel.empty() && Loc.Line == 0)
			{
				return {};
			}
			std::string Out;
			if (!Loc.FileLabel.empty())
			{
				Out += Loc.FileLabel;
				Out += ":";
			}
			Out += std::to_string(Loc.Line);
			if (Loc.Column > 0)
			{
				Out += ":";
				Out += std::to_string(Loc.Column);
			}
			return Out;
		}

		// Canonicalize a result type string while PRESERVING reference-ness and constness.
		template <typename TNormalize, typename TQualify, typename TCanonical>
		std::string CanonicalizeExactResultType(
		    std::string RawType,
		    const TNormalize& NormalizeAlias,
		    const TQualify& Qualify,
		    const TCanonical& Canonicalize)
		{
			auto Trim = [](std::string_view S) -> std::string_view
			{
				while (!S.empty() && (S.front() == ' ' || S.front() == '\t')) S.remove_prefix(1);
				while (!S.empty() && (S.back() == ' ' || S.back() == '\t')) S.remove_suffix(1);
				return S;
			};

			bool bIsRef = false;
			bool bIsConstRef = false;
			std::string_view View = Trim(RawType);
			if (View.rfind("const ref ", 0) == 0)
			{
				bIsRef = true;
				bIsConstRef = true;
				View = Trim(View.substr(10));
			}
			else if (View.rfind("ref ", 0) == 0)
			{
				bIsRef = true;
				View = Trim(View.substr(4));
			}
			else if (!View.empty() && View.back() == '&')
			{
				bIsRef = true;
				View = Trim(View.substr(0, View.size() - 1));
				if (View.size() >= 6 && View.substr(View.size() - 6) == " const")
				{
					bIsConstRef = true;
					View = Trim(View.substr(0, View.size() - 6));
				}
				else if (View.rfind("const ", 0) == 0)
				{
					bIsConstRef = true;
					View = Trim(View.substr(6));
				}
			}

			bool bInnerObjectConst = false;
			if (View.rfind("const ", 0) == 0)
			{
				bInnerObjectConst = true;
				View = Trim(View.substr(6));
			}
			if (View.size() >= 6 && View.substr(View.size() - 6) == " const")
			{
				if (bIsRef)
				{
					bIsConstRef = true;
				}
				else
				{
					bInnerObjectConst = true;
				}
				View = Trim(View.substr(0, View.size() - 6));
			}

			std::string Base(View);
			Base = NormalizeAlias(Base);
			if (Base.rfind("const ref ", 0) == 0)
			{
				bIsRef = true;
				bIsConstRef = true;
				Base = std::string(Trim(std::string_view(Base).substr(10)));
			}
			else if (Base.rfind("ref ", 0) == 0)
			{
				bIsRef = true;
				Base = std::string(Trim(std::string_view(Base).substr(4)));
			}
			if (Base.rfind("const ", 0) == 0)
			{
				bInnerObjectConst = true;
				Base = std::string(Trim(std::string_view(Base).substr(6)));
			}
			if (Base != "void")
			{
				Base = Canonicalize(Qualify(Base));
				if (Base.rfind("const ", 0) == 0)
				{
					bInnerObjectConst = true;
					Base = std::string(Trim(std::string_view(Base).substr(6)));
				}
			}
			std::string Canonical = bInnerObjectConst ? ("const " + Base) : Base;
			if (bIsRef)
			{
				Canonical = (bIsConstRef ? "const ref " : "ref ") + Canonical;
			}
			return Canonical;
		}
		const FConceptDecl& GetBuiltinEquatableConcept()
		{
			static const FConceptDecl Decl = []()
			{
				FConceptDecl C;
				C.Name = "std.Equatable";
				C.bExported = true;
				FTemplateParameter Param;
				Param.Kind = ETemplateParameterKind::Type;
				Param.Name = "T";
				C.TemplateParameters.Assign({std::move(Param)});

				auto Req = std::make_unique<FRequiresExpr>();
				FRequiresParam P1;
				P1.TypeName = "const T";
				P1.Name = "a";
				P1.bIsConst = true;
				FRequiresParam P2;
				P2.TypeName = "const T";
				P2.Name = "b";
				P2.bIsConst = true;
				Req->Parameters.push_back(std::move(P1));
				Req->Parameters.push_back(std::move(P2));

				FRequiresItem Item;
				Item.Expression = std::make_unique<FBinaryExpr>(
				    EBinaryOp::Equal,
				    std::make_unique<FIdentifierExpr>("a"),
				    std::make_unique<FIdentifierExpr>("b"));
				Item.ExpressionSource = "a == b";
				Item.bHasResultType = true;
				Item.ExpectedResultType = "bool";
				Req->Items.push_back(std::move(Item));
				C.Constraint = std::move(Req);
				return C;
			}();
			return Decl;
		}

		const FConceptDecl& GetBuiltinHashableConcept()
		{
			static const FConceptDecl Decl = []()
			{
				FConceptDecl C;
				C.Name = "std.Hashable";
				C.bExported = true;
				FTemplateParameter Param;
				Param.Kind = ETemplateParameterKind::Type;
				Param.Name = "K";
				C.TemplateParameters.Assign({std::move(Param)});
				return C;
			}();
			return Decl;
		}

		const FConceptDecl* FindBuiltinStdConcept(const std::string& FullName)
		{
			if (FullName == "std.Equatable") return &GetBuiltinEquatableConcept();
			if (FullName == "std.Hashable") return &GetBuiltinHashableConcept();
			return nullptr;
		}
	} // namespace

	const FConceptDecl* VeroScriptCompiler::FindConceptDecl(
	    const std::string_view Name,
	    const std::string& ReferenceModulePath,
	    const std::string& ReferenceNamespace,
	    std::string* const OutAmbiguousMessage) const
	{
		if (!ActiveProgram || Name.empty())
		{
			return nullptr;
		}
		bool bRootQualified = false;
		const std::string Normalized = NormalizeScopeSeparators(Name, bRootQualified);

		auto CollectExact = [&](const std::string& FullName, std::vector<const FConceptDecl*>& Out)
		{
			if (const FConceptDecl* Builtin = FindBuiltinStdConcept(FullName))
			{
				Out.push_back(Builtin);
				return;
			}
			std::unordered_set<std::string> SeenIds;
			for (const FConceptDecl& Concept : ActiveProgram->Concepts)
			{
				if (Concept.Name != FullName)
				{
					continue;
				}
				if (!CanAccessSymbol(Concept.ModulePath, Concept.bExported, ReferenceModulePath))
				{
					continue;
				}
				const std::string Identity = Concept.ModulePath + ":" + Concept.Name;
				if (SeenIds.insert(Identity).second)
				{
					Out.push_back(&Concept);
				}
			}
		};

		auto ResolveTier = [&](std::vector<const FConceptDecl*>& Matches) -> const FConceptDecl*
		{
			if (Matches.empty())
			{
				return nullptr;
			}
			// Prefer local module declaration over imported if both exist at same tier?
			// Spec: when conflicting with an existing declaration in the same scope or an import ambiguity, report both sides instead of guessing by declaration order.
			if (Matches.size() > 1)
			{
				// Check if one is in ReferenceModulePath and others are imported; only prefer local if same name?
				// No, in C++/VeroScript same-priority ambiguous imports report ambiguity.
				if (OutAmbiguousMessage)
				{
					std::string Msg = "ambiguous concept reference '" + std::string(Name) + "'; candidates: ";
					for (std::size_t I = 0; I < Matches.size(); ++I)
					{
						if (I > 0) Msg += ", ";
						Msg += Matches[I]->Name;
						const std::string Loc = FormatLocationShort(Matches[I]->Location);
						if (!Loc.empty()) Msg += " (" + Loc + ")";
					}
					*OutAmbiguousMessage = std::move(Msg);
				}
				return nullptr;
			}
			return Matches.front();
		};

		if (bRootQualified)
		{
			std::vector<const FConceptDecl*> Matches;
			CollectExact(Normalized, Matches);
			return ResolveTier(Matches);
		}

		// 1. Walk lexical enclosing namespaces from innermost to global.
		std::string Scope = ReferenceNamespace;
		for (;;)
		{
			std::vector<const FConceptDecl*> Matches;
			const std::string Candidate = Scope.empty() ? Normalized : (Scope + "." + Normalized);
			CollectExact(Candidate, Matches);
			if (!Matches.empty())
			{
				return ResolveTier(Matches);
			}
			if (Scope.empty())
			{
				break;
			}
			const std::size_t Dot = Scope.rfind('.');
			Scope = Dot == std::string::npos ? std::string{} : Scope.substr(0, Dot);
		}

		// 2. Check active `using namespace` directives in ReferenceModulePath.
		std::vector<const FConceptDecl*> UsingMatches;
		std::unordered_set<std::string> SeenUsing;
		for (const FUsingNamespaceDecl& UsingNs : ActiveProgram->UsingNamespaces)
		{
			if (UsingNs.ModulePath != ReferenceModulePath)
			{
				continue;
			}
			if (!UsingNs.ScopeNamespace.empty() && ReferenceNamespace != UsingNs.ScopeNamespace &&
			    ReferenceNamespace.rfind(UsingNs.ScopeNamespace + ".", 0) != 0)
			{
				continue;
			}
			std::vector<const FConceptDecl*> TierMatches;
			CollectExact(UsingNs.NamespaceName + "." + Normalized, TierMatches);
			for (const FConceptDecl* C : TierMatches)
			{
				const std::string Identity = C->ModulePath + ":" + C->Name;
				if (SeenUsing.insert(Identity).second)
				{
					UsingMatches.push_back(C);
				}
			}
		}
		if (!UsingMatches.empty())
		{
			return ResolveTier(UsingMatches);
		}
		return nullptr;
	}

	FTemplateEvaluationResult VeroScriptCompiler::EvaluateConceptReference(
	    const std::string_view Name,
	    const std::vector<std::string>& RawArgs,
	    const std::string& CallerModulePath,
	    const std::string& CallerNamespace,
	    const std::unordered_map<std::string, std::string>& CallerBindings,
	    const FSourceLocation& Location) const
	{
		CheckAnalysisCancellation();
		FTemplateEvaluationResult Out;
		Out.Location = Location;
		if (!ActiveProgram)
		{
			Out.Status = ETemplateEvaluationStatus::InternalError;
			Out.Reason = "no active program for concept evaluation";
			return Out;
		}
		if (ConstantEvaluationState)
		{
			if (ConstantEvaluationState->Work >= ConstantEvaluationState->Limits.MaxWork)
			{
				Out.Status = ETemplateEvaluationStatus::LimitExceeded;
				Out.Reason = "constant evaluation work limit exceeded during concept evaluation";
				return Out;
			}
			++ConstantEvaluationState->Work;
		}

		std::string AmbiguousMessage;
		const FConceptDecl* const Concept = FindConceptDecl(Name, CallerModulePath, CallerNamespace, &AmbiguousMessage);
		if (!AmbiguousMessage.empty())
		{
			Out.Status = ETemplateEvaluationStatus::Invalid;
			Out.Reason = AmbiguousMessage;
			return Out;
		}
		if (!Concept)
		{
			// Check if it names an interface or non-concept type for a helpful diagnostic.
			bool bRoot = false;
			const std::string Norm = NormalizeScopeSeparators(Name, bRoot);
			for (const FInterfaceDecl& Iface : ActiveProgram->Interfaces)
			{
				if (Iface.Name == Norm || (!CallerNamespace.empty() && Iface.Name == CallerNamespace + "." + Norm))
				{
					Out.Status = ETemplateEvaluationStatus::Invalid;
					Out.Reason = "'" + std::string(Name) + "' is an interface, not a concept; use 'where T : " + std::string(Name) + "'";
					return Out;
				}
			}
			Out.Status = ETemplateEvaluationStatus::Invalid;
			Out.Reason = "unknown concept: " + std::string(Name);
			return Out;
		}

		if (Concept == &GetBuiltinHashableConcept())
		{
			if (RawArgs.size() != 1)
			{
				Out.Status = ETemplateEvaluationStatus::Invalid;
				Out.Reason = "concept 'std::Hashable' expects exactly 1 type argument";
				return Out;
			}
			const std::string Subst = SubstituteTypeNameWith(RawArgs[0], CallerBindings);
			if (Subst.rfind("@value:", 0) == 0 || (!Subst.empty() && (std::isdigit(static_cast<unsigned char>(Subst[0])) || Subst[0] == '-' || Subst == "true" || Subst == "false")))
			{
				Out.Status = ETemplateEvaluationStatus::Invalid;
				Out.Reason = "concept 'std::Hashable' expects a type argument, got value '" + RawArgs[0] + "'";
				return Out;
			}
			const FResolvedContainerKey Resolved = ResolveContainerKey(Subst, CallerModulePath);
			Out.Status = ETemplateEvaluationStatus::Constant;
			Out.Value.Type = {"bool", 1, true, true, false, false};
			Out.Value.Bits = Resolved.IsConcreteValid() ? 1u : 0u;
			if (Out.Value.Bits == 0u)
			{
				Out.Reason = "concept 'std::Hashable<" + Subst + ">' not satisfied" +
				    (Resolved.FailureReason.empty() ? std::string{} : (" (" + Resolved.FailureReason + ")"));
			}
			return Out;
		}

		// Substitute caller bindings into raw arguments, then complete defaults in concept's environment.
		const auto& Params = Concept->TemplateParameters.GetParameters();
		if (RawArgs.size() > Params.size())
		{
			Out.Status = ETemplateEvaluationStatus::Invalid;
			Out.Reason = "too many template arguments for concept '" + Concept->Name + "': expected at most " +
			    std::to_string(Params.size()) + ", got " + std::to_string(RawArgs.size());
			return Out;
		}

		std::vector<std::string> ConcreteArgs;
		ConcreteArgs.reserve(Params.size());
		for (std::size_t I = 0; I < RawArgs.size(); ++I)
		{
			const auto& Param = Params[I];
			const std::string& RawArg = RawArgs[I];
			if (Param.Kind == ETemplateParameterKind::Type)
			{
				// Check if caller passed a value argument (like an integer literal or @value binding) to a type param.
				std::string Subst = SubstituteTypeNameWith(RawArg, CallerBindings);
				if (Subst.rfind("@value:", 0) == 0 || (!Subst.empty() && (std::isdigit(static_cast<unsigned char>(Subst[0])) || Subst[0] == '-' || Subst == "true" || Subst == "false")))
				{
					Out.Status = ETemplateEvaluationStatus::Invalid;
					Out.Reason = "concept '" + Concept->Name + "' parameter '" + Param.Name + "' expects a type argument, got value '" + RawArg + "'";
					return Out;
				}
				std::string Normalized = NormalizeTypeAlias(Subst, CallerModulePath);
				if (Normalized != "void")
				{
					Normalized = CanonicalTypeNameForCoercion(QualifyTypeName(Normalized, CallerModulePath));
				}
				ConcreteArgs.push_back(std::move(Normalized));
			}
			else
			{
				// Value parameter: evaluate expression in caller's context.
				if (RawArg.rfind("@value:", 0) == 0)
				{
					ConcreteArgs.push_back(RawArg);
				}
				else
				{
					// Check if RawArg is directly a bound value parameter
					const auto BoundIt = CallerBindings.find(RawArg);
					if (BoundIt != CallerBindings.end() && BoundIt->second.rfind("@value:", 0) == 0)
					{
						ConcreteArgs.push_back(BoundIt->second);
					}
					else
					{
						FTemplateEvaluationResult ValResult = EvaluateTemplateSource(
						    RawArg, CallerModulePath, CallerBindings, Location, &CallerNamespace, false);
						if (!ValResult.Succeeded())
						{
							if (ValResult.Status == ETemplateEvaluationStatus::LimitExceeded ||
							    ValResult.Status == ETemplateEvaluationStatus::Interrupted ||
							    ValResult.Status == ETemplateEvaluationStatus::OutOfMemory)
							{
								return ValResult;
							}
							Out.Status = ETemplateEvaluationStatus::Invalid;
							Out.Reason = "concept '" + Concept->Name + "' value parameter '" + Param.Name +
							    "' requires a compile-time constant expression: " + ValResult.Reason;
							return Out;
						}
						// Convert to parameter's declared value type.
						std::unordered_map<std::string, std::string> ConceptSubstSoFar;
						for (std::size_t J = 0; J < ConcreteArgs.size(); ++J)
						{
							ConceptSubstSoFar[Params[J].Name] = ConcreteArgs[J];
						}
						FTemplateValueType TargetType;
						if (!ResolveTemplateValueType(Param.ValueTypeName, Concept->ModulePath, ConceptSubstSoFar, TargetType))
						{
							Out.Status = ETemplateEvaluationStatus::Invalid;
							Out.Reason = "invalid value parameter type '" + Param.ValueTypeName + "' in concept '" + Concept->Name + "'";
							return Out;
						}
						FTemplateEvaluationResult Converted = ConvertTemplateConstant(ValResult.Value, TargetType, false, Location);
						if (!Converted.Succeeded())
						{
							Out.Status = ETemplateEvaluationStatus::Invalid;
							Out.Reason = "cannot convert argument '" + RawArg + "' for concept '" + Concept->Name +
							    "' parameter '" + Param.Name + "': " + Converted.Reason;
							return Out;
						}
						FTemplateArgument Arg;
						Arg.Kind = ETemplateParameterKind::Value;
						Arg.Value = Converted.Value;
						ConcreteArgs.push_back("@value:" + EncodeTemplateArgument(Arg));
					}
				}
			}
		}

		// Complete trailing default arguments in the concept's declaration environment.
		if (ConcreteArgs.size() < Params.size())
		{
			const bool PrevHasError = bHasError;
			const FScriptError PrevError = Error;
			const std::size_t PrevDiagSize = Diagnostics.size();
			if (!CompleteTemplateArguments(Concept->TemplateParameters, Concept->ModulePath, ConcreteArgs, Location, false, nullptr, true))
			{
				std::string CompleteErr = bHasError ? Error.Message : ("missing required template argument for concept '" + Concept->Name + "'");
				bHasError = PrevHasError;
				Error = PrevError;
				if (Diagnostics.size() > PrevDiagSize) Diagnostics.resize(PrevDiagSize);
				Out.Status = ETemplateEvaluationStatus::Invalid;
				Out.Reason = std::move(CompleteErr);
				return Out;
			}
			bHasError = PrevHasError;
			Error = PrevError;
			if (Diagnostics.size() > PrevDiagSize) Diagnostics.resize(PrevDiagSize);
		}

		// Cycle detection: key = (Concept, NormalizedArgs).
		const std::string EvalKey = Concept->ModulePath + ":" + Concept->Name + "<" + FormatConceptArgumentsForDiagnostic(ConcreteArgs) + ">";
		for (std::size_t I = 0; I < ActiveConceptEvaluations.size(); ++I)
		{
			if (ActiveConceptEvaluations[I] == EvalKey)
			{
				std::string Chain;
				for (std::size_t J = I; J < ActiveConceptEvaluations.size(); ++J)
				{
					Chain += ActiveConceptEvaluations[J] + " -> ";
				}
				Chain += EvalKey;
				Out.Status = ETemplateEvaluationStatus::Invalid;
				Out.Reason = "circular concept dependency: " + Chain;
				return Out;
			}
		}

		ActiveConceptEvaluations.push_back(EvalKey);
		struct FConceptCycleGuard
		{
			std::vector<std::string>& Stack;
			~FConceptCycleGuard() { Stack.pop_back(); }
		} CycleGuard{ActiveConceptEvaluations};

		std::unordered_map<std::string, std::string> ConceptBindings;
		for (std::size_t I = 0; I < Params.size(); ++I)
		{
			ConceptBindings[Params[I].Name] = ConcreteArgs[I];
		}

		if (!Concept->Constraint)
		{
			Out.Status = ETemplateEvaluationStatus::Invalid;
			Out.Reason = "concept '" + Concept->Name + "' has no constraint expression";
			return Out;
		}

		const std::string ConceptNs = Concept == &GetBuiltinEquatableConcept()
		    ? CallerNamespace
		    : ConceptNamespaceOf(Concept->Name);
		const std::string ConceptModule = Concept == &GetBuiltinEquatableConcept()
		    ? CallerModulePath
		    : Concept->ModulePath;
		FTemplateEvaluationResult Eval = EvaluateTemplateExpression(
		    *Concept->Constraint,
		    ConceptModule,
		    ConceptBindings,
		    ConceptNs,
		    false,
		    nullptr,
		    true);

		if (!Eval.Succeeded())
		{
			return Eval;
		}
		if (!Eval.Value.Type.bBoolean)
		{
			Out.Status = ETemplateEvaluationStatus::Invalid;
			Out.Reason = "concept '" + Concept->Name + "' constraint must evaluate to 'bool', got '" + Eval.Value.Type.Name + "'";
			return Out;
		}
		if (Eval.Value.Bits == 0)
		{
			// Preserve specific requirement failure reason if recorded.
			if (!LastConstraintFailureDetail.empty())
			{
				Eval.Reason = "concept '" + Concept->Name + "<" + FormatConceptArgumentsForDiagnostic(ConcreteArgs) +
				    ">' not satisfied (" + LastConstraintFailureDetail + ")";
				const std::string DefLoc = FormatLocationShort(Concept->Location);
				if (!DefLoc.empty())
				{
					Eval.Reason += " [defined at " + DefLoc + "]";
				}
			}
			else
			{
				Eval.Reason = "concept '" + Concept->Name + "<" + FormatConceptArgumentsForDiagnostic(ConcreteArgs) + ">' not satisfied";
				const std::string DefLoc = FormatLocationShort(Concept->Location);
				if (!DefLoc.empty())
				{
					Eval.Reason += " [defined at " + DefLoc + "]";
				}
			}
		}
		return Eval;
	}

	FTemplateEvaluationResult VeroScriptCompiler::EvaluateRequiresExpression(
	    const FRequiresExpr& RequiresExpr,
	    const std::string& ConceptModulePath,
	    const std::string& ConceptNamespace,
	    const std::unordered_map<std::string, std::string>& ConceptBindings,
	    const FSourceLocation& Location) const
	{
		CheckAnalysisCancellation();
		FTemplateEvaluationResult Result;
		Result.Location = Location;
		Result.Value.Type = {"bool", 1, true, true, false, false};

		if (ConstantEvaluationState)
		{
			if (ConstantEvaluationState->Work >= ConstantEvaluationState->Limits.MaxWork)
			{
				Result.Status = ETemplateEvaluationStatus::LimitExceeded;
				Result.Reason = "constant evaluation work limit exceeded during requires-expression check";
				return Result;
			}
			++ConstantEvaluationState->Work;
		}

		auto* Self = const_cast<VeroScriptCompiler*>(this);
		if (!Self->Module || !Self->ActiveProgram)
		{
			Result.Status = ETemplateEvaluationStatus::InternalError;
			Result.Reason = "compiler module not initialized for requires-expression evaluation";
			return Result;
		}

		// Save ALL mutable compiler & module state so failed or successful probes NEVER leak diagnostics or bytecode!
		const bool SavedHasError = bHasError;
		const FScriptError SavedError = Error;
		const std::size_t SavedDiagCount = Diagnostics.size();
		const auto SavedScopes = Self->Scopes;
		const auto SavedLocalAliases = Self->LocalTypeAliasScopes;
		const auto SavedSubst = Self->ActiveTypeSubst;
		const std::string SavedModulePath = Self->CurrentModulePath;
		const std::string SavedNamespace = Self->CurrentNamespacePrefix;
		const std::string SavedOwnerType = Self->CurrentOwnerTypeLinkage;
		const std::string SavedIfaceOwner = Self->CurrentInterfaceOwnerLinkage;
		const std::string SavedAccessFn = Self->CurrentAccessFunctionLinkage;
		FBytecodeFunction* SavedFunction = Self->CurrentFunction;
		const std::string SavedReturnType = Self->CurrentFunctionReturnType;
		const std::string SavedExpectedType = Self->ExpressionExpectedType;
		const bool SavedInProbe = bInRequiresProbe;
		const std::size_t SavedCopyReqCount = CopyRequirements.size();
		const std::size_t SavedConstCount = Self->Module->Constants.size();
		const std::size_t SavedFuncCount = Self->Module->Functions.size();

		struct FProbeStateGuard
		{
			VeroScriptCompiler* C;
			bool SavedHasError;
			FScriptError SavedError;
			std::size_t SavedDiagCount;
			std::vector<FScope> SavedScopes;
			std::vector<std::unordered_map<std::string, std::string>> SavedLocalAliases;
			std::unordered_map<std::string, std::string> SavedSubst;
			std::string SavedModulePath;
			std::string SavedNamespace;
			std::string SavedOwnerType;
			std::string SavedIfaceOwner;
			std::string SavedAccessFn;
			FBytecodeFunction* SavedFunction;
			std::string SavedReturnType;
			std::string SavedExpectedType;
			bool SavedInProbe;
			std::size_t SavedCopyReqCount;
			std::size_t SavedConstCount;
			std::size_t SavedFuncCount;

			~FProbeStateGuard()
			{
				C->bHasError = SavedHasError;
				C->Error = SavedError;
				if (C->Diagnostics.size() > SavedDiagCount)
				{
					C->Diagnostics.resize(SavedDiagCount);
				}
				C->Scopes = std::move(SavedScopes);
				C->LocalTypeAliasScopes = std::move(SavedLocalAliases);
				C->ActiveTypeSubst = std::move(SavedSubst);
				C->CurrentModulePath = std::move(SavedModulePath);
				C->CurrentNamespacePrefix = std::move(SavedNamespace);
				C->CurrentOwnerTypeLinkage = std::move(SavedOwnerType);
				C->CurrentInterfaceOwnerLinkage = std::move(SavedIfaceOwner);
				C->CurrentAccessFunctionLinkage = std::move(SavedAccessFn);
				C->CurrentFunction = SavedFunction;
				C->CurrentFunctionReturnType = std::move(SavedReturnType);
				C->ExpressionExpectedType = std::move(SavedExpectedType);
				C->bInRequiresProbe = SavedInProbe;
				if (C->CopyRequirements.size() > SavedCopyReqCount)
				{
					C->CopyRequirements.resize(SavedCopyReqCount);
				}
				if (C->Module)
				{
					if (C->Module->Constants.size() > SavedConstCount)
					{
						C->Module->Constants.resize(SavedConstCount);
					}
					if (C->Module->Functions.size() > SavedFuncCount)
					{
						// Remove any probe-only functions if created.
						for (std::size_t I = SavedFuncCount; I < C->Module->Functions.size(); ++I)
						{
							C->Module->FunctionIndices.erase(C->Module->Functions[I].Name);
						}
						C->Module->Functions.resize(SavedFuncCount);
						C->InvalidateLayoutIndex();
					}
				}
			}
		} Guard{
		    Self, SavedHasError, SavedError, SavedDiagCount, SavedScopes, SavedLocalAliases,
		    SavedSubst, SavedModulePath, SavedNamespace, SavedOwnerType, SavedIfaceOwner,
		    SavedAccessFn, SavedFunction, SavedReturnType, SavedExpectedType, SavedInProbe,
		    SavedCopyReqCount, SavedConstCount, SavedFuncCount};

		// Enter concept's definition environment (NEVER caller's class/friend access!).
		bInRequiresProbe = true;
		Self->CurrentModulePath = ConceptModulePath;
		Self->CurrentNamespacePrefix = ConceptNamespace;
		Self->CurrentOwnerTypeLinkage.clear();
		Self->CurrentInterfaceOwnerLinkage.clear();
		Self->CurrentAccessFunctionLinkage.clear();
		Self->ActiveTypeSubst = ConceptBindings;
		Self->Scopes.clear();
		Self->LocalTypeAliasScopes.clear();
		Self->ExpressionExpectedType.clear();
		Self->CurrentFunctionReturnType = "void";

		FBytecodeFunction ProbeFn;
		ProbeFn.Name = "$requires_probe";
		ProbeFn.bIsMethod = false;
		ProbeFn.OwnerTypeIndex = static_cast<std::uint16_t>(-1);
		Self->CurrentFunction = &ProbeFn;

		// Push a single lexical scope containing the requires-expression parameters as named lvalues.
		Self->Scopes.emplace_back();
		Self->LocalTypeAliasScopes.emplace_back();
		std::uint16_t NextSlot = 0;
		for (const FRequiresParam& Param : RequiresExpr.Parameters)
		{
			bHasError = false;
			Error = {};
			if (Diagnostics.size() > SavedDiagCount) Diagnostics.resize(SavedDiagCount);

			std::string ConcreteType = Self->SubstituteTypeNameWith(Param.TypeName, ConceptBindings);
			ConcreteType = Self->NormalizeTypeAlias(ConcreteType, ConceptModulePath);
			if (bHasError || ConcreteType.empty() || ConcreteType == "void")
			{
				LastConstraintFailureDetail = "invalid requires parameter type '" + Param.TypeName + "'";
				LastConstraintFailureLocation = Param.Location;
				Result.Status = ETemplateEvaluationStatus::Constant;
				Result.Value.Bits = 0;
				return Result;
			}
			// Preserve leading object-const if present.
			const bool bLeadingConst = Runtime::HasLeadingConstQualifier(ConcreteType);
			std::string BaseType(bLeadingConst ? Runtime::StripLeadingConstQualifier(ConcreteType) : std::string_view(ConcreteType));
			BaseType = Self->CanonicalTypeNameForCoercion(Self->QualifyTypeName(BaseType, ConceptModulePath));
			// Ensure user struct/class/interface type is resolved (layout/members available) without constructing!
			std::string ResolvedLinkage;
			if (!Self->ValidateFieldTypeName(BaseType, Param.Location))
			{
				// Type itself is invalid (e.g., dependent substitution failed).
				LastConstraintFailureDetail = "invalid requires parameter type '" + BaseType + "'";
				LastConstraintFailureLocation = Param.Location;
				Result.Status = ETemplateEvaluationStatus::Constant;
				Result.Value.Bits = 0;
				return Result;
			}
			std::string StoredType = bLeadingConst ? ("const " + BaseType) : BaseType;
			auto& Scope = Self->Scopes.back();
			Scope.Locals[Param.Name] = NextSlot++;
			Scope.LocalTypes[Param.Name] = StoredType;
			if (Param.bIsConst)
			{
				Scope.LocalConsts.insert(Param.Name);
			}
			if (Param.bIsRef)
			{
				Scope.LocalRefs.insert(Param.Name);
			}
		}
		ProbeFn.LocalCount = NextSlot;

		// Evaluate each requirement item in order (logical AND, short-circuit on first failure).
		for (const FRequiresItem& Item : RequiresExpr.Items)
		{
			CheckAnalysisCancellation();
			bHasError = false;
			Error = {};
			if (Diagnostics.size() > SavedDiagCount) Diagnostics.resize(SavedDiagCount);
			ProbeFn.Code.clear();

			if (!Item.Expression)
			{
				Result.Status = ETemplateEvaluationStatus::Invalid;
				Result.Reason = "missing requirement expression";
				return Result;
			}

			// Probe using real semantic binding & access checking in the concept's definition context!
			const bool bExprOk = Self->CompileExpression(*Item.Expression) && !bHasError;
			if (!bExprOk)
			{
				LastConstraintFailureDetail = "requirement '" + Item.ExpressionSource + "' failed: " +
				    (Error.Message.empty() ? std::string("expression is ill-formed") : Error.Message);
				LastConstraintFailureLocation = Item.Location;
				Result.Status = ETemplateEvaluationStatus::Constant;
				Result.Value.Bits = 0;
				return Result;
			}

			if (Item.bHasResultType)
			{
				bHasError = false;
				Error = {};
				std::string ActualRawType;
				if (!Self->TryResolveExprRawTypeName(*Item.Expression, ActualRawType) || ActualRawType.empty() || bHasError)
				{
					LastConstraintFailureDetail = "requirement '{ " + Item.ExpressionSource + " } -> " +
					    Item.ExpectedResultType + "' failed: could not determine expression result type";
					LastConstraintFailureLocation = Item.Location;
					Result.Status = ETemplateEvaluationStatus::Constant;
					Result.Value.Bits = 0;
					return Result;
				}
				// IMPORTANT: A named local variable, field, or by-value call is NOT a reference return!
				// TryResolveExprRawTypeName returns `ref T` / `const ref T` ONLY when a call/index returns a reference.
				// For a plain local `T& x` identifier, `LocalTypes[x]` stores `T` (not `ref T`), matching value category rules!
				std::string ExpectedSubst = Self->SubstituteTypeNameWith(Item.ExpectedResultType, ConceptBindings);
				const auto NormFn = [&](const std::string& T) { return Self->NormalizeTypeAlias(T, ConceptModulePath); };
				const auto QualFn = [&](const std::string& T) { return Self->QualifyTypeName(T, ConceptModulePath); };
				const auto CanonFn = [&](const std::string& T) { return Self->CanonicalTypeNameForCoercion(T); };
				const std::string ActualCanon = CanonicalizeExactResultType(ActualRawType, NormFn, QualFn, CanonFn);
				const std::string ExpectedCanon = CanonicalizeExactResultType(ExpectedSubst, NormFn, QualFn, CanonFn);
				if (ActualCanon != ExpectedCanon)
				{
					LastConstraintFailureDetail = "requirement '{ " + Item.ExpressionSource + " } -> " +
					    Item.ExpectedResultType + "' failed: actual type '" + ActualCanon +
					    "' does not match expected type '" + ExpectedCanon + "'";
					LastConstraintFailureLocation = Item.Location;
					Result.Status = ETemplateEvaluationStatus::Constant;
					Result.Value.Bits = 0;
					return Result;
				}
			}
		}

		LastConstraintFailureDetail.clear();
		Result.Status = ETemplateEvaluationStatus::Constant;
		Result.Value.Bits = 1;
		return Result;
	}

	VeroScriptCompiler::FConstraintCheckResult VeroScriptCompiler::CheckDeclarationConstraints(
	    const FTemplateParameterList& TemplateParameters,
	    const std::vector<std::string>& TypeParams,
	    const std::vector<FTypeParamBound>& Bounds,
	    const FRequiresClause& RequiresClause,
	    const std::vector<std::string>& ConcreteTypes,
	    const std::string& DeclarationModulePath,
	    const std::string& DeclarationNamespace,
	    const std::string& DeclarationDisplayName,
	    const FSourceLocation& DeclarationLocation,
	    const FSourceLocation& UseLocation,
	    const std::unordered_map<std::string, std::string>* const EnclosingBindings) const
	{
		CheckAnalysisCancellation();
		FConstraintCheckResult Out;
		Out.Location = UseLocation;
		Out.DeclarationLocation = DeclarationLocation;

		const std::vector<std::string>& ParamNames =
		    TemplateParameters.IsEmpty() ? TypeParams : TemplateParameters.GetNames();

		// Build full bindings map (enclosing + own).
		std::unordered_map<std::string, std::string> Bindings;
		if (EnclosingBindings)
		{
			Bindings = *EnclosingBindings;
		}
		if (ParamNames.size() == ConcreteTypes.size())
		{
			for (std::size_t I = 0; I < ParamNames.size(); ++I)
			{
				Bindings[ParamNames[I]] = ConcreteTypes[I];
			}
		}

		// 1. Check `where` bounds FIRST (spec: check `where` first, then shorthand concept constraints in parameter declaration order, and finally evaluate the trailing `requires` clause).
		if (!Bounds.empty())
		{
			std::vector<std::string> BoundNames;
			std::vector<std::string> BoundArgs;
			for (const auto& Entry : Bindings)
			{
				BoundNames.push_back(Entry.first);
				BoundArgs.push_back(Entry.second);
			}
			if (!SatisfiesTypeParamBounds(BoundNames, Bounds, BoundArgs, DeclarationModulePath))
			{
				Out.Status = EConstraintCheckStatus::Unsatisfied;
				Out.Reason = "'where' constraint not satisfied for '" + DeclarationDisplayName + "'";
				return Out;
			}
		}

		// 2. Check shorthand parameter concepts left-to-right.
		const auto& Params = TemplateParameters.GetParameters();
		for (std::size_t I = 0; I < Params.size(); ++I)
		{
			const auto& Param = Params[I];
			if (Param.ConceptConstraintName.empty())
			{
				continue;
			}
			const auto ArgIt = Bindings.find(Param.Name);
			if (ArgIt == Bindings.end())
			{
				continue;
			}
			std::vector<std::string> ElementsToCheck;
			if (Param.bIsParameterPack || CompilerDetail::IsPackBinding(ArgIt->second))
			{
				if (!CompilerDetail::DecodePackBinding(ArgIt->second, ElementsToCheck))
				{
					Out.Status = EConstraintCheckStatus::HardError;
					Out.Reason = "invalid template parameter pack '" + Param.Name + "' in concept constraint";
					Out.Location = UseLocation;
					return Out;
				}
				// Empty pack satisfies universal concept shorthand vacuously.
				if (ElementsToCheck.empty())
				{
					continue;
				}
			}
			else
			{
				ElementsToCheck.push_back(ArgIt->second);
			}
			for (const std::string& ElementArg : ElementsToCheck)
			{
				LastConstraintFailureDetail.clear();
				FTemplateEvaluationResult Eval = EvaluateConceptReference(
				    Param.ConceptConstraintName,
				    {ElementArg},
				    DeclarationModulePath,
				    DeclarationNamespace,
				    Bindings,
				    UseLocation);
				if (!Eval.Succeeded())
				{
					Out.Status = EConstraintCheckStatus::HardError;
					Out.Reason = Eval.Reason;
					Out.Location = Eval.Location.Line > 0 ? Eval.Location : UseLocation;
					return Out;
				}
				if (Eval.Value.Bits == 0)
				{
					Out.Status = EConstraintCheckStatus::Unsatisfied;
					Out.Reason = "constraint '" + Param.ConceptConstraintName + "<" + Param.Name + ">' (with " +
					    Param.Name + " = " + ElementArg + ") not satisfied for '" + DeclarationDisplayName + "'";
					if (!Eval.Reason.empty())
					{
						Out.Reason += ": " + Eval.Reason;
					}
					const std::string DeclLoc = FormatLocationShort(DeclarationLocation);
					if (!DeclLoc.empty())
					{
						Out.Reason += " [declared at " + DeclLoc + "]";
					}
					return Out;
				}
			}
		}

		// 3. Evaluate trailing `requires (...)` clause.
		if (RequiresClause.Condition)
		{
			LastConstraintFailureDetail.clear();
			FTemplateEvaluationResult Eval = EvaluateTemplateExpression(
			    *RequiresClause.Condition,
			    DeclarationModulePath,
			    Bindings,
			    DeclarationNamespace,
			    false,
			    nullptr,
			    true);
			if (!Eval.Succeeded())
			{
				Out.Status = EConstraintCheckStatus::HardError;
				Out.Reason = "failed to evaluate 'requires' clause '" + RequiresClause.ConditionSource +
				    "' for '" + DeclarationDisplayName + "': " + Eval.Reason;
				Out.Location = Eval.Location.Line > 0 ? Eval.Location : RequiresClause.Location;
				return Out;
			}
			if (!Eval.Value.Type.bBoolean)
			{
				Out.Status = EConstraintCheckStatus::HardError;
				Out.Reason = "'requires' clause condition must have type 'bool', got '" + Eval.Value.Type.Name + "'";
				Out.Location = RequiresClause.Location;
				return Out;
			}
			if (Eval.Value.Bits == 0)
			{
				Out.Status = EConstraintCheckStatus::Unsatisfied;
				Out.Reason = "'requires' constraint '" + RequiresClause.ConditionSource + "' not satisfied for '" +
				    DeclarationDisplayName + "'";
				if (!ConcreteTypes.empty())
				{
					Out.Reason += " with arguments <" + FormatConceptArgumentsForDiagnostic(ConcreteTypes) + ">";
				}
				if (!LastConstraintFailureDetail.empty())
				{
					Out.Reason += ": " + LastConstraintFailureDetail;
				}
				const std::string DeclLoc = FormatLocationShort(DeclarationLocation);
				if (!DeclLoc.empty())
				{
					Out.Reason += " [declared at " + DeclLoc + "]";
				}
				return Out;
			}
		}

		Out.Status = EConstraintCheckStatus::Satisfied;
		return Out;
	}

	bool VeroScriptCompiler::RequireDeclarationConstraints(
	    const FTemplateParameterList& TemplateParameters,
	    const std::vector<std::string>& TypeParams,
	    const std::vector<FTypeParamBound>& Bounds,
	    const FRequiresClause& RequiresClause,
	    const std::vector<std::string>& ConcreteTypes,
	    const std::string& DeclarationModulePath,
	    const std::string& DeclarationNamespace,
	    const std::string& DeclarationDisplayName,
	    const FSourceLocation& DeclarationLocation,
	    const FSourceLocation& UseLocation,
	    const std::unordered_map<std::string, std::string>* const EnclosingBindings)
	{
		// 1. Check `where` bounds with full `where` diagnostics first!
		if (!Bounds.empty())
		{
			std::vector<std::string> BoundNames;
			std::vector<std::string> BoundArgs;
			if (EnclosingBindings)
			{
				for (const auto& Entry : *EnclosingBindings)
				{
					BoundNames.push_back(Entry.first);
					BoundArgs.push_back(Entry.second);
				}
			}
			const std::vector<std::string>& ParamNames =
			    TemplateParameters.IsEmpty() ? TypeParams : TemplateParameters.GetNames();
			for (std::size_t I = 0; I < ParamNames.size() && I < ConcreteTypes.size(); ++I)
			{
				BoundNames.push_back(ParamNames[I]);
				BoundArgs.push_back(ConcreteTypes[I]);
			}
			if (!CheckTypeParamBounds(BoundNames, Bounds, BoundArgs, DeclarationModulePath, UseLocation, "declaration"))
			{
				return false;
			}
		}

		// 2 & 3. Check shorthand concepts + trailing `requires` clause.
		const FConstraintCheckResult Check = CheckDeclarationConstraints(
		    TemplateParameters,
		    TypeParams,
		    {}, // `where` already checked above
		    RequiresClause,
		    ConcreteTypes,
		    DeclarationModulePath,
		    DeclarationNamespace,
		    DeclarationDisplayName,
		    DeclarationLocation,
		    UseLocation,
		    EnclosingBindings);
		if (Check.Status != EConstraintCheckStatus::Satisfied)
		{
			ReportError(Check.Reason, Check.Location.Line > 0 ? Check.Location : UseLocation);
			return false;
		}
		return true;
	}

	bool VeroScriptCompiler::ValidateDeclarationRequiresClause(
	    const FRequiresClause& RequiresClause,
	    const std::string& /*DeclarationModulePath*/,
	    const FSourceLocation& FallbackLocation)
	{
		if (!RequiresClause.Condition)
		{
			return true;
		}
		// Reject top-level or nested requires-expression outside concept definitions.
		if (RequiresClause.Condition->Kind == EExprKind::Requires)
		{
			ReportError("requires-expression is only allowed inside a concept definition",
			    RequiresClause.Location.Line > 0 ? RequiresClause.Location : FallbackLocation);
			return false;
		}
		return true;
	}
} // namespace VeroScript
