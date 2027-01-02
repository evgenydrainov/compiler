#include "parser.h"
#include "compiler.h"
#include "profiler.h"
#include "instantiate_macro.h"

internal int
LeftBindingPower(TokenKind type)
{
	switch (type)
	{
		case TokenKind_PipePipe:
			return 1;

		case TokenKind_AmpAmp:
			return 2;

		case TokenKind_EqualEqual:
		case TokenKind_BangEqual:
			return 3;

		case TokenKind_Greater:
		case TokenKind_Less:
		case TokenKind_GreaterEqual:
		case TokenKind_LessEqual:
			return 4;

		case TokenKind_Pipe:
			return 5;

		case TokenKind_Caret:
			return 6;

		case TokenKind_Ampersand:
			return 7;

		case TokenKind_Plus:
		case TokenKind_Minus:
			return 8;

		case TokenKind_GreaterGreater:
		case TokenKind_LessLess:
			return 9;

		case TokenKind_Star:
		case TokenKind_Slash:
		case TokenKind_Percent:
			return 10;

		default:
			return 0;
	}
}

template <typename... Args>
internal void
ErrorAtLocation(Parser *parser, SourceLocation location,
				string format, Args... args)
{
	FilePrint(stderr, "%s(%d, %d): error: ", location.fileName, location.line, location.column);
	FilePrint(stderr, format, args...);
	FilePrint(stderr, "\n");

	parser->hadError = true;
}

template <typename... Args>
internal void
ErrorAtToken(Parser *parser, Token token,
			 string format, Args... args)
{
	ErrorAtLocation(parser, token.location, format, args...);
}

template <typename... Args>
internal void
ErrorAtCurrent(Parser *parser, string format, Args... args)
{
	ErrorAtToken(parser, parser->current, format, args...);
}

internal void
AdvanceToken(Parser *parser, Lexer *lexer)
{
	parser->current = GetToken(lexer);
}

internal void
ExpectToken(Parser *parser, Lexer *lexer, TokenKind kind)
{
	bool insertedSemicolon = false;

	if (kind == TokenKind_Semicolon
		&& parser->numInsertSemicolons > 0)
	{
		parser->numInsertSemicolons--;
		insertedSemicolon = true;
	}

	if (parser->current.kind == kind)
	{
		AdvanceToken(parser, lexer);
	}
	else
	{
		if (!insertedSemicolon)
		{
			if (parser->current.kind == TokenKind_Error)
			{
				string errorMessage = parser->current.str;
				ErrorAtCurrent(parser, "%s", errorMessage);
			}
			else
			{
				ErrorAtCurrent(parser, "expected '%s', but got '%s'",
							   GetTokenKindName(kind),
							   GetTokenKindName(parser->current.kind));
			}
		}
	}
}

internal void
UnexpectedCurrentToken(Parser *parser)
{
	if (parser->current.kind == TokenKind_Error)
	{
		string errorMessage = parser->current.str;
		ErrorAtCurrent(parser, "%s", errorMessage);
	}
	else
	{
		ErrorAtCurrent(parser, "unexpected token '%s'", GetTokenKindName(parser->current.kind));
	}
}

internal Node *
ParseExpression(Parser *parser, Lexer *lexer,
				int minBindingPower, Arena *arena);

internal Type
ParseType(Parser *parser, Lexer *lexer, Arena *arena)
{
	if (parser->current.kind == TokenKind_Star)
	{
		Type type = {};
		type.kind = TypeKind_Pointer;
		type.pointee = PushStruct<Type>(arena);

		AdvanceToken(parser, lexer); // eat the '*'

		*type.pointee = ParseType(parser, lexer, arena);

		return type;
	}

	if (parser->current.kind == TokenKind_OpenBracket)
	{
		AdvanceToken(parser, lexer); // eat the '['

		if (parser->current.kind == TokenKind_CloseBracket)
		{
			Type type = {};
			type.kind = TypeKind_Slice;
			type.array.elementType = PushStruct<Type>(arena);

			ExpectToken(parser, lexer, TokenKind_CloseBracket);

			*type.array.elementType = ParseType(parser, lexer, arena);

			return type;
		}

		if (parser->current.kind == TokenKind_DotDot)
		{
			AdvanceToken(parser, lexer); // eat the '..'

			Type type = {};
			type.kind = TypeKind_DynamicArray;
			type.array.elementType = PushStruct<Type>(arena);

			ExpectToken(parser, lexer, TokenKind_CloseBracket);

			*type.array.elementType = ParseType(parser, lexer, arena);

			return type;
		}

		Type type = {};
		type.kind = TypeKind_Array;
		type.array.elementType = PushStruct<Type>(arena);
		type.array.lengthExpr = ParseExpression(parser, lexer, 0, arena);

		ExpectToken(parser, lexer, TokenKind_CloseBracket);

		*type.array.elementType = ParseType(parser, lexer, arena);

		return type;
	}

	if (parser->current.kind == TokenKind_Proc)
	{
		AdvanceToken(parser, lexer); // eat the 'proc'

		SmallArray<ParamInfo, 32> params = {};

		ExpectToken(parser, lexer, TokenKind_OpenParen);

		while (!parser->hadError
			   && parser->current.kind != TokenKind_CloseParen)
		{
			if (params.count != 0)
			{
				ExpectToken(parser, lexer, TokenKind_Comma);
			}

			ExpectToken(parser, lexer, TokenKind_Identifier);

			ExpectToken(parser, lexer, TokenKind_Colon);

			ParamInfo param = {};
			param.type = ParseType(parser, lexer, arena);

			Append(&params, param);
		}

		ExpectToken(parser, lexer, TokenKind_CloseParen);

		Type type = {};
		type.kind = TypeKind_Proc;
		type.procInfo = PushStruct<ProcInfo>(arena);
		type.procInfo->returnType.kind = TypeKind_Void;
		type.procInfo->params = CopyIntoSlice(params, arena);

		if (parser->current.kind == TokenKind_Arrow)
		{
			ExpectToken(parser, lexer, TokenKind_Arrow);
			type.procInfo->returnType = ParseType(parser, lexer, arena);
		}

		while (parser->current.kind == TokenKind_Hash)
		{
			ExpectToken(parser, lexer, TokenKind_Hash);

			if (parser->current.str == "foreign")
			{
				ExpectToken(parser, lexer, TokenKind_Identifier);
				type.procInfo->isForeign = true;
			}
			else if (parser->current.str == "variadic")
			{
				ExpectToken(parser, lexer, TokenKind_Identifier);
				type.procInfo->isVariadic = true;
			}
			else if (parser->current.str == "coroutine")
			{
				ExpectToken(parser, lexer, TokenKind_Identifier);
				type.procInfo->isCoroutine = true;
			}
			else
			{
				UnexpectedCurrentToken(parser);
			}
		}

		return type;
	}

	switch (parser->current.str[0])
	{
		case 'i':
		{
			if (parser->current.str == "i8")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Int8 };
			}

			if (parser->current.str == "i16")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Int16 };
			}

			if (parser->current.str == "i32")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Int32 };
			}

			if (parser->current.str == "i64")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Int64 };
			}

			if (parser->current.str == "int")
			{
				// alias for i64
				AdvanceToken(parser, lexer);
				return { TypeKind_Int64 };
			}
		} break;

		case 'u':
		{
			if (parser->current.str == "u8")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_UInt8 };
			}

			if (parser->current.str == "u16")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_UInt16 };
			}

			if (parser->current.str == "u32")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_UInt32 };
			}

			if (parser->current.str == "u64")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_UInt64 };
			}
		} break;

		case 'f':
		{
			if (parser->current.str == "f32")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Float32 };
			}

			if (parser->current.str == "f64")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Float64 };
			}
		} break;

		case 'b':
		{
			if (parser->current.str == "bool")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Bool };
			}
		} break;

		case 'v':
		{
			if (parser->current.str == "void")
			{
				AdvanceToken(parser, lexer);
				return { TypeKind_Void };
			}
		} break;

		case 's':
		{
			if (parser->current.str == "size_t")
			{
				// alias for u64
				AdvanceToken(parser, lexer);
				return { TypeKind_UInt64 };
			}
		} break;
	}
	
	if (parser->current.kind == TokenKind_Identifier)
	{
		Type type = {};
		type.kind = TypeKind_Struct;
		type.name = parser->current.str;

		AdvanceToken(parser, lexer);

		return type;
	}

	UnexpectedCurrentToken(parser);
	return {};
}

internal void
ParseCallArguments(Parser *parser, Lexer *lexer,
				   CallNode *node, Arena *arena)
{
	AdvanceToken(parser, lexer); // eat the '('

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseParen)
	{
		if (node->arguments.count != 0)
		{
			ExpectToken(parser, lexer, TokenKind_Comma);
		}

		Node *argument = ParseExpression(parser, lexer, 0, arena);
		Append(&node->arguments, argument);
	}

	ExpectToken(parser, lexer, TokenKind_CloseParen);
}

internal void
ExpectIdentifier(Parser *parser, Lexer *lexer, string identifier)
{
	if (parser->current.kind == TokenKind_Identifier
		&& parser->current.str == identifier)
	{
		AdvanceToken(parser, lexer);
	}
	else
	{
		ErrorAtCurrent(parser, "expected '%s', but got '%s'",
					   identifier,
					   GetTokenKindName(parser->current.kind));
	}
}

internal Node *
ParseAtom(Parser *parser, Lexer *lexer, Arena *arena);

internal Node *
ParseAtom_Inner(Parser *parser, Lexer *lexer, Arena *arena)
{
	if (parser->current.kind == TokenKind_Int64Literal)
	{
		Int64LiteralNode *node = MakeInt64Literal(parser->current.location, parser->current.int64Value, arena);
		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_Float32Literal)
	{
		Float32LiteralNode *node = MakeNode<Float32LiteralNode>(parser->current.location, arena);
		node->value = parser->current.float32Value;

		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_Null)
	{
		NullLiteralNode *node = MakeNode<NullLiteralNode>(parser->current.location, arena);
		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_Float64Literal)
	{
		Float64LiteralNode *node = MakeNode<Float64LiteralNode>(parser->current.location, arena);
		node->value = parser->current.float64Value;

		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_String)
	{
		StringNode *node = MakeNode<StringNode>(parser->current.location, arena);

		node->value = Slice(parser->current.str, 1, -1);
		node->uniqueId = parser->uniqueLabelId++;

		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_CString)
	{
		CStringNode *node = MakeNode<CStringNode>(parser->current.location, arena);

		node->value = Slice(parser->current.str, 1, -2);
		node->uniqueId = parser->uniqueLabelId++;

		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_OpenParen)
	{
		AdvanceToken(parser, lexer);
		Node *node = ParseExpression(parser, lexer, 0, arena);
		ExpectToken(parser, lexer, TokenKind_CloseParen);

		return node;
	}
	
	if (parser->current.kind == TokenKind_Sizeof)
	{
		SizeofNode *node = MakeNode<SizeofNode>(parser->current.location, arena);

		AdvanceToken(parser, lexer);

		ExpectToken(parser, lexer, TokenKind_OpenParen);

		if (parser->current.kind == TokenKind_Hash)
		{
			ExpectToken(parser, lexer, TokenKind_Hash);
			ExpectIdentifier(parser, lexer, "type");

			node->type = ParseType(parser, lexer, arena);
		}
		else
		{
			node->what = ParseExpression(parser, lexer, 0, arena);
		}

		ExpectToken(parser, lexer, TokenKind_CloseParen);

		return node;
	}

	if (parser->current.kind == TokenKind_Minus)
	{
		// unary minus
		// -foo

		UnaryNode *node = MakeNode<UnaryNode>(parser->current.location, arena);
		node->op = UnaryOp_Negate;

		AdvanceToken(parser, lexer);

		node->expr = ParseAtom(parser, lexer, arena);

		return node;
	}

	if (parser->current.kind == TokenKind_Bang)
	{
		// logical not
		// !foo

		UnaryNode *node = MakeNode<UnaryNode>(parser->current.location, arena);
		node->op = UnaryOp_LogicalNot;

		AdvanceToken(parser, lexer);

		node->expr = ParseAtom(parser, lexer, arena);

		return node;
	}

	if (parser->current.kind == TokenKind_Tilde)
	{
		// bit-negate
		// ~foo

		UnaryNode *node = MakeNode<UnaryNode>(parser->current.location, arena);
		node->op = UnaryOp_BitNegate;

		AdvanceToken(parser, lexer);

		node->expr = ParseAtom(parser, lexer, arena);

		return node;
	}

	if (parser->current.kind == TokenKind_Identifier)
	{
		// variable access

		VarNode *node = MakeNode<VarNode>(parser->current.location, arena);
		node->name = parser->current.str;

		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_True)
	{
		BoolLiteralNode *node = MakeNode<BoolLiteralNode>(parser->current.location, arena);
		node->value = true;
		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_False)
	{
		BoolLiteralNode *node = MakeNode<BoolLiteralNode>(parser->current.location, arena);
		node->value = false;
		AdvanceToken(parser, lexer);

		return node;
	}

	if (parser->current.kind == TokenKind_Ampersand)
	{
		AddressOfNode *node = MakeNode<AddressOfNode>(parser->current.location, arena);
		AdvanceToken(parser, lexer);

		node->what = ParseAtom(parser, lexer, arena);

		return node;
	}

	if (parser->current.kind == TokenKind_Cast)
	{
		CastNode *node = MakeNode<CastNode>(parser->current.location, arena);
		AdvanceToken(parser, lexer);

		ExpectToken(parser, lexer, TokenKind_OpenParen);

		node->targetType = ParseType(parser, lexer, arena);

		ExpectToken(parser, lexer, TokenKind_CloseParen);

		node->what = ParseAtom(parser, lexer, arena);

		return node;
	}

	UnexpectedCurrentToken(parser);

	return nullptr;
}

internal Node *
ParseAtom(Parser *parser, Lexer *lexer, Arena *arena)
{
	Node *result = nullptr;
	
	// allow implicit enum inference (e: MyEnum = .Foo)
	if (parser->current.kind != TokenKind_Dot)
	{
		result = ParseAtom_Inner(parser, lexer, arena);
	}

	while (parser->current.kind == TokenKind_Dot
		   || parser->current.kind == TokenKind_OpenBracket
		   || parser->current.kind == TokenKind_OpenParen
		   || parser->current.kind == TokenKind_DotStar)
	{
		switch (parser->current.kind)
		{
			default:
			{
				Assert(false);
			} break;

			case TokenKind_Dot:
			{
				FieldAccessNode *node = MakeNode<FieldAccessNode>(parser->current.location, arena);
				node->expr = result;

				ExpectToken(parser, lexer, TokenKind_Dot);

				node->fieldName = parser->current.str;

				ExpectToken(parser, lexer, TokenKind_Identifier);

				result = node;
			} break;

			case TokenKind_OpenBracket:
			{
				SubscriptNode *node = MakeNode<SubscriptNode>(parser->current.location, arena);
				node->arrayExpr = result;

				ExpectToken(parser, lexer, TokenKind_OpenBracket);

				node->indexExpr = ParseExpression(parser, lexer, 0, arena);

				ExpectToken(parser, lexer, TokenKind_CloseBracket);

				result = node;
			} break;

			case TokenKind_OpenParen:
			{
				CallNode *node = MakeNode<CallNode>(parser->current.location, arena);
				node->callee = result;

				ParseCallArguments(parser, lexer, node, arena);

				result = node;
			} break;

			case TokenKind_DotStar:
			{
				DerefNode *node = MakeNode<DerefNode>(parser->current.location, arena);
				node->what = result;

				ExpectToken(parser, lexer, TokenKind_DotStar);

				result = node;
			} break;
		}
	}

	return result;
}

internal Node *
ParseExpression(Parser *parser, Lexer *lexer,
				int minBindingPower, Arena *arena)
{
	Node *lhs = ParseAtom(parser, lexer, arena);
	for (;;)
	{
		int bindingPower = LeftBindingPower(parser->current.kind);
		if (bindingPower <= minBindingPower)
		{
			break;
		}

		TokenKind kind = parser->current.kind;
		SourceLocation location = parser->current.location;

		AdvanceToken(parser, lexer);

		Node *rhs = ParseExpression(parser, lexer, bindingPower, arena);
		switch (kind)
		{
			default:
			{
				Assert(false);
			} break;

			case TokenKind_Plus:           {lhs = MakeBinaryNode(BinaryOp_Add,          location, lhs, rhs, arena);} break;
			case TokenKind_Minus:          {lhs = MakeBinaryNode(BinaryOp_Subtract,     location, lhs, rhs, arena);} break;
			case TokenKind_Star:           {lhs = MakeBinaryNode(BinaryOp_Multiply,     location, lhs, rhs, arena);} break;
			case TokenKind_Slash:          {lhs = MakeBinaryNode(BinaryOp_Divide,       location, lhs, rhs, arena);} break;
			case TokenKind_Percent:        {lhs = MakeBinaryNode(BinaryOp_Modulo,       location, lhs, rhs, arena);} break;
			case TokenKind_Less:           {lhs = MakeBinaryNode(BinaryOp_Less,         location, lhs, rhs, arena);} break;
			case TokenKind_Greater:        {lhs = MakeBinaryNode(BinaryOp_Greater,      location, lhs, rhs, arena);} break;
			case TokenKind_EqualEqual:     {lhs = MakeBinaryNode(BinaryOp_EqualEqual,   location, lhs, rhs, arena);} break;
			case TokenKind_LessEqual:      {lhs = MakeBinaryNode(BinaryOp_LessEqual,    location, lhs, rhs, arena);} break;
			case TokenKind_GreaterEqual:   {lhs = MakeBinaryNode(BinaryOp_GreaterEqual, location, lhs, rhs, arena);} break;
			case TokenKind_BangEqual:      {lhs = MakeBinaryNode(BinaryOp_NotEqual,     location, lhs, rhs, arena);} break;
			case TokenKind_AmpAmp:         {lhs = MakeBinaryNode(BinaryOp_LogicalAnd,   location, lhs, rhs, arena);} break;
			case TokenKind_PipePipe:       {lhs = MakeBinaryNode(BinaryOp_LogicalOr,    location, lhs, rhs, arena);} break;
			case TokenKind_GreaterGreater: {lhs = MakeBinaryNode(BinaryOp_ShiftRight,   location, lhs, rhs, arena);} break;
			case TokenKind_LessLess:       {lhs = MakeBinaryNode(BinaryOp_ShiftLeft,    location, lhs, rhs, arena);} break;
			case TokenKind_Ampersand:      {lhs = MakeBinaryNode(BinaryOp_BitAnd,       location, lhs, rhs, arena);} break;
			case TokenKind_Pipe:           {lhs = MakeBinaryNode(BinaryOp_BitOr,        location, lhs, rhs, arena);} break;
			case TokenKind_Caret:          {lhs = MakeBinaryNode(BinaryOp_BitXor,       location, lhs, rhs, arena);} break;
		}
	}

	return lhs;
}

internal Node *
ParseStatement(Parser *parser, Lexer *lexer, Arena *arena);

internal BlockNode *
ParseBlock(Parser *parser, Lexer *lexer, Arena *arena)
{
	BlockNode *block = MakeNode<BlockNode>(parser->current.location, arena);

	ExpectToken(parser, lexer, TokenKind_OpenBrace);

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseBrace)
	{
		Node *statement = ParseStatement(parser, lexer, arena);
		if (parser->hadError)
		{
			break;
		}

		if (statement)
		{
			Append(&block->statements, statement);
		}
		else
		{
			// it's an empty statement - ignore it
		}
	}

	ExpectToken(parser, lexer, TokenKind_CloseBrace);

	return block;
}

internal Node *
ParseReturnStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	ReturnNode *node = MakeNode<ReturnNode>(parser->current.location, arena);

	// eat the 'return'
	AdvanceToken(parser, lexer);

	if (parser->current.kind == TokenKind_Semicolon)
	{
		// bare return;
	}
	else
	{
		// return expr;

		node->expr = ParseExpression(parser, lexer, 0, arena);	
	}

	ExpectToken(parser, lexer, TokenKind_Semicolon);

	return node;
}

internal Node *
ParseBlockOrSingleStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	if (parser->current.kind == TokenKind_OpenBrace)
	{
		return ParseBlock(parser, lexer, arena);
	}

	return ParseStatement(parser, lexer, arena);
}

internal Node *
ParseCaseBlock(Parser *parser, Lexer *lexer,
			   Arena *arena, bool *isFallthrough)
{
	BlockNode *block = MakeNode<BlockNode>(parser->current.location, arena);

	while (!parser->hadError
		   && parser->current.kind != TokenKind_Case
		   && parser->current.kind != TokenKind_Default
		   && parser->current.kind != TokenKind_CloseBrace)
	{
		if (parser->current.kind == TokenKind_Hash)
		{
			Token peek = PeekToken(lexer);
			if (peek.str == "fallthrough")
			{
				ExpectToken(parser, lexer, TokenKind_Hash);
				ExpectToken(parser, lexer, TokenKind_Identifier);
				ExpectToken(parser, lexer, TokenKind_Semicolon);

				*isFallthrough = true;

				continue;
			}
		}

		Node *statement = ParseStatement(parser, lexer, arena);

		if (parser->hadError)
		{
			break;
		}

		if (statement)
		{
			Append(&block->statements, statement);
		}
		else
		{
			// it's an empty statement - ignore it
		}
	}

	return block;
}

internal Node *
ParseIfStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	// if expr { statements; }

	IfNode *node = MakeNode<IfNode>(parser->current.location, arena);

	// eat the 'if'
	AdvanceToken(parser, lexer);

	node->condition = ParseExpression(parser, lexer, 0, arena);	

	node->thenBlock = ParseBlockOrSingleStatement(parser, lexer, arena);

	if (parser->current.kind == TokenKind_Else)
	{
		// eat the 'else'
		AdvanceToken(parser, lexer);

		node->elseBlock = ParseBlockOrSingleStatement(parser, lexer, arena);
	}

	return node;
}

internal Node *
ParseWhileStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	// while expr { statements; }

	WhileNode *node = MakeNode<WhileNode>(parser->current.location, arena);

	// eat the 'while'
	AdvanceToken(parser, lexer);

	node->condition = ParseExpression(parser, lexer, 0, arena);	

	node->body = ParseBlockOrSingleStatement(parser, lexer, arena);

	return node;
}

internal Node *
ParseForLoopIncrementStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	Node *node = nullptr;

	if (parser->current.kind == TokenKind_OpenBrace)
	{
		node = ParseBlock(parser, lexer, arena);
	}
	else
	{
		int saveNumInsertSemicolons = parser->numInsertSemicolons;
		parser->numInsertSemicolons++;

		node = ParseStatement(parser, lexer, arena);

		parser->numInsertSemicolons = saveNumInsertSemicolons;
	}

	return node;
}

internal Node *
ParseForStatement(Parser *parser, Lexer *lexer, Arena *arena, bool parenthesis)
{
	// for init; cond; incr { statements; }
	
	ForNode *node = MakeNode<ForNode>(parser->current.location, arena);

	node->init = ParseStatement(parser, lexer, arena);

	if (parser->current.kind != TokenKind_Semicolon)
	{
		node->cond = ParseExpression(parser, lexer, 0, arena);
	}

	ExpectToken(parser, lexer, TokenKind_Semicolon);

	if (!(parenthesis && parser->current.kind == TokenKind_CloseParen))
	{
		node->incr = ParseForLoopIncrementStatement(parser, lexer, arena);
	}

	if (parenthesis)
	{
		ExpectToken(parser, lexer, TokenKind_CloseParen);
	}

	node->body = ParseBlockOrSingleStatement(parser, lexer, arena);

	return node;
}

internal Node *
ParseForeachStatement(Parser *parser, Lexer *lexer, Arena *arena, bool parenthesis)
{
	string indexName = "__index";

	Token peek = PeekToken(lexer);
	if (peek.kind == TokenKind_Comma)
	{
		// for index, value in what { }

		indexName = parser->current.str;
		ExpectToken(parser, lexer, TokenKind_Identifier);
		ExpectToken(parser, lexer, TokenKind_Comma);
	}

	bool iterateByPointer = false;

	if (parser->current.kind == TokenKind_Star)
	{
		ExpectToken(parser, lexer, TokenKind_Star);
		iterateByPointer = true;
	}

	string iteratorName = parser->current.str;
	ExpectToken(parser, lexer, TokenKind_Identifier);

	ExpectToken(parser, lexer, TokenKind_In);

	Node *from = ParseExpression(parser, lexer, 0, arena);

	if (parser->current.kind == TokenKind_DotDotLess
		|| parser->current.kind == TokenKind_DotDotEqual
		|| parser->current.kind == TokenKind_DotDot)
	{
		// for it in from..<to { statements; }

		if (iterateByPointer)
		{
			ErrorAtCurrent(parser, "cannot iterate by pointer in a range-based for loop");
			return nullptr;
		}

		RangeBasedForNode *node = MakeNode<RangeBasedForNode>(parser->current.location, arena);
		node->iteratorName = iteratorName;
		node->from = from;

		if (parser->current.kind == TokenKind_DotDotEqual
			|| parser->current.kind == TokenKind_DotDot)
		{
			node->inclusiveUpperBound = true;
		}

		AdvanceToken(parser, lexer);

		node->to = ParseExpression(parser, lexer, 0, arena);

		if (parenthesis)
		{
			ExpectToken(parser, lexer, TokenKind_CloseParen);
		}

		node->body = ParseBlockOrSingleStatement(parser, lexer, arena);

		return node;
	}
	else
	{
		// for it in what { statements; }

		Node *what = from;

		ForeachNode *node = MakeNode<ForeachNode>(parser->current.location, arena);
		node->iteratorName = iteratorName;
		node->indexName = indexName;
		node->what = what;
		node->iterateByPointer = iterateByPointer;

		if (parenthesis)
		{
			ExpectToken(parser, lexer, TokenKind_CloseParen);
		}

		node->body = ParseBlockOrSingleStatement(parser, lexer, arena);

		return node;
	}
}

internal Node *
ParseDeferStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	DeferNode *node = MakeNode<DeferNode>(parser->current.location, arena);

	AdvanceToken(parser, lexer); // eat the 'defer'

	node->what = ParseBlockOrSingleStatement(parser, lexer, arena);

	return node;
}

internal Node *
ParseSwitchStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	SwitchNode *node = MakeNode<SwitchNode>(parser->current.location, arena);

	ExpectToken(parser, lexer, TokenKind_Switch);

	node->expr = ParseExpression(parser, lexer, 0, arena);

	ExpectToken(parser, lexer, TokenKind_OpenBrace);

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseBrace)
	{
		if (parser->current.kind == TokenKind_Case)
		{
			CaseNode *caseNode = MakeNode<CaseNode>(parser->current.location, arena);

			ExpectToken(parser, lexer, TokenKind_Case);

			caseNode->label = ParseExpression(parser, lexer, 0, arena);

			ExpectToken(parser, lexer, TokenKind_Colon);

			caseNode->body = ParseCaseBlock(parser, lexer, arena, &caseNode->isFallthrough);

			Append(&node->cases, caseNode);
		}
		else if (parser->current.kind == TokenKind_Default)
		{
			CaseNode *caseNode = MakeNode<CaseNode>(parser->current.location, arena);

			ExpectToken(parser, lexer, TokenKind_Default);
			ExpectToken(parser, lexer, TokenKind_Colon);

			caseNode->body = ParseCaseBlock(parser, lexer, arena, &caseNode->isFallthrough);

			Append(&node->cases, caseNode);

			if (node->hasDefault)
			{
				ErrorAtCurrent(parser, "default case was already defined");
			}

			node->hasDefault = true;
		}
		else
		{
			UnexpectedCurrentToken(parser);
		}
	}

	ExpectToken(parser, lexer, TokenKind_CloseBrace);

	return node;
}

internal Node *
ParseStructDefinition(Parser *parser, Lexer *lexer, Arena *arena, string structName)
{
	StructDeclNode *node = MakeNode<StructDeclNode>(parser->current.location, arena);
	node->name = structName;

	ExpectToken(parser, lexer, TokenKind_Struct);

	ExpectToken(parser, lexer, TokenKind_OpenBrace);

	bool multipleDeclarations = false;
	int explicitSetOffset = -1;
	bool importMembers = false;
	bool asField = false;

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseBrace)
	{
		if (parser->current.kind == TokenKind_Hash)
		{
			ExpectToken(parser, lexer, TokenKind_Hash);

			if (parser->current.str == "offset")
			{
				ExpectToken(parser, lexer, TokenKind_Identifier);

				explicitSetOffset = (int)parser->current.int64Value;

				ExpectToken(parser, lexer, TokenKind_Int64Literal);
				ExpectToken(parser, lexer, TokenKind_Semicolon);
			}
			else if (parser->current.str == "as")
			{
				ExpectToken(parser, lexer, TokenKind_Identifier);

				asField = true;
			}
			else
			{
				UnexpectedCurrentToken(parser);
			}

			continue;
		}

		if (parser->current.kind == TokenKind_Using)
		{
			ExpectToken(parser, lexer, TokenKind_Using);
			importMembers = true;

			continue;
		}

		StructFieldDeclNode *field = MakeNode<StructFieldDeclNode>(parser->current.location, arena);
		field->name = parser->current.str;
		field->explicitSetOffset = explicitSetOffset;
		field->importMembers = importMembers;
		field->asField = asField;

		explicitSetOffset = -1;
		importMembers = false;
		asField = false;

		ExpectToken(parser, lexer, TokenKind_Identifier);

		if (parser->current.kind == TokenKind_Comma)
		{
			ExpectToken(parser, lexer, TokenKind_Comma);

			field->type.kind = TypeKind_InferMe;

			multipleDeclarations = true;
		}
		else
		{
			ExpectToken(parser, lexer, TokenKind_Colon);

			field->type = ParseType(parser, lexer, arena);

			ExpectToken(parser, lexer, TokenKind_Semicolon);

			if (multipleDeclarations)
			{
				for (StructFieldDeclNode *it : node->fields)
				{
					if (it->type.kind == TypeKind_InferMe)
					{
						it->type = field->type;
					}
				}

				multipleDeclarations = false;
			}
		}

		Append(&node->fields, field);
	}

	ExpectToken(parser, lexer, TokenKind_CloseBrace);

	return node;
}

internal Node *
ParseConstantDefinition(Parser *parser, Lexer *lexer, Arena *arena, string constantName, Type type)
{
	ConstantDeclNode *node = MakeNode<ConstantDeclNode>(parser->current.location, arena);
	node->name = constantName;
	node->type = type;

	node->expr = ParseExpression(parser, lexer, 0, arena);

	ExpectToken(parser, lexer, TokenKind_Semicolon);

	return node;
}

internal Node *
ParseEnumDefinition(Parser *parser, Lexer *lexer, Arena *arena, string enumName)
{
	EnumDeclNode *node = MakeNode<EnumDeclNode>(parser->current.location, arena);
	node->name = enumName;

	ExpectToken(parser, lexer, TokenKind_Enum);

	node->underlyingType.kind = TypeKind_Int64;

	if (parser->current.kind != TokenKind_OpenBrace)
	{
		node->underlyingType = ParseType(parser, lexer, arena);

		if (!IsInteger(node->underlyingType))
		{
			ErrorAtCurrent(parser, "underlying type of enum must be an integer type");
		}
	}

	ExpectToken(parser, lexer, TokenKind_OpenBrace);

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseBrace)
	{
		EnumeratorDeclNode *enumerator = MakeNode<EnumeratorDeclNode>(parser->current.location, arena);
		enumerator->name = parser->current.str;

		ExpectToken(parser, lexer, TokenKind_Identifier);

		if (parser->current.kind == TokenKind_Colon)
		{
			ExpectToken(parser, lexer, TokenKind_Colon);
			ExpectToken(parser, lexer, TokenKind_Colon);

			enumerator->value = ParseExpression(parser, lexer, 0, arena);
		}

		ExpectToken(parser, lexer, TokenKind_Semicolon);

		Append(&node->enumerators, enumerator);
	}

	ExpectToken(parser, lexer, TokenKind_CloseBrace);

	return node;
}

internal Node *
ParseMacroDefinition(Parser *parser, Lexer *lexer, Arena *arena, string macroName)
{
	// foo :: macro(a, b, c) { statements; }

	MacroDeclNode *node = MakeNode<MacroDeclNode>(parser->current.location, arena);
	node->name = macroName;

	ExpectToken(parser, lexer, TokenKind_Macro);

	if (parser->current.kind == TokenKind_OpenParen)
	{
		ExpectToken(parser, lexer, TokenKind_OpenParen);

		while (!parser->hadError
			   && parser->current.kind != TokenKind_CloseParen)
		{
			if (node->params.count != 0)
			{
				ExpectToken(parser, lexer, TokenKind_Comma);
			}

			ParamNode *param = MakeNode<ParamNode>(parser->current.location, arena);
			param->name = parser->current.str;

			ExpectToken(parser, lexer, TokenKind_Identifier); // eat the param name

			Append(&node->params, param);
		}

		AdvanceToken(parser, lexer); // eat the ')'
	}
	else
	{
		node->isExpressionMacro = true;
	}

	while (parser->current.kind == TokenKind_Hash)
	{
		AdvanceToken(parser, lexer); // eat the '#'

		if (parser->current.str == "no_bind")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);
			node->dontBind = true;
		}
		else
		{
			UnexpectedCurrentToken(parser);
		}
	}

	if (node->isExpressionMacro)
	{
		node->body = ParseExpression(parser, lexer, 0, arena);
		ExpectToken(parser, lexer, TokenKind_Semicolon);
	}
	else
	{
		node->body = ParseBlock(parser, lexer, arena);
	}

	return node;
}

internal Node *
ParseDeclaration(Parser *parser, Lexer *lexer, Arena *arena)
{
	string name = parser->current.str;
	ExpectToken(parser, lexer, TokenKind_Identifier);

	ExpectToken(parser, lexer, TokenKind_Colon);

	Type type = {TypeKind_InferMe};

	if (!(parser->current.kind == TokenKind_Equal || parser->current.kind == TokenKind_Colon))
	{
		type = ParseType(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_Equal)
	{
		// name : <Type> = expr;

		VarDeclNode *node = MakeNode<VarDeclNode>(parser->current.location, arena);
		node->name = name;
		node->type = type;

		ExpectToken(parser, lexer, TokenKind_Equal);

		if (parser->current.kind == TokenKind_TripleDash)
		{
			if (node->type.kind == TypeKind_InferMe)
			{
				ErrorAtCurrent(parser, "cannot infer the type of '---'");
			}

			ExpectToken(parser, lexer, TokenKind_TripleDash);
			node->isUninitialized = true;
		}
		else
		{
			node->expr = ParseExpression(parser, lexer, 0, arena);
		}

		ExpectToken(parser, lexer, TokenKind_Semicolon);

		return node;
	}
	
	if (parser->current.kind == TokenKind_Colon)
	{
		// name : <Type> : something;

		ExpectToken(parser, lexer, TokenKind_Colon);

		if (parser->current.kind == TokenKind_Struct)
		{
			return ParseStructDefinition(parser, lexer, arena, name);
		}

		if (parser->current.kind == TokenKind_Enum)
		{
			return ParseEnumDefinition(parser, lexer, arena, name);
		}

		if (parser->current.kind == TokenKind_Macro)
		{
			return ParseMacroDefinition(parser, lexer, arena, name);
		}

		return ParseConstantDefinition(parser, lexer, arena, name, type);
	}

	// name : Type;

	VarDeclNode *node = MakeNode<VarDeclNode>(parser->current.location, arena);
	node->name = name;
	node->type = type;

	ExpectToken(parser, lexer, TokenKind_Semicolon);

	return node;
}

internal Node *
ParseStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	if (parser->current.kind == TokenKind_If)
	{
		return ParseIfStatement(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_While)
	{
		return ParseWhileStatement(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_For)
	{
		ExpectToken(parser, lexer, TokenKind_For);

		bool parenthesis = false;

		if (parser->current.kind == TokenKind_OpenParen)
		{
			ExpectToken(parser, lexer, TokenKind_OpenParen);
			parenthesis = true;
		}

		Token peek0 = parser->current;
		Token peek1 = PeekToken(lexer, 1);

		if (peek0.kind == TokenKind_Star
			|| peek1.kind == TokenKind_In
			|| peek1.kind == TokenKind_Comma)
		{
			return ParseForeachStatement(parser, lexer, arena, parenthesis);
		}
		else
		{
			return ParseForStatement(parser, lexer, arena, parenthesis);
		}
	}

	if (parser->current.kind == TokenKind_Defer)
	{
		return ParseDeferStatement(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_Switch)
	{
		return ParseSwitchStatement(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_Yield)
	{
		YieldNode *node = MakeNode<YieldNode>(parser->current.location, arena);
		ExpectToken(parser, lexer, TokenKind_Yield);
		ExpectToken(parser, lexer, TokenKind_Semicolon);
		return node;
	}

	if (parser->current.kind == TokenKind_OpenBrace)
	{
		return ParseBlock(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_Return)
	{
		return ParseReturnStatement(parser, lexer, arena);
	}

	if (parser->current.kind == TokenKind_Break)
	{
		BreakNode *node = MakeNode<BreakNode>(parser->current.location, arena);
		AdvanceToken(parser, lexer); // eat the 'break'
		ExpectToken(parser, lexer, TokenKind_Semicolon);
		return node;
	}

	if (parser->current.kind == TokenKind_Continue)
	{
		ContinueNode *node = MakeNode<ContinueNode>(parser->current.location, arena);
		AdvanceToken(parser, lexer); // eat the 'continue'
		ExpectToken(parser, lexer, TokenKind_Semicolon);
		return node;
	}

	if (parser->current.kind == TokenKind_Identifier)
	{
		Token peekToken = PeekToken(lexer);
		if (peekToken.kind == TokenKind_Colon)
		{
			return ParseDeclaration(parser, lexer, arena);
		}
	}

	if (parser->current.kind == TokenKind_Hash)
	{
		ExpectToken(parser, lexer, TokenKind_Hash);

		if (parser->current.str == "assert")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);

			StaticAssertNode *node = MakeNode<StaticAssertNode>(parser->current.location, arena);

			ExpectToken(parser, lexer, TokenKind_OpenParen);

			node->what = ParseExpression(parser, lexer, 0, arena);

			if (parser->current.kind == TokenKind_Comma)
			{
				ExpectToken(parser, lexer, TokenKind_Comma);

				node->message = parser->current.str;
				ExpectToken(parser, lexer, TokenKind_String);
			}

			ExpectToken(parser, lexer, TokenKind_CloseParen);

			return node;
		}
		else
		{
			UnexpectedCurrentToken(parser);

			return nullptr;
		}
	}

	if (parser->current.kind == TokenKind_Semicolon)
	{
		// bare semicolon - empty statement

		// call ExpectToken instead of AdvanceToken to handle semicolon insertion
		ExpectToken(parser, lexer, TokenKind_Semicolon);

		return nullptr;
	}

	Node *expr = ParseExpression(parser, lexer, 0, arena);

	if (parser->current.kind == TokenKind_Equal)
	{
		// assignment
		// lhs = rhs;

		AssignNode *node = MakeNode<AssignNode>(parser->current.location, arena);
		node->lhs = expr;

		AdvanceToken(parser, lexer); // eat the '='

		node->rhs = ParseExpression(parser, lexer, 0, arena);

		ExpectToken(parser, lexer, TokenKind_Semicolon);

		return node;
	}

	{
		// compound assignment operators

		struct CompoundOperator
		{
			TokenKind token;
			BinaryOp op;
		};

		CompoundOperator operators[] =
		{
			{TokenKind_PlusEqual,    BinaryOp_Add},
			{TokenKind_MinusEqual,   BinaryOp_Subtract},
			{TokenKind_PercentEqual, BinaryOp_Modulo},
			{TokenKind_StarEqual,    BinaryOp_Multiply},
			{TokenKind_SlashEqual,   BinaryOp_Divide},
		};

		for (auto &it : operators)
		{
			if (parser->current.kind == it.token)
			{
				AssignNode *node = MakeNode<AssignNode>(parser->current.location, arena);
				node->lhs = expr;

				AdvanceToken(parser, lexer);

				Node *binLhs = CopyAST(expr, arena);
				Node *binRhs = ParseExpression(parser, lexer, 0, arena);

				node->rhs = MakeBinaryNode(it.op, parser->current.location, binLhs, binRhs, arena);

				ExpectToken(parser, lexer, TokenKind_Semicolon);

				return node;
			}
		}
	}

	// bare expression
	// expr;
	ExpectToken(parser, lexer, TokenKind_Semicolon);
	return expr;
}

internal Node *
ParseFunctionDefinition(Parser *parser, Lexer *lexer, Arena *arena, string functionName)
{
	// function definition

	// main :: proc(foo: int) -> i64 { statements; }

	SmallArray<ParamNode *, 32> params = {};

	ProcDeclNode *node = MakeNode<ProcDeclNode>(parser->current.location, arena);
	node->name = functionName;
	node->stackSize = -1;

	ExpectToken(parser, lexer, TokenKind_Proc);

	ExpectToken(parser, lexer, TokenKind_OpenParen);

	bool haveDefaultArgs = false;
	bool multipleDeclarations = false;

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseParen)
	{
		if (params.count != 0)
		{
			ExpectToken(parser, lexer, TokenKind_Comma);
		}

		ParamNode *param = MakeNode<ParamNode>(parser->current.location, arena);

		param->name = parser->current.str;
		ExpectToken(parser, lexer, TokenKind_Identifier);

		if (parser->current.kind == TokenKind_Colon)
		{
			ExpectToken(parser, lexer, TokenKind_Colon);

			param->type.kind = TypeKind_InferMe;
			if (parser->current.kind != TokenKind_Equal)
			{
				param->type = ParseType(parser, lexer, arena);
			}

			if (parser->current.kind == TokenKind_Equal)
			{
				ExpectToken(parser, lexer, TokenKind_Equal);

				param->defaultValue = ParseExpression(parser, lexer, 0, arena);
				haveDefaultArgs = true;
			}
			else
			{
				if (haveDefaultArgs)
				{
					ErrorAtCurrent(parser, "missing default argument");
				}
			}

			if (multipleDeclarations)
			{
				for (auto *it : params)
				{
					if (it->type.kind == TypeKind_Unknown)
					{
						it->type = param->type;

						if (param->type.kind == TypeKind_InferMe)
						{
							ErrorAtCurrent(parser, "cannot use type inference with multiple variable declaration syntax");
						}
					}
				}

				multipleDeclarations = false;
			}
		}
		else if (parser->current.kind == TokenKind_Comma)
		{
			param->type.kind = TypeKind_Unknown;
			multipleDeclarations = true;
		}
		else
		{
			UnexpectedCurrentToken(parser);
		}

		Append(&params, param);
	}

	node->params = CopyIntoSlice(params, arena);

	AdvanceToken(parser, lexer); // eat the ')'

	node->returnType.kind = TypeKind_Void;

	if (parser->current.kind == TokenKind_Arrow)
	{
		AdvanceToken(parser, lexer); // eat the '->'

		node->returnType = ParseType(parser, lexer, arena);
	}

	node->linkName = node->name;

	while (parser->current.kind == TokenKind_Hash)
	{
		AdvanceToken(parser, lexer); // eat the '#'

		if (parser->current.str == "foreign")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);

			if (parser->current.kind == TokenKind_String)
			{
				node->linkName = Slice(parser->current.str, 1, -1);

				AdvanceToken(parser, lexer);
			}

			node->isForeign = true;
		}
		else if (parser->current.str == "coroutine")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);

			node->isCoroutine = true;
		}
		else if (parser->current.str == "variadic")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);

			node->isVariadic = true;
		}
		else
		{
			UnexpectedCurrentToken(parser);
		}
	}

	if (parser->current.kind == TokenKind_OpenBrace)
	{
		node->body = ParseBlock(parser, lexer, arena);
	}
	else
	{
		ExpectToken(parser, lexer, TokenKind_Semicolon);
	}

	return node;
}

internal Node *
ParseTypedef(Parser *parser, Lexer *lexer, Arena *arena, string typeName)
{
	// foo :: #type T;

	TypedefNode *node = MakeNode<TypedefNode>(parser->current.location, arena);
	node->name = typeName;

	node->type = ParseType(parser, lexer, arena);

	ExpectToken(parser, lexer, TokenKind_Semicolon);

	return node;
}

internal Node *
ParseEmbedStatement(Parser *parser, Lexer *lexer,
					Arena *arena, string varName)
{
	EmbedNode *node = MakeNode<EmbedNode>(parser->current.location, arena);
	node->name = varName;

	string filePath = Slice(parser->current.str, 1, -1);
	ExpectToken(parser, lexer, TokenKind_String);

	node->filePath = filePath;
	node->fileData = LoadFile(filePath, GetHeapAllocator());

	if (!node->fileData)
	{
		ErrorAtLocation(parser, node->location, "cannot open file '%s'", filePath);
		return nullptr;
	}

	ExpectToken(parser, lexer, TokenKind_Semicolon);

	return node;
}

internal Node *
ParseTopLevelStatement(Parser *parser, Lexer *lexer, Arena *arena);

internal BlockNode *
ParseTopLevelBlock(Parser *parser, Lexer *lexer, Arena *arena)
{
	BlockNode *block = MakeNode<BlockNode>(parser->current.location, arena);

	ExpectToken(parser, lexer, TokenKind_OpenBrace);

	while (!parser->hadError
		   && parser->current.kind != TokenKind_CloseBrace)
	{
		Node *statement = ParseTopLevelStatement(parser, lexer, arena);
		if (parser->hadError)
		{
			break;
		}

		if (statement)
		{
			Append(&block->statements, statement);
		}
		else
		{
			// it's an empty statement - ignore it
		}
	}

	ExpectToken(parser, lexer, TokenKind_CloseBrace);

	return block;
}

internal Node *
ParseTopLevelStatement(Parser *parser, Lexer *lexer, Arena *arena)
{
	if (parser->current.kind == TokenKind_Identifier)
	{
		string name = parser->current.str;
		ExpectToken(parser, lexer, TokenKind_Identifier);

		ExpectToken(parser, lexer, TokenKind_Colon);

		Type type = {TypeKind_InferMe};

		if (parser->current.kind != TokenKind_Colon
			&& parser->current.kind != TokenKind_Equal)
		{
			type = ParseType(parser, lexer, arena);
		}

		if (parser->current.kind == TokenKind_Colon)
		{
			// name : <Type> : something;

			ExpectToken(parser, lexer, TokenKind_Colon);

			if (parser->current.kind == TokenKind_Proc)
			{
				return ParseFunctionDefinition(parser, lexer, arena, name);
			}

			if (parser->current.kind == TokenKind_Struct)
			{
				return ParseStructDefinition(parser, lexer, arena, name);
			}

			if (parser->current.kind == TokenKind_Enum)
			{
				return ParseEnumDefinition(parser, lexer, arena, name);
			}

			if (parser->current.kind == TokenKind_Macro)
			{
				return ParseMacroDefinition(parser, lexer, arena, name);
			}

			if (parser->current.kind == TokenKind_Hash)
			{
				ExpectToken(parser, lexer, TokenKind_Hash);

				if (parser->current.str == "type")
				{
					ExpectToken(parser, lexer, TokenKind_Identifier);
					return ParseTypedef(parser, lexer, arena, name);
				}
				else if (parser->current.str == "embed")
				{
					ExpectToken(parser, lexer, TokenKind_Identifier);
					return ParseEmbedStatement(parser, lexer, arena, name);
				}
				else
				{
					UnexpectedCurrentToken(parser);
					return nullptr;
				}
			}

			return ParseConstantDefinition(parser, lexer, arena, name, type);
		}
		
		if (parser->current.kind == TokenKind_Equal)
		{
			// name : <Type> = something;

			ExpectToken(parser, lexer, TokenKind_Equal);

			ErrorAtCurrent(parser, "global variable with initializer is not implemented");

			return nullptr;
		}

		// global variable declaration
		// name : Type;
		VarDeclNode *node = MakeNode<VarDeclNode>(parser->current.location, arena);
		node->name = name;
		node->type = type;

		ExpectToken(parser, lexer, TokenKind_Semicolon);

		return node;
	}

	if (parser->current.kind == TokenKind_Semicolon)
	{
		// bare semicolon - empty statement
		AdvanceToken(parser, lexer);
		return nullptr;
	}

	if (parser->current.kind == TokenKind_Hash)
	{
		ExpectToken(parser, lexer, TokenKind_Hash);

		if (parser->current.kind == TokenKind_If)
		{
			StaticIfNode *node = MakeNode<StaticIfNode>(parser->current.location, arena);

			ExpectToken(parser, lexer, TokenKind_If);

			node->condition = ParseExpression(parser, lexer, 0, arena);

			node->thenBlock = ParseTopLevelBlock(parser, lexer, arena);

			if (parser->current.kind == TokenKind_Else)
			{
				ExpectToken(parser, lexer, TokenKind_Else);

				node->elseBlock = ParseTopLevelBlock(parser, lexer, arena);
			}

			return node;
		}

		if (parser->current.str == "link_library")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);

			CompileOptionNode *node = MakeNode<CompileOptionNode>(parser->current.location, arena);

			node->optionKind = CompileOptionKind_link_library;
			node->libPath = Slice(parser->current.str, 1, -1);

			if (!IsAbsolutePath(node->libPath))
			{
				string dir = StripFileName(lexer->fileName);
				node->libPath = Concat(dir, node->libPath, GetHeapAllocator());
			}

			ExpectToken(parser, lexer, TokenKind_String);

			ExpectToken(parser, lexer, TokenKind_Semicolon);

			return node;
		}

		if (parser->current.str == "link_system_library")
		{
			ExpectToken(parser, lexer, TokenKind_Identifier);

			CompileOptionNode *node = MakeNode<CompileOptionNode>(parser->current.location, arena);

			node->optionKind = CompileOptionKind_link_system_library;
			node->libPath = Slice(parser->current.str, 1, -1);

			ExpectToken(parser, lexer, TokenKind_String);

			ExpectToken(parser, lexer, TokenKind_Semicolon);

			return node;
		}

		if (parser->current.str == "use_vendor_lld")
		{
			CompileOptionNode *node = MakeNode<CompileOptionNode>(parser->current.location, arena);
			node->optionKind = CompileOptionKind_use_vendor_lld;

			ExpectToken(parser, lexer, TokenKind_Identifier);
			ExpectToken(parser, lexer, TokenKind_Semicolon);

			return node;
		}

		if (parser->current.str == "subsystem_console")
		{
			CompileOptionNode *node = MakeNode<CompileOptionNode>(parser->current.location, arena);
			node->optionKind = CompileOptionKind_subsystem_console;

			ExpectToken(parser, lexer, TokenKind_Identifier);
			ExpectToken(parser, lexer, TokenKind_Semicolon);

			return node;
		}

		if (parser->current.str == "subsystem_windows")
		{
			CompileOptionNode *node = MakeNode<CompileOptionNode>(parser->current.location, arena);
			node->optionKind = CompileOptionKind_subsystem_windows;

			ExpectToken(parser, lexer, TokenKind_Identifier);
			ExpectToken(parser, lexer, TokenKind_Semicolon);

			return node;
		}
	}

	UnexpectedCurrentToken(parser);

	return nullptr;
}

Node *ParseProgram(Parser *parser, Lexer *lexer, Arena *arena)
{
	PROFILE_FUNCTION();

	BlockNode *block = MakeNode<BlockNode>(parser->current.location, arena);

	while (!parser->hadError
		   && parser->current.kind != TokenKind_EOF)
	{
		Node *statement = ParseTopLevelStatement(parser, lexer, arena);
		if (parser->hadError)
		{
			break;
		}

		if (statement)
		{
			Append(&block->statements, statement);
		}
		else
		{
			// it's an empty statement - ignore it
		}
	}

	return block;
}
