// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiContext.h"
#include "Compilation/VeroScriptGuiMarkupInternal.h"
#include "VeroScriptGuiControlPaint.h"
#include <algorithm>
#include <cmath>
#include <exception>
#include <set>
#include <stdexcept>
#include <tuple>
#include <typeinfo>
#include <unordered_map>
#include <utility>

namespace VeroScript::Gui
{
	bool FPointerIdentity::operator<(const FPointerIdentity& Other) const noexcept
	{
		return std::tie(Kind, DeviceId, PointerId) < std::tie(Other.Kind, Other.DeviceId, Other.PointerId);
	}
	bool FPointerIdentity::operator==(const FPointerIdentity& Other) const noexcept
	{
		return Kind == Other.Kind && DeviceId == Other.DeviceId && PointerId == Other.PointerId;
	}
	FPointerIdentity FPointerIdentity::FromEvent(const Platform::FEvent& Event) noexcept
	{
		return {Platform::GetInputDeviceKind(Event), Event.DeviceId, Event.PointerId};
	}

	namespace
	{
		struct FRetiredContexts
		{
			std::mutex Mutex;
			FContext* Head = nullptr;
		};

		FRetiredContexts& Retired()
		{
			static auto* Queue = new FRetiredContexts;
			return *Queue;
		}

		struct FFlagGuard
		{
			explicit FFlagGuard(bool& InValue) : Value(InValue)
			{
				Value = true;
			}
			~FFlagGuard()
			{
				Value = false;
			}
			bool& Value;
		};

		bool ValidRect(const FRect& Rect)
		{
			return std::isfinite(Rect.X) && std::isfinite(Rect.Y) && std::isfinite(Rect.Width) &&
			    std::isfinite(Rect.Height) && Rect.Width >= 0 && Rect.Height >= 0 &&
			    std::isfinite(Rect.X + Rect.Width) && std::isfinite(Rect.Y + Rect.Height);
		}

		std::uint64_t NextSynchronizationToken()
		{
			static std::atomic<std::uint64_t> Next{1};
			const auto Value = Next.fetch_add(1, std::memory_order_relaxed);
			if (Value > static_cast<std::uint64_t>(INT64_MAX))
			{
				throw std::overflow_error("GUI synchronization token exhausted");
			}
			return Value;
		}
	} // namespace

	FContext::~FContext()
	{
		// Destruction must occur on the owner thread, just like platform/graphics resources.
		if (Thread == std::this_thread::get_id())
		{
			std::string Ignored;
			bFinalizing = true;
			Close(Ignored);
		}
	}

	std::shared_ptr<FContext> FContext::Create(std::unique_ptr<IBackendContext> InBackend, const FViewport& InViewport,
	    std::string& Error)
	{
		if (!ValidateViewport(InViewport, Error))
		{
			return {};
		}
		if (!InBackend || !InBackend->GetCapabilities().bLayout)
		{
			Error = "gui.backend_layout_required";
			return {};
		}
		Retired();
		return std::shared_ptr<FContext>(new FContext(std::move(InBackend), InViewport),
		    [](FContext* Value)
		{
			Value->bFinalizing = true;
			Value->bAcceptingWork.store(false, std::memory_order_release);
			std::string Ignored;
			if (Value->Thread == std::this_thread::get_id() && Value->Close(Ignored))
			{
				delete Value;
				return;
			}
			auto& Queue = Retired();
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			Value->RetiredNext = Queue.Head;
			Queue.Head = Value;
		});
	}

	bool FContext::CollectRetired(std::string& Error)
	{
		Error.clear();
		auto& Queue = Retired();
		FContext* Ready = nullptr;
		{
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			for (auto** Link = &Queue.Head; *Link;)
			{
				auto* Value = *Link;
				if (Value->Thread != std::this_thread::get_id())
				{
					Link = &Value->RetiredNext;
					continue;
				}
				*Link = Value->RetiredNext;
				Value->RetiredNext = Ready;
				Ready = Value;
			}
		}
		while (Ready)
		{
			auto* Value = Ready;
			Ready = Value->RetiredNext;
			std::string Failure;
			if (Value->Close(Failure))
			{
				delete Value;
			}
			else
			{
				if (Error.empty())
				{
					Error = std::move(Failure);
				}
				std::lock_guard<std::mutex> Guard(Queue.Mutex);
				Value->RetiredNext = Queue.Head;
				Queue.Head = Value;
			}
		}
		return Error.empty();
	}

	bool FContext::ValidateCandidate(const std::function<bool(std::string&)>& Validate, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error)) return false;
		if (bUpdating || bDispatching || bDraining || FWidget::IsInLifecycle() || !Validate)
		{
			Error = "gui.reentrant_operation: candidate validation requires an idle context and a validator";
			return false;
		}
		FFlagGuard Guard(bValidatingCandidate);
		try
		{
			if (Validate(Error))
			{
				Error.clear();
				return true;
			}
			if (Error.empty())
			{
				Error = "gui.callback_exception: candidate validation failed";
			}
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.callback_exception: ") + Exception.what();
		}
		catch (...)
		{
			Error = "gui.callback_exception";
		}
		return false;
	}

	bool FContext::SetRoot(std::shared_ptr<FWidget> Value, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bUpdating || FWidget::IsInLifecycle())
		{
			Error = "gui.tree_during_update";
			return false;
		}
		if (Value == Root)
		{
			return true;
		}
		if (Value && (!Value->Check(Error, true, true) || !Value->Parent.expired() || Value->IsMounted()))
		{
			if (Error.empty())
			{
				Error = "gui.root_already_attached";
			}
			return false;
		}
		auto Previous = Root;
		Root = std::move(Value);
		std::vector<std::shared_ptr<FWidget>> Nodes;
		if (!Gather(Nodes, Error))
		{
			Root = std::move(Previous);
			return false;
		}
		FFlagGuard Guard(bUpdating);
		std::string LifecycleError;
		if (Previous)
		{
			if (!PendingFileDialogs.empty())
			{
				PendingFileDialogs.clear();
				if (FileDialogServices.CancelAll)
				{
					std::string Ignored;
					try
					{
						FileDialogServices.CancelAll(Ignored);
					}
					catch (...)
					{
					}
				}
			}
			Previous->Unmount(LifecycleError);
		}
		if (Root)
		{
			Root->Mount(shared_from_this());
		}
		LayoutNodes.clear();
		SceneStyles.reset();
		FloatingStates.clear();
		bHasModalControls = false;
		bDirty = true;
		bReady = false;
		CleanInputState();
		const bool bServicesReady = RefreshInputServices(Error);
		if (!LifecycleError.empty())
		{
			Error = std::move(LifecycleError);
		}
		return bServicesReady && Error.empty();
	}

	std::shared_ptr<FWidget> FContext::GetRoot() const
	{
		return Root;
	}

	bool FContext::SetViewport(const FViewport& Value, std::string& Error)
	{
		if (!Check(Error) || !ValidateViewport(Value, Error))
		{
			return false;
		}
		if (bUpdating || bDispatching)
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		if (!bIdleFrameReuseEnabled || Viewport.PixelWidth != Value.PixelWidth ||
		    Viewport.PixelHeight != Value.PixelHeight || Viewport.DisplayScale != Value.DisplayScale)
		{
			Viewport = Value;
			bDirty = true;
			bReady = false;
		}
		return true;
	}

#include "Internal/GuiContextResources.inl"

	bool FContext::SetWindowMetrics(std::uint64_t InWindowId, const Platform::FWindowMetrics& Metrics,
	    std::string& Error)
	{
		if (!std::isfinite(Metrics.ScaleX) || !std::isfinite(Metrics.ScaleY) || Metrics.ScaleX <= 0 ||
		    Metrics.ScaleY <= 0)
		{
			Error = "gui.invalid_window_scale";
			return false;
		}
		if (!SetViewport({Metrics.PixelWidth, Metrics.PixelHeight, Metrics.DisplayScale}, Error))
		{
			return false;
		}
		if (WindowId != InWindowId || WindowScaleX != Metrics.ScaleX || WindowScaleY != Metrics.ScaleY)
		{
			RequestFrame();
		}
		WindowId = InWindowId;
		WindowScaleX = Metrics.ScaleX;
		WindowScaleY = Metrics.ScaleY;
		return true;
	}

	bool FContext::SetIdleFrameReuseEnabled(bool bEnabled, std::string& Error)
	{
		if (!Check(Error)) return false;
		if (bUpdating || bDraining || bDispatching || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		if (bIdleFrameReuseEnabled != bEnabled)
		{
			bIdleFrameReuseEnabled = bEnabled;
			bUpdateComplete = bFrameRendered = false;
			IdleLifecycleNodes.clear();
		}
		return true;
	}

	void FContext::RequestFrame() noexcept
	{
		if (Thread == std::this_thread::get_id() && bValidatingCandidate) return;
		bFrameRequested.store(true, std::memory_order_release);
		std::function<void()> Wakeup;
		{
			std::lock_guard<std::mutex> Lock(WakeupMutex);
			Wakeup = WakeupCallback;
		}
		if (Wakeup)
		{
			try
			{
				Wakeup();
			}
			catch (...)
			{
			}
		}
	}

	bool FContext::SetWakeupCallback(std::function<void()> Callback, std::string& Error)
	{
		if (!Check(Error))
		{
			return false;
		}
		std::lock_guard<std::mutex> Lock(WakeupMutex);
		WakeupCallback = std::move(Callback);
		Error.clear();
		return true;
	}

	std::uint64_t FContext::GetWindowId() const noexcept
	{
		return Thread == std::this_thread::get_id() ? WindowId : 0;
	}

	const FViewport& FContext::GetViewport() const noexcept
	{
		return Viewport;
	}

	bool FContext::NeedsUpdate() const noexcept
	{
		if (Thread != std::this_thread::get_id()) return true;
		if (!IsOpen()) return false;
		if (!bIdleFrameReuseEnabled || !bUpdateComplete || !bReady || bDirty || bNextFrameDirty ||
		    bUpdating || bDraining || bDispatching || bRendering || bHasPollingWidgets ||
		    !PendingAnimationEvents.empty() ||
		    bFrameRequested.load(std::memory_order_acquire))
		{
			return true;
		}
		const auto* Activity = dynamic_cast<const IFrameActivity*>(Backend.get());
		if (!Activity || Activity->HasPendingFrameWork()) return true;
		for (const auto& Service : FrameServices)
		{
			const auto* State = dynamic_cast<const IFrameActivity*>(Service.second.get());
			if (!State || State->HasPendingFrameWork()) return true;
		}
		try
		{
			for (const auto& Weak : IdleLifecycleNodes)
			{
				const auto Node = Weak.lock();
				if (!Node || !Node->LifecycleActivity || Node->LifecycleActivity(*Node)) return true;
			}
		}
		catch (...)
		{
			return true;
		}
		return false;
	}

	bool FContext::NeedsFrame() const noexcept
	{
		if (Thread != std::this_thread::get_id()) return true;
		return IsOpen() && ((!bFrameRendered && GetCapabilities().bRendering) || NeedsUpdate());
	}

	void FContext::CaptureFrameActivity(const std::vector<std::shared_ptr<FWidget>>& Nodes)
	{
		IdleLifecycleNodes.clear();
		bHasPollingWidgets = true;
		for (const auto& Node : Nodes)
		{
			if (Node->PaintCallback || typeid(*Node) != typeid(FWidget) ||
			    (Node->Control.Kind == EControlKind::ProgressBar && Node->Control.bIndeterminate &&
			        Node->bContentVisible && Node->ResolvedProperties.Visibility == EVisibility::Visible) ||
			    (Node->LifecycleObserver && !Node->LifecycleActivity) ||
			    std::any_of(Node->Properties.begin(), Node->Properties.end(), [](const auto& Cell)
			    {
				    return Cell.Getter || Cell.Animation;
			    }) ||
			    (Node->Markup && std::any_of(Node->Markup->Scopes.begin(), Node->Markup->Scopes.end(),
				    [](const auto& Scope)
				    {
					    return Scope->Script && Scope->Script->RequiresFrameSynchronization();
				    })))
			{
				IdleLifecycleNodes.clear();
				return;
			}
			if (Node->LifecycleObserver)
			{
				IdleLifecycleNodes.emplace_back(Node);
			}
		}
		bHasPollingWidgets = std::any_of(FloatingStates.begin(), FloatingStates.end(), [](const auto& Entry)
		{
			const auto& State = Entry.second;
			if (!State.bHovered || State.bOpen) return false;
			const auto Widget = State.Widget.lock();
			return Widget && Widget->Control.Kind == EControlKind::ToolTip && Widget->Control.bAutoOpen;
		});
	}

	bool FContext::Update(double ElapsedSeconds, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bUpdating || bDraining || bDispatching || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		bReady = false;
		bUpdateComplete = bFrameRendered = false;
		if (!std::isfinite(ElapsedSeconds) || ElapsedSeconds < LastTime)
		{
			Error = "gui.invalid_time";
			return false;
		}
		// Deferred work runs before entering the immutable analysis/layout phase.
		std::vector<std::function<bool(std::string&)>> Work;
		{
			std::lock_guard<std::mutex> Lock(PendingMutex);
			if (bIdleFrameReuseEnabled)
			{
				bFrameRequested.exchange(false, std::memory_order_acquire);
			}
			Work = std::move(Pending);
			Pending.clear();
		}
		std::size_t WorkIndex = 0;
		try
		{
			{
				FFlagGuard DrainGuard(bDraining);
				for (; WorkIndex < Work.size(); ++WorkIndex)
				{
					if (!Work[WorkIndex](Error))
					{
						if (IsOpen())
						{
							std::lock_guard<std::mutex> Lock(PendingMutex);
							Pending.insert(Pending.begin(), std::make_move_iterator(Work.begin() + WorkIndex + 1),
							    std::make_move_iterator(Work.end()));
						}
						if (Error.empty())
						{
							Error = "gui.deferred_work_failed";
						}
						return false;
					}
					if (!IsOpen())
					{
						Error = "gui.context_closed";
						return false;
					}
				}
			}
				{
			FFlagGuard Guard(bUpdating);
			for (const auto& Service : FrameServices)
			{
				if (!Service.second->BeginFrame(ElapsedSeconds, Error))
				{
					if (Error.empty())
					{
						Error = "gui.frame_service_failed: " + Service.first;
					}
					return false;
				}
			}
			for (const auto& Service : FrameServices)
			{
				const auto Bindings = dynamic_cast<IFrameBindingService*>(Service.second.get());
				if (Bindings && !Bindings->FlushBindings(Error))
				{
					if (Error.empty())
					{
						Error = "gui.frame_service_failed: " + Service.first;
					}
					return false;
				}
			}
			++Frame;
			bNextFrameDirty = false;
			std::vector<std::shared_ptr<FWidget>> Nodes;
			if (!Gather(Nodes, Error))
			{
				return false;
			}
			for (const auto& Node : Nodes)
			{
				if (Node->Markup && !Node->Markup->SynchronizeScripts(*this, Error))
				{
					return false;
				}
			}
			std::vector<std::vector<FWidget*>> Levels;
			if (std::any_of(Nodes.begin(), Nodes.end(),
			        [](const auto& Node)
			{
				return !Node->bInitialized || !Node->bMountNotified;
			}))
			{
				std::unordered_map<FWidget*, std::size_t> Depth;
				for (const auto& Node : Nodes)
				{
					const auto Parent = Node->Parent.lock();
					const auto Level = Parent ? Depth.at(Parent.get()) + 1 : 0;
					if (Level == Levels.size())
					{
						Levels.emplace_back();
					}
					Levels[Level].push_back(Node.get());
					Depth.emplace(Node.get(), Level);
				}
			}
			bool bStable = false;
			SceneStyles = FMarkupRuntime::BuildScene(Nodes, Theme, SceneStyles);
			unsigned UnstablePasses = 0;
			while (UnstablePasses++ < 32)
			{
				bDirty = false;
				++Round;
				if (!SceneStyles->Apply(*this, Round, Error))
				{
					return false;
				}
				const auto Synchronization = NextSynchronizationToken();
				{
					FFlagGuard SynchronizeGuard(bSynchronizingScripts);
					for (const auto& Node : Nodes)
					{
						Node->SynchronizationToken = Synchronization;
						// Legacy markup contexts already synchronize through their owning runtime.
						if (!Node->Markup && !Node->NotifyLifecycle(EWidgetLifecycle::Synchronize, Error)) return false;
					}
				}
				for (const auto& Node : Nodes)
				{
					for (std::size_t Index = 0; Index < Node->Properties.size(); ++Index)
					{
						if (!Node->Evaluate(static_cast<EProperty>(Index), Round, false, Error))
						{
							return false;
						}
					}
				}
				// Commit values before notifying, so hooks never execute inside a binding getter.
				for (const auto& Node : Nodes)
				{
					if (Node->Markup && !Node->Markup->Apply(*this, Round, Error))
					{
						return false;
					}
				}
				if (!PrepareAdditionalControls(Nodes, ElapsedSeconds, false, Error))
				{
					return false;
				}
				if (bDirty)
				{
					continue;
				}
				for (const auto& Node : Nodes)
				{
					for (std::size_t Index = 0; Index < Node->Properties.size(); ++Index)
					{
						auto& Cell = Node->Properties[Index];
						if (Cell.bNotify)
						{
							Cell.bNotify = false;
							try
							{
								Node->OnPropertyChanged(static_cast<EProperty>(Index));
							}
							catch (...)
							{
								Cell.bNotify = true;
								throw;
							}
						}
					}
				}
				if (bDirty)
				{
					continue;
				}
				for (auto Level = Levels.rbegin(); Level != Levels.rend(); ++Level)
				{
					for (auto* Node : *Level)
					{
						if (!Node->bInitialized)
						{
							if (!Node->NotifyLifecycle(EWidgetLifecycle::Initialized, Error))
							{
								return false;
							}
							Node->OnInitialized();
							Node->bInitialized = true;
							// One-time lifecycle progress is not a property stabilization cycle.
							UnstablePasses = 0;
						}
					}
					// Batch siblings; stabilize before initializing their parents.
					if (bDirty)
					{
						break;
					}
				}
				if (bDirty)
				{
					continue;
				}
				for (const auto& Level : Levels)
				{
					for (auto* Node : Level)
					{
						if (!Node->bMountNotified)
						{
							if (!Node->NotifyLifecycle(EWidgetLifecycle::Mounted, Error))
							{
								return false;
							}
							Node->OnMounted();
							Node->bMountNotified = true;
							UnstablePasses = 0;
						}
					}
					if (bDirty)
					{
						break;
					}
				}
				if (!bDirty)
				{
					bStable = true;
					break;
				}
			}
			if (!bStable)
			{
				Error = "gui.update_cycle: properties did not stabilize after 32 passes";
				return false;
			}
			if (!PrepareAdditionalControls(Nodes, ElapsedSeconds, true, Error))
			{
				return false;
			}
			std::vector<FBackendNode> Snapshot;
			Snapshot.reserve(Nodes.size());
			for (const auto& Node : Nodes)
			{
				FBackendNode Item;
				Item.Id = Node->Identity;
				Item.Control = Node->Control;
				if (Item.Control.bModal)
				{
					const auto State = FloatingStates.find(Node->Identity);
					Item.Control.ModalOrder = State != FloatingStates.end() ? State->second.ModalOrder : 0;
				}
				if (Item.Control.Kind >= EControlKind::Grid && !Backend->GetCapabilities().bExtendedControls)
				{
					Error = "gui.extended_controls_unavailable";
					return false;
				}
				if (!ValidateControlOptions(Item.Control, Error))
				{
					return false;
				}
				if (Item.Control.Kind == EControlKind::ScrollView && !Backend->GetCapabilities().bScrolling)
				{
					Error = "gui.scrolling_unavailable";
					return false;
				}
				if (IsTextControl(Item.Control.Kind) && !Backend->GetCapabilities().bTextEditing)
				{
					Error = "gui.text_editing_unavailable";
					return false;
				}
				// Plain elements with no skin or callback have no custom paint work.
				// Keep native subclasses: their virtual OnPaint may be overridden.
				if (Node->Control.Kind != EControlKind::None || Node->Control.bSelected || Node->Control.bExpandable ||
				    Node->PaintCallback || typeid(*Node) != typeid(FWidget))
				{
					Item.Paint = [Weak = std::weak_ptr<FWidget>(Node), ElapsedSeconds](FPaintContext& Canvas, std::string& Failure)
					{
						const auto Widget = Weak.lock();
						if (!Widget || Widget->bDisposed)
						{
							Failure = "gui.widget_expired";
							return false;
						}
						if ((Widget->Control.Kind >= EControlKind::CheckBox &&
						        Widget->Control.Kind <= EControlKind::ScrollBar) ||
						    Widget->Control.Kind == EControlKind::RadioButton ||
						    Widget->Control.Kind == EControlKind::Splitter || Widget->Control.bSelected ||
						    Widget->Control.bExpandable)
						{
							FPropertyValue Color;
							if (!Widget->Get(EProperty::TextColor, Color, Failure) ||
							    !PaintControl(Widget->Control, std::get<Graphics::FColor>(Color),
							        Widget->ResolvedProperties.LineHeight > 0 ? Widget->ResolvedProperties.LineHeight : Widget->ResolvedProperties.FontSize * 1.2,
							        ElapsedSeconds, Canvas, Failure))
							{
								return false;
							}
						}
						Widget->OnPaint(Canvas);
						return !Widget->PaintCallback || Widget->PaintCallback(Canvas, Failure);
					};
				}
				if (const auto Parent = Node->Parent.lock())
				{
					Item.Parent = Parent->Identity;
				}
				const bool bReducedMotion = IsReducedMotionEnabled();
				for (std::size_t PropIndex = 0; PropIndex < Node->Properties.size(); ++PropIndex)
				{
					auto& Cell = Node->Properties[PropIndex];
					Node->bResolvedPropertiesDirty = Node->bResolvedPropertiesDirty || Cell.Animation.has_value();
					if (Cell.Animation)
					{
						if (bReducedMotion)
						{
							Cell.Animation->CompleteImmediately(Cell.Presentation);
						}
						else if (!Cell.Animation->Sample(ElapsedSeconds, Cell.Presentation, Error))
						{
							return false;
						}
					}
					// A held endpoint belongs to the presentation layer. The completed
					// track has no further samples, even while that endpoint remains visible.
					if (Cell.Animation && Cell.Animation->IsFinished())
					{
						if (Cell.AnimationCallback)
						{
							PendingAnimationEvents.push_back({
							    Node, Node->MountGeneration,
							    FAnimationEvent{static_cast<EProperty>(PropIndex), Cell.AnimationPlayId,
							        EAnimationOutcome::Completed},
							    std::move(Cell.AnimationCallback)});
						}
						Cell.Animation.reset();
						Cell.AnimationPlayId = 0;
						Cell.AnimationCallback = {};
					}
				}
				if (Node->bResolvedPropertiesDirty)
				{
					std::array<FPropertyValue, static_cast<std::size_t>(EProperty::Count)> Values;
					for (std::size_t Index = 0; Index < Values.size(); ++Index)
					{
						const auto& Cell = Node->Properties[Index];
						Values[Index] = Cell.Presentation.value_or(Cell.Value);
					}
					if (!ResolveProperties(Values, Node->ResolvedProperties, Error))
					{
						return false;
					}
					Node->bResolvedPropertiesDirty = false;
				}
				Item.Properties = Node->ResolvedProperties;
				if (!Node->bContentVisible)
				{
					Item.Properties.Visibility = EVisibility::Collapsed;
				}
				// The indicator is part of the control skin, outside user content padding.
				if (Item.Control.Kind == EControlKind::CheckBox || Item.Control.Kind == EControlKind::RadioButton)
				{
					Item.Properties.Padding.Left += 20;
				}
				if (Item.Control.Kind == EControlKind::ToggleSwitch)
				{
					Item.Properties.Padding.Left += 40;
				}
				if (Item.Control.bItemIndicator)
				{
					Item.Properties.Padding.Left += 18;
				}
				Snapshot.push_back(std::move(Item));
			}
			std::vector<FLayoutBox> Boxes;
			if (!Backend->Synchronize(Viewport, Snapshot, Error) || !Backend->Update(ElapsedSeconds, Boxes, Error))
			{
				return false;
			}
			std::unordered_map<std::uint64_t, FLayoutBox> Geometry;
			for (const auto& Box : Boxes)
			{
				if (!ValidRect(Box.Border) || !ValidRect(Box.Content) || !std::isfinite(Box.ScrollWidth) ||
				    !std::isfinite(Box.ScrollHeight) || !std::isfinite(Box.ScrollX) || !std::isfinite(Box.ScrollY) ||
				    Box.ScrollWidth < 0 || Box.ScrollHeight < 0 || Box.ScrollX < 0 || Box.ScrollY < 0 ||
				    !Geometry.emplace(Box.Id, Box).second)
				{
					Error = "gui.invalid_backend_layout";
					return false;
				}
			}
			if (Geometry.size() != Nodes.size())
			{
				Error = "gui.incomplete_backend_layout";
				return false;
			}
			std::vector<std::weak_ptr<FWidget>> PublishedNodes;
			PublishedNodes.reserve(Nodes.size());
			for (const auto& Node : Nodes)
			{
				if (!Geometry.count(Node->Identity))
				{
					Error = "gui.unknown_backend_node";
					return false;
				}
				PublishedNodes.push_back(Node);
			}
			std::vector<std::shared_ptr<FWidget>> ChangedGeometry;
			for (const auto& Node : Nodes)
			{
				const auto& Next = Geometry.at(Node->Identity);
				const auto Equal = [](const FRect& A, const FRect& B)
				{
					return A.X == B.X && A.Y == B.Y && A.Width == B.Width && A.Height == B.Height;
				};
				if (!Node->bHasLayout || !Equal(Node->Layout.Border, Next.Border) ||
				    !Equal(Node->Layout.Content, Next.Content) ||
				    Node->Layout.ScrollWidth != Next.ScrollWidth || Node->Layout.ScrollHeight != Next.ScrollHeight)
				{
					Node->bLayoutNotificationPending = true;
				}
				if (Node->bLayoutNotificationPending)
				{
					// Geometry stays readable; failed and unvisited observers remain pending for the next update.
					ChangedGeometry.push_back(Node);
				}
				Node->Layout = Next;
				Node->bHasLayout = true;
				Node->bTransitionBaselineReady = true;
			}
			{
				FFlagGuard LayoutGuard(bNotifyingLayout);
				for (const auto& Node : ChangedGeometry)
				{
					if (!Node->NotifyLifecycle(EWidgetLifecycle::LayoutChanged, Error))
					{
						return false;
					}
					Node->bLayoutNotificationPending = false;
				}
			}

			LayoutNodes = std::move(PublishedNodes);
			// Portals retain declaration order within a modal group. A newly opened
			// modal and its descendant portals are above all earlier groups.
			if (!FloatingStates.empty())
			{
				std::unordered_map<std::uint64_t, std::size_t> Ranks;
				std::vector<std::vector<std::weak_ptr<FWidget>>> Layers(1);
				std::vector<std::vector<std::uint64_t>> Orders(1);
				for (const auto& Node : Nodes)
				{
					const auto Parent = Node->Parent.lock();
					if (IsFloatingControl(Node->Control.Kind))
					{
						Layers.emplace_back();
						std::vector<std::uint64_t> Order;
						for (auto Ancestor = Node; Ancestor; Ancestor = Ancestor->Parent.lock())
						{
							if (Ancestor->Control.bModal && Ancestor->Control.bOpen)
							{
								Order.push_back(FloatingStates.at(Ancestor->Identity).ModalOrder);
							}
						}
						std::sort(Order.rbegin(), Order.rend());
						Orders.push_back(std::move(Order));
					}
					const auto Rank = IsFloatingControl(Node->Control.Kind) ? Layers.size() - 1
					                                                        : (Parent ? Ranks.at(Parent->Identity) : 0);
					Ranks.emplace(Node->Identity, Rank);
					Layers[Rank].push_back(Node);
				}
				LayoutNodes.clear();
				std::vector<std::size_t> Indices;
				for (std::size_t Index = 0; Index < Layers.size(); ++Index)
				{
					Indices.push_back(Index);
				}
				std::stable_sort(Indices.begin(), Indices.end(), [&](auto A, auto B)
				{
					return Orders[A] < Orders[B];
				});
				for (const auto Index : Indices)
				{
					auto& Layer = Layers[Index];
					LayoutNodes.insert(LayoutNodes.end(), std::make_move_iterator(Layer.begin()),
					    std::make_move_iterator(Layer.end()));
				}
			}
			LastTime = ElapsedSeconds;
			CleanInputState();
			if (!RefreshModalFocus(Error)) return false;
			RefreshHover();
			if (!RefreshInputServices(Error)) return false;
			if (bIdleFrameReuseEnabled)
			{
				CaptureFrameActivity(Nodes);
			}
			bReady = bUpdateComplete = true;
			}
			if (!FlushAnimationEvents(Error))
			{
				return false;
			}
			return true;
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.callback_exception: ") + Exception.what();
		}
		catch (...)
		{
			Error = "gui.callback_exception";
		}
		if (IsOpen() && WorkIndex < Work.size())
		{
			std::lock_guard<std::mutex> Lock(PendingMutex);
			Pending.insert(Pending.begin(), std::make_move_iterator(Work.begin() + WorkIndex + 1),
			    std::make_move_iterator(Work.end()));
		}
		return false;
	}

	bool FContext::Render(bool& bPresented, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		bPresented = false;
		if (!Check(Error))
		{
			return false;
		}
		bFrameRendered = false;
		if (bUpdating || bDraining || bDispatching || FWidget::IsInLifecycle() || !bReady || bDirty)
		{
			Error = "gui.update_required";
			return false;
		}
		FFlagGuard Guard(bRendering);
		try
		{
			bFrameRendered = Backend->Render(bPresented, Error);
			return bFrameRendered;
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.backend_exception: ") + Exception.what();
		}
		catch (...)
		{
			Error = "gui.backend_exception";
		}
		bPresented = false;
		return false;
	}

#include "Internal/GuiContextEvents.inl"

	bool FContext::Post(std::function<bool(std::string&)> Work, std::string& Error)
	{
		Error.clear();
		if (Thread == std::this_thread::get_id() && bValidatingCandidate)
		{
			Error = "gui.reentrant_operation: the mounted context is read-only during candidate validation";
			return false;
		}
		if (!Work)
		{
			Error = "gui.empty_work";
			return false;
		}
		std::lock_guard<std::mutex> Lock(PendingMutex);
		if (!bAcceptingWork.load(std::memory_order_acquire))
		{
			Error = "gui.context_closed";
			return false;
		}
		Pending.push_back(std::move(Work));
		RequestFrame();
		return true;
	}

#include "Internal/GuiContextDesktop.inl"
#include "Internal/GuiContextInteractions.inl"

	void FContext::QueueAnimationEvent(std::weak_ptr<FWidget> Widget, std::uint64_t MountGeneration,
	    FAnimationEvent Event, FAnimationCallback Callback)
	{
		if (!Callback || !IsOpen())
		{
			return;
		}
		PendingAnimationEvents.push_back({std::move(Widget), MountGeneration, Event, std::move(Callback)});
		RequestFrame();
	}

	bool FContext::FlushAnimationEvents(std::string& Error)
	{
		if (PendingAnimationEvents.empty())
		{
			return true;
		}
		std::vector<FPendingAnimationEvent> Batch;
		Batch.swap(PendingAnimationEvents);
		for (std::size_t Index = 0; Index < Batch.size(); ++Index)
		{
			if (!IsOpen() || !Backend)
			{
				Error.clear();
				return true;
			}
			auto Entry = std::move(Batch[Index]);
			const auto Widget = Entry.Widget.lock();
			if (!Widget || Widget->IsDisposed() || !Widget->IsMounted() ||
			    Widget->GetMountGeneration() != Entry.MountGeneration || Widget->GetContext().get() != this ||
			    !Entry.Callback)
			{
				continue;
			}
			bool bOk = false;
			try
			{
				bOk = Entry.Callback(Entry.Event, Error);
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.callback_exception: ") + Exception.what();
				bOk = false;
			}
			catch (...)
			{
				Error = "gui.callback_exception";
				bOk = false;
			}
			if (!bOk)
			{
				if (Error.empty())
				{
					Error = "gui.animation_callback_failed";
				}
				if (IsOpen() && Index + 1 < Batch.size())
				{
					PendingAnimationEvents.insert(PendingAnimationEvents.begin(),
					    std::make_move_iterator(Batch.begin() + static_cast<std::ptrdiff_t>(Index + 1)),
					    std::make_move_iterator(Batch.end()));
				}
				return false;
			}
		}
		return true;
	}

	bool FContext::Close(std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		Error.clear();
		if (Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
			return false;
		}
		if (!Backend)
		{
			return true;
		}
		if (bUpdating || bDispatching || bRendering || bRefreshingPointerServices || bRefreshingTextServices ||
		    bValidatingCandidate || FWidget::IsEvaluating() || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		FFlagGuard Guard(bUpdating);
		bAcceptingWork.store(false, std::memory_order_release);
		std::string LifecycleError;
		if (Root)
		{
			Root->Unmount(LifecycleError);
		}
		Root.reset();
		Theme.reset();
		SceneStyles.reset();
		FrameServices.clear();
		Focus.reset();
		Captures.clear();
		Hovered.clear();
		DropHovered.reset();
		PendingFileDialogs.clear();
		PendingAnimationEvents.clear();
		CommandBindings.clear();
		TrayCallbacks.clear();
		MenuCallback = {};
		NotificationCallbacks.clear();
		DesktopServices = {};
		{
			std::lock_guard<std::mutex> Lock(WakeupMutex);
			WakeupCallback = {};
		}
		ActiveContextMenu.reset();
		ContextMenuTarget.reset();
		if (FileDialogServices.CancelAll)
		{
			std::string Ignored;
			FileDialogServices.CancelAll(Ignored);
		}
		FileDialogServices = {};
		FileDialogProviderGeneration = NextFileDialogProviderGeneration++;
		bRequireFileDialogProviderGeneration = false;
		MousePositions.clear();
		LastMouse.reset();
		MouseHit.reset();
		bMouseInside = false;
		Pressed.clear();
		std::vector<std::function<bool(std::string&)>> Discarded;
		{
			std::lock_guard<std::mutex> Lock(PendingMutex);
			Discarded = std::move(Pending);
		}
		Discarded.clear();
		LayoutNodes.clear();
		IdleLifecycleNodes.clear();
		FloatingStates.clear();
		bHasModalControls = false;
		bReady = false;
		if (!ReleasePointerServices(Error))
		{
			return false;
		}
		try
		{
			if (!Backend->Close(Error))
			{
				if (Error.empty())
				{
					Error = "gui.backend_close_failed";
				}
				return false;
			}
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.backend_exception: ") + Exception.what();
			return false;
		}
		catch (...)
		{
			Error = "gui.backend_exception";
			return false;
		}
		Backend.reset();
		CancelControlPress();
		PointerServices = {};
		TextInputServices = {};
		TextFocus = 0;
		Error = std::move(LifecycleError);
		return Error.empty();
	}

	bool FContext::IsOpen() const noexcept
	{
		return Backend != nullptr && bAcceptingWork.load(std::memory_order_acquire);
	}

	FCapabilities FContext::GetCapabilities() const noexcept
	{
		return Backend ? Backend->GetCapabilities() : FCapabilities{};
	}

	FContext::FContext(std::unique_ptr<IBackendContext> InBackend, const FViewport& InViewport)
	    : Thread(std::this_thread::get_id()), Backend(std::move(InBackend)), Viewport(InViewport)
	{
	}

	bool FContext::Check(std::string& Error) const
	{
		Error.clear();
		if (Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
		}
		else if (!Backend || !bAcceptingWork.load(std::memory_order_acquire))
		{
			Error = "gui.context_closed";
		}
		else if (bValidatingCandidate)
		{
			Error = "gui.reentrant_operation: the mounted context is read-only during candidate validation";
		}
		else if (bRendering)
		{
			Error = "gui.reentrant_operation: rendering is in progress";
		}
		else if (bRefreshingPointerServices)
		{
			Error = "gui.reentrant_operation: pointer service callback is in progress";
		}
		else if (bRefreshingTextServices)
		{
			Error = "gui.reentrant_operation: text input service callback is in progress";
		}
		else if (FWidget::IsEvaluating())
		{
			Error = "gui.getter_mutation: context operations are not allowed in getters";
		}
		return Error.empty();
	}

	bool FContext::Gather(std::vector<std::shared_ptr<FWidget>>& Nodes, std::string& Error) const
	{
		Nodes.clear();
		if (!Root)
		{
			return true;
		}
		std::vector<std::pair<std::shared_ptr<FWidget>, std::size_t>> Stack{{Root, 1}};
		std::set<std::uint64_t> Identities;
		std::set<std::pair<std::uint64_t, std::string>> Names;
		while (!Stack.empty())
		{
			const auto Item = Stack.back();
			Stack.pop_back();
			const auto& Node = Item.first;
			if (Node->Thread != Thread || Node->bDisposed || Item.second > 256 || Nodes.size() >= 100000 ||
			    !Identities.insert(Node->Identity).second ||
			    (!Node->Id.empty() && !Names.emplace(Node->NameScope, Node->Id).second))
			{
				Error = "gui.invalid_tree: duplicate id, ownership, or tree limit";
				return false;
			}
			Nodes.push_back(Node);
			for (auto Child = Node->Children.rbegin(); Child != Node->Children.rend(); ++Child)
			{
				Stack.emplace_back(*Child, Item.second + 1);
			}
		}
		return true;
	}

} // namespace VeroScript::Gui
