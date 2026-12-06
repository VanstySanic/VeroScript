// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptP2P.h"

#if defined(_WIN32)
#if defined(VEROSCRIPT_DATACHANNEL_BUILD)
#define VEROSCRIPT_DATACHANNEL_API __declspec(dllexport)
#else
#define VEROSCRIPT_DATACHANNEL_API __declspec(dllimport)
#endif
#else
#define VEROSCRIPT_DATACHANNEL_API __attribute__((visibility("default")))
#endif

namespace VeroScript::DataChannel
{
	VEROSCRIPT_DATACHANNEL_API std::shared_ptr<const P2P::IService> CreateService();
}

#undef VEROSCRIPT_DATACHANNEL_API
