#include "semantic_pass.h"

#include "scope.h"
#include "profiler.h"
#include "compiler.h"
#include "constant_evaluation.h"
#include "instantiate_macro.h"

struct ScopeState
{
	int stackSize;
};

internal ScopeState
EnterScope(SemanticContext *context)
{
	ScopeState scopeState = {};

	scopeState.stackSize = context->frame.stackSize;

	context->currentScope = CreateScope(context->arena, context->currentScope, context->currentFunction);

	return scopeState;
}

internal void
LeaveScope(SemanticContext *context, ScopeState scopeState)
{
	context->frame.stackSize = scopeState.stackSize;

	// TODO: right now, only the function entities are potentially accessed
	// after LeaveScope() (if local functions are implemented), so all the other
	// entities are wasted memory
	context->currentScope = context->currentScope->parent;
}

internal Entity *
DeclareLocalVar(SemanticContext *context, Node *node, string name, Type type)
{
	Entity *entity = DeclareEntity(context->arena, context->currentScope, EntityKind_LocalVar, name, node->location);
	if (!entity)
	{
		Error(context, node, "'%s' is already declared in this scope", name);
		return nullptr;
	}

	entity->variable.type = type;
	entity->variable.stackOffset = AllocateStackSpace(&context->frame, type);

	return entity;
}

internal void
AnalyzeStatement(Node *node, SemanticContext *context);

internal void
AnalyzeBlock(Node *baseNode, SemanticContext *context)
{
	BlockNode *node = As<BlockNode>(baseNode);

	ScopeState scopeState = EnterScope(context);

	for (Node *it : node->statements)
	{
		AnalyzeStatement(it, context);
	}

	LeaveScope(context, scopeState);
}

internal bool
IsLValue(Node *_node)
{
	bool result = false;

	switch (_node->kind)
	{
		case NodeKind_Var:   {result = true;} break;
		case NodeKind_Deref: {result = true;} break;

		case NodeKind_FieldAccess:
		{
			FieldAccessNode *node = As<FieldAccessNode>(_node);
			result = IsLValue(node->expr);
		} break;

		case NodeKind_Subscript:
		{
			SubscriptNode *node = As<SubscriptNode>(_node);
			result = IsLValue(node->arrayExpr);
		} break;

		case NodeKind_Cast:
		{
			CastNode *node = As<CastNode>(_node);
			result = IsLValue(node->what);
		} break;

		case NodeKind_Proxy:
		{
			ProxyNode *node = As<ProxyNode>(_node);
			result = IsLValue(node->proxy);
		} break;

		default: {} break;
	}

	return result;
}

internal void
ResolveType(Type *type, SemanticContext *context, Node *nodeForError)
{
	//
	// NOTE: "unresolved" type means "forward-declared" type
	//

	switch (type->kind)
	{
		case TypeKind_Struct:
		{
			if (type->structInfo)
			{
				// type is already resolved
				break;
			}

			Entity *entity = LookupEntity(context->currentScope, type->name);
			if (entity)
			{
				if (entity->kind == EntityKind_Type)
				{
					//
					// NOTE: structInfo can be still be null. If it is, then
					// it's a forward-declared type.
					//
					*type = entity->type;
				}
				else
				{
					Error(context, nodeForError, "'%s' is not a type, but a %s", type->name, GetEntityKindName(entity->kind));
					type->kind = TypeKind_Unknown;
				}
			}
			else
			{
				Error(context, nodeForError, "'%s': undeclared identifier", type->name);
				type->kind = TypeKind_Unknown;
			}
		} break;

		case TypeKind_Enum:
		{
			if (type->enumInfo)
			{
				// type is already resolved
				break;
			}

			//
			// Not sure if we ever reach here. If we do, then just do the same
			// thing as the TypeKind_Struct case
			//

			Assert(false);
		} break;

		case TypeKind_Array:
		{
			ResolveType(type->array.elementType, context, nodeForError);

			if (type->array.length > 0)
			{
				// type is already resolved
				break;
			}

			AnalyzeExpression(type->array.lengthExpr, context);

			i64 arrayLength = EvaluateConstantExpressionInt(type->array.lengthExpr, context);

			if (arrayLength <= 0)
			{
				Error(context, nodeForError,
					  "array length must be greater than zero, but it is %lld",
					  arrayLength);
				type->kind = TypeKind_Unknown;
				break;
			}

			type->array.length = (int)arrayLength;
		} break;

		case TypeKind_Pointer:
		{
			ResolveType(type->pointee, context, nodeForError);
		} break;

		case TypeKind_Slice:
		case TypeKind_DynamicArray:
		{
			ResolveType(type->array.elementType, context, nodeForError);
		} break;

		case TypeKind_Proc:
		{
			for (auto &it : type->procInfo->params)
			{
				ResolveType(&it.type, context, nodeForError);
			}

			ResolveType(&type->procInfo->returnType, context, nodeForError);
		} break;

		default:
		{
			// nothing to do
		} break;
	}
}

template <typename DestType, typename SrcType>
internal DestType *
ReinterpretNode(SrcType *&node)
{
	static_assert(!is_same<SrcType, Node>::value);

	static_assert(sizeof(DestType) <= sizeof(SrcType));

	SourceLocation location = node->location;
	Node *next = node->next;

	DestType *newNode = (DestType *)node;
	*newNode = {};
	newNode->kind = DestType::KIND;
	newNode->location = location;
	newNode->next = next;

	// make sure to not access the old pointer
	node = nullptr;

	return newNode;
}

template <typename DestType>
internal DestType *
ReinterpretNode(Node *&node)
{
	usize srcSize = SizeOfNode(node->kind);

	Assert(sizeof(DestType) <= srcSize);

	SourceLocation location = node->location;
	Node *next = node->next;

	DestType *newNode = (DestType *)node;
	*newNode = {};
	newNode->kind = DestType::KIND;
	newNode->location = location;
	newNode->next = next;

	// make sure to not access the old pointer
	node = nullptr;

	return newNode;
}

internal bool
CanImplicitlyCast(Type *targetType, Node *source, SemanticContext *context)
{
	// TODO: implicit casts don't generate any code, is this a problem?

	/*if (targetType.kind == TypeKind_Unknown)
	{
		return false;
	}*/

	if (IsSignedInteger(*targetType))
	{
		i64 value;
		if (TryEvaluateConstantExpressionInt(source, context, &value))
		{
			struct Range
			{
				i64 min;
				i64 max;
			};

			Range range = {};

			if (targetType->kind == TypeKind_Int64)
			{
				range = { INT64_MIN, INT64_MAX };
			}
			else if (targetType->kind == TypeKind_Int32)
			{
				range = { INT32_MIN, INT32_MAX };
			}
			else if (targetType->kind == TypeKind_Int16)
			{
				range = { INT16_MIN, INT16_MAX };
			}
			else if (targetType->kind == TypeKind_Int8)
			{
				range = { INT8_MIN, INT8_MAX };
			}
			else
			{
				Assert(false);
			}

			if (value >= range.min && value <= range.max)
			{
				Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(source);
				newNode->value = value;
				newNode->inferredType.kind = TypeKind_Int64;

				return true;
			}
		}
	}

	if (IsUnsignedInteger(*targetType))
	{
		i64 value;
		if (TryEvaluateConstantExpressionInt(source, context, &value))
		{
			struct Range
			{
				u64 min;
				u64 max;
			};

			Range range = {};

			if (targetType->kind == TypeKind_UInt64)
			{
				range = { 0, UINT64_MAX };
			}
			else if (targetType->kind == TypeKind_UInt32)
			{
				range = { 0, UINT32_MAX };
			}
			else if (targetType->kind == TypeKind_UInt16)
			{
				range = { 0, UINT16_MAX };
			}
			else if (targetType->kind == TypeKind_UInt8)
			{
				range = { 0, UINT8_MAX };
			}
			else
			{
				Assert(false);
			}

			if ((u64)value >= range.min && (u64)value <= range.max)
			{
				Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(source);
				newNode->value = value;
				newNode->inferredType.kind = TypeKind_Int64;

				return true;
			}
		}
	}

	if (targetType->kind == TypeKind_Float32)
	{
		i64 value;
		if (TryEvaluateConstantExpressionInt(source, context, &value))
		{
			// TODO: check that value fits in float32

			Float32LiteralNode *newNode = ReinterpretNode<Float32LiteralNode>(source);
			newNode->value = (f32)value;
			newNode->inferredType.kind = TypeKind_Float32;

			return true;
		}
	}

	if (targetType->kind == TypeKind_Float64)
	{
		i64 value;
		if (TryEvaluateConstantExpressionInt(source, context, &value))
		{
			// TODO: check that value fits in float64

			Float64LiteralNode *newNode = ReinterpretNode<Float64LiteralNode>(source);
			newNode->value = (f64)value;
			newNode->inferredType.kind = TypeKind_Float64;

			return true;
		}
	}

	Type *sourceType = &source->inferredType;

	if (AreEqual(targetType, sourceType))
	{
		return true;
	}

	// any integer can be implicitly converted into a bigger signed integer
	if (IsSignedInteger(*targetType))
	{
		if (IsInteger(*sourceType))
		{
			int destSize = SizeOfType(*targetType);
			int sourceSize = SizeOfType(*sourceType);

			if (destSize > sourceSize)
			{
				return true;
			}
		}
	}

	// only unsigned integer can be implicitly converted into a bigger unsigned integer
	if (IsUnsignedInteger(*targetType))
	{
		if (IsUnsignedInteger(*sourceType))
		{
			int destSize = SizeOfType(*targetType);
			int sourceSize = SizeOfType(*sourceType);

			if (destSize > sourceSize)
			{
				return true;
			}
		}
	}

	// allow *void to implicitly cast into any pointer
	if (IsAnyPointer(*targetType)
		&& IsVoidPointer(*sourceType))
	{
		return true;
	}

	// allow any pointer to implicitly cast into *void
	if (IsVoidPointer(*targetType)
		&& IsAnyPointer(*sourceType))
	{
		return true;
	}

	// cast subclass pointer to base class pointer
	if (targetType->kind == TypeKind_Pointer
		&& sourceType->kind == TypeKind_Pointer
		&& sourceType->pointee->kind == TypeKind_Struct
		&& sourceType->pointee->structInfo->asFieldType.kind != TypeKind_Unknown)
	{
		if (AreEqual(targetType->pointee, &sourceType->pointee->structInfo->asFieldType))
		{
			return true;
		}
	}

	return false;
}

internal bool
CanExplicitlyCast(Type targetType, Type sourceType)
{
	// TODO: revisit this function

	if (IsIntegerLike(targetType)
		&& IsIntegerLike(sourceType))
	{
		return true;
	}

	if (IsNumber(targetType)
		&& IsNumber(sourceType))
	{
		return true;
	}

	return false;
}

internal bool
IsImplicitEnumExpression(Node *_node)
{
	if (_node->kind == NodeKind_FieldAccess)
	{
		FieldAccessNode *node = As<FieldAccessNode>(_node);
		if (!node->expr)
		{
			return true;
		}
	}

	return false;
}

internal bool
IsPoisoned(Type type)
{
	// TODO: maybe make a separate TypeKind_Poison, since a default-initialized
	// Type will have kind=TypeKind_Unknown, and this may hide some bugs in the
	// compiler, because errors related to this default-initialized Type will
	// not be printed.

	bool result = false;

	switch (type.kind)
	{
		default: {} break;

		case TypeKind_Pointer:      {result = IsPoisoned(*type.pointee);} break;
		case TypeKind_Array:        {result = IsPoisoned(*type.array.elementType);} break;
		case TypeKind_Slice:        {result = IsPoisoned(*type.array.elementType);} break;
		case TypeKind_DynamicArray: {result = IsPoisoned(*type.array.elementType);} break;
		case TypeKind_Unknown:      {result = true;} break;
	}

	return result;
}

internal string
GetBinaryOpNameForOperator(BinaryOp op)
{
	switch (op)
	{
		case BinaryOp_Add:      return "add";
		case BinaryOp_Subtract: return "sub";
		case BinaryOp_Multiply: return "mul";
		case BinaryOp_Divide:   return "div";

		default: {} break;
	}

	Assert(false);
	return "unknown";
}

internal string
GetTypeNameForOperator(Type type)
{
	if (type.kind == TypeKind_Float32)
	{
		return "f32";
	}
	if (IsVector2(type))
	{
		return "vec2";
	}
	if (IsVector3(type))
	{
		return "vec3";
	}
	if (IsVector4(type))
	{
		return "vec4";
	}

	Assert(false);
	return "unknown";
}

internal bool
IsOverloadedOperator(Type *lhsType, Type *rhsType, BinaryOp op)
{
	// vector +-*/ vector
	if (IsVectorType(*lhsType) && AreEqual(lhsType, rhsType)
		&& (op == BinaryOp_Add || op == BinaryOp_Subtract || op == BinaryOp_Multiply || op == BinaryOp_Divide))
	{
		return true;
	}

	// vector */ scalar
	if (IsVectorType(*lhsType) && rhsType->kind == TypeKind_Float32
		&& (op == BinaryOp_Multiply || op == BinaryOp_Divide))
	{
		return true;
	}

	// scalar */ vector
	if (lhsType->kind == TypeKind_Float32 && IsVectorType(*rhsType)
		&& (op == BinaryOp_Multiply || op == BinaryOp_Divide))
	{
		return true;
	}

	return false;
}

internal void
AnalyzeBinaryExpression(Node *baseNode, SemanticContext *context, Type expectedType)
{
	BinaryNode *node = As<BinaryNode>(baseNode);

	switch (node->op)
	{
		default:
		{
			Assert(false);
		} break;

		case BinaryOp_Add:
		case BinaryOp_Subtract:
		case BinaryOp_Multiply:
		case BinaryOp_Divide:
		case BinaryOp_Modulo:
		case BinaryOp_ShiftLeft:
		case BinaryOp_ShiftRight:
		case BinaryOp_BitAnd:
		case BinaryOp_BitOr:
		case BinaryOp_BitXor:
		{
			// TODO: forbid non numeric types

			AnalyzeExpression(node->lhs, context, expectedType);
			AnalyzeExpression(node->rhs, context, expectedType);

			if (IsOverloadedOperator(&node->lhs->inferredType, &node->rhs->inferredType, node->op))
			{
				string lhsName = GetTypeNameForOperator(node->lhs->inferredType);
				string rhsName = GetTypeNameForOperator(node->rhs->inferredType);

				string operatorName = GetBinaryOpNameForOperator(node->op);

				string funcName = FormatString(GetArenaAllocator(context->arena), "__%s_%s_%s",
											   operatorName, lhsName, rhsName);

				CallNode *newNode = MakeNode<CallNode>(node->location, context->arena);
				newNode->callee = MakeVarNode(node->location, funcName, context->arena);
				Append(&newNode->arguments, node->lhs);
				Append(&newNode->arguments, node->rhs);

				ProxyNode *proxyNode = ReinterpretNode<ProxyNode>(node);
				proxyNode->proxy = newNode;

				AnalyzeExpression(proxyNode, context);

				break;
			}

			// try to cast rhs into lhs
			if (CanImplicitlyCast(&node->lhs->inferredType, node->rhs, context))
			{
				node->inferredType = node->lhs->inferredType;
				break;
			}

			// try to cast lhs into rhs
			if (CanImplicitlyCast(&node->rhs->inferredType, node->lhs, context))
			{
				node->inferredType = node->rhs->inferredType;
				break;
			}

			if (!IsPoisoned(node->lhs->inferredType)
				&& !IsPoisoned(node->rhs->inferredType))
			{
				Error(context, node, "operator '%s': invalid operands '%s' and '%s'",
					  GetBinaryOpSymbol(node->op),
					  TypeToString(node->lhs->inferredType),
					  TypeToString(node->rhs->inferredType));
			}
		} break;

		case BinaryOp_Less:
		case BinaryOp_Greater:
		case BinaryOp_LessEqual:
		case BinaryOp_GreaterEqual:
		case BinaryOp_EqualEqual:
		case BinaryOp_NotEqual:
		{
			// TODO: forbid non numeric types

			if (IsImplicitEnumExpression(node->lhs))
			{
				AnalyzeExpression(node->rhs, context);
				AnalyzeExpression(node->lhs, context, node->rhs->inferredType);
			}
			else
			{
				AnalyzeExpression(node->lhs, context);
				AnalyzeExpression(node->rhs, context, node->lhs->inferredType);
			}

			// try to cast rhs into lhs
			if (CanImplicitlyCast(&node->lhs->inferredType, node->rhs, context))
			{
				node->inferredType.kind = TypeKind_Bool;
				break;
			}

			// try to cast lhs into rhs
			if (CanImplicitlyCast(&node->rhs->inferredType, node->lhs, context))
			{
				node->inferredType.kind = TypeKind_Bool;
				break;
			}

			if (!IsPoisoned(node->lhs->inferredType)
				&& !IsPoisoned(node->rhs->inferredType))
			{
				Error(context, node, "operator '%s': invalid operands '%s' and '%s'",
					  GetBinaryOpSymbol(node->op),
					  TypeToString(node->lhs->inferredType),
					  TypeToString(node->rhs->inferredType));
			}
		} break;

		case BinaryOp_LogicalAnd:
		case BinaryOp_LogicalOr:
		{
			AnalyzeExpression(node->lhs, context);
			AnalyzeExpression(node->rhs, context);

			if (node->lhs->inferredType.kind == TypeKind_Bool
				&& node->rhs->inferredType.kind == TypeKind_Bool)
			{
				node->inferredType.kind = TypeKind_Bool;
				break;
			}

			if (!IsPoisoned(node->lhs->inferredType)
				&& !IsPoisoned(node->rhs->inferredType))
			{
				Error(context, node, "operator '%s': both operands must be 'bool', but they are '%s' and '%s'",
					  GetBinaryOpSymbol(node->op),
					  TypeToString(node->lhs->inferredType),
					  TypeToString(node->rhs->inferredType));
			}
		} break;
	}
}

void AnalyzeExpression(Node *baseNode, SemanticContext *context,
					   Type expectedType, ExpressionContext expressionContext)
{
	//
	// Assert that AnalyzeExpression() is called on every node only exactly once.
	//
	// If there's a situation where we want to just call AnalyzeExpression() on
	// a bunch of nodes and some of them have already been analyzed, then we can
	// make this be a no-op.
	// 
	// NOTE: if a node is a NodeKind_Var and it has already been resolved to a
	// local variable, then doing AnalyzeExpression() again can override it to a
	// different variable.
	//
	Assert(baseNode->inferredType.kind == TypeKind_Unknown);

	switch (baseNode->kind)
	{
		default:
		{
			Assert(false);
		} break;

		case NodeKind_Int64Literal:
		{
			baseNode->inferredType.kind = TypeKind_Int64;
		} break;

		case NodeKind_Float32Literal:
		{
			baseNode->inferredType.kind = TypeKind_Float32;
		} break;

		case NodeKind_Float64Literal:
		{
			baseNode->inferredType.kind = TypeKind_Float64;
		} break;

		case NodeKind_NullLiteral:
		{
			local_persist Type voidType = { TypeKind_Void };

			baseNode->inferredType.kind = TypeKind_Pointer;
			baseNode->inferredType.pointee = &voidType;
		} break;

		case NodeKind_String:
		{
			StringNode *node = As<StringNode>(baseNode);

			if (expectedType.kind == TypeKind_Pointer
				&& expectedType.pointee->kind == TypeKind_UInt8)
			{
				string value = node->value;
				int uniqueId = node->uniqueId;

				CStringNode *newNode = ReinterpretNode<CStringNode>(node);
				newNode->value = value;
				newNode->uniqueId = uniqueId;

				AnalyzeExpression(newNode, context);

				break;
			}

			node->inferredType.kind = TypeKind_Struct;
			node->inferredType.name = "string";

			ResolveType(&node->inferredType, context, node);

			GenerateStringLiteral literal = {};
			literal.value = node->value;
			literal.uniqueLabelId = node->uniqueId;

			Append(&context->stringLiterals, literal);
		} break;

		case NodeKind_CString:
		{
			CStringNode *node = As<CStringNode>(baseNode);

			node->inferredType.kind = TypeKind_Pointer;

			local_persist Type uint8Type = { TypeKind_UInt8 };
			node->inferredType.pointee = &uint8Type;

			GenerateCStringLiteral literal = {};
			literal.value = node->value;
			literal.uniqueLabelId = node->uniqueId;

			Append(&context->cstringLiterals, literal);
		} break;

		case NodeKind_BoolLiteral:
		{
			baseNode->inferredType.kind = TypeKind_Bool;
		} break;

		case NodeKind_Sizeof:
		{
			SizeofNode *node = As<SizeofNode>(baseNode);

			int size = 0;

			if (node->what)
			{
				Assert(node->type.kind == TypeKind_Unknown);

				AnalyzeExpression(node->what, context);
				size = SizeOfType(node->what->inferredType);
			}
			else
			{
				Assert(node->type.kind != TypeKind_Unknown);

				ResolveType(&node->type, context, node);
				size = SizeOfType(node->type);
			}

			Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(node);
			newNode->inferredType.kind = TypeKind_Int64;
			newNode->value = size;
		} break;

		case NodeKind_Binary:
		{
			AnalyzeBinaryExpression(baseNode, context, expectedType);
		} break;

		case NodeKind_Unary:
		{
			UnaryNode *node = As<UnaryNode>(baseNode);

			AnalyzeExpression(node->expr, context);

			bool good = false;

			if (node->op == UnaryOp_Negate)
			{
				good = (IsSignedInteger(node->expr->inferredType)
						|| IsFloatingPoint(node->expr->inferredType));
				if (good)
				{
					node->inferredType = node->expr->inferredType;
				}
			}
			else if (node->op == UnaryOp_BitNegate)
			{
				good = (IsInteger(node->expr->inferredType));
				if (good)
				{
					node->inferredType = node->expr->inferredType;
				}
			}
			else if (node->op == UnaryOp_LogicalNot)
			{
				// TODO: check strings for truthiness
				// if !str {}
				good = (node->expr->inferredType.kind == TypeKind_Bool);
				if (good)
				{
					node->inferredType.kind = TypeKind_Bool;
				}
			}
			else
			{
				Assert(false);
			}

			if (!good)
			{
				if (!IsPoisoned(node->expr->inferredType))
				{
					Error(context, node->expr,
						  "operator '%s': invalid operand '%s'",
						  GetUnaryOpSymbol(node->op),
						  TypeToString(node->expr->inferredType));
				}
			}
		} break;

		case NodeKind_Var:
		{
			VarNode *node = As<VarNode>(baseNode);

			Entity *entity = LookupEntity(context->currentScope, node->name);
			if (entity)
			{
				switch (entity->kind)
				{
					case EntityKind_LocalVar:
					case EntityKind_GlobalVar:
					{
						node->stackOffset = entity->variable.stackOffset;
						node->inferredType = entity->variable.type;
						node->isGlobal = (entity->kind == EntityKind_GlobalVar);
					} break;

					case EntityKind_Constant:
					{
						switch (entity->constant.kind)
						{
							case ConstantKind_Int64:
							{
								Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(node);
								newNode->inferredType.kind = TypeKind_Int64;
								newNode->value = entity->constant.int64Value;
							} break;

							case ConstantKind_Float32:
							{
								Float32LiteralNode *newNode = ReinterpretNode<Float32LiteralNode>(node);
								newNode->inferredType.kind = TypeKind_Float32;
								newNode->value = entity->constant.float32Value;
							} break;

							case ConstantKind_Float64:
							{
								Float64LiteralNode *newNode = ReinterpretNode<Float64LiteralNode>(node);
								newNode->inferredType.kind = TypeKind_Float64;
								newNode->value = entity->constant.float64Value;
							} break;

							case ConstantKind_Bool:
							{
								BoolLiteralNode *newNode = ReinterpretNode<BoolLiteralNode>(node);
								newNode->inferredType.kind = TypeKind_Bool;
								newNode->value = entity->constant.boolValue;
							} break;
						}
					} break;

					case EntityKind_Macro:
					{
						if (entity->macroDecl->isExpressionMacro)
						{
							InstantiateContext instContext = {};
							instContext.arena = context->arena;
							instContext.macroDecl = entity->macroDecl;
							instContext.uniqueId = ++context->macroInstantiationUniqueId;

							Node *instantiated = InstantiateMacro(entity->macroDecl->body, &instContext);

							ProxyNode *newNode = ReinterpretNode<ProxyNode>(node);
							newNode->proxy = instantiated;

							// do not forget to pass every parameter of AnalyzeExpression() here
							AnalyzeExpression(newNode, context, expectedType, expressionContext);
						}
						else
						{
							MacroRefNode *newNode = ReinterpretNode<MacroRefNode>(node);
							newNode->macroDecl = entity->macroDecl;

							if (expressionContext != ExpressionContext_Callee)
							{
								Error(context, newNode, "macro '%s' must be called", entity->name);
							}
						}
					} break;

					case EntityKind_Function:
					{
						entity->function.numTimesReferenced++;

						ProcRefNode *newNode = ReinterpretNode<ProcRefNode>(node);
						newNode->linkName = entity->function.linkName;
						newNode->function = &entity->function;
						newNode->inferredType.kind = TypeKind_Proc;
						newNode->inferredType.procInfo = entity->function.info;

						ResolveType(&newNode->inferredType, context, node);
					} break;

					case EntityKind_Type:
					{
						TypeRefNode *newNode = ReinterpretNode<TypeRefNode>(node);
						newNode->type = &entity->type;

						if (expressionContext != ExpressionContext_FieldOperand)
						{
							Error(context, newNode, "cannot use type '%s' as a value", entity->name);
						}
					} break;
				}
			}
			else
			{
				Error(context, node, "'%s': undeclared identifier", node->name);
			}
		} break;

		case NodeKind_Call:
		{
			CallNode *node = As<CallNode>(baseNode);

			AnalyzeExpression(node->callee, context, {}, ExpressionContext_Callee);

			if (node->callee->kind == NodeKind_MacroRef)
			{
				MacroDeclNode *macroDecl = As<MacroRefNode>(node->callee)->macroDecl;

				InstantiateContext instContext = {};
				instContext.arena = context->arena;
				instContext.macroDecl = macroDecl;
				instContext.uniqueId = ++context->macroInstantiationUniqueId;
				instContext.arguments = node->arguments;

				List<Node> statements = {};

				if (!macroDecl->dontBind)
				{
					for (int i = 0; i < node->arguments.count; i++)
					{
						string name = FormatString(GetArenaAllocator(context->arena), "$arg_%d_%d", i, instContext.uniqueId);

						VarDeclNode *varDecl = MakeNode<VarDeclNode>(node->location, context->arena);
						varDecl->name = name;
						varDecl->expr = node->arguments[i];
						varDecl->type.kind = TypeKind_InferMe;

						Append(&statements, varDecl);
					}
				}

				{
					Node *instantiated = InstantiateMacro(macroDecl->body, &instContext);
					Append(&statements, instantiated);
				}

				BlockNode *newNode = ReinterpretNode<BlockNode>(node);
				newNode->statements = statements;

				AnalyzeBlock(newNode, context);

				break;
			}

			if (node->callee->inferredType.kind != TypeKind_Proc)
			{
				if (!IsPoisoned(node->callee->inferredType))
				{
					Error(context, node->callee, "cannot call a value of type '%s'",
						  TypeToString(node->callee->inferredType));
				}
				break;
			}

			node->signature = node->callee->inferredType.procInfo;

			if (node->callee->kind == NodeKind_ProcRef)
			{
				ProcRefNode *procRef = As<ProcRefNode>(node->callee);
				ProcDeclNode *functionDeclaration = procRef->function->declaration;

				node->linkName = procRef->linkName;
				Assert(node->linkName); // must not be empty

				for (usize paramIndex = 0;
					 paramIndex < functionDeclaration->params.count;
					 paramIndex++)
				{
					if (paramIndex == node->arguments.count)
					{
						if (functionDeclaration->params[paramIndex]->defaultValue)
						{
							Node *argument = CopyAST(functionDeclaration->params[paramIndex]->defaultValue, context->arena);
							Append(&node->arguments, argument);
						}
					}
				}
			}
			else
			{
				node->calleeSlotOffset = AllocateStackSpace(&context->frame, node->callee->inferredType);
			}

			bool good = ((node->signature->isVariadic)
						 ? (node->arguments.count >= node->signature->params.count)
						 : (node->arguments.count == node->signature->params.count));
			if (!good)
			{
				Error(context, node,
					  "cannot call: expected %s%d argument%s, but %d %s given",
					  node->signature->isVariadic ? "at least " : "",
					  (int)node->signature->params.count,
					  (node->signature->params.count == 1) ? "" : "s",
					  (int)node->arguments.count,
					  (node->arguments.count == 1) ? "was" : "were");
				break;
			}

			for (usize i = 0;
				 i < node->signature->params.count;
				 i++)
			{
				// TODO: the nodeForError argument is wrong here
				ResolveType(&node->signature->params[i].type, context, node);
			}

			ResolveType(&node->signature->returnType, context, node);

			for (usize i = 0;
				 i < node->arguments.count;
				 i++)
			{
				Type _expectedType = ((i < node->signature->params.count)
									  ? node->signature->params[i].type
									  : Type{});

				if (node->arguments[i]->inferredType.kind != TypeKind_Unknown)
				{
					// this argument came from default args and it's already analyzed
				}
				else
				{
					AnalyzeExpression(node->arguments[i], context, _expectedType);
				}
			}

			for (usize i = 0;
				 i < node->signature->params.count;
				 i++)
			{
				Node *expr = node->arguments[i];

				if (CanImplicitlyCast(&node->signature->params[i].type, expr, context))
				{
					if (!IsRegisterSized(node->signature->params[i].type))
					{
						expr->paramCopyOffset = AllocateStackSpace(&context->frame, node->signature->params[i].type);
					}
				}
				else
				{
					if (!IsPoisoned(expr->inferredType)
						&& !IsPoisoned(node->signature->params[i].type))
					{
						Error(context, expr,
							  "cannot pass '%s' as argument %d: expected '%s'",
							  TypeToString(expr->inferredType),
							  (int)(i + 1),
							  TypeToString(node->signature->params[i].type));
					}
				}
			}

			node->inferredType = node->signature->returnType;

			if (!IsRegisterSized(node->inferredType))
			{
				// TODO: is this alignment correct?
				context->frame.stackSize = (int)AlignForward(context->frame.stackSize, 16);
				node->returnSlotOffset = AllocateStackSpace(&context->frame, node->inferredType);
			}
			else if (node->inferredType.kind == TypeKind_Struct || node->inferredType.kind == TypeKind_Array)
			{
				// Field access and subscripting need an address even for register returns.
				node->returnSlotOffset = AllocateStackSpace(&context->frame, node->inferredType);
			}
		} break;

		case NodeKind_AddressOf:
		{
			AddressOfNode *node = As<AddressOfNode>(baseNode);

			AnalyzeExpression(node->what, context);

			if (IsLValue(node->what))
			{
				node->inferredType.kind = TypeKind_Pointer;
				node->inferredType.pointee = &node->what->inferredType;
			}
			else
			{
				Error(context, node->what, "cannot take the address of this expression");
				Note(context, node->what, "the operand of '&' must be a variable, a field, an array element or a dereference");
			}
		} break;

		case NodeKind_Deref:
		{
			DerefNode *node = As<DerefNode>(baseNode);

			AnalyzeExpression(node->what, context);

			if (node->what->inferredType.kind == TypeKind_Pointer)
			{
				node->inferredType = *node->what->inferredType.pointee;

				ResolveType(&node->inferredType, context, node);
			}
			else
			{
				if (!IsPoisoned(node->what->inferredType))
				{
					Error(context, node->what, "cannot dereference '%s': it is not a pointer",
						  TypeToString(node->what->inferredType));
				}
			}
		} break;

		case NodeKind_FieldAccess:
		{
			FieldAccessNode *node = As<FieldAccessNode>(baseNode);

			if (!node->expr)
			{
				// implicit enum
				// color: Color = .Red;
				
				if (expectedType.kind == TypeKind_Enum)
				{
					EnumeratorInfo *enumerator = FindEnumerator(expectedType.enumInfo, node->fieldName);
					if (enumerator)
					{
						Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(node);
						newNode->inferredType = expectedType;
						newNode->value = enumerator->value;
					}
					else
					{
						Error(context, node, "enum '%s' has no enumerator '%s'",
							  expectedType.enumInfo->name, node->fieldName);
					}
				}
				else if (expectedType.kind == TypeKind_Unknown || expectedType.kind == TypeKind_InferMe)
				{
					Error(context, node, "cannot infer the enum type of '.%s' here", node->fieldName);
					Note(context, node, "there is no expected enum type in this context, write the enum name explicitly");
				}
				else
				{
					Error(context, node, "cannot use '.%s' here: expected type is '%s', not an enum",
						  node->fieldName, TypeToString(expectedType));
				}

				break;
			}

			AnalyzeExpression(node->expr, context, {}, ExpressionContext_FieldOperand);

			if (node->expr->kind == NodeKind_ProcRef)
			{
				if (node->fieldName == "frame_size")
				{
					int frameSize = As<ProcRefNode>(node->expr)->function->frameSize;

					if (frameSize != -1)
					{
						Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(node);
						newNode->inferredType.kind = TypeKind_Int64;
						newNode->value = frameSize;
					}
					else
					{
						Error(context, node, "unable to retrieve the frame size of this function");
						Note(context, node, "out of order compilation is not implemented");
					}
				}
				else
				{
					Error(context, node, "this entity has no field '%s'", node->fieldName);
				}

				break;
			}

			if (node->expr->kind == NodeKind_TypeRef)
			{
				Type *type = As<TypeRefNode>(node->expr)->type;
				if (type->kind == TypeKind_Enum)
				{
					if (type->enumInfo)
					{
						EnumeratorInfo *enumerator = FindEnumerator(type->enumInfo, node->fieldName);
						if (enumerator)
						{
							Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(node);
							newNode->inferredType = *type;
							newNode->value = enumerator->value;
						}
						else
						{
							Error(context, node, "enum '%s' has no enumerator '%s'", type->name, node->fieldName);
						}
					}
					else
					{
						Error(context, node, "cannot use incomplete enum type '%s'", type->name);
					}
				}
				else
				{
					Error(context, node, "this entity has no field '%s'", node->fieldName);
				}

				break;
			}

			auto HandleField = [&](Type *type) -> void
			{
				switch (type->kind)
				{
					default:
					{
						Assert(false);
					} break;

					case TypeKind_Struct:
					{
						StructField *field = FindField(type->structInfo, node->fieldName);
						if (field)
						{
							node->inferredType = field->type;
							node->fieldOffset = field->offset;
						}
						else
						{
							Error(context, node, "struct '%s' has no field '%s'", type->structInfo->name, node->fieldName);
						}
					} break;

					case TypeKind_Slice:
					{
						if (node->fieldName == "data")
						{
							node->inferredType.kind = TypeKind_Pointer;
							node->inferredType.pointee = type->array.elementType;
							node->fieldOffset = 0;
						}
						else if (node->fieldName == "count")
						{
							node->inferredType.kind = TypeKind_Int64;
							node->fieldOffset = 8;
						}
						else
						{
							Error(context, node, "a slice has no field '%s'", node->fieldName);
						}
					} break;

					case TypeKind_Array:
					{
						if (node->fieldName == "count")
						{
							int arrayLength = type->array.length;
							Assert(arrayLength != 0);

							Int64LiteralNode *newNode = ReinterpretNode<Int64LiteralNode>(node);
							newNode->inferredType.kind = TypeKind_Int64;
							newNode->value = arrayLength;
						}
						else if ((node->fieldName == "x" || node->fieldName == "r")
								 && type->array.length >= 1)
						{
							node->inferredType = *type->array.elementType;
							node->fieldOffset = 0;
						}
						else if ((node->fieldName == "y" || node->fieldName == "g")
								 && type->array.length >= 2)
						{
							node->inferredType = *type->array.elementType;
							node->fieldOffset = 1*SizeOfType(*type->array.elementType);
						}
						else if ((node->fieldName == "z" || node->fieldName == "b")
								 && type->array.length >= 3)
						{
							node->inferredType = *type->array.elementType;
							node->fieldOffset = 2*SizeOfType(*type->array.elementType);
						}
						else if ((node->fieldName == "w" || node->fieldName == "a")
								 && type->array.length >= 4)
						{
							node->inferredType = *type->array.elementType;
							node->fieldOffset = 3*SizeOfType(*type->array.elementType);
						}
						else
						{
							Error(context, node, "an array has no field '%s'", node->fieldName);
						}
					} break;

					case TypeKind_DynamicArray:
					{
						if (node->fieldName == "data")
						{
							node->inferredType.kind = TypeKind_Pointer;
							node->inferredType.pointee = type->array.elementType;
							node->fieldOffset = 0;
						}
						else if (node->fieldName == "count")
						{
							node->inferredType.kind = TypeKind_Int64;
							node->fieldOffset = 8;
						}
						else if (node->fieldName == "capacity")
						{
							node->inferredType.kind = TypeKind_Int64;
							node->fieldOffset = 16;
						}
						else
						{
							Error(context, node, "a dynamic array has no field '%s'", node->fieldName);
						}
					} break;
				}
			};

			if (node->expr->inferredType.kind == TypeKind_Struct
				|| node->expr->inferredType.kind == TypeKind_Slice
				|| node->expr->inferredType.kind == TypeKind_Array
				|| node->expr->inferredType.kind == TypeKind_DynamicArray)
			{
				HandleField(&node->expr->inferredType);
			}
			else if (node->expr->inferredType.kind == TypeKind_Pointer)
			{
				// auto dereference
				// pointer.field

				if (node->expr->inferredType.pointee->kind == TypeKind_Struct
					|| node->expr->inferredType.pointee->kind == TypeKind_Slice
					|| node->expr->inferredType.pointee->kind == TypeKind_Array
					|| node->expr->inferredType.pointee->kind == TypeKind_DynamicArray)
				{
					ResolveType(node->expr->inferredType.pointee, context, node->expr);

					HandleField(node->expr->inferredType.pointee);
				}
				else
				{
					Error(context, node->expr,
						  "cannot access field '%s': it is not a pointer to a struct",
						  node->fieldName);
				}
			}
			else
			{
				if (!IsPoisoned(node->expr->inferredType))
				{
					Error(context, node->expr, "cannot access field '%s' of '%s': it is not a struct",
						  node->fieldName,
						  TypeToString(node->expr->inferredType));
				}
			}
		} break;

		case NodeKind_Subscript:
		{
			SubscriptNode *node = As<SubscriptNode>(baseNode);

			AnalyzeExpression(node->arrayExpr, context);
			AnalyzeExpression(node->indexExpr, context);

			bool good = (IsInteger(node->indexExpr->inferredType)
						 || node->indexExpr->inferredType.kind == TypeKind_Enum);
			if (!good)
			{
				if (!IsPoisoned(node->indexExpr->inferredType))
				{
					Error(context, node->indexExpr,
						  "array index must be an integer, but it is '%s'",
						  TypeToString(node->indexExpr->inferredType));
				}
				break;
			}

			if (node->arrayExpr->inferredType.kind == TypeKind_Pointer)
			{
				node->inferredType = *node->arrayExpr->inferredType.pointee;
			}
			else if (node->arrayExpr->inferredType.kind == TypeKind_Array
					 || node->arrayExpr->inferredType.kind == TypeKind_Slice
					 || node->arrayExpr->inferredType.kind == TypeKind_DynamicArray)
			{
				node->inferredType = *node->arrayExpr->inferredType.array.elementType;
			}
			else
			{
				if (!IsPoisoned(node->arrayExpr->inferredType))
				{
					Error(context, node->arrayExpr,
						  "cannot index '%s': it is not an array or a pointer",
						  TypeToString(node->arrayExpr->inferredType));
				}
				break;
			}

			if (node->arrayExpr->inferredType.kind == TypeKind_Array)
			{
				int arrayLength = node->arrayExpr->inferredType.array.length;

				i64 index;
				if (TryEvaluateConstantExpressionInt(node->indexExpr, context, &index))
				{
					if (!(index >= 0 && index < arrayLength))
					{
						Error(context, node, "index '%lld' is out of bounds", index);
					}
				}
			}
		} break;

		case NodeKind_Cast:
		{
			CastNode *node = As<CastNode>(baseNode);

			AnalyzeExpression(node->what, context);

			ResolveType(&node->targetType, context, node);

			if (CanExplicitlyCast(node->targetType, node->what->inferredType))
			{
				node->inferredType = node->targetType;
			}
			else
			{
				if (!IsPoisoned(node->what->inferredType)
					&& !IsPoisoned(node->targetType))
				{
					Error(context, node, "cannot cast '%s' to '%s'",
						  TypeToString(node->what->inferredType),
						  TypeToString(node->targetType));
				}
			}
		} break;

		case NodeKind_Proxy:
		{
			ProxyNode *node = As<ProxyNode>(baseNode);

			// do not forget to pass every parameter of AnalyzeExpression() here
			AnalyzeExpression(node->proxy, context, expectedType, expressionContext);

			node->inferredType = node->proxy->inferredType;
		} break;

		case NodeKind_ProcRef:
		{
			// do nothing
		} break;
	}
}

internal void
AnalyzeStatement(Node *baseNode, SemanticContext *context)
{
	switch (baseNode->kind)
	{
		default:
		{
			AnalyzeExpression(baseNode, context);
		} break;

		case NodeKind_VarDecl:
		{
			VarDeclNode *node = As<VarDeclNode>(baseNode);

			ResolveType(&node->type, context, node);

			if (node->expr)
			{
				AnalyzeExpression(node->expr, context, node->type);

				if (node->type.kind == TypeKind_InferMe)
				{
					if (node->expr->inferredType.kind != TypeKind_Unknown)
					{
						node->type = node->expr->inferredType;
					}
					else
					{
						// unable to infer the type
					}
				}
			}

			if (node->type.kind == TypeKind_Void)
			{
				Error(context, node, "cannot declare variable '%s' of type 'void'", node->name);
				break;
			}

			Entity *entity = DeclareLocalVar(context, node, node->name, node->type);
			if (!entity)
			{
				break;
			}

			node->stackOffset = entity->variable.stackOffset;

			if (node->expr)
			{
				if (!CanImplicitlyCast(&entity->variable.type, node->expr, context))
				{
					if (!IsPoisoned(node->expr->inferredType)
						&& !IsPoisoned(entity->variable.type))
					{
						Error(context, node->expr,
							  "cannot initialize '%s' of type '%s' with a value of type '%s'",
							  node->name,
							  TypeToString(entity->variable.type),
							  TypeToString(node->expr->inferredType));
					}
				}
			}
		} break;

		case NodeKind_Assign:
		{
			AssignNode *node = As<AssignNode>(baseNode);

			AnalyzeExpression(node->lhs, context);
			AnalyzeExpression(node->rhs, context, node->lhs->inferredType);

			if (IsLValue(node->lhs))
			{
				if (!CanImplicitlyCast(&node->lhs->inferredType, node->rhs, context))
				{
					if (!IsPoisoned(node->rhs->inferredType)
						&& !IsPoisoned(node->lhs->inferredType))
					{
						Error(context, node->rhs, "cannot assign a value of type '%s' to '%s'",
							  TypeToString(node->rhs->inferredType),
							  TypeToString(node->lhs->inferredType));
					}
				}
			}
			else
			{
				Error(context, node->lhs, "cannot assign to this expression");
				Note(context, node->lhs, "the left side of '=' must be a variable, a field, an array element or a dereference");
			}
		} break;

		case NodeKind_If:
		{
			IfNode *node = As<IfNode>(baseNode);

			if (node->elseBlock)
			{
				AnalyzeExpression(node->condition, context);
				AnalyzeStatement(node->thenBlock, context);
				AnalyzeStatement(node->elseBlock, context);
			}
			else
			{
				AnalyzeExpression(node->condition, context);
				AnalyzeStatement(node->thenBlock, context);
			}

			if (node->condition->inferredType.kind != TypeKind_Bool)
			{
				if (!IsPoisoned(node->condition->inferredType))
				{
					Error(context, node->condition,
						  "'if' condition must be of type 'bool', but it is '%s'",
						  TypeToString(node->condition->inferredType));
				}
			}
		} break;

		case NodeKind_While:
		{
			WhileNode *node = As<WhileNode>(baseNode);

			AnalyzeExpression(node->condition, context);

			Node *saveCurrentLoop = context->currentLoop;
			context->currentLoop = node;

			AnalyzeStatement(node->body, context);

			context->currentLoop = saveCurrentLoop;

			if (node->condition->inferredType.kind != TypeKind_Bool)
			{
				if (!IsPoisoned(node->condition->inferredType))
				{
					Error(context, node->condition,
						  "'while' condition must be of type 'bool', but it is '%s'",
						  TypeToString(node->condition->inferredType));
				}
			}
		} break;

		case NodeKind_For:
		{
			ForNode *node = As<ForNode>(baseNode);

			ScopeState scopeState = EnterScope(context);

			if (node->init)
			{
				AnalyzeStatement(node->init, context);
			}

			if (node->cond)
			{
				AnalyzeExpression(node->cond, context);

				if (node->cond->inferredType.kind != TypeKind_Bool)
				{
					if (!IsPoisoned(node->cond->inferredType))
					{
						Error(context, node->cond,
							  "'for' condition must be of type 'bool', but it is '%s'",
							  TypeToString(node->cond->inferredType));
					}
				}
			}

			if (node->incr)
			{
				AnalyzeStatement(node->incr, context);
			}

			Node *saveCurrentLoop = context->currentLoop;
			context->currentLoop = node;

			AnalyzeStatement(node->body, context);

			context->currentLoop = saveCurrentLoop;

			LeaveScope(context, scopeState);
		} break;

		case NodeKind_Block:
		{
			AnalyzeBlock(baseNode, context);
		} break;

		case NodeKind_Return:
		{
			ReturnNode *node = As<ReturnNode>(baseNode);

			bool good = false;
			Type exprType = {};

			if (node->expr)
			{
				AnalyzeExpression(node->expr, context, context->currentFunction->returnType);

				good = CanImplicitlyCast(&context->currentFunction->returnType, node->expr, context);
				exprType = node->expr->inferredType;
			}
			else
			{
				good = (context->currentFunction->returnType.kind == TypeKind_Void);
				exprType.kind = TypeKind_Void;
			}

			if (!good)
			{
				if (!IsPoisoned(exprType)
					&& !IsPoisoned(context->currentFunction->returnType))
				{
					Error(context, node,
						  "cannot return a value of type '%s' from '%s': its return type is '%s'",
						  TypeToString(exprType),
						  context->currentFunction->name,
						  TypeToString(context->currentFunction->returnType));
				}
			}
		} break;

		case NodeKind_Yield:
		{
			YieldNode *node = As<YieldNode>(baseNode);

			if (context->currentFunction->isCoroutine)
			{
				node->yieldIndex = ++context->currentFunction->yieldIndex;
			}
			else
			{
				Error(context, baseNode, "'yield' is not allowed in a function that was not marked with '#coroutine'");
			}
		} break;

		case NodeKind_Break:
		{
			if (!(context->currentLoop
				  && (context->currentLoop->kind == NodeKind_While
					  || context->currentLoop->kind == NodeKind_For)))
			{
				Error(context, baseNode, "'break' is only allowed in 'while' and 'for' loops");
			}
		} break;

		case NodeKind_Continue:
		{
			if (!(context->currentLoop
				  && (context->currentLoop->kind == NodeKind_While
					  || context->currentLoop->kind == NodeKind_For)))
			{
				Error(context, baseNode, "'continue' is only allowed in 'while' and 'for' loops");
			}
		} break;

		case NodeKind_Defer:
		{
			DeferNode *node = As<DeferNode>(baseNode);

			AnalyzeStatement(node->what, context);
		} break;

		case NodeKind_Switch:
		{
			SwitchNode *node = As<SwitchNode>(baseNode);

			AnalyzeExpression(node->expr, context);

			if (!(IsInteger(node->expr->inferredType)
				  || node->expr->inferredType.kind == TypeKind_Enum))
			{
				Error(context, node->expr, "switch expression must be an integer or an enum");
				break;
			}

			for (CaseNode *caseNode : node->cases)
			{
				AnalyzeStatement(caseNode->body, context);

				if (caseNode->label)
				{
					AnalyzeExpression(caseNode->label, context, node->expr->inferredType);

					i64 result;
					if (TryEvaluateConstantExpressionInt(caseNode->label, context, &result))
					{
						caseNode->labelValue = result;
					}
					else
					{
						Error(context, caseNode->label, "case label must be constant");
					}
				}
				else
				{
					// it's the default case
				}
			}
		} break;

		case NodeKind_RangeBasedFor:
		{
			RangeBasedForNode *node = As<RangeBasedForNode>(baseNode);

			string macroName = (node->inclusiveUpperBound
								? string{"__range_based_for_expansion_inclusive"}
								: string{"__range_based_for_expansion_exclusive"});

			// use globalScope instead of currentScope here
			Entity *macroEntity = LookupEntity(context->globalScope, macroName);
			Assert(macroEntity);
			Assert(macroEntity->kind == EntityKind_Macro);

			Node *itExpr = MakeVarNode(node->location, node->iteratorName, context->arena);

			Node *arguments[4] =
			{
				node->from,
				node->to,
				itExpr,
				node->body,
			};

			InstantiateContext instContext = {};
			instContext.arena = context->arena;
			instContext.macroDecl = macroEntity->macroDecl;
			instContext.uniqueId = ++context->macroInstantiationUniqueId;
			instContext.arguments = arguments;

			Node *instantiated = InstantiateMacro(macroEntity->macroDecl->body, &instContext);

			BlockNode *newNode = ReinterpretNode<BlockNode>(node);
			Append(&newNode->statements, instantiated);

			AnalyzeStatement(newNode, context);
		} break;

		case NodeKind_Foreach:
		{
			ForeachNode *node = As<ForeachNode>(baseNode);

			string macroName = (node->iterateByPointer
								? string{"__foreach_expansion_by_pointer"}
								: string{"__foreach_expansion_by_value"});

			// use globalScope instead of currentScope here
			Entity *macroEntity = LookupEntity(context->globalScope, macroName);
			Assert(macroEntity);
			Assert(macroEntity->kind == EntityKind_Macro);

			Node *itExpr = MakeVarNode(node->location, node->iteratorName, context->arena);

			Node *indexExpr = MakeVarNode(node->location, node->indexName, context->arena);

			Node *arguments[4] =
			{
				node->what,
				itExpr,
				indexExpr,
				node->body,
			};

			InstantiateContext instContext = {};
			instContext.arena = context->arena;
			instContext.macroDecl = macroEntity->macroDecl;
			instContext.uniqueId = ++context->macroInstantiationUniqueId;
			instContext.arguments = arguments;

			Node *instantiated = InstantiateMacro(macroEntity->macroDecl->body, &instContext);

			BlockNode *newNode = ReinterpretNode<BlockNode>(node);
			Append(&newNode->statements, instantiated);

			AnalyzeStatement(newNode, context);
		} break;

		case NodeKind_StaticAssert:
		{
			StaticAssertNode *node = As<StaticAssertNode>(baseNode);

			AnalyzeExpression(node->what, context);

			bool condition = EvaluateConstantExpressionBool(node->what, context);

			if (condition)
			{
				// success
			}
			else
			{
				if (node->message)
				{
					Error(context, node, "static assertion failed: %s", node->message);
				}
				else
				{
					Error(context, node, "static assertion failed");
				}
			}
		} break;
	}
}

internal bool
AlwaysReturns(Node *_node, SemanticContext *context)
{
	switch (_node->kind)
	{
		case NodeKind_Return: return true;

		case NodeKind_Block:
		{
			BlockNode *node = As<BlockNode>(_node);

			for (Node *statement : node->statements)
			{
				if (AlwaysReturns(statement, context))
				{
					return true;
				}
			}

			return false;
		} break;

		case NodeKind_If:
		{
			IfNode *node = As<IfNode>(_node);

			if (node->elseBlock)
			{
				if (AlwaysReturns(node->thenBlock, context)
					&& AlwaysReturns(node->elseBlock, context))
				{
					return true;
				}
			}

			return false;
		} break;

		case NodeKind_Switch:
		{
			SwitchNode *node = As<SwitchNode>(_node);

			// must have a default case
			if (!node->hasDefault)
			{
				return false;
			}

			for (CaseNode *_case : node->cases)
			{
				if (!AlwaysReturns(_case->body, context))
				{
					return false;
				}
			}

			return true;
		} break;

		case NodeKind_Proxy:
		{
			ProxyNode *node = As<ProxyNode>(_node);
			return AlwaysReturns(node->proxy, context);
		} break;

		default: return false;
	}
}

internal void
AnalyzeFunctionBodyPass(Node *baseNode, SemanticContext *context)
{
	switch (baseNode->kind)
	{
		default: {} break;

		case NodeKind_ProcDecl:
		{
			ProcDeclNode *node = As<ProcDeclNode>(baseNode);

			ResolveType(&node->returnType, context, node);

			for (auto *param : node->params)
			{
				ResolveType(&param->type, context, param);
			}

			// clear the stack frame for every function
			context->frame = {};

			ProcDeclNode *saveCurrentFunction = context->currentFunction;
			context->currentFunction = node;

			ScopeState scopeState = EnterScope(context);

			if (!IsRegisterSized(node->returnType))
			{
				local_persist Type voidType = { TypeKind_Void };

				Type voidPtrType = {};
				voidPtrType.kind = TypeKind_Pointer;
				voidPtrType.pointee = &voidType;

				// declare the hidden struct pointer, which is the first argument
				int stackOffset = AllocateStackSpace(&context->frame, voidPtrType);

				// TODO: [rbp - 8] is hardcoded everywhere else
				Assert(stackOffset == 8);
			}

			for (auto *param : node->params)
			{
				if (param->defaultValue)
				{
					AnalyzeExpression(param->defaultValue, context, param->type);

#if 0
					// uncomment this when "cannot use type inference for default function arguments" is fixed

					if (param->type.kind == TypeKind_InferMe)
					{
						if (param->defaultValue->inferredType.kind != TypeKind_Unknown)
						{
							param->type = param->defaultValue->inferredType;
						}
						else
						{
							// unable to infer the type
						}
					}
#endif
				}
			}

			for (auto *param : node->params)
			{
				Entity *paramEntity = DeclareLocalVar(context, param, param->name, param->type);
				if (paramEntity)
				{
					param->stackOffset = paramEntity->variable.stackOffset;
				}
			}

			if (node->body)
			{
				AnalyzeBlock(node->body, context);

				if (node->returnType.kind != TypeKind_Void)
				{
					if (!AlwaysReturns(node->body, context))
					{
						Error(context, node, "not all control paths in '%s' return a value", node->name);
					}
				}
			}
			else
			{
				// it's a foreign function
			}

			context->currentFunction = saveCurrentFunction;

			LeaveScope(context, scopeState);

			Entity *entity = LookupEntity(context->currentScope, node->name);
			Assert(entity);
			Assert(entity->kind == EntityKind_Function);

			node->function = &entity->function;

			if (node->body)
			{
				int stackSize = (int)AlignForward(context->frame.maxStackSize, 16);
				node->stackSize = stackSize;
				entity->function.frameSize = stackSize;
			}
		} break;

		case NodeKind_Block:
		{
			BlockNode *node = As<BlockNode>(baseNode);

			for (Node *it : node->statements)
			{
				AnalyzeFunctionBodyPass(it, context);
			}
		} break;
	}
}

internal void
ForwardDeclarePass(Node *baseNode, SemanticContext *context, Arena *arena)
{
	//
	// do forward-declarations for all types
	//

	switch (baseNode->kind)
	{
		default: {} break;

		case NodeKind_StructDecl:
		{
			StructDeclNode *node = As<StructDeclNode>(baseNode);

			Entity *entity = DeclareEntity(arena, context->currentScope, EntityKind_Type, node->name, node->location);
			if (entity)
			{
				entity->type.kind = TypeKind_Struct;
				entity->type.name = node->name;
				node->entity = entity;
			}
			else
			{
				Error(context, node, "'%s' is already declared in this scope", node->name);
			}
		} break;

		case NodeKind_EnumDecl:
		{
			EnumDeclNode *node = As<EnumDeclNode>(baseNode);

			Entity *entity = DeclareEntity(arena, context->currentScope, EntityKind_Type, node->name, node->location);
			if (entity)
			{
				entity->type.kind = TypeKind_Enum;
				entity->type.name = node->name;
				node->entity = entity;
			}
			else
			{
				Error(context, node, "'%s' is already declared in this scope", node->name);
			}
		} break;
	}
}

internal void
DefinitionPass(Node *baseNode, SemanticContext *context, Arena *arena)
{
	switch (baseNode->kind)
	{
		default:
		{
			Assert(false);
		} break;

		case NodeKind_ProcDecl:
		{
			ProcDeclNode *node = As<ProcDeclNode>(baseNode);

			ResolveType(&node->returnType, context, node);

			for (auto *param : node->params)
			{
				ResolveType(&param->type, context, node);
			}

			Entity *entity = DeclareEntity(arena, context->currentScope, EntityKind_Function, node->name, node->location);
			if (!entity)
			{
				Error(context, node, "'%s': redefinition", node->name);
				break;
			}

			Function *function = &entity->function;

			function->linkName = node->linkName;
			function->declaration = node;

			function->info = PushStruct<ProcInfo>(arena);
			function->info->returnType = node->returnType;
			function->info->isVariadic = node->isVariadic;
			function->info->isForeign = node->isForeign;
			function->info->isCoroutine = node->isCoroutine;
			function->info->params = PushSlice<ParamInfo>(arena, node->params.count);

			for (usize i = 0; i < node->params.count; i++)
			{
				function->info->params[i].type = node->params[i]->type;

				if (function->info->params[i].type.kind == TypeKind_InferMe)
				{
					// TODO: fix this
					Error(context, node, "cannot use type inference for default function arguments");
				}
			}
		} break;

		case NodeKind_StructDecl:
		{
			StructDeclNode *node = As<StructDeclNode>(baseNode);

			Type *type = &node->entity->type;

			type->structInfo = PushStruct<StructInfo>(arena);
			type->structInfo->name = node->name;

			int offset = 0;
			int maxFieldAlignment = 0;

			for (auto *field : node->fields)
			{
				if (FindField(type->structInfo, field->name))
				{
					Error(context, field, "struct '%s' already has a field '%s'",
						  node->name, field->name);
					continue;
				}

				ResolveType(&field->type, context, field);

				if (!IsComplete(field->type))
				{
					Error(context, field, "cannot use incomplete type");
					continue;
				}

				int size = SizeOfType(field->type);
				int alignment = AlignmentOfType(field->type);

				maxFieldAlignment = max(maxFieldAlignment, alignment);

				if (field->explicitSetOffset != -1)
				{
					offset = field->explicitSetOffset;
				}
				else
				{
					offset = (int)AlignForward(offset, alignment);
				}

				{
					auto *fieldInfo = PushStruct<StructField>(arena);
					fieldInfo->name = field->name;
					fieldInfo->type = field->type;
					fieldInfo->offset = offset;

					Append(&type->structInfo->fields, fieldInfo);
				}

				if (field->importMembers)
				{
					if (field->type.kind == TypeKind_Struct)
					{
						for (const auto *importField : field->type.structInfo->fields)
						{
							if (!FindField(type->structInfo, importField->name))
							{
								auto *fieldInfo = PushStruct<StructField>(arena);
								fieldInfo->name = importField->name;
								fieldInfo->type = importField->type;
								fieldInfo->offset = offset + importField->offset;

								Append(&type->structInfo->fields, fieldInfo);
							}
							else
							{
								Error(context, field, "struct already has field '%s'", importField->name);
							}
						}
					}
					else
					{
						Error(context, field, "cannot 'using' this field: it is not a struct");
					}
				}

				if (field->asField)
				{
					if (offset == 0)
					{
						type->structInfo->asFieldType = field->type;
					}
					else
					{
						Error(context, field, "'#as' field must have offset zero (it must be the first field of a struct)");
					}
				}

				offset += size;
			}

			if (offset == 0 && maxFieldAlignment == 0)
			{
				type->structInfo->size = 1;
				type->structInfo->alignment = 1;
			}
			else
			{
				type->structInfo->size = (int)AlignForward(offset, maxFieldAlignment);
				type->structInfo->alignment = maxFieldAlignment;
			}

			Assert(type->structInfo->size >= 1);
			Assert(type->structInfo->alignment >= 1);
		} break;

		case NodeKind_EnumDecl:
		{
			EnumDeclNode *node = As<EnumDeclNode>(baseNode);

			Type *type = &node->entity->type;

			type->enumInfo = PushStruct<EnumInfo>(arena);
			type->enumInfo->name = node->name;
			type->enumInfo->underlyingType = node->underlyingType;
			// TODO: maybe allocate from somewhere else since node->enumerators.count can be large
			type->enumInfo->enumerators = PushSlice<EnumeratorInfo>(arena, node->enumerators.count);

			i64 enumeratorValue = 0;

			usize i = 0;
			for (auto *enumerator : node->enumerators)
			{
				if (!FindEnumerator(type->enumInfo, enumerator->name))
				{
					if (enumerator->value)
					{
						AnalyzeExpression(enumerator->value, context);

						enumeratorValue = EvaluateConstantExpressionInt(enumerator->value, context);
					}

					type->enumInfo->enumerators[i].name = enumerator->name;
					type->enumInfo->enumerators[i].value = enumeratorValue++;
				}
				else
				{
					Error(context, enumerator,
						  "enum '%s' already has an enumerator '%s'",
						  node->name, enumerator->name);
				}

				i++;
			}
		} break;

		case NodeKind_ConstantDecl:
		{
			ConstantDeclNode *node = As<ConstantDeclNode>(baseNode);

			Entity *entity = DeclareEntity(context->arena, context->currentScope, EntityKind_Constant, node->name, node->location);
			if (!entity)
			{
				Error(context, node, "'%s' is already declared in this scope", node->name);
				break;
			}

			AnalyzeExpression(node->expr, context);

			entity->constant = EvaluateConstantExpression(node->expr, context);

			Type valueType = {};
			valueType.kind = ConstantKindToTypeKind(entity->constant.kind);

			if (node->type.kind != TypeKind_InferMe)
			{
				if (node->type.kind != valueType.kind)
				{
					Error(context, node,
						  "cannot assign a value of type '%s' to a constant of type '%s'",
						  TypeToString(valueType),
						  TypeToString(node->type));
				}
			}
		} break;

		case NodeKind_VarDecl:
		{
			VarDeclNode *node = As<VarDeclNode>(baseNode);

			ResolveType(&node->type, context, node);

			Entity *entity = DeclareEntity(context->arena, context->currentScope, EntityKind_GlobalVar, node->name, node->location);
			if (entity)
			{
				entity->variable.type = node->type;

				if (node->expr)
				{
					Error(context, node, "global variable initializer is not implemented");
				}
			}
			else
			{
				Error(context, node, "'%s': redefinition", node->name);
			}
		} break;

		case NodeKind_MacroDecl:
		{
			MacroDeclNode *node = As<MacroDeclNode>(baseNode);

			Entity *entity = DeclareEntity(context->arena, context->currentScope, EntityKind_Macro, node->name, node->location);
			if (entity)
			{
				entity->macroDecl = node;
			}
			else
			{
				Error(context, node, "'%s': redefinition", node->name);
			}
		} break;

		case NodeKind_Typedef:
		{
			TypedefNode *node = As<TypedefNode>(baseNode);

			ResolveType(&node->type, context, node);

			Entity *entity = DeclareEntity(context->arena, context->currentScope, EntityKind_Type, node->name, node->location);
			if (entity)
			{
				entity->type = node->type;
				entity->type.name = node->name;
			}
			else
			{
				Error(context, node, "'%s': redefinition", node->name);
			}
		} break;

		case NodeKind_Embed:
		{
			EmbedNode *node = As<EmbedNode>(baseNode);

			VarDeclNode varDecl = {};
			varDecl.kind = NodeKind_VarDecl;
			varDecl.location = node->location;
			varDecl.name = node->name;

			local_persist Type u8Type = {TypeKind_UInt8};

			varDecl.type.kind = TypeKind_Array;
			varDecl.type.array.length = (int)node->fileData.count;
			varDecl.type.array.elementType = &u8Type;

			DefinitionPass(&varDecl, context, arena);
		} break;

		case NodeKind_StaticIf:
		{
			StaticIfNode *node = As<StaticIfNode>(baseNode);

			AnalyzeExpression(node->condition, context);

			bool condition = EvaluateConstantExpressionBool(node->condition, context);

			auto Handle = [&](List<Node> statements) -> void
			{
				BlockNode *newNode = ReinterpretNode<BlockNode>(node);
				newNode->statements = statements;

				for (Node *it : newNode->statements)
				{
					ForwardDeclarePass(it, context, arena);
				}

				if (context->hadError)
				{
					return;
				}

				for (Node *it : newNode->statements)
				{
					DefinitionPass(it, context, arena);
				}
			};

			if (condition)
			{
				auto statements = node->thenBlock->statements;
				Handle(statements);
			}
			else
			{
				if (node->elseBlock)
				{
					auto statements = node->elseBlock->statements;
					Handle(statements);
				}
				else
				{
					// pass empty list
					Handle({});
				}
			}
		} break;

		case NodeKind_CompileOption:
		{
			CompileOptionNode *node = As<CompileOptionNode>(baseNode);

			switch (node->optionKind)
			{
				case CompileOptionKind_link_library:        {Append(&context->options->libraries, node->libPath);      } break;
				case CompileOptionKind_link_system_library: {Append(&context->options->systemLibraries, node->libPath);} break;
				case CompileOptionKind_use_vendor_lld:      {context->options->useVendorLld = true;                       } break;
				case CompileOptionKind_subsystem_console:   {context->options->subsystem = Subsystem_Console;             } break;
				case CompileOptionKind_subsystem_windows:   {context->options->subsystem = Subsystem_Windows;             } break;
			}
		} break;
	}
}

void SemanticPass(Node *_program, SemanticContext *context, Arena *arena)
{
	PROFILE_FUNCTION();

	context->globalScope = CreateScope(arena, nullptr, nullptr);
	context->currentScope = context->globalScope;

	BlockNode *program = As<BlockNode>(_program);

	for (Node *it : program->statements)
	{
		ForwardDeclarePass(it, context, arena);
	}

	if (context->hadError)
	{
		return;
	}

	for (Node *it : program->statements)
	{
		DefinitionPass(it, context, arena);
	}

	if (context->hadError)
	{
		return;
	}

	for (Node *it : program->statements)
	{
		AnalyzeFunctionBodyPass(it, context);
	}
}
