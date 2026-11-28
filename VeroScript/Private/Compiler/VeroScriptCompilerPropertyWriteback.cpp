// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptRuntime.h"

namespace VeroScript
{
	namespace
	{
		std::unique_ptr<FExpr>* AccessObject(FExpr& Node)
		{
			if (Node.Kind == EExprKind::IndexAccess) return &static_cast<FIndexAccessExpr&>(Node).Object;
			if (Node.Kind == EExprKind::MemberAccess) return &static_cast<FMemberAccessExpr&>(Node).Object;
			return nullptr;
		}

		const FExpr* AccessObject(const FExpr& Node)
		{
			if (Node.Kind == EExprKind::IndexAccess) return static_cast<const FIndexAccessExpr&>(Node).Object.get();
			if (Node.Kind == EExprKind::MemberAccess) return static_cast<const FMemberAccessExpr&>(Node).Object.get();
			return nullptr;
		}
	}

	bool VeroScriptCompiler::CompilePropertyReceiver(FEmitter& Emitter, const FExpr& Receiver,
	    const FNativeFunction* Setter)
	{
		// A script-derived object passes an attached host view. Writing that view
		// back into the script slot would replace the enclosing script value.
		std::string Type;
		if (Setter && NativeParamFlagIsMutableRef(NativeParamFlagAt(*Setter, 0)) &&
		    TryResolveExprTypeName(Receiver, Type) &&
		    CanonicalTypeNameForCoercion(Type) == ResolveNativeParamTypeName(*Setter, 0) &&
		    CanBindImplicitRefArgument(Receiver, true))
		{
			return CompileRefArgument(Emitter, Receiver, Receiver.Location, true);
		}
		return CompileBorrowedReceiver(Emitter, Receiver);
	}

	std::optional<bool> VeroScriptCompiler::CompileComputedPropertyMutation(
	    FEmitter& Emitter, const FExpr& Expression, const bool bMethodCall)
	{
		if (!bHasNativePropertyGetters) return std::nullopt;
		const auto& Access = bMethodCall
		    ? *static_cast<const FMethodCallExpr&>(Expression).Object
		    : *static_cast<const FAssignExpr&>(Expression).Target;
		const auto* First = bMethodCall ? &Access : AccessObject(Access);
		struct FProperty
		{
			const FExpr* Node = nullptr;
			const FExpr* Receiver = nullptr;
			std::string Name;
			std::string Owner;
			std::size_t Depth = 0;
			std::uint16_t Getter = 0;
			const FNativeFunction* Read = nullptr;
		} Property;
		auto* Unchecked = First;
		std::size_t Depth = bMethodCall ? 0 : 1;
		for (auto* Node = First; Node; Node = AccessObject(*Node), ++Depth)
		{
			std::string Name;
			std::string Owner;
			const FExpr* Receiver = nullptr;
			if (Node->Kind == EExprKind::Identifier)
			{
				Owner = CurrentMethodHostBaseTypeName();
				if (Owner.empty())
				{
					break;
				}
				Name = static_cast<const FIdentifierExpr&>(*Node).Name;
				std::uint16_t Slot = 0;
				if (ResolveLocal(Name, Slot) || !ResolveLocalStaticLinkageName(Name).empty() ||
				    ResolveThisField(Name, Slot) || !ResolveGlobalLinkageName(Name, CurrentModulePath).empty() ||
				    !ResolveEnumConstantLinkageName(Name, CurrentModulePath).empty() ||
				    FindUniqueFreeFunction(Name, CurrentModulePath) || IsForbiddenRuntimeCapture(Name))
				{
					break;
				}
			}
			else if (Node->Kind == EExprKind::MemberAccess)
			{
				const auto& Member = static_cast<const FMemberAccessExpr&>(*Node);
				Name = Member.Member;
				Receiver = Member.Object.get();
				if (!Receiver)
				{
					break;
				}
				if (IsSuperReceiver(*Receiver))
				{
					Receiver = nullptr;
					Owner = CurrentMethodHostBaseTypeName();
				}
				else if (TryResolveExprTypeName(*Receiver, Owner))
				{
					Owner = ResolveHostDispatchTypeName(Owner);
				}
			}

			std::uint16_t Getter = 0;
			const auto* Read = Owner.empty() ? nullptr : FindNative(MakeHostPropertyGetterNativeName(Owner, Name), Getter);
			if (!Read)
			{
				continue;
			}
			if (Receiver)
			{
				std::string Global, FieldType, AccessOwner;
				bool bConst = false, bTypeReceiver = false;
				if (TryResolveStaticField(*Receiver, Name, Global, FieldType, bConst, AccessOwner, bTypeReceiver))
				{
					// The ordinary member lookup resolves this static field before
					// considering a host property on the receiver's base.
					break;
				}
			}
			bool bCrossesReference = false;
			for (const auto* Part = Unchecked; Part; Part = AccessObject(*Part))
			{
				std::string Type;
				if (TryResolveExprRawTypeName(*Part, Type) &&
				    (Runtime::IsReferenceTypeName(Type) || IsInterfaceTypeName(Type) ||
				        (IsClassOrStructType(Type) && !IsStructType(Type))))
				{
					// Reference subobjects are mutated in place without a setter.
					bCrossesReference = true;
					break;
				}
				if (Part == Node)
				{
					break;
				}
			}
			if (bCrossesReference)
			{
				break;
			}
			Property = {Node, Receiver, std::move(Name), std::move(Owner), Depth, Getter, Read};
			Unchecked = AccessObject(*Node);
		}
		if (!Property.Node) return std::nullopt;

		// Lower the outermost value property first. Any inner property will then
		// write back into its temporary before that value's setter is called.
		std::uint16_t Setter = 0;
		const auto* Write = FindNative(MakeHostPropertySetterNativeName(Property.Owner, Property.Name), Setter);
		if (!Write || IsConstAssignTarget(*Property.Node))
		{
			ReportErrorId("diag.cannot_assign_host_property", Property.Node->Location,
			    {Property.Name, DisplayTypeName(Property.Owner)});
			return false;
		}
		if (bCurrentExpressionPreservesReference)
		{
			ReportError("a computed property mutation cannot return a reference to its temporary", Property.Node->Location);
			return false;
		}
		const bool bMutableReceiver = NativeParamFlagIsMutableRef(NativeParamFlagAt(*Write, 0));
		if (Property.Receiver)
		{
			if (!CompilePropertyReceiver(Emitter, *Property.Receiver, Write)) return false;
		}
		else
		{
			Emitter.Emit(EOpcode::LoadThis);
		}
		const auto ReceiverSlot = AllocateAssignTemp();
		Emitter.EmitU16Operand(EOpcode::BindLocal, ReceiverSlot);
		Emitter.EmitU16Operand(EOpcode::LoadLocal, ReceiverSlot);
		Emitter.EmitCallNative(Property.Getter, 1);

		const auto Temporary = "$property" + std::to_string(NextAssignTempId++);
		const auto ValueSlot = AllocateLocal(Temporary);
		const auto Type = ResolveNativeReturnTypeName(*Property.Read);
		Scopes.back().LocalTypes.emplace(Temporary, Type);
		if (NeedsPassByValueCopy(Type))
		{
			EmitValueCopy(Emitter, Type);
		}
		Emitter.EmitU16Operand(EOpcode::StoreLocal, ValueSlot);

		auto Lowered = CloneExpression(Expression);
		auto* Replacement = bMethodCall ? &static_cast<FMethodCallExpr&>(*Lowered).Object
		                                : &static_cast<FAssignExpr&>(*Lowered).Target;
		for (std::size_t Step = 0; Step < Property.Depth; ++Step)
		{
			Replacement = AccessObject(**Replacement);
		}
		auto Local = std::make_unique<FIdentifierExpr>(Temporary);
		Local->Location = Property.Node->Location;
		*Replacement = std::move(Local);
		if (!CompileExpression(*Lowered)) return false;

		const auto ResultSlot = AllocateAssignTemp();
		Emitter.EmitU16Operand(EOpcode::StoreLocal, ResultSlot);
		Emitter.EmitU16Operand(bMutableReceiver ? EOpcode::MakeLocalRef : EOpcode::LoadLocal, ReceiverSlot);
		Emitter.EmitU16Operand(EOpcode::LoadLocal, ValueSlot);
		Emitter.EmitCallNative(Setter, 2);
		Emitter.EmitU16Operand(EOpcode::LoadLocal, ResultSlot);
		return true;
	}
}
