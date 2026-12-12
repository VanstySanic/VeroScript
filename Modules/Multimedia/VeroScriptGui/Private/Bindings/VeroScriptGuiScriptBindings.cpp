// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiLifecycleBindings.h"
#include "VeroScriptGuiPaintBindings.h"
#include "VeroScriptGuiResourceBindings.h"
#include "VeroScriptGuiScriptInternal.h"
#include "VeroScriptGuiStyleBindings.h"
#include "VeroScriptRuntime.h"

namespace VeroScript::Gui
{
	namespace ScriptBindings
	{
		FBridgeRuntime& FBridge::Runtime() noexcept
		{
			for (auto* Scope = FNativeBindingScope::Current; Scope; Scope = Scope->Previous)
			{
				if (&Scope->Bridge == this && Scope->State) return *Scope->State;
			}
			return StaticRuntime;
		}

		const FBridgeRuntime& FBridge::Runtime() const noexcept
		{
			return const_cast<FBridge*>(this)->Runtime();
		}

		std::shared_ptr<FBridgeRuntime> FBridge::AcquireRuntime(const IScriptCallInvoker& Invoker)
		{
			const auto Owner = Invoker.GetProgramOwner();
			if (!Owner) throw std::runtime_error("gui.script_program_missing");
			const auto Generation = Invoker.GetProgramGeneration();
			std::lock_guard<std::mutex> Lock(ProgramsMutex);
			const auto Existing = Programs.find(Owner);
			if (Existing != Programs.end() && Existing->second.Generation == Generation)
			{
				return Existing->second.State;
			}
			for (auto Iter = Programs.begin(); Iter != Programs.end();)
			{
				if (Iter->first.expired()) Iter = Programs.erase(Iter);
				else ++Iter;
			}
			auto State = std::make_shared<FBridgeRuntime>();
			Programs.insert_or_assign(Owner, FProgramRuntime{Generation, State});
			return State;
		}

		namespace
		{
			class FNativeBindingTarget final : public IBindingTarget
			{
			public:
				FNativeBindingTarget(INativeExtensionHost& Host, std::shared_ptr<FBridge> Bridge)
				    : Host(Host), Bridge(std::move(Bridge)) {}

				bool UsesProgramThread() const noexcept override { return true; }

				bool RegisterType(FHostTypeDesc Type, FHostTypeId& Id, std::string& Error) override
				{
					return Host.RegisterType(std::move(Type), Id, Error);
				}

				bool RegisterTypeProtocol(FHostTypeId Id, const FHostTypeDesc& Type, std::string& Error) override
				{
					return Host.RegisterTypeProtocol(Id, Type, Error);
				}

				bool RegisterMember(FHostTypeId Id, FHostMemberDesc Member, std::string& Error) override
				{
					if (Member.Callback)
					{
						struct FNativeMember
						{
							std::shared_ptr<FBridge> Bridge;
							decltype(Member.Callback) Callback;
							void* UserData;
							decltype(Member.CallbackOwner) Owner;
						};
						auto State = std::make_shared<FNativeMember>(FNativeMember{
						    Bridge, Member.Callback, Member.UserData, std::move(Member.CallbackOwner)});
						Member.Callback = [](const FNativeCallContext& Call, FValue& Result, std::string& Failure)
						{
							const auto& MemberState = *static_cast<const FNativeMember*>(Call.UserData);
							try
							{
								const FNativeBindingScope Scope(*MemberState.Bridge, Call.ScriptInvoker);
								auto BoundCall = Call;
								BoundCall.UserData = MemberState.UserData;
								return MemberState.Callback(BoundCall, Result, Failure);
							}
							catch (const std::exception& Exception)
							{
								Failure = Exception.what();
								return false;
							}
						};
						Member.UserData = State.get();
						Member.CallbackOwner = std::move(State);
					}
					return Host.RegisterMember(Id, std::move(Member), Error);
				}

			private:
				INativeExtensionHost& Host;
				std::shared_ptr<FBridge> Bridge;
			};
		} // namespace

		bool RegisterBindings(INativeExtensionHost& Host, const std::shared_ptr<FBridge>& Bridge, std::string& Error)
		{
			Bridge->NativeHost = &Host;
			FNativeBindingTarget Target(Host, Bridge);
			return RegisterBindings(Target, Bridge, Error);
		}

		bool Invoke(const FNativeCallContext &Context, FValue &Result, std::string &Error)
		{
			try
			{
				return (*static_cast<const FCall *>(Context.UserData))(Context, Result, Error);
			}
			catch (const std::exception &Exception)
			{
				Error = std::string("gui.script_native_exception: ") + Exception.what();
				return false;
			}
		}

		bool Member(IBindingTarget &Session, FHostTypeId Type, const std::string &Name, EHostMemberKind Kind,
		    FNativeTypeDesc Return, std::vector<FNativeTypeDesc> Parameters, FCall Call, std::string &Error,
		    bool bReadOnly)
		{
			if (!Session.UsesProgramThread())
			{
				Call = [Call = std::move(Call), Thread = std::this_thread::get_id()](const auto &Context, auto &Out,
				    auto &Error)
				{
					if (Thread != std::this_thread::get_id())
					{
						Error = "gui.wrong_thread";
						return false;
					}
					return Call(Context, Out, Error);
				};
			}
			auto Owner = std::make_shared<FCall>(std::move(Call));
			FHostMemberDesc Desc;
			Desc.Name = Name;
			Desc.Kind = Kind;
			Desc.bConstMethod =
			    bReadOnly || Kind == EHostMemberKind::PropertyGetter ||
			    (Kind == EHostMemberKind::Method && (Name.compare(0, 3, "Get") == 0 || Name.compare(0, 2, "Is") == 0));
			Desc.ReturnType = Return.Type;
			Desc.ReturnHostTypeName = Return.HostTypeName;
			Desc.ReturnElementTypeName = Return.ElementTypeName;
			for (const auto &Parameter : Parameters)
			{
				Desc.ParamTypes.push_back(Parameter.Type);
				Desc.ParamHostTypeNames.push_back(Parameter.HostTypeName);
				Desc.ParamElementTypeNames.push_back(Parameter.ElementTypeName);
			}
			Desc.Callback = Invoke;
			Desc.UserData = Owner.get();
			Desc.CallbackOwner = Owner;
			return Session.RegisterMember(Type, std::move(Desc), Error);
		}

		template <class T>
		bool RegisterValueProtocol(IBindingTarget &Registry, const std::shared_ptr<FBridge> &Bridge,
		    std::size_t Type, std::string &Error)
		{
			auto Clone = std::make_shared<FCall>(
			    [Bridge, Type](const auto &Call, auto &Out, auto &)
			{
				Out = Make(Bridge, Type, Payload<T>(Call.Args[0]));
				return true;
			});
			auto Equals = std::make_shared<FCall>(
			    [](const auto &Call, auto &Out, auto &)
			{
				Out = PropertyValuesEqual(FPropertyValue(Payload<T>(Call.Args[0])),
				    FPropertyValue(Payload<T>(Call.Args[1])));
				return true;
			});
			FHostTypeDesc Protocol;
			Protocol.CloneCallback = Protocol.EqualsCallback = Invoke;
			Protocol.CloneUserData = Clone.get();
			Protocol.EqualsUserData = Equals.get();
			Protocol.CallbackLifetimes = {{Clone.get(), Clone}, {Equals.get(), Equals}};
			if (!Registry.RegisterTypeProtocol(Bridge->Types[Type], Protocol, Error))
			{
				return false;
			}
			const std::string QualifiedName = TypeNames[Type];
			return Member(
			    Registry, Bridge->Types[Type], QualifiedName.substr(QualifiedName.rfind('.') + 1),
			    EHostMemberKind::Constructor, FNativeTypeDesc::Host(TypeNames[Type]), {},
			    [Bridge, Type](const auto &, auto &Out, auto &)
			{
				Out = Make(Bridge, Type, T{});
				return true;
			},
			    Error);
		}

		FNativeTypeDesc PropertyType(EProperty Property)
		{
			const auto &Default = GetPropertyDefinition(Property).DefaultValue;
			if (std::holds_alternative<std::string>(Default))
			{
				return FNativeTypeDesc::Scalar(ENativeType::String);
			}
			if (std::holds_alternative<bool>(Default))
			{
				return FNativeTypeDesc::Scalar(ENativeType::Bool);
			}
			if (Property == EProperty::Width || Property == EProperty::Height)
			{
				return FNativeTypeDesc::Host(TypeNames[1]);
			}
			if (Property == EProperty::Padding)
			{
				return FNativeTypeDesc::Host(TypeNames[2]);
			}
			if (std::holds_alternative<Graphics::FColor>(Default))
			{
				return FNativeTypeDesc::Host(TypeNames[3]);
			}
			if (Property == EProperty::Layout)
			{
				return FNativeTypeDesc::Enum("VS.Gui.Layout");
			}
			if (Property == EProperty::Visibility)
			{
				return FNativeTypeDesc::Enum("VS.Gui.Visibility");
			}
			if (Property == EProperty::HitTest)
			{
				return FNativeTypeDesc::Enum("VS.Gui.HitTestMode");
			}
			if (Property == EProperty::Cursor)
			{
				return FNativeTypeDesc::Enum("VS.Gui.Cursor");
			}
			return FNativeTypeDesc::Scalar(Property == EProperty::Enabled || Property == EProperty::Focusable
			        ? ENativeType::Bool
			        : ENativeType::Double);
		}

		std::string ScriptType(EProperty Property)
		{
			const auto Type = PropertyType(Property);
			if (Type.Type == ENativeType::String)
			{
				return "string";
			}
			if (Type.Type == ENativeType::Bool)
			{
				return "bool";
			}
			if (Type.Type == ENativeType::Double)
			{
				return "double";
			}
			std::string Name = Type.HostTypeName;
			std::string Result;
			for (const char C : Name)
			{
				Result += C == '.' ? "::" : std::string(1, C);
			}
			return Result;
		}

		FValue ToScript(const std::shared_ptr<FBridge> &Bridge, EProperty Property, const FPropertyValue &Value)
		{
			if (const auto *Item = std::get_if<std::string>(&Value))
			{
				return *Item;
			}
			if (const auto *Item = std::get_if<FLength>(&Value))
			{
				return Make(Bridge, 1, *Item);
			}
			if (const auto *Item = std::get_if<FInsets>(&Value))
			{
				return Make(Bridge, 2, *Item);
			}
			if (const auto *Item = std::get_if<Graphics::FColor>(&Value))
			{
				return Make(Bridge, 3, *Item);
			}
			if (const auto *Item = std::get_if<double>(&Value))
			{
				return *Item;
			}
			if (const auto *Item = std::get_if<bool>(&Value))
			{
				return *Item;
			}
			const auto Type = PropertyType(Property);
			if (const auto *Item = std::get_if<ELayout>(&Value))
			{
				return FEnumValue{Type.HostTypeName, static_cast<std::int64_t>(*Item)};
			}
			if (const auto *Item = std::get_if<EVisibility>(&Value))
			{
				return FEnumValue{Type.HostTypeName, static_cast<std::int64_t>(*Item)};
			}
			if (const auto *Item = std::get_if<ECursor>(&Value))
			{
				return FEnumValue{Type.HostTypeName, static_cast<std::int64_t>(*Item)};
			}
			return FEnumValue{Type.HostTypeName, static_cast<std::int64_t>(std::get<EHitTestMode>(Value))};
		}

		FPropertyValue FromScript(EProperty Property, const FValue &Value)
		{
			const auto &Default = GetPropertyDefinition(Property).DefaultValue;
			if (std::holds_alternative<std::string>(Default))
			{
				return std::get<std::string>(Value);
			}
			if (Property == EProperty::Cursor)
			{
				const auto Number = std::get<FEnumValue>(Value).Value;
				if (Number < 0 || Number > static_cast<std::int64_t>(ECursor::None))
				{
					throw std::invalid_argument("gui.invalid_enum_value");
				}
				return static_cast<ECursor>(Number);
			}
			if (Property == EProperty::Layout || Property == EProperty::Visibility || Property == EProperty::HitTest)
			{
				const auto Number = std::get<FEnumValue>(Value).Value;
				if (Number < 0 || Number > (Property == EProperty::HitTest ? 3 : 2))
				{
					throw std::invalid_argument("gui.invalid_enum_value");
				}
			}
			if (Property == EProperty::Width || Property == EProperty::Height)
			{
				return Payload<FLength>(Value);
			}
			if (Property == EProperty::Padding)
			{
				return Payload<FInsets>(Value);
			}
			if (std::holds_alternative<Graphics::FColor>(Default))
			{
				return Payload<Graphics::FColor>(Value);
			}
			if (Property == EProperty::Layout)
			{
				return static_cast<ELayout>(std::get<FEnumValue>(Value).Value);
			}
			if (Property == EProperty::Visibility)
			{
				return static_cast<EVisibility>(std::get<FEnumValue>(Value).Value);
			}
			if (Property == EProperty::HitTest)
			{
				return static_cast<EHitTestMode>(std::get<FEnumValue>(Value).Value);
			}
			if (std::holds_alternative<bool>(Default))
			{
				return std::get<bool>(Value);
			}
			return Runtime::ToDouble(Value);
		}

		bool RegisterBindings(IBindingTarget &Session, const std::shared_ptr<FBridge> &Bridge, std::string &Error)
		{
			const auto Void = FNativeTypeDesc::Scalar(ENativeType::Void);
			const auto Double = FNativeTypeDesc::Scalar(ENativeType::Double);
			const auto String = FNativeTypeDesc::Scalar(ENativeType::String);
			const auto Int64 = FNativeTypeDesc::Scalar(ENativeType::Int64);
			for (std::size_t Index = 0; Index < std::size(TypeNames); ++Index)
			{
				FHostTypeDesc Type;
				Type.Name = TypeNames[Index];
				Type.Kind = Index >= 1 && Index <= 3 ? EHostTypeKind::Struct : EHostTypeKind::Class;
				if (!Session.RegisterType(std::move(Type), Bridge->Types[Index], Error))
				{
					return false;
				}
			}
			if (!RegisterValueProtocol<FLength>(Session, Bridge, 1, Error) ||
			    !RegisterValueProtocol<FInsets>(Session, Bridge, 2, Error) ||
			    !RegisterValueProtocol<Graphics::FColor>(Session, Bridge, 3, Error))
			{
				return false;
			}
			auto EventFactory = std::make_shared<FCall>(
			    [Bridge](const auto &, auto &Out, auto &)
			{
				Out = Make(Bridge, 5, std::make_shared<FScriptEvent>());
				return true;
			});
			FHostTypeDesc EventProtocol;
			EventProtocol.bInheritable = true;
			EventProtocol.SubclassFactory = Invoke;
			EventProtocol.SubclassFactoryUserData = EventFactory.get();
			EventProtocol.CallbackLifetimes.emplace_back(EventFactory.get(), EventFactory);
			if (!Session.RegisterTypeProtocol(Bridge->Types[5], EventProtocol, Error))
			{
				return false;
			}
			if (!Member(
			        Session, Bridge->Types[5], "VsguiAdopt", EHostMemberKind::Method, Void,
			        {FNativeTypeDesc::Host(TypeNames[5])},
			        [](const auto &Call, auto &, auto &)
			{
				*static_cast<std::shared_ptr<FScriptEvent> *>(Call.HostThis) =
				    Payload<std::shared_ptr<FScriptEvent>>(Call.Args[1]);
				return true;
			},
			        Error))
			{
				return false;
			}
			if (!Member(
			        Session, Bridge->Types[0], "__NativeWidget", EHostMemberKind::Constructor,
			        FNativeTypeDesc::Host(TypeNames[0]), {},
			        [Bridge](const auto &Call, auto &Out, auto &Error)
			{
				FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
				if (Bridge->Runtime().bRootPending)
				{
					Bridge->Runtime().bRootPending = false;
					if (Bridge->Runtime().Root.expired())
					{
						Error = "gui.component_root_expired";
						return false;
					}
					Out = Make(Bridge, 0, Bridge->Runtime().Root);
					if (!ObserveScriptWidget(Bridge, Bridge->Runtime().Root.lock(), Error))
					{
						return false;
					}
				}
				else
				{
					auto Widget = FWidget::Create();
					if (!ObserveScriptWidget(Bridge, Widget, Error))
					{
						return false;
					}
					Out = Make(Bridge, 0, FWidgetView{Widget, Widget});
				}
				return true;
			},
			        Error))
			{
				return false;
			}
			if (!Member(
			        Session, Bridge->Types[0], "GetId", EHostMemberKind::Method, String, {},
			        [](const auto &Call, auto &Out, auto &Error)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Error = "gui.widget_expired";
					return false;
				}
				Out = Widget->GetId();
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[0], "SetId", EHostMemberKind::Method, Void, {String},
			        [](const auto &Call, auto &, auto &Error)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				return Widget && Widget->SetId(std::get<std::string>(Call.Args[1]), Error);
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[0], "GetIdentity", EHostMemberKind::Method, Int64, {},
			        [](const auto &Call, auto &Out, auto &Error)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget || Widget->GetIdentity() > static_cast<std::uint64_t>(INT64_MAX))
				{
					Error = "gui.widget_expired_or_identity_overflow";
					return false;
				}
				Out = static_cast<std::int64_t>(Widget->GetIdentity());
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[0], "SetChildren", EHostMemberKind::Method, Void,
			        {FNativeTypeDesc::ArrayOf(TypeNames[0])},
			        [Bridge](const auto &Call, auto &, auto &Error)
			{
				FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				const auto &Values = std::get<FDynamicArrayHandle>(Call.Args[1]);
				if (!Widget || !Values)
				{
					Error = "gui.invalid_children";
					return false;
				}
				std::vector<std::shared_ptr<FWidget>> Children;
				Children.reserve(Values->Elements.size());
				for (const auto &Value : Values->Elements)
				{
					Children.push_back(Payload<FWidgetView>(Value).lock());
				}
				return Widget->SetChildren(std::move(Children), Error);
			},
			        Error))
			{
				return false;
			}
			if (!Member(
				Session, Bridge->Types[0], "AppendChild", EHostMemberKind::Method, Void,
				{FNativeTypeDesc::Host(TypeNames[0]), FNativeTypeDesc::ArrayOf(TypeNames[0])},
				[Bridge](const auto &Call, auto &, auto &Error)
				{
					FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
					const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
					if (!Widget)
					{
						Error = "gui.invalid_children";
						return false;
					}
					// Keep SetChildren's complete candidate validation and callback order.
					// Only move the array construction across the script/native boundary.
					std::vector<std::shared_ptr<FWidget>> Children;
					const auto Count = Widget->GetChildCount();
					const auto &Internal = std::get<FDynamicArrayHandle>(Call.Args[2]);
					if (!Internal)
					{
						Error = "gui.invalid_children";
						return false;
					}
					Children.reserve(static_cast<std::size_t>(Count) + Internal->Elements.size() + 1);
					for (const auto &Value : Internal->Elements)
					{
						Children.push_back(Payload<FWidgetView>(Value).lock());
					}
					const auto InternalCount = Children.size();
					for (std::int64_t Index = 0; Index < Count; ++Index)
					{
						const auto Existing = Widget->GetChild(Index, Error);
						if (std::find(Children.begin(), Children.begin() + InternalCount, Existing) == Children.begin() + InternalCount)
						{
							Children.push_back(Existing);
						}
					}
					Children.push_back(Payload<FWidgetView>(Call.Args[1]).lock());
					return Widget->SetChildren(std::move(Children), Error);
				},
				Error))
			{
				return false;
			}
			const char *EnumNames[]{"VS.Gui.Layout", "VS.Gui.Visibility", "VS.Gui.HitTestMode", "VS.Gui.Cursor"};
			if (!Member(
			        Session, Bridge->Types[0], "GetChildCount", EHostMemberKind::Method, Int64, {},
			        [](const auto &Call, auto &Out, auto &Error)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Error = "gui.widget_expired";
					return false;
				}
				Out = Widget->GetChildCount();
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[0], "GetChild", EHostMemberKind::Method, FNativeTypeDesc::Host(TypeNames[0]),
			        {Int64},
			        [Bridge](const auto &Call, auto &Out, auto &Error)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				const auto Child =
				    Widget ? Widget->GetChild(std::get<std::int64_t>(Call.Args[1]), Error) : nullptr;
				if (!Child)
				{
					return false;
				}
				Out = Make(Bridge, 0, std::weak_ptr<FWidget>(Child));
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[0], "GetParent", EHostMemberKind::Method,
			        FNativeTypeDesc::Host(TypeNames[0]), {},
			        [Bridge](const auto &Call, auto &Out, auto &Error)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Error = "gui.widget_expired";
					return false;
				}
				const auto Parent = Widget->GetParent();
				Out = Parent ? Make(Bridge, 0, std::weak_ptr<FWidget>(Parent)) : FValue(FHostObjectHandle{});
				return true;
			},
			        Error))
			{
				return false;
			}
			std::vector<std::vector<std::string>> Values{{"Vertical", "Horizontal", "Overlay"},
			    {"Visible", "Hidden", "Collapsed"},
			    {"SelfAndChildren", "SelfOnly", "ChildrenOnly", "None"}};
			Values.emplace_back();
			for (unsigned Index = 0; Index <= static_cast<unsigned>(ECursor::None); ++Index)
			{
				Values.back().push_back(GetCursorName(static_cast<ECursor>(Index)));
			}
			for (std::size_t Index = 0; Index < std::size(EnumNames); ++Index)
			{
				FHostTypeDesc Type;
				Type.Name = EnumNames[Index];
				Type.Kind = EHostTypeKind::Enum;
				Type.bScopedEnum = true;
				if (!Session.RegisterType(std::move(Type), Bridge->Enums[Index], Error))
				{
					return false;
				}
				for (std::size_t Entry = 0; Entry < Values[Index].size(); ++Entry)
				{
					FHostMemberDesc Desc;
					Desc.Kind = EHostMemberKind::EnumMember;
					Desc.Name = Values[Index][Entry];
					Desc.EnumValue = static_cast<std::int64_t>(Entry);
					if (!Session.RegisterMember(Bridge->Enums[Index], std::move(Desc), Error))
					{
						return false;
					}
				}
			}
			if (!Member(
			        Session, Bridge->Types[1], "Length", EHostMemberKind::Constructor,
			        FNativeTypeDesc::Host(TypeNames[1]), {Double},
			        [Bridge](const auto &C, auto &Out, auto &)
			{
				Out = Make(Bridge, 1, FLength{ELengthUnit::Pixel, std::get<double>(C.Args[0])});
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[1], "Percent", EHostMemberKind::StaticMethod,
			        FNativeTypeDesc::Host(TypeNames[1]), {Double},
			        [Bridge](const auto &C, auto &Out, auto &)
			{
				Out = Make(Bridge, 1, FLength{ELengthUnit::Percent, std::get<double>(C.Args[0])});
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[1], "Auto", EHostMemberKind::StaticMethod,
			        FNativeTypeDesc::Host(TypeNames[1]), {},
			        [Bridge](const auto &, auto &Out, auto &)
			{
				Out = Make(Bridge, 1, FLength{});
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[2], "Insets", EHostMemberKind::Constructor,
			        FNativeTypeDesc::Host(TypeNames[2]), {Double, Double, Double, Double},
			        [Bridge](const auto &C, auto &Out, auto &)
			{
				Out = Make(Bridge, 2,
				    FInsets{std::get<double>(C.Args[0]), std::get<double>(C.Args[1]),
				        std::get<double>(C.Args[2]), std::get<double>(C.Args[3])});
				return true;
			},
			        Error) ||
			    !Member(
			        Session, Bridge->Types[3], "Color", EHostMemberKind::Constructor,
			        FNativeTypeDesc::Host(TypeNames[3]), {Double, Double, Double, Double},
			        [Bridge](const auto &C, auto &Out, auto &)
			{
				Out = Make(Bridge, 3,
				    Graphics::FColor{static_cast<float>(std::get<double>(C.Args[0])),
				        static_cast<float>(std::get<double>(C.Args[1])),
				        static_cast<float>(std::get<double>(C.Args[2])),
				        static_cast<float>(std::get<double>(C.Args[3]))});
				return true;
			},
			        Error))
			{
				return false;
			}
			for (std::size_t Index = 0; Index < static_cast<std::size_t>(EProperty::Count); ++Index)
			{
				const auto Property = static_cast<EProperty>(Index);
				const auto &Definition = GetPropertyDefinition(Property);
				const auto Type = PropertyType(Property);
				if (Property == EProperty::Width || Property == EProperty::Height || Property == EProperty::Padding ||
				    Property == EProperty::Gap || Property == EProperty::Opacity || Property == EProperty::Background ||
				    Property == EProperty::Transform)
				{
					if (!Member(
					        Session, Bridge->Types[0], "Animate" + std::string(Definition.Name),
					        EHostMemberKind::Method, Void,
					        {Type, Double, Double, Double, FNativeTypeDesc::Scalar(ENativeType::Int),
					            FNativeTypeDesc::Scalar(ENativeType::Bool)},
					        [Property](const auto &Call, auto &, auto &Error)
					{
						const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
						const auto Easing = std::get<std::int32_t>(Call.Args[5]);
						if (Easing < 0 || Easing > static_cast<int>(EEasing::EaseInOut))
						{
							Error = "gui.invalid_animation_options";
							return false;
						}
						FAnimationOptions Options;
						Options.Duration = std::get<double>(Call.Args[2]);
						Options.Delay = std::get<double>(Call.Args[3]);
						Options.MaxStep = std::get<double>(Call.Args[4]);
						Options.Easing = static_cast<EEasing>(Easing);
						Options.bHoldEnd = std::get<bool>(Call.Args[6]);
						return Widget &&
						    Widget->Animate(Property, FromScript(Property, Call.Args[1]), Options, Error);
					},
					        Error) ||
					    !Member(
					        Session, Bridge->Types[0], "Animate" + std::string(Definition.Name) + "WithCallback",
					        EHostMemberKind::Method, Void,
					        {Type, Double, Double, Double, FNativeTypeDesc::Scalar(ENativeType::Int),
					            FNativeTypeDesc::Scalar(ENativeType::Bool),
					            FNativeTypeDesc::Function("fn(string,int64,int)->void")},
					        [Bridge, Property](const auto &Call, auto &, auto &Error)
					{
						FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
						const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
						if (!Widget)
						{
							Error = "gui.widget_expired";
							return false;
						}
						const auto Easing = std::get<std::int32_t>(Call.Args[5]);
						if (Easing < 0 || Easing > static_cast<int>(EEasing::EaseInOut))
						{
							Error = "gui.invalid_animation_options";
							return false;
						}
						FAnimationOptions Options;
						Options.Duration = std::get<double>(Call.Args[2]);
						Options.Delay = std::get<double>(Call.Args[3]);
						Options.MaxStep = std::get<double>(Call.Args[4]);
						Options.Easing = static_cast<EEasing>(Easing);
						Options.bHoldEnd = std::get<bool>(Call.Args[6]);
						if (std::get<FFunctionHandle>(Call.Args[7]))
						{
							if (!Call.ScriptInvoker)
							{
								Error = "gui.script_invoker_missing";
								return false;
							}
							const std::weak_ptr<const void> Program = Call.ScriptInvoker->GetProgramOwner();
							const auto Generation = Call.ScriptInvoker->GetProgramGeneration();
							auto CallbackRoot = std::make_shared<FValueRoot>();
							if (!Call.ScriptInvoker->RetainForGeneration(Call.Args[7], *CallbackRoot, Error))
							{
								return false;
							}
							Options.OnComplete = [Owner = std::weak_ptr<FBridge>(Bridge), Program, Generation,
							                         CallbackRoot = std::move(CallbackRoot)](
							                         const FAnimationEvent &Event, std::string &Failure) -> bool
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
								const auto *Value = LockedBridge->ReadRoot(*CallbackRoot);
								if (!Value)
								{
									Failure.clear();
									return true;
								}
								const std::string PropName(GetPropertyDefinition(Event.Property).Name);
								FValue Ignored;
								if (LockedBridge->Runtime().Invoker)
								{
									std::vector<FValue> Args{PropName, static_cast<std::int64_t>(Event.PlayId),
									    static_cast<std::int32_t>(Event.Outcome)};
									return LockedBridge->Runtime().Invoker->InvokeCallable(
									    std::get<FFunctionHandle>(*Value), Args, Ignored, Failure);
								}
								if (LockedBridge->Services.Invoke)
								{
									std::vector<FValue> Args{*Value, PropName, static_cast<std::int64_t>(Event.PlayId),
									    static_cast<std::int32_t>(Event.Outcome)};
									return LockedBridge->Services.Invoke("VS.Gui.Internal.DispatchAnimationEvent", Args,
									    Ignored, Failure);
								}
								Failure = "gui.script_execution_bridge_unavailable";
								return false;
							};
						}
						return Widget->Animate(Property, FromScript(Property, Call.Args[1]), Options, Error);
					},
					        Error) ||
					    !Member(
					        Session, Bridge->Types[0], "Stop" + std::string(Definition.Name) + "Animation",
					        EHostMemberKind::Method, Void, {},
					        [Property](const auto &Call, auto &, auto &Error)
					{
						const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
						return Widget && Widget->StopAnimation(Property, Error);
					},
					        Error) ||
					    !Member(
					        Session, Bridge->Types[0], "GetPresented" + std::string(Definition.Name),
					        EHostMemberKind::Method, Type, {},
					        [Bridge, Property](const auto &Call, auto &Out, auto &Error)
					{
						const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
						FPropertyValue Value;
						if (!Widget || !Widget->GetPresentation(Property, Value, Error))
						{
							return false;
						}
						Out = ToScript(Bridge, Property, Value);
						return true;
					},
					        Error))
					{
						return false;
					}
				}
				if (!Member(
				        Session, Bridge->Types[0], "GetFallback" + std::string(Definition.Name),
				        EHostMemberKind::Method, Type, {},
				        [Bridge, Property](const auto &Call, auto &Out, auto &Error)
				{
					const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
					FPropertyValue Value;
					if (!Widget || !Widget->GetFallback(Property, Value, Error))
					{
						return false;
					}
					Out = ToScript(Bridge, Property, Value);
					return true;
				},
				        Error))
				{
					return false;
				}
				if (!Member(
				        Session, Bridge->Types[0], "Get" + std::string(Definition.Name), EHostMemberKind::Method, Type,
				        {},
				        [Bridge, Property](const auto &C, auto &Out, auto &Error)
				{
					const auto Widget = static_cast<const FWidgetView *>(C.HostThis)->lock();
					struct FInvokerScope
					{
						~FInvokerScope()
						{
							Bridge.Runtime().Invoker = Previous;
						}
						FBridge &Bridge;
						IScriptCallInvoker *Previous;
					} Guard{*Bridge, Bridge->Runtime().Invoker};
					Bridge->Runtime().Invoker = C.ScriptInvoker;
					FPropertyValue Value;
					if (!Widget || !Widget->Get(Property, Value, Error))
					{
						return false;
					}
					Out = ToScript(Bridge, Property, Value);
					return true;
				},
				        Error) ||
				    !Member(
				        Session, Bridge->Types[0], "Set" + std::string(Definition.Name), EHostMemberKind::Method, Void,
				        {Type},
				        [Property](const auto &C, auto &, auto &Error)
				{
					const auto Widget = static_cast<const FWidgetView *>(C.HostThis)->lock();
					return Widget && Widget->Set(Property, FromScript(Property, C.Args[1]), Error);
				},
				        Error) ||
				    !Member(
				        Session, Bridge->Types[0], "Apply" + std::string(Definition.Name), EHostMemberKind::Method, Void,
				        {Type},
				        [Property](const auto &C, auto &, auto &Error)
				{
					const auto Widget = static_cast<const FWidgetView *>(C.HostThis)->lock();
					return Widget && Widget->SetSynchronized(Property, FromScript(Property, C.Args[1]), Error);
				}, Error) ||
				    !Member(
				        Session, Bridge->Types[0], "ApplyClear" + std::string(Definition.Name), EHostMemberKind::Method,
				        Void, {},
				        [Property](const auto &C, auto &, auto &Error)
				{
					const auto Widget = static_cast<const FWidgetView *>(C.HostThis)->lock();
					return Widget && Widget->ClearSynchronized(Property, Error);
				}, Error) ||
				    !Member(
				        Session, Bridge->Types[0], "Clear" + std::string(Definition.Name), EHostMemberKind::Method,
				        Void, {},
				        [Property](const auto &C, auto &, auto &Error)
				{
					const auto Widget = static_cast<const FWidgetView *>(C.HostThis)->lock();
					return Widget && Widget->Clear(Property, Error);
				},
				        Error))
				{
					return false;
				}
			}
			if (!Member(
			        Session, Bridge->Types[4], "__NativeElements", EHostMemberKind::Constructor,
			        FNativeTypeDesc::Host(TypeNames[4]), {},
			        [Bridge](const auto &, auto &Out, auto &)
			{
				Out = Make(Bridge, 4, Bridge->Runtime().Find);
				return true;
			},
			        Error))
			{
				return false;
			}
			if (!Member(
			        Session, Bridge->Types[4], "HasLookup", EHostMemberKind::Method,
			        FNativeTypeDesc::Scalar(ENativeType::Bool), {},
			        [](const auto &Call, auto &Out, auto &)
			{
				Out = static_cast<bool>(
				    *static_cast<const std::function<std::shared_ptr<FWidget>(const std::string &)> *>(
				        Call.HostThis));
				return true;
			},
			        Error, true))
			{
				return false;
			}
			for (const auto &Name : {"Find", "Require"})
			{
				if (!Member(
				        Session, Bridge->Types[4], Name, EHostMemberKind::Method, FNativeTypeDesc::Host(TypeNames[0]),
				        {String},
				        [Bridge, bRequired = std::string(Name) == "Require"](const auto &C, auto &Out, auto &Error)
				{
					const auto Find =
					    static_cast<const std::function<std::shared_ptr<FWidget>(const std::string &)> *>(
					        C.HostThis);
					const auto &Id = std::get<std::string>(C.Args[1]);
					const auto Widget = *Find ? (*Find)(Id) : nullptr;
					if (!Widget && bRequired)
					{
						Error = "gui.element_required: " + Id;
						return false;
					}
					Out =
					    Widget ? Make(Bridge, 0, std::weak_ptr<FWidget>(Widget)) : FValue(FHostObjectHandle{});
					return true;
				},
				        Error, true))
				{
					return false;
				}
			}
			for (const auto &Name : {"StopPropagation", "StopImmediatePropagation", "PreventDefault"})
			{
				if (!Member(
				        Session, Bridge->Types[5], Name, EHostMemberKind::Method, Void, {},
				        [Name = std::string(Name)](const auto &C, auto &, auto &Error)
				{
					const auto &Event = *static_cast<const std::shared_ptr<FScriptEvent> *>(C.HostThis);
					if (!Event->Active)
					{
						Error = "gui.event_expired";
						return false;
					}
					if (Name == "PreventDefault")
					{
						Event->Active->PreventDefault();
					}
					else if (Name == "StopPropagation")
					{
						Event->Active->StopPropagation();
					}
					else
					{
						Event->Active->StopImmediatePropagation();
					}
					return true;
				},
				        Error))
				{
					return false;
				}
			}
			for (const auto &Name : {"NativeTarget", "NativeCurrentTarget"})
			{
				if (!Member(
				        Session, Bridge->Types[5], Name, EHostMemberKind::PropertyGetter,
				        FNativeTypeDesc::Host(TypeNames[0]), {},
				        [Bridge, bTarget = std::string(Name) == "NativeTarget"](const auto &C, auto &Out, auto &)
				{
					const auto &Event = *static_cast<const std::shared_ptr<FScriptEvent> *>(C.HostThis);
					Out = Make(Bridge, 0, bTarget ? Event->Target : Event->Sender);
					return true;
				},
				        Error))
				{
					return false;
				}
			}
			const auto InputProperty =
			    [&](const char *Name, ENativeType Type, std::function<FValue(const Platform::FEvent &)> Read)
			{
				return Member(
				    Session, Bridge->Types[5], Name, EHostMemberKind::PropertyGetter, FNativeTypeDesc::Scalar(Type), {},
				    [Read = std::move(Read)](const auto &C, auto &Out, auto &)
				{
					Out = Read((*static_cast<const std::shared_ptr<FScriptEvent> *>(C.HostThis))->Input);
					return true;
				},
				    Error);
			};
			if (!Member(Session, Bridge->Types[5], "DefaultPrevented", EHostMemberKind::PropertyGetter,
			        FNativeTypeDesc::Scalar(ENativeType::Bool), {},
			        [](const auto &Call, auto &Out, auto &)
			{
				const auto &Event = *static_cast<const std::shared_ptr<FScriptEvent> *>(Call.HostThis);
				Out = Event->Active ? Event->Active->bDefaultPrevented : Event->bDefaultPrevented;
				return true;
			}, Error) ||
			    !InputProperty("Type", ENativeType::Int,
			        [](const auto &I)
			{
				return static_cast<std::int32_t>(I.Type);
			}) ||
			    !InputProperty("Key", ENativeType::Int,
			        [](const auto &I)
			{
				return static_cast<std::int32_t>(I.Key);
			}) ||
			    !InputProperty("ScanCode", ENativeType::Int, [](const auto &I)
			{
				return I.ScanCode;
			}) ||
			    !InputProperty("Button", ENativeType::Int, [](const auto &I)
			{
				return I.Button;
			}) ||
			    !InputProperty("Modifiers", ENativeType::Unsigned, [](const auto &I)
			{
				return I.Modifiers;
			}) ||
			    !InputProperty("Buttons", ENativeType::Unsigned, [](const auto &I)
			{
				return I.Buttons;
			}) ||
			    !InputProperty("PointerId", ENativeType::UInt64, [](const auto &I)
			{
				return I.PointerId;
			}) ||
			    !InputProperty("DeviceId", ENativeType::UInt64, [](const auto &I)
			{
				return I.DeviceId;
			}) ||
			    !InputProperty("WindowId", ENativeType::UInt64, [](const auto &I)
			{
				return I.WindowId;
			}) ||
			    !InputProperty("TimestampNanoseconds", ENativeType::UInt64, [](const auto &I)
			{
				return I.TimestampNanoseconds;
			}) ||
			    !InputProperty("SelectionStart", ENativeType::Int64, [](const auto &I)
			{
				return I.SelectionStart;
			}) ||
			    !InputProperty("SelectionLength", ENativeType::Int64, [](const auto &I)
			{
				return I.SelectionLength;
			}) ||
			    !InputProperty("Text", ENativeType::String, [](const auto &I)
			{
				return I.Text;
			}) ||
			    !InputProperty("Repeat", ENativeType::Bool, [](const auto &I)
			{
				return I.bRepeat;
			}) ||
			    !InputProperty("PointerKind", ENativeType::Int, [](const auto &I)
			{
				return static_cast<std::int32_t>(I.PointerKind);
			}) ||
			    !InputProperty("DeviceKind", ENativeType::Int, [](const auto &I)
			{
				return static_cast<std::int32_t>(I.DeviceKind);
			}) ||
			    !InputProperty("DeviceName", ENativeType::String, [](const auto &I)
			{
				return I.DeviceName;
			}) ||
			    !InputProperty("AggregateDevice", ENativeType::Bool, [](const auto &I)
			{
				return I.bAggregateDevice;
			}) ||
			    !InputProperty("Synthetic", ENativeType::Bool, [](const auto &I)
			{
				return I.bSynthetic;
			}) ||
			    !InputProperty("HasPosition", ENativeType::Bool, [](const auto &I)
			{
				return I.bHasPosition;
			}) ||
			    !InputProperty("GesturePhase", ENativeType::Int, [](const auto &I)
			{
				return static_cast<std::int32_t>(I.GesturePhase);
			}) ||
			    !InputProperty("GestureScale", ENativeType::Double, [](const auto &I)
			{
				return I.GestureScale;
			}) ||
			    !InputProperty("PathCount", ENativeType::Int64, [](const auto &I)
			{
				return static_cast<std::int64_t>(I.Paths.size());
			}) ||
			    !Member(Session, Bridge->Types[5], "GetPath", EHostMemberKind::Method, String,
			        {FNativeTypeDesc::Scalar(ENativeType::Int64)},
			        [](const auto &Call, auto &Out, auto &Failure)
			{
				const auto &Paths = (*static_cast<const std::shared_ptr<FScriptEvent> *>(Call.HostThis))->Input.Paths;
				const auto Index = std::get<std::int64_t>(Call.Args[1]);
				if (Index < 0 || static_cast<std::size_t>(Index) >= Paths.size())
				{
					Failure = "gui.invalid_index: drop path index out of range";
					return false;
				}
				Out = Paths[static_cast<std::size_t>(Index)];
				return true;
			}, Error, true))
			{
				return false;
			}
			if (!Member(
			        Session, Bridge->Types[5], "Phase", EHostMemberKind::PropertyGetter,
			        FNativeTypeDesc::Scalar(ENativeType::Int), {},
			        [](const auto &Call, auto &Out, auto &)
			{
				Out = static_cast<std::int32_t>(
				    (*static_cast<const std::shared_ptr<FScriptEvent> *>(Call.HostThis))->Phase);
				return true;
			},
			        Error))
			{
				return false;
			}
			for (const auto &Name : {"X", "Y", "DeltaX", "DeltaY", "Pressure"})
			{
				if (!Member(
				        Session, Bridge->Types[5], Name, EHostMemberKind::PropertyGetter, Double, {},
				        [Name = std::string(Name)](const auto &C, auto &Out, auto &)
				{
					const auto &Input =
					    (*static_cast<const std::shared_ptr<FScriptEvent> *>(C.HostThis))->Input;
					Out = Name == "X"      ? Input.X
					    : Name == "Y"      ? Input.Y
					    : Name == "DeltaX" ? Input.DeltaX
					    : Name == "DeltaY" ? Input.DeltaY
					                       : Input.Pressure;
					return true;
				},
				        Error))
				{
					return false;
				}
			}
			return RegisterResourceBindings(Session, Bridge, Error) && RegisterStyleBindings(Session, Bridge, Error) &&
			    RegisterRuntimeBindings(Session, Bridge, Error) && RegisterWidgetEvents(Session, Bridge, Error) &&
			    RegisterWidgetGeometry(Session, Bridge, Error) && RegisterControlBindings(Session, Bridge, Error) &&
			    RegisterPaintBindings(Session, Bridge, Error);
		}
	} // namespace ScriptBindings
} // namespace VeroScript::Gui
