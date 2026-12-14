// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptHover.h"

#include "Internal/VeroScriptOperatorLex.h"
#include "Internal/VeroScriptPreprocessorQuery.h"
#include "Internal/VeroScriptSourceDocumentation.h"
#include "Internal/VeroScriptStandardNamespaceMetadata.h"
#include "Internal/VeroScriptSymbolQuery.h"
#include "VeroScriptDiagnosticUtil.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptLexer.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptLocale.h"
#include "VeroScriptPath.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptTypeScope.h"
#include "VeroScriptSymbolKindMap.h"
#include "VeroScriptOverlayUtil.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string_view>
#include <vector>

namespace VeroScript::Tooling
{
	namespace
	{
		// Cross-file AST sites use the target module's preprocessed line space.
		// Resolve imports with the same configuration as the symbol query.
		std::string ExtractLeadingDocumentationRemapped(
		    const std::string_view Source,
		    const std::string_view FileLabel,
		    const FHoverOptions& Options,
		    const std::uint32_t PreprocessedDefinitionLine)
		{
			std::uint32_t PhysicalLine = PreprocessedDefinitionLine;
			VeroScript::FPreprocessLineMap LineMap;
			std::string PreprocessError;
			if (Detail::BuildModulePreprocessorLineMap(
			        Source,
			        FileLabel,
			        Options,
			        LineMap,
			        PreprocessError))
			{
				std::uint32_t Mapped = 0;
				if (Detail::MapPreprocessedLineToPhysicalLine(
				        LineMap,
				        PreprocessedDefinitionLine,
				        Mapped))
				{
					PhysicalLine = Mapped;
				}
			}
			return Detail::ExtractLeadingDocumentation(Source, PhysicalLine);
		}

		bool ReadSourceFile(const std::string_view Path, std::string& OutSource)
		{
			std::ifstream Input(PathUtil::FromUtf8(Path), std::ios::binary);
			if (!Input)
			{
				return false;
			}
			std::ostringstream Buffer;
			Buffer << Input.rdbuf();
			OutSource = Buffer.str();
			return true;
		}

		std::string DocumentationForHit(
		    const Detail::FSymbolQueryHit& Hit,
		    const std::string_view CurrentSource,
		    const std::string_view CurrentFileLabel,
		    const FHoverOptions& Options)
		{
			if (Hit.DefLine == 0 || Hit.FileLabel.empty())
			{
				return {};
			}

			if (Hit.FileLabel == CurrentFileLabel || PathUtil::Equal(Hit.FileLabel, std::string(CurrentFileLabel)))
			{
				return Detail::ExtractLeadingDocumentation(CurrentSource, Hit.DefLine);
			}
			const auto Extract = [&](const std::string_view Source)
			{
				// Macro definitions, including type-expanding macros, already
				// carry physical source coordinates from the preprocessor.
				if (Hit.bPhysicalLocation || Hit.Kind == Detail::EDocumentSymbolKind::Macro ||
				    Hit.Detail.rfind("#define", 0) == 0 || Hit.Detail.rfind("#export define ", 0) == 0)
				{
					return Detail::ExtractLeadingDocumentation(Source, Hit.DefLine);
				}

				return ExtractLeadingDocumentationRemapped(Source, Hit.FileLabel, Options, Hit.DefLine);
			};

			for (auto I = Options.SourceOverlays.rbegin(); I != Options.SourceOverlays.rend(); ++I)
			{
				const auto& Overlay = *I;
				if (PathUtil::Equal(Hit.FileLabel, Overlay.Path))
				{
					return Extract(Overlay.Source);
				}
			}

			std::string FileSource;
			if (Hit.FileLabel.front() != '<' && ReadSourceFile(Hit.FileLabel, FileSource))
			{
				return Extract(FileSource);
			}
			return {};
		}

		const char* KindLabel(const EOutlineSymbolKind Kind, const std::string_view Detail = {})
		{
			switch (Kind)
			{
			case EOutlineSymbolKind::Import:
				return "import";
			case EOutlineSymbolKind::Namespace:
				return "namespace";
			case EOutlineSymbolKind::Concept:
				return "concept";
			case EOutlineSymbolKind::Function:
				return "function";
			case EOutlineSymbolKind::Method:
				return "method";
			case EOutlineSymbolKind::Constructor:
				return "constructor";
			case EOutlineSymbolKind::Destructor:
				return "destructor";
			case EOutlineSymbolKind::Struct:
				return "struct";
			case EOutlineSymbolKind::Class:
				return "class";
			case EOutlineSymbolKind::Interface:
				return "interface";
			case EOutlineSymbolKind::Enum:
				{
					const std::string_view Core = Detail::StripDeclMetaDisplay(Detail);
					return Core.rfind("enum class", 0) == 0 ? "enum class" : "enum";
				}
			case EOutlineSymbolKind::EnumMember:
				return "enum member";
			case EOutlineSymbolKind::Field:
				return "field";
			case EOutlineSymbolKind::Variable:
				return "variable";
			case EOutlineSymbolKind::Constant:
				return "constant";
			case EOutlineSymbolKind::TypeAlias:
				return "type alias";
			case EOutlineSymbolKind::Label:
				return "label";
			case EOutlineSymbolKind::Keyword:
				return "keyword";
			case EOutlineSymbolKind::Annotation:
				return "annotation";
			case EOutlineSymbolKind::AnnotationArgument:
				return "annotation argument";
			case EOutlineSymbolKind::Macro:
				return "macro";
			default:
				return "symbol";
			}
		}

		std::string DefinitionLocation(const FHoverHit& Hit)
		{
			if (Hit.FileLabel.empty() || Hit.FileLabel.front() == '<' || Hit.DefinitionRange.StartLine == 0)
			{
				return {};
			}

			const std::size_t Separator = Hit.FileLabel.find_last_of("/\\");
			const std::string_view FileName = Separator == std::string::npos
			    ? std::string_view(Hit.FileLabel)
			    : std::string_view(Hit.FileLabel).substr(Separator + 1);
			if (FileName.empty())
			{
				return {};
			}

			std::string Result;
			if (Hit.bExported)
			{
				Result = "exported | ";
			}
			Result += "defined at ";
			Result += FileName;
			Result.push_back(':');
			Result += std::to_string(Hit.DefinitionRange.StartLine);
			return Result;
		}

		std::string MarkdownDelimiter(const std::string_view Text, const std::size_t Minimum)
		{
			std::size_t LongestRun = 0;
			std::size_t Run = 0;
			for (const char Character : Text)
			{
				Run = Character == '`' ? Run + 1 : 0;
				LongestRun = std::max(LongestRun, Run);
			}
			return std::string(std::max(Minimum, LongestRun + 1), '`');
		}

		// W2: Build a concise, accurate permission breakdown for shared/handle wrappers
		// and double-layer const class handles.
		std::string BuildW2PermissionSummary(
		    const FHoverHit& Hit,
		    const std::string_view CurrentSource,
		    const FHoverOptions& Options)
		{
			if (Hit.Kind != EOutlineSymbolKind::Variable &&
			    Hit.Kind != EOutlineSymbolKind::Field &&
			    Hit.Kind != EOutlineSymbolKind::Constant)
			{
				return {};
			}
			const auto Trim = [](std::string_view S) -> std::string
			{
				while (!S.empty() && std::isspace(static_cast<unsigned char>(S.front()))) S.remove_prefix(1);
				while (!S.empty() && std::isspace(static_cast<unsigned char>(S.back()))) S.remove_suffix(1);
				return std::string(S);
			};

			// Extract type portion from Hit.Detail (which may be `const shared<C> p` or `const shared<C>`).
			std::string TypeText = Trim(Hit.Detail);
			if (TypeText.empty()) return {};
			// Strip leading storage/access keywords (`static `, `mutable `, `constexpr `, `public `, `private `, `protected `, `export `).
			for (const std::string_view Prefix : {"export ", "public ", "private ", "protected ", "static ", "mutable ", "constexpr "})
			{
				while (TypeText.rfind(Prefix, 0) == 0)
				{
					TypeText = Trim(std::string_view(TypeText).substr(Prefix.size()));
				}
			}
			// Strip trailing ` (parameter)` suffix emitted for callable parameters.
			constexpr std::string_view ParamSuffix = " (parameter)";
			if (TypeText.size() > ParamSuffix.size() &&
			    TypeText.compare(TypeText.size() - ParamSuffix.size(), ParamSuffix.size(), ParamSuffix) == 0)
			{
				TypeText = Trim(std::string_view(TypeText).substr(0, TypeText.size() - ParamSuffix.size()));
			}
			// Strip trailing `= ...` initializer if present.
			if (const std::size_t Eq = TypeText.find('='); Eq != std::string::npos)
			{
				TypeText = Trim(std::string_view(TypeText).substr(0, Eq));
			}
			// Strip trailing symbol name if Detail ends with ` <Hit.Name>`.
			if (!Hit.Name.empty() && TypeText.size() > Hit.Name.size() + 1 &&
			    TypeText.compare(TypeText.size() - Hit.Name.size(), Hit.Name.size(), Hit.Name) == 0 &&
			    (std::isspace(static_cast<unsigned char>(TypeText[TypeText.size() - Hit.Name.size() - 1])) ||
			     TypeText[TypeText.size() - Hit.Name.size() - 1] == '&'))
			{
				TypeText = Trim(std::string_view(TypeText).substr(0, TypeText.size() - Hit.Name.size()));
			}
			// Strip trailing `&` for reference-to-wrapper inspection.
			const bool bIsRef = !TypeText.empty() && TypeText.back() == '&';
			if (bIsRef)
			{
				TypeText = Trim(std::string_view(TypeText).substr(0, TypeText.size() - 1));
			}
			if (TypeText.empty()) return {};

			auto IsDeclaredClassInSource = [](const std::string_view Src, const std::string_view Name) -> bool
			{
				if (Src.empty() || Name.empty() || Src.find(Name) == std::string_view::npos) return false;
				VeroScriptLexer Lexer(Src);
				const auto& Tokens = Lexer.Tokenize();
				for (std::size_t I = 0; I + 1 < Tokens.size(); ++I)
				{
					if (Tokens[I].Kind == ETokenKind::Keyword && Tokens[I].Lexeme == "class" &&
					    Tokens[I + 1].Kind == ETokenKind::Identifier && Tokens[I + 1].Lexeme == Name)
					{
						return true;
					}
				}
				return false;
			};

			auto IsClassType = [&](const std::string_view BaseName) -> bool
			{
				std::string Leaf(BaseName);
				if (const std::size_t Angle = Leaf.find('<'); Angle != std::string::npos) Leaf.erase(Angle);
				if (const std::size_t Sep = Leaf.find_last_of(".:"); Sep != std::string::npos) Leaf.erase(0, Sep + 1);
				Leaf = Trim(Leaf);
				if (Leaf.empty() || Runtime::IsPrimitiveValueTypeName(Leaf) ||
				    Leaf == "string" || Leaf == "wstring" || Leaf == "void" || Leaf == "auto")
				{
					return false;
				}
				if (IsDeclaredClassInSource(CurrentSource, Leaf)) return true;
				for (const auto& Overlay : Options.SourceOverlays)
				{
					if (IsDeclaredClassInSource(Overlay.Source, Leaf)) return true;
				}
				return false;
			};

			bool bLeadingConst = false;
			bool bTrailingConst = false;
			std::string Core = TypeText;
			while (Core.rfind("const ", 0) == 0)
			{
				bLeadingConst = true;
				Core = Trim(std::string_view(Core).substr(6));
			}
			while (Core.size() > 6 && Core.compare(Core.size() - 6, 6, " const") == 0)
			{
				bTrailingConst = true;
				Core = Trim(std::string_view(Core).substr(0, Core.size() - 6));
			}

			// Case 1: shared<T> / handle<T> / std::shared<T> / std::handle<T>
			std::string WrapperCore = Core;
			if (WrapperCore.rfind("std::", 0) == 0) WrapperCore.erase(0, 5);
			else if (WrapperCore.rfind("std.", 0) == 0) WrapperCore.erase(0, 4);
			std::string WrapperKind;
			if (WrapperCore.rfind("shared<", 0) == 0 && WrapperCore.back() == '>') WrapperKind = "shared";
			else if (WrapperCore.rfind("handle<", 0) == 0 && WrapperCore.back() == '>') WrapperKind = "handle";

			if (!WrapperKind.empty())
			{
				const bool bWrapperConst = bLeadingConst || bTrailingConst;
				const std::string PayloadRaw = Trim(std::string_view(WrapperCore).substr(
				    WrapperKind.size() + 1, WrapperCore.size() - WrapperKind.size() - 2));
				bool bPayloadLeadingConst = false;
				bool bPayloadTrailingConst = false;
				std::string PayloadBase = PayloadRaw;
				if (PayloadBase.rfind("const ", 0) == 0)
				{
					bPayloadLeadingConst = true;
					PayloadBase = Trim(std::string_view(PayloadBase).substr(6));
				}
				if (PayloadBase.size() > 6 && PayloadBase.compare(PayloadBase.size() - 6, 6, " const") == 0)
				{
					bPayloadTrailingConst = true;
					PayloadBase = Trim(std::string_view(PayloadBase).substr(0, PayloadBase.size() - 6));
				}
				const bool bPayloadIsClass = IsClassType(PayloadBase);

				std::string Out = "Permissions (" + WrapperKind + "<" + PayloadRaw + ">): ";
				Out += bWrapperConst
				    ? "wrapper slot: read-only (cannot rebind or replace payload slot); "
				    : "wrapper slot: mutable (can rebind or replace payload slot); ";
				if (bPayloadIsClass)
				{
					Out += bPayloadLeadingConst
					    ? ("pointed object (" + PayloadBase + "): read-only (cannot mutate object).")
					    : ("pointed object (" + PayloadBase + "): mutable (can mutate object via forwarded methods, .value, or .get()).");
				}
				else
				{
					Out += (bWrapperConst || bPayloadLeadingConst || bPayloadTrailingConst)
					    ? ("payload (" + PayloadBase + "): read-only through this path (cannot mutate value; make an explicit copy for a mutable value).")
					    : ("payload (" + PayloadBase + "): mutable (access via .value or .get()).");
				}
				return Out;
			}

			// Case 2: Double-layer const on class handle (`const C`, `C const`, `const C const`).
			// Parameters/locals may normalize `C const` into `const C` in Hit.Detail; inspect
			// the physical declaration line when available to preserve exact slot vs object const.
			if (!Hit.Name.empty() && Hit.DefinitionRange.StartLine > 0 && !CurrentSource.empty())
			{
				std::uint32_t LineNo = 1;
				std::size_t LineStart = 0;
				for (std::size_t I = 0; I < CurrentSource.size() && LineNo < Hit.DefinitionRange.StartLine; ++I)
				{
					if (CurrentSource[I] == '\n') { ++LineNo; LineStart = I + 1; }
				}
				if (LineNo == Hit.DefinitionRange.StartLine && LineStart < CurrentSource.size())
				{
					const std::size_t LineEnd = CurrentSource.find('\n', LineStart);
					const std::string_view DeclLine = CurrentSource.substr(
					    LineStart, LineEnd == std::string_view::npos ? CurrentSource.size() - LineStart : LineEnd - LineStart);
					VeroScriptLexer Lexer(DeclLine);
					const auto& Toks = Lexer.Tokenize();
					for (std::size_t I = 0; I < Toks.size(); ++I)
					{
						if (Toks[I].Kind == ETokenKind::Identifier && Toks[I].Lexeme == Hit.Name && I >= 2)
						{
							if (Toks[I - 1].Kind == ETokenKind::Keyword && Toks[I - 1].Lexeme == "const" &&
							    Toks[I - 2].Kind == ETokenKind::Identifier && Toks[I - 2].Lexeme == Core)
							{
								bTrailingConst = true;
								bLeadingConst = (I >= 3 && Toks[I - 3].Kind == ETokenKind::Keyword && Toks[I - 3].Lexeme == "const");
								break;
							}
						}
					}
				}
			}
			if ((bLeadingConst || bTrailingConst) && IsClassType(Core))
			{
				std::string Out = "Permissions (class handle " + TypeText + "): ";
				Out += bTrailingConst
				    ? "handle slot: read-only (cannot rebind); "
				    : "handle slot: mutable (can rebind); ";
				Out += bLeadingConst
				    ? ("pointed object (" + Core + "): read-only (cannot mutate object).")
				    : ("pointed object (" + Core + "): mutable (can mutate object).");
				return Out;
			}

			return {};
		}

		std::string FormatContents(
		    const std::vector<FHoverHit>& Definitions,
		    const bool bMarkdown = false)
		{
			if (Definitions.empty())
			{
				return {};
			}

			const auto IsSoftFormatVarargs = [](const FHoverHit& Hit)
			{
				if (!(Hit.FileLabel.empty() && Hit.DefinitionRange.StartLine == 0))
				{
					return false;
				}
				if (Hit.Detail.find("...") == std::string::npos)
				{
					return false;
				}
				return Hit.Name == "format" || Hit.Name == "formatf" || Hit.Name == "print" || Hit.Name == "printf";
			};

			bool bPreferSoftFormat = false;
			for (const FHoverHit& Hit : Definitions)
			{
				if (IsSoftFormatVarargs(Hit))
				{
					bPreferSoftFormat = true;
					break;
				}
			}

			std::string Contents;
			bool bWrote = false;
			for (const FHoverHit& Hit : Definitions)
			{
				if (bPreferSoftFormat && !IsSoftFormatVarargs(Hit))
				{
					continue;
				}
				if (bWrote)
				{
					Contents += bMarkdown ? "\n\n---\n\n" : "\n\n";
				}
				bWrote = true;
				const bool bBuiltinType = Hit.Detail == (bMarkdown ? Locale::TranslateId("tooling.builtin_type.detail") : "builtin type");
				std::string Title = KindLabel(Hit.Kind, Hit.Detail);
				Title.push_back(' ');
				if (Hit.Kind == EOutlineSymbolKind::Import)
				{
					// A module path is a filename, even when it starts with `std.`.
					Title += Hit.Name;
				}
				else if (Hit.Kind == EOutlineSymbolKind::Namespace)
				{
					Title += Detail::FormatNamespaceQualifiedName(Hit.Name);
				}
				else if (Hit.Name.rfind("std.", 0) == 0)
				{
					// Qualified standard-library aliases are stored in the symbol
					// index with its normalized dotted spelling.  Hover is user-facing,
					// so preserve the language spelling consistently with namespaces.
					Title += Detail::FormatNamespaceQualifiedName(Hit.Name);
				}
				else if (!Hit.ContainerName.empty())
				{
					Title += Detail::FormatStandardSourceSpelling(Hit.ContainerName);
					Title.push_back('.');
					Title += Detail::FormatOperatorDisplayName(Hit.Name);
				}
				else
				{
					Title += Detail::FormatOperatorDisplayName(Hit.Name);
				}
				if (bMarkdown)
				{
					const std::string Delimiter = MarkdownDelimiter(Title, 1);
					Contents += "**" + Delimiter + " " + Title + " " + Delimiter + "**";
				}
				else
				{
					Contents += Title;
				}
				if (!Hit.Detail.empty())
				{
					if (bMarkdown)
					{
						constexpr std::string_view SoftBuiltinPrefix = "soft builtin";
						if (Hit.Detail.rfind(SoftBuiltinPrefix, 0) == 0)
						{
							Contents += "\n\n" + Locale::TranslateId("tooling.hover.builtin");
							const std::size_t SummaryStart = Hit.Detail.find_first_not_of(
							    " \t", SoftBuiltinPrefix.size());
							if (SummaryStart != std::string::npos)
							{
								const std::string_view Summary = std::string_view(Hit.Detail).substr(SummaryStart);
								const std::string Delimiter = MarkdownDelimiter(Summary, 1);
								Contents += " " + Delimiter + " " + std::string(Summary) + " " + Delimiter;
							}
						}
						else if (bBuiltinType)
						{
							Contents += "\n\n" + Hit.Detail;
						}
						else
						{
							const std::string Fence = MarkdownDelimiter(Hit.Detail, 3);
							Contents += "\n\n" + Fence + "veroscript\n" + Hit.Detail + "\n" + Fence;
						}
					}
					else
					{
						Contents.push_back('\n');
						Contents += Hit.Detail;
					}
				}
				if (!Hit.Documentation.empty())
				{
					Contents += "\n\n";
					Contents += Detail::FormatDocumentationTags(Hit.Documentation);
				}
				const std::string Location = DefinitionLocation(Hit);
				if (!Location.empty())
				{
					Contents += "\n\n";
					if (bMarkdown)
					{
						const std::string Delimiter = MarkdownDelimiter(Location, 1);
						Contents += Delimiter + " " + Location + " " + Delimiter;
					}
					else
					{
						Contents += Location;
					}
				}
				if (Hit.FileLabel.empty() && Hit.DefinitionRange.StartLine == 0 && !bBuiltinType && Hit.Detail.find("soft builtin") == std::string::npos && Hit.Documentation.find("soft builtin") == std::string::npos && Hit.Kind != EOutlineSymbolKind::Namespace && Hit.Kind != EOutlineSymbolKind::Annotation && Hit.Kind != EOutlineSymbolKind::AnnotationArgument && Hit.Kind != EOutlineSymbolKind::Macro && Hit.Documentation.rfind("Predefined macro", 0) != 0)
				{
					Contents += bMarkdown
					    ? "\n\n*" + Locale::TranslateId("tooling.hover.builtin") + "*"
					    : "\n(soft builtin)";
				}
			}
			return Contents;
		}

		FHoverResult FromQueryResult(
		    const Detail::FSymbolQueryResult& In,
		    const std::string_view FallbackFileLabel,
		    const std::string_view CurrentSource,
		    const FHoverOptions& Options)
		{
			FHoverResult Result;
			Result.bSuccess = In.bSuccess;
			if (!In.bSuccess)
			{
				AppendToolingDiagnostics(
				    Result.Diagnostics,
				    In.Error,
				    In.Diagnostics,
				    FallbackFileLabel,
				    "hover query failed");
				return Result;
			}

			Result.bHasToken = In.bHasToken;
			Result.TokenText = In.TokenText;
			Result.TokenRange.StartLine = In.TokenLine;
			Result.TokenRange.StartColumn = In.TokenColumn;
			Result.TokenRange.EndLine = In.TokenLine;
			Result.TokenRange.EndColumn = In.TokenEndColumn;

			Result.Definitions.reserve(In.Definitions.size());
			for (const Detail::FSymbolQueryHit& Hit : In.Definitions)
			{
				FHoverHit Mapped;
				Mapped.Kind = MapDocumentSymbolKind(Hit.Kind);
				Mapped.Name = StripTypeScopeMarkers(Detail::FormatOperatorDisplayName(Hit.Name));
				if (Hit.bTypeDefinition)
				{
					const auto Dot = Mapped.Name.rfind('.', Mapped.Name.find('<'));
					if (Dot != std::string::npos)
					{
						Mapped.Name.erase(0, Dot + 1);
					}
				}
				Mapped.Detail = Detail::FormatStandardSourceSpelling(Hit.Detail);
				if (Hit.Kind == Detail::EDocumentSymbolKind::TypeAlias && !Mapped.Detail.empty())
				{
					bool bTypedefKeyword = false;
					if (Hit.DefLine > 0 && !CurrentSource.empty() &&
					    (Hit.FileLabel.empty() || VeroScript::PathUtil::Equal(Hit.FileLabel, std::string(FallbackFileLabel))))
					{
						std::uint32_t Line = 1;
						std::size_t LineStart = 0;
						for (std::size_t I = 0; I < CurrentSource.size() && Line < Hit.DefLine; ++I)
						{
							if (CurrentSource[I] == '\n')
							{
								++Line;
								LineStart = I + 1;
							}
						}
						if (Line == Hit.DefLine && LineStart < CurrentSource.size())
						{
							const std::size_t LineEnd = CurrentSource.find('\n', LineStart);
							const std::string_view DeclLine = CurrentSource.substr(
							    LineStart,
							    LineEnd == std::string::npos ? CurrentSource.size() - LineStart : LineEnd - LineStart);
							bTypedefKeyword = DeclLine.find("typedef") != std::string_view::npos;
						}
					}
					const std::size_t LeafSep = Mapped.Name.find_last_of(".:");
					const std::string SimpleAlias = LeafSep == std::string::npos
					    ? Mapped.Name
					    : Mapped.Name.substr(LeafSep + 1);
					if (!Hit.TemplateHeader.empty())
					{
						Mapped.Detail = bTypedefKeyword
						    ? Hit.TemplateHeader + " typedef " + Mapped.Detail + " " + SimpleAlias
						    : Hit.TemplateHeader + " using " + SimpleAlias + " = " + Mapped.Detail;
					}
					else if (bTypedefKeyword)
					{
						Mapped.Detail = "typedef " + Mapped.Detail + " " + SimpleAlias;
					}
				}
				Mapped.Documentation = Hit.Documentation.empty() && !Hit.bHasSourceDocumentation &&
				        Options.CompileProcessing.CommentRetention != ECommentRetention::NoComments
				    ? DocumentationForHit(Hit, CurrentSource, FallbackFileLabel, Options)
				    : Hit.Documentation;
				Mapped.ContainerName = StripTypeScopeMarkers(Hit.ContainerName);
				if (Hit.Name.find("$arity") != std::string::npos && !Mapped.ContainerName.empty() &&
				    Mapped.Name.rfind(Mapped.ContainerName + ".", 0) == 0)
				{
					Mapped.Name.erase(0, Mapped.ContainerName.size() + 1);
				}
				Mapped.FileLabel = Hit.FileLabel;
				Mapped.DefinitionRange.StartLine = Hit.DefLine;
				Mapped.DefinitionRange.StartColumn = Hit.DefColumn;
				Mapped.DefinitionRange.EndLine = Hit.DefLine;
				Mapped.DefinitionRange.EndColumn = Hit.DefColumn;
				Mapped.bExported = Hit.bExported;
				if (const std::string Permissions = BuildW2PermissionSummary(Mapped, CurrentSource, Options);
				    !Permissions.empty())
				{
					if (!Mapped.Documentation.empty())
					{
						Mapped.Documentation += "\n\n";
					}
					Mapped.Documentation += Permissions;
				}
				Result.Definitions.push_back(std::move(Mapped));
			}

			if (Options.Bindings && !Options.ModuleEnvironment && Result.bHasToken && !Result.TokenText.empty())
			{
				bool bAlreadyHas = false;
				for (const FHoverHit& Hit : Result.Definitions)
				{
					// Annotation definitions retain canonical spelling under relaxed name matching.
					if (Hit.Name == Result.TokenText || Hit.Kind == EOutlineSymbolKind::Annotation)
					{
						bAlreadyHas = true;
						break;
					}
				}
				if (!bAlreadyHas)
				{
					const auto& HostFunctions = Options.Bindings->GetFunctions();
					if (std::any_of(HostFunctions.begin(), HostFunctions.end(), [&](const auto& F)
					{
						return F.Name == Result.TokenText;
					}))
					{
						for (const auto& Function : HostFunctions)
						{
							if (Function.Name != Result.TokenText)
							{
								continue;
							}
							FHoverHit Hit;
							Hit.Kind = EOutlineSymbolKind::Function;
							Hit.Name = Function.Name;
							Hit.Detail = VeroScript::FormatHostAnnotations(Function.Annotations);
							if (!Hit.Detail.empty())
							{
								Hit.Detail.push_back(' ');
							}
							Hit.Detail += VeroScript::FormatHostFunctionSignature(Function);
							Hit.Documentation = VeroScript::FormatHostDocumentation(
							    Function.Documentation, Function.ParamNames,
							    Function.ParamDocumentation, Function.ReturnDocumentation,
							    Function.Annotations, Function.ParamAnnotations);
							Hit.FileLabel = FallbackFileLabel;
							Result.Definitions.push_back(std::move(Hit));
						}
					}
					else if (const VeroScript::FHostTypeDesc* const Type =
					             Options.Bindings->FindType(Result.TokenText))
					{
						FHoverHit Hit;
						switch (Type->Kind)
						{
						case VeroScript::EHostTypeKind::Enum:
							{
								Hit.Kind = EOutlineSymbolKind::Enum;
								break;
							}
						case VeroScript::EHostTypeKind::Struct:
							{
								Hit.Kind = EOutlineSymbolKind::Struct;
								break;
							}
						default:
							{
								Hit.Kind = EOutlineSymbolKind::Class;
								break;
							}
						}
						Hit.Name = Type->Name;
						Hit.Detail = VeroScript::FormatHostAnnotations(Type->Annotations);
						if (!Hit.Detail.empty())
						{
							Hit.Detail.push_back(' ');
						}
						Hit.Detail += VeroScript::HostTypeKindName(Type->Kind);
						Hit.Documentation = VeroScript::FormatHostDocumentation(
						    Type->Documentation, {}, {}, {}, Type->Annotations, {});
						Hit.FileLabel = FallbackFileLabel;
						Result.Definitions.push_back(std::move(Hit));
					}
					else
					{
						for (const VeroScript::FHostAnnotationDesc& Annotation :
						    Options.Bindings->GetAnnotations())
						{
							if (!VeroScript::AnnotationNamesEqual(Annotation.Name, Result.TokenText, Annotation.CaseSensitive))
							{
								continue;
							}
							FHoverHit Hit;
							Hit.Kind = EOutlineSymbolKind::Annotation;
							Hit.Name = Annotation.Name;
							Hit.Detail = Annotation.Detail.empty()
							    ? std::string("annotation")
							    : Annotation.Detail;
							Hit.Documentation = Annotation.Documentation;
							Hit.FileLabel = FallbackFileLabel;
							Result.Definitions.push_back(std::move(Hit));
							break;
						}
					}
				}
			}

			Result.Contents = FormatContents(Result.Definitions);
			return Result;
		}

		Detail::FSymbolQueryOptions ToQueryOptions(const FHoverOptions& Options)
		{
			Detail::FSymbolQueryOptions Out;
			Out.ImportPaths = Options.ImportPaths;
			Out.StdlibSearchPaths = Options.StdlibSearchPaths;
			Out.ImplicitImportPaths = Options.ImplicitImportPaths;
			Out.bAllowCircularImports = Options.bAllowCircularImports;
			Out.bAllowProjectWideAccess = Options.bAllowProjectWideAccess;
			Out.Defines = Options.Defines;
			Out.PredefinedMacros = Options.PredefinedMacros;
			Out.SourceOverlays = ToEngineOverlays(Options.SourceOverlays);
			Out.Bindings = Options.Bindings;
			Out.AnnotationProcessing = Options.AnnotationProcessing;
			Out.CompileProcessing = Options.CompileProcessing;
			Out.ScriptCompileExtensions = Options.ScriptCompileExtensions;
			Out.ModuleEnvironment = Options.ModuleEnvironment;
			return Out;
		}

		Detail::FTextPosition ToEnginePosition(const FTextPosition Position)
		{
			return Detail::FTextPosition{Position.Line, Position.Column};
		}
	}

	std::string VeroScriptHover::FormatMarkdown(const FHoverResult& Result)
	{
		Locale::InitializeModuleFromEnvironment("VeroScriptTooling");
		return FormatContents(Result.Definitions, true);
	}

	FHoverResult VeroScriptHover::HoverAtSource(
	    const std::string_view Source,
	    const FTextPosition Position,
	    const std::string_view FileLabel,
	    const FHoverOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FHoverResult>(Failure);
			}

			return HoverAtSource(Source, Position, FileLabel, Effective);
		}

		return FromQueryResult(
		    Detail::VeroScriptSymbolQuery::QueryAtSource(
		        Source,
		        ToEnginePosition(Position),
		        FileLabel,
		        ToQueryOptions(Options)),
		    FileLabel,
		    Source,
		    Options);
	}

	FHoverResult VeroScriptHover::HoverAtFile(
	    const std::string_view FilePath,
	    const FTextPosition Position,
	    const FHoverOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FHoverResult>(Failure);
			}

			return HoverAtFile(FilePath, Position, Effective);
		}

		std::string Source;
		ReadSourceFile(FilePath, Source);
		return FromQueryResult(
		    Detail::VeroScriptSymbolQuery::QueryAtFile(
		        FilePath,
		        ToEnginePosition(Position),
		        ToQueryOptions(Options)),
		    FilePath,
		    Source,
		    Options);
	}
}
