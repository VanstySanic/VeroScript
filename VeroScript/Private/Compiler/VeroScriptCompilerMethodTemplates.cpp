// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptMethodKey.h"

namespace VeroScript
{
	const FMethodDecl *VeroScriptCompiler::SpecializeMethodSignature(
		const FMethodDecl &Method, const std::string &Owner, const std::string &DeclModulePath,
		const std::unordered_map<std::string, std::string> &OwnerBindings,
		const std::vector<std::string> &ArgumentTypes, const std::vector<std::string> *ExplicitArguments,
		const std::string *ExpectedReturnType) const
	{
		if (TemplateParameterNames(Method).empty())
		{
			return ExplicitArguments ? nullptr : &Method;
		}
		CheckAnalysisCancellation();
		FFunctionDecl Signature;
		Signature.Name = Method.Name;
		Signature.ModulePath = DeclModulePath;
		Signature.TypeParams = Method.TypeParams;
		Signature.TypeParamDefaults = Method.TypeParamDefaults;
		Signature.TemplateParameters = Method.TemplateParameters;
		Signature.ReturnType = SubstituteTypeNameWith(Method.ReturnType, OwnerBindings);
		Signature.Bounds = Method.Bounds;
		for (auto &Bound : Signature.Bounds)
		{
			Bound.InterfaceTypeName = SubstituteTypeNameWith(Bound.InterfaceTypeName, OwnerBindings);
		}
		for (auto &Default : Signature.TypeParamDefaults)
		{
			Default = SubstituteTypeNameWith(Default, OwnerBindings);
		}
		for (const auto &Parameter : Method.Parameters)
		{
			auto Copy = CloneFunctionParameter(Parameter);
			Copy.TypeName = SubstituteTypeNameWith(Parameter.TypeName, OwnerBindings);
			Signature.Parameters.push_back(std::move(Copy));
		}
		auto InferenceArguments = ArgumentTypes;
		const bool VariadicReference = ExpectedReturnType && IsVariadicParamList(Signature.Parameters);
		std::string VariadicType;
		if (VariadicReference)
		{
			VariadicType = Signature.Parameters.back().TypeName;
			Signature.Parameters.back().TypeName = MakeDynamicArrayTypeName(VariadicType);
			Signature.Parameters.back().bIsVariadic = false;
		}
		if (ExpectedReturnType)
		{
			FFunctionParam Return;
			Return.TypeName = Signature.ReturnType;
			Signature.Parameters.push_back(std::move(Return));
			InferenceArguments.push_back(*ExpectedReturnType);
		}
		std::vector<std::string> Arguments;
		if (!TryInferGenericFunctionTypeParams(Signature, InferenceArguments,
											   ExplicitArguments ? *ExplicitArguments : std::vector<std::string>{},
											   Arguments, &OwnerBindings))
		{
			return nullptr;
		}
		if (ExpectedReturnType)
		{
			Signature.Parameters.pop_back();
		}
		if (VariadicReference)
		{
			Signature.Parameters.back().TypeName = std::move(VariadicType);
			Signature.Parameters.back().bIsVariadic = true;
		}

		auto Bindings = OwnerBindings;
		for (std::size_t Index = 0; Index < TemplateParameterNames(Signature).size(); ++Index)
		{
			Bindings[TemplateParameterNames(Signature)[Index]] = Arguments[Index];
		}
		const auto ConstraintCheck = CheckDeclarationConstraints(
		    Method.TemplateParameters,
		    Method.TypeParams,
		    Signature.Bounds,
		    Method.RequiresClause,
		    Arguments,
		    DeclModulePath,
		    Owner.rfind('.') == std::string::npos ? std::string{} : Owner.substr(0, Owner.rfind('.')),
		    Owner + "::" + Method.Name,
		    Method.Location,
		    CurrentEmitLocation,
		    &OwnerBindings);
		if (ConstraintCheck.Status == EConstraintCheckStatus::HardError)
		{
			const_cast<VeroScriptCompiler *>(this)->ReportError(
			    ConstraintCheck.Reason,
			    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : CurrentEmitLocation);
			return nullptr;
		}
		if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
		{
			return nullptr;
		}

		auto SymbolicBindings = OwnerBindings;
		for (std::size_t Index = 0; Index < TemplateParameterNames(Method).size(); ++Index)
		{
			SymbolicBindings[TemplateParameterNames(Method)[Index]] = "__template_parameter_" + std::to_string(Index);
		}
		auto DeclarationPatterns = CanonicalMethodParamTypeNames(Method, DeclModulePath, SymbolicBindings);
		for (const auto &Parameter : Method.TemplateParameters.GetParameters())
		{
			DeclarationPatterns.push_back(
				Parameter.Kind == ETemplateParameterKind::Type
					? "$type"
					: "$value:" + QualifyTypeName(SubstituteTypeNameWith(Parameter.ValueTypeName, SymbolicBindings),
												  DeclModulePath));
		}
		const std::string DeclarationKey = Method.Name + "$template" + std::to_string(Arguments.size()) +
										   (Method.bIsConst ? "$const" : "") +
										   EncodeMethodParamSuffix(DeclarationPatterns);
		const std::string Key = MangleGenericInstanceName(Owner + "::" + DeclarationKey, Arguments);
		const auto Existing = MethodSpecializations.find(Key);
		if (Existing != MethodSpecializations.end())
		{
			return Existing->second.Signature.get();
		}
		if (MethodSpecializations.size() >= 4096)
		{
			ReportError("method template specialization limit exceeded", Method.Location);
			return nullptr;
		}
		FMethodSpecialization Instance;
		Instance.Declaration = &Method;
		Instance.ModulePath = DeclModulePath;
		Instance.Bindings = std::move(Bindings);
		Instance.Signature = std::make_unique<FMethodDecl>();
		auto &Closed = *Instance.Signature;
		Closed.TypeParams = Method.TypeParams;
		Closed.TypeParamDefaults = Method.TypeParamDefaults;
		Closed.TemplateParameters = Method.TemplateParameters;
		Closed.Name = MangleGenericInstanceName(DeclarationKey, Arguments);
		Closed.ReturnType = SubstituteTypeNameWith(Signature.ReturnType, Instance.Bindings);
		if (CompilerDetail::HasParameterPackInParams(Signature.Parameters))
		{
			std::string PackErr;
			if (!CompilerDetail::ExpandFunctionParameterList(
			        Signature.Parameters, Instance.Bindings,
			        [this](const std::string &T, const std::unordered_map<std::string, std::string> &S)
			        {
				        return SubstituteTypeNameWith(T, S);
			        },
			        Closed.Parameters, Instance.Bindings, PackErr))
			{
				return nullptr;
			}
		}
		else
		{
			Closed.Parameters = std::move(Signature.Parameters);
			for (auto &Parameter : Closed.Parameters)
			{
				Parameter.TypeName = SubstituteTypeNameWith(Parameter.TypeName, Instance.Bindings);
			}
		}
		Closed.Access = Method.Access;
		Closed.bIsStatic = Method.bIsStatic;
		Closed.bIsConst = Method.bIsConst;
		Closed.bConstexpr = Method.bConstexpr;
		Closed.bDeleted = Method.bDeleted;
		Closed.DeclMeta = Method.DeclMeta;
		Closed.Location = Method.Location;
		const FMethodDecl *Result = Instance.Signature.get();
		MethodSpecializations.emplace(Key, std::move(Instance));
		MethodSpecializationKeys.emplace(Result, Key);
		return Result;
	}

	bool VeroScriptCompiler::EnsureMethodSpecialization(const FMethodDecl &Method, const std::string &Owner,
														const FSourceLocation &Location)
	{
		const auto Key = MethodSpecializationKeys.find(&Method);
		if (Key == MethodSpecializationKeys.end())
		{
			return true;
		}
		const auto &Instance = MethodSpecializations.at(Key->second);
		const auto &Declaration = *Instance.Declaration;
		if (bInRequiresProbe)
		{
			return !Declaration.bDeleted;
		}
		const std::string Name = MakeMethodFunctionName(
			Owner, Method.Name, CanonicalMethodParamTypeNames(Method, Instance.ModulePath, {}), Method.bIsConst);
		if (Module->FunctionIndices.count(Name) != 0)
		{
			// CompileFunction publishes its signature before the body, allowing recursion.
			return true;
		}
		if (!Declaration.Body)
		{
			ReportError("template method has no definition: " + Declaration.Name, Location);
			return false;
		}
		std::string Linkage;
		std::uint16_t OwnerIndex = static_cast<std::uint16_t>(-1);
		if (!EnsureStructTypeResolved(Owner, Linkage, &OwnerIndex, Location) &&
			!EnsureInterfaceTypeResolved(Owner, Linkage, &OwnerIndex, Location))
		{
			ReportError("template method owner could not be resolved: " + Owner, Location);
			return false;
		}
		if (InstantiatingGenerics.size() >= 64)
		{
			ReportError("template instantiation nesting limit exceeded", Location);
			return false;
		}
		InstantiatingGenerics.insert(Name);

		struct FInstantiationScope
		{
			~FInstantiationScope()
			{
				Instances.erase(Name);
			}

			std::unordered_set<std::string> &Instances;
			const std::string &Name;
		} InstantiationScope{InstantiatingGenerics, Name};

		if (IsInterfaceTypeName(Owner))
		{
			OwnerIndex = static_cast<std::uint16_t>(-1);
		}
		std::vector<std::string> BoundConcreteTypes;
		BoundConcreteTypes.reserve(Instance.Bindings.size());
		for (const auto& Entry : Instance.Bindings)
		{
			BoundConcreteTypes.push_back(Entry.second);
		}
		const FNativeTypeArgumentScope NativeArguments(*this, BoundConcreteTypes, Instance.ModulePath);
		const auto PreviousBindings = ActiveTypeSubst;
		const auto PreviousInterface = CurrentInterfaceOwnerLinkage;
		ActiveTypeSubst = Instance.Bindings;
		CurrentInterfaceOwnerLinkage = IsInterfaceTypeName(Owner) ? Owner : std::string{};
		std::vector<FFunctionParam> ExpandedParams;
		const std::vector<FFunctionParam> *CompileParams = &Declaration.Parameters;
		std::unique_ptr<FBlockStmt> ExpandedBody;
		const FBlockStmt *CompileBody = Declaration.Body.get();
		if (CompilerDetail::HasAnyPackInBindings(ActiveTypeSubst) ||
		    CompilerDetail::HasParameterPackInParams(Declaration.Parameters))
		{
			std::string PackErr;
			if (!CompilerDetail::ExpandFunctionParameterList(
			        Declaration.Parameters, ActiveTypeSubst,
			        [this](const std::string &T, const std::unordered_map<std::string, std::string> &S)
			        {
				        return SubstituteTypeNameWith(T, S);
			        },
			        ExpandedParams, ActiveTypeSubst, PackErr))
			{
				ActiveTypeSubst = PreviousBindings;
				CurrentInterfaceOwnerLinkage = PreviousInterface;
				ReportError(PackErr, Location);
				return false;
			}
			CompileParams = &ExpandedParams;
			CompilerDetail::FPackExpansionCallbacks Callbacks;
			Callbacks.SubstituteType = [this](const std::string &T, const std::unordered_map<std::string, std::string> &S)
			{
				return SubstituteTypeNameWith(T, S);
			};
			Callbacks.TryEvalConstexprBool = [this, &Instance, &Owner](const FExpr &Cond, const std::unordered_map<std::string, std::string> &S) -> std::optional<bool>
			{
				const auto Res = EvaluateTemplateExpression(
				    Cond, Instance.ModulePath, S,
				    Owner.rfind('.') == std::string::npos ? std::string{} : Owner.substr(0, Owner.rfind('.')),
				    false, nullptr, true);
				if (Res.Succeeded() && Res.Value.Type.bBoolean)
				{
					return Res.Value.Bits != 0;
				}
				return std::nullopt;
			};
			Callbacks.ReportError = [this](const std::string &Message, const FSourceLocation &ErrLoc)
			{
				ReportError(Message, ErrLoc);
			};
			bool bBodyOk = true;
			ExpandedBody = CompilerDetail::ExpandPackSyntaxInBlock(*Declaration.Body, ActiveTypeSubst, Callbacks, bBodyOk);
			if (!bBodyOk || !ExpandedBody)
			{
				ActiveTypeSubst = PreviousBindings;
				CurrentInterfaceOwnerLinkage = PreviousInterface;
				return false;
			}
			CompileBody = ExpandedBody.get();
		}
		const bool Result =
			CompileFunction(Name, Declaration.ReturnType, *CompileParams, *CompileBody, !Method.bIsStatic,
							Method.bIsStatic ? 0 : OwnerIndex, Instance.ModulePath, Declaration.Location, false,
							nullptr, Method.bIsConst, &Declaration.DeclMeta, nullptr, false, Declaration.bConstexpr);
		ActiveTypeSubst = PreviousBindings;
		CurrentInterfaceOwnerLinkage = PreviousInterface;
		return Result;
	}
} // namespace VeroScript
