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
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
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

		bool IsPrimitiveOrKeyword(const std::string_view S)
		{
			return S.empty() || S == "int" || S == "float" || S == "double" || S == "bool" ||
			    S == "void" || S == "string" || S == "wstring" || S == "char" || S == "auto" ||
			    S == "const" || S == "ref" || S == "int8" || S == "uint8" || S == "int16" ||
			    S == "uint16" || S == "int32" || S == "uint32" || S == "int64" || S == "uint64" ||
			    S == "float32" || S == "float64" || S == "cast" || S == "sizeof" || S == "len" ||
			    S == "true" || S == "false" || S == "null" || S == "this" || S == "super" ||
			    S == "fn" || S == "shared" || S == "weak" || S == "optional" || S == "variant";
		}

		void RecordNameVariants(const std::string_view Raw, std::set<std::string>& OutNames)
		{
			if (Raw.empty()) return;
			const auto AddOne = [&](const std::string_view S)
			{
				if (S.empty() || IsPrimitiveOrKeyword(S)) return;
				OutNames.emplace(S);
				if (const auto Sep = S.rfind('\x1F'); Sep != std::string_view::npos && Sep + 1 < S.size())
				{
					const auto Sub = S.substr(Sep + 1);
					if (!IsPrimitiveOrKeyword(Sub)) OutNames.emplace(Sub);
				}
				if (const auto Dot = S.rfind('.'); Dot != std::string_view::npos && Dot + 1 < S.size())
				{
					const auto Sub = S.substr(Dot + 1);
					if (!IsPrimitiveOrKeyword(Sub)) OutNames.emplace(Sub);
				}
				if (const auto Colon = S.rfind("::"); Colon != std::string_view::npos && Colon + 2 < S.size())
				{
					const auto Sub = S.substr(Colon + 2);
					if (!IsPrimitiveOrKeyword(Sub)) OutNames.emplace(Sub);
				}
			};
			AddOne(Raw);
			// Extract identifier / qualified-name tokens from compound type/dimension strings
			// such as `int[A()]`, `Item<int>`, `const Box&`, `int[cast<int>(Num::Value)]`.
			const auto IsIdentPart = [](const unsigned char C)
			{
				return C >= 128 || (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') ||
				    (C >= '0' && C <= '9') || C == '_' || C == '\x1F';
			};
			for (std::size_t I = 0; I < Raw.size();)
			{
				if (!IsIdentPart(static_cast<unsigned char>(Raw[I])) ||
				    (Raw[I] >= '0' && Raw[I] <= '9'))
				{
					++I;
					continue;
				}
				const std::size_t Start = I;
				while (I < Raw.size())
				{
					if (IsIdentPart(static_cast<unsigned char>(Raw[I])))
					{
						++I;
					}
					else if (Raw[I] == '.' && I + 1 < Raw.size() && IsIdentPart(static_cast<unsigned char>(Raw[I + 1])))
					{
						AddOne(Raw.substr(Start, I - Start));
						++I;
					}
					else if (Raw[I] == ':' && I + 2 < Raw.size() && Raw[I + 1] == ':' &&
					    IsIdentPart(static_cast<unsigned char>(Raw[I + 2])))
					{
						AddOne(Raw.substr(Start, I - Start));
						I += 2;
					}
					else
					{
						break;
					}
				}
				AddOne(Raw.substr(Start, I - Start));
			}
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

		void CollectExprNodeIdentifiers(const FExpr& E, std::set<std::string>& OutNames)
		{
			switch (E.Kind)
			{
			case EExprKind::Identifier:
			{
				const auto& Id = static_cast<const FIdentifierExpr&>(E);
				RecordNameVariants(Id.Name, OutNames);
				for (const auto& Ta : Id.TypeArgs) RecordNameVariants(Ta, OutNames);
				break;
			}
			case EExprKind::Call:
			{
				const auto& Call = static_cast<const FCallExpr&>(E);
				RecordNameVariants(Call.Callee, OutNames);
				for (const auto& Ta : Call.TypeArgs) RecordNameVariants(Ta, OutNames);
				for (const auto& Arg : Call.Arguments)
				{
					if (Arg && Arg->Kind == EExprKind::StringLiteral)
					{
						RecordNameVariants(static_cast<const FStringLiteralExpr&>(*Arg).Value, OutNames);
					}
				}
				break;
			}
			case EExprKind::MethodCall:
			{
				const auto& Call = static_cast<const FMethodCallExpr&>(E);
				RecordNameVariants(Call.Method, OutNames);
				for (const auto& Ta : Call.TypeArgs) RecordNameVariants(Ta, OutNames);
				break;
			}
			case EExprKind::MemberAccess:
			{
				const auto& Mem = static_cast<const FMemberAccessExpr&>(E);
				RecordNameVariants(Mem.Member, OutNames);
				for (const auto& Ta : Mem.TypeArgs) RecordNameVariants(Ta, OutNames);
				break;
			}
			case EExprKind::ArrayInit:
				RecordNameVariants(static_cast<const FArrayInitExpr&>(E).TypeName, OutNames);
				break;
			case EExprKind::MapInit:
				RecordNameVariants(static_cast<const FMapInitExpr&>(E).TypeName, OutNames);
				break;
			case EExprKind::Lambda:
			{
				const auto& L = static_cast<const FLambdaExpr&>(E);
				RecordNameVariants(L.ReturnType, OutNames);
				for (const auto& P : L.Parameters) RecordNameVariants(P.TypeName, OutNames);
				break;
			}
			case EExprKind::Requires:
			{
				const auto& R = static_cast<const FRequiresExpr&>(E);
				for (const auto& P : R.Parameters) RecordNameVariants(P.TypeName, OutNames);
				for (const auto& Item : R.Items)
				{
					if (Item.bHasResultType) RecordNameVariants(Item.ExpectedResultType, OutNames);
				}
				break;
			}
			default:
				break;
			}
		}

		void CollectStmtNodeIdentifiers(const FStmt& S, std::set<std::string>& OutNames)
		{
			switch (S.Kind)
			{
			case EStmtKind::VarDecl:
				RecordNameVariants(static_cast<const FVarDeclStmt&>(S).TypeName, OutNames);
				break;
			case EStmtKind::TypeAlias:
				RecordNameVariants(static_cast<const FTypeAliasStmt&>(S).TypeName, OutNames);
				break;
			case EStmtKind::Try:
				for (const auto& C : static_cast<const FTryStmt&>(S).Catches)
				{
					RecordNameVariants(C.TypeName, OutNames);
				}
				break;
			case EStmtKind::ForEach:
			{
				const auto& Fe = static_cast<const FForEachStmt&>(S);
				RecordNameVariants(Fe.ElementTypeName, OutNames);
				RecordNameVariants(Fe.KeyTypeName, OutNames);
				break;
			}
			default:
				break;
			}
		}

		void CollectBodyIdentifiers(const FBlockStmt& Body, std::set<std::string>& OutNames)
		{
			VisitBlockNodes(Body,
			    [&](const FExpr& E) { CollectExprNodeIdentifiers(E, OutNames); },
			    [&](const FStmt& S) { CollectStmtNodeIdentifiers(S, OutNames); });
		}

		void CollectExpressionIdentifiers(const FExpr& Expr, std::set<std::string>& OutNames)
		{
			VisitExpressionNodes(Expr,
			    [&](const FExpr& E) { CollectExprNodeIdentifiers(E, OutNames); },
			    [&](const FStmt& S) { CollectStmtNodeIdentifiers(S, OutNames); });
		}

		std::uint64_t ComputeRelativeLocationDigest(
		    const FBlockStmt& Body,
		    const FSourceLocation& Origin,
		    bool& OutAllowShift)
		{
			std::uint64_t H = 14695981039346656037ull;
			OutAllowShift = (Origin.Line > 0);
			const auto RecordLoc = [&](const FSourceLocation& Loc)
			{
				if (Loc.Line == 0)
				{
					HashU64(H, 0u);
					return;
				}
				const bool bSameFile = (Loc.FileLabel == Origin.FileLabel);
				if (!bSameFile || Origin.Line == 0 || Loc.Line < Origin.Line ||
				    (Loc.Line == Origin.Line && Loc.Column < Origin.Column))
				{
					OutAllowShift = false;
					HashU64(H, 1u);
					HashStr(H, Loc.FileLabel);
					HashU64(H, Loc.Line);
					HashU64(H, Loc.Column);
					return;
				}
				const std::uint32_t RelLine = Loc.Line - Origin.Line;
				const std::uint32_t RelCol = (Loc.Line == Origin.Line) ? (Loc.Column - Origin.Column) : Loc.Column;
				HashU64(H, 2u);
				HashU64(H, RelLine);
				HashU64(H, RelCol);
			};
			RecordLoc(Body.Location);
			VisitBlockNodes(Body,
			    [&](const FExpr& E)
			    {
				    RecordLoc(E.Location);
			    },
			    [&](const FStmt& S)
			    {
				    RecordLoc(S.Location);
			    });
			return H == 0 ? 1u : H;
		}
	}

	struct VeroScriptCompiler::FSymbolProofIndex
	{
		std::unordered_map<std::string, std::vector<const FImportDecl*>> ImportsByImporter;
		std::unordered_map<std::string, std::vector<const FUsingNamespaceDecl*>> UsingNamespacesByModule;
		std::unordered_map<std::string, std::vector<const FFunctionDecl*>> FreeFunctionsByName;
		std::unordered_map<std::string, std::vector<const FNativeFunction*>> NativesByName;
		std::unordered_map<std::string, std::uint64_t> TypeMethodDigestBySimpleName;
		std::unordered_map<std::string, std::vector<std::size_t>> GlobalsByName;
		std::unordered_map<std::string, std::vector<const FVarDeclStmt*>> TopLevelVarDeclsByName;
		std::unordered_map<std::string, std::vector<const FTypeAliasDecl*>> AliasesByName;
		std::unordered_map<std::string, std::vector<const FConceptDecl*>> ConceptsByName;
		std::unordered_map<std::string, std::vector<const FBytecodeEnumDesc*>> EnumsByName;
		std::unordered_map<std::string, std::vector<const FStructDecl*>> StructsByName;
		std::unordered_map<std::string, std::vector<const FClassDecl*>> ClassesByName;
		std::unordered_map<std::string, std::vector<const FInterfaceDecl*>> InterfacesByName;
		std::unordered_map<std::string, std::vector<std::uint16_t>> ModuleTypesByName;
		std::unordered_map<std::string, std::vector<const FHostTypeDesc*>> HostTypesByName;
		std::unordered_map<std::string, std::vector<const FHostTypeAliasDesc*>> HostAliasesByName;
		std::unordered_map<std::string, std::uint64_t> MethodDeclDigestBySimpleName;

		// INC-06: pre-indexed layout fingerprints, exact type lookup, and native descriptor lookup.
		const FBytecodeModule* IndexedModule = nullptr;
		std::size_t IndexedTypeCount = 0;
		std::size_t IndexedFunctionCount = 0;
		const std::vector<FNativeFunction>* IndexedActiveNatives = nullptr;
		std::size_t IndexedActiveNativeCount = 0;
		std::unordered_map<std::string, std::uint16_t> ExactTypeIndexByName;
		std::unordered_map<std::string, std::vector<FBytecodeNativeReference>> ActiveNativeRefsByName;
		std::vector<std::uint64_t> TypeLayoutFingerprints;
	};

	std::uint64_t VeroScriptCompiler::ComputeTypeLayoutFingerprint(const std::uint16_t TypeIndex) const
	{
		if (!Module || TypeIndex >= Module->Types.size())
		{
			return 0;
		}
		if (SymbolProofIndex &&
		    SymbolProofIndex->IndexedModule == Module.get() &&
		    SymbolProofIndex->IndexedTypeCount == Module->Types.size() &&
		    SymbolProofIndex->IndexedFunctionCount == Module->Functions.size() &&
		    TypeIndex < SymbolProofIndex->TypeLayoutFingerprints.size())
		{
			return SymbolProofIndex->TypeLayoutFingerprints[TypeIndex];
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
		// INC-05: Rely on per-function SymbolProofDigest & DescribeNativeFunction checks rather
		// than coarse global ActiveBindings revision / ActiveNatives count invalidation.
		HashU64(H, bEmitCoroutineBytecode ? 1u : 0u);
		const auto& Lim = ActiveProgram ? ActiveProgram->ConstantEvaluationLimits : ConstantEvaluationLimits;
		HashU64(H, Lim.MaxWork);
		HashU64(H, Lim.MaxCallDepth);
		HashU64(H, Lim.MaxExpressionDepth);
		HashU64(H, Lim.MaxMemoryBytes);
		HashU64(H, Lim.MaxCacheBytes);
		return H;
	}

	void VeroScriptCompiler::EnsureSymbolProofIndex() const
	{
		if (SymbolProofIndex || !ActiveProgram || !Module)
		{
			return;
		}
		auto Idx = std::make_shared<FSymbolProofIndex>();
		auto AddNameKey = [](auto& Map, const std::string& Full, const auto& Val)
		{
			const auto InsertKey = [&](const std::string& Key)
			{
				if (!Key.empty()) Map[Key].push_back(Val);
			};
			InsertKey(Full);
			const auto Angle = Full.find('<');
			const std::string Base = Angle == std::string::npos ? Full : Full.substr(0, Angle);
			if (Base != Full) InsertKey(Base);
			if (const auto Sep = Base.rfind('\x1F'); Sep != std::string::npos && Sep + 1 < Base.size())
			{
				const std::string Sub = Base.substr(Sep + 1);
				InsertKey(Sub);
				if (const auto Dot = Sub.rfind('.'); Dot != std::string::npos && Dot + 1 < Sub.size())
				{
					InsertKey(Sub.substr(Dot + 1));
				}
				if (const auto Colon = Sub.rfind("::"); Colon != std::string::npos && Colon + 2 < Sub.size())
				{
					InsertKey(Sub.substr(Colon + 2));
				}
			}
			else
			{
				if (const auto Dot = Base.rfind('.'); Dot != std::string::npos && Dot + 1 < Base.size())
				{
					InsertKey(Base.substr(Dot + 1));
				}
				if (const auto Colon = Base.rfind("::"); Colon != std::string::npos && Colon + 2 < Base.size())
				{
					InsertKey(Base.substr(Colon + 2));
				}
			}
		};

		for (const auto& Imp : ActiveProgram->Imports)
		{
			Idx->ImportsByImporter[Imp.ImporterModulePath].push_back(&Imp);
		}
		for (const auto& UsingNs : ActiveProgram->UsingNamespaces)
		{
			Idx->UsingNamespacesByModule[UsingNs.ModulePath].push_back(&UsingNs);
		}
		for (const auto& Fn : ActiveProgram->Functions)
		{
			AddNameKey(Idx->FreeFunctionsByName, Fn.Name, &Fn);
		}
		for (const auto& Concept : ActiveProgram->Concepts)
		{
			AddNameKey(Idx->ConceptsByName, Concept.Name, &Concept);
		}
		if (ActiveNatives)
		{
			for (const auto& Native : *ActiveNatives)
			{
				AddNameKey(Idx->NativesByName, Native.Name, &Native);
			}
		}
		if (ActiveBindings)
		{
			for (const auto& HT : ActiveBindings->GetTypes())
			{
				AddNameKey(Idx->HostTypesByName, HT.Name, &HT);
			}
			for (const auto& HA : ActiveBindings->GetTypeAliases())
			{
				AddNameKey(Idx->HostAliasesByName, HA.Name, &HA);
			}
		}
		for (std::size_t I = 0; I < Module->Types.size(); ++I)
		{
			AddNameKey(Idx->ModuleTypesByName, Module->Types[I].Name, static_cast<std::uint16_t>(I));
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
			HashU64(H, (Fn.bIsConstMethod ? 1u : 0u) | (Fn.bIsVirtual ? 2u : 0u) | (Fn.bDeleted ? 4u : 0u) |
			    (static_cast<std::uint64_t>(Fn.Access) << 4u));
			for (const auto Pf : Fn.ParamFlags) HashU64(H, Pf);
		}
		for (std::size_t Slot = 0; Slot < Module->GlobalNames.size(); ++Slot)
		{
			if (Slot < Module->GlobalMetadata.size() && Module->GlobalMetadata[Slot].bLocalStatic) continue;
			AddNameKey(Idx->GlobalsByName, Module->GlobalNames[Slot], Slot);
		}
		for (const auto& Stmt : ActiveProgram->TopLevelStatements)
		{
			if (!Stmt) continue;
			if (Stmt->Kind == EStmtKind::VarDecl)
			{
				const auto& Var = static_cast<const FVarDeclStmt&>(*Stmt);
				AddNameKey(Idx->TopLevelVarDeclsByName, Var.Name, &Var);
			}
			else if (Stmt->Kind == EStmtKind::VarDeclGroup)
			{
				const auto& Grp = static_cast<const FVarDeclGroupStmt&>(*Stmt);
				for (const auto& Var : Grp.Declarations)
				{
					if (Var) AddNameKey(Idx->TopLevelVarDeclsByName, Var->Name, Var.get());
				}
			}
		}
		for (const auto& Alias : ActiveProgram->TypeAliases)
		{
			AddNameKey(Idx->AliasesByName, Alias.Name, &Alias);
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
				HashU64(H, static_cast<std::uint64_t>(Method.Access));
				HashU64(H, (Method.bIsConst ? 1u : 0u) | (Method.bVirtual ? 2u : 0u) | (Method.bIsStatic ? 4u : 0u) |
				    (Method.bDeleted ? 8u : 0u) | (Method.bPureVirtual ? 16u : 0u) | (Method.bConstexpr ? 32u : 0u));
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
				if (Method.bConstexpr && Method.Body)
				{
					HashU64(H, ComputeCallableSemanticIdentity(Method.Body.get()));
				}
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

		// INC-06: Precompute exact type lookup, native descriptors, and O(T + F) type layout fingerprints.
		Idx->IndexedModule = Module.get();
		Idx->IndexedTypeCount = Module->Types.size();
		Idx->IndexedFunctionCount = Module->Functions.size();
		Idx->ExactTypeIndexByName.reserve(Module->Types.size());
		for (std::size_t I = 0; I < Module->Types.size(); ++I)
		{
			Idx->ExactTypeIndexByName.emplace(Module->Types[I].Name, static_cast<std::uint16_t>(I));
		}
		Idx->IndexedActiveNatives = ActiveNatives;
		Idx->IndexedActiveNativeCount = ActiveNatives ? ActiveNatives->size() : 0u;
		if (ActiveNatives)
		{
			Idx->ActiveNativeRefsByName.reserve(ActiveNatives->size());
			for (const FNativeFunction& Native : *ActiveNatives)
			{
				FBytecodeNativeReference Ref = DescribeNativeFunction(Native);
				std::string NameKey = Ref.Name;
				Idx->ActiveNativeRefsByName[std::move(NameKey)].push_back(std::move(Ref));
			}
		}
		std::vector<std::vector<std::size_t>> VirtualMethodsByOwner(Module->Types.size());
		for (std::size_t Fi = 0; Fi < Module->Functions.size(); ++Fi)
		{
			const auto& Fn = Module->Functions[Fi];
			if (Fn.bIsMethod && Fn.bIsVirtual && Fn.OwnerTypeIndex < Module->Types.size())
			{
				VirtualMethodsByOwner[Fn.OwnerTypeIndex].push_back(Fi);
			}
		}
		Idx->TypeLayoutFingerprints.resize(Module->Types.size(), 0u);
		for (std::size_t TypeIdx = 0; TypeIdx < Module->Types.size(); ++TypeIdx)
		{
			const auto& Type = Module->Types[TypeIdx];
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
			for (const std::size_t Fi : VirtualMethodsByOwner[TypeIdx])
			{
				const auto& Fn = Module->Functions[Fi];
				HashStr(H, "vm");
				HashStr(H, Fn.Name);
				HashStr(H, Fn.ClosureTypeName);
				HashU64(H, Fn.bIsConstMethod ? 1u : 0u);
			}
			Idx->TypeLayoutFingerprints[TypeIdx] = H;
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

		// Seed initial symbol names from body, owner type, and active parameter scope.
		std::set<std::string> SeedNames;
		CollectBodyIdentifiers(Body, SeedNames);
		if (!OwnerTypeName.empty())
		{
			RecordNameVariants(OwnerTypeName, SeedNames);
		}
		if (CurrentFunction)
		{
			RecordNameVariants(CurrentFunction->ClosureTypeName, SeedNames);
			HashU64(H, CurrentFunction->ParamFlags.size());
			for (const auto Pf : CurrentFunction->ParamFlags) HashU64(H, Pf);
		}
		if (!Scopes.empty())
		{
			const auto& ParamScope = Scopes.back();
			std::vector<std::pair<std::string, std::string>> SortedLocals(
			    ParamScope.LocalTypes.begin(), ParamScope.LocalTypes.end());
			std::sort(SortedLocals.begin(), SortedLocals.end());
			HashU64(H, SortedLocals.size());
			for (const auto& [LocalName, LocalType] : SortedLocals)
			{
				HashStr(H, LocalName);
				HashStr(H, LocalType);
				HashU64(H, ParamScope.LocalConsts.count(LocalName) ? 1u : 0u);
				RecordNameVariants(LocalType, SeedNames);
			}
		}

		// 1. Module imports, transitive visible modules, and `using namespace` directives.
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
		if (ActiveImportIndex)
		{
			const auto& Visible = ActiveImportIndex->VisibleFrom(OwnerModulePath);
			std::vector<std::string> SortedVisible(Visible.begin(), Visible.end());
			std::sort(SortedVisible.begin(), SortedVisible.end());
			HashU64(H, SortedVisible.size());
			for (const auto& M : SortedVisible)
			{
				HashStr(H, "vis");
				HashStr(H, M);
			}
		}
		if (const auto It = Idx.UsingNamespacesByModule.find(OwnerModulePath); It != Idx.UsingNamespacesByModule.end())
		{
			HashU64(H, It->second.size());
			for (const FUsingNamespaceDecl* UsingNs : It->second)
			{
				HashStr(H, "uns");
				HashStr(H, UsingNs->ScopeNamespace);
				HashStr(H, UsingNs->NamespaceName);
			}
		}
		else
		{
			HashU64(H, 0u);
		}

		// 2. Transitive worklist expansion across types, bases, fields, return types,
		//    aliases, and compile-time constexpr functions/methods/globals.
		std::set<std::string> AllNames;
		std::vector<std::pair<std::string, std::string>> Worklist;
		std::unordered_set<std::string> SeenWorkKeys;
		const auto Enqueue = [&](const std::string& Name, const std::string& FromModule)
		{
			if (Name.empty()) return;
			AllNames.insert(Name);
			std::string WorkKey = FromModule;
			WorkKey.push_back('\x1F');
			WorkKey += Name;
			if (SeenWorkKeys.insert(std::move(WorkKey)).second)
			{
				Worklist.emplace_back(Name, FromModule);
			}
		};
		const auto EnqueueFromText = [&](const std::string_view Text, const std::string& FromModule)
		{
			if (Text.empty()) return;
			std::set<std::string> Extracted;
			RecordNameVariants(Text, Extracted);
			for (const auto& N : Extracted) Enqueue(N, FromModule);
		};
		for (const auto& N : SeedNames) Enqueue(N, OwnerModulePath);

		std::unordered_set<const void*> ReachedDecls;
		std::unordered_set<const void*> ExpandedPtrs;
		std::unordered_set<std::uint16_t> ExpandedModTypes;
		for (std::size_t Cursor = 0; Cursor < Worklist.size(); ++Cursor)
		{
			const std::string Name = Worklist[Cursor].first;
			const std::string FromMod = Worklist[Cursor].second;
			if (const auto It = Idx.FreeFunctionsByName.find(Name); It != Idx.FreeFunctionsByName.end())
			{
				for (const FFunctionDecl* Fn : It->second)
				{
					if (!CanAccessSymbol(Fn->ModulePath, Fn->bExported, FromMod)) continue;
					ReachedDecls.insert(Fn);
					if (!ExpandedPtrs.insert(Fn).second) continue;
					EnqueueFromText(Fn->ReturnType, Fn->ModulePath);
					for (const auto& P : Fn->Parameters)
					{
						EnqueueFromText(P.TypeName, Fn->ModulePath);
						if (P.DefaultValue)
						{
							std::set<std::string> DefNames;
							CollectExpressionIdentifiers(*P.DefaultValue, DefNames);
							for (const auto& DN : DefNames) Enqueue(DN, Fn->ModulePath);
						}
					}
					if (Fn->bConstexpr && Fn->Body)
					{
						std::set<std::string> BodyNames;
						CollectBodyIdentifiers(*Fn->Body, BodyNames);
						for (const auto& BN : BodyNames) Enqueue(BN, Fn->ModulePath);
					}
					for (const auto& TP : Fn->TemplateParameters.GetParameters())
					{
						if (!TP.ConceptConstraintName.empty()) EnqueueFromText(TP.ConceptConstraintName, Fn->ModulePath);
					}
					if (Fn->RequiresClause.Condition)
					{
						std::set<std::string> ReqNames;
						CollectExpressionIdentifiers(*Fn->RequiresClause.Condition, ReqNames);
						for (const auto& RN : ReqNames) Enqueue(RN, Fn->ModulePath);
					}
				}
			}
			if (const auto It = Idx.ConceptsByName.find(Name); It != Idx.ConceptsByName.end())
			{
				for (const FConceptDecl* Concept : It->second)
				{
					if (!CanAccessSymbol(Concept->ModulePath, Concept->bExported, FromMod)) continue;
					ReachedDecls.insert(Concept);
					if (!ExpandedPtrs.insert(Concept).second) continue;
					if (Concept->Constraint)
					{
						std::set<std::string> CNames;
						CollectExpressionIdentifiers(*Concept->Constraint, CNames);
						for (const auto& CN : CNames) Enqueue(CN, Concept->ModulePath);
					}
				}
			}
			if (const auto It = Idx.NativesByName.find(Name); It != Idx.NativesByName.end())
			{
				for (const FNativeFunction* Native : It->second)
				{
					if (!ExpandedPtrs.insert(Native).second) continue;
					EnqueueFromText(Native->HostTypeName, FromMod);
					EnqueueFromText(Native->ReturnHostTypeName, FromMod);
					EnqueueFromText(Native->ScriptReturnTypeName, FromMod);
					for (const auto& PT : Native->ParamHostTypeNames) EnqueueFromText(PT, FromMod);
				}
			}
			if (const auto It = Idx.GlobalsByName.find(Name); It != Idx.GlobalsByName.end())
			{
				for (const std::size_t Slot : It->second)
				{
					if (Slot < Module->GlobalTypeNames.size())
					{
						const std::string& GMod = Slot < Module->GlobalMetadata.size() ? Module->GlobalMetadata[Slot].ModulePath : FromMod;
						EnqueueFromText(Module->GlobalTypeNames[Slot], GMod);
					}
				}
			}
			if (const auto It = Idx.TopLevelVarDeclsByName.find(Name); It != Idx.TopLevelVarDeclsByName.end())
			{
				for (const FVarDeclStmt* Var : It->second)
				{
					if (!ExpandedPtrs.insert(Var).second) continue;
					EnqueueFromText(Var->TypeName, Var->ModulePath);
					if ((Var->bIsConst || Var->bConstexpr) && Var->Initializer)
					{
						std::set<std::string> InitNames;
						CollectExpressionIdentifiers(*Var->Initializer, InitNames);
						for (const auto& IN : InitNames) Enqueue(IN, Var->ModulePath);
					}
				}
			}
			if (const auto It = Idx.AliasesByName.find(Name); It != Idx.AliasesByName.end())
			{
				for (const FTypeAliasDecl* Alias : It->second)
				{
					if (!CanAccessSymbol(Alias->ModulePath, Alias->bExported, FromMod)) continue;
					ReachedDecls.insert(Alias);
					if (!ExpandedPtrs.insert(Alias).second) continue;
					EnqueueFromText(Alias->TypeName, Alias->ModulePath);
				}
			}
			if (const auto It = Idx.HostAliasesByName.find(Name); It != Idx.HostAliasesByName.end())
			{
				for (const FHostTypeAliasDesc* HA : It->second)
				{
					if (!ExpandedPtrs.insert(HA).second) continue;
					EnqueueFromText(HA->TargetTypeName, FromMod);
				}
			}
			if (const auto It = Idx.StructsByName.find(Name); It != Idx.StructsByName.end())
			{
				for (const FStructDecl* S : It->second)
				{
					if (!CanAccessSymbol(S->ModulePath, S->bExported, FromMod)) continue;
					ReachedDecls.insert(S);
					if (!ExpandedPtrs.insert(S).second) continue;
					EnqueueFromText(S->BaseTypeName, S->ModulePath);
					for (const auto& Iface : S->InterfaceTypeNames) EnqueueFromText(Iface, S->ModulePath);
					for (const auto& F : S->Fields)
					{
						EnqueueFromText(F.TypeName, S->ModulePath);
						if ((F.bIsConst || F.bConstexpr) && F.DefaultValue)
						{
							std::set<std::string> DefNames;
							CollectExpressionIdentifiers(*F.DefaultValue, DefNames);
							for (const auto& DN : DefNames) Enqueue(DN, S->ModulePath);
						}
					}
					for (const auto& TP : S->TemplateParameters.GetParameters())
					{
						if (!TP.ConceptConstraintName.empty()) EnqueueFromText(TP.ConceptConstraintName, S->ModulePath);
					}
					if (S->RequiresClause.Condition)
					{
						std::set<std::string> ReqNames;
						CollectExpressionIdentifiers(*S->RequiresClause.Condition, ReqNames);
						for (const auto& RN : ReqNames) Enqueue(RN, S->ModulePath);
					}
					for (const auto& M : S->Methods)
					{
						EnqueueFromText(M.ReturnType, S->ModulePath);
						for (const auto& TP : M.TemplateParameters.GetParameters())
						{
							if (!TP.ConceptConstraintName.empty()) EnqueueFromText(TP.ConceptConstraintName, S->ModulePath);
						}
						if (M.RequiresClause.Condition)
						{
							std::set<std::string> ReqNames;
							CollectExpressionIdentifiers(*M.RequiresClause.Condition, ReqNames);
							for (const auto& RN : ReqNames) Enqueue(RN, S->ModulePath);
						}
						if (M.bConstexpr && M.Body)
						{
							std::set<std::string> MNames;
							CollectBodyIdentifiers(*M.Body, MNames);
							for (const auto& MN : MNames) Enqueue(MN, S->ModulePath);
						}
					}
				}
			}
			if (const auto It = Idx.ClassesByName.find(Name); It != Idx.ClassesByName.end())
			{
				for (const FClassDecl* C : It->second)
				{
					if (!CanAccessSymbol(C->ModulePath, C->bExported, FromMod)) continue;
					ReachedDecls.insert(C);
					if (!ExpandedPtrs.insert(C).second) continue;
					for (const auto& Base : C->BaseTypeNames) EnqueueFromText(Base, C->ModulePath);
					for (const auto& Iface : C->InterfaceTypeNames) EnqueueFromText(Iface, C->ModulePath);
					for (const auto& F : C->Fields)
					{
						EnqueueFromText(F.TypeName, C->ModulePath);
						if ((F.bIsConst || F.bConstexpr) && F.DefaultValue)
						{
							std::set<std::string> DefNames;
							CollectExpressionIdentifiers(*F.DefaultValue, DefNames);
							for (const auto& DN : DefNames) Enqueue(DN, C->ModulePath);
						}
					}
					for (const auto& TP : C->TemplateParameters.GetParameters())
					{
						if (!TP.ConceptConstraintName.empty()) EnqueueFromText(TP.ConceptConstraintName, C->ModulePath);
					}
					if (C->RequiresClause.Condition)
					{
						std::set<std::string> ReqNames;
						CollectExpressionIdentifiers(*C->RequiresClause.Condition, ReqNames);
						for (const auto& RN : ReqNames) Enqueue(RN, C->ModulePath);
					}
					for (const auto& M : C->Methods)
					{
						EnqueueFromText(M.ReturnType, C->ModulePath);
						for (const auto& TP : M.TemplateParameters.GetParameters())
						{
							if (!TP.ConceptConstraintName.empty()) EnqueueFromText(TP.ConceptConstraintName, C->ModulePath);
						}
						if (M.RequiresClause.Condition)
						{
							std::set<std::string> ReqNames;
							CollectExpressionIdentifiers(*M.RequiresClause.Condition, ReqNames);
							for (const auto& RN : ReqNames) Enqueue(RN, C->ModulePath);
						}
						if (M.bConstexpr && M.Body)
						{
							std::set<std::string> MNames;
							CollectBodyIdentifiers(*M.Body, MNames);
							for (const auto& MN : MNames) Enqueue(MN, C->ModulePath);
						}
					}
				}
			}
			if (const auto It = Idx.ModuleTypesByName.find(Name); It != Idx.ModuleTypesByName.end())
			{
				for (const std::uint16_t TypeIdx : It->second)
				{
					if (!ExpandedModTypes.insert(TypeIdx).second || TypeIdx >= Module->Types.size()) continue;
					const auto& MT = Module->Types[TypeIdx];
					EnqueueFromText(MT.HostBaseTypeName, FromMod);
					for (const auto BaseIdx : MT.BaseTypeIndices)
					{
						if (BaseIdx < Module->Types.size()) EnqueueFromText(Module->Types[BaseIdx].Name, FromMod);
					}
					for (const auto& F : MT.Fields) EnqueueFromText(F.TypeName, FromMod);
				}
			}
		}

		// 3. Deterministically hash every reachable symbol in sorted order of AllNames.
		std::unordered_set<const void*> SeenPtrs;
		std::unordered_set<std::size_t> SeenSlots;
		std::unordered_set<std::uint16_t> SeenModTypes;
		const auto HashMethodList = [&](const std::vector<FMethodDecl>& Methods)
		{
			std::size_t RelevantCount = 0;
			for (const auto& M : Methods)
			{
				const bool bRelevant = M.bVirtual || M.bPureVirtual || M.bConstexpr ||
				    AllNames.count(M.Name) != 0 || M.Name.rfind("operator", 0) == 0;
				if (!bRelevant) continue;
				++RelevantCount;
				HashStr(H, M.Name);
				HashStr(H, M.ReturnType);
				HashU64(H, static_cast<std::uint64_t>(M.Access));
				HashU64(H, (M.bIsConst ? 1u : 0u) | (M.bVirtual ? 2u : 0u) | (M.bIsStatic ? 4u : 0u) |
				    (M.bDeleted ? 8u : 0u) | (M.bPureVirtual ? 16u : 0u) | (M.bConstexpr ? 32u : 0u) |
				    (M.bOverride ? 64u : 0u) | (M.bFinal ? 128u : 0u));
				HashU64(H, M.Parameters.size());
				for (const auto& P : M.Parameters)
				{
					HashStr(H, P.TypeName);
					HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) | (P.DefaultValue ? 8u : 0u));
					if (P.DefaultValue)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get()));
					}
				}
				HashDeclMeta(H, M.DeclMeta);
				HashStr(H, M.RequiresClause.ConditionSource);
				for (const auto& TP : M.TemplateParameters.GetParameters())
				{
					HashStr(H, TP.ConceptConstraintName);
				}
				if (M.bConstexpr && M.Body)
				{
					HashU64(H, ComputeCallableSemanticIdentity(M.Body.get()));
				}
			}
			HashU64(H, RelevantCount);
		};
		const auto HashCtorList = [&](const std::vector<FConstructorDecl>& Ctors)
		{
			HashU64(H, Ctors.size());
			for (const auto& C : Ctors)
			{
				HashU64(H, static_cast<std::uint64_t>(C.Access));
				HashU64(H, C.bExplicit ? 1u : 0u);
				HashU64(H, C.Parameters.size());
				for (const auto& P : C.Parameters)
				{
					HashStr(H, P.TypeName);
					HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) | (P.DefaultValue ? 8u : 0u));
					if (P.DefaultValue)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get()));
					}
				}
			}
		};
		const auto HashFieldList = [&](const std::vector<FFieldDecl>& Fields)
		{
			HashU64(H, Fields.size());
			for (const auto& Field : Fields)
			{
				HashStr(H, Field.Name);
				HashStr(H, Field.TypeName);
				HashU64(H, static_cast<std::uint64_t>(Field.Access));
				HashU64(H, (Field.bIsConst ? 1u : 0u) | (Field.bIsMutable ? 2u : 0u) |
				    (Field.bIsStatic ? 4u : 0u) | (Field.bConstexpr ? 8u : 0u) |
				    (Field.DefaultValue ? 16u : 0u));
				if (Field.DefaultValue)
				{
					HashU64(H, ComputeCallableSemanticIdentity(nullptr, Field.DefaultValue.get()));
				}
				HashDeclMeta(H, Field.DeclMeta);
			}
		};

		for (const std::string& Name : AllNames)
		{
			if (const auto It = Idx.FreeFunctionsByName.find(Name); It != Idx.FreeFunctionsByName.end())
			{
				for (const FFunctionDecl* Fn : It->second)
				{
					if (!SeenPtrs.insert(Fn).second) continue;
					if (!ReachedDecls.count(Fn) && !CanAccessSymbol(Fn->ModulePath, Fn->bExported, OwnerModulePath)) continue;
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
					HashStr(H, Fn->RequiresClause.ConditionSource);
					for (const auto& TP : Fn->TemplateParameters.GetParameters())
					{
						HashStr(H, TP.ConceptConstraintName);
					}
					if (Fn->bConstexpr && Fn->Body)
					{
						HashU64(H, ComputeCallableSemanticIdentity(Fn->Body.get()));
					}
				}
			}
			if (const auto It = Idx.ConceptsByName.find(Name); It != Idx.ConceptsByName.end())
			{
				for (const FConceptDecl* Concept : It->second)
				{
					if (!SeenPtrs.insert(Concept).second) continue;
					if (!ReachedDecls.count(Concept) && !CanAccessSymbol(Concept->ModulePath, Concept->bExported, OwnerModulePath)) continue;
					HashStr(H, "concept");
					HashStr(H, Concept->ModulePath);
					HashStr(H, Concept->Name);
					HashU64(H, Concept->bExported ? 1u : 0u);
					HashStr(H, Concept->ConstraintSource);
					if (Concept->Constraint)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, Concept->Constraint.get()));
					}
				}
			}
			if (const auto It = Idx.NativesByName.find(Name); It != Idx.NativesByName.end())
			{
				for (const FNativeFunction* Native : It->second)
				{
					if (!SeenPtrs.insert(Native).second) continue;
					// Pure/read-only full signature + origin proof (never mutates Module).
					const auto Ref = DescribeNativeFunction(*Native);
					HashStr(H, "nat");
					HashStr(H, Ref.Name);
					HashStr(H, Ref.Signature);
					HashStr(H, Ref.ProviderId);
					HashU64(H, Ref.ArgumentCount);
					HashStr(H, Native->Origin.ModulePath);
					HashU64(H, Native->Origin.bExported ? 1u : 0u);
					HashStr(H, Native->HostTypeName);
					if (ActiveProgram->ModuleEnvironment && !Native->Origin.ProviderId.empty())
					{
						const auto& Env = *ActiveProgram->ModuleEnvironment;
						const auto& From = OwnerModulePath.empty() ? ActiveProgram->EntryModulePath : OwnerModulePath;
						const auto CapturedOwner = ActiveProgram->ModuleSourceOwners.find(From);
						const std::string Owner = CapturedOwner == ActiveProgram->ModuleSourceOwners.end()
						    ? Env.GetSourceOwner(From)
						    : CapturedOwner->second;
						HashU64(H, Env.CanAccessOwner(Owner, Native->Origin.ProviderId) ? 1u : 0u);
					}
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
			if (const auto It = Idx.StructsByName.find(Name); It != Idx.StructsByName.end())
			{
				for (const FStructDecl* S : It->second)
				{
					if (!SeenPtrs.insert(S).second) continue;
					if (!ReachedDecls.count(S) && !CanAccessSymbol(S->ModulePath, S->bExported, OwnerModulePath)) continue;
					HashStr(H, "st");
					HashStr(H, S->ModulePath);
					HashStr(H, S->Name);
					HashU64(H, (S->bIsStatic ? 1u : 0u) | (S->bFinal ? 2u : 0u));
					HashStr(H, S->BaseTypeName);
					HashU64(H, static_cast<std::uint64_t>(S->BaseInheritanceAccess));
					HashU64(H, S->InterfaceTypeNames.size());
					for (const auto& Iface : S->InterfaceTypeNames) HashStr(H, Iface);
					HashDeclMeta(H, S->DeclMeta);
					HashFieldList(S->Fields);
					HashCtorList(S->Constructors);
					HashMethodList(S->Methods);
				}
			}
			if (const auto It = Idx.ClassesByName.find(Name); It != Idx.ClassesByName.end())
			{
				for (const FClassDecl* C : It->second)
				{
					if (!SeenPtrs.insert(C).second) continue;
					if (!ReachedDecls.count(C) && !CanAccessSymbol(C->ModulePath, C->bExported, OwnerModulePath)) continue;
					HashStr(H, "cl");
					HashStr(H, C->ModulePath);
					HashStr(H, C->Name);
					HashU64(H, (C->bIsStatic ? 1u : 0u) | (C->bFinal ? 2u : 0u));
					HashU64(H, C->BaseTypeNames.size());
					for (std::size_t I = 0; I < C->BaseTypeNames.size(); ++I)
					{
						HashStr(H, C->BaseTypeNames[I]);
						if (I < C->BaseInheritanceAccess.size())
						{
							HashU64(H, static_cast<std::uint64_t>(C->BaseInheritanceAccess[I]));
						}
					}
					HashU64(H, C->InterfaceTypeNames.size());
					for (const auto& Iface : C->InterfaceTypeNames) HashStr(H, Iface);
					HashDeclMeta(H, C->DeclMeta);
					HashFieldList(C->Fields);
					HashCtorList(C->Constructors);
					HashMethodList(C->Methods);
				}
			}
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
					HashMethodList(Iface->Methods);
				}
			}
			if (const auto It = Idx.ModuleTypesByName.find(Name); It != Idx.ModuleTypesByName.end())
			{
				for (const std::uint16_t TypeIdx : It->second)
				{
					if (!SeenModTypes.insert(TypeIdx).second || TypeIdx >= Module->Types.size()) continue;
					HashStr(H, "mt");
					HashU64(H, ComputeTypeLayoutFingerprint(TypeIdx));
				}
			}
			if (const auto It = Idx.HostTypesByName.find(Name); It != Idx.HostTypesByName.end())
			{
				for (const FHostTypeDesc* HT : It->second)
				{
					if (!SeenPtrs.insert(HT).second) continue;
					HashStr(H, "ht");
					HashStr(H, HT->Name);
					HashU64(H, static_cast<std::uint64_t>(HT->Kind));
					HashU64(H, HT->bInheritable ? 1u : 0u);
					HashStr(H, HT->Origin.ProviderId);
					HashStr(H, HT->Origin.ModulePath);
					HashU64(H, HT->Origin.bExported ? 1u : 0u);
					HashU64(H, HT->Members.size());
					for (const auto& M : HT->Members)
					{
						HashU64(H, static_cast<std::uint64_t>(M.Kind));
						HashStr(H, M.Name);
						HashU64(H, static_cast<std::uint64_t>(M.ReturnType));
						HashStr(H, M.ReturnHostTypeName);
						HashU64(H, static_cast<std::uint64_t>(M.EnumValue));
						HashU64(H, M.ParamTypes.size());
						for (const auto PT : M.ParamTypes) HashU64(H, static_cast<std::uint64_t>(PT));
					}
				}
			}
			if (const auto It = Idx.HostAliasesByName.find(Name); It != Idx.HostAliasesByName.end())
			{
				for (const FHostTypeAliasDesc* HA : It->second)
				{
					if (!SeenPtrs.insert(HA).second) continue;
					HashStr(H, "ha");
					HashStr(H, HA->Name);
					HashStr(H, HA->TargetTypeName);
					HashStr(H, HA->Origin.ProviderId);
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
					HashStr(H, Meta.ModulePath);
					if (Slot < Module->GlobalTypeNames.size()) HashStr(H, Module->GlobalTypeNames[Slot]);
					HashU64(H, (Meta.bConst ? 1u : 0u) | (Meta.bConstexpr ? 2u : 0u) | (Meta.bExported ? 4u : 0u));
					if (Meta.ConstantValue)
					{
						HashStr(H, Meta.ConstantValue->Type.Name);
						HashU64(H, Meta.ConstantValue->Bits);
					}
				}
			}
			if (const auto It = Idx.TopLevelVarDeclsByName.find(Name); It != Idx.TopLevelVarDeclsByName.end())
			{
				for (const FVarDeclStmt* Var : It->second)
				{
					if (!SeenPtrs.insert(Var).second) continue;
					HashStr(H, "tlv");
					HashStr(H, Var->ModulePath);
					HashStr(H, Var->Name);
					HashStr(H, Var->TypeName);
					HashU64(H, (Var->bIsConst ? 1u : 0u) | (Var->bConstexpr ? 2u : 0u) | (Var->bExported ? 4u : 0u));
					if ((Var->bIsConst || Var->bConstexpr) && Var->Initializer)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, Var->Initializer.get()));
					}
				}
			}
			if (const auto It = Idx.AliasesByName.find(Name); It != Idx.AliasesByName.end())
			{
				for (const FTypeAliasDecl* Alias : It->second)
				{
					if (!SeenPtrs.insert(Alias).second) continue;
					if (!ReachedDecls.count(Alias) && !CanAccessSymbol(Alias->ModulePath, Alias->bExported, OwnerModulePath)) continue;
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
					HashStr(H, Enum->UnderlyingTypeName);
					HashU64(H, Enum->bScoped ? 1u : 0u);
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
		auto* Scope = FCompileEmissionScope::Current;
		if (Scope)
		{
			Scope->PendingExternalDependencies.clear();
		}
		if (!Scope || !Scope->Cache || !Module || FunctionIndex >= Module->Functions.size())
		{
			return false;
		}
		bool bWasEvicted = false;
		const auto Record = Scope->Cache->Find(Name, &bWasEvicted);
		if (!Record)
		{
			if (bWasEvicted)
			{
				++Scope->Stats.MissEvicted;
			}
			else
			{
				++Scope->Stats.MissNotWritten;
			}
			return false;
		}
		FAnalysisStage Stage("emit.function.replay");
		++Scope->ReplayAttempts;

		const auto& TargetStub = Module->Functions[FunctionIndex];
		bool bCurAllowShift = false;
		const std::uint64_t CurRelLocDigest = ComputeRelativeLocationDigest(Body, Location, bCurAllowShift);
		const std::int64_t DeltaLine =
		    static_cast<std::int64_t>(Location.Line) - static_cast<std::int64_t>(Record->Location.Line);
		const std::int64_t DeltaColumn =
		    static_cast<std::int64_t>(Location.Column) - static_cast<std::int64_t>(Record->Location.Column);
		const bool bShifted = (DeltaLine != 0 || DeltaColumn != 0);

		// 1. Validate identity, body hash, signature, relative locations, and host fingerprint.
		if (Record->HostFingerprint != HostFingerprint)
		{
			++Scope->Stats.FallbackQuery;
			++Scope->Stats.ReplayRejectHost;
			return false;
		}
		if (Record->ModulePath != OwnerModulePath ||
		    Record->ClosureTypeName != TargetStub.ClosureTypeName ||
		    Record->Function.ParamFlags != TargetStub.ParamFlags ||
		    Record->OwnerTypeName != OwnerTypeName ||
		    Record->bIsMethod != bIsMethod ||
		    Record->bIsVirtual != bIsVirtual ||
		    Record->bIsConstMethod != bIsConstMethod ||
		    Record->bConstexpr != bConstexpr ||
		    Record->bAllowImplicitZeroReturn != bAllowImplicitZeroReturn ||
		    Record->BodySemanticHash != BodySemanticHash ||
		    Record->Location.FileLabel != Location.FileLabel ||
		    Record->RelativeLocationDigest != CurRelLocDigest ||
		    (bShifted && (!Record->bAllowLocationShift || !bCurAllowShift)))
		{
			++Scope->Stats.FallbackQuery;
			++Scope->Stats.ReplayRejectFunctionIdentity;
			return false;
		}
		if (bIsMethod && OwnerTypeIndex < Module->Types.size())
		{
			if (ComputeTypeLayoutFingerprint(OwnerTypeIndex) != Record->OwnerLayoutFingerprint)
			{
				++Scope->Stats.FallbackTypeOrLayout;
				++Scope->Stats.ReplayRejectLayout;
				return false;
			}
		}

		// Pre-check referenced type layouts so layout-affecting field edits classify as
		// FallbackTypeOrLayout before SymbolProofDigest classifies general symbol changes.
		EnsureSymbolProofIndex();
		auto& Maps = Scope->ScratchRemapMaps;
		const auto EnsureCapacity = [](std::vector<std::uint16_t>& Vec, const std::uint16_t MaxIdx)
		{
			if (static_cast<std::size_t>(MaxIdx) >= Vec.size())
			{
				Vec.resize(static_cast<std::size_t>(MaxIdx) + 1u, BytecodeRemap::InvalidIndex);
			}
		};
		struct FScratchResetGuard
		{
			BytecodeRemap::FIndexMaps& Maps;
			const FRelocatableFunctionRecord& Rec;
			~FScratchResetGuard()
			{
				for (const auto& T : Rec.Types)
				{
					if (T.OldIndex < Maps.Types.size()) Maps.Types[T.OldIndex] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& F : Rec.Functions)
				{
					if (F.OldIndex < Maps.Functions.size()) Maps.Functions[F.OldIndex] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& C : Rec.NestedClosures)
				{
					if (C.OldIndex < Maps.Functions.size()) Maps.Functions[C.OldIndex] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& G : Rec.Globals)
				{
					if (G.OldIndex < Maps.Globals.size()) Maps.Globals[G.OldIndex] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& LS : Rec.LocalStatics)
				{
					if (LS.OldSlot < Maps.Globals.size()) Maps.Globals[LS.OldSlot] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& [OldIdx, _] : Rec.Strings)
				{
					if (OldIdx < Maps.Strings.size()) Maps.Strings[OldIdx] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& [OldIdx, _] : Rec.WStrings)
				{
					if (OldIdx < Maps.WStrings.size()) Maps.WStrings[OldIdx] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& C : Rec.Constants)
				{
					if (C.OldIndex < Maps.Constants.size()) Maps.Constants[C.OldIndex] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& N : Rec.Natives)
				{
					if (N.OldIndex < Maps.Natives.size()) Maps.Natives[N.OldIndex] = BytecodeRemap::InvalidIndex;
				}
				for (const auto& [OldIdx, _] : Rec.DebugFiles)
				{
					if (OldIdx < Maps.DebugFiles.size()) Maps.DebugFiles[OldIdx] = BytecodeRemap::InvalidIndex;
				}
			}
		} ScratchReset{Maps, *Record};

		const bool bUseTypeIndex = SymbolProofIndex &&
		    SymbolProofIndex->IndexedModule == Module.get() &&
		    SymbolProofIndex->IndexedTypeCount == Module->Types.size();
		if (!Record->Types.empty())
		{
			std::uint16_t MaxTypeIdx = 0;
			for (const auto& T : Record->Types) MaxTypeIdx = std::max(MaxTypeIdx, T.OldIndex);
			EnsureCapacity(Maps.Types, MaxTypeIdx);
			for (const auto& T : Record->Types)
			{
				std::uint16_t NewIdx = BytecodeRemap::InvalidIndex;
				if (bUseTypeIndex)
				{
					if (const auto It = SymbolProofIndex->ExactTypeIndexByName.find(T.TypeName);
					    It != SymbolProofIndex->ExactTypeIndexByName.end())
					{
						NewIdx = It->second;
					}
				}
				else
				{
					for (std::size_t I = 0; I < Module->Types.size(); ++I)
					{
						if (Module->Types[I].Name == T.TypeName)
						{
							NewIdx = static_cast<std::uint16_t>(I);
							break;
						}
					}
				}
				if (NewIdx == BytecodeRemap::InvalidIndex || ComputeTypeLayoutFingerprint(NewIdx) != T.LayoutFingerprint)
				{
					++Scope->Stats.FallbackTypeOrLayout;
					++Scope->Stats.ReplayRejectLayout;
					return false;
				}
				Maps.Types[T.OldIndex] = NewIdx;
			}
		}

		if (Record->SymbolProofDigest != SymbolProofDigest)
		{
			++Scope->Stats.FallbackQuery;
			++Scope->Stats.ReplayRejectSymbol;
			return false;
		}

		// 2. Check constexpr budget before applying side effects.
		if (Record->ConstexprWorkConsumed > 0 && ConstantEvaluationState)
		{
			const auto& Lim = ActiveProgram ? ActiveProgram->ConstantEvaluationLimits : ConstantEvaluationLimits;
			if (Lim.MaxWork > 0 && ConstantEvaluationState->Work + Record->ConstexprWorkConsumed > Lim.MaxWork)
			{
				++Scope->Stats.FallbackSideEffect;
				++Scope->Stats.ReplayRejectSideEffect;
				return false;
			}
		}

		// 3. Pre-validate all external Functions, Globals, Natives, and ExternalDeps before mutating Module.

		if (!Record->Functions.empty())
		{
			std::uint16_t MaxFuncIdx = 0;
			for (const auto& F : Record->Functions) MaxFuncIdx = std::max(MaxFuncIdx, F.OldIndex);
			EnsureCapacity(Maps.Functions, MaxFuncIdx);
			for (const auto& F : Record->Functions)
			{
				if (F.bIsNestedClosure) continue;
				const auto It = Module->FunctionIndices.find(F.LinkageName);
				if (It == Module->FunctionIndices.end() || It->second >= Module->Functions.size())
				{
					++Scope->Stats.FallbackQuery;
					++Scope->Stats.ReplayRejectSymbol;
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
					++Scope->Stats.ReplayRejectSymbol;
					return false;
				}
				Maps.Functions[F.OldIndex] = It->second;
			}
		}

		if (!Record->Globals.empty())
		{
			std::uint16_t MaxGlobalIdx = 0;
			for (const auto& G : Record->Globals) MaxGlobalIdx = std::max(MaxGlobalIdx, G.OldIndex);
			EnsureCapacity(Maps.Globals, MaxGlobalIdx);
			for (const auto& G : Record->Globals)
			{
				if (G.bLocalStatic) continue;
				const auto It = Module->GlobalSlots.find(G.GlobalName);
				if (It == Module->GlobalSlots.end() || It->second >= Module->GlobalNames.size())
				{
					++Scope->Stats.FallbackTypeOrLayout;
					++Scope->Stats.ReplayRejectLayout;
					return false;
				}
				const std::string& CurType = It->second < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[It->second] : std::string{};
				const bool bCurConst = It->second < Module->GlobalMetadata.size() ? Module->GlobalMetadata[It->second].bConst : false;
				if (CurType != G.TypeName || bCurConst != G.bConst)
				{
					++Scope->Stats.FallbackTypeOrLayout;
					++Scope->Stats.ReplayRejectLayout;
					return false;
				}
				Maps.Globals[G.OldIndex] = It->second;
			}
		}

		// INC-05: Verify all referenced natives match full DescribeNativeFunction(Native).
		if (!Record->Natives.empty())
		{
			if (!ActiveNatives)
			{
				++Scope->Stats.FallbackPool;
				++Scope->Stats.ReplayRejectPool;
				return false;
			}
			const bool bUseNativeIndex = SymbolProofIndex &&
			    SymbolProofIndex->IndexedActiveNatives == ActiveNatives &&
			    SymbolProofIndex->IndexedActiveNativeCount == ActiveNatives->size();
			for (const auto& N : Record->Natives)
			{
				bool bExists = false;
				if (bUseNativeIndex)
				{
					if (const auto It = SymbolProofIndex->ActiveNativeRefsByName.find(N.Reference.Name);
					    It != SymbolProofIndex->ActiveNativeRefsByName.end())
					{
						for (const auto& Candidate : It->second)
						{
							if (Candidate == N.Reference)
							{
								bExists = true;
								break;
							}
						}
					}
				}
				else
				{
					bExists = std::any_of(ActiveNatives->begin(), ActiveNatives->end(),
					    [&](const FNativeFunction& Native)
					    {
						    return DescribeNativeFunction(Native) == N.Reference;
					    });
				}
				if (!bExists)
				{
					++Scope->Stats.FallbackPool;
					++Scope->Stats.ReplayRejectPool;
					return false;
				}
			}
		}

		if (!Record->RequiredExternalDependencies.empty())
		{
			if (!ActiveProgram || !ActiveProgram->ModuleEnvironment)
			{
				++Scope->Stats.FallbackSideEffect;
				++Scope->Stats.ReplayRejectSideEffect;
				return false;
			}
			const auto& Available = ActiveProgram->ModuleEnvironment->GetDescription().AvailableDependencies;
			for (const auto& Dep : Record->RequiredExternalDependencies)
			{
				if (std::find(Available.begin(), Available.end(), Dep) == Available.end())
				{
					++Scope->Stats.FallbackSideEffect;
					++Scope->Stats.ReplayRejectSideEffect;
					return false;
				}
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
		const auto SavedExternalDeps = Module->RequiredExternalDependencies;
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
			Scope->ModuleNativeRefIndexByName.clear();
			Scope->IndexedNativeRefCount = 0;
			Scope->ModuleDebugFileIndex.clear();
			Scope->IndexedDebugFileCount = 0;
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
			Module->RequiredExternalDependencies = SavedExternalDeps;
			Module->Functions[FunctionIndex] = SavedTarget;
			++Scope->Stats.FallbackRollback;
			++Scope->Stats.ReplayRejectRollback;
		};

		// 5. Populate relocated pools and side effects.
		if (!Record->RequiredExternalDependencies.empty())
		{
			std::string DepFailure;
			if (!MergeExternalDependencies(Module->RequiredExternalDependencies,
			        Record->RequiredExternalDependencies, DepFailure))
			{
				Rollback();
				return false;
			}
		}

		if (!Record->Strings.empty())
		{
			std::uint16_t MaxStrIdx = 0;
			for (const auto& [OldIdx, _] : Record->Strings) MaxStrIdx = std::max(MaxStrIdx, OldIdx);
			EnsureCapacity(Maps.Strings, MaxStrIdx);
			for (const auto& [OldIdx, Val] : Record->Strings)
			{
				const std::uint16_t NewIdx = AddString(Val);
				if (HasError()) { Rollback(); return false; }
				Maps.Strings[OldIdx] = NewIdx;
			}
		}

		if (!Record->WStrings.empty())
		{
			std::uint16_t MaxWStrIdx = 0;
			for (const auto& [OldIdx, _] : Record->WStrings) MaxWStrIdx = std::max(MaxWStrIdx, OldIdx);
			EnsureCapacity(Maps.WStrings, MaxWStrIdx);
			for (const auto& [OldIdx, Val] : Record->WStrings)
			{
				const std::uint16_t NewIdx = AddWString(Val);
				if (HasError()) { Rollback(); return false; }
				Maps.WStrings[OldIdx] = NewIdx;
			}
		}

		if (!Record->Constants.empty())
		{
			std::uint16_t MaxConstIdx = 0;
			for (const auto& C : Record->Constants) MaxConstIdx = std::max(MaxConstIdx, C.OldIndex);
			EnsureCapacity(Maps.Constants, MaxConstIdx);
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
		}

		// Sync incremental per-module NativeReferences & DebugFiles lookup indices.
		if (Scope->IndexedModulePtr != Module.get())
		{
			Scope->IndexedModulePtr = Module.get();
			Scope->ModuleNativeRefIndexByName.clear();
			Scope->IndexedNativeRefCount = 0;
			Scope->ModuleDebugFileIndex.clear();
			Scope->IndexedDebugFileCount = 0;
		}
		if (Module->NativeReferences.size() < Scope->IndexedNativeRefCount)
		{
			Scope->ModuleNativeRefIndexByName.clear();
			Scope->IndexedNativeRefCount = 0;
		}
		for (std::size_t I = Scope->IndexedNativeRefCount; I < Module->NativeReferences.size(); ++I)
		{
			Scope->ModuleNativeRefIndexByName[Module->NativeReferences[I].Name].push_back(static_cast<std::uint16_t>(I));
		}
		Scope->IndexedNativeRefCount = Module->NativeReferences.size();

		if (!Record->Natives.empty())
		{
			std::uint16_t MaxNativeIdx = 0;
			for (const auto& N : Record->Natives) MaxNativeIdx = std::max(MaxNativeIdx, N.OldIndex);
			EnsureCapacity(Maps.Natives, MaxNativeIdx);
			for (const auto& N : Record->Natives)
			{
				std::uint16_t NewIdx = BytecodeRemap::InvalidIndex;
				if (const auto It = Scope->ModuleNativeRefIndexByName.find(N.Reference.Name);
				    It != Scope->ModuleNativeRefIndexByName.end())
				{
					for (const std::uint16_t CandIdx : It->second)
					{
						if (CandIdx < Module->NativeReferences.size() &&
						    EqualNativeRef(Module->NativeReferences[CandIdx], N.Reference))
						{
							NewIdx = CandIdx;
							break;
						}
					}
				}
				if (NewIdx == BytecodeRemap::InvalidIndex)
				{
					if (Module->NativeReferences.size() >= (std::numeric_limits<std::uint16_t>::max)())
					{
						Rollback();
						return false;
					}
					NewIdx = static_cast<std::uint16_t>(Module->NativeReferences.size());
					Module->NativeReferences.push_back(N.Reference);
					Scope->ModuleNativeRefIndexByName[N.Reference.Name].push_back(NewIdx);
					Scope->IndexedNativeRefCount = Module->NativeReferences.size();
				}
				Maps.Natives[N.OldIndex] = NewIdx;
			}
		}

		if (Module->DebugFiles.size() < Scope->IndexedDebugFileCount)
		{
			Scope->ModuleDebugFileIndex.clear();
			Scope->IndexedDebugFileCount = 0;
		}
		for (std::size_t I = Scope->IndexedDebugFileCount; I < Module->DebugFiles.size(); ++I)
		{
			Scope->ModuleDebugFileIndex.emplace(Module->DebugFiles[I], static_cast<std::uint16_t>(I));
		}
		Scope->IndexedDebugFileCount = Module->DebugFiles.size();

		if (!Record->DebugFiles.empty())
		{
			std::uint16_t MaxDbgIdx = 0;
			for (const auto& [OldIdx, _] : Record->DebugFiles) MaxDbgIdx = std::max(MaxDbgIdx, OldIdx);
			EnsureCapacity(Maps.DebugFiles, MaxDbgIdx);
			for (const auto& [OldIdx, FilePath] : Record->DebugFiles)
			{
				if (Module->DebugFiles.empty())
				{
					Module->DebugFiles.emplace_back();
					Scope->ModuleDebugFileIndex.emplace(std::string{}, static_cast<std::uint16_t>(0));
					Scope->IndexedDebugFileCount = 1;
				}
				std::uint16_t NewIdx = BytecodeRemap::InvalidIndex;
				if (const auto It = Scope->ModuleDebugFileIndex.find(FilePath);
				    It != Scope->ModuleDebugFileIndex.end() && It->second < Module->DebugFiles.size())
				{
					NewIdx = It->second;
				}
				if (NewIdx == BytecodeRemap::InvalidIndex)
				{
					if (Module->DebugFiles.size() >= (std::numeric_limits<std::uint16_t>::max)())
					{
						Rollback();
						return false;
					}
					NewIdx = static_cast<std::uint16_t>(Module->DebugFiles.size());
					Module->DebugFiles.push_back(FilePath);
					Scope->ModuleDebugFileIndex.emplace(FilePath, NewIdx);
					Scope->IndexedDebugFileCount = Module->DebugFiles.size();
				}
				Maps.DebugFiles[OldIdx] = NewIdx;
			}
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
		const auto ShiftLineCol = [&](std::uint32_t& Line, std::uint32_t& Column) -> bool
		{
			if (!bShifted || Line == 0) return true;
			const bool bOnOriginLine = (Line == Record->Location.Line);
			const std::int64_t NewLine = static_cast<std::int64_t>(Line) + DeltaLine;
			if (NewLine < 1) return false;
			Line = static_cast<std::uint32_t>(NewLine);
			if (bOnOriginLine && DeltaColumn != 0)
			{
				const std::int64_t NewCol = static_cast<std::int64_t>(Column) + DeltaColumn;
				if (NewCol < 1) return false;
				Column = static_cast<std::uint32_t>(NewCol);
			}
			return true;
		};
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
				if (!ShiftLineCol(Dbg.Line, Dbg.Column))
				{
					return false;
				}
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
			if (!ShiftLineCol(RelocatedClosure.Location.Line, RelocatedClosure.Location.Column))
			{
				Rollback();
				return false;
			}
			if (!Closure.OwnedLocationFileLabel.empty())
			{
				if (Closure.OwnedLocationFileLabel == Location.FileLabel)
				{
					RelocatedClosure.Location.FileLabel = Location.FileLabel;
				}
				else
				{
					const auto DbgIt = std::find(Module->DebugFiles.begin(), Module->DebugFiles.end(),
					    Closure.OwnedLocationFileLabel);
					if (DbgIt != Module->DebugFiles.end())
					{
						RelocatedClosure.Location.FileLabel = *DbgIt;
					}
					else
					{
						RelocatedClosure.Location.FileLabel = Closure.OwnedLocationFileLabel;
					}
				}
			}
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
		if (Scope->bRecordIdentities)
		{
			Scope->ReusedFunctionNames.push_back(Name);
		}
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
				++Scope->Stats.CaptureRejectSideEffect;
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
				++Scope->Stats.CaptureRejectSideEffect;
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
		// INC-03: Always own FileLabel strings in memory so records never hold dangling views.
		Record->OwnedLocationFileLabel = std::string(Location.FileLabel);
		Record->Location = Location;
		Record->Location.FileLabel = Record->OwnedLocationFileLabel;
		Record->BodySemanticHash = BodySemanticHash;
		Record->HostFingerprint = HostFingerprint;
		Record->SymbolProofDigest = SymbolProofDigest;
		Record->OwnerLayoutFingerprint = (bIsMethod && OwnerTypeIndex < Module->Types.size())
		    ? ComputeTypeLayoutFingerprint(OwnerTypeIndex)
		    : 0u;
		bool bAllowShift = false;
		if (CurrentFunctionSourceBody)
		{
			Record->RelativeLocationDigest = ComputeRelativeLocationDigest(*CurrentFunctionSourceBody, Location, bAllowShift);
		}
		Record->bAllowLocationShift = bAllowShift;
		Record->ConstexprWorkConsumed = ConstexprWorkConsumed;
		Record->bIsMethod = bIsMethod;
		Record->bIsVirtual = bIsVirtual;
		Record->bIsConstMethod = bIsConstMethod;
		Record->bConstexpr = bConstexpr;
		Record->bReturnsVoid = Fn.bReturnsVoid;
		Record->bReturnsRef = Fn.bReturnsRef;
		Record->bAllowImplicitZeroReturn = bAllowImplicitZeroReturn;
		Record->OwnedFunctionLocationFileLabel = std::string(Fn.Location.FileLabel);
		Record->Function = Fn;
		Record->Function.Location.FileLabel = Record->OwnedFunctionLocationFileLabel;
		Record->RequiredExternalDependencies = std::move(Scope->PendingExternalDependencies);
		Scope->PendingExternalDependencies.clear();

		std::set<std::uint16_t> Strings, Constants, Types, Functions, Globals, Natives, DebugFiles;
		const auto ScanFunction = [&](const FBytecodeFunction& Target)
		{
			CollectCodeReferences(Target.Code, Strings, Constants, Types, Functions, Globals, Natives);
			for (const auto& Dbg : Target.DebugLines)
			{
				if (Dbg.Line != 0)
				{
					DebugFiles.insert(Dbg.FileIndex);
					if (Record->bAllowLocationShift)
					{
						const bool bSameFile = (Dbg.FileIndex < Module->DebugFiles.size() &&
						    Module->DebugFiles[Dbg.FileIndex] == Record->OwnedLocationFileLabel);
						if (!bSameFile || Dbg.Line < Location.Line ||
						    (Dbg.Line == Location.Line && Dbg.Column < Location.Column))
						{
							Record->bAllowLocationShift = false;
						}
					}
				}
			}
			for (const auto& Init : Target.LocalStaticInitializers)
			{
				Globals.insert(Init.GlobalSlot);
			}
		};
		ScanFunction(Fn);

		Record->NestedClosures.reserve(Module->Functions.size() > FunctionsBefore ? Module->Functions.size() - FunctionsBefore : 0u);
		for (std::size_t I = FunctionsBefore; I < Module->Functions.size(); ++I)
		{
			if (I == FunctionIndex) continue;
			const auto Idx = static_cast<std::uint16_t>(I);
			FRelocatableFunctionRecord::FNestedClosureSideEffect ClosureEntry;
			ClosureEntry.OldIndex = Idx;
			ClosureEntry.Function = Module->Functions[I];
			ClosureEntry.OwnedLocationFileLabel = std::string(Module->Functions[I].Location.FileLabel);
			if (Record->bAllowLocationShift && ClosureEntry.Function.Location.Line != 0)
			{
				if (ClosureEntry.OwnedLocationFileLabel != Record->OwnedLocationFileLabel ||
				    ClosureEntry.Function.Location.Line < Location.Line ||
				    (ClosureEntry.Function.Location.Line == Location.Line &&
				        ClosureEntry.Function.Location.Column < Location.Column))
				{
					Record->bAllowLocationShift = false;
				}
			}
			Record->NestedClosures.push_back(std::move(ClosureEntry));
			ScanFunction(Module->Functions[I]);
		}
		for (auto& ClosureEntry : Record->NestedClosures)
		{
			ClosureEntry.Function.Location.FileLabel = ClosureEntry.OwnedLocationFileLabel;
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
			if (Idx >= Module->Constants.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			FRelocatableFunctionRecord::FConstantEntry Entry;
			Entry.OldIndex = Idx;
			Entry.Constant = Module->Constants[Idx];
			if (Entry.Constant.Kind == EConstantKind::Str)
			{
				if (Entry.Constant.StringIndex >= Module->StringPool.size()) { ++Scope->Stats.CaptureRejectPool; return; }
				Entry.StrValue = Module->StringPool[Entry.Constant.StringIndex];
				Strings.insert(Entry.Constant.StringIndex);
			}
			else if (Entry.Constant.Kind == EConstantKind::WStr)
			{
				if (Entry.Constant.StringIndex >= Module->WStringPool.size()) { ++Scope->Stats.CaptureRejectPool; return; }
				Entry.WStrValue = Module->WStringPool[Entry.Constant.StringIndex];
				WStrings.insert(Entry.Constant.StringIndex);
			}
			Record->Constants.push_back(std::move(Entry));
		}
		for (const auto Idx : Strings)
		{
			if (Idx >= Module->StringPool.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			Record->Strings.emplace_back(Idx, Module->StringPool[Idx]);
		}
		for (const auto Idx : WStrings)
		{
			if (Idx >= Module->WStringPool.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			Record->WStrings.emplace_back(Idx, Module->WStringPool[Idx]);
		}
		for (const auto Idx : Types)
		{
			if (Idx >= Module->Types.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			Record->Types.push_back({Idx, Module->Types[Idx].Name, ComputeTypeLayoutFingerprint(Idx)});
		}
		for (const auto Idx : Functions)
		{
			if (Idx >= Module->Functions.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			const auto& RefFn = Module->Functions[Idx];
			Record->Functions.push_back({Idx, RefFn.Name, RefFn.ClosureTypeName, RefFn.ParamFlags,
			    RefFn.bIsMethod, RefFn.bIsVirtual, RefFn.bIsConstMethod, NestedClosureIndices.count(Idx) != 0});
		}
		for (const auto Idx : Globals)
		{
			if (Idx >= Module->GlobalNames.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			const bool bConst = Idx < Module->GlobalMetadata.size() ? Module->GlobalMetadata[Idx].bConst : false;
			Record->Globals.push_back({Idx, Module->GlobalNames[Idx],
			    Idx < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[Idx] : std::string{},
			    bConst, LocalStaticSlots.count(Idx) != 0});
		}
		for (const auto Idx : Natives)
		{
			if (Idx >= Module->NativeReferences.size()) { ++Scope->Stats.CaptureRejectPool; return; }
			Record->Natives.push_back({Idx, Module->NativeReferences[Idx]});
		}
		for (const auto Idx : DebugFiles)
		{
			if (Idx >= Module->DebugFiles.size()) { ++Scope->Stats.CaptureRejectPool; return; }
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
