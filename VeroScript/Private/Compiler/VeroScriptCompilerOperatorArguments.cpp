// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAst.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptHostBindingCatalog.h"

#include <algorithm>
#include <limits>

namespace VeroScript
{
	bool VeroScriptCompiler::PreferOperatorReferenceOverload(
	    const std::vector<std::string>& Arguments, const std::vector<std::string>& Left,
	    const std::vector<std::string>& Right) const
	{
		if (Arguments.size() > Left.size() || Arguments.size() > Right.size()) return false;
		const auto PassingRank = [&](const std::string& Arg, const std::string& Param) -> int
		{
			if (!Runtime::IsReferenceTypeName(Param))
			{
				return 4; // ByValue
			}
			const bool bConstParam = Runtime::IsConstReferenceTypeName(Param);
			if (!bConstParam)
			{
				return 3; // DirectMutableRef
			}
			const bool bIsRvalue = Arg.rfind("rvalue ", 0) == 0;
			if (bIsRvalue)
			{
				return 1; // ConversionBorrowRef (temporary)
			}
			std::string ArgBase = Arg;
			if (ArgBase.rfind("const lvalue ", 0) == 0) ArgBase.erase(0, 13);
			else if (ArgBase.rfind("lvalue ", 0) == 0) ArgBase.erase(0, 7);
			else if (ArgBase.rfind("const ref ", 0) == 0) ArgBase.erase(0, 10);
			else if (ArgBase.rfind("ref ", 0) == 0) ArgBase.erase(0, 4);
			ArgBase.assign(Runtime::StripTrailingConstQualifier(
			    CanonicalTypeNameForCoercion(NormalizeTypeAlias(ArgBase))));
			std::string ParamBase(Runtime::StripTrailingConstQualifier(
			    CanonicalTypeNameForCoercion(NormalizeTypeAlias(std::string(Runtime::StripReferenceTypeName(Param))))));
			if (ArgBase == ParamBase)
			{
				return 2; // DirectConstWideningRef (exact-type direct borrow)
			}
			return 1; // ConversionBorrowRef (e.g. C -> const C const&, Derived -> const Base&)
		};

		// Strict per-position Pareto dominance on lexicographic (ConversionRank, PassingRank).
		// Candidate Left beats Right iff at every position Left >= Right and at >= 1 position Left > Right.
		bool bAnyBetter = false;
		for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
		{
			if (Arguments[Index].empty() || Left[Index] == Right[Index])
			{
				continue;
			}
			int LeftConv = 0;
			int RightConv = 0;
			if (!TryScoreArgParamTypes(Arguments[Index], Left[Index], LeftConv) ||
			    !TryScoreArgParamTypes(Arguments[Index], Right[Index], RightConv))
			{
				return false;
			}
			if (LeftConv < RightConv)
			{
				return false;
			}
			if (LeftConv > RightConv)
			{
				bAnyBetter = true;
				continue;
			}
			const int LeftPass = PassingRank(Arguments[Index], Left[Index]);
			const int RightPass = PassingRank(Arguments[Index], Right[Index]);
			if (LeftPass < RightPass)
			{
				return false;
			}
			if (LeftPass > RightPass)
			{
				bAnyBetter = true;
			}
		}
		return bAnyBetter;
	}

	std::string VeroScriptCompiler::EncodeOperatorArgType(const FExpr& RawArgument) const
	{
		const FExpr& Argument = UnwrapRefOperand(RawArgument);
		std::string Type;
		if (!TryResolveExprTypeName(Argument, Type)) return {};
		if (RawArgument.Kind == EExprKind::Ref)
		{
			return EncodeRefCallArgType(Argument, std::move(Type));
		}
		// Avoid re-entering TryResolveExprTypeName for Call/MethodCall (which would be O(2^N) on nested calls).
		const bool bAddressable = (Argument.Kind == EExprKind::Call || Argument.Kind == EExprKind::MethodCall)
		    ? Runtime::IsReferenceTypeName(Type)
		    : CanBindImplicitRefArgument(Argument, false);
		if (bAddressable)
		{
			return (IsConstAssignTarget(Argument) ? "const lvalue " : "lvalue ") + Type;
		}
		return "rvalue " + Type;
	}

	bool VeroScriptCompiler::CompileOperatorArgument(FEmitter& Emitter,
	    const FExpr& RawArgument, const std::string& ParamType, const FSourceLocation& Location,
	    const bool bNativeBaseView)
	{
		const FExpr& Argument = UnwrapRefOperand(RawArgument);
		const bool bReference = Runtime::IsReferenceTypeName(ParamType);
		const bool bConstReference = Runtime::IsConstReferenceTypeName(ParamType);
		const std::string ValueType(Runtime::StripReferenceTypeName(ParamType));
		if (RawArgument.Kind == EExprKind::Ref && !bReference)
		{
			ReportErrorId("diag.ref_argument_requires_ref_parameter", Location);
			return false;
		}
		if (bReference)
		{
			if (Argument.Kind == EExprKind::ArrayInit &&
			    static_cast<const FArrayInitExpr&>(Argument).TypeName.empty())
			{
				const FArrayInitExpr& List = static_cast<const FArrayInitExpr&>(Argument);
				if (RawArgument.Kind == EExprKind::Ref)
				{
					ReportError("ref argument expects addressable storage", Location);
					return false;
				}
				if (!List.bIsDesignated && List.Elements.size() == 1 && List.Elements[0])
				{
					const FExpr& Elem = *List.Elements[0];
					std::string ElemType;
					if (TryResolveExprTypeName(Elem, ElemType))
					{
						const std::string ArgCanonical(Runtime::StripTrailingConstQualifier(
						    CanonicalTypeNameForCoercion(std::string(Runtime::StripTrailingConstQualifier(ElemType)))));
						const std::string ParamCanonical(Runtime::StripTrailingConstQualifier(
						    CanonicalTypeNameForCoercion(std::string(Runtime::StripTrailingConstQualifier(ValueType)))));
						if (ArgCanonical == ParamCanonical && CanBindImplicitRefArgument(Elem, !bConstReference))
						{
							return CompileRefArgument(Emitter, Elem, Location, !bConstReference);
						}
					}
				}
				if (!bConstReference)
				{
					ReportError("mutable reference cannot bind to a temporary value", Location);
					return false;
				}
				// Const-ref temp borrow from braced-init-list: compile into temp local and bind ref.
				const std::string PreviousExpected = ExpressionExpectedType;
				const bool PreviousBraceDirect = bCurrentBraceInitIsDirect;
				ExpressionExpectedType = ValueType;
				bCurrentBraceInitIsDirect = false;
				const bool bCompiled = CompileExpression(Argument);
				ExpressionExpectedType = PreviousExpected;
				bCurrentBraceInitIsDirect = PreviousBraceDirect;
				if (!bCompiled)
				{
					return false;
				}
				const std::uint16_t Slot = AllocateAssignTemp();
				Emitter.EmitU16Operand(EOpcode::StoreLocal, Slot);
				Emitter.EmitU16Operand(EOpcode::MakeLocalRef, Slot);
				return true;
			}
			std::string ArgumentType;
			if (!TryResolveExprTypeName(Argument, ArgumentType))
			{
				if (!bHasError)
				{
					const std::string PreviousExpected = ExpressionExpectedType;
					ExpressionExpectedType.clear();
					(void)CompileExpression(Argument);
					ExpressionExpectedType = PreviousExpected;
				}
				if (!bHasError)
				{
					ReportError(
					    "cannot resolve type of reference argument",
					    Argument.Location.Line > 0 ? Argument.Location : Location);
				}
				return false;
			}
			const std::string ArgCanonical(Runtime::StripTrailingConstQualifier(
			    CanonicalTypeNameForCoercion(std::string(Runtime::StripTrailingConstQualifier(ArgumentType)))));
			const std::string ParamCanonical(Runtime::StripTrailingConstQualifier(
			    CanonicalTypeNameForCoercion(std::string(Runtime::StripTrailingConstQualifier(ValueType)))));
			if (RawArgument.Kind == EExprKind::Ref && !CanBindImplicitRefArgument(Argument, false))
			{
				ReportError("ref argument expects addressable storage", Location);
				return false;
			}
			const bool bSameObjectConst =
			    Runtime::HasLeadingConstQualifier(ArgCanonical) == Runtime::HasLeadingConstQualifier(ParamCanonical);
			const bool bExactDirect = ArgCanonical == ParamCanonical ||
			    (bConstReference && bSameObjectConst && IsSubtypeOf(ArgCanonical, ParamCanonical));
			const bool bNativeBaseDirect = bNativeBaseView && !bConstReference &&
			    RawArgument.Kind == EExprKind::Ref &&
			    CanBorrowNativeStructBase(ArgCanonical, ParamCanonical);
			if ((bExactDirect || bNativeBaseDirect) && CanBindImplicitRefArgument(Argument, !bConstReference))
			{
				return CompileRefArgument(Emitter, Argument, Location, !bConstReference);
			}
			const bool bAllowedConstObjectWidening = bConstReference &&
			    Runtime::HasLeadingConstQualifier(ParamCanonical) &&
			    Runtime::StripLeadingConstQualifier(ParamCanonical) == ArgCanonical;
			if (!bConstReference)
			{
				if (!CanBindImplicitRefArgument(Argument, false))
				{
					ReportError("mutable reference cannot bind to a temporary value", Location);
					return false;
				}
				if (IsConstAssignTarget(Argument))
				{
					ReportErrorId("diag.cannot_pass_const_value_to_mutable_ref_parameter", Location);
					return false;
				}
				ReportErrorId("diag.ref_argument_type_mismatch_expected_got", Location,
				    {DisplayTypeName(ValueType), DisplayTypeName(ArgumentType)});
				return false;
			}
			// Const-slot reference (`const T&`, `C const&`, `const C const&`):
			// - Explicit `&x` only permits same-type object-const widening (`C` -> `const C const&`) as TempBorrow.
			// - Unmarked `x` permits temporary values and allowed implicit conversions as TempBorrow.
			if (RawArgument.Kind == EExprKind::Ref && !bAllowedConstObjectWidening)
			{
				ReportErrorId("diag.ref_argument_type_mismatch_expected_got", Location,
				    {DisplayTypeName(ValueType), DisplayTypeName(ArgumentType)});
				return false;
			}
			// Fall through to unified TempBorrow path below (evaluate once, coerce to ValueType, StoreLocal + MakeLocalRef).
		}
		const std::string PreviousExpected = ExpressionExpectedType;
		ExpressionExpectedType = ValueType;
		const bool bCompiled = CompileExpression(Argument) && EmitValueCoercionForTarget(Emitter, ValueType, Argument, Location);
		ExpressionExpectedType = PreviousExpected;
		if (!bCompiled) return false;
		// Capture a by-value operand before evaluating the next operand, which
		// may mutate the original storage. References deliberately keep aliasing.
		if (!bReference && NeedsPassByValueCopy(ValueType) && !CanTransferCoercedValue(Argument, ValueType))
		{
			EmitValueCopy(Emitter, ValueType);
		}
		if (bReference)
		{
			// A converted const-reference argument owns its temporary, rather than
			// aliasing an incompatible slot or an existing by-value struct.
			if (NeedsPassByValueCopy(ValueType) && !CanTransferCoercedValue(Argument, ValueType))
			{
				EmitValueCopy(Emitter, ValueType);
			}
			const std::uint16_t Slot = AllocateAssignTemp();
			Emitter.EmitU16Operand(EOpcode::StoreLocal, Slot);
			Emitter.EmitU16Operand(EOpcode::MakeLocalRef, Slot);
		}
		return true;
	}

	bool VeroScriptCompiler::ResolveScriptOperator(const std::string& Name, const FExpr& Receiver,
	    const std::vector<const FExpr*>& Arguments, FResolvedScriptOperator& Out,
	    bool& OutAmbiguous) const
	{
		Out = {};
		OutAmbiguous = false;
		if (!TryResolveExprTypeName(Receiver, Out.OwnerType)) return false;
		const bool bOwnerObjectConst = Runtime::HasLeadingConstQualifier(Out.OwnerType);
		Out.OwnerType.assign(Runtime::StripAllConstQualifiers(Out.OwnerType));
		const bool bReceiverIsConst = IsObjectHandleType(Out.OwnerType, CurrentModulePath)
		    ? bOwnerObjectConst
		    : (bOwnerObjectConst || IsConstAssignTarget(Receiver));
		std::vector<std::string> Types;
		for (const FExpr* Arg : Arguments)
		{
			Types.push_back(EncodeOperatorArgType(*Arg));
		}
		std::unordered_map<std::string, std::string> Subst;
		std::string DeclModule;
		if (TypeSupportsOperatorOverload(Out.OwnerType) && ResolveMethodForCall(Out.OwnerType, Name, Types, Out.OwnerLinkage, Out.Method, Receiver.Location, false, false, &OutAmbiguous, bReceiverIsConst))
		{
			const std::string& DeclOwner = Out.OwnerLinkage.empty() ? Out.OwnerType : Out.OwnerLinkage;
			TryBuildGenericOwnerSubst(DeclOwner, Subst, Receiver.Location);
			DeclModule = ResolveOwnerModulePath(DeclOwner);
			Out.ParamTypes = CanonicalMethodParamTypeNames(*Out.Method, DeclModule, Subst);
			Out.ReturnType = Out.Method->ReturnType;
		}
		else
		{
			if (OutAmbiguous) return false;
			Types.insert(Types.begin(), EncodeOperatorArgType(Receiver));
			if (!ResolveFreeOperatorOverload(Name, Types, Out.Function, Out.GenericTypes,
			        &OutAmbiguous, false))
			{
				return false;
			}
			DeclModule = Out.Function->ModulePath;
			for (std::size_t Index = 0; Index < Out.GenericTypes.size(); ++Index)
			{
				Subst.emplace(TemplateParameterNames(*Out.Function)[Index], Out.GenericTypes[Index]);
			}
			Out.ParamTypes = SpecializedFreeFunctionParamTypes(*Out.Function, Out.GenericTypes);
			Out.ReturnType = Out.Function->ReturnType;
		}
		Out.ReturnType = Out.ReturnType.empty() ? "void" : QualifyTypeName(NormalizeTypeAlias(SubstituteTypeNameWith(Out.ReturnType, Subst), DeclModule), DeclModule);
		return true;
	}

	bool VeroScriptCompiler::CompileScriptOperator(FEmitter& Emitter, const std::string& Name,
	    const FExpr& Receiver, const std::vector<const FExpr*>& Arguments,
	    const FResolvedScriptOperator& Resolved, const FSourceLocation& Location)
	{
		const auto& Parameters = Resolved.Method ? Resolved.Method->Parameters : Resolved.Function->Parameters;
		if (Parameters.size() > std::numeric_limits<std::uint8_t>::max())
		{
			ReportError("operator call supports at most 255 parameters", Location);
			return false;
		}
		std::vector<const FExpr*> Operands = Arguments;
		std::unordered_map<std::string, std::string> Subst;
		const std::string& DeclOwner = Resolved.OwnerLinkage.empty() ? Resolved.OwnerType : Resolved.OwnerLinkage;
		const std::string DeclModule = Resolved.Method
		    ? ResolveOwnerModulePath(DeclOwner)
		    : Resolved.Function->ModulePath;
		if (Resolved.Method)
		{
			if (!ValidateMemberAccess(Location, Resolved.OwnerType, Name, true,
			        Arguments.size(), Resolved.Method))
			{
				return false;
			}
			if (!CompileBorrowedReceiver(Emitter, Receiver)) return false;
			TryBuildGenericOwnerSubst(DeclOwner, Subst, Location);
		}
		else
		{
			Operands.insert(Operands.begin(), &Receiver);
			for (std::size_t Index = 0; Index < Resolved.GenericTypes.size(); ++Index)
			{
				Subst.emplace(TemplateParameterNames(*Resolved.Function)[Index], Resolved.GenericTypes[Index]);
			}
		}
		const std::size_t FixedCount = FixedParamCount(Parameters);
		for (std::size_t Index = 0; Index < (std::min)(FixedCount, Operands.size()); ++Index)
		{
			if (!CompileOperatorArgument(Emitter, *Operands[Index], Resolved.ParamTypes[Index], Location)) return false;
		}
		if (IsVariadicParamList(Parameters) && Operands.size() > FixedCount)
		{
			if (!EmitVariadicRestArgument(Emitter, Parameters, FExprArgumentView(&Operands),
			        FixedCount, DeclModule, Subst, Location))
			{
				return false;
			}
		}
		else if (!EmitTrailingDefaultArguments(Emitter, Parameters, Operands.size(), DeclModule, Subst, Location))
		{
			return false;
		}
		const auto Count = static_cast<std::uint8_t>(Parameters.size());
		return Resolved.Method
		    ? EmitMemberOperatorCall(Emitter, Resolved.OwnerType, Name, *Resolved.Method,
		          Resolved.OwnerLinkage, Count, Location, true)
		    : EmitFreeOperatorCall(Emitter, *Resolved.Function, Count, Location,
		          Resolved.GenericTypes.empty() ? nullptr : &Resolved.GenericTypes, true);
	}

	bool VeroScriptCompiler::TryCompileOverloadedAssignment(FEmitter& Emitter,
	    const FAssignExpr& Assign, const FSourceLocation& Location)
	{
		if (!Assign.Target || !Assign.Value) return false;
		std::string Type;
		if (!TryResolveExprTypeName(*Assign.Target, Type) || !TypeSupportsOperatorOverload(Type)) return false;
		if (!Assign.bIsCompound && Assign.Target->Kind == EExprKind::IndexAccess)
		{
			std::string Container;
			if (TryResolveExprTypeName(*static_cast<const FIndexAccessExpr&>(*Assign.Target).Object, Container) && (Runtime::IsMapTypeName(Container) || Runtime::IsOrderedMapTypeName(Container)))
			{
				// SetIndex inserts or assigns at run time. Keep the ordinary lexical
				// copy/access checks without reading a potentially missing entry.
				CopyRequirements.push_back({Type, CurrentFunction ? CurrentFunction->Name : CurrentOwnerTypeLinkage.empty() ? ""
				                                                                                                            : CurrentOwnerTypeLinkage + "::@initializer",
				    Location, false, CurrentAccessFunctionLinkage});
				const FMethodDecl* Assignment = nullptr;
				std::string AssignmentOwner;
				bool Ambiguous = false;
				// The stored value is coerced to Type before SetIndex. Its checked
				// assignment service receives a const Type lvalue, just like this query.
				if (ResolveMethodForCall(Type, "operator=", {"const lvalue " + Type}, AssignmentOwner,
				        Assignment, Location, false, false, &Ambiguous, false))
				{
					if (Assignment->bDeleted)
					{
						ReportErrorId("diag.use_of_deleted_declaration", Location, {"operator="});
					}
					else
					{
						ValidateMemberAccess(Location, Type, "operator=", true, 1, Assignment);
					}
				}
				else if (Ambiguous && !bHasError)
				{
					ReportErrorId("diag.ambiguous_overload_for_method", Location, {"operator="});
				}
				return false;
			}
		}
		const char* Name = Assign.bFromPrefixIncDec || Assign.bFromPostfixIncDec
		    ? (Assign.CompoundOp == EBinaryOp::Add ? "operator++" : "operator--")
		    : (Assign.bIsCompound ? CompoundOperatorMethodName(Assign.CompoundOp) : "operator=");
		if (!Name) return false;
		FIntegerLiteralExpr PostfixTag(0);
		std::vector<const FExpr*> Args;
		if (Assign.bFromPostfixIncDec)
		{
			Args.push_back(&PostfixTag);
		}
		else if (!Assign.bFromPrefixIncDec)
		{
			Args.push_back(Assign.Value.get());
		}
		FResolvedScriptOperator Resolved;
		bool bAmbiguous = false;
		if (ResolveScriptOperator(Name, *Assign.Target, Args, Resolved, bAmbiguous))
		{
			return CompileScriptOperator(Emitter, Name, *Assign.Target, Args, Resolved, Location);
		}
		if (bAmbiguous)
		{
			ReportErrorId("diag.ambiguous_overload_for_method", Location, {Name});
		}
		if (bHasError) return false;
		if (!Assign.bIsCompound && !Assign.bFromPrefixIncDec && !Assign.bFromPostfixIncDec && IsStructType(Type) && !(ActiveBindings && ActiveBindings->FindType(Type)))
		{
			std::string SourceType;
			if (TryResolveExprTypeName(*Assign.Value, SourceType) && CanonicalTypeNameForCoercion(Type) == CanonicalTypeNameForCoercion(SourceType))
			{
				return CompileMemberwiseAssignment(Emitter, *Assign.Target, *Assign.Value, Type, Location);
			}
		}
		if (Assign.bIsCompound && !Assign.bFromPrefixIncDec && !Assign.bFromPostfixIncDec && !IsConstAssignTarget(*Assign.Target))
		{
			// Preserve the language's a += b -> a = a + b extension, with the
			// same reference binding as a direct binary expression. Bind the
			// target once so indexing and receiver side effects are not repeated.
			const char* BinaryName = BinaryOperatorMethodName(Assign.CompoundOp);
			if (BinaryName && ResolveScriptOperator(BinaryName, *Assign.Target, Args, Resolved, bAmbiguous))
			{
				const std::string ResultType(Runtime::StripReferenceTypeName(Resolved.ReturnType));
				if (ResultType == "void" || !CanAssignBetweenTypes(Type, ResultType, false))
				{
					ReportError("binary operator result cannot be assigned to compound target", Location);
					return false;
				}
				if (!CompileRefArgument(Emitter, *Assign.Target, Location, true)) return false;
				const auto Slot = AllocateAssignTemp();
				Emitter.EmitU16Operand(EOpcode::BindLocal, Slot);
				Emitter.EmitU16Operand(!Resolved.Method && Runtime::IsReferenceTypeName(Resolved.ParamTypes.front())
				        ? EOpcode::MakeLocalRef
				        : EOpcode::LoadLocal,
				    Slot);
				if (!Resolved.Method && !Runtime::IsReferenceTypeName(Resolved.ParamTypes.front()) && !EmitValueCoercionBetweenTypes(Emitter, Resolved.ParamTypes.front(), Type, Location))
				{
					return false;
				}
				if (!Resolved.Method && NeedsPassByValueCopy(Resolved.ParamTypes.front()))
				{
					EmitValueCopy(Emitter, Resolved.ParamTypes.front());
				}
				if (!CompileOperatorArgument(Emitter, *Assign.Value, Resolved.ParamTypes.back(), Location)) return false;
				const bool bEmitted = Resolved.Method
				    ? EmitMemberOperatorCall(Emitter, Type, BinaryName, *Resolved.Method, Resolved.OwnerLinkage, 1, Location, true)
				    : EmitFreeOperatorCall(Emitter, *Resolved.Function, 2, Location,
				          Resolved.GenericTypes.empty() ? nullptr : &Resolved.GenericTypes, true);
				if (!bEmitted) return false;
				if (Runtime::IsReferenceTypeName(Resolved.ReturnType))
				{
					Emitter.Emit(EOpcode::DerefRef);
				}
				if (!EmitValueCoercionBetweenTypes(Emitter, Type, ResultType, Location, false)) return false;
				if (NeedsPassByValueCopy(Type))
				{
					EmitValueCopy(Emitter, Type);
				}
				Emitter.EmitU16Operand(EOpcode::StoreLocal, Slot);
				Emitter.EmitU16Operand(EOpcode::LoadLocal, Slot);
				return true;
			}
			if (bAmbiguous)
			{
				ReportErrorId("diag.ambiguous_overload_for_method", Location, {BinaryName});
			}
		}
		// Keep the established struct postfix / compound-binary fallback when no
		// corresponding declaration exists. An explicit overload always wins.
		return false;
	}

	bool VeroScriptCompiler::TryResolveOverloadedAssignmentType(const FAssignExpr& Assign,
	    std::string& OutTypeName) const
	{
		if (!Assign.Target || !Assign.Value) return false;
		if (IsFirstInitAssignment(Assign)) return false;
		std::string Type;
		if (!TryResolveExprTypeName(*Assign.Target, Type) || !TypeSupportsOperatorOverload(Type)) return false;
		if (!Assign.bIsCompound && Assign.Target->Kind == EExprKind::IndexAccess)
		{
			std::string Container;
			if (TryResolveExprTypeName(*static_cast<const FIndexAccessExpr&>(*Assign.Target).Object, Container) && (Runtime::IsMapTypeName(Container) || Runtime::IsOrderedMapTypeName(Container)))
			{
				return false;
			}
		}
		const char* Name = Assign.bFromPrefixIncDec || Assign.bFromPostfixIncDec
		    ? (Assign.CompoundOp == EBinaryOp::Add ? "operator++" : "operator--")
		    : (Assign.bIsCompound ? CompoundOperatorMethodName(Assign.CompoundOp) : "operator=");
		if (!Name) return false;
		FIntegerLiteralExpr PostfixTag(0);
		std::vector<const FExpr*> Args;
		if (Assign.bFromPostfixIncDec)
		{
			Args.push_back(&PostfixTag);
		}
		else if (!Assign.bFromPrefixIncDec)
		{
			Args.push_back(Assign.Value.get());
		}
		FResolvedScriptOperator Resolved;
		bool bAmbiguous = false;
		if (!ResolveScriptOperator(Name, *Assign.Target, Args, Resolved, bAmbiguous))
		{
			std::string Source;
			if (!Assign.bIsCompound && !bAmbiguous && IsStructType(Type) && !(ActiveBindings && ActiveBindings->FindType(Type)) && TryResolveExprTypeName(*Assign.Value, Source) && CanonicalTypeNameForCoercion(Type) == CanonicalTypeNameForCoercion(Source))
			{
				OutTypeName = "ref " + Type;
				return true;
			}
			return false;
		}
		OutTypeName = Resolved.ReturnType;
		return true;
	}
}
