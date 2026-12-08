// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptInterop.h"

namespace VeroScript::Mobile::Detail
{
	// Implemented in the same image as Interop and the statically linked Core.
	extern "C" VS_INTEROP_API vs_interop_status VS_INTEROP_CALL vs_mobile_apply_p2p_config(
	    vs_interop_session* Session, const vs_interop_config* Config) noexcept;
}
