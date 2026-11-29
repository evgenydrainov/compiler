#pragma once

#include "base/base.h"
#include "parser.h"

struct InstantiateContext
{
	Arena *arena;
	MacroDeclNode *decl;
	int uniqueId;

	slice<Node *> arguments;
};

internal Node *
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

			BinaryNode *result = MakeNode<BinaryNode>(node->location, arena);
			result->op = node->op;
			result->lhs = InstantiateMacro(node->lhs, context);
			result->rhs = InstantiateMacro(node->rhs, context);

			return result;
		} break;

		case NodeKind_Assign:
		{
			AssignNode *node = As<AssignNode>(baseNode);

			AssignNode *result = MakeNode<AssignNode>(node->location, arena);
			result->lhs = InstantiateMacro(node->lhs, context);
			result->rhs = InstantiateMacro(node->rhs, context);

			return result;
		} break;

		case NodeKind_VarDecl:
		{
			VarDeclNode *node = As<VarDeclNode>(baseNode);

			VarDeclNode *result = MakeNode<VarDeclNode>(node->location, arena);
			result->name = node->name;
			result->expr = InstantiateMacro(node->expr, context);
			result->type = node->type;

			if (decl)
			{
				for (int i = 0; i < decl->params.count; i++)
				{
					if (decl->params[i]->name == node->name)
					{
						if (decl->dontBind
							&& context->arguments[i]->kind == NodeKind_Var)
						{
							result->name = As<VarNode>(context->arguments[i])->name;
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

			VarNode *result = MakeNode<VarNode>(node->location, arena);
			result->name = node->name;

			return result;
		} break;

		case NodeKind_Int64Literal:
		{
			Int64LiteralNode *node = As<Int64LiteralNode>(baseNode);

			Int64LiteralNode *result = MakeNode<Int64LiteralNode>(node->location, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Float32Literal:
		{
			Float32LiteralNode *node = As<Float32LiteralNode>(baseNode);

			Float32LiteralNode *result = MakeNode<Float32LiteralNode>(node->location, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Float64Literal:
		{
			Float64LiteralNode *node = As<Float64LiteralNode>(baseNode);

			Float64LiteralNode *result = MakeNode<Float64LiteralNode>(node->location, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_Block:
		{
			BlockNode *node = As<BlockNode>(baseNode);

			BlockNode *result = MakeNode<BlockNode>(node->location, arena);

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

			IfNode *result = MakeNode<IfNode>(node->location, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->thenBlock = InstantiateMacro(node->thenBlock, context);
			result->elseBlock = InstantiateMacro(node->elseBlock, context);

			return result;
		} break;

		case NodeKind_While:
		{
			WhileNode *node = As<WhileNode>(baseNode);

			WhileNode *result = MakeNode<WhileNode>(node->location, arena);
			result->condition = InstantiateMacro(node->condition, context);
			result->body = InstantiateMacro(node->body, context);

			return result;
		} break;

		case NodeKind_Call:
		{
			CallNode *node = As<CallNode>(baseNode);

			CallNode *result = MakeNode<CallNode>(node->location, arena);
			result->callee = InstantiateMacro(node->callee, context);
			result->arguments = push_slice<Node *>(arena, node->arguments.count);
			for (usize i = 0; i < node->arguments.count; i++)
			{
				result->arguments[i] = InstantiateMacro(node->arguments[i], context);
			}

			return result;
		} break;

		case NodeKind_Return:
		{
			ReturnNode *node = As<ReturnNode>(baseNode);

			ReturnNode *result = MakeNode<ReturnNode>(node->location, arena);
			result->expr = InstantiateMacro(node->expr, context);

			return result;
		} break;

		case NodeKind_BoolLiteral:
		{
			BoolLiteralNode *node = As<BoolLiteralNode>(baseNode);

			BoolLiteralNode *result = MakeNode<BoolLiteralNode>(node->location, arena);
			result->value = node->value;

			return result;
		} break;

		case NodeKind_AddressOf:
		{
			AddressOfNode *node = As<AddressOfNode>(baseNode);

			AddressOfNode *result = MakeNode<AddressOfNode>(node->location, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_Deref:
		{
			DerefNode *node = As<DerefNode>(baseNode);

			DerefNode *result = MakeNode<DerefNode>(node->location, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_FieldAccess:
		{
			FieldAccessNode *node = As<FieldAccessNode>(baseNode);

			FieldAccessNode *result = MakeNode<FieldAccessNode>(node->location, arena);
			result->expr = InstantiateMacro(node->expr, context);
			result->fieldName = node->fieldName;

			return result;
		} break;

		case NodeKind_Subscript:
		{
			SubscriptNode *node = As<SubscriptNode>(baseNode);

			SubscriptNode *result = MakeNode<SubscriptNode>(node->location, arena);
			result->arrayExpr = InstantiateMacro(node->arrayExpr, context);
			result->indexExpr = InstantiateMacro(node->indexExpr, context);

			return result;
		} break;

		case NodeKind_String:
		{
			StringNode *node = As<StringNode>(baseNode);

			StringNode *result = MakeNode<StringNode>(node->location, arena);
			result->value = node->value;
			result->uniqueId = node->uniqueId;

			return result;
		} break;

		case NodeKind_CString:
		{
			CStringNode *node = As<CStringNode>(baseNode);

			CStringNode *result = MakeNode<CStringNode>(node->location, arena);
			result->value = node->value;
			result->uniqueId = node->uniqueId;

			return result;
		} break;

		case NodeKind_Unary:
		{
			UnaryNode *node = As<UnaryNode>(baseNode);

			UnaryNode *result = MakeNode<UnaryNode>(node->location, arena);
			result->op = node->op;
			result->expr = InstantiateMacro(node->expr, context);

			return result;
		} break;

		case NodeKind_Cast:
		{
			CastNode *node = As<CastNode>(baseNode);

			CastNode *result = MakeNode<CastNode>(node->location, arena);
			result->what = InstantiateMacro(node->what, context);
			result->targetType = node->targetType;

			return result;
		} break;

		case NodeKind_Yield:
		{
			YieldNode *node = As<YieldNode>(baseNode);

			YieldNode *result = MakeNode<YieldNode>(node->location, arena);

			return result;
		} break;

		case NodeKind_Break:
		{
			BreakNode *node = As<BreakNode>(baseNode);

			BreakNode *result = MakeNode<BreakNode>(node->location, arena);

			return result;
		} break;

		case NodeKind_Continue:
		{
			ContinueNode *node = As<ContinueNode>(baseNode);

			ContinueNode *result = MakeNode<ContinueNode>(node->location, arena);

			return result;
		} break;

		case NodeKind_For:
		{
			ForNode *node = As<ForNode>(baseNode);

			ForNode *result = MakeNode<ForNode>(node->location, arena);
			result->init = InstantiateMacro(node->init, context);
			result->cond = InstantiateMacro(node->cond, context);
			result->incr = InstantiateMacro(node->incr, context);
			result->body = InstantiateMacro(node->body, context);

			return result;
		} break;

		case NodeKind_Defer:
		{
			DeferNode *node = As<DeferNode>(baseNode);

			DeferNode *result = MakeNode<DeferNode>(node->location, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_Case:
		{
			CaseNode *node = As<CaseNode>(baseNode);

			CaseNode *result = MakeNode<CaseNode>(node->location, arena);
			result->label = InstantiateMacro(node->label, context);
			result->body = InstantiateMacro(node->body, context);

			return result;
		} break;

		case NodeKind_Switch:
		{
			SwitchNode *node = As<SwitchNode>(baseNode);

			SwitchNode *result = MakeNode<SwitchNode>(node->location, arena);
			result->expr = InstantiateMacro(node->expr, context);
			result->hasDefault = node->hasDefault;

			for (CaseNode *it : node->cases)
			{
				list_append(&result->cases,
							As<CaseNode>(InstantiateMacro(it, context)));
			}

			return result;
		} break;

		case NodeKind_NullLiteral:
		{
			NullLiteralNode *node = As<NullLiteralNode>(baseNode);

			NullLiteralNode *result = MakeNode<NullLiteralNode>(node->location, arena);

			return result;
		} break;

		case NodeKind_Sizeof:
		{
			SizeofNode *node = As<SizeofNode>(baseNode);

			SizeofNode *result = MakeNode<SizeofNode>(node->location, arena);
			result->what = InstantiateMacro(node->what, context);

			return result;
		} break;

		case NodeKind_RangeBasedFor:
		{
			RangeBasedForNode *node = As<RangeBasedForNode>(baseNode);

			RangeBasedForNode *result = MakeNode<RangeBasedForNode>(node->location, arena);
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

			ForeachNode *result = MakeNode<ForeachNode>(node->location, arena);
			result->iteratorName = node->iteratorName;
			result->what = InstantiateMacro(node->what, context);
			result->body = InstantiateMacro(node->body, context);
			result->iterateByPointer = node->iterateByPointer;

			return result;
		} break;

		case NodeKind_ProcRef:
		{
			ProcRefNode *node = As<ProcRefNode>(baseNode);

			ProcRefNode *result = MakeNode<ProcRefNode>(node->location, arena);
			result->linkName = node->linkName;
			result->function = node->function;

			return result;
		} break;

		case NodeKind_MacroRef:
		{
			MacroRefNode *node = As<MacroRefNode>(baseNode);

			MacroRefNode *result = MakeNode<MacroRefNode>(node->location, arena);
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

			StaticAssertNode *result = MakeNode<StaticAssertNode>(node->location, arena);
			result->what = InstantiateMacro(node->what, context);
			result->message = node->message;

			return result;
		} break;

		case NodeKind_StaticIf:
		{
			StaticIfNode *node = As<StaticIfNode>(baseNode);

			StaticIfNode *result = MakeNode<StaticIfNode>(node->location, arena);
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
			return nullptr;
		} break;
	}

	Assert(false);
	return nullptr;
}
