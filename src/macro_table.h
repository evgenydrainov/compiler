#pragma once

#include "base/base.h"

struct MacroDeclNode;

struct Macro
{
	string name;
	MacroDeclNode *decl;
};

struct MacroTable
{
	DynamicArray<Macro> macros;
};

inline Macro *
LookupMacro(MacroTable *table, string name)
{
	for (auto &it : table->macros)
	{
		if (it.name == name)
		{
			return &it;
		}
	}

	return nullptr;
}

inline Macro *
DeclareMacro(MacroTable *table, string name)
{
	Macro *result = Append(&table->macros, {});
	result->name = name;

	return result;
}
