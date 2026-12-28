#include "instantiate_macro.h"

template <typename T>
internal T *
CopyBaseFields(Node *copyFrom, Arena *arena)
{
	static_assert(sizeof(Node) == 88);

	Assert(copyFrom->kind == T::KIND);

	T *node = PushStruct<T>(arena);

	//
	// NOTE: Copying Node::next would make the new node point into the original
	// list, so do not copy this field.
	//
	node->inferredType = copyFrom->inferredType;
	node->location = copyFrom->location;
	node->kind = copyFrom->kind;
	node->paramCopyOffset = copyFrom->paramCopyOffset;

	return node;
}

Node *InstantiateMacro(Node *baseNode, InstantiateContext *context)
{
	if (!baseNode)
	{
		return nullptr;
	}

	Arena *arena = context->arena;
	MacroDeclNode *macroDecl = context->macroDecl;

	switch (baseNode->kind)
	{
		case NodeKind_Binary:
		{
			static_assert(sizeof(BinaryNode) == 112);

			BinaryNode *node = As<BinaryNode>(baseNode);

			BinaryNode *result = CopyBaseFields<BinaryNode>(node, arena);
			result->op = node->op;
			result->lhs = InstantiateMacro(node->lhs, context);
			result->rhs = InstantiateMacro(node->rhs, context);

			return result;
		} break;

		case NodeKind_Assign:
		{
			static_assert(sizeof(AssignNode) == 104);

			AssignNode *node = As<AssignNode>(baseNode);

			AssignNode *result = CopyBaseFields<AssignNode>(node, arena);
			result->lhs = InstantiateMacro(node->lhs, context);
			result->rhs = InstantiateMacro(node->rhs, context);

			return result;
		} break;

		case NodeKind_VarDecl:
		{
			static_assert(sizeof(VarDeclNode) == 176);

			VarDeclNode *node = As<VarDeclNode>(baseNode);

			VarDeclNode *result = CopyBaseFields<VarDeclNode>(node, arena);
			result->name = node->name;
			result->stackOffset = node->stackOffset;
			result->expr = InstantiateMacro(node->expr, context);
			result->type = node->type;
			result->isUninitialized = node->isUninitialized;

			if (macroDecl)
			{
				for (int i = 0; i < macroDecl->params.count; i++)
				{
					if (macroDecl->params[i]->name == node->name)
					{
						if (macroDecl->dontBind
							&& context->arguments[i]->kind == NodeKind_Var)
						{
							result->name = As<VarNode>(context->arguments[i])->name;
							break;
						}
						else
						{
							// TODO: do something
						}
					}
				}
			}

			return result;
		} break;

		case NodeKind_Var:
		{
			static_assert(sizeof(VarNode) == 112);

			VarNode *node = As<VarNode>(baseNode);

			if (macroDecl)
			{
				for (int i = 0; i < macroDecl->params.count; i++)
				{
					if (macroDecl->params[i]->name == node->name)
					{
						if (macroDecl->dontBind)
						{
							InstantiateContext context2 = *context;
							context2.macroDecl = nullptr;

							Node *result = InstantiateMacro(context->arguments[i], &context2);

							return result;
						}
						else
						{
							VarNode *result = MakeNode<VarNode>(node->location, arena);
							result->name = FormatString(GetArenaAllocator(arena), "$arg_%d_%d", i, context->uniqueId);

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
			static_assert(sizeof(Int64LiteralNode) == 96);

			Int64LiteralNode *node = As<Int64LiteralNode>(baseNode);

			Int64LiteralNode *result = CopyBaseFields<Int64LiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Float32Literal:
		{
			static_assert(sizeof(Float32LiteralNode) == 96);

			Float32LiteralNode *node = As<Float32LiteralNode>(baseNode);

			Float32LiteralNode *result = CopyBaseFields<Float32LiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Float64Literal:
		{
			static_assert(sizeof(Float64LiteralNode) == 96);

			Float64LiteralNode *node = As<Float64LiteralNode>(baseNode);

			Float64LiteralNode *result = CopyBaseFields<Float64LiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Block:
		{
			static_assert(sizeof(BlockNode) == 112);

			BlockNode *node = As<BlockNode>(baseNode);

			BlockNode *result = CopyBaseFields<BlockNode>(node, arena);

			for (Node *it : node->statements)
			{
				Node *statement = InstantiateMacro(it, context);
				Append(&result->statements, statement);
			}

			return result;
		} break;

		case NodeKind_If:
		{
			static_assert(sizeof(IfNode) == 112);

			IfNode *node = As<IfNode>(baseNode);

			IfNode *result = CopyBaseFields<IfNode>(node, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->thenBlock = InstantiateMacro(node->thenBlock, context);
			result->elseBlock = InstantiateMacro(node->elseBlock, context);

			return result;
		} break;

		case NodeKind_While:
		{
			static_assert(sizeof(WhileNode) == 104);

			WhileNode *node = As<WhileNode>(baseNode);

			WhileNode *result = CopyBaseFields<WhileNode>(node, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->body = InstantiateMacro(node->body, context);

			return result;
		} break;

		case NodeKind_Call:
		{
			static_assert(sizeof(CallNode) == 392);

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
				Append(&result->arguments, argument);
			}

			return result;
		} break;

		case NodeKind_Return:
		{
			static_assert(sizeof(ReturnNode) == 96);

			ReturnNode *node = As<ReturnNode>(baseNode);

			ReturnNode *result = CopyBaseFields<ReturnNode>(node, arena);
			result->expr = InstantiateMacro(node->expr, context);

			return result;
		} break;

		case NodeKind_BoolLiteral:
		{
			static_assert(sizeof(BoolLiteralNode) == 96);

			BoolLiteralNode *node = As<BoolLiteralNode>(baseNode);

			BoolLiteralNode *result = CopyBaseFields<BoolLiteralNode>(node, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_AddressOf:
		{
			static_assert(sizeof(AddressOfNode) == 96);

			AddressOfNode *node = As<AddressOfNode>(baseNode);

			AddressOfNode *result = CopyBaseFields<AddressOfNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_Deref:
		{
			static_assert(sizeof(DerefNode) == 96);

			DerefNode *node = As<DerefNode>(baseNode);

			DerefNode *result = CopyBaseFields<DerefNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_FieldAccess:
		{
			static_assert(sizeof(FieldAccessNode) == 120);

			FieldAccessNode *node = As<FieldAccessNode>(baseNode);

			FieldAccessNode *result = CopyBaseFields<FieldAccessNode>(node, arena);
			result->expr = InstantiateMacro(node->expr, context);
			result->fieldName = node->fieldName;
			result->fieldOffset = node->fieldOffset;

			return result;
		} break;

		case NodeKind_Subscript:
		{
			static_assert(sizeof(SubscriptNode) == 104);

			SubscriptNode *node = As<SubscriptNode>(baseNode);

			SubscriptNode *result = CopyBaseFields<SubscriptNode>(node, arena);
			result->arrayExpr = InstantiateMacro(node->arrayExpr, context);
			result->indexExpr = InstantiateMacro(node->indexExpr, context);

			return result;
		} break;

		case NodeKind_String:
		{
			static_assert(sizeof(StringNode) == 112);

			StringNode *node = As<StringNode>(baseNode);

			StringNode *result = CopyBaseFields<StringNode>(node, arena);
			result->value = node->value;
			result->uniqueId = node->uniqueId;

			return result;
		} break;

		case NodeKind_CString:
		{
			static_assert(sizeof(CStringNode) == 112);

			CStringNode *node = As<CStringNode>(baseNode);

			CStringNode *result = CopyBaseFields<CStringNode>(node, arena);
			result->value = node->value;
			result->uniqueId = node->uniqueId;

			return result;
		} break;

		case NodeKind_Unary:
		{
			static_assert(sizeof(UnaryNode) == 104);

			UnaryNode *node = As<UnaryNode>(baseNode);

			UnaryNode *result = CopyBaseFields<UnaryNode>(node, arena);
			result->op = node->op;
			result->expr = InstantiateMacro(node->expr, context);

			return result;
		} break;

		case NodeKind_Cast:
		{
			static_assert(sizeof(CastNode) == 144);

			CastNode *node = As<CastNode>(baseNode);

			CastNode *result = CopyBaseFields<CastNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);
			result->targetType = node->targetType;

			return result;
		} break;

		case NodeKind_Yield:
		{
			static_assert(sizeof(YieldNode) == 96);

			YieldNode *node = As<YieldNode>(baseNode);

			YieldNode *result = CopyBaseFields<YieldNode>(node, arena);
			result->yieldIndex = node->yieldIndex;

			return result;
		} break;

		case NodeKind_Break:
		{
			static_assert(sizeof(BreakNode) == 88);

			BreakNode *node = As<BreakNode>(baseNode);

			BreakNode *result = CopyBaseFields<BreakNode>(node, arena);

			return result;
		} break;

		case NodeKind_Continue:
		{
			static_assert(sizeof(ContinueNode) == 88);

			ContinueNode *node = As<ContinueNode>(baseNode);

			ContinueNode *result = CopyBaseFields<ContinueNode>(node, arena);

			return result;
		} break;

		case NodeKind_For:
		{
			static_assert(sizeof(ForNode) == 120);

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
			static_assert(sizeof(DeferNode) == 96);

			DeferNode *node = As<DeferNode>(baseNode);

			DeferNode *result = CopyBaseFields<DeferNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_Case:
		{
			static_assert(sizeof(CaseNode) == 120);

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
			static_assert(sizeof(SwitchNode) == 128);

			SwitchNode *node = As<SwitchNode>(baseNode);

			SwitchNode *result = CopyBaseFields<SwitchNode>(node, arena);
			result->expr = InstantiateMacro(node->expr, context);
			result->hasDefault = node->hasDefault;

			for (CaseNode *it : node->cases)
			{
				Node *instantiated = InstantiateMacro(it, context);
				Append(&result->cases, As<CaseNode>(instantiated));
			}

			return result;
		} break;

		case NodeKind_NullLiteral:
		{
			static_assert(sizeof(NullLiteralNode) == 88);

			NullLiteralNode *node = As<NullLiteralNode>(baseNode);

			NullLiteralNode *result = CopyBaseFields<NullLiteralNode>(node, arena);

			return result;
		} break;

		case NodeKind_Sizeof:
		{
			static_assert(sizeof(SizeofNode) == 144);

			SizeofNode *node = As<SizeofNode>(baseNode);

			SizeofNode *result = CopyBaseFields<SizeofNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);
			result->type = node->type;

			return result;
		} break;

		case NodeKind_RangeBasedFor:
		{
			static_assert(sizeof(RangeBasedForNode) == 136);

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
			static_assert(sizeof(ForeachNode) == 144);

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
			static_assert(sizeof(ProcRefNode) == 112);

			ProcRefNode *node = As<ProcRefNode>(baseNode);

			ProcRefNode *result = CopyBaseFields<ProcRefNode>(node, arena);
			result->linkName = node->linkName;
			result->function = node->function;

			return result;
		} break;

		case NodeKind_MacroRef:
		{
			static_assert(sizeof(MacroRefNode) == 96);

			MacroRefNode *node = As<MacroRefNode>(baseNode);

			MacroRefNode *result = CopyBaseFields<MacroRefNode>(node, arena);
			result->macroDecl = node->macroDecl;

			return result;
		} break;

		case NodeKind_Proxy:
		{
			static_assert(sizeof(ProxyNode) == 96);

			ProxyNode *node = As<ProxyNode>(baseNode);

			//
			// NOTE: Unwrap the proxy so the instantiated tree contains the target directly.
			//
			return InstantiateMacro(node->proxy, context);
		} break;

		case NodeKind_StaticAssert:
		{
			static_assert(sizeof(StaticAssertNode) == 112);

			StaticAssertNode *node = As<StaticAssertNode>(baseNode);

			StaticAssertNode *result = CopyBaseFields<StaticAssertNode>(node, arena);
			result->what = InstantiateMacro(node->what, context);
			result->message = node->message;

			return result;
		} break;

		case NodeKind_StaticIf:
		{
			static_assert(sizeof(StaticIfNode) == 112);

			StaticIfNode *node = As<StaticIfNode>(baseNode);

			StaticIfNode *result = CopyBaseFields<StaticIfNode>(node, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->thenBlock = As<BlockNode>(InstantiateMacro(node->thenBlock, context));
			result->elseBlock = As<BlockNode>(InstantiateMacro(node->elseBlock, context));

			return result;
		} break;

		case NodeKind_TypeRef:
		{
			static_assert(sizeof(TypeRefNode) == 96);

			TypeRefNode *node = As<TypeRefNode>(baseNode);

			TypeRefNode *result = CopyBaseFields<TypeRefNode>(node, arena);
			result->type = node->type;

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
			//
			// NOTE: These nodes shouldn't be able to appear in a macro instantiation
			//
			Assert(false);
		} break;
	}

	Assert(false);
	return nullptr;
}
