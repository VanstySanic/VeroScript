// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptBytecode.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace VeroScript
{
	namespace BytecodeRemap
	{
		constexpr std::uint16_t InvalidIndex = std::numeric_limits<std::uint16_t>::max();

		struct FIndexMaps
		{
			std::vector<std::uint16_t> Natives;
			std::vector<std::uint16_t> Strings;
			std::vector<std::uint16_t> WStrings;
			std::vector<std::uint16_t> Constants;
			std::vector<std::uint16_t> Types;
			std::vector<std::uint16_t> Interfaces;
			std::vector<std::uint16_t> Functions;
			std::vector<std::uint16_t> Globals;
			std::vector<bool> SkipGlobalInitializers;
			std::vector<std::uint16_t> DebugFiles;
		};

		inline bool RemapU16(
		    std::vector<std::uint8_t>& Code,
		    const std::size_t Offset,
		    const std::vector<std::uint16_t>& Mapping,
		    const char* Kind,
		    std::string& OutError,
		    std::size_t* OutRelocatedCount = nullptr)
		{
			const std::uint16_t Old = Bytecode::ReadU16LE(Code.data() + Offset);
			if (Old >= Mapping.size() || Mapping[Old] == InvalidIndex)
			{
				OutError = std::string("invalid ") + Kind + " index while linking";
				return false;
			}
			const std::uint16_t New = Mapping[Old];
			if (OutRelocatedCount && New != Old)
			{
				++(*OutRelocatedCount);
			}
			Code[Offset] = static_cast<std::uint8_t>(New & 0xffu);
			Code[Offset + 1] = static_cast<std::uint8_t>((New >> 8) & 0xffu);
			return true;
		}

		inline bool RemapCode(
		    std::vector<std::uint8_t>& Code,
		    const FIndexMaps& Maps,
		    std::string& OutError,
		    std::size_t* OutRelocatedCount = nullptr)
		{
			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				const EOpcode Op = static_cast<EOpcode>(Code[Ip]);
				const std::size_t Size = Bytecode::InstructionSize(Op);
				if (Size == 0 || Size > Code.size() - Ip)
				{
					OutError = "malformed instruction while linking";
					return false;
				}
				const std::size_t Operand = Ip + 1;
				bool bOk = true;
				switch (Op)
				{
				case EOpcode::CallNative:
					bOk = RemapU16(Code, Operand, Maps.Natives, "native reference", OutError, OutRelocatedCount);
					break;
				case EOpcode::ConstI32:
				case EOpcode::ConstF64:
				case EOpcode::ConstStr:
					bOk = RemapU16(Code, Operand, Maps.Constants, "constant", OutError, OutRelocatedCount);
					break;
				case EOpcode::BeginLocalStatic:
				case EOpcode::CommitLocalStatic:
				case EOpcode::LoadGlobal:
				case EOpcode::StoreGlobal:
				case EOpcode::MakeGlobalRef:
					bOk = RemapU16(Code, Operand, Maps.Globals, "global", OutError, OutRelocatedCount);
					break;
				case EOpcode::LoadField:
				case EOpcode::StoreField:
				case EOpcode::LoadThisField:
				case EOpcode::StoreThisField:
				case EOpcode::InitializeThisField:
				case EOpcode::LoadFieldKeep:
				case EOpcode::MakeThisFieldRef:
				case EOpcode::MakeFieldRef:
				case EOpcode::IncField:
				case EOpcode::CallMethod:
				case EOpcode::NewNativeArray:
				case EOpcode::NewUninitializedNativeArray:
				case EOpcode::NewDynamicArray:
				case EOpcode::NewMap:
				case EOpcode::NewSet:
				case EOpcode::NewQueue:
				case EOpcode::NewStack:
				case EOpcode::NewOrderedMap:
				case EOpcode::NewDeque:
				case EOpcode::NewChannel:
				case EOpcode::CheckedCast:
				case EOpcode::SuspendAwait:
				case EOpcode::BoxVariant:
				case EOpcode::VariantIs:
				case EOpcode::CloneValueOfType:
					bOk = RemapU16(Code, Operand, Maps.Strings, "string", OutError, OutRelocatedCount);
					break;
				case EOpcode::NewObject:
				case EOpcode::NewUninitializedObject:
					bOk = RemapU16(Code, Operand, Maps.Types, "type", OutError, OutRelocatedCount);
					break;
				case EOpcode::TryCast:
					bOk = RemapU16(Code, Operand, Maps.Strings, "string", OutError, OutRelocatedCount) &&
					    RemapU16(Code, Operand + 2, Maps.Types, "type", OutError, OutRelocatedCount);
					break;
				case EOpcode::Call:
				case EOpcode::CallBoundMethod:
				case EOpcode::MakeClosure:
					bOk = RemapU16(Code, Operand, Maps.Functions, "function", OutError, OutRelocatedCount);
					break;
				default:
					break;
				}
				if (!bOk)
				{
					return false;
				}
				Ip += Size;
			}
			return true;
		}
	}
}
