#pragma once

//#include "base/base.h"
//#include "type.h"
//#include "stack_frame.h"

//struct Symbol
//{
//	Type type;
//	string name;
//	int stackOffset;
//};

//struct SymbolTable
//{
//	DynamicArray<Symbol> symbols;
//	usize scopeStart;
//};

//inline Symbol *
//LookupSymbol(SymbolTable *table, string name, usize scopeStart)
//{
//	// search backwards
//	for (usize i = table->symbols.count; i-- != scopeStart;)
//	{
//		if (table->symbols[i].name == name)
//		{
//			return &table->symbols[i];
//		}
//	}
//
//	return nullptr;
//}

//inline Symbol *
//DeclareSymbol(SymbolTable *table, string name, Type type, StackFrame *frame)
//{
//	int stackOffset = AllocateStackSpace(frame, type);
//
//	Symbol *symbol = Append(&table->symbols, {});
//	symbol->name = name;
//	symbol->stackOffset = stackOffset;
//	symbol->type = type;
//
//	return symbol;
//}

//inline int
//ReserveSpace(SymbolTable *table, Type type, StackFrame *frame)
//{
//	int stackOffset = AllocateStackSpace(frame, type);
//	return stackOffset;
//}

//inline void
//ClearTable(SymbolTable *table)
//{
//	table->symbols.count = 0;
//	table->scopeStart = 0;
//}
