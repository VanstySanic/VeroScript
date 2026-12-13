// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			void IndexAliases()
			{
				if (HostBindings)
				{
					for (const FHostTypeDesc& Type : HostBindings->GetTypes())
					{
						HostTypes.emplace(CanonicalSymbol(Type.Name), &Type);
					}
				}
				for (const FTypeAliasDecl& Alias : Program->TypeAliases)
				{
					if (Alias.Scope.bLocal || !ShouldEmit(Alias.ModulePath))
					{
						continue;
					}
					if (!TypeAliases.emplace(Alias.Name, Alias.TypeName).second)
					{
						Fail("type alias '" + Alias.Name + "' appears more than once across modules; rename one",
						    Alias.Location);
						return;
					}
				}
				for (const FFunctionDecl& Function : Program->Functions)
				{
					if (!ShouldEmit(Function.ModulePath) || AttributeModule(Function.ModulePath) || (Function.Name == "__std_bind_method" && !Function.Body))
					{
						continue;
					}
					const std::string FunctionName = CanonicalSymbol(Function.Name);
					FunctionNames.insert(FunctionName);
					FunctionDecls[FunctionName].push_back(&Function);
				}
				for (const FEnumDecl& Enum : Program->Enums)
				{
					if (!ShouldEmit(Enum.ModulePath))
					{
						continue;
					}
					const std::string EnumName = CanonicalSymbol(Enum.Name);
					if (TypeAliases.find(Enum.Name) != TypeAliases.end() || !EnumTypeNames.insert(EnumName).second)
					{
						Fail("type name '" + Enum.Name + "' appears more than once across modules; rename one",
						    Enum.Location);
						return;
					}
					EnumUnderlyingTypes[EnumName] = Enum.UnderlyingTypeName;
					if (Enum.bScoped)
					{
						ScopedEnumTypes.insert(EnumName);
					}
					for (const FEnumMemberDecl& Member : Enum.Members)
					{
						std::string Emitted = SymbolIdentifier(EnumName) + "." + Identifier(Member.Name);
						if (!Enum.bScoped)
						{
							Emitted = "((" + MapType(Enum.UnderlyingTypeName) + ")" + Emitted + ")";
						}
						EmittedEnumMemberTypes[Emitted] = Enum.bScoped
						    ? EnumName
						    : Enum.UnderlyingTypeName;
						QualifiedEnumMembers.emplace(EnumName + "::" + Member.Name, Emitted);
						if (Enum.bScoped)
						{
							continue;
						}
						const std::string EnumNamespace = NamespaceOf(EnumName);
						InjectedEnumMembers.emplace(
						    EnumNamespace.empty() ? Member.Name : EnumNamespace + "::" + Member.Name,
						    Emitted);
					}
				}
				const auto IndexUserType = [&](const std::string& Name,
				                               const std::size_t Arity, const FSourceLocation& Location)
				{
					const std::string Canonical = CanonicalSymbol(Name);
					if (TypeAliases.find(Name) != TypeAliases.end() || EnumTypeNames.find(Canonical) != EnumTypeNames.end() || !UserTypeArities[Canonical].insert(Arity).second)
					{
						Fail("type name '" + Name + "' appears more than once across modules; rename one", Location);
					}
					else
					{
						UserTypeNames.insert(Canonical);
					}
				};
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					IndexUserType(Struct.Name, Struct.TypeParams.size(), Struct.Location);
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					IndexUserType(Class.Name, Class.TypeParams.size(), Class.Location);
					if (Class.Name == "delegate")
					{
						std::string Path = Class.ModulePath;
						std::replace(Path.begin(), Path.end(), '\\', '/');
						constexpr std::string_view Suffix = "/stdlib/delegate.vs";
						bHasStandardEventDelegate = bHasStandardEventDelegate || Path == "stdlib/delegate.vs" || (Path.size() >= Suffix.size() && Path.compare(Path.size() - Suffix.size(), Suffix.size(), Suffix) == 0);
					}
				}
				if (bFailed)
				{
					return;
				}
				for (const std::unique_ptr<FStmt>& Statement : Program->TopLevelStatements)
				{
					if (!Statement || Statement->Kind != EStmtKind::VarDecl)
					{
						continue;
					}
					const auto& Variable = static_cast<const FVarDeclStmt&>(*Statement);
					Globals.push_back(&Variable);
					GlobalTypes[&Variable] = ResolveAlias(Variable.TypeName);
				}
				for (std::size_t Pass = 0; Pass < Program->TopLevelStatements.size(); ++Pass)
				{
					bool bChanged = false;
					for (const std::unique_ptr<FStmt>& Statement : Program->TopLevelStatements)
					{
						if (!Statement || Statement->Kind != EStmtKind::VarDecl)
						{
							continue;
						}
						const auto& Variable = static_cast<const FVarDeclStmt&>(*Statement);
						if (NormalizeType(GlobalTypes[&Variable]) != "auto" || !Variable.Initializer)
						{
							continue;
						}
						ActiveNamespace = NamespaceOf(Variable.Name);
						ActiveModulePath = Variable.ModulePath;
						ActiveLocation = Variable.Location;
						const std::string Inferred = ResolveAlias(InferExprType(*Variable.Initializer));
						if (Inferred.empty() || NormalizeType(Inferred) == "auto")
						{
							continue;
						}
						GlobalTypes[&Variable] = Inferred;
						bChanged = true;
					}
					if (!bChanged)
					{
						break;
					}
				}
				ActiveNamespace.clear();
				ActiveModulePath.clear();
				ActiveLocation = {};
				for (const auto& [Global, Type] : GlobalTypes)
				{
					if (NormalizeType(Type) != "auto")
					{
						continue;
					}
					Fail("could not resolve inferred type for global variable '" + Global->Name + "'", Global->Location);
					return;
				}
			}

			static std::string NamespaceOf(const std::string_view Name)
			{
				const std::string Canonical = CanonicalSymbol(std::string(Name));
				const std::size_t Separator = Canonical.rfind("::");
				return Separator == std::string::npos
				    ? std::string()
				    : Canonical.substr(0, Separator);
			}

			std::string ResolveInNamespace(
			    const std::string& Name,
			    const std::unordered_set<std::string>& Symbols) const
			{
				const std::string CanonicalName = CanonicalSymbol(Name);
				if (CanonicalName.find("::") == std::string::npos && !ActiveNamespace.empty())
				{
					std::string Scope = ActiveNamespace;
					while (!Scope.empty())
					{
						const std::string Candidate = Scope + "::" + CanonicalName;
						if (Symbols.find(Candidate) != Symbols.end())
						{
							return Candidate;
						}
						const std::size_t Separator = Scope.rfind("::");
						if (Separator == std::string::npos)
						{
							break;
						}
						Scope.erase(Separator);
					}
				}
				if (Symbols.find(CanonicalName) != Symbols.end())
				{
					return CanonicalName;
				}
				return CanonicalName;
			}

			bool IsUsingDirectiveVisible(const FUsingNamespaceDecl& Directive) const
			{
				if (Directive.ModulePath != ActiveModulePath)
				{
					return false;
				}
				const std::string Scope = CanonicalSymbol(Directive.ScopeNamespace);
				if (!Scope.empty() && ActiveNamespace != Scope && ActiveNamespace.rfind(Scope + "::", 0) != 0)
				{
					return false;
				}
				const auto LookupLocation = ResolveProgramLookupLocation(Program, ActiveLocation);
				if (!LookupLocation.FileLabel.empty() && LookupLocation.FileLabel == Directive.Location.FileLabel)
				{
					if (LookupLocation.Line < Directive.Location.Line)
					{
						return false;
					}
					if (LookupLocation.Line == Directive.Location.Line && LookupLocation.Column < Directive.Location.Column)
					{
						return false;
					}
				}
				return true;
			}

			std::vector<std::string> UsingNamespaceTargets(
			    const FUsingNamespaceDecl& Directive) const
			{
				std::vector<std::string> Targets;
				if (Directive.NamespaceName.rfind("::", 0) == 0)
				{
					Targets.push_back(CanonicalSymbol(Directive.NamespaceName.substr(2)));
					return Targets;
				}
				const std::string Written = CanonicalSymbol(Directive.NamespaceName);
				std::string Prefix = CanonicalSymbol(Directive.ScopeNamespace);
				while (!Prefix.empty())
				{
					Targets.push_back(Prefix + "::" + Written);
					const std::size_t Separator = Prefix.rfind("::");
					Prefix = Separator == std::string::npos
					    ? std::string()
					    : Prefix.substr(0, Separator);
				}
				Targets.push_back(Written);
				return Targets;
			}

			std::vector<std::string> ResolveUsingSymbols(
			    const std::string& BareName,
			    const std::unordered_set<std::string>& Symbols) const
			{
				std::vector<std::string> Result;
				if (BareName.find("::") != std::string::npos)
				{
					return Result;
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
						const std::string Candidate = Target + "::" + BareName;
						if (Symbols.find(Candidate) == Symbols.end())
						{
							continue;
						}
						if (std::find(Result.begin(), Result.end(), Candidate) == Result.end())
						{
							Result.push_back(Candidate);
						}
						break;
					}
				}
				return Result;
			}

			bool TryFlattenQualifiedName(const FExpr& Expr, std::string& OutName) const
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					OutName = static_cast<const FIdentifierExpr&>(Expr).Name;
					return true;
				}
				if (Expr.Kind != EExprKind::MemberAccess)
				{
					return false;
				}
				const auto& Member = static_cast<const FMemberAccessExpr&>(Expr);
				if (!TryFlattenQualifiedName(*Member.Object, OutName))
				{
					return false;
				}
				OutName += "::" + Member.Member;
				return true;
			}

			bool IsSideEffectFree(const FExpr& Expr) const
			{
				switch (Expr.Kind)
				{
				case EExprKind::IntegerLiteral:
				case EExprKind::CharacterLiteral:
				case EExprKind::FloatLiteral:
				case EExprKind::StringLiteral:
				case EExprKind::WStringLiteral:
				case EExprKind::BooleanLiteral:
				case EExprKind::NullptrLiteral:
				case EExprKind::Identifier:
				case EExprKind::This:
					return true;
				case EExprKind::Unary:
					return IsSideEffectFree(*static_cast<const FUnaryExpr&>(Expr).Operand);
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expr);
						return IsSideEffectFree(*Binary.Left) && IsSideEffectFree(*Binary.Right);
					}
				case EExprKind::MemberAccess:
					return IsSideEffectFree(*static_cast<const FMemberAccessExpr&>(Expr).Object);
				case EExprKind::IndexAccess:
					{
						const auto& Index = static_cast<const FIndexAccessExpr&>(Expr);
						return IsSideEffectFree(*Index.Object) && IsSideEffectFree(*Index.Index);
					}
				case EExprKind::Conditional:
					{
						const auto& Conditional = static_cast<const FConditionalExpr&>(Expr);
						return IsSideEffectFree(*Conditional.Condition) && IsSideEffectFree(*Conditional.ThenExpr) && IsSideEffectFree(*Conditional.ElseExpr);
					}
				default:
					return false;
				}
			}

			bool IsRepeatableAssignmentTarget(const FExpr& Expr) const
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					return true;
				}
				if (Expr.Kind == EExprKind::MemberAccess)
				{
					return IsSideEffectFree(*static_cast<const FMemberAccessExpr&>(Expr).Object);
				}
				if (Expr.Kind == EExprKind::IndexAccess)
				{
					const auto& Index = static_cast<const FIndexAccessExpr&>(Expr);
					return IsSideEffectFree(*Index.Object) && IsSideEffectFree(*Index.Index);
				}
				return false;
			}

			bool IsCSharpWritableRefTarget(const FExpr& Expr) const
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					return true;
				}
				if (Expr.Kind != EExprKind::MemberAccess)
				{
					return false;
				}
				std::string Qualified;
				return TryFlattenQualifiedName(Expr, Qualified) && ResolveGlobal(Qualified) != nullptr;
			}

			bool IsKnownConstRefTarget(const FExpr& Expr) const
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
					if (LocalTypes.find(Name) != LocalTypes.end())
					{
						return LocalConstNames.find(Name) != LocalConstNames.end();
					}
					if (const FVarDeclStmt* Global = ResolveGlobal(Name))
					{
						return Global->bIsConst;
					}
					return false;
				}
				if (Expr.Kind == EExprKind::MemberAccess)
				{
					std::string Qualified;
					if (TryFlattenQualifiedName(Expr, Qualified))
					{
						if (const FVarDeclStmt* Global = ResolveGlobal(Qualified))
						{
							return Global->bIsConst;
						}
					}
					return false;
				}
				if (Expr.Kind == EExprKind::IndexAccess)
				{
					return IsKnownConstRefTarget(*static_cast<const FIndexAccessExpr&>(Expr).Object);
				}
				return false;
			}

			bool CanBindImplicitRefReceiver(const FExpr& Expr) const
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
					return LocalTypes.find(Name) != LocalTypes.end() || ResolveGlobal(Name) != nullptr;
				}
				if (Expr.Kind == EExprKind::IndexAccess)
				{
					const auto& Index = static_cast<const FIndexAccessExpr&>(Expr);
					return Index.Object && CanBindImplicitRefReceiver(*Index.Object);
				}
				if (Expr.Kind != EExprKind::MemberAccess)
				{
					return false;
				}
				std::string Qualified;
				return TryFlattenQualifiedName(Expr, Qualified) && ResolveGlobal(Qualified) != nullptr;
			}

			std::string EmitScriptArgument(
			    const FExpr& Argument,
			    const FFunctionParam* const Parameter,
			    const FSourceLocation& Location,
			    const std::string& ResolvedType = {})
			{
				const std::string ExpectedType = !ResolvedType.empty()
				    ? ResolvedType
				    : (Parameter ? Parameter->TypeName : std::string{});
				if (!Parameter || !Parameter->bIsRef)
				{
					return EmitExpr(Argument, ExpectedType);
				}
				const FExpr& Operand = Argument.Kind == EExprKind::Ref
				    ? *static_cast<const FRefExpr&>(Argument).Operand
				    : Argument;
				if (Parameter->bIsConst)
				{
					return EmitExpr(Operand, ExpectedType);
				}
				if (!IsCSharpWritableRefTarget(Operand))
				{
					Fail("writable ref arguments in C# AOT currently require a local or global variable",
					    Location);
					return "default!";
				}
				return "ref " + EmitExpr(Operand, ExpectedType);
			}

			std::string EmitHostArgument(
			    const FExpr& Argument,
			    const std::uint8_t Flag,
			    const FSourceLocation& Location)
			{
				const bool bArgumentIsRef = Argument.Kind == EExprKind::Ref;
				const bool bParameterIsRef = NativeParamFlagIsRef(Flag);
				if (bArgumentIsRef && !bParameterIsRef)
				{
					Fail("host parameter does not accept a ref argument", Location);
					return "default!";
				}
				const FExpr& Operand = bArgumentIsRef
				    ? *static_cast<const FRefExpr&>(Argument).Operand
				    : Argument;
				const bool bWritableRef = bParameterIsRef && (Flag & NativeParamFlagConstRef) == 0;
				if (bWritableRef)
				{
					if (!IsCSharpWritableRefTarget(Operand))
					{
						Fail("writable ref arguments in C# AOT currently require a local or global variable",
						    Location);
						return "default!";
					}
					return "ref " + EmitExpr(Operand);
				}
				return EmitExpr(Operand);
			}

			std::string ResolveAlias(std::string Type) const
			{
				Type = Trim(std::string(Runtime::StripAllConstQualifiers(Type)));
				std::unordered_set<std::string> Seen;
				while (Seen.insert(Type).second)
				{
					const auto Found = TypeAliases.find(Type);
					if (Found == TypeAliases.end())
					{
						break;
					}
					Type = Trim(std::string(Runtime::StripAllConstQualifiers(Found->second)));
				}
				return Type;
			}

			static std::string NormalizeScalarType(std::string Type)
			{
				Type = Trim(std::move(Type));
				if (Type.compare(0, 6, "const ") == 0)
				{
					Type = Trim(Type.substr(6));
				}
				if (Type == "int8" || Type == "char")
				{
					return "char";
				}
				if (Type == "uint8" || Type == "unsigned char")
				{
					return "unsigned char";
				}
				if (Type == "int16" || Type == "short")
				{
					return "short";
				}
				if (Type == "uint16" || Type == "unsigned short")
				{
					return "unsigned short";
				}
				if (Type == "int32" || Type == "int")
				{
					return "int";
				}
				if (Type == "uint32" || Type == "unsigned int")
				{
					return "unsigned int";
				}
				if (Type == "int64" || Type == "long")
				{
					return "int64";
				}
				if (Type == "uint64" || Type == "unsigned long")
				{
					return "uint64";
				}
				return Type;
			}

			std::string NormalizeType(std::string Type) const
			{
				Type = Trim(ResolveAlias(Trim(std::move(Type))));
				if (Runtime::IsReferenceTypeName(Type))
				{
					Type = std::string(Runtime::StripReferenceTypeName(Type));
				}
				return NormalizeScalarType(std::move(Type));
			}

			static bool IsReferenceTypeSpelling(std::string Type)
			{
				Type = Trim(std::move(Type));
				return (!Type.empty() && Type.back() == '&') || Type.compare(0, 4, "ref ") == 0 || Type.compare(0, 10, "const ref ") == 0;
			}

			static bool IsSignedIntegerType(const std::string& Type)
			{
				const std::string Normalized = NormalizeScalarType(Type);
				return Normalized == "char" || Normalized == "short" || Normalized == "int" || Normalized == "int64";
			}

			static bool IsUnsignedIntegerType(const std::string& Type)
			{
				const std::string Normalized = NormalizeScalarType(Type);
				return Normalized == "unsigned char" || Normalized == "unsigned short" || Normalized == "unsigned int" || Normalized == "uint64";
			}

			static bool IsNumericType(const std::string& Type)
			{
				const std::string Normalized = NormalizeScalarType(Type);
				return IsSignedIntegerType(Normalized) || IsUnsignedIntegerType(Normalized) || Normalized == "float" || Normalized == "double";
			}

			static std::string HostMethodName(const std::string_view Identity)
			{
				static constexpr char Hex[] = "0123456789ABCDEF";
				const std::string Full = "member:" + std::string(Identity);
				std::string Result = "VsHost_";
				Result.reserve(Result.size() + Full.size() * 2);
				for (const unsigned char Byte : Full)
				{
					Result.push_back(Hex[Byte >> 4]);
					Result.push_back(Hex[Byte & 0x0F]);
				}
				return Result;
			}

			static std::string HostMemberIdentity(
			    const FHostTypeDesc& Owner,
			    const FHostMemberDesc& Member)
			{
				if (!Member.NativeName.empty())
				{
					return Member.NativeName;
				}
				std::ostringstream Identity;
				Identity << Owner.Name << "::" << static_cast<unsigned int>(Member.Kind)
				         << "::" << Member.Name << '(';
				for (std::size_t Index = 0; Index < Member.ParamTypes.size(); ++Index)
				{
					if (Index != 0)
					{
						Identity << ',';
					}
					Identity << static_cast<unsigned int>(Member.ParamTypes[Index]);
					if (Index < Member.ParamHostTypeNames.size())
					{
						Identity << ':' << Member.ParamHostTypeNames[Index];
					}
				}
				Identity << ')';
				return Identity.str();
			}

			const FHostTypeDesc* ResolveHostType(std::string Name) const
			{
				Name = CanonicalSymbol(std::move(Name));
				if (const auto Found = HostTypes.find(Name); Found != HostTypes.end())
				{
					return Found->second;
				}
				if (HostBindings)
				{
					std::string RuntimeName;
					std::string AliasError;
					if (ResolveHostRuntimeTypeName(*HostBindings, Name, RuntimeName, AliasError))
					{
						RuntimeName = CanonicalSymbol(std::move(RuntimeName));
						if (const auto Found = HostTypes.find(RuntimeName); Found != HostTypes.end())
						{
							return Found->second;
						}
					}
				}
				return nullptr;
			}

			std::string NativeScriptType(
			    const ENativeType Type,
			    const std::string& HostName,
			    const std::string& ElementName = {},
			    const std::string& KeyName = {},
			    const std::string& ValueName = {}) const
			{
				switch (Type)
				{
				case ENativeType::Void:
					return "void";
				case ENativeType::Bool:
					return "bool";
				case ENativeType::Int8:
					return "char";
				case ENativeType::UInt8:
					return "unsigned char";
				case ENativeType::Int16:
					return "short";
				case ENativeType::UInt16:
					return "unsigned short";
				case ENativeType::Int:
					return "int";
				case ENativeType::Unsigned:
					return "unsigned int";
				case ENativeType::Int64:
					return "int64";
				case ENativeType::UInt64:
					return "uint64";
				case ENativeType::Float:
					return "float";
				case ENativeType::Double:
					return "double";
				case ENativeType::String:
					return "string";
				case ENativeType::HostObject:
				case ENativeType::Enum:
					return HostName;
				case ENativeType::Array:
					return "array<" + ElementName + ">";
				case ENativeType::Deque:
					return "deque<" + ElementName + ">";
				case ENativeType::Set:
					return "set<" + ElementName + ">";
				case ENativeType::Queue:
					return "queue<" + ElementName + ">";
				case ENativeType::Stack:
					return "stack<" + ElementName + ">";
				case ENativeType::Map:
					return "map<" + KeyName + ',' + ValueName + ">";
				case ENativeType::OrderedMap:
					return "ordered_map<" + KeyName + ',' + ValueName + ">";
				default:
					return {};
				}
			}

			std::string HostReturnScriptType(const FHostFunctionDesc& Function) const
			{
				return NativeScriptType(Function.ReturnType, Function.ReturnHostTypeName,
				    Function.ReturnElementTypeName, Function.ReturnKeyTypeName,
				    Function.ReturnValueTypeName);
			}

			std::string HostReturnScriptType(
			    const FHostTypeDesc& Owner,
			    const FHostMemberDesc& Member) const
			{
				std::string HostName = Member.ReturnHostTypeName;
				if (HostName.empty() && Member.ReturnType == ENativeType::HostObject)
				{
					HostName = Owner.Name;
				}
				return NativeScriptType(Member.ReturnType, HostName,
				    Member.ReturnElementTypeName, Member.ReturnKeyTypeName,
				    Member.ReturnValueTypeName);
			}

			std::string NativeContractType(
			    const ENativeType Type,
			    const std::string& HostName,
			    const std::string& ElementName = {},
			    const std::string& KeyName = {},
			    const std::string& ValueName = {})
			{
				const std::string ScriptType = NativeScriptType(
				    Type, HostName, ElementName, KeyName, ValueName);
				if (ScriptType.empty())
				{
					Fail("host binding native type '" + std::to_string(static_cast<unsigned int>(Type)) + "' is not supported by C# AOT");
					return "object";
				}
				return MapType(ScriptType);
			}

			bool TypeReferencesTypeParameter(
			    std::string Type,
			    const std::string& TypeParameter) const
			{
				Type = Trim(std::move(Type));
				if (Runtime::IsReferenceTypeName(Type))
				{
					return TypeReferencesTypeParameter(
					    std::string(Runtime::StripReferenceTypeName(Type)), TypeParameter);
				}
				std::vector<std::string> FunctionParams;
				std::string FunctionReturn;
				if (Runtime::ParseFunctionType(Type, FunctionParams, FunctionReturn))
				{
					if (TypeReferencesTypeParameter(FunctionReturn, TypeParameter))
					{
						return true;
					}
					return std::any_of(FunctionParams.begin(), FunctionParams.end(),
					    [&](const std::string& Parameter)
					{
						return TypeReferencesTypeParameter(Parameter, TypeParameter);
					});
				}
				if (Type.compare(0, 6, "const ") == 0)
				{
					Type = Trim(Type.substr(6));
				}
				while (!Type.empty() && (Type.back() == '&' || Type.back() == '*'))
				{
					Type = Trim(Type.substr(0, Type.size() - 1));
				}
				if (Type.size() > 2 && Type.compare(Type.size() - 2, 2, "[]") == 0)
				{
					return TypeReferencesTypeParameter(
					    Type.substr(0, Type.size() - 2), TypeParameter);
				}
				const std::size_t Open = Type.find('<');
				if (Open != std::string::npos && Type.back() == '>')
				{
					const std::vector<std::string> Arguments = SplitTypeArguments(
					    std::string_view(Type).substr(Open + 1, Type.size() - Open - 2));
					return std::any_of(Arguments.begin(), Arguments.end(),
					    [&](const std::string& Argument)
					{
						return TypeReferencesTypeParameter(Argument, TypeParameter);
					});
				}
				return NormalizeScalarType(std::move(Type)) == TypeParameter;
			}

			std::string CanonicalFunctionComponent(std::string Type, const std::size_t Depth = 0)
			{
				if (Depth > 256)
				{
					Fail("function type nesting exceeds the C# AOT limit");
					return {};
				}
				Type = Trim(ResolveAlias(Trim(std::move(Type))));
				if (Runtime::IsReferenceTypeName(Type))
				{
					const std::string Prefix = Runtime::IsConstReferenceTypeName(Type) ? "const ref " : "ref ";
					return Prefix + CanonicalFunctionComponent(std::string(Runtime::StripReferenceTypeName(Type)), Depth + 1);
				}
				if (Type.compare(0, 6, "const ") == 0)
				{
					return "const " + CanonicalFunctionComponent(Type.substr(6), Depth + 1);
				}
				std::vector<std::string> Parameters;
				std::string ReturnType;
				if (Runtime::ParseFunctionType(Type, Parameters, ReturnType))
				{
					for (std::string& Parameter : Parameters)
					{
						Parameter = CanonicalFunctionComponent(std::move(Parameter), Depth + 1);
					}
					return Runtime::MakeFunctionTypeName(Parameters,
					    CanonicalFunctionComponent(std::move(ReturnType), Depth + 1));
				}
				if (Type.size() > 2 && Type.compare(Type.size() - 2, 2, "[]") == 0)
				{
					return "array<" + CanonicalFunctionComponent(Type.substr(0, Type.size() - 2), Depth + 1) + ">";
				}
				std::string Base;
				std::vector<std::string> Arguments;
				if (SplitGenericType(Type, Base, Arguments) && (Base == "array" || Base == "queue" || Base == "priority_queue" || Base == "stack" || Base == "deque" || Base == "set" || Base == "multiset" || Base == "ordered_multiset" || Base == "map" || Base == "multimap" || Base == "ordered_map" || Base == "ordered_multimap" || (Base == "pair" && Arguments.size() == 2 && !HasUserPairTemplate())))
				{
					std::string Result = Base + '<';
					for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
					{
						if (Index != 0)
						{
							Result += ',';
						}
						Result += CanonicalFunctionComponent(std::move(Arguments[Index]), Depth + 1);
					}
					return Result + '>';
				}
				// Canonicalize value aliases, retaining nominal object identities and
				// reference qualifiers when sharing a generated CLR delegate type.
				return NormalizeScalarType(std::move(Type));
			}

			static std::string CustomFunctionTypeKey(
			    const std::string& FunctionType,
			    const std::vector<std::string>& TypeParameters)
			{
				std::string Key = std::to_string(FunctionType.size()) + ":" + FunctionType;
				for (const std::string& Parameter : TypeParameters)
				{
					Key += std::to_string(Parameter.size()) + ":" + Parameter;
				}
				return Key;
			}

			bool HasUserPairTemplate() const
			{
				const auto HasPair = [](const auto& Declarations)
				{
					return std::any_of(Declarations.begin(), Declarations.end(),
					    [](const auto& Decl)
					{
						return Decl.Name == "pair" && Decl.TypeParams.size() == 2;
					});
				};
				return HasPair(Program->Structs) || HasPair(Program->Classes);
			}

			bool IsBuiltinHandleType(const std::string& Type, std::string& OutPayload) const
			{
				std::string Base;
				std::vector<std::string> Args;
				if (!SplitGenericType(ResolveAlias(Type), Base, Args) || Args.size() != 1)
				{
					return false;
				}
				if (Base == "std.handle" || Base == "std::handle" || Base == "std.shared" || Base == "std::shared")
				{
					OutPayload = Args.front();
					return true;
				}
				if (Base != "handle")
				{
					return false;
				}
				for (const auto& Decl : Program->Classes)
				{
					if (!ShouldEmit(Decl.ModulePath))
					{
						continue;
					}
					if (Decl.Name == "handle" && Decl.TypeParams.size() == 1) return false;
				}
				for (const auto& Decl : Program->Structs)
				{
					if (!ShouldEmit(Decl.ModulePath))
					{
						continue;
					}
					if (Decl.Name == "handle" && Decl.TypeParams.size() == 1) return false;
				}
				OutPayload = Args.front();
				return true;
			}

			bool HasNonGenericHandleType() const
			{
				for (const auto& Decl : Program->Classes)
				{
					if (!ShouldEmit(Decl.ModulePath))
					{
						continue;
					}
					if (Decl.Name == "handle" && Decl.TypeParams.empty() && IsVisibleFromActiveModule(Decl.ModulePath, Decl.bExported))
					{
						return true;
					}
				}
				for (const auto& Decl : Program->Structs)
				{
					if (!ShouldEmit(Decl.ModulePath))
					{
						continue;
					}
					if (Decl.Name == "handle" && Decl.TypeParams.empty() && IsVisibleFromActiveModule(Decl.ModulePath, Decl.bExported))
					{
						return true;
					}
				}
				return false;
			}

			bool AttributeModule(const std::string& Path) const
			{
				return StandardLibrary::IsAttributeImplementationModule(*Program, Path);
			}

			bool HasStandardAttribute() const
			{
				for (const auto& D : Program->Structs)
				{
					if (D.Name == "attribute" && AttributeModule(D.ModulePath)) return true;
				}

				return false;
			}

			bool IsMethodBindingFactoryCall(const FCallExpr& Call) const
			{
				if (Call.TypeArgs.empty()) return false;
				if (FindMethodBindingCodegenInfo(MethodBindings, Call.Location)) return true;
				return std::any_of(Program->Functions.begin(), Program->Functions.end(),
				    [&](const auto& D)
				{
					return D.Name == Call.Callee && StandardLibrary::IsMethodBindingFactoryDeclaration(D);
				});
			}

			bool IsWeakAttributeFactoryCall(const FCallExpr& Call) const
			{
				return Call.Callee == "__std_make_weak_attribute" && !Call.TypeArgs.empty() &&
				    std::any_of(Program->Functions.begin(), Program->Functions.end(),
				        [&](const auto& D)
				{
					return D.Name == Call.Callee && AttributeModule(D.ModulePath);
				});
			}
			std::string MapType(std::string Type)
			{
				Type = Trim(std::move(Type));
				if (Runtime::IsReferenceTypeName(Type))
				{
					Type = Trim(std::string(Runtime::StripReferenceTypeName(Type)));
				}
				Type = Trim(std::string(Runtime::StripAllConstQualifiers(Type)));
				Type = Trim(ResolveAlias(std::move(Type)));
				if (HostBindings)
				{
					std::string RuntimeType;
					std::string AliasError;
					if (!ResolveHostRuntimeTypeName(*HostBindings, Type, RuntimeType, AliasError))
					{
						Fail("invalid host type alias '" + Type + "': " + AliasError);
						return "object";
					}
					Type = std::move(RuntimeType);
				}
				if (Runtime::IsReferenceTypeName(Type))
				{
					Type = Trim(std::string(Runtime::StripReferenceTypeName(Type)));
				}
				Type = Trim(std::string(Runtime::StripAllConstQualifiers(Type)));
				std::vector<std::string> FunctionParams;
				std::string FunctionReturn;
				if (Runtime::ParseFunctionType(Type, FunctionParams, FunctionReturn))
				{
					Type = CanonicalFunctionComponent(std::move(Type));
					Runtime::ParseFunctionType(Type, FunctionParams, FunctionReturn);
					bool bNeedsCustomDelegate = FunctionParams.size() > 16;
					for (const std::string& Parameter : FunctionParams)
					{
						bNeedsCustomDelegate = bNeedsCustomDelegate || Runtime::IsReferenceTypeName(Parameter);
					}
					bNeedsCustomDelegate = bNeedsCustomDelegate || Runtime::IsReferenceTypeName(FunctionReturn);
					if (bNeedsCustomDelegate)
					{
						std::vector<std::string> TypeParameters;
						for (const auto& [SourceName, EmittedName] : ActiveTypeParameterEmissionNames)
						{
							(void)EmittedName;
							if (TypeReferencesTypeParameter(Type, SourceName))
							{
								TypeParameters.push_back(SourceName);
							}
						}
						std::sort(TypeParameters.begin(), TypeParameters.end());
						const std::string Key = CustomFunctionTypeKey(Type, TypeParameters);
						std::size_t TypeIndex;
						if (const auto Found = IndexedCustomFunctionTypes.find(Key);
						    Found != IndexedCustomFunctionTypes.end())
						{
							TypeIndex = Found->second;
						}
						else
						{
							TypeIndex = CustomFunctionTypes.size();
							std::string EmittedName = "VsFn_" + SymbolIdentifier(Type);
							if (!TypeParameters.empty())
							{
								EmittedName += "_G";
								for (const std::string& Parameter : TypeParameters)
								{
									EmittedName += "S" + std::to_string(Parameter.size()) + "_" + EncodeIdentifierBytes(Parameter);
								}
							}
							CustomFunctionTypes.push_back(
							    {Type, TypeParameters, std::move(EmittedName)});
							IndexedCustomFunctionTypes.emplace(Key, TypeIndex);
						}
						const FCustomFunctionType& Custom = CustomFunctionTypes[TypeIndex];
						std::string Result = Custom.EmittedName;
						if (!Custom.TypeParameters.empty())
						{
							Result += '<';
							for (std::size_t Index = 0;
							    Index < Custom.TypeParameters.size(); ++Index)
							{
								if (Index != 0)
								{
									Result += ", ";
								}
								Result += ActiveTypeParameterEmissionNames.at(
								    Custom.TypeParameters[Index]);
							}
							Result += '>';
						}
						return Result;
					}
					const bool bVoid = NormalizeType(FunctionReturn) == "void";
					if (bVoid && FunctionParams.empty())
					{
						return "Action";
					}
					std::ostringstream Result;
					Result << (bVoid ? "Action<" : "Func<");
					for (std::size_t Index = 0; Index < FunctionParams.size(); ++Index)
					{
						if (Index != 0)
						{
							Result << ", ";
						}
						Result << MapType(FunctionParams[Index]);
					}
					if (!bVoid)
					{
						if (!FunctionParams.empty())
						{
							Result << ", ";
						}
						Result << MapType(FunctionReturn);
					}
					Result << '>';
					return Result.str();
				}
				if (Type.compare(0, 6, "const ") == 0)
				{
					Type = Trim(Type.substr(6));
				}
				while (!Type.empty() && (Type.back() == '&' || Type.back() == '*'))
				{
					Type = Trim(Type.substr(0, Type.size() - 1));
				}
				const auto TypeParameter = ActiveTypeParameterEmissionNames.find(NormalizeType(Type));
				if (TypeParameter != ActiveTypeParameterEmissionNames.end())
				{
					return TypeParameter->second;
				}
				if (Type.size() > 2 && Type.compare(Type.size() - 2, 2, "[]") == 0)
				{
					return "List<" + MapType(Type.substr(0, Type.size() - 2)) + ">";
				}
				if (!Type.empty() && Type.back() == ']')
				{
					const std::size_t Open = Type.rfind('[');
					if (Open != std::string::npos && Open + 1 < Type.size() - 1 && std::all_of(Type.begin() + static_cast<std::ptrdiff_t>(Open + 1), Type.end() - 1, [](const unsigned char Character)
					{
						return std::isdigit(Character) != 0;
					}))
					{
						Fail("fixed-size native arrays are not implemented");
						return "object";
					}
				}

				static const std::unordered_map<std::string, std::string> Scalars = {
				    {"void", "void"}, {"bool", "bool"}, {"int8", "sbyte"}, {"char", "sbyte"},
				    {"uint8", "byte"}, {"unsigned char", "byte"},
				    {"int16", "short"}, {"short", "short"},
				    {"uint16", "ushort"}, {"unsigned short", "ushort"},
				    {"int", "int"}, {"int32", "int"}, {"uint32", "uint"},
				    {"unsigned int", "uint"}, {"int64", "long"}, {"long", "long"},
				    {"uint64", "ulong"}, {"unsigned long", "ulong"},
				    {"float", "float"}, {"double", "double"}, {"string", "VsString"},
				    {"wstring", "string"}, {"auto", "var"}};
				if (const auto Found = Scalars.find(Type); Found != Scalars.end())
				{
					return Found->second;
				}
				if (const FHostTypeDesc* HostType = ResolveHostType(Type))
				{
					if (HostType->Kind == EHostTypeKind::Enum)
					{
						return MapType(HostType->EnumUnderlyingTypeName);
					}
					return "object";
				}
				std::string EnumType = ResolveInNamespace(Type, EnumTypeNames);
				if (EnumTypeNames.find(EnumType) == EnumTypeNames.end() && Type.find("::") == std::string::npos)
				{
					const std::vector<std::string> Imported = ResolveUsingSymbols(Type, EnumTypeNames);
					if (Imported.size() == 1)
					{
						EnumType = Imported.front();
					}
				}
				if (EnumTypeNames.find(EnumType) != EnumTypeNames.end())
				{
					if (ScopedEnumTypes.find(EnumType) != ScopedEnumTypes.end())
					{
						return SymbolIdentifier(EnumType);
					}
					return MapType(EnumUnderlyingTypes.at(EnumType));
				}
				if (const std::string UserType = ResolveUserTypeSymbol(Type);
				    !UserType.empty() && Type.find('<') == std::string::npos)
				{
					return SymbolIdentifier(UserType);
				}

				std::string HandlePayload;
				if (IsBuiltinHandleType(Type, HandlePayload))
				{
					return "VsShared<" + MapType(HandlePayload) + ">";
				}
				const std::size_t Open = Type.find('<');
				if (Open != std::string::npos && Type.back() == '>')
				{
					const std::string Base = Trim(Type.substr(0, Open));
					if (Base == "field_info" || Base == "method_info")
					{
						Fail("reflection descriptors are not supported by C# AOT; "
						     "use VeroScriptCSharp with the VM backend");
						return "object";
					}
					if (Base == "channel")
					{
						Fail("channel and task lowering is not implemented in C# AOT; "
						     "use VeroScriptCSharp with the VM backend");
						return "object";
					}
					const std::vector<std::string> Args = SplitTypeArguments(
					    std::string_view(Type).substr(Open + 1, Type.size() - Open - 2));
					if ((Base == "delegate" || Base == "std.delegate" || Base == "std::delegate") && bHasStandardEventDelegate && ResolveUserTypeSymbol(Base) == "delegate" && !Args.empty() && NormalizeType(ResolveAlias(Args.front())) == "void")
					{
						std::string Result = "VsVoidDelegate" + std::to_string(Args.size() - 1);
						if (Args.size() > 1)
						{
							Result += '<';
							for (std::size_t Index = 1; Index < Args.size(); ++Index)
							{
								if (Index != 1)
								{
									Result += ", ";
								}
								Result += MapType(Args[Index]);
							}
							Result += '>';
						}
						return Result;
					}
					std::vector<std::string> Mapped;
					for (const std::string& Arg : Args)
					{
						Mapped.push_back(MapType(Arg));
					}
					std::string Target;
					if (Base == "attribute" && HasStandardAttribute())
					{
						Target = "VsAttribute";
					}

					else if (Base == "optional")
					{
						Target = "VsOptional";
					}

					else if (Base == "array" || Base == "deque")
					{
						Target = "List";
					}
					else if (Base == "map")
					{
						Target = "Dictionary";
					}
					else if (Base == "ordered_map")
					{
						Target = "VsOrderedMap";
					}
					else if (Base == "multimap")
					{
						Target = "VsMultiMap";
					}
					else if (Base == "ordered_multimap")
					{
						Target = "VsOrderedMultiMap";
					}
					else if (Base == "set")
					{
						Target = "HashSet";
					}
					else if (Base == "multiset")
					{
						Target = "VsMultiSet";
					}
					else if (Base == "ordered_multiset")
					{
						Target = "VsOrderedMultiSet";
					}
					else if (Base == "queue")
					{
						Target = "Queue";
					}
					else if (Base == "priority_queue")
					{
						Target = "VsPriorityQueue";
					}
					else if (Base == "stack")
					{
						Target = "Stack";
					}
					else if (Base == "pair" && Args.size() == 2 && !HasUserPairTemplate())
					{
						Target = "VsPair";
					}
					else if (const std::string UserType = ResolveUserTypeSymbol(Base);
					    !UserType.empty())
					{
						Target = SymbolIdentifier(UserType);
					}
					else
					{
						Target = Identifier(Base);
					}
					std::ostringstream Result;
					Result << Target << '<';
					for (std::size_t Index = 0; Index < Mapped.size(); ++Index)
					{
						if (Index != 0)
						{
							Result << ", ";
						}
						Result << Mapped[Index];
					}
					Result << '>';
					return Result.str();
				}
				return Identifier(Type);
			}

			bool ShouldEmit(const std::string& ModulePath) const
			{
				return !UnusedModules.count(ModulePath);
			}

			bool ValidateProgram()
			{
				const auto IsOperatorName = [](std::string_view Name)
				{
					const std::size_t Separator = Name.find_last_of(":.");
					Name.remove_prefix(Separator == std::string_view::npos ? 0 : Separator + 1);
					return Name.rfind("operator", 0) == 0 && Name.size() > 8 && std::string_view(" +-*/%&|^!~<>=([,").find(Name[8]) != std::string_view::npos;
				};
				const bool bDeclaresConcurrencyTask = std::any_of(
				    Program->Classes.begin(), Program->Classes.end(),
				    [&](const FClassDecl& Class)
				{
					return ShouldEmit(Class.ModulePath) && (Class.Name == "task" || Class.Name == "task_group");
				});
				const bool bDeclaresConcurrencyHelpers = std::any_of(
				    Program->Functions.begin(), Program->Functions.end(),
				    [&](const FFunctionDecl& Function)
				{
					return ShouldEmit(Function.ModulePath) && (Function.Name == "__std_spawn_task" || Function.Name == "__std_make_channel");
				});
				if (bDeclaresConcurrencyTask && bDeclaresConcurrencyHelpers)
				{
					Fail("concurrent.vs channel and task lowering is not implemented in C# AOT; "
					     "use VeroScriptCSharp with the VM backend");
					return false;
				}
				if (std::any_of(Program->Interfaces.begin(), Program->Interfaces.end(),
				        [&](const FInterfaceDecl& Interface)
				{
					return ShouldEmit(Interface.ModulePath);
				}))
				{
					Fail("interface lowering requires a representation for interface state and default dispatch; "
					     "use classes or structs for C# AOT");
					return false;
				}
				const auto ValidateTypeMembers = [&](const auto& Decl)
				{
					if (!Decl.Bounds.empty())
					{
						Fail("generic type constraints are not implemented yet", Decl.Location);
					}
					if (std::any_of(Decl.TypeParamDefaults.begin(), Decl.TypeParamDefaults.end(),
					        [](const std::string& Value)
					{
						return !Value.empty();
					}))
					{
						Fail("default generic type arguments are not representable in C#", Decl.Location);
					}
					if (!Decl.InterfaceTypeNames.empty())
					{
						Fail("implemented interfaces are not lowered until interface dispatch is available",
						    Decl.Location);
					}
					if (!Decl.UsingMembers.empty() || !Decl.Friends.empty())
					{
						Fail("using-member and friend access declarations are not representable in C#",
						    Decl.Location);
					}
					if (Decl.Destructor && !Decl.Destructor->bDefaulted)
					{
						Fail("deterministic script destructors cannot be represented by C# finalizers",
						    Decl.Destructor->Location);
					}
					std::unordered_set<std::string> MethodSignatures;
					for (const FMethodDecl& Method : Decl.Methods)
					{
						if (!Method.bDeleted && IsOperatorName(Method.Name) && (Method.Name == "operator=" || Runtime::IsReferenceTypeName(Method.ReturnType) || ((Method.Name == "operator++" || Method.Name == "operator--") && Method.Parameters.size() == 1) || std::any_of(Method.Parameters.begin(), Method.Parameters.end(), [](const FFunctionParam& Param)
						{
							return Param.bIsRef || Param.bIsVariadic || Param.DefaultValue;
						})))
						{
							Fail("reference operators, operator=, postfix int tags and operator() defaults/rest "
							     "are not supported by C# source emission; use the VM, mixed or JIT backend",
							    Method.Location);
						}
						if (!Method.bDeleted && !Method.bPureVirtual && !Method.Body)
						{
							Fail("declaration-only methods cannot be emitted", Method.Location);
						}
						if (Method.bDeleted)
						{
							continue;
						}
						std::ostringstream Signature;
						Signature << Method.Name << '#' << Method.Parameters.size();
						for (const FFunctionParam& Parameter : Method.Parameters)
						{
							Signature << '#' << NormalizeType(Parameter.TypeName)
							          << (Parameter.bIsRef ? "#byref" : "#value")
							          << (Parameter.bIsVariadic ? "#params" : "#fixed");
						}
						if (!MethodSignatures.insert(Signature.str()).second)
						{
							Fail("method overloads that differ only by const/ref direction or static shape "
							     "cannot share one C# member name",
							    Method.Location);
						}
					}
					std::unordered_set<std::string> ConstructorSignatures;
					for (const FConstructorDecl& Constructor : Decl.Constructors)
					{
						if (!Constructor.bDeleted && !Constructor.bDefaulted && !Constructor.Body)
						{
							Fail("declaration-only constructors cannot be emitted", Constructor.Location);
						}
						if (Constructor.bDeleted)
						{
							continue;
						}
						std::ostringstream Signature;
						Signature << Constructor.Parameters.size();
						for (const FFunctionParam& Parameter : Constructor.Parameters)
						{
							Signature << '#' << NormalizeType(Parameter.TypeName)
							          << (Parameter.bIsRef ? "#byref" : "#value")
							          << (Parameter.bIsVariadic ? "#params" : "#fixed");
						}
						if (!ConstructorSignatures.insert(Signature.str()).second)
						{
							Fail("constructor overloads that differ only by ref direction "
							     "cannot share one C# constructor signature",
							    Constructor.Location);
						}
					}
				};
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					ValidateTypeMembers(Struct);
					if (!Struct.BaseTypeName.empty())
					{
						Fail("struct inheritance is not representable by C# value types", Struct.Location);
					}
					for (const FConstructorDecl& Constructor : Struct.Constructors)
					{
						if (!Constructor.BaseInits.empty())
						{
							Fail("struct base-constructor initialization is not representable in C#",
							    Constructor.Location);
						}
					}
				}
				for (const FClassDecl& Class : Program->Classes)
				{
					if (!ShouldEmit(Class.ModulePath))
					{
						continue;
					}
					ValidateTypeMembers(Class);
					if (Class.BaseTypeNames.size() > 1)
					{
						Fail("C# supports only one concrete class base", Class.Location);
					}
					if (std::any_of(Class.BaseInheritanceAccess.begin(),
					        Class.BaseInheritanceAccess.end(),
					        [](const EMemberAccess Access)
					{
						return Access != EMemberAccess::Public;
					}))
					{
						Fail("protected or private class inheritance cannot be represented in C#",
						    Class.Location);
					}
					if (Class.ClassDefaults)
					{
						Fail("host-invoked class-default bodies are not available in standalone C# AOT",
						    Class.Location);
					}
					for (const FConstructorDecl& Constructor : Class.Constructors)
					{
						if (Constructor.BaseInits.size() > 1)
						{
							Fail("C# constructors can initialize only one concrete base", Constructor.Location);
						}
					}
				}
				if (bFailed)
				{
					return false;
				}
				std::unordered_set<std::string> Signatures;
				for (const FFunctionDecl& Function : Program->Functions)
				{
					if (!ShouldEmit(Function.ModulePath) || AttributeModule(Function.ModulePath) || StandardLibrary::IsMethodBindingFactoryDeclaration(Function))
					{
						continue;
					}
					if (Function.bPrecompiledPackage)
					{
						Fail("precompiled package function bodies cannot be emitted yet", Function.Location);
						return false;
					}
					const std::size_t OperatorSeparator = Function.Name.find_last_of(":.");
					const std::string_view OperatorName = std::string_view(Function.Name).substr(OperatorSeparator == std::string::npos ? 0 : OperatorSeparator + 1);
					if (!Function.bDeleted && IsOperatorName(OperatorName) && (Runtime::IsReferenceTypeName(Function.ReturnType) || ((OperatorName == "operator++" || OperatorName == "operator--") && Function.Parameters.size() == 2) || std::any_of(Function.Parameters.begin(), Function.Parameters.end(), [](const FFunctionParam& Param)
					{
						return Param.bIsRef || Param.bIsVariadic || Param.DefaultValue;
					})))
					{
						Fail("reference operators are not supported by C# source emission; use the VM, mixed or JIT backend", Function.Location);
					}
					if (!Function.Bounds.empty())
					{
						Fail("generic where constraints are not implemented yet", Function.Location);
						return false;
					}
					if (std::any_of(Function.TypeParamDefaults.begin(), Function.TypeParamDefaults.end(),
					        [](const std::string& Value)
					{
						return !Value.empty();
					}))
					{
						Fail("default generic type arguments are not representable in C#", Function.Location);
						return false;
					}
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
					std::ostringstream Signature;
					Signature << FunctionIdentifier(Function) << '`' << Function.TypeParams.size() << '(';
					for (const FFunctionParam& Parameter : Function.Parameters)
					{
						Signature << MapType(Parameter.TypeName) << ';';
					}
					ActiveTypeParameters.clear();
					ActiveTypeParameterEmissionNames.clear();
					if (bFailed)
					{
						return false;
					}
					Signature << ')';
					if (!Function.bExported)
					{
						Signature << "@module:" << Function.ModulePath;
					}
					if (!Signatures.insert(Signature.str()).second)
					{
						Fail("duplicate cross-module function signature: " + Function.Name,
						    Function.Location);
						return false;
					}
					if (Function.Name == "main")
					{
						const bool bEntry = Program->EntryModulePath.empty() || Function.ModulePath == Program->EntryModulePath;
						if (!bEntry)
						{
							Fail("imported main() is not supported; rename the imported function",
							    Function.Location);
							return false;
						}
						if (EntryMain)
						{
							Fail("multiple entry main() declarations", Function.Location);
							return false;
						}
						EntryMain = &Function;
					}
				}
				if (!EntryMain)
				{
					Fail("requires void/int main() or main(string[] args) in the entry module");
					return false;
				}
				if (IsReferenceTypeSpelling(EntryMain->ReturnType))
				{
					Fail("main cannot return a reference", EntryMain->Location);
					return false;
				}
				const std::string ReturnType = MapType(EntryMain->ReturnType);
				if (ReturnType != "void" && ReturnType != "int")
				{
					Fail("main must return void or int", EntryMain->Location);
					return false;
				}
				if (EntryMain->Parameters.size() > 1 || (EntryMain->Parameters.size() == 1 && MapType(EntryMain->Parameters[0].TypeName) != "List<VsString>"))
				{
					Fail("main optionally accepts exactly one string[] argument", EntryMain->Location);
					return false;
				}
				return true;
			}

