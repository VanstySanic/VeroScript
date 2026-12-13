// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			void EmitLine(const FSourceLocation& Location)
			{
				ActiveLocation = Location;
				if (Location.FileLabel.empty())
				{
					return;
				}
				// A quoted #line file makes Roslyn's portable-PDB source embedding try
				// to open in-memory labels such as "<memory>". Keep the generated TU
				// self-contained while retaining both the logical label and line.
				Out << "// VeroScript source: " << EscapeCSharpString(Location.FileLabel)
				    << ':' << Location.Line << "\n#line " << Location.Line << "\n";
			}

			void Indent(const int Depth)
			{
				for (int Index = 0; Index < Depth; ++Index)
				{
					Out << "\t";
				}
			}

			bool IsVisibleFromActiveModule(
			    const std::string& ModulePath,
			    const bool bExported) const
			{
				return ModuleVisibility::CanAccessSymbol(
				    *Program, ModulePath, bExported, ActiveModulePath);
			}

			std::string FunctionIdentifier(const FFunctionDecl& Function) const
			{
				std::string Result = "Vs_" + SymbolIdentifier(CanonicalSymbol(Function.Name));
				if (!Function.bExported)
				{
					Result += "_M_";
					Result += EncodeModuleSuffix(Function.ModulePath);
				}
				for (std::size_t Index = 0; Index < Function.Parameters.size(); ++Index)
				{
					const FFunctionParam& Parameter = Function.Parameters[Index];
					if (!Parameter.bIsRef)
					{
						continue;
					}
					Result += Parameter.bIsConst ? "_CRef_" : "_Ref_";
					Result += std::to_string(Index);
				}
				return Result;
			}

			std::string FunctionIdentifierForSymbol(const std::string& Symbol) const
			{
				const auto Found = FunctionDecls.find(Symbol);
				if (Found != FunctionDecls.end())
				{
					const FFunctionDecl* Selected = nullptr;
					for (const FFunctionDecl* Function : Found->second)
					{
						if (!Function || !IsVisibleFromActiveModule(Function->ModulePath, Function->bExported))
						{
							continue;
						}
						if (Function->ModulePath == ActiveModulePath)
						{
							return FunctionIdentifier(*Function);
						}
						if (!Selected)
						{
							Selected = Function;
						}
					}
					if (Selected)
					{
						return FunctionIdentifier(*Selected);
					}
				}
				return "Vs_" + SymbolIdentifier(Symbol);
			}

			const FVarDeclStmt* FindGlobalExact(const std::string& Name) const
			{
				const FVarDeclStmt* Selected = nullptr;
				for (const FVarDeclStmt* Global : Globals)
				{
					if (!Global || CanonicalSymbol(Global->Name) != Name || !IsVisibleFromActiveModule(Global->ModulePath, Global->bExported))
					{
						continue;
					}
					if (Global->ModulePath == ActiveModulePath)
					{
						return Global;
					}
					if (!Selected)
					{
						Selected = Global;
					}
				}
				return Selected;
			}

			const FVarDeclStmt* ResolveGlobal(const std::string& Name) const
			{
				std::string CanonicalName = CanonicalSymbol(Name);
				const bool bGlobalQualified = CanonicalName.rfind("::", 0) == 0;
				if (bGlobalQualified)
				{
					CanonicalName.erase(0, 2);
				}
				if (!bGlobalQualified && CanonicalName.find("::") == std::string::npos && !ActiveNamespace.empty())
				{
					std::string Scope = ActiveNamespace;
					while (!Scope.empty())
					{
						if (const FVarDeclStmt* Global =
						        FindGlobalExact(Scope + "::" + CanonicalName))
						{
							return Global;
						}
						const std::size_t Separator = Scope.rfind("::");
						Scope = Separator == std::string::npos
						    ? std::string()
						    : Scope.substr(0, Separator);
					}
				}
				if (const FVarDeclStmt* Global = FindGlobalExact(CanonicalName))
				{
					return Global;
				}
				if (bGlobalQualified || CanonicalName.find("::") != std::string::npos)
				{
					return nullptr;
				}
				for (const FUsingNamespaceDecl& Directive : Program->UsingNamespaces)
				{
					if (!ShouldEmit(Directive.ModulePath))
					{
						continue;
					}
					if (!IsUsingDirectiveVisible(Directive))
					{
						continue;
					}
					for (const std::string& Target : UsingNamespaceTargets(Directive))
					{
						if (const FVarDeclStmt* Global =
						        FindGlobalExact(Target + "::" + CanonicalName))
						{
							return Global;
						}
					}
				}
				return nullptr;
			}

			static std::string GlobalIdentifier(const FVarDeclStmt& Global)
			{
				std::string Result = "VsGlobal_" + SymbolIdentifier(CanonicalSymbol(Global.Name));
				if (!Global.bExported)
				{
					Result += "_M_";
					Result += EncodeModuleSuffix(Global.ModulePath);
				}
				return Result;
			}

			std::string ResolveEnumMember(const std::string& Name) const
			{
				const std::string CanonicalName = CanonicalSymbol(Name);
				if (const auto Found = QualifiedEnumMembers.find(CanonicalName);
				    Found != QualifiedEnumMembers.end())
				{
					return Found->second;
				}
				if (!ActiveNamespace.empty())
				{
					std::string Scope = ActiveNamespace;
					while (!Scope.empty())
					{
						const std::string Candidate = Scope + "::" + CanonicalName;
						if (const auto Found = QualifiedEnumMembers.find(Candidate);
						    Found != QualifiedEnumMembers.end())
						{
							return Found->second;
						}
						if (const auto Found = InjectedEnumMembers.find(Candidate);
						    Found != InjectedEnumMembers.end())
						{
							return Found->second;
						}
						const std::size_t Separator = Scope.rfind("::");
						if (Separator == std::string::npos)
						{
							break;
						}
						Scope.erase(Separator);
					}
				}
				if (const auto Found = InjectedEnumMembers.find(CanonicalName);
				    Found != InjectedEnumMembers.end())
				{
					return Found->second;
				}

				if (CanonicalName.find("::") == std::string::npos)
				{
					for (const FUsingNamespaceDecl& Directive : Program->UsingNamespaces)
					{
						if (!ShouldEmit(Directive.ModulePath))
						{
							continue;
						}
						if (!IsUsingDirectiveVisible(Directive))
						{
							continue;
						}
						for (const std::string& Target : UsingNamespaceTargets(Directive))
						{
							const auto Found = InjectedEnumMembers.find(Target + "::" + CanonicalName);
							if (Found != InjectedEnumMembers.end())
							{
								return Found->second;
							}
						}
					}
				}
				else
				{
					for (const FUsingNamespaceDecl& Directive : Program->UsingNamespaces)
					{
						if (!ShouldEmit(Directive.ModulePath))
						{
							continue;
						}
						if (!IsUsingDirectiveVisible(Directive))
						{
							continue;
						}
						for (const std::string& Target : UsingNamespaceTargets(Directive))
						{
							const auto Found = QualifiedEnumMembers.find(Target + "::" + CanonicalName);
							if (Found != QualifiedEnumMembers.end())
							{
								return Found->second;
							}
						}
					}
				}
				return {};
			}

			std::string ResolveEnumMemberType(const std::string& Name) const
			{
				const std::string Emitted = ResolveEnumMember(Name);
				if (const auto Found = EmittedEnumMemberTypes.find(Emitted);
				    Found != EmittedEnumMemberTypes.end())
				{
					return Found->second;
				}
				return {};
			}

			bool SplitGenericType(
			    std::string Type,
			    std::string& OutBase,
			    std::vector<std::string>& OutArgs) const
			{
				Type = Trim(ResolveAlias(Trim(std::move(Type))));
				if (Type.size() > 2 && Type.compare(Type.size() - 2, 2, "[]") == 0)
				{
					OutBase = "array";
					OutArgs = {ResolveAlias(Trim(Type.substr(0, Type.size() - 2)))};
					return true;
				}
				const std::size_t Open = Type.find('<');
				if (Open == std::string::npos || Type.back() != '>')
				{
					return false;
				}
				OutBase = Trim(Type.substr(0, Open));
				OutArgs = SplitTypeArguments(
				    std::string_view(Type).substr(Open + 1, Type.size() - Open - 2));
				for (std::string& Arg : OutArgs)
				{
					Arg = ResolveAlias(Trim(std::move(Arg)));
				}
				return true;
			}

			std::string ResolveFunctionSymbol(const std::string& Name) const
			{
				const std::string CanonicalName = CanonicalSymbol(Name);
				if (CanonicalName.rfind("::", 0) == 0) return CanonicalName.substr(2);
				std::string Resolved = ResolveInNamespace(CanonicalName, FunctionNames);
				if (Resolved == CanonicalName && CanonicalName.find("::") == std::string::npos)
				{
					const std::vector<std::string> Imported =
					    ResolveUsingSymbols(CanonicalName, FunctionNames);
					if (Imported.size() == 1)
					{
						Resolved = Imported.front();
					}
				}
				return Resolved;
			}

			std::string ResolveUserTypeSymbol(const std::string& Type) const
			{
				std::string Base;
				std::vector<std::string> Args;
				if (!SplitGenericType(Type, Base, Args))
				{
					Base = Type;
				}
				std::string Canonical = CanonicalSymbol(Base);
				if (Canonical == "std.delegate" || Canonical == "std::delegate")
				{
					Canonical = "delegate";
				}
				else if (Canonical == "std.multicast_delegate" || Canonical == "std::multicast_delegate")
				{
					Canonical = "multicast_delegate";
				}
				std::string Resolved = ResolveInNamespace(Canonical, UserTypeNames);
				if (Resolved == Canonical && Canonical.find("::") == std::string::npos)
				{
					const std::vector<std::string> Imported = ResolveUsingSymbols(Canonical, UserTypeNames);
					if (Imported.size() == 1)
					{
						Resolved = Imported.front();
					}
				}
				return UserTypeNames.find(Resolved) == UserTypeNames.end() ? std::string() : Resolved;
			}

			std::string SubstituteUserTypeArguments(
			    const std::string& OwnerType,
			    std::string Type) const
			{
				std::string OwnerBase;
				std::vector<std::string> OwnerArguments;
				if (!SplitGenericType(ResolveAlias(OwnerType), OwnerBase, OwnerArguments))
				{
					OwnerBase = ResolveAlias(OwnerType);
				}
				const std::string Owner = ResolveUserTypeSymbol(OwnerBase);
				std::unordered_map<std::string, std::string> Arguments;
				const auto Collect = [&](const auto& Decl)
				{
					if (CanonicalSymbol(Decl.Name) != Owner || Decl.TypeParams.size() != OwnerArguments.size())
					{
						return;
					}
					for (std::size_t Index = 0; Index < Decl.TypeParams.size(); ++Index)
					{
						Arguments.emplace(Decl.TypeParams[Index], OwnerArguments[Index]);
					}
				};
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					Collect(Struct);
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					Collect(Class);
				}
				const bool bReference = Runtime::IsReferenceTypeName(Type);
				const bool bConstReference = bReference && Runtime::IsConstReferenceTypeName(Type);
				if (bReference)
				{
					Type = std::string(Runtime::StripReferenceTypeName(Type));
				}
				Type = SubstituteFunctionTypeArguments(std::move(Type), Arguments);
				if (bReference)
				{
					Type = bConstReference ? "const ref " + Type : "ref " + Type;
				}
				return Type;
			}

			std::size_t UserTypeArity(const std::string& OwnerType) const
			{
				std::string Base;
				std::vector<std::string> Arguments;
				if (OwnerType == ActiveTypeName && !ActiveTypeParameters.empty())
				{
					return ActiveTypeParameters.size();
				}
				return SplitGenericType(ResolveAlias(OwnerType), Base, Arguments)
				    ? Arguments.size()
				    : 0;
			}

			FResolvedUserField ResolveUserField(const std::string& OwnerType,
			    const std::string& Name) const
			{
				const std::string Owner = ResolveUserTypeSymbol(OwnerType);
				const std::size_t Arity = UserTypeArity(OwnerType);
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					if (CanonicalSymbol(Struct.Name) == Owner && Struct.TypeParams.size() == Arity)
					{
						for (const FFieldDecl& Field : Struct.Fields)
						{
							if (Field.Name == Name)
							{
								return {&Field, OwnerType};
							}
						}
					}
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					if (CanonicalSymbol(Class.Name) == Owner && Class.TypeParams.size() == Arity)
					{
						for (const FFieldDecl& Field : Class.Fields)
						{
							if (Field.Name == Name)
							{
								return {&Field, OwnerType};
							}
						}
						if (!Class.BaseTypeNames.empty())
						{
							return ResolveUserField(SubstituteUserTypeArguments(
							                            OwnerType, Class.BaseTypeNames.front()),
							    Name);
						}
						return {};
					}
				}
				return {};
			}

			FResolvedUserMethod ResolveUserMethod(const std::string& OwnerType, const std::string& Name,
			    const FExprArgumentView Arguments, const FMethodBindingSelection* Binding = nullptr) const
			{
				const std::string Owner = ResolveUserTypeSymbol(OwnerType);
				const std::size_t Arity = UserTypeArity(OwnerType);
				const FMethodDecl* Best = nullptr;
				int BestScore = -1000;
				bool bTie = false;
				const auto Find = [&](const auto& Decl) -> const FMethodDecl*
				{
					if (CanonicalSymbol(Decl.Name) != Owner || Decl.TypeParams.size() != Arity)
					{
						return nullptr;
					}
					for (const FMethodDecl& Method : Decl.Methods)
					{
						if (Method.Name != Name || Method.bDeleted || (Binding && Method.bIsConst != Binding->bConst))
						{
							continue;
						}
						std::size_t Required = 0;
						for (const FFunctionParam& Parameter : Method.Parameters)
						{
							if (!Parameter.DefaultValue && !Parameter.bIsVariadic)
							{
								++Required;
							}
						}
						const bool bVariadic = !Method.Parameters.empty() && Method.Parameters.back().bIsVariadic;
						if (Arguments.size() < Required || (!bVariadic && Arguments.size() > Method.Parameters.size()))
						{
							continue;
						}
						int Score = 0;
						bool bMatches = true;
						for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
						{
							const std::size_t ParameterIndex = bVariadic
							    ? std::min(Index, Method.Parameters.size() - 1)
							    : Index;
							const FFunctionParam& Parameter = Method.Parameters[ParameterIndex];
							const FExpr* Argument = Arguments[Index];
							const bool bExplicitRef = Argument && Argument->Kind == EExprKind::Ref;
							if (bExplicitRef && !Parameter.bIsRef)
							{
								bMatches = false;
								break;
							}
							const FExpr* Target = bExplicitRef
							    ? static_cast<const FRefExpr&>(*Argument).Operand.get()
							    : Argument;
							bool bArgumentIsConst = false;
							if (Parameter.bIsRef && Target)
							{
								bArgumentIsConst = IsKnownConstRefTarget(*Target);
								if (!Parameter.bIsConst && (bArgumentIsConst || (!bExplicitRef && !CanBindImplicitRefReceiver(*Target))))
								{
									bMatches = false;
									break;
								}
							}
							const int Match = ParameterMatchScore(SubstituteUserTypeArguments(
							                                          OwnerType, Parameter.TypeName),
							    Argument ? InferExprType(*Argument) : std::string{});
							if (Match < 0)
							{
								bMatches = false;
								break;
							}
							const int ModeBonus = bExplicitRef
							    ? (bArgumentIsConst == Parameter.bIsConst ? 2 : 1)
							    : (!Parameter.bIsRef ? 3 : (!Parameter.bIsConst ? 2 : 1));
							Score += Match * 4 + ModeBonus;
						}
						if (!bMatches)
						{
							continue;
						}
						if (Score > BestScore)
						{
							Best = &Method;
							BestScore = Score;
							bTie = false;
						}
						else if (Score == BestScore)
						{
							bTie = true;
						}
					}
					return bTie ? nullptr : Best;
				};
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					if (CanonicalSymbol(Struct.Name) == Owner && Struct.TypeParams.size() == Arity)
					{
						return {Find(Struct), OwnerType};
					}
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					if (CanonicalSymbol(Class.Name) == Owner && Class.TypeParams.size() == Arity)
					{
						if (const FMethodDecl* Method = Find(Class))
						{
							return {Method, OwnerType};
						}
						if (!Class.BaseTypeNames.empty())
						{
							return ResolveUserMethod(SubstituteUserTypeArguments(
							                             OwnerType, Class.BaseTypeNames.front()),
							    Name, Arguments, Binding);
						}
						return {};
					}
				}
				return {};
			}

			FResolvedUserConstructor ResolveUserConstructor(
			    const std::string& OwnerType,
			    const FExprArgumentView Arguments) const
			{
				const std::string Owner = ResolveUserTypeSymbol(OwnerType);
				const std::size_t Arity = UserTypeArity(OwnerType);
				const FConstructorDecl* Best = nullptr;
				int BestScore = -1000;
				bool bTie = false;
				const auto Find = [&](const auto& Decl)
				{
					if (CanonicalSymbol(Decl.Name) != Owner || Decl.TypeParams.size() != Arity)
					{
						return;
					}
					for (const FConstructorDecl& Constructor : Decl.Constructors)
					{
						if (Constructor.bDeleted)
						{
							continue;
						}
						std::size_t Required = 0;
						for (const FFunctionParam& Parameter : Constructor.Parameters)
						{
							if (!Parameter.DefaultValue && !Parameter.bIsVariadic)
							{
								++Required;
							}
						}
						const bool bVariadic = !Constructor.Parameters.empty() && Constructor.Parameters.back().bIsVariadic;
						if (Arguments.size() < Required || (!bVariadic && Arguments.size() > Constructor.Parameters.size()))
						{
							continue;
						}
						int Score = 0;
						bool bMatches = true;
						for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
						{
							const std::size_t ParameterIndex = bVariadic
							    ? std::min(Index, Constructor.Parameters.size() - 1)
							    : Index;
							const FFunctionParam& Parameter = Constructor.Parameters[ParameterIndex];
							const FExpr* Argument = Arguments[Index];
							const bool bExplicitRef = Argument && Argument->Kind == EExprKind::Ref;
							if (bExplicitRef && !Parameter.bIsRef)
							{
								bMatches = false;
								break;
							}
							const FExpr* Target = bExplicitRef
							    ? static_cast<const FRefExpr&>(*Argument).Operand.get()
							    : Argument;
							if (Parameter.bIsRef && Target && !Parameter.bIsConst)
							{
								if (IsKnownConstRefTarget(*Target) || (!bExplicitRef && !CanBindImplicitRefReceiver(*Target)))
								{
									bMatches = false;
									break;
								}
							}
							const int Match = ParameterMatchScore(SubstituteUserTypeArguments(
							                                          OwnerType, Parameter.TypeName),
							    Argument ? InferExprType(*Argument) : std::string{});
							if (Match < 0)
							{
								bMatches = false;
								break;
							}
							const int ModeBonus = bExplicitRef ? 2 : (!Parameter.bIsRef ? 3 : (!Parameter.bIsConst ? 2 : 1));
							Score += Match * 4 + ModeBonus;
						}
						if (!bMatches)
						{
							continue;
						}
						if (Score > BestScore)
						{
							Best = &Constructor;
							BestScore = Score;
							bTie = false;
						}
						else if (Score == BestScore)
						{
							bTie = true;
						}
					}
				};
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					Find(Struct);
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					Find(Class);
				}
				return {bTie ? nullptr : Best, OwnerType};
			}

			static std::size_t RequiredParameterCount(const FFunctionDecl& Function)
			{
				std::size_t Count = 0;
				for (const FFunctionParam& Parameter : Function.Parameters)
				{
					if (!Parameter.DefaultValue && !Parameter.bIsVariadic)
					{
						++Count;
					}
				}
				return Count;
			}

			int ParameterMatchScore(const std::string& ParameterType,
			    const std::string& ArgumentType) const
			{
				const std::string Parameter = NormalizeType(ParameterType);
				const std::string Argument = NormalizeType(ArgumentType);
				if (Parameter == Argument) return 8;
				if (Parameter.empty() || Argument.empty()) return 1;
				if (Argument == "nullptr")
				{
					std::string Payload;
					if (IsBuiltinHandleType(Parameter, Payload)) return 1;
					const std::string Owner = ResolveUserTypeSymbol(Parameter);
					const std::size_t Arity = UserTypeArity(Parameter);
					for (const auto& Decl : Program->Classes)
					{
						if (!ShouldEmit(Decl.ModulePath))
						{
							continue;
						}
						if (CanonicalSymbol(Decl.Name) == Owner && Decl.TypeParams.size() == Arity) return 1;
					}
					for (const auto& Decl : Program->Interfaces)
					{
						if (!ShouldEmit(Decl.ModulePath))
						{
							continue;
						}
						if (CanonicalSymbol(Decl.Name) == Owner && Decl.TypeParams.size() == Arity) return 1;
					}
				}
				if (IsNumericType(Parameter) && IsNumericType(Argument)) return 3;
				if (EnumTypeNames.find(CanonicalSymbol(Argument)) != EnumTypeNames.end() && IsNumericType(Parameter))
				{
					return 2;
				}
				return -1000;
			}

			int FunctionParameterMatchScore(
			    const FFunctionDecl& Function,
			    const std::string& ParameterType,
			    const std::string& ArgumentType) const
			{
				const std::string Parameter = NormalizeType(ParameterType);
				if (std::find(Function.TypeParams.begin(), Function.TypeParams.end(), Parameter) != Function.TypeParams.end())
				{
					return 5;
				}
				std::string ParameterBase;
				std::string ArgumentBase;
				std::vector<std::string> ParameterArgs;
				std::vector<std::string> ArgumentArgs;
				if (SplitGenericType(Parameter, ParameterBase, ParameterArgs) && SplitGenericType(ArgumentType, ArgumentBase, ArgumentArgs) && ParameterBase == ArgumentBase && ParameterArgs.size() == ArgumentArgs.size())
				{
					int Score = 4;
					for (std::size_t Index = 0; Index < ParameterArgs.size(); ++Index)
					{
						const int Match = FunctionParameterMatchScore(
						    Function, ParameterArgs[Index], ArgumentArgs[Index]);
						if (Match < 0)
						{
							return Match;
						}
						Score += Match;
					}
					return Score;
				}
				return ParameterMatchScore(Parameter, ArgumentType);
			}

			void InferFunctionTypeArguments(
			    const FFunctionDecl& Function,
			    const std::string& ParameterType,
			    const std::string& ArgumentType,
			    std::unordered_map<std::string, std::string>& OutTypes) const
			{
				const std::string Parameter = NormalizeType(ParameterType);
				if (std::find(Function.TypeParams.begin(), Function.TypeParams.end(), Parameter) != Function.TypeParams.end())
				{
					OutTypes.try_emplace(Parameter, ResolveAlias(ArgumentType));
					return;
				}
				std::string ParameterBase;
				std::string ArgumentBase;
				std::vector<std::string> ParameterArgs;
				std::vector<std::string> ArgumentArgs;
				if (!SplitGenericType(Parameter, ParameterBase, ParameterArgs) || !SplitGenericType(ArgumentType, ArgumentBase, ArgumentArgs) || ParameterBase != ArgumentBase || ParameterArgs.size() != ArgumentArgs.size())
				{
					return;
				}
				for (std::size_t Index = 0; Index < ParameterArgs.size(); ++Index)
				{
					InferFunctionTypeArguments(
					    Function, ParameterArgs[Index], ArgumentArgs[Index], OutTypes);
				}
			}

			std::string SubstituteFunctionTypeArguments(
			    std::string Type,
			    const std::unordered_map<std::string, std::string>& Types) const
			{
				Type = ResolveAlias(Trim(std::move(Type)));
				if (const auto Found = Types.find(Type); Found != Types.end())
				{
					return Found->second;
				}
				if (Runtime::IsReferenceTypeName(Type))
				{
					const bool bConst = Runtime::IsConstReferenceTypeName(Type);
					return (bConst ? "const ref " : "ref ") + SubstituteFunctionTypeArguments(std::string(Runtime::StripReferenceTypeName(Type)), Types);
				}
				std::vector<std::string> FunctionParams;
				std::string FunctionReturn;
				if (Runtime::ParseFunctionType(Type, FunctionParams, FunctionReturn))
				{
					for (std::string& Parameter : FunctionParams)
					{
						Parameter = SubstituteFunctionTypeArguments(std::move(Parameter), Types);
					}
					return Runtime::MakeFunctionTypeName(FunctionParams,
					    SubstituteFunctionTypeArguments(std::move(FunctionReturn), Types));
				}
				std::string Base;
				std::vector<std::string> Args;
				if (!SplitGenericType(Type, Base, Args))
				{
					return Type;
				}
				std::ostringstream Result;
				Result << Base << '<';
				for (std::size_t Index = 0; Index < Args.size(); ++Index)
				{
					if (Index != 0)
					{
						Result << ',';
					}
					Result << SubstituteFunctionTypeArguments(Args[Index], Types);
				}
				Result << '>';
				return Result.str();
			}

			FResolvedCall ResolveCall(const FCallExpr& Call) const
			{
				std::vector<std::string> Symbols;
				const std::string CanonicalName = CanonicalSymbol(Call.Callee);
				const std::string Ordinary = ResolveInNamespace(CanonicalName, FunctionNames);
				if (FunctionNames.find(Ordinary) != FunctionNames.end())
				{
					Symbols.push_back(Ordinary);
				}
				else if (CanonicalName.find("::") == std::string::npos)
				{
					Symbols = ResolveUsingSymbols(CanonicalName, FunctionNames);
				}
				if (Symbols.empty())
				{
					return {ResolveFunctionSymbol(Call.Callee), nullptr};
				}

				FResolvedCall Best;
				int BestScore = -100000;
				bool bTie = false;
				for (const std::string& Symbol : Symbols)
				{
					const auto Found = FunctionDecls.find(Symbol);
					if (Found == FunctionDecls.end())
					{
						continue;
					}
					for (const FFunctionDecl* Function : Found->second)
					{
						if (!IsVisibleFromActiveModule(
						        Function->ModulePath, Function->bExported))
						{
							continue;
						}
						const std::size_t ArgumentCount = Call.GetArguments().size();
						const bool bVariadic = !Function->Parameters.empty() && Function->Parameters.back().bIsVariadic;
						if (ArgumentCount < RequiredParameterCount(*Function) || (!bVariadic && ArgumentCount > Function->Parameters.size()))
						{
							continue;
						}
						if (!Call.TypeArgs.empty() && Call.TypeArgs.size() != Function->TypeParams.size())
						{
							continue;
						}
						int Score = 0;
						bool bValid = true;
						for (std::size_t Index = 0; Index < ArgumentCount; ++Index)
						{
							const std::size_t ParameterIndex = bVariadic
							    ? std::min(Index, Function->Parameters.size() - 1)
							    : Index;
							const FFunctionParam& Parameter = Function->Parameters[ParameterIndex];
							const FExpr& RawArgument = *Call.GetArguments()[Index];
							const bool bExplicitRef = RawArgument.Kind == EExprKind::Ref;
							if (bExplicitRef && !Parameter.bIsRef)
							{
								bValid = false;
								break;
							}
							const FExpr& Operand = bExplicitRef
							    ? *static_cast<const FRefExpr&>(RawArgument).Operand
							    : RawArgument;
							bool bArgumentIsConst = false;
							if (Parameter.bIsRef)
							{
								bArgumentIsConst = IsKnownConstRefTarget(Operand);
								if (!Parameter.bIsConst && (bArgumentIsConst || (!bExplicitRef && !CanBindImplicitRefReceiver(Operand))))
								{
									bValid = false;
									break;
								}
							}
							const std::string ArgumentType = InferExprType(*Call.GetArguments()[Index]);
							const std::string& ParameterType = Parameter.TypeName;
							const int Match = FunctionParameterMatchScore(
							    *Function, ParameterType, ArgumentType);
							if (Match < 0)
							{
								bValid = false;
								break;
							}
							const int ModeBonus = bExplicitRef
							    ? (bArgumentIsConst == Parameter.bIsConst ? 2 : 1)
							    : (!Parameter.bIsRef ? 3 : (!Parameter.bIsConst ? 2 : 1));
							Score += Match * 4 + ModeBonus;
						}
						if (!bValid)
						{
							continue;
						}
						if (Score > BestScore)
						{
							Best = {Symbol, Function};
							BestScore = Score;
							bTie = false;
						}
						else if (Score == BestScore)
						{
							bTie = true;
						}
					}
				}
				if (bTie)
				{
					Best.Decl = nullptr;
				}
				return Best;
			}

			std::string InferFunctionReferenceType(const std::string& Name) const
			{
				const auto Found = FunctionDecls.find(ResolveFunctionSymbol(Name));
				if (Found == FunctionDecls.end()) return {};
				const auto Visible = [&](const FFunctionDecl* Function)
				{
					return Function && IsVisibleFromActiveModule(Function->ModulePath, Function->bExported);
				};
				const bool bHasLocal = std::any_of(Found->second.begin(), Found->second.end(),
				    [&](const FFunctionDecl* Function)
				{
					return Visible(Function) && Function->ModulePath == ActiveModulePath;
				});
				const FFunctionDecl* Selected = nullptr;
				for (const FFunctionDecl* Function : Found->second)
				{
					if (!Visible(Function) || (bHasLocal && Function->ModulePath != ActiveModulePath))
					{
						continue;
					}
					if (Selected || Function->bDeleted || !Function->Body || !Function->TypeParams.empty() || std::any_of(Function->Parameters.begin(), Function->Parameters.end(), [](const FFunctionParam& Parameter)
					{
						return Parameter.bIsVariadic;
					}))
					{
						return {};
					}
					Selected = Function;
				}
				if (!Selected) return {};
				std::vector<std::string> Parameters;
				for (const FFunctionParam& Parameter : Selected->Parameters)
				{
					std::string Type = ResolveAlias(Parameter.TypeName);
					if (Parameter.bIsRef)
					{
						Type = (Parameter.bIsConst ? "const ref " : "ref ") + Type;
					}
					Parameters.push_back(std::move(Type));
				}
				return Runtime::MakeFunctionTypeName(Parameters, ResolveAlias(Selected->ReturnType));
			}

			bool TryNamespaceValueName(const FMemberAccessExpr& Member,
			    const std::string& ObjectType, std::string& OutName) const
			{
				if (!Member.Object) return false;
				const FExpr* Root = Member.Object.get();
				while (Root->Kind == EExprKind::MemberAccess)
				{
					Root = static_cast<const FMemberAccessExpr&>(*Root).Object.get();
				}
				if (Root->Kind == EExprKind::Identifier)
				{
					const auto& Name = static_cast<const FIdentifierExpr&>(*Root).Name;
					if ((bActiveCallableHasThis && Name == "Super") || ResolveHostType(Name) || !ResolveUserTypeSymbol(Name).empty() || EnumTypeNames.count(ResolveInNamespace(Name, EnumTypeNames)))
					{
						return false;
					}
				}
				if (!ObjectType.empty())
				{
					// A function and a nested namespace may share a name. A bound
					// object or global value still keeps ordinary member precedence.
					if (!Runtime::IsFunctionTypeName(ObjectType) || Member.Object->Kind != EExprKind::MemberAccess)
					{
						return false;
					}
					std::string Prefix;
					if (!TryFlattenQualifiedName(*Member.Object, Prefix) || ResolveGlobal(Prefix)) return false;
					if (!InferExprType(*Root).empty()) return false;
				}
				if (!TryFlattenQualifiedName(Member, OutName)) return false;
				OutName = CanonicalSymbol(std::move(OutName));
				return true;
			}

			const FFunctionDecl* ResolveFunctionValue(
			    const std::string& Name,
			    const std::string& FunctionType) const
			{
				std::vector<std::string> ExpectedParams;
				std::string ExpectedReturn;
				if (!Runtime::ParseFunctionType(ResolveAlias(FunctionType),
				        ExpectedParams, ExpectedReturn))
				{
					return nullptr;
				}
				const std::string Symbol = ResolveFunctionSymbol(Name);
				const auto Found = FunctionDecls.find(Symbol);
				if (Found == FunctionDecls.end())
				{
					return nullptr;
				}
				const FFunctionDecl* Selected = nullptr;
				for (const FFunctionDecl* Function : Found->second)
				{
					if (!Function || Function->bDeleted || !Function->Body || !IsVisibleFromActiveModule(Function->ModulePath, Function->bExported) || Function->Parameters.size() != ExpectedParams.size() || std::any_of(Function->Parameters.begin(), Function->Parameters.end(), [](const FFunctionParam& Parameter)
					{
						return Parameter.bIsVariadic;
					}))
					{
						continue;
					}
					std::unordered_map<std::string, std::string> TypeArguments;
					bool bMatches = true;
					for (std::size_t Index = 0; Index < ExpectedParams.size(); ++Index)
					{
						const FFunctionParam& Parameter = Function->Parameters[Index];
						const bool bExpectedRef = Runtime::IsReferenceTypeName(ExpectedParams[Index]);
						if (Parameter.bIsRef != bExpectedRef || (bExpectedRef && Parameter.bIsConst != Runtime::IsConstReferenceTypeName(ExpectedParams[Index])))
						{
							bMatches = false;
							break;
						}
						const std::string Expected = std::string(
						    Runtime::StripReferenceTypeName(ExpectedParams[Index]));
						InferFunctionTypeArguments(*Function, Parameter.TypeName, Expected, TypeArguments);
						if (NormalizeType(SubstituteFunctionTypeArguments(Parameter.TypeName, TypeArguments)) != NormalizeType(Expected))
						{
							bMatches = false;
							break;
						}
					}
					if (!bMatches || NormalizeType(SubstituteFunctionTypeArguments(Function->ReturnType, TypeArguments)) != NormalizeType(ExpectedReturn))
					{
						continue;
					}
					if (Selected)
					{
						return nullptr;
					}
					Selected = Function;
				}
				return Selected;
			}

			FResolvedCall ResolveExtensionCall(const FMethodCallExpr& Call) const
			{
				std::vector<std::string> Symbols;
				const std::string CanonicalName = CanonicalSymbol(Call.Method);
				const std::string Ordinary = ResolveInNamespace(CanonicalName, FunctionNames);
				if (FunctionNames.find(Ordinary) != FunctionNames.end())
				{
					Symbols.push_back(Ordinary);
				}
				else if (CanonicalName.find("::") == std::string::npos)
				{
					Symbols = ResolveUsingSymbols(CanonicalName, FunctionNames);
				}
				if (Symbols.empty() || !Call.Object)
				{
					return {};
				}

				std::vector<std::string> ArgumentTypes = {InferExprType(*Call.Object)};
				for (const FExpr* Argument : Call.GetArguments())
				{
					ArgumentTypes.push_back(Argument ? InferExprType(*Argument) : std::string());
				}

				FResolvedCall Best;
				int BestScore = -100000;
				bool bTie = false;
				for (const std::string& Symbol : Symbols)
				{
					const auto Found = FunctionDecls.find(Symbol);
					if (Found == FunctionDecls.end())
					{
						continue;
					}
					for (const FFunctionDecl* Function : Found->second)
					{
						if (!IsVisibleFromActiveModule(
						        Function->ModulePath, Function->bExported))
						{
							continue;
						}
						const bool bVariadic = !Function->Parameters.empty() && Function->Parameters.back().bIsVariadic;
						if (ArgumentTypes.size() < RequiredParameterCount(*Function) || (!bVariadic && ArgumentTypes.size() > Function->Parameters.size()) || Function->Parameters.empty())
						{
							continue;
						}
						if (!Call.TypeArgs.empty() && Call.TypeArgs.size() != Function->TypeParams.size())
						{
							continue;
						}
						int Score = 0;
						bool bValid = true;
						for (std::size_t Index = 0; Index < ArgumentTypes.size(); ++Index)
						{
							const std::size_t ParameterIndex = bVariadic
							    ? std::min(Index, Function->Parameters.size() - 1)
							    : Index;
							const FFunctionParam& Parameter = Function->Parameters[ParameterIndex];
							const FExpr* RefTarget = nullptr;
							const bool bExplicitRef = Index > 0 && Call.GetArguments()[Index - 1]->Kind == EExprKind::Ref;
							if (Index == 0)
							{
								RefTarget = Call.Object.get();
							}
							else
							{
								const FExpr& RawArgument = *Call.GetArguments()[Index - 1];
								RefTarget = bExplicitRef
								    ? static_cast<const FRefExpr&>(RawArgument).Operand.get()
								    : &RawArgument;
							}
							if (Index == 0 && Parameter.bIsRef && !CanBindImplicitRefReceiver(*Call.Object))
							{
								bValid = false;
								break;
							}
							if (bExplicitRef && !Parameter.bIsRef)
							{
								bValid = false;
								break;
							}
							if (Parameter.bIsRef && RefTarget)
							{
								const bool bArgumentIsConst = IsKnownConstRefTarget(*RefTarget);
								if (!Parameter.bIsConst && (bArgumentIsConst || (Index > 0 && !bExplicitRef && !CanBindImplicitRefReceiver(*RefTarget))))
								{
									bValid = false;
									break;
								}
								Score += bArgumentIsConst == Parameter.bIsConst ? 2 : 1;
							}
							const int Match = FunctionParameterMatchScore(
							    *Function,
							    Parameter.TypeName,
							    ArgumentTypes[Index]);
							if (Match < 0)
							{
								bValid = false;
								break;
							}
							Score += Match;
						}
						if (bValid && Function->Parameters.front().bIsRef)
						{
							Score += 100;
						}
						if (!bValid)
						{
							continue;
						}
						if (Score > BestScore)
						{
							Best = {Symbol, Function};
							BestScore = Score;
							bTie = false;
						}
						else if (Score == BestScore)
						{
							bTie = true;
						}
					}
				}
				if (bTie)
				{
					Best.Decl = nullptr;
				}
				return Best;
			}

			std::unordered_map<std::string, std::string> ResolveFunctionTypeArguments(
			    const FResolvedCall& Resolved,
			    const std::vector<std::string>& ExplicitTypeArgs,
			    const std::vector<std::string>& ArgumentTypes) const
			{
				if (!Resolved.Decl)
				{
					return {};
				}
				std::unordered_map<std::string, std::string> Types;
				for (std::size_t Index = 0;
				    Index < Resolved.Decl->TypeParams.size() && Index < ExplicitTypeArgs.size();
				    ++Index)
				{
					Types.emplace(Resolved.Decl->TypeParams[Index], ExplicitTypeArgs[Index]);
				}
				const bool bVariadic = !Resolved.Decl->Parameters.empty() && Resolved.Decl->Parameters.back().bIsVariadic;
				for (std::size_t Index = 0; Index < ArgumentTypes.size() && !Resolved.Decl->Parameters.empty(); ++Index)
				{
					const std::size_t ParameterIndex = bVariadic
					    ? std::min(Index, Resolved.Decl->Parameters.size() - 1)
					    : Index;
					if (ParameterIndex >= Resolved.Decl->Parameters.size())
					{
						break;
					}
					InferFunctionTypeArguments(
					    *Resolved.Decl,
					    Resolved.Decl->Parameters[ParameterIndex].TypeName,
					    ArgumentTypes[Index],
					    Types);
				}
				return Types;
			}

			std::string ResolveFunctionReturnType(
			    const FResolvedCall& Resolved,
			    const std::vector<std::string>& ExplicitTypeArgs,
			    const std::vector<std::string>& ArgumentTypes) const
			{
				if (!Resolved.Decl)
				{
					return {};
				}
				return SubstituteFunctionTypeArguments(Resolved.Decl->ReturnType,
				    ResolveFunctionTypeArguments(Resolved, ExplicitTypeArgs, ArgumentTypes));
			}

			std::string ResolveCallReturnType(const FCallExpr& Call) const
			{
				const FResolvedCall Resolved = ResolveCall(Call);
				std::vector<std::string> ArgumentTypes;
				ArgumentTypes.reserve(Call.GetArguments().size());
				for (const FExpr* Argument : Call.GetArguments())
				{
					ArgumentTypes.push_back(Argument ? InferExprType(*Argument) : std::string());
				}
				return ResolveFunctionReturnType(Resolved, Call.TypeArgs, ArgumentTypes);
			}

			int HostParameterScore(
			    const ENativeType NativeType,
			    const std::string& HostName,
			    const std::string& ElementName,
			    const std::string& KeyName,
			    const std::string& ValueName,
			    const std::string& ArgumentType) const
			{
				if (ArgumentType.empty())
				{
					return 0;
				}
				const std::string Argument = NormalizeType(ArgumentType);
				const std::string Expected = NormalizeType(NativeScriptType(
				    NativeType, HostName, ElementName, KeyName, ValueName));
				if (Argument == Expected)
				{
					return 4;
				}
				if (NativeType == ENativeType::HostObject)
				{
					return CanonicalSymbol(Argument) == CanonicalSymbol(HostName) ? 4 : -1;
				}
				if (NativeType == ENativeType::Enum)
				{
					return CanonicalSymbol(Argument) == CanonicalSymbol(HostName) ? 4 : -1;
				}
				if (IsNumericType(Argument) && IsNumericType(Expected))
				{
					return 1;
				}
				return -1;
			}

			const FHostMemberDesc* ResolveHostMember(
			    const FHostTypeDesc& Owner,
			    const std::string_view Name,
			    const std::initializer_list<EHostMemberKind> Kinds,
			    const FExprArgumentView Arguments) const
			{
				const FHostMemberDesc* Best = nullptr;
				int BestScore = -1;
				bool bTie = false;
				for (const FHostMemberDesc& Member : Owner.Members)
				{
					if ((Member.Kind != EHostMemberKind::Constructor && Member.Name != Name) || std::find(Kinds.begin(), Kinds.end(), Member.Kind) == Kinds.end() || Member.ParamTypes.size() != Arguments.size())
					{
						continue;
					}
					int Score = 0;
					bool bMatches = true;
					for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
					{
						const std::uint8_t Flag = Index < Member.ParamFlags.size()
						    ? Member.ParamFlags[Index]
						    : 0;
						const bool bArgumentIsRef = Arguments[Index] && Arguments[Index]->Kind == EExprKind::Ref;
						const bool bParameterIsRef = NativeParamFlagIsRef(Flag);
						if (bArgumentIsRef && !bParameterIsRef)
						{
							bMatches = false;
							break;
						}
						const int Match = HostParameterScore(Member.ParamTypes[Index],
						    Index < Member.ParamHostTypeNames.size()
						        ? Member.ParamHostTypeNames[Index]
						        : std::string{},
						    Index < Member.ParamElementTypeNames.size()
						        ? Member.ParamElementTypeNames[Index]
						        : std::string{},
						    Index < Member.ParamKeyTypeNames.size()
						        ? Member.ParamKeyTypeNames[Index]
						        : std::string{},
						    Index < Member.ParamValueTypeNames.size()
						        ? Member.ParamValueTypeNames[Index]
						        : std::string{},
						    Arguments[Index] ? InferExprType(*Arguments[Index]) : std::string{});
						if (Match < 0)
						{
							bMatches = false;
							break;
						}
						Score += Match + (bArgumentIsRef == bParameterIsRef ? 2 : 0);
					}
					if (!bMatches)
					{
						continue;
					}
					if (Score > BestScore)
					{
						Best = &Member;
						BestScore = Score;
						bTie = false;
					}
					else if (Score == BestScore)
					{
						bTie = true;
					}
				}
				return bTie ? nullptr : Best;
			}

			std::string EmitHostMemberCall(
			    const FHostTypeDesc& Owner,
			    const FHostMemberDesc& Member,
			    const FExprArgumentView Arguments,
			    const FExpr* const Receiver = nullptr)
			{
				std::ostringstream Result;
				Result << HostMethodName(HostMemberIdentity(Owner, Member)) << '(';
				bool bComma = false;
				if (Receiver)
				{
					Result << EmitExpr(*Receiver);
					bComma = true;
				}
				for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
				{
					if (bComma)
					{
						Result << ", ";
					}
					bComma = true;
					const std::uint8_t Flag = Index < Member.ParamFlags.size()
					    ? Member.ParamFlags[Index]
					    : 0;
					Result << EmitHostArgument(*Arguments[Index], Flag, Arguments[Index]->Location);
				}
				Result << ')';
				return Result.str();
			}

			std::string InferExprType(const FExpr& Expr) const
			{
				switch (Expr.Kind)
				{
				case EExprKind::IntegerLiteral:
					{
						const auto& Literal = static_cast<const FIntegerLiteralExpr&>(Expr);
						return Literal.bIs64 ? (Literal.bUnsigned ? "uint64" : "int64")
						                     : (Literal.bUnsigned ? "unsigned int" : "int");
					}
				case EExprKind::CharacterLiteral:
					return "char";
				case EExprKind::FloatLiteral:
					return static_cast<const FFloatLiteralExpr&>(Expr).bFloat32 ? "float" : "double";
				case EExprKind::BooleanLiteral:
					return "bool";
				case EExprKind::NullptrLiteral:
					return "nullptr";
				case EExprKind::This:
					return ActiveTypeName;
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
						if (const auto Found = LocalTypes.find(Name); Found != LocalTypes.end())
						{
							return ResolveAlias(Found->second);
						}
						if (!ActiveTypeName.empty())
						{
							const FResolvedUserField Field = ResolveUserField(ActiveTypeName, Name);
							if (Field.Decl)
							{
								return SubstituteUserTypeArguments(
								    Field.OwnerType, Field.Decl->TypeName);
							}
						}
						if (const FVarDeclStmt* Global = ResolveGlobal(Name))
						{
							if (const auto Found = GlobalTypes.find(Global); Found != GlobalTypes.end())
							{
								return ResolveAlias(Found->second);
							}
						}
						if (const std::string EnumType = ResolveEnumMemberType(Name); !EnumType.empty())
						{
							return EnumType;
						}
						if (const std::string UserType = ResolveUserTypeSymbol(Name); !UserType.empty())
						{
							return UserType;
						}
						return InferFunctionReferenceType(Name);
					}
				case EExprKind::ArrayInit:
					return ResolveAlias(static_cast<const FArrayInitExpr&>(Expr).TypeName);
				case EExprKind::MapInit:
					return ResolveAlias(static_cast<const FMapInitExpr&>(Expr).TypeName);
				case EExprKind::StringLiteral:
					return "string";
				case EExprKind::WStringLiteral:
					return "wstring";
				case EExprKind::Call:
					{
						const auto& Call = static_cast<const FCallExpr&>(Expr);
						if (Call.Callee == "__std_bind_method" && IsMethodBindingFactoryCall(Call))
						{
							return Call.TypeArgs[0];
						}
						if (IsMethodBindingFactoryCall(Call) && Call.Callee != "__std_bind_method")
						{
							return "attribute<" + Call.TypeArgs[0] + ">";
						}

						std::string ConstructedType = Call.Callee;
						if (!Call.TypeArgs.empty() && ConstructedType.find('<') == std::string::npos)
						{
							ConstructedType += '<';
							for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
							{
								if (Index != 0)
								{
									ConstructedType += ',';
								}
								ConstructedType += Call.TypeArgs[Index];
							}
							ConstructedType += '>';
						}
						std::string HandlePayload;
						if (IsBuiltinHandleType(ConstructedType, HandlePayload)) return ConstructedType;
						if (Call.Callee == "handle" && Call.GetArguments().size() == 1 && !HasNonGenericHandleType() && IsBuiltinHandleType("handle<int>", HandlePayload))
						{
							return "handle<" + InferExprType(*Call.GetArguments().front()) + ">";
						}
						if (!ResolveUserTypeSymbol(ConstructedType).empty()) return ConstructedType;
						std::string CallableType;
						if (Call.CalleeExpr)
						{
							CallableType = InferExprType(*Call.CalleeExpr);
						}
						else if (const auto Local = LocalTypes.find(Call.Callee); Local != LocalTypes.end())
						{
							CallableType = Local->second;
						}
						else if (const FResolvedUserField Field = ResolveUserField(
						             ActiveTypeName, Call.Callee);
						    Field.Decl)
						{
							CallableType = SubstituteUserTypeArguments(
							    Field.OwnerType, Field.Decl->TypeName);
						}
						else if (const FVarDeclStmt* Global = ResolveGlobal(Call.Callee))
						{
							if (const auto Found = GlobalTypes.find(Global); Found != GlobalTypes.end())
							{
								CallableType = Found->second;
							}
						}
						std::vector<std::string> CallableParams;
						std::string CallableReturn;
						if (Runtime::ParseFunctionType(ResolveAlias(CallableType),
						        CallableParams, CallableReturn))
						{
							return CallableReturn;
						}
						if (Call.Callee == "to_string" || Call.Callee == "format" || Call.Callee == "__format" || Call.Callee == "formatf" || Call.Callee == "__format_printf")
						{
							return "string";
						}
						if (Call.Callee == "range")
						{
							return "array<int>";
						}
						if (Call.Callee == "to_wstring")
						{
							return "wstring";
						}
						if (Call.Callee == "to_int")
						{
							return "int";
						}
						if (Call.Callee == "cast" && Call.TypeArgs.size() == 1 && Call.GetArguments().size() == 1 &&
						    Call.GetArguments()[0]->Kind == EExprKind::IntegerLiteral)
						{
							return Call.TypeArgs[0];
						}
						if (Call.Callee == "__char_code")
						{
							return "int";
						}
						if (Call.Callee == "__substr")
						{
							return "string";
						}
						if (Call.Callee == "to_unsigned")
						{
							return "unsigned int";
						}
						if (Call.Callee == "len" || Call.Callee == "__array_prepare_sort" || Call.Callee == "__find" || Call.Callee == "to_int64")
						{
							return "int64";
						}
						if (Call.Callee == "to_uint64")
						{
							return "uint64";
						}
						if (Call.Callee == "to_float")
						{
							return "float";
						}
						if (Call.Callee == "to_double" || (Call.bStandardLibraryQualified && (Call.Callee == "now" || Call.Callee == "steady_now")))
						{
							return "double";
						}
						if (Call.Callee == "__sqrt" || Call.Callee == "__sin" || Call.Callee == "__cos" || Call.Callee == "__tan" || Call.Callee == "__floor" || Call.Callee == "__ceil" || Call.Callee == "__round" || Call.Callee == "__trunc" || Call.Callee == "__pow" || Call.Callee == "__exp" || Call.Callee == "__log" || Call.Callee == "__log2" || Call.Callee == "__asin" || Call.Callee == "__acos" || Call.Callee == "__atan2")
						{
							return "double";
						}
						if (Call.Callee == "__isfinite" || Call.Callee == "__isnan")
						{
							return "bool";
						}
						if (Call.Callee == "__to_int8")
						{
							return "char";
						}
						if (Call.Callee == "__to_uint8")
						{
							return "unsigned char";
						}
						if (Call.Callee == "__to_int16")
						{
							return "short";
						}
						if (Call.Callee == "__to_uint16")
						{
							return "unsigned short";
						}
						if (Call.Callee == "abs" && Call.GetArguments().size() == 1)
						{
							return NormalizeType(InferExprType(*Call.GetArguments().front()));
						}
						if (!ActiveTypeName.empty())
						{
							const FResolvedUserMethod Method = ResolveUserMethod(
							    ActiveTypeName, Call.Callee, Call.GetArguments());
							if (Method.Decl)
							{
								return SubstituteUserTypeArguments(
								    Method.OwnerType, Method.Decl->ReturnType);
							}
						}
						if ((Call.Callee == "min" || Call.Callee == "max") && Call.GetArguments().size() == 2)
						{
							const std::string Left = NormalizeType(InferExprType(*Call.GetArguments()[0]));
							const std::string Right = NormalizeType(InferExprType(*Call.GetArguments()[1]));
							if (Left == "double" || Right == "double")
							{
								return "double";
							}
							if (Left == "float" || Right == "float")
							{
								return "float";
							}
							if (IsUnsignedIntegerType(Left) && IsUnsignedIntegerType(Right))
							{
								return Left == "uint64" || Right == "uint64" ? "uint64" : "unsigned int";
							}
							if (IsSignedIntegerType(Left) && IsSignedIntegerType(Right))
							{
								return Left == "int64" || Right == "int64" ? "int64" : "int";
							}
						}
						if (HostBindings)
						{
							if (const FHostFunctionDesc* Function = HostBindings->FindFunction(Call.Callee))
							{
								return HostReturnScriptType(*Function);
							}
							if (const FHostTypeDesc* Type = ResolveHostType(Call.Callee))
							{
								if (ResolveHostMember(*Type, Type->Name,
								        {EHostMemberKind::Constructor}, Call.GetArguments()))
								{
									return Type->Name;
								}
							}
						}
						if (const std::string ReturnType = ResolveCallReturnType(Call); !ReturnType.empty())
						{
							return ReturnType;
						}
						if (Call.Callee.find('<') != std::string::npos)
						{
							return ResolveAlias(Call.Callee);
						}
						return {};
					}
				case EExprKind::MethodCall:
					{
						const auto& Method = static_cast<const FMethodCallExpr&>(Expr);
						if (!Method.Object)
						{
							return {};
						}
						std::string AttrBase;
						std::vector<std::string> AttrArgs;
						if (SplitGenericType(InferExprType(*Method.Object), AttrBase, AttrArgs) &&
						    AttrArgs.size() == 1)
						{
							if (((AttrBase == "attribute" && HasStandardAttribute()) &&
							        (Method.Method == "is_set" || Method.Method == "is_bound" ||
							            Method.Method == "has_same_configuration")) ||
							    (AttrBase == "optional" && Method.Method == "has_value"))
							{
								return "bool";
							}

							if (((AttrBase == "attribute" && HasStandardAttribute()) &&
							        (Method.Method == "get" || Method.Method == "get_or")) ||
							    (AttrBase == "optional" &&
							        (Method.Method == "get" || Method.Method == "value_or")))
							{
								return AttrArgs[0];
							}

							if ((AttrBase == "attribute" && HasStandardAttribute()) &&
							    Method.Method == "try_get")
							{
								return Method.GetArguments().empty() ? "optional<" + AttrArgs[0] + ">" : "bool";
							}
						}
						const std::string UserOwnerType = InferExprType(*Method.Object);
						const FResolvedUserMethod UserMethod =
						    ResolveUserMethod(UserOwnerType, Method.Method, Method.GetArguments());
						if (UserMethod.Decl)
						{
							return SubstituteUserTypeArguments(
							    UserMethod.OwnerType, UserMethod.Decl->ReturnType);
						}
						if (HostBindings)
						{
							std::string OwnerName;
							if (TryFlattenQualifiedName(*Method.Object, OwnerName))
							{
								if (const FHostTypeDesc* Owner = ResolveHostType(OwnerName))
								{
									if (const FHostMemberDesc* Member = ResolveHostMember(*Owner,
									        Method.Method, {EHostMemberKind::StaticMethod},
									        Method.GetArguments()))
									{
										return HostReturnScriptType(*Owner, *Member);
									}
								}
							}
							if (const FHostTypeDesc* Owner = ResolveHostType(InferExprType(*Method.Object)))
							{
								if (const FHostMemberDesc* Member = ResolveHostMember(*Owner,
								        Method.Method, {EHostMemberKind::Method}, Method.GetArguments()))
								{
									return HostReturnScriptType(*Owner, *Member);
								}
							}
						}
						std::string Base;
						std::vector<std::string> Args;
						const bool bContainer = SplitGenericType(
						    InferExprType(*Method.Object), Base, Args);
						const bool bArray = bContainer && Base == "array";
						const bool bMap = bContainer && (Base == "map" || Base == "ordered_map" || Base == "multimap" || Base == "ordered_multimap");
						const bool bMultiMap = bContainer && (Base == "multimap" || Base == "ordered_multimap");
						const bool bSet = bContainer && (Base == "set" || Base == "multiset" || Base == "ordered_multiset");
						const bool bQueue = bContainer && Base == "queue";
						const bool bPriorityQueue = bContainer && Base == "priority_queue";
						const bool bStack = bContainer && Base == "stack";
						const bool bDeque = bContainer && Base == "deque";
						const bool bSupportedContainer = bArray || bMap || bSet || bQueue || bPriorityQueue || bStack || bDeque;
						if (bSupportedContainer && (Method.Method == "size" || Method.Method == "len"))
						{
							return "int64";
						}
						if (bContainer && Method.Method == "keys" && (Base == "map" || Base == "ordered_map" || Base == "multimap" || Base == "ordered_multimap") && Args.size() == 2)
						{
							return "array<" + Args[0] + ">";
						}
						if (bContainer && Method.Method == "values")
						{
							if ((Base == "map" || Base == "ordered_map") && Args.size() == 2)
							{
								return "array<" + Args[1] + ">";
							}
							if (bMultiMap && Args.size() == 2)
							{
								return "array<array<" + Args[1] + ">>";
							}
							if (Args.size() == 1)
							{
								return "array<" + Args[0] + ">";
							}
						}
						if (bContainer && Method.Method == "entries" && (Base == "map" || Base == "ordered_map") && Args.size() == 2)
						{
							return "array<pair<" + Args[0] + "," + Args[1] + ">>";
						}
						if (bContainer && Method.Method == "entries" && bMultiMap && Args.size() == 2)
						{
							return "array<pair<" + Args[0] + ",array<" + Args[1] + ">>>";
						}
						if (bArray && Method.Method == "capacity")
						{
							return "int64";
						}
						if ((Base == "multiset" || Base == "ordered_multiset") && Method.Method == "count")
						{
							return "int64";
						}
						if ((bArray || bMap || bSet) && Method.Method == "remove")
						{
							return "bool";
						}
						if ((bMap || bSet) && Method.Method == "has")
						{
							return "bool";
						}
						if ((bArray && (Method.Method == "push" || Method.Method == "remove_at")) || ((bMap || bSet) && Method.Method == "add") || ((bQueue || bPriorityQueue || bStack) && Method.Method == "push") || (bDeque && (Method.Method == "push_back" || Method.Method == "push_front")) || (bSupportedContainer && Method.Method == "clear") || ((bArray || bMap || bSet) && Method.Method == "reserve"))
						{
							return InferExprType(*Method.Object);
						}
						if (((bQueue && (Method.Method == "pop" || Method.Method == "front")) || (bPriorityQueue && (Method.Method == "pop" || Method.Method == "top")) || (bStack && (Method.Method == "pop" || Method.Method == "top")) || (bDeque && (Method.Method == "front" || Method.Method == "back" || Method.Method == "pop_back" || Method.Method == "pop_front"))) && Args.size() == 1)
						{
							return Args[0];
						}
						const FResolvedCall Resolved = ResolveExtensionCall(Method);
						std::vector<std::string> ArgumentTypes = {InferExprType(*Method.Object)};
						for (const FExpr* Argument : Method.GetArguments())
						{
							ArgumentTypes.push_back(Argument ? InferExprType(*Argument) : std::string());
						}
						return ResolveFunctionReturnType(Resolved, Method.TypeArgs, ArgumentTypes);
					}
				case EExprKind::IndexAccess:
					{
						const auto& Index = static_cast<const FIndexAccessExpr&>(Expr);
						std::string Base;
						std::vector<std::string> Args;
						if (!SplitGenericType(InferExprType(*Index.Object), Base, Args))
						{
							return {};
						}
						if ((Base == "map" || Base == "ordered_map") && Args.size() == 2)
						{
							return Args[1];
						}
						if ((Base == "multimap" || Base == "ordered_multimap") && Args.size() == 2)
						{
							return "array<" + Args[1] + ">";
						}
						if (Args.size() == 1)
						{
							return Args[0];
						}
						return {};
					}
				case EExprKind::MemberAccess:
					{
						const auto& Member = static_cast<const FMemberAccessExpr&>(Expr);
						const std::string ObjectType = InferExprType(*Member.Object);
						std::string HandlePayload;
						if (Member.Member == "value" && IsBuiltinHandleType(ObjectType, HandlePayload))
						{
							return HandlePayload;
						}
						const FResolvedUserField UserField = ResolveUserField(
						    ObjectType, Member.Member);
						if (UserField.Decl)
						{
							return SubstituteUserTypeArguments(
							    UserField.OwnerType, UserField.Decl->TypeName);
						}
						std::string Qualified;
						if (TryFlattenQualifiedName(Expr, Qualified))
						{
							std::string NamespaceName;
							if (TryNamespaceValueName(Member, ObjectType, NamespaceName))
							{
								if (const FVarDeclStmt* Global = ResolveGlobal(NamespaceName))
								{
									if (const auto Found = GlobalTypes.find(Global); Found != GlobalTypes.end())
									{
										return ResolveAlias(Found->second);
									}
								}
								if (const auto FunctionType = InferFunctionReferenceType(NamespaceName); !FunctionType.empty())
								{
									return FunctionType;
								}
							}
							if (const std::string EnumType = ResolveEnumMemberType(Qualified);
							    !EnumType.empty())
							{
								return EnumType;
							}
							const std::size_t Separator = CanonicalSymbol(Qualified).rfind("::");
							if (HostBindings && Separator != std::string::npos)
							{
								const std::string Canonical = CanonicalSymbol(Qualified);
								if (const FHostTypeDesc* Owner = ResolveHostType(Canonical.substr(0, Separator)))
								{
									const std::string Name = Canonical.substr(Separator + 2);
									for (const FHostMemberDesc& Candidate : Owner->Members)
									{
										if (Candidate.Name == Name && (Candidate.Kind == EHostMemberKind::StaticConstant || Candidate.Kind == EHostMemberKind::EnumMember))
										{
											return Candidate.Kind == EHostMemberKind::EnumMember
											    ? Owner->Name
											    : HostReturnScriptType(*Owner, Candidate);
										}
									}
								}
							}
						}
						if (HostBindings)
						{
							if (const FHostTypeDesc* Owner = ResolveHostType(ObjectType))
							{
								for (const FHostMemberDesc& Candidate : Owner->Members)
								{
									if (Candidate.Name == Member.Member && (Candidate.Kind == EHostMemberKind::PropertyGetter || Candidate.Kind == EHostMemberKind::Field) && Candidate.ParamTypes.empty())
									{
										return HostReturnScriptType(*Owner, Candidate);
									}
								}
							}
						}
						std::string Base;
						std::vector<std::string> Args;
						if (SplitGenericType(ObjectType, Base, Args) && Base == "pair" && !HasUserPairTemplate() && Args.size() == 2)
						{
							if (Member.Member == "first")
							{
								return Args[0];
							}
							if (Member.Member == "second")
							{
								return Args[1];
							}
						}
						return {};
					}
				case EExprKind::Unary:
					{
						const auto& Unary = static_cast<const FUnaryExpr&>(Expr);
						if (Unary.Op == EUnaryOp::Not)
						{
							return "bool";
						}
						const std::string Operand = NormalizeType(InferExprType(*Unary.Operand));
						if (Operand == "float" || Operand == "double")
						{
							return Operand;
						}
						if (IsUnsignedIntegerType(Operand))
						{
							return Operand == "uint64" ? "uint64" : "unsigned int";
						}
						if (IsSignedIntegerType(Operand))
						{
							return Operand == "int64" ? "int64" : "int";
						}
						return {};
					}
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expr);
						if (Binary.Op == EBinaryOp::LogicalAnd || Binary.Op == EBinaryOp::LogicalOr || Binary.Op == EBinaryOp::Equal || Binary.Op == EBinaryOp::NotEqual || Binary.Op == EBinaryOp::Less || Binary.Op == EBinaryOp::LessEqual || Binary.Op == EBinaryOp::Greater || Binary.Op == EBinaryOp::GreaterEqual || Binary.Op == EBinaryOp::In)
						{
							return "bool";
						}
						const std::string Left = NormalizeType(InferExprType(*Binary.Left));
						const std::string Right = NormalizeType(InferExprType(*Binary.Right));
						if (Binary.Op == EBinaryOp::Add && (Left == "string" || Right == "string"))
						{
							return "string";
						}
						if (Binary.Op == EBinaryOp::Add && Left == "wstring" && Right == "wstring")
						{
							return "wstring";
						}
						if (Binary.Op == EBinaryOp::ShiftLeft || Binary.Op == EBinaryOp::ShiftRight)
						{
							return Left == "uint64" ? "uint64" : Left == "int64" ? "int64"
							    : IsUnsignedIntegerType(Left)                    ? "unsigned int"
							                                                     : "int";
						}
						if (Left == "double" || Right == "double")
						{
							return "double";
						}
						if (Left == "float" || Right == "float")
						{
							return "float";
						}
						if (IsUnsignedIntegerType(Left) && IsUnsignedIntegerType(Right))
						{
							return Left == "uint64" || Right == "uint64" ? "uint64" : "unsigned int";
						}
						if (IsSignedIntegerType(Left) && IsSignedIntegerType(Right))
						{
							return Left == "int64" || Right == "int64" ? "int64" : "int";
						}
						return {};
					}
				case EExprKind::Assign:
					return InferExprType(*static_cast<const FAssignExpr&>(Expr).Target);
				case EExprKind::Conditional:
					{
						const auto& Conditional = static_cast<const FConditionalExpr&>(Expr);
						const std::string Then = InferExprType(*Conditional.ThenExpr);
						const std::string Else = InferExprType(*Conditional.ElseExpr);
						return !Then.empty() ? Then : Else;
					}
				case EExprKind::Ref:
					return InferExprType(*static_cast<const FRefExpr&>(Expr).Operand);
				case EExprKind::Lambda:
					{
						const auto& Lambda = static_cast<const FLambdaExpr&>(Expr);
						std::vector<std::string> Params;
						Params.reserve(Lambda.Parameters.size());
						for (const FFunctionParam& Parameter : Lambda.Parameters)
						{
							if (Parameter.TypeName.empty())
							{
								return {};
							}
							std::string Type = ResolveAlias(Parameter.TypeName);
							if (Parameter.bIsRef)
							{
								Type = Parameter.bIsConst ? "const ref " + Type : "ref " + Type;
							}
							Params.push_back(std::move(Type));
						}
						if (Lambda.ReturnType.empty())
						{
							return {};
						}
						return Runtime::MakeFunctionTypeName(Params, ResolveAlias(Lambda.ReturnType));
					}
				default:
					return {};
				}
			}

