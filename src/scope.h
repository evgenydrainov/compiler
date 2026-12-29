#pragma once

#include "base/base.h"
#include "lexer.h" // for SourceLocation
#include "constant.h"
#include "function.h"
#include "type.h"

enum EntityKind : u32
{
	EntityKind_LocalVar,
	EntityKind_GlobalVar,
	EntityKind_Constant,
	EntityKind_Macro,
	EntityKind_Function,
	EntityKind_Type,
};

struct Scope;
struct ProcDeclNode;
struct MacroDeclNode;

struct Entity
{
	EntityKind kind;
	string name;
	SourceLocation location;

	Scope *scope;
	Entity *next;

	union
	{
		struct
		{
			Type type;
			int stackOffset;
		} variable;

		ConstantValue constant;

		MacroDeclNode *macroDecl;

		Function function;

		Type type;
	};
};

struct Scope
{
	Scope *parent;
	ProcDeclNode *owner;

	List<Entity> entities;
};

inline Scope *
CreateScope(Arena *arena, Scope *parent, ProcDeclNode *owner)
{
	Scope *scope = PushStruct<Scope>(arena);

	scope->parent = parent;
	scope->owner = owner;

	return scope;
}

inline Entity *
LookupEntityInScope(Scope *scope, string name)
{
	for (auto *entity : scope->entities)
	{
		if (entity->name == name)
		{
			return entity;
		}
	}

	return nullptr;
}

inline Entity *
LookupEntity(Scope *scope, string name)
{
	while (scope)
	{
		Entity *entity = LookupEntityInScope(scope, name);
		if (entity)
		{
			return entity;
		}

		scope = scope->parent;
	}

	return nullptr;
}

inline Entity *
DeclareEntity(Arena *arena, Scope *scope, EntityKind kind, string name, SourceLocation location)
{
	if (LookupEntityInScope(scope, name))
	{
		return nullptr;
	}

	Entity *entity = PushStruct<Entity>(arena);

	entity->kind = kind;
	entity->name = name;
	entity->location = location;
	entity->scope = scope;

	if (kind == EntityKind_Function)
	{
		entity->function.frameSize = -1;
	}

	Append(&scope->entities, entity);

	return entity;
}

inline char *
GetEntityKindName(EntityKind kind)
{
	switch (kind)
	{
		case EntityKind_LocalVar:  return "local variable";
		case EntityKind_GlobalVar: return "global variable";
		case EntityKind_Constant:  return "constant";
		case EntityKind_Macro:     return "macro";
		case EntityKind_Function:  return "function";
		case EntityKind_Type:      return "type";
	}

	return "<error>";
}
