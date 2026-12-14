// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "BuildInternal.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptLexer.h"
#include "VeroScriptPath.h"
#include "VeroScriptPackageContracts.h"
#include "VeroScriptPreprocessor.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptExecutable.h"
#include "VeroScriptVersion.h"
#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <thread>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace VeroScript::Build
{
	using namespace Detail;
	namespace
	{
		constexpr const char* ReceiptName = ".veroscript-build.json";

		std::atomic<std::uint64_t> GDefaultModulePackageWrites{0};
		std::atomic<std::uint64_t> GCustomModulePackageWrites{0};
		std::atomic<std::uint64_t> GCustomWriterPackagePreValidations{0};
		std::atomic<std::uint64_t> GProgramEntryReuses{0};
		std::atomic<std::uint64_t> GArchiveAssemblies{0};
		std::atomic<std::uint64_t> GApplicationMemoryOpens{0};
		std::atomic<std::uint64_t> GApplicationMemoryPrepares{0};
		std::atomic<std::uint64_t> GApplicationFileOpens{0};
		std::atomic<std::uint64_t> GApplicationFilePrepares{0};

		std::atomic<std::uint64_t> GFullDiscoveryCalls{0};
		std::atomic<std::uint64_t> GDiscoverySkipChecks{0};
		std::atomic<std::uint64_t> GDiscoverySkipHits{0};
		std::atomic<std::uint64_t> GDiscoverySkipRejects{0};
		std::atomic<std::uint64_t> GDiscoveryRetries{0};
		std::atomic<std::uint64_t> GDiscoveryPreCommitMismatches{0};

		using FPreCommitVerifyCallback = std::function<bool(const std::string& Target,
		    const std::string& FormalReflectionDigest, std::string& OutMismatchReason)>;

		void CollectDiscoveryRegistryReasons(const std::shared_ptr<const FCompileProcessorRegistry>& Registry,
		    const std::string& ImplFingerprint, const std::string& Prefix,
		    std::vector<std::string>& OutReasons, bool& bOutLocationSensitive,
		    bool& bOutObserveComments, bool& bOutObserveSyntax)
		{
			if (!Registry) return;
			if (!Registry->IsFrozen())
			{
				OutReasons.push_back(Prefix + "processor-registry-not-frozen");
			}
			if (ImplFingerprint.empty())
			{
				OutReasons.push_back(Prefix + "processor-implementation-fingerprint-missing");
			}
			for (const auto& Processor : Registry->GetProcessors())
			{
				if (!Processor.Cacheable)
				{
					OutReasons.push_back(Prefix + "processor-not-cacheable:" + Processor.ProcessorId);
				}
				if (Processor.Version.empty())
				{
					OutReasons.push_back(Prefix + "processor-version-missing:" + Processor.ProcessorId);
				}
				if ((Processor.Phases & (CompilePhaseMask(ECompileProcessingPhase::RawSource) |
				                            CompilePhaseMask(ECompileProcessingPhase::ActiveSource))) != 0 ||
				    (Processor.Operations & CompileOperationMask(ECompileOperation::EditSource)) != 0)
				{
					bOutLocationSensitive = true;
				}
				for (const auto& Sub : Processor.Subscriptions)
				{
					if (Sub.Event == ECompileProcessingEvent::Comment)
					{
						bOutObserveComments = true;
					}
					if (Sub.Event == ECompileProcessingEvent::Syntax)
					{
						bOutObserveSyntax = true;
					}
				}
			}
		}

		void CollectDiscoveryServiceReasons(const FServices& Services,
		    std::vector<std::string>& OutReasons, bool& bOutLocationSensitive,
		    bool& bOutObserveComments, bool& bOutObserveSyntax)
		{
			bOutLocationSensitive = false;
			bOutObserveComments = false;
			bOutObserveSyntax = false;
			const auto& O = Services.Compile;
			if (Services.Protection)
			{
				OutReasons.push_back("protected-application");
			}
			if (!O.CompileProcessing.bCacheable)
			{
				OutReasons.push_back("compile-processing-not-cacheable");
			}
			if (O.CompileProcessing.PrepareSource)
			{
				OutReasons.push_back("compile-processing-prepare-source-unverifiable");
			}
			if (O.CompileProcessing.ReadDependency)
			{
				OutReasons.push_back("compile-processing-read-dependency-unverifiable");
			}
			if (!O.CompileProcessing.InitialDependencies.empty())
			{
				OutReasons.push_back("compile-processing-initial-dependencies-unverifiable");
			}
			CollectDiscoveryRegistryReasons(O.CompileProcessing.Registry, O.CompileProcessing.ImplementationFingerprint,
			    {}, OutReasons, bOutLocationSensitive, bOutObserveComments, bOutObserveSyntax);
			if (O.AnnotationProcessing.ReadDependency)
			{
				OutReasons.push_back("annotation-processing-read-dependency-unverifiable");
			}
			if (O.AnnotationProcessing.Registry)
			{
				if (!O.AnnotationProcessing.Registry->IsFrozen())
				{
					OutReasons.push_back("annotation-registry-not-frozen");
				}
				if (Services.Identity.empty())
				{
					OutReasons.push_back("annotation-host-identity-missing");
				}
				for (const auto& Proc : O.AnnotationProcessing.Registry->GetProcessors())
				{
					if (!Proc.Cacheable)
					{
						OutReasons.push_back("annotation-processor-not-cacheable:" + Proc.ProcessorId);
					}
				}
			}
			if (!O.ScriptCompileExtensions.Roots.empty())
			{
				OutReasons.push_back("script-compile-extensions-unverifiable");
			}
			if (Services.Identity.empty() &&
			    (O.Bindings || O.Natives || !O.CompileProcessing.AnnotationDefinitions.empty()))
			{
				OutReasons.push_back("host-identity-missing");
			}
			if (O.ModuleEnvironment)
			{
				const auto& E = O.ModuleEnvironment->GetDescription();
				if (E.Bindings && Services.Identity.empty())
				{
					OutReasons.push_back("module-environment-host-identity-missing");
				}
				if (E.ArtifactReader || E.ArtifactDecoder)
				{
					OutReasons.push_back("module-environment-custom-artifact-io");
				}
				if (E.CompileProcessing.PrepareSource || E.CompileProcessing.ReadDependency)
				{
					OutReasons.push_back("module-environment-unverifiable-processing-callbacks");
				}
				if (!E.CompileProcessing.InitialDependencies.empty())
				{
					OutReasons.push_back("module-environment-initial-dependencies-unverifiable");
				}
				if (!E.CompileProcessing.bCacheable)
				{
					OutReasons.push_back("module-environment-processing-not-cacheable");
				}
				if (!E.ScriptCompileExtensions.Roots.empty())
				{
					OutReasons.push_back("module-environment-script-extensions-unverifiable");
				}
				CollectDiscoveryRegistryReasons(E.CompileProcessing.Registry, E.CompileProcessing.ImplementationFingerprint,
				    "module-environment-", OutReasons, bOutLocationSensitive, bOutObserveComments, bOutObserveSyntax);
			}
		}

		bool PreprocessScriptForDiscoveryScreening(const std::string& RawSource, const std::string& LogicalPath,
		    const FBuildPlan::FImpl& P, const J& Target, std::string& OutPreprocessed, std::string& OutReason)
		{
			std::unordered_map<std::string, std::string> InitialDefines;
			const auto AddDefine = [&](std::string_view Def)
			{
				const auto Eq = Def.find('=');
				if (Eq == std::string_view::npos)
				{
					InitialDefines[std::string(Def)] = "1";
				}
				else
				{
					InitialDefines[std::string(Def.substr(0, Eq))] = std::string(Def.substr(Eq + 1));
				}
			};
			for (const auto& Def : P.Defines)
			{
				AddDefine(Def);
			}
			for (const auto& Def : Target.value("compile", J::object()).value("defines", std::vector<std::string>{}))
			{
				AddDefine(Def);
			}
			FPreprocessContext Context;
			Context.LogicalPath = LogicalPath;
			Context.Mode = EPreprocessMode::Standalone;
			FPreprocessorSession Session(RawSource, InitialDefines, P.Services.Compile.PredefinedMacros, Context, false);
			const auto Step = Session.Advance();
			if (Step != EPreprocessStep::Complete)
			{
				OutReason = "preprocess-failed";
				return false;
			}
			if (Session.Result().bContainsExportDirective)
			{
				OutReason = "public-macro-export-directive";
				return false;
			}
			OutPreprocessed = Session.Source();
			return true;
		}

		struct FBodySpan
		{
			std::size_t OpenBraceOffset = 0;
			std::size_t ContentBegin = 0;
			std::size_t ContentEnd = 0;
			std::size_t CloseBraceOffset = 0;
			std::size_t FirstTokenIndex = 0;
			std::size_t EndTokenIndex = 0;
		};

		std::string MaskPreprocessorDirectivesForLexing(std::string_view Source,
		    std::vector<std::pair<std::size_t, std::size_t>>& OutDirectiveRanges)
		{
			OutDirectiveRanges.clear();
			std::string Masked(Source.begin(), Source.end());
			const std::size_t N = Source.size();
			std::size_t I = 0;
			bool bAtLineStart = true;
			bool bInBlockComment = false;
			while (I < N)
			{
				if (bInBlockComment)
				{
					if (Source[I] == '*' && I + 1 < N && Source[I + 1] == '/')
					{
						bInBlockComment = false;
						I += 2;
					}
					else
					{
						++I;
					}
					continue;
				}
				const char C = Source[I];
				if (C == '\n' || C == '\r')
				{
					bAtLineStart = true;
					++I;
					continue;
				}
				if (bAtLineStart && (C == ' ' || C == '\t'))
				{
					++I;
					continue;
				}
				if (bAtLineStart && C == '#')
				{
					const std::size_t Start = I;
					bool bContinued = false;
					while (I < N)
					{
						if (Source[I] == '\\')
						{
							if (I + 1 < N && Source[I + 1] == '\n')
							{
								bContinued = true;
								Masked[I] = ' ';
								++I;
								++I;
								continue;
							}
							if (I + 2 < N && Source[I + 1] == '\r' && Source[I + 2] == '\n')
							{
								bContinued = true;
								Masked[I] = ' ';
								++I;
								++I;
								++I;
								continue;
							}
						}
						if (Source[I] == '\n' || Source[I] == '\r')
						{
							if (!bContinued)
							{
								break;
							}
							bContinued = false;
							++I;
							continue;
						}
						bContinued = false;
						Masked[I] = ' ';
						++I;
					}
					OutDirectiveRanges.emplace_back(Start, I);
					bAtLineStart = true;
					continue;
				}
				bAtLineStart = false;
				if (C == '/' && I + 1 < N && Source[I + 1] == '/')
				{
					I += 2;
					while (I < N && Source[I] != '\n' && Source[I] != '\r')
					{
						++I;
					}
					continue;
				}
				if (C == '/' && I + 1 < N && Source[I + 1] == '*')
				{
					bInBlockComment = true;
					I += 2;
					continue;
				}
				if (C == '"' || C == '\'')
				{
					const char Quote = C;
					++I;
					while (I < N)
					{
						if (Source[I] == '\\' && I + 1 < N)
						{
							I += 2;
							continue;
						}
						if (Source[I] == Quote)
						{
							++I;
							break;
						}
						++I;
					}
					continue;
				}
				++I;
			}
			return Masked;
		}

		bool ExtractOrdinaryBodySpans(std::string_view MaskedSource, const std::vector<FToken>& Tokens,
		    std::vector<FBodySpan>& OutBodies, std::string& OutReason)
		{
			OutBodies.clear();
			const auto TokenOffset = [&](const FToken& Tok) -> std::size_t
			{
				return static_cast<std::size_t>(Tok.Lexeme.data() - MaskedSource.data());
			};
			const auto FindMatchingBrace = [&](std::size_t OpenIdx, std::size_t& OutCloseIdx) -> bool
			{
				int Depth = 0;
				for (std::size_t J = OpenIdx; J < Tokens.size(); ++J)
				{
					if (Tokens[J].Kind == ETokenKind::EndOfFile) return false;
					if (Tokens[J].Lexeme == "{") ++Depth;
					else if (Tokens[J].Lexeme == "}")
					{
						--Depth;
						if (Depth == 0)
						{
							OutCloseIdx = J;
							return true;
						}
					}
				}
				return false;
			};

			struct FScopeEntry
			{
				bool bTemplateScope = false;
			};
			std::vector<FScopeEntry> Scopes;
			std::vector<std::size_t> HeaderTokens;
			int ParenDepth = 0;
			int BracketDepth = 0;
			int AngleDepth = 0;

			for (std::size_t I = 0; I < Tokens.size(); ++I)
			{
				const auto& Tok = Tokens[I];
				if (Tok.Kind == ETokenKind::EndOfFile) break;
				const std::string_view Lex = Tok.Lexeme;

				if (Lex == "(")
				{
					++ParenDepth;
					HeaderTokens.push_back(I);
					continue;
				}
				if (Lex == ")")
				{
					if (ParenDepth == 0)
					{
						OutReason = "syntax-unbalanced-paren";
						return false;
					}
					--ParenDepth;
					HeaderTokens.push_back(I);
					continue;
				}
				if (Lex == "[")
				{
					++BracketDepth;
					HeaderTokens.push_back(I);
					continue;
				}
				if (Lex == "]")
				{
					if (BracketDepth == 0)
					{
						OutReason = "syntax-unbalanced-bracket";
						return false;
					}
					--BracketDepth;
					HeaderTokens.push_back(I);
					continue;
				}

				if (ParenDepth == 0 && BracketDepth == 0)
				{
					if (Lex == ";")
					{
						HeaderTokens.clear();
						AngleDepth = 0;
						continue;
					}
					if (Lex == "}")
					{
						if (Scopes.empty())
						{
							OutReason = "syntax-unbalanced-brace";
							return false;
						}
						Scopes.pop_back();
						HeaderTokens.clear();
						AngleDepth = 0;
						continue;
					}
					if (Lex == "{")
					{
						bool bContainer = false;
						bool bEnum = false;
						bool bTemplateHeader = false;
						bool bHasEqualsAtDepth0 = false;
						bool bHasDeducedOrConstexpr = false;
						bool bHasBalancedParens = false;
						std::size_t LastCloseParenPosInHeader = std::string::npos;
						int LocalParen = 0;
						int LocalBracket = 0;

						bool bInAnnotationArgs = false;
						int AnnotationParenDepth = 0;
						for (std::size_t H = 0; H < HeaderTokens.size(); ++H)
						{
							const std::string_view HLex = Tokens[HeaderTokens[H]].Lexeme;
							if (bInAnnotationArgs)
							{
								if (HLex == "(") ++AnnotationParenDepth;
								else if (HLex == ")")
								{
									--AnnotationParenDepth;
									if (AnnotationParenDepth == 0) bInAnnotationArgs = false;
								}
								continue;
							}
							if (HLex == "@" && LocalParen == 0 && LocalBracket == 0)
							{
								// Skip `@Name` and optional `@Name(...)` annotation arguments so they
								// are never mistaken for a function parameter list.
								if (H + 1 < HeaderTokens.size())
								{
									++H;
									while (H + 2 < HeaderTokens.size() &&
									       (Tokens[HeaderTokens[H + 1]].Lexeme == "." ||
									        Tokens[HeaderTokens[H + 1]].Lexeme == "::"))
									{
										H += 2;
									}
									if (H + 1 < HeaderTokens.size() && Tokens[HeaderTokens[H + 1]].Lexeme == "(")
									{
										bInAnnotationArgs = true;
										AnnotationParenDepth = 0;
									}
								}
								continue;
							}
							if (HLex == "(") ++LocalParen;
							else if (HLex == ")")
							{
								--LocalParen;
								if (LocalParen == 0 && LocalBracket == 0)
								{
									bHasBalancedParens = true;
									LastCloseParenPosInHeader = H;
								}
							}
							else if (HLex == "[") ++LocalBracket;
							else if (HLex == "]") --LocalBracket;

							if (LocalBracket == 0 && (HLex == "auto" || HLex == "decltype" || HLex == "constexpr"))
							{
								bHasDeducedOrConstexpr = true;
							}
							if (LocalParen == 0 && LocalBracket == 0)
							{
								if (HLex == "namespace" || HLex == "class" || HLex == "struct" || HLex == "interface")
								{
									bContainer = true;
								}
								else if (HLex == "enum")
								{
									bEnum = true;
								}
								else if (HLex == "template" || HLex == "concept" || HLex == "requires" || HLex == "where")
								{
									bTemplateHeader = true;
								}
								else if (HLex == "=")
								{
									bHasEqualsAtDepth0 = true;
								}
							}
						}

						const bool bInTemplate = bTemplateHeader ||
						    std::any_of(Scopes.begin(), Scopes.end(), [](const FScopeEntry& S) { return S.bTemplateScope; });

						if (bContainer && !bHasEqualsAtDepth0)
						{
							Scopes.push_back({bInTemplate});
							HeaderTokens.clear();
							AngleDepth = 0;
							continue;
						}

						std::size_t CloseIdx = 0;
						if (!FindMatchingBrace(I, CloseIdx))
						{
							OutReason = "syntax-unbalanced-brace";
							return false;
						}

						bool bEligibleOrdinaryBody = !bContainer && !bEnum && !bInTemplate &&
						    !bHasEqualsAtDepth0 && !bHasDeducedOrConstexpr && bHasBalancedParens &&
						    LastCloseParenPosInHeader != std::string::npos;

						// Reject if header contains non-function declaration keywords (using/typedef/import).
						if (bEligibleOrdinaryBody)
						{
							for (const std::size_t HIdx : HeaderTokens)
							{
								const std::string_view HLex = Tokens[HIdx].Lexeme;
								if (HLex == "using" || HLex == "typedef" || HLex == "import")
								{
									bEligibleOrdinaryBody = false;
									break;
								}
							}
						}

						if (bEligibleOrdinaryBody)
						{
							const std::size_t OpenOff = TokenOffset(Tokens[I]);
							const std::size_t CloseOff = TokenOffset(Tokens[CloseIdx]);
							OutBodies.push_back({OpenOff, OpenOff + 1, CloseOff, CloseOff, I + 1, CloseIdx});
						}

						I = CloseIdx;
						HeaderTokens.clear();
						AngleDepth = 0;
						continue;
					}
				}

				(void)AngleDepth;
				HeaderTokens.push_back(I);
			}

			if (!Scopes.empty() || ParenDepth != 0 || BracketDepth != 0)
			{
				OutReason = "syntax-unbalanced-eof";
				return false;
			}
			return true;
		}

		bool BodyCommentsSafe(std::string_view OldBody, std::string_view NewBody, bool bObserveComments,
		    std::string& OutReason)
		{
			const auto ExtractComments = [](std::string_view Text, std::vector<std::string>& OutComments,
			                                 bool& bHasMarkerOrDoc) -> bool
			{
				OutComments.clear();
				bHasMarkerOrDoc = false;
				const std::size_t N = Text.size();
				std::size_t I = 0;
				while (I < N)
				{
					const char C = Text[I];
					if (C == '"' || C == '\'')
					{
						const char Quote = C;
						++I;
						while (I < N)
						{
							if (Text[I] == '\\' && I + 1 < N)
							{
								I += 2;
								continue;
							}
							if (Text[I] == Quote)
							{
								++I;
								break;
							}
							++I;
						}
						continue;
					}
					if (C == '/' && I + 1 < N && Text[I + 1] == '/')
					{
						const std::size_t Start = I;
						I += 2;
						while (I < N && Text[I] != '\n' && Text[I] != '\r') ++I;
						const std::string_view Comment = Text.substr(Start, I - Start);
						if (Comment.rfind("///", 0) == 0 || Comment.rfind("//!", 0) == 0 ||
						    Comment.find('@') != std::string_view::npos ||
						    Comment.find("[[") != std::string_view::npos ||
						    Comment.find("GENERATED") != std::string_view::npos)
						{
							bHasMarkerOrDoc = true;
						}
						OutComments.emplace_back(Comment);
						continue;
					}
					if (C == '/' && I + 1 < N && Text[I + 1] == '*')
					{
						const std::size_t Start = I;
						I += 2;
						bool Closed = false;
						while (I + 1 < N)
						{
							if (Text[I] == '*' && Text[I + 1] == '/')
							{
								I += 2;
								Closed = true;
								break;
							}
							++I;
						}
						if (!Closed) return false;
						const std::string_view Comment = Text.substr(Start, I - Start);
						if (Comment.rfind("/**", 0) == 0 || Comment.rfind("/*!", 0) == 0 ||
						    Comment.find('@') != std::string_view::npos ||
						    Comment.find("[[") != std::string_view::npos ||
						    Comment.find("GENERATED") != std::string_view::npos)
						{
							bHasMarkerOrDoc = true;
						}
						OutComments.emplace_back(Comment);
						continue;
					}
					++I;
				}
				return true;
			};

			std::vector<std::string> OldComments, NewComments;
			bool OldMarker = false, NewMarker = false;
			if (!ExtractComments(OldBody, OldComments, OldMarker) || !ExtractComments(NewBody, NewComments, NewMarker))
			{
				OutReason = "unterminated-comment-in-body";
				return false;
			}
			if (OldMarker || NewMarker)
			{
				OutReason = "generation-marker-or-doc-comment-in-body";
				return false;
			}
			if (bObserveComments && OldComments != NewComments)
			{
				OutReason = "observable-comment-changed-in-body";
				return false;
			}
			return true;
		}

		bool BodyTokensSafe(const std::vector<FToken>& Tokens, const FBodySpan& Span,
		    const std::vector<std::pair<std::size_t, std::size_t>>& DirectiveRanges, std::string& OutReason)
		{
			for (const auto& Range : DirectiveRanges)
			{
				if (Range.second > Span.OpenBraceOffset && Range.first <= Span.CloseBraceOffset)
				{
					OutReason = "preprocessor-directive-in-body";
					return false;
				}
			}
			for (std::size_t I = Span.FirstTokenIndex; I < Span.EndTokenIndex && I < Tokens.size(); ++I)
			{
				const std::string_view Lex = Tokens[I].Lexeme;
				if (Lex == "struct" || Lex == "class" || Lex == "interface" || Lex == "enum" ||
				    Lex == "using" || Lex == "typedef" || Lex == "concept" || Lex == "namespace" ||
				    Lex == "export" || Lex == "import" || Lex == "template" || Lex == "constexpr" ||
				    Lex == "static_assert" || Lex == "requires" || Lex == "decltype")
				{
					OutReason = "local-type-or-decl-in-body";
					return false;
				}
				if (Lex == "@" || (Lex == "[" && I + 1 < Span.EndTokenIndex && Tokens[I + 1].Lexeme == "["))
				{
					OutReason = "annotation-in-body";
					return false;
				}
				if (Lex == "__LINE__" || Lex == "__FILE__")
				{
					OutReason = "generation-marker-in-body";
					return false;
				}
			}
			return true;
		}

		bool ScreenBodyOnlyEdit(std::string_view OldSource, std::string_view NewSource,
		    std::string_view FileLabel, bool bObserveComments, std::string& OutReason)
		{
			if (OldSource == NewSource)
			{
				return true;
			}
			std::vector<std::pair<std::size_t, std::size_t>> OldDirectives, NewDirectives;
			const std::string OldMasked = MaskPreprocessorDirectivesForLexing(OldSource, OldDirectives);
			const std::string NewMasked = MaskPreprocessorDirectivesForLexing(NewSource, NewDirectives);

			VeroScriptLexer OldLexer(OldMasked, FileLabel);
			const auto& OldTokens = OldLexer.Tokenize();
			if (OldLexer.HasError())
			{
				OutReason = "baseline-lexer-error";
				return false;
			}
			VeroScriptLexer NewLexer(NewMasked, FileLabel);
			const auto& NewTokens = NewLexer.Tokenize();
			if (NewLexer.HasError())
			{
				OutReason = "current-lexer-error";
				return false;
			}

			std::vector<FBodySpan> OldBodies, NewBodies;
			if (!ExtractOrdinaryBodySpans(OldMasked, OldTokens, OldBodies, OutReason) ||
			    !ExtractOrdinaryBodySpans(NewMasked, NewTokens, NewBodies, OutReason))
			{
				return false;
			}
			if (OldBodies.size() != NewBodies.size())
			{
				OutReason = "declaration-outline-changed";
				return false;
			}

			// Every byte outside recognized ordinary function/method bodies must match byte-for-byte.
			std::size_t OldCursor = 0;
			std::size_t NewCursor = 0;
			for (std::size_t I = 0; I < OldBodies.size(); ++I)
			{
				const std::string_view OldOutside = OldSource.substr(OldCursor, OldBodies[I].ContentBegin - OldCursor);
				const std::string_view NewOutside = NewSource.substr(NewCursor, NewBodies[I].ContentBegin - NewCursor);
				if (OldOutside != NewOutside)
				{
					OutReason = "outside-body-changed";
					return false;
				}
				OldCursor = OldBodies[I].ContentEnd;
				NewCursor = NewBodies[I].ContentEnd;
			}
			if (OldSource.substr(OldCursor) != NewSource.substr(NewCursor))
			{
				OutReason = "outside-body-changed";
				return false;
			}

			// Inspect every modified ordinary body for high-risk constructs.
			for (std::size_t I = 0; I < OldBodies.size(); ++I)
			{
				const std::string_view OldBody = OldSource.substr(
				    OldBodies[I].ContentBegin, OldBodies[I].ContentEnd - OldBodies[I].ContentBegin);
				const std::string_view NewBody = NewSource.substr(
				    NewBodies[I].ContentBegin, NewBodies[I].ContentEnd - NewBodies[I].ContentBegin);
				if (OldBody == NewBody)
				{
					continue;
				}
				if (!BodyTokensSafe(OldTokens, OldBodies[I], OldDirectives, OutReason) ||
				    !BodyTokensSafe(NewTokens, NewBodies[I], NewDirectives, OutReason))
				{
					return false;
				}
				if (!BodyCommentsSafe(OldBody, NewBody, bObserveComments, OutReason))
				{
					return false;
				}
			}
			return true;
		}

		FDeclarationDiscoveryCredential BuildDiscoveryCredential(const FBuildPlan::FImpl& P,
		    const std::string& Target, const J& TargetJson,
		    const FDeclarationInspectionResult& Inspected,
		    const std::optional<FCompileInputSnapshot>& RawSnapshot,
		    bool bOutsideScan)
		{
			FDeclarationDiscoveryCredential Cred;
			Cred.FormatVersion = 1;
			Cred.Target = Target;
			Cred.DiscoveryEnvironmentKey = P.DiscoveryEnvironmentKey;
			Cred.InputIdentity = P.Identity;

			bool bLocationSensitive = false;
			bool bObserveComments = false;
			bool bObserveSyntax = false;
			CollectDiscoveryServiceReasons(P.Services, Cred.IncompletenessReasons,
			    bLocationSensitive, bObserveComments, bObserveSyntax);
			Cred.bLocationSensitive = bLocationSensitive;

			// Record session/overlay inputs separately from physical inputs.
			for (const auto& Overlay : P.Services.Compile.SourceOverlays)
			{
				Cred.SessionInputs.push_back({
				    Overlay.Path,
				    Application::ContentSha256(Overlay.Source),
				    Overlay.Source.size(),
				    CompileInputPurposeMask(ECompileInputPurpose::ScriptSource)});
			}

			if (!Inspected.PreparedProgram)
			{
				Cred.IncompletenessReasons.push_back("missing-prepared-program");
			}
			else
			{
				if (!Inspected.PreparedProgram->IsCacheable())
				{
					Cred.IncompletenessReasons.push_back("prepared-program-not-cacheable");
				}
				Cred.DiscoveryReflectionDigest = ComputeCanonicalReflectionProjectionDigest(*Inspected.PreparedProgram, false);
				Cred.DiscoveryLocationReflectionDigest = ComputeCanonicalReflectionProjectionDigest(*Inspected.PreparedProgram, true);
				if (Cred.DiscoveryReflectionDigest.empty())
				{
					Cred.IncompletenessReasons.push_back("reflection-projection-digest-failed");
				}
			}

			if (!RawSnapshot.has_value())
			{
				Cred.IncompletenessReasons.push_back("missing-input-snapshot");
			}
			else
			{
				if (RawSnapshot->ProofVersion != CompileInputProofVersion)
				{
					Cred.IncompletenessReasons.push_back("input-proof-version-mismatch");
				}
				if (!RawSnapshot->bIncludesGenerationPhases)
				{
					Cred.IncompletenessReasons.push_back("missing-generation-phase-proof");
				}
				if (!RawSnapshot->bComplete)
				{
					Cred.IncompletenessReasons.push_back("incomplete-input-read-set");
				}
				if (!RawSnapshot->bCacheable)
				{
					Cred.IncompletenessReasons.push_back("input-snapshot-not-cacheable");
				}
				if (RawSnapshot->Files.empty())
				{
					Cred.IncompletenessReasons.push_back("empty-physical-input-set");
				}
				if (RawSnapshot->Resolutions.empty())
				{
					Cred.IncompletenessReasons.push_back("empty-resolution-proof");
				}
				for (const auto& Failure : RawSnapshot->ReuseFailures)
				{
					Cred.IncompletenessReasons.push_back("snapshot-reuse-failure:" + Failure);
				}
				if (bOutsideScan)
				{
					Cred.IncompletenessReasons.push_back("input-outside-planned-scan");
				}
				Cred.PhysicalInputs = *RawSnapshot;
			}

			if (Cred.IncompletenessReasons.empty() && Cred.PhysicalInputs.has_value())
			{
				for (const auto& File : Cred.PhysicalInputs->Files)
				{
					if (File.PurposeMask != CompileInputPurposeMask(ECompileInputPurpose::ScriptSource))
					{
						continue;
					}
					if (File.Size > P.Request.Limits.Content.MaxFileBytes)
					{
						Cred.IncompletenessReasons.push_back("baseline-script-exceeds-budget:" + File.PhysicalPath);
						break;
					}
					const std::string RawText = Read(PathUtil::FromUtf8(File.PhysicalPath), P.Request.Limits);
					if (Application::ContentSha256(RawText) != File.Sha256)
					{
						Cred.IncompletenessReasons.push_back("baseline-script-changed-during-capture:" + File.PhysicalPath);
						break;
					}
					std::string PreprocessedText;
					std::string PrepReason;
					if (!PreprocessScriptForDiscoveryScreening(RawText, File.PhysicalPath, P, TargetJson,
					        PreprocessedText, PrepReason))
					{
						Cred.IncompletenessReasons.push_back("baseline-preprocess-unavailable:" + PrepReason);
						break;
					}
					Cred.BaselineScriptSources.emplace(File.PhysicalPath, RawText);
					Cred.BaselinePreprocessedSources.emplace(File.PhysicalPath, std::move(PreprocessedText));
				}
			}

			Cred.bEligible = Cred.IncompletenessReasons.empty();
			return Cred;
		}

		bool EnsurePlanCurrent(const FBuildPlan::FImpl& P, FDiagnostic& Error)
		{
			const auto Verified = VerifyPlanCurrent(P, P.Request, P.Services);
			if (Verified.Status == FPlanVerificationResult::EStatus::Current)
			{
				return true;
			}
			std::shared_ptr<const FBuildPlan> Refreshed;
			if (!FBuilder::Plan(P.Request, P.Services, Refreshed, Error))
			{
				return false;
			}
			if (Refreshed->GetIdentity() != P.Identity ||
			    ComputeLiveHostBindingProof(P.Services) != P.NormalizedInputs.LiveBindingProof)
			{
				Fail("plan-stale", "build inputs or provider configuration changed since planning");
			}
			return true;
		}
		class FOutputLease
		{
		public:
			explicit FOutputLease(const fs::path& Path)
			{
				Physical(Path, true);
				#if defined(_WIN32)
				Handle = CreateFileW(Path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
				    nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
				OVERLAPPED Offset{};
				if (Handle == INVALID_HANDLE_VALUE || !LockFileEx(Handle, LOCKFILE_FAIL_IMMEDIATELY | LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &Offset))
				{
					if (Handle != INVALID_HANDLE_VALUE)
					{
						CloseHandle(Handle);
					}
					Fail("output-busy", "build output is held by another build or artifact lease", NativePathText(Path));
				}
				#else
				Handle = ::open(Path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
				if (Handle < 0 || ::flock(Handle, LOCK_EX | LOCK_NB) != 0)
				{
					if (Handle >= 0)
					{
						::close(Handle);
					}
					Fail("output-busy", "build output is held by another build or artifact lease", NativePathText(Path));
				}
				#endif
			}
			~FOutputLease()
			{
				#if defined(_WIN32)
				OVERLAPPED Offset{};
				UnlockFileEx(Handle, 0, 1, 0, &Offset);
				CloseHandle(Handle);
				#else
				::flock(Handle, LOCK_UN);
				::close(Handle);
				#endif
			}

		private:
			#if defined(_WIN32)
			HANDLE Handle = INVALID_HANDLE_VALUE;
			#else
			int Handle = -1;
			#endif
		};
		fs::path TargetRoot(const FBuildPlan::FImpl& P, const std::string& N)
		{
			return PathUtil::FromUtf8(NativePathText(PathUtil::FromUtf8(P.OutputRoot) / P.Request.Profile / P.PlatformId / N));
		}
		std::string RelativeBuildPath(const fs::path& Path, const fs::path& Root)
		{
			// A single Win32 extended prefix changes the lexical root name.
			const auto Relative = PathUtil::ToUtf8(TreePath(Path).lexically_relative(TreePath(Root)));
			Safe(Relative);
			return Relative;
		}
		FArtifact Resolve(const J& V, const FBuildPlan::FImpl& P,
		    const std::map<std::string, std::map<std::string, FArtifact>>& Produced,
		    std::map<std::string, std::string>& Inputs)
		{
			FArtifact A;
			if (V.is_string())
			{
				A.Path = NativePathText(Absolute(V.get<std::string>(), PathUtil::FromUtf8(P.Request.ProjectRoot)));
				A.Type = fs::is_directory(PathUtil::FromUtf8(A.Path)) ? "directory" : "file";
				A.Kind = "generic";
			}
			else
			{
				const auto T = V.at("target").get<std::string>(), O = V.at("output").get<std::string>();
				if (!Produced.count(T) || !Produced.at(T).count(O))
				{
					Fail("artifact-missing", "upstream artifact was not produced", T + ":" + O);
				}
				A = Produced.at(T).at(O);
				if (V.contains("path"))
				{
					const auto Child = PathUtil::FromUtf8(A.Path) / PathUtil::FromUtf8(V.at("path").get<std::string>());
					Physical(Child);
					A.Path = NativePathText(Child);
					A.Type = fs::is_directory(Child) ? "directory" : "file";
					if (A.Kind == "source-tree")
					{
						A.Kind = A.Type == "directory" ? "source-tree" : "source";
					}
					A.SignaturePath.clear();
				}
			}
			Snapshot(PathUtil::FromUtf8(A.Path), Inputs, P.Request.Limits);
			if (A.Type == "file" && A.SignaturePath.empty() && fs::is_regular_file(PathUtil::FromUtf8(A.Path + ".sig.json")))
			{
				A.SignaturePath = A.Path + ".sig.json";
			}
			if (!A.SignaturePath.empty())
			{
				Snapshot(PathUtil::FromUtf8(A.SignaturePath), Inputs, P.Request.Limits);
			}
			A.Identity = Inputs.at(A.Path);
			return A;
		}
		std::vector<std::uint8_t> Data(std::string_view S)
		{
			return {S.begin(), S.end()};
		}
		std::string Text(const std::vector<std::uint8_t>& B)
		{
			return {B.begin(), B.end()};
		}
		std::string EscapeXml(std::string_view Value)
		{
			std::string Out;
			Out.reserve(Value.size());
			for (const char C : Value)
			{
				switch (C)
				{
				case '&':
					{
						Out += "&amp;";
						break;
					}
				case '<':
					{
						Out += "&lt;";
						break;
					}
				case '>':
					{
						Out += "&gt;";
						break;
					}
				case '"':
					{
						Out += "&quot;";
						break;
					}
				case '\'':
					{
						Out += "&apos;";
						break;
					}
				default:
					{
						Out.push_back(C);
						break;
					}
				}
			}
			return Out;
		}
		std::string MacOsInfoPlist(const J& Descriptor, const J& Platform, const std::string& ExecutableName)
		{
			const auto BundleId = Descriptor.at("id").get<std::string>();
			const auto Version = Descriptor.at("version").get<std::string>();
			std::string MinSystem = "11.0";
			if (Platform.is_object() && Platform.contains("minimumVersions") && Platform.at("minimumVersions").is_object())
			{
				const auto& Mins = Platform.at("minimumVersions");
				if (Mins.contains("macos") && Mins.at("macos").is_string() && !Mins.at("macos").get<std::string>().empty())
				{
					MinSystem = Mins.at("macos").get<std::string>();
				}
			}
			return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			       "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
			       "<plist version=\"1.0\">\n"
			       "<dict>\n"
			       "\t<key>CFBundleDevelopmentRegion</key>\n"
			       "\t<string>en</string>\n"
			       "\t<key>CFBundleDisplayName</key>\n"
			       "\t<string>" + EscapeXml(BundleId) + "</string>\n"
			       "\t<key>CFBundleExecutable</key>\n"
			       "\t<string>" + EscapeXml(ExecutableName) + "</string>\n"
			       "\t<key>CFBundleIdentifier</key>\n"
			       "\t<string>" + EscapeXml(BundleId) + "</string>\n"
			       "\t<key>CFBundleInfoDictionaryVersion</key>\n"
			       "\t<string>6.0</string>\n"
			       "\t<key>CFBundleName</key>\n"
			       "\t<string>" + EscapeXml(BundleId) + "</string>\n"
			       "\t<key>CFBundlePackageType</key>\n"
			       "\t<string>APPL</string>\n"
			       "\t<key>CFBundleShortVersionString</key>\n"
			       "\t<string>" + EscapeXml(Version) + "</string>\n"
			       "\t<key>CFBundleVersion</key>\n"
			       "\t<string>" + EscapeXml(Version) + "</string>\n"
			       "\t<key>LSMinimumSystemVersion</key>\n"
			       "\t<string>" + EscapeXml(MinSystem) + "</string>\n"
			       "</dict>\n"
			       "</plist>\n";
		}
		void LauncherRuntime(const std::vector<Application::FContentFile>& Content, const std::string& Runtime,
		    const fs::path& Launcher, const fs::path& Root, const FLimits& Limits)
		{
			if (Runtime.empty()) return;
			const auto Publish = [&](const fs::path& Relative, const std::vector<std::uint8_t>& Bytes)
			{
				const auto Path = Root / Relative;
				const auto Value = Text(Bytes);
				if (fs::exists(Path))
				{
					if (Read(Path, Limits) != Value)
					{
						Fail("launcher-runtime-conflict", "launcher runtime dependency has conflicting content", PathUtil::ToUtf8(Relative));
					}
				}
				else
				{
					Write(Path, Value);
				}
			};
			for (const auto& File : Content)
			{
				if (Limits.Content.CheckCancelled)
				{
					Limits.Content.CheckCancelled();
				}
				if (File.Path.rfind(Runtime + "/", 0) != 0)
				{
					continue;
				}
				const auto Path = PathUtil::FromUtf8(File.Path);
				auto Name = NativePathText(Path.filename());
				std::transform(Name.begin(), Name.end(), Name.begin(), [](unsigned char C)
				{
					return static_cast<char>(std::tolower(C));
				});
				if (Name.size() < 4 || Name.compare(Name.size() - 4, 4, ".dll") != 0 || (Name.rfind("msvcp", 0) != 0 && Name.rfind("vcruntime", 0) != 0 && Name.rfind("concrt", 0) != 0 && Name.rfind("vcomp", 0) != 0))
				{
					continue;
				}
				Publish(Launcher.parent_path() / Path.filename(), File.Bytes);
				const auto Notice = PathUtil::ToUtf8(Path.parent_path() / "licenses/MicrosoftVisualCpp/NOTICE.txt");
				const auto Found = std::find_if(Content.begin(), Content.end(), [&](const auto& F)
				{
					return F.Path == Notice;
				});
				if (Found != Content.end())
				{
					Publish(Launcher.parent_path() / "licenses/MicrosoftVisualCpp/NOTICE.txt", Found->Bytes);
				}
			}
		}
		Application::FApplicationServices ApplicationServices(const FBuildPlan::FImpl& P)
		{
			auto Services = P.Services.Application;
			if (P.Services.Protection)
			{
				Services.Protection = P.Services.Protection;
			}
			// Inspect and compile content for the declared build target. Runtime
			// compatibility with the executing host is checked when the app is run.
			Services.ValidateTarget = [Target = P.Platform, Limits = P.Request.Limits](const std::string& Json, std::string& Error)
			{
				if (Parse(Json, Limits) != Target)
				{
					Error = "application target does not match the selected build target";
					return false;
				}
				Error.clear();
				return true;
			};
			return Services;
		}

		std::function<void()> ExecutionCheck(const FBuildRequest& Request)
		{
			return [Cancel = Request.CheckCancelled, Timeout = Request.Limits.TimeoutMilliseconds,
			    Started = std::chrono::steady_clock::now()]()
			{
				if (Cancel)
				{
					Cancel();
				}
				if (Timeout && std::chrono::steady_clock::now() - Started > std::chrono::milliseconds(Timeout))
				{
					Fail("build-timeout", "build deadline exceeded");
				}
			};
		}

		bool IsCompiledTarget(const J& Target)
		{
			return Target.at("kind") == "library" ||
			    (Target.at("kind") == "application" && Target.value("mode", "compiled") == "compiled");
		}

		bool CanInspectDeclarations(const FBuildPlan::FImpl& P)
		{
			if (P.Order.size() != 1) return false;
			const auto& Target = P.Targets.at(P.Order.front());
			if (!IsCompiledTarget(Target) || Target.at("kind") != "application" || !Target.at("entry").is_string()) return false;
			const auto Policy = Protection(Target.value("protection", J::object()), true);
			if (!Policy.SigningKey.empty() || !Policy.EncryptionKey.empty()) return false;
			for (const auto& File : Target.value("files", J::array()))
			{
				if (File.contains("signature") || File.contains("protection")) return false;
			}
			return true;
		}

		void VerifyInputs(const std::map<std::string, std::string>& Inputs, const FLimits& L)
		{
			for (const auto& I : Inputs)
			{
				if (L.Content.CheckCancelled)
				{
					L.Content.CheckCancelled();
				}
				if (Fingerprint(PathUtil::FromUtf8(I.first), L) != I.second)
				{
					Fail("plan-stale", "build input changed after it was frozen", I.first);
				}
			}
		}

		bool HasAllCacheableProcessors(const std::shared_ptr<const FCompileProcessorRegistry>& Registry)
		{
			if (!Registry) return true;
			for (const auto& Processor : Registry->GetProcessors())
			{
				if (!Processor.Cacheable) return false;
			}
			return true;
		}

		bool HasStableCompileInputs(const FServices& Services)
		{
			const auto& O = Services.Compile;
			if (Services.Protection || O.CompileProcessing.Registry || O.AnnotationProcessing.Registry ||
			    O.CompileProcessing.PrepareSource || O.CompileProcessing.ReadDependency || O.AnnotationProcessing.ReadDependency ||
			    !O.CompileProcessing.InitialDependencies.empty() || !O.ScriptCompileExtensions.Roots.empty() ||
			    !O.SourceOverlays.empty() || !O.CompileProcessing.bCacheable ||
			    (Services.Identity.empty() && (O.Bindings || O.Natives || !O.CompileProcessing.AnnotationDefinitions.empty())))
			{
				return false;
			}
			if (!O.ModuleEnvironment) return true;
			const auto& E = O.ModuleEnvironment->GetDescription();
			return (!E.Bindings || !Services.Identity.empty()) &&
			    !E.ArtifactReader && !E.ArtifactDecoder && !E.CompileProcessing.Registry &&
			    !E.CompileProcessing.PrepareSource && !E.CompileProcessing.ReadDependency &&
			    E.CompileProcessing.InitialDependencies.empty() && E.CompileProcessing.bCacheable &&
			    E.ScriptCompileExtensions.Roots.empty();
		}

		void RecordCompilationInputs(std::optional<FCompileInputSnapshot>& Snapshot,
		    std::map<std::string, std::string>& Inputs, const FLimits& Limits, bool Stable,
		    bool* OutOutsideScan = nullptr)
		{
			if (OutOutsideScan) *OutOutsideScan = false;
			if (!Snapshot) return;
			std::map<std::string, std::string> KnownPaths;
			for (const auto& I : Inputs)
			{
				KnownPaths.emplace(PhysicalIdentity(PathUtil::FromUtf8(I.first)), I.first);
			}
			bool OutsideScan = false;
			for (const auto& File : Snapshot->Files)
			{
				const auto Path = PathUtil::FromUtf8(File.PhysicalPath);
				if (File.Size > Limits.Content.MaxFileBytes)
				{
					Fail("input-budget", "compiled file exceeds the build file size budget", File.PhysicalPath);
				}
				const auto Known = KnownPaths.find(PhysicalIdentity(Path));
				OutsideScan = OutsideScan || Known == KnownPaths.end();
				RecordInput(Known == KnownPaths.end() ? Path : PathUtil::FromUtf8(Known->second), File.Sha256, Inputs, Limits);
			}
			if (OutOutsideScan) *OutOutsideScan = OutsideScan;
			if (OutsideScan)
			{
				Snapshot->ReuseFailures.emplace_back("compilation read a file outside the planned inputs");
			}
			if (!Stable)
			{
				Snapshot->ReuseFailures.emplace_back("compile services do not have stable physical inputs");
			}
			Snapshot->bCacheable = Snapshot->bCacheable && Snapshot->ReuseFailures.empty();
		}

		bool ResolutionsCurrent(const FCompileInputSnapshot& Snapshot, const std::function<void()>& Check)
		{
			FAnalysisControlScope Scope([&]()
			{
				Check();
				return false;
			});
			return Snapshot.AreResolutionsCurrent();
		}

		J EncodeSnapshot(const FCompileInputSnapshot& Snapshot, bool ProgramCacheable)
		{
			J Files = J::array(), Resolutions = J::array();
			for (const auto& F : Snapshot.Files)
			{
				Files.push_back({F.PhysicalPath, F.Sha256, F.Size, F.PurposeMask});
			}
			for (const auto& R : Snapshot.Resolutions)
			{
				Resolutions.push_back({R.RequestedPath, R.PhysicalPath});
			}
			return {
			    {"proofVersion", Snapshot.ProofVersion},
			    {"includesGenerationPhases", Snapshot.bIncludesGenerationPhases},
			    {"complete", Snapshot.bComplete},
			    {"cacheable", Snapshot.bCacheable},
			    {"programCacheable", ProgramCacheable},
			    {"fingerprint", Snapshot.ModuleResolutionFingerprint},
			    {"files", Files},
			    {"resolutions", Resolutions}
			};
		}

		std::optional<FCompileInputSnapshot> ReadSnapshot(const J& Value, const J& Inputs, const FLimits& Limits,
		    const std::function<void()>& Check, bool bForProgramEntry = false)
		{
			try
			{
				if (!Value.is_object() ||
				    Value.value("proofVersion", std::uint32_t{0}) != CompileInputProofVersion ||
				    !Value.value("includesGenerationPhases", false) ||
				    !Value.value("complete", false))
				{
					return std::nullopt;
				}
				const bool bSnapshotCacheable = Value.value("cacheable", false);
				const bool bProgramCacheable = Value.value("programCacheable", false);
				FCompileInputSnapshot Snapshot;
				Snapshot.ProofVersion = CompileInputProofVersion;
				Snapshot.bIncludesGenerationPhases = true;
				Snapshot.bComplete = true;
				Snapshot.bCacheable = bForProgramEntry ? bProgramCacheable : bSnapshotCacheable;
				Snapshot.ModuleResolutionFingerprint = Value.at("fingerprint").get<std::uint64_t>();
				const auto& Files = Value.at("files");
				const auto& Resolutions = Value.at("resolutions");
				if (!Files.is_array() || Files.empty() || Files.size() > Limits.Content.MaxFiles ||
				    !Resolutions.is_array() || Resolutions.empty() || !Inputs.is_object())
				{
					return std::nullopt;
				}
				std::map<std::string, const J*> Digests;
				for (auto I = Inputs.begin(); I != Inputs.end(); ++I)
				{
					Digests.emplace(PhysicalIdentity(PathUtil::FromUtf8(I.key())), &I.value());
				}
				for (const auto& File : Files)
				{
					Check();
					if (!File.is_array() || File.size() < 4)
					{
						return std::nullopt;
					}
					FCompileFileInput Input{
					    File.at(0).get<std::string>(),
					    File.at(1).get<std::string>(),
					    File.at(2).get<std::uint64_t>(),
					    File.at(3).get<std::uint32_t>()};
					const auto Path = PathUtil::FromUtf8(Input.PhysicalPath);
					const auto Digest = Digests.find(PhysicalIdentity(Path));
					if (!Path.is_absolute() || Input.Size > Limits.Content.MaxFileBytes || Input.Sha256.size() != 64 ||
					    Input.PurposeMask == 0 || Digest == Digests.end() || *Digest->second != Input.Sha256)
					{
						return std::nullopt;
					}
					Snapshot.Files.push_back(std::move(Input));
				}
				for (const auto& Resolution : Resolutions)
				{
					FCompileInputResolution Input{Resolution.at(0).get<std::string>(), Resolution.at(1).get<std::string>()};
					if (!PathUtil::FromUtf8(Input.RequestedPath).is_absolute() ||
					    (!Input.PhysicalPath.empty() && !PathUtil::FromUtf8(Input.PhysicalPath).is_absolute()))
					{
						return std::nullopt;
					}
					Snapshot.Resolutions.push_back(std::move(Input));
				}
				if (!Snapshot.HasGenerationPhaseProof())
				{
					return std::nullopt;
				}
				Snapshot.bCacheable = bSnapshotCacheable;
				return Snapshot;
			}
			catch (const J::exception&)
			{
			}
			return std::nullopt;
		}
		void CheckOwned(const fs::path& Root, const std::string& Owner, const FLimits& L)
		{
			Physical(Root);
			const auto Receipt = Parse(Read(Root / ReceiptName, L), L);
			if (Receipt.value("format", "") != "veroscript-build-output" || Receipt.value("formatVersion", "") != "0.1.1" || Receipt.at("owner") != Owner)
			{
				Fail("output-owner", "build will not replace an unowned output directory", NativePathText(Root));
			}
			std::vector<fs::path> Allowed;
			for (const auto& O : Receipt.at("outputs"))
			{
				const auto Rel = O.at("path").get<std::string>();
				Safe(Rel);
				const auto Path = Absolute(Rel, Root);
				if (O.at("sha256") != Fingerprint(Path, L))
				{
					Fail("output-modified", "previous output was modified outside this build", NativePathText(Path));
				}
				Allowed.push_back(Path);
			}
			const auto Base = TreePath(Root);
			for (const auto& F : fs::recursive_directory_iterator(Base))
			{
				if (L.Content.CheckCancelled)
				{
					L.Content.CheckCancelled();
				}
				Physical(F.path());
				if (F.is_directory() || F.path() == Base / ReceiptName)
				{
					continue;
				}
				if (std::none_of(Allowed.begin(), Allowed.end(), [&](const auto& P)
				{
					return Under(F.path(), P);
				}))
				{
					Fail("output-unowned-file", "output directory contains an unowned file", NativePathText(F.path()));
				}
			}
		}
		void Files(const J& Specs, const fs::path& Staging, const FBuildPlan::FImpl& P,
		    const std::map<std::string, std::map<std::string, FArtifact>>& Produced, std::map<std::string, std::string>& Inputs)
		{
			for (const auto& F : Specs)
			{
				const auto A = Resolve(F.at("from"), P, Produced, Inputs);
				const auto Signature = F.contains("signature") ? Resolve(F.at("signature"), P, Produced, Inputs).Path : A.SignaturePath;
				const auto Destination = Staging / PathUtil::FromUtf8(F.at("to").get<std::string>());
				Copy(PathUtil::FromUtf8(A.Path), Destination, P.Request.Limits);
				bool Resigned = false;
				if (F.contains("protection"))
				{
					const auto Protection = Detail::Protection(F.at("protection"), false);
					if (!P.Services.Protection || A.Type != "file")
					{
						Fail("resource-protection", "protected file mapping requires a protection service and file input");
					}
					auto Bytes = Data(Read(Destination, P.Request.Limits));
					Application::FDiagnostic E;
					if (!Signature.empty())
					{
						auto SignatureLimits = P.Request.Limits;
						SignatureLimits.Content.MaxFileBytes = SignatureLimits.Content.MaxMetadataBytes;
						Require(P.Services.Protection->Verify(Bytes, "resource", Read(PathUtil::FromUtf8(Signature), SignatureLimits), E, P.Request.Limits.Content), E);
					}
					if (!Protection.EncryptionKey.empty())
					{
						if (!Signature.empty() && Protection.SigningKey.empty())
						{
							Fail("derived-signature", "encrypting a signed resource requires an explicit new signature policy", A.Path);
						}
						FArtifactData Decoded;
						Decoded.Bytes = std::move(Bytes);
						// The original signature was checked above; decode existing ciphertext once.
						Decoded.TrustIdentity = P.Services.Protection->GetIdentity();
						std::string Failure;
						if (!DecodeArtifact({A.Path, "resource", {}}, {P.Request.Limits.Content.MaxFileBytes, P.Request.Limits.Content.CheckCancelled}, Decoded, Failure, P.Services.Protection.get()))
						{
							Fail("resource-decode", Failure, A.Path);
						}
						std::vector<std::uint8_t> Cipher;
						Require(P.Services.Protection->Encrypt(Decoded.Bytes, "resource", Protection.EncryptionKey, Protection.EncryptionVersion, Cipher, E, P.Request.Limits.Content), E);
						Bytes = std::move(Cipher);
						fs::remove(Destination);
						Write(Destination, Text(Bytes));
					}
					if (!Protection.SigningKey.empty())
					{
						std::string Signatures;
						Require(P.Services.Protection->Sign(Bytes, "resource", Protection.SigningKey, Protection.SigningVersion, Signatures, E, P.Request.Limits.Content), E);
						Write(PathUtil::FromUtf8(NativePathText(Destination) + ".sig.json"), Signatures);
						Resigned = true;
					}
				}
				if (!Signature.empty() && !Resigned)
				{
					Copy(PathUtil::FromUtf8(Signature), PathUtil::FromUtf8(NativePathText(Destination) + ".sig.json"), P.Request.Limits);
				}
			}
		}
		std::string Version(const FBuildPlan::FImpl& P, const J& T)
		{
			const auto Options = T.value("options", J::object());
			if (Options.contains("version")) return Options.at("version");
			const auto Manifest = PathUtil::FromUtf8(P.Request.ProjectRoot) / "veroscript-project.json";
			if (!fs::exists(Manifest))
			{
				Fail("application-version", "application needs options.version or a project manifest version");
			}
			return Parse(Read(Manifest, P.Request.Limits), P.Request.Limits).at("version");
		}
		J BaseDescriptor(const FBuildPlan::FImpl& P, const J& T, const J& Entry)
		{
			J Required = J::array();
			const auto Environment = P.Services.Compile.ModuleEnvironment;
			if (Environment)
			{
				for (const auto& D : Environment->GetDescription().RequiredDependencies)
				{
					Required.push_back({{"id", D.Id}, {"version", D.Version}, {"abi", D.Abi}, {"buildIdentity", D.BuildIdentity}, {"contentIdentity", D.ContentIdentity}});
				}
			}
			return {{"format", "veroscript-application"}, {"formatVersion", "0.1.1"},
			    {"id", T.value("options", J::object()).value("applicationId", T.at("packageName").get<std::string>())},
			    {"version", Version(P, T)}, {"entry", Entry}, {"platform", P.Platform},
			    {"requirements", {{"coreVersion", FormatVersion(VEROSCRIPT_VERSION)}, {"capabilities", J::array()}}},
			    {"runtime", {{"mode", "external"}}}, {"environment", {{"mode", "external"}, {"requirements", Required}}},
			    {"services", J::object()}, {"resources", J::array()}, {"files", "veroscript-app.files.json"}, {"extensions", J::object()}};
		}
		template<typename FCompile>
		auto Compile(const FArtifact& Entry, const J& T, const FBuildPlan::FImpl& P,
		    const std::map<std::string, std::map<std::string, FArtifact>>& Produced,
		    std::map<std::string, std::string>& Inputs, const std::function<void()>& Check, FCompile Invoke,
		    bool* OutProgramCacheable = nullptr,
		    std::optional<FCompileInputSnapshot>* OutRawSnapshot = nullptr,
		    bool* OutOutsideScan = nullptr)
		{
			auto O = P.Services.Compile;
			if (!O.ReuseSession && P.Services.ReuseSession)
			{
				O.ReuseSession = P.Services.ReuseSession;
			}
			const auto Settings = T.value("compile", J::object());
			std::vector<std::string> Imports;
			std::vector<std::string> Stdlib;
			const auto Defines = Settings.value("defines", std::vector<std::string>{});
			for (const auto& I : O.ImportPaths)
			{
				Imports.emplace_back(I);
			}
			for (const auto& I : O.StdlibSearchPaths)
			{
				Stdlib.emplace_back(I);
			}
			for (const auto& I : Settings.value("importPaths", std::vector<std::string>{}))
			{
				Imports.push_back(I);
			}
			for (const auto& I : Settings.value("stdlibSearchPaths", std::vector<std::string>{}))
			{
				Stdlib.push_back(I);
			}
			O.ImportPaths.clear();
			O.StdlibSearchPaths.clear();
			for (auto& I : Imports)
			{
				I = NativePathText(Absolute(I, PathUtil::FromUtf8(P.Request.ProjectRoot)));
			}
			for (auto& I : Stdlib)
			{
				I = NativePathText(Absolute(I, PathUtil::FromUtf8(P.Request.ProjectRoot)));
			}
			for (const auto& I : Imports)
			{
				O.ImportPaths.emplace_back(I);
			}
			for (const auto& I : Stdlib)
			{
				O.StdlibSearchPaths.emplace_back(I);
			}
			for (const auto& D : Defines)
			{
				O.Defines.emplace_back(D);
			}
			O.bAllowCircularImports = Settings.value("allowCircularImports", O.bAllowCircularImports);
			O.bAllowProjectWideAccess = Settings.value("allowProjectWideAccess", O.bAllowProjectWideAccess);
			FModuleEnvironmentDesc D;
			if (O.ModuleEnvironment)
			{
				D = O.ModuleEnvironment->GetDescription();
			}
			if (D.EntryOwnerId.empty())
			{
				D.EntryOwnerId = "build.project";
				D.Scopes.push_back({D.EntryOwnerId, {}, false});
			}
			const auto AddRoot = [&](const std::string& Root)
			{
				if (std::none_of(D.SourceRoots.begin(), D.SourceRoots.end(), [&](const auto& R)
				{
					return Under(PathUtil::FromUtf8(Root), PathUtil::FromUtf8(R.Path));
				}))
				{
					D.SourceRoots.push_back({Root, D.EntryOwnerId});
				}
			};
			AddRoot(P.Request.ProjectRoot);
			AddRoot(NativePathText(PathUtil::FromUtf8(Entry.Path).parent_path()));
			for (const auto& I : Imports)
			{
				AddRoot(I);
			}
			for (const auto& I : O.StdlibSearchPaths)
			{
				const auto Root = std::string(I);
				if (std::find(D.StdlibSearchPaths.begin(), D.StdlibSearchPaths.end(), Root) == D.StdlibSearchPaths.end())
				{
					const auto Scope = "build.stdlib." + Application::ContentSha256(Root);
					D.Scopes.push_back({Scope, {}, true});
					D.SourceRoots.push_back({Root, Scope});
					D.StdlibSearchPaths.push_back(Root);
				}
			}
			const auto Modules = T.value("modules", J::object());
			for (auto I = Modules.begin(); I != Modules.end(); ++I)
			{
				const auto A = Resolve(I.value(), P, Produced, Inputs);
				FResolvedModule M;
				M.Name = I.key();
				M.Id = "build.module." + Application::ContentSha256(A.Path);
				M.Path = A.Path;
				M.OwnerId = D.EntryOwnerId;
				M.ContentIdentity = A.Identity;
				if (A.Type != "file")
				{
					Fail("module-type", "mapped modules must be source or library files", A.Path);
				}
				D.Modules.push_back(std::move(M));
			}
			if (P.Services.Protection)
			{
				D.ArtifactDecoder = P.Services.Protection;
			}
			D.bStrictSources = true;
			D.bAllowAmbientSearch = false;
			std::string Error;
			O.ModuleEnvironment = FModuleEnvironment::Create(std::move(D), Error);
			if (!O.ModuleEnvironment)
			{
				Fail("compile-environment", Error);
			}
			O.bTrackInputSnapshot = true;
			const auto Previous = O.CompileProcessing.CheckCancelled;
			const auto PreviousAnnotation = O.AnnotationProcessing.CheckCancelled;
			O.CompileProcessing.CheckCancelled = [&]()
			{
				Check();
				if (Previous)
				{
					Previous();
				}
			};
			O.AnnotationProcessing.CheckCancelled = [&]()
			{
				Check();
				if (PreviousAnnotation)
				{
					PreviousAnnotation();
				}
			};
			FAnalysisControlScope Scope([&]()
			{
				Check();
				return false;
			});
			auto C = Invoke(Entry.Path, O);
			if (C.bSuccess)
			{
				if (OutProgramCacheable)
				{
					*OutProgramCacheable = C.InputSnapshot && C.InputSnapshot->HasGenerationPhaseProof() &&
					    (!C.PreparedProgram || C.PreparedProgram->IsCacheable());
				}
				if (OutRawSnapshot)
				{
					*OutRawSnapshot = C.InputSnapshot;
				}
				RecordCompilationInputs(C.InputSnapshot, Inputs, P.Request.Limits, HasStableCompileInputs(P.Services), OutOutsideScan);
			}
			return C;
		}
		void ProtectFile(const fs::path& File, const std::string& Kind, const Application::FProtectionOptions& Options,
		    const FBuildPlan::FImpl& P)
		{
			if (Options.EncryptionKey.empty() && Options.SigningKey.empty()) return;
			if (!P.Services.Protection)
			{
				Fail("protection-service", "artifact protection service is unavailable");
			}
			Application::FDiagnostic E;
			if (!Options.EncryptionKey.empty())
			{
				if (Kind != "library")
				{
					Fail("encryption-kind", "only libraries can use standalone artifact encryption");
				}
				std::vector<std::uint8_t> Protected;
				Require(P.Services.Protection->Encrypt(Data(Read(File, P.Request.Limits)), Kind, Options.EncryptionKey, Options.EncryptionVersion, Protected, E, P.Request.Limits.Content), E);
				fs::remove(File);
				Write(File, Text(Protected));
			}
			if (!Options.SigningKey.empty())
			{
				if (Options.SignatureScope != "artifact")
				{
					Fail("signature-scope", "standalone artifact requires artifact signature scope");
				}
				std::string Signature;
				Require(P.Services.Protection->Sign(Data(Read(File, P.Request.Limits)), Kind, Options.SigningKey, Options.SigningVersion, Signature, E, P.Request.Limits.Content), E);
				Write(PathUtil::FromUtf8(NativePathText(File) + ".sig.json"), Signature);
			}
		}

		std::vector<std::uint8_t> WriteModulePackage(const FBytecodeModule& Module, const FPackageBuildOptions& Options,
		    const std::string& Target, const fs::path& Stage, const FBuildPlan::FImpl& P,
		    std::map<std::string, std::string>& Inputs, std::map<std::string, std::string>& WriterInputs,
		    const std::function<void()>& Check)
		{
			const auto& Writer = P.Services.WriteModulePackage;
			if (!Writer)
			{
				GDefaultModulePackageWrites.fetch_add(1, std::memory_order_relaxed);
				std::vector<std::uint8_t> Image;
				std::string Error;
				if (!BuildPackage(Module, Options, Image, Error))
				{
					Fail("package", Error);
				}
				return Image;
			}
			GCustomModulePackageWrites.fetch_add(1, std::memory_order_relaxed);
			const auto Output = PathUtil::MakeTemporarySiblingPath(Stage / "module-image");
			const auto OutputPath = NativePathText(Output);
			const std::function<void(const std::string&)> Track = [&](const std::string& Input)
			{
				Check();
				const auto Path = PathUtil::FromUtf8(Input).lexically_normal();
				if (!Path.is_absolute() || Under(Path, Stage))
				{
					Fail("module-package-input", "writer inputs must be absolute paths outside staging", Input);
				}
				const auto Hash = Fingerprint(Path, P.Request.Limits);
				RecordInput(Path, Hash, Inputs, P.Request.Limits);
				RecordInput(Path, Hash, WriterInputs, P.Request.Limits);
			};
			FDiagnostic Diagnostic;
			try
			{
				Check();
				const bool Written = Writer({Module, Options, Target, OutputPath, P.Request.Limits, Check, Track}, Diagnostic);
				Check();
				if (!Written)
				{
					Fail(Diagnostic.Code.empty() ? "module-package-writer" : Diagnostic.Code,
					    Diagnostic.Message.empty() ? "host module package writer failed" : Diagnostic.Message, Diagnostic.Path);
				}
			}
			catch (const FFailure&)
			{
				throw;
			}
			catch (const std::exception& Error)
			{
				Fail("module-package-writer", Error.what(), OutputPath);
			}
			catch (...)
			{
				Fail("module-package-writer", "host module package writer threw an exception", OutputPath);
			}
			Physical(Output);
			GCustomWriterPackagePreValidations.fetch_add(1, std::memory_order_relaxed);
			FArtifactData Image;
			FPackageData Decoded;
			std::string Error;
			if (!ReadArtifactFile({OutputPath, {}, {}}, {P.Request.Limits.Content.MaxFileBytes, Check}, Image, Error) ||
			    !ReadPackage(FByteView(Image.Bytes), Decoded, Error))
			{
				Fail("module-package-image", Error, OutputPath);
			}
			if (Decoded.Kind != Options.Kind || Decoded.PackageName != Options.PackageName ||
			    Decoded.PackageVersion != Options.PackageVersion)
			{
				Fail("module-package-identity", "written image differs from the planned package identity", OutputPath);
			}
			fs::remove(Output);
			return std::move(Image.Bytes);
		}

		bool HasVerifiableProgramCompileInputs(const FServices& Services)
		{
			const auto& O = Services.Compile;
			if (O.AnnotationProcessing.Registry ||
			    O.CompileProcessing.PrepareSource || O.CompileProcessing.ReadDependency || O.AnnotationProcessing.ReadDependency ||
			    !O.CompileProcessing.InitialDependencies.empty() ||
			    !O.SourceOverlays.empty() || !O.CompileProcessing.bCacheable ||
			    !HasAllCacheableProcessors(O.CompileProcessing.Registry) ||
			    (Services.Identity.empty() && (O.Bindings || O.Natives || !O.CompileProcessing.AnnotationDefinitions.empty())))
			{
				return false;
			}
			if (Services.WriteModulePackage && (!Services.bModulePackageWriterDeterministic || Services.Identity.empty()))
			{
				return false;
			}
			if (!O.ModuleEnvironment) return true;
			const auto& E = O.ModuleEnvironment->GetDescription();
			return (!E.Bindings || !Services.Identity.empty()) &&
			    !E.ArtifactReader && !E.ArtifactDecoder &&
			    !E.CompileProcessing.PrepareSource && !E.CompileProcessing.ReadDependency &&
			    E.CompileProcessing.InitialDependencies.empty() && E.CompileProcessing.bCacheable &&
			    HasAllCacheableProcessors(E.CompileProcessing.Registry);
		}

		J ComputeProgramCompileTarget(const J& T)
		{
			J Stripped = T;
			Stripped.erase("files");
			Stripped.erase("protection");
			return Stripped;
		}

		std::string ComputeProgramCompileKey(const J& T, const FBuildPlan::FImpl& P,
		    const std::map<std::string, std::map<std::string, FArtifact>>& Produced)
		{
			const auto Stripped = ComputeProgramCompileTarget(T);
			J Upstream = J::array();
			for (const auto& D : References(Stripped))
			{
				for (const auto& O : Produced.at(D))
				{
					Upstream.push_back({D, O.first, O.second.Identity});
				}
			}
			return Application::ContentSha256(J{{"compileEnv", P.CompileEnvironmentKey},
			    {"target", Stripped}, {"upstream", Upstream}}
			        .dump());
		}

		bool TryReuseProgramEntry(const J& T, const J& Previous, const fs::path& FinalRoot,
		    const std::string& ProgramCompileKey, const FPackageBuildOptions& Options,
		    const FBuildPlan::FImpl& P, std::map<std::string, std::string>& Inputs,
		    std::map<std::string, std::string>& WriterInputs,
		    const std::function<void()>& Check, std::vector<std::uint8_t>& Image,
		    std::string& ProgramEntrySha, std::optional<FCompileInputSnapshot>& Snapshot)
		{
			if (!HasVerifiableProgramCompileInputs(P.Services) || Previous.is_null() ||
			    !Previous.value("programInputsVerifiable", false) ||
			    !Previous.value("programCacheable", false) ||
			    Previous.value("programCompileKey", "") != ProgramCompileKey ||
			    !Previous.contains("compileInputs") || !Previous.contains("programEntrySha256") ||
			    !Previous.at("programEntrySha256").is_string())
			{
				return false;
			}
			if (Previous.contains("writerInputs"))
			{
				if (!Previous.at("writerInputs").is_object())
				{
					return false;
				}
				for (auto I = Previous.at("writerInputs").begin(); I != Previous.at("writerInputs").end(); ++I)
				{
					Check();
					const auto Path = PathUtil::FromUtf8(I.key());
					if (!I.value().is_string() || !fs::exists(Path) ||
					    Fingerprint(Path, P.Request.Limits) != I.value().get<std::string>())
					{
						return false;
					}
				}
			}
			auto Candidate = ReadSnapshot(Previous.at("compileInputs"), Previous.at("inputs"), P.Request.Limits, Check, true);
			if (!Candidate || !Candidate->bComplete || !Candidate->bIncludesGenerationPhases ||
			    Candidate->ProofVersion != CompileInputProofVersion)
			{
				return false;
			}
			// Verify every physical file read during compilation still matches its canonical size and digest on disk.
			// Only files explicitly proven as pure runtime resource references (not read as Resource/ProcessorDependency/
			// ScriptSource/etc.) may change without recompiling program/entry.bin; compile dependencies always take priority.
			for (const auto& File : Candidate->Files)
			{
				Check();
				const auto Path = PathUtil::FromUtf8(File.PhysicalPath);
				if (IsPureRuntimeResourcePurposeMask(File.PurposeMask))
				{
					std::error_code StatusError;
					if (!fs::is_regular_file(Path, StatusError) || StatusError)
					{
						return false;
					}
					continue;
				}
				std::error_code SizeError;
				const auto CurrentSize = fs::file_size(Path, SizeError);
				if (SizeError || CurrentSize != File.Size || Fingerprint(Path, P.Request.Limits) != File.Sha256)
				{
					return false;
				}
			}
			if (!ResolutionsCurrent(*Candidate, Check))
			{
				return false;
			}
			const auto ExpectedSha = Previous.at("programEntrySha256").get<std::string>();
			const auto PreviousArchive = FinalRoot / PathUtil::FromUtf8(T.at("output").get<std::string>());
			if (!fs::is_regular_file(PreviousArchive))
			{
				return false;
			}
			Application::FDiagnostic OpenError;
			const auto PrevApp = Application::FApplication::Open(NativePathText(PreviousArchive),
			    ApplicationServices(P), OpenError, P.Request.Limits.Content);
			if (!PrevApp || PrevApp->IsSourceEntry())
			{
				return false;
			}
			FArtifactData EntryData;
			if (!PrevApp->Read("program/entry.bin", EntryData, OpenError,
			        {P.Request.Limits.Content.MaxFileBytes, Check}, "application-image"))
			{
				return false;
			}
			if (Application::ContentSha256(EntryData.Bytes) != ExpectedSha)
			{
				return false;
			}
			FPackageData Decoded;
			std::string DecodeError;
			if (!ReadPackage(FByteView(EntryData.Bytes), Decoded, DecodeError) ||
			    Decoded.Kind != Options.Kind || Decoded.PackageName != Options.PackageName ||
			    Decoded.PackageVersion != Options.PackageVersion)
			{
				return false;
			}
			for (auto& File : Candidate->Files)
			{
				const auto Path = PathUtil::FromUtf8(File.PhysicalPath);
				if (IsPureRuntimeResourcePurposeMask(File.PurposeMask))
				{
					std::error_code SizeError;
					const auto CurrentSize = fs::file_size(Path, SizeError);
					if (SizeError || CurrentSize > P.Request.Limits.Content.MaxFileBytes)
					{
						return false;
					}
					File.Size = CurrentSize;
					File.Sha256 = Fingerprint(Path, P.Request.Limits);
				}
				RecordInput(Path, File.Sha256, Inputs, P.Request.Limits);
			}
			if (Previous.contains("writerInputs"))
			{
				for (auto I = Previous.at("writerInputs").begin(); I != Previous.at("writerInputs").end(); ++I)
				{
					RecordInput(PathUtil::FromUtf8(I.key()), I.value().get<std::string>(), Inputs, P.Request.Limits);
					RecordInput(PathUtil::FromUtf8(I.key()), I.value().get<std::string>(), WriterInputs, P.Request.Limits);
				}
			}
			Image = std::move(EntryData.Bytes);
			ProgramEntrySha = ExpectedSha;
			Snapshot = std::move(Candidate);
			GProgramEntryReuses.fetch_add(1, std::memory_order_relaxed);
			return true;
		}

		void CompileTarget(const std::string& Target, const std::string& K, const J& T, const fs::path& Stage,
		    const FBuildPlan::FImpl& P, const std::map<std::string, std::map<std::string, FArtifact>>& Produced,
		    std::map<std::string, std::string>& Inputs, std::map<std::string, std::string>& WriterInputs,
		    FTargetResult& Result, bool& Cacheable,
		    const J& Previous, const fs::path& FinalRoot, const std::string& ProgramCompileKey,
		    bool& ProgramInputsVerifiable, const std::function<void()>& Check,
		    std::optional<FCompileInputSnapshot>* OutRawSnapshot = nullptr,
		    bool* OutOutsideScan = nullptr)
		{
			const auto Entry = Resolve(T.at("entry"), P, Produced, Inputs);
			if (Entry.Type != "file")
			{
				Fail("entry-type", "compile entry must be a source file", Entry.Path);
			}
			const auto Output = Stage / PathUtil::FromUtf8(T.at("output").get<std::string>());
			const auto Protection = Detail::Protection(T.value("protection", J::object()), K == "application");
			Application::FDiagnostic E;
			if (K == "application" && T.value("mode", "compiled") == "source")
			{
				if (!P.Services.Compile.SourceOverlays.empty())
				{
					Fail("source-overlays", "source applications require materialized source inputs; use a generated source tree for editor overlays");
				}
				const auto Content = Stage / ".content";
				fs::create_directory(Content);
				Files(T.value("files", J::array()), Content, P, Produced, Inputs);
				std::string EntryName;
				for (const auto& F : T.value("files", J::array()))
				{
					const auto A = Resolve(F.at("from"), P, Produced, Inputs);
					if (A.Type == "file" && PathUtil::Equal(A.Path, Entry.Path))
					{
						EntryName = F.at("to");
					}
					else if (A.Type == "directory" && Under(PathUtil::FromUtf8(Entry.Path), PathUtil::FromUtf8(A.Path)))
					{
						const auto Relative = RelativeBuildPath(PathUtil::FromUtf8(Entry.Path), PathUtil::FromUtf8(A.Path));
						EntryName = F.at("to").get_ref<const std::string&>() + "/" + Relative;
					}
				}
				if (EntryName.empty())
				{
					if (T.at("entry").is_object() && T.at("entry").contains("path") && Produced.at(T.at("entry").at("target")).at(T.at("entry").at("output")).Kind == "source-tree")
					{
						auto Ref = T.at("entry");
						Ref.erase("path");
						const auto TreeInput = Resolve(Ref, P, Produced, Inputs);
						Copy(PathUtil::FromUtf8(TreeInput.Path), Content / "program", P.Request.Limits);
						EntryName = "program/" + T.at("entry").at("path").get<std::string>();
					}
					else
					{
						EntryName = "program/" + NativePathText(PathUtil::FromUtf8(Entry.Path).filename());
						Copy(PathUtil::FromUtf8(Entry.Path), Content / PathUtil::FromUtf8(EntryName), P.Request.Limits);
					}
				}
				auto D = BaseDescriptor(P, T, {{"kind", "source"}, {"path", EntryName}});
				const auto Settings = T.value("compile", J::object());
				J Defines = J::array(), Macros = J::array(), ImplicitImports = J::array();
				for (const auto& V : P.Services.Compile.Defines)
				{
					Defines.push_back(std::string(V));
				}
				for (const auto& V : Settings.value("defines", J::array()))
				{
					Defines.push_back(V);
				}
				for (const auto& M : P.Services.Compile.PredefinedMacros)
				{
					Macros.push_back({{"name", M.Name}, {"parameters", M.Parameters}, {"variadic", M.bVariadic}, {"body", M.Body}, {"sourceName", M.SourceName}});
				}
				for (const auto& I : P.Services.Compile.ImplicitImportPaths)
				{
					const auto A = Resolve(std::string(I), P, Produced, Inputs);
					if (A.Type != "file")
					{
						Fail("source-implicit-import", "implicit imports must resolve to a source or library file", A.Path);
					}
					const auto Name = "program/implicit/" + Application::ContentSha256(A.Path).substr(0, 16) + "/" + NativePathText(PathUtil::FromUtf8(A.Path).filename());
					Copy(PathUtil::FromUtf8(A.Path), Content / PathUtil::FromUtf8(Name), P.Request.Limits);
					ImplicitImports.push_back(Name);
					if (!A.SignaturePath.empty())
					{
						Copy(PathUtil::FromUtf8(A.SignaturePath), Content / PathUtil::FromUtf8(Name + ".sig.json"), P.Request.Limits);
					}
				}
				D["compile"] = {{"defines", Defines}, {"predefinedMacros", Macros}, {"implicitImports", ImplicitImports},
				    {"allowCircularImports", Settings.value("allowCircularImports", P.Services.Compile.bAllowCircularImports)},
				    {"allowProjectWideAccess", Settings.value("allowProjectWideAccess", P.Services.Compile.bAllowProjectWideAccess)}};
				J Mappings = J::object();
				const auto Modules = T.value("modules", J::object());
				for (auto M = Modules.begin(); M != Modules.end(); ++M)
				{
					const auto A = Resolve(M.value(), P, Produced, Inputs);
					const auto Name = "modules/" + Application::ContentSha256(M.key()).substr(0, 16) + "/" + NativePathText(PathUtil::FromUtf8(A.Path).filename());
					Copy(PathUtil::FromUtf8(A.Path), Content / PathUtil::FromUtf8(Name), P.Request.Limits);
					Mappings[M.key()] = Name;
					if (!A.SignaturePath.empty())
					{
						Copy(PathUtil::FromUtf8(A.SignaturePath), Content / PathUtil::FromUtf8(Name + ".sig.json"), P.Request.Limits);
					}
				}
				D["modules"] = Mappings;
				if (fs::exists(Content / "resources"))
				{
					D["resources"].push_back({{"id", "application.resources"}, {"path", "resources"}});
				}
				std::vector<Application::FContentFile> Sealed;
				Require(Application::AssembleApplication(D.dump(), Tree(Content, P.Request.Limits), Sealed, E, P.Request.Limits.Content, Protection.SignatureScope == "content" ? Protection : Application::FProtectionOptions{}, P.Services.Protection.get()), E);
				// Validate the shipped, isolated source view, never the development tree.
				std::vector<std::uint8_t> Container;
				GArchiveAssemblies.fetch_add(1, std::memory_order_relaxed);
				Require(Application::WriteArchive(Sealed, Container, E, P.Request.Limits.Content), E);
				auto Services = ApplicationServices(P);
				Services.AnalysisOnly = true;
				GApplicationMemoryOpens.fetch_add(1, std::memory_order_relaxed);
				auto App = Application::FApplication::Open(std::move(Container), Services, E, P.Request.Limits.Content);
				Require(bool(App), E);
				Application::FPreparedApplication Prepared;
				GApplicationMemoryPrepares.fetch_add(1, std::memory_order_relaxed);
				Require(App->Prepare(Prepared, E), E);
				auto Options = P.Services.Compile;
				Options.Defines.clear();
				Options.PredefinedMacros.clear();
				Options.ImplicitImportPaths.clear();
				Options.SourceOverlays.clear();
				const auto Previous = Options.CompileProcessing.CheckCancelled;
				Options.CompileProcessing.CheckCancelled = [&]()
				{
					Check();
					if (Previous)
					{
						Previous();
					}
				};
				Options.AnnotationProcessing.CheckCancelled = Options.CompileProcessing.CheckCancelled;
				FAnalysisControlScope Scope([&]()
				{
					Check();
					return false;
				});
				auto Validated = Prepared.CompileSource(Options);
				if (!Validated.bSuccess)
				{
					Fail("source-compile", Validated.Error.Message, Validated.Error.Location.FileLabel);
				}
				Cacheable = Cacheable && (!Validated.PreparedProgram || Validated.PreparedProgram->IsCacheable());
				if (!Validated.CompileExtensionDependencies.empty())
				{
					Cacheable = false;
				}
				const auto ArchiveBytes = App->GetContainerBytes();
				if (ArchiveBytes.Data && ArchiveBytes.Size > 0)
				{
					Write(Output, std::string_view(reinterpret_cast<const char*>(ArchiveBytes.Data), ArchiveBytes.Size));
				}
				else
				{
					GArchiveAssemblies.fetch_add(1, std::memory_order_relaxed);
					Require(Application::WriteArchive(Sealed, NativePathText(Output), E, P.Request.Limits.Content), E);
				}
				if (Protection.SignatureScope == "artifact")
				{
					ProtectFile(Output, "application", Protection, P);
				}
				RemoveOwnedTree(Content, Stage);
				return;
			}
			FPackageBuildOptions Options;
			Options.Kind = K == "library" ? EPackageKind::Library : EPackageKind::Application;
			Options.PackageName = T.at("packageName");
			const auto Version = T.value("packageVersion", "0");
			std::from_chars(Version.data(), Version.data() + Version.size(), Options.PackageVersion);
			Options.bStripDebugInfo = T.value("compile", J::object()).value("stripDebugInfo", false);

			std::vector<std::uint8_t> Image;
			if (K == "application" &&
			    TryReuseProgramEntry(T, Previous, FinalRoot, ProgramCompileKey, Options, P, Inputs, WriterInputs, Check,
			        Image, Result.ProgramEntrySha256, Result.InputSnapshot))
			{
				Result.ReusedProgramEntry = true;
				Result.ProgramEmitCount = 0;
				if (!Previous.is_null() && Previous.contains("declarationDiscovery") && Previous.at("declarationDiscovery").is_object())
				{
					Result.ReflectionProjectionDigest = Previous.at("declarationDiscovery").value("formalReflectionDigest", "");
				}
				ProgramInputsVerifiable = true;
				Cacheable = Cacheable && Result.InputSnapshot && Result.InputSnapshot->bCacheable;
			}
			else
			{
				bool bCoreProgramCacheable = false;
				auto Compiled = Compile(Entry, T, P, Produced, Inputs, Check, VeroScriptCompile::CompileFile,
				    &bCoreProgramCacheable, OutRawSnapshot, OutOutsideScan);
				if (!Compiled.bSuccess)
				{
					Check();
					Fail("compile", Compiled.Error.Message,
					    Compiled.Error.Location.FileLabel.empty() ? Entry.Path : Compiled.Error.Location.FileLabel);
				}
				if (Compiled.PreparedProgram)
				{
					bool bLocSensitive = false, bObsComments = false, bObsSyntax = false;
					std::vector<std::string> DummyReasons;
					CollectDiscoveryServiceReasons(P.Services, DummyReasons, bLocSensitive, bObsComments, bObsSyntax);
					Result.ReflectionProjectionDigest = ComputeCanonicalReflectionProjectionDigest(*Compiled.PreparedProgram, bLocSensitive);
				}
				Result.InputSnapshot = std::move(Compiled.InputSnapshot);
				Result.ReuseStatistics = Compiled.ReuseStatistics;
				Cacheable = Cacheable && Result.InputSnapshot && Result.InputSnapshot->HasGenerationPhaseProof() &&
				    (!Compiled.PreparedProgram || Compiled.PreparedProgram->IsCacheable()) &&
				    Compiled.CompileExtensionDependencies.empty();
				ProgramInputsVerifiable = K == "application" && HasVerifiableProgramCompileInputs(P.Services) &&
				    bCoreProgramCacheable && Compiled.CompileExtensionDependencies.empty();
				Image = WriteModulePackage(*Compiled.Module, Options, Target, Stage, P, Inputs, WriterInputs, Check);
				Result.ReusedProgramEntry = false;
				Result.ProgramEmitCount = 1;
				Result.ProgramEntrySha256 = Application::ContentSha256(Image);
			}
			if (K == "library")
			{
				Write(Output, Text(Image));
				ProtectFile(Output, "library", Protection, P);
				return;
			}
			const auto Content = Stage / ".content";
			fs::create_directory(Content);
			Files(T.value("files", J::array()), Content, P, Produced, Inputs);
			auto Payload = Tree(Content, P.Request.Limits);
			Payload.push_back({"program/entry.bin", std::move(Image), false});
			auto D = BaseDescriptor(P, T, {{"kind", "compiled-image"}, {"path", "program/entry.bin"}, {"packageName", Options.PackageName}, {"packageVersion", std::to_string(Options.PackageVersion)}});
			if (fs::exists(Content / "resources"))
			{
				D["resources"].push_back({{"id", "application.resources"}, {"path", "resources"}});
			}
			std::vector<Application::FContentFile> Sealed;
			auto ContentProtection = Protection;
			if (ContentProtection.SignatureScope != "content")
			{
				ContentProtection.SigningKey.clear();
			}
			Require(Application::AssembleApplication(D.dump(), Payload, Sealed, E, P.Request.Limits.Content, ContentProtection, P.Services.Protection.get()), E);
			if (P.Services.WriteModulePackage && Protection.SignatureScope != "artifact")
			{
				// Single-pass archive assembly: write exact bytes to staging, then validate
				// the same bytes in memory without re-reading the outer archive from disk.
				std::vector<std::uint8_t> ArchiveBytes;
				GArchiveAssemblies.fetch_add(1, std::memory_order_relaxed);
				Require(Application::WriteArchive(Sealed, ArchiveBytes, E, P.Request.Limits.Content), E);
				Write(Output, std::string_view(reinterpret_cast<const char*>(ArchiveBytes.data()), ArchiveBytes.size()));
				GApplicationMemoryOpens.fetch_add(1, std::memory_order_relaxed);
				const auto App = Application::FApplication::Open(std::move(ArchiveBytes), ApplicationServices(P),
				    E, P.Request.Limits.Content);
				Require(bool(App), E);
				Application::FPreparedApplication Prepared;
				GApplicationMemoryPrepares.fetch_add(1, std::memory_order_relaxed);
				Require(App->Prepare(Prepared, E), E);
			}
			else
			{
				GArchiveAssemblies.fetch_add(1, std::memory_order_relaxed);
				Require(Application::WriteArchive(Sealed, NativePathText(Output), E, P.Request.Limits.Content), E);
				if (Protection.SignatureScope == "artifact")
				{
					auto Signature = Protection;
					Signature.EncryptionKey.clear();
					ProtectFile(Output, "application", Signature, P);
				}
				if (P.Services.WriteModulePackage)
				{
					// Artifact-scoped signatures and on-disk transforms must validate the final file.
					GApplicationFileOpens.fetch_add(1, std::memory_order_relaxed);
					const auto App = Application::FApplication::Open(NativePathText(Output), ApplicationServices(P),
					    E, P.Request.Limits.Content);
					Require(bool(App), E);
					Application::FPreparedApplication Prepared;
					GApplicationFilePrepares.fetch_add(1, std::memory_order_relaxed);
					Require(App->Prepare(Prepared, E), E);
				}
			}
			RemoveOwnedTree(Content, Stage);
		}
		void Bundle(const J& T, const fs::path& Stage, const FBuildPlan::FImpl& P,
		    const std::map<std::string, std::map<std::string, FArtifact>>& Produced,
		    std::map<std::string, std::string>& Inputs)
		{
			const auto Source = Resolve(T.at("application"), P, Produced, Inputs);
			Application::FDiagnostic E;
			auto Services = ApplicationServices(P);
			const auto App = Application::FApplication::Open(Source.Path, Services, E, P.Request.Limits.Content);
			Require(bool(App), E);
			std::vector<Application::FContentFile> Content;
			Require(App->Export(Content, E), E);
			const bool SignedInput = !Source.SignaturePath.empty() || std::any_of(Content.begin(), Content.end(), [](const auto& F)
			{
				return F.Path == "veroscript-app.files.json.sig.json";
			});
			if (SignedInput && Detail::Protection(T.value("protection", J::object()), true).SigningKey.empty())
			{
				Fail("derived-signature", "reassembling a signed application requires an explicit new signature policy");
			}
			auto Descriptor = Parse(App->GetDescriptorJson(), P.Request.Limits);
			Descriptor["platform"] = P.Platform;
			Content.erase(std::remove_if(Content.begin(), Content.end(), [](const auto& F)
			{
				return F.Path == "veroscript-app.json" || F.Path == "veroscript-app.files.json" || F.Path == "veroscript-app.files.json.sig.json" || F.Path == ".vero-lease";
			}),
			    Content.end());
			const auto FoldLower = [](std::string Value)
			{
				std::transform(Value.begin(), Value.end(), Value.begin(), [](unsigned char C)
				{
					return static_cast<char>(std::tolower(C));
				});
				return Value;
			};
			for (const auto* Field : {"runtime", "environment"})
			{
				if (!T.contains(Field))
				{
					continue;
				}
				const auto& C = T.at(Field);
				const auto Old = Descriptor.at(Field).value("path", "");
				if (!Old.empty())
				{
					const auto OldPrefix = FoldLower(Old + "/");
					Content.erase(std::remove_if(Content.begin(), Content.end(), [&](const auto& F)
					{
						return FoldLower(F.Path).rfind(OldPrefix, 0) == 0;
					}),
					    Content.end());
				}
				if (std::string_view(Field) == "environment" && Descriptor.at(Field).value("provision", "") == "locked")
				{
					Content.erase(std::remove_if(Content.begin(), Content.end(), [&](const auto& F)
					{
						return FoldLower(F.Path).rfind("dependencies/", 0) == 0;
					}),
					    Content.end());
				}
				if (C.at("mode") == "external")
				{
					if (std::string_view(Field) == "environment" && C.value("provision", "") == "locked")
					{
						if (P.Platform == "portable" || !P.Platform.is_object())
						{
							Fail("component-target", "locked external provisioning requires an explicit target platform", Field);
						}
						if (!P.Services.ValidateLockedDependencies)
						{
							Fail("locked-provisioning-service", "locked dependency validation service is unavailable", Field);
						}
						for (const auto& Existing : Content)
						{
							const auto Lower = FoldLower(Existing.Path);
							if (Lower == "dependencies" || Lower.rfind("dependencies/", 0) == 0)
							{
								Fail("reserved-content", "application content conflicts with reserved dependencies/ prefix", Existing.Path);
							}
						}
						const auto ReleaseRootPath = C.contains("path")
						    ? PathUtil::FromUtf8(Resolve(C.at("path"), P, Produced, Inputs).Path)
						    : PathUtil::FromUtf8(P.Request.ProjectRoot);
						Physical(ReleaseRootPath);
						if (!fs::is_directory(ReleaseRootPath))
						{
							Fail("locked-project", "locked dependency project root is not a directory", NativePathText(ReleaseRootPath));
						}
						const auto ManifestFile = ReleaseRootPath / "veroscript-project.json";
						const auto LockFile = ReleaseRootPath / "veroscript.lock";
						Physical(ManifestFile);
						Physical(LockFile);
						if (!fs::is_regular_file(ManifestFile) || !fs::is_regular_file(LockFile))
						{
							Fail("locked-project", "locked provisioning requires veroscript-project.json and veroscript.lock");
						}
						Snapshot(ManifestFile, Inputs, P.Request.Limits);
						Snapshot(LockFile, Inputs, P.Request.Limits);
						FLockedDependencyValidation Validation;
						FDiagnostic ValidationError;
						const bool SourceEntry = Descriptor.at("entry").at("kind") == "source";
						if (!P.Services.ValidateLockedDependencies(NativePathText(ReleaseRootPath), P.Platform.dump(), SourceEntry, Validation, ValidationError))
						{
							Fail(ValidationError.Code.empty() ? "locked-provisioning" : ValidationError.Code,
							    ValidationError.Message.empty() ? "locked dependency validation failed" : ValidationError.Message,
							    ValidationError.Path);
						}
						Content.push_back({"dependencies/veroscript-project.json", Data(Read(ManifestFile, P.Request.Limits)), false});
						Content.push_back({"dependencies/veroscript.lock", Data(Read(LockFile, P.Request.Limits)), false});
						for (const auto& Vendor : Validation.VendorFiles)
						{
							Safe(Vendor.RelativePath);
							const auto VendorPath = ReleaseRootPath / PathUtil::FromUtf8(Vendor.RelativePath);
							Physical(VendorPath);
							if (!fs::is_regular_file(VendorPath) || !Under(VendorPath, ReleaseRootPath))
							{
								Fail("locked-vendor", "locked vendor archive must be a physical file within the release root", Vendor.RelativePath);
							}
							const auto VendorBytes = Data(Read(VendorPath, P.Request.Limits));
							if (Application::ContentSha256(VendorBytes) != Vendor.Sha256)
							{
								Fail("locked-vendor-digest", "locked vendor archive digest differs from veroscript.lock", Vendor.RelativePath);
							}
							Snapshot(VendorPath, Inputs, P.Request.Limits);
							Content.push_back({"dependencies/" + Vendor.RelativePath, VendorBytes, false});
							const auto SidecarPath = PathUtil::FromUtf8(NativePathText(VendorPath) + ".sig.json");
							if (fs::exists(SidecarPath))
							{
								Physical(SidecarPath);
								if (!fs::is_regular_file(SidecarPath) || !Under(SidecarPath, ReleaseRootPath))
								{
									Fail("locked-vendor-signature", "locked vendor signature sidecar must be a physical file within the release root", Vendor.RelativePath + ".sig.json");
								}
								Snapshot(SidecarPath, Inputs, P.Request.Limits);
								Content.push_back({"dependencies/" + Vendor.RelativePath + ".sig.json", Data(Read(SidecarPath, P.Request.Limits)), false});
							}
						}
						Descriptor[Field] = {{"mode", "external"}, {"provision", "locked"}, {"requirements", C.value("requirements", Descriptor.at(Field).value("requirements", J::array()))}};
						continue;
					}
					Descriptor[Field] = {{"mode", "external"}, {"requirements", C.value("requirements", Descriptor.at(Field).value("requirements", J::array()))}};
					continue;
				}
				const char* Key = C.contains("artifact") ? "artifact" : C.contains("component") ? "component"
				                                                                                : "path";
				if (!C.contains(Key))
				{
					Fail("component-source", "bundled component needs an explicit source", Field);
				}
				const auto Component = Resolve(C.at(Key), P, Produced, Inputs);
				if (Component.Type != "directory")
				{
					Fail("component-type", "bundled component must be a directory", Field);
				}
				const bool Runtime = std::string_view(Field) == "runtime";
				const auto ManifestPath = PathUtil::FromUtf8(Component.Path) / (Runtime ? "veroscript-runtime.json" : "veroscript-deployment.json");
				const auto M = Parse(Read(ManifestPath, P.Request.Limits), P.Request.Limits);
				if (M.value("formatVersion", "") != (Runtime ? "0.1.1" : Packages::DeploymentFormatVersion) ||
				    M.value("format", "") != (Runtime ? "veroscript-runtime" : "veroscript-deployment"))
				{
					Fail("component-format", "unsupported bundled component descriptor", NativePathText(ManifestPath));
				}
				if (P.Platform == "portable" || M.at("target") != P.Platform)
				{
					Fail("component-target", "bundled component does not match the build target", Field);
				}
				if (Field == std::string("environment") && Descriptor.at("entry").at("kind") == "source")
				{
					const auto U = M.value("usage", std::vector<std::string>{"runtime"});
					if (std::find(U.begin(), U.end(), "compile") == U.end())
					{
						Fail("source-environment", "source applications require a runtime and compile deployment");
					}
				}
				if (Field == std::string("runtime"))
				{
					Safe(M.at("executable").get<std::string>());
					if (M.value("applicationProtocol", "") != "0.1.1" || !fs::is_regular_file(PathUtil::FromUtf8(Component.Path) / PathUtil::FromUtf8(M.at("executable").get<std::string>())))
					{
						Fail("runtime-protocol", "runtime component has no compatible application entry");
					}
				}
				if (Field == std::string("runtime"))
				{
					if (!M.at("files").is_array() || M.at("files").size() > P.Request.Limits.Content.MaxFiles)
					{
						Fail("runtime-inventory", "invalid Runtime component inventory");
					}
					std::set<std::string> Names;
					bool EntryPresent = false;
					for (const auto& Record : M.at("files"))
					{
						Keys(Record, {"path", "bytes", "sha256", "mode"}, "runtime.file");
						const auto Rel = Record.at("path").get<std::string>();
						Safe(Rel);
						if (Rel == "veroscript-runtime.json" || !Names.insert(Rel).second)
						{
							Fail("runtime-inventory", "duplicate or reserved Runtime file", Rel);
						}
						const auto Bytes = Data(Read(PathUtil::FromUtf8(Component.Path) / PathUtil::FromUtf8(Rel), P.Request.Limits));
						if (Record.at("bytes") != std::to_string(Bytes.size()) || Record.at("sha256") != Application::ContentSha256(Bytes) ||
						    (Record.at("mode") != "0755" && Record.at("mode") != "0644"))
						{
							Fail("runtime-integrity", "Runtime component file differs from its inventory", Rel);
						}
						const bool Entry = M.at("executable") == Rel;
						EntryPresent = EntryPresent || Entry;
						Content.push_back({std::string(Field) + "/" + Rel, Bytes, Entry || Record.at("mode") == "0755"});
					}
					if (!EntryPresent)
					{
						Fail("runtime-inventory", "Runtime executable is absent from its inventory");
					}
					Content.push_back({"runtime/veroscript-runtime.json", Data(M.dump()), false});
				}
				else
				{
					for (auto F : Tree(PathUtil::FromUtf8(Component.Path), P.Request.Limits))
					{
						F.Path = std::string(Field) + "/" + F.Path;
						Content.push_back(std::move(F));
					}
				}
				Descriptor[Field] = {{"mode", "bundled"}, {"path", Field}, {"requirements", Descriptor.at(Field).value("requirements", J::array())}};
			}
			if (Descriptor.at("runtime").at("mode") == "bundled" && Descriptor.at("environment").value("provision", "") == "locked")
			{
				const auto RuntimePrefix = Descriptor.at("runtime").at("path").get<std::string>() + "/";
				const auto ManifestIt = std::find_if(Content.begin(), Content.end(), [&](const auto& F)
				{
					return F.Path == RuntimePrefix + "veroscript-runtime.json";
				});
				if (ManifestIt == Content.end())
				{
					Fail("runtime-capability", "bundled Runtime manifest is missing");
				}
				const auto RuntimeManifest = Parse(Text(ManifestIt->Bytes), P.Request.Limits);
				const auto& Ext = RuntimeManifest.value("extensions", J::object());
				if (!Ext.is_object() || !Ext.contains("lockedProvisioning") || !Ext.at("lockedProvisioning").is_object())
				{
					Fail("runtime-capability", "bundled Runtime must declare verified lockedProvisioning capability when environment.provision=locked");
				}
				const auto& LP = Ext.at("lockedProvisioning");
				const auto ExecPath = RuntimePrefix + RuntimeManifest.at("executable").get<std::string>();
				const auto ExecIt = std::find_if(Content.begin(), Content.end(), [&](const auto& F)
				{
					return F.Path == ExecPath;
				});
				if (ExecIt == Content.end() || LP.value("formatVersion", "") != "0.1.1" || !LP.value("supported", false) ||
				    LP.value("executableSha256", "") != Application::ContentSha256(ExecIt->Bytes))
				{
					Fail("runtime-capability", "bundled Runtime lockedProvisioning capability evidence does not match runtime executable");
				}
			}
			if (Descriptor.at("environment").value("provision", "") == "locked")
			{
				for (const auto& Mapping : T.value("files", J::array()))
				{
					const auto LowerTo = FoldLower(Mapping.at("to").get<std::string>());
					if (LowerTo == "dependencies" || LowerTo.rfind("dependencies/", 0) == 0)
					{
						Fail("reserved-content", "file mapping conflicts with reserved dependencies/ prefix", Mapping.at("to").get<std::string>());
					}
				}
			}
			const auto ContentRoot = Stage / ".content";
			Require(Application::WriteContentTree(Content, NativePathText(ContentRoot), E, P.Request.Limits.Content), E);
			Files(T.value("files", J::array()), ContentRoot, P, Produced, Inputs);
			const auto Launcher = T.value("launcher", J{{"mode", "none"}});
			const auto Mode = Launcher.at("mode").get<std::string>();
			const auto Layout = T.value("layout", "vsapp");
			std::string LauncherFile;
			std::string LauncherOutput;
			if (Mode != "none")
			{
				if (!P.Platform.is_object())
				{
					Fail("bundle-target", "native launcher requires an explicit target platform");
				}
				if (Mode == "generated")
				{
					LauncherFile = ResolveLauncherTemplate(P.Platform, P.Services);
					if (LauncherFile.empty())
					{
						Fail("launcher-provider", "no compatible launcher template was supplied for this target");
					}
					Snapshot(PathUtil::FromUtf8(LauncherFile), Inputs, P.Request.Limits);
				}
				else
				{
					if (Launcher.value("protocol", "") != "0.1.1")
					{
						Fail("launcher-protocol", "existing launcher must declare the application protocol");
					}
					LauncherFile = Resolve(Launcher.at("path"), P, Produced, Inputs).Path;
				}
				Require(Application::ValidateExecutableForTarget(LauncherFile, P.Platform.dump(),
				            Layout == "single-file", E, P.Request.Limits.Content),
				    E);
				if (Layout == "directory" || Layout == "zip")
				{
					const bool TargetWindows = P.Platform.at("os") == "windows";
					const auto Name = Launcher.value("output", Descriptor.at("id").get<std::string>() + (TargetWindows ? ".exe" : ""));
					Safe(Name);
					Copy(PathUtil::FromUtf8(LauncherFile), ContentRoot / PathUtil::FromUtf8(Name), P.Request.Limits);
					LauncherOutput = Name;
					// The bootstrap starts before its bundled Runtime can be located.
					if (TargetWindows)
					{
						LauncherRuntime(Content, Descriptor.at("runtime").value("path", ""), PathUtil::FromUtf8(Name), ContentRoot, P.Request.Limits);
					}
				}
				else if (Layout == "macos-app")
				{
					const auto Name = Launcher.value("output", Descriptor.at("id").get<std::string>());
					Safe(Name);
					if (Name.find('/') != std::string::npos)
					{
						Fail("launcher-output", "macos-app launcher output must be a single executable filename");
					}
					LauncherOutput = Name;
				}
			}
			else if (Layout == "single-file" || Layout == "macos-app")
			{
				Fail("launcher-required", Layout + " output requires a launcher");
			}
			auto Payload = Tree(ContentRoot, P.Request.Limits);
			// Windows cannot represent Unix executable bits on a staging tree.
			// Preserve the authoritative modes from the application/component inventories.
			std::map<std::string, bool> StoredModes;
			for (const auto& F : Content)
			{
				StoredModes.emplace(F.Path, F.Executable);
			}
			for (auto& F : Payload)
			{
				if (StoredModes.count(F.Path))
				{
					F.Executable = StoredModes.at(F.Path);
				}
				if (F.Path == LauncherOutput)
				{
					F.Executable = true;
				}
			}
			const auto Protection = Detail::Protection(T.value("protection", J::object()), true);
			if (!Protection.EncryptionKey.empty())
			{
				const auto Entry = Descriptor.at("entry").at("path").get<std::string>();
				for (auto& F : Payload)
				{
					if (F.Path == Entry)
					{
						FArtifactData Decoded;
						Decoded.Bytes = std::move(F.Bytes);
						// Reprotect authenticates and decrypts once; never nest VSAE envelopes.
						Decoded.TrustIdentity = Services.Protection ? Services.Protection->GetIdentity() : "";
						std::string Error;
						if (!DecodeArtifact({Entry, "application-image", {}}, {P.Request.Limits.Content.MaxFileBytes, P.Request.CheckCancelled}, Decoded, Error, Services.Protection.get()))
						{
							Fail("reprotect", Error);
						}
						F.Bytes = std::move(Decoded.Bytes);
					}
				}
			}
			std::vector<Application::FContentFile> Sealed;
			auto ContentProtection = Protection;
			if (ContentProtection.SignatureScope != "content")
			{
				ContentProtection.SigningKey.clear();
			}
			Require(Application::AssembleApplication(Descriptor.dump(), Payload, Sealed, E, P.Request.Limits.Content, ContentProtection, P.Services.Protection.get()), E);
			const auto Output = Stage / PathUtil::FromUtf8(T.at("output").get<std::string>());
			if (Layout == "directory")
			{
				if (Protection.SignatureScope == "artifact" && !Protection.SigningKey.empty())
				{
					Fail("signature-scope", "directories require content signatures");
				}
				Require(Application::WriteContentTree(Sealed, NativePathText(Output), E, P.Request.Limits.Content), E);
			}
			else if (Layout == "macos-app")
			{
				if (Protection.SignatureScope == "artifact" && !Protection.SigningKey.empty())
				{
					Fail("signature-scope", "macos-app bundles require content signatures");
				}
				const auto Contents = Output / "Contents";
				const auto MacOsDir = Contents / "MacOS";
				const auto ResourcesApp = Contents / "Resources" / "VeroScriptApp";
				fs::create_directories(MacOsDir);
				fs::create_directories(ResourcesApp.parent_path());
				Require(Application::WriteContentTree(Sealed, NativePathText(ResourcesApp), E, P.Request.Limits.Content), E);
				const auto LauncherDest = MacOsDir / PathUtil::FromUtf8(LauncherOutput);
				Copy(PathUtil::FromUtf8(LauncherFile), LauncherDest, P.Request.Limits);
				#if !defined(_WIN32)
				fs::permissions(LauncherDest, fs::perms::owner_read | fs::perms::owner_write | fs::perms::owner_exec |
				    fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec);
				#endif
				Write(Contents / "Info.plist", MacOsInfoPlist(Descriptor, P.Platform, LauncherOutput));
			}
			else if (Layout == "single-file")
			{
				// The envelope service validates native format and supported signing layout.
				Require(Application::WriteExecutableApplication(LauncherFile, Sealed, NativePathText(Output), E, P.Request.Limits.Content), E);
			}
			else
			{
				const auto ArchiveBytes = App->GetContainerBytes();
				if (ArchiveBytes.Data && ArchiveBytes.Size > 0)
				{
					Write(Output, std::string_view(reinterpret_cast<const char*>(ArchiveBytes.Data), ArchiveBytes.Size));
				}
				else
				{
					GArchiveAssemblies.fetch_add(1, std::memory_order_relaxed);
					Require(Application::WriteArchive(Sealed, NativePathText(Output), E, P.Request.Limits.Content), E);
				}
			}
			if (Layout != "directory" && Layout != "macos-app" && Protection.SignatureScope == "artifact")
			{
				auto S = Protection;
				S.EncryptionKey.clear();
				ProtectFile(Output, "application", S, P);
			}
			RemoveOwnedTree(ContentRoot, Stage);
		}
		bool ExecuteInternal(const FBuildPlan::FImpl& PlanImpl, FBuildResult& Result, FDiagnostic& Error,
		    const FPreCommitVerifyCallback* PreCommitVerify = nullptr,
		    bool* OutCancelled = nullptr,
		    std::optional<FCompileInputSnapshot>* OutPrimaryRawSnapshot = nullptr,
		    bool* OutPrimaryOutsideScan = nullptr)
		{
			Result = {};
			if (OutCancelled) *OutCancelled = false;
			if (OutPrimaryRawSnapshot) OutPrimaryRawSnapshot->reset();
			if (OutPrimaryOutsideScan) *OutPrimaryOutsideScan = false;
			std::string Current;
			fs::path Staging;
			bool StageOwned = false;
			bool bLocalCancelled = false;
			try
			{
				// Keep the shared plan immutable; all local readers use this execution deadline.
				auto P = PlanImpl;
				const auto OriginalCancel = P.Request.CheckCancelled;
				if (OriginalCancel)
				{
					P.Request.CheckCancelled = [&]()
					{
						try
						{
							OriginalCancel();
						}
						catch (...)
						{
							bLocalCancelled = true;
							throw;
						}
					};
				}
				const auto Check = ExecutionCheck(P.Request);
				auto Limits = P.Request.Limits;
				Limits.Content.CheckCancelled = Check;
				P.Request.Limits.Content.CheckCancelled = Check;
				P.Request.CheckCancelled = Check;
				if (!EnsurePlanCurrent(P, Error)) return false;
				std::map<std::string, std::map<std::string, FArtifact>> Produced;
				std::map<std::string, std::string> Inputs = P.Inputs;
				Result.Targets.reserve(P.Order.size());
				for (const auto& N : P.Order)
				{
					Current = N;
					Check();
					const auto& T = P.Targets.at(N);
					const auto K = T.at("kind").get<std::string>();
					const bool CompiledTarget = IsCompiledTarget(T);
					const bool ScriptStep = K == "custom" && T.value("provider", "") == "script";
					FTargetResult R;
					R.Id = N;
					if (K == "group")
					{
						Result.Targets.push_back(std::move(R));
						Produced[N] = {};
						continue;
					}
					VerifyInputs(Inputs, Limits);
					const auto FinalRoot = TargetRoot(P, N);
					Physical(FinalRoot, true);
					fs::create_directories(FinalRoot.parent_path());
					auto Lease = std::make_shared<FOutputLease>(FinalRoot.parent_path() / ("." + N + ".lock"));
					const auto Owner = Application::ContentSha256(PhysicalIdentity(PathUtil::FromUtf8(P.Request.ProjectRoot)) + "\n" + PhysicalIdentity(PathUtil::FromUtf8(P.Request.BuildFile)) + "\n" + P.Request.Profile + "\n" + P.PlatformId + "\n" + N);
					const auto StepKey = Application::ContentSha256(J{{"plan", P.Identity}, {"target", T}, {"upstream", [&]()
					{
						J A = J::array();
						for (const auto& D : References(T))
						{
							for (const auto& O : Produced.at(D))
							{
								A.push_back({D, O.first, O.second.Identity});
							}
						}
						return A;
					}()}}.dump());
					bool Cacheable = K != "custom" || T.value("cache", false);
					// Trust and dynamic processor inputs are reassessed on every execution.
					if (P.Services.Protection || (P.Services.Compile.ModuleEnvironment && (P.Services.Compile.ModuleEnvironment->GetDescription().ArtifactDecoder || P.Services.Compile.ModuleEnvironment->GetDescription().CompileProcessing.Registry)))
					{
						Cacheable = false;
					}
					if (P.Services.Compile.CompileProcessing.Registry || P.Services.Compile.AnnotationProcessing.Registry ||
					    !P.Services.Compile.ScriptCompileExtensions.Roots.empty())
					{
						Cacheable = false;
					}
					if (ScriptStep && P.Services.Identity.empty() && P.Services.Compile.ScriptCompileExtensions.VmBackendFactory)
					{
						Cacheable = false;
					}
					if ((K == "library" || K == "application") && !HasStableCompileInputs(P.Services))
					{
						Cacheable = false;
					}
					if (CompiledTarget && P.Services.WriteModulePackage &&
					    (!P.Services.bModulePackageWriterDeterministic || P.Services.Identity.empty()))
					{
						Cacheable = false;
					}
					J Previous;
					if (fs::exists(FinalRoot))
					{
						CheckOwned(FinalRoot, Owner, Limits);
						Previous = Parse(Read(FinalRoot / ReceiptName, Limits), Limits);
					}
					if (Cacheable && !Previous.is_null() && Previous.value("cacheable", false) && Previous.at("step") == StepKey)
					{
						if ((CompiledTarget || ScriptStep) && Previous.contains("compileInputs"))
						{
							R.InputSnapshot = ReadSnapshot(Previous.at("compileInputs"), Previous.at("inputs"), Limits, Check);
						}
						bool Valid = !(CompiledTarget || ScriptStep) || R.InputSnapshot.has_value();
						for (auto I = Previous.at("inputs").begin(); Valid && I != Previous.at("inputs").end(); ++I)
						{
							Check();
							const auto Path = PathUtil::FromUtf8(I.key());
							if (!fs::exists(Path) || I.value() != Fingerprint(Path, Limits))
							{
								Valid = false;
							}
						}
						Valid = Valid && (!R.InputSnapshot || ResolutionsCurrent(*R.InputSnapshot, Check));
						if (Valid)
						{
							for (auto I = Previous.at("inputs").begin(); I != Previous.at("inputs").end(); ++I)
							{
								Inputs.emplace(I.key(), I.value().get<std::string>());
							}
							R.Cached = true;
							R.ProgramEmitCount = 0;
							R.ProgramEntrySha256 = Previous.value("programEntrySha256", "");
							if (Previous.contains("declarationDiscovery") && Previous.at("declarationDiscovery").is_object())
							{
								R.ReflectionProjectionDigest = Previous.at("declarationDiscovery").value("formalReflectionDigest", "");
							}
							if (PreCommitVerify && *PreCommitVerify)
							{
								std::string MismatchReason;
								if (!(*PreCommitVerify)(N, R.ReflectionProjectionDigest, MismatchReason))
								{
									GDiscoveryPreCommitMismatches.fetch_add(1, std::memory_order_relaxed);
									Fail("discovery-binding-mismatch",
									    MismatchReason.empty() ? "formal reflection or binding contract mismatch" : MismatchReason);
								}
							}
							for (const auto& O : Previous.at("outputs"))
							{
								const auto Name = O.at("name").get<std::string>();
								auto A = P.Outputs.at(N).at(Name);
								A.Identity = O.at("sha256");
								A.Owner = Lease;
								if (Name == "main" && P.Outputs.at(N).count("signature"))
								{
									A.SignaturePath = P.Outputs.at(N).at("signature").Path;
								}
								Produced[N][Name] = A;
								R.Artifacts.push_back(std::move(A));
							}
							Result.Targets.push_back(std::move(R));
							continue;
						}
						R.InputSnapshot.reset();
					}
					Staging = PathUtil::MakeTemporarySiblingPath(FinalRoot);
					std::vector<std::shared_ptr<const void>> DirectoryLeases;
					if (!Previous.is_null())
					{
						for (const auto& O : Previous.at("outputs"))
						{
							if (O.at("type") == "directory" && (O.at("kind") == "application-directory" || O.at("kind") == "environment"))
							{
								Application::FDiagnostic E;
								const auto Path = NativePathText(FinalRoot / PathUtil::FromUtf8(O.at("path").get<std::string>()));
								std::shared_ptr<const void> Hold;
								if (O.at("kind") == "environment")
								{
									FDiagnostic D;
									if (!P.Services.LeaseDeployment)
									{
										Fail("deployment-lease", "deployment publisher lease service is unavailable");
									}
									Hold = P.Services.LeaseDeployment(Path, D);
									if (!Hold)
									{
										Fail(D.Code, D.Message, D.Path);
									}
								}
								else
								{
									Hold = Application::AcquireApplicationDirectoryLease(Path, true, E);
									Require(bool(Hold), E);
								}
								DirectoryLeases.push_back(std::move(Hold));
							}
						}
					}
					Physical(Staging, true);
					if (!fs::create_directory(Staging))
					{
						Fail("stage", "cannot exclusively create build staging directory");
					}
					StageOwned = true;
					if (P.Services.Log)
					{
						P.Services.Log(N, "building " + K);
					}
					const bool CompiledApp = K == "application" && T.value("mode", "compiled") == "compiled";
					const std::string ProgramCompileKey = CompiledApp ? ComputeProgramCompileKey(T, P, Produced) : std::string{};
					bool ProgramInputsVerifiable = false;
					std::map<std::string, std::string> WriterInputs;
					std::optional<FCompileInputSnapshot> TargetRawSnapshot;
					bool bTargetOutsideScan = false;
					if (K == "library" || K == "application")
					{
						CompileTarget(N, K, T, Staging, P, Produced, Inputs, WriterInputs, R, Cacheable, Previous, FinalRoot,
						    ProgramCompileKey, ProgramInputsVerifiable, Check, &TargetRawSnapshot, &bTargetOutsideScan);
						if (P.Order.size() == 1)
						{
							if (OutPrimaryRawSnapshot) *OutPrimaryRawSnapshot = TargetRawSnapshot;
							if (OutPrimaryOutsideScan) *OutPrimaryOutsideScan = bTargetOutsideScan;
						}
					}
					else if (K == "distribution")
					{
						const auto Source = Resolve(T.at("source"), P, Produced, Inputs);
						const auto Content = Staging / ".distribution";
						Copy(PathUtil::FromUtf8(Source.Path), Content, Limits);
						Files(T.value("files", J::array()), Content, P, Produced, Inputs);
						FDiagnostic E;
						if (!P.Services.Pack(NativePathText(Content), NativePathText(Staging / PathUtil::FromUtf8(T.at("output").get<std::string>())), E))
						{
							Fail(E.Code, E.Message, E.Path);
						}
						ProtectFile(Staging / PathUtil::FromUtf8(T.at("output").get<std::string>()), "distribution", Detail::Protection(T.value("protection", J::object()), false), P);
						RemoveOwnedTree(Content, Staging);
					}
					else if (K == "deployment")
					{
						FDiagnostic E;
						if (!P.Services.Deploy(T.value("usage", std::vector<std::string>{"runtime"}), T.value("roots", std::vector<std::string>{}), NativePathText(Staging / PathUtil::FromUtf8(T.at("output").get<std::string>())), E))
						{
							Fail(E.Code, E.Message, E.Path);
						}
					}
					else if (K == "bundle")
					{
						Bundle(T, Staging, P, Produced, Inputs);
					}
					else if (K == "custom")
					{
						FStepContext C;
						C.Target = N;
						C.ProjectRoot = P.Request.ProjectRoot;
						C.StagingRoot = NativePathText(Staging);
						C.PlatformJson = P.Platform.dump();
						C.OptionsJson = T.value("options", J::object()).dump();
						C.Limits = Limits;
						C.CheckCancelled = Check;
						C.StandardLibraryPaths = P.StdlibPaths;
						std::uint64_t Logged = 0;
						C.Log = [&](const std::string& Text)
						{
							if (Text.size() > Limits.MaxLogBytes - Logged)
							{
								Fail("log-budget", "build step exceeds log budget");
							}
							Logged += Text.size();
							if (P.Services.Log)
							{
								P.Services.Log(N, Text);
							}
						};
						C.TrackInput = [&](const std::string& Path)
						{
							Snapshot(PathUtil::FromUtf8(Path), Inputs, Limits);
						};
						const auto Ins = T.value("inputs", J::object());
						for (auto I = Ins.begin(); I != Ins.end(); ++I)
						{
							C.Inputs[I.key()] = Resolve(I.value(), P, Produced, Inputs);
						}
						for (const auto& O : P.Outputs.at(N))
						{
							auto A = O.second;
							const auto Relative = RelativeBuildPath(PathUtil::FromUtf8(A.Path), FinalRoot);
							A.Path = NativePathText(Absolute(Relative, Staging));
							C.Outputs.emplace(O.first, A);
							fs::create_directories(PathUtil::FromUtf8(A.Path).parent_path());
						}
						const auto Provider = T.at("provider").get<std::string>();
						if (Provider == "process" || Provider == "script")
						{
							RunBuiltinStep(Provider, C, P.Services, R.InputSnapshot);
							if (ScriptStep)
							{
								RecordCompilationInputs(R.InputSnapshot, Inputs, Limits, true);
								Cacheable = Cacheable && R.InputSnapshot && R.InputSnapshot->bCacheable;
							}
						}
						else
						{
							FDiagnostic E;
							const auto Service = P.Services.Providers.at(Provider);
							if (Service->GetIdentity() != P.ProviderIdentities.at(Provider) || Service->GetVersion() != P.ProviderVersions.at(Provider))
							{
								Fail("provider-stale", "provider identity changed after planning");
							}
							if (!Service->Execute(C, E))
							{
								Fail(E.Code, E.Message, E.Path);
							}
						}
					}
					Check();
					VerifyInputs(Inputs, Limits);
					if (ComputeLiveHostBindingProof(P.Services) != P.NormalizedInputs.LiveBindingProof)
					{
						Fail("plan-stale", "host binding state changed during build");
					}
					if (R.InputSnapshot && !ResolutionsCurrent(*R.InputSnapshot, Check))
					{
						Fail("plan-stale", "compile input resolution changed after compilation");
					}
					J Outputs = J::array();
					for (const auto& O : P.Outputs.at(N))
					{
						const auto Relative = RelativeBuildPath(PathUtil::FromUtf8(O.second.Path), FinalRoot);
						const auto File = Absolute(Relative, Staging);
						Physical(File);
						if ((O.second.Type == "directory") != fs::is_directory(File))
						{
							Fail("output-type", "provider output has the wrong file or directory type", NativePathText(File));
						}
						const auto Hash = Fingerprint(File, Limits);
						Outputs.push_back({{"name", O.first}, {"path", Relative}, {"sha256", Hash}, {"kind", O.second.Kind}, {"type", O.second.Type}});
						auto A = O.second;
						A.Identity = Hash;
						A.Owner = Lease;
						if (O.first == "main" && P.Outputs.at(N).count("signature"))
						{
							A.SignaturePath = P.Outputs.at(N).at("signature").Path;
						}
						Produced[N][O.first] = A;
						R.Artifacts.push_back(std::move(A));
					}
					J Receipt{{"format", "veroscript-build-output"}, {"formatVersion", "0.1.1"}, {"owner", Owner},
					    {"step", StepKey}, {"cacheable", Cacheable}, {"inputs", Inputs}, {"outputs", Outputs}};
					if (!R.ProgramEntrySha256.empty())
					{
						Receipt["programEntrySha256"] = R.ProgramEntrySha256;
					}
					if (CompiledApp && ProgramInputsVerifiable && !ProgramCompileKey.empty())
					{
						Receipt["programCompileKey"] = ProgramCompileKey;
						Receipt["programInputsVerifiable"] = true;
						Receipt["programCacheable"] = true;
						if (!WriterInputs.empty())
						{
							Receipt["writerInputs"] = WriterInputs;
						}
					}
					if (CompiledApp && CanInspectDeclarations(P) && !R.ReflectionProjectionDigest.empty() &&
					    P.Services.Compile.SourceOverlays.empty())
					{
						std::vector<std::string> DiscReasons;
						bool bDiscLoc = false, bDiscComments = false, bDiscSyntax = false;
						CollectDiscoveryServiceReasons(P.Services, DiscReasons, bDiscLoc, bDiscComments, bDiscSyntax);
						const bool bRawProofOk = !TargetRawSnapshot.has_value() ||
						    (TargetRawSnapshot->HasGenerationPhaseProof() && !bTargetOutsideScan);
						if (DiscReasons.empty() && bRawProofOk)
						{
							Receipt["declarationDiscovery"] = {
							    {"formatVersion", 1},
							    {"discoveryEnvironmentKey", P.DiscoveryEnvironmentKey},
							    {"formalReflectionDigest", R.ReflectionProjectionDigest},
							    {"locationSensitive", bDiscLoc},
							    {"programEntrySha256", R.ProgramEntrySha256},
							};
						}
					}
					auto ReceiptText = Receipt.dump();
					if (ReceiptText.size() > Limits.Content.MaxMetadataBytes && Receipt.contains("declarationDiscovery"))
					{
						Receipt.erase("declarationDiscovery");
						ReceiptText = Receipt.dump();
					}
					if ((Cacheable || (CompiledApp && ProgramInputsVerifiable)) && R.InputSnapshot)
					{
						Receipt["compileInputs"] = EncodeSnapshot(*R.InputSnapshot, CompiledApp && ProgramInputsVerifiable);
						auto WithSnapshot = Receipt.dump();
						if (WithSnapshot.size() <= Limits.Content.MaxMetadataBytes)
						{
							ReceiptText = std::move(WithSnapshot);
						}
						else
						{
							Receipt.erase("compileInputs");
							Receipt["cacheable"] = false;
							Receipt["programInputsVerifiable"] = false;
							Receipt["programCacheable"] = false;
							ReceiptText = Receipt.dump();
						}
					}
					Write(Staging / ReceiptName, ReceiptText);
					CheckOwned(Staging, Owner, Limits);
					Check();
					// Revocable pre-commit verification hook: verify reflection & binding BEFORE touching FinalRoot.
					if (PreCommitVerify && *PreCommitVerify)
					{
						std::string MismatchReason;
						if (!(*PreCommitVerify)(N, R.ReflectionProjectionDigest, MismatchReason))
						{
							GDiscoveryPreCommitMismatches.fetch_add(1, std::memory_order_relaxed);
							Fail("discovery-binding-mismatch",
							    MismatchReason.empty() ? "formal reflection or binding contract mismatch" : MismatchReason);
						}
					}
					const auto Backup = PathUtil::MakeTemporarySiblingPath(FinalRoot);
					const bool HadPreviousOutput = fs::exists(FinalRoot);
					if (HadPreviousOutput)
					{
						CheckOwned(FinalRoot, Owner, Limits);
						fs::rename(FinalRoot, Backup);
					}
					try
					{
						fs::rename(Staging, FinalRoot);
						Staging.clear();
						StageOwned = false;
					}
					catch (...)
					{
						if (HadPreviousOutput && fs::exists(Backup) && !fs::exists(FinalRoot))
						{
							fs::rename(Backup, FinalRoot);
						}
						throw;
					}
					Result.Targets.push_back(std::move(R));
					DirectoryLeases.clear();
					if (HadPreviousOutput)
					{
						// Publication has committed. Cleanup cannot cancel or undo this target.
						try
						{
							auto CleanupLimits = Limits;
							CleanupLimits.Content.CheckCancelled = {};
							CheckOwned(Backup, Owner, CleanupLimits);
							RemoveOwnedTree(Backup, FinalRoot.parent_path());
						}
						catch (const FFailure& Failure)
						{
							auto Diagnostic = Failure.Diagnostic;
							Diagnostic.Target = N;
							Diagnostic.Stage = "cleanup";
							Result.Diagnostics.push_back(std::move(Diagnostic));
						}
						catch (const std::exception& Failure)
						{
							Result.Diagnostics.push_back({"build-cleanup", Failure.what(), N, NativePathText(Backup), "cleanup"});
						}
					}
				}
				Error = {};
				return true;
			}
			catch (const FAnalysisCancelled& E)
			{
				bLocalCancelled = true;
				Error = {"build-cancelled", E.what(), Current, {}, "execute"};
			}
			catch (const FFailure& E)
			{
				Error = E.Diagnostic;
				Error.Target = Current;
				Error.Stage = "execute";
			}
			catch (const std::exception& E)
			{
				Error = {bLocalCancelled ? "build-cancelled" : "build-execute", E.what(), Current, {}, "execute"};
			}
			if (OutCancelled) *OutCancelled = bLocalCancelled;
			if (StageOwned && !Staging.empty())
			{
				// Only the exclusively created sibling staging tree is eligible for cleanup.
				try
				{
					Physical(Staging);
					RemoveOwnedTree(Staging, Staging);
				}
				catch (...)
				{
				}
			}
			Result.Diagnostics.push_back(Error);
			return false;
		}
	}
	bool FBuilder::Execute(const FBuildPlan& Plan, FBuildResult& Result, FDiagnostic& Error)
	{
		return ExecuteInternal(*Plan.Impl, Result, Error);
	}

	bool FBuilder::InspectApplication(const FBuildPlan& Plan, FApplicationInspectionResult& Result, FDiagnostic& Error)
	{
		Result = {};
		Result.Owner = Plan.Impl;
		if (!CanInspectDeclarations(*Plan.Impl))
		{
			Result.Route = EApplicationInspectionRoute::StandardBuild;
			// StandardBuild NEVER issues a declaration discovery credential.
			Result.DiscoveryCredential.reset();
			return Execute(Plan, Result.Build, Error);
		}

		GFullDiscoveryCalls.fetch_add(1, std::memory_order_relaxed);
		const auto& Target = Plan.GetOrder().front();
		try
		{
			auto P = *Plan.Impl;
			const auto Check = ExecutionCheck(P.Request);
			P.Request.CheckCancelled = P.Request.Limits.Content.CheckCancelled = Check;
			if (!EnsurePlanCurrent(P, Error)) return false;

			auto Inputs = P.Inputs;
			const auto& T = P.Targets.at(Target);
			const auto Entry = Resolve(T.at("entry"), P, {}, Inputs);
			if (Entry.Type != "file")
			{
				Fail("entry-type", "compile entry must be a source file", Entry.Path);
			}
			std::optional<FCompileInputSnapshot> RawSnapshot;
			bool bOutsideScan = false;
			auto Inspected = Compile(Entry, T, P, {}, Inputs, Check,
			    [](std::string_view Label, const FCompileOptions& Options)
			{
				return VeroScriptCompile::InspectFile(Label, Options);
			}, nullptr, &RawSnapshot, &bOutsideScan);
			if (!Inspected.bSuccess)
			{
				Result.Declarations = std::move(Inspected);
				Check();
				const auto& Failure = Result.Declarations.Error;
				Fail("inspect-compile", Failure.Message,
				    Failure.Location.FileLabel.empty() ? Entry.Path : Failure.Location.FileLabel);
			}
			VerifyInputs(Inputs, P.Request.Limits);
			if (ComputeLiveHostBindingProof(P.Services) != P.NormalizedInputs.LiveBindingProof)
			{
				Fail("plan-stale", "host binding state changed during inspection");
			}
			if (Inspected.InputSnapshot && !ResolutionsCurrent(*Inspected.InputSnapshot, Check))
			{
				Fail("plan-stale", "compile input resolution changed during inspection");
			}
			Check();
			Result.DiscoveryCredential = BuildDiscoveryCredential(P, Target, T, Inspected, RawSnapshot, bOutsideScan);
			Result.Declarations = std::move(Inspected);
			Result.PlanIdentity = P.Identity;
			Error = {};
			return true;
		}
		catch (const FFailure& Failure)
		{
			Error = Failure.Diagnostic;
			Error.Target = Target;
			Error.Stage = "inspect";
		}
		catch (const std::exception& Failure)
		{
			Error = {"build-inspect", Failure.what(), Target, {}, "inspect"};
		}
		return false;
	}

	bool FBuilder::CanReuseApplicationInspection(const FBuildPlan& Plan, std::string_view Identity,
	    const FCompileInputSnapshot& Snapshot)
	{
		const auto& P = *Plan.Impl;
		if (P.Identity != Identity || !Snapshot.HasGenerationPhaseProof() || !HasStableCompileInputs(P.Services) ||
		    !CanInspectDeclarations(P))
		{
			return false;
		}
		try
		{
			auto Request = P.Request;
			const auto Check = ExecutionCheck(Request);
			Request.CheckCancelled = Check;
			const auto Verified = VerifyPlanCurrent(P, Request, P.Services);
			if (Verified.Status != FPlanVerificationResult::EStatus::Current)
			{
				std::shared_ptr<const FBuildPlan> Refreshed;
				FDiagnostic Diagnostic;
				if (!FBuilder::Plan(Request, P.Services, Refreshed, Diagnostic) ||
				    Refreshed->GetIdentity() != Identity ||
				    ComputeLiveHostBindingProof(P.Services) != P.NormalizedInputs.LiveBindingProof)
				{
					return false;
				}
			}
			FAnalysisControlScope Scope([&]()
			{
				Check();
				return false;
			});
			return Snapshot.AreInputsCurrent();
		}
		catch (const std::exception&)
		{
			return false;
		}
	}

	FDeclarationDiscoverySkipDecision FBuilder::CanSkipDeclarationDiscovery(
	    const FBuildPlan& Plan,
	    const FDeclarationDiscoveryCredential& Credential,
	    bool bCallerCanVerifyAndRevokeBeforeCommit)
	{
		GDiscoverySkipChecks.fetch_add(1, std::memory_order_relaxed);
		FDeclarationDiscoverySkipDecision Decision;
		const auto& P = *Plan.Impl;
		Decision.CurrentPlanIdentity = P.Identity;
		Decision.CurrentDiscoveryEnvironmentKey = P.DiscoveryEnvironmentKey;

		const auto Reject = [&](std::string Reason) -> FDeclarationDiscoverySkipDecision
		{
			GDiscoverySkipRejects.fetch_add(1, std::memory_order_relaxed);
			Decision.Status = EDeclarationDiscoverySkipStatus::MustRediscover;
			Decision.Reason = std::move(Reason);
			return Decision;
		};

		bool bCancelled = false;
		auto WrappedRequest = P.Request;
		const auto OriginalCancel = WrappedRequest.CheckCancelled;
		if (OriginalCancel)
		{
			WrappedRequest.CheckCancelled = [&]()
			{
				try
				{
					OriginalCancel();
				}
				catch (...)
				{
					bCancelled = true;
					throw;
				}
			};
		}
		const auto Check = ExecutionCheck(WrappedRequest);
		WrappedRequest.CheckCancelled = Check;
		WrappedRequest.Limits.Content.CheckCancelled = Check;

		try
		{
			Check();
			if (!bCallerCanVerifyAndRevokeBeforeCommit)
			{
				return Reject("caller-cannot-verify-and-revoke");
			}
			if (!CanInspectDeclarations(P))
			{
				return Reject("standard-build-route");
			}
			// 1. Verify current plan is still valid (do NOT require FBuildPlan::GetIdentity() == Credential.InputIdentity).
			const auto Verified = VerifyPlanCurrent(P, WrappedRequest, P.Services);
			if (Verified.Status != FPlanVerificationResult::EStatus::Current)
			{
				std::shared_ptr<const FBuildPlan> Refreshed;
				FDiagnostic PlanError;
				if (!FBuilder::Plan(WrappedRequest, P.Services, Refreshed, PlanError))
				{
					if (bCancelled)
					{
						Decision.Status = EDeclarationDiscoverySkipStatus::Cancelled;
						Decision.Reason = "cancelled";
						Decision.Diagnostic = PlanError;
						return Decision;
					}
					Decision.Status = EDeclarationDiscoverySkipStatus::Error;
					Decision.Reason = PlanError.Code.empty() ? "plan-failed" : PlanError.Code;
					Decision.Diagnostic = PlanError;
					return Decision;
				}
				if (Refreshed->GetIdentity() != P.Identity ||
				    ComputeLiveHostBindingProof(P.Services) != P.NormalizedInputs.LiveBindingProof)
				{
					return Reject("plan-stale");
				}
			}

			// 2. Validate credential completeness & discovery environment match.
			if (!Credential.IsValid())
			{
				return Reject(Credential.IncompletenessReasons.empty()
				                  ? "invalid-discovery-credential"
				                  : Credential.IncompletenessReasons.front());
			}
			const std::string& Target = P.Order.front();
			if (Credential.Target != Target)
			{
				return Reject("discovery-target-changed");
			}
			if (Credential.DiscoveryEnvironmentKey != P.DiscoveryEnvironmentKey)
			{
				return Reject("discovery-environment-changed");
			}

			std::vector<std::string> ServiceReasons;
			bool bLocationSensitive = false;
			bool bObserveComments = false;
			bool bObserveSyntax = false;
			CollectDiscoveryServiceReasons(P.Services, ServiceReasons, bLocationSensitive, bObserveComments, bObserveSyntax);
			if (!ServiceReasons.empty())
			{
				return Reject(ServiceReasons.front());
			}
			if (bLocationSensitive != Credential.bLocationSensitive)
			{
				return Reject("discovery-location-sensitivity-changed");
			}

			// 3. Legacy receipt guard: if a previous build receipt exists on disk, it MUST carry
			//    valid declarationDiscovery fields matching this discovery environment.
			const auto FinalRoot = TargetRoot(P, Target);
			const auto ReceiptPath = FinalRoot / ReceiptName;
			if (fs::exists(ReceiptPath))
			{
				const auto Receipt = Parse(Read(ReceiptPath, WrappedRequest.Limits), WrappedRequest.Limits);
				if (!Receipt.is_object() ||
				    !Receipt.contains("declarationDiscovery") ||
				    !Receipt.at("declarationDiscovery").is_object())
				{
					return Reject("legacy-receipt-missing-discovery-fields");
				}
				const auto& Disc = Receipt.at("declarationDiscovery");
				if (Disc.value("formatVersion", 0) != 1 ||
				    Disc.value("discoveryEnvironmentKey", "") != P.DiscoveryEnvironmentKey ||
				    Disc.value("formalReflectionDigest", "").empty())
				{
					return Reject("legacy-receipt-invalid-discovery-fields");
				}
			}

			// 4. Verify session/overlay inputs separately from physical inputs (including same-path overlay collision).
			const auto& CurrentOverlays = P.Services.Compile.SourceOverlays;
			if (CurrentOverlays.size() != Credential.SessionInputs.size())
			{
				return Reject("session-overlay-count-changed");
			}
			std::set<std::string> OverlayKeys;
			for (std::size_t I = 0; I < CurrentOverlays.size(); ++I)
			{
				const auto& Cur = CurrentOverlays[I];
				const auto& Prev = Credential.SessionInputs[I];
				if (Cur.Path != Prev.LogicalPath ||
				    Cur.Source.size() != Prev.Size ||
				    Application::ContentSha256(Cur.Source) != Prev.ContentSha256)
				{
					return Reject("session-overlay-changed");
				}
				OverlayKeys.insert(PathUtil::IdentityKey(Cur.Path));
			}

			// 5. Verify physical input snapshot & resolutions.
			const auto& Snapshot = *Credential.PhysicalInputs;
			if (Snapshot.ProofVersion != CompileInputProofVersion ||
			    !Snapshot.bIncludesGenerationPhases || !Snapshot.bComplete ||
			    Snapshot.Files.empty() || Snapshot.Resolutions.empty())
			{
				return Reject("incomplete-physical-snapshot");
			}
			if (!ResolutionsCurrent(Snapshot, Check))
			{
				return Reject("input-resolution-changed");
			}

			const auto& TargetJson = P.Targets.at(Target);
			for (const auto& File : Snapshot.Files)
			{
				Check();
				const auto Path = PathUtil::FromUtf8(File.PhysicalPath);
				std::error_code StatusError;
				if (!fs::is_regular_file(Path, StatusError) || StatusError)
				{
					return Reject("input-file-missing");
				}
				const auto CurrentSize = fs::file_size(Path, StatusError);
				if (StatusError || CurrentSize > WrappedRequest.Limits.Content.MaxFileBytes)
				{
					return Reject("input-file-size-invalid");
				}
				const std::string CurrentDigest = Fingerprint(Path, WrappedRequest.Limits);
				if (CurrentSize == File.Size && CurrentDigest == File.Sha256)
				{
					continue;
				}

				// File content changed! Only pure ScriptSource physical files (without same-path overlay
				// collision, syntax-observing processor, or location-sensitive generation) may enter
				// lexical body-only screening.
				if (File.PurposeMask != CompileInputPurposeMask(ECompileInputPurpose::ScriptSource))
				{
					return Reject("non-script-or-multipurpose-input-changed");
				}
				if (OverlayKeys.count(PathUtil::IdentityKey(File.PhysicalPath)))
				{
					return Reject("same-path-overlay-conflict");
				}
				if (bLocationSensitive)
				{
					return Reject("location-sensitive-generation");
				}
				if (bObserveSyntax)
				{
					return Reject("processor-observes-syntax");
				}

				const auto RawIt = Credential.BaselineScriptSources.find(File.PhysicalPath);
				const auto PrepIt = Credential.BaselinePreprocessedSources.find(File.PhysicalPath);
				if (RawIt == Credential.BaselineScriptSources.end() ||
				    PrepIt == Credential.BaselinePreprocessedSources.end())
				{
					return Reject("missing-baseline-script-source");
				}

				const std::string CurrentRaw = Read(Path, WrappedRequest.Limits);
				if (Application::ContentSha256(CurrentRaw) != CurrentDigest)
				{
					return Reject("input-file-changed-during-screening");
				}

				// Screen 1: Raw source lexical outline screening.
				std::string ScreenReason;
				if (!ScreenBodyOnlyEdit(RawIt->second, CurrentRaw, File.PhysicalPath, bObserveComments, ScreenReason))
				{
					return Reject("raw:" + ScreenReason);
				}

				// Screen 2: Preprocessed source lexical outline screening.
				std::string CurrentPreprocessed;
				std::string PrepReason;
				if (!PreprocessScriptForDiscoveryScreening(CurrentRaw, File.PhysicalPath, P, TargetJson,
				        CurrentPreprocessed, PrepReason))
				{
					return Reject("preprocessed:" + PrepReason);
				}
				if (!ScreenBodyOnlyEdit(PrepIt->second, CurrentPreprocessed, File.PhysicalPath, bObserveComments, ScreenReason))
				{
					return Reject("preprocessed:" + ScreenReason);
				}
			}

			GDiscoverySkipHits.fetch_add(1, std::memory_order_relaxed);
			Decision.Status = EDeclarationDiscoverySkipStatus::CanSkip;
			Decision.Reason.clear();
			Decision.ExpectedDiscoveryReflectionDigest = Credential.DiscoveryReflectionDigest;
			Decision.ExpectedFormalReflectionDigest = Credential.FormalReflectionDigest;
			Decision.ExpectedFormalBindingContractDigest = Credential.FormalBindingContractDigest;
			Decision.bLocationSensitive = Credential.bLocationSensitive;
			return Decision;
		}
		catch (const FAnalysisCancelled& E)
		{
			Decision.Status = EDeclarationDiscoverySkipStatus::Cancelled;
			Decision.Reason = "cancelled";
			Decision.Diagnostic = {"build-cancelled", E.what(), P.Order.empty() ? std::string{} : P.Order.front(), {}, "discovery-skip"};
			return Decision;
		}
		catch (const FFailure& E)
		{
			Decision.Status = bCancelled ? EDeclarationDiscoverySkipStatus::Cancelled : EDeclarationDiscoverySkipStatus::Error;
			Decision.Reason = bCancelled ? "cancelled" : (E.Diagnostic.Code.empty() ? "discovery-skip-failed" : E.Diagnostic.Code);
			Decision.Diagnostic = E.Diagnostic;
			return Decision;
		}
		catch (const std::exception& E)
		{
			Decision.Status = bCancelled ? EDeclarationDiscoverySkipStatus::Cancelled : EDeclarationDiscoverySkipStatus::Error;
			Decision.Reason = bCancelled ? "cancelled" : "discovery-skip-exception";
			Decision.Diagnostic = {bCancelled ? "build-cancelled" : "discovery-skip", E.what(),
			    P.Order.empty() ? std::string{} : P.Order.front(), {}, "discovery-skip"};
			return Decision;
		}
	}

	bool FBuilder::ExecuteWithDeclarationDiscovery(
	    const FBuildPlan& Plan,
	    const FDeclarationDiscoveryCredential* PreviousCredential,
	    const FTwoPhaseDiscoveryBuildHooks& Hooks,
	    FTwoPhaseDiscoveryBuildResult& Result,
	    FDiagnostic& Error)
	{
		Result = {};
		Error = {};

		const auto RunFullDiscoveryAndFormalBuild = [&](const FBuildPlan& CurrentPlan, bool bIsRetry) -> bool
		{
			FApplicationInspectionResult Insp;
			if (!InspectApplication(CurrentPlan, Insp, Error))
			{
				return false;
			}
			if (Insp.Route == EApplicationInspectionRoute::Declarations)
			{
				++Result.FullDiscoveryCalls;
			}
			if (Insp.Route == EApplicationInspectionRoute::StandardBuild)
			{
				Result.Build = std::move(Insp.Build);
				Result.Inspection = std::move(Insp);
				Result.UpdatedCredential.reset();
				return true;
			}

			std::string FormalBindingContract;
			std::shared_ptr<const FBuildPlan> FormalPlanHolder;
			const FBuildPlan* EffectiveFormalPlan = &CurrentPlan;
			if (Hooks.OnFullDiscovery)
			{
				if (!Hooks.OnFullDiscovery(Insp, FormalBindingContract, FormalPlanHolder, Error))
				{
					return false;
				}
				if (FormalPlanHolder)
				{
					EffectiveFormalPlan = FormalPlanHolder.get();
				}
			}

			FPreCommitVerifyCallback PreCommit;
			if (bIsRetry && Hooks.VerifyFormalBindingBeforeCommit)
			{
				const std::string ExpectedDiscDigest = Insp.DiscoveryCredential ? Insp.DiscoveryCredential->DiscoveryReflectionDigest : std::string{};
				PreCommit = [&](const std::string&, const std::string& CurrentFormalDigest, std::string& OutMismatchReason)
				{
					return Hooks.VerifyFormalBindingBeforeCommit(CurrentFormalDigest, ExpectedDiscDigest,
					    std::string{}, FormalBindingContract, OutMismatchReason);
				};
			}

			bool bExecCancelled = false;
			++Result.FormalBuildCalls;
			const bool bOk = ExecuteInternal(*EffectiveFormalPlan->Impl, Result.Build, Error,
			    PreCommit ? &PreCommit : nullptr, &bExecCancelled);
			if (!bOk)
			{
				return false;
			}

			if (Insp.DiscoveryCredential && Insp.DiscoveryCredential->IsValid())
			{
				auto Updated = *Insp.DiscoveryCredential;
				Updated.FormalBindingContractDigest = FormalBindingContract;
				if (!Result.Build.Targets.empty())
				{
					Updated.FormalReflectionDigest = Result.Build.Targets.front().ReflectionProjectionDigest;
				}
				Result.UpdatedCredential = std::move(Updated);
			}
			Result.Inspection = std::move(Insp);
			return true;
		};

		// 1. Check cancellation before starting.
		if (Plan.Impl && Plan.Impl->Request.CheckCancelled)
		{
			try
			{
				Plan.Impl->Request.CheckCancelled();
			}
			catch (const std::exception& E)
			{
				Result.SkipStatus = EDeclarationDiscoverySkipStatus::Cancelled;
				Result.SkipReason = "cancelled";
				Error = {"build-cancelled", E.what(),
				    Plan.Impl->Order.empty() ? std::string{} : Plan.Impl->Order.front(), {}, "discovery"};
				return false;
			}
		}

		// 2. Attempt cross-edit discovery skip if a previous credential is supplied.
		if (PreviousCredential != nullptr)
		{
			const auto Decision = CanSkipDeclarationDiscovery(Plan, *PreviousCredential,
			    bool(Hooks.VerifyFormalBindingBeforeCommit));
			Result.SkipStatus = Decision.Status;
			Result.SkipReason = Decision.Reason;

			if (Decision.Status == EDeclarationDiscoverySkipStatus::Cancelled ||
			    Decision.Status == EDeclarationDiscoverySkipStatus::Error)
			{
				Error = Decision.Diagnostic;
				return false;
			}

			if (Decision.Status == EDeclarationDiscoverySkipStatus::CanSkip)
			{
				FPreCommitVerifyCallback PreCommit = [&](const std::string&, const std::string& CurrentFormalDigest,
				                                         std::string& OutMismatchReason)
				{
					if (CurrentFormalDigest.empty())
					{
						OutMismatchReason = "missing-current-formal-reflection-digest";
						return false;
					}
					if (!Decision.ExpectedFormalReflectionDigest.empty() &&
					    CurrentFormalDigest != Decision.ExpectedFormalReflectionDigest)
					{
						OutMismatchReason = "formal-reflection-projection-mismatch";
						return false;
					}
					if (Decision.ExpectedFormalReflectionDigest.empty() &&
					    CurrentFormalDigest != Decision.ExpectedDiscoveryReflectionDigest)
					{
						OutMismatchReason = "discovery-reflection-projection-mismatch";
						return false;
					}
					return Hooks.VerifyFormalBindingBeforeCommit(
					    CurrentFormalDigest,
					    Decision.ExpectedDiscoveryReflectionDigest,
					    Decision.ExpectedFormalReflectionDigest,
					    Decision.ExpectedFormalBindingContractDigest,
					    OutMismatchReason);
				};

				bool bExecCancelled = false;
				std::optional<FCompileInputSnapshot> PrimaryRawSnapshot;
				bool bPrimaryOutsideScan = false;
				++Result.FormalBuildCalls;
				const bool bCandidateOk = ExecuteInternal(*Plan.Impl, Result.Build, Error, &PreCommit,
				    &bExecCancelled, &PrimaryRawSnapshot, &bPrimaryOutsideScan);
				if (bCandidateOk)
				{
					Result.bSkippedDiscovery = true;
					// Refresh credential with current plan identity and updated pure-script baseline.
					auto Updated = *PreviousCredential;
					Updated.InputIdentity = Plan.GetIdentity();
					if (!Result.Build.Targets.empty() && !Result.Build.Targets.front().ReflectionProjectionDigest.empty())
					{
						Updated.FormalReflectionDigest = Result.Build.Targets.front().ReflectionProjectionDigest;
					}
					if (PrimaryRawSnapshot && PrimaryRawSnapshot->HasGenerationPhaseProof() && !bPrimaryOutsideScan)
					{
						Updated.PhysicalInputs = *PrimaryRawSnapshot;
						Updated.BaselineScriptSources.clear();
						Updated.BaselinePreprocessedSources.clear();
						const auto& P = *Plan.Impl;
						const auto& TargetJson = P.Targets.at(P.Order.front());
						for (const auto& File : Updated.PhysicalInputs->Files)
						{
							if (File.PurposeMask != CompileInputPurposeMask(ECompileInputPurpose::ScriptSource))
							{
								continue;
							}
							const std::string RawText = Read(PathUtil::FromUtf8(File.PhysicalPath), P.Request.Limits);
							std::string PrepText, PrepReason;
							if (PreprocessScriptForDiscoveryScreening(RawText, File.PhysicalPath, P, TargetJson,
							        PrepText, PrepReason))
							{
								Updated.BaselineScriptSources.emplace(File.PhysicalPath, RawText);
								Updated.BaselinePreprocessedSources.emplace(File.PhysicalPath, std::move(PrepText));
							}
						}
					}
					Result.UpdatedCredential = std::move(Updated);
					return true;
				}

				// Cancellation and real compile/build errors NEVER retry!
				if (bExecCancelled || Error.Code != "discovery-binding-mismatch")
				{
					return false;
				}

				// Pre-commit reflection or binding contract mismatch: discard candidate and perform
				// AT MOST ONE bounded retry of full discovery + formal build on the same valid input!
				Result.bRetriedFullDiscovery = true;
				Result.RetryReason = Error.Message;
				GDiscoveryRetries.fetch_add(1, std::memory_order_relaxed);
				Result.Build = {};
				Error = {};
				return RunFullDiscoveryAndFormalBuild(Plan, true);
			}
		}

		// 3. Normal full discovery + formal build path.
		return RunFullDiscoveryAndFormalBuild(Plan, false);
	}

	namespace Detail
	{
		FBuildExecutionStatistics GetBuildExecutionStatistics() noexcept
		{
			return {
			    GDefaultModulePackageWrites.load(std::memory_order_relaxed),
			    GCustomModulePackageWrites.load(std::memory_order_relaxed),
			    GCustomWriterPackagePreValidations.load(std::memory_order_relaxed),
			    GProgramEntryReuses.load(std::memory_order_relaxed),
			    GArchiveAssemblies.load(std::memory_order_relaxed),
			    GApplicationMemoryOpens.load(std::memory_order_relaxed),
			    GApplicationMemoryPrepares.load(std::memory_order_relaxed),
			    GApplicationFileOpens.load(std::memory_order_relaxed),
			    GApplicationFilePrepares.load(std::memory_order_relaxed),
			};
		}

		FDeclarationDiscoveryStatistics GetDeclarationDiscoveryStatistics() noexcept
		{
			return {
			    GFullDiscoveryCalls.load(std::memory_order_relaxed),
			    GDiscoverySkipChecks.load(std::memory_order_relaxed),
			    GDiscoverySkipHits.load(std::memory_order_relaxed),
			    GDiscoverySkipRejects.load(std::memory_order_relaxed),
			    GDiscoveryRetries.load(std::memory_order_relaxed),
			    GDiscoveryPreCommitMismatches.load(std::memory_order_relaxed),
			};
		}
	}
}
