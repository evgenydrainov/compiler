#pragma once

#include "base/base.h"
#include "semantic_pass.h"
#include "constants_table.h"

internal ConstantValue
EvaluateConstantExpression(Node *baseNode, SemanticContext *context)
{
	ConstantValue result = {};

	switch (baseNode->kind)
	{
		case NodeKind_Int64Literal:
		{
			Int64LiteralNode *node = As<Int64LiteralNode>(baseNode);
			result = Int64Constant(node->value);
		} break;

		case NodeKind_Float32Literal:
		{
			Float32LiteralNode *node = As<Float32LiteralNode>(baseNode);
			result = Float32Constant(node->value);
		} break;

		case NodeKind_Float64Literal:
		{
			Float64LiteralNode *node = As<Float64LiteralNode>(baseNode);
			result = Float64Constant(node->value);
		} break;

		case NodeKind_BoolLiteral:
		{
			BoolLiteralNode *node = As<BoolLiteralNode>(baseNode);
			result = BoolConstant(node->value);
		} break;

		case NodeKind_Binary:
		{
			BinaryNode *node = As<BinaryNode>(baseNode);

			ConstantValue value1 = EvaluateConstantExpression(node->lhs, context);
			ConstantValue value2 = EvaluateConstantExpression(node->rhs, context);

			if (value1.kind != value2.kind)
			{
				Error(context, baseNode,
					  "operator '%s': invalid operands '%s' and '%s'",
					  GetBinaryOpSymbol(node->op),
					  GetConstantKindName(value1.kind),
					  GetConstantKindName(value2.kind));
				return result;
			}

			if (node->op == BinaryOp_Divide
				|| node->op == BinaryOp_Modulo)
			{
				if (AsFloat64(value2) == 0)
				{
					Error(context, baseNode, "division by zero in constant expression");
					return result;
				}
			}

			switch (value1.kind)
			{
				case ConstantKind_Int64:
				{
					switch (node->op)
					{
						case BinaryOp_Add:          {result = Int64Constant(value1.int64Value +  value2.int64Value);} break;
						case BinaryOp_Subtract:     {result = Int64Constant(value1.int64Value -  value2.int64Value);} break;
						case BinaryOp_Multiply:     {result = Int64Constant(value1.int64Value *  value2.int64Value);} break;
						case BinaryOp_Divide:       {result = Int64Constant(value1.int64Value /  value2.int64Value);} break;
						case BinaryOp_Modulo:       {result = Int64Constant(value1.int64Value %  value2.int64Value);} break;
						case BinaryOp_Less:         {result = BoolConstant(value1.int64Value <  value2.int64Value);} break;
						case BinaryOp_Greater:      {result = BoolConstant(value1.int64Value >  value2.int64Value);} break;
						case BinaryOp_EqualEqual:   {result = BoolConstant(value1.int64Value == value2.int64Value);} break;
						case BinaryOp_LessEqual:    {result = BoolConstant(value1.int64Value <= value2.int64Value);} break;
						case BinaryOp_GreaterEqual: {result = BoolConstant(value1.int64Value >= value2.int64Value);} break;
						case BinaryOp_NotEqual:     {result = BoolConstant(value1.int64Value != value2.int64Value);} break;
						case BinaryOp_BitAnd:       {result = Int64Constant(value1.int64Value &  value2.int64Value);} break;
						case BinaryOp_BitOr:        {result = Int64Constant(value1.int64Value |  value2.int64Value);} break;
						case BinaryOp_BitXor:       {result = Int64Constant(value1.int64Value ^  value2.int64Value);} break;
						case BinaryOp_ShiftLeft:    {result = Int64Constant(value1.int64Value << value2.int64Value);} break;
						case BinaryOp_ShiftRight:   {result = Int64Constant(value1.int64Value >> value2.int64Value);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetBinaryOpSymbol(node->op),
								  GetConstantKindName(value1.kind));
						} break;
					}
				} break;

				case ConstantKind_Float32:
				{
					switch (node->op)
					{
						case BinaryOp_Add:          {result = Float32Constant(value1.float32Value +  value2.float32Value);} break;
						case BinaryOp_Subtract:     {result = Float32Constant(value1.float32Value -  value2.float32Value);} break;
						case BinaryOp_Multiply:     {result = Float32Constant(value1.float32Value *  value2.float32Value);} break;
						case BinaryOp_Divide:       {result = Float32Constant(value1.float32Value /  value2.float32Value);} break;
						case BinaryOp_Less:         {result = BoolConstant(value1.float32Value <  value2.float32Value);} break;
						case BinaryOp_Greater:      {result = BoolConstant(value1.float32Value >  value2.float32Value);} break;
						case BinaryOp_EqualEqual:   {result = BoolConstant(value1.float32Value == value2.float32Value);} break;
						case BinaryOp_LessEqual:    {result = BoolConstant(value1.float32Value <= value2.float32Value);} break;
						case BinaryOp_GreaterEqual: {result = BoolConstant(value1.float32Value >= value2.float32Value);} break;
						case BinaryOp_NotEqual:     {result = BoolConstant(value1.float32Value != value2.float32Value);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetBinaryOpSymbol(node->op),
								  GetConstantKindName(value1.kind));
						} break;
					}
				} break;

				case ConstantKind_Float64:
				{
					switch (node->op)
					{
						case BinaryOp_Add:          {result = Float64Constant(value1.float64Value +  value2.float64Value);} break;
						case BinaryOp_Subtract:     {result = Float64Constant(value1.float64Value -  value2.float64Value);} break;
						case BinaryOp_Multiply:     {result = Float64Constant(value1.float64Value *  value2.float64Value);} break;
						case BinaryOp_Divide:       {result = Float64Constant(value1.float64Value /  value2.float64Value);} break;
						case BinaryOp_Less:         {result = BoolConstant(value1.float64Value <  value2.float64Value);} break;
						case BinaryOp_Greater:      {result = BoolConstant(value1.float64Value >  value2.float64Value);} break;
						case BinaryOp_EqualEqual:   {result = BoolConstant(value1.float64Value == value2.float64Value);} break;
						case BinaryOp_LessEqual:    {result = BoolConstant(value1.float64Value <= value2.float64Value);} break;
						case BinaryOp_GreaterEqual: {result = BoolConstant(value1.float64Value >= value2.float64Value);} break;
						case BinaryOp_NotEqual:     {result = BoolConstant(value1.float64Value != value2.float64Value);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetBinaryOpSymbol(node->op),
								  GetConstantKindName(value1.kind));
						} break;
					}
				} break;

				case ConstantKind_Bool:
				{
					switch (node->op)
					{
						case BinaryOp_EqualEqual:   {result = BoolConstant(value1.boolValue == value2.boolValue);} break;
						case BinaryOp_NotEqual:     {result = BoolConstant(value1.boolValue != value2.boolValue);} break;
						case BinaryOp_LogicalAnd:   {result = BoolConstant(value1.boolValue && value2.boolValue);} break;
						case BinaryOp_LogicalOr:    {result = BoolConstant(value1.boolValue || value2.boolValue);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetBinaryOpSymbol(node->op),
								  GetConstantKindName(value1.kind));
						} break;
					}
				} break;
			}
		} break;

		case NodeKind_Unary:
		{
			UnaryNode *node = As<UnaryNode>(baseNode);

			ConstantValue value = EvaluateConstantExpression(node->expr, context);

			switch (value.kind)
			{
				case ConstantKind_Int64:
				{
					switch (node->op)
					{
						case UnaryOp_Negate:     {result = Int64Constant(-value.int64Value);} break;
						case UnaryOp_BitNegate:  {result = Int64Constant(~value.int64Value);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetUnaryOpSymbol(node->op),
								  GetConstantKindName(value.kind));
						} break;
					}
				} break;

				case ConstantKind_Float32:
				{
					switch (node->op)
					{
						case UnaryOp_Negate:     {result = Float32Constant(-value.float32Value);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetUnaryOpSymbol(node->op),
								  GetConstantKindName(value.kind));
						} break;
					}
				} break;

				case ConstantKind_Float64:
				{
					switch (node->op)
					{
						case UnaryOp_Negate:     {result = Float64Constant(-value.float64Value);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetUnaryOpSymbol(node->op),
								  GetConstantKindName(value.kind));
						} break;
					}
				} break;

				case ConstantKind_Bool:
				{
					switch (node->op)
					{
						case UnaryOp_LogicalNot:     {result = BoolConstant(!value.boolValue);} break;

						default:
						{
							Error(context, baseNode,
								  "operator '%s' does not work on type '%s'",
								  GetUnaryOpSymbol(node->op),
								  GetConstantKindName(value.kind));
						} break;
					}
				} break;
			}
		} break;

		case NodeKind_Var:
		{
			VarNode *node = As<VarNode>(baseNode);

			Constant *constant = nullptr;

			if (node->inferredType.kind == TypeKind_Unknown)
			{
				constant = LookupConstant(context->constTable, node->name);
			}
			else
			{
				//
				// If we're here, the symbol table already resolved this name to
				// a local variable. Looking it up again in the constants table
				// would incorrectly let a constant with the same name shadow
				// the local variable.
				//
				// foo :: 1;
				// main :: proc() {
				//     foo := 2;
				//     printf("%d\n", foo); // should print 2
				// }
				//
				// TODO: Give variables and constants (and types, and functions)
				// a shared scope system so lookup finds the innermost visible
				// declaration of each name.
				//
			}

			if (constant)
			{
				result = constant->value;
			}
			else
			{
				Error(context, node, "'%s' is not a constant", node->name);
				Note(context, node, "only constants declared with '::' can be used in a constant expression");
			}
		} break;

		case NodeKind_Cast:
		{
			CastNode *node = As<CastNode>(baseNode);

			ConstantValue value = EvaluateConstantExpression(node->what, context);

			switch (node->targetType.kind)
			{
				case TypeKind_Int64:
				{
					result = Int64Constant(AsInt64(value));
				} break;

				case TypeKind_Float32:
				{
					result = Float32Constant(AsFloat32(value));
				} break;

				case TypeKind_Float64:
				{
					result = Float64Constant(AsFloat64(value));
				} break;

				case TypeKind_Bool:
				{
					result = BoolConstant(AsBool(value));
				} break;

				default:
				{
					Error(context, baseNode,
						  "cannot cast to '%s' at compile-time",
						  TypeToString(node->targetType));
				} break;
			}
		} break;

		case NodeKind_FieldAccess:
		{
			FieldAccessNode *node = As<FieldAccessNode>(baseNode);

			if (node->expr->kind == NodeKind_Var)
			{
				Type *type = LookupType(context->typeTable, As<VarNode>(node->expr)->name);
				if (type && type->kind == TypeKind_Enum)
				{
					EnumeratorInfo *enumerator = FindEnumerator(type->enumInfo, node->fieldName);
					if (enumerator)
					{
						result = Int64Constant(enumerator->value);
					}
					else
					{
						Error(context, node, "enum '%s' has no enumerator '%s'",
							  type->name,
							  node->fieldName);
					}
				}
				else
				{
					Error(context, baseNode, "expression is not a compile-time constant");
				}
			}
			else
			{
				Error(context, baseNode, "expression is not a compile-time constant");
			}
		} break;

		default:
		{
			Error(context, baseNode, "expression is not a compile-time constant");
		} break;
	}

	return result;
}

internal i64
EvaluateConstantExpressionInt(Node *baseNode, SemanticContext *context)
{
	ConstantValue value = EvaluateConstantExpression(baseNode, context);

	if (value.kind == ConstantKind_Int64)
	{
		return value.int64Value;
	}
	else
	{
		Error(context, baseNode, "constant must be an integer");
		return {};
	}
}

internal bool
EvaluateConstantExpressionBool(Node *baseNode, SemanticContext *context)
{
	ConstantValue value = EvaluateConstantExpression(baseNode, context);

	if (value.kind == ConstantKind_Bool)
	{
		return value.boolValue;
	}
	else
	{
		Error(context, baseNode, "constant must be a boolean");
		return {};
	}
}

internal bool
TryEvaluateConstantExpression(Node *baseNode,
							  SemanticContext *context,
							  ConstantValue *outResult)
{
	bool saveSuppressErrors = context->suppressErrors;
	bool saveHadError = context->hadError;

	context->suppressErrors = true;
	context->hadError = false;

	ConstantValue result = EvaluateConstantExpression(baseNode, context);

	bool success = !context->hadError;

	context->suppressErrors = saveSuppressErrors;
	context->hadError = saveHadError;

	if (success)
	{
		*outResult = result;
		return true;
	}
	else
	{
		*outResult = {};
		return false;
	}
}

internal bool
TryEvaluateConstantExpressionInt(Node *baseNode,
								 SemanticContext *context,
								 i64 *outResult)
{
	ConstantValue value;
	bool success = TryEvaluateConstantExpression(baseNode, context, &value);

	if (success && value.kind == ConstantKind_Int64)
	{
		*outResult = value.int64Value;
		return true;
	}
	else
	{
		*outResult = 0;
		return false;
	}
}
