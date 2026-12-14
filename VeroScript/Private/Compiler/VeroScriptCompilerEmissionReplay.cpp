// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAnalysisControl.h"
#include "Compiler/VeroScriptEmissionCache.h"
#include "VeroScriptAst.h"
#include "VeroScriptAstTraversal.h"
#include "VeroScriptBytecodeRemap.h"
#include "VeroScriptCompileArena.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptTemplate.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	namespace
	{
		inline constexpr std::uint64_t FnvOffsetBasis = 14695981039346656037ull;
		inline constexpr std::uint64_t FnvPrime = 1099511628211ull;

		inline void HashByte(std::uint64_t& H, const std::uint8_t B) noexcept
		{
			H ^= static_cast<std::uint64_t>(B);
			H *= FnvPrime;
		}

		inline void HashU64(std::uint64_t& H, const std::uint64_t V) noexcept
		{
			for (int Shift = 0; Shift < 64; Shift += 8)
			{
				HashByte(H, static_cast<std::uint8_t>((V >> Shift) & 0xFFu));
			}
		}

		inline void HashStr(std::uint64_t& H, const std::string_view S) noexcept
		{
			HashU64(H, static_cast<std::uint64_t>(S.size()));
			HashByte(H, static_cast<std::uint8_t>(':'));
			for (const char C : S)
			{
				HashByte(H, static_cast<std::uint8_t>(C));
			}
		}

		std::string HexU64(const std::uint64_t Value)
		{
			static constexpr char Digits[] = "0123456789abcdef";
			std::string Out(16, '0');
			std::uint64_t V = Value;
			for (int I = 15; I >= 0; --I)
			{
				Out[static_cast<std::size_t>(I)] = Digits[V & 0xFu];
				V >>= 4u;
			}
			return Out;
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

		void HashPlaceholderSpec(std::uint64_t& H, const FPlaceholderSpec& Spec) noexcept
		{
			HashU64(H, static_cast<std::uint64_t>(Spec.Kind));
			HashU64(H, (Spec.bLeadingConst ? 1u : 0u) | (Spec.bTrailingConst ? 2u : 0u) | (Spec.bIsRef ? 4u : 0u));
		}

		void HashTemplateParamList(std::uint64_t& H, const FTemplateParameterList& List)
		{
			const auto& Params = List.GetParameters();
			HashU64(H, Params.size());
			HashU64(H, List.GetEnclosingCount());
			for (const auto& TP : Params)
			{
				HashU64(H, static_cast<std::uint64_t>(TP.Kind));
				HashStr(H, TP.Name);
				HashU64(H, TP.bIsParameterPack ? 1u : 0u);
				HashStr(H, TP.ValueTypeName);
				HashStr(H, TP.DefaultTypeName);
				HashStr(H, TP.DefaultSource);
				HashStr(H, TP.ConceptConstraintName);
			}
		}

		void Hash081AstExtensions(std::uint64_t& H, const FStmt* Body, const FExpr* RootExpr)
		{
			const auto OnExpr = [&](const FExpr& E)
			{
				switch (E.Kind)
				{
				case EExprKind::ArrayInit:
				{
					const auto& A = static_cast<const FArrayInitExpr&>(E);
					HashU64(H, (A.bHasTrailingComma ? 1u : 0u) | (A.bIsDesignated ? 2u : 0u));
					HashU64(H, A.DesignatedEntries.size());
					for (const auto& D : A.DesignatedEntries)
					{
						HashStr(H, D.FieldName);
						HashU64(H, D.Value ? 1u : 0u);
					}
					break;
				}
				case EExprKind::Lambda:
				{
					const auto& L = static_cast<const FLambdaExpr&>(E);
					HashTemplateParamList(H, L.TemplateParameters);
					HashStr(H, L.RequiresClause.ConditionSource);
					HashPlaceholderSpec(H, L.ReturnPlaceholder);
					HashU64(H, L.TrailingReturnArrowLocation.Line != 0 ? 1u : 0u);
					for (const auto& P : L.Parameters)
					{
						HashU64(H, (P.bIsParameterPack ? 1u : 0u) | (P.bIsShorthandAuto ? 2u : 0u));
						HashPlaceholderSpec(H, P.TypePlaceholder);
						HashU64(H, static_cast<std::uint64_t>(P.InitializerKind));
					}
					break;
				}
				case EExprKind::PackExpansion:
					HashU64(H, 0x5041434Bull);
					break;
				case EExprKind::SizeofPack:
					HashStr(H, static_cast<const FSizeofPackExpr&>(E).PackName);
					break;
				case EExprKind::Fold:
				{
					const auto& F = static_cast<const FFoldExpr&>(E);
					HashU64(H, static_cast<std::uint64_t>(F.FoldKind));
					HashU64(H, static_cast<std::uint64_t>(F.Op));
					HashU64(H, F.Init ? 1u : 0u);
					break;
				}
				default:
					break;
				}
			};
			const auto OnStmt = [&](const FStmt& S)
			{
				switch (S.Kind)
				{
				case EStmtKind::VarDecl:
				{
					const auto& V = static_cast<const FVarDeclStmt&>(S);
					HashU64(H, static_cast<std::uint64_t>(V.InitializerKind));
					HashPlaceholderSpec(H, V.TypePlaceholder);
					break;
				}
				case EStmtKind::StructuredBinding:
				{
					const auto& SB = static_cast<const FStructuredBindingStmt&>(S);
					HashPlaceholderSpec(H, SB.Placeholder);
					HashU64(H, (SB.bIsConst ? 1u : 0u) | (SB.bIsRef ? 2u : 0u));
					HashU64(H, static_cast<std::uint64_t>(SB.InitializerKind));
					HashU64(H, SB.Names.size());
					for (const auto& N : SB.Names) HashStr(H, N.Name);
					break;
				}
				case EStmtKind::ForEach:
				{
					const auto& FE = static_cast<const FForEachStmt&>(S);
					HashPlaceholderSpec(H, FE.ElementPlaceholder);
					HashU64(H, FE.StructuredBindings.size());
					for (const auto& N : FE.StructuredBindings) HashStr(H, N.Name);
					break;
				}
				case EStmtKind::If:
					HashU64(H, static_cast<const FIfStmt&>(S).Init ? 1u : 0u);
					break;
				case EStmtKind::Switch:
					HashU64(H, static_cast<const FSwitchStmt&>(S).Init ? 1u : 0u);
					break;
				default:
					break;
				}
			};
			if (Body)
			{
				VisitStatementNodes(*Body, OnExpr, OnStmt);
			}
			else if (RootExpr)
			{
				VisitExpressionNodes(*RootExpr, OnExpr, OnStmt);
			}
		}

		bool TypeTextHasDeducedOrDecltypePlaceholder(const std::string_view TypeText) noexcept
		{
			if (TypeText.empty()) return false;
			const auto IsIdentChar = [](const unsigned char C) noexcept
			{
				return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') ||
				    (C >= '0' && C <= '9') || C == '_';
			};
			for (std::size_t I = 0; I < TypeText.size();)
			{
				if (!IsIdentChar(static_cast<unsigned char>(TypeText[I])))
				{
					++I;
					continue;
				}
				const std::size_t Start = I;
				while (I < TypeText.size() && IsIdentChar(static_cast<unsigned char>(TypeText[I])))
				{
					++I;
				}
				const std::string_view Tok = TypeText.substr(Start, I - Start);
				if (Tok == "auto" || Tok == "decltype")
				{
					return true;
				}
			}
			return false;
		}

		template <typename FnT>
		void ForEachNameVariant(const std::string_view Raw, FnT&& Callback)
		{
			if (Raw.empty()) return;
			const auto AddOne = [&](const std::string_view S)
			{
				if (S.empty() || IsPrimitiveOrKeyword(S)) return;
				Callback(S);
				if (const auto Sep = S.rfind('\x1F'); Sep != std::string_view::npos && Sep + 1 < S.size())
				{
					const auto Sub = S.substr(Sep + 1);
					if (!IsPrimitiveOrKeyword(Sub)) Callback(Sub);
				}
				if (const auto Dot = S.rfind('.'); Dot != std::string_view::npos && Dot + 1 < S.size())
				{
					const auto Sub = S.substr(Dot + 1);
					if (!IsPrimitiveOrKeyword(Sub)) Callback(Sub);
				}
				if (const auto Colon = S.rfind("::"); Colon != std::string_view::npos && Colon + 2 < S.size())
				{
					const auto Sub = S.substr(Colon + 2);
					if (!IsPrimitiveOrKeyword(Sub)) Callback(Sub);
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

		template <typename FnT>
		void ForEachExprNodeIdentifier(const FExpr& E, FnT&& Callback)
		{
			switch (E.Kind)
			{
			case EExprKind::Identifier:
			{
				const auto& Id = static_cast<const FIdentifierExpr&>(E);
				ForEachNameVariant(Id.Name, Callback);
				for (const auto& Ta : Id.TypeArgs) ForEachNameVariant(Ta, Callback);
				break;
			}
			case EExprKind::Call:
			{
				const auto& Call = static_cast<const FCallExpr&>(E);
				ForEachNameVariant(Call.Callee, Callback);
				for (const auto& Ta : Call.TypeArgs) ForEachNameVariant(Ta, Callback);
				for (const auto& Arg : Call.Arguments)
				{
					if (Arg && Arg->Kind == EExprKind::StringLiteral)
					{
						ForEachNameVariant(static_cast<const FStringLiteralExpr&>(*Arg).Value, Callback);
					}
				}
				break;
			}
			case EExprKind::MethodCall:
			{
				const auto& Call = static_cast<const FMethodCallExpr&>(E);
				ForEachNameVariant(Call.Method, Callback);
				for (const auto& Ta : Call.TypeArgs) ForEachNameVariant(Ta, Callback);
				break;
			}
			case EExprKind::MemberAccess:
			{
				const auto& Mem = static_cast<const FMemberAccessExpr&>(E);
				ForEachNameVariant(Mem.Member, Callback);
				for (const auto& Ta : Mem.TypeArgs) ForEachNameVariant(Ta, Callback);
				break;
			}
			case EExprKind::ArrayInit:
			{
				const auto& A = static_cast<const FArrayInitExpr&>(E);
				ForEachNameVariant(A.TypeName, Callback);
				for (const auto& D : A.DesignatedEntries)
				{
					ForEachNameVariant(D.FieldName, Callback);
				}
				break;
			}
			case EExprKind::MapInit:
				ForEachNameVariant(static_cast<const FMapInitExpr&>(E).TypeName, Callback);
				break;
			case EExprKind::Lambda:
			{
				const auto& L = static_cast<const FLambdaExpr&>(E);
				ForEachNameVariant(L.ReturnType, Callback);
				for (const auto& P : L.Parameters) ForEachNameVariant(P.TypeName, Callback);
				for (const auto& TP : L.TemplateParameters.GetParameters())
				{
					ForEachNameVariant(TP.ConceptConstraintName, Callback);
					ForEachNameVariant(TP.ValueTypeName, Callback);
					ForEachNameVariant(TP.DefaultTypeName, Callback);
				}
				if (L.RequiresClause.Condition)
				{
					ForEachNameVariant(L.RequiresClause.ConditionSource, Callback);
				}
				break;
			}
			case EExprKind::SizeofPack:
				ForEachNameVariant(static_cast<const FSizeofPackExpr&>(E).PackName, Callback);
				break;
			case EExprKind::Requires:
			{
				const auto& R = static_cast<const FRequiresExpr&>(E);
				for (const auto& P : R.Parameters) ForEachNameVariant(P.TypeName, Callback);
				for (const auto& Item : R.Items)
				{
					if (Item.bHasResultType) ForEachNameVariant(Item.ExpectedResultType, Callback);
				}
				break;
			}
			default:
				break;
			}
		}

		template <typename FnT>
		void ForEachStmtNodeIdentifier(const FStmt& S, FnT&& Callback)
		{
			switch (S.Kind)
			{
			case EStmtKind::VarDecl:
				ForEachNameVariant(static_cast<const FVarDeclStmt&>(S).TypeName, Callback);
				break;
			case EStmtKind::TypeAlias:
				ForEachNameVariant(static_cast<const FTypeAliasStmt&>(S).TypeName, Callback);
				break;
			case EStmtKind::Try:
				for (const auto& C : static_cast<const FTryStmt&>(S).Catches)
				{
					ForEachNameVariant(C.TypeName, Callback);
				}
				break;
			case EStmtKind::ForEach:
			{
				const auto& Fe = static_cast<const FForEachStmt&>(S);
				ForEachNameVariant(Fe.ElementTypeName, Callback);
				ForEachNameVariant(Fe.KeyTypeName, Callback);
				break;
			}
			default:
				break;
			}
		}

		template <typename FnT>
		void ForEachBodyIdentifier(const FBlockStmt& Body, FnT&& Callback)
		{
			VisitBlockNodes(Body,
			    [&](const FExpr& E) { ForEachExprNodeIdentifier(E, Callback); },
			    [&](const FStmt& S) { ForEachStmtNodeIdentifier(S, Callback); });
		}

		template <typename FnT>
		void ForEachExpressionIdentifier(const FExpr& Expr, FnT&& Callback)
		{
			VisitExpressionNodes(Expr,
			    [&](const FExpr& E) { ForEachExprNodeIdentifier(E, Callback); },
			    [&](const FStmt& S) { ForEachStmtNodeIdentifier(S, Callback); });
		}

		std::uint64_t ComputeRelativeLocationDigest(
		    const FBlockStmt& Body,
		    const FSourceLocation& Origin,
		    bool& OutAllowShift)
		{
			std::uint64_t H = FnvOffsetBasis;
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
			    [&](const FExpr& E) { RecordLoc(E.Location); },
			    [&](const FStmt& S) { RecordLoc(S.Location); });
			return H == 0 ? 1u : H;
		}

		using FNameId = std::uint32_t;
		using FModuleId = std::uint32_t;

		// Thread-local generation-stamped traversal scratch (zero per-function heap churn).
		struct FProofTraversalScratch
		{
			std::uint64_t Gen = 0;
			std::vector<std::uint64_t> ReachedNameGen;
			std::vector<std::uint64_t> DenseSeenNameModGen;
			std::unordered_set<std::uint64_t> SparseSeenNameMod;

			std::vector<std::uint64_t> ReachedFnGen, ExpandedFnGen, EmittedFnGen;
			std::vector<std::uint64_t> ReachedConceptGen, ExpandedConceptGen, EmittedConceptGen;
			std::vector<std::uint64_t> ExpandedNativeGen, EmittedNativeGen;
			std::vector<std::uint64_t> EmittedGlobalGen;
			std::vector<std::uint64_t> ExpandedTlvGen, EmittedTlvGen;
			std::vector<std::uint64_t> ReachedAliasGen, ExpandedAliasGen, EmittedAliasGen;
			std::vector<std::uint64_t> ExpandedHostAliasGen, EmittedHostAliasGen;
			std::vector<std::uint64_t> ReachedStructGen, ExpandedStructGen, EmittedStructGen;
			std::vector<std::uint64_t> ReachedClassGen, ExpandedClassGen, EmittedClassGen;
			std::vector<std::uint64_t> EmittedInterfaceGen;
			std::vector<std::uint64_t> ExpandedModTypeGen, EmittedModTypeGen;
			std::vector<std::uint64_t> EmittedHostTypeGen;
			std::vector<std::uint64_t> EmittedEnumGen;

			std::vector<std::pair<FNameId, FModuleId>> Queue;
			std::vector<FNameId> ReachedNameIds;

			void BeginTraversal(
			    const std::size_t NumNames,
			    const std::size_t NumModules,
			    const std::size_t NumFns,
			    const std::size_t NumConcepts,
			    const std::size_t NumNatives,
			    const std::size_t NumGlobals,
			    const std::size_t NumTlvs,
			    const std::size_t NumAliases,
			    const std::size_t NumHostAliases,
			    const std::size_t NumStructs,
			    const std::size_t NumClasses,
			    const std::size_t NumInterfaces,
			    const std::size_t NumModTypes,
			    const std::size_t NumHostTypes,
			    const std::size_t NumEnums)
			{
				++Gen;
				if (Gen == 0)
				{
					Gen = 1;
					std::fill(ReachedNameGen.begin(), ReachedNameGen.end(), 0u);
					std::fill(DenseSeenNameModGen.begin(), DenseSeenNameModGen.end(), 0u);
					std::fill(ReachedFnGen.begin(), ReachedFnGen.end(), 0u);
					std::fill(ExpandedFnGen.begin(), ExpandedFnGen.end(), 0u);
					std::fill(EmittedFnGen.begin(), EmittedFnGen.end(), 0u);
					std::fill(ReachedConceptGen.begin(), ReachedConceptGen.end(), 0u);
					std::fill(ExpandedConceptGen.begin(), ExpandedConceptGen.end(), 0u);
					std::fill(EmittedConceptGen.begin(), EmittedConceptGen.end(), 0u);
					std::fill(ExpandedNativeGen.begin(), ExpandedNativeGen.end(), 0u);
					std::fill(EmittedNativeGen.begin(), EmittedNativeGen.end(), 0u);
					std::fill(EmittedGlobalGen.begin(), EmittedGlobalGen.end(), 0u);
					std::fill(ExpandedTlvGen.begin(), ExpandedTlvGen.end(), 0u);
					std::fill(EmittedTlvGen.begin(), EmittedTlvGen.end(), 0u);
					std::fill(ReachedAliasGen.begin(), ReachedAliasGen.end(), 0u);
					std::fill(ExpandedAliasGen.begin(), ExpandedAliasGen.end(), 0u);
					std::fill(EmittedAliasGen.begin(), EmittedAliasGen.end(), 0u);
					std::fill(ExpandedHostAliasGen.begin(), ExpandedHostAliasGen.end(), 0u);
					std::fill(EmittedHostAliasGen.begin(), EmittedHostAliasGen.end(), 0u);
					std::fill(ReachedStructGen.begin(), ReachedStructGen.end(), 0u);
					std::fill(ExpandedStructGen.begin(), ExpandedStructGen.end(), 0u);
					std::fill(EmittedStructGen.begin(), EmittedStructGen.end(), 0u);
					std::fill(ReachedClassGen.begin(), ReachedClassGen.end(), 0u);
					std::fill(ExpandedClassGen.begin(), ExpandedClassGen.end(), 0u);
					std::fill(EmittedClassGen.begin(), EmittedClassGen.end(), 0u);
					std::fill(EmittedInterfaceGen.begin(), EmittedInterfaceGen.end(), 0u);
					std::fill(ExpandedModTypeGen.begin(), ExpandedModTypeGen.end(), 0u);
					std::fill(EmittedModTypeGen.begin(), EmittedModTypeGen.end(), 0u);
					std::fill(EmittedHostTypeGen.begin(), EmittedHostTypeGen.end(), 0u);
					std::fill(EmittedEnumGen.begin(), EmittedEnumGen.end(), 0u);
				}
				const auto EnsureSize = [](std::vector<std::uint64_t>& V, const std::size_t Need)
				{
					if (V.size() < Need) V.resize(Need, 0u);
				};
				EnsureSize(ReachedNameGen, NumNames);
				const std::uint64_t DenseProduct = static_cast<std::uint64_t>(NumNames) * static_cast<std::uint64_t>(NumModules);
				if (DenseProduct <= 262144u)
				{
					EnsureSize(DenseSeenNameModGen, static_cast<std::size_t>(DenseProduct));
				}
				else
				{
					SparseSeenNameMod.clear();
				}
				EnsureSize(ReachedFnGen, NumFns);
				EnsureSize(ExpandedFnGen, NumFns);
				EnsureSize(EmittedFnGen, NumFns);
				EnsureSize(ReachedConceptGen, NumConcepts);
				EnsureSize(ExpandedConceptGen, NumConcepts);
				EnsureSize(EmittedConceptGen, NumConcepts);
				EnsureSize(ExpandedNativeGen, NumNatives);
				EnsureSize(EmittedNativeGen, NumNatives);
				EnsureSize(EmittedGlobalGen, NumGlobals);
				EnsureSize(ExpandedTlvGen, NumTlvs);
				EnsureSize(EmittedTlvGen, NumTlvs);
				EnsureSize(ReachedAliasGen, NumAliases);
				EnsureSize(ExpandedAliasGen, NumAliases);
				EnsureSize(EmittedAliasGen, NumAliases);
				EnsureSize(ExpandedHostAliasGen, NumHostAliases);
				EnsureSize(EmittedHostAliasGen, NumHostAliases);
				EnsureSize(ReachedStructGen, NumStructs);
				EnsureSize(ExpandedStructGen, NumStructs);
				EnsureSize(EmittedStructGen, NumStructs);
				EnsureSize(ReachedClassGen, NumClasses);
				EnsureSize(ExpandedClassGen, NumClasses);
				EnsureSize(EmittedClassGen, NumClasses);
				EnsureSize(EmittedInterfaceGen, NumInterfaces);
				EnsureSize(ExpandedModTypeGen, NumModTypes);
				EnsureSize(EmittedModTypeGen, NumModTypes);
				EnsureSize(EmittedHostTypeGen, NumHostTypes);
				EnsureSize(EmittedEnumGen, NumEnums);

				Queue.clear();
				ReachedNameIds.clear();
			}
		};

		thread_local FProofTraversalScratch ThreadProofScratch;
	} // namespace

	struct VeroScriptCompiler::FSymbolProofIndex
	{
		struct FMethodProofNode
		{
			FNameId SimpleNameId = 0;
			bool bAlwaysRelevant = false;
			std::uint64_t CanonicalDigest = 0;
		};

		struct FFreeFnNode
		{
			FModuleId ModuleId = 0;
			bool bExported = false;
			std::uint64_t CanonicalDigest = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FConceptNode
		{
			FModuleId ModuleId = 0;
			bool bExported = false;
			std::uint64_t CanonicalDigest = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FNativeNode
		{
			std::uint64_t BaseDigest = 0; // signature + origin + HostTypeName (without module-specific env access)
			std::string ProviderId;
			std::vector<FNameId> OutgoingNames;
		};

		struct FGlobalNode
		{
			FModuleId ModuleId = 0;
			std::uint64_t CanonicalDigest = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FTlvNode
		{
			FModuleId ModuleId = 0;
			std::uint64_t CanonicalDigest = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FAliasNode
		{
			FModuleId ModuleId = 0;
			bool bExported = false;
			std::uint64_t CanonicalDigest = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FHostAliasNode
		{
			std::uint64_t CanonicalDigest = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FStructNode
		{
			FModuleId ModuleId = 0;
			bool bExported = false;
			std::uint64_t HeaderFieldsCtorsDigest = 0;
			std::vector<FMethodProofNode> Methods;
			std::vector<FNameId> OutgoingNames;
		};

		struct FClassNode
		{
			FModuleId ModuleId = 0;
			bool bExported = false;
			std::uint64_t HeaderFieldsCtorsDigest = 0;
			std::vector<FMethodProofNode> Methods;
			std::vector<FNameId> OutgoingNames;
		};

		struct FInterfaceNode
		{
			FModuleId ModuleId = 0;
			bool bExported = false;
			std::uint64_t HeaderDigest = 0;
			std::vector<FMethodProofNode> Methods;
		};

		struct FModTypeNode
		{
			std::uint16_t TypeIndex = 0;
			std::uint64_t LayoutFingerprint = 0;
			std::vector<FNameId> OutgoingNames;
		};

		struct FHostTypeNode
		{
			std::uint64_t CanonicalDigest = 0;
		};

		struct FEnumNode
		{
			std::uint64_t CanonicalDigest = 0;
		};

		// Layer A interned name & module tables.
		// InternedNames[0] is always empty. Persistent digests NEVER serialize FNameId or FModuleId.
		std::vector<std::string> InternedNames;
		std::unordered_map<std::string, FNameId> NameToId;

		std::vector<std::string> ModulePaths;
		std::unordered_map<std::string, FModuleId> ModuleToId;
		std::vector<std::uint64_t> ModuleImportsAndVisDigest;
		// Flattened [DeclMod * NumModules + FromMod]: bit 0 = exported access, bit 1 = non-exported access.
		std::vector<std::uint8_t> VisibilityMatrix;
		std::vector<std::string> ModuleSourceOwners;

		std::vector<FFreeFnNode> FreeFunctions;
		std::vector<FConceptNode> Concepts;
		std::vector<FNativeNode> Natives;
		std::vector<FGlobalNode> Globals;
		std::vector<FTlvNode> TopLevelVarDecls;
		std::vector<FAliasNode> Aliases;
		std::vector<FHostAliasNode> HostAliases;
		std::vector<FStructNode> Structs;
		std::vector<FClassNode> Classes;
		std::vector<FInterfaceNode> Interfaces;
		std::vector<FModTypeNode> ModuleTypes;
		std::vector<FHostTypeNode> HostTypes;
		std::vector<FEnumNode> Enums;

		// Dense buckets indexed by FNameId.
		std::vector<std::vector<std::uint32_t>> FreeFunctionsByName;
		std::vector<std::vector<std::uint32_t>> ConceptsByName;
		std::vector<std::vector<std::uint32_t>> NativesByName;
		std::vector<std::vector<std::uint32_t>> GlobalsByName;
		std::vector<std::vector<std::uint32_t>> TopLevelVarDeclsByName;
		std::vector<std::vector<std::uint32_t>> AliasesByName;
		std::vector<std::vector<std::uint32_t>> HostAliasesByName;
		std::vector<std::vector<std::uint32_t>> StructsByName;
		std::vector<std::vector<std::uint32_t>> ClassesByName;
		std::vector<std::vector<std::uint32_t>> InterfacesByName;
		std::vector<std::vector<std::uint32_t>> ModuleTypesByName;
		std::vector<std::vector<std::uint32_t>> HostTypesByName;
		std::vector<std::vector<std::uint32_t>> EnumsByName;
		std::vector<std::uint64_t> TypeMethodDigestByName;
		std::vector<std::uint64_t> MethodDeclDigestByName;

		// Canonical sorted name IDs (by InternedNames[id]) for ProgramSurfaceDigest.
		std::vector<FNameId> SortedNameIds;

		// INC-06: pre-indexed native descriptor lookup.
		const std::vector<FNativeFunction>* IndexedActiveNatives = nullptr;
		std::size_t IndexedActiveNativeCount = 0;
		std::unordered_map<std::string, std::vector<FBytecodeNativeReference>> ActiveNativeRefsByName;

		FNameId LookupNameId(const std::string_view S) const
		{
			if (S.empty()) return 0;
			const auto It = NameToId.find(std::string(S));
			return It == NameToId.end() ? 0 : It->second;
		}

		FModuleId LookupModuleId(const std::string& M) const
		{
			const auto It = ModuleToId.find(M);
			return It == ModuleToId.end() ? 0 : It->second;
		}

		bool CanAccess(const FModuleId DeclMod, const bool bExported, const FModuleId FromMod) const noexcept
		{
			const std::size_t N = ModulePaths.size();
			if (DeclMod >= N || FromMod >= N) return false;
			const std::uint8_t Mask = VisibilityMatrix[static_cast<std::size_t>(DeclMod) * N + FromMod];
			return bExported ? ((Mask & 1u) != 0) : ((Mask & 2u) != 0);
		}
	};

	VeroScriptCompiler::FProgramEmissionGeneration VeroScriptCompiler::CaptureCurrentEmissionGeneration() const
	{
		FProgramEmissionGeneration Gen;
		Gen.LayoutGeneration = LayoutMutationGeneration;
		if (!Module)
		{
			return Gen;
		}
		Gen.TypeCount = Module->Types.size();
		Gen.InterfaceCount = Module->Interfaces.size();
		Gen.EnumCount = Module->Enums.size();

		if (Module->Functions.size() < TrackedEmissionFunctionWatermark)
		{
			TrackedEmissionFunctionWatermark = 0;
			TrackedEmissionNonClosureFunctions = 0;
			TrackedEmissionVirtualFunctions = 0;
		}
		for (std::size_t I = TrackedEmissionFunctionWatermark; I < Module->Functions.size(); ++I)
		{
			const auto& Fn = Module->Functions[I];
			if (Fn.bIsMethod && Fn.OwnerTypeIndex < Module->Types.size())
			{
				++TrackedEmissionNonClosureFunctions;
			}
			if (Fn.bIsVirtual)
			{
				++TrackedEmissionVirtualFunctions;
			}
		}
		TrackedEmissionFunctionWatermark = Module->Functions.size();
		Gen.NonClosureFunctionCount = TrackedEmissionNonClosureFunctions;
		Gen.VirtualFunctionCount = TrackedEmissionVirtualFunctions;

		if (Module->GlobalNames.size() < TrackedEmissionGlobalWatermark)
		{
			TrackedEmissionGlobalWatermark = 0;
			TrackedEmissionNonLocalStaticGlobals = 0;
		}
		for (std::size_t I = TrackedEmissionGlobalWatermark; I < Module->GlobalNames.size(); ++I)
		{
			const bool bIsLocalStatic = I < Module->GlobalMetadata.size() && Module->GlobalMetadata[I].bLocalStatic;
			if (!bIsLocalStatic)
			{
				++TrackedEmissionNonLocalStaticGlobals;
			}
		}
		TrackedEmissionGlobalWatermark = Module->GlobalNames.size();
		Gen.NonLocalStaticGlobalCount = TrackedEmissionNonLocalStaticGlobals;
		return Gen;
	}

	std::uint64_t VeroScriptCompiler::ComputeEmissionHostFingerprint() const
	{
		std::uint64_t H = FnvOffsetBasis;
		HashStr(H, EmissionProofDomain);
		// INC-05: Rely on per-function SymbolProofDigest & DescribeNativeFunction checks rather
		// than coarse global ActiveBindings revision / ActiveNatives count invalidation.
		HashU64(H, bEmitCoroutineBytecode ? 1u : 0u);
		const auto& Lim = ActiveProgram ? ActiveProgram->ConstantEvaluationLimits : ConstantEvaluationLimits;
		HashU64(H, Lim.MaxWork);
		HashU64(H, Lim.MaxCallDepth);
		HashU64(H, Lim.MaxExpressionDepth);
		HashU64(H, Lim.MaxMemoryBytes);
		HashU64(H, Lim.MaxCacheBytes);
		return H == 0 ? 1u : H;
	}

	std::uint64_t VeroScriptCompiler::ComputeFunctionBodySemanticHash(
	    const FBlockStmt& Body,
	    const std::vector<FFunctionParam>& Parameters) const
	{
		std::uint64_t H = ComputeCallableSemanticIdentity(&Body, nullptr, false);
		Hash081AstExtensions(H, &Body, nullptr);
		for (const auto& P : Parameters)
		{
			HashStr(H, P.Name);
			HashStr(H, P.TypeName);
			HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) |
			    (P.DefaultValue ? 8u : 0u) | (P.bIsParameterPack ? 16u : 0u) | (P.bIsShorthandAuto ? 32u : 0u));
			HashPlaceholderSpec(H, P.TypePlaceholder);
			HashU64(H, static_cast<std::uint64_t>(P.InitializerKind));
			HashDeclMeta(H, P.DeclMeta);
			if (P.DefaultValue)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get(), false));
				Hash081AstExtensions(H, nullptr, P.DefaultValue.get());
			}
		}
		return H == 0 ? 1u : H;
	}

	std::uint64_t VeroScriptCompiler::ComputeParameterScopeDigest(
	    const std::string& ReturnType,
	    const std::vector<FFunctionParam>& Parameters) const
	{
		std::uint64_t H = FnvOffsetBasis;
		HashStr(H, "proof:v3:params");
		HashStr(H, ReturnType);
		HashU64(H, Parameters.size());
		for (const auto& P : Parameters)
		{
			HashStr(H, P.Name);
			HashStr(H, P.TypeName);
			HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) |
			    (P.DefaultValue ? 8u : 0u) | (P.bIsParameterPack ? 16u : 0u) | (P.bIsShorthandAuto ? 32u : 0u));
			HashPlaceholderSpec(H, P.TypePlaceholder);
			HashU64(H, static_cast<std::uint64_t>(P.InitializerKind));
			HashDeclMeta(H, P.DeclMeta);
			if (P.DefaultValue)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get(), false));
				Hash081AstExtensions(H, nullptr, P.DefaultValue.get());
			}
		}
		return H == 0 ? 1u : H;
	}

	bool VeroScriptCompiler::IsFunctionEligibleForSurfaceProof(
	    const std::string& ReturnType,
	    const std::vector<FFunctionParam>& Parameters,
	    const FBlockStmt& Body) const
	{
		if (TypeTextHasDeducedOrDecltypePlaceholder(ReturnType))
		{
			return false;
		}
		for (const auto& P : Parameters)
		{
			if (P.bIsParameterPack || P.bIsShorthandAuto || P.TypePlaceholder.IsPlaceholder() ||
			    TypeTextHasDeducedOrDecltypePlaceholder(P.TypeName))
			{
				return false;
			}
		}
		// Conservative guard for 0.8.1 new syntax in body (decltype, explicit template lambdas,
		// packs/folds, designated initializers, structured bindings).
		bool bHasGuardedSyntax = false;
		VisitBlockNodes(Body,
		    [&](const FExpr& E)
		    {
			    if (bHasGuardedSyntax) return;
			    if (E.Kind == EExprKind::Lambda)
			    {
				    const auto& L = static_cast<const FLambdaExpr&>(E);
				    if (!L.TemplateParameters.IsEmpty() || !L.RequiresClause.ConditionSource.empty() ||
				        L.ReturnPlaceholder.IsPlaceholder() ||
				        TypeTextHasDeducedOrDecltypePlaceholder(L.ReturnType))
				    {
					    bHasGuardedSyntax = true;
					    return;
				    }
				    for (const auto& P : L.Parameters)
				    {
					    if (P.bIsParameterPack || P.bIsShorthandAuto || P.TypePlaceholder.IsPlaceholder() ||
					        TypeTextHasDeducedOrDecltypePlaceholder(P.TypeName))
					    {
						    bHasGuardedSyntax = true;
						    return;
					    }
				    }
			    }
			    else if (E.Kind == EExprKind::PackExpansion || E.Kind == EExprKind::SizeofPack || E.Kind == EExprKind::Fold)
			    {
				    bHasGuardedSyntax = true;
			    }
			    else if (E.Kind == EExprKind::ArrayInit && static_cast<const FArrayInitExpr&>(E).bIsDesignated)
			    {
				    bHasGuardedSyntax = true;
			    }
		    },
		    [&](const FStmt& S)
		    {
			    if (bHasGuardedSyntax) return;
			    if (S.Kind == EStmtKind::VarDecl)
			    {
				    const auto& V = static_cast<const FVarDeclStmt&>(S);
				    if (V.TypePlaceholder.Kind == EPlaceholderKind::DecltypeAuto ||
				        V.TypeName.find("decltype") != std::string::npos)
				    {
					    bHasGuardedSyntax = true;
				    }
			    }
			    else if (S.Kind == EStmtKind::StructuredBinding)
			    {
				    bHasGuardedSyntax = true;
			    }
		    });
		return !bHasGuardedSyntax;
	}

	void VeroScriptCompiler::EnsureSymbolProofIndex() const
	{
		if (!ActiveProgram || !Module)
		{
			if (Module)
			{
				EnsureLayoutFingerprintIndex();
			}
			return;
		}
		const FProgramEmissionGeneration CurrentGen = CaptureCurrentEmissionGeneration();
		if (SymbolProofIndex && SymbolProofGeneration == CurrentGen)
		{
			EnsureLayoutFingerprintIndex();
			return;
		}

		EnsureLayoutFingerprintIndex();
		++EmissionProofStats.SymbolProofIndexBuilds;

		auto Idx = std::make_shared<FSymbolProofIndex>();
		Idx->InternedNames.emplace_back(); // 0 = empty/invalid
		Idx->ModulePaths.emplace_back();   // 0 = empty module path
		Idx->ModuleToId.emplace(std::string{}, 0u);

		const auto InternName = [&](const std::string_view Name) -> FNameId
		{
			if (Name.empty()) return 0;
			std::string Key(Name);
			const auto [It, Inserted] = Idx->NameToId.emplace(Key, static_cast<FNameId>(Idx->InternedNames.size()));
			if (Inserted)
			{
				Idx->InternedNames.push_back(std::move(Key));
			}
			return It->second;
		};
		const auto InternModule = [&](const std::string& Mod) -> FModuleId
		{
			const auto [It, Inserted] = Idx->ModuleToId.emplace(Mod, static_cast<FModuleId>(Idx->ModulePaths.size()));
			if (Inserted)
			{
				Idx->ModulePaths.push_back(Mod);
			}
			return It->second;
		};

		// Collect all modules appearing in program & module.
		InternModule(ActiveProgram->EntryModulePath);
		for (const auto& Imp : ActiveProgram->Imports)
		{
			InternModule(Imp.ImporterModulePath);
			InternModule(Imp.ResolvedPath);
		}
		for (const auto& U : ActiveProgram->UsingNamespaces) InternModule(U.ModulePath);
		for (const auto& Fn : ActiveProgram->Functions) InternModule(Fn.ModulePath);
		for (const auto& C : ActiveProgram->Concepts) InternModule(C.ModulePath);
		for (const auto& A : ActiveProgram->TypeAliases) InternModule(A.ModulePath);
		for (const auto& S : ActiveProgram->Structs) InternModule(S.ModulePath);
		for (const auto& C : ActiveProgram->Classes) InternModule(C.ModulePath);
		for (const auto& I : ActiveProgram->Interfaces) InternModule(I.ModulePath);
		for (const auto& M : Module->GlobalMetadata) InternModule(M.ModulePath);
		for (const auto& Stmt : ActiveProgram->TopLevelStatements)
		{
			if (!Stmt) continue;
			if (Stmt->Kind == EStmtKind::VarDecl)
			{
				InternModule(static_cast<const FVarDeclStmt&>(*Stmt).ModulePath);
			}
			else if (Stmt->Kind == EStmtKind::VarDeclGroup)
			{
				for (const auto& V : static_cast<const FVarDeclGroupStmt&>(*Stmt).Declarations)
				{
					if (V) InternModule(V->ModulePath);
				}
			}
		}

		// Precompute module visibility matrix & per-module imports/using-namespace digests.
		const std::size_t NumMods = Idx->ModulePaths.size();
		Idx->VisibilityMatrix.assign(NumMods * NumMods, 0u);
		Idx->ModuleImportsAndVisDigest.assign(NumMods, FnvOffsetBasis);
		Idx->ModuleSourceOwners.resize(NumMods);

		std::vector<std::vector<const FImportDecl*>> ImportsByMod(NumMods);
		for (const auto& Imp : ActiveProgram->Imports)
		{
			ImportsByMod[InternModule(Imp.ImporterModulePath)].push_back(&Imp);
		}
		std::vector<std::vector<const FUsingNamespaceDecl*>> UsingNsByMod(NumMods);
		for (const auto& UsingNs : ActiveProgram->UsingNamespaces)
		{
			UsingNsByMod[InternModule(UsingNs.ModulePath)].push_back(&UsingNs);
		}

		for (std::size_t M = 0; M < NumMods; ++M)
		{
			const std::string& ModPath = Idx->ModulePaths[M];
			for (std::size_t From = 0; From < NumMods; ++From)
			{
				const std::string& FromPath = Idx->ModulePaths[From];
				std::uint8_t Mask = 0u;
				if (CanAccessSymbol(ModPath, true, FromPath)) Mask |= 1u;
				if (CanAccessSymbol(ModPath, false, FromPath)) Mask |= 2u;
				Idx->VisibilityMatrix[M * NumMods + From] = Mask;
			}
			std::uint64_t MH = FnvOffsetBasis;
			for (const FImportDecl* Imp : ImportsByMod[M])
			{
				HashStr(MH, "imp");
				HashStr(MH, Imp->Path);
				HashStr(MH, Imp->ResolvedPath);
				HashU64(MH, Imp->bReExport ? 1u : 0u);
			}
			if (ActiveImportIndex)
			{
				const auto& Visible = ActiveImportIndex->VisibleFrom(ModPath);
				std::vector<std::string> SortedVisible(Visible.begin(), Visible.end());
				std::sort(SortedVisible.begin(), SortedVisible.end());
				HashU64(MH, SortedVisible.size());
				for (const auto& VM : SortedVisible)
				{
					HashStr(MH, "vis");
					HashStr(MH, VM);
				}
			}
			HashU64(MH, UsingNsByMod[M].size());
			for (const FUsingNamespaceDecl* UsingNs : UsingNsByMod[M])
			{
				HashStr(MH, "uns");
				HashStr(MH, UsingNs->ScopeNamespace);
				HashStr(MH, UsingNs->NamespaceName);
			}
			Idx->ModuleImportsAndVisDigest[M] = MH;

			if (ActiveProgram->ModuleEnvironment)
			{
				const auto& Env = *ActiveProgram->ModuleEnvironment;
				const auto& From = ModPath.empty() ? ActiveProgram->EntryModulePath : ModPath;
				const auto CapturedOwner = ActiveProgram->ModuleSourceOwners.find(From);
				Idx->ModuleSourceOwners[M] = CapturedOwner == ActiveProgram->ModuleSourceOwners.end()
				    ? Env.GetSourceOwner(From)
				    : CapturedOwner->second;
			}
		}

		// Helper to collect deduplicated outgoing FNameIds.
		const auto CollectOutgoingFromText = [&](const std::string_view Text, std::vector<FNameId>& Out)
		{
			ForEachNameVariant(Text, [&](const std::string_view N)
			{
				if (const FNameId Id = InternName(N); Id != 0) Out.push_back(Id);
			});
		};
		const auto CollectOutgoingFromExpr = [&](const FExpr& Expr, std::vector<FNameId>& Out)
		{
			ForEachExpressionIdentifier(Expr, [&](const std::string_view N)
			{
				if (const FNameId Id = InternName(N); Id != 0) Out.push_back(Id);
			});
		};
		const auto CollectOutgoingFromBody = [&](const FBlockStmt& Body, std::vector<FNameId>& Out)
		{
			ForEachBodyIdentifier(Body, [&](const std::string_view N)
			{
				if (const FNameId Id = InternName(N); Id != 0) Out.push_back(Id);
			});
		};
		const auto DedupeIds = [](std::vector<FNameId>& Vec)
		{
			if (Vec.size() <= 1) return;
			std::sort(Vec.begin(), Vec.end());
			Vec.erase(std::unique(Vec.begin(), Vec.end()), Vec.end());
		};

		// Temporary string-keyed maps during build; transferred to dense FNameId buckets after interning.
		std::vector<std::pair<FNameId, std::uint32_t>> FreeFnKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> ConceptKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> NativeKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> GlobalKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> TlvKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> AliasKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> HostAliasKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> StructKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> ClassKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> InterfaceKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> ModTypeKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> HostTypeKeys;
		std::vector<std::pair<FNameId, std::uint32_t>> EnumKeys;
		std::unordered_map<FNameId, std::uint64_t> TypeMethodDigestMap;
		std::unordered_map<FNameId, std::uint64_t> MethodDeclDigestMap;

		const auto AddKeyVariants = [&](std::vector<std::pair<FNameId, std::uint32_t>>& Pairs,
		                                const std::string& Full,
		                                const std::uint32_t NodeIdx)
		{
			const auto InsertKey = [&](const std::string_view Key)
			{
				if (const FNameId Id = InternName(Key); Id != 0)
				{
					Pairs.emplace_back(Id, NodeIdx);
				}
			};
			InsertKey(Full);
			const auto Angle = Full.find('<');
			const std::string_view Base = Angle == std::string::npos
			    ? std::string_view(Full)
			    : std::string_view(Full).substr(0, Angle);
			if (Base != Full) InsertKey(Base);
			if (const auto Sep = Base.rfind('\x1F'); Sep != std::string_view::npos && Sep + 1 < Base.size())
			{
				const std::string_view Sub = Base.substr(Sep + 1);
				InsertKey(Sub);
				if (const auto Dot = Sub.rfind('.'); Dot != std::string_view::npos && Dot + 1 < Sub.size())
				{
					InsertKey(Sub.substr(Dot + 1));
				}
				if (const auto Colon = Sub.rfind("::"); Colon != std::string_view::npos && Colon + 2 < Sub.size())
				{
					InsertKey(Sub.substr(Colon + 2));
				}
			}
			else
			{
				if (const auto Dot = Base.rfind('.'); Dot != std::string_view::npos && Dot + 1 < Base.size())
				{
					InsertKey(Base.substr(Dot + 1));
				}
				if (const auto Colon = Base.rfind("::"); Colon != std::string_view::npos && Colon + 2 < Base.size())
				{
					InsertKey(Base.substr(Colon + 2));
				}
			}
		};

		// Helper lambdas for canonical hashing of methods, ctors, fields.
		const auto ComputeMethodCanonicalDigest = [&](const FMethodDecl& M) -> std::uint64_t
		{
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, M.Name);
			HashStr(H, M.ReturnType);
			HashPlaceholderSpec(H, M.ReturnPlaceholder);
			HashU64(H, M.bHasTrailingReturn ? 1u : 0u);
			HashU64(H, static_cast<std::uint64_t>(M.Access));
			HashU64(H, (M.bIsConst ? 1u : 0u) | (M.bVirtual ? 2u : 0u) | (M.bIsStatic ? 4u : 0u) |
			    (M.bDeleted ? 8u : 0u) | (M.bPureVirtual ? 16u : 0u) | (M.bConstexpr ? 32u : 0u) |
			    (M.bOverride ? 64u : 0u) | (M.bFinal ? 128u : 0u));
			HashU64(H, M.Parameters.size());
			for (const auto& P : M.Parameters)
			{
				HashStr(H, P.Name);
				HashStr(H, P.TypeName);
				HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) |
				    (P.DefaultValue ? 8u : 0u) | (P.bIsParameterPack ? 16u : 0u) | (P.bIsShorthandAuto ? 32u : 0u));
				HashPlaceholderSpec(H, P.TypePlaceholder);
				HashDeclMeta(H, P.DeclMeta);
				if (P.DefaultValue)
				{
					HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get(), false));
					Hash081AstExtensions(H, nullptr, P.DefaultValue.get());
				}
			}
			HashDeclMeta(H, M.DeclMeta);
			HashStr(H, M.RequiresClause.ConditionSource);
			if (M.RequiresClause.Condition)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, M.RequiresClause.Condition.get(), false));
				Hash081AstExtensions(H, nullptr, M.RequiresClause.Condition.get());
			}
			HashTemplateParamList(H, M.TemplateParameters);
			const bool bBodyAffectsCallers = M.bConstexpr ||
			    M.ReturnPlaceholder.IsPlaceholder() ||
			    TypeTextHasDeducedOrDecltypePlaceholder(M.ReturnType) ||
			    !M.TemplateParameters.IsEmpty();
			if (bBodyAffectsCallers && M.Body)
			{
				HashU64(H, ComputeCallableSemanticIdentity(M.Body.get(), nullptr, false));
				Hash081AstExtensions(H, M.Body.get(), nullptr);
			}
			return H;
		};
		const auto HashCtorList = [&](std::uint64_t& H, const std::vector<FConstructorDecl>& Ctors)
		{
			HashU64(H, Ctors.size());
			for (const auto& C : Ctors)
			{
				HashU64(H, static_cast<std::uint64_t>(C.Access));
				HashU64(H, (C.bExplicit ? 1u : 0u) | (C.bDeleted ? 2u : 0u) | (C.bDefaulted ? 4u : 0u));
				HashTemplateParamList(H, C.TemplateParameters);
				HashStr(H, C.RequiresClause.ConditionSource);
				if (C.RequiresClause.Condition)
				{
					HashU64(H, ComputeCallableSemanticIdentity(nullptr, C.RequiresClause.Condition.get(), false));
					Hash081AstExtensions(H, nullptr, C.RequiresClause.Condition.get());
				}
				HashDeclMeta(H, C.DeclMeta);
				HashU64(H, C.Parameters.size());
				for (const auto& P : C.Parameters)
				{
					HashStr(H, P.Name);
					HashStr(H, P.TypeName);
					HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) |
					    (P.DefaultValue ? 8u : 0u) | (P.bIsParameterPack ? 16u : 0u) | (P.bIsShorthandAuto ? 32u : 0u));
					HashPlaceholderSpec(H, P.TypePlaceholder);
					HashDeclMeta(H, P.DeclMeta);
					if (P.DefaultValue)
					{
						HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get(), false));
						Hash081AstExtensions(H, nullptr, P.DefaultValue.get());
					}
				}
				HashU64(H, C.BaseInits.size());
				for (const auto& BI : C.BaseInits)
				{
					HashStr(H, BI.BaseName);
					HashU64(H, static_cast<std::uint64_t>(BI.Delimiter));
					HashU64(H, BI.bHasTrailingComma ? 1u : 0u);
					HashU64(H, BI.Args.size());
					for (const auto& Arg : BI.Args)
					{
						if (Arg)
						{
							HashU64(H, ComputeCallableSemanticIdentity(nullptr, Arg.get(), false));
							Hash081AstExtensions(H, nullptr, Arg.get());
						}
					}
				}
				HashU64(H, C.FieldInits.size());
				for (const auto& FI : C.FieldInits)
				{
					HashStr(H, FI.FieldName);
					HashU64(H, static_cast<std::uint64_t>(FI.Delimiter));
					HashU64(H, FI.bHasTrailingComma ? 1u : 0u);
					HashU64(H, FI.Args.size());
					for (const auto& Arg : FI.Args)
					{
						if (Arg)
						{
							HashU64(H, ComputeCallableSemanticIdentity(nullptr, Arg.get(), false));
							Hash081AstExtensions(H, nullptr, Arg.get());
						}
					}
				}
			}
		};
		const auto HashFieldList = [&](std::uint64_t& H, const std::vector<FFieldDecl>& Fields)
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
				HashU64(H, static_cast<std::uint64_t>(Field.InitializerKind));
				if (Field.DefaultValue)
				{
					HashU64(H, ComputeCallableSemanticIdentity(nullptr, Field.DefaultValue.get(), false));
					Hash081AstExtensions(H, nullptr, Field.DefaultValue.get());
				}
				HashDeclMeta(H, Field.DeclMeta);
			}
		};

		// 1. Free functions
		Idx->FreeFunctions.reserve(ActiveProgram->Functions.size());
		for (const auto& Fn : ActiveProgram->Functions)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->FreeFunctions.size());
			FSymbolProofIndex::FFreeFnNode Node;
			Node.ModuleId = InternModule(Fn.ModulePath);
			Node.bExported = Fn.bExported;
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "fn");
			HashStr(H, Fn.ModulePath);
			HashStr(H, Fn.Name);
			HashStr(H, Fn.ReturnType);
			HashPlaceholderSpec(H, Fn.ReturnPlaceholder);
			HashU64(H, Fn.bHasTrailingReturn ? 1u : 0u);
			HashU64(H, (Fn.bExported ? 1u : 0u) | (Fn.bConstexpr ? 2u : 0u) | (Fn.bDeleted ? 4u : 0u));
			HashU64(H, Fn.Parameters.size());
			CollectOutgoingFromText(Fn.ReturnType, Node.OutgoingNames);
			for (const auto& P : Fn.Parameters)
			{
				HashStr(H, P.Name);
				HashStr(H, P.TypeName);
				HashU64(H, (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) |
				    (P.DefaultValue ? 8u : 0u) | (P.bIsParameterPack ? 16u : 0u) | (P.bIsShorthandAuto ? 32u : 0u));
				HashPlaceholderSpec(H, P.TypePlaceholder);
				HashDeclMeta(H, P.DeclMeta);
				CollectOutgoingFromText(P.TypeName, Node.OutgoingNames);
				if (P.DefaultValue)
				{
					HashU64(H, ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get(), false));
					Hash081AstExtensions(H, nullptr, P.DefaultValue.get());
					CollectOutgoingFromExpr(*P.DefaultValue, Node.OutgoingNames);
				}
			}
			HashDeclMeta(H, Fn.DeclMeta);
			HashStr(H, Fn.RequiresClause.ConditionSource);
			if (Fn.RequiresClause.Condition)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, Fn.RequiresClause.Condition.get(), false));
				Hash081AstExtensions(H, nullptr, Fn.RequiresClause.Condition.get());
				CollectOutgoingFromExpr(*Fn.RequiresClause.Condition, Node.OutgoingNames);
			}
			HashTemplateParamList(H, Fn.TemplateParameters);
			for (const auto& TP : Fn.TemplateParameters.GetParameters())
			{
				if (!TP.ConceptConstraintName.empty())
				{
					CollectOutgoingFromText(TP.ConceptConstraintName, Node.OutgoingNames);
				}
				if (!TP.ValueTypeName.empty())
				{
					CollectOutgoingFromText(TP.ValueTypeName, Node.OutgoingNames);
				}
				if (!TP.DefaultTypeName.empty())
				{
					CollectOutgoingFromText(TP.DefaultTypeName, Node.OutgoingNames);
				}
			}
			const bool bBodyAffectsCallers = Fn.bConstexpr ||
			    Fn.ReturnPlaceholder.IsPlaceholder() ||
			    TypeTextHasDeducedOrDecltypePlaceholder(Fn.ReturnType) ||
			    !Fn.TemplateParameters.IsEmpty();
			if (bBodyAffectsCallers && Fn.Body)
			{
				HashU64(H, ComputeCallableSemanticIdentity(Fn.Body.get(), nullptr, false));
				Hash081AstExtensions(H, Fn.Body.get(), nullptr);
				CollectOutgoingFromBody(*Fn.Body, Node.OutgoingNames);
			}
			Node.CanonicalDigest = H;
			DedupeIds(Node.OutgoingNames);
			Idx->FreeFunctions.push_back(std::move(Node));
			AddKeyVariants(FreeFnKeys, Fn.Name, NodeIdx);
		}

		// 2. Concepts
		Idx->Concepts.reserve(ActiveProgram->Concepts.size());
		for (const auto& Concept : ActiveProgram->Concepts)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Concepts.size());
			FSymbolProofIndex::FConceptNode Node;
			Node.ModuleId = InternModule(Concept.ModulePath);
			Node.bExported = Concept.bExported;
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "concept");
			HashStr(H, Concept.ModulePath);
			HashStr(H, Concept.Name);
			HashU64(H, Concept.bExported ? 1u : 0u);
			HashTemplateParamList(H, Concept.TemplateParameters);
			HashStr(H, Concept.ConstraintSource);
			if (Concept.Constraint)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, Concept.Constraint.get(), false));
				Hash081AstExtensions(H, nullptr, Concept.Constraint.get());
				CollectOutgoingFromExpr(*Concept.Constraint, Node.OutgoingNames);
			}
			Node.CanonicalDigest = H;
			DedupeIds(Node.OutgoingNames);
			Idx->Concepts.push_back(std::move(Node));
			AddKeyVariants(ConceptKeys, Concept.Name, NodeIdx);
		}

		// 3. Natives
		Idx->IndexedActiveNatives = ActiveNatives;
		Idx->IndexedActiveNativeCount = ActiveNatives ? ActiveNatives->size() : 0u;
		if (ActiveNatives)
		{
			Idx->Natives.reserve(ActiveNatives->size());
			Idx->ActiveNativeRefsByName.reserve(ActiveNatives->size());
			for (const auto& Native : *ActiveNatives)
			{
				const auto NodeIdx = static_cast<std::uint32_t>(Idx->Natives.size());
				FBytecodeNativeReference Ref = DescribeNativeFunction(Native);
				FSymbolProofIndex::FNativeNode Node;
				std::uint64_t H = FnvOffsetBasis;
				HashStr(H, "nat");
				HashStr(H, Ref.Name);
				HashStr(H, Ref.Signature);
				HashStr(H, Ref.ProviderId);
				HashU64(H, Ref.ArgumentCount);
				HashStr(H, Native.Origin.ModulePath);
				HashU64(H, Native.Origin.bExported ? 1u : 0u);
				HashStr(H, Native.HostTypeName);
				Node.BaseDigest = H;
				Node.ProviderId = Native.Origin.ProviderId;
				CollectOutgoingFromText(Native.HostTypeName, Node.OutgoingNames);
				CollectOutgoingFromText(Native.ReturnHostTypeName, Node.OutgoingNames);
				CollectOutgoingFromText(Native.ScriptReturnTypeName, Node.OutgoingNames);
				for (const auto& PT : Native.ParamHostTypeNames) CollectOutgoingFromText(PT, Node.OutgoingNames);
				DedupeIds(Node.OutgoingNames);
				Idx->Natives.push_back(std::move(Node));
				AddKeyVariants(NativeKeys, Native.Name, NodeIdx);

				std::string NameKey = Ref.Name;
				Idx->ActiveNativeRefsByName[std::move(NameKey)].push_back(std::move(Ref));
			}
		}

		// 4. Host types & host aliases (precomputed canonical digests!)
		if (ActiveBindings)
		{
			const auto& HostTypes = ActiveBindings->GetTypes();
			Idx->HostTypes.reserve(HostTypes.size());
			for (const auto& HT : HostTypes)
			{
				const auto NodeIdx = static_cast<std::uint32_t>(Idx->HostTypes.size());
				std::uint64_t H = FnvOffsetBasis;
				HashStr(H, "ht");
				HashStr(H, HT.Name);
				HashU64(H, static_cast<std::uint64_t>(HT.Kind));
				HashU64(H, HT.bInheritable ? 1u : 0u);
				HashStr(H, HT.Origin.ProviderId);
				HashStr(H, HT.Origin.ModulePath);
				HashU64(H, HT.Origin.bExported ? 1u : 0u);
				HashU64(H, HT.Members.size());
				for (const auto& M : HT.Members)
				{
					HashU64(H, static_cast<std::uint64_t>(M.Kind));
					HashStr(H, M.Name);
					HashU64(H, static_cast<std::uint64_t>(M.ReturnType));
					HashStr(H, M.ReturnHostTypeName);
					HashU64(H, static_cast<std::uint64_t>(M.EnumValue));
					HashU64(H, M.ParamTypes.size());
					for (const auto PT : M.ParamTypes) HashU64(H, static_cast<std::uint64_t>(PT));
				}
				Idx->HostTypes.push_back({H});
				AddKeyVariants(HostTypeKeys, HT.Name, NodeIdx);
			}
			const auto& HostAliases = ActiveBindings->GetTypeAliases();
			Idx->HostAliases.reserve(HostAliases.size());
			for (const auto& HA : HostAliases)
			{
				const auto NodeIdx = static_cast<std::uint32_t>(Idx->HostAliases.size());
				FSymbolProofIndex::FHostAliasNode Node;
				std::uint64_t H = FnvOffsetBasis;
				HashStr(H, "ha");
				HashStr(H, HA.Name);
				HashStr(H, HA.TargetTypeName);
				HashStr(H, HA.Origin.ProviderId);
				Node.CanonicalDigest = H;
				CollectOutgoingFromText(HA.TargetTypeName, Node.OutgoingNames);
				DedupeIds(Node.OutgoingNames);
				Idx->HostAliases.push_back(std::move(Node));
				AddKeyVariants(HostAliasKeys, HA.Name, NodeIdx);
			}
		}

		// 5. Module types (snapshotted layout fingerprints)
		Idx->ModuleTypes.reserve(Module->Types.size());
		for (std::size_t I = 0; I < Module->Types.size(); ++I)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->ModuleTypes.size());
			const auto TypeIdx = static_cast<std::uint16_t>(I);
			const auto& MT = Module->Types[I];
			FSymbolProofIndex::FModTypeNode Node;
			Node.TypeIndex = TypeIdx;
			Node.LayoutFingerprint = ComputeTypeLayoutFingerprint(TypeIdx);
			CollectOutgoingFromText(MT.HostBaseTypeName, Node.OutgoingNames);
			for (const auto BaseIdx : MT.BaseTypeIndices)
			{
				if (BaseIdx < Module->Types.size()) CollectOutgoingFromText(Module->Types[BaseIdx].Name, Node.OutgoingNames);
			}
			for (const auto& F : MT.Fields) CollectOutgoingFromText(F.TypeName, Node.OutgoingNames);
			DedupeIds(Node.OutgoingNames);
			Idx->ModuleTypes.push_back(std::move(Node));
			AddKeyVariants(ModTypeKeys, MT.Name, NodeIdx);
		}

		// 6. Module method digests by simple name
		for (const auto& Fn : Module->Functions)
		{
			if (!Fn.bIsMethod || Fn.OwnerTypeIndex >= Module->Types.size()) continue;
			const auto Sep = FindMethodLinkageSeparator(Fn.Name);
			std::string MethodKey = Sep == std::string::npos ? Fn.Name : Fn.Name.substr(Sep + 2);
			const auto Paren = MethodKey.find('(');
			const std::string SimpleMethod = Paren == std::string::npos ? MethodKey : MethodKey.substr(0, Paren);
			const FNameId MethodNameId = InternName(SimpleMethod);
			if (MethodNameId == 0) continue;
			auto& H = TypeMethodDigestMap[MethodNameId];
			if (H == 0) H = FnvOffsetBasis;
			HashStr(H, "tm");
			HashStr(H, Module->Types[Fn.OwnerTypeIndex].Name);
			HashStr(H, Fn.Name);
			HashStr(H, Fn.ClosureTypeName);
			HashU64(H, (Fn.bIsConstMethod ? 1u : 0u) | (Fn.bIsVirtual ? 2u : 0u) | (Fn.bDeleted ? 4u : 0u) |
			    (static_cast<std::uint64_t>(Fn.Access) << 4u));
			for (const auto Pf : Fn.ParamFlags) HashU64(H, Pf);
		}

		// 7. Globals (non-local-static)
		for (std::size_t Slot = 0; Slot < Module->GlobalNames.size(); ++Slot)
		{
			if (Slot < Module->GlobalMetadata.size() && Module->GlobalMetadata[Slot].bLocalStatic) continue;
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Globals.size());
			const auto& GName = Module->GlobalNames[Slot];
			const auto& Meta = Slot < Module->GlobalMetadata.size() ? Module->GlobalMetadata[Slot] : FBytecodeGlobalMeta{};
			FSymbolProofIndex::FGlobalNode Node;
			Node.ModuleId = InternModule(Meta.ModulePath);
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "glb");
			HashStr(H, GName);
			HashStr(H, Meta.ModulePath);
			if (Slot < Module->GlobalTypeNames.size())
			{
				HashStr(H, Module->GlobalTypeNames[Slot]);
				CollectOutgoingFromText(Module->GlobalTypeNames[Slot], Node.OutgoingNames);
			}
			HashU64(H, (Meta.bConst ? 1u : 0u) | (Meta.bConstexpr ? 2u : 0u) | (Meta.bExported ? 4u : 0u));
			if (Meta.ConstantValue)
			{
				HashStr(H, Meta.ConstantValue->Type.Name);
				HashU64(H, Meta.ConstantValue->Bits);
			}
			Node.CanonicalDigest = H;
			DedupeIds(Node.OutgoingNames);
			Idx->Globals.push_back(std::move(Node));
			AddKeyVariants(GlobalKeys, GName, NodeIdx);
		}

		// 8. Top-level variable declarations
		const auto IndexTopLevelVar = [&](const FVarDeclStmt& Var)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->TopLevelVarDecls.size());
			FSymbolProofIndex::FTlvNode Node;
			Node.ModuleId = InternModule(Var.ModulePath);
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "tlv");
			HashStr(H, Var.ModulePath);
			HashStr(H, Var.Name);
			HashStr(H, Var.TypeName);
			HashU64(H, (Var.bIsConst ? 1u : 0u) | (Var.bConstexpr ? 2u : 0u) | (Var.bExported ? 4u : 0u));
			CollectOutgoingFromText(Var.TypeName, Node.OutgoingNames);
			if ((Var.bIsConst || Var.bConstexpr) && Var.Initializer)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, Var.Initializer.get(), false));
				CollectOutgoingFromExpr(*Var.Initializer, Node.OutgoingNames);
			}
			Node.CanonicalDigest = H;
			DedupeIds(Node.OutgoingNames);
			Idx->TopLevelVarDecls.push_back(std::move(Node));
			AddKeyVariants(TlvKeys, Var.Name, NodeIdx);
		};
		for (const auto& Stmt : ActiveProgram->TopLevelStatements)
		{
			if (!Stmt) continue;
			if (Stmt->Kind == EStmtKind::VarDecl)
			{
				IndexTopLevelVar(static_cast<const FVarDeclStmt&>(*Stmt));
			}
			else if (Stmt->Kind == EStmtKind::VarDeclGroup)
			{
				for (const auto& Var : static_cast<const FVarDeclGroupStmt&>(*Stmt).Declarations)
				{
					if (Var) IndexTopLevelVar(*Var);
				}
			}
		}

		// 9. Type aliases
		Idx->Aliases.reserve(ActiveProgram->TypeAliases.size());
		for (const auto& Alias : ActiveProgram->TypeAliases)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Aliases.size());
			FSymbolProofIndex::FAliasNode Node;
			Node.ModuleId = InternModule(Alias.ModulePath);
			Node.bExported = Alias.bExported;
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "alias");
			HashStr(H, Alias.ModulePath);
			HashStr(H, Alias.Name);
			HashStr(H, Alias.TypeName);
			HashTemplateParamList(H, Alias.TemplateParameters);
			Node.CanonicalDigest = H;
			CollectOutgoingFromText(Alias.TypeName, Node.OutgoingNames);
			DedupeIds(Node.OutgoingNames);
			Idx->Aliases.push_back(std::move(Node));
			AddKeyVariants(AliasKeys, Alias.Name, NodeIdx);
		}

		// 10. Enums
		Idx->Enums.reserve(Module->Enums.size());
		for (const auto& Enum : Module->Enums)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Enums.size());
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "enum");
			HashStr(H, Enum.Name);
			HashStr(H, Enum.UnderlyingTypeName);
			HashU64(H, Enum.bScoped ? 1u : 0u);
			HashU64(H, Enum.Members.size());
			for (const auto& M : Enum.Members)
			{
				HashStr(H, M.Name);
				HashU64(H, static_cast<std::uint64_t>(M.Value));
			}
			Idx->Enums.push_back({H});
			AddKeyVariants(EnumKeys, Enum.Name, NodeIdx);
		}

		// 11. Structs
		const auto RecordMethodDeclDigest = [&](const std::string& OwnerName, const FMethodDecl& Method)
		{
			const FNameId MNameId = InternName(Method.Name);
			if (MNameId == 0) return;
			auto& H = MethodDeclDigestMap[MNameId];
			if (H == 0) H = FnvOffsetBasis;
			HashStr(H, "md");
			HashStr(H, OwnerName);
			HashU64(H, ComputeMethodCanonicalDigest(Method));
		};
		Idx->Structs.reserve(ActiveProgram->Structs.size());
		for (const auto& S : ActiveProgram->Structs)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Structs.size());
			FSymbolProofIndex::FStructNode Node;
			Node.ModuleId = InternModule(S.ModulePath);
			Node.bExported = S.bExported;
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "st");
			HashStr(H, S.ModulePath);
			HashStr(H, S.Name);
			HashU64(H, (S.bIsStatic ? 1u : 0u) | (S.bFinal ? 2u : 0u));
			HashStr(H, S.BaseTypeName);
			HashU64(H, static_cast<std::uint64_t>(S.BaseInheritanceAccess));
			HashU64(H, S.InterfaceTypeNames.size());
			for (const auto& Iface : S.InterfaceTypeNames) HashStr(H, Iface);
			HashDeclMeta(H, S.DeclMeta);
			HashTemplateParamList(H, S.TemplateParameters);
			HashStr(H, S.RequiresClause.ConditionSource);
			if (S.RequiresClause.Condition)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, S.RequiresClause.Condition.get(), false));
				Hash081AstExtensions(H, nullptr, S.RequiresClause.Condition.get());
			}
			HashFieldList(H, S.Fields);
			HashCtorList(H, S.Constructors);
			Node.HeaderFieldsCtorsDigest = H;

			CollectOutgoingFromText(S.BaseTypeName, Node.OutgoingNames);
			for (const auto& Iface : S.InterfaceTypeNames) CollectOutgoingFromText(Iface, Node.OutgoingNames);
			for (const auto& F : S.Fields)
			{
				CollectOutgoingFromText(F.TypeName, Node.OutgoingNames);
				if ((F.bIsConst || F.bConstexpr) && F.DefaultValue)
				{
					CollectOutgoingFromExpr(*F.DefaultValue, Node.OutgoingNames);
				}
			}
			for (const auto& TP : S.TemplateParameters.GetParameters())
			{
				if (!TP.ConceptConstraintName.empty()) CollectOutgoingFromText(TP.ConceptConstraintName, Node.OutgoingNames);
			}
			if (S.RequiresClause.Condition) CollectOutgoingFromExpr(*S.RequiresClause.Condition, Node.OutgoingNames);
			Node.Methods.reserve(S.Methods.size());
			for (const auto& M : S.Methods)
			{
				RecordMethodDeclDigest(S.Name, M);
				FSymbolProofIndex::FMethodProofNode MNode;
				MNode.SimpleNameId = InternName(M.Name);
				const bool bMethodBodyAffectsCallers = M.bConstexpr ||
				    M.ReturnPlaceholder.IsPlaceholder() ||
				    TypeTextHasDeducedOrDecltypePlaceholder(M.ReturnType) ||
				    !M.TemplateParameters.IsEmpty();
				MNode.bAlwaysRelevant = M.bVirtual || M.bPureVirtual || bMethodBodyAffectsCallers || M.Name.rfind("operator", 0) == 0;
				MNode.CanonicalDigest = ComputeMethodCanonicalDigest(M);
				Node.Methods.push_back(MNode);
				CollectOutgoingFromText(M.ReturnType, Node.OutgoingNames);
				for (const auto& TP : M.TemplateParameters.GetParameters())
				{
					if (!TP.ConceptConstraintName.empty()) CollectOutgoingFromText(TP.ConceptConstraintName, Node.OutgoingNames);
				}
				if (M.RequiresClause.Condition) CollectOutgoingFromExpr(*M.RequiresClause.Condition, Node.OutgoingNames);
				if (bMethodBodyAffectsCallers && M.Body) CollectOutgoingFromBody(*M.Body, Node.OutgoingNames);
			}
			DedupeIds(Node.OutgoingNames);
			Idx->Structs.push_back(std::move(Node));
			AddKeyVariants(StructKeys, S.Name, NodeIdx);
		}

		// 12. Classes
		Idx->Classes.reserve(ActiveProgram->Classes.size());
		for (const auto& C : ActiveProgram->Classes)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Classes.size());
			FSymbolProofIndex::FClassNode Node;
			Node.ModuleId = InternModule(C.ModulePath);
			Node.bExported = C.bExported;
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "cl");
			HashStr(H, C.ModulePath);
			HashStr(H, C.Name);
			HashU64(H, (C.bIsStatic ? 1u : 0u) | (C.bFinal ? 2u : 0u));
			HashU64(H, C.BaseTypeNames.size());
			for (std::size_t I = 0; I < C.BaseTypeNames.size(); ++I)
			{
				HashStr(H, C.BaseTypeNames[I]);
				if (I < C.BaseInheritanceAccess.size())
				{
					HashU64(H, static_cast<std::uint64_t>(C.BaseInheritanceAccess[I]));
				}
			}
			HashU64(H, C.InterfaceTypeNames.size());
			for (const auto& Iface : C.InterfaceTypeNames) HashStr(H, Iface);
			HashDeclMeta(H, C.DeclMeta);
			HashTemplateParamList(H, C.TemplateParameters);
			HashStr(H, C.RequiresClause.ConditionSource);
			if (C.RequiresClause.Condition)
			{
				HashU64(H, ComputeCallableSemanticIdentity(nullptr, C.RequiresClause.Condition.get(), false));
				Hash081AstExtensions(H, nullptr, C.RequiresClause.Condition.get());
			}
			HashFieldList(H, C.Fields);
			HashCtorList(H, C.Constructors);
			Node.HeaderFieldsCtorsDigest = H;

			for (const auto& Base : C.BaseTypeNames) CollectOutgoingFromText(Base, Node.OutgoingNames);
			for (const auto& Iface : C.InterfaceTypeNames) CollectOutgoingFromText(Iface, Node.OutgoingNames);
			for (const auto& F : C.Fields)
			{
				CollectOutgoingFromText(F.TypeName, Node.OutgoingNames);
				if ((F.bIsConst || F.bConstexpr) && F.DefaultValue)
				{
					CollectOutgoingFromExpr(*F.DefaultValue, Node.OutgoingNames);
				}
			}
			for (const auto& TP : C.TemplateParameters.GetParameters())
			{
				if (!TP.ConceptConstraintName.empty()) CollectOutgoingFromText(TP.ConceptConstraintName, Node.OutgoingNames);
			}
			if (C.RequiresClause.Condition) CollectOutgoingFromExpr(*C.RequiresClause.Condition, Node.OutgoingNames);
			Node.Methods.reserve(C.Methods.size());
			for (const auto& M : C.Methods)
			{
				RecordMethodDeclDigest(C.Name, M);
				FSymbolProofIndex::FMethodProofNode MNode;
				MNode.SimpleNameId = InternName(M.Name);
				const bool bMethodBodyAffectsCallers = M.bConstexpr ||
				    M.ReturnPlaceholder.IsPlaceholder() ||
				    TypeTextHasDeducedOrDecltypePlaceholder(M.ReturnType) ||
				    !M.TemplateParameters.IsEmpty();
				MNode.bAlwaysRelevant = M.bVirtual || M.bPureVirtual || bMethodBodyAffectsCallers || M.Name.rfind("operator", 0) == 0;
				MNode.CanonicalDigest = ComputeMethodCanonicalDigest(M);
				Node.Methods.push_back(MNode);
				CollectOutgoingFromText(M.ReturnType, Node.OutgoingNames);
				for (const auto& TP : M.TemplateParameters.GetParameters())
				{
					if (!TP.ConceptConstraintName.empty()) CollectOutgoingFromText(TP.ConceptConstraintName, Node.OutgoingNames);
				}
				if (M.RequiresClause.Condition) CollectOutgoingFromExpr(*M.RequiresClause.Condition, Node.OutgoingNames);
				if (bMethodBodyAffectsCallers && M.Body) CollectOutgoingFromBody(*M.Body, Node.OutgoingNames);
			}
			DedupeIds(Node.OutgoingNames);
			Idx->Classes.push_back(std::move(Node));
			AddKeyVariants(ClassKeys, C.Name, NodeIdx);
		}

		// 13. Interfaces
		Idx->Interfaces.reserve(ActiveProgram->Interfaces.size());
		for (const auto& Iface : ActiveProgram->Interfaces)
		{
			const auto NodeIdx = static_cast<std::uint32_t>(Idx->Interfaces.size());
			FSymbolProofIndex::FInterfaceNode Node;
			Node.ModuleId = InternModule(Iface.ModulePath);
			Node.bExported = Iface.bExported;
			std::uint64_t H = FnvOffsetBasis;
			HashStr(H, "if");
			HashStr(H, Iface.ModulePath);
			HashStr(H, Iface.Name);
			HashDeclMeta(H, Iface.DeclMeta);
			Node.HeaderDigest = H;
			Node.Methods.reserve(Iface.Methods.size());
			for (const auto& M : Iface.Methods)
			{
				const FNameId MNameId = InternName(M.Name);
				if (MNameId != 0)
				{
					auto& MDH = MethodDeclDigestMap[MNameId];
					if (MDH == 0) MDH = FnvOffsetBasis;
					HashStr(MDH, "imd");
					HashStr(MDH, Iface.Name);
					HashU64(MDH, ComputeMethodCanonicalDigest(M));
				}
				FSymbolProofIndex::FMethodProofNode MNode;
				MNode.SimpleNameId = MNameId;
				MNode.bAlwaysRelevant = M.bVirtual || M.bPureVirtual || M.bConstexpr || M.Name.rfind("operator", 0) == 0;
				MNode.CanonicalDigest = ComputeMethodCanonicalDigest(M);
				Node.Methods.push_back(MNode);
			}
			Idx->Interfaces.push_back(std::move(Node));
			AddKeyVariants(InterfaceKeys, Iface.Name, NodeIdx);
		}

		// Test-only interning ID permutation to prove persistent digests never depend on interning IDs.
		const std::size_t NumNames = Idx->InternedNames.size();
		const auto RemapId = [&](const FNameId Id) -> FNameId
		{
			if (!bTestReverseInternOrder || Id == 0 || NumNames <= 2) return Id;
			return static_cast<FNameId>(NumNames - Id);
		};
		if (bTestReverseInternOrder && NumNames > 2)
		{
			std::vector<std::string> RemappedNames(NumNames);
			for (std::size_t I = 1; I < NumNames; ++I)
			{
				RemappedNames[RemapId(static_cast<FNameId>(I))] = std::move(Idx->InternedNames[I]);
			}
			Idx->InternedNames = std::move(RemappedNames);
			Idx->NameToId.clear();
			for (std::size_t I = 1; I < NumNames; ++I)
			{
				Idx->NameToId.emplace(Idx->InternedNames[I], static_cast<FNameId>(I));
			}
			const auto RemapVec = [&](std::vector<FNameId>& V)
			{
				for (auto& Id : V) Id = RemapId(Id);
			};
			for (auto& N : Idx->FreeFunctions) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->Concepts) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->Natives) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->Globals) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->TopLevelVarDecls) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->Aliases) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->HostAliases) RemapVec(N.OutgoingNames);
			for (auto& N : Idx->Structs)
			{
				RemapVec(N.OutgoingNames);
				for (auto& M : N.Methods) M.SimpleNameId = RemapId(M.SimpleNameId);
			}
			for (auto& N : Idx->Classes)
			{
				RemapVec(N.OutgoingNames);
				for (auto& M : N.Methods) M.SimpleNameId = RemapId(M.SimpleNameId);
			}
			for (auto& N : Idx->Interfaces)
			{
				for (auto& M : N.Methods) M.SimpleNameId = RemapId(M.SimpleNameId);
			}
			for (auto& N : Idx->ModuleTypes) RemapVec(N.OutgoingNames);
		}

		// Populate dense FNameId-indexed buckets.
		const auto FillBucket = [&](const std::vector<std::pair<FNameId, std::uint32_t>>& Pairs,
		                            std::vector<std::vector<std::uint32_t>>& Out)
		{
			Out.resize(NumNames);
			for (const auto& [RawId, Val] : Pairs)
			{
				const FNameId Id = RemapId(RawId);
				if (Id < NumNames) Out[Id].push_back(Val);
			}
		};
		FillBucket(FreeFnKeys, Idx->FreeFunctionsByName);
		FillBucket(ConceptKeys, Idx->ConceptsByName);
		FillBucket(NativeKeys, Idx->NativesByName);
		FillBucket(GlobalKeys, Idx->GlobalsByName);
		FillBucket(TlvKeys, Idx->TopLevelVarDeclsByName);
		FillBucket(AliasKeys, Idx->AliasesByName);
		FillBucket(HostAliasKeys, Idx->HostAliasesByName);
		FillBucket(StructKeys, Idx->StructsByName);
		FillBucket(ClassKeys, Idx->ClassesByName);
		FillBucket(InterfaceKeys, Idx->InterfacesByName);
		FillBucket(ModTypeKeys, Idx->ModuleTypesByName);
		FillBucket(HostTypeKeys, Idx->HostTypesByName);
		FillBucket(EnumKeys, Idx->EnumsByName);

		Idx->TypeMethodDigestByName.assign(NumNames, 0u);
		for (const auto& [RawId, Dig] : TypeMethodDigestMap)
		{
			const FNameId Id = RemapId(RawId);
			if (Id < NumNames) Idx->TypeMethodDigestByName[Id] = Dig;
		}
		Idx->MethodDeclDigestByName.assign(NumNames, 0u);
		for (const auto& [RawId, Dig] : MethodDeclDigestMap)
		{
			const FNameId Id = RemapId(RawId);
			if (Id < NumNames) Idx->MethodDeclDigestByName[Id] = Dig;
		}

		Idx->SortedNameIds.reserve(NumNames > 0 ? NumNames - 1 : 0);
		for (std::size_t I = 1; I < NumNames; ++I)
		{
			Idx->SortedNameIds.push_back(static_cast<FNameId>(I));
		}
		std::sort(Idx->SortedNameIds.begin(), Idx->SortedNameIds.end(),
		    [&](const FNameId A, const FNameId B)
		    {
			    return Idx->InternedNames[A] < Idx->InternedNames[B];
		    });

		SymbolProofIndex = std::move(Idx);
		SymbolProofGeneration = CurrentGen;
	}

	std::uint64_t VeroScriptCompiler::ComputeProgramSurfaceDigest() const
	{
		if (!ActiveProgram || !Module)
		{
			return 0;
		}
		const FProgramEmissionGeneration CurrentGen = CaptureCurrentEmissionGeneration();
		if (bProgramSurfaceDigestValid && CachedProgramSurfaceGeneration == CurrentGen)
		{
			return CachedProgramSurfaceDigest;
		}
		if (bProgramSurfaceDigestValid)
		{
			++EmissionProofStats.SurfaceProofInvalidations;
		}
		EnsureSymbolProofIndex();
		const auto& Idx = *SymbolProofIndex;
		++EmissionProofStats.ProgramSurfaceDigestComputations;

		std::uint64_t H = FnvOffsetBasis;
		HashStr(H, "proof:v3:surface");
		HashU64(H, ComputeEmissionHostFingerprint());
		HashStr(H, ActiveProgram->EntryModulePath);

		// 1. All imports (exact order), visibility, and using-namespaces across modules (sorted by canonical module path).
		std::vector<FModuleId> SortedModIds(Idx.ModulePaths.size());
		for (std::size_t I = 0; I < Idx.ModulePaths.size(); ++I) SortedModIds[I] = static_cast<FModuleId>(I);
		std::sort(SortedModIds.begin(), SortedModIds.end(),
		    [&](const FModuleId A, const FModuleId B) { return Idx.ModulePaths[A] < Idx.ModulePaths[B]; });
		HashU64(H, SortedModIds.size());
		for (const FModuleId M : SortedModIds)
		{
			HashStr(H, Idx.ModulePaths[M]);
			HashU64(H, Idx.ModuleImportsAndVisDigest[M]);
		}

		// 2. All declarations (canonical self-digests in deterministic declaration order).
		HashU64(H, Idx.FreeFunctions.size());
		for (const auto& N : Idx.FreeFunctions) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.Concepts.size());
		for (const auto& N : Idx.Concepts) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.Natives.size());
		for (const auto& N : Idx.Natives)
		{
			HashU64(H, N.BaseDigest);
			if (ActiveProgram->ModuleEnvironment && !N.ProviderId.empty())
			{
				const auto& Env = *ActiveProgram->ModuleEnvironment;
				for (const FModuleId M : SortedModIds)
				{
					HashU64(H, Env.CanAccessOwner(Idx.ModuleSourceOwners[M], N.ProviderId) ? 1u : 0u);
				}
			}
		}

		HashU64(H, Idx.HostTypes.size());
		for (const auto& N : Idx.HostTypes) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.HostAliases.size());
		for (const auto& N : Idx.HostAliases) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.ModuleTypes.size());
		for (const auto& N : Idx.ModuleTypes) HashU64(H, N.LayoutFingerprint);

		HashU64(H, Idx.Globals.size());
		for (const auto& N : Idx.Globals) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.TopLevelVarDecls.size());
		for (const auto& N : Idx.TopLevelVarDecls) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.Aliases.size());
		for (const auto& N : Idx.Aliases) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.Enums.size());
		for (const auto& N : Idx.Enums) HashU64(H, N.CanonicalDigest);

		HashU64(H, Idx.Structs.size());
		for (const auto& S : Idx.Structs)
		{
			HashU64(H, S.HeaderFieldsCtorsDigest);
			HashU64(H, S.Methods.size());
			for (const auto& M : S.Methods) HashU64(H, M.CanonicalDigest);
		}

		HashU64(H, Idx.Classes.size());
		for (const auto& C : Idx.Classes)
		{
			HashU64(H, C.HeaderFieldsCtorsDigest);
			HashU64(H, C.Methods.size());
			for (const auto& M : C.Methods) HashU64(H, M.CanonicalDigest);
		}

		HashU64(H, Idx.Interfaces.size());
		for (const auto& Iface : Idx.Interfaces)
		{
			HashU64(H, Iface.HeaderDigest);
			HashU64(H, Iface.Methods.size());
			for (const auto& M : Iface.Methods) HashU64(H, M.CanonicalDigest);
		}

		// Method digests in canonical sorted string order (never by FNameId!).
		for (const FNameId Id : Idx.SortedNameIds)
		{
			if (Idx.TypeMethodDigestByName[Id] != 0)
			{
				HashStr(H, "tmd");
				HashStr(H, Idx.InternedNames[Id]);
				HashU64(H, Idx.TypeMethodDigestByName[Id]);
			}
			if (Idx.MethodDeclDigestByName[Id] != 0)
			{
				HashStr(H, "mdd");
				HashStr(H, Idx.InternedNames[Id]);
				HashU64(H, Idx.MethodDeclDigestByName[Id]);
			}
		}

		// 0.8.1 TYPE-01: include parsed decltype(expr) specs (including inner-parentheses state)
		// so adding/removing parentheses in decltype(x) <-> decltype((x)) always invalidates surface proofs.
		HashU64(H, ActiveProgram->DecltypeSpecs.size());
		for (const auto& Spec : ActiveProgram->DecltypeSpecs)
		{
			HashStr(H, Spec.TypeText);
			HashStr(H, Spec.ExpressionSource);
			HashU64(H, Spec.bInnerParenthesized ? 1u : 0u);
		}

		CachedProgramSurfaceDigest = (H == 0 ? 1u : H);
		CachedProgramSurfaceGeneration = CurrentGen;
		bProgramSurfaceDigestValid = true;
		return CachedProgramSurfaceDigest;
	}

	std::uint64_t VeroScriptCompiler::ComputeFunctionSymbolProofDigest(
	    const FBlockStmt& Body,
	    const std::string& ReturnType,
	    const std::vector<FFunctionParam>& Parameters,
	    const std::string& OwnerModulePath,
	    const std::string& OwnerTypeName) const
	{
		std::uint64_t H = FnvOffsetBasis;
		HashStr(H, EmissionProofDomain);
		HashStr(H, OwnerModulePath);
		HashStr(H, OwnerTypeName);
		HashU64(H, ComputeParameterScopeDigest(ReturnType, Parameters));
		if (!ActiveProgram || !Module)
		{
			return H == 0 ? 1u : H;
		}
		// Must already be frozen when called from worker threads; EnsureSymbolProofIndex is a no-op when up-to-date.
		const auto IdxPtr = SymbolProofIndex;
		if (!IdxPtr)
		{
			EnsureSymbolProofIndex();
		}
		const auto& Idx = *SymbolProofIndex;

		const std::size_t NumNames = Idx.InternedNames.size();
		const std::size_t NumModules = Idx.ModulePaths.size();
		const FModuleId OwnerModId = Idx.LookupModuleId(OwnerModulePath);

		// 1. Module imports, transitive visible modules, and `using namespace` directives.
		HashU64(H, Idx.ModuleImportsAndVisDigest[OwnerModId]);
		if (!ActiveProgram->DecltypeSpecs.empty())
		{
			HashU64(H, ActiveProgram->DecltypeSpecs.size());
			for (const auto& Spec : ActiveProgram->DecltypeSpecs)
			{
				HashStr(H, Spec.TypeText);
				HashStr(H, Spec.ExpressionSource);
				HashU64(H, Spec.bInnerParenthesized ? 1u : 0u);
			}
		}

		// 2. Thread-local generation-stamped BFS worklist over interned names & prebuilt dependency edges.
		auto& Scratch = ThreadProofScratch;
		Scratch.BeginTraversal(
		    NumNames, NumModules,
		    Idx.FreeFunctions.size(), Idx.Concepts.size(), Idx.Natives.size(),
		    Idx.Globals.size(), Idx.TopLevelVarDecls.size(), Idx.Aliases.size(),
		    Idx.HostAliases.size(), Idx.Structs.size(), Idx.Classes.size(),
		    Idx.Interfaces.size(), Idx.ModuleTypes.size(), Idx.HostTypes.size(),
		    Idx.Enums.size());
		const std::uint64_t Gen = Scratch.Gen;
		const bool bDenseSeen = (NumNames * NumModules <= 262144u);

		const auto EnqueueId = [&](const FNameId NameId, const FModuleId FromMod)
		{
			if (NameId == 0 || NameId >= NumNames || FromMod >= NumModules) return;
			if (Scratch.ReachedNameGen[NameId] != Gen)
			{
				Scratch.ReachedNameGen[NameId] = Gen;
				Scratch.ReachedNameIds.push_back(NameId);
			}
			if (bDenseSeen)
			{
				const std::size_t Key = static_cast<std::size_t>(NameId) * NumModules + FromMod;
				if (Scratch.DenseSeenNameModGen[Key] == Gen) return;
				Scratch.DenseSeenNameModGen[Key] = Gen;
			}
			else
			{
				const std::uint64_t Key = (static_cast<std::uint64_t>(FromMod) << 32u) | NameId;
				if (!Scratch.SparseSeenNameMod.insert(Key).second) return;
			}
			Scratch.Queue.emplace_back(NameId, FromMod);
		};
		const auto SeedText = [&](const std::string_view Text)
		{
			ForEachNameVariant(Text, [&](const std::string_view S)
			{
				if (const FNameId Id = Idx.LookupNameId(S); Id != 0)
				{
					EnqueueId(Id, OwnerModId);
				}
			});
		};

		// Seed from body, owner type, closure type, and explicit immutable parameters (identical on-site & precomputed!).
		ForEachBodyIdentifier(Body, [&](const std::string_view S)
		{
			if (const FNameId Id = Idx.LookupNameId(S); Id != 0)
			{
				EnqueueId(Id, OwnerModId);
			}
		});
		if (!OwnerTypeName.empty()) SeedText(OwnerTypeName);
		if (!ReturnType.empty()) SeedText(ReturnType);
		for (const auto& P : Parameters)
		{
			SeedText(P.TypeName);
			if (P.DefaultValue)
			{
				ForEachExpressionIdentifier(*P.DefaultValue, [&](const std::string_view S)
				{
					if (const FNameId Id = Idx.LookupNameId(S); Id != 0)
					{
						EnqueueId(Id, OwnerModId);
					}
				});
			}
		}

		for (std::size_t Cursor = 0; Cursor < Scratch.Queue.size(); ++Cursor)
		{
			const FNameId NameId = Scratch.Queue[Cursor].first;
			const FModuleId FromMod = Scratch.Queue[Cursor].second;

			for (const std::uint32_t FnIdx : Idx.FreeFunctionsByName[NameId])
			{
				const auto& Node = Idx.FreeFunctions[FnIdx];
				if (!Idx.CanAccess(Node.ModuleId, Node.bExported, FromMod)) continue;
				Scratch.ReachedFnGen[FnIdx] = Gen;
				if (Scratch.ExpandedFnGen[FnIdx] == Gen) continue;
				Scratch.ExpandedFnGen[FnIdx] = Gen;
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, Node.ModuleId);
			}
			for (const std::uint32_t CIdx : Idx.ConceptsByName[NameId])
			{
				const auto& Node = Idx.Concepts[CIdx];
				if (!Idx.CanAccess(Node.ModuleId, Node.bExported, FromMod)) continue;
				Scratch.ReachedConceptGen[CIdx] = Gen;
				if (Scratch.ExpandedConceptGen[CIdx] == Gen) continue;
				Scratch.ExpandedConceptGen[CIdx] = Gen;
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, Node.ModuleId);
			}
			for (const std::uint32_t NIdx : Idx.NativesByName[NameId])
			{
				if (Scratch.ExpandedNativeGen[NIdx] == Gen) continue;
				Scratch.ExpandedNativeGen[NIdx] = Gen;
				for (const FNameId OutId : Idx.Natives[NIdx].OutgoingNames) EnqueueId(OutId, FromMod);
			}
			for (const std::uint32_t GIdx : Idx.GlobalsByName[NameId])
			{
				const auto& Node = Idx.Globals[GIdx];
				const FModuleId GMod = Node.ModuleId != 0 ? Node.ModuleId : FromMod;
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, GMod);
			}
			for (const std::uint32_t TIdx : Idx.TopLevelVarDeclsByName[NameId])
			{
				if (Scratch.ExpandedTlvGen[TIdx] == Gen) continue;
				Scratch.ExpandedTlvGen[TIdx] = Gen;
				const auto& Node = Idx.TopLevelVarDecls[TIdx];
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, Node.ModuleId);
			}
			for (const std::uint32_t AIdx : Idx.AliasesByName[NameId])
			{
				const auto& Node = Idx.Aliases[AIdx];
				if (!Idx.CanAccess(Node.ModuleId, Node.bExported, FromMod)) continue;
				Scratch.ReachedAliasGen[AIdx] = Gen;
				if (Scratch.ExpandedAliasGen[AIdx] == Gen) continue;
				Scratch.ExpandedAliasGen[AIdx] = Gen;
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, Node.ModuleId);
			}
			for (const std::uint32_t HAIdx : Idx.HostAliasesByName[NameId])
			{
				if (Scratch.ExpandedHostAliasGen[HAIdx] == Gen) continue;
				Scratch.ExpandedHostAliasGen[HAIdx] = Gen;
				for (const FNameId OutId : Idx.HostAliases[HAIdx].OutgoingNames) EnqueueId(OutId, FromMod);
			}
			for (const std::uint32_t SIdx : Idx.StructsByName[NameId])
			{
				const auto& Node = Idx.Structs[SIdx];
				if (!Idx.CanAccess(Node.ModuleId, Node.bExported, FromMod)) continue;
				Scratch.ReachedStructGen[SIdx] = Gen;
				if (Scratch.ExpandedStructGen[SIdx] == Gen) continue;
				Scratch.ExpandedStructGen[SIdx] = Gen;
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, Node.ModuleId);
			}
			for (const std::uint32_t CIdx : Idx.ClassesByName[NameId])
			{
				const auto& Node = Idx.Classes[CIdx];
				if (!Idx.CanAccess(Node.ModuleId, Node.bExported, FromMod)) continue;
				Scratch.ReachedClassGen[CIdx] = Gen;
				if (Scratch.ExpandedClassGen[CIdx] == Gen) continue;
				Scratch.ExpandedClassGen[CIdx] = Gen;
				for (const FNameId OutId : Node.OutgoingNames) EnqueueId(OutId, Node.ModuleId);
			}
			for (const std::uint32_t MTIdx : Idx.ModuleTypesByName[NameId])
			{
				if (Scratch.ExpandedModTypeGen[MTIdx] == Gen) continue;
				Scratch.ExpandedModTypeGen[MTIdx] = Gen;
				for (const FNameId OutId : Idx.ModuleTypes[MTIdx].OutgoingNames) EnqueueId(OutId, FromMod);
			}
		}

		// 3. Sort reached names strictly by canonical string value (NEVER by FNameId!).
		std::sort(Scratch.ReachedNameIds.begin(), Scratch.ReachedNameIds.end(),
		    [&](const FNameId A, const FNameId B)
		    {
			    return Idx.InternedNames[A] < Idx.InternedNames[B];
		    });

		const auto HashRelevantMethods = [&](const std::vector<FSymbolProofIndex::FMethodProofNode>& Methods)
		{
			std::size_t RelevantCount = 0;
			for (const auto& M : Methods)
			{
				const bool bRelevant = M.bAlwaysRelevant ||
				    (M.SimpleNameId != 0 && Scratch.ReachedNameGen[M.SimpleNameId] == Gen);
				if (!bRelevant) continue;
				++RelevantCount;
				HashU64(H, M.CanonicalDigest);
			}
			HashU64(H, RelevantCount);
		};

		for (const FNameId NameId : Scratch.ReachedNameIds)
		{
			for (const std::uint32_t FnIdx : Idx.FreeFunctionsByName[NameId])
			{
				if (Scratch.EmittedFnGen[FnIdx] == Gen) continue;
				const auto& Node = Idx.FreeFunctions[FnIdx];
				if (Scratch.ReachedFnGen[FnIdx] != Gen && !Idx.CanAccess(Node.ModuleId, Node.bExported, OwnerModId)) continue;
				Scratch.EmittedFnGen[FnIdx] = Gen;
				HashU64(H, Node.CanonicalDigest);
			}
			for (const std::uint32_t CIdx : Idx.ConceptsByName[NameId])
			{
				if (Scratch.EmittedConceptGen[CIdx] == Gen) continue;
				const auto& Node = Idx.Concepts[CIdx];
				if (Scratch.ReachedConceptGen[CIdx] != Gen && !Idx.CanAccess(Node.ModuleId, Node.bExported, OwnerModId)) continue;
				Scratch.EmittedConceptGen[CIdx] = Gen;
				HashU64(H, Node.CanonicalDigest);
			}
			for (const std::uint32_t NIdx : Idx.NativesByName[NameId])
			{
				if (Scratch.EmittedNativeGen[NIdx] == Gen) continue;
				Scratch.EmittedNativeGen[NIdx] = Gen;
				const auto& Node = Idx.Natives[NIdx];
				HashU64(H, Node.BaseDigest);
				if (ActiveProgram->ModuleEnvironment && !Node.ProviderId.empty())
				{
					HashU64(H, ActiveProgram->ModuleEnvironment->CanAccessOwner(
					    Idx.ModuleSourceOwners[OwnerModId], Node.ProviderId) ? 1u : 0u);
				}
			}
			if (Idx.TypeMethodDigestByName[NameId] != 0)
			{
				HashStr(H, "tmd");
				HashStr(H, Idx.InternedNames[NameId]);
				HashU64(H, Idx.TypeMethodDigestByName[NameId]);
			}
			if (Idx.MethodDeclDigestByName[NameId] != 0)
			{
				HashStr(H, "mdd");
				HashStr(H, Idx.InternedNames[NameId]);
				HashU64(H, Idx.MethodDeclDigestByName[NameId]);
			}
			for (const std::uint32_t SIdx : Idx.StructsByName[NameId])
			{
				if (Scratch.EmittedStructGen[SIdx] == Gen) continue;
				const auto& Node = Idx.Structs[SIdx];
				if (Scratch.ReachedStructGen[SIdx] != Gen && !Idx.CanAccess(Node.ModuleId, Node.bExported, OwnerModId)) continue;
				Scratch.EmittedStructGen[SIdx] = Gen;
				HashU64(H, Node.HeaderFieldsCtorsDigest);
				HashRelevantMethods(Node.Methods);
			}
			for (const std::uint32_t CIdx : Idx.ClassesByName[NameId])
			{
				if (Scratch.EmittedClassGen[CIdx] == Gen) continue;
				const auto& Node = Idx.Classes[CIdx];
				if (Scratch.ReachedClassGen[CIdx] != Gen && !Idx.CanAccess(Node.ModuleId, Node.bExported, OwnerModId)) continue;
				Scratch.EmittedClassGen[CIdx] = Gen;
				HashU64(H, Node.HeaderFieldsCtorsDigest);
				HashRelevantMethods(Node.Methods);
			}
			for (const std::uint32_t IIdx : Idx.InterfacesByName[NameId])
			{
				if (Scratch.EmittedInterfaceGen[IIdx] == Gen) continue;
				const auto& Node = Idx.Interfaces[IIdx];
				if (!Idx.CanAccess(Node.ModuleId, Node.bExported, OwnerModId)) continue;
				Scratch.EmittedInterfaceGen[IIdx] = Gen;
				HashU64(H, Node.HeaderDigest);
				HashRelevantMethods(Node.Methods);
			}
			for (const std::uint32_t MTIdx : Idx.ModuleTypesByName[NameId])
			{
				if (Scratch.EmittedModTypeGen[MTIdx] == Gen) continue;
				Scratch.EmittedModTypeGen[MTIdx] = Gen;
				HashStr(H, "mt");
				HashU64(H, Idx.ModuleTypes[MTIdx].LayoutFingerprint);
			}
			for (const std::uint32_t HTIdx : Idx.HostTypesByName[NameId])
			{
				if (Scratch.EmittedHostTypeGen[HTIdx] == Gen) continue;
				Scratch.EmittedHostTypeGen[HTIdx] = Gen;
				HashU64(H, Idx.HostTypes[HTIdx].CanonicalDigest);
			}
			for (const std::uint32_t HAIdx : Idx.HostAliasesByName[NameId])
			{
				if (Scratch.EmittedHostAliasGen[HAIdx] == Gen) continue;
				Scratch.EmittedHostAliasGen[HAIdx] = Gen;
				HashU64(H, Idx.HostAliases[HAIdx].CanonicalDigest);
			}
			for (const std::uint32_t GIdx : Idx.GlobalsByName[NameId])
			{
				if (Scratch.EmittedGlobalGen[GIdx] == Gen) continue;
				Scratch.EmittedGlobalGen[GIdx] = Gen;
				HashU64(H, Idx.Globals[GIdx].CanonicalDigest);
			}
			for (const std::uint32_t TIdx : Idx.TopLevelVarDeclsByName[NameId])
			{
				if (Scratch.EmittedTlvGen[TIdx] == Gen) continue;
				Scratch.EmittedTlvGen[TIdx] = Gen;
				HashU64(H, Idx.TopLevelVarDecls[TIdx].CanonicalDigest);
			}
			for (const std::uint32_t AIdx : Idx.AliasesByName[NameId])
			{
				if (Scratch.EmittedAliasGen[AIdx] == Gen) continue;
				const auto& Node = Idx.Aliases[AIdx];
				if (Scratch.ReachedAliasGen[AIdx] != Gen && !Idx.CanAccess(Node.ModuleId, Node.bExported, OwnerModId)) continue;
				Scratch.EmittedAliasGen[AIdx] = Gen;
				HashU64(H, Node.CanonicalDigest);
			}
			for (const std::uint32_t EIdx : Idx.EnumsByName[NameId])
			{
				if (Scratch.EmittedEnumGen[EIdx] == Gen) continue;
				Scratch.EmittedEnumGen[EIdx] = Gen;
				HashU64(H, Idx.Enums[EIdx].CanonicalDigest);
			}
		}

		return H == 0 ? 1u : H;
	}

	void VeroScriptCompiler::PrecomputeEmissionProofsForProgram(
	    const FProgram& Program,
	    const std::vector<const FStructDecl*>& AllStructDecls)
	{
		auto* Scope = FCompileEmissionScope::Current;
		if (bInspectDeclarations || !Scope || !Scope->Cache || !Module)
		{
			return;
		}

		// Layer A/C freeze before method & free-function emission.
		EnsureSymbolProofIndex();
		const FProgramEmissionGeneration FrozenGen = CaptureCurrentEmissionGeneration();
		const std::uint64_t SurfaceDigest = bEnableSurfaceProofFastPath ? ComputeProgramSurfaceDigest() : 0u;

		struct FPrecomputeCandidate
		{
			std::string LinkageName;
			std::string ReturnType;
			std::string OwnerModulePath;
			std::string OwnerTypeName;
			std::string ClosureTypeName;
			std::vector<std::uint8_t> ParamFlags;
			const std::vector<FFunctionParam>* Parameters = nullptr;
			const FBlockStmt* Body = nullptr;
			FSourceLocation Location = {};
			bool bIsMethod = false;
		};

		std::vector<FPrecomputeCandidate> Candidates;
		std::vector<std::string> LookupNames;

		const auto TryAddMethodCandidate = [&](
		    const std::string& TypeLinkageName,
		    const std::string& OwnerModPath,
		    const FMethodDecl& Method)
		{
			if (!TemplateParameterNames(Method).empty() || Method.bDeleted || !Method.Body)
			{
				return;
			}
			std::string MethodName;
			bool bIsVirtual = false;
			if (Method.bIsStatic)
			{
				MethodName = MakeMethodFunctionName(
				    TypeLinkageName,
				    Method.Name,
				    CanonicalMethodParamTypeNames(Method, OwnerModPath, {}),
				    Method.bIsConst);
			}
			else if (!TryGetValidatedMethodMetadata(Method, TypeLinkageName, OwnerModPath, MethodName, bIsVirtual))
			{
				MethodName = MakeMethodFunctionName(
				    TypeLinkageName,
				    Method.Name,
				    CanonicalMethodParamTypeNames(Method, OwnerModPath, {}),
				    Method.bIsConst);
			}
			const std::uint16_t FnIdx = FindFunctionIndex(MethodName);
			if (FnIdx == static_cast<std::uint16_t>(-1) || FnIdx >= Module->Functions.size())
			{
				return;
			}
			const auto& Stub = Module->Functions[FnIdx];
			if (Stub.bDefaulted) return;
			FPrecomputeCandidate Cand;
			Cand.LinkageName = MethodName;
			Cand.ReturnType = Method.ReturnType;
			Cand.OwnerModulePath = OwnerModPath;
			Cand.OwnerTypeName = Method.bIsStatic ? std::string{} : TypeLinkageName;
			Cand.ClosureTypeName = Stub.ClosureTypeName;
			Cand.ParamFlags = Stub.ParamFlags;
			Cand.Parameters = &Method.Parameters;
			Cand.Body = Method.Body.get();
			Cand.Location = Method.Location;
			Cand.bIsMethod = !Method.bIsStatic;
			LookupNames.push_back(MethodName);
			Candidates.push_back(std::move(Cand));
		};

		for (const FStructDecl* const StructDeclPtr : AllStructDecls)
		{
			if (!StructDeclPtr) continue;
			const FStructDecl& StructDecl = *StructDeclPtr;
			if (!TemplateParameterNames(StructDecl).empty() || StructDecl.bPrecompiledPackage) continue;
			const std::string TypeLinkageName =
			    GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name);
			for (const FMethodDecl& Method : StructDecl.Methods)
			{
				TryAddMethodCandidate(TypeLinkageName, StructDecl.ModulePath, Method);
			}
		}
		for (const FClassDecl& ClassDecl : Program.Classes)
		{
			if (!TemplateParameterNames(ClassDecl).empty() || ClassDecl.bPrecompiledPackage) continue;
			const std::string TypeLinkageName =
			    GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name);
			for (const FMethodDecl& Method : ClassDecl.Methods)
			{
				TryAddMethodCandidate(TypeLinkageName, ClassDecl.ModulePath, Method);
			}
		}
		for (const FFunctionDecl& Function : Program.Functions)
		{
			if (!TemplateParameterNames(Function).empty() || Function.bPrecompiledPackage ||
			    Function.bDeleted || !Function.Body)
			{
				continue;
			}
			const std::string FnName = MakeFreeFunctionLinkageName(Function);
			const std::uint16_t FnIdx = FindFunctionIndex(FnName);
			if (FnIdx == static_cast<std::uint16_t>(-1) || FnIdx >= Module->Functions.size())
			{
				continue;
			}
			const auto& Stub = Module->Functions[FnIdx];
			if (Stub.bDefaulted) continue;
			FPrecomputeCandidate Cand;
			Cand.LinkageName = FnName;
			Cand.ReturnType = Function.ReturnType;
			Cand.OwnerModulePath = Function.ModulePath;
			Cand.OwnerTypeName = {};
			Cand.ClosureTypeName = Stub.ClosureTypeName;
			Cand.ParamFlags = Stub.ParamFlags;
			Cand.Parameters = &Function.Parameters;
			Cand.Body = Function.Body.get();
			Cand.Location = Function.Location;
			Cand.bIsMethod = false;
			LookupNames.push_back(FnName);
			Candidates.push_back(std::move(Cand));
		}

		if (Candidates.empty())
		{
			return;
		}

		// Layer B: Batch-read cache hints under a single lock acquisition.
		Scope->PrefetchedHintsByIndex.clear();
		Scope->PrefetchedHints.clear();
		Scope->Cache->FindBatch(LookupNames, Scope->PrefetchedHintsByIndex);
		EmissionProofStats.BatchHintPrefetched += Candidates.size();

		if (!bEnableParallelMethodProofPrecompute)
		{
			Scope->PrefetchedHints.reserve(Candidates.size());
			for (std::size_t I = 0; I < Candidates.size(); ++I)
			{
				Scope->PrefetchedHints.emplace(Candidates[I].LinkageName, Scope->PrefetchedHintsByIndex[I]);
			}
			return;
		}

		// Layer B: Parallel precomputation of free functions and struct/class methods on frozen read-only inputs.
		// Fuses 0.8.1 AST extension hashing, relative location hashing, and surface-proof eligibility into a single walk.
		const std::size_t EffectiveThreads = CompileConcurrency::ResolveEffectiveCompileThreads(MaxParallelCompileThreads);
		const auto& BatchHints = Scope->PrefetchedHintsByIndex;
		std::vector<FPrecomputedFunctionProof> Results(Candidates.size());
		CompileConcurrency::ParallelForBounded(Candidates.size(), MaxParallelCompileThreads,
		    [&](const std::size_t Idx)
		{
			const auto& Cand = Candidates[Idx];
			FPrecomputedFunctionProof Out;
			Out.Generation = FrozenGen;
			Out.PrefetchedHintIndex = static_cast<std::uint32_t>(Idx);

			const FBlockStmt& Body = *Cand.Body;
			const auto& Params = *Cand.Parameters;
			const FSourceLocation& Origin = Cand.Location;

			// 1. Body semantic hash base + fused single-pass walk for 0.8.1 extensions, relative locations & surface eligibility.
			std::uint64_t BodyH = ComputeCallableSemanticIdentity(&Body, nullptr, false);
			std::uint64_t RelH = FnvOffsetBasis;
			bool bAllowShift = (Origin.Line > 0);
			bool bHasGuardedSyntax = TypeTextHasDeducedOrDecltypePlaceholder(Cand.ReturnType);
			if (!bHasGuardedSyntax)
			{
				for (const auto& P : Params)
				{
					if (P.bIsParameterPack || P.bIsShorthandAuto || P.TypePlaceholder.IsPlaceholder() ||
					    TypeTextHasDeducedOrDecltypePlaceholder(P.TypeName))
					{
						bHasGuardedSyntax = true;
						break;
					}
				}
			}
			const auto RecordLoc = [&](const FSourceLocation& Loc)
			{
				if (Loc.Line == 0)
				{
					HashU64(RelH, 0u);
					return;
				}
				const bool bSameFile = (Loc.FileLabel == Origin.FileLabel);
				if (!bSameFile || Origin.Line == 0 || Loc.Line < Origin.Line ||
				    (Loc.Line == Origin.Line && Loc.Column < Origin.Column))
				{
					bAllowShift = false;
					HashU64(RelH, 1u);
					HashStr(RelH, Loc.FileLabel);
					HashU64(RelH, Loc.Line);
					HashU64(RelH, Loc.Column);
					return;
				}
				const std::uint32_t RelLine = Loc.Line - Origin.Line;
				const std::uint32_t RelCol = (Loc.Line == Origin.Line) ? (Loc.Column - Origin.Column) : Loc.Column;
				HashU64(RelH, 2u);
				HashU64(RelH, RelLine);
				HashU64(RelH, RelCol);
			};
			RecordLoc(Body.Location);
			VisitBlockNodes(Body,
			    [&](const FExpr& E)
			    {
				    RecordLoc(E.Location);
				    switch (E.Kind)
				    {
				    case EExprKind::ArrayInit:
				    {
					    const auto& A = static_cast<const FArrayInitExpr&>(E);
					    HashU64(BodyH, (A.bHasTrailingComma ? 1u : 0u) | (A.bIsDesignated ? 2u : 0u));
					    HashU64(BodyH, A.DesignatedEntries.size());
					    for (const auto& D : A.DesignatedEntries)
					    {
						    HashStr(BodyH, D.FieldName);
						    HashU64(BodyH, D.Value ? 1u : 0u);
					    }
					    if (A.bIsDesignated) bHasGuardedSyntax = true;
					    break;
				    }
				    case EExprKind::Lambda:
				    {
					    const auto& L = static_cast<const FLambdaExpr&>(E);
					    HashTemplateParamList(BodyH, L.TemplateParameters);
					    HashStr(BodyH, L.RequiresClause.ConditionSource);
					    HashPlaceholderSpec(BodyH, L.ReturnPlaceholder);
					    HashU64(BodyH, L.TrailingReturnArrowLocation.Line != 0 ? 1u : 0u);
					    if (!bHasGuardedSyntax &&
					        (!L.TemplateParameters.IsEmpty() || !L.RequiresClause.ConditionSource.empty() ||
					            L.ReturnPlaceholder.IsPlaceholder() ||
					            TypeTextHasDeducedOrDecltypePlaceholder(L.ReturnType)))
					    {
						    bHasGuardedSyntax = true;
					    }
					    for (const auto& P : L.Parameters)
					    {
						    HashU64(BodyH, (P.bIsParameterPack ? 1u : 0u) | (P.bIsShorthandAuto ? 2u : 0u));
						    HashPlaceholderSpec(BodyH, P.TypePlaceholder);
						    HashU64(BodyH, static_cast<std::uint64_t>(P.InitializerKind));
						    if (!bHasGuardedSyntax &&
						        (P.bIsParameterPack || P.bIsShorthandAuto || P.TypePlaceholder.IsPlaceholder() ||
						            TypeTextHasDeducedOrDecltypePlaceholder(P.TypeName)))
						    {
							    bHasGuardedSyntax = true;
						    }
					    }
					    break;
				    }
				    case EExprKind::PackExpansion:
					    HashU64(BodyH, 0x5041434Bull);
					    bHasGuardedSyntax = true;
					    break;
				    case EExprKind::SizeofPack:
					    HashStr(BodyH, static_cast<const FSizeofPackExpr&>(E).PackName);
					    bHasGuardedSyntax = true;
					    break;
				    case EExprKind::Fold:
				    {
					    const auto& F = static_cast<const FFoldExpr&>(E);
					    HashU64(BodyH, static_cast<std::uint64_t>(F.FoldKind));
					    HashU64(BodyH, static_cast<std::uint64_t>(F.Op));
					    HashU64(BodyH, F.Init ? 1u : 0u);
					    bHasGuardedSyntax = true;
					    break;
				    }
				    default:
					    break;
				    }
			    },
			    [&](const FStmt& S)
			    {
				    RecordLoc(S.Location);
				    switch (S.Kind)
				    {
				    case EStmtKind::VarDecl:
				    {
					    const auto& V = static_cast<const FVarDeclStmt&>(S);
					    HashU64(BodyH, static_cast<std::uint64_t>(V.InitializerKind));
					    HashPlaceholderSpec(BodyH, V.TypePlaceholder);
					    if (!bHasGuardedSyntax &&
					        (V.TypePlaceholder.Kind == EPlaceholderKind::DecltypeAuto ||
					            V.TypeName.find("decltype") != std::string::npos))
					    {
						    bHasGuardedSyntax = true;
					    }
					    break;
				    }
				    case EStmtKind::StructuredBinding:
				    {
					    const auto& SB = static_cast<const FStructuredBindingStmt&>(S);
					    HashPlaceholderSpec(BodyH, SB.Placeholder);
					    HashU64(BodyH, (SB.bIsConst ? 1u : 0u) | (SB.bIsRef ? 2u : 0u));
					    HashU64(BodyH, static_cast<std::uint64_t>(SB.InitializerKind));
					    HashU64(BodyH, SB.Names.size());
					    for (const auto& N : SB.Names) HashStr(BodyH, N.Name);
					    bHasGuardedSyntax = true;
					    break;
				    }
				    case EStmtKind::ForEach:
				    {
					    const auto& FE = static_cast<const FForEachStmt&>(S);
					    HashPlaceholderSpec(BodyH, FE.ElementPlaceholder);
					    HashU64(BodyH, FE.StructuredBindings.size());
					    for (const auto& N : FE.StructuredBindings) HashStr(BodyH, N.Name);
					    break;
				    }
				    case EStmtKind::If:
					    HashU64(BodyH, static_cast<const FIfStmt&>(S).Init ? 1u : 0u);
					    break;
				    case EStmtKind::Switch:
					    HashU64(BodyH, static_cast<const FSwitchStmt&>(S).Init ? 1u : 0u);
					    break;
				    default:
					    break;
				    }
			    });

			// 2. Hash parameters once for both BodySemanticHash and ParameterScopeDigest.
			std::uint64_t ParamH = FnvOffsetBasis;
			HashStr(ParamH, "proof:v3:params");
			HashStr(ParamH, Cand.ReturnType);
			HashU64(ParamH, Params.size());
			for (const auto& P : Params)
			{
				const std::uint64_t Flags = (P.bIsConst ? 1u : 0u) | (P.bIsRef ? 2u : 0u) | (P.bIsVariadic ? 4u : 0u) |
				    (P.DefaultValue ? 8u : 0u) | (P.bIsParameterPack ? 16u : 0u) | (P.bIsShorthandAuto ? 32u : 0u);
				HashStr(BodyH, P.Name);
				HashStr(BodyH, P.TypeName);
				HashU64(BodyH, Flags);
				HashPlaceholderSpec(BodyH, P.TypePlaceholder);
				HashU64(BodyH, static_cast<std::uint64_t>(P.InitializerKind));
				HashDeclMeta(BodyH, P.DeclMeta);

				HashStr(ParamH, P.Name);
				HashStr(ParamH, P.TypeName);
				HashU64(ParamH, Flags);
				HashPlaceholderSpec(ParamH, P.TypePlaceholder);
				HashU64(ParamH, static_cast<std::uint64_t>(P.InitializerKind));
				HashDeclMeta(ParamH, P.DeclMeta);

				if (P.DefaultValue)
				{
					const std::uint64_t DefId = ComputeCallableSemanticIdentity(nullptr, P.DefaultValue.get(), false);
					HashU64(BodyH, DefId);
					Hash081AstExtensions(BodyH, nullptr, P.DefaultValue.get());
					HashU64(ParamH, DefId);
					Hash081AstExtensions(ParamH, nullptr, P.DefaultValue.get());
				}
			}

			Out.BodySemanticHash = (BodyH == 0u ? 1u : BodyH);
			Out.ParameterScopeDigest = (ParamH == 0u ? 1u : ParamH);
			Out.RelativeLocationDigest = (RelH == 0u ? 1u : RelH);
			Out.bAllowLocationShift = bAllowShift;
			Out.bEligibleForSurfaceProof = !bHasGuardedSyntax;

			const auto& Hint = BatchHints[Idx].Record;
			const bool bSurfaceHitLikely = bEnableSurfaceProofFastPath &&
			    Out.bEligibleForSurfaceProof &&
			    SurfaceDigest != 0u &&
			    Hint &&
			    Hint->ProofFormatVersion == EmissionProofFormatVersion &&
			    Hint->ProgramSurfaceDigest == SurfaceDigest &&
			    Hint->ParameterScopeDigest == Out.ParameterScopeDigest &&
			    Hint->BodySemanticHash == Out.BodySemanticHash;
			if (!bSurfaceHitLikely && (Hint || EffectiveThreads > 1))
			{
				Out.SymbolProofDigest = ComputeFunctionSymbolProofDigest(
				    Body, Cand.ReturnType, Params,
				    Cand.OwnerModulePath, Cand.OwnerTypeName);
				Out.bHasSymbolProof = true;
			}
			Results[Idx] = Out;
		});

		// Merge results in stable deterministic order.
		PrecomputedFunctionProofs.reserve(PrecomputedFunctionProofs.size() + Candidates.size());
		std::size_t MethodCount = 0;
		std::size_t FreeFnCount = 0;
		for (std::size_t I = 0; I < Candidates.size(); ++I)
		{
			PrecomputedFunctionProofs[Candidates[I].Body] = Results[I];
			if (Candidates[I].bIsMethod)
			{
				++MethodCount;
			}
			else
			{
				++FreeFnCount;
			}
		}
		EmissionProofStats.PrecomputedMethods += MethodCount;
		EmissionProofStats.PrecomputedFreeFunctions += FreeFnCount;
		if (CompileConcurrency::ResolveEffectiveCompileThreads(MaxParallelCompileThreads) > 1)
		{
			ParallelCompiledFunctions += Candidates.size();
		}
	}

	bool VeroScriptCompiler::TryReplayCachedFunction(
	    const std::uint16_t FunctionIndex,
	    const std::string& Name,
	    const std::string& ReturnType,
	    const std::vector<FFunctionParam>& Parameters,
	    const std::string& OwnerModulePath,
	    const std::string& OwnerTypeName,
	    const std::uint16_t OwnerTypeIndex,
	    const FSourceLocation& Location,
	    const FBlockStmt& Body,
	    const std::uint64_t BodySemanticHash,
	    const std::uint64_t HostFingerprint,
	    const std::uint64_t ParameterScopeDigest,
	    const std::uint64_t ProgramSurfaceDigest,
	    const bool bEligibleForSurfaceProof,
	    const bool bHasPrecomputedSymbolProof,
	    std::uint64_t& InOutSymbolProofDigest,
	    const bool bHasPrecomputedRelLoc,
	    const std::uint64_t PrecomputedRelLocDigest,
	    const bool PrecomputedAllowShift,
	    const bool bIsMethod,
	    const bool bIsVirtual,
	    const bool bIsConstMethod,
	    const bool bConstexpr,
	    const bool bAllowImplicitZeroReturn,
	    const std::uint32_t PrefetchedHintIndex)
	{
		(void)ReturnType;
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
		std::shared_ptr<const FRelocatableFunctionRecord> Record;
		if (PrefetchedHintIndex < Scope->PrefetchedHintsByIndex.size())
		{
			Record = Scope->PrefetchedHintsByIndex[PrefetchedHintIndex].Record;
			bWasEvicted = Scope->PrefetchedHintsByIndex[PrefetchedHintIndex].bWasEvicted;
		}
		else if (const auto HintIt = Scope->PrefetchedHints.find(Name); HintIt != Scope->PrefetchedHints.end())
		{
			Record = HintIt->second.Record;
			bWasEvicted = HintIt->second.bWasEvicted;
		}
		else
		{
			Record = Scope->Cache->Find(Name, &bWasEvicted);
		}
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
		bool bCurAllowShift = PrecomputedAllowShift;
		const std::uint64_t CurRelLocDigest = bHasPrecomputedRelLoc
		    ? PrecomputedRelLocDigest
		    : ComputeRelativeLocationDigest(Body, Location, bCurAllowShift);
		const std::int64_t DeltaLine =
		    static_cast<std::int64_t>(Location.Line) - static_cast<std::int64_t>(Record->Location.Line);
		const std::int64_t DeltaColumn =
		    static_cast<std::int64_t>(Location.Column) - static_cast<std::int64_t>(Record->Location.Column);
		const bool bShifted = (DeltaLine != 0 || DeltaColumn != 0);

		// 1. Validate proof version, host fingerprint, parameter scope, identity, body hash, relative locations.
		if (Record->ProofFormatVersion != EmissionProofFormatVersion)
		{
			++Scope->Stats.FallbackQuery;
			++Scope->Stats.ReplayRejectSymbol;
			return false;
		}
		if (Record->HostFingerprint != HostFingerprint)
		{
			++Scope->Stats.FallbackQuery;
			++Scope->Stats.ReplayRejectHost;
			return false;
		}
		if (Record->ParameterScopeDigest != ParameterScopeDigest ||
		    Record->ModulePath != OwnerModulePath ||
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
		// FallbackTypeOrLayout before proof checks classify general symbol changes.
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
				for (const auto& E : Rec.SharedInstanceDependencies)
				{
					if (E.OldFunctionIndex < Maps.Functions.size()) Maps.Functions[E.OldFunctionIndex] = BytecodeRemap::InvalidIndex;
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

		if (!Record->Types.empty())
		{
			std::uint16_t MaxTypeIdx = 0;
			for (const auto& T : Record->Types) MaxTypeIdx = std::max(MaxTypeIdx, T.OldIndex);
			EnsureCapacity(Maps.Types, MaxTypeIdx);
			for (const auto& T : Record->Types)
			{
				const std::uint16_t NewIdx = FindIndexedTypeIndexByName(T.TypeName);
				if (NewIdx == BytecodeRemap::InvalidIndex || ComputeTypeLayoutFingerprint(NewIdx) != T.LayoutFingerprint)
				{
					++Scope->Stats.FallbackTypeOrLayout;
					++Scope->Stats.ReplayRejectLayout;
					return false;
				}
				Maps.Types[T.OldIndex] = NewIdx;
			}
		}

		// Layer C -> Layer A -> Re-emit proof hierarchy.
		bool bSurfaceMatched = false;
		if (bEnableSurfaceProofFastPath &&
		    bEligibleForSurfaceProof &&
		    ProgramSurfaceDigest != 0u &&
		    Record->ProgramSurfaceDigest != 0u)
		{
			if (Record->ProgramSurfaceDigest == ProgramSurfaceDigest)
			{
				bSurfaceMatched = true;
				++Scope->Stats.SurfaceProofHits;
				++EmissionProofStats.SurfaceProofHits;
			}
			else
			{
				++Scope->Stats.SurfaceProofFallbacks;
				++EmissionProofStats.SurfaceProofFallbacks;
			}
		}

		if (!bSurfaceMatched)
		{
			if (Record->SymbolProofDigest == 0u)
			{
				++Scope->Stats.FallbackQuery;
				++Scope->Stats.ReplayRejectSymbol;
				return false;
			}
			if (!bHasPrecomputedSymbolProof || InOutSymbolProofDigest == 0u)
			{
				InOutSymbolProofDigest = ComputeFunctionSymbolProofDigest(
				    Body, ReturnType, Parameters, OwnerModulePath, OwnerTypeName);
			}
			if (Record->SymbolProofDigest != InOutSymbolProofDigest)
			{
				++Scope->Stats.FallbackQuery;
				++Scope->Stats.ReplayRejectSymbol;
				return false;
			}
			++Scope->Stats.PerFunctionProofHits;
			++EmissionProofStats.PerFunctionProofHits;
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

		// 3b. REPLAY-01 Phase 2: resolve and pre-validate module-owned shared pure instance dependencies
		// in deterministic topological order before mutating Module.
		std::vector<std::shared_ptr<const FSharedPureInstanceNode>> OrderedSharedNodes;
		std::vector<std::shared_ptr<const FSharedPureInstanceNode>> NodesToMaterialize;
		std::unordered_map<std::string, std::uint16_t> ResolvedSharedSlotByKey;
		std::uint64_t SharedConstexprWork = 0;

		if (!Record->SharedInstanceDependencies.empty())
		{
			if (!Scope->bEnableSharedPureInstancePrototype)
			{
				++Scope->Stats.FallbackSideEffect;
				++Scope->Stats.ReplayRejectSideEffect;
				return false;
			}
			std::unordered_set<std::string> VisitingKeys;
			std::unordered_set<std::string> VisitedKeys;
			const auto CollectOrderedNodes = [&](auto&& Self, const std::vector<FSharedInstanceDependencyEdge>& Edges) -> bool
			{
				std::vector<FSharedInstanceDependencyEdge> SortedEdges = Edges;
				std::sort(SortedEdges.begin(), SortedEdges.end(),
				    [](const FSharedInstanceDependencyEdge& A, const FSharedInstanceDependencyEdge& B)
				    {
					    if (A.CanonicalKey != B.CanonicalKey) return A.CanonicalKey < B.CanonicalKey;
					    return A.LinkageName < B.LinkageName;
				    });
				for (const auto& Edge : SortedEdges)
				{
					if (VisitingKeys.count(Edge.CanonicalKey) != 0)
					{
						++Scope->Stats.SharedPureInstanceRejectCycle;
						return false;
					}
					if (VisitedKeys.count(Edge.CanonicalKey) != 0)
					{
						continue;
					}
					const auto Node = Scope->Cache->FindSharedPureInstance(Edge.CanonicalKey);
					if (!Node || Node->NodeProofDigest != Edge.NodeProofDigest || Node->LinkageName != Edge.LinkageName)
					{
						return false;
					}
					VisitingKeys.insert(Edge.CanonicalKey);
					if (!Node->SharedInstanceDependencies.empty() && !Self(Self, Node->SharedInstanceDependencies))
					{
						return false;
					}
					VisitingKeys.erase(Edge.CanonicalKey);
					VisitedKeys.insert(Edge.CanonicalKey);
					OrderedSharedNodes.push_back(Node);
				}
				return true;
			};
			if (!CollectOrderedNodes(CollectOrderedNodes, Record->SharedInstanceDependencies))
			{
				++Scope->Stats.FallbackQuery;
				++Scope->Stats.ReplayRejectSymbol;
				return false;
			}

			const auto VerifySharedNode = [&](const FSharedPureInstanceNode& Node) -> bool
			{
				if (Node.ProofFormatVersion != EmissionProofFormatVersion ||
				    Node.HostFingerprint != HostFingerprint ||
				    Node.bEmitCoroutineBytecode != bEmitCoroutineBytecode ||
				    !ActiveProgram)
				{
					return false;
				}
				// Verify module visibility digest for the template's owning module.
				const FModuleId ModId = SymbolProofIndex ? SymbolProofIndex->LookupModuleId(Node.OwnerModulePath) : 0u;
				const std::uint64_t CurVisDigest = (SymbolProofIndex && ModId < SymbolProofIndex->ModuleImportsAndVisDigest.size())
				    ? SymbolProofIndex->ModuleImportsAndVisDigest[ModId]
				    : 0u;
				if (CurVisDigest != Node.ModuleVisibilityDigest)
				{
					return false;
				}
				// Find unique matching generic template declaration in ActiveProgram->Functions.
				const FFunctionDecl* MatchedDecl = nullptr;
				for (const auto& FnDecl : ActiveProgram->Functions)
				{
					if (FnDecl.ModulePath != Node.OwnerModulePath || !FnDecl.Body) continue;
					if (GetSymbolLinkageName(FnDecl.ModulePath, FnDecl.bExported, FnDecl.Name) != Node.BaseTemplateLinkageName) continue;
					if (FnDecl.ReturnType != Node.RawReturnType) continue;
					if (FnDecl.Parameters.size() != Node.RawParamTypes.size()) continue;
					const auto TNames = TemplateParameterNames(FnDecl);
					if (TNames != Node.TemplateParamNames) continue;
					bool bParamsMatch = true;
					for (std::size_t P = 0; P < FnDecl.Parameters.size(); ++P)
					{
						if (FnDecl.Parameters[P].TypeName != Node.RawParamTypes[P])
						{
							bParamsMatch = false;
							break;
						}
					}
					if (!bParamsMatch) continue;
					if (MatchedDecl != nullptr)
					{
						// Ambiguous template overload -> conservative fallback.
						return false;
					}
					MatchedDecl = &FnDecl;
				}
				if (!MatchedDecl || !MatchedDecl->Body)
				{
					return false;
				}
				if (MatchedDecl->bConstexpr != Node.bConstexpr ||
				    MatchedDecl->RequiresClause.ConditionSource != Node.RequiresConditionSource)
				{
					return false;
				}
				if (ComputeFunctionBodySemanticHash(*MatchedDecl->Body, MatchedDecl->Parameters) != Node.BodySemanticHash)
				{
					return false;
				}
				if (ComputeParameterScopeDigest(MatchedDecl->ReturnType, MatchedDecl->Parameters) != Node.ParameterScopeDigest)
				{
					return false;
				}
				if (ComputeFunctionSymbolProofDigest(
				        *MatchedDecl->Body, MatchedDecl->ReturnType, MatchedDecl->Parameters, Node.OwnerModulePath, std::string{}) !=
				    Node.SymbolProofDigest)
				{
					return false;
				}
				for (const auto& T : Node.Types)
				{
					const std::uint16_t NewIdx = FindIndexedTypeIndexByName(T.TypeName);
					if (NewIdx == BytecodeRemap::InvalidIndex || ComputeTypeLayoutFingerprint(NewIdx) != T.LayoutFingerprint)
					{
						return false;
					}
				}
				for (const auto& F : Node.Functions)
				{
					if (F.bIsNestedClosure) return false;
					const auto It = Module->FunctionIndices.find(F.LinkageName);
					if (It == Module->FunctionIndices.end() || It->second >= Module->Functions.size())
					{
						return false;
					}
					const auto& Cur = Module->Functions[It->second];
					if (Cur.ClosureTypeName != F.ClosureTypeName ||
					    Cur.bIsMethod != F.bIsMethod ||
					    Cur.bIsVirtual != F.bIsVirtual ||
					    Cur.bIsConstMethod != F.bIsConstMethod ||
					    Cur.ParamFlags != F.ParamFlags)
					{
						return false;
					}
				}
				for (const auto& G : Node.Globals)
				{
					if (G.bLocalStatic) return false;
					const auto It = Module->GlobalSlots.find(G.GlobalName);
					if (It == Module->GlobalSlots.end() || It->second >= Module->GlobalNames.size())
					{
						return false;
					}
					const std::string& CurType = It->second < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[It->second] : std::string{};
					const bool bCurConst = It->second < Module->GlobalMetadata.size() ? Module->GlobalMetadata[It->second].bConst : false;
					if (CurType != G.TypeName || bCurConst != G.bConst)
					{
						return false;
					}
				}
				if (!Node.Natives.empty())
				{
					if (!ActiveNatives) return false;
					const bool bUseNativeIndex = SymbolProofIndex &&
					    SymbolProofIndex->IndexedActiveNatives == ActiveNatives &&
					    SymbolProofIndex->IndexedActiveNativeCount == ActiveNatives->size();
					for (const auto& N : Node.Natives)
					{
						bool bExists = false;
						if (bUseNativeIndex)
						{
							if (const auto It = SymbolProofIndex->ActiveNativeRefsByName.find(N.Reference.Name);
							    It != SymbolProofIndex->ActiveNativeRefsByName.end())
							{
								for (const auto& Candidate : It->second)
								{
									if (Candidate == N.Reference) { bExists = true; break; }
								}
							}
						}
						else
						{
							bExists = std::any_of(ActiveNatives->begin(), ActiveNatives->end(),
							    [&](const FNativeFunction& Native) { return DescribeNativeFunction(Native) == N.Reference; });
						}
						if (!bExists) return false;
					}
				}
				if (!Node.RequiredExternalDependencies.empty())
				{
					if (!ActiveProgram->ModuleEnvironment) return false;
					const auto& Available = ActiveProgram->ModuleEnvironment->GetDescription().AvailableDependencies;
					for (const auto& Dep : Node.RequiredExternalDependencies)
					{
						if (std::find(Available.begin(), Available.end(), Dep) == Available.end()) return false;
					}
				}
				return true;
			};

			for (const auto& Node : OrderedSharedNodes)
			{
				if (!VerifySharedNode(*Node))
				{
					++Scope->Stats.FallbackQuery;
					++Scope->Stats.ReplayRejectSymbol;
					return false;
				}
				const auto ExistingIt = Module->FunctionIndices.find(Node->LinkageName);
				if (ExistingIt != Module->FunctionIndices.end())
				{
					if (ExistingIt->second >= Module->Functions.size())
					{
						++Scope->Stats.FallbackQuery;
						++Scope->Stats.ReplayRejectSymbol;
						return false;
					}
					const auto& Cur = Module->Functions[ExistingIt->second];
					if (Cur.ClosureTypeName != Node->Function.ClosureTypeName ||
					    Cur.bIsMethod != Node->Function.bIsMethod ||
					    Cur.bIsVirtual != Node->Function.bIsVirtual ||
					    Cur.bIsConstMethod != Node->Function.bIsConstMethod ||
					    Cur.bReturnsVoid != Node->Function.bReturnsVoid ||
					    Cur.bReturnsRef != Node->Function.bReturnsRef ||
					    Cur.ParamFlags != Node->Function.ParamFlags)
					{
						++Scope->Stats.FallbackQuery;
						++Scope->Stats.ReplayRejectSymbol;
						return false;
					}
					ResolvedSharedSlotByKey[Node->CanonicalKey] = ExistingIt->second;
				}
				else
				{
					NodesToMaterialize.push_back(Node);
					SharedConstexprWork += Node->ConstexprWorkConsumed;
				}
			}

			if (SharedConstexprWork > 0 && ConstantEvaluationState)
			{
				const auto& Lim = ActiveProgram ? ActiveProgram->ConstantEvaluationLimits : ConstantEvaluationLimits;
				if (Lim.MaxWork > 0 &&
				    ConstantEvaluationState->Work + Record->ConstexprWorkConsumed + SharedConstexprWork > Lim.MaxWork)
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
		const std::size_t SavedPendingSharedPureCount = Scope->PendingSharedPureNodes.size();
		const std::uint64_t SavedConstexprWork = ConstantEvaluationState ? ConstantEvaluationState->Work : 0u;
		const std::size_t SavedTrackedFnWatermark = TrackedEmissionFunctionWatermark;
		const std::size_t SavedTrackedNonClosureFns = TrackedEmissionNonClosureFunctions;
		const std::size_t SavedTrackedVirtualFns = TrackedEmissionVirtualFunctions;
		const std::size_t SavedTrackedGlobalWatermark = TrackedEmissionGlobalWatermark;
		const std::size_t SavedTrackedNonLocalStaticGlobals = TrackedEmissionNonLocalStaticGlobals;
		const std::size_t SavedPendingGenericStaticInits = PendingGenericStaticFieldInits.size();
		std::vector<std::string> AddedGlobalNames;
		std::vector<std::string> AddedFunctionNames;
		std::vector<std::string> AddedModuleOwnedPureKeys;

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
			// Module->Functions may have reallocated during speculative slot reservation;
			// refresh CurrentFunction so fallback compilation never sees a dangling pointer.
			if (CurrentFunction != nullptr && FunctionIndex < Module->Functions.size())
			{
				CurrentFunction = &Module->Functions[FunctionIndex];
			}
			for (const auto& PureKey : AddedModuleOwnedPureKeys)
			{
				Scope->ModuleOwnedPureInstances.erase(PureKey);
			}
			Scope->PendingSharedPureNodes.resize(SavedPendingSharedPureCount);
			if (ConstantEvaluationState)
			{
				ConstantEvaluationState->Work = SavedConstexprWork;
			}
			TrackedEmissionFunctionWatermark = SavedTrackedFnWatermark;
			TrackedEmissionNonClosureFunctions = SavedTrackedNonClosureFns;
			TrackedEmissionVirtualFunctions = SavedTrackedVirtualFns;
			TrackedEmissionGlobalWatermark = SavedTrackedGlobalWatermark;
			TrackedEmissionNonLocalStaticGlobals = SavedTrackedNonLocalStaticGlobals;
			PendingGenericStaticFieldInits.resize(SavedPendingGenericStaticInits);
			InvalidateLayoutIndex();
			++Scope->Stats.FallbackRollback;
			++Scope->Stats.ReplayRejectRollback;
			if (!NodesToMaterialize.empty())
			{
				++Scope->Stats.SharedPureInstanceRollbacks;
			}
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
			if (Module->Functions.size() >= (std::numeric_limits<std::uint16_t>::max)() ||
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

		// REPLAY-01 Phase 2: reserve unique slots and stage relocated bytecode for module-owned shared pure instances.
		std::vector<std::pair<std::uint16_t, FBytecodeFunction>> StagedSharedNodes;
		std::size_t SharedRelocatedCount = 0;
		if (!NodesToMaterialize.empty())
		{
			StagedSharedNodes.reserve(NodesToMaterialize.size());
			// Reserve all unique slots first in stable topological order.
			for (const auto& Node : NodesToMaterialize)
			{
				if (Module->Functions.size() >= (std::numeric_limits<std::uint16_t>::max)() ||
				    Module->FunctionIndices.count(Node->LinkageName) != 0)
				{
					Rollback();
					return false;
				}
				const std::uint16_t NewFnIdx = static_cast<std::uint16_t>(Module->Functions.size());
				Module->Functions.emplace_back();
				Module->FunctionIndices.emplace(Node->LinkageName, NewFnIdx);
				AddedFunctionNames.push_back(Node->LinkageName);
				ResolvedSharedSlotByKey[Node->CanonicalKey] = NewFnIdx;
			}
			// Populate pools and remap each staged shared node.
			for (const auto& Node : NodesToMaterialize)
			{
				if (ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel && ActiveAnalysisControl->ShouldCancel())
				{
					Rollback();
					return false;
				}
				if (!Node->RequiredExternalDependencies.empty())
				{
					std::string DepFailure;
					if (!MergeExternalDependencies(Module->RequiredExternalDependencies,
					        Node->RequiredExternalDependencies, DepFailure))
					{
						Rollback();
						return false;
					}
				}
				BytecodeRemap::FIndexMaps NodeMaps;
				if (!Node->Strings.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& [OldIdx, _] : Node->Strings) MaxIdx = std::max(MaxIdx, OldIdx);
					EnsureCapacity(NodeMaps.Strings, MaxIdx);
					for (const auto& [OldIdx, Val] : Node->Strings)
					{
						const std::uint16_t NewIdx = AddString(Val);
						if (HasError()) { Rollback(); return false; }
						NodeMaps.Strings[OldIdx] = NewIdx;
					}
				}
				if (!Node->WStrings.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& [OldIdx, _] : Node->WStrings) MaxIdx = std::max(MaxIdx, OldIdx);
					EnsureCapacity(NodeMaps.WStrings, MaxIdx);
					for (const auto& [OldIdx, Val] : Node->WStrings)
					{
						const std::uint16_t NewIdx = AddWString(Val);
						if (HasError()) { Rollback(); return false; }
						NodeMaps.WStrings[OldIdx] = NewIdx;
					}
				}
				if (!Node->Constants.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& C : Node->Constants) MaxIdx = std::max(MaxIdx, C.OldIndex);
					EnsureCapacity(NodeMaps.Constants, MaxIdx);
					for (const auto& C : Node->Constants)
					{
						FBytecodeConstant Relocated = C.Constant;
						if (Relocated.Kind == EConstantKind::Str)
						{
							if (Relocated.StringIndex >= NodeMaps.Strings.size() || NodeMaps.Strings[Relocated.StringIndex] == BytecodeRemap::InvalidIndex)
							{
								Rollback();
								return false;
							}
							Relocated.StringIndex = NodeMaps.Strings[Relocated.StringIndex];
						}
						else if (Relocated.Kind == EConstantKind::WStr)
						{
							if (Relocated.StringIndex >= NodeMaps.WStrings.size() || NodeMaps.WStrings[Relocated.StringIndex] == BytecodeRemap::InvalidIndex)
							{
								Rollback();
								return false;
							}
							Relocated.StringIndex = NodeMaps.WStrings[Relocated.StringIndex];
						}
						const std::uint16_t NewIdx = AddConstant(Relocated);
						if (HasError()) { Rollback(); return false; }
						NodeMaps.Constants[C.OldIndex] = NewIdx;
					}
				}
				if (!Node->Types.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& T : Node->Types) MaxIdx = std::max(MaxIdx, T.OldIndex);
					EnsureCapacity(NodeMaps.Types, MaxIdx);
					for (const auto& T : Node->Types)
					{
						const std::uint16_t NewIdx = FindIndexedTypeIndexByName(T.TypeName);
						if (NewIdx == BytecodeRemap::InvalidIndex) { Rollback(); return false; }
						NodeMaps.Types[T.OldIndex] = NewIdx;
					}
				}
				if (!Node->Functions.empty() || !Node->SharedInstanceDependencies.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& F : Node->Functions) MaxIdx = std::max(MaxIdx, F.OldIndex);
					for (const auto& E : Node->SharedInstanceDependencies) MaxIdx = std::max(MaxIdx, E.OldFunctionIndex);
					EnsureCapacity(NodeMaps.Functions, MaxIdx);
					for (const auto& F : Node->Functions)
					{
						const auto It = Module->FunctionIndices.find(F.LinkageName);
						if (It == Module->FunctionIndices.end()) { Rollback(); return false; }
						NodeMaps.Functions[F.OldIndex] = It->second;
					}
					for (const auto& E : Node->SharedInstanceDependencies)
					{
						const auto It = ResolvedSharedSlotByKey.find(E.CanonicalKey);
						if (It == ResolvedSharedSlotByKey.end()) { Rollback(); return false; }
						NodeMaps.Functions[E.OldFunctionIndex] = It->second;
					}
				}
				if (!Node->Globals.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& G : Node->Globals) MaxIdx = std::max(MaxIdx, G.OldIndex);
					EnsureCapacity(NodeMaps.Globals, MaxIdx);
					for (const auto& G : Node->Globals)
					{
						const auto It = Module->GlobalSlots.find(G.GlobalName);
						if (It == Module->GlobalSlots.end()) { Rollback(); return false; }
						NodeMaps.Globals[G.OldIndex] = It->second;
					}
				}
				if (!Node->Natives.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& N : Node->Natives) MaxIdx = std::max(MaxIdx, N.OldIndex);
					EnsureCapacity(NodeMaps.Natives, MaxIdx);
					for (const auto& N : Node->Natives)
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
						NodeMaps.Natives[N.OldIndex] = NewIdx;
					}
				}
				if (!Node->DebugFiles.empty())
				{
					std::uint16_t MaxIdx = 0;
					for (const auto& [OldIdx, _] : Node->DebugFiles) MaxIdx = std::max(MaxIdx, OldIdx);
					EnsureCapacity(NodeMaps.DebugFiles, MaxIdx);
					for (const auto& [OldIdx, FilePath] : Node->DebugFiles)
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
						NodeMaps.DebugFiles[OldIdx] = NewIdx;
					}
				}
				FBytecodeFunction NodeCandidate = Node->Function;
				if (!Node->OwnedFunctionLocationFileLabel.empty())
				{
					const auto DbgIt = std::find(Module->DebugFiles.begin(), Module->DebugFiles.end(),
					    Node->OwnedFunctionLocationFileLabel);
					NodeCandidate.Location.FileLabel = (DbgIt != Module->DebugFiles.end())
					    ? std::string_view(*DbgIt)
					    : std::string_view(Node->OwnedFunctionLocationFileLabel);
				}
				std::string NodeRemapError;
				if (!BytecodeRemap::RemapCode(NodeCandidate.Code, NodeMaps, NodeRemapError, &SharedRelocatedCount))
				{
					Rollback();
					return false;
				}
				for (auto& Dbg : NodeCandidate.DebugLines)
				{
					if (Dbg.Line == 0) continue;
					if (Dbg.FileIndex >= NodeMaps.DebugFiles.size() ||
					    NodeMaps.DebugFiles[Dbg.FileIndex] == BytecodeRemap::InvalidIndex)
					{
						Rollback();
						return false;
					}
					if (NodeMaps.DebugFiles[Dbg.FileIndex] != Dbg.FileIndex) ++SharedRelocatedCount;
					Dbg.FileIndex = NodeMaps.DebugFiles[Dbg.FileIndex];
				}
				StagedSharedNodes.emplace_back(ResolvedSharedSlotByKey[Node->CanonicalKey], std::move(NodeCandidate));
			}
		}

		// Bind caller's shared instance dependency edges into Maps.Functions.
		if (!Record->SharedInstanceDependencies.empty())
		{
			std::uint16_t MaxEdgeIdx = 0;
			for (const auto& E : Record->SharedInstanceDependencies) MaxEdgeIdx = std::max(MaxEdgeIdx, E.OldFunctionIndex);
			EnsureCapacity(Maps.Functions, MaxEdgeIdx);
			for (const auto& E : Record->SharedInstanceDependencies)
			{
				const auto It = ResolvedSharedSlotByKey.find(E.CanonicalKey);
				if (It == ResolvedSharedSlotByKey.end())
				{
					Rollback();
					return false;
				}
				Maps.Functions[E.OldFunctionIndex] = It->second;
			}
		}

		// Check cancellation before atomic commit.
		if (ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel && ActiveAnalysisControl->ShouldCancel())
		{
			Rollback();
			return false;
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

		// 7. Commit atomically (all staged shared pure nodes + caller together).
		for (std::size_t I = 0; I < StagedSharedNodes.size(); ++I)
		{
			Module->Functions[StagedSharedNodes[I].first] = std::move(StagedSharedNodes[I].second);
			if (I < NodesToMaterialize.size())
			{
				Scope->ModuleOwnedPureInstances[NodesToMaterialize[I]->LinkageName] = NodesToMaterialize[I];
				AddedModuleOwnedPureKeys.push_back(NodesToMaterialize[I]->LinkageName);
			}
		}
		Module->Functions[FunctionIndex] = std::move(Candidate);
		const std::uint64_t TotalConstexprWork = Record->ConstexprWorkConsumed + SharedConstexprWork;
		if (TotalConstexprWork > 0 && ConstantEvaluationState)
		{
			ConstantEvaluationState->Work += TotalConstexprWork;
		}
		++Scope->Stats.ReusedFunctions;
		if (Scope->bRecordIdentities)
		{
			Scope->ReusedFunctionNames.push_back(Name);
		}
		Scope->Stats.RelocatedIndices += RelocatedCount + SharedRelocatedCount;
		Scope->Stats.ReplayedSideEffects += SideEffectsReplayed + StagedSharedNodes.size();
		Scope->Stats.MaterializedSharedPureInstances += StagedSharedNodes.size();
		if (OrderedSharedNodes.size() > StagedSharedNodes.size())
		{
			Scope->Stats.ReusedSharedPureInstances += (OrderedSharedNodes.size() - StagedSharedNodes.size());
		}
		return true;
	}

	void VeroScriptCompiler::TryCaptureSharedPureInstanceNode(
	    const std::uint16_t FunctionIndex,
	    const std::string& Name,
	    const std::string& ReturnType,
	    const std::vector<FFunctionParam>& Parameters,
	    const std::string& OwnerModulePath,
	    const FSourceLocation& Location,
	    const FBlockStmt& Body,
	    const bool bConstexpr,
	    const bool bAllowImplicitZeroReturn,
	    const std::size_t FunctionsBefore,
	    const std::size_t GlobalsBefore,
	    const std::size_t ConstantsBefore,
	    const std::size_t TypesBefore,
	    const std::size_t MethodBindingsBefore,
	    const bool bCoroutineBefore,
	    const std::size_t PendingGenericStaticInitsBefore,
	    const std::uint64_t ConstexprWorkConsumed)
	{
		(void)ReturnType;
		(void)Parameters;
		auto* Scope = FCompileEmissionScope::Current;
		if (!Scope || !Scope->Cache || !Scope->bEnableSharedPureInstancePrototype ||
		    !Module || !ActiveProgram || FunctionIndex >= Module->Functions.size())
		{
			return;
		}
		const auto RejectImpure = [&]()
		{
			++Scope->Stats.SharedPureInstanceRejectImpure;
			Scope->ActiveTransaction.RejectedPureLinkageNames.insert(Name);
		};
		const auto RejectCycle = [&]()
		{
			++Scope->Stats.SharedPureInstanceRejectCycle;
			Scope->ActiveTransaction.RejectedPureLinkageNames.insert(Name);
		};

		const auto& Fn = Module->Functions[FunctionIndex];
		// Must be a strictly pure standalone generic function instantiation with no stateful side effects.
		if (ActiveTypeSubst.empty() ||
		    Fn.bIsMethod || Fn.bIsVirtual || Fn.bIsConstMethod || Fn.bDefaulted ||
		    Fn.SpecialMemberKind != ESpecialMemberKind::None ||
		    !Fn.LocalStaticInitializers.empty() ||
		    TypesBefore != Module->Types.size() ||
		    GlobalsBefore != Module->GlobalNames.size() ||
		    MethodBindingsBefore != MethodBindingCodegenInfo.size() ||
		    bCoroutineBefore != bEmittedCoroutineBytecode ||
		    PendingGenericStaticInitsBefore != PendingGenericStaticFieldInits.size())
		{
			RejectImpure();
			return;
		}

		// Any nested functions instantiated during this generic must themselves be verified pure shared instances.
		for (std::size_t I = FunctionsBefore; I < Module->Functions.size(); ++I)
		{
			if (I == FunctionIndex) continue;
			const auto& NestedFn = Module->Functions[I];
			if (Scope->ModuleOwnedPureInstances.find(NestedFn.Name) == Scope->ModuleOwnedPureInstances.end())
			{
				RejectImpure();
				return;
			}
		}

		// Match the exact template FFunctionDecl in ActiveProgram->Functions by body pointer.
		const auto ManglePos = Name.find('#');
		if (ManglePos == std::string::npos)
		{
			RejectImpure();
			return;
		}
		const std::string BaseTemplateLinkageName = Name.substr(0, ManglePos);
		const FFunctionDecl* MatchedDecl = nullptr;
		for (const auto& FnDecl : ActiveProgram->Functions)
		{
			if (FnDecl.Body.get() == &Body &&
			    FnDecl.ModulePath == OwnerModulePath &&
			    GetSymbolLinkageName(FnDecl.ModulePath, FnDecl.bExported, FnDecl.Name) == BaseTemplateLinkageName)
			{
				MatchedDecl = &FnDecl;
				break;
			}
		}
		if (!MatchedDecl)
		{
			RejectImpure();
			return;
		}

		std::set<std::uint16_t> Strings, Constants, Types, Functions, Globals, Natives, DebugFiles;
		CollectCodeReferences(Fn.Code, Strings, Constants, Types, Functions, Globals, Natives);
		for (const auto& Dbg : Fn.DebugLines)
		{
			if (Dbg.Line != 0) DebugFiles.insert(Dbg.FileIndex);
		}

		// Cycle & purity validation over all referenced functions and globals.
		std::vector<FSharedInstanceDependencyEdge> SharedDeps;
		std::vector<FRelocatableFunctionRecord::FFunctionRef> ExternalFuncs;
		for (const auto Idx : Functions)
		{
			if (Idx >= Module->Functions.size())
			{
				RejectImpure();
				return;
			}
			const auto& RefFn = Module->Functions[Idx];
			// Direct self-recursion or mutual recursion on active instantiation stack -> cycle rejection!
			if (Idx == FunctionIndex || RefFn.Name == Name || InstantiatingGenerics.count(RefFn.Name) != 0)
			{
				RejectCycle();
				return;
			}
			if (RefFn.Name.rfind("$L", 0) == 0 ||
			    RefFn.bDefaulted ||
			    RefFn.SpecialMemberKind != ESpecialMemberKind::None ||
			    Scope->ActiveTransaction.RejectedPureLinkageNames.count(RefFn.Name) != 0)
			{
				RejectImpure();
				return;
			}
			std::shared_ptr<const FSharedPureInstanceNode> DepNode;
			if (const auto It = Scope->ModuleOwnedPureInstances.find(RefFn.Name);
			    It != Scope->ModuleOwnedPureInstances.end())
			{
				DepNode = It->second;
			}
			if (DepNode)
			{
				// Transitive cycle check.
				std::unordered_set<std::string> Seen;
				std::vector<std::shared_ptr<const FSharedPureInstanceNode>> Stack{DepNode};
				while (!Stack.empty())
				{
					auto Cur = std::move(Stack.back());
					Stack.pop_back();
					if (!Cur || !Seen.insert(Cur->CanonicalKey).second) continue;
					if (Cur->LinkageName == Name)
					{
						RejectCycle();
						return;
					}
					for (const auto& Sub : Cur->SharedInstanceDependencies)
					{
						if (const auto SubNode = Scope->Cache->FindSharedPureInstance(Sub.CanonicalKey))
						{
							Stack.push_back(SubNode);
						}
						else if (const auto LocalIt = Scope->ModuleOwnedPureInstances.find(Sub.LinkageName);
						         LocalIt != Scope->ModuleOwnedPureInstances.end())
						{
							Stack.push_back(LocalIt->second);
						}
					}
				}
				SharedDeps.push_back({DepNode->CanonicalKey, DepNode->LinkageName, Idx, DepNode->NodeProofDigest});
			}
			else
			{
				ExternalFuncs.push_back({Idx, RefFn.Name, RefFn.ClosureTypeName, RefFn.ParamFlags,
				    RefFn.bIsMethod, RefFn.bIsVirtual, RefFn.bIsConstMethod, false});
			}
		}

		for (const auto Idx : Globals)
		{
			if (Idx >= Module->GlobalNames.size())
			{
				RejectImpure();
				return;
			}
			if (Idx < Module->GlobalMetadata.size() &&
			    (Module->GlobalMetadata[Idx].bLocalStatic || Module->GlobalMetadata[Idx].bStaticMember))
			{
				RejectImpure();
				return;
			}
		}

		auto Node = std::make_shared<FSharedPureInstanceNode>();
		EnsureSymbolProofIndex();
		Node->ProofFormatVersion = EmissionProofFormatVersion;
		Node->LinkageName = Name;
		Node->OwnerModulePath = OwnerModulePath;
		Node->BaseTemplateLinkageName = BaseTemplateLinkageName;
		Node->TemplateParamNames = TemplateParameterNames(*MatchedDecl);
		Node->RawReturnType = MatchedDecl->ReturnType;
		Node->RawParamTypes.reserve(MatchedDecl->Parameters.size());
		for (const auto& P : MatchedDecl->Parameters)
		{
			Node->RawParamTypes.push_back(P.TypeName);
		}
		Node->RequiresConditionSource = MatchedDecl->RequiresClause.ConditionSource;
		Node->ActiveTypeBindings.reserve(ActiveTypeSubst.size());
		for (const auto& [K, V] : ActiveTypeSubst)
		{
			Node->ActiveTypeBindings.emplace_back(K, V);
		}
		std::sort(Node->ActiveTypeBindings.begin(), Node->ActiveTypeBindings.end());

		const FModuleId ModId = SymbolProofIndex ? SymbolProofIndex->LookupModuleId(OwnerModulePath) : 0u;
		Node->ModuleVisibilityDigest = (SymbolProofIndex && ModId < SymbolProofIndex->ModuleImportsAndVisDigest.size())
		    ? SymbolProofIndex->ModuleImportsAndVisDigest[ModId]
		    : 0u;
		Node->HostFingerprint = ComputeEmissionHostFingerprint();
		Node->BodySemanticHash = ComputeFunctionBodySemanticHash(*MatchedDecl->Body, MatchedDecl->Parameters);
		Node->ParameterScopeDigest = ComputeParameterScopeDigest(MatchedDecl->ReturnType, MatchedDecl->Parameters);
		Node->SymbolProofDigest = ComputeFunctionSymbolProofDigest(
		    *MatchedDecl->Body, MatchedDecl->ReturnType, MatchedDecl->Parameters, OwnerModulePath, std::string{});
		Node->OwnedLocationFileLabel = std::string(Location.FileLabel);
		Node->Location = Location;
		Node->Location.FileLabel = Node->OwnedLocationFileLabel;
		bool bAllowShift = false;
		Node->RelativeLocationDigest = ComputeRelativeLocationDigest(*MatchedDecl->Body, Location, bAllowShift);
		Node->bAllowLocationShift = bAllowShift;
		Node->ConstexprWorkConsumed = ConstexprWorkConsumed;
		Node->bConstexpr = bConstexpr;
		Node->bAllowImplicitZeroReturn = bAllowImplicitZeroReturn;
		Node->bEmitCoroutineBytecode = bEmitCoroutineBytecode;
		Node->OwnedFunctionLocationFileLabel = std::string(Fn.Location.FileLabel);
		Node->Function = Fn;
		Node->Function.Location.FileLabel = Node->OwnedFunctionLocationFileLabel;
		Node->Functions = std::move(ExternalFuncs);
		std::sort(SharedDeps.begin(), SharedDeps.end(),
		    [](const FSharedInstanceDependencyEdge& A, const FSharedInstanceDependencyEdge& B)
		    {
			    return A.OldFunctionIndex < B.OldFunctionIndex;
		    });
		Node->SharedInstanceDependencies = std::move(SharedDeps);

		std::set<std::uint16_t> WStrings;
		for (std::size_t CIdx = ConstantsBefore; CIdx < Module->Constants.size(); ++CIdx)
		{
			Constants.insert(static_cast<std::uint16_t>(CIdx));
		}
		for (const auto Idx : Constants)
		{
			if (Idx >= Module->Constants.size()) { RejectImpure(); return; }
			FRelocatableFunctionRecord::FConstantEntry Entry;
			Entry.OldIndex = Idx;
			Entry.Constant = Module->Constants[Idx];
			if (Entry.Constant.Kind == EConstantKind::Str)
			{
				if (Entry.Constant.StringIndex >= Module->StringPool.size()) { RejectImpure(); return; }
				Entry.StrValue = Module->StringPool[Entry.Constant.StringIndex];
				Strings.insert(Entry.Constant.StringIndex);
			}
			else if (Entry.Constant.Kind == EConstantKind::WStr)
			{
				if (Entry.Constant.StringIndex >= Module->WStringPool.size()) { RejectImpure(); return; }
				Entry.WStrValue = Module->WStringPool[Entry.Constant.StringIndex];
				WStrings.insert(Entry.Constant.StringIndex);
			}
			Node->Constants.push_back(std::move(Entry));
		}
		for (const auto Idx : Strings)
		{
			if (Idx >= Module->StringPool.size()) { RejectImpure(); return; }
			Node->Strings.emplace_back(Idx, Module->StringPool[Idx]);
		}
		for (const auto Idx : WStrings)
		{
			if (Idx >= Module->WStringPool.size()) { RejectImpure(); return; }
			Node->WStrings.emplace_back(Idx, Module->WStringPool[Idx]);
		}
		for (const auto Idx : Types)
		{
			if (Idx >= Module->Types.size()) { RejectImpure(); return; }
			Node->Types.push_back({Idx, Module->Types[Idx].Name, ComputeTypeLayoutFingerprint(Idx)});
		}
		for (const auto Idx : Globals)
		{
			const bool bConst = Idx < Module->GlobalMetadata.size() ? Module->GlobalMetadata[Idx].bConst : false;
			Node->Globals.push_back({Idx, Module->GlobalNames[Idx],
			    Idx < Module->GlobalTypeNames.size() ? Module->GlobalTypeNames[Idx] : std::string{},
			    bConst, false});
		}
		for (const auto Idx : Natives)
		{
			if (Idx >= Module->NativeReferences.size()) { RejectImpure(); return; }
			Node->Natives.push_back({Idx, Module->NativeReferences[Idx]});
		}
		for (const auto Idx : DebugFiles)
		{
			if (Idx >= Module->DebugFiles.size()) { RejectImpure(); return; }
			Node->DebugFiles.emplace_back(Idx, Module->DebugFiles[Idx]);
		}

		// Compute canonical NodeProofDigest & CanonicalKey covering definition, concrete args,
		// visibility, layout, host, and compile semantics.
		std::uint64_t Proof = FnvOffsetBasis;
		HashStr(Proof, SharedPureInstanceDomain);
		HashStr(Proof, Node->OwnerModulePath);
		HashStr(Proof, Node->LinkageName);
		HashStr(Proof, Node->BaseTemplateLinkageName);
		HashU64(Proof, Node->TemplateParamNames.size());
		for (const auto& TP : Node->TemplateParamNames) HashStr(Proof, TP);
		HashStr(Proof, Node->RawReturnType);
		HashU64(Proof, Node->RawParamTypes.size());
		for (const auto& RP : Node->RawParamTypes) HashStr(Proof, RP);
		HashStr(Proof, Node->RequiresConditionSource);
		HashU64(Proof, Node->ActiveTypeBindings.size());
		for (const auto& [K, V] : Node->ActiveTypeBindings) { HashStr(Proof, K); HashStr(Proof, V); }
		HashU64(Proof, Node->ModuleVisibilityDigest);
		HashU64(Proof, Node->HostFingerprint);
		HashU64(Proof, Node->ParameterScopeDigest);
		HashU64(Proof, Node->BodySemanticHash);
		HashU64(Proof, Node->SymbolProofDigest);
		HashU64(Proof, (Node->bConstexpr ? 1u : 0u) | (Node->bAllowImplicitZeroReturn ? 2u : 0u) |
		    (Node->bEmitCoroutineBytecode ? 4u : 0u) | (Fn.bReturnsVoid ? 8u : 0u) | (Fn.bReturnsRef ? 16u : 0u));
		for (const auto& T : Node->Types) { HashStr(Proof, T.TypeName); HashU64(Proof, T.LayoutFingerprint); }
		for (const auto& Dep : Node->SharedInstanceDependencies)
		{
			HashStr(Proof, Dep.CanonicalKey);
			HashU64(Proof, Dep.NodeProofDigest);
		}
		Node->NodeProofDigest = Proof == 0u ? 1u : Proof;
		Node->CanonicalKey = std::string(SharedPureInstanceDomain) + "|" + Node->OwnerModulePath + "|" +
		    Node->LinkageName + "|" + HexU64(Node->NodeProofDigest);
		Node->Weight = EstimateSharedPureInstanceNodeWeight(*Node);

		Scope->ModuleOwnedPureInstances[Name] = Node;
		Scope->ActiveTransaction.CapturedPureNodes.push_back(Node);
		Scope->PendingSharedPureNodes.push_back(Node);
		++Scope->Stats.CapturedSharedPureInstances;
	}

	void VeroScriptCompiler::CaptureRelocatableFunctionRecord(
	    const std::uint16_t FunctionIndex,
	    const std::string& OwnerModulePath,
	    const std::string& OwnerTypeName,
	    const std::uint16_t OwnerTypeIndex,
	    const FSourceLocation& Location,
	    const std::uint64_t BodySemanticHash,
	    const std::uint64_t HostFingerprint,
	    const std::uint64_t ParameterScopeDigest,
	    const std::uint64_t ProgramSurfaceDigest,
	    const std::uint64_t SymbolProofDigest,
	    const bool bIsMethod,
	    const bool bIsVirtual,
	    const bool bIsConstMethod,
	    const bool bConstexpr,
	    const bool bAllowImplicitZeroReturn,
	    const std::size_t FunctionsBefore,
	    const std::size_t GlobalsBefore,
	    const std::size_t ConstantsBefore,
	    const std::size_t TypesBefore,
	    const std::size_t MethodBindingsBefore,
	    const bool bCoroutineBefore,
	    const std::size_t PendingGenericStaticInitsBefore,
	    const std::uint64_t ConstexprWorkConsumed,
	    const std::uint64_t EmitDurationUs)
	{
		auto* Scope = FCompileEmissionScope::Current;
		if (!Scope || !Scope->Cache || !Module || FunctionIndex >= Module->Functions.size())
		{
			return;
		}
		const auto& Fn = Module->Functions[FunctionIndex];

		// Phase 1 & 2 side-effect audit: classify every non-allowed mutation with a unique primary category.
		std::unordered_set<std::uint16_t> NestedClosureIndices;
		std::unordered_set<std::uint16_t> PureSharedFunctionIndices;
		std::unordered_set<std::uint16_t> LocalStaticSlots;

		bool bHasSideEffectRejection = false;
		bool bSawGenericStaticField = (PendingGenericStaticInitsBefore != PendingGenericStaticFieldInits.size());
		bool bSawImplicitSpecialMember = false;
		bool bSawGenericInstantiation = false;
		bool bSawClosureReject = false;
		std::string KeyGenericStaticField;
		std::string KeyImplicitSpecialMember;
		std::string KeyGenericInstantiation;
		std::string KeyClosure;
		std::string KeyUnclassified;
		std::vector<std::string> TriggeredKeys;
		const auto AddTriggeredKey = [&](const std::string& K)
		{
			if (!K.empty() && std::find(TriggeredKeys.begin(), TriggeredKeys.end(), K) == TriggeredKeys.end())
			{
				TriggeredKeys.push_back(K);
			}
		};

		// Map registration categories recorded at real registration points by slot.
		std::unordered_map<std::uint16_t, ECaptureSideEffectCategory> RegFnCategoryBySlot;
		std::unordered_map<std::uint16_t, ECaptureSideEffectCategory> RegGlobalCategoryBySlot;
		for (const auto& Reg : Scope->ActiveTransaction.Registrations)
		{
			if (Reg.Kind == FCompileEmissionScope::FSideEffectRegistration::EKind::Function)
			{
				RegFnCategoryBySlot[Reg.SlotIndex] = Reg.Category;
			}
			else if (Reg.Kind == FCompileEmissionScope::FSideEffectRegistration::EKind::Global)
			{
				RegGlobalCategoryBySlot[Reg.SlotIndex] = Reg.Category;
			}
		}

		// 1. Audit new types, method bindings, coroutine flag, and pending generic static inits.
		if (TypesBefore != Module->Types.size())
		{
			bHasSideEffectRejection = true;
			for (std::size_t I = TypesBefore; I < Module->Types.size(); ++I)
			{
				const std::string& TName = Module->Types[I].Name;
				AddTriggeredKey("type:" + TName);
				if (TName.find('#') != std::string::npos || TName.find('<') != std::string::npos)
				{
					bSawGenericInstantiation = true;
					if (KeyGenericInstantiation.empty()) KeyGenericInstantiation = "type:" + TName;
				}
				else if (KeyUnclassified.empty())
				{
					KeyUnclassified = "type:" + TName;
				}
			}
		}
		if (PendingGenericStaticInitsBefore != PendingGenericStaticFieldInits.size())
		{
			bHasSideEffectRejection = true;
			bSawGenericStaticField = true;
			for (std::size_t I = PendingGenericStaticInitsBefore; I < PendingGenericStaticFieldInits.size(); ++I)
			{
				const std::string Key = "static_init:" + PendingGenericStaticFieldInits[I];
				AddTriggeredKey(Key);
				if (KeyGenericStaticField.empty()) KeyGenericStaticField = Key;
			}
		}
		if (MethodBindingsBefore != MethodBindingCodegenInfo.size())
		{
			bHasSideEffectRejection = true;
			const std::string Key = "method_binding:" + Fn.Name;
			AddTriggeredKey(Key);
			if (KeyUnclassified.empty()) KeyUnclassified = Key;
		}
		if (bCoroutineBefore != bEmittedCoroutineBytecode)
		{
			bHasSideEffectRejection = true;
			const std::string Key = "coroutine:" + Fn.Name;
			AddTriggeredKey(Key);
			if (KeyUnclassified.empty()) KeyUnclassified = Key;
		}

		// 2. Audit newly appended globals.
		for (std::size_t I = GlobalsBefore; I < Module->GlobalNames.size(); ++I)
		{
			const bool bIsLocalStatic = I < Module->GlobalMetadata.size() && Module->GlobalMetadata[I].bLocalStatic;
			if (bIsLocalStatic)
			{
				LocalStaticSlots.insert(static_cast<std::uint16_t>(I));
				continue;
			}
			bHasSideEffectRejection = true;
			const std::string& GName = Module->GlobalNames[I];
			const std::string Key = "global:" + GName;
			AddTriggeredKey(Key);
			const bool bIsStaticMember = (I < Module->GlobalMetadata.size() && Module->GlobalMetadata[I].bStaticMember) ||
			    (RegGlobalCategoryBySlot.count(static_cast<std::uint16_t>(I)) != 0 &&
			        RegGlobalCategoryBySlot[static_cast<std::uint16_t>(I)] == ECaptureSideEffectCategory::GenericStaticField);
			if (bIsStaticMember)
			{
				bSawGenericStaticField = true;
				if (KeyGenericStaticField.empty()) KeyGenericStaticField = Key;
			}
			else if (KeyUnclassified.empty())
			{
				KeyUnclassified = Key;
			}
		}

		// 3. Audit newly appended functions.
		for (std::size_t I = FunctionsBefore; I < Module->Functions.size(); ++I)
		{
			if (I == FunctionIndex) continue;
			const auto& NewFn = Module->Functions[I];
			const auto SlotIdx = static_cast<std::uint16_t>(I);
			if (NewFn.Name.rfind("$L", 0) == 0)
			{
				NestedClosureIndices.insert(SlotIdx);
				continue;
			}
			// REPLAY-01 Phase 2: standalone pure generic function instances are module-owned nodes,
			// not side-effect rejections (when Phase 2 prototype is enabled and no other side effect occurred).
			if (Scope->bEnableSharedPureInstancePrototype &&
			    Scope->ModuleOwnedPureInstances.find(NewFn.Name) != Scope->ModuleOwnedPureInstances.end())
			{
				PureSharedFunctionIndices.insert(SlotIdx);
				continue;
			}
			bHasSideEffectRejection = true;
			const std::string Key = "fn:" + NewFn.Name;
			AddTriggeredKey(Key);

			ECaptureSideEffectCategory Cat = ECaptureSideEffectCategory::Unclassified;
			if (const auto It = RegFnCategoryBySlot.find(SlotIdx); It != RegFnCategoryBySlot.end())
			{
				Cat = It->second;
			}
			// Refine with finalized FBytecodeFunction metadata (e.g., SpecialMemberKind set after EnsureFunctionStub).
			if (NewFn.bDefaulted || NewFn.SpecialMemberKind != ESpecialMemberKind::None ||
			    NewFn.Name.find("@copy_assign") != std::string::npos ||
			    NewFn.Name.find("@ctor") != std::string::npos ||
			    NewFn.Name.find("@dtor") != std::string::npos)
			{
				Cat = ECaptureSideEffectCategory::ImplicitSpecialMember;
			}
			else if (Cat == ECaptureSideEffectCategory::Unclassified &&
			    (NewFn.Name.find('#') != std::string::npos || NewFn.Name.find('<') != std::string::npos))
			{
				Cat = ECaptureSideEffectCategory::GenericInstantiation;
			}

			switch (Cat)
			{
			case ECaptureSideEffectCategory::GenericStaticField:
				bSawGenericStaticField = true;
				if (KeyGenericStaticField.empty()) KeyGenericStaticField = Key;
				break;
			case ECaptureSideEffectCategory::ImplicitSpecialMember:
				bSawImplicitSpecialMember = true;
				if (KeyImplicitSpecialMember.empty()) KeyImplicitSpecialMember = Key;
				break;
			case ECaptureSideEffectCategory::GenericInstantiation:
				bSawGenericInstantiation = true;
				if (KeyGenericInstantiation.empty()) KeyGenericInstantiation = Key;
				break;
			case ECaptureSideEffectCategory::Closure:
				bSawClosureReject = true;
				if (KeyClosure.empty()) KeyClosure = Key;
				break;
			case ECaptureSideEffectCategory::Unclassified:
			default:
				if (KeyUnclassified.empty()) KeyUnclassified = Key;
				break;
			}
		}

		// If a rejection occurred solely while closures were created (e.g., closure triggered method binding/coroutine),
		// classify as Closure only if no stronger category matched.
		if (bHasSideEffectRejection && !NestedClosureIndices.empty() &&
		    !bSawGenericStaticField && !bSawImplicitSpecialMember && !bSawGenericInstantiation && !bSawClosureReject)
		{
			bSawClosureReject = true;
			const std::uint16_t FirstClosureIdx = *NestedClosureIndices.begin();
			if (FirstClosureIdx < Module->Functions.size())
			{
				KeyClosure = "closure:" + Module->Functions[FirstClosureIdx].Name;
				AddTriggeredKey(KeyClosure);
			}
		}

		if (bHasSideEffectRejection)
		{
			// Assign EXACTLY ONE primary category per capture rejection event.
			ECaptureSideEffectCategory PrimaryCat = ECaptureSideEffectCategory::Unclassified;
			std::string PrimaryKey = KeyUnclassified;
			if (bSawGenericStaticField)
			{
				PrimaryCat = ECaptureSideEffectCategory::GenericStaticField;
				PrimaryKey = KeyGenericStaticField;
				++Scope->Stats.CaptureRejectGenericStaticField;
			}
			else if (bSawImplicitSpecialMember)
			{
				PrimaryCat = ECaptureSideEffectCategory::ImplicitSpecialMember;
				PrimaryKey = KeyImplicitSpecialMember;
				++Scope->Stats.CaptureRejectImplicitSpecialMember;
			}
			else if (bSawGenericInstantiation)
			{
				PrimaryCat = ECaptureSideEffectCategory::GenericInstantiation;
				PrimaryKey = KeyGenericInstantiation;
				++Scope->Stats.CaptureRejectGenericInstantiation;
			}
			else if (bSawClosureReject)
			{
				PrimaryCat = ECaptureSideEffectCategory::Closure;
				PrimaryKey = KeyClosure;
				++Scope->Stats.CaptureRejectClosure;
			}
			else
			{
				PrimaryCat = ECaptureSideEffectCategory::Unclassified;
				if (PrimaryKey.empty()) PrimaryKey = "unclassified:" + Fn.Name;
				++Scope->Stats.CaptureRejectUnclassified;
			}

			++Scope->Stats.FallbackSideEffect;
			++Scope->Stats.CaptureRejectSideEffect;

			const std::size_t ReclaimableBytes = Fn.Code.size() +
			    Fn.DebugLines.size() * sizeof(FDebugLine) +
			    Fn.LocalDebugInfos.size() * sizeof(FBytecodeFunction::FLocalDebugInfo);
			Scope->Stats.CaptureRejectReclaimableBytes += ReclaimableBytes;
			Scope->Stats.CaptureRejectReclaimableDurationUs += EmitDurationUs;

			FCaptureSideEffectRejectionEvent Event;
			Event.TransactionId = Scope->ActiveTransaction.TransactionId;
			Event.SourceFunctionName = Fn.Name;
			Event.PrimaryCategory = PrimaryCat;
			Event.CanonicalInstanceKey = PrimaryKey;
			Event.TriggeredKeys = std::move(TriggeredKeys);
			Event.ReclaimableBytes = ReclaimableBytes;
			Event.ReclaimableDurationUs = EmitDurationUs;
			Scope->CaptureRejectionEvents.push_back(std::move(Event));

			auto& Summary = Scope->CaptureRejectionSummaries[PrimaryKey];
			if (Summary.CanonicalInstanceKey.empty())
			{
				Summary.CanonicalInstanceKey = PrimaryKey;
				Summary.PrimaryCategory = PrimaryCat;
			}
			if (std::find(Summary.Callers.begin(), Summary.Callers.end(), Fn.Name) == Summary.Callers.end())
			{
				Summary.Callers.push_back(Fn.Name);
			}
			++Summary.RejectionEvents;
			Summary.ReclaimableBytes += ReclaimableBytes;
			Summary.ReclaimableDurationUs += EmitDurationUs;
			Scope->Stats.CaptureRejectUniqueItems = Scope->CaptureRejectionSummaries.size();

			// Guarantee zero half-records on rejection.
			Scope->PendingExternalDependencies.clear();
			return;
		}

		auto Record = std::make_shared<FRelocatableFunctionRecord>();
		Record->ProofFormatVersion = EmissionProofFormatVersion;
		Record->ProgramSurfaceDigest = ProgramSurfaceDigest;
		Record->ParameterScopeDigest = ParameterScopeDigest;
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
			if (const auto PreIt = PrecomputedFunctionProofs.find(CurrentFunctionSourceBody);
			    PreIt != PrecomputedFunctionProofs.end())
			{
				Record->RelativeLocationDigest = PreIt->second.RelativeLocationDigest;
				bAllowShift = PreIt->second.bAllowLocationShift;
			}
			else
			{
				Record->RelativeLocationDigest = ComputeRelativeLocationDigest(*CurrentFunctionSourceBody, Location, bAllowShift);
			}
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

		Record->NestedClosures.reserve(NestedClosureIndices.size());
		for (std::size_t I = FunctionsBefore; I < Module->Functions.size(); ++I)
		{
			if (I == FunctionIndex) continue;
			const auto Idx = static_cast<std::uint16_t>(I);
			if (NestedClosureIndices.count(Idx) == 0) continue;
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
			if (Scope->bEnableSharedPureInstancePrototype && NestedClosureIndices.count(Idx) == 0)
			{
				if (const auto SharedIt = Scope->ModuleOwnedPureInstances.find(RefFn.Name);
				    SharedIt != Scope->ModuleOwnedPureInstances.end() && SharedIt->second)
				{
					Record->SharedInstanceDependencies.push_back({
					    SharedIt->second->CanonicalKey,
					    SharedIt->second->LinkageName,
					    Idx,
					    SharedIt->second->NodeProofDigest});
					Record->bUsesMemoryOnlySharedInstances = true;
					continue;
				}
			}
			Record->Functions.push_back({Idx, RefFn.Name, RefFn.ClosureTypeName, RefFn.ParamFlags,
			    RefFn.bIsMethod, RefFn.bIsVirtual, RefFn.bIsConstMethod, NestedClosureIndices.count(Idx) != 0});
		}
		std::sort(Record->SharedInstanceDependencies.begin(), Record->SharedInstanceDependencies.end(),
		    [](const FSharedInstanceDependencyEdge& A, const FSharedInstanceDependencyEdge& B)
		    {
			    return A.OldFunctionIndex < B.OldFunctionIndex;
		    });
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

		Record->Weight = EstimateRelocatableFunctionRecordWeight(*Record);
		Scope->PendingRecords.push_back(std::move(Record));
	}
}
