// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptWebView.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace VeroScript::WebView
{
	namespace
	{
		std::atomic<std::uint64_t> GNextWebViewSessionId{1};
	}

	std::uint64_t AllocateSessionId() noexcept
	{
		return GNextWebViewSessionId.fetch_add(1, std::memory_order_relaxed);
	}

	const char* HostHandleKindToString(EHostHandleKind Kind) noexcept
	{
		switch (Kind)
		{
		case EHostHandleKind::Unknown: return "unknown";
		case EHostHandleKind::Win32Hwnd: return "win32-hwnd";
		case EHostHandleKind::CocoaNSView: return "cocoa-nsview";
		case EHostHandleKind::GtkWidget: return "gtk-widget";
		}
		return "unknown";
	}

	bool ValidateBounds(const FBounds& Bounds, std::string& Error)
	{
		if (Bounds.Width < 0 || Bounds.Height < 0 || Bounds.Width > 32768 || Bounds.Height > 32768)
		{
			Error = "webview.invalid_bounds: width and height must be in 0..32768";
			return false;
		}
		if (!std::isfinite(Bounds.DisplayScale) || Bounds.DisplayScale <= 0.0f || Bounds.DisplayScale > 8.0f)
		{
			Error = "webview.invalid_bounds: DisplayScale must be in (0, 8]";
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateSessionOptions(const FSessionOptions& Options, EHostHandleKind ExpectedHostKind, std::string& Error)
	{
		if (Options.ParentHost.Handle == 0 || Options.ParentHost.Kind == EHostHandleKind::Unknown)
		{
			Error = "webview.invalid_host: a valid native parent handle is required";
			return false;
		}
		if (ExpectedHostKind != EHostHandleKind::Unknown && Options.ParentHost.Kind != ExpectedHostKind)
		{
			Error = std::string("webview.incompatible_host: provider requires ") +
					HostHandleKindToString(ExpectedHostKind) + ", got " +
					HostHandleKindToString(Options.ParentHost.Kind);
			return false;
		}
		return ValidateBounds(Options.InitialBounds, Error);
	}

	FSessionEventGuard::FSessionEventGuard(std::uint64_t SessionId, std::function<void(const FEvent&)> OnEvent)
		: SessionId_(SessionId), OnEvent_(std::move(OnEvent))
	{
	}

	std::uint64_t FSessionEventGuard::BeginNavigation()
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		CurrentNavigationId_ = NextNavigationId_++;
		return CurrentNavigationId_;
	}

	std::uint64_t FSessionEventGuard::GetCurrentNavigationId() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return CurrentNavigationId_;
	}

	bool FSessionEventGuard::IsClosed() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return bClosed_;
	}

	bool FSessionEventGuard::EmitEvent(FEvent Event, bool bRequireCurrentNavigation)
	{
		std::function<void(const FEvent&)> Cb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bClosed_)
			{
				return false;
			}
			if (bRequireCurrentNavigation && Event.NavigationId != 0 && Event.NavigationId != CurrentNavigationId_)
			{
				return false;
			}
			Event.SessionId = SessionId_;
			Cb = OnEvent_;
		}
		if (Cb)
		{
			Cb(Event);
		}
		return true;
	}

	void FSessionEventGuard::Close()
	{
		std::function<void(const FEvent&)> Cb;
		FEvent CloseEv;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bClosed_)
			{
				return;
			}
			bClosed_ = true;
			++CurrentNavigationId_;
			Cb = std::move(OnEvent_);
			OnEvent_ = nullptr;
			CloseEv.Type = EEventType::Closed;
			CloseEv.SessionId = SessionId_;
		}
		if (Cb)
		{
			Cb(CloseEv);
		}
	}

	bool FProviderRegistry::RegisterProvider(const std::string& ProviderId, FServiceFactory Factory, int Priority)
	{
		if (ProviderId.empty() || !Factory)
		{
			return false;
		}
		std::lock_guard<std::mutex> Lock(Mutex_);
		for (auto& E : Entries_)
		{
			if (E.ProviderId == ProviderId)
			{
				E.Factory = std::move(Factory);
				E.Priority = Priority;
				return true;
			}
		}
		Entries_.push_back(FEntry{ProviderId, std::move(Factory), Priority});
		return true;
	}

	bool FProviderRegistry::UnregisterProvider(const std::string& ProviderId)
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		const auto OldSize = Entries_.size();
		Entries_.erase(std::remove_if(Entries_.begin(), Entries_.end(),
									  [&ProviderId](const FEntry& E) { return E.ProviderId == ProviderId; }),
					   Entries_.end());
		return Entries_.size() != OldSize;
	}

	bool FProviderRegistry::HasProvider(const std::string& ProviderId) const
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return std::any_of(Entries_.begin(), Entries_.end(),
						   [&ProviderId](const FEntry& E) { return E.ProviderId == ProviderId; });
	}

	std::vector<std::string> FProviderRegistry::ListProviders() const
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		std::vector<FEntry> Sorted = Entries_;
		std::stable_sort(Sorted.begin(), Sorted.end(),
						 [](const FEntry& A, const FEntry& B) { return A.Priority > B.Priority; });
		std::vector<std::string> Result;
		Result.reserve(Sorted.size());
		for (const auto& E : Sorted)
		{
			Result.push_back(E.ProviderId);
		}
		return Result;
	}

	std::shared_ptr<IService> FProviderRegistry::CreateService(const std::string& PreferredProviderId,
															   std::string& Error) const
	{
		std::vector<FEntry> Candidates;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (!PreferredProviderId.empty())
			{
				for (const auto& E : Entries_)
				{
					if (E.ProviderId == PreferredProviderId)
					{
						Candidates.push_back(E);
						break;
					}
				}
				if (Candidates.empty())
				{
					Error = "webview.provider_unavailable: provider '" + PreferredProviderId + "' is not registered";
					return nullptr;
				}
			}
			else
			{
				Candidates = Entries_;
				std::stable_sort(Candidates.begin(), Candidates.end(),
								 [](const FEntry& A, const FEntry& B) { return A.Priority > B.Priority; });
				if (Candidates.empty())
				{
					Error = "webview.provider_unavailable: no webview providers are registered";
					return nullptr;
				}
			}
		}

		std::string LastError;
		for (const auto& Candidate : Candidates)
		{
			std::string LocalErr;
			auto Svc = Candidate.Factory(Candidate.ProviderId, LocalErr);
			if (Svc)
			{
				Error.clear();
				return Svc;
			}
			if (!LocalErr.empty())
			{
				LastError = LocalErr;
			}
		}
		Error = LastError.empty() ? "webview.provider_unavailable: failed to create webview service" : LastError;
		return nullptr;
	}

	FProviderRegistry& GetGlobalProviderRegistry()
	{
		static FProviderRegistry Instance;
		return Instance;
	}
} // namespace VeroScript::WebView
