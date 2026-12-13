// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "Collections.vs";
export import "Controls.vs";
export import "Widget.vs";
export import "Binding.vs";
import "delegate.vs";

namespace VS::Gui
{
	namespace Internal
	{
		export class VirtualTableData
		{
		public:
			map<string, array<string>> Rows;
			int64 ColumnCount = 0;
		};

		int TableDigit(string ch)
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
		export bool TryParseTableNumber(string text, double& value)
		{
			int64 n = len(text);
			int64 i = 0;
			while (i < n && (VS::Gui::__NativeWidget::CharAt(text, i) == " " || VS::Gui::__NativeWidget::CharAt(text, i) == "\t")) i++;
			while (n > i && (VS::Gui::__NativeWidget::CharAt(text, n - 1) == " " || VS::Gui::__NativeWidget::CharAt(text, n - 1) == "\t")) n--;
			if (i >= n) return false;
			bool neg = false;
			if (VS::Gui::__NativeWidget::CharAt(text, i) == "-")
			{
				neg = true;
				i++;
			}
			else if (VS::Gui::__NativeWidget::CharAt(text, i) == "+")
			{
				i++;
			}
			if (i >= n) return false;
			double result = 0.0;
			bool hasDigit = false;
			while (i < n && VS::Gui::Internal::TableDigit(VS::Gui::__NativeWidget::CharAt(text, i)) >= 0)
			{
				hasDigit = true;
				result = result * 10.0 + cast<double>(VS::Gui::Internal::TableDigit(VS::Gui::__NativeWidget::CharAt(text, i)));
				i++;
			}
			if (i < n && VS::Gui::__NativeWidget::CharAt(text, i) == ".")
			{
				i++;
				double frac = 0.1;
				while (i < n && VS::Gui::Internal::TableDigit(VS::Gui::__NativeWidget::CharAt(text, i)) >= 0)
				{
					hasDigit = true;
					result += cast<double>(VS::Gui::Internal::TableDigit(VS::Gui::__NativeWidget::CharAt(text, i))) * frac;
					frac *= 0.1;
					i++;
				}
			}
			if (!hasDigit || i != n) return false;
			value = neg ? -result : result;
			return true;
		}

		export int CompareTypedCell(string left, string right, string sortType)
		{
			if (sortType == "number" || sortType == "Number")
			{
				double a = 0.0;
				double b = 0.0;
				bool okA = VS::Gui::Internal::TryParseTableNumber(left, &a);
				bool okB = VS::Gui::Internal::TryParseTableNumber(right, &b);
				if (okA && okB)
				{
					if (a < b) return -1;
					if (a > b) return 1;
					return 0;
				}
				if (okA != okB) return okA ? -1 : 1;
			}
			else if (sortType == "bool" || sortType == "Bool")
			{
				bool a = (left == "true" || left == "True" || left == "1");
				bool b = (right == "true" || right == "True" || right == "1");
				if (a != b) return a ? 1 : -1;
				return 0;
			}
			else if (sortType == "date" || sortType == "Date")
			{
				return VS::Gui::__NativeWidget::CompareText(left, right);
			}
			return VS::Gui::__NativeWidget::CompareText(left, right);
		}
	}

	@ GuiWidget(Mark = "table-column") export class TableColumn : public VS::Gui::Button
	{
	public:
		TableColumn()
		{
			Subscribe("PointerDown", [](Widget sender, Event input) -> void
			{
				TableColumn column = cast<TableColumn>(sender);
				if (input.Button != 1 || input.DefaultPrevented) return;
				TableView table = column.owner.lock();
				if (table == nullptr || table.IsDisposed()) return;
				bool hasLayout = column.__GetNativeHandle().HasLayout();
				double bx = hasLayout ? column.__GetNativeHandle().GetLayoutValue(0) : 0.0;
				double bw = hasLayout ? column.__GetNativeHandle().GetLayoutValue(2) : column.GetColumnWidth();
				if (column.GetResizable() && bw > 0.0 && input.X >= bx + bw - 8.0)
				{
					column.dragMode = 1;
					column.dragStartX = input.X;
					column.dragStartWidth = column.GetColumnWidth();
					column.dragMoved = false;
					if (column.IsMounted())
					{
						column.__GetNativeHandle().GetContext().CapturePointer(input, column.__GetNativeHandle());
					}
					input.PreventDefault();
					input.StopPropagation();
					return;
				}
				if (column.GetReorderable())
				{
					column.dragMode = 2;
					column.dragStartX = input.X;
					column.dragMoved = false;
				}
			}, true);
			Subscribe("PointerMove", [](Widget sender, Event input) -> void
			{
				TableColumn column = cast<TableColumn>(sender);
				if (column.dragMode == 0) return;
				TableView table = column.owner.lock();
				if (table == nullptr || table.IsDisposed())
				{
					column.dragMode = 0;
					return;
				}
				double delta = input.X - column.dragStartX;
				if (column.dragMode == 1)
				{
					if (delta >= 1.0 || delta <= -1.0)
					{
						column.dragMoved = true;
						column.suppressNextClick = true;
					}
					double nextWidth = column.dragStartWidth + delta;
					table.VsguiApplyColumnResize(column, nextWidth);
					input.PreventDefault();
					input.StopPropagation();
					return;
				}
				if (column.dragMode == 2)
				{
					if (!column.dragMoved && (delta >= 6.0 || delta <= -6.0))
					{
						column.dragMoved = true;
						column.suppressNextClick = true;
						column.SetClass("gui-column-dragging", true);
						if (column.IsMounted())
						{
							column.__GetNativeHandle().GetContext().CapturePointer(input, column.__GetNativeHandle());
						}
					}
					if (column.dragMoved)
					{
						input.PreventDefault();
						input.StopPropagation();
					}
				}
			}, true);
			Subscribe("PointerUp", [](Widget sender, Event input) -> void
			{
				TableColumn column = cast<TableColumn>(sender);
				if (column.dragMode == 0) return;
				int mode = column.dragMode;
				bool moved = column.dragMoved;
				column.dragMode = 0;
				column.dragMoved = false;
				column.SetClass("gui-column-dragging", false);
				if (mode == 1 || moved)
				{
					if (column.IsMounted())
					{
						column.__GetNativeHandle().GetContext().ReleasePointer(input);
					}
					TableView table = column.owner.lock();
					if (mode == 2 && moved && table != nullptr && !table.IsDisposed())
					{
						table.VsguiCommitColumnDrag(column, input.X);
					}
					input.PreventDefault();
					input.StopPropagation();
				}
			}, true);
			Subscribe("PointerCancelled", [](Widget sender, Event input) -> void
			{
				TableColumn column = cast<TableColumn>(sender);
				if (column.dragMode == 0) return;
				bool captured = column.dragMode == 1 || column.dragMoved;
				column.dragMode = 0;
				column.dragMoved = false;
				column.SetClass("gui-column-dragging", false);
				if (captured && column.IsMounted())
				{
					column.__GetNativeHandle().GetContext().ReleasePointer(input);
				}
			}, true);
			cast<Button>(this).AddClicked([](Button sender) -> void
			{
				TableColumn column = cast<TableColumn>(sender);
				if (column.suppressNextClick)
				{
					column.suppressNextClick = false;
					return;
				}
				TableView table = column.owner.lock();
				if (table != nullptr)
				{
					table.VsguiColumnClicked(column);
				}
			});
		}
		void VsguiSetTable(TableView table)
		{
			owner = weak<TableView>(table);
		}
		void VsguiReleaseTable(TableView table)
		{
			if (owner.lock() == table)
			{
				owner = weak<TableView>();
			}
		}
	protected:
		void OnColumnWidthChanged()
		{
			double value = GetColumnWidth();
			assert(value > 0 && value <= 16777216, "Table column width must be positive and finite");
			SetWidth(Length(value));
			TableView table = owner.lock();
			if (table != nullptr)
			{
				table.VsguiLayoutColumns();
			}
		}
		void OnKeyChanged()
		{
			TableView table = owner.lock();
			if (table != nullptr)
			{
				table.VsguiRefreshColumns();
			}
		}
		void OnPinnedChanged()
		{
			SetClass("gui-column-pinned", GetPinned());
			TableView table = owner.lock();
			if (table != nullptr)
			{
				table.VsguiApplyPinnedColumns();
			}
		}
	private:
		@ GuiProperty(Mark = "key") std::attribute<string> Key = std::attribute<string>("");
		@ GuiProperty(Style, Mark = "column-width") std::attribute<double> ColumnWidth = std::attribute<double>(160);
		@ GuiProperty(Mark = "sortable") std::attribute<bool> Sortable = std::attribute<bool>(true);
		@ GuiProperty(Mark = "resizable") std::attribute<bool> Resizable = std::attribute<bool>(true);
		@ GuiProperty(Mark = "reorderable") std::attribute<bool> Reorderable = std::attribute<bool>(true);
		@ GuiProperty(Mark = "editable") std::attribute<bool> Editable = std::attribute<bool>(true);
		@ GuiProperty(Mark = "pinned") std::attribute<bool> Pinned = std::attribute<bool>(false);
		@ GuiProperty(Style, Mark = "min-width") std::attribute<double> MinWidth = std::attribute<double>(40);
		@ GuiProperty(Style, Mark = "max-width") std::attribute<double> MaxWidth = std::attribute<double>(16777216);
		@ GuiProperty(Mark = "sort-type") std::attribute<string> SortType = std::attribute<string>("text");
		weak<TableView> owner;
		int dragMode = 0;
		double dragStartX = 0.0;
		double dragStartWidth = 160.0;
		bool dragMoved = false;
		bool suppressNextClick = false;
	};

	@ GuiWidget(Mark = "table-row") export class TableRow : public VS::Gui::CollectionItem
	{
	public:
		TableRow()
		{
			SetLayout(Layout::Horizontal);
			VsguiObserveChildChanges();
		}
		@ GuiMethod void SetCells(array<string> cells)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			array<Widget> widgets = array<Widget>();
			for (string text : cells)
			{
				widgets.push(VS::Gui::Text::Create().Text(text));
			}
			SetChildren(widgets);
		}
	protected:
		void OnChildrenChanged() override
		{
			VsguiNotifyItemsChanged();
		}
	};

	export struct TableCellEditEvent
	{
		string RowKey = "";
		string ColumnKey = "";
		string Value = "";
		string Error = "";
	};

	@ GuiWidget(Mark = "table-group-header") export class TableGroupHeader : public VS::Gui::Button
	{
	public:
		TableGroupHeader()
		{
			SetClass("gui-table-group-header", true);
		}
		@ GuiMethod string GetGroupValue() const
		{
			return groupValue;
		}
		void VsguiSetGroupValue(string value)
		{
			groupValue = value;
		}
	private:
		string groupValue;
	};

	@ GuiWidget(Mark = "table") export class TableView : public VS::Gui::Internal::SelectionView
	{
	public:
		TableView()
		{
			headers = VS::Gui::Internal::ContentHost::Create().Layout(Layout::Horizontal);
			PrependInternalChild(headers);
			headers.VsguiObserve([](VS::Gui::Internal::ContentHost sender) -> void
			{
				TableView table = VS::Gui::Internal::FindAncestorOrSelf<TableView>(sender.GetParent()); if (table != nullptr && table.IsInitialized())
				{
					table.VsguiRefreshColumns();
				}
			});
			content.VsguiObserve([](VS::Gui::Internal::ContentHost sender) -> void
			{
				TableView table = VS::Gui::Internal::FindAncestorOrSelf<TableView>(sender.GetParent()); if (table != nullptr && table.IsInitialized())
				{
					table.VsguiInvalidateItems();
					if (!table.VsguiApplyingVirtualRows() && !table.applyingViewTransform)
					{
						table.tableDirty = true;
						table.VsguiRefreshTable();
					}
				}
			});
			cast<ScrollView>(this).AddScrolled([](ScrollView sender, double x, double y) -> void
			{
				TableView table = cast<TableView>(sender);
				table.VsguiApplyPinnedColumns();
			});
		}
		void VsguiSynchronizeControl() override
		{
			if (IsInitialized() && tableDirty)
			{
				VsguiRefreshTable();
			}
			VsguiSynchronizeSelection();
		}

		@ GuiMethod void SetColumns(array<TableColumn> columns)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			array<Widget> widgets = array<Widget>();
			map<string, bool> keys = map<string, bool>();
			for (TableColumn column : columns)
			{
				assert(column != nullptr, "Table column must not be null");
				string key = column.GetKey();
				if (key == "")
				{
					key = column.GetId();
				}
				if (key == "")
				{
					key = to_string(len(widgets));
				}
				assert(!keys.has(key), "Table column keys must be unique");
				keys[key] = true;
				double width = column.GetColumnWidth();
				assert(width > 0 && width <= 16777216, "Invalid table column width");
				widgets.push(column);
			}
			for (Widget row : content.GetChildren())
			{
				if (VsguiIsVirtualSpacer(row))
				{
					continue;
				}
				assert(row.GetChildCount() == len(columns), "Replace rows before changing the table column count");
			}
			if (IsVirtualized() && virtualDefaults)
			{
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				assert(data != nullptr && data.ColumnCount == len(columns), "Replace rows before changing the table column count");
			}
			headers.SetChildren(widgets);
		}
		@ GuiMethod array<TableColumn> GetColumns() const
		{
			array<TableColumn> result = array<TableColumn>();
			for (Widget widget : headers.GetChildren())
			{
				result.push(cast<TableColumn>(widget));
			}
			return result;
		}
		@ GuiMethod void SetRows(array<array<string>> rows)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(!IsDisposed(), "Invalid table mutation");
			array<Widget> widgets = array<Widget>();
			int64 columnCount = len(GetColumns());
			for (int64 index = 0; index < len(rows); index++)
			{
				assert(len(rows[index]) == columnCount, "Table row must have one cell per column");
				TableRow row = TableRow::Create().Key(to_string(index));
				row.SetCells(rows[index]);
				widgets.push(row);
			}
			if (!VsguiClearSourceForReplacement())
			{
				for (Widget row : widgets)
				{
					row.Dispose();
				}
				return;
			}
			virtualDefaults = false;
			virtualData = weak<VS::Gui::Internal::VirtualTableData>();
			virtualAllKeys = array<string>();
			authoredRowsBackup = array<Widget>();
			groupOrder = array<string>();
			if (sortedColumn != "" && columnIndices.has(sortedColumn))
			{
				widgets = VsguiSortAuthoredRowWidgets(widgets, sortedColumn, sortAscending);
			}
			if (hasActiveFilter || groupedColumn != "")
			{
				authoredRowsBackup = widgets;
				VsguiRebuildAuthoredView();
			}
			else
			{
				content.SetChildren(widgets);
			}
		}
		@ GuiMethod void SetVirtualRows(array<array<string>> values, double rowHeight = 28, int64 overscan = 2)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0 && !IsDisposed() && !VsguiApplyingVirtualRows(), "Invalid virtual table mutation");
			VS::Gui::Internal::VirtualRows::ValidateExtent(len(values), rowHeight, overscan);
			int64 count = len(GetColumns());
			VS::Gui::Internal::VirtualTableData data = VS::Gui::Internal::VirtualTableData();
			data.ColumnCount = count;
			array<string> source = array<string>();
			for (int64 index = 0; index < len(values); index++)
			{
				assert(len(values[index]) == count, "Table row must have one cell per column");
				string key = to_string(index);
				source.push(key);
				array<string> cells = array<string>();
				for (string cell : values[index])
				{
					cells.push(cell);
				}
				data.Rows[key] = cells;
			}
			VS::Gui::Internal::VirtualRows previousSource = VsguiGetVirtualRows();
			weak<VS::Gui::Internal::VirtualTableData> previousData = virtualData;
			virtualData = weak<VS::Gui::Internal::VirtualTableData>(data);
			try
			{
				VsguiSetVirtualSource(source, rowHeight, [data](string key, CollectionItem previous) mutable -> CollectionItem
				{
					TableRow row = nullptr; if (previous != nullptr)
					{
						row = cast<TableRow>(previous);
					}
					else
					{
						row = TableRow::Create();
					}
					array<string> cells = data.Rows[key]; if (row.GetChildCount() != len(cells))
					{
						row.SetCells(cells);
					}
					else
					{
						for (int64 index = 0; index < len(cells); index++)
						{
							Widget cell = row.GetChild(index);
							if (cell.GetText() != cells[index])
							{
								cell.SetText(cells[index]);
							}
						}
					}
					return row;
				}, overscan, true);
			}
			catch (...)
			{
				if (VsguiGetVirtualRows() == previousSource)
				{
					virtualData = previousData;
				}
				throw;
			}
			if (VsguiGetVirtualRows() != nullptr && virtualDefaults && virtualData.lock() == data)
			{
				authoredRowsBackup = array<Widget>();
				groupOrder = array<string>();
				virtualAllKeys = source;
				if (sortedColumn != "" && columnIndices.has(sortedColumn))
				{
					virtualAllKeys = VsguiSortVirtualKeyList(virtualAllKeys, data, sortedColumn, sortAscending);
					if (!hasActiveFilter && groupedColumn == "")
					{
						SetVirtualOrder(virtualAllKeys);
					}
				}
				if (hasActiveFilter || groupedColumn != "")
				{
					VsguiApplyFilterAndGroup();
				}
			}
		}
		@ GuiMethod void SetCellText(string rowKey, string columnKey, string text)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0 && !IsDisposed(), "Invalid table mutation");
			if (IsVirtualized() && virtualDefaults)
			{
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				assert(data != nullptr && data.Rows.has(rowKey) && columnIndices.has(columnKey), "Unknown table row or column");
				data.Rows[rowKey][columnIndices[columnKey]] = text;
				RefreshVirtualItems();
				return;
			}
			CollectionItem row = FindItem(rowKey);
			assert(row != nullptr && columnIndices.has(columnKey), "Unknown table row or column");
			row.GetChild(columnIndices[columnKey]).SetText(text);
		}
		@ GuiMethod string GetCellText(string rowKey, string columnKey) const
		{
			if (IsVirtualized() && virtualDefaults)
			{
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				assert(data != nullptr && data.Rows.has(rowKey) && columnIndices.has(columnKey), "Unknown table row or column");
				return data.Rows[rowKey][columnIndices[columnKey]];
			}
			CollectionItem row = FindItem(rowKey);
			assert(row != nullptr && columnIndices.has(columnKey), "Unknown table row or column");
			return row.GetChild(columnIndices[columnKey]).GetText();
		}
		@ GuiMethod void SortBy(string columnKey, bool ascending)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(columnIndices.has(columnKey), "Unknown table column");
			int64 columnIndex = columnIndices[columnKey];
			TableColumn sortCol = GetColumns()[columnIndex];
			string sortType = sortCol.GetSortType();
			bool hasCustom = columnComparators.has(columnKey);
			if (IsVirtualized())
			{
				assert(virtualDefaults, "Custom virtual tables sort their source through SetVirtualOrder");
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				assert(data != nullptr, "Virtual table source is not available");
				if (len(virtualAllKeys) > 0)
				{
					virtualAllKeys = VsguiSortVirtualKeyList(virtualAllKeys, data, columnKey, ascending);
				}
				array<string> order = VsguiSortVirtualKeyList(VsguiGetVirtualRows().GetKeys(), data, columnKey, ascending);
				SetVirtualOrder(order);
				VsguiCommitSort(columnKey, ascending);
				return;
			}
			array<Widget> rows = VsguiSortAuthoredRowWidgets(VsguiCollectAuthoredRows(), columnKey, ascending);
			if (hasActiveFilter || groupedColumn != "")
			{
				authoredRowsBackup = rows;
				VsguiRebuildAuthoredView();
			}
			else
			{
				content.SetChildren(rows);
			}
			VsguiCommitSort(columnKey, ascending);
		}
		@ GuiMethod void SetColumnComparator(string columnKey, fn(string, string) -> int comparator)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			columnComparators[columnKey] = comparator;
		}
		@ GuiMethod void ResizeColumn(string columnKey, double width)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(columnIndices.has(columnKey), "Unknown table column");
			TableColumn column = GetColumns()[columnIndices[columnKey]];
			VsguiApplyColumnResize(column, width);
		}
		void VsguiApplyColumnResize(TableColumn column, double width)
		{
			if (column == nullptr || column.IsDisposed()) return;
			double clamped = min(column.GetMaxWidth(), max(column.GetMinWidth(), width));
			if (clamped <= 0.0) clamped = 1.0;
			if (!column.IsColumnWidthBound())
			{
				column.SetColumnWidth(clamped);
			}
			else
			{
				column.SetWidth(Length(clamped));
			}
			VsguiLayoutColumns();
			ColumnResized.broadcast(this, VsguiColumnKey(column), clamped);
		}
		@ GuiMethod array<string> GetColumnOrder() const
		{
			array<string> order = array<string>();
			array<TableColumn> cols = GetColumns();
			for (int64 index = 0; index < len(cols); index++)
			{
				string key = cols[index].GetKey();
				if (key == "") key = cols[index].GetId();
				if (key == "") key = to_string(index);
				order.push(key);
			}
			return order;
		}
		@ GuiMethod void MoveColumn(string columnKey, int64 targetIndex)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(columnIndices.has(columnKey), "Unknown table column");
			array<string> order = GetColumnOrder();
			int64 fromIndex = columnIndices[columnKey];
			int64 clampedTarget = max(0i64, min(targetIndex, len(order) - 1));
			if (fromIndex == clampedTarget) return;
			order.remove_at(fromIndex);
			array<string> nextOrder = array<string>();
			for (int64 i = 0; i < len(order); i++)
			{
				if (i == clampedTarget) nextOrder.push(columnKey);
				nextOrder.push(order[i]);
			}
			if (clampedTarget >= len(order)) nextOrder.push(columnKey);
			ReorderColumns(nextOrder);
		}
		@ GuiMethod void ReorderColumns(array<string> columnKeys)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			array<TableColumn> currentCols = GetColumns();
			assert(len(columnKeys) == len(currentCols), "Column reorder must include every column");
			array<int64> perm = array<int64>();
			map<string, bool> seen = map<string, bool>();
			for (string k : columnKeys)
			{
				assert(columnIndices.has(k) && !seen.has(k), "Invalid column reorder permutation");
				seen[k] = true;
				perm.push(columnIndices[k]);
			}
			array<Widget> nextHeaders = array<Widget>();
			for (int64 oldIdx : perm)
			{
				nextHeaders.push(currentCols[oldIdx]);
			}
			if (IsVirtualized() && virtualDefaults)
			{
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				if (data != nullptr)
				{
					array<string> rowKeys = len(virtualAllKeys) > 0 ? virtualAllKeys : VsguiGetVirtualRows().GetKeys();
					for (string rk : rowKeys)
					{
						if (!data.Rows.has(rk)) continue;
						array<string> oldCells = data.Rows[rk];
						array<string> newCells = array<string>();
						for (int64 oldIdx : perm)
						{
							newCells.push(oldCells[oldIdx]);
						}
						data.Rows[rk] = newCells;
					}
				}
			}
			array<Widget> authored = VsguiCollectAuthoredRows();
			for (Widget rowWidget : authored)
			{
				array<Widget> oldCells = rowWidget.GetChildren();
				if (len(oldCells) != len(perm)) continue;
				array<Widget> newCells = array<Widget>();
				for (int64 oldIdx : perm)
				{
					newCells.push(oldCells[oldIdx]);
				}
				rowWidget.SetChildren(newCells);
			}
			headers.SetChildren(nextHeaders);
			VsguiRefreshColumns();
			if (IsVirtualized() && virtualDefaults)
			{
				RefreshVirtualItems();
			}
			ColumnsReordered.broadcast(this, GetColumnOrder());
		}
		void VsguiCommitColumnDrag(TableColumn column, double pointerX)
		{
			if (column == nullptr || column.IsDisposed()) return;
			array<TableColumn> cols = GetColumns();
			if (len(cols) <= 1) return;
			int64 targetIndex = len(cols) - 1;
			for (int64 i = 0; i < len(cols); i++)
			{
				double cx = cols[i].__GetNativeHandle().HasLayout() ? cols[i].__GetNativeHandle().GetLayoutValue(0) : 0.0;
				double cw = cols[i].__GetNativeHandle().HasLayout() ? cols[i].__GetNativeHandle().GetLayoutValue(2) : cols[i].GetColumnWidth();
				if (pointerX < cx + cw * 0.5)
				{
					targetIndex = i;
					break;
				}
			}
			MoveColumn(VsguiColumnKey(column), targetIndex);
		}
		@ GuiMethod void PinColumn(string columnKey, bool pinned)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(columnIndices.has(columnKey), "Unknown table column");
			TableColumn col = GetColumns()[columnIndices[columnKey]];
			if (!col.IsPinnedBound())
			{
				col.SetPinned(pinned);
			}
			col.SetClass("gui-column-pinned", pinned);
			VsguiApplyPinnedColumns();
		}
		@ GuiMethod bool IsColumnPinned(string columnKey) const
		{
			if (!columnIndices.has(columnKey)) return false;
			return GetColumns()[columnIndices[columnKey]].GetPinned();
		}
		@ GuiMethod array<string> GetPinnedColumns() const
		{
			array<string> result = array<string>();
			array<TableColumn> cols = GetColumns();
			for (int64 i = 0; i < len(cols); i++)
			{
				if (cols[i].GetPinned())
				{
					result.push(VsguiColumnKey(cols[i]));
				}
			}
			return result;
		}
		void VsguiApplyPinnedColumns()
		{
			if (IsDisposed()) return;
			double sx = this.__GetNativeHandle().HasLayout() ? GetActualScrollX() : GetScrollX();
			if (sx < 0.0) sx = 0.0;
			string tx = sx > 0.0 ? ("translate(" + to_string(sx) + "px, 0px)") : "";
			array<TableColumn> cols = GetColumns();
			for (int64 i = 0; i < len(cols); i++)
			{
				bool isPinned = cols[i].GetPinned();
				cols[i].SetClass("gui-column-pinned", isPinned);
				string want = isPinned ? tx : "";
				if (cols[i].GetTransform() != want)
				{
					cols[i].SetTransform(want);
				}
			}
			for (Widget row : content.GetChildren())
			{
				if (!try_cast<TableRow>(row).has_value()) continue;
				int64 count = min(row.GetChildCount(), len(cols));
				for (int64 i = 0; i < count; i++)
				{
					Widget cell = row.GetChild(i);
					bool isPinned = cols[i].GetPinned();
					cell.SetClass("gui-cell-pinned", isPinned);
					string want = isPinned ? tx : "";
					if (cell.GetTransform() != want)
					{
						cell.SetTransform(want);
					}
				}
			}
		}
		@ GuiMethod void SetCellValidator(fn(string, string, string) -> string validator)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			cellValidator = optional<fn(string, string, string) -> string>(validator);
		}
		@ GuiMethod bool BeginEdit(string rowKey, string columnKey)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0 && !IsDisposed(), "Invalid table edit");
			if (!columnIndices.has(columnKey)) return false;
			TableColumn col = GetColumns()[columnIndices[columnKey]];
			if (!col.GetEditable()) return false;
			if (!VsguiHasTableRow(rowKey)) return false;
			if (isEditing)
			{
				CancelEdit();
			}
			string currentText = GetCellText(rowKey, columnKey);
			isEditing = true;
			editingRowKey = rowKey;
			editingColumnKey = columnKey;
			editingOriginalText = currentText;
			editingDraft = currentText;
			editingError = "";
			VsguiAttachCellEditor();
			CellEditStarted.broadcast(this, rowKey, columnKey);
			return true;
		}
		@ GuiMethod void SetEditDraft(string text)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!isEditing) return;
			editingDraft = text;
			if (cellEditor != nullptr && !cellEditor.IsDisposed() && cellEditor.GetValue() != text)
			{
				cellEditor.SetValue(text);
			}
		}
		@ GuiMethod string GetEditDraft() const
		{
			if (!isEditing) return "";
			if (cellEditor != nullptr && !cellEditor.IsDisposed())
			{
				return cellEditor.GetValue();
			}
			return editingDraft;
		}
		@ GuiMethod bool CommitEdit()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!isEditing) return false;
			string candidate = GetEditDraft();
			string rowKey = editingRowKey;
			string colKey = editingColumnKey;
			if (cellValidator.has_value())
			{
				string err = cellValidator.get()(rowKey, colKey, candidate);
				if (err != "")
				{
					editingError = err;
					if (cellEditor != nullptr && !cellEditor.IsDisposed())
					{
						cellEditor.SetClass("gui-invalid", true);
					}
					TableCellEditEvent failEv = TableCellEditEvent();
					failEv.RowKey = rowKey;
					failEv.ColumnKey = colKey;
					failEv.Value = candidate;
					failEv.Error = err;
					CellEditValidationFailed.broadcast(this, failEv);
					return false;
				}
			}
			isEditing = false;
			VsguiDetachCellEditor();
			editingRowKey = "";
			editingColumnKey = "";
			editingOriginalText = "";
			editingDraft = "";
			editingError = "";
			if (VsguiHasTableRow(rowKey) && columnIndices.has(colKey))
			{
				SetCellText(rowKey, colKey, candidate);
			}
			TableCellEditEvent commitEv = TableCellEditEvent();
			commitEv.RowKey = rowKey;
			commitEv.ColumnKey = colKey;
			commitEv.Value = candidate;
			CellEditCommitted.broadcast(this, commitEv);
			return true;
		}
		@ GuiMethod void CancelEdit()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!isEditing) return;
			string rowKey = editingRowKey;
			string colKey = editingColumnKey;
			isEditing = false;
			VsguiDetachCellEditor();
			editingRowKey = "";
			editingColumnKey = "";
			editingOriginalText = "";
			editingDraft = "";
			editingError = "";
			CellEditCancelled.broadcast(this, rowKey, colKey);
		}
		@ GuiMethod bool IsEditing() const
		{
			return isEditing;
		}
		@ GuiMethod string GetEditingRowKey() const
		{
			return editingRowKey;
		}
		@ GuiMethod string GetEditingColumnKey() const
		{
			return editingColumnKey;
		}
		@ GuiMethod string GetEditingError() const
		{
			return editingError;
		}
		@ GuiMethod void SetFilterText(string query)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			filterText = query;
			customFilter = optional<fn(string, array<string>) -> bool>();
			hasActiveFilter = (query != "");
			VsguiApplyFilterAndGroup();
		}
		@ GuiMethod void SetRowFilter(fn(string, array<string>) -> bool predicate)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			filterText = "";
			customFilter = optional<fn(string, array<string>) -> bool>(predicate);
			hasActiveFilter = true;
			VsguiApplyFilterAndGroup();
		}
		@ GuiMethod void ClearFilter()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			filterText = "";
			customFilter = optional<fn(string, array<string>) -> bool>();
			hasActiveFilter = false;
			VsguiApplyFilterAndGroup();
		}
		@ GuiMethod int64 GetFilteredRowCount() const
		{
			if (IsVirtualized())
			{
				return VsguiGetVirtualRows().Count();
			}
			int64 count = 0;
			for (Widget child : content.GetChildren())
			{
				if (try_cast<TableRow>(child).has_value() && child.GetVisibility() != Visibility::Collapsed)
				{
					count++;
				}
			}
			return count;
		}
		@ GuiMethod void GroupBy(string columnKey)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(columnIndices.has(columnKey), "Unknown table column");
			groupedColumn = columnKey;
			collapsedGroups = map<string, bool>();
			VsguiApplyFilterAndGroup();
		}
		@ GuiMethod void ClearGroup()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (groupedColumn == "") return;
			groupedColumn = "";
			collapsedGroups = map<string, bool>();
			VsguiApplyFilterAndGroup();
		}
		@ GuiMethod void ToggleGroup(string groupValue)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (groupedColumn == "") return;
			bool collapsed = collapsedGroups.has(groupValue) && collapsedGroups[groupValue];
			collapsedGroups[groupValue] = !collapsed;
			VsguiApplyFilterAndGroup();
		}
		@ GuiMethod bool IsGroupExpanded(string groupValue) const
		{
			return !(collapsedGroups.has(groupValue) && collapsedGroups[groupValue]);
		}
		@ GuiMethod array<string> GetGroupValues() const
		{
			return groupOrder;
		}
		@ GuiMethod string GetGroupedColumn() const
		{
			return groupedColumn;
		}
		void VsguiCommitSort(string columnKey, bool ascending)
		{
			sortedColumn = columnKey;
			sortAscending = ascending;
			for (TableColumn column : GetColumns())
			{
				string key = VsguiColumnKey(column);
				column.SetClass("gui-sort-ascending", key == columnKey && ascending);
				column.SetClass("gui-sort-descending", key == columnKey && !ascending);
			}
			Sorted.broadcast(this, columnKey, ascending);
		}

		void VsguiColumnClicked(TableColumn column)
		{
			string key = VsguiColumnKey(column);
			ColumnClicked.broadcast(this, key);
			if (IsDisposed() || column.IsDisposed() || !GetAutoSort() || !column.GetSortable() || (IsVirtualized() && !virtualDefaults)) return;
			for (TableColumn attached : GetColumns())
			{
				if (attached != column)
				{
					continue;
				}
				key = VsguiColumnKey(column);
				SortBy(key, sortedColumn != key || !sortAscending);
				return;
			}
		}
		void VsguiRefreshTable()
		{
			if (rebuilding || IsDisposed() || VsguiApplyingVirtualRows()) return;
			tableDirty = true;
			bool completed = false;
			try
			{
				rebuilding = true;
				for (int pass = 0; pass < 32; pass++)
				{
					if (IsDisposed())
					{
						completed = true;
						return;
					}
					array<Widget> rows = array<Widget>();
					array<Widget> columns = array<Widget>();
					for (Widget child : content.GetChildren())
					{
						if (VsguiIsVirtualSpacer(child))
						{
							continue;
						}
						optional<TableColumn> column = try_cast<TableColumn>(child);
						if (column.has_value())
						{
							columns.push(child);
						}
						else if (try_cast<TableGroupHeader>(child).has_value())
						{
							rows.push(child);
						}
						else
						{
							assert(try_cast<TableRow>(child).has_value(), "Table content requires TableColumn or TableRow");
							rows.push(child);
						}
					}
					if (len(columns) != 0)
					{
						content.SetChildren(rows);
						headers.SetChildren(columns);
					}
					VsguiRefreshColumns();
					// Consume this pass before invoking a user hook. A nested content
					// notification must be drained while structural changes are allowed.
					tableDirty = false;
					RefreshItems();
					if (!tableDirty || IsDisposed())
					{
						completed = true;
						return;
					}
				}
				assert(false, "Table refresh did not stabilize");
			}
			finally
			{
				if (!completed)
				{
					tableDirty = true;
				}
				rebuilding = false;
			}
		}
		void VsguiRefreshColumns()
		{
			tableDirty = true;
			map<string, int64> next = map<string, int64>();
			int64 index = 0;
			for (Widget child : headers.GetChildren())
			{
				optional<TableColumn> column = try_cast<TableColumn>(child);
				assert(column.has_value(), "Table header requires TableColumn");
				string key = column.get().GetKey();
				if (key == "")
				{
					key = column.get().GetId();
				}
				if (key == "")
				{
					key = to_string(index);
				}
				assert(!next.has(key), "Table column keys must be unique");
				next[key] = index++;
			}
			columnIndices = next;
			for (weak<TableColumn> old : attachedColumns)
			{
				TableColumn column = old.lock();
				if (column != nullptr && !column.IsDisposed())
				{
					column.VsguiReleaseTable(this);
				}
			}
			attachedColumns = array<weak<TableColumn>>();
			for (TableColumn column : GetColumns())
			{
				column.VsguiSetTable(this);
				attachedColumns.push(weak<TableColumn>(column));
			}
			VsguiLayoutColumns();
			tableDirty = false;
		}
		void VsguiLayoutColumns()
		{
			array<TableColumn> columns = GetColumns();
			for (Widget row : content.GetChildren())
			{
				if (!try_cast<TableRow>(row).has_value())
				{
					continue;
				}
				assert(row.GetChildCount() == len(columns), "Table row must have one cell per column (got=" + to_string(row.GetChildCount()) + ", expected=" + to_string(len(columns)) + ", key=" + cast<TableRow>(row).GetEffectiveKey() + ")");
				for (int64 index = 0; index < len(columns); index++)
				{
					row.GetChild(index).SetWidth(Length(columns[index].GetColumnWidth()));
				}
			}
			VsguiApplyPinnedColumns();
			if (isEditing && (cellEditor == nullptr || cellEditor.IsDisposed() || cellEditor.GetParent() == nullptr))
			{
				VsguiAttachCellEditor();
			}
		}
	protected:
		bool VsguiSupportsVirtualRows() const override
		{
			return true;
		}
		bool VsguiAcceptVirtualRow(CollectionItem row) const override
		{
			return try_cast<TableRow>(row).has_value();
		}
		void VsguiConfigureVirtualSource(bool builtin) override
		{
			virtualDefaults = builtin;
			if (!builtin)
			{
				virtualAllKeys = array<string>();
			}
		}
		void OnInitialized() override
		{
			VsguiRefreshTable();
		}
		void VsguiItemsChanged() override
		{
			VsguiLayoutColumns();
		}
		void OnScrollXChanged()
		{
			VsguiApplyPinnedColumns();
		}
		void VsguiSelectionChanged(string key) override
		{
			SelectionChanged.broadcast(this, key);
		}
		void VsguiSelectedKeysChanged(array<string> keys) override
		{
			SelectedKeysChanged.broadcast(this, keys);
		}
		void VsguiItemActivated(string key) override
		{
			ItemActivated.broadcast(this, key);
		}
	private:
		array<string> VsguiSortVirtualKeyList(array<string> order, VS::Gui::Internal::VirtualTableData data, string columnKey, bool ascending) const
		{
			int64 columnIndex = columnIndices[columnKey];
			TableColumn sortCol = GetColumns()[columnIndex];
			string sortType = sortCol.GetSortType();
			bool hasCustom = columnComparators.has(columnKey);
			array<string> values = array<string>();
			for (string key : order)
			{
				values.push(data.Rows[key][columnIndex]);
			}
			for (int64 width = 1; width < len(order); width *= 2)
			{
				array<string> merged = array<string>();
				array<string> mergedValues = array<string>();
				for (int64 start = 0; start < len(order); start += width * 2)
				{
					int64 middle = min(start + width, len(order));
					int64 end = min(start + width * 2, len(order));
					int64 left = start, right = middle;
					while (left < middle || right < end)
					{
						int cmp = 0;
						if (left < middle && right < end)
						{
							cmp = hasCustom ? columnComparators[columnKey](values[right], values[left]) : VS::Gui::Internal::CompareTypedCell(values[right], values[left], sortType);
						}
						bool takeRight = right < end && (left == middle || (ascending ? cmp < 0 : cmp > 0));
						int64 index = takeRight ? right++: left++;
						merged.push(order[index]);
						mergedValues.push(values[index]);
					}
				}
				order = merged;
				values = mergedValues;
			}
			return order;
		}
		array<Widget> VsguiSortAuthoredRowWidgets(array<Widget> rows, string columnKey, bool ascending) const
		{
			int64 columnIndex = columnIndices[columnKey];
			TableColumn sortCol = GetColumns()[columnIndex];
			string sortType = sortCol.GetSortType();
			bool hasCustom = columnComparators.has(columnKey);
			array<string> values = array<string>();
			for (Widget row : rows)
			{
				values.push(VsguiReadRowCellText(cast<TableRow>(row), columnIndex));
			}
			// Stable bottom-up merge: read each cell once, keep equal rows in authored order.
			for (int64 width = 1; width < len(rows); width *= 2)
			{
				array<Widget> merged = array<Widget>();
				array<string> keys = array<string>();
				for (int64 start = 0; start < len(rows); start += width * 2)
				{
					int64 middle = min(start + width, len(rows));
					int64 end = min(start + width * 2, len(rows));
					int64 left = start;
					int64 right = middle;
					while (left < middle || right < end)
					{
						int cmp = 0;
						if (left < middle && right < end)
						{
							cmp = hasCustom ? columnComparators[columnKey](values[right], values[left]) : VS::Gui::Internal::CompareTypedCell(values[right], values[left], sortType);
						}
						bool takeRight = right < end && (left == middle || (ascending ? cmp < 0 : cmp > 0));
						int64 index = takeRight ? right++: left++;
						merged.push(rows[index]);
						keys.push(values[index]);
					}
				}
				rows = merged;
				values = keys;
			}
			return rows;
		}
		bool VsguiHasTableRow(string rowKey) const
		{
			if (IsVirtualized() && virtualDefaults)
			{
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				return data != nullptr && data.Rows.has(rowKey);
			}
			return FindItem(rowKey) != nullptr;
		}
		string VsguiReadRowCellText(TableRow row, int64 colIndex) const
		{
			if (row == nullptr || colIndex < 0 || colIndex >= row.GetChildCount()) return "";
			if (isEditing && row.GetEffectiveKey() == editingRowKey && columnIndices.has(editingColumnKey) && columnIndices[editingColumnKey] == colIndex)
			{
				return editingOriginalText;
			}
			return row.GetChild(colIndex).GetText();
		}
		array<Widget> VsguiCollectAuthoredRows()
		{
			if (len(authoredRowsBackup) > 0)
			{
				return authoredRowsBackup;
			}
			array<Widget> rows = array<Widget>();
			for (Widget child : content.GetChildren())
			{
				if (try_cast<TableRow>(child).has_value())
				{
					rows.push(child);
				}
			}
			return rows;
		}
		bool VsguiRowMatchesFilter(string rowKey, array<string> cells) const
		{
			if (!hasActiveFilter) return true;
			if (customFilter.has_value())
			{
				return customFilter.get()(rowKey, cells);
			}
			if (filterText == "") return true;
			for (string cell : cells)
			{
				if (VS::Gui::__NativeWidget::ContainsTextIgnoreCase(cell, filterText))
				{
					return true;
				}
			}
			return false;
		}
		void VsguiApplyFilterAndGroup()
		{
			if (IsVirtualized())
			{
				if (!virtualDefaults) return;
				VS::Gui::Internal::VirtualTableData data = virtualData.lock();
				if (data == nullptr) return;
				if (len(virtualAllKeys) == 0)
				{
					virtualAllKeys = VsguiGetVirtualRows().GetKeys();
				}
				array<string> filtered = array<string>();
				for (string rk : virtualAllKeys)
				{
					if (data.Rows.has(rk) && VsguiRowMatchesFilter(rk, data.Rows[rk]))
					{
						filtered.push(rk);
					}
				}
				if (groupedColumn != "" && columnIndices.has(groupedColumn))
				{
					int64 gCol = columnIndices[groupedColumn];
					array<string> gOrder = array<string>();
					map<string, array<string>> buckets = map<string, array<string>>();
					for (string rk : filtered)
					{
						string gv = data.Rows[rk][gCol];
						if (!buckets.has(gv))
						{
							buckets[gv] = array<string>();
							gOrder.push(gv);
						}
						buckets[gv].push(rk);
					}
					groupOrder = gOrder;
					array<string> grouped = array<string>();
					for (string gv : gOrder)
					{
						if (IsGroupExpanded(gv))
						{
							for (string rk : buckets[gv])
							{
								grouped.push(rk);
							}
						}
					}
					filtered = grouped;
				}
				else
				{
					groupOrder = array<string>();
				}
				VsguiGetVirtualRows().SetKeys(filtered);
				RefreshItems();
				return;
			}
			if (len(authoredRowsBackup) == 0)
			{
				authoredRowsBackup = VsguiCollectAuthoredRows();
			}
			VsguiRebuildAuthoredView();
			if (!hasActiveFilter && groupedColumn == "")
			{
				authoredRowsBackup = array<Widget>();
			}
		}
		void VsguiRebuildAuthoredView()
		{
			applyingViewTransform = true;
			try
			{
				array<Widget> matching = array<Widget>();
				int64 colCount = len(GetColumns());
				for (Widget rowWidget : authoredRowsBackup)
				{
					if (rowWidget.IsDisposed()) continue;
					TableRow row = cast<TableRow>(rowWidget);
					string rk = row.GetEffectiveKey();
					if (rk == "") rk = row.GetKey();
					array<string> cells = array<string>();
					for (int64 c = 0; c < colCount; c++)
					{
						cells.push(VsguiReadRowCellText(row, c));
					}
					if (VsguiRowMatchesFilter(rk, cells))
					{
						row.SetVisibility(Visibility::Visible);
						matching.push(row);
					}
				}
				if (groupedColumn != "" && columnIndices.has(groupedColumn))
				{
					int64 gCol = columnIndices[groupedColumn];
					array<string> gOrder = array<string>();
					map<string, array<Widget>> buckets = map<string, array<Widget>>();
					for (Widget rowWidget : matching)
					{
						string gv = VsguiReadRowCellText(cast<TableRow>(rowWidget), gCol);
						if (!buckets.has(gv))
						{
							buckets[gv] = array<Widget>();
							gOrder.push(gv);
						}
						buckets[gv].push(rowWidget);
					}
					groupOrder = gOrder;
					array<Widget> children = array<Widget>();
					weak<TableView> selfWeak = weak<TableView>(this);
					for (string gv : gOrder)
					{
						bool expanded = IsGroupExpanded(gv);
						TableGroupHeader hdr = TableGroupHeader::Create();
						hdr.VsguiSetGroupValue(gv);
						hdr.SetText((expanded ? "[-] " : "[+] ") + gv + " (" + to_string(len(buckets[gv])) + ")");
						hdr.AddClicked([selfWeak, gv](Button sender) -> void
						{
							TableView t = selfWeak.lock();
							if (t != nullptr && !t.IsDisposed())
							{
								t.ToggleGroup(gv);
							}
						});
						children.push(hdr);
						if (expanded)
						{
							for (Widget rowWidget : buckets[gv])
							{
								children.push(rowWidget);
							}
						}
					}
					content.SetChildren(children);
				}
				else
				{
					groupOrder = array<string>();
					content.SetChildren(matching);
				}
			}
			finally
			{
				applyingViewTransform = false;
			}
			VsguiLayoutColumns();
			RefreshItems();
		}
		void VsguiAttachCellEditor()
		{
			if (!isEditing || !columnIndices.has(editingColumnKey)) return;
			CollectionItem item = FindItem(editingRowKey);
			if (item == nullptr || item.IsDisposed()) return;
			TableRow row = cast<TableRow>(item);
			int64 colIndex = columnIndices[editingColumnKey];
			if (colIndex < 0 || colIndex >= row.GetChildCount()) return;
			VsguiDetachCellEditor();
			Widget origCell = row.GetChild(colIndex);
			TextBox editor = TextBox::Create().Value(editingDraft).Width(Length(GetColumns()[colIndex].GetColumnWidth()));
			editor.SetClass("gui-cell-editor", true);
			if (editingError != "") editor.SetClass("gui-invalid", true);
			weak<TableView> selfWeak = weak<TableView>(this);
			editor.AddTextChanged([selfWeak](TextBox sender, string text) -> void
			{
				TableView t = selfWeak.lock();
				if (t != nullptr && !t.IsDisposed() && t.isEditing)
				{
					t.editingDraft = text;
				}
			});
			editor.AddSubmitted([selfWeak](TextBox sender, string text) -> void
			{
				TableView t = selfWeak.lock();
				if (t != nullptr && !t.IsDisposed() && t.isEditing)
				{
					t.editingDraft = text;
					t.CommitEdit();
				}
			});
			editor.Subscribe("KeyDown", [selfWeak](Widget sender, Event input) -> void
			{
				if (input.Key == cast<int>(Key::Escape))
				{
					TableView t = selfWeak.lock();
					if (t != nullptr && !t.IsDisposed() && t.isEditing)
					{
						t.CancelEdit();
						input.PreventDefault();
						input.StopPropagation();
					}
				}
			});
			array<Widget> cells = row.GetChildren();
			hiddenEditCell = origCell;
			editingRow = weak<TableRow>(row);
			editingColumnIndex = colIndex;
			cellEditor = editor;
			cells[colIndex] = editor;
			row.SetChildren(cells);
			if (editor.IsMounted())
			{
				editor.Focus();
			}
		}
		void VsguiDetachCellEditor()
		{
			TableRow row = editingRow.lock();
			if (row != nullptr && !row.IsDisposed() && cellEditor != nullptr)
			{
				array<Widget> cells = row.GetChildren();
				if (editingColumnIndex >= 0 && editingColumnIndex < len(cells) &&
					cells[editingColumnIndex].__GetNativeHandle().GetId() == cellEditor.__GetNativeHandle().GetId())
				{
					Widget restored = hiddenEditCell;
					if (restored == nullptr || restored.IsDisposed())
					{
						restored = VS::Gui::Text::Create().Text(editingOriginalText);
					}
					cells[editingColumnIndex] = restored;
					row.SetChildren(cells);
				}
			}
			if (cellEditor != nullptr && !cellEditor.IsDisposed())
			{
				cellEditor.Dispose();
			}
			cellEditor = nullptr;
			hiddenEditCell = nullptr;
			editingRow = weak<TableRow>();
			editingColumnIndex = -1;
		}
		weak<VS::Gui::Internal::VirtualTableData> virtualData;
		bool virtualDefaults = false;
		array<string> virtualAllKeys;
		array<Widget> authoredRowsBackup;
		bool applyingViewTransform = false;
		bool hasActiveFilter = false;
		string filterText;
		optional<fn(string, array<string>) -> bool> customFilter = optional<fn(string, array<string>) -> bool>();
		string groupedColumn;
		map<string, bool> collapsedGroups;
		array<string> groupOrder;
		map<string, fn(string, string) -> int> columnComparators;
		bool isEditing = false;
		string editingRowKey;
		string editingColumnKey;
		string editingOriginalText;
		string editingDraft;
		string editingError;
		TextBox cellEditor;
		Widget hiddenEditCell;
		weak<TableRow> editingRow;
		int64 editingColumnIndex = -1;
		optional<fn(string, string, string) -> string> cellValidator = optional<fn(string, string, string) -> string>();
		string VsguiColumnKey(TableColumn column) const
		{
			array<TableColumn> columns = GetColumns();
			for (int64 index = 0; index < len(columns); index++)
			{
				if (columns[index] != column)
				{
					continue;
				}
				string key = column.GetKey();
				if (key == "")
				{
					key = column.GetId();
				}
				return key == "" ? to_string(index) : key;
			}
			throw "Table column is no longer attached";
		}
		@ GuiProperty(Mark = "auto-sort") std::attribute<bool> AutoSort = std::attribute<bool>(true);
		@ GuiEvent(Mark = "selection-changed") std::multicast_delegate<VS::Gui::TableView, string> SelectionChanged = std::multicast_delegate<VS::Gui::TableView, string>();
		@ GuiEvent(Mark = "selected-keys-changed") std::multicast_delegate<VS::Gui::TableView, array<string>> SelectedKeysChanged = std::multicast_delegate<VS::Gui::TableView, array<string>>();
		@ GuiEvent(Mark = "item-activated") std::multicast_delegate<VS::Gui::TableView, string> ItemActivated = std::multicast_delegate<VS::Gui::TableView, string>();
		@ GuiEvent(Mark = "column-clicked") std::multicast_delegate<VS::Gui::TableView, string> ColumnClicked = std::multicast_delegate<VS::Gui::TableView, string>();
		@ GuiEvent(Mark = "sorted") std::multicast_delegate<VS::Gui::TableView, string, bool> Sorted = std::multicast_delegate<VS::Gui::TableView, string, bool>();
		@ GuiEvent(Mark = "column-resized") std::multicast_delegate<VS::Gui::TableView, string, double> ColumnResized = std::multicast_delegate<VS::Gui::TableView, string, double>();
		@ GuiEvent(Mark = "columns-reordered") std::multicast_delegate<VS::Gui::TableView, array<string>> ColumnsReordered = std::multicast_delegate<VS::Gui::TableView, array<string>>();
		@ GuiEvent(Mark = "cell-edit-started") std::multicast_delegate<VS::Gui::TableView, string, string> CellEditStarted = std::multicast_delegate<VS::Gui::TableView, string, string>();
		@ GuiEvent(Mark = "cell-edit-committed") std::multicast_delegate<VS::Gui::TableView, TableCellEditEvent> CellEditCommitted = std::multicast_delegate<VS::Gui::TableView, TableCellEditEvent>();
		@ GuiEvent(Mark = "cell-edit-cancelled") std::multicast_delegate<VS::Gui::TableView, string, string> CellEditCancelled = std::multicast_delegate<VS::Gui::TableView, string, string>();
		@ GuiEvent(Mark = "cell-edit-validation-failed") std::multicast_delegate<VS::Gui::TableView, TableCellEditEvent> CellEditValidationFailed = std::multicast_delegate<VS::Gui::TableView, TableCellEditEvent>();
		VS::Gui::Internal::ContentHost headers;
		map<string, int64> columnIndices;
		array<weak<TableColumn>> attachedColumns;
		string sortedColumn;
		bool sortAscending = true;
		bool rebuilding = false;
		bool tableDirty = true;
	};
}
