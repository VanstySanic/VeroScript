// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiUiaBridge.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <UIAutomation.h>
#include <atomic>
#include <mutex>
#include <unordered_map>

namespace VeroScript::Gui
{
	namespace
	{
		std::wstring Utf8ToWide(const std::string& Text)
		{
			if (Text.empty()) return {};
			const int Needed = ::MultiByteToWideChar(CP_UTF8, 0, Text.data(), static_cast<int>(Text.size()), nullptr, 0);
			if (Needed <= 0) return {};
			std::wstring Out(static_cast<std::size_t>(Needed), L'\0');
			::MultiByteToWideChar(CP_UTF8, 0, Text.data(), static_cast<int>(Text.size()), Out.data(), Needed);
			return Out;
		}

		std::string WideToUtf8(const wchar_t* Text)
		{
			if (!Text || !*Text) return {};
			const int Len = static_cast<int>(::wcslen(Text));
			const int Needed = ::WideCharToMultiByte(CP_UTF8, 0, Text, Len, nullptr, 0, nullptr, nullptr);
			if (Needed <= 0) return {};
			std::string Out(static_cast<std::size_t>(Needed), '\0');
			::WideCharToMultiByte(CP_UTF8, 0, Text, Len, Out.data(), Needed, nullptr, nullptr);
			return Out;
		}

		long ToUiaControlType(EAccessibilityRole Role) noexcept
		{
			switch (Role)
			{
			case EAccessibilityRole::Window: return UIA_WindowControlTypeId;
			case EAccessibilityRole::Text: return UIA_TextControlTypeId;
			case EAccessibilityRole::Image: return UIA_ImageControlTypeId;
			case EAccessibilityRole::Button: return UIA_ButtonControlTypeId;
			case EAccessibilityRole::CheckBox:
			case EAccessibilityRole::Switch: return UIA_CheckBoxControlTypeId;
			case EAccessibilityRole::RadioButton: return UIA_RadioButtonControlTypeId;
			case EAccessibilityRole::ProgressBar: return UIA_ProgressBarControlTypeId;
			case EAccessibilityRole::Slider: return UIA_SliderControlTypeId;
			case EAccessibilityRole::ScrollBar: return UIA_ScrollBarControlTypeId;
			case EAccessibilityRole::TextBox:
			case EAccessibilityRole::TextArea:
			case EAccessibilityRole::PasswordBox:
			case EAccessibilityRole::NumberBox: return UIA_EditControlTypeId;
			case EAccessibilityRole::Dialog:
			case EAccessibilityRole::Popup: return UIA_PaneControlTypeId;
			case EAccessibilityRole::ToolTip: return UIA_ToolTipControlTypeId;
			case EAccessibilityRole::List: return UIA_ListControlTypeId;
			case EAccessibilityRole::ListItem: return UIA_ListItemControlTypeId;
			case EAccessibilityRole::Tab: return UIA_TabItemControlTypeId;
			case EAccessibilityRole::TabList: return UIA_TabControlTypeId;
			case EAccessibilityRole::Table: return UIA_TableControlTypeId;
			case EAccessibilityRole::Tree: return UIA_TreeControlTypeId;
			default: return UIA_GroupControlTypeId;
			}
		}

		struct FSharedUiaState;
		class FGuiUiaNodeProvider;
		class FGuiUiaRootProvider;

		struct FSharedUiaState : public std::enable_shared_from_this<FSharedUiaState>
		{
			std::mutex Mutex;
			std::weak_ptr<FContext> Context;
			HWND Hwnd = nullptr;
			FAccessibilitySnapshot Snapshot;
			bool bValid = true;
			FGuiUiaRootProvider* RootProvider = nullptr;
			std::unordered_map<std::uint64_t, FGuiUiaNodeProvider*> NodeProviders;

			IRawElementProviderFragment* GetOrCreateNodeLocked(std::uint64_t WidgetId);
		};

		class FGuiUiaNodeProvider final : public IRawElementProviderSimple,
		                                  public IRawElementProviderFragment,
		                                  public IInvokeProvider,
		                                  public IToggleProvider,
		                                  public IValueProvider
		{
		public:
			FGuiUiaNodeProvider(std::shared_ptr<FSharedUiaState> InState, std::uint64_t InWidgetId)
			    : State(std::move(InState)), WidgetId(InWidgetId)
			{
			}

			// IUnknown
			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return static_cast<ULONG>(RefCount.fetch_add(1, std::memory_order_relaxed) + 1);
			}
			ULONG STDMETHODCALLTYPE Release() override
			{
				const ULONG Remaining = static_cast<ULONG>(RefCount.fetch_sub(1, std::memory_order_acq_rel) - 1);
				if (Remaining == 0)
				{
					delete this;
				}
				return Remaining;
			}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Riid, void** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				if (Riid == IID_IUnknown || Riid == __uuidof(IRawElementProviderSimple))
				{
					*Out = static_cast<IRawElementProviderSimple*>(this);
				}
				else if (Riid == __uuidof(IRawElementProviderFragment))
				{
					*Out = static_cast<IRawElementProviderFragment*>(this);
				}
				else if (Riid == __uuidof(IInvokeProvider))
				{
					*Out = static_cast<IInvokeProvider*>(this);
				}
				else if (Riid == __uuidof(IToggleProvider))
				{
					*Out = static_cast<IToggleProvider*>(this);
				}
				else if (Riid == __uuidof(IValueProvider))
				{
					*Out = static_cast<IValueProvider*>(this);
				}
				else
				{
					return E_NOINTERFACE;
				}
				AddRef();
				return S_OK;
			}

			// IRawElementProviderSimple
			HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* Out) override
			{
				if (!Out) return E_POINTER;
				*Out = ProviderOptions_ServerSideProvider;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID PatternId, IUnknown** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				const auto* Node = State->Snapshot.FindNode(WidgetId);
				if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
				if (PatternId == UIA_InvokePatternId && Node->SupportsAction(EAccessibilityAction::Invoke))
				{
					*Out = static_cast<IInvokeProvider*>(this);
					AddRef();
				}
				else if (PatternId == UIA_TogglePatternId && Node->SupportsAction(EAccessibilityAction::Toggle))
				{
					*Out = static_cast<IToggleProvider*>(this);
					AddRef();
				}
				else if (PatternId == UIA_ValuePatternId &&
				         (Node->Role == EAccessibilityRole::TextBox || Node->Role == EAccessibilityRole::TextArea ||
				          Node->Role == EAccessibilityRole::PasswordBox || Node->Role == EAccessibilityRole::NumberBox ||
				          Node->Role == EAccessibilityRole::Slider))
				{
					*Out = static_cast<IValueProvider*>(this);
					AddRef();
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID PropertyId, VARIANT* Out) override
			{
				if (!Out) return E_POINTER;
				::VariantInit(Out);
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				const auto* Node = State->Snapshot.FindNode(WidgetId);
				if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
				switch (PropertyId)
				{
				case UIA_ControlTypePropertyId:
					Out->vt = VT_I4;
					Out->lVal = ToUiaControlType(Node->Role);
					break;
				case UIA_NamePropertyId:
					Out->vt = VT_BSTR;
					Out->bstrVal = ::SysAllocString(Utf8ToWide(Node->Name).c_str());
					break;
				case UIA_HelpTextPropertyId:
					Out->vt = VT_BSTR;
					Out->bstrVal = ::SysAllocString(Utf8ToWide(Node->Description).c_str());
					break;
				case UIA_AutomationIdPropertyId:
					Out->vt = VT_BSTR;
					Out->bstrVal = ::SysAllocString(Utf8ToWide(Node->LogicalKey).c_str());
					break;
				case UIA_IsEnabledPropertyId:
					Out->vt = VT_BOOL;
					Out->boolVal = Node->HasState(EAccessibilityState::Disabled) ? VARIANT_FALSE : VARIANT_TRUE;
					break;
				case UIA_IsKeyboardFocusablePropertyId:
					Out->vt = VT_BOOL;
					Out->boolVal = Node->HasState(EAccessibilityState::Focusable) ? VARIANT_TRUE : VARIANT_FALSE;
					break;
				case UIA_HasKeyboardFocusPropertyId:
					Out->vt = VT_BOOL;
					Out->boolVal = Node->bFocused ? VARIANT_TRUE : VARIANT_FALSE;
					break;
				case UIA_IsPasswordPropertyId:
					Out->vt = VT_BOOL;
					Out->boolVal = Node->HasState(EAccessibilityState::Password) ? VARIANT_TRUE : VARIANT_FALSE;
					break;
				case UIA_IsControlElementPropertyId:
				case UIA_IsContentElementPropertyId:
					Out->vt = VT_BOOL;
					Out->boolVal = VARIANT_TRUE;
					break;
				default:
					break;
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				return S_OK;
			}

			// IRawElementProviderFragment
			HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection Direction, IRawElementProviderFragment** Out) override;
			HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				SAFEARRAY* Array = ::SafeArrayCreateVector(VT_I4, 0, 3);
				if (!Array) return E_OUTOFMEMORY;
				int Values[3] = {
				    UiaAppendRuntimeId,
				    static_cast<int>(WidgetId & 0xFFFFFFFFu),
				    static_cast<int>((WidgetId >> 32) & 0xFFFFFFFFu)
				};
				for (LONG I = 0; I < 3; ++I)
				{
					::SafeArrayPutElement(Array, &I, &Values[I]);
				}
				*Out = Array;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* Out) override
			{
				if (!Out) return E_POINTER;
				*Out = {};
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				const auto* Node = State->Snapshot.FindNode(WidgetId);
				if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
				double OriginX = 0.0, OriginY = 0.0;
				if (State->Hwnd && ::IsWindow(State->Hwnd))
				{
					POINT Pt{0, 0};
					if (::ClientToScreen(State->Hwnd, &Pt))
					{
						OriginX = static_cast<double>(Pt.x);
						OriginY = static_cast<double>(Pt.y);
					}
				}
				Out->left = OriginX + Node->Bounds.X;
				Out->top = OriginY + Node->Bounds.Y;
				Out->width = Node->Bounds.Width;
				Out->height = Node->Bounds.Height;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE SetFocus() override
			{
				return PostAction(EAccessibilityAction::Focus, {});
			}
			HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** Out) override;

			// IInvokeProvider
			HRESULT STDMETHODCALLTYPE Invoke() override
			{
				return PostAction(EAccessibilityAction::Invoke, {});
			}

			// IToggleProvider
			HRESULT STDMETHODCALLTYPE Toggle() override
			{
				return PostAction(EAccessibilityAction::Toggle, {});
			}
			HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState* Out) override
			{
				if (!Out) return E_POINTER;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				const auto* Node = State->Snapshot.FindNode(WidgetId);
				if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
				if (Node->HasState(EAccessibilityState::Indeterminate)) *Out = ToggleState_Indeterminate;
				else if (Node->HasState(EAccessibilityState::Checked)) *Out = ToggleState_On;
				else *Out = ToggleState_Off;
				return S_OK;
			}

			// IValueProvider
			HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR Val) override
			{
				return PostAction(EAccessibilityAction::SetValue, WideToUtf8(Val));
			}
			HRESULT STDMETHODCALLTYPE get_Value(BSTR* Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				const auto* Node = State->Snapshot.FindNode(WidgetId);
				if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
				// PasswordBox values are already masked in FAccessibilitySnapshot.
				*Out = ::SysAllocString(Utf8ToWide(Node->Value).c_str());
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* Out) override
			{
				if (!Out) return E_POINTER;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				const auto* Node = State->Snapshot.FindNode(WidgetId);
				if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
				*Out = Node->HasState(EAccessibilityState::ReadOnly) ? TRUE : FALSE;
				return S_OK;
			}

		private:
			HRESULT PostAction(EAccessibilityAction Action, std::string Text)
			{
				std::shared_ptr<FContext> Context;
				std::uint64_t Generation = 0;
				{
					std::lock_guard<std::mutex> Lock(State->Mutex);
					if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
					const auto* Node = State->Snapshot.FindNode(WidgetId);
					if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
					Generation = Node->MountGeneration;
					Context = State->Context.lock();
				}
				if (!Context || !Context->IsOpen()) return UIA_E_ELEMENTNOTAVAILABLE;
				std::string Error;
				const std::uint64_t TargetId = WidgetId;
				const bool bPosted = Context->Post(
				    [WeakCtx = std::weak_ptr<FContext>(Context), TargetId, Generation, Action,
				     Text = std::move(Text)](std::string& Failure) -> bool
				    {
					    const auto Ctx = WeakCtx.lock();
					    if (!Ctx || !Ctx->IsOpen()) return true;
					    std::string ActionErr;
					    Ctx->PerformAccessibilityAction(TargetId, Generation, Action, Text, ActionErr);
					    Failure.clear();
					    return true;
				    },
				    Error);
				return bPosted ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
			}

			std::atomic<long> RefCount{1};
			std::shared_ptr<FSharedUiaState> State;
			std::uint64_t WidgetId = 0;
		};

		class FGuiUiaRootProvider final : public IRawElementProviderSimple,
		                                  public IRawElementProviderFragment,
		                                  public IRawElementProviderFragmentRoot
		{
		public:
			explicit FGuiUiaRootProvider(std::shared_ptr<FSharedUiaState> InState) : State(std::move(InState))
			{
			}

			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return static_cast<ULONG>(RefCount.fetch_add(1, std::memory_order_relaxed) + 1);
			}
			ULONG STDMETHODCALLTYPE Release() override
			{
				const ULONG Remaining = static_cast<ULONG>(RefCount.fetch_sub(1, std::memory_order_acq_rel) - 1);
				if (Remaining == 0)
				{
					delete this;
				}
				return Remaining;
			}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Riid, void** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				if (Riid == IID_IUnknown || Riid == __uuidof(IRawElementProviderSimple))
				{
					*Out = static_cast<IRawElementProviderSimple*>(this);
				}
				else if (Riid == __uuidof(IRawElementProviderFragment))
				{
					*Out = static_cast<IRawElementProviderFragment*>(this);
				}
				else if (Riid == __uuidof(IRawElementProviderFragmentRoot))
				{
					*Out = static_cast<IRawElementProviderFragmentRoot*>(this);
				}
				else
				{
					return E_NOINTERFACE;
				}
				AddRef();
				return S_OK;
			}

			HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* Out) override
			{
				if (!Out) return E_POINTER;
				*Out = ProviderOptions_ServerSideProvider;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID PropertyId, VARIANT* Out) override
			{
				if (!Out) return E_POINTER;
				::VariantInit(Out);
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				switch (PropertyId)
				{
				case UIA_ControlTypePropertyId:
					Out->vt = VT_I4;
					Out->lVal = UIA_WindowControlTypeId;
					break;
				case UIA_NamePropertyId:
					Out->vt = VT_BSTR;
					Out->bstrVal = ::SysAllocString(L"VeroScript GUI");
					break;
				case UIA_IsControlElementPropertyId:
				case UIA_IsContentElementPropertyId:
					Out->vt = VT_BOOL;
					Out->boolVal = VARIANT_TRUE;
					break;
				default:
					break;
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid || !State->Hwnd) return S_OK;
				return ::UiaHostProviderFromHwnd(State->Hwnd, Out);
			}

			HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection Direction, IRawElementProviderFragment** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				if ((Direction == NavigateDirection_FirstChild || Direction == NavigateDirection_LastChild) &&
				    State->Snapshot.RootWidgetId != 0 && State->Snapshot.FindNode(State->Snapshot.RootWidgetId))
				{
					*Out = State->GetOrCreateNodeLocked(State->Snapshot.RootWidgetId);
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* Out) override
			{
				if (!Out) return E_POINTER;
				*Out = {};
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				if (State->Hwnd && ::IsWindow(State->Hwnd))
				{
					RECT Rect{};
					if (::GetWindowRect(State->Hwnd, &Rect))
					{
						Out->left = static_cast<double>(Rect.left);
						Out->top = static_cast<double>(Rect.top);
						Out->width = static_cast<double>(Rect.right - Rect.left);
						Out->height = static_cast<double>(Rect.bottom - Rect.top);
					}
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE SetFocus() override
			{
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = static_cast<IRawElementProviderFragmentRoot*>(this);
				AddRef();
				return S_OK;
			}

			// IRawElementProviderFragmentRoot
			HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double X, double Y,
			                                                   IRawElementProviderFragment** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				double LocalX = X, LocalY = Y;
				if (State->Hwnd && ::IsWindow(State->Hwnd))
				{
					POINT Pt{static_cast<LONG>(X), static_cast<LONG>(Y)};
					if (::ScreenToClient(State->Hwnd, &Pt))
					{
						LocalX = static_cast<double>(Pt.x);
						LocalY = static_cast<double>(Pt.y);
					}
				}
				// Deepest node containing (LocalX, LocalY) in reverse pre-order.
				for (auto It = State->Snapshot.Nodes.rbegin(); It != State->Snapshot.Nodes.rend(); ++It)
				{
					if (It->Bounds.Contains(LocalX, LocalY))
					{
						*Out = State->GetOrCreateNodeLocked(It->WidgetId);
						return S_OK;
					}
				}
				return S_OK;
			}
			HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** Out) override
			{
				if (!Out) return E_POINTER;
				*Out = nullptr;
				std::lock_guard<std::mutex> Lock(State->Mutex);
				if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
				if (State->Snapshot.FocusedWidgetId != 0 &&
				    State->Snapshot.FindNode(State->Snapshot.FocusedWidgetId))
				{
					*Out = State->GetOrCreateNodeLocked(State->Snapshot.FocusedWidgetId);
				}
				return S_OK;
			}

		private:
			std::atomic<long> RefCount{1};
			std::shared_ptr<FSharedUiaState> State;
		};

		IRawElementProviderFragment* FSharedUiaState::GetOrCreateNodeLocked(std::uint64_t WidgetId)
		{
			auto Found = NodeProviders.find(WidgetId);
			if (Found != NodeProviders.end())
			{
				Found->second->AddRef();
				return Found->second;
			}
			auto* Node = new FGuiUiaNodeProvider(shared_from_this(), WidgetId);
			// Keep an owning reference in the map; callers receive an extra AddRef.
			NodeProviders.emplace(WidgetId, Node);
			Node->AddRef();
			return Node;
		}

		HRESULT STDMETHODCALLTYPE FGuiUiaNodeProvider::Navigate(NavigateDirection Direction,
		                                                        IRawElementProviderFragment** Out)
		{
			if (!Out) return E_POINTER;
			*Out = nullptr;
			std::lock_guard<std::mutex> Lock(State->Mutex);
			if (!State->bValid) return UIA_E_ELEMENTNOTAVAILABLE;
			const auto* Node = State->Snapshot.FindNode(WidgetId);
			if (!Node) return UIA_E_ELEMENTNOTAVAILABLE;
			switch (Direction)
			{
			case NavigateDirection_Parent:
				if (Node->ParentWidgetId != 0 && State->Snapshot.FindNode(Node->ParentWidgetId))
				{
					*Out = State->GetOrCreateNodeLocked(Node->ParentWidgetId);
				}
				else if (State->RootProvider)
				{
					State->RootProvider->AddRef();
					*Out = static_cast<IRawElementProviderFragment*>(State->RootProvider);
				}
				break;
			case NavigateDirection_FirstChild:
				if (!Node->ChildWidgetIds.empty())
				{
					*Out = State->GetOrCreateNodeLocked(Node->ChildWidgetIds.front());
				}
				break;
			case NavigateDirection_LastChild:
				if (!Node->ChildWidgetIds.empty())
				{
					*Out = State->GetOrCreateNodeLocked(Node->ChildWidgetIds.back());
				}
				break;
			case NavigateDirection_NextSibling:
			case NavigateDirection_PreviousSibling:
				if (Node->ParentWidgetId != 0)
				{
					if (const auto* Parent = State->Snapshot.FindNode(Node->ParentWidgetId))
					{
						const auto& Siblings = Parent->ChildWidgetIds;
						for (std::size_t I = 0; I < Siblings.size(); ++I)
						{
							if (Siblings[I] == WidgetId)
							{
								if (Direction == NavigateDirection_NextSibling && I + 1 < Siblings.size())
								{
									*Out = State->GetOrCreateNodeLocked(Siblings[I + 1]);
								}
								else if (Direction == NavigateDirection_PreviousSibling && I > 0)
								{
									*Out = State->GetOrCreateNodeLocked(Siblings[I - 1]);
								}
								break;
							}
						}
					}
				}
				break;
			default:
				break;
			}
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE FGuiUiaNodeProvider::get_FragmentRoot(IRawElementProviderFragmentRoot** Out)
		{
			if (!Out) return E_POINTER;
			*Out = nullptr;
			std::lock_guard<std::mutex> Lock(State->Mutex);
			if (!State->bValid || !State->RootProvider) return UIA_E_ELEMENTNOTAVAILABLE;
			State->RootProvider->AddRef();
			*Out = static_cast<IRawElementProviderFragmentRoot*>(State->RootProvider);
			return S_OK;
		}
	} // namespace

	struct FWin32UiaBridge::FImpl
	{
		std::shared_ptr<FSharedUiaState> State;
		FGuiUiaRootProvider* RootProvider = nullptr;
	};

	FWin32UiaBridge::FWin32UiaBridge() = default;
	FWin32UiaBridge::~FWin32UiaBridge()
	{
		Detach();
	}

	bool FWin32UiaBridge::Attach(std::shared_ptr<FContext> Context, std::uintptr_t NativeHwnd, std::string& Error)
	{
		Error.clear();
		if (!Context || !Context->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		Detach();
		auto Next = std::make_unique<FImpl>();
		Next->State = std::make_shared<FSharedUiaState>();
		Next->State->Context = Context;
		Next->State->Hwnd = reinterpret_cast<HWND>(NativeHwnd);
		Next->RootProvider = new FGuiUiaRootProvider(Next->State);
		Next->State->RootProvider = Next->RootProvider;
		Impl = std::move(Next);
		return RefreshSnapshot(Error);
	}

	bool FWin32UiaBridge::RefreshSnapshot(std::string& Error)
	{
		if (!Impl || !Impl->State)
		{
			Error = "gui.uia_not_attached";
			return false;
		}
		std::shared_ptr<FContext> Context;
		{
			std::lock_guard<std::mutex> Lock(Impl->State->Mutex);
			if (!Impl->State->bValid)
			{
				Error = "gui.uia_not_attached";
				return false;
			}
			Context = Impl->State->Context.lock();
		}
		if (!Context || !Context->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		FAccessibilitySnapshot Snapshot;
		if (!Context->CaptureAccessibilitySnapshot(Snapshot, Error))
		{
			return false;
		}
		std::lock_guard<std::mutex> Lock(Impl->State->Mutex);
		Impl->State->Snapshot = std::move(Snapshot);
		Error.clear();
		return true;
	}

	bool FWin32UiaBridge::HandleWmGetObject(std::uintptr_t WParam, std::intptr_t LParam, std::intptr_t& OutLResult)
	{
		OutLResult = 0;
		if (!Impl || !Impl->State || !Impl->RootProvider)
		{
			return false;
		}
		if (static_cast<long>(LParam) != UiaRootObjectId)
		{
			return false;
		}
		HWND Hwnd = nullptr;
		{
			std::lock_guard<std::mutex> Lock(Impl->State->Mutex);
			if (!Impl->State->bValid) return false;
			Hwnd = Impl->State->Hwnd;
		}
		if (!Hwnd)
		{
			return false;
		}
		OutLResult = static_cast<std::intptr_t>(::UiaReturnRawElementProvider(
		    Hwnd, static_cast<WPARAM>(WParam), static_cast<LPARAM>(LParam),
		    static_cast<IRawElementProviderSimple*>(Impl->RootProvider)));
		return true;
	}

	void FWin32UiaBridge::Detach()
	{
		if (!Impl) return;
		std::vector<FGuiUiaNodeProvider*> NodesToRelease;
		FGuiUiaRootProvider* RootToRelease = Impl->RootProvider;
		if (Impl->State)
		{
			std::lock_guard<std::mutex> Lock(Impl->State->Mutex);
			Impl->State->bValid = false;
			Impl->State->RootProvider = nullptr;
			Impl->State->Snapshot = {};
			NodesToRelease.reserve(Impl->State->NodeProviders.size());
			for (auto& [Id, Provider] : Impl->State->NodeProviders)
			{
				NodesToRelease.push_back(Provider);
			}
			Impl->State->NodeProviders.clear();
		}
		for (auto* Node : NodesToRelease)
		{
			::UiaDisconnectProvider(static_cast<IRawElementProviderSimple*>(Node));
			Node->Release();
		}
		if (RootToRelease)
		{
			::UiaDisconnectProvider(static_cast<IRawElementProviderSimple*>(RootToRelease));
			RootToRelease->Release();
		}
		Impl.reset();
	}

	bool FWin32UiaBridge::IsAttached() const noexcept
	{
		return Impl && Impl->State && Impl->State->bValid;
	}

	IRawElementProviderFragmentRoot* FWin32UiaBridge::CopyRootProvider() const
	{
		if (!Impl || !Impl->RootProvider || !Impl->State) return nullptr;
		std::lock_guard<std::mutex> Lock(Impl->State->Mutex);
		if (!Impl->State->bValid) return nullptr;
		Impl->RootProvider->AddRef();
		return static_cast<IRawElementProviderFragmentRoot*>(Impl->RootProvider);
	}
} // namespace VeroScript::Gui

#else

namespace VeroScript::Gui
{
	struct FWin32UiaBridge::FImpl {};
	FWin32UiaBridge::FWin32UiaBridge() = default;
	FWin32UiaBridge::~FWin32UiaBridge() = default;
	bool FWin32UiaBridge::Attach(std::shared_ptr<FContext>, std::uintptr_t, std::string& Error)
	{
		Error = "gui.uia_unavailable";
		return false;
	}
	bool FWin32UiaBridge::RefreshSnapshot(std::string& Error)
	{
		Error = "gui.uia_unavailable";
		return false;
	}
	bool FWin32UiaBridge::HandleWmGetObject(std::uintptr_t, std::intptr_t, std::intptr_t&)
	{
		return false;
	}
	void FWin32UiaBridge::Detach() {}
	bool FWin32UiaBridge::IsAttached() const noexcept { return false; }
} // namespace VeroScript::Gui

#endif
