// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiContext.h"
#include "VeroScriptGuiSelection.h"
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

	class FBackend final : public VeroScript::Gui::IBackendContext
	{
	public:
		//~ Begin VeroScript::Gui::IBackendContext Interface
		VeroScript::Gui::FCapabilities GetCapabilities() const noexcept override
		{
			return Capabilities;
		}
		bool Synchronize(const VeroScript::Gui::FViewport&, const std::vector<VeroScript::Gui::FBackendNode>& Value,
		    std::string&) override
		{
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
		bool Render(bool& bPresented, std::string&) override
		{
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
		std::cout << "GUI contracts passed\n";
		return 0;
	}
	catch (const std::exception& Exception)
	{
		std::cerr << Exception.what() << '\n';
		return 1;
	}
}
