#pragma once

#include "base/base.h"
#include "parser.h"

struct SymbolTable;
struct FunctionTable;
struct TypeTable;
struct ConstantsTable;
struct MacroTable;

struct CompileOptions;

struct SemanticContext
{
	bool hadError;

	bool suppressErrors;

	SymbolTable    *symTable;
	SymbolTable    *globalTable;
	FunctionTable  *funcTable;
	TypeTable      *typeTable;
	ConstantsTable *constTable;
	MacroTable     *macroTable;

	ProcDeclNode *currentFunction;

	Node *currentLoop;

	dynamic_array<GenerateCStringLiteral> cstringLiterals;
	dynamic_array<GenerateStringLiteral> stringLiterals;

	Arena *arena;

	int macroInstantiationUniqueId;

	CompileOptions *options;
};

void SemanticPass(Node *_program,
				  SemanticContext *context,
				  Arena *arena);

void AnalyzeExpression(Node *baseNode,
					   SemanticContext *context,
					   Type expectedType = {});

template <typename... Args>
inline void
Error(SemanticContext *context, Node *node,
	  string format, Args... args)
{
	if (!context->suppressErrors)
	{
		file_print(stderr, "%s(%d, %d): error: ", node->location.fileName, node->location.line, node->location.column);
		file_print(stderr, format, args...);
		file_print(stderr, "\n");
	}
	context->hadError = true;
}

template <typename... Args>
inline void
Note(SemanticContext *context, Node *node,
	 string format, Args... args)
{
	if (!context->suppressErrors)
	{
		file_print(stderr, "%s(%d, %d): note: ", node->location.fileName, node->location.line, node->location.column);
		file_print(stderr, format, args...);
		file_print(stderr, "\n");
	}
}
