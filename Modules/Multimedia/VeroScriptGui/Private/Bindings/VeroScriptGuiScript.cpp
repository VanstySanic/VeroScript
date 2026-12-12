// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiScript.h"
#include "Compilation/VeroScriptGuiMarkupInternal.h"
#include "Compilation/VeroScriptGuiScriptExpression.h"
#include "Compilation/VeroScriptGuiSourceImports.h"
#include "VeroScriptGuiCompilation.h"
#include "VeroScriptGuiScriptCatalog.h"
#include "VeroScriptGuiScriptInternal.h"
#include "VeroScriptGuiScriptLibrary.h"
#include "VeroScriptLexer.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptPath.h"
#include "VeroScriptSession.h"
#include <array>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <unordered_map>

namespace VeroScript::Gui
{
	namespace ScriptBindings
	{
		struct FGenerated
		{
			void Append(const std::string &Value, FMarkupLocation Origin, bool bSourceLines = false)
			{
				for (const char C : Value)
				{
					if (Lines.size() <= Line)
					{
						Lines.push_back(Origin);
					}
					Text += C;
					if (C == '\n')
					{
						++Line;
						if (bSourceLines)
						{
							++Origin.Line;
							Origin.Column = 1;
						}
					}
				}
			}
			FMarkupDiagnostic Diagnostic(const FRunResult &Result) const
			{
				if (Result.bExitRequested)
				{
					return {Lines.empty() ? FMarkupLocation{} : Lines.front(),
					    "gui.script_exit_requested: " + std::to_string(Result.ExitCode)};
				}
				if (!Result.Error.Location.FileLabel.empty() && Result.Error.Location.FileLabel != Label)
				{
					return {
					    {Result.Error.Location.FileLabel, 0, Result.Error.Location.Line, Result.Error.Location.Column},
					    Result.Error.Message.empty() ? Result.Error.MessageId : Result.Error.Message};
				}
				const auto LineIndex = Result.Error.Location.Line > 0 ? Result.Error.Location.Line - 1 : 0;
				const auto Location =
				    LineIndex < Lines.size() ? Lines[LineIndex] : FMarkupLocation{Result.Error.Location.FileLabel};
				return {Location, Result.Error.Message.empty() ? Result.Error.MessageId : Result.Error.Message};
			}
			std::string Error(const FRunResult &Result) const
			{
				return Diagnostic(Result).Format();
			}

			std::string Text;
			std::string Label;
			std::vector<FMarkupLocation> Lines;
			std::size_t Line = 0;
		};

		class FState final : public IEngineHost
		{
		public:
			//~ Begin IEngineHost Interface
			void OnPrintLine(std::string_view Line) override
			{
				if (Print)
				{
					Print(Line);
				}
			}
			void OnDiagnosticLine(std::string_view) override
			{
			}
			//~ End IEngineHost Interface

			explicit FState(const FMarkupScriptOptions &Options) : Print(Options.Print), Session(*this)
			{
				Session.SetHotReloadEnabled(true);
			}
			~FState()
			{
				Object.Reset();
				std::string Ignored;
				Session.DrainValueRoots(Ignored);
			}
			bool Call(const std::string &Method, std::vector<FValue> Arguments, FValue &Result, std::string &Error)
			{
				if (Thread != std::this_thread::get_id())
				{
					Error = "gui.wrong_thread";
					return false;
				}
				if (Bridge->Runtime().Invoker)
				{
					return Bridge->Runtime().Invoker->InvokeFunction(Method, Arguments, Result, Error);
				}
				const auto Called = Session.CallFunction(Method, Arguments, &Result);
				if (!Called.bSuccess || Called.bExitRequested)
				{
					Error = Generated.Error(Called);
					return false;
				}
				return true;
			}

			std::thread::id Thread = std::this_thread::get_id();
			std::function<void(std::string_view)> Print;
			VeroScriptSession Session;
			FValueRoot Object;
			std::shared_ptr<FBridge> Bridge = std::make_shared<FBridge>();
			FGenerated Generated;
			std::string Type;
		};

		struct FRetired
		{
			std::mutex Mutex;
			std::vector<std::unique_ptr<FState>> States;
		};
		FRetired &Retired()
		{
			static auto *Value = new FRetired;
			return *Value;
		}

		class FScriptContext final : public IMarkupScriptContext
		{
		public:
			//~ Begin IMarkupScriptContext Interface
			bool Synchronize(std::string &Error) override
			{
				const auto *Root = State->Object.Read();
				if (!Root)
				{
					Error = "gui.script_context_closed";
					return false;
				}
				FValue Ignored;
				return State->Call("__VSGuiSynchronizeContext", {*Root}, Ignored, Error);
			}
			bool ResolveGetter(const FMarkupExpression &Expression, std::weak_ptr<FWidget> Self,
			    FPropertyGetter &Getter, std::string &Error) override
			{
				const auto Found = Methods.find(Key(Expression));
				if (Found == Methods.end())
				{
					Error = "gui.expression_not_compiled";
					return false;
				}
				Getter = [Owner = State, Method = Found->second, Property = Expression.Property, Self](auto &Out,
				             auto &Error)
				{
					const auto Widget = Self.lock();
					if (!Widget || Widget->IsDisposed())
					{
						Out.reset();
						return true;
					}
					if (Owner->Thread != std::this_thread::get_id())
					{
						Error = "gui.wrong_thread";
						return false;
					}
					const auto *Root = Owner->Object.Read();
					if (!Root)
					{
						Error = "gui.script_context_closed";
						return false;
					}
					FValue Result;
					if (!Owner->Call(Method, {*Root, Make(Owner->Bridge, 0, Self)}, Result, Error))
					{
						return false;
					}
					try
					{
						Out = FromScript(Property, Result);
					}
					catch (const std::exception &Exception)
					{
						Error = Exception.what();
						return false;
					}
					return true;
				};
				return true;
			}
			bool ResolveEvent(const FMarkupExpression &Expression, std::weak_ptr<FWidget> Self,
			    std::function<void(FEvent &)> &Callback, std::string &Error) override
			{
				const auto Found = Methods.find(Key(Expression));
				if (Found == Methods.end())
				{
					Error = "gui.expression_not_compiled";
					return false;
				}
				Callback = [Owner = State, Method = Found->second, Self](FEvent &Event)
				{
					if (Owner->Thread != std::this_thread::get_id())
					{
						throw std::runtime_error("gui.wrong_thread");
					}
					const auto *Object = Owner->Object.Read();
					if (!Object)
					{
						throw std::runtime_error("gui.script_context_closed");
					}
					auto Input = std::make_shared<FScriptEvent>();
					Input->Input = Event.Input;
					Input->Phase = Event.Phase;
					Input->Target = Event.Target;
					Input->Sender = Event.CurrentTarget;
					Input->Active = &Event;
					struct FDeactivate
					{
						~FDeactivate()
						{
							Event.bDefaultPrevented = Event.Active && Event.Active->bDefaultPrevented;
							Event.Active = nullptr;
						}
						FScriptEvent &Event;
					} Guard{*Input};
					FValue Result;
					std::string Error;
					if (!Owner->Call(Method,
					        {*Object, Make(Owner->Bridge, 0, Self),
					            Make(Owner->Bridge, 0, std::weak_ptr<FWidget>(Event.CurrentTarget)),
					            Make(Owner->Bridge, 5, Input)},
					        Result, Error))
					{
						throw std::runtime_error(Error);
					}
				};
				return true;
			}
			bool RequiresFrameSynchronization() const noexcept override
			{
				return bRequiresFrameSynchronization;
			}
			//~ End IMarkupScriptContext Interface

			static std::string Key(const FMarkupExpression &Expression)
			{
				return Expression.Location.Source + ":" + std::to_string(Expression.Location.Offset) + ":" +
				    Expression.Text;
			}

			std::shared_ptr<FState> State;
			std::map<std::string, std::string> Methods;
			bool bRequiresFrameSynchronization = true;
		};

		std::string Quote(const std::string &Value)
		{
			std::string Result = "\"";
			for (const char C : Value)
			{
				if (C == '\\' || C == '"')
				{
					Result += '\\';
				}
				if (C == '\n')
				{
					Result += "\\n";
				}
				else if (C == '\r')
				{
					Result += "\\r";
				}
				else
				{
					Result += C;
				}
			}
			return Result + '"';
		}

		std::string MetadataType(std::string Type)
		{
			for (auto Offset = Type.find("::"); Offset != std::string::npos; Offset = Type.find("::", Offset + 1))
			{
				Type.replace(Offset, 2, ".");
			}
			return Type;
		}

		bool MethodNames(VeroScriptSession &Session, const std::string &Type,
		    std::map<std::string, FInstanceMethodInfo> &Names, std::string &Error)
		{
			std::vector<FInstanceMethodInfo> Methods;
			if (!Session.EnumerateInstanceMethods(MetadataType(Type), Methods))
			{
				Error = "gui.script_type_missing: " + Type;
				return false;
			}
			for (const auto &Method : Methods)
			{
				const FDeclarationAnnotation *Annotation = nullptr;
				for (const auto &Item : Method.DeclMeta.Annotations)
				{
					if (!AnnotationNamesEqual(Item.Name, "@GuiMethod", false))
					{
						continue;
					}
					if (Annotation)
					{
						Error = "gui.duplicate_gui_method";
						return false;
					}
					Annotation = &Item;
				}
				if (!Annotation)
				{
					continue;
				}
				std::string Mark;
				for (const auto &Argument : Annotation->Arguments)
				{
					if (!AnnotationNamesEqual(Argument.Name, "Mark", false) || !Mark.empty() ||
					    Argument.Kind != EAnnotationArgumentKind::Scalar ||
					    Argument.ScalarKind != EAnnotationScalarKind::String || !IsMarkupName(Argument.Value))
					{
						Error = "gui.invalid_gui_method_mark";
						return false;
					}
					Mark = Argument.Value;
				}
				std::set<std::string> AddedNames;
				for (const auto &Name : std::vector<std::string>{Method.Name, Mark})
				{
					if (Name.empty() || !AddedNames.insert(Name).second)
					{
						continue;
					}
					if (!Names.emplace(Name, Method).second)
					{
						Error = "gui.method_name_conflict: " + Name;
						return false;
					}
				}
			}
			return true;
		}

		FGenerated Generate(const FMarkupScript &Script, const std::string &ClassName, const std::string &Body,
		    const std::string &FrameworkPath,
		    const std::vector<std::pair<std::string, FMarkupLocation>> &Methods)
		{
			FGenerated Result;
			if (!FrameworkPath.empty())
			{
				Result.Append("import " + Quote(FrameworkPath) + ";\n", Script.Location);
			}
			for (const auto &Import : Script.Imports)
			{
				Result.Append("import " + Quote(Import.Identity) + ";\n", Script.Location);
			}
			const bool bExternal = !Script.bInline && !Script.Source.Text.empty();
			if (bExternal)
			{
				Result.Append("import " + Quote(Script.Source.Identity) + ";\n", Script.Location);
			}
			const auto Separator = ClassName.rfind("::");
			const std::string Name = Separator == std::string::npos ? ClassName : ClassName.substr(Separator + 2);
			if (Separator != std::string::npos)
			{
				Result.Append("namespace " + ClassName.substr(0, Separator) + " {\n", Script.Location);
			}
			Result.Append("class " + Name +
			        (Script.bComponent ? " : public VS::Gui::Widget" : " : public VS::Gui::__BindingScope") +
			        "\n{\n",
			    Script.Location);
			if (bExternal)
			{
				Result.Append("public:\n" + Script.Type + " context;\n" + Name + "() { context = " + Script.Type +
				        "(); }\n",
				    Script.Location);
			}
			else
			{
				Result.Append(Body + "\n", Script.Location, true);
			}
			Result.Append("public:\n", Script.Location);
			for (const auto &Method : Methods)
			{
				Result.Append(Method.first + "\n", Method.second);
			}
			Result.Append("};\n", Script.Location);
			if (Separator != std::string::npos)
			{
				Result.Append("}\n", Script.Location);
			}
			Result.Append(ClassName + " __VSGuiCreateContext() { return " + ClassName + "(); }\n", Script.Location);
			Result.Append("void __VSGuiSynchronizeContext(" + ClassName + " context) { context.Synchronize(); }\n",
			    Script.Location);
			return Result;
		}

	} // namespace ScriptBindings

	using namespace ScriptBindings;

	bool ConfigureGuiScriptEngine(FEngineConfig &Config, std::string &Error)
	{
		return ConfigureGuiScriptEngine(Config, {}, Error);
	}

	bool ConfigureGuiScriptEngine(FEngineConfig &Config, const FGuiCompilationConfiguration &Configuration,
	    std::string &Error)
	{
		auto Next = Config;
		if (!RemoveGuiSourceImports(Next.CompileProcessing, Error))
		{
			return false;
		}
		if (Next.ModuleEnvironment)
		{
			auto Description = Next.ModuleEnvironment->GetDescription();
			if (!RemoveGuiSourceImports(Description.CompileProcessing, Error))
			{
				return false;
			}
			if (!ConfigureGuiCompilation(Description.CompileProcessing, Configuration, Error))
			{
				return false;
			}
			if (Next.CompileProcessing.MaxOperations == 4096 || Next.CompileProcessing.MaxOperations == 8192)
			{
				Next.CompileProcessing.MaxOperations = Description.CompileProcessing.MaxOperations;
			}
			// The immutable environment owns each GUI processor and definition once.
			// Keep independent caller processors while removing a repeated GUI installation.
			if (Next.CompileProcessing.Registry)
			{
				auto Validated = Next.CompileProcessing;
				if (!ConfigureGuiCompilation(Validated, Configuration, Error))
				{
					return false;
				}
				auto Registry = std::make_shared<FCompileProcessorRegistry>();
				for (const auto &Processor : Next.CompileProcessing.Registry->GetProcessors())
				{
					if (Processor.ProcessorId == "veroscript.gui.declarations" ||
					    Processor.ProcessorId == "veroscript.gui.markup")
					{
						continue;
					}
					if (!Registry->Register(Processor, Error))
					{
						return false;
					}
				}
				Registry->Freeze();
				Next.CompileProcessing.Registry = Registry->GetProcessors().empty() ? nullptr : std::move(Registry);
			}
			auto &Definitions = Next.CompileProcessing.AnnotationDefinitions;
			for (auto It = Definitions.begin(); It != Definitions.end();)
			{
				bool bGui = false;
				for (const auto *Name : {"@GuiWidget", "@GuiProperty", "@GuiMethod", "@GuiEvent"})
				{
					bGui = bGui || AnnotationNamesEqual(It->Name, Name, false);
				}
				if (!bGui)
				{
					++It;
					continue;
				}
				const auto Published =
				    std::find_if(Description.CompileProcessing.AnnotationDefinitions.begin(),
				        Description.CompileProcessing.AnnotationDefinitions.end(),
				        [&](const auto &D)
				{
					return AnnotationNamesEqual(D.Name, It->Name, false);
				});
				if (Published == Description.CompileProcessing.AnnotationDefinitions.end())
				{
					++It;
					continue;
				}
				if (It->Id != Published->Id || It->CaseSensitive != Published->CaseSensitive)
				{
					Error = "gui.annotation_definition_conflict: " + It->Name;
					return false;
				}
				It = Definitions.erase(It);
			}
			Next.ModuleEnvironment = FModuleEnvironment::Create(std::move(Description), Error);
			if (!Next.ModuleEnvironment)
			{
				return false;
			}
		}
		else if (!ConfigureGuiCompilation(Next.CompileProcessing, Configuration, Error))
		{
			return false;
		}
		if (!ConfigureGuiLibrarySources(Next, Configuration.ImportPolicy == EGuiScriptImportPolicy::Full, Error))
		{
			return false;
		}
		Config = std::move(Next);
		return true;
	}

	std::shared_ptr<FWidget> GetScriptWidget(const FValue &Handle, std::string &Error)
	{
		Error.clear();
		try
		{
			auto Widget = Payload<FWidgetView>(Handle).lock();
			if (!Widget || Widget->IsDisposed())
			{
				Error = "gui.widget_expired";
				return {};
			}
			return Widget;
		}
		catch (const std::exception &Exception)
		{
			Error = Exception.what();
			return {};
		}
	}

	FMarkupScriptFactory MakeMarkupScriptFactory(FMarkupScriptOptions Options)
	{
		return [Options = std::move(Options)](const FMarkupScript &Script,
		           const std::vector<FMarkupExpression> &Expressions,
		           FMarkupDiagnostic &Diagnostic) -> std::shared_ptr<IMarkupScriptContext>
		{
			CollectMarkupScripts();
			Diagnostic = {};
			std::string Error;
			bool bSuccess = false;
			struct FDiagnosticGuard
			{
				~FDiagnosticGuard()
				{
					if (!bSuccess && Diagnostic.Message.empty())
					{
						Diagnostic = {Location, Error.empty() ? "gui.script_creation_failed" : Error};
					}
				}
				FMarkupDiagnostic &Diagnostic;
				FMarkupLocation Location;
				std::string &Error;
				bool &bSuccess;
			} DiagnosticGuard{Diagnostic, Script.Location, Error, bSuccess};
			auto LocalOptions = Options;
			const auto Environment = LocalOptions.Engine.ModuleEnvironment;
			LocalOptions.Engine.ModuleEnvironment.reset();
			auto Definitions = LocalOptions.Engine.CompileProcessing.AnnotationDefinitions;
			if (Environment)
			{
				const auto &Published = Environment->GetDescription().CompileProcessing.AnnotationDefinitions;
				Definitions.insert(Definitions.end(), Published.begin(), Published.end());
			}
			for (const char *Name : {"@GuiWidget", "@GuiProperty", "@GuiMethod", "@GuiEvent"})
			{
				bool bExists = false;
				for (const auto &Existing : Definitions)
				{
					if (!AnnotationNamesEqual(Existing.Name, Name, false))
					{
						continue;
					}
					if (Existing.CaseSensitive)
					{
						Error = "gui.annotation_policy_conflict: " + Existing.Name;
						return {};
					}
					bExists = true;
				}
				if (bExists)
				{
					continue;
				}
				FAnnotationDefinition Definition;
				Definition.Name = Name;
				Definition.Id = std::string("gui:") + Name;
				Definition.CaseSensitive = false;
				LocalOptions.Engine.CompileProcessing.AnnotationDefinitions.push_back(std::move(Definition));
			}
			auto Processing = LocalOptions.Engine.CompileProcessing;
			Processing.AnnotationDefinitions = Definitions;
			if (!ConfigureGuiCompilation(Processing, LocalOptions.Compilation, Error))
			{
				return {};
			}
			LocalOptions.Engine.CompileProcessing.Registry = std::move(Processing.Registry);
			auto State = std::shared_ptr<FState>(new FState(LocalOptions),
			    [](FState *Value)
			{
				if (Value->Thread == std::this_thread::get_id())
				{
					delete Value;
				}
				else
				{
					auto &Queue = Retired();
					std::lock_guard<std::mutex> Guard(Queue.Mutex);
					Queue.States.emplace_back(Value);
				}
			});
			State->Bridge->Services.Invoke =
			    [Owner = std::weak_ptr<FState>(State)](auto Function, auto &Arguments, auto &Out, auto &Error)
			{
				const auto State = Owner.lock();
				if (!State)
				{
					Error = "gui.script_context_closed";
					return false;
				}
				return State->Call(std::string(Function), Arguments, Out, Error);
			};
			State->Bridge->Services.IsCurrentProgram =
			    [Owner = std::weak_ptr<FState>(State)](const auto &Program, auto Generation)
			{
				const auto State = Owner.lock();
				if (!State)
				{
					return false;
				}
				const auto Current = State->Session.GetDebugProgram();
				return Current.Generation == Generation && Current.Owner.lock() == Program.lock();
			};
			State->Bridge->Runtime().Root = Script.Root;
			State->Bridge->Runtime().Find = Script.FindElement;
			std::unique_ptr<VeroScriptSession> RegistrationSession;
			if (Environment)
			{
				RegistrationSession = std::make_unique<VeroScriptSession>(*State);
			}
			auto &Bindings = RegistrationSession ? *RegistrationSession : State->Session;
			if (!RegisterBindings(Bindings.GetBindingRegistry(), State->Bridge, Error))
			{
				return {};
			}
			auto Config = LocalOptions.Engine;
			// The native markup builder enters the script factory only for a
			// component or page that needs script work.
			const auto FrameworkPath = LocalOptions.Compilation.ImportPolicy == EGuiScriptImportPolicy::None
			    ? std::string{} : GetGuiScriptLibraryPath();
			for (const auto &Import : Script.Imports)
			{
				Config.SourceOverlays.push_back({Import.Identity, Import.Text});
			}
			const bool bExternal = !Script.bInline && !Script.Source.Text.empty();
			if (bExternal)
			{
				Config.SourceOverlays.push_back({Script.Source.Identity, Script.Source.Text});
			}
			if (Environment)
			{
				auto Description = Environment->GetDescription();
				std::uint32_t Offset = 0;
				Description.Bindings = MergeGuiScriptCatalog(
				    Description.Bindings, std::make_shared<const FHostBindingRegistry>(Bindings.GetBindingRegistry()),
				    Offset, Error);
				if (!Description.Bindings)
				{
					return {};
				}
				for (auto &Type : State->Bridge->Types)
				{
					Type.Value += Offset;
				}
				for (auto &Type : State->Bridge->Enums)
				{
					Type.Value += Offset;
				}
				Config.ModuleEnvironment = FModuleEnvironment::Create(std::move(Description), Error);
				if (!Config.ModuleEnvironment)
				{
					return {};
				}
			}
			if (!ConfigureGuiScriptEngine(Config, LocalOptions.Compilation, Error))
			{
				return {};
			}
			if (!State->Session.ApplyConfig(Config, &Error))
			{
				return {};
			}
			State->Type = Script.bComponent ? Script.Type : "VsguiGeneratedPage";
			const std::string Body = Script.bInline ? Script.Source.Text : std::string{};
			const auto Label = PathUtil::ToUtf8(
			    std::filesystem::absolute(PathUtil::FromUtf8(Script.Location.Source + ".gui.generated.vs")));
			State->Generated = Generate(Script, State->Type, Body, FrameworkPath, {});
			State->Generated.Label = Label;
			auto Loaded = State->Session.LoadSource(State->Generated.Text, Label);
			if (!Loaded.bSuccess)
			{
				Diagnostic = State->Generated.Diagnostic(Loaded);
				return {};
			}
			std::map<std::string, FInstanceMethodInfo> Names;
			if (!MethodNames(State->Session, bExternal ? Script.Type : State->Type, Names, Error))
			{
				return {};
			}
			std::unordered_set<std::string> Members;
			if (bExternal)
			{
				std::vector<FLoadedFieldInfo> Fields;
				std::vector<FInstanceMethodInfo> AllMethods;
				State->Session.EnumerateFields(MetadataType(Script.Type), Fields);
				State->Session.EnumerateInstanceMethods(MetadataType(Script.Type), AllMethods);
				for (const auto &Field : Fields)
				{
					Members.insert(Field.Name);
				}
				for (const auto &Method : AllMethods)
				{
					Members.insert(Method.Name);
				}
			}
			auto Result = std::make_shared<FScriptContext>();
			Result->State = State;
			Result->bRequiresFrameSynchronization = Script.bComponent || Script.bInline ||
			    std::any_of(Expressions.begin(), Expressions.end(), [](const auto& Expression)
			{
				return Expression.Event == Platform::EEventType::None;
			});
			std::vector<std::pair<std::string, FMarkupLocation>> Methods;
			std::vector<std::pair<std::string, FMarkupLocation>> Entries;
			for (std::size_t Index = 0; Index < Expressions.size(); ++Index)
			{
				const auto &Expression = Expressions[Index];
				DiagnosticGuard.Location = Expression.Location;
				const auto Name = "__VSGuiCallback" + std::to_string(Index);
				std::string BodyText = Expression.Text;
				if (!Expression.bCode)
				{
					const auto Found = Names.find(Expression.Text);
					if (Found == Names.end())
					{
						Error = "gui.gui_method_required: " + Expression.Text;
						return {};
					}
					const auto &Method = Found->second;
					BodyText = (bExternal ? "context." : "") + Method.Name + "(";
					if (Expression.Event == Platform::EEventType::None && Method.ParamCount != 0)
					{
						Error = "gui.getter_requires_no_arguments";
						return {};
					}
					if (Expression.Event != Platform::EEventType::None)
					{
						if (Method.ParamCount == 1)
						{
							BodyText += !Method.ParamTypeNames.empty() && Method.ParamTypeNames[0] == "VS.Gui.Event"
							    ? "event"
							    : "sender";
						}
						else if (Method.ParamCount == 2)
						{
							BodyText += "sender, event";
						}
						else if (Method.ParamCount != 0)
						{
							Error = "gui.routed_event_signature_mismatch";
							return {};
						}
					}
					BodyText += ")";
				}
				else
				{
					if (!RewriteMarkupExpression(Expression, bExternal, Members, BodyText, Error))
					{
						return {};
					}
				}
				if (Expression.Event == Platform::EEventType::None)
				{
					Methods.emplace_back(ScriptType(Expression.Property) + " " + Name +
					        "(VS::Gui::Widget self)\n{\nreturn (" + BodyText + ");\n}",
					    Expression.Location);
					Entries.emplace_back(
					    ScriptType(Expression.Property) + " " + Name + "(" + State->Type +
					        " context, VS::Gui::__NativeWidget nativeSelf) { "
					        "int previousDepth=VS::Gui::PropertyEvaluation::Depth;"
					        "int previousSafeDepth=VS::Gui::PropertyEvaluation::SafeDepth;try{"
					        "VS::Gui::PropertyEvaluation::Depth=previousDepth+1;"
					        "VS::Gui::PropertyEvaluation::SafeDepth=previousSafeDepth+1;VS::Gui::Widget self = "
					        "VS::Gui::Widget::VsguiWrap(nativeSelf); return context." +
					        Name +
					        "(self); } finally { VS::Gui::PropertyEvaluation::Depth=previousDepth;"
					        "VS::Gui::PropertyEvaluation::SafeDepth=previousSafeDepth; } }\n",
					    Expression.Location);
				}
				else
				{
					if (!Expression.bCode)
					{
						BodyText += ";";
					}
					Methods.emplace_back(
					    "void " + Name + "(VS::Gui::Widget self, VS::Gui::Widget sender, VS::Gui::Event event)\n{\n" +
					        "VS::Gui::Widget arg0 = sender; VS::Gui::Event arg1 = event;\n" + BodyText + "\n}",
					    Expression.Location);
					Entries.emplace_back(
					    "void " + Name + "(" + State->Type +
					        " context, VS::Gui::__NativeWidget nativeSelf, VS::Gui::__NativeWidget nativeSender, "
					        "VS::Gui::__NativeEvent nativeEvent) { VS::Gui::Widget self = "
					        "VS::Gui::Widget::VsguiWrap(nativeSelf); "
					        "VS::Gui::Widget sender = VS::Gui::Widget::VsguiWrap(nativeSender); context." +
					        Name + "(self, sender, VS::Gui::Event(nativeEvent, sender)); }\n",
					    Expression.Location);
				}
				Result->Methods[FScriptContext::Key(Expression)] = Name;
			}
			State->Generated = Generate(Script, State->Type, Body, FrameworkPath, Methods);
			State->Generated.Label = Label;
			for (const auto &Entry : Entries)
			{
				State->Generated.Append(Entry.first, Entry.second);
			}
			Loaded = State->Session.LoadSource(State->Generated.Text, Label);
			if (!Loaded.bSuccess)
			{
				Diagnostic = State->Generated.Diagnostic(Loaded);
				return {};
			}
			const auto Initialized = State->Session.Run(ERunMode::EvalOnce);
			if (!Initialized.bSuccess || Initialized.bExitRequested)
			{
				Diagnostic = State->Generated.Diagnostic(Initialized);
				return {};
			}
			State->Bridge->Runtime().bRootPending = Script.bComponent;
			FValue Object;
			const auto Created = State->Session.CallFunction("__VSGuiCreateContext", {}, &Object);
			if (!Created.bSuccess || Created.bExitRequested)
			{
				Diagnostic = State->Generated.Diagnostic(Created);
				return {};
			}
			if (!State->Session.RetainValue(Object, State->Object, Error))
			{
				return {};
			}
			Error.clear();
			bSuccess = true;
			return Result;
		};
	}

	void CollectMarkupScripts()
	{
		std::vector<std::unique_ptr<FState>> States;
		auto &Queue = Retired();
		{
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			for (auto Item = Queue.States.begin(); Item != Queue.States.end();)
			{
				if ((*Item)->Thread == std::this_thread::get_id())
				{
					States.push_back(std::move(*Item));
					Item = Queue.States.erase(Item);
				}
				else
				{
					++Item;
				}
			}
		}
	}
} // namespace VeroScript::Gui
