// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			static std::string Pad(const int Indent)
			{
				return std::string(static_cast<std::size_t>(Indent), '\t');
			}

			bool AttributeModule(const std::string& Path) const
			{
				return StandardLibrary::IsAttributeImplementationModule(Program, Path);
			}

			bool HasStandardAttribute() const
			{
				for (const auto& D : Program.Structs)
				{
					if (D.Name == "attribute" && AttributeModule(D.ModulePath)) return true;
				}

				return false;
			}

			bool IsMethodBindingFactoryCall(const FCallExpr& Call) const
			{
				if (Call.TypeArgs.empty()) return false;
				if (FindMethodBindingCodegenInfo(MethodBindings, Call.Location)) return true;
				return std::any_of(Program.Functions.begin(), Program.Functions.end(),
				    [&](const auto& D)
				{
					return D.Name == Call.Callee && StandardLibrary::IsMethodBindingFactoryDeclaration(D);
				});
			}

			bool IsWeakAttributeFactoryCall(const FCallExpr& Call) const
			{
				return Call.Callee == "__std_make_weak_attribute" && !Call.TypeArgs.empty() &&
				    std::any_of(Program.Functions.begin(), Program.Functions.end(),
				        [&](const auto& D)
				{
					return D.Name == Call.Callee && AttributeModule(D.ModulePath);
				});
			}

			static bool IsStandardEventClass(const FClassDecl& Class)
			{
				if (Class.Name != "delegate" && Class.Name != "multicast_delegate")
				{
					return false;
				}
				std::string ModulePath = Class.ModulePath;
				std::replace(ModulePath.begin(), ModulePath.end(), '\\', '/');
				constexpr std::string_view StandardPath = "/stdlib/delegate.vs";
				return ModulePath == "stdlib/delegate.vs" || (ModulePath.size() >= StandardPath.size() && ModulePath.compare(ModulePath.size() - StandardPath.size(), StandardPath.size(), StandardPath) == 0);
			}

			FLocalState SaveLocalState() const
			{
				return {LocalNames, LocalTypes, LocalPythonNames};
			}

			void RestoreLocalState(FLocalState State)
			{
				LocalNames = std::move(State.Names);
				LocalTypes = std::move(State.Types);
				LocalPythonNames = std::move(State.PythonNames);
			}

			void ResetLocalState()
			{
				LocalNames.clear();
				LocalTypes.clear();
				LocalPythonNames.clear();
				UsedPythonLocalNames.clear();
			}

			std::string DeclareLocal(const std::string& Name, const std::string& TypeName)
			{
				const std::string Preferred = PythonIdentifier(Name);
				std::string Emitted = Preferred;
				if (GlobalNames.find(Name) != GlobalNames.end() || UsedPythonLocalNames.find(Emitted) != UsedPythonLocalNames.end())
				{
					do
					{
						Emitted = "___vs_local_" + std::to_string(NextTempId++) + "_" + Preferred;
					}
					while (UsedPythonLocalNames.find(Emitted) != UsedPythonLocalNames.end());
				}
				UsedPythonLocalNames.insert(Emitted);
				LocalNames.insert(Name);
				LocalTypes[Name] = TypeName;
				LocalPythonNames[Name] = Emitted;
				return Emitted;
			}

			void Fail(const std::string& Message, const FSourceLocation& Location = {})
			{
				if (bFailed)
				{
					return;
				}
				bFailed = true;
				std::ostringstream Text;
				if (!Location.FileLabel.empty())
				{
					Text << Location.FileLabel << ':' << Location.Line << ':' << Location.Column << ": ";
				}
				Text << "Python AOT: " << Message;
				Error = Text.str();
			}

			std::string ResolveAlias(std::string TypeName) const
			{
				TypeName = std::string(Runtime::StripAllConstQualifiers(TypeName));
				std::unordered_set<std::string> Seen;
				while (Seen.insert(TypeName).second)
				{
					const auto It = Aliases.find(TypeName);
					if (It == Aliases.end())
					{
						break;
					}
					TypeName = std::string(Runtime::StripAllConstQualifiers(It->second));
				}
				return TypeName;
			}

			static std::string BaseType(std::string TypeName)
			{
				TypeName.erase(std::remove_if(TypeName.begin(), TypeName.end(),
				                   [](const char Char)
				{
					return Char == '&';
				}),
				    TypeName.end());
				while (TypeName.rfind("const ", 0) == 0)
				{
					TypeName.erase(0, 6);
				}
				while (TypeName.size() >= 6 && TypeName.compare(TypeName.size() - 6, 6, " const") == 0)
				{
					TypeName.resize(TypeName.size() - 6);
				}
				const std::size_t Generic = TypeName.find('<');
				if (Generic != std::string::npos)
				{
					TypeName.resize(Generic);
				}
				if (TypeName.size() >= 2 && TypeName.compare(TypeName.size() - 2, 2, "[]") == 0)
				{
					return "array";
				}
				return TypeName;
			}

			bool ValidateTypeParameters(
			    const std::vector<std::string>& TypeParameters,
			    const std::string& Kind,
			    const std::string& Name,
			    const FSourceLocation& Location,
			    const bool bAllowStandardConcurrentType = false)
			{
				if (!TypeParameters.empty() && Kind != "function" && !bAllowStandardConcurrentType)
				{
					Fail("open generic " + Kind + " '" + Name + "' is not supported yet", Location);
					return false;
				}
				// Python's runtime types are dynamic. The standard concurrent task wrappers
				// intentionally share one generated class; their T-dependent storage and
				// casts remain inside compile-checked generic functions.
				return true;
			}

			static std::string NormalizeSymbolName(std::string Name)
			{
				if (Name.rfind("::", 0) == 0)
				{
					Name.erase(0, 2);
				}
				for (std::size_t Pos = 0;
				    (Pos = Name.find("::", Pos)) != std::string::npos;)
				{
					Name.replace(Pos, 2, ".");
					++Pos;
				}
				return Name;
			}

			static std::string NamespaceOfSymbol(std::string Name)
			{
				Name = NormalizeSymbolName(std::move(Name));
				const std::size_t Generic = Name.find('<');
				if (Generic != std::string::npos)
				{
					Name.resize(Generic);
				}
				const std::size_t Dot = Name.rfind('.');
				return Dot == std::string::npos ? std::string{} : Name.substr(0, Dot);
			}

			bool NamespaceExists(const std::string& Name) const
			{
				if (Name.empty())
				{
					return false;
				}
				if (std::any_of(Program.Namespaces.begin(), Program.Namespaces.end(),
				        [&](const FNamespaceDecl& Decl)
				{
					return Decl.Name == Name;
				}))
				{
					return true;
				}
				const std::string Prefix = Name + ".";
				const auto HasPrefix = [&](const std::string& Symbol)
				{
					return Symbol.rfind(Prefix, 0) == 0;
				};
				for (const FStructDecl& Decl : Program.Structs)
				{
					if (HasPrefix(Decl.Name))
					{
						return true;
					}
				}
				for (const FClassDecl& Decl : Program.Classes)
				{
					if (HasPrefix(Decl.Name))
					{
						return true;
					}
				}
				for (const FInterfaceDecl& Decl : Program.Interfaces)
				{
					if (HasPrefix(Decl.Name))
					{
						return true;
					}
				}
				for (const FEnumDecl& Decl : Program.Enums)
				{
					if (HasPrefix(Decl.Name))
					{
						return true;
					}
				}
				for (const FTypeAliasDecl& Decl : Program.TypeAliases)
				{
					if (HasPrefix(Decl.Name))
					{
						return true;
					}
				}
				for (const FFunctionDecl& Decl : Program.Functions)
				{
					if (HasPrefix(Decl.Name))
					{
						return true;
					}
				}
				for (const FVarDeclStmt* Global : GlobalDeclarations)
				{
					if (HasPrefix(Global->Name))
					{
						return true;
					}
				}
				return false;
			}

			bool IsSymbolVisible(
			    const std::string& SymbolModulePath,
			    const bool bExported) const
			{
				if (SymbolModulePath == ActiveModulePath || SymbolModulePath.empty() || ActiveModulePath.empty() || (Program.ProjectVisibleModulePaths.find(SymbolModulePath) != Program.ProjectVisibleModulePaths.end() && Program.ProjectVisibleModulePaths.find(ActiveModulePath) != Program.ProjectVisibleModulePaths.end()))
				{
					return true;
				}
				if (!bExported)
				{
					return false;
				}
				std::unordered_set<std::string> Visible{ActiveModulePath};
				std::vector<std::string> Queue;
				for (const FImportDecl& Import : Program.Imports)
				{
					if (Import.ImporterModulePath == ActiveModulePath && !Import.ResolvedPath.empty())
					{
						Visible.insert(Import.ResolvedPath);
						Queue.push_back(Import.ResolvedPath);
					}
				}
				std::unordered_set<std::string> Visited;
				while (!Queue.empty())
				{
					std::string Current = std::move(Queue.back());
					Queue.pop_back();
					if (!Visited.insert(Current).second)
					{
						continue;
					}
					for (const FImportDecl& Import : Program.Imports)
					{
						if (Import.bReExport && Import.ImporterModulePath == Current && !Import.ResolvedPath.empty())
						{
							Visible.insert(Import.ResolvedPath);
							Queue.push_back(Import.ResolvedPath);
						}
					}
				}
				return Visible.find(SymbolModulePath) != Visible.end();
			}

			std::vector<std::string> BuildSymbolLookupNames(
			    std::string Name,
			    const FSourceLocation* const ReferenceLocation = nullptr) const
			{
				if (Name.empty())
				{
					return {};
				}
				const bool bQualified = Name.rfind("::", 0) == 0 || Name.find('.') != std::string::npos || Name.find("::") != std::string::npos || Name.find('\x1F') != std::string::npos;
				Name = NormalizeSymbolName(std::move(Name));
				if (bQualified)
				{
					return {Name};
				}
				std::vector<std::string> Result;
				const auto Add = [&](const std::string& Candidate)
				{
					if (std::find(Result.begin(), Result.end(), Candidate) == Result.end())
					{
						Result.push_back(Candidate);
					}
				};
				std::string Scope = ActiveNamespace;
				while (!Scope.empty())
				{
					Add(Scope + "." + Name);
					const std::size_t Dot = Scope.rfind('.');
					Scope = Dot == std::string::npos ? std::string{} : Scope.substr(0, Dot);
				}
				Add(Name);
				for (const FUsingNamespaceDecl& Directive : Program.UsingNamespaces)
				{
					if (Directive.ModulePath != ActiveModulePath || (!Directive.ScopeNamespace.empty() && ActiveNamespace != Directive.ScopeNamespace && ActiveNamespace.rfind(Directive.ScopeNamespace + ".", 0) != 0))
					{
						continue;
					}
					const auto LookupLocation = ReferenceLocation ? ResolveProgramLookupLocation(&Program, *ReferenceLocation) : FSourceLocation{};
					if (ReferenceLocation && !LookupLocation.FileLabel.empty() && (LookupLocation.Line < Directive.Location.Line || (LookupLocation.Line == Directive.Location.Line && LookupLocation.Column < Directive.Location.Column)))
					{
						continue;
					}
					const bool bRoot = Directive.NamespaceName.rfind("::", 0) == 0;
					std::string DirectiveScope = bRoot ? std::string{} : Directive.ScopeNamespace;
					for (;;)
					{
						const std::string DirectiveName = NormalizeSymbolName(Directive.NamespaceName);
						const std::string Target = DirectiveScope.empty()
						    ? DirectiveName
						    : DirectiveScope + "." + DirectiveName;
						if (NamespaceExists(Target))
						{
							Add(Target + "." + Name);
							break;
						}
						if (DirectiveScope.empty())
						{
							break;
						}
						const std::size_t Dot = DirectiveScope.rfind('.');
						DirectiveScope = Dot == std::string::npos
						    ? std::string{}
						    : DirectiveScope.substr(0, Dot);
					}
				}
				return Result;
			}

			std::string ResolveTypeSymbol(
			    const std::string& Name,
			    const FSourceLocation* const Location = nullptr) const
			{
				for (const std::string& Candidate : BuildSymbolLookupNames(Name, Location))
				{
					const std::string Type = BaseType(ResolveAlias(Candidate));
					if (TypeNames.find(Type) != TypeNames.end()) return Type;
				}
				return {};
			}

			const FVarDeclStmt* ResolveGlobal(
			    const std::string& Name,
			    const FSourceLocation* const ReferenceLocation = nullptr) const
			{
				for (const std::string& Candidate : BuildSymbolLookupNames(Name, ReferenceLocation))
				{
					const FVarDeclStmt* Selected = nullptr;
					for (const FVarDeclStmt* Declaration : GlobalDeclarations)
					{
						const auto& Global = *Declaration;
						const std::string ModulePath = !Global.ModulePath.empty()
						    ? Global.ModulePath
						    : std::string(Global.Location.FileLabel);
						if (Global.Name != Candidate || !IsSymbolVisible(ModulePath, Global.bExported))
						{
							continue;
						}
						if (ModulePath == ActiveModulePath)
						{
							return &Global;
						}
						if (!Selected)
						{
							Selected = &Global;
						}
					}
					if (Selected)
					{
						return Selected;
					}
				}
				return nullptr;
			}

			const FFunctionDecl* ResolveFunction(
			    const std::string& Name,
			    const FSourceLocation* const ReferenceLocation = nullptr) const
			{
				for (const std::string& Candidate : BuildSymbolLookupNames(Name, ReferenceLocation))
				{
					const FFunctionDecl* Selected = nullptr;
					for (const FFunctionDecl& Function : Program.Functions)
					{
						if (Function.Name != Candidate || Function.bDeleted || !Function.Body || !IsSymbolVisible(Function.ModulePath, Function.bExported))
						{
							continue;
						}
						if (Function.ModulePath == ActiveModulePath)
						{
							return &Function;
						}
						if (!Selected)
						{
							Selected = &Function;
						}
					}
					if (Selected)
					{
						return Selected;
					}
				}
				return nullptr;
			}

			static std::string GlobalStorageName(const FVarDeclStmt& Global)
			{
				std::string Identity = Global.Name;
				std::string ModulePath = !Global.ModulePath.empty()
				    ? Global.ModulePath
				    : std::string(Global.Location.FileLabel);
				if (!ModulePath.empty())
				{
					std::replace(ModulePath.begin(), ModulePath.end(), '\\', '/');
					Identity += '\x1F';
					Identity += ModulePath;
				}
				// This is a dictionary key, not emitted Python syntax. Preserve the full
				// identity so distinct module paths cannot collide through identifier
				// sanitization (for example ':' and '.' both flattening to underscores).
				return Identity;
			}

			static std::string FunctionIdentity(const FFunctionDecl& Function)
			{
				std::string Identity = Function.Name;
				if (!Function.ModulePath.empty())
				{
					std::string ModulePath = Function.ModulePath;
					std::replace(ModulePath.begin(), ModulePath.end(), '\\', '/');
					Identity += '\x1F';
					Identity += ModulePath;
				}
				return Identity;
			}

			static std::string FunctionSymbolLabel(const FFunctionDecl& Function)
			{
				if (Function.ModulePath.empty())
				{
					return Function.Name;
				}
				return Function.Name + " [" + Function.ModulePath + "]";
			}

			static std::string HexIdentity(const std::string_view Identity)
			{
				static constexpr char Digits[] = "0123456789abcdef";
				std::string Result;
				Result.reserve(Identity.size() * 2);
				for (const unsigned char Byte : Identity)
				{
					Result.push_back(Digits[Byte >> 4]);
					Result.push_back(Digits[Byte & 0x0F]);
				}
				return Result;
			}

			static std::string FunctionPythonName(const FFunctionDecl& Function)
			{
				if (Function.Name == "main")
				{
					return "_vs_script_main";
				}
				if (Function.bExported || Function.ModulePath.empty())
				{
					return PythonIdentifier(Function.Name);
				}
				return "VSP_PrivateFunction_" + HexIdentity(FunctionIdentity(Function));
			}

			bool IsSuperReceiver(const FExpr& Expr) const
			{
				if (CurrentTypeName.empty() || Expr.Kind != EExprKind::Identifier) return false;
				const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
				return Name == "Super" && LocalNames.find(Name) == LocalNames.end() && CurrentFields.find(Name) == CurrentFields.end() && CurrentStaticFields.find(Name) == CurrentStaticFields.end() && ResolveGlobal(Name, &Expr.Location) == nullptr && TypeNames.find(BaseType(ResolveAlias(Name))) == TypeNames.end();
			}

			bool TryExtractNamespaceReceiver(const FExpr& Expr, std::string& OutName) const
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
					if (IsSuperReceiver(Expr) || LocalNames.find(Name) != LocalNames.end() || CurrentFields.find(Name) != CurrentFields.end() || CurrentStaticFields.find(Name) != CurrentStaticFields.end() || ResolveGlobal(Name, &Expr.Location) != nullptr)
					{
						return false;
					}
					OutName = NormalizeSymbolName(Name);
					return true;
				}
				if (Expr.Kind != EExprKind::MemberAccess)
				{
					return false;
				}
				const auto& Access = static_cast<const FMemberAccessExpr&>(Expr);
				if (!Access.Object || !TryExtractNamespaceReceiver(*Access.Object, OutName))
				{
					return false;
				}
				OutName += "." + Access.Member;
				return true;
			}

			bool TryBuildNamespaceMemberName(
			    const FExpr& Receiver,
			    const std::string& Member,
			    std::string& OutName) const
			{
				std::string ReceiverName;
				if (!TryExtractNamespaceReceiver(Receiver, ReceiverName) || !NamespaceExists(ReceiverName))
				{
					return false;
				}
				OutName = ReceiverName + "." + Member;
				return true;
			}

			static std::string FunctionValueReturnType(const std::string& TypeName)
			{
				if (TypeName.rfind("fn(", 0) != 0 && TypeName.rfind("function(", 0) != 0)
				{
					return {};
				}
				const std::size_t Open = TypeName.find('(');
				int Depth = 0;
				for (std::size_t Index = Open; Index < TypeName.size(); ++Index)
				{
					if (TypeName[Index] == '(')
					{
						++Depth;
					}
					else if (TypeName[Index] == ')' && --Depth == 0)
					{
						const std::size_t Arrow = TypeName.find("->", Index + 1);
						if (Arrow == std::string::npos)
						{
							return {};
						}
						return TypeName.substr(Arrow + 2);
					}
				}
				return {};
			}

			bool IsSupportedTypeName(const std::string& SourceTypeName) const
			{
				const std::string TypeName = ResolveAlias(SourceTypeName);
				const std::string Base = BaseType(TypeName);
				// Function values are ordinary Python callables in generated output. Source
				// lambdas remain deliberately rejected below, but references to declared
				// functions can safely be stored in locals, fields, and globals.
				if (TypeName.rfind("fn(", 0) == 0 || TypeName.rfind("function(", 0) == 0)
				{
					return true;
				}
				if (ActiveTypeParameters.find(Base) != ActiveTypeParameters.end())
				{
					return true;
				}
				static const std::unordered_set<std::string> Scalars = {
				    "void",
				    "bool",
				    "char",
				    "float",
				    "double",
				    "string",
				    "wstring",
				    "int",
				    "signed",
				    "signed int",
				    "short",
				    "signed short",
				    "long",
				    "signed long",
				    "signed char",
				    "unsigned char",
				    "unsigned short",
				    "int8",
				    "int16",
				    "int32",
				    "int64",
				    "uint8",
				    "uint16",
				    "uint32",
				    "uint64",
				    "unsigned",
				    "unsigned int",
				    "unsigned long",
				};
				if (Scalars.find(Base) != Scalars.end() || TypeNames.find(Base) != TypeNames.end()
				    || (bHasStandardEvents && (Base == "std.delegate" || Base == "std::delegate"
				        || Base == "std.multicast_delegate" || Base == "std::multicast_delegate")))
				{
					return true;
				}
				const std::vector<std::string> Args = TypeArguments(TypeName);
				std::size_t Expected = 0;
				if (Base == "array" || Base == "set" || Base == "deque" || Base == "queue" || Base == "stack" || Base == "optional")
				{
					Expected = 1;
				}
				else if (Base == "channel")
				{
					Expected = 1;
				}
				else if (Base == "map" || Base == "ordered_map" || Base == "pair" || Base == "std.pair" || Base == "std::pair")
				{
					Expected = 2;
				}
				else
				{
					return false;
				}
				// C-style array spellings such as string[] do not expose angle-bracket args.
				if (Base == "array" && Args.empty() && TypeName.size() >= 2 && TypeName.compare(TypeName.size() - 2, 2, "[]") == 0)
				{
					return true;
				}
				if (Args.size() != Expected)
				{
					return false;
				}
				for (const std::string& Arg : Args)
				{
					if (!IsSupportedTypeName(Arg))
					{
						return false;
					}
				}
				return true;
			}

			bool ValidateSupportedType(
			    const std::string& TypeName,
			    const std::string& Context,
			    const FSourceLocation& Location)
			{
				if (IsSupportedTypeName(TypeName))
				{
					return true;
				}
				Fail("type '" + TypeName + "' used by " + Context + " is not supported in standalone Python output", Location);
				return false;
			}

			bool ValidateParams(
			    const std::vector<FFunctionParam>& Params,
			    const FSourceLocation& Location)
			{
				for (const FFunctionParam& Param : Params)
				{
					if (!ValidateSupportedType(
					        Param.TypeName, "parameter '" + Param.Name + "'", Location))
					{
						return false;
					}
					if (Param.bIsRef)
					{
						Fail("ref/out parameter '" + Param.Name + "' is not supported yet", Location);
						return false;
					}
				}
				return true;
			}

			bool ValidateProgram()
			{
				std::unordered_map<std::string, std::string> EmittedSymbols;
				auto AddEmittedSymbol = [&](const std::string& SourceName,
				                            const std::string& PythonName, const FSourceLocation& Location) -> bool
				{
					if (PythonName.rfind("_vs", 0) == 0 || PythonName.rfind("___vs", 0) == 0)
					{
						Fail("declaration '" + SourceName + "' uses a reserved Python AOT name", Location);
						return false;
					}
					const auto Existing = EmittedSymbols.find(PythonName);
					if (Existing != EmittedSymbols.end() && Existing->second != SourceName)
					{
						Fail("declarations '" + Existing->second + "' and '" + SourceName + "' map to the same Python symbol", Location);
						return false;
					}
					EmittedSymbols[PythonName] = SourceName;
					return true;
				};
				std::unordered_set<std::string> DeclaredTypeNames;
				std::unordered_set<std::string> DeclaredStandardEventNames;
				auto AddTypeSymbol = [&](const std::string& Name, const FSourceLocation& Location) -> bool
				{
					if (!DeclaredTypeNames.insert(Name).second)
					{
						Fail("duplicate flattened type name '" + Name + "' is not supported", Location);
						return false;
					}
					return AddEmittedSymbol(Name, PythonIdentifier(Name), Location);
				};
				for (const FEnumDecl& Enum : Program.Enums)
				{
					if (!AddTypeSymbol(Enum.Name, Enum.Location))
					{
						return false;
					}
					if (!Enum.bScoped)
					{
						for (const FEnumMemberDecl& Member : Enum.Members)
						{
							if (!AddEmittedSymbol(Member.Name, PythonIdentifier(Member.Name), Member.Location))
							{
								return false;
							}
						}
					}
				}
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (!AddTypeSymbol(Struct.Name, Struct.Location))
					{
						return false;
					}
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if ((IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
					{
						if (DeclaredStandardEventNames.insert(Class.Name).second && !AddTypeSymbol(Class.Name, Class.Location))
						{
							return false;
						}
						continue;
					}
					if (!AddTypeSymbol(Class.Name, Class.Location))
					{
						return false;
					}
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					if (!AddTypeSymbol(Interface.Name, Interface.Location))
					{
						return false;
					}
				}
				for (const FVarDeclStmt* Declaration : GlobalDeclarations)
				{
					const auto& Global = *Declaration;
					if (!AddEmittedSymbol(
					        Global.Name, GlobalStorageName(Global), Global.Location))
					{
						return false;
					}
				}
				std::unordered_map<std::string, const FFunctionDecl*> FunctionNames;
				for (const FFunctionDecl& Function : Program.Functions)
				{
					if (AttributeModule(Function.ModulePath) ||
					    (!Function.Body && Function.Name == "__std_bind_method"))
					{
						continue;
					}

					ActiveTypeParameters.clear();
					ActiveTypeParameters.insert(Function.TypeParams.begin(), Function.TypeParams.end());
					if (Function.bPrecompiledPackage)
					{
						Fail("precompiled package functions cannot be emitted as standalone Python", Function.Location);
						return false;
					}
					if (!ValidateSupportedType(
					        Function.ReturnType, "function '" + Function.Name + "'", Function.Location) ||
					    !ValidateTypeParameters(Function.TypeParams, "function", Function.Name, Function.Location) || !ValidateParams(Function.Parameters, Function.Location))
					{
						return false;
					}
					if (!Function.bDeleted && Function.Body)
					{
						const std::string PythonName = FunctionPythonName(Function);
						if (Function.Name != "main" && !AddEmittedSymbol(FunctionSymbolLabel(Function), PythonName, Function.Location))
						{
							return false;
						}
						if (!FunctionNames.emplace(FunctionIdentity(Function), &Function).second)
						{
							Fail("overloaded free function '" + Function.Name + "' is not supported yet", Function.Location);
							return false;
						}
					}
					if (Function.Name == "main" && !Function.bDeleted && Function.Body)
					{
						const bool bEntry = Program.EntryModulePath.empty() || Function.ModulePath == Program.EntryModulePath;
						if (!bEntry)
						{
							Fail("an imported main() is not supported", Function.Location);
							return false;
						}
						if (MainFunction)
						{
							Fail("multiple entry main() declarations", Function.Location);
							return false;
						}
						MainFunction = &Function;
					}
				}
				ActiveTypeParameters.clear();
				if (!MainFunction)
				{
					Fail("requires void/int main() or main(string[] args) in the entry module");
					return false;
				}
				if (MainFunction->Parameters.size() > 1 || (MainFunction->Parameters.size() == 1 && BaseType(ResolveAlias(MainFunction->Parameters[0].TypeName)) != "array"))
				{
					Fail("main must take no parameters or one string[] parameter", MainFunction->Location);
					return false;
				}
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (AttributeModule(Struct.ModulePath))
					{
						continue;
					}

					ActiveTypeParameters.clear();
					ActiveTypeParameters.insert(Struct.TypeParams.begin(), Struct.TypeParams.end());
					if (Struct.bPrecompiledPackage || !ValidateTypeParameters(Struct.TypeParams, "struct", Struct.Name, Struct.Location))
					{
						if (!bFailed)
						{
							Fail("precompiled package structs cannot be emitted as standalone Python", Struct.Location);
						}
						return false;
					}
					for (const FFieldDecl& Field : Struct.Fields)
					{
						if (!ValidateSupportedType(Field.TypeName,
						        "field '" + Struct.Name + "." + Field.Name + "'", Field.Location))
						{
							return false;
						}
					}
					if (!ValidateTypeMembers(Struct.Methods, Struct.Constructors, Struct.Destructor.get(), Struct.Name))
					{
						return false;
					}
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if ((IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
					{
						continue;
					}
					ActiveTypeParameters.clear();
					ActiveTypeParameters.insert(Class.TypeParams.begin(), Class.TypeParams.end());
					const bool bStandardConcurrentType =
					    (Class.Name == "task" || Class.Name == "task_group") && Class.ModulePath.find("concurrent.vs") != std::string::npos;
					if (Class.bPrecompiledPackage || !ValidateTypeParameters(Class.TypeParams, "class", Class.Name, Class.Location, bStandardConcurrentType))
					{
						if (!bFailed)
						{
							Fail("precompiled package classes cannot be emitted as standalone Python", Class.Location);
						}
						return false;
					}
					if (Class.BaseTypeNames.size() > 1)
					{
						Fail("multiple concrete class bases are not supported because Python MRO cannot preserve VeroScript constructor order", Class.Location);
						return false;
					}
					if (Class.ClassDefaults)
					{
						Fail("class-default blocks are not supported in standalone Python output", Class.Location);
						return false;
					}
					for (const FFieldDecl& Field : Class.Fields)
					{
						if (!ValidateSupportedType(Field.TypeName,
						        "field '" + Class.Name + "." + Field.Name + "'", Field.Location))
						{
							return false;
						}
					}
					if (!ValidateTypeMembers(Class.Methods, Class.Constructors, Class.Destructor.get(), Class.Name))
					{
						return false;
					}
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					ActiveTypeParameters.clear();
					ActiveTypeParameters.insert(
					    Interface.TypeParams.begin(), Interface.TypeParams.end());
					if (Interface.bPrecompiledPackage || !ValidateTypeParameters(Interface.TypeParams, "interface", Interface.Name, Interface.Location))
					{
						if (!bFailed)
						{
							Fail("precompiled package interfaces cannot be emitted as standalone Python", Interface.Location);
						}
						return false;
					}
					for (const FFieldDecl& Field : Interface.Fields)
					{
						if (!ValidateSupportedType(Field.TypeName,
						        "field '" + Interface.Name + "." + Field.Name + "'", Field.Location))
						{
							return false;
						}
					}
					std::vector<FConstructorDecl> Empty;
					if (!ValidateTypeMembers(Interface.Methods, Empty, nullptr, Interface.Name))
					{
						return false;
					}
				}
				ActiveTypeParameters.clear();
				return true;
			}

			bool ValidateTypeMembers(
			    const std::vector<FMethodDecl>& Methods,
			    const std::vector<FConstructorDecl>& Constructors,
			    const FDestructorDecl* Destructor,
			    const std::string& TypeName)
			{
				std::unordered_set<std::string> Names;
				for (const FMethodDecl& Method : Methods)
				{
					if (!ValidateSupportedType(
					        Method.ReturnType, "method '" + TypeName + "." + Method.Name + "'", Method.Location))
					{
						return false;
					}
					if (Method.Name.find("operator") != std::string::npos && Method.Name != "operator<")
					{
						Fail("operator methods are not supported yet", Method.Location);
						return false;
					}
					if (!Method.bDeleted && !Names.insert(Method.Name).second)
					{
						Fail("overloaded method '" + TypeName + "." + Method.Name + "' is not supported yet", Method.Location);
						return false;
					}
					if (!ValidateParams(Method.Parameters, Method.Location))
					{
						return false;
					}
				}
				std::unordered_set<std::size_t> ConstructorArities;
				for (const FConstructorDecl& Constructor : Constructors)
				{
					if (Constructor.bDeleted)
					{
						continue;
					}
					if (!ValidateParams(Constructor.Parameters, Constructor.Location))
					{
						return false;
					}
					std::size_t Minimum = Constructor.Parameters.size();
					while (Minimum > 0 && Constructor.Parameters[Minimum - 1].DefaultValue)
					{
						--Minimum;
					}
					for (std::size_t Arity = Minimum; Arity <= Constructor.Parameters.size(); ++Arity)
					{
						if (!ConstructorArities.insert(Arity).second)
						{
							Fail("constructors of '" + TypeName + "' overlap at the same argument count", Constructor.Location);
							return false;
						}
					}
				}
				if (Destructor && Destructor->Body)
				{
					Fail("user destructor bodies are not supported yet", Destructor->Location);
					return false;
				}
				return true;
			}

