// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptAsmJitControlled.h"
#include "VeroScriptJitAbi.h"
#include "VeroScriptMethodKey.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#if VEROSCRIPT_HAS_ASMJIT
#if VEROSCRIPT_ASMJIT_X64
#include <asmjit/x86.h>
#elif VEROSCRIPT_ASMJIT_A64
#include <asmjit/a64.h>
#endif
#endif

namespace VeroScript::AsmJit
{
	#if VEROSCRIPT_HAS_ASMJIT && (VEROSCRIPT_ASMJIT_X64 || VEROSCRIPT_ASMJIT_A64)
	namespace
	{
		enum class EOwnedLoopScan : std::uint8_t { None, Loop, Stopped };

		bool IsRelativeBranch(const EOpcode Opcode) noexcept
		{
			return Opcode == EOpcode::Jmp || Opcode == EOpcode::JmpIfFalse ||
			    Opcode == EOpcode::JmpIfLocalGeImm || Opcode == EOpcode::BeginLocalStatic;
		}

		// This is only a cost hint for a Core-owned immutable program. It proves
		// instruction structure and branch boundaries, never language semantics.
		EOwnedLoopScan ScanUnsupportedOwnedLoop(const FJitCompileRequest& Request,
		    const FBytecodeFunction& Function)
		{
			if (!Request.RequiredGovernance || !Request.Program.Owner ||
				Request.Program.Owner.get() != Request.Program.Module ||
				Function.Code.empty() || Function.Code.size() > 65536u)
			{
				return EOwnedLoopScan::None;
			}
			const auto& Code = Function.Code;
			std::vector<std::uint8_t> Boundaries(Code.size() + 1u, 0);
			std::size_t Instructions = 0;
			for (std::size_t Offset = 0; Offset < Code.size();)
			{
				if ((Instructions++ & 255u) == 0 && !Request.ExecutionCheck.Poll()) return EOwnedLoopScan::Stopped;
				if (Code[Offset] > static_cast<std::uint8_t>(EOpcode::GetIndexPathRef)) return EOwnedLoopScan::None;
				const auto Size = Bytecode::InstructionSize(static_cast<EOpcode>(Code[Offset]));
				if (!Size || Size > Code.size() - Offset) return EOwnedLoopScan::None;
				Boundaries[Offset] = 1;
				Offset += Size;
			}
			Boundaries.back() = 1;
			bool HasLoop = false;
			for (std::size_t Offset = 0; Offset < Code.size();)
			{
				if ((Instructions++ & 255u) == 0 && !Request.ExecutionCheck.Poll()) return EOwnedLoopScan::Stopped;
				const auto Opcode = static_cast<EOpcode>(Code[Offset]);
				const auto Size = Bytecode::InstructionSize(Opcode);
				if (IsRelativeBranch(Opcode))
				{
					// All four relative branches encode their displacement last.
					const auto Target = static_cast<std::int64_t>(Offset + Size) +
					    Bytecode::ReadI32LE(Code.data() + Offset + Size - 4u);
					if (Target < 0 || static_cast<std::uint64_t>(Target) > Code.size() ||
						!Boundaries[static_cast<std::size_t>(Target)])
					{
						return EOwnedLoopScan::None;
					}
					HasLoop |= static_cast<std::uint64_t>(Target) <= Offset;
				}
				Offset += Size;
			}
			if (!Request.ExecutionCheck.Poll()) return EOwnedLoopScan::Stopped;
			return HasLoop ? EOwnedLoopScan::Loop : EOwnedLoopScan::None;
		}

		bool IsPrimitiveType(const std::string_view Type) noexcept
		{
			return Type == "void" || Type == "bool" || Type == "int" || Type == "uint" ||
			    Type == "int8" || Type == "uint8" || Type == "int16" || Type == "uint16" ||
			    Type == "int64" || Type == "uint64" || Type == "float" || Type == "double";
		}

		bool HasPrimitiveSignature(const FBytecodeFunction& Function) noexcept
		{
			const std::string_view Signature(Function.ClosureTypeName);
			const auto End = Signature.find(')');
			if (Signature.substr(0, 3) != "fn(" || End == Signature.npos || Signature.substr(End, 3) != ")->") return false;
			for (std::size_t Begin = 3; Begin < End;)
			{
				const auto Comma = Signature.find(',', Begin);
				const auto Stop = Comma == Signature.npos || Comma > End ? End : Comma;
				if (!IsPrimitiveType(Signature.substr(Begin, Stop - Begin))) return false;
				Begin = Stop + 1;
			}
			return IsPrimitiveType(Signature.substr(End + 3));
		}

		bool IsShortControlledLeaf(const FBytecodeModule& Module, const FBytecodeFunction& Function,
		    std::size_t& Remaining, const unsigned Depth = 0)
		{
			if (Depth == 4 || Remaining == 0 || Function.LocalCount > 8 || Function.Code.size() > 96 ||
				Function.bUsesLocalStaticStorage || !Function.Captures.empty() || !Function.ExceptionRegions.empty() ||
				BytecodeFunctionHasRefParams(Function) || !HasPrimitiveSignature(Function))
			{
				return false;
			}
			// A short VM-only field initializer can be cheaper too. This is a cost
			// walk, not a native plan or a second semantic validator.
			std::size_t Count = 0;
			for (std::size_t Offset = 0; Offset < Function.Code.size();)
			{
				if (Remaining == 0 || ++Count > 24) return false;
				--Remaining;
				const auto Opcode = static_cast<EOpcode>(Function.Code[Offset]);
				const auto Size = Bytecode::InstructionSize(Opcode);
				if (!Size || Size > Function.Code.size() - Offset) return false;
				switch (Opcode)
				{
				case EOpcode::Nop:
				case EOpcode::ConstI32:
				case EOpcode::ConstF64:
				case EOpcode::ConstBool:
				case EOpcode::ConstNull:
				case EOpcode::LoadLocal:
				case EOpcode::StoreLocal:
				case EOpcode::LoadField:
				case EOpcode::LoadFieldKeep:
				case EOpcode::StoreField:
				case EOpcode::LoadThis:
				case EOpcode::LoadThisField:
				case EOpcode::StoreThisField:
				case EOpcode::IncField:
				case EOpcode::MakeLocalRef:
				case EOpcode::MakeGlobalRef:
				case EOpcode::MakeThisFieldRef:
				case EOpcode::MakeFieldRef:
				case EOpcode::Add:
				case EOpcode::Sub:
				case EOpcode::Mul:
				case EOpcode::Div:
				case EOpcode::Mod:
				case EOpcode::Eq:
				case EOpcode::Ne:
				case EOpcode::Lt:
				case EOpcode::Le:
				case EOpcode::Gt:
				case EOpcode::Ge:
				case EOpcode::Not:
				case EOpcode::Neg:
				case EOpcode::BitNot:
				case EOpcode::BitAnd:
				case EOpcode::BitOr:
				case EOpcode::BitXor:
				case EOpcode::Shl:
				case EOpcode::Shr:
				case EOpcode::Dup:
				case EOpcode::Pop:
				case EOpcode::IncLocal:
				case EOpcode::AddLocalImm:
				case EOpcode::AddLocalLocal:
					{
						break;
					}
				case EOpcode::InitializeThisField:
					{
						if (!Function.bIsMethod || Function.OwnerTypeIndex >= Module.Types.size()) return false;
						const auto Name = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
						if (Name >= Module.StringPool.size()) return false;
						bool Matched = false;
						for (const auto &Field : Module.Types[Function.OwnerTypeIndex].Fields)
						{
							if (Remaining == 0) return false;
							--Remaining;
							if (Field.Name == Module.StringPool[Name])
							{
								Matched = IsPrimitiveType(Field.TypeName);
								break;
							}
						}
						if (!Matched) return false;
						break;
					}
				case EOpcode::Call:
				case EOpcode::CallBoundMethod:
					{
						const auto Target = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
						if (Target >= Module.Functions.size() || !IsShortControlledLeaf(Module, Module.Functions[Target], Remaining, Depth + 1)) return false;
						break;
					}
				case EOpcode::LoadGlobal:
				case EOpcode::StoreGlobal:
					{
						const auto Slot = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
						if (Slot >= Module.GlobalTypeNames.size() || !IsPrimitiveType(Module.GlobalTypeNames[Slot])) return false;
						break;
					}
				case EOpcode::Return:
					return Offset + Size == Function.Code.size();
				default:
					return false;
				}
				Offset += Size;
			}
			return false;
		}

		// Suppression is stronger than choosing the VM for the parent: it affects
		// every descendant. Keep it only for a bounded primitive leaf closure. A
		// heavy, recursive, indirect or host-dependent callee keeps its own dispatch.
		bool CanSuppressNestedControlledCalls(const FJitCompileRequest& Request,
		    const FBytecodeFunction& Function)
		{
			const auto& Module = *Request.Program.Module;
			if (Function.bIsMethod || !Function.Captures.empty() ||
				BytecodeFunctionHasRefParams(Function) || !HasPrimitiveSignature(Function))
			{
				return false;
			}
			std::size_t Remaining = 2048;
			std::array<std::uint16_t, 128> CreatedTypes;
			std::size_t CreatedTypeCount = 0;
			const auto AddType = [&](const std::uint16_t Type)
			{
				if (Type >= Module.Types.size()) return false;
				if (std::find(CreatedTypes.begin(), CreatedTypes.begin() + CreatedTypeCount, Type) !=
					CreatedTypes.begin() + CreatedTypeCount)
				{
					return true;
				}
				if (CreatedTypeCount == CreatedTypes.size()) return false;
				CreatedTypes[CreatedTypeCount++] = Type;
				return true;
			};
			std::size_t Checked = 0;
			for (std::size_t Offset = 0; Offset < Function.Code.size();)
			{
				if ((Checked++ & 255u) == 0 && !Request.ExecutionCheck.Poll()) return false;
				if (Remaining == 0) return false;
				--Remaining;
				const auto Opcode = static_cast<EOpcode>(Function.Code[Offset]);
				const auto Size = Bytecode::InstructionSize(Opcode);
				if (!Size || Size > Function.Code.size() - Offset) return false;
				if (Opcode == EOpcode::Call || Opcode == EOpcode::CallBoundMethod)
				{
					const auto Target = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
					if (Target >= Module.Functions.size() || !IsShortControlledLeaf(Module, Module.Functions[Target], Remaining)) return false;
				}
				else if (Opcode == EOpcode::CallMethod)
				{
					const auto Name = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
					if (Name >= Module.StringPool.size()) return false;
					const auto& Wanted = Module.StringPool[Name];
					bool Matched = false;
					for (const auto& Method : Module.Functions)
					{
						if ((Checked++ & 255u) == 0 && !Request.ExecutionCheck.Poll()) return false;
						if (Remaining == 0) return false;
						--Remaining;
						if (!Method.bIsMethod || !MethodLinkageLeafMatches(Method.Name, Wanted))
						{
							continue;
						}
						Matched = true;
						if (!(Method.bIsAbstract && Method.Code.empty()) && !IsShortControlledLeaf(Module, Method, Remaining)) return false;
					}
					// Container push is a Core operation; matching script overrides
					// were still proved above. Other unresolved receivers are unknown.
					if (!Matched && Wanted != "push") return false;
				}
				else if (Opcode == EOpcode::CallBuiltin)
				{
					const auto Id = static_cast<EBuiltinId>(Function.Code[Offset + 1u]);
					if (Id != EBuiltinId::Len && Id != EBuiltinId::ToInt && Id != EBuiltinId::Print &&
						Id != EBuiltinId::Eprint && Id != EBuiltinId::Assert)
					{
						return false;
					}
				}
				// Fixed-array default factories can call constructors/destructors
				// without a NewObject in this body; their closure is not proved here.
				else if (Opcode == EOpcode::CallNative || Opcode == EOpcode::CallIndirect ||
						 Opcode == EOpcode::CallMemory || Opcode == EOpcode::MakeClosure ||
						 Opcode == EOpcode::CloneStruct || Opcode == EOpcode::DefaultCopyConstruct ||
						 Opcode == EOpcode::NewNativeArray || Opcode == EOpcode::NewUninitializedNativeArray)
				{
					return false;
				}
				else if (Opcode == EOpcode::CloneValueOfType)
				{
					const auto Name = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
					if (Name >= Module.StringPool.size()) return false;
					std::string_view Wanted(Module.StringPool[Name]);
					if (Wanted.size() > 6 && Wanted.substr(0, 6) == "const ")
					{
						Wanted.remove_prefix(6);
					}
					if (Wanted.size() > 6 && Wanted.substr(Wanted.size() - 6) == " const")
					{
						Wanted.remove_suffix(6);
					}
					if (!IsPrimitiveType(Wanted))
					{
						bool Matched = false;
						for (std::size_t Type = 0; Type < Module.Types.size(); ++Type)
						{
							if (Remaining == 0) return false;
							--Remaining;
							if (Module.Types[Type].Name != Wanted)
							{
								continue;
							}
							Matched = Module.Types[Type].Kind == EScriptObjectKind::Class && AddType(static_cast<std::uint16_t>(Type));
							break;
						}
						if (!Matched)
						{
							for (std::size_t InterfaceIndex = 0; InterfaceIndex < Module.Interfaces.size(); ++InterfaceIndex)
							{
								if (Remaining == 0) return false;
								--Remaining;
								if (Module.Interfaces[InterfaceIndex].Name != Wanted)
								{
									continue;
								}
								// Interface handles always reference class instances (never value-copied structs).
								// Prove every concrete implementor type in the module as part of the closure.
								Matched = true;
								for (std::size_t Type = 0; Type < Module.Types.size(); ++Type)
								{
									if (Remaining == 0) return false;
									--Remaining;
									const auto& Impl = Module.Types[Type].ImplementedInterfaceIndices;
									if (std::find(Impl.begin(), Impl.end(), static_cast<std::uint16_t>(InterfaceIndex)) != Impl.end())
									{
										if (Module.Types[Type].Kind != EScriptObjectKind::Class || !AddType(static_cast<std::uint16_t>(Type)))
										{
											return false;
										}
									}
								}
								break;
							}
						}
						if (!Matched) return false;
					}
				}
				else if (Opcode == EOpcode::NewObject || Opcode == EOpcode::NewUninitializedObject)
				{
					if (!AddType(Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u))) return false;
				}
				else if (Opcode == EOpcode::LoadGlobal || Opcode == EOpcode::StoreGlobal)
				{
					const auto Slot = Bytecode::ReadU16LE(Function.Code.data() + Offset + 1u);
					if (Slot >= Module.GlobalTypeNames.size() || !IsPrimitiveType(Module.GlobalTypeNames[Slot])) return false;
				}
				Offset += Size;
			}
			// Only actually constructed types can introduce hidden field/default,
			// base, copy or destructor work. Unrelated declarations are not callees.
			for (std::size_t Index = 0; Index < CreatedTypeCount; ++Index)
			{
				if (!Request.ExecutionCheck.Poll()) return false;
				const auto& Type = Module.Types[CreatedTypes[Index]];
				if (!Type.HostBaseTypeName.empty()) return false;
				for (const auto Base : Type.BaseTypeIndices)
				{
					if (Remaining == 0 || !AddType(Base)) return false;
					--Remaining;
				}
				for (const auto& Field : Type.Fields)
				{
					if (Remaining == 0 || Field.bHasInitCode || !IsPrimitiveType(Field.TypeName)) return false;
					--Remaining;
				}
				for (const auto Target : {Type.CopyConstructorIndex, Type.DestructorFunctionIndex})
				{
					if (Target != 0xFFFF && (Target >= Module.Functions.size() ||
												!IsShortControlledLeaf(Module, Module.Functions[Target], Remaining)))
					{
						return false;
					}
				}
			}
			return true;
		}
		#if VEROSCRIPT_ASMJIT_X64
		enum class EScalarValueKind : std::uint8_t { Unknown = 0, I32, Bool, Null };
		enum class EScalarExitStatus : std::uint32_t
		{
			Completed = 0,
			QuotaExceeded = 1,
			Interrupted = 2,
			DivByZero = 3,
			Overflow = 4,
			QuotaBoundaryInBlock = 5,
		};

		constexpr std::size_t ControlledScalarMaxLocals = 32u;
		constexpr std::size_t ControlledScalarMaxStack = 32u;
		constexpr std::size_t ControlledScalarMaxInstructions = 8192u;
		constexpr std::size_t ControlledScalarMaxBlockInstructions = 64u;
		constexpr std::uint32_t ControlledScalarPollInterval = 256u;

		struct FControlledScalarState
		{
			std::uint64_t RemainingBudget = 0;
			std::uint64_t ExecutedUnits = 0;
			std::uint32_t PollCountdown = ControlledScalarPollInterval;
			std::uint32_t ExitStatus = 0;
			std::uint32_t FaultOffset = 0;
			std::uint32_t FaultBlockIndex = 0;
			std::int32_t ReturnValue = 0;
			std::uint32_t Reserved = 0;
			void* PollContext = nullptr;
			int (*PollFn)(void*) noexcept = nullptr;
			void* BudgetContext = nullptr;
			void (*SetOffsetFn)(void*, std::size_t) noexcept = nullptr;
			std::int32_t Locals[ControlledScalarMaxLocals]{};
			std::int32_t Stack[ControlledScalarMaxStack]{};
		};

		using FControlledScalarEntry = void (*)(FControlledScalarState*) noexcept;

		struct FControlledScalarInst
		{
			std::uint32_t Offset = 0;
			std::uint32_t Target = 0;
			std::uint32_t TargetBlock = 0;
			std::int32_t Imm = 0;
			std::uint16_t Slot0 = 0;
			std::uint16_t Slot1 = 0;
			std::uint8_t EntryDepth = 0;
			std::uint8_t Cost = 1;
			EOpcode Opcode = EOpcode::Nop;
		};

		struct FControlledScalarBlock
		{
			std::uint32_t BeginIndex = 0;
			std::uint32_t Count = 0;
			std::uint32_t BeginOffset = 0;
			std::uint32_t Cost = 0;
			std::uint8_t EntryDepth = 0;
			bool bFallsThroughToSplit = false;
		};

		struct FControlledScalarPlan
		{
			std::vector<FControlledScalarInst> Instructions;
			std::vector<FControlledScalarBlock> Blocks;
			std::uint16_t ParamCount = 0;
			std::uint16_t LocalCount = 0;
			bool bReturnsVoid = false;
			bool bIsMethod = false;
		};

		bool HasPureInt32ScalarSignature(const FBytecodeFunction& Function) noexcept
		{
			const std::string_view Signature(Function.ClosureTypeName);
			const auto End = Signature.find(')');
			if (Signature.substr(0, 3) != "fn(" || End == Signature.npos || Signature.substr(End, 3) != ")->")
			{
				return false;
			}
			std::size_t ParamCount = 0;
			for (std::size_t Begin = 3; Begin < End;)
			{
				const auto Comma = Signature.find(',', Begin);
				const auto Stop = Comma == Signature.npos || Comma > End ? End : Comma;
				if (Signature.substr(Begin, Stop - Begin) != "int") return false;
				++ParamCount;
				Begin = Stop + 1;
			}
			if (ParamCount != Function.ParamCount) return false;
			const auto Ret = Signature.substr(End + 3);
			return Function.bReturnsVoid ? (Ret == "void") : (Ret == "int");
		}

		bool CheckedI32Add(const std::int32_t A, const std::int32_t B, std::int32_t& Out) noexcept
		{
			const std::int64_t R = static_cast<std::int64_t>(A) + static_cast<std::int64_t>(B);
			if (R < std::numeric_limits<std::int32_t>::min() || R > std::numeric_limits<std::int32_t>::max()) return false;
			Out = static_cast<std::int32_t>(R);
			return true;
		}

		bool CheckedI32Sub(const std::int32_t A, const std::int32_t B, std::int32_t& Out) noexcept
		{
			const std::int64_t R = static_cast<std::int64_t>(A) - static_cast<std::int64_t>(B);
			if (R < std::numeric_limits<std::int32_t>::min() || R > std::numeric_limits<std::int32_t>::max()) return false;
			Out = static_cast<std::int32_t>(R);
			return true;
		}

		bool CheckedI32Mul(const std::int32_t A, const std::int32_t B, std::int32_t& Out) noexcept
		{
			const std::int64_t R = static_cast<std::int64_t>(A) * static_cast<std::int64_t>(B);
			if (R < std::numeric_limits<std::int32_t>::min() || R > std::numeric_limits<std::int32_t>::max()) return false;
			Out = static_cast<std::int32_t>(R);
			return true;
		}

		bool TryBuildControlledScalarPlan(const FJitCompileRequest& Request,
		    const FBytecodeFunction& Function, const std::vector<FCompiledInstruction>& Plan,
		    const bool HasLoop, FControlledScalarPlan& OutPlan)
		{
			OutPlan = {};
			if (Request.RequiredGovernance == 0 ||
			    (Request.RequiredGovernance & ExecutionObservationCapability) != 0 ||
			    Function.bReturnsRef || Function.bUsesLocalStaticStorage ||
			    !Function.Captures.empty() || !Function.ExceptionRegions.empty() ||
			    BytecodeFunctionHasRefParams(Function) ||
			    Function.LocalCount > ControlledScalarMaxLocals ||
			    Function.ParamCount > Function.LocalCount ||
			    Plan.empty() || Plan.size() > ControlledScalarMaxInstructions ||
			    (!HasLoop && Plan.size() < ControlledScalarMaxBlockInstructions) ||
			    !HasPureInt32ScalarSignature(Function))
			{
				return false;
			}

			const auto& Module = *Request.Program.Module;
			const auto& Code = Function.Code;
			const auto& Markers = Function.PauseMarkerOffsets;

			// Decode and validate all opcodes in the pure int32/bool local subset.
			std::vector<FControlledScalarInst> Decoded;
			Decoded.reserve(Plan.size());
			std::vector<std::uint32_t> BranchTargets;
			for (std::size_t Index = 0; Index < Plan.size(); ++Index)
			{
				if ((Index & 255u) == 0 && !Request.ExecutionCheck.Poll()) return false;
				const auto& Src = Plan[Index];
				FControlledScalarInst Inst{};
				Inst.Offset = Src.Offset;
				Inst.Target = Src.Target;
				Inst.Opcode = Src.Opcode;
				const bool bPause = Src.Opcode == EOpcode::Nop &&
				    std::binary_search(Markers.begin(), Markers.end(), static_cast<std::size_t>(Src.Offset));
				Inst.Cost = bPause ? 0u : 1u;
				const auto* Bytes = Code.data() + Src.Offset;
				switch (Src.Opcode)
				{
				case EOpcode::Nop:
				case EOpcode::Dup:
				case EOpcode::Pop:
				case EOpcode::Add:
				case EOpcode::Sub:
				case EOpcode::Mul:
				case EOpcode::Div:
				case EOpcode::Mod:
				case EOpcode::Neg:
				case EOpcode::Not:
				case EOpcode::BitNot:
				case EOpcode::BitAnd:
				case EOpcode::BitOr:
				case EOpcode::BitXor:
				case EOpcode::Eq:
				case EOpcode::Ne:
				case EOpcode::Lt:
				case EOpcode::Le:
				case EOpcode::Gt:
				case EOpcode::Ge:
				case EOpcode::Return:
					break;
				case EOpcode::ConstNull:
					if (!Function.bReturnsVoid) return false;
					break;
				case EOpcode::ConstI32:
					{
						const auto ConstIdx = Bytecode::ReadU16LE(Bytes + 1u);
						if (ConstIdx >= Module.Constants.size() ||
						    Module.Constants[ConstIdx].Kind != EConstantKind::I32)
						{
							return false;
						}
						Inst.Imm = Module.Constants[ConstIdx].I32;
						break;
					}
				case EOpcode::ConstBool:
					Inst.Imm = Bytes[1u] != 0 ? 1 : 0;
					break;
				case EOpcode::LoadLocal:
				case EOpcode::StoreLocal:
				case EOpcode::IncLocal:
					Inst.Slot0 = Bytecode::ReadU16LE(Bytes + 1u);
					if (Inst.Slot0 >= Function.LocalCount) return false;
					break;
				case EOpcode::AddLocalImm:
					Inst.Slot0 = Bytecode::ReadU16LE(Bytes + 1u);
					Inst.Imm = Bytecode::ReadI32LE(Bytes + 3u);
					if (Inst.Slot0 >= Function.LocalCount) return false;
					break;
				case EOpcode::AddLocalLocal:
					Inst.Slot0 = Bytecode::ReadU16LE(Bytes + 1u);
					Inst.Slot1 = Bytecode::ReadU16LE(Bytes + 3u);
					if (Inst.Slot0 >= Function.LocalCount || Inst.Slot1 >= Function.LocalCount) return false;
					break;
				case EOpcode::Jmp:
				case EOpcode::JmpIfFalse:
					BranchTargets.push_back(Src.Target);
					break;
				case EOpcode::JmpIfLocalGeImm:
					Inst.Slot0 = Bytecode::ReadU16LE(Bytes + 1u);
					Inst.Imm = Bytecode::ReadI32LE(Bytes + 3u);
					if (Inst.Slot0 >= Function.LocalCount) return false;
					BranchTargets.push_back(Src.Target);
					break;
				case EOpcode::CallBuiltin:
					{
						const auto Id = static_cast<EBuiltinId>(Bytes[1u]);
						if (Bytes[2u] != 1u || Id != EBuiltinId::ToInt) return false;
						break;
					}
				default:
					return false;
				}
				Decoded.push_back(Inst);
			}

			// Map bytecode offset -> instruction index.
			const auto FindInstIndex = [&](const std::uint32_t Offset) -> std::size_t
			{
				const auto It = std::lower_bound(Decoded.begin(), Decoded.end(), Offset,
				    [](const FControlledScalarInst& Item, const std::uint32_t Off)
				{
					return Item.Offset < Off;
				});
				if (It == Decoded.end() || It->Offset != Offset) return Decoded.size();
				return static_cast<std::size_t>(It - Decoded.begin());
			};

			// Static type & stack-depth abstract interpretation across the CFG.
			std::array<EScalarValueKind, ControlledScalarMaxLocals> LocalKinds{};
			LocalKinds.fill(EScalarValueKind::Unknown);
			for (std::uint16_t P = 0; P < Function.ParamCount; ++P)
			{
				LocalKinds[P] = EScalarValueKind::I32;
			}
			struct FStackState
			{
				std::array<EScalarValueKind, ControlledScalarMaxStack> Kinds{};
				std::uint8_t Depth = 0;
				bool bVisited = false;
			};
			std::vector<FStackState> States(Decoded.size());
			std::vector<std::size_t> Worklist;
			Worklist.reserve(Decoded.size());
			States[0].bVisited = true;
			States[0].Depth = 0;
			Worklist.push_back(0);

			const auto Enqueue = [&](const std::size_t NextIndex, const FStackState& NextState) -> bool
			{
				if (NextIndex >= Decoded.size()) return false;
				auto& Target = States[NextIndex];
				if (!Target.bVisited)
				{
					Target = NextState;
					Target.bVisited = true;
					Worklist.push_back(NextIndex);
					return true;
				}
				if (Target.Depth != NextState.Depth) return false;
				for (std::uint8_t K = 0; K < Target.Depth; ++K)
				{
					if (Target.Kinds[K] != NextState.Kinds[K]) return false;
				}
				return true;
			};

			std::size_t VisitedSteps = 0;
			while (!Worklist.empty())
			{
				if ((VisitedSteps++ & 255u) == 0 && !Request.ExecutionCheck.Poll()) return false;
				const std::size_t Idx = Worklist.back();
				Worklist.pop_back();
				auto Cur = States[Idx];
				auto& Inst = Decoded[Idx];
				Inst.EntryDepth = Cur.Depth;

				const auto PushKind = [&](const EScalarValueKind Kind) -> bool
				{
					if (Cur.Depth >= ControlledScalarMaxStack) return false;
					Cur.Kinds[Cur.Depth++] = Kind;
					return true;
				};
				const auto PopKind = [&](EScalarValueKind& OutKind) -> bool
				{
					if (Cur.Depth == 0) return false;
					OutKind = Cur.Kinds[--Cur.Depth];
					return true;
				};

				bool bFallsThrough = true;
				std::size_t BranchIndex = Decoded.size();
				switch (Inst.Opcode)
				{
				case EOpcode::Nop:
					break;
				case EOpcode::ConstI32:
					if (!PushKind(EScalarValueKind::I32)) return false;
					break;
				case EOpcode::ConstBool:
					if (!PushKind(EScalarValueKind::Bool)) return false;
					break;
				case EOpcode::ConstNull:
					if (!PushKind(EScalarValueKind::Null)) return false;
					break;
				case EOpcode::LoadLocal:
					if (LocalKinds[Inst.Slot0] == EScalarValueKind::Unknown)
					{
						LocalKinds[Inst.Slot0] = EScalarValueKind::I32;
					}
					if (!PushKind(LocalKinds[Inst.Slot0])) return false;
					break;
				case EOpcode::StoreLocal:
					{
						EScalarValueKind Val = EScalarValueKind::Unknown;
						if (!PopKind(Val) || (Val != EScalarValueKind::I32 && Val != EScalarValueKind::Bool)) return false;
						if (LocalKinds[Inst.Slot0] == EScalarValueKind::Unknown)
						{
							LocalKinds[Inst.Slot0] = Val;
						}
						else if (LocalKinds[Inst.Slot0] != Val)
						{
							return false;
						}
						break;
					}
				case EOpcode::Dup:
					if (Cur.Depth == 0 || !PushKind(Cur.Kinds[Cur.Depth - 1u])) return false;
					break;
				case EOpcode::Pop:
					{
						EScalarValueKind Ignored = EScalarValueKind::Unknown;
						if (!PopKind(Ignored)) return false;
						break;
					}
				case EOpcode::Add:
				case EOpcode::Sub:
				case EOpcode::Mul:
				case EOpcode::Div:
				case EOpcode::Mod:
				case EOpcode::BitAnd:
				case EOpcode::BitOr:
				case EOpcode::BitXor:
					{
						EScalarValueKind R = EScalarValueKind::Unknown, L = EScalarValueKind::Unknown;
						if (!PopKind(R) || !PopKind(L) || L != EScalarValueKind::I32 || R != EScalarValueKind::I32) return false;
						if (!PushKind(EScalarValueKind::I32)) return false;
						break;
					}
				case EOpcode::Neg:
				case EOpcode::BitNot:
					{
						EScalarValueKind V = EScalarValueKind::Unknown;
						if (!PopKind(V) || V != EScalarValueKind::I32 || !PushKind(EScalarValueKind::I32)) return false;
						break;
					}
				case EOpcode::Not:
					{
						EScalarValueKind V = EScalarValueKind::Unknown;
						if (!PopKind(V) || V != EScalarValueKind::Bool || !PushKind(EScalarValueKind::Bool)) return false;
						break;
					}
				case EOpcode::Eq:
				case EOpcode::Ne:
					{
						EScalarValueKind R = EScalarValueKind::Unknown, L = EScalarValueKind::Unknown;
						if (!PopKind(R) || !PopKind(L) || L != R ||
						    (L != EScalarValueKind::I32 && L != EScalarValueKind::Bool))
						{
							return false;
						}
						if (!PushKind(EScalarValueKind::Bool)) return false;
						break;
					}
				case EOpcode::Lt:
				case EOpcode::Le:
				case EOpcode::Gt:
				case EOpcode::Ge:
					{
						EScalarValueKind R = EScalarValueKind::Unknown, L = EScalarValueKind::Unknown;
						if (!PopKind(R) || !PopKind(L) || L != EScalarValueKind::I32 || R != EScalarValueKind::I32) return false;
						if (!PushKind(EScalarValueKind::Bool)) return false;
						break;
					}
				case EOpcode::IncLocal:
				case EOpcode::AddLocalImm:
					if (LocalKinds[Inst.Slot0] == EScalarValueKind::Unknown) LocalKinds[Inst.Slot0] = EScalarValueKind::I32;
					if (LocalKinds[Inst.Slot0] != EScalarValueKind::I32) return false;
					break;
				case EOpcode::AddLocalLocal:
					if (LocalKinds[Inst.Slot0] == EScalarValueKind::Unknown) LocalKinds[Inst.Slot0] = EScalarValueKind::I32;
					if (LocalKinds[Inst.Slot1] == EScalarValueKind::Unknown) LocalKinds[Inst.Slot1] = EScalarValueKind::I32;
					if (LocalKinds[Inst.Slot0] != EScalarValueKind::I32 || LocalKinds[Inst.Slot1] != EScalarValueKind::I32) return false;
					break;
				case EOpcode::CallBuiltin:
					{
						EScalarValueKind V = EScalarValueKind::Unknown;
						if (!PopKind(V) || (V != EScalarValueKind::I32 && V != EScalarValueKind::Bool) ||
						    !PushKind(EScalarValueKind::I32))
						{
							return false;
						}
						break;
					}
				case EOpcode::Jmp:
					bFallsThrough = false;
					BranchIndex = FindInstIndex(Inst.Target);
					if (BranchIndex >= Decoded.size()) return false;
					break;
				case EOpcode::JmpIfFalse:
					{
						EScalarValueKind V = EScalarValueKind::Unknown;
						if (!PopKind(V) || (V != EScalarValueKind::Bool && V != EScalarValueKind::I32)) return false;
						BranchIndex = FindInstIndex(Inst.Target);
						if (BranchIndex >= Decoded.size()) return false;
						break;
					}
				case EOpcode::JmpIfLocalGeImm:
					if (LocalKinds[Inst.Slot0] == EScalarValueKind::Unknown) LocalKinds[Inst.Slot0] = EScalarValueKind::I32;
					if (LocalKinds[Inst.Slot0] != EScalarValueKind::I32) return false;
					BranchIndex = FindInstIndex(Inst.Target);
					if (BranchIndex >= Decoded.size()) return false;
					break;
				case EOpcode::Return:
					{
						EScalarValueKind V = EScalarValueKind::Unknown;
						if (!PopKind(V) || Cur.Depth != 0) return false;
						if (!Function.bReturnsVoid && V != EScalarValueKind::I32) return false;
						bFallsThrough = false;
						break;
					}
				default:
					return false;
				}

				if (BranchIndex < Decoded.size() && !Enqueue(BranchIndex, Cur)) return false;
				if (bFallsThrough && !Enqueue(Idx + 1u, Cur)) return false;
			}

			// Every reachable instruction is verified; require full reachability for clean block layout.
			for (const auto& S : States)
			{
				if (!S.bVisited) return false;
			}

			// Partition into bounded basic blocks (<= ControlledScalarMaxBlockInstructions each).
			std::sort(BranchTargets.begin(), BranchTargets.end());
			BranchTargets.erase(std::unique(BranchTargets.begin(), BranchTargets.end()), BranchTargets.end());

			std::vector<FControlledScalarBlock> Blocks;
			std::vector<std::uint32_t> InstToBlock(Decoded.size(), 0u);
			for (std::size_t I = 0; I < Decoded.size();)
			{
				const std::uint32_t BlockIdx = static_cast<std::uint32_t>(Blocks.size());
				FControlledScalarBlock Block{};
				Block.BeginIndex = static_cast<std::uint32_t>(I);
				Block.BeginOffset = Decoded[I].Offset;
				Block.EntryDepth = Decoded[I].EntryDepth;
				std::size_t Count = 0;
				std::uint32_t Cost = 0;
				bool bTerminated = false;
				while (I < Decoded.size() && Count < ControlledScalarMaxBlockInstructions)
				{
					if (Count > 0 && std::binary_search(BranchTargets.begin(), BranchTargets.end(), Decoded[I].Offset))
					{
						break;
					}
					InstToBlock[I] = BlockIdx;
					Cost += Decoded[I].Cost;
					const auto Op = Decoded[I].Opcode;
					++Count;
					++I;
					if (Op == EOpcode::Return || Op == EOpcode::Jmp ||
					    Op == EOpcode::JmpIfFalse || Op == EOpcode::JmpIfLocalGeImm)
					{
						bTerminated = true;
						break;
					}
				}
				Block.Count = static_cast<std::uint32_t>(Count);
				Block.Cost = Cost;
				Block.bFallsThroughToSplit = !bTerminated && I < Decoded.size();
				Blocks.push_back(Block);
			}

			for (auto& Inst : Decoded)
			{
				if (Inst.Opcode == EOpcode::Jmp || Inst.Opcode == EOpcode::JmpIfFalse || Inst.Opcode == EOpcode::JmpIfLocalGeImm)
				{
					const auto TargetIdx = FindInstIndex(Inst.Target);
					if (TargetIdx >= Decoded.size()) return false;
					Inst.TargetBlock = InstToBlock[TargetIdx];
				}
			}

			OutPlan.Instructions = std::move(Decoded);
			OutPlan.Blocks = std::move(Blocks);
			OutPlan.ParamCount = Function.ParamCount;
			OutPlan.LocalCount = Function.LocalCount;
			OutPlan.bReturnsVoid = Function.bReturnsVoid;
			OutPlan.bIsMethod = Function.bIsMethod;
			return true;
		}

		int ControlledScalarPollHelper(FControlledScalarState* State, const std::uint32_t Offset) noexcept
		{
			State->PollCountdown = ControlledScalarPollInterval;
			if (State->SetOffsetFn)
			{
				State->SetOffsetFn(State->BudgetContext, Offset);
			}
			if (!State->PollFn || !State->PollFn(State->PollContext))
			{
				State->ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Interrupted);
				State->FaultOffset = Offset;
				return 0;
			}
			return 1;
		}

		// Exact step-by-step C++ finisher when RemainingBudget < Block.Cost.
		// Guarantees 100% exact instruction count, error PC, and arithmetic-vs-quota priority.
		void FinishQuotaBoundaryBlock(const FControlledScalarPlan& Plan, FControlledScalarState& State) noexcept
		{
			if (State.FaultBlockIndex >= Plan.Blocks.size())
			{
				State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::QuotaExceeded);
				return;
			}
			const auto& Block = Plan.Blocks[State.FaultBlockIndex];
			std::size_t Depth = Block.EntryDepth;
			for (std::uint32_t K = 0; K < Block.Count; ++K)
			{
				const auto& Inst = Plan.Instructions[Block.BeginIndex + K];
				if (Inst.Cost != 0)
				{
					if (State.RemainingBudget == 0)
					{
						State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::QuotaExceeded);
						State.FaultOffset = Inst.Offset;
						return;
					}
					--State.RemainingBudget;
					++State.ExecutedUnits;
				}
				switch (Inst.Opcode)
				{
				case EOpcode::Nop:
					break;
				case EOpcode::ConstI32:
				case EOpcode::ConstBool:
					State.Stack[Depth++] = Inst.Imm;
					break;
				case EOpcode::ConstNull:
					State.Stack[Depth++] = 0;
					break;
				case EOpcode::LoadLocal:
					State.Stack[Depth++] = State.Locals[Inst.Slot0];
					break;
				case EOpcode::StoreLocal:
					State.Locals[Inst.Slot0] = State.Stack[--Depth];
					break;
				case EOpcode::Dup:
					State.Stack[Depth] = State.Stack[Depth - 1u];
					++Depth;
					break;
				case EOpcode::Pop:
					--Depth;
					break;
				case EOpcode::Add:
					{
						const std::int32_t R = State.Stack[--Depth];
						const std::int32_t L = State.Stack[Depth - 1u];
						std::int32_t Out = 0;
						if (!CheckedI32Add(L, R, Out))
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Stack[Depth - 1u] = Out;
						break;
					}
				case EOpcode::Sub:
					{
						const std::int32_t R = State.Stack[--Depth];
						const std::int32_t L = State.Stack[Depth - 1u];
						std::int32_t Out = 0;
						if (!CheckedI32Sub(L, R, Out))
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Stack[Depth - 1u] = Out;
						break;
					}
				case EOpcode::Mul:
					{
						const std::int32_t R = State.Stack[--Depth];
						const std::int32_t L = State.Stack[Depth - 1u];
						std::int32_t Out = 0;
						if (!CheckedI32Mul(L, R, Out))
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Stack[Depth - 1u] = Out;
						break;
					}
				case EOpcode::Div:
				case EOpcode::Mod:
					{
						const std::int32_t R = State.Stack[--Depth];
						const std::int32_t L = State.Stack[Depth - 1u];
						if (R == 0)
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::DivByZero);
							State.FaultOffset = Inst.Offset;
							return;
						}
						if (L == std::numeric_limits<std::int32_t>::min() && R == -1)
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Stack[Depth - 1u] = (Inst.Opcode == EOpcode::Div) ? (L / R) : (L % R);
						break;
					}
				case EOpcode::Neg:
					{
						const std::int32_t V = State.Stack[Depth - 1u];
						if (V == std::numeric_limits<std::int32_t>::min())
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Stack[Depth - 1u] = -V;
						break;
					}
				case EOpcode::Not:
					State.Stack[Depth - 1u] = (State.Stack[Depth - 1u] == 0) ? 1 : 0;
					break;
				case EOpcode::BitNot:
					State.Stack[Depth - 1u] = ~State.Stack[Depth - 1u];
					break;
				case EOpcode::BitAnd:
					{
						const std::int32_t R = State.Stack[--Depth];
						State.Stack[Depth - 1u] &= R;
						break;
					}
				case EOpcode::BitOr:
					{
						const std::int32_t R = State.Stack[--Depth];
						State.Stack[Depth - 1u] |= R;
						break;
					}
				case EOpcode::BitXor:
					{
						const std::int32_t R = State.Stack[--Depth];
						State.Stack[Depth - 1u] ^= R;
						break;
					}
				case EOpcode::Eq:
				case EOpcode::Ne:
				case EOpcode::Lt:
				case EOpcode::Le:
				case EOpcode::Gt:
				case EOpcode::Ge:
					{
						const std::int32_t R = State.Stack[--Depth];
						const std::int32_t L = State.Stack[Depth - 1u];
						bool Res = false;
						switch (Inst.Opcode)
						{
						case EOpcode::Eq: Res = L == R; break;
						case EOpcode::Ne: Res = L != R; break;
						case EOpcode::Lt: Res = L < R; break;
						case EOpcode::Le: Res = L <= R; break;
						case EOpcode::Gt: Res = L > R; break;
						case EOpcode::Ge: Res = L >= R; break;
						default: break;
						}
						State.Stack[Depth - 1u] = Res ? 1 : 0;
						break;
					}
				case EOpcode::IncLocal:
					{
						std::int32_t Out = 0;
						if (!CheckedI32Add(State.Locals[Inst.Slot0], 1, Out))
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Locals[Inst.Slot0] = Out;
						break;
					}
				case EOpcode::AddLocalImm:
					{
						std::int32_t Out = 0;
						if (!CheckedI32Add(State.Locals[Inst.Slot0], Inst.Imm, Out))
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Locals[Inst.Slot0] = Out;
						break;
					}
				case EOpcode::AddLocalLocal:
					{
						std::int32_t Out = 0;
						if (!CheckedI32Add(State.Locals[Inst.Slot0], State.Locals[Inst.Slot1], Out))
						{
							State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Overflow);
							State.FaultOffset = Inst.Offset;
							return;
						}
						State.Locals[Inst.Slot0] = Out;
						break;
					}
				case EOpcode::CallBuiltin:
					break;
				case EOpcode::Jmp:
				case EOpcode::JmpIfFalse:
				case EOpcode::JmpIfLocalGeImm:
				case EOpcode::Return:
					break;
				default:
					break;
				}
			}
			State.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::QuotaExceeded);
			State.FaultOffset = Block.BeginOffset;
		}
		#endif
	}
	#endif

	struct FControlledCodeCache::FImpl
	{
		FJitStats Stats;
		std::size_t Executables = 0;
		std::size_t ExecutableMetadata = 0;
		#if VEROSCRIPT_HAS_ASMJIT && (VEROSCRIPT_ASMJIT_X64 || VEROSCRIPT_ASMJIT_A64)
		static asmjit::JitAllocator::CreateParams Parameters()
		{
			asmjit::JitAllocator::CreateParams Result{};
			Result.options = asmjit::JitAllocatorOptions::kUseDualMapping;
			return Result;
		}
		asmjit::JitRuntime Runtime{Parameters()};
		#endif
	};

	FControlledCodeCache::FControlledCodeCache() : Impl(std::make_shared<FImpl>())
	{
	}

	FControlledCodeCache::~FControlledCodeCache() = default;

	EJitCompilationResult FControlledCodeCache::Compile(const FJitCompileRequest& Request, FJitCompileResponse& Response)
	{
		#if VEROSCRIPT_HAS_ASMJIT && (VEROSCRIPT_ASMJIT_X64 || VEROSCRIPT_ASMJIT_A64)
		using namespace asmjit;
		const auto PreferVm = [&]()
		{
			const bool SuppressNested = Request.RequiredGovernance == 0 ||
			    CanSuppressNestedControlledCalls(Request, Request.Program.Module->Functions[Request.FunctionIndex]);
			if (!Request.ExecutionCheck.Poll())
			{
				Response.Reason = "controlled compilation stopped by host";
				return EJitCompilationResult::Failed;
			}
			class FVmPreferred final : public IJitExecutable
			{
			public:
				//~ Begin IJitExecutable Interface
				~FVmPreferred() override
				{
					State->ExecutableMetadata -= sizeof(*this);
				}
				EJitInvocationResult Invoke(FJitCallContext&) const override
				{
					return EJitInvocationResult::NotEntered;
				}
				//~ End IJitExecutable Interface

				explicit FVmPreferred(std::shared_ptr<FImpl> InState) : State(std::move(InState))
				{
					State->ExecutableMetadata += sizeof(*this);
				}

			private:
				std::shared_ptr<FImpl> State;
			};
			auto Artifact = std::make_shared<FJitCompiledFunction>();
			Artifact->Identity = Request.Program.Identity;
			Artifact->ProgramOwner = Request.Program.Owner;
			Artifact->FunctionIndex = Request.FunctionIndex;
			Artifact->GovernanceCapabilities = ControlledExecutionCapabilities | ExecutionObservationCapability;
			Artifact->bPreferVmForExecution = true;
			Artifact->bSuppressNestedBackendOnFallback = SuppressNested;
			Artifact->Executable = std::make_shared<FVmPreferred>(Impl);
			Response.Function = std::move(Artifact);
			Response.Reason.clear();
			return EJitCompilationResult::Ready;
		};
		std::vector<FCompiledInstruction> Plan;
		const auto& Function = Request.Program.Module->Functions[Request.FunctionIndex];
		if (!BuildCompiledFunctionPlan(Function, Plan, Response.Reason, Request.ExecutionCheck))
		{
			if (!Request.ExecutionCheck.Poll()) return EJitCompilationResult::Failed;
			const auto Loop = ScanUnsupportedOwnedLoop(Request, Function);
			if (Loop == EOwnedLoopScan::Stopped)
			{
				Response.Reason = "controlled compilation stopped by host";
				return EJitCompilationResult::Failed;
			}
			return Loop == EOwnedLoopScan::Loop ? PreferVm() : EJitCompilationResult::Unsupported;
		}
		const bool HasLoop = std::any_of(Plan.begin(), Plan.end(), [](const FCompiledInstruction& Instruction)
		{
			return (Instruction.Opcode == EOpcode::Jmp || Instruction.Opcode == EOpcode::JmpIfFalse || Instruction.Opcode == EOpcode::JmpIfLocalGeImm || Instruction.Opcode == EOpcode::BeginLocalStatic) && Instruction.Target <= Instruction.Offset;
		});
		#if VEROSCRIPT_ASMJIT_X64
		{
			FControlledScalarPlan ScalarPlan;
			if (TryBuildControlledScalarPlan(Request, Function, Plan, HasLoop, ScalarPlan))
			{
				if (!(Request.AvailableServices & CompiledInstructionServiceCapability))
				{
					Response.Reason = "Core compiled instruction services are unavailable";
					return EJitCompilationResult::Unsupported;
				}
				if (!Request.AvailableResources.ExecutableBytes)
				{
					Response.Reason = "controlled code budget exhausted";
					return EJitCompilationResult::Deferred;
				}
				const bool bEmitPolling = (Request.RequiredGovernance & ExecutionPollingCapability) != 0;
				const auto PlanOwner = std::make_shared<const FControlledScalarPlan>(std::move(ScalarPlan));
				CodeHolder Code;
				if (Code.init(Impl->Runtime.environment(), Impl->Runtime.cpu_features()) != Error::kOk)
				{
					Response.Reason = "controlled scalar code initialization failed";
					return EJitCompilationResult::Failed;
				}
				struct FScalarErrors final : ErrorHandler
				{
					bool Failed = false;
					void handle_error(Error, const char*, BaseEmitter*) override
					{
						Failed = true;
					}
				} Errors;
				Code.set_error_handler(&Errors);
				x86::Assembler A(&Code);
				using namespace x86;
				#if defined(_WIN32)
				const auto Arg0 = rcx;
				const auto Arg1d = edx;
				constexpr int StackAlloc = 40;
				#else
				const auto Arg0 = rdi;
				const auto Arg1d = esi;
				constexpr int StackAlloc = 8;
				#endif

				const auto LocalOff = [](const std::uint16_t Slot) noexcept -> std::int32_t
				{
					return static_cast<std::int32_t>(offsetof(FControlledScalarState, Locals) + static_cast<std::size_t>(Slot) * sizeof(std::int32_t));
				};
				const auto StackOff = [](const std::size_t Depth) noexcept -> std::int32_t
				{
					return static_cast<std::int32_t>(offsetof(FControlledScalarState, Stack) + Depth * sizeof(std::int32_t));
				};

				std::vector<Label> BlockLabels;
				BlockLabels.reserve(PlanOwner->Blocks.size());
				for (std::size_t B = 0; B < PlanOwner->Blocks.size(); ++B)
				{
					if ((B & 255u) == 0 && !Request.ExecutionCheck.Poll())
					{
						Response.Reason = "controlled scalar compilation stopped by host";
						return EJitCompilationResult::Failed;
					}
					BlockLabels.push_back(A.new_label());
				}
				const Label Done = A.new_label();

				struct FQuotaStub
				{
					Label Target;
					std::uint32_t BlockIdx;
				};
				struct FTrapStub
				{
					Label Target;
					EScalarExitStatus Status;
					std::uint32_t Offset;
					std::uint32_t AdjustSub;
				};
				struct FPollStub
				{
					Label Target;
					std::uint32_t TargetOffset;
					std::uint32_t TargetBlock;
				};
				std::vector<FQuotaStub> QuotaStubs;
				std::vector<FTrapStub> TrapStubs;
				std::vector<FPollStub> PollStubs;

				// Prologue (16-byte stack aligned on both Win64 and SysV x64).
				A.push(rbx);
				A.push(r12);
				A.push(r13);
				A.push(r14);
				A.sub(rsp, StackAlloc);
				A.mov(rbx, Arg0);
				A.mov(r12, qword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, RemainingBudget))));
				A.mov(r13, qword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ExecutedUnits))));
				A.mov(r14d, dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, PollCountdown))));

				for (std::size_t B = 0; B < PlanOwner->Blocks.size(); ++B)
				{
					if ((B & 63u) == 0 && !Request.ExecutionCheck.Poll())
					{
						Response.Reason = "controlled scalar compilation stopped by host";
						return EJitCompilationResult::Failed;
					}
					const auto& Block = PlanOwner->Blocks[B];
					A.bind(BlockLabels[B]);
					if (Block.Cost > 0)
					{
						const Label QuotaLabel = A.new_label();
						QuotaStubs.push_back({QuotaLabel, static_cast<std::uint32_t>(B)});
						A.cmp(r12, Block.Cost);
						A.jb(QuotaLabel);
						A.sub(r12, Block.Cost);
						A.add(r13, Block.Cost);
					}

					std::uint32_t PrefixCost = 0;
					for (std::uint32_t K = 0; K < Block.Count; ++K)
					{
						const auto& Inst = PlanOwner->Instructions[Block.BeginIndex + K];
						PrefixCost += Inst.Cost;
						const std::uint32_t AdjustSub = Block.Cost - PrefixCost;
						const std::size_t D = Inst.EntryDepth;
						const auto AddTrap = [&](const EScalarExitStatus Status) -> Label
						{
							const Label L = A.new_label();
							TrapStubs.push_back({L, Status, Inst.Offset, AdjustSub});
							return L;
						};

						switch (Inst.Opcode)
						{
						case EOpcode::Nop:
						case EOpcode::Pop:
						case EOpcode::CallBuiltin:
							break;
						case EOpcode::ConstI32:
						case EOpcode::ConstBool:
							A.mov(dword_ptr(rbx, StackOff(D)), Inst.Imm);
							break;
						case EOpcode::ConstNull:
							A.mov(dword_ptr(rbx, StackOff(D)), 0);
							break;
						case EOpcode::LoadLocal:
							A.mov(eax, dword_ptr(rbx, LocalOff(Inst.Slot0)));
							A.mov(dword_ptr(rbx, StackOff(D)), eax);
							break;
						case EOpcode::StoreLocal:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.mov(dword_ptr(rbx, LocalOff(Inst.Slot0)), eax);
							break;
						case EOpcode::Dup:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.mov(dword_ptr(rbx, StackOff(D)), eax);
							break;
						case EOpcode::Add:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.add(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::Sub:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.sub(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::Mul:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.imul(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::Div:
						case EOpcode::Mod:
							{
								const Label DoDiv = A.new_label();
								const Label DivZero = AddTrap(EScalarExitStatus::DivByZero);
								const Label Ov = AddTrap(EScalarExitStatus::Overflow);
								A.mov(ecx, dword_ptr(rbx, StackOff(D - 1u)));
								A.test(ecx, ecx);
								A.jz(DivZero);
								A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
								A.cmp(eax, static_cast<std::int32_t>(std::numeric_limits<std::int32_t>::min()));
								A.jne(DoDiv);
								A.cmp(ecx, -1);
								A.je(Ov);
								A.bind(DoDiv);
								A.cdq();
								A.idiv(ecx);
								A.mov(dword_ptr(rbx, StackOff(D - 2u)), Inst.Opcode == EOpcode::Div ? eax : edx);
								break;
							}
						case EOpcode::Neg:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.neg(eax);
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, StackOff(D - 1u)), eax);
							break;
						case EOpcode::Not:
							A.cmp(dword_ptr(rbx, StackOff(D - 1u)), 0);
							A.sete(al);
							A.movzx(eax, al);
							A.mov(dword_ptr(rbx, StackOff(D - 1u)), eax);
							break;
						case EOpcode::BitNot:
							A.not_(dword_ptr(rbx, StackOff(D - 1u)));
							break;
						case EOpcode::BitAnd:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.and_(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::BitOr:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.or_(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::BitXor:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.xor_(eax, dword_ptr(rbx, StackOff(D - 1u)));
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::Eq:
						case EOpcode::Ne:
						case EOpcode::Lt:
						case EOpcode::Le:
						case EOpcode::Gt:
						case EOpcode::Ge:
							A.mov(eax, dword_ptr(rbx, StackOff(D - 2u)));
							A.cmp(eax, dword_ptr(rbx, StackOff(D - 1u)));
							switch (Inst.Opcode)
							{
							case EOpcode::Eq: A.sete(al); break;
							case EOpcode::Ne: A.setne(al); break;
							case EOpcode::Lt: A.setl(al); break;
							case EOpcode::Le: A.setle(al); break;
							case EOpcode::Gt: A.setg(al); break;
							case EOpcode::Ge: A.setge(al); break;
							default: break;
							}
							A.movzx(eax, al);
							A.mov(dword_ptr(rbx, StackOff(D - 2u)), eax);
							break;
						case EOpcode::IncLocal:
							A.mov(eax, dword_ptr(rbx, LocalOff(Inst.Slot0)));
							A.add(eax, 1);
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, LocalOff(Inst.Slot0)), eax);
							break;
						case EOpcode::AddLocalImm:
							A.mov(eax, dword_ptr(rbx, LocalOff(Inst.Slot0)));
							A.add(eax, Inst.Imm);
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, LocalOff(Inst.Slot0)), eax);
							break;
						case EOpcode::AddLocalLocal:
							A.mov(eax, dword_ptr(rbx, LocalOff(Inst.Slot0)));
							A.add(eax, dword_ptr(rbx, LocalOff(Inst.Slot1)));
							A.jo(AddTrap(EScalarExitStatus::Overflow));
							A.mov(dword_ptr(rbx, LocalOff(Inst.Slot0)), eax);
							break;
						case EOpcode::Jmp:
							if (bEmitPolling && Inst.Target <= Inst.Offset)
							{
								const Label PollL = A.new_label();
								PollStubs.push_back({PollL, Inst.Target, Inst.TargetBlock});
								A.dec(r14d);
								A.jle(PollL);
							}
							A.jmp(BlockLabels[Inst.TargetBlock]);
							break;
						case EOpcode::JmpIfFalse:
							A.cmp(dword_ptr(rbx, StackOff(D - 1u)), 0);
							if (bEmitPolling && Inst.Target <= Inst.Offset)
							{
								const Label Fallthrough = A.new_label();
								const Label PollL = A.new_label();
								PollStubs.push_back({PollL, Inst.Target, Inst.TargetBlock});
								A.jne(Fallthrough);
								A.dec(r14d);
								A.jle(PollL);
								A.jmp(BlockLabels[Inst.TargetBlock]);
								A.bind(Fallthrough);
							}
							else
							{
								A.je(BlockLabels[Inst.TargetBlock]);
							}
							break;
						case EOpcode::JmpIfLocalGeImm:
							A.cmp(dword_ptr(rbx, LocalOff(Inst.Slot0)), Inst.Imm);
							if (bEmitPolling && Inst.Target <= Inst.Offset)
							{
								const Label Fallthrough = A.new_label();
								const Label PollL = A.new_label();
								PollStubs.push_back({PollL, Inst.Target, Inst.TargetBlock});
								A.jl(Fallthrough);
								A.dec(r14d);
								A.jle(PollL);
								A.jmp(BlockLabels[Inst.TargetBlock]);
								A.bind(Fallthrough);
							}
							else
							{
								A.jge(BlockLabels[Inst.TargetBlock]);
							}
							break;
						case EOpcode::Return:
							if (!PlanOwner->bReturnsVoid)
							{
								A.mov(eax, dword_ptr(rbx, StackOff(0)));
								A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ReturnValue))), eax);
							}
							A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ExitStatus))),
							    static_cast<std::uint32_t>(EScalarExitStatus::Completed));
							A.jmp(Done);
							break;
						default:
							break;
						}
					}
					if (Block.bFallsThroughToSplit && bEmitPolling)
					{
						const Label PollL = A.new_label();
						const auto NextBlock = static_cast<std::uint32_t>(B + 1u);
						PollStubs.push_back({PollL, PlanOwner->Blocks[NextBlock].BeginOffset, NextBlock});
						const std::uint32_t SplitStep = Block.Cost > 0 ? Block.Cost : 1u;
						A.sub(r14d, SplitStep);
						A.jle(PollL);
					}
				}

				// Emit cold stubs after hot loop code.
				for (const auto& Stub : QuotaStubs)
				{
					A.bind(Stub.Target);
					A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, FaultBlockIndex))), Stub.BlockIdx);
					A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ExitStatus))),
					    static_cast<std::uint32_t>(EScalarExitStatus::QuotaBoundaryInBlock));
					A.jmp(Done);
				}
				for (const auto& Stub : TrapStubs)
				{
					A.bind(Stub.Target);
					if (Stub.AdjustSub > 0)
					{
						A.add(r12, Stub.AdjustSub);
						A.sub(r13, Stub.AdjustSub);
					}
					A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, FaultOffset))), Stub.Offset);
					A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ExitStatus))),
					    static_cast<std::uint32_t>(Stub.Status));
					A.jmp(Done);
				}
				for (const auto& Stub : PollStubs)
				{
					A.bind(Stub.Target);
					A.mov(qword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, RemainingBudget))), r12);
					A.mov(qword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ExecutedUnits))), r13);
					A.mov(Arg0, rbx);
					A.mov(Arg1d, Stub.TargetOffset);
					A.mov(rax, reinterpret_cast<std::uintptr_t>(&ControlledScalarPollHelper));
					A.call(rax);
					A.test(eax, eax);
					A.jz(Done);
					A.mov(r14d, dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, PollCountdown))));
					A.jmp(BlockLabels[Stub.TargetBlock]);
				}

				A.bind(Done);
				A.mov(qword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, RemainingBudget))), r12);
				A.mov(qword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, ExecutedUnits))), r13);
				A.mov(dword_ptr(rbx, static_cast<std::int32_t>(offsetof(FControlledScalarState, PollCountdown))), r14d);
				A.add(rsp, StackAlloc);
				A.pop(r14);
				A.pop(r13);
				A.pop(r12);
				A.pop(rbx);
				A.ret();

				if (Code.code_size() > Request.AvailableResources.ExecutableBytes)
				{
					Response.Reason = "controlled scalar code exceeds the remaining executable budget";
					return EJitCompilationResult::Deferred;
				}
				FControlledScalarEntry ScalarEntry = nullptr;
				if (Errors.Failed || !Request.ExecutionCheck.Poll() || Impl->Runtime.add(&ScalarEntry, &Code) != Error::kOk)
				{
					Response.Reason = "controlled scalar executable memory allocation or emission failed";
					return EJitCompilationResult::Failed;
				}

				class FControlledScalarExecutable final : public IJitExecutable
				{
				public:
					FControlledScalarExecutable(std::shared_ptr<FImpl> InState, FControlledScalarEntry InEntry,
					    std::shared_ptr<const FControlledScalarPlan> InPlan, const bool InEmitPolling)
					    : State(std::move(InState)), Entry(InEntry), Plan(std::move(InPlan)), bEmitPolling(InEmitPolling)
					{
						++State->Executables;
						State->ExecutableMetadata += MetadataBytes();
					}
					~FControlledScalarExecutable() override
					{
						State->Runtime.release(Entry);
						--State->Executables;
						State->ExecutableMetadata -= MetadataBytes();
					}
					EJitInvocationResult Invoke(FJitCallContext& Context) const override
					{
						if (!Context.Services || !Entry) return EJitInvocationResult::NotEntered;
						auto* Services = Context.Services->GetCompiledFunctionServices();
						if (!Services)
						{
							++State->Stats.ControlledScalarNativeFallbacks;
							return EJitInvocationResult::NotEntered;
						}
						if (Context.ArgumentCount != Plan->ParamCount || (Context.ArgumentCount && !Context.Arguments) ||
						    (Plan->bIsMethod && !Context.Receiver))
						{
							++State->Stats.ControlledScalarNativeFallbacks;
							return EJitInvocationResult::NotEntered;
						}
						for (std::size_t Index = 0; Index < Context.ArgumentCount; ++Index)
						{
							if (!std::holds_alternative<std::int32_t>(Context.Arguments[Index]))
							{
								++State->Stats.ControlledScalarNativeFallbacks;
								return EJitInvocationResult::NotEntered;
							}
						}
						auto* BudgetServices = dynamic_cast<IControlledScalarBudgetServices*>(Services);
						FControlledScalarBudget Budget{};
						if (!BudgetServices ||
						    BudgetServices->GetControlledScalarBudgetVersion() != ControlledScalarBudgetInterfaceVersion ||
						    !BudgetServices->QueryControlledScalarBudget(Budget) ||
						    !Budget.bCanEnter ||
						    (Budget.bHasPolling && !bEmitPolling))
						{
							++State->Stats.ControlledScalarNativeFallbacks;
							return EJitInvocationResult::NotEntered;
						}

						Context.MarkEntered();
						const bool Began = Services->Begin(Context);
						if (!Began)
						{
							Services->Finish(Context);
							if (Context.Services->HasPendingControlTransfer()) return EJitInvocationResult::ControlTransfer;
							Context.Services->ReportError("controlled scalar function failed to begin");
							return EJitInvocationResult::Failed;
						}

						Context.ExecutionKind = EJitExecutionKind::ControlledNative;
						++State->Stats.ControlledNativeExecutions;
						++State->Stats.ControlledScalarNativeExecutions;

						FControlledScalarState RuntimeState{};
						RuntimeState.RemainingBudget = Budget.RemainingInstructions;
						RuntimeState.ExecutedUnits = 0;
						RuntimeState.PollCountdown = ControlledScalarPollInterval;
						RuntimeState.ExitStatus = static_cast<std::uint32_t>(EScalarExitStatus::Completed);
						RuntimeState.PollContext = Context.Services->GetExecutionGovernanceServices();
						RuntimeState.PollFn = +[](void* Ctx) noexcept -> int
						{
							return Ctx && static_cast<IExecutionGovernanceServices*>(Ctx)->Poll() ? 1 : 0;
						};
						RuntimeState.BudgetContext = BudgetServices;
						RuntimeState.SetOffsetFn = +[](void* Ctx, const std::size_t Offset) noexcept
						{
							if (Ctx) static_cast<IControlledScalarBudgetServices*>(Ctx)->SetControlledScalarActiveOffset(Offset);
						};
						for (std::size_t Index = 0; Index < Context.ArgumentCount; ++Index)
						{
							RuntimeState.Locals[Index] = std::get<std::int32_t>(Context.Arguments[Index]);
						}

						Entry(&RuntimeState);

						if (RuntimeState.ExitStatus == static_cast<std::uint32_t>(EScalarExitStatus::QuotaBoundaryInBlock))
						{
							FinishQuotaBoundaryBlock(*Plan, RuntimeState);
						}

						// Commit exact executed instruction units once.
						BudgetServices->CommitControlledScalarWork(RuntimeState.ExecutedUnits);

						bool bCompleted = false;
						switch (static_cast<EScalarExitStatus>(RuntimeState.ExitStatus))
						{
						case EScalarExitStatus::Completed:
							bCompleted = BudgetServices->CompleteControlledScalarReturn(
							    Context, Plan->bReturnsVoid, RuntimeState.ReturnValue);
							break;
						case EScalarExitStatus::QuotaExceeded:
							BudgetServices->ReportControlledScalarErrorAt(
							    RuntimeState.FaultOffset, "diag.runtime_execution_instruction_limit_exceeded", true);
							break;
						case EScalarExitStatus::DivByZero:
							BudgetServices->ReportControlledScalarErrorAt(
							    RuntimeState.FaultOffset, "diag.division_by_zero", false);
							break;
						case EScalarExitStatus::Overflow:
							BudgetServices->ReportControlledScalarErrorAt(
							    RuntimeState.FaultOffset, "diag.integer_overflow", false);
							break;
						case EScalarExitStatus::Interrupted:
							BudgetServices->SetControlledScalarActiveOffset(RuntimeState.FaultOffset);
							break;
						default:
							Context.Services->ReportError("controlled scalar function exited with an invalid status");
							break;
						}

						const bool Finished = Services->Finish(Context);
						if (Context.Services->HasPendingControlTransfer()) return EJitInvocationResult::ControlTransfer;
						if (!bCompleted || !Finished || Context.Services->HasError())
						{
							if (!Context.Services->HasError())
							{
								Context.Services->ReportError("controlled scalar function did not complete normally");
							}
							return EJitInvocationResult::Failed;
						}
						return EJitInvocationResult::Returned;
					}

				private:
					std::size_t MetadataBytes() const noexcept
					{
						return sizeof(*this) + sizeof(*Plan) + 2u * sizeof(void*) +
						    Plan->Instructions.capacity() * sizeof(FControlledScalarInst) +
						    Plan->Blocks.capacity() * sizeof(FControlledScalarBlock);
					}
					std::shared_ptr<FImpl> State;
					FControlledScalarEntry Entry = nullptr;
					std::shared_ptr<const FControlledScalarPlan> Plan;
					bool bEmitPolling = false;
				};

				std::shared_ptr<FControlledScalarExecutable> Executable;
				try
				{
					Executable = std::make_shared<FControlledScalarExecutable>(Impl, ScalarEntry, PlanOwner, bEmitPolling);
				}
				catch (...)
				{
					Impl->Runtime.release(ScalarEntry);
					throw;
				}
				auto Artifact = std::make_shared<FJitCompiledFunction>();
				Artifact->Identity = Request.Program.Identity;
				Artifact->ProgramOwner = Request.Program.Owner;
				Artifact->FunctionIndex = Request.FunctionIndex;
				Artifact->ExecutionKind = EJitExecutionKind::ControlledNative;
				Artifact->GovernanceCapabilities = ControlledExecutionCapabilities;
				Artifact->RequiredServices = CompiledInstructionServiceCapability;
				Artifact->Executable = std::move(Executable);
				Response.Function = std::move(Artifact);
				Response.Reason.clear();
				return EJitCompilationResult::Ready;
			}
		}
		#endif
		const bool ScalarLoop = HasLoop && Function.LocalCount <= 32u && Plan.size() <= 128u && std::all_of(Plan.begin(), Plan.end(), [&](const FCompiledInstruction& I)
		{
			switch (I.Opcode)
			{
			case EOpcode::Nop:
			case EOpcode::ConstBool:
			case EOpcode::LoadLocal:
			case EOpcode::StoreLocal:
			case EOpcode::Add:
			case EOpcode::Sub:
			case EOpcode::Mul:
			case EOpcode::Div:
			case EOpcode::Mod:
			case EOpcode::BitAnd:
			case EOpcode::BitOr:
			case EOpcode::BitXor:
			case EOpcode::Eq:
			case EOpcode::Ne:
			case EOpcode::Lt:
			case EOpcode::Le:
			case EOpcode::Gt:
			case EOpcode::Ge:
			case EOpcode::Jmp:
			case EOpcode::JmpIfFalse:
			case EOpcode::Return:
			case EOpcode::IncLocal:
			case EOpcode::AddLocalImm:
			case EOpcode::AddLocalLocal:
			case EOpcode::JmpIfLocalGeImm:
				return true;
			case EOpcode::ConstI32:
				{
					const auto Index = Bytecode::ReadU16LE(Function.Code.data() + I.Offset + 1u);
					return Index < Request.Program.Module->Constants.size() && Request.Program.Module->Constants[Index].Kind == EConstantKind::I32;
				}
			case EOpcode::CallBuiltin:
				{
					const auto Id = static_cast<EBuiltinId>(Function.Code[I.Offset + 1u]);
					return Function.Code[I.Offset + 2u] == 1u && Id == EBuiltinId::ToInt;
				}
			default:
				return false;
			}
		});
		const bool VmBatchedGovernance = Request.RequiredGovernance != 0 &&
		    (Request.RequiredGovernance & ExecutionPollingCapability) == 0;
		if (HasLoop && (!ScalarLoop || VmBatchedGovernance))
		{
			// The controlled emitter currently executes each opcode through the Core
			// instruction service. A loop adds native/block transitions to the VM's
			// existing per-op checks without lowering arithmetic. Keep the canonical
			// VM loop (including its callees) until there is a profitable controlled
			// lowering. Quota/permission-only arithmetic can additionally use the
			// VM's exact batching, which this opcode-service emitter cannot match.
			// Do not allocate executable memory for either cost decision.
			return PreferVm();
		}
		if (!(Request.AvailableServices & CompiledInstructionServiceCapability))
		{
			Response.Reason = "Core compiled instruction services are unavailable";
			return EJitCompilationResult::Unsupported;
		}
		if (!Request.AvailableResources.ExecutableBytes)
		{
			Response.Reason = "controlled code budget exhausted";
			return EJitCompilationResult::Deferred;
		}
		const auto Instructions = std::make_shared<const std::vector<FCompiledInstruction>>(std::move(Plan));
		const auto& Blocks = *Instructions;
		CodeHolder Code;
		if (Code.init(Impl->Runtime.environment(), Impl->Runtime.cpu_features()) != Error::kOk)
		{
			Response.Reason = "controlled code initialization failed";
			return EJitCompilationResult::Failed;
		}
		struct FErrors final : ErrorHandler
		{
			bool Failed = false;
			void handle_error(Error, const char*, BaseEmitter*) override
			{
				Failed = true;
			}
		} Errors;
		Code.set_error_handler(&Errors);
		#if VEROSCRIPT_ASMJIT_X64
		x86::Assembler A(&Code);
		#else
		a64::Assembler A(&Code);
		#endif
		std::vector<Label> Labels;
		Labels.reserve(Blocks.size());
		for (std::size_t I = 0; I < Blocks.size(); ++I)
		{
			if ((I & 255u) == 0 && !Request.ExecutionCheck.Poll())
			{
				Response.Reason = "controlled compilation stopped by host";
				return EJitCompilationResult::Failed;
			}
			Labels.push_back(A.new_label());
		}
		const auto Done = A.new_label();
		const auto Step = +[](ICompiledFunctionServices* Services, const FCompiledInstruction* Begin, std::size_t Count) noexcept
		{
			return Services->ExecuteBlock(Begin, Count);
		};
		#if VEROSCRIPT_ASMJIT_X64
		using namespace x86;
		#if defined(_WIN32)
		const auto Arg0 = rcx, Arg1 = rdx, Arg2 = r8;
		constexpr int Shadow = 32;
		#else
		const auto Arg0 = rdi, Arg1 = rsi, Arg2 = rdx;
		constexpr int Shadow = 0;
		#endif
		A.push(rbx);
		A.mov(rbx, Arg0);
		if (Shadow)
		{
			A.sub(rsp, Shadow);
		}
		#else
		using namespace a64;
		// BTI c is a harmless hint on older CPUs and an indirect-call landing pad.
		A.embed_uint32(0xd503245fu);
		A.stp(x29, x30, ptr_pre(sp, -16));
		A.stp(x19, x20, ptr_pre(sp, -16));
		A.add(x29, sp, 16);
		A.mov(x19, x0);
		#endif
		std::vector<std::uint32_t> Targets;
		for (const auto& Instruction : Blocks)
		{
			if (Instruction.Opcode == EOpcode::Jmp || Instruction.Opcode == EOpcode::JmpIfFalse || Instruction.Opcode == EOpcode::JmpIfLocalGeImm || Instruction.Opcode == EOpcode::BeginLocalStatic)
			{
				Targets.push_back(Instruction.Target);
			}
		}
		std::sort(Targets.begin(), Targets.end());
		std::size_t NextCheck = 0;
		for (std::size_t I = 0; I < Blocks.size();)
		{
			if (I >= NextCheck)
			{
				if (!Request.ExecutionCheck.Poll())
				{
					Response.Reason = "controlled compilation stopped by host";
					return EJitCompilationResult::Failed;
				}
				NextCheck = I + 256u;
			}
			A.bind(Labels[I]);
			const std::size_t Begin = I;
			while (I + 1u < Blocks.size() && I - Begin + 1u < 32u && Blocks[I].Opcode != EOpcode::Return && Blocks[I].Opcode != EOpcode::Jmp && Blocks[I].Opcode != EOpcode::JmpIfFalse && Blocks[I].Opcode != EOpcode::JmpIfLocalGeImm && Blocks[I].Opcode != EOpcode::BeginLocalStatic && !std::binary_search(Targets.begin(), Targets.end(), Blocks[I + 1u].Offset))
			{
				++I;
			}
			const auto& Instruction = Blocks[I];
			#if VEROSCRIPT_ASMJIT_X64
			A.mov(Arg0, rbx);
			A.mov(Arg1, reinterpret_cast<std::uintptr_t>(Blocks.data() + Begin));
			A.mov(Arg2, I - Begin + 1u);
			A.mov(rax, reinterpret_cast<std::uintptr_t>(Step));
			A.call(rax);
			A.test(eax, eax);
			A.js(Done);
			#else
			A.mov(x0, x19);
			A.mov(x1, reinterpret_cast<std::uintptr_t>(Blocks.data() + Begin));
			A.mov(x2, I - Begin + 1u);
			A.mov(x16, reinterpret_cast<std::uintptr_t>(Step));
			A.blr(x16);
			const auto Continue = A.new_label();
			A.tbz(w0, 31, Continue);
			A.b(Done);
			A.bind(Continue);
			#endif
			if (Instruction.Opcode == EOpcode::Return)
			{
				#if VEROSCRIPT_ASMJIT_X64
				A.jmp(Done);
				#else
				A.b(Done);
				#endif
			}
			else if (Instruction.Opcode == EOpcode::Jmp || Instruction.Opcode == EOpcode::JmpIfFalse || Instruction.Opcode == EOpcode::JmpIfLocalGeImm || Instruction.Opcode == EOpcode::BeginLocalStatic)
			{
				const auto Target = std::lower_bound(Blocks.begin(), Blocks.end(), Instruction.Target,
				                        [](const auto& Item, auto Offset)
				{
					return Item.Offset < Offset;
				}) - Blocks.begin();
				#if VEROSCRIPT_ASMJIT_X64
				A.test(eax, eax);
				A.jnz(Labels[Target]);
				#else
				const auto Fallthrough = A.new_label();
				A.cbz(w0, Fallthrough);
				A.b(Labels[Target]);
				A.bind(Fallthrough);
				#endif
			}
			++I;
		}
		A.bind(Done);
		#if VEROSCRIPT_ASMJIT_X64
		if (Shadow)
		{
			A.add(rsp, Shadow);
		}
		A.pop(rbx);
		A.ret();
		#else
		A.ldp(x19, x20, ptr_post(sp, 16));
		A.ldp(x29, x30, ptr_post(sp, 16));
		A.ret(x30);
		#endif
		FCompiledFunctionEntry Entry = nullptr;
		if (Code.code_size() > Request.AvailableResources.ExecutableBytes)
		{
			Response.Reason = "controlled code exceeds the remaining executable budget";
			return EJitCompilationResult::Deferred;
		}
		if (Errors.Failed || !Request.ExecutionCheck.Poll() || Impl->Runtime.add(&Entry, &Code) != Error::kOk)
		{
			Response.Reason = "controlled executable memory allocation or emission failed";
			return EJitCompilationResult::Failed;
		}
		class FExecutable final : public IJitExecutable
		{
		public:
			FExecutable(std::shared_ptr<FImpl> State, FCompiledFunctionEntry Code,
			    std::shared_ptr<const std::vector<FCompiledInstruction>> Instructions, const bool Scalar)
			    : State(std::move(State)), Code(Code), Instructions(std::move(Instructions)), Scalar(Scalar)
			{
				++this->State->Executables;
				this->State->ExecutableMetadata += MetadataBytes();
			}
			~FExecutable() override
			{
				State->Runtime.release(Code);
				--State->Executables;
				State->ExecutableMetadata -= MetadataBytes();
			}
			EJitInvocationResult Invoke(FJitCallContext& Context) const override
			{
				if (Scalar)
				{
					if (Context.ArgumentCount && !Context.Arguments) return EJitInvocationResult::NotEntered;
					for (std::size_t Index = 0; Index < Context.ArgumentCount; ++Index)
					{
						if (!std::holds_alternative<std::int32_t>(Context.Arguments[Index])) return EJitInvocationResult::NotEntered;
					}
					auto* Services = Context.Services ? Context.Services->GetCompiledFunctionServices() : nullptr;
					if (!Services || !Services->EnableScalarBlocks()) return EJitInvocationResult::NotEntered;
				}
				return InvokeCompiledFunction(Context, Code, &State->Stats.ControlledNativeExecutions, EJitExecutionKind::ControlledNative);
			}

		private:
			std::size_t MetadataBytes() const noexcept
			{
				return sizeof(*this) + sizeof(*Instructions) + 2u * sizeof(void*) + Instructions->capacity() * sizeof(FCompiledInstruction);
			}
			std::shared_ptr<FImpl> State;
			FCompiledFunctionEntry Code;
			std::shared_ptr<const std::vector<FCompiledInstruction>> Instructions;
			bool Scalar = false;
		};
		// Establish the code owner before any further allocation can throw.
		std::shared_ptr<FExecutable> Executable;
		try
		{
			Executable = std::make_shared<FExecutable>(Impl, Entry, Instructions, ScalarLoop);
		}
		catch (...)
		{
			Impl->Runtime.release(Entry);
			throw;
		}
		auto Artifact = std::make_shared<FJitCompiledFunction>();
		Artifact->Identity = Request.Program.Identity;
		Artifact->ProgramOwner = Request.Program.Owner;
		Artifact->FunctionIndex = Request.FunctionIndex;
		Artifact->ExecutionKind = EJitExecutionKind::ControlledNative;
		Artifact->GovernanceCapabilities = ControlledExecutionCapabilities | ExecutionObservationCapability;
		// A short loop-free pure leaf is cheaper to interpret when its caller is
		// already in the VM. Root calls, callers, and loops retain native execution.
		const bool bPureShortScalarLeaf = !HasLoop && !ScalarLoop &&
		    !Function.bUsesLocalStaticStorage && Instructions->size() <= 16u &&
		    HasPrimitiveSignature(Function) && !BytecodeFunctionHasRefParams(Function) &&
		    Function.Captures.empty() && Function.ExceptionRegions.empty() &&
		    std::none_of(Instructions->begin(), Instructions->end(), [](const FCompiledInstruction& Inst)
		    {
			    return Inst.Opcode == EOpcode::Call || Inst.Opcode == EOpcode::CallMethod ||
			        Inst.Opcode == EOpcode::CallBoundMethod || Inst.Opcode == EOpcode::CallBuiltin ||
			        Inst.Opcode == EOpcode::CallNative || Inst.Opcode == EOpcode::CallIndirect;
		    });
		Artifact->bPreferVmForNestedExecution =
		    (Function.bUsesLocalStaticStorage && !HasLoop && Instructions->size() <= 32u) || bPureShortScalarLeaf;
		if (Artifact->bPreferVmForNestedExecution)
		{
			Artifact->FallbackReason = EJitFallbackReason::CostModel;
			Response.Reason = Function.bUsesLocalStaticStorage
			    ? "cost model: short local-static access in an interpreter caller"
			    : "cost model: short pure scalar leaf in an interpreter caller";
		}
		Artifact->RequiredServices = CompiledInstructionServiceCapability;
		Artifact->Executable = std::move(Executable);
		Response.Function = std::move(Artifact);
		return EJitCompilationResult::Ready;
		#else
		(void)Request;
		Response.Reason = "controlled native emission is unavailable for this target";
		return EJitCompilationResult::Unsupported;
		#endif
	}

	FJitResourceUsage FControlledCodeCache::GetResourceUsage() const noexcept
	{
		FJitResourceUsage Result;
		Result.RetainedBytes = sizeof(FImpl) + Impl->ExecutableMetadata;
		#if VEROSCRIPT_HAS_ASMJIT && (VEROSCRIPT_ASMJIT_X64 || VEROSCRIPT_ASMJIT_A64)
		const auto Stats = Impl->Runtime.allocator().statistics();
		Result.ExecutableBytes = Stats.reserved_size();
		Result.RetainedBytes += Stats.overhead_size();
		#endif
		return Result;
	}

	FJitStats FControlledCodeCache::GetStatistics() const noexcept
	{
		auto Result = Impl->Stats;
		Result.NativeCfgEntries = Impl->Executables;
		return Result;
	}

	void FControlledCodeCache::ResetStatistics() noexcept
	{
		Impl->Stats = {};
	}
}
