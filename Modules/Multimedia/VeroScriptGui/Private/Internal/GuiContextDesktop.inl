// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	std::uint64_t FContext::GetFileDialogProviderGeneration() const noexcept
	{
		return Thread == std::this_thread::get_id() ? FileDialogProviderGeneration : 0;
	}

	bool FContext::SetFileDialogServices(FFileDialogServices Services, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (!PendingFileDialogs.empty())
		{
			// Replacing an active provider while requests are pending requires either
			// clearing the provider or supplying a distinct non-zero provider generation
			// so late completions from the previous provider cannot collide with new IDs.
			if (Services.Show &&
			    (Services.ProviderGeneration == 0 || Services.ProviderGeneration == FileDialogProviderGeneration))
			{
				Error = "gui.file_dialog_busy: cannot replace file dialog services while requests are pending without a distinct provider generation";
				return false;
			}
			if (FileDialogServices.CancelAll)
			{
				const auto CancelFn = FileDialogServices.CancelAll;
				bool bCancelled = false;
				try
				{
					bCancelled = CancelFn(Error);
				}
				catch (const std::exception& Exception)
				{
					Error = std::string("gui.callback_exception: ") + Exception.what();
					return false;
				}
				catch (...)
				{
					Error = "gui.callback_exception";
					return false;
				}
				if (!bCancelled)
				{
					if (Error.empty())
					{
						Error = "gui.file_dialog_cancel_failed";
					}
					return false;
				}
				if (!IsOpen() || !Backend)
				{
					Error = "gui.context_closed";
					return false;
				}
			}
			PendingFileDialogs.clear();
		}

		if (Services.ProviderGeneration != 0)
		{
			FileDialogProviderGeneration = Services.ProviderGeneration;
			if (NextFileDialogProviderGeneration <= FileDialogProviderGeneration)
			{
				NextFileDialogProviderGeneration = FileDialogProviderGeneration + 1;
			}
			bRequireFileDialogProviderGeneration = true;
		}
		else
		{
			FileDialogProviderGeneration = NextFileDialogProviderGeneration++;
			bRequireFileDialogProviderGeneration = false;
		}
		FileDialogServices = std::move(Services);
		Error.clear();
		return true;
	}

	bool FContext::ShowFileDialog(const Platform::FFileDialogOptions& Options, FFileDialogCallback Callback,
	    std::uint64_t& RequestId, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		RequestId = 0;
		if (!Check(Error) || !Platform::ValidateFileDialogOptions(Options, Error))
		{
			return false;
		}
		if (!Callback)
		{
			Error = "gui.empty_callback";
			return false;
		}
		if (!FileDialogServices.Show)
		{
			Platform::FFileDialogResult Unavailable;
			Unavailable.RequestId = 0;
			Unavailable.WindowId = WindowId;
			Unavailable.ProviderGeneration = FileDialogProviderGeneration;
			Unavailable.Kind = Options.Kind;
			Unavailable.Status = Platform::EFileDialogStatus::Unavailable;
			Unavailable.Error = "gui.file_dialog_unavailable";
			try
			{
				Callback(Unavailable);
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.callback_exception: ") + Exception.what();
				return false;
			}
			catch (...)
			{
				Error = "gui.callback_exception";
				return false;
			}
			Error.clear();
			return true;
		}
		const auto ShowFn = FileDialogServices.Show;
		const std::uint64_t ActiveGeneration = FileDialogProviderGeneration;
		const std::uint64_t BoundWindowId = WindowId;
		const Platform::EFileDialogKind Kind = Options.Kind;
		bool bShown = false;
		try
		{
			bShown = ShowFn(Options, RequestId, Error);
		}
		catch (const std::exception& Exception)
		{
			RequestId = 0;
			Error = std::string("gui.callback_exception: ") + Exception.what();
			return false;
		}
		catch (...)
		{
			RequestId = 0;
			Error = "gui.callback_exception";
			return false;
		}
		if (!bShown)
		{
			RequestId = 0;
			return false;
		}
		if (!IsOpen() || !Backend)
		{
			RequestId = 0;
			Error = "gui.context_closed";
			return false;
		}
		if (FileDialogProviderGeneration != ActiveGeneration)
		{
			RequestId = 0;
			Error = "gui.file_dialog_provider_changed";
			return false;
		}
		if (WindowId != BoundWindowId)
		{
			RequestId = 0;
			Error = "gui.file_dialog_window_changed";
			return false;
		}
		if (RequestId == 0)
		{
			Error = "gui.invalid_file_dialog_request";
			return false;
		}
		const bool bDuplicate = std::any_of(PendingFileDialogs.begin(), PendingFileDialogs.end(),
		    [ActiveGeneration, RequestId](const auto& Entry)
		{
			return Entry.first.ProviderGeneration == ActiveGeneration && Entry.first.RequestId == RequestId;
		});
		if (bDuplicate)
		{
			RequestId = 0;
			Error = "gui.duplicate_file_dialog_request";
			return false;
		}
		PendingFileDialogs.emplace(FFileDialogRequestKey{ActiveGeneration, BoundWindowId, Kind, RequestId},
		    std::move(Callback));
		Error.clear();
		return true;
	}

	bool FContext::CompleteFileDialog(const Platform::FFileDialogResult& Result, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (Result.RequestId == 0)
		{
			Error.clear();
			return true;
		}
		std::uint64_t EffectiveGeneration = 0;
		if (Result.ProviderGeneration != 0)
		{
			if (Result.ProviderGeneration != FileDialogProviderGeneration)
			{
				Error.clear();
				return true;
			}
			EffectiveGeneration = Result.ProviderGeneration;
		}
		else
		{
			if (bRequireFileDialogProviderGeneration)
			{
				Error.clear();
				return true;
			}
			EffectiveGeneration = FileDialogProviderGeneration;
		}
		const FFileDialogRequestKey Key{EffectiveGeneration, Result.WindowId, Result.Kind, Result.RequestId};
		const auto Found = PendingFileDialogs.find(Key);
		if (Found == PendingFileDialogs.end())
		{
			Error.clear();
			return true;
		}
		auto Callback = std::move(Found->second);
		PendingFileDialogs.erase(Found);
		RequestFrame();
		bool bResult = true;
		try
		{
			Callback(Result);
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.callback_exception: ") + Exception.what();
			bResult = false;
		}
		catch (...)
		{
			Error = "gui.callback_exception";
			bResult = false;
		}
		if (!IsOpen() || !Backend)
		{
			return bResult;
		}
		if (!bResult)
		{
			std::string Ignored;
			RefreshInputServices(Ignored);
			return false;
		}
		return RefreshInputServices(Error);
	}

	bool FContext::SetDesktopServices(FDesktopServices Services, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		DesktopServices = std::move(Services);
		if (const auto Platform = DesktopServices.Platform.lock())
		{
			const auto Caps = Platform->GetCapabilities();
			if (Caps.bSystemTheme)
			{
				std::string Ignored;
				Platform::ESystemTheme Queried = Platform::ESystemTheme::Unknown;
				if (Platform->GetSystemTheme(Queried, Ignored))
				{
					CachedSystemTheme = Queried;
				}
			}
			if (Caps.bAccessibilityPreferences)
			{
				std::string Ignored;
				Platform::FAccessibilityPreferences Prefs;
				if (Platform->GetAccessibilityPreferences(Prefs, Ignored))
				{
					CachedAccessibilityPreferences = Prefs;
				}
			}
		}
		Error.clear();
		return true;
	}

	bool FContext::HasClipboardFormat(Platform::EClipboardFormat Format, bool& bAvailable, std::string& Error) const
	{
		bAvailable = false;
		if (!Check(Error))
		{
			return false;
		}
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform)
		{
			Error = "gui.service_unavailable: platform";
			return false;
		}
		const auto Caps = Platform->GetCapabilities();
		if ((Format == Platform::EClipboardFormat::Text && !Caps.bClipboard) ||
		    (Format == Platform::EClipboardFormat::PngImage && !Caps.bClipboardPng) ||
		    (Format == Platform::EClipboardFormat::FilePaths && !Caps.bClipboardFiles))
		{
			bAvailable = false;
			Error.clear();
			return true;
		}
		return Platform->HasClipboardFormat(Format, bAvailable, Error);
	}

	bool FContext::SetClipboardPng(const std::vector<std::uint8_t>& PngBytes, std::string& Error)
	{
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bClipboardPng)
		{
			Error = "gui.service_unavailable: clipboard_png";
			return false;
		}
		return Platform->SetClipboardPng(PngBytes, Error);
	}

	bool FContext::GetClipboardPng(std::vector<std::uint8_t>& PngBytes, std::string& Error) const
	{
		PngBytes.clear();
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bClipboardPng)
		{
			Error = "gui.service_unavailable: clipboard_png";
			return false;
		}
		return Platform->GetClipboardPng(PngBytes, Error);
	}

	bool FContext::SetClipboardFiles(const std::vector<std::string>& Paths, std::string& Error)
	{
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bClipboardFiles)
		{
			Error = "gui.service_unavailable: clipboard_files";
			return false;
		}
		return Platform->SetClipboardFiles(Paths, Error);
	}

	bool FContext::GetClipboardFiles(std::vector<std::string>& Paths, std::string& Error) const
	{
		Paths.clear();
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bClipboardFiles)
		{
			Error = "gui.service_unavailable: clipboard_files";
			return false;
		}
		return Platform->GetClipboardFiles(Paths, Error);
	}

	bool FContext::GetWindowState(Platform::EWindowState& Result, std::string& Error) const
	{
		Result = Platform::EWindowState::Normal;
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		const auto Window = DesktopServices.Window.lock();
		if (!Platform || !Window || !Window->IsOpen() || !Platform->GetCapabilities().bWindowState)
		{
			Error = "gui.service_unavailable: window_state";
			return false;
		}
		return Window->GetWindowState(Result, Error);
	}

	bool FContext::MaximizeWindow(std::string& Error)
	{
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		const auto Window = DesktopServices.Window.lock();
		if (!Platform || !Window || !Window->IsOpen() || !Platform->GetCapabilities().bWindowState)
		{
			Error = "gui.service_unavailable: window_state";
			return false;
		}
		return Window->Maximize(Error);
	}

	bool FContext::RestoreWindow(std::string& Error)
	{
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		const auto Window = DesktopServices.Window.lock();
		if (!Platform || !Window || !Window->IsOpen() || !Platform->GetCapabilities().bWindowState)
		{
			Error = "gui.service_unavailable: window_state";
			return false;
		}
		return Window->Restore(Error);
	}

	bool FContext::SetWindowFullscreen(bool bFullscreen, std::string& Error)
	{
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		const auto Window = DesktopServices.Window.lock();
		if (!Platform || !Window || !Window->IsOpen() || !Platform->GetCapabilities().bWindowState)
		{
			Error = "gui.service_unavailable: window_state";
			return false;
		}
		return Window->SetFullscreen(bFullscreen, Error);
	}

	bool FContext::GetDisplayScale(double& Scale, std::string& Error) const
	{
		Scale = Viewport.DisplayScale;
		if (!Check(Error)) return false;
		const auto Window = DesktopServices.Window.lock();
		if (Window && Window->IsOpen())
		{
			std::string QueryError;
			if (Window->GetDisplayScale(Scale, QueryError))
			{
				Error.clear();
				return true;
			}
		}
		Scale = Viewport.DisplayScale;
		Error.clear();
		return true;
	}

	bool FContext::GetSystemTheme(Platform::ESystemTheme& Result, std::string& Error) const
	{
		Result = Platform::ESystemTheme::Unknown;
		if (!Check(Error)) return false;
		if (SystemThemeOverride)
		{
			Result = *SystemThemeOverride;
			Error.clear();
			return true;
		}
		const auto Platform = DesktopServices.Platform.lock();
		if (Platform && Platform->GetCapabilities().bSystemTheme)
		{
			if (Platform->GetSystemTheme(Result, Error))
			{
				return true;
			}
			return false;
		}
		Result = CachedSystemTheme;
		Error.clear();
		return true;
	}

	bool FContext::SetSystemThemeOverride(std::optional<Platform::ESystemTheme> Override, std::string& Error)
	{
		if (!Check(Error)) return false;
		SystemThemeOverride = Override;
		bDirty = true;
		RequestFrame();
		Error.clear();
		return true;
	}

	bool FContext::GetAccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string& Error) const
	{
		Result = {};
		if (!Check(Error)) return false;
		if (AccessibilityPreferencesOverride)
		{
			Result = *AccessibilityPreferencesOverride;
			Error.clear();
			return true;
		}
		const auto Platform = DesktopServices.Platform.lock();
		if (Platform && Platform->GetCapabilities().bAccessibilityPreferences)
		{
			return Platform->GetAccessibilityPreferences(Result, Error);
		}
		Result = CachedAccessibilityPreferences;
		Error.clear();
		return true;
	}

	bool FContext::SetAccessibilityPreferencesOverride(
	    std::optional<Platform::FAccessibilityPreferences> Override, std::string& Error)
	{
		if (!Check(Error)) return false;
		AccessibilityPreferencesOverride = Override;
		bDirty = true;
		RequestFrame();
		Error.clear();
		return true;
	}

	bool FContext::IsReducedMotionEnabled() const noexcept
	{
		if (Thread != std::this_thread::get_id() || !IsOpen()) return false;
		if (AccessibilityPreferencesOverride)
		{
			return AccessibilityPreferencesOverride->bReducedMotion;
		}
		if (const auto Platform = DesktopServices.Platform.lock();
		    Platform && Platform->GetCapabilities().bAccessibilityPreferences)
		{
			Platform::FAccessibilityPreferences Prefs;
			std::string Ignored;
			if (Platform->GetAccessibilityPreferences(Prefs, Ignored))
			{
				return Prefs.bReducedMotion;
			}
		}
		return CachedAccessibilityPreferences.bReducedMotion;
	}

	bool FContext::IsHighContrastEnabled() const noexcept
	{
		if (Thread != std::this_thread::get_id() || !IsOpen()) return false;
		if (AccessibilityPreferencesOverride)
		{
			return AccessibilityPreferencesOverride->bHighContrast;
		}
		if (const auto Platform = DesktopServices.Platform.lock();
		    Platform && Platform->GetCapabilities().bAccessibilityPreferences)
		{
			Platform::FAccessibilityPreferences Prefs;
			std::string Ignored;
			if (Platform->GetAccessibilityPreferences(Prefs, Ignored))
			{
				return Prefs.bHighContrast;
			}
		}
		return CachedAccessibilityPreferences.bHighContrast;
	}

	bool FContext::OpenLocalFile(const std::string& Path, std::string& Error)
	{
		if (!Check(Error) || !Platform::ValidateLocalFilePath(Path, Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bOpenLocalFile)
		{
			Error = "gui.service_unavailable: open_local_file";
			return false;
		}
		return Platform->OpenLocalFile(Path, Error);
	}

	bool FContext::RevealLocalFile(const std::string& Path, std::string& Error)
	{
		if (!Check(Error) || !Platform::ValidateLocalFilePath(Path, Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bRevealLocalFile)
		{
			Error = "gui.service_unavailable: reveal_local_file";
			return false;
		}
		return Platform->RevealLocalFile(Path, Error);
	}

	bool FContext::GetSupportedPrintFormats(std::vector<std::string>& Extensions, std::string& Error) const
	{
		Extensions.clear();
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bPrintFile)
		{
			Error = "gui.service_unavailable: print_file";
			return false;
		}
		return Platform->GetSupportedPrintFormats(Extensions, Error);
	}

	bool FContext::PrintFile(const std::string& Path, const Platform::FPrintOptions& Options,
	    Platform::FPrintResult& Result, std::string& Error)
	{
		Result = {};
		if (!Check(Error)) return false;
		Platform::FPrintOptions Effective = Options;
		if (!Effective.WindowId)
		{
			Effective.WindowId = WindowId;
		}
		if (!Platform::ValidatePrintOptions(Path, Effective, Error))
		{
			return false;
		}
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bPrintFile)
		{
			Result.Status = Platform::EPrintStatus::Unavailable;
			Result.Error = "gui.service_unavailable: print_file";
			Error = Result.Error;
			return false;
		}
		return Platform->PrintFile(Path, Effective, Result, Error);
	}

	bool FContext::CreateTrayIcon(const Platform::FTrayOptions& Options, FTrayCallback Callback,
	    std::shared_ptr<Platform::ITrayIcon>& OutTray, std::string& Error)
	{
		OutTray.reset();
		if (!Check(Error) || !Platform::ValidateTrayOptions(Options, Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bSystemTray)
		{
			Error = "gui.service_unavailable: system_tray";
			return false;
		}
		auto Tray = Platform->CreateTrayIcon(Options, Error);
		if (!Tray)
		{
			if (Error.empty()) Error = "gui.tray_creation_failed";
			return false;
		}
		if (Callback)
		{
			TrayCallbacks[Tray->GetId()] = std::move(Callback);
		}
		OutTray = std::move(Tray);
		Error.clear();
		return true;
	}

	bool FContext::DispatchTrayActivation(const Platform::FTrayActivation& Activation, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error)) return false;
		const auto Found = TrayCallbacks.find(Activation.TrayId);
		if (Found != TrayCallbacks.end() && Found->second)
		{
			const auto Callback = Found->second;
			try
			{
				Callback(Activation);
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.callback_exception: ") + Exception.what();
				return false;
			}
			catch (...)
			{
				Error = "gui.callback_exception";
				return false;
			}
		}
		else if (!Activation.ItemId.empty())
		{
			std::string CommandError;
			ExecuteCommand(Activation.ItemId, CommandError);
		}
		RequestFrame();
		Error.clear();
		return true;
	}

	bool FContext::SetNativeMenuBar(const std::vector<Platform::FMenuItem>& Items, FMenuCallback Callback,
	    std::string& Error)
	{
		if (!Check(Error) || !Platform::ValidateMenuItems(Items, Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		const auto Window = DesktopServices.Window.lock();
		if (!Platform || !Window || !Window->IsOpen() || !Platform->GetCapabilities().bNativeMenuBar)
		{
			Error = "gui.service_unavailable: native_menu_bar";
			return false;
		}
		if (!Window->SetMenuBar(Items, Error))
		{
			return false;
		}
		MenuCallback = std::move(Callback);
		Error.clear();
		return true;
	}

	bool FContext::ClearNativeMenuBar(std::string& Error)
	{
		if (!Check(Error)) return false;
		const auto Platform = DesktopServices.Platform.lock();
		const auto Window = DesktopServices.Window.lock();
		MenuCallback = {};
		if (!Platform || !Window || !Window->IsOpen() || !Platform->GetCapabilities().bNativeMenuBar)
		{
			Error = "gui.service_unavailable: native_menu_bar";
			return false;
		}
		return Window->ClearMenuBar(Error);
	}

	bool FContext::DispatchMenuActivation(const Platform::FMenuActivation& Activation, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error)) return false;
		if (Activation.WindowId && WindowId && Activation.WindowId != WindowId)
		{
			Error.clear();
			return true;
		}
		if (MenuCallback)
		{
			const auto Callback = MenuCallback;
			try
			{
				Callback(Activation);
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.callback_exception: ") + Exception.what();
				return false;
			}
			catch (...)
			{
				Error = "gui.callback_exception";
				return false;
			}
		}
		else if (!Activation.ItemId.empty())
		{
			if (!ExecuteCommand(Activation.ItemId, Error))
			{
				return false;
			}
		}
		RequestFrame();
		Error.clear();
		return true;
	}

	bool FContext::ShowNotification(const Platform::FNotificationOptions& Options, FNotificationCallback Callback,
	    std::uint64_t& NotificationId, std::string& Error)
	{
		NotificationId = 0;
		if (!Check(Error)) return false;
		Platform::FNotificationOptions Effective = Options;
		if (!Effective.WindowId)
		{
			Effective.WindowId = WindowId;
		}
		if (!Platform::ValidateNotificationOptions(Effective, Error))
		{
			return false;
		}
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bNotifications)
		{
			Error = "gui.service_unavailable: notifications";
			return false;
		}
		if (!Platform->ShowNotification(Effective, NotificationId, Error))
		{
			NotificationId = 0;
			return false;
		}
		if (Callback && NotificationId != 0)
		{
			NotificationCallbacks[NotificationId] = std::move(Callback);
		}
		Error.clear();
		return true;
	}

	bool FContext::DismissNotification(std::uint64_t NotificationId, std::string& Error)
	{
		if (!Check(Error)) return false;
		NotificationCallbacks.erase(NotificationId);
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bNotifications)
		{
			Error = "gui.service_unavailable: notifications";
			return false;
		}
		return Platform->DismissNotification(NotificationId, Error);
	}

	bool FContext::DispatchNotificationActivation(const Platform::FNotificationActivation& Activation,
	    std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error)) return false;
		if (Activation.WindowId && WindowId && Activation.WindowId != WindowId)
		{
			Error.clear();
			return true;
		}
		const auto Found = NotificationCallbacks.find(Activation.NotificationId);
		if (Found != NotificationCallbacks.end())
		{
			auto Callback = std::move(Found->second);
			NotificationCallbacks.erase(Found);
			if (Callback)
			{
				try
				{
					Callback(Activation);
				}
				catch (const std::exception& Exception)
				{
					Error = std::string("gui.callback_exception: ") + Exception.what();
					return false;
				}
				catch (...)
				{
					Error = "gui.callback_exception";
					return false;
				}
			}
		}
		RequestFrame();
		Error.clear();
		return true;
	}

	bool FContext::StartFileDragOut(const std::vector<std::string>& Paths, std::uint32_t AllowedEffects,
	    Platform::FFileDragOutResult& Result, std::string& Error)
	{
		Result = {};
		if (!Check(Error)) return false;
		if (bUpdating || bDraining || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		if (Paths.empty())
		{
			Error = "gui.invalid_file_drag_paths";
			return false;
		}
		for (const auto& Path : Paths)
		{
			if (!Platform::ValidateLocalFilePath(Path, Error))
			{
				return false;
			}
		}
		const auto Platform = DesktopServices.Platform.lock();
		if (!Platform || !Platform->GetCapabilities().bFileDragOut)
		{
			Result.Error = "gui.service_unavailable: file_drag_out";
			Error = Result.Error;
			return false;
		}
		return Platform->StartFileDragOut(WindowId, Paths, AllowedEffects, Result, Error);
	}
