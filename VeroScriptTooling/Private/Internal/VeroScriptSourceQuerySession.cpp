// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptSourceQuerySession.h"
#include "VeroScriptPath.h"

#include <optional>

namespace VeroScript::Tooling::Detail
{
	FSymbolQueryResult FSourceQuerySession::QueryAtSource(const std::string_view CurrentSource,
		const FTextPosition Position, const std::string_view CurrentFileLabel)
	{
		const std::string Key = PathUtil::IdentityKey(std::string(CurrentFileLabel));
		auto& Entry = SnapshotsByFile[Key];
		if (Entry.Source != CurrentSource)
		{
			Entry.Snapshot.reset();
			Entry.Source.assign(CurrentSource);
		}
		std::optional<FSemanticQueryScope> Scope;
		if (Entry.Snapshot && IsSemanticQuerySnapshotCurrent(Entry.Snapshot))
		{
			Scope.emplace(Entry.Snapshot);
			return VeroScriptSymbolQuery::QueryAtSource(Entry.Source, Position, CurrentFileLabel, Options);
		}
		return VeroScriptSymbolQuery::QueryAtSource(Entry.Source, Position, CurrentFileLabel, Options, &Entry.Snapshot);
	}
}
