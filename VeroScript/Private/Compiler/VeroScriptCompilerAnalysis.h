// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptAst.h"

#include <string>
#include <utility>
#include <vector>

namespace VeroScript
{
	struct FBlockStmt;
	struct FStmt;
	struct FSwitchStmt;

	bool VeroScriptValidateBuiltinBinaryOp(
	    EBinaryOp Op,
	    const std::string& LeftType,
	    const std::string& RightType,
	    const std::string& LeftDisplayName,
	    const std::string& RightDisplayName,
	    bool bLeftSignedInt,
	    bool bRightSignedInt,
	    bool bLeftScopedEnum,
	    bool bRightScopedEnum,
	    bool bSameScopedEnum,
	    bool bIsCompound,
	    std::string& OutDiagId,
	    std::string& OutRawMessage,
	    std::vector<std::string>& OutArgs);

	bool VeroScriptValidateBuiltinSubscript(
	    const std::string& ContainerDisplayName,
	    bool bIsLinearContainer,
	    bool bIsMapContainer,
	    const std::string& MapKeyDisplayName,
	    const std::string& CanonicalMapKeyType,
	    bool bIndexTypeKnown,
	    const std::string& IndexTypeName,
	    const std::string& IndexDisplayName,
	    const std::string& CanonicalIndexType,
	    bool bIndexSignedInt,
	    std::string& OutDiagId,
	    std::vector<std::string>& OutDiagArgs,
	    bool& OutErrorOnObject);

	namespace CompilerDetail
	{
		bool StatementContainsLocalFallthrough(const FStmt& Statement);
		bool BlockContainsLocalFallthrough(const FBlockStmt& Block);
		bool SwitchAlwaysReturns(const FSwitchStmt& Switch);
		bool BlockAlwaysReturns(const FBlockStmt& Block);
		bool TypeNameMentionsAuto(const std::string& TypeName);
		std::pair<std::string, std::string> FormatDisambiguatedTypeNamePair(
		    const std::string& LeftType,
		    const std::string& RightType,
		    std::string LeftDisplay,
		    std::string RightDisplay);
	}
}
