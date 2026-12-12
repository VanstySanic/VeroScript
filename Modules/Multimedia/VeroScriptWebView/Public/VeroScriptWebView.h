// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace VeroScript::WebView
{
	inline constexpr const char* ServiceId = "webview";
	inline constexpr const char* ContractId = "veroscript.webview";
	inline constexpr const char* ContractVersion = "0.1.0";

	enum class EHostHandleKind : std::uint8_t
	{
		Unknown = 0,
		Win32Hwnd,
		CocoaNSView,
		GtkWidget
	};

	struct FNativeParentHost
	{
		EHostHandleKind Kind = EHostHandleKind::Unknown;
		std::uintptr_t Handle = 0;
		// Host retains ownership of the native parent object.
		std::shared_ptr<const void> Owner;
	};

	struct FBounds
	{
		std::int32_t X = 0;
		std::int32_t Y = 0;
		std::int32_t Width = 0;
		std::int32_t Height = 0;
		float DisplayScale = 1.0f;
	};

	enum class EEventType : std::uint8_t
	{
		None = 0,
		Ready,
		NavigationStarted,
		NavigationCompleted,
		NavigationFailed,
		MessageReceived,
		FocusChanged,
		Closed
	};

	struct FEvent
	{
		EEventType Type = EEventType::None;
		std::uint64_t SessionId = 0;
		std::uint64_t NavigationId = 0;
		std::string Url;
		std::string Message;
		std::int32_t ErrorCode = 0;
		std::string ErrorMessage;
		bool bFocused = false;
	};

	struct FCapabilities
	{
		std::string ProviderId;
		EHostHandleKind RequiredHostKind = EHostHandleKind::Unknown;
		bool bRequiresMainUiThread = true;
		bool bSupportsCustomUserDataFolder = false;
		bool bSupportsDevTools = false;
		bool bSupportsOverlayComposition = false;
		std::string RuntimeVersion;
	};

	struct FSessionOptions
	{
		FNativeParentHost ParentHost;
		FBounds InitialBounds;
		bool bVisible = true;
		std::string InitialUrl;
		std::string UserDataFolder;
		// Optional override for browser runtime folder (e.g., WebView2 fixed version / missing-runtime testing).
		std::string BrowserExecutableFolder;
		std::function<void(const FEvent&)> OnEvent;
	};

	const char* HostHandleKindToString(EHostHandleKind Kind) noexcept;
	bool ValidateBounds(const FBounds& Bounds, std::string& Error);
	bool ValidateSessionOptions(const FSessionOptions& Options, EHostHandleKind ExpectedHostKind, std::string& Error);
	std::uint64_t AllocateSessionId() noexcept;

	// Enforces stale-session / late-result isolation and post-close callback suppression.
	class FSessionEventGuard
	{
	public:
		FSessionEventGuard(std::uint64_t SessionId, std::function<void(const FEvent&)> OnEvent);

		std::uint64_t GetSessionId() const noexcept { return SessionId_; }
		std::uint64_t BeginNavigation();
		std::uint64_t GetCurrentNavigationId() const noexcept;
		bool IsClosed() const noexcept;
		bool EmitEvent(FEvent Event, bool bRequireCurrentNavigation = false);
		void Close();

	private:
		std::uint64_t SessionId_ = 0;
		mutable std::mutex Mutex_;
		bool bClosed_ = false;
		std::uint64_t CurrentNavigationId_ = 0;
		std::uint64_t NextNavigationId_ = 1;
		std::function<void(const FEvent&)> OnEvent_;
	};

	class ISession
	{
	public:
		virtual ~ISession() = default;
		virtual std::uint64_t GetSessionId() const noexcept = 0;
		virtual bool IsReady() const noexcept = 0;
		virtual bool IsClosed() const noexcept = 0;
		virtual bool Navigate(const std::string& Url, std::uint64_t* OutNavigationId, std::string& Error) = 0;
		virtual bool Reload(std::string& Error) = 0;
		virtual bool Stop(std::string& Error) = 0;
		virtual bool GoBack(std::string& Error) = 0;
		virtual bool GoForward(std::string& Error) = 0;
		virtual bool PostMessageToPage(const std::string& Message, std::string& Error) = 0;
		virtual bool ExecuteScript(const std::string& Script, std::string& Error) = 0;
		virtual bool SetBounds(const FBounds& Bounds, std::string& Error) = 0;
		virtual bool SetVisible(bool bVisible, std::string& Error) = 0;
		virtual bool Focus(std::string& Error) = 0;
		virtual void NotifyParentClosing() = 0;
		virtual void Close() = 0;
	};

	class IService
	{
	public:
		virtual ~IService() = default;
		virtual const char* GetProviderId() const noexcept = 0;
		virtual FCapabilities GetCapabilities() const noexcept = 0;
		virtual std::shared_ptr<ISession> CreateSession(const FSessionOptions& Options, std::string& Error) = 0;
	};

	using FServiceFactory = std::function<std::shared_ptr<IService>(const std::string& ProviderId, std::string& Error)>;

	class FProviderRegistry
	{
	public:
		bool RegisterProvider(const std::string& ProviderId, FServiceFactory Factory, int Priority = 0);
		bool UnregisterProvider(const std::string& ProviderId);
		bool HasProvider(const std::string& ProviderId) const;
		std::vector<std::string> ListProviders() const;
		std::shared_ptr<IService> CreateService(const std::string& PreferredProviderId, std::string& Error) const;

	private:
		struct FEntry
		{
			std::string ProviderId;
			FServiceFactory Factory;
			int Priority = 0;
		};
		mutable std::mutex Mutex_;
		std::vector<FEntry> Entries_;
	};

	FProviderRegistry& GetGlobalProviderRegistry();
} // namespace VeroScript::WebView
