// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptHostBinding.h"
#include "VeroScriptImage.h"
#include <functional>

namespace VeroScript { class INativeExtensionHost; }

namespace VeroScript::Image
{
	using FResourceReader = std::function<bool(const std::string &, std::vector<std::uint8_t> &, std::string &)>;
	bool RegisterScriptBindings(FHostBindingRegistry &Registry, FServiceFactory Factory, std::string &Error,
								FResourceReader Reader = {});
	using FNativeServiceFactory = std::function<std::shared_ptr<IService>(
	    const IScriptCallInvoker*, const std::string&, std::string&)>;
	using FNativeResourceReader = std::function<bool(
	    const IScriptCallInvoker*, const std::string&, std::vector<std::uint8_t>&, std::string&)>;
	bool RegisterScriptBindings(INativeExtensionHost&, FNativeServiceFactory, std::string& Error,
	    FNativeResourceReader Reader = {});
} // namespace VeroScript::Image
