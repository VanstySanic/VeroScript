// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptAst.h"
#include "VeroScriptLexer.h"

namespace VeroScript
{
	struct FScriptTokenization
	{
		std::vector<FToken> Tokens;
		std::string Error;
	};

	struct FParsedScriptFragment
	{
		std::vector<FToken> Tokens;
		std::unique_ptr<FExpr> Expression;
		std::unique_ptr<FBlockStmt> Body;
		std::string Error;
	};

	// Token lexemes and source locations borrow the supplied text and label.
	FScriptTokenization TokenizeScript(std::string_view Source, std::string_view Label = "<source>");
	FParsedScriptFragment ParseScriptFragment(std::string_view Source, std::string_view Label, bool Body);
}
