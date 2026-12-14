// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAst.h"
#include "VeroScriptBuiltins.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	namespace
	{
		enum class EDecomposableKind
		{
			None,
			BuiltinPair,
			NativeArray,
			AggregateStruct
		};

		struct FDecomposableElement
		{
			std::string FieldName; // non-empty for BuiltinPair / AggregateStruct
			std::string TypeName;  // normalized qualified value type
			bool bSlotConst = false;
		};
	}

	bool VeroScriptCompiler::CompileAutoVarDeclGroup(const FVarDeclGroupStmt& Group)
	{
		if (Group.Declarations.empty())
		{
			ReportError("invalid variable declaration group", Group.Location);
			return false;
		}

		std::string FirstCanonicalType;
		std::string FirstDisplayType;
		bool bFirstSlotConst = false;

		for (std::size_t Index = 0; Index < Group.Declarations.size(); ++Index)
		{
			const std::unique_ptr<FVarDeclStmt>& Declaration = Group.Declarations[Index];
			if (!Declaration)
			{
				ReportError("invalid variable declaration group", Group.Location);
				return false;
			}
			if (Declaration->bIsRef)
			{
				ReportError("auto declaration group cannot declare reference variables", Declaration->Location);
				return false;
			}
			if (!Declaration->Initializer)
			{
				ReportErrorId("diag.auto_variable_requires_an_initializer", Declaration->Location);
				return false;
			}
			if (!CompileStatement(*Declaration))
			{
				return false;
			}

			std::string DeducedType;
			bool bDeducedSlotConst = false;
			if (!Scopes.empty())
			{
				const auto TypeIt = Scopes.back().LocalTypes.find(Declaration->Name);
				if (TypeIt != Scopes.back().LocalTypes.end())
				{
					DeducedType = TypeIt->second;
				}
				bDeducedSlotConst = Scopes.back().LocalConsts.count(Declaration->Name) > 0;
			}
			else if (Module)
			{
				const std::string GlobalLinkage = Declaration->ModulePath.empty()
				    ? Declaration->Name
				    : GetSymbolLinkageName(Declaration->ModulePath, Declaration->bExported, Declaration->Name);
				const auto SlotIt = Module->GlobalSlots.find(GlobalLinkage);
				if (SlotIt != Module->GlobalSlots.end() && SlotIt->second < Module->GlobalMetadata.size())
				{
					DeducedType = Module->GlobalMetadata[SlotIt->second].DeclaredTypeName;
					bDeducedSlotConst = Module->GlobalMetadata[SlotIt->second].bConst;
				}
			}

			const std::string Canonical =
			    CanonicalTypeNameForCoercion(NormalizeTypeAlias(DeducedType));
			if (Index == 0)
			{
				FirstCanonicalType = Canonical;
				FirstDisplayType = DeducedType;
				bFirstSlotConst = bDeducedSlotConst;
			}
			else if (Canonical != FirstCanonicalType || bDeducedSlotConst != bFirstSlotConst)
			{
				ReportError(
				    "inconsistent deduction for 'auto' in declaration group: expected '" +
				        DisplayTypeName(FirstDisplayType) + "', got '" + DisplayTypeName(DeducedType) + "'",
				    Declaration->Location);
				return false;
			}
		}

		return true;
	}

	bool VeroScriptCompiler::EnterConditionInitScope(
	    const FStmt& InitStmt,
	    const bool bConstexprIf,
	    bool& bOutScopeActive)
	{
		bOutScopeActive = false;
		if (bConstexprIf)
		{
			if (InitStmt.Kind != EStmtKind::VarDecl ||
			    !static_cast<const FVarDeclStmt&>(InitStmt).bConstexpr)
			{
				ReportError(
				    "'if constexpr' init-statement must be a single 'constexpr' variable declaration",
				    InitStmt.Location);
				return false;
			}
		}
		else
		{
			if (InitStmt.Kind != EStmtKind::VarDecl &&
			    InitStmt.Kind != EStmtKind::VarDeclGroup &&
			    InitStmt.Kind != EStmtKind::StructuredBinding &&
			    InitStmt.Kind != EStmtKind::Expr)
			{
				ReportError(
				    "condition init-statement must be a variable declaration or expression statement",
				    InitStmt.Location);
				return false;
			}
		}

		BeginScope();
		bOutScopeActive = true;
		if (!CompileStatement(InitStmt))
		{
			return false;
		}
		return true;
	}

	bool VeroScriptCompiler::CompileStructuredBindingStatement(
	    const FStructuredBindingStmt& Stmt,
	    FEmitter& Emitter)
	{
		if (CurrentFunction == nullptr || Scopes.empty())
		{
			ReportError("structured bindings are only supported in local scope", Stmt.Location);
			return false;
		}
		if (Stmt.Names.empty())
		{
			ReportError("structured binding requires at least one binding name", Stmt.Location);
			return false;
		}
		if (!Stmt.Initializer)
		{
			ReportError("structured binding requires an initializer", Stmt.Location);
			return false;
		}

		if (Stmt.Initializer->Kind == EExprKind::NullptrLiteral)
		{
			ReportErrorId("diag.cannot_infer_type_for_auto_variable", Stmt.Initializer->Location);
			return false;
		}

		std::string SourceRawType;
		if (!TryResolveExprRawTypeName(*Stmt.Initializer, SourceRawType))
		{
			ReportError("could not deduce type for structured binding initializer", Stmt.Initializer->Location);
			return false;
		}
		const std::string CanonicalRaw = CanonicalTypeNameForCoercion(SourceRawType);
		const std::string SourceValueType(Runtime::StripReferenceTypeName(CanonicalRaw));
		if (SourceValueType.empty() || SourceValueType == "void" || SourceValueType == "nullptr" ||
		    SourceValueType == "auto" || SourceValueType == "const auto")
		{
			ReportErrorId("diag.cannot_infer_type_for_auto_variable", Stmt.Initializer->Location);
			return false;
		}

		const std::string BareSourceType(Runtime::StripAllConstQualifiers(SourceValueType));
		const bool bBindingEntityConst =
		    Stmt.bIsConst || Stmt.Placeholder.bLeadingConst || Stmt.Placeholder.bTrailingConst;
		const bool bReferenceReturningExpr = Runtime::IsReferenceTypeName(CanonicalRaw);
		const bool bSourceAddressable =
		    Stmt.Initializer->Kind == EExprKind::Identifier ||
		    Stmt.Initializer->Kind == EExprKind::MemberAccess ||
		    Stmt.Initializer->Kind == EExprKind::IndexAccess ||
		    bReferenceReturningExpr;

		if (Stmt.bIsRef && !bBindingEntityConst)
		{
			if (!bSourceAddressable)
			{
				ReportError("mutable structured binding reference cannot bind to a temporary value", Stmt.Location);
				return false;
			}
			if (IsConstAssignTarget(*Stmt.Initializer) || Runtime::IsConstReferenceTypeName(CanonicalRaw))
			{
				ReportError("cannot bind mutable structured binding reference to a const value", Stmt.Location);
				return false;
			}
		}

		const auto ResolveDecomposable = [&](const std::string& TypeName,
		                                     EDecomposableKind& OutKind,
		                                     std::vector<FDecomposableElement>& OutElements) -> bool
		{
			OutKind = EDecomposableKind::None;
			OutElements.clear();

			const std::string Bare(Runtime::StripAllConstQualifiers(NormalizeTypeAlias(TypeName)));

			if (Runtime::IsDynamicArrayTypeName(Bare))
			{
				ReportError(
				    "structured binding cannot decompose dynamic array '" + DisplayTypeName(Bare) + "'",
				    Stmt.Location);
				return false;
			}

			if (IsObjectHandleType(Bare, CurrentModulePath))
			{
				ReportError(
				    "structured binding cannot decompose class handle type '" + DisplayTypeName(Bare) + "'",
				    Stmt.Location);
				return false;
			}

			// 1. Fixed-size native array T[N]
			if (Runtime::IsNativeArrayTypeName(Bare))
			{
				std::string ElemType;
				std::uint32_t Length = 0;
				if (!Runtime::ParseNativeArrayType(Bare, ElemType, Length))
				{
					ReportError("invalid fixed-size array type in structured binding", Stmt.Location);
					return false;
				}
				const std::string QualifiedElem = NormalizeTypeAlias(QualifyTypeName(ElemType, CurrentModulePath));
				const auto ElemNorm = NormalizeTypeQualifiers(QualifiedElem, false, CurrentModulePath);
				OutKind = EDecomposableKind::NativeArray;
				OutElements.reserve(Length);
				for (std::uint32_t I = 0; I < Length; ++I)
				{
					OutElements.push_back({"", ElemNorm.ValueType(), ElemNorm.bSlotConst});
				}
				return true;
			}

			// 2. Soft builtin pair<K, V> (unless shadowed by a user 2-arg pair template)
			std::string PairFirst;
			std::string PairSecond;
			bool bSoftPair = Runtime::ParsePairType(Bare, PairFirst, PairSecond);
			bool bExplicitStdPair = false;
			if (!bSoftPair)
			{
				const std::string PairBase = GenericTemplateBaseLinkage(Bare);
				const std::vector<std::string> PairTypes = DecodeGenericConcreteTypes(Bare);
				if (!PairBase.empty() && PairTypes.size() == 2u &&
				    (GetTypeSimpleName(PairBase) == "pair" || PairBase == "std.pair"))
				{
					PairFirst = PairTypes[0];
					PairSecond = PairTypes[1];
					bSoftPair = true;
					bExplicitStdPair = (PairBase == "std.pair");
				}
			}
			if (bSoftPair && ActiveProgram)
			{
				const auto HasUserPairTemplate = [](const auto& Declarations) -> bool
				{
					return std::any_of(
					    Declarations.begin(), Declarations.end(), [](const auto& Decl)
					{
						return Decl.Name == "pair" && TemplateParameterNames(Decl).size() == 2u;
					});
				};
				if (bExplicitStdPair ||
				    (!HasUserPairTemplate(ActiveProgram->Structs) && !HasUserPairTemplate(ActiveProgram->Classes)))
				{
					std::string ResolvedLinkage;
					if (!EnsureStructTypeResolved(Bare, ResolvedLinkage, nullptr, Stmt.Location))
					{
						return false;
					}
					const std::string FirstQ = NormalizeTypeAlias(QualifyTypeName(PairFirst, CurrentModulePath));
					const std::string SecondQ = NormalizeTypeAlias(QualifyTypeName(PairSecond, CurrentModulePath));
					const auto FirstNorm = NormalizeTypeQualifiers(FirstQ, false, CurrentModulePath);
					const auto SecondNorm = NormalizeTypeQualifiers(SecondQ, false, CurrentModulePath);
					OutKind = EDecomposableKind::BuiltinPair;
					OutElements.push_back({"first", FirstNorm.ValueType(), FirstNorm.bSlotConst});
					OutElements.push_back({"second", SecondNorm.ValueType(), SecondNorm.bSlotConst});
					return true;
				}
			}

			// 3. Restricted script struct aggregate (Section 3.2(4))
			std::string ResolvedStructLinkage;
			if (EnsureStructTypeResolved(Bare, ResolvedStructLinkage, nullptr, Stmt.Location))
			{
				FAggregateStructInfo AggInfo;
				if (TryGetAggregateStructInfo(
				        ResolvedStructLinkage.empty() ? Bare : ResolvedStructLinkage,
				        AggInfo,
				        false,
				        Stmt.Location))
				{
					OutKind = EDecomposableKind::AggregateStruct;
					OutElements.reserve(AggInfo.Fields.size());
					for (const FFieldDecl* Field : AggInfo.Fields)
					{
						const std::string SubstFieldType = AggInfo.OwnerSubst.empty()
						    ? Field->TypeName
						    : SubstituteTypeNameWith(Field->TypeName, AggInfo.OwnerSubst);
						const std::string QualifiedField =
						    NormalizeTypeAlias(QualifyTypeName(SubstFieldType, AggInfo.DeclModulePath));
						const auto FieldNorm =
						    NormalizeTypeQualifiers(QualifiedField, Field->bIsConst, AggInfo.DeclModulePath);
						OutElements.push_back({Field->Name, FieldNorm.ValueType(), FieldNorm.bSlotConst});
					}
					return true;
				}
			}

			ReportError(
			    "type '" + DisplayTypeName(Bare) + "' is not eligible for structured binding",
			    Stmt.Location);
			return false;
		};

		EDecomposableKind DecompKind = EDecomposableKind::None;
		std::vector<FDecomposableElement> Elements;
		if (!ResolveDecomposable(BareSourceType, DecompKind, Elements))
		{
			return false;
		}

		if (Stmt.Names.size() != Elements.size())
		{
			ReportError(
			    "structured binding expects " + std::to_string(Elements.size()) +
			        " binding names for '" + DisplayTypeName(BareSourceType) +
			        "', got " + std::to_string(Stmt.Names.size()),
			    Stmt.Location);
			return false;
		}

		// Validate binding names for duplicates in the binding list or current scope.
		std::unordered_set<std::string> SeenNames;
		for (const FStructuredBindingName& Entry : Stmt.Names)
		{
			if (!SeenNames.insert(Entry.Name).second)
			{
				ReportError("duplicate structured binding name: " + Entry.Name, Entry.Location);
				return false;
			}
			if (Scopes.back().Locals.count(Entry.Name) > 0 ||
			    Scopes.back().StaticLocals.count(Entry.Name) > 0 ||
			    Scopes.back().EnumConstants.count(Entry.Name) > 0)
			{
				ReportError("duplicate local variable in scope: " + Entry.Name, Entry.Location);
				return false;
			}
		}

		// Determine whether a reference structured binding aliases non-stack-owned storage
		// (only then may a reference-returning function return a reference to a binding name).
		const auto HasStableNonStackRoot = [this](const FExpr& Candidate, const auto& Self) -> bool
		{
			std::string RawType;
			if (TryResolveExprRawTypeName(Candidate, RawType) && Runtime::IsReferenceTypeName(RawType))
			{
				return true;
			}
			switch (Candidate.Kind)
			{
			case EExprKind::This:
				return true;
			case EExprKind::Identifier:
				{
					const std::string& Name = static_cast<const FIdentifierExpr&>(Candidate).Name;
					std::uint16_t Slot = 0;
					if (!ResolveLocal(Name, Slot))
					{
						return true; // global or this-field
					}
					for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It)
					{
						if (It->Locals.find(Name) != It->Locals.end())
						{
							const auto LocalSlot = It->Locals.at(Name);
							return It->LocalRefs.find(Name) != It->LocalRefs.end() ||
							    (CurrentFunction && LocalSlot >= CurrentFunction->ParamCount &&
							        LocalSlot - CurrentFunction->ParamCount < CurrentFunction->Captures.size());
						}
					}
					return false;
				}
			case EExprKind::MemberAccess:
				{
					const auto& Member = static_cast<const FMemberAccessExpr&>(Candidate);
					if (!Member.Object) return false;
					std::string OwnerType;
					if (TryResolveExprTypeName(*Member.Object, OwnerType) && IsObjectHandleType(OwnerType, CurrentModulePath))
					{
						return true;
					}
					return Self(*Member.Object, Self);
				}
			case EExprKind::IndexAccess:
				{
					const auto& Index = static_cast<const FIndexAccessExpr&>(Candidate);
					if (!Index.Object) return false;
					std::string ContainerType;
					if (TryResolveExprTypeName(*Index.Object, ContainerType) &&
					    (Runtime::IsDynamicArrayTypeName(ContainerType) ||
					     Runtime::IsDequeTypeName(ContainerType) ||
					     Runtime::IsMapTypeName(ContainerType) ||
					     Runtime::IsOrderedMapTypeName(ContainerType)))
					{
						return true;
					}
					return Self(*Index.Object, Self);
				}
			default:
				return false;
			}
		};

		const bool bCanEscapeAsRef =
		    Stmt.bIsRef && bSourceAddressable && HasStableNonStackRoot(*Stmt.Initializer, HasStableNonStackRoot);

		// Emit hidden owning/borrowing storage, evaluating the initializer exactly once.
		const std::uint16_t HiddenSlot = AllocateLocal("$sb_" + std::to_string(NextAssignTempId++));
		if (Stmt.bIsRef && bSourceAddressable)
		{
			if (!CompileRefArgument(Emitter, *Stmt.Initializer, Stmt.Location, !bBindingEntityConst))
			{
				return false;
			}
			Emitter.EmitU16Operand(EOpcode::BindLocal, HiddenSlot);
		}
		else
		{
			if (!CompileExpression(*Stmt.Initializer))
			{
				return false;
			}
			if (NeedsPassByValueCopy(BareSourceType) && !CanTransferCoercedValue(*Stmt.Initializer, BareSourceType))
			{
				EmitValueCopy(Emitter, BareSourceType);
			}
			Emitter.EmitU16Operand(EOpcode::StoreLocal, HiddenSlot);
		}

		// Bind each structured binding identifier to its subobject of HiddenSlot.
		for (std::size_t I = 0; I < Stmt.Names.size(); ++I)
		{
			const FStructuredBindingName& Entry = Stmt.Names[I];
			const FDecomposableElement& Elem = Elements[I];
			const bool bElemSlotConst = Elem.bSlotConst || bBindingEntityConst;

			const std::uint16_t BindSlot = AllocateLocal(Entry.Name);
			Scopes.back().LocalTypes.emplace(Entry.Name, Elem.TypeName);
			if (bElemSlotConst)
			{
				Scopes.back().LocalConsts.insert(Entry.Name);
			}
			if (bCanEscapeAsRef)
			{
				Scopes.back().LocalRefs.insert(Entry.Name);
			}
			{
				FLocalInitMarker Marker;
				Marker.Name = Entry.Name;
				Marker.Offset = Emitter.CurrentOffset();
				Marker.ScopeDepth = static_cast<int>(Scopes.size());
				LocalInitMarkers.push_back(std::move(Marker));
			}

			if (DecompKind == EDecomposableKind::NativeArray)
			{
				FBytecodeConstant IndexConst;
				IndexConst.Kind = EConstantKind::I64;
				IndexConst.I64 = static_cast<std::int64_t>(I);
				Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(IndexConst));
				Emitter.EmitU16Operand(EOpcode::GetIndexRef, HiddenSlot);
				Emitter.EmitU16Operand(EOpcode::BindLocal, BindSlot);
			}
			else
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, HiddenSlot);
				Emitter.EmitU16Operand(EOpcode::MakeFieldRef, AddString(Elem.FieldName));
				Emitter.EmitU16Operand(EOpcode::BindLocal, BindSlot);
			}
		}

		return true;
	}

	bool VeroScriptCompiler::CompileForEachStructuredBinding(
	    const FForEachStmt& ForEachStmt,
	    FEmitter& Emitter)
	{
		BeginScope();
		const auto Fail = [&]() -> bool
		{
			EndScope();
			return false;
		};

		if (ForEachStmt.StructuredBindings.empty())
		{
			ReportError("structured binding requires at least one binding name", ForEachStmt.Location);
			return Fail();
		}

		std::string CollectionTypeName;
		if (!TryResolveExprTypeName(*ForEachStmt.Collection, CollectionTypeName))
		{
			ReportError("range-for collection type could not be resolved", ForEachStmt.Location);
			return Fail();
		}

		const bool bLeadingConst = ForEachStmt.ElementPlaceholder.bLeadingConst;
		const bool bTrailingConst = ForEachStmt.ElementPlaceholder.bTrailingConst;
		const bool bBindingEntityConst = ForEachStmt.bIsConst || bLeadingConst || bTrailingConst;

		// Branch 1: map<K, V> / ordered_map<K, V> — preserve existing map key-copy / value-ref semantics (B3).
		if (Runtime::IsMapTypeName(CollectionTypeName) || Runtime::IsOrderedMapTypeName(CollectionTypeName))
		{
			if (ForEachStmt.StructuredBindings.size() != 2u)
			{
				ReportError("map structured binding expects exactly two names", ForEachStmt.Location);
				return Fail();
			}

			std::string KeyTypeName;
			std::string ValueTypeName;
			if (Runtime::IsMapTypeName(CollectionTypeName))
			{
				if (!ParseMapTypeForCompile(CollectionTypeName, KeyTypeName, ValueTypeName))
				{
					ReportError("invalid map type in range-for", ForEachStmt.Location);
					return Fail();
				}
			}
			else if (!ParseOrderedMapTypeForCompile(CollectionTypeName, KeyTypeName, ValueTypeName))
			{
				ReportError("invalid ordered_map type in range-for", ForEachStmt.Location);
				return Fail();
			}

			const std::string QualifiedKey = NormalizeTypeAlias(QualifyTypeName(KeyTypeName, CurrentModulePath));
			const std::string QualifiedValue = NormalizeTypeAlias(QualifyTypeName(ValueTypeName, CurrentModulePath));
			const auto SourceKeyNorm = NormalizeTypeQualifiers(QualifiedKey, false, CurrentModulePath);
			const auto SourceValNorm = NormalizeTypeQualifiers(QualifiedValue, false, CurrentModulePath);

			const std::string KeyInput = bLeadingConst ? ("const " + SourceKeyNorm.ValueType()) : SourceKeyNorm.ValueType();
			const auto KeyNorm = NormalizeTypeQualifiers(KeyInput, ForEachStmt.bIsConst || bTrailingConst, CurrentModulePath);
			const std::string DeclaredKeyType = KeyNorm.ValueType();
			const bool bEffectiveKeySlotConst = KeyNorm.bSlotConst;

			const std::string ValInput = bLeadingConst ? ("const " + SourceValNorm.ValueType()) : SourceValNorm.ValueType();
			const auto ValNorm = NormalizeTypeQualifiers(ValInput, ForEachStmt.bIsConst || bTrailingConst, CurrentModulePath);
			const std::string DeclaredValueType = ValNorm.ValueType();
			const bool bEffectiveValueSlotConst = ValNorm.bSlotConst;

			const std::string SourceValCanonical = CanonicalTypeNameForCoercion(SourceValNorm.ValueType());
			const std::string DeclaredValCanonical = CanonicalTypeNameForCoercion(DeclaredValueType);
			bool bConstObjectWideningRef = false;
			if (ForEachStmt.bIsRef && DeclaredValCanonical != SourceValCanonical)
			{
				const bool bAllowedConstObjectWidening = bEffectiveValueSlotConst &&
				    Runtime::HasLeadingConstQualifier(DeclaredValCanonical) &&
				    Runtime::StripLeadingConstQualifier(DeclaredValCanonical) == SourceValCanonical;
				if (bAllowedConstObjectWidening)
				{
					bConstObjectWideningRef = true;
				}
				else
				{
					ReportErrorId(
					    "diag.range_for_element_type_mismatch_expected_got",
					    ForEachStmt.Location,
					    {DisplayTypeName(SourceValNorm.ValueType()), DisplayTypeName(DeclaredValueType)});
					return Fail();
				}
			}

			if (ForEachStmt.bIsRef && !bEffectiveValueSlotConst && IsConstAssignTarget(*ForEachStmt.Collection))
			{
				ReportErrorId("diag.cannot_take_mutable_ref_range_for_into_const_collection", ForEachStmt.Location);
				return Fail();
			}

			bool bAliasLocalCollection = false;
			std::uint16_t MapSlot = 0;
			if (ForEachStmt.bIsRef && !bConstObjectWideningRef && ForEachStmt.Collection->Kind == EExprKind::Identifier)
			{
				const std::string& CollName = static_cast<const FIdentifierExpr&>(*ForEachStmt.Collection).Name;
				if (ResolveLocal(CollName, MapSlot))
				{
					bAliasLocalCollection = true;
				}
			}
			if (!bAliasLocalCollection)
			{
				if (!CompileExpression(*ForEachStmt.Collection))
				{
					return Fail();
				}
				MapSlot = AllocateLocal("$fe_coll" + std::to_string(NextAssignTempId++));
				Emitter.EmitU16Operand(EOpcode::StoreLocal, MapSlot);
			}

			Emitter.EmitU16Operand(EOpcode::LoadLocal, MapSlot);
			Emitter.EmitCallMethod(AddString("keys"), 0);
			const std::uint16_t KeysSlot = AllocateLocal("$fe_keys" + std::to_string(NextAssignTempId++));
			Emitter.EmitU16Operand(EOpcode::StoreLocal, KeysSlot);

			Emitter.EmitU16Operand(EOpcode::LoadLocal, KeysSlot);
			Emitter.EmitCallBuiltin(EBuiltinId::Len, 1);
			const std::uint16_t LengthSlot = AllocateLocal("$fe_len" + std::to_string(NextAssignTempId++));
			Emitter.EmitU16Operand(EOpcode::StoreLocal, LengthSlot);

			FBytecodeConstant Zero;
			Zero.Kind = EConstantKind::I64;
			Zero.I64 = 0;
			Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(Zero));
			const std::uint16_t IndexSlot = AllocateLocal("$fe_i" + std::to_string(NextAssignTempId++));
			Emitter.EmitU16Operand(EOpcode::StoreLocal, IndexSlot);

			const std::string& KeyName = ForEachStmt.StructuredBindings[0].Name;
			const std::string& ValueName = ForEachStmt.StructuredBindings[1].Name;
			const std::uint16_t KeyBindSlot = AllocateLocal(KeyName);
			const std::uint16_t ValueBindSlot = AllocateLocal(ValueName);
			Scopes.back().LocalTypes.emplace(KeyName, QualifyTypeName(DeclaredKeyType, CurrentModulePath));
			if (bEffectiveKeySlotConst)
			{
				Scopes.back().LocalConsts.insert(KeyName);
			}
			Scopes.back().LocalTypes.emplace(ValueName, QualifyTypeName(DeclaredValueType, CurrentModulePath));
			if (bEffectiveValueSlotConst)
			{
				Scopes.back().LocalConsts.insert(ValueName);
			}
			if (ForEachStmt.bIsRef && !bConstObjectWideningRef)
			{
				Scopes.back().LocalRefs.insert(ValueName);
			}

			LoopStack.emplace_back();
			const std::int32_t ConditionStart = Emitter.CurrentOffset();
			Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
			Emitter.EmitU16Operand(EOpcode::LoadLocal, LengthSlot);
			Emitter.Emit(EOpcode::Lt);
			const std::size_t JumpIfFalseOperand = Emitter.EmitI32Operand(EOpcode::JmpIfFalse, 0);

			Emitter.EmitU16Operand(EOpcode::LoadLocal, KeysSlot);
			Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
			Emitter.Emit(EOpcode::GetIndexCopy);
			const std::uint16_t KeySlot = AllocateLocal("$fe_key" + std::to_string(NextAssignTempId++));
			Emitter.EmitU16Operand(EOpcode::StoreLocal, KeySlot);

			// Key is always a by-value copy.
			Emitter.EmitU16Operand(EOpcode::LoadLocal, KeySlot);
			Emitter.Emit(EOpcode::CloneStruct);
			Emitter.EmitU16Operand(EOpcode::StoreLocal, KeyBindSlot);

			if (ForEachStmt.bIsRef && !bConstObjectWideningRef)
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, KeySlot);
				Emitter.EmitU16Operand(EOpcode::GetMapEntryRef, MapSlot);
				Emitter.EmitU16Operand(EOpcode::BindLocal, ValueBindSlot);
			}
			else
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, MapSlot);
				Emitter.EmitU16Operand(EOpcode::LoadLocal, KeySlot);
				Emitter.Emit(EOpcode::GetIndexCopy);
				Emitter.EmitU16Operand(EOpcode::StoreLocal, ValueBindSlot);
			}

			if (!CompileBlock(*ForEachStmt.Body, false))
			{
				LoopStack.pop_back();
				return Fail();
			}

			const std::int32_t StepStart = Emitter.CurrentOffset();
			for (const std::size_t ContinuePatch : LoopStack.back().ContinuePatches)
			{
				Emitter.PatchI32(ContinuePatch, StepStart - static_cast<std::int32_t>(ContinuePatch + 4));
			}
			LoopStack.back().ContinuePatches.clear();

			Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
			FBytecodeConstant One;
			One.Kind = EConstantKind::I64;
			One.I64 = 1;
			Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(One));
			Emitter.Emit(EOpcode::Add);
			Emitter.EmitU16Operand(EOpcode::StoreLocal, IndexSlot);

			Emitter.EmitI32Operand(
			    EOpcode::Jmp,
			    ConditionStart - Emitter.CurrentOffset() - static_cast<std::int32_t>(Bytecode::InstructionSize(EOpcode::Jmp)));
			CloseLoop(Emitter, JumpIfFalseOperand, true);
			EndScope();
			return true;
		}

		// Branch 2: Non-map range-for collections with decomposable elements (pair, native array, aggregate struct).
		std::string ElementTypeName;
		bool bMaterializeViaValues = false;
		if (Runtime::IsDynamicArrayTypeName(CollectionTypeName))
		{
			if (!Runtime::ParseDynamicArrayElementType(CollectionTypeName, ElementTypeName))
			{
				ReportError("invalid dynamic array type in range-for", ForEachStmt.Location);
				return Fail();
			}
		}
		else if (Runtime::IsNativeArrayTypeName(CollectionTypeName) || Runtime::IsScriptArgsArrayTypeName(CollectionTypeName))
		{
			if (Runtime::IsScriptArgsArrayTypeName(CollectionTypeName))
			{
				ElementTypeName = "string";
			}
			else
			{
				std::uint32_t Length = 0;
				if (!Runtime::ParseNativeArrayType(CollectionTypeName, ElementTypeName, Length))
				{
					ReportError("invalid array type in range-for", ForEachStmt.Location);
					return Fail();
				}
			}
		}
		else if (Runtime::IsDequeTypeName(CollectionTypeName))
		{
			if (!Runtime::ParseDequeElementType(CollectionTypeName, ElementTypeName))
			{
				ReportError("invalid deque type in range-for", ForEachStmt.Location);
				return Fail();
			}
			bMaterializeViaValues = !ForEachStmt.bIsRef;
		}
		else if (Runtime::IsSetTypeName(CollectionTypeName))
		{
			if (!ParseSetElementTypeForCompile(CollectionTypeName, ElementTypeName))
			{
				ReportError("invalid set type in range-for", ForEachStmt.Location);
				return Fail();
			}
			bMaterializeViaValues = true;
		}
		else if (Runtime::IsMultiSetTypeName(CollectionTypeName) || Runtime::IsOrderedMultiSetTypeName(CollectionTypeName))
		{
			if (!Runtime::ParseMultiSetElementType(CollectionTypeName, ElementTypeName))
			{
				ReportError("invalid multiset type in range-for", ForEachStmt.Location);
				return Fail();
			}
			bMaterializeViaValues = true;
		}
		else if (Runtime::IsQueueTypeName(CollectionTypeName))
		{
			if (!Runtime::ParseQueueElementType(CollectionTypeName, ElementTypeName))
			{
				ReportError("invalid queue type in range-for", ForEachStmt.Location);
				return Fail();
			}
			bMaterializeViaValues = true;
		}
		else if (Runtime::IsStackTypeName(CollectionTypeName))
		{
			if (!Runtime::ParseStackElementType(CollectionTypeName, ElementTypeName))
			{
				ReportError("invalid stack type in range-for", ForEachStmt.Location);
				return Fail();
			}
			bMaterializeViaValues = true;
		}
		else
		{
			ReportError("range-for requires array, deque, set, queue, stack, map, or ordered_map", ForEachStmt.Location);
			return Fail();
		}

		if (ForEachStmt.bIsRef && bMaterializeViaValues)
		{
			ReportErrorId("diag.ref_range_for_not_supported_on_set_queue_stack_deque", ForEachStmt.Location);
			return Fail();
		}
		if (ForEachStmt.bIsRef && ForEachStmt.Collection->Kind == EExprKind::MethodCall)
		{
			const auto& MethodCall = static_cast<const FMethodCallExpr&>(*ForEachStmt.Collection);
			if ((MethodCall.Method == "values" || MethodCall.Method == "entries") && MethodCall.Object)
			{
				std::string ReceiverType;
				if (TryResolveExprTypeName(*MethodCall.Object, ReceiverType) &&
				    (Runtime::IsMapTypeName(ReceiverType) || Runtime::IsOrderedMapTypeName(ReceiverType)))
				{
					ReportErrorId(
					    MethodCall.Method == "entries"
					        ? "diag.ref_range_for_not_supported_on_map_entries_snapshot"
					        : "diag.ref_range_for_not_supported_on_map_values_snapshot",
					    ForEachStmt.Location);
					return Fail();
				}
			}
		}
		if (ForEachStmt.bIsRef && !bBindingEntityConst && IsConstAssignTarget(*ForEachStmt.Collection))
		{
			ReportErrorId("diag.cannot_take_mutable_ref_range_for_into_const_collection", ForEachStmt.Location);
			return Fail();
		}

		const std::string QualifiedElem = NormalizeTypeAlias(QualifyTypeName(ElementTypeName, CurrentModulePath));
		const std::string BareElem(Runtime::StripAllConstQualifiers(QualifiedElem));

		EDecomposableKind DecompKind = EDecomposableKind::None;
		std::vector<FDecomposableElement> Elements;

		if (Runtime::IsDynamicArrayTypeName(BareElem))
		{
			ReportError(
			    "structured binding cannot decompose dynamic array '" + DisplayTypeName(BareElem) + "'",
			    ForEachStmt.Location);
			return Fail();
		}
		if (IsObjectHandleType(BareElem, CurrentModulePath))
		{
			ReportError(
			    "structured binding cannot decompose class handle type '" + DisplayTypeName(BareElem) + "'",
			    ForEachStmt.Location);
			return Fail();
		}
		if (Runtime::IsNativeArrayTypeName(BareElem))
		{
			std::string InnerElem;
			std::uint32_t Length = 0;
			if (!Runtime::ParseNativeArrayType(BareElem, InnerElem, Length))
			{
				ReportError("invalid fixed-size array element type in range-for structured binding", ForEachStmt.Location);
				return Fail();
			}
			const std::string QualifiedInner = NormalizeTypeAlias(QualifyTypeName(InnerElem, CurrentModulePath));
			const auto InnerNorm = NormalizeTypeQualifiers(QualifiedInner, false, CurrentModulePath);
			DecompKind = EDecomposableKind::NativeArray;
			for (std::uint32_t I = 0; I < Length; ++I)
			{
				Elements.push_back({"", InnerNorm.ValueType(), InnerNorm.bSlotConst});
			}
		}
		else
		{
			std::string PairFirst;
			std::string PairSecond;
			bool bSoftPair = Runtime::ParsePairType(BareElem, PairFirst, PairSecond);
			bool bExplicitStdPair = false;
			if (!bSoftPair)
			{
				const std::string PairBase = GenericTemplateBaseLinkage(BareElem);
				const std::vector<std::string> PairTypes = DecodeGenericConcreteTypes(BareElem);
				if (!PairBase.empty() && PairTypes.size() == 2u &&
				    (GetTypeSimpleName(PairBase) == "pair" || PairBase == "std.pair"))
				{
					PairFirst = PairTypes[0];
					PairSecond = PairTypes[1];
					bSoftPair = true;
					bExplicitStdPair = (PairBase == "std.pair");
				}
			}
			bool bResolved = false;
			if (bSoftPair && ActiveProgram)
			{
				const auto HasUserPairTemplate = [](const auto& Declarations) -> bool
				{
					return std::any_of(
					    Declarations.begin(), Declarations.end(), [](const auto& Decl)
					{
						return Decl.Name == "pair" && TemplateParameterNames(Decl).size() == 2u;
					});
				};
				if (bExplicitStdPair ||
				    (!HasUserPairTemplate(ActiveProgram->Structs) && !HasUserPairTemplate(ActiveProgram->Classes)))
				{
					std::string ResolvedLinkage;
					if (!EnsureStructTypeResolved(BareElem, ResolvedLinkage, nullptr, ForEachStmt.Location))
					{
						return Fail();
					}
					const std::string FirstQ = NormalizeTypeAlias(QualifyTypeName(PairFirst, CurrentModulePath));
					const std::string SecondQ = NormalizeTypeAlias(QualifyTypeName(PairSecond, CurrentModulePath));
					const auto FirstNorm = NormalizeTypeQualifiers(FirstQ, false, CurrentModulePath);
					const auto SecondNorm = NormalizeTypeQualifiers(SecondQ, false, CurrentModulePath);
					DecompKind = EDecomposableKind::BuiltinPair;
					Elements.push_back({"first", FirstNorm.ValueType(), FirstNorm.bSlotConst});
					Elements.push_back({"second", SecondNorm.ValueType(), SecondNorm.bSlotConst});
					bResolved = true;
				}
			}
			if (!bResolved)
			{
				std::string ResolvedStructLinkage;
				if (EnsureStructTypeResolved(BareElem, ResolvedStructLinkage, nullptr, ForEachStmt.Location))
				{
					FAggregateStructInfo AggInfo;
					if (TryGetAggregateStructInfo(
					        ResolvedStructLinkage.empty() ? BareElem : ResolvedStructLinkage,
					        AggInfo,
					        false,
					        ForEachStmt.Location))
					{
						DecompKind = EDecomposableKind::AggregateStruct;
						for (const FFieldDecl* Field : AggInfo.Fields)
						{
							const std::string SubstFieldType = AggInfo.OwnerSubst.empty()
							    ? Field->TypeName
							    : SubstituteTypeNameWith(Field->TypeName, AggInfo.OwnerSubst);
							const std::string QualifiedField =
							    NormalizeTypeAlias(QualifyTypeName(SubstFieldType, AggInfo.DeclModulePath));
							const auto FieldNorm =
							    NormalizeTypeQualifiers(QualifiedField, Field->bIsConst, AggInfo.DeclModulePath);
							Elements.push_back({Field->Name, FieldNorm.ValueType(), FieldNorm.bSlotConst});
						}
						bResolved = true;
					}
				}
			}
			if (!bResolved)
			{
				ReportError(
				    "type '" + DisplayTypeName(BareElem) + "' is not eligible for structured binding",
				    ForEachStmt.Location);
				return Fail();
			}
		}

		if (ForEachStmt.StructuredBindings.size() != Elements.size())
		{
			ReportError(
			    "structured binding expects " + std::to_string(Elements.size()) +
			        " binding names for '" + DisplayTypeName(BareElem) +
			        "', got " + std::to_string(ForEachStmt.StructuredBindings.size()),
			    ForEachStmt.Location);
			return Fail();
		}

		bool bAliasLocalCollection = false;
		std::uint16_t CollectionSlot = 0;
		if (ForEachStmt.bIsRef && ForEachStmt.Collection->Kind == EExprKind::Identifier)
		{
			const std::string& CollName = static_cast<const FIdentifierExpr&>(*ForEachStmt.Collection).Name;
			if (ResolveLocal(CollName, CollectionSlot))
			{
				bAliasLocalCollection = true;
			}
		}
		if (ForEachStmt.bIsRef && !bBindingEntityConst &&
		    (Runtime::IsNativeArrayTypeName(CollectionTypeName) || Runtime::IsScriptArgsArrayTypeName(CollectionTypeName)) &&
		    !bAliasLocalCollection)
		{
			ReportErrorId("diag.ref_range_for_on_native_array_requires_local", ForEachStmt.Location);
			return Fail();
		}
		if (!bAliasLocalCollection)
		{
			if (!CompileExpression(*ForEachStmt.Collection))
			{
				return Fail();
			}
			CollectionSlot = AllocateLocal("$fe_coll" + std::to_string(NextAssignTempId++));
			Emitter.EmitU16Operand(EOpcode::StoreLocal, CollectionSlot);
		}
		if (bMaterializeViaValues)
		{
			Emitter.EmitU16Operand(EOpcode::LoadLocal, CollectionSlot);
			Emitter.EmitCallMethod(AddString("values"), 0);
			Emitter.EmitU16Operand(EOpcode::StoreLocal, CollectionSlot);
		}

		Emitter.EmitU16Operand(EOpcode::LoadLocal, CollectionSlot);
		Emitter.EmitCallBuiltin(EBuiltinId::Len, 1);
		const std::uint16_t LengthSlot = AllocateLocal("$fe_len" + std::to_string(NextAssignTempId++));
		Emitter.EmitU16Operand(EOpcode::StoreLocal, LengthSlot);

		FBytecodeConstant Zero;
		Zero.Kind = EConstantKind::I64;
		Zero.I64 = 0;
		Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(Zero));
		const std::uint16_t IndexSlot = AllocateLocal("$fe_i" + std::to_string(NextAssignTempId++));
		Emitter.EmitU16Operand(EOpcode::StoreLocal, IndexSlot);

		const std::uint16_t HiddenElemSlot = AllocateLocal("$sb_fe_" + std::to_string(NextAssignTempId++));
		const bool bStableCollectionRef =
		    ForEachStmt.bIsRef &&
		    (Runtime::IsDynamicArrayTypeName(CollectionTypeName) || Runtime::IsDequeTypeName(CollectionTypeName));

		std::vector<std::uint16_t> BindSlots;
		BindSlots.reserve(ForEachStmt.StructuredBindings.size());
		for (std::size_t I = 0; I < ForEachStmt.StructuredBindings.size(); ++I)
		{
			const FStructuredBindingName& Entry = ForEachStmt.StructuredBindings[I];
			const FDecomposableElement& Elem = Elements[I];
			const bool bElemSlotConst = Elem.bSlotConst || bBindingEntityConst;
			const std::uint16_t Slot = AllocateLocal(Entry.Name);
			Scopes.back().LocalTypes.emplace(Entry.Name, Elem.TypeName);
			if (bElemSlotConst)
			{
				Scopes.back().LocalConsts.insert(Entry.Name);
			}
			if (bStableCollectionRef)
			{
				Scopes.back().LocalRefs.insert(Entry.Name);
			}
			BindSlots.push_back(Slot);
		}

		LoopStack.emplace_back();
		const std::int32_t ConditionStart = Emitter.CurrentOffset();
		Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
		Emitter.EmitU16Operand(EOpcode::LoadLocal, LengthSlot);
		Emitter.Emit(EOpcode::Lt);
		const std::size_t JumpIfFalseOperand = Emitter.EmitI32Operand(EOpcode::JmpIfFalse, 0);

		if (ForEachStmt.bIsRef)
		{
			Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
			Emitter.EmitU16Operand(EOpcode::GetIndexRef, CollectionSlot);
			Emitter.EmitU16Operand(EOpcode::BindLocal, HiddenElemSlot);
		}
		else
		{
			Emitter.EmitU16Operand(EOpcode::LoadLocal, CollectionSlot);
			Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
			Emitter.Emit(EOpcode::GetIndexCopy);
			Emitter.EmitU16Operand(EOpcode::StoreLocal, HiddenElemSlot);
		}

		for (std::size_t I = 0; I < BindSlots.size(); ++I)
		{
			if (DecompKind == EDecomposableKind::NativeArray)
			{
				FBytecodeConstant IdxConst;
				IdxConst.Kind = EConstantKind::I64;
				IdxConst.I64 = static_cast<std::int64_t>(I);
				Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(IdxConst));
				Emitter.EmitU16Operand(EOpcode::GetIndexRef, HiddenElemSlot);
				Emitter.EmitU16Operand(EOpcode::BindLocal, BindSlots[I]);
			}
			else
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, HiddenElemSlot);
				Emitter.EmitU16Operand(EOpcode::MakeFieldRef, AddString(Elements[I].FieldName));
				Emitter.EmitU16Operand(EOpcode::BindLocal, BindSlots[I]);
			}
		}

		if (!CompileBlock(*ForEachStmt.Body, false))
		{
			LoopStack.pop_back();
			return Fail();
		}

		const std::int32_t StepStart = Emitter.CurrentOffset();
		for (const std::size_t ContinuePatch : LoopStack.back().ContinuePatches)
		{
			Emitter.PatchI32(ContinuePatch, StepStart - static_cast<std::int32_t>(ContinuePatch + 4));
		}
		LoopStack.back().ContinuePatches.clear();

		Emitter.EmitU16Operand(EOpcode::LoadLocal, IndexSlot);
		FBytecodeConstant One;
		One.Kind = EConstantKind::I64;
		One.I64 = 1;
		Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(One));
		Emitter.Emit(EOpcode::Add);
		Emitter.EmitU16Operand(EOpcode::StoreLocal, IndexSlot);

		Emitter.EmitI32Operand(
		    EOpcode::Jmp,
		    ConditionStart - Emitter.CurrentOffset() - static_cast<std::int32_t>(Bytecode::InstructionSize(EOpcode::Jmp)));
		CloseLoop(Emitter, JumpIfFalseOperand, true);
		EndScope();
		return true;
	}
}
