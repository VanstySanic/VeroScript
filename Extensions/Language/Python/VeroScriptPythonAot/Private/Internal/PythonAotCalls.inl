// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			std::string EmitFunctionValue(
			    const FFunctionDecl& Function, const FSourceLocation& Location)
			{
				if (std::any_of(Function.Parameters.begin(), Function.Parameters.end(),
				        [](const FFunctionParam& Parameter)
				{
					return Parameter.bIsVariadic;
				}))
				{
					Fail("variadic function values are not supported yet", Location);
					return "None";
				}
				return FunctionPythonName(Function);
			}

			std::string EmitIdentifier(
			    const std::string& Name,
			    const FSourceLocation* const Location = nullptr)
			{
				const auto LocalIt = LocalPythonNames.find(Name);
				if (LocalIt != LocalPythonNames.end())
				{
					return LocalIt->second;
				}
				const auto EnumIt = UnscopedEnumMembers.find(Name);
				if (EnumIt != UnscopedEnumMembers.end())
				{
					return EnumIt->second;
				}
				if (!bInStaticMethod && !CurrentTypeName.empty() && LocalNames.find(Name) == LocalNames.end() && CurrentFields.find(Name) != CurrentFields.end())
				{
					return "self." + PythonIdentifier(Name);
				}
				if (!CurrentTypeName.empty() && LocalNames.find(Name) == LocalNames.end() && CurrentStaticFields.find(Name) != CurrentStaticFields.end())
				{
					std::unordered_set<std::string> Visited;
					const std::string Owner = FindStaticFieldOwner(CurrentTypeName, Name, Visited);
					return "_vs_static_get(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Name)) + ")";
				}
				if (LocalNames.find(Name) == LocalNames.end())
				{
					if (const FVarDeclStmt* Global = ResolveGlobal(Name, Location))
					{
						return "_vs_global_get(" + QuotePython(GlobalStorageName(*Global)) + ")";
					}
					if (const FFunctionDecl* Function = ResolveFunction(Name, Location))
					{
						return EmitFunctionValue(*Function, Location ? *Location : Function->Location);
					}
					if (const std::string Type = ResolveTypeSymbol(Name, Location); !Type.empty())
					{
						return PythonIdentifier(Type);
					}
				}
				return PythonIdentifier(Name);
			}

			std::string EmitArguments(const FExprArgumentView Args)
			{
				std::ostringstream Text;
				for (std::size_t Index = 0; Index < Args.size(); ++Index)
				{
					if (Index)
					{
						Text << ", ";
					}
					if (Args[Index])
					{
						Text << EmitExpr(*Args[Index]);
					}
				}
				return Text.str();
			}

			const FFunctionDecl* FindFunctionDecl(const std::string& Name) const
			{
				for (const FFunctionDecl& Function : Program.Functions)
				{
					if (Function.Name == Name && !Function.bDeleted && Function.Body)
					{
						return &Function;
					}
				}
				return nullptr;
			}

			bool BindGenericTypePattern(
			    const std::string& Pattern,
			    const std::string& Actual,
			    const std::unordered_set<std::string>& Parameters,
			    std::unordered_map<std::string, std::string>& Bindings) const
			{
				const std::string ResolvedPattern = ResolveAlias(Pattern);
				const std::string ResolvedActual = ResolveAlias(Actual);
				const std::string PatternBase = BaseType(ResolvedPattern);
				if (Parameters.find(PatternBase) != Parameters.end() && ResolvedPattern.find('<') == std::string::npos)
				{
					if (ResolvedActual.empty())
					{
						return false;
					}
					const auto Existing = Bindings.find(PatternBase);
					if (Existing == Bindings.end())
					{
						Bindings.emplace(PatternBase, ResolvedActual);
						return true;
					}
					return Existing->second == ResolvedActual;
				}
				if (PatternBase != BaseType(ResolvedActual))
				{
					return false;
				}
				const std::vector<std::string> PatternArgs = TypeArguments(ResolvedPattern);
				const std::vector<std::string> ActualArgs = TypeArguments(ResolvedActual);
				if (PatternArgs.empty())
				{
					return true;
				}
				if (PatternArgs.size() != ActualArgs.size())
				{
					return false;
				}
				for (std::size_t Index = 0; Index < PatternArgs.size(); ++Index)
				{
					if (!BindGenericTypePattern(
					        PatternArgs[Index], ActualArgs[Index], Parameters, Bindings))
					{
						return false;
					}
				}
				return true;
			}

			static std::string ApplyGenericTypeBindings(
			    const std::string& TypeName,
			    const std::unordered_map<std::string, std::string>& Bindings)
			{
				std::string Result;
				for (std::size_t Index = 0; Index < TypeName.size();)
				{
					const unsigned char Character = static_cast<unsigned char>(TypeName[Index]);
					if (std::isalpha(Character) || Character == '_')
					{
						std::size_t End = Index + 1;
						while (End < TypeName.size())
						{
							const unsigned char Next = static_cast<unsigned char>(TypeName[End]);
							if (!std::isalnum(Next) && Next != '_')
							{
								break;
							}
							++End;
						}
						const std::string Token = TypeName.substr(Index, End - Index);
						const auto Found = Bindings.find(Token);
						Result += Found == Bindings.end() ? Token : Found->second;
						Index = End;
						continue;
					}
					Result.push_back(TypeName[Index++]);
				}
				return Result;
			}

			std::string InferGenericCallReturnType(const FCallExpr& Call) const
			{
				const FFunctionDecl* Function = ResolveFunction(Call.Callee, &Call.Location);
				if (!Function)
				{
					return {};
				}
				if (Function->TypeParams.empty())
				{
					return Function->ReturnType;
				}
				std::unordered_map<std::string, std::string> Bindings;
				if (!Call.TypeArgs.empty())
				{
					for (std::size_t Index = 0;
					    Index < Call.TypeArgs.size() && Index < Function->TypeParams.size(); ++Index)
					{
						Bindings[Function->TypeParams[Index]] = Call.TypeArgs[Index];
					}
				}
				else
				{
					const std::unordered_set<std::string> Parameters(
					    Function->TypeParams.begin(), Function->TypeParams.end());
					const FExprArgumentView Args = Call.GetArguments();
					const std::size_t Count = std::min(Args.size(), Function->Parameters.size());
					for (std::size_t Index = 0; Index < Count; ++Index)
					{
						if (Args[Index])
						{
							(void)BindGenericTypePattern(
							    Function->Parameters[Index].TypeName,
							    InferExprType(*Args[Index]), Parameters, Bindings);
						}
					}
				}
				for (std::size_t Index = 0; Index < Function->TypeParams.size(); ++Index)
				{
					const std::string& Parameter = Function->TypeParams[Index];
					if (Bindings.find(Parameter) == Bindings.end() && Index < Function->TypeParamDefaults.size() && !Function->TypeParamDefaults[Index].empty())
					{
						Bindings[Parameter] = ApplyGenericTypeBindings(
						    Function->TypeParamDefaults[Index], Bindings);
					}
				}
				return ApplyGenericTypeBindings(Function->ReturnType, Bindings);
			}

			std::string EmitGenericCallBindings(
			    const FCallExpr& Call,
			    const FExprArgumentView Args,
			    const FFunctionDecl* const ResolvedFunction = nullptr)
			{
				const FFunctionDecl* Function = ResolvedFunction != nullptr
				    ? ResolvedFunction
				    : ResolveFunction(Call.Callee, &Call.Location);
				if (!Function || Function->TypeParams.empty())
				{
					return {};
				}
				std::unordered_map<std::string, std::string> Bindings;
				if (!Call.TypeArgs.empty())
				{
					if (Call.TypeArgs.size() > Function->TypeParams.size())
					{
						Fail("generic call has too many type arguments", Call.Location);
						return {};
					}
					for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
					{
						Bindings[Function->TypeParams[Index]] = Call.TypeArgs[Index];
					}
				}
				else
				{
					const std::unordered_set<std::string> Parameters(
					    Function->TypeParams.begin(), Function->TypeParams.end());
					const std::size_t Count = std::min(Args.size(), Function->Parameters.size());
					for (std::size_t Index = 0; Index < Count; ++Index)
					{
						if (Args[Index])
						{
							(void)BindGenericTypePattern(
							    Function->Parameters[Index].TypeName,
							    InferExprType(*Args[Index]), Parameters, Bindings);
						}
					}
				}
				for (std::size_t Index = 0; Index < Function->TypeParams.size(); ++Index)
				{
					const std::string& Parameter = Function->TypeParams[Index];
					if (Bindings.find(Parameter) != Bindings.end())
					{
						continue;
					}
					if (Index < Function->TypeParamDefaults.size() && !Function->TypeParamDefaults[Index].empty())
					{
						Bindings[Parameter] = ApplyGenericTypeBindings(
						    Function->TypeParamDefaults[Index], Bindings);
						continue;
					}
					Fail("cannot resolve generic type argument '" + Parameter + "' for function '" + Function->Name + "'", Call.Location);
					return {};
				}
				std::ostringstream Result;
				Result << (Args.size() == 0 ? "" : ", ") << "___vs_type_args={";
				for (std::size_t Index = 0; Index < Function->TypeParams.size(); ++Index)
				{
					if (Index)
					{
						Result << ", ";
					}
					const std::string& Parameter = Function->TypeParams[Index];
					Result << QuotePython(Parameter) << ": _vs_resolve_type_name("
					       << QuotePython(Bindings.at(Parameter)) << ')';
				}
				Result << '}';
				return Result.str();
			}

			const FMethodDecl* FindMethodDecl(
			    const std::string& TypeName,
			    const std::string& MethodName,
			    std::string& OutOwner,
			    std::unordered_set<std::string>& Visited) const
			{
				const std::string Base = BaseType(ResolveAlias(TypeName));
				if (Base.empty() || !Visited.insert(Base).second)
				{
					return nullptr;
				}
				auto FindDeclared = [&](const auto& Decl) -> const FMethodDecl*
				{
					for (const FMethodDecl& Method : Decl.Methods)
					{
						if (!Method.bDeleted && Method.Name == MethodName)
						{
							OutOwner = Decl.Name;
							return &Method;
						}
					}
					return nullptr;
				};
				for (const FStructDecl& Struct : Program.Structs)
				{
					if (Struct.Name != Base)
					{
						continue;
					}
					if (const FMethodDecl* Method = FindDeclared(Struct))
					{
						return Method;
					}
					if (!Struct.BaseTypeName.empty())
					{
						if (const FMethodDecl* Method = FindMethodDecl(
						        Struct.BaseTypeName, MethodName, OutOwner, Visited))
						{
							return Method;
						}
					}
					for (const std::string& Interface : Struct.InterfaceTypeNames)
					{
						if (const FMethodDecl* Method = FindMethodDecl(
						        Interface, MethodName, OutOwner, Visited))
						{
							return Method;
						}
					}
					return nullptr;
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					if (Class.Name != Base)
					{
						continue;
					}
					if (const FMethodDecl* Method = FindDeclared(Class))
					{
						return Method;
					}
					for (const std::string& Parent : Class.BaseTypeNames)
					{
						if (const FMethodDecl* Method = FindMethodDecl(
						        Parent, MethodName, OutOwner, Visited))
						{
							return Method;
						}
					}
					for (const std::string& Interface : Class.InterfaceTypeNames)
					{
						if (const FMethodDecl* Method = FindMethodDecl(
						        Interface, MethodName, OutOwner, Visited))
						{
							return Method;
						}
					}
					return nullptr;
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					if (Interface.Name != Base)
					{
						continue;
					}
					if (const FMethodDecl* Method = FindDeclared(Interface))
					{
						return Method;
					}
					for (const std::string& Parent : Interface.BaseInterfaceNames)
					{
						if (const FMethodDecl* Method = FindMethodDecl(
						        Parent, MethodName, OutOwner, Visited))
						{
							return Method;
						}
					}
					return nullptr;
				}
				return nullptr;
			}

			std::string EmitResolvedMethodCall(
			    const std::string& ReceiverType,
			    const std::string& Object,
			    const std::string& MethodName,
			    const std::string& Arguments) const
			{
				if (HasStandardAttribute() && BaseType(ResolveAlias(ReceiverType)) == "attribute")
				{
					return Object + "." + PythonIdentifier(MethodName) + "(" + Arguments + ")";
				}

				std::string Owner;
				std::unordered_set<std::string> Visited;
				const FMethodDecl* Method = FindMethodDecl(
				    ReceiverType, MethodName, Owner, Visited);
				if (!Method)
				{
					return Object + "." + PythonIdentifier(MethodName) + "(" + Arguments + ")";
				}
				if (Method->bIsStatic)
				{
					const std::string Function = PythonIdentifier(Owner) + "." + PythonIdentifier(MethodName);
					if (Object == PythonIdentifier(Owner))
					{
						return Function + "(" + Arguments + ")";
					}
					return "_vs_static_call(" + Object + ", " + Function + (Arguments.empty() ? std::string{} : ", " + Arguments) + ")";
				}
				if (!Method->bVirtual && !Method->bOverride && !Method->bPureVirtual)
				{
					return PythonIdentifier(Owner) + "." + PythonIdentifier(MethodName) + "(" + Object + (Arguments.empty() ? std::string{} : ", " + Arguments) + ")";
				}
				return Object + "." + PythonIdentifier(MethodName) + "(" + Arguments + ")";
			}

			std::string EmitCall(const FCallExpr& Call)
			{
				if (Call.Callee == "__numeric_type" && Call.TypeArgs.size() == 1) return "_vs_numeric_type(" + QuotePython(Call.TypeArgs[0]) + ")";
				const FExprArgumentView Args = Call.GetArguments();
				if (Call.bStandardLibraryQualified && (Call.Callee == "__std_spawn" || Call.Callee == "__std_spawn_task") && !Args.empty() && ResolveAlias(InferExprType(*Args[0])) != "string")
				{
					Fail("callable task entry is not supported by Python AOT",
					    Call.Location);
					return "None";
				}
				const std::string Arguments = EmitArguments(Args);
				const auto Arg = [&](const std::size_t Index)
				{
					return Index < Args.size() && Args[Index]
					    ? EmitExpr(*Args[Index])
					    : std::string{"None"};
				};
				if (Call.CalleeExpr)
				{
					return EmitExpr(*Call.CalleeExpr) + "(" + Arguments + ")";
				}
				if (const FVarDeclStmt* CallableGlobal = ResolveGlobal(
				        Call.Callee, &Call.Location))
				{
					if (!FunctionValueReturnType(ResolveAlias(CallableGlobal->TypeName)).empty())
					{
						return "_vs_global_get(" + QuotePython(GlobalStorageName(*CallableGlobal)) + ")(" + Arguments + ")";
					}
				}
				const FFunctionDecl* const ResolvedFunction =
				    ResolveFunction(Call.Callee, &Call.Location);
				const std::string Name = ResolvedFunction != nullptr
				    ? ResolvedFunction->Name
				    : Call.Callee;
				if (!Call.TypeArgs.empty() && Call.Callee != "cast" && Call.Callee != "try_cast" && Call.Callee != "const_cast" && ResolvedFunction == nullptr && !FindMethodBindingCodegenInfo(MethodBindings, Call.Location) && TypeNames.find(BaseType(ResolveAlias(Call.Callee))) == TypeNames.end() && BaseType(ResolveAlias(Call.Callee)) != "channel")
				{
					Fail("explicit generic calls are not supported yet", Call.Location);
					return "None";
				}
				if (IsMethodBindingFactoryCall(Call) || IsWeakAttributeFactoryCall(Call))
				{
					const auto* Info = FindMethodBindingCodegenInfo(MethodBindings, Call.Location);
					if (Name == "__std_make_weak_attribute" || Name == "__std_make_weak_attribute_by_name" ||
					    !Info || !Info->bConstantName || Info->Selection.bHost)
					{
						Fail(
						    "Python AOT: weak, dynamic or host method binding requires the VeroScript runtime",
						    Call.Location);
						return "None";
					}
					std::vector<std::string> Parameters;
					std::string Return;
					Runtime::ParseFunctionType(Info->FunctionType, Parameters, Return);
					if (Runtime::IsReferenceTypeName(Return) ||
					    std::any_of(Parameters.begin(), Parameters.end(), Runtime::IsReferenceTypeName))
					{
						Fail("Python AOT: reference method binding requires the VeroScript runtime",
						    Call.Location);
						return "None";
					}
					std::string Names;
					for (std::size_t I = 0; I < Parameters.size(); ++I)
					{
						if (I)
						{
							Names += ",";
						}
						Names += "___vs_arg" + std::to_string(I);
					}
					std::string ReceiverType = InferExprType(*Args[0]);
					if (Call.TypeArgs.size() == 2)
					{
						ReceiverType = Call.TypeArgs[1];
					}

					const std::string Body = EmitResolvedMethodCall(
					    ReceiverType, "___vs_target", Info->Selection.MethodName, Names);
					const std::string Bound = "(lambda ___vs_target: (lambda " + Names + ": " + Body +
					    "))(_vs_binding_target(" + EmitExpr(*Args[0]) + "))";
					if (Info->FactoryName == "__std_bind_method") return Bound;
					return "_vs_bound_attribute(" + Bound + ", " +
					    QuotePython("attribute<" + Call.TypeArgs[0] + ">") + ")";
				}
				std::string CallBindings = EmitGenericCallBindings(Call, Args, ResolvedFunction);
				if (bFailed)
				{
					return "None";
				}
				if (Name == "__std_spawn")
				{
					const std::string CallerModule = CurrentFunctionModulePath.empty()
					    ? (Program.EntryModulePath.empty() ? "local" : Program.EntryModulePath)
					    : CurrentFunctionModulePath;
					CallBindings += (Arguments.empty() && CallBindings.empty() ? "" : ", ") + std::string{"___vs_caller_module="} + QuotePython(CallerModule);
				}
				if ((Name == "cast" || Name == "try_cast" || Name == "const_cast") && Call.TypeArgs.size() == 1)
				{
					if (Name == "try_cast")
					{
						return "_vs_try_cast(" + QuotePython(Call.TypeArgs[0]) + ", " + Arguments + ")";
					}
					return "_vs_checked_cast(" + QuotePython(Call.TypeArgs[0]) + ", " + Arguments + ")";
				}
				const auto MethodIt = CurrentMethodReturnTypes.find(Name);
				if (!CurrentTypeName.empty() && MethodIt != CurrentMethodReturnTypes.end())
				{
					return EmitResolvedMethodCall(
					    CurrentTypeName,
					    bInStaticMethod ? PythonIdentifier(CurrentTypeName) : "self",
					    Name,
					    Arguments);
				}
				// Source-defined functions take precedence over builtin spellings. This
				// preserves legal user shadowing (for example a local `now()`), while
				// explicit std aliases whose canonical names are `__std_*` still call
				// their imported source wrappers instead of being mistaken for raw
				// implementation intrinsics.
				const bool bUserShadowsNamespaceOnlyBuiltin =
				    !Call.bStandardLibraryQualified && !StandardLibrary::RequiredNamespaceForFunction(Name).empty();
				if (ResolvedFunction != nullptr && (bUserShadowsNamespaceOnlyBuiltin || Name.rfind("__std_", 0) == 0))
				{
					return FunctionPythonName(*ResolvedFunction) + "(" + Arguments + CallBindings + ")";
				}
				if (Name == "print")
				{
					return "_vs_print(" + Arguments + ")";
				}
				if (Name == "eprint")
				{
					return "_vs_eprint(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_write")
				{
					return "_vs_console_write(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_error")
				{
					return "_vs_console_write(" + Arguments + ", True)";
				}
				if (Call.bStandardLibraryQualified && Name == "console_flush")
				{
					return "_vs_sys.stdout.flush()";
				}
				if (Call.bStandardLibraryQualified && Name == "console_clear")
				{
					return "_vs_console_clear()";
				}
				if (Call.bStandardLibraryQualified && Name == "console_supports_color")
				{
					return "_vs_console_supports_color(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_supports_cursor")
				{
					return "_vs_console_supports_cursor(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_supports_clear")
				{
					return "_vs_console_supports_clear(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_is_output_terminal")
				{
					return "_vs_console_is_output_terminal(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_set_color")
				{
					return "_vs_console_set_color(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_reset_style")
				{
					return "_vs_console_reset_style(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_clear_line")
				{
					return "_vs_console_clear_line(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_move_cursor")
				{
					return "_vs_console_move_cursor(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_set_cursor_visible")
				{
					return "_vs_console_set_cursor_visible(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_width")
				{
					return "_vs_console_width(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_height")
				{
					return "_vs_console_height(" + Arguments + ")";
				}
				if (Call.bStandardLibraryQualified && Name == "console_is_interactive")
				{
					return "_vs_console_is_interactive()";
				}
				if (Call.bStandardLibraryQualified && Name.rfind("console_", 0) == 0)
				{
					Fail("unknown console builtin '" + Name + "' is not supported in standalone Python output", Call.Location);
					return "None";
				}
				if (Name == "len" || Name == "__array_prepare_sort")
				{
					const std::string ArgType = Args.size() == 1 && Args[0]
					    ? BaseType(ResolveAlias(InferExprType(*Args[0])))
					    : std::string{};
					return (ArgType == "wstring" ? "_vs_wlen(" : "_vs_len(") + Arguments + ")";
				}
				if (Name == "assert")
				{
					return "_vs_assert(" + Arguments + ")";
				}
				if (Name == "format" || Name == "__format")
				{
					return "_vs_format(" + Arguments + ")";
				}
				if (Name == "formatf" || Name == "__format_printf")
				{
					return "_vs_printf(" + Arguments + ")";
				}
				if (Name == "printf")
				{
					return "_vs_print(_vs_printf(" + Arguments + "))";
				}
				if (Name == "abs" || Name == "min" || Name == "max")
				{
					const std::string Function = Name == "abs" ? "abs" : "_vs_" + Name;
					return CastTo(InferExprType(Call), Function + "(" + Arguments + ")");
				}
				if (Name == "exit")
				{
					return "(_ for _ in ()).throw(_VsExit(" + Arguments + "))";
				}
				if (Name == "range")
				{
					return "_vs_range(" + Arguments + ")";
				}
				if (Name == "now")
				{
					return "_vs_time.time()";
				}
				if (Name == "steady_now")
				{
					return "_vs_time.monotonic()";
				}
				if (Name == "sleep")
				{
					return "_vs_time.sleep((" + Arguments + ") / 1000.0)";
				}
				if (Name == "getenv")
				{
					return "_vs_os.environ.get(" + Arguments + ", \"\")";
				}
				if (Name == "setenv")
				{
					return "_vs_setenv(" + Arguments + ")";
				}
				if (Name == "to_string" || Name == "to_wstring")
				{
					return "_vs_text(" + Arguments + ")";
				}
				if (Name == "to_int")
				{
					return "_vs_cast(\"int\", " + Arguments + ")";
				}
				if (Name == "to_int64")
				{
					return "_vs_cast(\"int64\", " + Arguments + ")";
				}
				if (Name == "to_unsigned")
				{
					return "_vs_cast(\"unsigned\", " + Arguments + ")";
				}
				if (Name == "to_uint64")
				{
					return "_vs_cast(\"uint64\", " + Arguments + ")";
				}
				if (Name == "__to_int8")
				{
					return "_vs_cast(\"int8\", " + Arguments + ")";
				}
				if (Name == "__to_uint8")
				{
					return "_vs_cast(\"uint8\", " + Arguments + ")";
				}
				if (Name == "__to_int16")
				{
					return "_vs_cast(\"int16\", " + Arguments + ")";
				}
				if (Name == "__to_uint16")
				{
					return "_vs_cast(\"uint16\", " + Arguments + ")";
				}
				if (Name == "to_double")
				{
					return "_vs_cast(\"double\", " + Arguments + ")";
				}
				if (Name == "to_float")
				{
					return "_vs_cast(\"float\", " + Arguments + ")";
				}
				if (Name == "__sqrt")
				{
					return "_vs_math_unary(\"sqrt\", " + Arguments + ")";
				}
				if (Name == "__sin")
				{
					return "_vs_math_unary(\"sin\", " + Arguments + ")";
				}
				if (Name == "__cos")
				{
					return "_vs_math_unary(\"cos\", " + Arguments + ")";
				}
				if (Name == "__tan")
				{
					return "_vs_math_unary(\"tan\", " + Arguments + ")";
				}
				if (Name == "__floor")
				{
					return "_vs_math_unary(\"floor\", " + Arguments + ")";
				}
				if (Name == "__ceil")
				{
					return "_vs_math_unary(\"ceil\", " + Arguments + ")";
				}
				if (Name == "__round")
				{
					return "_vs_round(" + Arguments + ")";
				}
				if (Name == "__trunc")
				{
					return "_vs_math_unary(\"trunc\", " + Arguments + ")";
				}
				if (Name == "__pow")
				{
					return "_vs_math_binary(\"pow\", " + Arguments + ")";
				}
				if (Name == "__exp")
				{
					return "_vs_math_unary(\"exp\", " + Arguments + ")";
				}
				if (Name == "__log")
				{
					return "_vs_math_unary(\"log\", " + Arguments + ")";
				}
				if (Name == "__log2")
				{
					return "_vs_math_unary(\"log2\", " + Arguments + ")";
				}
				if (Name == "__asin")
				{
					return "_vs_math_unary(\"asin\", " + Arguments + ")";
				}
				if (Name == "__acos")
				{
					return "_vs_math_unary(\"acos\", " + Arguments + ")";
				}
				if (Name == "__atan2")
				{
					return "_vs_math_binary(\"atan2\", " + Arguments + ")";
				}
				if (Name == "__isfinite")
				{
					return "_vs_math.isfinite(float(" + Arguments + "))";
				}
				if (Name == "__isnan")
				{
					return "_vs_math.isnan(float(" + Arguments + "))";
				}
				if (Name == "__substr")
				{
					return "_vs_substr(" + Arguments + ")";
				}
				if (Name == "__string_starts_with") return "_vs_string_starts(" + Arguments + ")";
				if (Name == "__string_ends_with") return "_vs_string_ends(" + Arguments + ")";
				if (Name == "__string_last_find") return "_vs_string_last_find(" + Arguments + ")";
				if (Name == "__string_repeat") return "_vs_string_repeat(" + Arguments + ")";
				if (Name == "__string_replace") return "_vs_string_replace(" + Arguments + ")";
				if (Name == "__string_trim") return "_vs_string_trim(" + Arguments + ")";
				if (Name == "__array_reverse") return "_vs_array_reverse(" + Arguments + ")";
				if (Name == "__array_rotate") return "_vs_array_rotate(" + Arguments + ")";
				if (Name == "__array_shuffle") return "_vs_array_shuffle(" + Arguments + ")";
				if (Name == "__random_next_uint") return "_vs_random_next(" + Arguments + ")";
				if (Name == "__random_index") return "_vs_random_index(" + Arguments + ")";
				if (Name == "__find")
				{
					return "_vs_find(" + Arguments + ")";
				}
				if (Name == "__char_code")
				{
					return "_vs_char_code(" + Arguments + ")";
				}
				if (Name == "__split")
				{
					return "_vs_split(" + Arguments + ")";
				}
				if (Name == "__join")
				{
					return "_vs_join(" + Arguments + ")";
				}
				if (Name == "__to_lower")
				{
					return "_vs_ascii_case(" + Arguments + ", False)";
				}
				if (Name == "__to_upper")
				{
					return "_vs_ascii_case(" + Arguments + ", True)";
				}
				if (Name == "__read_line" || Name == "read_line")
				{
					return "_vs_read_line()";
				}
				if (Name == "__read_string" || Name == "read_string" || Name == "__read_token" || Name == "read_token")
				{
					return "_vs_read_token()";
				}
				if (Name == "__read_int" || Name == "read_int")
				{
					return "_vs_read_int()";
				}
				if (Name == "__read_double" || Name == "read_double")
				{
					return "_vs_read_double()";
				}
				if (Name == "__read_bool" || Name == "read_bool")
				{
					return "_vs_read_bool()";
				}
				if (Name == "__read_file")
				{
					return "_vs_read_file(" + Arguments + ")";
				}
				if (Name == "__write_file")
				{
					return "_vs_write_file(" + Arguments + ")";
				}
				if (Name == "__append_file")
				{
					return "_vs_append_file(" + Arguments + ")";
				}
				if (Name == "__exists")
				{
					return "_vs_exists(" + Arguments + ")";
				}
				if (Name == "__is_file")
				{
					return "_vs_is_file(" + Arguments + ")";
				}
				if (Name == "__is_directory")
				{
					return "_vs_is_directory(" + Arguments + ")";
				}
				if (Name == "__remove_dir")
				{
					return "_vs_remove_dir(" + Arguments + ")";
				}
				if (Name == "__delete_file")
				{
					return "_vs_delete_file(" + Arguments + ")";
				}
				if (Name == "__mkdir")
				{
					return "_vs_pathlib.Path(" + Arguments + ").mkdir(parents=True, exist_ok=True)";
				}
				if (Name == "__list_dir")
				{
					return "_vs_list_dir(" + Arguments + ")";
				}
				if (Name == "__cwd")
				{
					return "str(_vs_pathlib.Path.cwd())";
				}
				if (Name == "__chdir")
				{
					return "_vs_os.chdir(" + Arguments + ")";
				}
				if (Name == "__channel_send")
				{
					return Arg(0) + ".send(" + Arg(1) + ")";
				}
				if (Name == "__channel_recv")
				{
					return Arg(0) + ".recv()";
				}
				if (Name == "__channel_close")
				{
					return Arg(0) + ".close()";
				}
				if (Name == "__channel_try_send")
				{
					return Arg(0) + ".try_send(" + Arg(1) + ")";
				}
				if (Name == "__channel_send_for")
				{
					return Arg(0) + ".send_for(" + Arg(1) + ", " + Arg(2) + ")";
				}
				if (Name == "__channel_try_recv")
				{
					return Arg(0) + ".try_recv()";
				}
				if (Name == "__channel_recv_for")
				{
					return Arg(0) + ".recv_for(" + Arg(1) + ")";
				}
				if (Name == "__channel_is_closed")
				{
					return Arg(0) + ".is_closed()";
				}
				if (Name == "__channel_size")
				{
					return Arg(0) + ".size()";
				}
				if (Name == "__channel_capacity")
				{
					return Arg(0) + ".capacity()";
				}
				if (Name == "__channel_set_capacity")
				{
					return Arg(0) + ".set_capacity(" + Arg(1) + ")";
				}
				if (Name == "__spawn" || Name == "__spawn_result")
				{
					std::string CallerModuleExpression = QuotePython(
					    CurrentFunctionModulePath.empty() ? "local" : CurrentFunctionModulePath);
					if (CurrentFunctionName == "__std_spawn" && CurrentFunctionModulePath.find("concurrent.vs") != std::string::npos)
					{
						CallerModuleExpression = "___vs_caller_module";
					}
					return "_vs_spawn(_vs_resolve_worker(" + Arg(0) + ", " + CallerModuleExpression + ", " + Arg(1) + "), " + Arg(1) + ", " + (Name == "__spawn_result" ? "True" : "False") + ")";
				}
				if (Name == "__join_task")
				{
					return "_vs_join_task(" + Arg(0) + ")";
				}
				if (Name == "__join_task_for")
				{
					return "_vs_join_task_for(" + Arg(0) + ", " + Arg(1) + ")";
				}
				if (Name == "__task_done")
				{
					return "_vs_task_done(" + Arg(0) + ")";
				}
				if (Name == "__cancel_requested")
				{
					return "_vs_cancel_requested()";
				}
				if (Name == "__cancel_task")
				{
					return "_vs_cancel_task(" + Arg(0) + ")";
				}
				const std::string Base = BaseType(ResolveAlias(Name));
				const auto TypedConstructor = [&](const std::string& PythonType)
				{
					return PythonType + "(" + Arguments + (Arguments.empty() ? std::string{} : ", ") + "type_name=_vs_resolve_type_name(" + QuotePython(Name) + "))";
				};
				if (Base == "array")
				{
					return TypedConstructor("_VsArray");
				}
				if (Base == "map" || Base == "ordered_map")
				{
					return TypedConstructor("_VsMap");
				}
				if (Base == "set")
				{
					return TypedConstructor("_VsSet");
				}
				if (Base == "deque")
				{
					return TypedConstructor("_VsDeque");
				}
				if (Base == "queue")
				{
					return TypedConstructor("_VsQueue");
				}
				if (Base == "stack")
				{
					return TypedConstructor("_VsStack");
				}
				if ((Base == "pair" || Base == "std.pair" || Base == "std::pair") && TypeArguments(ResolveAlias(Name)).size() == 2)
				{
					return TypedConstructor("_VsPair");
				}
				if (HasStandardAttribute() && Base == "attribute")
				{
					return "_VsAttribute(" + Arguments + (Arguments.empty() ? "" : ", ") +
					    "type_name=_vs_resolve_type_name(" + QuotePython(Name) + "))";
				}

				if (Base == "optional")
				{
					return "_VsOptional(" + Arguments + (Arguments.empty() ? std::string{} : ", ") + "type_name=_vs_resolve_type_name(" + QuotePython(Name) + "))";
				}
				if (Base == "channel")
				{
					std::string ChannelTypeName = Name;
					if (!Call.TypeArgs.empty())
					{
						ChannelTypeName += '<';
						for (std::size_t Index = 0; Index < Call.TypeArgs.size(); ++Index)
						{
							if (Index)
							{
								ChannelTypeName += ',';
							}
							ChannelTypeName += Call.TypeArgs[Index];
						}
						ChannelTypeName += '>';
					}
					return "_VsChannel(type_name=_vs_resolve_type_name(" + QuotePython(ChannelTypeName) + "))";
				}
				if (bHasStandardEvents && (Base == "delegate" || Base == "std.delegate" || Base == "std::delegate"))
				{
					return "_VsDelegate()";
				}
				if (bHasStandardEvents && (Base == "multicast_delegate" || Base == "std.multicast_delegate" || Base == "std::multicast_delegate"))
				{
					return "_VsMulticastDelegate()";
				}
				if (TypeNames.find(Base) != TypeNames.end())
				{
					return PythonIdentifier(Base) + "(" + Arguments + ")";
				}
				if (Base == "int" || Base == "int64" || Base == "uint64" || Base == "unsigned" || Base == "float" || Base == "double" || Base == "bool" || Base == "string")
				{
					const std::string Value = Arguments.empty() ? "_vs_default(" + QuotePython(Base) + ")" : Arguments;
					return "_vs_cast(" + QuotePython(Base) + ", " + Value + ")";
				}
				if (EnumNames.find(Base) != EnumNames.end())
				{
					const std::string Value = Arguments.empty()
					    ? "_vs_default(" + QuotePython(Name) + ")"
					    : Arguments;
					return "_vs_cast(" + QuotePython(Name) + ", " + Value + ")";
				}
				static const std::unordered_set<std::string> UnsupportedBuiltins = {
				    "__weak_create",
				    "__weak_lock",
				    "__weak_expired",
				    "__weak_reset",
				    "__reflection_string",
				    "__reflection_int",
				    "__reflection_bool",
				    "__reflection_int64",
				    "spawn",
				    "join_task",
				};
				if (UnsupportedBuiltins.find(Name) != UnsupportedBuiltins.end() || Name.rfind("__", 0) == 0)
				{
					Fail("builtin '" + Name + "' is not supported yet", Call.Location);
					return "None";
				}
				return (ResolvedFunction != nullptr
				               ? FunctionPythonName(*ResolvedFunction)
				               : PythonIdentifier(Name)) +
				    "(" + Arguments + CallBindings + ")";
			}

			std::string EmitMethodCall(const FMethodCallExpr& Call)
			{
				if (Call.TypeArgs.size() == 1 && (Call.Method == "get" || Call.Method == "set" || Call.Method == "invoke" || Call.Method == "invoke_static"))
				{
					Fail("executable reflection is not supported by Python AOT", Call.Location);
					return "None";
				}
				const FExprArgumentView Args = Call.GetArguments();
				if (HasStandardAttribute() && Call.Object &&
				    BaseType(ResolveAlias(InferExprType(*Call.Object))) == "attribute" &&
				    Call.Method == "try_get" && Args.size() == 1)
				{
					Fail("writable ref attribute reads are not supported by Python AOT", Call.Location);
					return "None";
				}
				if (HasStandardAttribute() && Call.Object &&
				    BaseType(ResolveAlias(InferExprType(*Call.Object))) == "attribute" &&
				    Call.Method == "has_same_configuration" && Args.size() == 1 &&
				    Args[0]->Kind == EExprKind::Ref)
				{
					const auto& Operand = *static_cast<const FRefExpr&>(*Args[0]).Operand;
					return EmitExpr(*Call.Object) + ".has_same_configuration(" + EmitExpr(Operand) + ")";
				}
				const std::string Arguments = EmitArguments(Args);
				std::string NamespaceName;
				if (Call.Object && TryBuildNamespaceMemberName(*Call.Object, Call.Method, NamespaceName))
				{
					if (const FVarDeclStmt* CallableGlobal = ResolveGlobal(
					        NamespaceName, &Call.Location))
					{
						if (!FunctionValueReturnType(
						        ResolveAlias(CallableGlobal->TypeName))
						        .empty())
						{
							return "_vs_global_get(" + QuotePython(GlobalStorageName(*CallableGlobal)) + ")(" + Arguments + ")";
						}
					}
					if (const FFunctionDecl* Function = ResolveFunction(
					        NamespaceName, &Call.Location))
					{
						if (!Call.TypeArgs.empty())
						{
							Fail("explicit generic namespace calls are not supported yet", Call.Location);
							return "None";
						}
						return FunctionPythonName(*Function) + "(" + Arguments + ")";
					}
				}
				const std::string Object = EmitExpr(*Call.Object);
				if (!Call.TypeArgs.empty())
				{
					Fail("explicit generic method calls are not supported yet", Call.Location);
					return "None";
				}
				return EmitResolvedMethodCall(
				    InferExprType(*Call.Object), Object, Call.Method, Arguments);
			}

