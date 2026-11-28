// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptConcurrent.h"
#include "VeroScriptValue.h"

namespace VeroScript
{
	struct FCoroutineExecution
	{
		FCoroutineExecution(std::shared_ptr<const std::vector<std::uint8_t>> Index, std::uint16_t InEntry)
			: SuspendableFunctions(std::move(Index)), Entry(InEntry)
		{
		}
		static std::shared_ptr<const std::vector<std::uint8_t>> BuildSuspensionIndex(const FBytecodeModule& Module);
		~FCoroutineExecution();

		void ReleaseWait() noexcept;

		std::shared_ptr<const std::vector<std::uint8_t>> SuspendableFunctions;
		std::shared_ptr<Concurrent::FTypedTaskState> Task;
		FChannelHandle Channel;
		FValue Yielded = std::int32_t{0};
		std::uint16_t Entry;
		bool bYieldHasValue = false;
		bool bEnabled = false;
	};
}
