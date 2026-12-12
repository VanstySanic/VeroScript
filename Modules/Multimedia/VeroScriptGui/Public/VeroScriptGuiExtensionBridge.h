// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiContext.h"
#include "VeroScriptGuiVersion.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript::Gui
{
	inline constexpr std::uint32_t GuiExtensionBridgeAbiVersion = 1;
	inline constexpr const char* GuiExtensionQuerySymbol = "veroscript_gui_extension_query";

	/** Returns a compile-time ABI/CRT/architecture fingerprint for dynamic GUI extension compatibility checks. */
	inline const char* GetGuiExtensionAbiFingerprint() noexcept
	{
#if defined(_MSC_VER)
#define VS_GUI_EXT_COMPILER "msvc"
#if defined(_DLL) && defined(_DEBUG)
#define VS_GUI_EXT_CRT "mdd"
#elif defined(_DLL)
#define VS_GUI_EXT_CRT "md"
#elif defined(_DEBUG)
#define VS_GUI_EXT_CRT "mtd"
#else
#define VS_GUI_EXT_CRT "mt"
#endif
#elif defined(__clang__)
#define VS_GUI_EXT_COMPILER "clang"
#if defined(_LIBCPP_VERSION)
#define VS_GUI_EXT_CRT "libcxx"
#elif defined(__GLIBCXX__)
#define VS_GUI_EXT_CRT "libstdcxx"
#else
#define VS_GUI_EXT_CRT "std"
#endif
#elif defined(__GNUC__)
#define VS_GUI_EXT_COMPILER "gcc"
#define VS_GUI_EXT_CRT "libstdcxx"
#else
#define VS_GUI_EXT_COMPILER "other"
#define VS_GUI_EXT_CRT "std"
#endif
		if constexpr (sizeof(void*) == 8)
		{
			return VS_GUI_EXT_COMPILER "-" VS_GUI_EXT_CRT "-p64";
		}
		else
		{
			return VS_GUI_EXT_COMPILER "-" VS_GUI_EXT_CRT "-p32";
		}
#undef VS_GUI_EXT_COMPILER
#undef VS_GUI_EXT_CRT
	}

	/** Narrow host bridge passed to dynamically loaded vs-gui-* extension packages (GUI-28).
	 * Ensures extensions share the active GUI instance's widget identity allocator, context scheduling,
	 * and lifecycle boundaries without duplicating global GUI state across DLL boundaries. */
	struct FGuiExtensionHostBridge
	{
		std::uint32_t AbiVersion = GuiExtensionBridgeAbiVersion;
		std::string GuiModuleVersion = Version;
		std::function<std::shared_ptr<FWidget>()> CreateWidget;
		std::function<std::uint64_t()> AllocateNameScope;
		std::function<bool(const std::shared_ptr<FContext>& Context, std::string& Error)> ValidateContext;
		std::function<void(const std::shared_ptr<FContext>& Context)> RequestFrame;
		std::function<bool(const std::shared_ptr<FContext>& Context, std::function<bool(std::string&)> Work,
		                   std::string& Error)>
			PostToContext;
	};

	/** Creates a host bridge bound to the active VeroScriptGui instance. */
	FGuiExtensionHostBridge CreateGuiExtensionHostBridge();

	/** ABI descriptor returned by dynamic vs-gui-* extension modules via GuiExtensionQuerySymbol. */
	struct FGuiExtensionDescriptor
	{
		std::uint32_t AbiVersion = GuiExtensionBridgeAbiVersion;
		const char* PackageName = nullptr;
		const char* PackageVersion = nullptr;
		bool (*Initialize)(const FGuiExtensionHostBridge* Host, void** OutInstance, std::string* OutError) = nullptr;
		void (*Shutdown)(void* Instance) = nullptr;
		std::shared_ptr<FWidget> (*CreateWidget)(void* Instance, const char* WidgetName,
		                                         std::string* OutError) = nullptr;
		std::uint32_t PointerSize = static_cast<std::uint32_t>(sizeof(void*));
		const char* BuildAbiFingerprint = GetGuiExtensionAbiFingerprint();
	};

	using FGuiExtensionQueryFn = bool (*)(std::uint32_t HostAbiVersion, FGuiExtensionDescriptor* OutDescriptor);

	/** Manages registration, widget creation, and clean unload of independent vs-gui-* extensions (GUI-28). */
	class FGuiExtensionRegistry final
	{
	public:
		FGuiExtensionRegistry() = default;
		~FGuiExtensionRegistry();
		FGuiExtensionRegistry(const FGuiExtensionRegistry&) = delete;
		FGuiExtensionRegistry& operator=(const FGuiExtensionRegistry&) = delete;

		bool LoadDynamicExtension(const std::string& LibraryPath, const FGuiExtensionHostBridge& Host,
		                          std::string& OutPackageName, std::string& Error);
		bool RegisterExtension(const FGuiExtensionDescriptor& Descriptor, const FGuiExtensionHostBridge& Host,
		                       std::string& Error);
		bool CreateExtensionWidget(const std::string& PackageName, const std::string& WidgetName,
		                           std::shared_ptr<FWidget>& OutWidget, std::string& Error) const;
		bool UnloadExtension(const std::string& PackageName, std::string& Error);
		void UnloadAll();
		bool IsLoaded(const std::string& PackageName) const noexcept;
		std::vector<std::string> GetLoadedPackages() const;

	private:
		struct FLoadedExtension
		{
			std::string PackageName;
			std::string PackageVersion;
			FGuiExtensionDescriptor Descriptor;
			void* Instance = nullptr;
			void* NativeLibraryHandle = nullptr;
		};
		std::map<std::string, FLoadedExtension> Extensions;
	};
} // namespace VeroScript::Gui
