// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			// Installed on each immutable declaration context by EvaluateTemplateExpression.
			Context->State = ConstantEvaluationState;
			Context->MaxNodes = ConstantEvaluationLimits.MaxWork;
			Context->ResolveCall = [&, ReferenceModule, ReferenceNamespace, ReferenceBindings, ReferenceOwner, ReferenceAccess, LocalEnvironment, WithLocals](const FExpr &Expression, const std::vector<FTemplateEvaluationResult> &Arguments)
			{
				FConstantFunction Result;
				auto &Compiler = *const_cast<VeroScriptCompiler *>(this);
				FConstantLexicalScope LexicalScope(Compiler, WithLocals, LocalEnvironment);
				if (!LexicalScope.bValid)
				{
					Result.Status = ETemplateEvaluationStatus::LimitExceeded;
					Result.Reason = "constexpr lexical scope budget exceeded";
					return Result;
				}
				struct FGuard
				{
					VeroScriptCompiler &Compiler;
					std::string Module, Namespace, Owner, Access;
					FBindings Bindings;
					~FGuard()
					{
						Compiler.CurrentModulePath = std::move(Module);
						Compiler.CurrentNamespacePrefix = std::move(Namespace);
						Compiler.CurrentOwnerTypeLinkage = std::move(Owner);
						Compiler.CurrentAccessFunctionLinkage = std::move(Access);
						Compiler.ActiveTypeSubst = std::move(Bindings);
					}
				} Guard{Compiler, Compiler.CurrentModulePath, Compiler.CurrentNamespacePrefix,
				    Compiler.CurrentOwnerTypeLinkage, Compiler.CurrentAccessFunctionLinkage, Compiler.ActiveTypeSubst};
				Compiler.CurrentModulePath = ReferenceModule;
				Compiler.CurrentNamespacePrefix = ReferenceNamespace;
				Compiler.CurrentOwnerTypeLinkage = ReferenceOwner;
				Compiler.ActiveTypeSubst = ReferenceBindings;
				Compiler.CurrentAccessFunctionLinkage = ReferenceAccess;
				if (Expression.Kind == EExprKind::Call)
				{
					const auto& DirectCall = static_cast<const FCallExpr&>(Expression);
					if (Compiler.TryResolveTypeTraitConstantCall(DirectCall, ReferenceModule, Result))
					{
						return Result;
					}
				}
				if (!AllowFunctionCalls)
				{
					Result.Reason = "ordinary const calls are evaluated only when a constant is required";
					return Result;
				}
				std::vector<std::string> ArgumentTypes;
				for (const auto &Argument : Arguments)
				{
					if (Argument.Value.Type.Name.empty())
					{
						Result.Status = ETemplateEvaluationStatus::Dependent;
						return Result;
					}
					ArgumentTypes.push_back(Argument.Value.Type.Name);
				}
				const FMethodCallExpr *MethodCall = nullptr;
				std::unique_ptr<FMethodCallExpr> LexicalCall;
				std::unique_ptr<FCallExpr> QualifiedCall;
				const FCallExpr *FreeCall = nullptr;
				if (Expression.Kind == EExprKind::MethodCall)
				{
					MethodCall = &static_cast<const FMethodCallExpr &>(Expression);
				}
				else
				{
					FreeCall = &static_cast<const FCallExpr &>(Expression);
					if (!FreeCall->CalleeExpr && !FreeCall->bStandardLibraryQualified && !FreeCall->bImplementationBuiltinAccess &&
					    !Compiler.ResolveLocalEnumConstantLinkageName(FreeCall->Callee).empty())
					{
						Result.Reason = "enum constant is not callable: " + FreeCall->Callee;
						return Result;
					}
					LexicalCall = Compiler.MakeLexicalStaticCall(*FreeCall);
					if (LexicalCall)
					{
						MethodCall = LexicalCall.get();
					}
				}
				if (MethodCall && MethodCall->Object)
				{
					std::string QualifiedName;
					if (Compiler.TryBuildNamespaceQualifiedName(*MethodCall->Object, MethodCall->Method, QualifiedName) &&
					    Compiler.FindFunctionDeclForReference(QualifiedName, ReferenceModule))
					{
						QualifiedCall = std::make_unique<FCallExpr>(QualifiedName, std::vector<std::unique_ptr<FExpr>>{});
						QualifiedCall->TypeArgs = MethodCall->TypeArgs;
						QualifiedCall->bExplicitTemplateArguments = MethodCall->bExplicitTemplateArguments;
						FreeCall = QualifiedCall.get();
						MethodCall = nullptr;
					}
				}
				const std::vector<FFunctionParam> *Parameters = nullptr;
				const FBlockStmt *Body = nullptr;
				std::string ReturnType, Module, Namespace, Owner, AccessLinkage;
				FBindings Bindings;
				const auto AppendIdentityPart = [](std::string &Out, std::string_view Part)
				{
					Out += std::to_string(Part.size());
					Out += ':';
					Out.append(Part.data(), Part.size());
					Out += ';';
				};
				if (MethodCall)
				{
					std::string Receiver;
					if (!MethodCall->Object || !Compiler.TryBuildQualifiedExpressionName(*MethodCall->Object, Receiver))
					{
						Result.Reason = "constexpr requires a type-qualified static method";
						return Result;
					}
					Receiver = Compiler.QualifyTypeName(Compiler.SubstituteTypeName(Receiver), ReferenceModule);
					const FMethodDecl *Method = nullptr;
					if (!Compiler.ResolveMethodForCall(Receiver, MethodCall->Method, ArgumentTypes, Owner, Method,
					        Expression.Location, false, false, nullptr, false,
					        MethodCall->bExplicitTemplateArguments || !MethodCall->TypeArgs.empty() ? &MethodCall->TypeArgs : nullptr) ||
					    !Method)
					{
						Result.Reason = "no matching constexpr static method";
						return Result;
					}
					if (!Method->bConstexpr || !Method->bIsStatic || Method->bVirtual || Method->bOverride || Method->bFinal || Method->bDeleted || Method->bDefaulted)
					{
						Result.Reason = "selected method is outside the constexpr subset";
						return Result;
					}
					if (!Compiler.ValidateMemberAccess(Expression.Location, Owner, MethodCall->Method, true, Arguments.size(), Method))
					{
						Result.Reason = "constexpr method is inaccessible";
						return Result;
					}
					Module = Compiler.ResolveOwnerModulePath(Owner);
					Compiler.TryBuildGenericOwnerSubst(Owner, Bindings, Expression.Location);
					Parameters = &Method->Parameters;
					Body = Method->Body.get();
					ReturnType = Method->ReturnType;
					if (Method->ReturnPlaceholder.IsPlaceholder() || Method->bHasTrailingReturn ||
					    ReturnType.find("decltype(") != std::string::npos)
					{
						std::string ResolvedRet;
						if (Compiler.ResolveMethodReturnType(*Method, Owner, Module, Bindings, ResolvedRet, false))
						{
							ReturnType = std::move(ResolvedRet);
						}
					}
					const FMethodDecl *OriginalDecl = Method;
					std::string SpecializationKey;
					if (const auto Found = MethodSpecializationKeys.find(Method); Found != MethodSpecializationKeys.end())
					{
						const auto &Instance = MethodSpecializations.at(Found->second);
						Bindings = Instance.Bindings;
						OriginalDecl = Instance.Declaration;
						Body = Instance.Declaration->Body.get();
						SpecializationKey = Found->second;
					}
					Namespace = Compiler.NamespaceFromFunctionLinkage(Owner + "::" + Method->Name);
					AccessLinkage = Owner + "::" + Method->Name;
					Result.Identity = AccessLinkage + "|";
					AppendIdentityPart(Result.Identity, Module);
					AppendIdentityPart(Result.Identity, Namespace);
					AppendIdentityPart(Result.Identity, Owner);
					AppendIdentityPart(Result.Identity, std::to_string(reinterpret_cast<std::uintptr_t>(OriginalDecl)));
					AppendIdentityPart(Result.Identity, std::to_string(reinterpret_cast<std::uintptr_t>(Body)));
					AppendIdentityPart(Result.Identity, SpecializationKey);
					std::vector<std::pair<std::string, std::string>> SortedBindings(Bindings.begin(), Bindings.end());
					std::sort(SortedBindings.begin(), SortedBindings.end());
					for (const auto &Entry : SortedBindings)
					{
						AppendIdentityPart(Result.Identity, Entry.first);
						AppendIdentityPart(Result.Identity, Entry.second);
					}
				}
				else
				{
					if (!FreeCall || FreeCall->CalleeExpr) return Result;
					if (WithLocals)
					{
						const auto Count = LocalEnvironment ? (std::min)(LocalEnvironment->ScopeCount, Scopes.size()) : Scopes.size();
						for (std::size_t I = Count; I-- > 0;)
						{
							if (const auto Static = Scopes[I].StaticLocals.find(FreeCall->Callee);
							    Static != Scopes[I].StaticLocals.end())
							{
								const auto StaticGlobal = Compiler.Module->GlobalSlots.find(Static->second);
								if (!LocalEnvironment || (StaticGlobal != Compiler.Module->GlobalSlots.end() && StaticGlobal->second < LocalEnvironment->GlobalSlotBound))
								{
									Result.Reason = "indirect calls are not constexpr";
									return Result;
								}
							}
							if (const auto Slot = Scopes[I].Locals.find(FreeCall->Callee); Slot != Scopes[I].Locals.end() && (!LocalEnvironment || Slot->second < LocalEnvironment->SlotBound))
							{
								Result.Reason = "indirect calls are not constexpr";
								return Result;
							}
						}
					}
					const FFunctionDecl *Function = nullptr;
					const bool SavedHasError = Compiler.bHasError;
					const FScriptError SavedError = Compiler.Error;
					const std::size_t SavedDiagSize = Compiler.Diagnostics.size();
					Compiler.bHasError = false;
					bool bAmbiguous = false;
					if (!FreeCall->TypeArgs.empty() || FreeCall->bExplicitTemplateArguments)
					{
						Function = Compiler.FindGenericFreeFunctionDecl(FreeCall->Callee, Compiler.CurrentModulePath,
						    FreeCall->TypeArgs, ArgumentTypes, &bAmbiguous);
					}
					else
					{
						Function = Compiler.SelectFreeFunctionOverload(FreeCall->Callee, ArgumentTypes, &bAmbiguous, false);
						if (!Function && !bAmbiguous && !Compiler.bHasError)
						{
							std::vector<std::string> DummyConcrete;
							Function = Compiler.SelectGenericFreeFunctionOverload(
							    FreeCall->Callee, ArgumentTypes, DummyConcrete, &bAmbiguous, false);
						}
					}
					const bool bResolutionError = Compiler.bHasError;
					const std::string ResolutionReason = bResolutionError ? Compiler.Error.Message : std::string{};
					Compiler.bHasError = SavedHasError;
					Compiler.Error = SavedError;
					Compiler.Diagnostics.resize(SavedDiagSize);
					if (bAmbiguous)
					{
						Result.Status = ETemplateEvaluationStatus::Invalid;
						Result.Reason = "ambiguous constexpr call to '" + FreeCall->Callee + "'";
						return Result;
					}
					if (bResolutionError)
					{
						Result.Status = ETemplateEvaluationStatus::Invalid;
						Result.Reason = ResolutionReason.empty() ? "constexpr call resolution failed" : ResolutionReason;
						return Result;
					}
					if (!Function || !Function->bConstexpr || Function->bDeleted)
					{
						Result.Reason = "selected function is not constexpr";
						return Result;
					}
					std::vector<std::string> Concrete;
					if (!TemplateParameterNames(*Function).empty())
					{
						if (!Compiler.TryInferGenericFunctionTypeParams(*Function, ArgumentTypes, FreeCall->TypeArgs, Concrete))
						{
							Result.Status = ETemplateEvaluationStatus::Invalid;
							Result.Reason = "constexpr template deduction failed";
							return Result;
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
						    Expression.Location);
						if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
						{
							Result.Status = ETemplateEvaluationStatus::Invalid;
							Result.Reason = ConstraintCheck.Reason.empty()
							    ? "constexpr template constraints not satisfied"
							    : ConstraintCheck.Reason;
							return Result;
						}
					}
					const auto &Names = TemplateParameterNames(*Function);
					for (std::size_t I = 0; I < Names.size(); ++I)
					{
						Bindings[Names[I]] = Concrete[I];
					}
					Module = Function->ModulePath;
					const auto Dot = Function->Name.rfind('.');
					Namespace = Dot == std::string::npos ? "" : Function->Name.substr(0, Dot);
					Parameters = &Function->Parameters;
					Body = Function->Body.get();
					ReturnType = Function->ReturnType;
					if (Function->ReturnPlaceholder.IsPlaceholder() || Function->bHasTrailingReturn ||
					    ReturnType.find("decltype(") != std::string::npos)
					{
						std::string ResolvedRet;
						if (Compiler.ResolveFunctionReturnType(*Function, Bindings, ResolvedRet, false, &Concrete))
						{
							ReturnType = std::move(ResolvedRet);
						}
					}
					AccessLinkage = Compiler.MakeFreeFunctionLinkageName(*Function);
					Result.Identity = AccessLinkage + "|";
					AppendIdentityPart(Result.Identity, Module);
					AppendIdentityPart(Result.Identity, Namespace);
					AppendIdentityPart(Result.Identity, std::to_string(reinterpret_cast<std::uintptr_t>(Function)));
					AppendIdentityPart(Result.Identity, std::to_string(reinterpret_cast<std::uintptr_t>(Body)));
					for (const auto &Argument : Concrete)
					{
						AppendIdentityPart(Result.Identity, Argument);
					}
				}
				if (!Body)
				{
					Result.Status = ETemplateEvaluationStatus::Invalid;
					Result.Reason = "constexpr definition is unavailable";
					return Result;
				}
				Compiler.CurrentModulePath = Module;
				Compiler.CurrentNamespacePrefix = Namespace;
				Compiler.CurrentOwnerTypeLinkage = Owner;
				Compiler.ActiveTypeSubst = Bindings;
				std::vector<FFunctionParam> ExpandedConstexprParams;
				if (CompilerDetail::HasAnyPackInBindings(Bindings) ||
				    CompilerDetail::HasParameterPackInParams(*Parameters))
				{
					std::string PackErr;
					if (!CompilerDetail::ExpandFunctionParameterList(
					        *Parameters, Bindings,
					        [&](const std::string &T, const std::unordered_map<std::string, std::string> &S)
					        {
						        return Compiler.SubstituteTypeNameWith(T, S);
					        },
					        ExpandedConstexprParams, Bindings, PackErr))
					{
						Result.Status = ETemplateEvaluationStatus::Invalid;
						Result.Reason = PackErr.empty() ? "invalid constexpr parameter pack" : PackErr;
						return Result;
					}
					Parameters = &ExpandedConstexprParams;
					Compiler.ActiveTypeSubst = Bindings;
					std::string BodyErr;
					CompilerDetail::FPackExpansionCallbacks Callbacks;
					Callbacks.SubstituteType = [&](const std::string &T, const std::unordered_map<std::string, std::string> &S)
					{
						return Compiler.SubstituteTypeNameWith(T, S);
					};
					Callbacks.ReportError = [&](const std::string &Message, const FSourceLocation &)
					{
						if (BodyErr.empty())
						{
							BodyErr = Message;
						}
					};
					bool bBodyOk = true;
					auto ExpandedBody = CompilerDetail::ExpandPackSyntaxInBlock(*Body, Bindings, Callbacks, bBodyOk);
					if (!bBodyOk || !ExpandedBody)
					{
						Result.Status = ETemplateEvaluationStatus::Invalid;
						Result.Reason = BodyErr.empty() ? "invalid constexpr pack or fold body" : BodyErr;
						return Result;
					}
					ExpandedPackBodies.push_back(std::move(ExpandedBody));
					Body = ExpandedPackBodies.back().get();
				}
				if (!Body->DefinitionParameterNames.empty() && Body->DefinitionParameterNames.size() != Parameters->size())
				{
					Result.Status = ETemplateEvaluationStatus::Invalid;
					Result.Reason = "invalid constexpr definition parameter mapping";
					return Result;
				}
				if (!ResolveTemplateValueType(ReturnType, Module, Bindings, Result.ReturnType))
				{
					Result.Status = ETemplateEvaluationStatus::Invalid;
					Result.Reason = "unsupported constexpr return type";
					return Result;
				}
				for (std::size_t I = 0; I < Parameters->size(); ++I)
				{
					const auto &Parameter = (*Parameters)[I];
					FTemplateValueType Type;
					if (Parameter.bIsRef || Parameter.bIsVariadic || !ResolveTemplateValueType(Parameter.TypeName, Module, Bindings, Type))
					{
						Result.Status = ETemplateEvaluationStatus::Invalid;
						Result.Reason = "constexpr parameters must be scalar values";
						return Result;
					}
					Result.ParameterTypes.push_back(Type);
					Result.ParameterNames.push_back(Body->DefinitionParameterNames.empty() ? Parameter.Name : Body->DefinitionParameterNames[I]);
					Result.ParameterConsts.push_back(Parameter.bIsConst);
					Result.Defaults.push_back(Parameter.DefaultValue.get());
				}
				Result.DefaultContext = ContextFor(Module, Namespace, Bindings, Owner, false, AccessLinkage, nullptr);
				for (const auto &Alias : Body->DefinitionTemplateAliases)
				{
					if (const auto Found = Bindings.find(Alias.second); Found != Bindings.end())
					{
						Bindings[Alias.first] = Found->second;
					}
				}
				if (!Body->DefinitionModulePath.empty())
				{
					Module = Body->DefinitionModulePath;
					Namespace = Body->DefinitionNamespace;
				}
				Result.DeclarationContext = ContextFor(Module, Namespace, Bindings, Owner, false, AccessLinkage, nullptr);
				Result.Body = Body;
				Result.Status = ETemplateEvaluationStatus::Constant;
				return Result;
			};
