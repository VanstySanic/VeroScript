// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptLocalDefiniteAssignment.h"

#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	namespace
	{
		constexpr std::size_t InvalidLocalId = static_cast<std::size_t>(-1);
		constexpr std::size_t MaxFixedPointIterations = 64;

		struct FVarState
		{
			bool bMayBeUnassigned = false;
			bool bMayBeAssigned = false;

			bool operator==(const FVarState& Other) const noexcept
			{
				return bMayBeUnassigned == Other.bMayBeUnassigned &&
					bMayBeAssigned == Other.bMayBeAssigned;
			}
		};

		struct FFlowState
		{
			bool bReachable = true;
			std::vector<FVarState> Vars;

			static FFlowState Unreachable(const std::size_t Count)
			{
				FFlowState State;
				State.bReachable = false;
				State.Vars.resize(Count);
				return State;
			}

			static FFlowState Reachable(const std::size_t Count)
			{
				FFlowState State;
				State.bReachable = true;
				State.Vars.resize(Count);
				return State;
			}

			bool operator==(const FFlowState& Other) const noexcept
			{
				return bReachable == Other.bReachable && Vars == Other.Vars;
			}

			bool operator!=(const FFlowState& Other) const noexcept
			{
				return !(*this == Other);
			}
		};

		struct FBoolFlowState
		{
			FFlowState WhenTrue;
			FFlowState WhenFalse;
		};

		FFlowState JoinStates(const FFlowState& Left, const FFlowState& Right)
		{
			if (!Left.bReachable)
			{
				return Right;
			}
			if (!Right.bReachable)
			{
				return Left;
			}
			FFlowState Result;
			Result.bReachable = true;
			const std::size_t Count = Left.Vars.size();
			Result.Vars.resize(Count);
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				Result.Vars[Index].bMayBeUnassigned =
					Left.Vars[Index].bMayBeUnassigned || Right.Vars[Index].bMayBeUnassigned;
				Result.Vars[Index].bMayBeAssigned =
					Left.Vars[Index].bMayBeAssigned || Right.Vars[Index].bMayBeAssigned;
			}
			return Result;
		}

		bool MergeInto(FFlowState& Target, const FFlowState& Incoming)
		{
			const FFlowState Merged = JoinStates(Target, Incoming);
			if (Merged == Target)
			{
				return false;
			}
			Target = Merged;
			return true;
		}

		class FLocalDefiniteAssignmentAnalyzer
		{
		public:
			explicit FLocalDefiniteAssignmentAnalyzer(const FDefiniteAssignmentCallbacks& InCallbacks)
				: Callbacks(InCallbacks)
			{
			}

			FDefiniteAssignmentResult AnalyzeBlock(const FBlockStmt& Block)
			{
				CollectTrackedLocalsInBlock(Block);
				if (TrackedDecls.empty())
				{
					return Result;
				}
				RunFixedPoint([&]()
				{
					FFlowState Entry = FFlowState::Reachable(TrackedDecls.size());
					(void)VisitBlock(Block, Entry, true);
				});
				return std::move(Result);
			}

			FDefiniteAssignmentResult AnalyzeStatement(const FStmt& Statement)
			{
				CollectTrackedLocalsInStatement(Statement);
				if (TrackedDecls.empty())
				{
					return Result;
				}
				RunFixedPoint([&]()
				{
					FFlowState Entry = FFlowState::Reachable(TrackedDecls.size());
					(void)VisitStatement(Statement, Entry);
				});
				return std::move(Result);
			}

		private:
			struct FScopeEntry
			{
				// Maps local name to tracked local id, or InvalidLocalId if shadowed by an
				// always-initialized binding (parameter, initialized local, catch var, etc.).
				std::unordered_map<std::string, std::size_t> Names;
			};

			struct FLoopFrame
			{
				bool bSwitch = false;
				FFlowState BreakState;
				FFlowState ContinueState;
			};

			struct FTryFrame
			{
				FFlowState ThrowState;
				FFlowState ReturnState;
				bool bInterceptBreakContinue = false;
				std::size_t LoopDepth = 0;
				FFlowState InterceptedBreakState;
				FFlowState InterceptedContinueState;
			};

			bool IsTrackedUninitializedDecl(const FVarDeclStmt& Decl) const
			{
				if (Decl.Initializer || Decl.bIsLocalStatic || Decl.bIsConst || Decl.bConstexpr || Decl.bIsRef)
				{
					return false;
				}
				if (Decl.TypeName == "auto" || Decl.TypeName == "const auto")
				{
					return false;
				}
				if (Callbacks.IsDefaultInitializedLocal && Callbacks.IsDefaultInitializedLocal(Decl))
				{
					return false;
				}
				return true;
			}

			void RegisterTrackedDecl(const FVarDeclStmt& Decl)
			{
				if (!IsTrackedUninitializedDecl(Decl))
				{
					return;
				}
				if (DeclToId.find(&Decl) != DeclToId.end())
				{
					return;
				}
				const std::size_t Id = TrackedDecls.size();
				DeclToId.emplace(&Decl, Id);
				TrackedDecls.push_back(&Decl);
				TrackedNeedsInitFlag.push_back(
					Callbacks.NeedsInitFlagType && Callbacks.NeedsInitFlagType(Decl));
			}

			void CollectTrackedLocalsInBlock(const FBlockStmt& Block)
			{
				for (const std::unique_ptr<FStmt>& Statement : Block.Statements)
				{
					if (Statement)
					{
						CollectTrackedLocalsInStatement(*Statement);
					}
				}
			}

			void CollectTrackedLocalsInStatement(const FStmt& Statement)
			{
				CheckAnalysisCancellation();
				switch (Statement.Kind)
				{
				case EStmtKind::Block:
					{
						CollectTrackedLocalsInBlock(static_cast<const FBlockStmt&>(Statement));
						break;
					}
				case EStmtKind::VarDecl:
					{
						RegisterTrackedDecl(static_cast<const FVarDeclStmt&>(Statement));
						break;
					}
				case EStmtKind::VarDeclGroup:
					{
						const auto& Group = static_cast<const FVarDeclGroupStmt&>(Statement);
						for (const std::unique_ptr<FVarDeclStmt>& Decl : Group.Declarations)
						{
							if (Decl)
							{
								RegisterTrackedDecl(*Decl);
							}
						}
						break;
					}
				case EStmtKind::If:
					{
						const auto& IfStmt = static_cast<const FIfStmt&>(Statement);
						if (IfStmt.ThenBranch)
						{
							CollectTrackedLocalsInBlock(*IfStmt.ThenBranch);
						}
						if (IfStmt.ElseBranch)
						{
							CollectTrackedLocalsInBlock(*IfStmt.ElseBranch);
						}
						break;
					}
				case EStmtKind::While:
					{
						const auto& WhileStmt = static_cast<const FWhileStmt&>(Statement);
						if (WhileStmt.Body)
						{
							CollectTrackedLocalsInBlock(*WhileStmt.Body);
						}
						break;
					}
				case EStmtKind::DoWhile:
					{
						const auto& DoWhileStmt = static_cast<const FDoWhileStmt&>(Statement);
						if (DoWhileStmt.Body)
						{
							CollectTrackedLocalsInBlock(*DoWhileStmt.Body);
						}
						break;
					}
				case EStmtKind::For:
					{
						const auto& ForStmt = static_cast<const FForStmt&>(Statement);
						if (ForStmt.Init)
						{
							CollectTrackedLocalsInStatement(*ForStmt.Init);
						}
						if (ForStmt.Body)
						{
							CollectTrackedLocalsInBlock(*ForStmt.Body);
						}
						break;
					}
				case EStmtKind::ForEach:
					{
						const auto& ForEachStmt = static_cast<const FForEachStmt&>(Statement);
						if (ForEachStmt.Body)
						{
							CollectTrackedLocalsInBlock(*ForEachStmt.Body);
						}
						break;
					}
				case EStmtKind::Switch:
					{
						const auto& SwitchStmt = static_cast<const FSwitchStmt&>(Statement);
						for (const FSwitchCase& Case : SwitchStmt.Cases)
						{
							if (Case.Body)
							{
								CollectTrackedLocalsInBlock(*Case.Body);
							}
						}
						break;
					}
				case EStmtKind::Try:
					{
						const auto& TryStmt = static_cast<const FTryStmt&>(Statement);
						if (TryStmt.TryBlock)
						{
							CollectTrackedLocalsInBlock(*TryStmt.TryBlock);
						}
						for (const FCatchClause& Clause : TryStmt.Catches)
						{
							if (Clause.Body)
							{
								CollectTrackedLocalsInBlock(*Clause.Body);
							}
						}
						if (TryStmt.FinallyBlock)
						{
							CollectTrackedLocalsInBlock(*TryStmt.FinallyBlock);
						}
						break;
					}
				default:
					{
						break;
					}
				}
			}

			template <typename FRunFn>
			void RunFixedPoint(FRunFn&& RunPass)
			{
				bEmitDiagnostics = false;
				for (std::size_t Iteration = 0; Iteration < MaxFixedPointIterations; ++Iteration)
				{
					CheckAnalysisCancellation();
					bLabelsChanged = false;
					ScopeStack.clear();
					LoopFrames.clear();
					TryFrames.clear();
					RunPass();
					if (!bLabelsChanged)
					{
						break;
					}
				}

				// Run one final verification pass over converged label/loop states to
				// record diagnostics and final assignment kinds without duplicates.
				bEmitDiagnostics = true;
				bLabelsChanged = false;
				ScopeStack.clear();
				LoopFrames.clear();
				TryFrames.clear();
				RunPass();
			}

			void PushScope()
			{
				ScopeStack.emplace_back();
				if (Callbacks.PushConstantScope)
				{
					Callbacks.PushConstantScope();
				}
			}

			void PopScope()
			{
				if (!ScopeStack.empty())
				{
					ScopeStack.pop_back();
				}
				if (Callbacks.PopConstantScope)
				{
					Callbacks.PopConstantScope();
				}
			}

			void BindShadowName(const std::string& Name)
			{
				if (!Name.empty() && !ScopeStack.empty())
				{
					ScopeStack.back().Names[Name] = InvalidLocalId;
					if (Callbacks.BindLocalShadow)
					{
						Callbacks.BindLocalShadow(Name);
					}
				}
			}

			std::size_t LookupTrackedLocal(const std::string& Name) const
			{
				for (auto It = ScopeStack.rbegin(); It != ScopeStack.rend(); ++It)
				{
					const auto Found = It->Names.find(Name);
					if (Found != It->Names.end())
					{
						return Found->second;
					}
				}
				return InvalidLocalId;
			}

			void ReportUnassignedRead(const std::size_t LocalId, const FSourceLocation& Location)
			{
				if (!bEmitDiagnostics || Result.bHasError || LocalId >= TrackedDecls.size())
				{
					return;
				}
				Result.bHasError = true;
				Result.Error.Message =
					"use of unassigned local variable '" + TrackedDecls[LocalId]->Name + "'";
				Result.Error.Location = Location;
			}

			void RecordPotentialThrow(const FFlowState& State)
			{
				if (!State.bReachable || TryFrames.empty())
				{
					return;
				}
				MergeInto(TryFrames.back().ThrowState, State);
			}

			bool CanExpressionThrow(const FExpr& Expression) const
			{
				switch (Expression.Kind)
				{
				case EExprKind::IntegerLiteral:
				case EExprKind::FloatLiteral:
				case EExprKind::StringLiteral:
				case EExprKind::WStringLiteral:
				case EExprKind::BooleanLiteral:
				case EExprKind::NullptrLiteral:
				case EExprKind::CharacterLiteral:
				case EExprKind::This:
				case EExprKind::Identifier:
					return false;
				case EExprKind::Unary:
					{
						const auto& Unary = static_cast<const FUnaryExpr&>(Expression);
						return Unary.Operand && CanExpressionThrow(*Unary.Operand);
					}
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expression);
						if (Binary.Op == EBinaryOp::Divide || Binary.Op == EBinaryOp::Modulo)
						{
							return true;
						}
						return (Binary.Left && CanExpressionThrow(*Binary.Left)) ||
							(Binary.Right && CanExpressionThrow(*Binary.Right));
					}
				case EExprKind::Conditional:
					{
						const auto& Cond = static_cast<const FConditionalExpr&>(Expression);
						return (Cond.Condition && CanExpressionThrow(*Cond.Condition)) ||
							(Cond.ThenExpr && CanExpressionThrow(*Cond.ThenExpr)) ||
							(Cond.ElseExpr && CanExpressionThrow(*Cond.ElseExpr));
					}
				case EExprKind::Ref:
					{
						const auto& Ref = static_cast<const FRefExpr&>(Expression);
						return Ref.Operand && CanExpressionThrow(*Ref.Operand);
					}
				default:
					return true;
				}
			}

			void CheckLocalRead(const std::string& Name, const FFlowState& State, const FSourceLocation& Location)
			{
				if (!State.bReachable)
				{
					return;
				}
				const std::size_t LocalId = LookupTrackedLocal(Name);
				if (LocalId == InvalidLocalId)
				{
					return;
				}
				if (State.Vars[LocalId].bMayBeUnassigned)
				{
					ReportUnassignedRead(LocalId, Location);
				}
			}

			void CollectLambdaFreeIdentifiersInBlock(
				const FBlockStmt& Block,
				std::vector<std::unordered_set<std::string>>& ShadowStack,
				std::unordered_set<std::string>& OutFree) const
			{
				ShadowStack.emplace_back();
				for (const std::unique_ptr<FStmt>& Statement : Block.Statements)
				{
					if (Statement)
					{
						CollectLambdaFreeIdentifiersInStmt(*Statement, ShadowStack, OutFree);
					}
				}
				ShadowStack.pop_back();
			}

			void CollectLambdaFreeIdentifiersInStmt(
				const FStmt& Statement,
				std::vector<std::unordered_set<std::string>>& ShadowStack,
				std::unordered_set<std::string>& OutFree) const
			{
				switch (Statement.Kind)
				{
				case EStmtKind::Expr:
					{
						const auto& ExprStmt = static_cast<const FExprStmt&>(Statement);
						if (ExprStmt.Expression)
						{
							CollectLambdaFreeIdentifiersInExpr(*ExprStmt.Expression, ShadowStack, OutFree);
						}
						break;
					}
				case EStmtKind::Block:
					{
						CollectLambdaFreeIdentifiersInBlock(static_cast<const FBlockStmt&>(Statement), ShadowStack, OutFree);
						break;
					}
				case EStmtKind::VarDecl:
					{
						const auto& Decl = static_cast<const FVarDeclStmt&>(Statement);
						if (Decl.Initializer)
						{
							CollectLambdaFreeIdentifiersInExpr(*Decl.Initializer, ShadowStack, OutFree);
						}
						if (!ShadowStack.empty())
						{
							ShadowStack.back().insert(Decl.Name);
						}
						break;
					}
				case EStmtKind::VarDeclGroup:
					{
						const auto& Group = static_cast<const FVarDeclGroupStmt&>(Statement);
						for (const std::unique_ptr<FVarDeclStmt>& Decl : Group.Declarations)
						{
							if (Decl)
							{
								CollectLambdaFreeIdentifiersInStmt(*Decl, ShadowStack, OutFree);
							}
						}
						break;
					}
				case EStmtKind::Return:
					{
						const auto& ReturnStmt = static_cast<const FReturnStmt&>(Statement);
						if (ReturnStmt.Value)
						{
							CollectLambdaFreeIdentifiersInExpr(*ReturnStmt.Value, ShadowStack, OutFree);
						}
						break;
					}
				case EStmtKind::Throw:
					{
						const auto& ThrowStmt = static_cast<const FThrowStmt&>(Statement);
						if (ThrowStmt.Value)
						{
							CollectLambdaFreeIdentifiersInExpr(*ThrowStmt.Value, ShadowStack, OutFree);
						}
						break;
					}
				case EStmtKind::If:
					{
						const auto& IfStmt = static_cast<const FIfStmt&>(Statement);
						if (IfStmt.Condition)
						{
							CollectLambdaFreeIdentifiersInExpr(*IfStmt.Condition, ShadowStack, OutFree);
						}
						if (IfStmt.ThenBranch)
						{
							CollectLambdaFreeIdentifiersInBlock(*IfStmt.ThenBranch, ShadowStack, OutFree);
						}
						if (IfStmt.ElseBranch)
						{
							CollectLambdaFreeIdentifiersInBlock(*IfStmt.ElseBranch, ShadowStack, OutFree);
						}
						break;
					}
				case EStmtKind::While:
					{
						const auto& WhileStmt = static_cast<const FWhileStmt&>(Statement);
						if (WhileStmt.Condition)
						{
							CollectLambdaFreeIdentifiersInExpr(*WhileStmt.Condition, ShadowStack, OutFree);
						}
						if (WhileStmt.Body)
						{
							CollectLambdaFreeIdentifiersInBlock(*WhileStmt.Body, ShadowStack, OutFree);
						}
						break;
					}
				case EStmtKind::DoWhile:
					{
						const auto& DoWhileStmt = static_cast<const FDoWhileStmt&>(Statement);
						if (DoWhileStmt.Body)
						{
							CollectLambdaFreeIdentifiersInBlock(*DoWhileStmt.Body, ShadowStack, OutFree);
						}
						if (DoWhileStmt.Condition)
						{
							CollectLambdaFreeIdentifiersInExpr(*DoWhileStmt.Condition, ShadowStack, OutFree);
						}
						break;
					}
				case EStmtKind::For:
					{
						const auto& ForStmt = static_cast<const FForStmt&>(Statement);
						ShadowStack.emplace_back();
						if (ForStmt.Init)
						{
							CollectLambdaFreeIdentifiersInStmt(*ForStmt.Init, ShadowStack, OutFree);
						}
						for (const std::unique_ptr<FExpr>& Expr : ForStmt.InitExpressions)
						{
							if (Expr)
							{
								CollectLambdaFreeIdentifiersInExpr(*Expr, ShadowStack, OutFree);
							}
						}
						if (ForStmt.Condition)
						{
							CollectLambdaFreeIdentifiersInExpr(*ForStmt.Condition, ShadowStack, OutFree);
						}
						if (ForStmt.Body)
						{
							CollectLambdaFreeIdentifiersInBlock(*ForStmt.Body, ShadowStack, OutFree);
						}
						if (ForStmt.Step)
						{
							CollectLambdaFreeIdentifiersInExpr(*ForStmt.Step, ShadowStack, OutFree);
						}
						for (const std::unique_ptr<FExpr>& Expr : ForStmt.StepExpressions)
						{
							if (Expr)
							{
								CollectLambdaFreeIdentifiersInExpr(*Expr, ShadowStack, OutFree);
							}
						}
						ShadowStack.pop_back();
						break;
					}
				case EStmtKind::ForEach:
					{
						const auto& ForEachStmt = static_cast<const FForEachStmt&>(Statement);
						if (ForEachStmt.Collection)
						{
							CollectLambdaFreeIdentifiersInExpr(*ForEachStmt.Collection, ShadowStack, OutFree);
						}
						ShadowStack.emplace_back();
						ShadowStack.back().insert(ForEachStmt.ElementName);
						if (ForEachStmt.bHasKeyBinding)
						{
							ShadowStack.back().insert(ForEachStmt.KeyName);
						}
						if (ForEachStmt.Body)
						{
							CollectLambdaFreeIdentifiersInBlock(*ForEachStmt.Body, ShadowStack, OutFree);
						}
						ShadowStack.pop_back();
						break;
					}
				case EStmtKind::Switch:
					{
						const auto& SwitchStmt = static_cast<const FSwitchStmt&>(Statement);
						if (SwitchStmt.Discriminant)
						{
							CollectLambdaFreeIdentifiersInExpr(*SwitchStmt.Discriminant, ShadowStack, OutFree);
						}
						for (const FSwitchCase& Case : SwitchStmt.Cases)
						{
							for (const std::unique_ptr<FExpr>& Label : Case.Labels)
							{
								if (Label)
								{
									CollectLambdaFreeIdentifiersInExpr(*Label, ShadowStack, OutFree);
								}
							}
							if (Case.Body)
							{
								CollectLambdaFreeIdentifiersInBlock(*Case.Body, ShadowStack, OutFree);
							}
						}
						break;
					}
				case EStmtKind::Try:
					{
						const auto& TryStmt = static_cast<const FTryStmt&>(Statement);
						if (TryStmt.TryBlock)
						{
							CollectLambdaFreeIdentifiersInBlock(*TryStmt.TryBlock, ShadowStack, OutFree);
						}
						for (const FCatchClause& Clause : TryStmt.Catches)
						{
							ShadowStack.emplace_back();
							if (!Clause.Name.empty())
							{
								ShadowStack.back().insert(Clause.Name);
							}
							if (Clause.Body)
							{
								CollectLambdaFreeIdentifiersInBlock(*Clause.Body, ShadowStack, OutFree);
							}
							ShadowStack.pop_back();
						}
						if (TryStmt.FinallyBlock)
						{
							CollectLambdaFreeIdentifiersInBlock(*TryStmt.FinallyBlock, ShadowStack, OutFree);
						}
						break;
					}
				default:
					{
						break;
					}
				}
			}

			bool IsShadowedInLambda(
				const std::string& Name,
				const std::vector<std::unordered_set<std::string>>& ShadowStack) const
			{
				for (const auto& Scope : ShadowStack)
				{
					if (Scope.find(Name) != Scope.end())
					{
						return true;
					}
				}
				return false;
			}

			void CollectLambdaFreeIdentifiersInExpr(
				const FExpr& Expression,
				std::vector<std::unordered_set<std::string>>& ShadowStack,
				std::unordered_set<std::string>& OutFree) const
			{
				switch (Expression.Kind)
				{
				case EExprKind::Identifier:
					{
						const std::string& Name = static_cast<const FIdentifierExpr&>(Expression).Name;
						if (!IsShadowedInLambda(Name, ShadowStack))
						{
							OutFree.insert(Name);
						}
						break;
					}
				case EExprKind::Unary:
					{
						const auto& Unary = static_cast<const FUnaryExpr&>(Expression);
						if (Unary.Operand)
						{
							CollectLambdaFreeIdentifiersInExpr(*Unary.Operand, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expression);
						if (Binary.Left)
						{
							CollectLambdaFreeIdentifiersInExpr(*Binary.Left, ShadowStack, OutFree);
						}
						if (Binary.Right)
						{
							CollectLambdaFreeIdentifiersInExpr(*Binary.Right, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::Assign:
					{
						const auto& Assign = static_cast<const FAssignExpr&>(Expression);
						if (Assign.Target)
						{
							CollectLambdaFreeIdentifiersInExpr(*Assign.Target, ShadowStack, OutFree);
						}
						if (Assign.Value)
						{
							CollectLambdaFreeIdentifiersInExpr(*Assign.Value, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::Call:
					{
						const auto& Call = static_cast<const FCallExpr&>(Expression);
						if (Call.CalleeExpr)
						{
							CollectLambdaFreeIdentifiersInExpr(*Call.CalleeExpr, ShadowStack, OutFree);
						}
						else if (!Call.Callee.empty() && !IsShadowedInLambda(Call.Callee, ShadowStack))
						{
							OutFree.insert(Call.Callee);
						}
						for (const FExpr* Arg : Call.GetArguments())
						{
							if (Arg)
							{
								CollectLambdaFreeIdentifiersInExpr(*Arg, ShadowStack, OutFree);
							}
						}
						break;
					}
				case EExprKind::MemberAccess:
					{
						const auto& Member = static_cast<const FMemberAccessExpr&>(Expression);
						if (Member.Object)
						{
							CollectLambdaFreeIdentifiersInExpr(*Member.Object, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::MethodCall:
					{
						const auto& Call = static_cast<const FMethodCallExpr&>(Expression);
						if (Call.Object)
						{
							CollectLambdaFreeIdentifiersInExpr(*Call.Object, ShadowStack, OutFree);
						}
						for (const FExpr* Arg : Call.GetArguments())
						{
							if (Arg)
							{
								CollectLambdaFreeIdentifiersInExpr(*Arg, ShadowStack, OutFree);
							}
						}
						break;
					}
				case EExprKind::IndexAccess:
					{
						const auto& Index = static_cast<const FIndexAccessExpr&>(Expression);
						if (Index.Object)
						{
							CollectLambdaFreeIdentifiersInExpr(*Index.Object, ShadowStack, OutFree);
						}
						if (Index.Index)
						{
							CollectLambdaFreeIdentifiersInExpr(*Index.Index, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::ArrayInit:
					{
						const auto& Init = static_cast<const FArrayInitExpr&>(Expression);
						for (const std::unique_ptr<FExpr>& Elem : Init.Elements)
						{
							if (Elem)
							{
								CollectLambdaFreeIdentifiersInExpr(*Elem, ShadowStack, OutFree);
							}
						}
						break;
					}
				case EExprKind::MapInit:
					{
						const auto& Init = static_cast<const FMapInitExpr&>(Expression);
						for (const FMapInitEntry& Entry : Init.Entries)
						{
							if (Entry.Key)
							{
								CollectLambdaFreeIdentifiersInExpr(*Entry.Key, ShadowStack, OutFree);
							}
							if (Entry.Value)
							{
								CollectLambdaFreeIdentifiersInExpr(*Entry.Value, ShadowStack, OutFree);
							}
						}
						break;
					}
				case EExprKind::Conditional:
					{
						const auto& Cond = static_cast<const FConditionalExpr&>(Expression);
						if (Cond.Condition)
						{
							CollectLambdaFreeIdentifiersInExpr(*Cond.Condition, ShadowStack, OutFree);
						}
						if (Cond.ThenExpr)
						{
							CollectLambdaFreeIdentifiersInExpr(*Cond.ThenExpr, ShadowStack, OutFree);
						}
						if (Cond.ElseExpr)
						{
							CollectLambdaFreeIdentifiersInExpr(*Cond.ElseExpr, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::Ref:
					{
						const auto& Ref = static_cast<const FRefExpr&>(Expression);
						if (Ref.Operand)
						{
							CollectLambdaFreeIdentifiersInExpr(*Ref.Operand, ShadowStack, OutFree);
						}
						break;
					}
				case EExprKind::Lambda:
					{
						const auto& Nested = static_cast<const FLambdaExpr&>(Expression);
						for (const FLambdaCapture& Capture : Nested.Captures)
						{
							if (Capture.Initializer)
							{
								CollectLambdaFreeIdentifiersInExpr(*Capture.Initializer, ShadowStack, OutFree);
							}
							else if (!IsShadowedInLambda(Capture.Name, ShadowStack))
							{
								OutFree.insert(Capture.Name);
							}
						}
						if (Nested.CaptureKind != ELambdaCaptureKind::None && Nested.Body)
						{
							ShadowStack.emplace_back();
							for (const FFunctionParam& Param : Nested.Parameters)
							{
								ShadowStack.back().insert(Param.Name);
							}
							for (const FLambdaCapture& Capture : Nested.Captures)
							{
								ShadowStack.back().insert(Capture.Name);
							}
							CollectLambdaFreeIdentifiersInBlock(*Nested.Body, ShadowStack, OutFree);
							ShadowStack.pop_back();
						}
						break;
					}
				default:
					{
						break;
					}
				}
			}

			FBoolFlowState VisitBoolExpr(const FExpr& Expression, const FFlowState& Entry)
			{
				if (!Entry.bReachable)
				{
					return {Entry, Entry};
				}
				switch (Expression.Kind)
				{
				case EExprKind::BooleanLiteral:
					{
						const bool bValue = static_cast<const FBooleanLiteralExpr&>(Expression).Value;
						return bValue
							? FBoolFlowState{Entry, FFlowState::Unreachable(TrackedDecls.size())}
							: FBoolFlowState{FFlowState::Unreachable(TrackedDecls.size()), Entry};
					}
				case EExprKind::Unary:
					{
						const auto& Unary = static_cast<const FUnaryExpr&>(Expression);
						if (Unary.Op == EUnaryOp::Not && Unary.Operand)
						{
							const FBoolFlowState Inner = VisitBoolExpr(*Unary.Operand, Entry);
							return {Inner.WhenFalse, Inner.WhenTrue};
						}
						break;
					}
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expression);
						if (Binary.Op == EBinaryOp::LogicalAnd && Binary.Left && Binary.Right)
						{
							const FBoolFlowState Left = VisitBoolExpr(*Binary.Left, Entry);
							const FBoolFlowState Right = VisitBoolExpr(*Binary.Right, Left.WhenTrue);
							return {Right.WhenTrue, JoinStates(Left.WhenFalse, Right.WhenFalse)};
						}
						if (Binary.Op == EBinaryOp::LogicalOr && Binary.Left && Binary.Right)
						{
							const FBoolFlowState Left = VisitBoolExpr(*Binary.Left, Entry);
							const FBoolFlowState Right = VisitBoolExpr(*Binary.Right, Left.WhenFalse);
							return {JoinStates(Left.WhenTrue, Right.WhenTrue), Right.WhenFalse};
						}
						break;
					}
				case EExprKind::Conditional:
					{
						const auto& Cond = static_cast<const FConditionalExpr&>(Expression);
						if (Cond.Condition && Cond.ThenExpr && Cond.ElseExpr)
						{
							const FBoolFlowState CondState = VisitBoolExpr(*Cond.Condition, Entry);
							const FBoolFlowState ThenState = VisitBoolExpr(*Cond.ThenExpr, CondState.WhenTrue);
							const FBoolFlowState ElseState = VisitBoolExpr(*Cond.ElseExpr, CondState.WhenFalse);
							return {
								JoinStates(ThenState.WhenTrue, ElseState.WhenTrue),
								JoinStates(ThenState.WhenFalse, ElseState.WhenFalse),
							};
						}
						break;
					}
				default:
					{
						break;
					}
				}

				const FFlowState After = VisitExpr(Expression, Entry);
				if (After.bReachable && Callbacks.TryEvaluateConstantBool)
				{
					if (const std::optional<bool> Constant = Callbacks.TryEvaluateConstantBool(Expression))
					{
						return *Constant
							? FBoolFlowState{After, FFlowState::Unreachable(TrackedDecls.size())}
							: FBoolFlowState{FFlowState::Unreachable(TrackedDecls.size()), After};
					}
				}
				return {After, After};
			}

			FFlowState VisitExpr(const FExpr& Expression, const FFlowState& Entry)
			{
				CheckAnalysisCancellation();
				if (!Entry.bReachable)
				{
					return Entry;
				}
				FFlowState State = Entry;
				switch (Expression.Kind)
				{
				case EExprKind::Identifier:
					{
						const auto& Identifier = static_cast<const FIdentifierExpr&>(Expression);
						CheckLocalRead(Identifier.Name, State, Identifier.Location);
						return State;
					}
				case EExprKind::Unary:
					{
						const auto& Unary = static_cast<const FUnaryExpr&>(Expression);
						if (Unary.Operand)
						{
							State = VisitExpr(*Unary.Operand, State);
						}
						return State;
					}
				case EExprKind::Binary:
					{
						const auto& Binary = static_cast<const FBinaryExpr&>(Expression);
						if (Binary.Op == EBinaryOp::LogicalAnd || Binary.Op == EBinaryOp::LogicalOr)
						{
							const FBoolFlowState BoolState = VisitBoolExpr(Expression, State);
							return JoinStates(BoolState.WhenTrue, BoolState.WhenFalse);
						}
						if (Binary.Left)
						{
							State = VisitExpr(*Binary.Left, State);
						}
						if (Binary.Right)
						{
							State = VisitExpr(*Binary.Right, State);
						}
						if (Binary.Op == EBinaryOp::Divide || Binary.Op == EBinaryOp::Modulo)
						{
							RecordPotentialThrow(State);
						}
						return State;
					}
				case EExprKind::Conditional:
					{
						const auto& Cond = static_cast<const FConditionalExpr&>(Expression);
						if (!Cond.Condition)
						{
							return State;
						}
						const FBoolFlowState CondState = VisitBoolExpr(*Cond.Condition, State);
						const FFlowState ThenOut = Cond.ThenExpr
							? VisitExpr(*Cond.ThenExpr, CondState.WhenTrue)
							: CondState.WhenTrue;
						const FFlowState ElseOut = Cond.ElseExpr
							? VisitExpr(*Cond.ElseExpr, CondState.WhenFalse)
							: CondState.WhenFalse;
						return JoinStates(ThenOut, ElseOut);
					}
				case EExprKind::Assign:
					{
						const auto& Assign = static_cast<const FAssignExpr&>(Expression);
						const bool bSimpleAssign = !Assign.bIsCompound && !Assign.bFromPrefixIncDec && !Assign.bFromPostfixIncDec;
						if (bSimpleAssign && Assign.Target && Assign.Target->Kind == EExprKind::Identifier)
						{
							const std::string& TargetName =
								static_cast<const FIdentifierExpr&>(*Assign.Target).Name;
							const std::size_t LocalId = LookupTrackedLocal(TargetName);
							if (LocalId != InvalidLocalId)
							{
								if (Assign.Value)
								{
									State = VisitExpr(*Assign.Value, State);
								}
								if (State.bReachable)
								{
									const FVarState& Before = State.Vars[LocalId];
									ELocalAssignmentKind Kind = ELocalAssignmentKind::Overwrite;
									if (Before.bMayBeUnassigned && !Before.bMayBeAssigned)
									{
										Kind = ELocalAssignmentKind::FirstInit;
									}
									else if (Before.bMayBeUnassigned && Before.bMayBeAssigned)
									{
										Kind = ELocalAssignmentKind::Conditional;
									}
									if (bEmitDiagnostics)
									{
										auto It = Result.AssignmentKinds.find(&Assign);
										if (It == Result.AssignmentKinds.end())
										{
											Result.AssignmentKinds.emplace(&Assign, Kind);
										}
										else if (It->second != Kind)
										{
											It->second = ELocalAssignmentKind::Conditional;
										}
										if (Result.AssignmentKinds[&Assign] == ELocalAssignmentKind::Conditional &&
											TrackedNeedsInitFlag[LocalId])
										{
											Result.VariablesNeedingInitFlag.insert(TrackedDecls[LocalId]);
										}
									}
									if (TrackedNeedsInitFlag[LocalId])
									{
										// Struct copy-init or operator= can throw before the
										// slot becomes initialized.
										RecordPotentialThrow(State);
									}
									State.Vars[LocalId].bMayBeUnassigned = false;
									State.Vars[LocalId].bMayBeAssigned = true;
								}
								return State;
							}
						}
						if (Assign.Target)
						{
							State = VisitExpr(*Assign.Target, State);
						}
						if (Assign.Value)
						{
							State = VisitExpr(*Assign.Value, State);
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::Call:
					{
						const auto& Call = static_cast<const FCallExpr&>(Expression);
						if (Call.CalleeExpr)
						{
							State = VisitExpr(*Call.CalleeExpr, State);
						}
						else if (!Call.Callee.empty())
						{
							CheckLocalRead(Call.Callee, State, Call.Location);
						}
						for (const FExpr* Arg : Call.GetArguments())
						{
							if (Arg)
							{
								State = VisitExpr(*Arg, State);
							}
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::MemberAccess:
					{
						const auto& Member = static_cast<const FMemberAccessExpr&>(Expression);
						if (Member.Object)
						{
							State = VisitExpr(*Member.Object, State);
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::MethodCall:
					{
						const auto& Call = static_cast<const FMethodCallExpr&>(Expression);
						if (Call.Object)
						{
							State = VisitExpr(*Call.Object, State);
						}
						for (const FExpr* Arg : Call.GetArguments())
						{
							if (Arg)
							{
								State = VisitExpr(*Arg, State);
							}
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::IndexAccess:
					{
						const auto& Index = static_cast<const FIndexAccessExpr&>(Expression);
						if (Index.Object)
						{
							State = VisitExpr(*Index.Object, State);
						}
						if (Index.Index)
						{
							State = VisitExpr(*Index.Index, State);
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::ArrayInit:
					{
						const auto& Init = static_cast<const FArrayInitExpr&>(Expression);
						for (const std::unique_ptr<FExpr>& Elem : Init.Elements)
						{
							if (Elem)
							{
								State = VisitExpr(*Elem, State);
							}
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::MapInit:
					{
						const auto& Init = static_cast<const FMapInitExpr&>(Expression);
						for (const FMapInitEntry& Entry : Init.Entries)
						{
							if (Entry.Key)
							{
								State = VisitExpr(*Entry.Key, State);
							}
							if (Entry.Value)
							{
								State = VisitExpr(*Entry.Value, State);
							}
						}
						RecordPotentialThrow(State);
						return State;
					}
				case EExprKind::Ref:
					{
						const auto& Ref = static_cast<const FRefExpr&>(Expression);
						if (Ref.Operand)
						{
							State = VisitExpr(*Ref.Operand, State);
						}
						return State;
					}
				case EExprKind::Lambda:
					{
						const auto& Lambda = static_cast<const FLambdaExpr&>(Expression);
						std::unordered_set<std::string> ExplicitCaptureNames;
						for (const FLambdaCapture& Capture : Lambda.Captures)
						{
							ExplicitCaptureNames.insert(Capture.Name);
							if (Capture.Initializer)
							{
								State = VisitExpr(*Capture.Initializer, State);
							}
							else
							{
								CheckLocalRead(Capture.Name, State, Capture.Location);
							}
						}
						if ((Lambda.CaptureKind == ELambdaCaptureKind::Implicit ||
							Lambda.CaptureKind == ELambdaCaptureKind::Reference) &&
							Lambda.Body)
						{
							std::vector<std::unordered_set<std::string>> ShadowStack(1);
							for (const FFunctionParam& Param : Lambda.Parameters)
							{
								ShadowStack.back().insert(Param.Name);
							}
							for (const std::string& Name : ExplicitCaptureNames)
							{
								ShadowStack.back().insert(Name);
							}
							std::unordered_set<std::string> FreeNames;
							CollectLambdaFreeIdentifiersInBlock(*Lambda.Body, ShadowStack, FreeNames);
							for (const std::string& FreeName : FreeNames)
							{
								CheckLocalRead(FreeName, State, Lambda.Location);
							}
						}
						RecordPotentialThrow(State);
						return State;
					}
				default:
					{
						return State;
					}
				}
			}

			FFlowState VisitBlock(const FBlockStmt& Block, const FFlowState& Entry, const bool bPushScope)
			{
				if (bPushScope)
				{
					PushScope();
				}
				FFlowState State = Entry;
				for (const std::unique_ptr<FStmt>& Statement : Block.Statements)
				{
					if (Statement)
					{
						State = VisitStatement(*Statement, State);
					}
				}
				if (bPushScope)
				{
					PopScope();
				}
				return State;
			}

			FFlowState VisitStatement(const FStmt& Statement, const FFlowState& Entry)
			{
				CheckAnalysisCancellation();
				FFlowState State = Entry;
				switch (Statement.Kind)
				{
				case EStmtKind::Expr:
					{
						const auto& ExprStmt = static_cast<const FExprStmt&>(Statement);
						if (ExprStmt.Expression)
						{
							State = VisitExpr(*ExprStmt.Expression, State);
						}
						return State;
					}
				case EStmtKind::Block:
					{
						return VisitBlock(static_cast<const FBlockStmt&>(Statement), State, true);
					}
				case EStmtKind::VarDeclGroup:
					{
						const auto& Group = static_cast<const FVarDeclGroupStmt&>(Statement);
						for (const std::unique_ptr<FVarDeclStmt>& Decl : Group.Declarations)
						{
							if (Decl)
							{
								State = VisitStatement(*Decl, State);
							}
						}
						return State;
					}
				case EStmtKind::VarDecl:
					{
						const auto& Decl = static_cast<const FVarDeclStmt&>(Statement);
						if (Decl.Initializer)
						{
							State = VisitExpr(*Decl.Initializer, State);
							if (CanExpressionThrow(*Decl.Initializer))
							{
								RecordPotentialThrow(State);
							}
						}
						const auto TrackedIt = DeclToId.find(&Decl);
						if (TrackedIt != DeclToId.end())
						{
							const std::size_t LocalId = TrackedIt->second;
							if (!ScopeStack.empty())
							{
								ScopeStack.back().Names[Decl.Name] = LocalId;
								if (Callbacks.BindLocalShadow)
								{
									Callbacks.BindLocalShadow(Decl.Name);
								}
							}
							if (State.bReachable)
							{
								State.Vars[LocalId].bMayBeUnassigned = true;
								State.Vars[LocalId].bMayBeAssigned = false;
							}
						}
						else
						{
							BindShadowName(Decl.Name);
							if (Decl.bIsConst && Decl.Initializer && Callbacks.RegisterLocalConstant)
							{
								Callbacks.RegisterLocalConstant(Decl);
							}
						}
						return State;
					}
				case EStmtKind::TypeAlias:
					{
						return State;
					}
				case EStmtKind::Return:
					{
						const auto& ReturnStmt = static_cast<const FReturnStmt&>(Statement);
						if (ReturnStmt.Value)
						{
							State = VisitExpr(*ReturnStmt.Value, State);
						}
						if (State.bReachable)
						{
							for (FTryFrame& Frame : TryFrames)
							{
								MergeInto(Frame.ReturnState, State);
							}
						}
						return FFlowState::Unreachable(TrackedDecls.size());
					}
				case EStmtKind::Throw:
					{
						const auto& ThrowStmt = static_cast<const FThrowStmt&>(Statement);
						if (ThrowStmt.Value)
						{
							State = VisitExpr(*ThrowStmt.Value, State);
						}
						RecordPotentialThrow(State);
						return FFlowState::Unreachable(TrackedDecls.size());
					}
				case EStmtKind::If:
					{
						const auto& IfStmt = static_cast<const FIfStmt&>(Statement);
						if (IfStmt.bConstexpr && IfStmt.Condition && Callbacks.TryEvaluateConstantBool)
						{
							if (const std::optional<bool> Selected = Callbacks.TryEvaluateConstantBool(*IfStmt.Condition))
							{
								const FBlockStmt* Branch = *Selected ? IfStmt.ThenBranch.get() : IfStmt.ElseBranch.get();
								return Branch ? VisitBlock(*Branch, State, true) : State;
							}
						}
						if (!IfStmt.Condition)
						{
							return State;
						}
						const FBoolFlowState Cond = VisitBoolExpr(*IfStmt.Condition, State);
						const FFlowState ThenOut = IfStmt.ThenBranch
							? VisitBlock(*IfStmt.ThenBranch, Cond.WhenTrue, true)
							: Cond.WhenTrue;
						const FFlowState ElseOut = IfStmt.ElseBranch
							? VisitBlock(*IfStmt.ElseBranch, Cond.WhenFalse, true)
							: Cond.WhenFalse;
						return JoinStates(ThenOut, ElseOut);
					}
				case EStmtKind::While:
					{
						const auto& WhileStmt = static_cast<const FWhileStmt&>(Statement);
						FFlowState HeaderState = State;
						FFlowState ExitState = FFlowState::Unreachable(TrackedDecls.size());
						const bool bSavedEmit = bEmitDiagnostics;
						bEmitDiagnostics = false;
						for (std::size_t Iteration = 0; Iteration < MaxFixedPointIterations; ++Iteration)
						{
							CheckAnalysisCancellation();
							const FBoolFlowState Cond = WhileStmt.Condition
								? VisitBoolExpr(*WhileStmt.Condition, HeaderState)
								: FBoolFlowState{HeaderState, FFlowState::Unreachable(TrackedDecls.size())};
							MergeInto(ExitState, Cond.WhenFalse);
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							const FFlowState BodyOut = WhileStmt.Body
								? VisitBlock(*WhileStmt.Body, Cond.WhenTrue, true)
								: Cond.WhenTrue;
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
							const FFlowState BackEdge = JoinStates(BodyOut, LoopFrame.ContinueState);
							if (!MergeInto(HeaderState, BackEdge))
							{
								break;
							}
						}
						bEmitDiagnostics = bSavedEmit;
						if (bEmitDiagnostics)
						{
							const FBoolFlowState Cond = WhileStmt.Condition
								? VisitBoolExpr(*WhileStmt.Condition, HeaderState)
								: FBoolFlowState{HeaderState, FFlowState::Unreachable(TrackedDecls.size())};
							MergeInto(ExitState, Cond.WhenFalse);
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							if (WhileStmt.Body)
							{
								(void)VisitBlock(*WhileStmt.Body, Cond.WhenTrue, true);
							}
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
						}
						return ExitState;
					}
				case EStmtKind::DoWhile:
					{
						const auto& DoWhileStmt = static_cast<const FDoWhileStmt&>(Statement);
						FFlowState HeaderState = State;
						FFlowState ExitState = FFlowState::Unreachable(TrackedDecls.size());
						const bool bSavedEmit = bEmitDiagnostics;
						bEmitDiagnostics = false;
						for (std::size_t Iteration = 0; Iteration < MaxFixedPointIterations; ++Iteration)
						{
							CheckAnalysisCancellation();
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							const FFlowState BodyOut = DoWhileStmt.Body
								? VisitBlock(*DoWhileStmt.Body, HeaderState, true)
								: HeaderState;
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
							const FFlowState CondIn = JoinStates(BodyOut, LoopFrame.ContinueState);
							const FBoolFlowState Cond = DoWhileStmt.Condition
								? VisitBoolExpr(*DoWhileStmt.Condition, CondIn)
								: FBoolFlowState{CondIn, FFlowState::Unreachable(TrackedDecls.size())};
							MergeInto(ExitState, Cond.WhenFalse);
							if (!MergeInto(HeaderState, Cond.WhenTrue))
							{
								break;
							}
						}
						bEmitDiagnostics = bSavedEmit;
						if (bEmitDiagnostics)
						{
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							const FFlowState BodyOut = DoWhileStmt.Body
								? VisitBlock(*DoWhileStmt.Body, HeaderState, true)
								: HeaderState;
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
							const FFlowState CondIn = JoinStates(BodyOut, LoopFrame.ContinueState);
							const FBoolFlowState Cond = DoWhileStmt.Condition
								? VisitBoolExpr(*DoWhileStmt.Condition, CondIn)
								: FBoolFlowState{CondIn, FFlowState::Unreachable(TrackedDecls.size())};
							MergeInto(ExitState, Cond.WhenFalse);
						}
						return ExitState;
					}
				case EStmtKind::For:
					{
						const auto& ForStmt = static_cast<const FForStmt&>(Statement);
						PushScope();
						if (ForStmt.Init)
						{
							State = VisitStatement(*ForStmt.Init, State);
						}
						for (const std::unique_ptr<FExpr>& InitExpr : ForStmt.InitExpressions)
						{
							if (InitExpr)
							{
								State = VisitExpr(*InitExpr, State);
							}
						}
						FFlowState HeaderState = State;
						FFlowState ExitState = FFlowState::Unreachable(TrackedDecls.size());
						const bool bSavedEmit = bEmitDiagnostics;
						bEmitDiagnostics = false;
						for (std::size_t Iteration = 0; Iteration < MaxFixedPointIterations; ++Iteration)
						{
							CheckAnalysisCancellation();
							const FBoolFlowState Cond = ForStmt.Condition
								? VisitBoolExpr(*ForStmt.Condition, HeaderState)
								: FBoolFlowState{HeaderState, FFlowState::Unreachable(TrackedDecls.size())};
							MergeInto(ExitState, Cond.WhenFalse);
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							const FFlowState BodyOut = ForStmt.Body
								? VisitBlock(*ForStmt.Body, Cond.WhenTrue, true)
								: Cond.WhenTrue;
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
							FFlowState StepState = JoinStates(BodyOut, LoopFrame.ContinueState);
							if (ForStmt.Step)
							{
								StepState = VisitExpr(*ForStmt.Step, StepState);
							}
							for (const std::unique_ptr<FExpr>& StepExpr : ForStmt.StepExpressions)
							{
								if (StepExpr)
								{
									StepState = VisitExpr(*StepExpr, StepState);
								}
							}
							if (!MergeInto(HeaderState, StepState))
							{
								break;
							}
						}
						bEmitDiagnostics = bSavedEmit;
						if (bEmitDiagnostics)
						{
							const FBoolFlowState Cond = ForStmt.Condition
								? VisitBoolExpr(*ForStmt.Condition, HeaderState)
								: FBoolFlowState{HeaderState, FFlowState::Unreachable(TrackedDecls.size())};
							MergeInto(ExitState, Cond.WhenFalse);
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							const FFlowState BodyOut = ForStmt.Body
								? VisitBlock(*ForStmt.Body, Cond.WhenTrue, true)
								: Cond.WhenTrue;
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
							FFlowState StepState = JoinStates(BodyOut, LoopFrame.ContinueState);
							if (ForStmt.Step)
							{
								StepState = VisitExpr(*ForStmt.Step, StepState);
							}
							for (const std::unique_ptr<FExpr>& StepExpr : ForStmt.StepExpressions)
							{
								if (StepExpr)
								{
									StepState = VisitExpr(*StepExpr, StepState);
								}
							}
						}
						PopScope();
						return ExitState;
					}
				case EStmtKind::ForEach:
					{
						const auto& ForEachStmt = static_cast<const FForEachStmt&>(Statement);
						if (ForEachStmt.Collection)
						{
							State = VisitExpr(*ForEachStmt.Collection, State);
						}
						PushScope();
						BindShadowName(ForEachStmt.ElementName);
						if (ForEachStmt.bHasKeyBinding)
						{
							BindShadowName(ForEachStmt.KeyName);
						}
						FFlowState HeaderState = State;
						FFlowState ExitState = State;
						const bool bSavedEmit = bEmitDiagnostics;
						bEmitDiagnostics = false;
						for (std::size_t Iteration = 0; Iteration < MaxFixedPointIterations; ++Iteration)
						{
							CheckAnalysisCancellation();
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							const FFlowState BodyOut = ForEachStmt.Body
								? VisitBlock(*ForEachStmt.Body, HeaderState, true)
								: HeaderState;
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
							const FFlowState BackEdge = JoinStates(BodyOut, LoopFrame.ContinueState);
							if (!MergeInto(HeaderState, BackEdge))
							{
								break;
							}
						}
						bEmitDiagnostics = bSavedEmit;
						if (bEmitDiagnostics)
						{
							LoopFrames.push_back({false, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
							if (ForEachStmt.Body)
							{
								(void)VisitBlock(*ForEachStmt.Body, HeaderState, true);
							}
							const FLoopFrame LoopFrame = std::move(LoopFrames.back());
							LoopFrames.pop_back();
							MergeInto(ExitState, LoopFrame.BreakState);
						}
						MergeInto(ExitState, HeaderState);
						PopScope();
						return ExitState;
					}
				case EStmtKind::Switch:
					{
						const auto& SwitchStmt = static_cast<const FSwitchStmt&>(Statement);
						if (SwitchStmt.Discriminant)
						{
							State = VisitExpr(*SwitchStmt.Discriminant, State);
						}
						const bool bExhaustive =
							Callbacks.IsExhaustiveSwitch && Callbacks.IsExhaustiveSwitch(SwitchStmt);
						FFlowState ExitState = bExhaustive
							? FFlowState::Unreachable(TrackedDecls.size())
							: State;
						LoopFrames.push_back({true, FFlowState::Unreachable(TrackedDecls.size()), FFlowState::Unreachable(TrackedDecls.size())});
						FFlowState FallthroughState = FFlowState::Unreachable(TrackedDecls.size());
						for (const FSwitchCase& Case : SwitchStmt.Cases)
						{
							FFlowState CaseState = JoinStates(State, FallthroughState);
							FallthroughState = FFlowState::Unreachable(TrackedDecls.size());
							bool bEndsWithFallthrough = false;
							if (Case.Body)
							{
								const auto& BodyStmts = Case.Body->Statements;
								if (!BodyStmts.empty() && BodyStmts.back() &&
									BodyStmts.back()->Kind == EStmtKind::Fallthrough)
								{
									bEndsWithFallthrough = true;
								}
								PushScope();
								const std::size_t Count = bEndsWithFallthrough
									? BodyStmts.size() - 1
									: BodyStmts.size();
								for (std::size_t Index = 0; Index < Count; ++Index)
								{
									if (BodyStmts[Index])
									{
										CaseState = VisitStatement(*BodyStmts[Index], CaseState);
									}
								}
								PopScope();
							}
							if (bEndsWithFallthrough)
							{
								FallthroughState = CaseState;
							}
							else
							{
								MergeInto(ExitState, CaseState);
							}
						}
						const FLoopFrame SwitchFrame = std::move(LoopFrames.back());
						LoopFrames.pop_back();
						MergeInto(ExitState, SwitchFrame.BreakState);
						return ExitState;
					}
				case EStmtKind::Break:
					{
						if (State.bReachable && !LoopFrames.empty())
						{
							if (!TryFrames.empty() && TryFrames.back().bInterceptBreakContinue &&
								LoopFrames.size() <= TryFrames.back().LoopDepth)
							{
								MergeInto(TryFrames.back().InterceptedBreakState, State);
							}
							else
							{
								MergeInto(LoopFrames.back().BreakState, State);
							}
						}
						return FFlowState::Unreachable(TrackedDecls.size());
					}
				case EStmtKind::Continue:
					{
						if (State.bReachable)
						{
							std::size_t TargetIndex = LoopFrames.size();
							for (std::size_t Index = LoopFrames.size(); Index > 0; --Index)
							{
								if (!LoopFrames[Index - 1].bSwitch)
								{
									TargetIndex = Index - 1;
									break;
								}
							}
							if (TargetIndex < LoopFrames.size())
							{
								if (!TryFrames.empty() && TryFrames.back().bInterceptBreakContinue &&
									TargetIndex < TryFrames.back().LoopDepth)
								{
									MergeInto(TryFrames.back().InterceptedContinueState, State);
								}
								else
								{
									MergeInto(LoopFrames[TargetIndex].ContinueState, State);
								}
							}
						}
						return FFlowState::Unreachable(TrackedDecls.size());
					}
				case EStmtKind::Fallthrough:
					{
						return State;
					}
				case EStmtKind::Label:
					{
						const auto& LabelStmt = static_cast<const FLabelStmt&>(Statement);
						const auto It = LabelStates.find(LabelStmt.Name);
						if (It != LabelStates.end())
						{
							State = JoinStates(State, It->second);
						}
						return State;
					}
				case EStmtKind::Goto:
					{
						const auto& GotoStmt = static_cast<const FGotoStmt&>(Statement);
						if (State.bReachable)
						{
							auto& EntryState = LabelStates[GotoStmt.Name];
							if (EntryState.Vars.empty())
							{
								EntryState = FFlowState::Unreachable(TrackedDecls.size());
							}
							if (MergeInto(EntryState, State))
							{
								bLabelsChanged = true;
							}
						}
						return FFlowState::Unreachable(TrackedDecls.size());
					}
				case EStmtKind::Try:
					{
						const auto& TryStmt = static_cast<const FTryStmt&>(Statement);
						const bool bHasFinally = TryStmt.FinallyBlock != nullptr;
						FTryFrame Frame;
						Frame.ThrowState = FFlowState::Unreachable(TrackedDecls.size());
						Frame.ReturnState = FFlowState::Unreachable(TrackedDecls.size());
						Frame.bInterceptBreakContinue = bHasFinally;
						Frame.LoopDepth = LoopFrames.size();
						Frame.InterceptedBreakState = FFlowState::Unreachable(TrackedDecls.size());
						Frame.InterceptedContinueState = FFlowState::Unreachable(TrackedDecls.size());
						TryFrames.push_back(std::move(Frame));

						const FFlowState TryNormalOut = TryStmt.TryBlock
							? VisitBlock(*TryStmt.TryBlock, State, true)
							: State;
						const FFlowState TryThrowState = TryFrames.back().ThrowState;
						const FFlowState TryReturnState = TryFrames.back().ReturnState;
						const FFlowState TryBreakState = TryFrames.back().InterceptedBreakState;
						const FFlowState TryContinueState = TryFrames.back().InterceptedContinueState;
						TryFrames.pop_back();

						// Exceptions thrown inside catch clauses propagate to enclosing try
						// frames (and still pass through this try's finally block).
						FTryFrame CatchFrame;
						CatchFrame.ThrowState = FFlowState::Unreachable(TrackedDecls.size());
						CatchFrame.ReturnState = TryReturnState;
						CatchFrame.bInterceptBreakContinue = bHasFinally;
						CatchFrame.LoopDepth = LoopFrames.size();
						CatchFrame.InterceptedBreakState = TryBreakState;
						CatchFrame.InterceptedContinueState = TryContinueState;
						if (bHasFinally)
						{
							TryFrames.push_back(std::move(CatchFrame));
						}

						FFlowState NormalAfterCatch = TryNormalOut;
						bool bHasCatchAll = false;
						for (const FCatchClause& Clause : TryStmt.Catches)
						{
							if (Clause.bCatchAll)
							{
								bHasCatchAll = true;
							}
							PushScope();
							if (!Clause.Name.empty())
							{
								BindShadowName(Clause.Name);
							}
							const FFlowState CatchOut = Clause.Body
								? VisitBlock(*Clause.Body, TryThrowState, false)
								: TryThrowState;
							PopScope();
							MergeInto(NormalAfterCatch, CatchOut);
						}

						FFlowState UncaughtThrow = bHasCatchAll
							? FFlowState::Unreachable(TrackedDecls.size())
							: TryThrowState;
						FFlowState AllReturnState = TryReturnState;
						FFlowState AllBreakState = TryBreakState;
						FFlowState AllContinueState = TryContinueState;
						if (bHasFinally)
						{
							MergeInto(UncaughtThrow, TryFrames.back().ThrowState);
							AllReturnState = TryFrames.back().ReturnState;
							AllBreakState = TryFrames.back().InterceptedBreakState;
							AllContinueState = TryFrames.back().InterceptedContinueState;
							TryFrames.pop_back();
						}

						if (!bHasFinally)
						{
							if (UncaughtThrow.bReachable)
							{
								RecordPotentialThrow(UncaughtThrow);
							}
							return NormalAfterCatch;
						}

						// Validate reads inside finally against all paths that can enter it.
						FFlowState FinallyAnyIn = JoinStates(NormalAfterCatch, UncaughtThrow);
						MergeInto(FinallyAnyIn, AllReturnState);
						MergeInto(FinallyAnyIn, AllBreakState);
						MergeInto(FinallyAnyIn, AllContinueState);
						(void)VisitBlock(*TryStmt.FinallyBlock, FinallyAnyIn, true);

						// Propagate assignments performed by finally onto each exit path.
						const bool bSavedEmit = bEmitDiagnostics;
						bEmitDiagnostics = false;
						const FFlowState NormalAfterFinally =
							VisitBlock(*TryStmt.FinallyBlock, NormalAfterCatch, true);
						if (UncaughtThrow.bReachable)
						{
							const FFlowState ThrowAfterFinally =
								VisitBlock(*TryStmt.FinallyBlock, UncaughtThrow, true);
							RecordPotentialThrow(ThrowAfterFinally);
						}
						if (AllBreakState.bReachable && !LoopFrames.empty())
						{
							const FFlowState BreakAfterFinally =
								VisitBlock(*TryStmt.FinallyBlock, AllBreakState, true);
							if (!TryFrames.empty() && TryFrames.back().bInterceptBreakContinue &&
								LoopFrames.size() <= TryFrames.back().LoopDepth)
							{
								MergeInto(TryFrames.back().InterceptedBreakState, BreakAfterFinally);
							}
							else
							{
								MergeInto(LoopFrames.back().BreakState, BreakAfterFinally);
							}
						}
						if (AllContinueState.bReachable)
						{
							const FFlowState ContinueAfterFinally =
								VisitBlock(*TryStmt.FinallyBlock, AllContinueState, true);
							std::size_t TargetIndex = LoopFrames.size();
							for (std::size_t Index = LoopFrames.size(); Index > 0; --Index)
							{
								if (!LoopFrames[Index - 1].bSwitch)
								{
									TargetIndex = Index - 1;
									break;
								}
							}
							if (TargetIndex < LoopFrames.size())
							{
								if (!TryFrames.empty() && TryFrames.back().bInterceptBreakContinue &&
									TargetIndex < TryFrames.back().LoopDepth)
								{
									MergeInto(TryFrames.back().InterceptedContinueState, ContinueAfterFinally);
								}
								else
								{
									MergeInto(LoopFrames[TargetIndex].ContinueState, ContinueAfterFinally);
								}
							}
						}
						bEmitDiagnostics = bSavedEmit;
						return NormalAfterFinally;
					}
				default:
					{
						return State;
					}
				}
			}

			const FDefiniteAssignmentCallbacks& Callbacks;
			std::vector<const FVarDeclStmt*> TrackedDecls;
			std::vector<bool> TrackedNeedsInitFlag;
			std::unordered_map<const FVarDeclStmt*, std::size_t> DeclToId;
			std::vector<FScopeEntry> ScopeStack;
			std::vector<FLoopFrame> LoopFrames;
			std::vector<FTryFrame> TryFrames;
			std::unordered_map<std::string, FFlowState> LabelStates;
			bool bLabelsChanged = false;
			bool bEmitDiagnostics = false;
			FDefiniteAssignmentResult Result;
		};
	}

	FDefiniteAssignmentResult AnalyzeBlockDefiniteAssignment(
		const FBlockStmt& Block,
		const FDefiniteAssignmentCallbacks& Callbacks)
	{
		FLocalDefiniteAssignmentAnalyzer Analyzer(Callbacks);
		return Analyzer.AnalyzeBlock(Block);
	}

	FDefiniteAssignmentResult AnalyzeStatementDefiniteAssignment(
		const FStmt& Statement,
		const FDefiniteAssignmentCallbacks& Callbacks)
	{
		FLocalDefiniteAssignmentAnalyzer Analyzer(Callbacks);
		return Analyzer.AnalyzeStatement(Statement);
	}
}
