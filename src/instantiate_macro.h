#pragma once

#include "base/base.h"
#include "ast.h"

struct InstantiateContext
{
	Arena *arena;
	MacroDeclNode *macroDecl;
	int uniqueId;

	slice<Node *> arguments;
};

Node *InstantiateMacro(Node *baseNode, InstantiateContext *context);

inline Node *
CopyAST(Node *node, Arena *arena)
{
	InstantiateContext context = {};
	context.arena = arena;

	Node *result = InstantiateMacro(node, &context);

	return result;
}
