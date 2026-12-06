// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptP2P.h"

namespace rtc
{
	class DataChannel;
}

namespace VeroScript::DataChannel
{
	std::shared_ptr<P2P::IChannel> WrapChannel(std::shared_ptr<rtc::DataChannel>, const P2P::FPeerOptions&);
}
