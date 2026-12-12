// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptRmlUiLayout.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <algorithm>
#include <map>

namespace VeroScript::RmlUi
{
	namespace
	{
		bool SetDimension(Rml::Element &Element, Rml::PropertyId Id, double Value)
		{
			const Rml::Property Next(static_cast<float>(Value), Rml::Unit::DP);
			const auto *Previous = Element.GetLocalProperty(Id);
			if (Previous && *Previous == Next)
			{
				return false;
			}
			Element.SetProperty(Id, Next);
			return true;
		}
		bool Settle(Rml::Context &Context, bool bChanged, std::string &Error)
		{
			if (bChanged && !Context.Update())
			{
				Error = "rmlui.update_failed";
				return false;
			}
			return true;
		}
	} // namespace

	bool UpdateContainerLayouts(Rml::Context &Context, const FLayoutElements &Elements,
	    const std::vector<Gui::FBackendNode> &Nodes,
	    const std::unordered_map<std::uint64_t, std::size_t> &NodeIndices,
	    const Gui::FViewport &Viewport,
	    std::string &Error)
	{
		if (std::none_of(Nodes.begin(), Nodes.end(),
		        [](const auto &Node)
		{
			return Node.Control.Kind == Gui::EControlKind::Grid ||
			    Node.Control.Kind == Gui::EControlKind::Splitter;
		}))
		{
			return true;
		}
		std::unordered_map<std::uint64_t, std::vector<const Gui::FBackendNode *>> Children;
		std::vector<std::size_t> Depth;
		Depth.reserve(Nodes.size());
		std::map<std::size_t, std::vector<const Gui::FBackendNode *>> Levels;
		for (const auto &Node : Nodes)
		{
			Children[Node.Parent].push_back(&Node);
			const bool bContainer =
			    Node.Control.Kind == Gui::EControlKind::Grid || Node.Control.Kind == Gui::EControlKind::Splitter;
			Depth.push_back((Node.Parent ? Depth[NodeIndices.at(Node.Parent)] : 0) + (bContainer ? 1 : 0));
			if (bContainer)
			{
				Levels[Depth.back()].push_back(&Node);
			}
		}
		// A splitter assigns both dimensions of its panes. Direct child containers
		// can use those definite content sizes without formatting the subtree first.
		std::unordered_map<std::uint64_t, Rml::Vector2f> PendingSizes;
		bool bPendingLayout = false;
		for (const auto &Level : Levels)
		{
			if (bPendingLayout && std::any_of(Level.second.begin(), Level.second.end(),
			        [&](const auto* Parent) { return !PendingSizes.count(Parent->Id); }))
			{
				if (!Settle(Context, true, Error)) return false;
				PendingSizes.clear();
				bPendingLayout = false;
			}
			bool bChanged = false;
			for (const auto *Parent : Level.second)
			{
				const auto Pending = PendingSizes.find(Parent->Id);
				const auto Size = Pending != PendingSizes.end() ? Pending->second :
				    Elements.at(Parent->Id)->GetBox().GetSize(Rml::BoxArea::Content) /
				        static_cast<float>(Viewport.DisplayScale);
				std::size_t ChildIndex = 0;
				if (Parent->Control.Kind == Gui::EControlKind::Grid)
				{
					const auto &O = Parent->Control;
					const float Scale = static_cast<float>(Viewport.DisplayScale);
					auto &Element = *Elements.at(Parent->Id);
					std::vector<Gui::FGridTrack> ActiveTracks;
					std::int64_t ActiveColumns = O.Columns;
					if (!O.ResponsiveBreakpoints.empty())
					{
						for (const auto &Bp : O.ResponsiveBreakpoints)
						{
							if (Bp.MinWidth <= static_cast<double>(Size.x) + 1e-6)
							{
								if (!Bp.ColumnTracks.empty())
								{
									ActiveTracks = Bp.ColumnTracks;
									ActiveColumns = static_cast<std::int64_t>(ActiveTracks.size());
								}
								else if (Bp.Columns > 0)
								{
									ActiveTracks.clear();
									ActiveColumns = Bp.Columns;
								}
							}
						}
					}
					if (ActiveTracks.empty() && !O.ColumnTracks.empty() && O.ResponsiveBreakpoints.empty())
					{
						ActiveTracks = O.ColumnTracks;
						ActiveColumns = static_cast<std::int64_t>(ActiveTracks.size());
					}
					std::vector<const Gui::FBackendNode *> VisibleChildren;
					bool bHasSpan = false;
					for (const auto *Child : Children[Parent->Id])
					{
						if (Gui::IsFloatingControl(Child->Control.Kind) ||
						    Child->Properties.Visibility == Gui::EVisibility::Collapsed)
						{
							continue;
						}
						VisibleChildren.push_back(Child);
						if (Child->Control.ColumnSpan > 1 || Child->Control.RowSpan > 1)
						{
							bHasSpan = true;
						}
					}
					const bool bAdvanced = !ActiveTracks.empty() || !O.RowTracks.empty() || bHasSpan || !O.ResponsiveBreakpoints.empty();
					if (!bAdvanced)
					{
						const double Width = std::max(0.0, (Size.x - Parent->Properties.Gap * (ActiveColumns - 1)) / ActiveColumns);
						// Literal image/text content participates in the same cell flow as authored children.
						for (int Index = 0; Index < Element.GetNumChildren(); ++Index)
						{
							bChanged = SetDimension(*Element.GetChild(Index), Rml::PropertyId::Width, Width) || bChanged;
						}
						continue;
					}
					if (ActiveTracks.empty())
					{
						ActiveTracks.assign(static_cast<std::size_t>(std::max<std::int64_t>(1, ActiveColumns)),
						    Gui::FGridTrack{Gui::EGridTrackUnit::Fractional, 1.0});
					}
					const std::size_t NumCols = ActiveTracks.size();
					const double Gap = Parent->Properties.Gap;
					struct FPlacement
					{
						const Gui::FBackendNode *Node = nullptr;
						std::size_t Row = 0, Col = 0, ColSpan = 1, RowSpan = 1;
					};
					std::vector<FPlacement> Placements;
					Placements.reserve(VisibleChildren.size());
					std::vector<std::vector<bool>> Occupied;
					const auto EnsureRows = [&](std::size_t Count)
					{
						while (Occupied.size() < Count)
						{
							Occupied.emplace_back(NumCols, false);
						}
					};
					std::size_t CursorRow = 0, CursorCol = 0;
					for (const auto *Child : VisibleChildren)
					{
						const std::size_t CSpan = static_cast<std::size_t>(
						    std::clamp<std::int64_t>(Child->Control.ColumnSpan, 1, static_cast<std::int64_t>(NumCols)));
						const std::size_t RSpan = static_cast<std::size_t>(std::max<std::int64_t>(1, Child->Control.RowSpan));
						while (true)
						{
							if (CursorCol + CSpan > NumCols)
							{
								CursorCol = 0;
								++CursorRow;
							}
							EnsureRows(CursorRow + RSpan);
							bool bFree = true;
							for (std::size_t R = CursorRow; R < CursorRow + RSpan && bFree; ++R)
							{
								for (std::size_t C = CursorCol; C < CursorCol + CSpan && bFree; ++C)
								{
									if (Occupied[R][C]) bFree = false;
								}
							}
							if (bFree)
							{
								for (std::size_t R = CursorRow; R < CursorRow + RSpan; ++R)
								{
									for (std::size_t C = CursorCol; C < CursorCol + CSpan; ++C)
									{
										Occupied[R][C] = true;
									}
								}
								Placements.push_back({Child, CursorRow, CursorCol, CSpan, RSpan});
								CursorCol += CSpan;
								break;
							}
							++CursorCol;
						}
					}
					const std::size_t NumRows = Occupied.size();
					std::vector<double> ColWidths(NumCols, 0.0);
					double FixedAutoSum = 0.0;
					double TotalFr = 0.0;
					for (std::size_t C = 0; C < NumCols; ++C)
					{
						if (ActiveTracks[C].Unit == Gui::EGridTrackUnit::Pixel)
						{
							ColWidths[C] = ActiveTracks[C].Value;
							FixedAutoSum += ColWidths[C];
						}
						else if (ActiveTracks[C].Unit == Gui::EGridTrackUnit::Auto)
						{
							double MaxW = 0.0;
							for (const auto &P : Placements)
							{
								if (P.Col == C && P.ColSpan == 1)
								{
									double W = 0.0;
									if (P.Node->Properties.Width.Unit == Gui::ELengthUnit::Pixel)
									{
										W = P.Node->Properties.Width.Value;
									}
									else
									{
										W = Elements.at(P.Node->Id)->GetBox().GetSize(Rml::BoxArea::Border).x / Scale;
									}
									MaxW = std::max(MaxW, W);
								}
							}
							ColWidths[C] = MaxW;
							FixedAutoSum += ColWidths[C];
						}
						else
						{
							TotalFr += ActiveTracks[C].Value;
						}
					}
					const double TotalColGap = NumCols > 1 ? Gap * static_cast<double>(NumCols - 1) : 0.0;
					const double RemainingW = std::max(0.0, static_cast<double>(Size.x) - TotalColGap - FixedAutoSum);
					if (TotalFr > 0.0)
					{
						for (std::size_t C = 0; C < NumCols; ++C)
						{
							if (ActiveTracks[C].Unit == Gui::EGridTrackUnit::Fractional)
							{
								ColWidths[C] = RemainingW * (ActiveTracks[C].Value / TotalFr);
							}
						}
					}
					std::vector<double> ColX(NumCols, Parent->Properties.Padding.Left);
					for (std::size_t C = 1; C < NumCols; ++C)
					{
						ColX[C] = ColX[C - 1] + ColWidths[C - 1] + Gap;
					}
					// Assign widths first; if wrapping/text height depends on width, settle once before row heights.
					bool bWidthChanged = false;
					for (const auto &P : Placements)
					{
						double SpanW = Gap * static_cast<double>(P.ColSpan - 1);
						for (std::size_t C = P.Col; C < P.Col + P.ColSpan; ++C)
						{
							SpanW += ColWidths[C];
						}
						bWidthChanged = SetDimension(*Elements.at(P.Node->Id), Rml::PropertyId::Width, SpanW) || bWidthChanged;
					}
					if (bWidthChanged)
					{
						if (!Settle(Context, true, Error)) return false;
					}
					std::vector<double> RowHeights(NumRows, 0.0);
					double FixedRowSum = 0.0;
					double TotalRowFr = 0.0;
					for (std::size_t R = 0; R < NumRows; ++R)
					{
						const Gui::FGridTrack Track = R < O.RowTracks.size()
						    ? O.RowTracks[R]
						    : Gui::FGridTrack{Gui::EGridTrackUnit::Auto, 0.0};
						if (Track.Unit == Gui::EGridTrackUnit::Pixel)
						{
							RowHeights[R] = Track.Value;
							FixedRowSum += RowHeights[R];
						}
						else if (Track.Unit == Gui::EGridTrackUnit::Auto)
						{
							double MaxH = 0.0;
							for (const auto &P : Placements)
							{
								if (P.Row == R && P.RowSpan == 1)
								{
									double H = 0.0;
									if (P.Node->Properties.Height.Unit == Gui::ELengthUnit::Pixel)
									{
										H = P.Node->Properties.Height.Value;
									}
									else
									{
										H = Elements.at(P.Node->Id)->GetBox().GetSize(Rml::BoxArea::Border).y / Scale;
									}
									MaxH = std::max(MaxH, H);
								}
							}
							RowHeights[R] = MaxH;
							FixedRowSum += RowHeights[R];
						}
						else
						{
							TotalRowFr += Track.Value;
						}
					}
					const double TotalRowGap = NumRows > 1 ? Gap * static_cast<double>(NumRows - 1) : 0.0;
					if (TotalRowFr > 0.0)
					{
						const double RemainingH = std::max(0.0, static_cast<double>(Size.y) - TotalRowGap - FixedRowSum);
						for (std::size_t R = 0; R < NumRows; ++R)
						{
							if (R < O.RowTracks.size() && O.RowTracks[R].Unit == Gui::EGridTrackUnit::Fractional)
							{
								RowHeights[R] = RemainingH * (O.RowTracks[R].Value / TotalRowFr);
							}
						}
					}
					// Ensure multi-row spanned children fit inside their spanned rows.
					for (const auto &P : Placements)
					{
						if (P.RowSpan > 1)
						{
							double NeededH = P.Node->Properties.Height.Unit == Gui::ELengthUnit::Pixel
							    ? P.Node->Properties.Height.Value
							    : Elements.at(P.Node->Id)->GetBox().GetSize(Rml::BoxArea::Border).y / Scale;
							double SpanH = Gap * static_cast<double>(P.RowSpan - 1);
							for (std::size_t R = P.Row; R < P.Row + P.RowSpan; ++R) SpanH += RowHeights[R];
							if (NeededH > SpanH)
							{
								RowHeights[P.Row + P.RowSpan - 1] += (NeededH - SpanH);
							}
						}
					}
					std::vector<double> RowY(NumRows, Parent->Properties.Padding.Top);
					for (std::size_t R = 1; R < NumRows; ++R)
					{
						RowY[R] = RowY[R - 1] + RowHeights[R - 1] + Gap;
					}
					const double TotalContentH = NumRows > 0
					    ? (RowY.back() - Parent->Properties.Padding.Top + RowHeights.back())
					    : 0.0;
					const Rml::Property RelPos(Rml::Style::Position::Relative);
					const auto *PrevGridPos = Element.GetLocalProperty(Rml::PropertyId::Position);
					if (!PrevGridPos || *PrevGridPos != RelPos)
					{
						Element.SetProperty(Rml::PropertyId::Position, RelPos);
						bChanged = true;
					}
					bChanged = SetDimension(Element, Rml::PropertyId::MinHeight, TotalContentH) || bChanged;
					const Rml::Property AbsPos(Rml::Style::Position::Absolute);
					for (const auto &P : Placements)
					{
						auto &ChildEl = *Elements.at(P.Node->Id);
						const auto *PrevPos = ChildEl.GetLocalProperty(Rml::PropertyId::Position);
						if (!PrevPos || *PrevPos != AbsPos)
						{
							ChildEl.SetProperty(Rml::PropertyId::Position, AbsPos);
							bChanged = true;
						}
						double SpanW = Gap * static_cast<double>(P.ColSpan - 1);
						for (std::size_t C = P.Col; C < P.Col + P.ColSpan; ++C) SpanW += ColWidths[C];
						double SpanH = Gap * static_cast<double>(P.RowSpan - 1);
						for (std::size_t R = P.Row; R < P.Row + P.RowSpan; ++R) SpanH += RowHeights[R];
						bChanged = SetDimension(ChildEl, Rml::PropertyId::Left, ColX[P.Col]) || bChanged;
						bChanged = SetDimension(ChildEl, Rml::PropertyId::Top, RowY[P.Row]) || bChanged;
						bChanged = SetDimension(ChildEl, Rml::PropertyId::Width, SpanW) || bChanged;
						if (P.RowSpan > 1 || (P.Row < O.RowTracks.size() && O.RowTracks[P.Row].Unit != Gui::EGridTrackUnit::Auto))
						{
							bChanged = SetDimension(ChildEl, Rml::PropertyId::Height, SpanH) || bChanged;
						}
					}
					continue;
				}
				for (const auto *Child : Children[Parent->Id])
				{
					if (Gui::IsFloatingControl(Child->Control.Kind) ||
					    Child->Properties.Visibility == Gui::EVisibility::Collapsed)
					{
						continue;
					}
					auto &Element = *Elements.at(Child->Id);
					const auto &O = Parent->Control;
					{
						const double Divider = std::min(O.DividerSize, double(O.bVertical ? Size.y : Size.x));
						const double Space = std::max(0.0, (O.bVertical ? Size.y : Size.x) - Divider);
						const bool bFirst = ChildIndex++ == 0;
						const double Extent = Space * (bFirst ? O.Value : 1 - O.Value);
						const double Offset = bFirst ? 0 : Space * O.Value + Divider;
						const double Width = O.bVertical ? Size.x : Extent;
						const double Height = O.bVertical ? Extent : Size.y;
						bChanged =
						    SetDimension(Element, Rml::PropertyId::Width, Width) || bChanged;
						bChanged =
						    SetDimension(Element, Rml::PropertyId::Height, Height) || bChanged;
						bChanged = SetDimension(Element, Rml::PropertyId::Left,
						               Parent->Properties.Padding.Left + (O.bVertical ? 0 : Offset)) ||
						    bChanged;
						bChanged = SetDimension(Element, Rml::PropertyId::Top,
						               Parent->Properties.Padding.Top + (O.bVertical ? Offset : 0)) ||
						    bChanged;
						if (Child->Control.Kind == Gui::EControlKind::Grid ||
						    Child->Control.Kind == Gui::EControlKind::Splitter)
						{
							const auto& Box = Element.GetBox();
							const float Scale = static_cast<float>(Viewport.DisplayScale);
							PendingSizes[Child->Id] = {
							    std::max(0.0f, static_cast<float>(Width) * Scale -
							        Box.GetSizeAcross(Rml::BoxDirection::Horizontal, Rml::BoxArea::Border, Rml::BoxArea::Padding)) / Scale,
							    std::max(0.0f, static_cast<float>(Height) * Scale -
							        Box.GetSizeAcross(Rml::BoxDirection::Vertical, Rml::BoxArea::Border, Rml::BoxArea::Padding)) / Scale};
						}
					}
				}
			}
			bPendingLayout = bPendingLayout || bChanged;
		}
		return Settle(Context, bPendingLayout, Error);
	}

	bool PositionFloatingControls(Rml::Context &Context, const FLayoutElements &Elements,
	    const std::vector<Gui::FBackendNode> &Nodes, const Gui::FViewport &Viewport,
	    std::string &Error)
	{
		if (std::none_of(Nodes.begin(), Nodes.end(),
		        [](const auto &Node)
		{
			return Gui::IsFloatingControl(Node.Control.Kind) && Node.Control.bOpen;
		}))
		{
			return true;
		}
		const float Scale = static_cast<float>(Viewport.DisplayScale);
		const double Width = Viewport.PixelWidth / Viewport.DisplayScale,
		             Height = Viewport.PixelHeight / Viewport.DisplayScale;
		std::unordered_map<std::uint64_t, std::size_t> Depth;
		std::map<std::size_t, std::vector<const Gui::FBackendNode *>> Levels;
		bool bChanged = false;
		for (const auto &Node : Nodes)
		{
			const bool bFloating = Gui::IsFloatingControl(Node.Control.Kind);
			Depth[Node.Id] = (Node.Parent ? Depth.at(Node.Parent) : 0) + (bFloating ? 1 : 0);
			if (bFloating && Node.Control.bOpen)
			{
				Levels[Depth.at(Node.Id)].push_back(&Node);
				auto &Element = *Elements.at(Node.Id);
				bChanged = SetDimension(Element, Rml::PropertyId::MaxWidth, Width) || bChanged;
				bChanged = SetDimension(Element, Rml::PropertyId::MaxHeight, Height) || bChanged;
				const auto &Authored = Node.Properties.Width;
				Rml::Property Desired = Authored.Unit == Gui::ELengthUnit::Auto ? Rml::Property(0, Rml::Unit::KEYWORD)
				                                                                : Rml::Property(float(Authored.Value), Authored.Unit == Gui::ELengthUnit::Percent ? Rml::Unit::PERCENT : Rml::Unit::DP);
				if (Node.Control.bMatchAnchorWidth && Node.Parent)
				{
					Desired = Rml::Property(Elements.at(Node.Parent)->GetBox().GetSize(Rml::BoxArea::Border).x / Scale, Rml::Unit::DP);
				}
				const auto *Previous = Element.GetLocalProperty(Rml::PropertyId::Width);
				if (!Previous || *Previous != Desired)
				{
					Element.SetProperty(Rml::PropertyId::Width, Desired);
					bChanged = true;
				}
			}
		}
		if (!Settle(Context, bChanged, Error))
		{
			return false;
		}
		// Scroll offsets have already settled. Nested portals use their parent's completed position.
		for (const auto &Level : Levels)
		{
			bChanged = false;
			for (const auto *Node : Level.second)
			{
				auto &Element = *Elements.at(Node->Id);
				const auto Anchor = Node->Parent
				    ? Elements.at(Node->Parent)->GetAbsoluteOffset(Rml::BoxArea::Border) / Scale
				    : Rml::Vector2f();
				const auto AnchorSize = Node->Parent
				    ? Elements.at(Node->Parent)->GetBox().GetSize(Rml::BoxArea::Border) / Scale
				    : Rml::Vector2f();
				const auto Size = Element.GetBox().GetSize(Rml::BoxArea::Border) / Scale;
				double X = Anchor.x + Node->Control.OffsetX, Y = Anchor.y + AnchorSize.y + Node->Control.OffsetY;
				if (Node->Control.Placement == Gui::FControlOptions::EPlacement::Center)
				{
					X = (Width - Size.x) * .5 + Node->Control.OffsetX;
					Y = (Height - Size.y) * .5 + Node->Control.OffsetY;
				}
				else if (Node->Control.Placement == Gui::FControlOptions::EPlacement::Right)
				{
					X = Anchor.x + AnchorSize.x + Node->Control.OffsetX;
					Y = Anchor.y + Node->Control.OffsetY;
					if (X + Size.x > Width && Anchor.x - Size.x - Node->Control.OffsetX >= 0)
					{
						X = Anchor.x - Size.x - Node->Control.OffsetX;
					}
				}
				else if (Y + Size.y > Height && Anchor.y - Size.y - Node->Control.OffsetY >= 0)
				{
					Y = Anchor.y - Size.y - Node->Control.OffsetY;
				}
				bChanged =
				    SetDimension(Element, Rml::PropertyId::Left, std::clamp(X, 0.0, std::max(0.0, Width - Size.x))) ||
				    bChanged;
				bChanged =
				    SetDimension(Element, Rml::PropertyId::Top, std::clamp(Y, 0.0, std::max(0.0, Height - Size.y))) ||
				    bChanged;
			}
			if (!Settle(Context, bChanged, Error))
			{
				return false;
			}
		}
		return true;
	}
} // namespace VeroScript::RmlUi
