// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

		std::string Trim(std::string Text)
		{
			const auto IsSpace = [](const unsigned char Character)
			{
				return std::isspace(Character) != 0;
			};
			Text.erase(Text.begin(), std::find_if(Text.begin(), Text.end(), [&](const char Character)
			{
				return !IsSpace(static_cast<unsigned char>(Character));
			}));
			Text.erase(std::find_if(Text.rbegin(), Text.rend(),
			               [&](const char Character)
			{
				return !IsSpace(static_cast<unsigned char>(Character));
			}).base(),
			    Text.end());
			return Text;
		}

		std::vector<std::string> SplitTypeArguments(const std::string_view Text)
		{
			std::vector<std::string> Result;
			std::size_t Start = 0;
			int GenericDepth = 0;
			int FunctionDepth = 0;
			for (std::size_t Index = 0; Index < Text.size(); ++Index)
			{
				if (Text[Index] == '<')
				{
					++GenericDepth;
				}
				else if (Text[Index] == '>' && (Index == 0 || Text[Index - 1] != '-'))
				{
					--GenericDepth;
				}
				else if (Text[Index] == '(')
				{
					++FunctionDepth;
				}
				else if (Text[Index] == ')')
				{
					--FunctionDepth;
				}
				else if (Text[Index] == ',' && GenericDepth == 0 && FunctionDepth == 0)
				{
					Result.push_back(Trim(std::string(Text.substr(Start, Index - Start))));
					Start = Index + 1;
				}
			}
			Result.push_back(Trim(std::string(Text.substr(Start))));
			return Result;
		}

		bool IsCSharpKeyword(const std::string_view Name)
		{
			static const std::unordered_set<std::string> Keywords = {
			    "abstract", "as", "base", "bool", "break", "byte", "case", "catch",
			    "char", "checked", "class", "const", "continue", "decimal", "default",
			    "delegate", "do", "double", "else", "enum", "event", "explicit", "extern",
			    "false", "finally", "fixed", "float", "for", "foreach", "goto", "if",
			    "implicit", "in", "int", "interface", "internal", "is", "lock", "long",
			    "namespace", "new", "null", "object", "operator", "out", "override",
			    "params", "private", "protected", "public", "readonly", "ref", "return",
			    "sbyte", "sealed", "short", "sizeof", "stackalloc", "static", "string",
			    "struct", "switch", "this", "throw", "true", "try", "typeof", "uint",
			    "ulong", "unchecked", "unsafe", "ushort", "using", "virtual", "void",
			    "volatile", "while"};
			return Keywords.find(std::string(Name)) != Keywords.end();
		}

		std::string Identifier(std::string Name)
		{
			for (std::size_t Position = 0;
			    (Position = Name.find("::", Position)) != std::string::npos;)
			{
				Name.replace(Position, 2, ".");
			}
			std::ostringstream Result;
			std::size_t Start = 0;
			while (Start <= Name.size())
			{
				const std::size_t Dot = Name.find('.', Start);
				std::string Part = Name.substr(Start,
				    Dot == std::string::npos ? std::string::npos : Dot - Start);
				Part.erase(std::remove(Part.begin(), Part.end(), '.'), Part.end());
				if (Part.empty())
				{
					Part = "_";
				}
				for (char& Character : Part)
				{
					const unsigned char Byte = static_cast<unsigned char>(Character);
					if (Byte < 0x80 && Character != '_' && !std::isalnum(Byte))
					{
						Character = '_';
					}
				}
				if (std::isdigit(static_cast<unsigned char>(Part.front())))
				{
					Part.insert(Part.begin(), '_');
				}
				if (IsCSharpKeyword(Part))
				{
					Result << '@';
				}
				Result << Part;
				if (Dot == std::string::npos)
				{
					break;
				}
				Result << '.';
				Start = Dot + 1;
			}
			return Result.str();
		}

		std::string EncodeIdentifierBytes(const std::string_view Text)
		{
			std::ostringstream Result;
			Result << std::uppercase << std::hex << std::setfill('0');
			for (const unsigned char Character : Text)
			{
				const bool bAsciiAlphaNumeric =
				    (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || (Character >= '0' && Character <= '9');
				if (bAsciiAlphaNumeric)
				{
					Result << static_cast<char>(Character);
				}
				else
				{
					Result << '_' << std::setw(2) << static_cast<unsigned int>(Character);
				}
			}
			return Result.str();
		}

		std::string SymbolIdentifier(std::string Name)
		{
			for (std::size_t Position = 0; Position < Name.size(); ++Position)
			{
				if (Name[Position] != '.')
				{
					continue;
				}
				Name.replace(Position, 1, "::");
				++Position;
			}
			return "S" + std::to_string(Name.size()) + "_" + EncodeIdentifierBytes(Name);
		}

		std::string CanonicalSymbol(std::string Name)
		{
			for (std::size_t Position = 0; Position < Name.size(); ++Position)
			{
				if (Name[Position] != '.')
				{
					continue;
				}
				Name.replace(Position, 1, "::");
				++Position;
			}
			return Name;
		}

		std::string EncodeModuleSuffix(const std::string_view Text)
		{
			std::string Encoded = EncodeIdentifierBytes(Text);
			return Encoded.empty() ? "local" : Encoded;
		}

		std::string EscapeCSharpByteString(std::string_view Value);

		std::string EscapeCSharpString(const std::string_view Value)
		{
			return EscapeCSharpByteString(Value);
		}

		std::string EscapeCSharpByteString(const std::string_view Value)
		{
			std::ostringstream Out;
			static constexpr char Hex[] = "0123456789ABCDEF";
			const auto IsContinuation = [](const unsigned char Byte)
			{
				return Byte >= 0x80u && Byte <= 0xbfu;
			};
			const auto EmitCodeUnit = [&](const std::uint16_t CodeUnit)
			{
				Out << "\\u";
				for (int Shift = 12; Shift >= 0; Shift -= 4)
				{
					Out << Hex[(CodeUnit >> Shift) & 0x0fu];
				}
			};
			for (std::size_t Index = 0; Index < Value.size();)
			{
				const unsigned char Character = static_cast<unsigned char>(Value[Index]);
				if (Character < 0x80u)
				{
					switch (Character)
					{
					case '\\':
						{
							Out << "\\\\";
							break;
						}
					case '"':
						{
							Out << "\\\"";
							break;
						}
					case '\n':
						{
							Out << "\\n";
							break;
						}
					case '\r':
						{
							Out << "\\r";
							break;
						}
					case '\t':
						{
							Out << "\\t";
							break;
						}
					case '\0':
						{
							Out << "\\0";
							break;
						}
					default:
						{
							if (Character < 0x20u || Character == 0x7fu)
							{
								Out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
								    << static_cast<unsigned>(Character) << std::dec << std::setfill(' ');
							}
							else
							{
								Out << static_cast<char>(Character);
							}
							break;
						}
					}
					++Index;
					continue;
				}

				std::size_t Length = 0;
				if (Character >= 0xc2u && Character <= 0xdfu && Index + 1 < Value.size() && IsContinuation(static_cast<unsigned char>(Value[Index + 1])))
				{
					Length = 2;
				}
				else if (Character >= 0xe0u && Character <= 0xefu && Index + 2 < Value.size())
				{
					const unsigned char Second = static_cast<unsigned char>(Value[Index + 1]);
					const bool bValidSecond = Character == 0xe0u
					    ? Second >= 0xa0u && Second <= 0xbfu
					    : Character == 0xedu
					    ? Second >= 0x80u && Second <= 0x9fu
					    : IsContinuation(Second);
					if (bValidSecond && IsContinuation(static_cast<unsigned char>(Value[Index + 2])))
					{
						Length = 3;
					}
				}
				else if (Character >= 0xf0u && Character <= 0xf4u && Index + 3 < Value.size())
				{
					const unsigned char Second = static_cast<unsigned char>(Value[Index + 1]);
					const bool bValidSecond = Character == 0xf0u
					    ? Second >= 0x90u && Second <= 0xbfu
					    : Character == 0xf4u
					    ? Second >= 0x80u && Second <= 0x8fu
					    : IsContinuation(Second);
					if (bValidSecond && IsContinuation(static_cast<unsigned char>(Value[Index + 2])) && IsContinuation(static_cast<unsigned char>(Value[Index + 3])))
					{
						Length = 4;
					}
				}

				if (Length != 0)
				{
					std::uint32_t CodePoint = Character & (Length == 2 ? 0x1fu : Length == 3 ? 0x0fu
					                                                                         : 0x07u);
					for (std::size_t Offset = 1; Offset < Length; ++Offset)
					{
						CodePoint = (CodePoint << 6u) | (static_cast<unsigned char>(Value[Index + Offset]) & 0x3fu);
					}
					if (CodePoint == 0x0085u || CodePoint == 0x2028u || CodePoint == 0x2029u)
					{
						EmitCodeUnit(static_cast<std::uint16_t>(CodePoint));
					}
					else
					{
						Out.write(Value.data() + Index, static_cast<std::streamsize>(Length));
					}
					Index += Length;
					continue;
				}

				// VeroScript strings are byte strings and \xNN may deliberately form
				// invalid UTF-8. Mirror VsUtf8Decode's lossless low-surrogate sentinel.
				// Valid C# newline scalars are escaped separately above so U+0085,
				// U+2028, and U+2029 cannot break the generated source file.
				Out << "\\uDC" << Hex[Character >> 4u] << Hex[Character & 0x0fu];
				++Index;
			}
			return Out.str();
		}

		std::string EscapeWideString(const std::u16string_view Value)
		{
			std::ostringstream Out;
			for (const char16_t Character : Value)
			{
				if (Character == u'\\')
				{
					Out << "\\\\";
				}
				else if (Character == u'"')
				{
					Out << "\\\"";
				}
				else if (Character == u'\n')
				{
					Out << "\\n";
				}
				else if (Character == u'\r')
				{
					Out << "\\r";
				}
				else if (Character == u'\t')
				{
					Out << "\\t";
				}
				else if (Character >= 0x20 && Character <= 0x7e)
				{
					Out << static_cast<char>(Character);
				}
				else
				{
					Out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
					    << static_cast<unsigned>(Character) << std::dec << std::setfill(' ');
				}
			}
			return Out.str();
		}

		const char* BinaryOperator(const EBinaryOp Op)
		{
			switch (Op)
			{
			case EBinaryOp::Add:
				return "+";
			case EBinaryOp::Subtract:
				return "-";
			case EBinaryOp::Multiply:
				return "*";
			case EBinaryOp::Divide:
				return "/";
			case EBinaryOp::Modulo:
				return "%";
			case EBinaryOp::Equal:
				return "==";
			case EBinaryOp::NotEqual:
				return "!=";
			case EBinaryOp::Less:
				return "<";
			case EBinaryOp::LessEqual:
				return "<=";
			case EBinaryOp::Greater:
				return ">";
			case EBinaryOp::GreaterEqual:
				return ">=";
			case EBinaryOp::LogicalAnd:
				return "&&";
			case EBinaryOp::LogicalOr:
				return "||";
			case EBinaryOp::BitAnd:
				return "&";
			case EBinaryOp::BitOr:
				return "|";
			case EBinaryOp::BitXor:
				return "^";
			case EBinaryOp::ShiftLeft:
				return "<<";
			case EBinaryOp::ShiftRight:
				return ">>";
			case EBinaryOp::In:
				return nullptr;
			default:
				{
					break;
				}
			}
			return nullptr;
		}

		std::string CSharpDiagnostic(const std::string_view EnglishMessage)
		{
			return "C# AOT: " + Locale::Translate(EnglishMessage);
		}

		bool ValidateBundleName(const std::string_view BundleName, std::string& OutError)
		{
			if (BundleName.empty())
			{
				OutError = CSharpDiagnostic("source-bundle name must not be empty");
				return false;
			}
			for (const unsigned char Character : BundleName)
			{
				if (!((Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || (Character >= '0' && Character <= '9') || Character == '_' || Character == '-'))
				{
					OutError = CSharpDiagnostic(
					    "source-bundle name must be a portable file stem");
					return false;
				}
			}
			std::string UpperName(BundleName);
			std::transform(UpperName.begin(), UpperName.end(), UpperName.begin(), [](const char Character)
			{
				return Character >= 'a' && Character <= 'z'
				    ? static_cast<char>(Character - 'a' + 'A')
				    : Character;
			});
			// These Windows device names remain reserved even with .csproj/.cs extensions.
			if (UpperName == "CON" || UpperName == "PRN" || UpperName == "AUX" || UpperName == "NUL" || (UpperName.size() == 4 && (UpperName.compare(0, 3, "COM") == 0 || UpperName.compare(0, 3, "LPT") == 0) && UpperName[3] >= '1' && UpperName[3] <= '9'))
			{
				OutError = CSharpDiagnostic("source-bundle name must be a portable file stem");
				return false;
			}
			return true;
		}

		std::string JsonEscape(const std::string_view Value)
		{
			return JsonStringDetail::Escape(Value, JsonStringDetail::EControlEscapeStyle::Unicode);
		}

		std::string BuildSdkProject(const std::vector<std::string>& CompilationUnits)
		{
			std::ostringstream Project;
			Project << R"XML(<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
	<OutputType>Exe</OutputType>
	<TargetFramework>net8.0</TargetFramework>
	<Nullable>enable</Nullable>
	<ImplicitUsings>disable</ImplicitUsings>
	<TreatWarningsAsErrors>true</TreatWarningsAsErrors>
	<Deterministic>true</Deterministic>
	<EnableDefaultCompileItems>false</EnableDefaultCompileItems>
	<PublishAot>true</PublishAot>
	<InvariantGlobalization>false</InvariantGlobalization>
  </PropertyGroup>
)XML";
			Project << "  <ItemGroup>\n";
			for (const std::string& Unit : CompilationUnits)
			{
				Project << "\t<Compile Include=\"" << Unit << "\" />\n";
			}
			Project << "  </ItemGroup>\n</Project>\n";
			return Project.str();
		}

		void BuildBundleManifest(
		    const std::string_view ProjectName,
		    const std::vector<FCSharpAotSourceFile>& Files,
		    const std::vector<std::string>& CompilationUnits,
		    std::string& OutManifest)
		{
			std::ostringstream Manifest;
			Manifest << "{\"version\":1,\"kind\":\"veroscript.csharp-aot-source-bundle\","
			            "\"entry\":\""
			         << JsonEscape(ProjectName) << "\",\"files\":[";
			for (std::size_t Index = 0; Index < Files.size(); ++Index)
			{
				if (Index != 0)
				{
					Manifest << ',';
				}
				Manifest << '"' << JsonEscape(Files[Index].RelativePath) << '"';
			}
			Manifest << "],\"compilationUnits\":[";
			for (std::size_t Index = 0; Index < CompilationUnits.size(); ++Index)
			{
				if (Index != 0)
				{
					Manifest << ',';
				}
				Manifest << '"' << JsonEscape(CompilationUnits[Index]) << '"';
			}
			Manifest << "]}";
			OutManifest = Manifest.str();
		}

		std::unordered_set<std::string> CollectUnusedCoreImplementations(
		    const FProgram& Program, const FBytecodeModule& CheckedModule);
