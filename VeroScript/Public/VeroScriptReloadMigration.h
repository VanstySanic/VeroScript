// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptValue.h"

#include <map>
#include <string>
#include <vector>

namespace VeroScript
{
	struct FReloadHostKeyReplacement
	{
		FHostObjectHandle Current;
		FHostObjectHandle Replacement;
	};

	/** Explicit old-to-new linkage names for a prepared application reload.
	 *  Names are canonical bytecode identities, including module qualification
	 *  and overload signatures where present. Each mapping is one-to-one.
	 */
	struct FReloadMigration
	{
		std::map<std::string, std::string, std::less<>> Types;
		std::map<std::string, std::string, std::less<>> Globals;
		std::map<std::string, std::string, std::less<>> Functions;
		// Reindex retained host keys as one transaction. Both handles use the
		// same registered type and key protocol, with stable hashes.
		std::vector<FReloadHostKeyReplacement> HostKeys;
	};
}
