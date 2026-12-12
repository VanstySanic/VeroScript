// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptSdl3Runtime.h"
#include <deque>
#include <functional>

namespace VeroScript::Sdl3
{
	class FWin32MenuBar;

	struct FMenuActivationQueue
	{
		std::mutex Mutex;
		std::deque<Platform::FMenuActivation> Activations;
		std::atomic<bool> bAlive{true};
	};

	SDL_Window* CreateNativeWindow(const Platform::FWindowOptions&, SDL_WindowFlags, std::string&);
	struct FWindowRetirement final : FRetirement
	{
		void Release() noexcept override;
		SDL_Window* Native = nullptr;
		std::uint64_t WindowId = 0;
		SDL_WindowID NativeId = 0;
		SDL_Cursor* Cursor = nullptr;
		std::shared_ptr<FWin32MenuBar> MenuBar;
		std::shared_ptr<const void> HostOwner;
		bool bBorrowed = false;
		bool bCaptureRequested = false;
	};

	class FWindowState final
	{
	public:
		FWindowState(std::shared_ptr<FRuntime> Runtime, std::uint64_t Id);
		~FWindowState();
		bool Check(std::string& Error) const;
		bool Close(std::string& Error);
		bool ApplyCursor(std::string& Error) const;
		bool ReleaseCapture() noexcept;
		void OnDialogFinished() noexcept;

		std::shared_ptr<FRuntime> Runtime;
		std::shared_ptr<FMenuActivationQueue> MenuQueue;
		std::unique_ptr<FWindowRetirement> Retirement;
		std::mutex RetirementTransferMutex;
		std::uint64_t Id;
		std::uint64_t CreatedNanoseconds = 0;
		std::uint32_t Claims = 0;
		std::uint32_t OpenGlContextClaims = 0;
		// Non-owning, owner-thread registration. The claim retains this window until Release unregisters it.
		FRetirement* Claim = nullptr;
		std::atomic<std::uint32_t> ActiveDialogs{0};
		std::atomic<bool> bOpen{false};
		std::atomic<bool> bCaptured{false};
		bool bCloseDeferred = false;
		bool bCursorVisible = true, bCursorConfigured = false;
		Platform::ECursor CursorShape = Platform::ECursor::Default;
	};

	class FWindow final : public Platform::IWindow
	{
	public:
		//~ Begin Platform::IWindow Interface
		std::uint64_t GetId() const noexcept override;
		bool IsOpen() const noexcept override;
		bool GetMetrics(Platform::FWindowMetrics& Result, std::string& Error) const override;
		bool SetTitle(const std::string& Title, std::string& Error) override;
		bool SetSize(std::int64_t Width, std::int64_t Height, std::string& Error) override;
		bool SetVisible(bool bVisible, std::string& Error) override;
		bool SetTextInputEnabled(bool bEnabled, std::string& Error) override;
		bool SetTextInputArea(double X, double Y, double Width, double Height, std::int64_t Cursor,
							  std::string& Error) override;
		bool Close(std::string& Error) override;
		bool IsBorrowed() const noexcept override;
		bool SetCursor(Platform::ECursor Cursor, bool bVisible, std::string& Error) override;
		bool SetMouseCapture(bool bEnabled, std::string& Error) override;
		bool HasMouseCapture() const noexcept override;
		bool GetWindowState(Platform::EWindowState& Result, std::string& Error) const override;
		bool Maximize(std::string& Error) override;
		bool Restore(std::string& Error) override;
		bool SetFullscreen(bool bFullscreen, std::string& Error) override;
		bool GetDisplayScale(double& Scale, std::string& Error) const override;
		bool SetMenuBar(const std::vector<Platform::FMenuItem>& Items, std::string& Error) override;
		bool ClearMenuBar(std::string& Error) override;
		//~ End Platform::IWindow Interface

		explicit FWindow(std::shared_ptr<FWindowState> State);
		std::shared_ptr<FWindowState> GetState() const;

	private:
		std::shared_ptr<FWindowState> State;
	};
}
