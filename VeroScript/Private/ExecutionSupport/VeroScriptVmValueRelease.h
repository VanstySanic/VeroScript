// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptRuntime.h"

namespace VeroScript::VmDetail
{
	template <typename TTable>
	void DetachScriptKeyValues(TTable& Table, std::vector<FValue>& Values)
	{
		constexpr bool bSet = std::is_same_v<typename TTable::value_type, FObjectHandle>;
		Values.reserve(Values.size() + Table.size() * (bSet ? 1u : 2u));
		while (!Table.empty())
		{
			auto Entry = Table.extract(Table.begin());
			if constexpr (bSet)
			{
				Values.emplace_back(std::move(Entry.value()));
			}
			else
			{
				Values.emplace_back(std::move(Entry.key()));
				Values.emplace_back(std::move(Entry.mapped()));
			}
		}
	}

	template <typename TTable, typename TRelease>
	bool DrainScriptKeyValues(TTable& Table, TRelease&& Release,
	    std::vector<FObjectHandle>* Order = nullptr)
	{
		std::vector<FValue> Detached;
		bool bReleased = true;
		while (!Table.empty())
		{
			// A destructor may reenter the container. Publish its empty state
			// before dispatching a destructor and drain any resulting entries.
			DetachScriptKeyValues(Table, Detached);
			if (Order)
			{
				Order->clear();
			}
			bReleased = Release(Detached) && bReleased;
		}
		return bReleased;
	}

	inline bool SetOwnsScriptKeys(const FSetHandle& Set) noexcept
	{
		return Set && ((Set->ObjectElements && !Set->ObjectElements->empty()) ||
		    (Set->StructElements && !Set->StructElements->empty()));
	}

	inline bool IsTrivialLifetimeValue(const FValue& Value)
	{
		if (std::holds_alternative<std::int32_t>(Value) || Runtime::IsNumericValue(Value)
		    || std::holds_alternative<bool>(Value) || std::holds_alternative<std::string>(Value)
		    || std::holds_alternative<std::u16string>(Value) || std::holds_alternative<FEnumValue>(Value))
		{
			return true;
		}
		const auto* Object = std::get_if<FObjectHandle>(&Value);
		// A null alias may retain a custom host owner with a lifetime hook.
		return Object && !*Object && Object->use_count() == 0;
	}

	inline bool IsFlatArrayLifetime(const FValue& Value)
	{
		const auto* Array = std::get_if<FDynamicArrayHandle>(&Value);
		return Array && (!*Array || (*Array)->Elements.empty()
		    || ((*Array)->Elements.size() == 1 && IsTrivialLifetimeValue((*Array)->Elements.front())));
	}
}
