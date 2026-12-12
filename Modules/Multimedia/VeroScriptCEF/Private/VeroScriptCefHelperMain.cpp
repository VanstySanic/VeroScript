// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
#include "include/cef_app.h"
#include "include/cef_render_process_handler.h"
#include "include/cef_v8.h"
#if defined(_WIN32)
#include <windows.h>
#endif

namespace
{
	class FVeroScriptPostMessageHandler final : public CefV8Handler
	{
	public:
		bool Execute(const CefString& Name, CefRefPtr<CefV8Value>, const CefV8ValueList& Arguments,
					 CefRefPtr<CefV8Value>&, CefString& Exception) override
		{
			if (Name != "postMessage")
			{
				return false;
			}
			if (Arguments.empty() || !Arguments[0]->IsString())
			{
				Exception = "veroscript.postMessage expects a string argument";
				return true;
			}
			auto Context = CefV8Context::GetCurrentContext();
			if (Context && Context->GetFrame())
			{
				auto Msg = CefProcessMessage::Create("veroscript.hostMessage");
				Msg->GetArgumentList()->SetString(0, Arguments[0]->GetStringValue());
				Context->GetFrame()->SendProcessMessage(PID_BROWSER, Msg);
			}
			return true;
		}

	private:
		IMPLEMENT_REFCOUNTING(FVeroScriptPostMessageHandler);
	};

	class FVeroScriptHelperApp final : public CefApp, public CefRenderProcessHandler
	{
	public:
		CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }

		void OnContextCreated(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefV8Context> Context) override
		{
			auto Global = Context->GetGlobal();
			auto BridgeObj = CefV8Value::CreateObject(nullptr, nullptr);
			CefRefPtr<CefV8Handler> Handler = new FVeroScriptPostMessageHandler();
			auto PostFn = CefV8Value::CreateFunction("postMessage", Handler);
			BridgeObj->SetValue("postMessage", PostFn, V8_PROPERTY_ATTRIBUTE_NONE);
			Global->SetValue("veroscript", BridgeObj, V8_PROPERTY_ATTRIBUTE_NONE);
		}

	private:
		IMPLEMENT_REFCOUNTING(FVeroScriptHelperApp);
	};
} // namespace

#if defined(_WIN32)
int WINAPI wWinMain(HINSTANCE Instance, HINSTANCE, LPWSTR, int)
{
	CefMainArgs MainArgs(Instance);
	CefRefPtr<FVeroScriptHelperApp> App = new FVeroScriptHelperApp();
	return CefExecuteProcess(MainArgs, App.get(), nullptr);
}
#else
int main(int Argc, char** Argv)
{
	CefMainArgs MainArgs(Argc, Argv);
	CefRefPtr<FVeroScriptHelperApp> App = new FVeroScriptHelperApp();
	return CefExecuteProcess(MainArgs, App.get(), nullptr);
}
#endif
#else
int main()
{
	return 0;
}
#endif
