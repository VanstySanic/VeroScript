// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript::Cef
{
	inline constexpr const char* ServiceId = "cef";
	inline constexpr const char* ContractId = "veroscript.cef";
	inline constexpr const char* ContractVersion = "0.1.0";

	struct FRect
	{
		std::int32_t X = 0;
		std::int32_t Y = 0;
		std::int32_t Width = 0;
		std::int32_t Height = 0;
	};

	// Owned BGRA8 software offscreen frame safe for cross-thread delivery.
	struct FPaintFrame
	{
		std::int32_t Width = 0;
		std::int32_t Height = 0;
		std::int32_t StrideBytes = 0;
		float DeviceScaleFactor = 1.0f;
		std::uint64_t FrameSequence = 0;
		std::vector<FRect> DirtyRects;
		std::shared_ptr<const std::vector<std::uint8_t>> BgraPixels;
	};

	struct FRuntimeDiagnostics
	{
		bool bSdkCompiledIn = false;
		bool bHelperFound = false;
		bool bResourcesComplete = false;
		std::vector<std::string> MissingComponents;
		std::string DiagnosticMessage;
	};

	struct FServiceConfig
	{
		std::string HelperExecutablePath;
		std::string ResourcesDirPath;
		std::string LocalesDirPath;
		std::string RootCachePath;
		bool bExternalMessagePump = true;
		bool bNoSandbox = true;
		// Called by CEF when external message pump work should be scheduled (even while GUI is idle).
		std::function<void(std::int64_t DelayMs)> OnScheduleMessagePumpWork;
	};

	enum class EMouseButton : std::uint8_t
	{
		Left = 0,
		Middle = 1,
		Right = 2
	};

	struct FMouseEvent
	{
		std::int32_t X = 0;
		std::int32_t Y = 0;
		std::uint32_t Modifiers = 0;
	};

	struct FKeyEvent
	{
		std::int32_t WindowsKeyCode = 0;
		std::int32_t NativeKeyCode = 0;
		std::uint32_t Modifiers = 0;
		bool bKeyDown = true;
		bool bIsChar = false;
		char16_t Character = 0;
	};

	struct FSessionOptions
	{
		std::string InitialUrl = "about:blank";
		std::int32_t Width = 800;
		std::int32_t Height = 600;
		float DeviceScaleFactor = 1.0f;
		std::int32_t WindowlessFrameRate = 30;
		std::function<void(const FPaintFrame&)> OnPaint;
		std::function<void(const std::string& Url, int HttpStatusCode)> OnLoadEnd;
		std::function<void(int ErrorCode, const std::string& ErrorText, const std::string& FailedUrl)> OnLoadError;
		std::function<void(const std::string& Message)> OnHostMessage;
		std::function<void()> OnClosed;
	};

	bool ValidatePaintFrame(const FPaintFrame& Frame, std::string& Error);
	bool ValidateSessionOptions(const FSessionOptions& Options, std::string& Error);

	class IBrowserSession
	{
	public:
		virtual ~IBrowserSession() = default;
		virtual std::uint64_t GetSessionId() const noexcept = 0;
		virtual bool Navigate(const std::string& Url, std::string& Error) = 0;
		virtual bool Reload(std::string& Error) = 0;
		virtual bool StopLoad(std::string& Error) = 0;
		virtual bool GoBack(std::string& Error) = 0;
		virtual bool GoForward(std::string& Error) = 0;
		virtual bool Resize(std::int32_t Width, std::int32_t Height, float DeviceScaleFactor, std::string& Error) = 0;
		virtual bool SetHidden(bool bHidden, std::string& Error) = 0;
		virtual bool SetFocus(bool bFocused, std::string& Error) = 0;
		virtual bool PostMessageToPage(const std::string& Message, std::string& Error) = 0;
		virtual bool ExecuteJavaScript(const std::string& Code, std::string& Error) = 0;
		virtual bool SendMouseMove(const FMouseEvent& Event, bool bMouseLeave, std::string& Error) = 0;
		virtual bool SendMouseClick(const FMouseEvent& Event, EMouseButton Button, bool bMouseUp,
									int ClickCount, std::string& Error) = 0;
		virtual bool SendMouseWheel(const FMouseEvent& Event, int DeltaX, int DeltaY, std::string& Error) = 0;
		virtual bool SendKeyEvent(const FKeyEvent& Event, std::string& Error) = 0;
		virtual bool TryAcquireLatestFrame(FPaintFrame& OutFrame) const = 0;
		virtual void Close() = 0;
		virtual bool IsClosed() const noexcept = 0;
	};

	class FBrowserService
	{
	public:
		FBrowserService();
		~FBrowserService();

		FBrowserService(const FBrowserService&) = delete;
		FBrowserService& operator=(const FBrowserService&) = delete;

		static FRuntimeDiagnostics ProbeRuntime(const FServiceConfig& Config);

		bool Initialize(const FServiceConfig& Config, std::string& Error);
		bool IsInitialized() const noexcept;
		void DoMessageLoopWork();
		std::shared_ptr<IBrowserSession> CreateSession(const FSessionOptions& Options, std::string& Error);
		std::size_t GetActiveSessionCount() const noexcept;
		void Shutdown();

	private:
		struct FImpl;
		std::unique_ptr<FImpl> Impl_;
	};
} // namespace VeroScript::Cef
