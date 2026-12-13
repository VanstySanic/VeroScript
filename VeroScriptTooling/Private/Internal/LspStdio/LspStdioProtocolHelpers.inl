// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

		using Detail::FJson;
		using Detail::ParseJson;
		using Detail::ToJsonString;

		// ---- file:// URI <-> filesystem path (Windows drive letters + Unix abs paths)

		std::string PercentDecode(const std::string_view In)
		{
			std::string Out;
			Out.reserve(In.size());
			for (std::size_t Index = 0; Index < In.size(); ++Index)
			{
				const char C = In[Index];
				if (C == '%' && Index + 2 < In.size())
				{
					const auto HexValue = [](const char H) -> int
					{
						if (H >= '0' && H <= '9')
						{
							return H - '0';
						}
						if (H >= 'a' && H <= 'f')
						{
							return H - 'a' + 10;
						}
						if (H >= 'A' && H <= 'F')
						{
							return H - 'A' + 10;
						}
						return -1;
					};
					const int High = HexValue(In[Index + 1]);
					const int Low = HexValue(In[Index + 2]);
					if (High >= 0 && Low >= 0)
					{
						Out.push_back(static_cast<char>((High << 4) | Low));
						Index += 2;
						continue;
					}
				}
				Out.push_back(C);
			}
			return Out;
		}

		std::string PercentEncodePath(const std::string_view In)
		{
			static constexpr char Hex[] = "0123456789ABCDEF";
			std::string Out;
			Out.reserve(In.size());
			for (const unsigned char C : In)
			{
				const bool bUnreserved =
				    (C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9') || C == '-' || C == '_' || C == '.' || C == '~' || C == '/' || C == ':';
				if (bUnreserved)
				{
					Out.push_back(static_cast<char>(C));
				}
				else
				{
					Out.push_back('%');
					Out.push_back(Hex[(C >> 4) & 0x0Fu]);
					Out.push_back(Hex[C & 0x0Fu]);
				}
			}
			return Out;
		}

		#if defined(_WIN32)
		bool LooksLikeWindowsDriveRoot(const std::string_view Path)
		{
			return Path.size() >= 2 && std::isalpha(static_cast<unsigned char>(Path[0])) && Path[1] == ':';
		}
		#endif

		std::string UriToPath(const std::string& Uri)
		{
			static constexpr std::string_view Prefix = "file://";
			std::string Rest = Uri;
			bool bUncAuthority = false;
			bool bLocalAuthority = false;
			if (Rest.size() >= Prefix.size() && Rest.compare(0, Prefix.size(), Prefix) == 0)
			{
				Rest.erase(0, Prefix.size());
				// A file URI whose authority is non-empty represents a UNC host:
				// `file://server/share/a.vs` -> `//server/share/a.vs`.
				bUncAuthority = !Rest.empty() && Rest.front() != '/';
				if (bUncAuthority)
				{
					const std::size_t Slash = Rest.find('/');
					const std::string_view Authority(Rest.data(),
					    Slash == std::string::npos ? Rest.size() : Slash);
					constexpr std::string_view LocalHost = "localhost";
					bLocalAuthority = std::equal(Authority.begin(), Authority.end(),
					    LocalHost.begin(), LocalHost.end(), [](const char Left, const char Right)
					{
						return std::tolower(static_cast<unsigned char>(Left)) == Right;
					});
				}
			}
			Rest = PercentDecode(Rest);
			#if defined(_WIN32)
			for (char& C : Rest)
			{
				if (C == '\\')
				{
					C = '/';
				}
			}
			#endif
			if (bLocalAuthority)
			{
				const auto Slash = Rest.find('/');
				#if defined(_WIN32)
				const auto LocalPath = Slash == std::string::npos
				    ? std::string_view{} : std::string_view(Rest).substr(Slash + 1);
				// A drive-absolute localhost URI is local. Preserve localhost UNC shares.
				if (LocalPath.size() >= 3 && LooksLikeWindowsDriveRoot(LocalPath) && LocalPath[2] == '/')
				{
					Rest.erase(0, Slash);
					bUncAuthority = false;
				}
				#else
				// RFC 8089 treats localhost exactly as an empty authority.
				Rest = Slash == std::string::npos ? "/" : Rest.substr(Slash);
				bUncAuthority = false;
				#endif
			}
			#if defined(_WIN32)
			// "/d:/foo/bar" (leading slash before a Windows drive letter) -> "d:/foo/bar".
			if (!Rest.empty() && Rest.front() == '/' && LooksLikeWindowsDriveRoot(std::string_view(Rest).substr(1)))
			{
				Rest.erase(Rest.begin());
			}
			#endif
			if (bUncAuthority)
			{
				Rest.insert(0, "//");
			}
			return Rest;
		}

		std::string PathToUri(const std::string& Path)
		{
			if (Path.rfind("<vslib:", 0) == 0) return {};
			if (Path.rfind("veroscript-generated:", 0) == 0) return Path;
			if (Path.rfind("veroscript-module:/", 0) == 0)
			{
				return "veroscript-module:" + PercentEncodePath(std::string_view(Path).substr(18));
			}

			std::string Normalized = Path;
			#if defined(_WIN32)
			for (char& C : Normalized)
			{
				if (C == '\\')
				{
					C = '/';
				}
			}
			#endif
			if (Normalized.size() >= 2u && Normalized[0] == '/' && Normalized[1] == '/')
			{
				return "file:" + PercentEncodePath(Normalized);
			}
			std::string Uri = "file://";
			if (Normalized.empty() || Normalized.front() != '/')
			{
				Uri += '/';
			}
			Uri += PercentEncodePath(Normalized);
			return Uri;
		}

		// ---- Tooling <-> LSP coordinate / kind mapping

		std::string_view SourceLine(const std::string_view Source, const std::uint32_t OneBasedLine)
		{
			if (OneBasedLine == 0)
			{
				return {};
			}
			std::size_t Start = 0;
			for (std::uint32_t Line = 1; Line < OneBasedLine; ++Line)
			{
				Start = Source.find('\n', Start);
				if (Start == std::string_view::npos)
				{
					return {};
				}
				++Start;
			}
			std::size_t End = Source.find('\n', Start);
			if (End == std::string_view::npos)
			{
				End = Source.size();
			}
			if (End > Start && Source[End - 1] == '\r')
			{
				--End;
			}
			return Source.substr(Start, End - Start);
		}

		std::pair<std::uint32_t, std::size_t> DecodeUtf8(
		    const std::string_view Text,
		    const std::size_t Offset)
		{
			const auto Lead = static_cast<unsigned char>(Text[Offset]);
			std::size_t Length = 1;
			std::uint32_t CodePoint = Lead;
			if ((Lead & 0xE0u) == 0xC0u)
			{
				Length = 2;
				CodePoint = Lead & 0x1Fu;
			}
			else if ((Lead & 0xF0u) == 0xE0u)
			{
				Length = 3;
				CodePoint = Lead & 0x0Fu;
			}
			else if ((Lead & 0xF8u) == 0xF0u)
			{
				Length = 4;
				CodePoint = Lead & 0x07u;
			}
			if (Offset + Length > Text.size())
			{
				return {Lead, 1};
			}
			for (std::size_t Index = 1; Index < Length; ++Index)
			{
				const auto Continuation = static_cast<unsigned char>(Text[Offset + Index]);
				if ((Continuation & 0xC0u) != 0x80u)
				{
					return {Lead, 1};
				}
				CodePoint = (CodePoint << 6u) | (Continuation & 0x3Fu);
			}
			return {CodePoint, Length};
		}

		std::uint32_t Utf16CharacterToByteColumn(
		    const std::string_view Source,
		    const std::uint32_t OneBasedLine,
		    const std::uint32_t Utf16Character)
		{
			const std::string_view Line = SourceLine(Source, OneBasedLine);
			std::size_t ByteOffset = 0;
			std::uint32_t Units = 0;
			while (ByteOffset < Line.size() && Units < Utf16Character)
			{
				const auto [CodePoint, Length] = DecodeUtf8(Line, ByteOffset);
				const std::uint32_t NextUnits = Units + (CodePoint > 0xFFFFu ? 2u : 1u);
				if (NextUnits > Utf16Character)
				{
					break;
				}
				Units = NextUnits;
				ByteOffset += Length;
			}
			return static_cast<std::uint32_t>(ByteOffset) + 1u;
		}

		std::uint32_t ByteColumnToUtf16Character(
		    const std::string_view Source,
		    const std::uint32_t OneBasedLine,
		    const std::uint32_t OneBasedColumn)
		{
			const std::string_view Line = SourceLine(Source, OneBasedLine);
			const std::size_t ByteLimit = (std::min)(Line.size(),
			    static_cast<std::size_t>(OneBasedColumn > 0 ? OneBasedColumn - 1 : 0));
			std::size_t ByteOffset = 0;
			std::uint32_t Units = 0;
			while (ByteOffset < ByteLimit)
			{
				const auto [CodePoint, Length] = DecodeUtf8(Line, ByteOffset);
				if (ByteOffset + Length > ByteLimit)
				{
					break;
				}
				Units += CodePoint > 0xFFFFu ? 2u : 1u;
				ByteOffset += Length;
			}
			return Units;
		}

		std::uint32_t Utf16Length(const std::string_view Text)
		{
			std::uint32_t Units = 0;
			for (std::size_t Offset = 0; Offset < Text.size();)
			{
				const auto [CodePoint, Length] = DecodeUtf8(Text, Offset);
				Units += CodePoint > 0xFFFFu ? 2u : 1u;
				Offset += Length;
			}
			return Units;
		}

		void AddPresentationSpan(
		    FJson::FArray& Spans,
		    const std::string_view Text,
		    const std::size_t Start,
		    const std::size_t Length,
		    const std::string_view Classification)
		{
			if (Length == 0 || Start > Text.size() || Length > Text.size() - Start)
			{
				return;
			}
			Spans.push_back(FJson::Object({{"start", FJson::Number(Utf16Length(Text.substr(0, Start)))},
			    {"length", FJson::Number(Utf16Length(Text.substr(Start, Length)))},
			    {"classification", FJson::String(std::string(Classification))}}));
		}

		FJson BuildQualifiedCompletionPresentation(const FCompletionItem& Item)
		{
			const std::string Qualified = Item.LabelDescription + "::" + Item.Label;
			const char* LeafKind = "variable";
			switch (Item.Kind)
			{
			case EOutlineSymbolKind::Import:
			case EOutlineSymbolKind::Namespace:
				{
					LeafKind = "namespace";
					break;
				}
			case EOutlineSymbolKind::TypeAlias:
				{
					LeafKind = "type";
					break;
				}
			case EOutlineSymbolKind::Class:
				{
					LeafKind = "class";
					break;
				}
			case EOutlineSymbolKind::Struct:
				{
					LeafKind = "struct";
					break;
				}
			case EOutlineSymbolKind::Interface:
			case EOutlineSymbolKind::Concept:
				{
					LeafKind = "interface";
					break;
				}
			case EOutlineSymbolKind::Enum:
				{
					LeafKind = "enum";
					break;
				}
			case EOutlineSymbolKind::EnumMember:
				{
					LeafKind = "enumMember";
					break;
				}
			case EOutlineSymbolKind::Function:
				{
					LeafKind = "function";
					break;
				}
			case EOutlineSymbolKind::Method:
			case EOutlineSymbolKind::Constructor:
			case EOutlineSymbolKind::Destructor:
				{
					LeafKind = "method";
					break;
				}
			case EOutlineSymbolKind::Field:
				{
					LeafKind = "property";
					break;
				}
			case EOutlineSymbolKind::Constant:
				{
					LeafKind = "constant";
					break;
				}
			case EOutlineSymbolKind::Macro:
				{
					LeafKind = "macro";
					break;
				}
			case EOutlineSymbolKind::Keyword:
				{
					LeafKind = "keyword";
					break;
				}
			case EOutlineSymbolKind::Annotation:
				{
					LeafKind = "decorator";
					break;
				}
			case EOutlineSymbolKind::AnnotationArgument:
				{
					LeafKind = "decoratorArgument";
					break;
				}
			case EOutlineSymbolKind::Label:
				{
					LeafKind = "label";
					break;
				}
			default:
				{
					break;
				}
			}
			FJson::FArray LabelSpans;
			for (std::size_t Begin = 0; Begin < Item.LabelDescription.size();)
			{
				const std::size_t End = Item.LabelDescription.find("::", Begin);
				const std::size_t SegmentEnd = End == std::string::npos
				    ? Item.LabelDescription.size()
				    : End;
				AddPresentationSpan(
				    LabelSpans, Qualified, Begin, SegmentEnd - Begin, "namespace");
				Begin = End == std::string::npos ? Item.LabelDescription.size() : End + 2;
			}
			AddPresentationSpan(
			    LabelSpans, Qualified, Item.LabelDescription.size() + 2,
			    Item.Label.size(), LeafKind);
			FJson::FObject Presentation;
			Presentation["label"] = FJson::Object({{"text", FJson::String(Qualified)},
			    {"semanticSpans", FJson::Array(std::move(LabelSpans))}});

			// A qualified declaration may already be complete (stdlib metadata) or
			// use the symbol index's short type/signature form (user declarations).
			// Keep prose and ambiguous details on the ordinary fallback path.
			const bool bCallable = Item.Kind == EOutlineSymbolKind::Function || Item.Kind == EOutlineSymbolKind::Method;
			const bool bValue = Item.Kind == EOutlineSymbolKind::Variable || Item.Kind == EOutlineSymbolKind::Field || Item.Kind == EOutlineSymbolKind::Constant;
			const auto Trim = [](std::string_view Text)
			{
				while (!Text.empty() && std::isspace(static_cast<unsigned char>(Text.front())) != 0)
				{
					Text.remove_prefix(1);
				}
				while (!Text.empty() && std::isspace(static_cast<unsigned char>(Text.back())) != 0)
				{
					Text.remove_suffix(1);
				}
				return Text;
			};
			const auto IsSimpleType = [](const std::string_view Text)
			{
				// One-token type spellings are safe to turn into declarations;
				// prose and annotated details keep their existing fallback rendering.
				return !Text.empty() && (std::isalpha(static_cast<unsigned char>(Text.front())) != 0 || Text.front() == '_') && Text.find_first_of(" \t\r\n;{}=()\"'") == std::string_view::npos;
			};
			const auto IsSimpleDeclaredType = [&](std::string_view Text)
			{
				// Symbol-index details can retain declaration modifiers. Accept only
				// known modifiers before a single type, never arbitrary prose.
				Text = Trim(Text);
				while (true)
				{
					const std::size_t Space = Text.find_first_of(" \t");
					if (Space == std::string_view::npos)
					{
						return IsSimpleType(Text);
					}
					const std::string_view Word = Text.substr(0, Space);
					if (Word != "const" && Word != "constexpr" && Word != "static" && Word != "mutable" && Word != "virtual")
					{
						return false;
					}
					Text = Trim(Text.substr(Space + 1));
				}
			};
			const std::size_t FirstLineEnd = Item.Detail.find('\n');
			const std::string_view FirstLine(
			    Item.Detail.data(), FirstLineEnd == std::string::npos ? Item.Detail.size() : FirstLineEnd);
			// A return type may itself contain a parenthesized generic argument.
			// Select the call signature's opening parenthesis at template depth zero.
			std::size_t OpenParen = std::string::npos;
			std::size_t TemplateDepth = 0;
			for (std::size_t Index = 0; Index < FirstLine.size(); ++Index)
			{
				if (FirstLine[Index] == '<')
				{
					++TemplateDepth;
				}
				else if (FirstLine[Index] == '>' && TemplateDepth != 0)
				{
					--TemplateDepth;
				}
				else if (FirstLine[Index] == '(' && TemplateDepth == 0)
				{
					OpenParen = Index;
					break;
				}
			}
			std::string Declaration;
			std::size_t NameStart = std::string::npos;
			if (bCallable && OpenParen != std::string::npos)
			{
				const std::size_t Existing = FirstLine.rfind(Qualified, OpenParen);
				if (Existing != std::string::npos && Existing + Qualified.size() <= OpenParen && (Existing == 0 || std::isspace(static_cast<unsigned char>(FirstLine[Existing - 1])) != 0) && Trim(FirstLine.substr(Existing + Qualified.size(), OpenParen - Existing - Qualified.size())).empty())
				{
					Declaration = Item.Detail;
					NameStart = Existing;
					if (FirstLineEnd == std::string::npos && !Declaration.empty() && Declaration.back() == ')')
					{
						Declaration.push_back(';');
					}
				}
				else if (FirstLineEnd == std::string::npos)
				{
					const std::size_t CloseParen = FirstLine.rfind(')');
					const std::string_view Tail = CloseParen == std::string::npos
					    ? std::string_view{}
					    : Trim(FirstLine.substr(CloseParen + 1));
					if (CloseParen != std::string::npos && CloseParen > OpenParen && (Tail.empty() || Tail == ";"))
					{
						const std::string_view Prefix = Trim(FirstLine.substr(0, OpenParen));
						const std::size_t LeafStart = Prefix.rfind(Item.Label);
						const bool bHasUnqualifiedName = LeafStart != std::string::npos && LeafStart + Item.Label.size() == Prefix.size() && (LeafStart == 0 || std::isspace(static_cast<unsigned char>(Prefix[LeafStart - 1])) != 0);
						const std::string_view ReturnType = bHasUnqualifiedName
						    ? Trim(Prefix.substr(0, LeafStart))
						    : Prefix;
						if ((bHasUnqualifiedName && (ReturnType.empty() || IsSimpleDeclaredType(ReturnType))) || (!bHasUnqualifiedName && IsSimpleDeclaredType(ReturnType)))
						{
							Declaration = ReturnType.empty()
							    ? std::string()
							    : std::string(ReturnType) + ' ';
							NameStart = Declaration.size();
							Declaration += Qualified;
							Declaration += FirstLine.substr(OpenParen, CloseParen - OpenParen + 1);
							Declaration.push_back(';');
						}
					}
				}
			}
			else if (bValue && FirstLineEnd == std::string::npos && IsSimpleDeclaredType(FirstLine))
			{
				Declaration = std::string(Trim(FirstLine)) + ' ';
				NameStart = Declaration.size();
				Declaration += Qualified;
				Declaration.push_back(';');
			}
			if (NameStart != std::string::npos)
			{
				struct FSegment
				{
					std::size_t Start;
					std::size_t Length;
					const char* Classification;
				};
				std::vector<FSegment> Segments;
				// Cover the declaration and an optional canonical signature, but not
				// later prose such as "Requires import ...". Only lexically certain
				// categories are colored; arbitrary identifiers are not presumed types.
				std::size_t SyntaxEnd = Declaration.size();
				if (const std::size_t FirstNewline = Declaration.find('\n');
				    FirstNewline != std::string::npos)
				{
					SyntaxEnd = FirstNewline;
					const std::size_t SecondNewline = Declaration.find('\n', FirstNewline + 1);
					const std::string_view SecondLine(
					    Declaration.data() + FirstNewline + 1,
					    (SecondNewline == std::string::npos
					            ? Declaration.size()
					            : SecondNewline) -
					        FirstNewline - 1);
					if (SecondLine.find('(') != std::string_view::npos && SecondLine.find(')') != std::string_view::npos)
					{
						SyntaxEnd = SecondNewline == std::string::npos
						    ? Declaration.size()
						    : SecondNewline;
					}
				}
				VeroScript::VeroScriptLexer Lexer(
				    std::string_view(Declaration).substr(0, SyntaxEnd),
				    "<completion-presentation>");
				std::size_t LineStart = 0;
				std::uint32_t Line = 1;
				for (const VeroScript::FToken& Token : Lexer.Tokenize())
				{
					while (Line < Token.Location.Line && LineStart < Declaration.size())
					{
						const std::size_t Newline = Declaration.find('\n', LineStart);
						if (Newline == std::string::npos)
						{
							break;
						}
						LineStart = Newline + 1;
						++Line;
					}
					if (Token.Location.Line != Line || Token.Location.Column == 0)
					{
						continue;
					}
					const std::size_t Start = LineStart + Token.Location.Column - 1;
					if (Token.Kind == VeroScript::ETokenKind::Keyword)
					{
						Segments.push_back({Start, Token.Lexeme.size(),
						    VeroScript::IsContainerTypeKeyword(Token.Lexeme)
						        ? "type"
						        : "keyword"});
					}
					else if (Token.Kind == VeroScript::ETokenKind::BooleanLiteral || Token.Kind == VeroScript::ETokenKind::NullptrLiteral)
					{
						Segments.push_back({Start, Token.Lexeme.size(), "keyword"});
					}
					else if (Token.Kind == VeroScript::ETokenKind::StringLiteral || Token.Kind == VeroScript::ETokenKind::WStringLiteral || Token.Kind == VeroScript::ETokenKind::CharacterLiteral)
					{
						Segments.push_back({Start, Token.Lexeme.size(), "string"});
					}
					else if (Token.Kind == VeroScript::ETokenKind::IntegerLiteral || Token.Kind == VeroScript::ETokenKind::FloatLiteral)
					{
						Segments.push_back({Start, Token.Lexeme.size(), "number"});
					}
				}
				for (std::size_t Begin = 0; Begin < Item.LabelDescription.size();)
				{
					const std::size_t End = Item.LabelDescription.find("::", Begin);
					const std::size_t SegmentEnd = End == std::string::npos
					    ? Item.LabelDescription.size()
					    : End;
					Segments.push_back({NameStart + Begin,
					    SegmentEnd - Begin, "namespace"});
					Begin = End == std::string::npos ? Item.LabelDescription.size() : End + 2;
				}
				Segments.push_back({NameStart + Item.LabelDescription.size() + 2,
				    Item.Label.size(), LeafKind});
				std::sort(Segments.begin(), Segments.end(),
				    [](const FSegment& Left, const FSegment& Right)
				{
					return Left.Start < Right.Start;
				});
				FJson::FArray DetailSpans;
				std::size_t CoveredEnd = 0;
				for (const FSegment& Segment : Segments)
				{
					if (Segment.Start < CoveredEnd || Segment.Length == 0)
					{
						continue;
					}
					AddPresentationSpan(DetailSpans, Declaration,
					    Segment.Start, Segment.Length, Segment.Classification);
					CoveredEnd = Segment.Start + Segment.Length;
				}
				Presentation["detail"] = FJson::Object({{"text", FJson::String(std::move(Declaration))},
				    {"semanticSpans", FJson::Array(std::move(DetailSpans))}});
			}
			return FJson::Object(std::move(Presentation));
		}

		FTextPosition PositionFromJson(
		    const FJson& PositionObject,
		    const std::string_view Source)
		{
			FTextPosition Position;
			const std::int64_t RawLine = PositionObject.GetInt("line", 0);
			const std::int64_t RawCharacter = PositionObject.GetInt("character", 0);
			Position.Line = static_cast<std::uint32_t>(
			                    (std::min)(RawLine < 0 ? 0 : RawLine,
			                        static_cast<std::int64_t>(
			                            (std::numeric_limits<std::uint32_t>::max)() - 1u))) +
			    1u;
			Position.Column = Utf16CharacterToByteColumn(
			    Source,
			    Position.Line,
			    static_cast<std::uint32_t>(
			        (std::min)(RawCharacter < 0 ? 0 : RawCharacter,
			            static_cast<std::int64_t>(
			                (std::numeric_limits<std::uint32_t>::max)()))));
			return Position;
		}

		std::string IdentifierAtPosition(
		    const std::string_view Source,
		    const FTextPosition Position,
		    FTextRange* const OutRange = nullptr)
		{
			const std::string_view Line = SourceLine(Source, Position.Line);
			if (Line.empty())
			{
				return {};
			}

			auto IsIdentifier = [](const unsigned char Character)
			{
				return std::isalnum(Character) != 0 || Character == '_';
			};
			std::size_t Offset = (std::min)(Line.size(),
			    static_cast<std::size_t>(Position.Column > 0 ? Position.Column - 1 : 0));
			if (Offset == Line.size() || !IsIdentifier(static_cast<unsigned char>(Line[Offset])))
			{
				if (Offset == 0 || !IsIdentifier(static_cast<unsigned char>(Line[Offset - 1])))
				{
					return {};
				}
				--Offset;
			}

			std::size_t Start = Offset;
			while (Start > 0 && IsIdentifier(static_cast<unsigned char>(Line[Start - 1])))
			{
				--Start;
			}
			std::size_t End = Offset + 1;
			while (End < Line.size() && IsIdentifier(static_cast<unsigned char>(Line[End])))
			{
				++End;
			}
			if (OutRange)
			{
				OutRange->StartLine = Position.Line;
				OutRange->StartColumn = static_cast<std::uint32_t>(Start + 1);
				OutRange->EndLine = Position.Line;
				OutRange->EndColumn = static_cast<std::uint32_t>(End + 1);
			}
			return std::string(Line.substr(Start, End - Start));
		}

		FJson RangeToJson(const FTextRange& Range, const std::string_view Source)
		{
			const auto ZeroBasedLine = [](const std::uint32_t Line)
			{
				return Line == 0 ? 0u : Line - 1u;
			};
			FJson::FObject Start;
			Start["line"] = FJson::Number(static_cast<double>(ZeroBasedLine(Range.StartLine)));
			Start["character"] = FJson::Number(static_cast<double>(
			    ByteColumnToUtf16Character(Source, Range.StartLine, Range.StartColumn)));
			FJson::FObject End;
			End["line"] = FJson::Number(static_cast<double>(ZeroBasedLine(Range.EndLine)));
			End["character"] = FJson::Number(static_cast<double>(
			    ByteColumnToUtf16Character(Source, Range.EndLine, Range.EndColumn)));
			FJson::FObject Result;
			Result["start"] = FJson::Object(std::move(Start));
			Result["end"] = FJson::Object(std::move(End));
			return FJson::Object(std::move(Result));
		}

		FTextRange SelectionRangeForOutlineSymbol(
		    const FTextRange& DeclRange,
		    const std::string_view SymbolName,
		    const EOutlineSymbolKind Kind,
		    const std::string_view Source)
		{
			// The compact outline model retains declaration starts but not every
			// declaration's complete syntactic span. For an LSP selection range, a
			// zero-width point is not useful (and violates TypeHierarchyItem's intent).
			// Recover the declared spelling on its physical line without pretending to
			// know the enclosing block's full range.
			if (DeclRange.StartLine == 0 || SymbolName.empty() || DeclRange.EndLine != DeclRange.StartLine || DeclRange.EndColumn > DeclRange.StartColumn)
			{
				return DeclRange;
			}
			// Ordinary display names may carry a canonical namespace and formatted
			// template parameters. Only the declared identifier is present at this
			// source anchor, and whitespace inside the template header is arbitrary.
			// Operator/conversion names use their own spelling and must not be split.
			std::string_view SearchName = SymbolName;
			const auto QualifiedOperator = SymbolName.find(".operator");
			const bool bOperatorName = Detail::IsOperatorMethodName(SymbolName) || (QualifiedOperator != std::string_view::npos && Detail::IsOperatorMethodName(SymbolName.substr(QualifiedOperator + 1)));
			const bool bIdentifierName = Kind != EOutlineSymbolKind::Import && !bOperatorName;
			const bool bDestructor = Kind == EOutlineSymbolKind::Destructor;
			if (bIdentifierName)
			{
				if (bDestructor && SearchName.front() == '~')
				{
					SearchName.remove_prefix(1);
				}
				SearchName = SearchName.substr(0, SearchName.find('<'));
				if (const auto Scope = SearchName.find_last_of('.'); Scope != std::string_view::npos)
				{
					SearchName.remove_prefix(Scope + 1);
				}
				if (const auto Scope = SearchName.rfind("::"); Scope != std::string_view::npos)
				{
					SearchName.remove_prefix(Scope + 2);
				}
			}
			if (SearchName.empty()) return DeclRange;
			const std::string_view Line = SourceLine(Source, DeclRange.StartLine);
			if (Line.empty())
			{
				return DeclRange;
			}
			const std::size_t Anchor = (std::min)(Line.size(), static_cast<std::size_t>(DeclRange.StartColumn > 0 ? DeclRange.StartColumn - 1u : 0u));
			std::size_t Match = Line.find(SearchName, Anchor);
			const auto IsIdentifier = [](const unsigned char Character)
			{
				return std::isalnum(Character) != 0 || Character == '_';
			};
			while (Match != std::string_view::npos)
			{
				const std::size_t End = Match + SearchName.size();
				const bool bLeftBoundary = Match == 0 || !IsIdentifier(static_cast<unsigned char>(Line[Match - 1u]));
				const bool bRightBoundary = End >= Line.size() || !IsIdentifier(static_cast<unsigned char>(Line[End]));
				if (bLeftBoundary && bRightBoundary)
				{
					if (bIdentifierName)
					{
						// Lex only through the candidate name, not the remainder of a
						// long single-line class. Comments/strings cannot supply a name.
						VeroScriptLexer Lexer(Line.substr(Anchor, End - Anchor), "<outline-name>");
						const auto& Tokens = Lexer.Tokenize();
						const auto* Token = Tokens.size() >= 2 ? &Tokens[Tokens.size() - 2] : nullptr;
						if (Lexer.HasError() || !Token || (Token->Kind != ETokenKind::Identifier && Token->Kind != ETokenKind::Keyword) || Token->Lexeme != SearchName || Token->Lexeme.data() != Line.data() + Match)
						{
							Match = Line.find(SearchName, Match + 1u);
							continue;
						}
					}
					FTextRange Selection = DeclRange;
					if (bDestructor && Match > 0 && Line[Match - 1] == '~')
					{
						--Match;
					}
					Selection.StartColumn = static_cast<std::uint32_t>(Match + 1u);
					Selection.EndColumn = static_cast<std::uint32_t>(End + 1u);
					return Selection;
				}
				Match = Line.find(SearchName, Match + 1u);
			}
			return DeclRange;
		}

		int DiagnosticSeverityToLsp(const EDiagnosticSeverity Severity)
		{
			switch (Severity)
			{
			case EDiagnosticSeverity::Error:
				return 1;
			case EDiagnosticSeverity::Warning:
				return 2;
			case EDiagnosticSeverity::Information:
				return 3;
			case EDiagnosticSeverity::Hint:
				return 4;
			default:
				{
					break;
				}
			}
			return 1;
		}

		// LSP 3.17 CompletionItemKind values.
		int OutlineKindToCompletionItemKind(const EOutlineSymbolKind Kind)
		{
			switch (Kind)
			{
			case EOutlineSymbolKind::Import:
				return 9; // Module
			case EOutlineSymbolKind::Namespace:
				return 9; // Module (CompletionItemKind has no Namespace member)
			case EOutlineSymbolKind::Function:
				return 3; // Function
			case EOutlineSymbolKind::Method:
				return 2; // Method
			case EOutlineSymbolKind::Constructor:
				return 4; // Constructor
			case EOutlineSymbolKind::Struct:
				return 22; // Struct
			case EOutlineSymbolKind::Class:
				return 7; // Class
			case EOutlineSymbolKind::Interface:
			case EOutlineSymbolKind::Concept:
				return 8; // Interface
			case EOutlineSymbolKind::Enum:
				return 13; // Enum
			case EOutlineSymbolKind::EnumMember:
				return 20; // EnumMember
			case EOutlineSymbolKind::Field:
				return 5; // Field
			case EOutlineSymbolKind::Variable:
				return 6; // Variable
			case EOutlineSymbolKind::Constant:
				return 21; // Constant
			case EOutlineSymbolKind::TypeAlias:
				return 22; // Struct (closest fit for an aliased type)
			case EOutlineSymbolKind::Label:
				return 18; // Reference (goto-label target)
			case EOutlineSymbolKind::Destructor:
				return 4; // Constructor
			case EOutlineSymbolKind::Keyword:
				return 14; // Keyword
			case EOutlineSymbolKind::Annotation:
				return 15; // Snippet (closest standard completion kind for decorators)
			case EOutlineSymbolKind::AnnotationArgument:
				return 15; // Snippet (named decorator argument/specifier)
			case EOutlineSymbolKind::Macro:
				return 21; // Constant
			default:
				{
					break;
				}
			}
			return 1; // Text
		}

		// LSP 3.17 SymbolKind values.
		int OutlineKindToSymbolKind(const EOutlineSymbolKind Kind)
		{
			switch (Kind)
			{
			case EOutlineSymbolKind::Import:
				return 2; // Module
			case EOutlineSymbolKind::Namespace:
				return 3; // Namespace
			case EOutlineSymbolKind::Function:
				return 12; // Function
			case EOutlineSymbolKind::Method:
				return 6; // Method
			case EOutlineSymbolKind::Constructor:
				return 9; // Constructor
			case EOutlineSymbolKind::Struct:
				return 23; // Struct
			case EOutlineSymbolKind::Class:
				return 5; // Class
			case EOutlineSymbolKind::Interface:
			case EOutlineSymbolKind::Concept:
				return 11; // Interface
			case EOutlineSymbolKind::Enum:
				return 10; // Enum
			case EOutlineSymbolKind::EnumMember:
				return 22; // EnumMember
			case EOutlineSymbolKind::Field:
				return 8; // Field
			case EOutlineSymbolKind::Variable:
				return 13; // Variable
			case EOutlineSymbolKind::Constant:
				return 14; // Constant
			case EOutlineSymbolKind::TypeAlias:
				return 5; // Class (closest fit for an aliased type)
			case EOutlineSymbolKind::Label:
				return 13; // Variable (closest fit for a goto-label target)
			case EOutlineSymbolKind::Destructor:
				return 9; // Constructor
			case EOutlineSymbolKind::Keyword:
				return 14; // Constant (no Keyword in SymbolKind; unused for outline)
			case EOutlineSymbolKind::Annotation:
				return 14; // Constant (no decorator SymbolKind)
			case EOutlineSymbolKind::AnnotationArgument:
				return 14; // Constant (no decorator-argument SymbolKind)
			case EOutlineSymbolKind::Macro:
				return 14; // Constant
			default:
				{
					break;
				}
			}
			return 13; // Variable
		}

		// LSP 3.17 DocumentHighlightKind: Text=1, Read=2, Write=3.
		int DocumentHighlightKindToLsp(const EDocumentHighlightKind Kind)
		{
			switch (Kind)
			{
			case EDocumentHighlightKind::Text:
				return 1;
			case EDocumentHighlightKind::Read:
				return 2;
			case EDocumentHighlightKind::Write:
				return 3;
			default:
				{
					break;
				}
			}
			return 1;
		}

		// Indices into the semanticTokensProvider legend emitted by HandleInitialize.
		int OutlineKindToSemanticTokenType(const EOutlineSymbolKind Kind)
		{
			switch (Kind)
			{
			case EOutlineSymbolKind::Import:
			case EOutlineSymbolKind::Namespace:
				return 0; // namespace
			case EOutlineSymbolKind::TypeAlias:
				return 1; // type
			case EOutlineSymbolKind::Class:
				return 2; // class
			case EOutlineSymbolKind::Enum:
				return 3; // enum
			case EOutlineSymbolKind::Interface:
			case EOutlineSymbolKind::Concept:
				return 4; // interface
			case EOutlineSymbolKind::Struct:
				return 5; // struct
			case EOutlineSymbolKind::Variable:
				return 6; // variable (includes parameters until the AST exposes a distinct kind)
			case EOutlineSymbolKind::Field:
				return 7; // property
			case EOutlineSymbolKind::EnumMember:
				return 8; // enumMember
			case EOutlineSymbolKind::Function:
				return 9; // function
			case EOutlineSymbolKind::Method:
			case EOutlineSymbolKind::Constructor:
			case EOutlineSymbolKind::Destructor:
				return 10; // method
			case EOutlineSymbolKind::Constant:
				return 15; // constant (VeroScript extension)
			case EOutlineSymbolKind::Keyword:
				return 12; // keyword
			case EOutlineSymbolKind::Annotation:
				return 13; // decorator
			case EOutlineSymbolKind::AnnotationArgument:
				return 14; // decoratorArgument (VeroScript extension)
			case EOutlineSymbolKind::Macro:
				return 11; // macro
			case EOutlineSymbolKind::Label:
				return 16; // label
			default:
				{
					break;
				}
			}
			return 6;
		}
