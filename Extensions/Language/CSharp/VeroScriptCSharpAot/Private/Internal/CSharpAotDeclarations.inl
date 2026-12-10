// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			void EmitEnums()
			{
				Out << "\tprivate static string VsEnumText(Enum value)\n\t{\n";
				for (std::size_t EnumIndex = 0; EnumIndex < Program->Enums.size(); ++EnumIndex)
				{
					const FEnumDecl& Enum = Program->Enums[EnumIndex];
					if (!ShouldEmit(Enum.ModulePath))
					{
						continue;
					}
					const std::string Underlying = ResolveAlias(Enum.UnderlyingTypeName);
					const bool bUnsigned = Underlying == "uint8" || Underlying == "unsigned char" || Underlying == "uint16" || Underlying == "unsigned short" || Underlying == "uint32" || Underlying == "unsigned int" || Underlying == "uint64" || Underlying == "unsigned long";
					Out << "\t\tif (value is " << SymbolIdentifier(Enum.Name) << " typed"
					    << EnumIndex << ") return \""
					    << EscapeCSharpString(Enum.Name) << "(\" + Convert.To"
					    << (bUnsigned ? "UInt64" : "Int64")
					    << "(typed" << EnumIndex
					    << ", CultureInfo.InvariantCulture).ToString(CultureInfo.InvariantCulture) + \")\";\n";
				}
				Out << "\t\treturn value.GetType().Name + \"(\" + Convert.ToInt64(value, "
				    << "CultureInfo.InvariantCulture).ToString(CultureInfo.InvariantCulture) + \")\";\n"
				    << "\t}\n\n";
				for (const FEnumDecl& Enum : Program->Enums)
				{
					if (!ShouldEmit(Enum.ModulePath))
					{
						continue;
					}
					EmitLine(Enum.Location);
					Out << "\tprivate enum " << SymbolIdentifier(Enum.Name) << " : "
					    << MapType(Enum.UnderlyingTypeName) << "\n\t{\n";
					for (std::size_t Index = 0; Index < Enum.Members.size(); ++Index)
					{
						Out << "\t\t" << Identifier(Enum.Members[Index].Name) << " = "
						    << Enum.Members[Index].Value;
						if (Index + 1 != Enum.Members.size())
						{
							Out << ',';
						}
						Out << "\n";
					}
					Out << "\t}\n\n";
				}
			}

			void EmitCustomFunctionDelegates()
			{
				for (std::size_t TypeIndex = 0; TypeIndex < CustomFunctionTypes.size(); ++TypeIndex)
				{
					// MapType may discover a nested custom delegate and grow the vector,
					// so retain a value copy rather than a reference into its storage.
					const FCustomFunctionType Custom = CustomFunctionTypes[TypeIndex];
					const auto SavedTypeParameters = ActiveTypeParameters;
					const auto SavedTypeParameterEmissionNames =
					    ActiveTypeParameterEmissionNames;
					ActiveTypeParameters.clear();
					ActiveTypeParameterEmissionNames.clear();
					for (std::size_t Index = 0; Index < Custom.TypeParameters.size(); ++Index)
					{
						ActiveTypeParameters.insert(Custom.TypeParameters[Index]);
						ActiveTypeParameterEmissionNames.emplace(
						    Custom.TypeParameters[Index], "__VsType" + std::to_string(Index));
					}
					std::vector<std::string> Params;
					std::string ReturnType;
					if (!Runtime::ParseFunctionType(Custom.FunctionType, Params, ReturnType))
					{
						Fail("invalid function type while emitting a C# delegate");
						return;
					}
					Out << "\tprivate delegate ";
					if (Runtime::IsReferenceTypeName(ReturnType))
					{
						Out << (Runtime::IsConstReferenceTypeName(ReturnType)
						        ? "ref readonly "
						        : "ref ");
					}
					Out << MapType(ReturnType) << ' ' << Custom.EmittedName;
					if (!Custom.TypeParameters.empty())
					{
						Out << '<';
						for (std::size_t Index = 0; Index < Custom.TypeParameters.size(); ++Index)
						{
							if (Index != 0)
							{
								Out << ", ";
							}
							Out << "__VsType" << Index;
						}
						Out << '>';
					}
					Out << '(';
					for (std::size_t Index = 0; Index < Params.size(); ++Index)
					{
						if (Index != 0)
						{
							Out << ", ";
						}
						if (Runtime::IsReferenceTypeName(Params[Index]))
						{
							Out << (Runtime::IsConstReferenceTypeName(Params[Index]) ? "in " : "ref ");
						}
						Out << MapType(std::string(Runtime::StripReferenceTypeName(Params[Index])))
						    << " __arg" << Index;
					}
					Out << ");\n";
					ActiveTypeParameters = SavedTypeParameters;
					ActiveTypeParameterEmissionNames = SavedTypeParameterEmissionNames;
				}
				if (!CustomFunctionTypes.empty())
				{
					Out << '\n';
				}
			}

			static const char* AccessName(const EMemberAccess Access)
			{
				switch (Access)
				{
				case EMemberAccess::Public:
					return "public";
				case EMemberAccess::Protected:
					return "protected";
				case EMemberAccess::Private:
					return "private";
				default:
					{
						break;
					}
				}
				return "private";
			}

			std::string UserMethodSignature(
			    const FMethodDecl& Method,
			    const std::string& OwnerType) const
			{
				std::ostringstream Signature;
				Signature << Method.Name << '#' << Method.Parameters.size()
				          << (Method.bIsConst ? "#const" : "#mutable");
				for (const FFunctionParam& Parameter : Method.Parameters)
				{
					Signature << '#' << NormalizeType(SubstituteUserTypeArguments(OwnerType, Parameter.TypeName));
					if (Parameter.bIsRef)
					{
						Signature << (Parameter.bIsConst ? "#in" : "#ref");
					}
					else
					{
						Signature << "#value";
					}
				}
				return Signature.str();
			}

			void CollectAbstractUserMethods(
			    const std::string& OwnerType,
			    std::unordered_set<std::string>& OutMethods) const
			{
				const std::string Owner = ResolveUserTypeSymbol(OwnerType);
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					if (CanonicalSymbol(Class.Name) != Owner)
					{
						continue;
					}
					if (!Class.BaseTypeNames.empty())
					{
						CollectAbstractUserMethods(SubstituteUserTypeArguments(
						                               OwnerType, Class.BaseTypeNames.front()),
						    OutMethods);
					}
					for (const FMethodDecl& Method : Class.Methods)
					{
						if (Method.bDeleted || Method.bIsStatic)
						{
							continue;
						}
						const std::string Signature = UserMethodSignature(Method, OwnerType);
						if (Method.bPureVirtual)
						{
							OutMethods.insert(Signature);
						}
						else
						{
							OutMethods.erase(Signature);
						}
					}
					return;
				}
			}

			bool IsAbstractUserClass(const std::string& OwnerType) const
			{
				std::unordered_set<std::string> Methods;
				CollectAbstractUserMethods(OwnerType, Methods);
				return !Methods.empty();
			}

			void BeginUserCallable(
			    const std::vector<FFieldDecl>& Fields,
			    const std::vector<FFunctionParam>& Parameters,
			    const std::string& ReturnType,
			    const bool bHasThis)
			{
				ActiveReturnType = ReturnType;
				bActiveCallableHasThis = bHasThis;
				LocalTypes.clear();
				LocalEmissionNames.clear();
				LocalVariableNames.clear();
				LocalConstNames.clear();
				LocalRefNames.clear();
				UsedLocalEmissionNames.clear();
				NextLocalEmissionId = 0;
				ActiveThisEmission.clear();
				ReserveActiveTypeParameterNamesForCallable();
				for (const FFieldDecl& Field : Fields)
				{
					const std::string Type = ResolveAlias(Field.TypeName);
					LocalTypes[Field.Name] = Type;
					LocalEmissionNames[Field.Name] = EmittedUserFieldName(Field);
					if (Field.bIsConst)
					{
						LocalConstNames.insert(Field.Name);
					}
				}
				for (const FFunctionParam& Parameter : Parameters)
				{
					BindLocal(Parameter.Name, Parameter.bIsVariadic ? "array<" + ResolveAlias(Parameter.TypeName) + ">" : ResolveAlias(Parameter.TypeName),
					    AllocateSourceLocalName(Parameter.Name, false),
					    Parameter.bIsConst, Parameter.bIsRef);
				}
			}

			void EndUserCallable()
			{
				LocalTypes.clear();
				LocalEmissionNames.clear();
				LocalVariableNames.clear();
				LocalConstNames.clear();
				LocalRefNames.clear();
				UsedLocalEmissionNames.clear();
				ActiveReturnType.clear();
				bActiveCallableHasThis = false;
				ActiveThisEmission.clear();
			}

			void EmitUserParameters(const std::vector<FFunctionParam>& Parameters)
			{
				for (std::size_t Index = 0; Index < Parameters.size(); ++Index)
				{
					if (Index != 0)
					{
						Out << ", ";
					}
					const FFunctionParam& Parameter = Parameters[Index];
					if (Parameter.bIsVariadic)
					{
						Out << "params ";
					}
					else if (Parameter.bIsRef)
					{
						Out << (Parameter.bIsConst ? "in " : "ref ");
					}
					Out << MapType(Parameter.TypeName);
					if (Parameter.bIsVariadic)
					{
						Out << "[]";
					}
					Out << ' ' << EmittedLocalName(Parameter.Name);
				}
			}

			template <typename TDecl>
			void EmitUserMethod(const TDecl& Decl, const FMethodDecl& Method)
			{
				if (Method.bDeleted)
				{
					return;
				}
				const auto SavedModule = ActiveModulePath;
				const auto SavedNamespace = ActiveNamespace;
				BeginUserCallable(Decl.Fields, Method.Parameters, Method.ReturnType,
				    !Method.bIsStatic);
				EmitLine(Method.Location);
				const bool bVirtualDispatch = Method.bVirtual || Method.bOverride || Method.bPureVirtual;
				// C# requires one invariant accessibility across an override chain, while
				// VeroScript follows C++ and permits access to change per override. User
				// types are private implementation details of the generated program, so
				// public dispatch preserves calls while the checked source enforces access.
				Out << "\t\t" << (bVirtualDispatch ? "public" : AccessName(Method.Access)) << ' ';
				if (Method.bIsStatic)
				{
					Out << "static ";
				}
				if (Method.bPureVirtual)
				{
					Out << "abstract ";
				}
				else if (Method.bOverride)
				{
					Out << (Method.bFinal ? "sealed override " : "override ");
				}
				else if (Method.bVirtual && (!std::is_same_v<TDecl, FClassDecl> || !Decl.bFinal))
				{
					Out << "virtual ";
				}
				if (IsReferenceTypeSpelling(Method.ReturnType))
				{
					Out << (Runtime::IsConstReferenceTypeName(Method.ReturnType)
					        ? "ref readonly "
					        : "ref ");
				}
				Out << MapType(Method.ReturnType) << ' ' << EmittedUserMethodName(Method) << '(';
				EmitUserParameters(Method.Parameters);
				Out << ')';
				if (Method.bPureVirtual)
				{
					Out << ";\n";
				}
				else if (Method.Body)
				{
					Out << '\n';
					if (!Method.Body->DefinitionModulePath.empty())
					{
						ActiveModulePath = Method.Body->DefinitionModulePath;
						ActiveNamespace = Method.Body->DefinitionNamespace;
					}
					EmitBlock(*Method.Body, 2);
				}
				else
				{
					Fail("method body is unavailable", Method.Location);
				}
				Out << "#line default\n\n";
				EndUserCallable();
				ActiveModulePath = SavedModule;
				ActiveNamespace = SavedNamespace;
			}

			template <typename TDecl>
			void EmitUserConstructor(const TDecl& Decl, const FConstructorDecl& Constructor)
			{
				if (Constructor.bDeleted)
				{
					return;
				}
				BeginUserCallable(Decl.Fields, Constructor.Parameters, "void", true);
				EmitLine(Constructor.Location);
				Out << "\t\tpublic " << SymbolIdentifier(Decl.Name) << '(';
				EmitUserParameters(Constructor.Parameters);
				Out << ')';
				if (!Constructor.BaseInits.empty())
				{
					const FBaseCtorInit& Base = Constructor.BaseInits.front();
					const std::string BaseType = SubstituteUserTypeArguments(
					    Decl.Name, Base.BaseName);
					const FExprArgumentView BaseArguments(nullptr, &Base.Args);
					const FResolvedUserConstructor Resolved = ResolveUserConstructor(
					    BaseType, BaseArguments);
					Out << " : base(";
					if (Resolved.Decl)
					{
						Out << EmitUserCallArguments(BaseArguments, Resolved.Decl->Parameters,
						    Resolved.OwnerType, Constructor.Location);
					}
					else
					{
						Out << EmitArguments(BaseArguments);
					}
					Out << ')';
				}
				else if constexpr (std::is_same_v<TDecl, FClassDecl>)
				{
					if (!Decl.BaseTypeNames.empty())
					{
						const std::string BaseType = SubstituteUserTypeArguments(
						    Decl.Name, Decl.BaseTypeNames.front());
						const FResolvedUserConstructor Resolved = ResolveUserConstructor(
						    BaseType, FExprArgumentView{});
						if (Resolved.Decl && !Resolved.Decl->Parameters.empty())
						{
							Out << " : base(" << EmitUserCallArguments(FExprArgumentView{}, Resolved.Decl->Parameters, Resolved.OwnerType, Constructor.Location) << ')';
						}
					}
				}
				if (Constructor.bDefaulted)
				{
					Out << " { }\n";
				}
				else if (Constructor.Body)
				{
					Out << "\n\t\t{\n";
					for (const FFieldDecl& Field : Decl.Fields)
					{
						const auto InitIt = std::find_if(
						    Constructor.FieldInits.begin(),
						    Constructor.FieldInits.end(),
						    [&](const FFieldCtorInit& Init)
						{
							return Init.FieldName == Field.Name;
						});
						if (InitIt == Constructor.FieldInits.end())
						{
							continue;
						}
						EmitLine(InitIt->Location);
						Out << "\t\t\tthis." << EmittedUserFieldName(Field) << " = ";
						const std::string NormalizedFieldType = NormalizeType(Field.TypeName);
						const bool bOpenTypeParameter = ActiveTypeParameters.find(
						                                    NormalizedFieldType) != ActiveTypeParameters.end();
						const bool bScalarField = IsNumericType(NormalizedFieldType) || NormalizedFieldType == "bool" || NormalizedFieldType == "string" || NormalizedFieldType == "wstring" || EnumUnderlyingTypes.find(CanonicalSymbol(NormalizedFieldType)) != EnumUnderlyingTypes.end();
						if (bOpenTypeParameter && InitIt->Args.size() == 1 && NormalizeType(InferExprType(*InitIt->Args.front())) == NormalizedFieldType)
						{
							Out << EmitExpr(*InitIt->Args.front(), Field.TypeName);
						}
						else if (bOpenTypeParameter)
						{
							Fail(
							    "constructor field initializer for open type parameter '" + NormalizedFieldType + "' requires exactly one argument of the same type",
							    InitIt->Location);
							Out << "default!";
						}
						else if (bScalarField && InitIt->Args.empty())
						{
							Out << DefaultValueForType(Field.TypeName);
						}
						else if (bScalarField && InitIt->Args.size() == 1)
						{
							Out << EmitExpr(*InitIt->Args.front(), Field.TypeName);
						}
						else
						{
							FCallExpr Construction(
							    SubstituteUserTypeArguments(Decl.Name, Field.TypeName), {});
							Construction.BorrowArgumentsFrom(InitIt->Args);
							Construction.Location = InitIt->Location;
							Out << EmitExpr(Construction, Field.TypeName);
						}
						Out << ";\n";
					}
					for (const std::unique_ptr<FStmt>& Statement : Constructor.Body->Statements)
					{
						if (Statement)
						{
							EmitStmt(*Statement, 3);
						}
						if (bFailed)
						{
							break;
						}
					}
					Out << "\t\t}\n";
				}
				else
				{
					Fail("constructor body is unavailable", Constructor.Location);
				}
				Out << "#line default\n\n";
				EndUserCallable();
			}

			template <typename TDecl>
			void EmitUserType(const TDecl& Decl, const bool bStruct)
			{
				ActiveNamespace = NamespaceOf(Decl.Name);
				ActiveModulePath = Decl.ModulePath;
				ActiveTypeName = CanonicalSymbol(Decl.Name);
				ActiveTypeParameters.clear();
				for (const std::string& Parameter : Decl.TypeParams)
				{
					ActiveTypeParameters.insert(NormalizeType(Parameter));
				}
				std::unordered_set<std::string> ReservedTypeParameterNames = {
				    SymbolIdentifier(Decl.Name)};
				if (bStruct)
				{
					// Nominal record structs synthesize these members even though they do
					// not appear in the VeroScript AST. C# places them in the same
					// declaration space as the type parameters.
					ReservedTypeParameterNames.insert(
					    RecordSynthesizedMemberNames().begin(),
					    RecordSynthesizedMemberNames().end());
				}
				for (const FFieldDecl& Field : Decl.Fields)
				{
					ReservedTypeParameterNames.insert(EmittedUserFieldName(Field));
				}
				for (const FMethodDecl& Method : Decl.Methods)
				{
					ReservedTypeParameterNames.insert(EmittedUserMethodName(Method));
				}
				ConfigureTypeParameterEmissionNames(
				    Decl.TypeParams, std::move(ReservedTypeParameterNames));
				const bool bAbstract = !bStruct && IsAbstractUserClass(Decl.Name);
				EmitLine(Decl.Location);
				Out << "\tprivate ";
				if (!bStruct && bAbstract)
				{
					Out << "abstract ";
				}
				if (!bStruct && Decl.bFinal)
				{
					Out << "sealed ";
				}
				Out << (bStruct ? "record struct " : "class ")
				    << SymbolIdentifier(Decl.Name);
				if (!Decl.TypeParams.empty())
				{
					Out << '<';
					for (std::size_t Index = 0; Index < Decl.TypeParams.size(); ++Index)
					{
						if (Index != 0)
						{
							Out << ", ";
						}
						Out << "[DynamicallyAccessedMembers("
						    << "DynamicallyAccessedMemberTypes.PublicParameterlessConstructor)] "
						    << ActiveTypeParameterEmissionNames.at(
						           NormalizeType(Decl.TypeParams[Index]));
					}
					Out << '>';
				}
				if constexpr (std::is_same_v<TDecl, FClassDecl>)
				{
					if (!Decl.BaseTypeNames.empty())
					{
						Out << " : " << MapType(Decl.BaseTypeNames.front());
					}
				}
				Out << "\n\t{\n";
				Out << "#pragma warning disable CS0414 // Core permits intentionally unused script data members.\n";
				for (const FFieldDecl& Field : Decl.Fields)
				{
					EmitLine(Field.Location);
					Out << "\t\t" << AccessName(Field.Access) << ' ';
					if (Field.bIsStatic)
					{
						Out << "static ";
					}
					if (Field.bIsConst && !Field.bIsStatic)
					{
						Out << "readonly ";
					}
					Out << MapType(Field.TypeName) << ' ' << EmittedUserFieldName(Field);
					if (Field.bIsStatic)
					{
						Out << " = default!";
					}
					else if (Field.DefaultValue)
					{
						Out << " = " << EmitExpr(*Field.DefaultValue, Field.TypeName);
					}
					else if (!Field.bIsStatic)
					{
						Out << " = " << DefaultValueForType(Field.TypeName);
					}
					Out << ";\n#line default\n";
				}
				Out << "#pragma warning restore CS0414\n";
				for (const FFieldDecl& Field : Decl.Fields)
				{
					if (!Field.bIsStatic)
					{
						continue;
					}
					std::string Name = "__vs_initialize_" + SymbolIdentifier(Field.Name);
					while (std::any_of(Decl.Fields.begin(), Decl.Fields.end(), [&](const auto& Other)
					{
						return EmittedUserFieldName(Other) == Name;
					}) || std::any_of(Decl.Methods.begin(), Decl.Methods.end(), [&](const auto& Method)
					{
						return EmittedUserMethodName(Method) == Name;
					}) || std::any_of(ActiveTypeParameterEmissionNames.begin(), ActiveTypeParameterEmissionNames.end(), [&](const auto& Parameter)
					{
						return LocalIdentifierIdentity(Parameter.second) == Name;
					}))
					{
						Name += '_';
					}
					StaticFieldInitializerNames.emplace(&Field, Name);
					Out << "\t\tpublic static void " << Name << "()\n\t\t{\n";
					EmitLine(Field.Location);
					Out << "\t\t\t" << EmittedUserFieldName(Field) << " = "
					    << (Field.DefaultValue ? EmitExpr(*Field.DefaultValue, Field.TypeName)
					                           : DefaultValueForType(Field.TypeName)) << ";\n\t\t}\n";
				}
				const bool bHasFieldDefaults = std::any_of(Decl.Fields.begin(), Decl.Fields.end(),
				    [](const FFieldDecl& Field)
				{
					return !Field.bIsStatic && Field.DefaultValue != nullptr;
				});
				const bool bHasInstanceFields = std::any_of(Decl.Fields.begin(), Decl.Fields.end(),
				    [](const FFieldDecl& Field)
				{
					return !Field.bIsStatic;
				});
				const bool bHasConstructor = std::any_of(
				    Decl.Constructors.begin(), Decl.Constructors.end(),
				    [](const FConstructorDecl& Constructor)
				{
					return !Constructor.bDeleted;
				});
				const bool bHasZeroConstructor = std::any_of(Decl.Constructors.begin(), Decl.Constructors.end(),
				    [](const FConstructorDecl& Constructor)
				{
					return !Constructor.bDeleted && Constructor.Parameters.empty();
				});
				if (bStruct && !bHasZeroConstructor && (bHasFieldDefaults || (bHasInstanceFields && !bHasConstructor)))
				{
					Out << "\t\tpublic " << SymbolIdentifier(Decl.Name) << "() { }\n\n";
				}
				for (const FConstructorDecl& Constructor : Decl.Constructors)
				{
					EmitUserConstructor(Decl, Constructor);
					if (bFailed)
					{
						return;
					}
				}
				for (const FMethodDecl& Method : Decl.Methods)
				{
					EmitUserMethod(Decl, Method);
					if (bFailed)
					{
						return;
					}
				}
				Out << "\t}\n\n";
				ActiveTypeName.clear();
				ActiveTypeParameters.clear();
				ActiveTypeParameterEmissionNames.clear();
				ActiveNamespace.clear();
				ActiveModulePath.clear();
			}

			void EmitUserTypes()
			{
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					EmitUserType(Struct, true);
					if (bFailed)
					{
						return;
					}
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					EmitUserType(Class, false);
					if (bFailed)
					{
						return;
					}
				}
			}

			std::string CheckedTypeSourceName(const std::string& Name) const
			{
				const auto Found = std::find_if(CheckedModule->Types.begin(), CheckedModule->Types.end(),
				    [&](const auto& Type) { return Type.Name == Name; });
				if (Found != CheckedModule->Types.end())
				{
					std::string Result = Found->Scope.QualifiedName;
					if (!Found->Scope.ConcreteTypeArguments.empty())
					{
						Result += '<';
						for (std::size_t Index = 0; Index < Found->Scope.ConcreteTypeArguments.size(); ++Index)
						{
							if (Index != 0)
							{
								Result += ',';
							}
							Result += CheckedTypeSourceName(Found->Scope.ConcreteTypeArguments[Index]);
						}
						Result += '>';
					}
					return Result;
				}
				const auto Enum = std::find_if(CheckedModule->Enums.begin(), CheckedModule->Enums.end(),
				    [&](const auto& Type) { return Type.Name == Name; });
				if (Enum != CheckedModule->Enums.end()) return Enum->Scope.QualifiedName;
				std::string Base;
				std::vector<std::string> Arguments;
				if (!SplitGenericType(Name, Base, Arguments)) return Name;
				std::string Result = Base + '<';
				for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
				{
					if (Index != 0)
					{
						Result += ',';
					}
					Result += CheckedTypeSourceName(Arguments[Index]);
				}
				return Result + '>';
			}

			void EmitGlobals()
			{
				// Script initialization belongs to the entry exception boundary, not a
				// CLR type initializer that may run after main or wrap script failures.
				Out << "#pragma warning disable CS0414 // Core permits intentionally unused script globals.\n";
				for (const std::unique_ptr<FStmt>& Statement : Program->TopLevelStatements)
				{
					if (Statement->Kind != EStmtKind::VarDecl)
					{
						Fail("unsupported top-level statement", Statement->Location);
						return;
					}
					const auto& Variable = static_cast<const FVarDeclStmt&>(*Statement);
					ActiveNamespace = NamespaceOf(Variable.Name);
					ActiveModulePath = Variable.ModulePath;
					Out << "\tprivate static " << MapType(GlobalTypes[&Variable]) << ' '
					    << GlobalIdentifier(Variable) << " = default!;\n";
				}
				Out << "#pragma warning restore CS0414\n\n\tprivate static void VsInitializeGlobals()\n\t{\n";
				std::unordered_map<std::string, std::pair<std::string, FSourceLocation>> Initializers;
				const auto IndexStatics = [&](const auto& Declarations)
				{
					for (const auto& Decl : Declarations)
					{
						if (!ShouldEmit(Decl.ModulePath) || AttributeModule(Decl.ModulePath) ||
						    std::none_of(Decl.Fields.begin(), Decl.Fields.end(), [](const auto& Field)
						{
							return Field.bIsStatic;
						}))
						{
							continue;
						}
						ActiveNamespace = NamespaceOf(Decl.Name);
						ActiveModulePath = Decl.ModulePath;
						for (const auto& Type : CheckedModule->Types)
						{
							if (Type.Scope.ModulePath != Decl.ModulePath ||
							    CanonicalSymbol(Type.Scope.QualifiedName) != CanonicalSymbol(Decl.Name))
							{
								continue;
							}
							const std::string Owner = MapType(CheckedTypeSourceName(Type.Name));
							for (const auto& Field : Decl.Fields)
							{
								if (!Field.bIsStatic)
								{
									continue;
								}
								Initializers.emplace(Type.Name + "." + Field.Name,
								    std::make_pair("\t\t" + Owner + "." + StaticFieldInitializerNames.at(&Field) + "();\n", Field.Location));
							}
						}
					}
				};
				IndexStatics(Program->Structs);
				IndexStatics(Program->Classes);
				for (const std::unique_ptr<FStmt>& Statement : Program->TopLevelStatements)
				{
					const auto& Variable = static_cast<const FVarDeclStmt&>(*Statement);
					ActiveNamespace = NamespaceOf(Variable.Name);
					ActiveModulePath = Variable.ModulePath;
					const std::string ValueType = GlobalTypes[&Variable];
					std::string Linkage = Variable.Name;
					if (!Variable.bExported && !Variable.ModulePath.empty())
					{
						std::string ModulePath = Variable.ModulePath;
						std::replace(ModulePath.begin(), ModulePath.end(), '\\', '/');
						Linkage = ModulePath + '\x1f' + Linkage;
					}
					Initializers.emplace(Linkage,
					    std::make_pair("\t\t" + GlobalIdentifier(Variable) + " = " +
					    (Variable.Initializer ? EmitExpr(*Variable.Initializer, ValueType)
					                          : DefaultValueForType(ValueType)) + ";\n", Variable.Location));
				}
				// The checked module records static dependencies, including closed
				// generic fields, in the same order as executable global initializers.
				for (const auto& Range : CheckedModule->GlobalInitRanges)
				{
					const auto Found = Initializers.find(CheckedModule->GlobalNames[Range.GlobalSlot]);
					if (Found != Initializers.end())
					{
						EmitLine(Found->second.second);
						Out << Found->second.first;
					}
				}
				ActiveNamespace.clear();
				ActiveModulePath.clear();
				Out << "\t}\n\n";
			}

			void EmitFunction(const FFunctionDecl& Function)
			{
				if (!Function.Body || Function.bDeleted)
				{
					Fail("declaration-only or deleted functions cannot be emitted", Function.Location);
					return;
				}
				ActiveNamespace = NamespaceOf(Function.Name);
				ActiveModulePath = Function.ModulePath;
				ActiveReturnType = Function.ReturnType;
				ActiveTypeParameters.clear();
				for (const std::string& TypeParameter : Function.TypeParams)
				{
					ActiveTypeParameters.insert(NormalizeType(TypeParameter));
				}
				std::unordered_set<std::string> ReservedTypeParameterNames = {
				    FunctionIdentifier(Function)};
				for (std::size_t Index = 0; Index < Function.Parameters.size(); ++Index)
				{
					const FFunctionParam& Parameter = Function.Parameters[Index];
					ReservedTypeParameterNames.insert(Identifier(Parameter.Name));
					if (Parameter.bIsVariadic)
					{
						ReservedTypeParameterNames.insert(
						    "__VeroScriptVarargsArray" + std::to_string(Index));
					}
				}
				ConfigureTypeParameterEmissionNames(
				    Function.TypeParams, std::move(ReservedTypeParameterNames));
				LocalTypes.clear();
				LocalEmissionNames.clear();
				LocalVariableNames.clear();
				LocalConstNames.clear();
				LocalRefNames.clear();
				UsedLocalEmissionNames.clear();
				NextLocalEmissionId = 0;
				bActiveCallableHasThis = false;
				ActiveThisEmission.clear();
				ReserveActiveTypeParameterNamesForCallable();
				for (std::size_t Index = 0; Index < Function.Parameters.size(); ++Index)
				{
					if (Function.Parameters[Index].bIsVariadic)
					{
						UsedLocalEmissionNames.insert("__VeroScriptVarargsArray" + std::to_string(Index));
					}
				}
				for (const FFunctionParam& Parameter : Function.Parameters)
				{
					BindLocal(Parameter.Name, Parameter.bIsVariadic ? "array<" + ResolveAlias(Parameter.TypeName) + ">" : ResolveAlias(Parameter.TypeName),
					    AllocateSourceLocalName(Parameter.Name, false),
					    Parameter.bIsConst, Parameter.bIsRef);
				}
				EmitLine(Function.Location);
				Out << "\tprivate static ";
				if (IsReferenceTypeSpelling(Function.ReturnType))
				{
					Out << (Runtime::IsConstReferenceTypeName(Function.ReturnType)
					        ? "ref readonly "
					        : "ref ");
				}
				Out << MapType(Function.ReturnType) << ' '
				    << FunctionIdentifier(Function);
				if (!Function.TypeParams.empty())
				{
					Out << '<';
					for (std::size_t Index = 0; Index < Function.TypeParams.size(); ++Index)
					{
						if (Index != 0)
						{
							Out << ", ";
						}
						Out << "[DynamicallyAccessedMembers("
						    << "DynamicallyAccessedMemberTypes.PublicParameterlessConstructor)] "
						    << ActiveTypeParameterEmissionNames.at(
						           NormalizeType(Function.TypeParams[Index]));
					}
					Out << '>';
				}
				Out << '(';
				for (std::size_t Index = 0; Index < Function.Parameters.size(); ++Index)
				{
					if (Index != 0)
					{
						Out << ", ";
					}
					const FFunctionParam& Parameter = Function.Parameters[Index];
					if (Parameter.bIsVariadic)
					{
						Out << "params ";
					}
					else if (Parameter.bIsRef)
					{
						Out << (Parameter.bIsConst ? "in " : "ref ");
					}
					std::string Type = MapType(Parameter.TypeName);
					if (Parameter.bIsVariadic)
					{
						Type += "[]";
					}
					Out << Type << ' ';
					if (Parameter.bIsVariadic)
					{
						Out << "__VeroScriptVarargsArray" << Index;
					}
					else
					{
						Out << EmittedLocalName(Parameter.Name);
					}
				}
				Out << ")\n";
				if (!Function.Body->DefinitionModulePath.empty())
				{
					ActiveModulePath = Function.Body->DefinitionModulePath;
					ActiveNamespace = Function.Body->DefinitionNamespace;
				}
				const bool bHasVariadic = std::any_of(Function.Parameters.begin(), Function.Parameters.end(),
				    [](const FFunctionParam& Parameter)
				{
					return Parameter.bIsVariadic;
				});
				if (!bHasVariadic)
				{
					EmitBlock(*Function.Body, 1);
				}
				else
				{
					const auto SavedAliases = TypeAliases;
					Out << "\t{\n";
					for (std::size_t Index = 0; Index < Function.Parameters.size(); ++Index)
					{
						const FFunctionParam& Parameter = Function.Parameters[Index];
						if (!Parameter.bIsVariadic)
						{
							continue;
						}
						Out << "\t\t" << MapType("array<" + Parameter.TypeName + ">")
						    << ' ' << EmittedLocalName(Parameter.Name)
						    << " = new(__VeroScriptVarargsArray"
						    << Index << ");\n";
					}
					for (const std::unique_ptr<FStmt>& Statement : Function.Body->Statements)
					{
						EmitStmt(*Statement, 2);
					}
					Out << "\t}\n";
					TypeAliases = SavedAliases;
				}
				Out << "#line default\n\n";
				LocalTypes.clear();
				LocalEmissionNames.clear();
				LocalVariableNames.clear();
				LocalConstNames.clear();
				LocalRefNames.clear();
				UsedLocalEmissionNames.clear();
				bActiveCallableHasThis = false;
				ActiveThisEmission.clear();
				ActiveNamespace.clear();
				ActiveModulePath.clear();
				ActiveReturnType.clear();
				ActiveTypeParameters.clear();
				ActiveTypeParameterEmissionNames.clear();
			}

			void EmitEntryPoint()
			{
				Out << "\tpublic static int Main(string[] args)\n\t{\n";
				if (bNeedsLocalStatics)
				{
					Out << "\t\tusing var localStatics = new VsLocalStaticScope();\n";
				}
				Out
				    << "\t\tConsole.InputEncoding = Encoding.UTF8;\n"
				    << "\t\tConsole.OutputEncoding = new UTF8Encoding(false);\n"
				    << "\t\tCultureInfo.CurrentCulture = CultureInfo.InvariantCulture;\n"
				    << "\t\tCultureInfo.CurrentUICulture = CultureInfo.InvariantCulture;\n"
				    << "\t\ttry\n\t\t{\n\t\t\tVsInitializeGlobals();\n\t\t\t";
				const bool bReturnsInt = MapType(EntryMain->ReturnType) == "int";
				if (bReturnsInt)
				{
					Out << "return ";
				}
				Out << FunctionIdentifier(*EntryMain) << '(';
				if (!EntryMain->Parameters.empty())
				{
					Out << "new List<VsString>(Array.ConvertAll(args, value => new VsString(value)))";
				}
				Out << ");\n";
				if (!bReturnsInt)
				{
					Out << "\t\t\treturn 0;\n";
				}
				Out << "\t\t}\n"
				    << "\t\tcatch (VsExitException exit)\n"
				    << "\t\t{\n\t\t\treturn exit.Code;\n\t\t}\n"
				    << "\t\tcatch (VsExceptionCarrier error)\n"
				    << "\t\t{\n\t\t\tConsole.Error.WriteLine(\"uncaught script exception: \" + VsText(error.Value)); return 1;\n\t\t}\n"
				    << "\t\tcatch (OverflowException)\n"
				    << "\t\t{\n\t\t\tConsole.Error.WriteLine(\"integer overflow\"); return 1;\n\t\t}\n"
				    << "\t\tcatch (DivideByZeroException)\n"
				    << "\t\t{\n\t\t\tConsole.Error.WriteLine(\"division by zero\"); return 1;\n\t\t}\n"
				    << "\t\tcatch (KeyNotFoundException)\n"
				    << "\t\t{\n\t\t\tConsole.Error.WriteLine(\"map key not found\"); return 1;\n\t\t}\n"
				    << "\t\tcatch (ArgumentOutOfRangeException)\n"
				    << "\t\t{\n\t\t\tConsole.Error.WriteLine(\"array index out of range\"); return 1;\n\t\t}\n"
				    << "\t\tcatch (InvalidOperationException error)\n"
				    << "\t\t{\n\t\t\tConsole.Error.WriteLine(error.Message); return 1;\n\t\t}\n"
				    << "\t\tfinally\n\t\t{\n\t\t\tVsConsoleRestore();\n\t\t}\n"
				    << "\t}\n";
			}

