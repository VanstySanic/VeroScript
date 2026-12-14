// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptAst.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptConstantEvaluation.h"
#include "VeroScriptTemplate.h"

#include <algorithm>
#include <charconv>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VeroScript::CompilerDetail
{
	inline constexpr std::string_view PackBindingPrefix = "@pack:";
	inline constexpr std::string_view ParamPackBindingPrefix = "@parampack:";
	inline constexpr std::string_view ParamPackElementPrefix = "@parampack_elem:";
	inline constexpr std::string_view ValueBindingPrefix = "@value:";

	inline bool IsPackBinding(const std::string_view Value) noexcept
	{
		return Value.size() >= PackBindingPrefix.size() &&
		       Value.compare(0, PackBindingPrefix.size(), PackBindingPrefix) == 0;
	}

	inline std::string EncodePackBinding(const std::vector<std::string>& Elements)
	{
		std::string Out(PackBindingPrefix);
		Out += std::to_string(Elements.size());
		Out.push_back(':');
		for (std::size_t Index = 0; Index < Elements.size(); ++Index)
		{
			if (Index > 0)
			{
				Out.push_back(';');
			}
			Out += std::to_string(Elements[Index].size());
			Out.push_back(':');
			Out += Elements[Index];
		}
		return Out;
	}

	inline bool DecodePackBinding(std::string_view Input, std::vector<std::string>& OutElements)
	{
		OutElements.clear();
		if (!IsPackBinding(Input))
		{
			return false;
		}
		Input.remove_prefix(PackBindingPrefix.size());
		const std::size_t CountSep = Input.find(':');
		if (CountSep == std::string_view::npos || CountSep == 0)
		{
			return false;
		}
		std::size_t Count = 0;
		const auto CountRes = std::from_chars(Input.data(), Input.data() + CountSep, Count);
		if (CountRes.ec != std::errc{} || CountRes.ptr != Input.data() + CountSep)
		{
			return false;
		}
		Input.remove_prefix(CountSep + 1);
		OutElements.reserve(Count);
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			if (Index > 0)
			{
				if (Input.empty() || Input.front() != ';')
				{
					OutElements.clear();
					return false;
				}
				Input.remove_prefix(1);
			}
			const std::size_t LenSep = Input.find(':');
			if (LenSep == std::string_view::npos || LenSep == 0)
			{
				OutElements.clear();
				return false;
			}
			std::size_t Len = 0;
			const auto LenRes = std::from_chars(Input.data(), Input.data() + LenSep, Len);
			if (LenRes.ec != std::errc{} || LenRes.ptr != Input.data() + LenSep)
			{
				OutElements.clear();
				return false;
			}
			Input.remove_prefix(LenSep + 1);
			if (Len > Input.size())
			{
				OutElements.clear();
				return false;
			}
			OutElements.emplace_back(Input.data(), Len);
			Input.remove_prefix(Len);
		}
		if (!Input.empty())
		{
			OutElements.clear();
			return false;
		}
		return true;
	}

	inline std::string MakeParamPackKey(const std::string_view ParamName)
	{
		std::string Key(ParamPackBindingPrefix);
		Key.append(ParamName.data(), ParamName.size());
		return Key;
	}

	inline std::string MakeParamPackElementKey(const std::string_view ParamName)
	{
		std::string Key(ParamPackElementPrefix);
		Key.append(ParamName.data(), ParamName.size());
		return Key;
	}

	inline std::string MakePackParamElementName(const std::string_view PackParamName, const std::size_t Index)
	{
		std::string Name(PackParamName);
		Name += "$pack$";
		Name += std::to_string(Index);
		return Name;
	}

	inline bool TryLookupPackBinding(
		const std::string_view Name,
		const std::unordered_map<std::string, std::string>& Bindings,
		std::vector<std::string>& OutElements,
		bool* OutIsParamPack = nullptr)
	{
		const std::string ParamKey = MakeParamPackKey(Name);
		if (const auto ParamIt = Bindings.find(ParamKey); ParamIt != Bindings.end())
		{
			if (DecodePackBinding(ParamIt->second, OutElements))
			{
				if (OutIsParamPack)
				{
					*OutIsParamPack = true;
				}
				return true;
			}
		}
		if (const auto DirectIt = Bindings.find(std::string(Name)); DirectIt != Bindings.end())
		{
			if (DecodePackBinding(DirectIt->second, OutElements))
			{
				if (OutIsParamPack)
				{
					*OutIsParamPack = false;
				}
				return true;
			}
		}
		return false;
	}

	inline bool TryGetPackSizeFromBindings(
		const std::string_view PackName,
		const std::unordered_map<std::string, std::string>& Bindings,
		std::size_t& OutSize)
	{
		std::vector<std::string> Elements;
		if (TryLookupPackBinding(PackName, Bindings, Elements))
		{
			OutSize = Elements.size();
			return true;
		}
		return false;
	}

	inline bool HasAnyPackInBindings(const std::unordered_map<std::string, std::string>& Bindings) noexcept
	{
		for (const auto& Entry : Bindings)
		{
			if (IsPackBinding(Entry.second))
			{
				return true;
			}
		}
		return false;
	}

	inline bool HasParameterPackInParams(const std::vector<FFunctionParam>& Parameters) noexcept
	{
		for (const auto& Param : Parameters)
		{
			if (Param.bIsParameterPack)
			{
				return true;
			}
		}
		return false;
	}

	inline std::size_t FixedParamCountIncludingPack(const std::vector<FFunctionParam>& Parameters) noexcept
	{
		if (!Parameters.empty() && (Parameters.back().bIsVariadic || Parameters.back().bIsParameterPack))
		{
			return Parameters.size() - 1;
		}
		return Parameters.size();
	}

	inline bool IsPackIdentStart(const unsigned char Ch) noexcept
	{
		return (Ch >= 'a' && Ch <= 'z') || (Ch >= 'A' && Ch <= 'Z') || Ch == '_';
	}

	inline bool IsPackIdentChar(const unsigned char Ch) noexcept
	{
		return IsPackIdentStart(Ch) || (Ch >= '0' && Ch <= '9');
	}

	inline bool TypeTextEndsWithEllipsis(std::string_view Text) noexcept
	{
		while (!Text.empty() && (Text.back() == ' ' || Text.back() == '\t' || Text.back() == '\r' || Text.back() == '\n'))
		{
			Text.remove_suffix(1);
		}
		return Text.size() >= 3 && Text.compare(Text.size() - 3, 3, "...") == 0;
	}

	inline std::string StripTrailingEllipsis(std::string_view Text)
	{
		while (!Text.empty() && (Text.back() == ' ' || Text.back() == '\t' || Text.back() == '\r' || Text.back() == '\n'))
		{
			Text.remove_suffix(1);
		}
		if (Text.size() >= 3 && Text.compare(Text.size() - 3, 3, "...") == 0)
		{
			Text.remove_suffix(3);
		}
		while (!Text.empty() && (Text.back() == ' ' || Text.back() == '\t' || Text.back() == '\r' || Text.back() == '\n'))
		{
			Text.remove_suffix(1);
		}
		while (!Text.empty() && (Text.front() == ' ' || Text.front() == '\t' || Text.front() == '\r' || Text.front() == '\n'))
		{
			Text.remove_prefix(1);
		}
		return std::string(Text);
	}

	inline void CollectPackNamesInTypeString(
		const std::string_view TypeText,
		const std::unordered_map<std::string, std::string>& Bindings,
		std::vector<std::string>& OutPackNames)
	{
		if (TypeText.empty() || Bindings.empty())
		{
			return;
		}
		for (std::size_t Pos = 0; Pos < TypeText.size();)
		{
			if (IsPackIdentStart(static_cast<unsigned char>(TypeText[Pos])))
			{
				const std::size_t Start = Pos;
				++Pos;
				while (Pos < TypeText.size() && IsPackIdentChar(static_cast<unsigned char>(TypeText[Pos])))
				{
					++Pos;
				}
				const std::string Token(TypeText.substr(Start, Pos - Start));
				const auto It = Bindings.find(Token);
				if (It != Bindings.end() && IsPackBinding(It->second))
				{
					if (std::find(OutPackNames.begin(), OutPackNames.end(), Token) == OutPackNames.end())
					{
						OutPackNames.push_back(Token);
					}
				}
			}
			else
			{
				++Pos;
			}
		}
	}

	inline bool ValidateEqualPackLengths(
		const std::vector<std::string>& PackNames,
		const std::unordered_map<std::string, std::string>& Bindings,
		std::vector<std::vector<std::string>>& OutDecodedPacks,
		std::vector<bool>& OutIsParamPack,
		std::size_t& OutLength,
		std::string& OutError)
	{
		OutDecodedPacks.clear();
		OutIsParamPack.clear();
		OutLength = 0;
		if (PackNames.empty())
		{
			OutError = "pack expansion pattern does not contain any unexpanded parameter pack";
			return false;
		}
		OutDecodedPacks.reserve(PackNames.size());
		OutIsParamPack.reserve(PackNames.size());
		for (std::size_t Index = 0; Index < PackNames.size(); ++Index)
		{
			std::vector<std::string> Elements;
			bool bIsParamPack = false;
			if (!TryLookupPackBinding(PackNames[Index], Bindings, Elements, &bIsParamPack))
			{
				OutError = "unknown parameter pack: " + PackNames[Index];
				return false;
			}
			if (Index == 0)
			{
				OutLength = Elements.size();
			}
			else if (Elements.size() != OutLength)
			{
				OutError = "pack expansion contains parameter packs of different lengths: '" +
				           PackNames[0] + "' has length " + std::to_string(OutLength) +
				           ", '" + PackNames[Index] + "' has length " + std::to_string(Elements.size());
				return false;
			}
			OutDecodedPacks.push_back(std::move(Elements));
			OutIsParamPack.push_back(bIsParamPack);
		}
		return true;
	}

	inline std::unordered_map<std::string, std::string> BuildElementBindings(
		const std::unordered_map<std::string, std::string>& BaseBindings,
		const std::vector<std::string>& PackNames,
		const std::vector<std::vector<std::string>>& DecodedPacks,
		const std::vector<bool>& IsParamPack,
		const std::size_t ElementIndex)
	{
		auto Result = BaseBindings;
		for (std::size_t PackIdx = 0; PackIdx < PackNames.size(); ++PackIdx)
		{
			if (IsParamPack[PackIdx])
			{
				Result.erase(MakeParamPackKey(PackNames[PackIdx]));
				Result[MakeParamPackElementKey(PackNames[PackIdx])] = DecodedPacks[PackIdx][ElementIndex];
			}
			else
			{
				Result[PackNames[PackIdx]] = DecodedPacks[PackIdx][ElementIndex];
			}
		}
		return Result;
	}

	template <typename TSubstituteFn>
	inline bool ExpandTypePackPattern(
		const std::string_view PatternText,
		const std::unordered_map<std::string, std::string>& Bindings,
		const TSubstituteFn& SubstituteFn,
		std::vector<std::string>& OutExpanded,
		std::string& OutError)
	{
		const std::string Pattern = StripTrailingEllipsis(PatternText);
		std::vector<std::string> PackNames;
		CollectPackNamesInTypeString(Pattern, Bindings, PackNames);
		std::vector<std::vector<std::string>> DecodedPacks;
		std::vector<bool> IsParamPack;
		std::size_t Length = 0;
		if (!ValidateEqualPackLengths(PackNames, Bindings, DecodedPacks, IsParamPack, Length, OutError))
		{
			return false;
		}
		for (std::size_t ElemIndex = 0; ElemIndex < Length; ++ElemIndex)
		{
			const auto ElemBindings = BuildElementBindings(Bindings, PackNames, DecodedPacks, IsParamPack, ElemIndex);
			OutExpanded.push_back(SubstituteFn(Pattern, ElemBindings));
		}
		return true;
	}

	template <typename TSubstituteFn>
	inline bool ExpandTypeArgumentList(
		const std::vector<std::string>& TypeArgs,
		const std::unordered_map<std::string, std::string>& Bindings,
		const TSubstituteFn& SubstituteFn,
		std::vector<std::string>& OutExpanded,
		std::string& OutError)
	{
		OutExpanded.clear();
		for (const std::string& Arg : TypeArgs)
		{
			if (TypeTextEndsWithEllipsis(Arg))
			{
				if (!ExpandTypePackPattern(Arg, Bindings, SubstituteFn, OutExpanded, OutError))
				{
					return false;
				}
			}
			else
			{
				OutExpanded.push_back(SubstituteFn(Arg, Bindings));
			}
		}
		return true;
	}

	template <typename TSubstituteFn>
	inline bool ExpandFunctionParameterList(
		const std::vector<FFunctionParam>& Parameters,
		const std::unordered_map<std::string, std::string>& Bindings,
		const TSubstituteFn& SubstituteFn,
		std::vector<FFunctionParam>& OutParams,
		std::unordered_map<std::string, std::string>& InOutBindings,
		std::string& OutError)
	{
		OutParams.clear();
		for (const auto& Param : Parameters)
		{
			if (!Param.bIsParameterPack)
			{
				auto Copy = CloneFunctionParameter(Param);
				Copy.TypeName = SubstituteFn(Param.TypeName, Bindings);
				OutParams.push_back(std::move(Copy));
				continue;
			}
			std::vector<std::string> PackNames;
			CollectPackNamesInTypeString(Param.TypeName, Bindings, PackNames);
			std::vector<std::vector<std::string>> DecodedPacks;
			std::vector<bool> IsParamPack;
			std::size_t Length = 0;
			if (!ValidateEqualPackLengths(PackNames, Bindings, DecodedPacks, IsParamPack, Length, OutError))
			{
				return false;
			}
			std::vector<std::string> ExpandedParamNames;
			ExpandedParamNames.reserve(Length);
			for (std::size_t ElemIndex = 0; ElemIndex < Length; ++ElemIndex)
			{
				const auto ElemBindings = BuildElementBindings(Bindings, PackNames, DecodedPacks, IsParamPack, ElemIndex);
				auto Copy = CloneFunctionParameter(Param);
				Copy.bIsParameterPack = false;
				Copy.TypeName = SubstituteFn(Param.TypeName, ElemBindings);
				if (!Param.Name.empty())
				{
					Copy.Name = MakePackParamElementName(Param.Name, ElemIndex);
					ExpandedParamNames.push_back(Copy.Name);
				}
				OutParams.push_back(std::move(Copy));
			}
			if (!Param.Name.empty())
			{
				InOutBindings[MakeParamPackKey(Param.Name)] = EncodePackBinding(ExpandedParamNames);
			}
		}
		return true;
	}

	inline bool IsSupportedFoldOp(const EBinaryOp Op) noexcept
	{
		switch (Op)
		{
		case EBinaryOp::Add:
		case EBinaryOp::Subtract:
		case EBinaryOp::Multiply:
		case EBinaryOp::Divide:
		case EBinaryOp::Modulo:
		case EBinaryOp::BitAnd:
		case EBinaryOp::BitOr:
		case EBinaryOp::BitXor:
		case EBinaryOp::ShiftLeft:
		case EBinaryOp::ShiftRight:
		case EBinaryOp::Equal:
		case EBinaryOp::NotEqual:
		case EBinaryOp::Less:
		case EBinaryOp::LessEqual:
		case EBinaryOp::Greater:
		case EBinaryOp::GreaterEqual:
		case EBinaryOp::LogicalAnd:
		case EBinaryOp::LogicalOr:
			return true;
		default:
			return false;
		}
	}

	inline bool ContainsPackOrFoldExpr(const FExpr& Expr) noexcept
	{
		switch (Expr.Kind)
		{
		case EExprKind::PackExpansion:
		case EExprKind::SizeofPack:
		case EExprKind::Fold:
			return true;
		case EExprKind::Unary:
			return static_cast<const FUnaryExpr&>(Expr).Operand &&
			       ContainsPackOrFoldExpr(*static_cast<const FUnaryExpr&>(Expr).Operand);
		case EExprKind::Binary:
			{
				const auto& B = static_cast<const FBinaryExpr&>(Expr);
				return (B.Left && ContainsPackOrFoldExpr(*B.Left)) ||
				       (B.Right && ContainsPackOrFoldExpr(*B.Right));
			}
		case EExprKind::Assign:
			{
				const auto& A = static_cast<const FAssignExpr&>(Expr);
				return (A.Target && ContainsPackOrFoldExpr(*A.Target)) ||
				       (A.Value && ContainsPackOrFoldExpr(*A.Value));
			}
		case EExprKind::Conditional:
			{
				const auto& C = static_cast<const FConditionalExpr&>(Expr);
				return (C.Condition && ContainsPackOrFoldExpr(*C.Condition)) ||
				       (C.ThenExpr && ContainsPackOrFoldExpr(*C.ThenExpr)) ||
				       (C.ElseExpr && ContainsPackOrFoldExpr(*C.ElseExpr));
			}
		case EExprKind::Ref:
			return static_cast<const FRefExpr&>(Expr).Operand &&
			       ContainsPackOrFoldExpr(*static_cast<const FRefExpr&>(Expr).Operand);
		case EExprKind::MemberAccess:
			return static_cast<const FMemberAccessExpr&>(Expr).Object &&
			       ContainsPackOrFoldExpr(*static_cast<const FMemberAccessExpr&>(Expr).Object);
		case EExprKind::IndexAccess:
			{
				const auto& I = static_cast<const FIndexAccessExpr&>(Expr);
				return (I.Object && ContainsPackOrFoldExpr(*I.Object)) ||
				       (I.Index && ContainsPackOrFoldExpr(*I.Index));
			}
		case EExprKind::Call:
			{
				const auto& C = static_cast<const FCallExpr&>(Expr);
				if (C.CalleeExpr && ContainsPackOrFoldExpr(*C.CalleeExpr)) return true;
				for (const auto& Arg : C.Arguments)
				{
					if (Arg && ContainsPackOrFoldExpr(*Arg)) return true;
				}
				for (const auto& Entry : C.DesignatedEntries)
				{
					if (Entry.Value && ContainsPackOrFoldExpr(*Entry.Value)) return true;
				}
				return false;
			}
		case EExprKind::MethodCall:
			{
				const auto& M = static_cast<const FMethodCallExpr&>(Expr);
				if (M.Object && ContainsPackOrFoldExpr(*M.Object)) return true;
				for (const auto& Arg : M.Arguments)
				{
					if (Arg && ContainsPackOrFoldExpr(*Arg)) return true;
				}
				return false;
			}
		case EExprKind::ArrayInit:
			{
				const auto& A = static_cast<const FArrayInitExpr&>(Expr);
				for (const auto& Elem : A.Elements)
				{
					if (Elem && ContainsPackOrFoldExpr(*Elem)) return true;
				}
				return false;
			}
		case EExprKind::MapInit:
			{
				const auto& M = static_cast<const FMapInitExpr&>(Expr);
				for (const auto& Entry : M.Entries)
				{
					if ((Entry.Key && ContainsPackOrFoldExpr(*Entry.Key)) ||
					    (Entry.Value && ContainsPackOrFoldExpr(*Entry.Value)))
					{
						return true;
					}
				}
				return false;
			}
		default:
			return false;
		}
	}

	// Collects unexpanded parameter packs referenced directly by `Expr` (stopping
	// at inner PackExpansion / Fold nodes which consume their own packs first).
	inline void CollectUnexpandedPacksInExpr(
		const FExpr& Expr,
		const std::unordered_map<std::string, std::string>& Bindings,
		std::vector<std::string>& OutPackNames)
	{
		const auto AddIfPack = [&](const std::string& Name)
		{
			std::vector<std::string> Dummy;
			if (TryLookupPackBinding(Name, Bindings, Dummy))
			{
				if (std::find(OutPackNames.begin(), OutPackNames.end(), Name) == OutPackNames.end())
				{
					OutPackNames.push_back(Name);
				}
			}
		};

		switch (Expr.Kind)
		{
		case EExprKind::PackExpansion:
		case EExprKind::Fold:
		case EExprKind::SizeofPack:
			// Inner pack expansion / fold / sizeof... consumes its own pack(s).
			return;
		case EExprKind::Identifier:
			{
				const auto& Id = static_cast<const FIdentifierExpr&>(Expr);
				AddIfPack(Id.Name);
				for (const std::string& TypeArg : Id.TypeArgs)
				{
					if (!TypeTextEndsWithEllipsis(TypeArg))
					{
						CollectPackNamesInTypeString(TypeArg, Bindings, OutPackNames);
					}
				}
				return;
			}
		case EExprKind::Unary:
			if (const auto& U = static_cast<const FUnaryExpr&>(Expr); U.Operand)
			{
				CollectUnexpandedPacksInExpr(*U.Operand, Bindings, OutPackNames);
			}
			return;
		case EExprKind::Binary:
			{
				const auto& B = static_cast<const FBinaryExpr&>(Expr);
				if (B.Left) CollectUnexpandedPacksInExpr(*B.Left, Bindings, OutPackNames);
				if (B.Right) CollectUnexpandedPacksInExpr(*B.Right, Bindings, OutPackNames);
				return;
			}
		case EExprKind::Assign:
			{
				const auto& A = static_cast<const FAssignExpr&>(Expr);
				if (A.Target) CollectUnexpandedPacksInExpr(*A.Target, Bindings, OutPackNames);
				if (A.Value) CollectUnexpandedPacksInExpr(*A.Value, Bindings, OutPackNames);
				return;
			}
		case EExprKind::Conditional:
			{
				const auto& C = static_cast<const FConditionalExpr&>(Expr);
				if (C.Condition) CollectUnexpandedPacksInExpr(*C.Condition, Bindings, OutPackNames);
				if (C.ThenExpr) CollectUnexpandedPacksInExpr(*C.ThenExpr, Bindings, OutPackNames);
				if (C.ElseExpr) CollectUnexpandedPacksInExpr(*C.ElseExpr, Bindings, OutPackNames);
				return;
			}
		case EExprKind::Ref:
			if (const auto& R = static_cast<const FRefExpr&>(Expr); R.Operand)
			{
				CollectUnexpandedPacksInExpr(*R.Operand, Bindings, OutPackNames);
			}
			return;
		case EExprKind::MemberAccess:
			{
				const auto& M = static_cast<const FMemberAccessExpr&>(Expr);
				if (M.Object)
				{
					CollectUnexpandedPacksInExpr(*M.Object, Bindings, OutPackNames);
				}
				for (const std::string& TypeArg : M.TypeArgs)
				{
					if (!TypeTextEndsWithEllipsis(TypeArg))
					{
						CollectPackNamesInTypeString(TypeArg, Bindings, OutPackNames);
					}
				}
				return;
			}
		case EExprKind::IndexAccess:
			{
				const auto& I = static_cast<const FIndexAccessExpr&>(Expr);
				if (I.Object) CollectUnexpandedPacksInExpr(*I.Object, Bindings, OutPackNames);
				if (I.Index) CollectUnexpandedPacksInExpr(*I.Index, Bindings, OutPackNames);
				return;
			}
		case EExprKind::Call:
			{
				const auto& C = static_cast<const FCallExpr&>(Expr);
				if (C.CalleeExpr)
				{
					CollectUnexpandedPacksInExpr(*C.CalleeExpr, Bindings, OutPackNames);
				}
				else
				{
					CollectPackNamesInTypeString(C.Callee, Bindings, OutPackNames);
				}
				for (const std::string& TypeArg : C.TypeArgs)
				{
					if (!TypeTextEndsWithEllipsis(TypeArg))
					{
						CollectPackNamesInTypeString(TypeArg, Bindings, OutPackNames);
					}
				}
				for (const auto& Arg : C.Arguments)
				{
					if (Arg) CollectUnexpandedPacksInExpr(*Arg, Bindings, OutPackNames);
				}
				for (const auto& Entry : C.DesignatedEntries)
				{
					if (Entry.Value) CollectUnexpandedPacksInExpr(*Entry.Value, Bindings, OutPackNames);
				}
				return;
			}
		case EExprKind::MethodCall:
			{
				const auto& M = static_cast<const FMethodCallExpr&>(Expr);
				if (M.Object) CollectUnexpandedPacksInExpr(*M.Object, Bindings, OutPackNames);
				for (const std::string& TypeArg : M.TypeArgs)
				{
					if (!TypeTextEndsWithEllipsis(TypeArg))
					{
						CollectPackNamesInTypeString(TypeArg, Bindings, OutPackNames);
					}
				}
				for (const auto& Arg : M.Arguments)
				{
					if (Arg) CollectUnexpandedPacksInExpr(*Arg, Bindings, OutPackNames);
				}
				return;
			}
		case EExprKind::ArrayInit:
			{
				const auto& A = static_cast<const FArrayInitExpr&>(Expr);
				CollectPackNamesInTypeString(A.TypeName, Bindings, OutPackNames);
				for (const auto& Elem : A.Elements)
				{
					if (Elem) CollectUnexpandedPacksInExpr(*Elem, Bindings, OutPackNames);
				}
				for (const auto& Entry : A.DesignatedEntries)
				{
					if (Entry.Value) CollectUnexpandedPacksInExpr(*Entry.Value, Bindings, OutPackNames);
				}
				return;
			}
		case EExprKind::MapInit:
			{
				const auto& M = static_cast<const FMapInitExpr&>(Expr);
				CollectPackNamesInTypeString(M.TypeName, Bindings, OutPackNames);
				for (const auto& Entry : M.Entries)
				{
					if (Entry.Key) CollectUnexpandedPacksInExpr(*Entry.Key, Bindings, OutPackNames);
					if (Entry.Value) CollectUnexpandedPacksInExpr(*Entry.Value, Bindings, OutPackNames);
				}
				return;
			}
		case EExprKind::Requires:
			{
				const auto& R = static_cast<const FRequiresExpr&>(Expr);
				for (const auto& Param : R.Parameters)
				{
					CollectPackNamesInTypeString(Param.TypeName, Bindings, OutPackNames);
				}
				for (const auto& Item : R.Items)
				{
					if (Item.Expression) CollectUnexpandedPacksInExpr(*Item.Expression, Bindings, OutPackNames);
					CollectPackNamesInTypeString(Item.ExpectedResultType, Bindings, OutPackNames);
				}
				return;
			}
		default:
			return;
		}
	}

	struct FPackExpansionCallbacks
	{
		std::function<std::string(const std::string&, const std::unordered_map<std::string, std::string>&)> SubstituteType;
		std::function<std::optional<bool>(const FExpr&, const std::unordered_map<std::string, std::string>&)> TryEvalConstexprBool;
		std::function<void(const std::string&, const FSourceLocation&)> ReportError;
	};

	inline std::unique_ptr<FExpr> CloneExprPtr(const FExpr* Expr)
	{
		return Expr ? CloneExpression(*Expr) : nullptr;
	}

	inline std::unique_ptr<FStmt> CloneStmtViaBlock(const FStmt& Stmt)
	{
		FBlockStmt Temp;
		Temp.Statements.push_back(std::unique_ptr<FStmt>(const_cast<FStmt*>(&Stmt)));
		auto Cloned = CloneBlockStatement(Temp);
		// Release the borrowed pointer without deleting it!
		Temp.Statements[0].release();
		if (Cloned && !Cloned->Statements.empty())
		{
			return std::move(Cloned->Statements[0]);
		}
		return nullptr;
	}

	inline std::unique_ptr<FExpr> ExpandPackSyntaxInExpr(
		const FExpr& Expr,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk);

	inline std::unique_ptr<FStmt> ExpandPackSyntaxInStmt(
		const FStmt& Stmt,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk);

	inline std::unique_ptr<FBlockStmt> ExpandPackSyntaxInBlock(
		const FBlockStmt& Block,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk);

	inline bool ExpandPackExprList(
		const std::vector<std::unique_ptr<FExpr>>& Inputs,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		std::vector<std::unique_ptr<FExpr>>& OutExpanded)
	{
		OutExpanded.clear();
		bool bOk = true;
		for (const auto& Item : Inputs)
		{
			if (!Item)
			{
				continue;
			}
			if (Item->Kind == EExprKind::PackExpansion)
			{
				const auto& PackExp = static_cast<const FPackExpansionExpr&>(*Item);
				if (!PackExp.Pattern)
				{
					if (Callbacks.ReportError)
					{
						Callbacks.ReportError("empty pack expansion pattern", PackExp.Location);
					}
					return false;
				}
				std::vector<std::string> PackNames;
				CollectUnexpandedPacksInExpr(*PackExp.Pattern, Bindings, PackNames);
				std::vector<std::vector<std::string>> DecodedPacks;
				std::vector<bool> IsParamPack;
				std::size_t Length = 0;
				std::string Error;
				if (!ValidateEqualPackLengths(PackNames, Bindings, DecodedPacks, IsParamPack, Length, Error))
				{
					if (Callbacks.ReportError)
					{
						Callbacks.ReportError(Error, PackExp.EllipsisLocation.Line > 0 ? PackExp.EllipsisLocation : PackExp.Location);
					}
					return false;
				}
				for (std::size_t ElemIndex = 0; ElemIndex < Length; ++ElemIndex)
				{
					const auto ElemBindings = BuildElementBindings(Bindings, PackNames, DecodedPacks, IsParamPack, ElemIndex);
					auto Expanded = ExpandPackSyntaxInExpr(*PackExp.Pattern, ElemBindings, Callbacks, bOk);
					if (!bOk || !Expanded)
					{
						return false;
					}
					OutExpanded.push_back(std::move(Expanded));
				}
				continue;
			}
			auto Expanded = ExpandPackSyntaxInExpr(*Item, Bindings, Callbacks, bOk);
			if (!bOk || !Expanded)
			{
				return false;
			}
			OutExpanded.push_back(std::move(Expanded));
		}
		return true;
	}

	inline std::unique_ptr<FExpr> ExpandFoldExprToAst(
		const FFoldExpr& Fold,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk)
	{
		if (!IsSupportedFoldOp(Fold.Op))
		{
			if (Callbacks.ReportError)
			{
				Callbacks.ReportError("unsupported operator in fold expression",
					Fold.OperatorLocation.Line > 0 ? Fold.OperatorLocation : Fold.Location);
			}
			bOk = false;
			return nullptr;
		}
		if (!Fold.PackPattern)
		{
			if (Callbacks.ReportError)
			{
				Callbacks.ReportError("missing pattern in fold expression", Fold.Location);
			}
			bOk = false;
			return nullptr;
		}
		const bool bBinaryFold =
			Fold.FoldKind == EFoldKind::BinaryLeft || Fold.FoldKind == EFoldKind::BinaryRight;
		if (bBinaryFold)
		{
			if (!Fold.Init)
			{
				if (Callbacks.ReportError)
				{
					Callbacks.ReportError("missing initial expression in binary fold expression", Fold.Location);
				}
				bOk = false;
				return nullptr;
			}
			std::vector<std::string> InitPacks;
			CollectUnexpandedPacksInExpr(*Fold.Init, Bindings, InitPacks);
			if (!InitPacks.empty())
			{
				if (Callbacks.ReportError)
				{
					Callbacks.ReportError("fold expression initial operand cannot contain an unexpanded parameter pack: " + InitPacks.front(),
						Fold.Init->Location);
				}
				bOk = false;
				return nullptr;
			}
		}

		std::vector<std::string> PackNames;
		CollectUnexpandedPacksInExpr(*Fold.PackPattern, Bindings, PackNames);
		std::vector<std::vector<std::string>> DecodedPacks;
		std::vector<bool> IsParamPack;
		std::size_t Length = 0;
		std::string Error;
		if (!ValidateEqualPackLengths(PackNames, Bindings, DecodedPacks, IsParamPack, Length, Error))
		{
			if (Callbacks.ReportError)
			{
				Callbacks.ReportError(Error, Fold.EllipsisLocation.Line > 0 ? Fold.EllipsisLocation : Fold.Location);
			}
			bOk = false;
			return nullptr;
		}

		if (Length == 0)
		{
			if (bBinaryFold)
			{
				return ExpandPackSyntaxInExpr(*Fold.Init, Bindings, Callbacks, bOk);
			}
			if (Fold.Op == EBinaryOp::LogicalAnd)
			{
				auto Lit = std::make_unique<FBooleanLiteralExpr>(true);
				Lit->Location = Fold.Location;
				Lit->SourceRange = Fold.SourceRange;
				return Lit;
			}
			if (Fold.Op == EBinaryOp::LogicalOr)
			{
				auto Lit = std::make_unique<FBooleanLiteralExpr>(false);
				Lit->Location = Fold.Location;
				Lit->SourceRange = Fold.SourceRange;
				return Lit;
			}
			if (Callbacks.ReportError)
			{
				Callbacks.ReportError("empty unary fold expression is only valid for '&&' and '||'", Fold.Location);
			}
			bOk = false;
			return nullptr;
		}

		std::vector<std::unique_ptr<FExpr>> Elements;
		Elements.reserve(Length);
		for (std::size_t ElemIndex = 0; ElemIndex < Length; ++ElemIndex)
		{
			const auto ElemBindings = BuildElementBindings(Bindings, PackNames, DecodedPacks, IsParamPack, ElemIndex);
			auto Expanded = ExpandPackSyntaxInExpr(*Fold.PackPattern, ElemBindings, Callbacks, bOk);
			if (!bOk || !Expanded)
			{
				return nullptr;
			}
			Elements.push_back(std::move(Expanded));
		}

		const auto MakeBinary = [&](std::unique_ptr<FExpr> Left, std::unique_ptr<FExpr> Right) -> std::unique_ptr<FExpr>
		{
			auto Bin = std::make_unique<FBinaryExpr>(Fold.Op, std::move(Left), std::move(Right));
			Bin->Location = Fold.OperatorLocation.Line > 0 ? Fold.OperatorLocation : Fold.Location;
			Bin->SourceRange = Fold.SourceRange;
			return Bin;
		};

		if (Fold.FoldKind == EFoldKind::UnaryLeft)
		{
			std::unique_ptr<FExpr> Acc = std::move(Elements[0]);
			for (std::size_t I = 1; I < Elements.size(); ++I)
			{
				Acc = MakeBinary(std::move(Acc), std::move(Elements[I]));
			}
			return Acc;
		}
		if (Fold.FoldKind == EFoldKind::UnaryRight)
		{
			std::unique_ptr<FExpr> Acc = std::move(Elements.back());
			for (std::size_t I = Elements.size() - 1; I > 0; --I)
			{
				Acc = MakeBinary(std::move(Elements[I - 1]), std::move(Acc));
			}
			return Acc;
		}
		auto ExpandedInit = ExpandPackSyntaxInExpr(*Fold.Init, Bindings, Callbacks, bOk);
		if (!bOk || !ExpandedInit)
		{
			return nullptr;
		}
		if (Fold.FoldKind == EFoldKind::BinaryLeft)
		{
			std::unique_ptr<FExpr> Acc = std::move(ExpandedInit);
			for (std::size_t I = 0; I < Elements.size(); ++I)
			{
				Acc = MakeBinary(std::move(Acc), std::move(Elements[I]));
			}
			return Acc;
		}
		// BinaryRight: (E1 op (E2 op ... (Ek op init)))
		std::unique_ptr<FExpr> Acc = std::move(ExpandedInit);
		for (std::size_t I = Elements.size(); I > 0; --I)
		{
			Acc = MakeBinary(std::move(Elements[I - 1]), std::move(Acc));
		}
		return Acc;
	}

	inline std::unique_ptr<FExpr> ExpandPackSyntaxInExpr(
		const FExpr& Expr,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk)
	{
		if (!bOk)
		{
			return nullptr;
		}
		switch (Expr.Kind)
		{
		case EExprKind::SizeofPack:
			{
				const auto& S = static_cast<const FSizeofPackExpr&>(Expr);
				std::size_t Count = 0;
				if (!TryGetPackSizeFromBindings(S.PackName, Bindings, Count))
				{
					if (Callbacks.ReportError)
					{
						Callbacks.ReportError("'sizeof...' requires a parameter pack: " + S.PackName,
							S.PackNameLocation.Line > 0 ? S.PackNameLocation : S.Location);
					}
					bOk = false;
					return nullptr;
				}
				auto Lit = std::make_unique<FIntegerLiteralExpr>(static_cast<std::int64_t>(Count));
				Lit->Location = S.Location;
				Lit->SourceRange = S.SourceRange;
				return Lit;
			}
		case EExprKind::Fold:
			return ExpandFoldExprToAst(static_cast<const FFoldExpr&>(Expr), Bindings, Callbacks, bOk);
		case EExprKind::PackExpansion:
			{
				if (Callbacks.ReportError)
				{
					const auto& P = static_cast<const FPackExpansionExpr&>(Expr);
					Callbacks.ReportError("pack expansion is not allowed in this expression context",
						P.EllipsisLocation.Line > 0 ? P.EllipsisLocation : P.Location);
				}
				bOk = false;
				return nullptr;
			}
		case EExprKind::Identifier:
			{
				const auto& Id = static_cast<const FIdentifierExpr&>(Expr);
				// Check if this identifier was substituted from a function parameter pack element.
				if (const auto ElemIt = Bindings.find(MakeParamPackElementKey(Id.Name)); ElemIt != Bindings.end())
				{
					auto Copy = std::make_unique<FIdentifierExpr>(ElemIt->second);
					Copy->Location = Id.Location;
					Copy->SourceRange = Id.SourceRange;
					return Copy;
				}
				// Check if this identifier is an unexpanded pack (error!).
				std::vector<std::string> Dummy;
				if (TryLookupPackBinding(Id.Name, Bindings, Dummy))
				{
					if (Callbacks.ReportError)
					{
						Callbacks.ReportError("unexpanded parameter pack: " + Id.Name, Id.Location);
					}
					bOk = false;
					return nullptr;
				}
				// Check if this identifier is a single-element value substituted from a value pack.
				if (const auto ValIt = Bindings.find(Id.Name);
					ValIt != Bindings.end() &&
					ValIt->second.rfind(ValueBindingPrefix, 0) == 0)
				{
					FTemplateArgument Decoded;
					if (DecodeTemplateArgument(std::string_view(ValIt->second).substr(ValueBindingPrefix.size()), Decoded) &&
						Decoded.Kind == ETemplateParameterKind::Value)
					{
						auto ConstExpr = MakeConstantExpression(Decoded.Value, Id.Location);
						if (ConstExpr)
						{
							ConstExpr->SourceRange = Id.SourceRange;
							return ConstExpr;
						}
					}
				}
				auto Cloned = CloneExprPtr(&Expr);
				auto& CopyId = static_cast<FIdentifierExpr&>(*Cloned);
				if (!CopyId.TypeArgs.empty() && Callbacks.SubstituteType)
				{
					std::string TypeArgError;
					std::vector<std::string> ExpandedTypeArgs;
					if (!ExpandTypeArgumentList(CopyId.TypeArgs, Bindings, Callbacks.SubstituteType, ExpandedTypeArgs, TypeArgError))
					{
						if (Callbacks.ReportError)
						{
							Callbacks.ReportError(TypeArgError, CopyId.Location);
						}
						bOk = false;
						return nullptr;
					}
					CopyId.TypeArgs = std::move(ExpandedTypeArgs);
				}
				return Cloned;
			}
		case EExprKind::Unary:
			{
				const auto& U = static_cast<const FUnaryExpr&>(Expr);
				auto Copy = std::make_unique<FUnaryExpr>(
					U.Op, U.Operand ? ExpandPackSyntaxInExpr(*U.Operand, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = U.Location;
				Copy->SourceRange = U.SourceRange;
				return Copy;
			}
		case EExprKind::Binary:
			{
				const auto& B = static_cast<const FBinaryExpr&>(Expr);
				auto Copy = std::make_unique<FBinaryExpr>(
					B.Op,
					B.Left ? ExpandPackSyntaxInExpr(*B.Left, Bindings, Callbacks, bOk) : nullptr,
					B.Right ? ExpandPackSyntaxInExpr(*B.Right, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = B.Location;
				Copy->SourceRange = B.SourceRange;
				return Copy;
			}
		case EExprKind::Assign:
			{
				auto Cloned = CloneExprPtr(&Expr);
				auto& Copy = static_cast<FAssignExpr&>(*Cloned);
				if (Copy.Target)
				{
					Copy.Target = ExpandPackSyntaxInExpr(*Copy.Target, Bindings, Callbacks, bOk);
				}
				if (Copy.Value && bOk)
				{
					Copy.Value = ExpandPackSyntaxInExpr(*Copy.Value, Bindings, Callbacks, bOk);
				}
				return Cloned;
			}
		case EExprKind::Conditional:
			{
				const auto& C = static_cast<const FConditionalExpr&>(Expr);
				auto Copy = std::make_unique<FConditionalExpr>(
					C.Condition ? ExpandPackSyntaxInExpr(*C.Condition, Bindings, Callbacks, bOk) : nullptr,
					C.ThenExpr ? ExpandPackSyntaxInExpr(*C.ThenExpr, Bindings, Callbacks, bOk) : nullptr,
					C.ElseExpr ? ExpandPackSyntaxInExpr(*C.ElseExpr, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = C.Location;
				Copy->SourceRange = C.SourceRange;
				return Copy;
			}
		case EExprKind::Ref:
			{
				const auto& R = static_cast<const FRefExpr&>(Expr);
				auto Copy = std::make_unique<FRefExpr>(
					R.Operand ? ExpandPackSyntaxInExpr(*R.Operand, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = R.Location;
				Copy->SourceRange = R.SourceRange;
				return Copy;
			}
		case EExprKind::MemberAccess:
			{
				auto Cloned = CloneExprPtr(&Expr);
				auto& Copy = static_cast<FMemberAccessExpr&>(*Cloned);
				if (Copy.Object)
				{
					Copy.Object = ExpandPackSyntaxInExpr(*Copy.Object, Bindings, Callbacks, bOk);
					if (!bOk) return nullptr;
				}
				if (!Copy.TypeArgs.empty() && Callbacks.SubstituteType)
				{
					std::string TypeArgError;
					std::vector<std::string> ExpandedTypeArgs;
					if (!ExpandTypeArgumentList(Copy.TypeArgs, Bindings, Callbacks.SubstituteType, ExpandedTypeArgs, TypeArgError))
					{
						if (Callbacks.ReportError)
						{
							Callbacks.ReportError(TypeArgError, Copy.Location);
						}
						bOk = false;
						return nullptr;
					}
					Copy.TypeArgs = std::move(ExpandedTypeArgs);
				}
				return Cloned;
			}
		case EExprKind::IndexAccess:
			{
				const auto& I = static_cast<const FIndexAccessExpr&>(Expr);
				auto Copy = std::make_unique<FIndexAccessExpr>(
					I.Object ? ExpandPackSyntaxInExpr(*I.Object, Bindings, Callbacks, bOk) : nullptr,
					I.Index ? ExpandPackSyntaxInExpr(*I.Index, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = I.Location;
				Copy->SourceRange = I.SourceRange;
				return Copy;
			}
		case EExprKind::Call:
			{
				auto Cloned = CloneExprPtr(&Expr);
				auto& Copy = static_cast<FCallExpr&>(*Cloned);
				std::vector<std::unique_ptr<FExpr>> ExpandedArgs;
				if (!ExpandPackExprList(Copy.Arguments, Bindings, Callbacks, ExpandedArgs))
				{
					bOk = false;
					return nullptr;
				}
				Copy.Arguments = std::move(ExpandedArgs);
				if (Copy.CalleeExpr)
				{
					Copy.CalleeExpr = ExpandPackSyntaxInExpr(*Copy.CalleeExpr, Bindings, Callbacks, bOk);
					if (!bOk) return nullptr;
				}
				else if (!Copy.Callee.empty() && Callbacks.SubstituteType)
				{
					// Substitute template type parameters in constructor / qualified type calls (e.g. `Out{args...}`, `Box<Ts>{...}`).
					if (Bindings.find(Copy.Callee) != Bindings.end() || Copy.Callee.find('<') != std::string::npos)
					{
						Copy.Callee = Callbacks.SubstituteType(Copy.Callee, Bindings);
					}
				}
				if (!Copy.TypeArgs.empty() && Callbacks.SubstituteType)
				{
					std::string TypeArgError;
					std::vector<std::string> ExpandedTypeArgs;
					if (!ExpandTypeArgumentList(Copy.TypeArgs, Bindings, Callbacks.SubstituteType, ExpandedTypeArgs, TypeArgError))
					{
						if (Callbacks.ReportError)
						{
							Callbacks.ReportError(TypeArgError, Copy.Location);
						}
						bOk = false;
						return nullptr;
					}
					Copy.TypeArgs = std::move(ExpandedTypeArgs);
				}
				for (auto& Entry : Copy.DesignatedEntries)
				{
					if (Entry.Value)
					{
						Entry.Value = ExpandPackSyntaxInExpr(*Entry.Value, Bindings, Callbacks, bOk);
						if (!bOk) return nullptr;
					}
				}
				return Cloned;
			}
		case EExprKind::MethodCall:
			{
				auto Cloned = CloneExprPtr(&Expr);
				auto& Copy = static_cast<FMethodCallExpr&>(*Cloned);
				if (Copy.Object)
				{
					Copy.Object = ExpandPackSyntaxInExpr(*Copy.Object, Bindings, Callbacks, bOk);
					if (!bOk) return nullptr;
				}
				std::vector<std::unique_ptr<FExpr>> ExpandedArgs;
				if (!ExpandPackExprList(Copy.Arguments, Bindings, Callbacks, ExpandedArgs))
				{
					bOk = false;
					return nullptr;
				}
				Copy.Arguments = std::move(ExpandedArgs);
				if (!Copy.TypeArgs.empty() && Callbacks.SubstituteType)
				{
					std::string TypeArgError;
					std::vector<std::string> ExpandedTypeArgs;
					if (!ExpandTypeArgumentList(Copy.TypeArgs, Bindings, Callbacks.SubstituteType, ExpandedTypeArgs, TypeArgError))
					{
						if (Callbacks.ReportError)
						{
							Callbacks.ReportError(TypeArgError, Copy.Location);
						}
						bOk = false;
						return nullptr;
					}
					Copy.TypeArgs = std::move(ExpandedTypeArgs);
				}
				return Cloned;
			}
		case EExprKind::ArrayInit:
			{
				const auto& A = static_cast<const FArrayInitExpr&>(Expr);
				std::vector<std::unique_ptr<FExpr>> ExpandedElems;
				if (!ExpandPackExprList(A.Elements, Bindings, Callbacks, ExpandedElems))
				{
					bOk = false;
					return nullptr;
				}
				std::string TypeName = A.TypeName;
				if (!TypeName.empty() && Callbacks.SubstituteType)
				{
					TypeName = Callbacks.SubstituteType(TypeName, Bindings);
				}
				auto Copy = std::make_unique<FArrayInitExpr>(std::move(ExpandedElems), std::move(TypeName));
				Copy->Location = A.Location;
				Copy->SourceRange = A.SourceRange;
				Copy->bHasTrailingComma = A.bHasTrailingComma;
				Copy->bIsDesignated = A.bIsDesignated;
				for (const auto& Entry : A.DesignatedEntries)
				{
					FDesignatedInitEntry CopyEntry;
					CopyEntry.FieldName = Entry.FieldName;
					CopyEntry.FieldLocation = Entry.FieldLocation;
					CopyEntry.FieldRange = Entry.FieldRange;
					CopyEntry.bIsBraceValue = Entry.bIsBraceValue;
					CopyEntry.Value = Entry.Value ? ExpandPackSyntaxInExpr(*Entry.Value, Bindings, Callbacks, bOk) : nullptr;
					if (!bOk) return nullptr;
					Copy->DesignatedEntries.push_back(std::move(CopyEntry));
				}
				return Copy;
			}
		case EExprKind::MapInit:
			{
				const auto& M = static_cast<const FMapInitExpr&>(Expr);
				std::vector<FMapInitEntry> Entries;
				Entries.reserve(M.Entries.size());
				for (const auto& Entry : M.Entries)
				{
					FMapInitEntry CopyEntry;
					CopyEntry.Key = Entry.Key ? ExpandPackSyntaxInExpr(*Entry.Key, Bindings, Callbacks, bOk) : nullptr;
					CopyEntry.Value = Entry.Value ? ExpandPackSyntaxInExpr(*Entry.Value, Bindings, Callbacks, bOk) : nullptr;
					if (!bOk) return nullptr;
					Entries.push_back(std::move(CopyEntry));
				}
				std::string TypeName = M.TypeName;
				if (!TypeName.empty() && Callbacks.SubstituteType)
				{
					TypeName = Callbacks.SubstituteType(TypeName, Bindings);
				}
				auto Copy = std::make_unique<FMapInitExpr>(std::move(Entries), std::move(TypeName));
				Copy->Location = M.Location;
				Copy->SourceRange = M.SourceRange;
				Copy->bHasTrailingComma = M.bHasTrailingComma;
				return Copy;
			}
		case EExprKind::Lambda:
			{
				auto Cloned = CloneExprPtr(&Expr);
				auto& Lambda = static_cast<FLambdaExpr&>(*Cloned);
				if (Lambda.ExpressionBody)
				{
					Lambda.ExpressionBody = ExpandPackSyntaxInExpr(*Lambda.ExpressionBody, Bindings, Callbacks, bOk);
				}
				if (Lambda.Body && bOk)
				{
					Lambda.Body = ExpandPackSyntaxInBlock(*Lambda.Body, Bindings, Callbacks, bOk);
				}
				for (auto& Capture : Lambda.Captures)
				{
					if (Capture.Initializer && bOk)
					{
						Capture.Initializer = ExpandPackSyntaxInExpr(*Capture.Initializer, Bindings, Callbacks, bOk);
					}
				}
				return Cloned;
			}
		default:
			return CloneExprPtr(&Expr);
		}
	}

	inline std::unique_ptr<FBlockStmt> ExpandPackSyntaxInBlock(
		const FBlockStmt& Block,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk)
	{
		auto Copy = std::make_unique<FBlockStmt>();
		Copy->Location = Block.Location;
		Copy->SourceRange = Block.SourceRange;
		Copy->CallableOwner = Block.CallableOwner;
		Copy->Statements.reserve(Block.Statements.size());
		for (const auto& Stmt : Block.Statements)
		{
			if (!Stmt) continue;
			auto Expanded = ExpandPackSyntaxInStmt(*Stmt, Bindings, Callbacks, bOk);
			if (!bOk) return nullptr;
			Copy->Statements.push_back(std::move(Expanded));
		}
		return Copy;
	}

	inline std::unique_ptr<FStmt> ExpandPackSyntaxInStmt(
		const FStmt& Stmt,
		const std::unordered_map<std::string, std::string>& Bindings,
		const FPackExpansionCallbacks& Callbacks,
		bool& bOk)
	{
		if (!bOk) return nullptr;
		switch (Stmt.Kind)
		{
		case EStmtKind::Block:
			return ExpandPackSyntaxInBlock(static_cast<const FBlockStmt&>(Stmt), Bindings, Callbacks, bOk);
		case EStmtKind::Expr:
			{
				const auto& E = static_cast<const FExprStmt&>(Stmt);
				auto Copy = std::make_unique<FExprStmt>(
					E.Expression ? ExpandPackSyntaxInExpr(*E.Expression, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = E.Location;
				Copy->SourceRange = E.SourceRange;
				return Copy;
			}
		case EStmtKind::Return:
			{
				const auto& R = static_cast<const FReturnStmt&>(Stmt);
				auto Copy = std::make_unique<FReturnStmt>(
					R.Value ? ExpandPackSyntaxInExpr(*R.Value, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = R.Location;
				Copy->SourceRange = R.SourceRange;
				return Copy;
			}
		case EStmtKind::VarDecl:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& V = static_cast<FVarDeclStmt&>(*Cloned);
				if (!V.TypeName.empty() && Callbacks.SubstituteType)
				{
					V.TypeName = Callbacks.SubstituteType(V.TypeName, Bindings);
				}
				if (V.Initializer)
				{
					V.Initializer = ExpandPackSyntaxInExpr(*V.Initializer, Bindings, Callbacks, bOk);
				}
				return Cloned;
			}
		case EStmtKind::VarDeclGroup:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& G = static_cast<FVarDeclGroupStmt&>(*Cloned);
				for (auto& Decl : G.Declarations)
				{
					if (!Decl) continue;
					if (!Decl->TypeName.empty() && Callbacks.SubstituteType)
					{
						Decl->TypeName = Callbacks.SubstituteType(Decl->TypeName, Bindings);
					}
					if (Decl->Initializer && bOk)
					{
						Decl->Initializer = ExpandPackSyntaxInExpr(*Decl->Initializer, Bindings, Callbacks, bOk);
					}
				}
				return Cloned;
			}
		case EStmtKind::StructuredBinding:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& S = static_cast<FStructuredBindingStmt&>(*Cloned);
				if (S.Initializer)
				{
					S.Initializer = ExpandPackSyntaxInExpr(*S.Initializer, Bindings, Callbacks, bOk);
				}
				return Cloned;
			}
		case EStmtKind::TypeAlias:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& A = static_cast<FTypeAliasStmt&>(*Cloned);
				if (!A.TypeName.empty() && Callbacks.SubstituteType)
				{
					A.TypeName = Callbacks.SubstituteType(A.TypeName, Bindings);
				}
				return Cloned;
			}
		case EStmtKind::If:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& Copy = static_cast<FIfStmt&>(*Cloned);
				if (Copy.Init)
				{
					Copy.Init = ExpandPackSyntaxInStmt(*Copy.Init, Bindings, Callbacks, bOk);
					if (!bOk) return nullptr;
				}
				if (Copy.Condition)
				{
					Copy.Condition = ExpandPackSyntaxInExpr(*Copy.Condition, Bindings, Callbacks, bOk);
					if (!bOk) return nullptr;
				}
				if (Copy.bConstexpr && Copy.Condition && Callbacks.TryEvalConstexprBool)
				{
					const auto Branch = Callbacks.TryEvalConstexprBool(*Copy.Condition, Bindings);
					if (Branch.has_value())
					{
						if (*Branch)
						{
							if (Copy.ThenBranch)
							{
								Copy.ThenBranch = ExpandPackSyntaxInBlock(*Copy.ThenBranch, Bindings, Callbacks, bOk);
							}
						}
						else
						{
							if (Copy.ElseBranch)
							{
								Copy.ElseBranch = ExpandPackSyntaxInBlock(*Copy.ElseBranch, Bindings, Callbacks, bOk);
							}
						}
						return bOk ? std::move(Cloned) : nullptr;
					}
				}
				if (Copy.ThenBranch)
				{
					Copy.ThenBranch = ExpandPackSyntaxInBlock(*Copy.ThenBranch, Bindings, Callbacks, bOk);
				}
				if (bOk && Copy.ElseBranch)
				{
					Copy.ElseBranch = ExpandPackSyntaxInBlock(*Copy.ElseBranch, Bindings, Callbacks, bOk);
				}
				return bOk ? std::move(Cloned) : nullptr;
			}
		case EStmtKind::While:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& Copy = static_cast<FWhileStmt&>(*Cloned);
				if (Copy.Condition)
				{
					Copy.Condition = ExpandPackSyntaxInExpr(*Copy.Condition, Bindings, Callbacks, bOk);
				}
				if (bOk && Copy.Body)
				{
					Copy.Body = ExpandPackSyntaxInBlock(*Copy.Body, Bindings, Callbacks, bOk);
				}
				return bOk ? std::move(Cloned) : nullptr;
			}
		case EStmtKind::DoWhile:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& Copy = static_cast<FDoWhileStmt&>(*Cloned);
				if (Copy.Body)
				{
					Copy.Body = ExpandPackSyntaxInBlock(*Copy.Body, Bindings, Callbacks, bOk);
				}
				if (bOk && Copy.Condition)
				{
					Copy.Condition = ExpandPackSyntaxInExpr(*Copy.Condition, Bindings, Callbacks, bOk);
				}
				return bOk ? std::move(Cloned) : nullptr;
			}
		case EStmtKind::For:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& F = static_cast<FForStmt&>(*Cloned);
				if (F.Init)
				{
					F.Init = ExpandPackSyntaxInStmt(*F.Init, Bindings, Callbacks, bOk);
				}
				for (auto& E : F.InitExpressions)
				{
					if (E && bOk) E = ExpandPackSyntaxInExpr(*E, Bindings, Callbacks, bOk);
				}
				if (F.Condition && bOk)
				{
					F.Condition = ExpandPackSyntaxInExpr(*F.Condition, Bindings, Callbacks, bOk);
				}
				if (F.Step && bOk)
				{
					F.Step = ExpandPackSyntaxInExpr(*F.Step, Bindings, Callbacks, bOk);
				}
				for (auto& E : F.StepExpressions)
				{
					if (E && bOk) E = ExpandPackSyntaxInExpr(*E, Bindings, Callbacks, bOk);
				}
				if (F.Body && bOk)
				{
					F.Body = ExpandPackSyntaxInBlock(*F.Body, Bindings, Callbacks, bOk);
				}
				return Cloned;
			}
		case EStmtKind::ForEach:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& F = static_cast<FForEachStmt&>(*Cloned);
				if (!F.ElementTypeName.empty() && Callbacks.SubstituteType)
				{
					F.ElementTypeName = Callbacks.SubstituteType(F.ElementTypeName, Bindings);
				}
				if (F.Collection)
				{
					F.Collection = ExpandPackSyntaxInExpr(*F.Collection, Bindings, Callbacks, bOk);
				}
				if (F.Body && bOk)
				{
					F.Body = ExpandPackSyntaxInBlock(*F.Body, Bindings, Callbacks, bOk);
				}
				return Cloned;
			}
		case EStmtKind::Switch:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& S = static_cast<FSwitchStmt&>(*Cloned);
				if (S.Init)
				{
					S.Init = ExpandPackSyntaxInStmt(*S.Init, Bindings, Callbacks, bOk);
				}
				if (S.Discriminant && bOk)
				{
					S.Discriminant = ExpandPackSyntaxInExpr(*S.Discriminant, Bindings, Callbacks, bOk);
				}
				for (auto& Case : S.Cases)
				{
					for (auto& Label : Case.Labels)
					{
						if (Label && bOk)
						{
							Label = ExpandPackSyntaxInExpr(*Label, Bindings, Callbacks, bOk);
						}
					}
					if (Case.Body && bOk)
					{
						Case.Body = ExpandPackSyntaxInBlock(*Case.Body, Bindings, Callbacks, bOk);
					}
				}
				return Cloned;
			}
		case EStmtKind::Try:
			{
				auto Cloned = CloneStmtViaBlock(Stmt);
				auto& T = static_cast<FTryStmt&>(*Cloned);
				if (T.TryBlock)
				{
					T.TryBlock = ExpandPackSyntaxInBlock(*T.TryBlock, Bindings, Callbacks, bOk);
				}
				for (auto& Catch : T.Catches)
				{
					if (Catch.Body && bOk)
					{
						Catch.Body = ExpandPackSyntaxInBlock(*Catch.Body, Bindings, Callbacks, bOk);
					}
				}
				if (T.FinallyBlock && bOk)
				{
					T.FinallyBlock = ExpandPackSyntaxInBlock(*T.FinallyBlock, Bindings, Callbacks, bOk);
				}
				return Cloned;
			}
		case EStmtKind::Throw:
			{
				const auto& T = static_cast<const FThrowStmt&>(Stmt);
				auto Copy = std::make_unique<FThrowStmt>(
					T.Value ? ExpandPackSyntaxInExpr(*T.Value, Bindings, Callbacks, bOk) : nullptr);
				Copy->Location = T.Location;
				Copy->SourceRange = T.SourceRange;
				return Copy;
			}
		default:
			return CloneStmtViaBlock(Stmt);
		}
	}
} // namespace VeroScript::CompilerDetail
