// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiWidget.h"
#include "VeroScriptGuiPointer.h"
#include <map>
#include <atomic>
#include <mutex>
#include <string_view>

namespace VeroScript::Gui
{
	class IFrameService
	{
	public:
		virtual ~IFrameService() = default;
		/** Capture immutable views once, before any bindings in the frame are evaluated. */
		virtual bool BeginFrame(double ElapsedSeconds, std::string& Error) = 0;
	};

	/** Optional second phase; all frame snapshots are captured before bindings run.
	 * Existing IFrameService implementations keep their original interface. */
	class IFrameBindingService : public IFrameService
	{
	public:
		virtual bool FlushBindings(std::string& Error) = 0;
	};

	struct FPointerIdentity
	{
		bool operator<(const FPointerIdentity& Other) const noexcept;
		bool operator==(const FPointerIdentity& Other) const noexcept;
		static FPointerIdentity FromEvent(const Platform::FEvent& Event) noexcept;
		Platform::EInputDeviceKind Kind = Platform::EInputDeviceKind::Mouse;
		std::uint64_t DeviceId = 0, PointerId = 0;
	};

	struct FFileDialogServices
	{
		std::function<bool(const Platform::FFileDialogOptions& Options, std::uint64_t& RequestId, std::string& Error)>
			Show;
		std::function<bool(std::string& Error)> CancelAll;
	};

	struct FShortcut
	{
		Platform::EKey Key = Platform::EKey::Unknown;
		// Platform modifier mask: Shift=1, Ctrl=2, Alt=4, Super=8.
		std::uint32_t Modifiers = 0;
		// Matches Ctrl on Windows/Linux and Super (Cmd) on macOS.
		bool bPrimaryModifier = false;
		bool bAllowRepeat = false;
	};

	struct FCommandBinding
	{
		std::string Command;
		FShortcut Shortcut;
		// Empty = window scope; non-empty = focus/subtree scope.
		std::weak_ptr<FWidget> Scope;
		std::function<bool()> CanExecute;
		std::function<bool(std::string&)> Execute;
		bool bHasScope = false;
	};
	/** Host-driven GUI context. It borrows platform/window/device ownership from its caller. */
	class FContext : public std::enable_shared_from_this<FContext>
	{
		friend class FWidget;
		friend class FSubscription;
		friend struct FMarkupRuntime;

	public:
		~FContext();
		FContext(const FContext&) = delete;
		FContext& operator=(const FContext&) = delete;
		FContext(FContext&&) = delete;
		FContext& operator=(FContext&&) = delete;
		static std::shared_ptr<FContext> Create(std::unique_ptr<IBackendContext> Backend, const FViewport& Viewport,
												std::string& Error);
		/** Reclaims contexts retired by final release on another thread. Call on the owner before shutdown. */
		static bool CollectRetired(std::string& Error);
		/** Runs host validation on the owner thread while this mounted tree is read-only.
		 * Use a separate context to mount and lay out candidate widgets. */
		bool ValidateCandidate(const std::function<bool(std::string&)>& Validate, std::string& Error);
		bool SetRoot(std::shared_ptr<FWidget> Value, std::string& Error);
		std::shared_ptr<FWidget> GetRoot() const;
		bool SetViewport(const FViewport& Value, std::string& Error);
		/** Lowest style layer, evaluated independently inside each declaration scope. */
		bool SetTheme(std::shared_ptr<const FStyleSheet> Value, std::string& Error);
		/** Validate a replacement against the current tree before changing a single attached sheet.
		 * Scope and source identity select one sheet. The next update applies the validated cascade. */
		bool ReplaceStyleSheet(std::uint64_t Scope, std::string_view SourceIdentity,
		    std::shared_ptr<const FStyleSheet> Replacement, std::string& Error);
		struct FResourceSnapshotSwitch
		{
			struct FStyleReplacement
			{
				std::uint64_t Scope = 0;
				std::string SourceIdentity;
				std::shared_ptr<const FStyleSheet> Sheet;
			};

			FResourceReader Reader;
			std::vector<std::string> RequiredResources;
			std::function<bool(const std::string& Identity, const std::vector<std::uint8_t>& Bytes, std::string& Error)>
				ValidateResource;
			std::vector<FStyleReplacement> StyleReplacements;
		};

		bool SetResourceReader(FResourceReader Reader, std::string& Error);
		FResourceReader GetResourceReader() const;
		/** Pre-validates affected required resources and optional stylesheet replacements while
		 * the mounted tree is read-only. Commits the new resource snapshot atomically only when
		 * every check succeeds; on rejection, current and newly opened pages keep the prior snapshot. */
		bool SwitchResourceSnapshot(FResourceSnapshotSwitch Candidate, std::string& Error);
		bool LoadFont(const FFontFace& Font, std::string& Error);
		bool SetFrameService(std::string Id, std::shared_ptr<IFrameService> Service, std::string& Error);
		std::shared_ptr<IFrameService> GetFrameService(const std::string& Id, std::string& Error) const;
		bool SetWindowMetrics(std::uint64_t WindowId, const Platform::FWindowMetrics& Metrics, std::string& Error);
		/** Opt into checking NeedsUpdate/NeedsFrame before calling Update/Render.
		 * Explicit Update and Render still execute. Opt in only if the target can
		 * be reused; request a frame after externally invalidating its contents. */
		bool SetIdleFrameReuseEnabled(bool bEnabled, std::string& Error);
		bool NeedsUpdate() const noexcept;
		/** Includes pending updates and any rendering still required after Update. */
		bool NeedsFrame() const noexcept;
		/** Thread-safe invalidation, for example on resource completion or exposure.
		 * A host that sleeps on an external event loop must also wake that loop. */
		void RequestFrame() noexcept;
		bool Update(double ElapsedSeconds, std::string& Error);
		bool Render(bool& bPresented, std::string& Error);
		bool ProcessEvent(const Platform::FEvent& Input, bool& bHandled, std::string& Error);
		bool ProcessEvent(const Platform::FEvent& Input, FEventResult& Result, std::string& Error);
		/** Thread-safe enqueue; work and accepted-work cleanup execute on the owner thread. */
		bool Post(std::function<bool(std::string&)> Work, std::string& Error);
		/** Reveals a laid-out target in ancestor ScrollViews through
		 * their ordinary Scrolled callbacks. */
		bool SetFocus(std::shared_ptr<FWidget> Value, std::string &Error);
		std::shared_ptr<FWidget> GetFocus() const;
		bool CapturePointer(std::uint64_t PointerId, std::shared_ptr<FWidget> Value, std::string& Error);
		bool ReleasePointer(std::uint64_t PointerId, std::string& Error);
		bool CapturePointer(const FPointerIdentity& Pointer, std::shared_ptr<FWidget> Value, std::string& Error);
		bool ReleasePointer(const FPointerIdentity& Pointer, std::string& Error);
		bool IsEffectivelyEnabled(const std::shared_ptr<FWidget>& Value) const;
		bool SetPointerServices(FPointerServices Services, std::string &Error);
		/** Host text-input callbacks may query GUI state; defer mutations until the callback returns. */
		bool SetTextInputServices(FTextInputServices Services, std::string &Error);
		bool SetFileDialogServices(FFileDialogServices Services, std::string &Error);
		using FFileDialogCallback = std::function<void(const Platform::FFileDialogResult&)>;
		bool ShowFileDialog(const Platform::FFileDialogOptions& Options, FFileDialogCallback Callback,
							std::uint64_t& RequestId, std::string& Error);
		bool CompleteFileDialog(const Platform::FFileDialogResult& Result, std::string& Error);
		bool RegisterCommand(FCommandBinding Binding, std::uint64_t& RegistrationId, std::string& Error);
		bool UnregisterCommand(std::uint64_t RegistrationId, std::string& Error);
		bool ExecuteCommand(const std::string& Command, std::string& Error);
		bool OpenContextMenu(const std::shared_ptr<FWidget>& MenuPopup, const std::shared_ptr<FWidget>& Target,
							 std::optional<std::pair<double, double>> Position, std::string& Error);
		std::shared_ptr<FWidget> GetContextMenuTarget() const;
		/** Stops new work and detaches the tree. Retry Close if backend cleanup fails. */
		bool Close(std::string& Error);
		/** False once closing begins, including while backend cleanup awaits a retry. */
		bool IsOpen() const noexcept;
		FCapabilities GetCapabilities() const noexcept;

	private:
		struct FFloatingState
		{
			std::weak_ptr<FWidget> Widget;
			std::uint64_t PreviousPortal = 0;
			bool bModal = false;
			std::weak_ptr<FWidget> PreviousFocus;
			double HoverSince = 0;
			bool bHovered = false, bOpen = false;
			std::uint64_t ModalOrder = 0;
		};
		struct FControlPress
		{
			std::weak_ptr<FWidget> Widget;
			double GrabOffset = 0;
		};
		struct FScrollGesture
		{
			std::weak_ptr<FWidget> Widget;
			double StartX = 0, StartY = 0, LastX = 0, LastY = 0;
			bool bPanning = false;
		};

		bool PrepareAdditionalControls(const std::vector<std::shared_ptr<FWidget>> &Nodes, double Time, bool bFloating,
									   std::string &Error);
		bool PerformAdditionalControlAction(FEvent &Event, bool &bHandled, std::string &Error);
		void RememberFloatingFocus(FFloatingState& State);
		void RetireFloatingFocus(std::uint64_t Id, const FFloatingState& State);
		bool CommitNumber(const std::shared_ptr<FWidget> &Widget, bool bSubmit, std::string &Error);
		bool SelectRadio(const std::shared_ptr<FWidget> &Widget, std::string &Error);
		FContext(std::unique_ptr<IBackendContext> Backend, const FViewport& Viewport);
		bool Check(std::string& Error) const;
		void CaptureFrameActivity(const std::vector<std::shared_ptr<FWidget>>& Nodes);
		bool Gather(std::vector<std::shared_ptr<FWidget>>& Nodes, std::string& Error) const;
		bool Eligible(const std::shared_ptr<FWidget>& Value, bool bPointer, bool bFocus) const;
		std::shared_ptr<FWidget> GetModalRoot() const;
		bool RefreshModalFocus(std::string& Error);
		std::shared_ptr<FWidget> HitTest(double X, double Y) const;
		void CleanInputState();
		void RefreshHover();
		bool Dispatch(FEvent& Event, std::string& Error);
		bool PerformControlAction(FEvent &Event, bool &bHandled, std::string &Error);
		bool TryExecuteModalKeyAction(const Platform::FEvent& Input, bool& bHandled, std::string& Error);
		bool TryExecuteShortcut(const Platform::FEvent& Input, bool& bHandled, std::string& Error);
		bool TryOpenContextMenuFromInput(const FEvent& Event, bool& bHandled, std::string& Error);
		bool NotifyControl(const std::shared_ptr<FWidget> &Widget, FControlChange Change, std::string &Error);
		bool SetFocusTarget(std::shared_ptr<FWidget> Value, bool bReveal, std::string &Error);
		bool RevealFocus(const std::shared_ptr<FWidget> &Widget, std::string &Error);
		bool RefreshPointerServices(std::string &Error);
		bool ReleasePointerServices(std::string &Error);
		bool RefreshInputServices(std::string &Error);
		bool FocusBackendTextControl(std::uint64_t Id, const FTextInputServices &Services, std::string &Error);
		bool RefreshTextFocus(std::string &Error);
		void CancelControlPress() noexcept;

		std::thread::id Thread;
		std::unique_ptr<IBackendContext> Backend;
		FResourceReader ResourceReader;
		std::shared_ptr<FWidget> Root;
		FViewport Viewport;
		std::shared_ptr<const FStyleSheet> Theme;
		std::shared_ptr<FMarkupRuntime> SceneStyles;
		std::map<std::string, std::shared_ptr<IFrameService>> FrameServices;
		std::weak_ptr<FWidget> Focus;
		std::map<FPointerIdentity, std::weak_ptr<FWidget>> Hovered;
		std::map<FPointerIdentity, std::pair<double, double>> MousePositions;
		std::map<std::pair<FPointerIdentity, std::int32_t>, std::weak_ptr<FWidget>> Pressed;
		std::map<FPointerIdentity, std::weak_ptr<FWidget>> Captures;
		std::vector<std::function<bool(std::string&)>> Pending;
		std::mutex PendingMutex;
		std::atomic<bool> bAcceptingWork{true};
		std::atomic<bool> bFrameRequested{false};
		bool bIdleFrameReuseEnabled = false, bUpdateComplete = false, bFrameRendered = false;
		bool bHasPollingWidgets = true;
		std::vector<std::weak_ptr<FWidget>> IdleLifecycleNodes;
		FContext* RetiredNext = nullptr;
		std::vector<std::weak_ptr<FWidget>> LayoutNodes;
		std::uint64_t Round = 0, Frame = 0, WindowId = 0;
		double WindowScaleX = 1, WindowScaleY = 1, LastTime = 0;
		bool bUpdating = false, bDraining = false, bDispatching = false, bRendering = false;
		bool bSynchronizingScripts = false;
		bool bValidatingCandidate = false;
		bool bDirty = true, bReady = false;
		bool bNotifyingLayout = false, bNextFrameDirty = false, bFinalizing = false;
		std::map<std::uint64_t, FFloatingState> FloatingStates;
		std::map<FPointerIdentity, FControlPress> ControlPresses;
		std::weak_ptr<FWidget> ActiveControl;
		Platform::EKey ControlKey = Platform::EKey::Unknown;
		std::map<FPointerIdentity, FScrollGesture> ScrollGestures;
		std::uint64_t ControlKeyboardDevice = 0;
		FPointerServices PointerServices;
		std::optional<FPointerIdentity> LastMouse;
		std::weak_ptr<FWidget> MouseHit;
		Platform::ECursor AppliedCursor = Platform::ECursor::Default;
		bool bAppliedCursorVisible = true, bCursorApplied = false, bMouseCaptured = false;
		bool bRefreshingPointerServices = false, bMouseInside = false;
		FTextInputServices TextInputServices;
		FFileDialogServices FileDialogServices;
		std::map<std::uint64_t, FFileDialogCallback> PendingFileDialogs;
		std::map<std::uint64_t, FCommandBinding> CommandBindings;
		std::uint64_t NextCommandId = 1;
		std::weak_ptr<FWidget> ActiveContextMenu;
		std::weak_ptr<FWidget> ContextMenuTarget;
		std::weak_ptr<FWidget> DropHovered;
		bool bRefreshingTextServices = false;
		bool bInputActive = true;
		bool bHasModalControls = false;
		std::uint64_t NextModalOrder = 0;
		std::uint64_t TextFocus = 0;
	};
} // namespace VeroScript::Gui
