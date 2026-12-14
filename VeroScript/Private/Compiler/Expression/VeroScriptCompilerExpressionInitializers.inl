// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	case EExprKind::ArrayInit:
		{
			const FArrayInitExpr& Init = static_cast<const FArrayInitExpr&>(Expression);
			const std::string TargetType = Init.TypeName.empty() ? ExpressionExpectedType : Init.TypeName;
			if (TargetType.empty())
			{
				ReportError(
				    "braced-init-list requires a target type",
				    Expression.Location);
				return false;
			}
			const bool bDirect = !Init.TypeName.empty() || bCurrentBraceInitIsDirect;
			return CompileBraceListInit(TargetType, Init, bDirect, Emitter, Expression.Location);
		}
	case EExprKind::MapInit:
		{
			const FMapInitExpr& Init = static_cast<const FMapInitExpr&>(Expression);
			const std::string TargetType = Init.TypeName.empty() ? ExpressionExpectedType : Init.TypeName;
			if (TargetType.empty())
			{
				ReportError(
				    "map initializer is only allowed in a variable or field declaration",
				    Expression.Location);
				return false;
			}
			const std::string TypeName =
			    NormalizeTypeAlias(SubstituteTypeName(TargetType));
			return CompileMapInit(TypeName, Init, Emitter, Expression.Location);
		}
	default:
		{
			ReportError("unsupported expression", Expression.Location);
			return false;
		}
