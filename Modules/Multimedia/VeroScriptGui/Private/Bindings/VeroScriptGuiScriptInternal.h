// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiScript.h"
#include "VeroScriptGuiSelection.h"
#include "VeroScriptNativeExtension.h"
#include "VeroScriptValueRoot.h"
#include <array>
#include <map>
#include <mutex>
#include <stdexcept>
#include <unordered_map>

namespace VeroScript::Gui::ScriptBindings
{
	constexpr const char* TypeNames[]{
		"VS.Gui.__NativeWidget",	"VS.Gui.Length",		"VS.Gui.Insets",		  "VS.Gui.Color",
		"VS.Gui.__NativeElements",	"VS.Gui.__NativeEvent", "VS.Gui.__NativeContext", "VS.Gui.__NativeApplication",
		"VS.Gui.__NativeResources", "VS.Gui.PaintContext", "VS.Gui.__NativeSignal", "VS.Gui.__NativeWatch"};
	using FCall = std::function<bool(const FNativeCallContext&, FValue&, std::string&)>;
	struct FScriptEvent
	{
		Platform::FEvent Input;
		std::weak_ptr<FWidget> Target, Sender;
		FEvent* Active = nullptr;
		bool bDefaultPrevented = false;
		EEventPhase Phase = EEventPhase::Target;
	};
	struct FScriptLifecycle;
	struct FBindingSignal;
	struct FContextView;
	class IBindingTarget
	{
	public:
		virtual ~IBindingTarget() = default;
		virtual bool UsesProgramThread() const noexcept { return false; }
		virtual bool RegisterType(FHostTypeDesc, FHostTypeId&, std::string&) = 0;
		virtual bool RegisterTypeProtocol(FHostTypeId, const FHostTypeDesc&, std::string&) = 0;
		virtual bool RegisterMember(FHostTypeId, FHostMemberDesc, std::string&) = 0;
	};
	struct FBridgeRuntime
	{
		std::weak_ptr<FWidget> Root;
		bool bRootPending = false;
		std::function<std::shared_ptr<FWidget>(const std::string&)> Find;
		std::thread::id Thread = std::this_thread::get_id();
		std::map<std::int64_t, FSubscription> Subscriptions;
		std::int64_t NextSubscription = 1;
		std::int64_t SubscriptionSweep = 0;
		// Borrowed only inside a synchronous native callback.
		IScriptCallInvoker* Invoker = nullptr;
		std::map<std::uint64_t, std::weak_ptr<FScriptLifecycle>> Lifecycles;
		std::uint64_t LifecycleSweep = 0;
		// Sources are weak; widgets own subscriptions and retained attribute readers.
		std::vector<std::weak_ptr<FBindingSignal>> BindingSources;
		std::int64_t BindingRevision = 1;
		std::int64_t NextBindingWatch = 1;
		unsigned BindingBatchDepth = 0;
		const std::vector<std::string>* ActiveFileDialogPaths = nullptr;
		std::unordered_map<std::uint64_t, FMultiSelectionModel> MultiSelections;
		FSelectionCandidate LastSelectionCandidate;
	};

	struct FBridge
	{
		std::array<FHostTypeId, std::size(TypeNames)> Types{};
		std::array<FHostTypeId, 4> Enums{};
		FScriptServices Services;
		// Borrowed from the registration kept alive by its callbacks and host objects.
		INativeExtensionHost* NativeHost = nullptr;
		const FValue* (*ReadStaticRoot)(const FValueRoot&) noexcept = nullptr;
		const FValue* ReadRoot(const FValueRoot& Value) const noexcept
		{
			return NativeHost ? NativeHost->ReadValueRoot(Value) : ReadStaticRoot ? ReadStaticRoot(Value) : nullptr;
		}
		FBridgeRuntime& Runtime() noexcept;
		const FBridgeRuntime& Runtime() const noexcept;

	private:
		friend class FNativeBindingScope;
		struct FProgramRuntime
		{
			std::uint64_t Generation = 0;
			std::shared_ptr<FBridgeRuntime> State;
		};
		std::shared_ptr<FBridgeRuntime> AcquireRuntime(const IScriptCallInvoker&);
		FBridgeRuntime StaticRuntime;
		std::mutex ProgramsMutex;
		std::map<std::weak_ptr<const void>, FProgramRuntime, std::owner_less<std::weak_ptr<const void>>> Programs;
	};
	struct FScriptLifecycle
	{
		struct FFieldVersion
		{
			std::size_t Index = 0;
			const FScriptObject* Identity = nullptr;
			std::uint64_t Version = 0;
		};

		bool SourcesChanged(const FWidget& Widget, bool& bScriptChanged) const;
		void CaptureFields(std::vector<FFieldVersion>& Output) const;
		void CaptureSources(const FWidget& Widget, bool bFieldsCaptured = false);

		FValueRoot Callback;
		FValueRoot ControlAction;
		FValueRoot ChildrenChanged;
		std::weak_ptr<FBridge> Owner;
		std::weak_ptr<const void> Program;
		std::uint64_t Generation = 0;
		std::uint64_t CallbackRevision = 0;
		bool bPolling = true;
		std::weak_ptr<FScriptObject> ScriptOwner;
		bool bObserveSources = false, bSourceSnapshot = false;
		bool bProvideSourceState = false, bAllowStableSources = false;
		std::uint64_t ScriptVersion = 0, NativeVersion = 0, StyleVersion = 0;
		std::size_t FieldCount = 0;
		std::vector<FFieldVersion> Fields;
	};
	struct FWidgetView
	{
		std::shared_ptr<FWidget> lock() const
		{
			return Weak.lock();
		}

		std::weak_ptr<FWidget> Weak;
		std::shared_ptr<FWidget> Owner;
		// Shared with the observer and replacement script views.
		std::shared_ptr<FScriptLifecycle> Lifecycle{};
	};
	template <class T> struct FDelete
	{
		void operator()(FHostObject* Object) const noexcept
		{
			delete static_cast<T*>(Object->Payload);
			delete Object;
		}
	};

	template <class T> inline constexpr const char* PayloadTypeName = nullptr;
	template <> inline constexpr const char* PayloadTypeName<FWidgetView> = TypeNames[0];
	template <> inline constexpr const char* PayloadTypeName<FLength> = TypeNames[1];
	template <> inline constexpr const char* PayloadTypeName<FInsets> = TypeNames[2];
	template <> inline constexpr const char* PayloadTypeName<Graphics::FColor> = TypeNames[3];
	template <> inline constexpr const char* PayloadTypeName<std::shared_ptr<FScriptEvent>> = TypeNames[5];
	template <> inline constexpr const char* PayloadTypeName<FContextView> = TypeNames[6];
	template <> inline constexpr const char* PayloadTypeName<std::shared_ptr<FBindingSignal>> = TypeNames[10];

	template <class T> bool IsGuiPayloadType(void*, void*, std::string_view Expected)
	{
		if constexpr (PayloadTypeName<T> != nullptr)
		{
			return Expected == PayloadTypeName<T>;
		}
		return false;
	}

	template <class T> FValue Make(const std::shared_ptr<FBridge>& Bridge, std::size_t Type, T Value)
	{
		auto Payload = std::make_unique<T>(std::move(Value));
		if (Bridge->NativeHost)
		{
			std::string Error;
			auto Object = Bridge->NativeHost->MakeHostObject(Bridge->Types[Type], Payload.get(),
				[](void* Data) { delete static_cast<T*>(Data); }, Error);
			if (!Object)
			{
				throw std::runtime_error(Error.empty() ? "gui.host_object_unavailable" : Error);
			}
			Payload.release();
			if constexpr (PayloadTypeName<T> != nullptr)
			{
				Object->IsTypeCallback = IsGuiPayloadType<T>;
			}
			return Object;
		}
		auto Object = std::make_unique<FHostObject>();
		Object->TypeId = Bridge->Types[Type].Value;
		Object->TypeName = TypeNames[Type];
		Object->ModuleOwner = Bridge;
		Object->Payload = Payload.release();
		return FHostObjectHandle(Object.release(), FDelete<T>{});
	}

	inline FValue Make(const std::shared_ptr<FBridge>& Bridge, std::size_t Type, std::weak_ptr<FWidget> Value)
	{
		return Make(Bridge, Type, FWidgetView{std::move(Value), {}});
	}

	template <class T> const T& Payload(const FValue& Value)
	{
		const auto* Handle = std::get_if<FHostObjectHandle>(&Value);
		if (!Handle || !*Handle || !(*Handle)->Payload ||
			(!std::get_deleter<FDelete<T>>(*Handle) &&
			 !(PayloadTypeName<T> && (*Handle)->PayloadOwner && (*Handle)->IsTypeCallback == IsGuiPayloadType<T> &&
			   (*Handle)->TypeName == PayloadTypeName<T>)))
		{
			throw std::invalid_argument("gui.invalid_script_value");
		}
		return *static_cast<const T*>((*Handle)->Payload);
	}

	bool Invoke(const FNativeCallContext& Context, FValue& Result, std::string& Error);
	bool RegisterBindings(IBindingTarget& Registry, const std::shared_ptr<FBridge>& Bridge, std::string& Error);
	bool RegisterBindings(FHostBindingRegistry& Registry, const std::shared_ptr<FBridge>& Bridge, std::string& Error);
	bool RegisterBindings(INativeExtensionHost& Host, const std::shared_ptr<FBridge>& Bridge, std::string& Error);
	FScriptServices ActiveScriptServices(const FBridge&, const IScriptCallInvoker*, bool bFactories = false);
	std::string ScriptType(EProperty Property);
	FPropertyValue FromScript(EProperty Property, const FValue& Value);
	bool Member(IBindingTarget& Registry, FHostTypeId Type, const std::string& Name, EHostMemberKind Kind,
				FNativeTypeDesc Return, std::vector<FNativeTypeDesc> Parameters, FCall Call, std::string& Error,
				bool bReadOnly = false);
	bool RegisterRuntimeBindings(IBindingTarget& Registry, const std::shared_ptr<FBridge>& Bridge,
								 std::string& Error);
	bool RegisterControlBindings(IBindingTarget &Registry, const std::shared_ptr<FBridge> &Bridge,
								 std::string &Error);
	bool RegisterWidgetEvents(IBindingTarget& Registry, const std::shared_ptr<FBridge>& Bridge,
							  std::string& Error);
	bool ObserveScriptWidget(const std::shared_ptr<FBridge>& Bridge, const std::shared_ptr<FWidget>& Widget,
							 std::string& Error);
	bool AttachBindingUpdates(const std::shared_ptr<FBridge>& Bridge, const std::shared_ptr<FContext>& Context,
							  std::string& Error);
	bool RegisterNotificationBindings(IBindingTarget& Registry, const std::shared_ptr<FBridge>& Bridge,
									  std::string& Error);
	bool PublishBindingChanges(FBridge& Bridge, std::string& Error);
	bool CheckScriptProgram(const FBridge& Bridge, const std::weak_ptr<const void>& Owner, std::uint64_t Generation,
							std::string& Error);

	// A GUI binding catalog may be reused by several executions. A native
	// callback selects its execution's state before using the shared descriptors.
	class FNativeBindingScope final
	{
	public:
		FNativeBindingScope(FBridge& Bridge, const IScriptCallInvoker* Invoker)
		    : Bridge(Bridge), Invoker(Invoker), Previous(Current)
		{
			if (Previous && &Previous->Bridge == &Bridge && Previous->Invoker == Invoker)
				State = Previous->State;
			else if (Invoker)
				State = Bridge.AcquireRuntime(*Invoker);
			if ((State ? State->Thread : Bridge.StaticRuntime.Thread) != std::this_thread::get_id())
				throw std::runtime_error("gui.wrong_thread");
			Current = this;
		}
		~FNativeBindingScope() { Current = Previous; }
		FNativeBindingScope(const FNativeBindingScope&) = delete;
		FNativeBindingScope& operator=(const FNativeBindingScope&) = delete;

	private:
		friend struct FBridge;
		static inline thread_local FNativeBindingScope* Current = nullptr;
		FBridge& Bridge;
		const IScriptCallInvoker* Invoker;
		FNativeBindingScope* Previous;
		std::shared_ptr<FBridgeRuntime> State;
	};

	class FInvokerScope final
	{
	public:
		FInvokerScope(FBridge& Bridge, IScriptCallInvoker* Invoker)
		    : Runtime(Bridge.Runtime()), Previous(Runtime.Invoker)
		{
			if (Runtime.Thread != std::this_thread::get_id())
				throw std::runtime_error("gui.wrong_thread");
			Runtime.Invoker = Invoker;
		}
		~FInvokerScope() { Runtime.Invoker = Previous; }
		FInvokerScope(const FInvokerScope&) = delete;
		FInvokerScope& operator=(const FInvokerScope&) = delete;

	private:
		FBridgeRuntime& Runtime;
		IScriptCallInvoker* Previous;
	};
} // namespace VeroScript::Gui::ScriptBindings
