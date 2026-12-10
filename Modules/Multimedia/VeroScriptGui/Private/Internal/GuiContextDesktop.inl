// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	bool FContext::SetFileDialogServices(FFileDialogServices Services, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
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
		if (!FileDialogServices.Show(Options, RequestId, Error))
		{
			return false;
		}
		PendingFileDialogs[RequestId] = std::move(Callback);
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
		const auto Found = PendingFileDialogs.find(Result.RequestId);
		if (Found == PendingFileDialogs.end())
		{
			Error.clear();
			return true;
		}
		auto Callback = std::move(Found->second);
		PendingFileDialogs.erase(Found);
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
		if (!bResult)
		{
			std::string Ignored;
			RefreshInputServices(Ignored);
			return false;
		}
		return RefreshInputServices(Error);
	}
