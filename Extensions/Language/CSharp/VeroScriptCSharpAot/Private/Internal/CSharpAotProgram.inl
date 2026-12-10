// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

		bool ValidateCSharpInitialization(const FBytecodeModule& Module, std::string& OutError)
		{
			std::vector<bool> Initialized(Module.GlobalNames.size(), false);
			auto Completed = Module.GlobalInitRanges;
			std::sort(Completed.begin(), Completed.end(), [](const auto& Left, const auto& Right)
			{
				return Left.EndOffset < Right.EndOffset;
			});
			std::size_t NextCompleted = 0;
			std::unordered_map<std::uint16_t, std::uint16_t> GlobalClosures;
			std::unordered_map<std::uint16_t, decltype(GlobalClosures)> ActiveFunctions, ActiveTypes;
			const auto CheckInspectionDepth = [&]()
			{
				// Acyclic startup calls and field initializers still consume native
				// recursion frames. Reject them before exhausting the generator's stack.
				constexpr std::size_t MaxInspectionDepth = 256;
				if (ActiveFunctions.size() + ActiveTypes.size() <= MaxInspectionDepth) return true;
				OutError = CSharpDiagnostic("startup function/type inspection depth requires the Core runtime");
				return false;
			};
			bool bTrackGlobalWrites = true;
			const auto IsUnsafe = [&](const std::size_t Slot)
			{
				return !Initialized[Slot] && Module.GlobalTypeNames[Slot] != "int" &&
				    !Module.GlobalMetadata[Slot].bLocalStatic;
			};
			const auto CheckRecursiveContext = [&](const decltype(GlobalClosures)& Previous)
			{
				if (Previous == GlobalClosures) return true;
				for (std::size_t Slot = 0; Slot < Initialized.size(); ++Slot)
				{
					if (IsUnsafe(Slot))
					{
						OutError = CSharpDiagnostic("recursive startup callable binding changes with uninitialized non-int global/static storage require the Core runtime");
						return false;
					}
				}
				return true;
			};
			std::function<bool(const std::vector<std::uint8_t>&, bool)> Inspect;
			const auto InspectFunction = [&](const std::uint16_t Index)
			{
				const auto [Found, Entered] = ActiveFunctions.emplace(Index, GlobalClosures);
				if (!Entered) return CheckRecursiveContext(Found->second);
				if (!CheckInspectionDepth()) return false;
				const bool Result = Inspect(Module.Functions[Index].Code, false);
				ActiveFunctions.erase(Index);
				return Result;
			};
			Inspect = [&](const std::vector<std::uint8_t>& Code, const bool bEntry)
			{
				bool bStraightLine = true;
				for (std::size_t Offset = 0; !bEntry && Offset < Code.size();)
				{
					const auto Opcode = static_cast<EOpcode>(Code[Offset]);
					bStraightLine = bStraightLine && Opcode != EOpcode::Jmp && Opcode != EOpcode::JmpIfFalse &&
					    Opcode != EOpcode::JmpIfLocalGeImm;
					Offset += Bytecode::InstructionSize(Opcode);
				}
				std::unordered_map<std::uint16_t, std::uint16_t> LocalClosures;
				std::optional<std::uint16_t> LastClosure;
				for (std::size_t Offset = 0; Offset < Code.size();)
				{
					if (bEntry)
					{
						ActiveFunctions.clear();
						ActiveTypes.clear();
						while (NextCompleted < Completed.size() && Completed[NextCompleted].EndOffset <= Offset)
						{
							Initialized[Completed[NextCompleted++].GlobalSlot] = true;
							bStraightLine = true;
						}
					}
					const auto Opcode = static_cast<EOpcode>(Code[Offset]);
					const auto Size = Bytecode::InstructionSize(Opcode);
					const auto Operand = Size >= 3 ? Bytecode::ReadU16LE(Code.data() + Offset + 1) : std::uint16_t{0};
					std::optional<std::uint16_t> NextClosure;
					if (bEntry && (Opcode == EOpcode::Jmp || Opcode == EOpcode::JmpIfFalse || Opcode == EOpcode::JmpIfLocalGeImm))
					{
						bStraightLine = false;
					}
					const bool bPreviousWrites = bTrackGlobalWrites;
					bTrackGlobalWrites = bTrackGlobalWrites && bStraightLine;
					if ((Opcode == EOpcode::LoadGlobal || Opcode == EOpcode::MakeGlobalRef) && IsUnsafe(Operand))
					{
						OutError = CSharpDiagnostic("startup reads or references of uninitialized non-int global/static storage require the Core runtime");
						return false;
					}
					if (Opcode == EOpcode::Call || Opcode == EOpcode::CallBoundMethod)
					{
						if (!InspectFunction(Operand)) return false;
					}
					else if (Opcode == EOpcode::MakeClosure)
					{
						// Merely creating a callable does not execute its deferred body.
						NextClosure = Operand;
					}
					else if (Opcode == EOpcode::CallIndirect)
					{
						if (LastClosure && !InspectFunction(*LastClosure)) return false;
						if (!LastClosure)
						{
							for (std::size_t Slot = 0; Slot < Initialized.size(); ++Slot)
							{
								if (IsUnsafe(Slot))
								{
									OutError = CSharpDiagnostic("unresolved startup callable targets with uninitialized non-int global/static storage require the Core runtime");
									return false;
								}
							}
						}
					}
					else if (Opcode == EOpcode::LoadGlobal || Opcode == EOpcode::LoadLocal)
					{
						const auto& Closures = Opcode == EOpcode::LoadGlobal ? GlobalClosures : LocalClosures;
						if (const auto Found = Closures.find(Operand); Found != Closures.end())
						{
							NextClosure = Found->second;
						}
					}
					else if (Opcode == EOpcode::StoreGlobal || Opcode == EOpcode::StoreLocal || Opcode == EOpcode::BindLocal)
					{
						auto& Closures = Opcode == EOpcode::StoreGlobal ? GlobalClosures : LocalClosures;
						if (bStraightLine && LastClosure && (Opcode != EOpcode::StoreGlobal || bTrackGlobalWrites))
						{
							Closures[Operand] = *LastClosure;
						}
						else
						{
							Closures.erase(Operand);
						}
						if (bStraightLine && bTrackGlobalWrites && Opcode == EOpcode::StoreGlobal)
						{
							Initialized[Operand] = true;
						}
					}
					else if (Opcode == EOpcode::CallMethod)
					{
						const bool bPreviousWrites = bTrackGlobalWrites;
						bTrackGlobalWrites = false;
						for (std::size_t Index = 0; Index < Module.Functions.size(); ++Index)
						{
							const auto& Function = Module.Functions[Index];
							if (Function.bIsMethod && MethodLinkageLeafMatches(Function.Name, Module.StringPool[Operand]) &&
								!InspectFunction(static_cast<std::uint16_t>(Index)))
							{
								return false;
							}
						}
						bTrackGlobalWrites = bPreviousWrites;
					}
					else if (Opcode == EOpcode::NewObject)
					{
						const auto [Found, Entered] = ActiveTypes.emplace(Operand, GlobalClosures);
						if (Entered)
						{
							if (!CheckInspectionDepth()) return false;
							for (const auto& Field : Module.Types[Operand].Fields)
							{
								if (Field.bHasInitCode && !Inspect(Field.InitCode, false)) return false;
							}
							ActiveTypes.erase(Operand);
						}
						else if (!CheckRecursiveContext(Found->second))
						{
							return false;
						}
					}
					LastClosure = NextClosure;
					bTrackGlobalWrites = bPreviousWrites;
					if (bStraightLine && (Opcode == EOpcode::Return || Opcode == EOpcode::Throw))
					{
						break;
					}
					Offset += Size;
				}
				return true;
			};
			return Inspect(Module.InitCode, true);
		}

		bool CompileCheck(
		    const FProgram& Program,
		    std::string& OutError,
		    const IHostBindingCatalog* const Bindings,
		    std::unique_ptr<FBytecodeModule>& OutModule, std::vector<FMethodBindingCodegenInfo>& OutBindings)
		{
			if (RequiresCoreTemplateExport(Program))
			{
				OutError = "AOT: extended template applications require the Core AOT exporter";
				return false;
			}
			VeroScriptCompiler Compiler;
			Compiler.SetCollectRuntimeMemoryTypes(true);
			std::unique_ptr<FBytecodeModule> Module = Compiler.Compile(
			    Program,
			    Bindings ? &Bindings->GetNativeFunctions() : nullptr,
			    Bindings);
			if (!Module || Compiler.HasError())
			{
				OutError = Compiler.HasError()
				    ? Compiler.GetError().Message
				    : CSharpDiagnostic("compile check failed");
				return false;
			}
			if (Numerics::UsesRuntimeNumerics(*Module, Bindings ? &Bindings->GetNativeFunctions() : nullptr))
			{
				OutError = "AOT: bigint/rational require the VeroScript numeric runtime; standalone output is unsupported";
				return false;
			}
			if (Variant::UsesRuntime(*Module, Bindings ? &Bindings->GetNativeFunctions() : nullptr))
			{
				OutError = "diag.aot_variant_unsupported: variant requires the VeroScript runtime; standalone output is unsupported";
				return false;
			}
			if (StandardLibrary::UsesRuntimeFoundation(*Module))
			{
				OutError = "AOT: standard-library foundation operations require the VeroScript runtime; standalone output is unsupported";
				return false;
			}
			if (Compiler.UsesRuntimeMemoryTypes() ||
			    Memory::UsesRuntimeMemory(*Module, Bindings ? &Bindings->GetNativeFunctions() : nullptr))
			{
				OutError =
				    "AOT: std::memory requires the VeroScript runtime; standalone output is unsupported";
				return false;
			}
			if (!ValidateCSharpInitialization(*Module, OutError)) return false;

			OutBindings = Compiler.GetMethodBindingCodegenInfo();
			OutModule = std::move(Module);
			return true;
		}

		bool EmitCSharpFromProgramInternal(
		    const FProgram& InputProgram,
		    std::string& OutCSharp,
		    std::string& OutError,
		    const IHostBindingCatalog* const Bindings,
		    std::string* const OutRuntimeFragment = nullptr,
		    std::string* const OutProgramFragment = nullptr,
		    std::string* const OutEntryFragment = nullptr)
		{
			OutCSharp.clear();
			OutError.clear();
			auto PreparedInput = PrepareCodegenProgram(InputProgram, {}, Bindings, OutError);
			if (!PreparedInput) return false;
			const auto& Program = *PreparedInput;

			std::unique_ptr<FBytecodeModule> CheckedModule;
			std::vector<FMethodBindingCodegenInfo> MethodBindings;
			if (!CompileCheck(Program, OutError, Bindings, CheckedModule, MethodBindings))
			{
				return false;
			}
			auto ConstantProgram = CloneProgramWithConstantValues(Program, *CheckedModule, OutError);
			for (const auto& Function : CheckedModule->Functions)
			{
				for (std::size_t Ip = 0; Ip < Function.Code.size();)
				{
					const auto Op = static_cast<EOpcode>(Function.Code[Ip]);
					if (Op == EOpcode::LoadGlobal || Op == EOpcode::StoreGlobal || Op == EOpcode::MakeGlobalRef)
					{
						const auto Slot = Bytecode::ReadU16LE(Function.Code.data() + Ip + 1u);
						if (Slot < CheckedModule->GlobalMetadata.size() && CheckedModule->GlobalMetadata[Slot].bLocalStatic && std::none_of(Function.LocalStaticInitializers.begin(), Function.LocalStaticInitializers.end(), [&](const auto& Initializer)
						{
							return Initializer.GlobalSlot == Slot;
						}))
						{
							OutError = "AOT: references to enclosing local static storage require the Core AOT exporter";
							return false;
						}
					}
					Ip += Bytecode::InstructionSize(Op);
				}
			}
			if (!ConstantProgram) return false;
			if (HasScopedTypeDeclarations(*ConstantProgram))
			{
				OutError = "AOT: nested and local types require the VeroScript runtime; standalone output is unsupported";
				return false;
			}
			if (Variant::UsesRuntime(*ConstantProgram))
			{
				OutError = "diag.aot_variant_unsupported: variant requires the VeroScript runtime; standalone output is unsupported";
				return false;
			}
			FCSharpEmitter Emitter;
			Emitter.Program = ConstantProgram.get();
			Emitter.CheckedModule = CheckedModule.get();
			Emitter.MethodBindings = std::move(MethodBindings);
			Emitter.HostBindings = Bindings;
			Emitter.UnusedModules = CollectUnusedCoreImplementations(Program, *CheckedModule);
			if (!Emitter.Emit())
			{
				OutError = Emitter.Error;
				return false;
			}
			OutCSharp = Emitter.Out.str();
			if (OutRuntimeFragment)
			{
				*OutRuntimeFragment = Emitter.RuntimeFragment();
			}
			if (OutProgramFragment)
			{
				*OutProgramFragment = Emitter.ProgramFragment();
			}
			if (OutEntryFragment)
			{
				*OutEntryFragment = Emitter.EntryFragment();
			}
			return true;
		}

		// Use resolved calls for executable dependencies and scoped AST references
		// for declarations, including uninstantiated generics.
		// The full program is validated first. Globals/static initialization and
		// package declarations remain roots; unknown source graphs are left intact.
		std::unordered_set<std::string> CollectUnusedCoreImplementations(
		    const FProgram& Program, const FBytecodeModule& CheckedModule)
		{
			if (!Program.PrecompiledPackageModules.empty() || Program.PackageSourceModules.empty())
			{
				return {};
			}
			std::unordered_map<std::string, std::unordered_set<std::string>> Definitions;
			std::unordered_map<std::string, std::unordered_set<std::string>> References;
			std::unordered_map<std::string, std::unordered_set<std::string>> Dependencies;
			std::unordered_map<std::string, std::unordered_set<std::string>> FunctionDefinitions;
			std::unordered_set<std::string> Retained{Program.EntryModulePath};
			std::unordered_map<std::string, const FPackageSourceModule*> Sources;
			std::vector<const FVarDeclStmt*> Globals;
			std::unordered_set<std::string> Candidates;
			std::vector<std::string> CoreModules;
			for (const auto& Module : Program.PackageSourceModules)
			{
				Sources.emplace(Module.ModulePath, &Module);
				if (PathUtil::FromUtf8(Module.ModulePath).filename() == "core.vs")
				{
					Candidates.insert(Module.ModulePath);
					CoreModules.push_back(Module.ModulePath);
				}
			}
			if (Candidates.empty()) return {};
			for (std::size_t Index = 0; Index < CoreModules.size(); ++Index)
			{
				const auto Found = Sources.find(CoreModules[Index]);
				if (Found == Sources.end()) return {};
				for (const auto& Import : Found->second->Imports)
				{
					if (Candidates.insert(Import.ResolvedPath).second)
					{
						CoreModules.push_back(Import.ResolvedPath);
					}
				}
			}
			for (const auto& Module : Program.PackageSourceModules)
			{
				if (!Candidates.count(Module.ModulePath))
				{
					Retained.insert(Module.ModulePath);
				}
			}

			// Source type tokens use public std aliases, while AST declarations carry
			// their canonical runtime names. Both spellings must retain the module.
			std::unordered_map<std::string, std::unordered_set<std::string>> StandardSpellings;
			const auto IndexStandardNames = [&](const StandardLibrary::FNameAlias* Aliases, std::size_t Count)
			{
				for (std::size_t Index = 0; Index < Count; ++Index)
				{
					const auto& Alias = Aliases[Index];
					const auto Dot = Alias.QualifiedName.rfind('.');
					StandardSpellings[std::string(Alias.CanonicalName)].insert(
					    std::string(Alias.QualifiedName.substr(Dot == std::string_view::npos ? 0 : Dot + 1)));
				}
			};
			std::size_t AliasCount = 0;
			const auto* TypeAliases = StandardLibrary::GetTypeAliases(AliasCount);
			IndexStandardNames(TypeAliases, AliasCount);

			const auto AddDefinition = [&](const std::string& Name, const std::string& Module)
			{
				Definitions[Name].insert(Module);
				const auto Dot = Name.rfind('.');
				Definitions[Name.substr(Dot == std::string::npos ? 0 : Dot + 1)].insert(Module);
				if (const auto Found = StandardSpellings.find(Name); Found != StandardSpellings.end())
				{
					for (const auto& Spelling : Found->second)
					{
						Definitions[Spelling].insert(Module);
					}
				}
			};
			for (const auto& Function : Program.Functions)
			{
				FunctionDefinitions[Function.Name].insert(Function.ModulePath);
				const auto Dot = Function.Name.rfind('.');
				FunctionDefinitions[Function.Name.substr(Dot == std::string::npos ? 0 : Dot + 1)]
				    .insert(Function.ModulePath);
			}
			for (const auto& Alias : Program.TypeAliases)
			{
				AddDefinition(Alias.Name, Alias.ModulePath);
			}
			for (const auto& Enum : Program.Enums)
			{
				AddDefinition(Enum.Name, Enum.ModulePath);
				for (const auto& Member : Enum.Members)
				{
					AddDefinition(Member.Name, Enum.ModulePath);
				}
			}
			const auto AddTypes = [&](const auto& Types)
			{
				for (const auto& Type : Types)
				{
					AddDefinition(Type.Name, Type.ModulePath);
					for (const auto& Field : Type.Fields)
					{
						if (Field.bIsStatic && Field.DefaultValue)
						{
							Retained.insert(Type.ModulePath);
						}
					}
				}
			};
			AddTypes(Program.Classes);
			AddTypes(Program.Structs);
			for (const auto& Interface : Program.Interfaces)
			{
				AddDefinition(Interface.Name, Interface.ModulePath);
			}
			for (const auto& Statement : Program.TopLevelStatements)
			{
				if (Statement)
				{
					Retained.insert(std::string(Statement->Location.FileLabel));
					if (Statement->Kind == EStmtKind::VarDecl)
					{
						Globals.push_back(&static_cast<const FVarDeclStmt&>(*Statement));
					}
					else if (Statement->Kind == EStmtKind::VarDeclGroup)
					{
						for (const auto& Global : static_cast<const FVarDeclGroupStmt&>(*Statement).Declarations)
						{
							if (Global)
							{
								Globals.push_back(Global.get());
							}
						}
					}
				}
			}
			const auto VisibleNames = [&](std::unordered_set<std::string> Names, const std::string& Module)
			{
				for (const auto* Global : Globals)
				{
					if (ModuleVisibility::CanAccessSymbol(Program, Global->ModulePath, Global->bExported, Module))
					{
						Names.erase(Global->Name);
					}
				}
				return Names;
			};
			const auto AddCodeDependencies = [&](const std::vector<std::uint8_t>& Code,
			                                     const std::string& OwnerModule)
			{
				for (std::size_t Offset = 0; Offset < Code.size();)
				{
					const auto Opcode = static_cast<EOpcode>(Code[Offset]);
					const auto Size = Bytecode::InstructionSize(Opcode);
					if (Size > Code.size() - Offset)
					{
						return false;
					}
					if (Opcode == EOpcode::Call || Opcode == EOpcode::CallBoundMethod ||
					    Opcode == EOpcode::MakeClosure)
					{
						const auto Index = Bytecode::ReadU16LE(Code.data() + Offset + 1);
						if (Index >= CheckedModule.Functions.size())
						{
							return false;
						}
						Dependencies[OwnerModule].insert(CheckedModule.Functions[Index].ModulePath);
					}
					Offset += Size;
				}
				return true;
			};
			if (!AddCodeDependencies(CheckedModule.InitCode, Program.EntryModulePath))
			{
				return {};
			}
			for (const auto& Function : CheckedModule.Functions)
			{
				if (!AddCodeDependencies(Function.Code, Function.ModulePath))
				{
					return {};
				}
			}
			std::unordered_map<std::uint16_t, std::string> TypeModules;
			for (const auto& Function : CheckedModule.Functions)
			{
				if (Function.bIsMethod)
				{
					TypeModules.emplace(Function.OwnerTypeIndex, Function.ModulePath);
				}
			}
			for (std::size_t Index = 0; Index < CheckedModule.Types.size(); ++Index)
			{
				for (const auto& Field : CheckedModule.Types[Index].Fields)
				{
					if (Field.InitCode.empty())
					{
						continue;
					}
					const auto Owner = TypeModules.find(static_cast<std::uint16_t>(Index));
					if (Owner == TypeModules.end() || !AddCodeDependencies(Field.InitCode, Owner->second))
					{
						return {};
					}
				}
			}

			// Open generic bodies have no bytecode until instantiated, but they are
			// emitted as C# declarations. Visit their free-symbol expressions too;
			// the existing scoped walker excludes locals and instance member names.
			std::unordered_set<std::string> FunctionNames;
			for (const auto& [Name, Modules] : FunctionDefinitions)
			{
				FunctionNames.insert(Name);
			}
			FCSharpEmitter ReferenceCollector;
			const auto AddExpressionDependencies = [&](const FExpr& Expression,
			                                           const std::string& OwnerModule, const std::unordered_set<std::string>& Names)
			{
				std::unordered_set<std::string> Used;
				ReferenceCollector.CollectReferencedLocals(Expression, Names, Used);
				for (const auto& Name : Used)
				{
					for (const auto& Module : FunctionDefinitions[Name])
					{
						Dependencies[OwnerModule].insert(Module);
					}
				}
			};
			const auto AddBodyDependencies = [&](const auto& Decl, const std::string& OwnerModule,
			                                     std::unordered_set<std::string> Names)
			{
				std::unordered_set<std::string> Used;
				for (const auto& Parameter : Decl.Parameters)
				{
					if (Parameter.DefaultValue)
					{
						ReferenceCollector.CollectReferencedLocals(*Parameter.DefaultValue, Names, Used);
					}
					Names.erase(Parameter.Name);
				}
				if (Decl.Body)
				{
					ReferenceCollector.CollectReferencedLocals(*Decl.Body, Names, Used);
				}
				for (const auto& Name : Used)
				{
					for (const auto& Module : FunctionDefinitions[Name])
					{
						Dependencies[OwnerModule].insert(Module);
					}
				}
			};
			for (const auto& Function : Program.Functions)
			{
				if (!Function.TypeParams.empty())
				{
					AddBodyDependencies(Function, Function.ModulePath, VisibleNames(FunctionNames, Function.ModulePath));
				}
			}
			const auto AddGenericTypeDependencies = [&](const auto& Types)
			{
				for (const auto& Type : Types)
				{
					if (Type.TypeParams.empty())
					{
						continue;
					}
					auto Names = VisibleNames(FunctionNames, Type.ModulePath);
					for (const auto& Field : Type.Fields)
					{
						Names.erase(Field.Name);
					}
					for (const auto& Method : Type.Methods)
					{
						Names.erase(Method.Name);
					}
					for (const auto& Field : Type.Fields)
					{
						if (Field.DefaultValue)
						{
							AddExpressionDependencies(*Field.DefaultValue, Type.ModulePath, Names);
						}
					}
					for (const auto& Method : Type.Methods)
					{
						AddBodyDependencies(Method, Type.ModulePath, Names);
					}
					for (const auto& Constructor : Type.Constructors)
					{
						AddBodyDependencies(Constructor, Type.ModulePath, Names);
						auto ConstructorNames = Names;
						for (const auto& Parameter : Constructor.Parameters)
						{
							ConstructorNames.erase(Parameter.Name);
						}
						const auto AddInitializerDependencies = [&](const auto& Initializers)
						{
							for (const auto& Initializer : Initializers)
							{
								for (const auto& Argument : Initializer.Args)
								{
									if (Argument)
									{
										AddExpressionDependencies(*Argument, Type.ModulePath, ConstructorNames);
									}
								}
							}
						};
						AddInitializerDependencies(Constructor.BaseInits);
						AddInitializerDependencies(Constructor.FieldInits);
					}
				}
			};
			AddGenericTypeDependencies(Program.Classes);
			AddGenericTypeDependencies(Program.Structs);
			std::unordered_set<std::string> TypeNames;
			for (const auto& [Name, Modules] : Definitions)
			{
				TypeNames.insert(Name);
			}
			std::unordered_map<std::string, std::unordered_set<std::string>> TypeReferences;
			const auto AddTypeExpression = [&](const FExpr& Expression, const std::string& Module,
			                                   const std::unordered_set<std::string>& Names)
			{
				ReferenceCollector.CollectReferencedLocals(Expression, Names, References[Module], &TypeReferences[Module]);
			};
			const auto AddTypedBody = [&](const auto& Decl, const std::string& Module,
			                              std::unordered_set<std::string> Names)
			{
				for (const auto& Parameter : Decl.Parameters)
				{
					TypeReferences[Module].insert(Parameter.TypeName);
					if (Parameter.DefaultValue)
					{
						AddTypeExpression(*Parameter.DefaultValue, Module, Names);
					}
					Names.erase(Parameter.Name);
				}
				if (Decl.Body)
				{
					ReferenceCollector.CollectReferencedLocals(*Decl.Body, Names, References[Module], &TypeReferences[Module]);
				}
			};
			for (const auto& Function : Program.Functions)
			{
				TypeReferences[Function.ModulePath].insert(Function.ReturnType);
				AddTypedBody(Function, Function.ModulePath, VisibleNames(TypeNames, Function.ModulePath));
			}
			for (const auto& Alias : Program.TypeAliases)
			{
				TypeReferences[Alias.ModulePath].insert(Alias.TypeName);
			}
			const auto AddTypeDeclarations = [&](const auto& Types)
			{
				for (const auto& Type : Types)
				{
					auto Names = VisibleNames(TypeNames, Type.ModulePath);
					auto& Annotations = TypeReferences[Type.ModulePath];
					for (const auto& Field : Type.Fields)
					{
						Names.erase(Field.Name);
					}
					for (const auto& Method : Type.Methods)
					{
						Names.erase(Method.Name);
					}
					for (const auto& Field : Type.Fields)
					{
						Annotations.insert(Field.TypeName);
						if (Field.DefaultValue)
						{
							AddTypeExpression(*Field.DefaultValue, Type.ModulePath, Names);
						}
					}
					for (const auto& Method : Type.Methods)
					{
						Annotations.insert(Method.ReturnType);
						AddTypedBody(Method, Type.ModulePath, Names);
					}
					for (const auto& Default : Type.TypeParamDefaults)
					{
						Annotations.insert(Default);
					}
					for (const auto& Bound : Type.Bounds)
					{
						Annotations.insert(Bound.InterfaceTypeName);
					}
					if constexpr (std::is_same_v<std::decay_t<decltype(Type)>, FClassDecl>)
					{
						for (const auto& Base : Type.BaseTypeNames)
						{
							Annotations.insert(Base);
						}
						if (Type.ClassDefaults)
						{
							ReferenceCollector.CollectReferencedLocals(*Type.ClassDefaults, Names,
							    References[Type.ModulePath], &Annotations);
						}
					}
					else
					{
						Annotations.insert(Type.BaseTypeName);
					}
					for (const auto& Interface : Type.InterfaceTypeNames)
					{
						Annotations.insert(Interface);
					}
					for (const auto& Constructor : Type.Constructors)
					{
						AddTypedBody(Constructor, Type.ModulePath, Names);
						auto ConstructorNames = Names;
						for (const auto& Parameter : Constructor.Parameters)
						{
							ConstructorNames.erase(Parameter.Name);
						}
						const auto AddInitializers = [&](const auto& Initializers)
						{
							for (const auto& Initializer : Initializers)
							{
								for (const auto& Argument : Initializer.Args)
								{
									if (Argument)
									{
										AddTypeExpression(*Argument, Type.ModulePath, ConstructorNames);
									}
								}
							}
						};
						AddInitializers(Constructor.BaseInits);
						AddInitializers(Constructor.FieldInits);
					}
					if (Type.Destructor && Type.Destructor->Body)
					{
						ReferenceCollector.CollectReferencedLocals(*Type.Destructor->Body, Names,
						    References[Type.ModulePath], &Annotations);
					}
				}
			};
			AddTypeDeclarations(Program.Classes);
			AddTypeDeclarations(Program.Structs);
			for (const auto& Statement : Program.TopLevelStatements)
			{
				if (Statement)
				{
					const auto Module = Statement->ModulePath.empty()
					    ? std::string(Statement->Location.FileLabel)
					    : Statement->ModulePath;
					ReferenceCollector.CollectReferencedLocals(*Statement, VisibleNames(TypeNames, Module),
					    References[Module], &TypeReferences[Module]);
				}
			}
			for (const auto& [Module, Types] : TypeReferences)
			{
				for (const auto& Type : Types)
				{
					VeroScriptLexer Lexer(Type, Module);
					for (const auto& Token : Lexer.Tokenize())
					{
						if (Token.Kind == ETokenKind::Identifier || Token.Kind == ETokenKind::Keyword)
						{
							References[Module].insert(std::string(Token.Lexeme));
						}
					}
				}
			}
			for (const auto& Module : Program.PackageSourceModules)
			{
				if (Module.bFromPackage || Module.bDeclarationOnly)
				{
					return {};
				}
				References.try_emplace(Module.ModulePath);
			}
			for (const auto& [Name, Modules] : Definitions)
			{
				for (const auto& Module : Modules)
				{
					if (!References.count(Module))
					{
						Retained.insert(Module);
					}
				}
			}
			std::vector<std::string> Pending(Retained.begin(), Retained.end());
			for (std::size_t Index = 0; Index < Pending.size(); ++Index)
			{
				for (const auto& Module : Dependencies[Pending[Index]])
				{
					if (Retained.insert(Module).second)
					{
						Pending.push_back(Module);
					}
				}
				for (const auto& Name : References[Pending[Index]])
				{
					const auto Found = Definitions.find(Name);
					if (Found == Definitions.end())
					{
						continue;
					}
					for (const auto& Module : Found->second)
					{
						if (Retained.insert(Module).second)
						{
							Pending.push_back(Module);
						}
					}
				}
			}
			for (const auto& Module : Retained)
			{
				Candidates.erase(Module);
			}
			return Candidates;
		}

		std::unique_ptr<FProgram> LoadCSharpProgram(
		    const std::string_view Source,
		    const std::string_view SourceLabel,
		    std::string& OutError,
		    const FCodegenOptions& Options,
		    const bool bLoadEntryFile = false,
		    std::vector<std::string>* OutInputFiles = nullptr)
		{
			if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
			{
				auto Effective = Options;
				if (!ApplyCodegenModuleEnvironment(Effective, OutError)) return {};
				return LoadCSharpProgram(Source, SourceLabel, OutError, Effective, bLoadEntryFile, OutInputFiles);
			}
			CompileInputs::FTrackingScope Tracking(OutInputFiles != nullptr);
			const std::string OwnedSource(Source);
			const std::string Label(SourceLabel.empty() && !bLoadEntryFile ? "csharp_aot.vs" : std::string(SourceLabel));
			VeroScriptModuleLoader Loader(Label, Options.CompileProcessing.ModuleEnvironment);
			Loader.SetCompileProcessing(Options.CompileProcessing);
			Loader.SetScriptCompileExtensions(Options.ScriptCompileExtensions);
			for (const auto& Overlay : Options.SourceOverlays)
			{
				Loader.SetSourceOverlay(Overlay.Path, Overlay.Source);
			}

			for (const auto& Path : Options.StdlibSearchPaths)
			{
				Loader.AddStdlibSearchRoot(Path);
			}

			for (const std::string& Path : Options.ImportPaths)
			{
				Loader.AddImportPath(Path);
			}
			for (const std::string& Path : Options.ImplicitImportPaths)
			{
				Loader.AddImplicitImportPath(Path);
			}
			Loader.SetAllowCircularImports(Options.bAllowCircularImports);
			Loader.SetAllowProjectWideAccess(Options.bAllowProjectWideAccess);
			Loader.SetDefines(Options.Defines);
			Loader.SetPredefinedMacros(Options.PredefinedMacros);
			if (Options.Bindings)
			{
				std::unordered_set<std::string> HostTypeNames;
				for (const FHostTypeDesc& Type : Options.Bindings->GetTypes())
				{
					HostTypeNames.insert(Type.Name);
				}
				for (const FHostTypeAliasDesc& Alias : Options.Bindings->GetTypeAliases())
				{
					HostTypeNames.insert(Alias.Name);
				}
				for (const FGenericHostTypeTemplateDesc& Template :
				    Options.Bindings->GetGenericTypeTemplates())
				{
					HostTypeNames.insert(Template.Name);
				}
				Loader.SetHostTypeNames(std::move(HostTypeNames));
			}
			if (!bLoadEntryFile)
			{
				Loader.SetSourceOverlay(Label, OwnedSource);
			}

			std::unique_ptr<FProgram> Program =
			    bLoadEntryFile ? Loader.LoadMainModule() : Loader.LoadSourceModule(OwnedSource, Label);
			if (!Program || Loader.HasError())
			{
				OutError = Loader.HasError()
				    ? Loader.GetError().Message
				    : CSharpDiagnostic("module load failed");
				return nullptr;
			}
			auto Prepared = PrepareCodegenProgram(std::move(Program), Options.AnnotationProcessing, Options.Bindings, OutError);
			if (Prepared && OutInputFiles)
			{
				const auto& Stamps = Loader.GetLoadedFileStamps();
				OutInputFiles->reserve(OutInputFiles->size() + Stamps.size());
				for (const auto& Stamp : Stamps)
				{
					OutInputFiles->push_back(Stamp.Path);
				}
				// Declaration preparation can read additional inputs through compiler extensions.
				if (auto Snapshot = Tracking.Finish(true, 0))
				{
					for (auto& File : Snapshot->Files)
					{
						OutInputFiles->push_back(std::move(File.PhysicalPath));
					}
				}
			}
			return Prepared;
		}

		bool EmitCSharpFromSourceInternal(
		    const std::string_view Source,
		    const std::string_view SourceLabel,
		    std::string& OutCSharp,
		    std::string& OutError,
		    const FCodegenOptions& Options,
		    std::vector<std::string>* OutInputFiles = nullptr)
		{
			OutCSharp.clear();
			OutError.clear();
			const std::unique_ptr<FProgram> Program =
			    LoadCSharpProgram(Source, SourceLabel, OutError, Options, false, OutInputFiles);
			if (!Program)
			{
				return false;
			}
			return EmitCSharpFromProgramInternal(*Program, OutCSharp, OutError, Options.Bindings);
		}

		bool ReadTextFile(const std::string& Path, std::string& OutText)
		{
			std::ifstream Input(PathUtil::FromUtf8(Path), std::ios::in | std::ios::binary);
			if (!Input)
			{
				return false;
			}
			std::ostringstream Buffer;
			Buffer << Input.rdbuf();
			OutText = Buffer.str();
			return static_cast<bool>(Input) || Input.eof();
		}

		bool WriteTextFileAtomically(
		    const std::string& Path,
		    const std::string& Text,
		    std::string& OutError)
		{
			const std::filesystem::path FinalPath = PathUtil::FromUtf8(Path);
			std::error_code FileError;
			if (!FinalPath.parent_path().empty())
			{
				std::filesystem::create_directories(FinalPath.parent_path(), FileError);
				if (FileError)
				{
					OutError = CSharpDiagnostic("cannot create output directory: " + PathUtil::ToUtf8(FinalPath.parent_path()) + ": " + FileError.message());
					return false;
				}
			}
			const std::filesystem::path TemporaryPath =
			    PathUtil::MakeTemporarySiblingPath(FinalPath);
			std::ofstream Output(TemporaryPath,
			    std::ios::out | std::ios::binary | std::ios::trunc);
			if (!Output)
			{
				OutError = CSharpDiagnostic("cannot write output: " + Path);
				return false;
			}
			Output.write(Text.data(), static_cast<std::streamsize>(Text.size()));
			Output.close();
			if (!Output)
			{
				std::filesystem::remove(TemporaryPath, FileError);
				OutError = CSharpDiagnostic("failed while writing output: " + Path);
				return false;
			}
			if (!PathUtil::ReplaceFileAtomically(TemporaryPath, FinalPath, FileError))
			{
				const std::string ReplaceError = FileError.message();
				std::error_code CleanupError;
				std::filesystem::remove(TemporaryPath, CleanupError);
				OutError = CSharpDiagnostic("cannot replace output: " + Path + ": " + ReplaceError);
				return false;
			}
			return true;
		}
