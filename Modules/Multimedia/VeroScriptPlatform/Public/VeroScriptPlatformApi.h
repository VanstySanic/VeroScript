// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript::Platform
{
	inline constexpr const char* ServiceId = "platform";
	inline constexpr const char* ContractId = "veroscript.platform";
	inline constexpr char ModuleVersion[] = "0.8.1";
	inline constexpr const char* ContractVersion = ModuleVersion;
	inline constexpr std::int64_t MaxWaitMilliseconds = 50;
	inline constexpr std::int64_t MaxRumbleMilliseconds = 65535;
	inline constexpr std::size_t MaxClipboardBytes = 64 * 1024 * 1024;

	enum class EEventType : std::int32_t
	{
		None,
		Quit,
		CloseRequested,
		Resized,
		PixelSizeChanged,
		ScaleChanged,
		Shown,
		Hidden,
		Minimized,
		Restored,
		FocusGained,
		FocusLost,
		KeyDown,
		KeyUp,
		PointerMove,
		PointerDown,
		PointerUp,
		Wheel,
		TextInput,
		TextEditing,
		PointerCancelled,
		Background,
		Foreground,
		InputDeviceAdded,
		InputDeviceRemoved,
		InputStateReset,
		ControllerAxis,
		ControllerButtonDown,
		ControllerButtonUp,
		ControllerHat,
		// Window-wide mouse boundary notifications; no physical device identity.
		MouseEntered,
		MouseLeft,
		// Desktop drag-and-drop notifications. Coordinates are valid only when bHasPosition is set.
		DropPosition,
		DropFiles,
		DropText,
		DropCancelled,
		// Window state transitions (PLAT-02).
		Maximized,
		EnterFullscreen,
		LeaveFullscreen,
		// System theme change notification (PLAT-04, WindowId == 0).
		ThemeChanged,
		// Native trackpad pinch / magnify gesture (PLAT-12).
		PinchGesture
	};
	enum class EInputDeviceKind : std::uint8_t
	{
		Unknown,
		Keyboard,
		Mouse,
		Touch,
		Joystick,
		Gamepad
	};

	// Gamepad controls are standardized; Joystick controls use the device's raw zero-based indices.
	enum class EGamepadAxis : std::int32_t
	{
		LeftX,
		LeftY,
		RightX,
		RightY,
		LeftTrigger,
		RightTrigger
	};
	enum class EGamepadButton : std::int32_t
	{
		South,
		East,
		West,
		North,
		Back,
		Guide,
		Start,
		LeftStick,
		RightStick,
		LeftShoulder,
		RightShoulder,
		DpadUp,
		DpadDown,
		DpadLeft,
		DpadRight,
		Misc1,
		RightPaddle1,
		LeftPaddle1,
		RightPaddle2,
		LeftPaddle2,
		Touchpad,
		Misc2,
		Misc3,
		Misc4,
		Misc5,
		Misc6
	};
	enum class EHat : std::uint8_t
	{
		Centered = 0,
		Up = 1,
		Right = 2,
		Down = 4,
		Left = 8,
		RightUp = 3,
		RightDown = 6,
		LeftUp = 9,
		LeftDown = 12
	};

	enum class EPointerKind : std::int32_t
	{
		Mouse,
		Touch
	};

	enum class EKey : std::uint32_t
	{
		Unknown = 0,
		Backspace = 8,
		Tab = 9,
		Enter = 13,
		Escape = 27,
		Space = 32,
		Digit0 = 48,
		Digit1,
		Digit2,
		Digit3,
		Digit4,
		Digit5,
		Digit6,
		Digit7,
		Digit8,
		Digit9,
		A = 65,
		B,
		C,
		D,
		E,
		F,
		G,
		H,
		I,
		J,
		K,
		L,
		M,
		N,
		O,
		P,
		Q,
		R,
		S,
		T,
		U,
		V,
		W,
		X,
		Y,
		Z,
		Left = 256,
		Right,
		Up,
		Down,
		Home,
		End,
		PageUp,
		PageDown,
		Insert,
		Delete,
		F1 = 512,
		F2,
		F3,
		F4,
		F5,
		F6,
		F7,
		F8,
		F9,
		F10,
		F11,
		F12,
		F13,
		F14,
		F15,
		F16,
		F17,
		F18,
		F19,
		F20,
		F21,
		F22,
		F23,
		F24,
		LeftShift = 768,
		RightShift,
		LeftControl,
		RightControl,
		LeftAlt,
		RightAlt,
		LeftSuper,
		RightSuper
	};

	enum class EModifier : std::uint32_t
	{
		None = 0,
		Shift = 1,
		Control = 2,
		Alt = 4,
		Super = 8,
		CapsLock = 16,
		NumLock = 32
	};

	enum class EEventPumpMode : std::uint8_t
	{
		Owned,
		External
	};
	enum class ECursor : std::uint8_t
	{
		Default,
		Text,
		Wait,
		Crosshair,
		Progress,
		ResizeNWSE,
		ResizeNESW,
		ResizeEW,
		ResizeNS,
		Move,
		NotAllowed,
		Pointer
	};

	enum class EFileDialogKind : std::uint8_t
	{
		OpenFile,
		SaveFile,
		OpenFolder
	};

	enum class EFileDialogStatus : std::uint8_t
	{
		Success,
		Cancelled,
		Error,
		Unavailable
	};

	struct FFileDialogFilter
	{
		std::string Name;
		// Semicolon-separated extensions (e.g. "txt;md") or "*" for all files.
		std::string Pattern;
	};

	struct FFileDialogOptions
	{
		EFileDialogKind Kind = EFileDialogKind::OpenFile;
		std::string Title;
		std::string DefaultLocation;
		std::string AcceptLabel;
		std::string CancelLabel;
		std::vector<FFileDialogFilter> Filters;
		bool bAllowMultiple = false;
	};

	struct FFileDialogResult
	{
		std::uint64_t RequestId = 0;
		std::uint64_t WindowId = 0;
		std::uint64_t ProviderGeneration = 0;
		EFileDialogKind Kind = EFileDialogKind::OpenFile;
		EFileDialogStatus Status = EFileDialogStatus::Error;
		std::vector<std::string> Paths;
		std::int32_t FilterIndex = -1;
		std::string Error;
	};

	// Typed clipboard formats (PLAT-01).
	enum class EClipboardFormat : std::uint8_t
	{
		Text,
		PngImage,
		FilePaths
	};

	// Window state queries (PLAT-02).
	enum class EWindowState : std::uint8_t
	{
		Normal,
		Minimized,
		Maximized,
		Fullscreen
	};

	// System theme and accessibility preferences (PLAT-04).
	enum class ESystemTheme : std::uint8_t
	{
		Unknown,
		Light,
		Dark
	};

	struct FAccessibilityPreferences
	{
		bool bHighContrast = false;
		bool bReducedMotion = false;
	};

	// Optional print-existing-file contract (PLAT-07).
	enum class EPrintStatus : std::uint8_t
	{
		Submitted,
		Cancelled,
		UnsupportedFormat,
		FileUnreadable,
		Unavailable,
		Failed
	};

	struct FPrintOptions
	{
		std::uint64_t WindowId = 0;
		std::string JobName;
		std::int32_t Copies = 1;
		bool bShowDialog = true;
		bool bLandscape = false;
	};

	struct FPrintResult
	{
		EPrintStatus Status = EPrintStatus::Unavailable;
		std::string Error;
	};

	// System tray contract (PLAT-08).
	struct FTrayMenuItem
	{
		std::string Id;
		std::string Label;
		bool bEnabled = true;
		bool bChecked = false;
		bool bCheckable = false;
		bool bSeparator = false;
		std::vector<FTrayMenuItem> Children;
	};

	struct FTrayOptions
	{
		std::string Tooltip;
		// Optional tightly packed RGBA8 icon pixels (IconWidth * IconHeight * 4 bytes).
		std::int32_t IconWidth = 0;
		std::int32_t IconHeight = 0;
		std::vector<std::uint8_t> IconRgba;
		std::vector<FTrayMenuItem> MenuItems;
	};

	struct FTrayActivation
	{
		std::uint64_t TrayId = 0;
		std::string ItemId;
		bool bIconClicked = false;
	};

	// Native window menu bar contract (PLAT-09).
	struct FMenuItem
	{
		std::string Id;
		std::string Label;
		std::string Accelerator;
		bool bEnabled = true;
		bool bChecked = false;
		bool bCheckable = false;
		bool bSeparator = false;
		std::vector<FMenuItem> Children;
	};

	struct FMenuActivation
	{
		std::uint64_t WindowId = 0;
		std::string ItemId;
	};

	// Desktop notifications contract (PLAT-10).
	struct FNotificationAction
	{
		std::string Id;
		std::string Label;
	};

	struct FNotificationOptions
	{
		std::uint64_t WindowId = 0;
		std::string Title;
		std::string Body;
		std::vector<FNotificationAction> Actions;
	};

	enum class ENotificationActivationKind : std::uint8_t
	{
		Clicked,
		Action,
		Dismissed
	};

	struct FNotificationActivation
	{
		std::uint64_t NotificationId = 0;
		std::uint64_t WindowId = 0;
		ENotificationActivationKind Kind = ENotificationActivationKind::Clicked;
		std::string ActionId;
	};

	// Outbound native file drag-out contract (PLAT-11).
	enum class EFileDragEffect : std::uint32_t
	{
		None = 0,
		Copy = 1,
		Move = 2,
		Link = 4
	};

	struct FFileDragOutResult
	{
		bool bCompleted = false;
		bool bCancelled = false;
		EFileDragEffect Effect = EFileDragEffect::None;
		std::string Error;
	};

	// Native trackpad gesture phase (PLAT-12).
	enum class EGesturePhase : std::uint8_t
	{
		None,
		Begin,
		Update,
		End,
		Cancel
	};

	/** Native hosting only. HandleKind identifies the backend's handle ABI; no address enters scripts. */
	struct FBorrowedWindowOptions
	{
		std::string HandleKind;
		std::uintptr_t Handle = 0;
		std::shared_ptr<const void> Owner;
	};

	struct FWindowOptions
	{
		std::string Title = "VeroScript";
		// Sizes use native window coordinates, which are distinct from drawable pixels and GUI layout units.
		std::int64_t Width = 960, Height = 640;
		bool bVisible = true, bResizable = true, bHighPixelDensity = true;
		// Optional window/context compatibility hint; it does not select a graphics device.
		std::string GraphicsApi;
	};
	struct FInputDevice
	{
		EInputDeviceKind Kind = EInputDeviceKind::Unknown;
		std::uint64_t DeviceId = 0;
		std::string Name;
		bool bAggregate = false, bConnected = true;
		std::int32_t AxisCount = 0, ButtonCount = 0, HatCount = 0;
		bool bRumble = false;
	};
	struct FPressedKey
	{
		EKey Key = EKey::Unknown;
		std::int32_t ScanCode = 0;
		std::uint64_t WindowId = 0;
	};
	struct FPointerState
	{
		std::uint64_t PointerId = 0, WindowId = 0;
		double X = 0, Y = 0, Pressure = 0;
		std::uint32_t Buttons = 0;
	};
	/** Immutable-by-value snapshot of input observed on this service's event stream. */
	struct FInputState
	{
		FInputDevice Device;
		std::vector<FPressedKey> Keys;
		std::vector<FPointerState> Pointers;
		// Held modifier keys tracked for this device, excluding system-wide lock states.
		std::uint32_t Modifiers = 0;
		// Dense, zero-based controller snapshots. Unobserved/released controls are neutral.
		std::vector<double> Axes;
		std::vector<std::uint8_t> ControllerButtons, Hats;
	};

	struct FWindowMetrics
	{
		std::int64_t Width = 0, Height = 0, PixelWidth = 0, PixelHeight = 0;
		// Drawable pixels per native window coordinate; distinct from the preferred UI scale.
		double ScaleX = 1, ScaleY = 1;
		// Drawable pixels per density-independent UI unit, including the user's display scaling.
		double DisplayScale = 1;
	};

	/** Events own their text. Coordinates use native window units; time is monotonic nanoseconds. */
	struct FEvent
	{
		EEventType Type = EEventType::None;
		EPointerKind PointerKind = EPointerKind::Mouse;
		std::uint64_t WindowId = 0, TimestampNanoseconds = 0, PointerId = 0, DeviceId = 0;
		double X = 0, Y = 0, DeltaX = 0, DeltaY = 0, Pressure = 0;
		EKey Key = EKey::Unknown;
		// Buttons use 1=left, 2=middle, 3=right, 4=back, 5=forward; bit N-1 denotes button N.
		std::uint32_t Modifiers = 0, Buttons = 0;
		// Physical keyboard-page USB HID usage, or zero for an unmapped native extension.
		std::int32_t ScanCode = 0, Button = 0;
		// Text-editing offsets count Unicode characters, not UTF-8 bytes; -1 denotes unknown.
		std::int64_t SelectionStart = -1, SelectionLength = -1;
		bool bRepeat = false;
		std::string Text;
		EInputDeviceKind DeviceKind = EInputDeviceKind::Unknown;
		std::string DeviceName;
		bool bAggregateDevice = false, bSynthetic = false;
		// Controller input is global (WindowId=0). Axes use [-1,1], gamepad triggers [0,1].
		std::int32_t Control = 0;
		double Value = 0;
		// Connection metadata; zero counts permit incremental discovery in an external stream.
		std::int32_t AxisCount = 0, ButtonCount = 0, HatCount = 0;
		bool bRumble = false;
		// Owned file paths for DropFiles in provider delivery order.
		std::vector<std::string> Paths;
		// True only when the provider confirmed logical window coordinates for the current drop batch.
		bool bHasPosition = false;
		// System theme payload for ThemeChanged events (PLAT-04).
		ESystemTheme SystemTheme = ESystemTheme::Unknown;
		// Native trackpad gesture payload for PinchGesture events (PLAT-12).
		EGesturePhase GesturePhase = EGesturePhase::None;
		double GestureScale = 1.0;
	};

	struct FCapabilities
	{
		bool bWindows = false, bTextInput = false, bClipboard = false, bTouch = false;
		bool bOwnsEventPump = false;
		bool bInputDevices = false, bInputState = false, bDeviceEvents = false;
		bool bSystemCursor = false, bMouseCapture = false, bBorrowedWindows = false;
		bool bControllers = false, bRumble = false;
		bool bFileDrop = false, bFileDialogs = false;
		bool bClipboardPng = false, bClipboardFiles = false;
		bool bWindowState = false;
		bool bSystemTheme = false, bAccessibilityPreferences = false;
		bool bOpenLocalFile = false, bRevealLocalFile = false;
		bool bPrintFile = false;
		bool bSystemTray = false;
		bool bNativeMenuBar = false;
		bool bNotifications = false;
		bool bFileDragOut = false;
		bool bTrackpadPinch = false;
	};

	bool ValidateWindowOptions(const FWindowOptions& Options, std::string& Error);
	bool ValidateEvent(const FEvent& Event, std::string& Error);
	bool ValidateFileDialogOptions(const FFileDialogOptions& Options, std::string& Error);
	bool ValidateLocalFilePath(const std::string& Path, std::string& Error);
	bool ValidatePrintOptions(const std::string& Path, const FPrintOptions& Options, std::string& Error);
	bool ValidateTrayOptions(const FTrayOptions& Options, std::string& Error);
	bool ValidateMenuItems(const std::vector<FMenuItem>& Items, std::string& Error);
	bool ValidateNotificationOptions(const FNotificationOptions& Options, std::string& Error);
	EInputDeviceKind GetInputDeviceKind(const FEvent& Event) noexcept;
	bool IsController(EInputDeviceKind Kind) noexcept;
	bool ValidateRumble(double LowFrequency, double HighFrequency, std::int64_t Milliseconds, std::string& Error);
	bool ValidateWait(std::int64_t Milliseconds, std::string& Error);

	/** Owner-thread system tray icon handle (PLAT-08). Close is explicit and idempotent. */
	class ITrayIcon
	{
	public:
		virtual ~ITrayIcon() = default;
		virtual std::uint64_t GetId() const noexcept = 0;
		virtual bool IsOpen() const noexcept = 0;
		virtual bool SetTooltip(const std::string& Tooltip, std::string& Error) = 0;
		virtual bool SetIcon(std::int32_t Width, std::int32_t Height, const std::vector<std::uint8_t>& Rgba,
							 std::string& Error) = 0;
		virtual bool SetMenu(const std::vector<FTrayMenuItem>& Items, std::string& Error) = 0;
		virtual bool Close(std::string& Error) = 0;
	};

	/** Methods are owner-thread operations. Close is explicit and idempotent. */
	class IWindow
	{
	public:
		virtual ~IWindow() = default;
		virtual std::uint64_t GetId() const noexcept = 0;
		virtual bool IsOpen() const noexcept = 0;
		virtual bool GetMetrics(FWindowMetrics& Result, std::string& Error) const = 0;
		virtual bool SetTitle(const std::string& Title, std::string& Error) = 0;
		virtual bool SetSize(std::int64_t Width, std::int64_t Height, std::string& Error) = 0;
		virtual bool SetVisible(bool bVisible, std::string& Error) = 0;
		virtual bool SetTextInputEnabled(bool bEnabled, std::string& Error) = 0;
		// Cursor is a horizontal offset from X in native window units, not a text character index.
		virtual bool SetTextInputArea(double X, double Y, double Width, double Height, std::int64_t Cursor,
									  std::string& Error) = 0;
		// A claimed graphics surface must be closed before its window.
		virtual bool Close(std::string& Error) = 0;
		virtual bool IsBorrowed() const noexcept;
		virtual bool SetCursor(ECursor Cursor, bool bVisible, std::string& Error);
		virtual bool SetMouseCapture(bool bEnabled, std::string& Error);
		virtual bool HasMouseCapture() const noexcept;
		// Window state & DPI scaling (PLAT-02).
		virtual bool GetWindowState(EWindowState& Result, std::string& Error) const;
		virtual bool Maximize(std::string& Error);
		virtual bool Restore(std::string& Error);
		virtual bool SetFullscreen(bool bFullscreen, std::string& Error);
		virtual bool GetDisplayScale(double& Scale, std::string& Error) const;
		// Native menu bar (PLAT-09).
		virtual bool SetMenuBar(const std::vector<FMenuItem>& Items, std::string& Error);
		virtual bool ClearMenuBar(std::string& Error);
	};

	class IService
	{
	public:
		virtual ~IService() = default;
		virtual FCapabilities GetCapabilities() const noexcept = 0;
		virtual std::shared_ptr<IWindow> CreateWindow(const FWindowOptions& Options, std::string& Error) = 0;
		// Success and event availability are independent. No event sets Result to None.
		virtual bool PollEvent(FEvent& Result, bool& bAvailable, std::string& Error) = 0;
		virtual bool WaitEvent(std::int64_t Milliseconds, FEvent& Result, bool& bAvailable, std::string& Error) = 0;
		// External hosts submit normalized events; this does not pump a native queue.
		virtual bool SubmitEvent(const FEvent& Event, std::string& Error) = 0;
		virtual bool SetClipboardText(const std::string& Text, std::string& Error) = 0;
		virtual bool GetClipboardText(std::string& Text, std::string& Error) = 0;
		virtual bool CollectRetired(std::string& Error) = 0;
		// Enumeration is a snapshot; zero-ID entries explicitly represent aggregate sources.
		virtual bool GetInputDevices(std::vector<FInputDevice>& Result, std::string& Error);
		virtual bool GetInputState(EInputDeviceKind Kind, std::uint64_t DeviceId, FInputState& Result,
								   std::string& Error);
		// Zero resets all windows. Notifications are read through PollEvent/WaitEvent.
		virtual bool ClearInputState(std::uint64_t WindowId, std::string& Error);
		// Closing the wrapper releases its registration, never the host-owned native window.
		virtual std::shared_ptr<IWindow> AttachWindow(const FBorrowedWindowOptions& Options, std::string& Error);
		virtual bool HasPendingRetirements(bool& bPending, std::string& Error);
		// Amplitudes are 0..1, duration 0..MaxRumbleMilliseconds ms. Zero duration or two zero amplitudes stop
		// feedback.
		virtual bool Rumble(EInputDeviceKind Kind, std::uint64_t DeviceId, double LowFrequency, double HighFrequency,
							std::int64_t Milliseconds, std::string& Error);
		// Launches an asynchronous native file dialog parented to WindowId.
		virtual bool ShowFileDialog(std::uint64_t WindowId, const FFileDialogOptions& Options,
									std::uint64_t& RequestId, std::string& Error);
		// Drains one completed native file dialog result on the owner thread.
		virtual bool PollFileDialogResult(FFileDialogResult& Result, bool& bAvailable, std::string& Error);
		// Invalidates pending script/host file dialog requests for WindowId (0 = all); late native callbacks only
		// release native state.
		virtual bool CancelFileDialogRequests(std::uint64_t WindowId, std::string& Error);
		// Typed clipboard formats (PLAT-01).
		virtual bool HasClipboardFormat(EClipboardFormat Format, bool& bAvailable, std::string& Error);
		virtual bool SetClipboardPng(const std::vector<std::uint8_t>& PngBytes, std::string& Error);
		virtual bool GetClipboardPng(std::vector<std::uint8_t>& PngBytes, std::string& Error);
		virtual bool SetClipboardFiles(const std::vector<std::string>& Paths, std::string& Error);
		virtual bool GetClipboardFiles(std::vector<std::string>& Paths, std::string& Error);
		// System theme and accessibility preferences (PLAT-04).
		virtual bool GetSystemTheme(ESystemTheme& Result, std::string& Error) const;
		virtual bool GetAccessibilityPreferences(FAccessibilityPreferences& Result, std::string& Error) const;
		// Local file default-app open and file-manager reveal (PLAT-06).
		virtual bool OpenLocalFile(const std::string& Path, std::string& Error);
		virtual bool RevealLocalFile(const std::string& Path, std::string& Error);
		// Optional print-existing-file service (PLAT-07).
		virtual bool GetSupportedPrintFormats(std::vector<std::string>& Extensions, std::string& Error) const;
		virtual bool PrintFile(const std::string& Path, const FPrintOptions& Options, FPrintResult& Result,
							   std::string& Error);
		// System tray (PLAT-08).
		virtual std::shared_ptr<ITrayIcon> CreateTrayIcon(const FTrayOptions& Options, std::string& Error);
		virtual bool PollTrayActivation(FTrayActivation& Result, bool& bAvailable, std::string& Error);
		// Native menu bar activation polling (PLAT-09).
		virtual bool PollMenuActivation(FMenuActivation& Result, bool& bAvailable, std::string& Error);
		// Desktop notifications (PLAT-10).
		virtual bool ShowNotification(const FNotificationOptions& Options, std::uint64_t& NotificationId,
									  std::string& Error);
		virtual bool DismissNotification(std::uint64_t NotificationId, std::string& Error);
		virtual bool PollNotificationActivation(FNotificationActivation& Result, bool& bAvailable, std::string& Error);
		// Outbound native file drag-out (PLAT-11).
		virtual bool StartFileDragOut(std::uint64_t WindowId, const std::vector<std::string>& Paths,
									  std::uint32_t AllowedEffects, FFileDragOutResult& Result, std::string& Error);
	};
}
