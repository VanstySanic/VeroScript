// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptPlatform.h"
#include <cstdint>
#include <string>

namespace VeroScript
{
	// Keep the checks local to each binary, including static-library consumers.
	static inline std::string BuildCompilerAbi()
	{
		std::string Result;
		auto Add = [&](std::uint64_t Value)
		{
			Result += ':';
			Result += std::to_string(Value);
		};
		#if defined(__clang__)
		Add(2);
		Add(__clang_major__);
		Add(__clang_minor__);
		Add(__clang_patchlevel__);
		#elif defined(_MSC_FULL_VER)
		Add(1);
		Add(_MSC_FULL_VER);
		#elif defined(__GNUC__)
		Add(3);
		Add(__GNUC__);
		Add(__GNUC_MINOR__);
		Add(__GNUC_PATCHLEVEL__);
		#endif
		#if defined(_MSVC_STL_VERSION)
		Add(_MSVC_STL_VERSION);
		Add(_MSVC_STL_UPDATE);
		#elif defined(_LIBCPP_VERSION)
		Add(_LIBCPP_VERSION);
		#elif defined(__GLIBCXX__)
		Add(__GLIBCXX__);
		#endif
		#if defined(_ITERATOR_DEBUG_LEVEL)
		Add(_ITERATOR_DEBUG_LEVEL);
		#endif
		#if defined(_GLIBCXX_USE_CXX11_ABI)
		Add(_GLIBCXX_USE_CXX11_ABI);
		#endif
		#if defined(_GLIBCXX_DEBUG)
		Result += ":glibcxx-debug";
		#endif
		#if defined(_LIBCPP_ABI_VERSION)
		Add(_LIBCPP_ABI_VERSION);
		#endif
		#if defined(_DLL)
		Result += ":dynamic-crt";
		#elif defined(_WIN32)
		Result += ":static-crt";
		#endif
		#if defined(_DEBUG)
		Result += ":debug";
		#endif
		#if defined(_MSVC_LANG)
		Add(_MSVC_LANG);
		#else
		Add(__cplusplus);
		#endif
		Result += ':';
		Result += GetHostPlatformInfo().Platform;
		#if defined(_M_X64) || defined(__x86_64__)
		Result += ":x64";
		#elif defined(_M_ARM64) || defined(__aarch64__)
		Result += ":arm64";
		#elif defined(_M_IX86) || defined(__i386__)
		Result += ":x86";
		#else
		Result += ":other-isa";
		#endif
		Add(sizeof(void*));
		return Result;
	}
}
