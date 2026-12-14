// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

		struct FLspSemanticSpan
		{
			std::uint32_t Line = 1;
			std::uint32_t StartColumn = 1;
			std::uint32_t EndColumn = 1;
			int Type = 0;
			std::uint32_t Modifiers = SemanticTokenModifiers::None;
		};

		bool SemanticSpansOverlap(const FLspSemanticSpan& Left, const FLspSemanticSpan& Right)
		{
			return Left.Line == Right.Line && Left.StartColumn < Right.EndColumn && Right.StartColumn < Left.EndColumn;
		}

		FJson::FArray BuildSemanticTokenData(
		    const std::string_view Source,
		    const FSemanticTokensResult& Result)
		{
			FAnalysisStage Stage("encode");
			CheckAnalysisCancellation();
			std::size_t EncodingWork = 0;
			const auto CheckEncodingCancellation = [&]()
			{
				if ((++EncodingWork & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
			};
			std::vector<FLspSemanticSpan> Spans;
			Spans.reserve(Result.Tokens.size() + 32u);
			// Keep the union of occupied byte ranges for overlap queries. Looking
			// through every earlier span for each lexical token is quadratic on
			// ordinary documents with many identifiers and keywords.
			using FSpanIntervals = std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t>;
			FSpanIntervals Occupied;
			FSpanIntervals LiteralsAndComments;
			FSpanIntervals DirectiveMessages;
			FSpanIntervals DirectiveHeads;
			const auto RegisterInterval = [](FSpanIntervals& Intervals, const FLspSemanticSpan& Span)
			{
				std::uint32_t Begin = Span.StartColumn;
				std::uint32_t End = Span.EndColumn;
				auto It = Intervals.lower_bound({Span.Line, Begin});
				if (It != Intervals.begin())
				{
					auto Previous = std::prev(It);
					if (Previous->first.first == Span.Line && Previous->second >= Begin)
					{
						Begin = Previous->first.second;
						End = (std::max)(End, Previous->second);
						It = Intervals.erase(Previous);
					}
				}
				while (It != Intervals.end() && It->first.first == Span.Line && It->first.second <= End)
				{
					End = (std::max)(End, It->second);
					It = Intervals.erase(It);
				}
				Intervals.emplace(std::make_pair(Span.Line, Begin), End);
			};
			const auto OverlapsInterval = [](const FSpanIntervals& Intervals, const FLspSemanticSpan& Span)
			{
				const auto It = Intervals.lower_bound({Span.Line, Span.StartColumn});
				if (It != Intervals.end() && It->first.first == Span.Line && It->first.second < Span.EndColumn)
				{
					return true;
				}
				if (It != Intervals.begin())
				{
					const auto Previous = std::prev(It);
					return Previous->first.first == Span.Line && Previous->second > Span.StartColumn;
				}
				return false;
			};
			for (const FSemanticToken& Token : Result.Tokens)
			{
				CheckAnalysisCancellation();
				if (Token.Range.StartLine == 0 || Token.Range.EndLine != Token.Range.StartLine || Token.Range.EndColumn <= Token.Range.StartColumn)
				{
					continue;
				}
				const FLspSemanticSpan Span{
				    Token.Range.StartLine,
				    Token.Range.StartColumn,
				    Token.Range.EndColumn,
				    OutlineKindToSemanticTokenType(Token.Kind), Token.Modifiers};
				Spans.push_back(Span);
				RegisterInterval(Occupied, Span);
				if (Span.Type == 17 || Span.Type == 19)
				{
					RegisterInterval(LiteralsAndComments, Span);
				}
			}
			const auto AddLexical = [&Spans, &Occupied, &LiteralsAndComments,
			                            &RegisterInterval, &OverlapsInterval](
			                            const FLspSemanticSpan Span)
			{
				if (Span.EndColumn <= Span.StartColumn || OverlapsInterval(Occupied, Span))
				{
					return;
				}
				Spans.push_back(Span);
				RegisterInterval(Occupied, Span);
				if (Span.Type == 17 || Span.Type == 19)
				{
					RegisterInterval(LiteralsAndComments, Span);
				}
			};
			const auto AddLexicalToken = [&AddLexical, &CheckEncodingCancellation](
			                                 const VeroScript::FToken& Token,
			                                 const int Type)
			{
				std::uint32_t Line = Token.Location.Line;
				std::uint32_t Column = Token.Location.Column;
				std::size_t SegmentStart = 0;
				for (std::size_t Index = 0; Index < Token.Lexeme.size(); ++Index)
				{
					CheckEncodingCancellation();
					if (Token.Lexeme[Index] != '\n')
					{
						continue;
					}
					std::size_t SegmentEnd = Index;
					if (SegmentEnd > SegmentStart && Token.Lexeme[SegmentEnd - 1] == '\r')
					{
						--SegmentEnd;
					}
					if (SegmentEnd > SegmentStart)
					{
						AddLexical(FLspSemanticSpan{
						    Line,
						    Column,
						    static_cast<std::uint32_t>(Column + SegmentEnd - SegmentStart),
						    Type});
					}
					++Line;
					Column = 1;
					SegmentStart = Index + 1;
				}
				if (SegmentStart < Token.Lexeme.size())
				{
					AddLexical(FLspSemanticSpan{
					    Line,
					    Column,
					    static_cast<std::uint32_t>(Column + Token.Lexeme.size() - SegmentStart),
					    Type});
				}
			};
			const auto KeywordSemanticTokenType = [](const std::string_view Word)
			{
				// Scalar spellings (`int`, `void`, `bool`, ...) are reserved language
				// keywords. Only container spellings use the named-type color; this is
				// also the contract used by the plugin's lexical fallback.
				return VeroScript::IsContainerTypeKeyword(Word) ? 1 : 12;
			};

			VeroScript::VeroScriptLexer Lexer(Source, "<semantic-tokens>");
			const auto& LexicalTokens = Lexer.Tokenize();
			bool bRecoverLexicalTokens = Lexer.HasError();
			std::string DirectiveLexicalSource;

			// The lexer intentionally skips comments. Scan them separately while
			// skipping quoted literals so comment markers embedded in strings cannot
			// corrupt the semantic token stream. Multi-line block comments are emitted
			// as one LSP token per physical line.
			std::size_t Index = 0;
			std::uint32_t Line = 1;
			std::uint32_t Column = 1;
			bool bOnlyIndentOnLine = true;
			const auto Advance = [&Source, &Index, &Line, &Column, &bOnlyIndentOnLine]()
			{
				if ((Index & 1023u) == 0)
				{
					CheckAnalysisCancellation();
				}
				if (Index >= Source.size())
				{
					return;
				}
				if (Source[Index++] == '\n')
				{
					++Line;
					Column = 1;
					bOnlyIndentOnLine = true;
				}
				else
				{
					++Column;
					bOnlyIndentOnLine = bOnlyIndentOnLine && (Source[Index - 1] == ' ' || Source[Index - 1] == '\t');
				}
			};
			const auto EndColumnBeforeLineFeed = [&Source, &Index, &Column]()
			{
				return Index > 0 && Index < Source.size() && Source[Index] == '\n' && Source[Index - 1] == '\r' && Column > 1
				    ? Column - 1u
				    : Column;
			};
			const auto RecoveryIdentifierStart = [](const char Character)
			{
				return (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || Character == '_';
			};
			const auto RecoveryIdentifierPart = [&RecoveryIdentifierStart](const char Character)
			{
				return RecoveryIdentifierStart(Character) || (Character >= '0' && Character <= '9');
			};
			while (Index < Source.size())
			{
				if (Source[Index] == '#' && bOnlyIndentOnLine)
				{
					std::size_t DirectiveStart = Index + 1;
					while (DirectiveStart < Source.size() && (Source[DirectiveStart] == ' ' || Source[DirectiveStart] == '\t'))
					{
						CheckEncodingCancellation();
						++DirectiveStart;
					}
					std::size_t DirectiveEnd = DirectiveStart;
					while (DirectiveEnd < Source.size() && RecoveryIdentifierPart(Source[DirectiveEnd]))
					{
						CheckEncodingCancellation();
						++DirectiveEnd;
					}
					const auto Directive = Source.substr(DirectiveStart, DirectiveEnd - DirectiveStart);
					if (Directive == "error" || Directive == "warning")
					{
						// Diagnostic text is opaque. In particular, '/*' or a raw-string
						// opener in it cannot change the lexical state of following lines.
						while (Index < DirectiveEnd)
						{
							Advance();
						}
						while (Index < Source.size() && (Source[Index] == ' ' || Source[Index] == '\t'))
						{
							Advance();
						}
						const auto MessageLine = Line;
						const auto MessageColumn = Column;
						if (DirectiveLexicalSource.empty())
						{
							DirectiveLexicalSource = std::string(Source);
						}
						while (Index < Source.size() && Source[Index] != '\n')
						{
							DirectiveLexicalSource[Index] = ' ';
							Advance();
						}
						if (EndColumnBeforeLineFeed() > MessageColumn)
						{
							RegisterInterval(DirectiveMessages,
							    FLspSemanticSpan{MessageLine, MessageColumn, EndColumnBeforeLineFeed(), 17});
						}
						bRecoverLexicalTokens = true;
						continue;
					}
				}
				const bool bRawString = Source[Index] == 'r' && Index + 1 < Source.size() && Source[Index + 1] == '"';
				const bool bWideString = (Source[Index] == 'L' || Source[Index] == 'l') && Index + 1 < Source.size() && Source[Index + 1] == '"';
				if (bRawString || bWideString || Source[Index] == '"' || Source[Index] == '\'')
				{
					std::uint32_t SegmentLine = Line;
					std::uint32_t SegmentColumn = Column;
					if (bRawString || bWideString)
					{
						Advance();
					}
					const char Quote = Source[Index];
					Advance();
					bool bClosed = false;
					while (Index < Source.size())
					{
						if (Source[Index] == '\n')
						{
							AddLexical(FLspSemanticSpan{
							    SegmentLine, SegmentColumn, EndColumnBeforeLineFeed(), 17}); // string
							if (!bRawString)
							{
								break;
							}
							Advance();
							SegmentLine = Line;
							SegmentColumn = Column;
							continue;
						}
						const bool bEscape = !bRawString && Source[Index] == '\\';
						if (bEscape && Index + 1 < Source.size() && Source[Index + 1] == '\n')
						{
							Advance();
							AddLexical(FLspSemanticSpan{
							    SegmentLine, SegmentColumn, Column, 17}); // string
							Advance();
							SegmentLine = Line;
							SegmentColumn = Column;
							continue;
						}
						Advance();
						if (bEscape && Index < Source.size())
						{
							Advance();
							continue;
						}
						if (Index > 0 && Source[Index - 1] == Quote)
						{
							AddLexical(FLspSemanticSpan{
							    SegmentLine, SegmentColumn, Column, 17}); // string
							bClosed = true;
							break;
						}
					}
					if (!bClosed && Index >= Source.size() && Column > SegmentColumn)
					{
						AddLexical(FLspSemanticSpan{
						    SegmentLine, SegmentColumn, Column, 17}); // string
					}
					continue;
				}
				if (bRecoverLexicalTokens && RecoveryIdentifierStart(Source[Index]))
				{
					const std::size_t Start = Index;
					const std::uint32_t StartLine = Line;
					const std::uint32_t StartColumn = Column;
					do
					{
						Advance();
					}
					while (Index < Source.size() && RecoveryIdentifierPart(Source[Index]));
					const std::string_view Word = Source.substr(Start, Index - Start);
					if (VeroScript::IsLanguageKeyword(Word))
					{
						const int Type = KeywordSemanticTokenType(Word);
						AddLexical(FLspSemanticSpan{StartLine, StartColumn, Column, Type});
					}
					continue;
				}
				if (bRecoverLexicalTokens && ((Source[Index] >= '0' && Source[Index] <= '9') || (Source[Index] == '.' && Index + 1 < Source.size() && Source[Index + 1] >= '0' && Source[Index + 1] <= '9')))
				{
					const std::uint32_t StartLine = Line;
					const std::uint32_t StartColumn = Column;
					int NumberBase = 10;
					bool bFloat = false;
					const auto ConsumeDigits = [&]()
					{
						while (Index < Source.size() && ((Source[Index] >= '0' && Source[Index] <= '9') || Source[Index] == '_'))
						{
							Advance();
						}
					};
					if (Source[Index] == '0' && Index + 1 < Source.size() && (Source[Index + 1] == 'x' || Source[Index + 1] == 'X'))
					{
						NumberBase = 16;
						Advance();
						Advance();
						while (Index < Source.size() && (std::isxdigit(static_cast<unsigned char>(Source[Index])) != 0 || Source[Index] == '_'))
						{
							Advance();
						}
					}
					else if (Source[Index] == '0' && Index + 1 < Source.size() && (Source[Index + 1] == 'b' || Source[Index + 1] == 'B'))
					{
						NumberBase = 2;
						Advance();
						Advance();
						while (Index < Source.size() && (Source[Index] == '0' || Source[Index] == '1' || Source[Index] == '_'))
						{
							Advance();
						}
					}
					else
					{
						if (Source[Index] == '.')
						{
							bFloat = true;
							Advance();
						}
						ConsumeDigits();
						if (Index < Source.size() && Source[Index] == '.')
						{
							bFloat = true;
							Advance();
							ConsumeDigits();
						}
						if (Index < Source.size() && (Source[Index] == 'e' || Source[Index] == 'E'))
						{
							bFloat = true;
							Advance();
							if (Index < Source.size() && (Source[Index] == '+' || Source[Index] == '-'))
							{
								Advance();
							}
							ConsumeDigits();
						}
					}
					if (NumberBase == 10 && Index < Source.size() && (Source[Index] == 'f' || Source[Index] == 'F'))
					{
						bFloat = true;
						Advance();
					}
					if (!bFloat)
					{
						const std::string_view Remaining = Source.substr(Index);
						if (Remaining.substr(0, 3) == "i64" || Remaining.substr(0, 3) == "I64" || Remaining.substr(0, 3) == "u64" || Remaining.substr(0, 3) == "U64")
						{
							Advance();
							Advance();
							Advance();
						}
						else if (Index < Source.size() && (Source[Index] == 'u' || Source[Index] == 'U' || Source[Index] == 'l' || Source[Index] == 'L'))
						{
							Advance();
							if (Index < Source.size() && (Source[Index] == 'u' || Source[Index] == 'U' || Source[Index] == 'l' || Source[Index] == 'L'))
							{
								Advance();
							}
						}
					}
					AddLexical(FLspSemanticSpan{StartLine, StartColumn, Column, 18}); // number
					continue;
				}
				if (Source[Index] != '/' || Index + 1 >= Source.size())
				{
					Advance();
					continue;
				}
				if (Source[Index + 1] == '/')
				{
					const std::uint32_t StartLine = Line;
					const std::uint32_t StartColumn = Column;
					while (Index < Source.size() && Source[Index] != '\n')
					{
						Advance();
					}
					AddLexical(FLspSemanticSpan{
					    StartLine, StartColumn, EndColumnBeforeLineFeed(), 19}); // comment
					continue;
				}
				if (Source[Index + 1] != '*')
				{
					Advance();
					continue;
				}
				std::uint32_t SegmentLine = Line;
				std::uint32_t SegmentColumn = Column;
				bool bClosed = false;
				Advance();
				Advance();
				while (Index < Source.size())
				{
					if (Source[Index] == '*' && Index + 1 < Source.size() && Source[Index + 1] == '/')
					{
						Advance();
						Advance();
						AddLexical(FLspSemanticSpan{SegmentLine, SegmentColumn, Column, 19});
						bClosed = true;
						break;
					}
					if (Source[Index] == '\n')
					{
						AddLexical(FLspSemanticSpan{
						    SegmentLine, SegmentColumn, EndColumnBeforeLineFeed(), 19});
						Advance();
						SegmentLine = Line;
						SegmentColumn = Column;
						continue;
					}
					Advance();
				}
				if (!bClosed && Column > SegmentColumn)
				{
					AddLexical(FLspSemanticSpan{SegmentLine, SegmentColumn, Column, 19});
				}
			}

			// Classify normal lexer tokens after identifying opaque directive text.
			// Discard a whole literal that began in a diagnostic message, even if the
			// ordinary lexer incorrectly extended it across subsequent source lines.
			for (const VeroScript::FToken& Token : LexicalTokens)
			{
				CheckEncodingCancellation();
				if (OverlapsInterval(DirectiveMessages, FLspSemanticSpan{Token.Location.Line, Token.Location.Column, Token.Location.Column + 1u, 17}))
				{
					continue;
				}
				int Type = -1;
				if (Token.Kind == VeroScript::ETokenKind::Keyword)
				{
					Type = KeywordSemanticTokenType(Token.Lexeme);
				}
				else if (Token.Kind == VeroScript::ETokenKind::BooleanLiteral || Token.Kind == VeroScript::ETokenKind::NullptrLiteral)
				{
					Type = 12;
				}
				else if (Token.Kind == VeroScript::ETokenKind::StringLiteral || Token.Kind == VeroScript::ETokenKind::WStringLiteral || Token.Kind == VeroScript::ETokenKind::CharacterLiteral)
				{
					Type = 17;
				}
				else if (Token.Kind == VeroScript::ETokenKind::IntegerLiteral || Token.Kind == VeroScript::ETokenKind::FloatLiteral)
				{
					Type = 18;
				}
				if (Type >= 0)
				{
					AddLexicalToken(Token, Type);
				}
			}

			// Directives are not part of the parsed AST, but they remain meaningful
			// while the document is incomplete. Color the directive head separately
			// from macro names. Existing semantic/string/comment spans win on overlap,
			// so a line-start '#' inside a raw string is never misclassified.
			std::unordered_set<std::string> SourceMacroNames;
			std::size_t LineOffset = 0;
			std::uint32_t PhysicalLine = 1;
			const auto IsIdentifierStart = [](const char Character)
			{
				return (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || Character == '_';
			};
			const auto IsIdentifierPart = [&IsIdentifierStart](const char Character)
			{
				return IsIdentifierStart(Character) || (Character >= '0' && Character <= '9');
			};
			const auto LineEndsWithContinuation = [&](const std::size_t Begin, const std::size_t End)
			{
				std::size_t TrimEnd = End;
				if (TrimEnd > Begin && Source[TrimEnd - 1] == '\r')
				{
					--TrimEnd;
				}
				return TrimEnd > Begin && Source[TrimEnd - 1] == '\\';
			};
			const auto RecordMacroNameAt = [&](std::size_t& ScanCursor, const std::size_t LineStart,
			                                   const std::size_t ScanEnd, const bool bRecordSourceName)
			{
				const std::size_t NameStart = ScanCursor;
				if (NameStart < ScanEnd && IsIdentifierStart(Source[NameStart]))
				{
					while (ScanCursor < ScanEnd && IsIdentifierPart(Source[ScanCursor]))
					{
						CheckEncodingCancellation();
						++ScanCursor;
					}
					const std::string Name(Source.substr(NameStart, ScanCursor - NameStart));
					if (bRecordSourceName)
					{
						SourceMacroNames.insert(Name);
					}
					AddLexical(FLspSemanticSpan{
					    PhysicalLine,
					    static_cast<std::uint32_t>(NameStart - LineStart + 1),
					    static_cast<std::uint32_t>(ScanCursor - LineStart + 1),
					    11}); // macro
					return true;
				}
				return false;
			};
			bool bPendingExportDefine = false;
			bool bPendingExportDefineHasSpace = false;
			bool bPendingMacroName = false;
			bool bPendingMacroNameRecord = false;
			while (LineOffset < Source.size())
			{
				CheckEncodingCancellation();
				const std::size_t Newline = Source.find('\n', LineOffset);
				const std::size_t LineEnd = Newline == std::string_view::npos
				    ? Source.size()
				    : Newline;
				const bool bLineContinues = LineEndsWithContinuation(LineOffset, LineEnd);
				const std::size_t ContentEnd = bLineContinues
				    ? (LineEnd > LineOffset && Source[LineEnd - 1] == '\r' ? LineEnd - 2 : LineEnd - 1)
				    : (LineEnd > LineOffset && Source[LineEnd - 1] == '\r' ? LineEnd - 1 : LineEnd);
				std::size_t Cursor = LineOffset;
				while (Cursor < ContentEnd && (Source[Cursor] == ' ' || Source[Cursor] == '\t'))
				{
					CheckEncodingCancellation();
					++Cursor;
				}
				if (bPendingExportDefine)
				{
					const bool bHasLeadingSpace = Cursor > LineOffset;
					bPendingExportDefine = false;
					if (Cursor < ContentEnd && (bPendingExportDefineHasSpace || bHasLeadingSpace) &&
					    IsIdentifierStart(Source[Cursor]))
					{
						const std::size_t SecondStart = Cursor;
						while (Cursor < ContentEnd && IsIdentifierPart(Source[Cursor]))
						{
							CheckEncodingCancellation();
							++Cursor;
						}
						if (Source.substr(SecondStart, Cursor - SecondStart) == "define")
						{
							RegisterInterval(DirectiveHeads, FLspSemanticSpan{
							    PhysicalLine,
							    static_cast<std::uint32_t>(SecondStart - LineOffset + 1),
							    static_cast<std::uint32_t>(Cursor - LineOffset + 1),
							    20});
							while (Cursor < ContentEnd && (Source[Cursor] == ' ' || Source[Cursor] == '\t'))
							{
								CheckEncodingCancellation();
								++Cursor;
							}
							if (!RecordMacroNameAt(Cursor, LineOffset, ContentEnd, true) &&
							    Cursor == ContentEnd && bLineContinues)
							{
								bPendingMacroName = true;
								bPendingMacroNameRecord = true;
							}
						}
					}
					else if (Cursor == ContentEnd && bLineContinues)
					{
						bPendingExportDefine = true;
						bPendingExportDefineHasSpace = bPendingExportDefineHasSpace || bHasLeadingSpace;
					}
				}
				else if (bPendingMacroName)
				{
					const bool bRecord = bPendingMacroNameRecord;
					bPendingMacroName = false;
					bPendingMacroNameRecord = false;
					if (!RecordMacroNameAt(Cursor, LineOffset, ContentEnd, bRecord) &&
					    Cursor == ContentEnd && bLineContinues)
					{
						bPendingMacroName = true;
						bPendingMacroNameRecord = bRecord;
					}
				}
				else if (Cursor < ContentEnd && Source[Cursor] == '#')
				{
					const std::uint32_t HashColumn = static_cast<std::uint32_t>(Cursor - LineOffset + 1);
					const FLspSemanticSpan HashSpan{PhysicalLine, HashColumn, HashColumn + 1u, 20};
					const bool bInsideLiteralOrComment = OverlapsInterval(LiteralsAndComments, HashSpan);
					if (!bInsideLiteralOrComment)
					{
						std::size_t DirectiveStart = ++Cursor;
						while (DirectiveStart < ContentEnd && (Source[DirectiveStart] == ' ' || Source[DirectiveStart] == '\t'))
						{
							CheckEncodingCancellation();
							++DirectiveStart;
						}
						std::size_t DirectiveEnd = DirectiveStart;
						while (DirectiveEnd < ContentEnd && IsIdentifierPart(Source[DirectiveEnd]))
						{
							CheckEncodingCancellation();
							++DirectiveEnd;
						}
						const std::string_view Directive =
						    Source.substr(DirectiveStart, DirectiveEnd - DirectiveStart);
						std::size_t HeadEnd = DirectiveEnd;
						bool bIsDefineDirective = (Directive == "define");
						bool bIsMacroNameDirective =
						    bIsDefineDirective || Directive == "undef" || Directive == "ifdef" || Directive == "ifndef";

						Cursor = DirectiveEnd;
						while (Cursor < ContentEnd && (Source[Cursor] == ' ' || Source[Cursor] == '\t'))
						{
							CheckEncodingCancellation();
							++Cursor;
						}
						if (Directive == "export")
						{
							const bool bHasSpace = Cursor > DirectiveEnd;
							if (bHasSpace && Cursor < ContentEnd && IsIdentifierStart(Source[Cursor]))
							{
								const std::size_t SecondStart = Cursor;
								std::size_t SecondEnd = SecondStart;
								while (SecondEnd < ContentEnd && IsIdentifierPart(Source[SecondEnd]))
								{
									CheckEncodingCancellation();
									++SecondEnd;
								}
								if (Source.substr(SecondStart, SecondEnd - SecondStart) == "define")
								{
									HeadEnd = SecondEnd;
									Cursor = SecondEnd;
									while (Cursor < ContentEnd && (Source[Cursor] == ' ' || Source[Cursor] == '\t'))
									{
										CheckEncodingCancellation();
										++Cursor;
									}
									bIsDefineDirective = true;
									bIsMacroNameDirective = true;
								}
							}
							else if (Cursor == ContentEnd && bLineContinues)
							{
								bPendingExportDefine = true;
								bPendingExportDefineHasSpace = bHasSpace;
							}
						}
						RegisterInterval(DirectiveHeads, FLspSemanticSpan{PhysicalLine, HashColumn, static_cast<std::uint32_t>(HeadEnd - LineOffset + 1), 20}); // preprocessor

						if (Directive == "error" || Directive == "warning")
						{
							const std::size_t MessageEnd = ContentEnd;
							if (MessageEnd > Cursor)
							{
								RegisterInterval(DirectiveMessages, FLspSemanticSpan{PhysicalLine, static_cast<std::uint32_t>(Cursor - LineOffset + 1), static_cast<std::uint32_t>(MessageEnd - LineOffset + 1), 17});
							}
						}
						if (bIsMacroNameDirective)
						{
							if (!RecordMacroNameAt(Cursor, LineOffset, ContentEnd, bIsDefineDirective) &&
							    Cursor == ContentEnd && bLineContinues)
							{
								bPendingMacroName = true;
								bPendingMacroNameRecord = bIsDefineDirective;
							}
						}
						else if (Directive == "if" || Directive == "elif")
						{
							while (Cursor < ContentEnd)
							{
								CheckEncodingCancellation();
								if (!IsIdentifierStart(Source[Cursor]))
								{
									++Cursor;
									continue;
								}
								const std::size_t NameStart = Cursor++;
								while (Cursor < ContentEnd && IsIdentifierPart(Source[Cursor]))
								{
									CheckEncodingCancellation();
									++Cursor;
								}
								const std::string Name(Source.substr(NameStart, Cursor - NameStart));
								if (Name == "defined")
								{
									AddLexical(FLspSemanticSpan{
									    PhysicalLine,
									    static_cast<std::uint32_t>(NameStart - LineOffset + 1),
									    static_cast<std::uint32_t>(Cursor - LineOffset + 1),
									    20});
									continue;
								}
								AddLexical(FLspSemanticSpan{
								    PhysicalLine,
								    static_cast<std::uint32_t>(NameStart - LineOffset + 1),
								    static_cast<std::uint32_t>(Cursor - LineOffset + 1),
								    11});
							}
						}
					}
				}
				if (Newline == std::string_view::npos)
				{
					break;
				}
				LineOffset = Newline + 1;
				++PhysicalLine;
			}
			if (!SourceMacroNames.empty())
			{
				// Preserve physical byte offsets while preventing textual directive
				// markers from swallowing macro references on subsequent code lines.
				VeroScript::VeroScriptLexer MacroLexer(DirectiveLexicalSource.empty()
				        ? Source
				        : std::string_view(DirectiveLexicalSource),
				    "<semantic-macros>");
				for (const VeroScript::FToken& Token : MacroLexer.Tokenize())
				{
					CheckEncodingCancellation();
					if (Token.Kind == VeroScript::ETokenKind::Identifier && SourceMacroNames.find(std::string(Token.Lexeme)) != SourceMacroNames.end())
					{
						AddLexicalToken(Token, 11); // macro
					}
				}
			}
			// The interval indexes are no longer needed while building the
			// output array; release their nodes before that allocation grows.
			// Diagnostic directive payloads are text, including words such as `this`,
			// quotes and comment markers. Override ordinary lexer/AST classifications.
			Spans.erase(std::remove_if(Spans.begin(), Spans.end(), [&](const FLspSemanticSpan& Span)
			{
				CheckEncodingCancellation();
				return OverlapsInterval(DirectiveMessages, Span) || OverlapsInterval(DirectiveHeads, Span);
			}),
			    Spans.end());
			for (const auto& Message : DirectiveMessages)
			{
				CheckEncodingCancellation();
				Spans.push_back(FLspSemanticSpan{Message.first.first, Message.first.second, Message.second, 17});
			}
			for (const auto& Head : DirectiveHeads)
			{
				CheckEncodingCancellation();
				Spans.push_back(FLspSemanticSpan{Head.first.first, Head.first.second, Head.second, 20});
			}
			Occupied.clear();
			LiteralsAndComments.clear();
			DirectiveMessages.clear();
			DirectiveHeads.clear();

			std::sort(Spans.begin(), Spans.end(), [&](const FLspSemanticSpan& Left, const FLspSemanticSpan& Right)
			{
				CheckEncodingCancellation();
				if (Left.Line != Right.Line)
				{
					return Left.Line < Right.Line;
				}
				if (Left.StartColumn != Right.StartColumn)
				{
					return Left.StartColumn < Right.StartColumn;
				}
				if (Left.EndColumn != Right.EndColumn)
				{
					return Left.EndColumn < Right.EndColumn;
				}
				return Left.Type < Right.Type;
			});
			// LSP semantic token streams may not contain overlapping records. The
			// semantic query normally emits disjoint identifiers, but recovery on an
			// incomplete declaration can conservatively classify the same span twice.
			// Keep the first (most specific after the ordering above) so a temporary
			// syntax error cannot produce an invalid delta stream at the client.
			std::size_t DisjointCount = 0;
			for (std::size_t SpanIndex = 0; SpanIndex < Spans.size(); ++SpanIndex)
			{
				CheckEncodingCancellation();
				if (DisjointCount != 0 && SemanticSpansOverlap(Spans[DisjointCount - 1u], Spans[SpanIndex]))
				{
					continue;
				}
				Spans[DisjointCount++] = Spans[SpanIndex];
			}
			Spans.resize(DisjointCount);
			FJson::FArray Data;
			Data.reserve(Spans.size() * 5u);
			std::uint32_t IndexedLine = 0;
			std::size_t NextLineStart = 0;
			std::string_view IndexedSourceLine;
			std::size_t Utf16ByteOffset = 0;
			std::uint32_t Utf16Units = 0;
			// Spans is ordered and disjoint. Advance both
			// cursors only forward, avoiding a byte-sized table for long lines.
			const auto AdvanceToLine = [&](const std::uint32_t OneBasedLine)
			{
				while (IndexedLine < OneBasedLine && NextLineStart <= Source.size())
				{
					CheckEncodingCancellation();
					const std::size_t Newline = Source.find('\n', NextLineStart);
					std::size_t End = Newline == std::string_view::npos
					    ? Source.size()
					    : Newline;
					if (End > NextLineStart && Source[End - 1u] == '\r')
					{
						--End;
					}
					IndexedSourceLine = Source.substr(NextLineStart, End - NextLineStart);
					NextLineStart = Newline == std::string_view::npos
					    ? Source.size() + 1u
					    : Newline + 1u;
					++IndexedLine;
				}
				if (IndexedLine < OneBasedLine)
				{
					IndexedSourceLine = {};
				}
				IndexedLine = OneBasedLine;
				Utf16ByteOffset = 0;
				Utf16Units = 0;
			};
			const auto Utf16Column = [&](const std::uint32_t OneBasedColumn)
			{
				const std::size_t ByteLimit = (std::min)(IndexedSourceLine.size(),
				    static_cast<std::size_t>(OneBasedColumn > 0
				            ? OneBasedColumn - 1u
				            : 0u));
				while (Utf16ByteOffset < ByteLimit)
				{
					CheckEncodingCancellation();
					const auto [CodePoint, Length] = DecodeUtf8(
					    IndexedSourceLine, Utf16ByteOffset);
					if (Utf16ByteOffset + Length > ByteLimit)
					{
						break;
					}
					Utf16Units += CodePoint > 0xFFFFu ? 2u : 1u;
					Utf16ByteOffset += Length;
				}
				return Utf16Units;
			};
			std::uint32_t PreviousLine = 0;
			std::uint32_t PreviousCharacter = 0;
			bool bFirst = true;
			for (const FLspSemanticSpan& Span : Spans)
			{
				CheckEncodingCancellation();
				if (Span.Line != IndexedLine)
				{
					AdvanceToLine(Span.Line);
				}
				const std::uint32_t LspLine = Span.Line - 1u;
				const std::uint32_t Character = Utf16Column(Span.StartColumn);
				const std::uint32_t EndCharacter = Utf16Column(Span.EndColumn);
				const std::uint32_t DeltaLine = bFirst ? LspLine : LspLine - PreviousLine;
				const std::uint32_t DeltaStart = bFirst || DeltaLine != 0
				    ? Character
				    : Character - PreviousCharacter;
				Data.push_back(FJson::Number(static_cast<double>(DeltaLine)));
				Data.push_back(FJson::Number(static_cast<double>(DeltaStart)));
				Data.push_back(FJson::Number(static_cast<double>(EndCharacter - Character)));
				Data.push_back(FJson::Number(static_cast<double>(Span.Type)));
				Data.push_back(FJson::Number(Span.Modifiers));
				PreviousLine = LspLine;
				PreviousCharacter = Character;
				bFirst = false;
			}
			return Data;
		}

		// Whole-buffer edits use LSP's physical line separators directly. Core
		// byte columns intentionally follow a different convention for lone CRs.
		FJson FullDocumentRangeToJson(const std::string_view Source)
		{
			std::uint32_t Line = 0, Character = 0;
			std::size_t NextCancellationCheck = 0;
			for (std::size_t Index = 0; Index < Source.size();)
			{
				if (Index >= NextCancellationCheck)
				{
					CheckAnalysisCancellation();
					NextCancellationCheck = Index + 2048;
				}
				if (Source[Index] == '\r' || Source[Index] == '\n')
				{
					const bool CR = Source[Index++] == '\r';
					if (CR && Index < Source.size() && Source[Index] == '\n')
					{
						++Index;
					}
					++Line;
					Character = 0;
				}
				else
				{
					const auto [CodePoint, Length] = DecodeUtf8(Source, Index);
					Character += CodePoint > 0xFFFFu ? 2u : 1u;
					Index += Length;
				}
			}
			return FJson::Object({{"start", FJson::Object({{"line", FJson::Number(0)}, {"character", FJson::Number(0)}})},
			    {"end", FJson::Object({{"line", FJson::Number(Line)}, {"character", FJson::Number(Character)}})}});
		}

		std::size_t LspPositionToSourceOffset(const std::string_view Source, const FJson& Position)
		{
			const auto TargetLine = static_cast<std::uint32_t>((std::max)(0, Position.GetInt("line", 0)));
			const auto TargetCharacter = static_cast<std::uint32_t>((std::max)(0, Position.GetInt("character", 0)));
			std::size_t Offset = 0;
			for (std::uint32_t Line = 0; Line < TargetLine && Offset < Source.size(); ++Line)
			{
				CheckAnalysisCancellation();
				const auto Newline = Source.find_first_of("\r\n", Offset);
				if (Newline == std::string_view::npos) return Source.size();
				Offset = Newline + 1;
				if (Source[Newline] == '\r' && Offset < Source.size() && Source[Offset] == '\n')
				{
					++Offset;
				}
			}
			std::uint32_t Character = 0;
			std::size_t NextCancellationCheck = Offset;
			while (Offset < Source.size() && Source[Offset] != '\r' && Source[Offset] != '\n' && Character < TargetCharacter)
			{
				if (Offset >= NextCancellationCheck)
				{
					CheckAnalysisCancellation();
					NextCancellationCheck = Offset + 2048;
				}
				const auto [CodePoint, Length] = DecodeUtf8(Source, Offset);
				const auto Units = CodePoint > 0xFFFFu ? 2u : 1u;
				if (Character + Units > TargetCharacter)
				{
					break;
				}
				Character += Units;
				Offset += Length;
			}
			return Offset;
		}

		bool HasBareCarriageReturn(const std::string_view Source)
		{
			std::size_t NextCancellationCheck = 0;
			for (auto Offset = Source.find('\r'); Offset != std::string_view::npos;
			    Offset = Source.find('\r', Offset + 1))
			{
				if (Offset >= NextCancellationCheck)
				{
					CheckAnalysisCancellation();
					NextCancellationCheck = Offset + 2048;
				}
				if (Offset + 1 == Source.size() || Source[Offset + 1] != '\n') return true;
			}
			return false;
		}

		bool CaseInsensitiveContains(const std::string_view Haystack, const std::string_view Needle)
		{
			if (Needle.empty())
			{
				return true;
			}
			if (Needle.size() > Haystack.size())
			{
				return false;
			}
			const auto ToLower = [](const unsigned char C)
			{
				return static_cast<char>(std::tolower(C));
			};
			for (std::size_t Index = 0; Index + Needle.size() <= Haystack.size(); ++Index)
			{
				bool bMatch = true;
				for (std::size_t Offset = 0; Offset < Needle.size(); ++Offset)
				{
					if (ToLower(static_cast<unsigned char>(Haystack[Index + Offset])) != ToLower(static_cast<unsigned char>(Needle[Offset])))
					{
						bMatch = false;
						break;
					}
				}
				if (bMatch)
				{
					return true;
				}
			}
			return false;
		}

		bool CaseInsensitiveStartsWith(const std::string_view Value, const std::string_view Prefix)
		{
			if (Prefix.size() > Value.size())
			{
				return false;
			}
			return CaseInsensitiveContains(Value.substr(0, Prefix.size()), Prefix);
		}

		bool CaseInsensitiveSubsequence(const std::string_view Haystack, const std::string_view Needle)
		{
			if (Needle.empty())
			{
				return true;
			}
			std::size_t NeedleIndex = 0;
			for (const unsigned char Character : Haystack)
			{
				if (std::tolower(Character) == std::tolower(static_cast<unsigned char>(Needle[NeedleIndex])))
				{
					if (++NeedleIndex == Needle.size())
					{
						return true;
					}
				}
			}
			return false;
		}

		std::string NormalizeQualifiedSeparators(const std::string_view Value)
		{
			// The parser/outliner historically uses `.` for some nested namespace
			// display names while VeroScript source uses `::`. Treat both as one
			// canonical query spelling without changing the display name returned to
			// clients (which preserves existing protocol behavior).
			std::string Result;
			Result.reserve(Value.size());
			for (std::size_t Index = 0; Index < Value.size(); ++Index)
			{
				if (Value[Index] == ':' && Index + 1u < Value.size() && Value[Index + 1u] == ':')
				{
					Result.push_back('.');
					++Index;
					continue;
				}
				Result.push_back(Value[Index]);
			}
			return Result;
		}

		int WorkspaceSymbolMatchScore(const FWorkspaceSymbol& Symbol, const std::string_view Query)
		{
			if (Query.empty())
			{
				return 0;
			}
			const std::string QualifiedName = Symbol.ContainerName.empty()
			    ? Symbol.Name
			    : Symbol.ContainerName + "::" + Symbol.Name;
			const std::string LegacyDottedName = Symbol.ContainerName.empty()
			    ? Symbol.Name
			    : Symbol.ContainerName + "." + Symbol.Name;
			const std::string CanonicalName = NormalizeQualifiedSeparators(Symbol.Name);
			const std::string CanonicalQualifiedName =
			    NormalizeQualifiedSeparators(QualifiedName);
			const std::string CanonicalContainerName =
			    NormalizeQualifiedSeparators(Symbol.ContainerName);
			int Score = 0;
			std::size_t Offset = 0;
			while (Offset < Query.size())
			{
				while (Offset < Query.size() && std::isspace(static_cast<unsigned char>(Query[Offset])))
				{
					++Offset;
				}
				const std::size_t Start = Offset;
				while (Offset < Query.size() && !std::isspace(static_cast<unsigned char>(Query[Offset])))
				{
					++Offset;
				}
				if (Start == Offset)
				{
					break;
				}

				const std::string CanonicalToken =
				    NormalizeQualifiedSeparators(Query.substr(Start, Offset - Start));
				const std::string_view Token = CanonicalToken;
				// Prefer symbol-name matches before container/detail/file matches. This
				// makes Ctrl+T-like callers stable without hiding qualified matches.
				if (CanonicalName.size() == Token.size() && CaseInsensitiveStartsWith(CanonicalName, Token))
				{
					Score += 0;
				}
				else if (CaseInsensitiveStartsWith(CanonicalName, Token))
				{
					Score += 10;
				}
				else if (CaseInsensitiveStartsWith(CanonicalQualifiedName, Token))
				{
					Score += 20;
				}
				else if (CaseInsensitiveStartsWith(CanonicalContainerName, Token))
				{
					Score += 30;
				}
				else if (CaseInsensitiveContains(CanonicalName, Token))
				{
					Score += 40;
				}
				else if (CaseInsensitiveContains(CanonicalQualifiedName, Token))
				{
					Score += 50;
				}
				else if (CaseInsensitiveContains(LegacyDottedName, Token))
				{
					Score += 55;
				}
				else if (CaseInsensitiveSubsequence(CanonicalName, Token) || CaseInsensitiveSubsequence(CanonicalQualifiedName, Token))
				{
					// Fuzzy matches remain below complete text matches, but make short
					// Ctrl+T-style queries useful without discarding semantic ranking.
					Score += 70;
				}
				else
				{
					// A match that only came from detail/file metadata is useful, but a
					// fuzzy match against the semantic name is still the better result.
					Score += 80;
				}
			}
			return Score;
		}

		bool IsHierarchyTypeKind(const EOutlineSymbolKind Kind)
		{
			return Kind == EOutlineSymbolKind::Class || Kind == EOutlineSymbolKind::Struct || Kind == EOutlineSymbolKind::Interface;
		}

		std::string TypeStem(std::string_view Name)
		{
			const std::size_t Generic = Name.find('<');
			Name = Name.substr(0, Generic);
			while (!Name.empty() && std::isspace(static_cast<unsigned char>(Name.back())))
			{
				Name.remove_suffix(1);
			}
			return std::string(Name);
		}

		bool SameTypeStem(const std::string_view Left, const std::string_view Right)
		{
			return TypeStem(Left) == TypeStem(Right);
		}

		bool WorkspaceSymbolMatches(const FWorkspaceSymbol& Symbol, const std::string_view Query)
		{
			const std::string QualifiedName = Symbol.ContainerName.empty()
			    ? Symbol.Name
			    : Symbol.ContainerName + "::" + Symbol.Name;
			const std::string LegacyDottedName = Symbol.ContainerName.empty()
			    ? Symbol.Name
			    : Symbol.ContainerName + "." + Symbol.Name;
			const std::string CanonicalName = NormalizeQualifiedSeparators(Symbol.Name);
			const std::string CanonicalQualifiedName =
			    NormalizeQualifiedSeparators(QualifiedName);
			const std::string CanonicalContainerName =
			    NormalizeQualifiedSeparators(Symbol.ContainerName);
			std::size_t Offset = 0;
			while (Offset < Query.size())
			{
				while (Offset < Query.size() && std::isspace(static_cast<unsigned char>(Query[Offset])))
				{
					++Offset;
				}
				const std::size_t Start = Offset;
				while (Offset < Query.size() && !std::isspace(static_cast<unsigned char>(Query[Offset])))
				{
					++Offset;
				}
				if (Start == Offset)
				{
					break;
				}

				const std::string CanonicalToken =
				    NormalizeQualifiedSeparators(Query.substr(Start, Offset - Start));
				const std::string_view Token = CanonicalToken;
				if (!CaseInsensitiveContains(CanonicalName, Token) && !CaseInsensitiveContains(CanonicalQualifiedName, Token) && !CaseInsensitiveContains(LegacyDottedName, Token) && !CaseInsensitiveContains(CanonicalContainerName, Token) && !CaseInsensitiveContains(Symbol.Detail, Token) && !CaseInsensitiveContains(Symbol.FileLabel, Token))
				{
					if (!CaseInsensitiveSubsequence(CanonicalName, Token) && !CaseInsensitiveSubsequence(CanonicalQualifiedName, Token))
					{
						return false;
					}
				}
			}
			return true;
		}

		std::string WorkspaceSymbolId(const FWorkspaceSymbol& Symbol)
		{
			// Location plus semantic container/kind makes the id deterministic across
			// requests without relying on implementation-defined std::hash values.
			return std::to_string(static_cast<unsigned>(Symbol.Kind)) + '|' + Symbol.FileLabel + '|' + std::to_string(Symbol.Range.StartLine) + ':' + std::to_string(Symbol.Range.StartColumn) + '|' + Symbol.ContainerName + '|' + Symbol.Name;
		}
