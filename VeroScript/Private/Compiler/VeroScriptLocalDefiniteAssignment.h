// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptDiagnostics.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace VeroScript
{
	struct FAssignExpr;
	struct FBlockStmt;
	struct FExpr;
	struct FStmt;
	struct FSwitchStmt;
	struct FVarDeclStmt;

	enum class ELocalAssignmentKind : std::uint8_t
	{
		Overwrite,
		FirstInit,
		Conditional,
	};

	enum class ECatchTypeMatch : std::uint8_t
	{
		Never,
		Maybe,
		Always,
	};

	struct FDefiniteAssignmentResult
	{
		std::unordered_map<const FAssignExpr*, ELocalAssignmentKind> AssignmentKinds;
		std::unordered_set<const FVarDeclStmt*> VariablesNeedingInitFlag;
		bool bNormalExitReachable = true;
		bool bHasError = false;
		FScriptError Error;
	};

	struct FDefiniteAssignmentCallbacks
	{
		std::function<bool(const FVarDeclStmt&)> IsDefaultInitializedLocal;
		std::function<bool(const FVarDeclStmt&)> NeedsInitFlagType;
		std::function<std::optional<bool>(const FExpr&)> TryEvaluateConstantBool;
		std::function<bool(const FSwitchStmt&)> IsExhaustiveSwitch;
		std::function<void()> PushConstantScope;
		std::function<void()> PopConstantScope;
		std::function<void(const std::string&)> BindLocalShadow;
		std::function<void(const std::string&, const std::string&)> BindLocalType;
		std::function<void(const FVarDeclStmt&)> RegisterLocalConstant;
		std::function<bool(const std::string&)> IsOuterBoundLocal;
		std::function<bool(const FExpr&)> CanUnaryThrow;
		std::function<bool(const FExpr&)> CanBinaryThrow;
		std::function<std::string(const FExpr&)> TryResolveThrowType;
		std::function<std::string(const std::string&)> ResolveCatchType;
		std::function<ECatchTypeMatch(const std::string&, const std::string&)> ClassifyCatchMatch;
		std::function<bool(const std::string&)> IsExactValueCatchType;
	};

	FDefiniteAssignmentResult AnalyzeBlockDefiniteAssignment(
		const FBlockStmt& Block,
		const FDefiniteAssignmentCallbacks& Callbacks);

	FDefiniteAssignmentResult AnalyzeStatementDefiniteAssignment(
		const FStmt& Statement,
		const FDefiniteAssignmentCallbacks& Callbacks);
}
