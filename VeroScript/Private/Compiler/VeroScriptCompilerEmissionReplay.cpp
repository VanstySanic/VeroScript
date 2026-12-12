// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAnalysisControl.h"
#include "Compiler/VeroScriptEmissionCache.h"
#include "VeroScriptAst.h"
#include "VeroScriptAstTraversal.h"
#include "VeroScriptBytecodeRemap.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <unordered_set>

namespace VeroScript
{
	namespace
	{
		void HashStr(std::uint64_t& H, const std::string_view S)
		{
			H = Runtime::Fnv1a64(H, std::to_string(S.size()));
			H = Runtime::Fnv1a64(H, ":");
			H = Runtime::Fnv1a64(H, S);
		}

		void HashU64(std::uint64_t& H, const std::uint64_t V)
		{
			HashStr(H, std::to_string(V));
		}

		void HashConst(std::uint64_t& H, const FBytecodeConstant& C)
		{
			HashU64(H, static_cast<std::uint64_t>(C.Kind));
			HashU64(H, static_cast<std::uint64_t>(C.I64));
			HashU64(H, C.U64);
			std::uint64_t Bits = 0;
			std::memcpy(&Bits, &C.F64, sizeof(Bits));
			HashU64(H, Bits);
			HashU64(H, C.Bool ? 1u : 0u);
		}

		void HashAnnotationArg(std::uint64_t& H, const FAnnotationArgument& Arg)
		{
			HashStr(H, Arg.Name);
			HashU64(H, static_cast<std::uint64_t>(Arg.Kind));
			HashU64(H, static_cast<std::uint64_t>(Arg.ScalarKind));
			HashStr(H, Arg.RawText);
			HashStr(H, Arg.Value);
			HashU64(H, Arg.Children.size());
			for (const auto& Child : Arg.Children)
			{
				HashAnnotationArg(H, Child);
			}
		}

		void HashDeclMeta(std::uint64_t& H, const FDeclMeta& Meta)
		{
			HashU64(H, Meta.size());
			for (const auto& [K, V] : Meta)
			{
				HashStr(H, K);
				HashStr(H, V);
			}
			HashU64(H, Meta.Annotations.size());
			for (const auto& Ann : Meta.Annotations)
			{
				HashStr(H, Ann.Name);
				HashStr(H, Ann.RawText);
				HashStr(H, Ann.DefinitionId);
				HashU64(H, Ann.Arguments.size());
				for (const auto& Arg : Ann.Arguments)
				{
					HashAnnotationArg(H, Arg);
				}
			}
		}

		bool EqualNativeRef(const FBytecodeNativeReference& A, const FBytecodeNativeReference& B)
		{
			return A == B;
		}

		void CollectCodeReferences(
		    const std::vector<std::uint8_t>& Code,
		    std::set<std::uint16_t>& Strings,
		    std::set<std::uint16_t>& Constants,
		    std::set<std::uint16_t>& Types,
		    std::set<std::uint16_t>& Functions,
		    std::set<std::uint16_t>& Globals,
		    std::set<std::uint16_t>& Natives)
		{
			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				const EOpcode Op = static_cast<EOpcode>(Code[Ip]);
				const std::size_t Size = Bytecode::InstructionSize(Op);
				if (Size == 0 || Size > Code.size() - Ip)
				{
					break;
				}
				const std::size_t Operand = Ip + 1;
				switch (Op)
				{
				case EOpcode::CallNative:
					Natives.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					break;
				case EOpcode::ConstI32:
				case EOpcode::ConstF64:
				case EOpcode::ConstStr:
					Constants.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					break;
				case EOpcode::BeginLocalStatic:
				case EOpcode::CommitLocalStatic:
				case EOpcode::LoadGlobal:
				case EOpcode::StoreGlobal:
				case EOpcode::MakeGlobalRef:
					Globals.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					break;
				case EOpcode::LoadField:
				case EOpcode::StoreField:
				case EOpcode::LoadThisField:
				case EOpcode::StoreThisField:
				case EOpcode::InitializeThisField:
				case EOpcode::LoadFieldKeep:
				case EOpcode::MakeThisFieldRef:
				case EOpcode::MakeFieldRef:
				case EOpcode::IncField:
				case EOpcode::CallMethod:
				case EOpcode::NewNativeArray:
				case EOpcode::NewUninitializedNativeArray:
				case EOpcode::NewDynamicArray:
				case EOpcode::NewMap:
				case EOpcode::NewSet:
				case EOpcode::NewQueue:
				case EOpcode::NewStack:
				case EOpcode::NewOrderedMap:
				case EOpcode::NewDeque:
				case EOpcode::NewChannel:
				case EOpcode::CheckedCast:
				case EOpcode::SuspendAwait:
				case EOpcode::BoxVariant:
				case EOpcode::VariantIs:
				case EOpcode::CloneValueOfType:
					Strings.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					break;
				case EOpcode::NewObject:
				case EOpcode::NewUninitializedObject:
					Types.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					break;
				case EOpcode::TryCast:
					Strings.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					Types.insert(Bytecode::ReadU16LE(Code.data() + Operand + 2));
					break;
				case EOpcode::Call:
				case EOpcode::CallBoundMethod:
				case EOpcode::MakeClosure:
					Functions.insert(Bytecode::ReadU16LE(Code.data() + Operand));
					break;
				default:
					break;
				}
				Ip += Size;
			}
		}

		void CollectBodyIdentifiers(const FBlockStmt& Body, std::set<std::string>& OutNames)
		{
			const auto RecordName = [&](const std::string& Name)
			{
				if (Name.empty()) return;
				OutNames.insert(Name);
				if (const auto Dot = Name.rfind('.'); Dot != std::string::npos && Dot + 1 < Name.size())
				{
					OutNames.insert(Name.substr(Dot + 1));
				}
				if (const auto Colon = Name.rfind("::"); Colon != std::string::npos && Colon + 2 < Name.size())
				{
					OutNames.insert(Name.substr(Colon + 2));
				}
			};
			VisitBlockNodes(Body,
			    [&](const FExpr& E)
			    {
				    switch (E.Kind)
				    {
				    case EExprKind::Identifier:
					    RecordName(static_cast<const FIdentifierExpr&>(E).Name);
					    break;
				    case EExprKind::Call:
				    {
					    const auto& Call = static_cast<const FCallExpr&>(E);
					    RecordName(Call.Callee);
					    for (const auto& Ta : Call.TypeArgs) RecordName(Ta);
					    for (const auto& Arg : Call.Arguments)
					    {
						    if (Arg && Arg->Kind == EExprKind::StringLiteral)
						    {
							    RecordName(static_cast<const FStringLiteralExpr&>(*Arg).Value);
						    }
					    }
					    break;
				    }
				    case EExprKind::MethodCall:
					    RecordName(static_cast<const FMethodCallExpr&>(E).Method);
					    for (const auto& Ta : static_cast<const FMethodCallExpr&>(E).TypeArgs) RecordName(Ta);
					    break;
				    case EExprKind::MemberAccess:
					    RecordName(static_cast<const FMemberAccessExpr&>(E).Member);
					    break;
				    default:
					    break;
				    }
			    },
			    [&](const FStmt& S)
			    {
				    if (S.Kind == EStmtKind::VarDecl)
				    {
					    const auto& V = static_cast<const FVarDeclStmt&>(S);
					    RecordName(V.TypeName);
				    }
				    else if (S.Kind == EStmtKind::TypeAlias)
				    {
					    const auto& A = static_cast<const FTypeAliasStmt&>(S);
					    RecordName(A.TypeName);
				    }
			    });
		}
	}

	std::uint64_t VeroScriptCompiler::ComputeTypeLayoutFingerprint(const std::uint16_t TypeIndex) const
	{
		if (!Module || TypeIndex >= Module->Types.size())
		{
			return 0;
		}
		const auto& Type = Module->Types[TypeIndex];
		std::uint64_t H = 14695981039346656037ull;
		HashStr(H, Type.Name);
		HashU64(H, static_cast<std::uint64_t>(Type.Kind));
		HashU64(H, Type.bIsStatic ? 1u : 0u);
		HashU64(H, Type.bIsAbstract ? 1u : 0u);
		HashStr(H, Type.HostBaseTypeName);
		HashU64(H, Type.Fields.size());
		for (const auto& Field : Type.Fields)
		{
			HashStr(H, Field.Name);
			HashStr(H, Field.TypeName);
			HashU64(H, Field.bIsConst ? 1u : 0u);
			HashU64(H, Field.bHasDefault ? 1u : 0u);
			if (Field.bHasDefault)
			{
				HashConst(H, Field.DefaultValue);
			}
		}
		HashU64(H, Type.BaseTypeIndices.size());
		for (const auto BaseIdx : Type.BaseTypeIndices)
		{
			if (BaseIdx < Module->Types.size())
			{
				HashStr(H, Module->Types[BaseIdx].Name);
			}
		}
		HashU64(H, Type.ImplementedInterfaceIndices.size());
		for (const auto IfaceIdx : Type.ImplementedInterfaceIndices)
		{
			if (IfaceIdx < Module->Interfaces.size())
			{
				HashStr(H, Module->Interfaces[IfaceIdx].Name);
			}
		}
		// CORE-10: Virtual methods define vtable layout; non-virtual methods do NOT affect type layout.
		for (const auto& Fn : Module->Functions)
		{
			if (!Fn.bIsMethod || !Fn.bIsVirtual || Fn.OwnerTypeIndex != TypeIndex) continue;
			HashStr(H, "vm");
			HashStr(H, Fn.Name);
			HashStr(H, Fn.ClosureTypeName);
			HashU64(H, Fn.bIsConstMethod ? 1u : 0u);
		}
		return H;
	}

	std::uint64_t VeroScriptCompiler::ComputeEmissionHostFingerprint() const
	{
		std::uint64_t H = 14695981039346656037ull;
		HashU64(H, ActiveBindings ? ActiveBindings->GetRevision() : 0u);
		HashU64(H, ActiveNatives ? ActiveNatives->size() : 0u);
		HashU64(H, bEmitCoroutineBytecode ? 1u : 0u);
		const auto& Lim = ActiveProgram ? ActiveProgram->ConstantEvaluationLimits : ConstantEvaluationLimits;
		HashU64(H, Lim.MaxWork);
		HashU64(H, Lim.MaxCallDepth);
		HashU64(H, Lim.MaxExpressionDepth);
		HashU64(H, Lim.MaxMemoryBytes);
		HashU64(H, Lim.MaxCacheBytes);
		return H;
	}

	struct VeroScriptCompiler::FSymbolProofIndex
	{
		std::unordered_map<std::string, std::vector<const FImportDecl*>> ImportsByImporter;
		std::unordered_map<std::string, std::vector<const FFunctionDecl*>> FreeFunctionsByName;
		std::unordered_map<std::string, std::vector<const FNativeFunction*>> NativesByName;
		std::unordered_map<std::string, std::uint64_t> TypeMethodDigestBySimpleName;
		std::unordered_map<std::string, std::vector<std::size_t>> GlobalsByName;
		std::unordered_map<std::string, std::vector<const FTypeAliasDecl*>> AliasesByName;
		std::unordered_map<std::string, std::vector<const FBytecodeEnumDesc*>> EnumsByName;
		std::unordered_map<std::string, std::vector<const FStructDecl*>> StructsByName;
		std::unordered_map<std::string, std::vector<const FClassDecl*>> ClassesByName;
		std::unordered_map<std::string, std::vector<const FInterfaceDecl*>> InterfacesByName;
		std::unordered_map<std::string, std::uint64_t> MethodDeclDigestBySimpleName;
	};

	void VeroScriptCompiler::EnsureSymbolProofIndex() const
	{
		if (SymbolProofIndex || !ActiveProgram || !Module)
		{
			return;
		}
		auto Idx = std::make_shared<FSymbolProofIndex>();
		auto AddNameKey = [](auto& Map, const std::string& Full, const auto& Val)
		{
			Map[Full].push_back(Val);
			if (const auto Sep = Full.rfind('\x1F'); Sep != std::string::npos && Sep + 1 < Full.size())
			{
				const std::string Sub = Full.substr(Sep + 1);
				Map[Sub].push_back(Val);
				if (const auto Dot = Sub.rfind('.'); Dot != std::string::npos && Dot + 1 < Sub.size())
				{
					Map[Sub.substr(Dot + 1)].push_back(Val);
				}
			}
			else if (const auto Dot = Full.rfind('.'); Dot != std::string::npos && Dot + 1 < Full.size())
			{
				Map[Full.substr(Dot + 1)].push_back(Val);
			}
		};

		for (const auto& Imp : ActiveProgram->Imports)
		{
			Idx->ImportsByImporter[Imp.ImporterModulePath].push_back(&Imp);
		}
		for (const auto& Fn : ActiveProgram->Functions)
		{
			AddNameKey(Idx->FreeFunctionsByName, Fn.Name, &Fn);
		}
		if (ActiveNatives)
		{
			for (const auto& Native : *ActiveNatives)
			{
				AddNameKey(Idx->NativesByName, Native.Name, &Native);
			}
		}
		for (const auto& Fn : Module->Functions)
		{
			if (!Fn.bIsMethod || Fn.OwnerTypeIndex >= Module->Types.size()) continue;
			const auto Sep = FindMethodLinkageSeparator(Fn.Name);
			std::string MethodKey = Sep == std::string::npos ? Fn.Name : Fn.Name.substr(Sep + 2);
			const auto Paren = MethodKey.find('(');
			const std::string SimpleMethod = Paren == std::string::npos ? MethodKey : MethodKey.substr(0, Paren);
			auto& H = Idx->TypeMethodDigestBySimpleName[SimpleMethod];
			if (H == 0) H = 14695981039346656037ull;
			HashStr(H, "tm");
			HashStr(H, Module->Types[Fn.OwnerTypeIndex].Name);
			HashStr(H, Fn.Name);
			HashStr(H, Fn.ClosureTypeName);
			HashU64(H, (Fn.bIsConstMethod ? 1u : 0u) | (Fn.bIsVirtual ? 2u : 0u) | (Fn.bDeleted ? 4u : 0u));
			for (const auto Pf : Fn.ParamFlags) HashU64(H, Pf);
		}
		for (std::size_t Slot = 0; Slot < Module->GlobalNames.size(); ++Slot)
		{
			if (Slot < Module->GlobalMetadata.size() && Module->GlobalMetadata[Slot].bLocalStatic) continue;
			AddNameKey(Idx->GlobalsByName, Module->GlobalNames[Slot], Slot);
		}
		for (const auto& Alias : ActiveProgram->TypeAliases)
		{
			Idx->AliasesByName[Alias.Name].push_back(&Alias);
		}
		for (const auto& Enum : Module->Enums)
		{
			AddNameKey(Idx->EnumsByName, Enum.Name, &Enum);
		}

		auto IndexTypeMethods = [&](const auto& TypeDecl, auto& TypeMap)
		{
			AddNameKey(TypeMap, TypeDecl.Name, &TypeDecl);
			for (const auto& Method : TypeDecl.Methods)
			{
				auto& H = Idx->MethodDeclDigestBySimpleName[Method.Name];
				if (H == 0) H = 14695981039346656037ull;
				HashStr(H, "md");
				HashStr(H, TypeDecl.Name);
				HashStr(H, Method.Name);
				HashStr(H, Method.ReturnType);
				HashU64(H, (Method.bIsConst ? 1u : 0u) | (Method.bVirtual ? 2u : 0u) | (Method.bIsStatic ? 4u : 0u) | (Method.bDeleted ? 8u : 0u));
				HashU64(H, Method.Parameters.size());
				for (const auto& P : Method.Parameters)
				{
					HashStr(H, P.TypeName);
					HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) | (P.DefaultValue ? 8u : 0u));
					if (P.DefaultValue)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get()));
					}
				}
				HashDeclMeta(H, Method.DeclMeta);
			}
		};
		for (const auto& S : ActiveProgram->Structs) IndexTypeMethods(S, Idx->StructsByName);
		for (const auto& C : ActiveProgram->Classes) IndexTypeMethods(C, Idx->ClassesByName);
		for (const auto& Iface : ActiveProgram->Interfaces)
		{
			AddNameKey(Idx->InterfacesByName, Iface.Name, &Iface);
			for (const auto& Method : Iface.Methods)
			{
				auto& H = Idx->MethodDeclDigestBySimpleName[Method.Name];
				if (H == 0) H = 14695981039346656037ull;
				HashStr(H, "imd");
				HashStr(H, Iface.Name);
				HashStr(H, Method.Name);
				HashStr(H, Method.ReturnType);
				for (const auto& P : Method.Parameters)
				{
					HashStr(H, P.TypeName);
					if (P.DefaultValue)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get()));
					}
				}
				HashDeclMeta(H, Method.DeclMeta);
			}
		}
		SymbolProofIndex = std::move(Idx);
	}

	std::uint64_t VeroScriptCompiler::ComputeFunctionSymbolProofDigest(
	    const FBlockStmt& Body,
	    const std::string& OwnerModulePath,
	    const std::string& OwnerTypeName) const
	{
		std::uint64_t H = 14695981039346656037ull;
		HashStr(H, OwnerModulePath);
		HashStr(H, OwnerTypeName);
		if (!ActiveProgram || !Module)
		{
			return H;
		}
		EnsureSymbolProofIndex();
		const auto& Idx = *SymbolProofIndex;

		std::set<std::string> Names;
		CollectBodyIdentifiers(Body, Names);
		if (!OwnerTypeName.empty())
		{
			Names.insert(OwnerTypeName);
			if (const auto Sep = OwnerTypeName.rfind('\x1F'); Sep != std::string::npos && Sep + 1 < OwnerTypeName.size())
			{
				Names.insert(OwnerTypeName.substr(Sep + 1));
			}
		}

		// 1. Module imports visible to OwnerModulePath.
		if (const auto It = Idx.ImportsByImporter.find(OwnerModulePath); It != Idx.ImportsByImporter.end())
		{
			for (const FImportDecl* Imp : It->second)
			{
				HashStr(H, "imp");
				HashStr(H, Imp->Path);
				HashStr(H, Imp->ResolvedPath);
				HashU64(H, Imp->bReExport ? 1u : 0u);
			}
		}

		// 2-7. O(1) indexed lookups per referenced identifier in Names (sorted deterministically!).
		std::unordered_set<const void*> SeenPtrs;
		std::unordered_set<std::size_t> SeenSlots;
		for (const std::string& Name : Names)
		{
			if (const auto It = Idx.FreeFunctionsByName.find(Name); It != Idx.FreeFunctionsByName.end())
			{
				for (const FFunctionDecl* Fn : It->second)
				{
					if (!SeenPtrs.insert(Fn).second) continue;
					if (!CanAccessSymbol(Fn->ModulePath, Fn->bExported, OwnerModulePath)) continue;
					HashStr(H, "fn");
					HashStr(H, Fn->ModulePath);
					HashStr(H, Fn->Name);
					HashStr(H, Fn->ReturnType);
					HashU64(H, Fn->bExported ? 1u : 0u);
					HashU64(H, Fn->bConstexpr ? 1u : 0u);
					HashU64(H, Fn->bDeleted ? 1u : 0u);
					HashU64(H, Fn->Parameters.size());
					for (const auto& P : Fn->Parameters)
					{
						HashStr(H, P.TypeName);
						HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) | (P.DefaultValue ? 8u : 0u));
						if (P.DefaultValue)
						{
							HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get()));
						}
					}
					HashDeclMeta(H, Fn->DeclMeta);
					if (Fn->bConstexpr && Fn->Body)
					{
						HashU64(H, ComputeCallableSemanticIdentity(Fn->Body.get()));
					}
				}
			}
			if (const auto It = Idx.NativesByName.find(Name); It != Idx.NativesByName.end())
			{
				for (const FNativeFunction* Native : It->second)
				{
					if (!SeenPtrs.insert(Native).second) continue;
					// ComputeBodyLookupProof must remain strictly pure/read-only (never call
					// CanAccessNativeBinding, which emits diagnostics and mutates module dependencies).
					HashStr(H, "nat");
					HashStr(H, Native->Origin.ProviderId);
					HashStr(H, Native->Origin.ModulePath);
					HashU64(H, Native->Origin.bExported ? 1u : 0u);
					HashStr(H, Native->Name);
					HashStr(H, Native->HostTypeName);
					HashU64(H, static_cast<std::uint64_t>(Native->ReturnType));
					HashStr(H, Native->ReturnHostTypeName);
					HashU64(H, Native->ParamTypes.size());
					for (const auto Pt : Native->ParamTypes) HashU64(H, static_cast<std::uint64_t>(Pt));
					for (const auto Pf : Native->ParamFlags) HashU64(H, Pf);
				}
			}
			if (const auto It = Idx.TypeMethodDigestBySimpleName.find(Name); It != Idx.TypeMethodDigestBySimpleName.end())
			{
				HashStr(H, "tmd");
				HashStr(H, Name);
				HashU64(H, It->second);
			}
			if (const auto It = Idx.MethodDeclDigestBySimpleName.find(Name); It != Idx.MethodDeclDigestBySimpleName.end())
			{
				HashStr(H, "mdd");
				HashStr(H, Name);
				HashU64(H, It->second);
			}
			auto HashTypeMeta = [&](const auto& TypeMap, const std::string_view Tag)
			{
				if (const auto It = TypeMap.find(Name); It != TypeMap.end())
				{
					for (const auto* TD : It->second)
					{
						if (!SeenPtrs.insert(TD).second) continue;
						if (!CanAccessSymbol(TD->ModulePath, TD->bExported, OwnerModulePath)) continue;
						HashStr(H, Tag);
						HashStr(H, TD->ModulePath);
						HashStr(H, TD->Name);
						HashDeclMeta(H, TD->DeclMeta);
						for (const auto& Field : TD->Fields)
						{
							if (!Field.DeclMeta.empty() || !Field.DeclMeta.Annotations.empty() || Names.count(Field.Name) != 0)
							{
								HashStr(H, "fldm");
								HashStr(H, Field.Name);
								HashDeclMeta(H, Field.DeclMeta);
							}
						}
					}
				}
			};
			HashTypeMeta(Idx.StructsByName, "st");
			HashTypeMeta(Idx.ClassesByName, "cl");
			if (const auto It = Idx.InterfacesByName.find(Name); It != Idx.InterfacesByName.end())
			{
				for (const FInterfaceDecl* Iface : It->second)
				{
					if (!SeenPtrs.insert(Iface).second) continue;
					if (!CanAccessSymbol(Iface->ModulePath, Iface->bExported, OwnerModulePath)) continue;
					HashStr(H, "if");
					HashStr(H, Iface->ModulePath);
					HashStr(H, Iface->Name);
					HashDeclMeta(H, Iface->DeclMeta);
				}
			}
			if (const auto It = Idx.GlobalsByName.find(Name); It != Idx.GlobalsByName.end())
			{
				for (const std::size_t Slot : It->second)
				{
					if (!SeenSlots.insert(Slot).second) continue;
					const auto& GName = Module->GlobalNames[Slot];
					const auto& Meta = Slot < Module->GlobalMetadata.size() ? Module->GlobalMetadata[Slot] : FBytecodeGlobalMeta{};
					HashStr(H, "glb");
					HashStr(H, GName);
					if (Slot < Module->GlobalTypeNames.size()) HashStr(H, Module->GlobalTypeNames[Slot]);
					HashU64(H, (Meta.bConst ? 1u : 0u) | (Meta.bConstexpr ? 2u : 0u));
					if (Meta.ConstantValue)
					{
						HashStr(H, Meta.ConstantValue->Type.Name);
						HashU64(H, Meta.ConstantValue->Bits);
					}
				}
			}
			if (const auto It = Idx.AliasesByName.find(Name); It != Idx.AliasesByName.end())
			{
				for (const FTypeAliasDecl* Alias : It->second)
				{
					if (!SeenPtrs.insert(Alias).second) continue;
					if (!CanAccessSymbol(Alias->ModulePath, Alias->bExported, OwnerModulePath)) continue;
					HashStr(H, "alias");
					HashStr(H, Alias->ModulePath);
					HashStr(H, Alias->Name);
					HashStr(H, Alias->TypeName);
				}
			}
			if (const auto It = Idx.EnumsByName.find(Name); It != Idx.EnumsByName.end())
			{
				for (const FBytecodeEnumDesc* Enum : It->second)
				{
					if (!SeenPtrs.insert(Enum).second) continue;
					HashStr(H, "enum");
					HashStr(H, Enum->Name);
					HashU64(H, Enum->Members.size());
					for (const auto& M : Enum->Members)
					{
						HashStr(H, M.Name);
						HashU64(H, static_cast<std::uint64_t>(M.Value));
					}
				}
			}
		}

		return H;
	}

	bool VeroScriptCompiler::TryReplayCachedFunction(
	    const std::uint16_t FunctionIndex,
	    const std::string& Name,
	    const std::string& OwnerModulePath,
	    const std::string& OwnerTypeName,
	    const std::uint16_t OwnerTypeIndex,
	    const FSourceLocation& Location,
	    const FBlockStmt& Body,
	    const std::uint64_t BodySemanticHash,
	    const std::uint64_t HostFingerprint,
	    const std::uint64_t SymbolProofDigest,
	    const bool bIsMethod,
	    const bool bIsVirtual,
	    const bool bIsConstMethod,
	    const bool bConstexpr,
	    const bool bAllowImplicitZeroReturn)
	{
		(void)Body;
		auto* Scope = FCompileEmissionScope::Current;
		if (!Scope || !Scope->Cache || !Module || FunctionIndex >= Module->Functions.size())
		{
			return false;
		}
		const auto Record = Scope->Cache->Find(Name);
		if (!Record)
		{
			return false;
		}
		FAnalysisStage Stage("emit.function.replay");
		++Scope->ReplayAttempts;

		const auto& TargetStub = Module->Functions[FunctionIndex];
		// 1. Validate identity, body hash, signature, location, and host fingerprint.
		if (Record->ModulePath != OwnerModulePath ||
		    Record->ClosureTypeName != TargetStub.ClosureTypeName ||
		    Record->OwnerTypeName != OwnerTypeName ||
		    Record->bIsMethod != bIsMethod ||
		    Record->bIsVirtual != bIsVirtual ||
		    Record->bIsConstMethod != bIsConstMethod ||
		    Record->bConstexpr != bConstexpr ||
		    Record->bAllowImplicitZeroReturn != bAllowImplicitZeroReturn ||
		    Record->BodySemanticHash != BodySemanticHash ||
		    Record->Location.Line != Location.Line ||
		    Record->Location.Column != Location.Column ||
		    Record->Location.FileLabel != Location.FileLabel ||
		    Record->HostFingerprint != HostFingerprint)
		{
			++Scope->Stats.FallbackQuery;
			return false;
		}
		if (Record->SymbolProofDigest != SymbolProofDigest)
		{
			++Scope->Stats.FallbackQuery;
			return false;
		}
		if (bIsMethod && OwnerTypeIndex < Module->Types.size())
		{
			if (ComputeTypeLayoutFingerprint(OwnerTypeIndex) != Record->OwnerLayoutFingerprint)
			{
				++Scope->Stats.FallbackTypeOrLayout;
				return false;
			}
		}

		// 2. Check constexpr budget before applying side effects.
		if (Record->ConstexprWorkConsumed > 0 && ConstantEvaluationState)
		{
			const auto& Lim = ActiveProgram ? ActiveProgram->ConstantEvaluationLimits : ConstantEvaluationLimits;
			if (Lim.MaxWork > 0 && ConstantEvaluationState->Work + Record->ConstexprWorkConsumed > Lim.MaxWork)
			{
				++Scope->Stats.FallbackSideEffect;
				return false;
			}
		}

		// 3. Pre-validate all external Types, Functions, Globals, Natives before mutating Module.
		std::uint16_t MaxTypeIdx = 0;
		for (const auto& T : Record->Types) MaxTypeIdx = std::max(MaxTypeIdx, T.OldIndex);
		std::vector<std::uint16_t> TypeMap(Record->Types.empty() ? 0u : static_cast<std::size_t>(MaxTypeIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& T : Record->Types)
		{
			std::uint16_t NewIdx = BytecodeRemap::InvalidIndex;
			for (std::size_t I = 0; I < Module->Types.size(); ++I)
			{
				if (Module->Types[I].Name == T.TypeName)
				{
					NewIdx = static_cast<std::uint16_t>(I);
					break;
				}
			}
			if (NewIdx == BytecodeRemap::InvalidIndex || ComputeTypeLayoutFingerprint(NewIdx) != T.LayoutFingerprint)
			{
				++Scope->Stats.FallbackTypeOrLayout;
				return false;
			}
			TypeMap[T.OldIndex] = NewIdx;
		}

		std::uint16_t MaxFuncIdx = 0;
		for (const auto& F : Record->Functions) MaxFuncIdx = std::max(MaxFuncIdx, F.OldIndex);
		std::vector<std::uint16_t> FuncMap(Record->Functions.empty() ? 0u : static_cast<std::size_t>(MaxFuncIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& F : Record->Functions)
		{
			if (F.bIsNestedClosure) continue;
			const auto It = Module->FunctionIndices.find(F.LinkageName);
			if (It == Module->FunctionIndices.end() || It->second >= Module->Functions.size())
			{
				++Scope->Stats.FallbackQuery;
				return false;
			}
			const auto& Cur = Module->Functions[It->second];
			if (Cur.ClosureTypeName != F.ClosureTypeName ||
			    Cur.bIsMethod != F.bIsMethod ||
			    Cur.bIsVirtual != F.bIsVirtual ||
			    Cur.bIsConstMethod != F.bIsConstMethod ||
			    Cur.ParamFlags != F.ParamFlags)
			{
				++Scope->Stats.FallbackQuery;
				return false;
			}
			FuncMap[F.OldIndex] = It->second;
		}

		std::uint16_t MaxGlobalIdx = 0;
		for (const auto& G : Record->Globals) MaxGlobalIdx = std::max(MaxGlobalIdx, G.OldIndex);
		std::vector<std::uint16_t> GlobalMap(Record->Globals.empty() ? 0u : static_cast<std::size_t>(MaxGlobalIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& G : Record->Globals)
		{
			if (G.bLocalStatic) continue;
			const auto It = Module->GlobalSlots.find(G.GlobalName);
			if (It == Module->GlobalSlots.end() || It->second >= Module->GlobalNames.size())
			{
				++Scope->Stats.FallbackTypeOrLayout;
				return false;
			}
			const std::string& CurType = It->second < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[It->second] : std::string{};
			const bool bCurConst = It->second < Module->GlobalMetadata.size() ? Module->GlobalMetadata[It->second].bConst : false;
			if (CurType != G.TypeName || bCurConst != G.bConst)
			{
				++Scope->Stats.FallbackTypeOrLayout;
				return false;
			}
			GlobalMap[G.OldIndex] = It->second;
		}

		// Verify all referenced natives still exist with matching full signature in ActiveNatives.
		if (!Record->Natives.empty() && !ActiveNatives)
		{
			++Scope->Stats.FallbackPool;
			return false;
		}
		for (const auto& N : Record->Natives)
		{
			const bool bExists = std::any_of(ActiveNatives->begin(), ActiveNatives->end(),
			    [&](const FNativeFunction& Native)
			    {
				    return Native.Name == N.Reference.Name &&
				        NativeParameterSignature(Native) == N.Reference.Signature &&
				        Native.Origin.ProviderId == N.Reference.ProviderId;
			    });
			if (!bExists)
			{
				++Scope->Stats.FallbackPool;
				return false;
			}
		}

		// 4. Save atomic rollback watermarks before mutating any pool or table.
		const std::size_t SavedStrings = Module->StringPool.size();
		const std::size_t SavedWStrings = Module->WStringPool.size();
		const std::size_t SavedConstants = Module->Constants.size();
		const std::size_t SavedNatives = Module->NativeReferences.size();
		const std::size_t SavedDebugFiles = Module->DebugFiles.size();
		const std::size_t SavedFunctions = Module->Functions.size();
		const std::size_t SavedGlobals = Module->GlobalNames.size();
		const FBytecodeFunction SavedTarget = Module->Functions[FunctionIndex];
		std::vector<std::string> AddedGlobalNames;
		std::vector<std::string> AddedFunctionNames;

		const auto Rollback = [&]()
		{
			Module->StringPool.resize(SavedStrings);
			Module->WStringPool.resize(SavedWStrings);
			Module->Constants.resize(SavedConstants);
			Module->NativeReferences.resize(SavedNatives);
			Module->DebugFiles.resize(SavedDebugFiles);
			Module->Functions.resize(SavedFunctions);
			for (const auto& FnName : AddedFunctionNames)
			{
				Module->FunctionIndices.erase(FnName);
			}
			Module->GlobalNames.resize(SavedGlobals);
			Module->GlobalTypeNames.resize(SavedGlobals);
			Module->GlobalMetadata.resize(SavedGlobals);
			for (const auto& GName : AddedGlobalNames)
			{
				Module->GlobalSlots.erase(GName);
				GlobalVarTypes.erase(GName);
				GlobalVarConsts.erase(GName);
			}
			Module->Functions[FunctionIndex] = SavedTarget;
			++Scope->Stats.FallbackRollback;
		};

		// 5. Populate relocated pools and side effects.
		BytecodeRemap::FIndexMaps Maps;
		Maps.Types = std::move(TypeMap);
		Maps.Functions = std::move(FuncMap);
		Maps.Globals = std::move(GlobalMap);

		std::uint16_t MaxStrIdx = 0;
		for (const auto& [OldIdx, _] : Record->Strings) MaxStrIdx = std::max(MaxStrIdx, OldIdx);
		Maps.Strings.assign(Record->Strings.empty() ? 0u : static_cast<std::size_t>(MaxStrIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& [OldIdx, Val] : Record->Strings)
		{
			const std::uint16_t NewIdx = AddString(Val);
			if (HasError()) { Rollback(); return false; }
			Maps.Strings[OldIdx] = NewIdx;
		}

		std::uint16_t MaxWStrIdx = 0;
		for (const auto& [OldIdx, _] : Record->WStrings) MaxWStrIdx = std::max(MaxWStrIdx, OldIdx);
		Maps.WStrings.assign(Record->WStrings.empty() ? 0u : static_cast<std::size_t>(MaxWStrIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& [OldIdx, Val] : Record->WStrings)
		{
			const std::uint16_t NewIdx = AddWString(Val);
			if (HasError()) { Rollback(); return false; }
			Maps.WStrings[OldIdx] = NewIdx;
		}

		std::uint16_t MaxConstIdx = 0;
		for (const auto& C : Record->Constants) MaxConstIdx = std::max(MaxConstIdx, C.OldIndex);
		Maps.Constants.assign(Record->Constants.empty() ? 0u : static_cast<std::size_t>(MaxConstIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& C : Record->Constants)
		{
			FBytecodeConstant Relocated = C.Constant;
			if (Relocated.Kind == EConstantKind::Str)
			{
				if (Relocated.StringIndex >= Maps.Strings.size() || Maps.Strings[Relocated.StringIndex] == BytecodeRemap::InvalidIndex)
				{
					Rollback();
					return false;
				}
				Relocated.StringIndex = Maps.Strings[Relocated.StringIndex];
			}
			else if (Relocated.Kind == EConstantKind::WStr)
			{
				if (Relocated.StringIndex >= Maps.WStrings.size() || Maps.WStrings[Relocated.StringIndex] == BytecodeRemap::InvalidIndex)
				{
					Rollback();
					return false;
				}
				Relocated.StringIndex = Maps.WStrings[Relocated.StringIndex];
			}
			const std::uint16_t NewIdx = AddConstant(Relocated);
			if (HasError()) { Rollback(); return false; }
			Maps.Constants[C.OldIndex] = NewIdx;
		}

		std::uint16_t MaxNativeIdx = 0;
		for (const auto& N : Record->Natives) MaxNativeIdx = std::max(MaxNativeIdx, N.OldIndex);
		Maps.Natives.assign(Record->Natives.empty() ? 0u : static_cast<std::size_t>(MaxNativeIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& N : Record->Natives)
		{
			std::uint16_t NewIdx = BytecodeRemap::InvalidIndex;
			for (std::size_t I = 0; I < Module->NativeReferences.size(); ++I)
			{
				if (EqualNativeRef(Module->NativeReferences[I], N.Reference))
				{
					NewIdx = static_cast<std::uint16_t>(I);
					break;
				}
			}
			if (NewIdx == BytecodeRemap::InvalidIndex)
			{
				if (Module->NativeReferences.size() >= std::numeric_limits<std::uint16_t>::max())
				{
					Rollback();
					return false;
				}
				NewIdx = static_cast<std::uint16_t>(Module->NativeReferences.size());
				Module->NativeReferences.push_back(N.Reference);
			}
			Maps.Natives[N.OldIndex] = NewIdx;
		}

		std::uint16_t MaxDbgIdx = 0;
		for (const auto& [OldIdx, _] : Record->DebugFiles) MaxDbgIdx = std::max(MaxDbgIdx, OldIdx);
		Maps.DebugFiles.assign(Record->DebugFiles.empty() ? 0u : static_cast<std::size_t>(MaxDbgIdx) + 1u, BytecodeRemap::InvalidIndex);
		for (const auto& [OldIdx, FilePath] : Record->DebugFiles)
		{
			if (Module->DebugFiles.empty())
			{
				Module->DebugFiles.emplace_back();
			}
			std::uint16_t NewIdx = BytecodeRemap::InvalidIndex;
			for (std::size_t I = 0; I < Module->DebugFiles.size(); ++I)
			{
				if (Module->DebugFiles[I] == FilePath)
				{
					NewIdx = static_cast<std::uint16_t>(I);
					break;
				}
			}
			if (NewIdx == BytecodeRemap::InvalidIndex)
			{
				NewIdx = static_cast<std::uint16_t>(Module->DebugFiles.size());
				Module->DebugFiles.push_back(FilePath);
			}
			Maps.DebugFiles[OldIdx] = NewIdx;
		}

		// Replay local static globals in exact original order.
		std::size_t SideEffectsReplayed = 0;
		for (const auto& LS : Record->LocalStatics)
		{
			if (Module->GlobalSlots.count(LS.GlobalName) != 0)
			{
				Rollback();
				return false;
			}
			const std::uint16_t NewSlot = AddGlobal(LS.GlobalName);
			if (HasError()) { Rollback(); return false; }
			AddedGlobalNames.push_back(LS.GlobalName);
			Module->GlobalTypeNames[NewSlot] = LS.TypeName;
			Module->GlobalMetadata[NewSlot] = LS.Metadata;
			GlobalVarTypes[LS.GlobalName] = LS.TypeName;
			if (LS.Metadata.bConst)
			{
				GlobalVarConsts.insert(LS.GlobalName);
			}
			if (LS.OldSlot >= Maps.Globals.size())
			{
				Maps.Globals.resize(static_cast<std::size_t>(LS.OldSlot) + 1u, BytecodeRemap::InvalidIndex);
			}
			Maps.Globals[LS.OldSlot] = NewSlot;
			++SideEffectsReplayed;
		}

		// Replay nested closure functions in exact original order.
		for (const auto& Closure : Record->NestedClosures)
		{
			if (Module->Functions.size() >= std::numeric_limits<std::uint16_t>::max() ||
			    Module->FunctionIndices.count(Closure.Function.Name) != 0)
			{
				Rollback();
				return false;
			}
			const std::uint16_t NewFnIdx = static_cast<std::uint16_t>(Module->Functions.size());
			Module->Functions.push_back(Closure.Function);
			Module->FunctionIndices.emplace(Closure.Function.Name, NewFnIdx);
			AddedFunctionNames.push_back(Closure.Function.Name);
			if (Closure.OldIndex >= Maps.Functions.size())
			{
				Maps.Functions.resize(static_cast<std::size_t>(Closure.OldIndex) + 1u, BytecodeRemap::InvalidIndex);
			}
			Maps.Functions[Closure.OldIndex] = NewFnIdx;
			++SideEffectsReplayed;
		}

		// Test-only injected mid-batch fault to verify atomic rollback.
		if (FCompileEmissionFaultScope::ActiveFailAtReplayOrdinal != 0 &&
		    Scope->ReplayAttempts == FCompileEmissionFaultScope::ActiveFailAtReplayOrdinal)
		{
			Rollback();
			return false;
		}

		// 6. Remap function bytecode, nested closure bytecode, debug lines, and local static slots.
		std::size_t RelocatedCount = 0;
		std::string RemapError;
		const auto RemapDebugAndStatics = [&](FBytecodeFunction& Fn) -> bool
		{
			for (auto& Dbg : Fn.DebugLines)
			{
				if (Dbg.Line == 0) continue;
				if (Dbg.FileIndex >= Maps.DebugFiles.size() || Maps.DebugFiles[Dbg.FileIndex] == BytecodeRemap::InvalidIndex)
				{
					return false;
				}
				if (Maps.DebugFiles[Dbg.FileIndex] != Dbg.FileIndex) ++RelocatedCount;
				Dbg.FileIndex = Maps.DebugFiles[Dbg.FileIndex];
			}
			for (auto& Init : Fn.LocalStaticInitializers)
			{
				if (Init.GlobalSlot >= Maps.Globals.size() || Maps.Globals[Init.GlobalSlot] == BytecodeRemap::InvalidIndex)
				{
					return false;
				}
				if (Maps.Globals[Init.GlobalSlot] != Init.GlobalSlot) ++RelocatedCount;
				Init.GlobalSlot = Maps.Globals[Init.GlobalSlot];
			}
			return true;
		};

		FBytecodeFunction Candidate = Record->Function;
		Candidate.OwnerTypeIndex = OwnerTypeIndex;
		Candidate.Location = Location;
		Candidate.DeclMeta = TargetStub.DeclMeta;
		Candidate.TemplateInstance = TargetStub.TemplateInstance;
		Candidate.Access = TargetStub.Access;
		Candidate.bPackageExported = TargetStub.bPackageExported;
		if (!BytecodeRemap::RemapCode(Candidate.Code, Maps, RemapError, &RelocatedCount) ||
		    !RemapDebugAndStatics(Candidate))
		{
			Rollback();
			return false;
		}
		for (const auto& Closure : Record->NestedClosures)
		{
			const std::uint16_t NewFnIdx = Maps.Functions[Closure.OldIndex];
			auto& RelocatedClosure = Module->Functions[NewFnIdx];
			if (!BytecodeRemap::RemapCode(RelocatedClosure.Code, Maps, RemapError, &RelocatedCount) ||
			    !RemapDebugAndStatics(RelocatedClosure))
			{
				Rollback();
				return false;
			}
		}

		// 7. Commit atomically.
		Module->Functions[FunctionIndex] = std::move(Candidate);
		if (Record->ConstexprWorkConsumed > 0 && ConstantEvaluationState)
		{
			ConstantEvaluationState->Work += Record->ConstexprWorkConsumed;
		}
		++Scope->Stats.ReusedFunctions;
		Scope->Stats.RelocatedIndices += RelocatedCount;
		Scope->Stats.ReplayedSideEffects += SideEffectsReplayed;
		return true;
	}

	void VeroScriptCompiler::CaptureRelocatableFunctionRecord(
	    const std::uint16_t FunctionIndex,
	    const std::string& OwnerModulePath,
	    const std::string& OwnerTypeName,
	    const std::uint16_t OwnerTypeIndex,
	    const FSourceLocation& Location,
	    const std::uint64_t BodySemanticHash,
	    const std::uint64_t HostFingerprint,
	    const std::uint64_t SymbolProofDigest,
	    const bool bIsMethod,
	    const bool bIsVirtual,
	    const bool bIsConstMethod,
	    const bool bConstexpr,
	    const bool bAllowImplicitZeroReturn,
	    const std::size_t FunctionsBefore,
	    const std::size_t GlobalsBefore,
	    const std::size_t ConstantsBefore,
	    const std::uint64_t ConstexprWorkConsumed)
	{
		auto* Scope = FCompileEmissionScope::Current;
		if (!Scope || !Scope->Cache || !Module || FunctionIndex >= Module->Functions.size())
		{
			return;
		}
		// Verify all new functions are nested closures and all new globals are local statics.
		std::unordered_set<std::uint16_t> NestedClosureIndices;
		for (std::size_t I = FunctionsBefore; I < Module->Functions.size(); ++I)
		{
			if (I == FunctionIndex) continue;
			const auto& NewFn = Module->Functions[I];
			if (NewFn.Name.rfind("$L", 0) != 0)
			{
				++Scope->Stats.FallbackSideEffect;
				return;
			}
			NestedClosureIndices.insert(static_cast<std::uint16_t>(I));
		}
		std::unordered_set<std::uint16_t> LocalStaticSlots;
		for (std::size_t I = GlobalsBefore; I < Module->GlobalNames.size(); ++I)
		{
			if (I >= Module->GlobalMetadata.size() || !Module->GlobalMetadata[I].bLocalStatic)
			{
				++Scope->Stats.FallbackSideEffect;
				return;
			}
			LocalStaticSlots.insert(static_cast<std::uint16_t>(I));
		}

		auto Record = std::make_shared<FRelocatableFunctionRecord>();
		const auto& Fn = Module->Functions[FunctionIndex];
		Record->LinkageName = Fn.Name;
		Record->ModulePath = OwnerModulePath;
		Record->ClosureTypeName = Fn.ClosureTypeName;
		Record->OwnerTypeName = OwnerTypeName;
		Record->Location = Location;
		Record->BodySemanticHash = BodySemanticHash;
		Record->HostFingerprint = HostFingerprint;
		Record->SymbolProofDigest = SymbolProofDigest;
		Record->OwnerLayoutFingerprint = (bIsMethod && OwnerTypeIndex < Module->Types.size())
		    ? ComputeTypeLayoutFingerprint(OwnerTypeIndex)
		    : 0u;
		Record->ConstexprWorkConsumed = ConstexprWorkConsumed;
		Record->bIsMethod = bIsMethod;
		Record->bIsVirtual = bIsVirtual;
		Record->bIsConstMethod = bIsConstMethod;
		Record->bConstexpr = bConstexpr;
		Record->bReturnsVoid = Fn.bReturnsVoid;
		Record->bReturnsRef = Fn.bReturnsRef;
		Record->bAllowImplicitZeroReturn = bAllowImplicitZeroReturn;
		Record->Function = Fn;

		std::set<std::uint16_t> Strings, Constants, Types, Functions, Globals, Natives, DebugFiles;
		const auto ScanFunction = [&](const FBytecodeFunction& Target)
		{
			CollectCodeReferences(Target.Code, Strings, Constants, Types, Functions, Globals, Natives);
			for (const auto& Dbg : Target.DebugLines)
			{
				if (Dbg.Line != 0) DebugFiles.insert(Dbg.FileIndex);
			}
			for (const auto& Init : Target.LocalStaticInitializers)
			{
				Globals.insert(Init.GlobalSlot);
			}
		};
		ScanFunction(Fn);

		for (std::size_t I = FunctionsBefore; I < Module->Functions.size(); ++I)
		{
			if (I == FunctionIndex) continue;
			const auto Idx = static_cast<std::uint16_t>(I);
			Record->NestedClosures.push_back({Idx, Module->Functions[I]});
			ScanFunction(Module->Functions[I]);
		}
		for (std::size_t I = GlobalsBefore; I < Module->GlobalNames.size(); ++I)
		{
			const auto Slot = static_cast<std::uint16_t>(I);
			Record->LocalStatics.push_back({Slot, Module->GlobalNames[I],
			    I < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[I] : std::string{},
			    Module->GlobalMetadata[I]});
		}

		std::set<std::uint16_t> WStrings;
		for (std::size_t CIdx = ConstantsBefore; CIdx < Module->Constants.size(); ++CIdx)
		{
			Constants.insert(static_cast<std::uint16_t>(CIdx));
		}
		for (const auto Idx : Constants)
		{
			if (Idx >= Module->Constants.size()) return;
			FRelocatableFunctionRecord::FConstantEntry Entry;
			Entry.OldIndex = Idx;
			Entry.Constant = Module->Constants[Idx];
			if (Entry.Constant.Kind == EConstantKind::Str)
			{
				if (Entry.Constant.StringIndex >= Module->StringPool.size()) return;
				Entry.StrValue = Module->StringPool[Entry.Constant.StringIndex];
				Strings.insert(Entry.Constant.StringIndex);
			}
			else if (Entry.Constant.Kind == EConstantKind::WStr)
			{
				if (Entry.Constant.StringIndex >= Module->WStringPool.size()) return;
				Entry.WStrValue = Module->WStringPool[Entry.Constant.StringIndex];
				WStrings.insert(Entry.Constant.StringIndex);
			}
			Record->Constants.push_back(std::move(Entry));
		}
		for (const auto Idx : Strings)
		{
			if (Idx >= Module->StringPool.size()) return;
			Record->Strings.emplace_back(Idx, Module->StringPool[Idx]);
		}
		for (const auto Idx : WStrings)
		{
			if (Idx >= Module->WStringPool.size()) return;
			Record->WStrings.emplace_back(Idx, Module->WStringPool[Idx]);
		}
		for (const auto Idx : Types)
		{
			if (Idx >= Module->Types.size()) return;
			Record->Types.push_back({Idx, Module->Types[Idx].Name, ComputeTypeLayoutFingerprint(Idx)});
		}
		for (const auto Idx : Functions)
		{
			if (Idx >= Module->Functions.size()) return;
			const auto& RefFn = Module->Functions[Idx];
			Record->Functions.push_back({Idx, RefFn.Name, RefFn.ClosureTypeName, RefFn.ParamFlags,
			    RefFn.bIsMethod, RefFn.bIsVirtual, RefFn.bIsConstMethod, NestedClosureIndices.count(Idx) != 0});
		}
		for (const auto Idx : Globals)
		{
			if (Idx >= Module->GlobalNames.size()) return;
			const bool bConst = Idx < Module->GlobalMetadata.size() ? Module->GlobalMetadata[Idx].bConst : false;
			Record->Globals.push_back({Idx, Module->GlobalNames[Idx],
			    Idx < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[Idx] : std::string{},
			    bConst, LocalStaticSlots.count(Idx) != 0});
		}
		for (const auto Idx : Natives)
		{
			if (Idx >= Module->NativeReferences.size()) return;
			Record->Natives.push_back({Idx, Module->NativeReferences[Idx]});
		}
		for (const auto Idx : DebugFiles)
		{
			if (Idx >= Module->DebugFiles.size()) return;
			Record->DebugFiles.emplace_back(Idx, Module->DebugFiles[Idx]);
		}

		Record->Weight = sizeof(FRelocatableFunctionRecord) + Fn.Code.size() +
		    Fn.DebugLines.size() * sizeof(FDebugLine) +
		    Fn.LocalDebugInfos.size() * sizeof(FBytecodeFunction::FLocalDebugInfo) +
		    Record->Strings.size() * 64 + Record->Constants.size() * 48 +
		    Record->NestedClosures.size() * 256;
		Scope->PendingRecords.push_back(std::move(Record));
	}
}
