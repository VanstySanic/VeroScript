// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiSelection.h"
#include <algorithm>
#include <unordered_map>

namespace VeroScript::Gui
{
	namespace
	{
		bool CheckSelectable(const std::string& Key, const FMultiSelectionModel::FKeySelectableFn& Fn)
		{
			return !Key.empty() && (!Fn || Fn(Key));
		}

		std::vector<std::string> OrderByLogicalKeys(const std::unordered_set<std::string>& Set,
		    const std::vector<std::string>& LogicalKeys)
		{
			std::vector<std::string> Ordered;
			Ordered.reserve(Set.size());
			for (const auto& Key : LogicalKeys)
			{
				if (Set.count(Key))
				{
					Ordered.push_back(Key);
				}
			}
			return Ordered;
		}
	} // namespace

	void FMultiSelectionModel::SetMode(ESelectionMode InMode) noexcept
	{
		Mode = InMode;
	}

	ESelectionMode FMultiSelectionModel::GetMode() const noexcept
	{
		return Mode;
	}

	void FMultiSelectionModel::Commit(std::vector<std::string> Keys, std::string InFocusedKey, std::string InAnchorKey)
	{
		SelectedKeys.clear();
		SelectedSet.clear();
		for (auto& Key : Keys)
		{
			if (!Key.empty() && SelectedSet.insert(Key).second)
			{
				SelectedKeys.push_back(std::move(Key));
				if (Mode == ESelectionMode::Single)
				{
					break;
				}
			}
		}
		FocusedKey = std::move(InFocusedKey);
		AnchorKey = std::move(InAnchorKey);
	}

	const std::vector<std::string>& FMultiSelectionModel::GetSelectedKeys() const noexcept
	{
		return SelectedKeys;
	}

	std::string FMultiSelectionModel::GetPrimarySelectedKey() const
	{
		return SelectedKeys.empty() ? std::string() : SelectedKeys.front();
	}

	const std::string& FMultiSelectionModel::GetFocusedKey() const noexcept
	{
		return FocusedKey;
	}

	const std::string& FMultiSelectionModel::GetAnchorKey() const noexcept
	{
		return AnchorKey;
	}

	bool FMultiSelectionModel::IsSelected(const std::string& Key) const
	{
		return SelectedSet.count(Key) > 0;
	}

	FSelectionCandidate FMultiSelectionModel::Reconcile(const std::vector<std::string>& LogicalKeys,
	    const FKeySelectableFn& IsSelectable)
	{
		std::unordered_set<std::string> ValidLogical;
		ValidLogical.reserve(LogicalKeys.size());
		for (const auto& Key : LogicalKeys)
		{
			if (CheckSelectable(Key, IsSelectable))
			{
				ValidLogical.insert(Key);
			}
		}
		std::vector<std::string> NextSelected;
		NextSelected.reserve(SelectedKeys.size());
		for (const auto& Key : LogicalKeys)
		{
			if (SelectedSet.count(Key) && ValidLogical.count(Key))
			{
				NextSelected.push_back(Key);
				if (Mode == ESelectionMode::Single)
				{
					break;
				}
			}
		}
		std::string NextFocus = ValidLogical.count(FocusedKey) ? FocusedKey : std::string();
		std::string NextAnchor = ValidLogical.count(AnchorKey) ? AnchorKey : std::string();
		const bool bChanged = NextSelected != SelectedKeys || NextFocus != FocusedKey || NextAnchor != AnchorKey;
		Commit(NextSelected, NextFocus, NextAnchor);
		return {FocusedKey, AnchorKey, SelectedKeys, bChanged};
	}

	FSelectionCandidate FMultiSelectionModel::ComputeCandidate(const FSelectionIntent& Intent,
	    const std::vector<std::string>& LogicalKeys, const FKeySelectableFn& IsSelectable) const
	{
		FSelectionCandidate Result;
		Result.FocusedKey = FocusedKey;
		Result.AnchorKey = AnchorKey;
		Result.SelectedKeys = SelectedKeys;
		Result.bChanged = false;

		if (!CheckSelectable(Intent.TargetKey, IsSelectable))
		{
			return Result;
		}
		std::unordered_map<std::string, std::size_t> IndexByKey;
		IndexByKey.reserve(LogicalKeys.size());
		for (std::size_t Index = 0; Index < LogicalKeys.size(); ++Index)
		{
			IndexByKey.emplace(LogicalKeys[Index], Index);
		}
		const auto TargetIt = IndexByKey.find(Intent.TargetKey);
		if (TargetIt == IndexByKey.end())
		{
			return Result;
		}

		if (Mode == ESelectionMode::Single || (!Intent.bToggle && !Intent.bRange))
		{
			Result.FocusedKey = Intent.TargetKey;
			Result.AnchorKey = Intent.TargetKey;
			Result.SelectedKeys = {Intent.TargetKey};
			Result.bChanged = (Result.SelectedKeys != SelectedKeys || Result.FocusedKey != FocusedKey ||
			    Result.AnchorKey != AnchorKey);
			return Result;
		}

		std::unordered_set<std::string> NextSet;
		if (Intent.bRange)
		{
			const auto AnchorIt = !AnchorKey.empty() ? IndexByKey.find(AnchorKey) : IndexByKey.end();
			if (AnchorIt == IndexByKey.end() || !CheckSelectable(AnchorKey, IsSelectable))
			{
				// Stale or invalid anchor: fall back to selecting the target as the new anchor.
				if (Intent.bToggle)
				{
					NextSet = SelectedSet;
				}
				NextSet.insert(Intent.TargetKey);
				Result.AnchorKey = Intent.TargetKey;
			}
			else
			{
				if (Intent.bToggle)
				{
					NextSet = SelectedSet;
				}
				const std::size_t Begin = std::min(AnchorIt->second, TargetIt->second);
				const std::size_t End = std::max(AnchorIt->second, TargetIt->second);
				for (std::size_t Index = Begin; Index <= End; ++Index)
				{
					if (CheckSelectable(LogicalKeys[Index], IsSelectable))
					{
						NextSet.insert(LogicalKeys[Index]);
					}
				}
				Result.AnchorKey = AnchorKey;
			}
			Result.FocusedKey = Intent.TargetKey;
		}
		else if (Intent.bToggle)
		{
			NextSet = SelectedSet;
			if (!NextSet.erase(Intent.TargetKey))
			{
				NextSet.insert(Intent.TargetKey);
			}
			Result.FocusedKey = Intent.TargetKey;
			Result.AnchorKey = Intent.TargetKey;
		}

		Result.SelectedKeys = OrderByLogicalKeys(NextSet, LogicalKeys);
		Result.bChanged = (Result.SelectedKeys != SelectedKeys || Result.FocusedKey != FocusedKey ||
		    Result.AnchorKey != AnchorKey);
		return Result;
	}
} // namespace VeroScript::Gui
