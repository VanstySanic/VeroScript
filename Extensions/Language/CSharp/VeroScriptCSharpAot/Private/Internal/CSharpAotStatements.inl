// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			static std::string LocalIdentifierIdentity(const std::string& Name)
			{
				// C#'s verbatim marker is not part of identifier identity: @lock and
				// lock denote the same symbol. Local names have no qualified segments.
				return !Name.empty() && Name.front() == '@' ? Name.substr(1) : Name;
			}

			static const std::unordered_set<std::string>& RecordSynthesizedMemberNames()
			{
				// A nominal record struct also receives equality operators whose CLR
				// metadata names share the declaration space with ordinary methods.
				static const std::unordered_set<std::string> Names = {
				    "Equals", "GetHashCode", "ToString", "PrintMembers",
				    "op_Equality", "op_Inequality"};
				return Names;
			}

			static bool IsRecordSynthesizedMemberName(const std::string& Name)
			{
				const std::string Identity = LocalIdentifierIdentity(Identifier(Name));
				const auto& Names = RecordSynthesizedMemberNames();
				return Names.find(Identity) != Names.end();
			}

			void IndexUserMemberEmissionNames()
			{
				UserFieldEmissionNames.clear();
				UserMethodEmissionNames.clear();
				for (const FStructDecl& Struct : Program->Structs)
				{
					if (!ShouldEmit(Struct.ModulePath) || AttributeModule(Struct.ModulePath))
					{
						continue;
					}
					std::unordered_set<std::string> UsedNames(
					    RecordSynthesizedMemberNames().begin(),
					    RecordSynthesizedMemberNames().end());
					for (const FFieldDecl& Field : Struct.Fields)
					{
						UsedNames.insert(LocalIdentifierIdentity(Identifier(Field.Name)));
					}
					for (const FMethodDecl& Method : Struct.Methods)
					{
						UsedNames.insert(LocalIdentifierIdentity(Identifier(Method.Name)));
					}
					std::unordered_map<std::string, std::string> RenamedMembers;
					std::uint32_t NextMemberId = 0;
					const auto EmittedName = [&](const std::string& Name) -> std::string
					{
						const std::string Identity = LocalIdentifierIdentity(Identifier(Name));
						if (const auto Found = RenamedMembers.find(Identity);
						    Found != RenamedMembers.end())
						{
							return Found->second;
						}
						const std::string Base = Identifier(Name);
						std::string Candidate;
						do
						{
							Candidate = Base + "__vs_member_" + std::to_string(NextMemberId++);
						}
						while (!UsedNames.insert(LocalIdentifierIdentity(Candidate)).second);
						RenamedMembers.emplace(Identity, Candidate);
						return Candidate;
					};
					for (const FFieldDecl& Field : Struct.Fields)
					{
						if (IsRecordSynthesizedMemberName(Field.Name))
						{
							UserFieldEmissionNames.emplace(&Field, EmittedName(Field.Name));
						}
					}
					for (const FMethodDecl& Method : Struct.Methods)
					{
						if (IsRecordSynthesizedMemberName(Method.Name))
						{
							UserMethodEmissionNames.emplace(&Method, EmittedName(Method.Name));
						}
					}
				}
			}

			std::string EmittedUserFieldName(const FFieldDecl& Field) const
			{
				const auto Found = UserFieldEmissionNames.find(&Field);
				return Found == UserFieldEmissionNames.end()
				    ? Identifier(Field.Name)
				    : Found->second;
			}

			std::string EmittedUserMethodName(const FMethodDecl& Method) const
			{
				const auto Found = UserMethodEmissionNames.find(&Method);
				return Found == UserMethodEmissionNames.end()
				    ? Identifier(Method.Name)
				    : Found->second;
			}

			void ConfigureTypeParameterEmissionNames(
			    const std::vector<std::string>& TypeParameters,
			    std::unordered_set<std::string> ReservedNames = {})
			{
				ActiveTypeParameterEmissionNames.clear();
				std::unordered_set<std::string> UsedNames;
				for (const std::string& Name : ReservedNames)
				{
					UsedNames.insert(LocalIdentifierIdentity(Name));
				}
				std::uint32_t NextTypeParameterId = 0;
				for (const std::string& Parameter : TypeParameters)
				{
					const std::string Base = Identifier(Parameter);
					std::string EmittedName = Base;
					while (!UsedNames.insert(LocalIdentifierIdentity(EmittedName)).second)
					{
						EmittedName = Base + "__vs_type_" + std::to_string(NextTypeParameterId++);
					}
					ActiveTypeParameterEmissionNames[NormalizeType(Parameter)] =
					    std::move(EmittedName);
				}
			}

			void ReserveActiveTypeParameterNamesForCallable()
			{
				for (const auto& [SourceName, EmittedName] : ActiveTypeParameterEmissionNames)
				{
					(void)SourceName;
					UsedLocalEmissionNames.insert(LocalIdentifierIdentity(EmittedName));
				}
			}

			std::string AllocateGeneratedLocalName(std::string Base)
			{
				if (UsedLocalEmissionNames.insert(LocalIdentifierIdentity(Base)).second)
				{
					return Base;
				}
				for (;;)
				{
					std::string Candidate = Base + "__vs_" + std::to_string(NextLocalEmissionId++);
					if (UsedLocalEmissionNames.insert(
					                              LocalIdentifierIdentity(Candidate))
					        .second)
					{
						return Candidate;
					}
				}
			}

			std::string AllocateSourceLocalName(
			    const std::string& Name,
			    const bool bProtectFieldBinding = true)
			{
				const std::string Base = Identifier(Name);
				if (bProtectFieldBinding && !ActiveTypeName.empty() && ResolveUserField(ActiveTypeName, Name).Decl)
				{
					UsedLocalEmissionNames.insert(LocalIdentifierIdentity(Base));
				}
				return AllocateGeneratedLocalName(Base);
			}

			std::string EmittedLocalName(const std::string& Name) const
			{
				const auto Found = LocalEmissionNames.find(Name);
				return Found == LocalEmissionNames.end() ? Identifier(Name) : Found->second;
			}

			void BindLocal(
			    const std::string& Name,
			    std::string Type,
			    std::string EmittedName,
			    const bool bConst,
			    const bool bRef)
			{
				LocalTypes[Name] = std::move(Type);
				LocalEmissionNames[Name] = std::move(EmittedName);
				LocalVariableNames.insert(Name);
				if (bConst)
				{
					LocalConstNames.insert(Name);
				}
				else
				{
					LocalConstNames.erase(Name);
				}
				if (bRef)
				{
					LocalRefNames.insert(Name);
				}
				else
				{
					LocalRefNames.erase(Name);
				}
			}

			void EmitBlock(const FBlockStmt& Block, const int Depth)
			{
				const auto SavedAliases = TypeAliases;
				const auto SavedLocalTypes = LocalTypes;
				const auto SavedLocalEmissionNames = LocalEmissionNames;
				const auto SavedLocalVariableNames = LocalVariableNames;
				const auto SavedLocalConstNames = LocalConstNames;
				const auto SavedLocalRefNames = LocalRefNames;
				Indent(Depth);
				Out << "{\n";
				for (const std::unique_ptr<FStmt>& Statement : Block.Statements)
				{
					EmitStmt(*Statement, Depth + 1);
					if (bFailed)
					{
						TypeAliases = SavedAliases;
						LocalTypes = SavedLocalTypes;
						LocalEmissionNames = SavedLocalEmissionNames;
						LocalVariableNames = SavedLocalVariableNames;
						LocalConstNames = SavedLocalConstNames;
						LocalRefNames = SavedLocalRefNames;
						return;
					}
				}
				Indent(Depth);
				Out << "}\n";
				TypeAliases = SavedAliases;
				LocalTypes = SavedLocalTypes;
				LocalEmissionNames = SavedLocalEmissionNames;
				LocalVariableNames = SavedLocalVariableNames;
				LocalConstNames = SavedLocalConstNames;
				LocalRefNames = SavedLocalRefNames;
			}

			std::string EmitForInitializer(const FStmt* Statement)
			{
				if (!Statement)
				{
					return {};
				}
				if (Statement->Kind == EStmtKind::VarDecl)
				{
					const auto& Variable = static_cast<const FVarDeclStmt&>(*Statement);
					const std::string ValueType = VariableValueType(Variable);
					if (bFailed)
					{
						return {};
					}
					const std::string MappedType = MapType(ValueType);
					if (bFailed)
					{
						return {};
					}
					const std::string Initializer = Variable.Initializer
					    ? EmitExpr(*Variable.Initializer, ValueType)
					    : DefaultValueForType(ValueType);
					if (bFailed)
					{
						return {};
					}
					const std::string EmittedName = AllocateSourceLocalName(Variable.Name);
					const std::string Result = MappedType + " " + EmittedName + " = " + Initializer;
					BindLocal(Variable.Name, ValueType, EmittedName, Variable.bIsConst, false);
					return Result;
				}
				if (Statement->Kind == EStmtKind::Expr)
				{
					return EmitStatementExpression(*static_cast<const FExprStmt&>(*Statement).Expression);
				}
				Fail("unsupported for-loop initializer", Statement->Location);
				return {};
			}

			bool EndsControlTransfer(const FBlockStmt& Block) const
			{
				if (Block.Statements.empty())
				{
					return false;
				}
				switch (Block.Statements.back()->Kind)
				{
				case EStmtKind::Break:
				case EStmtKind::Continue:
				case EStmtKind::Return:
				case EStmtKind::Throw:
				case EStmtKind::Goto:
				case EStmtKind::Fallthrough:
					return true;
				default:
					return false;
				}
			}

			void EmitSwitch(const FSwitchStmt& Switch, const int Depth)
			{
				const bool bUtf8String = ResolveAlias(InferExprType(*Switch.Discriminant)) == "string";
				Indent(Depth);
				Out << "switch (";
				if (bUtf8String)
				{
					Out << '(' << EmitExpr(*Switch.Discriminant) << ").Value";
				}
				else
				{
					Out << EmitExpr(*Switch.Discriminant);
				}
				Out << ")\n";
				Indent(Depth);
				Out << "{\n";
				for (std::size_t CaseIndex = 0; CaseIndex < Switch.Cases.size(); ++CaseIndex)
				{
					const auto SavedAliases = TypeAliases;
					const auto SavedLocalTypes = LocalTypes;
					const auto SavedLocalEmissionNames = LocalEmissionNames;
					const auto SavedLocalVariableNames = LocalVariableNames;
					const auto SavedLocalConstNames = LocalConstNames;
					const auto SavedLocalRefNames = LocalRefNames;
					const FSwitchCase& Case = Switch.Cases[CaseIndex];
					for (const std::unique_ptr<FExpr>& Label : Case.Labels)
					{
						Indent(Depth + 1);
						Out << "case ";
						if (bUtf8String && Label->Kind == EExprKind::StringLiteral)
						{
							Out << '"' << EscapeCSharpByteString(static_cast<const FStringLiteralExpr&>(*Label).Value) << '"';
						}
						else
						{
							Out << EmitExpr(*Label);
						}
						Out << ":\n";
					}
					if (Case.bIsDefault)
					{
						Indent(Depth + 1);
						Out << "default:\n";
					}
					Indent(Depth + 2);
					Out << "{\n";
					const bool bFallsThrough = Case.Body && !Case.Body->Statements.empty() && Case.Body->Statements.back()->Kind == EStmtKind::Fallthrough;
					if (Case.Body)
					{
						const std::size_t Count = Case.Body->Statements.size() - (bFallsThrough ? 1u : 0u);
						for (std::size_t Index = 0; Index < Count; ++Index)
						{
							EmitStmt(*Case.Body->Statements[Index], Depth + 3);
						}
					}
					if (bFallsThrough)
					{
						if (CaseIndex + 1 >= Switch.Cases.size())
						{
							Fail("fallthrough cannot target past the last switch case");
							return;
						}
						const FSwitchCase& Next = Switch.Cases[CaseIndex + 1];
						Indent(Depth + 3);
						if (Next.bIsDefault)
						{
							Out << "goto default;\n";
						}
						else if (!Next.Labels.empty())
						{
							Out << "goto case ";
							if (bUtf8String && Next.Labels.front()->Kind == EExprKind::StringLiteral)
							{
								Out << '"' << EscapeCSharpByteString(static_cast<const FStringLiteralExpr&>(*Next.Labels.front()).Value) << '"';
							}
							else
							{
								Out << EmitExpr(*Next.Labels.front());
							}
							Out << ";\n";
						}
					}
					else if (!Case.Body || !EndsControlTransfer(*Case.Body))
					{
						Indent(Depth + 3);
						Out << "break;\n";
					}
					Indent(Depth + 2);
					Out << "}\n";
					TypeAliases = SavedAliases;
					LocalTypes = SavedLocalTypes;
					LocalEmissionNames = SavedLocalEmissionNames;
					LocalVariableNames = SavedLocalVariableNames;
					LocalConstNames = SavedLocalConstNames;
					LocalRefNames = SavedLocalRefNames;
				}
				Indent(Depth);
				Out << "}\n";
			}

			void EmitStmt(const FStmt& Statement, const int Depth)
			{
				EmitLine(Statement.Location);
				switch (Statement.Kind)
				{
				case EStmtKind::Expr:
					{
						Indent(Depth);
						Out << EmitStatementExpression(*static_cast<const FExprStmt&>(Statement).Expression) << ";\n";
						break;
					}
				case EStmtKind::Block:
					{
						EmitBlock(static_cast<const FBlockStmt&>(Statement), Depth);
						break;
					}
				case EStmtKind::VarDecl:
					{
						const auto& Variable = static_cast<const FVarDeclStmt&>(Statement);
						if (Variable.bIsLocalStatic)
						{
							const auto Type = VariableValueType(Variable);
							if (!Runtime::IsPrimitiveValueTypeName(ResolveAlias(Type)))
							{
								Fail("local static objects and dependent types require the Core AOT exporter", Variable.Location);
								return;
							}
							const auto Mapped = MapType(Type);
							const auto Initializer = Variable.Initializer ? EmitExpr(*Variable.Initializer, Type) : DefaultValueForType(Type);
							const auto Slot = AllocateGeneratedLocalName("__static_cell");
							const auto Name = AllocateSourceLocalName(Variable.Name);
							bNeedsLocalStatics = true;
							Indent(Depth);
							Out << "var " << Slot << " = VsLocalStatic<" << Mapped << ">(() => default(" << Mapped << ")!);\n";
							Indent(Depth);
							Out << "if (" << Slot << ".Begin())\n";
							Indent(Depth);
							Out << "{\n";
							Indent(Depth + 1);
							Out << "try { " << Slot << ".Commit(" << Initializer << "); }\n";
							Indent(Depth + 1);
							Out << "catch { " << Slot << ".Abort(); throw; }\n";
							Indent(Depth);
							Out << "}\n";
							Indent(Depth);
							Out << (Variable.bIsConst ? "ref readonly " : "ref ") << Mapped << ' ' << Name
							    << " = ref " << Slot << ".Value;\n";
							BindLocal(Variable.Name, Type, Name, Variable.bIsConst, true);
							break;
						}
						if (Variable.bIsRef)
						{
							if (!Variable.Initializer)
							{
								Fail("local reference alias requires an initializer", Statement.Location);
								return;
							}
							const std::string ValueType = VariableValueType(Variable);
							if (bFailed)
							{
								return;
							}
							const std::string MappedType = MapType(ValueType);
							if (bFailed)
							{
								return;
							}
							const std::string Initializer = EmitExpr(
							    *Variable.Initializer, ValueType);
							if (bFailed)
							{
								return;
							}
							const std::string EmittedName = AllocateSourceLocalName(Variable.Name);
							Indent(Depth);
							Out << (Variable.bIsConst ? "ref readonly " : "ref ")
							    << MappedType << ' ' << EmittedName
							    << " = ref " << Initializer << ";\n";
							BindLocal(Variable.Name, ValueType, EmittedName,
							    Variable.bIsConst, true);
							break;
						}
						const std::string ValueType = VariableValueType(Variable);
						if (bFailed)
						{
							return;
						}
						const std::string MappedType = MapType(ValueType);
						if (bFailed)
						{
							return;
						}
						const std::string Initializer = Variable.Initializer
						    ? EmitExpr(*Variable.Initializer, ValueType)
						    : DefaultValueForType(ValueType);
						if (bFailed)
						{
							return;
						}
						const std::string EmittedName = AllocateSourceLocalName(Variable.Name);
						Indent(Depth);
						Out << MappedType << ' ' << EmittedName
						    << " = " << Initializer << ";\n";
						BindLocal(Variable.Name, ValueType, EmittedName,
						    Variable.bIsConst, false);
						break;
					}
				case EStmtKind::VarDeclGroup:
					{
						const auto& Group = static_cast<const FVarDeclGroupStmt&>(Statement);
						for (const auto& Declaration : Group.Declarations)
						{
							if (Declaration)
							{
								EmitStmt(*Declaration, Depth);
							}
						}
						break;
					}
				case EStmtKind::TypeAlias:
					{
						const auto& Alias = static_cast<const FTypeAliasStmt&>(Statement);
						TypeAliases[Alias.Name] = ResolveAlias(Alias.TypeName);
						break;
					}
				case EStmtKind::Return:
					{
						const auto& Return = static_cast<const FReturnStmt&>(Statement);
						Indent(Depth);
						Out << "return";
						if (Return.Value)
						{
							if (IsReferenceTypeSpelling(ActiveReturnType))
							{
								Out << " ref";
							}
							Out << ' ' << EmitExpr(*Return.Value, ActiveReturnType);
						}
						Out << ";\n";
						break;
					}
				case EStmtKind::If:
					{
						const auto& If = static_cast<const FIfStmt&>(Statement);
						Indent(Depth);
						Out << "if (" << EmitExpr(*If.Condition) << ")\n";
						EmitBlock(*If.ThenBranch, Depth);
						if (If.ElseBranch)
						{
							Indent(Depth);
							Out << "else\n";
							EmitBlock(*If.ElseBranch, Depth);
						}
						break;
					}
				case EStmtKind::While:
					{
						const auto& While = static_cast<const FWhileStmt&>(Statement);
						Indent(Depth);
						Out << "while (" << EmitExpr(*While.Condition) << ")\n";
						EmitBlock(*While.Body, Depth);
						break;
					}
				case EStmtKind::For:
					{
						const auto& For = static_cast<const FForStmt&>(Statement);
						const auto SavedLocalTypes = LocalTypes;
						const auto SavedLocalEmissionNames = LocalEmissionNames;
						const auto SavedLocalVariableNames = LocalVariableNames;
						const auto SavedLocalConstNames = LocalConstNames;
						const auto SavedLocalRefNames = LocalRefNames;
						const auto SavedAliases = TypeAliases;
						int LoopDepth = Depth;
						const bool bGroupedInitializer = For.Init && (For.Init->Kind == EStmtKind::VarDeclGroup || (For.Init->Kind == EStmtKind::VarDecl && static_cast<const FVarDeclStmt&>(*For.Init).bIsLocalStatic));
						std::string Initializer;
						if (bGroupedInitializer)
						{
							Indent(Depth);
							Out << "{\n";
							if (For.Init->Kind == EStmtKind::VarDecl)
							{
								EmitStmt(*For.Init, Depth + 1);
							}
							else
							{
								const auto& Group = static_cast<const FVarDeclGroupStmt&>(*For.Init);
								for (const auto& Declaration : Group.Declarations)
								{
									if (Declaration)
									{
										EmitStmt(*Declaration, Depth + 1);
									}
								}
							}
							LoopDepth = Depth + 1;
						}
						else
						{
							Initializer = EmitForInitializer(For.Init.get());
						}
						for (const auto& InitExpression : For.InitExpressions)
						{
							if (!InitExpression)
							{
								continue;
							}
							if (!Initializer.empty())
							{
								Initializer += ", ";
							}
							Initializer += EmitStatementExpression(*InitExpression);
						}
						Indent(LoopDepth);
						Out << "for (" << Initializer << "; ";
						if (For.Condition)
						{
							Out << EmitExpr(*For.Condition);
						}
						Out << "; ";
						bool bHasStep = false;
						if (For.Step)
						{
							Out << EmitStatementExpression(*For.Step);
							bHasStep = true;
						}
						for (const auto& StepExpression : For.StepExpressions)
						{
							if (!StepExpression)
							{
								continue;
							}
							if (bHasStep)
							{
								Out << ", ";
							}
							Out << EmitStatementExpression(*StepExpression);
							bHasStep = true;
						}
						Out << ")\n";
						EmitBlock(*For.Body, LoopDepth);
						if (bGroupedInitializer)
						{
							Indent(Depth);
							Out << "}\n";
						}
						LocalTypes = SavedLocalTypes;
						LocalEmissionNames = SavedLocalEmissionNames;
						LocalVariableNames = SavedLocalVariableNames;
						LocalConstNames = SavedLocalConstNames;
						LocalRefNames = SavedLocalRefNames;
						TypeAliases = SavedAliases;
						break;
					}
				case EStmtKind::ForEach:
					{
						const auto& For = static_cast<const FForEachStmt&>(Statement);
						if (For.bHasKeyBinding || For.bIsRef)
						{
							Fail("map destructuring and ref foreach are not implemented", Statement.Location);
							return;
						}
						const auto SavedLocalTypes = LocalTypes;
						const auto SavedLocalEmissionNames = LocalEmissionNames;
						const auto SavedLocalVariableNames = LocalVariableNames;
						const auto SavedLocalConstNames = LocalConstNames;
						const auto SavedLocalRefNames = LocalRefNames;
						const std::string ElementType = ResolveAlias(For.ElementTypeName);
						const std::string CollectionType = InferExprType(*For.Collection);
						std::string CollectionBase;
						std::vector<std::string> CollectionArgs;
						if (!SplitGenericType(CollectionType, CollectionBase, CollectionArgs))
						{
							Fail("foreach collection type could not be resolved", Statement.Location);
							return;
						}
						const bool bMap = (CollectionBase == "map" || CollectionBase == "ordered_map") && CollectionArgs.size() == 2;
						std::string ElementBase;
						std::vector<std::string> ElementArgs;
						const bool bMapEntries = bMap && SplitGenericType(ElementType, ElementBase, ElementArgs) && ElementBase == "pair" && ElementArgs.size() == 2 && MapType(ElementArgs[0]) == MapType(CollectionArgs[0]) && MapType(ElementArgs[1]) == MapType(CollectionArgs[1]);
						if (bMapEntries && HasUserPairTemplate())
						{
							Fail("map entries with a user pair<T,U> template require the VM backend", Statement.Location);
							return;
						}
						const bool bArray = CollectionBase == "array";
						const char* Snapshot = bMapEntries ? "VsSnapshotEntries("
						    : bArray                       ? "VsIterateArray("
						                                   : "VsSnapshot(";
						const std::string Collection = EmitExpr(*For.Collection);
						if (bFailed)
						{
							return;
						}
						const std::string EmittedName = AllocateSourceLocalName(For.ElementName);
						Indent(Depth);
						Out << "foreach (" << MapType(For.ElementTypeName) << ' '
						    << EmittedName << " in "
						    << Snapshot
						    << Collection << "))\n";
						BindLocal(For.ElementName, ElementType == "auto" ? (bMap ? CollectionArgs[1] : (!CollectionArgs.empty() ? CollectionArgs[0] : ElementType)) : ElementType, EmittedName, For.bIsConst, false);
						EmitBlock(*For.Body, Depth);
						LocalTypes = SavedLocalTypes;
						LocalEmissionNames = SavedLocalEmissionNames;
						LocalVariableNames = SavedLocalVariableNames;
						LocalConstNames = SavedLocalConstNames;
						LocalRefNames = SavedLocalRefNames;
						break;
					}
				case EStmtKind::Switch:
					{
						EmitSwitch(static_cast<const FSwitchStmt&>(Statement), Depth);
						break;
					}
				case EStmtKind::Break:
					{
						Indent(Depth);
						Out << "break;\n";
						break;
					}
				case EStmtKind::Continue:
					{
						Indent(Depth);
						Out << "continue;\n";
						break;
					}
				case EStmtKind::Fallthrough:
					{
						Fail("fallthrough is only valid as the last switch-case statement", Statement.Location);
						break;
					}
				case EStmtKind::Goto:
					{
						Indent(Depth);
						Out << "goto " << Identifier(static_cast<const FGotoStmt&>(Statement).Name) << ";\n";
						break;
					}
				case EStmtKind::Label:
					{
						Indent(std::max(0, Depth - 1));
						Out << Identifier(static_cast<const FLabelStmt&>(Statement).Name) << ":\n";
						break;
					}
				case EStmtKind::Try:
					{
						const auto& Try = static_cast<const FTryStmt&>(Statement);
						const std::uint32_t ExceptionId = NextExceptionId++;
						const std::string CarrierName = AllocateGeneratedLocalName(
						    "___vs_exception_" + std::to_string(ExceptionId));
						Indent(Depth);
						Out << "try\n";
						EmitBlock(*Try.TryBlock, Depth);
						if (!Try.Catches.empty())
						{
							Indent(Depth);
							Out << "catch (VsExceptionCarrier " << CarrierName << ")\n";
							Indent(Depth);
							Out << "{\n";
							bool bHasConditional = false;
							bool bHasCatchAll = false;
							for (std::size_t CatchIndex = 0;
							    CatchIndex < Try.Catches.size(); ++CatchIndex)
							{
								const FCatchClause& Clause = Try.Catches[CatchIndex];
								const auto SavedAliases = TypeAliases;
								const auto SavedLocalTypes = LocalTypes;
								const auto SavedLocalEmissionNames = LocalEmissionNames;
								const auto SavedLocalVariableNames = LocalVariableNames;
								const auto SavedLocalConstNames = LocalConstNames;
								const auto SavedLocalRefNames = LocalRefNames;
								Indent(Depth + 1);
								if (bHasConditional)
								{
									Out << "else" << (Clause.bCatchAll ? '\n' : ' ');
									if (Clause.bCatchAll)
									{
										Indent(Depth + 1);
									}
								}
								std::string CaughtName;
								std::string MappedType;
								if (Clause.bCatchAll)
								{
									Out << "{\n";
									bHasCatchAll = true;
								}
								else
								{
									MappedType = MapType(Clause.TypeName);
									CaughtName = AllocateGeneratedLocalName(
									    "___vs_caught_" + std::to_string(ExceptionId) + "_" + std::to_string(CatchIndex));
									Out << "if (" << CarrierName << ".TryGet<" << MappedType
									    << ">(out " << MappedType << ' ' << CaughtName << "))\n";
									Indent(Depth + 1);
									Out << "{\n";
									bHasConditional = true;
								}
								if (!Clause.Name.empty())
								{
									const std::string EmittedName =
									    AllocateSourceLocalName(Clause.Name);
									Indent(Depth + 2);
									Out << MappedType << ' '
									    << EmittedName << " = " << CaughtName << ";\n";
									BindLocal(Clause.Name, ResolveAlias(Clause.TypeName),
									    EmittedName, Clause.bIsConst, false);
								}
								const bool bNeedsRefRebind = Clause.bIsRef && !Clause.Name.empty();
								ActiveCatchRefRebinds.push_back(bNeedsRefRebind
								        ? CarrierName + ".Rebind(" + EmittedLocalName(Clause.Name) + ")"
								        : std::string{});
								if (Clause.Body)
								{
									EmitBlock(*Clause.Body, Depth + 2);
								}
								ActiveCatchRefRebinds.pop_back();
								Indent(Depth + 1);
								Out << "}\n";
								TypeAliases = SavedAliases;
								LocalTypes = SavedLocalTypes;
								LocalEmissionNames = SavedLocalEmissionNames;
								LocalVariableNames = SavedLocalVariableNames;
								LocalConstNames = SavedLocalConstNames;
								LocalRefNames = SavedLocalRefNames;
							}
							if (!bHasCatchAll)
							{
								Indent(Depth + 1);
								if (bHasConditional)
								{
									Out << "else\n";
									Indent(Depth + 1);
								}
								Out << "{\n";
								Indent(Depth + 2);
								Out << "throw;\n";
								Indent(Depth + 1);
								Out << "}\n";
							}
							Indent(Depth);
							Out << "}\n";
						}
						if (Try.FinallyBlock)
						{
							Indent(Depth);
							Out << "finally\n";
							EmitBlock(*Try.FinallyBlock, Depth);
						}
						break;
					}
				case EStmtKind::Throw:
					{
						const auto& Throw = static_cast<const FThrowStmt&>(Statement);
						Indent(Depth);
						if (!Throw.Value)
						{
							if (!ActiveCatchRefRebinds.empty() && !ActiveCatchRefRebinds.back().empty())
							{
								Out << ActiveCatchRefRebinds.back() << ";\n";
								Indent(Depth);
							}
							Out << "throw;\n";
						}
						else
						{
							Out << "throw new VsExceptionCarrier("
							    << EmitExpr(*Throw.Value) << ");\n";
						}
						break;
					}
				case EStmtKind::DoWhile:
					{
						const auto& DoWhile = static_cast<const FDoWhileStmt&>(Statement);
						Indent(Depth);
						Out << "do\n";
						EmitBlock(*DoWhile.Body, Depth);
						Indent(Depth);
						Out << "while (" << EmitExpr(*DoWhile.Condition) << ");\n";
						break;
					}
				default:
					{
						break;
					}
				}
			}

