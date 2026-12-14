// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptRename.h"

#include "VeroScriptAnalyzer.h"
#include "Internal/VeroScriptOperatorLex.h"
#include "Internal/VeroScriptDocumentSymbols.h"
#include "Internal/VeroScriptReferences.h"
#include "Internal/VeroScriptStandardNamespaceMetadata.h"
#include "Internal/VeroScriptSymbolQuery.h"
#include "Internal/VeroScriptSourceFormats.h"
#include "Internal/VeroScriptSourceQuerySession.h"
#include "Internal/VeroScriptTypeHierarchy.h"
#include "VeroScriptDiagnosticUtil.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptLexer.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptOverlayUtil.h"
#include "VeroScriptPath.h"
#include "VeroScriptTypes.h"
#include "ModuleSupport/VeroScriptPhysicalImportOverlay.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace VeroScript::Tooling
{
	namespace
	{
		std::string NormalizePathKey(std::string Path)
		{
			return VeroScript::PathUtil::Normalize(std::move(Path));
		}

		bool SameDocumentPath(const std::string& Left, const std::string& Right)
		{
			return VeroScript::PathUtil::Equal(Left, Right);
		}

		FDiagnostic MakeDiagnostic(
			const VeroScript::FScriptError& Error,
			const std::string_view FallbackFileLabel)
		{
			return ToToolingDiagnostic(Error, FallbackFileLabel, "rename failed");
		}

		bool IsValidIdentifierToken(const std::string_view Name)
		{
			if (Name.empty())
			{
				return false;
			}
			VeroScript::VeroScriptLexer Lexer(Name, "<rename-name>");
			const std::vector<VeroScript::FToken>& Tokens = Lexer.Tokenize();
			if (Lexer.HasError() || Tokens.size() < 2)
			{
				return false;
			}
			if (Tokens[0].Kind == VeroScript::ETokenKind::Keyword
				|| Tokens[0].Kind == VeroScript::ETokenKind::BooleanLiteral
				|| Tokens[0].Kind == VeroScript::ETokenKind::NullptrLiteral)
			{
				return false;
			}
			if (Tokens[0].Kind != VeroScript::ETokenKind::Identifier
				|| Tokens[0].Lexeme != Name)
			{
				return false;
			}
			return Tokens[1].Kind == VeroScript::ETokenKind::EndOfFile;
		}

		std::string NormalizeContainer(const std::string& ContainerName)
		{
			return Detail::StripGenericArgs(ContainerName);
		}

		bool SameDefinition(
			const Detail::FSymbolQueryHit& Left,
			const Detail::FSymbolQueryHit& Right)
		{
			if (Detail::StripGenericArgs(Left.Name) != Detail::StripGenericArgs(Right.Name))
			{
				return false;
			}
			if (Left.DefLine != Right.DefLine
				|| Left.DefColumn != Right.DefColumn
				|| Left.Kind != Right.Kind)
			{
				return false;
			}
			if (NormalizeContainer(Left.ContainerName) != NormalizeContainer(Right.ContainerName))
			{
				return false;
			}
			if (!Left.FileLabel.empty() && !Right.FileLabel.empty()
				&& !SameDocumentPath(Left.FileLabel, Right.FileLabel))
			{
				return false;
			}
			return true;
		}

		bool ResolvesToTarget(
			const Detail::FSymbolQueryResult& Query,
			const Detail::FSymbolQueryHit& Target)
		{
			if (!Query.bSuccess || !Query.bHasToken || Query.Definitions.empty())
			{
				return false;
			}
			for (const Detail::FSymbolQueryHit& Hit : Query.Definitions)
			{
				if (SameDefinition(Hit, Target))
				{
					return true;
				}
			}
			return false;
		}

		bool HasEntryMemberHomonym(
			const std::string_view Source,
			const std::string_view FileLabel,
			const std::string_view Name,
			const FRenameOptions& Options)
		{
			Detail::FDocumentSymbolOptions SymbolOptions;
			SymbolOptions.ImportPaths = Options.ImportPaths;
			SymbolOptions.StdlibSearchPaths = Options.StdlibSearchPaths;
			SymbolOptions.ImplicitImportPaths = Options.ImplicitImportPaths;
			SymbolOptions.bAllowCircularImports = Options.bAllowCircularImports;
			SymbolOptions.bAllowProjectWideAccess = Options.bAllowProjectWideAccess;
			SymbolOptions.Defines = Options.Defines;
			SymbolOptions.PredefinedMacros = Options.PredefinedMacros;
			SymbolOptions.SourceOverlays = ToEngineOverlays(Options.SourceOverlays);
			SymbolOptions.Bindings = Options.Bindings;
			SymbolOptions.AnnotationProcessing = Options.AnnotationProcessing;
			SymbolOptions.CompileProcessing = Options.CompileProcessing;
			SymbolOptions.ScriptCompileExtensions = Options.ScriptCompileExtensions;
			SymbolOptions.ModuleEnvironment = Options.ModuleEnvironment;
			const Detail::FDocumentSymbolResult Symbols =
				Detail::VeroScriptDocumentSymbols::CollectFromSource(
					Source, FileLabel, SymbolOptions);
			if (!Symbols.bSuccess)
			{
				return false;
			}
			for (const Detail::FDocumentSymbol& Type : Symbols.Symbols)
			{
				if (Type.Kind != Detail::EDocumentSymbolKind::Class
					&& Type.Kind != Detail::EDocumentSymbolKind::Struct
					&& Type.Kind != Detail::EDocumentSymbolKind::Interface)
				{
					continue;
				}
				for (const Detail::FDocumentSymbol& Member : Type.Children)
				{
					if (Member.Kind == Detail::EDocumentSymbolKind::Field
						&& Detail::StripGenericArgs(Member.Name) == Name)
					{
						return true;
					}
				}
			}
			return false;
		}

		bool IsTypeSymbolKind(const Detail::EDocumentSymbolKind Kind)
		{
			return Kind == Detail::EDocumentSymbolKind::Class
				|| Kind == Detail::EDocumentSymbolKind::Struct
				|| Kind == Detail::EDocumentSymbolKind::Interface;
		}

		/**
		 * Type queries also match same-named Constructor children in the outline tree.
		 * Collapse those so Rename can target the type (and rewrite ctor / dtor name tokens).
		 */
		bool TryPickTypeRenameTarget(
			const std::vector<Detail::FSymbolQueryHit>& Definitions,
			Detail::FSymbolQueryHit& OutTarget)
		{
			const Detail::FSymbolQueryHit* TypeHit = nullptr;
			for (const Detail::FSymbolQueryHit& Hit : Definitions)
			{
				if (!IsTypeSymbolKind(Hit.Kind))
				{
					continue;
				}
				if (TypeHit && !SameDefinition(*TypeHit, Hit))
				{
					return false;
				}
				TypeHit = &Hit;
			}
			if (!TypeHit)
			{
				return false;
			}
			const std::string TypeName = Detail::StripGenericArgs(TypeHit->Name);
			for (const Detail::FSymbolQueryHit& Hit : Definitions)
			{
				if (IsTypeSymbolKind(Hit.Kind))
				{
					continue;
				}
				if (Hit.Kind == Detail::EDocumentSymbolKind::Constructor
					&& Detail::StripGenericArgs(Hit.Name) == TypeName
					&& (NormalizeContainer(Hit.ContainerName) == TypeName
						|| Hit.ContainerName.empty()))
				{
					continue;
				}
				return false;
			}
			OutTarget = *TypeHit;
			return true;
		}

		// Type rename: accept `~Type` destructor name tokens that embed the type identifier.
		bool IsDestructorNameOfTypeTarget(
			const Detail::FSymbolQueryResult& Query,
			const Detail::FSymbolQueryHit& Target,
			const std::string_view TypeName)
		{
			if (!Query.bSuccess || !Query.bHasToken || Query.Definitions.empty()
				|| !IsTypeSymbolKind(Target.Kind)
				|| Detail::StripGenericArgs(Target.Name) != TypeName
				|| !Detail::IsDestructorTokenForTypeName(Query.TokenText, TypeName))
			{
				return false;
			}
			for (const Detail::FSymbolQueryHit& Hit : Query.Definitions)
			{
				if (Hit.Name != Query.TokenText)
				{
					continue;
				}
				const std::string Container = NormalizeContainer(Hit.ContainerName);
				if (!Container.empty() && Container != TypeName)
				{
					continue;
				}
				if (!Hit.FileLabel.empty() && !Target.FileLabel.empty()
					&& !SameDocumentPath(Hit.FileLabel, Target.FileLabel))
				{
					continue;
				}
				return true;
			}
			return false;
		}

		// Type rename: accept constructor-decl tokens that resolve to `Type.Type(...)`.
		bool IsConstructorOfTypeTarget(
			const Detail::FSymbolQueryResult& Query,
			const Detail::FSymbolQueryHit& Target,
			const std::string_view TypeName)
		{
			if (!Query.bSuccess || !Query.bHasToken || Query.Definitions.empty()
				|| !IsTypeSymbolKind(Target.Kind)
				|| Detail::StripGenericArgs(Target.Name) != TypeName
				|| Query.TokenText != TypeName)
			{
				return false;
			}
			for (const Detail::FSymbolQueryHit& Hit : Query.Definitions)
			{
				if (Hit.Kind != Detail::EDocumentSymbolKind::Constructor
					|| Detail::StripGenericArgs(Hit.Name) != TypeName)
				{
					continue;
				}
				const std::string Container = NormalizeContainer(Hit.ContainerName);
				if (!Container.empty() && Container != TypeName)
				{
					continue;
				}
				if (!Hit.FileLabel.empty() && !Target.FileLabel.empty()
					&& !SameDocumentPath(Hit.FileLabel, Target.FileLabel))
				{
					continue;
				}
				return true;
			}
			return false;
		}

		std::string EditKey(
			const std::string& FileLabel,
			const std::uint32_t Line,
			const std::uint32_t Column)
		{
			return NormalizePathKey(FileLabel) + '#' + std::to_string(Line) + '#'
				+ std::to_string(Column);
		}

		bool TryGetSourceForPath(
			const std::string& Path,
			const std::string_view CaretSource,
			const std::string_view CaretFileLabel,
			const FRenameOptions& Options,
			std::string& OutSource)
		{
			if (SameDocumentPath(Path, std::string(CaretFileLabel)))
			{
				OutSource.assign(CaretSource.data(), CaretSource.size());
				return true;
			}
			for (auto I = Options.SourceOverlays.rbegin(); I != Options.SourceOverlays.rend(); ++I)
			{
				const auto& Overlay = *I;
				if (SameDocumentPath(Overlay.Path, Path))
				{
					OutSource = Overlay.Source;
					return true;
				}
			}
			if (const auto* Draft = FPhysicalImportOverlayScope::Find(Path, Options.ModuleEnvironment.get()))
			{
				OutSource = Draft->Source;
				return true;
			}
			std::ifstream Input(
				PathUtil::FromUtf8(NormalizePathKey(Path)),
				std::ios::binary);
			if (!Input)
			{
				return false;
			}
			std::ostringstream Buffer;
			Buffer << Input.rdbuf();
			OutSource = Buffer.str();
			return true;
		}

		FRenameResult Refuse(
			const std::string& Reason,
			const std::string& OldName = {},
			std::vector<FDiagnostic> Diagnostics = {})
		{
			FRenameResult Result;
			Result.bSuccess = true;
			Result.bCanRename = false;
			Result.Reason = Reason;
			Result.OldName = OldName;
			Result.Diagnostics = std::move(Diagnostics);
			return Result;
		}

		FAnalyzeOptions ToAnalyzeOptions(const FRenameOptions& Options)
		{
			FAnalyzeOptions Out;
			Out.ImportPaths = Options.ImportPaths;
			Out.StdlibSearchPaths = Options.StdlibSearchPaths;
			Out.ImplicitImportPaths = Options.ImplicitImportPaths;
			Out.bAllowCircularImports = Options.bAllowCircularImports;
			Out.bAllowProjectWideAccess = Options.bAllowProjectWideAccess;
			Out.Defines = Options.Defines;
			Out.PredefinedMacros = Options.PredefinedMacros;
			Out.SourceOverlays = Options.SourceOverlays;
			Out.Bindings = Options.Bindings;
			Out.AnnotationProcessing = Options.AnnotationProcessing;
			Out.CompileProcessing = Options.CompileProcessing;
			Out.ScriptCompileExtensions = Options.ScriptCompileExtensions;
			Out.ModuleEnvironment = Options.ModuleEnvironment;
			return Out;
		}

		std::string FormatConflictLocation(
			const std::string_view FileLabel,
			const std::uint32_t Line,
			const std::uint32_t Column)
		{
			std::string Out(FileLabel.empty() ? "<source>" : FileLabel);
			Out += ':';
			Out += std::to_string(Line);
			Out += ':';
			Out += std::to_string(Column);
			return Out;
		}

		FDiagnostic MakeConflictDiagnostic(
			const std::string_view FileLabel,
			const std::uint32_t Line,
			const std::uint32_t Column,
			const std::uint32_t EndColumn,
			const std::string& Message)
		{
			FDiagnostic Diag;
			Diag.Severity = EDiagnosticSeverity::Error;
			Diag.FileLabel = std::string(FileLabel);
			Diag.Range.StartLine = Line;
			Diag.Range.StartColumn = Column;
			Diag.Range.EndLine = Line;
			Diag.Range.EndColumn = EndColumn > Column ? EndColumn : Column + 1u;
			Diag.Message = Message;
			return Diag;
		}

		bool LineColumnToOffset(
			const std::string_view Text,
			const std::uint32_t TargetLine,
			const std::uint32_t TargetColumn,
			std::size_t& OutOffset)
		{
			if (TargetLine == 0 || TargetColumn == 0)
			{
				return false;
			}
			std::uint32_t Line = 1;
			std::uint32_t Column = 1;
			for (std::size_t Index = 0; Index < Text.size(); ++Index)
			{
				if (Line == TargetLine && Column == TargetColumn)
				{
					OutOffset = Index;
					return true;
				}
				if (Text[Index] == '\n')
				{
					if (Line == TargetLine)
					{
						return false;
					}
					++Line;
					Column = 1;
				}
				else
				{
					++Column;
				}
			}
			if (Line == TargetLine && Column == TargetColumn)
			{
				OutOffset = Text.size();
				return true;
			}
			return false;
		}

		struct FAffectedRenameFile
		{
			std::string Key;
			std::string FileLabel;
			std::string OriginalSource;
			std::string PostSource;
			std::vector<FTextEdit> AscendingEdits;
		};

		std::uint32_t MapColumnToPost(
			const std::unordered_map<std::string, FAffectedRenameFile>& FilesByKey,
			const std::string& FileLabel,
			const std::uint32_t Line,
			const std::uint32_t Column)
		{
			const std::string Key = PathUtil::IdentityKey(NormalizePathKey(FileLabel));
			const auto It = FilesByKey.find(Key);
			if (It == FilesByKey.end())
			{
				return Column;
			}
			std::int64_t Delta = 0;
			for (const FTextEdit& Edit : It->second.AscendingEdits)
			{
				if (Edit.Range.StartLine != Line)
				{
					continue;
				}
				if (Edit.Range.StartColumn < Column)
				{
					Delta += static_cast<std::int64_t>(Edit.NewText.size())
						- static_cast<std::int64_t>(Edit.Range.EndColumn - Edit.Range.StartColumn);
				}
			}
			const std::int64_t Mapped = static_cast<std::int64_t>(Column) + Delta;
			return Mapped > 0 ? static_cast<std::uint32_t>(Mapped) : 1u;
		}

		bool SameMappedDefinition(
			const Detail::FSymbolQueryHit& PreDef,
			const Detail::FSymbolQueryHit& PostDef,
			const std::unordered_map<std::string, FAffectedRenameFile>& FilesByKey)
		{
			if (PreDef.Kind != PostDef.Kind
				|| Detail::StripGenericArgs(PreDef.Name) != Detail::StripGenericArgs(PostDef.Name)
				|| PreDef.DefLine != PostDef.DefLine)
			{
				return false;
			}
			if (!PreDef.FileLabel.empty() && !PostDef.FileLabel.empty()
				&& !SameDocumentPath(PreDef.FileLabel, PostDef.FileLabel))
			{
				return false;
			}
			const std::uint32_t ExpectedCol = PreDef.FileLabel.empty()
				? PreDef.DefColumn
				: MapColumnToPost(FilesByKey, PreDef.FileLabel, PreDef.DefLine, PreDef.DefColumn);
			return PostDef.DefColumn == ExpectedCol;
		}

		std::string ReplaceAllOccurrences(
			std::string Text,
			const std::string_view From,
			const std::string_view To)
		{
			if (From.empty() || From == To)
			{
				return Text;
			}
			std::size_t Pos = 0;
			while ((Pos = Text.find(From, Pos)) != std::string::npos)
			{
				Text.replace(Pos, From.size(), To);
				Pos += To.size();
			}
			return Text;
		}

		Detail::FSymbolQueryOptions ToQueryOptions(const FRenameOptions& Options);

		std::unique_ptr<FProgram> LoadProgramForOverrideCheck(
			const std::string_view Source,
			const std::string_view FileLabel,
			const FRenameOptions& Options)
		{
			VeroScriptModuleLoader Loader(FileLabel, Options.ModuleEnvironment);
			ApplyModuleLoadingOptions(Loader, Options);
			ApplyDefines(Loader, Options.Defines);
			ApplyPredefinedMacros(Loader, Options.PredefinedMacros);
			ApplyDocumentOverlays(Loader, Options.SourceOverlays);
			std::unique_ptr<FProgram> Program = Loader.LoadSourceModule(Source, FileLabel);
			if (Loader.HasError() || !Program)
			{
				return nullptr;
			}
			return Program;
		}

		struct FOverrideTypeView
		{
			std::string Name;
			std::string ModulePath;
			std::vector<std::string> DirectBases;
			const std::vector<FMethodDecl>* Methods = nullptr;
		};

		std::string NormalizeTypeLookupName(const std::string_view Name)
		{
			std::string Out = Detail::StripGenericArgs(Name);
			std::string Normalized;
			Normalized.reserve(Out.size());
			for (std::size_t Index = 0; Index < Out.size(); ++Index)
			{
				if (Out[Index] == ':' && Index + 1 < Out.size() && Out[Index + 1] == ':')
				{
					Normalized.push_back('.');
					++Index;
				}
				else
				{
					Normalized.push_back(Out[Index]);
				}
			}
			if (!Normalized.empty() && Normalized.front() == '.')
			{
				Normalized.erase(0, 1);
			}
			return Normalized;
		}

		bool MethodSignaturesMatchForOverride(
			const FProgram& Program,
			const FOverrideTypeView& DerivedType,
			const FMethodDecl& DerivedMethod,
			const FOverrideTypeView& BaseType,
			const FMethodDecl& BaseMethod)
		{
			if (DerivedMethod.bIsStatic || BaseMethod.bIsStatic)
			{
				return false;
			}
			if (DerivedMethod.Name != BaseMethod.Name)
			{
				return false;
			}
			if (DerivedMethod.bIsConst != BaseMethod.bIsConst)
			{
				return false;
			}
			if (DerivedMethod.TypeParams.size() != BaseMethod.TypeParams.size())
			{
				return false;
			}
			if (DerivedMethod.Parameters.size() != BaseMethod.Parameters.size())
			{
				return false;
			}
			for (std::size_t Index = 0; Index < DerivedMethod.Parameters.size(); ++Index)
			{
				const std::string DerivedParam = Detail::ResolveDeclarationTypeName(
					Program,
					DerivedType.Name,
					DerivedType.ModulePath,
					Detail::CallableParameterTypeName(DerivedMethod.Parameters[Index]));
				const std::string BaseParam = Detail::ResolveDeclarationTypeName(
					Program,
					BaseType.Name,
					BaseType.ModulePath,
					Detail::CallableParameterTypeName(BaseMethod.Parameters[Index]));
				if (NormalizeTypeLookupName(DerivedParam) != NormalizeTypeLookupName(BaseParam))
				{
					return false;
				}
			}
			return true;
		}

		struct FVirtualOverrideEdge
		{
			std::string DerivedKey;
			std::string BaseKey;
			std::string DerivedFile;
			std::uint32_t DerivedLine = 1;
			std::uint32_t DerivedColumn = 1;
			std::string DerivedOwner;
			std::string BaseOwner;
			std::string MethodName;
		};

		std::map<std::pair<std::string, std::string>, FVirtualOverrideEdge> CollectVirtualOverrideEdges(
			const FProgram& Program,
			const std::unordered_map<std::string, FAffectedRenameFile>* PreColumnMap)
		{
			std::vector<FOverrideTypeView> Types;
			Types.reserve(Program.Classes.size() + Program.Structs.size() + Program.Interfaces.size());
			for (const FClassDecl& Decl : Program.Classes)
			{
				FOverrideTypeView View;
				View.Name = Decl.Name;
				View.ModulePath = Decl.ModulePath;
				View.DirectBases = Decl.BaseTypeNames;
				View.DirectBases.insert(
					View.DirectBases.end(), Decl.InterfaceTypeNames.begin(), Decl.InterfaceTypeNames.end());
				View.Methods = &Decl.Methods;
				Types.push_back(std::move(View));
			}
			for (const FStructDecl& Decl : Program.Structs)
			{
				FOverrideTypeView View;
				View.Name = Decl.Name;
				View.ModulePath = Decl.ModulePath;
				if (!Decl.BaseTypeName.empty())
				{
					View.DirectBases.push_back(Decl.BaseTypeName);
				}
				View.DirectBases.insert(
					View.DirectBases.end(), Decl.InterfaceTypeNames.begin(), Decl.InterfaceTypeNames.end());
				View.Methods = &Decl.Methods;
				Types.push_back(std::move(View));
			}
			for (const FInterfaceDecl& Decl : Program.Interfaces)
			{
				FOverrideTypeView View;
				View.Name = Decl.Name;
				View.ModulePath = Decl.ModulePath;
				View.DirectBases = Decl.BaseInterfaceNames;
				View.Methods = &Decl.Methods;
				Types.push_back(std::move(View));
			}

			std::unordered_map<std::string, std::vector<std::size_t>> IndicesByNormName;
			std::unordered_map<std::string, std::vector<std::size_t>> IndicesByLeaf;
			for (std::size_t Index = 0; Index < Types.size(); ++Index)
			{
				const std::string Norm = NormalizeTypeLookupName(Types[Index].Name);
				IndicesByNormName[Norm].push_back(Index);
				const std::size_t Dot = Norm.rfind('.');
				const std::string Leaf = Dot == std::string::npos ? Norm : Norm.substr(Dot + 1);
				IndicesByLeaf[Leaf].push_back(Index);
			}

			const auto ResolveBaseIndices = [&](const FOverrideTypeView& Owner, const std::string& RawBase) -> std::vector<std::size_t>
			{
				const std::string Resolved = Detail::ResolveDeclarationTypeName(
					Program, Owner.Name, Owner.ModulePath, RawBase);
				const std::string Norm = NormalizeTypeLookupName(Resolved);
				if (const auto It = IndicesByNormName.find(Norm); It != IndicesByNormName.end())
				{
					return It->second;
				}
				const std::string RawNorm = NormalizeTypeLookupName(RawBase);
				if (const auto It = IndicesByNormName.find(RawNorm); It != IndicesByNormName.end())
				{
					return It->second;
				}
				if (const auto It = IndicesByLeaf.find(RawNorm); It != IndicesByLeaf.end())
				{
					return It->second;
				}
				return {};
			};

			const auto MakeMethodIdentity = [&](const FOverrideTypeView& Owner, const FMethodDecl& Method) -> std::string
			{
				const std::string File = Method.Location.FileLabel.empty()
					? Owner.ModulePath
					: std::string(Method.Location.FileLabel);
				const std::string FileKey = PathUtil::IdentityKey(NormalizePathKey(File));
				const std::uint32_t Line = Method.Location.Line;
				const std::uint32_t Col = PreColumnMap
					? MapColumnToPost(*PreColumnMap, File, Line, Method.Location.Column)
					: Method.Location.Column;
				return FileKey + "#" + std::to_string(Line) + "#" + std::to_string(Col);
			};

			std::map<std::pair<std::string, std::string>, FVirtualOverrideEdge> Edges;
			for (std::size_t DerivedIndex = 0; DerivedIndex < Types.size(); ++DerivedIndex)
			{
				const FOverrideTypeView& Derived = Types[DerivedIndex];
				if (!Derived.Methods || Derived.Methods->empty() || Derived.DirectBases.empty())
				{
					continue;
				}
				std::vector<std::size_t> Ancestors;
				std::unordered_set<std::size_t> Visited;
				Visited.insert(DerivedIndex);
				std::vector<std::size_t> Queue;
				for (const std::string& BaseName : Derived.DirectBases)
				{
					for (const std::size_t BaseIdx : ResolveBaseIndices(Derived, BaseName))
					{
						if (Visited.insert(BaseIdx).second)
						{
							Queue.push_back(BaseIdx);
						}
					}
				}
				for (std::size_t Q = 0; Q < Queue.size(); ++Q)
				{
					const std::size_t CurrentIdx = Queue[Q];
					Ancestors.push_back(CurrentIdx);
					for (const std::string& BaseName : Types[CurrentIdx].DirectBases)
					{
						for (const std::size_t NextIdx : ResolveBaseIndices(Types[CurrentIdx], BaseName))
						{
							if (Visited.insert(NextIdx).second)
							{
								Queue.push_back(NextIdx);
							}
						}
					}
				}
				if (Ancestors.empty())
				{
					continue;
				}
				for (const FMethodDecl& Method : *Derived.Methods)
				{
					if (Method.bIsStatic)
					{
						continue;
					}
					const std::string DerivedKey = MakeMethodIdentity(Derived, Method);
					for (const std::size_t AncestorIdx : Ancestors)
					{
						const FOverrideTypeView& Base = Types[AncestorIdx];
						if (!Base.Methods)
						{
							continue;
						}
						for (const FMethodDecl& Candidate : *Base.Methods)
						{
							if (!(Candidate.bVirtual || Candidate.bOverride || Candidate.bPureVirtual))
							{
								continue;
							}
							if (!MethodSignaturesMatchForOverride(Program, Derived, Method, Base, Candidate))
							{
								continue;
							}
							const std::string BaseKey = MakeMethodIdentity(Base, Candidate);
							FVirtualOverrideEdge Edge;
							Edge.DerivedKey = DerivedKey;
							Edge.BaseKey = BaseKey;
							Edge.DerivedFile = Method.Location.FileLabel.empty()
								? Derived.ModulePath
								: std::string(Method.Location.FileLabel);
							Edge.DerivedLine = Method.Location.Line;
							Edge.DerivedColumn = Method.Location.Column;
							Edge.DerivedOwner = Derived.Name;
							Edge.BaseOwner = Base.Name;
							Edge.MethodName = Method.Name;
							Edges.emplace(std::make_pair(DerivedKey, BaseKey), std::move(Edge));
						}
					}
				}
			}
			return Edges;
		}

		bool ValidatePostRenameBindingsAndConflicts(
			const std::string_view EntrySource,
			const std::string_view EntryFileLabel,
			const FRenameOptions& Options,
			const Detail::FSymbolQueryHit& Target,
			const std::string& OldName,
			const std::string_view NewName,
			const std::vector<FTextEdit>& Edits,
			Detail::FSourceQuerySession& PreQueries,
			FRenameResult& OutFailure)
		{
			std::unordered_map<std::string, FAffectedRenameFile> FilesByKey;
			std::vector<std::string> FileOrder;
			for (const FTextEdit& Edit : Edits)
			{
				const std::string Key = PathUtil::IdentityKey(NormalizePathKey(Edit.FileLabel));
				auto [It, bInserted] = FilesByKey.try_emplace(Key);
				if (bInserted)
				{
					It->second.Key = Key;
					It->second.FileLabel = Edit.FileLabel;
					if (!TryGetSourceForPath(
						Edit.FileLabel, EntrySource, EntryFileLabel, Options, It->second.OriginalSource))
					{
						OutFailure = Refuse("cannot read target file for rename validation", OldName);
						return false;
					}
					FileOrder.push_back(Key);
				}
				It->second.AscendingEdits.push_back(Edit);
			}

			for (const std::string& Key : FileOrder)
			{
				FAffectedRenameFile& File = FilesByKey[Key];
				std::sort(
					File.AscendingEdits.begin(),
					File.AscendingEdits.end(),
					[](const FTextEdit& Left, const FTextEdit& Right)
					{
						if (Left.Range.StartLine != Right.Range.StartLine)
						{
							return Left.Range.StartLine < Right.Range.StartLine;
						}
						return Left.Range.StartColumn < Right.Range.StartColumn;
					});

				File.PostSource = File.OriginalSource;
				for (auto It = File.AscendingEdits.rbegin(); It != File.AscendingEdits.rend(); ++It)
				{
					std::size_t StartOffset = 0;
					std::size_t EndOffset = 0;
					if (!LineColumnToOffset(File.PostSource, It->Range.StartLine, It->Range.StartColumn, StartOffset)
						|| !LineColumnToOffset(File.PostSource, It->Range.EndLine, It->Range.EndColumn, EndOffset)
						|| EndOffset < StartOffset)
					{
						OutFailure = Refuse("rename edit range is out of bounds", OldName);
						return false;
					}
					File.PostSource.replace(StartOffset, EndOffset - StartOffset, It->NewText);
				}
			}

			FRenameOptions PostOptions = Options;
			for (const std::string& Key : FileOrder)
			{
				const FAffectedRenameFile& File = FilesByKey[Key];
				bool bUpdated = false;
				for (FDocumentOverlay& Overlay : PostOptions.SourceOverlays)
				{
					if (SameDocumentPath(Overlay.Path, File.FileLabel))
					{
						Overlay.Source = File.PostSource;
						bUpdated = true;
					}
				}
				if (!bUpdated)
				{
					PostOptions.SourceOverlays.push_back(FDocumentOverlay{File.FileLabel, File.PostSource});
				}
			}

			// 1. Validate that applying the rename introduces no new semantic/compilation errors.
			const FAnalyzeOptions PostAnalyzeOptions = ToAnalyzeOptions(PostOptions);
			std::optional<FAnalyzeOptions> PreAnalyzeOptions;
			for (const std::string& Key : FileOrder)
			{
				const FAffectedRenameFile& File = FilesByKey[Key];
				const FAnalyzeResult PostAnalyze = VeroScriptAnalyzer::AnalyzeSource(
					File.PostSource, File.FileLabel, PostAnalyzeOptions);
				if (PostAnalyze.bSuccess)
				{
					continue;
				}
				if (!PreAnalyzeOptions)
				{
					PreAnalyzeOptions = ToAnalyzeOptions(Options);
				}
				const FAnalyzeResult PreAnalyze = VeroScriptAnalyzer::AnalyzeSource(
					File.OriginalSource, File.FileLabel, *PreAnalyzeOptions);

				std::unordered_set<std::string> PreErrorKeys;
				std::size_t PreErrorCount = 0;
				for (const FDiagnostic& Diag : PreAnalyze.Diagnostics)
				{
					if (Diag.Severity != EDiagnosticSeverity::Error)
					{
						continue;
					}
					++PreErrorCount;
					const std::string Prefix = PathUtil::IdentityKey(NormalizePathKey(Diag.FileLabel))
						+ '#' + std::to_string(Diag.Range.StartLine) + '#';
					PreErrorKeys.insert(Prefix + Diag.Message);
					PreErrorKeys.insert(Prefix + ReplaceAllOccurrences(Diag.Message, OldName, NewName));
				}

				const FDiagnostic* ConflictDiag = nullptr;
				std::size_t PostErrorCount = 0;
				for (const FDiagnostic& Diag : PostAnalyze.Diagnostics)
				{
					if (Diag.Severity != EDiagnosticSeverity::Error)
					{
						continue;
					}
					++PostErrorCount;
					const std::string DiagKey = PathUtil::IdentityKey(NormalizePathKey(Diag.FileLabel))
						+ '#' + std::to_string(Diag.Range.StartLine)
						+ '#' + Diag.Message;
					if (!ConflictDiag && (PreAnalyze.bSuccess || !PreErrorKeys.count(DiagKey)))
					{
						ConflictDiag = &Diag;
					}
				}

				if (PreAnalyze.bSuccess || ConflictDiag || PostErrorCount > PreErrorCount)
				{
					const FDiagnostic& Chosen = ConflictDiag
						? *ConflictDiag
						: (!PostAnalyze.Diagnostics.empty()
							? PostAnalyze.Diagnostics.front()
							: MakeConflictDiagnostic(File.FileLabel, 1, 1, 2, "rename introduces a compilation error"));
					const std::string Reason = "rename conflict at "
						+ FormatConflictLocation(Chosen.FileLabel, Chosen.Range.StartLine, Chosen.Range.StartColumn)
						+ ": " + Chosen.Message;
					OutFailure = Refuse(Reason, OldName, {Chosen});
					return false;
				}
			}

			// 2. Validate that every edited occurrence still resolves to the renamed target declaration.
			Detail::FSymbolQueryHit ExpectedTarget = Target;
			const std::string StrippedTargetName = Detail::StripGenericArgs(ExpectedTarget.Name);
			if (StrippedTargetName == OldName)
			{
				ExpectedTarget.Name.replace(0, OldName.size(), NewName);
			}
			else if (StrippedTargetName.size() > OldName.size() + 2
				&& StrippedTargetName.compare(
					StrippedTargetName.size() - OldName.size(), OldName.size(), OldName) == 0
				&& StrippedTargetName.compare(
					StrippedTargetName.size() - OldName.size() - 2, 2, "::") == 0)
			{
				ExpectedTarget.Name.replace(
					StrippedTargetName.size() - OldName.size(), OldName.size(), NewName);
			}
			else if (StrippedTargetName.size() > OldName.size() + 1
				&& StrippedTargetName.compare(
					StrippedTargetName.size() - OldName.size(), OldName.size(), OldName) == 0
				&& StrippedTargetName[StrippedTargetName.size() - OldName.size() - 1] == '.')
			{
				ExpectedTarget.Name.replace(
					StrippedTargetName.size() - OldName.size(), OldName.size(), NewName);
			}
			else
			{
				ExpectedTarget.Name = std::string(NewName);
			}
			if (!ExpectedTarget.FileLabel.empty())
			{
				ExpectedTarget.DefColumn = MapColumnToPost(
					FilesByKey, ExpectedTarget.FileLabel, ExpectedTarget.DefLine, ExpectedTarget.DefColumn);
			}

			const bool bCallableTarget = Target.Kind == Detail::EDocumentSymbolKind::Function
				|| Target.Kind == Detail::EDocumentSymbolKind::Method;
			const bool bTypeTarget = IsTypeSymbolKind(Target.Kind);
			const Detail::FSymbolQueryOptions PostQueryOptions = ToQueryOptions(PostOptions);
			Detail::FSourceQuerySession PostQueries(PostQueryOptions);

			for (const std::string& Key : FileOrder)
			{
				const FAffectedRenameFile& File = FilesByKey[Key];
				for (const FTextEdit& Edit : File.AscendingEdits)
				{
					const std::uint32_t PostCol = MapColumnToPost(
						FilesByKey, File.FileLabel, Edit.Range.StartLine, Edit.Range.StartColumn);
					const Detail::FSymbolQueryResult PostQuery = PostQueries.QueryAtSource(
						File.PostSource,
						Detail::FTextPosition{Edit.Range.StartLine, PostCol},
						File.FileLabel);

					const bool bMatchesExpected =
						ResolvesToTarget(PostQuery, ExpectedTarget)
						|| IsConstructorOfTypeTarget(PostQuery, ExpectedTarget, NewName)
						|| IsDestructorNameOfTypeTarget(PostQuery, ExpectedTarget, NewName);
					if (!bMatchesExpected)
					{
						const std::string Msg = "renamed occurrence would bind to a different declaration or become invalid";
						const std::string Reason = "rename conflict at "
							+ FormatConflictLocation(File.FileLabel, Edit.Range.StartLine, Edit.Range.StartColumn)
							+ ": " + Msg;
						OutFailure = Refuse(
							Reason,
							OldName,
							{MakeConflictDiagnostic(
								File.FileLabel,
								Edit.Range.StartLine,
								Edit.Range.StartColumn,
								Edit.Range.EndColumn,
								Msg)});
						return false;
					}
					if (!bCallableTarget && !bTypeTarget && PostQuery.Definitions.size() > 1)
					{
						for (const Detail::FSymbolQueryHit& Hit : PostQuery.Definitions)
						{
							if (!SameDefinition(Hit, ExpectedTarget))
							{
								const std::string Msg = "renamed occurrence would become ambiguous with an existing declaration";
								const std::string Reason = "rename conflict at "
									+ FormatConflictLocation(File.FileLabel, Edit.Range.StartLine, Edit.Range.StartColumn)
									+ ": " + Msg;
								OutFailure = Refuse(
									Reason,
									OldName,
									{MakeConflictDiagnostic(
										File.FileLabel,
										Edit.Range.StartLine,
										Edit.Range.StartColumn,
										Edit.Range.EndColumn,
										Msg)});
								return false;
							}
						}
					}
				}
			}

			// 3. Validate that pre-existing unedited occurrences of NewName keep their original bindings
			//    (detecting reverse shadowing / capture and overload hijacking).
			for (const std::string& Key : FileOrder)
			{
				const FAffectedRenameFile& File = FilesByKey[Key];
				VeroScript::VeroScriptLexer Lexer(File.OriginalSource, File.FileLabel);
				const std::vector<VeroScript::FToken>& Tokens = Lexer.Tokenize();
				for (const VeroScript::FToken& Token : Tokens)
				{
					if (Token.Kind != VeroScript::ETokenKind::Identifier || Token.Lexeme != NewName)
					{
						continue;
					}
					const std::uint32_t Line = Token.Location.Line;
					const std::uint32_t Col = Token.Location.Column;
					const Detail::FSymbolQueryResult PreHit = PreQueries.QueryAtSource(
						File.OriginalSource, Detail::FTextPosition{Line, Col}, File.FileLabel);
					if (!PreHit.bSuccess || !PreHit.bHasToken || PreHit.Definitions.empty())
					{
						continue;
					}
					const std::uint32_t PostCol = MapColumnToPost(FilesByKey, File.FileLabel, Line, Col);
					const Detail::FSymbolQueryResult PostHit = PostQueries.QueryAtSource(
						File.PostSource, Detail::FTextPosition{Line, PostCol}, File.FileLabel);

					bool bAllPrePreserved = PostHit.bSuccess && PostHit.bHasToken && !PostHit.Definitions.empty();
					if (bAllPrePreserved)
					{
						for (const Detail::FSymbolQueryHit& PreDef : PreHit.Definitions)
						{
							bool bFound = false;
							for (const Detail::FSymbolQueryHit& PostDef : PostHit.Definitions)
							{
								if (SameMappedDefinition(PreDef, PostDef, FilesByKey))
								{
									bFound = true;
									break;
								}
							}
							if (!bFound)
							{
								bAllPrePreserved = false;
								break;
							}
						}
					}

					const bool bCapturedByTarget = !bCallableTarget
						&& !ResolvesToTarget(PreHit, Target)
						&& ResolvesToTarget(PostHit, ExpectedTarget);

					if (!bAllPrePreserved || bCapturedByTarget)
					{
						const std::string Msg = "existing reference to '" + std::string(NewName)
							+ "' would be shadowed or rebound by this rename";
						const std::string Reason = "rename conflict at "
							+ FormatConflictLocation(File.FileLabel, Line, Col)
							+ ": " + Msg;
						OutFailure = Refuse(
							Reason,
							OldName,
							{MakeConflictDiagnostic(
								File.FileLabel,
								Line,
								Col,
								Col + static_cast<std::uint32_t>(NewName.size()),
								Msg)});
						return false;
					}
				}
			}

			// 4. Validate that virtual method override relationships are preserved
			//    (detecting both broken overrides and newly introduced overrides).
			if (Target.Kind == Detail::EDocumentSymbolKind::Method)
			{
				struct FOverrideCheckFile
				{
					std::string FileLabel;
					std::string PreSource;
					std::string PostSource;
					bool bRequired = false;
				};
				std::vector<FOverrideCheckFile> CheckFiles;
				std::unordered_set<std::string> SeenCheckKeys;
				for (const std::string& Key : FileOrder)
				{
					const FAffectedRenameFile& File = FilesByKey[Key];
					if (SeenCheckKeys.insert(Key).second)
					{
						CheckFiles.push_back(FOverrideCheckFile{
							File.FileLabel,
							File.OriginalSource,
							File.PostSource,
							true});
					}
				}
				const std::string EntryKey = PathUtil::IdentityKey(NormalizePathKey(std::string(EntryFileLabel)));
				if (SeenCheckKeys.insert(EntryKey).second)
				{
					CheckFiles.push_back(FOverrideCheckFile{
						std::string(EntryFileLabel),
						std::string(EntrySource),
						std::string(EntrySource),
						true});
				}
				for (const FDocumentOverlay* Overlay : EffectiveSourceOverlayViews(Options.SourceOverlays))
				{
					const std::string OverlayKey = PathUtil::IdentityKey(NormalizePathKey(Overlay->Path));
					if (SeenCheckKeys.insert(OverlayKey).second)
					{
						CheckFiles.push_back(FOverrideCheckFile{
							Overlay->Path,
							Overlay->Source,
							Overlay->Source,
							false});
					}
				}

				for (const FOverrideCheckFile& CheckFile : CheckFiles)
				{
					std::unique_ptr<FProgram> PreProgram =
						LoadProgramForOverrideCheck(CheckFile.PreSource, CheckFile.FileLabel, Options);
					if (!PreProgram)
					{
						if (CheckFile.bRequired)
						{
							OutFailure = Refuse(
								"cannot verify virtual method override relationships before rename",
								OldName);
							return false;
						}
						continue;
					}
					std::unique_ptr<FProgram> PostProgram =
						LoadProgramForOverrideCheck(CheckFile.PostSource, CheckFile.FileLabel, PostOptions);
					if (!PostProgram)
					{
						OutFailure = Refuse(
							"cannot verify virtual method override relationships after rename",
							OldName);
						return false;
					}
					const auto PreEdges = CollectVirtualOverrideEdges(*PreProgram, &FilesByKey);
					const auto PostEdges = CollectVirtualOverrideEdges(*PostProgram, nullptr);

					for (const auto& [EdgeKey, Edge] : PreEdges)
					{
						if (PostEdges.find(EdgeKey) == PostEdges.end())
						{
							const std::string Msg = "rename would break virtual override between '"
								+ Edge.DerivedOwner + "." + Edge.MethodName + "' and '"
								+ Edge.BaseOwner + "." + Edge.MethodName + "'";
							const std::string Reason = "rename conflict at "
								+ FormatConflictLocation(Edge.DerivedFile, Edge.DerivedLine, Edge.DerivedColumn)
								+ ": " + Msg;
							OutFailure = Refuse(
								Reason,
								OldName,
								{MakeConflictDiagnostic(
									Edge.DerivedFile,
									Edge.DerivedLine,
									Edge.DerivedColumn,
									Edge.DerivedColumn + static_cast<std::uint32_t>(OldName.size()),
									Msg)});
							return false;
						}
					}
					for (const auto& [EdgeKey, Edge] : PostEdges)
					{
						if (PreEdges.find(EdgeKey) == PreEdges.end())
						{
							const std::string Msg = "rename would introduce a new virtual override between '"
								+ Edge.DerivedOwner + "." + Edge.MethodName + "' and '"
								+ Edge.BaseOwner + "." + Edge.MethodName + "'";
							const std::string Reason = "rename conflict at "
								+ FormatConflictLocation(Edge.DerivedFile, Edge.DerivedLine, Edge.DerivedColumn)
								+ ": " + Msg;
							OutFailure = Refuse(
								Reason,
								OldName,
								{MakeConflictDiagnostic(
									Edge.DerivedFile,
									Edge.DerivedLine,
									Edge.DerivedColumn,
									Edge.DerivedColumn + static_cast<std::uint32_t>(NewName.size()),
									Msg)});
							return false;
						}
					}
				}
			}

			return true;
		}

		Detail::FSymbolQueryOptions ToQueryOptions(const FRenameOptions& Options)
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

		Detail::FReferencesOptions ToRefsOptions(const FRenameOptions& Options)
		{
			Detail::FReferencesOptions Out;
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

		struct FResolvedRenameTarget
		{
			Detail::FSymbolQueryResult Query;
			Detail::FSymbolQueryHit Target;
			bool bPhysicalDraftDefinition = false;
		};

		bool TryResolveRenameTarget(
			const std::string_view Source,
			const FTextPosition Position,
			const std::string_view FileLabel,
			const FRenameOptions& Options,
			FResolvedRenameTarget& OutResolved,
			FRenameResult& OutFailure)
		{
			const Detail::FTextPosition EnginePosition{Position.Line, Position.Column};
			OutResolved.Query = Detail::VeroScriptSymbolQuery::QueryAtSource(
				Source,
				EnginePosition,
				FileLabel,
				ToQueryOptions(Options));
			if (!OutResolved.Query.bSuccess)
			{
				AppendToolingDiagnostics(
					OutFailure.Diagnostics,
					OutResolved.Query.Error,
					OutResolved.Query.Diagnostics,
					FileLabel,
					"rename failed");
				return false;
			}
			if (!OutResolved.Query.bHasToken || OutResolved.Query.TokenText.empty())
			{
				OutFailure = Refuse("no identifier under caret");
				return false;
			}
			if (Detail::IsOperatorMethodName(OutResolved.Query.TokenText))
			{
				OutFailure = Refuse("operator overloads cannot be renamed", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Query.TokenText.size() >= 2
				&& OutResolved.Query.TokenText.front() == '~')
			{
				OutFailure = Refuse(
					"destructors are renamed by renaming their type",
					OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Query.Definitions.empty())
			{
				OutFailure = Refuse("could not resolve a definition", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Query.Definitions.size() == 1)
			{
				OutResolved.Target = OutResolved.Query.Definitions.front();
			}
			else if (!TryPickTypeRenameTarget(OutResolved.Query.Definitions, OutResolved.Target))
			{
				OutFailure = Refuse(
					"definition is ambiguous; move the caret to a unique use or declaration",
					OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.Kind == Detail::EDocumentSymbolKind::Constructor)
			{
				OutFailure = Refuse(
					"constructors are renamed by renaming their type",
					OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.Kind == Detail::EDocumentSymbolKind::Namespace
				&& Detail::FindStandardNamespaceMetadata(OutResolved.Target.Name))
			{
				OutFailure = Refuse("standard-library namespaces cannot be renamed", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.DefLine == 0)
			{
				OutFailure = Refuse("virtual / builtin symbols cannot be renamed", OutResolved.Query.TokenText);
				return false;
			}
			if (Detail::IsGuiMarkupSourcePath(OutResolved.Target.FileLabel))
			{
				OutFailure = Refuse("script rename cannot modify GUI markup", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.FileLabel.rfind("veroscript-generated:", 0) == 0)
			{
				OutFailure = Refuse("generated methods are read-only; change their annotation or processor",
					OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.FileLabel.rfind("veroscript-module:/", 0) == 0)
			{
				OutFailure = Refuse("host module sources are read-only; update the host module snapshot", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.bSoftBuiltin)
			{
				OutFailure = Refuse("host / soft builtins cannot be renamed", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.Kind == Detail::EDocumentSymbolKind::Macro
				|| OutResolved.Target.Detail.rfind("#define", 0) == 0
				|| OutResolved.Target.Detail.rfind("#export define ", 0) == 0)
			{
				OutFailure = Refuse("preprocessor macros cannot be renamed", OutResolved.Query.TokenText);
				return false;
			}
			if (OutResolved.Target.ContainerName.empty()
				&& OutResolved.Target.Detail.rfind("template value parameter", 0) != 0
				&& OutResolved.Target.Detail != "generic type parameter"
				&& (OutResolved.Target.Kind == Detail::EDocumentSymbolKind::Variable
					|| OutResolved.Target.Kind == Detail::EDocumentSymbolKind::Constant)
				&& HasEntryMemberHomonym(
					Source, FileLabel, OutResolved.Query.TokenText, Options))
			{
				OutFailure = Refuse(
					"definition is ambiguous between a global and a member; "
					"rename from an explicit declaration or qualified use",
					OutResolved.Query.TokenText);
				return false;
			}
			OutResolved.bPhysicalDraftDefinition = FPhysicalImportOverlayScope::Find(
			    OutResolved.Target.FileLabel, Options.ModuleEnvironment.get()) != nullptr;
			if (OutResolved.bPhysicalDraftDefinition && !OutResolved.Target.bPhysicalLocation)
			{
				OutFailure = Refuse("could not locate the definition in the open dependency", OutResolved.Query.TokenText);
				return false;
			}
			return true;
		}
	}

	FRenameResult VeroScriptRename::CanRenameAtSource(
		const std::string_view Source,
		const FTextPosition Position,
		const std::string_view FileLabel,
		const FRenameOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FRenameResult>(Failure);
			}

			return CanRenameAtSource(Source, Position, FileLabel, Effective);
		}

		FResolvedRenameTarget Resolved;
		FRenameResult Failure;
		if (!TryResolveRenameTarget(Source, Position, FileLabel, Options, Resolved, Failure))
		{
			return Failure;
		}
		FRenameResult Result;
		Result.bSuccess = true;
		Result.bCanRename = true;
		Result.OldName = Resolved.Query.TokenText;
		return Result;
	}

	FRenameResult VeroScriptRename::PrepareAtSource(
		const std::string_view Source,
		const FTextPosition Position,
		const std::string_view NewName,
		const std::string_view FileLabel,
		const FRenameOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FRenameResult>(Failure);
			}

			return PrepareAtSource(Source, Position, NewName, FileLabel, Effective);
		}

		if (!IsValidIdentifierToken(NewName))
		{
			return Refuse("new name is not a valid rename identifier");
		}

		FResolvedRenameTarget Resolved;
		FRenameResult Failure;
		if (!TryResolveRenameTarget(Source, Position, FileLabel, Options, Resolved, Failure))
		{
			return Failure;
		}
		const Detail::FSymbolQueryResult& Query = Resolved.Query;
		const Detail::FSymbolQueryHit& Target = Resolved.Target;
		if (Query.TokenText == NewName)
		{
			return Refuse("new name equals old name", Query.TokenText);
		}
		const Detail::FTextPosition EnginePosition{Position.Line, Position.Column};
		const Detail::FSymbolQueryOptions QueryOptions = ToQueryOptions(Options);

		const Detail::FReferencesResult Refs = Detail::VeroScriptReferences::FindAtSource(
			Source,
			EnginePosition,
			FileLabel,
			ToRefsOptions(Options));
		if (!Refs.bSuccess)
		{
			FRenameResult Result;
			AppendToolingDiagnostics(
				Result.Diagnostics,
				Refs.Error,
				Refs.Diagnostics,
				FileLabel,
				"rename failed");
			return Result;
		}

		/**
		 * Lexical FindReferences is a candidate set only. Re-resolve each hit with
		 * SymbolQuery so homonyms (locals/fields with the same spelling) are skipped.
		 */
		FRenameResult Result;
		Result.bSuccess = true;
		Result.bCanRename = true;
		Result.OldName = Query.TokenText;
		Result.Edits.reserve(Refs.References.size());
		bool bEditedDraftDefinition = false;
		bool bEditedCaret = false;
		const bool bCallableTarget = Target.Kind == Detail::EDocumentSymbolKind::Function ||
		    Target.Kind == Detail::EDocumentSymbolKind::Method;
		std::unordered_set<std::string> SeenEdits;
		Detail::FSourceQuerySession Queries(QueryOptions);
		for (const Detail::FReferenceHit& Hit : Refs.References)
		{
			const std::string HitFile = Hit.FileLabel.empty()
				? std::string(FileLabel)
				: Hit.FileLabel;
			const std::string Key = EditKey(HitFile, Hit.Line, Hit.StartColumn);
			if (!SeenEdits.insert(Key).second)
			{
				continue;
			}

			std::string HitSource;
			if (!TryGetSourceForPath(HitFile, Source, FileLabel, Options, HitSource))
			{
				continue;
			}

			const Detail::FSymbolQueryResult HitQuery = Queries.QueryAtSource(
				HitSource,
				Detail::FTextPosition{Hit.Line, Hit.StartColumn},
				HitFile);
			if (HitQuery.TokenText == Query.TokenText)
			{
				if (!ResolvesToTarget(HitQuery, Target)
					&& !IsConstructorOfTypeTarget(HitQuery, Target, Query.TokenText))
				{
					continue;
				}
			}
			else if (!IsDestructorNameOfTypeTarget(HitQuery, Target, Query.TokenText))
			{
				continue;
			}

			if (Detail::IsGuiMarkupSourcePath(HitFile))
			{
				return Refuse("script rename cannot modify GUI markup", Query.TokenText);
			}
			if (HitFile.rfind("veroscript-module:/", 0) == 0)
			{
				return Refuse("rename would modify a read-only host module source", Query.TokenText);
			}

			FTextEdit Edit;
			Edit.FileLabel = HitFile;
			Edit.Range.StartLine = Hit.Line;
			Edit.Range.StartColumn = Hit.StartColumn;
			Edit.Range.EndLine = Hit.Line;
			Edit.Range.EndColumn = Hit.EndColumn;
			Edit.NewText = std::string(NewName);
			Result.Edits.push_back(std::move(Edit));
			if (Resolved.bPhysicalDraftDefinition)
			{
				bEditedCaret |= Hit.Line == Query.TokenLine && Hit.StartColumn == Query.TokenColumn &&
				    SameDocumentPath(HitFile, std::string(FileLabel));
				bEditedDraftDefinition |=
				    ((bCallableTarget && HitQuery.bAtCallableDeclaration) ||
				        (Hit.bIsDefinition && Hit.Line == Target.DefLine && Hit.StartColumn == Target.DefColumn)) &&
				    SameDocumentPath(HitFile, Target.FileLabel);
			}
		}

		if (Resolved.bPhysicalDraftDefinition &&
		    (!bEditedCaret || !bEditedDraftDefinition ||
		        !FPhysicalImportOverlayScope::Find(Target.FileLabel, Options.ModuleEnvironment.get())))
		{
			return Refuse("could not include both the selected occurrence and its definition in the open dependency",
			    Query.TokenText);
		}
		if (Result.Edits.empty())
		{
			return Refuse("no editable occurrences resolve to the same definition", Query.TokenText);
		}

		FRenameResult ValidationFailure;
		if (!ValidatePostRenameBindingsAndConflicts(
			Source,
			FileLabel,
			Options,
			Target,
			Query.TokenText,
			NewName,
			Result.Edits,
			Queries,
			ValidationFailure))
		{
			return ValidationFailure;
		}

		// Apply from bottom of each file so earlier offsets stay valid.
		std::sort(
			Result.Edits.begin(),
			Result.Edits.end(),
			[](const FTextEdit& Left, const FTextEdit& Right)
			{
				const std::string LeftPath = NormalizePathKey(Left.FileLabel);
				const std::string RightPath = NormalizePathKey(Right.FileLabel);
				const int PathCmp = LeftPath.compare(RightPath);
				if (PathCmp != 0)
				{
					return PathCmp < 0;
				}
				if (Left.Range.StartLine != Right.Range.StartLine)
				{
					return Left.Range.StartLine > Right.Range.StartLine;
				}
				return Left.Range.StartColumn > Right.Range.StartColumn;
			});
		return Result;
	}

	FRenameResult VeroScriptRename::PrepareAtFile(
		const std::string_view FilePath,
		const FTextPosition Position,
		const std::string_view NewName,
		const FRenameOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FRenameResult>(Failure);
			}

			return PrepareAtFile(FilePath, Position, NewName, Effective);
		}

		std::ifstream Input(PathUtil::FromUtf8(FilePath), std::ios::binary);
		if (!Input)
		{
			FRenameResult Result;
			FScriptError Error;
			FillDiagnostic(
				Error,
				"diag.cannot_open_script",
				FSourceLocation{std::string(FilePath), 1, 1},
				{FilePath});
			Result.Diagnostics.push_back(MakeDiagnostic(Error, FilePath));
			return Result;
		}
		std::ostringstream Buffer;
		Buffer << Input.rdbuf();
		return PrepareAtSource(Buffer.str(), Position, NewName, FilePath, Options);
	}
}
