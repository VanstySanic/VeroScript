// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiContext.h"
#include "VeroScriptGuiMarkup.h"
#include "VeroScriptGuiSelection.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <cmath>
#include <limits>
#include <functional>

static_assert(!std::is_copy_constructible_v<VeroScript::Gui::FWidget>);
static_assert(!std::is_move_constructible_v<VeroScript::Gui::FWidget>);
static_assert(!std::is_copy_constructible_v<VeroScript::Gui::FContext>);

namespace
{
	void Require(bool Value, const std::string& Message)
	{
		if (!Value)
		{
			throw std::runtime_error(Message);
		}
	}

	class FBackend final : public VeroScript::Gui::IBackendContext, public VeroScript::Gui::IFrameActivity
	{
	public:
		bool HasPendingFrameWork() const noexcept override
		{
			return false;
		}
		//~ Begin VeroScript::Gui::IBackendContext Interface
		VeroScript::Gui::FCapabilities GetCapabilities() const noexcept override
		{
			return Capabilities;
		}
		bool Synchronize(const VeroScript::Gui::FViewport&, const std::vector<VeroScript::Gui::FBackendNode>& Value,
		    std::string& Error) override
		{
			if (bFailSync)
			{
				Error = "test.sync_failed";
				return false;
			}
			Nodes = Value;
			return true;
		}
		bool Update(double, std::vector<VeroScript::Gui::FLayoutBox>& Layout, std::string&) override
		{
			for (const auto& Node : Nodes)
			{
				Layout.push_back({Node.Id, {0, 0, 100, 100}, {0, 0, 100, 100}});
			}
			if (OnLayout)
			{
				OnLayout(Layout);
			}
			if (bInvalidLayout && !Layout.empty())
			{
				Layout[0].Border.Width = -1;
			}
			return true;
		}
		bool Render(bool& bPresented, std::string& Error) override
		{
			if (bFailRender)
			{
				bPresented = false;
				Error = "test.render_failed";
				return false;
			}
			bPresented = false;
			return true;
		}
		bool Close(std::string&) override
		{
			return true;
		}
		//~ End VeroScript::Gui::IBackendContext Interface
		VeroScript::Gui::FCapabilities Capabilities{true};
		std::function<void(std::vector<VeroScript::Gui::FLayoutBox>&)> OnLayout;
		std::vector<VeroScript::Gui::FBackendNode> Nodes;
		bool bInvalidLayout = false;
		bool bFailSync = false;
		bool bFailRender = false;
	};

	void CheckResolvedOutputs()
	{
		using namespace VeroScript;
		using namespace Gui;
		std::string Error;
		auto Backend = std::make_unique<FBackend>();
		auto* View = Backend.get();
		auto Context = FContext::Create(std::move(Backend), {100, 100, 1}, Error);
		auto Parent = FWidget::Create(), Child = FWidget::Create();
		double Font = 18, Opacity = .25;
		int Reads = 0;
		Require(Parent->AddChild(Child, Error) && Context->SetRoot(Parent, Error) &&
		        Parent->Bind(EProperty::FontSize, [&](auto& Value, auto&)
		{
			Value = Font;
			return true;
		}, Error) &&
		        Child->Bind(EProperty::Opacity, [&](auto& Value, auto&)
		{
			++Reads;
			Value = Opacity;
			return true;
		}, Error),
		    Error);
		Require(Context->Update(0, Error) && View->Nodes.back().Properties.FontSize == 18 &&
		        View->Nodes.back().Properties.Opacity == .25,
		    Error);
		const auto Before = Reads;
		Require(Context->Update(1, Error) && Reads > Before, "resolved output cache skipped a dynamic getter");
		Font = 23;
		Opacity = .5;
		Require(Context->Update(2, Error) && View->Nodes.back().Properties.FontSize == 23 &&
		        View->Nodes.back().Properties.Opacity == .5,
		    "resolved output cache missed dynamic inheritance");
		FAnimationOptions Options;
		Options.Duration = 1;
		Options.MaxStep = 1;
		Require(Child->Animate(EProperty::Opacity, .9, Options, Error) && Context->Update(3, Error) &&
		        Context->Update(3.5, Error) && View->Nodes.back().Properties.Opacity > .5,
		    Error);
		Require(Child->StopAnimation(EProperty::Opacity, Error) && Context->Update(4, Error) &&
		        View->Nodes.back().Properties.Opacity == .5,
		    "stopped animation retained cached presentation");
		Require(Child->Animate(EProperty::Opacity, .9, Options, Error) && Context->Update(5, Error) &&
		        Context->Update(6, Error) && View->Nodes.back().Properties.Opacity == .5,
		    "finished animation retained cached presentation");
		Require(Child->Clear(EProperty::Opacity, Error) && Child->SetStyle(EProperty::Opacity, .75, Error) &&
		        Context->Update(7, Error) && View->Nodes.back().Properties.Opacity == .75,
		    Error);
		Require(Child->Set(EProperty::Text, std::string("updated"), Error) && Context->Update(8, Error) &&
		        View->Nodes.back().Properties.Text == "updated",
		    "resolved output cache missed text replacement");
		Require(Context->Close(Error), Error);
	}

	void CheckSynchronizedOutputs()
	{
		using namespace VeroScript::Gui;
		std::string Error;
		auto Backend = std::make_unique<FBackend>();
		auto* View = Backend.get();
		auto Context = FContext::Create(std::move(Backend), {100, 100, 1}, Error);
		auto Root = FWidget::Create(), Child = FWidget::Create();
		int Calls = 0;
		double Model = .2;
		bool bReadBeforeWrite = false, bClear = false, bFail = false;
		Require(Root->AddChild(Child, Error) && Root->SetLifecycleObserver([&](EWidgetLifecycle Stage, auto& Failure)
		{
			if (Stage != EWidgetLifecycle::Synchronize || !bReadBeforeWrite) return true;
			FPropertyValue Value;
			return Child->Get(EProperty::Opacity, Value, Failure) &&
			    Root->SetSynchronized(EProperty::Gap, std::get<double>(Value) * 10, Failure);
		}, Error) &&
		        Child->SetLifecycleObserver([&](EWidgetLifecycle Stage, auto& Failure)
		{
			if (Stage != EWidgetLifecycle::Synchronize) return true;
			++Calls;
			if (bFail)
			{
				Failure = "synchronized output failure";
				return false;
			}
			return bClear ? Child->ClearSynchronized(EProperty::Opacity, Failure) : Child->SetSynchronized(EProperty::Opacity, Model, Failure);
		}, Error) &&
		        Context->SetRoot(Root, Error) && Context->Update(0, Error),
		    Error);
		Calls = 0;
		Model = .4;
		Require(Context->Update(1, Error) && Calls == 1 && View->Nodes.back().Properties.Opacity == .4,
		    "unobserved script output caused redundant stabilization");
		Calls = 0;
		Model = .8;
		bReadBeforeWrite = true;
		Require(Context->Update(2, Error) && Calls == 2 && View->Nodes.front().Properties.Gap == 8,
		    "read-before-write dependency did not stabilize");
		Calls = 0;
		bClear = true;
		bReadBeforeWrite = false;
		Require(Child->SetStyle(EProperty::Opacity, .35, Error) && Context->Update(3, Error) && Calls == 1 &&
		        View->Nodes.back().Properties.Opacity == .35,
		    "synchronized clear lost its style fallback");
		bFail = true;
		Require(!Context->Update(4, Error) && Error == "synchronized output failure", "failed sync was swallowed");
		Calls = 0;
		bFail = false;
		bClear = false;
		Model = .6;
		Require(Context->Update(4, Error) && Calls == 1 && View->Nodes.back().Properties.Opacity == .6,
		    "failed synchronization did not recover");
		Require(Context->Close(Error), Error);
	}

	void CheckSynchronizedRemount()
	{
		using namespace VeroScript::Gui;
		std::string Error;
		auto First = FContext::Create(std::make_unique<FBackend>(), {100, 100, 1}, Error);
		auto Second = FContext::Create(std::make_unique<FBackend>(), {100, 100, 1}, Error);
		auto Widget = FWidget::Create();
		bool bRead = true;
		int Calls = 0;
		Require(Widget->SetLifecycleObserver([&](EWidgetLifecycle Stage, auto& Failure)
		{
			if (Stage != EWidgetLifecycle::Synchronize) return true;
			++Calls;
			FPropertyValue Value;
			return bRead ? Widget->Get(EProperty::Opacity, Value, Failure) : Widget->SetSynchronized(EProperty::Opacity, .5, Failure);
		}, Error) &&
		        First->SetRoot(Widget, Error) && First->Update(0, Error),
		    Error);
		Require(Calls == 1, "remount test did not begin from a single evaluation round");
		Require(First->SetRoot(nullptr, Error) && Second->SetRoot(Widget, Error), Error);
		bRead = false;
		Calls = 0;
		Require(Second->Update(0, Error) && Calls == 1, "read dependencies leaked between contexts");
		Require(First->Close(Error) && Second->Close(Error), Error);
	}

	void CheckSynchronizedInheritedReads()
	{
		using namespace VeroScript::Gui;
		std::string Error;
		auto Backend = std::make_unique<FBackend>();
		auto* View = Backend.get();
		auto Context = FContext::Create(std::move(Backend), {100, 100, 1}, Error);
		auto Root = FWidget::Create(), Reader = FWidget::Create(), Parent = FWidget::Create();
		auto Middle = FWidget::Create(), Child = FWidget::Create();
		double Model = 20;
		int Reads = 0;
		Require(Root->AddChild(Reader, Error) && Root->AddChild(Parent, Error) &&
		        Parent->AddChild(Middle, Error) && Middle->AddChild(Child, Error) &&
		        Reader->SetLifecycleObserver([&](EWidgetLifecycle Stage, auto& Failure)
		{
			if (Stage != EWidgetLifecycle::Synchronize) return true;
			++Reads;
			FPropertyValue Value;
			return Child->Get(EProperty::FontSize, Value, Failure);
		}, Error) &&
		        Parent->SetLifecycleObserver([&](EWidgetLifecycle Stage, auto& Failure)
		{
			return Stage != EWidgetLifecycle::Synchronize || Parent->SetSynchronized(EProperty::FontSize, Model, Failure);
		}, Error) &&
		        Context->SetRoot(Root, Error) && Context->Update(0, Error),
		    Error);
		Require(Reads == 2 && View->Nodes.back().Properties.FontSize == 20,
		    "an inherited read did not stabilize its ancestor output");
		Model = 32;
		Reads = 0;
		Require(Context->Update(1, Error) && Reads == 2 && View->Nodes.back().Properties.FontSize == 32,
		    "a cached ancestor hid a read-before-write dependency");
		Require(Child->Bind(EProperty::FontSize, [](auto& Value, auto&)
		{
			Value.reset();
			return true;
		}, Error),
		    Error);
		Model = 40;
		Reads = 0;
		Require(Context->Update(2, Error) && Reads == 2 && View->Nodes.back().Properties.FontSize == 40,
		    "an empty optional getter lost its inherited dependency");
		Require(Child->Set(EProperty::FontSize, 12.0, Error), Error);
		Model = 48;
		Reads = 0;
		Require(Context->Update(3, Error) && Reads == 1 && View->Nodes.back().Properties.FontSize == 12,
		    "a local override introduced a false ancestor dependency");
		Require(Context->Close(Error), Error);
	}

	void CheckFailedInputRefreshInvalidatesFrame()
	{
		using namespace VeroScript;
		using namespace Gui;
		std::string Error;
		auto Context = FContext::Create(std::make_unique<FBackend>(), {100, 100, 1}, Error);
		auto Root = FWidget::Create();
		bool bRejectCursor = false;
		FPointerServices Services;
		Services.SetCursor = [&](Platform::ECursor Shape, bool, std::string& Failure)
		{
			if (bRejectCursor && Shape == Platform::ECursor::Crosshair)
			{
				Failure = "test cursor failure";
				return false;
			}
			return true;
		};
		Platform::FEvent Move;
		Move.Type = Platform::EEventType::PointerMove;
		Move.WindowId = 1;
		Move.X = Move.Y = 1;
		bool bHandled = false, bPresented = false;
		Require(Context->SetRoot(Root, Error) && Context->SetIdleFrameReuseEnabled(true, Error) &&
		        Context->SetPointerServices(std::move(Services), Error) && Context->Update(0, Error) &&
		        Context->ProcessEvent(Move, bHandled, Error) && Context->Render(bPresented, Error), Error);

		bRejectCursor = true;
		Require(Root->Set(EProperty::Cursor, ECursor::Crosshair, Error), Error);
		Require(!Context->Update(1, Error) && Error == "test cursor failure", "lost input service error");
		Require(Context->NeedsUpdate() && !Context->Render(bPresented, Error) && Error == "gui.update_required",
		    "render accepted an incomplete frame after input service failure");

		bRejectCursor = false;
		Require(Context->Update(1, Error) && Context->Render(bPresented, Error) && Context->Close(Error), Error);
	}

	void CheckPaintCallbacks()
	{
		using namespace VeroScript::Gui;
		class FPaintedWidget final : public FWidget
		{
		public:
			int Calls = 0;

		protected:
			void OnPaint(FPaintContext&) override
			{
				++Calls;
			}
		};
		std::string Error;
		auto Backend = std::make_unique<FBackend>();
		auto* View = Backend.get();
		auto Context = FContext::Create(std::move(Backend), {100, 100, 1}, Error);
		auto Root = FWidget::Create();
		auto Native = std::make_shared<FPaintedWidget>();
		Require(Root->AddChild(Native, Error) && Context->SetRoot(Root, Error) && Context->Update(0, Error), Error);
		Require(!View->Nodes[0].Paint && bool(View->Nodes[1].Paint), "empty elements retained custom paint work or a native override was lost");
		FPaintContext Canvas({0, 0, 100, 100});
		Require(View->Nodes[1].Paint(Canvas, Error) && Native->Calls == 1, Error);
		int Calls = 0;
		Require(Root->SetPaintCallback([&](auto&, auto&)
		{
			++Calls;
			return true;
		}, Error) &&
		        Context->Update(1, Error),
		    Error);
		Require(View->Nodes[0].Paint(Canvas, Error) && Calls == 1, "explicit custom paint was skipped");
		Require(Root->SetPaintCallback({}, Error) && Context->Update(2, Error) && !View->Nodes[0].Paint, Error);
		Require(Context->Close(Error), Error);
	}

	class FObservedWidget final : public VeroScript::Gui::FWidget
	{
	public:
		static std::shared_ptr<FObservedWidget> Create()
		{
			return std::shared_ptr<FObservedWidget>(new FObservedWidget);
		}
		int Initialized = 0, Changed = 0, Mounted = 0, Unmounted = 0;
		bool bThrowNext = false;
		std::shared_ptr<VeroScript::Gui::FContext>* ResetOwner = nullptr;

	protected:
		//~ Begin VeroScript::Gui::FWidget Interface
		void OnInitialized() override
		{
			++Initialized;
		}
		void OnMounted() noexcept override
		{
			++Mounted;
		}
		void OnUnmounted() noexcept override
		{
			++Unmounted;
			if (ResetOwner)
			{
				ResetOwner->reset();
			}
		}
		void OnPropertyChanged(VeroScript::Gui::EProperty) override
		{
			++Changed;
			if (bThrowNext)
			{
				bThrowNext = false;
				throw std::runtime_error("property hook failed");
			}
		}
		//~ End VeroScript::Gui::FWidget Interface
	};
} // namespace

int main()
{
	using namespace VeroScript;
	using namespace Gui;
	try
	{
		CheckResolvedOutputs();
		CheckSynchronizedOutputs();
		CheckSynchronizedRemount();
		CheckSynchronizedInheritedReads();
		CheckFailedInputRefreshInvalidatesFrame();
		CheckPaintCallbacks();
		{
			std::string Failure;
			auto Backend = std::make_unique<FBackend>();
			auto* View = Backend.get();
			View->Capabilities.bScrolling = true;
			View->OnLayout = [View](auto& Layout)
			{
				const auto& Scroll = View->Nodes.front().Control;
				Layout.front() = {View->Nodes.front().Id, {0, 0, 100, 100}, {0, 0, 100, 100}, 400, 400,
				    Scroll.ScrollX, Scroll.ScrollY};
				Layout.back().Border = {100 - Scroll.ScrollX, 100 - Scroll.ScrollY, 200, 200};
				Layout.back().Content = Layout.back().Border;
			};
			auto Scene = FContext::Create(std::move(Backend), {100, 100, 1}, Failure);
			auto Scroll = FWidget::Create(), Target = FWidget::Create();
			FControlOptions Options;
			Options.Kind = EControlKind::ScrollView;
			Require(Scroll->SetControlOptions(Options, Failure) && Target->Set(EProperty::Focusable, true, Failure) &&
			        Scroll->AddChild(Target, Failure) && Scene->SetRoot(Scroll, Failure),
			    Failure);
			for (double Offset : {0.0, 100.0, 200.0})
			{
				Options.ScrollX = Options.ScrollY = Offset;
				Require(Scroll->SetControlOptions(Options, Failure) && Scene->Update(0, Failure) &&
				        Target->FocusControl(Failure) && Scene->Update(0, Failure),
				    Failure);
				const auto Revealed = Scroll->GetControlOptions();
				for (int Attempt = 0; Attempt < 3; ++Attempt)
				{
					Require(Target->FocusControl(Failure) && Scene->Update(0, Failure), Failure);
					const auto Current = Scroll->GetControlOptions();
					Require(Current.ScrollX == Revealed.ScrollX && Current.ScrollY == Revealed.ScrollY,
					    "an oversized focus target aligned exactly with a viewport edge must not oscillate");
				}
			}
			Require(Scene->Close(Failure), Failure);
		}
		{
			std::string Failure;
			FPaintContext Canvas({0, 0, 10, 10});
			std::thread Worker([&]
			{
				Canvas.DrawLine(0, 0, 1, 1, 1, Graphics::FColor{1, 1, 1, 1}, Failure);
			});
			Worker.join();
			Require(Failure == "gui.wrong_thread", "paint operation lost its thread diagnostic");
			Require(Canvas.Finish(Failure) && !Canvas.DrawLine(0, 0, 1, 1, 1, Graphics::FColor{1, 1, 1, 1}, Failure) &&
			        Failure == "gui.paint_context_expired",
			    "paint operation lost its expired-canvas diagnostic");
		}
		{
			std::string Failure;
			auto Backend = std::make_unique<FBackend>();
			auto* View = Backend.get();
			auto Scene = FContext::Create(std::move(Backend), {200, 20, 1}, Failure);
			auto ScrollBar = FWidget::Create();
			FControlOptions Options;
			Options.Kind = EControlKind::ScrollBar;
			struct FRangeCase
			{
				double Maximum, PageSize, Width;
			};
			const auto Limit = std::numeric_limits<double>::max();
			const FRangeCase Cases[] = {{Limit, Limit, 100}, {Limit, Limit / 2, 200.0 / 3},
			    {1, 2, 400.0 / 3}, {1, 0, 8},
			    {0, 0, 200}, {1e-300, 1e300, 200}};
			Require(Scene->SetRoot(ScrollBar, Failure), Failure);
			for (const auto& Case : Cases)
			{
				Options.Maximum = Case.Maximum;
				Options.PageSize = Case.PageSize;
				Options.Value = Case.Maximum / 2;
				Require(ScrollBar->SetControlOptions(Options, Failure) && Scene->Update(0, Failure), Failure);
				FPaintContext Canvas({0, 0, 200, 20});
				Require(View->Nodes.at(0).Paint(Canvas, Failure) && Canvas.Finish(Failure), Failure);
				const auto& Vertices = Canvas.GetMeshes().at(0).Vertices;
				Require(std::abs(Vertices.at(1).X - Vertices.at(0).X - Case.Width) < .01,
				    "scrollbar page-size proportion changed at a numeric boundary");
			}
			Require(Scene->Close(Failure), Failure);
		}
		{
			std::string Failure;
			auto AnimationBackend = std::make_unique<FBackend>();
			auto* View = AnimationBackend.get();
			auto Scene = FContext::Create(std::move(AnimationBackend), {100, 100, 1}, Failure);
			auto Item = FWidget::Create();
			double Base = 0.2;
			Require(Item->Bind(
			            EProperty::Opacity,
			            [&](auto& Value, auto&)
			{
				Value = Base;
				return true;
			},
			            Failure) &&
			        Scene->SetRoot(Item, Failure) && Scene->Update(0, Failure),
			    Failure);
			FAnimationOptions Options;
			Options.Duration = 1;
			Options.MaxStep = 1;
			Require(Item->Animate(EProperty::Opacity, 1.0, Options, Failure) && Scene->Update(0, Failure), Failure);
			Base = 0.4;
			Require(Scene->Update(0.5, Failure) && std::abs(View->Nodes.at(0).Properties.Opacity - 0.6) < 1e-6,
			    "animation did not affect backend presentation");
			FPropertyValue Value;
			Require(Item->Get(EProperty::Opacity, Value, Failure) && std::get<double>(Value) == 0.4,
			    "animation replaced the base binding");
			Require(Scene->Update(1, Failure) && View->Nodes.at(0).Properties.Opacity == 0.4,
			    "animation completion did not reveal the current base");
			Options.bHoldEnd = true;
			Require(Item->Animate(EProperty::Opacity, 0.0, Options, Failure) && Scene->Update(1, Failure) &&
			        Scene->Update(2, Failure) && View->Nodes.at(0).Properties.Opacity == 0,
			    Failure);
			Base = 0.7;
			Require(Scene->Update(3, Failure) && View->Nodes.at(0).Properties.Opacity == 0 &&
			        Item->Get(EProperty::Opacity, Value, Failure) && std::get<double>(Value) == 0.7,
			    "held animation endpoint replaced the live base binding");
			Require(Scene->SetRoot({}, Failure) && Scene->SetRoot(Item, Failure) &&
			        Scene->Update(4, Failure) && View->Nodes.at(0).Properties.Opacity == 0,
			    "held animation endpoint was lost after remounting");
			Options.Duration = -1;
			Require(!Item->Animate(EProperty::Opacity, 1.0, Options, Failure) &&
			        Item->GetPresentation(EProperty::Opacity, Value, Failure) && std::get<double>(Value) == 0,
			    "rejected animation destroyed the previous presentation");
			Options.Duration = 1;
			Require(Item->Animate(EProperty::Opacity, 1.0, Options, Failure) && Scene->Update(4, Failure) &&
			        Scene->Update(4.5, Failure) && std::abs(View->Nodes.at(0).Properties.Opacity - 0.5) < 1e-6,
			    "new animation did not start from the held endpoint");
			Require(Item->StopAnimation(EProperty::Opacity, Failure) && Scene->Update(5, Failure) &&
			        View->Nodes.at(0).Properties.Opacity == 0.7 && Scene->Close(Failure),
			    Failure);
		}
		std::string Error;
		auto Backend = std::make_unique<FBackend>();
		auto* Recording = Backend.get();
		auto Context = FContext::Create(std::move(Backend), {100, 100, 1}, Error);
		Require(Context != nullptr, Error);
		auto Root = FObservedWidget::Create();
		auto Child = FWidget::Create();
		Require(Root->AddChild(Child, Error), Error);
		Require(!Child->AddChild(Root, Error), "cycle accepted");
		Require(Context->SetRoot(Root, Error), Error);
		Require(Context->Update(0, Error), Error);
		Require(Root->Initialized == 1 && Root->Mounted == 1 && Root->Changed == static_cast<int>(EProperty::Count),
		    "initial hooks");
		Require(Context->Update(1, Error), Error);
		Require(Root->Changed == static_cast<int>(EProperty::Count), "unchanged hooks repeated");
		Recording->bInvalidLayout = true;
		Require(!Context->Update(1, Error), "invalid backend geometry published");
		bool bPresented = true;
		Require(!Context->Render(bPresented, Error) && !bPresented, "render after failed update");
		FLayoutBox Previous;
		Require(Root->GetLayout(Previous, Error) && Previous.Border.Width == 100, "last successful geometry lost");
		Recording->bInvalidLayout = false;
		Root->bThrowNext = true;
		Require(Root->Set(EProperty::Gap, 1.0, Error), Error);
		Require(!Context->Update(1, Error), "property exception accepted");
		const int Notifications = Root->Changed;
		Require(Context->Update(1, Error) && Root->Changed == Notifications + 1,
		    "failed property notification was not retried");
		Require(!Child->Set(EProperty::Opacity, 2.0, Error), "invalid opacity accepted");
		Require(Child->SetStyle(EProperty::Gap, FPropertyValue{4.0}, Error), Error);
		Require(Child->Set(EProperty::Gap, 8.0, Error), Error);
		FPropertyValue Value;
		Require(Child->Get(EProperty::Gap, Value, Error) && std::get<double>(Value) == 8, "local precedence");
		Require(Child->Clear(EProperty::Gap, Error), Error);
		Require(Child->Get(EProperty::Gap, Value, Error) && std::get<double>(Value) == 4, "style fallback");
		int Reads = 0;
		Require(Child->Bind(
		            EProperty::Gap,
		            [&](auto& Out, auto&)
		{
			++Reads;
			Out = 12.0;
			return true;
		},
		            Error),
		    Error);
		Require(Context->Update(2, Error), Error);
		Require(Reads == 1, "binding evaluated repeatedly");
		Require(Child->Get(EProperty::Gap, Value, Error) && Reads == 1, "binding cache missed");
		Require(Child->Bind(
		            EProperty::Gap, [&](auto&, auto& Failure)
		{
			return Child->Get(EProperty::Gap, Value, Failure);
		}, Error),
		    Error);
		Require(!Context->Update(3, Error) && Error.find("binding_cycle") != std::string::npos,
		    "binding cycle undetected");
		Require(Child->Set(EProperty::Gap, 0.0, Error), Error);
		Require(Context->Update(3, Error), Error);
		int BoundaryEvents = 0;
		for (const auto Type : {Platform::EEventType::MouseEntered, Platform::EEventType::MouseLeft})
		{
			auto Subscription = Root->Subscribe(Type, false,
			    [&](auto& Event)
			{
				Require(Event.Target == Root, "mouse boundary notification did not target the root");
				++BoundaryEvents;
			}, Error);
			Require(Subscription.IsConnected(), "mouse boundary subscription failed: " + Error);
			Platform::FEvent Boundary;
			Boundary.Type = Type;
			Boundary.WindowId = 1;
			bool bBoundaryHandled = false;
			Require(Context->ProcessEvent(Boundary, bBoundaryHandled, Error), Error);
		}
		Require(BoundaryEvents == 2, "mouse boundary notifications were not delivered");
		std::string Order;
		Root->Subscribe(Platform::EEventType::PointerDown, true, [&](auto&)
		{
			Order += 'C';
		}, Error);
		Child->Subscribe(
		    Platform::EEventType::PointerDown, false,
		    [&](auto& Event)
		{
			Order += 'T';
			Event.PreventDefault();
		},
		    Error);
		Root->Subscribe(Platform::EEventType::PointerDown, false, [&](auto&)
		{
			Order += 'B';
		}, Error);
		Platform::FEvent Input;
		Input.Type = Platform::EEventType::PointerDown;
		Input.WindowId = 1;
		Input.X = Input.Y = 10;
		Input.Button = 1;
		bool bHandled = false;
		Require(Context->ProcessEvent(Input, bHandled, Error), Error);
		Require(Order == "CTB" && bHandled, "event route");
		Require(Child->Set(EProperty::Focusable, true, Error), Error);
		Require(Context->SetFocus(Child, Error), Error);
		Require(Context->CapturePointer(7, Child, Error), Error);
		Require(Child->Set(EProperty::Focusable, false, Error), Error);
		Require(Context->Update(4, Error), Error);
		Require(!Context->GetFocus(), "nonfocusable retained focus");
		Order.clear();
		Input.PointerId = 7;
		Input.X = Input.Y = 200;
		Require(Context->ProcessEvent(Input, bHandled, Error) && Order == "CTB",
		    "focusability change released pointer capture");
		Require(Child->Set(EProperty::Gap, 2.0, Error), Error);
		Require(Context->ProcessEvent(Input, bHandled, Error), "event queue blocked by property mutation");
		Require(Child->Bind(
		            EProperty::Gap,
		            [&](auto& Out, auto& Failure)
		{
			Out = 5.0;
			return Root->Set(EProperty::Gap, 10.0, Failure);
		},
		            Error),
		    Error);
		Require(!Context->Update(4, Error) && Error.find("getter_mutation") != std::string::npos,
		    "getter side effect accepted");
		Require(Child->Set(EProperty::Gap, 2.0, Error), Error);
		int Deferred = 0;
		Require(Context->Post([&](auto& Failure)
		{
			return !Context->Update(4, Failure);
		}, Error),
		    Error);
		Require(Context->Post([&](auto&) -> bool
		{
			throw std::runtime_error("deferred failure");
		}, Error),
		    Error);
		Require(Context->Post(
		            [&](auto&)
		{
			++Deferred;
			return true;
		},
		            Error),
		    Error);
		Require(!Context->Update(4, Error), "deferred exception accepted");
		Require(Context->Update(4, Error) && Deferred == 1, "remaining deferred work lost");
		Require(Root->RemoveChild(Child, Error), Error);
		Require(!Child->IsMounted(), "detached child mounted");
		Require(Context->SetRoot({}, Error), Error);
		Require(Context->SetRoot(Root, Error), Error);
		Require(Context->Update(5, Error), Error);
		Require(Root->Initialized == 1 && Root->Mounted == 2 && Root->Unmounted == 1, "remount hooks");
		double External = 1;
		Require(Child->Bind(
		            EProperty::Gap,
		            [&](auto& Out, auto&)
		{
			Out = External;
			return true;
		},
		            Error),
		    Error);
		Require(Root->AddChild(Child, Error) && Context->Update(6, Error), Error);
		Require(Root->RemoveChild(Child, Error), Error);
		auto SecondContext = FContext::Create(std::make_unique<FBackend>(), {100, 100, 1}, Error);
		External = 19;
		Require(SecondContext->SetRoot(Child, Error) && SecondContext->Update(0, Error), Error);
		Require(Child->Get(EProperty::Gap, Value, Error) && std::get<double>(Value) == 19,
		    "remount reused an old context binding cache");
		Require(SecondContext->Close(Error), Error);
		auto Disposable = FWidget::Create();
		const std::weak_ptr<FWidget> WeakDisposable = Disposable;
		auto* RawDisposable = Disposable.get();
		Require(Root->AddChild(Disposable, Error), Error);
		Disposable.reset();
		Require(RawDisposable->Dispose(Error) && WeakDisposable.expired(), "parent-owned disposal lifetime");
		auto ClosingContext = FContext::Create(std::make_unique<FBackend>(), {100, 100, 1}, Error);
		auto ClosingRoot = FObservedWidget::Create();
		auto ClosingChild = FObservedWidget::Create();
		Require(ClosingRoot->AddChild(ClosingChild, Error) && ClosingContext->SetRoot(ClosingRoot, Error) &&
		        ClosingContext->Update(0, Error),
		    Error);
		ClosingChild->ResetOwner = &ClosingContext;
		Require(ClosingRoot->RemoveChild(ClosingChild, Error) && !ClosingContext && ClosingRoot->Unmounted == 1,
		    "owner release interrupted unmount notifications");
		auto BatchRoot = FWidget::Create();
		auto First = FWidget::Create();
		auto Second = FWidget::Create();
		Require(BatchRoot->SetChildren({First}, Error), Error);
		Require(!BatchRoot->SetChildren({Second, Second}, Error) && BatchRoot->GetChild(0, Error) == First &&
		        First->GetParent() == BatchRoot && !Second->GetParent(),
		    "duplicate child changed tree before validation");
		Require(First->SetId("same", Error) && Second->SetId("same", Error), Error);
		Require(!BatchRoot->SetChildren({First, Second}, Error) && BatchRoot->GetChildCount() == 1 &&
		        !Second->GetParent(),
		    "duplicate ID left a partially attached child");
		Require(Second->SetId("second", Error) && BatchRoot->SetChildren({Second, First}, Error) &&
		        BatchRoot->GetChild(0, Error) == Second && BatchRoot->GetChild(1, Error) == First,
		    Error);
		Require(!Second->SetChildren({BatchRoot}, Error) && BatchRoot->GetChildCount() == 2,
		    "batch replacement introduced a cycle");
		Require(BatchRoot->SetChildren({Second}, Error) && !First->GetParent(), Error);
		bool bWrongThreadRejected = false;
		std::thread Worker(
		    [&]
		{
			std::string Failure;
			bWrongThreadRejected = !Root->Set(EProperty::Gap, 1.0, Failure);
		});
		Worker.join();
		Require(bWrongThreadRejected, "cross-thread mutation accepted");
		Require(Context->Close(Error), Error);

		// W18: Commands & shortcuts, context menus, form labels & TabIndex, modal Dialog initial focus/default/cancel,
		// and shared virtualized multi-select model.
		{
			class FW18Backend final : public IBackendContext
			{
			public:
				FCapabilities GetCapabilities() const noexcept override
				{
					FCapabilities Caps;
					Caps.bLayout = true;
					Caps.bRendering = true;
					Caps.bExtendedControls = true;
					return Caps;
				}
				bool Synchronize(const FViewport&, const std::vector<FBackendNode>& InNodes, std::string&) override
				{
					Nodes = InNodes;
					return true;
				}
				bool Update(double, std::vector<FLayoutBox>& Layout, std::string&) override
				{
					Layout.clear();
					double Y = 0;
					for (const auto& Node : Nodes)
					{
						Layout.push_back({Node.Id, {0, Y, 100, 20}, {0, Y, 100, 20}, 100, 20, 0, 0});
						Y += 20;
					}
					return true;
				}
				bool Render(bool& bPresented, std::string&) override
				{
					bPresented = true;
					return true;
				}
				bool Close(std::string&) override
				{
					return true;
				}
				std::vector<FBackendNode> Nodes;
			};

			auto W18Ctx = FContext::Create(std::make_unique<FW18Backend>(), {200, 200, 1.0}, Error);
			Require(W18Ctx != nullptr, Error);
			auto W18Root = FWidget::Create();
			auto Label = FWidget::Create();
			auto FieldA = FWidget::Create();
			auto FieldB = FWidget::Create();
			auto FieldSkip = FWidget::Create();
			auto ContextMenu = FWidget::Create();
			Require(W18Root && Label && FieldA && FieldB && FieldSkip && ContextMenu, "w18 widget creation failed");
			Require(FieldA->SetId("field-a", Error) && FieldB->SetId("field-b", Error), Error);
			Require(FieldA->Set(EProperty::Focusable, true, Error) &&
			        FieldB->Set(EProperty::Focusable, true, Error) &&
			        FieldSkip->Set(EProperty::Focusable, true, Error), Error);
			FControlOptions OptA, OptB, OptSkip, OptMenu;
			OptA.TabIndex = 2;
			OptB.TabIndex = 1;
			OptSkip.TabIndex = -1;
			OptMenu.Kind = EControlKind::Popup;
			OptMenu.bOpen = false;
			OptMenu.bModal = false;
			Require(FieldA->SetControlOptions(OptA, Error) && FieldB->SetControlOptions(OptB, Error) &&
			        FieldSkip->SetControlOptions(OptSkip, Error) && ContextMenu->SetControlOptions(OptMenu, Error),
			    Error);
			Require(Label->SetLabelTarget(FieldA, Error), Error);
			Require(FieldA->SetContextMenu(ContextMenu, Error), Error);
			Require(W18Root->AddChild(Label, Error) && W18Root->AddChild(FieldA, Error) &&
			        W18Root->AddChild(FieldB, Error) && W18Root->AddChild(FieldSkip, Error) &&
			        W18Root->AddChild(ContextMenu, Error), Error);
			Require(W18Ctx->SetRoot(W18Root, Error) && W18Ctx->Update(0, Error), Error);

			// 1. Local TabIndex ordering: FieldB (TabIndex 1) -> FieldA (TabIndex 2), skipping FieldSkip (TabIndex -1).
			Platform::FEvent TabKey;
			TabKey.Type = Platform::EEventType::KeyDown;
			TabKey.WindowId = 1;
			TabKey.Key = Platform::EKey::Tab;
			bool bTabHandled = false;
			Require(W18Ctx->ProcessEvent(TabKey, bTabHandled, Error) && W18Ctx->GetFocus() == FieldB,
			    "Tab did not focus lowest non-negative TabIndex first");
			Require(W18Ctx->ProcessEvent(TabKey, bTabHandled, Error) && W18Ctx->GetFocus() == FieldA,
			    "Tab did not advance to second TabIndex");
			Require(W18Ctx->ProcessEvent(TabKey, bTabHandled, Error) && W18Ctx->GetFocus() == FieldB,
			    "Tab did not skip negative TabIndex and wrap");

			// 2. Form label click transfers focus to LabelTarget.
			Require(W18Ctx->SetFocus(FieldB, Error), Error);
			Platform::FEvent LabelClick;
			LabelClick.Type = Platform::EEventType::PointerDown;
			LabelClick.WindowId = 1;
			LabelClick.Button = 1;
			LabelClick.X = 10;
			LabelClick.Y = 25; // Label is 2nd node (Y=20..40)
			bool bLabelHandled = false;
			Require(W18Ctx->ProcessEvent(LabelClick, bLabelHandled, Error) && bLabelHandled &&
			        W18Ctx->GetFocus() == FieldA,
			    "clicking form label did not focus its target");

			// 3. Commands & shortcuts: window scope (with no focus), focus scope override, repeat suppression,
			// CanExecute disabled check, and shared ExecuteCommand.
			int SaveCount = 0;
			int ScopedSaveCount = 0;
			bool bCanSave = true;
			std::uint64_t WinCmdId = 0, ScopedCmdId = 0;
			FCommandBinding WinSave;
			WinSave.Command = "save";
			WinSave.Shortcut.Key = Platform::EKey::S;
			WinSave.Shortcut.bPrimaryModifier = true;
			WinSave.CanExecute = [&]() { return bCanSave; };
			WinSave.Execute = [&](std::string&) { ++SaveCount; return true; };
			Require(W18Ctx->RegisterCommand(std::move(WinSave), WinCmdId, Error) && WinCmdId != 0, Error);

			// Clear focus: window shortcut must still fire!
			Require(W18Ctx->SetFocus(nullptr, Error), Error);
			Platform::FEvent SaveKey;
			SaveKey.Type = Platform::EEventType::KeyDown;
			SaveKey.WindowId = 1;
			SaveKey.Key = Platform::EKey::S;
#if defined(__APPLE__)
			SaveKey.Modifiers = 8;
#else
			SaveKey.Modifiers = 2;
#endif
			bool bCmdHandled = false;
			Require(W18Ctx->ProcessEvent(SaveKey, bCmdHandled, Error) && bCmdHandled && SaveCount == 1,
			    "window-scoped shortcut did not fire with no child focus");
			// Repeat key must not re-fire when bAllowRepeat == false.
			SaveKey.bRepeat = true;
			bCmdHandled = false;
			Require(W18Ctx->ProcessEvent(SaveKey, bCmdHandled, Error) && !bCmdHandled && SaveCount == 1,
			    "shortcut fired on key repeat when bAllowRepeat was false");
			SaveKey.bRepeat = false;
			// Disabled command must not fire.
			bCanSave = false;
			Require(W18Ctx->ProcessEvent(SaveKey, bCmdHandled, Error) && !bCmdHandled && SaveCount == 1,
			    "disabled command executed");
			bCanSave = true;
			// Focus-scoped binding overrides window binding when focused inside scope.
			FCommandBinding FieldSave;
			FieldSave.Command = "save";
			FieldSave.Shortcut.Key = Platform::EKey::S;
			FieldSave.Shortcut.bPrimaryModifier = true;
			FieldSave.Scope = FieldA;
			FieldSave.Execute = [&](std::string&) { ++ScopedSaveCount; return true; };
			Require(W18Ctx->RegisterCommand(std::move(FieldSave), ScopedCmdId, Error), Error);
			Require(W18Ctx->SetFocus(FieldA, Error), Error);
			Require(W18Ctx->ProcessEvent(SaveKey, bCmdHandled, Error) && bCmdHandled &&
			        ScopedSaveCount == 1 && SaveCount == 1,
			    "focus-scoped command did not take precedence over window command");
			Require(W18Ctx->ExecuteCommand("save", Error) && ScopedSaveCount == 2,
			    "ExecuteCommand did not invoke active scoped command");

			// 4. Context menu: right-click opens menu with target independent of focus, and removing target closes it.
			Require(W18Ctx->SetFocus(FieldB, Error), Error);
			Platform::FEvent RightClick;
			RightClick.Type = Platform::EEventType::PointerDown;
			RightClick.WindowId = 1;
			RightClick.Button = 2;
			RightClick.X = 10;
			RightClick.Y = 45; // FieldA is 3rd node (Y=40..60)
			bool bMenuHandled = false;
			Require(W18Ctx->ProcessEvent(RightClick, bMenuHandled, Error) && bMenuHandled &&
			        ContextMenu->GetControlOptions().bOpen && W18Ctx->GetContextMenuTarget() == FieldA,
			    "right-click did not open attached context menu with independent target");
			// Target removal closes context menu.
			Require(W18Root->RemoveChild(FieldA, Error) && W18Ctx->Update(1, Error) &&
			        !ContextMenu->GetControlOptions().bOpen && !W18Ctx->GetContextMenuTarget(),
			    "removing context menu target did not close active context menu");

			// 5. Modal Dialog: initial focus, DefaultAction (Enter), CancelAction (Escape), and modal blocking window commands.
			auto Modal = FWidget::Create();
			auto OkBtn = FWidget::Create();
			auto CancelBtn = FWidget::Create();
			auto ModalInput = FWidget::Create();
			Require(Modal && OkBtn && CancelBtn && ModalInput, "modal widget creation failed");
			FControlOptions ModalOpt, BtnOpt;
			ModalOpt.Kind = EControlKind::Popup;
			ModalOpt.bModal = true;
			ModalOpt.bOpen = true;
			BtnOpt.Kind = EControlKind::Button;
			Require(Modal->SetControlOptions(ModalOpt, Error) && OkBtn->SetControlOptions(BtnOpt, Error) &&
			        CancelBtn->SetControlOptions(BtnOpt, Error) &&
			        ModalInput->Set(EProperty::Focusable, true, Error), Error);
			int OkClicks = 0, CancelClicks = 0;
			Require(OkBtn->SetControlCallback([&](const FControlChange& C, std::string&)
			{
				if (C.Action == EControlAction::Clicked) ++OkClicks;
				return true;
			}, Error), Error);
			Require(CancelBtn->SetControlCallback([&](const FControlChange& C, std::string&)
			{
				if (C.Action == EControlAction::Clicked) ++CancelClicks;
				return true;
			}, Error), Error);
			Require(Modal->AddChild(ModalInput, Error) && Modal->AddChild(OkBtn, Error) &&
			        Modal->AddChild(CancelBtn, Error) && W18Root->AddChild(Modal, Error), Error);
			Require(Modal->SetInitialFocus(ModalInput, Error) && Modal->SetDefaultAction(OkBtn, Error) &&
			        Modal->SetCancelAction(CancelBtn, Error), Error);
			Require(W18Ctx->Update(2, Error) && W18Ctx->GetFocus() == ModalInput,
			    "modal did not apply InitialFocus on open");
			// Window-scoped shortcut must be blocked while modal is active.
			bCmdHandled = false;
			Require(W18Ctx->ProcessEvent(SaveKey, bCmdHandled, Error) && !bCmdHandled && SaveCount == 1,
			    "window-scoped shortcut bypassed active modal scope");
			// ExecuteCommand must resolve modal-scoped commands even when no child inside the modal is focused.
			int ModalApplyCount = 0;
			std::uint64_t ModalCmdId = 0;
			FCommandBinding ModalApply;
			ModalApply.Command = "modal-apply";
			ModalApply.Scope = Modal;
			ModalApply.Execute = [&](std::string&) { ++ModalApplyCount; return true; };
			Require(W18Ctx->RegisterCommand(std::move(ModalApply), ModalCmdId, Error) && ModalCmdId != 0, Error);
			Require(W18Ctx->SetFocus(nullptr, Error), Error);
			Require(W18Ctx->ExecuteCommand("modal-apply", Error) && ModalApplyCount == 1,
			    "ExecuteCommand did not invoke modal-scoped command when modal had no focused child");
			Require(W18Ctx->ExecuteCommand("save", Error) && SaveCount == 1,
			    "ExecuteCommand invoked window-scoped command while modal was active");
			Require(W18Ctx->SetFocus(ModalInput, Error), Error);
			// Enter triggers DefaultAction once.
			Platform::FEvent EnterKey;
			EnterKey.Type = Platform::EEventType::KeyDown;
			EnterKey.WindowId = 1;
			EnterKey.Key = Platform::EKey::Enter;
			bool bEnterHandled = false;
			Require(W18Ctx->ProcessEvent(EnterKey, bEnterHandled, Error) && bEnterHandled && OkClicks == 1,
			    "Enter did not invoke modal DefaultAction");
			// Escape triggers CancelAction once.
			Platform::FEvent EscKey;
			EscKey.Type = Platform::EEventType::KeyDown;
			EscKey.WindowId = 1;
			EscKey.Key = Platform::EKey::Escape;
			bool bEscHandled = false;
			Require(W18Ctx->ProcessEvent(EscKey, bEscHandled, Error) && bEscHandled && CancelClicks == 1,
			    "Escape did not invoke modal CancelAction");
			Require(W18Ctx->Close(Error), Error);

			// 6. Shared virtualized multi-select model (ListView/TableView/TreeView).
			FMultiSelectionModel Sel;
			const std::vector<std::string> Keys = {"k0", "k1", "k2", "k3", "k4", "k5"};
			auto IsEnabled = [](const std::string& Key) { return Key != "k2"; };
			Sel.SetMode(ESelectionMode::Single);
			auto C1 = Sel.ComputeCandidate({"k1", false, false}, Keys, IsEnabled);
			Require(C1.bChanged && C1.SelectedKeys == std::vector<std::string>{"k1"}, "single select failed");
			Sel.Commit(C1.SelectedKeys, C1.FocusedKey, C1.AnchorKey);
			// Multiple select: Shift range across off-screen keys skips disabled k2.
			Sel.SetMode(ESelectionMode::Multiple);
			auto C2 = Sel.ComputeCandidate({"k4", false, true}, Keys, IsEnabled);
			Require(C2.bChanged && C2.SelectedKeys == std::vector<std::string>({"k1", "k3", "k4"}) &&
			        C2.AnchorKey == "k1" && C2.FocusedKey == "k4",
			    "Shift range did not follow logical order or skip disabled virtual item");
			Sel.Commit(C2.SelectedKeys, C2.FocusedKey, C2.AnchorKey);
			// Ctrl/Cmd toggle removes k3 and updates anchor/focus.
			auto C3 = Sel.ComputeCandidate({"k3", true, false}, Keys, IsEnabled);
			Require(C3.bChanged && C3.SelectedKeys == std::vector<std::string>({"k1", "k4"}) &&
			        C3.AnchorKey == "k3" && C3.FocusedKey == "k3",
			    "Ctrl/Cmd toggle failed");
			Sel.Commit(C3.SelectedKeys, C3.FocusedKey, C3.AnchorKey);
			// Reconcile after tree collapse / item removal invalidates stale anchor k3 and removed k4.
			const std::vector<std::string> Collapsed = {"k0", "k1", "k5"};
			auto C4 = Sel.Reconcile(Collapsed, IsEnabled);
			Require(C4.bChanged && Sel.GetSelectedKeys() == std::vector<std::string>{"k1"} &&
			        Sel.GetAnchorKey().empty(),
			    "Reconcile did not clean collapsed/removed keys and stale anchor");
			// Shift click with stale/empty anchor selects target cleanly as new anchor.
			auto C5 = Sel.ComputeCandidate({"k5", false, true}, Collapsed, IsEnabled);
			Require(C5.bChanged && C5.SelectedKeys == std::vector<std::string>{"k5"} && C5.AnchorKey == "k5",
			    "stale anchor fallback failed");
		}
		// GUI-02: Command callback lifecycle & expired weak scope safety (both ExecuteCommand and shortcut paths).
		{
			auto CmdCtx = FContext::Create(std::make_unique<FBackend>(), {200, 100, 1}, Error);
			auto CmdRoot = FWidget::Create();
			auto CmdFocus = FWidget::Create();
			Require(CmdRoot && CmdFocus && CmdFocus->Set(EProperty::Focusable, true, Error) &&
			        CmdRoot->AddChild(CmdFocus, Error) && CmdCtx->SetRoot(CmdRoot, Error) &&
			        CmdCtx->Update(0, Error) && CmdCtx->SetFocus(CmdFocus, Error), Error);

			// 1. Expired weak scope at registration time MUST NOT degenerate into a window-global command.
			std::weak_ptr<FWidget> ExpiredWeak;
			{
				auto Ephemeral = FWidget::Create();
				ExpiredWeak = Ephemeral;
			}
			Require(ExpiredWeak.expired(), "expected expired weak_ptr");
			int ExpiredCalls = 0;
			std::uint64_t ExpiredId = 0;
			FCommandBinding ExpiredBinding;
			ExpiredBinding.Command = "expired-only";
			ExpiredBinding.Shortcut = {Platform::EKey::K, 0, true, false};
			ExpiredBinding.Scope = ExpiredWeak;
			ExpiredBinding.Execute = [&](std::string&) { ++ExpiredCalls; return true; };
			Require(CmdCtx->RegisterCommand(std::move(ExpiredBinding), ExpiredId, Error) && ExpiredId != 0, Error);
			Require(CmdCtx->ExecuteCommand("expired-only", Error) && ExpiredCalls == 0,
			    "expired weak scope degenerated into window-global ExecuteCommand");
			Platform::FEvent KeyK;
			KeyK.Type = Platform::EEventType::KeyDown;
			KeyK.WindowId = 1;
			KeyK.Key = Platform::EKey::K;
#if defined(__APPLE__)
			KeyK.Modifiers = 8u;
#else
			KeyK.Modifiers = 2u;
#endif
			bool bHandledK = false;
			Require(CmdCtx->ProcessEvent(KeyK, bHandledK, Error) && !bHandledK && ExpiredCalls == 0,
			    "expired weak scope degenerated into window-global shortcut");

			// 2. Self-unregister in CanExecute returning true (must NOT execute) + fallback to next candidate;
			//    also tests unregistering next candidate and re-registering same-name command (must NOT run in same dispatch).
			for (const bool bUseShortcut : {false, true})
			{
				int C1Exec = 0, C2Can = 0, C2Exec = 0, C3Exec = 0, NewExec = 0;
				std::uint64_t Id1 = 0, Id2 = 0, Id3 = 0, IdNew = 0;
				FShortcut Sc = {Platform::EKey::J, 0, true, false};

				FCommandBinding B1;
				B1.Command = "reenter-true";
				if (bUseShortcut) B1.Shortcut = Sc;
				B1.CanExecute = [&]()
				{
					std::string Err;
					(void)CmdCtx->UnregisterCommand(Id1, Err);
					(void)CmdCtx->UnregisterCommand(Id2, Err);
					FCommandBinding Replacement;
					Replacement.Command = "reenter-true";
					if (bUseShortcut) Replacement.Shortcut = Sc;
					Replacement.Execute = [&](std::string&) { ++NewExec; return true; };
					(void)CmdCtx->RegisterCommand(std::move(Replacement), IdNew, Err);
					return true; // self-unregistered then returned true!
				};
				B1.Execute = [&](std::string&) { ++C1Exec; return true; };

				FCommandBinding B2;
				B2.Command = "reenter-true";
				if (bUseShortcut) B2.Shortcut = Sc;
				B2.CanExecute = [&]() { ++C2Can; return true; };
				B2.Execute = [&](std::string&) { ++C2Exec; return true; };

				FCommandBinding B3;
				B3.Command = "reenter-true";
				if (bUseShortcut) B3.Shortcut = Sc;
				B3.Execute = [&](std::string&) { ++C3Exec; return true; };

				Require(CmdCtx->RegisterCommand(std::move(B1), Id1, Error) &&
				        CmdCtx->RegisterCommand(std::move(B2), Id2, Error) &&
				        CmdCtx->RegisterCommand(std::move(B3), Id3, Error), Error);

				if (bUseShortcut)
				{
					Platform::FEvent KeyJ = KeyK;
					KeyJ.Key = Platform::EKey::J;
					bool bHandledJ = false;
					Require(CmdCtx->ProcessEvent(KeyJ, bHandledJ, Error) && bHandledJ, Error);
				}
				else
				{
					Require(CmdCtx->ExecuteCommand("reenter-true", Error), Error);
				}
				Require(C1Exec == 0 && C2Can == 0 && C2Exec == 0 && NewExec == 0 && C3Exec == 1,
				    "command dispatch used self-unregistered, deleted-next, or newly-registered binding");
				Require(CmdCtx->UnregisterCommand(Id3, Error) && CmdCtx->UnregisterCommand(IdNew, Error), Error);
			}

			// 3. Self-unregister in CanExecute returning false + mutable capture state preservation.
			{
				int FallbackCalls = 0;
				std::uint64_t SelfFalseId = 0, MutableId = 0;
				FCommandBinding SelfFalse;
				SelfFalse.Command = "self-false";
				SelfFalse.CanExecute = [&]()
				{
					std::string Err;
					(void)CmdCtx->UnregisterCommand(SelfFalseId, Err);
					return false;
				};
				SelfFalse.Execute = [&](std::string&) { return false; };

				auto ObservedCount = std::make_shared<int>(0);
				FCommandBinding MutableCmd;
				MutableCmd.Command = "self-false";
				MutableCmd.Execute = [Count = 0, ObservedCount, &FallbackCalls](std::string&) mutable
				{
					++Count;
					*ObservedCount = Count;
					++FallbackCalls;
					return true;
				};
				Require(CmdCtx->RegisterCommand(std::move(SelfFalse), SelfFalseId, Error) &&
				        CmdCtx->RegisterCommand(std::move(MutableCmd), MutableId, Error), Error);
				Require(CmdCtx->ExecuteCommand("self-false", Error) && FallbackCalls == 1 && *ObservedCount == 1,
				    "self-unregister returning false failed to fall through");
				Require(CmdCtx->ExecuteCommand("self-false", Error) && FallbackCalls == 2 && *ObservedCount == 2,
				    "mutable lambda capture state was not preserved across command invocations");
				Require(CmdCtx->UnregisterCommand(MutableId, Error), Error);
			}

			// 4. Shortcut dispatch guard rejects Close(); direct ExecuteCommand allows Close() safely.
			{
				bool bShortcutCloseRejected = false;
				std::uint64_t CloseScId = 0;
				FCommandBinding CloseSc;
				CloseSc.Command = "close-sc";
				CloseSc.Shortcut = {Platform::EKey::L, 0, true, false};
				CloseSc.Execute = [&](std::string&)
				{
					std::string CloseErr;
					bShortcutCloseRejected = !CmdCtx->Close(CloseErr) && CloseErr == "gui.reentrant_operation";
					return true;
				};
				Require(CmdCtx->RegisterCommand(std::move(CloseSc), CloseScId, Error), Error);
				Platform::FEvent KeyL = KeyK;
				KeyL.Key = Platform::EKey::L;
				bool bHandledL = false;
				Require(CmdCtx->ProcessEvent(KeyL, bHandledL, Error) && bHandledL && bShortcutCloseRejected &&
				        CmdCtx->IsOpen(),
				    "shortcut dispatch did not guard against re-entrant Close");

				int AfterCloseExec = 0;
				std::uint64_t DirectCloseId = 0;
				FCommandBinding DirectClose;
				DirectClose.Command = "close-direct";
				DirectClose.CanExecute = [&]()
				{
					std::string CloseErr;
					Require(CmdCtx->Close(CloseErr), CloseErr);
					return true;
				};
				DirectClose.Execute = [&](std::string&) { ++AfterCloseExec; return true; };
				Require(CmdCtx->RegisterCommand(std::move(DirectClose), DirectCloseId, Error), Error);
				Require(CmdCtx->ExecuteCommand("close-direct", Error) && !CmdCtx->IsOpen() && AfterCloseExec == 0,
				    "closing Context inside ExecuteCommand CanExecute did not safely abort Execute");
			}
		}

		// GUI-08: Animation completion, cancellation, replacement, retry, mount-generation, and idle recovery.
		{
			auto AnimBackend = std::make_unique<FBackend>();
			auto* RawBackend = AnimBackend.get();
			auto AnimCtx = FContext::Create(std::move(AnimBackend), {300, 200, 1}, Error);
			Require(AnimCtx && AnimCtx->SetIdleFrameReuseEnabled(true, Error), Error);
			auto AnimRoot = FWidget::Create();
			auto Box = FWidget::Create();
			Require(Box->Set(EProperty::Opacity, 1.0, Error) && AnimRoot->AddChild(Box, Error) &&
			        AnimCtx->SetRoot(AnimRoot, Error) && AnimCtx->Update(0.0, Error), Error);

			std::vector<FAnimationEvent> Events;
			FAnimationOptions Opt;
			Opt.Duration = 0.25;
			Opt.Delay = 0.125;
			Opt.MaxStep = 0.25;
			Opt.bHoldEnd = true;
			Opt.OnComplete = [&](const FAnimationEvent& Ev, std::string&)
			{
				Events.push_back(Ev);
				return true;
			};
			Require(Box->Animate(EProperty::Opacity, 0.2, Opt, Error), Error);
			Require(AnimCtx->Update(0.0, Error) && Events.empty(), "animation completed too early");
			// Long step clamped to MaxStep (0.25 -> age 0.25 < 0.375).
			Require(AnimCtx->Update(1.0, Error) && Events.empty(), "MaxStep clamp failed");
			// Next step reaches 0.375 -> natural completion.
			Require(AnimCtx->Update(1.25, Error) && Events.size() == 1 &&
			        Events[0].Outcome == EAnimationOutcome::Completed && Events[0].Property == EProperty::Opacity &&
			        Events[0].PlayId > 0,
			    "natural animation completion callback failed");
			// HoldEnd preserves presented value 0.2 and context recovers to idle.
			FPropertyValue Presented;
			Require(Box->GetPresentation(EProperty::Opacity, Presented, Error) &&
			        std::abs(std::get<double>(Presented) - 0.2) < 1e-6,
			    "HoldEnd did not preserve presented endpoint");
			Require(!AnimCtx->NeedsUpdate(), "context did not recover to idle after animation completion");
			// Render failure + retry must not re-fire completion callback.
			RawBackend->bFailRender = true;
			bool bPresented = false;
			Require(!AnimCtx->Render(bPresented, Error), "expected injected render failure");
			RawBackend->bFailRender = false;
			Require(AnimCtx->Render(bPresented, Error) && Events.size() == 1,
			    "render retry re-fired animation completion callback");

			// Stop when no track is active must not fire any callback.
			Require(Box->StopAnimation(EProperty::Opacity, Error) && AnimCtx->Update(1.3, Error) && Events.size() == 1,
			    "StopAnimation with no active track fired unexpected callback");

			// Replacement + failed retarget preserving original track.
			Events.clear();
			Opt.Delay = 0.0;
			Opt.Duration = 0.5;
			Opt.MaxStep = 0.5;
			Opt.bHoldEnd = false;
			Require(Box->Animate(EProperty::Opacity, 0.5, Opt, Error), Error);
			const auto FirstPlayId = [&]()
			{
				// Invalid retarget (negative duration) must fail and preserve the original track.
				FAnimationOptions BadOpt = Opt;
				BadOpt.Duration = -1.0;
				Require(!Box->Animate(EProperty::Opacity, 0.9, BadOpt, Error), "invalid retarget succeeded");
				Require(AnimCtx->Update(1.4, Error) && Events.empty(), "failed retarget cancelled original track");
				// Valid retarget replaces the track.
				Require(Box->Animate(EProperty::Opacity, 0.8, Opt, Error), Error);
				// Inject Synchronize failure: Replaced event must be retained for retry!
				RawBackend->bFailSync = true;
				Require(!AnimCtx->Update(1.5, Error) && Events.empty(),
				    "failed sync delivered animation callback prematurely");
				RawBackend->bFailSync = false;
				Require(AnimCtx->Update(1.5, Error) && Events.size() == 1 &&
				        Events[0].Outcome == EAnimationOutcome::Replaced,
				    "retry after sync failure did not deliver retained Replaced callback");
				return Events[0].PlayId;
			}();
			// Explicit StopAnimation delivers Cancelled once for the second play instance.
			Require(Box->StopAnimation(EProperty::Opacity, Error) && AnimCtx->Update(1.6, Error) &&
			        Events.size() == 2 && Events[1].Outcome == EAnimationOutcome::Cancelled &&
			        Events[1].PlayId != FirstPlayId,
			    "StopAnimation did not deliver Cancelled with distinct PlayId");

			// Unmount/remount invalidates stale pending animation callback.
			Events.clear();
			Require(Box->Animate(EProperty::Opacity, 0.3, Opt, Error), Error);
			Require(Box->StopAnimation(EProperty::Opacity, Error), Error);
			Require(AnimRoot->RemoveChild(Box, Error) && AnimRoot->AddChild(Box, Error), Error);
			Require(AnimCtx->Update(1.7, Error) && Events.empty(),
			    "unmount/remount did not discard stale animation callback");
			Require(AnimCtx->Close(Error), Error);
		}

		// GUI-10: Tri-state CheckBox, ToggleSwitch 2-state guard, and indeterminate ProgressBar idle driving.
		{
			auto CtrlCtx = FContext::Create(std::make_unique<FBackend>(), {300, 200, 1}, Error);
			Require(CtrlCtx && CtrlCtx->SetIdleFrameReuseEnabled(true, Error), Error);
			auto CtrlRoot = FWidget::Create();
			auto Check = FWidget::Create();
			auto Toggle = FWidget::Create();
			auto Progress = FWidget::Create();
			FControlOptions CheckOpt;
			CheckOpt.Kind = EControlKind::CheckBox;
			CheckOpt.bThreeState = true;
			FControlOptions ToggleOpt;
			ToggleOpt.Kind = EControlKind::ToggleSwitch;
			ToggleOpt.bIndeterminate = true;
			Require(!Toggle->SetControlOptions(ToggleOpt, Error), "ToggleSwitch must reject indeterminate state");
			ToggleOpt.bIndeterminate = false;
			FControlOptions ProgOpt;
			ProgOpt.Kind = EControlKind::ProgressBar;
			ProgOpt.bIndeterminate = true;
			Require(Check->SetControlOptions(CheckOpt, Error) && Toggle->SetControlOptions(ToggleOpt, Error) &&
			        Progress->SetControlOptions(ProgOpt, Error) &&
			        CtrlRoot->SetChildren({Check, Toggle, Progress}, Error) &&
			        CtrlCtx->SetRoot(CtrlRoot, Error) && CtrlCtx->Update(0.0, Error), Error);

			// Three-state cycling: Unchecked -> Checked -> Indeterminate -> Unchecked.
			Require(Check->Activate(Error) && Check->GetControlOptions().bChecked &&
			        !Check->GetControlOptions().bIndeterminate, "3-state step 1 failed");
			Require(Check->Activate(Error) && !Check->GetControlOptions().bChecked &&
			        Check->GetControlOptions().bIndeterminate, "3-state step 2 failed");
			Require(Check->Activate(Error) && !Check->GetControlOptions().bChecked &&
			        !Check->GetControlOptions().bIndeterminate, "3-state step 3 failed");

			// Indeterminate ProgressBar keeps frame driving active while visible, stops when determinate/hidden/unmounted.
			Require(CtrlCtx->Update(0.1, Error) && CtrlCtx->NeedsUpdate(),
			    "indeterminate ProgressBar did not keep frame driving active");
			Require(Progress->Set(EProperty::Visibility, EVisibility::Hidden, Error) &&
			        CtrlCtx->Update(0.2, Error) && !CtrlCtx->NeedsUpdate(),
			    "hidden indeterminate ProgressBar did not stop frame driving");
			Require(Progress->Set(EProperty::Visibility, EVisibility::Visible, Error) &&
			        CtrlCtx->Update(0.3, Error) && CtrlCtx->NeedsUpdate(),
			    "visible indeterminate ProgressBar did not resume frame driving");
			ProgOpt.bIndeterminate = false;
			ProgOpt.Value = 0.5;
			Require(Progress->SetControlOptions(ProgOpt, Error) &&
			        CtrlCtx->Update(0.4, Error) && !CtrlCtx->NeedsUpdate(),
			    "determinate ProgressBar did not stop frame driving");
			Require(CtrlCtx->Close(Error), Error);
		}

		// GUI-12: Keyboard-focus ToolTip triggering/dismissal and shared ResolveDescription semantics.
		{
			auto TipBackend = std::make_unique<FBackend>();
			TipBackend->Capabilities.bExtendedControls = true;
			auto TipCtx = FContext::Create(std::move(TipBackend), {300, 200, 1}, Error);
			auto TipRoot = FWidget::Create();
			auto Anchor = FWidget::Create();
			auto Other = FWidget::Create();
			auto Tip = FWidget::Create();
			FControlOptions BtnOpt;
			BtnOpt.Kind = EControlKind::Button;
			FControlOptions TipOpt;
			TipOpt.Kind = EControlKind::ToolTip;
			TipOpt.bAutoOpen = true;
			TipOpt.bOpenOnFocus = false;
			Require(Anchor->SetControlOptions(BtnOpt, Error) && Anchor->Set(EProperty::Focusable, true, Error) &&
			        Other->SetControlOptions(BtnOpt, Error) && Other->Set(EProperty::Focusable, true, Error) &&
			        Tip->SetControlOptions(TipOpt, Error) && Tip->Set(EProperty::Text, std::string("Save document"), Error) &&
			        Tip->Set(EProperty::HitTest, EHitTestMode::None, Error) &&
			        Anchor->AddChild(Tip, Error) && TipRoot->SetChildren({Anchor, Other}, Error) &&
			        TipCtx->SetRoot(TipRoot, Error) && TipCtx->Update(0.0, Error), Error);

			// ResolveDescription returns ToolTip text even when ToolTip is closed.
			Require(!Tip->GetControlOptions().bOpen && Anchor->ResolveDescription() == "Save document",
			    "ResolveDescription failed to read closed ToolTip text");
			// Explicit Description overrides ToolTip fallback.
			Require(Anchor->SetDescription("Custom accessible description", Error) &&
			        Anchor->ResolveDescription() == "Custom accessible description",
			    "explicit Description did not override ToolTip fallback");
			Require(Anchor->SetDescription("", Error) && Anchor->ResolveDescription() == "Save document",
			    "clearing explicit Description did not restore ToolTip fallback");

			// Default bOpenOnFocus=false does not open on focus.
			Require(TipCtx->SetFocus(Anchor, Error) && TipCtx->Update(0.1, Error) && !Tip->GetControlOptions().bOpen,
			    "default ToolTip opened on focus when bOpenOnFocus was false");

			// Enable bOpenOnFocus=true -> opens on focus, keeps focus on anchor.
			TipOpt.bOpenOnFocus = true;
			Require(Tip->SetControlOptions(TipOpt, Error) && TipCtx->Update(0.2, Error) &&
			        Tip->GetControlOptions().bOpen && TipCtx->GetFocus() == Anchor,
			    "focus-triggered ToolTip did not open or stole focus");

			// Escape dismisses focus-triggered ToolTip without stealing focus from Anchor.
			Platform::FEvent Esc;
			Esc.WindowId = 1;
			Esc.Type = Platform::EEventType::KeyDown;
			Esc.Key = Platform::EKey::Escape;
			bool bEscHandled = false;
			Require(TipCtx->ProcessEvent(Esc, bEscHandled, Error) && bEscHandled && TipCtx->Update(0.3, Error) &&
			        !Tip->GetControlOptions().bOpen && TipCtx->GetFocus() == Anchor,
			    "Escape did not dismiss focus-triggered ToolTip cleanly");

			// Moving focus away and back re-triggers the ToolTip.
			Require(TipCtx->SetFocus(Other, Error) && TipCtx->Update(0.4, Error) && !Tip->GetControlOptions().bOpen, Error);
			Require(TipCtx->SetFocus(Anchor, Error) && TipCtx->Update(0.5, Error) && Tip->GetControlOptions().bOpen,
			    "refocusing anchor did not re-open focus-triggered ToolTip");
			Require(TipCtx->Close(Error), Error);
		}

		// GUI-16: Grid track & breakpoint parser + validation contracts.
		{
			std::vector<FGridTrack> Tracks;
			Require(ParseGridTracks("140px auto 1fr 2fr", Tracks, Error) && Tracks.size() == 4 &&
			        Tracks[0].Unit == EGridTrackUnit::Pixel && Tracks[0].Value == 140.0 &&
			        Tracks[1].Unit == EGridTrackUnit::Auto &&
			        Tracks[2].Unit == EGridTrackUnit::Fractional && Tracks[2].Value == 1.0 &&
			        Tracks[3].Unit == EGridTrackUnit::Fractional && Tracks[3].Value == 2.0,
			    "ParseGridTracks failed: " + Error);
			Require(!ParseGridTracks("0fr", Tracks, Error), "zero fractional track should be rejected");
			std::vector<FGridBreakpoint> Bps;
			Require(ParseGridBreakpoints("800:140px 1fr 1fr; 0:1fr; 480:2", Bps, Error) && Bps.size() == 3 &&
			        Bps[0].MinWidth == 0.0 && Bps[1].MinWidth == 480.0 && Bps[1].Columns == 2 &&
			        Bps[2].MinWidth == 800.0 && Bps[2].ColumnTracks.size() == 3,
			    "ParseGridBreakpoints failed: " + Error);
			FControlOptions GridOpt;
			GridOpt.Kind = EControlKind::Grid;
			GridOpt.ColumnTracks = Tracks;
			GridOpt.ResponsiveBreakpoints = Bps;
			GridOpt.ColumnSpan = 2;
			GridOpt.RowSpan = 2;
			Require(ValidateControlOptions(GridOpt, Error), "valid grid options rejected: " + Error);
			GridOpt.ColumnSpan = 0;
			Require(!ValidateControlOptions(GridOpt, Error), "zero column span should be rejected");
		}

		// GUI-17: 2D transform parsing, interpolation, animation track & GUI-08 callbacks.
		{
			FTransform2D Parsed;
			Require(ParseTransform2D("translate(20px, -10px) rotate(90deg) scale(2, 0.5)", Parsed, Error) &&
			        std::abs(Parsed.TranslateX - 20.0) < 1e-6 && std::abs(Parsed.TranslateY + 10.0) < 1e-6 &&
			        std::abs(Parsed.RotateDegrees - 90.0) < 1e-6 &&
			        std::abs(Parsed.ScaleX - 2.0) < 1e-6 && std::abs(Parsed.ScaleY - 0.5) < 1e-6,
			    "ParseTransform2D failed: " + Error);
			Require(ParseTransform2D("rotate(3.14159265358979323846rad)", Parsed, Error) &&
			        std::abs(Parsed.RotateDegrees - 180.0) < 1e-4,
			    "ParseTransform2D rad conversion failed");
			Require(!ParseTransform2D("skewX(15deg)", Parsed, Error), "unsupported transform function should fail");

			FPropertyValue Mid;
			Require(InterpolateProperty(std::string("translate(0px, 0px) rotate(0deg) scale(1, 1)"),
			            std::string("translate(100px, 50px) rotate(90deg) scale(3, 2)"), 0.5, Mid, Error),
			    "Transform interpolation failed: " + Error);
			Require(ParseTransform2D(std::get<std::string>(Mid), Parsed, Error) &&
			        std::abs(Parsed.TranslateX - 50.0) < 1e-5 && std::abs(Parsed.TranslateY - 25.0) < 1e-5 &&
			        std::abs(Parsed.RotateDegrees - 45.0) < 1e-5 &&
			        std::abs(Parsed.ScaleX - 2.0) < 1e-5 && std::abs(Parsed.ScaleY - 1.5) < 1e-5,
			    "Transform midpoint values incorrect");

			auto AnimCtx = FContext::Create(std::make_unique<FBackend>(), {200, 200, 1}, Error);
			auto AnimRoot = FWidget::Create();
			Require(AnimCtx->SetRoot(AnimRoot, Error) && AnimCtx->Update(0.0, Error), Error);
			std::vector<EAnimationOutcome> Outcomes;
			FAnimationOptions Opts;
			Opts.Duration = 0.4;
			Opts.bHoldEnd = true;
			Opts.OnComplete = [&](const FAnimationEvent& Ev, std::string&)
			{
				Outcomes.push_back(Ev.Outcome);
				return true;
			};
			Require(AnimRoot->Animate(EProperty::Transform, std::string("translate(80px, 0px) scale(2, 2)"), Opts, Error), Error);
			Require(AnimCtx->Update(0.0, Error) && AnimCtx->Update(0.2, Error), Error);
			FPropertyValue Pres;
			Require(AnimRoot->GetPresentation(EProperty::Transform, Pres, Error) &&
			        ParseTransform2D(std::get<std::string>(Pres), Parsed, Error) &&
			        std::abs(Parsed.TranslateX - 40.0) < 1e-3 && std::abs(Parsed.ScaleX - 1.5) < 1e-3,
			    "Transform animation mid-sample mismatch");
			// Mid-flight reversal emits Replaced on first track, then Completed on second track.
			Require(AnimRoot->Animate(EProperty::Transform, std::string("translate(0px, 0px) scale(1, 1)"), Opts, Error), Error);
			Require(AnimCtx->Update(0.2, Error) && Outcomes.size() == 1 && Outcomes[0] == EAnimationOutcome::Replaced,
			    "Transform animation reversal did not emit Replaced");
			Require(AnimCtx->Update(0.45, Error) && AnimCtx->Update(0.65, Error) &&
			        Outcomes.size() == 2 && Outcomes[1] == EAnimationOutcome::Completed,
			    "Transform animation reversal did not emit Completed");
			Require(AnimCtx->Close(Error), Error);
		}

		// GUI-18: PinchGesture routing through FContext::ProcessEvent.
		{
			auto PinchCtx = FContext::Create(std::make_unique<FBackend>(), {200, 200, 1}, Error);
			auto PinchRoot = FWidget::Create();
			int PinchEvents = 0;
			double LastScale = 0.0;
			auto Sub = PinchRoot->Subscribe(Platform::EEventType::PinchGesture, false, [&](FEvent& Ev)
			{
				++PinchEvents;
				LastScale = Ev.Input.GestureScale;
				Ev.PreventDefault();
			}, Error);
			Require(Sub.IsConnected() && PinchCtx->SetRoot(PinchRoot, Error) && PinchCtx->Update(0.0, Error), Error);
			Platform::FEvent Pinch;
			Pinch.Type = Platform::EEventType::PinchGesture;
			Pinch.WindowId = 1;
			Pinch.bHasPosition = true;
			Pinch.X = 50;
			Pinch.Y = 50;
			Pinch.GesturePhase = Platform::EGesturePhase::Update;
			Pinch.GestureScale = 1.25;
			FEventResult PinchRes;
			Require(PinchCtx->ProcessEvent(Pinch, PinchRes, Error) && PinchEvents == 1 &&
			        std::abs(LastScale - 1.25) < 1e-6 && PinchRes.bDefaultPrevented,
			    "PinchGesture was not routed to hit target");
			Require(PinchCtx->Close(Error), Error);
		}

		// GUI-19: Declarative VSWCSS transitions (opacity & background-color, zero duration, reversal, explicit precedence, diagnostics).
		{
			FMarkupDiagnostic BadDiag;
			auto BadSheet = FStyleSheet::Compile({"bad-trans.vswcss", ".box {\n  transition: width 0.2s linear;\n}"}, BadDiag);
			Require(!BadSheet && BadDiag.Message.find("gui.invalid_transition_property") != std::string::npos &&
			        BadDiag.Location.Line == 2,
			    "Invalid VSWCSS transition property did not report line 2 diagnostic: " + BadDiag.Format());

			FMarkupDiagnostic GoodDiag;
			auto Sheet = FStyleSheet::Compile(
			    {"trans.vswcss",
			        ".box { opacity: 1; background-color: #204060FF; transition: opacity 0.4s linear, background-color 0.4s ease-out; }\n"
			        ".box.dim { opacity: 0.2; background-color: #802020FF; }\n"
			        ".box.instant { opacity: 0.9; transition: opacity 0s linear; }\n"},
			    GoodDiag);
			Require(Sheet != nullptr, "Valid VSWCSS transition sheet failed: " + GoodDiag.Format());

			auto TrCtx = FContext::Create(std::make_unique<FBackend>(), {200, 200, 1}, Error);
			auto TrRoot = FWidget::Create();
			const auto Scope = FWidget::AllocateNameScope();
			Require(TrRoot->SetClass("box", true, Error) &&
			        TrRoot->AttachStyleSheet(Scope, Sheet, Error) &&
			        TrCtx->SetRoot(TrRoot, Error), Error);
			std::vector<FAnimationEvent> TrEvents;
			Require(TrRoot->SetTransitionCallback([&](const FAnimationEvent& Ev, std::string&)
			{
				TrEvents.push_back(Ev);
				return true;
			}, Error), Error);

			// Initial mount must NOT trigger transitions.
			Require(TrCtx->Update(0.0, Error) && TrEvents.empty(), "Initial mount triggered unexpected transition");
			FPropertyValue PresOp, PresBg;
			Require(TrRoot->GetPresentation(EProperty::Opacity, PresOp, Error) &&
			        std::abs(std::get<double>(PresOp) - 1.0) < 1e-6, "Initial opacity mismatch");

			// Same-value recalculation must NOT trigger transitions.
			Require(TrRoot->Invalidate(Error) && TrCtx->Update(0.1, Error) && TrEvents.empty(),
			    "Same-value recalculation triggered unexpected transition");

			// Class toggle triggers opacity + background-color transitions.
			Require(TrRoot->SetClass("dim", true, Error) && TrCtx->Update(0.1, Error) && TrCtx->Update(0.3, Error), Error);
			Require(TrRoot->GetPresentation(EProperty::Opacity, PresOp, Error) &&
			        std::get<double>(PresOp) > 0.4 && std::get<double>(PresOp) < 0.8,
			    "Opacity transition did not interpolate at midpoint");
			Require(TrRoot->GetPresentation(EProperty::Background, PresBg, Error) &&
			        std::get<Graphics::FColor>(PresBg).R > 0.1f,
			    "Background transition did not interpolate at midpoint");

			// Rapid reversal emits Replaced and transitions back toward 1.0 from current presentation.
			Require(TrRoot->SetClass("dim", false, Error) && TrCtx->Update(0.3, Error), Error);
			Require(std::any_of(TrEvents.begin(), TrEvents.end(),
			        [](const FAnimationEvent& Ev) { return Ev.Property == EProperty::Opacity && Ev.Outcome == EAnimationOutcome::Replaced; }),
			    "Rapid transition reversal did not emit Replaced");
			Require(TrCtx->Update(0.55, Error) && TrCtx->Update(0.8, Error), Error);
			Require(std::any_of(TrEvents.begin(), TrEvents.end(),
			        [](const FAnimationEvent& Ev) { return Ev.Property == EProperty::Opacity && Ev.Outcome == EAnimationOutcome::Completed; }),
			    "Reversed transition did not emit Completed");

			// Zero-duration transition snaps immediately without keeping an active track.
			Require(TrRoot->SetClass("instant", true, Error) && TrCtx->Update(0.9, Error), Error);
			Require(TrRoot->GetPresentation(EProperty::Opacity, PresOp, Error) &&
			        std::abs(std::get<double>(PresOp) - 0.9) < 1e-6,
			    "Zero-duration transition did not snap immediately");

			// Explicit script Animate takes precedence over VSWCSS transition.
			FAnimationOptions ExplicitOpts;
			ExplicitOpts.Duration = 0.5;
			ExplicitOpts.bHoldEnd = true;
			Require(TrRoot->SetClass("instant", false, Error) && TrCtx->Update(1.0, Error) &&
			        TrRoot->Animate(EProperty::Opacity, 0.1, ExplicitOpts, Error) &&
			        TrCtx->Update(1.0, Error) && TrRoot->SetClass("dim", true, Error) &&
			        TrCtx->Update(1.25, Error), Error);
			Require(TrRoot->GetPresentation(EProperty::Opacity, PresOp, Error) &&
			        std::get<double>(PresOp) < 0.65,
			    "Style recalculation overrode active explicit script animation");
			Require(TrCtx->Close(Error), Error);
		}
		std::cout << "GUI contracts passed\n";
		return 0;
	}
	catch (const std::exception& Exception)
	{
		std::cerr << Exception.what() << '\n';
		return 1;
	}
}
