// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptNumericBindings.h"
#include "VeroScriptJsonString.h"
#include "VeroScriptPythonAot.h"

#include "VeroScriptAst.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptConstantEvaluation.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPath.h"
#include "VeroScriptSourceMetadata.h"
#include "VeroScriptStandardLibrary.h"
#include "VeroScriptVariant.h"
#include "VeroScriptStandardLibraryServices.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>

namespace VeroScript
{
	namespace
	{
		std::string PythonIdentifier(const std::string_view Name)
		{
			static const std::unordered_set<std::string> Keywords = {
			    "False",
			    "None",
			    "True",
			    "and",
			    "as",
			    "assert",
			    "async",
			    "await",
			    "break",
			    "class",
			    "continue",
			    "def",
			    "del",
			    "elif",
			    "else",
			    "except",
			    "finally",
			    "for",
			    "from",
			    "global",
			    "if",
			    "import",
			    "in",
			    "is",
			    "lambda",
			    "nonlocal",
			    "not",
			    "or",
			    "pass",
			    "raise",
			    "return",
			    "try",
			    "while",
			    "with",
			    "yield",
			};
			std::ostringstream Result;
			for (const unsigned char Char : Name)
			{
				if ((Char >= 'a' && Char <= 'z') || (Char >= 'A' && Char <= 'Z') || (Char >= '0' && Char <= '9') || Char == '_')
				{
					Result << static_cast<char>(Char);
				}
				else if (Char == '.' || Char == ':')
				{
					Result << "__";
				}
				else
				{
					Result << "_u" << std::hex << std::setw(2) << std::setfill('0')
					       << static_cast<unsigned int>(Char) << std::dec;
				}
			}
			std::string Out = Result.str();
			if (Out.empty() || (Out.front() >= '0' && Out.front() <= '9'))
			{
				Out.insert(Out.begin(), '_');
			}
			if (Keywords.find(Out) != Keywords.end())
			{
				Out += '_';
			}
			return Out;
		}

		std::string QuotePython(const std::string_view Value)
		{
			std::ostringstream Out;
			Out << '"';
			for (const unsigned char Char : Value)
			{
				switch (Char)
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
				case '\b':
					{
						Out << "\\b";
						break;
					}
				case '\f':
					{
						Out << "\\f";
						break;
					}
				default:
					{
						if (Char < 0x20 || Char == 0x7f)
						{
							Out << "\\x" << std::hex << std::setw(2) << std::setfill('0')
							    << static_cast<unsigned int>(Char) << std::dec;
						}
						else
						{
							Out << static_cast<char>(Char);
						}
						break;
					}
				}
			}
			Out << '"';
			return Out.str();
		}

		std::string QuotePythonByteString(const std::string_view Value)
		{
			if (std::all_of(Value.begin(), Value.end(), [](const unsigned char Char)
			{
				return Char < 0x80;
			}))
			{
				return QuotePython(Value);
			}
			std::u16string Validation;
			if (Runtime::Utf8ToUtf16(Value, Validation))
			{
				return QuotePython(Value);
			}
			// Narrow literals may contain arbitrary bytes from \xNN escapes.
			// Keep generated Python source UTF-8 while preserving those bytes.
			std::ostringstream Out;
			Out << "b\"";
			for (const unsigned char Char : Value)
			{
				Out << "\\x" << std::hex << std::setw(2) << std::setfill('0')
				    << static_cast<unsigned int>(Char);
			}
			Out << "\".decode(\"utf-8\", \"surrogateescape\")";
			return Out.str();
		}

		std::string Utf16ToUtf8(const std::u16string_view Text)
		{
			std::string Out;
			for (std::size_t Index = 0; Index < Text.size(); ++Index)
			{
				std::uint32_t CodePoint = Text[Index];
				if (CodePoint >= 0xd800 && CodePoint <= 0xdbff && Index + 1 < Text.size())
				{
					const std::uint32_t Low = Text[Index + 1];
					if (Low >= 0xdc00 && Low <= 0xdfff)
					{
						CodePoint = 0x10000 + ((CodePoint - 0xd800) << 10) + (Low - 0xdc00);
						++Index;
					}
				}
				if (CodePoint <= 0x7f)
				{
					Out.push_back(static_cast<char>(CodePoint));
				}
				else if (CodePoint <= 0x7ff)
				{
					Out.push_back(static_cast<char>(0xc0 | (CodePoint >> 6)));
					Out.push_back(static_cast<char>(0x80 | (CodePoint & 0x3f)));
				}
				else if (CodePoint <= 0xffff)
				{
					Out.push_back(static_cast<char>(0xe0 | (CodePoint >> 12)));
					Out.push_back(static_cast<char>(0x80 | ((CodePoint >> 6) & 0x3f)));
					Out.push_back(static_cast<char>(0x80 | (CodePoint & 0x3f)));
				}
				else
				{
					Out.push_back(static_cast<char>(0xf0 | (CodePoint >> 18)));
					Out.push_back(static_cast<char>(0x80 | ((CodePoint >> 12) & 0x3f)));
					Out.push_back(static_cast<char>(0x80 | ((CodePoint >> 6) & 0x3f)));
					Out.push_back(static_cast<char>(0x80 | (CodePoint & 0x3f)));
				}
			}
			return Out;
		}

		#include "Internal/PythonAotRuntimeSupport.inl"


		class FPythonEmitter
		{
		public:
			explicit FPythonEmitter(const FProgram& InProgram, const std::vector<FMethodBindingCodegenInfo>& InBindings) : Program(InProgram), MethodBindings(InBindings)
			{
				for (const FTypeAliasDecl& Alias : Program.TypeAliases)
				{
					Aliases[Alias.Name] = Alias.TypeName;
				}
				for (const FStructDecl& Struct : Program.Structs)
				{
					StructNames.insert(Struct.Name);
					TypeNames.insert(Struct.Name);
				}
				for (const FClassDecl& Class : Program.Classes)
				{
					TypeNames.insert(Class.Name);
					if ((IsStandardEventClass(Class) || AttributeModule(Class.ModulePath)))
					{
						bHasStandardEvents = true;
					}
				}
				for (const FInterfaceDecl& Interface : Program.Interfaces)
				{
					TypeNames.insert(Interface.Name);
				}
				for (const FEnumDecl& Enum : Program.Enums)
				{
					TypeNames.insert(Enum.Name);
					EnumNames.insert(Enum.Name);
					if (!Enum.bScoped)
					{
						for (const FEnumMemberDecl& Member : Enum.Members)
						{
							UnscopedEnumMembers[Member.Name] =
							    PythonIdentifier(Enum.Name) + "." + PythonIdentifier(Member.Name);
						}
					}
				}
				for (const std::unique_ptr<FStmt>& Statement : Program.TopLevelStatements)
				{
					if (Statement && Statement->Kind == EStmtKind::VarDecl)
					{
						GlobalDeclarations.push_back(static_cast<const FVarDeclStmt*>(Statement.get()));
					}
					else if (Statement && Statement->Kind == EStmtKind::VarDeclGroup)
					{
						for (const auto& Global : static_cast<const FVarDeclGroupStmt&>(*Statement).Declarations)
						{
							if (Global)
							{
								GlobalDeclarations.push_back(Global.get());
							}
						}
					}
				}
				for (const FVarDeclStmt* Global : GlobalDeclarations)
				{
					GlobalNames.insert(Global->Name);
					GlobalTypes[Global->Name] = Global->TypeName;
				}
				for (const FFunctionDecl& Function : Program.Functions)
				{
					FunctionReturnTypes[Function.Name] = Function.ReturnType;
				}
			}

			bool Emit(
			    std::string& OutPython,
			    std::string& OutError,
			    std::string* const OutRuntime = nullptr,
			    std::string* const OutProgram = nullptr)
			{
				if (!ValidateProgram())
				{
					OutError = Error;
					return false;
				}
				const std::string Runtime = RuntimeSupport();
				Out << Runtime;
				EmitAliasTable();
				EmitEnums();
				EmitInterfaces();
				EmitStructsAndClasses();
				EmitTypeRegistrations();
				EmitFunctions();
				EmitWorkerRegistrations();
				EmitReservedSlots();
				EmitStaticFieldInitializers();
				EmitTopLevel();
				EmitEntryPoint();
				if (bFailed)
				{
					OutError = Error;
					return false;
				}
				OutPython = Out.str();
				if (OutRuntime)
				{
					*OutRuntime = Runtime;
					*OutRuntime += "\n__all__ = [___vs_name for ___vs_name in globals() "
					               "if ___vs_name.startswith(('_vs', '_Vs', '_VS'))]\n";
				}
				if (OutProgram)
				{
					*OutProgram = "# Generated VeroScript Python AOT program fragment.\n"
					              "if __package__:\n"
					              "\tfrom ._veroscript_runtime import *\n"
					              "else:\n"
					              "\tfrom _veroscript_runtime import *\n\n";
					OutProgram->append(OutPython.substr(Runtime.size()));
				}
				return true;
			}

		private:
			enum class EBreakTarget
			{
				Loop,
				Switch
			};
			enum class EContinueTarget
			{
				NativeLoop,
				TransformedFor
			};
			struct FLocalState
			{
				std::unordered_set<std::string> Names;
				std::unordered_map<std::string, std::string> Types;
				std::unordered_map<std::string, std::string> PythonNames;
			};

			#include "Internal/PythonAotSymbolsAndValidation.inl"

			#include "Internal/PythonAotDeclarations.inl"

			#include "Internal/PythonAotCalls.inl"

			#include "Internal/PythonAotExpressions.inl"

			#include "Internal/PythonAotStatements.inl"

			const FProgram& Program;
			const std::vector<FMethodBindingCodegenInfo>& MethodBindings;
			std::ostringstream Out;
			std::string Error;
			bool bFailed = false;
			std::unordered_map<std::string, std::string> Aliases;
			std::unordered_map<std::string, std::string> UnscopedEnumMembers;
			std::unordered_set<std::string> StructNames;
			std::unordered_set<std::string> TypeNames;
			std::unordered_set<std::string> EnumNames;
			std::unordered_set<std::string> GlobalNames;
			std::vector<const FVarDeclStmt*> GlobalDeclarations;
			std::unordered_map<std::string, std::string> GlobalTypes;
			std::unordered_map<std::string, std::string> FunctionReturnTypes;
			std::unordered_set<std::string> LocalNames;
			std::unordered_map<std::string, std::string> LocalTypes;
			std::unordered_map<std::string, std::string> LocalPythonNames;
			std::unordered_set<std::string> UsedPythonLocalNames;
			std::unordered_set<std::string> CurrentFields;
			std::unordered_set<std::string> CurrentStaticFields;
			std::unordered_map<std::string, std::string> CurrentFieldTypes;
			std::unordered_map<std::string, std::string> CurrentMethodReturnTypes;
			std::unordered_set<std::string> ActiveTypeParameters;
			std::string CurrentReturnType;
			std::string CurrentTypeName;
			std::string CurrentFunctionName;
			std::string CurrentFunctionModulePath;
			std::string ActiveModulePath;
			std::string ActiveNamespace;
			bool bInStaticMethod = false;
			bool bEmittingTopLevel = false;
			std::vector<EBreakTarget> BreakTargets;
			std::vector<EContinueTarget> ContinueTargets;
			std::uint32_t NextTempId = 0;
			const FFunctionDecl* MainFunction = nullptr;
			bool bHasStandardEvents = false;
		};

		FCompileProcessingOptions PythonCompileProcessingOptions(const FCodegenOptions& Options)
		{
			auto Processing = Options.CompileProcessing;
			if (Options.Bindings)
			{
				for (auto Definition : GetAnnotationDefinitions(*Options.Bindings))
				{
					Processing.AnnotationDefinitions.push_back(std::move(Definition));
				}
			}
			return Processing;
		}

		// Own text views before output mutation; callers may reuse result storage.
		bool EmitPythonFromSourceInternal(
		    std::string OwnedSource,
		    std::string Label,
		    std::string& OutPython,
		    std::string& OutError,
		    const std::vector<std::string>& ImportPaths,
		    const std::vector<std::string>& Defines,
		    const std::vector<FPredefinedMacro>& PredefinedMacros,
		    const std::vector<std::string>& HostTypeNames,
		    const std::vector<std::string>& ImplicitImportPaths,
		    const bool bAllowCircularImports,
		    const bool bAllowProjectWideAccess,
		    const FAnnotationProcessingOptions& Processing = {}, const FCodegenOptions* CompileOptions = nullptr,
		    const bool bFromFile = false)
		{
			OutPython.clear();
			OutError.clear();
			if (bFromFile && Label.empty())
			{
				OutError = "Python AOT: script path must not be empty";
				return false;
			}
			if (Label.empty())
			{
				Label = "aot.vs";
			}

			VeroScriptModuleLoader Loader(
			    Label, CompileOptions ? CompileOptions->CompileProcessing.ModuleEnvironment : nullptr);
			if (CompileOptions)
			{
				Loader.SetCompileProcessing(PythonCompileProcessingOptions(*CompileOptions));
				Loader.SetScriptCompileExtensions(CompileOptions->ScriptCompileExtensions);
				for (const auto& O : CompileOptions->SourceOverlays)
				{
					Loader.SetSourceOverlay(O.Path, O.Source);
				}
				for (const auto& P : CompileOptions->StdlibSearchPaths)
				{
					Loader.AddStdlibSearchRoot(P);
				}
			}
			for (const std::string& Path : ImportPaths)
			{
				Loader.AddImportPath(Path);
			}
			for (const std::string& Path : ImplicitImportPaths)
			{
				Loader.AddImplicitImportPath(Path);
			}
			Loader.SetAllowCircularImports(bAllowCircularImports);
			Loader.SetAllowProjectWideAccess(bAllowProjectWideAccess);
			Loader.SetDefines(Defines);
			Loader.SetPredefinedMacros(PredefinedMacros);
			if (!HostTypeNames.empty())
			{
				Loader.SetHostTypeNames(std::unordered_set<std::string>(HostTypeNames.begin(), HostTypeNames.end()));
			}
			if (!bFromFile)
			{
				Loader.SetSourceOverlay(Label, OwnedSource);
			}

			std::unique_ptr<FProgram> Program =
			    bFromFile ? Loader.LoadMainModule() : Loader.LoadSourceModule(OwnedSource, Label);
			if (!Program || Loader.HasError())
			{
				OutError = Loader.HasError() ? Loader.GetError().Message : "Python AOT: module load failed";
				return false;
			}
			auto Prepared = PrepareCodegenProgram(std::move(Program), Processing, nullptr, OutError);
			if (!Prepared) return false;
			return EmitPythonFromProgram(*Prepared, OutPython, OutError);
		}

		bool ValidatePythonBundleName(
		    const std::string_view BundleName,
		    std::string& OutError)
		{
			if (BundleName.empty())
			{
				OutError = "Python AOT: source-bundle name must not be empty";
				return false;
			}
			for (const unsigned char Character : BundleName)
			{
				if (!(std::isalnum(Character) || Character == '_' || Character == '-'))
				{
					OutError = "Python AOT: source-bundle name must be a portable file stem";
					return false;
				}
			}
			return true;
		}

		std::string JsonEscape(const std::string_view Value)
		{
			return JsonStringDetail::Escape(Value, JsonStringDetail::EControlEscapeStyle::Unicode);
		}

		bool BuildPythonBundleParts(
		    std::string Program,
		    std::string Runtime,
		    std::string BundleName,
		    FPythonAotSourceBundle& OutBundle,
		    std::string& OutError)
		{
			OutBundle = {};
			OutError.clear();
			if (!ValidatePythonBundleName(BundleName, OutError))
			{
				return false;
			}
			if (Program.empty())
			{
				OutError = "Python AOT: generated Python source must not be empty";
				return false;
			}
			const std::string Entry =
			    "# SPDX-FileCopyrightText: VanstySanic\n# SPDX-License-Identifier: MIT\n\n# Generated by VeroScriptPythonAot.\n"
			    "import runpy as _vs_runpy\n\n"
			    "_vs_runpy.run_module(\n"
			    "\tf\"{__package__}._veroscript_program\" if __package__ "
			    "else \"_veroscript_program\",\n"
			    "\trun_name=\"__main__\",\n"
			    ")\n";
			OutBundle.Files.push_back({"__main__.py", Entry});
			OutBundle.Files.push_back({"__init__.py",
			    "\"\"\"Generated standalone VeroScript Python AOT package.\"\"\"\n"});
			if (!Runtime.empty())
			{
				OutBundle.Files.push_back(
				    {"_veroscript_runtime.py", std::move(Runtime)});
			}
			OutBundle.Files.push_back(
			    {"_veroscript_program.py", std::move(Program)});

			std::ostringstream Manifest;
			Manifest << "{\"version\":1,\"kind\":\"veroscript.python-aot-source-bundle\",";
			Manifest << "\"name\":\"" << JsonEscape(BundleName)
			         << "\",\"entry\":\"__main__.py\",\"files\":[";
			for (std::size_t Index = 0; Index < OutBundle.Files.size(); ++Index)
			{
				if (Index)
				{
					Manifest << ',';
				}
				Manifest << '"' << JsonEscape(OutBundle.Files[Index].RelativePath) << '"';
			}
			Manifest << "],\"run\":\"python <output-directory>\"}";
			OutBundle.ManifestJson = Manifest.str();
			return true;
		}
	}

	bool EmitPythonFromProgram(const FProgram& InputProgram, std::string& OutPython, std::string& OutError)
	{
		OutPython.clear();
		OutError.clear();
		auto PreparedInput = PrepareCodegenProgram(InputProgram, {}, nullptr, OutError);
		if (!PreparedInput) return false;
		const auto& Program = *PreparedInput;

		std::vector<FMethodBindingCodegenInfo> MethodBindings;
		std::unique_ptr<FBytecodeModule> CheckedModule;
		if (!CompileCheck(Program, OutError, MethodBindings, CheckedModule))
		{
			return false;
		}
		auto ConstantProgram = CloneProgramWithConstantValues(Program, *CheckedModule, OutError);
		if (!ConstantProgram) return false;
		if (HasScopedTypeDeclarations(*ConstantProgram))
		{
			OutError = "AOT: nested and local types require the VeroScript runtime; standalone output is unsupported";
			return false;
		}
		if (Variant::UsesRuntime(*ConstantProgram))
		{
			OutError = "diag.aot_variant_unsupported: variant requires the VeroScript runtime; standalone output is unsupported";
			return false;
		}
		FPythonEmitter Emitter(*ConstantProgram, MethodBindings);
		return Emitter.Emit(OutPython, OutError);
	}

	bool BuildPythonSourceBundle(
	    const std::string_view GeneratedPython,
	    const std::string_view BundleName,
	    FPythonAotSourceBundle& OutBundle,
	    std::string& OutError)
	{
		return BuildPythonBundleParts(
		    std::string(GeneratedPython), {}, std::string(BundleName), OutBundle, OutError);
	}

	bool EmitPythonSourceBundleFromProgram(
	    const FProgram& InputProgram,
	    const std::string_view BundleName,
	    FPythonAotSourceBundle& OutBundle,
	    std::string& OutError)
	{
		const std::string Name(BundleName);
		OutBundle = {};
		OutError.clear();
		auto PreparedInput = PrepareCodegenProgram(InputProgram, {}, nullptr, OutError);
		if (!PreparedInput) return false;
		const auto& Program = *PreparedInput;

		std::vector<FMethodBindingCodegenInfo> MethodBindings;
		std::unique_ptr<FBytecodeModule> CheckedModule;
		if (!CompileCheck(Program, OutError, MethodBindings, CheckedModule))
		{
			return false;
		}
		auto ConstantProgram = CloneProgramWithConstantValues(Program, *CheckedModule, OutError);
		if (!ConstantProgram) return false;
		if (HasScopedTypeDeclarations(*ConstantProgram))
		{
			OutError = "AOT: nested and local types require the VeroScript runtime; standalone output is unsupported";
			return false;
		}
		if (Variant::UsesRuntime(*ConstantProgram))
		{
			OutError = "diag.aot_variant_unsupported: variant requires the VeroScript runtime; standalone output is unsupported";
			return false;
		}
		FPythonEmitter Emitter(*ConstantProgram, MethodBindings);
		std::string Complete;
		std::string Runtime;
		std::string ProgramSource;
		if (!Emitter.Emit(Complete, OutError, &Runtime, &ProgramSource))
		{
			return false;
		}
		return BuildPythonBundleParts(
		    std::move(ProgramSource), std::move(Runtime), Name, OutBundle, OutError);
	}

	bool EmitPythonFromSource(
	    const std::string_view Source,
	    const std::string_view SourceLabel,
	    std::string& OutPython,
	    std::string& OutError,
	    const std::vector<std::string>& ImportPaths,
	    const std::vector<std::string>& Defines,
	    const std::vector<std::string>& ImplicitImportPaths,
	    const bool bAllowCircularImports,
	    const bool bAllowProjectWideAccess)
	{
		return EmitPythonFromSourceInternal(std::string(Source), std::string(SourceLabel), OutPython, OutError,
		    ImportPaths, Defines, {}, {}, ImplicitImportPaths,
		    bAllowCircularImports, bAllowProjectWideAccess);
	}

	static bool EmitPythonSourceBundleWithOptions(std::string Source, std::string Label,
	    std::string Name, const FCodegenOptions& Options, FPythonAotSourceBundle& Bundle,
	    std::string& Error, const bool bFromFile)
	{
		if (bFromFile && Label.empty())
		{
			Bundle = {};
			Error = "Python AOT: script path must not be empty";
			return false;
		}
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			Bundle = {};
			Error.clear();
			if (!ApplyCodegenModuleEnvironment(Effective, Error)) return false;
			return EmitPythonSourceBundleWithOptions(std::move(Source), std::move(Label), std::move(Name), Effective, Bundle, Error, bFromFile);
		}
		Bundle = {};
		Error.clear();
		if (Options.Bindings &&
		    (!Options.Bindings->GetTypes().empty() || !Options.Bindings->GetFunctions().empty()))
		{
			Error = "Python AOT: standalone output cannot use runtime host bindings";
			return false;
		}
		VeroScriptModuleLoader Loader(Label, Options.CompileProcessing.ModuleEnvironment);
		Loader.SetCompileProcessing(PythonCompileProcessingOptions(Options));
		Loader.SetScriptCompileExtensions(Options.ScriptCompileExtensions);
		Loader.SetDefines(Options.Defines);
		Loader.SetPredefinedMacros(Options.PredefinedMacros);
		Loader.SetAllowCircularImports(Options.bAllowCircularImports);
		Loader.SetAllowProjectWideAccess(Options.bAllowProjectWideAccess);
		for (const auto& P : Options.ImportPaths)
		{
			Loader.AddImportPath(P);
		}
		for (const auto& P : Options.StdlibSearchPaths)
		{
			Loader.AddStdlibSearchRoot(P);
		}
		for (const auto& P : Options.ImplicitImportPaths)
		{
			Loader.AddImplicitImportPath(P);
		}
		for (const auto& O : Options.SourceOverlays)
		{
			Loader.SetSourceOverlay(O.Path, O.Source);
		}

		auto Program = bFromFile ? Loader.LoadMainModule() : Loader.LoadSourceModule(Source, Label);
		if (!Program || Loader.HasError())
		{
			Error = Loader.HasError() ? Loader.GetError().Message : "Python AOT: module load failed";
			return false;
		}
		auto Prepared =
		    PrepareCodegenProgram(std::move(Program), Options.AnnotationProcessing, nullptr, Error);
		return Prepared && EmitPythonSourceBundleFromProgram(*Prepared, Name, Bundle, Error);
	}
	bool EmitPythonSourceBundleFromSource(std::string_view Source, std::string_view Label, std::string_view Name,
	    const FCodegenOptions& Options, FPythonAotSourceBundle& Bundle, std::string& Error)
	{
		return EmitPythonSourceBundleWithOptions(std::string(Source), std::string(Label.empty() ? "aot.vs" : Label),
		    std::string(Name), Options, Bundle, Error, false);
	}
	bool EmitPythonSourceBundleFromFile(std::string_view Path, std::string_view Name, const FCodegenOptions& Options,
	    FPythonAotSourceBundle& Bundle, std::string& Error)
	{
		return EmitPythonSourceBundleWithOptions({}, std::string(Path), std::string(Name), Options, Bundle, Error, true);
	}
	bool EmitPythonSourceBundleFromSource(
	    const std::string_view Source,
	    const std::string_view SourceLabel,
	    const std::string_view BundleName,
	    FPythonAotSourceBundle& OutBundle,
	    std::string& OutError,
	    const std::vector<std::string>& ImportPaths,
	    const std::vector<std::string>& Defines,
	    const std::vector<std::string>& ImplicitImportPaths,
	    const bool bAllowCircularImports,
	    const bool bAllowProjectWideAccess)
	{
		const std::string OwnedSource(Source);
		const std::string Label = SourceLabel.empty()
		    ? "aot.vs"
		    : std::string(SourceLabel);
		const std::string Name(BundleName);
		OutBundle = {};
		OutError.clear();
		VeroScriptModuleLoader Loader(Label);
		for (const std::string& Path : ImportPaths)
		{
			Loader.AddImportPath(Path);
		}
		for (const std::string& Path : ImplicitImportPaths)
		{
			Loader.AddImplicitImportPath(Path);
		}
		Loader.SetAllowCircularImports(bAllowCircularImports);
		Loader.SetAllowProjectWideAccess(bAllowProjectWideAccess);
		Loader.SetDefines(Defines);
		Loader.SetSourceOverlay(Label, OwnedSource);
		std::unique_ptr<FProgram> Program =
		    Loader.LoadSourceModule(OwnedSource, Label);
		if (!Program || Loader.HasError())
		{
			OutError = Loader.HasError()
			    ? Loader.GetError().Message
			    : "Python AOT: module load failed";
			return false;
		}
		auto Prepared = PrepareCodegenProgram(std::move(Program), {}, nullptr, OutError);
		return Prepared && EmitPythonSourceBundleFromProgram(*Prepared, Name, OutBundle, OutError);
	}

	static bool ReadPythonScript(
	    const std::string& Path, std::string& OutSource, std::string& OutError)
	{
		const std::filesystem::path NativePath = PathUtil::FromUtf8(Path);
		std::error_code StatusError;
		if (std::filesystem::is_directory(NativePath, StatusError))
		{
			OutError = "Python AOT: cannot open script: " + Path;
			return false;
		}
		std::ifstream Input(NativePath, std::ios::binary);
		if (!Input)
		{
			OutError = "Python AOT: cannot open script: " + Path;
			return false;
		}
		// Stream extraction must observe input errors before emitting any output.
		char Chunk[8192];
		while (Input.read(Chunk, sizeof(Chunk)) || Input.gcount() > 0)
		{
			OutSource.append(Chunk, static_cast<std::size_t>(Input.gcount()));
		}
		if (Input.bad() || !Input.eof())
		{
			OutError = "Python AOT: failed while reading script: " + Path;
			return false;
		}
		return true;
	}

	bool EmitPythonFromFile(
	    const std::string_view ScriptPath,
	    const std::string_view OutputPath,
	    std::string& OutError,
	    const std::vector<std::string>& ImportPaths,
	    const std::vector<std::string>& Defines,
	    const std::vector<std::string>& ImplicitImportPaths,
	    const bool bAllowCircularImports,
	    const bool bAllowProjectWideAccess)
	{
		const std::string Path(ScriptPath), OutPath(OutputPath);
		OutError.clear();
		std::string Source;
		if (!ReadPythonScript(Path, Source, OutError)) return false;
		std::string Python;
		if (!EmitPythonFromSource(Source, Path, Python, OutError, ImportPaths,
		        Defines, ImplicitImportPaths, bAllowCircularImports, bAllowProjectWideAccess))
		{
			return false;
		}
		const std::filesystem::path FinalPath = PathUtil::FromUtf8(OutPath);
		const std::filesystem::path TempPath = PathUtil::MakeTemporarySiblingPath(FinalPath);
		std::ofstream Output(TempPath, std::ios::binary | std::ios::trunc);
		if (!Output)
		{
			OutError = "Python AOT: cannot write output: " + OutPath;
			return false;
		}
		Output << Python;
		Output.flush();
		if (!Output)
		{
			Output.close();
			std::error_code RemoveError;
			std::filesystem::remove(TempPath, RemoveError);
			OutError = "Python AOT: failed while writing output: " + OutPath;
			return false;
		}
		Output.close();
		if (!Output)
		{
			std::error_code RemoveError;
			std::filesystem::remove(TempPath, RemoveError);
			OutError = "Python AOT: failed while closing output: " + OutPath;
			return false;
		}
		std::error_code ReplaceError;
		if (!PathUtil::ReplaceFileAtomically(TempPath, FinalPath, ReplaceError))
		{
			std::error_code RemoveError;
			std::filesystem::remove(TempPath, RemoveError);
			OutError = "Python AOT: cannot replace output: " + OutPath;
			return false;
		}
		return true;
	}

	bool EmitPythonSourceBundleFromFile(
	    const std::string_view ScriptPath,
	    const std::string_view BundleName,
	    FPythonAotSourceBundle& OutBundle,
	    std::string& OutError,
	    const std::vector<std::string>& ImportPaths,
	    const std::vector<std::string>& Defines,
	    const std::vector<std::string>& ImplicitImportPaths,
	    const bool bAllowCircularImports,
	    const bool bAllowProjectWideAccess)
	{
		const std::string Path(ScriptPath), Name(BundleName);
		OutBundle = {};
		OutError.clear();
		std::string Source;
		if (!ReadPythonScript(Path, Source, OutError)) return false;
		return EmitPythonSourceBundleFromSource(
		    Source, Path, Name, OutBundle, OutError,
		    ImportPaths, Defines, ImplicitImportPaths,
		    bAllowCircularImports, bAllowProjectWideAccess);
	}

	bool WritePythonSourceBundle(
	    const FPythonAotSourceBundle& Bundle,
	    const std::string_view OutputDirectory,
	    std::string& OutError)
	{
		const std::string Directory(OutputDirectory);
		OutError.clear();
		if (Directory.empty() || Bundle.Files.empty() || Bundle.ManifestJson.empty())
		{
			OutError = "Python AOT: source bundle and output directory must not be empty";
			return false;
		}
		std::error_code Error;
		std::filesystem::path Final = std::filesystem::absolute(
		    PathUtil::FromUtf8(Directory), Error)
		                                  .lexically_normal();
		if (Error || Final.empty() || Final == Final.root_path())
		{
			OutError = "Python AOT: unsafe source-bundle output directory";
			return false;
		}
		const std::filesystem::path CurrentDirectory =
		    std::filesystem::current_path(Error);
		if (Error || Final == CurrentDirectory)
		{
			OutError = "Python AOT: unsafe source-bundle output directory";
			return false;
		}
		const std::filesystem::file_status FinalStatus =
		    std::filesystem::symlink_status(Final, Error);
		if (Error && Error != std::errc::no_such_file_or_directory)
		{
			OutError = "Python AOT: cannot inspect source-bundle output directory";
			return false;
		}
		Error.clear();
		const bool bFinalExists = std::filesystem::exists(FinalStatus);
		if (bFinalExists)
		{
			if (std::filesystem::is_symlink(FinalStatus))
			{
				OutError = "Python AOT: source-bundle output must not be a symlink";
				return false;
			}
			if (!std::filesystem::is_directory(FinalStatus))
			{
				OutError = "Python AOT: existing source-bundle output must be a regular directory";
				return false;
			}
			const bool bEmpty = std::filesystem::is_empty(Final, Error);
			const std::filesystem::path ExistingManifest =
			    Final / "python-aot.manifest.json";
			if (Error || (!bEmpty && !std::filesystem::is_regular_file(ExistingManifest, Error)))
			{
				OutError = "Python AOT: refusing to replace a non-bundle directory";
				return false;
			}
			if (!bEmpty)
			{
				const std::uintmax_t ManifestSize =
				    std::filesystem::file_size(ExistingManifest, Error);
				if (Error || ManifestSize > 1024 * 1024)
				{
					OutError = "Python AOT: refusing to replace a directory without an owned manifest";
					return false;
				}
				std::ifstream ManifestInput(ExistingManifest, std::ios::binary);
				std::ostringstream ManifestBuffer;
				ManifestBuffer << ManifestInput.rdbuf();
				const std::string ExistingManifestJson = ManifestBuffer.str();
				constexpr std::string_view OwnedManifestPrefix =
				    "{\"version\":1,\"kind\":\"veroscript.python-aot-source-bundle\"";
				if ((!ManifestInput.good() && !ManifestInput.eof()) || ExistingManifestJson.compare(0, OwnedManifestPrefix.size(), OwnedManifestPrefix) != 0)
				{
					OutError = "Python AOT: refusing to replace a directory without an owned manifest";
					return false;
				}
				constexpr std::string_view FilesWithoutRuntime =
				    "\"entry\":\"__main__.py\",\"files\":[\"__main__.py\","
				    "\"__init__.py\",\"_veroscript_program.py\"]";
				constexpr std::string_view FilesWithRuntime =
				    "\"entry\":\"__main__.py\",\"files\":[\"__main__.py\","
				    "\"__init__.py\",\"_veroscript_runtime.py\","
				    "\"_veroscript_program.py\"]";
				const bool bHasRuntime = ExistingManifestJson.find(FilesWithRuntime) != std::string::npos;
				if (!bHasRuntime && ExistingManifestJson.find(FilesWithoutRuntime) == std::string::npos)
				{
					OutError = "Python AOT: refusing to replace a directory with an invalid owned manifest";
					return false;
				}
				std::unordered_set<std::string> ExpectedFiles = {
				    "__main__.py",
				    "__init__.py",
				    "_veroscript_program.py",
				    "python-aot.manifest.json",
				};
				if (bHasRuntime)
				{
					ExpectedFiles.insert("_veroscript_runtime.py");
				}
				std::unordered_set<std::string> ExistingFiles;
				for (std::filesystem::directory_iterator Iterator(Final, Error), End;
				    !Error && Iterator != End; Iterator.increment(Error))
				{
					const std::filesystem::directory_entry& Entry = *Iterator;
					const std::string Name = PathUtil::ToUtf8(Entry.path().filename());
					const std::filesystem::file_status Status = Entry.symlink_status(Error);
					if (!Error && Name == "__pycache__" && std::filesystem::is_directory(Status))
					{
						for (std::filesystem::directory_iterator CacheIterator(
						         Entry.path(), Error),
						    CacheEnd;
						    !Error && CacheIterator != CacheEnd; CacheIterator.increment(Error))
						{
							const std::filesystem::directory_entry& CacheEntry = *CacheIterator;
							const std::filesystem::file_status CacheStatus =
							    CacheEntry.symlink_status(Error);
							const std::string CacheName =
							    PathUtil::ToUtf8(CacheEntry.path().filename());
							const bool bKnownStem = CacheName.rfind("__main__.cpython-", 0) == 0 || CacheName.rfind("__init__.cpython-", 0) == 0 || CacheName.rfind("_veroscript_runtime.cpython-", 0) == 0 || CacheName.rfind("_veroscript_program.cpython-", 0) == 0;
							if (Error || std::filesystem::is_symlink(CacheStatus) || !std::filesystem::is_regular_file(CacheStatus) || !bKnownStem || CacheName.size() < 4 || CacheName.compare(CacheName.size() - 4, 4, ".pyc") != 0)
							{
								OutError = "Python AOT: refusing to replace a source-bundle cache with foreign content";
								return false;
							}
						}
						if (Error)
						{
							OutError = "Python AOT: cannot inspect the source-bundle bytecode cache";
							return false;
						}
						continue;
					}
					if (Error || std::filesystem::is_symlink(Status) || !std::filesystem::is_regular_file(Status) || ExpectedFiles.find(Name) == ExpectedFiles.end() || !ExistingFiles.insert(Name).second)
					{
						OutError = "Python AOT: refusing to replace a source-bundle directory with foreign content";
						return false;
					}
				}
				if (Error || ExistingFiles != ExpectedFiles)
				{
					OutError = "Python AOT: refusing to replace an incomplete source-bundle directory";
					return false;
				}
			}
		}

		const std::filesystem::path Temporary = PathUtil::MakeTemporarySiblingPath(Final);
		std::filesystem::path Backup = Temporary;
		Backup += ".previous";
		std::filesystem::create_directories(Final.parent_path(), Error);
		if (Error)
		{
			OutError = "Python AOT: cannot create bundle parent directory: " + Error.message();
			return false;
		}
		const bool bCreatedTemporary =
		    std::filesystem::create_directory(Temporary, Error);
		if (Error || !bCreatedTemporary)
		{
			OutError = "Python AOT: cannot stage source bundle: " + Error.message();
			return false;
		}

		std::unordered_set<std::string> RelativePaths;
		auto WriteFile = [&](const std::string& Relative, const std::string_view Contents)
		{
			if (Contents.size() > static_cast<std::size_t>(
			                          std::numeric_limits<std::streamsize>::max()) ||
			    Relative.empty() || Relative.find('\\') != std::string::npos || Relative.find('\0') != std::string::npos || Relative.back() == '/')
			{
				return false;
			}
			std::filesystem::path RelativePath =
			    PathUtil::FromUtf8(Relative).lexically_normal();
			if (RelativePath.empty() || RelativePath.is_absolute() || RelativePath.has_root_name() || Relative.find(':') != std::string::npos)
			{
				return false;
			}
			for (const auto& Part : RelativePath)
			{
				if (Part == ".." || Part == ".")
				{
					return false;
				}
			}
			std::string Key = PathUtil::ToUtf8(RelativePath);
			#if defined(_WIN32)
			std::transform(Key.begin(), Key.end(), Key.begin(),
			    [](const unsigned char Character)
			{
				return static_cast<char>(std::tolower(Character));
			});
			#endif
			if (!RelativePaths.insert(Key).second)
			{
				return false;
			}
			const std::filesystem::path Destination = Temporary / RelativePath;
			std::filesystem::create_directories(Destination.parent_path(), Error);
			if (Error)
			{
				return false;
			}
			std::ofstream Output(Destination, std::ios::binary | std::ios::trunc);
			if (!Output)
			{
				return false;
			}
			Output.write(Contents.data(), static_cast<std::streamsize>(Contents.size()));
			Output.flush();
			return static_cast<bool>(Output);
		};
		for (const FPythonAotSourceFile& File : Bundle.Files)
		{
			if (!WriteFile(File.RelativePath, File.Contents))
			{
				std::filesystem::remove_all(Temporary, Error);
				OutError = "Python AOT: invalid or unwritable source-bundle file";
				return false;
			}
		}
		if (!WriteFile("python-aot.manifest.json", Bundle.ManifestJson + "\n"))
		{
			std::filesystem::remove_all(Temporary, Error);
			OutError = "Python AOT: cannot write source-bundle manifest";
			return false;
		}

		const bool bHadOriginal = std::filesystem::exists(Final, Error);
		if (Error)
		{
			std::filesystem::remove_all(Temporary, Error);
			OutError = "Python AOT: cannot inspect bundle output";
			return false;
		}
		if (bHadOriginal)
		{
			std::filesystem::rename(Final, Backup, Error);
			if (Error)
			{
				std::filesystem::remove_all(Temporary, Error);
				OutError = "Python AOT: cannot stage previous source bundle";
				return false;
			}
		}
		std::filesystem::rename(Temporary, Final, Error);
		if (Error)
		{
			std::error_code Ignored;
			std::filesystem::remove_all(Temporary, Ignored);
			if (bHadOriginal)
			{
				std::filesystem::rename(Backup, Final, Ignored);
			}
			OutError = "Python AOT: cannot replace source bundle: " + Error.message();
			return false;
		}
		if (bHadOriginal)
		{
			std::error_code Ignored;
			std::filesystem::remove_all(Backup, Ignored);
		}
		return true;
	}

	static bool EmitPythonWithOptions(
	    std::string Source,
	    std::string Label,
	    const FCodegenOptions& Options,
	    FCodegenResult& OutResult,
	    const bool bFromFile)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			OutResult = {};
			if (!ApplyCodegenModuleEnvironment(Effective, OutResult.Error)) return false;
			return EmitPythonWithOptions(std::move(Source), std::move(Label), Effective, OutResult, bFromFile);
		}
		OutResult = {};
		if (Options.Bindings && (!Options.Bindings->GetFunctions().empty() || !Options.Bindings->GetTypes().empty()))
		{
			OutResult.Error = "Python AOT: host bindings are not available in standalone Python output";
			return false;
		}
		OutResult.bSuccess = EmitPythonFromSourceInternal(std::move(Source), std::move(Label),
		    OutResult.Output, OutResult.Error, Options.ImportPaths, Options.Defines, Options.PredefinedMacros,
		    {}, Options.ImplicitImportPaths, Options.bAllowCircularImports, Options.bAllowProjectWideAccess,
		    Options.AnnotationProcessing, &Options, bFromFile);
		if (!OutResult.bSuccess)
		{
			OutResult.Output.clear();
		}

		return OutResult.bSuccess;
	}

	bool FPythonCodegenBackend::EmitFromSource(
	    const std::string_view Source,
	    const std::string_view SourceLabel,
	    const FCodegenOptions& Options,
	    FCodegenResult& OutResult)
	{
		return EmitPythonWithOptions(std::string(Source), std::string(SourceLabel), Options, OutResult, false);
	}

	bool FPythonCodegenBackend::EmitFromFile(
	    const std::string_view ScriptPath,
	    const FCodegenOptions& Options,
	    FCodegenResult& OutResult)
	{
		return EmitPythonWithOptions({}, std::string(ScriptPath), Options, OutResult, true);
	}
}
