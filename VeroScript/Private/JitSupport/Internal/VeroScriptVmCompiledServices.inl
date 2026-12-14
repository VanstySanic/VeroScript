// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

		ICompiledFunctionServices* GetCompiledFunctionServices() noexcept override
		{
			return this;
		}

		bool QueryControlledScalarBudget(FControlledScalarBudget& OutBudget) const noexcept override
		{
			OutBudget = {};
			if (bCompiledActive || HasError() || HasPendingControlTransfer() ||
			    Vm.ExternalExecutionCheck || Vm.Debugger || Vm.MutationCallback ||
			    Vm.InstanceCallInterceptor || Vm.ExecutionCleanup || Vm.RequiresReset() ||
			    !Vm.ActiveModule || InvocationFunctionIndex >= Vm.ActiveModule->Functions.size())
			{
				return false;
			}
			const auto& Function = Vm.ActiveModule->Functions[InvocationFunctionIndex];
			if (Function.bReturnsRef || BytecodeFunctionHasRefParams(Function) ||
			    !Function.ExceptionRegions.empty() || Function.bUsesLocalStaticStorage ||
			    !Function.Captures.empty())
			{
				return false;
			}
			if (Vm.OperandStack.size() > Vm.MaxOperandStackDepth ||
			    Vm.MaxOperandStackDepth - Vm.OperandStack.size() < 32u)
			{
				return false;
			}
			const std::uint64_t Limit = Vm.ExecutionLimits.MaxInstructions;
			const std::uint64_t Executed = Vm.ExecutionGovernance.ExecutedInstructions;
			OutBudget.bHasInstructionLimit = (Limit != 0);
			if (Limit != 0)
			{
				OutBudget.RemainingInstructions = (Executed >= Limit) ? 0u : (Limit - Executed);
			}
			else
			{
				OutBudget.RemainingInstructions = std::numeric_limits<std::uint64_t>::max();
			}
			const bool bHasDeadline =
			    Vm.ExecutionGovernance.Deadline != std::chrono::steady_clock::time_point::max() ||
			    Vm.ExternalExecutionDeadline != std::chrono::steady_clock::time_point::max();
			OutBudget.bHasPolling = (Vm.ExecutionControl != nullptr) || bHasDeadline;
			OutBudget.bCanEnter = true;
			return true;
		}

		void CommitControlledScalarWork(const std::uint64_t Units) noexcept override
		{
			if (Units == 0) return;
			const std::uint64_t MaxU64 = std::numeric_limits<std::uint64_t>::max();
			if (Units > MaxU64 - Vm.ExecutionGovernance.ExecutedInstructions)
			{
				Vm.ExecutionGovernance.ExecutedInstructions = MaxU64;
			}
			else
			{
				Vm.ExecutionGovernance.ExecutedInstructions += Units;
			}
		}

		void SetControlledScalarActiveOffset(const std::size_t InstructionOffset) noexcept override
		{
			if (!bCompiledActive || Vm.Frames.empty() || !Vm.Frames.back().Function) return;
			if (InstructionOffset < Vm.Frames.back().Function->Code.size())
			{
				Vm.ActiveInstructionStart = InstructionOffset;
				Vm.Frames.back().LastInstructionOffset = InstructionOffset;
			}
		}

		void ReportControlledScalarErrorAt(const std::size_t InstructionOffset,
		    const std::string_view ErrorId, const bool bBeginCleanup) noexcept override
		{
			(void)Guard([&]()
			{
				SetControlledScalarActiveOffset(InstructionOffset);
				if (!Vm.bHasError)
				{
					Vm.ReportErrorId(std::string(ErrorId));
				}
				if (bBeginCleanup)
				{
					Vm.BeginExecutionCleanup();
				}
				return false;
			});
		}

		bool CompleteControlledScalarReturn(FJitCallContext& Context,
		    const bool bReturnsVoid, const std::int32_t Value) noexcept override
		{
			return Guard([&]()
			{
				if (!bCompiledActive || CompiledContext != &Context || HasError() || HasPendingControlTransfer())
				{
					return false;
				}
				if (!bReturnsVoid)
				{
					Context.ReturnValue = Value;
					Context.bHasReturn = true;
				}
				bCompiledReturned = true;
				return true;
			});
		}

		bool EnableScalarBlocks() noexcept override
		{
			return Guard([&]()
			{
				if (bCompiledActive || Vm.ExternalExecutionCheck || Vm.Debugger || Vm.MutationCallback || !Vm.ActiveModule || InvocationFunctionIndex >= Vm.ActiveModule->Functions.size())
				{
					return false;
				}
				const auto& Function = Vm.ActiveModule->Functions[InvocationFunctionIndex];
				if (Function.bReturnsRef || BytecodeFunctionHasRefParams(Function) || !Function.ExceptionRegions.empty() || Function.bUsesLocalStaticStorage)
				{
					return false;
				}
				ScalarBlockState = std::make_unique<FScalarBlockState>();
				return true;
			});
		}

		bool Begin(FJitCallContext& Context) noexcept override
		{
			return Guard([&]()
			{
				if (bCompiledActive || !Context.bEntered || Context.FunctionIndex != InvocationFunctionIndex)
				{
					ReportError("invalid compiled function activation");
					return false;
				}
				CompiledFrameBase = Vm.Frames.size();
				CompiledStackBase = Vm.OperandStack.size();
				CompiledContext = &Context;
				bCompiledActive = true;
				bCompiledReturned = false;
				return Enter({Context.FunctionIndex, nullptr}, Context.Arguments, Context.ArgumentCount, Context.Receiver, FrameToken);
			});
		}

		bool Finish(FJitCallContext& Context) noexcept override
		{
			if (!bCompiledActive) return !HasError();
			return Guard([&]()
			{
				if (CompiledContext != &Context)
				{
					ReportError("compiled activation context mismatch");
					return false;
				}
				const bool bReturned = bCompiledReturned && !HasError() && !HasPendingControlTransfer();
				bCompiledActive = false;
				bCompiledReturned = false;
				CompiledContext = nullptr;
				FrameToken = {};
				bool bFinished = true;
				if (bReturned)
				{
					bFinished = Vm.LeaveJitRuntimeFrame(&Vm.ActiveModule->Functions[InvocationFunctionIndex]);
				}
				const bool bDiscarded = Vm.DiscardExecutionAbove(CompiledFrameBase, CompiledStackBase, {});
				return bFinished && bDiscarded;
			});
		}

		int Execute(const std::size_t Offset) noexcept override
		{
			int Result = -1;
			const bool Ok = Guard([&]()
			{
				return ScalarBlockState
				    ? ExecuteScalarInstruction(Offset, Result)
				    : ExecuteInstruction(Offset, Result);
			});
			return Ok && !HasError() && !HasPendingControlTransfer() ? Result : -1;
		}

		bool TryExecuteGlobalLength(const std::size_t LoadOffset, const std::size_t CallOffset,
		    bool& bExecuted, int& Result)
		{
			bExecuted = false;
			if (!bCompiledActive || Vm.Frames.empty() || !Vm.Frames.back().Function ||
			    Vm.OperandStack.size() >= Vm.MaxOperandStackDepth)
			{
				return true;
			}
			const auto& Code = Vm.Frames.back().Function->Code;
			if (LoadOffset >= Code.size() || static_cast<EOpcode>(Code[LoadOffset]) != EOpcode::LoadGlobal ||
			    CallOffset <= LoadOffset || CallOffset - LoadOffset != Bytecode::InstructionSize(EOpcode::LoadGlobal) ||
			    !Runtime::IsUnaryLenCall(Code, CallOffset))
			{
				return true;
			}
			if (!CheckActiveStep(LoadOffset)) return false;
			Vm.Frames.back().InstructionPointer = CallOffset;
			const auto Slot = Bytecode::ReadU16LE(Code.data() + LoadOffset + 1u);
			const auto* Storage = Vm.ResolveGlobalLoad(Slot);
			if (!Storage) return false;
			bExecuted = true;
			std::int64_t Length = 0;
			if (!Runtime::TryGetStringLength(*Storage, Length))
			{
				Vm.Push(*Storage);
				return !HasError() && ExecuteInstruction(CallOffset, Result);
			}

			// Both offsets still belong to this block. Keep the normal active
			// instruction and frame boundaries before publishing the scalar.
			if (!CheckActiveStep(CallOffset)) return false;
			Vm.Frames.back().InstructionPointer = CallOffset + Bytecode::InstructionSize(EOpcode::CallBuiltin);
			Vm.Push(Length);
			Result = 0;
			return !HasError();
		}

		int ExecuteBlock(const FCompiledInstruction* Instructions, const std::size_t Count) noexcept override
		{
			int Result = -1;
			const bool Ok = Guard([&]()
			{
				if (!Instructions || Count == 0) return false;
				for (std::size_t Index = 0; Index < Count; ++Index)
				{
					if (Instructions[Index].Opcode == EOpcode::LoadGlobal && Index + 1u < Count &&
					    Instructions[Index + 1u].Opcode == EOpcode::CallBuiltin && !ScalarBlockState &&
					    !Vm.Debugger && GetRequiredCapabilities() == 0)
					{
						bool bExecuted = false;
						if (!TryExecuteGlobalLength(Instructions[Index].Offset, Instructions[Index + 1u].Offset,
						        bExecuted, Result))
						{
							return false;
						}
						if (bExecuted)
						{
							if (HasError() || HasPendingControlTransfer()) return false;
							if (Result != 0) return true;
							++Index;
							continue;
						}
					}
					const bool StepOk = ScalarBlockState ? ExecuteScalarInstruction(Instructions[Index].Offset, Result)
					                                     : ExecuteInstruction(Instructions[Index].Offset, Result);
					if (!StepOk || HasError() || HasPendingControlTransfer())
					{
						return false;
					}
					if (Result != 0) return true;
				}
				return true;
			});
			return Ok && !HasError() && !HasPendingControlTransfer() ? Result : -1;
		}
