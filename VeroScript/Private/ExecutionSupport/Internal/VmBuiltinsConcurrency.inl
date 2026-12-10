// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			case EBuiltinId::MakeChannel:
				{
					ReportError("__make_channel removed; use channel<T>()");
					return false;
				}
			case EBuiltinId::ChannelSend:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("__channel_send expects (channel<T>, T)");
							return false;
						}
						std::string ChannelTypeName;
						std::string ChannelElementTypeName;
						(*ChannelHandle)->GetTypeNames(ChannelTypeName, ChannelElementTypeName);
						if (!ValueMatchesElementType(
						        Arguments[1], ChannelElementTypeName, {}))
						{
							ReportErrorId(
							    "diag.channel_send_value_type_mismatch_for",
							    {},
							    {ChannelTypeName});
							return false;
						}
						std::string SendError;
						bool bSent = false;
						if (!HasExecutionGovernance())
						{
							FValue SendValue;
							if (!CloneValueOrReport(Arguments[1], SendValue, {}))
							{
								return false;
							}
							bSent = (*ChannelHandle)->Send(std::move(SendValue), SendError);
						}
						else
						{
							// A blocking channel operation must periodically return to the VM
							// so cancellation, deadlines, and instruction limits remain observable.
							for (;;)
							{
								FValue SendValue;
								if (!CloneValueOrReport(Arguments[1], SendValue, {}))
								{
									return false;
								}
								bool bTimedOut = false;
								bSent = (*ChannelHandle)->SendFor(std::move(SendValue), 10, bTimedOut, SendError);
								if (bSent || !bTimedOut)
								{
									break;
								}
								if (!CheckExecutionGovernance())
								{
									return false;
								}
							}
						}
						if (!bSent)
						{
							if (SendError.empty())
							{
								ReportErrorId("diag.channel_send_failed");
							}
							else
							{
								ReportError(std::move(SendError));
							}
							return false;
						}
						NotifyContainerMutation(Arguments[0], EMutationKind::ContainerAdd);
					}
					return true;
				}
			case EBuiltinId::ChannelTrySend:
			case EBuiltinId::ChannelSendFor:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("channel send expects (channel<T>, T)");
							return false;
						}
						std::string ChannelTypeName;
						std::string ChannelElementTypeName;
						(*ChannelHandle)->GetTypeNames(ChannelTypeName, ChannelElementTypeName);
						if (!ValueMatchesElementType(
						        Arguments[1], ChannelElementTypeName, {}))
						{
							ReportErrorId(
							    "diag.channel_send_value_type_mismatch_for",
							    {},
							    {ChannelTypeName});
							return false;
						}
						bool bSent = false;
						if (Builtin == EBuiltinId::ChannelTrySend)
						{
							FValue SendValue;
							if (!CloneValueOrReport(Arguments[1], SendValue, {}))
							{
								return false;
							}
							bSent = (*ChannelHandle)->TrySend(std::move(SendValue));
						}
						else
						{
							const auto* Timeout = std::get_if<std::int32_t>(&Arguments[2]);
							if (!Timeout || *Timeout < 0)
							{
								ReportError("channel send timeout must be a non-negative int");
								return false;
							}
							std::string SendError;
							bool bTimedOut = false;
							if (!HasExecutionGovernance())
							{
								FValue SendValue;
								if (!CloneValueOrReport(Arguments[1], SendValue, {}))
								{
									return false;
								}
								bSent = (*ChannelHandle)->SendFor(std::move(SendValue), *Timeout, bTimedOut, SendError);
							}
							else
							{
								const auto WaitDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(*Timeout);
								for (;;)
								{
									const auto Remaining = std::max<std::int64_t>(
									    0,
									    std::chrono::duration_cast<std::chrono::milliseconds>(
									        WaitDeadline - std::chrono::steady_clock::now())
									        .count());
									const std::int64_t Slice = std::min<std::int64_t>(10, Remaining);
									FValue SendValue;
									if (!CloneValueOrReport(Arguments[1], SendValue, {}))
									{
										return false;
									}
									bSent = (*ChannelHandle)->SendFor(std::move(SendValue), Slice, bTimedOut, SendError);
									if (bSent || !bTimedOut || Slice == 0)
									{
										break;
									}
									if (!CheckExecutionGovernance())
									{
										return false;
									}
								}
							}
							if (!bSent && !bTimedOut && !SendError.empty() && !(*ChannelHandle)->IsClosed())
							{
								ReportError(std::move(SendError));
								return false;
							}
						}
						if (bSent)
						{
							NotifyContainerMutation(Arguments[0], EMutationKind::ContainerAdd);
						}
						Push(bSent);
					}
					return true;
				}
			case EBuiltinId::ChannelRecv:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("__channel_recv expects channel<T>");
							return false;
						}
						FValue Received;
						std::string RecvError;
						bool bReceived = false;
						if (!HasExecutionGovernance())
						{
							bReceived = (*ChannelHandle)->Recv(Received, RecvError);
						}
						else
						{
							// See ChannelSend: a blocking wait must retain a cancellation
							// observation point while execution governance is active.
							for (;;)
							{
								bool bTimedOut = false;
								bReceived = (*ChannelHandle)->RecvFor(Received, 10, bTimedOut, RecvError);
								if (bReceived || !bTimedOut)
								{
									break;
								}
								if (!CheckExecutionGovernance())
								{
									return false;
								}
							}
						}
						if (!bReceived)
						{
							if (RecvError.empty())
							{
								ReportErrorId("diag.channel_recv_failed");
							}
							else
							{
								ReportError(std::move(RecvError));
							}
							return false;
						}
						NotifyContainerMutation(Arguments[0], EMutationKind::ContainerRemove);
						Push(std::move(Received));
					}
					return true;
				}
			case EBuiltinId::ChannelTryRecv:
			case EBuiltinId::ChannelRecvFor:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("channel receive expects channel<T>");
							return false;
						}
						FValue Received;
						bool bReceived = false;
						if (Builtin == EBuiltinId::ChannelTryRecv)
						{
							bReceived = (*ChannelHandle)->TryRecv(Received);
						}
						else
						{
							const auto* Timeout = std::get_if<std::int32_t>(&Arguments[1]);
							if (!Timeout || *Timeout < 0)
							{
								ReportError("channel receive timeout must be a non-negative int");
								return false;
							}
							std::string RecvError;
							bool bTimedOut = false;
							if (!HasExecutionGovernance())
							{
								bReceived = (*ChannelHandle)->RecvFor(Received, *Timeout, bTimedOut, RecvError);
							}
							else
							{
								const auto WaitDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(*Timeout);
								for (;;)
								{
									const auto Remaining = std::max<std::int64_t>(
									    0,
									    std::chrono::duration_cast<std::chrono::milliseconds>(
									        WaitDeadline - std::chrono::steady_clock::now())
									        .count());
									const std::int64_t Slice = std::min<std::int64_t>(10, Remaining);
									bReceived = (*ChannelHandle)->RecvFor(Received, Slice, bTimedOut, RecvError);
									if (bReceived || !bTimedOut || Slice == 0)
									{
										break;
									}
									if (!CheckExecutionGovernance())
									{
										return false;
									}
								}
							}
							if (!bReceived && !bTimedOut && !RecvError.empty() && !(*ChannelHandle)->IsClosed())
							{
								ReportError(std::move(RecvError));
								return false;
							}
						}
						std::string ChannelTypeName;
						std::string ChannelElementTypeName;
						(*ChannelHandle)->GetTypeNames(ChannelTypeName, ChannelElementTypeName);
						const std::string ResultType =
						    "array<" + ChannelElementTypeName + ">";
						FDynamicArrayHandle Result = CreateDynamicArray(ResultType, {});
						if (!Result)
						{
							return false;
						}
						if (bReceived)
						{
							if (!AppendDynamicArrayValue(*Result, Received, {}))
							{
								return false;
							}
							NotifyContainerMutation(Arguments[0], EMutationKind::ContainerRemove);
						}
						Push(std::move(Result));
					}
					return true;
				}
			case EBuiltinId::ChannelIsClosed:
			case EBuiltinId::ChannelSize:
			case EBuiltinId::ChannelCapacity:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("channel query expects channel<T>");
							return false;
						}
						if (Builtin == EBuiltinId::ChannelIsClosed)
						{
							Push((*ChannelHandle)->IsClosed());
							return true;
						}
						const std::size_t Value = Builtin == EBuiltinId::ChannelSize
						    ? (*ChannelHandle)->Size()
						    : (*ChannelHandle)->Capacity();
						if (static_cast<std::uint64_t>(Value) > static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))
						{
							ReportError("channel size exceeds int64 range");
							return false;
						}
						Push(static_cast<std::int64_t>(Value));
					}
					return true;
				}
			case EBuiltinId::ChannelSetCapacity:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						std::size_t Capacity = 0;
						if (!ChannelHandle || !*ChannelHandle || !Runtime::TryGetSizeValue(Arguments[1], Capacity) || Capacity == 0)
						{
							ReportError("channel capacity must be a positive int64");
							return false;
						}
						std::string CapacityError;
						if (!(*ChannelHandle)->ConfigureCapacity(Capacity, CapacityError))
						{
							ReportError(std::move(CapacityError));
							return false;
						}
					}
					return true;
				}
			case EBuiltinId::ChannelClose:
				{
					{
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[0]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("__channel_close expects channel<T>");
							return false;
						}
						(*ChannelHandle)->Close();
						NotifyContainerMutation(Arguments[0], EMutationKind::ContainerClear);
					}
					return true;
				}
			case EBuiltinId::SpawnCallable:
				{
					// Both callable task forms share setup and differ only in result delivery.
					[[fallthrough]];
				}
			case EBuiltinId::SpawnCallableResult:
				{
					const bool bWithResult = Builtin == EBuiltinId::SpawnCallableResult;
					const std::size_t CallableOffset = bWithResult ? 1u : 0u;
					if (!ActiveModule || Arguments.size() <= CallableOffset)
					{
						ReportError("callable task requires an active module and a function");
						return false;
					}
					const auto* CallableHandle =
					    std::get_if<FFunctionHandle>(&Arguments[CallableOffset]);
					if (!CallableHandle || !*CallableHandle)
					{
						ReportError("callable task requires a script function value");
						return false;
					}
					const FFunctionValue& Callable = **CallableHandle;
					if (Callable.ProgramGeneration != ProgramGeneration || Callable.ProgramOwner != ProgramOwner || Callable.FunctionIndex >= ActiveModule->Functions.size() || Callable.CapturedThis)
					{
						ReportError("callable task target is stale, foreign, or captures this");
						return false;
					}
					const FBytecodeFunction& Target =
					    ActiveModule->Functions[Callable.FunctionIndex];
					std::vector<std::string> ParamTypes;
					std::string ReturnType;
					if (Target.Name != Callable.FunctionName || Target.ClosureTypeName != Callable.TypeName || !Runtime::ParseFunctionType(Callable.TypeName, ParamTypes, ReturnType) || Target.ParamCount != ParamTypes.size() || Arguments.size() - CallableOffset - 1 != ParamTypes.size() || BytecodeFunctionHasRefParams(Target) || Target.Captures.size() != Callable.Captures.size())
					{
						ReportError("callable task signature or capture schema is invalid");
						return false;
					}
					for (std::size_t Index = 0; Index < ParamTypes.size(); ++Index)
					{
						const FValue& Value = Arguments[CallableOffset + 1 + Index];
						if (!Runtime::IsAllowedChannelElementType(ParamTypes[Index]) || !Concurrent::IsChannelPayload(Value) || !ValueMatchesElementType(Value, ParamTypes[Index], {}))
						{
							ReportError("callable task argument is not transferable");
							return false;
						}
					}
					for (std::size_t Index = 0; Index < Callable.Captures.size(); ++Index)
					{
						const auto& Capture = Target.Captures[Index];
						const std::string& CaptureType = Capture.TypeName;
						const FValue* Payload = UnwrapClosureReferenceCell(&Callable.Captures[Index]);
						if (Capture.Mode == EClosureCaptureMode::Reference || !Payload)
						{
							ReportError("callable task cannot transfer an external reference capture");
							return false;
						}
						const FValue& Value = *Payload;
						if (!Runtime::IsAllowedChannelElementType(CaptureType) || !Concurrent::IsChannelPayload(Value) || !ValueMatchesElementType(Value, CaptureType, {}))
						{
							ReportError("callable task capture is not transferable");
							return false;
						}
					}
					FObjectHandle TaskObject;
					FChannelHandle ResultChannel;
					std::uint16_t TaskIdField = static_cast<std::uint16_t>(-1);
					std::uint16_t ResultField = static_cast<std::uint16_t>(-1);
					if (bWithResult)
					{
						const auto* TaskTypeName = std::get_if<std::string>(&Arguments[0]);
						StandardLibrary::FTaskLayout Layout;
						if (!TaskTypeName || !Runtime::IsAllowedChannelElementType(ReturnType) || !StandardLibrary::ResolveTaskLayout(*ActiveModule, *TaskTypeName, Layout, ReturnType))
						{
							ReportError("callable task result class has an invalid layout");
							return false;
						}
						const auto TaskTypeIndex = FindTypeIndex(*TaskTypeName);
						TaskIdField = Layout.Id;
						ResultField = Layout.Result;
						ResultChannel = CreateChannel("channel<" + ReturnType + ">", {});
						if (!ResultChannel)
						{
							return false;
						}
						std::string CapacityError;
						if (!ResultChannel->ConfigureCapacity(1, CapacityError))
						{
							ReportError(CapacityError);
							return false;
						}
						TaskObject = CreateObject(TaskTypeIndex, {});
						if (!TaskObject || TaskIdField >= TaskObject->Fields.size() || ResultField >= TaskObject->Fields.size())
						{
							ReportError("callable task result class could not be created");
							return false;
						}
					}
					else if (ReturnType != "void")
					{
						ReportError("callable spawn requires void return");
						return false;
					}
					std::vector<FValue> WorkerArguments;
					WorkerArguments.reserve(ParamTypes.size());
					for (std::size_t Index = 0; Index < ParamTypes.size(); ++Index)
					{
						WorkerArguments.push_back(Arguments[CallableOffset + 1 + Index]);
					}
					std::vector<FValue> WorkerCaptures;
					WorkerCaptures.reserve(Callable.Captures.size());
					for (const auto& Capture : Callable.Captures)
					{
						const auto* Payload = UnwrapClosureReferenceCell(&Capture);
						if (!Payload) return false;
						WorkerCaptures.push_back(*Payload);
					}
					const std::string TargetName = Callable.FunctionName;
					const std::uint16_t TargetIndex = Callable.FunctionIndex;
					std::shared_ptr<const FBytecodeModule> SharedModule;
					if (JitProgramOwner && JitProgramOwner.get() == ActiveModule)
					{
						SharedModule = JitProgramOwner;
					}
					else if (WorkerModuleSnapshot &&
					    WorkerModuleSnapshotSource == ActiveModule &&
					    WorkerModuleSnapshotGeneration == ProgramGeneration &&
					    WorkerModuleSnapshotOwner.lock() == ProgramOwner)
					{
						SharedModule = WorkerModuleSnapshot;
					}
					else
					{
						WorkerModuleSnapshot = std::make_shared<FBytecodeModule>(*ActiveModule);
						WorkerModuleSnapshotSource = ActiveModule;
						WorkerModuleSnapshotGeneration = ProgramGeneration;
						WorkerModuleSnapshotOwner = ProgramOwner;
						SharedModule = WorkerModuleSnapshot;
					}
					std::shared_ptr<const std::vector<FNativeFunction>> SharedNatives(SharedModule, ActiveNatives);
					if (ActiveNatives && ActiveNatives != &StandardLibrary::GetBindingCatalog().GetNativeFunctions())
					{
						if (WorkerNativesSnapshot &&
						    WorkerNativesSnapshotSource == ActiveNatives &&
						    WorkerNativesSnapshotGeneration == ProgramGeneration &&
						    WorkerNativesSnapshotBindingsGeneration == JitNativeBindingsGeneration &&
						    WorkerNativesSnapshot->size() == ActiveNatives->size())
						{
							SharedNatives = WorkerNativesSnapshot;
						}
						else
						{
							WorkerNativesSnapshot = std::make_shared<const std::vector<FNativeFunction>>(*ActiveNatives);
							WorkerNativesSnapshotSource = ActiveNatives;
							WorkerNativesSnapshotGeneration = ProgramGeneration;
							WorkerNativesSnapshotBindingsGeneration = JitNativeBindingsGeneration;
							SharedNatives = WorkerNativesSnapshot;
						}
					}
					const EExecutionBackend WorkerBackend = RequestedExecutionBackend;
					const FJitPolicy WorkerJitPolicy = JitPolicy;
					const auto WorkerJitBackendFactory = JitBackendFactory;
					const auto WorkerVmBackendFactory = VmExecutionDomain->GetFactory();
					const std::size_t WorkerMaxCallDepth = CallDepthLimit;
					const FExecutionLimits WorkerExecutionLimits = ExecutionLimits;
					const std::shared_ptr<FExecutionControl> WorkerExecutionControl = ExecutionControl;
					const FScriptCapabilities WorkerCapabilities = Capabilities;
					const auto WorkerI18nServices = I18nServices;
					const auto WorkerI18nLimits = I18nLimits;
					const auto WorkerStandardLibraryLimits = StandardLibraryLimits;
					const auto WorkerNumericLimits = NumericLimits;
					(void)GetMemoryContext();
					const auto WorkerMemoryParent = MemoryContext;
					const auto WorkerModuleEnvironment = ModuleEnvironment;
					const bool WorkerUseEnvironmentBindings = bUseEnvironmentBindings;
					// Owned workers are joined before the parent execution and its borrowed catalog end.
					const auto* WorkerMemoryBindings = MemoryBindings;
					const FInstanceCallInterceptor WorkerInterceptor = InstanceCallInterceptor;
					const FMutationCallback WorkerMutationCallback = GetMutationCallback();
					const std::uint64_t WorkerProgramGeneration = ProgramGeneration;
					auto TypedState = bWithResult ? std::make_shared<Concurrent::FTypedTaskState>() : nullptr;
					if (TypedState)
					{
						TypedState->Executor = Executor->Identity();
						TypedState->ProgramOwner = ProgramOwner;
						TypedState->Generation = ProgramGeneration;
						TypedState->ElementType = ReturnType;
					}
					const std::int32_t TaskId = SpawnedTasks.Spawn(
					    [SharedModule, SharedNatives, TargetName, TargetIndex,
					        WorkerArguments = std::move(WorkerArguments), WorkerCaptures, ResultChannel,
					        ReturnType, WorkerBackend, WorkerJitPolicy, WorkerJitBackendFactory, WorkerVmBackendFactory,
					        WorkerMaxCallDepth, WorkerExecutionLimits, WorkerExecutionControl, WorkerCapabilities,
					        WorkerMemoryParent, WorkerMemoryBindings, WorkerInterceptor, WorkerMutationCallback,
					        WorkerProgramGeneration, WorkerModuleEnvironment, WorkerUseEnvironmentBindings, WorkerI18nServices, WorkerI18nLimits, WorkerStandardLibraryLimits, WorkerNumericLimits, bWithResult](
					        std::shared_ptr<std::atomic_bool> Cancellation, std::string& OutError) -> bool
					{
						const auto CloseResult = [&]()
						{
							if (ResultChannel)
							{
								ResultChannel->Close();
							}
						};
						if (TargetIndex >= SharedModule->Functions.size() || SharedModule->Functions[TargetIndex].Name != TargetName)
						{
							OutError = "callable task target changed before execution";
							CloseResult();
							return false;
						}
						std::ostringstream DiscardOut;
						std::istringstream EmptyIn;
						std::ostringstream DiscardErr;
						VeroScriptVm WorkerVm(DiscardOut, EmptyIn, DiscardErr);
						WorkerVm.SetMemoryContext(WorkerMemoryParent->CreateWorker(), true);
						if (!WorkerVm.SetModuleEnvironment(WorkerModuleEnvironment, OutError, WorkerUseEnvironmentBindings)) return false;
						WorkerVm.SetMemoryHostBindings(WorkerMemoryBindings);
						WorkerVm.SetI18nServices(WorkerI18nServices, WorkerI18nLimits);
						WorkerVm.SetStandardLibraryLimits(WorkerStandardLibraryLimits);
						WorkerVm.SetNumericLimits(WorkerNumericLimits);
						WorkerVm.SetExecutionBackend(WorkerBackend);
						auto TaskJitPolicy = WorkerJitPolicy;
						TaskJitPolicy.bReuseSessionCode = false;
						WorkerVm.SetJitPolicy(TaskJitPolicy);
						if (!WorkerVm.SetVmBackendFactory(WorkerVmBackendFactory, OutError) || !WorkerVm.SetJitBackendFactory(WorkerJitBackendFactory, OutError) || !WorkerVm.SetJitProgramOwner(SharedModule, OutError))
						{
							CloseResult();
							return false;
						}
						WorkerVm.SetMaxCallDepth(WorkerMaxCallDepth);
						WorkerVm.SetExecutionLimits(WorkerExecutionLimits);
						WorkerVm.SetExecutionControl(WorkerExecutionControl);
						WorkerVm.SetCapabilities(WorkerCapabilities);
						WorkerVm.SetInstanceCallInterceptor(WorkerInterceptor);
						WorkerVm.SetMutationCallback(WorkerMutationCallback);
						WorkerVm.SetProgramGeneration(WorkerProgramGeneration);
						WorkerVm.SetWorkerCancellation(std::move(Cancellation));
						FValue Result;
						const std::vector<FNativeFunction>* Natives =
						    SharedNatives ? SharedNatives.get() : nullptr;
						if (!WorkerVm.ExecuteFunction(
						        *SharedModule, TargetIndex, WorkerArguments,
						        Natives, bWithResult ? &Result : nullptr,
						        &WorkerCaptures))
						{
							CloseResult();
							const FScriptError& Error = WorkerVm.GetError();
							std::ostringstream Formatted;
							if (!Error.Location.FileLabel.empty())
							{
								Formatted << Error.Location.FileLabel << ':'
								          << Error.Location.Line << ':'
								          << Error.Location.Column << ": ";
							}
							Formatted << (Error.Message.empty()
							        ? "callable task failed"
							        : Error.Message);
							OutError = Formatted.str();
							return false;
						}
						if (WorkerVm.WasExitRequested())
						{
							CloseResult();
							OutError = "callable task called exit(" + std::to_string(WorkerVm.GetRequestedExitCode()) + ')';
							return false;
						}
						if (bWithResult)
						{
							std::string SendError;
							if (!Concurrent::IsChannelPayload(Result) || !ResultChannel->Send(std::move(Result), SendError))
							{
								if (!ResultChannel->IsClosed())
								{
									OutError = SendError.empty()
									    ? "callable task result could not be delivered"
									    : SendError;
									CloseResult();
									return false;
								}
							}
							CloseResult();
						}
						return true;
					});
					if (TaskId < 0)
					{
						if (ResultChannel)
						{
							ResultChannel->Close();
						}
						ReportErrorId("diag.failed_to_spawn_task_thread", {});
						return false;
					}
					if (bWithResult)
					{
						TypedState->Id = TaskId;
						TypedState->Ticket = SpawnedTasks.RetainTask(TaskId);
						std::atomic_store(&ResultChannel->TypedTask, TypedState);
						TaskObject->Fields[TaskIdField] = TaskId;
						TaskObject->Fields[ResultField] = ResultChannel;
						Push(TaskObject);
					}
					else
					{
						Push(TaskId);
					}
					return true;
				}
			case EBuiltinId::Spawn:
			case EBuiltinId::SpawnResult:
				{
					{
						const bool bCloseChannelOnExit =
						    Builtin == EBuiltinId::SpawnResult;
						if (!ActiveModule)
						{
							ReportError("__spawn requires an active module");
							return false;
						}
						if (!Runtime::IsStringValue(Arguments[0]))
						{
							ReportError("__spawn expects (string, channel<T>)");
							return false;
						}
						const auto* ChannelHandle = std::get_if<FChannelHandle>(&Arguments[1]);
						if (!ChannelHandle || !*ChannelHandle)
						{
							ReportError("__spawn expects (string, channel<T>)");
							return false;
						}
						const std::string& FunctionName = std::get<std::string>(Arguments[0]);
						std::int32_t FunctionIndex = -1;
						const std::vector<std::string> ReferenceModules = GetSpawnReferenceModules();
						{
							const auto It = ActiveModule->FunctionIndices.find(FunctionName);
							if (It != ActiveModule->FunctionIndices.end())
							{
								FunctionIndex = static_cast<std::int32_t>(It->second);
							}
							else
							{
								// Free functions are keyed as `name#fn#…` (and private as `mod\x1Fname#fn#…`).
								// Spawn takes the unmangled entry name; resolve uniquely by leaf basename
								// using a generation-bound index so hot spawns do not scan unrelated functions.
								if (SpawnNameIndexModule != ActiveModule ||
								    SpawnNameIndexGeneration != ProgramGeneration ||
								    SpawnNameIndexOwner.lock() != ProgramOwner)
								{
									SpawnNameIndex.clear();
									SpawnNameIndex.reserve(ActiveModule->Functions.size());
									for (std::size_t Index = 0; Index < ActiveModule->Functions.size(); ++Index)
									{
										const std::string& LinkageName = ActiveModule->Functions[Index].Name;
										const std::size_t IdentityStart = FindLinkageIdentityStart(LinkageName);
										const std::size_t Signature = FindFunctionSignatureMarker(LinkageName);
										std::string_view Leaf = std::string_view(LinkageName).substr(
										    IdentityStart,
										    (Signature == std::string_view::npos ? LinkageName.size() : Signature) - IdentityStart);
										const std::size_t Generic = Leaf.find('#');
										if (Generic != std::string_view::npos)
										{
											Leaf = Leaf.substr(0, Generic);
										}
										const std::size_t Sep = LinkageName.find('\x1F');
										FSpawnLeafCandidate Candidate;
										Candidate.FunctionIndex = static_cast<std::uint16_t>(Index);
										if (Sep != std::string::npos)
										{
											Candidate.OwnerModule = LinkageName.substr(0, Sep);
										}
										SpawnNameIndex[std::string(Leaf)].push_back(std::move(Candidate));
									}
									SpawnNameIndexModule = ActiveModule;
									SpawnNameIndexGeneration = ProgramGeneration;
									SpawnNameIndexOwner = ProgramOwner;
								}
								std::vector<std::size_t> Matches;
								if (const auto CandidateIt = SpawnNameIndex.find(FunctionName);
								    CandidateIt != SpawnNameIndex.end())
								{
									for (const FSpawnLeafCandidate& Candidate : CandidateIt->second)
									{
										if (!Candidate.OwnerModule.empty())
										{
											bool bVisible = false;
											for (const std::string& RefModule : ReferenceModules)
											{
												if (RefModule == Candidate.OwnerModule)
												{
													bVisible = true;
													break;
												}
											}
											if (!bVisible)
											{
												continue;
											}
										}
										Matches.push_back(Candidate.FunctionIndex);
									}
								}
								if (Matches.size() == 1)
								{
									FunctionIndex = static_cast<std::int32_t>(Matches.front());
								}
								else if (Matches.size() > 1)
								{
									ReportError(
									    "spawn target is ambiguous (multiple overloads): " + FunctionName);
									return false;
								}
							}
						}
						if (FunctionIndex < 0)
						{
							ReportErrorId("diag.spawn_target_not_found", {}, {FunctionName});
							return false;
						}
						const FBytecodeFunction& Target =
						    ActiveModule->Functions[static_cast<std::size_t>(FunctionIndex)];
						if (Target.ParamCount != 1)
						{
							ReportErrorId(
							    "diag.spawn_target_must_take_exactly_one_channel_parameter",
							    {},
							    {FunctionName});
							return false;
						}
						if (!Target.bReturnsVoid)
						{
							ReportErrorId("diag.spawn_target_must_return_void", {}, {FunctionName});
							return false;
						}
						if (Target.ClosureTypeName.empty())
						{
							ReportErrorId(
							    "diag.spawn_target_must_take_exactly_one_channel_parameter",
							    {},
							    {FunctionName});
							return false;
						}
						{
							std::vector<std::string> ParamTypes;
							std::string ReturnType;
							if (!Runtime::ParseFunctionType(Target.ClosureTypeName, ParamTypes, ReturnType) || ParamTypes.size() != 1 || !Runtime::IsChannelTypeName(ParamTypes[0]))
							{
								ReportErrorId(
								    "diag.spawn_target_must_take_exactly_one_channel_parameter",
								    {},
								    {FunctionName});
								return false;
							}
							std::string ActualChannelType;
							std::string ActualElementType;
							(*ChannelHandle)->GetTypeNames(ActualChannelType, ActualElementType);
							if (ActualChannelType.empty() || !NativeElementTypeNamesEqual(ActualChannelType, ParamTypes[0]))
							{
								ReportErrorId(
								    "diag.spawn_channel_type_mismatch",
								    {},
								    {FunctionName, ParamTypes[0], ActualChannelType});
								return false;
							}
						}

						std::shared_ptr<const FBytecodeModule> SharedModule;
						if (JitProgramOwner && JitProgramOwner.get() == ActiveModule)
						{
							SharedModule = JitProgramOwner;
						}
						else if (WorkerModuleSnapshot &&
						    WorkerModuleSnapshotSource == ActiveModule &&
						    WorkerModuleSnapshotGeneration == ProgramGeneration &&
						    WorkerModuleSnapshotOwner.lock() == ProgramOwner)
						{
							SharedModule = WorkerModuleSnapshot;
						}
						else
						{
							WorkerModuleSnapshot = std::make_shared<FBytecodeModule>(*ActiveModule);
							WorkerModuleSnapshotSource = ActiveModule;
							WorkerModuleSnapshotGeneration = ProgramGeneration;
							WorkerModuleSnapshotOwner = ProgramOwner;
							SharedModule = WorkerModuleSnapshot;
						}
						const FChannelHandle SharedChannel = *ChannelHandle;
						if (bCloseChannelOnExit && (SharedChannel->GetRole() != FChannel::ERole::Ordinary || std::atomic_load(&SharedChannel->TypedTask)))
						{
							ReportError("result tasks require a fresh ordinary channel");
							return false;
						}
						auto TypedState = bCloseChannelOnExit ? std::make_shared<Concurrent::FTypedTaskState>() : nullptr;
						if (TypedState)
						{
							TypedState->Executor = Executor->Identity();
							TypedState->ProgramOwner = ProgramOwner;
							TypedState->Generation = ProgramGeneration;
							std::string ChannelType;
							SharedChannel->GetTypeNames(ChannelType, TypedState->ElementType);
						}
						const std::uint16_t TargetIndex = static_cast<std::uint16_t>(FunctionIndex);
						std::shared_ptr<const std::vector<FNativeFunction>> SharedNatives(SharedModule, ActiveNatives);
						if (ActiveNatives && ActiveNatives != &StandardLibrary::GetBindingCatalog().GetNativeFunctions())
						{
							if (WorkerNativesSnapshot &&
							    WorkerNativesSnapshotSource == ActiveNatives &&
							    WorkerNativesSnapshotGeneration == ProgramGeneration &&
							    WorkerNativesSnapshotBindingsGeneration == JitNativeBindingsGeneration &&
							    WorkerNativesSnapshot->size() == ActiveNatives->size())
							{
								SharedNatives = WorkerNativesSnapshot;
							}
							else
							{
								WorkerNativesSnapshot = std::make_shared<const std::vector<FNativeFunction>>(*ActiveNatives);
								WorkerNativesSnapshotSource = ActiveNatives;
								WorkerNativesSnapshotGeneration = ProgramGeneration;
								WorkerNativesSnapshotBindingsGeneration = JitNativeBindingsGeneration;
								SharedNatives = WorkerNativesSnapshot;
							}
						}
						const EExecutionBackend WorkerBackend = RequestedExecutionBackend;
						const FJitPolicy WorkerJitPolicy = JitPolicy;
						const auto WorkerJitBackendFactory = JitBackendFactory;
						const auto WorkerVmBackendFactory = VmExecutionDomain->GetFactory();
						const std::size_t WorkerMaxCallDepth = CallDepthLimit;
						const FExecutionLimits WorkerExecutionLimits = ExecutionLimits;
						const std::shared_ptr<FExecutionControl> WorkerExecutionControl = ExecutionControl;
						const FScriptCapabilities WorkerCapabilities = Capabilities;
						const auto WorkerI18nServices = I18nServices;
						const auto WorkerI18nLimits = I18nLimits;
						const auto WorkerStandardLibraryLimits = StandardLibraryLimits;
						const auto WorkerNumericLimits = NumericLimits;
						(void)GetMemoryContext();
						const auto WorkerMemoryParent = MemoryContext;
						const auto WorkerModuleEnvironment = ModuleEnvironment;
						const bool WorkerUseEnvironmentBindings = bUseEnvironmentBindings;
						const auto* WorkerMemoryBindings = MemoryBindings;
						const FInstanceCallInterceptor WorkerInterceptor = InstanceCallInterceptor;
						const FMutationCallback WorkerMutationCallback = GetMutationCallback();
						const std::uint64_t WorkerProgramGeneration = ProgramGeneration;
						const std::int32_t TaskId = SpawnedTasks.Spawn(
						    [SharedModule, SharedChannel, TargetIndex, SharedNatives, WorkerBackend,
						        WorkerJitPolicy, WorkerJitBackendFactory, WorkerVmBackendFactory,

						        WorkerMaxCallDepth, WorkerExecutionLimits, WorkerExecutionControl,
						        WorkerCapabilities, WorkerMemoryParent, WorkerMemoryBindings, WorkerInterceptor,
						        WorkerMutationCallback,
						        WorkerProgramGeneration, WorkerModuleEnvironment, WorkerUseEnvironmentBindings, WorkerI18nServices, WorkerI18nLimits, WorkerStandardLibraryLimits, WorkerNumericLimits,
						        bCloseChannelOnExit](std::shared_ptr<std::atomic_bool> WorkerCancellation,
						        std::string& OutError) -> bool
						{
							const auto CloseResultChannel = [&]()
							{
								if (bCloseChannelOnExit && SharedChannel)
								{
									SharedChannel->Close();
								}
							};
							std::ostringstream DiscardOut;
							std::istringstream EmptyIn;
							std::ostringstream DiscardErr;
							VeroScriptVm WorkerVm(DiscardOut, EmptyIn, DiscardErr);
							WorkerVm.SetMemoryContext(WorkerMemoryParent->CreateWorker(), true);
							if (!WorkerVm.SetModuleEnvironment(WorkerModuleEnvironment, OutError, WorkerUseEnvironmentBindings)) return false;
							WorkerVm.SetMemoryHostBindings(WorkerMemoryBindings);
							WorkerVm.SetExecutionBackend(WorkerBackend);
							WorkerVm.SetI18nServices(WorkerI18nServices, WorkerI18nLimits);
							WorkerVm.SetStandardLibraryLimits(WorkerStandardLibraryLimits);
							WorkerVm.SetNumericLimits(WorkerNumericLimits);
							auto TaskJitPolicy = WorkerJitPolicy;
							TaskJitPolicy.bReuseSessionCode = false;
							WorkerVm.SetJitPolicy(TaskJitPolicy);
							if (!WorkerVm.SetVmBackendFactory(WorkerVmBackendFactory, OutError) || !WorkerVm.SetJitBackendFactory(WorkerJitBackendFactory, OutError) ||
							    !WorkerVm.SetJitProgramOwner(SharedModule, OutError))
							{
								CloseResultChannel();
								return false;
							}
							WorkerVm.SetMaxCallDepth(WorkerMaxCallDepth);
							WorkerVm.SetExecutionLimits(WorkerExecutionLimits);
							WorkerVm.SetExecutionControl(WorkerExecutionControl);
							WorkerVm.SetCapabilities(WorkerCapabilities);
							WorkerVm.SetInstanceCallInterceptor(WorkerInterceptor);
							WorkerVm.SetMutationCallback(WorkerMutationCallback);
							WorkerVm.SetProgramGeneration(WorkerProgramGeneration);
							WorkerVm.SetWorkerCancellation(std::move(WorkerCancellation));
							const std::vector<FNativeFunction>* const NativesPtr =
							    SharedNatives ? SharedNatives.get() : nullptr;
							if (!WorkerVm.ExecuteFunction(
							        *SharedModule, TargetIndex, {SharedChannel}, NativesPtr))
							{
								CloseResultChannel();
								const FScriptError& WorkerError = WorkerVm.GetError();
								std::ostringstream Formatted;
								if (!WorkerError.Location.FileLabel.empty())
								{
									Formatted << WorkerError.Location.FileLabel << ':'
									          << WorkerError.Location.Line << ':'
									          << WorkerError.Location.Column << ": ";
								}
								Formatted << (WorkerError.Message.empty() ? "spawned task failed"
								                                          : WorkerError.Message);
								OutError = Formatted.str();
								return false;
							}
							if (WorkerVm.WasExitRequested())
							{
								CloseResultChannel();
								OutError = "spawned task called exit(" +
								    std::to_string(WorkerVm.GetRequestedExitCode()) + ")";
								return false;
							}
							CloseResultChannel();
							return true;
						});
						if (TaskId < 0)
						{
							ReportErrorId("diag.failed_to_spawn_task_thread", {});
							return false;
						}
						if (TypedState)
						{
							TypedState->Id = TaskId;
							TypedState->Ticket = SpawnedTasks.RetainTask(TaskId);
							std::atomic_store(&SharedChannel->TypedTask, TypedState);
						}
						SpawnTaskChannels[TaskId] = SharedChannel;
						Push(TaskId);
					}
					return true;
				}
			case EBuiltinId::JoinTask:
				{
					{
						const auto* TaskIdValue = std::get_if<std::int32_t>(&Arguments[0]);
						if (!TaskIdValue)
						{
							ReportErrorId("diag.join_task_expects_int_task_id");
							return false;
						}
						std::string JoinError;
						bool bTimedOut = false;
						const std::int64_t TimeoutMs = ResolveJoinTimeoutMs();
						bool bJoined = false;
						if (!HasExecutionGovernance())
						{
							bJoined = SpawnedTasks.Join(
							    *TaskIdValue, JoinError, &bTimedOut, TimeoutMs);
						}
						else
						{
							const auto WaitDeadline = MakeSaturatingWaitDeadline(TimeoutMs);
							for (;;)
							{
								const auto Remaining = std::max<std::int64_t>(
								    0,
								    std::chrono::duration_cast<std::chrono::milliseconds>(
								        WaitDeadline - std::chrono::steady_clock::now())
								        .count());
								const std::int64_t Slice = std::min<std::int64_t>(10, Remaining);
								bJoined = SpawnedTasks.Join(
								    *TaskIdValue, JoinError, &bTimedOut, Slice);
								if (bJoined || !bTimedOut || Slice == 0)
								{
									break;
								}
								if (!CheckExecutionGovernance())
								{
									return false;
								}
							}
						}
						if (!bJoined)
						{
							if (bTimedOut)
							{
								// Unblock only this worker's channel (not every live channel).
								const auto ChannelIt = SpawnTaskChannels.find(*TaskIdValue);
								if (ChannelIt != SpawnTaskChannels.end() && ChannelIt->second)
								{
									ChannelIt->second->Close();
								}
								std::string GraceError;
								bool bGraceTimedOut = false;
								(void)SpawnedTasks.Join(
								    *TaskIdValue,
								    GraceError,
								    &bGraceTimedOut,
								    JoinTimeoutGraceMs);
								// Cancellation is cooperative. Keep ownership even when the grace
								// period elapses: detaching here could let a worker invoke copied
								// native callbacks after the owning Session has been destroyed.
								SpawnTaskChannels.erase(*TaskIdValue);
								ReportErrorId("diag.join_task_timed_out");
								return false;
							}
							if (JoinError.empty())
							{
								ReportErrorId("diag.join_task_failed");
							}
							else
							{
								ReportError(std::move(JoinError));
							}
							return false;
						}
						SpawnTaskChannels.erase(*TaskIdValue);
					}
					return true;
				}
			case EBuiltinId::JoinTaskFor:
				{
					{
						const auto* TaskIdValue = std::get_if<std::int32_t>(&Arguments[0]);
						const auto* TimeoutValue = std::get_if<std::int32_t>(&Arguments[1]);
						if (!TaskIdValue || !TimeoutValue || *TimeoutValue < 0)
						{
							ReportError("task await timeout expects (int task_id, non-negative int timeout_ms)");
							return false;
						}
						std::string JoinError;
						bool bTimedOut = false;
						bool bJoined = false;
						if (!HasExecutionGovernance())
						{
							bJoined = SpawnedTasks.Join(
							    *TaskIdValue, JoinError, &bTimedOut, *TimeoutValue);
						}
						else
						{
							const auto WaitDeadline = MakeSaturatingWaitDeadline(*TimeoutValue);
							for (;;)
							{
								const auto Remaining = std::max<std::int64_t>(
								    0,
								    std::chrono::duration_cast<std::chrono::milliseconds>(
								        WaitDeadline - std::chrono::steady_clock::now())
								        .count());
								const std::int64_t Slice = std::min<std::int64_t>(10, Remaining);
								bJoined = SpawnedTasks.Join(
								    *TaskIdValue, JoinError, &bTimedOut, Slice);
								if (bJoined || !bTimedOut || Slice == 0)
								{
									break;
								}
								if (!CheckExecutionGovernance())
								{
									return false;
								}
							}
						}
						if (!bJoined)
						{
							if (bTimedOut)
							{
								Push(false);
								return true;
							}
							ReportError(JoinError.empty()
							        ? "spawned task failed"
							        : std::move(JoinError));
							return false;
						}
						SpawnTaskChannels.erase(*TaskIdValue);
						Push(true);
					}
					return true;
				}
			case EBuiltinId::TaskDone:
				{
					{
						const auto* TaskIdValue = std::get_if<std::int32_t>(&Arguments[0]);
						if (!TaskIdValue)
						{
							ReportError("task done query expects int task id");
							return false;
						}
						bool bFinished = false;
						std::string QueryError;
						if (!SpawnedTasks.IsFinished(*TaskIdValue, bFinished, QueryError))
						{
							ReportError(std::move(QueryError));
							return false;
						}
						Push(bFinished);
					}
					return true;
				}
			case EBuiltinId::CancelRequested:
				{
					Push(WorkerCancellation && WorkerCancellation->load(std::memory_order_acquire));
					return true;
				}
			case EBuiltinId::CancelTask:
				{
					{
						const auto* TaskIdValue = std::get_if<std::int32_t>(&Arguments[0]);
						if (!TaskIdValue)
						{
							ReportError("__cancel_task expects int task id");
							return false;
						}
						SpawnedTasks.RequestCancel(*TaskIdValue);
						const auto ChannelIt = SpawnTaskChannels.find(*TaskIdValue);
						if (ChannelIt != SpawnTaskChannels.end() && ChannelIt->second)
						{
							ChannelIt->second->Close();
						}
						std::string CancelJoinError;
						bool bCancelTimedOut = false;
						(void)SpawnedTasks.Join(
						    *TaskIdValue,
						    CancelJoinError,
						    &bCancelTimedOut,
						    JoinTimeoutGraceMs);
						// Cancellation is cooperative. A worker that ignores its channel is
						// retained and joined during VM cleanup so host callback/user-data
						// lifetimes can never be crossed by a detached script worker.
						(void)bCancelTimedOut;
						SpawnTaskChannels.erase(*TaskIdValue);
					}
					return true;
				}
