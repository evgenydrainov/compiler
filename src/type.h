#pragma once

#include "base/base.h"

#ifndef TYPE_USE_DECLSPEC_PROPERTY
#  define TYPE_USE_DECLSPEC_PROPERTY 0 // disable by default
#endif

#if TYPE_USE_DECLSPEC_PROPERTY
#  define TYPE_STRUCT_UNION_NAME data
#else
#  define TYPE_STRUCT_UNION_NAME
#endif

enum TypeKind : u32
{
	TypeKind_Unknown,
	TypeKind_InferMe,
	TypeKind_Void,

	TypeKind_Int8,
	TypeKind_Int16,
	TypeKind_Int32,
	TypeKind_Int64,

	TypeKind_UInt8,
	TypeKind_UInt16,
	TypeKind_UInt32,
	TypeKind_UInt64,

	TypeKind_Float32,
	TypeKind_Float64,

	TypeKind_Pointer,
	TypeKind_Proc,
	TypeKind_Enum,
	TypeKind_Bool,

	TypeKind_Struct,
	TypeKind_Array,
	TypeKind_Slice,
	TypeKind_DynamicArray,
};

struct StructInfo;
struct EnumInfo;
struct ProcInfo;
struct Node;
struct Type;

struct ArrayTypeInfo
{
	Type *elementType;
	Node *lengthExpr;
	int length;
};

struct Type
{
	TypeKind kind;
	string name;

	union
	{
		// TypeKind_Pointer
		Type *pointee;

		// TypeKind_Struct
		StructInfo *structInfo;

		// TypeKind_Enum
		EnumInfo *enumInfo;

		// TypeKind_Proc
		ProcInfo *procInfo;

		// TypeKind_Array, TypeKind_Slice, TypeKind_DynamicArray
		ArrayTypeInfo array;
	} TYPE_STRUCT_UNION_NAME;

#if TYPE_USE_DECLSPEC_PROPERTY
	NO_STEP_INTO Type *get_pointee()
	{
		Assert(kind == TypeKind_Pointer);
		return data.pointee;
	}

	NO_STEP_INTO void set_pointee(Type *pointee)
	{
		Assert(kind == TypeKind_Pointer);
		data.pointee = pointee;
	}

	NO_STEP_INTO StructInfo *get_structInfo()
	{
		Assert(kind == TypeKind_Struct);
		return data.structInfo;
	}

	NO_STEP_INTO void set_structInfo(StructInfo *structInfo)
	{
		Assert(kind == TypeKind_Struct);
		data.structInfo = structInfo;
	}

	NO_STEP_INTO EnumInfo *get_enumInfo()
	{
		Assert(kind == TypeKind_Enum);
		return data.enumInfo;
	}

	NO_STEP_INTO void set_enumInfo(EnumInfo *enumInfo)
	{
		Assert(kind == TypeKind_Enum);
		data.enumInfo = enumInfo;
	}

	NO_STEP_INTO ProcInfo *get_procInfo()
	{
		Assert(kind == TypeKind_Proc);
		return data.procInfo;
	}

	NO_STEP_INTO void set_procInfo(ProcInfo *procInfo)
	{
		Assert(kind == TypeKind_Proc);
		data.procInfo = procInfo;
	}

	NO_STEP_INTO ArrayTypeInfo &get_array()
	{
		Assert(kind == TypeKind_Array || kind == TypeKind_Slice || kind == TypeKind_DynamicArray);
		return data.array;
	}

	NO_STEP_INTO void set_array(ArrayTypeInfo array)
	{
		Assert(kind == TypeKind_Array || kind == TypeKind_Slice || kind == TypeKind_DynamicArray);
		data.array = array;
	}

	__declspec(property(get=get_pointee,    put=set_pointee))    Type *pointee;
	__declspec(property(get=get_structInfo, put=set_structInfo)) StructInfo *structInfo;
	__declspec(property(get=get_enumInfo,   put=set_enumInfo))   EnumInfo *enumInfo;
	__declspec(property(get=get_procInfo,   put=set_procInfo))   ProcInfo *procInfo;
	__declspec(property(get=get_array,      put=set_array))      ArrayTypeInfo array;
#endif
};

struct StructField
{
	StructField *next;
	string name;
	Type type;
	int offset;
};

struct StructInfo
{
	string name; // TODO: unused
	List<StructField> fields;
	Type asFieldType;
	int size;
	int alignment;
};

struct EnumeratorInfo
{
	string name;
	i64 value;
};

struct EnumInfo
{
	string name;
	slice<EnumeratorInfo> enumerators;
	Type underlyingType;
};

struct ParamInfo
{
	Type type;
};

struct ProcInfo
{
	slice<ParamInfo> params;
	Type returnType;
	bool isVariadic;
	bool isForeign;
	bool isCoroutine;
};

inline bool
AreEqual(Type *a, Type *b);

inline bool
AreEqual(ProcInfo *a, ProcInfo *b)
{
	if (a == b)
	{
		return true;
	}

	if (a->params.count != b->params.count)
	{
		return false;
	}

	if (a->isVariadic != b->isVariadic)
	{
		return false;
	}

	if (a->isForeign != b->isForeign)
	{
		return false;
	}

	if (a->isCoroutine != b->isCoroutine)
	{
		return false;
	}

	if (!AreEqual(&a->returnType, &b->returnType))
	{
		return false;
	}

	for (usize i = 0; i < a->params.count; i++)
	{
		if (!AreEqual(&a->params[i].type, &b->params[i].type))
		{
			return false;
		}
	}

	return true;
}

inline bool
AreEqual(Type *a, Type *b)
{
	if (a == b)
	{
		return true;
	}

	if (a->kind != b->kind)
	{
		return false;
	}

	if (a->kind == TypeKind_Pointer)
	{
		return AreEqual(a->pointee, b->pointee);
	}

	if (a->kind == TypeKind_Struct)
	{
		return (a->structInfo == b->structInfo);
	}

	if (a->kind == TypeKind_Enum)
	{
		return (a->enumInfo == b->enumInfo);
	}

	if (a->kind == TypeKind_Array)
	{
		return (a->array.length == b->array.length
				&& AreEqual(a->array.elementType, b->array.elementType));
	}

	if (a->kind == TypeKind_Slice)
	{
		return AreEqual(a->array.elementType, b->array.elementType);
	}

	if (a->kind == TypeKind_DynamicArray)
	{
		return AreEqual(a->array.elementType, b->array.elementType);
	}

	if (a->kind == TypeKind_Proc)
	{
		return AreEqual(a->procInfo, b->procInfo);
	}

	return true;
}

inline bool
IsComplete(Type type)
{
	//
	// NOTE: incomplete type == forward-declared type
	//

	bool result = true;

	switch (type.kind)
	{
		case TypeKind_Struct:
		{
			result = (type.structInfo != nullptr);
		} break;

		case TypeKind_Enum:
		{
			result = (type.enumInfo != nullptr
					  && IsComplete(type.enumInfo->underlyingType));
		} break;

		case TypeKind_Array:
		{
			result = (type.array.length > 0
					  && IsComplete(*type.array.elementType));
		} break;

		default: {} break;
	}

	return result;
}

inline int
SizeOfType(Type type)
{
	Assert(IsComplete(type));

	int result = 0;

	switch (type.kind)
	{
		case TypeKind_Int8:    {result = 1;} break;
		case TypeKind_Int16:   {result = 2;} break;
		case TypeKind_Int32:   {result = 4;} break;
		case TypeKind_Int64:   {result = 8;} break;

		case TypeKind_UInt8:   {result = 1;} break;
		case TypeKind_UInt16:  {result = 2;} break;
		case TypeKind_UInt32:  {result = 4;} break;
		case TypeKind_UInt64:  {result = 8;} break;

		case TypeKind_Float32: {result = 4;} break;
		case TypeKind_Float64: {result = 8;} break;

		case TypeKind_Pointer:      {result = 8;}  break;
		case TypeKind_Bool:         {result = 1;}  break;
		case TypeKind_Slice:        {result = 16;} break;
		case TypeKind_DynamicArray: {result = 24;} break;
		case TypeKind_Proc:         {result = 8;}  break;

		// NOTE: the size of a void type is asked when a function checks if
		// it has a large struct return value
		case TypeKind_Void:    {result = 1;} break;

		case TypeKind_Struct:
		{
			result = type.structInfo->size;
		} break;

		case TypeKind_Enum:
		{
			result = SizeOfType(type.enumInfo->underlyingType);
		} break;

		case TypeKind_Array:
		{
			int elementSize = SizeOfType(*type.array.elementType);
			result = type.array.length * elementSize;
		} break;

		case TypeKind_Unknown:
		case TypeKind_InferMe:
		{
			// Assert(false);
			result = 1;
		} break;
	}

	return result;
}

inline StructField *
FindField(StructInfo *info, string name)
{
	Assert(info, "type was not resolved");

	for (auto *it : info->fields)
	{
		if (it->name == name)
		{
			return it;
		}
	}

	return nullptr;
}

inline EnumeratorInfo *
FindEnumerator(EnumInfo *info, string name)
{
	Assert(info, "type was not resolved");

	for (auto &it : info->enumerators)
	{
		if (it.name == name)
		{
			return &it;
		}
	}

	return nullptr;
}

inline bool
IsSignedInteger(Type type)
{
	bool result = (type.kind == TypeKind_Int8 || type.kind == TypeKind_Int16
				   || type.kind == TypeKind_Int32 || type.kind == TypeKind_Int64);
	return result;
}

inline bool
IsUnsignedInteger(Type type)
{
	bool result = (type.kind == TypeKind_UInt8 || type.kind == TypeKind_UInt16
				   || type.kind == TypeKind_UInt32 || type.kind == TypeKind_UInt64);
	return result;
}

inline bool
IsInteger(Type type)
{
	bool result = (IsSignedInteger(type) || IsUnsignedInteger(type));
	return result;
}

inline bool
IsFloatingPoint(Type type)
{
	bool result = (type.kind == TypeKind_Float32 || type.kind == TypeKind_Float64);
	return result;
}

inline bool
IsRegisterSized(Type type)
{
	int size = SizeOfType(type);
	bool result = (size == 1 || size == 2 || size == 4 || size == 8);
	return result;
}

inline bool
IsIntegerLike(Type type)
{
	bool result = (IsInteger(type)
				   || type.kind == TypeKind_Pointer
				   || type.kind == TypeKind_Proc
				   || type.kind == TypeKind_Enum
				   || type.kind == TypeKind_Bool);
	return result;
}

inline bool
IsNumber(Type type)
{
	bool result = (IsInteger(type) || IsFloatingPoint(type));
	return result;
}

inline bool
IsAnyPointer(Type type)
{
	bool result = (type.kind == TypeKind_Pointer || type.kind == TypeKind_Proc);
	return result;
}

inline bool
IsVoidPointer(Type type)
{
	bool result = (type.kind == TypeKind_Pointer && type.pointee->kind == TypeKind_Void);
	return result;
}

inline int
AlignmentOfType(Type type)
{
	Assert(IsComplete(type));

	int result = 0;

	switch (type.kind)
	{
		case TypeKind_Struct:
		{
			result = type.structInfo->alignment;
		} break;

		case TypeKind_Array:
		{
			result = AlignmentOfType(*type.array.elementType);
		} break;

		case TypeKind_Slice:        {result = 8;} break;
		case TypeKind_DynamicArray: {result = 8;} break;

		default:
		{
			result = SizeOfType(type);
		} break;
	}

	Assert(result == 1 || result == 2
		   || result == 4 || result == 8);

	return result;
}

inline void
WriteType(Type type, StringBuilder *builder)
{
	if (type.name)
	{
		Write(builder, type.name);
		return;
	}

	switch (type.kind)
	{
		case TypeKind_Unknown: {Write(builder, "<error>");} break;
		case TypeKind_InferMe: {Write(builder, "<auto>");} break;

		case TypeKind_Void: {Write(builder, "void");} break;

		case TypeKind_Int8:  {Write(builder, "i8");} break;
		case TypeKind_Int16: {Write(builder, "i16");} break;
		case TypeKind_Int32: {Write(builder, "i32");} break;
		case TypeKind_Int64: {Write(builder, "i64");} break;

		case TypeKind_UInt8:  {Write(builder, "u8");} break;
		case TypeKind_UInt16: {Write(builder, "u16");} break;
		case TypeKind_UInt32: {Write(builder, "u32");} break;
		case TypeKind_UInt64: {Write(builder, "u64");} break;

		case TypeKind_Float32: {Write(builder, "f32");} break;
		case TypeKind_Float64: {Write(builder, "f64");} break;

		case TypeKind_Bool: {Write(builder, "bool");} break;

		case TypeKind_Pointer:
		{
			Write(builder, "*");
			WriteType(*type.pointee, builder);
		} break;

		case TypeKind_Struct:
		{
			Write(builder, type.name);
		} break;

		case TypeKind_Enum:
		{
			Write(builder, type.name);
		} break;

		case TypeKind_Array:
		{
			Write(builder, '[');
			Write(builder, type.array.length);
			Write(builder, ']');
			WriteType(*type.array.elementType, builder);
		} break;

		case TypeKind_Slice:
		{
			Write(builder, "[]");
			WriteType(*type.array.elementType, builder);
		} break;

		case TypeKind_DynamicArray:
		{
			Write(builder, "[..]");
			WriteType(*type.array.elementType, builder);
		} break;

		case TypeKind_Proc:
		{
			Write(builder, "proc(");

			bool needComma = false;
			int index = 0;

			for (auto &it : type.procInfo->params)
			{
				if (needComma)
				{
					Write(builder, ", ");
				}

				Write(builder, 'a');
				Write(builder, index++);
				Write(builder, ':');
				Write(builder, ' ');

				WriteType(it.type, builder);

				needComma = true;
			}

			Write(builder, ")");

			if (type.procInfo->returnType.kind != TypeKind_Void)
			{
				Write(builder, " -> ");
				WriteType(type.procInfo->returnType, builder);
			}

			if (type.procInfo->isForeign)
			{
				Write(builder, " #foreign");
			}

			if (type.procInfo->isVariadic)
			{
				Write(builder, " #variadic");
			}

			if (type.procInfo->isCoroutine)
			{
				Write(builder, " #coroutine");
			}
		} break;
	}
}

inline string
TypeToString(Type type)
{
	StringBuilder builder = {};
	Init(&builder, GetTempAllocator());

	WriteType(type, &builder);

	string result = ToString(builder);
	return result;
}

inline bool
IsVector2(Type type)
{
	bool result = (type.kind == TypeKind_Array
				   && type.array.length == 2
				   && type.array.elementType->kind == TypeKind_Float32);
	return result;
}

inline bool
IsVector3(Type type)
{
	bool result = (type.kind == TypeKind_Array
				   && type.array.length == 3
				   && type.array.elementType->kind == TypeKind_Float32);
	return result;
}

inline bool
IsVector4(Type type)
{
	bool result = (type.kind == TypeKind_Array
				   && type.array.length == 4
				   && type.array.elementType->kind == TypeKind_Float32);
	return result;
}

inline bool
IsVectorType(Type type)
{
	bool result = (IsVector2(type) || IsVector3(type) || IsVector4(type));
	return result;
}

inline bool
IntegerFits(Type type, i64 value)
{
	// TODO: handle i: u64 = 0xffffffffffffffff;

	bool result = false;

	switch (type.kind)
	{
		default: {} break;

		case TypeKind_Int8:  {result = (value >= INT8_MIN && value <= INT8_MAX);} break;
		case TypeKind_Int16: {result = (value >= INT16_MIN && value <= INT16_MAX);} break;
		case TypeKind_Int32: {result = (value >= INT32_MIN && value <= INT32_MAX);} break;
		case TypeKind_Int64: {result = true;} break;

		case TypeKind_UInt8:  {result = (value >= 0 && value <= UINT8_MAX);} break;
		case TypeKind_UInt16: {result = (value >= 0 && value <= UINT16_MAX);} break;
		case TypeKind_UInt32: {result = (value >= 0 && value <= UINT32_MAX);} break;
		case TypeKind_UInt64: {result = (value >= 0);} break;
	}

	return result;
}
