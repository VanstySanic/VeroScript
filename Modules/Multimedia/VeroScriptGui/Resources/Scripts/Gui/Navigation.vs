// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "Collections.vs";
export import "Controls.vs";
export import "Widget.vs";
export import "Binding.vs";
import "delegate.vs";

namespace VS::Gui
{
	@ GuiWidget(Mark = "combo-box") export class ComboBox : public VS::Gui::Button
	{
	public:
		ComboBox()
		{
			searchBox = TextBox::Create().Placeholder("Search...").Visibility(Visibility::Collapsed);
			choices = ListView::Create().Height(Length(160));
			emptyLabel = Text::Create().Text("No matches").Visibility(Visibility::Collapsed);
			popup = Popup::Create().MatchAnchorWidth(true).Background(Color(0.08, 0.09, 0.12, 1));
			popup.AddChild(choices);
			AddInternalChild(popup);
			VsguiSetContentHost(choices);
			searchBox.AddTextChanged([](TextBox sender, string text) -> void
			{
				ComboBox box = VS::Gui::Internal::FindAncestorOrSelf<ComboBox>(sender.GetParent()); if (box != nullptr)
				{
					box.VsguiOnSearchTextChanged(text);
				}
			});
			searchBox.AddSubmitted([](TextBox sender, string text) -> void
			{
				ComboBox box = VS::Gui::Internal::FindAncestorOrSelf<ComboBox>(sender.GetParent()); if (box != nullptr)
				{
					box.VsguiConfirmSearch();
				}
			});
			searchBox.Subscribe("KeyDown", [](Widget sender, Event input) -> void
			{
				if (input.DefaultPrevented) return;
				ComboBox box = VS::Gui::Internal::FindAncestorOrSelf<ComboBox>(sender.GetParent());
				if (box == nullptr) return;
				if (input.Key == cast<int>(Key::Down) || input.Key == cast<int>(Key::Up))
				{
					for (CollectionItem item : box.choices.GetItems())
					{
						if (VS::Gui::Internal::IsInteractive(item))
						{
							item.Focus();
							input.PreventDefault();
							input.StopPropagation();
							break;
						}
					}
				}
			});
			cast<Button>(this).AddClicked([](Button sender) -> void
			{
				ComboBox box = cast<ComboBox>(sender); box.RequestOpen(!box.IsActuallyOpen());
			});
			choices.AddSelectionChanged([](ListView sender, string key) -> void
			{
				ComboBox box = VS::Gui::Internal::FindAncestorOrSelf<ComboBox>(sender.GetParent()); if (box != nullptr)
				{
					box.VsguiSelect(key);
				}
			});
			choices.AddItemActivated([](ListView sender, string key) -> void
			{
				ComboBox box = VS::Gui::Internal::FindAncestorOrSelf<ComboBox>(sender.GetParent()); if (box != nullptr)
				{
					box.RequestOpen(false);
				}
			});
			popup.AddOpenChanged([](Popup sender, bool value) -> void
			{
				ComboBox box = VS::Gui::Internal::FindAncestorOrSelf<ComboBox>(sender.GetParent()); if (box != nullptr)
				{
					box.VsguiOpenChanged(value);
				}
			});
			Subscribe("KeyDown", [](Widget sender, Event input) -> void
			{
				ComboBox box = cast<ComboBox>(sender); if (input.DefaultPrevented || input.Target != box) return; if (input.Key == cast<int>(Key::Down) || input.Key == cast<int>(Key::Up))
				{
					box.RequestOpen(true); box.choices.FocusSelected(); if (box.choices.GetActualSelectedKey() == "")
					{
						for (CollectionItem item : box.choices.GetItems())
						{
							if (!VS::Gui::Internal::IsInteractive(item))
							{
								continue;
							}
							item.Focus(); break;
						}
					}
					input.PreventDefault(); input.StopPropagation();
				}
			});
		}
		@ GuiMethod void SetItems(array<string> labels)
		{
			choices.SetItems(labels);
			if (GetSearchable())
			{
				VsguiApplyFilter(GetSearchText());
			}
			VsguiRefreshLabel();
		}
		@ GuiMethod TextBox GetSearchBox() const
		{
			return searchBox;
		}
		@ GuiMethod int64 GetVisibleMatchCount() const
		{
			return visibleMatchCount;
		}
		@ GuiMethod ListView GetList() const
		{
			return choices;
		}
		@ GuiMethod bool IsActuallyOpen() const
		{
			return popup.IsActuallyOpen();
		}
		@ GuiMethod string GetActualSelectedKey() const
		{
			return choices.GetActualSelectedKey();
		}
		@ GuiMethod void Select(string key)
		{
			choices.Select(key);
		}
		@ GuiMethod void RequestOpen(bool value)
		{
			popup.RequestOpen(value);
		}
		void VsguiSynchronizeControl() override
		{
			// Restore bound models after native input candidates, including unchanged getters.
			if (popup.GetOpen() != GetOpen())
			{
				popup.SetOpen(GetOpen());
			}
			if (choices.IsSelectedKeyBound() || choices.GetSelectedKey() != GetSelectedKey())
			{
				choices.VsguiSetSelectionModel(GetSelectedKey());
			}
			if (searchBox != nullptr)
			{
				VsguiSyncSearchLayout();
				bool searchable = GetSearchable();
				Visibility wantSearchVis = searchable ? Visibility::Visible : Visibility::Collapsed;
				if (searchBox.GetVisibility() != wantSearchVis)
				{
					searchBox.SetVisibility(wantSearchVis);
				}
				if (searchBox.GetPlaceholder() != GetSearchPlaceholder())
				{
					searchBox.SetPlaceholder(GetSearchPlaceholder());
				}
				if (searchable && searchBox.GetValue() != GetSearchText())
				{
					searchBox.SetValue(GetSearchText());
				}
				if (searchable)
				{
					VsguiApplyFilter(GetSearchText());
				}
				else
				{
					VsguiClearFilter();
				}
			}
			VsguiRefreshLabel();
		}
	protected:
		void OnInitialized() override
		{
			VsguiRefreshLabel();
		}
		void OnSelectedKeyChanged()
		{
			if (choices != nullptr)
			{
				choices.VsguiSetSelectionModel(GetSelectedKey());
				VsguiRefreshLabel();
			}
		}
		void OnOpenChanged()
		{
			if (popup != nullptr)
			{
				popup.SetOpen(GetOpen());
			}
		}
		void OnPlaceholderChanged()
		{
			if (choices != nullptr)
			{
				VsguiRefreshLabel();
			}
		}
		void OnDropDownHeightChanged()
		{
			double value = GetDropDownHeight();
			assert(value > 0 && value <= 16777216, "Invalid combo drop-down height");
			if (choices != nullptr)
			{
				choices.SetHeight(Length(value));
			}
		}
		void OnSearchableChanged()
		{
			VsguiSyncSearchLayout();
		}
	private:
		void VsguiSyncSearchLayout()
		{
			if (popup == nullptr || choices == nullptr || searchBox == nullptr || emptyLabel == nullptr) return;
			if (choices.GetParent() != popup) return;
			if (GetSearchable())
			{
				if (searchBox.GetParent() != popup)
				{
					array<Widget> children = {searchBox, choices, emptyLabel};
					popup.SetChildren(children);
				}
			}
			else if (searchBox.GetParent() == popup || emptyLabel.GetParent() == popup)
			{
				array<Widget> children = {choices};
				popup.SetChildren(children);
			}
		}
		void VsguiSelect(string key)
		{
			if (!IsSelectedKeyBound())
			{
				SetSelectedKey(key);
			}
			VsguiRefreshLabel();
			SelectionChanged.broadcast(this, key);
		}
		void VsguiRefreshLabel()
		{
			string value = "";
			if (!choices.VsguiTryGetItemText(choices.GetActualSelectedKey(), ref value))
			{
				value = GetPlaceholder();
			}
			if (GetText() != value)
			{
				SetText(value);
			}
		}
		void VsguiOnSearchTextChanged(string text)
		{
			if (!IsSearchTextBound())
			{
				SetSearchText(text);
			}
			VsguiApplyFilter(text);
			SearchChanged.broadcast(this, text);
		}
		void VsguiApplyFilter(string query)
		{
			if (choices == nullptr) return;
			int64 matches = 0;
			for (CollectionItem item : choices.GetItems())
			{
				bool matched = VS::Gui::__NativeWidget::ContainsTextIgnoreCase(item.GetText(), query);
				Visibility wantVis = matched ? Visibility::Visible : Visibility::Collapsed;
				if (item.GetVisibility() != wantVis)
				{
					item.SetVisibility(wantVis);
				}
				if (matched)
				{
					matches++;
				}
			}
			visibleMatchCount = matches;
			if (emptyLabel != nullptr)
			{
				bool showEmpty = GetSearchable() && matches == 0;
				if (emptyLabel.GetText() != GetEmptyText())
				{
					emptyLabel.SetText(GetEmptyText());
				}
				Visibility wantEmptyVis = showEmpty ? Visibility::Visible : Visibility::Collapsed;
				if (emptyLabel.GetVisibility() != wantEmptyVis)
				{
					emptyLabel.SetVisibility(wantEmptyVis);
				}
				Visibility wantChoicesVis = showEmpty ? Visibility::Collapsed : Visibility::Visible;
				if (choices.GetVisibility() != wantChoicesVis)
				{
					choices.SetVisibility(wantChoicesVis);
				}
			}
		}
		void VsguiClearFilter()
		{
			if (choices == nullptr) return;
			int64 matches = 0;
			for (CollectionItem item : choices.GetItems())
			{
				if (item.GetVisibility() != Visibility::Visible)
				{
					item.SetVisibility(Visibility::Visible);
				}
				matches++;
			}
			visibleMatchCount = matches;
			if (emptyLabel != nullptr)
			{
				if (emptyLabel.GetVisibility() != Visibility::Collapsed)
				{
					emptyLabel.SetVisibility(Visibility::Collapsed);
				}
				if (choices.GetVisibility() != Visibility::Visible)
				{
					choices.SetVisibility(Visibility::Visible);
				}
			}
		}
		void VsguiConfirmSearch()
		{
			if (choices == nullptr) return;
			CollectionItem candidate = nullptr;
			string currentKey = choices.GetActualSelectedKey();
			for (CollectionItem item : choices.GetItems())
			{
				if (item.GetVisibility() != Visibility::Visible || !VS::Gui::Internal::IsInteractive(item))
				{
					continue;
				}
				if (item.GetEffectiveKey() == currentKey)
				{
					candidate = item;
					break;
				}
				if (candidate == nullptr)
				{
					candidate = item;
				}
			}
			if (candidate != nullptr)
			{
				choices.Select(candidate.GetEffectiveKey());
				RequestOpen(false);
			}
		}
		void VsguiOpenChanged(bool value)
		{
			if (!IsOpenBound())
			{
				SetOpen(value);
			}
			if (GetSearchable())
			{
				if (value)
				{
					VsguiApplyFilter(GetSearchText());
					if (searchBox != nullptr && searchBox.IsMounted())
					{
						searchBox.Focus();
					}
				}
				else
				{
					if (!IsSearchTextBound())
					{
						SetSearchText("");
					}
					if (searchBox != nullptr)
					{
						searchBox.SetValue("");
					}
					VsguiClearFilter();
				}
			}
			OpenChanged.broadcast(this, value);
			// The portal restores its previous eligible focus before this callback.
			// A handler may move focus or open another modal; preserve that decision.
		}
		@ GuiProperty(Mark = "selected-key") std::attribute<string> SelectedKey = std::attribute<string>("");
		@ GuiProperty(Mark = "open") std::attribute<bool> Open = std::attribute<bool>(false);
		@ GuiProperty(Mark = "placeholder") std::attribute<string> Placeholder = std::attribute<string>("");
		@ GuiProperty(Style, Mark = "drop-down-height") std::attribute<double> DropDownHeight = std::attribute<double>(160);
		@ GuiProperty(Mark = "searchable") std::attribute<bool> Searchable = std::attribute<bool>(false);
		@ GuiProperty(Mark = "search-placeholder") std::attribute<string> SearchPlaceholder = std::attribute<string>("Search...");
		@ GuiProperty(Mark = "empty-text") std::attribute<string> EmptyText = std::attribute<string>("No matches");
		@ GuiProperty(Mark = "search-text") std::attribute<string> SearchText = std::attribute<string>("");
		@ GuiEvent(Mark = "selection-changed") std::multicast_delegate<VS::Gui::ComboBox, string> SelectionChanged = std::multicast_delegate<VS::Gui::ComboBox, string>();
		@ GuiEvent(Mark = "open-changed") std::multicast_delegate<VS::Gui::ComboBox, bool> OpenChanged = std::multicast_delegate<VS::Gui::ComboBox, bool>();
		@ GuiEvent(Mark = "search-changed") std::multicast_delegate<VS::Gui::ComboBox, string> SearchChanged = std::multicast_delegate<VS::Gui::ComboBox, string>();
		TextBox searchBox;
		ListView choices;
		Text emptyLabel;
		Popup popup;
		int64 visibleMatchCount = 0;
	};

	@ GuiWidget(Mark = "tab") export class TabItem : public VS::Gui::Widget
	{
	public:
		void VsguiSetTabs(TabView value)
		{
			owner = weak<TabView>(value);
		}
		void VsguiReleaseTabs(TabView value)
		{
			if (owner.lock() == value)
			{
				owner = weak<TabView>();
			}
		}
		void VsguiSynchronizeControl() override
		{
			// A detached page can be reused outside a TabView. Never write to a disposing page.
			if (owner.expired())
			{
				this.__GetNativeHandle().SetContentVisible(true);
			}
		}
	protected:
		void OnTitleChanged()
		{
			TabView tabs = owner.lock();
			if (tabs != nullptr)
			{
				tabs.VsguiUpdateHeaders();
			}
		}
		void OnKeyChanged()
		{
			TabView tabs = owner.lock();
			if (tabs != nullptr)
			{
				tabs.VsguiRefreshKeys();
			}
		}
	private:
		@ GuiProperty(Mark = "key") std::attribute<string> Key = std::attribute<string>("");
		@ GuiProperty(Mark = "title") std::attribute<string> Title = std::attribute<string>("");
		weak<TabView> owner;
	};

	@ GuiWidget(Mark = "tabs") export class TabView : public VS::Gui::Widget
	{
	public:
		TabView()
		{
			headers = Stack::Create().Layout(Layout::Horizontal);
			pages = VS::Gui::Internal::ContentHost::Create();
			AddInternalChild(headers);
			AddInternalChild(pages);
			VsguiSetContentHost(pages);
			pages.VsguiObserve([](VS::Gui::Internal::ContentHost sender) -> void
			{
				TabView tabs = VS::Gui::Internal::FindAncestorOrSelf<TabView>(sender.GetParent()); if (tabs != nullptr && tabs.IsInitialized())
				{
					tabs.RefreshTabs();
				}
			});
			headers.Subscribe("KeyDown", [](Widget sender, Event input) -> void
			{
				TabView tabs = VS::Gui::Internal::FindAncestorOrSelf<TabView>(sender.GetParent()); if (tabs != nullptr)
				{
					tabs.VsguiHandleKey(input);
				}
			});
		}
		@ GuiMethod void RefreshTabs()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (refreshing || IsDisposed()) return;
			tabsDirty = true;
			try
			{
				refreshing = true;
				map<string, weak<TabItem>> next = map<string, weak<TabItem>>();
				array<Widget> buttons = array<Widget>();
				array<string> order = array<string>();
				for (Widget child : pages.GetChildren())
				{
					optional<TabItem> entry = try_cast<TabItem>(child);
					assert(entry.has_value(), "TabView children must be TabItem");
					TabItem page = entry.get();
					string key = page.GetKey();
					if (key == "")
					{
						key = page.GetId();
					}
					if (key == "")
					{
						key = to_string(len(order));
					}
					assert(!next.has(key), "Tab keys must be unique: " + key);
					next[key] = weak<TabItem>(page);
					order.push(key);
					Button button = Button::Create().Text(page.GetTitle());
					button.AddClicked([](Button sender) -> void
					{
						TabView tabs = VS::Gui::Internal::FindAncestorOrSelf<TabView>(sender.GetParent()); if (tabs != nullptr)
						{
							tabs.VsguiSelectHeader(sender);
						}
					});
					buttons.push(button);
				}
				for (string key : keys)
				{
					TabItem old = entries[key].lock();
					if (old != nullptr && !old.IsDisposed())
					{
						old.VsguiReleaseTabs(this);
					}
				}
				entries = next;
				keys = order;
				selectionReady = false;
				headers.SetChildren(buttons);
				for (string key : keys)
				{
					entries[key].lock().VsguiSetTabs(this);
				}
				string wanted = GetSelectedKey();
				if (!IsSelectedKeyBound() && (!entries.has(wanted) || wanted == ""))
				{
					wanted = "";
					for (string key : keys)
					{
						TabItem page = entries[key].lock();
						if (page.GetEnabled() && page.GetVisibility() == Visibility::Visible)
						{
							wanted = key;
							break;
						}
					}
					SetSelectedKey(wanted);
				}
				VsguiApplySelection(wanted);
				VsguiUpdateHeaders();
				tabsDirty = false;
			}
			finally
			{
				refreshing = false;
			}
		}
		@ GuiMethod string GetActualSelectedKey() const
		{
			return actualKey;
		}
		void VsguiRefreshKeys()
		{
			if (refreshing || pages == nullptr) return;
			tabsDirty = true;
			map<string, weak<TabItem>> next = map<string, weak<TabItem>>();
			array<string> order = array<string>();
			for (Widget child : pages.GetChildren())
			{
				TabItem page = cast<TabItem>(child);
				string key = page.GetKey();
				if (key == "")
				{
					key = page.GetId();
				}
				if (key == "")
				{
					key = to_string(len(order));
				}
				assert(!next.has(key), "Tab keys must be unique: " + key);
				next[key] = weak<TabItem>(page);
				order.push(key);
			}
			entries = next;
			keys = order;
			selectionReady = false;
			VsguiApplySelection(GetSelectedKey());
			tabsDirty = false;
		}
		void VsguiSelectHeader(Button button)
		{
			for (int64 index = 0; index < len(keys); index++)
			{
				if (headers.GetChild(index) == button)
				{
					Select(keys[index]);
					return;
				}
			}
		}
		@ GuiMethod void Select(string key)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			TabItem page = nullptr;
			if (entries.has(key))
			{
				page = entries[key].lock();
			}
			assert(page != nullptr && page.GetEnabled() && page.GetVisibility() == Visibility::Visible, "Invalid tab selection");
			if (actualKey == key) return;
			if (!IsSelectedKeyBound())
			{
				SetSelectedKey(key);
			}
			VsguiApplySelection(key);
			SelectionChanged.broadcast(this, key);
		}
		void VsguiUpdateHeaders()
		{
			// Header topology has its own native revision. Keep weak views so
			// stable rounds need no per-page native GetChild/wrap operation,
			// while external replacement/removal is still observed.
			uint64 token = headers.__GetNativeHandle().GetMutationToken();
			if (token == 0u64 || token != headerViewsToken)
			{
				array<weak<Widget>> next = array<weak<Widget>>();
				for (Widget button : headers.GetChildren())
				{
					next.push(weak<Widget>(button));
				}
				headerViews = next;
				headerViewsToken = token;
			}
			bool safe = VS::Gui::PropertyEvaluation::SafeDepth > 0;
			for (int64 index = 0; index < len(keys); index++)
			{
				TabItem page = entries[keys[index]].lock();
				if (page == nullptr)
				{
					continue;
				}
				Widget button = nullptr;
				if (index < len(headerViews))
				{
					button = headerViews[index].lock();
				}
				if (button == nullptr)
				{
					button = headers.GetChild(index);
					if (index < len(headerViews))
					{
						headerViews[index] = weak<Widget>(button);
					}
				}
				// Keep the source/destination getter order. Inside a safe
				// synchronization round each source already has one value;
				// direct calls retain their ordinary getter evaluation rules.
				string text = button.GetText();
				string title = page.GetTitle();
				if (text != title)
				{
					button.SetText(safe ? title : page.GetTitle());
				}
				bool enabled = button.GetEnabled();
				bool pageEnabled = page.GetEnabled();
				if (enabled != pageEnabled)
				{
					button.SetEnabled(safe ? pageEnabled : page.GetEnabled());
				}
				Visibility visibility = button.GetVisibility();
				Visibility pageVisibility = page.GetVisibility();
				if (visibility != pageVisibility)
				{
					button.SetVisibility(safe ? pageVisibility : page.GetVisibility());
				}
			}
		}
		void VsguiSynchronizeControl() override
		{
			if (IsInitialized() && tabsDirty)
			{
				VsguiRefreshKeys();
			}
			VsguiApplySelection(GetSelectedKey());
			VsguiUpdateHeaders();
		}
	protected:
		void OnInitialized() override
		{
			RefreshTabs();
		}
		void OnSelectedKeyChanged()
		{
			if (pages != nullptr)
			{
				VsguiApplySelection(GetSelectedKey());
			}
		}
	private:
		void VsguiApplySelection(string key)
		{
			string next = entries.has(key) ? key : "";
			if (actualKey == next && selectionReady) return;
			for (int64 index = 0; index < len(keys); index++)
			{
				TabItem page = entries[keys[index]].lock();
				if (page == nullptr || page.IsDisposed())
				{
					continue;
				}
				bool active = keys[index] == next;
				page.__GetNativeHandle().SetContentVisible(active);
				headers.GetChild(index).SetClass("gui-selected", active);
			}
			actualKey = next;
			selectionReady = true;
		}
		void VsguiHandleKey(Event input)
		{
			if (input.DefaultPrevented || !VS::Gui::Internal::IsWithin(input.Target, headers)) return;
			int64 position = -1;
			for (int64 index = 0; index < len(keys); index++)
			{
				if (VS::Gui::Internal::IsWithin(input.Target, headers.GetChild(index)))
				{
					position = index;
				}
			}
			int direction = 0;
			if (input.Key == cast<int>(Key::Left))
			{
				direction = -1;
			}
			else if (input.Key == cast<int>(Key::Right))
			{
				direction = 1;
			}
			else if (input.Key == cast<int>(Key::Home))
			{
				position = -1;
				direction = 1;
			}
			else if (input.Key == cast<int>(Key::End))
			{
				position = len(keys);
				direction = -1;
			}
			else
			{
				return;
			}
			for (int64 index = position + direction; index >= 0 && index < len(keys); index += direction)
			{
				Widget button = headers.GetChild(index);
				if (!VS::Gui::Internal::IsInteractive(button))
				{
					continue;
				}
				string key = keys[index];
				cast<Button>(button).Focus();
				if (!IsDisposed() && entries.has(key))
				{
					Select(key);
				}
				break;
			}
			input.PreventDefault();
			input.StopPropagation();
		}
		@ GuiProperty(Mark = "selected-key") std::attribute<string> SelectedKey = std::attribute<string>("");
		@ GuiEvent(Mark = "selection-changed") std::multicast_delegate<VS::Gui::TabView, string> SelectionChanged = std::multicast_delegate<VS::Gui::TabView, string>();
		Stack headers;
		VS::Gui::Internal::ContentHost pages;
		array<string> keys;
		map<string, weak<TabItem>> entries;
		array<weak<Widget>> headerViews;
		uint64 headerViewsToken = 0u64;
		string actualKey;
		bool refreshing = false;
		bool selectionReady = false;
		bool tabsDirty = true;
	};

	// ==================== GUI-20: Date/Time Picker, Color Picker, RichText ====================
	namespace Internal
	{
		bool IsLeapYear(int year)
		{
			return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
		}
		int DaysInMonth(int year, int month)
		{
			if (month == 2) return VS::Gui::Internal::IsLeapYear(year) ? 29 : 28;
			if (month == 4 || month == 6 || month == 9 || month == 11) return 30;
			if (month >= 1 && month <= 12) return 31;
			return 0;
		}
		int DecDigit(string ch)
		{
			if (ch == "0") return 0;
			if (ch == "1") return 1;
			if (ch == "2") return 2;
			if (ch == "3") return 3;
			if (ch == "4") return 4;
			if (ch == "5") return 5;
			if (ch == "6") return 6;
			if (ch == "7") return 7;
			if (ch == "8") return 8;
			if (ch == "9") return 9;
			return -1;
		}
		bool ParseFixedDigits(string text, int64 start, int64 count, ref int outVal)
		{
			if (start < 0 || count <= 0 || start + count > len(text)) return false;
			int acc = 0;
			for (int64 i = 0; i < count; i++)
			{
				int d = VS::Gui::Internal::DecDigit(VS::Gui::__NativeWidget::CharAt(text, start + i));
				if (d < 0) return false;
				acc = acc * 10 + d;
			}
			outVal = acc;
			return true;
		}
		string Pad2(int v)
		{
			return v < 10 ? ("0" + to_string(v)) : to_string(v);
		}
		string Pad4(int v)
		{
			string s = to_string(v);
			while (len(s) < 4) s = "0" + s;
			return s;
		}
		int HexDigit(string ch)
		{
			int d = VS::Gui::Internal::DecDigit(ch);
			if (d >= 0) return d;
			if (ch == "a" || ch == "A") return 10;
			if (ch == "b" || ch == "B") return 11;
			if (ch == "c" || ch == "C") return 12;
			if (ch == "d" || ch == "D") return 13;
			if (ch == "e" || ch == "E") return 14;
			if (ch == "f" || ch == "F") return 15;
			return -1;
		}
		string HexByte(int v)
		{
			int clamped = v < 0 ? 0 : (v > 255 ? 255 : v);
			string digits = "0123456789ABCDEF";
			return VS::Gui::__NativeWidget::CharAt(digits, clamped / 16) + VS::Gui::__NativeWidget::CharAt(digits, clamped % 16);
		}
		bool ParseIsoDate(string text, ref int year, ref int month, ref int day)
		{
			if (len(text) != 10 || VS::Gui::__NativeWidget::CharAt(text, 4) != "-" || VS::Gui::__NativeWidget::CharAt(text, 7) != "-") return false;
			int y = 0;
			int m = 0;
			int d = 0;
			if (!VS::Gui::Internal::ParseFixedDigits(text, 0, 4, ref y)) return false;
			if (!VS::Gui::Internal::ParseFixedDigits(text, 5, 2, ref m)) return false;
			if (!VS::Gui::Internal::ParseFixedDigits(text, 8, 2, ref d)) return false;
			if (y < 1 || y > 9999 || m < 1 || m > 12) return false;
			int maxDay = VS::Gui::Internal::DaysInMonth(y, m);
			if (d < 1 || d > maxDay) return false;
			year = y;
			month = m;
			day = d;
			return true;
		}
		bool ParseIsoTime(string text, ref int hour, ref int minute, ref int second)
		{
			int h = 0;
			int m = 0;
			int s = 0;
			if (len(text) == 5 && VS::Gui::__NativeWidget::CharAt(text, 2) == ":")
			{
				if (!VS::Gui::Internal::ParseFixedDigits(text, 0, 2, ref h)) return false;
				if (!VS::Gui::Internal::ParseFixedDigits(text, 3, 2, ref m)) return false;
			}
			else if (len(text) == 8 && VS::Gui::__NativeWidget::CharAt(text, 2) == ":" && VS::Gui::__NativeWidget::CharAt(text, 5) == ":")
			{
				if (!VS::Gui::Internal::ParseFixedDigits(text, 0, 2, ref h)) return false;
				if (!VS::Gui::Internal::ParseFixedDigits(text, 3, 2, ref m)) return false;
				if (!VS::Gui::Internal::ParseFixedDigits(text, 6, 2, ref s)) return false;
			}
			else
			{
				return false;
			}
			if (h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 59) return false;
			hour = h;
			minute = m;
			second = s;
			return true;
		}
		bool ParseHexColorRgba(string text, ref double outR, ref double outG, ref double outB, ref double outA)
		{
			if (len(text) != 7 && len(text) != 9) return false;
			if (VS::Gui::__NativeWidget::CharAt(text, 0) != "#") return false;
			int r1 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 1));
			int r2 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 2));
			int g1 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 3));
			int g2 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 4));
			int b1 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 5));
			int b2 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 6));
			if (r1 < 0 || r2 < 0 || g1 < 0 || g2 < 0 || b1 < 0 || b2 < 0) return false;
			int aByte = 255;
			if (len(text) == 9)
			{
				int a1 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 7));
				int a2 = VS::Gui::Internal::HexDigit(VS::Gui::__NativeWidget::CharAt(text, 8));
				if (a1 < 0 || a2 < 0) return false;
				aByte = a1 * 16 + a2;
			}
			outR = cast<double>(r1 * 16 + r2) / 255.0;
			outG = cast<double>(g1 * 16 + g2) / 255.0;
			outB = cast<double>(b1 * 16 + b2) / 255.0;
			outA = cast<double>(aByte) / 255.0;
			return true;
		}
		string FormatHexRgba(double cr, double cg, double cb, double ca, bool includeAlpha)
		{
			int r = cast<int>(cr * 255.0 + 0.5);
			int g = cast<int>(cg * 255.0 + 0.5);
			int b = cast<int>(cb * 255.0 + 0.5);
			int a = cast<int>(ca * 255.0 + 0.5);
			string hex = "#" + VS::Gui::Internal::HexByte(r) + VS::Gui::Internal::HexByte(g) + VS::Gui::Internal::HexByte(b);
			if (includeAlpha)
			{
				hex += VS::Gui::Internal::HexByte(a);
			}
			return hex;
		}
	}

	@ GuiWidget(Mark = "date-picker") export class DatePicker : public VS::Gui::Stack
	{
	public:
		DatePicker()
		{
			SetLayout(Layout::Horizontal);
			SetGap(4);
			inputBox = TextBox::Create().Placeholder("YYYY-MM-DD").Value("2024-01-01");
			popup = Popup::Create().MatchAnchorWidth(true);
			AddInternalChild(inputBox);
			AddInternalChild(popup);
			weak<DatePicker> selfWeak = weak<DatePicker>(this);
			inputBox.AddTextChanged([selfWeak](TextBox sender, string text) -> void
			{
				DatePicker p = selfWeak.lock();
				if (p != nullptr && !p.IsDisposed())
				{
					p.draftText = text;
				}
			});
			inputBox.AddSubmitted([selfWeak](TextBox sender, string text) -> void
			{
				DatePicker p = selfWeak.lock();
				if (p != nullptr && !p.IsDisposed())
				{
					p.draftText = text;
					p.Commit();
				}
			});
			inputBox.Subscribe("KeyDown", [selfWeak](Widget sender, Event input) -> void
			{
				if (input.Key == cast<int>(Key::Escape))
				{
					DatePicker p = selfWeak.lock();
					if (p != nullptr && !p.IsDisposed())
					{
						p.Cancel();
						input.PreventDefault();
						input.StopPropagation();
					}
				}
			});
		}
		@ GuiMethod TextBox GetInputBox() const
		{
			return inputBox;
		}
		@ GuiMethod void SetDraftText(string text)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			draftText = text;
			if (inputBox.GetValue() != text) inputBox.SetValue(text);
		}
		@ GuiMethod string GetDraftText() const
		{
			return draftText;
		}
		@ GuiMethod bool SetDate(int year, int month, int day)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			string formatted = VS::Gui::Internal::Pad4(year) + "-" + VS::Gui::Internal::Pad2(month) + "-" + VS::Gui::Internal::Pad2(day);
			SetDraftText(formatted);
			return Commit();
		}
		@ GuiMethod bool Commit()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			int y = 0;
			int m = 0;
			int d = 0;
			if (!VS::Gui::Internal::ParseIsoDate(draftText, ref y, ref m, ref d))
			{
				if (!IsValidBound()) SetValid(false);
				if (!IsErrorTextBound()) SetErrorText("Invalid date: " + draftText);
				SetClass("gui-invalid", true);
				return false;
			}
			string canonical = VS::Gui::Internal::Pad4(y) + "-" + VS::Gui::Internal::Pad2(m) + "-" + VS::Gui::Internal::Pad2(d);
			yearValue = y;
			monthValue = m;
			dayValue = d;
			draftText = canonical;
			if (inputBox.GetValue() != canonical) inputBox.SetValue(canonical);
			if (!IsValueBound()) SetValue(canonical);
			if (!IsValidBound()) SetValid(true);
			if (!IsErrorTextBound()) SetErrorText("");
			SetClass("gui-invalid", false);
			popup.RequestOpen(false);
			DateChanged.broadcast(this, canonical);
			return true;
		}
		@ GuiMethod void Cancel()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			string committed = GetValue();
			draftText = committed;
			if (inputBox.GetValue() != committed) inputBox.SetValue(committed);
			if (!IsValidBound()) SetValid(true);
			if (!IsErrorTextBound()) SetErrorText("");
			SetClass("gui-invalid", false);
			popup.RequestOpen(false);
			Cancelled.broadcast(this);
		}
		@ GuiMethod int GetYear() const { return yearValue; }
		@ GuiMethod int GetMonth() const { return monthValue; }
		@ GuiMethod int GetDay() const { return dayValue; }
		void VsguiSynchronizeControl() override
		{
			string val = GetValue();
			int y = 0;
			int m = 0;
			int d = 0;
			if (VS::Gui::Internal::ParseIsoDate(val, ref y, ref m, ref d))
			{
				if (y != yearValue || m != monthValue || d != dayValue)
				{
					yearValue = y;
					monthValue = m;
					dayValue = d;
					draftText = val;
					if (inputBox.GetValue() != val) inputBox.SetValue(val);
				}
			}
		}
	private:
		@ GuiProperty(Mark = "value") std::attribute<string> Value = std::attribute<string>("2024-01-01");
		@ GuiProperty(Mark = "valid") std::attribute<bool> Valid = std::attribute<bool>(true);
		@ GuiProperty(Mark = "error-text") std::attribute<string> ErrorText = std::attribute<string>("");
		@ GuiEvent(Mark = "date-changed") std::multicast_delegate<VS::Gui::DatePicker, string> DateChanged = std::multicast_delegate<VS::Gui::DatePicker, string>();
		@ GuiEvent(Mark = "cancelled") std::multicast_delegate<VS::Gui::DatePicker> Cancelled = std::multicast_delegate<VS::Gui::DatePicker>();
		TextBox inputBox;
		Popup popup;
		string draftText = "2024-01-01";
		int yearValue = 2024;
		int monthValue = 1;
		int dayValue = 1;
	};

	@ GuiWidget(Mark = "time-picker") export class TimePicker : public VS::Gui::Stack
	{
	public:
		TimePicker()
		{
			SetLayout(Layout::Horizontal);
			SetGap(4);
			inputBox = TextBox::Create().Placeholder("HH:MM:SS").Value("00:00:00");
			popup = Popup::Create().MatchAnchorWidth(true);
			AddInternalChild(inputBox);
			AddInternalChild(popup);
			weak<TimePicker> selfWeak = weak<TimePicker>(this);
			inputBox.AddTextChanged([selfWeak](TextBox sender, string text) -> void
			{
				TimePicker p = selfWeak.lock();
				if (p != nullptr && !p.IsDisposed())
				{
					p.draftText = text;
				}
			});
			inputBox.AddSubmitted([selfWeak](TextBox sender, string text) -> void
			{
				TimePicker p = selfWeak.lock();
				if (p != nullptr && !p.IsDisposed())
				{
					p.draftText = text;
					p.Commit();
				}
			});
			inputBox.Subscribe("KeyDown", [selfWeak](Widget sender, Event input) -> void
			{
				if (input.Key == cast<int>(Key::Escape))
				{
					TimePicker p = selfWeak.lock();
					if (p != nullptr && !p.IsDisposed())
					{
						p.Cancel();
						input.PreventDefault();
						input.StopPropagation();
					}
				}
			});
		}
		@ GuiMethod TextBox GetInputBox() const { return inputBox; }
		@ GuiMethod void SetDraftText(string text)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			draftText = text;
			if (inputBox.GetValue() != text) inputBox.SetValue(text);
		}
		@ GuiMethod string GetDraftText() const { return draftText; }
		@ GuiMethod bool SetTime(int hour, int minute, int second = 0)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			string formatted = VS::Gui::Internal::Pad2(hour) + ":" + VS::Gui::Internal::Pad2(minute) + (GetShowSeconds() ? (":" + VS::Gui::Internal::Pad2(second)) : "");
			SetDraftText(formatted);
			return Commit();
		}
		@ GuiMethod bool Commit()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			int h = 0;
			int m = 0;
			int s = 0;
			if (!VS::Gui::Internal::ParseIsoTime(draftText, ref h, ref m, ref s))
			{
				if (!IsValidBound()) SetValid(false);
				if (!IsErrorTextBound()) SetErrorText("Invalid time: " + draftText);
				SetClass("gui-invalid", true);
				return false;
			}
			string canonical = VS::Gui::Internal::Pad2(h) + ":" + VS::Gui::Internal::Pad2(m) + (GetShowSeconds() ? (":" + VS::Gui::Internal::Pad2(s)) : "");
			hourValue = h;
			minuteValue = m;
			secondValue = s;
			draftText = canonical;
			if (inputBox.GetValue() != canonical) inputBox.SetValue(canonical);
			if (!IsValueBound()) SetValue(canonical);
			if (!IsValidBound()) SetValid(true);
			if (!IsErrorTextBound()) SetErrorText("");
			SetClass("gui-invalid", false);
			popup.RequestOpen(false);
			TimeChanged.broadcast(this, canonical);
			return true;
		}
		@ GuiMethod void Cancel()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			string committed = GetValue();
			draftText = committed;
			if (inputBox.GetValue() != committed) inputBox.SetValue(committed);
			if (!IsValidBound()) SetValid(true);
			if (!IsErrorTextBound()) SetErrorText("");
			SetClass("gui-invalid", false);
			popup.RequestOpen(false);
			Cancelled.broadcast(this);
		}
		@ GuiMethod int GetHour() const { return hourValue; }
		@ GuiMethod int GetMinute() const { return minuteValue; }
		@ GuiMethod int GetSecond() const { return secondValue; }
	private:
		@ GuiProperty(Mark = "value") std::attribute<string> Value = std::attribute<string>("00:00:00");
		@ GuiProperty(Mark = "show-seconds") std::attribute<bool> ShowSeconds = std::attribute<bool>(true);
		@ GuiProperty(Mark = "valid") std::attribute<bool> Valid = std::attribute<bool>(true);
		@ GuiProperty(Mark = "error-text") std::attribute<string> ErrorText = std::attribute<string>("");
		@ GuiEvent(Mark = "time-changed") std::multicast_delegate<VS::Gui::TimePicker, string> TimeChanged = std::multicast_delegate<VS::Gui::TimePicker, string>();
		@ GuiEvent(Mark = "cancelled") std::multicast_delegate<VS::Gui::TimePicker> Cancelled = std::multicast_delegate<VS::Gui::TimePicker>();
		TextBox inputBox;
		Popup popup;
		string draftText = "00:00:00";
		int hourValue = 0;
		int minuteValue = 0;
		int secondValue = 0;
	};

	@ GuiWidget(Mark = "color-picker") export class ColorPicker : public VS::Gui::Stack
	{
	public:
		ColorPicker()
		{
			SetLayout(Layout::Horizontal);
			SetGap(6);
			swatch = Border::Create().Width(Length(24)).Height(Length(24)).Background(Color(1, 1, 1, 1));
			inputBox = TextBox::Create().Placeholder("#RRGGBBAA").Value("#FFFFFFFF");
			popup = Popup::Create().MatchAnchorWidth(true);
			AddInternalChild(swatch);
			AddInternalChild(inputBox);
			AddInternalChild(popup);
			weak<ColorPicker> selfWeak = weak<ColorPicker>(this);
			inputBox.AddTextChanged([selfWeak](TextBox sender, string text) -> void
			{
				ColorPicker p = selfWeak.lock();
				if (p != nullptr && !p.IsDisposed())
				{
					p.SetDraftText(text);
				}
			});
			inputBox.AddSubmitted([selfWeak](TextBox sender, string text) -> void
			{
				ColorPicker p = selfWeak.lock();
				if (p != nullptr && !p.IsDisposed())
				{
					p.SetDraftText(text);
					p.Commit();
				}
			});
			inputBox.Subscribe("KeyDown", [selfWeak](Widget sender, Event input) -> void
			{
				if (input.Key == cast<int>(Key::Escape))
				{
					ColorPicker p = selfWeak.lock();
					if (p != nullptr && !p.IsDisposed())
					{
						p.Cancel();
						input.PreventDefault();
						input.StopPropagation();
					}
				}
			});
		}
		@ GuiMethod TextBox GetInputBox() const { return inputBox; }
		@ GuiMethod Border GetSwatch() const { return swatch; }
		@ GuiMethod Color GetPreviewColor() const { return previewColor; }
		@ GuiMethod void SetDraftText(string text)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			draftText = text;
			if (inputBox.GetValue() != text) inputBox.SetValue(text);
			double r = previewR;
			double g = previewG;
			double b = previewB;
			double a = previewA;
			if (VS::Gui::Internal::ParseHexColorRgba(text, ref r, ref g, ref b, ref a))
			{
				if (!GetShowAlpha()) a = 1.0;
				previewR = r;
				previewG = g;
				previewB = b;
				previewA = a;
				previewColor = Color(r, g, b, a);
				swatch.SetBackground(previewColor);
				SetClass("gui-invalid", false);
			}
		}
		@ GuiMethod void SetRgba(double r, double g, double b, double a = 1.0)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			previewR = min(1.0, max(0.0, r));
			previewG = min(1.0, max(0.0, g));
			previewB = min(1.0, max(0.0, b));
			previewA = GetShowAlpha() ? min(1.0, max(0.0, a)) : 1.0;
			previewColor = Color(previewR, previewG, previewB, previewA);
			swatch.SetBackground(previewColor);
			draftText = VS::Gui::Internal::FormatHexRgba(previewR, previewG, previewB, previewA, GetShowAlpha());
			if (inputBox.GetValue() != draftText) inputBox.SetValue(draftText);
		}
		@ GuiMethod bool Commit()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			double r = 1.0;
			double g = 1.0;
			double b = 1.0;
			double a = 1.0;
			if (!VS::Gui::Internal::ParseHexColorRgba(draftText, ref r, ref g, ref b, ref a))
			{
				if (!IsValidBound()) SetValid(false);
				if (!IsErrorTextBound()) SetErrorText("Invalid color: " + draftText);
				SetClass("gui-invalid", true);
				return false;
			}
			if (!GetShowAlpha()) a = 1.0;
			previewR = r;
			previewG = g;
			previewB = b;
			previewA = a;
			committedR = r;
			committedG = g;
			committedB = b;
			committedA = a;
			previewColor = Color(r, g, b, a);
			swatch.SetBackground(previewColor);
			string hex = VS::Gui::Internal::FormatHexRgba(r, g, b, a, GetShowAlpha());
			draftText = hex;
			if (inputBox.GetValue() != hex) inputBox.SetValue(hex);
			if (!IsValueBound()) SetValue(previewColor);
			if (!IsHexBound()) SetHex(hex);
			if (!IsValidBound()) SetValid(true);
			if (!IsErrorTextBound()) SetErrorText("");
			SetClass("gui-invalid", false);
			popup.RequestOpen(false);
			ColorChanged.broadcast(this, previewColor);
			return true;
		}
		@ GuiMethod void Cancel()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			previewR = committedR;
			previewG = committedG;
			previewB = committedB;
			previewA = committedA;
			previewColor = Color(committedR, committedG, committedB, committedA);
			swatch.SetBackground(previewColor);
			string hex = VS::Gui::Internal::FormatHexRgba(committedR, committedG, committedB, committedA, GetShowAlpha());
			draftText = hex;
			if (inputBox.GetValue() != hex) inputBox.SetValue(hex);
			if (!IsValidBound()) SetValid(true);
			if (!IsErrorTextBound()) SetErrorText("");
			SetClass("gui-invalid", false);
			popup.RequestOpen(false);
			Cancelled.broadcast(this);
		}
	private:
		@ GuiProperty(Mark = "value") std::attribute<Color> Value = std::attribute<Color>(Color(1, 1, 1, 1));
		@ GuiProperty(Mark = "hex") std::attribute<string> Hex = std::attribute<string>("#FFFFFFFF");
		@ GuiProperty(Mark = "show-alpha") std::attribute<bool> ShowAlpha = std::attribute<bool>(true);
		@ GuiProperty(Mark = "valid") std::attribute<bool> Valid = std::attribute<bool>(true);
		@ GuiProperty(Mark = "error-text") std::attribute<string> ErrorText = std::attribute<string>("");
		@ GuiEvent(Mark = "color-changed") std::multicast_delegate<VS::Gui::ColorPicker, Color> ColorChanged = std::multicast_delegate<VS::Gui::ColorPicker, Color>();
		@ GuiEvent(Mark = "cancelled") std::multicast_delegate<VS::Gui::ColorPicker> Cancelled = std::multicast_delegate<VS::Gui::ColorPicker>();
		Border swatch;
		TextBox inputBox;
		Popup popup;
		Color previewColor = Color(1, 1, 1, 1);
		double previewR = 1.0;
		double previewG = 1.0;
		double previewB = 1.0;
		double previewA = 1.0;
		double committedR = 1.0;
		double committedG = 1.0;
		double committedB = 1.0;
		double committedA = 1.0;
		string draftText = "#FFFFFFFF";
	};

	export struct TextSpan
	{
		string Text = "";
		string Href = "";
		bool Bold = false;
		bool Italic = false;
		bool Underline = false;
		bool HasColor = false;
		Color TextColor = Color(1, 1, 1, 1);
		string Direction = "auto";
	};

	@ GuiWidget(Mark = "rich-text") export class RichText : public VS::Gui::Wrap
	{
	public:
		RichText()
		{
			SetGap(2);
		}
		@ GuiMethod void SetSpans(array<TextSpan> spans)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			spanCount = len(spans);
			links = array<Button>();
			linkHrefs = array<string>();
			array<Widget> children = array<Widget>();
			weak<RichText> selfWeak = weak<RichText>(this);
			for (TextSpan span : spans)
			{
				if (span.Href != "")
				{
					string href = span.Href;
					Button link = Button::Create().Text(span.Text).Focusable(true).Cursor(Cursor::Pointer);
					link.SetClass("gui-rich-link", true);
					if (span.Bold) link.SetFontWeight(700);
					if (span.Italic) link.SetFontStyle("italic");
					if (span.HasColor) link.SetTextColor(span.TextColor);
					else link.SetTextColor(Color(0.35, 0.65, 1.0, 1.0));
					if (span.Direction != "") link.SetDirection(span.Direction);
					link.AddClicked([selfWeak, href](Button sender) -> void
					{
						RichText rt = selfWeak.lock();
						if (rt != nullptr && !rt.IsDisposed())
						{
							rt.LinkActivated.broadcast(rt, href);
						}
					});
					links.push(link);
					linkHrefs.push(href);
					children.push(link);
				}
				else
				{
					Text run = Text::Create().Text(span.Text);
					if (span.Bold) run.SetFontWeight(700);
					if (span.Italic) run.SetFontStyle("italic");
					if (span.HasColor) run.SetTextColor(span.TextColor);
					if (span.Direction != "") run.SetDirection(span.Direction);
					children.push(run);
				}
			}
			SetChildren(children);
		}
		@ GuiMethod int64 GetSpanCount() const { return spanCount; }
		@ GuiMethod int64 GetLinkCount() const { return len(links); }
		@ GuiMethod Button GetLinkWidget(int64 index) const
		{
			assert(index >= 0 && index < len(links), "Invalid rich text link index");
			return links[index];
		}
		@ GuiMethod void ActivateLink(int64 index)
		{
			assert(index >= 0 && index < len(links), "Invalid rich text link index");
			links[index].Click();
		}
	private:
		@ GuiEvent(Mark = "link-activated") std::multicast_delegate<VS::Gui::RichText, string> LinkActivated = std::multicast_delegate<VS::Gui::RichText, string>();
		int64 spanCount = 0;
		array<Button> links;
		array<string> linkHrefs;
	};

	// ==================== GUI-21: Workbench Composite Controls ====================
	@ GuiWidget(Mark = "tool-bar") export class ToolBar : public VS::Gui::Stack
	{
	public:
		ToolBar()
		{
			SetLayout(Layout::Horizontal);
			SetGap(4);
			SetPadding(Insets(4, 6, 4, 6));
			Subscribe("KeyDown", [](Widget sender, Event input) -> void
			{
				ToolBar bar = cast<ToolBar>(sender);
				if (input.DefaultPrevented) return;
				bool vert = bar.GetLayout() == Layout::Vertical;
				int prevKey = vert ? cast<int>(Key::Up) : cast<int>(Key::Left);
				int nextKey = vert ? cast<int>(Key::Down) : cast<int>(Key::Right);
				if (input.Key != prevKey && input.Key != nextKey) return;
				array<Button> interactive = array<Button>();
				int64 currentIdx = -1;
				for (Button btn : bar.actionButtons)
				{
					if (!btn.IsDisposed() && VS::Gui::Internal::IsInteractive(btn))
					{
						if (btn == input.Target) currentIdx = len(interactive);
						interactive.push(btn);
					}
				}
				if (len(interactive) == 0) return;
				int64 nextIdx = input.Key == nextKey
				    ? (currentIdx < 0 ? 0i64 : (currentIdx + 1i64) % len(interactive))
				    : (currentIdx <= 0 ? len(interactive) - 1i64 : currentIdx - 1i64);
				interactive[nextIdx].Focus();
				input.PreventDefault();
				input.StopPropagation();
			});
		}
		@ GuiMethod Button AddAction(string key, string label, fn() -> void handler)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0 && key != "", "Invalid toolbar action");
			Button btn = Button::Create().Text(label).Focusable(true);
			btn.SetClass("gui-toolbar-action", true);
			weak<ToolBar> selfWeak = weak<ToolBar>(this);
			btn.AddClicked([selfWeak, key, handler](Button sender) -> void
			{
				handler();
				ToolBar bar = selfWeak.lock();
				if (bar != nullptr && !bar.IsDisposed())
				{
					bar.ActionTriggered.broadcast(bar, key);
				}
			});
			actions[key] = btn;
			actionButtons.push(btn);
			AddChild(btn);
			return btn;
		}
		@ GuiMethod void AddSeparator()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			AddChild(Separator::Create());
		}
		@ GuiMethod void SetActionEnabled(string key, bool enabled)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (actions.has(key) && !actions[key].IsDisposed())
			{
				actions[key].SetEnabled(enabled);
			}
		}
		@ GuiMethod Button FindAction(string key) const
		{
			if (actions.has(key)) return actions[key];
			return nullptr;
		}
	private:
		@ GuiEvent(Mark = "action-triggered") std::multicast_delegate<VS::Gui::ToolBar, string> ActionTriggered = std::multicast_delegate<VS::Gui::ToolBar, string>();
		map<string, Button> actions;
		array<Button> actionButtons;
	};

	@ GuiWidget(Mark = "status-bar") export class StatusBar : public VS::Gui::Stack
	{
	public:
		StatusBar()
		{
			SetLayout(Layout::Horizontal);
			SetGap(8);
			SetPadding(Insets(2, 8, 2, 8));
			leftGroup = Stack::Create().Layout(Layout::Horizontal).Gap(8);
			centerGroup = Stack::Create().Layout(Layout::Horizontal).Gap(8);
			rightGroup = Stack::Create().Layout(Layout::Horizontal).Gap(8);
			AddInternalChild(leftGroup);
			AddInternalChild(Spacer::Create());
			AddInternalChild(centerGroup);
			AddInternalChild(Spacer::Create());
			AddInternalChild(rightGroup);
		}
		@ GuiMethod void SetSegmentText(string key, string text, string alignment = "left")
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0 && key != "", "Invalid status bar segment");
			if (segments.has(key) && !segments[key].IsDisposed())
			{
				segments[key].SetText(text);
				return;
			}
			Text item = Text::Create().Text(text);
			item.SetClass("gui-status-segment", true);
			segments[key] = item;
			if (alignment == "right")
			{
				rightGroup.AddChild(item);
			}
			else if (alignment == "center")
			{
				centerGroup.AddChild(item);
			}
			else
			{
				leftGroup.AddChild(item);
			}
		}
		@ GuiMethod string GetSegmentText(string key) const
		{
			if (!segments.has(key) || segments[key].IsDisposed()) return "";
			return segments[key].GetText();
		}
		@ GuiMethod void RemoveSegment(string key)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!segments.has(key)) return;
			Text item = segments[key];
			segments.remove(key);
			if (item != nullptr && !item.IsDisposed())
			{
				Widget p = item.GetParent();
				if (p != nullptr) p.RemoveChild(item);
				item.Dispose();
			}
		}
	private:
		Stack leftGroup;
		Stack centerGroup;
		Stack rightGroup;
		map<string, Text> segments;
	};

	@ GuiWidget(Mark = "dock-panel") export class DockPanel : public VS::Gui::TabItem
	{
	public:
		DockPanel()
		{
			SetClass("gui-dock-panel", true);
		}
	private:
		@ GuiProperty(Mark = "region") std::attribute<string> Region = std::attribute<string>("center");
		@ GuiProperty(Mark = "closable") std::attribute<bool> Closable = std::attribute<bool>(true);
	};

	namespace Internal
	{
		array<string> SplitStringChar(string s, string sep)
		{
			array<string> parts = array<string>();
			string cur = "";
			for (int64 i = 0; i < len(s); i++)
			{
				string c = VS::Gui::__NativeWidget::CharAt(s, i);
				if (c == sep)
				{
					parts.push(cur);
					cur = "";
				}
				else
				{
					cur += c;
				}
			}
			parts.push(cur);
			return parts;
		}
		bool TryParseDockDouble(string text, ref double outVal)
		{
			int64 n = len(text);
			int64 i = 0;
			if (n == 0) return false;
			bool neg = false;
			if (VS::Gui::__NativeWidget::CharAt(text, i) == "-") { neg = true; i++; }
			if (i >= n) return false;
			double res = 0.0;
			bool hasDigit = false;
			while (i < n && VS::Gui::Internal::DecDigit(VS::Gui::__NativeWidget::CharAt(text, i)) >= 0)
			{
				hasDigit = true;
				res = res * 10.0 + cast<double>(VS::Gui::Internal::DecDigit(VS::Gui::__NativeWidget::CharAt(text, i)));
				i++;
			}
			if (i < n && VS::Gui::__NativeWidget::CharAt(text, i) == ".")
			{
				i++;
				double frac = 0.1;
				while (i < n && VS::Gui::Internal::DecDigit(VS::Gui::__NativeWidget::CharAt(text, i)) >= 0)
				{
					hasDigit = true;
					res += cast<double>(VS::Gui::Internal::DecDigit(VS::Gui::__NativeWidget::CharAt(text, i))) * frac;
					frac *= 0.1;
					i++;
				}
			}
			if (!hasDigit || i != n) return false;
			outVal = neg ? -res : res;
			return true;
		}
	}

	@ GuiWidget(Mark = "dock-workspace") export class DockWorkspace : public VS::Gui::Stack
	{
	public:
		DockWorkspace()
		{
			leftTabs = TabView::Create();
			centerTabs = TabView::Create();
			rightTabs = TabView::Create();
			bottomTabs = TabView::Create();
			floatingTabs = TabView::Create();
			rightSplit = Splitter::Create().Value(0.72).Minimum(0.1).Maximum(0.9);
			array<Widget> rightPanes = {centerTabs, rightTabs};
			rightSplit.SetChildren(rightPanes);
			leftSplit = Splitter::Create().Value(0.25).Minimum(0.1).Maximum(0.9);
			array<Widget> leftPanes = {leftTabs, rightSplit};
			leftSplit.SetChildren(leftPanes);
			verticalSplit = Splitter::Create().Vertical(true).Value(0.75).Minimum(0.1).Maximum(0.9);
			array<Widget> vertPanes = {leftSplit, bottomTabs};
			verticalSplit.SetChildren(vertPanes);
			floatingPopup = Popup::Create().DismissOnOutside(false).DismissOnEscape(false).Placement("center").Background(Color(0.1, 0.11, 0.14, 1));
			floatingPopup.AddChild(floatingTabs);
			AddInternalChild(verticalSplit);
			AddInternalChild(floatingPopup);
			regionKeys["left"] = array<string>();
			regionKeys["center"] = array<string>();
			regionKeys["right"] = array<string>();
			regionKeys["bottom"] = array<string>();
			regionKeys["floating"] = array<string>();
		}
		@ GuiMethod void RegisterPanel(DockPanel panel, string region = "center")
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0 && panel != nullptr, "Invalid dock panel");
			string key = panel.GetKey();
			if (key == "") key = panel.GetId();
			assert(key != "" && !panels.has(key), "Dock panel keys must be nonempty and unique");
			string targetRegion = VsguiValidRegion(region) ? region : "center";
			panels[key] = panel;
			panelRegions[key] = targetRegion;
			panel.SetRegion(targetRegion);
			regionKeys[targetRegion].push(key);
			VsguiSyncRegion(targetRegion);
		}
		@ GuiMethod bool UnregisterPanel(string panelKey)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!panels.has(panelKey)) return false;
			string region = panelRegions[panelKey];
			DockPanel panel = panels[panelKey];
			VsguiRemoveKeyFromRegion(panelKey, region);
			panels.remove(panelKey);
			panelRegions.remove(panelKey);
			if (panel != nullptr && !panel.IsDisposed())
			{
				Widget parent = panel.GetParent();
				if (parent != nullptr)
				{
					parent.RemoveChild(panel);
				}
			}
			VsguiSyncRegion(region);
			LayoutChanged.broadcast(this);
			return true;
		}
		@ GuiMethod bool MigratePanelTo(string panelKey, DockWorkspace targetWorkspace, string targetRegion = "center")
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (targetWorkspace == nullptr || targetWorkspace == this || targetWorkspace.IsDisposed()) return false;
			if (!panels.has(panelKey) || targetWorkspace.GetPanelRegion(panelKey) != "") return false;
			DockPanel panel = panels[panelKey];
			if (panel == nullptr || panel.IsDisposed()) return false;
			if (!UnregisterPanel(panelKey)) return false;
			targetWorkspace.RegisterPanel(panel, targetRegion);
			targetWorkspace.ActivatePanel(panelKey);
			return true;
		}
		@ GuiMethod void DockPanelTo(string panelKey, string region)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(panels.has(panelKey) && VsguiValidRegion(region), "Unknown panel or dock region");
			string prevRegion = panelRegions[panelKey];
			if (prevRegion == region) return;
			VsguiRemoveKeyFromRegion(panelKey, prevRegion);
			panelRegions[panelKey] = region;
			panels[panelKey].SetRegion(region);
			regionKeys[region].push(panelKey);
			VsguiSyncRegion(prevRegion);
			VsguiSyncRegion(region);
			VsguiGetRegionTabs(region).Select(panelKey);
			LayoutChanged.broadcast(this);
		}
		@ GuiMethod void MovePanelInRegion(string panelKey, int64 targetIndex)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(panels.has(panelKey), "Unknown dock panel");
			string region = panelRegions[panelKey];
			array<string> list = regionKeys[region];
			int64 fromIdx = -1;
			for (int64 i = 0; i < len(list); i++)
			{
				if (list[i] == panelKey) { fromIdx = i; break; }
			}
			if (fromIdx < 0) return;
			int64 clamped = max(0i64, min(targetIndex, len(list) - 1));
			if (fromIdx == clamped) return;
			list.remove_at(fromIdx);
			array<string> next = array<string>();
			for (int64 i = 0; i < len(list); i++)
			{
				if (i == clamped) next.push(panelKey);
				next.push(list[i]);
			}
			if (clamped >= len(list)) next.push(panelKey);
			regionKeys[region] = next;
			VsguiSyncRegion(region);
			LayoutChanged.broadcast(this);
		}
		@ GuiMethod void ActivatePanel(string panelKey)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(panels.has(panelKey), "Unknown dock panel");
			string region = panelRegions[panelKey];
			TabView tv = VsguiGetRegionTabs(region);
			tv.Select(panelKey);
		}
		@ GuiMethod string GetPanelRegion(string panelKey) const
		{
			return panelRegions.has(panelKey) ? panelRegions[panelKey] : "";
		}
		@ GuiMethod array<string> GetRegionPanels(string region) const
		{
			array<string> copy = array<string>();
			if (regionKeys.has(region))
			{
				for (string k : regionKeys[region]) copy.push(k);
			}
			return copy;
		}
		@ GuiMethod string GetActivePanelInRegion(string region) const
		{
			if (!VsguiValidRegion(region)) return "";
			return VsguiGetRegionTabs(region).GetActualSelectedKey();
		}
		@ GuiMethod void SetSplitRatios(double leftRatio, double rightRatio, double bottomRatio)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			leftSplit.SetValue(min(0.9, max(0.1, leftRatio)));
			rightSplit.SetValue(min(0.9, max(0.1, rightRatio)));
			verticalSplit.SetValue(min(0.9, max(0.1, bottomRatio)));
		}
		@ GuiMethod double GetLeftSplitRatio() const { return leftSplit.GetValue(); }
		@ GuiMethod double GetRightSplitRatio() const { return rightSplit.GetValue(); }
		@ GuiMethod double GetBottomSplitRatio() const { return verticalSplit.GetValue(); }
		@ GuiMethod Splitter GetLeftSplitter() const { return leftSplit; }
		@ GuiMethod Splitter GetRightSplitter() const { return rightSplit; }
		@ GuiMethod Splitter GetVerticalSplitter() const { return verticalSplit; }
		@ GuiMethod bool IsFloatingOpen() const { return floatingPopup.IsActuallyOpen() || floatingPopup.GetOpen(); }
		@ GuiMethod string SerializeLayout() const
		{
			string out = "v=1;splits=" + to_string(leftSplit.GetValue()) + "," + to_string(rightSplit.GetValue()) + "," + to_string(verticalSplit.GetValue());
			array<string> regions = {"left", "center", "right", "bottom", "floating"};
			for (string r : regions)
			{
				out += ";" + r + "=";
				array<string> keys = regionKeys[r];
				for (int64 i = 0; i < len(keys); i++)
				{
					if (i > 0) out += ",";
					out += keys[i];
				}
				string active = VsguiGetRegionTabs(r).GetActualSelectedKey();
				if (active == "" && len(keys) > 0) active = keys[0];
				out += "|" + active;
			}
			return out;
		}
		@ GuiMethod bool RestoreLayout(string serialized)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			array<string> parts = VS::Gui::Internal::SplitStringChar(serialized, ";");
			if (len(parts) < 2 || parts[0] != "v=1") return false;
			double nextLeft = leftSplit.GetValue();
			double nextRight = rightSplit.GetValue();
			double nextBottom = verticalSplit.GetValue();
			map<string, array<string>> nextRegions = map<string, array<string>>();
			map<string, string> nextActive = map<string, string>();
			array<string> allRegions = {"left", "center", "right", "bottom", "floating"};
			for (string r : allRegions)
			{
				nextRegions[r] = array<string>();
				nextActive[r] = "";
			}
			map<string, bool> placed = map<string, bool>();
			for (int64 i = 1; i < len(parts); i++)
			{
				array<string> kv = VS::Gui::Internal::SplitStringChar(parts[i], "=");
				if (len(kv) != 2) return false;
				string k = kv[0];
				string v = kv[1];
				if (k == "splits")
				{
					array<string> nums = VS::Gui::Internal::SplitStringChar(v, ",");
					if (len(nums) != 3) return false;
					double a = 0.0;
					double b = 0.0;
					double c = 0.0;
					if (!VS::Gui::Internal::TryParseDockDouble(nums[0], ref a) || !VS::Gui::Internal::TryParseDockDouble(nums[1], ref b) || !VS::Gui::Internal::TryParseDockDouble(nums[2], ref c)) return false;
					nextLeft = min(0.9, max(0.1, a));
					nextRight = min(0.9, max(0.1, b));
					nextBottom = min(0.9, max(0.1, c));
				}
				else if (VsguiValidRegion(k))
				{
					array<string> listAndActive = VS::Gui::Internal::SplitStringChar(v, "|");
					string listStr = listAndActive[0];
					string activeStr = len(listAndActive) > 1 ? listAndActive[1] : "";
					if (listStr != "")
					{
						for (string pk : VS::Gui::Internal::SplitStringChar(listStr, ","))
						{
							if (pk != "" && panels.has(pk) && !placed.has(pk))
							{
								nextRegions[k].push(pk);
								placed[pk] = true;
							}
						}
					}
					nextActive[k] = activeStr;
				}
			}
			// Keep any registered panels missing from serialized state in their current region.
			for (string r : allRegions)
			{
				for (string pk : regionKeys[r])
				{
					if (panels.has(pk) && !placed.has(pk))
					{
						nextRegions[r].push(pk);
						placed[pk] = true;
					}
				}
			}
			SetSplitRatios(nextLeft, nextRight, nextBottom);
			// Detach all tabs first before reattaching into target regions.
			for (string r : allRegions)
			{
				VsguiGetRegionTabs(r).SetChildren(array<Widget>());
			}
			for (string r : allRegions)
			{
				regionKeys[r] = nextRegions[r];
				for (string pk : regionKeys[r])
				{
					panelRegions[pk] = r;
					panels[pk].SetRegion(r);
				}
				VsguiSyncRegion(r);
				string act = nextActive[r];
				if (act != "" && panelRegions.has(act) && panelRegions[act] == r)
				{
					VsguiGetRegionTabs(r).Select(act);
				}
			}
			LayoutChanged.broadcast(this);
			return true;
		}
	private:
		bool VsguiValidRegion(string region) const
		{
			return region == "left" || region == "center" || region == "right" || region == "bottom" || region == "floating";
		}
		TabView VsguiGetRegionTabs(string region) const
		{
			if (region == "left") return leftTabs;
			if (region == "right") return rightTabs;
			if (region == "bottom") return bottomTabs;
			if (region == "floating") return floatingTabs;
			return centerTabs;
		}
		void VsguiRemoveKeyFromRegion(string panelKey, string region)
		{
			if (!regionKeys.has(region)) return;
			array<string> list = regionKeys[region];
			for (int64 i = 0; i < len(list); i++)
			{
				if (list[i] == panelKey)
				{
					list.remove_at(i);
					break;
				}
			}
			regionKeys[region] = list;
		}
		void VsguiSyncRegion(string region)
		{
			TabView tv = VsguiGetRegionTabs(region);
			array<Widget> children = array<Widget>();
			for (string pk : regionKeys[region])
			{
				DockPanel p = panels[pk];
				if (p != nullptr && !p.IsDisposed())
				{
					Widget parent = p.GetParent();
					if (parent != nullptr && parent != tv)
					{
						parent.RemoveChild(p);
					}
					children.push(p);
				}
			}
			tv.SetChildren(children);
			if (region == "floating")
			{
				floatingPopup.SetOpen(len(children) > 0);
			}
		}
		@ GuiEvent(Mark = "layout-changed") std::multicast_delegate<VS::Gui::DockWorkspace> LayoutChanged = std::multicast_delegate<VS::Gui::DockWorkspace>();
		TabView leftTabs;
		TabView centerTabs;
		TabView rightTabs;
		TabView bottomTabs;
		TabView floatingTabs;
		Splitter leftSplit;
		Splitter rightSplit;
		Splitter verticalSplit;
		Popup floatingPopup;
		map<string, DockPanel> panels;
		map<string, string> panelRegions;
		map<string, array<string>> regionKeys;
	};
}
