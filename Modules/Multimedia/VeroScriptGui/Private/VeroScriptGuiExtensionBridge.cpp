// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiExtensionBridge.h"
#include <cstring>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__EMSCRIPTEN__) || (defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
#define VS_GUI_EXTENSION_NO_DLOPEN 1
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <dlfcn.h>
#endif

namespace VeroScript::Gui
{
	namespace
	{
		void* OpenNativeLibrary(const std::string& Path, std::string& Error)
		{
#if defined(VS_GUI_EXTENSION_NO_DLOPEN)
			(void)Path;
			Error = "gui.extension_dynamic_load_unsupported: dynamic library loading is unavailable on this target";
			return nullptr;
#elif defined(_WIN32)
			const int Needed = ::MultiByteToWideChar(CP_UTF8, 0, Path.data(), static_cast<int>(Path.size()), nullptr, 0);
			std::wstring Wide(static_cast<std::size_t>(Needed > 0 ? Needed : 0), L'\0');
			if (Needed > 0)
			{
				::MultiByteToWideChar(CP_UTF8, 0, Path.data(), static_cast<int>(Path.size()), Wide.data(), Needed);
			}
			HMODULE Mod = ::LoadLibraryW(Wide.c_str());
			if (!Mod)
			{
				Error = "gui.extension_load_failed: " + Path + " (win32=" + std::to_string(::GetLastError()) + ")";
				return nullptr;
			}
			return static_cast<void*>(Mod);
#else
			void* Mod = ::dlopen(Path.c_str(), RTLD_NOW | RTLD_LOCAL);
			if (!Mod)
			{
				const char* Msg = ::dlerror();
				Error = std::string("gui.extension_load_failed: ") + (Msg ? Msg : Path);
				return nullptr;
			}
			return Mod;
#endif
		}

		void* LookupNativeSymbol(void* Handle, const char* Name)
		{
#if defined(VS_GUI_EXTENSION_NO_DLOPEN)
			(void)Handle;
			(void)Name;
			return nullptr;
#elif defined(_WIN32)
			return reinterpret_cast<void*>(::GetProcAddress(static_cast<HMODULE>(Handle), Name));
#else
			return ::dlsym(Handle, Name);
#endif
		}

		void CloseNativeLibrary(void* Handle)
		{
			if (!Handle) return;
#if defined(VS_GUI_EXTENSION_NO_DLOPEN)
			(void)Handle;
#elif defined(_WIN32)
			::FreeLibrary(static_cast<HMODULE>(Handle));
#else
			::dlclose(Handle);
#endif
		}
	} // namespace

	FGuiExtensionHostBridge CreateGuiExtensionHostBridge()
	{
		FGuiExtensionHostBridge Bridge;
		Bridge.AbiVersion = GuiExtensionBridgeAbiVersion;
		Bridge.GuiModuleVersion = Version;
		Bridge.CreateWidget = []() -> std::shared_ptr<FWidget>
		{
			return FWidget::Create();
		};
		Bridge.AllocateNameScope = []() -> std::uint64_t
		{
			return FWidget::AllocateNameScope();
		};
		Bridge.ValidateContext = [](const std::shared_ptr<FContext>& Context, std::string& Error) -> bool
		{
			if (!Context || !Context->IsOpen())
			{
				Error = "gui.context_closed";
				return false;
			}
			Error.clear();
			return true;
		};
		Bridge.RequestFrame = [](const std::shared_ptr<FContext>& Context)
		{
			if (Context && Context->IsOpen())
			{
				Context->RequestFrame();
			}
		};
		Bridge.PostToContext = [](const std::shared_ptr<FContext>& Context, std::function<bool(std::string&)> Work,
		                          std::string& Error) -> bool
		{
			if (!Context || !Context->IsOpen())
			{
				Error = "gui.context_closed";
				return false;
			}
			return Context->Post(std::move(Work), Error);
		};
		return Bridge;
	}

	FGuiExtensionRegistry::~FGuiExtensionRegistry()
	{
		UnloadAll();
	}

	bool FGuiExtensionRegistry::RegisterExtension(const FGuiExtensionDescriptor& Descriptor,
	    const FGuiExtensionHostBridge& Host, std::string& Error)
	{
		Error.clear();
		if (Descriptor.AbiVersion != GuiExtensionBridgeAbiVersion || Host.AbiVersion != GuiExtensionBridgeAbiVersion)
		{
			Error = "gui.extension_abi_mismatch";
			return false;
		}
		if (Descriptor.PointerSize != 0 && Descriptor.PointerSize != static_cast<std::uint32_t>(sizeof(void*)))
		{
			Error = "gui.extension_abi_mismatch: pointer_size";
			return false;
		}
		if (Descriptor.BuildAbiFingerprint && *Descriptor.BuildAbiFingerprint &&
		    std::strcmp(Descriptor.BuildAbiFingerprint, GetGuiExtensionAbiFingerprint()) != 0)
		{
			Error = std::string("gui.extension_abi_mismatch: expected=") + GetGuiExtensionAbiFingerprint() +
			        " actual=" + Descriptor.BuildAbiFingerprint;
			return false;
		}
		if (!Descriptor.PackageName || !*Descriptor.PackageName || !Descriptor.Initialize || !Descriptor.Shutdown ||
		    !Descriptor.CreateWidget)
		{
			Error = "gui.extension_invalid_descriptor";
			return false;
		}
		const std::string PackageName(Descriptor.PackageName);
		if (Extensions.count(PackageName))
		{
			Error = "gui.extension_already_loaded: " + PackageName;
			return false;
		}
		void* Instance = nullptr;
		std::string InitError;
		if (!Descriptor.Initialize(&Host, &Instance, &InitError))
		{
			Error = InitError.empty() ? ("gui.extension_init_failed: " + PackageName) : InitError;
			return false;
		}
		FLoadedExtension Entry;
		Entry.PackageName = PackageName;
		Entry.PackageVersion = Descriptor.PackageVersion ? Descriptor.PackageVersion : "";
		Entry.Descriptor = Descriptor;
		Entry.Instance = Instance;
		Extensions.emplace(PackageName, std::move(Entry));
		return true;
	}

	bool FGuiExtensionRegistry::LoadDynamicExtension(const std::string& LibraryPath,
	    const FGuiExtensionHostBridge& Host, std::string& OutPackageName, std::string& Error)
	{
		OutPackageName.clear();
		Error.clear();
		if (LibraryPath.empty())
		{
			Error = "gui.extension_empty_path";
			return false;
		}
		void* Handle = OpenNativeLibrary(LibraryPath, Error);
		if (!Handle)
		{
			return false;
		}
		auto Query = reinterpret_cast<FGuiExtensionQueryFn>(LookupNativeSymbol(Handle, GuiExtensionQuerySymbol));
		if (!Query)
		{
			CloseNativeLibrary(Handle);
			Error = "gui.extension_missing_entry_symbol";
			return false;
		}
		FGuiExtensionDescriptor Descriptor{};
		if (!Query(GuiExtensionBridgeAbiVersion, &Descriptor))
		{
			CloseNativeLibrary(Handle);
			Error = "gui.extension_query_rejected";
			return false;
		}
		if (!RegisterExtension(Descriptor, Host, Error))
		{
			CloseNativeLibrary(Handle);
			return false;
		}
		OutPackageName = Descriptor.PackageName;
		Extensions.at(OutPackageName).NativeLibraryHandle = Handle;
		return true;
	}

	bool FGuiExtensionRegistry::CreateExtensionWidget(const std::string& PackageName, const std::string& WidgetName,
	    std::shared_ptr<FWidget>& OutWidget, std::string& Error) const
	{
		OutWidget.reset();
		Error.clear();
		const auto Found = Extensions.find(PackageName);
		if (Found == Extensions.end())
		{
			Error = "gui.extension_not_loaded: " + PackageName;
			return false;
		}
		std::string CreateError;
		OutWidget = Found->second.Descriptor.CreateWidget(Found->second.Instance, WidgetName.c_str(), &CreateError);
		if (!OutWidget)
		{
			Error = CreateError.empty() ? ("gui.extension_widget_creation_failed: " + WidgetName) : CreateError;
			return false;
		}
		return true;
	}

	bool FGuiExtensionRegistry::UnloadExtension(const std::string& PackageName, std::string& Error)
	{
		Error.clear();
		const auto Found = Extensions.find(PackageName);
		if (Found == Extensions.end())
		{
			Error = "gui.extension_not_loaded: " + PackageName;
			return false;
		}
		auto Entry = std::move(Found->second);
		Extensions.erase(Found);
		if (Entry.Descriptor.Shutdown)
		{
			Entry.Descriptor.Shutdown(Entry.Instance);
		}
		if (Entry.NativeLibraryHandle)
		{
			CloseNativeLibrary(Entry.NativeLibraryHandle);
		}
		return true;
	}

	void FGuiExtensionRegistry::UnloadAll()
	{
		while (!Extensions.empty())
		{
			std::string Ignored;
			const std::string Name = Extensions.begin()->first;
			UnloadExtension(Name, Ignored);
		}
	}

	bool FGuiExtensionRegistry::IsLoaded(const std::string& PackageName) const noexcept
	{
		return Extensions.count(PackageName) > 0;
	}

	std::vector<std::string> FGuiExtensionRegistry::GetLoadedPackages() const
	{
		std::vector<std::string> Result;
		Result.reserve(Extensions.size());
		for (const auto& [Name, Entry] : Extensions)
		{
			Result.push_back(Name);
		}
		return Result;
	}
} // namespace VeroScript::Gui
