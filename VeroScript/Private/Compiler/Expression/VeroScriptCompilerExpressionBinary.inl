// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	case EExprKind::Binary:
		{
			const FBinaryExpr& Binary = static_cast<const FBinaryExpr&>(Expression);
			if (Binary.Op == EBinaryOp::LogicalAnd
					|| Binary.Op == EBinaryOp::LogicalOr)
			{
				std::vector<const FExpr*> Operands;
				const FExpr* Cursor = &Expression;
				while (Cursor && Cursor->Kind == EExprKind::Binary)
				{
					const auto& Node = static_cast<const FBinaryExpr&>(*Cursor);
					if (Node.Op != Binary.Op)
					{
						break;
					}
					Operands.push_back(Node.Right.get());
					Cursor = Node.Left.get();
				}
				if (Cursor)
				{
					Operands.push_back(Cursor);
				}
				std::reverse(Operands.begin(), Operands.end());
				bool bAllBuiltinBool = Operands.size() >= 2;
				for (const FExpr* const Operand : Operands)
				{
					std::string OperandType;
					if (!Operand
							|| !TryResolveExprTypeName(*Operand, OperandType)
							|| OperandType != "bool")
					{
						bAllBuiltinBool = false;
						break;
					}
				}
				if (bAllBuiltinBool)
				{
					// Flatten same-operator chains so source expressions with many
					// validation terms do not consume the native compiler stack.
					if (Binary.Op == EBinaryOp::LogicalAnd)
					{
						std::vector<std::size_t> FalseJumps;
						FalseJumps.reserve(Operands.size() - 1);
						for (std::size_t Index = 0; Index < Operands.size(); ++Index)
						{
							if (!CompileExpression(*Operands[Index]))
							{
								return false;
							}
							if (Index + 1 < Operands.size())
							{
								FalseJumps.push_back(
										Emitter.EmitI32Operand(EOpcode::JmpIfFalse, 0));
							}
						}
						const std::size_t EndJump =
								Emitter.EmitI32Operand(EOpcode::Jmp, 0);
						for (const std::size_t FalseJump : FalseJumps)
						{
							PatchRelativeJump(Emitter, FalseJump);
						}
						Emitter.EmitU8Operand(EOpcode::ConstBool, 0);
						PatchRelativeJump(Emitter, EndJump);
						return true;
					}

					std::vector<std::size_t> EndJumps;
					EndJumps.reserve(Operands.size() - 1);
					for (std::size_t Index = 0; Index < Operands.size(); ++Index)
					{
						if (!CompileExpression(*Operands[Index]))
						{
							return false;
						}
						if (Index + 1 < Operands.size())
						{
							const std::size_t EvalNextJump =
									Emitter.EmitI32Operand(EOpcode::JmpIfFalse, 0);
							Emitter.EmitU8Operand(EOpcode::ConstBool, 1);
							EndJumps.push_back(Emitter.EmitI32Operand(EOpcode::Jmp, 0));
							PatchRelativeJump(Emitter, EvalNextJump);
						}
					}
					for (const std::size_t EndJump : EndJumps)
					{
						PatchRelativeJump(Emitter, EndJump);
					}
					return true;
				}
			}
			if (Binary.Op == EBinaryOp::Add)
			{
				std::vector<const FExpr*> Operands;
				const FExpr* Cursor = &Expression;
				while (Cursor && Cursor->Kind == EExprKind::Binary)
				{
					const auto& Node = static_cast<const FBinaryExpr&>(*Cursor);
					if (Node.Op != EBinaryOp::Add)
					{
						break;
					}
					Operands.push_back(Node.Right.get());
					Cursor = Node.Left.get();
				}
				if (Cursor)
				{
					Operands.push_back(Cursor);
				}
				std::reverse(Operands.begin(), Operands.end());
				if (Operands.size() >= 3)
				{
					// Preserve the ordinary binary-emission path unless every operand has
					// exactly the same runtime representation.  In particular,
					// string + scalar must retain its per-edge ToString coercion, and
					// mixed numeric chains must retain the usual left-associative
					// conversion rules.  The narrow homogeneous case still removes the
					// compiler-stack growth that motivated this optimization.
					auto IsHomogeneousAddType = [](const std::string& TypeName)
					{
						return TypeName == "int"
								|| TypeName == "unsigned int"
								|| TypeName == "int64"
								|| TypeName == "uint64"
								|| TypeName == "float"
								|| TypeName == "double"
								|| TypeName == "string"
								|| TypeName == "wstring";
					};
					bool bHomogeneousPrimitiveChain = true;
					std::string ChainOperandType;
					for (const FExpr* const Operand : Operands)
					{
						std::string OperandType;
						if (!Operand
								|| !TryResolveExprTypeName(*Operand, OperandType)
								|| TypeSupportsOperatorOverload(OperandType))
						{
							bHomogeneousPrimitiveChain = false;
							break;
						}
						OperandType = NormalizeTypeAlias(OperandType);
						if (!IsHomogeneousAddType(OperandType)
								|| (!ChainOperandType.empty()
									&& ChainOperandType != OperandType))
						{
							bHomogeneousPrimitiveChain = false;
							break;
						}
						ChainOperandType = std::move(OperandType);
					}
					if (bHomogeneousPrimitiveChain)
					{
						if (!CompileExpression(*Operands.front()))
						{
							return false;
						}
						for (std::size_t Index = 1; Index < Operands.size(); ++Index)
						{
							if (!CompileExpression(*Operands[Index]))
							{
								return false;
							}
							Emitter.Emit(EOpcode::Add);
						}
						return true;
					}
				}
			}
			{
				std::string LeftType;
				std::string RightType;
				const bool bLeftKnown = TryResolveExprTypeName(*Binary.Left, LeftType);
				const bool bRightKnown = TryResolveExprTypeName(*Binary.Right, RightType);
				if (LeftType == "variant" || RightType == "variant")
				{
					if (LeftType != "variant" || RightType != "variant"
						|| (Binary.Op != EBinaryOp::Equal && Binary.Op != EBinaryOp::NotEqual))
					{
						ReportError("variant supports only equality with another variant; extract a concrete value first", Expression.Location);
						return false;
					}
					if (!CompileExpression(*Binary.Left) || !CompileExpression(*Binary.Right)) return false;
					Emitter.Emit(Binary.Op == EBinaryOp::Equal ? EOpcode::Eq : EOpcode::Ne);
					return true;
				}
				if ((bLeftKnown && LeftType == "void") || (bRightKnown && RightType == "void"))
				{
					ReportError("cannot use void value in expression", Expression.Location);
					return false;
				}
			}
			if (TryCompileOverloadedBinary(Emitter, Binary, Expression.Location))
			{
				return true;
			}
			if (HasError())
			{
				return false;
			}
			switch (Binary.Op)
			{
			case EBinaryOp::LogicalAnd:
			case EBinaryOp::LogicalOr:
				{
					std::string LeftType;
					std::string RightType;
					const bool bLeftKnown = TryResolveExprTypeName(*Binary.Left, LeftType);
					const bool bRightKnown = TryResolveExprTypeName(*Binary.Right, RightType);
					if ((bLeftKnown && !CanAssignBetweenTypes("bool", LeftType))
							|| (bRightKnown && !CanAssignBetweenTypes("bool", RightType))
							|| !bLeftKnown
							|| !bRightKnown)
					{
						ReportError(
								"logical operators require bool operands",
								Expression.Location);
						return false;
					}
					if (Binary.Op == EBinaryOp::LogicalAnd)
					{
						if (!CompileExpression(*Binary.Left)
							|| !EmitValueCoercionForTarget(Emitter, "bool", *Binary.Left, Expression.Location))
						{
							return false;
						}
						const std::size_t FalseJump = Emitter.EmitI32Operand(EOpcode::JmpIfFalse, 0);
						if (!CompileExpression(*Binary.Right)
							|| !EmitValueCoercionForTarget(Emitter, "bool", *Binary.Right, Expression.Location))
						{
							return false;
						}
						const std::size_t EndJump = Emitter.EmitI32Operand(EOpcode::Jmp, 0);
						PatchRelativeJump(Emitter, FalseJump);
						Emitter.EmitU8Operand(EOpcode::ConstBool, 0);
						PatchRelativeJump(Emitter, EndJump);
						return true;
					}
					if (!CompileExpression(*Binary.Left)
							|| !EmitValueCoercionForTarget(Emitter, "bool", *Binary.Left, Expression.Location))
					{
						return false;
					}
					{
						const std::size_t EvalRightJump = Emitter.EmitI32Operand(EOpcode::JmpIfFalse, 0);
						Emitter.EmitU8Operand(EOpcode::ConstBool, 1);
						const std::size_t EndJump = Emitter.EmitI32Operand(EOpcode::Jmp, 0);
						PatchRelativeJump(Emitter, EvalRightJump);
						if (!CompileExpression(*Binary.Right)
							|| !EmitValueCoercionForTarget(Emitter, "bool", *Binary.Right, Expression.Location))
						{
							return false;
						}
						PatchRelativeJump(Emitter, EndJump);
					}
					return true;
				}
			case EBinaryOp::In:
				{
					std::string ElementType;
					std::string ContainerType;
					if (!TryResolveExprTypeName(*Binary.Left, ElementType)
							|| !TryResolveExprTypeName(*Binary.Right, ContainerType))
					{
						ReportError("could not resolve 'in' operand types", Expression.Location);
						return false;
					}
					std::string ExpectedKeyType;
					if (Runtime::IsSetTypeName(ContainerType))
					{
						if (!ParseSetElementTypeForCompile(ContainerType, ExpectedKeyType))
						{
							ReportError("invalid set type for 'in'", Expression.Location);
							return false;
						}
					}
					else if (Runtime::IsMultiSetTypeName(ContainerType)
							|| Runtime::IsOrderedMultiSetTypeName(ContainerType))
					{
						if (!ParseMultiSetElementTypeForCompile(
									ContainerType,
									ExpectedKeyType))
						{
							ReportError("invalid multiset type for 'in'", Expression.Location);
							return false;
						}
					}
					else if (Runtime::IsMapTypeName(ContainerType))
					{
						std::string ValueType;
						if (!ParseMapTypeForCompile(ContainerType, ExpectedKeyType, ValueType))
						{
							ReportError("invalid map type for 'in'", Expression.Location);
							return false;
						}
					}
					else if (Runtime::IsOrderedMapTypeName(ContainerType))
					{
						std::string ValueType;
						if (!ParseOrderedMapTypeForCompile(ContainerType, ExpectedKeyType, ValueType))
						{
							ReportError("invalid ordered_map type for 'in'", Expression.Location);
							return false;
						}
					}
					else
					{
						ReportError(
								"'in' requires set, map, or ordered_map on the right",
								Expression.Location);
						return false;
					}
					// Left-to-right: evaluate the element first, then the container, then call has.
					if (!CompileExpression(*Binary.Left))
					{
						return false;
					}
					if (!EmitValueCoercionForTarget(
								Emitter,
								ExpectedKeyType,
									*Binary.Left,
								Expression.Location))
					{
						return false;
					}
					const std::uint16_t ElementTemp = AllocateAssignTemp();
					Emitter.EmitU16Operand(EOpcode::StoreLocal, ElementTemp);
					if (!CompileExpression(*Binary.Right))
					{
						return false;
					}
					Emitter.EmitU16Operand(EOpcode::LoadLocal, ElementTemp);
					Emitter.EmitCallMethod(AddString("has"), 1);
					return true;
				}
			default:
				{
					break;
				}
			}
			{
				std::string LeftType;
				std::string RightType;
				if (TryResolveExprTypeName(*Binary.Left, LeftType)
						&& TryResolveExprTypeName(*Binary.Right, RightType))
				{
					LeftType = NormalizeTypeAlias(LeftType);
					RightType = NormalizeTypeAlias(RightType);
					const std::string LeftUnconst(Runtime::StripAllConstQualifiers(LeftType));
					const std::string RightUnconst(Runtime::StripAllConstQualifiers(RightType));
					const bool bLeftScopedEnum = IsScopedEnumTypeName(LeftUnconst);
					const bool bRightScopedEnum = IsScopedEnumTypeName(RightUnconst);
					const bool bSameScopedEnum = bLeftScopedEnum && bRightScopedEnum
					    && CanonicalTypeNameForCoercion(LeftUnconst) == CanonicalTypeNameForCoercion(RightUnconst);
					std::string DiagId;
					std::string RawMessage;
					std::vector<std::string> DiagArgs;
					if (!VeroScriptValidateBuiltinBinaryOp(
					        Binary.Op,
					        LeftType,
					        RightType,
					        DisplayTypeName(LeftType),
					        DisplayTypeName(RightType),
					        IsSignedIntegerTypeName(LeftUnconst),
					        IsSignedIntegerTypeName(RightUnconst),
					        bLeftScopedEnum,
					        bRightScopedEnum,
					        bSameScopedEnum,
					        false,
					        DiagId,
					        RawMessage,
					        DiagArgs))
					{
						if (!DiagId.empty())
						{
							if (DiagArgs.size() == 2)
							{
								ReportErrorId(DiagId, Expression.Location, {DiagArgs[0], DiagArgs[1]});
							}
							else if (DiagArgs.size() == 3)
							{
								ReportErrorId(DiagId, Expression.Location, {DiagArgs[0], DiagArgs[1], DiagArgs[2]});
							}
							else
							{
								ReportErrorId(DiagId, Expression.Location);
							}
						}
						else
						{
							ReportError(RawMessage, Expression.Location);
						}
						return false;
					}
				}
			}
			if (Binary.Op == EBinaryOp::Add)
			{
				std::string LeftType;
				std::string RightType;
				if (TryResolveExprTypeName(*Binary.Left, LeftType)
						&& TryResolveExprTypeName(*Binary.Right, RightType))
				{
					const auto IsConcatScalar = [](const std::string& TypeName) -> bool
					{
						return TypeName == "bool"
								|| TypeName == "float"
								|| TypeName == "double"
								|| TypeName == "int"
							|| TypeName == "char"
							|| TypeName == "short"
							|| TypeName == "long"
							|| TypeName == "int64"
							|| Runtime::IsUnsignedTypeName(TypeName);
					};
					const bool bLeftString = LeftType == "string";
					const bool bRightString = RightType == "string";
					const bool bLeftScalar = IsConcatScalar(LeftType);
					const bool bRightScalar = IsConcatScalar(RightType);
					if ((bLeftString && bRightScalar) || (bRightString && bLeftScalar))
					{
						if (!CompileExpression(*Binary.Left))
						{
							return false;
						}
						if (bLeftScalar)
						{
							Emitter.EmitCallBuiltin(EBuiltinId::ToString, 1);
						}
						if (!CompileExpression(*Binary.Right))
						{
							return false;
						}
						if (bRightScalar)
						{
							Emitter.EmitCallBuiltin(EBuiltinId::ToString, 1);
						}
						Emitter.Emit(EOpcode::Add);
						return true;
					}
				}
			}
			if (!CompileExpression(*Binary.Left) || !CompileExpression(*Binary.Right))
			{
				return false;
			}
			switch (Binary.Op)
			{
			case EBinaryOp::Add:
				{
					Emitter.Emit(EOpcode::Add);
					return true;
				}
			case EBinaryOp::Subtract:
				{
					Emitter.Emit(EOpcode::Sub);
					return true;
				}
			case EBinaryOp::Multiply:
				{
					Emitter.Emit(EOpcode::Mul);
					return true;
				}
			case EBinaryOp::Divide:
				{
					Emitter.Emit(EOpcode::Div);
					return true;
				}
			case EBinaryOp::Modulo:
				{
					Emitter.Emit(EOpcode::Mod);
					return true;
				}
			case EBinaryOp::Equal:
				{
					Emitter.Emit(EOpcode::Eq);
					return true;
				}
			case EBinaryOp::NotEqual:
				{
					Emitter.Emit(EOpcode::Ne);
					return true;
				}
			case EBinaryOp::Less:
				{
					Emitter.Emit(EOpcode::Lt);
					return true;
				}
			case EBinaryOp::LessEqual:
				{
					Emitter.Emit(EOpcode::Le);
					return true;
				}
			case EBinaryOp::Greater:
				{
					Emitter.Emit(EOpcode::Gt);
					return true;
				}
			case EBinaryOp::GreaterEqual:
				{
					Emitter.Emit(EOpcode::Ge);
					return true;
				}
			case EBinaryOp::BitAnd:
				{
					Emitter.Emit(EOpcode::BitAnd);
					return true;
				}
			case EBinaryOp::BitOr:
				{
					Emitter.Emit(EOpcode::BitOr);
					return true;
				}
			case EBinaryOp::BitXor:
				{
					Emitter.Emit(EOpcode::BitXor);
					return true;
				}
			case EBinaryOp::ShiftLeft:
				{
					Emitter.Emit(EOpcode::Shl);
					return true;
				}
			case EBinaryOp::ShiftRight:
				{
					Emitter.Emit(EOpcode::Shr);
					return true;
				}
			default:
				{
					ReportError("unsupported binary operator", Expression.Location);
					return false;
				}
			}
		}
	case EExprKind::SizeofPack:
		{
			const auto& SizeofPack = static_cast<const FSizeofPackExpr&>(Expression);
			std::size_t PackCount = 0;
			if (!CompilerDetail::TryGetPackSizeFromBindings(SizeofPack.PackName, ActiveTypeSubst, PackCount))
			{
				ReportError("'sizeof...' requires a parameter pack: " + SizeofPack.PackName,
				    SizeofPack.PackNameLocation.Line > 0 ? SizeofPack.PackNameLocation : SizeofPack.Location);
				return false;
			}
			FBytecodeConstant Constant;
			Constant.Kind = EConstantKind::I64;
			Constant.I64 = static_cast<std::int64_t>(PackCount);
			Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(Constant));
			return true;
		}
	case EExprKind::PackExpansion:
		{
			const auto& PackExp = static_cast<const FPackExpansionExpr&>(Expression);
			ReportError("pack expansion is not allowed in this context",
			    PackExp.EllipsisLocation.Line > 0 ? PackExp.EllipsisLocation : PackExp.Location);
			return false;
		}
	case EExprKind::Fold:
		{
			const auto& Fold = static_cast<const FFoldExpr&>(Expression);
			CompilerDetail::FPackExpansionCallbacks Callbacks;
			Callbacks.SubstituteType = [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
			{
				return SubstituteTypeNameWith(T, S);
			};
			Callbacks.ReportError = [this](const std::string& Message, const FSourceLocation& Loc)
			{
				ReportError(Message, Loc);
			};
			bool bFoldOk = true;
			auto Expanded = CompilerDetail::ExpandFoldExprToAst(Fold, ActiveTypeSubst, Callbacks, bFoldOk);
			if (!bFoldOk || !Expanded)
			{
				return false;
			}
			return CompileExpression(*Expanded);
		}
