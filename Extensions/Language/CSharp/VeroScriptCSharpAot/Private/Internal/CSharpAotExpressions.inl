// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			std::string DefaultValueForType(const std::string& SourceType)
			{
				const std::string Type = MapType(SourceType);
				if (Type == "VsString")
				{
					return "new VsString(string.Empty)";
				}
				if (Type == "string")
				{
					return "string.Empty";
				}
				std::string Base;
				std::vector<std::string> Args;
				if (SplitGenericType(ResolveAlias(SourceType), Base, Args) && Base == "pair" && !HasUserPairTemplate() && Args.size() == 2)
				{
					return "new " + Type + "(" + DefaultValueForType(Args[0]) + ", " + DefaultValueForType(Args[1]) + ")";
				}
				for (const std::string_view Prefix : {
				         std::string_view("List<"), std::string_view("Dictionary<"),
				         std::string_view("VsOrderedMap<"), std::string_view("VsMultiMap<"),
				         std::string_view("VsOrderedMultiMap<"), std::string_view("HashSet<"),
				         std::string_view("VsMultiSet<"), std::string_view("VsOrderedMultiSet<"),
				         std::string_view("Queue<"), std::string_view("VsPriorityQueue<"),
				         std::string_view("Stack<")})
				{
					if (Type.compare(0, Prefix.size(), Prefix) == 0)
					{
						return "new " + Type + "()";
					}
				}
				if (ActiveTypeParameters.find(NormalizeType(SourceType)) != ActiveTypeParameters.end())
				{
					return "VsDefault<" + Type + ">()";
				}
				return "default!";
			}

			std::string VariableValueType(const FVarDeclStmt& Variable)
			{
				std::string Type = ResolveAlias(Variable.TypeName);
				if (NormalizeType(Type) != "auto")
				{
					return Type;
				}
				if (Variable.Initializer)
				{
					Type = ResolveAlias(InferExprType(*Variable.Initializer));
				}
				if (!Type.empty() && NormalizeType(Type) != "auto")
				{
					return Type;
				}
				Fail("could not resolve inferred type for variable '" + Variable.Name + "'",
				    Variable.Location);
				return "object";
			}

			std::string EmitArguments(const FExprArgumentView Arguments)
			{
				std::ostringstream Result;
				for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
				{
					if (Index != 0)
					{
						Result << ", ";
					}
					Result << EmitExpr(*Arguments[Index]);
				}
				return Result.str();
			}

			std::string EmitOwnedArguments(const std::vector<std::unique_ptr<FExpr>>& Arguments)
			{
				return EmitArguments(FExprArgumentView(nullptr, &Arguments));
			}

			std::string DisplayTypeName(std::string Type) const
			{
				Type = Trim(ResolveAlias(Trim(std::move(Type))));
				std::string Base;
				std::vector<std::string> Args;
				if (!SplitGenericType(Type, Base, Args))
				{
					return NormalizeScalarType(std::move(Type));
				}
				std::ostringstream Result;
				Result << Base << '<';
				for (std::size_t Index = 0; Index < Args.size(); ++Index)
				{
					if (Index != 0)
					{
						Result << ',';
					}
					Result << DisplayTypeName(Args[Index]);
				}
				Result << '>';
				return Result.str();
			}

			bool IsDisplayCollection(const std::string& Type) const
			{
				std::string Base;
				std::vector<std::string> Args;
				if (!SplitGenericType(Type, Base, Args))
				{
					return false;
				}
				return Base == "array" || Base == "deque" || Base == "map" || Base == "ordered_map" || Base == "set" || Base == "queue" || Base == "stack";
			}

			std::string EmitTextValue(const FExpr& Expr)
			{
				const std::string Type = InferExprType(Expr);
				const std::string Value = EmitExpr(Expr);
				std::string Base;
				std::vector<std::string> Args;
				if (SplitGenericType(Type, Base, Args) && Base == "pair" && !HasUserPairTemplate() && Args.size() == 2)
				{
					const std::string First = DisplayTypeName(Args[0]);
					const std::string Second = DisplayTypeName(Args[1]);
					const std::string RuntimeName = "pair#" + std::to_string(First.size()) + ':' + First + std::to_string(Second.size()) + ':' + Second;
					return "VsNamed(" + Value + ", \"" + EscapeCSharpString(RuntimeName) + "\")";
				}
				return IsDisplayCollection(Type)
				    ? "VsTyped(" + Value + ", \"" + EscapeCSharpString(DisplayTypeName(Type)) + "\")"
				    : Value;
			}

			std::string EmitFormatArguments(const FCallExpr& Call)
			{
				std::ostringstream Result;
				for (std::size_t Index = 0; Index < Call.GetArguments().size(); ++Index)
				{
					if (Index != 0)
					{
						Result << ", ";
					}
					if (Index == 0)
					{
						Result << EmitExpr(*Call.GetArguments()[Index]);
					}
					else if (Call.GetArguments().size() == 2 && DisplayTypeName(InferExprType(*Call.GetArguments()[Index])) == "array<string>")
					{
						Result << EmitExpr(*Call.GetArguments()[Index]);
					}
					else
					{
						Result << EmitTextValue(*Call.GetArguments()[Index]);
					}
				}
				return Result.str();
			}

			std::string EmitExtensionCall(
			    const FMethodCallExpr& Call,
			    const FResolvedCall& Resolved)
			{
				if (!Call.Object || !Resolved.Decl)
				{
					return {};
				}
				const FFunctionDecl& Function = *Resolved.Decl;
				std::vector<std::string> ArgumentTypes{InferExprType(*Call.Object)};
				for (const FExpr* Argument : Call.GetArguments())
				{
					ArgumentTypes.push_back(InferExprType(*Argument));
				}
				const auto CallTypeArguments = ResolveFunctionTypeArguments(
				    Resolved, Call.TypeArgs, ArgumentTypes);
				const auto ParameterType = [&](const FFunctionParam& Parameter)
				{
					return SubstituteFunctionTypeArguments(Parameter.TypeName, CallTypeArguments);
				};
				std::ostringstream Arguments;
				const FFunctionParam& Receiver = Function.Parameters.front();
				if (Receiver.bIsRef)
				{
					if (Receiver.bIsConst)
					{
						Arguments << EmitExpr(*Call.Object, ParameterType(Receiver));
					}
					else if (!IsCSharpWritableRefTarget(*Call.Object))
					{
						Fail("writable ref extension receivers in C# AOT currently require a local or global variable",
						    Call.Location);
						return "default!";
					}
					else
					{
						Arguments << "ref " << EmitExpr(*Call.Object, ParameterType(Receiver));
					}
				}
				else
				{
					Arguments << EmitExpr(*Call.Object, ParameterType(Receiver));
				}
				for (std::size_t Index = 0; Index < Call.GetArguments().size(); ++Index)
				{
					Arguments << ", ";
					const bool bVariadic = Function.Parameters.back().bIsVariadic;
					const std::size_t ParameterIndex = bVariadic
					    ? std::min(Index + 1, Function.Parameters.size() - 1)
					    : Index + 1;
					const FFunctionParam* const Parameter = ParameterIndex < Function.Parameters.size()
					    ? &Function.Parameters[ParameterIndex]
					    : nullptr;
					Arguments << EmitScriptArgument(*Call.GetArguments()[Index], Parameter, Call.Location,
					    Parameter ? ParameterType(*Parameter) : std::string{});
				}
				for (std::size_t Index = Call.GetArguments().size() + 1;
				    Index < Function.Parameters.size(); ++Index)
				{
					const FFunctionParam& Parameter = Function.Parameters[Index];
					if (Parameter.bIsVariadic || !Parameter.DefaultValue)
					{
						break;
					}
					Arguments << ", " << EmitExpr(*Parameter.DefaultValue, ParameterType(Parameter));
				}

				std::ostringstream Result;
				Result << FunctionIdentifier(*Resolved.Decl);
				if (!Call.TypeArgs.empty())
				{
					Result << '<';
					for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
					{
						if (Index != 0)
						{
							Result << ", ";
						}
						Result << MapType(Call.TypeArgs[Index]);
					}
					Result << '>';
				}
				Result << '(' << Arguments.str() << ')';
				return Result.str();
			}

			std::string EmitCall(const FCallExpr& Call)
			{
				if (Call.Callee == "cast" && Call.TypeArgs.size() == 1 && Call.GetArguments().size() == 1 &&
				    Call.GetArguments()[0]->Kind == EExprKind::IntegerLiteral)
				{
					const auto Target = NormalizeType(ResolveAlias(Call.TypeArgs[0]));
					if (IsSignedIntegerType(Target) || IsUnsignedIntegerType(Target) ||
					    EnumUnderlyingTypes.count(CanonicalSymbol(Target)))
					{
						return "checked((" + MapType(Target) + ")(" + EmitExpr(*Call.GetArguments()[0]) + "))";
					}
				}

				if (Call.Callee == "__numeric_type" && Call.TypeArgs.size() == 1) return "VsNumericType<" + MapType(Call.TypeArgs[0]) + ">()";
				if (IsMethodBindingFactoryCall(Call) || IsWeakAttributeFactoryCall(Call))
				{
					const auto* Info = FindMethodBindingCodegenInfo(MethodBindings, Call.Location);
					if (!Info || !Info->bConstantName || Info->Selection.bHost ||
					    Call.Callee.find("weak") != std::string::npos)
					{
						Fail("C# AOT: weak, dynamic or host method binding requires the VeroScript runtime",
						    Call.Location);
						return "default!";
					}
					const bool Attribute = Info->FactoryName != "__std_bind_method";
					const std::string Function = Attribute ? "fn()->" + Call.TypeArgs[0] : Call.TypeArgs[0];
					std::vector<std::string> Parameters;
					std::string Return;
					Runtime::ParseFunctionType(Function, Parameters, Return);
					std::string TargetType = Call.TypeArgs.size() == 2 ? Call.TypeArgs[1] : InferExprType(*Call.GetArguments()[0]);
					std::string MethodType = TargetType, Payload;
					if (Info->bWrappedReceiver && IsBuiltinHandleType(TargetType, Payload))
					{
						MethodType = Payload;
					}

					const auto Saved = LocalTypes;
					std::vector<std::unique_ptr<FExpr>> Arguments;
					for (std::size_t I = 0; I < Parameters.size(); ++I)
					{
						const std::string Name = "___vs_arg" + std::to_string(I);
						LocalTypes[Name] = std::string(Runtime::StripReferenceTypeName(Parameters[I]));
						std::unique_ptr<FExpr> Arg = std::make_unique<FIdentifierExpr>(Name);
						if (Runtime::IsReferenceTypeName(Parameters[I]))
						{
							Arg = std::make_unique<FRefExpr>(std::move(Arg));
						}

						Arguments.push_back(std::move(Arg));
					}
					const auto Method = ResolveUserMethod(MethodType, Info->Selection.MethodName,
					    FExprArgumentView(nullptr, &Arguments), &Info->Selection);
					LocalTypes = Saved;
					if (!Method.Decl)
					{
						Fail("C# AOT: selected bound method cannot be represented", Call.Location);
						return "default!";
					}
					std::string LambdaParams, Forward;
					for (std::size_t I = 0; I < Parameters.size(); ++I)
					{
						if (I)
						{
							LambdaParams += ", ";
							Forward += ", ";
						}
						const std::string Ref = Runtime::IsReferenceTypeName(Parameters[I])
						    ? (Runtime::IsConstReferenceTypeName(Parameters[I]) ? "in " : "ref ")
						    : "";
						const std::string Name = "___vs_arg" + std::to_string(I);
						LambdaParams += Ref + MapType(Parameters[I]) + " " + Name;
						Forward += Ref + Name;
					}
					const std::string CallText = "___vs_target" +
					    std::string(Info->bWrappedReceiver ? ".value" : "") + "." +
					    EmittedUserMethodName(*Method.Decl) + "(" + Forward + ")";
					const std::string RefReturn = Runtime::IsReferenceTypeName(Return) ? "ref " : "";
					const std::string Bound = "VsBind<" + MapType(TargetType) + ", " + MapType(Function) +
					    ">(" + EmitExpr(*Call.GetArguments()[0]) + ", ___vs_target => (" + MapType(Function) +
					    ")((" + LambdaParams + ") => " + RefReturn + CallText + "))";
					return Attribute ? "VsBoundAttribute<" + MapType(Return) + ">(" + Bound + ")" : Bound;
				}

				const std::size_t GenericOpen = Call.Callee.find('<');
				const std::string ConstructorBase = GenericOpen == std::string::npos
				    ? Call.Callee
				    : Call.Callee.substr(0, GenericOpen);
				if ((ConstructorBase == "field_info" || ConstructorBase == "method_info") && (GenericOpen != std::string::npos || !Call.TypeArgs.empty()))
				{
					Fail("reflection descriptors are not supported by C# AOT; "
					     "use VeroScriptCSharp with the VM backend",
					    Call.Location);
					return "default!";
				}
				const FExprArgumentView TaskArgs = Call.GetArguments();
				if (Call.bStandardLibraryQualified && (Call.Callee == "__std_spawn" || Call.Callee == "__std_spawn_task") && !TaskArgs.empty() && ResolveAlias(InferExprType(*TaskArgs[0])) != "string")
				{
					Fail("callable task entry is not supported by C# AOT", Call.Location);
					return "default!";
				}
				std::string CallableType;
				const FExpr* CallableExpression = Call.CalleeExpr.get();
				if (CallableExpression)
				{
					CallableType = InferExprType(*CallableExpression);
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
				std::string AttributeBase;
				std::vector<std::string> AttributeArgs;
				if (SplitGenericType(ResolveAlias(CallableType), AttributeBase, AttributeArgs) &&
				    (AttributeBase == "attribute" && HasStandardAttribute()))
				{
					const std::string Object = CallableExpression
					    ? EmitExpr(*CallableExpression)
					    : (LocalEmissionNames.count(Call.Callee) ? LocalEmissionNames.at(Call.Callee)
					                                             : Identifier(Call.Callee));
					return Object + ".get()";
				}
				std::vector<std::string> CallableParams;
				std::string CallableReturn;
				if (Runtime::ParseFunctionType(ResolveAlias(CallableType),
				        CallableParams, CallableReturn))
				{
					if (CallableParams.size() != Call.GetArguments().size())
					{
						Fail("indirect callable argument count does not match its function type", Call.Location);
						return "default!";
					}
					std::ostringstream Result;
					if (CallableExpression)
					{
						Result << '(' << EmitExpr(*CallableExpression) << ')';
					}
					else if (LocalTypes.find(Call.Callee) != LocalTypes.end())
					{
						const auto Emitted = LocalEmissionNames.find(Call.Callee);
						Result << (Emitted == LocalEmissionNames.end()
						        ? Identifier(Call.Callee)
						        : Emitted->second);
					}
					else if (const FResolvedUserField Field = ResolveUserField(
					             ActiveTypeName, Call.Callee);
					    Field.Decl)
					{
						if (!ActiveThisEmission.empty() && !Field.Decl->bIsStatic)
						{
							Result << ActiveThisEmission << '.';
						}
						Result << EmittedUserFieldName(*Field.Decl);
					}
					else if (const FVarDeclStmt* Global = ResolveGlobal(Call.Callee))
					{
						Result << GlobalIdentifier(*Global);
					}
					Result << '(';
					for (std::size_t Index = 0; Index < Call.GetArguments().size(); ++Index)
					{
						if (Index != 0)
						{
							Result << ", ";
						}
						const std::string& ParameterType = CallableParams[Index];
						const FExpr* Argument = Call.GetArguments()[Index];
						if (Runtime::IsReferenceTypeName(ParameterType))
						{
							Result << (Runtime::IsConstReferenceTypeName(ParameterType) ? "in " : "ref ");
							if (Argument->Kind == EExprKind::Ref)
							{
								Argument = static_cast<const FRefExpr&>(*Argument).Operand.get();
							}
						}
						Result << EmitExpr(*Argument,
						    std::string(Runtime::StripReferenceTypeName(ParameterType)));
					}
					Result << ')';
					return Result.str();
				}
				if (CallableExpression)
				{
					Fail("indirect call target is not function-typed", Call.Location);
					return "default!";
				}
				const FResolvedCall ResolvedCall = ResolveCall(Call);
				std::vector<std::string> ArgumentTypes;
				for (const FExpr* Argument : Call.GetArguments())
				{
					ArgumentTypes.push_back(InferExprType(*Argument));
				}
				const auto TypeArguments = ResolveFunctionTypeArguments(
				    ResolvedCall, Call.TypeArgs, ArgumentTypes);
				std::ostringstream ArgumentStream;
				for (std::size_t Index = 0; Index < Call.GetArguments().size(); ++Index)
				{
					if (Index != 0)
					{
						ArgumentStream << ", ";
					}
					const FFunctionParam* Parameter = nullptr;
					if (ResolvedCall.Decl && !ResolvedCall.Decl->Parameters.empty())
					{
						const std::size_t ParameterIndex = ResolvedCall.Decl->Parameters.back().bIsVariadic
						    ? std::min(Index, ResolvedCall.Decl->Parameters.size() - 1)
						    : Index;
						if (ParameterIndex < ResolvedCall.Decl->Parameters.size())
						{
							Parameter = &ResolvedCall.Decl->Parameters[ParameterIndex];
						}
					}
					ArgumentStream << EmitScriptArgument(*Call.GetArguments()[Index], Parameter, Call.Location,
					    Parameter ? SubstituteFunctionTypeArguments(Parameter->TypeName, TypeArguments) : std::string{});
				}
				if (ResolvedCall.Decl)
				{
					for (std::size_t Index = Call.GetArguments().size();
					    Index < ResolvedCall.Decl->Parameters.size(); ++Index)
					{
						const FFunctionParam& Parameter = ResolvedCall.Decl->Parameters[Index];
						if (Parameter.bIsVariadic)
						{
							break;
						}
						if (!Parameter.DefaultValue)
						{
							break;
						}
						if (ArgumentStream.tellp() > 0)
						{
							ArgumentStream << ", ";
						}
						ArgumentStream << EmitExpr(*Parameter.DefaultValue,
						    SubstituteFunctionTypeArguments(Parameter.TypeName, TypeArguments));
					}
				}
				const std::string Args = ArgumentStream.str();
				const std::string& Name = Call.Callee;
				std::string ConstructedUserType = Name;
				if (!Call.TypeArgs.empty() && Name.find('<') == std::string::npos)
				{
					ConstructedUserType += '<';
					for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
					{
						if (Index != 0)
						{
							ConstructedUserType += ',';
						}
						ConstructedUserType += Call.TypeArgs[Index];
					}
					ConstructedUserType += '>';
				}
				std::string BuiltinBase;
				std::vector<std::string> BuiltinArgs;
				if (SplitGenericType(ConstructedUserType, BuiltinBase, BuiltinArgs) &&
				    ((BuiltinBase == "attribute" && HasStandardAttribute()) || BuiltinBase == "optional"))
				{
					return "new " + MapType(ConstructedUserType) + "(" + Args + ")";
				}

				if (BuiltinBase == "pair" && BuiltinArgs.size() == 2 && !HasUserPairTemplate())
				{
					return Call.GetArguments().empty()
					    ? DefaultValueForType(ConstructedUserType)
					    : "new " + MapType(ConstructedUserType) + "(" + Args + ")";
				}
				std::string HandlePayload;
				if (Name == "handle" && Call.TypeArgs.empty() && Call.GetArguments().size() == 1 && !HasNonGenericHandleType() && IsBuiltinHandleType("handle<int>", HandlePayload))
				{
					ConstructedUserType = "handle<" + InferExprType(*Call.GetArguments().front()) + ">";
				}
				if (IsBuiltinHandleType(ConstructedUserType, HandlePayload))
				{
					std::string PayloadValue;
					if (Call.GetArguments().empty())
					{
						// A struct field is initialized without executing its user
						// constructor in the VM. C# new/default cannot reproduce that
						// for arbitrary structs or an open payload parameter.
						if (ActiveTypeParameters.find(NormalizeType(HandlePayload)) != ActiveTypeParameters.end())
						{
							Fail("handle<T>() with an open payload type is not supported by C# source emission; "
							     "supply an explicit payload",
							    Call.Location);
						}
						PayloadValue = DefaultValueForType(HandlePayload);
						const std::string UserPayload = ResolveUserTypeSymbol(HandlePayload);
						for (const auto& Struct : Program->Structs)
						{
							if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
							{
								continue;
							}
							if (CanonicalSymbol(Struct.Name) == UserPayload)
							{
								Fail("handle<T>() with a struct payload is not supported by C# source emission; "
								     "supply an explicit payload",
								    Call.Location);
							}
						}
					}
					else if (Call.GetArguments().size() == 1)
					{
						PayloadValue = EmitExpr(*Call.GetArguments().front(), HandlePayload);
					}
					else
					{
						Fail("handle<T> constructor accepts at most one payload", Call.Location);
						return "default!";
					}
					return "new " + MapType(ConstructedUserType) + "(" + PayloadValue + ")";
				}
				if (!ResolveUserTypeSymbol(ConstructedUserType).empty())
				{
					const FResolvedUserConstructor Constructor = ResolveUserConstructor(
					    ConstructedUserType, Call.GetArguments());
					if (Constructor.Decl)
					{
						return "new " + MapType(ConstructedUserType) + "(" + EmitUserCallArguments(Call.GetArguments(), Constructor.Decl->Parameters, Constructor.OwnerType, Call.Location) + ")";
					}
					if (Call.GetArguments().empty())
					{
						return "new " + MapType(ConstructedUserType) + "()";
					}
					Fail("could not resolve user constructor for '" + ConstructedUserType + "'",
					    Call.Location);
					return "default!";
				}
				if (!ActiveTypeName.empty())
				{
					const FResolvedUserMethod Method = ResolveUserMethod(
					    ActiveTypeName, Name, Call.GetArguments());
					if (Method.Decl)
					{
						return ((!ActiveThisEmission.empty() && !Method.Decl->bIsStatic)
						               ? ActiveThisEmission + "."
						               : std::string{}) +
						    EmittedUserMethodName(*Method.Decl) + "(" + EmitUserCallArguments(Call.GetArguments(), Method.Decl->Parameters, Method.OwnerType, Call.Location) + ")";
					}
				}
				const std::size_t ContainerOpen = Name.find('<');
				const std::string ContainerBase = ContainerOpen == std::string::npos
				    ? Name
				    : Name.substr(0, ContainerOpen);
				if ((ContainerBase == "array" || ContainerBase == "deque" || ContainerBase == "map" || ContainerBase == "ordered_map" || ContainerBase == "multimap" || ContainerBase == "ordered_multimap" || ContainerBase == "set" || ContainerBase == "multiset" || ContainerBase == "ordered_multiset" || ContainerBase == "queue" || ContainerBase == "priority_queue" || ContainerBase == "stack") && (ContainerOpen != std::string::npos || !Call.TypeArgs.empty()))
				{
					if (ContainerOpen != std::string::npos)
					{
						return "new " + MapType(Name) + "(" + Args + ")";
					}
					std::ostringstream Type;
					Type << ContainerBase << '<';
					for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
					{
						if (Index != 0)
						{
							Type << ',';
						}
						Type << Call.TypeArgs[Index];
					}
					Type << '>';
					return "new " + MapType(Type.str()) + "(" + Args + ")";
				}
				if (Name == "print")
				{
					if (Call.GetArguments().size() == 1)
					{
						return "VsPrint(" + EmitTextValue(*Call.GetArguments().front()) + ")";
					}
					return "VsPrintFormat(" + EmitFormatArguments(Call) + ")";
				}
				if (Name == "eprint")
				{
					return "VsEprint(" + EmitTextValue(*Call.GetArguments().front()) + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_write")
				{
					return "VsConsoleWrite(false, VsText(" + Args + "))";
				}
				if (Call.bStandardLibraryQualified && Name == "console_error")
				{
					return "VsConsoleWrite(true, VsText(" + Args + "))";
				}
				if (Call.bStandardLibraryQualified && Name == "console_flush")
				{
					return "Console.Out.Flush()";
				}
				if (Call.bStandardLibraryQualified && Name == "console_clear")
				{
					return "VsConsoleClear()";
				}
				if (Call.bStandardLibraryQualified && Name == "console_supports_color")
				{
					return "VsConsoleSupportsColor(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_supports_cursor")
				{
					return "VsConsoleSupportsCursor(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_supports_clear")
				{
					return "VsConsoleSupportsClear(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_is_output_terminal")
				{
					return "VsConsoleIsOutputTerminal(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_set_color")
				{
					return "VsConsoleSetColor(VsText(" + EmitExpr(*Call.Arguments[0]) + "), VsText(" +
					    EmitExpr(*Call.Arguments[1]) + "))";
				}
				if (Call.bStandardLibraryQualified && Name == "console_reset_style")
				{
					return "VsConsoleResetStyle(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_clear_line")
				{
					return "VsConsoleClearLine(VsText(" + Args + "))";
				}
				if (Call.bStandardLibraryQualified && Name == "console_move_cursor")
				{
					return "VsConsoleMoveCursor(VsToInt64(" + EmitExpr(*Call.Arguments[0]) + "), VsToInt64(" +
					    EmitExpr(*Call.Arguments[1]) + "))";
				}
				if (Call.bStandardLibraryQualified && Name == "console_set_cursor_visible")
				{
					return "VsConsoleSetCursorVisible(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_width")
				{
					return "VsConsoleWidth(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_height")
				{
					return "VsConsoleHeight(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_is_interactive")
				{
					return "VsConsoleIsInteractive()";
				}
				if (Name == "format" || Name == "__format")
				{
					return "VsFormat(" + EmitFormatArguments(Call) + ")";
				}
				if (Name == "printf" || Name == "formatf" || Name == "__format_printf")
				{
					return Name == "printf"
					    ? "VsPrintfFormat(" + EmitFormatArguments(Call) + ")"
					    : "VsFormatPrintf(" + EmitFormatArguments(Call) + ")";
				}
				if (Name == "len" || Name == "__array_prepare_sort")
				{
					return "VsLen(" + Args + ")";
				}
				if (Name == "__string_starts_with") return "VsStringStarts(" + Args + ")";
				if (Name == "__string_ends_with") return "VsStringEnds(" + Args + ")";
				if (Name == "__string_last_find") return "VsStringLastFind(" + Args + ")";
				if (Name == "__string_repeat") return "VsStringRepeat(" + Args + ")";
				if (Name == "__string_replace") return "VsStringReplace(" + Args + ")";
				if (Name == "__string_trim") return "VsStringTrim(" + Args + ")";
				if (Name == "__array_reverse") return "VsArrayReverse(" + Args + ")";
				if (Name == "__array_rotate") return "VsArrayRotate(" + Args + ")";
				if (Name == "__array_shuffle") return "VsArrayShuffle(" + Args + ")";
				if (Name == "__random_next_uint") return "VsRandomNext(" + Args + ")";
				if (Name == "__random_index") return "VsRandomIndex(" + Args + ")";
				if (Name == "__find")
				{
					return "VsFind(" + Args + ")";
				}
				if (Name == "__substr")
				{
					return "VsSubstr(" + Args + ")";
				}
				if (Name == "__char_code")
				{
					return "VsCharCode(" + Args + ")";
				}
				if (Name == "assert")
				{
					return "VsAssert(" + Args + ")";
				}
				if (Name == "exit")
				{
					return "VsExit(" + Args + ")";
				}
				if (Name == "range")
				{
					return "VsRange(" + Args + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "now")
				{
					return "global::System.DateTimeOffset.UtcNow.ToUnixTimeMilliseconds() / 1000.0";
				}
				if (Call.bStandardLibraryQualified && Name == "steady_now")
				{
					return "(double)global::System.Diagnostics.Stopwatch.GetTimestamp() / global::System.Diagnostics.Stopwatch.Frequency";
				}
				if (Name == "to_string")
				{
					return "VsToString(" + EmitTextValue(*Call.GetArguments().front()) + ")";
				}
				if (Name == "to_wstring")
				{
					return "VsToWString(" + EmitTextValue(*Call.GetArguments().front()) + ")";
				}
				if (Name == "__to_int8")
				{
					return "VsToInt8(" + Args + ")";
				}
				if (Name == "__to_uint8")
				{
					return "VsToUInt8(" + Args + ")";
				}
				if (Name == "__to_int16")
				{
					return "VsToInt16(" + Args + ")";
				}
				if (Name == "__to_uint16")
				{
					return "VsToUInt16(" + Args + ")";
				}
				if (Name == "to_int")
				{
					return "VsToInt(" + Args + ")";
				}
				if (Name == "to_int64")
				{
					return "VsToInt64(" + Args + ")";
				}
				if (Name == "to_unsigned")
				{
					return "VsToUnsigned(" + Args + ")";
				}
				if (Name == "to_uint64")
				{
					return "VsToUInt64(" + Args + ")";
				}
				if (Name == "to_float")
				{
					return "VsToFloat(" + Args + ")";
				}
				if (Name == "to_double")
				{
					return "VsToDouble(" + Args + ")";
				}
				if (Name == "abs")
				{
					return "VsAbs(" + Args + ")";
				}
				if (Name == "min" || Name == "max")
				{
					const std::string Type = NormalizeType(InferExprType(Call));
					if (!Type.empty() && Call.GetArguments().size() == 2)
					{
						return std::string(Name == "min" ? "VsMin(" : "VsMax(") + "(" + MapType(Type) + ")(" + EmitExpr(*Call.GetArguments()[0]) + "), (" + MapType(Type) + ")(" + EmitExpr(*Call.GetArguments()[1]) + "))";
					}
				}
				if (Name == "__sqrt")
				{
					return "Math.Sqrt(VsToDouble(" + Args + "))";
				}
				if (Name == "__sin")
				{
					return "Math.Sin(VsToDouble(" + Args + "))";
				}
				if (Name == "__cos")
				{
					return "Math.Cos(VsToDouble(" + Args + "))";
				}
				if (Name == "__tan")
				{
					return "Math.Tan(VsToDouble(" + Args + "))";
				}
				if (Name == "__floor")
				{
					return "Math.Floor(VsToDouble(" + Args + "))";
				}
				if (Name == "__ceil")
				{
					return "Math.Ceiling(VsToDouble(" + Args + "))";
				}
				if (Name == "__round")
				{
					return "Math.Round(VsToDouble(" + Args + "), MidpointRounding.AwayFromZero)";
				}
				if (Name == "__trunc")
				{
					return "Math.Truncate(VsToDouble(" + Args + "))";
				}
				if (Name == "__pow")
				{
					return "Math.Pow(" + Args + ")";
				}
				if (Name == "__exp")
				{
					return "Math.Exp(VsToDouble(" + Args + "))";
				}
				if (Name == "__log")
				{
					return "Math.Log(VsToDouble(" + Args + "))";
				}
				if (Name == "__log2")
				{
					return "Math.Log2(VsToDouble(" + Args + "))";
				}
				if (Name == "__asin")
				{
					return "Math.Asin(VsToDouble(" + Args + "))";
				}
				if (Name == "__acos")
				{
					return "Math.Acos(VsToDouble(" + Args + "))";
				}
				if (Name == "__atan2")
				{
					if (Call.GetArguments().size() != 2)
					{
						Fail("__atan2 expects two arguments", Call.Location);
						return "default!";
					}
					return "Math.Atan2(VsToDouble(" + EmitExpr(*Call.GetArguments()[0]) + "), VsToDouble(" + EmitExpr(*Call.GetArguments()[1]) + "))";
				}
				if (Name == "__isfinite")
				{
					return "double.IsFinite(VsToDouble(" + Args + "))";
				}
				if (Name == "__isnan")
				{
					return "double.IsNaN(VsToDouble(" + Args + "))";
				}
				if (HostBindings)
				{
					if (const FHostFunctionDesc* Function = HostBindings->FindFunction(Name))
					{
						std::ostringstream Result;
						Result << HostMethodName("function:" + Name) << '(';
						for (std::size_t Index = 0; Index < Call.GetArguments().size(); ++Index)
						{
							if (Index != 0)
							{
								Result << ", ";
							}
							const std::uint8_t Flag = Index < Function->ParamFlags.size()
							    ? Function->ParamFlags[Index]
							    : 0;
							Result << EmitHostArgument(*Call.GetArguments()[Index], Flag, Call.Location);
						}
						Result << ')';
						return Result.str();
					}
					if (const FHostTypeDesc* Type = ResolveHostType(Name))
					{
						if (const FHostMemberDesc* Constructor = ResolveHostMember(*Type, Type->Name,
						        {EHostMemberKind::Constructor}, Call.GetArguments()))
						{
							return EmitHostMemberCall(*Type, *Constructor, Call.GetArguments());
						}
					}
				}

				const std::string FunctionSymbol = ResolvedCall.Symbol.empty()
				    ? ResolveFunctionSymbol(Name)
				    : ResolvedCall.Symbol;
				if (FunctionNames.find(FunctionSymbol) == FunctionNames.end())
				{
					Fail("builtin or intrinsic '" + Name + "' is not implemented", Call.Location);
					return "default!";
				}
				std::ostringstream Result;
				if (ResolvedCall.Decl)
				{
					Result << FunctionIdentifier(*ResolvedCall.Decl);
				}
				else
				{
					Result << FunctionIdentifierForSymbol(FunctionSymbol);
				}
				if (!Call.TypeArgs.empty())
				{
					Result << '<';
					for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
					{
						if (Index != 0)
						{
							Result << ", ";
						}
						Result << MapType(Call.TypeArgs[Index]);
					}
					Result << '>';
				}
				Result << '(' << Args << ')';
				return Result.str();
			}

			std::string ConvertForTarget(
			    const std::string& Expression,
			    const std::string& SourceType,
			    const std::string& TargetType)
			{
				std::string AttributeBase;
				std::vector<std::string> AttributeArgs;
				if (SplitGenericType(ResolveAlias(SourceType), AttributeBase, AttributeArgs) &&
				    (AttributeBase == "attribute" && HasStandardAttribute()) &&
				    NormalizeType(ResolveAlias(SourceType)) != NormalizeType(ResolveAlias(TargetType)))
				{
					return "(" + Expression + ").get()";
				}

				if (SplitGenericType(ResolveAlias(TargetType), AttributeBase, AttributeArgs) &&
				    (AttributeBase == "attribute" && HasStandardAttribute()) &&
				    NormalizeType(ResolveAlias(SourceType)) != NormalizeType(ResolveAlias(TargetType)))
				{
					return "new " + MapType(TargetType) + "(" + Expression + ")";
				}

				std::string Target = NormalizeType(ResolveAlias(TargetType));
				std::string Source = NormalizeType(ResolveAlias(SourceType));
				if (Target.empty() || Target == "auto" || Target == Source) return Expression;
				std::string HandlePayload;
				if (Source != "nullptr" && IsBuiltinHandleType(Target, HandlePayload))
				{
					std::string SourceHandlePayload;
					if (IsBuiltinHandleType(Source, SourceHandlePayload))
					{
						return Expression;
					}
					return "new " + MapType(Target) + "(" + ConvertForTarget(Expression, Source, HandlePayload) + ")";
				}
				if (const auto Enum = EnumUnderlyingTypes.find(CanonicalSymbol(Target));
				    Enum != EnumUnderlyingTypes.end() && ScopedEnumTypes.find(CanonicalSymbol(Target)) == ScopedEnumTypes.end())
				{
					Target = NormalizeType(Enum->second);
				}
				if (const auto Enum = EnumUnderlyingTypes.find(CanonicalSymbol(Source));
				    Enum != EnumUnderlyingTypes.end())
				{
					Source = NormalizeType(Enum->second);
				}
				if (!IsNumericType(Target) || !IsNumericType(Source))
				{
					return Expression;
				}
				if (IsSignedIntegerType(Target) || IsUnsignedIntegerType(Target))
				{
					if (Source == "float" || Source == "double")
					{
						const char* Conversion = Target == "char" ? "VsToInt8"
						    : Target == "unsigned char"           ? "VsToUInt8"
						    : Target == "short"                   ? "VsToInt16"
						    : Target == "unsigned short"          ? "VsToUInt16"
						    : Target == "int"                     ? "VsToInt"
						    : Target == "unsigned int"            ? "VsToUnsigned"
						    : Target == "int64"                   ? "VsToInt64"
						                                          : "VsToUInt64";
						return std::string(Conversion) + "(" + Expression + ")";
					}
					return "checked((" + MapType(Target) + ")(" + Expression + "))";
				}
				if (Target == "float")
				{
					return "VsToFloat(" + Expression + ")";
				}
				if (Target == "double")
				{
					return "((double)(" + Expression + "))";
				}
				return Expression;
			}

			std::string EmitFloatingOperation(
			    const std::string& Left,
			    const std::string& LeftType,
			    const std::string& Right,
			    const std::string& RightType,
			    const EBinaryOp Operation,
			    const std::string& PromotedType)
			{
				const std::string ConvertedLeft = ConvertForTarget(Left, LeftType, PromotedType);
				const std::string ConvertedRight = ConvertForTarget(Right, RightType, PromotedType);
				if (Operation == EBinaryOp::Divide || Operation == EBinaryOp::Modulo)
				{
					return std::string(Operation == EBinaryOp::Divide ? "VsDivide(" : "VsRemainder(") + ConvertedLeft + ", " + ConvertedRight + ")";
				}
				return "(" + ConvertedLeft + " " + BinaryOperator(Operation) + " " + ConvertedRight + ")";
			}

			std::string EmitExpr(const FExpr& Expr, const std::string& ExpectedType = {})
			{
				std::string HandlePayload;
				if (Expr.Kind == EExprKind::Call && IsBuiltinHandleType(ExpectedType, HandlePayload))
				{
					const auto& Call = static_cast<const FCallExpr&>(Expr);
					if (Call.Callee == "handle" && Call.TypeArgs.empty() && !HasNonGenericHandleType())
					{
						FCallExpr TypedCall(ResolveAlias(ExpectedType), {});
						TypedCall.Location = Call.Location;
						TypedCall.BorrowArgumentsFrom(Call.GetArguments());
						return EmitCall(TypedCall);
					}
				}
				std::string Expression = EmitExprCore(Expr, ExpectedType);
				if (Expr.Kind == EExprKind::Assign)
				{
					Expression = '(' + Expression + ')';
				}
				return ExpectedType.empty() ? Expression
				                            : ConvertForTarget(Expression, InferExprType(Expr), ExpectedType);
			}

			std::string EmitStatementExpression(const FExpr& Expr)
			{
				// C# permits an assignment as a statement, but not a parenthesized
				// assignment. Nested value expressions still go through EmitExpr.
				return EmitExprCore(Expr);
			}

			void CollectReferencedLocals(
			    const FExpr& Expr,
			    const std::unordered_set<std::string>& Candidates,
			    std::unordered_set<std::string>& OutNames,
			    std::unordered_set<std::string>* const OutTypes = nullptr,
			    std::unordered_set<std::string>* const OutBindingChanges = nullptr) const
			{
				const auto VisitType = [&](const std::string& TypeName)
				{
					if (OutTypes && !TypeName.empty())
					{
						OutTypes->insert(TypeName);
					}
				};
				const auto Visit = [&](const std::unique_ptr<FExpr>& Value)
				{
					if (Value)
					{
						CollectReferencedLocals(*Value, Candidates, OutNames, OutTypes, OutBindingChanges);
					}
				};
				switch (Expr.Kind)
				{
				case EExprKind::CharacterLiteral:
					return;
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
						if (Candidates.find(Name) != Candidates.end())
						{
							OutNames.insert(Name);
						}
						return;
					}
				case EExprKind::Unary:
					{
						Visit(static_cast<const FUnaryExpr&>(Expr).Operand);
						return;
					}
				case EExprKind::Binary:
					{
						Visit(static_cast<const FBinaryExpr&>(Expr).Left);
						Visit(static_cast<const FBinaryExpr&>(Expr).Right);
						return;
					}
				case EExprKind::Assign:
					{
						const auto& Assign = static_cast<const FAssignExpr&>(Expr);
						if (OutBindingChanges && !Assign.bIsCompound && Assign.Target && Assign.Target->Kind == EExprKind::Identifier)
						{
							const auto& Name = static_cast<const FIdentifierExpr&>(*Assign.Target).Name;
							if (Candidates.count(Name))
							{
								OutBindingChanges->insert(Name);
							}
						}
						Visit(Assign.Target);
						Visit(static_cast<const FAssignExpr&>(Expr).Value);
						return;
					}
				case EExprKind::Conditional:
					{
						Visit(static_cast<const FConditionalExpr&>(Expr).Condition);
						Visit(static_cast<const FConditionalExpr&>(Expr).ThenExpr);
						Visit(static_cast<const FConditionalExpr&>(Expr).ElseExpr);
						return;
					}
				case EExprKind::Call:
					{
						const auto& Call = static_cast<const FCallExpr&>(Expr);
						for (const auto& Type : Call.TypeArgs)
						{
							VisitType(Type);
						}
						if (Candidates.find(Call.Callee) != Candidates.end())
						{
							OutNames.insert(Call.Callee);
						}
						Visit(Call.CalleeExpr);
						for (const FExpr* Argument : Call.GetArguments())
						{
							if (Argument)
							{
								CollectReferencedLocals(*Argument, Candidates, OutNames, OutTypes, OutBindingChanges);
							}
						}
						return;
					}
				case EExprKind::MemberAccess:
					{
						Visit(static_cast<const FMemberAccessExpr&>(Expr).Object);
						return;
					}
				case EExprKind::MethodCall:
					{
						const auto& Call = static_cast<const FMethodCallExpr&>(Expr);
						for (const auto& Type : Call.TypeArgs)
						{
							VisitType(Type);
						}
						Visit(Call.Object);
						for (const FExpr* Argument : Call.GetArguments())
						{
							if (Argument)
							{
								CollectReferencedLocals(*Argument, Candidates, OutNames, OutTypes, OutBindingChanges);
							}
						}
						return;
					}
				case EExprKind::IndexAccess:
					{
						Visit(static_cast<const FIndexAccessExpr&>(Expr).Object);
						Visit(static_cast<const FIndexAccessExpr&>(Expr).Index);
						return;
					}
				case EExprKind::ArrayInit:
					{
						VisitType(static_cast<const FArrayInitExpr&>(Expr).TypeName);
						for (const auto& Element : static_cast<const FArrayInitExpr&>(Expr).Elements)
						{
							Visit(Element);
						}
						return;
					}
				case EExprKind::MapInit:
					{
						VisitType(static_cast<const FMapInitExpr&>(Expr).TypeName);
						for (const FMapInitEntry& Entry : static_cast<const FMapInitExpr&>(Expr).Entries)
						{
							Visit(Entry.Key);
							Visit(Entry.Value);
						}
						return;
					}
				case EExprKind::Ref:
					{
						const auto& Ref = static_cast<const FRefExpr&>(Expr);
						if (OutBindingChanges && Ref.Operand && Ref.Operand->Kind == EExprKind::Identifier)
						{
							const auto& Name = static_cast<const FIdentifierExpr&>(*Ref.Operand).Name;
							if (Candidates.count(Name))
							{
								OutBindingChanges->insert(Name);
							}
						}
						Visit(Ref.Operand);
						return;
					}
				case EExprKind::Lambda:
					{
						const auto& Nested = static_cast<const FLambdaExpr&>(Expr);
						for (const auto& Capture : Nested.Captures)
						{
							if (Capture.Initializer)
							{
								Visit(Capture.Initializer);
							}
							else if (Candidates.count(Capture.Name))
							{
								OutNames.insert(Capture.Name);
							}
						}
						VisitType(Nested.ReturnType);
						auto NestedCandidates = Candidates;
						for (const auto& Capture : Nested.Captures)
						{
							if (Capture.Initializer)
							{
								NestedCandidates.erase(Capture.Name);
							}
						}
						for (const FFunctionParam& Parameter : Nested.Parameters)
						{
							VisitType(Parameter.TypeName);
							NestedCandidates.erase(Parameter.Name);
						}
						std::unordered_set<std::string> NestedChanges;
						auto* const NestedBindingChanges = OutBindingChanges ? &NestedChanges : nullptr;
						if (Nested.Body)
						{
							CollectReferencedLocals(*Nested.Body, NestedCandidates, OutNames, OutTypes, NestedBindingChanges);
						}
						if (Nested.ExpressionBody)
						{
							CollectReferencedLocals(*Nested.ExpressionBody, NestedCandidates, OutNames, OutTypes, NestedBindingChanges);
						}
						for (const auto& Name : NestedChanges)
						{
							const bool bReferenceDefault = Nested.CaptureKind == ELambdaCaptureKind::Reference && !Nested.HasCapture(Name, false);
							if (bReferenceDefault ||
							    Nested.HasCapture(Name, true))
							{
								OutBindingChanges->insert(Name);
							}
						}
						return;
					}
				default:
					return;
				}
			}

			void CollectReferencedLocals(
			    const FStmt& Statement,
			    const std::unordered_set<std::string>& Candidates,
			    std::unordered_set<std::string>& OutNames,
			    std::unordered_set<std::string>* const OutTypes = nullptr,
			    std::unordered_set<std::string>* const OutBindingChanges = nullptr) const
			{
				const auto VisitType = [&](const std::string& TypeName)
				{
					if (OutTypes && !TypeName.empty())
					{
						OutTypes->insert(TypeName);
					}
				};
				const auto VisitExpr = [&](const std::unique_ptr<FExpr>& Value)
				{
					if (Value)
					{
						CollectReferencedLocals(*Value, Candidates, OutNames, OutTypes, OutBindingChanges);
					}
				};
				const auto VisitBlock = [&](const std::unique_ptr<FBlockStmt>& Value)
				{
					if (Value)
					{
						CollectReferencedLocals(*Value, Candidates, OutNames, OutTypes, OutBindingChanges);
					}
				};
				switch (Statement.Kind)
				{
				case EStmtKind::Block:
					{
						auto BlockCandidates = Candidates;
						for (const auto& Child : static_cast<const FBlockStmt&>(Statement).Statements)
						{
							if (Child)
							{
								CollectReferencedLocals(*Child, BlockCandidates, OutNames, OutTypes, OutBindingChanges);
							}
							if (Child && Child->Kind == EStmtKind::VarDecl)
							{
								BlockCandidates.erase(static_cast<const FVarDeclStmt&>(*Child).Name);
							}
							else if (Child && Child->Kind == EStmtKind::VarDeclGroup)
							{
								for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(*Child).Declarations)
								{
									if (Declaration)
									{
										BlockCandidates.erase(Declaration->Name);
									}
								}
							}
						}
						return;
					}
				case EStmtKind::Expr:
					{
						VisitExpr(static_cast<const FExprStmt&>(Statement).Expression);
						return;
					}
				case EStmtKind::TypeAlias:
					{
						VisitType(static_cast<const FTypeAliasStmt&>(Statement).TypeName);
						return;
					}
				case EStmtKind::VarDecl:
					{
						VisitType(static_cast<const FVarDeclStmt&>(Statement).TypeName);
						VisitExpr(static_cast<const FVarDeclStmt&>(Statement).Initializer);
						return;
					}
				case EStmtKind::VarDeclGroup:
					{
						auto GroupCandidates = Candidates;
						for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(Statement).Declarations)
						{
							if (!Declaration)
							{
								continue;
							}
							VisitType(Declaration->TypeName);
							if (Declaration->Initializer)
							{
								CollectReferencedLocals(
								    *Declaration->Initializer, GroupCandidates, OutNames, OutTypes, OutBindingChanges);
							}
							GroupCandidates.erase(Declaration->Name);
						}
						return;
					}
				case EStmtKind::Return:
					{
						VisitExpr(static_cast<const FReturnStmt&>(Statement).Value);
						return;
					}
				case EStmtKind::Throw:
					{
						VisitExpr(static_cast<const FThrowStmt&>(Statement).Value);
						return;
					}
				case EStmtKind::If:
					{
						VisitExpr(static_cast<const FIfStmt&>(Statement).Condition);
						VisitBlock(static_cast<const FIfStmt&>(Statement).ThenBranch);
						VisitBlock(static_cast<const FIfStmt&>(Statement).ElseBranch);
						return;
					}
				case EStmtKind::While:
					{
						VisitExpr(static_cast<const FWhileStmt&>(Statement).Condition);
						VisitBlock(static_cast<const FWhileStmt&>(Statement).Body);
						return;
					}
				case EStmtKind::DoWhile:
					{
						VisitBlock(static_cast<const FDoWhileStmt&>(Statement).Body);
						VisitExpr(static_cast<const FDoWhileStmt&>(Statement).Condition);
						return;
					}
				case EStmtKind::For:
					{
						const auto& For = static_cast<const FForStmt&>(Statement);
						auto LoopCandidates = Candidates;
						if (For.Init)
						{
							CollectReferencedLocals(*For.Init, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
						}
						if (For.Init && For.Init->Kind == EStmtKind::VarDecl)
						{
							LoopCandidates.erase(static_cast<const FVarDeclStmt&>(*For.Init).Name);
						}
						else if (For.Init && For.Init->Kind == EStmtKind::VarDeclGroup)
						{
							for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(*For.Init).Declarations)
							{
								if (Declaration)
								{
									LoopCandidates.erase(Declaration->Name);
								}
							}
						}
						for (const auto& InitExpression : For.InitExpressions)
						{
							if (InitExpression)
							{
								CollectReferencedLocals(
								    *InitExpression, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
							}
						}
						if (For.Condition)
						{
							CollectReferencedLocals(*For.Condition, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
						}
						if (For.Step)
						{
							CollectReferencedLocals(*For.Step, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
						}
						for (const auto& StepExpression : For.StepExpressions)
						{
							if (StepExpression)
							{
								CollectReferencedLocals(
								    *StepExpression, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
							}
						}
						if (For.Body)
						{
							CollectReferencedLocals(*For.Body, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
						}
						return;
					}
				case EStmtKind::ForEach:
					{
						const auto& For = static_cast<const FForEachStmt&>(Statement);
						VisitType(For.ElementTypeName);
						VisitType(For.KeyTypeName);
						VisitExpr(For.Collection);
						auto LoopCandidates = Candidates;
						LoopCandidates.erase(For.ElementName);
						LoopCandidates.erase(For.KeyName);
						if (For.Body)
						{
							CollectReferencedLocals(*For.Body, LoopCandidates, OutNames, OutTypes, OutBindingChanges);
						}
						return;
					}
				case EStmtKind::Switch:
					{
						const auto& Switch = static_cast<const FSwitchStmt&>(Statement);
						VisitExpr(Switch.Discriminant);
						for (const FSwitchCase& Case : Switch.Cases)
						{
							for (const auto& Label : Case.Labels)
							{
								VisitExpr(Label);
							}
							VisitBlock(Case.Body);
						}
						return;
					}
				case EStmtKind::Try:
					{
						const auto& Try = static_cast<const FTryStmt&>(Statement);
						VisitBlock(Try.TryBlock);
						for (const FCatchClause& Clause : Try.Catches)
						{
							VisitType(Clause.TypeName);
							auto CatchCandidates = Candidates;
							if (!Clause.Name.empty())
							{
								CatchCandidates.erase(Clause.Name);
							}
							if (Clause.Body)
							{
								CollectReferencedLocals(*Clause.Body, CatchCandidates, OutNames, OutTypes, OutBindingChanges);
							}
						}
						VisitBlock(Try.FinallyBlock);
						return;
					}
				default:
					return;
				}
			}

			bool ReferencesActiveReceiver(
			    const FExpr& Expr,
			    const std::unordered_set<std::string>& ShadowedNames) const
			{
				const auto Visit = [&](const std::unique_ptr<FExpr>& Value)
				{
					return Value && ReferencesActiveReceiver(*Value, ShadowedNames);
				};
				switch (Expr.Kind)
				{
				case EExprKind::This:
					return true;
				case EExprKind::CharacterLiteral:
					return false;
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
						if (ShadowedNames.find(Name) != ShadowedNames.end())
						{
							return false;
						}
						const FResolvedUserField Field = ResolveUserField(ActiveTypeName, Name);
						return Field.Decl && !Field.Decl->bIsStatic;
					}
				case EExprKind::Unary:
					return Visit(static_cast<const FUnaryExpr&>(Expr).Operand);
				case EExprKind::Binary:
					return Visit(static_cast<const FBinaryExpr&>(Expr).Left) || Visit(static_cast<const FBinaryExpr&>(Expr).Right);
				case EExprKind::Assign:
					return Visit(static_cast<const FAssignExpr&>(Expr).Target) || Visit(static_cast<const FAssignExpr&>(Expr).Value);
				case EExprKind::Conditional:
					return Visit(static_cast<const FConditionalExpr&>(Expr).Condition) || Visit(static_cast<const FConditionalExpr&>(Expr).ThenExpr) || Visit(static_cast<const FConditionalExpr&>(Expr).ElseExpr);
				case EExprKind::Call:
					{
						const auto& Call = static_cast<const FCallExpr&>(Expr);
						if (Visit(Call.CalleeExpr))
						{
							return true;
						}
						if (!Call.CalleeExpr && ShadowedNames.find(Call.Callee) == ShadowedNames.end())
						{
							const FResolvedUserField Field = ResolveUserField(
							    ActiveTypeName, Call.Callee);
							if (Field.Decl && !Field.Decl->bIsStatic)
							{
								return true;
							}
							const FResolvedUserMethod Method = ResolveUserMethod(
							    ActiveTypeName, Call.Callee, Call.GetArguments());
							if (Method.Decl && !Method.Decl->bIsStatic)
							{
								return true;
							}
						}
						for (const auto& Argument : Call.Arguments)
						{
							if (Visit(Argument))
							{
								return true;
							}
						}
						return false;
					}
				case EExprKind::MemberAccess:
					return Visit(static_cast<const FMemberAccessExpr&>(Expr).Object);
				case EExprKind::MethodCall:
					{
						const auto& Call = static_cast<const FMethodCallExpr&>(Expr);
						if (Visit(Call.Object))
						{
							return true;
						}
						for (const auto& Argument : Call.Arguments)
						{
							if (Visit(Argument))
							{
								return true;
							}
						}
						return false;
					}
				case EExprKind::IndexAccess:
					return Visit(static_cast<const FIndexAccessExpr&>(Expr).Object) || Visit(static_cast<const FIndexAccessExpr&>(Expr).Index);
				case EExprKind::ArrayInit:
					{
						for (const auto& Element : static_cast<const FArrayInitExpr&>(Expr).Elements)
						{
							if (Visit(Element))
							{
								return true;
							}
						}
						return false;
					}
				case EExprKind::MapInit:
					{
						for (const FMapInitEntry& Entry : static_cast<const FMapInitExpr&>(Expr).Entries)
						{
							if (Visit(Entry.Key) || Visit(Entry.Value))
							{
								return true;
							}
						}
						return false;
					}
				case EExprKind::Ref:
					return Visit(static_cast<const FRefExpr&>(Expr).Operand);
				case EExprKind::Lambda:
					{
						const auto& Nested = static_cast<const FLambdaExpr&>(Expr);
						auto NestedShadowed = ShadowedNames;
						for (const auto& Capture : Nested.Captures)
						{
							if (Capture.Initializer)
							{
								if (Visit(Capture.Initializer)) return true;
								NestedShadowed.insert(Capture.Name);
							}
						}
						for (const FFunctionParam& Parameter : Nested.Parameters)
						{
							NestedShadowed.insert(Parameter.Name);
						}
						return (Nested.Body && ReferencesActiveReceiver(*Nested.Body, NestedShadowed)) || (Nested.ExpressionBody && ReferencesActiveReceiver(*Nested.ExpressionBody, NestedShadowed));
					}
				default:
					return false;
				}
			}

			bool ReferencesActiveReceiver(
			    const FStmt& Statement,
			    const std::unordered_set<std::string>& ShadowedNames) const
			{
				const auto VisitExpr = [&](const std::unique_ptr<FExpr>& Value)
				{
					return Value && ReferencesActiveReceiver(*Value, ShadowedNames);
				};
				const auto VisitBlock = [&](const std::unique_ptr<FBlockStmt>& Value,
				                            const std::unordered_set<std::string>& Names)
				{
					return Value && ReferencesActiveReceiver(*Value, Names);
				};
				switch (Statement.Kind)
				{
				case EStmtKind::Block:
					{
						auto BlockNames = ShadowedNames;
						for (const auto& Child : static_cast<const FBlockStmt&>(Statement).Statements)
						{
							if (Child && ReferencesActiveReceiver(*Child, BlockNames))
							{
								return true;
							}
							if (Child && Child->Kind == EStmtKind::VarDecl)
							{
								BlockNames.insert(static_cast<const FVarDeclStmt&>(*Child).Name);
							}
							else if (Child && Child->Kind == EStmtKind::VarDeclGroup)
							{
								for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(*Child).Declarations)
								{
									if (Declaration)
									{
										BlockNames.insert(Declaration->Name);
									}
								}
							}
						}
						return false;
					}
				case EStmtKind::Expr:
					return VisitExpr(static_cast<const FExprStmt&>(Statement).Expression);
				case EStmtKind::VarDecl:
					return VisitExpr(static_cast<const FVarDeclStmt&>(Statement).Initializer);
				case EStmtKind::VarDeclGroup:
					{
						auto GroupNames = ShadowedNames;
						for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(Statement).Declarations)
						{
							if (!Declaration)
							{
								continue;
							}
							if (Declaration->Initializer && ReferencesActiveReceiver(*Declaration->Initializer, GroupNames))
							{
								return true;
							}
							GroupNames.insert(Declaration->Name);
						}
						return false;
					}
				case EStmtKind::Return:
					return VisitExpr(static_cast<const FReturnStmt&>(Statement).Value);
				case EStmtKind::Throw:
					return VisitExpr(static_cast<const FThrowStmt&>(Statement).Value);
				case EStmtKind::If:
					{
						const auto& If = static_cast<const FIfStmt&>(Statement);
						return VisitExpr(If.Condition) || VisitBlock(If.ThenBranch, ShadowedNames) || VisitBlock(If.ElseBranch, ShadowedNames);
					}
				case EStmtKind::While:
					{
						const auto& While = static_cast<const FWhileStmt&>(Statement);
						return VisitExpr(While.Condition) || VisitBlock(While.Body, ShadowedNames);
					}
				case EStmtKind::DoWhile:
					{
						const auto& DoWhile = static_cast<const FDoWhileStmt&>(Statement);
						return VisitBlock(DoWhile.Body, ShadowedNames) || VisitExpr(DoWhile.Condition);
					}
				case EStmtKind::For:
					{
						const auto& For = static_cast<const FForStmt&>(Statement);
						auto LoopNames = ShadowedNames;
						if (For.Init && ReferencesActiveReceiver(*For.Init, LoopNames))
						{
							return true;
						}
						if (For.Init && For.Init->Kind == EStmtKind::VarDecl)
						{
							LoopNames.insert(static_cast<const FVarDeclStmt&>(*For.Init).Name);
						}
						else if (For.Init && For.Init->Kind == EStmtKind::VarDeclGroup)
						{
							for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(*For.Init).Declarations)
							{
								if (Declaration)
								{
									LoopNames.insert(Declaration->Name);
								}
							}
						}
						for (const auto& InitExpression : For.InitExpressions)
						{
							if (InitExpression && ReferencesActiveReceiver(*InitExpression, LoopNames))
							{
								return true;
							}
						}
						if ((For.Condition && ReferencesActiveReceiver(*For.Condition, LoopNames)) || (For.Step && ReferencesActiveReceiver(*For.Step, LoopNames)))
						{
							return true;
						}
						for (const auto& StepExpression : For.StepExpressions)
						{
							if (StepExpression && ReferencesActiveReceiver(*StepExpression, LoopNames))
							{
								return true;
							}
						}
						return VisitBlock(For.Body, LoopNames);
					}
				case EStmtKind::ForEach:
					{
						const auto& For = static_cast<const FForEachStmt&>(Statement);
						if (VisitExpr(For.Collection))
						{
							return true;
						}
						auto LoopNames = ShadowedNames;
						LoopNames.insert(For.ElementName);
						return VisitBlock(For.Body, LoopNames);
					}
				case EStmtKind::Switch:
					{
						const auto& Switch = static_cast<const FSwitchStmt&>(Statement);
						if (VisitExpr(Switch.Discriminant))
						{
							return true;
						}
						for (const FSwitchCase& Case : Switch.Cases)
						{
							for (const auto& Label : Case.Labels)
							{
								if (VisitExpr(Label))
								{
									return true;
								}
							}
							if (VisitBlock(Case.Body, ShadowedNames))
							{
								return true;
							}
						}
						return false;
					}
				case EStmtKind::Try:
					{
						const auto& Try = static_cast<const FTryStmt&>(Statement);
						if (VisitBlock(Try.TryBlock, ShadowedNames))
						{
							return true;
						}
						for (const FCatchClause& Clause : Try.Catches)
						{
							auto CatchNames = ShadowedNames;
							if (!Clause.Name.empty())
							{
								CatchNames.insert(Clause.Name);
							}
							if (VisitBlock(Clause.Body, CatchNames))
							{
								return true;
							}
						}
						return VisitBlock(Try.FinallyBlock, ShadowedNames);
					}
				default:
					return false;
				}
			}

			std::string EmitLambda(const FLambdaExpr& Lambda, const std::string& ExpectedType)
			{
				std::vector<std::string> ExpectedParams;
				std::string ExpectedReturn;
				std::string FunctionType = ResolveAlias(ExpectedType);
				if (!Runtime::ParseFunctionType(FunctionType, ExpectedParams, ExpectedReturn))
				{
					FunctionType = InferExprType(Lambda);
					if (!Runtime::ParseFunctionType(FunctionType, ExpectedParams, ExpectedReturn))
					{
						Fail("cannot infer lambda parameter and return types without a function-typed context",
						    Lambda.Location);
						return "default!";
					}
				}
				if (ExpectedParams.size() != Lambda.Parameters.size())
				{
					Fail("lambda parameter count does not match its function type", Lambda.Location);
					return "default!";
				}

				std::vector<std::string> ParamTypes;
				ParamTypes.reserve(Lambda.Parameters.size());
				for (std::size_t Index = 0; Index < Lambda.Parameters.size(); ++Index)
				{
					const FFunctionParam& Parameter = Lambda.Parameters[Index];
					std::string Type = Parameter.TypeName.empty()
					    ? ExpectedParams[Index]
					    : ResolveAlias(Parameter.TypeName);
					if (Parameter.bIsRef)
					{
						Type = Parameter.bIsConst ? "const ref " + Type : "ref " + Type;
					}
					if (CanonicalFunctionComponent(std::string(Runtime::StripReferenceTypeName(Type))) != CanonicalFunctionComponent(std::string(Runtime::StripReferenceTypeName(ExpectedParams[Index]))))
					{
						Fail("lambda parameter type conflicts with its function type", Lambda.Location);
						return "default!";
					}
					ParamTypes.push_back(std::move(Type));
				}
				const std::string ReturnType = Lambda.ReturnType.empty()
				    ? ExpectedReturn
				    : ResolveAlias(Lambda.ReturnType);
				if (CanonicalFunctionComponent(std::string(Runtime::StripReferenceTypeName(ReturnType))) != CanonicalFunctionComponent(std::string(Runtime::StripReferenceTypeName(ExpectedReturn))))
				{
					Fail("lambda return type conflicts with its function type", Lambda.Location);
					return "default!";
				}

				std::unordered_map<std::string, std::string> InitializedTypes;
				std::unordered_map<std::string, std::string> InitializedValues;
				for (const auto& Capture : Lambda.Captures)
				{
					if (!Capture.Initializer)
					{
						continue;
					}
					if (Capture.bByReference)
					{
						Fail("initialized reference captures require the Core AOT exporter", Capture.Location);
						return "default!";
					}
					const auto Type = ResolveAlias(std::string(Runtime::StripReferenceTypeName(InferExprType(*Capture.Initializer))));
					if (Type.empty() || Type == "auto")
					{
						Fail("cannot resolve initialized capture type: " + Capture.Name, Capture.Location);
						return "default!";
					}
					InitializedTypes.emplace(Capture.Name, Type);
					std::string Value = EmitExpr(*Capture.Initializer, Type);
					std::vector<std::string> FunctionParameters;
					std::string FunctionReturn;
					if (Runtime::ParseFunctionType(Type, FunctionParameters, FunctionReturn))
					{
						// A method group has no standalone tuple-element type in C#.
						Value = "((" + MapType(Type) + ")(" + Value + "))";
					}
					InitializedValues.emplace(Capture.Name, std::move(Value));
				}
				std::unordered_set<std::string> ExplicitReferences;
				for (const auto& Name : Lambda.GetCaptureNames(true))
				{
					ExplicitReferences.insert(Name);
				}
				std::unordered_set<std::string> CandidateNames;
				for (const std::string& Name : LocalVariableNames)
				{
					CandidateNames.insert(Name);
				}
				for (const FFunctionParam& Parameter : Lambda.Parameters)
				{
					CandidateNames.erase(Parameter.Name);
				}
				for (const auto& Capture : InitializedTypes)
				{
					CandidateNames.erase(Capture.first);
				}
				std::unordered_set<std::string> ReferencedNames;
				std::unordered_set<std::string> CaptureBindingChanges;
				if (Lambda.Body)
				{
					CollectReferencedLocals(*Lambda.Body, CandidateNames, ReferencedNames, nullptr, &CaptureBindingChanges);
				}
				if (Lambda.ExpressionBody)
				{
					CollectReferencedLocals(*Lambda.ExpressionBody, CandidateNames, ReferencedNames, nullptr, &CaptureBindingChanges);
				}
				std::vector<std::string> ValueCaptures;
				std::unordered_set<std::string> SeenValues;
				for (const auto& Capture : Lambda.Captures)
				{
					if (!Capture.bByReference && SeenValues.insert(Capture.Name).second)
					{
						ValueCaptures.push_back(Capture.Name);
					}
				}
				if (Lambda.CaptureKind == ELambdaCaptureKind::Implicit)
				{
					std::vector<std::string> ImplicitValues(ReferencedNames.begin(), ReferencedNames.end());
					std::sort(ImplicitValues.begin(), ImplicitValues.end());
					for (const auto& Name : ImplicitValues)
					{
						if (!ExplicitReferences.count(Name) && SeenValues.insert(Name).second)
						{
							ValueCaptures.push_back(Name);
						}
					}
				}
				std::unordered_set<std::string> ReferenceCaptures;
				for (const auto& Name : Lambda.GetCaptureNames(true))
				{
					ReferenceCaptures.insert(Name);
				}
				if (Lambda.CaptureKind == ELambdaCaptureKind::Reference)
				{
					std::unordered_set<std::string> ExplicitValues;
					for (const auto& Name : Lambda.GetCaptureNames(false))
					{
						ExplicitValues.insert(Name);
					}
					for (const std::string& Name : ReferencedNames)
					{
						if (ExplicitValues.find(Name) == ExplicitValues.end())
						{
							ReferenceCaptures.insert(Name);
						}
					}
				}
				for (const std::string& Name : ReferenceCaptures)
				{
					if (LocalRefNames.find(Name) != LocalRefNames.end())
					{
						Fail("C# cannot preserve an escaping reference capture of ref parameter '" + Name + "'; capture it by value or use the VM backend", Lambda.Location);
						return "default!";
					}
				}

				std::vector<std::pair<std::string, std::string>> Snapshots;
				for (const std::string& Name : ValueCaptures)
				{
					if (InitializedValues.count(Name))
					{
						Snapshots.emplace_back(Name, InitializedValues.at(Name));
						continue;
					}
					if (LocalVariableNames.find(Name) == LocalVariableNames.end())
					{
						continue;
					}
					const std::string Type = ResolveUserTypeSymbol(LocalTypes.at(Name));
					if (!Lambda.bMutable && CaptureBindingChanges.count(Name) &&
					    std::any_of(Program->Structs.begin(), Program->Structs.end(),
					        [&](const auto& S)
					{
						return CanonicalSymbol(S.Name) == Type &&
						    S.TypeParams.size() == UserTypeArity(LocalTypes.at(Name));
					}))
					{
						Fail("rebinding or borrowing value-captured struct '" + Name + "' requires managed capture storage; use the VM backend", Lambda.Location);
						return "default!";
					}
					const auto Emitted = LocalEmissionNames.find(Name);
					Snapshots.emplace_back(Name, Emitted == LocalEmissionNames.end() ? Identifier(Name) : Emitted->second);
				}
				std::string ReceiverCaptureName;
				const bool bAnnotatedThis = Lambda.bCapturesThis.load(std::memory_order_acquire);
				bool bDetectedThis = false;
				// Semantic analysis annotates ordinary and instantiated lambdas. Only
				// scan the AST for open generic bodies that may not have been analyzed;
				// this avoids copying scope state and walking every normal lambda twice.
				if (!bAnnotatedThis && bActiveCallableHasThis)
				{
					auto ReceiverShadowedNames = LocalVariableNames;
					for (const auto& Capture : InitializedTypes)
					{
						ReceiverShadowedNames.insert(Capture.first);
					}
					for (const FFunctionParam& Parameter : Lambda.Parameters)
					{
						ReceiverShadowedNames.insert(Parameter.Name);
					}
					bDetectedThis = (Lambda.Body && ReferencesActiveReceiver(*Lambda.Body, ReceiverShadowedNames)) || (Lambda.ExpressionBody && ReferencesActiveReceiver(*Lambda.ExpressionBody, ReceiverShadowedNames));
				}
				const bool bCapturesThis = !ActiveTypeName.empty() && (bAnnotatedThis || bDetectedThis);
				if (bCapturesThis && Lambda.CaptureKind == ELambdaCaptureKind::None)
				{
					Fail("a captureless lambda cannot capture this", Lambda.Location);
					return "default!";
				}
				if (bCapturesThis)
				{
					ReceiverCaptureName = "__vs_this";
					const auto NameIsUsed = [&](const std::string& Name)
					{
						return std::any_of(Snapshots.begin(), Snapshots.end(),
						           [&](const auto& Snapshot)
						{
							return Snapshot.first == Name;
						}) ||
						    std::any_of(Lambda.Parameters.begin(), Lambda.Parameters.end(),
						        [&](const FFunctionParam& Parameter)
						{
							return Parameter.Name == Name;
						});
					};
					while (NameIsUsed(ReceiverCaptureName))
					{
						ReceiverCaptureName.push_back('_');
					}
					Snapshots.emplace_back(ReceiverCaptureName,
					    ActiveThisEmission.empty() ? "this" : ActiveThisEmission);
				}
				const std::string CaptureParameter = Snapshots.empty()
				    ? std::string{}
				    : AllocateGeneratedLocalName("__capture");

				const auto SavedLocalTypes = LocalTypes;
				const auto SavedLocalEmissionNames = LocalEmissionNames;
				const auto SavedLocalVariableNames = LocalVariableNames;
				const auto SavedLocalConstNames = LocalConstNames;
				const auto SavedLocalRefNames = LocalRefNames;
				const std::string SavedReturnType = ActiveReturnType;
				const std::string SavedThisEmission = ActiveThisEmission;
				ActiveReturnType = ReturnType;
				for (const auto& Capture : InitializedTypes)
				{
					BindLocal(Capture.first, Capture.second, AllocateSourceLocalName(Capture.first, false), !Lambda.bMutable, false);
				}
				for (std::size_t Index = 0; Index < Lambda.Parameters.size(); ++Index)
				{
					const std::string& Name = Lambda.Parameters[Index].Name;
					BindLocal(Name,
					    std::string(Runtime::StripReferenceTypeName(ParamTypes[Index])),
					    AllocateSourceLocalName(Name, false), Lambda.Parameters[Index].bIsConst,
					    Lambda.Parameters[Index].bIsRef);
				}
				for (std::size_t Index = 0; Index < Snapshots.size(); ++Index)
				{
					LocalEmissionNames[Snapshots[Index].first] = Snapshots.size() == 1
					    ? CaptureParameter
					    : CaptureParameter + ".Item" + std::to_string(Index + 1);
					// A value snapshot of a reference alias owns a new binding.
					LocalRefNames.erase(Snapshots[Index].first);
				}
				if (bCapturesThis)
				{
					ActiveThisEmission = Snapshots.size() == 1
					    ? CaptureParameter
					    : CaptureParameter + ".Item" + std::to_string(Snapshots.size());
					for (const auto& [Name, Type] : LocalTypes)
					{
						if (LocalVariableNames.find(Name) != LocalVariableNames.end())
						{
							continue;
						}
						const FResolvedUserField Field = ResolveUserField(ActiveTypeName, Name);
						if (Field.Decl && !Field.Decl->bIsStatic)
						{
							LocalEmissionNames[Name] = ActiveThisEmission + "." + EmittedUserFieldName(*Field.Decl);
						}
					}
				}

				std::ostringstream LambdaText;
				LambdaText << "((" << MapType(FunctionType) << ")(";
				const bool bHasReferenceCapture = Lambda.CaptureKind == ELambdaCaptureKind::Reference || !Lambda.GetCaptureNames(true).empty();
				if (!bHasReferenceCapture && Snapshots.empty())
				{
					LambdaText << "static ";
				}
				LambdaText << '(';
				for (std::size_t Index = 0; Index < Lambda.Parameters.size(); ++Index)
				{
					if (Index != 0)
					{
						LambdaText << ", ";
					}
					if (Runtime::IsReferenceTypeName(ParamTypes[Index]))
					{
						LambdaText << (Runtime::IsConstReferenceTypeName(ParamTypes[Index]) ? "in " : "ref ");
					}
					LambdaText << MapType(std::string(Runtime::StripReferenceTypeName(ParamTypes[Index])))
					           << ' ' << EmittedLocalName(Lambda.Parameters[Index].Name);
				}
				LambdaText << ") => ";
				if (Lambda.Body)
				{
					std::ostringstream BodyStream;
					Out.swap(BodyStream);
					EmitBlock(*Lambda.Body, 0);
					const std::string Body = Out.str();
					Out.swap(BodyStream);
					LambdaText << Body;
				}
				else if (Lambda.ExpressionBody)
				{
					if (NormalizeType(ReturnType) == "void")
					{
						LambdaText << "{ " << EmitStatementExpression(*Lambda.ExpressionBody) << "; }";
					}
					else
					{
						if (Runtime::IsReferenceTypeName(ReturnType))
						{
							LambdaText << "ref ";
						}
						LambdaText << EmitExpr(*Lambda.ExpressionBody, ReturnType);
					}
				}
				else
				{
					LambdaText << "{ }";
				}
				LambdaText << "))";

				LocalTypes = SavedLocalTypes;
				LocalEmissionNames = SavedLocalEmissionNames;
				LocalVariableNames = SavedLocalVariableNames;
				LocalConstNames = SavedLocalConstNames;
				LocalRefNames = SavedLocalRefNames;
				ActiveReturnType = SavedReturnType;
				ActiveThisEmission = SavedThisEmission;
				if (Snapshots.empty())
				{
					return LambdaText.str();
				}

				std::ostringstream Result;
				Result << "VsCapture(";
				if (Snapshots.size() == 1)
				{
					Result << Snapshots.front().second;
				}
				else
				{
					Result << '(';
					for (std::size_t Index = 0; Index < Snapshots.size(); ++Index)
					{
						if (Index != 0)
						{
							Result << ", ";
						}
						Result << Snapshots[Index].second;
					}
					Result << ')';
				}
				Result << ", ";
				if (!bHasReferenceCapture)
				{
					Result << "static ";
				}
				Result << CaptureParameter << " => " << LambdaText.str() << ')';
				return Result.str();
			}

			std::string EmitUserArgument(
			    const FExpr& Argument,
			    const FFunctionParam* const Parameter,
			    const std::string& ExpectedType,
			    const FSourceLocation& Location)
			{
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

			std::string EmitUserCallArguments(
			    const FExprArgumentView Arguments,
			    const std::vector<FFunctionParam>& Parameters,
			    const std::string& OwnerType,
			    const FSourceLocation& Location)
			{
				std::ostringstream Result;
				const bool bVariadic = !Parameters.empty() && Parameters.back().bIsVariadic;
				for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
				{
					if (Index != 0)
					{
						Result << ", ";
					}
					const std::size_t ParameterIndex = bVariadic && !Parameters.empty()
					    ? std::min(Index, Parameters.size() - 1)
					    : Index;
					const FFunctionParam* Parameter = ParameterIndex < Parameters.size()
					    ? &Parameters[ParameterIndex]
					    : nullptr;
					const std::string Expected = Parameter
					    ? SubstituteUserTypeArguments(OwnerType, Parameter->TypeName)
					    : std::string{};
					Result << EmitUserArgument(*Arguments[Index], Parameter, Expected, Location);
				}
				for (std::size_t Index = Arguments.size(); Index < Parameters.size(); ++Index)
				{
					const FFunctionParam& Parameter = Parameters[Index];
					if (Parameter.bIsVariadic || !Parameter.DefaultValue)
					{
						break;
					}
					if (Result.tellp() > 0)
					{
						Result << ", ";
					}
					const std::string Expected = SubstituteUserTypeArguments(
					    OwnerType, Parameter.TypeName);
					Result << EmitExpr(*Parameter.DefaultValue, Expected);
				}
				return Result.str();
			}

			std::string EmitExprCore(const FExpr& Expr, const std::string& ExpectedType = {})
			{
				switch (Expr.Kind)
				{
				case EExprKind::IntegerLiteral:
					{
						const auto& Literal = static_cast<const FIntegerLiteralExpr&>(Expr);
						if (Literal.bIs64)
						{
							return Literal.bUnsigned ? std::to_string(Literal.UnsignedValue64) + "UL"
							                         : std::to_string(Literal.Value64) + "L";
						}
						return Literal.bUnsigned ? std::to_string(Literal.UnsignedValue) + "U"
						                         : std::to_string(Literal.Value);
					}
				case EExprKind::CharacterLiteral:
					return "((sbyte)" + std::to_string(static_cast<int>(static_cast<const FCharacterLiteralExpr&>(Expr).Value)) + ")";
				case EExprKind::FloatLiteral:
					{
						const auto& Literal = static_cast<const FFloatLiteralExpr&>(Expr);
						std::ostringstream Value;
						Value << std::setprecision(std::numeric_limits<double>::max_digits10) << Literal.Value;
						std::string Text = Value.str();
						if (Text.find_first_of(".eE") == std::string::npos)
						{
							Text += ".0";
						}
						if (Literal.bFloat32)
						{
							Text += 'f';
						}
						return Text;
					}
				case EExprKind::StringLiteral:
					return "new VsString(\"" + EscapeCSharpByteString(static_cast<const FStringLiteralExpr&>(Expr).Value) + "\")";
				case EExprKind::WStringLiteral:
					return "\"" + EscapeWideString(static_cast<const FWStringLiteralExpr&>(Expr).Value) + "\"";
				case EExprKind::BooleanLiteral:
					return static_cast<const FBooleanLiteralExpr&>(Expr).Value ? "true" : "false";
				case EExprKind::NullptrLiteral:
					return "null!";
				case EExprKind::This:
					return ActiveThisEmission.empty() ? "this" : ActiveThisEmission;
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
						if (LocalTypes.find(Name) != LocalTypes.end())
						{
							if (const auto Found = LocalEmissionNames.find(Name);
							    Found != LocalEmissionNames.end())
							{
								return Found->second;
							}
							return Identifier(Name);
						}
						if (!ActiveTypeName.empty())
						{
							const FResolvedUserField Field = ResolveUserField(ActiveTypeName, Name);
							if (Field.Decl)
							{
								const std::string Receiver = !ActiveThisEmission.empty() && !Field.Decl->bIsStatic ? ActiveThisEmission + "." : std::string{};
								return Receiver + EmittedUserFieldName(*Field.Decl);
							}
						}
						if (const FVarDeclStmt* Global = ResolveGlobal(Name))
						{
							return GlobalIdentifier(*Global);
						}
						if (const std::string EnumMember = ResolveEnumMember(Name);
						    !EnumMember.empty())
						{
							return EnumMember;
						}
						if (const std::string UserType = ResolveUserTypeSymbol(Name); !UserType.empty())
						{
							return SymbolIdentifier(UserType);
						}
						const std::string FunctionSymbol = ResolveFunctionSymbol(Name);
						if (FunctionNames.find(FunctionSymbol) != FunctionNames.end())
						{
							if (const FFunctionDecl* Function = ResolveFunctionValue(Name, ExpectedType))
							{
								return FunctionIdentifier(*Function);
							}
							return FunctionIdentifierForSymbol(FunctionSymbol);
						}
						return Identifier(Name);
					}
				case EExprKind::Unary:
					{
						const auto& Unary = static_cast<const FUnaryExpr&>(Expr);
						const std::string Operand = EmitExpr(*Unary.Operand);
						const std::string ResultType = NormalizeType(InferExprType(Expr));
						if (Unary.Op == EUnaryOp::Not)
						{
							return "(!" + Operand + ")";
						}
						if (Unary.Op == EUnaryOp::BitNot && IsUnsignedIntegerType(ResultType))
						{
							return "unchecked((" + MapType(ResultType) + ")(~(" + MapType(ResultType) + ")(" + Operand + ")))";
						}
						if (Unary.Op == EUnaryOp::Negate && IsSignedIntegerType(ResultType))
						{
							return "checked(-(" + MapType(ResultType) + ")(" + Operand + "))";
						}
						const char* Op = Unary.Op == EUnaryOp::Negate ? "-" : "~";
						return std::string("(") + Op + Operand + ")";
					}
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expr);
						if (Binary.Op == EBinaryOp::In)
						{
							std::string ContainerBase;
							std::vector<std::string> ContainerArgs;
							if (!SplitGenericType(
							        ResolveAlias(InferExprType(*Binary.Right)),
							        ContainerBase,
							        ContainerArgs) ||
							    ContainerArgs.empty())
							{
								Fail("could not resolve 'in' container key type", Expr.Location);
								return "false";
							}
							return "VsIn(" + EmitExpr(*Binary.Left, ContainerArgs.front()) + ", " + EmitExpr(*Binary.Right) + ")";
						}
						const char* Op = BinaryOperator(Binary.Op);
						if (!Op)
						{
							Fail("unsupported binary operator", Expr.Location);
							return "false";
						}
						const std::string Left = EmitExpr(*Binary.Left);
						const std::string Right = EmitExpr(*Binary.Right);
						const std::string LeftType = NormalizeType(InferExprType(*Binary.Left));
						const std::string RightType = NormalizeType(InferExprType(*Binary.Right));
						const std::string ResultType = NormalizeType(InferExprType(Expr));
						if (IsNumericType(LeftType) && IsNumericType(RightType) && (LeftType == "float" || RightType == "float" || LeftType == "double" || RightType == "double"))
						{
							// Core compares floating operands through double; arithmetic uses
							// the common floating width and its own integer conversion path.
							const std::string Promoted = ResultType == "bool" || LeftType == "double" || RightType == "double" ? "double" : "float";
							return EmitFloatingOperation(Left, LeftType, Right, RightType, Binary.Op, Promoted);
						}
						const bool bGenericOperands = LeftType == RightType && ActiveTypeParameters.find(LeftType) != ActiveTypeParameters.end();
						if (bGenericOperands)
						{
							const std::string Type = MapType(LeftType);
							if (Binary.Op == EBinaryOp::Equal || Binary.Op == EBinaryOp::NotEqual)
							{
								const std::string Equals = "EqualityComparer<" + Type + ">.Default.Equals(" + Left + ", " + Right + ")";
								return Binary.Op == EBinaryOp::Equal ? Equals : "(!" + Equals + ")";
							}
							if (Binary.Op == EBinaryOp::Less || Binary.Op == EBinaryOp::LessEqual || Binary.Op == EBinaryOp::Greater || Binary.Op == EBinaryOp::GreaterEqual)
							{
								return "(Comparer<" + Type + ">.Default.Compare(" + Left + ", " + Right + ") " + Op + " 0)";
							}
							if (Binary.Op == EBinaryOp::Add)
							{
								return "VsGenericAdd<" + Type + ">(" + Left + ", " + Right + ")";
							}
						}
						if (LeftType == "wstring" && RightType == "wstring" && (Binary.Op == EBinaryOp::Less || Binary.Op == EBinaryOp::LessEqual || Binary.Op == EBinaryOp::Greater || Binary.Op == EBinaryOp::GreaterEqual))
						{
							return "(string.CompareOrdinal(" + Left + ", " + Right + ") " + Op + " 0)";
						}
						if (Binary.Op == EBinaryOp::Add && ResultType == "string")
						{
							return "VsConcat(" + EmitTextValue(*Binary.Left) + ", " + EmitTextValue(*Binary.Right) + ")";
						}
						if (Binary.Op == EBinaryOp::Add && ResultType == "wstring")
						{
							return "VsText(" + Left + ") + VsText(" + Right + ")";
						}
						if (Binary.Op == EBinaryOp::ShiftLeft || Binary.Op == EBinaryOp::ShiftRight)
						{
							return std::string(Binary.Op == EBinaryOp::ShiftLeft
							               ? "VsShiftLeft("
							               : "VsShiftRight(") +
							    "(" + MapType(ResultType) + ")(" + Left + "), Convert.ToInt64(" + Right + ", CultureInfo.InvariantCulture))";
						}
						if (Binary.Op == EBinaryOp::Divide && (ResultType == "float" || ResultType == "double"))
						{
							return "VsDivide((" + MapType(ResultType) + ")(" + Left + "), (" + MapType(ResultType) + ")(" + Right + "))";
						}
						const std::string Plain = "(" + Left + " " + Op + " " + Right + ")";
						if ((Binary.Op == EBinaryOp::Add || Binary.Op == EBinaryOp::Subtract || Binary.Op == EBinaryOp::Multiply) && IsSignedIntegerType(ResultType))
						{
							return "checked((" + MapType(ResultType) + ")" + Plain + ")";
						}
						if ((Binary.Op == EBinaryOp::Add || Binary.Op == EBinaryOp::Subtract || Binary.Op == EBinaryOp::Multiply) && IsUnsignedIntegerType(ResultType))
						{
							return "unchecked((" + MapType(ResultType) + ")" + Plain + ")";
						}
						return Plain;
					}
				case EExprKind::Assign:
					{
						const auto& Assign = static_cast<const FAssignExpr&>(Expr);
						const std::string Target = EmitExpr(*Assign.Target);
						const std::string TargetType = NormalizeType(InferExprType(*Assign.Target));
						if (Assign.bIsCompound && !Assign.bFromPrefixIncDec && !Assign.bFromPostfixIncDec && (Assign.CompoundOp == EBinaryOp::Add || Assign.CompoundOp == EBinaryOp::Subtract) && (Runtime::IsMulticastDelegateTypeName(TargetType) || ResolveUserTypeSymbol(TargetType) == "multicast_delegate"))
						{
							const std::string MethodName = Assign.CompoundOp == EBinaryOp::Add ? "add" : "remove";
							const std::vector<const FExpr*> Values{Assign.Value.get()};
							const FExprArgumentView Arguments(&Values);
							const FResolvedUserMethod Method = ResolveUserMethod(TargetType, MethodName, Arguments);
							if (!Method.Decl)
							{
								Fail("multicast_delegate method not found: " + MethodName, Expr.Location);
								return "default!";
							}
							return Target + '.' + EmittedUserMethodName(*Method.Decl) + '(' + EmitUserCallArguments(Arguments, Method.Decl->Parameters, Method.OwnerType, Expr.Location) + ')';
						}
						const FHostTypeDesc* HostOwner = nullptr;
						const FHostMemberDesc* HostSetter = nullptr;
						const FExpr* HostReceiver = nullptr;
						if (HostBindings && Assign.Target->Kind == EExprKind::MemberAccess)
						{
							const auto& Member = static_cast<const FMemberAccessExpr&>(*Assign.Target);
							HostOwner = ResolveHostType(InferExprType(*Member.Object));
							if (HostOwner)
							{
								for (const FHostMemberDesc& Candidate : HostOwner->Members)
								{
									if (Candidate.Kind == EHostMemberKind::PropertySetter && Candidate.Name == Member.Member && Candidate.ParamTypes.size() == 1)
									{
										HostSetter = &Candidate;
										HostReceiver = Member.Object.get();
										break;
									}
								}
							}
						}
						if (HostSetter)
						{
							if (Assign.bFromPostfixIncDec || Assign.bFromPrefixIncDec)
							{
								Fail("increment/decrement of host properties is not implemented", Expr.Location);
								return "default!";
							}
							std::string Value;
							if (Assign.bIsCompound)
							{
								if (!HostReceiver || !IsCSharpWritableRefTarget(*HostReceiver))
								{
									Fail("host-property compound assignment currently requires a local or global receiver",
									    Expr.Location);
									return "default!";
								}
								const char* Operator = BinaryOperator(Assign.CompoundOp);
								if (!Operator)
								{
									Fail("unsupported host-property compound assignment", Expr.Location);
									return "default!";
								}
								const std::string Right = EmitExpr(*Assign.Value);
								const std::string RightType = NormalizeType(InferExprType(*Assign.Value));
								if (IsNumericType(TargetType) && IsNumericType(RightType) && (TargetType == "float" || TargetType == "double" || RightType == "float" || RightType == "double"))
								{
									const std::string Promoted = TargetType == "double" || RightType == "double"
									    ? "double"
									    : "float";
									Value = ConvertForTarget(EmitFloatingOperation(Target, TargetType,
									                             Right, RightType, Assign.CompoundOp, Promoted),
									    Promoted, TargetType);
								}
								else if (Assign.CompoundOp == EBinaryOp::ShiftLeft || Assign.CompoundOp == EBinaryOp::ShiftRight)
								{
									const std::string Promoted = TargetType == "uint64" ? "uint64"
									    : TargetType == "int64"                         ? "int64"
									    : IsUnsignedIntegerType(TargetType)             ? "unsigned int"
									                                                    : "int";
									const std::string Shifted = std::string(
									                                Assign.CompoundOp == EBinaryOp::ShiftLeft
									                                    ? "VsShiftLeft("
									                                    : "VsShiftRight(") +
									    "(" + MapType(Promoted) + ")(" + Target + "), Convert.ToInt64(" + Right + ", CultureInfo.InvariantCulture))";
									Value = ConvertForTarget(Shifted, Promoted, TargetType);
								}
								else if (Assign.CompoundOp == EBinaryOp::Divide && (TargetType == "float" || TargetType == "double"))
								{
									Value = "VsDivide((" + MapType(TargetType) + ")(" + Target + "), (" + MapType(TargetType) + ")(" + Right + "))";
								}
								else
								{
									const std::string Operation = "(" + Target + " " + Operator + " " + Right + ")";
									if (IsSignedIntegerType(TargetType) || TargetType == "char" || TargetType == "unsigned char" || TargetType == "short" || TargetType == "unsigned short")
									{
										Value = "checked((" + MapType(TargetType) + ")" + Operation + ")";
									}
									else if (IsUnsignedIntegerType(TargetType))
									{
										Value = "unchecked((" + MapType(TargetType) + ")" + Operation + ")";
									}
									else
									{
										Value = Operation;
									}
								}
							}
							else
							{
								Value = EmitExpr(*Assign.Value, TargetType);
							}
							return HostMethodName(HostMemberIdentity(*HostOwner, *HostSetter)) + "(" + EmitExpr(*HostReceiver) + ", " + Value + ")";
						}
						if (Assign.bFromPostfixIncDec)
						{
							bool bVariableTarget = Assign.Target->Kind == EExprKind::Identifier;
							if (!bVariableTarget && Assign.Target->Kind == EExprKind::MemberAccess)
							{
								std::string Qualified;
								bVariableTarget = TryFlattenQualifiedName(*Assign.Target, Qualified) && ResolveGlobal(Qualified) != nullptr;
							}
							if (!bVariableTarget)
							{
								Fail("postfix increment/decrement currently requires a local or global variable",
								    Expr.Location);
								return "default!";
							}
							return std::string(Assign.CompoundOp == EBinaryOp::Add
							               ? "VsPostInc(ref "
							               : "VsPostDec(ref ") +
							    Target + ")";
						}
						if (Assign.bFromPrefixIncDec)
						{
							if (!IsRepeatableAssignmentTarget(*Assign.Target))
							{
								Fail("prefix increment/decrement target has side effects that cannot be preserved yet",
								    Expr.Location);
								return "default!";
							}
							const std::string Operation = "(" + Target + (Assign.CompoundOp == EBinaryOp::Add ? " + 1" : " - 1") + ")";
							if (IsSignedIntegerType(TargetType) || TargetType == "unsigned char" || TargetType == "unsigned short")
							{
								return Target + " = checked((" + MapType(TargetType) + ")" + Operation + ")";
							}
							if (IsUnsignedIntegerType(TargetType))
							{
								return Target + " = unchecked((" + MapType(TargetType) + ")" + Operation + ")";
							}
							return Target + " = " + Operation;
						}
						const char* Op = Assign.bIsCompound ? BinaryOperator(Assign.CompoundOp) : "";
						if (Assign.bIsCompound && !Op)
						{
							Fail("unsupported compound assignment", Expr.Location);
							return Target;
						}
						if (Assign.bIsCompound)
						{
							if (!IsRepeatableAssignmentTarget(*Assign.Target) || (Assign.Target->Kind == EExprKind::IndexAccess && !IsSideEffectFree(*Assign.Value)))
							{
								Fail("compound assignment target has side effects that cannot be preserved yet",
								    Expr.Location);
								return "default!";
							}
							const std::string Right = EmitExpr(*Assign.Value);
							const std::string RightType = NormalizeType(InferExprType(*Assign.Value));
							if (IsNumericType(TargetType) && IsNumericType(RightType) && (TargetType == "float" || TargetType == "double" || RightType == "float" || RightType == "double"))
							{
								const std::string Promoted = TargetType == "double" || RightType == "double"
								    ? "double"
								    : "float";
								return Target + " = " + ConvertForTarget(EmitFloatingOperation(Target, TargetType, Right, RightType, Assign.CompoundOp, Promoted), Promoted, TargetType);
							}
							if (Assign.CompoundOp == EBinaryOp::Add && ActiveTypeParameters.find(TargetType) != ActiveTypeParameters.end())
							{
								return Target + " = VsGenericAdd<" + MapType(TargetType) + ">(" + Target + ", " + Right + ")";
							}
							if (Assign.CompoundOp == EBinaryOp::ShiftLeft || Assign.CompoundOp == EBinaryOp::ShiftRight)
							{
								const std::string Promoted = TargetType == "uint64" ? "uint64"
								    : TargetType == "int64"                         ? "int64"
								    : IsUnsignedIntegerType(TargetType)             ? "unsigned int"
								                                                    : "int";
								const std::string Shifted = std::string(Assign.CompoundOp == EBinaryOp::ShiftLeft
								                                    ? "VsShiftLeft("
								                                    : "VsShiftRight(") +
								    "(" + MapType(Promoted) + ")(" + Target + "), Convert.ToInt64(" + Right + ", CultureInfo.InvariantCulture))";
								return Target + " = " + ConvertForTarget(Shifted, Promoted, TargetType);
							}
							if (Assign.CompoundOp == EBinaryOp::Divide && (TargetType == "float" || TargetType == "double"))
							{
								return Target + " = VsDivide((" + MapType(TargetType) + ")(" + Target + "), (" + MapType(TargetType) + ")(" + Right + "))";
							}
							const std::string Operation = "(" + Target + " " + std::string(Op) + " " + Right + ")";
							if (Assign.CompoundOp == EBinaryOp::Add || Assign.CompoundOp == EBinaryOp::Subtract || Assign.CompoundOp == EBinaryOp::Multiply)
							{
								if (IsSignedIntegerType(TargetType) || TargetType == "unsigned char" || TargetType == "unsigned short")
								{
									return Target + " = checked((" + MapType(TargetType) + ")" + Operation + ")";
								}
								if (IsUnsignedIntegerType(TargetType))
								{
									return Target + " = unchecked((" + MapType(TargetType) + ")" + Operation + ")";
								}
							}
							if (TargetType == "char" || TargetType == "unsigned char" || TargetType == "short" || TargetType == "unsigned short")
							{
								return Target + " = checked((" + MapType(TargetType) + ")" + Operation + ")";
							}
							return Target + " = " + Operation;
						}
						return Target + " = " + EmitExpr(*Assign.Value, TargetType);
					}
				case EExprKind::Call:
					return EmitCall(static_cast<const FCallExpr&>(Expr));
				case EExprKind::MemberAccess:
					{
						const auto& Member = static_cast<const FMemberAccessExpr&>(Expr);
						const std::string ObjectType = InferExprType(*Member.Object);
						std::string QualifiedName;
						if (TryFlattenQualifiedName(Expr, QualifiedName))
						{
							QualifiedName = CanonicalSymbol(std::move(QualifiedName));
							std::string NamespaceName;
							if (TryNamespaceValueName(Member, ObjectType, NamespaceName))
							{
								if (const FVarDeclStmt* Global = ResolveGlobal(NamespaceName)) return GlobalIdentifier(*Global);
								const auto FunctionSymbol = ResolveFunctionSymbol(NamespaceName);
								if (FunctionNames.count(FunctionSymbol))
								{
									if (const auto* Function = ResolveFunctionValue(NamespaceName, ExpectedType))
									{
										return FunctionIdentifier(*Function);
									}
									return FunctionIdentifierForSymbol(FunctionSymbol);
								}
							}
							if (const std::string EnumMember = ResolveEnumMember(QualifiedName);
							    !EnumMember.empty())
							{
								return EnumMember;
							}
							if (HostBindings)
							{
								const std::size_t Separator = QualifiedName.rfind("::");
								if (Separator != std::string::npos)
								{
									if (const FHostTypeDesc* Owner = ResolveHostType(
									        QualifiedName.substr(0, Separator)))
									{
										const std::string Name = QualifiedName.substr(Separator + 2);
										for (const FHostMemberDesc& Candidate : Owner->Members)
										{
											if (Candidate.Name != Name)
											{
												continue;
											}
											if (Candidate.Kind == EHostMemberKind::EnumMember)
											{
												return "unchecked((" + MapType(Owner->EnumUnderlyingTypeName) + ")(" + std::to_string(Candidate.EnumValue) + "L))";
											}
											if (Candidate.Kind == EHostMemberKind::StaticConstant)
											{
												return EmitHostMemberCall(*Owner, Candidate, FExprArgumentView{});
											}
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
										return EmitHostMemberCall(*Owner, Candidate,
										    FExprArgumentView{}, Member.Object.get());
									}
								}
							}
						}
						const FResolvedUserField UserField = ResolveUserField(
						    ObjectType, Member.Member);
						const std::string MemberName = UserField.Decl
						    ? EmittedUserFieldName(*UserField.Decl)
						    : Member.Member == "first"  ? "Key"
						    : Member.Member == "second" ? "Value"
						                                : Identifier(Member.Member);
						return EmitExpr(*Member.Object) + "." + MemberName;
					}
				case EExprKind::MethodCall:
					{
						const auto& Method = static_cast<const FMethodCallExpr&>(Expr);
						std::string AttributeBase;
						std::vector<std::string> AttributeArgs;
						if (SplitGenericType(InferExprType(*Method.Object), AttributeBase, AttributeArgs) &&
						    ((AttributeBase == "attribute" && HasStandardAttribute()) ||
						        AttributeBase == "optional"))
						{
							if (AttributeBase == "attribute" && Method.GetArguments().size() == 1 &&
							    (Method.Method == "try_get" || Method.Method == "has_same_configuration"))
							{
								FFunctionParam Parameter;
								Parameter.bIsRef = true;
								Parameter.bIsConst = Method.Method == "has_same_configuration";
								const auto Type = Parameter.bIsConst ? InferExprType(*Method.Object) : AttributeArgs[0];
								return EmitExpr(*Method.Object) + "." + Method.Method + "(" +
								    EmitUserArgument(*Method.GetArguments()[0], &Parameter, Type, Method.Location) + ")";
							}
							return EmitExpr(*Method.Object) + "." + Method.Method + "(" +
							    EmitArguments(Method.GetArguments()) + ")";
						}

						std::string DescriptorBase;
						std::vector<std::string> DescriptorArgs;
						const bool bDescriptor = SplitGenericType(
						    InferExprType(*Method.Object), DescriptorBase, DescriptorArgs);
						if (Method.TypeArgs.size() == 1 && bDescriptor && ((DescriptorBase == "field_info" && (Method.Method == "get" || Method.Method == "set")) || (DescriptorBase == "method_info" && (Method.Method == "invoke" || Method.Method == "invoke_static"))))
						{
							Fail("executable reflection is not supported by C# AOT", Method.Location);
							return {};
						}
						std::string QualifiedOwner;
						if (TryFlattenQualifiedName(*Method.Object, QualifiedOwner))
						{
							const std::string QualifiedFunction = CanonicalSymbol(
							    QualifiedOwner + "::" + Method.Method);
							if (FunctionNames.find(QualifiedFunction) != FunctionNames.end())
							{
								FCallExpr QualifiedCall(QualifiedFunction, {});
								QualifiedCall.Location = Method.Location;
								QualifiedCall.TypeArgs = Method.TypeArgs;
								QualifiedCall.BorrowArgumentsFrom(Method.GetArguments());
								return EmitCall(QualifiedCall);
							}
							if (HostBindings)
							{
								if (const FHostTypeDesc* Owner = ResolveHostType(QualifiedOwner))
								{
									if (const FHostMemberDesc* Member = ResolveHostMember(*Owner,
									        Method.Method, {EHostMemberKind::StaticMethod},
									        Method.GetArguments()))
									{
										return EmitHostMemberCall(*Owner, *Member, Method.GetArguments());
									}
								}
							}
						}
						if (HostBindings)
						{
							if (const FHostTypeDesc* Owner = ResolveHostType(InferExprType(*Method.Object)))
							{
								if (const FHostMemberDesc* Member = ResolveHostMember(*Owner,
								        Method.Method, {EHostMemberKind::Method}, Method.GetArguments()))
								{
									return EmitHostMemberCall(*Owner, *Member, Method.GetArguments(),
									    Method.Object.get());
								}
							}
						}
						const FResolvedUserMethod UserMethod = ResolveUserMethod(
						    InferExprType(*Method.Object), Method.Method, Method.GetArguments());
						if (UserMethod.Decl)
						{
							std::ostringstream Result;
							Result << EmitExpr(*Method.Object) << '.'
							       << EmittedUserMethodName(*UserMethod.Decl) << '('
							       << EmitUserCallArguments(Method.GetArguments(),
							              UserMethod.Decl->Parameters, UserMethod.OwnerType, Method.Location)
							       << ')';
							return Result.str();
						}
						const std::string Object = EmitExpr(*Method.Object);
						std::string ContainerBase;
						std::vector<std::string> ContainerArgs;
						SplitGenericType(InferExprType(*Method.Object), ContainerBase, ContainerArgs);
						const bool bArray = ContainerBase == "array";
						const bool bMap = ContainerBase == "map" || ContainerBase == "ordered_map" || ContainerBase == "multimap" || ContainerBase == "ordered_multimap";
						const bool bSet = ContainerBase == "set" || ContainerBase == "multiset" || ContainerBase == "ordered_multiset";
						const bool bMultiSet = ContainerBase == "multiset" || ContainerBase == "ordered_multiset";
						const bool bQueue = ContainerBase == "queue";
						const bool bPriorityQueue = ContainerBase == "priority_queue";
						const bool bStack = ContainerBase == "stack";
						const bool bDeque = ContainerBase == "deque";
						const bool bSupportedContainer = bArray || bMap || bSet || bQueue || bPriorityQueue || bStack || bDeque;
						const bool bBuiltinMethod =
						    (bSupportedContainer && (Method.Method == "size" || Method.Method == "len" || Method.Method == "clear")) || (bArray && (Method.Method == "push" || Method.Method == "remove_at" || Method.Method == "reserve" || Method.Method == "capacity" || Method.Method == "remove")) || (bMap && (Method.Method == "has" || Method.Method == "remove" || Method.Method == "add" || Method.Method == "keys" || Method.Method == "values" || Method.Method == "entries" || Method.Method == "reserve")) || (bSet && (Method.Method == "has" || Method.Method == "remove" || Method.Method == "add" || Method.Method == "values" || (bMultiSet && Method.Method == "count") || Method.Method == "reserve")) || (bQueue && (Method.Method == "push" || Method.Method == "pop" || Method.Method == "front" || Method.Method == "values")) || (bPriorityQueue && (Method.Method == "push" || Method.Method == "pop" || Method.Method == "top" || Method.Method == "values")) || (bStack && (Method.Method == "push" || Method.Method == "pop" || Method.Method == "top" || Method.Method == "values")) || (bDeque && (Method.Method == "push_back" || Method.Method == "push_front" || Method.Method == "pop_back" || Method.Method == "pop_front" || Method.Method == "front" || Method.Method == "back" || Method.Method == "values"));
						if (!bBuiltinMethod)
						{
							if (const FResolvedCall Extension = ResolveExtensionCall(Method); Extension.Decl)
							{
								return EmitExtensionCall(Method, Extension);
							}
							Fail("method '" + Method.Method + "' is not implemented", Method.Location);
							return "default!";
						}
						std::ostringstream MethodArguments;
						for (std::size_t Index = 0; Index < Method.GetArguments().size(); ++Index)
						{
							if (Index != 0)
							{
								MethodArguments << ", ";
							}
							std::string Expected;
							if (Method.Method == "remove_at" || Method.Method == "reserve")
							{
								Expected = "int";
							}
							else if (bMap && ContainerArgs.size() == 2)
							{
								Expected = Index == 0
								    ? ContainerArgs[0]
								    : ContainerArgs[1];
							}
							else if (ContainerArgs.size() == 1)
							{
								Expected = ContainerArgs[0];
							}
							MethodArguments << EmitExpr(*Method.GetArguments()[Index], Expected);
						}
						const std::string Args = MethodArguments.str();
						const std::string Suffix = Args.empty() ? std::string() : ", " + Args;
						if (bSupportedContainer && (Method.Method == "size" || Method.Method == "len"))
						{
							return "VsLen(" + Object + ")";
						}
						if ((bArray || bQueue || bPriorityQueue || bStack) && Method.Method == "push")
						{
							return "VsPush(" + Object + Suffix + ")";
						}
						if ((bQueue || bPriorityQueue || bStack) && Method.Method == "pop")
						{
							return "VsPop(" + Object + ")";
						}
						if ((bQueue || bDeque) && Method.Method == "front")
						{
							return "VsFront(" + Object + ")";
						}
						if ((bStack || bPriorityQueue) && Method.Method == "top")
						{
							return "VsTop(" + Object + ")";
						}
						if (bDeque && Method.Method == "back")
						{
							return "VsBack(" + Object + ")";
						}
						if (bDeque && Method.Method == "push_back")
						{
							return "VsPushBack(" + Object + Suffix + ")";
						}
						if (bDeque && Method.Method == "push_front")
						{
							return "VsPushFront(" + Object + Suffix + ")";
						}
						if (bArray && Method.Method == "remove_at")
						{
							return "VsRemoveAt(" + Object + Suffix + ")";
						}
						if (bDeque && Method.Method == "pop_back")
						{
							return "VsPopBack(" + Object + ")";
						}
						if (bDeque && Method.Method == "pop_front")
						{
							return "VsPopFront(" + Object + ")";
						}
						if (bSupportedContainer && Method.Method == "clear")
						{
							return "VsClear(" + Object + ")";
						}
						if ((bMap || bSet) && Method.Method == "has")
						{
							return "VsHas(" + Object + Suffix + ")";
						}
						if ((bMap || bSet) && Method.Method == "add")
						{
							return "VsAdd(" + Object + Suffix + ")";
						}
						if (bMultiSet && Method.Method == "count")
						{
							return "VsOccurrences(" + Object + Suffix + ")";
						}
						if (bMap && Method.Method == "keys")
						{
							return "VsKeys(" + Object + ")";
						}
						if ((bMap || bSet || bQueue || bPriorityQueue || bStack || bDeque) && Method.Method == "values")
						{
							return "VsValues(" + Object + ")";
						}
						if (bMap && Method.Method == "entries")
						{
							if (HasUserPairTemplate())
							{
								Fail("map entries with a user pair<T,U> template require the VM backend", Method.Location);
								return "default!";
							}
							return "VsEntries(" + Object + ")";
						}
						if ((bArray || bMap || bSet) && Method.Method == "reserve")
						{
							return "VsReserve(" + Object + Suffix + ")";
						}
						if (bArray && Method.Method == "capacity")
						{
							return "VsCapacity(" + Object + ")";
						}
						if ((bArray || bMap || bSet) && Method.Method == "remove")
						{
							return Object + ".Remove(" + Args + ")";
						}
						Fail("method '" + Method.Method + "' is not implemented", Method.Location);
						return "default!";
					}
				case EExprKind::IndexAccess:
					{
						const auto& Index = static_cast<const FIndexAccessExpr&>(Expr);
						const std::string ObjectType = InferExprType(*Index.Object);
						std::string Base;
						std::vector<std::string> Args;
						SplitGenericType(ObjectType, Base, Args);
						const std::string ExpectedIndex = (Base == "map" || Base == "ordered_map" || Base == "multimap" || Base == "ordered_multimap") && Args.size() == 2 ? Args[0] : "int";
						const bool bLinearIndex = Runtime::IsDynamicArrayTypeName(ObjectType) || Runtime::IsNativeArrayTypeName(ObjectType) || Runtime::IsDequeTypeName(ObjectType);
						const std::string EmittedIndex = bLinearIndex
						    ? "VsNativeIndex(" + EmitExpr(*Index.Index) + ")"
						    : EmitExpr(*Index.Index, ExpectedIndex);
						return EmitExpr(*Index.Object) + "[" + EmittedIndex + "]";
					}
				case EExprKind::ArrayInit:
					{
						const auto& Array = static_cast<const FArrayInitExpr&>(Expr);
						const std::string SourceType = !Array.TypeName.empty() ? Array.TypeName : ExpectedType;
						const std::string Type = SourceType.empty() ? std::string() : MapType(SourceType);
						std::ostringstream Result;
						const bool bListLike = Type.compare(0, 5, "List<") == 0 || Type.compare(0, 8, "HashSet<") == 0 || Type.compare(0, 11, "VsMultiSet<") == 0 || Type.compare(0, 18, "VsOrderedMultiSet<") == 0 || Type.compare(0, 16, "VsPriorityQueue<") == 0;
						const bool bQueueLike = Type.compare(0, 6, "Queue<") == 0 || Type.compare(0, 6, "Stack<") == 0;
						std::string ElementSourceType;
						std::string ContainerBase;
						std::vector<std::string> ContainerArgs;
						if (SplitGenericType(SourceType, ContainerBase, ContainerArgs) && ContainerArgs.size() == 1)
						{
							ElementSourceType = ContainerArgs[0];
						}
						if (bListLike)
						{
							Result << "new " << Type << " { ";
						}
						else if (bQueueLike && Array.Elements.empty())
						{
							return "new " + Type + "()";
						}
						else if (bQueueLike)
						{
							Result << "new " << Type << "(new[] { ";
						}
						else
						{
							Result << "new[] { ";
						}
						for (std::size_t Index = 0; Index < Array.Elements.size(); ++Index)
						{
							if (Index != 0)
							{
								Result << ", ";
							}
							Result << EmitExpr(*Array.Elements[Index], ElementSourceType);
						}
						Result << (bQueueLike ? " })" : " }");
						return Result.str();
					}
				case EExprKind::MapInit:
					{
						const auto& Map = static_cast<const FMapInitExpr&>(Expr);
						const std::string SourceType = !Map.TypeName.empty() ? Map.TypeName : ExpectedType;
						if (SourceType.empty())
						{
							Fail("map initializer requires a known target type", Expr.Location);
							return "default!";
						}
						std::ostringstream Result;
						std::string ContainerBase;
						std::vector<std::string> ContainerArgs;
						SplitGenericType(SourceType, ContainerBase, ContainerArgs);
						const bool bMultiMap = ContainerBase == "multimap" || ContainerBase == "ordered_multimap";
						Result << "new " << MapType(SourceType) << " { ";
						for (std::size_t Index = 0; Index < Map.Entries.size(); ++Index)
						{
							if (Index != 0)
							{
								Result << ", ";
							}
							if (bMultiMap)
							{
								Result << "{ ";
							}
							else
							{
								Result << "[";
							}
							Result << EmitExpr(*Map.Entries[Index].Key,
							    ContainerArgs.size() == 2 ? ContainerArgs[0] : std::string());
							if (bMultiMap)
							{
								Result << ", ";
							}
							else
							{
								Result << "] = ";
							}
							Result << EmitExpr(*Map.Entries[Index].Value,
							    ContainerArgs.size() == 2
							        ? (bMultiMap ? "array<" + ContainerArgs[1] + ">" : ContainerArgs[1])
							        : std::string());
							if (bMultiMap)
							{
								Result << " }";
							}
						}
						Result << " }";
						return Result.str();
					}
				case EExprKind::Conditional:
					{
						const auto& Conditional = static_cast<const FConditionalExpr&>(Expr);
						return "(" + EmitExpr(*Conditional.Condition) + " ? " + EmitExpr(*Conditional.ThenExpr) + " : " + EmitExpr(*Conditional.ElseExpr) + ")";
					}
				case EExprKind::Ref:
					return "ref " + EmitExpr(*static_cast<const FRefExpr&>(Expr).Operand);
				case EExprKind::Lambda:
					return EmitLambda(static_cast<const FLambdaExpr&>(Expr), ExpectedType);
				default:
					{
						break;
					}
				}
				Fail("unknown expression kind", Expr.Location);
				return "default!";
			}

