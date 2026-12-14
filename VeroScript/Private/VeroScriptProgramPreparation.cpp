// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptProgramPreparation.h"
#include "ExecutionSupport/VeroScriptSha256.h"
#include "ConstantEvaluation/VeroScriptConstantRequest.h"
#include "ConstantEvaluation/VeroScriptConstantBranches.h"
#include "VeroScriptTemplateQuery.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptLexer.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptModuleAnalysisInternal.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptNamespaceLookup.h"
#include "VeroScriptParser.h"
#include "Parser/VeroScriptParserLookup.h"
#include "VeroScriptRuntime.h"
#include "Processing/VeroScriptSourceMetadataIO.h"
#include "Processing/VeroScriptProcessingSession.h"
#include "VeroScriptScriptCompileExtensions.h"
#include "Parser/VeroScriptParserDetail.h"
#include "TypeSupport/VeroScriptScopedTypeEnvironments.h"
#include "TypeSupport/VeroScriptTypeMemberBinding.h"
#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace VeroScript
{
	struct FProgramPreparationAccess
	{
		FProgramPreparationAccess(const FProgram& P, const std::vector<FNativeFunction>* N,
		    const IHostBindingCatalog* B)
		    : ImportIndex(P.Imports)
		{
			Bindings = B;
			Compiler.ResetCompilationState(P, N, B, ImportIndex);
			Compiler.RegisterBuiltinTemplates(P);
			for (const auto& A : P.TypeAliases)
			{
				if (!Compiler.ConstantBranchState->Includes(A.Scope.ScopeId))
				{
					continue;
				}
				VeroScriptCompiler::FUserTypeAlias Info;
				Info.TargetTypeName = A.TypeName;
				Info.ModulePath = A.ModulePath;
				Info.EnclosingParameterNames = EnclosingTemplateParameterNames(A.Scope);
				Info.bExported = A.bExported;
				Compiler.UserTypeAliases.emplace(A.Name, std::move(Info));
			}
			for (const auto& E : P.Enums)
			{
				Compiler.EnumTypeNames.insert(E.Name);
				Compiler.EnumTypeNames.insert(Compiler.GetSymbolLinkageName(E.ModulePath, E.bExported, E.Name));
			}
			Compiler.bInPureSignatureQuery = true;
		}

		std::string Linkage(const std::string& Name, const std::string& Module, bool Exported)
		{
			return Compiler.GetSymbolLinkageName(Module, Exported, Name);
		}
		const FConceptDecl* FindConcept(std::string_view Name, const std::string& Module, const std::string& Namespace) const
		{
			return Compiler.FindConceptDecl(Name, Module, Namespace);
		}
		void RefreshDeclarationIndexes()
		{
			Compiler.IndexSourceDeclarations(*Compiler.ActiveProgram);
		}
		void RefreshConditionalScopes()
		{
			Compiler.ConstantBranchState = std::make_shared<FConstantBranchState>(*Compiler.ActiveProgram);
		}
		bool IncludesScope(std::string_view Scope) const
		{
			return Compiler.ConstantBranchState->Includes(Scope);
		}

		std::string InheritanceKey(const std::string& T, const std::string& Module,
		    const std::string& Namespace)
		{
			Compiler.CurrentModulePath = Module;
			Compiler.CurrentNamespacePrefix = Namespace;
			auto Normalized = Compiler.NormalizeTypeAlias(T, Module);
			std::string Base;
			std::vector<std::string> Args;
			if (!Compiler.SplitUserGenericTypeApp(Normalized, Base, Args))
			{
				Base = Normalized;
			}

			return Compiler.ResolveTypeLinkageName(Base, Module, Args.size()) + '\x1F' +
			    std::to_string(Args.size());
		}

		std::string FunctionKey(const FFunctionDecl& F)
		{
			Compiler.CurrentModulePath = F.ModulePath;
			const auto Dot = F.Name.rfind('.');
			Compiler.CurrentNamespacePrefix = Dot == std::string::npos ? "" : F.Name.substr(0, Dot);
			return Compiler.MakeFreeFunctionLinkageName(F);
		}

		std::string Type(const std::string& T, const std::string& Module, const std::string& Namespace)
		{
			Compiler.CurrentModulePath = Module;
			Compiler.CurrentNamespacePrefix = Namespace;
			return Compiler.QualifyTypeName(Compiler.NormalizeTypeAlias(T, Module), Module);
		}

		std::string ConversionType(const std::string& T, const std::string& Module, const std::string& Namespace)
		{
			return Compiler.CanonicalTypeNameForCoercion(Type(T, Module, Namespace));
		}

		bool ValidateTemplateDeclarations(FProgram& Program)
		{
			// Defaults are checked before the runtime module and interface tables
			// exist. Validate signatures without attempting runtime type layouts.
			struct FRestoreModule
			{
				~FRestoreModule()
				{
					Destination = std::move(Original);
				}
				std::unique_ptr<FBytecodeModule>& Destination;
				std::unique_ptr<FBytecodeModule> Original;
			} RestoreModule{Compiler.Module, std::move(Compiler.Module)};

			const auto Check = [&](FTemplateParameterList& Parameters,
			                       std::vector<std::string>& TypeParams,
			                       std::vector<std::string>& TypeParamDefaults,
			                       const std::string& Module,
			                       std::unordered_map<std::string, std::string> Bindings)
			{
				bool Defaulted = false;
				Compiler.CurrentModulePath = Module;
				// First resolve any deferred shorthand parameters now that all declarations
				// (including processor-generated enums/types/concepts) are present.
				bool bModifiedParams = false;
				auto MutableParams = Parameters.GetParameters();
				std::unordered_map<std::string, std::string> DisambigBindings = Bindings;
				for (std::size_t Index = 0; Index < Parameters.GetEnclosingCount(); ++Index)
				{
					const auto& EnclosingParam = MutableParams[Index];
					if (EnclosingParam.Kind == ETemplateParameterKind::Type)
					{
						DisambigBindings.emplace(EnclosingParam.Name, "@type_parameter_" + EnclosingParam.Id);
					}
				}
				for (std::size_t Index = 0; Index < MutableParams.size(); ++Index)
				{
					auto& Param = MutableParams[Index];
					if (!Param.bPendingShorthandDisambiguation)
					{
						DisambigBindings.emplace(Param.Name, Param.Kind == ETemplateParameterKind::Type ? "@type_parameter_" + std::to_string(Index) : "@dependent-value:" + Param.ValueTypeName);
						continue;
					}
					Compiler.CurrentNamespacePrefix = Param.Namespace;
					std::string AmbiguousConcept;
					const FConceptDecl* const Concept = Compiler.FindConceptDecl(
					    Param.PendingLeadingName, Module, Param.Namespace, &AmbiguousConcept);
					if (!AmbiguousConcept.empty())
					{
						Compiler.ReportError(AmbiguousConcept, Param.Location);
						return false;
					}
					FTemplateValueType DummyValType;
					const bool bIsValueType = Compiler.ResolveTemplateValueType(Param.PendingLeadingName, Module, DisambigBindings, DummyValType);
					const std::string QualifiedLead = Compiler.QualifyTypeName(
					    Compiler.NormalizeTypeAlias(Param.PendingLeadingName, Module), Module);
					const bool bIsAnyType = bIsValueType ||
					    Compiler.IsClassOrStructType(QualifiedLead) ||
					    Compiler.IsInterfaceTypeName(QualifiedLead) ||
					    Compiler.FindEnumDeclaration(QualifiedLead) != nullptr;
					if (Concept && bIsAnyType)
					{
						Compiler.ReportError(
						    "ambiguous template parameter constraint/type '" + Param.PendingLeadingName +
						        "': matches both concept '" + Concept->Name + "' and a visible type; qualify explicitly",
						    Param.Location);
						return false;
					}
					if (!Concept && !bIsAnyType)
					{
						Compiler.ReportError(
						    "unknown concept or value type '" + Param.PendingLeadingName + "' in template parameter",
						    Param.Location);
						return false;
					}
					if (!Concept && bIsValueType)
					{
						Param.Kind = ETemplateParameterKind::Value;
						Param.ValueTypeName = Param.PendingLeadingName;
						Param.DefaultTypeName.clear();
						Param.bPendingShorthandDisambiguation = false;
						if (!Param.PendingDefaultSource.empty())
						{
							Param.DefaultSource = Param.PendingDefaultSource;
							VeroScriptLexer DefLexer(Param.DefaultSource, Module);
							VeroScriptParser DefParser(DefLexer.Tokenize(), Module, &Program);
							std::vector<std::string> ActiveT;
							for (const auto& KV : DisambigBindings) ActiveT.push_back(KV.first);
							Param.DefaultValue = DefParser.ParseExpressionFragment(Param.Namespace, ActiveT);
							if (!Param.DefaultValue || DefParser.HasError())
							{
								Compiler.ReportError("invalid template value default: " + DefParser.GetError().Message, Param.PendingDefaultLocation);
								return false;
							}
						}
						bModifiedParams = true;
					}
					else if (!Concept && bIsAnyType)
					{
						Compiler.ReportError(
						    "template value parameter requires an integral, bool, or enum type (if '" +
						        Param.PendingLeadingName + "' is an interface, use 'where " + Param.Name +
						        " : " + Param.PendingLeadingName + "')",
						    Param.Location);
						return false;
					}
					else
					{
						Param.Kind = ETemplateParameterKind::Type;
						Param.ConceptConstraintName = Param.PendingLeadingName;
						Param.bPendingShorthandDisambiguation = false;
						bModifiedParams = true;
					}
					DisambigBindings.emplace(Param.Name, Param.Kind == ETemplateParameterKind::Type ? "@type_parameter_" + std::to_string(Index) : "@dependent-value:" + Param.ValueTypeName);
				}
				if (bModifiedParams)
				{
					const std::size_t Enclosing = Parameters.GetEnclosingCount();
					Parameters.Assign(std::move(MutableParams), Enclosing);
					TypeParams.clear();
					TypeParamDefaults.clear();
					for (std::size_t I = Enclosing; I < Parameters.GetParameters().size(); ++I)
					{
						const auto& P = Parameters.GetParameters()[I];
						if (P.Kind == ETemplateParameterKind::Type)
						{
							TypeParams.push_back(P.Name);
							TypeParamDefaults.push_back(P.DefaultTypeName);
						}
					}
				}
				// Captured environments are already bound as a whole, independently
				// of the local declaration's own left-to-right parameter list.
				for (std::size_t Index = 0; Index < Parameters.GetEnclosingCount(); ++Index)
				{
					const auto& Parameter = Parameters.GetParameters()[Index];
					if (Parameter.Kind == ETemplateParameterKind::Type)
					{
						Bindings.emplace(Parameter.Name, "@type_parameter_" + Parameter.Id);
					}
				}
				for (std::size_t Index = 0; Index < Parameters.GetParameters().size(); ++Index)
				{
					CheckAnalysisCancellation();
					const auto& Parameter = Parameters.GetParameters()[Index];
					Compiler.CurrentNamespacePrefix = Parameter.Namespace;
					if (!Parameter.ConceptConstraintName.empty())
					{
						std::string AmbiguousConcept;
						const FConceptDecl* const Concept = Compiler.FindConceptDecl(
						    Parameter.ConceptConstraintName, Module, Parameter.Namespace, &AmbiguousConcept);
						if (!AmbiguousConcept.empty())
						{
							Compiler.ReportError(AmbiguousConcept, Parameter.Location);
							return false;
						}
						if (!Concept)
						{
							Compiler.ReportError(
							    "unknown concept '" + Parameter.ConceptConstraintName + "' in template parameter",
							    Parameter.Location);
							return false;
						}
						const auto& CParams = Concept->TemplateParameters.GetParameters();
						if (CParams.empty() || CParams.front().Kind != ETemplateParameterKind::Type)
						{
							Compiler.ReportError(
							    "concept '" + Concept->Name + "' cannot be used as a type parameter shorthand because its first parameter is a value parameter; use a trailing 'requires " +
							        Parameter.ConceptConstraintName + "<...>' clause",
							    Parameter.Location);
							return false;
						}
						for (std::size_t CI = 1; CI < CParams.size(); ++CI)
						{
							if (!CParams[CI].HasDefault())
							{
								Compiler.ReportError(
								    "concept '" + Concept->Name + "' requires additional arguments without defaults and cannot be used as a type parameter shorthand; use a trailing 'requires " +
								        Parameter.ConceptConstraintName + "<...>' clause",
								    Parameter.Location);
								return false;
							}
						}
					}
					if (Index >= Parameters.GetEnclosingCount() && Bindings.count(Parameter.Name))
					{
						Compiler.ReportError("template parameter shadows an enclosing parameter", Parameter.Location);
						return false;
					}
					if (Index >= Parameters.GetEnclosingCount())
					{
						if (Defaulted && !Parameter.HasDefault())
						{
							Compiler.ReportError("a required template parameter cannot follow a defaulted parameter", Parameter.Location);
							return false;
						}
						Defaulted = Defaulted || Parameter.HasDefault();
					}
					const auto Dependent = [&](const std::string& Text)
					{
						return std::any_of(Bindings.begin(), Bindings.end(), [&](const auto& Binding)
						{
							return ParserDetail::TypeMentionsParam(Text, Binding.first);
						});
					};
					FTemplateValueType Type;
					const bool DependentType = Parameter.Kind == ETemplateParameterKind::Value && Dependent(Parameter.ValueTypeName);
					if (Parameter.Kind == ETemplateParameterKind::Value && !DependentType && !Compiler.ResolveTemplateValueType(Parameter.ValueTypeName, Module, Bindings, Type))
					{
						Compiler.ReportError("template value parameter requires an integral, bool, or enum type", Parameter.Location);
						return false;
					}
					if (Parameter.HasDefault())
					{
						if (Parameter.Kind == ETemplateParameterKind::Type)
						{
							if (!Dependent(Parameter.DefaultTypeName) && Compiler.NormalizeTypeAlias(Compiler.QualifyTypeName(Parameter.DefaultTypeName, Module)) != "void" && !Compiler.ValidateFieldTypeName(Parameter.DefaultTypeName, Parameter.Location))
							{
								if (!Compiler.HasError())
								{
									Compiler.ReportErrorId("diag.template.invalid_type_default", Parameter.Location,
									    {Parameter.Name, Parameter.DefaultTypeName});
								}
								return false;
							}
						}
						else
						{
							auto Result = Compiler.EvaluateTemplateSource(Parameter.DefaultSource, Module,
							    Bindings, Parameter.Location, &Parameter.Namespace, false);
							if (Result.Succeeded() && !DependentType)
							{
								Result = ConvertTemplateConstant(Result.Value, Type, false, Parameter.Location);
							}
							if (!Result.Succeeded() && Result.Status != ETemplateEvaluationStatus::Dependent)
							{
								Compiler.ReportError("invalid template default for '" + Parameter.Name + "': " + Result.Reason, Parameter.Location);
								return false;
							}
						}
					}
					Bindings.emplace(Parameter.Name, Parameter.Kind == ETemplateParameterKind::Type ? "@type_parameter_" + std::to_string(Index) : "@dependent-value:" + Parameter.ValueTypeName);
				}
				return true;
			};
			const auto Types = [&](auto& Declarations)
			{
				for (auto& Declaration : Declarations)
				{
					if (!Compiler.ConstantBranchState->Includes(Declaration.Scope.ScopeId))
					{
						continue;
					}
					if (!Check(Declaration.TemplateParameters, Declaration.TypeParams, Declaration.TypeParamDefaults, Declaration.ModulePath, {})) return false;
					std::unordered_map<std::string, std::string> Owner;
					for (const auto& Parameter : Declaration.TemplateParameters.GetParameters())
					{
						Owner.emplace(Parameter.Name, Parameter.Kind == ETemplateParameterKind::Type ? "@type_parameter_" + Parameter.Id : "@dependent-value:" + Parameter.ValueTypeName);
					}
					for (auto& Method : Declaration.Methods)
					{
						if (!Check(Method.TemplateParameters, Method.TypeParams, Method.TypeParamDefaults, Declaration.ModulePath, Owner)) return false;
						if (!TemplateParameterNames(Method).empty())
						{
							auto Names = Declaration.TypeParams;
							Names.insert(Names.end(), Method.TypeParams.begin(), Method.TypeParams.end());
							auto Records = Declaration.TemplateParameters.GetParameters();
							const auto& Own = Method.TemplateParameters.GetParameters();
							Records.insert(Records.end(), Own.begin(), Own.end());
							FTemplateParameterList Schema;
							Schema.Assign(std::move(Records));
							if (!Compiler.ValidateTypeParamBoundDeclarations(Names, Method.Bounds,
							        Declaration.ModulePath, Method.Location, "method", &Schema))
							{
								return false;
							}
						}
					}
				}
				return true;
			};
			if (!Types(Program.Classes) || !Types(Program.Structs) || !Types(Program.Interfaces)) return false;
			for (auto& Function : Program.Functions)
			{
				if (!Check(Function.TemplateParameters, Function.TypeParams, Function.TypeParamDefaults, Function.ModulePath, {})) return false;
			}
			return !Compiler.HasError();
		}

		void SetQueryContext(const std::string& Module, const std::string& Namespace)
		{
			Compiler.CurrentModulePath = Module;
			Compiler.CurrentNamespacePrefix = Namespace;
			Compiler.Diagnostics.clear();
			Compiler.bHasError = false;
			Compiler.Error = {};
		}

		bool QueryExpressionType(const FExpr& Expression, std::string& Type)
		{
			return Compiler.TryResolveExprTypeName(Expression, Type);
		}

		std::string QueryTypeSpelling(const std::string& Type, unsigned Depth = 0)
		{
			CheckAnalysisCancellation();
			if (Depth >= 64)
			{
				return {};
			}
			for (const auto Prefix : {"const ", "ref ", "lvalue "})
			{
				if (Type.rfind(Prefix, 0) == 0)
				{
					return std::string(Prefix) +
					    QueryTypeSpelling(Type.substr(std::char_traits<char>::length(Prefix)), Depth + 1);
				}
			}
			// Function components may each contain a private module linkage. Strip
			// those inside the parameter/result types, preserving the fn structure.
			std::vector<std::string> Parameters;
			std::string ReturnType;
			if (Runtime::ParseFunctionType(Type, Parameters, ReturnType))
			{
				for (auto& Parameter : Parameters)
				{
					Parameter = QueryTypeSpelling(Parameter, Depth + 1);
					if (Parameter.empty()) return {};
				}
				ReturnType = QueryTypeSpelling(ReturnType, Depth + 1);
				return ReturnType.empty() ? std::string{} : Runtime::MakeFunctionTypeName(Parameters, ReturnType);
			}
			// Encoded values preserve enum identity and exact signed/unsigned width.
			if (Type.rfind("@value:", 0) == 0)
			{
				return Type;
			}
			std::string Head;
			std::vector<std::string> Args;
			// Builtin containers can contain private module linkages too. Split
			// their arguments before stripping a linkage from the outer head.
			const bool bContainer = Runtime::IsDynamicArrayTypeName(Type) || Runtime::IsCommonContainerTypeName(Type);
			const auto Open = Type.find('<');
			if (bContainer && Open != std::string::npos && Type.back() == '>')
			{
				Head = Type.substr(0, Open);
				Args = Compiler.SplitTopLevelDelimited(Type.substr(Open + 1, Type.size() - Open - 2), ',');
			}
			else if (!Compiler.SplitUserGenericTypeApp(Type, Head, Args))
			{
				Head = Compiler.GenericTemplateBaseLinkage(Type);
				if (!Head.empty())
				{
					Args = Compiler.DecodeGenericConcreteTypes(Type);
				}
				else
				{
					Head = Type;
				}
			}
			const auto Unit = Head.find('\x1f');
			if (Unit != std::string::npos)
			{
				Head.erase(0, Unit + 1);
			}
			if (Args.empty())
			{
				return Head;
			}
			Head += '<';
			for (std::size_t Index = 0; Index < Args.size(); ++Index)
			{
				if (Index)
				{
					Head += ',';
				}
				Head += QueryTypeSpelling(Args[Index], Depth + 1);
			}
			return Head + '>';
		}

		std::string QueryReturnType(const std::string& Owner, const std::string& Name,
		    const std::vector<std::string>& Arguments, const std::vector<std::string>* Explicit,
		    bool ReceiverIsConst, bool StaticOnly)
		{
			CheckAnalysisCancellation();
			if (Name.empty() || Arguments.size() > 65536)
			{
				return {};
			}
			struct FPureQueryGuard
			{
				bool& Flag;
				bool Previous;
				~FPureQueryGuard() { Flag = Previous; }
			} PureGuard{Compiler.bInPureSignatureQuery, Compiler.bInPureSignatureQuery};
			Compiler.bInPureSignatureQuery = true;

			std::vector<std::string> Types;
			for (const auto& Argument : Arguments)
			{
				Types.push_back(Argument.empty() ? Argument
				                                 : Compiler.QualifyTypeName(Argument, Compiler.CurrentModulePath));
			}
			if (!Owner.empty())
			{
				const FMethodDecl* Method = nullptr;
				std::string DeclOwner;
				bool bAmbiguous = false;
				if (!Compiler.ResolveMethodForCall(Compiler.QualifyTypeName(Owner, Compiler.CurrentModulePath), Name,
				        Types, DeclOwner, Method, {}, false, false, &bAmbiguous, ReceiverIsConst,
				        Explicit) ||
				    bAmbiguous || !Method || Method->bDeleted || (StaticOnly && !Method->bIsStatic))
				{
					return {};
				}
				std::unordered_map<std::string, std::string> TypeBindings;
				Compiler.TryBuildGenericOwnerSubst(DeclOwner, TypeBindings, {});
				const auto Module = Compiler.ResolveOwnerModulePath(DeclOwner);
				std::string ResolvedReturn;
				if (!Compiler.ResolveMethodReturnType(*Method, DeclOwner, Module, TypeBindings, ResolvedReturn, false) ||
				    ResolvedReturn.empty())
				{
					return {};
				}
				return QueryTypeSpelling(ResolvedReturn);
			}
			const FFunctionDecl* Function = nullptr;
			std::vector<std::string> Concrete;
			bool bAmbiguous = false;
			if (Explicit != nullptr)
			{
				Function = Compiler.FindGenericFreeFunctionDecl(
				    Name, Compiler.CurrentModulePath, *Explicit, Types, &bAmbiguous);
				if (bAmbiguous || !Function || Function->bDeleted || Compiler.HasError())
				{
					return {};
				}
				if (!Compiler.TryInferGenericFunctionTypeParams(*Function, Types, *Explicit, Concrete))
				{
					return {};
				}
				const auto ConstraintCheck = Compiler.CheckDeclarationConstraints(
				    Function->TemplateParameters,
				    Function->TypeParams,
				    Function->Bounds,
				    Function->RequiresClause,
				    Concrete,
				    Function->ModulePath,
				    Function->Name.rfind('.') == std::string::npos ? std::string{} : Function->Name.substr(0, Function->Name.rfind('.')),
				    Function->Name,
				    Function->Location,
				    {});
				if (ConstraintCheck.Status != VeroScriptCompiler::EConstraintCheckStatus::Satisfied)
				{
					return {};
				}
			}
			else
			{
				Function = Compiler.SelectFreeFunctionOverload(Name, Types, &bAmbiguous, false);
				if (bAmbiguous || Compiler.HasError())
				{
					return {};
				}
				if (!Function)
				{
					Function = Compiler.SelectGenericFreeFunctionOverload(Name, Types, Concrete, &bAmbiguous, false);
					if (bAmbiguous || !Function || Compiler.HasError())
					{
						return {};
					}
				}
			}
			if (!Function || Function->bDeleted)
			{
				return {};
			}
			std::unordered_map<std::string, std::string> TypeBindings;
			const auto& Names = TemplateParameterNames(*Function);
			for (std::size_t Index = 0; Index < Names.size(); ++Index)
			{
				TypeBindings.emplace(Names[Index], Concrete[Index]);
			}
			std::string ResolvedReturn;
			if (!Compiler.ResolveFunctionReturnType(*Function, TypeBindings, ResolvedReturn, false, &Concrete) ||
			    ResolvedReturn.empty())
			{
				return {};
			}
			return QueryTypeSpelling(ResolvedReturn);
		}

		const ModuleVisibility::FImportIndex ImportIndex;
		VeroScriptCompiler Compiler;

		const IHostBindingCatalog* Bindings = nullptr;
	};

	struct FTemplateCallTypeQuery::FState
	{
		FState(const FProgram& P, const IHostBindingCatalog* B, const std::string& Module, const std::string& Namespace)
		    : Access(P, nullptr, B), Module(Module), Namespace(Namespace)
		{
		}

		void ResetContext()
		{
			Access.SetQueryContext(Module, Namespace);
		}

		FProgramPreparationAccess Access;
		std::string Module, Namespace;
	};

	FTemplateCallTypeQuery::FTemplateCallTypeQuery(const FProgram& P, const IHostBindingCatalog* B,
	    const std::string& Module, const std::string& Namespace)
	    : State(std::make_unique<FState>(P, B, Module, Namespace))
	{
	}

	FTemplateCallTypeQuery::~FTemplateCallTypeQuery() = default;

	std::string FTemplateCallTypeQuery::ResolveReturnType(const std::string& Owner, const std::string& Name,
	    const std::vector<std::string>& Arguments,
	    const std::vector<std::string>* Explicit,
	    bool ReceiverIsConst, bool StaticOnly)
	{
		State->ResetContext();
		return State->Access.QueryReturnType(Owner, Name, Arguments, Explicit, ReceiverIsConst, StaticOnly);
	}

	std::string FTemplateCallTypeQuery::ResolveExpressionType(const FExpr& Expression)
	{
		State->ResetContext();
		std::string Type;
		return State->Access.QueryExpressionType(Expression, Type) ? State->Access.QueryTypeSpelling(Type)
		                                                           : std::string{};
	}

	namespace
	{
		std::string NamespaceOf(const std::string& Name)
		{
			const auto Dot = Name.rfind('.');
			return Dot == std::string::npos ? "" : Name.substr(0, Dot);
		}
		FSourceLocation Location(const FAnnotationSourcePosition& P)
		{
			return {P.FileLabel, P.Line, P.Column};
		}
		void Error(std::vector<FScriptError>& D, std::string Message, FSourceLocation L = {})
		{
			FScriptError E;
			E.Message = std::move(Message);
			E.Location = L;
			D.push_back(std::move(E));
		}
		bool HasErrors(const std::vector<FScriptError>& D)
		{
			return std::any_of(D.begin(), D.end(),
			    [](const auto& E)
			{
				return E.Severity == ECompileDiagnosticSeverity::Error;
			});
		}
		void Check(const FAnnotationProcessingOptions& O)
		{
			CheckAnalysisCancellation();
			if (O.CheckCancelled)
			{
				O.CheckCancelled();
			}
		}
		// Length framing makes fingerprints independent of string delimiters.
		void Append(std::string& S, std::string_view V)
		{
			S += std::to_string(V.size()) + ":";
			S.append(V);
		}
		template <class T>
		void AppendNumber(std::string& S, T V)
		{
			Append(S, std::to_string(static_cast<std::uint64_t>(V)));
		}
		std::string HostIdentity(const std::vector<FNativeFunction>* N, const IHostBindingCatalog* B)
		{
			std::string S;
			if (B)
			{
				N = &B->GetNativeFunctions();
			}

			AppendNumber(S, N ? N->size() : 0);
			if (N)
			{
				for (const auto& F : *N)
				{
					Append(S, F.Name);
					AppendNumber(S, F.ReturnType);
					Append(S, F.HostTypeName);
					Append(S, F.ReturnHostTypeName);
					Append(S, F.ReturnElementTypeName);
					Append(S, F.ReturnKeyTypeName);
					Append(S, F.ReturnValueTypeName);
					AppendNumber(S, F.ParamTypes.size());
					for (auto T : F.ParamTypes)
					{
						AppendNumber(S, T);
					}

					for (const auto* V :
					    {&F.ParamHostTypeNames, &F.ParamElementTypeNames, &F.ParamKeyTypeNames,
					        &F.ParamValueTypeNames, &F.TypeParams, &F.ReturnGenericTypeArguments})
					{
						AppendNumber(S, V->size());
						for (const auto& T : *V)
						{
							Append(S, T);
						}
					}
					AppendNumber(S, F.ParamFlags.size());
					for (auto Flag : F.ParamFlags)
					{
						AppendNumber(S, Flag);
					}

					Append(S, F.ScriptReturnTypeName);
					AppendNumber(S, F.bHostStaticMethod);
					AppendNumber(S, F.bGenericHostObjectCast);
					AppendNumber(S, F.ReturnGenericTemplateId);
					AppendNumber(S, F.bHasStructuredTypeDescs);
					AppendNumber(S, reinterpret_cast<std::uintptr_t>(F.Callback));
					AppendNumber(S, reinterpret_cast<std::uintptr_t>(F.UserData));
					Append(S, F.RuntimeReturnTypeName);
					AppendNumber(S, F.RuntimeParamTypeNames.size());
					for (const auto& T : F.RuntimeParamTypeNames)
					{
						Append(S, T);
					}

					std::function<void(const FNativeTypeDesc&, unsigned)> TypeIdentity =
					    [&](const FNativeTypeDesc& T, unsigned Depth)
					{
						if (Depth >= 64)
						{
							throw std::invalid_argument("native type descriptor nesting limit exceeded");
						}

						AppendNumber(S, T.Type);
						Append(S, T.HostTypeName);
						Append(S, T.ElementTypeName);
						Append(S, T.KeyTypeName);
						Append(S, T.ValueTypeName);
						AppendNumber(S, T.TypeArguments.size());
						for (const auto& A : T.TypeArguments)
						{
							TypeIdentity(A, Depth + 1);
						}
					};
					TypeIdentity(F.StructuredReturnType, 0);
					AppendNumber(S, F.StructuredParamTypes.size());
					for (const auto& T : F.StructuredParamTypes)
					{
						TypeIdentity(T, 0);
					}
				}
			}

			if (B)
			{
				// Catalog objects are borrowed and immutable for a preparation task.
				// Retain identity as well as content so a prepared result cannot silently
				// switch to another catalog with different dispatch ownership.
				AppendNumber(S, reinterpret_cast<std::uintptr_t>(B));
				std::string Catalog;
				if (!ExportBindingCatalogJson(*B, Catalog))
				{
					throw std::invalid_argument("cannot fingerprint host catalog");
				}

				Append(S, Catalog);
				for (const auto& T : B->GetGenericTypeTemplates())
				{
					AppendNumber(S, T.Id.Value);
					Append(S, T.Name);
					AppendNumber(S, T.Arity);
					AppendNumber(S, reinterpret_cast<std::uintptr_t>(T.Instantiate));
					AppendNumber(S, reinterpret_cast<std::uintptr_t>(T.UserData));
				}
				for (const auto& T : B->GetTypes())
				{
					Append(S, T.Name);
					AppendNumber(S, T.Kind);
					AppendNumber(S, T.bInheritable);
					for (const auto& M : T.Members)
					{
						Append(S, M.Name);
						AppendNumber(S, M.Kind);
						AppendNumber(S, M.ReturnType);
						for (auto P : M.ParamTypes)
						{
							AppendNumber(S, P);
						}
					}
				}
				for (const auto& A : B->GetTypeAliases())
				{
					Append(S, A.Name);
					Append(S, A.TargetTypeName);
				}
			}
			return S;
		}
		std::string SemanticHostIdentity(const std::vector<FNativeFunction>* N, const IHostBindingCatalog* B)
		{
			std::string S;
			Append(S, "vs-semantic-host-v1");
			if (B)
			{
				N = &B->GetNativeFunctions();
			}

			AppendNumber(S, N ? N->size() : 0);
			if (N)
			{
				for (const auto& F : *N)
				{
					Append(S, F.Name);
					AppendNumber(S, F.ReturnType);
					Append(S, F.HostTypeName);
					Append(S, F.ReturnHostTypeName);
					Append(S, F.ReturnElementTypeName);
					Append(S, F.ReturnKeyTypeName);
					Append(S, F.ReturnValueTypeName);
					AppendNumber(S, F.ParamTypes.size());
					for (auto T : F.ParamTypes)
					{
						AppendNumber(S, T);
					}

					for (const auto* V :
					    {&F.ParamHostTypeNames, &F.ParamElementTypeNames, &F.ParamKeyTypeNames,
					        &F.ParamValueTypeNames, &F.TypeParams, &F.ReturnGenericTypeArguments})
					{
						AppendNumber(S, V->size());
						for (const auto& T : *V)
						{
							Append(S, T);
						}
					}
					AppendNumber(S, F.ParamFlags.size());
					for (auto Flag : F.ParamFlags)
					{
						AppendNumber(S, Flag);
					}

					Append(S, F.ScriptReturnTypeName);
					AppendNumber(S, F.bHostStaticMethod);
					AppendNumber(S, F.bGenericHostObjectCast);
					AppendNumber(S, F.ReturnGenericTemplateId);
					AppendNumber(S, F.bHasStructuredTypeDescs);
					AppendNumber(S, F.Callback != nullptr ? 1u : 0u);
					Append(S, F.RuntimeReturnTypeName);
					AppendNumber(S, F.RuntimeParamTypeNames.size());
					for (const auto& T : F.RuntimeParamTypeNames)
					{
						Append(S, T);
					}

					std::function<void(const FNativeTypeDesc&, unsigned)> TypeIdentity =
					    [&](const FNativeTypeDesc& T, unsigned Depth)
					{
						if (Depth >= 64)
						{
							throw std::invalid_argument("native type descriptor nesting limit exceeded");
						}

						AppendNumber(S, T.Type);
						Append(S, T.HostTypeName);
						Append(S, T.ElementTypeName);
						Append(S, T.KeyTypeName);
						Append(S, T.ValueTypeName);
						AppendNumber(S, T.TypeArguments.size());
						for (const auto& A : T.TypeArguments)
						{
							TypeIdentity(A, Depth + 1);
						}
					};
					TypeIdentity(F.StructuredReturnType, 0);
					AppendNumber(S, F.StructuredParamTypes.size());
					for (const auto& T : F.StructuredParamTypes)
					{
						TypeIdentity(T, 0);
					}
				}
			}

			AppendNumber(S, B ? 1u : 0u);
			if (B)
			{
				std::string CatalogSha;
				if (!ComputeBindingCatalogSha256(*B, CatalogSha))
				{
					throw std::invalid_argument("cannot compute semantic host catalog digest");
				}
				Append(S, CatalogSha);
				for (const auto& T : B->GetGenericTypeTemplates())
				{
					// Compile-time generic host type instantiation callbacks may observe
					// instance-specific UserData; require exact callback/UserData match.
					AppendNumber(S, T.Id.Value);
					Append(S, T.Name);
					AppendNumber(S, T.Arity);
					AppendNumber(S, reinterpret_cast<std::uintptr_t>(T.Instantiate));
					AppendNumber(S, reinterpret_cast<std::uintptr_t>(T.UserData));
				}
				for (const auto& T : B->GetTypes())
				{
					Append(S, T.Name);
					AppendNumber(S, T.Kind);
					AppendNumber(S, T.bInheritable);
					AppendNumber(S, T.bScopedEnum);
					Append(S, T.EnumUnderlyingTypeName);
					Append(S, T.BaseTypeName);
					AppendNumber(S, T.GenericTemplateId.Value);
					AppendNumber(S, T.GenericTypeArguments.size());
					for (const auto& Arg : T.GenericTypeArguments)
					{
						Append(S, Arg);
					}
					AppendNumber(S, T.Members.size());
					for (const auto& M : T.Members)
					{
						Append(S, M.Name);
						AppendNumber(S, M.Kind);
						AppendNumber(S, M.ReturnType);
						Append(S, M.ReturnHostTypeName);
						AppendNumber(S, M.ParamTypes.size());
						for (auto P : M.ParamTypes)
						{
							AppendNumber(S, P);
						}
						AppendNumber(S, M.ParamHostTypeNames.size());
						for (const auto& P : M.ParamHostTypeNames)
						{
							Append(S, P);
						}
						AppendNumber(S, M.bOperator);
						AppendNumber(S, M.bConstMethod);
						AppendNumber(S, M.bMutableThis);
						Append(S, M.NativeName);
						AppendNumber(S, static_cast<std::uint64_t>(M.EnumValue));
						AppendNumber(S, M.Callback != nullptr ? 1u : 0u);
					}
				}
				for (const auto& A : B->GetTypeAliases())
				{
					Append(S, A.Name);
					AppendNumber(S, A.TypeParams.size());
					for (const auto& P : A.TypeParams)
					{
						Append(S, P);
					}
					Append(S, A.TargetTypeName);
				}
				for (const auto& Ann : B->GetAnnotations())
				{
					Append(S, Ann.Name);
					Append(S, Ann.Detail);
					AppendNumber(S, Ann.Targets);
					AppendNumber(S, Ann.CaseSensitive);
				}
			}
			return S;
		}
		struct FOwner
		{
			std::string Id, Name, Module;
			const std::vector<std::string>* TypeParams;
			const FTemplateParameterList* TemplateParameters;
			std::vector<FMethodDecl>* Methods;
			bool Exported, Package, Static;
			const FTypeDeclarationScope* Scope;
			std::shared_ptr<const FDeferredSyntax> Context;
		};
		std::vector<FOwner> Owners(FProgram& P)
		{
			std::vector<FOwner> R;
			const auto Add = [&](auto& Decls)
			{
				for (auto& D : Decls)
				{
					bool Static = false;
					if constexpr (!std::is_same_v<std::decay_t<decltype(D)>, FInterfaceDecl>)
					{
						Static = D.bIsStatic;
					}

					R.push_back(
					    {D.ModulePath + '\x1F' + D.Name + '\x1F' + std::to_string(TemplateParameterNames(D).size()),
					        D.Name, D.ModulePath, &TemplateParameterNames(D), &D.TemplateParameters, &D.Methods, D.bExported,
					        D.bPrecompiledPackage, Static, &D.Scope, D.DeclarationContext});
				}
			};
			Add(P.Structs);
			Add(P.Classes);
			Add(P.Interfaces);
			return R;
		}
		std::string Signature(FProgramPreparationAccess& A, const std::string& Name,
		    const std::vector<FFunctionParam>& Params, bool Const,
		    const std::string& Module, const std::string& Ns)
		{
			std::string S;
			Append(S, Name);
			AppendNumber(S, Const);
			for (const auto& P : Params)
			{
				Append(S, A.Type(P.TypeName, Module, Ns));
				AppendNumber(S, P.bIsRef);
				AppendNumber(S, P.bIsConst);
				AppendNumber(S, P.bIsVariadic);
			}
			return S;
		}
		template <typename TDeclaration>
		std::string TemplatePattern(const TDeclaration& Declaration, const std::string& Type)
		{
			std::vector<std::string> Symbols;
			for (std::size_t Index = 0; Index < TemplateParameterNames(Declaration).size(); ++Index)
			{
				Symbols.push_back("__template_parameter_" + std::to_string(Index));
			}
			return SubstituteScopedTypeParameters(Type, TemplateParameterNames(Declaration), Symbols);
		}
		template <typename TDeclaration>
		std::string TemplateSignature(FProgramPreparationAccess& Access, const TDeclaration& Declaration,
		    const std::string& Name, const bool Const, const std::string& Module, const std::string& Namespace)
		{
			std::string Result;
			Append(Result, Name);
			AppendNumber(Result, Const);
			AppendNumber(Result, TemplateParameterNames(Declaration).size());
			for (const auto& Parameter : Declaration.TemplateParameters.GetParameters())
			{
				AppendNumber(Result, Parameter.Kind);
				Append(Result, TemplatePattern(Declaration, Parameter.ValueTypeName));
			}
			for (const auto& Parameter : Declaration.Parameters)
			{
				Append(Result, Access.Type(TemplatePattern(Declaration, Parameter.TypeName), Module, Namespace));
				AppendNumber(Result, Parameter.bIsRef);
				AppendNumber(Result, Parameter.bIsConst);
				AppendNumber(Result, Parameter.bIsVariadic);
			}
			return Result;
		}

		std::string MethodId(FProgramPreparationAccess& A, const FOwner& O, const FMethodDecl& M)
		{
			return O.Id + '\x1E' +
			    TemplateSignature(A, M, M.Name, M.bIsConst, O.Module, NamespaceOf(O.Name));
		}
		void SetBodyContext(FBlockStmt& B, const FSourceDefinition& D,
		    const std::vector<FFunctionParam>& Params, const std::string& Namespace)
		{
			B.DefinitionModulePath = D.ModulePath;
			B.DefinitionNamespace = Namespace;
			for (const auto& P : Params)
			{
				B.DefinitionParameterNames.push_back(P.Name);
			}
		}
		template <typename TDeclaration>
		bool SameBounds(FProgramPreparationAccess& A, const TDeclaration& Declaration,
		    const TDeclaration& Definition, const std::string& DeclarationModule = {},
		    const std::string& DefinitionModule = {})
		{
			// Binding transfers only the body; the declaration retains its bounds and constraints.
			// Omitted `where` / `requires` / shorthand therefore inherits the contract, while an explicit
			// definition clause must still be equivalent in its own module.
			const auto HasShorthand = [](const TDeclaration& D)
			{
				for (const auto& P : D.TemplateParameters.GetParameters())
				{
					if (!P.ConceptConstraintName.empty()) return true;
				}
				return false;
			};
			if (!Definition.Bounds.empty())
			{
				const auto Canonical = [&](const TDeclaration& F, const std::string& ContextModule)
				{
					std::string Module = ContextModule;
					if constexpr (std::is_same_v<TDeclaration, FFunctionDecl>)
					{
						Module = F.ModulePath;
					}
					std::multiset<std::pair<std::string, std::string>> Bounds;
					for (const auto& B : F.Bounds)
					{
						Bounds.emplace(
						    TemplatePattern(F, B.TypeParam), A.Type(TemplatePattern(F, B.InterfaceTypeName), Module, NamespaceOf(F.Name)));
					}

					return Bounds;
				};
				if (Canonical(Declaration, DeclarationModule) != Canonical(Definition, DefinitionModule))
				{
					return false;
				}
			}
			const bool bDefHasConstraints = HasShorthand(Definition) || Definition.RequiresClause.Condition != nullptr;
			if (!bDefHasConstraints)
			{
				return true;
			}
			const auto CanonicalConstraints = [&](const TDeclaration& F, const std::string& ContextModule)
			{
				std::string Module = ContextModule;
				if constexpr (std::is_same_v<TDeclaration, FFunctionDecl>)
				{
					Module = F.ModulePath;
				}
				const std::string Ns = NamespaceOf(F.Name);
				std::vector<std::string> Clauses;
				const auto& Params = F.TemplateParameters.GetParameters();
				for (std::size_t I = 0; I < Params.size(); ++I)
				{
					if (!Params[I].ConceptConstraintName.empty())
					{
						const FConceptDecl* C = A.FindConcept(Params[I].ConceptConstraintName, Module, Ns);
						const std::string CId = C ? (C->ModulePath + ":" + C->Name) : Params[I].ConceptConstraintName;
						Clauses.push_back(CId + "<__template_parameter_" + std::to_string(I) + ">");
					}
				}
				if (F.RequiresClause.Condition)
				{
					// Normalize single concept ref `C<T>` identically to shorthand `C T`,
					// and normalize general expressions by positional template parameter replacement.
					const FExpr& Cond = *F.RequiresClause.Condition;
					auto TryCanonicalConceptRef = [&](const FExpr& E, std::string& Out) -> bool
					{
						std::string Name;
						const std::vector<std::string>* Args = nullptr;
						if (E.Kind == EExprKind::Identifier)
						{
							const auto& Id = static_cast<const FIdentifierExpr&>(E);
							if (!Id.bExplicitTemplateArguments) return false;
							Name = Id.Name;
							Args = &Id.TypeArgs;
						}
						else if (E.Kind == EExprKind::MemberAccess)
						{
							const auto& Mem = static_cast<const FMemberAccessExpr&>(E);
							if (!Mem.bExplicitTemplateArguments) return false;
							Name = Mem.Member;
							const FExpr* Obj = Mem.Object.get();
							while (Obj)
							{
								if (Obj->Kind == EExprKind::Identifier)
								{
									Name = static_cast<const FIdentifierExpr*>(Obj)->Name + "." + Name;
									break;
								}
								if (Obj->Kind == EExprKind::MemberAccess)
								{
									const auto* P = static_cast<const FMemberAccessExpr*>(Obj);
									Name = P->Member + "." + Name;
									Obj = P->Object.get();
									continue;
								}
								return false;
							}
							Args = &Mem.TypeArgs;
						}
						else
						{
							return false;
						}
						const FConceptDecl* C = A.FindConcept(Name, Module, Ns);
						const std::string CId = C ? (C->ModulePath + ":" + C->Name) : Name;
						Out = CId + "<";
						for (std::size_t AI = 0; AI < Args->size(); ++AI)
						{
							if (AI > 0) Out += ",";
							Out += TemplatePattern(F, (*Args)[AI]);
						}
						Out += ">";
						return true;
					};
					std::string SingleRef;
					if (TryCanonicalConceptRef(Cond, SingleRef))
					{
						Clauses.push_back(std::move(SingleRef));
					}
					else
					{
						Clauses.push_back("expr:" + TemplatePattern(F, F.RequiresClause.ConditionSource));
					}
				}
				return Clauses;
			};
			return CanonicalConstraints(Declaration, DeclarationModule) == CanonicalConstraints(Definition, DefinitionModule);
		}
		bool BindSource(FProgram& P, FProgramPreparationAccess& A, std::vector<FOwner>& Os,
		    std::vector<FScriptError>& Diagnostics, const FAnnotationProcessingOptions& Options)
		{
			std::vector<std::unique_ptr<FProgram>> Fragments;
			const FNamespaceLookup Names(P);
			for (auto& D : P.SourceDefinitions)
			{
				Check(Options);
				if (D.bBound)
				{
					continue;
				}

				const auto& T = D.Tokens;
				const auto Separator = ParserDetail::FindQualifiedDefinitionSeparator(T, 0);
				if (Separator >= T.size())
				{
					Error(Diagnostics, "invalid qualified definition", T.front().Location);
					return false;
				}
				const auto Sep = Separator;
				std::size_t Start = Sep;
				std::vector<std::string> Written;
				std::vector<std::pair<std::string, std::vector<std::string>>> Segments;
				while (Start > 0)
				{
					std::vector<std::string> Parameters;
					auto Segment = Start;
					if (T[Segment - 1].Lexeme == ">")
					{
						const auto End = --Segment;
						while (Segment > 0 && T[Segment].Lexeme != "<")
						{
							--Segment;
						}
						if (T[Segment].Lexeme != "<")
						{
							break;
						}
						bool ExpectName = true;
						for (auto I = Segment + 1; I < End; ++I)
						{
							if (ExpectName ? T[I].Kind != ETokenKind::Identifier : T[I].Lexeme != ",")
							{
								Error(Diagnostics, "source definition owner requires generic parameter names", T[I].Location);
								return false;
							}
							if (ExpectName)
							{
								Parameters.emplace_back(T[I].Lexeme);
							}
							ExpectName = !ExpectName;
						}
						if (ExpectName && !Parameters.empty())
						{
							Error(Diagnostics, "invalid source definition owner parameters", T[Segment].Location);
							return false;
						}
					}
					if (!Segment || T[Segment - 1].Kind != ETokenKind::Identifier)
					{
						break;
					}
					Start = Segment - 1;
					Segments.insert(Segments.begin(), {std::string(T[Start].Lexeme), std::move(Parameters)});
					if (Start < 2 || T[Start - 1].Lexeme != "::" || (T[Start - 2].Kind != ETokenKind::Identifier && T[Start - 2].Lexeme != ">"))
					{
						break;
					}
					--Start;
				}
				const bool Global = Start > 0 && T[Start - 1].Lexeme == "::";
				std::string Prefix;
				for (const auto& Segment : Segments)
				{
					if (!Prefix.empty())
					{
						Prefix += '.';
					}
					Prefix += Segment.first;
					Written.insert(Written.end(), Segment.second.begin(), Segment.second.end());
				}
				if (Global)
				{
					--Start;
				}

				const auto Targets = Prefix.empty() ? std::vector<std::string>{""}
				    : BindNamespacePath(Global ? "::" + Prefix : Prefix, D.Namespace,
				    [&](const std::string& Scope)
				{
					if (Names.Contains(P, Scope, D.ModulePath, &A.ImportIndex)) return true;
					return std::any_of(Os.begin(), Os.end(), [&](const FOwner& Owner)
					{
						return (Owner.Name == Scope || Owner.Scope->DisplayName == Scope) &&
						    ModuleVisibility::CanAccessSymbol(P, Owner.Module, Owner.Exported, D.ModulePath, &A.ImportIndex);
					});
				});
				if (Targets.size() != 1)
				{
					Error(Diagnostics, "qualified definition owner not found", T.front().Location);
					return false;
				}
				Prefix = Targets.front();

				std::vector<FToken> Fragment(T.begin(), T.begin() + Start);
				Fragment.insert(Fragment.end(), T.begin() + Sep + 1, T.end());
				std::vector<FOwner*> Candidates;
				for (auto& O : Os)
				{
					if ((O.Name == Prefix || O.Scope->DisplayName == Prefix) &&
					    O.TypeParams->size() == Written.size() &&
					    ModuleVisibility::CanAccessSymbol(P, O.Module, O.Exported, D.ModulePath, &A.ImportIndex))
					{
						Candidates.push_back(&O);
					}
				}

				if (Candidates.size() > 1)
				{
					Error(Diagnostics, "ambiguous qualified definition owner", T.front().Location);
					return false;
				}
				const auto Component = [&](const std::string& Module)
				{
					for (const auto& Source : P.PackageSourceModules)
					{
						if (Source.ModulePath == Module)
						{
							return Source.OwnerComponentId;
						}
					}

					return std::string{};
				};
				if (!Candidates.empty())
				{
					auto& O = *Candidates.front();
					if (Component(O.Module) != Component(D.ModulePath))
					{
						Error(Diagnostics, "source definition cannot cross package component ownership",
						    T.front().Location);
						return false;
					}
					if (O.Package && !Component(O.Module).empty())
					{
						D.bBound = true;
						continue;
					}
					if (O.Package || Written.size() != O.TypeParams->size())
					{
						Error(Diagnostics, "invalid owner or generic parameters for source definition",
						    T.front().Location);
						return false;
					}
					std::vector<std::string> OwnerPrefixNames;
					std::size_t HeaderIndex = 0;
					for (const auto& Segment : Segments)
					{
						if (Segment.second.empty())
						{
							continue;
						}
						if (!D.TemplateHeaders.empty())
						{
							if (HeaderIndex >= D.TemplateHeaders.size() || D.TemplateHeaders[HeaderIndex].GetNames() != Segment.second)
							{
								Error(Diagnostics, "template header does not match its owner segment", T.front().Location);
								return false;
							}
							const auto& Header = D.TemplateHeaders[HeaderIndex++];
							for (const auto& Parameter : Header.GetParameters())
							{
								const auto Index = OwnerPrefixNames.size();
								if (Parameter.HasDefault() || Index >= O.TemplateParameters->GetParameters().size() || Parameter.Kind != O.TemplateParameters->GetParameters()[Index].Kind)
								{
									Error(Diagnostics, "owner template parameter kind or default mismatch", Parameter.Location);
									return false;
								}
								if (Parameter.Kind == ETemplateParameterKind::Value && A.Type(SubstituteScopedTypeParameters(Parameter.ValueTypeName, Written, *O.TypeParams), D.ModulePath, O.Name) != A.Type(O.TemplateParameters->GetParameters()[Index].ValueTypeName, O.Module, O.Name))
								{
									Error(Diagnostics, "owner template value type mismatch", Parameter.Location);
									return false;
								}
								OwnerPrefixNames.push_back(Parameter.Name);
							}
						}
						else
						{
							OwnerPrefixNames.insert(OwnerPrefixNames.end(), Segment.second.begin(), Segment.second.end());
						}
					}
					if (D.TemplateHeaders.empty() && OwnerPrefixNames != *O.TypeParams)
					{
						Error(Diagnostics, "renamed owner parameters require template headers", T.front().Location);
						return false;
					}
					FTemplateParameterList OwnHeader;
					if (HeaderIndex < D.TemplateHeaders.size())
					{
						OwnHeader = D.TemplateHeaders[HeaderIndex++];
					}
					if (HeaderIndex != D.TemplateHeaders.size())
					{
						Error(Diagnostics, "too many template headers for qualified definition", T.front().Location);
						return false;
					}
					if (!OwnHeader.IsEmpty())
					{
						auto Parameters = OwnHeader.GetParameters();
						for (auto& Parameter : Parameters)
						{
							if (Parameter.HasDefault())
							{
								Error(Diagnostics, "source method definition cannot repeat template defaults", Parameter.Location);
								return false;
							}
							Parameter.ValueTypeName = SubstituteScopedTypeParameters(Parameter.ValueTypeName, Written, *O.TypeParams);
						}
						OwnHeader.Assign(std::move(Parameters));
					}
					for (auto& Token : Fragment)
					{
						for (std::size_t Index = 0; Index < Written.size(); ++Index)
						{
							if (Token.Kind == ETokenKind::Identifier && Token.Lexeme == Written[Index])
							{
								Token.Lexeme = (*O.TypeParams)[Index];
								break;
							}
						}
					}

					std::string Path = O.Scope->DisplayName.substr(0, O.Scope->DisplayName.size() - Prefix.size());
					std::size_t ParentArity = 0;
					for (const auto& Segment : Segments)
					{
						Path += Segment.first;
						ParentArity += Segment.second.size();
						const auto Parent = std::find_if(Os.begin(), Os.end(), [&](const auto& Candidate)
						{
							return (Candidate.Name == Path || Candidate.Scope->DisplayName == Path) && Candidate.Module == O.Module && Candidate.TypeParams->size() == ParentArity;
						});
						if ((Parent == Os.end() ? std::size_t{0} : OwnTemplateParameterCount(*Parent->Scope)) != Segment.second.size())
						{
							Error(Diagnostics, "generic arguments must match each source definition owner segment", T.front().Location);
							return false;
						}
						Path += '.';
					}
					VeroScriptParser Parser(Fragment, D.ModulePath, &P);
					std::unordered_set<std::string> HostNames;
					if (A.Bindings)
					{
						for (const auto& HostType : A.Bindings->GetTypes())
						{
							HostNames.insert(HostType.Name);
						}

						for (const auto& HostType : A.Bindings->GetTypeAliases())
						{
							HostNames.insert(HostType.Name);
						}

						for (const auto& HostType : A.Bindings->GetGenericTypeTemplates())
						{
							HostNames.insert(HostType.Name);
						}
					}
					Parser.SetHostTypeNames(std::move(HostNames));
					FDeferredSyntax Context = O.Context ? *O.Context : FDeferredSyntax{};
					Context.TypeOwner = O.Name;
					Context.TypeScope = std::make_shared<FTypeDeclarationScope>(*O.Scope);
					Context.ScopeId = O.Scope->Id;
					Context.ModulePath = D.ModulePath;
					Context.Namespace = O.Name;
					Context.TypeParameters.clear();
					Context.ValueParameters.clear();
					for (const auto& Parameter : O.TemplateParameters->GetParameters())
					{
						if (Parameter.Kind == ETemplateParameterKind::Type)
						{
							Context.TypeParameters.push_back(Parameter.Name);
						}
						else
						{
							Context.ValueParameters.emplace(Parameter.Name, Parameter);
						}
					}
					Context.FunctionOwner.clear();
					Parser.RestoreDeclarationContext(Context, false);
					if (P.SourceMetadata)
					{
						if (const auto* Document = P.SourceMetadata->FindDocument(std::string(T.front().Location.FileLabel)))
						{
							Parser.SetSourceText(Document->Text);
						}
					}
					FMethodDecl Definition;
					if (!Parser.ParseMethodFragment(O.Name, Context.TypeParameters, EMemberAccess::Public,
					        Definition, std::move(OwnHeader)))
					{
						Diagnostics.push_back(Parser.GetError());
						return false;
					}
					const auto DefinitionName = [&](const FMethodDecl& M, const std::string& Module,
					                                const std::string& Namespace)
					{
						return M.Name.rfind("operator conv ", 0) == 0
						    ? "operator conv " + A.ConversionType(M.ReturnType, Module, Namespace)
						    : M.Name;
					};
					const auto Key = TemplateSignature(A, Definition, DefinitionName(Definition, D.ModulePath, O.Name), Definition.bIsConst,
					    D.ModulePath, O.Name);
					FMethodDecl* Found = nullptr;
					for (auto& M : *O.Methods)
					{
						if (TemplateSignature(A, M, DefinitionName(M, O.Module, NamespaceOf(O.Name)),
						        M.bIsConst, O.Module, NamespaceOf(O.Name)) == Key)
						{
							if (Found)
							{
								Error(Diagnostics, "ambiguous method definition", T.front().Location);
								return false;
							}
							Found = &M;
						}
					}

					if (!Found || Found->bConstexpr != Definition.bConstexpr || Found->Body || Found->bDeleted || !Definition.Body || Definition.bVirtual ||
					    Definition.bOverride || Definition.bFinal || Definition.bIsStatic ||
					    std::any_of(Definition.TemplateParameters.GetParameters().begin(), Definition.TemplateParameters.GetParameters().end(),
					        [](const auto& Parameter)
					{
						return Parameter.HasDefault();
					}) ||
					    (Found && !SameBounds(A, *Found, Definition, O.Module, D.ModulePath)) ||
					    (Definition.Name.rfind("operator conv ", 0) == 0
					            ? A.ConversionType(Found->ReturnType, O.Module, NamespaceOf(O.Name)) !=
					                A.ConversionType(Definition.ReturnType, D.ModulePath, O.Name)
					            : A.Type(TemplatePattern(*Found, Found->ReturnType), O.Module, NamespaceOf(O.Name)) !=
					                A.Type(TemplatePattern(Definition, Definition.ReturnType), D.ModulePath, O.Name)) ||
					    std::any_of(Definition.Parameters.begin(), Definition.Parameters.end(),
					        [](const auto& Q)
					{
						return bool(Q.DefaultValue);
					}))
					{
						Error(Diagnostics,
						    "source method definition has no eligible matching declaration, "
						    "or it is "
						    "already defined",
						    T.front().Location);
						return false;
					}
					SetBodyContext(*Definition.Body, D, Definition.Parameters, O.Name);
					for (std::size_t Index = 0; Index < TemplateParameterNames(Definition).size(); ++Index)
					{
						Definition.Body->DefinitionTemplateAliases.emplace(TemplateParameterNames(Definition)[Index],
						    TemplateParameterNames(*Found)[Index]);
					}
					Found->Body = std::move(Definition.Body);
					Fragments.push_back(Parser.TakeFragmentDeclarations());
				}
				else
				{
					if (!Written.empty())
					{
						Error(Diagnostics, "generic source definition owner not found", T.front().Location);
						return false;
					}
					FFunctionDecl Definition;
					VeroScriptParser Parser(Fragment, D.ModulePath, &P);
					std::unordered_set<std::string> HostNames;
					if (A.Bindings)
					{
						for (const auto& HostType : A.Bindings->GetTypes())
						{
							HostNames.insert(HostType.Name);
						}

						for (const auto& HostType : A.Bindings->GetTypeAliases())
						{
							HostNames.insert(HostType.Name);
						}

						for (const auto& HostType : A.Bindings->GetGenericTypeTemplates())
						{
							HostNames.insert(HostType.Name);
						}
					}
					Parser.SetHostTypeNames(std::move(HostNames));
					if (D.TemplateHeaders.size() > 1)
					{
						Error(Diagnostics, "a free function definition has only one template parameter group", T.front().Location);
						return false;
					}
					const auto Schema = D.TemplateHeaders.empty() ? FTemplateParameterList{} : D.TemplateHeaders.front();
					if (!Parser.ParseFunctionFragment(Prefix.empty() ? D.Namespace : Prefix, D.PrefixTypeParams, Definition, Schema))
					{
						Diagnostics.push_back(Parser.GetError());
						return false;
					}
					const std::string Name = Prefix.empty() ? std::string(T[Sep + 1].Lexeme)
					                                        : Prefix + "." + std::string(T[Sep + 1].Lexeme);
					FFunctionDecl* Found = nullptr;
					const auto Key =
					    TemplateSignature(A, Definition, "", false, D.ModulePath, Prefix);
					for (auto& F : P.Functions)
					{
						if (F.Name == Name &&
						    ModuleVisibility::CanAccessSymbol(P, F.ModulePath, F.bExported, D.ModulePath, &A.ImportIndex) &&
						    TemplateSignature(A, F, "", false, F.ModulePath, NamespaceOf(F.Name)) == Key)
						{
							if (Found)
							{
								Error(Diagnostics, "ambiguous function definition", T.front().Location);
								return false;
							}
							Found = &F;
						}
					}

					if (Found && Component(Found->ModulePath) != Component(D.ModulePath))
					{
						Error(Diagnostics, "source definition cannot cross package component ownership",
						    T.front().Location);
						return false;
					}
					if (Found && Found->bPrecompiledPackage && !Component(Found->ModulePath).empty())
					{
						D.bBound = true;
						continue;
					}
					if (!Found || Found->bConstexpr != Definition.bConstexpr || Found->Body || Found->bPrecompiledPackage || Found->bDeleted ||
					    !Definition.Body ||
					    A.Type(TemplatePattern(*Found, Found->ReturnType), Found->ModulePath, NamespaceOf(Found->Name)) !=
					        A.Type(TemplatePattern(Definition, Definition.ReturnType), D.ModulePath, Prefix) ||
					    std::any_of(Definition.TemplateParameters.GetParameters().begin(), Definition.TemplateParameters.GetParameters().end(),
					        [](const auto& Parameter)
					{
						return Parameter.HasDefault();
					}) ||
					    std::any_of(Definition.Parameters.begin(), Definition.Parameters.end(),
					        [](const auto& Q)
					{
						return bool(Q.DefaultValue);
					}) ||
					    !SameBounds(A, *Found, Definition))
					{
						Error(Diagnostics,
						    "source function definition has no eligible matching "
						    "declaration, or it is "
						    "already defined",
						    T.front().Location);
						return false;
					}
					SetBodyContext(*Definition.Body, D, Definition.Parameters, NamespaceOf(Found->Name));
					for (std::size_t Index = 0; Index < TemplateParameterNames(Definition).size(); ++Index)
					{
						Definition.Body->DefinitionTemplateAliases.emplace(TemplateParameterNames(Definition)[Index],
						    TemplateParameterNames(*Found)[Index]);
					}
					Found->Body = std::move(Definition.Body);
					Fragments.push_back(Parser.TakeFragmentDeclarations());
				}
				D.bBound = true;
			}
			for (auto& Fragment : Fragments)
			{
				const auto Move = [](auto& To, auto& From)
				{
					To.insert(To.end(), std::make_move_iterator(From.begin()), std::make_move_iterator(From.end()));
				};
				Move(P.Classes, Fragment->Classes);
				Move(P.Structs, Fragment->Structs);
				Move(P.Interfaces, Fragment->Interfaces);
				Move(P.Enums, Fragment->Enums);
				Move(P.TypeAliases, Fragment->TypeAliases);
				Move(P.ScopedTypeUses, Fragment->ScopedTypeUses);
				Move(P.DecltypeSpecs, Fragment->DecltypeSpecs);
			}
			Os = Owners(P);

			// Non-qualified bodies can complete only a prototype from their own file.
			std::map<std::string, std::size_t> Functions;
			for (std::size_t I = 0; I < P.Functions.size();)
			{
				auto& F = P.Functions[I];
				const auto Key = F.ModulePath + '\x1F' +
				    TemplateSignature(A, F, F.Name, false, F.ModulePath, NamespaceOf(F.Name));
				const auto Insert = Functions.emplace(Key, I);
				if (Insert.second)
				{
					++I;
					continue;
				}
				auto& Original = P.Functions[Insert.first->second];
				if (std::any_of(F.TemplateParameters.GetParameters().begin(), F.TemplateParameters.GetParameters().end(),
				        [](const auto& Parameter)
				{
					return Parameter.HasDefault();
				}) ||
				    std::any_of(F.TypeParamDefaults.begin(), F.TypeParamDefaults.end(),
				        [](const auto& Default)
				{
					return !Default.empty();
				}))
				{
					Error(Diagnostics, "source function definition cannot repeat default type arguments",
					    F.Location);
					return false;
				}
				if (Original.bConstexpr != F.bConstexpr || bool(Original.Body) == bool(F.Body) || F.bDeleted || Original.bDeleted || F.bExported ||
				    !F.DeclMeta.Annotations.empty() ||
				    !SameBounds(A, Original, F) ||
				    std::any_of(F.Parameters.begin(), F.Parameters.end(),
				        [](const auto& Q)
				{
					return bool(Q.DefaultValue);
				}) ||
				    A.Type(TemplatePattern(F, F.ReturnType), F.ModulePath, NamespaceOf(F.Name)) !=
				        A.Type(TemplatePattern(Original, Original.ReturnType), Original.ModulePath, NamespaceOf(Original.Name)))
				{
					Error(Diagnostics, "duplicate function declaration or definition: " + F.Name, F.Location);
					return false;
				}
				if (Original.Body)
				{
					Error(Diagnostics, "function prototype must precede its same-file definition",
					    F.Location);
					return false;
				}
				FSourceDefinition D;
				D.ModulePath = F.ModulePath;
				D.Namespace = NamespaceOf(F.Name);
				SetBodyContext(*F.Body, D, F.Parameters, NamespaceOf(F.Name));
				for (std::size_t Index = 0; Index < TemplateParameterNames(F).size(); ++Index)
				{
					F.Body->DefinitionTemplateAliases.emplace(TemplateParameterNames(F)[Index], TemplateParameterNames(Original)[Index]);
				}
				Original.Body = std::move(F.Body);
				P.Functions.erase(P.Functions.begin() + I);
			}
			return !A.Compiler.HasError();
		}
		std::vector<FAnnotationParameterView> Params(const std::vector<FFunctionParam>& Ps)
		{
			std::vector<FAnnotationParameterView> R;
			for (const auto& P : Ps)
			{
				R.push_back({P.Name, P.TypeName, P.bIsRef, P.bIsConst, P.bIsVariadic, bool(P.DefaultValue),
				    P.DefaultValueSource});
			}

			return R;
		}
		void BindCompileViews(std::vector<FAnnotationDeclarationView>& Declarations, FProgramPreparationAccess& A)
		{
			A.RefreshConditionalScopes();
			std::map<std::string, const FAnnotationDeclarationView*> ById;
			for (const auto& D : Declarations)
			{
				ById.emplace(D.Id, &D);
			}

			for (auto& D : Declarations)
			{
				bool Available = true;
				const auto* Ancestor = &D;
				for (std::size_t Depth = 0; Ancestor && Depth <= Declarations.size(); ++Depth)
				{
					if (!A.IncludesScope(Ancestor->ScopeId))
					{
						Available = false;
						break;
					}
					const auto Parent = ById.find(Ancestor->OwnerId);
					Ancestor = Parent == ById.end() ? nullptr : Parent->second;
				}
				if (!Available)
				{
					continue;
				}
				const auto Owner = ById.find(D.OwnerId);
				const auto Ns = NamespaceOf(Owner == ById.end() ? D.Name : Owner->second->Name);
				D.CanonicalTypeName = D.TypeName.empty() ? "" : A.Type(D.TypeName, D.ModulePath, Ns);
				for (const auto& Base : D.BaseTypes)
				{
					D.CanonicalBaseTypes.push_back(A.Type(Base, D.ModulePath, Ns));
				}

				for (auto& Bound : D.TypeBounds)
				{
					Bound.CanonicalInterfaceTypeName = A.Type(Bound.InterfaceTypeName, D.ModulePath, Ns);
				}

				for (auto& Param : D.Parameters)
				{
					Param.CanonicalTypeName = A.Type(Param.TypeName, D.ModulePath, Ns);
				}
			}
			if (A.Compiler.HasError())
			{
				throw std::runtime_error(A.Compiler.GetError().Message);
			}
		}

	} // namespace
	const std::vector<FGeneratedDeclarationDocument>& FPreparedProgram::GetGeneratedDocuments() const
	{
		return Program->GeneratedDocuments;
	}

	bool FPreparedProgram::MatchesHost(const std::vector<FNativeFunction>* N,
	    const IHostBindingCatalog* B) const
	{
		return HostFingerprint == HostIdentity(N, B);
	}

	const FSourceMetadataSnapshot& FPreparedProgram::GetSourceMetadata() const
	{
		static const FSourceMetadataSnapshot Empty;
		return Program->SourceMetadata ? *Program->SourceMetadata : Empty;
	}

	const std::vector<FCompileGenerationOperation>& FPreparedProgram::GetCompileGeneratedOperations() const
	{
		return Program->CompileGeneratedOperations;
	}

	bool FPreparedProgram::MatchesProcessing(
	    const FCompileProcessingOptions& O, const IHostBindingCatalog* B) const
	{
		auto Effective = O;
		if (B)
		{
			for (auto Definition : GetAnnotationDefinitions(*B))
			{
				Effective.AnnotationDefinitions.push_back(std::move(Definition));
			}
		}

		FCompileProcessingSession S(std::move(Effective));
		return !S.HasErrors() && Program->CompileProcessingFingerprint == S.Fingerprint();
	}

	bool VeroScriptProgramPreparation::TryGetCacheInputFingerprint(const FProgram& P,
	    const FAnnotationProcessingOptions& O, std::string& OutFingerprint,
	    const std::vector<FNativeFunction>* N, const IHostBindingCatalog* B)
	{
		FConstantEvaluationRequestScope ConstantRequest(P.ConstantEvaluationLimits);
		Check(O);
		OutFingerprint.clear();
		if (P.bDeclarationsPrepared || B || (N && !N->empty()) || O.Registry || P.ModuleEnvironment || !P.PrecompiledPackageModules.empty() || P.ScriptCompileExtensionTask || !P.AnnotationDependencies.empty() || !P.CompileGeneratedOperations.empty() || std::any_of(P.PackageSourceModules.begin(), P.PackageSourceModules.end(), [](const auto& Module)
		{
			return Module.bFromPackage;
		}))
		{
			return false;
		}
		const auto& Session = P.CompileProcessingSession;
		if (!Session || !Session->Cacheable || Session->Options.Registry || !Session->Diagnostics.empty() || !Session->Dependencies.empty() || !Session->ReplayOperations.empty() || !P.SourceMetadata || P.SourceMetadata->Documents.empty())
		{
			return false;
		}
		Session->Check();
		const auto Request = CurrentConstantEvaluationRequest();
		const auto& Limits = Request ? Request->Limits : P.ConstantEvaluationLimits;
		if (!Limits.MaxWork || !Limits.MaxCallDepth || !Limits.MaxExpressionDepth || !Limits.MaxMemoryBytes) return false;
		std::string Fingerprint = "preparation-input-1";
		Append(Fingerprint, Session->Fingerprint());
		Append(Fingerprint, P.EntryModulePath);
		AppendNumber(Fingerprint, Limits.MaxWork);
		AppendNumber(Fingerprint, Limits.MaxCallDepth);
		AppendNumber(Fingerprint, Limits.MaxExpressionDepth);
		AppendNumber(Fingerprint, Limits.MaxMemoryBytes);
		AppendNumber(Fingerprint, Limits.MaxCacheBytes);
		AppendNumber(Fingerprint, O.MaxOperations);
		AppendNumber(Fingerprint, O.MaxSourceBytes);
		AppendNumber(Fingerprint, O.MaxProcessorsPerAnnotation);
		// Source hooks may change mappings/comments without changing the emitted
		// text. Include the owned input snapshot, before preparation trims documents.
		std::vector<std::uint8_t> MetadataBytes;
		std::string MetadataError;
		if (!EncodeSourceMetadata(*P.SourceMetadata, MetadataBytes, MetadataError)) return false;
		AppendNumber(Fingerprint, Runtime::Fnv1a64(14695981039346656037ull, MetadataBytes.data(), MetadataBytes.size()));
		OutFingerprint = std::move(Fingerprint);
		return true;
	}

	bool VeroScriptProgramPreparation::MatchesHost(const FProgram& P, const std::vector<FNativeFunction>* N,
	    const IHostBindingCatalog* B)
	{
		return P.PreparationSeal && P.PreparationSeal->HostFingerprint == HostIdentity(N, B) && P.PreparationSeal->ConfigurationFingerprint == P.DeclarationPreparationFingerprint;
	}

	bool FPreparedProgram::MatchesDependencies(const FCompileProcessingOptions& O) const
	{
		for (const auto& D : Dependencies)
		{
			CheckAnalysisCancellation();
			if (O.CheckCancelled)
			{
				O.CheckCancelled();
			}

			if (!O.ReadDependency) return false;
			std::string Content;
			const bool Exists = O.ReadDependency(D.Path, Content);
			if (Exists != D.bExists || Content != D.Content) return false;
		}
		return true;
	}

	FProgramPreparationResult VeroScriptProgramPreparation::Prepare(std::unique_ptr<FProgram> P,
	    const FAnnotationProcessingOptions& O,
	    const std::vector<FNativeFunction>* N,
	    const IHostBindingCatalog* B)
	{
		FConstantEvaluationRequestScope ConstantRequest(P ? P->ConstantEvaluationLimits : FConstantEvaluationLimits{});
		FProgramPreparationResult R;
		static thread_local bool Active = false;
		if (Active)
		{
			Error(R.Diagnostics, "annotation preparation cannot be reentered");
			return R;
		}
		struct FGuard
		{
			FGuard(bool& F) : Flag(F)
			{
				Flag = true;
			}

			~FGuard()
			{
				Flag = false;
			}

			bool& Flag;
		} Guard(Active);
		try
		{
			Check(O);
			if (!P)
			{
				Error(R.Diagnostics, "cannot prepare a null program");
				return R;
			}
			if (!P->bDeclarationsPrepared)
			{
				if (const auto Request = CurrentConstantEvaluationRequest())
				{
					P->ConstantEvaluationLimits = Request->Limits;
				}
			}
			const auto& InitialConstantLimits = P->ConstantEvaluationLimits;
			if (!InitialConstantLimits.MaxWork || !InitialConstantLimits.MaxCallDepth ||
			    !InitialConstantLimits.MaxExpressionDepth || !InitialConstantLimits.MaxMemoryBytes)
			{
				R.Diagnostics.push_back(MakeDiagnostic("diag.constexpr.positive_limits"));
				return R;
			}
			if (P->bDeclarationsPrepared && !MatchesHost(*P, N, B))
			{
				Error(R.Diagnostics, "prepared program host configuration does not match");
				return R;
			}
			if (P->bDeclarationsPrepared && O.Registry)
			{
				Error(R.Diagnostics, "cannot apply processors again to a prepared program");
				return R;
			}
			if (O.Registry && !O.Registry->IsFrozen())
			{
				Error(R.Diagnostics, "annotation processor registry must be frozen");
				return R;
			}
			auto Prepared = std::make_shared<FPreparedProgram>();
			Prepared->HostFingerprint = HostIdentity(N, B);
			Prepared->SemanticHostFingerprint = SemanticHostIdentity(N, B);
			if (!P->bDeclarationsPrepared && !P->CompileProcessingSession)
			{
				FCompileProcessingOptions Processing;
				if (B)
				{
					Processing.AnnotationDefinitions = GetAnnotationDefinitions(*B);
				}

				P->CompileProcessingSession =
				    std::make_shared<FCompileProcessingSession>(std::move(Processing));
				if (P->SourceMetadata)
				{
					*P->CompileProcessingSession->Metadata = *P->SourceMetadata;
				}

				P->SourceMetadata = P->CompileProcessingSession->Metadata;
			}
			if (!P->bDeclarationsPrepared && P->CompileProcessingSession)
			{
				std::string AdapterError;
				if (!AttachAnnotationProcessors(*P->CompileProcessingSession, O, AdapterError))
				{
					Error(R.Diagnostics, AdapterError);
					return R;
				}
				if (!RestoreCompileProcessing(*P, R.Diagnostics)) return R;
				CollectProgramSourceMetadata(*P);
				if (P->CompileProcessingSession->Metadata->Documents.empty())
				{
					Prepared->bCacheable = false;
				}

				{
					FAnalysisStage GroupStage("prepare.initial-metadata-group");
					std::unordered_map<std::string_view, std::vector<const FSourceDocument*>> DocsByModule;
					std::unordered_map<std::string_view, std::vector<const FSourceNodeMetadata*>> NodesByModule;
					const auto& AllDocs = P->CompileProcessingSession->Metadata->Documents;
					const auto& AllNodes = P->CompileProcessingSession->Metadata->Nodes;
					DocsByModule.reserve(P->PackageSourceModules.size());
					NodesByModule.reserve(P->PackageSourceModules.size());
					for (const auto& D : AllDocs)
					{
						DocsByModule[D.ModuleId].push_back(&D);
					}
					for (const auto& Node : AllNodes)
					{
						NodesByModule[Node.ModuleId].push_back(&Node);
					}
					for (auto& Source : P->PackageSourceModules)
					{
						if (!Source.bFromPackage)
						{
							auto Initial = std::make_shared<FSourceMetadataSnapshot>();
							Initial->Retention = P->CompileProcessingSession->Options.CommentRetention;
							// Replay resolves generated annotations against the producer's active
							// registrations, independently of imported or consumer definitions.
							Initial->Definitions = P->CompileProcessingSession->Options.AnnotationDefinitions;
							if (const auto DocIt = DocsByModule.find(Source.ModulePath); DocIt != DocsByModule.end())
							{
								Initial->Documents.reserve(DocIt->second.size());
								for (const FSourceDocument* D : DocIt->second)
								{
									FSourceDocument LeanDocument;
									LeanDocument.Id = D->Id;
									LeanDocument.ModuleId = D->ModuleId;
									LeanDocument.LineOffsets = D->LineOffsets;
									LeanDocument.Mappings = D->Mappings;
									LeanDocument.Comments = D->Comments;
									Initial->Documents.push_back(std::move(LeanDocument));
								}
							}
							if (const auto NodeIt = NodesByModule.find(Source.ModulePath); NodeIt != NodesByModule.end())
							{
								Initial->Nodes.reserve(NodeIt->second.size());
								for (const FSourceNodeMetadata* Node : NodeIt->second)
								{
									Initial->Nodes.push_back(*Node);
								}
							}
							Source.InitialSourceMetadata = std::move(Initial);
						}
					}
				}

				if (!ProcessCompileDeclarations(*P, ECompileProcessingPhase::Types, B, R.Diagnostics))
				{
					return R;
				}
				if (!P->GeneratedBlockTypes.empty() && !ResolveDeferredProgram(*P, B, R.Diagnostics, true))
				{
					return R;
				}

				if (!ResolveOutlineDeclarationTypes(*P, B, R.Diagnostics)) return R;
			}
			FScriptError ScopeError;
			if (!BindScopedTypeEnvironments(*P, ScopeError))
			{
				R.Diagnostics.push_back(std::move(ScopeError));
				return R;
			}
			FProgramPreparationAccess A(*P, N, B);
			auto Os = Owners(*P);
			if (P->bDeclarationsPrepared)
			{
				std::size_t Bytes = 0;
				for (const auto& D : P->GeneratedDocuments)
				{
					if (D.Source.size() > O.MaxSourceBytes - std::min(Bytes, O.MaxSourceBytes))
					{
						Error(R.Diagnostics, "prepared generation source budget exceeded");
						return R;
					}
					Bytes += D.Source.size();
				}
				if (P->GeneratedDocuments.size() > O.MaxOperations)
				{
					Error(R.Diagnostics, "prepared generation operation budget exceeded");
					return R;
				}
				Prepared->Fingerprint = P->DeclarationPreparationFingerprint;
				Prepared->bCacheable = P->bDeclarationPreparationCacheable;
				Prepared->Operations = P->DeclarationGeneratedOperations;
				Prepared->Declarations = GetCompileDeclarationViews(*P);
				BindCompileViews(Prepared->Declarations, A);
				Prepared->Dependencies = P->AnnotationDependencies;
				R.Dependencies = P->AnnotationDependencies;
				Prepared->Program = std::move(P);
				R.Prepared = std::move(Prepared);
				return R;
			}
			for (const auto& Alias : P->TypeAliases)
			{
				if (!A.IncludesScope(Alias.Scope.ScopeId))
				{
					continue;
				}
				A.Type(Alias.Name, Alias.ModulePath, NamespaceOf(Alias.Name));
			}

			if (A.Compiler.HasError())
			{
				R.Diagnostics.push_back(A.Compiler.GetError());
				return R;
			}
			// Validate the inheritance graph before executing native processors. Member
			// contracts are checked later, after generated virtual slots are available.
			std::map<std::string, std::vector<std::string>> Edges;
			std::map<std::string, FSourceLocation> TypeLocations;
			std::set<std::string> FinalTypes;
			const auto AddBases = [&](const auto& Ds)
			{
				for (const auto& D : Ds)
				{
					if (!A.IncludesScope(D.Scope.ScopeId))
					{
						continue;
					}
					const auto Id = A.Linkage(D.Name, D.ModulePath, D.bExported) + '\x1F' +
					    std::to_string(TemplateParameterNames(D).size());
					TypeLocations.emplace(Id, D.Location);
					if (D.bFinal)
					{
						FinalTypes.insert(Id);
					}

					std::vector<std::string> Bases;
					using T = std::decay_t<decltype(D)>;
					if constexpr (std::is_same_v<T, FStructDecl>)
					{
						if (!D.BaseTypeName.empty())
						{
							Bases.push_back(D.BaseTypeName);
						}

						Bases.insert(Bases.end(), D.InterfaceTypeNames.begin(), D.InterfaceTypeNames.end());
					}
					else if constexpr (std::is_same_v<T, FClassDecl>)
					{
						Bases = D.BaseTypeNames;
						Bases.insert(Bases.end(), D.InterfaceTypeNames.begin(), D.InterfaceTypeNames.end());
					}
					else
					{
						Bases = D.BaseInterfaceNames;
					}

					for (auto Base : Bases)
					{
						auto Target = A.InheritanceKey(Base, D.ModulePath, NamespaceOf(D.Name));
						Edges[Id].push_back(std::move(Target));
					}
				}
			};
			AddBases(P->Structs);
			AddBases(P->Classes);
			AddBases(P->Interfaces);
			std::map<std::string, unsigned> Colors;
			std::function<bool(const std::string&, unsigned)> Visit = [&](const auto& Id, unsigned Depth)
			{
				Check(O);
				if (Depth >= 256)
				{
					Error(R.Diagnostics, "inheritance nesting limit exceeded", TypeLocations[Id]);
					return false;
				}
				if (Colors[Id] == 2)
				{
					return true;
				}

				if (Colors[Id] == 1)
				{
					Error(R.Diagnostics, "cyclic inheritance", TypeLocations[Id]);
					return false;
				}
				Colors[Id] = 1;
				for (const auto& Base : Edges[Id])
				{
					if (FinalTypes.count(Base))
					{
						Error(R.Diagnostics, "cannot inherit a final type", TypeLocations[Id]);
						return false;
					}
					if (Edges.count(Base) && !Visit(Base, Depth + 1))
					{
						return false;
					}
				}
				Colors[Id] = 2;
				return true;
			};
			for (const auto& Pair : Edges)
			{
				if (!Visit(Pair.first, 0))
				{
					return R;
				}
			}

			if (P->CompileProcessingSession)
			{
				P->CompileProcessingSession->BindDeclarationViews = [&](auto& Declarations)
				{
					BindCompileViews(Declarations, A);
				};
				if (!ProcessCompileDeclarations(*P, ECompileProcessingPhase::Members, B, R.Diagnostics) ||
				    !ResolveDeferredProgram(*P, B, R.Diagnostics))
				{
					return R;
				}

				Os = Owners(*P);
			}
			A.RefreshDeclarationIndexes();
			if (!BindSource(*P, A, Os, R.Diagnostics, O))
			{
				if (R.Diagnostics.empty())
				{
					R.Diagnostics.push_back(A.Compiler.GetError());
				}

				return R;
			}
			// Interface source is a declaration transport. Restore the lossless
			// metadata by canonical linkage/signature, including annotations that
			// cannot be represented by the legacy flattened interface text.
			const auto ParamTypes = [&](const auto& Ps, const std::string& Module, const std::string& Ns)
			{
				std::vector<std::string> Types;
				for (const auto& Q : Ps)
				{
					auto T = A.Type(Q.TypeName, Module, Ns);
					if (Q.bIsVariadic)
					{
						T = "array<" + T + ">";
					}

					if (Q.bIsRef)
					{
						T = (Q.bIsConst ? "const ref " : "ref ") + T;
					}

					Types.push_back(std::move(T));
				}
				return Types;
			};
			const auto FunctionMeta = [&](FDeclMeta& Meta, const std::string& Key)
			{
				for (const auto& Module : P->PrecompiledPackageModules)
				{
					if (Module)
					{
						const auto It = Module->FunctionIndices.find(Key);
						if (It != Module->FunctionIndices.end())
						{
							Meta = Module->Functions[It->second].DeclMeta;
							return;
						}
					}
				}
			};
			const auto RestoreTypes = [&](auto& Ds)
			{
				for (auto& D : Ds)
				{
					if (!D.bPrecompiledPackage)
					{
						continue;
					}

					const auto Owner = A.Linkage(D.Name, D.ModulePath, D.bExported);
					const auto Ns = NamespaceOf(D.Name);
					for (const auto& Module : P->PrecompiledPackageModules)
					{
						if (Module)
						{
							const auto Restore = [&](const auto& B)
							{
								D.DeclMeta = B.DeclMeta;
								for (auto& F : D.Fields)
								{
									const auto& Fields = F.bIsStatic ? B.StaticFields : B.Fields;
									for (const auto& Field : Fields)
									{
										if (Field.Name == F.Name)
										{
											F.DeclMeta = Field.DeclMeta;
											break;
										}
									}
								}
							};
							using TDecl = std::decay_t<decltype(D)>;
							if constexpr (std::is_same_v<TDecl, FInterfaceDecl>)
							{
								for (const auto& B : Module->Interfaces)
								{
									if (B.Name == Owner)
									{
										Restore(B);
										break;
									}
								}
							}
							else
							{
								for (const auto& B : Module->Types)
								{
									if (B.Name == Owner)
									{
										Restore(B);
										break;
									}
								}
							}
						}
					}

					for (auto& M : D.Methods)
					{
						FunctionMeta(M.DeclMeta,
						    MakeMethodFunctionName(
						        Owner, M.Name, ParamTypes(M.Parameters, D.ModulePath, Ns), M.bIsConst));
					}

					using TDecl = std::decay_t<decltype(D)>;
					if constexpr (!std::is_same_v<TDecl, FInterfaceDecl>)
					{
						const auto Dot = D.Name.rfind('.');
						const auto Leaf = Dot == std::string::npos ? D.Name : D.Name.substr(Dot + 1);
						for (auto& C : D.Constructors)
						{
							FunctionMeta(C.DeclMeta,
							    MakeConstructorFunctionName(
							        Owner, Leaf, ParamTypes(C.Parameters, D.ModulePath, Ns)));
						}

						if (D.Destructor)
						{
							FunctionMeta(D.Destructor->DeclMeta, MakeDestructorFunctionName(Owner, Leaf));
						}
					}
				}
			};
			RestoreTypes(P->Structs);
			RestoreTypes(P->Classes);
			RestoreTypes(P->Interfaces);
			for (auto& F : P->Functions)
			{
				if (F.bPrecompiledPackage)
				{
					FunctionMeta(F.DeclMeta, A.FunctionKey(F));
				}
			}

			for (auto& E : P->Enums)
			{
				if (E.bPrecompiledPackage)
				{
					for (const auto& Module : P->PrecompiledPackageModules)
					{
						if (Module)
						{
							for (const auto& BinaryEnum : Module->Enums)
							{
								if (BinaryEnum.Name == A.Linkage(E.Name, E.ModulePath, E.bExported))
								{
									E.DeclMeta = BinaryEnum.DeclMeta;
									for (auto& M : E.Members)
									{
										for (const auto& BM : BinaryEnum.Members)
										{
											if (BM.Name == M.Name)
											{
												M.DeclMeta = BM.DeclMeta;
												break;
											}
										}
									}
								}
							}
						}
					}
				}
			}

			const auto GlobalMeta = [&](FVarDeclStmt& G)
			{
				if (!G.bPrecompiledPackage)
				{
					return;
				}

				const auto Key = A.Linkage(G.Name, G.ModulePath, G.bExported);
				for (const auto& Module : P->PrecompiledPackageModules)
				{
					if (Module)
					{
						const auto Slot = Module->GlobalSlots.find(Key);
						if (Slot != Module->GlobalSlots.end() && Slot->second < Module->GlobalMetadata.size())
						{
							G.DeclMeta = Module->GlobalMetadata[Slot->second].DeclMeta;
							return;
						}
					}
				}
			};
			for (auto& S : P->TopLevelStatements)
			{
				if (S)
				{
					if (S->Kind == EStmtKind::VarDecl)
					{
						GlobalMeta(static_cast<FVarDeclStmt&>(*S));
					}

					else if (S->Kind == EStmtKind::VarDeclGroup)
					{
						for (auto& G : static_cast<FVarDeclGroupStmt&>(*S).Declarations)
						{
							GlobalMeta(*G);
						}
					}
				}
			}

			const std::vector<FAnnotationProcessorDesc> Empty;
			const auto& Processors = O.Registry ? O.Registry->GetProcessors() : Empty;
			if (P->CompileProcessingSession)
			{
				if (!ProcessCompileDeclarations(*P, ECompileProcessingPhase::Bodies, B, R.Diagnostics)) return R;
				Os = Owners(*P);
				auto Session = P->CompileProcessingSession;
				R.Diagnostics.insert(R.Diagnostics.end(), Session->Diagnostics.begin(), Session->Diagnostics.end());
				P->CompileGeneratedOperations = Session->Operations;
				for (auto& Source : P->PackageSourceModules)
				{
					if (!Source.bFromPackage)
					{
						for (const auto& Op : Session->Operations)
						{
							if (Op.Scope.ModuleId == Source.ModulePath)
							{
								Source.CompileGeneratedOperations.push_back(Op);
							}
						}
					}
				}

				P->CompileProcessingFingerprint = Session->Fingerprint();
				Prepared->bCacheable = Prepared->bCacheable && Session->Cacheable;
				R.Dependencies.insert(R.Dependencies.end(), Session->Dependencies.begin(), Session->Dependencies.end());
				// The Bodies phase has already collected the final source metadata.
				for (const auto& D : Session->Metadata->Documents)
				{
					const auto Hash = Runtime::Fnv1a64(14695981039346656037ull, D.Text);
					Append(Prepared->Fingerprint, D.Id);
					AppendNumber(Prepared->Fingerprint, Hash);
					Prepared->SourceDocumentHashes[D.Id] = Hash;
					if (D.Id == D.ModuleId + ":raw")
					{
						Prepared->RawModuleSources[D.ModuleId] = D.Text;
					}
				}
				FinalizeCompileProcessing(*P);
				if (P->ScriptCompileExtensionTask)
				{
					if (!P->ScriptCompileExtensionTask->Close(R.Diagnostics)) return R;
					P->ScriptCompileExtensionTask.reset();
				}
			}
			if (!BindScopedTypeEnvironments(*P, ScopeError))
			{
				R.Diagnostics.push_back(std::move(ScopeError));
				return R;
			}
			if (!A.ValidateTemplateDeclarations(*P))
			{
				R.Diagnostics.push_back(A.Compiler.GetError());
				return R;
			}
			P->bDeclarationsPrepared = true;
			P->PreparationHostFingerprint = Prepared->HostFingerprint;
			Prepared->Declarations = GetCompileDeclarationViews(*P);
			BindCompileViews(Prepared->Declarations, A);
			Prepared->Dependencies = R.Dependencies;
			P->AnnotationDependencies = R.Dependencies;
			const auto SourceFingerprint = std::move(Prepared->Fingerprint);
			Prepared->Fingerprint = Prepared->HostFingerprint;
			const auto& ConstantLimits = P->ConstantEvaluationLimits;
			Prepared->Fingerprint += "$constexpr-1:" + std::to_string(ConstantLimits.MaxWork) + ":" + std::to_string(ConstantLimits.MaxCallDepth) + ":" + std::to_string(ConstantLimits.MaxExpressionDepth) + ":" + std::to_string(ConstantLimits.MaxMemoryBytes) + ":" + std::to_string(ConstantLimits.MaxCacheBytes);

			Append(Prepared->Fingerprint, SourceFingerprint);
			Append(Prepared->Fingerprint, P->CompileProcessingFingerprint);
			std::vector<std::uint8_t> ProcessingBytes;
			std::string ProcessingError;
			if (!EncodeCompileOperations(P->CompileGeneratedOperations, ProcessingBytes, ProcessingError))
			{
				Error(R.Diagnostics, ProcessingError);
				return R;
			}
			AppendNumber(Prepared->Fingerprint,
			    Runtime::Fnv1a64(14695981039346656037ull, ProcessingBytes.data(), ProcessingBytes.size()));
			if (P->SourceMetadata)
			{
				if (!EncodeSourceMetadataForFingerprint(*P->SourceMetadata, ProcessingBytes, ProcessingError))
				{
					Error(R.Diagnostics, ProcessingError);
					return R;
				}
				AppendNumber(Prepared->Fingerprint,
				    Runtime::Fnv1a64(
				        14695981039346656037ull, ProcessingBytes.data(), ProcessingBytes.size()));
			}
			Append(Prepared->Fingerprint, P->EntryModulePath);
			AppendNumber(Prepared->Fingerprint, O.MaxOperations);
			AppendNumber(Prepared->Fingerprint, O.MaxSourceBytes);
			AppendNumber(Prepared->Fingerprint, O.MaxProcessorsPerAnnotation);
			for (const auto& Import : P->Imports)
			{
				Append(Prepared->Fingerprint, Import.ImporterModulePath);
				Append(Prepared->Fingerprint, Import.ResolvedPath);
				AppendNumber(Prepared->Fingerprint, Import.bReExport);
				AppendNumber(Prepared->Fingerprint, Import.bImplicit);
			}
			std::vector<std::string> Visible(P->ProjectVisibleModulePaths.begin(),
			    P->ProjectVisibleModulePaths.end());
			std::sort(Visible.begin(), Visible.end());
			for (const auto& Path : Visible)
			{
				Append(Prepared->Fingerprint, Path);
			}

			for (const auto& Op : Prepared->Operations)
			{
				Append(Prepared->Fingerprint, Op.TargetId);
				Append(Prepared->Fingerprint, Op.Source);
				AppendNumber(Prepared->Fingerprint, Op.Kind);
				AppendNumber(Prepared->Fingerprint, Op.Access);
				Append(Prepared->Fingerprint, Op.GenerationId);
			}
			for (const auto& M : P->PackageSourceModules)
			{
				Append(Prepared->Fingerprint, M.ModulePath);
				Append(Prepared->Fingerprint, M.Source);
			}
			for (const auto& D : Processors)
			{
				Append(Prepared->Fingerprint, D.Name);
				Append(Prepared->Fingerprint, D.ProcessorId);
				Append(Prepared->Fingerprint, D.Version);
				Append(Prepared->Fingerprint, D.ConfigurationKey);
				AppendNumber(Prepared->Fingerprint, D.Targets);
				AppendNumber(Prepared->Fingerprint, D.Operations);
				AppendNumber(Prepared->Fingerprint, D.Order);
			}
			for (const auto& D : R.Dependencies)
			{
				Append(Prepared->Fingerprint, D.Path);
				Append(Prepared->Fingerprint, D.Content);
				AppendNumber(Prepared->Fingerprint, D.bExists);
			}
			P->DeclarationPreparationFingerprint = Prepared->Fingerprint;
			P->PreparationSeal = std::shared_ptr<const FProgramPreparationSeal>(new FProgramPreparationSeal(Prepared->HostFingerprint, Prepared->Fingerprint));
			P->bDeclarationPreparationCacheable = Prepared->bCacheable;
			P->DeclarationGeneratedOperations = Prepared->Operations;
			Prepared->Program = std::move(P);
			R.Prepared = std::move(Prepared);
			return R;
		}
		catch (const FAnalysisCancelled&)
		{
			throw;
		}
		catch (const std::invalid_argument& E)
		{
			const std::string_view Id = E.what();
			if (Id == "diag.memory_native_limit" || Id == "diag.memory_reserved_type" ||
			    Id == "diag.stdlib_native_limit" || Id == "diag.stdlib_reserved_binding")
			{
				R.Diagnostics.push_back(MakeDiagnostic(Id));
			}

			else
			{
				Error(R.Diagnostics, std::string("program preparation failed: ") + E.what());
			}

			return R;
		}
		catch (const std::exception& E)
		{
			Error(R.Diagnostics, std::string("program preparation failed: ") + E.what());
			return R;
		}
		catch (...)
		{
			Error(R.Diagnostics, "program preparation failed");
			return R;
		}
	}

	FProgramPreparationResult VeroScriptProgramPreparation::Prepare(const FProgram& P,
	    const FAnnotationProcessingOptions& O,
	    const std::vector<FNativeFunction>* N,
	    const IHostBindingCatalog* B)
	{
		try
		{
			Check(O);
			std::unique_ptr<FProgram> Working;
			if (!P.bDeclarationsPrepared && P.CompileProcessingSession &&
			    (P.CompileProcessingSession->Options.Registry &&
			        (P.CompileProcessingSession->Options.Registry->HasPhase(ECompileProcessingPhase::RawSource) ||
			            P.CompileProcessingSession->Options.Registry->HasPhase(ECompileProcessingPhase::ActiveSource))))
			{
				FProgramPreparationResult R;
				Error(R.Diagnostics, "source processing preparation requires ownership of the loading session; use the unique program entry point");
				return R;
			}
			{
				const auto* Previous = ActiveAnalysisControl;
				FAnalysisControlScope CloneControl(
				    [&]
				{
					if (Previous && Previous->ShouldCancel && Previous->ShouldCancel())
					{
						return true;
					}

					if (O.CheckCancelled)
					{
						O.CheckCancelled();
					}

					return false;
				},
				    Previous ? Previous->RecordStage : std::function<void(std::string_view, double)>{});
				Working = CloneProgram(P);
			}
			return Prepare(std::move(Working), O, N, B);
		}
		catch (const FAnalysisCancelled&)
		{
			throw;
		}
		catch (const std::exception& E)
		{
			FProgramPreparationResult R;
			Error(R.Diagnostics, std::string("program clone failed: ") + E.what());
			return R;
		}
	}

	FProgramPreparationResult VeroScriptProgramPreparation::PrepareWithProcessing(std::unique_ptr<FProgram> P,
	    const FCompileProcessingOptions& O, const std::vector<FNativeFunction>* N, const IHostBindingCatalog* B)
	{
		FConstantEvaluationRequestScope ConstantRequest(P ? P->ConstantEvaluationLimits : FConstantEvaluationLimits{});
		if (!P)
		{
			FProgramPreparationResult R;
			Error(R.Diagnostics, "cannot prepare a null program");
			return R;
		}
		auto Effective = O;
		if (B)
		{
			for (auto Definition : GetAnnotationDefinitions(*B))
			{
				Effective.AnnotationDefinitions.push_back(std::move(Definition));
			}
		}

		auto S = std::make_shared<FCompileProcessingSession>(std::move(Effective));
		if (S->HasErrors())
		{
			FProgramPreparationResult R;
			R.Diagnostics = S->Diagnostics;
			return R;
		}
		if (P->bDeclarationsPrepared)
		{
			if (P->CompileProcessingFingerprint != S->Fingerprint())
			{
				FProgramPreparationResult R;
				Error(R.Diagnostics,
				    "prepared processing configuration does not match; prepare original input again");
				return R;
			}
			return Prepare(std::move(P), {}, N, B);
		}
		if (O.Registry && (O.Registry->HasPhase(ECompileProcessingPhase::RawSource) || O.Registry->HasPhase(ECompileProcessingPhase::ActiveSource)))
		{
			if (!P->CompileProcessingSession ||
			    P->CompileProcessingSession->Fingerprint() != S->Fingerprint())
			{
				FProgramPreparationResult R;
				Error(R.Diagnostics, "source processing requires the configured source loading service");
				return R;
			}
		}
		else
		{
			if (P->SourceMetadata)
			{
				*S->Metadata = *P->SourceMetadata;
			}

			const auto PreviousDefinitions = std::move(S->Metadata->Definitions);
			S->Metadata->Definitions = S->Options.AnnotationDefinitions;
			for (const auto& D : PreviousDefinitions)
			{
				if (!S->Metadata->FindDefinition(D.Id))
				{
					S->Metadata->Definitions.push_back(D);
				}
			}

			P->CompileProcessingSession = S;
			P->SourceMetadata = S->Metadata;
		}
		return Prepare(std::move(P), {}, N, B);
	}

	namespace
	{
		std::vector<std::size_t> BuildLineOffsets(std::string_view Text)
		{
			std::vector<std::size_t> Offsets;
			Offsets.push_back(0);
			for (std::size_t I = 0; I < Text.size(); ++I)
			{
				if (Text[I] == '\n')
				{
					Offsets.push_back(I + 1);
				}
			}
			return Offsets;
		}

		bool LineColToByteOffset(const std::vector<std::size_t>& LineOffsets, std::size_t TextSize,
		    std::uint32_t Line, std::uint32_t Column, std::size_t& OutOffset)
		{
			if (Line == 0 || Column == 0 || Line > LineOffsets.size())
			{
				return false;
			}
			const std::size_t LineStart = LineOffsets[Line - 1];
			const std::size_t LineEnd = (Line < LineOffsets.size()) ? LineOffsets[Line] : TextSize;
			const std::size_t Offset = LineStart + static_cast<std::size_t>(Column - 1);
			if (Offset > TextSize || Offset > LineEnd)
			{
				return false;
			}
			OutOffset = Offset;
			return true;
		}

		void ByteOffsetToLineCol(const std::vector<std::size_t>& LineOffsets, std::size_t Offset,
		    std::uint32_t& OutLine, std::uint32_t& OutColumn)
		{
			auto It = std::upper_bound(LineOffsets.begin(), LineOffsets.end(), Offset);
			const std::size_t LineIdx = It == LineOffsets.begin() ? 0u : static_cast<std::size_t>((It - LineOffsets.begin()) - 1);
			OutLine = static_cast<std::uint32_t>(LineIdx + 1);
			OutColumn = static_cast<std::uint32_t>((Offset - LineOffsets[LineIdx]) + 1);
		}

		struct FBodyEditSpan
		{
			std::size_t OldBegin = 0;
			std::size_t OldEnd = 0;
			std::size_t NewBegin = 0;
			std::size_t NewEnd = 0;
		};

		struct FModuleShiftMap
		{
			std::string ModulePath;
			std::size_t PrevSize = 0;
			std::size_t CurrSize = 0;
			std::vector<std::size_t> PrevLineOffsets;
			std::vector<std::size_t> CurrLineOffsets;
			std::vector<FBodyEditSpan> Edits;

			bool IsInsideAnyOldEdit(std::size_t Offset) const
			{
				for (const auto& E : Edits)
				{
					if (Offset >= E.OldBegin && Offset < E.OldEnd)
					{
						return true;
					}
				}
				return false;
			}

			bool IsInsideAnyNewEdit(std::size_t Offset) const
			{
				for (const auto& E : Edits)
				{
					if (Offset >= E.NewBegin && Offset < E.NewEnd)
					{
						return true;
					}
				}
				return false;
			}

			bool ShiftByteOffset(std::size_t OldOffset, std::size_t& OutNewOffset, bool bIsEnd) const
			{
				if (OldOffset > PrevSize)
				{
					return false;
				}
				std::ptrdiff_t Delta = 0;
				for (const auto& E : Edits)
				{
					if (bIsEnd ? (OldOffset > E.OldBegin && OldOffset < E.OldEnd)
					           : (OldOffset >= E.OldBegin && OldOffset < E.OldEnd))
					{
						return false;
					}
					if (E.OldEnd <= OldOffset)
					{
						Delta += static_cast<std::ptrdiff_t>(E.NewEnd - E.NewBegin) -
						         static_cast<std::ptrdiff_t>(E.OldEnd - E.OldBegin);
					}
				}
				const std::ptrdiff_t Shifted = static_cast<std::ptrdiff_t>(OldOffset) + Delta;
				if (Shifted < 0 || static_cast<std::size_t>(Shifted) > CurrSize)
				{
					return false;
				}
				OutNewOffset = static_cast<std::size_t>(Shifted);
				return true;
			}

			bool ShiftLineCol(std::uint32_t OldLine, std::uint32_t OldCol,
			    std::uint32_t& OutNewLine, std::uint32_t& OutNewCol, bool bIsEnd) const
			{
				std::size_t OldOffset = 0;
				if (!LineColToByteOffset(PrevLineOffsets, PrevSize, OldLine, OldCol, OldOffset))
				{
					return false;
				}
				std::size_t NewOffset = 0;
				if (!ShiftByteOffset(OldOffset, NewOffset, bIsEnd))
				{
					return false;
				}
				ByteOffsetToLineCol(CurrLineOffsets, NewOffset, OutNewLine, OutNewCol);
				return true;
			}

			bool HasNonZeroShiftAt(std::size_t OldOffset) const
			{
				std::size_t NewOffset = 0;
				if (!ShiftByteOffset(OldOffset, NewOffset, false))
				{
					return true;
				}
				return NewOffset != OldOffset;
			}

			bool HasAnyNonZeroShift() const
			{
				if (PrevSize != CurrSize || PrevLineOffsets != CurrLineOffsets)
				{
					return true;
				}
				for (const auto& E : Edits)
				{
					if (E.OldBegin != E.NewBegin || E.OldEnd != E.NewEnd)
					{
						return true;
					}
				}
				return false;
			}
		};

		bool HasPreprocessorDirectiveLine(std::string_view Text)
		{
			bool bLineStart = true;
			for (std::size_t I = 0; I < Text.size(); ++I)
			{
				const char C = Text[I];
				if (C == '\n')
				{
					bLineStart = true;
				}
				else if (bLineStart)
				{
					if (C == ' ' || C == '\t' || C == '\r')
					{
						continue;
					}
					if (C == '#')
					{
						return true;
					}
					bLineStart = false;
				}
			}
			return false;
		}

		bool BodyTokensHaveDisallowedConstruct(const std::vector<FToken>& Tokens,
		    std::size_t StartTokenIdx, std::size_t EndTokenIdx)
		{
			for (std::size_t I = StartTokenIdx; I <= EndTokenIdx && I < Tokens.size(); ++I)
			{
				const auto& Tok = Tokens[I];
				if (Tok.Kind == ETokenKind::Keyword || Tok.Kind == ETokenKind::Identifier)
				{
					if (Tok.Lexeme == "class" || Tok.Lexeme == "struct" || Tok.Lexeme == "interface" ||
					    Tok.Lexeme == "enum" || Tok.Lexeme == "typedef" || Tok.Lexeme == "using" ||
					    Tok.Lexeme == "decltype" || Tok.Lexeme == "concept")
					{
						return true;
					}
				}
			}
			return false;
		}

		bool IsGeneratedDecl(const FDeclMeta& Meta, const FSourceLocation& Loc)
		{
			return Meta.StableId.rfind("generated:", 0) == 0 ||
			       Loc.FileLabel.rfind("veroscript-generated:", 0) == 0;
		}

		bool IsDeducedReturnSignature(const std::string& ReturnType, const FPlaceholderSpec& Placeholder,
		    bool bHasTrailingReturn)
		{
			if (Placeholder.IsPlaceholder())
			{
				return true;
			}
			if (ReturnType == "auto" || ReturnType == "const auto" || ReturnType == "auto&" ||
			    ReturnType == "const auto&" || ReturnType == "decltype(auto)" ||
			    ReturnType.find("decltype(") != std::string::npos ||
			    ReturnType.find("auto") != std::string::npos)
			{
				if (ReturnType == "auto" || ReturnType.rfind("auto", 0) == 0 ||
				    ReturnType.find(" auto") != std::string::npos ||
				    ReturnType.find("decltype(") != std::string::npos)
				{
					return true;
				}
			}
			if (bHasTrailingReturn && ReturnType.find("decltype(") != std::string::npos)
			{
				return true;
			}
			return false;
		}

		bool SameTemplateParams(const FTemplateParameterList& A, const FTemplateParameterList& B)
		{
			const auto& PA = A.GetParameters();
			const auto& PB = B.GetParameters();
			if (PA.size() != PB.size() || A.GetEnclosingCount() != B.GetEnclosingCount())
			{
				return false;
			}
			for (std::size_t I = 0; I < PA.size(); ++I)
			{
				if (PA[I].Name != PB[I].Name || PA[I].Kind != PB[I].Kind ||
				    PA[I].bIsParameterPack != PB[I].bIsParameterPack ||
				    PA[I].ValueTypeName != PB[I].ValueTypeName ||
				    PA[I].DefaultTypeName != PB[I].DefaultTypeName ||
				    PA[I].DefaultSource != PB[I].DefaultSource ||
				    PA[I].ConceptConstraintName != PB[I].ConceptConstraintName)
				{
					return false;
				}
			}
			return true;
		}

		bool SameFunctionParams(const std::vector<FFunctionParam>& A, const std::vector<FFunctionParam>& B)
		{
			if (A.size() != B.size())
			{
				return false;
			}
			for (std::size_t I = 0; I < A.size(); ++I)
			{
				if (A[I].Name != B[I].Name || A[I].TypeName != B[I].TypeName ||
				    A[I].bIsConst != B[I].bIsConst || A[I].bIsRef != B[I].bIsRef ||
				    A[I].bIsVariadic != B[I].bIsVariadic || A[I].bIsParameterPack != B[I].bIsParameterPack ||
				    A[I].bIsShorthandAuto != B[I].bIsShorthandAuto ||
				    A[I].DefaultValueSource != B[I].DefaultValueSource ||
				    A[I].DeclMeta.Annotations != B[I].DeclMeta.Annotations)
				{
					return false;
				}
			}
			return true;
		}

		bool SameBoundsList(const std::vector<FTypeParamBound>& A, const std::vector<FTypeParamBound>& B)
		{
			if (A.size() != B.size())
			{
				return false;
			}
			for (std::size_t I = 0; I < A.size(); ++I)
			{
				if (A[I].TypeParam != B[I].TypeParam || A[I].InterfaceTypeName != B[I].InterfaceTypeName)
				{
					return false;
				}
			}
			return true;
		}

		struct FCallableSlot
		{
			enum class EKind : std::uint8_t
			{
				Function,
				ClassMethod,
				ClassCtor,
				ClassDtor,
				StructMethod,
				StructCtor,
				StructDtor,
				InterfaceMethod
			};
			EKind Kind = EKind::Function;
			std::size_t OwnerIndex = 0;
			std::size_t MemberIndex = 0;
			bool bConstexpr = false;
			bool bDeducedReturn = false;
			const FBlockStmt* Body = nullptr;
			std::string StableId;
			std::size_t BodyBegin = 0;
			std::size_t BodyEnd = 0;
			std::size_t StartTokenIdx = 0;
			std::size_t EndTokenIdx = 0;
		};

		bool LocateBodySpanInTokens(const std::vector<FToken>& Tokens,
		    const std::vector<std::size_t>& TokenByteOffsets,
		    const std::vector<std::size_t>& LineOffsets, std::size_t SourceSize,
		    const FBlockStmt& Body, std::size_t& OutBegin, std::size_t& OutEnd,
		    std::size_t& OutStartTok, std::size_t& OutEndTok)
		{
			std::size_t TargetOffset = 0;
			if (!LineColToByteOffset(LineOffsets, SourceSize, Body.Location.Line, Body.Location.Column, TargetOffset))
			{
				return false;
			}
			auto It = std::lower_bound(TokenByteOffsets.begin(), TokenByteOffsets.end(), TargetOffset);
			if (It == TokenByteOffsets.end() || *It != TargetOffset)
			{
				return false;
			}
			const std::size_t StartIdx = static_cast<std::size_t>(It - TokenByteOffsets.begin());
			if (StartIdx >= Tokens.size() || Tokens[StartIdx].Lexeme != "{")
			{
				return false;
			}
			int Depth = 0;
			for (std::size_t I = StartIdx; I < Tokens.size(); ++I)
			{
				if (Tokens[I].Lexeme == "{")
				{
					++Depth;
				}
				else if (Tokens[I].Lexeme == "}")
				{
					--Depth;
					if (Depth == 0)
					{
						OutBegin = TokenByteOffsets[StartIdx];
						OutEnd = TokenByteOffsets[I] + 1;
						OutStartTok = StartIdx;
						OutEndTok = I;
						return OutBegin < OutEnd && OutEnd <= SourceSize;
					}
				}
			}
			return false;
		}

		struct FAstPositionShifter
		{
			const FModuleShiftMap& Shift;
			const std::string& ModulePath;
			std::unordered_set<const FBlockStmt*> ReplacedBodies;
			std::unordered_map<const FDeferredSyntax*, std::shared_ptr<const FDeferredSyntax>> ShiftedDeferred;
			bool bFailed = false;

			void ShiftLocation(FSourceLocation& Loc, bool bIsEnd = false)
			{
				if (bFailed || Loc.FileLabel != ModulePath || Loc.Line == 0 || Loc.Column == 0)
				{
					return;
				}
				std::uint32_t NewLine = 0, NewCol = 0;
				if (!Shift.ShiftLineCol(Loc.Line, Loc.Column, NewLine, NewCol, bIsEnd))
				{
					bFailed = true;
					return;
				}
				Loc.Line = NewLine;
				Loc.Column = NewCol;
			}

			void ShiftAnnPos(FAnnotationSourcePosition& Pos, bool bIsEnd = false)
			{
				if (bFailed || Pos.FileLabel != ModulePath || Pos.Line == 0 || Pos.Column == 0)
				{
					return;
				}
				std::uint32_t NewLine = 0, NewCol = 0;
				if (!Shift.ShiftLineCol(Pos.Line, Pos.Column, NewLine, NewCol, bIsEnd))
				{
					bFailed = true;
					return;
				}
				Pos.Line = NewLine;
				Pos.Column = NewCol;
			}

			void ShiftAnnRange(FAnnotationSourceRange& Range)
			{
				ShiftAnnPos(Range.Begin, false);
				ShiftAnnPos(Range.End, true);
			}

			void ShiftSourceRange(FSourceRange& Range)
			{
				if (bFailed || Range.SourceId != ModulePath)
				{
					return;
				}
				if (Range.Begin != 0 || Range.End != 0)
				{
					std::size_t NewBegin = 0, NewEnd = 0;
					if (!Shift.ShiftByteOffset(Range.Begin, NewBegin, false) ||
					    !Shift.ShiftByteOffset(Range.End, NewEnd, true))
					{
						bFailed = true;
						return;
					}
					Range.Begin = NewBegin;
					Range.End = NewEnd;
				}
				ShiftAnnRange(Range.Position);
			}

			void ShiftAnnotationArg(FAnnotationArgument& Arg)
			{
				ShiftAnnRange(Arg.Range);
				for (auto& Child : Arg.Children)
				{
					ShiftAnnotationArg(Child);
				}
			}

			void ShiftDeclMeta(FDeclMeta& Meta, bool bClearSourceStableId = true)
			{
				if (bFailed) return;
				if (bClearSourceStableId && Meta.StableId.rfind("source:", 0) == 0)
				{
					Meta.StableId.clear();
				}
				if (Meta.SourceRange.SourceId == ModulePath)
				{
					// Let CollectProgramSourceMetadata recompute exact declaration extent for the modified module.
					ShiftSourceRange(Meta.SourceRange);
				}
				for (auto& Ann : Meta.Annotations)
				{
					ShiftAnnRange(Ann.Range);
					ShiftAnnPos(Ann.NamePosition, false);
					for (auto& Arg : Ann.Arguments)
					{
						ShiftAnnotationArg(Arg);
					}
				}
				for (auto It = Meta.Comments.begin(); It != Meta.Comments.end();)
				{
					if (It->Range.SourceId == ModulePath && Shift.IsInsideAnyOldEdit(It->Range.Begin))
					{
						It = Meta.Comments.erase(It);
						continue;
					}
					ShiftSourceRange(It->Range);
					ShiftSourceRange(It->Origin.Range);
					++It;
				}
			}

			void ShiftDeferredPtr(std::shared_ptr<const FDeferredSyntax>& Ptr)
			{
				if (bFailed || !Ptr) return;
				if (Ptr->Range.SourceId != ModulePath) return;
				if (const auto It = ShiftedDeferred.find(Ptr.get()); It != ShiftedDeferred.end())
				{
					Ptr = It->second;
					return;
				}
				auto Copy = std::make_shared<FDeferredSyntax>(*Ptr);
				ShiftSourceRange(Copy->Range);
				ShiftedDeferred.emplace(Ptr.get(), Copy);
				Ptr = std::move(Copy);
			}

			void ShiftPlaceholder(FPlaceholderSpec& Spec)
			{
				ShiftLocation(Spec.Location);
				ShiftSourceRange(Spec.SourceRange);
			}

			void ShiftRequiresClause(FRequiresClause& Clause)
			{
				ShiftLocation(Clause.Location);
				ShiftSourceRange(Clause.SourceRange);
				if (Clause.Condition) ShiftExpr(*Clause.Condition);
			}

			void ShiftTemplateParams(FTemplateParameterList& List)
			{
				if (List.IsEmpty()) return;
				auto Params = List.GetParameters();
				for (auto& P : Params)
				{
					ShiftLocation(P.Location);
					ShiftLocation(P.PendingDefaultLocation);
					if (P.DefaultValue)
					{
						auto ClonedDefault = CloneExpression(*P.DefaultValue);
						if (ClonedDefault)
						{
							ShiftExpr(*ClonedDefault);
							P.DefaultValue = std::move(ClonedDefault);
						}
					}
				}
				List.Assign(std::move(Params), List.GetEnclosingCount());
			}

			void ShiftFunctionParam(FFunctionParam& Param)
			{
				ShiftPlaceholder(Param.TypePlaceholder);
				if (Param.DefaultValue) ShiftExpr(*Param.DefaultValue);
				ShiftDeclMeta(Param.DeclMeta);
			}

			void ShiftExpr(FExpr& Expr)
			{
				if (bFailed) return;
				ShiftLocation(Expr.Location);
				ShiftSourceRange(Expr.SourceRange);
				ShiftDeclMeta(Expr.DeclMeta, false);
				ShiftDeferredPtr(Expr.DeferredSyntax);
				switch (Expr.Kind)
				{
				case EExprKind::Unary:
				{
					auto& E = static_cast<FUnaryExpr&>(Expr);
					if (E.Operand) ShiftExpr(*E.Operand);
					break;
				}
				case EExprKind::Binary:
				{
					auto& E = static_cast<FBinaryExpr&>(Expr);
					if (E.Left) ShiftExpr(*E.Left);
					if (E.Right) ShiftExpr(*E.Right);
					break;
				}
				case EExprKind::Assign:
				{
					auto& E = static_cast<FAssignExpr&>(Expr);
					if (E.Target) ShiftExpr(*E.Target);
					if (E.Value) ShiftExpr(*E.Value);
					break;
				}
				case EExprKind::Conditional:
				{
					auto& E = static_cast<FConditionalExpr&>(Expr);
					if (E.Condition) ShiftExpr(*E.Condition);
					if (E.ThenExpr) ShiftExpr(*E.ThenExpr);
					if (E.ElseExpr) ShiftExpr(*E.ElseExpr);
					break;
				}
				case EExprKind::Ref:
				{
					auto& E = static_cast<FRefExpr&>(Expr);
					if (E.Operand) ShiftExpr(*E.Operand);
					break;
				}
				case EExprKind::Call:
				{
					auto& E = static_cast<FCallExpr&>(Expr);
					if (E.CalleeExpr) ShiftExpr(*E.CalleeExpr);
					for (auto& Arg : E.Arguments) if (Arg) ShiftExpr(*Arg);
					break;
				}
				case EExprKind::MemberAccess:
				{
					auto& E = static_cast<FMemberAccessExpr&>(Expr);
					if (E.Object) ShiftExpr(*E.Object);
					ShiftLocation(E.SeparatorLocation);
					break;
				}
				case EExprKind::MethodCall:
				{
					auto& E = static_cast<FMethodCallExpr&>(Expr);
					if (E.Object) ShiftExpr(*E.Object);
					ShiftLocation(E.SeparatorLocation);
					for (auto& Arg : E.Arguments) if (Arg) ShiftExpr(*Arg);
					break;
				}
				case EExprKind::IndexAccess:
				{
					auto& E = static_cast<FIndexAccessExpr&>(Expr);
					if (E.Object) ShiftExpr(*E.Object);
					if (E.Index) ShiftExpr(*E.Index);
					break;
				}
				case EExprKind::ArrayInit:
				{
					auto& E = static_cast<FArrayInitExpr&>(Expr);
					for (auto& Elem : E.Elements) if (Elem) ShiftExpr(*Elem);
					for (auto& Des : E.DesignatedEntries)
					{
						ShiftLocation(Des.FieldLocation);
						ShiftSourceRange(Des.FieldRange);
						if (Des.Value) ShiftExpr(*Des.Value);
					}
					break;
				}
				case EExprKind::MapInit:
				{
					auto& E = static_cast<FMapInitExpr&>(Expr);
					for (auto& Entry : E.Entries)
					{
						if (Entry.Key) ShiftExpr(*Entry.Key);
						if (Entry.Value) ShiftExpr(*Entry.Value);
					}
					break;
				}
				case EExprKind::PackExpansion:
				{
					auto& E = static_cast<FPackExpansionExpr&>(Expr);
					if (E.Pattern) ShiftExpr(*E.Pattern);
					ShiftLocation(E.EllipsisLocation);
					break;
				}
				case EExprKind::SizeofPack:
				{
					auto& E = static_cast<FSizeofPackExpr&>(Expr);
					ShiftLocation(E.PackNameLocation);
					ShiftSourceRange(E.PackNameRange);
					break;
				}
				case EExprKind::Fold:
				{
					auto& E = static_cast<FFoldExpr&>(Expr);
					if (E.PackPattern) ShiftExpr(*E.PackPattern);
					if (E.Init) ShiftExpr(*E.Init);
					ShiftLocation(E.OperatorLocation);
					ShiftLocation(E.EllipsisLocation);
					break;
				}
				case EExprKind::Requires:
				{
					auto& E = static_cast<FRequiresExpr&>(Expr);
					for (auto& P : E.Parameters) ShiftLocation(P.Location);
					for (auto& Item : E.Items)
					{
						if (Item.Expression) ShiftExpr(*Item.Expression);
						ShiftLocation(Item.Location);
						ShiftSourceRange(Item.SourceRange);
					}
					break;
				}
				case EExprKind::Lambda:
				{
					auto& E = static_cast<FLambdaExpr&>(Expr);
					for (auto& Cap : E.Captures)
					{
						if (Cap.Initializer) ShiftExpr(*Cap.Initializer);
						ShiftLocation(Cap.Location);
						ShiftSourceRange(Cap.SourceRange);
						ShiftSourceRange(Cap.NameRange);
					}
					for (auto& P : E.Parameters) ShiftFunctionParam(P);
					ShiftTemplateParams(E.TemplateParameters);
					ShiftRequiresClause(E.RequiresClause);
					ShiftPlaceholder(E.ReturnPlaceholder);
					ShiftLocation(E.TrailingReturnArrowLocation);
					if (E.Body) ShiftBlock(*E.Body);
					if (E.ExpressionBody) ShiftExpr(*E.ExpressionBody);
					break;
				}
				default:
					break;
				}
			}

			void ShiftBlock(FBlockStmt& Block)
			{
				if (bFailed || ReplacedBodies.count(&Block)) return;
				ShiftLocation(Block.Location);
				ShiftSourceRange(Block.SourceRange);
				ShiftDeclMeta(Block.DeclMeta, false);
				ShiftDeferredPtr(Block.DeclarationContext);
				ShiftDeferredPtr(Block.DeferredSyntax);
				ShiftDeferredPtr(Block.BodyContext);
				ShiftDeferredPtr(Block.EndContext);
				for (auto& S : Block.Statements)
				{
					if (S) ShiftStmt(*S);
				}
			}

			void ShiftStmt(FStmt& Stmt)
			{
				if (bFailed) return;
				if (Stmt.Kind == EStmtKind::Block)
				{
					ShiftBlock(static_cast<FBlockStmt&>(Stmt));
					return;
				}
				ShiftLocation(Stmt.Location);
				ShiftSourceRange(Stmt.SourceRange);
				ShiftDeclMeta(Stmt.DeclMeta, Stmt.Kind == EStmtKind::VarDecl);
				ShiftDeferredPtr(Stmt.DeclarationContext);
				ShiftDeferredPtr(Stmt.DeferredSyntax);
				switch (Stmt.Kind)
				{
				case EStmtKind::Expr:
				{
					auto& S = static_cast<FExprStmt&>(Stmt);
					if (S.Expression) ShiftExpr(*S.Expression);
					break;
				}
				case EStmtKind::VarDecl:
				{
					auto& S = static_cast<FVarDeclStmt&>(Stmt);
					if (S.Initializer) ShiftExpr(*S.Initializer);
					ShiftPlaceholder(S.TypePlaceholder);
					break;
				}
				case EStmtKind::VarDeclGroup:
				{
					auto& S = static_cast<FVarDeclGroupStmt&>(Stmt);
					for (auto& D : S.Declarations) if (D) ShiftStmt(*D);
					break;
				}
				case EStmtKind::StructuredBinding:
				{
					auto& S = static_cast<FStructuredBindingStmt&>(Stmt);
					ShiftPlaceholder(S.Placeholder);
					for (auto& N : S.Names)
					{
						ShiftLocation(N.Location);
						ShiftSourceRange(N.SourceRange);
					}
					if (S.Initializer) ShiftExpr(*S.Initializer);
					break;
				}
				case EStmtKind::Return:
				{
					auto& S = static_cast<FReturnStmt&>(Stmt);
					if (S.Value) ShiftExpr(*S.Value);
					break;
				}
				case EStmtKind::Try:
				{
					auto& S = static_cast<FTryStmt&>(Stmt);
					if (S.TryBlock) ShiftBlock(*S.TryBlock);
					for (auto& C : S.Catches)
					{
						ShiftLocation(C.Location);
						ShiftLocation(C.NameLocation);
						if (C.Body) ShiftBlock(*C.Body);
					}
					if (S.FinallyBlock) ShiftBlock(*S.FinallyBlock);
					break;
				}
				case EStmtKind::Throw:
				{
					auto& S = static_cast<FThrowStmt&>(Stmt);
					if (S.Value) ShiftExpr(*S.Value);
					break;
				}
				case EStmtKind::If:
				{
					auto& S = static_cast<FIfStmt&>(Stmt);
					if (S.Init) ShiftStmt(*S.Init);
					ShiftLocation(S.InitSemicolonLocation);
					if (S.Condition) ShiftExpr(*S.Condition);
					if (S.ThenBranch) ShiftBlock(*S.ThenBranch);
					if (S.ElseBranch) ShiftBlock(*S.ElseBranch);
					break;
				}
				case EStmtKind::While:
				{
					auto& S = static_cast<FWhileStmt&>(Stmt);
					if (S.Condition) ShiftExpr(*S.Condition);
					if (S.Body) ShiftBlock(*S.Body);
					break;
				}
				case EStmtKind::DoWhile:
				{
					auto& S = static_cast<FDoWhileStmt&>(Stmt);
					if (S.Body) ShiftBlock(*S.Body);
					if (S.Condition) ShiftExpr(*S.Condition);
					break;
				}
				case EStmtKind::For:
				{
					auto& S = static_cast<FForStmt&>(Stmt);
					if (S.Init) ShiftStmt(*S.Init);
					for (auto& E : S.InitExpressions) if (E) ShiftExpr(*E);
					if (S.Condition) ShiftExpr(*S.Condition);
					if (S.Step) ShiftExpr(*S.Step);
					for (auto& E : S.StepExpressions) if (E) ShiftExpr(*E);
					if (S.Body) ShiftBlock(*S.Body);
					break;
				}
				case EStmtKind::ForEach:
				{
					auto& S = static_cast<FForEachStmt&>(Stmt);
					for (auto& B : S.StructuredBindings)
					{
						ShiftLocation(B.Location);
						ShiftSourceRange(B.SourceRange);
					}
					ShiftPlaceholder(S.ElementPlaceholder);
					if (S.Collection) ShiftExpr(*S.Collection);
					if (S.Body) ShiftBlock(*S.Body);
					break;
				}
				case EStmtKind::Switch:
				{
					auto& S = static_cast<FSwitchStmt&>(Stmt);
					if (S.Init) ShiftStmt(*S.Init);
					ShiftLocation(S.InitSemicolonLocation);
					if (S.Discriminant) ShiftExpr(*S.Discriminant);
					for (auto& Case : S.Cases)
					{
						for (auto& L : Case.Labels) if (L) ShiftExpr(*L);
						if (Case.Body) ShiftBlock(*Case.Body);
					}
					break;
				}
				default:
					break;
				}
			}

			void ShiftField(FFieldDecl& F)
			{
				ShiftLocation(F.Location);
				if (F.DefaultValue) ShiftExpr(*F.DefaultValue);
				ShiftDeclMeta(F.DeclMeta);
			}

			void ShiftMethod(FMethodDecl& M)
			{
				ShiftTemplateParams(M.TemplateParameters);
				ShiftRequiresClause(M.RequiresClause);
				for (auto& P : M.Parameters) ShiftFunctionParam(P);
				ShiftLocation(M.Location);
				ShiftPlaceholder(M.ReturnPlaceholder);
				ShiftLocation(M.TrailingReturnArrowLocation);
				ShiftSourceRange(M.TrailingReturnRange);
				ShiftDeclMeta(M.DeclMeta);
				if (M.Body) ShiftBlock(*M.Body);
			}

			void ShiftCtor(FConstructorDecl& C)
			{
				ShiftTemplateParams(C.TemplateParameters);
				ShiftRequiresClause(C.RequiresClause);
				for (auto& P : C.Parameters) ShiftFunctionParam(P);
				for (auto& B : C.BaseInits)
				{
					ShiftLocation(B.Location);
					for (auto& Arg : B.Args) if (Arg) ShiftExpr(*Arg);
				}
				for (auto& F : C.FieldInits)
				{
					ShiftLocation(F.Location);
					for (auto& Arg : F.Args) if (Arg) ShiftExpr(*Arg);
				}
				ShiftLocation(C.Location);
				ShiftDeclMeta(C.DeclMeta);
				if (C.Body) ShiftBlock(*C.Body);
			}

			void ShiftDtor(FDestructorDecl& D)
			{
				ShiftLocation(D.Location);
				ShiftDeclMeta(D.DeclMeta);
				if (D.Body) ShiftBlock(*D.Body);
			}

			void ShiftProgram(FProgram& P)
			{
				for (auto& I : P.Imports) ShiftLocation(I.Location);
				for (auto& N : P.Namespaces)
				{
					ShiftLocation(N.Location);
					ShiftDeclMeta(N.DeclMeta);
				}
				for (auto& U : P.UsingNamespaces) ShiftLocation(U.Location);
				for (auto& A : P.TypeAliases)
				{
					if (A.ModulePath != ModulePath) continue;
					ShiftTemplateParams(A.TemplateParameters);
					ShiftDeferredPtr(A.DeclarationContext);
					ShiftLocation(A.Location);
					ShiftDeclMeta(A.DeclMeta);
				}
				for (auto& C : P.Concepts)
				{
					if (C.ModulePath != ModulePath) continue;
					ShiftTemplateParams(C.TemplateParameters);
					ShiftDeferredPtr(C.DeclarationContext);
					if (C.Constraint) ShiftExpr(*C.Constraint);
					ShiftLocation(C.Location);
					ShiftSourceRange(C.SourceRange);
					ShiftDeclMeta(C.DeclMeta);
				}
				for (auto& E : P.Enums)
				{
					if (E.ModulePath != ModulePath) continue;
					ShiftDeferredPtr(E.DeclarationContext);
					ShiftLocation(E.Location);
					ShiftDeclMeta(E.DeclMeta);
					for (auto& M : E.Members)
					{
						ShiftLocation(M.Location);
						ShiftDeclMeta(M.DeclMeta);
						if (M.Initializer) ShiftExpr(*M.Initializer);
					}
				}
				for (auto& I : P.Interfaces)
				{
					if (I.ModulePath != ModulePath) continue;
					ShiftTemplateParams(I.TemplateParameters);
					ShiftDeferredPtr(I.DeclarationContext);
					ShiftRequiresClause(I.RequiresClause);
					ShiftLocation(I.Location);
					ShiftDeclMeta(I.DeclMeta);
					for (auto& F : I.Fields) ShiftField(F);
					for (auto& M : I.Methods) ShiftMethod(M);
					for (auto& Fr : I.Friends)
					{
						ShiftLocation(Fr.Location);
						for (auto& Param : Fr.Parameters) ShiftFunctionParam(Param);
					}
				}
				for (auto& S : P.Structs)
				{
					if (S.ModulePath != ModulePath) continue;
					ShiftTemplateParams(S.TemplateParameters);
					ShiftDeferredPtr(S.DeclarationContext);
					ShiftRequiresClause(S.RequiresClause);
					ShiftLocation(S.Location);
					ShiftDeclMeta(S.DeclMeta);
					for (auto& F : S.Fields) ShiftField(F);
					for (auto& M : S.Methods) ShiftMethod(M);
					for (auto& C : S.Constructors) ShiftCtor(C);
					if (S.Destructor) ShiftDtor(*S.Destructor);
					for (auto& U : S.UsingMembers) ShiftLocation(U.Location);
					for (auto& Fr : S.Friends)
					{
						ShiftLocation(Fr.Location);
						for (auto& Param : Fr.Parameters) ShiftFunctionParam(Param);
					}
				}
				for (auto& C : P.Classes)
				{
					if (C.ModulePath != ModulePath) continue;
					ShiftTemplateParams(C.TemplateParameters);
					ShiftDeferredPtr(C.DeclarationContext);
					ShiftRequiresClause(C.RequiresClause);
					ShiftLocation(C.Location);
					ShiftDeclMeta(C.DeclMeta);
					for (auto& F : C.Fields) ShiftField(F);
					for (auto& M : C.Methods) ShiftMethod(M);
					for (auto& Ct : C.Constructors) ShiftCtor(Ct);
					if (C.Destructor) ShiftDtor(*C.Destructor);
					if (C.ClassDefaults) ShiftBlock(*C.ClassDefaults);
					for (auto& U : C.UsingMembers) ShiftLocation(U.Location);
					for (auto& Fr : C.Friends)
					{
						ShiftLocation(Fr.Location);
						for (auto& Param : Fr.Parameters) ShiftFunctionParam(Param);
					}
				}
				for (auto& F : P.Functions)
				{
					if (F.ModulePath != ModulePath) continue;
					ShiftTemplateParams(F.TemplateParameters);
					ShiftRequiresClause(F.RequiresClause);
					for (auto& Param : F.Parameters) ShiftFunctionParam(Param);
					ShiftLocation(F.Location);
					ShiftPlaceholder(F.ReturnPlaceholder);
					ShiftLocation(F.TrailingReturnArrowLocation);
					ShiftSourceRange(F.TrailingReturnRange);
					ShiftDeclMeta(F.DeclMeta);
					if (F.Body) ShiftBlock(*F.Body);
				}
				for (auto& Stmt : P.TopLevelStatements)
				{
					if (Stmt && Stmt->ModulePath == ModulePath)
					{
						ShiftStmt(*Stmt);
					}
				}
				for (auto& Spec : P.DecltypeSpecs)
				{
					ShiftLocation(Spec.Location);
					ShiftSourceRange(Spec.SourceRange);
					if (Spec.Expression) ShiftExpr(*Spec.Expression);
				}
			}
		};

		bool AreDependenciesStillValid(const FPreparedProgram& PreviousPrepared,
		    const FCompileProcessingOptions& EffectiveProcessing,
		    const FProgram& CurrentProgram)
		{
			const auto& Deps = PreviousPrepared.GetDependencies();
			if (Deps.empty())
			{
				return true;
			}
			const auto& Env = CurrentProgram.ModuleEnvironment;
			const FResourceWork Work{
			    [&]()
			    {
				    CheckAnalysisCancellation();
				    if (EffectiveProcessing.CheckCancelled) EffectiveProcessing.CheckCancelled();
			    },
			    EffectiveProcessing.MaxInputBytes};
			for (const auto& Dep : Deps)
			{
				CheckAnalysisCancellation();
				if (EffectiveProcessing.CheckCancelled)
				{
					EffectiveProcessing.CheckCancelled();
				}
				std::string Content;
				bool bExists = false;
				if (IsResourceDependencyId(Dep.Path))
				{
					if (!Env)
					{
						return false;
					}
					bExists = Env->ReadResourceDependency(Dep.Path, Work, Content);
				}
				else if (EffectiveProcessing.ReadDependency)
				{
					bExists = EffectiveProcessing.ReadDependency(Dep.Path, Content);
				}
				else
				{
					return false;
				}
				if (bExists != Dep.bExists || Content != Dep.Content)
				{
					return false;
				}
			}
			return true;
		}
	} // namespace

	FBodyOnlyDeltaResult VeroScriptProgramPreparation::TryPrepareBodyOnlyDelta(
	    const FPreparedProgram& PreviousPrepared,
	    const FProgram& CurrentProgram,
	    const FBodyOnlyDeltaOptions& Options)
	{
		FBodyOnlyDeltaResult Out;
		auto Reject = [&](EBodyDeltaRejectReason Reason, std::string Detail) -> FBodyOnlyDeltaResult
		{
			Out.bApplied = false;
			Out.RejectReason = Reason;
			Out.RejectDetail = std::move(Detail);
			return Out;
		};

		try
		{
			Check(Options.Annotation);
			if (!Options.bPreviousDiagnosticFree)
			{
				return Reject(EBodyDeltaRejectReason::CandidateHasDiagnostics,
				    "previous prepared candidate had diagnostics");
			}
			if (!PreviousPrepared.IsCacheable() || !PreviousPrepared.Program ||
			    !PreviousPrepared.Program->bDeclarationsPrepared)
			{
				return Reject(EBodyDeltaRejectReason::CandidateNotReusable,
				    "previous prepared program is not cacheable or not prepared");
			}
			if (CurrentProgram.bDeclarationsPrepared)
			{
				return Reject(EBodyDeltaRejectReason::InvalidInput,
				    "current program is already prepared");
			}
			if (Options.Annotation.Registry)
			{
				return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
				    "legacy annotation processor registry does not expose body-observation capabilities");
			}

			const auto& PrevProgram = *PreviousPrepared.Program;
			const auto EffectiveLimits = CurrentConstantEvaluationRequest()
			    ? CurrentConstantEvaluationRequest()->Limits
			    : CurrentProgram.ConstantEvaluationLimits;
			if (!EffectiveLimits.MaxWork || !EffectiveLimits.MaxCallDepth ||
			    !EffectiveLimits.MaxExpressionDepth || !EffectiveLimits.MaxMemoryBytes)
			{
				return Reject(EBodyDeltaRejectReason::ConfigOrLimitsMismatch,
				    "invalid constant evaluation limits");
			}
			if (PrevProgram.ConstantEvaluationLimits.MaxWork != EffectiveLimits.MaxWork ||
			    PrevProgram.ConstantEvaluationLimits.MaxCallDepth != EffectiveLimits.MaxCallDepth ||
			    PrevProgram.ConstantEvaluationLimits.MaxExpressionDepth != EffectiveLimits.MaxExpressionDepth ||
			    PrevProgram.ConstantEvaluationLimits.MaxMemoryBytes != EffectiveLimits.MaxMemoryBytes ||
			    PrevProgram.ConstantEvaluationLimits.MaxCacheBytes != EffectiveLimits.MaxCacheBytes)
			{
				return Reject(EBodyDeltaRejectReason::ConfigOrLimitsMismatch,
				    "constant evaluation limits changed");
			}

			// 1. Host verification and optional strict equivalent cross-instance rebind.
			const bool bExactHost = PreviousPrepared.MatchesHost(Options.Natives, Options.Bindings);
			bool bHostRebound = false;
			if (!bExactHost)
			{
				if (!Options.bAllowEquivalentHostRebind)
				{
					return Reject(EBodyDeltaRejectReason::HostMismatch,
					    "host binding identity differs and equivalent rebinding is disabled");
				}
				const std::string CurrentSemanticHost = SemanticHostIdentity(Options.Natives, Options.Bindings);
				if (PreviousPrepared.SemanticHostFingerprint.empty() ||
				    PreviousPrepared.SemanticHostFingerprint != CurrentSemanticHost)
				{
					return Reject(EBodyDeltaRejectReason::HostMismatch,
					    "host binding semantics are not proven equivalent");
				}
				bHostRebound = true;
			}

			// 2. Processing options, processor capability matrix, and extension/dependency checks.
			FCompileProcessingOptions EffectiveProcessing = Options.Processing;
			if (CurrentProgram.ScriptCompileExtensionTask)
			{
				EffectiveProcessing = CurrentProgram.ScriptCompileExtensionTask->GetProcessingOptions();
			}
			else if (CurrentProgram.CompileProcessingSession)
			{
				EffectiveProcessing = CurrentProgram.CompileProcessingSession->Options;
			}
			if (Options.Bindings)
			{
				for (auto Def : GetAnnotationDefinitions(*Options.Bindings))
				{
					bool bExists = false;
					for (const auto& Existing : EffectiveProcessing.AnnotationDefinitions)
					{
						if (Existing.Id == Def.Id)
						{
							bExists = true;
							break;
						}
					}
					if (!bExists)
					{
						EffectiveProcessing.AnnotationDefinitions.push_back(std::move(Def));
					}
				}
			}

			if (!PreviousPrepared.MatchesProcessing(EffectiveProcessing, Options.Bindings))
			{
				return Reject(EBodyDeltaRejectReason::ConfigOrLimitsMismatch,
				    "compile processing configuration changed");
			}
			if (CurrentProgram.CompileProcessingSession &&
			    (!CurrentProgram.CompileProcessingSession->Cacheable ||
			        !CurrentProgram.CompileProcessingSession->Diagnostics.empty() ||
			        !CurrentProgram.CompileProcessingSession->ReplayOperations.empty()))
			{
				return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
				    "current processing session is non-cacheable or has diagnostics/replay operations");
			}

			// Capability matrix audit (zero hardcoded host/GUI/annotation special cases).
			if (const auto& Registry = EffectiveProcessing.Registry)
			{
				if (!Registry->IsFrozen())
				{
					return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
					    "compile processor registry is not frozen");
				}
				for (const auto& Desc : Registry->GetProcessors())
				{
					if (!Desc.Cacheable || Desc.Version.empty())
					{
						return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
						    "unversioned or non-cacheable compile processor: " + Desc.ProcessorId);
					}
					if (Desc.Capabilities.bPositionSensitive)
					{
						return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
						    "position-sensitive compile processor: " + Desc.ProcessorId);
					}
					if (Desc.Capabilities.bRequiresSyntaxNodes || Desc.Capabilities.bReadsComments)
					{
						return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
						    "syntax/comment observing compile processor: " + Desc.ProcessorId);
					}
					if ((Desc.Phases & CompilePhaseMask(ECompileProcessingPhase::Bodies)) &&
					    Desc.Capabilities.bBodyPhaseCanAffectDeclarations)
					{
						return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
						    "body-phase processor can affect declarations: " + Desc.ProcessorId);
					}
					if (Desc.Capabilities.BodyReadPhases != 0u &&
					    (Desc.Phases & Desc.Capabilities.BodyReadPhases) != 0u)
					{
						return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
						    "processor observes function bodies: " + Desc.ProcessorId);
					}
					if (Desc.Operations &
					    (CompileOperationMask(ECompileOperation::CompleteBody) |
					        CompileOperationMask(ECompileOperation::ReplaceBody) |
					        CompileOperationMask(ECompileOperation::EditSource) |
					        CompileOperationMask(ECompileOperation::SetMetadata)))
					{
						return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
						    "processor rewrites bodies, source, or metadata: " + Desc.ProcessorId);
					}
					for (const auto& Sub : Desc.Subscriptions)
					{
						if (Sub.Event == ECompileProcessingEvent::Syntax ||
						    Sub.Event == ECompileProcessingEvent::Comment)
						{
							return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
							    "processor subscribes to syntax/comment events: " + Desc.ProcessorId);
						}
					}
				}
			}

			if (!AreDependenciesStillValid(PreviousPrepared, EffectiveProcessing, CurrentProgram))
			{
				return Reject(EBodyDeltaRejectReason::DependenciesChanged,
				    "processor or resource dependencies changed");
			}
			if (CurrentProgram.ScriptCompileExtensionTask)
			{
				const auto& TaskOpts = CurrentProgram.ScriptCompileExtensionTask->GetProcessingOptions();
				if (!TaskOpts.bCacheable || TaskOpts.ImplementationFingerprint.empty())
				{
					return Reject(EBodyDeltaRejectReason::ProcessorIncompatible,
					    "script compile extension task is not cacheable");
				}
				if (!CurrentProgram.ScriptCompileExtensionTask->MatchesPreparedProgram(PreviousPrepared, Options.Bindings))
				{
					return Reject(EBodyDeltaRejectReason::DependenciesChanged,
					    "script compile extension task rejected previous prepared program");
				}
			}

			// 3. Verify module graph, imports, public macros, and package modules match.
			if (PrevProgram.EntryModulePath != CurrentProgram.EntryModulePath ||
			    PrevProgram.ProjectVisibleModulePaths != CurrentProgram.ProjectVisibleModulePaths ||
			    PrevProgram.PackageSourceModules.size() != CurrentProgram.PackageSourceModules.size() ||
			    PrevProgram.Imports.size() != CurrentProgram.Imports.size() ||
			    PrevProgram.PrecompiledPackageModules.size() != CurrentProgram.PrecompiledPackageModules.size())
			{
				return Reject(EBodyDeltaRejectReason::ModuleGraphChanged,
				    "entry path, visibility, imports, or module set changed");
			}
			for (std::size_t I = 0; I < PrevProgram.Imports.size(); ++I)
			{
				const auto& A = PrevProgram.Imports[I];
				const auto& B = CurrentProgram.Imports[I];
				if (A.Path != B.Path || A.ImporterModulePath != B.ImporterModulePath ||
				    A.ResolvedPath != B.ResolvedPath || A.bReExport != B.bReExport || A.bImplicit != B.bImplicit)
				{
					return Reject(EBodyDeltaRejectReason::ModuleGraphChanged, "import edge changed");
				}
			}
			if (PrevProgram.PublicMacros.size() != CurrentProgram.PublicMacros.size())
			{
				return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged, "public macros changed");
			}
			for (std::size_t I = 0; I < PrevProgram.PublicMacros.size(); ++I)
			{
				const auto& A = PrevProgram.PublicMacros[I];
				const auto& B = CurrentProgram.PublicMacros[I];
				if (A.Name != B.Name || A.Body != B.Body || A.Parameters != B.Parameters ||
				    A.bFunctionLike != B.bFunctionLike || A.bVariadic != B.bVariadic ||
				    A.SourceName != B.SourceName)
				{
					return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged, "public macro definition changed");
				}
			}
			for (std::size_t I = 0; I < PrevProgram.PrecompiledPackageModules.size(); ++I)
			{
				if (PrevProgram.PrecompiledPackageModules[I] != CurrentProgram.PrecompiledPackageModules[I])
				{
					return Reject(EBodyDeltaRejectReason::ModuleGraphChanged, "precompiled package module changed");
				}
			}
			if (!CurrentProgram.SourceMetadata || !PrevProgram.SourceMetadata)
			{
				return Reject(EBodyDeltaRejectReason::InvalidInput, "missing source metadata");
			}

			// Identify modified modules.
			std::vector<std::size_t> ModifiedModuleIndices;
			for (std::size_t I = 0; I < PrevProgram.PackageSourceModules.size(); ++I)
			{
				const auto& PM = PrevProgram.PackageSourceModules[I];
				const auto& CM = CurrentProgram.PackageSourceModules[I];
				if (PM.ModulePath != CM.ModulePath || PM.SourceOwnerId != CM.SourceOwnerId ||
				    PM.bDeclarationOnly != CM.bDeclarationOnly || PM.bFromPackage != CM.bFromPackage ||
				    PM.bPackageSurface != CM.bPackageSurface || PM.FacadePath != CM.FacadePath ||
				    PM.OwnerComponentId != CM.OwnerComponentId || PM.Imports.size() != CM.Imports.size())
				{
					return Reject(EBodyDeltaRejectReason::ModuleGraphChanged,
					    "module descriptor changed: " + PM.ModulePath);
				}
				for (std::size_t J = 0; J < PM.Imports.size(); ++J)
				{
					if (PM.Imports[J].Path != CM.Imports[J].Path ||
					    PM.Imports[J].ResolvedPath != CM.Imports[J].ResolvedPath ||
					    PM.Imports[J].bReExport != CM.Imports[J].bReExport ||
					    PM.Imports[J].bImplicit != CM.Imports[J].bImplicit)
					{
						return Reject(EBodyDeltaRejectReason::ModuleGraphChanged,
						    "module imports changed: " + PM.ModulePath);
					}
				}
				const auto PrevRawIt = PreviousPrepared.RawModuleSources.find(PM.ModulePath);
				const auto* CurrRawDoc = CurrentProgram.SourceMetadata->FindDocument(CM.ModulePath + ":raw");
				const bool bRawChanged = (PrevRawIt == PreviousPrepared.RawModuleSources.end() || !CurrRawDoc)
				    ? true
				    : (PrevRawIt->second != CurrRawDoc->Text);
				const bool bPreprocChanged = (PM.Source != CM.Source);
				if (bRawChanged || bPreprocChanged)
				{
					if (PM.bFromPackage || PM.bDeclarationOnly)
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
						    "package or declaration-only module changed: " + PM.ModulePath);
					}
					ModifiedModuleIndices.push_back(I);
				}
			}

			// 4. Validate all modified modules on read-only PrevProgram BEFORE cloning AST!
			struct FValidatedModuleDelta
			{
				std::size_t ModIdx = 0;
				std::string ModulePath;
				std::vector<FCallableSlot> PrevCallables;
				std::vector<FCallableSlot> CurrCallables;
				std::vector<std::size_t> ChangedOrderIndices;
				FModuleShiftMap ShiftMap;
				std::vector<std::size_t> PrevLineOffsets;
				std::vector<std::size_t> CurrLineOffsets;
				bool bHasNonZeroShift = false;
			};
			std::vector<FValidatedModuleDelta> ValidatedDeltas;
			ValidatedDeltas.reserve(ModifiedModuleIndices.size());
			std::vector<std::string> ModifiedModulePaths;
			ModifiedModulePaths.reserve(ModifiedModuleIndices.size());
			std::unordered_map<std::string, std::string> UpdatedBodySources;
			bool bAnyNonZeroShift = false;

			for (const std::size_t ModIdx : ModifiedModuleIndices)
			{
				Check(Options.Annotation);
				const std::string& M = PrevProgram.PackageSourceModules[ModIdx].ModulePath;
				ModifiedModulePaths.push_back(M);

				const std::string& PrevPreproc = PrevProgram.PackageSourceModules[ModIdx].Source;
				const std::string& CurrPreproc = CurrentProgram.PackageSourceModules[ModIdx].Source;
				const auto PrevRawIt = PreviousPrepared.RawModuleSources.find(M);
				const auto* CurrRawDoc = CurrentProgram.SourceMetadata->FindDocument(M + ":raw");
				if (PrevRawIt == PreviousPrepared.RawModuleSources.end() || !CurrRawDoc)
				{
					return Reject(EBodyDeltaRejectReason::UnprovableShift,
					    "raw module source unavailable for comparison: " + M);
				}
				const std::string& PrevRaw = PrevRawIt->second;
				const std::string& CurrRaw = CurrRawDoc->Text;

				// Reject out-of-line source definitions or local types in the modified module.
				for (const auto& SD : CurrentProgram.SourceDefinitions)
				{
					if (SD.ModulePath == M)
					{
						return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
						    "out-of-line source definition in modified module: " + M);
					}
				}
				for (const auto& SD : PrevProgram.SourceDefinitions)
				{
					if (SD.ModulePath == M)
					{
						return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
						    "out-of-line source definition in previous module: " + M);
					}
				}
				auto HasLocalTypeInModule = [&](const FProgram& Prog) -> bool
				{
					for (const auto& D : Prog.Classes) if (D.ModulePath == M && D.Scope.bLocal) return true;
					for (const auto& D : Prog.Structs) if (D.ModulePath == M && D.Scope.bLocal) return true;
					for (const auto& D : Prog.Interfaces) if (D.ModulePath == M && D.Scope.bLocal) return true;
					for (const auto& D : Prog.Enums) if (D.ModulePath == M && D.Scope.bLocal) return true;
					for (const auto& D : Prog.TypeAliases) if (D.ModulePath == M && D.Scope.bLocal) return true;
					return false;
				};
				if (HasLocalTypeInModule(PrevProgram) || HasLocalTypeInModule(CurrentProgram))
				{
					return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
					    "local type declaration in modified module: " + M);
				}

				// Compare top-level declaration counts & shapes (excluding generated declarations on PrevProgram).
				auto CollectModuleIndices = [&](const auto& Vec, bool bSkipGenerated)
				{
					std::vector<std::size_t> OutIdx;
					for (std::size_t I = 0; I < Vec.size(); ++I)
					{
						if (Vec[I].ModulePath != M) continue;
						if (bSkipGenerated && IsGeneratedDecl(Vec[I].DeclMeta, Vec[I].Location)) continue;
						OutIdx.push_back(I);
					}
					return OutIdx;
				};

				const auto PrevFuncs = CollectModuleIndices(PrevProgram.Functions, true);
				const auto CurrFuncs = CollectModuleIndices(CurrentProgram.Functions, false);
				const auto PrevClasses = CollectModuleIndices(PrevProgram.Classes, true);
				const auto CurrClasses = CollectModuleIndices(CurrentProgram.Classes, false);
				const auto PrevStructs = CollectModuleIndices(PrevProgram.Structs, true);
				const auto CurrStructs = CollectModuleIndices(CurrentProgram.Structs, false);
				const auto PrevIfaces = CollectModuleIndices(PrevProgram.Interfaces, true);
				const auto CurrIfaces = CollectModuleIndices(CurrentProgram.Interfaces, false);
				const auto PrevEnums = CollectModuleIndices(PrevProgram.Enums, true);
				const auto CurrEnums = CollectModuleIndices(CurrentProgram.Enums, false);
				const auto PrevAliases = CollectModuleIndices(PrevProgram.TypeAliases, true);
				const auto CurrAliases = CollectModuleIndices(CurrentProgram.TypeAliases, false);
				const auto PrevConcepts = CollectModuleIndices(PrevProgram.Concepts, true);
				const auto CurrConcepts = CollectModuleIndices(CurrentProgram.Concepts, false);
				const auto PrevNamespaces = CollectModuleIndices(PrevProgram.Namespaces, true);
				const auto CurrNamespaces = CollectModuleIndices(CurrentProgram.Namespaces, false);

				std::size_t PrevTopStmts = 0, CurrTopStmts = 0;
				for (const auto& S : PrevProgram.TopLevelStatements)
					if (S && S->ModulePath == M && !IsGeneratedDecl(S->DeclMeta, S->Location)) ++PrevTopStmts;
				for (const auto& S : CurrentProgram.TopLevelStatements)
					if (S && S->ModulePath == M) ++CurrTopStmts;

				if (PrevFuncs.size() != CurrFuncs.size() || PrevClasses.size() != CurrClasses.size() ||
				    PrevStructs.size() != CurrStructs.size() || PrevIfaces.size() != CurrIfaces.size() ||
				    PrevEnums.size() != CurrEnums.size() || PrevAliases.size() != CurrAliases.size() ||
				    PrevConcepts.size() != CurrConcepts.size() || PrevNamespaces.size() != CurrNamespaces.size() ||
				    PrevTopStmts != CurrTopStmts ||
				    PrevProgram.DecltypeSpecs.size() != CurrentProgram.DecltypeSpecs.size())
				{
					return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
					    "top-level declaration structure changed in module: " + M);
				}

				// Collect paired authored callables in PrevProgram and CurrentProgram, checking signatures.
				std::vector<FCallableSlot> PrevCallables;
				std::vector<FCallableSlot> CurrCallables;

				for (std::size_t I = 0; I < PrevFuncs.size(); ++I)
				{
					const auto& PF = PrevProgram.Functions[PrevFuncs[I]];
					const auto& CF = CurrentProgram.Functions[CurrFuncs[I]];
					if (PF.Name != CF.Name || PF.ReturnType != CF.ReturnType || PF.bExported != CF.bExported ||
					    PF.bDeleted != CF.bDeleted || PF.bConstexpr != CF.bConstexpr ||
					    PF.bHasTrailingReturn != CF.bHasTrailingReturn ||
					    PF.ReturnPlaceholder.Kind != CF.ReturnPlaceholder.Kind ||
					    PF.ReturnPlaceholder.bIsRef != CF.ReturnPlaceholder.bIsRef ||
					    PF.RequiresClause.ConditionSource != CF.RequiresClause.ConditionSource ||
					    PF.DeclMeta.Annotations != CF.DeclMeta.Annotations ||
					    !SameTemplateParams(PF.TemplateParameters, CF.TemplateParameters) ||
					    !SameFunctionParams(PF.Parameters, CF.Parameters) ||
					    !SameBoundsList(PF.Bounds, CF.Bounds) ||
					    bool(PF.Body) != bool(CF.Body))
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
						    "function signature changed: " + PF.Name);
					}
					if (PF.Body && PF.Body->Location.FileLabel == M && CF.Body && CF.Body->Location.FileLabel == M)
					{
						const bool bDeduced = IsDeducedReturnSignature(CF.ReturnType, CF.ReturnPlaceholder, CF.bHasTrailingReturn);
						PrevCallables.push_back({FCallableSlot::EKind::Function, PrevFuncs[I], 0,
						    CF.bConstexpr, bDeduced, PF.Body.get(), PF.DeclMeta.StableId, 0, 0, 0, 0});
						CurrCallables.push_back({FCallableSlot::EKind::Function, CurrFuncs[I], 0,
						    CF.bConstexpr, bDeduced, CF.Body.get(), {}, 0, 0, 0, 0});
					}
				}

				auto PairTypeMembers = [&](const auto& PrevOwner, const auto& CurrOwner,
				                           std::size_t PrevOwnerIdx, std::size_t CurrOwnerIdx,
				                           FCallableSlot::EKind MethodKind,
				                           bool bHasCtors, FCallableSlot::EKind CtorKind, FCallableSlot::EKind DtorKind) -> bool
				{
					if (PrevOwner.Name != CurrOwner.Name || PrevOwner.bExported != CurrOwner.bExported ||
					    PrevOwner.bFinal != CurrOwner.bFinal ||
					    PrevOwner.DeclMeta.Annotations != CurrOwner.DeclMeta.Annotations ||
					    !SameTemplateParams(PrevOwner.TemplateParameters, CurrOwner.TemplateParameters) ||
					    !SameBoundsList(PrevOwner.Bounds, CurrOwner.Bounds) ||
					    PrevOwner.RequiresClause.ConditionSource != CurrOwner.RequiresClause.ConditionSource)
					{
						return false;
					}
					// Filter authored (non-generated) methods on PrevOwner.
					std::vector<std::size_t> PrevMethodIdx;
					for (std::size_t MI = 0; MI < PrevOwner.Methods.size(); ++MI)
					{
						if (!IsGeneratedDecl(PrevOwner.Methods[MI].DeclMeta, PrevOwner.Methods[MI].Location))
						{
							PrevMethodIdx.push_back(MI);
						}
					}
					if (PrevMethodIdx.size() != CurrOwner.Methods.size())
					{
						return false;
					}
					for (std::size_t MI = 0; MI < PrevMethodIdx.size(); ++MI)
					{
						const auto& PM = PrevOwner.Methods[PrevMethodIdx[MI]];
						const auto& CM = CurrOwner.Methods[MI];
						if (PM.Name != CM.Name || PM.ReturnType != CM.ReturnType ||
						    PM.bVirtual != CM.bVirtual || PM.bOverride != CM.bOverride ||
						    PM.bFinal != CM.bFinal || PM.bIsConst != CM.bIsConst ||
						    PM.bIsStatic != CM.bIsStatic || PM.bDeleted != CM.bDeleted ||
						    PM.bDefaulted != CM.bDefaulted || PM.bPureVirtual != CM.bPureVirtual ||
						    PM.bConstexpr != CM.bConstexpr || PM.Access != CM.Access ||
						    PM.bHasTrailingReturn != CM.bHasTrailingReturn ||
						    PM.ReturnPlaceholder.Kind != CM.ReturnPlaceholder.Kind ||
						    PM.ReturnPlaceholder.bIsRef != CM.ReturnPlaceholder.bIsRef ||
						    PM.RequiresClause.ConditionSource != CM.RequiresClause.ConditionSource ||
						    PM.DeclMeta.Annotations != CM.DeclMeta.Annotations ||
						    !SameTemplateParams(PM.TemplateParameters, CM.TemplateParameters) ||
						    !SameFunctionParams(PM.Parameters, CM.Parameters) ||
						    !SameBoundsList(PM.Bounds, CM.Bounds) ||
						    bool(PM.Body) != bool(CM.Body))
						{
							return false;
						}
						if (PM.Body && PM.Body->Location.FileLabel == M && CM.Body && CM.Body->Location.FileLabel == M)
						{
							const bool bDeduced = IsDeducedReturnSignature(CM.ReturnType, CM.ReturnPlaceholder, CM.bHasTrailingReturn);
							PrevCallables.push_back({MethodKind, PrevOwnerIdx, PrevMethodIdx[MI],
							    CM.bConstexpr, bDeduced, PM.Body.get(), PM.DeclMeta.StableId, 0, 0, 0, 0});
							CurrCallables.push_back({MethodKind, CurrOwnerIdx, MI,
							    CM.bConstexpr, bDeduced, CM.Body.get(), {}, 0, 0, 0, 0});
						}
					}
					if constexpr (!std::is_same_v<std::decay_t<decltype(PrevOwner)>, FInterfaceDecl>)
					{
						if (bHasCtors)
						{
							std::vector<std::size_t> PrevCtorIdx;
							for (std::size_t CI = 0; CI < PrevOwner.Constructors.size(); ++CI)
							{
								if (!IsGeneratedDecl(PrevOwner.Constructors[CI].DeclMeta, PrevOwner.Constructors[CI].Location))
								{
									PrevCtorIdx.push_back(CI);
								}
							}
							if (PrevCtorIdx.size() != CurrOwner.Constructors.size())
							{
								return false;
							}
							for (std::size_t CI = 0; CI < PrevCtorIdx.size(); ++CI)
							{
								const auto& PC = PrevOwner.Constructors[PrevCtorIdx[CI]];
								const auto& CC = CurrOwner.Constructors[CI];
								if (PC.Access != CC.Access || PC.bExplicit != CC.bExplicit ||
								    PC.bDefaulted != CC.bDefaulted || PC.bDeleted != CC.bDeleted ||
								    PC.BaseInits.size() != CC.BaseInits.size() ||
								    PC.FieldInits.size() != CC.FieldInits.size() ||
								    PC.DeclMeta.Annotations != CC.DeclMeta.Annotations ||
								    !SameTemplateParams(PC.TemplateParameters, CC.TemplateParameters) ||
								    !SameFunctionParams(PC.Parameters, CC.Parameters) ||
								    bool(PC.Body) != bool(CC.Body))
								{
									return false;
								}
								if (PC.Body && PC.Body->Location.FileLabel == M && CC.Body && CC.Body->Location.FileLabel == M)
								{
									PrevCallables.push_back({CtorKind, PrevOwnerIdx, PrevCtorIdx[CI],
									    false, false, PC.Body.get(), PC.DeclMeta.StableId, 0, 0, 0, 0});
									CurrCallables.push_back({CtorKind, CurrOwnerIdx, CI,
									    false, false, CC.Body.get(), {}, 0, 0, 0, 0});
								}
							}
							const bool bPrevDtorAuthored = PrevOwner.Destructor &&
							    !IsGeneratedDecl(PrevOwner.Destructor->DeclMeta, PrevOwner.Destructor->Location);
							const bool bCurrDtorAuthored = bool(CurrOwner.Destructor);
							if (bPrevDtorAuthored != bCurrDtorAuthored)
							{
								return false;
							}
							if (bPrevDtorAuthored && PrevOwner.Destructor->Body && CurrOwner.Destructor->Body &&
							    PrevOwner.Destructor->Body->Location.FileLabel == M &&
							    CurrOwner.Destructor->Body->Location.FileLabel == M)
							{
								PrevCallables.push_back({DtorKind, PrevOwnerIdx, 0,
								    false, false, PrevOwner.Destructor->Body.get(), PrevOwner.Destructor->DeclMeta.StableId, 0, 0, 0, 0});
								CurrCallables.push_back({DtorKind, CurrOwnerIdx, 0,
								    false, false, CurrOwner.Destructor->Body.get(), {}, 0, 0, 0, 0});
							}
						}
					}
					return true;
				};

				for (std::size_t I = 0; I < PrevClasses.size(); ++I)
				{
					if (!PairTypeMembers(PrevProgram.Classes[PrevClasses[I]], CurrentProgram.Classes[CurrClasses[I]],
					        PrevClasses[I], CurrClasses[I],
					        FCallableSlot::EKind::ClassMethod, true,
					        FCallableSlot::EKind::ClassCtor, FCallableSlot::EKind::ClassDtor))
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged, "class members changed");
					}
				}
				for (std::size_t I = 0; I < PrevStructs.size(); ++I)
				{
					if (!PairTypeMembers(PrevProgram.Structs[PrevStructs[I]], CurrentProgram.Structs[CurrStructs[I]],
					        PrevStructs[I], CurrStructs[I],
					        FCallableSlot::EKind::StructMethod, true,
					        FCallableSlot::EKind::StructCtor, FCallableSlot::EKind::StructDtor))
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged, "struct members changed");
					}
				}
				for (std::size_t I = 0; I < PrevIfaces.size(); ++I)
				{
					if (!PairTypeMembers(PrevProgram.Interfaces[PrevIfaces[I]], CurrentProgram.Interfaces[CurrIfaces[I]],
					        PrevIfaces[I], CurrIfaces[I],
					        FCallableSlot::EKind::InterfaceMethod, false,
					        FCallableSlot::EKind::InterfaceMethod, FCallableSlot::EKind::InterfaceMethod))
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged, "interface members changed");
					}
				}

				if (PrevCallables.empty())
				{
					return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
					    "modified module has no eligible callable bodies: " + M);
				}

				// Lex both previous and current preprocessed sources to locate exact { ... } byte spans.
				const auto PrevLineOffsets = BuildLineOffsets(PrevPreproc);
				const auto CurrLineOffsets = BuildLineOffsets(CurrPreproc);
				VeroScriptLexer PrevLexer(PrevPreproc, M);
				const auto PrevTokens = PrevLexer.Tokenize();
				VeroScriptLexer CurrLexer(CurrPreproc, M);
				const auto CurrTokens = CurrLexer.Tokenize();
				if (PrevLexer.HasError() || CurrLexer.HasError())
				{
					return Reject(EBodyDeltaRejectReason::BodyParseFailed,
					    "lexer error while comparing module: " + M);
				}

				std::vector<std::size_t> PrevTokenOffsets(PrevTokens.size(), 0);
				for (std::size_t I = 0; I < PrevTokens.size(); ++I)
				{
					if (!LineColToByteOffset(PrevLineOffsets, PrevPreproc.size(),
					        PrevTokens[I].Location.Line, PrevTokens[I].Location.Column, PrevTokenOffsets[I]))
					{
						return Reject(EBodyDeltaRejectReason::UnprovableShift, "previous token offset out of range");
					}
				}
				std::vector<std::size_t> CurrTokenOffsets(CurrTokens.size(), 0);
				for (std::size_t I = 0; I < CurrTokens.size(); ++I)
				{
					if (!LineColToByteOffset(CurrLineOffsets, CurrPreproc.size(),
					        CurrTokens[I].Location.Line, CurrTokens[I].Location.Column, CurrTokenOffsets[I]))
					{
						return Reject(EBodyDeltaRejectReason::UnprovableShift, "current token offset out of range");
					}
				}

				for (std::size_t K = 0; K < PrevCallables.size(); ++K)
				{
					if (!LocateBodySpanInTokens(PrevTokens, PrevTokenOffsets, PrevLineOffsets, PrevPreproc.size(),
					        *PrevCallables[K].Body, PrevCallables[K].BodyBegin, PrevCallables[K].BodyEnd,
					        PrevCallables[K].StartTokenIdx, PrevCallables[K].EndTokenIdx) ||
					    !LocateBodySpanInTokens(CurrTokens, CurrTokenOffsets, CurrLineOffsets, CurrPreproc.size(),
					        *CurrCallables[K].Body, CurrCallables[K].BodyBegin, CurrCallables[K].BodyEnd,
					        CurrCallables[K].StartTokenIdx, CurrCallables[K].EndTokenIdx))
					{
						return Reject(EBodyDeltaRejectReason::UnprovableShift,
						    "cannot prove exact body brace span in module: " + M);
					}
				}

				// Sort callable pairs by source order and verify strictly non-overlapping spans.
				std::vector<std::size_t> Order(PrevCallables.size());
				for (std::size_t K = 0; K < Order.size(); ++K) Order[K] = K;
				std::sort(Order.begin(), Order.end(), [&](std::size_t A, std::size_t B)
				{
					return PrevCallables[A].BodyBegin < PrevCallables[B].BodyBegin;
				});
				for (std::size_t I = 1; I < Order.size(); ++I)
				{
					const auto& PrevA = PrevCallables[Order[I - 1]];
					const auto& PrevB = PrevCallables[Order[I]];
					const auto& CurrA = CurrCallables[Order[I - 1]];
					const auto& CurrB = CurrCallables[Order[I]];
					if (PrevA.BodyEnd > PrevB.BodyBegin || CurrA.BodyEnd > CurrB.BodyBegin)
					{
						return Reject(EBodyDeltaRejectReason::UnprovableShift,
						    "overlapping or reordered body spans in module: " + M);
					}
				}

				// Verify ALL preprocessed bytes outside callable bodies are byte-for-byte identical.
				std::size_t PrevCursor = 0;
				std::size_t CurrCursor = 0;
				for (const std::size_t K : Order)
				{
					const auto PrevGap = std::string_view(PrevPreproc).substr(PrevCursor, PrevCallables[K].BodyBegin - PrevCursor);
					const auto CurrGap = std::string_view(CurrPreproc).substr(CurrCursor, CurrCallables[K].BodyBegin - CurrCursor);
					if (PrevGap != CurrGap)
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
						    "preprocessed text outside function body changed in module: " + M);
					}
					PrevCursor = PrevCallables[K].BodyEnd;
					CurrCursor = CurrCallables[K].BodyEnd;
				}
				if (std::string_view(PrevPreproc).substr(PrevCursor) !=
				    std::string_view(CurrPreproc).substr(CurrCursor))
				{
					return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
					    "trailing preprocessed text outside function body changed in module: " + M);
				}

				// Verify ALL raw bytes outside callable bodies are byte-for-byte identical & verify preprocess line maps.
				const bool bIdentityPreproc = (PrevRaw == PrevPreproc && CurrRaw == CurrPreproc);
				const auto PrevMapIt = PrevProgram.PreprocessLineMaps.find(M);
				const auto CurrMapIt = CurrentProgram.PreprocessLineMaps.find(M);
				std::vector<std::pair<std::size_t, std::size_t>> PrevRawSpans(PrevCallables.size());
				std::vector<std::pair<std::size_t, std::size_t>> CurrRawSpans(CurrCallables.size());

				if (bIdentityPreproc)
				{
					for (std::size_t K = 0; K < PrevCallables.size(); ++K)
					{
						PrevRawSpans[K] = {PrevCallables[K].BodyBegin, PrevCallables[K].BodyEnd};
						CurrRawSpans[K] = {CurrCallables[K].BodyBegin, CurrCallables[K].BodyEnd};
					}
				}
				else
				{
					if (PrevMapIt == PrevProgram.PreprocessLineMaps.end() ||
					    CurrMapIt == CurrentProgram.PreprocessLineMaps.end())
					{
						return Reject(EBodyDeltaRejectReason::UnprovableShift,
						    "preprocessed module lacks line maps to prove raw-source equivalence: " + M);
					}
					const auto& PrevMap = PrevMapIt->second;
					const auto& CurrMap = CurrMapIt->second;
					// Conservatively reject any macro change.
					if (PrevMap.ActiveMacros.size() != CurrMap.ActiveMacros.size())
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged, "preprocessor macros changed");
					}
					for (std::size_t I = 0; I < PrevMap.ActiveMacros.size(); ++I)
					{
						const auto& A = PrevMap.ActiveMacros[I];
						const auto& B = CurrMap.ActiveMacros[I];
						if (A.Name != B.Name || A.Body != B.Body || A.Parameters != B.Parameters ||
						    A.bActive != B.bActive || A.bPublic != B.bPublic || A.bFunctionLike != B.bFunctionLike ||
						    A.bVariadic != B.bVariadic || A.DirectiveStartLine != B.DirectiveStartLine ||
						    A.DirectiveEndLine != B.DirectiveEndLine)
						{
							return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
							    "preprocessor macro or directive changed: " + A.Name);
						}
					}
					const auto PrevRawLineOffsets = BuildLineOffsets(PrevRaw);
					const auto CurrRawLineOffsets = BuildLineOffsets(CurrRaw);
					auto MapPreprocSpanToRaw = [&](const FPreprocessLineMap& Map,
					                               const std::vector<std::size_t>& RawLines,
					                               const std::string& RawText,
					                               std::size_t PBegin, std::size_t PEnd,
					                               std::size_t& OutRBegin, std::size_t& OutREnd) -> bool
					{
						if (PEnd == 0 || PBegin >= Map.OutByteToPhysical.size() || (PEnd - 1) >= Map.OutByteToPhysical.size())
						{
							return false;
						}
						const auto PosBegin = Map.OutByteToPhysical[PBegin];
						const auto PosEnd = Map.OutByteToPhysical[PEnd - 1];
						std::size_t RBegin = 0, RLast = 0;
						if (!LineColToByteOffset(RawLines, RawText.size(), PosBegin.Line, PosBegin.Column, RBegin) ||
						    !LineColToByteOffset(RawLines, RawText.size(), PosEnd.Line, PosEnd.Column, RLast))
						{
							return false;
						}
						if (RBegin >= RawText.size() || RLast >= RawText.size() ||
						    RawText[RBegin] != '{' || RawText[RLast] != '}' || RBegin >= RLast)
						{
							return false;
						}
						OutRBegin = RBegin;
						OutREnd = RLast + 1;
						return true;
					};
					for (const std::size_t K : Order)
					{
						if (!MapPreprocSpanToRaw(PrevMap, PrevRawLineOffsets, PrevRaw,
						        PrevCallables[K].BodyBegin, PrevCallables[K].BodyEnd,
						        PrevRawSpans[K].first, PrevRawSpans[K].second) ||
						    !MapPreprocSpanToRaw(CurrMap, CurrRawLineOffsets, CurrRaw,
						        CurrCallables[K].BodyBegin, CurrCallables[K].BodyEnd,
						        CurrRawSpans[K].first, CurrRawSpans[K].second))
						{
							return Reject(EBodyDeltaRejectReason::UnprovableShift,
							    "cannot map preprocessed body braces to raw source: " + M);
						}
					}
					// Verify raw gaps outside bodies are byte-for-byte identical.
					std::size_t PrevRawCur = 0, CurrRawCur = 0;
					for (const std::size_t K : Order)
					{
						if (PrevRawSpans[K].first < PrevRawCur || CurrRawSpans[K].first < CurrRawCur)
						{
							return Reject(EBodyDeltaRejectReason::UnprovableShift, "overlapping raw body spans");
						}
						const auto PrevGap = std::string_view(PrevRaw).substr(PrevRawCur, PrevRawSpans[K].first - PrevRawCur);
						const auto CurrGap = std::string_view(CurrRaw).substr(CurrRawCur, CurrRawSpans[K].first - CurrRawCur);
						if (PrevGap != CurrGap)
						{
							return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
							    "raw source outside function body changed in module: " + M);
						}
						PrevRawCur = PrevRawSpans[K].second;
						CurrRawCur = CurrRawSpans[K].second;
					}
					if (std::string_view(PrevRaw).substr(PrevRawCur) !=
					    std::string_view(CurrRaw).substr(CurrRawCur))
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
						    "trailing raw source outside function body changed in module: " + M);
					}
				}

				// Identify changed bodies and validate every changed body is an eligible ordinary body.
				FModuleShiftMap ShiftMap;
				ShiftMap.ModulePath = M;
				ShiftMap.PrevSize = PrevPreproc.size();
				ShiftMap.CurrSize = CurrPreproc.size();
				ShiftMap.PrevLineOffsets = PrevLineOffsets;
				ShiftMap.CurrLineOffsets = CurrLineOffsets;

				std::vector<std::size_t> ChangedOrderIndices;
				for (const std::size_t K : Order)
				{
					const auto PrevBodyView = std::string_view(PrevPreproc).substr(
					    PrevCallables[K].BodyBegin, PrevCallables[K].BodyEnd - PrevCallables[K].BodyBegin);
					const auto CurrBodyView = std::string_view(CurrPreproc).substr(
					    CurrCallables[K].BodyBegin, CurrCallables[K].BodyEnd - CurrCallables[K].BodyBegin);
					const auto PrevRawView = std::string_view(PrevRaw).substr(
					    PrevRawSpans[K].first, PrevRawSpans[K].second - PrevRawSpans[K].first);
					const auto CurrRawView = std::string_view(CurrRaw).substr(
					    CurrRawSpans[K].first, CurrRawSpans[K].second - CurrRawSpans[K].first);
					if (PrevBodyView == CurrBodyView && PrevRawView == CurrRawView)
					{
						continue;
					}
					if (CurrCallables[K].bConstexpr)
					{
						return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
						    "constexpr callable body changed");
					}
					if (CurrCallables[K].bDeducedReturn)
					{
						return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
						    "deduced return callable body changed");
					}
					if (HasPreprocessorDirectiveLine(CurrRawView) || HasPreprocessorDirectiveLine(PrevRawView))
					{
						return Reject(EBodyDeltaRejectReason::NonBodyRegionChanged,
						    "preprocessor directive inside edited body");
					}
					if (BodyTokensHaveDisallowedConstruct(PrevTokens, PrevCallables[K].StartTokenIdx, PrevCallables[K].EndTokenIdx) ||
					    BodyTokensHaveDisallowedConstruct(CurrTokens, CurrCallables[K].StartTokenIdx, CurrCallables[K].EndTokenIdx))
					{
						return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
						    "local type, alias, or decltype construct inside edited body");
					}
					ChangedOrderIndices.push_back(K);
					if (!PrevCallables[K].StableId.empty())
					{
						UpdatedBodySources[PrevCallables[K].StableId] = std::string(CurrBodyView);
					}
					ShiftMap.Edits.push_back({
					    PrevCallables[K].BodyBegin, PrevCallables[K].BodyEnd,
					    CurrCallables[K].BodyBegin, CurrCallables[K].BodyEnd});
				}

				if (ChangedOrderIndices.empty())
				{
					continue;
				}

				// Check GeneratedOpRefs / GeneratedDocuments / GeneratedBlockTypes relocation safety.
				for (const auto& Op : PrevProgram.CompileGeneratedOperations)
				{
					if (Op.Scope.ModuleId == M)
					{
						if (Op.Kind == ECompileOperation::EditSource ||
						    Op.Kind == ECompileOperation::CompleteBody ||
						    Op.Kind == ECompileOperation::ReplaceBody)
						{
							return Reject(EBodyDeltaRejectReason::GeneratedOpRelocationFailed,
							    "generated source/body operation in modified module");
						}
						if (Op.Origin.Range.SourceId == M && ShiftMap.HasNonZeroShiftAt(Op.Origin.Range.Begin))
						{
							return Reject(EBodyDeltaRejectReason::GeneratedOpRelocationFailed,
							    "generated operation origin shifted in module: " + M);
						}
						if (Op.EditRange.SourceId == M && ShiftMap.HasNonZeroShiftAt(Op.EditRange.Begin))
						{
							return Reject(EBodyDeltaRejectReason::GeneratedOpRelocationFailed,
							    "generated operation edit range shifted in module: " + M);
						}
						// If TargetId or Scope.OwnerId is a source:... ID with line/col, check whether it shifted.
						auto CheckSourceIdRef = [&](const std::string& Id) -> bool
						{
							if (Id.rfind("source:", 0) != 0) return true;
							if (const auto* Node = PrevProgram.SourceMetadata->FindNode(Id))
							{
								if (Node->Range.SourceId == M && ShiftMap.HasNonZeroShiftAt(Node->Range.Begin))
								{
									return false;
								}
							}
							return true;
						};
						if (!CheckSourceIdRef(Op.TargetId) || !CheckSourceIdRef(Op.Scope.OwnerId) ||
						    !CheckSourceIdRef(Op.Scope.ScopeId) || !CheckSourceIdRef(Op.Scope.InsertionBeforeId))
						{
							return Reject(EBodyDeltaRejectReason::GeneratedOpRelocationFailed,
							    "generated operation target/owner anchor shifted in module: " + M);
						}
					}
				}
				for (const auto& Doc : PrevProgram.GeneratedDocuments)
				{
					auto CheckPosShift = [&](const FAnnotationSourcePosition& Pos) -> bool
					{
						if (Pos.FileLabel != M || Pos.Line == 0 || Pos.Column == 0) return true;
						std::size_t Off = 0;
						if (!LineColToByteOffset(PrevLineOffsets, PrevPreproc.size(), Pos.Line, Pos.Column, Off))
						{
							return false;
						}
						return !ShiftMap.HasNonZeroShiftAt(Off);
					};
					if (!CheckPosShift(Doc.Origin) || !CheckPosShift(Doc.LookupAnchor))
					{
						return Reject(EBodyDeltaRejectReason::GeneratedOpRelocationFailed,
						    "generated document origin/anchor shifted in module: " + M);
					}
				}
				for (const auto& Binding : PrevProgram.GeneratedBlockTypes)
				{
					if (Binding.Anchor.SourceId == M && ShiftMap.HasNonZeroShiftAt(Binding.Anchor.Begin))
					{
						return Reject(EBodyDeltaRejectReason::GeneratedOpRelocationFailed,
						    "generated block type anchor shifted in module: " + M);
					}
				}

				const bool bModShift = ShiftMap.HasAnyNonZeroShift();
				bAnyNonZeroShift = bAnyNonZeroShift || bModShift;
				FValidatedModuleDelta Delta;
				Delta.ModIdx = ModIdx;
				Delta.ModulePath = M;
				Delta.PrevCallables = std::move(PrevCallables);
				Delta.CurrCallables = std::move(CurrCallables);
				Delta.ChangedOrderIndices = std::move(ChangedOrderIndices);
				Delta.ShiftMap = std::move(ShiftMap);
				Delta.PrevLineOffsets = std::move(PrevLineOffsets);
				Delta.CurrLineOffsets = std::move(CurrLineOffsets);
				Delta.bHasNonZeroShift = bModShift;
				ValidatedDeltas.push_back(std::move(Delta));
			}

			// 5. All modified modules validated! Now clone PreviousProgram once and apply body replacements.
			Check(Options.Annotation);
			auto Cloned = CloneProgram(PrevProgram);
			if (!Cloned)
			{
				return Reject(EBodyDeltaRejectReason::CandidateNotReusable, "failed to clone previous program");
			}
			for (const auto& Anchor : CurrentProgram.LifetimeAnchors)
			{
				Cloned->LifetimeAnchors.push_back(Anchor);
			}
			for (const auto& BuiltinType : CurrentProgram.UsedCompilerBuiltinTypes)
			{
				Cloned->UsedCompilerBuiltinTypes.insert(BuiltinType);
			}

			std::size_t TotalReplacedBodies = 0;
			std::optional<FParserLookupContext> ParserLookups;
			auto SetCallableBody = [&](const FCallableSlot& Slot, std::unique_ptr<FBlockStmt> NewBody) -> FBlockStmt*
			{
				FBlockStmt* RawPtr = NewBody.get();
				switch (Slot.Kind)
				{
				case FCallableSlot::EKind::Function:
					Cloned->Functions[Slot.OwnerIndex].Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::ClassMethod:
					Cloned->Classes[Slot.OwnerIndex].Methods[Slot.MemberIndex].Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::ClassCtor:
					Cloned->Classes[Slot.OwnerIndex].Constructors[Slot.MemberIndex].Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::ClassDtor:
					Cloned->Classes[Slot.OwnerIndex].Destructor->Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::StructMethod:
					Cloned->Structs[Slot.OwnerIndex].Methods[Slot.MemberIndex].Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::StructCtor:
					Cloned->Structs[Slot.OwnerIndex].Constructors[Slot.MemberIndex].Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::StructDtor:
					Cloned->Structs[Slot.OwnerIndex].Destructor->Body = std::move(NewBody);
					break;
				case FCallableSlot::EKind::InterfaceMethod:
					Cloned->Interfaces[Slot.OwnerIndex].Methods[Slot.MemberIndex].Body = std::move(NewBody);
					break;
				}
				return RawPtr;
			};

			for (const auto& Delta : ValidatedDeltas)
			{
				const std::string& M = Delta.ModulePath;
				const std::string& PrevPreproc = PrevProgram.PackageSourceModules[Delta.ModIdx].Source;
				const std::string& CurrPreproc = CurrentProgram.PackageSourceModules[Delta.ModIdx].Source;
				std::unordered_set<const FBlockStmt*> ReplacedBodies;
				std::vector<FScopedTypeUse> NewBodyTypeUses;
				bool bAnyDeferredParsed = false;

				for (const std::size_t K : Delta.ChangedOrderIndices)
				{
					Check(Options.Annotation);
					const FBlockStmt& CurrBody = *Delta.CurrCallables[K].Body;
					std::unique_ptr<FBlockStmt> ReplacementBody;
					if (CurrBody.DeferredSyntax)
					{
						bAnyDeferredParsed = true;
						if (!ParserLookups)
						{
							ParserLookups.emplace(*Cloned, Options.Bindings);
						}
						const auto& DAnchor = CurrBody.DeferredSyntax;
						const FDeferredSyntax& D = *DAnchor;
						VeroScriptLexer BodyLexer(D.Source, D.Range.SourceId);
						BodyLexer.SetInitialPosition(D.Range.Position.Begin.Line, D.Range.Position.Begin.Column);
						auto BodyTokens = BodyLexer.Tokenize();
						VeroScriptParser Parser(BodyTokens, D.ModulePath, Cloned.get());
						ParserLookups->Attach(Parser);
						Parser.SetAllowInternalBuiltins(D.bAllowInternalBuiltins);
						Parser.SetDeclarationOutline(false, D.Source);
						Parser.RestoreDeclarationContext(D, true);
						Parser.SetSourceText(D.Source, D.Range.Position.Begin.Line, D.Range.Position.Begin.Column, D.Range.Begin);
						if (!BodyLexer.HasError())
						{
							ReplacementBody = Parser.ParseBodyFragment(D.Namespace, D.TypeParameters);
						}
						auto FragDecls = Parser.TakeFragmentDeclarations();
						if (BodyLexer.HasError() || Parser.HasError() || !ReplacementBody)
						{
							return Reject(EBodyDeltaRejectReason::BodyParseFailed,
							    "failed to parse edited deferred body in module: " + M);
						}
						if (FragDecls && (!FragDecls->Structs.empty() || !FragDecls->Classes.empty() ||
						                  !FragDecls->Interfaces.empty() || !FragDecls->Enums.empty() ||
						                  !FragDecls->TypeAliases.empty() || !FragDecls->DecltypeSpecs.empty()))
						{
							return Reject(EBodyDeltaRejectReason::UnsupportedDeclarationShape,
							    "edited deferred body introduced local declarations");
						}
						ReplacementBody->DefinitionModulePath = D.ModulePath;
						ReplacementBody->DefinitionNamespace = D.Namespace;
						if (FragDecls)
						{
							for (auto& Use : FragDecls->ScopedTypeUses)
							{
								if (!Use.Context) Use.Context = DAnchor;
								NewBodyTypeUses.push_back(std::move(Use));
							}
						}
					}
					else
					{
						ReplacementBody = CloneBlockStatement(CurrBody);
						if (!ReplacementBody)
						{
							return Reject(EBodyDeltaRejectReason::BodyParseFailed,
							    "failed to clone edited body in module: " + M);
						}
					}
					FBlockStmt* Installed = SetCallableBody(Delta.PrevCallables[K], std::move(ReplacementBody));
					ReplacedBodies.insert(Installed);
					++TotalReplacedBodies;
				}

				// Shift surviving AST positions ONLY if the edit actually shifted bytes or line offsets.
				FAstPositionShifter Shifter{Delta.ShiftMap, M, ReplacedBodies, {}, false};
				if (Delta.bHasNonZeroShift)
				{
					Shifter.ShiftProgram(*Cloned);
					if (Shifter.bFailed)
					{
						return Reject(EBodyDeltaRejectReason::UnprovableShift,
						    "AST position shift failed in module: " + M);
					}
				}

				// Rebuild ScopedTypeUses for module M only when needed.
				if (Delta.bHasNonZeroShift || bAnyDeferredParsed ||
				    !Cloned->ScopedTypeUses.empty() || !CurrentProgram.ScopedTypeUses.empty())
				{
					std::vector<FScopedTypeUse> UpdatedUses;
					UpdatedUses.reserve(Cloned->ScopedTypeUses.size() + NewBodyTypeUses.size());
					for (auto& Use : Cloned->ScopedTypeUses)
					{
						if (Use.Location.FileLabel == M)
						{
							std::size_t UseOff = 0;
							if (LineColToByteOffset(Delta.PrevLineOffsets, PrevPreproc.size(),
							        Use.Location.Line, Use.Location.Column, UseOff) &&
							    Delta.ShiftMap.IsInsideAnyOldEdit(UseOff))
							{
								continue;
							}
							if (Delta.bHasNonZeroShift)
							{
								Shifter.ShiftLocation(Use.Location);
								Shifter.ShiftDeferredPtr(Use.Context);
								if (Shifter.bFailed)
								{
									return Reject(EBodyDeltaRejectReason::UnprovableShift,
									    "scoped type use shift failed in module: " + M);
								}
							}
						}
						UpdatedUses.push_back(std::move(Use));
					}
					if (bAnyDeferredParsed)
					{
						for (auto& Use : NewBodyTypeUses)
						{
							UpdatedUses.push_back(std::move(Use));
						}
					}
					else
					{
						for (const auto& Use : CurrentProgram.ScopedTypeUses)
						{
							if (Use.Location.FileLabel == M)
							{
								std::size_t UseOff = 0;
								if (LineColToByteOffset(Delta.CurrLineOffsets, CurrPreproc.size(),
								        Use.Location.Line, Use.Location.Column, UseOff) &&
								    Delta.ShiftMap.IsInsideAnyNewEdit(UseOff))
								{
									UpdatedUses.push_back(Use);
								}
							}
						}
					}
					Cloned->ScopedTypeUses = std::move(UpdatedUses);
				}

				// Update preprocessed source & PreprocessLineMaps for module M.
				Cloned->PackageSourceModules[Delta.ModIdx].Source = CurrPreproc;
				const auto CurrMapIt = CurrentProgram.PreprocessLineMaps.find(M);
				if (CurrMapIt != CurrentProgram.PreprocessLineMaps.end())
				{
					Cloned->PreprocessLineMaps[M] = CurrMapIt->second;
				}
				else
				{
					Cloned->PreprocessLineMaps.erase(M);
				}
			}

			// 6. Incrementally refresh SourceMetadata only for modified modules (skipping full walk on zero-shift clean edits).
			Check(Options.Annotation);
			auto TempSession = std::make_shared<FCompileProcessingSession>(EffectiveProcessing);
			if (TempSession->HasErrors())
			{
				return Reject(EBodyDeltaRejectReason::ConfigOrLimitsMismatch,
				    "failed to create processing session for metadata refresh");
			}
			TempSession->Metadata = std::make_shared<FSourceMetadataSnapshot>(*PrevProgram.SourceMetadata);
			TempSession->Operations = Cloned->CompileGeneratedOperations;
			TempSession->Dependencies = PreviousPrepared.Dependencies;
			TempSession->bMetadataCollected = true;
			TempSession->bMetadataDirty = false;
			TempSession->bAllModulesMetadataDirty = false;
			const bool bRegistryWantsSyntax =
			    (EffectiveProcessing.Registry && EffectiveProcessing.Registry->RequiresSyntaxNodes());
			TempSession->bLastCollectAllSyntaxNodes = bRegistryWantsSyntax;
			for (const auto& Doc : TempSession->Metadata->Documents)
			{
				if (!Doc.Comments.empty())
				{
					TempSession->bLastCollectAllSyntaxNodes = true;
					break;
				}
			}

			auto UpdatedDocHashes = PreviousPrepared.SourceDocumentHashes;
			auto UpdatedRawSources = PreviousPrepared.RawModuleSources;
			bool bAnyDocStructureChanged = false;
			const auto SameSourcePos = [](const FAnnotationSourcePosition& A, const FAnnotationSourcePosition& B) -> bool
			{
				return A.FileLabel == B.FileLabel && A.Line == B.Line && A.Column == B.Column;
			};
			const auto SameSourceMappings = [&](const std::vector<FSourceDocument::FMapping>& A,
			                                    const std::vector<FSourceDocument::FMapping>& B) -> bool
			{
				if (A.size() != B.size()) return false;
				for (std::size_t I = 0; I < A.size(); ++I)
				{
					if (A[I].Begin != B[I].Begin || A[I].End != B[I].End ||
					    A[I].Origin.ProcessorId != B[I].Origin.ProcessorId ||
					    A[I].Origin.GenerationId != B[I].Origin.GenerationId ||
					    A[I].Origin.Range.SourceId != B[I].Origin.Range.SourceId ||
					    A[I].Origin.Range.Begin != B[I].Origin.Range.Begin ||
					    A[I].Origin.Range.End != B[I].Origin.Range.End ||
					    !SameSourcePos(A[I].Origin.Range.Position.Begin, B[I].Origin.Range.Position.Begin) ||
					    !SameSourcePos(A[I].Origin.Range.Position.End, B[I].Origin.Range.Position.End))
					{
						return false;
					}
				}
				return true;
			};

			for (const auto& ModPath : ModifiedModulePaths)
			{
				// Replace raw and preprocessed documents for ModPath from CurrentProgram.SourceMetadata.
				const std::string RawId = ModPath + ":raw";
				auto ReplaceDoc = [&](const std::string& DocId)
				{
					const auto* CurrDoc = CurrentProgram.SourceMetadata->FindDocument(DocId);
					if (!CurrDoc) return;
					UpdatedDocHashes[DocId] = Runtime::Fnv1a64(14695981039346656037ull, CurrDoc->Text);
					if (DocId == RawId)
					{
						UpdatedRawSources[ModPath] = CurrDoc->Text;
					}
					bool bReplaced = false;
					for (auto& Existing : TempSession->Metadata->Documents)
					{
						if (Existing.Id == DocId)
						{
							const auto NewLineOffsets = CurrDoc->LineOffsets.empty()
							    ? BuildLineOffsets(CurrDoc->Text)
							    : CurrDoc->LineOffsets;
							if (Existing.LineOffsets != NewLineOffsets ||
							    !Existing.Comments.empty() || !CurrDoc->Comments.empty() ||
							    !SameSourceMappings(Existing.Mappings, CurrDoc->Mappings))
							{
								bAnyDocStructureChanged = true;
							}
							Existing = *CurrDoc;
							if (Existing.LineOffsets.empty())
							{
								Existing.LineOffsets = NewLineOffsets;
							}
							bReplaced = true;
							break;
						}
					}
					if (!bReplaced)
					{
						bAnyDocStructureChanged = true;
						TempSession->Metadata->Documents.push_back(*CurrDoc);
					}
				};
				ReplaceDoc(RawId);
				ReplaceDoc(ModPath + ":accepted");
				ReplaceDoc(ModPath + ":active-input");
				ReplaceDoc(ModPath);
				TempSession->MarkModuleMetadataDirty(ModPath);
			}

			Cloned->CompileProcessingSession = TempSession;
			Cloned->SourceMetadata = TempSession->Metadata;
			const bool bNeedMetadataCollect = !ModifiedModulePaths.empty() &&
			    (bAnyNonZeroShift || bAnyDocStructureChanged || bRegistryWantsSyntax);
			if (bNeedMetadataCollect)
			{
				CollectProgramSourceMetadata(*Cloned);
				// Refresh InitialSourceMetadata for modified modules.
				for (const std::size_t ModIdx : ModifiedModuleIndices)
				{
					auto& Source = Cloned->PackageSourceModules[ModIdx];
					if (!Source.bFromPackage)
					{
						auto Initial = std::make_shared<FSourceMetadataSnapshot>();
						Initial->Retention = TempSession->Options.CommentRetention;
						Initial->Definitions = TempSession->Options.AnnotationDefinitions;
						for (const auto& D : TempSession->Metadata->Documents)
						{
							if (D.ModuleId == Source.ModulePath)
							{
								FSourceDocument LeanDocument;
								LeanDocument.Id = D.Id;
								LeanDocument.ModuleId = D.ModuleId;
								LeanDocument.LineOffsets = D.LineOffsets;
								LeanDocument.Mappings = D.Mappings;
								LeanDocument.Comments = D.Comments;
								Initial->Documents.push_back(std::move(LeanDocument));
							}
						}
						for (const auto& Node : TempSession->Metadata->Nodes)
						{
							if (Node.ModuleId == Source.ModulePath)
							{
								Initial->Nodes.push_back(Node);
							}
						}
						Source.InitialSourceMetadata = std::move(Initial);
					}
				}
			}
			else
			{
				TempSession->bMetadataDirty = false;
				TempSession->DirtyMetadataModules.clear();
			}

			// 7. Declarations, template parameters, and lexical type bounds are proven unchanged
			//    from PreviousPrepared; reuse bound declaration views and seal cleanly.
			Check(Options.Annotation);

			std::string SourceFingerprint;
			for (const auto& D : TempSession->Metadata->Documents)
			{
				std::uint64_t Hash = 0;
				if (!D.Text.empty())
				{
					Hash = Runtime::Fnv1a64(14695981039346656037ull, D.Text);
					UpdatedDocHashes[D.Id] = Hash;
				}
				else if (const auto It = UpdatedDocHashes.find(D.Id); It != UpdatedDocHashes.end())
				{
					Hash = It->second;
				}
				else
				{
					Hash = Runtime::Fnv1a64(14695981039346656037ull, D.Text);
				}
				Append(SourceFingerprint, D.Id);
				AppendNumber(SourceFingerprint, Hash);
			}

			FinalizeCompileProcessing(*Cloned);

			auto NewPrepared = std::make_shared<FPreparedProgram>();
			NewPrepared->HostFingerprint = HostIdentity(Options.Natives, Options.Bindings);
			NewPrepared->SemanticHostFingerprint = SemanticHostIdentity(Options.Natives, Options.Bindings);
			NewPrepared->RawModuleSources = std::move(UpdatedRawSources);
			NewPrepared->SourceDocumentHashes = std::move(UpdatedDocHashes);
			NewPrepared->bCacheable = PreviousPrepared.bCacheable && TempSession->Cacheable;
			NewPrepared->Dependencies = PreviousPrepared.Dependencies;
			NewPrepared->Operations = PreviousPrepared.Operations;

			Cloned->bDeclarationsPrepared = true;
			Cloned->PreparationHostFingerprint = NewPrepared->HostFingerprint;
			Cloned->AnnotationDependencies = NewPrepared->Dependencies;
			if (!bAnyNonZeroShift && !bNeedMetadataCollect)
			{
				NewPrepared->Declarations = PreviousPrepared.Declarations;
				if (!UpdatedBodySources.empty())
				{
					for (auto& Decl : NewPrepared->Declarations)
					{
						if (const auto It = UpdatedBodySources.find(Decl.Id); It != UpdatedBodySources.end())
						{
							Decl.BodySource = It->second;
						}
					}
				}
			}
			else
			{
				NewPrepared->Declarations = GetCompileDeclarationViews(*Cloned);
				std::unordered_map<std::string_view, const FAnnotationDeclarationView*> PrevById;
				PrevById.reserve(PreviousPrepared.Declarations.size());
				for (const auto& PrevDecl : PreviousPrepared.Declarations)
				{
					PrevById.emplace(PrevDecl.Id, &PrevDecl);
				}
				for (auto& Decl : NewPrepared->Declarations)
				{
					if (const auto It = PrevById.find(Decl.Id); It != PrevById.end())
					{
						const auto& PrevDecl = *It->second;
						Decl.CanonicalTypeName = PrevDecl.CanonicalTypeName;
						Decl.CanonicalBaseTypes = PrevDecl.CanonicalBaseTypes;
						if (Decl.TypeBounds.size() == PrevDecl.TypeBounds.size())
						{
							for (std::size_t BI = 0; BI < Decl.TypeBounds.size(); ++BI)
							{
								Decl.TypeBounds[BI].CanonicalInterfaceTypeName =
								    PrevDecl.TypeBounds[BI].CanonicalInterfaceTypeName;
							}
						}
						if (Decl.Parameters.size() == PrevDecl.Parameters.size())
						{
							for (std::size_t PI = 0; PI < Decl.Parameters.size(); ++PI)
							{
								Decl.Parameters[PI].CanonicalTypeName = PrevDecl.Parameters[PI].CanonicalTypeName;
							}
						}
					}
				}
			}

			// Compute exact canonical prepared fingerprint matching VeroScriptProgramPreparation::Prepare.
			NewPrepared->Fingerprint = NewPrepared->HostFingerprint;
			const auto& ConstantLimits = Cloned->ConstantEvaluationLimits;
			NewPrepared->Fingerprint += "$constexpr-1:" + std::to_string(ConstantLimits.MaxWork) + ":" +
			    std::to_string(ConstantLimits.MaxCallDepth) + ":" +
			    std::to_string(ConstantLimits.MaxExpressionDepth) + ":" +
			    std::to_string(ConstantLimits.MaxMemoryBytes) + ":" +
			    std::to_string(ConstantLimits.MaxCacheBytes);
			Append(NewPrepared->Fingerprint, SourceFingerprint);
			Append(NewPrepared->Fingerprint, Cloned->CompileProcessingFingerprint);
			std::vector<std::uint8_t> ProcessingBytes;
			std::string ProcessingError;
			if (!EncodeCompileOperations(Cloned->CompileGeneratedOperations, ProcessingBytes, ProcessingError))
			{
				return Reject(EBodyDeltaRejectReason::ScopeOrValidationFailed, ProcessingError);
			}
			AppendNumber(NewPrepared->Fingerprint,
			    Runtime::Fnv1a64(14695981039346656037ull, ProcessingBytes.data(), ProcessingBytes.size()));
			if (Cloned->SourceMetadata)
			{
				if (!EncodeSourceMetadataForFingerprint(*Cloned->SourceMetadata, ProcessingBytes, ProcessingError))
				{
					return Reject(EBodyDeltaRejectReason::ScopeOrValidationFailed, ProcessingError);
				}
				AppendNumber(NewPrepared->Fingerprint,
				    Runtime::Fnv1a64(14695981039346656037ull, ProcessingBytes.data(), ProcessingBytes.size()));
			}
			Append(NewPrepared->Fingerprint, Cloned->EntryModulePath);
			AppendNumber(NewPrepared->Fingerprint, Options.Annotation.MaxOperations);
			AppendNumber(NewPrepared->Fingerprint, Options.Annotation.MaxSourceBytes);
			AppendNumber(NewPrepared->Fingerprint, Options.Annotation.MaxProcessorsPerAnnotation);
			for (const auto& Import : Cloned->Imports)
			{
				Append(NewPrepared->Fingerprint, Import.ImporterModulePath);
				Append(NewPrepared->Fingerprint, Import.ResolvedPath);
				AppendNumber(NewPrepared->Fingerprint, Import.bReExport);
				AppendNumber(NewPrepared->Fingerprint, Import.bImplicit);
			}
			std::vector<std::string> Visible(Cloned->ProjectVisibleModulePaths.begin(),
			    Cloned->ProjectVisibleModulePaths.end());
			std::sort(Visible.begin(), Visible.end());
			for (const auto& Path : Visible)
			{
				Append(NewPrepared->Fingerprint, Path);
			}
			for (const auto& Op : NewPrepared->Operations)
			{
				Append(NewPrepared->Fingerprint, Op.TargetId);
				Append(NewPrepared->Fingerprint, Op.Source);
				AppendNumber(NewPrepared->Fingerprint, Op.Kind);
				AppendNumber(NewPrepared->Fingerprint, Op.Access);
				Append(NewPrepared->Fingerprint, Op.GenerationId);
			}
			for (const auto& Mod : Cloned->PackageSourceModules)
			{
				Append(NewPrepared->Fingerprint, Mod.ModulePath);
				Append(NewPrepared->Fingerprint, Mod.Source);
			}
			for (const auto& Dep : NewPrepared->Dependencies)
			{
				Append(NewPrepared->Fingerprint, Dep.Path);
				Append(NewPrepared->Fingerprint, Dep.Content);
				AppendNumber(NewPrepared->Fingerprint, Dep.bExists);
			}

			Check(Options.Annotation);
			Cloned->DeclarationPreparationFingerprint = NewPrepared->Fingerprint;
			Cloned->PreparationSeal = std::shared_ptr<const FProgramPreparationSeal>(
			    new FProgramPreparationSeal(NewPrepared->HostFingerprint, NewPrepared->Fingerprint));
			Cloned->bDeclarationPreparationCacheable = NewPrepared->bCacheable;
			Cloned->DeclarationGeneratedOperations = NewPrepared->Operations;
			NewPrepared->Program = std::move(Cloned);

			Out.bApplied = true;
			Out.RejectReason = EBodyDeltaRejectReason::None;
			Out.ModifiedModules = std::move(ModifiedModulePaths);
			Out.ReplacedBodies = TotalReplacedBodies;
			Out.bHostRebound = bHostRebound;
			Out.Preparation.Dependencies = NewPrepared->Dependencies;
			Out.Preparation.Prepared = std::move(NewPrepared);
			return Out;
		}
		catch (const FAnalysisCancelled&)
		{
			throw;
		}
		catch (const std::exception& E)
		{
			return Reject(EBodyDeltaRejectReason::ScopeOrValidationFailed, E.what());
		}
		catch (...)
		{
			return Reject(EBodyDeltaRejectReason::ScopeOrValidationFailed, "unknown body-only delta error");
		}
	}

	std::string ComputeCanonicalReflectionProjectionDigest(const FPreparedProgram& Prepared,
	    bool bIncludeLocations)
	{
		std::string Buffer;
		Buffer.reserve(4096);

		const auto AppendBytes = [&](std::string_view Value)
		{
			Buffer += std::to_string(Value.size());
			Buffer.push_back(':');
			Buffer.append(Value.data(), Value.size());
			Buffer.push_back(';');
		};
		const auto AppendUint = [&](std::uint64_t Value)
		{
			AppendBytes(std::to_string(Value));
		};
		const auto AppendBool = [&](bool Value)
		{
			Buffer.push_back(Value ? '1' : '0');
			Buffer.push_back(';');
		};
		const auto AppendPos = [&](const FAnnotationSourcePosition& Pos)
		{
			AppendBytes(Pos.FileLabel);
			AppendUint(Pos.Line);
			AppendUint(Pos.Column);
		};
		const auto AppendRange = [&](const FAnnotationSourceRange& Range)
		{
			AppendPos(Range.Begin);
			AppendPos(Range.End);
		};
		const auto AppendSourceRange = [&](const FSourceRange& Range)
		{
			AppendBytes(Range.SourceId);
			AppendUint(Range.Begin);
			AppendUint(Range.End);
			AppendRange(Range.Position);
		};

		std::function<void(const FAnnotationArgument&)> AppendArg = [&](const FAnnotationArgument& Arg)
		{
			AppendBytes(Arg.Name);
			AppendUint(static_cast<std::uint64_t>(Arg.Kind));
			AppendUint(static_cast<std::uint64_t>(Arg.ScalarKind));
			AppendBytes(Arg.RawText);
			AppendBytes(Arg.Value);
			AppendUint(Arg.Children.size());
			for (const auto& Child : Arg.Children)
			{
				AppendArg(Child);
			}
		};

		const auto AppendAnnotations = [&](const std::vector<FDeclarationAnnotation>& Annotations)
		{
			AppendUint(Annotations.size());
			for (const auto& Ann : Annotations)
			{
				AppendBytes(Ann.Name);
				AppendBytes(Ann.DefinitionId);
				AppendBytes(Ann.RawText);
				AppendUint(Ann.Ordinal);
				AppendUint(Ann.Arguments.size());
				for (const auto& Arg : Ann.Arguments)
				{
					AppendArg(Arg);
				}
				if (bIncludeLocations)
				{
					AppendRange(Ann.Range);
					AppendPos(Ann.NamePosition);
				}
			}
		};

		const auto AppendComments = [&](const std::vector<FSourceComment>& Comments)
		{
			AppendUint(Comments.size());
			for (const auto& Comment : Comments)
			{
				AppendUint(static_cast<std::uint64_t>(Comment.Kind));
				AppendBytes(Comment.Text);
				AppendBytes(Comment.OwnerId);
				AppendUint(static_cast<std::uint64_t>(Comment.Association));
				if (bIncludeLocations)
				{
					AppendSourceRange(Comment.Range);
				}
			}
		};

		const auto AppendDeclMeta = [&](const FDeclMeta& Meta)
		{
			AppendUint(Meta.size());
			for (const auto& Entry : Meta)
			{
				AppendBytes(Entry.first);
				AppendBytes(Entry.second);
			}
			AppendBytes(Meta.Documentation);
			AppendBytes(Meta.StableId);
			AppendAnnotations(Meta.Annotations);
			AppendComments(Meta.Comments);
			if (bIncludeLocations)
			{
				AppendSourceRange(Meta.SourceRange);
			}
		};

		AppendBytes(bIncludeLocations ? "vs-reflection-projection-loc-v1" : "vs-reflection-projection-v1");

		const auto& Program = Prepared.GetProgram();
		AppendBytes(Program.EntryModulePath);

		AppendUint(Program.Imports.size());
		for (const auto& Import : Program.Imports)
		{
			AppendBytes(Import.ImporterModulePath);
			AppendBytes(Import.ResolvedPath);
			AppendBool(Import.bReExport);
			AppendBool(Import.bImplicit);
		}

		std::vector<std::string> VisibleModules(Program.ProjectVisibleModulePaths.begin(),
		    Program.ProjectVisibleModulePaths.end());
		std::sort(VisibleModules.begin(), VisibleModules.end());
		AppendUint(VisibleModules.size());
		for (const auto& ModPath : VisibleModules)
		{
			AppendBytes(ModPath);
		}

		const auto& Declarations = Prepared.GetDeclarations();

		// Build a location-independent canonical identity map for declarations so line-number
		// shifts inside ordinary function bodies do not alter the canonical reflection projection
		// when bIncludeLocations == false (while preserving exact member/overload ordinals).
		std::map<std::string, std::string> IdToCanonicalKey;
		std::map<std::string, std::size_t> SiblingOrdinals;
		const auto ResolveCanonicalId = [&](const std::string& RawId) -> std::string
		{
			if (bIncludeLocations || RawId.empty())
			{
				return RawId;
			}
			const auto It = IdToCanonicalKey.find(RawId);
			if (It != IdToCanonicalKey.end())
			{
				return It->second;
			}
			return RawId;
		};
		for (const auto& Decl : Declarations)
		{
			const std::string OwnerCanon = ResolveCanonicalId(Decl.OwnerId);
			const std::string BaseKey = Decl.ModulePath + "|" + OwnerCanon + "|" +
			    std::to_string(static_cast<unsigned>(Decl.Target)) + "|" + Decl.Name;
			const std::size_t Ordinal = SiblingOrdinals[BaseKey]++;
			const std::string CanonKey = BaseKey + "#" + std::to_string(Ordinal);
			if (!Decl.Id.empty())
			{
				IdToCanonicalKey.emplace(Decl.Id, CanonKey);
			}
			for (std::size_t PI = 0; PI < Decl.Parameters.size(); ++PI)
			{
				if (!Decl.Parameters[PI].Id.empty())
				{
					IdToCanonicalKey.emplace(Decl.Parameters[PI].Id, CanonKey + "|param#" + std::to_string(PI));
				}
			}
		}

		const auto AppendCommentsNormalized = [&](const std::vector<FSourceComment>& Comments)
		{
			AppendUint(Comments.size());
			for (const auto& Comment : Comments)
			{
				AppendUint(static_cast<std::uint64_t>(Comment.Kind));
				AppendBytes(Comment.Text);
				AppendBytes(ResolveCanonicalId(Comment.OwnerId));
				AppendUint(static_cast<std::uint64_t>(Comment.Association));
				if (bIncludeLocations)
				{
					AppendSourceRange(Comment.Range);
				}
			}
		};

		const auto AppendDeclMetaNormalized = [&](const FDeclMeta& Meta)
		{
			AppendUint(Meta.size());
			for (const auto& Entry : Meta)
			{
				AppendBytes(Entry.first);
				AppendBytes(Entry.second);
			}
			AppendBytes(Meta.Documentation);
			AppendBytes(ResolveCanonicalId(Meta.StableId));
			AppendAnnotations(Meta.Annotations);
			AppendCommentsNormalized(Meta.Comments);
			if (bIncludeLocations)
			{
				AppendSourceRange(Meta.SourceRange);
			}
		};

		AppendUint(Declarations.size());
		for (const auto& Decl : Declarations)
		{
			AppendBytes(ResolveCanonicalId(Decl.ScopeId));
			AppendBytes(ResolveCanonicalId(Decl.ParentScopeId));
			AppendBool(Decl.bNested);
			AppendBool(Decl.bLocal);
			AppendBytes(ResolveCanonicalId(Decl.Id));
			AppendBytes(ResolveCanonicalId(Decl.OwnerId));
			AppendBytes(Decl.Name);
			AppendBytes(Decl.ModulePath);
			AppendBytes(Decl.BodyModulePath);
			AppendUint(static_cast<std::uint64_t>(Decl.Target));
			AppendUint(static_cast<std::uint64_t>(Decl.Access));
			AppendBool(Decl.bExported);
			AppendBool(Decl.bHasBody);
			AppendBool(Decl.bVirtual);
			AppendBool(Decl.bOverride);
			AppendBool(Decl.bFinal);
			AppendBool(Decl.bIsConst);
			AppendBool(Decl.bIsStatic);
			AppendBool(Decl.bDeleted);
			AppendBool(Decl.bPureVirtual);
			AppendBool(Decl.bHasDefault);
			AppendBool(Decl.bFromPackage);
			AppendBool(Decl.bGenerated);
			AppendBool(Decl.bIsRef);
			AppendBool(Decl.bIsMutable);
			AppendBool(Decl.bExplicit);
			AppendBool(Decl.bDefaulted);
			AppendBool(Decl.bConstexpr);
			AppendBytes(Decl.TypeName);
			AppendBytes(Decl.CanonicalTypeName);
			AppendBytes(Decl.DefaultValueSource);

			AppendUint(Decl.TypeParameters.size());
			for (const auto& Tp : Decl.TypeParameters) AppendBytes(Tp);
			AppendUint(Decl.TypeParameterDefaults.size());
			for (const auto& TpDef : Decl.TypeParameterDefaults) AppendBytes(TpDef);

			AppendUint(Decl.TemplateParameters.size());
			for (const auto& Param : Decl.TemplateParameters)
			{
				AppendBytes(Param.Id);
				AppendBytes(Param.Name);
				AppendBytes(Param.ValueTypeName);
				AppendBytes(Param.DefaultSource);
				AppendBool(Param.bValue);
				AppendBool(Param.bHasDefault);
				AppendBool(Param.bEnclosing);
			}

			AppendUint(Decl.BaseTypes.size());
			for (const auto& Base : Decl.BaseTypes) AppendBytes(Base);
			AppendUint(Decl.CanonicalBaseTypes.size());
			for (const auto& Base : Decl.CanonicalBaseTypes) AppendBytes(Base);
			AppendUint(Decl.BaseAccess.size());
			for (const auto Access : Decl.BaseAccess) AppendUint(static_cast<std::uint64_t>(Access));

			AppendUint(Decl.TypeBounds.size());
			for (const auto& Bound : Decl.TypeBounds)
			{
				AppendBytes(Bound.TypeParameter);
				AppendBytes(Bound.InterfaceTypeName);
				AppendBytes(Bound.CanonicalInterfaceTypeName);
			}

			AppendUint(Decl.Parameters.size());
			for (const auto& Param : Decl.Parameters)
			{
				AppendBytes(ResolveCanonicalId(Param.Id));
				AppendBytes(Param.Name);
				AppendBytes(Param.TypeName);
				AppendBytes(Param.CanonicalTypeName);
				AppendBool(Param.bIsRef);
				AppendBool(Param.bIsConst);
				AppendBool(Param.bIsVariadic);
				AppendBool(Param.bHasDefault);
				AppendBytes(Param.DefaultValueSource);
				AppendDeclMetaNormalized(Param.Metadata);
			}

			AppendUint(Decl.ConstraintClauses.size());
			for (const auto& Clause : Decl.ConstraintClauses)
			{
				AppendBytes(Clause.ConditionSource);
				AppendBytes(Clause.ConceptName);
				AppendBytes(Clause.CanonicalConceptId);
				AppendUint(static_cast<std::uint64_t>(Clause.ParameterIndex));
				AppendBool(Clause.bShorthand);
				if (bIncludeLocations)
				{
					AppendPos(Clause.Begin);
					AppendPos(Clause.End);
				}
			}

			AppendBytes(Decl.RequiresConditionSource);
			if (bIncludeLocations)
			{
				AppendPos(Decl.Location);
				AppendPos(Decl.RequiresBegin);
				AppendPos(Decl.RequiresEnd);
			}
			AppendDeclMetaNormalized(Decl.Metadata);
		}

		const auto& GeneratedOps = Prepared.GetCompileGeneratedOperations();
		AppendUint(GeneratedOps.size());
		for (const auto& Op : GeneratedOps)
		{
			AppendUint(static_cast<std::uint64_t>(Op.Kind));
			AppendUint(static_cast<std::uint64_t>(Op.Phase));
			AppendBytes(Op.Scope.ModuleId);
			AppendBytes(Op.Scope.NamespacePath);
			AppendBytes(ResolveCanonicalId(Op.Scope.OwnerId));
			AppendBytes(ResolveCanonicalId(Op.Scope.ScopeId));
			AppendBytes(ResolveCanonicalId(Op.Scope.InsertionBeforeId));
			AppendBytes(ResolveCanonicalId(Op.TargetId));
			AppendBytes(Op.ProcessorId);
			if (bIncludeLocations)
			{
				AppendBytes(Op.GenerationId);
				AppendBytes(Op.InputDigest);
			}
			AppendBytes(Op.Source);
			if (Op.Metadata.Annotations)
			{
				AppendBool(true);
				AppendAnnotations(*Op.Metadata.Annotations);
			}
			else
			{
				AppendBool(false);
			}
			if (Op.Metadata.Comments)
			{
				AppendBool(true);
				AppendCommentsNormalized(*Op.Metadata.Comments);
			}
			else
			{
				AppendBool(false);
			}
			AppendUint(Op.Metadata.Children.size());
			for (const auto& Child : Op.Metadata.Children)
			{
				AppendBytes(Child.Kind);
				if (bIncludeLocations)
				{
					AppendUint(Child.Begin);
					AppendUint(Child.End);
				}
			}
			if (bIncludeLocations)
			{
				AppendSourceRange(Op.EditRange);
			}
		}

		const auto& GeneratedDocs = Prepared.GetGeneratedDocuments();
		AppendUint(GeneratedDocs.size());
		for (const auto& Doc : GeneratedDocs)
		{
			AppendBytes(Doc.FileLabel);
			if (bIncludeLocations)
			{
				AppendBytes(Doc.GenerationId);
			}
			AppendBytes(Doc.Source);
			if (bIncludeLocations)
			{
				AppendPos(Doc.Origin);
				AppendPos(Doc.LookupAnchor);
			}
		}

		std::string Digest;
		if (!ExecutionSupport::Sha256(reinterpret_cast<const std::uint8_t*>(Buffer.data()), Buffer.size(), Digest))
		{
			return {};
		}
		return Digest;
	}
} // namespace VeroScript
