// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptPlatformApi.h"
#include <cmath>
#include <limits>

namespace VeroScript::Platform
{
	bool ValidateWindowOptions(const FWindowOptions& Options, std::string& Error)
	{
		if (Options.Width <= 0 || Options.Height <= 0 || Options.Width > std::numeric_limits<std::int32_t>::max() ||
			Options.Height > std::numeric_limits<std::int32_t>::max())
		{
			Error = "platform.invalid_size: dimensions must be positive and fit int32";
			return false;
		}
		if (Options.Title.find('\0') != std::string::npos || Options.GraphicsApi.find('\0') != std::string::npos)
		{
			Error = "platform.invalid_text: title contains NUL";
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateEvent(const FEvent& Event, std::string& Error)
	{
		const bool bDeviceEvent =
			Event.Type == EEventType::InputDeviceAdded || Event.Type == EEventType::InputDeviceRemoved;
		const bool bKeyboard = Event.Type == EEventType::KeyDown || Event.Type == EEventType::KeyUp ||
							   Event.Type == EEventType::TextInput || Event.Type == EEventType::TextEditing;
		const bool bPointer = Event.Type == EEventType::PointerMove || Event.Type == EEventType::PointerDown ||
							  Event.Type == EEventType::PointerUp || Event.Type == EEventType::PointerCancelled ||
							  Event.Type == EEventType::Wheel;
		const auto Kind = GetInputDeviceKind(Event);
		const bool bController = Event.Type >= EEventType::ControllerAxis && Event.Type <= EEventType::ControllerHat;
		if ((bController &&
			 (!IsController(Kind) || Event.WindowId || !Event.DeviceId || Event.bAggregateDevice || Event.Control < 0 ||
			  Event.Control >= 256 || !std::isfinite(Event.Value) || Event.Value < -1 ||
			  (Event.Type == EEventType::ControllerAxis &&
			   (Event.Value > 1 || (Kind == EInputDeviceKind::Gamepad &&
									(Event.Control >= 6 || (Event.Control >= 4 && Event.Value < 0))))) ||
			  (Event.Type == EEventType::ControllerHat &&
			   (Kind != EInputDeviceKind::Joystick ||
				(Event.Value != 0 && Event.Value != 1 && Event.Value != 2 && Event.Value != 3 && Event.Value != 4 &&
				 Event.Value != 6 && Event.Value != 8 && Event.Value != 9 && Event.Value != 12))) ||
			  ((Event.Type == EEventType::ControllerButtonDown || Event.Type == EEventType::ControllerButtonUp) &&
			   Kind == EInputDeviceKind::Gamepad && Event.Control >= 26))) ||
			(IsController(Kind) && bDeviceEvent && (!Event.DeviceId || Event.bAggregateDevice)) ||
			(!IsController(Kind) && (Event.AxisCount || Event.ButtonCount || Event.HatCount || Event.bRumble)) ||
			Event.AxisCount < 0 || Event.AxisCount > 256 || Event.ButtonCount < 0 || Event.ButtonCount > 256 ||
			Event.HatCount < 0 || Event.HatCount > 256 ||
			(Kind == EInputDeviceKind::Gamepad && (Event.AxisCount > 6 || Event.ButtonCount > 26 || Event.HatCount)))
		{
			Error = "platform.invalid_controller: invalid identity, control, value or layout";
			return false;
		}
		const bool bDrop = Event.Type >= EEventType::DropPosition && Event.Type <= EEventType::DropCancelled;
		if (bDrop)
		{
			if (Event.DeviceKind != EInputDeviceKind::Unknown || Event.DeviceId || Event.PointerId ||
				!std::isfinite(Event.X) || !std::isfinite(Event.Y))
			{
				Error = "platform.invalid_event: invalid drop metadata or coordinates";
				return false;
			}
			if (Event.Type == EEventType::DropPosition)
			{
				if (!Event.WindowId || !Event.bHasPosition || !Event.Paths.empty() || !Event.Text.empty())
				{
					Error = "platform.invalid_event: drop position requires a target window and confirmed coordinates";
					return false;
				}
			}
			else if (Event.Type == EEventType::DropFiles)
			{
				if (Event.Paths.empty() || (!Event.WindowId && Event.bHasPosition) || !Event.Text.empty())
				{
					Error = "platform.invalid_event: drop files requires non-empty paths";
					return false;
				}
				for (const auto& Path : Event.Paths)
				{
					if (Path.empty() || Path.find('\0') != std::string::npos)
					{
						Error = "platform.invalid_event: drop file path is empty or contains NUL";
						return false;
					}
				}
			}
			else if (Event.Type == EEventType::DropText)
			{
				if (!Event.WindowId || Event.Text.empty() || Event.Text.find('\0') != std::string::npos ||
					!Event.Paths.empty())
				{
					Error = "platform.invalid_event: drop text requires a target window and non-empty text";
					return false;
				}
			}
			else if (Event.Type == EEventType::DropCancelled)
			{
				if (!Event.WindowId || Event.bHasPosition || !Event.Paths.empty() || !Event.Text.empty())
				{
					Error = "platform.invalid_event: drop cancel requires a target window and empty payload";
					return false;
				}
			}
			Error.clear();
			return true;
		}
		if (Event.Type == EEventType::ThemeChanged)
		{
			if (Event.WindowId || Event.DeviceKind != EInputDeviceKind::Unknown || Event.DeviceId || Event.PointerId ||
				Event.SystemTheme > ESystemTheme::Dark || !Event.Paths.empty() || !Event.Text.empty() ||
				Event.bHasPosition)
			{
				Error = "platform.invalid_event: theme changed must be global with valid theme";
				return false;
			}
			Error.clear();
			return true;
		}
		if (Event.Type == EEventType::PinchGesture)
		{
			if (!Event.WindowId || Event.GesturePhase == EGesturePhase::None ||
				Event.GesturePhase > EGesturePhase::Cancel || !std::isfinite(Event.GestureScale) ||
				Event.GestureScale <= 0.0 || !std::isfinite(Event.X) || !std::isfinite(Event.Y) ||
				!Event.Paths.empty() || !Event.Text.empty())
			{
				Error = "platform.invalid_event: pinch gesture requires target window, phase, and positive scale";
				return false;
			}
			Error.clear();
			return true;
		}
		if (Event.Type <= EEventType::None || Event.Type > EEventType::PinchGesture ||
			((Event.Type == EEventType::MouseEntered || Event.Type == EEventType::MouseLeft) &&
			 (!Event.WindowId || Event.DeviceId || Event.PointerId || Kind != EInputDeviceKind::Mouse ||
			  Event.PointerKind != EPointerKind::Mouse)) ||
			Event.DeviceKind > EInputDeviceKind::Gamepad ||
			(Event.Type == EEventType::InputStateReset &&
			 (Event.DeviceKind != EInputDeviceKind::Unknown || Event.DeviceId)) ||
			(bDeviceEvent && (Kind == EInputDeviceKind::Unknown || Event.WindowId)) ||
			(bKeyboard && Kind != EInputDeviceKind::Keyboard) ||
			(bPointer &&
			 Kind != (Event.PointerKind == EPointerKind::Touch ? EInputDeviceKind::Touch : EInputDeviceKind::Mouse)) ||
			((Event.Type == EEventType::PointerDown || Event.Type == EEventType::PointerUp) &&
			 Kind == EInputDeviceKind::Mouse && (Event.Button < 1 || Event.Button > 32)) ||
			Event.ScanCode < 0 || Event.ScanCode > 65535 || Event.DeviceName.find('\0') != std::string::npos ||
			!Event.Paths.empty() || Event.bHasPosition ||
			(Event.PointerKind != EPointerKind::Mouse && Event.PointerKind != EPointerKind::Touch) ||
			!std::isfinite(Event.X) || !std::isfinite(Event.Y) || !std::isfinite(Event.DeltaX) ||
			!std::isfinite(Event.DeltaY) || !std::isfinite(Event.Pressure) || Event.Pressure < 0 ||
			Event.Pressure > 1 || Event.SelectionStart < -1 || Event.SelectionLength < -1 ||
			(!Event.WindowId && Event.Type != EEventType::Quit && Event.Type != EEventType::Background &&
			 Event.Type != EEventType::Foreground && !bDeviceEvent && !bController &&
			 Event.Type != EEventType::InputStateReset))
		{
			Error = "platform.invalid_event: invalid type, coordinates, pressure, or selection";
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateFileDialogOptions(const FFileDialogOptions& Options, std::string& Error)
	{
		if (Options.Kind > EFileDialogKind::OpenFolder)
		{
			Error = "platform.invalid_file_dialog: unknown file dialog kind";
			return false;
		}
		if (Options.Title.find('\0') != std::string::npos ||
			Options.DefaultLocation.find('\0') != std::string::npos ||
			Options.AcceptLabel.find('\0') != std::string::npos ||
			Options.CancelLabel.find('\0') != std::string::npos)
		{
			Error = "platform.invalid_file_dialog: option text contains NUL";
			return false;
		}
		if (Options.Kind == EFileDialogKind::SaveFile && Options.bAllowMultiple)
		{
			Error = "platform.invalid_file_dialog: save dialog does not allow multiple selection";
			return false;
		}
		for (const auto& Filter : Options.Filters)
		{
			if (Filter.Name.empty() || Filter.Pattern.empty() ||
				Filter.Name.find('\0') != std::string::npos ||
				Filter.Pattern.find('\0') != std::string::npos)
			{
				Error = "platform.invalid_file_dialog: filter name and pattern must be non-empty without NUL";
				return false;
			}
			if (Filter.Pattern != "*")
			{
				std::size_t Start = 0;
				while (Start <= Filter.Pattern.size())
				{
					const auto Sep = Filter.Pattern.find(';', Start);
					const auto End = Sep == std::string::npos ? Filter.Pattern.size() : Sep;
					if (End == Start)
					{
						Error = "platform.invalid_file_dialog: filter pattern contains an empty extension";
						return false;
					}
					for (std::size_t Index = Start; Index < End; ++Index)
					{
						const unsigned char Ch = static_cast<unsigned char>(Filter.Pattern[Index]);
						const bool bValid = (Ch >= '0' && Ch <= '9') || (Ch >= 'A' && Ch <= 'Z') ||
							(Ch >= 'a' && Ch <= 'z') || Ch == '_' || Ch == '-' || Ch == '.';
						if (!bValid)
						{
							Error = "platform.invalid_file_dialog: filter pattern contains an invalid character";
							return false;
						}
					}
					if (Sep == std::string::npos)
					{
						break;
					}
					Start = Sep + 1;
				}
			}
		}
		Error.clear();
		return true;
	}
	EInputDeviceKind GetInputDeviceKind(const FEvent& Event) noexcept
	{
		if (Event.DeviceKind != EInputDeviceKind::Unknown)
		{
			return Event.DeviceKind;
		}
		switch (Event.Type)
		{
			case EEventType::MouseEntered:
			case EEventType::MouseLeft:
				return EInputDeviceKind::Mouse;
			case EEventType::KeyDown:
			case EEventType::KeyUp:
			case EEventType::TextInput:
			case EEventType::TextEditing:
				return EInputDeviceKind::Keyboard;
			case EEventType::PointerMove:
			case EEventType::PointerDown:
			case EEventType::PointerUp:
			case EEventType::PointerCancelled:
			case EEventType::Wheel:
				return Event.PointerKind == EPointerKind::Touch ? EInputDeviceKind::Touch : EInputDeviceKind::Mouse;
			default:
				return EInputDeviceKind::Unknown;
		}
	}

	bool IsController(EInputDeviceKind Kind) noexcept
	{
		return Kind == EInputDeviceKind::Joystick || Kind == EInputDeviceKind::Gamepad;
	}
	bool ValidateRumble(double Low, double High, std::int64_t Milliseconds, std::string& Error)
	{
		if (!std::isfinite(Low) || !std::isfinite(High) || Low < 0 || Low > 1 || High < 0 || High > 1 ||
			Milliseconds < 0 || Milliseconds > MaxRumbleMilliseconds)
		{
			Error = "platform.invalid_rumble: amplitudes must be finite 0..1 and duration must be 0..65535 ms";
			return false;
		}
		Error.clear();
		return true;
	}
	bool ValidateWait(std::int64_t Milliseconds, std::string& Error)
	{
		if (Milliseconds < 0 || Milliseconds > MaxWaitMilliseconds)
		{
			Error = "platform.invalid_wait: timeout must be in 0..50 milliseconds";
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateLocalFilePath(const std::string& Path, std::string& Error)
	{
		if (Path.empty() || Path.find('\0') != std::string::npos)
		{
			Error = "platform.invalid_path: path must be non-empty without NUL";
			return false;
		}
		for (const unsigned char Ch : Path)
		{
			if (Ch < 0x20 || Ch == 0x7F)
			{
				Error = "platform.invalid_path: path contains control characters";
				return false;
			}
		}
		Error.clear();
		return true;
	}

	bool ValidatePrintOptions(const std::string& Path, const FPrintOptions& Options, std::string& Error)
	{
		if (!ValidateLocalFilePath(Path, Error))
		{
			return false;
		}
		if (Options.JobName.find('\0') != std::string::npos)
		{
			Error = "platform.invalid_print: job name contains NUL";
			return false;
		}
		if (Options.Copies < 1 || Options.Copies > 9999)
		{
			Error = "platform.invalid_print: copies must be in 1..9999";
			return false;
		}
		Error.clear();
		return true;
	}

	namespace
	{
		bool ValidateTrayItemsRecursive(const std::vector<FTrayMenuItem>& Items, std::size_t Depth, std::string& Error)
		{
			if (Depth > 16)
			{
				Error = "platform.invalid_tray: menu nesting depth exceeded";
				return false;
			}
			for (const auto& Item : Items)
			{
				if (Item.Id.find('\0') != std::string::npos || Item.Label.find('\0') != std::string::npos)
				{
					Error = "platform.invalid_tray: menu item text contains NUL";
					return false;
				}
				if (!Item.bSeparator && Item.Label.empty())
				{
					Error = "platform.invalid_tray: non-separator menu item requires a label";
					return false;
				}
				if (!Item.Children.empty() && !ValidateTrayItemsRecursive(Item.Children, Depth + 1, Error))
				{
					return false;
				}
			}
			return true;
		}

		bool ValidateMenuItemsRecursive(const std::vector<FMenuItem>& Items, std::size_t Depth, std::string& Error)
		{
			if (Depth > 16)
			{
				Error = "platform.invalid_menu: menu nesting depth exceeded";
				return false;
			}
			for (const auto& Item : Items)
			{
				if (Item.Id.find('\0') != std::string::npos || Item.Label.find('\0') != std::string::npos ||
					Item.Accelerator.find('\0') != std::string::npos)
				{
					Error = "platform.invalid_menu: menu item text contains NUL";
					return false;
				}
				if (!Item.bSeparator && Item.Label.empty())
				{
					Error = "platform.invalid_menu: non-separator menu item requires a label";
					return false;
				}
				if (!Item.Children.empty() && !ValidateMenuItemsRecursive(Item.Children, Depth + 1, Error))
				{
					return false;
				}
			}
			return true;
		}
	} // namespace

	bool ValidateTrayOptions(const FTrayOptions& Options, std::string& Error)
	{
		if (Options.Tooltip.find('\0') != std::string::npos)
		{
			Error = "platform.invalid_tray: tooltip contains NUL";
			return false;
		}
		if (!Options.IconRgba.empty() || Options.IconWidth != 0 || Options.IconHeight != 0)
		{
			if (Options.IconWidth <= 0 || Options.IconHeight <= 0 || Options.IconWidth > 1024 ||
				Options.IconHeight > 1024 ||
				Options.IconRgba.size() !=
					static_cast<std::size_t>(Options.IconWidth) * static_cast<std::size_t>(Options.IconHeight) * 4)
			{
				Error = "platform.invalid_tray: icon dimensions or RGBA buffer size invalid";
				return false;
			}
		}
		if (!ValidateTrayItemsRecursive(Options.MenuItems, 0, Error))
		{
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateMenuItems(const std::vector<FMenuItem>& Items, std::string& Error)
	{
		if (!ValidateMenuItemsRecursive(Items, 0, Error))
		{
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateNotificationOptions(const FNotificationOptions& Options, std::string& Error)
	{
		if (Options.Title.empty() || Options.Title.find('\0') != std::string::npos ||
			Options.Body.find('\0') != std::string::npos)
		{
			Error = "platform.invalid_notification: title must be non-empty without NUL";
			return false;
		}
		for (const auto& Action : Options.Actions)
		{
			if (Action.Id.empty() || Action.Label.empty() || Action.Id.find('\0') != std::string::npos ||
				Action.Label.find('\0') != std::string::npos)
			{
				Error = "platform.invalid_notification: action id and label must be non-empty without NUL";
				return false;
			}
		}
		Error.clear();
		return true;
	}
	bool IService::GetInputDevices(std::vector<FInputDevice>&, std::string& Error)
	{
		Error = "platform.unsupported_input: device enumeration is unavailable";
		return false;
	}
	bool IService::GetInputState(EInputDeviceKind, std::uint64_t, FInputState&, std::string& Error)
	{
		Error = "platform.unsupported_input: device state is unavailable";
		return false;
	}
	bool IService::ClearInputState(std::uint64_t, std::string& Error)
	{
		Error = "platform.unsupported_input: state reset is unavailable";
		return false;
	}
	bool IWindow::IsBorrowed() const noexcept
	{
		return false;
	}
	bool IWindow::SetCursor(ECursor, bool, std::string& Error)
	{
		Error = "platform.unsupported_cursor: system cursor control is unavailable";
		return false;
	}
	bool IWindow::SetMouseCapture(bool, std::string& Error)
	{
		Error = "platform.unsupported_capture: native mouse capture is unavailable";
		return false;
	}
	bool IWindow::HasMouseCapture() const noexcept
	{
		return false;
	}
	bool IWindow::GetWindowState(EWindowState&, std::string& Error) const
	{
		Error = "platform.unsupported_window_state: window state queries are unavailable";
		return false;
	}
	bool IWindow::Maximize(std::string& Error)
	{
		Error = "platform.unsupported_window_state: window maximize is unavailable";
		return false;
	}
	bool IWindow::Restore(std::string& Error)
	{
		Error = "platform.unsupported_window_state: window restore is unavailable";
		return false;
	}
	bool IWindow::SetFullscreen(bool, std::string& Error)
	{
		Error = "platform.unsupported_window_state: window fullscreen is unavailable";
		return false;
	}
	bool IWindow::GetDisplayScale(double& Scale, std::string& Error) const
	{
		FWindowMetrics Metrics;
		if (!GetMetrics(Metrics, Error))
		{
			return false;
		}
		Scale = Metrics.DisplayScale;
		Error.clear();
		return true;
	}
	bool IWindow::SetMenuBar(const std::vector<FMenuItem>&, std::string& Error)
	{
		Error = "platform.unsupported_menu_bar: native menu bar is unavailable";
		return false;
	}
	bool IWindow::ClearMenuBar(std::string& Error)
	{
		Error.clear();
		return true;
	}
	std::shared_ptr<IWindow> IService::AttachWindow(const FBorrowedWindowOptions&, std::string& Error)
	{
		Error = "platform.unsupported_window: borrowed native windows are unavailable";
		return {};
	}
	bool IService::HasPendingRetirements(bool& bPending, std::string& Error)
	{
		bPending = false;
		Error.clear();
		return true;
	}

	bool IService::Rumble(EInputDeviceKind, std::uint64_t, double, double, std::int64_t, std::string& Error)
	{
		Error = "platform.unsupported_rumble: controller feedback is unavailable";
		return false;
	}

	bool IService::ShowFileDialog(std::uint64_t, const FFileDialogOptions&, std::uint64_t&, std::string& Error)
	{
		Error = "platform.unsupported_file_dialog: native file dialogs are unavailable";
		return false;
	}

	bool IService::PollFileDialogResult(FFileDialogResult& Result, bool& bAvailable, std::string& Error)
	{
		Result = {};
		bAvailable = false;
		Error.clear();
		return true;
	}

	bool IService::CancelFileDialogRequests(std::uint64_t, std::string& Error)
	{
		Error.clear();
		return true;
	}

	bool IService::HasClipboardFormat(EClipboardFormat Format, bool& bAvailable, std::string& Error)
	{
		bAvailable = false;
		if (Format == EClipboardFormat::Text)
		{
			std::string Text;
			if (!GetClipboardText(Text, Error))
			{
				return false;
			}
			bAvailable = !Text.empty();
			Error.clear();
			return true;
		}
		Error.clear();
		return true;
	}

	bool IService::SetClipboardPng(const std::vector<std::uint8_t>&, std::string& Error)
	{
		Error = "platform.unsupported_clipboard: PNG clipboard format is unavailable";
		return false;
	}

	bool IService::GetClipboardPng(std::vector<std::uint8_t>&, std::string& Error)
	{
		Error = "platform.unsupported_clipboard: PNG clipboard format is unavailable";
		return false;
	}

	bool IService::SetClipboardFiles(const std::vector<std::string>&, std::string& Error)
	{
		Error = "platform.unsupported_clipboard: file list clipboard format is unavailable";
		return false;
	}

	bool IService::GetClipboardFiles(std::vector<std::string>&, std::string& Error)
	{
		Error = "platform.unsupported_clipboard: file list clipboard format is unavailable";
		return false;
	}

	bool IService::GetSystemTheme(ESystemTheme& Result, std::string& Error) const
	{
		Result = ESystemTheme::Unknown;
		Error = "platform.unsupported_theme: system theme query is unavailable";
		return false;
	}

	bool IService::GetAccessibilityPreferences(FAccessibilityPreferences& Result, std::string& Error) const
	{
		Result = {};
		Error = "platform.unsupported_accessibility: accessibility preference query is unavailable";
		return false;
	}

	bool IService::OpenLocalFile(const std::string&, std::string& Error)
	{
		Error = "platform.unsupported_desktop: opening local files is unavailable";
		return false;
	}

	bool IService::RevealLocalFile(const std::string&, std::string& Error)
	{
		Error = "platform.unsupported_desktop: revealing local files is unavailable";
		return false;
	}

	bool IService::GetSupportedPrintFormats(std::vector<std::string>& Extensions, std::string& Error) const
	{
		Extensions.clear();
		Error.clear();
		return true;
	}

	bool IService::PrintFile(const std::string&, const FPrintOptions&, FPrintResult& Result, std::string& Error)
	{
		Result = {};
		Result.Status = EPrintStatus::Unavailable;
		Result.Error = "platform.unsupported_print: native printing is unavailable";
		Error = Result.Error;
		return false;
	}

	std::shared_ptr<ITrayIcon> IService::CreateTrayIcon(const FTrayOptions&, std::string& Error)
	{
		Error = "platform.unsupported_tray: system tray is unavailable";
		return {};
	}

	bool IService::PollTrayActivation(FTrayActivation& Result, bool& bAvailable, std::string& Error)
	{
		Result = {};
		bAvailable = false;
		Error.clear();
		return true;
	}

	bool IService::PollMenuActivation(FMenuActivation& Result, bool& bAvailable, std::string& Error)
	{
		Result = {};
		bAvailable = false;
		Error.clear();
		return true;
	}

	bool IService::ShowNotification(const FNotificationOptions&, std::uint64_t& NotificationId, std::string& Error)
	{
		NotificationId = 0;
		Error = "platform.unsupported_notification: desktop notifications are unavailable";
		return false;
	}

	bool IService::DismissNotification(std::uint64_t, std::string& Error)
	{
		Error.clear();
		return true;
	}

	bool IService::PollNotificationActivation(FNotificationActivation& Result, bool& bAvailable, std::string& Error)
	{
		Result = {};
		bAvailable = false;
		Error.clear();
		return true;
	}

	bool IService::StartFileDragOut(std::uint64_t, const std::vector<std::string>&, std::uint32_t,
									FFileDragOutResult& Result, std::string& Error)
	{
		Result = {};
		Result.Error = "platform.unsupported_drag_out: outbound file drag is unavailable";
		Error = Result.Error;
		return false;
	}

}
