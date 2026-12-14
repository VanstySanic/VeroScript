// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptGuiScript.h"
#include "VeroScriptGuiTools.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptAnnotationProcessing.h"
#include "VeroScriptGuiContext.h"
#include "VeroScriptSession.h"
#include "VeroScriptPath.h"
#include "VeroScriptProgramPreparation.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <map>
#include <algorithm>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;
	void Require(bool Value, const std::string& Error)
	{
		if (!Value)
		{
			throw std::runtime_error(Error);
		}
	}
	struct FHost final : IEngineHost
	{
		void OnPrintLine(std::string_view) override
		{
		}
		void OnDiagnosticLine(std::string_view Text) override
		{
			std::cerr << Text << '\n';
		}
	};
	struct FBackend final : IBackendContext, IFrameActivity
	{
		FCapabilities GetCapabilities() const noexcept override
		{
			FCapabilities Capabilities;
			Capabilities.bLayout = true;
			Capabilities.bTextEditing = true;
			return Capabilities;
		}
		bool Synchronize(const FViewport&, const std::vector<FBackendNode>& Value, std::string&) override
		{
			Nodes = Value;
			return true;
		}
		bool Update(double, std::vector<FLayoutBox>& Boxes, std::string&) override
		{
			for (const auto& Node : Nodes)
			{
				Boxes.push_back({Node.Id, {0, 0, 100, 100}, {0, 0, 100, 100}});
			}
			return true;
		}
		bool Render(bool& Presented, std::string&) override
		{
			Presented = false;
			return true;
		}
		bool Close(std::string&) override
		{
			return true;
		}
		bool FocusTextControl(std::uint64_t Id, const FTextInputServices&, std::string&) override
		{
			FocusedEditor = Id;
			return true;
		}
		bool EditText(std::uint64_t, const Platform::FEvent&, FTextEditResult& Result, std::string&) override
		{
			Result = {};
			return true;
		}
		bool HasPendingFrameWork() const noexcept override
		{
			return FocusedEditor != 0;
		}
		std::vector<FBackendNode> Nodes;
		std::uint64_t FocusedEditor = 0;
	};

	void CheckImportPolicy()
	{
		const auto Directory = std::filesystem::absolute("__gui_import_policy__");
		const auto Label = PathUtil::ToUtf8(Directory / "main.vs");
		FEngineConfig Framework;
		std::string Error;
		Require(ConfigureGuiScriptEngine(Framework, Error) && !Framework.ImplicitImportPaths.empty(), Error);
		const auto Library = Framework.ImplicitImportPaths.back();
		std::string FrameworkImport(Library);
		std::replace(FrameworkImport.begin(), FrameworkImport.end(), '\\', '/');
		const std::string SimpleContents = "<Stack><Text id=\"message\" text=\"Literal\"/></Stack>";
		FCompileOptions Options;
		VeroScript::Test::Configure(Options);
		Options.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
		Options.SourceOverlays = {
		    {PathUtil::ToUtf8(Directory / "simple.vswml"), SimpleContents},
		    {PathUtil::ToUtf8(Directory / "advanced.vswml"), "<Stack><ComboBox /></Stack>"},
		    {PathUtil::ToUtf8(Directory / "expression.vswml"), "<Stack bind:gap=\"{2.0}\"/>"},
		    {PathUtil::ToUtf8(Directory / "explicit.vswml"), "<Stack><import src=\"" + FrameworkImport + "\"/></Stack>"}};
		const auto Compile = [&](const char* Name, const char* Source, EGuiScriptImportPolicy Policy)
		{
			FGuiCompilationConfiguration Profile;
			Profile.ImportPolicy = Policy;
			const auto Begin = std::chrono::steady_clock::now();
			auto Compiled = CompileGuiSource(Source, Label, Options, Profile);
			const auto Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Begin).count();
			std::cout << Name << ',' << Compiled.bSuccess << ',' << Compiled.LoadedModulePaths.size() << ',' << Ms << '\n';
			return Compiled;
		};
		const auto Includes = [](const FCompileResult& Compiled, std::string_view Name)
		{
			return std::any_of(Compiled.LoadedModulePaths.begin(), Compiled.LoadedModulePaths.end(),
			    [Name](const auto& Path)
			{
				return PathUtil::ToUtf8(PathUtil::FromUtf8(Path).filename()) == Name;
			});
		};
		const auto Full = Compile("simple-full", "import \"simple.vswml\";void main(){}", EGuiScriptImportPolicy::Full);
		const auto Basic = Compile("simple-basic", "import \"simple.vswml\";void main(){}", EGuiScriptImportPolicy::BasicForSimplePages);
		Require(Full.bSuccess && Includes(Full, "framework.vs") && Includes(Full, "Collections.vs"),
		    "default GUI framework changed: " + Full.Error.Message);
		Require(Basic.bSuccess && Includes(Basic, "Runtime.vs") && Includes(Basic, "Controls.vs") &&
		        !Includes(Basic, "Collections.vs") && !Includes(Basic, "framework.vs") &&
		        Basic.LoadedModulePaths.size() < Full.LoadedModulePaths.size(),
		    "simple page failed to select the reduced dependency graph: " + Basic.Error.Message);
		const auto None = Compile("simple-none", "import \"simple.vswml\";void main(){}", EGuiScriptImportPolicy::None);
		Require(!None.bSuccess && !None.Error.Message.empty() && !Includes(None, "framework.vs"),
		    "None supplied undeclared GUI types or omitted the normal diagnostic");
		for (const auto* Page : {"advanced", "expression"})
		{
			const auto Source = std::string("import \"") + Page + ".vswml\";void main(){}";
			const auto Fallback = Compile(Page, Source.c_str(), EGuiScriptImportPolicy::BasicForSimplePages);
			Require(Fallback.bSuccess && Includes(Fallback, "framework.vs") && Includes(Fallback, "Collections.vs"),
			    "complex page failed to select the full framework: " + Fallback.Error.Message);
		}
		const auto Explicit = Compile("explicit-none", "import \"explicit.vswml\";void main(){}", EGuiScriptImportPolicy::None);
		Require(Explicit.bSuccess && Includes(Explicit, "framework.vs"),
		    "None removed the explicit markup import: " + Explicit.Error.Message);
		const auto PlainNone = Compile("plain-none", "void main(){}", EGuiScriptImportPolicy::None);
		const auto PlainBasic = Compile("plain-basic", "void main(){}", EGuiScriptImportPolicy::BasicForSimplePages);
		Require(PlainNone.bSuccess && PlainBasic.bSuccess && PlainNone.LoadedModulePaths == PlainBasic.LoadedModulePaths &&
		        PlainNone.PreparedProgram && PlainBasic.PreparedProgram &&
		        PlainNone.PreparedProgram->GetFingerprint() != PlainBasic.PreparedProgram->GetFingerprint(),
		    "identical dependency graphs shared cache identity across policies");
	}

	void CheckImportPolicyRuntime()
	{
		const auto Directory = std::filesystem::absolute("__gui_import_policy__");
		const auto Label = PathUtil::ToUtf8(Directory / "main.vs");
		std::string Error;
		FHost Host;
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		Session.SetHotReloadEnabled(true);
		FEngineConfig Config;
		VeroScript::Test::Configure(Config);
		Config.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
		Config.SourceOverlays.push_back({PathUtil::ToUtf8(Directory / "simple.vswml"),
		    "<Stack><Text id=\"message\" text=\"Literal\"/></Stack>"});
		FGuiCompilationConfiguration Profile;
		Profile.ImportPolicy = EGuiScriptImportPolicy::BasicForSimplePages;
		std::shared_ptr<FContext> Context;
		FScriptServices Services;
		Services.CreateContext = [&](const auto&, const auto& Viewport, auto& Failure)
		{
			Context = FContext::Create(std::make_unique<FBackend>(), Viewport, Failure);
			return Context && Context->SetIdleFrameReuseEnabled(true, Failure) ? Context : nullptr;
		};
		Services.IsCurrentProgram = [&](const auto& Owner, std::uint64_t Generation)
		{
			const auto Current = Session.GetDebugProgram();
			return Current.Generation == Generation && Current.Owner.lock() == Owner.lock();
		};
		Require(RegisterScriptBindings(Session.GetBindingRegistry(), std::move(Services), Error) &&
		        ConfigureGuiScriptEngine(Config, Profile, Error), Error);
		Session.ApplyConfig(Config);
		const auto Loaded = Session.LoadSource(R"vs(
import "simple.vswml";
VS::Gui::Context gui = nullptr;
void main()
{
    gui = VS::Gui::Context("test", 100, 100);
    gui.SetRoot(gui.LoadWidget("simple.vswml"));
    gui.Update(0);
    assert(gui.GetRoot().GetChild(0).GetText() == "Literal", "generated page lost its literal");
}
void step(double time) { gui.Update(time); }
void clear() { gui.SetRoot(nullptr); }
)vs", Label);
		Require(Loaded.bSuccess, Loaded.Error.Message);
		const auto Ran = Session.CallFunction("main", {});
		Require(Ran.bSuccess && Context && Context->GetRoot(), Ran.Error.Message);
		const auto Stepped = Session.CallFunction("step", {1.0});
		Require(Stepped.bSuccess && !Context->NeedsFrame(), "scriptless page did not settle: " + Stepped.Error.Message);
		const auto Page = std::weak_ptr<FWidget>(Context->GetRoot());
		const auto Cleared = Session.CallFunction("clear", {});
		Require(Cleared.bSuccess && Page.expired() && Context->NeedsUpdate() && Context->Close(Error),
		    "page removal retained its mounted root or failed to wake: " + Cleared.Error.Message + Error);
	}
	void CheckIdleController()
	{
		const auto Directory = std::filesystem::absolute("__gui_idle_controller__");
		const auto Label = PathUtil::ToUtf8(Directory / "main.vs");
		std::string Error;
		FHost Host;
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		Session.SetHotReloadEnabled(true);
		FEngineConfig Config;
		VeroScript::Test::Configure(Config);
		Config.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
		Config.SourceOverlays = {
		    {PathUtil::ToUtf8(Directory / "page.vswml"),
		        "<Stack><script src='logic.vs' type='Logic'/>"
		        "<Button id='button' on:clicked='{ context.Press(); }'/><TextBox id='editor'/></Stack>"},
		    {PathUtil::ToUtf8(Directory / "logic.vs"), R"vs(
export int Presses = 0;
export class Logic {
public:
	@GuiMethod void Press() { Presses++; }
};
)vs"}};
		std::shared_ptr<FContext> Context;
		bool bCurrentProgramAvailable = true;
		FScriptServices Services;
		Services.CreateContext = [&](const auto&, const auto& Viewport, auto& Failure)
		{
			Context = FContext::Create(std::make_unique<FBackend>(), Viewport, Failure);
			return Context && Context->SetIdleFrameReuseEnabled(true, Failure) ? Context : nullptr;
		};
		Services.IsCurrentProgram = [&](const auto& Owner, const auto Generation)
		{
			const auto Current = Session.GetDebugProgram();
			return bCurrentProgramAvailable && Current.Generation == Generation && Current.Owner.lock() == Owner.lock();
		};
		Services.Invoke = [&](std::string_view Name, const auto& Arguments, auto& Value, auto& Failure)
		{
			const auto Called = Session.CallFunction(Name, Arguments, &Value);
			Failure = Called.Error.Message;
			return Called.bSuccess;
		};
		FGuiCompilationConfiguration Profile;
		Profile.ImportPolicy = EGuiScriptImportPolicy::BasicForSimplePages;
		Require(RegisterScriptBindings(Session.GetBindingRegistry(), std::move(Services), Error) &&
		        ConfigureGuiScriptEngine(Config, Profile, Error), Error);
		Session.ApplyConfig(Config);
		const auto Loaded = Session.LoadSource(R"vs(
import "page.vswml";
import "logic.vs";
VS::Gui::Context gui = nullptr;
void main() {
	gui = VS::Gui::Context("idle", 100, 100);
	gui.SetRoot(gui.LoadWidget("page.vswml"));
	gui.Update(0);
}
void step(double time) { gui.Update(time); }
int count() { return Presses; }
)vs", Label);
		Require(Loaded.bSuccess, Loaded.Error.Message);
		const auto Ran = Session.CallFunction("main");
		Require(Ran.bSuccess && Context && Context->GetRoot(), Ran.Error.Message);
		const auto Root = Context->GetRoot();
		const auto Button = Root->GetChild(0, Error);
		const auto Editor = Root->GetChild(1, Error);
		const auto Update = [&](double Time)
		{
			const auto Stepped = Session.CallFunction("step", {Time});
			Require(Stepped.bSuccess, Stepped.Error.Message);
		};
		const auto Count = [&]()
		{
			FValue Value;
			Require(Session.CallFunction("count", {}, &Value).bSuccess, "event controller count unavailable");
			return std::get<std::int32_t>(Value);
		};
		Require(Button && Editor, Error);
		Update(1);
		bCurrentProgramAvailable = false;
		Require(!Context->NeedsFrame(), "event-only page polls outside the script program");
		bCurrentProgramAvailable = true;
		const bool bActivated = Button->Activate(Error);
		Require(bActivated && Count() == 1, "retained controller did not receive the event: " + Error);
		Platform::FEvent Pointer;
		Pointer.Type = Platform::EEventType::PointerMove;
		Pointer.WindowId = 1;
		Pointer.X = Pointer.Y = 20.0;
		bool Handled = false;
		const bool bMoved = Context->ProcessEvent(Pointer, Handled, Error);
		Require(bMoved, "pointer input failed: " + Error);
		Require(Context->NeedsUpdate(), "input did not wake the event-only page");
		Update(2);
		Require(Context->SetFocus(Editor, Error) && Context->NeedsUpdate(), "input focus did not wake the page: " + Error);
		Update(3);
		Require(Context->NeedsFrame(), "caret activity did not keep the focused editor awake");
		Require(Context->SetFocus({}, Error) && Context->NeedsUpdate(), "clearing focus did not wake the page: " + Error);
		Update(4);
		Require(!Context->NeedsFrame(), "event-only page did not settle after losing focus");
		Require(Context->SetViewport({160, 100, 1}, Error) && Context->NeedsUpdate(), "viewport did not wake the page: " + Error);
		Update(5);
		FAnimationOptions Animation;
		Animation.Duration = 0.2;
		Require(Button->Animate(EProperty::Opacity, 0.5, Animation, Error) && Context->NeedsFrame(),
		    "animation did not wake the event-only page: " + Error);
		Update(5.25);
		bCurrentProgramAvailable = false;
		Require(!Button->Activate(Error), "actual event execution accepted an unavailable program generation");
		bCurrentProgramAvailable = true;
		Require(Count() == 1 && Context->Close(Error), Error);
	}

	void CheckNativeMarkupImportPolicy()
	{
		FMarkupDiagnostic Diagnostic;
		const auto Program = FMarkupProgram::Compile(
		    {"native-import-policy.vswml",
		        "<Widget><script>public: double GapValue = 7.0;</script>"
		        "<Widget id='bound' bind:gap='{ GapValue }'/></Widget>"},
		    {}, Diagnostic);
		Require(Program != nullptr, Diagnostic.Format());

		std::string Error;
		FEngineConfig Framework;
		Require(ConfigureGuiScriptEngine(Framework, Error) && !Framework.ImplicitImportPaths.empty(), Error);
		for (const auto Policy : {EGuiScriptImportPolicy::BasicForSimplePages, EGuiScriptImportPolicy::None})
		{
			FMarkupScriptOptions Options;
			VeroScript::Test::Configure(Options.Engine);
			Options.Engine.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
			Options.Compilation.ImportPolicy = Policy;
			if (Policy == EGuiScriptImportPolicy::None)
			{
				// Caller-provided imports remain enabled with None.
				Options.Engine.ImplicitImportPaths = Framework.ImplicitImportPaths;
				Require(ConfigureGuiScriptEngine(Options.Engine, Options.Compilation, Error), Error);
			}
			auto Root = Program->Create(MakeMarkupScriptFactory(std::move(Options)), Diagnostic);
			Require(Root != nullptr, Diagnostic.Format());
			const auto Bound = FMarkupProgram::Find(Root, "bound");
			auto Context = FContext::Create(std::make_unique<FBackend>(), {100, 100, 1}, Error);
			FPropertyValue Value;
			Require(Bound && Context && Context->SetRoot(Root, Error) && Context->Update(0, Error) &&
			        Bound->Get(EProperty::Gap, Value, Error) && std::get_if<double>(&Value) &&
			        std::get<double>(Value) == 7.0 && Context->Close(Error),
			    "native markup did not evaluate the binding with the selected import policy: " + Error);
		}
	}
} // namespace

int main(int Argc, char** Argv)
{
	try
	{
		const std::string Scenario = Argc > 1 ? Argv[1] : "All";
		Require(Argc <= 2 && (Scenario == "All" || Scenario == "Runtime" || Scenario == "ScriptDiagnostics" || Scenario == "ExpressionDiagnostics" || Scenario == "Artifact" || Scenario == "ImportPolicy" ||
		    Scenario == "ImportPolicyRuntime" || Scenario == "IdleController" || Scenario == "NativeImportPolicy"),
		    "unknown GUI generation scenario: " + Scenario);
		const auto Selected = [&](const char* Name)
		{
			return Scenario == "All" || Scenario == Name;
		};
		std::cout << "GUI generation scenario: " << Scenario << std::endl;
		if (Selected("ImportPolicy"))
		{
			CheckImportPolicy();
			if (Scenario == "ImportPolicy") return 0;
		}
		if (Selected("ImportPolicyRuntime"))
		{
			CheckImportPolicyRuntime();
			if (Scenario == "ImportPolicyRuntime") return 0;
		}
		if (Selected("IdleController"))
		{
			CheckIdleController();
			if (Scenario == "IdleController") return 0;
		}
		if (Selected("NativeImportPolicy"))
		{
			CheckNativeMarkupImportPolicy();
			if (Scenario == "NativeImportPolicy") return 0;
		}
		FHost Host;
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		std::string Error;
		FEngineConfig Config;
		VeroScript::Test::Configure(Config);
		Config.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
		const auto Directory = std::filesystem::absolute("__gui_markup_generation__");
		const auto Base = PathUtil::ToUtf8(Directory / "base.vs");
		const auto Card = PathUtil::ToUtf8(Directory / "card.vswml");
		const auto Main = PathUtil::ToUtf8(Directory / "main.vs");
		std::map<std::string, std::string> Sources;
		Sources[Base] = R"vs(
import "delegate.vs";
export enum class Choice { First, Second };
@GuiWidget export class MountProbe : public VS::Gui::Widget
{
public:
    MountProbe(){auto owner=weak<MountProbe>(this);auto source=std::attribute<double>();source.bind([owner]()->double{return owner.lock().Counter;});SetGap(source);}
    double Counter=1;
protected:
    void OnMounted(){Counter=9;}
};
export struct Measure
{
public:
    double Value=0;
    Measure(int value){Value=value;}
    bool operator ==(Measure other) const{return Value==other.Value;}
};
export Measure ParseMeasure(string source)
{
    if(source=="8cm"){return Measure(80);}
    if(source=="12cm"){return Measure(120);}
    throw "Invalid measurement";
}
@GuiWidget export class ScriptBase : public VS::Gui::Widget
{
public:
    bool Ask(){return Confirm.execute(7i64);}
private:
    @GuiEvent std::delegate<bool,int64> Confirm=std::delegate<bool,int64>();
    @GuiProperty(Style) std::attribute<double> Amount = std::attribute<double>(1);
    @GuiProperty(Style, Mark="counter") int64 Counter = 0;
    @GuiProperty(Style) uint64 Unsigned = 0;
    @GuiProperty(Style) Choice Selection = Choice::First;
    @GuiProperty(Style) string Caption = "default";
    @GuiProperty(Style) VS::Gui::Length Extent = VS::Gui::Length(2);
    @GuiProperty(Style) Measure Measurement = Measure(1);
};
)vs";
		Sources[Card] = R"ml(<component type="Demo::Card" base="ScriptBase" mark="card">
    <import src="base.vs" />
    <script><![CDATA[
    private:
        @GuiProperty(Style) std::attribute<double> Extra = std::attribute<double>(2);
    public:
        @GuiMethod void Bump() { SetAmount(GetAmount() + 1); }
        VS::Gui::Widget GetPart() { return elements.Require("part"); }
    ]]></script>
    <style src="card.vswcss" />
    <template><Widget id="part" class="internal" bind:gap="{ GetAmount() + GetExtra() }" on:pointer-down="Bump" /></template>
</component>)ml";
		Sources[PathUtil::ToUtf8(Directory / "card.vswcss")] =
		    "card { Amount: 11; Extra: 4; counter: 9007199254740993; Unsigned: 18446744073709551615; Selection: "
		    "Second; Caption: 'style text'; Extent: 17px; Measurement: 8cm; } .internal { gap: 19; }";
		Sources[PathUtil::ToUtf8(Directory / "logic.vs")] = R"vs(
export int ExternalCreated = 0;
namespace Helpers
{
    export template<typename T> T Identity(T value){return value;}
}
export class Logic
{
public:
    Logic(){ExternalCreated++;}
    double Count = 4;
    @GuiMethod double Read() const {return Count;}
    @GuiMethod void Increase(){Count++;}
};
)vs";
		const auto External = PathUtil::ToUtf8(Directory / "external.vswml");
		Sources[External] = R"ml(
<Widget>
  <script src="logic.vs" type="Logic" />
  <Widget id="external" bind:gap="{ Count }" on:pointer-down="{ double Count=1; context.Count+=Count; }" />
  <Widget id="capture" bind:gap="{ ([Count = Count + 1]()->double { return Count; })() }" />
  <Widget id="callable" bind:gap="{ ([context, read = Helpers::Identity&lt;double&gt;]()->double { return read(Count); })() }" />
</Widget>)ml";
		Sources[PathUtil::ToUtf8(Directory / "injected.vswml")] = R"ml(<Widget>
    <Widget bind:gap="{ Count }" />
    <Widget id="capture" bind:gap="{ ([Count = Count + 1]()->double { return Count; })() }" />
    <Widget id="callable" bind:gap="{ ([context, read = Helpers::Identity&lt;double&gt;]()->double { return read(Count); })() }" />
</Widget>)ml";
		Sources[PathUtil::ToUtf8(Directory / "values.vswml")] =
		    "<ScriptBase Counter=\"9007199254740993\" Unsigned=\"18446744073709551615\" Selection=\"Second\" "
		    "Measurement=\"12cm\"><import src=\"base.vs\"/></ScriptBase>";
		Sources[PathUtil::ToUtf8(Directory / "inline.vswml")] = R"ml(
<Widget>
  <import src="base.vs" />
  <script><![CDATA[
    private: double Count=8;
    public:
      @GuiMethod optional<double> Read() const{return optional<double>(Count);}
      @GuiMethod void Increase(){Count++;}
      @GuiMethod bool Approve(int64 value){return value==7;}
      @GuiMethod bool Approve(string value){return false;}
  ]]></script>
  <ScriptBase id="value" bind:gap="Read" on:pointer-down="Increase" on:Confirm="Approve" />
</Widget>)ml";
		for (const auto& Source : Sources)
		{
			Config.SourceOverlays.push_back({Source.first, Source.second});
		}
		Config.CompileProcessing.ReadDependency = [Sources](auto Name, auto& Source)
		{
			const auto Found = Sources.find(std::string(Name));
			if (Found == Sources.end())
			{
				return false;
			}
			Source = Found->second;
			return true;
		};
		FScriptServices Services;
		Services.CreateContext = [](const auto&, const auto& Viewport, auto& Failure)
		{
			return FContext::Create(std::make_unique<FBackend>(), Viewport, Failure);
		};
		FGuiCompilationConfiguration GuiConfiguration;
		GuiConfiguration.ValueCodecs.push_back({"Measure", "ParseMeasure", "ParseMeasure"});
		GuiConfiguration.ResourceBindings.push_back(
		    {PathUtil::ToUtf8(Directory / "injected.vswml"), PathUtil::ToUtf8(Directory / "logic.vs"), "Logic"});
		Require(RegisterScriptBindings(Session.GetBindingRegistry(), std::move(Services), Error) &&
		        ConfigureGuiScriptEngine(Config, GuiConfiguration, Error),
		    Error);
		Session.ApplyConfig(Config);
		if (Selected("Runtime"))
		{
			const auto Loaded = Session.LoadSource(R"vs(
import "card.vswml";
import "logic.vs";
import "external.vswml";
import "inline.vswml";
import "injected.vswml";
import "values.vswml";
using namespace VS::Gui;
@GuiWidget export class Derived : public Demo::Card {};
void main()
{
    auto externalFactory=VS::Gui::LoadFactory<VS::Gui::Widget>("external.vswml");
    Logic logic=Logic();
    logic.Count=20;
    bool conflictingContext=false;
    try{externalFactory.Create(logic);}catch(string failure){conflictingContext=true;}
    assert(conflictingContext && ExternalCreated==1,"declared and provided binding contexts were combined");
    auto providedFactory=VS::Gui::LoadFactory<VS::Gui::Widget>("injected.vswml");
    VS::Gui::Widget external=providedFactory.Create(logic);
    assert(ExternalCreated==1 && external.GetChild(0).GetGap()==20, "provided context was not used or was constructed twice");
    assert(external.GetChild(1).GetGap()==21, "lambda capture initializer or its local alias was not qualified correctly");
    assert(external.GetChild(2).GetGap()==20, "ML template function capture lost its enclosing context");
    VS::Gui::Widget defaultExternal=externalFactory.Create();
    assert(ExternalCreated==2 && defaultExternal.GetChild(0).GetGap()==4, "default external context was not constructed");
    logic.Count=25;
    external.Synchronize();
    assert(external.GetChild(0).GetGap()==25 && defaultExternal.GetChild(0).GetGap()==4, "external page contexts were shared");
    assert(external.GetChild(1).GetGap()==26 && defaultExternal.GetChild(1).GetGap()==5,
        "lambda capture initializer stopped following its own page context");
    assert(external.GetChild(2).GetGap()==25 && defaultExternal.GetChild(2).GetGap()==4,
        "ML template function capture stopped following its own dynamic context");
    auto inlineFactory=VS::Gui::LoadFactory<VS::Gui::Widget>("inline.vswml");
    VS::Gui::Widget inlinePage=inlineFactory.Create();
    VS::Gui::Widget secondInline=inlineFactory.Create();
    assert(inlinePage.GetChild(0).GetGap()==8 && secondInline.GetChild(0).GetGap()==8, "private inline page state was not retained");
    assert(cast<ScriptBase>(inlinePage.GetChild(0)).Ask(), "custom returning event or exact overload selection failed");
    auto componentFactory=VS::Gui::LoadFactory<Demo::Card>("card.vswml");
    Demo::Card component=componentFactory.Create();
    assert(component.GetPart().GetGap()==3, "component resource factory did not preserve its concrete type");
    auto injectedFactory=VS::Gui::LoadFactory<VS::Gui::Widget>("injected.vswml");
    VS::Gui::Widget injected=injectedFactory.Create(logic);
    assert(injected.GetChild(0).GetGap()==25, "resource manifest context was not passed to a script-less page");
    bool missingContext=false;
    try{injectedFactory.Create();}catch(string failure){missingContext=true;}
    assert(missingContext, "required context was silently constructed");
    auto valuesFactory=VS::Gui::LoadFactory<ScriptBase>("values.vswml");
    ScriptBase values=valuesFactory.Create();
    assert(values.GetCounter()==9007199254740993i64 && values.GetUnsigned()==18446744073709551615u64 &&
        values.GetSelection()==Choice::Second && values.GetMeasurement().Value==120, "ML value codecs lost precision or type information");
    Derived first = Derived::Create().Amount(5).Extra(3);
    Demo::Card second = Demo::Card::Create().Amount(10);
    assert(first.GetPart().GetGap() == 8 && second.GetPart().GetGap() == 12, "ML typed properties or initial binding");
    MountProbe mounted=MountProbe::Create();
    array<VS::Gui::Widget> children = {first, second,mounted};
    VS::Gui::Widget root = VS::Gui::Widget::Create()[children];
    assert(root.GetChildCount() == 3, "component name scopes collided");
    first.SetAmount(7);
    root.Synchronize();
    assert(first.GetPart().GetGap() == 10 && second.GetPart().GetGap() == 12, "ML instances shared state or became stale");
    VS::Gui::Context gui = VS::Gui::Context("test", 100, 100);
    VS::Gui::Widget loadedPage=gui.LoadWidget("inline.vswml");
    VS::Gui::Widget loadedWithContext=gui.LoadWidget("injected.vswml",logic);
    assert(loadedPage.GetChild(0).GetGap()==8 && loadedWithContext.GetChild(0).GetGap()==25, "context convenience loaders lost caller origin or context");
    gui.SetRoot(root);
    gui.Update(0);
    assert(mounted.GetGap()==9,"plain state changed during mount was not synchronized before first layout");
    assert(first.GetCounter() == 9007199254740993i64 && first.GetUnsigned() == 18446744073709551615u64 &&
        first.GetSelection() == Choice::Second && first.GetCaption() == "style text" && first.GetExtent() == VS::Gui::Length(17),
        "typed CSS codec or integer precision");
    assert(first.GetMeasurement().Value==80, "custom CSS value codec was not called");
    assert(first.GetAmount() == 7 && first.GetExtra() == 3 && second.GetAmount() == 10 && second.GetExtra() == 4,
        "CSS overwrote local values or failed to supply a type default");
    first.ClearAmount();
    first.ClearExtra();
    gui.Update(1);
    assert(first.GetAmount() == 11 && first.GetExtra() == 4 && first.GetPart().GetGap() == 15,
        "custom CSS did not feed generated bindings before layout");
    first.GetPart().ClearGap();
    gui.Update(2);
    assert(first.GetPart().GetGap() == 19, "native CSS fallback after clearing a binding");
    first.GetPart().SetClasses("");
    gui.Update(3);
    assert(first.GetPart().GetGap() == 0 && second.GetPart().GetGap() == 14, "class change or instance isolation");
    gui.SetTheme("theme.vswcss", "Widget { gap: 23px; } :root { --theme-gap: 31px; } #theme-only { gap: var(--theme-gap); }");
    VS::Gui::Widget themeOnly=VS::Gui::Widget::Create().Id("theme-only");
    root.AddChild(themeOnly);
    gui.Update(4);
    assert(themeOnly.GetGap()==31 && first.GetPart().GetGap()==23 && second.GetPart().GetGap()==14,
        "context theme did not reach declarations without styles or overwrote a local stylesheet");
    themeOnly.SetGap(6);
    gui.Update(5);
    assert(themeOnly.GetGap()==6,"theme overwrote a local value");
    themeOnly.ClearGap();
    gui.ClearTheme();
    gui.Update(6);
    assert(themeOnly.GetGap()==0 && first.GetPart().GetGap()==0,"clearing a theme retained stale style values");
    gui.Close();
}
)vs",
			    Main);
			Require(Loaded.bSuccess, Loaded.Error.Message);
			const auto Run = Session.Run();
			Require(Run.bSuccess, Run.Error.Message);
			std::cout << "GUI generation: runtime assertions checked" << std::endl;
		}
		const auto BadPath = PathUtil::ToUtf8(Directory / "bad.vswml");
		const std::string BadMarkup =
		    "<Widget>\n<script><![CDATA[\npublic:\n int Broken(){return UndefinedName;}\n]]></script>\n</Widget>";
		auto BadConfig = Config;
		BadConfig.SourceOverlays.push_back({BadPath, BadMarkup});
		VeroScriptSession Broken(Host);
		VeroScript::Test::Configure(Broken);
		Require(RegisterScriptBindings(Broken.GetBindingRegistry(), Error), Error);
		Broken.ApplyConfig(BadConfig);
		if (Selected("ScriptDiagnostics"))
		{
			const auto Bad = Broken.LoadSource("import \"bad.vswml\";void main(){}", Main);
			Require(!Bad.bSuccess && Bad.Error.Location.FileLabel == BadPath && Bad.Error.Location.Line == 4 &&
			        Bad.Error.Location.Column == 22,
			    "inline script diagnostic did not retain its original ML line and column: " + Bad.Error.Message);
			const auto SyntaxPath = PathUtil::ToUtf8(Directory / "bad-syntax.vswml");
			BadConfig.SourceOverlays.push_back(
			    {SyntaxPath, "<Widget>\n<script><![CDATA[\npublic:\n int Broken(){return (1+);}\n]]></script>\n</Widget>"});
			Broken.ApplyConfig(BadConfig);
			const auto Syntax = Broken.LoadSource("import \"bad-syntax.vswml\";void main(){}", Main);
			Require(!Syntax.bSuccess && Syntax.Error.Location.FileLabel == SyntaxPath && Syntax.Error.Location.Line == 4 &&
			        Syntax.Error.Location.Column > 20,
			    "inline script syntax diagnostic lost its ML source position: " + Syntax.Error.Message);
		}
		const auto CheckMapped = [&](const std::string& Name, const std::string& Source)
		{
			std::cout << "GUI generation: checking " << Name << std::endl;
			const auto Path = PathUtil::ToUtf8(Directory / Name);
			auto Next = Config;
			Next.SourceOverlays.push_back({Path, Source});
			Broken.ApplyConfig(Next);
			const auto Result = Broken.LoadSource("import \"" + Name + "\";void main(){}", Main);
			const auto Offset = Source.find("Missing");
			const auto LineStart = Source.rfind('\n', Offset);
			const auto Column = Offset - (LineStart == std::string::npos ? 0 : LineStart + 1) + 1;
			const auto Line = 1 + std::count(Source.begin(), Source.begin() + Offset, '\n');
			Require(!Result.bSuccess && Result.Error.Location.FileLabel == Path && Result.Error.Location.Line == Line &&
			        Result.Error.Location.Column == Column,
			    "decoded ML expression lost its original position: " + Result.Error.Message + " at " +
			        std::to_string(Result.Error.Location.Line) + ':' +
			        std::to_string(Result.Error.Location.Column));
		};
		if (Selected("ExpressionDiagnostics"))
		{
			CheckMapped("bad-expression.vswml", "<Widget\n bind:gap=\"{ 1 &lt; 2 ? Missing : 0 }\" />");
			CheckMapped("bad-event.vswml", "<Widget\n on:pointer-down=\"{ if(1 &lt; 2){ Missing(); } }\" />");
			CheckMapped("bad-external-expression.vswml", "<Widget>\n<script src=\"logic.vs\" type=\"Logic\"/>\n"
			                                             "<Widget bind:gap=\"{ Count + Missing }\"/></Widget>");
		}
		if (Selected("ScriptDiagnostics"))
		{
			CheckMapped(
			    "bad-entity-script.vswml",
			    "<Widget>\n<script>public: int Broken(){if(1 &lt; 2){return Missing;}return 0;}</script>\n</Widget>");
		}
		if (Selected("Artifact"))
		{
			FCompileOptions Offline;
			VeroScript::Test::Configure(Offline);
			Offline.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
			Offline.SourceOverlays = Config.SourceOverlays;
			Offline.CompileProcessing.ReadDependency = Config.CompileProcessing.ReadDependency;
			auto Checked = CompileGuiFile(PathUtil::ToUtf8(Directory / "inline.vswml"), Offline, GuiConfiguration);
			Require(Checked.bSuccess && Checked.PreparedProgram, "offline ML check failed: " + Checked.Error.Message);
			std::cout << "GUI generation: offline ML checked, compiling artifact" << std::endl;
			auto Artifact = CompileGuiSource(R"vs(
import "inline.vswml";
import "card.vswml";
import "external.vswml";
void main()
{
    VS::Gui::Widget root=VS::Gui::LoadFactory<VS::Gui::Widget>("inline.vswml").Create();
    assert(root.GetChild(0).GetGap()==8,"baked GUI factory lost its script or binding");
    VS::Gui::Widget external=VS::Gui::LoadFactory<VS::Gui::Widget>("external.vswml").Create();
    assert(external.GetChild(2).GetGap()==4,"baked ML template function capture was lost");
    Demo::Card card=VS::Gui::LoadFactory<Demo::Card>("card.vswml").Create();
    VS::Gui::Context gui=VS::Gui::Context("test",100,100);
    gui.SetRoot(card);gui.Update(0);
    assert(card.GetCaption()=="style text" && card.GetMeasurement().Value==80 && card.GetPart().GetGap()==15,
        "source-free stylesheet, relative module base or custom codec was lost");
    gui.Close();
}
)vs",
			    PathUtil::ToUtf8(Directory / "deployed.vs"), Offline, GuiConfiguration);
			Require(Artifact.bSuccess, Artifact.Error.Message);
			FPackageBuildOptions Package;
			Package.PackageName = "gui-framework-test";
			Package.bStripDebugInfo = true;
			std::vector<std::uint8_t> Bytes;
			FGuiAssetOptions Assets;
			Assets.Resources = {PathUtil::ToUtf8(Directory / "asset.png"), PathUtil::ToUtf8(Directory / "font.ttf")};
			Assets.ReadResource = [](const auto&, auto& Data, auto&)
			{
				Data = {1, 2, 3, 4, 5};
				return true;
			};
			ResetGuiArtifactWorkloadCounters();
			ResetPackageWorkloadCounters();
			Require(BakeGuiApplication(Artifact, Package, Assets, Bytes, Error), Error);
			const auto MarkupArtifactStats = GetGuiArtifactWorkloadCounters();
			const auto MarkupCoreStats = GetPackageWorkloadCounters();
			Require(MarkupArtifactStats.ModuleDeepCopies <= 1 &&
			        MarkupArtifactStats.IntermediatePackageEncodes == 0 &&
			        MarkupArtifactStats.IntermediatePackageDecodes == 0 &&
			        MarkupArtifactStats.FinalPackageEncodes == 1 &&
			        MarkupCoreStats.PackageEncodes == 1 &&
			        MarkupCoreStats.PackageDecodes == 0,
			    "markup artifact bake did not use single-pass package encoding");
			const auto LocalPath = PathUtil::ToUtf8(Directory);
			Require(std::search(Bytes.begin(), Bytes.end(), LocalPath.begin(), LocalPath.end()) == Bytes.end(),
			    "release GUI artifact retained its development resource directory");
			FPackageData Deployed;
			Require(ReadPackage({Bytes.data(), Bytes.size()}, Deployed, Error), Error);
			VeroScriptSession Runtime(Host);
			VeroScript::Test::Configure(Runtime);
			FScriptServices ArtifactServices;
			ArtifactServices.CreateContext = [](const auto&, const auto& Viewport, auto& Failure)
			{
				return FContext::Create(std::make_unique<FBackend>(), Viewport, Failure);
			};
			Require(RegisterGuiArtifactBindings(Runtime.GetBindingRegistry(), Deployed, std::move(ArtifactServices), Error),
			    Error);
			FScriptServices AssetProbe;
			Require(ConfigureGuiArtifactServices(Deployed, AssetProbe, Error), Error);
			std::string AssetIdentity;
			std::vector<std::uint8_t> Embedded;
			Require(
			    AssetProbe.ResolveResourceReference(Deployed.Module->EntryModulePath, "asset.png", AssetIdentity, Error) &&
			        AssetProbe.ReadResource(AssetIdentity, Embedded, Error) &&
			        Embedded == std::vector<std::uint8_t>({1, 2, 3, 4, 5}),
			    "relocated asset bytes: " + Error);
			auto PackageLoaded = Runtime.LoadPackage(Deployed, "relocated/gui.vsapp");
			Require(PackageLoaded.bSuccess, PackageLoaded.Error.Message);
			auto Executed = Runtime.Run();
			Require(Executed.bSuccess, "source-free GUI artifact failed: " + Executed.Error.Message);
		}
		if (Selected("Runtime"))
		{
			// GUI-06 & GUI-12 ML scope-ref attributes (tab-index, label-for, context-menu, initial-focus,
			// default-action, cancel-action, description) + compile-time diagnostic on invalid reference.
			FEngineConfig MlConfig;
			VeroScript::Test::Configure(MlConfig);
			MlConfig.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
			const auto MlDir = std::filesystem::absolute("__gui_markup_wave2__");
			const auto PagePath = PathUtil::ToUtf8(MlDir / "wave2.vswml");
			const auto BadRefPath = PathUtil::ToUtf8(MlDir / "badref.vswml");
			const auto MainPath = PathUtil::ToUtf8(MlDir / "main.vs");
			std::map<std::string, std::string> MlSources;
			MlSources[PagePath] = R"ml(<stack>
    <text id="lbl" text="Name" label-for="name-box" />
    <text-box id="name-box" tab-index="0" description="User display name" context-menu="ctx-menu" />
    <popup id="ctx-menu"><button id="ctx-act" text="Copy" /></popup>
    <dialog id="dlg" initial-focus="ok-btn" default-action="ok-btn" cancel-action="cancel-btn">
        <button id="ok-btn" text="OK" tab-index="1" />
        <button id="cancel-btn" text="Cancel" tab-index="2" />
    </dialog>
</stack>)ml";
			MlSources[MainPath] = R"vs(
import "wave2.vswml";
void main()
{
    VS::Gui::Context ctx = VS::Gui::Context("test", 400, 300);
    VS::Gui::Widget root = ctx.LoadWidget("wave2.vswml");
    ctx.SetRoot(root);
    ctx.Update(0);
    VS::Gui::Widget lbl = root.Find("lbl");
    VS::Gui::Widget box = root.Find("name-box");
    VS::Gui::Widget menu = root.Find("ctx-menu");
    VS::Gui::Widget dlg = root.Find("dlg");
    VS::Gui::Widget ok = root.Find("ok-btn");
    VS::Gui::Widget cancel = root.Find("cancel-btn");
    assert(lbl.GetLabelFor() == "name-box" && lbl.GetLabelTarget() == box, "ML label-for failed");
    assert(box.HasTabIndex() && box.GetTabIndex() == 0, "ML tab-index failed");
    assert(box.ResolveDescription() == "User display name", "ML description failed");
    assert(box.GetContextMenu() == menu, "ML context-menu failed");
    assert(dlg.GetInitialFocus() == ok && dlg.GetDefaultAction() == ok && dlg.GetCancelAction() == cancel,
        "ML modal initial-focus/default-action/cancel-action failed");
    ctx.Close();
}
)vs";
			MlSources[BadRefPath] = R"ml(<stack><text id="lbl" label-for="does-not-exist" /></stack>)ml";
			FGuiCompilationConfiguration MlGuiCfg;
			FScriptServices MlSvcs;
			MlSvcs.CreateContext = [](const auto&, const auto& Viewport, auto& Failure)
			{
				struct FExtendedBackend final : public IBackendContext
				{
					FCapabilities GetCapabilities() const noexcept override
					{
						FCapabilities Caps;
						Caps.bLayout = true;
						Caps.bExtendedControls = true;
						Caps.bTextEditing = true;
						return Caps;
					}
					bool Synchronize(const FViewport&, const std::vector<FBackendNode>& Value, std::string&) override
					{
						Nodes = Value;
						return true;
					}
					bool Update(double, std::vector<FLayoutBox>& Layout, std::string&) override
					{
						for (const auto& Node : Nodes)
						{
							Layout.push_back({Node.Id, {0, 0, 100, 100}, {0, 0, 100, 100}});
						}
						return true;
					}
					bool Render(bool& bPresented, std::string&) override
					{
						bPresented = false;
						return true;
					}
					bool Close(std::string&) override { return true; }
					std::vector<FBackendNode> Nodes;
				};
				return FContext::Create(std::make_unique<FExtendedBackend>(), Viewport, Failure);
			};
			VeroScriptSession MlSession(Host);
			VeroScript::Test::Configure(MlSession);
			Require(RegisterScriptBindings(MlSession.GetBindingRegistry(), std::move(MlSvcs), Error) &&
			        ConfigureGuiScriptEngine(MlConfig, Error), Error);
			MlConfig.CompileProcessing.ReadDependency = [MlSources](auto Name, auto& Source)
			{
				const auto Found = MlSources.find(std::string(Name));
				if (Found == MlSources.end())
				{
					return false;
				}
				Source = Found->second;
				return true;
			};
			for (const auto& Entry : MlSources)
			{
				MlConfig.SourceOverlays.push_back({Entry.first, Entry.second});
			}
			MlSession.ApplyConfig(MlConfig);
			const auto GoodLoad = MlSession.LoadSource(MlSources[MainPath], MainPath);
			Require(GoodLoad.bSuccess, "Wave2 ML compile failed: " + GoodLoad.Error.Message);
			const auto GoodRun = MlSession.Run();
			Require(GoodRun.bSuccess, "Wave2 ML runtime failed: " + GoodRun.Error.Message);

			const auto BadLoad = MlSession.LoadSource("import \"badref.vswml\"; void main() {}", PathUtil::ToUtf8(MlDir / "badmain.vs"));
			Require(!BadLoad.bSuccess && BadLoad.Error.Message.find("gui.unknown_scope_reference") != std::string::npos,
			    "Wave2 ML invalid scope reference did not produce gui.unknown_scope_reference: " + BadLoad.Error.Message);

			// GUI-15: Declarative ML collection data entry using component templates & virtual row factories.
			const auto RowCardPath = PathUtil::ToUtf8(MlDir / "RowCard.vswml");
			const auto ListPagePath = PathUtil::ToUtf8(MlDir / "ListPage.vswml");
			const auto ListMainPath = PathUtil::ToUtf8(MlDir / "listmain.vs");
			const auto BadTemplatePath = PathUtil::ToUtf8(MlDir / "badtemplate.vswml");
			const auto BadNonCollectionPath = PathUtil::ToUtf8(MlDir / "badnoncoll.vswml");
			const auto BadRowHeightPath = PathUtil::ToUtf8(MlDir / "badheight.vswml");
			const auto BadChildrenMixPath = PathUtil::ToUtf8(MlDir / "badmix.vswml");

			MlSources[RowCardPath] = R"ml(
<component type="App::RowCard" base="VS::Gui::CollectionItem" mark="row-card">
  <script>
    public:
    string FormatLabel() const { return "Row:" + GetKey(); }
  </script>
  <template>
    <text id="lbl" bind:text="{FormatLabel()}" />
  </template>
</component>
)ml";
			MlSources[ListPagePath] = R"ml(
<stack>
  <import src="RowCard.vswml" />
  <script>
    public:
    array&lt;string&gt; GetItems() const {
      array&lt;string&gt; out = array&lt;string&gt;();
      for (int64 i = 0; i &lt; 20; i++) out.push("k" + to_string(i));
      return out;
    }
  </script>
  <list-view id="vlist" height="90px" bind:items="{GetItems()}" item-template="row-card" row-height="30" overscan="1" />
</stack>
)ml";
			MlSources[ListMainPath] = R"vs(
import "ListPage.vswml";
void main() {
    auto ctx = VS::Gui::Context("test", 400, 200);
    auto page = VS::Gui::LoadFactory<VS::Gui::Widget>("ListPage.vswml").Create();
    ctx.SetRoot(page);
    ctx.Update(0.0);
    ctx.Update(0.016);
    auto list = cast<VS::Gui::ListView>(page.GetChild(0));
    assert(list.IsVirtualized(), "GUI-15 ML list should be virtualized");
    int64 realized = list.GetRealizedRowCount();
    assert(realized > 0 && realized < 20, "GUI-15 ML list should realize only visible+overscan rows");
    list.Select("k1");
    assert(list.GetActualSelectedKey() == "k1", "GUI-15 ML list selection failed");
    ctx.Close();
}
)vs";
			MlSources[BadTemplatePath] = R"ml(<stack><list-view bind:items="{array&lt;string&gt;()}" item-template="text" /></stack>)ml";
			MlSources[BadNonCollectionPath] = R"ml(<stack bind:items="{array&lt;string&gt;()}" />)ml";
			MlSources[BadRowHeightPath] = R"ml(<stack><list-view bind:items="{array&lt;string&gt;()}" row-height="-10" /></stack>)ml";
			MlSources[BadChildrenMixPath] = R"ml(<stack><list-view bind:items="{array&lt;string&gt;()}"><list-item text="x" /></list-view></stack>)ml";

			FEngineConfig CollCfg;
			FScriptServices CollSvcs;
			CollSvcs.CreateContext = [](const auto&, const auto& Viewport, auto& Failure)
			{
				struct FScrollBackend final : public IBackendContext
				{
					FCapabilities GetCapabilities() const noexcept override
					{
						FCapabilities Caps;
						Caps.bLayout = true;
						Caps.bScrolling = true;
						Caps.bExtendedControls = true;
						Caps.bTextEditing = true;
						return Caps;
					}
					bool Synchronize(const FViewport&, const std::vector<FBackendNode>& Value, std::string&) override
					{
						Nodes = Value;
						return true;
					}
					bool Update(double, std::vector<FLayoutBox>& Layout, std::string&) override
					{
						for (const auto& Node : Nodes)
						{
							const double H = Node.Properties.Height.Unit == ELengthUnit::Pixel ? Node.Properties.Height.Value : 90.0;
							Layout.push_back({Node.Id, {0, 0, 400, H}, {0, 0, 400, H}});
						}
						return true;
					}
					bool Render(bool& bPresented, std::string&) override { bPresented = false; return true; }
					bool Close(std::string&) override { return true; }
					std::vector<FBackendNode> Nodes;
				};
				return FContext::Create(std::make_unique<FScrollBackend>(), Viewport, Failure);
			};
			VeroScriptSession CollSession(Host);
			VeroScript::Test::Configure(CollSession);
			Require(RegisterScriptBindings(CollSession.GetBindingRegistry(), std::move(CollSvcs), Error) &&
			        ConfigureGuiScriptEngine(CollCfg, Error), Error);
			CollCfg.CompileProcessing.ReadDependency = [MlSources](auto Name, auto& Source)
			{
				const auto Found = MlSources.find(std::string(Name));
				if (Found == MlSources.end()) return false;
				Source = Found->second;
				return true;
			};
			for (const auto& Entry : MlSources)
			{
				CollCfg.SourceOverlays.push_back({Entry.first, Entry.second});
			}
			CollSession.ApplyConfig(CollCfg);
			const auto ListLoad = CollSession.LoadSource(MlSources[ListMainPath], ListMainPath);
			Require(ListLoad.bSuccess, "GUI-15 ML compile failed: " + ListLoad.Error.Message);
			const auto ListRun = CollSession.Run();
			Require(ListRun.bSuccess, "GUI-15 ML runtime failed: " + ListRun.Error.Message);

			const auto BadTplLoad = CollSession.LoadSource("import \"badtemplate.vswml\"; void main() {}", PathUtil::ToUtf8(MlDir / "badtpl.vs"));
			Require(!BadTplLoad.bSuccess && BadTplLoad.Error.Message.find("gui.invalid_item_template") != std::string::npos,
			    "GUI-15 invalid item-template diagnostic missing: " + BadTplLoad.Error.Message);
			const auto BadNcLoad = CollSession.LoadSource("import \"badnoncoll.vswml\"; void main() {}", PathUtil::ToUtf8(MlDir / "badnc.vs"));
			Require(!BadNcLoad.bSuccess && BadNcLoad.Error.Message.find("gui.collection_data_requires_selection_view") != std::string::npos,
			    "GUI-15 non-collection diagnostic missing: " + BadNcLoad.Error.Message);
			const auto BadRhLoad = CollSession.LoadSource("import \"badheight.vswml\"; void main() {}", PathUtil::ToUtf8(MlDir / "badrh.vs"));
			Require(!BadRhLoad.bSuccess && BadRhLoad.Error.Message.find("gui.invalid_row_height") != std::string::npos,
			    "GUI-15 invalid row-height diagnostic missing: " + BadRhLoad.Error.Message);
			const auto BadMixLoad = CollSession.LoadSource("import \"badmix.vswml\"; void main() {}", PathUtil::ToUtf8(MlDir / "badmix.vs"));
			Require(!BadMixLoad.bSuccess && BadMixLoad.Error.Message.find("gui.collection_items_conflicts_with_children") != std::string::npos,
			    "GUI-15 conflicting children diagnostic missing: " + BadMixLoad.Error.Message);
		}
		// UP-04 (J10): GUI processor capability matrix audit, elements/AddInternalChild
		// member re-processing, and per-module metadata refresh on ordinary body edit.
		{
			VeroScript::FEngineConfig AuditCfg;
			std::string AuditErr;
			Require(ConfigureGuiScriptEngine(AuditCfg, AuditErr) && AuditCfg.CompileProcessing.Registry != nullptr,
			    "UP-04 J10: configure GUI engine: " + AuditErr);
			const auto& Reg = *AuditCfg.CompileProcessing.Registry;
			Require(!Reg.RequiresSyntaxNodes(), "UP-04 J10: GUI registry does not require syntax nodes");
			Require(!Reg.BodyPhaseCanAffectDeclarations(), "UP-04 J10: GUI Bodies phase does not affect declarations");
			Require(!Reg.ReadsBodyInPhase(ECompileProcessingPhase::Types), "UP-04 J10: GUI Types does not read bodies");
			Require(Reg.ReadsBodyInPhase(ECompileProcessingPhase::Members), "UP-04 J10: GUI Members reads BodySource");
			Require(Reg.ReadsBodyInPhase(ECompileProcessingPhase::Bodies), "UP-04 J10: GUI Bodies reads BodySource");

			bool FoundDeclProc = false, FoundMarkupProc = false;
			for (const auto& P : Reg.GetProcessors())
			{
				if (P.ProcessorId == "veroscript.gui.declarations")
				{
					FoundDeclProc = true;
					Require(!P.Capabilities.bRequiresSyntaxNodes && !P.Capabilities.bBodyPhaseCanAffectDeclarations &&
					        P.Capabilities.BodyReadPhases ==
					            (CompilePhaseMask(ECompileProcessingPhase::Members) |
					                CompilePhaseMask(ECompileProcessingPhase::Bodies)),
					    "UP-04 J10: veroscript.gui.declarations capability audit mismatch");
				}
				else if (P.ProcessorId == "veroscript.gui.markup")
				{
					FoundMarkupProc = true;
					Require(!P.Capabilities.bRequiresSyntaxNodes && !P.Capabilities.bBodyPhaseCanAffectDeclarations &&
					        P.Capabilities.BodyReadPhases == CompilePhaseMask(ECompileProcessingPhase::Bodies),
					    "UP-04 J10: veroscript.gui.markup capability audit mismatch");
				}
			}
			Require(FoundDeclProc && FoundMarkupProc, "UP-04 J10: expected both GUI processors registered");

			const auto AuditDir = Directory / "up04_j10_gui_audit";
			std::filesystem::create_directories(AuditDir);
			const auto HelperPath = PathUtil::ToUtf8(AuditDir / "gui_helper.vs");
			const auto WidgetPath = PathUtil::ToUtf8(AuditDir / "gui_widget.vs");
			{
				std::ofstream Out(AuditDir / "gui_helper.vs", std::ios::binary);
				Out << "export int helper_id() { return 1; }\n";
			}
			auto AuditSession = std::make_shared<FCompileReuseSession>();
			FHostBindingRegistry AuditBindings;
			FScriptServices AuditSvcs;
			Require(RegisterScriptBindings(AuditBindings, std::move(AuditSvcs), AuditErr),
			    "UP-04 J10: register GUI bindings: " + AuditErr);
			FCompileOptions AuditOpts;
			AuditOpts.ReuseSession = AuditSession;
			AuditOpts.Bindings = &AuditBindings;
			AuditOpts.ModuleEnvironment = AuditCfg.ModuleEnvironment;
			AuditOpts.CompileProcessing = AuditCfg.CompileProcessing;
			AuditOpts.SourceOverlays = AuditCfg.SourceOverlays;
			for (const auto& Path : AuditCfg.StdlibSearchPaths)
			{
				AuditOpts.StdlibSearchPaths.push_back(Path);
			}
			for (const auto& Path : AuditCfg.ImportPaths)
			{
				AuditOpts.ImportPaths.push_back(Path);
			}
			for (const auto& Path : AuditCfg.ImplicitImportPaths)
			{
				AuditOpts.ImplicitImportPaths.push_back(Path);
			}
			const std::string AuditDirUtf8 = PathUtil::ToUtf8(AuditDir);
			AuditOpts.ImportPaths.push_back(AuditDirUtf8);

			const auto HasScopedHelper = [&](const FPreparedProgram& Prep)
			{
				for (const auto& D : Prep.GetDeclarations())
				{
					if (D.ModulePath == WidgetPath &&
					    D.Name.find("VsguiScopedAddInternalChild") != std::string::npos)
					{
						return true;
					}
				}
				return false;
			};

			const std::string SrcPlain =
			    "import \"gui_helper.vs\";\n"
			    "@GuiWidget class AuditBox : public VS::Gui::Widget {\n"
			    "  public: void Setup() { int k = helper_id(); }\n"
			    "  public: int Calc() { return 10; }\n"
			    "}\nvoid main() { AuditBox b = AuditBox::Create(); }\n";
			const auto ResA = VeroScriptCompile::CompileSource(SrcPlain, WidgetPath, AuditOpts);
			Require(ResA.bSuccess && ResA.PreparedProgram != nullptr,
			    "UP-04 J10: plain GUI widget compile failed: " + ResA.Error.Message);
			Require(!HasScopedHelper(*ResA.PreparedProgram),
			    "UP-04 J10: plain widget without elements/AddInternalChild should not generate scoped child helper");

			// Modifying body to add AddInternalChild must re-process Members and emit VsguiScopedAddInternalChild!
			const std::string SrcWithInternalChild =
			    "import \"gui_helper.vs\";\n"
			    "@GuiWidget class AuditBox : public VS::Gui::Widget {\n"
			    "  public: void Setup() { AddInternalChild(VS::Gui::Widget()); }\n"
			    "  public: int Calc() { return 10; }\n"
			    "}\nvoid main() { AuditBox b = AuditBox::Create(); }\n";
			const auto ResB = VeroScriptCompile::CompileSource(SrcWithInternalChild, WidgetPath, AuditOpts);
			Require(ResB.bSuccess && ResB.PreparedProgram != nullptr,
			    "UP-04 J10: AddInternalChild widget compile failed: " + ResB.Error.Message);
			Require(HasScopedHelper(*ResB.PreparedProgram),
			    "UP-04 J10: adding AddInternalChild must re-process Members and emit scoped child helper");

			// Modifying ordinary un-observed body refreshes only affected module metadata (ReusedMetadataGroups > 0).
			const std::string SrcOrdinaryEdit =
			    "import \"gui_helper.vs\";\n"
			    "@GuiWidget class AuditBox : public VS::Gui::Widget {\n"
			    "  public: void Setup() { AddInternalChild(VS::Gui::Widget()); }\n"
			    "  public: int Calc() { return 20; }\n"
			    "}\nvoid main() { AuditBox b = AuditBox::Create(); }\n";
			const auto ResC = VeroScriptCompile::CompileSource(SrcOrdinaryEdit, WidgetPath, AuditOpts);
			Require(ResC.bSuccess && ResC.PreparedProgram != nullptr,
			    "UP-04 J10: ordinary body edit compile failed: " + ResC.Error.Message);
			Require(ResC.ReuseStatistics.ReusedMetadataGroups > 0,
			    "UP-04 J10: ordinary body edit must reuse untouched modules' metadata groups");
		}
		std::cout << "GUI ML imports, script inheritance and generated bindings passed\n";
		return 0;
	}
	catch (const std::exception& Exception)
	{
		std::cerr << Exception.what() << '\n';
		return 1;
	}
}
