// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptParser.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptCoroutineSyntax.h"

#include "VeroScriptAst.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptLexer.h"
#include "VeroScriptParserDetail.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <limits>
#include <string>

namespace VeroScript
{
	std::unique_ptr<FExpr> VeroScriptParser::ParseExpression()
	{
		const auto Begin = Current;
		if (bDeclarationOutline) return ParseDeferredExpression();
		const bool bOutermostExpression = ExpressionParseDepth == 0;
		if (bOutermostExpression)
		{
			ExpressionChainNodeCount = 0;
		}
		if (!EnterExpressionNesting(Peek().Location))
		{
			return nullptr;
		}
		struct FExpressionDepthGuard
		{
			~FExpressionDepthGuard()
			{
				Parser.LeaveExpressionNesting();
			}

			VeroScriptParser& Parser;

		} DepthGuard{*this};
		auto Result = ParseAssignment();
		if (Result && !SourceText.empty() && Current > Begin)
		{
			Result->SourceRange = CaptureSourceRange(Begin, Current);
		}

		return Result;
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseAssignment()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseConditional();
		if (!Left)
		{
			return nullptr;
		}

		if (CheckSymbol("+=") || CheckSymbol("-=") || CheckSymbol("*=") || CheckSymbol("/=") || CheckSymbol("%=") || CheckSymbol("&=") || CheckSymbol("|=") || CheckSymbol("^=") || CheckSymbol("<<=") || CheckSymbol(">>="))
		{
			const std::string CompoundOp(Peek().Lexeme);
			Advance();
			if (!ParserDetail::IsValidAssignmentTarget(*Left))
			{
				ReportErrorAt(Previous(), "invalid assignment target");
				return nullptr;
			}

			// Reserve the AST node before descending: a right-associative chain
			// otherwise reaches the native stack limit before any node is counted.
			if (!ConsumeExpressionChainNode(Previous().Location))
			{
				return nullptr;
			}

			std::unique_ptr<FExpr> Right = ParseAssignment();
			if (!Right)
			{
				return nullptr;
			}
			auto Assign = std::make_unique<FAssignExpr>(
			    std::move(Left),
			    std::move(Right),
			    ParserDetail::CompoundAssignOp(CompoundOp));
			Assign->Location = Previous().Location;
			return FinishExpressionRange(std::move(Assign), Begin);
		}

		if (MatchSymbol("="))
		{
			if (!ParserDetail::IsValidAssignmentTarget(*Left))
			{
				ReportErrorAt(Previous(), "invalid assignment target");
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(Previous().Location))
			{
				return nullptr;
			}

			std::unique_ptr<FExpr> Right = ParseAssignment();
			if (!Right)
			{
				return nullptr;
			}
			auto Assign = std::make_unique<FAssignExpr>(std::move(Left), std::move(Right));
			Assign->Location = Previous().Location;
			return FinishExpressionRange(std::move(Assign), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseConditional()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Condition = ParseLogicalOr();
		if (!Condition)
		{
			return nullptr;
		}

		if (!MatchSymbol("?"))
		{
			return FinishExpressionRange(std::move(Condition), Begin);
		}

		const FSourceLocation OpLocation = Previous().Location;
		if (!ConsumeExpressionChainNode(OpLocation))
		{
			return nullptr;
		}
		std::unique_ptr<FExpr> ThenExpr = ParseExpression();
		if (!ThenExpr)
		{
			return nullptr;
		}
		if (!MatchSymbol(":"))
		{
			ReportErrorAt(Peek(), "expected ':' in conditional expression");
			return nullptr;
		}
		std::unique_ptr<FExpr> ElseExpr = ParseConditional();
		if (!ElseExpr)
		{
			return nullptr;
		}

		auto Conditional = std::make_unique<FConditionalExpr>(
		    std::move(Condition),
		    std::move(ThenExpr),
		    std::move(ElseExpr));
		Conditional->Location = OpLocation;
		return FinishExpressionRange(std::move(Conditional), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseLogicalOr()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseLogicalAnd();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("||"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseLogicalAnd();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(EBinaryOp::LogicalOr, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseLogicalAnd()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseBitOr();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("&&"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseBitOr();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(EBinaryOp::LogicalAnd, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseBitOr()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseBitXor();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("|"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseBitXor();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(EBinaryOp::BitOr, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseBitXor()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseBitAnd();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("^"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseBitAnd();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(EBinaryOp::BitXor, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseBitAnd()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseComparison();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("&"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseComparison();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(EBinaryOp::BitAnd, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseComparison()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseShift();
		if (!Left)
		{
			return nullptr;
		}

		while (true)
		{
			if (Check(ETokenKind::Keyword) && Peek().Lexeme == "in")
			{
				const FSourceLocation OpLocation = Peek().Location;
				Advance();
				std::unique_ptr<FExpr> Right = ParseShift();
				if (!Right)
				{
					return nullptr;
				}
				if (!ConsumeExpressionChainNode(OpLocation))
				{
					return nullptr;
				}
				auto Binary = std::make_unique<FBinaryExpr>(
				    EBinaryOp::In,
				    std::move(Left),
				    std::move(Right));
				Binary->Location = OpLocation;
				Left = FinishExpressionRange(std::move(Binary), Begin);
				continue;
			}

			if (!(CheckSymbol("==") || CheckSymbol("!=") || CheckSymbol("<") || CheckSymbol("<=") || CheckSymbol(">") || CheckSymbol(">=")))
			{
				break;
			}

			EBinaryOp Op = EBinaryOp::Equal;
			if (CheckSymbol("!="))
			{
				Op = EBinaryOp::NotEqual;
			}
			else if (CheckSymbol("<="))
			{
				Op = EBinaryOp::LessEqual;
			}
			else if (CheckSymbol(">="))
			{
				Op = EBinaryOp::GreaterEqual;
			}
			else if (CheckSymbol("<"))
			{
				Op = EBinaryOp::Less;
			}
			else if (CheckSymbol(">"))
			{
				Op = EBinaryOp::Greater;
			}

			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseShift();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(Op, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseShift()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseAdditive();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("<<") || CheckSymbol(">>"))
		{
			const EBinaryOp Op = CheckSymbol("<<") ? EBinaryOp::ShiftLeft : EBinaryOp::ShiftRight;
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseAdditive();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(Op, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseAdditive()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseMultiplicative();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("+") || CheckSymbol("-"))
		{
			const EBinaryOp Op = CheckSymbol("+") ? EBinaryOp::Add : EBinaryOp::Subtract;
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseMultiplicative();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(Op, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseMultiplicative()
	{
		const auto Begin = Current;
		std::unique_ptr<FExpr> Left = ParseUnary();
		if (!Left)
		{
			return nullptr;
		}

		while (CheckSymbol("*") || CheckSymbol("/") || CheckSymbol("%"))
		{
			EBinaryOp Op = EBinaryOp::Multiply;
			if (CheckSymbol("/"))
			{
				Op = EBinaryOp::Divide;
			}
			else if (CheckSymbol("%"))
			{
				Op = EBinaryOp::Modulo;
			}

			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Right = ParseUnary();
			if (!Right)
			{
				return nullptr;
			}

			if (!ConsumeExpressionChainNode(OpLocation))
			{
				return nullptr;
			}
			auto Binary = std::make_unique<FBinaryExpr>(Op, std::move(Left), std::move(Right));
			Binary->Location = OpLocation;
			Left = FinishExpressionRange(std::move(Binary), Begin);
		}

		return FinishExpressionRange(std::move(Left), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseUnary()
	{
		const auto Begin = Current;
		if (ExpressionParseDepth == 0 && UnaryParseDepth == 0)
		{
			ExpressionChainNodeCount = 0;
		}
		if (!EnterUnaryNesting(Peek().Location))
		{
			return nullptr;
		}
		struct FUnaryDepthGuard
		{
			~FUnaryDepthGuard()
			{
				Parser.LeaveUnaryNesting();
			}

			VeroScriptParser& Parser;

		} DepthGuard{*this};
		if (Check(ETokenKind::Identifier) && Peek().Lexeme == "await" && Current + 1 < Tokens.size() &&
		    CoroutineSyntax::StartsOperand(Tokens[Current + 1]))
		{
			const auto Location = Advance().Location;
			auto Operand = ParseUnary();
			if (!Operand) return nullptr;
			std::vector<std::unique_ptr<FExpr>> Arguments;
			Arguments.push_back(std::move(Operand));
			auto Await = std::make_unique<FCallExpr>(CoroutineSyntax::Await, std::move(Arguments));
			Await->Location = Location;
			return FinishExpressionRange(std::move(Await), Begin);
		}
		if (CheckSymbol("("))
		{
			std::string CastTypeName;
			const FSourceLocation CastLocation = Peek().Location;
			if (TryMatchCStyleCastType(CastTypeName))
			{
				if (CastTypeName == "void")
				{
					ReportErrorAt(CastLocation, "cannot use void value in expression");
					return nullptr;
				}

				std::unique_ptr<FExpr> Operand = ParseUnary();
				if (!Operand)
				{
					return nullptr;
				}
				std::vector<std::unique_ptr<FExpr>> Arguments;
				Arguments.push_back(std::move(Operand));
				auto Cast = std::make_unique<FCallExpr>(
				    "cast",
				    std::move(Arguments),
				    std::vector<std::string>{std::move(CastTypeName)});
				Cast->Location = CastLocation;
				return FinishExpressionRange(std::move(Cast), Begin);
			}
		}

		if (CheckSymbol("++") || CheckSymbol("--"))
		{
			const bool bDecrement = Peek().Lexeme == "--";
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Operand = ParseUnary();
			if (!Operand)
			{
				return nullptr;
			}
			if (!ParserDetail::IsValidAssignmentTarget(*Operand))
			{
				ReportErrorAt(Previous(), "invalid increment/decrement target");
				return nullptr;
			}

			auto One = std::make_unique<FIntegerLiteralExpr>(1);
			One->Location = OpLocation;
			auto Assign = std::make_unique<FAssignExpr>(
			    std::move(Operand),
			    std::move(One),
			    bDecrement ? EBinaryOp::Subtract : EBinaryOp::Add,
			    true);
			Assign->Location = OpLocation;
			return FinishExpressionRange(std::move(Assign), Begin);
		}

		if (CheckSymbol("-"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			// The magnitude of the most-negative signed value is one larger than the
			// positive maximum. Parse it together with its leading minus so INT32_MIN
			// and INT64_MIN remain expressible without admitting that magnitude as a
			// standalone positive literal.
			if (Check(ETokenKind::IntegerLiteral))
			{
				std::int32_t SignedValue = 0;
				std::uint32_t UnsignedValue = 0;
				std::int64_t SignedValue64 = 0;
				std::uint64_t UnsignedValue64 = 0;
				bool bUnsigned = false;
				bool bIs64 = false;
				bool bParsedSignedMin = false;
				std::string ParseError;
				if (ParserDetail::ParseIntegerLiteral(
				        Peek().Lexeme,
				        SignedValue,
				        UnsignedValue,
				        bUnsigned,
				        ParseError,
				        &bIs64,
				        &SignedValue64,
				        &UnsignedValue64,
				        true,
				        &bParsedSignedMin) &&
				    bParsedSignedMin && !bUnsigned)
				{
					Advance();
					auto Literal = bIs64
					    ? std::make_unique<FIntegerLiteralExpr>(SignedValue64)
					    : std::make_unique<FIntegerLiteralExpr>(SignedValue);
					Literal->Location = OpLocation;
					return FinishExpressionRange(std::move(Literal), Begin);
				}
			}
			std::unique_ptr<FExpr> Operand = ParseUnary();
			if (!Operand)
			{
				return nullptr;
			}

			auto Unary = std::make_unique<FUnaryExpr>(EUnaryOp::Negate, std::move(Operand));
			Unary->Location = OpLocation;
			return FinishExpressionRange(std::move(Unary), Begin);
		}

		if ((CheckSymbol("!") || CheckSymbol("~")) && Current + 1 < Tokens.size() &&
		    (Tokens[Current + 1].Lexeme == "!" || Tokens[Current + 1].Lexeme == "~"))
		{
			// Long prefix chains need one AST node per operator, not one native
			// stack frame. Preserve the existing combined unary depth budget.
			std::vector<std::size_t> Operators;
			struct FChainDepthGuard
			{
				~FChainDepthGuard()
				{
					while (AdditionalDepth != 0)
					{
						--AdditionalDepth;
						Parser.LeaveUnaryNesting();
					}
				}
				VeroScriptParser& Parser;
				std::size_t AdditionalDepth = 0;
			} ChainGuard{*this};
			do
			{
				CheckAnalysisCancellation();
				Operators.push_back(Current);
				Advance();
				if (!CheckSymbol("!") && !CheckSymbol("~"))
				{
					break;
				}
				if (!EnterUnaryNesting(Peek().Location)) return nullptr;
				++ChainGuard.AdditionalDepth;
			}
			while (true);
			auto Operand = ParseUnary();
			if (!Operand) return nullptr;
			for (auto Operator = Operators.rbegin(); Operator != Operators.rend(); ++Operator)
			{
				auto Unary = std::make_unique<FUnaryExpr>(Tokens[*Operator].Lexeme == "!" ? EUnaryOp::Not : EUnaryOp::BitNot,
				    std::move(Operand));
				Unary->Location = Tokens[*Operator].Location;
				Operand = FinishExpressionRange(std::move(Unary), *Operator);
			}
			return Operand;
		}

		if (CheckSymbol("!"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Operand = ParseUnary();
			if (!Operand)
			{
				return nullptr;
			}

			auto Unary = std::make_unique<FUnaryExpr>(EUnaryOp::Not, std::move(Operand));
			Unary->Location = OpLocation;
			return FinishExpressionRange(std::move(Unary), Begin);
		}

		if (CheckSymbol("~"))
		{
			const FSourceLocation OpLocation = Peek().Location;
			Advance();
			std::unique_ptr<FExpr> Operand = ParseUnary();
			if (!Operand)
			{
				return nullptr;
			}

			auto Unary = std::make_unique<FUnaryExpr>(EUnaryOp::BitNot, std::move(Operand));
			Unary->Location = OpLocation;
			return FinishExpressionRange(std::move(Unary), Begin);
		}

		return FinishExpressionRange(ParsePostfix(), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParsePrimary()
	{
		const auto Begin = Current;
		if (CheckSymbol("{"))
		{
			return FinishExpressionRange(ParseArrayInitializer({}, false), Begin);
		}
		if (MatchSymbol("::"))
		{
			const FSourceLocation Location = Previous().Location;
			if (!MatchName())
			{
				ReportErrorAt(Peek(), "expected name after global scope operator '::'");
				return nullptr;
			}
			auto Identifier = std::make_unique<FIdentifierExpr>(
			    "::" + std::string(Previous().Lexeme));
			Identifier->Location = Location;
			return FinishExpressionRange(std::move(Identifier), Begin);
		}

		if (Match(ETokenKind::IntegerLiteral))
		{
			std::int32_t SignedValue = 0;
			std::uint32_t UnsignedValue = 0;
			std::int64_t SignedValue64 = 0;
			std::uint64_t UnsignedValue64 = 0;
			bool bUnsigned = false;
			bool bIs64 = false;
			std::string ParseError;
			if (!ParserDetail::ParseIntegerLiteral(
			        Previous().Lexeme,
			        SignedValue,
			        UnsignedValue,
			        bUnsigned,
			        ParseError,
			        &bIs64,
			        &SignedValue64,
			        &UnsignedValue64))
			{
				ReportErrorAt(Previous(), ParseError);
				return nullptr;
			}

			std::unique_ptr<FIntegerLiteralExpr> Literal;
			if (bIs64 && bUnsigned)
			{
				Literal = std::make_unique<FIntegerLiteralExpr>(UnsignedValue64, true);
			}
			else if (bIs64)
			{
				Literal = std::make_unique<FIntegerLiteralExpr>(SignedValue64);
			}
			else if (bUnsigned)
			{
				Literal = std::make_unique<FIntegerLiteralExpr>(UnsignedValue, true);
			}
			else
			{
				Literal = std::make_unique<FIntegerLiteralExpr>(SignedValue);
			}
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Match(ETokenKind::CharacterLiteral))
		{
			std::int8_t Value = 0;
			std::string ParseError;
			std::uint32_t ErrorOffset = 0;
			if (!ParserDetail::DecodeCharacterLiteral(
			        Previous().Lexeme, Value, ParseError, &ErrorOffset))
			{
				FToken ErrorToken = Previous();
				ErrorToken.Location.Column += ErrorOffset;
				ReportErrorAt(ErrorToken, ParseError);
				return nullptr;
			}
			auto Literal = std::make_unique<FCharacterLiteralExpr>(Value);
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Match(ETokenKind::FloatLiteral))
		{
			const std::string_view Lexeme = Previous().Lexeme;
			double Value = 0.0;
			std::string ParseError;
			if (!ParserDetail::ParseFloatLiteral(Lexeme, Value, ParseError))
			{
				ReportErrorAt(Previous(), ParseError);
				return nullptr;
			}

			const bool bFloat32 = !Lexeme.empty() && (Lexeme.back() == 'f' || Lexeme.back() == 'F');
			auto Literal = std::make_unique<FFloatLiteralExpr>(Value, bFloat32);
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Match(ETokenKind::StringLiteral))
		{
			std::string Value;
			std::string ParseError;
			std::uint32_t ErrorOffset = 0;
			if (!ParserDetail::DecodeStringLiteral(
			        Previous().Lexeme, Value, ParseError, &ErrorOffset))
			{
				FToken ErrorToken = Previous();
				ErrorToken.Location.Column += ErrorOffset;
				ReportErrorAt(ErrorToken, ParseError);
				return nullptr;
			}

			auto Literal = std::make_unique<FStringLiteralExpr>(std::move(Value));
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Match(ETokenKind::WStringLiteral))
		{
			std::u16string Value;
			std::string ParseError;
			std::uint32_t ErrorOffset = 0;
			if (!ParserDetail::DecodeWStringLiteral(
			        Previous().Lexeme, Value, ParseError, &ErrorOffset))
			{
				FToken ErrorToken = Previous();
				ErrorToken.Location.Column += ErrorOffset;
				ReportErrorAt(ErrorToken, ParseError);
				return nullptr;
			}

			auto Literal = std::make_unique<FWStringLiteralExpr>(std::move(Value));
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Match(ETokenKind::BooleanLiteral))
		{
			const bool Value = Previous().Lexeme == "true";
			auto Literal = std::make_unique<FBooleanLiteralExpr>(Value);
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Match(ETokenKind::NullptrLiteral))
		{
			auto Literal = std::make_unique<FNullptrLiteralExpr>();
			Literal->Location = Previous().Location;
			return FinishExpressionRange(std::move(Literal), Begin);
		}

		if (Check(ETokenKind::Keyword) && Peek().Lexeme == "this")
		{
			Advance();
			auto ThisExpr = std::make_unique<FThisExpr>();
			ThisExpr->Location = Previous().Location;
			return FinishExpressionRange(std::move(ThisExpr), Begin);
		}

		// Keep capture-specific objects off ordinary expression recursion frames.
		if (CheckSymbol("["))
		{
			return FinishExpressionRange(ParseCaptureLambda(), Begin);
		}

		if (Check(ETokenKind::Keyword) && (Peek().Lexeme == "fn" || Peek().Lexeme == "function"))
		{
			const FSourceLocation Location = Peek().Location;
			const std::string FunctionKeyword(Peek().Lexeme);
			Advance();
			if (CheckSymbol("<"))
			{
				ReportErrorAt(Peek(), "explicit template parameter list is only allowed on '[...]<...>(...)' lambdas, not '" + FunctionKeyword + "'");
				return nullptr;
			}
			if (!MatchSymbol("("))
			{
				ReportErrorAt(Peek(), "expected '(' after '" + FunctionKeyword + "'");
				return nullptr;
			}

			auto Lambda = std::make_unique<FLambdaExpr>();
			Lambda->CaptureKind = ELambdaCaptureKind::Implicit;
			return FinishExpressionRange(ParseLambdaAfterOpenParen(std::move(Lambda), Location), Begin);
		}

		if (Check(ETokenKind::Identifier) && Peek().Lexeme == "sizeof" &&
		    Current + 1 < Tokens.size() && Tokens[Current + 1].Lexeme == "...")
		{
			return FinishExpressionRange(ParseSizeofPackExpr(Peek().Location), Begin);
		}

		if (Check(ETokenKind::Identifier) && Peek().Lexeme == "requires" && LooksLikeRequiresExpr())
		{
			return FinishExpressionRange(ParseRequiresExpr(), Begin);
		}

		if (CheckSymbol("..."))
		{
			ReportErrorAt(Peek(), "fold expression must be enclosed in parentheses");
			return nullptr;
		}

		if (MatchName())
		{
			const FSourceLocation Location = Previous().Location;
			std::string Name(Previous().Lexeme);
			auto Identifier = std::make_unique<FIdentifierExpr>(std::move(Name));
			Identifier->Location = Location;
			return FinishExpressionRange(std::move(Identifier), Begin);
		}

		if (MatchSymbol("("))
		{
			const FSourceLocation OpenParenLoc = Previous().Location;
			if (auto Fold = TryParseFoldExprAfterOpenParen(Begin, OpenParenLoc))
			{
				return Fold;
			}
			if (bHasError)
			{
				return nullptr;
			}
			std::unique_ptr<FExpr> Inner = ParseExpression();
			if (!Inner)
			{
				return nullptr;
			}

			if (!MatchSymbol(")"))
			{
				ReportErrorAt(Peek(), "expected ')' after expression");
				return nullptr;
			}

			return FinishExpressionRange(std::move(Inner), Begin);
		}

		ReportErrorAt(Peek(), "expected expression");
		return nullptr;
	}

	bool VeroScriptParser::LooksLikeRequiresExpr() const
	{
		if (!(Check(ETokenKind::Identifier) && Peek().Lexeme == "requires"))
		{
			return false;
		}
		if (Current + 1 >= Tokens.size() || Tokens[Current + 1].Kind != ETokenKind::Symbol || Tokens[Current + 1].Lexeme != "(")
		{
			return false;
		}
		std::size_t Scan = Current + 2;
		std::size_t Parens = 1;
		while (Scan < Tokens.size() && Parens > 0)
		{
			const auto Lex = Tokens[Scan].Lexeme;
			if (Lex == "(") ++Parens;
			else if (Lex == ")") --Parens;
			else if (Lex == ";" || Lex == "{" || Lex == "}") return false;
			++Scan;
		}
		return Parens == 0 && Scan < Tokens.size() && Tokens[Scan].Kind == ETokenKind::Symbol && Tokens[Scan].Lexeme == "{";
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseRequiresExpr()
	{
		const FSourceLocation Location = Peek().Location;
		if (!Match(ETokenKind::Identifier) || Previous().Lexeme != "requires")
		{
			return nullptr;
		}
		if (!MatchSymbol("("))
		{
			ReportErrorAt(Peek(), "expected '(' after 'requires'");
			return nullptr;
		}
		auto Expr = std::make_unique<FRequiresExpr>();
		Expr->Location = Location;
		std::unordered_set<std::string> ParamNames;
		if (!CheckSymbol(")"))
		{
			do
			{
				FRequiresParam Param;
				Param.Location = Peek().Location;
				const bool bLeadingConst = MatchOptionalConst();
				const bool bLeadingRef = MatchOptionalRef();
				Param.bIsRef = bLeadingRef;
				Param.TypeName = ParseTypeName();
				if (bHasError)
				{
					return nullptr;
				}
				FinalizeParsedDeclQualifiers(Param.TypeName, Param.bIsConst, bLeadingConst, bLeadingRef, false);
				if (!ParseParamArraySuffix(Param.TypeName))
				{
					return nullptr;
				}
				if (!MatchOptionalTrailingRefAmpersand(Param.bIsRef))
				{
					return nullptr;
				}
				if (CheckSymbol("..."))
				{
					ReportErrorAt(Peek(), "requires-expression parameter cannot be variadic");
					return nullptr;
				}
				if (!MatchName())
				{
					ReportErrorAt(Peek(), "expected parameter name in requires-expression");
					return nullptr;
				}
				Param.Name.assign(Previous().Lexeme);
				if (!ParseArraySuffix(Param.TypeName))
				{
					return nullptr;
				}
				if (CheckSymbol("="))
				{
					ReportErrorAt(Peek(), "requires-expression parameter cannot have a default value or initializer");
					return nullptr;
				}
				if (!ParamNames.insert(Param.Name).second)
				{
					ReportErrorAt(Previous(), "duplicate parameter name in requires-expression: " + Param.Name);
					return nullptr;
				}
				Expr->Parameters.push_back(std::move(Param));
			}
			while (MatchSymbol(","));
		}
		if (!MatchSymbol(")"))
		{
			ReportErrorAt(Peek(), "expected ')' after requires-expression parameters");
			return nullptr;
		}
		if (!MatchSymbol("{"))
		{
			ReportErrorAt(Peek(), "expected '{' to begin requires-expression body");
			return nullptr;
		}
		while (!IsAtEnd() && !CheckSymbol("}"))
		{
			const std::size_t ItemBegin = Current;
			const FSourceLocation ItemLocation = Peek().Location;
			FRequiresItem Item;
			Item.Location = ItemLocation;
			if (MatchSymbol("{"))
			{
				const std::size_t ExprBegin = Current;
				Item.Expression = ParseExpression();
				if (!Item.Expression || bHasError)
				{
					if (!bHasError)
					{
						ReportErrorAt(Peek(), "expected expression inside compound requirement");
					}
					return nullptr;
				}
				const std::size_t ExprEnd = Current;
				for (std::size_t I = ExprBegin; I < ExprEnd; ++I)
				{
					if (!Item.ExpressionSource.empty()) Item.ExpressionSource.push_back(' ');
					Item.ExpressionSource.append(Tokens[I].Lexeme);
				}
				if (!MatchSymbol("}"))
				{
					ReportErrorAt(Peek(), "expected '}' after compound requirement expression");
					return nullptr;
				}
				if (!MatchSymbol("->"))
				{
					ReportErrorAt(Peek(), "expected '->' and result type after compound requirement");
					return nullptr;
				}
				Item.bHasResultType = true;
				Item.ExpectedResultType = ParseReturnTypeName();
				if (bHasError || Item.ExpectedResultType.empty())
				{
					if (!bHasError)
					{
						ReportErrorAt(Peek(), "expected result type after '->' in compound requirement");
					}
					return nullptr;
				}
				if (!MatchSymbol(";"))
				{
					ReportErrorAt(Peek(), "expected ';' after compound requirement");
					return nullptr;
				}
			}
			else
			{
				if (Check(ETokenKind::Keyword) &&
				    (Peek().Lexeme == "if" || Peek().Lexeme == "while" || Peek().Lexeme == "for" ||
				        Peek().Lexeme == "do" || Peek().Lexeme == "switch" || Peek().Lexeme == "return" ||
				        Peek().Lexeme == "try" || Peek().Lexeme == "throw" || Peek().Lexeme == "using" ||
				        Peek().Lexeme == "typedef"))
				{
					ReportErrorAt(Peek(), "statements and control flow are not allowed in requires-expression");
					return nullptr;
				}
				if (LooksLikeTypedVarDecl())
				{
					ReportErrorAt(Peek(), "variable declarations are not allowed in requires-expression");
					return nullptr;
				}
				const std::size_t ExprBegin = Current;
				Item.Expression = ParseExpression();
				if (!Item.Expression || bHasError)
				{
					if (!bHasError)
					{
						ReportErrorAt(Peek(), "expected requirement expression");
					}
					return nullptr;
				}
				const std::size_t ExprEnd = Current;
				for (std::size_t I = ExprBegin; I < ExprEnd; ++I)
				{
					if (!Item.ExpressionSource.empty()) Item.ExpressionSource.push_back(' ');
					Item.ExpressionSource.append(Tokens[I].Lexeme);
				}
				if (!MatchSymbol(";"))
				{
					ReportErrorAt(Peek(), "expected ';' after requirement");
					return nullptr;
				}
			}
			if (!SourceText.empty() && Current > ItemBegin)
			{
				Item.SourceRange = CaptureSourceRange(ItemBegin, Current);
			}
			Expr->Items.push_back(std::move(Item));
		}
		if (!MatchSymbol("}"))
		{
			ReportErrorAt(Peek(), "expected '}' after requires-expression body");
			return nullptr;
		}
		if (Expr->Items.empty())
		{
			ReportErrorAt(Location, "requires-expression must contain at least one requirement");
			return nullptr;
		}
		return Expr;
	}

	std::unique_ptr<FExpr> VeroScriptParser::FinishCall(
	    std::string Callee,
	    const FSourceLocation& Location,
	    std::vector<std::string> TypeArgs,
	    const bool bStandardLibraryQualified)
	{
		if (!bAllowInternalBuiltins && !bStandardLibraryQualified && Callee.rfind("__", 0) == 0)
		{
			ReportErrorAt(
			    Location,
			    "internal builtin is reserved for standard library implementation: " + Callee);
			return nullptr;
		}
		Advance();

		std::vector<std::unique_ptr<FExpr>> Arguments;
		if (!CheckSymbol(")"))
		{
			do
			{
				std::unique_ptr<FExpr> Argument = ParseCallArgument();
				if (!Argument)
				{
					return nullptr;
				}
				Arguments.push_back(std::move(Argument));
			}
			while (MatchSymbol(","));
		}

		if (!MatchSymbol(")"))
		{
			ReportErrorAt(Peek(), "expected ')' after arguments");
			return nullptr;
		}

		auto Call = std::make_unique<FCallExpr>(
		    std::move(Callee),
		    std::move(Arguments),
		    std::move(TypeArgs));
		Call->bStandardLibraryQualified = bStandardLibraryQualified;
		Call->bImplementationBuiltinAccess = bAllowInternalBuiltins;
		Call->Location = Location;
		return Call;
	}

	std::unique_ptr<FExpr> VeroScriptParser::FinishBraceCall(
	    std::string Callee,
	    const FSourceLocation& Location)
	{
		const std::size_t Begin = Current;
		Advance();

		std::vector<std::unique_ptr<FExpr>> Arguments;
		std::vector<FDesignatedInitEntry> DesignatedEntries;
		std::unordered_set<std::string> SeenDesignatedFields;
		bool bHasTrailingComma = false;
		bool bSawPositional = false;
		bool bSawDesignated = false;

		if (CheckSymbol(","))
		{
			ReportErrorAt(Peek(), "unexpected ',' in initializer list");
			return nullptr;
		}
		if (!CheckSymbol("}"))
		{
			for (;;)
			{
				if (CheckSymbol(","))
				{
					ReportErrorAt(Peek(), "empty element in initializer list");
					return nullptr;
				}
				if (CheckSymbol("."))
				{
					if (bSawPositional)
					{
						ReportErrorAt(Peek(), "cannot mix positional and designated initializers in the same initializer list");
						return nullptr;
					}
					bSawDesignated = true;
					Advance(); // consume '.'
					const std::size_t FieldBegin = Current;
					if (!MatchName())
					{
						ReportErrorAt(Peek(), "expected field name after '.' in designated initializer");
						return nullptr;
					}
					FDesignatedInitEntry Entry;
					Entry.FieldName.assign(Previous().Lexeme);
					Entry.FieldLocation = Previous().Location;
					if (!SourceText.empty() && Current > FieldBegin)
					{
						Entry.FieldRange = CaptureSourceRange(FieldBegin, Current);
					}
					if (CheckSymbol(".") || CheckSymbol("["))
					{
						ReportErrorAt(Peek(), "nested or indexed designated initializers are not supported");
						return nullptr;
					}
					if (!MatchSymbol("="))
					{
						ReportErrorAt(Peek(), "expected '=' after designated field name '." + Entry.FieldName + "'");
						return nullptr;
					}
					if (!SeenDesignatedFields.insert(Entry.FieldName).second)
					{
						ReportErrorAt(Entry.FieldLocation, "duplicate designated initializer for field '" + Entry.FieldName + "'");
						return nullptr;
					}
					if (CheckSymbol("{"))
					{
						Entry.bIsBraceValue = true;
						Entry.Value = ParseArrayInitializer({}, false);
					}
					else
					{
						Entry.Value = ParseExpression();
					}
					if (!Entry.Value)
					{
						return nullptr;
					}
					if (CheckSymbol("..."))
					{
						ReportErrorAt(Peek(), "pack expansion cannot produce designated initializers");
						return nullptr;
					}
					DesignatedEntries.push_back(std::move(Entry));
				}
				else
				{
					if (bSawDesignated)
					{
						ReportErrorAt(Peek(), "cannot mix designated and positional initializers in the same initializer list");
						return nullptr;
					}
					bSawPositional = true;
					std::unique_ptr<FExpr> Argument = ParseCallArgument();
					if (!Argument)
					{
						return nullptr;
					}
					Arguments.push_back(std::move(Argument));
				}
				if (MatchSymbol(","))
				{
					if (CheckSymbol("}"))
					{
						bHasTrailingComma = true;
						break;
					}
					if (CheckSymbol(","))
					{
						ReportErrorAt(Peek(), "unexpected ',' in initializer list");
						return nullptr;
					}
					continue;
				}
				break;
			}
		}

		if (!MatchSymbol("}"))
		{
			ReportErrorAt(Peek(), "expected '}' after constructor arguments");
			return nullptr;
		}

		auto Call = std::make_unique<FCallExpr>(
		    std::move(Callee),
		    std::move(Arguments));
		Call->Location = Location;
		Call->bIsBraceInit = true;
		Call->bHasTrailingComma = bHasTrailingComma;
		Call->bIsDesignated = bSawDesignated;
		Call->DesignatedEntries = std::move(DesignatedEntries);
		return FinishExpressionRange(std::move(Call), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::FinishCallExpr(
	    std::unique_ptr<FExpr> CalleeExpr,
	    const FSourceLocation& Location)
	{
		Advance();

		std::vector<std::unique_ptr<FExpr>> Arguments;
		if (!CheckSymbol(")"))
		{
			do
			{
				std::unique_ptr<FExpr> Argument = ParseCallArgument();
				if (!Argument)
				{
					return nullptr;
				}
				Arguments.push_back(std::move(Argument));
			}
			while (MatchSymbol(","));
		}

		if (!MatchSymbol(")"))
		{
			ReportErrorAt(Peek(), "expected ')' after arguments");
			return nullptr;
		}

		if (!ConsumeExpressionChainNode(Location))
		{
			return nullptr;
		}
		auto Call = std::make_unique<FCallExpr>(
		    std::string{},
		    std::move(Arguments));
		Call->CalleeExpr = std::move(CalleeExpr);
		Call->Location = Location;
		return Call;
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseSizeofPackExpr(const FSourceLocation& Location)
	{
		Advance(); // sizeof
		Advance(); // ...
		if (!MatchSymbol("("))
		{
			ReportErrorAt(Peek(), "expected '(' after 'sizeof...'");
			return nullptr;
		}
		if (CheckSymbol(")"))
		{
			ReportErrorAt(Peek(), "sizeof...(...) requires a parameter pack name");
			return nullptr;
		}
		const std::size_t NameBegin = Current;
		if (!Match(ETokenKind::Identifier))
		{
			ReportErrorAt(Peek(), "sizeof...(...) expects a single parameter pack identifier");
			return nullptr;
		}
		std::string PackName(Previous().Lexeme);
		const FSourceLocation NameLoc = Previous().Location;
		const FSourceRange NameRange = !SourceText.empty() ? CaptureSourceRange(NameBegin, Current) : FSourceRange{};
		if (!MatchSymbol(")"))
		{
			ReportErrorAt(Peek(), "expected ')' after parameter pack name in sizeof...(...)");
			return nullptr;
		}
		auto Expr = std::make_unique<FSizeofPackExpr>(std::move(PackName));
		Expr->Location = Location;
		Expr->PackNameLocation = NameLoc;
		Expr->PackNameRange = NameRange;
		return Expr;
	}

	std::unique_ptr<FExpr> VeroScriptParser::TryParseFoldExprAfterOpenParen(
	    const std::size_t Begin,
	    const FSourceLocation& OpenParenLocation)
	{
		// Scan ahead inside the matching `(...)` at depth 0 for a top-level `...`.
		// If none exists, this is a regular parenthesized expression.
		bool bHasTopLevelEllipsis = false;
		{
			int ParenDepth = 0;
			int BracketDepth = 0;
			int BraceDepth = 0;
			for (std::size_t Scan = Current; Scan < Tokens.size(); ++Scan)
			{
				const auto Lex = Tokens[Scan].Lexeme;
				if (Lex == "(") ++ParenDepth;
				else if (Lex == ")")
				{
					if (ParenDepth == 0) break;
					--ParenDepth;
				}
				else if (Lex == "[") ++BracketDepth;
				else if (Lex == "]" && BracketDepth > 0) --BracketDepth;
				else if (Lex == "{") ++BraceDepth;
				else if (Lex == "}" && BraceDepth > 0) --BraceDepth;
				else if (ParenDepth == 0 && BracketDepth == 0 && BraceDepth == 0 && Lex == "...")
				{
					bHasTopLevelEllipsis = true;
					break;
				}
				else if (Tokens[Scan].Kind == ETokenKind::EndOfFile)
				{
					break;
				}
			}
		}
		if (!bHasTopLevelEllipsis)
		{
			return nullptr;
		}

		const auto TryMatchFoldOp = [this](EBinaryOp& OutOp, FSourceLocation& OutLoc) -> bool
		{
			if (IsAtEnd() || Peek().Kind != ETokenKind::Symbol)
			{
				return false;
			}
			const auto Lex = Peek().Lexeme;
			if (Lex == "+") OutOp = EBinaryOp::Add;
			else if (Lex == "-") OutOp = EBinaryOp::Subtract;
			else if (Lex == "*") OutOp = EBinaryOp::Multiply;
			else if (Lex == "/") OutOp = EBinaryOp::Divide;
			else if (Lex == "%") OutOp = EBinaryOp::Modulo;
			else if (Lex == "&") OutOp = EBinaryOp::BitAnd;
			else if (Lex == "|") OutOp = EBinaryOp::BitOr;
			else if (Lex == "^") OutOp = EBinaryOp::BitXor;
			else if (Lex == "<<") OutOp = EBinaryOp::ShiftLeft;
			else if (Lex == ">>") OutOp = EBinaryOp::ShiftRight;
			else if (Lex == "==") OutOp = EBinaryOp::Equal;
			else if (Lex == "!=") OutOp = EBinaryOp::NotEqual;
			else if (Lex == "<") OutOp = EBinaryOp::Less;
			else if (Lex == "<=") OutOp = EBinaryOp::LessEqual;
			else if (Lex == ">") OutOp = EBinaryOp::Greater;
			else if (Lex == ">=") OutOp = EBinaryOp::GreaterEqual;
			else if (Lex == "&&") OutOp = EBinaryOp::LogicalAnd;
			else if (Lex == "||") OutOp = EBinaryOp::LogicalOr;
			else return false;
			OutLoc = Peek().Location;
			Advance();
			return true;
		};

		const auto ExprMentionsActivePack = [this](const FExpr& Expr) -> bool
		{
			const auto CheckImpl = [this](auto&& Self, const FExpr* Node) -> bool
			{
				if (!Node) return false;
				switch (Node->Kind)
				{
				case EExprKind::Identifier:
					{
						const auto& Id = static_cast<const FIdentifierExpr&>(*Node);
						return ActiveParamPackNames.count(Id.Name) != 0 ||
						    ActiveValuePackParams.count(Id.Name) != 0 ||
						    ActiveTypePackParams.count(Id.Name) != 0;
					}
				case EExprKind::Unary:
					return Self(Self, static_cast<const FUnaryExpr&>(*Node).Operand.get());
				case EExprKind::Binary:
					{
						const auto& B = static_cast<const FBinaryExpr&>(*Node);
						return Self(Self, B.Left.get()) || Self(Self, B.Right.get());
					}
				case EExprKind::MemberAccess:
					return Self(Self, static_cast<const FMemberAccessExpr&>(*Node).Object.get());
				case EExprKind::IndexAccess:
					{
						const auto& I = static_cast<const FIndexAccessExpr&>(*Node);
						return Self(Self, I.Object.get()) || Self(Self, I.Index.get());
					}
				case EExprKind::Call:
					{
						const auto& C = static_cast<const FCallExpr&>(*Node);
						if (Self(Self, C.CalleeExpr.get())) return true;
						for (const auto& A : C.Arguments)
						{
							if (Self(Self, A.get())) return true;
						}
						return false;
					}
				case EExprKind::MethodCall:
					{
						const auto& M = static_cast<const FMethodCallExpr&>(*Node);
						if (Self(Self, M.Object.get())) return true;
						for (const auto& A : M.Arguments)
						{
							if (Self(Self, A.get())) return true;
						}
						return false;
					}
				case EExprKind::Conditional:
					{
						const auto& C = static_cast<const FConditionalExpr&>(*Node);
						return Self(Self, C.Condition.get()) || Self(Self, C.ThenExpr.get()) || Self(Self, C.ElseExpr.get());
					}
				case EExprKind::Ref:
					return Self(Self, static_cast<const FRefExpr&>(*Node).Operand.get());
				default:
					return false;
				}
			};
			return CheckImpl(CheckImpl, &Expr);
		};

		// Case 1: Unary left fold `(... op E)`
		if (MatchSymbol("..."))
		{
			const FSourceLocation EllipsisLoc = Previous().Location;
			EBinaryOp Op = EBinaryOp::Add;
			FSourceLocation OpLoc;
			if (!TryMatchFoldOp(Op, OpLoc))
			{
				ReportErrorAt(Peek(), "unsupported or missing binary operator in fold expression");
				return nullptr;
			}
			std::unique_ptr<FExpr> Right = ParseUnary();
			if (!Right)
			{
				return nullptr;
			}
			if (!MatchSymbol(")"))
			{
				ReportErrorAt(Peek(), "expected ')' after fold expression (unparenthesized or mixed operators are not allowed)");
				return nullptr;
			}
			auto Fold = std::make_unique<FFoldExpr>(EFoldKind::UnaryLeft, Op, std::move(Right));
			Fold->Location = OpenParenLocation;
			Fold->OperatorLocation = OpLoc;
			Fold->EllipsisLocation = EllipsisLoc;
			return FinishExpressionRange(std::move(Fold), Begin);
		}

		// Case 2: Unary right fold `(E op ...)` or binary fold `(init op ... op E)` / `(E op ... op init)`
		std::unique_ptr<FExpr> Left = ParseUnary();
		if (!Left)
		{
			return nullptr;
		}
		EBinaryOp Op1 = EBinaryOp::Add;
		FSourceLocation Op1Loc;
		if (!TryMatchFoldOp(Op1, Op1Loc))
		{
			ReportErrorAt(Peek(), "unsupported or missing binary operator in fold expression");
			return nullptr;
		}
		if (!MatchSymbol("..."))
		{
			ReportErrorAt(Peek(), "expected '...' after operator in fold expression");
			return nullptr;
		}
		const FSourceLocation EllipsisLoc = Previous().Location;
		if (MatchSymbol(")"))
		{
			auto Fold = std::make_unique<FFoldExpr>(EFoldKind::UnaryRight, Op1, std::move(Left));
			Fold->Location = OpenParenLocation;
			Fold->OperatorLocation = Op1Loc;
			Fold->EllipsisLocation = EllipsisLoc;
			return FinishExpressionRange(std::move(Fold), Begin);
		}

		// Binary fold: second operator must match first operator.
		EBinaryOp Op2 = EBinaryOp::Add;
		FSourceLocation Op2Loc;
		if (!TryMatchFoldOp(Op2, Op2Loc))
		{
			ReportErrorAt(Peek(), "unsupported or missing second binary operator in fold expression");
			return nullptr;
		}
		if (Op2 != Op1)
		{
			ReportErrorAt(Op2Loc, "binary fold expression requires the same operator on both sides of '...'");
			return nullptr;
		}
		std::unique_ptr<FExpr> Right = ParseUnary();
		if (!Right)
		{
			return nullptr;
		}
		if (!MatchSymbol(")"))
		{
			ReportErrorAt(Peek(), "expected ')' after binary fold expression");
			return nullptr;
		}

		const bool bLeftHasPack = ExprMentionsActivePack(*Left);
		const bool bRightHasPack = ExprMentionsActivePack(*Right);
		if (bLeftHasPack && bRightHasPack)
		{
			ReportErrorAt(EllipsisLoc, "both sides of a binary fold expression contain unexpanded parameter packs");
			return nullptr;
		}
		const bool bIsBinaryRight = bLeftHasPack && !bRightHasPack;
		auto Fold = bIsBinaryRight
		    ? std::make_unique<FFoldExpr>(EFoldKind::BinaryRight, Op1, std::move(Left), std::move(Right))
		    : std::make_unique<FFoldExpr>(EFoldKind::BinaryLeft, Op1, std::move(Right), std::move(Left));
		Fold->Location = OpenParenLocation;
		Fold->OperatorLocation = Op1Loc;
		Fold->EllipsisLocation = EllipsisLoc;
		return FinishExpressionRange(std::move(Fold), Begin);
	}
}
