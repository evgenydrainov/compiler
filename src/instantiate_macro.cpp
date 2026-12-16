#include "instantiate_macro.h"

template <typename T>
internal T *
CopyBaseFields(Node *copyFrom, Arena *arena)
{
	Assert(copyFrom->kind == T::KIND);

	T *node = push_struct<T>(arena);

	node->inferredType = copyFrom->inferredType;
	node->location = copyFrom->location;
	node->kind = copyFrom->kind;
	node->paramCopyOffset = copyFrom->paramCopyOffset;

	return node;
}

Node *
InstantiateMacro(Node *baseNode, InstantiateContext *context)
{
	if (!baseNode)
	{
		return nullptr;
	}

	Arena *arena = context->arena;
	MacroDeclNode *decl = context->decl;

	switch (baseNode->kind)
	{
		case NodeKind_Binary:
		{
			BinaryNode *node = As<BinaryNode>(baseNode);

			BinaryNode *result = CopyBaseFields<BinaryNode>(node, arena);
			result->op = node->op;
			result->lhs = InstantiateMacro(node->lhs, context);
			result->rhs = InstantiateMacro(node->rhs, context);

			return result;
		} break;

		case NodeKind_Assign:
		{
			AssignNode *node = As<AssignNode>(baseNode);

			AssignNode *result = CopyBaseFields<AssignNode>(node, arena);
			result->lhs = InstantiateMacro(node->lhs, context);
			result->rhs = InstantiateMacro(node->rhs, context);

			return result;
		} break;

		case NodeKind_VarDecl:
		{
			VarDeclNode *node = As<VarDeclNode>(baseNode);

			if (decl)
			{
				for (int i = 0; i < decl->params.count; i++)
				{
					if (decl->params[i]->name == node->name)
					{
						if (decl->dontBind
							&& context->arguments[i]->kind == NodeKind_Var)
						{
							VarDeclNode *result = MakeNode<VarDeclNode>(node->location, arena);
							result->name = As<VarNode>(context->arguments[i])->name;
							result->expr = InstantiateMacro(node->expr, context);
							result->type = node->type;

							return result;
						}
						else
						{
							// TODO: do something
						}
					}
				}
			}

			VarDeclNode *result = CopyBaseFields<VarDeclNode>(node, arena);
			result->name = node->name;
			result->stackOffset = node->stackOffset;
			result->expr = InstantiateMacro(node->expr, context);
			result->type = node->type;
			result->isUninitialized = node->isUninitialized;

			return result;
		} break;

		case NodeKind_Var:
		{
			VarNode *node = As<VarNode>(baseNode);

			if (decl)
			{
				for (int i = 0; i < decl->params.count; i++)
				{
					if (decl->params[i]->name == node->name)
					{
						if (decl->dontBind)
						{
							InstantiateContext context2 = *context;
							context2.decl = nullptr;

							Node *result = InstantiateMacro(context->arguments[i], &context2);

							return result;
						}
						else
						{
							VarNode *result = MakeNode<VarNode>(node->location, arena);
							result->name = string_format(arena_allocator(arena), "$arg_%d_%d", i, context->uniqueId);

							return result;
						}
					}
				}
			}

			VarNode *result = CopyBaseFields<VarNode>(node, arena);
			result->name = node->name;
			result->stackOffset = node->stackOffset;
			result->isGlobal = node->isGlobal;

			return result;
		} break;

		case NodeKind_Int64Literal:
		{
			Int64LiteralNode *node = As<Int64LiteralNode>(baseNode);

			Int64LiteralNode *result = CopyBaseFields<Int64LiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Float32Literal:
		{
			Float32LiteralNode *node = As<Float32LiteralNode>(baseNode);

			Float32LiteralNode *result = CopyBaseFields<Float32LiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Float64Literal:
		{
			Float64LiteralNode *node = As<Float64LiteralNode>(baseNode);

			Float64LiteralNode *result = CopyBaseFields<Float64LiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Block:
		{
			BlockNode *node = As<BlockNode>(baseNode);

			BlockNode *result = CopyBaseFields<BlockNode>(node, arena);

			for (Node *it : node->statements)
			{
				Node *statement = InstantiateMacro(it, context);
				list_append(&result->statements, statement);
			}

			return result;
		} break;

		case NodeKind_If:
		{
			IfNode *node = As<IfNode>(baseNode);

			IfNode *result = CopyBaseFields<IfNode>(node, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->thenBlock = InstantiateMacro(node->thenBlock, context);
			result->elseBlock = InstantiateMacro(node->elseBlock, context);

			return result;
		} break;

		case NodeKind_While:
		{
			WhileNode *node = As<WhileNode>(baseNode);

			WhileNode *result = CopyBaseFields<WhileNode>(node, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->body = InstantiateMacro(node->body, context);

			return result;
		} break;

		case NodeKind_Call:
		{
			CallNode *node = As<CallNode>(baseNode);

			CallNode *result = CopyBaseFields<CallNode>(node, arena);
			result->callee = InstantiateMacro(node->callee, context);
			result->signature = node->signature;
			result->returnSlotOffset = node->returnSlotOffset;
			result->calleeSlotOffset = node->calleeSlotOffset;
			result->linkName = node->linkName;

			for (usize i = 0; i < node->arguments.count; i++)
			{
				Node *argument = InstantiateMacro(node->arguments[i], context);
				array_add(&result->arguments, argument);
			}

			return result;
		} break;

		case NodeKind_Return:
		{
			ReturnNode *node = As<ReturnNode>(baseNode);

			ReturnNode *result = CopyBaseFields<ReturnNode>(node, arena);
			result->expr = InstantiateMacro(node->expr, context);

			return result;
		} break;

		case NodeKind_BoolLiteral:
		{
			BoolLiteralNode *node = As<BoolLiteralNode>(baseNode);

			BoolLiteralNode *result = CopyBaseFields<BoolLiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_AddressOf:
		{
			AddressOfNode *node = As<AddressOfNode>(baseNode);

			AddressOfNode *result = CopyBaseFields<AddressOfNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_Deref:
		{
			DerefNode *node = As<DerefNode>(baseNode);

			DerefNode *result = CopyBaseFields<DerefNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_FieldAccess:
		{
			FieldAccessNode *node = As<FieldAccessNode>(baseNode);

			FieldAccessNode *result = CopyBaseFields<FieldAccessNode>(node, arena);
			result->expr = InstantiateMacro(node->expr, context);
			result->fieldName = node->fieldName;
			result->fieldOffset = node->fieldOffset;

			return result;
		} break;

		case NodeKind_Subscript:
		{
			SubscriptNode *node = As<SubscriptNode>(baseNode);

			SubscriptNode *result = CopyBaseFields<SubscriptNode>(node, arena);
			result->arrayExpr = InstantiateMacro(node->arrayExpr, context);
			result->indexExpr = InstantiateMacro(node->indexExpr, context);

			return result;
		} break;

		case NodeKind_String:
		{
			StringNode *node = As<StringNode>(baseNode);

			StringNode *result = CopyBaseFields<StringNode>(node, arena);
			result->value = node->value;
			result->uniqueId = node->uniqueId;

			return result;
		} break;

		case NodeKind_CString:
		{
			CStringNode *node = As<CStringNode>(baseNode);

			CStringNode *result = CopyBaseFields<CStringNode>(node, arena);
			result->value = node->value;
			result->uniqueId = node->uniqueId;

			return result;
		} break;

		case NodeKind_Unary:
		{
			UnaryNode *node = As<UnaryNode>(baseNode);

			UnaryNode *result = CopyBaseFields<UnaryNode>(node, arena);
			result->op = node->op;
			result->expr = InstantiateMacro(node->expr, context);

			return result;
		} break;

		case NodeKind_Cast:
		{
			CastNode *node = As<CastNode>(baseNode);

			CastNode *result = CopyBaseFields<CastNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);
			result->targetType = node->targetType;

			return result;
		} break;

		case NodeKind_Yield:
		{
			YieldNode *node = As<YieldNode>(baseNode);

			YieldNode *result = CopyBaseFields<YieldNode>(node, arena);
			result->yieldIndex = node->yieldIndex;

			return result;
		} break;

		case NodeKind_Break:
		{
			BreakNode *node = As<BreakNode>(baseNode);

			BreakNode *result = CopyBaseFields<BreakNode>(node, arena);

			return result;
		} break;

		case NodeKind_Continue:
		{
			ContinueNode *node = As<ContinueNode>(baseNode);

			ContinueNode *result = CopyBaseFields<ContinueNode>(node, arena);

			return result;
		} break;

		case NodeKind_For:
		{
			ForNode *node = As<ForNode>(baseNode);

			ForNode *result = CopyBaseFields<ForNode>(node, arena);
			result->init = InstantiateMacro(node->init, context);
			result->cond = InstantiateMacro(node->cond, context);
			result->incr = InstantiateMacro(node->incr, context);
			result->body = InstantiateMacro(node->body, context);

			return result;
		} break;

		case NodeKind_Defer:
		{
			DeferNode *node = As<DeferNode>(baseNode);

			DeferNode *result = CopyBaseFields<DeferNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_Case:
		{
			CaseNode *node = As<CaseNode>(baseNode);

			CaseNode *result = CopyBaseFields<CaseNode>(node, arena);
			result->label = InstantiateMacro(node->label, context);
			result->body = InstantiateMacro(node->body, context);
			result->labelValue = node->labelValue;
			result->isFallthrough = node->isFallthrough;

			return result;
		} break;

		case NodeKind_Switch:
		{
			SwitchNode *node = As<SwitchNode>(baseNode);

			SwitchNode *result = CopyBaseFields<SwitchNode>(node, arena);
			result->expr = InstantiateMacro(node->expr, context);
			result->hasDefault = node->hasDefault;

			for (CaseNode *it : node->cases)
			{
				Node *instantiated = InstantiateMacro(it, context);
				list_append(&result->cases, As<CaseNode>(instantiated));
			}

			return result;
		} break;

		case NodeKind_NullLiteral:
		{
			NullLiteralNode *node = As<NullLiteralNode>(baseNode);

			NullLiteralNode *result = CopyBaseFields<NullLiteralNode>(node, arena);

			return result;
		} break;

		case NodeKind_Sizeof:
		{
			SizeofNode *node = As<SizeofNode>(baseNode);

			SizeofNode *result = CopyBaseFields<SizeofNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_RangeBasedFor:
		{
			RangeBasedForNode *node = As<RangeBasedForNode>(baseNode);

			RangeBasedForNode *result = CopyBaseFields<RangeBasedForNode>(node, arena);
			result->iteratorName = node->iteratorName;
			result->from = InstantiateMacro(node->from, context);
			result->to = InstantiateMacro(node->to, context);
			result->body = InstantiateMacro(node->body, context);
			result->inclusiveUpperBound = node->inclusiveUpperBound;

			return result;
		} break;

		case NodeKind_Foreach:
		{
			ForeachNode *node = As<ForeachNode>(baseNode);

			ForeachNode *result = CopyBaseFields<ForeachNode>(node, arena);
			result->iteratorName = node->iteratorName;
			result->indexName = node->indexName;
			result->what = InstantiateMacro(node->what, context);
			result->body = InstantiateMacro(node->body, context);
			result->iterateByPointer = node->iterateByPointer;

			return result;
		} break;

		case NodeKind_ProcRef:
		{
			ProcRefNode *node = As<ProcRefNode>(baseNode);

			ProcRefNode *result = CopyBaseFields<ProcRefNode>(node, arena);
			result->linkName = node->linkName;
			result->function = node->function;

			return result;
		} break;

		case NodeKind_MacroRef:
		{
			MacroRefNode *node = As<MacroRefNode>(baseNode);

			MacroRefNode *result = CopyBaseFields<MacroRefNode>(node, arena);
			result->macro = node->macro;

			return result;
		} break;

		case NodeKind_Proxy:
		{
			ProxyNode *node = As<ProxyNode>(baseNode);

			return InstantiateMacro(node->proxy, context);
		} break;

		case NodeKind_StaticAssert:
		{
			StaticAssertNode *node = As<StaticAssertNode>(baseNode);

			StaticAssertNode *result = CopyBaseFields<StaticAssertNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);
			result->message = node->message;

			return result;
		} break;

		case NodeKind_StaticIf:
		{
			StaticIfNode *node = As<StaticIfNode>(baseNode);

			StaticIfNode *result = CopyBaseFields<StaticIfNode>(node, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->thenBlock = As<BlockNode>(InstantiateMacro(node->thenBlock, context));
			result->elseBlock = As<BlockNode>(InstantiateMacro(node->elseBlock, context));

			return result;
		} break;

		case NodeKind_ProcDecl:
		case NodeKind_Param:
		case NodeKind_StructDecl:
		case NodeKind_StructFieldDecl:
		case NodeKind_EnumDecl:
		case NodeKind_EnumeratorDecl:
		case NodeKind_ConstantDecl:
		case NodeKind_MacroDecl:
		case NodeKind_Typedef:
		case NodeKind_Embed:
		case NodeKind_CompileOption:
		{
			// these nodes shouldn't be able to appear in a macro instantiation
			Assert(false);
		} break;
	}

	Assert(false);
	return nullptr;
}
