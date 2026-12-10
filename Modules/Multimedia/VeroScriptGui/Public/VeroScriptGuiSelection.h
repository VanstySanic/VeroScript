// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace VeroScript::Gui
{
	enum class ESelectionMode : std::uint8_t
	{
		Single,
		Multiple
	};

	struct FSelectionIntent
	{
		std::string TargetKey;
		// Toggle selection (Ctrl on Windows/Linux, Cmd on macOS).
		bool bToggle = false;
		// Extend range from AnchorKey to TargetKey along logical key order (Shift).
		bool bRange = false;
	};

	struct FSelectionCandidate
	{
		std::string FocusedKey;
		std::string AnchorKey;
		// Ordered according to the logical data-source order (or selection order if unordered).
		std::vector<std::string> SelectedKeys;
		bool bChanged = false;
	};

	/**
	 * Shared virtualized selection model for ListView, TableView, and TreeView.
	 * Operates strictly on logical ordered keys from the data source without instantiating off-screen widgets.
	 */
	class FMultiSelectionModel
	{
	public:
		using FKeySelectableFn = std::function<bool(const std::string& Key)>;

		void SetMode(ESelectionMode InMode) noexcept;
		ESelectionMode GetMode() const noexcept;

		// Sets committed selection state (controlled by the model/application).
		void Commit(std::vector<std::string> Keys, std::string InFocusedKey, std::string InAnchorKey);

		const std::vector<std::string>& GetSelectedKeys() const noexcept;
		std::string GetPrimarySelectedKey() const;
		const std::string& GetFocusedKey() const noexcept;
		const std::string& GetAnchorKey() const noexcept;
		bool IsSelected(const std::string& Key) const;

		// Reconciles selection/focus/anchor after sorting, filtering, tree collapse, or item removal.
		FSelectionCandidate Reconcile(const std::vector<std::string>& LogicalKeys,
		    const FKeySelectableFn& IsSelectable = {});

		// Computes a single candidate result for one user interaction (click, Ctrl/Cmd+click, Shift+click).
		FSelectionCandidate ComputeCandidate(const FSelectionIntent& Intent,
		    const std::vector<std::string>& LogicalKeys, const FKeySelectableFn& IsSelectable = {}) const;

	private:
		ESelectionMode Mode = ESelectionMode::Single;
		std::vector<std::string> SelectedKeys;
		std::unordered_set<std::string> SelectedSet;
		std::string FocusedKey;
		std::string AnchorKey;
	};
} // namespace VeroScript::Gui
