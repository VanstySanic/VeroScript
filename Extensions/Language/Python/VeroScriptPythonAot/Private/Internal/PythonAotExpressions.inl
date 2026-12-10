// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			static std::vector<std::string> TypeArguments(const std::string& TypeName)
			{
				const std::size_t Start = TypeName.find('<');
				if (Start == std::string::npos || TypeName.empty() || TypeName.back() != '>')
				{
					return {};
				}
				std::vector<std::string> Result;
				std::string Current;
				int Depth = 0;
				for (std::size_t Index = Start + 1; Index + 1 < TypeName.size(); ++Index)
				{
					const char Char = TypeName[Index];
					if (Char == '<')
					{
						++Depth;
					}
					else if (Char == '>')
					{
						--Depth;
					}
					if (Char == ',' && Depth == 0)
					{
						Result.push_back(Current);
						Current.clear();
					}
					else
					{
						Current.push_back(Char);
					}
				}
				Result.push_back(Current);
				for (std::string& Arg : Result)
				{
					const std::size_t First = Arg.find_first_not_of(" \t");
					const std::size_t Last = Arg.find_last_not_of(" \t");
					Arg = First == std::string::npos ? std::string{} : Arg.substr(First, Last - First + 1);
				}
				return Result;
			}

			std::string FindFieldType(
			    const std::string& RawTypeName,
			    const std::string& FieldName,
			    std::unordered_set<std::string>& Visited) const
			{
				const std::string TypeName = BaseType(ResolveAlias(RawTypeName));
				if (TypeName.empty() || !Visited.insert(TypeName).second)
				{
					return {};
				}
				auto FindDeclared = [&](const auto& Decl) -> std::string
				{
					for (const FFieldDecl& Field : Decl.Fields)
					{
						if (Field.Name == FieldName)
						{
							return Field.TypeName;
						}
					}
					return {};
				};
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (Struct.Name != TypeName)
					{
						continue;
					}
					if (std::string Found = FindDeclared(Struct); !Found.empty())
					{
						return Found;
					}
					if (!Struct.BaseTypeName.empty())
					{
						if (std::string Found = FindFieldType(Struct.BaseTypeName, FieldName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					for (const std::string& Interface : Struct.InterfaceTypeNames)
					{
						if (std::string Found = FindFieldType(Interface, FieldName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if (Class.Name != TypeName)
					{
						continue;
					}
					if (std::string Found = FindDeclared(Class); !Found.empty())
					{
						return Found;
					}
					for (const std::string& Base : Class.BaseTypeNames)
					{
						if (std::string Found = FindFieldType(Base, FieldName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					for (const std::string& Interface : Class.InterfaceTypeNames)
					{
						if (std::string Found = FindFieldType(Interface, FieldName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					if (Interface.Name != TypeName)
					{
						continue;
					}
					if (std::string Found = FindDeclared(Interface); !Found.empty())
					{
						return Found;
					}
					for (const std::string& Base : Interface.BaseInterfaceNames)
					{
						if (std::string Found = FindFieldType(Base, FieldName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				return {};
			}

			std::string FindStaticFieldOwner(
			    const std::string& RawTypeName,
			    const std::string& FieldName,
			    std::unordered_set<std::string>& Visited) const
			{
				const std::string TypeName = BaseType(ResolveAlias(RawTypeName));
				if (TypeName.empty() || !Visited.insert(TypeName).second)
				{
					return {};
				}
				auto HasStatic = [&](const auto& Decl)
				{
					return std::any_of(Decl.Fields.begin(), Decl.Fields.end(),
					    [&](const FFieldDecl& Field)
					{
						return Field.bIsStatic && Field.Name == FieldName;
					});
				};
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (Struct.Name != TypeName)
					{
						continue;
					}
					if (HasStatic(Struct))
					{
						return Struct.Name;
					}
					if (!Struct.BaseTypeName.empty())
					{
						if (std::string Found = FindStaticFieldOwner(
						        Struct.BaseTypeName, FieldName, Visited);
						    !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if (Class.Name != TypeName)
					{
						continue;
					}
					if (HasStatic(Class))
					{
						return Class.Name;
					}
					for (const std::string& Base : Class.BaseTypeNames)
					{
						if (std::string Found = FindStaticFieldOwner(
						        Base, FieldName, Visited);
						    !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				return {};
			}

			std::string FindMethodReturnType(
			    const std::string& RawTypeName,
			    const std::string& MethodName,
			    std::unordered_set<std::string>& Visited) const
			{
				const std::string TypeName = BaseType(ResolveAlias(RawTypeName));
				if (TypeName.empty() || !Visited.insert(TypeName).second)
				{
					return {};
				}
				auto FindDeclared = [&](const auto& Decl) -> std::string
				{
					for (const FMethodDecl& Method : Decl.Methods)
					{
						if (Method.Name == MethodName)
						{
							return Method.ReturnType;
						}
					}
					return {};
				};
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (Struct.Name != TypeName)
					{
						continue;
					}
					if (std::string Found = FindDeclared(Struct); !Found.empty())
					{
						return Found;
					}
					if (!Struct.BaseTypeName.empty())
					{
						if (std::string Found = FindMethodReturnType(Struct.BaseTypeName, MethodName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					for (const std::string& Interface : Struct.InterfaceTypeNames)
					{
						if (std::string Found = FindMethodReturnType(Interface, MethodName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if (Class.Name != TypeName)
					{
						continue;
					}
					if (std::string Found = FindDeclared(Class); !Found.empty())
					{
						return Found;
					}
					for (const std::string& Base : Class.BaseTypeNames)
					{
						if (std::string Found = FindMethodReturnType(Base, MethodName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					for (const std::string& Interface : Class.InterfaceTypeNames)
					{
						if (std::string Found = FindMethodReturnType(Interface, MethodName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					if (Interface.Name != TypeName)
					{
						continue;
					}
					if (std::string Found = FindDeclared(Interface); !Found.empty())
					{
						return Found;
					}
					for (const std::string& Base : Interface.BaseInterfaceNames)
					{
						if (std::string Found = FindMethodReturnType(Base, MethodName, Visited); !Found.empty())
						{
							return Found;
						}
					}
					return {};
				}
				return {};
			}

			bool IsUnsignedIntegerType(const std::string& TypeName) const
			{
				const std::string Base = BaseType(ResolveAlias(TypeName));
				return Base == "uint8" || Base == "uint16" || Base == "uint32" || Base == "uint64" || Base == "unsigned" || Base == "unsigned int" || Base == "unsigned long" || Base == "unsigned char" || Base == "unsigned short";
			}

			bool IsSignedIntegerType(const std::string& TypeName) const
			{
				const std::string Base = BaseType(ResolveAlias(TypeName));
				return Base == "int8" || Base == "int16" || Base == "int32" || Base == "int64" || Base == "int" || Base == "signed" || Base == "char" || Base == "signed int" || Base == "short" || Base == "signed short" || Base == "long" || Base == "signed long" || Base == "signed char";
			}

			std::string PromoteIntegerType(const std::string& TypeName) const
			{
				const std::string Base = BaseType(ResolveAlias(TypeName));
				if (Base == "uint64" || Base == "unsigned long")
				{
					return "uint64";
				}
				if (Base == "int64" || Base == "long" || Base == "signed long")
				{
					return "int64";
				}
				if (IsUnsignedIntegerType(Base))
				{
					return "unsigned int";
				}
				if (IsSignedIntegerType(Base))
				{
					return "int";
				}
				return TypeName;
			}

			std::string InferBinaryType(
			    const EBinaryOp Op,
			    const std::string& LeftType,
			    const std::string& RightType) const
			{
				if (Op >= EBinaryOp::Equal && Op <= EBinaryOp::LogicalOr)
				{
					return "bool";
				}
				const std::string Left = ResolveAlias(LeftType);
				const std::string Right = ResolveAlias(RightType);
				const std::string LeftBase = BaseType(Left);
				const std::string RightBase = BaseType(Right);
				if (Op == EBinaryOp::Add && (LeftBase == "string" || RightBase == "string" || LeftBase == "wstring" || RightBase == "wstring"))
				{
					return LeftBase == "wstring" || RightBase == "wstring" ? "wstring" : "string";
				}
				if (LeftBase == "double" || RightBase == "double")
				{
					return "double";
				}
				if (LeftBase == "float" || RightBase == "float")
				{
					return "float";
				}
				if (Op == EBinaryOp::ShiftLeft || Op == EBinaryOp::ShiftRight)
				{
					return PromoteIntegerType(Left);
				}
				if (LeftBase == "uint64" || RightBase == "uint64" || LeftBase == "unsigned long" || RightBase == "unsigned long")
				{
					return "uint64";
				}
				if (LeftBase == "int64" || RightBase == "int64" || LeftBase == "long" || RightBase == "long")
				{
					return "int64";
				}
				if (IsUnsignedIntegerType(Left) && IsUnsignedIntegerType(Right))
				{
					return "unsigned int";
				}
				if (IsSignedIntegerType(Left) && IsSignedIntegerType(Right))
				{
					return "int";
				}
				return !Left.empty() ? Left : Right;
			}

			std::string InferExprType(const FExpr& Expr) const
			{
				switch (Expr.Kind)
				{
				case EExprKind::IntegerLiteral:
					{
						const auto& Value = static_cast<const FIntegerLiteralExpr&>(Expr);
						return Value.bIs64 ? (Value.bUnsigned ? "uint64" : "int64")
						                   : (Value.bUnsigned ? "unsigned" : "int");
					}
				case EExprKind::FloatLiteral:
					return static_cast<const FFloatLiteralExpr&>(Expr).bFloat32 ? "float" : "double";
				case EExprKind::StringLiteral:
					return "string";
				case EExprKind::WStringLiteral:
					return "wstring";
				case EExprKind::BooleanLiteral:
					return "bool";
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
						const auto Local = LocalTypes.find(Name);
						if (Local != LocalTypes.end())
						{
							return Local->second;
						}
						const auto Field = CurrentFieldTypes.find(Name);
						if (Field != CurrentFieldTypes.end())
						{
							return Field->second;
						}
						if (const FVarDeclStmt* Global = ResolveGlobal(Name, &Expr.Location))
						{
							return Global->TypeName;
						}
						return ResolveTypeSymbol(Name, &Expr.Location);
					}
				case EExprKind::This:
					return CurrentTypeName;
				case EExprKind::Unary:
					{
						const auto& Node = static_cast<const FUnaryExpr&>(Expr);
						if (Node.Op == EUnaryOp::Not)
						{
							return "bool";
						}
						const std::string Operand = InferExprType(*Node.Operand);
						return IsUnsignedIntegerType(Operand) || IsSignedIntegerType(Operand)
						    ? PromoteIntegerType(Operand)
						    : Operand;
					}
				case EExprKind::Binary:
					{
						const auto& Node = static_cast<const FBinaryExpr&>(Expr);
						return InferBinaryType(
						    Node.Op, InferExprType(*Node.Left), InferExprType(*Node.Right));
					}
				case EExprKind::Assign:
					return InferExprType(*static_cast<const FAssignExpr&>(Expr).Target);
				case EExprKind::Conditional:
					return InferExprType(*static_cast<const FConditionalExpr&>(Expr).ThenExpr);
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
						if (HasStandardAttribute() && LocalTypes.count(Call.Callee) &&
						    BaseType(ResolveAlias(LocalTypes.at(Call.Callee))) == "attribute")
						{
							const auto Types = TypeArguments(LocalTypes.at(Call.Callee));
							if (!Types.empty()) return Types[0];
						}

						const FExprArgumentView Args = Call.GetArguments();
						if (const FVarDeclStmt* Global = ResolveGlobal(
						        Call.Callee, &Call.Location))
						{
							if (const std::string ReturnType = FunctionValueReturnType(
							        ResolveAlias(Global->TypeName));
							    !ReturnType.empty())
							{
								return ReturnType;
							}
						}
						if ((Call.Callee == "cast" || Call.Callee == "const_cast") && Call.TypeArgs.size() == 1)
						{
							return Call.TypeArgs[0];
						}
						if (Call.Callee == "try_cast" && Call.TypeArgs.size() == 1)
						{
							return "optional<" + Call.TypeArgs[0] + ">";
						}
						if (const std::string ReturnType = InferGenericCallReturnType(Call);
						    !ReturnType.empty())
						{
							return ReturnType;
						}
						if (const FFunctionDecl* Function = ResolveFunction(
						        Call.Callee, &Call.Location))
						{
							return Function->ReturnType;
						}
						if (TypeNames.find(BaseType(ResolveAlias(Call.Callee))) != TypeNames.end())
						{
							return Call.Callee;
						}
						if (Call.Callee == "abs" && Args.size() == 1 && Args[0])
						{
							return InferExprType(*Args[0]);
						}
						if ((Call.Callee == "min" || Call.Callee == "max") && Args.size() == 2 && Args[0] && Args[1])
						{
							return InferBinaryType(
							    EBinaryOp::Add, InferExprType(*Args[0]), InferExprType(*Args[1]));
						}
						if (Call.Callee == "to_int" || Call.Callee == "__read_int" || Call.Callee == "read_int")
						{
							return "int";
						}
						if (Call.Callee == "len" || Call.Callee == "__array_prepare_sort" || Call.Callee == "__find" || Call.Callee == "__channel_size" || Call.Callee == "__channel_capacity" || Call.Callee == "to_int64")
						{
							return "int64";
						}
						if (Call.Callee == "to_uint64")
						{
							return "uint64";
						}
						if (Call.Callee == "to_unsigned")
						{
							return "unsigned int";
						}
						if (Call.Callee == "__to_int8")
						{
							return "int8";
						}
						if (Call.Callee == "__to_uint8")
						{
							return "uint8";
						}
						if (Call.Callee == "__to_int16")
						{
							return "int16";
						}
						if (Call.Callee == "__to_uint16")
						{
							return "uint16";
						}
						if (Call.Callee == "to_float")
						{
							return "float";
						}
						if (Call.Callee == "to_double" || (Call.bStandardLibraryQualified && (Call.Callee == "now" || Call.Callee == "steady_now")) || Call.Callee == "__sqrt" || Call.Callee == "__sin" || Call.Callee == "__cos" || Call.Callee == "__tan" || Call.Callee == "__floor" || Call.Callee == "__ceil" || Call.Callee == "__round" || Call.Callee == "__trunc" || Call.Callee == "__pow" || Call.Callee == "__exp" || Call.Callee == "__log" || Call.Callee == "__log2" || Call.Callee == "__asin" || Call.Callee == "__acos" || Call.Callee == "__atan2" || Call.Callee == "__read_double" || Call.Callee == "read_double")
						{
							return "double";
						}
						if (Call.Callee == "to_string" || Call.Callee == "to_wstring" || Call.Callee == "format" || Call.Callee == "formatf" || Call.Callee == "__read_line" || Call.Callee == "read_line" || Call.Callee == "__read_string" || Call.Callee == "read_string" || Call.Callee == "__read_token" || Call.Callee == "read_token")
						{
							return "string";
						}
						if (Call.Callee == "__read_bool" || Call.Callee == "read_bool" || Call.Callee == "__isfinite" || Call.Callee == "__isnan")
						{
							return "bool";
						}
						if (Call.Callee == "range")
						{
							return "array<int>";
						}
						return Call.Callee;
					}
				case EExprKind::MethodCall:
					{
						const auto& Call = static_cast<const FMethodCallExpr&>(Expr);
						std::string NamespaceName;
						if (Call.Object && TryBuildNamespaceMemberName(*Call.Object, Call.Method, NamespaceName))
						{
							if (const FVarDeclStmt* Global = ResolveGlobal(
							        NamespaceName, &Call.Location))
							{
								if (const std::string ReturnType = FunctionValueReturnType(
								        ResolveAlias(Global->TypeName));
								    !ReturnType.empty())
								{
									return ReturnType;
								}
							}
							if (const FFunctionDecl* Function = ResolveFunction(
							        NamespaceName, &Call.Location))
							{
								return Function->ReturnType;
							}
						}
						if (Call.Object)
						{
							std::unordered_set<std::string> Visited;
							const std::string Type = FindMethodReturnType(
							    InferExprType(*Call.Object), Call.Method, Visited);
							if (!Type.empty())
							{
								return Type;
							}
						}
						if (Call.Method == "size" || Call.Method == "capacity" || Call.Method == "count")
						{
							return "int64";
						}
						if (Call.Method == "has_value")
						{
							return "bool";
						}
						if (Call.Object)
						{
							const std::string ObjectType = ResolveAlias(InferExprType(*Call.Object));
							const std::string ObjectBase = BaseType(ObjectType);
							const std::vector<std::string> Args = TypeArguments(ObjectType);
							if (Call.Method == "keys" && (ObjectBase == "map" || ObjectBase == "ordered_map") && Args.size() > 1)
							{
								return "array<" + Args[0] + ">";
							}
							if (Call.Method == "entries" && (ObjectBase == "map" || ObjectBase == "ordered_map") && Args.size() > 1)
							{
								return "array<pair<" + Args[0] + "," + Args[1] + ">>";
							}
							if (Call.Method == "values")
							{
								if ((ObjectBase == "map" || ObjectBase == "ordered_map") && Args.size() > 1)
								{
									return "array<" + Args[1] + ">";
								}
								if (!Args.empty())
								{
									return "array<" + Args[0] + ">";
								}
							}
							if ((Call.Method == "front" || Call.Method == "back" || Call.Method == "top" || Call.Method == "pop" || Call.Method == "pop_front" || Call.Method == "pop_back") && !Args.empty())
							{
								return Args[0];
							}
						}
						if ((Call.Method == "get" || Call.Method == "value_or") && Call.Object)
						{
							const std::string ObjectType = ResolveAlias(InferExprType(*Call.Object));
							const std::vector<std::string> Args = TypeArguments(ObjectType);
							if (BaseType(ObjectType) == "optional" && !Args.empty())
							{
								return Args.front();
							}
						}
						return {};
					}
				case EExprKind::MemberAccess:
					{
						const auto& Member = static_cast<const FMemberAccessExpr&>(Expr);
						std::string NamespaceName;
						if (Member.Object && TryBuildNamespaceMemberName(*Member.Object, Member.Member, NamespaceName))
						{
							if (const FVarDeclStmt* Global = ResolveGlobal(
							        NamespaceName, &Member.Location))
							{
								return Global->TypeName;
							}
							if (const std::string Type = ResolveTypeSymbol(NamespaceName, &Member.Location); !Type.empty())
							{
								return Type;
							}
						}
						if (Member.Object)
						{
							std::unordered_set<std::string> Visited;
							const std::string Type = FindFieldType(
							    InferExprType(*Member.Object), Member.Member, Visited);
							if (!Type.empty())
							{
								return Type;
							}
						}
						const auto Field = CurrentFieldTypes.find(Member.Member);
						return Field != CurrentFieldTypes.end() ? Field->second : std::string{};
					}
				case EExprKind::IndexAccess:
					{
						const auto& Index = static_cast<const FIndexAccessExpr&>(Expr);
						const std::string Container = ResolveAlias(InferExprType(*Index.Object));
						const std::vector<std::string> Args = TypeArguments(Container);
						const std::string Base = BaseType(Container);
						if ((Base == "map" || Base == "ordered_map") && Args.size() > 1)
						{
							return Args[1];
						}
						if (!Args.empty())
						{
							return Args.front();
						}
						return Base == "string" || Base == "wstring" ? Base : std::string{};
					}
				case EExprKind::ArrayInit:
					return static_cast<const FArrayInitExpr&>(Expr).TypeName;
				case EExprKind::MapInit:
					return static_cast<const FMapInitExpr&>(Expr).TypeName;
				default:
					return {};
				}
			}

			std::string InferComparisonOperandType(const FExpr& Expr) const
			{
				if (Expr.Kind == EExprKind::NullptrLiteral)
				{
					return "nullptr";
				}
				if (Expr.Kind == EExprKind::Conditional)
				{
					const auto& Conditional = static_cast<const FConditionalExpr&>(Expr);
					if (InferComparisonOperandType(*Conditional.ThenExpr) == "nullptr" &&
					    InferComparisonOperandType(*Conditional.ElseExpr) == "nullptr")
					{
						return "nullptr";
					}
				}
				// Null literals need their static conversion identity for member lookup;
				// unknown types and nullable object values retain ordinary inference.
				return ResolveAlias(InferExprType(Expr));
			}

			std::string CastTo(const std::string& TypeName, const std::string& Value) const
			{
				return TypeName.empty() || TypeName == "void"
				    ? Value
				    : "_vs_cast(" + QuotePython(TypeName) + ", " + Value + ")";
			}

			std::string EmitExpr(const FExpr& Expr, const std::string* TypeHint = nullptr)
			{
				if (bFailed)
				{
					return "None";
				}
				switch (Expr.Kind)
				{
				case EExprKind::IntegerLiteral:
					{
						const auto& Value = static_cast<const FIntegerLiteralExpr&>(Expr);
						if (Value.bIs64)
						{
							return Value.bUnsigned
							    ? std::to_string(Value.UnsignedValue64)
							    : std::to_string(Value.Value64);
						}
						return Value.bUnsigned ? std::to_string(Value.UnsignedValue) : std::to_string(Value.Value);
					}
				case EExprKind::FloatLiteral:
					{
						const auto& Value = static_cast<const FFloatLiteralExpr&>(Expr);
						std::ostringstream Text;
						Text << std::setprecision(17) << Value.Value;
						std::string Result = Text.str();
						if (Result.find_first_of(".eE") == std::string::npos)
						{
							Result += ".0";
						}
						return Value.bFloat32 ? "_VsFloat32(" + Result + ")" : Result;
					}
				case EExprKind::StringLiteral:
					return QuotePythonByteString(static_cast<const FStringLiteralExpr&>(Expr).Value);
				case EExprKind::WStringLiteral:
					return QuotePython(Utf16ToUtf8(static_cast<const FWStringLiteralExpr&>(Expr).Value));
				case EExprKind::BooleanLiteral:
					return static_cast<const FBooleanLiteralExpr&>(Expr).Value ? "True" : "False";
				case EExprKind::NullptrLiteral:
					return "None";
				case EExprKind::This:
					return "self";
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
						if (IsSuperReceiver(Expr))
						{
							Fail("Super receivers are not supported yet", Expr.Location);
							return "None";
						}
						return EmitIdentifier(Name, &Expr.Location);
					}
				case EExprKind::Unary:
					{
						const auto& Node = static_cast<const FUnaryExpr&>(Expr);
						if (Node.Op == EUnaryOp::Not)
						{
							return "(not _vs_condition(" + EmitExpr(*Node.Operand) + "))";
						}
						return "_vs_unary(" + QuotePython(InferExprType(Expr)) + ", " + QuotePython(Node.Op == EUnaryOp::Negate ? "neg" : "bitnot") + ", " + EmitExpr(*Node.Operand) + ")";
					}
				case EExprKind::Binary:
					{
						const auto& Node = static_cast<const FBinaryExpr&>(Expr);
						const std::string Left = EmitExpr(*Node.Left);
						const std::string Right = EmitExpr(*Node.Right);
						const char* Operators[] = {"+", "-", "*", "/", "%", "==", "!=", "<", "<=", ">", ">=", "and", "or", "&", "|", "^", "<<", ">>", "in"};
						if ((Node.Op >= EBinaryOp::Equal && Node.Op <= EBinaryOp::LogicalOr) || Node.Op == EBinaryOp::In)
						{
							if (Node.Op == EBinaryOp::LogicalAnd || Node.Op == EBinaryOp::LogicalOr)
							{
								return "(_vs_condition(" + Left + ") " + Operators[static_cast<std::size_t>(Node.Op)] +
								    " _vs_condition(" + Right + "))";
							}
							if (Node.Op >= EBinaryOp::Equal && Node.Op <= EBinaryOp::GreaterEqual)
							{
								const std::string LeftType = BaseType(ResolveAlias(InferExprType(*Node.Left)));
								const std::string RightType = BaseType(ResolveAlias(InferExprType(*Node.Right)));
								const bool bEquality = Node.Op == EBinaryOp::Equal || Node.Op == EBinaryOp::NotEqual;
								if (LeftType == RightType && (LeftType == "wstring" || (LeftType == "string" && bEquality)))
								{
									return "_vs_compare_text(" + Left + ", " + Right + ", " + QuotePython(Operators[static_cast<std::size_t>(Node.Op)]) + (LeftType == "wstring" ? ", True)" : ", False)");
								}
								const auto IsNumeric = [&](const std::string& Type)
								{
									return IsSignedIntegerType(Type) || IsUnsignedIntegerType(Type) || Type == "float" || Type == "double";
								};
								if (bEquality && !(IsNumeric(LeftType) && IsNumeric(RightType)))
								{
									const std::string Comparison = "_vs_equal(" + Left + ", " + Right + ", " +
									    QuotePython(LeftType) + ", " + QuotePython(RightType) + ')';
									return Node.Op == EBinaryOp::NotEqual ? "(not " + Comparison + ')' : Comparison;
								}
								if (!bEquality && !(IsNumeric(LeftType) && IsNumeric(RightType)))
								{
									const std::string Comparison = QuotePython(Operators[static_cast<std::size_t>(Node.Op)]) + ", " +
									    QuotePython(InferComparisonOperandType(*Node.Left)) + ", " +
									    QuotePython(InferComparisonOperandType(*Node.Right));
									return "_vs_ordered_compare(_vs_ordered_left(" + Left + ", " + Comparison + "), " +
									    Right + ", " + Comparison + ')';
								}
							}

							return "(" + Left + " " + Operators[static_cast<std::size_t>(Node.Op)] + " " +
							    Right + ")";
						}
						const char* Operations[] = {"add", "sub", "mul", "div", "mod", "", "", "", "", "", "", "", "", "and", "or", "xor", "shl", "shr", ""};
						return "_vs_binary(" + QuotePython(InferExprType(Expr)) + ", " + QuotePython(Operations[static_cast<std::size_t>(Node.Op)]) + ", " + Left + ", " + Right + ")";
					}
				case EExprKind::Assign:
					{
						const auto& Node = static_cast<const FAssignExpr&>(Expr);
						if (!Node.Target || Node.Target->Kind != EExprKind::Identifier || Node.bFromPostfixIncDec)
						{
							Fail("this assignment expression shape is not supported yet", Expr.Location);
							return "None";
						}
						const std::string Target = EmitExpr(*Node.Target);
						std::string Value = EmitExpr(*Node.Value);
						if (Node.bIsCompound)
						{
							Value = EmitCompound(
							    Node.CompoundOp, Target, Value, InferBinaryType(Node.CompoundOp, InferExprType(*Node.Target), InferExprType(*Node.Value)));
						}
						Value = CastTo(InferExprType(*Node.Target), Value);
						const std::string& Name =
						    static_cast<const FIdentifierExpr&>(*Node.Target).Name;
						if (LocalNames.find(Name) == LocalNames.end() && !CurrentTypeName.empty() &&
						    (bInStaticMethod || CurrentFields.find(Name) == CurrentFields.end()) &&
						    CurrentStaticFields.find(Name) != CurrentStaticFields.end())
						{
							std::unordered_set<std::string> Visited;
							const std::string Owner = FindStaticFieldOwner(CurrentTypeName, Name, Visited);
							return "_vs_static_set(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Name)) + ", " + Value + ")";
						}
						if (LocalNames.find(Name) == LocalNames.end() && CurrentFields.find(Name) == CurrentFields.end())
						{
							if (const FVarDeclStmt* Global = ResolveGlobal(Name, &Expr.Location))
							{
								return "_vs_global_set(" + QuotePython(GlobalStorageName(*Global)) + ", " + Value + ")";
							}
						}
						if (LocalNames.find(Name) == LocalNames.end() && CurrentFields.find(Name) != CurrentFields.end())
						{
							return "_vs_member_set(self, " + QuotePython(PythonIdentifier(Name)) + ", " + Value + ")";
						}
						return "(" + Target + " := " + Value + ")";
					}
				case EExprKind::Conditional:
					{
						const auto& Node = static_cast<const FConditionalExpr&>(Expr);
						return "(" + EmitExpr(*Node.ThenExpr) + " if _vs_condition(" + EmitExpr(*Node.Condition) + ") else " + EmitExpr(*Node.ElseExpr) + ")";
					}
				case EExprKind::Ref:
					{
						Fail("ref expressions are not supported yet", Expr.Location);
						return "None";
					}
				case EExprKind::Call:
					return EmitCall(static_cast<const FCallExpr&>(Expr));
				case EExprKind::MethodCall:
					return EmitMethodCall(static_cast<const FMethodCallExpr&>(Expr));
				case EExprKind::MemberAccess:
					{
						const auto& Node = static_cast<const FMemberAccessExpr&>(Expr);
						std::string NamespaceName;
						if (Node.Object && TryBuildNamespaceMemberName(*Node.Object, Node.Member, NamespaceName))
						{
							if (const FVarDeclStmt* Global = ResolveGlobal(
							        NamespaceName, &Node.Location))
							{
								return "_vs_global_get(" + QuotePython(GlobalStorageName(*Global)) + ")";
							}
							if (const FFunctionDecl* Function = ResolveFunction(
							        NamespaceName, &Node.Location))
							{
								return EmitFunctionValue(*Function, Node.Location);
							}
							if (const std::string Type = ResolveTypeSymbol(NamespaceName, &Node.Location); !Type.empty())
							{
								return PythonIdentifier(Type);
							}
						}
						std::unordered_set<std::string> Visited;
						const std::string StaticOwner = FindStaticFieldOwner(
						    InferExprType(*Node.Object), Node.Member, Visited);
						if (!StaticOwner.empty())
						{
							const std::string Value = "_vs_static_get(" + PythonIdentifier(StaticOwner) + ", " + QuotePython(PythonIdentifier(Node.Member)) + ")";
							const std::string Object = EmitExpr(*Node.Object);
							return Object == PythonIdentifier(StaticOwner) ? Value
							    : "(_vs_discard(" + Object + ") or " + Value + ")";
						}
						return EmitExpr(*Node.Object) + "." + PythonIdentifier(Node.Member);
					}
				case EExprKind::IndexAccess:
					{
						const auto& Node = static_cast<const FIndexAccessExpr&>(Expr);
						return "_vs_index(" + EmitExpr(*Node.Object) + ", " + EmitExpr(*Node.Index) + ")";
					}
				case EExprKind::ArrayInit:
					{
						const auto& Node = static_cast<const FArrayInitExpr&>(Expr);
						const std::string TypeName = !Node.TypeName.empty() ? Node.TypeName : TypeHint ? *TypeHint
						                                                                               : "array";
						const std::string Base = BaseType(ResolveAlias(TypeName));
						std::ostringstream Values;
						for (std::size_t Index = 0; Index < Node.Elements.size(); ++Index)
						{
							if (Index)
							{
								Values << ", ";
							}
							Values << EmitExpr(*Node.Elements[Index]);
						}
						const std::string TypeArgument = ", type_name=_vs_resolve_type_name(" + QuotePython(TypeName) + ")";
						if (Base == "set")
						{
							return "_VsSet([" + Values.str() + "]" + TypeArgument + ")";
						}
						if (Base == "deque")
						{
							return "_VsDeque([" + Values.str() + "]" + TypeArgument + ")";
						}
						if (Base == "queue")
						{
							return "_VsQueue([" + Values.str() + "]" + TypeArgument + ")";
						}
						if (Base == "stack")
						{
							return "_VsStack([" + Values.str() + "]" + TypeArgument + ")";
						}
						if (TypeNames.find(Base) != TypeNames.end())
						{
							return PythonIdentifier(Base) + "(" + Values.str() + ")";
						}
						return "_VsArray([" + Values.str() + "]" + TypeArgument + ")";
					}
				case EExprKind::MapInit:
					{
						const auto& Node = static_cast<const FMapInitExpr&>(Expr);
						const std::string TypeName = !Node.TypeName.empty()
						    ? Node.TypeName
						    : TypeHint ? *TypeHint
						               : "map";
						std::ostringstream Values;
						for (std::size_t Index = 0; Index < Node.Entries.size(); ++Index)
						{
							if (Index)
							{
								Values << ", ";
							}
							Values << EmitExpr(*Node.Entries[Index].Key) << ": " << EmitExpr(*Node.Entries[Index].Value);
						}
						return "_VsMap({" + Values.str() + "}, type_name=_vs_resolve_type_name(" + QuotePython(TypeName) + "))";
					}
				case EExprKind::Lambda:
					{
						// Python closures do not implement VeroScript capture snapshots,
						// receiver ownership, or typed lambda parameter scopes. Reject
						// every expression position, including returns and call arguments.
						Fail("source lambdas are not supported yet", Expr.Location);
						return "None";
					}
				default:
					{
						break;
					}
				}
				Fail("unsupported expression", Expr.Location);
				return "None";
			}

			std::string EmitCompound(
			    const EBinaryOp Op,
			    const std::string& Left,
			    const std::string& Right,
			    const std::string& TargetType)
			{
				const char* Operations[] = {"add", "sub", "mul", "div", "mod", "", "", "", "", "", "", "", "", "and", "or", "xor", "shl", "shr", ""};
				return "_vs_binary(" + QuotePython(TargetType) + ", " + QuotePython(Operations[static_cast<std::size_t>(Op)]) + ", " + Left + ", " + Right + ")";
			}

