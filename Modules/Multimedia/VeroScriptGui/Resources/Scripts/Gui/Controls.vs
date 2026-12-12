// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "Widget.vs";
import "delegate.vs";

namespace VS::Gui
{
	namespace Internal
	{
		double ControlFraction(double value, double low, double high)
		{
			if (high <= low || value <= low)
			{
				return 0;
			}
			if (value >= high)
			{
				return 1;
			}
			return (value - low) / (high - low);
		}
	}

	@ GuiWidget(Mark = "text") export class Text : public VS::Gui::Widget
	{
	public:
		Text()
		{
		}
	};

	@ GuiWidget(Mark = "image") export class Image : public VS::Gui::Widget
	{
	public:
		Image()
		{
		}
	};

	namespace Internal
	{
		double GestureSqrt(double v)
		{
			if (v <= 0.0) return 0.0;
			double x = v;
			for (int i = 0; i < 20; i++)
			{
				x = 0.5 * (x + v / x);
			}
			return x;
		}
		double GestureAtanUnit(double z)
		{
			// Exact minimax / continued-fraction style rational approximation for |z| <= 1
			double z2 = z * z;
			double term = z;
			double sum = z;
			double sign = -1.0;
			for (int k = 1; k <= 12; k++)
			{
				term = term * z2;
				sum += sign * term / cast<double>(2 * k + 1);
				sign = -sign;
			}
			return sum;
		}
		double GestureAtan2Degrees(double y, double x)
		{
			double pi = 3.14159265358979323846;
			double rad = 0.0;
			if (x == 0.0 && y == 0.0) return 0.0;
			double ax = x < 0.0 ? -x : x;
			double ay = y < 0.0 ? -y : y;
			if (ax >= ay)
			{
				rad = VS::Gui::Internal::GestureAtanUnit(y / x);
				if (x < 0.0) rad += (y >= 0.0 ? pi : -pi);
			}
			else
			{
				rad = (y >= 0.0 ? pi * 0.5 : -pi * 0.5) - VS::Gui::Internal::GestureAtanUnit(x / y);
			}
			return rad * (180.0 / pi);
		}
	}

	@ GuiWidget(Mark = "image-preview") export class ImagePreview : public VS::Gui::Image
	{
	public:
		ImagePreview()
		{
			SetClipContent(true);
			Subscribe("PointerDown", [](Widget sender, Event input) -> void
			{
				ImagePreview view = cast<ImagePreview>(sender);
				if (!view.GetGestureEnabled() || input.PointerKind != 1 || input.DefaultPrevented) return;
				int64 pid = input.PointerId;
				if (!view.touchX.has(pid))
				{
					view.touchIds.push(pid);
				}
				view.touchX[pid] = input.X;
				view.touchY[pid] = input.Y;
				if (len(view.touchIds) >= 2 && !view.gestureActive)
				{
					view.VsguiBeginTwoFingerGesture(input);
					input.PreventDefault();
					input.StopPropagation();
				}
			});
			Subscribe("PointerMove", [](Widget sender, Event input) -> void
			{
				ImagePreview view = cast<ImagePreview>(sender);
				if (!view.GetGestureEnabled() || input.PointerKind != 1) return;
				int64 pid = input.PointerId;
				if (!view.touchX.has(pid)) return;
				view.touchX[pid] = input.X;
				view.touchY[pid] = input.Y;
				if (view.gestureActive && len(view.touchIds) >= 2)
				{
					view.VsguiUpdateTwoFingerGesture();
					input.PreventDefault();
					input.StopPropagation();
				}
			});
			Subscribe("PointerUp", [](Widget sender, Event input) -> void
			{
				ImagePreview view = cast<ImagePreview>(sender);
				if (input.PointerKind != 1) return;
				view.VsguiRemoveTouchPointer(input.PointerId, input);
			});
			Subscribe("PointerCancelled", [](Widget sender, Event input) -> void
			{
				ImagePreview view = cast<ImagePreview>(sender);
				if (input.PointerKind != 1) return;
				view.VsguiCancelAllTouches(input);
			});
			Subscribe("FocusLost", [](Widget sender, Event input) -> void
			{
				ImagePreview view = cast<ImagePreview>(sender);
				view.VsguiResetGestureSession();
			});
			Subscribe("PinchGesture", [](Widget sender, Event input) -> void
			{
				ImagePreview view = cast<ImagePreview>(sender);
				if (!view.GetGestureEnabled() || input.DefaultPrevented) return;
				int phase = input.GesturePhase;
				if (phase == 1)
				{
					view.trackpadActive = true;
					view.trackpadStartScale = view.GetZoomScale();
					view.trackpadStartPanX = view.GetPanX();
					view.trackpadStartPanY = view.GetPanY();
					view.VsguiApplyPinchScale(view.trackpadStartScale * input.GestureScale, input.HasPosition, input.X, input.Y);
				}
				else if (phase == 2)
				{
					if (!view.trackpadActive)
					{
						view.trackpadActive = true;
						view.trackpadStartScale = view.GetZoomScale();
						view.trackpadStartPanX = view.GetPanX();
						view.trackpadStartPanY = view.GetPanY();
					}
					view.VsguiApplyPinchScale(view.GetZoomScale() * input.GestureScale, input.HasPosition, input.X, input.Y);
				}
				else if (phase == 3)
				{
					view.trackpadActive = false;
				}
				else if (phase == 4)
				{
					if (view.trackpadActive)
					{
						view.trackpadActive = false;
						view.VsguiCommitGestureTransform(view.trackpadStartScale, view.GetRotationDegrees(), view.trackpadStartPanX, view.trackpadStartPanY);
					}
				}
				input.PreventDefault();
				input.StopPropagation();
			});
		}
		@ GuiMethod void ResetTransform()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			VsguiResetGestureSession();
			VsguiCommitGestureTransform(1.0, 0.0, 0.0, 0.0);
		}
		@ GuiMethod bool IsGestureActive() const
		{
			return gestureActive || trackpadActive;
		}
		@ GuiMethod int64 GetActiveTouchCount() const
		{
			return len(touchIds);
		}
	protected:
		void OnUnmounted() override
		{
			VsguiResetGestureSession();
		}
	private:
		void VsguiBeginTwoFingerGesture(Event input)
		{
			int64 id0 = touchIds[0];
			int64 id1 = touchIds[1];
			double x0 = touchX[id0];
			double y0 = touchY[id0];
			double x1 = touchX[id1];
			double y1 = touchY[id1];
			double dx = x1 - x0;
			double dy = y1 - y0;
			double dist = VS::Gui::Internal::GestureSqrt(dx * dx + dy * dy);
			gestureActive = true;
			startDist = dist < 4.0 ? 4.0 : dist;
			lastAngle = VS::Gui::Internal::GestureAtan2Degrees(dy, dx);
			startMidX = (x0 + x1) * 0.5;
			startMidY = (y0 + y1) * 0.5;
			startScale = GetZoomScale();
			startRotation = GetRotationDegrees();
			accumRotation = startRotation;
			startPanX = GetPanX();
			startPanY = GetPanY();
			if (IsMounted())
			{
				this.__GetNativeHandle().GetContext().CapturePointer(input, this.__GetNativeHandle());
			}
		}
		void VsguiUpdateTwoFingerGesture()
		{
			int64 id0 = touchIds[0];
			int64 id1 = touchIds[1];
			double x0 = touchX[id0];
			double y0 = touchY[id0];
			double x1 = touchX[id1];
			double y1 = touchY[id1];
			double dx = x1 - x0;
			double dy = y1 - y0;
			double dist = VS::Gui::Internal::GestureSqrt(dx * dx + dy * dy);
			double midX = (x0 + x1) * 0.5;
			double midY = (y0 + y1) * 0.5;
			double nextScale = GetZoomScale();
			double nextRot = accumRotation;
			if (dist >= 4.0 && startDist >= 4.0)
			{
				double rawScale = startScale * (dist / startDist);
				nextScale = min(GetMaxScale(), max(GetMinScale(), rawScale));
				double curAngle = VS::Gui::Internal::GestureAtan2Degrees(dy, dx);
				double deltaAngle = curAngle - lastAngle;
				while (deltaAngle > 180.0) deltaAngle -= 360.0;
				while (deltaAngle < -180.0) deltaAngle += 360.0;
				accumRotation += deltaAngle;
				lastAngle = curAngle;
				nextRot = accumRotation;
			}
			double ratio = startScale > 0.0 ? (nextScale / startScale) : 1.0;
			double bx = this.__GetNativeHandle().HasLayout() ? this.__GetNativeHandle().GetLayoutValue(0) : 0.0;
			double by = this.__GetNativeHandle().HasLayout() ? this.__GetNativeHandle().GetLayoutValue(1) : 0.0;
			double bw = this.__GetNativeHandle().HasLayout() ? this.__GetNativeHandle().GetLayoutValue(2) : 0.0;
			double bh = this.__GetNativeHandle().HasLayout() ? this.__GetNativeHandle().GetLayoutValue(3) : 0.0;
			double cx = bx + bw * 0.5;
			double cy = by + bh * 0.5;
			double nextPanX = startPanX + (midX - startMidX) + (startMidX - cx - startPanX) * (1.0 - ratio);
			double nextPanY = startPanY + (midY - startMidY) + (startMidY - cy - startPanY) * (1.0 - ratio);
			VsguiCommitGestureTransform(nextScale, nextRot, nextPanX, nextPanY);
		}
		void VsguiApplyPinchScale(double targetScale, bool hasPos, double anchorX, double anchorY)
		{
			double clamped = min(GetMaxScale(), max(GetMinScale(), targetScale));
			double curScale = GetZoomScale();
			double ratio = curScale > 0.0 ? (clamped / curScale) : 1.0;
			double nextPanX = GetPanX();
			double nextPanY = GetPanY();
			if (hasPos && this.__GetNativeHandle().HasLayout())
			{
				double cx = this.__GetNativeHandle().GetLayoutValue(0) + this.__GetNativeHandle().GetLayoutValue(2) * 0.5;
				double cy = this.__GetNativeHandle().GetLayoutValue(1) + this.__GetNativeHandle().GetLayoutValue(3) * 0.5;
				nextPanX = nextPanX + (anchorX - cx - nextPanX) * (1.0 - ratio);
				nextPanY = nextPanY + (anchorY - cy - nextPanY) * (1.0 - ratio);
			}
			VsguiCommitGestureTransform(clamped, GetRotationDegrees(), nextPanX, nextPanY);
		}
		void VsguiCommitGestureTransform(double scale, double rot, double panX, double panY)
		{
			if (!IsZoomScaleBound()) SetZoomScale(scale);
			if (!IsRotationDegreesBound()) SetRotationDegrees(rot);
			if (!IsPanXBound()) SetPanX(panX);
			if (!IsPanYBound()) SetPanY(panY);
			string t = "translate(" + to_string(panX) + "px, " + to_string(panY) + "px) rotate(" + to_string(rot) + "deg) scale(" + to_string(scale) + ", " + to_string(scale) + ")";
			SetTransform(t);
			GestureChanged.broadcast(this, scale, rot);
		}
		void VsguiRemoveTouchPointer(int64 pid, Event input)
		{
			bool wasActive = gestureActive;
			for (int64 i = 0; i < len(touchIds); i++)
			{
				if (touchIds[i] == pid)
				{
					touchIds.remove_at(i);
					break;
				}
			}
			if (touchX.has(pid)) touchX.remove(pid);
			if (touchY.has(pid)) touchY.remove(pid);
			if (wasActive && len(touchIds) < 2)
			{
				gestureActive = false;
				if (IsMounted())
				{
					this.__GetNativeHandle().GetContext().ReleasePointer(input);
				}
			}
		}
		void VsguiCancelAllTouches(Event input)
		{
			bool wasActive = gestureActive;
			VsguiResetGestureSession();
			if (wasActive && IsMounted())
			{
				this.__GetNativeHandle().GetContext().ReleasePointer(input);
			}
		}
		void VsguiResetGestureSession()
		{
			gestureActive = false;
			trackpadActive = false;
			touchIds = array<int64>();
			touchX = map<int64, double>();
			touchY = map<int64, double>();
		}
		@ GuiProperty(Mark = "gesture-enabled") std::attribute<bool> GestureEnabled = std::attribute<bool>(true);
		@ GuiProperty(Mark = "min-scale") std::attribute<double> MinScale = std::attribute<double>(0.25);
		@ GuiProperty(Mark = "max-scale") std::attribute<double> MaxScale = std::attribute<double>(8.0);
		@ GuiProperty(Mark = "zoom-scale") std::attribute<double> ZoomScale = std::attribute<double>(1.0);
		@ GuiProperty(Mark = "rotation-degrees") std::attribute<double> RotationDegrees = std::attribute<double>(0.0);
		@ GuiProperty(Mark = "pan-x") std::attribute<double> PanX = std::attribute<double>(0.0);
		@ GuiProperty(Mark = "pan-y") std::attribute<double> PanY = std::attribute<double>(0.0);
		@ GuiEvent(Mark = "gesture-changed") std::multicast_delegate<VS::Gui::ImagePreview, double, double> GestureChanged = std::multicast_delegate<VS::Gui::ImagePreview, double, double>();
		array<int64> touchIds;
		map<int64, double> touchX;
		map<int64, double> touchY;
		bool gestureActive = false;
		bool trackpadActive = false;
		double startDist = 1.0;
		double lastAngle = 0.0;
		double startMidX = 0.0;
		double startMidY = 0.0;
		double startScale = 1.0;
		double startRotation = 0.0;
		double accumRotation = 0.0;
		double startPanX = 0.0;
		double startPanY = 0.0;
		double trackpadStartScale = 1.0;
		double trackpadStartPanX = 0.0;
		double trackpadStartPanY = 0.0;
	};

	@ GuiWidget(Mark = "border") export class Border : public VS::Gui::Widget
	{
	public:
		Border()
		{
			this.__GetNativeHandle().InitializeLayout(3);
		}
	};

	@ GuiWidget(Mark = "stack") export class Stack : public VS::Gui::Widget
	{
	public:
		Stack()
		{
		}
	};

	@ GuiWidget(Mark = "overlay") export class Overlay : public VS::Gui::Widget
	{
	public:
		Overlay()
		{
			this.__GetNativeHandle().InitializeLayout(0);
		}
	};

	@ GuiWidget(Mark = "spacer") export class Spacer : public VS::Gui::Widget
	{
	public:
		Spacer()
		{
			this.__GetNativeHandle().InitializeLayout(1);
		}
	};

	@ GuiWidget(Mark = "separator") export class Separator : public VS::Gui::Widget
	{
	public:
		Separator()
		{
			this.__GetNativeHandle().InitializeLayout(2);
		}
	};

	@ GuiWidget(Mark = "button") export class Button : public VS::Gui::Widget
	{
	public:
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 0)
			{
				Clicked.broadcast(this);
			}
		}

		Button()
		{
			this.__GetNativeHandle().InitializeControl(1);
			VsguiRegisterControlAction();
		}
		@ GuiMethod void Click()
		{
			this.__GetNativeHandle().Activate();
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}

	private:
		@ GuiEvent(Mark = "clicked") std::multicast_delegate<VS::Gui::Button> Clicked = std::multicast_delegate<VS::Gui::Button>();
	};

	@ GuiWidget(Mark = "check-box") export class CheckBox : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			bool ind = GetIndeterminate();
			this.__GetNativeHandle().ConfigureControl(GetChecked(), 0, 0, 1, 0, false, false, "", "", 0, 0, 0);
			this.__GetNativeHandle().SetControlTriState(GetThreeState(), ind);
			SetClass("gui-indeterminate", ind);
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 1)
			{
				bool nextIndeterminate = number > 0.5;
				bool prevIndeterminate = GetIndeterminate();
				if (!IsCheckedBound())
				{
					SetChecked(checkedValue);
				}
				if (!IsIndeterminateBound())
				{
					SetIndeterminate(nextIndeterminate);
				}
				SetClass("gui-indeterminate", nextIndeterminate);
				CheckedChanged.broadcast(this, checkedValue);
				if (prevIndeterminate != nextIndeterminate && !IsDisposed())
				{
					IndeterminateChanged.broadcast(this, nextIndeterminate);
				}
			}
		}
		//~ End VS::Gui::Widget Interface

		CheckBox()
		{
			this.__GetNativeHandle().InitializeControl(2);
			VsguiRegisterControlAction();
		}
		@ GuiMethod void Toggle()
		{
			this.__GetNativeHandle().Activate();
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}
		@ GuiMethod string GetCheckState() const
		{
			if (this.__GetNativeHandle().GetControlIndeterminate() || GetIndeterminate())
			{
				return "indeterminate";
			}
			return GetChecked() ? "checked" : "unchecked";
		}
		@ GuiMethod void SetCheckState(string state)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (state == "indeterminate" || state == "Indeterminate")
			{
				SetChecked(false);
				SetIndeterminate(true);
			}
			else if (state == "checked" || state == "Checked")
			{
				SetIndeterminate(false);
				SetChecked(true);
			}
			else if (state == "unchecked" || state == "Unchecked")
			{
				SetIndeterminate(false);
				SetChecked(false);
			}
			else
			{
				throw "Invalid check state: " + state;
			}
		}

	private:
		@ GuiProperty(Mark = "checked") std::attribute<bool> Checked = std::attribute<bool>(false);
		@ GuiProperty(Mark = "indeterminate") std::attribute<bool> Indeterminate = std::attribute<bool>(false);
		@ GuiProperty(Mark = "three-state") std::attribute<bool> ThreeState = std::attribute<bool>(false);
		@ GuiEvent(Mark = "checked-changed") std::multicast_delegate<VS::Gui::CheckBox, bool> CheckedChanged = std::multicast_delegate<VS::Gui::CheckBox, bool>();
		@ GuiEvent(Mark = "indeterminate-changed") std::multicast_delegate<VS::Gui::CheckBox, bool> IndeterminateChanged = std::multicast_delegate<VS::Gui::CheckBox, bool>();
	};

	@ GuiWidget(Mark = "toggle-switch") export class ToggleSwitch : public VS::Gui::CheckBox
	{
	public:
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureControl(GetChecked(), 0, 0, 1, 0, false, false, "", "", 0, 0, 0);
			VsguiCommitControlConfiguration();
		}
		ToggleSwitch()
		{
			this.__GetNativeHandle().InitializeControl(3);
			VsguiRegisterControlAction();
		}
	};

	@ GuiWidget(Mark = "progress-bar") export class ProgressBar : public VS::Gui::Widget
	{
	public:
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			bool snapshot = VsguiCanUseControlSnapshot();
			bool ind = GetIndeterminate();
			double actual = this.__GetNativeHandle().ConfigureControlAndGetValue(false, snapshot ? VsguiPropertyValueReadValue : GetValue(), snapshot ? VsguiPropertyMinimumReadValue : GetMinimum(), snapshot ? VsguiPropertyMaximumReadValue : GetMaximum(), snapshot ? VsguiPropertyStepReadValue : GetStep(), snapshot ? VsguiPropertyVerticalReadValue : GetVertical(), false, "", "", 0, 0, snapshot ? VsguiPropertyPageSizeReadValue : GetPageSize());
			this.__GetNativeHandle().SetControlTriState(false, ind);
			SetClass("gui-indeterminate", ind);
			if (!IsValueBound() && GetValue() != actual)
			{
				SetValue(actual);
			}
			VsguiCommitControlConfiguration();
		}

		ProgressBar()
		{
			this.__GetNativeHandle().InitializeControl(4);
			VsguiRegisterControlAction();
		}
		@ GuiMethod double GetActualValue() const
		{
			return this.__GetNativeHandle().GetControlValue();
		}
		@ GuiMethod double GetNormalizedValue() const
		{
			return VS::Gui::Internal::ControlFraction(GetActualValue(), GetMinimum(), GetMaximum());
		}

	private:
		@ GuiProperty(Mark = "value") std::attribute<double> Value = std::attribute<double>(0);
		@ GuiProperty(Mark = "minimum") std::attribute<double> Minimum = std::attribute<double>(0);
		@ GuiProperty(Mark = "maximum") std::attribute<double> Maximum = std::attribute<double>(1);
		@ GuiProperty(Mark = "step") std::attribute<double> Step = std::attribute<double>(0);
		@ GuiProperty(Mark = "page-size") std::attribute<double> PageSize = std::attribute<double>(0.1);
		@ GuiProperty(Style, Mark = "vertical") std::attribute<bool> Vertical = std::attribute<bool>(false);
		@ GuiProperty(Mark = "indeterminate") std::attribute<bool> Indeterminate = std::attribute<bool>(false);
	};

	@ GuiWidget(Mark = "slider") export class Slider : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			bool snapshot = VsguiCanUseControlSnapshot();
			double actual = this.__GetNativeHandle().ConfigureControlAndGetValue(false, snapshot ? VsguiPropertyValueReadValue : GetValue(), snapshot ? VsguiPropertyMinimumReadValue : GetMinimum(), snapshot ? VsguiPropertyMaximumReadValue : GetMaximum(), snapshot ? VsguiPropertyStepReadValue : GetStep(), snapshot ? VsguiPropertyVerticalReadValue : GetVertical(), false, "", "", 0, 0, snapshot ? VsguiPropertyPageSizeReadValue : GetPageSize());
			if (!IsValueBound() && GetValue() != actual)
			{
				SetValue(actual);
			}
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 2)
			{
				if (!IsValueBound())
				{
					SetValue(number);
				}
				ValueChanged.broadcast(this, number);
			}
		}
		//~ End VS::Gui::Widget Interface

		Slider()
		{
			this.__GetNativeHandle().InitializeControl(5);
			VsguiRegisterControlAction();
		}
		@ GuiMethod double GetActualValue() const
		{
			return this.__GetNativeHandle().GetControlValue();
		}
		@ GuiMethod double GetNormalizedValue() const
		{
			return VS::Gui::Internal::ControlFraction(GetActualValue(), GetMinimum(), GetMaximum());
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}

	private:
		@ GuiProperty(Mark = "value") std::attribute<double> Value = std::attribute<double>(0);
		@ GuiProperty(Mark = "minimum") std::attribute<double> Minimum = std::attribute<double>(0);
		@ GuiProperty(Mark = "maximum") std::attribute<double> Maximum = std::attribute<double>(1);
		@ GuiProperty(Mark = "step") std::attribute<double> Step = std::attribute<double>(0.01);
		@ GuiProperty(Mark = "page-size") std::attribute<double> PageSize = std::attribute<double>(0.1);
		@ GuiProperty(Style, Mark = "vertical") std::attribute<bool> Vertical = std::attribute<bool>(false);
		@ GuiEvent(Mark = "value-changed") std::multicast_delegate<VS::Gui::Slider, double> ValueChanged = std::multicast_delegate<VS::Gui::Slider, double>();
	};

	@ GuiWidget(Mark = "scroll-bar") export class ScrollBar : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			bool snapshot = VsguiCanUseControlSnapshot();
			double actual = this.__GetNativeHandle().ConfigureControlAndGetValue(false, snapshot ? VsguiPropertyValueReadValue : GetValue(), snapshot ? VsguiPropertyMinimumReadValue : GetMinimum(), snapshot ? VsguiPropertyMaximumReadValue : GetMaximum(), snapshot ? VsguiPropertyStepReadValue : GetStep(), snapshot ? VsguiPropertyVerticalReadValue : GetVertical(), false, "", "", 0, 0, snapshot ? VsguiPropertyPageSizeReadValue : GetPageSize());
			if (!IsValueBound() && GetValue() != actual)
			{
				SetValue(actual);
			}
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 2)
			{
				if (!IsValueBound())
				{
					SetValue(number);
				}
				ValueChanged.broadcast(this, number);
			}
		}
		//~ End VS::Gui::Widget Interface

		ScrollBar()
		{
			this.__GetNativeHandle().InitializeControl(6);
			VsguiRegisterControlAction();
		}
		@ GuiMethod double GetActualValue() const
		{
			return this.__GetNativeHandle().GetControlValue();
		}
		@ GuiMethod double GetNormalizedValue() const
		{
			return VS::Gui::Internal::ControlFraction(GetActualValue(), GetMinimum(), GetMaximum());
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}

	private:
		@ GuiProperty(Mark = "value") std::attribute<double> Value = std::attribute<double>(0);
		@ GuiProperty(Mark = "minimum") std::attribute<double> Minimum = std::attribute<double>(0);
		@ GuiProperty(Mark = "maximum") std::attribute<double> Maximum = std::attribute<double>(1);
		@ GuiProperty(Mark = "step") std::attribute<double> Step = std::attribute<double>(0.01);
		@ GuiProperty(Mark = "page-size") std::attribute<double> PageSize = std::attribute<double>(0.1);
		@ GuiProperty(Style, Mark = "vertical") std::attribute<bool> Vertical = std::attribute<bool>(false);
		@ GuiEvent(Mark = "value-changed") std::multicast_delegate<VS::Gui::ScrollBar, double> ValueChanged = std::multicast_delegate<VS::Gui::ScrollBar, double>();
	};

	@ GuiWidget(Mark = "scroll-view") export class ScrollView : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			VsguiSynchronizeScrolling();
		}
	protected:
		void VsguiSynchronizeScrolling()
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureControl(false, 0, 0, 1, 0, false, false, "", "", GetScrollX(), GetScrollY(), 0);
			VsguiCommitControlConfiguration();
		}
	public:
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 5)
			{
				if (!IsScrollXBound())
				{
					SetScrollX(x);
				}
				if (!IsScrollYBound())
				{
					SetScrollY(y);
				}
				Scrolled.broadcast(this, x, y);
			}
		}
		//~ End VS::Gui::Widget Interface

		ScrollView()
		{
			this.__GetNativeHandle().InitializeControl(7);
			VsguiRegisterControlAction();
		}
		@ GuiMethod void ScrollTo(double x, double y)
		{
			SetScrollX(x);
			SetScrollY(y);
		}
		@ GuiMethod double GetActualScrollX() const
		{
			return this.__GetNativeHandle().GetScrollGeometry(0);
		}
		@ GuiMethod double GetActualScrollY() const
		{
			return this.__GetNativeHandle().GetScrollGeometry(1);
		}
		@ GuiMethod double GetScrollWidth() const
		{
			return this.__GetNativeHandle().GetScrollGeometry(2);
		}
		@ GuiMethod double GetScrollHeight() const
		{
			return this.__GetNativeHandle().GetScrollGeometry(3);
		}

	private:
		@ GuiProperty(Mark = "scroll-x") std::attribute<double> ScrollX = std::attribute<double>(0);
		@ GuiProperty(Mark = "scroll-y") std::attribute<double> ScrollY = std::attribute<double>(0);
		@ GuiEvent(Mark = "scrolled") std::multicast_delegate<VS::Gui::ScrollView, double, double> Scrolled = std::multicast_delegate<VS::Gui::ScrollView, double, double>();
	};

	@ GuiWidget(Mark = "text-box") export class TextBox : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureControl(false, 0, 0, 1, 0, false, GetReadOnly(), GetValue(), GetPlaceholder(), 0, 0, 0);
			string actual = this.__GetNativeHandle().GetControlText();
			if (!IsValueBound() && GetValue() != actual)
			{
				SetValue(actual);
			}
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 3)
			{
				if (!IsValueBound())
				{
					SetValue(text);
				}
				TextChanged.broadcast(this, text);
			}
			else if (action == 4)
			{
				Submitted.broadcast(this, text);
			}
		}
		//~ End VS::Gui::Widget Interface

		TextBox()
		{
			this.__GetNativeHandle().InitializeControl(8);
			VsguiRegisterControlAction();
		}
		@ GuiMethod string GetActualValue() const
		{
			return this.__GetNativeHandle().GetControlText();
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}
		@ GuiMethod void Select(int64 start, int64 end)
		{
			this.__GetNativeHandle().SetTextSelection(start, end);
		}

	private:
		@ GuiProperty(Mark = "value") std::attribute<string> Value = std::attribute<string>("");
		@ GuiProperty(Mark = "read-only") std::attribute<bool> ReadOnly = std::attribute<bool>(false);
		@ GuiProperty(Mark = "placeholder") std::attribute<string> Placeholder = std::attribute<string>("");
		@ GuiEvent(Mark = "text-changed") std::multicast_delegate<VS::Gui::TextBox, string> TextChanged = std::multicast_delegate<VS::Gui::TextBox, string>();
		@ GuiEvent(Mark = "submitted") std::multicast_delegate<VS::Gui::TextBox, string> Submitted = std::multicast_delegate<VS::Gui::TextBox, string>();
	};

	@ GuiWidget(Mark = "text-area") export class TextArea : public VS::Gui::TextBox
	{
	public:
		TextArea()
		{
			this.__GetNativeHandle().InitializeControl(9);
			VsguiRegisterControlAction();
		}
	};

	@ GuiWidget(Mark = "grid") export class Grid : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureLayout(GetColumns(), 6);
			this.__GetNativeHandle().ConfigureGridTracks(GetColumnTracks(), GetRowTracks(), GetBreakpoints());
			VsguiCommitControlConfiguration();
		}
		//~ End VS::Gui::Widget Interface
		Grid()
		{
			this.__GetNativeHandle().InitializeControl(10);
			VsguiRegisterControlAction();
		}
	private:
		@ GuiProperty(Style, Mark = "columns") std::attribute<int64> Columns = std::attribute<int64>(2);
		@ GuiProperty(Style, Mark = "column-tracks") std::attribute<string> ColumnTracks = std::attribute<string>("");
		@ GuiProperty(Style, Mark = "row-tracks") std::attribute<string> RowTracks = std::attribute<string>("");
		@ GuiProperty(Style, Mark = "breakpoints") std::attribute<string> Breakpoints = std::attribute<string>("");
	};

	@ GuiWidget(Mark = "wrap") export class Wrap : public VS::Gui::Widget
	{
	public:
		Wrap()
		{
			this.__GetNativeHandle().InitializeControl(11);
			VsguiRegisterControlAction();
		}
	};

	@ GuiWidget(Mark = "splitter") export class Splitter : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureControl(false, GetValue(), GetMinimum(), GetMaximum(), GetStep(), GetVertical(), GetReadOnly(), "", "", 0, 0, 0);
			this.__GetNativeHandle().ConfigureLayout(2, GetDividerSize());
			double actual = GetActualValue();
			if (!IsValueBound() && GetValue() != actual)
			{
				SetValue(actual);
			}
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 2)
			{
				if (!IsValueBound())
				{
					SetValue(number);
				}
				ValueChanged.broadcast(this, number);
			}
		}
		//~ End VS::Gui::Widget Interface
		Splitter()
		{
			this.__GetNativeHandle().InitializeControl(12);
			VsguiRegisterControlAction();
		}
		@ GuiMethod double GetActualValue() const
		{
			return this.__GetNativeHandle().GetControlValue();
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}
	private:
		@ GuiProperty(Mark = "value") std::attribute<double> Value = std::attribute<double>(0.5);
		@ GuiProperty(Mark = "minimum") std::attribute<double> Minimum = std::attribute<double>(0);
		@ GuiProperty(Mark = "maximum") std::attribute<double> Maximum = std::attribute<double>(1);
		@ GuiProperty(Mark = "step") std::attribute<double> Step = std::attribute<double>(0.01);
		@ GuiProperty(Mark = "read-only") std::attribute<bool> ReadOnly = std::attribute<bool>(false);
		@ GuiProperty(Style, Mark = "vertical") std::attribute<bool> Vertical = std::attribute<bool>(false);
		@ GuiProperty(Style, Mark = "divider-size") std::attribute<double> DividerSize = std::attribute<double>(6);
		@ GuiEvent(Mark = "value-changed") std::multicast_delegate<VS::Gui::Splitter, double> ValueChanged = std::multicast_delegate<VS::Gui::Splitter, double>();
	};

	@ GuiWidget(Mark = "radio-group") export class RadioGroup : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureControl(false, 0, 0, 1, 0, false, false, GetSelectedKey(), "", 0, 0, 0);
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 6)
			{
				if (!IsSelectedKeyBound())
				{
					SetSelectedKey(text);
				}
				SelectionChanged.broadcast(this, text);
			}
		}
		//~ End VS::Gui::Widget Interface
		RadioGroup()
		{
			this.__GetNativeHandle().InitializeControl(14);
			VsguiRegisterControlAction();
		}
	private:
		@ GuiProperty(Mark = "selected-key") std::attribute<string> SelectedKey = std::attribute<string>("");
		@ GuiEvent(Mark = "selection-changed") std::multicast_delegate<VS::Gui::RadioGroup, string> SelectionChanged = std::multicast_delegate<VS::Gui::RadioGroup, string>();
	};

	@ GuiWidget(Mark = "radio-button") export class RadioButton : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureChoice(GetKey());
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 1 && checkedValue)
			{
				Selected.broadcast(this);
			}
		}
		//~ End VS::Gui::Widget Interface
		RadioButton()
		{
			this.__GetNativeHandle().InitializeControl(13);
			VsguiRegisterControlAction();
		}
		@ GuiMethod bool IsChecked() const
		{
			return this.__GetNativeHandle().GetControlChecked();
		}
		@ GuiMethod void Select()
		{
			this.__GetNativeHandle().Activate();
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}
	private:
		@ GuiProperty(Mark = "key") std::attribute<string> Key = std::attribute<string>("");
		@ GuiEvent(Mark = "selected") std::multicast_delegate<VS::Gui::RadioButton> Selected = std::multicast_delegate<VS::Gui::RadioButton>();
	};

	@ GuiWidget(Mark = "number-box") export class NumberBox : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			this.__GetNativeHandle().ConfigureControl(false, GetValue(), GetMinimum(), GetMaximum(), GetStep(), false, GetReadOnly(), "", GetPlaceholder(), 0, 0, 0);
			double actual = GetActualValue();
			if (!IsValueBound() && GetValue() != actual)
			{
				SetValue(actual);
			}
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 2)
			{
				if (!IsValueBound())
				{
					SetValue(number);
				}
				ValueChanged.broadcast(this, number);
			}
			else if (action == 4)
			{
				Submitted.broadcast(this, number);
			}
		}
		//~ End VS::Gui::Widget Interface
		NumberBox()
		{
			this.__GetNativeHandle().InitializeControl(15);
			VsguiRegisterControlAction();
		}
		@ GuiMethod double GetActualValue() const
		{
			return this.__GetNativeHandle().GetControlValue();
		}
		@ GuiMethod void Focus()
		{
			this.__GetNativeHandle().FocusControl();
		}
		@ GuiMethod void Select(int64 start, int64 end)
		{
			this.__GetNativeHandle().SetTextSelection(start, end);
		}
	private:
		@ GuiProperty(Mark = "value") std::attribute<double> Value = std::attribute<double>(0);
		@ GuiProperty(Mark = "minimum") std::attribute<double> Minimum = std::attribute<double>(0);
		@ GuiProperty(Mark = "maximum") std::attribute<double> Maximum = std::attribute<double>(100);
		@ GuiProperty(Mark = "step") std::attribute<double> Step = std::attribute<double>(1);
		@ GuiProperty(Mark = "read-only") std::attribute<bool> ReadOnly = std::attribute<bool>(false);
		@ GuiProperty(Mark = "placeholder") std::attribute<string> Placeholder = std::attribute<string>("");
		@ GuiEvent(Mark = "value-changed") std::multicast_delegate<VS::Gui::NumberBox, double> ValueChanged = std::multicast_delegate<VS::Gui::NumberBox, double>();
		@ GuiEvent(Mark = "submitted") std::multicast_delegate<VS::Gui::NumberBox, double> Submitted = std::multicast_delegate<VS::Gui::NumberBox, double>();
	};

	@ GuiWidget(Mark = "password-box") export class PasswordBox : public VS::Gui::TextBox
	{
	public:
		PasswordBox()
		{
			this.__GetNativeHandle().InitializeControl(16);
			VsguiRegisterControlAction();
		}
	};

	@ GuiWidget(Mark = "popup") export class Popup : public VS::Gui::Widget
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			bool previous = IsActuallyOpen();
			this.__GetNativeHandle().ConfigureFloating(GetOpen(), GetDismissOnOutside(), false, GetOffsetX(), GetOffsetY(), 0);
			this.__GetNativeHandle().ConfigurePopup(GetModal(), GetDismissOnEscape(), GetMatchAnchorWidth(), GetPlacement());
			if (previous != GetOpen())
			{
				VsguiOnFloatingSynchronized(GetOpen());
			}
			VsguiCommitControlConfiguration();
		}
		void VsguiControlAction(int action, bool checkedValue, double number, string text, double x, double y) override
		{
			if (action == 7)
			{
				dismissalReason = text;
				if (!IsOpenBound())
				{
					SetOpen(checkedValue);
				}
				VsguiNotifyFloatingChange(checkedValue);
			}
		}
		//~ End VS::Gui::Widget Interface
		Popup()
		{
			this.__GetNativeHandle().InitializeControl(17);
			VsguiRegisterControlAction();
		}
		@ GuiMethod bool IsActuallyOpen() const
		{
			return this.__GetNativeHandle().GetControlOpen();
		}
		@ GuiMethod string GetDismissReason() const
		{
			return dismissalReason;
		}
		@ GuiMethod void RequestOpen(bool value)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			bool previous = IsActuallyOpen();
			if (!IsOpenBound())
			{
				SetOpen(value);
			}
			if (previous == value) return;
			dismissalReason = "";
			this.__GetNativeHandle().SetFloatingOpen(value);
			VsguiNotifyFloatingChange(value);
		}
	protected:
		void VsguiBroadcastOpenChanged(bool value)
		{
			OpenChanged.broadcast(this, value);
		}
		virtual void VsguiNotifyFloatingChange(bool value)
		{
			VsguiBroadcastOpenChanged(value);
			if (!IsDisposed())
			{
				OnOpenStateChanged(value);
			}
		}
		virtual void OnOpenStateChanged(bool value)
		{
		}
		virtual void VsguiOnFloatingSynchronized(bool value)
		{
		}
	private:
		string dismissalReason;
		@ GuiProperty(Mark = "open") std::attribute<bool> Open = std::attribute<bool>(false);
		@ GuiProperty(Mark = "dismiss-on-outside") std::attribute<bool> DismissOnOutside = std::attribute<bool>(true);
		@ GuiProperty(Mark = "dismiss-on-escape") std::attribute<bool> DismissOnEscape = std::attribute<bool>(true);
		@ GuiProperty(Mark = "modal") std::attribute<bool> Modal = std::attribute<bool>(false);
		@ GuiProperty(Mark = "match-anchor-width") std::attribute<bool> MatchAnchorWidth = std::attribute<bool>(false);
		@ GuiProperty(Mark = "placement") std::attribute<string> Placement = std::attribute<string>("below");
		@ GuiProperty(Style, Mark = "offset-x") std::attribute<double> OffsetX = std::attribute<double>(0);
		@ GuiProperty(Style, Mark = "offset-y") std::attribute<double> OffsetY = std::attribute<double>(0);
		@ GuiEvent(Mark = "open-changed") std::multicast_delegate<VS::Gui::Popup, bool> OpenChanged = std::multicast_delegate<VS::Gui::Popup, bool>();
	};

	@ GuiWidget(Mark = "tool-tip") export class ToolTip : public VS::Gui::Popup
	{
	public:
		//~ Begin VS::Gui::Widget Interface
		void VsguiSynchronizeControl() override
		{
			if (!VsguiNeedsControlConfiguration()) return;
			assert(!GetModal(), "ToolTip cannot be modal");
			this.__GetNativeHandle().ConfigureFloating(GetOpen(), false, GetAutoOpen(), GetOffsetX(), GetOffsetY(), GetDelay());
			this.__GetNativeHandle().ConfigurePopup(false, false, GetMatchAnchorWidth(), GetPlacement());
			this.__GetNativeHandle().SetToolTipOpenOnFocus(GetOpenOnFocus());
			VsguiCommitControlConfiguration();
		}
		//~ End VS::Gui::Widget Interface
		ToolTip()
		{
			this.__GetNativeHandle().InitializeControl(18);
			VsguiRegisterControlAction();
		}
	private:
		@ GuiProperty(Mark = "auto-open") std::attribute<bool> AutoOpen = std::attribute<bool>(true);
		@ GuiProperty(Mark = "open-on-focus") std::attribute<bool> OpenOnFocus = std::attribute<bool>(false);
		@ GuiProperty(Style, Mark = "delay") std::attribute<double> Delay = std::attribute<double>(0.5);
	};

	@ GuiWidget(Mark = "form-field") export class FormField : public VS::Gui::Stack
	{
	public:
		FormField()
		{
			SetGap(4);
			labelWidget = Text::Create().Text("").Visibility(Visibility::Collapsed);
			errorWidget = Text::Create().Text("").TextColor(Color(0.95, 0.30, 0.30, 1)).Visibility(Visibility::Collapsed);
			AddInternalChild(labelWidget);
			AddInternalChild(errorWidget);
		}
		void VsguiSynchronizeControl() override
		{
			string labelText = GetLabel();
			if (labelWidget.GetText() != labelText)
			{
				labelWidget.SetText(labelText);
			}
			Visibility wantLabelVis = labelText != "" ? Visibility::Visible : Visibility::Collapsed;
			if (labelWidget.GetVisibility() != wantLabelVis)
			{
				labelWidget.SetVisibility(wantLabelVis);
			}
			string err = GetErrorText();
			bool invalid = !GetValid() || err != "";
			if (errorWidget.GetText() != err)
			{
				errorWidget.SetText(err);
			}
			Visibility wantErrVis = err != "" ? Visibility::Visible : Visibility::Collapsed;
			if (errorWidget.GetVisibility() != wantErrVis)
			{
				errorWidget.SetVisibility(wantErrVis);
			}
			SetClass("gui-invalid", invalid);
			SetClass("gui-dirty", GetDirty());
			if (!GetDirty() && GetDraftValue() != GetValue())
			{
				if (!IsDraftValueBound())
				{
					SetDraftValue(GetValue());
				}
			}
		}
		@ GuiMethod Text GetLabelWidget() const
		{
			return labelWidget;
		}
		@ GuiMethod Text GetErrorWidget() const
		{
			return errorWidget;
		}
		@ GuiMethod void SetValidator(fn(string) -> string fnValidator)
		{
			validator = optional<fn(string) -> string>(fnValidator);
		}
		@ GuiMethod void BindControl(Widget target)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			boundControl = weak<Widget>(target);
			labelWidget.SetLabelTarget(target);
			if (target != nullptr)
			{
				optional<TextBox> box = try_cast<TextBox>(target);
				if (box.has_value())
				{
					weak<FormField> selfWeak = weak<FormField>(this);
					box.get().AddTextChanged([selfWeak](TextBox sender, string text) -> void
					{
						FormField field = selfWeak.lock();
						if (field != nullptr && !field.IsDisposed())
						{
							field.SetDraft(text);
						}
					});
					box.get().AddSubmitted([selfWeak](TextBox sender, string text) -> void
					{
						FormField field = selfWeak.lock();
						if (field != nullptr && !field.IsDisposed())
						{
							field.SetDraft(text);
							field.Commit();
						}
					});
				}
			}
		}
		@ GuiMethod void SetDraft(string candidate)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!IsDraftValueBound())
			{
				SetDraftValue(candidate);
			}
			if (!IsDirtyBound())
			{
				SetDirty(candidate != GetValue());
			}
			SetClass("gui-dirty", candidate != GetValue());
		}
		@ GuiMethod bool Validate()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			string err = "";
			if (validator.has_value())
			{
				err = validator.get()(GetDraftValue());
			}
			bool ok = (err == "");
			if (!IsValidBound())
			{
				SetValid(ok);
			}
			if (!IsErrorTextBound())
			{
				SetErrorText(err);
			}
			errorWidget.SetText(err);
			errorWidget.SetVisibility(err != "" ? Visibility::Visible : Visibility::Collapsed);
			SetClass("gui-invalid", !ok);
			ValidationChanged.broadcast(this, ok, err);
			return ok;
		}
		@ GuiMethod bool Commit()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (!Validate())
			{
				return false;
			}
			string committed = GetDraftValue();
			if (!IsValueBound())
			{
				SetValue(committed);
			}
			if (!IsDirtyBound())
			{
				SetDirty(false);
			}
			SetClass("gui-dirty", false);
			Committed.broadcast(this, committed);
			return true;
		}
		@ GuiMethod void Cancel()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			string original = GetValue();
			if (!IsDraftValueBound())
			{
				SetDraftValue(original);
			}
			if (!IsDirtyBound())
			{
				SetDirty(false);
			}
			if (!IsValidBound())
			{
				SetValid(true);
			}
			if (!IsErrorTextBound())
			{
				SetErrorText("");
			}
			errorWidget.SetText("");
			errorWidget.SetVisibility(Visibility::Collapsed);
			SetClass("gui-invalid", false);
			SetClass("gui-dirty", false);
			Widget target = boundControl.lock();
			if (target != nullptr && !target.IsDisposed())
			{
				optional<TextBox> box = try_cast<TextBox>(target);
				if (box.has_value() && !box.get().IsValueBound())
				{
					box.get().SetValue(original);
				}
			}
			Cancelled.broadcast(this);
		}
	private:
		@ GuiProperty(Mark = "label") std::attribute<string> Label = std::attribute<string>("");
		@ GuiProperty(Mark = "value") std::attribute<string> Value = std::attribute<string>("");
		@ GuiProperty(Mark = "draft-value") std::attribute<string> DraftValue = std::attribute<string>("");
		@ GuiProperty(Mark = "error-text") std::attribute<string> ErrorText = std::attribute<string>("");
		@ GuiProperty(Mark = "valid") std::attribute<bool> Valid = std::attribute<bool>(true);
		@ GuiProperty(Mark = "dirty") std::attribute<bool> Dirty = std::attribute<bool>(false);
		@ GuiEvent(Mark = "committed") std::multicast_delegate<VS::Gui::FormField, string> Committed = std::multicast_delegate<VS::Gui::FormField, string>();
		@ GuiEvent(Mark = "validation-changed") std::multicast_delegate<VS::Gui::FormField, bool, string> ValidationChanged = std::multicast_delegate<VS::Gui::FormField, bool, string>();
		@ GuiEvent(Mark = "cancelled") std::multicast_delegate<VS::Gui::FormField> Cancelled = std::multicast_delegate<VS::Gui::FormField>();
		Text labelWidget;
		Text errorWidget;
		weak<Widget> boundControl;
		optional<fn(string) -> string> validator = optional<fn(string) -> string>();
	};

} // namespace VS::Gui
