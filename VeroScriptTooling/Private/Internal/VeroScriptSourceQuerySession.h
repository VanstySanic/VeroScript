// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptSymbolQuery.h"
#include <unordered_map>

namespace VeroScript::Tooling::Detail
{
	// One reference/rename pass has fixed options. Keep validated per-file exact
	// snapshots across cross-file hits; recovered or processor-driven queries retain
	// their normal path. Options must outlive the session. Nothing is retained between requests.
	class FSourceQuerySession
	{
	public:
		explicit FSourceQuerySession(const FSymbolQueryOptions& Options) : Options(Options)
		{
		}
		FSymbolQueryResult QueryAtSource(std::string_view Source, FTextPosition Position, std::string_view FileLabel);

	private:
		struct FCachedFileSnapshot
		{
			std::string Source;
			std::shared_ptr<const FSemanticQuerySnapshot> Snapshot;
		};

		const FSymbolQueryOptions& Options;
		std::unordered_map<std::string, FCachedFileSnapshot> SnapshotsByFile;
	};
}
