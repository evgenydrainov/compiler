#pragma once

#include "base/base.h"
#include "parser.h"
#include "stack_frame.h"

struct Scope;
struct CompileOptions;

struct SemanticContext
{
	StackFrame frame;

	Scope *globalScope;
	Scope *currentScope;

	ProcDeclNode *currentFunction;

	Node *currentLoop;

	DynamicArray<GenerateCStringLiteral> cstringLiterals;
	DynamicArray<GenerateStringLiteral> stringLiterals;

	Arena *arena;

	CompileOptions *options;
	
	int macroInstantiationUniqueId;
	
	bool hadError;
	bool suppressErrors;
};

enum ExpressionContext
{
	ExpressionContext_Value,
	ExpressionContext_FieldOperand,
	ExpressionContext_Callee,
};

void SemanticPass(Node *_program, SemanticContext *context, Arena *arena);

void AnalyzeExpression(Node *baseNode, SemanticContext *context,
					   Type expectedType = {}, ExpressionContext expressionContext = ExpressionContext_Value);

template <typename... Args>
inline void
Error(SemanticContext *context, Node *node, string format, Args... args)
{
	if (!context->suppressErrors)
	{
		FilePrint(stderr, "%s(%d, %d): error: ", node->location.fileName, node->location.line, node->location.column);
		FilePrint(stderr, format, args...);
		FilePrint(stderr, "\n");
	}
	context->hadError = true;
}

template <typename... Args>
inline void
Note(SemanticContext *context, Node *node, string format, Args... args)
{
	if (!context->suppressErrors)
	{
		FilePrint(stderr, "%s(%d, %d): note: ", node->location.fileName, node->location.line, node->location.column);
		FilePrint(stderr, format, args...);
		FilePrint(stderr, "\n");
	}
}
