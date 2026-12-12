// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptMedia.h"

#include <memory>
#include <string>
#include <vector>

#ifndef VEROSCRIPT_MEDIA_GSTREAMER_MODULE_VERSION
#define VEROSCRIPT_MEDIA_GSTREAMER_MODULE_VERSION "0.6.1"
#endif

namespace VeroScript::Media::GStreamer
{
	inline constexpr const char* ProviderId = "gstreamer";
	inline constexpr const char* ModuleVersion = VEROSCRIPT_MEDIA_GSTREAMER_MODULE_VERSION;

	struct FRuntimeDiagnostics
	{
		bool bSdkCompiledIn = false;
		bool bRuntimeInitialized = false;
		std::string GStreamerVersion;
		std::vector<std::string> MissingPlugins;
		std::string DiagnosticMessage;
	};

	struct FProviderOptions
	{
		// Optional override for audio sink element name when not using host PCM sink
		// (empty = default GStreamer autoaudiosink; e.g. "fakesink" for headless tests).
		std::string AudioSinkElementName;
		// Internal appsink max-buffers limit (bounded backpressure).
		std::uint32_t AppSinkMaxBuffers = 3;
		// Whether appsink syncs video frames to the pipeline clock.
		bool bSyncVideoToClock = true;
	};

	// Checks GStreamer runtime availability and required plugins (e.g. playbin3, appsink, videoconvert, etc.).
	FRuntimeDiagnostics ProbeRuntime(const std::vector<std::string>& RequiredPlugins = {});

	// Creates a GStreamer-backed Media::IService. Returns nullptr with Error on missing runtime/plugins.
	std::shared_ptr<IService> CreateService(const FProviderOptions& Options, std::string& Error);
	std::shared_ptr<IService> CreateService(std::string& Error);

	// Registers the "gstreamer" provider in the given (or global) Media::FProviderRegistry.
	bool RegisterProvider(FProviderRegistry& Registry = GetGlobalProviderRegistry(),
						  FProviderOptions Options = {}, int Priority = 100);
} // namespace VeroScript::Media::GStreamer
