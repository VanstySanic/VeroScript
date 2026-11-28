// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptLexer.h"

namespace VeroScript::CoroutineSyntax
{
	// Internal call spellings reuse the normal AST traversal and cloning paths.
	inline constexpr char Await[] = "\x1f" "coroutine.await";
	inline constexpr char Yield[] = "\x1f" "coroutine.yield";

	inline bool StartsOperand(const FToken& Token)
	{
		switch (Token.Kind)
		{
		case ETokenKind::Identifier:
		case ETokenKind::IntegerLiteral:
		case ETokenKind::CharacterLiteral:
		case ETokenKind::FloatLiteral:
		case ETokenKind::StringLiteral:
		case ETokenKind::WStringLiteral:
		case ETokenKind::BooleanLiteral:
		case ETokenKind::NullptrLiteral:
			return true;
		case ETokenKind::Keyword:
			{
				return Token.Lexeme == "this" || Token.Lexeme == "new" ||
				    Token.Lexeme == "fn" || Token.Lexeme == "function";
			}
		default:
			{
				return false;
			}
		}
	}
}
