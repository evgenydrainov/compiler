#pragma once

#include "base/base.h"
#include "type.h"

struct ProcDeclNode;

struct Function
{
	string name;
	string linkName;

	ProcInfo *info;
	ProcDeclNode *declaration;

	int frameSize;
	int numTimesReferenced;
};

struct FunctionTable
{
	DynamicArray<Function> functions;
};

inline Function *
LookupFunction(FunctionTable *table, string name)
{
	for (auto &it : table->functions)
	{
		if (it.name == name)
		{
			return &it;
		}
	}

	return nullptr;
}

inline Function *
DeclareFunction(FunctionTable *table, string name)
{
	Function *function = Append(&table->functions, {});
	function->name = name;
	function->frameSize = -1;

	return function;
}
