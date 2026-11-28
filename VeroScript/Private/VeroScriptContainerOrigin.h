// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptValue.h"

namespace VeroScript
{
	// Fixed arrays retain their existing by-value storage.
	inline FContainerMutationOrigin* SharedContainerOrigin(const FValue& Value) noexcept
	{
		if (const auto* Handle = std::get_if<FDynamicArrayHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		if (const auto* Handle = std::get_if<FMapHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		if (const auto* Handle = std::get_if<FOrderedMapHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		if (const auto* Handle = std::get_if<FSetHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		if (const auto* Handle = std::get_if<FQueueHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		if (const auto* Handle = std::get_if<FStackHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		if (const auto* Handle = std::get_if<FDequeHandle>(&Value); Handle && *Handle) return &(*Handle)->MutationOrigin;
		return nullptr;
	}
}
