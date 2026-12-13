// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			bool CaptureStorageBinding(const FExpr& Expr, const int Indent,
			    std::string& Read, std::string& WritePrefix, std::string& WriteSuffix)
			{
				if (Expr.Kind == EExprKind::Identifier)
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(Expr).Name;
					Read = EmitIdentifier(Name, &Expr.Location);
					if (LocalNames.find(Name) == LocalNames.end() && !CurrentTypeName.empty() &&
					    (bInStaticMethod || CurrentFields.find(Name) == CurrentFields.end()) &&
					    CurrentStaticFields.find(Name) != CurrentStaticFields.end())
					{
						std::unordered_set<std::string> Visited;
						const std::string Owner = FindStaticFieldOwner(CurrentTypeName, Name, Visited);
						WritePrefix = "_vs_static_set(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Name)) + ", ";
						WriteSuffix = ")";
					}
					else if (LocalNames.find(Name) == LocalNames.end() && CurrentFields.find(Name) == CurrentFields.end())
					{
						if (const FVarDeclStmt* Global = ResolveGlobal(Name, &Expr.Location))
						{
							WritePrefix = "_vs_global_set(" + QuotePython(GlobalStorageName(*Global)) + ", ";
							WriteSuffix = ")";
						}
					}
					if (WritePrefix.empty())
					{
						WritePrefix = Read + " = ";
					}
					return true;
				}
				if (Expr.Kind != EExprKind::MemberAccess) return false;
				const auto& Member = static_cast<const FMemberAccessExpr&>(Expr);
				std::string NamespaceName;
				if (Member.Object && TryBuildNamespaceMemberName(*Member.Object, Member.Member, NamespaceName))
				{
					if (const FVarDeclStmt* Global = ResolveGlobal(NamespaceName, &Expr.Location))
					{
						Read = "_vs_global_get(" + QuotePython(GlobalStorageName(*Global)) + ')';
						WritePrefix = "_vs_global_set(" + QuotePython(GlobalStorageName(*Global)) + ", ";
						WriteSuffix = ")";
						return true;
					}
				}
				std::unordered_set<std::string> Visited;
				const std::string Owner = FindStaticFieldOwner(InferExprType(*Member.Object), Member.Member, Visited);
				if (!Owner.empty())
				{
					Out << Pad(Indent) << EmitExpr(*Member.Object) << "\n";
					Read = "_vs_static_get(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Member.Member)) + ')';
					WritePrefix = "_vs_static_set(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Member.Member)) + ", ";
					WriteSuffix = ")";
					return true;
				}
				const std::string Receiver = "___vs_receiver_" + std::to_string(NextTempId++);
				Out << Pad(Indent) << Receiver << " = " << EmitExpr(*Member.Object) << "\n";
				Read = Receiver + '.' + PythonIdentifier(Member.Member);
				WritePrefix = Read + " = ";
				return true;
			}

			void EmitAssignmentStatement(const FAssignExpr& Assign, const int Indent)
			{
				if (!Assign.Target || !Assign.Value)
				{
					Fail("invalid assignment", Assign.Location);
					return;
				}
				std::string Target;
				std::string ThreadLocalSetter;
				std::string ContainerWriteback;
				if (Assign.Target->Kind == EExprKind::Identifier)
				{
					const std::string& Name =
					    static_cast<const FIdentifierExpr&>(*Assign.Target).Name;
					if (LocalNames.find(Name) == LocalNames.end() && !CurrentTypeName.empty() &&
					    (bInStaticMethod || CurrentFields.find(Name) == CurrentFields.end()) &&
					    CurrentStaticFields.find(Name) != CurrentStaticFields.end())
					{
						std::unordered_set<std::string> Visited;
						const std::string Owner = FindStaticFieldOwner(CurrentTypeName, Name, Visited);
						Target = "_vs_static_get(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Name)) + ")";
						ThreadLocalSetter = "_vs_static_set(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Name)) + ", ";
					}
					else if (LocalNames.find(Name) == LocalNames.end() && CurrentFields.find(Name) == CurrentFields.end())
					{
						if (const FVarDeclStmt* Global = ResolveGlobal(Name, &Assign.Location))
						{
							Target = "_vs_global_get(" + QuotePython(GlobalStorageName(*Global)) + ")";
							ThreadLocalSetter = "_vs_global_set(" + QuotePython(GlobalStorageName(*Global)) + ", ";
						}
					}
				}
				else if (Assign.Target->Kind == EExprKind::MemberAccess)
				{
					const auto& Member = static_cast<const FMemberAccessExpr&>(*Assign.Target);
					std::string NamespaceName;
					if (Member.Object && TryBuildNamespaceMemberName(*Member.Object, Member.Member, NamespaceName))
					{
						if (const FVarDeclStmt* Global = ResolveGlobal(
						        NamespaceName, &Assign.Location))
						{
							Target = "_vs_global_get(" + QuotePython(GlobalStorageName(*Global)) + ")";
							ThreadLocalSetter = "_vs_global_set(" + QuotePython(GlobalStorageName(*Global)) + ", ";
						}
					}
					if (ThreadLocalSetter.empty())
					{
						std::unordered_set<std::string> Visited;
						const std::string Owner = FindStaticFieldOwner(
						    InferExprType(*Member.Object), Member.Member, Visited);
						if (!Owner.empty())
						{
							Out << Pad(Indent) << EmitExpr(*Member.Object) << "\n";
							Target = "_vs_static_get(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Member.Member)) + ")";
							ThreadLocalSetter = "_vs_static_set(" + PythonIdentifier(Owner) + ", " + QuotePython(PythonIdentifier(Member.Member)) + ", ";
						}
					}
				}
				if (Assign.Target->Kind == EExprKind::MemberAccess)
				{
					if (ThreadLocalSetter.empty())
					{
						const auto& Member = static_cast<const FMemberAccessExpr&>(*Assign.Target);
						const std::string ObjectTemp = "___vs_object_" + std::to_string(NextTempId++);
						Out << Pad(Indent) << ObjectTemp << " = " << EmitExpr(*Member.Object) << "\n";
						Target = ObjectTemp + "." + PythonIdentifier(Member.Member);
					}
				}
				else if (Assign.Target->Kind == EExprKind::IndexAccess)
				{
					const auto& Index = static_cast<const FIndexAccessExpr&>(*Assign.Target);
					std::vector<const FIndexAccessExpr*> Path;
					const FExpr* Root = Assign.Target.get();
					bool ReferencePath = true;
					while (Root->Kind == EExprKind::IndexAccess)
					{
						const auto& Step = static_cast<const FIndexAccessExpr&>(*Root);
						const std::string Type = ResolveAlias(InferExprType(*Step.Object));
						ReferencePath = ReferencePath && (Runtime::IsDynamicArrayTypeName(Type) ||
						    Runtime::IsDequeTypeName(Type) || Runtime::IsNativeArrayTypeName(Type) ||
						    Runtime::IsScriptArgsArrayTypeName(Type));
						Path.push_back(&Step);
						Root = Step.Object.get();
					}
					ReferencePath = ReferencePath && Path.size() > 1 &&
					    (Root->Kind == EExprKind::Identifier || Root->Kind == EExprKind::MemberAccess);
					std::string Read, WritePrefix, WriteSuffix;
					if (ReferencePath && CaptureStorageBinding(*Root, Indent, Read, WritePrefix, WriteSuffix))
					{
						// GetIndexPathRef retains the root binding and indices, not a row snapshot.
						Target = Read;
						for (auto Step = Path.rbegin(); Step != Path.rend(); ++Step)
						{
							const std::string IndexTemp = "___vs_index_" + std::to_string(NextTempId++);
							Out << Pad(Indent) << IndexTemp << " = " << EmitExpr(*(*Step)->Index) << "\n";
							Target += '[' + IndexTemp + ']';
						}
					}
					else
					{
						const bool Bound = CaptureStorageBinding(*Index.Object, Indent, Read, WritePrefix, WriteSuffix);
						const std::string ObjectTemp = "___vs_object_" + std::to_string(NextTempId++);
						const std::string IndexTemp = "___vs_index_" + std::to_string(NextTempId++);
						Out << Pad(Indent) << ObjectTemp << " = " << (Bound ? Read : EmitExpr(*Index.Object)) << "\n";
						Out << Pad(Indent) << IndexTemp << " = " << EmitExpr(*Index.Index) << "\n";
						Target = ObjectTemp + '[' + IndexTemp + ']';
						if (Bound)
						{
							ContainerWriteback = WritePrefix + ObjectTemp + WriteSuffix;
						}
					}
				}
				else if (Target.empty())
				{
					Target = EmitExpr(*Assign.Target);
				}
				std::string Value = EmitExpr(*Assign.Value);
				if (Assign.bIsCompound)
				{
					Value = EmitCompound(
					    Assign.CompoundOp, Target, Value, InferBinaryType(Assign.CompoundOp, InferExprType(*Assign.Target), InferExprType(*Assign.Value)));
				}
				Value = CastTo(InferExprType(*Assign.Target), Value);
				if (!ThreadLocalSetter.empty())
				{
					Out << Pad(Indent) << ThreadLocalSetter << Value << ")\n";
				}
				else
				{
					Out << Pad(Indent) << Target << " = " << Value << "\n";
				}
				if (!ContainerWriteback.empty())
				{
					Out << Pad(Indent) << ContainerWriteback << "\n";
				}
			}

			void EmitBlockContents(const FBlockStmt& Block, const int Indent)
			{
				FLocalState Saved = SaveLocalState();
				if (Block.Statements.empty())
				{
					Out << Pad(Indent) << "pass\n";
					RestoreLocalState(std::move(Saved));
					return;
				}
				for (const std::unique_ptr<FStmt>& Statement : Block.Statements)
				{
					if (Statement)
					{
						EmitStmt(*Statement, Indent);
					}
					if (bFailed)
					{
						break;
					}
				}
				RestoreLocalState(std::move(Saved));
			}

			void EmitStmt(const FStmt& Stmt, const int Indent)
			{
				switch (Stmt.Kind)
				{
				case EStmtKind::Block:
					{
						EmitBlockContents(static_cast<const FBlockStmt&>(Stmt), Indent);
						return;
					}
				case EStmtKind::Expr:
					{
						const auto& Node = static_cast<const FExprStmt&>(Stmt);
						if (Node.Expression && Node.Expression->Kind == EExprKind::Assign)
						{
							EmitAssignmentStatement(static_cast<const FAssignExpr&>(*Node.Expression), Indent);
						}
						else
						{
							Out << Pad(Indent) << (Node.Expression ? EmitExpr(*Node.Expression) : "None") << "\n";
						}
						return;
					}
				case EStmtKind::VarDeclGroup:
					{
						for (const auto& Declaration : static_cast<const FVarDeclGroupStmt&>(Stmt).Declarations)
						{
							if (Declaration)
							{
								EmitStmt(*Declaration, Indent);
							}

							if (bFailed) return;
						}
						return;
					}
				case EStmtKind::VarDecl:
					{
						const auto& Node = static_cast<const FVarDeclStmt&>(Stmt);
						if (Node.bIsLocalStatic)
						{
							Fail("local static storage requires the VeroScript runtime; Python source output is unsupported", Node.Location);
							return;
						}
						if (bEmittingTopLevel)
						{
							ActiveModulePath = !Node.ModulePath.empty()
							    ? Node.ModulePath
							    : std::string(Node.Location.FileLabel);
							ActiveNamespace = NamespaceOfSymbol(Node.Name);
						}
						if (Node.Initializer && Node.Initializer->Kind == EExprKind::Lambda)
						{
							Fail("source lambdas are not supported yet", Node.Initializer->Location);
							return;
						}
						if (Node.bIsRef)
						{
							Fail("reference local '" + Node.Name + "' is not supported yet", Node.Location);
							return;
						}
						const std::string TypeName = Node.TypeName == "auto" && Node.Initializer
						    ? InferExprType(*Node.Initializer)
						    : Node.TypeName;
						if (TypeName.empty() || TypeName == "auto")
						{
							Fail("cannot resolve local type for '" + Node.Name + "'", Node.Location);
							return;
						}
						if (!ValidateSupportedType(
						        TypeName, "local '" + Node.Name + "'", Node.Location))
						{
							return;
						}
						// A declaration's initializer resolves names in the enclosing
						// scope; only later declarations see this new local binding.
						const std::string Initializer = Node.Initializer
						    ? EmitExpr(*Node.Initializer, &TypeName)
						    : "_vs_default(" + QuotePython(TypeName) + ')';
						const std::string EmittedName = bEmittingTopLevel
						    ? GlobalStorageName(Node)
						    : DeclareLocal(Node.Name, TypeName);
						Out << Pad(Indent);
						if (bEmittingTopLevel)
						{
							Out << "_vs_define_global(" << QuotePython(EmittedName) << ", ";
						}
						else
						{
							Out << EmittedName << " = ";
						}
						Out << "_vs_cast(" << QuotePython(TypeName) << ", " << Initializer;
						Out << (bEmittingTopLevel ? "))\n" : ")\n");
						return;
					}
				case EStmtKind::TypeAlias:
					{
						Fail("local type aliases are not supported yet", Stmt.Location);
						return;
					}
				case EStmtKind::Return:
					{
						const auto& Node = static_cast<const FReturnStmt&>(Stmt);
						Out << Pad(Indent) << "return";
						if (Node.Value)
						{
							Out << " _vs_cast(" << QuotePython(CurrentReturnType) << ", " << EmitExpr(*Node.Value) << ')';
						}
						Out << "\n";
						return;
					}
				case EStmtKind::If:
					{
						const auto& Node = static_cast<const FIfStmt&>(Stmt);
						Out << Pad(Indent) << "if _vs_condition(" << EmitExpr(*Node.Condition) << "):\n";
						if (Node.ThenBranch)
						{
							EmitBlockContents(*Node.ThenBranch, Indent + 1);
						}
						else
						{
							Out << Pad(Indent + 1) << "pass\n";
						}
						if (Node.ElseBranch)
						{
							Out << Pad(Indent) << "else:\n";
							EmitBlockContents(*Node.ElseBranch, Indent + 1);
						}
						return;
					}
				case EStmtKind::While:
					{
						const auto& Node = static_cast<const FWhileStmt&>(Stmt);
						Out << Pad(Indent) << "while _vs_condition(" << EmitExpr(*Node.Condition) << "):\n";
						BreakTargets.push_back(EBreakTarget::Loop);
						ContinueTargets.push_back(EContinueTarget::NativeLoop);
						if (Node.Body)
						{
							EmitBlockContents(*Node.Body, Indent + 1);
						}
						else
						{
							Out << Pad(Indent + 1) << "pass\n";
						}
						ContinueTargets.pop_back();
						BreakTargets.pop_back();
						return;
					}
				case EStmtKind::For:
					{
						const auto& Node = static_cast<const FForStmt&>(Stmt);
						FLocalState Saved = SaveLocalState();
						if (Node.Init)
						{
							EmitStmt(*Node.Init, Indent);
						}
						Out << Pad(Indent) << "while " << (Node.Condition ? "_vs_condition(" + EmitExpr(*Node.Condition) + ')' : "True") << ":\n";
						Out << Pad(Indent + 1) << "try:\n";
						BreakTargets.push_back(EBreakTarget::Loop);
						ContinueTargets.push_back(EContinueTarget::TransformedFor);
						if (Node.Body)
						{
							EmitBlockContents(*Node.Body, Indent + 2);
						}
						else
						{
							Out << Pad(Indent + 2) << "pass\n";
						}
						ContinueTargets.pop_back();
						BreakTargets.pop_back();
						Out << Pad(Indent + 1) << "except _VsForContinue:\n"
						    << Pad(Indent + 2) << "pass\n";
						if (Node.Step)
						{
							if (Node.Step->Kind == EExprKind::Assign)
							{
								EmitAssignmentStatement(static_cast<const FAssignExpr&>(*Node.Step), Indent + 1);
							}
							else
							{
								Out << Pad(Indent + 1) << EmitExpr(*Node.Step) << "\n";
							}
						}
						RestoreLocalState(std::move(Saved));
						return;
					}
				case EStmtKind::ForEach:
					{
						const auto& Node = static_cast<const FForEachStmt&>(Stmt);
						if (Node.bIsRef)
						{
							Fail("reference foreach bindings are not supported yet", Node.Location);
							return;
						}
						const std::string CollectionType = ResolveAlias(InferExprType(*Node.Collection));
						const std::string CollectionBase = BaseType(CollectionType);
						const std::string CollectionExpr = EmitExpr(*Node.Collection);
						FLocalState Saved = SaveLocalState();
						const std::string CollectionName = "___vs_foreach_collection_" + std::to_string(NextTempId++);
						const std::string ItemName = "___vs_foreach_item_" + std::to_string(NextTempId++);
						const std::string ElementType = Node.ElementTypeName == "auto"
						    ? ([&]()
						{
							const std::vector<std::string> Args = TypeArguments(CollectionType);
							return (CollectionBase == "map" || CollectionBase == "ordered_map") && Args.size() > 1 ? Args[1] : !Args.empty() ? Args.front()
							                                                                                                                 : std::string{};
						})()
						    : Node.ElementTypeName;
						if (!ValidateSupportedType(
						        CollectionType, "foreach collection", Node.Location) ||
						    !ValidateSupportedType(
						        ElementType, "foreach element '" + Node.ElementName + "'", Node.Location) ||
						    (Node.bHasKeyBinding && !ValidateSupportedType(Node.KeyTypeName, "foreach key '" + Node.KeyName + "'", Node.Location)))
						{
							RestoreLocalState(std::move(Saved));
							return;
						}
						const std::string ElementName = DeclareLocal(Node.ElementName, ElementType);
						Out << Pad(Indent) << CollectionName << " = " << CollectionExpr << "\n";
						const bool bMap = CollectionBase == "map" || CollectionBase == "ordered_map";
						const std::string ResolvedElemBase = BaseType(ResolveAlias(Node.ElementTypeName));
						const bool bPairEntry = bMap && !Node.bHasKeyBinding && (ResolvedElemBase == "pair" || ResolvedElemBase == "std.pair" || ResolvedElemBase == "std::pair") && TypeArguments(ResolveAlias(Node.ElementTypeName)).size() == 2;
						if (bMap && Node.bHasKeyBinding)
						{
							const std::string KeyName = DeclareLocal(Node.KeyName, Node.KeyTypeName);
							Out << Pad(Indent) << "for " << ItemName << " in list("
							    << CollectionName << ".keys()):\n";
							Out << Pad(Indent + 1) << KeyName << " = _vs_cast("
							    << QuotePython(Node.KeyTypeName) << ", " << ItemName << ")\n";
							Out << Pad(Indent + 1) << ElementName << " = _vs_cast("
							    << QuotePython(ElementType) << ", " << CollectionName << '[' << ItemName << "])\n";
						}
						else if (bPairEntry)
						{
							Out << Pad(Indent) << "for " << ItemName << " in " << CollectionName << ".entries():\n";
							Out << Pad(Indent + 1) << ElementName << " = _vs_cast("
							    << QuotePython(ElementType) << ", " << ItemName << ")\n";
						}
						else if (bMap)
						{
							Out << Pad(Indent) << "for " << ItemName << " in list("
							    << CollectionName << ".keys()):\n";
							Out << Pad(Indent + 1) << ElementName << " = _vs_cast("
							    << QuotePython(ElementType) << ", " << CollectionName << '[' << ItemName << "])\n";
						}
						else if (CollectionBase == "array")
						{
							Out << Pad(Indent) << "for " << ItemName << " in _vs_live_length_snapshot("
							    << CollectionName << "):\n";
							Out << Pad(Indent + 1) << ElementName << " = _vs_cast("
							    << QuotePython(ElementType) << ", " << ItemName << ")\n";
						}
						else
						{
							Out << Pad(Indent) << "for " << ItemName << " in _vs_clone("
							    << CollectionName << "):\n";
							Out << Pad(Indent + 1) << ElementName << " = _vs_cast("
							    << QuotePython(ElementType) << ", " << ItemName << ")\n";
						}
						BreakTargets.push_back(EBreakTarget::Loop);
						ContinueTargets.push_back(EContinueTarget::NativeLoop);
						if (Node.Body)
						{
							EmitBlockContents(*Node.Body, Indent + 1);
						}
						ContinueTargets.pop_back();
						BreakTargets.pop_back();
						RestoreLocalState(std::move(Saved));
						return;
					}
				case EStmtKind::Break:
					{
						Out << Pad(Indent)
						    << (!BreakTargets.empty() && BreakTargets.back() == EBreakTarget::Switch
						               ? "raise _VsSwitchBreak\n"
						               : "break\n");
						return;
					}
				case EStmtKind::Continue:
					{
						Out << Pad(Indent)
						    << (!ContinueTargets.empty() && ContinueTargets.back() == EContinueTarget::TransformedFor
						               ? "raise _VsForContinue\n"
						               : "continue\n");
						return;
					}
				case EStmtKind::Try:
					{
						EmitTry(static_cast<const FTryStmt&>(Stmt), Indent);
						return;
					}
				case EStmtKind::Throw:
					{
						const auto& Node = static_cast<const FThrowStmt&>(Stmt);
						Out << Pad(Indent) << (Node.Value ? "_vs_throw(" + EmitExpr(*Node.Value) + ")" : "raise") << "\n";
						return;
					}
				case EStmtKind::Switch:
					{
						EmitSwitch(static_cast<const FSwitchStmt&>(Stmt), Indent);
						return;
					}
				case EStmtKind::Fallthrough:
					{
						Fail("switch fallthrough is not supported yet", Stmt.Location);
						return;
					}
				case EStmtKind::Goto:
				case EStmtKind::Label:
					{
						Fail("goto and labels are not supported by the Python backend", Stmt.Location);
						return;
					}
				default:
					{
						Fail("unsupported statement", Stmt.Location);
						return;
					}
				}
			}

			void EmitTry(const FTryStmt& Node, const int Indent)
			{
				Out << Pad(Indent) << "try:\n";
				if (Node.TryBlock)
				{
					EmitBlockContents(*Node.TryBlock, Indent + 1);
				}
				else
				{
					Out << Pad(Indent + 1) << "pass\n";
				}
				if (!Node.Catches.empty())
				{
					const std::string ExceptionName = "___vs_exception_" + std::to_string(NextTempId++);
					Out << Pad(Indent) << "except _VsThrown as " << ExceptionName << ":\n";
					bool bFirst = true;
					bool bCatchAll = false;
					for (const FCatchClause& Catch : Node.Catches)
					{
						FLocalState Saved = SaveLocalState();
						if (Catch.bIsRef)
						{
							Fail("reference catch bindings are not supported yet", Catch.Location);
							RestoreLocalState(std::move(Saved));
							return;
						}
						if (Catch.bCatchAll)
						{
							Out << Pad(Indent + 1) << (bFirst ? "if True:\n" : "else:\n");
							bCatchAll = true;
						}
						else
						{
							Out << Pad(Indent + 1) << (bFirst ? "if " : "elif ")
							    << "_vs_is_type(" << QuotePython(Catch.TypeName) << ", "
							    << ExceptionName << ".value):\n";
						}
						bFirst = false;
						if (!Catch.Name.empty())
						{
							const std::string CatchName = DeclareLocal(Catch.Name, Catch.TypeName);
							Out << Pad(Indent + 2) << CatchName << " = _vs_cast("
							    << QuotePython(Catch.TypeName) << ", " << ExceptionName << ".value)\n";
						}
						if (Catch.Body)
						{
							EmitBlockContents(*Catch.Body, Indent + 2);
						}
						else
						{
							Out << Pad(Indent + 2) << "pass\n";
						}
						RestoreLocalState(std::move(Saved));
					}
					if (!bCatchAll)
					{
						Out << Pad(Indent + 1) << "else:\n"
						    << Pad(Indent + 2) << "raise\n";
					}
				}
				if (Node.FinallyBlock)
				{
					Out << Pad(Indent) << "finally:\n";
					EmitBlockContents(*Node.FinallyBlock, Indent + 1);
				}
			}

			bool IsTerminalSwitchBreak(const FBlockStmt& Body) const
			{
				return !Body.Statements.empty() && Body.Statements.back() && Body.Statements.back()->Kind == EStmtKind::Break;
			}

			void EmitSwitch(const FSwitchStmt& Node, const int Indent)
			{
				const std::string ValueName = "___vs_switch_" + std::to_string(NextTempId++);
				Out << Pad(Indent) << ValueName << " = " << EmitExpr(*Node.Discriminant) << "\n";
				Out << Pad(Indent) << "try:\n";
				const int CaseIndent = Indent + 1;
				bool bFirst = true;
				auto EmitCase = [&](const FSwitchCase& Case)
				{
					if (!Case.Body)
					{
						return;
					}
					if (!Case.bIsDefault && !IsTerminalSwitchBreak(*Case.Body))
					{
						Fail("each Python AOT switch case must end with break; fallthrough is not supported yet", Case.Body->Location);
						return;
					}
					if (Case.bIsDefault)
					{
						Out << Pad(CaseIndent) << (bFirst ? "if True:\n" : "else:\n");
					}
					else
					{
						Out << Pad(CaseIndent) << (bFirst ? "if " : "elif ");
						for (std::size_t Index = 0; Index < Case.Labels.size(); ++Index)
						{
							if (Index)
							{
								Out << " or ";
							}
							Out << ValueName << " == " << EmitExpr(*Case.Labels[Index]);
						}
						Out << ":\n";
					}
					bFirst = false;
					FLocalState Saved = SaveLocalState();
					const std::size_t Count = Case.Body->Statements.size();
					if (Count == 0)
					{
						Out << Pad(CaseIndent + 1) << "pass\n";
					}
					BreakTargets.push_back(EBreakTarget::Switch);
					for (std::size_t Index = 0; Index < Count; ++Index)
					{
						if (Case.Body->Statements[Index])
						{
							EmitStmt(*Case.Body->Statements[Index], CaseIndent + 1);
						}
					}
					BreakTargets.pop_back();
					RestoreLocalState(std::move(Saved));
				};
				// Python's else must be last even when the source default label is not.
				for (const FSwitchCase& Case : Node.Cases)
				{
					if (!Case.bIsDefault)
					{
						EmitCase(Case);
					}
					if (bFailed)
					{
						return;
					}
				}
				for (const FSwitchCase& Case : Node.Cases)
				{
					if (Case.bIsDefault)
					{
						EmitCase(Case);
					}
					if (bFailed)
					{
						return;
					}
				}
				if (bFirst)
				{
					Out << Pad(CaseIndent) << "pass\n";
				}
				Out << Pad(Indent) << "except _VsSwitchBreak:\n"
				    << Pad(Indent + 1) << "pass\n";
			}

			void EmitTopLevel()
			{
				CurrentTypeName.clear();
				CurrentFields.clear();
				CurrentStaticFields.clear();
				CurrentFieldTypes.clear();
				CurrentMethodReturnTypes.clear();
				ResetLocalState();
				bEmittingTopLevel = true;
				for (const std::unique_ptr<FStmt>& Statement : Program.TopLevelStatements)
				{
					if (Statement && Statement->Kind == EStmtKind::VarDecl)
					{
						const auto& Global = static_cast<const FVarDeclStmt&>(*Statement);
						ActiveModulePath = !Global.ModulePath.empty()
						    ? Global.ModulePath
						    : std::string(Global.Location.FileLabel);
						ActiveNamespace = NamespaceOfSymbol(Global.Name);
					}
					if (Statement)
					{
						EmitStmt(*Statement, 0);
					}
					if (bFailed)
					{
						return;
					}
				}
				bEmittingTopLevel = false;
				ActiveModulePath.clear();
				ActiveNamespace.clear();
				Out << "_vs_freeze_thread_defaults()\n";
				if (!Program.TopLevelStatements.empty())
				{
					Out << '\n';
				}
			}

			void EmitEntryPoint()
			{
				Out << "if __name__ == \"__main__\":\n"
				    << "\ttry:\n"
				    << "\t\ttry:\n"
				    << "\t\t\t___vs_result = _vs_script_main(";
				if (MainFunction && MainFunction->Parameters.size() == 1)
				{
					Out << "_VsArray(_vs_sys.argv[1:], type_name=\"array<string>\")";
				}
				Out << ")\n"
				    << "\t\texcept _VsExit as ___vs_exit:\n"
				    << "\t\t\traise SystemExit(___vs_exit.code) from None\n"
				    << "\t\tif isinstance(___vs_result, int):\n"
				    << "\t\t\traise SystemExit(___vs_result)\n"
				    << "\tfinally:\n"
				    << "\t\ttry:\n"
				    << "\t\t\t_vs_shutdown()\n"
				    << "\t\tfinally:\n"
				    << "\t\t\t_vs_console_restore()\n";
			}

