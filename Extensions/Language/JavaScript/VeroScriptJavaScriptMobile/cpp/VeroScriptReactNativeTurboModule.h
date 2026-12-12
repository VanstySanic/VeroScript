// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptMobileBridge.h"
#include <memory>

#if __has_include(<jsi/jsi.h>)
#include <jsi/jsi.h>
#define VEROSCRIPT_RN_HAS_JSI 1
#else
#define VEROSCRIPT_RN_HAS_JSI 0
#endif

namespace VeroScript::Mobile::Js
{
	inline constexpr const char* TurboModuleName = "VeroScriptReactNative";

	/**
	 * Shared singleton bridge accessor used by Android JNI/TurboModule and iOS
	 * RCTTurboModule providers when registering "VeroScriptReactNative".
	 */
	std::shared_ptr<FMobileBridge> GetOrCreateSharedBridge();

	/**
	 * Tears down all active sessions owned by the shared bridge (called on RN reload/invalidation).
	 */
	void InvalidateSharedBridge();

#if VEROSCRIPT_RN_HAS_JSI
	/**
	 * Installs the "VeroScriptReactNative" JSI host object onto the React Native JS runtime
	 * and hooks globalThis.__turboModuleProxy so `new MobileSession()` resolves out of the box.
	 */
	void InstallTurboModuleJsi(facebook::jsi::Runtime& Runtime, std::shared_ptr<FMobileBridge> Bridge = nullptr);
#endif
} // namespace VeroScript::Mobile::Js
