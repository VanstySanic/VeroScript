// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptSdl3Runtime.h"
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace VeroScript::Sdl3
{
	// PLAT-01: SDL3 MIME clipboard PNG helpers.
	bool HasSdlClipboardPng(bool& bAvailable, std::string& Error);
	bool SetSdlClipboardPng(const std::vector<std::uint8_t>& PngBytes, std::string& Error);
	bool GetSdlClipboardPng(std::vector<std::uint8_t>& PngBytes, std::string& Error);

	// PLAT-01 (non-Win32 fallback) & PLAT-06: file:// URI encoding / decoding.
	std::string BuildFileUri(const std::string& AbsolutePath);
	bool ParseFileUriList(const std::string& UriList, std::vector<std::string>& Paths);
	bool OpenLocalFileWithSdl(const std::string& Path, std::string& Error);

	// PLAT-08: SDL_tray system tray manager.
	struct FTrayManager
	{
		std::mutex Mutex;
		std::uint64_t NextTrayId = 1;
		std::deque<Platform::FTrayActivation> Activations;
		std::atomic<bool> bAlive{true};
	};

	std::shared_ptr<Platform::ITrayIcon> CreateSdlTrayIcon(
		const std::shared_ptr<FRuntime>& Runtime, const std::shared_ptr<FTrayManager>& Manager,
		const Platform::FTrayOptions& Options, std::string& Error);
} // namespace VeroScript::Sdl3
