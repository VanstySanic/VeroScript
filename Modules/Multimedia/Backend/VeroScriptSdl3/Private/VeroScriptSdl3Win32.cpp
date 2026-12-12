// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptSdl3Win32.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <objidl.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <unordered_map>

namespace VeroScript::Sdl3
{
	namespace
	{
		bool Utf8ToWide(const std::string& Input, std::wstring& Output)
		{
			if (Input.empty())
			{
				Output.clear();
				return true;
			}
			const int Required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Input.data(),
													 static_cast<int>(Input.size()), nullptr, 0);
			if (Required <= 0)
			{
				return false;
			}
			Output.resize(static_cast<std::size_t>(Required));
			return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Input.data(), static_cast<int>(Input.size()),
									   Output.data(), Required) == Required;
		}

		bool WideToUtf8(const wchar_t* Input, std::size_t Length, std::string& Output)
		{
			if (!Input || Length == 0)
			{
				Output.clear();
				return true;
			}
			const int Required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Input, static_cast<int>(Length),
													 nullptr, 0, nullptr, nullptr);
			if (Required <= 0)
			{
				return false;
			}
			Output.resize(static_cast<std::size_t>(Required));
			return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Input, static_cast<int>(Length), Output.data(),
									   Required, nullptr, nullptr) == Required;
		}

		bool OpenClipboardWithRetry()
		{
			for (int Attempt = 0; Attempt < 5; ++Attempt)
			{
				if (OpenClipboard(nullptr))
				{
					return true;
				}
				Sleep(1);
			}
			return false;
		}

		HGLOBAL BuildHDropGlobal(const std::vector<std::wstring>& WidePaths)
		{
			std::size_t Chars = 1; // Final double-NUL terminator
			for (const auto& Path : WidePaths)
			{
				Chars += Path.size() + 1;
			}
			const std::size_t TotalBytes = sizeof(DROPFILES) + Chars * sizeof(wchar_t);
			HGLOBAL Memory = GlobalAlloc(GHND, TotalBytes);
			if (!Memory)
			{
				return nullptr;
			}
			void* Locked = GlobalLock(Memory);
			if (!Locked)
			{
				GlobalFree(Memory);
				return nullptr;
			}
			auto* Drop = static_cast<DROPFILES*>(Locked);
			Drop->pFiles = sizeof(DROPFILES);
			Drop->pt.x = 0;
			Drop->pt.y = 0;
			Drop->fNC = FALSE;
			Drop->fWide = TRUE;

			auto* Dest = reinterpret_cast<wchar_t*>(static_cast<std::uint8_t*>(Locked) + sizeof(DROPFILES));
			for (const auto& Path : WidePaths)
			{
				std::memcpy(Dest, Path.data(), Path.size() * sizeof(wchar_t));
				Dest += Path.size();
				*Dest++ = L'\0';
			}
			*Dest = L'\0';
			GlobalUnlock(Memory);
			return Memory;
		}

		constexpr UINT_PTR MenuSubclassId = 0x56534D45u; // 'VSME'
		constexpr UINT MenuCommandBase = 40001u;
		constexpr UINT NotificationCallbackMessage = WM_APP + 0x241u;
		constexpr UINT NotificationIconUid = 0x56534E54u; // 'VSNT'
		constexpr wchar_t NotificationWindowClass[] = L"VeroScriptSdl3NotificationHost";

		HWND GetWindowHwnd(SDL_Window* NativeWindow) noexcept
		{
			if (!NativeWindow)
			{
				return nullptr;
			}
			const SDL_PropertiesID Props = SDL_GetWindowProperties(NativeWindow);
			if (!Props)
			{
				return nullptr;
			}
			return static_cast<HWND>(SDL_GetPointerProperty(Props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
		}

		class FFileDropEnumFormatEtc final : public IEnumFORMATETC
		{
		public:
			explicit FFileDropEnumFormatEtc(ULONG InIndex = 0) : RefCount(1), Index(InIndex)
			{
			}

			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Riid, void** Out) override
			{
				if (!Out)
				{
					return E_POINTER;
				}
				if (Riid == IID_IUnknown || Riid == IID_IEnumFORMATETC)
				{
					*Out = static_cast<IEnumFORMATETC*>(this);
					AddRef();
					return S_OK;
				}
				*Out = nullptr;
				return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return static_cast<ULONG>(RefCount.fetch_add(1) + 1);
			}
			ULONG STDMETHODCALLTYPE Release() override
			{
				const ULONG Remaining = static_cast<ULONG>(RefCount.fetch_sub(1) - 1);
				if (Remaining == 0)
				{
					delete this;
				}
				return Remaining;
			}
			HRESULT STDMETHODCALLTYPE Next(ULONG Celt, FORMATETC* Rgelt, ULONG* Fetched) override
			{
				if (!Rgelt)
				{
					return E_POINTER;
				}
				ULONG Count = 0;
				if (Index == 0 && Celt > 0)
				{
					Rgelt[0].cfFormat = CF_HDROP;
					Rgelt[0].ptd = nullptr;
					Rgelt[0].dwAspect = DVASPECT_CONTENT;
					Rgelt[0].lindex = -1;
					Rgelt[0].tymed = TYMED_HGLOBAL;
					Index = 1;
					Count = 1;
				}
				if (Fetched)
				{
					*Fetched = Count;
				}
				return Count == Celt ? S_OK : S_FALSE;
			}
			HRESULT STDMETHODCALLTYPE Skip(ULONG Celt) override
			{
				Index = (std::min<ULONG>)(1, Index + Celt);
				return Index <= 1 && Celt <= 1 ? S_OK : S_FALSE;
			}
			HRESULT STDMETHODCALLTYPE Reset() override
			{
				Index = 0;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE Clone(IEnumFORMATETC** Out) override
			{
				if (!Out)
				{
					return E_POINTER;
				}
				*Out = new FFileDropEnumFormatEtc(Index);
				return S_OK;
			}

		private:
			std::atomic<LONG> RefCount;
			ULONG Index;
		};

		class FFileDropDataObject final : public IDataObject
		{
		public:
			explicit FFileDropDataObject(std::vector<std::wstring> InPaths)
				: RefCount(1), WidePaths(std::move(InPaths))
			{
			}

			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Riid, void** Out) override
			{
				if (!Out)
				{
					return E_POINTER;
				}
				if (Riid == IID_IUnknown || Riid == IID_IDataObject)
				{
					*Out = static_cast<IDataObject*>(this);
					AddRef();
					return S_OK;
				}
				*Out = nullptr;
				return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return static_cast<ULONG>(RefCount.fetch_add(1) + 1);
			}
			ULONG STDMETHODCALLTYPE Release() override
			{
				const ULONG Remaining = static_cast<ULONG>(RefCount.fetch_sub(1) - 1);
				if (Remaining == 0)
				{
					delete this;
				}
				return Remaining;
			}
			HRESULT STDMETHODCALLTYPE GetData(FORMATETC* Format, STGMEDIUM* Medium) override
			{
				if (!Format || !Medium)
				{
					return E_POINTER;
				}
				if (Format->cfFormat != CF_HDROP || (Format->tymed & TYMED_HGLOBAL) == 0 ||
					Format->dwAspect != DVASPECT_CONTENT)
				{
					return DV_E_FORMATETC;
				}
				HGLOBAL Memory = BuildHDropGlobal(WidePaths);
				if (!Memory)
				{
					return E_OUTOFMEMORY;
				}
				Medium->tymed = TYMED_HGLOBAL;
				Medium->hGlobal = Memory;
				Medium->pUnkForRelease = nullptr;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override
			{
				return DATA_E_FORMATETC;
			}
			HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* Format) override
			{
				if (!Format)
				{
					return E_POINTER;
				}
				return (Format->cfFormat == CF_HDROP && (Format->tymed & TYMED_HGLOBAL) != 0 &&
						Format->dwAspect == DVASPECT_CONTENT)
					? S_OK
					: DV_E_FORMATETC;
			}
			HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC* In, FORMATETC* Out) override
			{
				if (!Out)
				{
					return E_POINTER;
				}
				if (In)
				{
					*Out = *In;
				}
				Out->ptd = nullptr;
				return DATA_S_SAMEFORMATETC;
			}
			HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override
			{
				return E_NOTIMPL;
			}
			HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD Direction, IEnumFORMATETC** Out) override
			{
				if (!Out)
				{
					return E_POINTER;
				}
				if (Direction != DATADIR_GET)
				{
					*Out = nullptr;
					return E_NOTIMPL;
				}
				*Out = new FFileDropEnumFormatEtc();
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override
			{
				return OLE_E_ADVISENOTSUPPORTED;
			}
			HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override
			{
				return OLE_E_ADVISENOTSUPPORTED;
			}
			HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override
			{
				return OLE_E_ADVISENOTSUPPORTED;
			}

		private:
			std::atomic<LONG> RefCount;
			std::vector<std::wstring> WidePaths;
		};

		class FFileDropSource final : public IDropSource
		{
		public:
			FFileDropSource() : RefCount(1)
			{
			}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Riid, void** Out) override
			{
				if (!Out)
				{
					return E_POINTER;
				}
				if (Riid == IID_IUnknown || Riid == IID_IDropSource)
				{
					*Out = static_cast<IDropSource*>(this);
					AddRef();
					return S_OK;
				}
				*Out = nullptr;
				return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return static_cast<ULONG>(RefCount.fetch_add(1) + 1);
			}
			ULONG STDMETHODCALLTYPE Release() override
			{
				const ULONG Remaining = static_cast<ULONG>(RefCount.fetch_sub(1) - 1);
				if (Remaining == 0)
				{
					delete this;
				}
				return Remaining;
			}
			HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL bEscapePressed, DWORD KeyState) override
			{
				if (bEscapePressed)
				{
					return DRAGDROP_S_CANCEL;
				}
				if ((KeyState & (MK_LBUTTON | MK_RBUTTON)) == 0)
				{
					return DRAGDROP_S_DROP;
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override
			{
				return DRAGDROP_S_USEDEFAULTCURSORS;
			}

		private:
			std::atomic<LONG> RefCount;
		};
	} // namespace

	class FWin32MenuBar final
	{
	public:
		HWND Hwnd = nullptr;
		HMENU Menu = nullptr;
		std::uint64_t WindowId = 0;
		bool bSubclassed = false;
		std::unordered_map<UINT, std::string> CommandIds;
		std::function<void(std::uint64_t, const std::string&)> OnActivate;

		static LRESULT CALLBACK SubclassProc(HWND Hwnd, UINT Msg, WPARAM WParam, LPARAM LParam, UINT_PTR SubclassId,
											 DWORD_PTR RefData)
		{
			auto* Self = reinterpret_cast<FWin32MenuBar*>(RefData);
			if (Self)
			{
				if (Msg == WM_COMMAND && HIWORD(WParam) == 0)
				{
					const UINT CommandId = LOWORD(WParam);
					const auto Found = Self->CommandIds.find(CommandId);
					if (Found != Self->CommandIds.end())
					{
						if (Self->OnActivate)
						{
							try
							{
								Self->OnActivate(Self->WindowId, Found->second);
							}
							catch (...)
							{
							}
						}
						return 0;
					}
				}
				else if (Msg == WM_NCDESTROY)
				{
					RemoveWindowSubclass(Hwnd, SubclassProc, SubclassId);
					Self->bSubclassed = false;
					Self->Hwnd = nullptr;
				}
			}
			return DefSubclassProc(Hwnd, Msg, WParam, LParam);
		}
	};

	namespace
	{
		bool PopulateWin32Menu(HMENU Target, const std::vector<Platform::FMenuItem>& Items, UINT& NextCommandId,
							   std::unordered_map<UINT, std::string>& CommandIds, std::string& Error)
		{
			for (const auto& Item : Items)
			{
				if (Item.bSeparator)
				{
					if (!AppendMenuW(Target, MF_SEPARATOR, 0, nullptr))
					{
						Error = "sdl3.menu_failed: failed to append menu separator";
						return false;
					}
					continue;
				}
				std::string DisplayLabel = Item.Label;
				if (!Item.Accelerator.empty())
				{
					DisplayLabel.push_back('\t');
					DisplayLabel.append(Item.Accelerator);
				}
				std::wstring WideLabel;
				if (!Utf8ToWide(DisplayLabel, WideLabel))
				{
					Error = "platform.invalid_menu: menu label is not valid UTF-8";
					return false;
				}
				UINT Flags = MF_STRING;
				if (!Item.bEnabled)
				{
					Flags |= MF_GRAYED;
				}
				if (Item.bCheckable && Item.bChecked)
				{
					Flags |= MF_CHECKED;
				}
				if (!Item.Children.empty())
				{
					HMENU SubMenu = CreatePopupMenu();
					if (!SubMenu)
					{
						Error = "sdl3.menu_failed: failed to create submenu";
						return false;
					}
					if (!PopulateWin32Menu(SubMenu, Item.Children, NextCommandId, CommandIds, Error))
					{
						DestroyMenu(SubMenu);
						return false;
					}
					Flags |= MF_POPUP;
					if (!AppendMenuW(Target, Flags, reinterpret_cast<UINT_PTR>(SubMenu), WideLabel.c_str()))
					{
						DestroyMenu(SubMenu);
						Error = "sdl3.menu_failed: failed to append submenu";
						return false;
					}
				}
				else
				{
					const UINT CommandId = NextCommandId++;
					if (!AppendMenuW(Target, Flags, CommandId, WideLabel.c_str()))
					{
						Error = "sdl3.menu_failed: failed to append menu item";
						return false;
					}
					if (!Item.Id.empty())
					{
						CommandIds.emplace(CommandId, Item.Id);
					}
				}
			}
			return true;
		}
	} // namespace

	bool HasWin32ClipboardFiles(bool& bAvailable, std::string& Error)
	{
		bAvailable = IsClipboardFormatAvailable(CF_HDROP) != FALSE;
		Error.clear();
		return true;
	}

	bool SetWin32ClipboardFiles(const std::vector<std::string>& Paths, std::string& Error)
	{
		if (Paths.empty())
		{
			Error = "platform.invalid_clipboard: file path list must be non-empty";
			return false;
		}
		std::vector<std::wstring> WidePaths;
		WidePaths.reserve(Paths.size());
		for (const auto& Path : Paths)
		{
			if (!Platform::ValidateLocalFilePath(Path, Error))
			{
				return false;
			}
			std::wstring Wide;
			if (!Utf8ToWide(Path, Wide))
			{
				Error = "platform.invalid_path: path is not valid UTF-8";
				return false;
			}
			WidePaths.push_back(std::move(Wide));
		}
		HGLOBAL Memory = BuildHDropGlobal(WidePaths);
		if (!Memory)
		{
			Error = "sdl3.clipboard_failed: out of memory allocating CF_HDROP";
			return false;
		}
		if (!OpenClipboardWithRetry())
		{
			GlobalFree(Memory);
			Error = "sdl3.clipboard_failed: unable to open Win32 clipboard";
			return false;
		}
		if (!EmptyClipboard() || !SetClipboardData(CF_HDROP, Memory))
		{
			CloseClipboard();
			GlobalFree(Memory);
			Error = "sdl3.clipboard_failed: failed to write CF_HDROP to clipboard";
			return false;
		}
		CloseClipboard();
		Error.clear();
		return true;
	}

	bool GetWin32ClipboardFiles(std::vector<std::string>& Paths, std::string& Error)
	{
		if (!IsClipboardFormatAvailable(CF_HDROP))
		{
			Error = "platform.clipboard_unavailable: clipboard does not contain file paths";
			return false;
		}
		if (!OpenClipboardWithRetry())
		{
			Error = "sdl3.clipboard_failed: unable to open Win32 clipboard";
			return false;
		}
		HANDLE Handle = GetClipboardData(CF_HDROP);
		if (!Handle)
		{
			CloseClipboard();
			Error = "platform.clipboard_unavailable: clipboard does not contain file paths";
			return false;
		}
		auto Drop = static_cast<HDROP>(Handle);
		const UINT Count = DragQueryFileW(Drop, 0xFFFFFFFFu, nullptr, 0);
		std::vector<std::string> Result;
		Result.reserve(Count);
		for (UINT Index = 0; Index < Count; ++Index)
		{
			const UINT Chars = DragQueryFileW(Drop, Index, nullptr, 0);
			if (Chars == 0)
			{
				continue;
			}
			std::wstring Wide(Chars + 1, L'\0');
			const UINT Copied = DragQueryFileW(Drop, Index, Wide.data(), Chars + 1);
			if (Copied > 0)
			{
				std::string Utf8;
				if (WideToUtf8(Wide.data(), Copied, Utf8))
				{
					Result.push_back(std::move(Utf8));
				}
			}
		}
		CloseClipboard();
		if (Result.empty())
		{
			Error = "platform.clipboard_unavailable: clipboard file list is empty";
			return false;
		}
		Paths.swap(Result);
		Error.clear();
		return true;
	}

	bool GetWin32AccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string& Error)
	{
		Result = {};
		HIGHCONTRASTW HighContrast{};
		HighContrast.cbSize = sizeof(HighContrast);
		if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(HighContrast), &HighContrast, 0))
		{
			Result.bHighContrast = (HighContrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
		}
		BOOL bClientAreaAnimation = TRUE;
		if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &bClientAreaAnimation, 0))
		{
			Result.bReducedMotion = (bClientAreaAnimation == FALSE);
		}
		Error.clear();
		return true;
	}

	bool RevealWin32LocalFile(const std::string& Path, std::string& Error)
	{
		if (!Platform::ValidateLocalFilePath(Path, Error))
		{
			return false;
		}
		std::wstring Wide;
		if (!Utf8ToWide(Path, Wide))
		{
			Error = "platform.invalid_path: path is not valid UTF-8";
			return false;
		}
		std::error_code FsError;
		const std::filesystem::path TargetPath = std::filesystem::absolute(std::filesystem::path(Wide), FsError);
		if (FsError || !std::filesystem::exists(TargetPath, FsError) || FsError)
		{
			Error = "platform.path_not_found: target local path does not exist";
			return false;
		}
		const std::wstring Normalized = TargetPath.wstring();
		const HRESULT ComResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
		const bool bUninit = (ComResult == S_OK || ComResult == S_FALSE);
		PIDLIST_ABSOLUTE Pidl = ILCreateFromPathW(Normalized.c_str());
		if (!Pidl)
		{
			if (bUninit)
			{
				CoUninitialize();
			}
			Error = "sdl3.reveal_failed: unable to resolve shell item for path";
			return false;
		}
		const HRESULT Hr = SHOpenFolderAndSelectItems(Pidl, 0, nullptr, 0);
		ILFree(Pidl);
		if (bUninit)
		{
			CoUninitialize();
		}
		if (FAILED(Hr))
		{
			Error = "sdl3.reveal_failed: SHOpenFolderAndSelectItems failed";
			return false;
		}
		Error.clear();
		return true;
	}

	std::shared_ptr<FWin32MenuBar> CreateWin32MenuBar(
		SDL_Window* NativeWindow, std::uint64_t WindowId, const std::vector<Platform::FMenuItem>& Items,
		std::function<void(std::uint64_t, const std::string&)> OnActivate, std::string& Error)
	{
		HWND Hwnd = GetWindowHwnd(NativeWindow);
		if (!Hwnd || !IsWindow(Hwnd))
		{
			Error = "platform.unsupported_menu_bar: native Win32 HWND unavailable";
			return {};
		}
		HMENU Menu = CreateMenu();
		if (!Menu)
		{
			Error = "sdl3.menu_failed: failed to create top-level Win32 menu";
			return {};
		}
		auto Result = std::shared_ptr<FWin32MenuBar>(new FWin32MenuBar(),
			[](FWin32MenuBar* Ptr) noexcept
			{
				if (!Ptr)
				{
					return;
				}
				if (Ptr->bSubclassed && Ptr->Hwnd && IsWindow(Ptr->Hwnd))
				{
					RemoveWindowSubclass(Ptr->Hwnd, FWin32MenuBar::SubclassProc, MenuSubclassId);
				}
				Ptr->bSubclassed = false;
				if (Ptr->Hwnd && IsWindow(Ptr->Hwnd) && GetMenu(Ptr->Hwnd) == Ptr->Menu)
				{
					SetMenu(Ptr->Hwnd, nullptr);
					DrawMenuBar(Ptr->Hwnd);
				}
				if (Ptr->Menu)
				{
					DestroyMenu(Ptr->Menu);
					Ptr->Menu = nullptr;
				}
				Ptr->Hwnd = nullptr;
				delete Ptr;
			});
		Result->Hwnd = Hwnd;
		Result->Menu = Menu;
		Result->WindowId = WindowId;
		Result->OnActivate = std::move(OnActivate);

		UINT NextCommandId = MenuCommandBase;
		if (!PopulateWin32Menu(Menu, Items, NextCommandId, Result->CommandIds, Error))
		{
			return {};
		}
		if (!SetWindowSubclass(Hwnd, FWin32MenuBar::SubclassProc, MenuSubclassId,
							   reinterpret_cast<DWORD_PTR>(Result.get())))
		{
			Error = "sdl3.menu_failed: failed to subclass window for menu commands";
			return {};
		}
		Result->bSubclassed = true;
		if (!SetMenu(Hwnd, Menu))
		{
			Error = "sdl3.menu_failed: failed to attach menu to window";
			return {};
		}
		DrawMenuBar(Hwnd);
		Error.clear();
		return Result;
	}

	void DestroyWin32MenuBar(std::shared_ptr<FWin32MenuBar>& MenuBar) noexcept
	{
		MenuBar.reset();
	}

	class FWin32NotificationManager final
	{
	public:
		HWND Hwnd = nullptr;
		bool bIconAdded = false;
		std::uint64_t NextId = 1;
		std::uint64_t CurrentNotificationId = 0;
		std::uint64_t CurrentWindowId = 0;
		std::string DefaultActionId;
		std::function<void(const Platform::FNotificationActivation&)> OnActivate;

		static LRESULT CALLBACK WindowProc(HWND Hwnd, UINT Msg, WPARAM WParam, LPARAM LParam)
		{
			if (Msg == WM_NCCREATE)
			{
				auto* Create = reinterpret_cast<CREATESTRUCTW*>(LParam);
				SetWindowLongPtrW(Hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(Create->lpCreateParams));
				return TRUE;
			}
			auto* Self = reinterpret_cast<FWin32NotificationManager*>(GetWindowLongPtrW(Hwnd, GWLP_USERDATA));
			if (Self && Msg == NotificationCallbackMessage && Self->CurrentNotificationId != 0)
			{
				const UINT Event = LOWORD(LParam);
				if (Event == NIN_BALLOONUSERCLICK || Event == NIN_BALLOONTIMEOUT || Event == NIN_BALLOONHIDE)
				{
					Platform::FNotificationActivation Activation;
					Activation.NotificationId = Self->CurrentNotificationId;
					Activation.WindowId = Self->CurrentWindowId;
					if (Event == NIN_BALLOONUSERCLICK)
					{
						if (!Self->DefaultActionId.empty())
						{
							Activation.Kind = Platform::ENotificationActivationKind::Action;
							Activation.ActionId = Self->DefaultActionId;
						}
						else
						{
							Activation.Kind = Platform::ENotificationActivationKind::Clicked;
						}
					}
					else
					{
						Activation.Kind = Platform::ENotificationActivationKind::Dismissed;
					}
					Self->CurrentNotificationId = 0;
					Self->CurrentWindowId = 0;
					Self->DefaultActionId.clear();
					if (Self->OnActivate)
					{
						try
						{
							Self->OnActivate(Activation);
						}
						catch (...)
						{
						}
					}
					return 0;
				}
			}
			return DefWindowProcW(Hwnd, Msg, WParam, LParam);
		}
	};

	std::shared_ptr<FWin32NotificationManager> CreateWin32NotificationManager(
		std::function<void(const Platform::FNotificationActivation&)> OnActivate, std::string& Error)
	{
		HINSTANCE Instance = GetModuleHandleW(nullptr);
		WNDCLASSEXW ClassInfo{};
		ClassInfo.cbSize = sizeof(ClassInfo);
		ClassInfo.lpfnWndProc = FWin32NotificationManager::WindowProc;
		ClassInfo.hInstance = Instance;
		ClassInfo.lpszClassName = NotificationWindowClass;
		if (!GetClassInfoExW(Instance, NotificationWindowClass, &ClassInfo))
		{
			if (!RegisterClassExW(&ClassInfo) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			{
				Error = "sdl3.notification_failed: failed to register notification host window class";
				return {};
			}
		}
		auto Manager = std::shared_ptr<FWin32NotificationManager>(new FWin32NotificationManager(),
			[](FWin32NotificationManager* Ptr) noexcept
			{
				if (!Ptr)
				{
					return;
				}
				if (Ptr->bIconAdded && Ptr->Hwnd)
				{
					NOTIFYICONDATAW Data{};
					Data.cbSize = sizeof(Data);
					Data.hWnd = Ptr->Hwnd;
					Data.uID = NotificationIconUid;
					Shell_NotifyIconW(NIM_DELETE, &Data);
					Ptr->bIconAdded = false;
				}
				if (Ptr->Hwnd)
				{
					DestroyWindow(Ptr->Hwnd);
					Ptr->Hwnd = nullptr;
				}
				delete Ptr;
			});
		Manager->OnActivate = std::move(OnActivate);
		Manager->Hwnd = CreateWindowExW(0, NotificationWindowClass, L"VeroScriptNotificationHost", WS_OVERLAPPED, 0, 0,
										0, 0, nullptr, nullptr, Instance, Manager.get());
		if (!Manager->Hwnd)
		{
			Error = "sdl3.notification_failed: failed to create notification host window";
			return {};
		}
		Error.clear();
		return Manager;
	}

	bool ShowWin32Notification(FWin32NotificationManager& Manager, const Platform::FNotificationOptions& Options,
							   std::uint64_t& NotificationId, std::string& Error)
	{
		NotificationId = 0;
		if (!Manager.Hwnd || !IsWindow(Manager.Hwnd))
		{
			Error = "platform.unsupported_notification: notification host window unavailable";
			return false;
		}
		std::wstring WideTitle, WideBody;
		if (!Utf8ToWide(Options.Title, WideTitle) || !Utf8ToWide(Options.Body, WideBody))
		{
			Error = "platform.invalid_notification: title or body is not valid UTF-8";
			return false;
		}

		NOTIFYICONDATAW Data{};
		Data.cbSize = sizeof(Data);
		Data.hWnd = Manager.Hwnd;
		Data.uID = NotificationIconUid;
		Data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
		Data.uCallbackMessage = NotificationCallbackMessage;
		Data.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512)); // IDI_APPLICATION
		wcsncpy_s(Data.szTip, L"VeroScript", _TRUNCATE);
		Data.uVersion = NOTIFYICON_VERSION_4;

		if (!Manager.bIconAdded)
		{
			if (!Shell_NotifyIconW(NIM_ADD, &Data))
			{
				const DWORD LastErr = GetLastError();
				Error = "platform.notification_unavailable: Windows Shell notification host unavailable (code=" +
						std::to_string(LastErr) + ")";
				return false;
			}
			Manager.bIconAdded = true;
			Shell_NotifyIconW(NIM_SETVERSION, &Data);
		}

		Data.uFlags = NIF_INFO;
		wcsncpy_s(Data.szInfoTitle, WideTitle.c_str(), _TRUNCATE);
		wcsncpy_s(Data.szInfo, WideBody.c_str(), _TRUNCATE);
		Data.dwInfoFlags = NIIF_INFO;
		if (!Shell_NotifyIconW(NIM_MODIFY, &Data))
		{
			const DWORD LastErr = GetLastError();
			Error = "platform.notification_unavailable: Windows Shell notification delivery failed (code=" +
					std::to_string(LastErr) + ")";
			return false;
		}

		const std::uint64_t Id = Manager.NextId++;
		Manager.CurrentNotificationId = Id;
		Manager.CurrentWindowId = Options.WindowId;
		Manager.DefaultActionId = Options.Actions.empty() ? std::string() : Options.Actions.front().Id;
		NotificationId = Id;
		Error.clear();
		return true;
	}

	bool DismissWin32Notification(FWin32NotificationManager& Manager, std::uint64_t NotificationId, std::string& Error)
	{
		if (Manager.bIconAdded && Manager.Hwnd &&
			(NotificationId == 0 || Manager.CurrentNotificationId == NotificationId))
		{
			NOTIFYICONDATAW Data{};
			Data.cbSize = sizeof(Data);
			Data.hWnd = Manager.Hwnd;
			Data.uID = NotificationIconUid;
			Data.uFlags = NIF_INFO;
			Data.szInfo[0] = L'\0';
			Data.szInfoTitle[0] = L'\0';
			Shell_NotifyIconW(NIM_MODIFY, &Data);
			Manager.CurrentNotificationId = 0;
			Manager.CurrentWindowId = 0;
			Manager.DefaultActionId.clear();
		}
		Error.clear();
		return true;
	}

	void InvalidateWin32NotificationsForWindow(FWin32NotificationManager& Manager, std::uint64_t WindowId) noexcept
	{
		if (WindowId != 0 && Manager.CurrentWindowId == WindowId)
		{
			std::string Ignored;
			DismissWin32Notification(Manager, Manager.CurrentNotificationId, Ignored);
		}
	}

	void DestroyWin32NotificationManager(std::shared_ptr<FWin32NotificationManager>& Manager) noexcept
	{
		Manager.reset();
	}

	bool StartWin32FileDragOut(SDL_Window* NativeWindow, const std::vector<std::string>& Paths,
							   std::uint32_t AllowedEffects, Platform::FFileDragOutResult& Result, std::string& Error)
	{
		Result = {};
		if (!NativeWindow)
		{
			Error = "platform.invalid_window: outbound file drag requires an open window";
			Result.Error = Error;
			return false;
		}
		if (Paths.empty())
		{
			Error = "platform.invalid_drag_out: at least one local file path is required";
			Result.Error = Error;
			return false;
		}
		DWORD WinAllowed = DROPEFFECT_NONE;
		if (AllowedEffects & static_cast<std::uint32_t>(Platform::EFileDragEffect::Copy))
		{
			WinAllowed |= DROPEFFECT_COPY;
		}
		if (AllowedEffects & static_cast<std::uint32_t>(Platform::EFileDragEffect::Move))
		{
			WinAllowed |= DROPEFFECT_MOVE;
		}
		if (AllowedEffects & static_cast<std::uint32_t>(Platform::EFileDragEffect::Link))
		{
			WinAllowed |= DROPEFFECT_LINK;
		}
		if (WinAllowed == DROPEFFECT_NONE)
		{
			Error = "platform.invalid_drag_out: allowed drag effects must be non-zero";
			Result.Error = Error;
			return false;
		}
		std::vector<std::wstring> WidePaths;
		WidePaths.reserve(Paths.size());
		for (const auto& Path : Paths)
		{
			if (!Platform::ValidateLocalFilePath(Path, Error))
			{
				Result.Error = Error;
				return false;
			}
			std::wstring Wide;
			if (!Utf8ToWide(Path, Wide))
			{
				Error = "platform.invalid_path: path is not valid UTF-8";
				Result.Error = Error;
				return false;
			}
			std::error_code FsError;
			const std::filesystem::path FullPath = std::filesystem::absolute(std::filesystem::path(Wide), FsError);
			if (FsError || !std::filesystem::exists(FullPath, FsError) || FsError)
			{
				Error = "platform.path_not_found: dragged local file does not exist";
				Result.Error = Error;
				return false;
			}
			WidePaths.push_back(FullPath.wstring());
		}

		const HRESULT OleHr = OleInitialize(nullptr);
		if (FAILED(OleHr) && OleHr != RPC_E_CHANGED_MODE)
		{
			Error = "sdl3.drag_out_failed: OleInitialize failed";
			Result.Error = Error;
			return false;
		}
		const bool bUninitOle = (OleHr == S_OK || OleHr == S_FALSE);

		auto* DataObject = new FFileDropDataObject(std::move(WidePaths));
		auto* DropSource = new FFileDropSource();
		DWORD PerformedEffect = DROPEFFECT_NONE;
		const HRESULT DragHr = DoDragDrop(DataObject, DropSource, WinAllowed, &PerformedEffect);
		DataObject->Release();
		DropSource->Release();
		if (bUninitOle)
		{
			OleUninitialize();
		}

		if (DragHr == DRAGDROP_S_DROP)
		{
			Result.bCompleted = true;
			Result.bCancelled = false;
			if (PerformedEffect & DROPEFFECT_MOVE)
			{
				Result.Effect = Platform::EFileDragEffect::Move;
			}
			else if (PerformedEffect & DROPEFFECT_LINK)
			{
				Result.Effect = Platform::EFileDragEffect::Link;
			}
			else if (PerformedEffect & DROPEFFECT_COPY)
			{
				Result.Effect = Platform::EFileDragEffect::Copy;
			}
			else
			{
				Result.Effect = Platform::EFileDragEffect::None;
			}
			Error.clear();
			return true;
		}
		if (DragHr == DRAGDROP_S_CANCEL)
		{
			Result.bCompleted = false;
			Result.bCancelled = true;
			Result.Effect = Platform::EFileDragEffect::None;
			Error.clear();
			return true;
		}
		Error = "sdl3.drag_out_failed: OLE DoDragDrop failed";
		Result.Error = Error;
		return false;
	}
} // namespace VeroScript::Sdl3
#endif
