#include "print_code.h"
#include "parser.h"

template <typename... Args>
internal void
Print(PrintContext *context, string format, Args... args)
{
	if (context->fromNewLine)
	{
		for (int i = 0; i < context->indentation; i++)
		{
			FilePrint(stdout, "    ");
		}
		context->fromNewLine = false;
	}

	FilePrint(stdout, format, args...);
}

template <typename... Args>
internal void
PrintLn(PrintContext *context, string format, Args... args)
{
	if (context->fromNewLine)
	{
		for (int i = 0; i < context->indentation; i++)
		{
			FilePrint(stdout, "    ");
		}
		context->fromNewLine = false;
	}

	FilePrint(stdout, format, args...);

	if (context->suppressNewLines)
	{
		FilePrint(stdout, " ");
		context->suppressNewLines--;
	}
	else
	{
		FilePrint(stdout, "\n");
		context->fromNewLine = true;
	}
}

internal void
PrintExpression(PrintContext *context, Node *_node)
{
	if (!_node)
	{
		return;
	}

	switch (_node->kind)
	{
		default:
		{
			//Assert(false);
		} break;

		case NodeKind_Int64Literal:
		{
			Int64LiteralNode *node = As<Int64LiteralNode>(_node);

			Print(context, "%lld", node->value);
		} break;

		case NodeKind_Float32Literal:
		{
			Float32LiteralNode *node = As<Float32LiteralNode>(_node);

			Print(context, "%ff32", node->value);
		} break;

		case NodeKind_Float64Literal:
		{
			Float64LiteralNode *node = As<Float64LiteralNode>(_node);

			Print(context, "%ff64", node->value);
		} break;

		case NodeKind_BoolLiteral:
		{
			BoolLiteralNode *node = As<BoolLiteralNode>(_node);

			Print(context, "%s", node->value ? "true" : "false");
		} break;

		case NodeKind_CString:
		{
			CStringNode *node = As<CStringNode>(_node);

			Print(context, "\"%s\"c", node->value);
		} break;

		case NodeKind_ProcRef:
		{
			ProcRefNode *node = As<ProcRefNode>(_node);

			Print(context, "%s", node->linkName);
		} break;

		case NodeKind_NullLiteral:
		{
			Print(context, "null");
		} break;

		case NodeKind_Binary:
		{
			BinaryNode *node = As<BinaryNode>(_node);

			Print(context, "(");

			PrintExpression(context, node->lhs);

			Print(context, " %s ", GetBinaryOpSymbol(node->op));

			PrintExpression(context, node->rhs);

			Print(context, ")");
		} break;

		case NodeKind_Unary:
		{
			UnaryNode *node = As<UnaryNode>(_node);

			Print(context, "%s", GetUnaryOpSymbol(node->op));

			PrintExpression(context, node->expr);
		} break;

		case NodeKind_Var:
		{
			VarNode *node = As<VarNode>(_node);

			Print(context, "%s", node->name);
		} break;

		case NodeKind_FieldAccess:
		{
			FieldAccessNode *node = As<FieldAccessNode>(_node);

			PrintExpression(context, node->expr);

			Print(context, ".%s", node->fieldName);
		} break;

		case NodeKind_Subscript:
		{
			SubscriptNode *node = As<SubscriptNode>(_node);

			PrintExpression(context, node->arrayExpr);

			Print(context, "[");

			PrintExpression(context, node->indexExpr);

			Print(context, "]");
		} break;

		case NodeKind_Call:
		{
			CallNode *node = As<CallNode>(_node);

			PrintExpression(context, node->callee);

			Print(context, "(");

			bool needComma = false;

			for (Node *it : node->arguments)
			{
				if (needComma)
				{
					Print(context, ", ");
				}

				PrintExpression(context, it);

				needComma = true;
			}

			Print(context, ")");
		} break;

		case NodeKind_AddressOf:
		{
			AddressOfNode *node = As<AddressOfNode>(_node);

			Print(context, "&");

			PrintExpression(context, node->what);
		} break;

		case NodeKind_Cast:
		{
			CastNode *node = As<CastNode>(_node);

			Print(context, "cast(%s)", TypeToString(node->targetType));

			PrintExpression(context, node->what);
		} break;

		case NodeKind_Deref:
		{
			DerefNode *node = As<DerefNode>(_node);

			Print(context, "*");

			Print(context, "(");

			PrintExpression(context, node->what);

			Print(context, ")");
		} break;

		case NodeKind_Proxy:
		{
			ProxyNode *node = As<ProxyNode>(_node);

			PrintExpression(context, node->proxy);
		} break;
	}
}

internal void
PrintStatement(PrintContext *context, Node *_node);

internal void
PrintControlBody(PrintContext *context, Node *_node)
{
	if (_node->kind == NodeKind_Block)
	{
		PrintLn(context, "");
		PrintStatement(context, _node);
	}
	else
	{
		Print(context, " ");
		PrintStatement(context, _node);
	}
}

internal void
PrintStatement(PrintContext *context, Node *_node)
{
	if (!_node)
	{
		PrintLn(context, ";");
		return;
	}

	switch (_node->kind)
	{
		case NodeKind_Block:
		{
			BlockNode *node = As<BlockNode>(_node);

			PrintLn(context, "{");

			context->indentation++;

			for (Node *statement : node->statements)
			{
				PrintStatement(context, statement);
			}

			context->indentation--;

			PrintLn(context, "}");
		} break;

		case NodeKind_If:
		{
			IfNode *node = As<IfNode>(_node);

			Print(context, "if ");

			PrintExpression(context, node->condition);

			PrintControlBody(context, node->thenBlock);

			if (node->elseBlock)
			{
				Print(context, "else");

				PrintControlBody(context, node->elseBlock);
			}
		} break;

		case NodeKind_While:
		{
			WhileNode *node = As<WhileNode>(_node);

			Print(context, "while ");

			PrintExpression(context, node->condition);

			PrintControlBody(context, node->body);
		} break;

		case NodeKind_For:
		{
			ForNode *node = As<ForNode>(_node);

			Print(context, "for ");

			context->suppressNewLines++;
			PrintStatement(context, node->init);

			PrintExpression(context, node->cond);
			Print(context, "; ");

			context->suppressNewLines++;
			PrintStatement(context, node->incr);

			PrintControlBody(context, node->body);
		} break;

		case NodeKind_Return:
		{
			ReturnNode *node = As<ReturnNode>(_node);

			if (node->expr)
			{
				Print(context, "return ");
				PrintExpression(context, node->expr);
				PrintLn(context, ";");
			}
			else
			{
				PrintLn(context, "return;");
			}
		} break;

		case NodeKind_VarDecl:
		{
			VarDeclNode *node = As<VarDeclNode>(_node);

			Print(context, "%s: %s", node->name, TypeToString(node->type));

			if (node->expr)
			{
				Print(context, " = ");

				PrintExpression(context, node->expr);
			}
			else
			{
				if (node->isUninitialized)
				{
					Print(context, " = ---");
				}
			}

			PrintLn(context, ";");
		} break;

		case NodeKind_Assign:
		{
			AssignNode *node = As<AssignNode>(_node);

			PrintExpression(context, node->lhs);

			Print(context, " = ");

			PrintExpression(context, node->rhs);

			PrintLn(context, ";");
		} break;

		case NodeKind_Switch:
		{
			SwitchNode *node = As<SwitchNode>(_node);

			Print(context, "switch ");

			PrintExpression(context, node->expr);

			PrintLn(context, "");
			PrintLn(context, "{");
			context->indentation++;

			for (auto *it : node->cases)
			{
				if (it->label)
				{
					Print(context, "case ");
					PrintExpression(context, it->label);
					PrintLn(context, ":");
				}
				else
				{
					PrintLn(context, "default:");
				}

				PrintStatement(context, it->body);

				if (it->isFallthrough)
				{
					PrintLn(context, "#fallthrough");
				}
			}

			context->indentation--;
			PrintLn(context, "}");
		} break;

		case NodeKind_Break:
		{
			PrintLn(context, "break;");
		} break;

		case NodeKind_Continue:
		{
			PrintLn(context, "continue;");
		} break;

		case NodeKind_Yield:
		{
			PrintLn(context, "yield;");
		} break;

		case NodeKind_Defer:
		{
			DeferNode *node = As<DeferNode>(_node);

			Print(context, "defer ");

			PrintStatement(context, node->what);
		} break;

		case NodeKind_StaticAssert:
		{
			StaticAssertNode *node = As<StaticAssertNode>(_node);

			Print(context, "#assert(");

			PrintExpression(context, node->what);

			if (node->message)
			{
				Print(context, ", %s", node->message);
			}

			PrintLn(context, ");");
		} break;

		default:
		{
			PrintExpression(context, _node);

			PrintLn(context, ";");
		} break;
	}
}

internal void
PrintTopLevelStatement(PrintContext *context, Node *_node)
{
	switch (_node->kind)
	{
		default: {} break;

		case NodeKind_ProcDecl:
		{
			ProcDeclNode *node = As<ProcDeclNode>(_node);

			Print(context, "%s :: proc(", node->name);

			bool needComma = false;

			for (ParamNode *param : node->params)
			{
				if (needComma)
				{
					Print(context, ", ");
				}

				Print(context, "%s: %s", param->name, TypeToString(param->type));

				needComma = true;
			}

			Print(context, ")");

			if (node->returnType.kind != TypeKind_Void)
			{
				Print(context, " -> %s", TypeToString(node->returnType));
			}

			if (node->isForeign)
			{
				Print(context, " #foreign");
			}

			if (node->isVariadic)
			{
				Print(context, " #variadic");
			}

			if (node->isCoroutine)
			{
				Print(context, " #coroutine");
			}

			if (node->body)
			{
				PrintLn(context, "");

				PrintStatement(context, node->body);
			}
			else
			{
				PrintLn(context, ";");
			}

			PrintLn(context, "");
		} break;

		case NodeKind_StructDecl:
		{
			StructDeclNode *node = As<StructDeclNode>(_node);

			PrintLn(context, "%s :: struct", node->name);
			PrintLn(context, "{");

			context->indentation++;

			for (auto *field : node->fields)
			{
				PrintLn(context, "%s: %s;", field->name, TypeToString(field->type));
			}

			context->indentation--;

			PrintLn(context, "}");
			PrintLn(context, "");
		} break;

		case NodeKind_EnumDecl:
		{
			EnumDeclNode *node = As<EnumDeclNode>(_node);

			PrintLn(context, "%s :: enum %s", node->name, TypeToString(node->underlyingType));
			PrintLn(context, "{");

			context->indentation++;

			for (auto *enumerator : node->enumerators)
			{
				Print(context, "%s", enumerator->name);

				if (enumerator->value)
				{
					Print(context, " :: ");
					PrintExpression(context, enumerator->value);
				}

				PrintLn(context, ";");
			}

			context->indentation--;

			PrintLn(context, "}");
			PrintLn(context, "");
		} break;

		case NodeKind_ConstantDecl:
		{
			ConstantDeclNode *node = As<ConstantDeclNode>(_node);

			Print(context, "%s :", node->name);

			if (node->type.kind != TypeKind_InferMe)
			{
				Print(context, " %s ", TypeToString(node->type));
			}

			Print(context, ": ");

			PrintExpression(context, node->expr);

			PrintLn(context, ";");
			PrintLn(context, "");
		} break;

		case NodeKind_VarDecl:
		{
			PrintStatement(context, _node);
		} break;

		case NodeKind_Typedef:
		{
			TypedefNode *node = As<TypedefNode>(_node);

			PrintLn(context, "%s :: #type %s;", node->name, TypeToString(node->type));
			PrintLn(context, "");
		} break;

		case NodeKind_Embed:
		{
			EmbedNode *node = As<EmbedNode>(_node);

			PrintLn(context, "%s :: #embed \"%s\";", node->name, node->filePath);
			PrintLn(context, "");
		} break;
	}
}

void PrintProgram(PrintContext *context, Node *_program)
{
	BlockNode *program = As<BlockNode>(_program);

	for (Node *it : program->statements)
	{
		PrintTopLevelStatement(context, it);
	}
}
