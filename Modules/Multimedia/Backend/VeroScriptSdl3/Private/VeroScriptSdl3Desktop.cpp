// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptSdl3Desktop.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace VeroScript::Sdl3
{
	namespace
	{
		struct FPngClipboardPayload
		{
			std::vector<std::uint8_t> Bytes;
		};

		const void* SDLCALL OnPngClipboardData(void* UserData, const char* MimeType, size_t* Size) noexcept
		{
			auto* Payload = static_cast<FPngClipboardPayload*>(UserData);
			if (!Payload || !Size)
			{
				return nullptr;
			}
			if (MimeType && std::strcmp(MimeType, "image/png") == 0)
			{
				*Size = Payload->Bytes.size();
				return Payload->Bytes.data();
			}
			*Size = 0;
			return nullptr;
		}

		void SDLCALL OnPngClipboardCleanup(void* UserData) noexcept
		{
			delete static_cast<FPngClipboardPayload*>(UserData);
		}

		bool IsPngSignature(const std::vector<std::uint8_t>& Bytes) noexcept
		{
			static constexpr std::uint8_t Sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
			return Bytes.size() >= 8 && std::memcmp(Bytes.data(), Sig, 8) == 0;
		}

		int HexDigitValue(char Ch) noexcept
		{
			if (Ch >= '0' && Ch <= '9')
			{
				return Ch - '0';
			}
			if (Ch >= 'A' && Ch <= 'F')
			{
				return 10 + (Ch - 'A');
			}
			if (Ch >= 'a' && Ch <= 'f')
			{
				return 10 + (Ch - 'a');
			}
			return -1;
		}

		std::string PercentDecode(const std::string& Input)
		{
			std::string Out;
			Out.reserve(Input.size());
			for (std::size_t I = 0; I < Input.size(); ++I)
			{
				if (Input[I] == '%' && I + 2 < Input.size())
				{
					const int Hi = HexDigitValue(Input[I + 1]);
					const int Lo = HexDigitValue(Input[I + 2]);
					if (Hi >= 0 && Lo >= 0)
					{
						Out.push_back(static_cast<char>((Hi << 4) | Lo));
						I += 2;
						continue;
					}
				}
				Out.push_back(Input[I]);
			}
			return Out;
		}

		void PushTrayWakeEvent(const FRuntime& Runtime) noexcept
		{
			if (Runtime.WakeEventType)
			{
				SDL_Event Wake{};
				Wake.type = Runtime.WakeEventType;
				SDL_PushEvent(&Wake);
			}
		}

		struct FTrayItemCallbackData
		{
			std::uint64_t TrayId = 0;
			std::string ItemId;
			std::shared_ptr<std::atomic<bool>> bTrayOpen;
			std::weak_ptr<FTrayManager> Manager;
			std::weak_ptr<FRuntime> Runtime;
		};

		void SDLCALL OnSdlTrayEntryCallback(void* UserData, SDL_TrayEntry*) noexcept
		{
			auto* Data = static_cast<FTrayItemCallbackData*>(UserData);
			if (!Data || !Data->bTrayOpen || !Data->bTrayOpen->load())
			{
				return;
			}
			if (const auto Manager = Data->Manager.lock())
			{
				std::lock_guard<std::mutex> Lock(Manager->Mutex);
				if (Manager->bAlive.load() && Data->bTrayOpen->load())
				{
					try
					{
						Platform::FTrayActivation Activation;
						Activation.TrayId = Data->TrayId;
						Activation.ItemId = Data->ItemId;
						Activation.bIconClicked = false;
						Manager->Activations.push_back(std::move(Activation));
					}
					catch (...)
					{
					}
				}
			}
			if (const auto Runtime = Data->Runtime.lock())
			{
				PushTrayWakeEvent(*Runtime);
			}
		}

		struct FTrayRetirement final : FRetirement
		{
			void Release() noexcept override
			{
				if (Tray)
				{
					SDL_DestroyTray(Tray);
					Tray = nullptr;
				}
				Callbacks.clear();
			}
			SDL_Tray* Tray = nullptr;
			std::vector<std::unique_ptr<FTrayItemCallbackData>> Callbacks;
		};

		SDL_Surface* CreateSurfaceFromRgba(std::int32_t Width, std::int32_t Height,
										   const std::vector<std::uint8_t>& Rgba, std::string& Error)
		{
			if (Rgba.empty() && Width == 0 && Height == 0)
			{
				return nullptr;
			}
			if (Width <= 0 || Height <= 0 || Width > 1024 || Height > 1024 ||
				Rgba.size() != static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height) * 4)
			{
				Error = "platform.invalid_tray: icon dimensions or RGBA buffer size invalid";
				return nullptr;
			}
			SDL_Surface* Surface = SDL_CreateSurface(Width, Height, SDL_PIXELFORMAT_RGBA32);
			if (!Surface)
			{
				SdlError("create tray icon surface", Error);
				return nullptr;
			}
			const std::size_t RowBytes = static_cast<std::size_t>(Width) * 4;
			for (std::int32_t Row = 0; Row < Height; ++Row)
			{
				std::memcpy(static_cast<std::uint8_t*>(Surface->pixels) + static_cast<std::size_t>(Row) * Surface->pitch,
							Rgba.data() + static_cast<std::size_t>(Row) * RowBytes, RowBytes);
			}
			return Surface;
		}

		bool PopulateSdlTrayMenu(SDL_TrayMenu* Menu, const std::vector<Platform::FTrayMenuItem>& Items,
								 std::uint64_t TrayId, const std::shared_ptr<std::atomic<bool>>& bTrayOpen,
								 const std::weak_ptr<FTrayManager>& Manager, const std::weak_ptr<FRuntime>& Runtime,
								 std::vector<std::unique_ptr<FTrayItemCallbackData>>& Callbacks, std::string& Error)
		{
			for (const auto& Item : Items)
			{
				if (Item.bSeparator)
				{
					if (!SDL_InsertTrayEntryAt(Menu, -1, nullptr, SDL_TRAYENTRY_BUTTON))
					{
						return SdlError("insert tray separator", Error);
					}
					continue;
				}
				SDL_TrayEntryFlags Flags = 0;
				if (!Item.Children.empty())
				{
					Flags = SDL_TRAYENTRY_SUBMENU;
				}
				else if (Item.bCheckable)
				{
					Flags = SDL_TRAYENTRY_CHECKBOX;
					if (Item.bChecked)
					{
						Flags |= SDL_TRAYENTRY_CHECKED;
					}
				}
				else
				{
					Flags = SDL_TRAYENTRY_BUTTON;
				}
				if (!Item.bEnabled)
				{
					Flags |= SDL_TRAYENTRY_DISABLED;
				}
				SDL_TrayEntry* Entry = SDL_InsertTrayEntryAt(Menu, -1, Item.Label.c_str(), Flags);
				if (!Entry)
				{
					return SdlError("insert tray menu entry", Error);
				}
				if (!Item.Children.empty())
				{
					SDL_TrayMenu* SubMenu = SDL_CreateTraySubmenu(Entry);
					if (!SubMenu)
					{
						return SdlError("create tray submenu", Error);
					}
					if (!PopulateSdlTrayMenu(SubMenu, Item.Children, TrayId, bTrayOpen, Manager, Runtime, Callbacks,
											 Error))
					{
						return false;
					}
				}
				else if (!Item.Id.empty())
				{
					auto Payload = std::make_unique<FTrayItemCallbackData>();
					Payload->TrayId = TrayId;
					Payload->ItemId = Item.Id;
					Payload->bTrayOpen = bTrayOpen;
					Payload->Manager = Manager;
					Payload->Runtime = Runtime;
					SDL_SetTrayEntryCallback(Entry, OnSdlTrayEntryCallback, Payload.get());
					Callbacks.push_back(std::move(Payload));
				}
			}
			return true;
		}

		void ClearSdlTrayMenu(SDL_TrayMenu* Menu) noexcept
		{
			if (!Menu)
			{
				return;
			}
			int Count = 0;
			const SDL_TrayEntry** Entries = SDL_GetTrayEntries(Menu, &Count);
			if (!Entries || Count <= 0)
			{
				return;
			}
			// Remove from back to front so entry pointers stay valid.
			std::vector<SDL_TrayEntry*> Copy;
			Copy.reserve(static_cast<std::size_t>(Count));
			for (int I = 0; I < Count; ++I)
			{
				Copy.push_back(const_cast<SDL_TrayEntry*>(Entries[I]));
			}
			for (auto It = Copy.rbegin(); It != Copy.rend(); ++It)
			{
				SDL_RemoveTrayEntry(*It);
			}
		}

		class FSdlTrayIcon final : public Platform::ITrayIcon
		{
		public:
			FSdlTrayIcon(std::shared_ptr<FRuntime> InRuntime, std::shared_ptr<FTrayManager> InManager,
						 std::uint64_t InId, std::unique_ptr<FTrayRetirement> InRetirement,
						 std::shared_ptr<std::atomic<bool>> InOpen)
				: Runtime(std::move(InRuntime)), Manager(std::move(InManager)), Id(InId),
				  Retirement(std::move(InRetirement)), bOpen(std::move(InOpen))
			{
			}

			~FSdlTrayIcon() override
			{
				if (bOpen)
				{
					bOpen->store(false);
				}
				if (Retirement)
				{
					Runtime->Retire(std::move(Retirement));
				}
			}

			std::uint64_t GetId() const noexcept override
			{
				return Id;
			}

			bool IsOpen() const noexcept override
			{
				return bOpen && bOpen->load();
			}

			bool SetTooltip(const std::string& Tooltip, std::string& Error) override
			{
				if (!CheckOpen(Error))
				{
					return false;
				}
				if (Tooltip.find('\0') != std::string::npos)
				{
					Error = "platform.invalid_tray: tooltip contains NUL";
					return false;
				}
				SDL_SetTrayTooltip(Retirement->Tray, Tooltip.empty() ? nullptr : Tooltip.c_str());
				Error.clear();
				return true;
			}

			bool SetIcon(std::int32_t Width, std::int32_t Height, const std::vector<std::uint8_t>& Rgba,
						 std::string& Error) override
			{
				if (!CheckOpen(Error))
				{
					return false;
				}
				Error.clear();
				SDL_Surface* Surface = CreateSurfaceFromRgba(Width, Height, Rgba, Error);
				if (!Error.empty())
				{
					return false;
				}
				SDL_SetTrayIcon(Retirement->Tray, Surface);
				if (Surface)
				{
					SDL_DestroySurface(Surface);
				}
				Error.clear();
				return true;
			}

			bool SetMenu(const std::vector<Platform::FTrayMenuItem>& Items, std::string& Error) override
			{
				if (!CheckOpen(Error))
				{
					return false;
				}
				Platform::FTrayOptions Temp;
				Temp.MenuItems = Items;
				if (!Platform::ValidateTrayOptions(Temp, Error))
				{
					return false;
				}
				SDL_TrayMenu* Menu = SDL_GetTrayMenu(Retirement->Tray);
				if (!Menu)
				{
					Menu = SDL_CreateTrayMenu(Retirement->Tray);
					if (!Menu)
					{
						return SdlError("create tray menu", Error);
					}
				}
				ClearSdlTrayMenu(Menu);
				Retirement->Callbacks.clear();
				if (!PopulateSdlTrayMenu(Menu, Items, Id, bOpen, Manager, Runtime, Retirement->Callbacks, Error))
				{
					ClearSdlTrayMenu(Menu);
					Retirement->Callbacks.clear();
					return false;
				}
				Error.clear();
				return true;
			}

			bool Close(std::string& Error) override
			{
				if (!Runtime->CheckThread(Error))
				{
					return false;
				}
				if (bOpen)
				{
					bOpen->store(false);
				}
				if (Retirement)
				{
					auto Local = std::move(Retirement);
					Local->Release();
				}
				Error.clear();
				return true;
			}

		private:
			bool CheckOpen(std::string& Error) const
			{
				if (!Runtime->CheckThread(Error))
				{
					return false;
				}
				if (!bOpen || !bOpen->load() || !Retirement || !Retirement->Tray)
				{
					Error = "platform.closed_tray: tray icon is closed";
					return false;
				}
				return true;
			}

			std::shared_ptr<FRuntime> Runtime;
			std::shared_ptr<FTrayManager> Manager;
			std::uint64_t Id = 0;
			std::unique_ptr<FTrayRetirement> Retirement;
			std::shared_ptr<std::atomic<bool>> bOpen;
		};
	} // namespace

	bool HasSdlClipboardPng(bool& bAvailable, std::string& Error)
	{
		bAvailable = SDL_HasClipboardData("image/png");
		Error.clear();
		return true;
	}

	bool SetSdlClipboardPng(const std::vector<std::uint8_t>& PngBytes, std::string& Error)
	{
		if (PngBytes.empty() || PngBytes.size() > Platform::MaxClipboardBytes || !IsPngSignature(PngBytes))
		{
			Error = "platform.invalid_clipboard: expected valid non-empty PNG payload within size budget";
			return false;
		}
		auto Payload = std::make_unique<FPngClipboardPayload>();
		Payload->Bytes = PngBytes;
		static const char* const MimeTypes[] = {"image/png"};
		if (!SDL_SetClipboardData(OnPngClipboardData, OnPngClipboardCleanup, Payload.get(), MimeTypes, 1))
		{
			return SdlError("set clipboard PNG", Error);
		}
		Payload.release();
		Error.clear();
		return true;
	}

	bool GetSdlClipboardPng(std::vector<std::uint8_t>& PngBytes, std::string& Error)
	{
		if (!SDL_HasClipboardData("image/png"))
		{
			Error = "platform.clipboard_unavailable: clipboard does not contain PNG image data";
			return false;
		}
		size_t Size = 0;
		std::unique_ptr<void, decltype(&SDL_free)> Data(SDL_GetClipboardData("image/png", &Size), SDL_free);
		if (!Data || Size == 0)
		{
			return SdlError("get clipboard PNG", Error);
		}
		if (Size > Platform::MaxClipboardBytes)
		{
			Error = "platform.clipboard_too_large: clipboard PNG exceeds size budget";
			return false;
		}
		const auto* Raw = static_cast<const std::uint8_t*>(Data.get());
		std::vector<std::uint8_t> Copy(Raw, Raw + Size);
		PngBytes.swap(Copy);
		Error.clear();
		return true;
	}

	std::string BuildFileUri(const std::string& AbsolutePath)
	{
		std::string Normalized = AbsolutePath;
#if defined(_WIN32)
		std::replace(Normalized.begin(), Normalized.end(), '\\', '/');
#endif
		std::string Uri = "file://";
		if (Normalized.empty() || Normalized[0] != '/')
		{
			Uri.push_back('/');
		}
		static constexpr char Hex[] = "0123456789ABCDEF";
		for (std::size_t I = 0; I < Normalized.size(); ++I)
		{
			const unsigned char Ch = static_cast<unsigned char>(Normalized[I]);
			const bool bUnreserved = (Ch >= 'A' && Ch <= 'Z') || (Ch >= 'a' && Ch <= 'z') ||
									 (Ch >= '0' && Ch <= '9') || Ch == '-' || Ch == '_' || Ch == '.' || Ch == '~' ||
									 Ch == '/';
			// Preserve Windows drive colon (e.g. C:)
			const bool bDriveColon = (Ch == ':' && I == 1 && Normalized.size() >= 2 &&
									  std::isalpha(static_cast<unsigned char>(Normalized[0])));
			if (bUnreserved || bDriveColon)
			{
				Uri.push_back(static_cast<char>(Ch));
			}
			else
			{
				Uri.push_back('%');
				Uri.push_back(Hex[(Ch >> 4) & 0x0F]);
				Uri.push_back(Hex[Ch & 0x0F]);
			}
		}
		return Uri;
	}

	bool ParseFileUriList(const std::string& UriList, std::vector<std::string>& Paths)
	{
		std::vector<std::string> Parsed;
		std::size_t Pos = 0;
		while (Pos < UriList.size())
		{
			std::size_t End = UriList.find('\n', Pos);
			if (End == std::string::npos)
			{
				End = UriList.size();
			}
			std::string Line = UriList.substr(Pos, End - Pos);
			Pos = End + 1;
			if (!Line.empty() && Line.back() == '\r')
			{
				Line.pop_back();
			}
			if (Line.empty() || Line[0] == '#')
			{
				continue;
			}
			constexpr const char* Prefix = "file://";
			if (Line.rfind(Prefix, 0) == 0)
			{
				std::string PathPart = Line.substr(7);
				if (PathPart.rfind("localhost/", 0) == 0)
				{
					PathPart = PathPart.substr(9);
				}
				PathPart = PercentDecode(PathPart);
#if defined(_WIN32)
				if (PathPart.size() >= 3 && PathPart[0] == '/' &&
					std::isalpha(static_cast<unsigned char>(PathPart[1])) && PathPart[2] == ':')
				{
					PathPart.erase(PathPart.begin());
				}
#endif
				if (!PathPart.empty())
				{
					Parsed.push_back(std::move(PathPart));
				}
			}
		}
		if (Parsed.empty())
		{
			return false;
		}
		Paths.swap(Parsed);
		return true;
	}

	bool OpenLocalFileWithSdl(const std::string& Path, std::string& Error)
	{
		if (!Platform::ValidateLocalFilePath(Path, Error))
		{
			return false;
		}
		std::error_code FsError;
		const auto Target = std::filesystem::absolute(std::filesystem::u8path(Path), FsError);
		if (FsError || !std::filesystem::exists(Target, FsError) || FsError)
		{
			Error = "platform.path_not_found: target local path does not exist";
			return false;
		}
		const auto Utf8Bytes = Target.u8string();
		const std::string AbsoluteUtf8(reinterpret_cast<const char*>(Utf8Bytes.data()), Utf8Bytes.size());
		const std::string Uri = BuildFileUri(AbsoluteUtf8);
		if (!SDL_OpenURL(Uri.c_str()))
		{
			return SdlError("open local file", Error);
		}
		Error.clear();
		return true;
	}

	std::shared_ptr<Platform::ITrayIcon> CreateSdlTrayIcon(
		const std::shared_ptr<FRuntime>& Runtime, const std::shared_ptr<FTrayManager>& Manager,
		const Platform::FTrayOptions& Options, std::string& Error)
	{
		if (!Runtime->CheckThread(Error) || !Platform::ValidateTrayOptions(Options, Error))
		{
			return {};
		}
		Error.clear();
		SDL_Surface* IconSurface = CreateSurfaceFromRgba(Options.IconWidth, Options.IconHeight, Options.IconRgba, Error);
		if (!Error.empty())
		{
			return {};
		}
		SDL_Tray* NativeTray = SDL_CreateTray(IconSurface, Options.Tooltip.empty() ? nullptr : Options.Tooltip.c_str());
		if (IconSurface)
		{
			SDL_DestroySurface(IconSurface);
		}
		if (!NativeTray)
		{
			SdlError("create system tray icon", Error);
			return {};
		}

		std::uint64_t TrayId = 0;
		{
			std::lock_guard<std::mutex> Lock(Manager->Mutex);
			TrayId = Manager->NextTrayId++;
		}
		auto bOpen = std::make_shared<std::atomic<bool>>(true);
		auto Retirement = std::make_unique<FTrayRetirement>();
		Retirement->Runtime = Runtime;
		Retirement->Tray = NativeTray;

		if (!Options.MenuItems.empty())
		{
			SDL_TrayMenu* Menu = SDL_CreateTrayMenu(NativeTray);
			if (!Menu)
			{
				Retirement->Release();
				SdlError("create tray menu", Error);
				return {};
			}
			if (!PopulateSdlTrayMenu(Menu, Options.MenuItems, TrayId, bOpen, Manager, Runtime, Retirement->Callbacks,
									 Error))
			{
				Retirement->Release();
				return {};
			}
		}

		Error.clear();
		return std::make_shared<FSdlTrayIcon>(Runtime, Manager, TrayId, std::move(Retirement), std::move(bOpen));
	}
} // namespace VeroScript::Sdl3
