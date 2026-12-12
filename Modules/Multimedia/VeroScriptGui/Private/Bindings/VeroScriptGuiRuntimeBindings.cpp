// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiRuntimeBindings.h"
#include "VeroScriptBackendSelection.h"
#include "VeroScriptGuiLocalization.h"
#include "VeroScriptGuiMarkup.h"

namespace VeroScript::Gui::ScriptBindings
{
	bool RegisterRuntimeBindings(IBindingTarget &Registry, const std::shared_ptr<FBridge> &Bridge,
	    std::string &Error)
	{
		const auto Void = FNativeTypeDesc::Scalar(ENativeType::Void);
		const auto Bool = FNativeTypeDesc::Scalar(ENativeType::Bool);
		const auto String = FNativeTypeDesc::Scalar(ENativeType::String);
		const auto Double = FNativeTypeDesc::Scalar(ENativeType::Double);
		const auto Int64 = FNativeTypeDesc::Scalar(ENativeType::Int64);
		const auto NativeWidget = FNativeTypeDesc::Host(TypeNames[0]);
		const auto NativeContext = FNativeTypeDesc::Host(TypeNames[6]);
		const auto NativeApplication = FNativeTypeDesc::Host(TypeNames[7]);
		if (!Member(Registry, Bridge->Types[0], "GetMountGeneration", EHostMemberKind::Method, Int64, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = static_cast<std::int64_t>(Widget->GetMountGeneration());
			return true;
		}, Error, true))
		{
			return false;
		}
		if (!Member(Registry, Bridge->Types[0], "GetContext", EHostMemberKind::Method, NativeContext, {},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Context = Widget->GetContext();
			Out = Context ? Make(Bridge, 6, FContextView{std::move(Context), {}}) : FValue(FHostObjectHandle{});
			return true;
		}, Error))
		{
			return false;
		}
		for (const bool Input : {false, true})
		{
			if (!Member(Registry, Bridge->Types[0], Input ? "HasActiveInput" : "HasLayout", EHostMemberKind::Method,
			        Bool, {}, [Input](const auto &Call, auto &Out, auto &Failure)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Failure = "gui.widget_expired";
					return false;
				}
				Out = Input ? Widget->HasActiveInput() : Widget->HasLayout();
				return true;
			}, Error, true))
			{
				return false;
			}
		}
		if (!Member(
		        Registry, Bridge->Types[6], "LoadFont", EHostMemberKind::Method, Void,
		        {String, String, FNativeTypeDesc::Scalar(ENativeType::Int), Bool, Bool,
		            FNativeTypeDesc::Scalar(ENativeType::Int)},
		        [](const auto &Call, auto &, auto &Failure)
		{
			FFontFace Font;
			Font.Source = std::get<std::string>(Call.Args[1]);
			Font.Family = std::get<std::string>(Call.Args[2]);
			Font.Weight = std::get<std::int32_t>(Call.Args[3]);
			Font.bItalic = std::get<bool>(Call.Args[4]);
			Font.bFallback = std::get<bool>(Call.Args[5]);
			Font.FaceIndex = std::get<std::int32_t>(Call.Args[6]);
			return static_cast<const FContextView *>(Call.HostThis)->Context->LoadFont(Font, Failure);
		},
		        Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "SetLocalization", EHostMemberKind::Method, Void,
		        {FNativeTypeDesc::Function("fn()->std.i18n.context")},
		        [](const auto &Call, auto &, auto &Error)
		{
			if (!Call.ScriptInvoker)
			{
				Error = "gui.script_invoker_missing";
				return false;
			}
			std::vector<FValue> Arguments;
			FValue Supplied;
			if (!Call.ScriptInvoker->InvokeCallable(std::get<FFunctionHandle>(Call.Args[1]), Arguments,
			        Supplied, Error))
			{
				return false;
			}
			std::shared_ptr<I18n::FI18nContext> Value;
			I18n::FI18nError Failure;
			if (!I18n::FromScriptValue(Supplied, Value, Failure))
			{
				Error = Failure.Diagnostic.Message;
				return false;
			}
			return SetLocalization(static_cast<const FContextView *>(Call.HostThis)->Context, std::move(Value),
			    Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "ReadLocalizationSnapshot", EHostMemberKind::Method, Void,
		        {FNativeTypeDesc::Function("fn(std.i18n.snapshot)->void")},
		        [](const auto &Call, auto &, auto &Error)
		{
			if (!Call.ScriptInvoker)
			{
				Error = "gui.script_invoker_missing";
				return false;
			}
			auto Snapshot =
			    GetLocalizationSnapshot(static_cast<const FContextView *>(Call.HostThis)->Context, Error);
			if (!Snapshot.IsValid())
			{
				return false;
			}
			I18n::FI18nError Failure;
			FValue Value;
			if (!I18n::ToScriptValue(Snapshot, Value, Failure))
			{
				Error = Failure.Diagnostic.Message;
				return false;
			}
			std::vector<FValue> Arguments{std::move(Value)};
			FValue Ignored;
			return Call.ScriptInvoker->InvokeCallable(std::get<FFunctionHandle>(Call.Args[1]), Arguments,
			    Ignored, Error);
		},
		        Error, true))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "SetTheme", EHostMemberKind::Method, Void, {String, String},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			const auto Services = ActiveScriptServices(*Bridge, Call.ScriptInvoker);
			FMarkupDiagnostic Diagnostic;
			auto Sheet = FStyleSheet::CompileTyped(
			    {std::get<std::string>(Call.Args[1]), std::get<std::string>(Call.Args[2])}, Diagnostic,
			    Services.ResolveResourceReference);
			if (!Sheet)
			{
				Error = Diagnostic.Format();
				return false;
			}
			return static_cast<const FContextView *>(Call.HostThis)->Context->SetTheme(std::move(Sheet), Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "ClearTheme", EHostMemberKind::Method, Void, {},
		        [](const auto &Call, auto &, auto &Error)
		{
			return static_cast<const FContextView *>(Call.HostThis)->Context->SetTheme({}, Error);
		}, Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "__NativeContext", EHostMemberKind::Constructor, NativeContext,
		        {String, Int64, Int64, Double},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto Services = ActiveScriptServices(*Bridge, Call.ScriptInvoker, true);
			auto BackendName = std::get<std::string>(Call.Args[0]);
			if (BackendName.empty())
			{
				BackendName = Services.DefaultBackend ? Services.DefaultBackend("gui") : "rmlui";
			}
			FViewport Viewport{std::get<std::int64_t>(Call.Args[1]), std::get<std::int64_t>(Call.Args[2]),
			    std::get<double>(Call.Args[3])};
			if (!ValidateViewport(Viewport, Error))
			{
				return false;
			}
			std::shared_ptr<FContext> Context;
			if (Services.CreateContext)
			{
				Context = Services.CreateContext(BackendName, Viewport, Error);
			}
			else
			{
				auto Factories = Services.Application;
				if (Services.ResolveApplicationFactories &&
				    !Services.ResolveApplicationFactories(Factories, Error))
				{
					return false;
				}
				if (!Factories.Gui)
				{
					Error = "gui.context_factory_unavailable: " + BackendName;
					return false;
				}
				if (std::get<std::string>(Call.Args[0]).empty() &&
				    (!Services.DefaultBackend || BackendName.empty()) && Factories.DefaultBackend)
				{
					BackendName = Factories.DefaultBackend("gui");
				}
				if (BackendName.empty())
				{
					BackendName = "rmlui";
				}
				FBackendOptions Options;
				const auto Resolve = [&](std::string_view Role, const char *Default, const auto &Factory, auto &Service)
				{
					auto Explicit = Services.DefaultBackend ? Services.DefaultBackend(Role) : std::string{};
					if (Explicit.empty() && Factories.DefaultBackend)
					{
						Explicit = Factories.DefaultBackend(Role);
					}
					const auto Name = Explicit.empty() ? std::string(Default) : Explicit;
					if (Name == DisabledBackend)
					{
						return true;
					}
					if (Factory)
					{
						Service = Factory(Name, Error);
						if (Service) return true;
					}
					else if (Explicit.empty() || Name == AutomaticBackend)
					{
						return true;
					}
					if (Error.empty())
					{
						Error = "gui.provider_unavailable: " + std::string(Role) + '/' + Name;
					}
					return false;
				};
				if (!Resolve("image", "stb", Factories.Image, Options.Images) ||
				    !Resolve("font", Font::DefaultBackendId, Factories.Font, Options.Fonts) ||
				    !Resolve("text-layout", Font::DefaultBackendId, Factories.TextLayout, Options.TextLayouts))
				{
					return false;
				}
				auto Backend = Factories.Gui(BackendName, Options, Error);
				if (Backend)
				{
					Context = FContext::Create(std::move(Backend), Viewport, Error);
				}
			}
			if (!Context)
			{
				if (Error.empty())
				{
					Error = "gui.context_factory_unavailable: " + BackendName;
				}
				return false;
			}
			if (Services.ReadResource &&
			    !Context->SetResourceReader(Services.ReadResource, Error))
			{
				return false;
			}
			if (!AttachBindingUpdates(Bridge, Context, Error)) return false;
			Out = Make(Bridge, 6, FContextView{std::move(Context), {}});
			return true;
		},
		        Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "SetRoot", EHostMemberKind::Method, Void, {NativeWidget},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto &Context = static_cast<const FContextView *>(Call.HostThis)->Context;
			const auto &Handle = std::get<FHostObjectHandle>(Call.Args[1]);
			return Context->SetRoot(Handle ? Payload<FWidgetView>(Call.Args[1]).lock() : nullptr, Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetRoot", EHostMemberKind::Method, NativeWidget, {},
		        [Bridge](const auto &Call, auto &Out, auto &)
		{
			const auto Root = static_cast<const FContextView *>(Call.HostThis)->Context->GetRoot();
			Out = Root ? Make(Bridge, 0, std::weak_ptr<FWidget>(Root)) : FValue(FHostObjectHandle{});
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "Update", EHostMemberKind::Method, Void, {Double},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto &Context = static_cast<const FContextView *>(Call.HostThis)->Context;
			return AttachBindingUpdates(Bridge, Context, Error) &&
			    Context->Update(std::get<double>(Call.Args[1]), Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "SetViewport", EHostMemberKind::Method, Void, {Int64, Int64, Double},
		        [](const auto &Call, auto &, auto &Error)
		{
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->SetViewport({std::get<std::int64_t>(Call.Args[1]),
			                               std::get<std::int64_t>(Call.Args[2]), std::get<double>(Call.Args[3])},
			        Error);
		},
		        Error))
		{
			return false;
		}
		for (const auto *Name : {"Render", "Close", "IsOpen"})
		{
			if (!Member(
			        Registry, Bridge->Types[6], Name, EHostMemberKind::Method, Bool, {},
			        [Bridge, Name = std::string(Name)](const auto &Call, auto &Out, auto &Error)
			{
				FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
				const auto &Context = static_cast<const FContextView *>(Call.HostThis)->Context;
				bool Value = false;
				if (Name == "Render")
				{
					if (!Context->Render(Value, Error))
					{
						return false;
					}
				}
				else if (Name == "Close")
				{
					if (!Context->Close(Error))
					{
						return false;
					}
					Value = true;
				}
				else
				{
					Value = Context->IsOpen();
				}
				Out = Value;
				return true;
			},
			        Error))
			{
				return false;
			}
		}
		if (!Member(
		        Registry, Bridge->Types[6], "ProcessEvent", EHostMemberKind::Method, Bool,
		        {FNativeTypeDesc::Host(TypeNames[5])},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			FEventResult Result;
			const auto &Snapshot = Payload<std::shared_ptr<FScriptEvent>>(Call.Args[1]);
			if (!static_cast<const FContextView *>(Call.HostThis)
			        ->Context->ProcessEvent(Snapshot->Input, Result, Error))
			{
				return false;
			}
			Out = Result.bHandled;
			return true;
		},
		        Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "SetFocus", EHostMemberKind::Method, Void, {NativeWidget},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto &Handle = std::get<FHostObjectHandle>(Call.Args[1]);
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->SetFocus(Handle ? Payload<FWidgetView>(Call.Args[1]).lock() : nullptr, Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetFocus", EHostMemberKind::Method, NativeWidget, {},
		        [Bridge](const auto &Call, auto &Out, auto &)
		{
			const auto Value = static_cast<const FContextView *>(Call.HostThis)->Context->GetFocus();
			Out = Value ? Make(Bridge, 0, std::weak_ptr<FWidget>(Value)) : FValue(FHostObjectHandle{});
			return true;
		},
		        Error))
		{
			return false;
		}
		for (const bool Capture : {false, true})
		{
			std::vector<FNativeTypeDesc> Parameters{FNativeTypeDesc::Host(TypeNames[5])};
			if (Capture)
			{
				Parameters.push_back(NativeWidget);
			}
			if (!Member(
			        Registry, Bridge->Types[6], Capture ? "CapturePointer" : "ReleasePointer", EHostMemberKind::Method,
			        Void, std::move(Parameters),
			        [Capture](const auto &Call, auto &, auto &Error)
			{
				const auto &Context = static_cast<const FContextView *>(Call.HostThis)->Context;
				const auto &Input = Payload<std::shared_ptr<FScriptEvent>>(Call.Args[1])->Input;
				const auto Pointer = FPointerIdentity::FromEvent(Input);
				return Capture
				    ? Context->CapturePointer(Pointer, Payload<FWidgetView>(Call.Args[2]).lock(), Error)
				    : Context->ReleasePointer(Pointer, Error);
			},
			        Error))
			{
				return false;
			}
		}
		if (!Member(
		        Registry, Bridge->Types[6], "Post", EHostMemberKind::Method, Void,
		        {FNativeTypeDesc::Function("fn()->void")},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			if (!Call.ScriptInvoker)
			{
				Error = "gui.script_invoker_missing";
				return false;
			}
			const std::weak_ptr<const void> Program = Call.ScriptInvoker->GetProgramOwner();
			const auto Generation = Call.ScriptInvoker->GetProgramGeneration();
			FValueRoot Callback;
			if (!Call.ScriptInvoker->RetainForGeneration(Call.Args[1], Callback, Error))
			{
				return false;
			}
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->Post(
			        [Owner = std::weak_ptr<FBridge>(Bridge), Program, Generation,
			            Callback = std::move(Callback)](auto &Failure)
			{
				const auto Bridge = Owner.lock();
				if (!Bridge)
				{
					Failure = "gui.script_context_closed";
					return false;
				}
				if (!CheckScriptProgram(*Bridge, Program, Generation, Failure))
				{
					return false;
				}
				const auto *Value = Bridge->ReadRoot(Callback);
				if (!Value)
				{
					Failure = "gui.stale_script_callback";
					return false;
				}
				FValue Ignored;
				if (Bridge->Runtime().Invoker)
				{
					std::vector<FValue> Args;
					return Bridge->Runtime().Invoker->InvokeCallable(std::get<FFunctionHandle>(*Value), Args,
					    Ignored, Failure);
				}
				if (Bridge->Services.Invoke)
				{
					std::vector<FValue> Args{*Value};
					return Bridge->Services.Invoke("VS.Gui.Internal.DispatchWork", Args, Ignored, Failure);
				}
				Failure = "gui.script_execution_bridge_unavailable";
				return false;
			},
			        Error);
		},
		        Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "ShowFileDialog", EHostMemberKind::Method, Int64,
		        {FNativeTypeDesc::Scalar(ENativeType::Int), String, String, String, String,
		            FNativeTypeDesc::ArrayOf("string"), FNativeTypeDesc::ArrayOf("string"), Bool,
		            FNativeTypeDesc::Function("fn(int64,int,int,int,string,int64)->void")},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			if (!Call.ScriptInvoker)
			{
				Error = "gui.script_invoker_missing";
				return false;
			}
			const auto KindValue = std::get<std::int32_t>(Call.Args[1]);
			if (KindValue < 0 || KindValue > static_cast<int>(Platform::EFileDialogKind::OpenFolder))
			{
				Error = "gui.invalid_file_dialog_options";
				return false;
			}
			const auto &FilterNames = std::get<FDynamicArrayHandle>(Call.Args[6]);
			const auto &FilterPatterns = std::get<FDynamicArrayHandle>(Call.Args[7]);
			if (!FilterNames || !FilterPatterns || FilterNames->Elements.size() != FilterPatterns->Elements.size())
			{
				Error = "gui.invalid_file_dialog_options";
				return false;
			}
			Platform::FFileDialogOptions Options;
			Options.Kind = static_cast<Platform::EFileDialogKind>(KindValue);
			Options.Title = std::get<std::string>(Call.Args[2]);
			Options.DefaultLocation = std::get<std::string>(Call.Args[3]);
			Options.AcceptLabel = std::get<std::string>(Call.Args[4]);
			Options.CancelLabel = std::get<std::string>(Call.Args[5]);
			Options.bAllowMultiple = std::get<bool>(Call.Args[8]);
			Options.Filters.reserve(FilterNames->Elements.size());
			for (std::size_t Index = 0; Index < FilterNames->Elements.size(); ++Index)
			{
				Platform::FFileDialogFilter Filter;
				Filter.Name = std::get<std::string>(FilterNames->Elements[Index]);
				Filter.Pattern = std::get<std::string>(FilterPatterns->Elements[Index]);
				Options.Filters.push_back(std::move(Filter));
			}
			const std::weak_ptr<const void> Program = Call.ScriptInvoker->GetProgramOwner();
			const auto Generation = Call.ScriptInvoker->GetProgramGeneration();
			auto CallbackRoot = std::make_shared<FValueRoot>();
			if (!Call.ScriptInvoker->RetainForGeneration(Call.Args[9], *CallbackRoot, Error))
			{
				return false;
			}
			std::uint64_t RequestId = 0;
			const bool bOk = static_cast<const FContextView *>(Call.HostThis)
			    ->Context->ShowFileDialog(
			        Options,
			        [Owner = std::weak_ptr<FBridge>(Bridge), Program, Generation,
			            CallbackRoot = std::move(CallbackRoot)](const Platform::FFileDialogResult &Result)
			{
				const auto LockedBridge = Owner.lock();
				if (!LockedBridge)
				{
					return;
				}
				std::string Failure;
				if (!CheckScriptProgram(*LockedBridge, Program, Generation, Failure))
				{
					return;
				}
				const auto *Value = LockedBridge->ReadRoot(*CallbackRoot);
				if (!Value)
				{
					return;
				}
				auto &Runtime = LockedBridge->Runtime();
				struct FPathsScope
				{
					const std::vector<std::string> *&Slot;
					const std::vector<std::string> *Previous;
					FPathsScope(const std::vector<std::string> *&InSlot, const std::vector<std::string> *Current)
					    : Slot(InSlot), Previous(InSlot)
					{
						Slot = Current;
					}
					~FPathsScope()
					{
						Slot = Previous;
					}
				} PathsGuard(Runtime.ActiveFileDialogPaths, &Result.Paths);
				FValue Ignored;
				bool bInvoked = false;
				if (Runtime.Invoker)
				{
					std::vector<FValue> Args{static_cast<std::int64_t>(Result.RequestId),
					    static_cast<std::int32_t>(Result.Kind), static_cast<std::int32_t>(Result.Status),
					    Result.FilterIndex, Result.Error, static_cast<std::int64_t>(Result.Paths.size())};
					bInvoked = Runtime.Invoker->InvokeCallable(std::get<FFunctionHandle>(*Value), Args, Ignored,
					    Failure);
				}
				else if (LockedBridge->Services.Invoke)
				{
					std::vector<FValue> Args{*Value, static_cast<std::int64_t>(Result.RequestId),
					    static_cast<std::int32_t>(Result.Kind), static_cast<std::int32_t>(Result.Status),
					    Result.FilterIndex, Result.Error, static_cast<std::int64_t>(Result.Paths.size())};
					bInvoked = LockedBridge->Services.Invoke("VS.Gui.Internal.DispatchFileDialog", Args, Ignored,
					    Failure);
				}
				else
				{
					Failure = "gui.script_execution_bridge_unavailable";
				}
				if (!bInvoked)
				{
					throw std::runtime_error(Failure.empty() ? "gui.file_dialog_callback_failed" : Failure);
				}
			},
			        RequestId, Error);
			if (!bOk)
			{
				return false;
			}
			Out = static_cast<std::int64_t>(RequestId);
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetFileDialogResultPath", EHostMemberKind::Method, String, {Int64},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto *Paths = Bridge->Runtime().ActiveFileDialogPaths;
			const auto Index = std::get<std::int64_t>(Call.Args[1]);
			if (!Paths || Index < 0 || static_cast<std::size_t>(Index) >= Paths->size())
			{
				Failure = "gui.invalid_index: file dialog path index out of range";
				return false;
			}
			Out = (*Paths)[static_cast<std::size_t>(Index)];
			return true;
		},
		        Error, true))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[6], "RegisterCommand", EHostMemberKind::Method, Int64,
		        {String, FNativeTypeDesc::Scalar(ENativeType::Int), FNativeTypeDesc::Scalar(ENativeType::Unsigned),
		            Bool, Bool, NativeWidget, FNativeTypeDesc::Function("fn()->bool"),
		            FNativeTypeDesc::Function("fn()->void")},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			if (!Call.ScriptInvoker)
			{
				Error = "gui.script_invoker_missing";
				return false;
			}
			const auto &ExecuteFn = std::get<FFunctionHandle>(Call.Args[8]);
			if (!ExecuteFn)
			{
				Error = "gui.invalid_command";
				return false;
			}
			const std::weak_ptr<const void> Program = Call.ScriptInvoker->GetProgramOwner();
			const auto Generation = Call.ScriptInvoker->GetProgramGeneration();
			auto ExecuteRoot = std::make_shared<FValueRoot>();
			if (!Call.ScriptInvoker->RetainForGeneration(Call.Args[8], *ExecuteRoot, Error))
			{
				return false;
			}
			std::shared_ptr<FValueRoot> CanExecuteRoot;
			if (std::get<FFunctionHandle>(Call.Args[7]))
			{
				CanExecuteRoot = std::make_shared<FValueRoot>();
				if (!Call.ScriptInvoker->RetainForGeneration(Call.Args[7], *CanExecuteRoot, Error))
				{
					return false;
				}
			}
			FCommandBinding Binding;
			Binding.Command = std::get<std::string>(Call.Args[1]);
			Binding.Shortcut.Key = static_cast<Platform::EKey>(std::get<std::int32_t>(Call.Args[2]));
			Binding.Shortcut.Modifiers = std::get<std::uint32_t>(Call.Args[3]);
			Binding.Shortcut.bPrimaryModifier = std::get<bool>(Call.Args[4]);
			Binding.Shortcut.bAllowRepeat = std::get<bool>(Call.Args[5]);
			if (const auto &ScopeHandle = std::get<FHostObjectHandle>(Call.Args[6]))
			{
				Binding.Scope = Payload<FWidgetView>(Call.Args[6]).lock();
				Binding.bHasScope = true;
			}
			if (CanExecuteRoot)
			{
				Binding.CanExecute = [Owner = std::weak_ptr<FBridge>(Bridge), Program, Generation,
				                         CanExecuteRoot = std::move(CanExecuteRoot)]() -> bool
				{
					const auto LockedBridge = Owner.lock();
					if (!LockedBridge)
					{
						return false;
					}
					std::string Failure;
					if (!CheckScriptProgram(*LockedBridge, Program, Generation, Failure))
					{
						return false;
					}
					const auto *Value = LockedBridge->ReadRoot(*CanExecuteRoot);
					if (!Value)
					{
						return false;
					}
					FValue Result;
					bool bInvoked = false;
					if (LockedBridge->Runtime().Invoker)
					{
						std::vector<FValue> Args;
						bInvoked = LockedBridge->Runtime().Invoker->InvokeCallable(
						    std::get<FFunctionHandle>(*Value), Args, Result, Failure);
					}
					else if (LockedBridge->Services.Invoke)
					{
						std::vector<FValue> Args{*Value};
						bInvoked = LockedBridge->Services.Invoke("VS.Gui.Internal.DispatchCommandCanExecute", Args,
						    Result, Failure);
					}
					if (!bInvoked)
					{
						throw std::runtime_error(Failure.empty() ? "gui.command_callback_failed" : Failure);
					}
					return std::holds_alternative<bool>(Result) && std::get<bool>(Result);
				};
			}
			Binding.Execute = [Owner = std::weak_ptr<FBridge>(Bridge), Program, Generation,
			                      ExecuteRoot = std::move(ExecuteRoot)](std::string &Failure) -> bool
			{
				const auto LockedBridge = Owner.lock();
				if (!LockedBridge)
				{
					Failure.clear();
					return true;
				}
				if (!CheckScriptProgram(*LockedBridge, Program, Generation, Failure))
				{
					Failure.clear();
					return true;
				}
				const auto *Value = LockedBridge->ReadRoot(*ExecuteRoot);
				if (!Value)
				{
					Failure.clear();
					return true;
				}
				FValue Ignored;
				if (LockedBridge->Runtime().Invoker)
				{
					std::vector<FValue> Args;
					return LockedBridge->Runtime().Invoker->InvokeCallable(std::get<FFunctionHandle>(*Value), Args,
					    Ignored, Failure);
				}
				if (LockedBridge->Services.Invoke)
				{
					std::vector<FValue> Args{*Value};
					return LockedBridge->Services.Invoke("VS.Gui.Internal.DispatchCommandExecute", Args, Ignored,
					    Failure);
				}
				Failure = "gui.script_execution_bridge_unavailable";
				return false;
			};
			std::uint64_t RegistrationId = 0;
			if (!static_cast<const FContextView *>(Call.HostThis)
			        ->Context->RegisterCommand(std::move(Binding), RegistrationId, Error))
			{
				return false;
			}
			Out = static_cast<std::int64_t>(RegistrationId);
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "UnregisterCommand", EHostMemberKind::Method, Void, {Int64},
		        [](const auto &Call, auto &, auto &Error)
		{
			const auto Id = std::get<std::int64_t>(Call.Args[1]);
			if (Id < 0)
			{
				Error = "gui.invalid_command";
				return false;
			}
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->UnregisterCommand(static_cast<std::uint64_t>(Id), Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "ExecuteCommand", EHostMemberKind::Method, Void, {String},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->ExecuteCommand(std::get<std::string>(Call.Args[1]), Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "OpenContextMenu", EHostMemberKind::Method, Void,
		        {NativeWidget, NativeWidget, Bool, Double, Double},
		        [Bridge](const auto &Call, auto &, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto &MenuHandle = std::get<FHostObjectHandle>(Call.Args[1]);
			const auto &TargetHandle = std::get<FHostObjectHandle>(Call.Args[2]);
			const auto Menu = MenuHandle ? Payload<FWidgetView>(Call.Args[1]).lock() : nullptr;
			const auto Target = TargetHandle ? Payload<FWidgetView>(Call.Args[2]).lock() : nullptr;
			std::optional<std::pair<double, double>> Position;
			if (std::get<bool>(Call.Args[3]))
			{
				Position = std::make_pair(std::get<double>(Call.Args[4]), std::get<double>(Call.Args[5]));
			}
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->OpenContextMenu(Menu, Target, Position, Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetContextMenuTarget", EHostMemberKind::Method, NativeWidget, {},
		        [Bridge](const auto &Call, auto &Out, auto &)
		{
			const auto Target = static_cast<const FContextView *>(Call.HostThis)->Context->GetContextMenuTarget();
			Out = Target ? Make(Bridge, 0, std::weak_ptr<FWidget>(Target)) : FValue(FHostObjectHandle{});
			return true;
		},
		        Error))
		{
			return false;
		}
		const auto Int = FNativeTypeDesc::Scalar(ENativeType::Int);
		const auto StringArray = FNativeTypeDesc::ArrayOf("string");
		if (!Member(
		        Registry, Bridge->Types[6], "GetWindowId", EHostMemberKind::Method, Int64, {},
		        [](const auto &Call, auto &Out, auto &)
		{
			Out = static_cast<std::int64_t>(static_cast<const FContextView *>(Call.HostThis)->Context->GetWindowId());
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetWindowState", EHostMemberKind::Method, Int, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			Platform::EWindowState State = Platform::EWindowState::Normal;
			if (!static_cast<const FContextView *>(Call.HostThis)->Context->GetWindowState(State, Failure))
			{
				return false;
			}
			Out = static_cast<std::int32_t>(State);
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "MaximizeWindow", EHostMemberKind::Method, Void, {},
		        [](const auto &Call, auto &, auto &Failure)
		{
			return static_cast<const FContextView *>(Call.HostThis)->Context->MaximizeWindow(Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "RestoreWindow", EHostMemberKind::Method, Void, {},
		        [](const auto &Call, auto &, auto &Failure)
		{
			return static_cast<const FContextView *>(Call.HostThis)->Context->RestoreWindow(Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "SetWindowFullscreen", EHostMemberKind::Method, Void, {Bool},
		        [](const auto &Call, auto &, auto &Failure)
		{
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->SetWindowFullscreen(std::get<bool>(Call.Args[1]), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetDisplayScale", EHostMemberKind::Method, Double, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			double Scale = 1.0;
			if (!static_cast<const FContextView *>(Call.HostThis)->Context->GetDisplayScale(Scale, Failure))
			{
				return false;
			}
			Out = Scale;
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetSystemTheme", EHostMemberKind::Method, Int, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			Platform::ESystemTheme Theme = Platform::ESystemTheme::Unknown;
			if (!static_cast<const FContextView *>(Call.HostThis)->Context->GetSystemTheme(Theme, Failure))
			{
				return false;
			}
			Out = static_cast<std::int32_t>(Theme);
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "IsReducedMotionEnabled", EHostMemberKind::Method, Bool, {},
		        [](const auto &Call, auto &Out, auto &)
		{
			Out = static_cast<const FContextView *>(Call.HostThis)->Context->IsReducedMotionEnabled();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "IsHighContrastEnabled", EHostMemberKind::Method, Bool, {},
		        [](const auto &Call, auto &Out, auto &)
		{
			Out = static_cast<const FContextView *>(Call.HostThis)->Context->IsHighContrastEnabled();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "SetAccessibilityPreferencesOverride", EHostMemberKind::Method, Void,
		        {Bool, Bool},
		        [](const auto &Call, auto &, auto &Failure)
		{
			Platform::FAccessibilityPreferences Prefs;
			Prefs.bHighContrast = std::get<bool>(Call.Args[1]);
			Prefs.bReducedMotion = std::get<bool>(Call.Args[2]);
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->SetAccessibilityPreferencesOverride(Prefs, Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "ClearAccessibilityPreferencesOverride", EHostMemberKind::Method, Void, {},
		        [](const auto &Call, auto &, auto &Failure)
		{
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->SetAccessibilityPreferencesOverride(std::nullopt, Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "HasClipboardFormat", EHostMemberKind::Method, Bool, {Int},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Raw = std::get<std::int32_t>(Call.Args[1]);
			if (Raw < 0 || Raw > static_cast<std::int32_t>(Platform::EClipboardFormat::FilePaths))
			{
				Failure = "gui.invalid_clipboard_format";
				return false;
			}
			bool bAvailable = false;
			if (!static_cast<const FContextView *>(Call.HostThis)
			        ->Context->HasClipboardFormat(static_cast<Platform::EClipboardFormat>(Raw), bAvailable, Failure))
			{
				return false;
			}
			Out = bAvailable;
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "SetClipboardFiles", EHostMemberKind::Method, Void, {StringArray},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto &Handle = std::get<FDynamicArrayHandle>(Call.Args[1]);
			std::vector<std::string> Paths;
			if (Handle)
			{
				Paths.reserve(Handle->Elements.size());
				for (const auto &Elem : Handle->Elements)
				{
					Paths.push_back(std::get<std::string>(Elem));
				}
			}
			return static_cast<const FContextView *>(Call.HostThis)->Context->SetClipboardFiles(Paths, Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetClipboardFiles", EHostMemberKind::Method, StringArray, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			std::vector<std::string> Paths;
			if (!static_cast<const FContextView *>(Call.HostThis)->Context->GetClipboardFiles(Paths, Failure))
			{
				return false;
			}
			auto Arr = std::make_shared<FDynamicArray>();
			Arr->TypeName = "array<string>";
			for (auto &Path : Paths)
			{
				Arr->Elements.emplace_back(std::move(Path));
			}
			Out = std::move(Arr);
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "OpenLocalFile", EHostMemberKind::Method, Void, {String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->OpenLocalFile(std::get<std::string>(Call.Args[1]), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "RevealLocalFile", EHostMemberKind::Method, Void, {String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->RevealLocalFile(std::get<std::string>(Call.Args[1]), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "GetSupportedPrintFormats", EHostMemberKind::Method, StringArray, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			std::vector<std::string> Formats;
			if (!static_cast<const FContextView *>(Call.HostThis)->Context->GetSupportedPrintFormats(Formats, Failure))
			{
				return false;
			}
			auto Arr = std::make_shared<FDynamicArray>();
			Arr->TypeName = "array<string>";
			for (auto &Fmt : Formats)
			{
				Arr->Elements.emplace_back(std::move(Fmt));
			}
			Out = std::move(Arr);
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[6], "PrintFile", EHostMemberKind::Method, Int, {String, String, Int, Bool, Bool},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			Platform::FPrintOptions PrintOptions;
			PrintOptions.JobName = std::get<std::string>(Call.Args[2]);
			PrintOptions.Copies = std::get<std::int32_t>(Call.Args[3]);
			PrintOptions.bShowDialog = std::get<bool>(Call.Args[4]);
			PrintOptions.bLandscape = std::get<bool>(Call.Args[5]);
			Platform::FPrintResult PrintResult;
			if (!static_cast<const FContextView *>(Call.HostThis)
			        ->Context->PrintFile(std::get<std::string>(Call.Args[1]), PrintOptions, PrintResult, Failure))
			{
				return false;
			}
			Out = static_cast<std::int32_t>(PrintResult.Status);
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "ShowNotification", EHostMemberKind::Method, Int64, {String, String},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			Platform::FNotificationOptions NotifyOptions;
			NotifyOptions.Title = std::get<std::string>(Call.Args[1]);
			NotifyOptions.Body = std::get<std::string>(Call.Args[2]);
			std::uint64_t Id = 0;
			if (!static_cast<const FContextView *>(Call.HostThis)
			        ->Context->ShowNotification(NotifyOptions, {}, Id, Failure))
			{
				return false;
			}
			Out = static_cast<std::int64_t>(Id);
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "DismissNotification", EHostMemberKind::Method, Void, {Int64},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Id = std::get<std::int64_t>(Call.Args[1]);
			if (Id < 0)
			{
				Failure = "gui.invalid_notification_id";
				return false;
			}
			return static_cast<const FContextView *>(Call.HostThis)
			    ->Context->DismissNotification(static_cast<std::uint64_t>(Id), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "StartFileDragOut", EHostMemberKind::Method, Int, {StringArray, Int},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto &Handle = std::get<FDynamicArrayHandle>(Call.Args[1]);
			std::vector<std::string> Paths;
			if (Handle)
			{
				Paths.reserve(Handle->Elements.size());
				for (const auto &Elem : Handle->Elements)
				{
					Paths.push_back(std::get<std::string>(Elem));
				}
			}
			Platform::FFileDragOutResult DragResult;
			if (!static_cast<const FContextView *>(Call.HostThis)
			        ->Context->StartFileDragOut(Paths, static_cast<std::uint32_t>(std::get<std::int32_t>(Call.Args[2])),
			            DragResult, Failure))
			{
				return false;
			}
			Out = static_cast<std::int32_t>(DragResult.Effect);
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[6], "CaptureInspectorSnapshotJson", EHostMemberKind::Method, String, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			FInspectorSnapshot Snapshot;
			if (!static_cast<const FContextView *>(Call.HostThis)->Context->CaptureInspectorSnapshot(Snapshot, Failure))
			{
				return false;
			}
			Out = Snapshot.ToJson();
			return true;
		},
		        Error, true))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[7], "__NativeApplication", EHostMemberKind::Constructor, NativeApplication,
		        {String, Int64, Int64, String, String, String, Bool, Int64, String, String, String},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto Services = ActiveScriptServices(*Bridge, Call.ScriptInvoker, true);
			FApplicationOptions Options;
			Options.Window.Title = std::get<std::string>(Call.Args[0]);
			Options.Window.Width = std::get<std::int64_t>(Call.Args[1]);
			Options.Window.Height = std::get<std::int64_t>(Call.Args[2]);
			const auto Select = [&](std::size_t Index, std::string_view Role, const std::string &Fallback, bool *Configured = nullptr)
			{
				const auto &Explicit = std::get<std::string>(Call.Args[Index]);
				if (!Explicit.empty())
				{
					if (Configured)
					{
						*Configured = Explicit != AutomaticBackend && Explicit != DisabledBackend;
					}
					return Explicit;
				}
				const auto Default =
				    Services.DefaultBackend ? Services.DefaultBackend(Role) : std::string{};
				if (Configured)
				{
					*Configured = !Default.empty() && Default != AutomaticBackend && Default != DisabledBackend;
				}
				return Default.empty() ? Fallback : Default;
			};
			Options.PlatformBackend = Select(3, "platform", Options.PlatformBackend);
			Options.GraphicsBackend = Select(4, "graphics", Options.GraphicsBackend);
			Options.GuiBackend = Select(5, "gui", Options.GuiBackend);
			Options.ImageBackend = Select(8, "image", Options.ImageBackend);
			bool FontConfigured = false, LayoutConfigured = false;
			Options.FontBackend = Select(9, "font", Options.FontBackend, &FontConfigured);
			Options.TextLayoutBackend = Select(10, "text-layout", Options.TextLayoutBackend, &LayoutConfigured);
			auto Factories = Services.Application;
			if (Services.ResolveApplicationFactories &&
			    !Services.ResolveApplicationFactories(Factories, Error))
			{
				return false;
			}
			if ((!Factories.Font && FontConfigured) || (!Factories.TextLayout && LayoutConfigured))
			{
				Error = !Factories.Font && FontConfigured
				    ? "gui.provider_unavailable: font/" + Options.FontBackend
				    : "gui.provider_unavailable: text-layout/" + Options.TextLayoutBackend;
				return false;
			}
			Options.bRendering = std::get<bool>(Call.Args[6]);
			Options.WaitMilliseconds = std::get<std::int64_t>(Call.Args[7]);
			auto Application = FApplication::Create(Options, Factories, Error);
			if (!Application)
			{
				return false;
			}
			if (Services.ReadResource &&
			    !Application->GetContext()->SetResourceReader(Services.ReadResource, Error))
			{
				return false;
			}
			Out = Make(Bridge, 7, std::move(Application));
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[7], "GetContext", EHostMemberKind::Method, NativeContext, {},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
			auto Context = Application->GetContext();
			if (!Context)
			{
				Error = "gui.application_closed";
				return false;
			}
			if (!AttachBindingUpdates(Bridge, Context, Error)) return false;
			Out = Make(Bridge, 6, FContextView{std::move(Context), Application});
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[7], "CreateWindow", EHostMemberKind::Method, NativeContext, {String, Int64, Int64},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
			const auto Services = ActiveScriptServices(*Bridge, Call.ScriptInvoker, true);
			const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
			Platform::FWindowOptions WindowOptions;
			WindowOptions.Title = std::get<std::string>(Call.Args[1]);
			WindowOptions.Width = std::get<std::int64_t>(Call.Args[2]);
			WindowOptions.Height = std::get<std::int64_t>(Call.Args[3]);
			std::shared_ptr<FContext> Context;
			std::shared_ptr<Platform::IWindow> Window;
			if (!Application->CreateWindow(WindowOptions, Context, Window, Error))
			{
				return false;
			}
			if (Services.ReadResource && !Context->SetResourceReader(Services.ReadResource, Error))
			{
				return false;
			}
			if (!AttachBindingUpdates(Bridge, Context, Error)) return false;
			Out = Make(Bridge, 6, FContextView{std::move(Context), Application});
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[7], "CloseWindow", EHostMemberKind::Method, Void, {Int64},
		        [](const auto &Call, auto &, auto &Error)
		{
			const auto Id = std::get<std::int64_t>(Call.Args[1]);
			if (Id < 0)
			{
				Error = "gui.invalid_window_id";
				return false;
			}
			const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
			return Application->CloseWindow(static_cast<std::uint64_t>(Id), Error);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[7], "GetWindowCount", EHostMemberKind::Method, Int64, {},
		        [](const auto &Call, auto &Out, auto &)
		{
			const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
			Out = static_cast<std::int64_t>(Application->GetWindowCount());
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[7], "GetContextByWindowId", EHostMemberKind::Method, NativeContext, {Int64},
		        [Bridge](const auto &Call, auto &Out, auto &Error)
		{
			const auto Id = std::get<std::int64_t>(Call.Args[1]);
			if (Id < 0)
			{
				Error = "gui.invalid_window_id";
				return false;
			}
			const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
			auto Context = Application->GetContext(static_cast<std::uint64_t>(Id));
			if (!Context)
			{
				Out = FValue(FHostObjectHandle{});
				return true;
			}
			if (!AttachBindingUpdates(Bridge, Context, Error)) return false;
			Out = Make(Bridge, 6, FContextView{std::move(Context), Application});
			return true;
		},
		        Error))
		{
			return false;
		}
		for (const auto *Name : {"Tick", "Run"})
		{
			if (!Member(
			        Registry, Bridge->Types[7], Name, EHostMemberKind::Method, Void,
			        {FNativeTypeDesc::Function("fn()->void")},
			        [Bridge, bRun = std::string(Name) == "Run"](const auto &Call, auto &, auto &Error)
			{
				FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
				if (!Call.ScriptInvoker)
				{
					Error = "gui.script_invoker_missing";
					return false;
				}
				const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
				const auto &Callback = std::get<FFunctionHandle>(Call.Args[1]);
				const FApplication::FBeforeUpdate Synchronize = [&](std::string &Failure)
				{
					std::vector<FValue> Arguments;
					FValue Ignored;
					return Call.ScriptInvoker->InvokeCallable(Callback, Arguments, Ignored, Failure);
				};
				return bRun ? Application->Run(Error, Synchronize) : Application->Tick(Error, Synchronize);
			},
			        Error))
			{
				return false;
			}
		}
		for (const auto *Name : {"RequestStop", "Close", "IsOpen"})
		{
			if (!Member(
			        Registry, Bridge->Types[7], Name, EHostMemberKind::Method, Bool, {},
			        [Bridge, Name = std::string(Name)](const auto &Call, auto &Out, auto &Error)
			{
				FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
				const auto &Application = *static_cast<const std::shared_ptr<FApplication> *>(Call.HostThis);
				if (Name == "Close" && !Application->Close(Error))
				{
					return false;
				}
				if (Name == "RequestStop")
				{
					Application->RequestStop();
				}
				Out = Name == "IsOpen" ? Application->IsOpen() : true;
				return true;
			},
			        Error))
			{
				return false;
			}
		}
		return true;
	}
} // namespace VeroScript::Gui::ScriptBindings

namespace VeroScript::Gui
{
#if !defined(VEROSCRIPT_GUI_NATIVE_ADAPTER)
	std::shared_ptr<FContext> GetScriptContext(const FValue &Handle, std::string &Error)
	{
		Error.clear();
		try
		{
			return ScriptBindings::Payload<ScriptBindings::FContextView>(Handle).Context;
		}
		catch (const std::exception &Exception)
		{
			Error = Exception.what();
			return {};
		}
	}

	FValue MakeScriptContext(const IHostBindingCatalog &Catalog, std::shared_ptr<FContext> Context, std::string &Error)
	{
		Error.clear();
		const auto *Type = Catalog.FindType(ScriptBindings::TypeNames[6]);
		if (!Type || !Context)
		{
			Error = "gui.invalid_context_or_catalog";
			return {};
		}
		auto Bridge = std::make_shared<ScriptBindings::FBridge>();
		Bridge->Types[6] = Type->Id;
		return ScriptBindings::Make(Bridge, 6, ScriptBindings::FContextView{std::move(Context), {}});
	}

	FValue MakeScriptInput(const IHostBindingCatalog &Catalog, const Platform::FEvent &Input, std::string &Error)
	{
		Error.clear();
		const auto *Type = Catalog.FindType(ScriptBindings::TypeNames[5]);
		if (!Type)
		{
			Error = "gui.invalid_script_catalog";
			return {};
		}
		auto Bridge = std::make_shared<ScriptBindings::FBridge>();
		Bridge->Types[5] = Type->Id;
		auto Event = std::make_shared<ScriptBindings::FScriptEvent>();
		Event->Input = Input;
		return ScriptBindings::Make(Bridge, 5, std::move(Event));
	}
#endif
} // namespace VeroScript::Gui
