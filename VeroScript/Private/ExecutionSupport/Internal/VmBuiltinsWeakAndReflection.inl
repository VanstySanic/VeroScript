// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			case EBuiltinId::WeakCreate:
				{
					{
						FWeakTarget Target;
						if (const auto* Script = std::get_if<FObjectHandle>(&Arguments[0]))
						{
							if (*Script && (*Script)->Kind != EScriptObjectKind::Class)
							{
								ReportError("__weak_create requires a class reference");
								return false;
							}
							Target.Script = *Script;
						}
						else if (const auto* Host =
						             std::get_if<FHostObjectHandle>(&Arguments[0]))
						{
							Target.Host = *Host;
							Target.bHost = true;
						}
						else
						{
							ReportError("__weak_create requires a class reference");
							return false;
						}
						const auto SameTarget = [&Target](const FWeakTarget& Candidate)
						{
							if (Candidate.bHost != Target.bHost)
							{
								return false;
							}
							if (Target.bHost)
							{
								const FHostObjectHandle Left = Candidate.Host.lock();
								const FHostObjectHandle Right = Target.Host.lock();
								return Left && Right && Left == Right;
							}
							const FObjectHandle Left = Candidate.Script.lock();
							const FObjectHandle Right = Target.Script.lock();
							return Left && Right && Left == Right;
						};
						const auto Expired = [](const FWeakTarget& Candidate)
						{
							if (Candidate.bHost) return Candidate.Host.expired();
							const auto Object = Candidate.Script.lock();
							return !Object || Object->bDestroying || Object->bDestroyed;
						};
						std::size_t SlotIndex = WeakTargets.size();
						for (std::size_t Index = 0; Index < WeakTargets.size(); ++Index)
						{
							if (SameTarget(WeakTargets[Index]))
							{
								SlotIndex = Index;
								break;
							}
							if (SlotIndex == WeakTargets.size() && Expired(WeakTargets[Index]))
							{
								SlotIndex = Index;
							}
						}
						if (SlotIndex == WeakTargets.size() && WeakTargets.size() >= static_cast<std::size_t>((std::numeric_limits<std::uint32_t>::max)()))
						{
							ReportError("weak reference table is full");
							return false;
						}
						if (SlotIndex == WeakTargets.size())
						{
							WeakTargets.push_back(std::move(Target));
						}
						else if (!SameTarget(WeakTargets[SlotIndex]))
						{
							std::uint32_t NextGeneration =
							    WeakTargets[SlotIndex].Generation + 1u;
							if (NextGeneration == 0u || NextGeneration > 0x7fffffffu)
							{
								NextGeneration = 1u;
							}
							Target.Generation = NextGeneration;
							WeakTargets[SlotIndex] = std::move(Target);
						}
						const std::uint64_t Encoded =
						    (static_cast<std::uint64_t>(WeakTargets[SlotIndex].Generation) << 32u) | static_cast<std::uint64_t>(SlotIndex);
						Push(static_cast<std::int64_t>(Encoded));
					}
					return true;
				}
			case EBuiltinId::WeakLock:
				{
					{
						const auto* Id = std::get_if<std::int64_t>(&Arguments[0]);
						const std::uint64_t Encoded =
						    Id && *Id >= 0 ? static_cast<std::uint64_t>(*Id) : 0u;
						const std::size_t Index =
						    static_cast<std::size_t>(Encoded & 0xffffffffu);
						const std::uint32_t Generation =
						    static_cast<std::uint32_t>(Encoded >> 32u);
						if (!Id || *Id < 0 || Index >= WeakTargets.size() || Generation == 0u || WeakTargets[Index].Generation != Generation)
						{
							Push(FObjectHandle{});
							return true;
						}
						const FWeakTarget& Target = WeakTargets[Index];
						if (Target.bHost)
						{
							const FHostObjectHandle Locked = Target.Host.lock();
							Push(Locked ? FValue(Locked) : FValue(FHostObjectHandle{}));
						}
						else
						{
							FObjectHandle Locked = Target.Script.lock();
							if (Locked && (Locked->bDestroying || Locked->bDestroyed))
							{
								Locked.reset();
							}
							Push(Locked ? FValue(Locked) : FValue(FObjectHandle{}));
						}
					}
					return true;
				}
			case EBuiltinId::WeakExpired:
				{
					{
						const auto* Id = std::get_if<std::int64_t>(&Arguments[0]);
						const std::uint64_t Encoded =
						    Id && *Id >= 0 ? static_cast<std::uint64_t>(*Id) : 0u;
						const std::size_t Index =
						    static_cast<std::size_t>(Encoded & 0xffffffffu);
						const std::uint32_t Generation =
						    static_cast<std::uint32_t>(Encoded >> 32u);
						bool bExpired = !Id || *Id < 0 || Index >= WeakTargets.size() || Generation == 0u || WeakTargets[Index].Generation != Generation;
						if (!bExpired)
						{
							const FWeakTarget& Target = WeakTargets[Index];
							const auto Object = Target.Script.lock();
							bExpired = Target.bHost ? Target.Host.expired()
							    : !Object || Object->bDestroying || Object->bDestroyed;
						}
						Push(bExpired);
					}
					return true;
				}
			case EBuiltinId::WeakReset:
				{
					{
						const auto* Id = std::get_if<std::int64_t>(&Arguments[0]);
						const std::uint64_t Encoded =
						    Id && *Id >= 0 ? static_cast<std::uint64_t>(*Id) : 0u;
						const std::size_t Index =
						    static_cast<std::size_t>(Encoded & 0xffffffffu);
						const std::uint32_t Generation =
						    static_cast<std::uint32_t>(Encoded >> 32u);
						if (Id && *Id >= 0 && Index < WeakTargets.size() && Generation != 0u && WeakTargets[Index].Generation == Generation)
						{
							WeakTargets[Index].Script.reset();
							WeakTargets[Index].Host.reset();
						}
					}
					return true;
				}
			case EBuiltinId::ReflectionBind:
				{
					const auto* Handle = std::get_if<FObjectHandle>(&Arguments[0]);
					if (!ActiveModule || !Handle || !*Handle || (*Handle)->ProgramOwner != ProgramOwner)
					{
						ReportError("invalid reflection descriptor");
						return false;
					}
					FScriptObject& Descriptor = **Handle;
					BindSourceMetadataDescriptor(Descriptor);
					auto Data = Descriptor.GetDescriptorData();
					const auto Publish = [&]()
					{
						Descriptor.DescriptorData = std::make_shared<const FScriptObjectDescriptorData>(std::move(Data));
						return true;
					};
					Data.ReflectionOwnerType.clear();
					Data.ReflectionDeclaringType.clear();
					Data.ReflectionMemberName.clear();
					Data.ReflectionSignature.clear();
					Data.bReflectionMethod = false;
					Data.bReflectionStatic = false;
					const std::string_view DescriptorBase = std::string_view(
					    Descriptor.GetTypeName())
					                                            .substr(
					                                                0, FindGenericTypeMarker(Descriptor.GetTypeName()));
					const bool bMethod = ModuleMeta::TypeSimpleName(DescriptorBase) == "method_info";
					const bool bField = ModuleMeta::TypeSimpleName(DescriptorBase) == "field_info";
					std::string TypeArgument;
					if (ModuleMeta::TypeSimpleName(DescriptorBase) == "type" && DecodeReflectionDescriptorType(Descriptor.GetTypeName(), "type", TypeArgument))
					{
						Data.ReflectionOwnerType = TypeArgument;
						if (ArgumentCount == 2)
						{
							const auto* Grants = std::get_if<std::string>(&Arguments[1]);
							if (!Grants)
							{
								ReportError("invalid reflection scope binding");
								return false;
							}
							Data.ReflectionSignature = *Grants;
							Data.ReflectionMemberName = "$scope-bound";
						}
						return Publish();
					}
					if ((!bMethod && !bField) || !DecodeReflectionDescriptorType(Descriptor.GetTypeName(), bMethod ? "method_info" : "field_info", TypeArgument))
					{
						return Publish();
					}
					std::uint16_t OwnerField = 0;
					std::uint16_t IndexField = 0;
					if (!ModuleMeta::FindFieldIndex(
					        *ActiveModule, Descriptor.GetTypeName(), "owner_name", OwnerField) ||
					    !ModuleMeta::FindFieldIndex(
					        *ActiveModule, Descriptor.GetTypeName(), "index", IndexField) ||
					    OwnerField >= Descriptor.Fields.size() || IndexField >= Descriptor.Fields.size())
					{
						return Publish();
					}
					const auto* Owner = std::get_if<std::string>(&Descriptor.Fields[OwnerField]);
					const auto* Index = std::get_if<std::int32_t>(&Descriptor.Fields[IndexField]);
					if (!Owner || !Index || *Index < 0)
					{
						return Publish();
					}
					std::uint16_t TypeIndex = static_cast<std::uint16_t>(-1);
					std::uint16_t InterfaceIndex = static_cast<std::uint16_t>(-1);
					bool bAmbiguous = false;
					const bool bOwnerIsType = ModuleMeta::FindTypeIndex(
					    *ActiveModule, *Owner, TypeIndex, &bAmbiguous);
					bool bInterfaceAmbiguous = false;
					const bool bOwnerIsInterface = !bOwnerIsType && !bAmbiguous && ModuleMeta::FindInterfaceIndex(*ActiveModule, *Owner, InterfaceIndex, &bInterfaceAmbiguous);
					if (bAmbiguous || bInterfaceAmbiguous || (!bOwnerIsType && !bOwnerIsInterface) || (bOwnerIsType && (TypeIndex >= ActiveModule->Types.size() || ActiveModule->Types[TypeIndex].Name != TypeArgument)) || (bOwnerIsInterface && (InterfaceIndex >= ActiveModule->Interfaces.size() || ActiveModule->Interfaces[InterfaceIndex].Name != TypeArgument)))
					{
						return Publish();
					}
					const std::string CanonicalOwner = bOwnerIsType
					    ? ActiveModule->Types[TypeIndex].Name
					    : ActiveModule->Interfaces[InterfaceIndex].Name;
					if (bField)
					{
						if (!bOwnerIsType)
						{
							return Publish();
						}
						std::vector<FLoadedFieldInfo> Fields;
						if (!ModuleMeta::EnumerateFields(
						        *ActiveModule, CanonicalOwner, Fields, false) ||
						    static_cast<std::size_t>(*Index) >= Fields.size() || Fields[*Index].bIsStatic)
						{
							return Publish();
						}
						const FLoadedFieldInfo& Field = Fields[*Index];
						std::uint16_t DeclaringTypeIndex = 0;
						if (!FindDeclaringFieldType(*ActiveModule, TypeIndex,
						        Field.FieldIndex, DeclaringTypeIndex))
						{
							return Publish();
						}
						Data.ReflectionOwnerType = CanonicalOwner;
						Data.ReflectionDeclaringType =
						    ActiveModule->Types[DeclaringTypeIndex].Name;
						Data.ReflectionMemberName = Field.Name;
						Data.ReflectionSignature = Field.RuntimeTypeName;
						return Publish();
					}
					std::vector<FInstanceMethodInfo> Methods;
					std::vector<FStaticMethodInfo> StaticMethods;
					(void)ModuleMeta::EnumerateInstanceMethods(
					    *ActiveModule, CanonicalOwner, Methods, true, true, true);
					(void)ModuleMeta::EnumerateStaticMethods(
					    *ActiveModule, CanonicalOwner, StaticMethods);
					std::uint16_t FunctionIndex = static_cast<std::uint16_t>(-1);
					if (static_cast<std::size_t>(*Index) < Methods.size())
					{
						FunctionIndex = Methods[*Index].FunctionIndex;
					}
					else if (static_cast<std::size_t>(*Index) - Methods.size() < StaticMethods.size())
					{
						FunctionIndex = StaticMethods[*Index - Methods.size()].FunctionIndex;
					}
					if (FunctionIndex < ActiveModule->Functions.size())
					{
						const FBytecodeFunction& Function = ActiveModule->Functions[FunctionIndex];
						Data.ReflectionOwnerType = CanonicalOwner;
						Data.ReflectionMemberName = Function.Name;
						Data.ReflectionSignature = Function.ClosureTypeName;
						Data.bReflectionMethod = true;
						Data.bReflectionStatic = Function.bIsStaticMethod;
					}
					return Publish();
				}
			// These operations share descriptor validation and select behavior by Builtin.
			case EBuiltinId::ReflectionGet:
				{
					[[fallthrough]];
				}
			case EBuiltinId::ReflectionSet:
				{
					[[fallthrough]];
				}
			case EBuiltinId::ReflectionInvoke:
				{
					[[fallthrough]];
				}
			case EBuiltinId::ReflectionInvokeStatic:
				{
					const bool bGet = Builtin == EBuiltinId::ReflectionGet;
					const bool bSet = Builtin == EBuiltinId::ReflectionSet;
					const bool bStatic = Builtin == EBuiltinId::ReflectionInvokeStatic;
					const bool bMethod = !bGet && !bSet;
					const auto* DescriptorHandle = std::get_if<FObjectHandle>(&Arguments[0]);
					if (!ActiveModule || !DescriptorHandle || !*DescriptorHandle || (*DescriptorHandle)->ProgramOwner != ProgramOwner)
					{
						ReportError("invalid or foreign reflection descriptor");
						return false;
					}
					const FScriptObject& Descriptor = **DescriptorHandle;
					std::string TypeArgument;
					if (!DecodeReflectionDescriptorType(
					        Descriptor.GetTypeName(), bMethod ? "method_info" : "field_info",
					        TypeArgument) ||
					    Descriptor.GetDescriptorData().ReflectionOwnerType.empty() || Descriptor.GetDescriptorData().ReflectionOwnerType != TypeArgument || (!bMethod && Descriptor.GetDescriptorData().ReflectionDeclaringType.empty()) || Descriptor.GetDescriptorData().bReflectionMethod != bMethod || (bMethod && Descriptor.GetDescriptorData().bReflectionStatic != bStatic))
					{
						ReportError("reflection descriptor has no valid executable binding");
						return false;
					}
					std::uint16_t OwnerTypeIndex = static_cast<std::uint16_t>(-1);
					std::uint16_t OwnerInterfaceIndex = static_cast<std::uint16_t>(-1);
					bool bOwnerAmbiguous = false;
					const bool bOwnerIsType = ModuleMeta::FindTypeIndex(
					    *ActiveModule, Descriptor.GetDescriptorData().ReflectionOwnerType,
					    OwnerTypeIndex, &bOwnerAmbiguous);
					bool bInterfaceAmbiguous = false;
					const bool bOwnerIsInterface = !bOwnerIsType && !bOwnerAmbiguous && ModuleMeta::FindInterfaceIndex(*ActiveModule, Descriptor.GetDescriptorData().ReflectionOwnerType, OwnerInterfaceIndex, &bInterfaceAmbiguous);
					if (bOwnerAmbiguous || bInterfaceAmbiguous || (!bOwnerIsType && !bOwnerIsInterface) || (bOwnerIsType && OwnerTypeIndex >= ActiveModule->Types.size()) || (bOwnerIsInterface && OwnerInterfaceIndex >= ActiveModule->Interfaces.size()) || (!bMethod && !bOwnerIsType))
					{
						ReportError("reflected owner type is unavailable");
						return false;
					}
					const std::size_t TypeArgumentSlot = bStatic ? 1u : 2u;
					const auto* ExplicitType =
					    std::get_if<std::string>(&Arguments[TypeArgumentSlot]);
					if (!ExplicitType || ExplicitType->empty())
					{
						ReportError("invalid executable reflection type argument");
						return false;
					}
					std::vector<std::string> CallParamTypes;
					std::string CallReturnType;
					if (bMethod && (ExplicitType->rfind(Runtime::ReflectionCallSignaturePrefix, 0) != 0 || !Runtime::ParseFunctionType(std::string_view(*ExplicitType).substr(Runtime::ReflectionCallSignaturePrefix.size()), CallParamTypes, CallReturnType) || std::string_view(*ExplicitType).substr(Runtime::ReflectionCallSignaturePrefix.size()) != Runtime::MakeFunctionTypeName(CallParamTypes, CallReturnType)))
					{
						ReportError("invalid reflected call signature");
						return false;
					}
					FObjectHandle Receiver;
					std::uint16_t ReceiverTypeIndex = 0;
					if (!bStatic)
					{
						FValue* const ReceiverStorage = ResolveRefStorage(Arguments[1]);
						const auto* ReceiverHandle = ReceiverStorage
						    ? std::get_if<FObjectHandle>(ReceiverStorage)
						    : nullptr;
						if (!ReceiverHandle || !*ReceiverHandle || (*ReceiverHandle)->ProgramOwner != ProgramOwner || !ModuleMeta::FindTypeIndex(*ActiveModule, (*ReceiverHandle)->GetTypeName(), ReceiverTypeIndex) || ReceiverTypeIndex >= ActiveModule->Types.size() || (*ReceiverHandle)->Fields.size() != ActiveModule->Types[ReceiverTypeIndex].Fields.size())
						{
							ReportError("reflected receiver is null, foreign, or has an invalid layout");
							return false;
						}
						bool bReceiverMatchesOwner = false;
						if (bOwnerIsType)
						{
							std::unordered_set<std::uint16_t> Visited;
							bReceiverMatchesOwner = HasPublicBasePath(
							    *ActiveModule, ReceiverTypeIndex, OwnerTypeIndex, Visited);
						}
						else
						{
							bReceiverMatchesOwner = ModuleMeta::IsObjectTypeAssignableTo(
							    *ActiveModule, (*ReceiverHandle)->GetTypeName(),
							    Descriptor.GetDescriptorData().ReflectionOwnerType);
						}
						if (!bReceiverMatchesOwner)
						{
							ReportError("reflected receiver is not compatible with the owner type");
							return false;
						}
						Receiver = *ReceiverHandle;
					}
					if (!bMethod)
					{
						std::vector<FLoadedFieldInfo> Fields;
						if (!ModuleMeta::EnumerateFields(
						        *ActiveModule, Descriptor.GetDescriptorData().ReflectionOwnerType, Fields, false))
						{
							ReportError("reflected field metadata is unavailable");
							return false;
						}
						const FLoadedFieldInfo* Matched = nullptr;
						for (const FLoadedFieldInfo& Field : Fields)
						{
							if (!Field.bIsStatic && Field.Name == Descriptor.GetDescriptorData().ReflectionMemberName && Field.RuntimeTypeName == Descriptor.GetDescriptorData().ReflectionSignature)
							{
								std::uint16_t DeclaringTypeIndex = 0;
								if (!FindDeclaringFieldType(*ActiveModule, OwnerTypeIndex,
								        Field.FieldIndex, DeclaringTypeIndex) ||
								    ActiveModule->Types[DeclaringTypeIndex].Name != Descriptor.GetDescriptorData().ReflectionDeclaringType)
								{
									continue;
								}
								if (Matched)
								{
									ReportError("reflected field binding is ambiguous");
									return false;
								}
								Matched = &Field;
							}
						}
						std::uint16_t RuntimeFieldIndex = 0;
						if (!Matched || !MapPublicReflectedFieldIndex(*ActiveModule, ReceiverTypeIndex, OwnerTypeIndex, Matched->FieldIndex, RuntimeFieldIndex) || RuntimeFieldIndex >= Receiver->Fields.size() || !VmDetail::RuntimeTypeNamesEqual(*ExplicitType, Matched->RuntimeTypeName) || !IsPublicReflectedField(*ActiveModule, OwnerTypeIndex, Matched->FieldIndex))
						{
							ReportError("reflected field is unavailable, inaccessible, or has a different type");
							return false;
						}
						std::uint16_t FieldInterfaceIndex = static_cast<std::uint16_t>(-1);
						const bool bInterfaceField = ModuleMeta::FindInterfaceIndex(
						    *ActiveModule, Matched->RuntimeTypeName, FieldInterfaceIndex);
						if (bGet)
						{
							FValue Value;
							FValue Snapshot;
							if (!GetField(*Receiver, RuntimeFieldIndex, Value, {})) return false;
							// An interface holds an already-boxed object. Reading that handle
							// must preserve its identity even when the payload is a struct.
							if (bInterfaceField)
							{
								Snapshot = std::move(Value);
							}
							else if (!CopyLanguageValue(Value, Snapshot, {}, false, Matched->RuntimeTypeName))
							{
								return false;
							}
							Push(std::move(Snapshot));
							return !bHasError;
						}
						const auto* bConstReceiver = std::get_if<bool>(&Arguments[3]);
						const FBytecodeFieldDesc& BoundField =
						    ActiveModule->Types[OwnerTypeIndex].Fields[Matched->FieldIndex];
						if (!bConstReceiver || BoundField.bIsConst || (*bConstReceiver && !BoundField.bIsMutable) || !ValueMatchesElementType(Arguments[4], Matched->RuntimeTypeName, {}))
						{
							ReportError("reflected field assignment violates const or type rules");
							return false;
						}
						if (bInterfaceField)
						{
							return SetField(*Receiver, RuntimeFieldIndex, Arguments[4], {});
						}
						FValue Binding = FThisFieldRef{Receiver, RuntimeFieldIndex};
						if (!AssignClonedValue(Binding, Arguments[4], {}))
						{
							return false;
						}
						StampContainerMutationOrigin(Receiver->Fields.at(RuntimeFieldIndex), *Receiver, RuntimeFieldIndex);
						NotifyFieldMutation(*Receiver, RuntimeFieldIndex);
						return !bHasError;
					}
					const auto It = ActiveModule->FunctionIndices.find(
					    Descriptor.GetDescriptorData().ReflectionMemberName);
					if (It == ActiveModule->FunctionIndices.end() || It->second >= ActiveModule->Functions.size())
					{
						ReportError("reflected method no longer exists");
						return false;
					}
					std::uint16_t FunctionIndex = It->second;
					const FBytecodeFunction& Bound = ActiveModule->Functions[FunctionIndex];
					const std::size_t ArgumentStart = bStatic ? 2u : 4u;
					std::vector<std::string> ParamTypes;
					std::string ReturnType;
					const auto* bConstReceiver = bStatic ? nullptr
					                                     : std::get_if<bool>(&Arguments[3]);
					if (Bound.ClosureTypeName != Descriptor.GetDescriptorData().ReflectionSignature || Bound.bIsStaticMethod != bStatic || Bound.bDeleted || (!bStatic && (!Bound.bIsMethod || !bConstReceiver || (*bConstReceiver && !Bound.bIsConstMethod))) || !Runtime::ParseFunctionType(Bound.ClosureTypeName, ParamTypes, ReturnType) || !VmDetail::RuntimeTypeNamesEqual(ReturnType, CallReturnType) || Bound.ParamCount != ParamTypes.size() || ParamTypes.size() != Arguments.size() - ArgumentStart || CallParamTypes.size() != ParamTypes.size())
					{
						ReportError("reflected method is inaccessible or has an incompatible signature");
						return false;
					}
					std::uint16_t DeclaringTypeIndex = static_cast<std::uint16_t>(-1);
					std::uint16_t DeclaringInterfaceIndex = static_cast<std::uint16_t>(-1);
					std::string DeclaringOwnerName;
					std::size_t DeclaringOwnerLength = 0;
					for (std::size_t Index = 0; Index < ActiveModule->Types.size(); ++Index)
					{
						const std::string& Name = ActiveModule->Types[Index].Name;
						if (Name.size() > DeclaringOwnerLength && Bound.Name.rfind(Name + "::", 0) == 0)
						{
							DeclaringTypeIndex = static_cast<std::uint16_t>(Index);
							DeclaringInterfaceIndex = static_cast<std::uint16_t>(-1);
							DeclaringOwnerName = Name;
							DeclaringOwnerLength = Name.size();
						}
					}
					for (std::size_t Index = 0; Index < ActiveModule->Interfaces.size(); ++Index)
					{
						const std::string& Name = ActiveModule->Interfaces[Index].Name;
						if (Name.size() > DeclaringOwnerLength && Bound.Name.rfind(Name + "::", 0) == 0)
						{
							DeclaringTypeIndex = static_cast<std::uint16_t>(-1);
							DeclaringInterfaceIndex = static_cast<std::uint16_t>(Index);
							DeclaringOwnerName = Name;
							DeclaringOwnerLength = Name.size();
						}
					}
					if (DeclaringOwnerName.empty())
					{
						ReportError("reflected method has an invalid declaring type");
						return false;
					}
					const std::string Leaf = Bound.Name.substr(DeclaringOwnerName.size() + 2);
					const std::string BareMethod = Leaf.substr(0, Leaf.find('#'));
					bool bPublicUsing = false;
					if (DeclaringInterfaceIndex != static_cast<std::uint16_t>(-1))
					{
						std::unordered_set<std::uint16_t> Visited;
						if (Bound.Access != EMemberAccess::Public || !bOwnerIsInterface || !HasInterfaceBasePath(*ActiveModule, OwnerInterfaceIndex, DeclaringInterfaceIndex, Visited))
						{
							ReportError("reflected interface method is not publicly accessible through this interface");
							return false;
						}
					}
					else if (Bound.Access != EMemberAccess::Private)
					{
						for (const FBytecodeTypeDesc::FUsingMember& Using :
						    ActiveModule->Types[OwnerTypeIndex].UsingMembers)
						{
							if (Using.Access == EMemberAccess::Public && Using.MemberName == BareMethod)
							{
								const FBytecodeTypeDesc& Owner =
								    ActiveModule->Types[OwnerTypeIndex];
								for (std::size_t BasePosition = 0;
								    BasePosition < Owner.BaseTypeIndices.size(); ++BasePosition)
								{
									std::unordered_set<std::uint16_t> UsingVisited;
									if (UsingNamesDirectBase(*ActiveModule, Owner,
									        Using, BasePosition) &&
									    HasBasePath(*ActiveModule,
									        Owner.BaseTypeIndices[BasePosition],
									        DeclaringTypeIndex, UsingVisited))
									{
										bPublicUsing = true;
										break;
									}
								}
								if (bPublicUsing)
								{
									break;
								}
							}
						}
					}
					std::unordered_set<std::uint16_t> Visited;
					if (DeclaringInterfaceIndex == static_cast<std::uint16_t>(-1) && !bPublicUsing && (Bound.Access != EMemberAccess::Public || !bOwnerIsType || !HasPublicBasePath(*ActiveModule, OwnerTypeIndex, DeclaringTypeIndex, Visited)))
					{
						ReportError("reflected method is not publicly accessible through this type");
						return false;
					}
					if (Leaf.rfind("~", 0) == 0 || Leaf.rfind(ModuleMeta::TypeSimpleName(DeclaringOwnerName) + "#", 0) == 0)
					{
						ReportError("constructors and destructors cannot be reflected calls");
						return false;
					}
					for (std::size_t Index = 0; Index < ParamTypes.size(); ++Index)
					{
						FValue& Argument = Arguments[ArgumentStart + Index];
						const bool bRefParam = Runtime::IsReferenceTypeName(ParamTypes[Index]);
						const std::string& CallParamType = CallParamTypes[Index];
						if (CallParamType == "void" || Runtime::IsReferenceTypeName(CallParamType) != bRefParam || (bRefParam && Runtime::IsConstReferenceTypeName(CallParamType) && !Runtime::IsConstReferenceTypeName(ParamTypes[Index])) || (bRefParam && !VmDetail::RuntimeTypeNamesEqual(Runtime::StripReferenceTypeName(CallParamType), Runtime::StripReferenceTypeName(ParamTypes[Index]))))
						{
							ReportError("reflected method argument violates type or ref/const rules");
							return false;
						}
						if (!bRefParam && CallParamType != ParamTypes[Index])
						{
							// A boxed object's concrete type must not authorize a downcast
							// from an interface/base value. The compiler snapshots by the
							// source type, so such a cast could also bypass value copying.
							std::uint16_t TargetTypeIndex = static_cast<std::uint16_t>(-1);
							std::uint16_t SourceTypeIndex = static_cast<std::uint16_t>(-1);
							std::uint16_t TargetInterfaceIndex = static_cast<std::uint16_t>(-1);
							std::uint16_t SourceInterfaceIndex = static_cast<std::uint16_t>(-1);
							bool bSourceAssignable = true;
							std::unordered_set<std::uint16_t> SourceTypeVisited;
							if (ModuleMeta::FindTypeIndex(*ActiveModule, ParamTypes[Index], TargetTypeIndex))
							{
								bSourceAssignable = CallParamType == "nullptr"
								    ? ActiveModule->Types[TargetTypeIndex].Kind == EScriptObjectKind::Class
								    : ModuleMeta::FindTypeIndex(*ActiveModule, CallParamType, SourceTypeIndex) && HasPublicBasePath(*ActiveModule, SourceTypeIndex, TargetTypeIndex, SourceTypeVisited);
							}
							else if (ModuleMeta::FindInterfaceIndex(*ActiveModule, ParamTypes[Index], TargetInterfaceIndex))
							{
								bSourceAssignable = CallParamType == "nullptr" || (ModuleMeta::FindInterfaceIndex(*ActiveModule, CallParamType, SourceInterfaceIndex) ? HasInterfaceBasePath(*ActiveModule, SourceInterfaceIndex, TargetInterfaceIndex, SourceTypeVisited) : ModuleMeta::IsObjectTypeAssignableTo(*ActiveModule, CallParamType, ParamTypes[Index]));
							}
							if (!bSourceAssignable)
							{
								ReportError("reflected method argument requires an invalid implicit object conversion");
								return false;
							}
						}
						FValue* const Storage = bRefParam ? ResolveRefStorage(Argument) : &Argument;
						if (StandardLibrary::IsDiscreteArgument(*ActiveModule, Bound, Index) && !Runtime::IsIntegerValue(Argument))
						{
							ReportErrorId("diag.stdlib_arguments");
							return false;
						}
						if (!Storage || (bRefParam && Storage == &Argument))
						{
							ReportError("reflected reference argument has no valid storage");
							return false;
						}
						const std::string_view CallValueType = Runtime::StripReferenceTypeName(CallParamType);
						const std::string_view ParamValueType = Runtime::StripReferenceTypeName(ParamTypes[Index]);
						if (CallValueType != ParamValueType)
						{
							const auto* NullHandle = std::get_if<FObjectHandle>(Storage);
							const bool bMatchesCallType = CallValueType == "nullptr"
							    ? NullHandle && !*NullHandle
							    : ValueMatchesElementType(*Storage, std::string(CallValueType), {});
							if (!bMatchesCallType)
							{
								ReportError("reflected method argument does not match its call-site type");
								return false;
							}
						}
						if (!ValueMatchesElementType(
						        *Storage, std::string(ParamValueType), {}))
						{
							ReportError("reflected method argument type mismatch");
							return false;
						}
					}
					const auto DispatchTypeIndex = Receiver
					    ? ResolveObjectDispatchTypeIndex(*Receiver, ReceiverTypeIndex)
					    : ReceiverTypeIndex;
					if (!bStatic && DeclaringInterfaceIndex != static_cast<std::uint16_t>(-1))
					{
						std::vector<FInstanceMethodInfo> RuntimeMethods;
						if (!ModuleMeta::EnumerateInstanceMethods(
						        *ActiveModule, ActiveModule->Types[DispatchTypeIndex].Name, RuntimeMethods,
						        true, false, false))
						{
							ReportError("reflected interface receiver methods are unavailable");
							return false;
						}
						bool bResolved = false;
						const auto ConversionLeaf = VmDetail::ConversionDispatchLeaf(Bound);
						for (const FInstanceMethodInfo& Method : RuntimeMethods)
						{
							if (Method.bIsConstructor || Method.bIsDestructor || Method.FunctionIndex >= ActiveModule->Functions.size())
							{
								continue;
							}
							const FBytecodeFunction& Candidate =
							    ActiveModule->Functions[Method.FunctionIndex];
							const bool bConversionMatches = !ConversionLeaf.empty() &&
							    VmDetail::ConversionDispatchLeavesMatch(VmDetail::ConversionDispatchLeaf(Candidate), ConversionLeaf);
							if (Method.Name != BareMethod && !bConversionMatches)
							{
								continue;
							}

							if (!ConversionLeaf.empty() && Candidate.bIsAbstract)
							{
								continue;
							}

							if ((Candidate.ClosureTypeName == Bound.ClosureTypeName || bConversionMatches) &&
							    Candidate.bIsConstMethod == Bound.bIsConstMethod)
							{
								FunctionIndex = Method.FunctionIndex;
								bResolved = true;
								break;
							}
						}
						if (!bResolved)
						{
							ReportError("reflected interface method has no matching implementation");
							return false;
						}
					}
					else if (!bStatic && Bound.bIsVirtual)
					{
						FunctionIndex = static_cast<std::uint16_t>(-1);
						const auto ConversionLeaf = VmDetail::ConversionDispatchLeaf(Bound);
						const std::string Suffix = Bound.Name.substr(
						    ActiveModule->Types[DeclaringTypeIndex].Name.size());
						std::vector<std::uint16_t> Queue{DispatchTypeIndex};
						std::unordered_set<std::uint16_t> Seen;
						for (std::size_t Index = 0; Index < Queue.size(); ++Index)
						{
							const std::uint16_t CandidateTypeIndex = Queue[Index];
							if (CandidateTypeIndex >= ActiveModule->Types.size() || !Seen.insert(CandidateTypeIndex).second)
							{
								continue;
							}
							const FBytecodeTypeDesc& CandidateType =
							    ActiveModule->Types[CandidateTypeIndex];
							if (!ConversionLeaf.empty())
							{
								const auto ConversionIndex = VmDetail::FindVirtualConversionMethod(
								    *ActiveModule, CandidateType.Name, ConversionLeaf);
								if (ConversionIndex != static_cast<std::uint16_t>(-1))
								{
									FunctionIndex = ConversionIndex;
									break;
								}
							}
							const auto Candidate = ActiveModule->FunctionIndices.find(
							    CandidateType.Name + Suffix);
							if (Candidate != ActiveModule->FunctionIndices.end() && Candidate->second < ActiveModule->Functions.size() && ActiveModule->Functions[Candidate->second].bIsVirtual && ActiveModule->Functions[Candidate->second].ClosureTypeName == Bound.ClosureTypeName)
							{
								FunctionIndex = Candidate->second;
								break;
							}
							Queue.insert(Queue.end(), CandidateType.BaseTypeIndices.begin(),
							    CandidateType.BaseTypeIndices.end());
						}
					}
					if (FunctionIndex >= ActiveModule->Functions.size() || ActiveModule->Functions[FunctionIndex].bIsAbstract || ActiveModule->Functions[FunctionIndex].bDeleted)
					{
						ReportError("reflected method has no executable implementation");
						return false;
					}
					const std::size_t DepthBefore = Frames.size();
					const std::size_t StackBefore = OperandStack.size();
					if (bStatic)
					{
						return CallFunctionAt(FunctionIndex,
						           ParamTypes.empty() ? nullptr : &Arguments[ArgumentStart],
						           static_cast<std::uint8_t>(ParamTypes.size()), {}, false) &&
						    JitFinishNestedCall(DepthBefore, StackBefore);
					}
					return InvokeResolvedInstanceMethod(
					    FunctionIndex, Receiver,
					    ParamTypes.empty() ? nullptr : &Arguments[ArgumentStart],
					    static_cast<std::uint8_t>(ParamTypes.size()), {}, true, false);
				}
			case EBuiltinId::ReflectionString:
			case EBuiltinId::ReflectionInt:
			case EBuiltinId::ReflectionBool:
			case EBuiltinId::ReflectionInt64:
				{
					{
						const auto* Owner = std::get_if<std::string>(&Arguments[0]);
						const auto* QueryValue = std::get_if<std::int32_t>(&Arguments[1]);
						const auto* IndexValue = std::get_if<std::int32_t>(&Arguments[2]);
						const auto* DetailValue = std::get_if<std::int32_t>(&Arguments[3]);
						const auto* QueryKey = std::get_if<std::string>(&Arguments[4]);
						if (!ActiveModule || !Owner || !QueryValue || !IndexValue || !DetailValue || !QueryKey || *IndexValue < 0 || *DetailValue < 0)
						{
							ReportError("invalid reflection query arguments");
							return false;
						}
						const auto Query = static_cast<Builtins::EReflectionQuery>(*QueryValue);
						const std::size_t Index = static_cast<std::size_t>(*IndexValue);
						const std::size_t Detail = static_cast<std::size_t>(*DetailValue);
						if (*QueryValue >= static_cast<std::int32_t>(ETemplateReflectionQuery::DeclarationCount) && *QueryValue <= static_cast<std::int32_t>(ETemplateReflectionQuery::ParameterIsEnclosing))
						{
							FValue Result;
							std::string Failure;
							if (!QueryOpenTemplateMetadata(*ActiveModule, *Owner, static_cast<ETemplateReflectionQuery>(*QueryValue),
							        Index, Detail, Result, Failure))
							{
								ReportError(std::move(Failure));
								return false;
							}
							Push(std::move(Result));
							return true;
						}
						std::uint16_t TypeIndex = static_cast<std::uint16_t>(-1);
						std::uint16_t InterfaceIndex = static_cast<std::uint16_t>(-1);
						bool bTypeAmbiguous = false;
						bool bInterfaceAmbiguous = false;
						const bool bScriptType = ModuleMeta::FindTypeIndex(
						    *ActiveModule, *Owner, TypeIndex, &bTypeAmbiguous);
						const bool bInterface = !bScriptType && ModuleMeta::FindInterfaceIndex(*ActiveModule, *Owner, InterfaceIndex, &bInterfaceAmbiguous);
						const FBytecodeEnumDesc* Enum = nullptr;
						if (!bScriptType && !bInterface)
						{
							for (const FBytecodeEnumDesc& Candidate : ActiveModule->Enums)
							{
								if (Candidate.Name == *Owner || ModuleMeta::TypeSimpleName(Candidate.Name) == *Owner)
								{
									if (Enum)
									{
										ReportError("ambiguous reflected enum type: " + *Owner);
										return false;
									}
									Enum = &Candidate;
								}
							}
						}
						if (bTypeAmbiguous || bInterfaceAmbiguous)
						{
							ReportError("ambiguous reflected type: " + *Owner);
							return false;
						}

						const FDeclMeta* TypeMeta = nullptr;
						std::vector<std::string> BaseNames;
						const bool bPrimitive = *Owner == "bool" || *Owner == "char" || *Owner == "short" || *Owner == "int" || *Owner == "long" || Runtime::IsUnsignedTypeName(*Owner) || *Owner == "int64" || *Owner == "float" || *Owner == "double" || *Owner == "string" || *Owner == "wstring" || *Owner == "nullptr" || *Owner == "void";
						std::string Kind = bPrimitive ? "primitive"
						                              : (Runtime::IsFunctionTypeName(*Owner) ? "function"
						                                                                     : ((Runtime::IsCommonContainerTypeName(*Owner) || Runtime::IsNativeArrayTypeName(*Owner))
						                                                                               ? "container"
						                                                                               : "host"));
						bool bTypeIsAbstract = false;
						if (*Owner == "variant")
						{
							Kind = "variant";
						}
						if (bScriptType)
						{
							const FBytecodeTypeDesc& Type = ActiveModule->Types[TypeIndex];
							Kind = Type.Kind == EScriptObjectKind::Struct ? "struct" : "class";
							bTypeIsAbstract = Type.bIsAbstract;
							TypeMeta = &Type.DeclMeta;
							for (const std::uint16_t BaseIndex : Type.BaseTypeIndices)
							{
								if (BaseIndex < ActiveModule->Types.size())
								{
									BaseNames.push_back(ActiveModule->Types[BaseIndex].Name);
								}
							}
							if (!Type.HostBaseTypeName.empty())
							{
								BaseNames.push_back(Type.HostBaseTypeName);
							}
						}
						else if (bInterface)
						{
							const FBytecodeInterfaceDesc& Type = ActiveModule->Interfaces[InterfaceIndex];
							Kind = "interface";
							bTypeIsAbstract = true;
							TypeMeta = &Type.DeclMeta;
							for (const std::uint16_t BaseIndex : Type.BaseInterfaceIndices)
							{
								if (BaseIndex < ActiveModule->Interfaces.size())
								{
									BaseNames.push_back(ActiveModule->Interfaces[BaseIndex].Name);
								}
							}
						}
						else if (Enum)
						{
							Kind = "enum";
							TypeMeta = &Enum->DeclMeta;
						}

						std::vector<FLoadedFieldInfo> Fields;
						if (bScriptType || bInterface)
						{
							(void)ModuleMeta::EnumerateFields(*ActiveModule, *Owner, Fields, false);
						}
						struct FMethodView
						{
							std::string Name;
							std::string ReturnType;
							std::uint8_t ParamCount = 0;
							std::vector<std::string> ParamTypes;
							std::vector<std::string> ParamNames;
							std::vector<std::uint8_t> ParamFlags;
							bool bStatic = false;
							bool bVirtual = false;
							bool bAbstract = false;
							bool bConst = false;
							bool bDeleted = false;
							bool bConstructor = false;
							bool bDestructor = false;
							FDeclMeta DeclMeta;
							std::uint16_t FunctionIndex = 0xFFFF;
						};
						std::vector<FMethodView> Methods;
						std::vector<FInstanceMethodInfo> InstanceMethods;
						if ((bScriptType || bInterface) && ModuleMeta::EnumerateInstanceMethods(*ActiveModule, *Owner, InstanceMethods, true, true, true))
						{
							for (const FInstanceMethodInfo& Method : InstanceMethods)
							{
								Methods.push_back({Method.Name, Method.ReturnTypeName, Method.ParamCount, Method.ParamTypeNames,
								    Method.ParamNames, Method.ParamFlags, false, Method.bIsVirtual,
								    Method.bIsAbstract, Method.bIsConst, Method.bDeleted,
								    Method.bIsConstructor, Method.bIsDestructor, Method.DeclMeta});
								Methods.back().FunctionIndex = Method.FunctionIndex;
							}
						}
						std::vector<FStaticMethodInfo> StaticMethods;
						if ((bScriptType || bInterface) && ModuleMeta::EnumerateStaticMethods(*ActiveModule, *Owner, StaticMethods))
						{
							for (const FStaticMethodInfo& Method : StaticMethods)
							{
								Methods.push_back({Method.Name, Method.ReturnTypeName, Method.ParamCount, Method.ParamTypeNames,
								    Method.ParamNames, Method.ParamFlags, true, false, false,
								    Method.bIsConst, Method.bDeleted, false, false, Method.DeclMeta});
								Methods.back().FunctionIndex = Method.FunctionIndex;
							}
						}
						std::vector<FFreeFunctionInfo> FreeFunctions;
						ModuleMeta::EnumerateFreeFunctions(*ActiveModule, FreeFunctions, true);
						std::vector<FLoadedGlobalInfo> ReflectedGlobals;
						ModuleMeta::EnumerateGlobals(*ActiveModule, ReflectedGlobals, true, false);
						const auto IsVisibleFromEntry = [&](const std::string_view LinkageName)
						{
							const std::size_t IdentityStart = FindLinkageIdentityStart(LinkageName);
							return IdentityStart == 0 || ActiveModule->EntryModulePath.empty() || LinkageName.substr(0, IdentityStart - 1) == ActiveModule->EntryModulePath;
						};
						std::vector<std::string> VisibleTypeNames;
						VisibleTypeNames.reserve(
						    ActiveModule->Types.size() + ActiveModule->Interfaces.size() + ActiveModule->Enums.size());
						for (const FBytecodeTypeDesc& Type : ActiveModule->Types)
						{
							if (IsVisibleFromEntry(Type.Name) && !Type.Scope.bLocal && Type.Scope.bPublicPath)
							{
								VisibleTypeNames.push_back(Type.Name);
							}
						}
						for (const FBytecodeInterfaceDesc& Interface : ActiveModule->Interfaces)
						{
							if (IsVisibleFromEntry(Interface.Name) && !Interface.Scope.bLocal && Interface.Scope.bPublicPath)
							{
								VisibleTypeNames.push_back(Interface.Name);
							}
						}
						for (const FBytecodeEnumDesc& EnumDesc : ActiveModule->Enums)
						{
							if (IsVisibleFromEntry(EnumDesc.Name) && !EnumDesc.Scope.bLocal && EnumDesc.Scope.bPublicPath)
							{
								VisibleTypeNames.push_back(EnumDesc.Name);
							}
						}

						const auto PushString = [&](std::string Value)
						{
							if (Builtin != EBuiltinId::ReflectionString)
							{
								return false;
							}
							Push(std::move(Value));
							return true;
						};
						const auto PushInt = [&](const std::size_t Value)
						{
							if (Builtin != EBuiltinId::ReflectionInt || Value > static_cast<std::size_t>((std::numeric_limits<std::int32_t>::max)()))
							{
								return false;
							}
							Push(static_cast<std::int32_t>(Value));
							return true;
						};
						const auto PushBool = [&](const bool Value)
						{
							if (Builtin != EBuiltinId::ReflectionBool)
							{
								return false;
							}
							Push(Value);
							return true;
						};
						const auto PushInt64 = [&](const std::int64_t Value)
						{
							if (Builtin != EBuiltinId::ReflectionInt64)
							{
								return false;
							}
							Push(Value);
							return true;
						};
						const auto MetadataString = [](const FDeclMeta& Meta, const std::size_t I, const bool bValue)
						{
							return I < Meta.size() ? (bValue ? Meta[I].second : Meta[I].first) : std::string{};
						};
						const auto FindMetadata = [](const FDeclMeta& Meta, const std::string_view Key)
						    -> const std::string*
						{
							for (const auto& Pair : Meta)
							{
								if (Pair.first == Key)
								{
									return &Pair.second;
								}
							}
							return nullptr;
						};
						const auto HasAnnotation = [&](const FDeclMeta& Meta, std::string_view Name)
						{
							if (!Meta.Annotations.empty())
							{
								const FSourceMetadataSnapshot Empty;
								const auto& Snapshot = ActiveModule->SourceMetadata ? *ActiveModule->SourceMetadata : Empty;
								for (const auto& A : Meta.Annotations)
								{
									if (Snapshot.MatchesAnnotationName(A, Name, true)) return true;
								}

								return false;
							}
							if (!Name.empty() && Name.front() == '@')
							{
								Name.remove_prefix(1);
							}
							for (const auto& Pair : Meta)
							{
								if (Pair.first != "__annot")
								{
									continue;
								}
								std::string_view AnnotationName = Pair.second;
								if (!AnnotationName.empty() && AnnotationName.front() == '@')
								{
									AnnotationName.remove_prefix(1);
								}
								if (AnnotationName == Name)
								{
									return true;
								}
							}
							return false;
						};
						const auto UserFacingParameterType = [](std::string TypeName)
						{
							if (TypeName.rfind("const ref ", 0) == 0)
							{
								TypeName.erase(0, 10);
							}
							else if (TypeName.rfind("ref ", 0) == 0)
							{
								TypeName.erase(0, 4);
							}
							return TypeName;
						};

						bool bHandled = false;
						switch (Query)
						{
						case Builtins::EReflectionQuery::TypeKind:
							{
								bHandled = PushString(Kind);
								break;
							}
						case Builtins::EReflectionQuery::TypeIsAbstract:
							{
								bHandled = PushBool(bTypeIsAbstract);
								break;
							}
						case Builtins::EReflectionQuery::TypeBaseCount:
							{
								bHandled = PushInt(BaseNames.size());
								break;
							}
						case Builtins::EReflectionQuery::TypeBaseName:
							{
								bHandled = Index < BaseNames.size() && PushString(BaseNames[Index]);
								break;
							}
						case Builtins::EReflectionQuery::TypeFieldCount:
							{
								bHandled = PushInt(Fields.size());
								break;
							}
						case Builtins::EReflectionQuery::TypeMethodCount:
							{
								bHandled = PushInt(Methods.size());
								break;
							}
						case Builtins::EReflectionQuery::TypeMetadataCount:
							{
								bHandled = PushInt(TypeMeta ? TypeMeta->size() : 0);
								break;
							}
						case Builtins::EReflectionQuery::TypeMetadataKey:
							{
								bHandled = TypeMeta && Index < TypeMeta->size() && PushString(MetadataString(*TypeMeta, Index, false));
								break;
							}
						case Builtins::EReflectionQuery::TypeMetadataValue:
							{
								bHandled = TypeMeta && Index < TypeMeta->size() && PushString(MetadataString(*TypeMeta, Index, true));
								break;
							}
						case Builtins::EReflectionQuery::TypeEnumMemberCount:
							{
								bHandled = PushInt(Enum ? Enum->Members.size() : 0);
								break;
							}
						case Builtins::EReflectionQuery::TypeEnumMemberName:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushString(Enum->Members[Index].Name);
								break;
							}
						case Builtins::EReflectionQuery::TypeEnumMemberValue:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushInt64(Enum->Members[Index].Value);
								break;
							}
						case Builtins::EReflectionQuery::TypeEnumUnderlyingType:
							{
								bHandled = Enum && PushString(Enum->UnderlyingTypeName);
								break;
							}
						case Builtins::EReflectionQuery::TypeEnumIsScoped:
							{
								bHandled = PushBool(Enum && Enum->bScoped);
								break;
							}
						case Builtins::EReflectionQuery::TypeHasMetadata:
							{
								bHandled = PushBool(TypeMeta && FindMetadata(*TypeMeta, *QueryKey));
								break;
							}
						case Builtins::EReflectionQuery::TypeMetadataByKey:
							{
								bHandled = PushString(TypeMeta && FindMetadata(*TypeMeta, *QueryKey)
								        ? *FindMetadata(*TypeMeta, *QueryKey)
								        : std::string{});
								break;
							}
						case Builtins::EReflectionQuery::TypeHasAnnotation:
							{
								bHandled = PushBool(TypeMeta && HasAnnotation(*TypeMeta, *QueryKey));
								break;
							}
						case Builtins::EReflectionQuery::FieldName:
							{
								bHandled = Index < Fields.size() && PushString(Fields[Index].Name);
								break;
							}
						case Builtins::EReflectionQuery::FieldDeclaredType:
							{
								bHandled = Index < Fields.size() && PushString(Fields[Index].TypeName);
								break;
							}
						case Builtins::EReflectionQuery::FieldRuntimeType:
							{
								bHandled = Index < Fields.size() && PushString(Fields[Index].RuntimeTypeName);
								break;
							}
						case Builtins::EReflectionQuery::FieldIsStatic:
							{
								bHandled = Index < Fields.size() && PushBool(Fields[Index].bIsStatic);
								break;
							}
						case Builtins::EReflectionQuery::FieldIsMutable:
							{
								bHandled = Index < Fields.size() && PushBool(Fields[Index].bIsMutable);
								break;
							}
						case Builtins::EReflectionQuery::FieldIsDeclaredOnType:
							{
								bHandled = Index < Fields.size() && PushBool(Fields[Index].bDeclaredOnType);
								break;
							}
						case Builtins::EReflectionQuery::FieldMetadataCount:
							{
								bHandled = Index < Fields.size() && PushInt(Fields[Index].DeclMeta.size());
								break;
							}
						case Builtins::EReflectionQuery::FieldMetadataKey:
							{
								bHandled = Index < Fields.size() && Detail < Fields[Index].DeclMeta.size() && PushString(MetadataString(Fields[Index].DeclMeta, Detail, false));
								break;
							}
						case Builtins::EReflectionQuery::FieldMetadataValue:
							{
								bHandled = Index < Fields.size() && Detail < Fields[Index].DeclMeta.size() && PushString(MetadataString(Fields[Index].DeclMeta, Detail, true));
								break;
							}
						case Builtins::EReflectionQuery::FieldHasMetadata:
							{
								bHandled = Index < Fields.size() && PushBool(FindMetadata(Fields[Index].DeclMeta, *QueryKey));
								break;
							}

						case Builtins::EReflectionQuery::FieldMetadataByKey:
							{
								bHandled = Index < Fields.size() && PushString(FindMetadata(Fields[Index].DeclMeta, *QueryKey) ? *FindMetadata(Fields[Index].DeclMeta, *QueryKey) : std::string{});
								break;
							}
						case Builtins::EReflectionQuery::FieldHasAnnotation:
							{
								bHandled = Index < Fields.size() && PushBool(HasAnnotation(Fields[Index].DeclMeta, *QueryKey));
								break;
							}
						case Builtins::EReflectionQuery::ModulePath:
							{
								bHandled = PushString(ActiveModule->EntryModulePath);
								break;
							}
						case Builtins::EReflectionQuery::ModuleFunctionCount:
							{
								bHandled = PushInt(FreeFunctions.size());
								break;
							}
						case Builtins::EReflectionQuery::ModuleGlobalCount:
							{
								bHandled = PushInt(ReflectedGlobals.size());
								break;
							}
						case Builtins::EReflectionQuery::ModuleTypeCount:
							{
								bHandled = PushInt(VisibleTypeNames.size());
								break;
							}
						case Builtins::EReflectionQuery::ModuleTypeName:
							{
								bHandled = Index < VisibleTypeNames.size() && PushString(VisibleTypeNames[Index]);
								break;
							}
						case Builtins::EReflectionQuery::FunctionName:
							{
								bHandled = Index < FreeFunctions.size() && PushString(FreeFunctions[Index].Name);
								break;
							}
						case Builtins::EReflectionQuery::FunctionLinkageName:
							{
								bHandled = Index < FreeFunctions.size() && PushString(FreeFunctions[Index].LinkageName);
								break;
							}
						case Builtins::EReflectionQuery::FunctionModulePath:
							{
								bHandled = Index < FreeFunctions.size() && PushString(FreeFunctions[Index].ModulePath);
								break;
							}
						case Builtins::EReflectionQuery::FunctionReturnType:
							{
								bHandled = Index < FreeFunctions.size() && PushString(FreeFunctions[Index].ReturnTypeName);
								break;
							}
						case Builtins::EReflectionQuery::FunctionParameterCount:
							{
								bHandled = Index < FreeFunctions.size() && PushInt(FreeFunctions[Index].ParamCount);
								break;
							}

						case Builtins::EReflectionQuery::FunctionParameterType:
							{
								bHandled = Index < FreeFunctions.size() && Detail < FreeFunctions[Index].ParamTypeNames.size() && PushString(UserFacingParameterType(FreeFunctions[Index].ParamTypeNames[Detail]));
								break;
							}
						case Builtins::EReflectionQuery::FunctionParameterName:
							{
								bHandled = Index < FreeFunctions.size() && Detail < FreeFunctions[Index].ParamNames.size() && PushString(FreeFunctions[Index].ParamNames[Detail]);
								break;
							}
						case Builtins::EReflectionQuery::FunctionParameterIsRef:
							{
								bHandled = Index < FreeFunctions.size() && Detail < FreeFunctions[Index].ParamCount && PushBool(Detail < FreeFunctions[Index].ParamFlags.size() && (FreeFunctions[Index].ParamFlags[Detail] & (BytecodeParamFlagRef | BytecodeParamFlagConstRef)) != 0);
								break;
							}
						case Builtins::EReflectionQuery::FunctionParameterIsConst:
							{
								bHandled = Index < FreeFunctions.size() && Detail < FreeFunctions[Index].ParamCount && PushBool(Detail < FreeFunctions[Index].ParamFlags.size() && (FreeFunctions[Index].ParamFlags[Detail] & BytecodeParamFlagConstRef) != 0);
								break;
							}
						case Builtins::EReflectionQuery::FunctionIsDeleted:
							{
								bHandled = Index < FreeFunctions.size() && PushBool(FreeFunctions[Index].bDeleted);
								break;
							}
						case Builtins::EReflectionQuery::FunctionIsExported:
							{
								bHandled = Index < FreeFunctions.size() && PushBool(FreeFunctions[Index].bExported);
								break;
							}
						case Builtins::EReflectionQuery::FunctionMetadataCount:
							{
								bHandled = Index < FreeFunctions.size() && PushInt(FreeFunctions[Index].DeclMeta.size());
								break;
							}
						case Builtins::EReflectionQuery::FunctionMetadataKey:
							{
								bHandled = Index < FreeFunctions.size() && Detail < FreeFunctions[Index].DeclMeta.size() && PushString(MetadataString(FreeFunctions[Index].DeclMeta, Detail, false));
								break;
							}
						case Builtins::EReflectionQuery::FunctionMetadataValue:
							{
								bHandled = Index < FreeFunctions.size() && Detail < FreeFunctions[Index].DeclMeta.size() && PushString(MetadataString(FreeFunctions[Index].DeclMeta, Detail, true));
								break;
							}
						case Builtins::EReflectionQuery::FunctionHasMetadata:
							{
								bHandled = Index < FreeFunctions.size() && PushBool(FindMetadata(FreeFunctions[Index].DeclMeta, *QueryKey));
								break;
							}

						case Builtins::EReflectionQuery::FunctionMetadataByKey:
							{
								bHandled = Index < FreeFunctions.size() && PushString(FindMetadata(FreeFunctions[Index].DeclMeta, *QueryKey) ? *FindMetadata(FreeFunctions[Index].DeclMeta, *QueryKey) : std::string{});
								break;
							}
						case Builtins::EReflectionQuery::FunctionHasAnnotation:
							{
								bHandled = Index < FreeFunctions.size() && PushBool(HasAnnotation(FreeFunctions[Index].DeclMeta, *QueryKey));
								break;
							}
						case Builtins::EReflectionQuery::GlobalName:
							{
								bHandled = Index < ReflectedGlobals.size() && PushString(ReflectedGlobals[Index].Name);
								break;
							}
						case Builtins::EReflectionQuery::GlobalLinkageName:
							{
								bHandled = Index < ReflectedGlobals.size() && PushString(ReflectedGlobals[Index].LinkageName);
								break;
							}
						case Builtins::EReflectionQuery::GlobalModulePath:
							{
								bHandled = Index < ReflectedGlobals.size() && PushString(ReflectedGlobals[Index].ModulePath);
								break;
							}
						case Builtins::EReflectionQuery::GlobalDeclaredType:
							{
								bHandled = Index < ReflectedGlobals.size() && PushString(ReflectedGlobals[Index].DeclaredTypeName);
								break;
							}
						case Builtins::EReflectionQuery::GlobalRuntimeType:
							{
								bHandled = Index < ReflectedGlobals.size() && PushString(ReflectedGlobals[Index].RuntimeTypeName);
								break;
							}
						case Builtins::EReflectionQuery::GlobalIsConstexpr:
							{
								bHandled = Index < ReflectedGlobals.size() && PushBool(ReflectedGlobals[Index].bConstexpr);
								break;
							}
						case Builtins::EReflectionQuery::FunctionIsConstexpr:
							{
								bHandled = Index < FreeFunctions.size() && PushBool(FreeFunctions[Index].bConstexpr);
								break;
							}
						case Builtins::EReflectionQuery::FieldIsConstexpr:
							{
								bHandled = Index < Fields.size() && PushBool(Fields[Index].bConstexpr);
								break;
							}
						case Builtins::EReflectionQuery::GlobalIsConst:
							{
								bHandled = Index < ReflectedGlobals.size() && PushBool(ReflectedGlobals[Index].bConst);
								break;
							}
						case Builtins::EReflectionQuery::GlobalIsExported:
							{
								bHandled = Index < ReflectedGlobals.size() && PushBool(ReflectedGlobals[Index].bExported);
								break;
							}
						case Builtins::EReflectionQuery::GlobalMetadataCount:
							{
								bHandled = Index < ReflectedGlobals.size() && PushInt(ReflectedGlobals[Index].DeclMeta.size());
								break;
							}
						case Builtins::EReflectionQuery::GlobalMetadataKey:
							{
								bHandled = Index < ReflectedGlobals.size() && Detail < ReflectedGlobals[Index].DeclMeta.size() && PushString(MetadataString(ReflectedGlobals[Index].DeclMeta, Detail, false));
								break;
							}
						case Builtins::EReflectionQuery::GlobalMetadataValue:
							{
								bHandled = Index < ReflectedGlobals.size() && Detail < ReflectedGlobals[Index].DeclMeta.size() && PushString(MetadataString(ReflectedGlobals[Index].DeclMeta, Detail, true));
								break;
							}
						case Builtins::EReflectionQuery::GlobalHasMetadata:
							{
								bHandled = Index < ReflectedGlobals.size() && PushBool(FindMetadata(ReflectedGlobals[Index].DeclMeta, *QueryKey));
								break;
							}

						case Builtins::EReflectionQuery::GlobalMetadataByKey:
							{
								bHandled = Index < ReflectedGlobals.size() && PushString(FindMetadata(ReflectedGlobals[Index].DeclMeta, *QueryKey) ? *FindMetadata(ReflectedGlobals[Index].DeclMeta, *QueryKey) : std::string{});
								break;
							}
						case Builtins::EReflectionQuery::GlobalHasAnnotation:
							{
								bHandled = Index < ReflectedGlobals.size() && PushBool(HasAnnotation(ReflectedGlobals[Index].DeclMeta, *QueryKey));
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberName:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushString(Enum->Members[Index].Name);
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberValue:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushInt64(Enum->Members[Index].Value);
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberMetadataCount:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushInt(Enum->Members[Index].DeclMeta.size());
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberMetadataKey:
							{
								bHandled = Enum && Index < Enum->Members.size() && Detail < Enum->Members[Index].DeclMeta.size() && PushString(MetadataString(Enum->Members[Index].DeclMeta, Detail, false));
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberMetadataValue:
							{
								bHandled = Enum && Index < Enum->Members.size() && Detail < Enum->Members[Index].DeclMeta.size() && PushString(MetadataString(Enum->Members[Index].DeclMeta, Detail, true));
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberHasMetadata:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushBool(FindMetadata(Enum->Members[Index].DeclMeta, *QueryKey));
								break;
							}

						case Builtins::EReflectionQuery::EnumMemberMetadataByKey:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushString(FindMetadata(Enum->Members[Index].DeclMeta, *QueryKey) ? *FindMetadata(Enum->Members[Index].DeclMeta, *QueryKey) : std::string{});
								break;
							}
						case Builtins::EReflectionQuery::EnumMemberHasAnnotation:
							{
								bHandled = Enum && Index < Enum->Members.size() && PushBool(HasAnnotation(Enum->Members[Index].DeclMeta, *QueryKey));
								break;
							}

						default:
							{
								if (Index < Methods.size())
								{
									const FMethodView& Method = Methods[Index];
									switch (Query)
									{
									case Builtins::EReflectionQuery::MethodName:
										{
											bHandled = PushString(Method.Name);
											break;
										}
									case Builtins::EReflectionQuery::MethodReturnType:
										{
											bHandled = PushString(Method.ReturnType);
											break;
										}
									case Builtins::EReflectionQuery::MethodParameterCount:
										{
											bHandled = PushInt(Method.ParamCount);
											break;
										}
									case Builtins::EReflectionQuery::MethodParameterType:
										{
											if (Detail < Method.ParamTypes.size())
											{
												bHandled = PushString(UserFacingParameterType(Method.ParamTypes[Detail]));
											}
											break;
										}
									case Builtins::EReflectionQuery::MethodParameterName:
										{
											bHandled = Detail < Method.ParamNames.size() && PushString(Method.ParamNames[Detail]);
											break;
										}
									case Builtins::EReflectionQuery::MethodParameterIsRef:
										{
											bHandled = Detail < Method.ParamFlags.size() && PushBool((Method.ParamFlags[Detail] & (BytecodeParamFlagRef | BytecodeParamFlagConstRef)) != 0);
											break;
										}
									case Builtins::EReflectionQuery::MethodParameterIsConst:
										{
											bHandled = Detail < Method.ParamFlags.size() && PushBool((Method.ParamFlags[Detail] & BytecodeParamFlagConstRef) != 0);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsStatic:
										{
											bHandled = PushBool(Method.bStatic);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsVirtual:
										{
											bHandled = PushBool(Method.bVirtual);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsAbstract:
										{
											bHandled = PushBool(Method.bAbstract);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsConstexpr:
										{
											bHandled = Method.FunctionIndex < ActiveModule->Functions.size() && PushBool(ActiveModule->Functions[Method.FunctionIndex].bConstexpr);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsConst:
										{
											bHandled = PushBool(Method.bConst);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsDeleted:
										{
											bHandled = PushBool(Method.bDeleted);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsDefaulted:
									case Builtins::EReflectionQuery::MethodIsAvailable:
									case Builtins::EReflectionQuery::MethodSpecialMemberKind:
									case Builtins::EReflectionQuery::MethodUnavailableReason:
										{
											if (Method.FunctionIndex >= ActiveModule->Functions.size())
											{
												break;
											}
											const auto& Function = ActiveModule->Functions[Method.FunctionIndex];
											if (Query == Builtins::EReflectionQuery::MethodIsDefaulted)
											{
												bHandled = PushBool(Function.bDefaulted);
											}
											else if (Query == Builtins::EReflectionQuery::MethodIsAvailable)
											{
												bHandled = PushBool(!Function.bDeleted && !Function.bIsAbstract && Function.UnavailableReason.empty());
											}
											else if (Query == Builtins::EReflectionQuery::MethodUnavailableReason)
											{
												bHandled = PushString(Function.UnavailableReason);
											}
											else
											{
												const auto SpecialKind = Function.SpecialMemberKind;
												bHandled = PushString(SpecialKind == ESpecialMemberKind::CopyConstructor ? "copy_constructor"
												        : SpecialKind == ESpecialMemberKind::CopyAssignment              ? "copy_assignment"
												        : SpecialKind == ESpecialMemberKind::Equality                    ? "equality"
												        : SpecialKind == ESpecialMemberKind::Inequality                  ? "inequality"
												                                                                         : "");
											}
											break;
										}
									case Builtins::EReflectionQuery::MethodIsConstructor:
										{
											bHandled = PushBool(Method.bConstructor);
											break;
										}
									case Builtins::EReflectionQuery::MethodIsDestructor:
										{
											bHandled = PushBool(Method.bDestructor);
											break;
										}
									case Builtins::EReflectionQuery::MethodMetadataCount:
										{
											bHandled = PushInt(Method.DeclMeta.size());
											break;
										}
									case Builtins::EReflectionQuery::MethodMetadataKey:
										{
											bHandled = Detail < Method.DeclMeta.size() && PushString(MetadataString(Method.DeclMeta, Detail, false));
											break;
										}
									case Builtins::EReflectionQuery::MethodMetadataValue:
										{
											bHandled = Detail < Method.DeclMeta.size() && PushString(MetadataString(Method.DeclMeta, Detail, true));
											break;
										}
									case Builtins::EReflectionQuery::MethodHasMetadata:
										{
											bHandled = PushBool(FindMetadata(Method.DeclMeta, *QueryKey));
											break;
										}
									case Builtins::EReflectionQuery::MethodMetadataByKey:
										{
											bHandled = PushString(FindMetadata(Method.DeclMeta, *QueryKey)
											        ? *FindMetadata(Method.DeclMeta, *QueryKey)
											        : std::string{});
											break;
										}
									case Builtins::EReflectionQuery::MethodHasAnnotation:
										{
											bHandled = PushBool(HasAnnotation(Method.DeclMeta, *QueryKey));
											break;
										}
									default:
										{
											break;
										}
									}
								}
								break;
							}
						}
						if (!bHandled)
						{
							ReportError("invalid or out-of-range reflection query");
							return false;
						}
					}
					return true;
				}
