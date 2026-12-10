// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			void EmitAliasTable()
			{
				for (const auto& Entry : Aliases)
				{
					Out << "_VS_ALIASES[" << QuotePython(Entry.first) << "] = "
					    << QuotePython(Entry.second) << "\n";
				}
				for (const std::string& Struct : StructNames)
				{
					Out << "_VS_VALUE_TYPES.add(" << QuotePython(BaseType(Struct)) << ")\n";
				}
				Out << '\n';
			}

			void EmitEnums()
			{
				for (const FEnumDecl& Enum : Program.Enums)
				{
					if (Enum.bPrecompiledPackage)
					{
						Fail("precompiled package enums cannot be emitted as standalone Python", Enum.Location);
						return;
					}
					const std::string PythonName = PythonIdentifier(Enum.Name);
					Out << "class " << PythonName << "(_VsEnum):\n";
					if (Enum.Members.empty())
					{
						Out << "\tpass\n";
					}
					else
					{
						for (const FEnumMemberDecl& Member : Enum.Members)
						{
							Out << "\t" << PythonIdentifier(Member.Name) << " = " << Member.Value << "\n";
						}
					}
					std::string DisplayName = Enum.Name;
					if (!Enum.bExported && !Enum.ModulePath.empty())
					{
						DisplayName = Enum.ModulePath;
						std::replace(DisplayName.begin(), DisplayName.end(), '\\', '/');
						DisplayName += '\x1F';
						DisplayName += Enum.Name;
					}
					Out << PythonName << "._vs_type_name = " << QuotePython(DisplayName) << "\n\n";
					Out << PythonName << "._vs_underlying_type = "
					    << QuotePython(Enum.UnderlyingTypeName) << "\n\n";
					Out << PythonName << "._vs_scoped_enum = " << (Enum.bScoped ? "True" : "False") << "\n\n";
					if (!Enum.bScoped)
					{
						for (const FEnumMemberDecl& Member : Enum.Members)
						{
							Out << PythonIdentifier(Member.Name) << " = " << PythonIdentifier(Enum.Name)
							    << '.' << PythonIdentifier(Member.Name) << "\n";
						}
						Out << '\n';
					}
				}
			}

			template <typename TDecl>
			void AddDeclaredMembers(const TDecl& Decl)
			{
				for (const FFieldDecl& Field : Decl.Fields)
				{
					if (Field.bIsStatic)
					{
						CurrentStaticFields.insert(Field.Name);
					}
					else
					{
						CurrentFields.insert(Field.Name);
					}
					CurrentFieldTypes[Field.Name] = Field.TypeName;
				}
				for (const FMethodDecl& Method : Decl.Methods)
				{
					CurrentMethodReturnTypes[Method.Name] = Method.ReturnType;
				}
			}

			void AddInheritedMembers(
			    const std::string& RawTypeName,
			    std::unordered_set<std::string>& Visited)
			{
				const std::string TypeName = BaseType(ResolveAlias(RawTypeName));
				if (TypeName.empty() || !Visited.insert(TypeName).second)
				{
					return;
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					if (Interface.Name != TypeName)
					{
						continue;
					}
					for (const std::string& Base : Interface.BaseInterfaceNames)
					{
						AddInheritedMembers(Base, Visited);
					}
					AddDeclaredMembers(Interface);
					return;
				}
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (Struct.Name != TypeName)
					{
						continue;
					}
					if (!Struct.BaseTypeName.empty())
					{
						AddInheritedMembers(Struct.BaseTypeName, Visited);
					}
					for (const std::string& Interface : Struct.InterfaceTypeNames)
					{
						AddInheritedMembers(Interface, Visited);
					}
					AddDeclaredMembers(Struct);
					return;
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if (Class.Name != TypeName)
					{
						continue;
					}
					for (const std::string& Base : Class.BaseTypeNames)
					{
						AddInheritedMembers(Base, Visited);
					}
					for (const std::string& Interface : Class.InterfaceTypeNames)
					{
						AddInheritedMembers(Interface, Visited);
					}
					AddDeclaredMembers(Class);
					return;
				}
			}

			bool IsTypeDependencyReady(
			    const std::string& RawTypeName,
			    const std::unordered_set<std::string>& Declared,
			    const std::unordered_set<std::string>& Emitted) const
			{
				const std::string TypeName = BaseType(ResolveAlias(RawTypeName));
				return Declared.find(TypeName) == Declared.end() || Emitted.find(TypeName) != Emitted.end();
			}

			void EmitInterface(const FInterfaceDecl& Interface)
			{
				ActiveModulePath = Interface.ModulePath;
				ActiveNamespace = NamespaceOfSymbol(Interface.Name);
				ActiveTypeParameters.clear();
				ActiveTypeParameters.insert(
				    Interface.TypeParams.begin(), Interface.TypeParams.end());
				Out << "class " << PythonIdentifier(Interface.Name);
				EmitBaseList(Interface.BaseInterfaceNames, {});
				Out << ":\n";
				CurrentTypeName = Interface.Name;
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
				std::unordered_set<std::string> Visited;
				for (const std::string& Base : Interface.BaseInterfaceNames)
				{
					AddInheritedMembers(Base, Visited);
				}
				AddDeclaredMembers(Interface);
				if (Interface.Methods.empty() && Interface.Fields.empty())
				{
					Out << "\tpass\n";
				}
				for (const FMethodDecl& Method : Interface.Methods)
				{
					EmitMethod(Method, 1, true);
				}
				Out << '\n';
			}

			void EmitInterfaces()
			{
				std::unordered_set<std::string> Declared;
				std::unordered_set<std::string> Emitted;
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					Declared.insert(Interface.Name);
				}
				while (Emitted.size() < Program.Interfaces.size())
				{
					bool bProgress = false;
					for (const FInterfaceDecl& Interface : Program.Interfaces)
					{
						if (Emitted.find(Interface.Name) != Emitted.end())
						{
							continue;
						}
						bool bReady = true;
						for (const std::string& Base : Interface.BaseInterfaceNames)
						{
							bReady = bReady && IsTypeDependencyReady(Base, Declared, Emitted);
						}
						if (!bReady)
						{
							continue;
						}
						EmitInterface(Interface);
						if (bFailed)
						{
							return;
						}
						Emitted.insert(Interface.Name);
						bProgress = true;
					}
					if (!bProgress)
					{
						Fail("cannot order interface inheritance dependencies");
						return;
					}
				}
				CurrentTypeName.clear();
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
			}

			void EmitBaseList(
			    const std::vector<std::string>& Primary,
			    const std::vector<std::string>& Interfaces)
			{
				Out << '(';
				bool bFirst = true;
				for (const std::string& Base : Primary)
				{
					if (!bFirst)
					{
						Out << ", ";
					}
					bFirst = false;
					Out << PythonIdentifier(Base);
				}
				for (const std::string& Base : Interfaces)
				{
					if (!bFirst)
					{
						Out << ", ";
					}
					bFirst = false;
					Out << PythonIdentifier(Base);
				}
				if (bFirst)
				{
					Out << "object";
				}
				Out << ')';
			}

			template <typename TDecl>
			void EmitUserType(const TDecl& Decl, const bool bValueType)
			{
				ActiveModulePath = Decl.ModulePath;
				ActiveNamespace = NamespaceOfSymbol(Decl.Name);
				ActiveTypeParameters.clear();
				ActiveTypeParameters.insert(Decl.TypeParams.begin(), Decl.TypeParams.end());
				std::string DisplayName = Decl.Name;
				if (!Decl.bExported && !Decl.ModulePath.empty())
				{
					DisplayName = Decl.ModulePath;
					std::replace(DisplayName.begin(), DisplayName.end(), '\\', '/');
					DisplayName += '\x1F';
					DisplayName += Decl.Name;
				}
				Out << "class " << PythonIdentifier(Decl.Name);
				if constexpr (std::is_same_v<TDecl, FStructDecl>)
				{
					std::vector<std::string> Primary;
					if (!Decl.BaseTypeName.empty())
					{
						Primary.push_back(Decl.BaseTypeName);
					}
					EmitBaseList(Primary, Decl.InterfaceTypeNames);
				}
				else
				{
					EmitBaseList(Decl.BaseTypeNames, Decl.InterfaceTypeNames);
				}
				Out << ":\n";
				CurrentTypeName = Decl.Name;
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
				std::unordered_set<std::string> Visited;
				if constexpr (std::is_same_v<TDecl, FStructDecl>)
				{
					if (!Decl.BaseTypeName.empty())
					{
						AddInheritedMembers(Decl.BaseTypeName, Visited);
					}
				}
				else
				{
					for (const std::string& Base : Decl.BaseTypeNames)
					{
						AddInheritedMembers(Base, Visited);
					}
				}
				for (const std::string& Interface : Decl.InterfaceTypeNames)
				{
					AddInheritedMembers(Interface, Visited);
				}
				AddDeclaredMembers(Decl);
				Out << "\t_vs_type_name = " << QuotePython(DisplayName) << "\n";
				if (bValueType)
				{
					Out << "\t_vs_value_type = True\n";
					if constexpr (std::is_same_v<TDecl, FStructDecl>)
					{
						if (!Decl.BaseTypeName.empty())
						{
							Out << "\t_vs_field_types = dict(getattr("
							    << PythonIdentifier(Decl.BaseTypeName)
							    << ", \"_vs_field_types\", {}))\n";
						}
						else
						{
							Out << "\t_vs_field_types = {}\n";
						}
						for (const FFieldDecl& Field : Decl.Fields)
						{
							if (!Field.bIsStatic)
							{
								Out << "\t_vs_field_types[" << QuotePython(PythonIdentifier(Field.Name))
								    << "] = " << QuotePython(Field.TypeName) << "\n";
							}
						}
					}
				}
				Out << "\tdef __str__(self) -> str:\n"
				    << "\t\treturn getattr(type(self), \"_vs_type_name\", "
				    << QuotePython(DisplayName) << ")\n\n";
				if (bValueType)
				{
					Out << "\tdef __eq__(self, other: object) -> bool:\n"
					    << "\t\tif type(self) is not type(other):\n"
					    << "\t\t\treturn False\n"
					    << "\t\tfor ___vs_name_value, ___vs_field_type in self._vs_field_types.items():\n"
					    << "\t\t\tif not _vs_equal(getattr(self, ___vs_name_value), getattr(other, ___vs_name_value), ___vs_field_type, ___vs_field_type, True):\n"
					    << "\t\t\t\treturn False\n"
					    << "\t\treturn True\n\n"
					    << "\tdef __ne__(self, other: object) -> bool:\n"
					    << "\t\treturn not self == other\n\n";
				}
				for (const FFieldDecl& Field : Decl.Fields)
				{
					if (Field.bIsStatic)
					{
						// Static initialization is deferred until every generated function and
						// type exists, matching VeroScript's module-init phase.
						Out << "\t" << PythonIdentifier(Field.Name) << " = None\n";
					}
				}
				EmitConstructor(Decl.Fields, Decl.Constructors);
				for (const FMethodDecl& Method : Decl.Methods)
				{
					if (!Method.bDeleted)
					{
						EmitMethod(Method, 1, false);
					}
				}
				Out << '\n';
				CurrentTypeName.clear();
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
				ActiveTypeParameters.clear();
			}

			void EmitStructsAndClasses()
			{
				std::unordered_set<std::string> DeclaredStructs;
				std::unordered_set<std::string> EmittedStructs;
				for (const FStructDecl& Struct : Program.Structs)
				{
					DeclaredStructs.insert(Struct.Name);
				}
				while (EmittedStructs.size() < Program.Structs.size())
				{
					bool bProgress = false;
					for (const FStructDecl& Struct : Program.Structs)
					{
						if (EmittedStructs.find(Struct.Name) != EmittedStructs.end())
						{
							continue;
						}
						if (!Struct.BaseTypeName.empty() && !IsTypeDependencyReady(Struct.BaseTypeName, DeclaredStructs, EmittedStructs))
						{
							continue;
						}
						if (AttributeModule(Struct.ModulePath))
						{
							EmittedStructs.insert(Struct.Name);
							bProgress = true;
							continue;
						}
						EmitUserType(Struct, true);
						if (bFailed)
						{
							return;
						}
						EmittedStructs.insert(Struct.Name);
						bProgress = true;
					}
					if (!bProgress)
					{
						Fail("cannot order struct inheritance dependencies");
						return;
					}
				}

				std::unordered_set<std::string> DeclaredClasses;
				std::unordered_set<std::string> EmittedClasses;
				for (const FClassDecl& Class : Program.Classes)
				{
					if (!(IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
					{
						DeclaredClasses.insert(Class.Name);
					}
				}
				while (EmittedClasses.size() < DeclaredClasses.size())
				{
					bool bProgress = false;
					for (const FClassDecl& Class : Program.Classes)
					{
						if ((IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
						{
							continue;
						}
						if (EmittedClasses.find(Class.Name) != EmittedClasses.end())
						{
							continue;
						}
						bool bReady = true;
						for (const std::string& Base : Class.BaseTypeNames)
						{
							bReady = bReady && IsTypeDependencyReady(Base, DeclaredClasses, EmittedClasses);
						}
						if (!bReady)
						{
							continue;
						}
						EmitUserType(Class, false);
						if (bFailed)
						{
							return;
						}
						EmittedClasses.insert(Class.Name);
						bProgress = true;
					}
					if (!bProgress)
					{
						Fail("cannot order class inheritance dependencies");
						return;
					}
				}
			}

			void EmitReservedSlots()
			{
				// Module initialization starts with integer-zero slots, before any initializer.
				const std::string SavedModule = ActiveModulePath;
				const std::string SavedNamespace = ActiveNamespace;
				for (const FVarDeclStmt* Global : GlobalDeclarations)
				{
					ActiveModulePath = !Global->ModulePath.empty()
					    ? Global->ModulePath
					    : std::string(Global->Location.FileLabel);
					ActiveNamespace = NamespaceOfSymbol(Global->Name);
					const std::string Type = Global->TypeName == "auto" && Global->Initializer
					    ? InferExprType(*Global->Initializer)
					    : Global->TypeName;
					Out << "_vs_define_global(" << QuotePython(GlobalStorageName(*Global))
					    << ", _VsReservedZero(" << QuotePython(Type) << "))\n";
				}
				const auto ReserveStatics = [&](const auto& Declarations)
				{
					for (const auto& Decl : Declarations)
					{
						for (const FFieldDecl& Field : Decl.Fields)
						{
							if (Field.bIsStatic)
							{
								Out << "_vs_define_static(" << PythonIdentifier(Decl.Name) << ", "
								    << QuotePython(PythonIdentifier(Field.Name)) << ", _VsReservedZero("
								    << QuotePython(Field.TypeName) << "))\n";
							}
						}
					}
				};
				ReserveStatics(Program.Structs);
				ReserveStatics(Program.Classes);
				ActiveModulePath = SavedModule;
				ActiveNamespace = SavedNamespace;
			}

			template <typename TDecl>
			void EmitStaticFieldInitializersFor(const TDecl& Decl)
			{
				ActiveModulePath = Decl.ModulePath;
				ActiveNamespace = NamespaceOfSymbol(Decl.Name);
				CurrentTypeName = Decl.Name;
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
				std::unordered_set<std::string> Visited;
				if constexpr (std::is_same_v<TDecl, FStructDecl>)
				{
					if (!Decl.BaseTypeName.empty())
					{
						AddInheritedMembers(Decl.BaseTypeName, Visited);
					}
				}
				else
				{
					for (const std::string& Base : Decl.BaseTypeNames)
					{
						AddInheritedMembers(Base, Visited);
					}
				}
				for (const std::string& Interface : Decl.InterfaceTypeNames)
				{
					AddInheritedMembers(Interface, Visited);
				}
				AddDeclaredMembers(Decl);
				for (const FFieldDecl& Field : Decl.Fields)
				{
					if (!Field.bIsStatic)
					{
						continue;
					}
					Out << "_vs_define_static(" << PythonIdentifier(Decl.Name) << ", "
					    << QuotePython(PythonIdentifier(Field.Name)) << ", _vs_cast("
					    << QuotePython(Field.TypeName) << ", ";
					if (Field.DefaultValue)
					{
						Out << EmitExpr(*Field.DefaultValue, &Field.TypeName);
					}
					else
					{
						Out << "_vs_default(" << QuotePython(Field.TypeName) << ')';
					}
					Out << "))\n";
				}
			}

			void EmitStaticFieldInitializers()
			{
				for (const FStructDecl& Struct : Program.Structs)
				{
					EmitStaticFieldInitializersFor(Struct);
					if (bFailed)
					{
						return;
					}
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if ((IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
					{
						continue;
					}
					EmitStaticFieldInitializersFor(Class);
					if (bFailed)
					{
						return;
					}
				}
				CurrentTypeName.clear();
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
				Out << '\n';
			}

			void EmitConstructor(
			    const std::vector<FFieldDecl>& Fields,
			    const std::vector<FConstructorDecl>& Constructors)
			{
				Out << "\tdef __init__(self, *___vs_args: object) -> None:\n";
				std::vector<const FConstructorDecl*> Active;
				for (const FConstructorDecl& Constructor : Constructors)
				{
					if (!Constructor.bDeleted)
					{
						Active.push_back(&Constructor);
					}
				}
				if (Active.empty())
				{
					Out << "\t\tsuper().__init__()\n";
					EmitFieldInitializers(Fields, 2, nullptr);
					Out << "\t\tif ___vs_args:\n"
					    << "\t\t\traise TypeError(" << QuotePython(CurrentTypeName + " expects no constructor arguments") << ")\n"
					    << "\t\treturn\n";
					return;
				}
				bool bFirst = true;
				for (const FConstructorDecl* Constructor : Active)
				{
					std::size_t Minimum = Constructor->Parameters.size();
					while (Minimum > 0 && Constructor->Parameters[Minimum - 1].DefaultValue)
					{
						--Minimum;
					}
					Out << "\t\t" << (bFirst ? "if " : "elif ");
					bFirst = false;
					if (Minimum == Constructor->Parameters.size())
					{
						Out << "len(___vs_args) == " << Minimum;
					}
					else
					{
						Out << Minimum << " <= len(___vs_args) <= " << Constructor->Parameters.size();
					}
					Out << ":\n";
					ResetLocalState();
					for (std::size_t Index = 0; Index < Constructor->Parameters.size(); ++Index)
					{
						const FFunctionParam& Param = Constructor->Parameters[Index];
						const std::string ParamName = DeclareLocal(Param.Name, Param.TypeName);
						Out << "\t\t\t" << ParamName << " = _vs_cast("
						    << QuotePython(Param.TypeName) << ", ";
						if (Param.DefaultValue)
						{
							Out << "___vs_args[" << Index << "] if len(___vs_args) > " << Index
							    << " else " << EmitExpr(*Param.DefaultValue);
						}
						else
						{
							Out << "___vs_args[" << Index << ']';
						}
						Out << ")\n";
					}
					for (const FBaseCtorInit& Base : Constructor->BaseInits)
					{
						Out << "\t\t\t" << PythonIdentifier(Base.BaseName) << ".__init__(self";
						for (const std::unique_ptr<FExpr>& Arg : Base.Args)
						{
							Out << ", " << EmitExpr(*Arg);
						}
						Out << ")\n";
					}
					if (Constructor->BaseInits.empty())
					{
						Out << "\t\t\tsuper().__init__()\n";
					}
					EmitFieldInitializers(Fields, 3, Constructor);
					if (Constructor->Body)
					{
						EmitBlockContents(*Constructor->Body, 3);
					}
					Out << "\t\t\treturn\n";
				}
				Out << "\t\traise TypeError(" << QuotePython("no matching constructor for " + CurrentTypeName) << ")\n";
			}

			void EmitFieldInitializers(
			    const std::vector<FFieldDecl>& Fields,
			    const int Indent,
			    const FConstructorDecl* Constructor)
			{
				for (const FFieldDecl& Field : Fields)
				{
					if (Field.bIsStatic)
					{
						continue;
					}
					Out << Pad(Indent) << "self." << PythonIdentifier(Field.Name) << " = _vs_cast("
					    << QuotePython(Field.TypeName) << ", ";
					const FFieldCtorInit* FieldInit = nullptr;
					if (Constructor)
					{
						const auto InitIt = std::find_if(
						    Constructor->FieldInits.begin(),
						    Constructor->FieldInits.end(),
						    [&](const FFieldCtorInit& Init)
						{
							return Init.FieldName == Field.Name;
						});
						if (InitIt != Constructor->FieldInits.end())
						{
							FieldInit = &*InitIt;
						}
					}
					if (FieldInit)
					{
						const std::string ResolvedFieldType = ResolveAlias(Field.TypeName);
						const std::string FieldBase = BaseType(ResolvedFieldType);
						const bool bScalarField = IsUnsignedIntegerType(ResolvedFieldType) || IsSignedIntegerType(ResolvedFieldType) || FieldBase == "bool" || FieldBase == "float" || FieldBase == "double" || FieldBase == "string" || FieldBase == "wstring" || EnumNames.find(FieldBase) != EnumNames.end();
						if (bScalarField && FieldInit->Args.empty())
						{
							Out << "_vs_default(" << QuotePython(Field.TypeName) << ')';
						}
						else if (bScalarField && FieldInit->Args.size() == 1)
						{
							Out << EmitExpr(*FieldInit->Args.front(), &Field.TypeName);
						}
						else if (bScalarField)
						{
							Fail(
							    "scalar field initializer for '" + Field.Name + "' expects at most one argument",
							    FieldInit->Location);
							Out << "None";
						}
						else
						{
							FCallExpr Construction(Field.TypeName, {});
							Construction.BorrowArgumentsFrom(FieldInit->Args);
							Construction.Location = FieldInit->Location;
							Out << EmitExpr(Construction, &Field.TypeName);
						}
					}
					else if (Field.DefaultValue)
					{
						Out << EmitExpr(*Field.DefaultValue, &Field.TypeName);
					}
					else
					{
						Out << "_vs_default(" << QuotePython(Field.TypeName) << ')';
					}
					Out << ")\n";
				}
			}

			void EmitMethod(const FMethodDecl& Method, const int Indent, const bool bInterface)
			{
				const auto SavedModule = ActiveModulePath;
				const auto SavedNamespace = ActiveNamespace;
				bInStaticMethod = Method.bIsStatic;
				ResetLocalState();
				CurrentReturnType = Method.ReturnType;
				if (Method.bIsStatic)
				{
					Out << Pad(Indent) << "@staticmethod\n";
				}
				Out << Pad(Indent) << "def "
				    << (Method.Name == "operator<" ? "__lt__" : PythonIdentifier(Method.Name))
				    << '(';
				bool bNeedComma = false;
				if (!Method.bIsStatic)
				{
					Out << "self";
					bNeedComma = true;
				}
				EmitParameters(Method.Parameters, bNeedComma);
				Out << "):\n";
				if (!Method.Body || (bInterface && Method.bPureVirtual))
				{
					Out << Pad(Indent + 1) << "raise NotImplementedError\n";
				}
				else
				{
					EmitGlobalDeclarations(*Method.Body, Indent + 1);
					EmitParameterCasts(Method.Parameters, Indent + 1);
					if (!Method.Body->DefinitionModulePath.empty())
					{
						ActiveModulePath = Method.Body->DefinitionModulePath;
						ActiveNamespace = Method.Body->DefinitionNamespace;
					}
					EmitBlockContents(*Method.Body, Indent + 1);
				}
				if (Method.Name == "operator<" && Method.Parameters.size() == 1)
				{
					Out << Pad(Indent) << "__lt__._vs_parameter_type = "
					    << QuotePython(Method.Parameters.front().TypeName) << "\n"
					    << Pad(Indent) << "__lt__._vs_virtual = "
					    << ((Method.bVirtual || Method.bOverride || Method.bPureVirtual || bInterface) ? "True" : "False") << "\n";
				}
				Out << '\n';
				bInStaticMethod = false;
				ActiveModulePath = SavedModule;
				ActiveNamespace = SavedNamespace;
				CurrentReturnType.clear();
			}

			void EmitParameters(const std::vector<FFunctionParam>& Params, bool bNeedComma)
			{
				for (const FFunctionParam& Param : Params)
				{
					if (bNeedComma)
					{
						Out << ", ";
					}
					bNeedComma = true;
					if (Param.bIsVariadic)
					{
						Out << '*';
					}
					const std::string TypeName = Param.bIsVariadic
					    ? "array<" + Param.TypeName + ">"
					    : Param.TypeName;
					Out << DeclareLocal(Param.Name, TypeName);
					if (Param.DefaultValue)
					{
						Out << '=' << EmitExpr(*Param.DefaultValue);
					}
				}
			}

			void EmitParameterCasts(const std::vector<FFunctionParam>& Params, const int Indent)
			{
				for (const FFunctionParam& Param : Params)
				{
					const auto Found = LocalPythonNames.find(Param.Name);
					const std::string ParamName = Found != LocalPythonNames.end()
					    ? Found->second
					    : PythonIdentifier(Param.Name);
					Out << Pad(Indent) << ParamName << " = _vs_cast("
					    << QuotePython(Param.bIsVariadic
					               ? "array<" + Param.TypeName + ">"
					               : Param.TypeName)
					    << ", " << (Param.bIsVariadic ? "_VsArray(" : "")
					    << ParamName << (Param.bIsVariadic ? ")" : "") << ")\n";
				}
			}

			void EmitFunctions()
			{
				for (const FFunctionDecl& Function : Program.Functions)
				{
					if (AttributeModule(Function.ModulePath) ||
					    (!Function.Body && Function.Name == "__std_bind_method"))
					{
						continue;
					}

					if (Function.bDeleted || !Function.Body)
					{
						continue;
					}
					ActiveTypeParameters.clear();
					ActiveTypeParameters.insert(Function.TypeParams.begin(), Function.TypeParams.end());
					CurrentTypeName.clear();
					CurrentFunctionName = Function.Name;
					CurrentFunctionModulePath = Function.ModulePath;
					ActiveModulePath = Function.ModulePath;
					ActiveNamespace = NamespaceOfSymbol(Function.Name);
					CurrentFields.clear();
					ResetLocalState();
					CurrentReturnType = Function.ReturnType;
					const std::string Name = FunctionPythonName(Function);
					if (!Function.TypeParams.empty())
					{
						Out << "@_vs_generic_function\n";
					}
					Out << "def " << Name << '(';
					EmitParameters(Function.Parameters, false);
					const bool bNeedsCallerModule = Function.Name == "__std_spawn" && Function.ModulePath.find("concurrent.vs") != std::string::npos;
					if (bNeedsCallerModule)
					{
						if (!Function.Parameters.empty())
						{
							Out << ", ";
						}
						Out << "___vs_caller_module="
						    << QuotePython(Program.EntryModulePath.empty()
						               ? "local"
						               : Program.EntryModulePath);
					}
					Out << "):\n";
					EmitGlobalDeclarations(*Function.Body, 1);
					EmitParameterCasts(Function.Parameters, 1);
					if (!Function.Body->DefinitionModulePath.empty())
					{
						ActiveModulePath = Function.Body->DefinitionModulePath;
						ActiveNamespace = Function.Body->DefinitionNamespace;
					}
					EmitBlockContents(*Function.Body, 1);
					Out << '\n';
					if (bFailed)
					{
						return;
					}
				}
				CurrentReturnType.clear();
				CurrentFunctionName.clear();
				CurrentFunctionModulePath.clear();
				ActiveModulePath.clear();
				ActiveNamespace.clear();
				ActiveTypeParameters.clear();
			}

			void EmitTypeRegistrations()
			{
				for (const FEnumDecl& Enum : Program.Enums)
				{
					Out << "_vs_register_type(" << QuotePython(Enum.Name) << ", "
					    << PythonIdentifier(Enum.Name) << ")\n";
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					Out << "_vs_register_type(" << QuotePython(Interface.Name) << ", "
					    << PythonIdentifier(Interface.Name) << ")\n";
				}
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (AttributeModule(Struct.ModulePath))
					{
						if (Struct.Name == "attribute")
						{
							Out << "_vs_register_type(\"attribute\", _VsAttribute)\n";
						}

						continue;
					}
					Out << "_vs_register_type(" << QuotePython(Struct.Name) << ", "
					    << PythonIdentifier(Struct.Name) << ")\n";
				}
				if (bHasStandardEvents)
				{
					Out << "_vs_register_type(\"delegate\", _VsDelegate)\n"
					    << "_vs_register_type(\"multicast_delegate\", _VsMulticastDelegate)\n";
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if (!(IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
					{
						Out << "_vs_register_type(" << QuotePython(Class.Name) << ", "
						    << PythonIdentifier(Class.Name) << ")\n";
					}
				}
				Out << '\n';
			}

			void EmitWorkerRegistrations()
			{
				for (const FFunctionDecl& Function : Program.Functions)
				{
					if (Function.bDeleted || !Function.Body || Function.ReturnType != "void" || Function.Parameters.size() != 1 || Function.Parameters[0].bIsVariadic || BaseType(ResolveAlias(Function.Parameters[0].TypeName)) != "channel")
					{
						continue;
					}
					Out << "_vs_register_worker(" << QuotePython(Function.Name) << ", "
					    << QuotePython(Function.ModulePath.empty() ? "local" : Function.ModulePath)
					    << ", " << (Function.bExported ? "True" : "False") << ", "
					    << QuotePython(Function.Parameters[0].TypeName) << ", "
					    << FunctionPythonName(Function) << ")\n";
				}
				Out << '\n';
			}

			void EmitGlobalDeclarations(const FBlockStmt& Body, const int Indent)
			{
				(void)Body;
				(void)Indent;
				// Script globals are routed through generated thread-local storage so
				// workers receive isolated VM-style state. No Python global statement is
				// needed (or valid) for those logical variables.
			}

			bool IsLocalInScopes(
			    const std::string& Name,
			    const std::vector<std::unordered_set<std::string>>& Scopes) const
			{
				for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It)
				{
					if (It->find(Name) != It->end())
					{
						return true;
					}
				}
				return false;
			}

			void CollectAssignedGlobalsExpr(
			    const FExpr* Expr,
			    const std::vector<std::unordered_set<std::string>>& Scopes,
			    std::vector<std::string>& OutNames) const
			{
				if (!Expr)
				{
					return;
				}
				switch (Expr->Kind)
				{
				case EExprKind::Unary:
					{
						CollectAssignedGlobalsExpr(
						    static_cast<const FUnaryExpr&>(*Expr).Operand.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::Binary:
					{
						const auto& Node = static_cast<const FBinaryExpr&>(*Expr);
						CollectAssignedGlobalsExpr(Node.Left.get(), Scopes, OutNames);
						CollectAssignedGlobalsExpr(Node.Right.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::Assign:
					{
						const auto& Node = static_cast<const FAssignExpr&>(*Expr);
						if (Node.Target && Node.Target->Kind == EExprKind::Identifier)
						{
							const std::string& Name =
							    static_cast<const FIdentifierExpr&>(*Node.Target).Name;
							if (GlobalNames.find(Name) != GlobalNames.end() && !IsLocalInScopes(Name, Scopes))
							{
								OutNames.push_back(Name);
							}
						}
						CollectAssignedGlobalsExpr(Node.Target.get(), Scopes, OutNames);
						CollectAssignedGlobalsExpr(Node.Value.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::Conditional:
					{
						const auto& Node = static_cast<const FConditionalExpr&>(*Expr);
						CollectAssignedGlobalsExpr(Node.Condition.get(), Scopes, OutNames);
						CollectAssignedGlobalsExpr(Node.ThenExpr.get(), Scopes, OutNames);
						CollectAssignedGlobalsExpr(Node.ElseExpr.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::Ref:
					{
						CollectAssignedGlobalsExpr(
						    static_cast<const FRefExpr&>(*Expr).Operand.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::Call:
					{
						const auto& Node = static_cast<const FCallExpr&>(*Expr);
						CollectAssignedGlobalsExpr(Node.CalleeExpr.get(), Scopes, OutNames);
						for (const FExpr* Arg : Node.GetArguments())
						{
							CollectAssignedGlobalsExpr(Arg, Scopes, OutNames);
						}
						return;
					}
				case EExprKind::MethodCall:
					{
						const auto& Node = static_cast<const FMethodCallExpr&>(*Expr);
						CollectAssignedGlobalsExpr(Node.Object.get(), Scopes, OutNames);
						for (const FExpr* Arg : Node.GetArguments())
						{
							CollectAssignedGlobalsExpr(Arg, Scopes, OutNames);
						}
						return;
					}
				case EExprKind::MemberAccess:
					{
						CollectAssignedGlobalsExpr(
						    static_cast<const FMemberAccessExpr&>(*Expr).Object.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::IndexAccess:
					{
						const auto& Node = static_cast<const FIndexAccessExpr&>(*Expr);
						CollectAssignedGlobalsExpr(Node.Object.get(), Scopes, OutNames);
						CollectAssignedGlobalsExpr(Node.Index.get(), Scopes, OutNames);
						return;
					}
				case EExprKind::ArrayInit:
					{
						for (const auto& Item : static_cast<const FArrayInitExpr&>(*Expr).Elements)
						{
							CollectAssignedGlobalsExpr(Item.get(), Scopes, OutNames);
						}
						return;
					}
				case EExprKind::MapInit:
					{
						for (const FMapInitEntry& Entry : static_cast<const FMapInitExpr&>(*Expr).Entries)
						{
							CollectAssignedGlobalsExpr(Entry.Key.get(), Scopes, OutNames);
							CollectAssignedGlobalsExpr(Entry.Value.get(), Scopes, OutNames);
						}
						return;
					}
				case EExprKind::Lambda:
					return;
				default:
					return;
				}
			}

			void CollectAssignedGlobalsBlock(
			    const FBlockStmt& Block,
			    std::vector<std::unordered_set<std::string>>& Scopes,
			    std::vector<std::string>& OutNames,
			    const bool bPushScope) const
			{
				if (bPushScope)
				{
					Scopes.emplace_back();
				}
				for (const auto& Child : Block.Statements)
				{
					if (Child)
					{
						CollectAssignedGlobalsStmt(*Child, Scopes, OutNames);
					}
				}
				if (bPushScope)
				{
					Scopes.pop_back();
				}
			}

			void CollectAssignedGlobalsStmt(
			    const FStmt& Stmt,
			    std::vector<std::unordered_set<std::string>>& Scopes,
			    std::vector<std::string>& OutNames) const
			{
				switch (Stmt.Kind)
				{
				case EStmtKind::Expr:
					{
						CollectAssignedGlobalsExpr(
						    static_cast<const FExprStmt&>(Stmt).Expression.get(), Scopes, OutNames);
						return;
					}
				case EStmtKind::Block:
					{
						CollectAssignedGlobalsBlock(
						    static_cast<const FBlockStmt&>(Stmt), Scopes, OutNames, true);
						return;
					}
				case EStmtKind::VarDeclGroup:
					{
						for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(Stmt).Declarations)
						{
							if (Declaration)
							{
								CollectAssignedGlobalsStmt(*Declaration, Scopes, OutNames);
							}
						}
						return;
					}
				case EStmtKind::VarDecl:
					{
						const auto& Node = static_cast<const FVarDeclStmt&>(Stmt);
						CollectAssignedGlobalsExpr(Node.Initializer.get(), Scopes, OutNames);
						Scopes.back().insert(Node.Name);
						return;
					}
				case EStmtKind::Return:
					{
						CollectAssignedGlobalsExpr(
						    static_cast<const FReturnStmt&>(Stmt).Value.get(), Scopes, OutNames);
						return;
					}
				case EStmtKind::If:
					{
						const auto& Node = static_cast<const FIfStmt&>(Stmt);
						CollectAssignedGlobalsExpr(Node.Condition.get(), Scopes, OutNames);
						if (Node.ThenBranch)
						{
							CollectAssignedGlobalsBlock(
							    *Node.ThenBranch, Scopes, OutNames, true);
						}
						if (Node.ElseBranch)
						{
							CollectAssignedGlobalsBlock(
							    *Node.ElseBranch, Scopes, OutNames, true);
						}
						return;
					}
				case EStmtKind::While:
					{
						const auto& Node = static_cast<const FWhileStmt&>(Stmt);
						CollectAssignedGlobalsExpr(Node.Condition.get(), Scopes, OutNames);
						if (Node.Body)
						{
							CollectAssignedGlobalsBlock(*Node.Body, Scopes, OutNames, true);
						}
						return;
					}
				case EStmtKind::For:
					{
						const auto& Node = static_cast<const FForStmt&>(Stmt);
						Scopes.emplace_back();
						if (Node.Init)
						{
							CollectAssignedGlobalsStmt(*Node.Init, Scopes, OutNames);
						}
						CollectAssignedGlobalsExpr(Node.Condition.get(), Scopes, OutNames);
						if (Node.Body)
						{
							CollectAssignedGlobalsBlock(*Node.Body, Scopes, OutNames, true);
						}
						CollectAssignedGlobalsExpr(Node.Step.get(), Scopes, OutNames);
						Scopes.pop_back();
						return;
					}
				case EStmtKind::ForEach:
					{
						const auto& Node = static_cast<const FForEachStmt&>(Stmt);
						CollectAssignedGlobalsExpr(Node.Collection.get(), Scopes, OutNames);
						Scopes.emplace_back();
						Scopes.back().insert(Node.ElementName);
						if (Node.bHasKeyBinding)
						{
							Scopes.back().insert(Node.KeyName);
						}
						if (Node.Body)
						{
							CollectAssignedGlobalsBlock(*Node.Body, Scopes, OutNames, false);
						}
						Scopes.pop_back();
						return;
					}
				case EStmtKind::Try:
					{
						const auto& Node = static_cast<const FTryStmt&>(Stmt);
						if (Node.TryBlock)
						{
							CollectAssignedGlobalsBlock(*Node.TryBlock, Scopes, OutNames, true);
						}
						for (const FCatchClause& Catch : Node.Catches)
						{
							Scopes.emplace_back();
							if (!Catch.Name.empty())
							{
								Scopes.back().insert(Catch.Name);
							}
							if (Catch.Body)
							{
								CollectAssignedGlobalsBlock(*Catch.Body, Scopes, OutNames, false);
							}
							Scopes.pop_back();
						}
						if (Node.FinallyBlock)
						{
							CollectAssignedGlobalsBlock(
							    *Node.FinallyBlock, Scopes, OutNames, true);
						}
						return;
					}
				case EStmtKind::Throw:
					{
						CollectAssignedGlobalsExpr(
						    static_cast<const FThrowStmt&>(Stmt).Value.get(), Scopes, OutNames);
						return;
					}
				case EStmtKind::Switch:
					{
						const auto& Node = static_cast<const FSwitchStmt&>(Stmt);
						CollectAssignedGlobalsExpr(Node.Discriminant.get(), Scopes, OutNames);
						for (const FSwitchCase& Case : Node.Cases)
						{
							for (const auto& Label : Case.Labels)
							{
								CollectAssignedGlobalsExpr(Label.get(), Scopes, OutNames);
							}
							if (Case.Body)
							{
								CollectAssignedGlobalsBlock(*Case.Body, Scopes, OutNames, true);
							}
						}
						return;
					}
				default:
					return;
				}
			}

