#pragma once

#include "base_types.h"
#include "base_string.h"
#include "base_allocator.h"
#include "base_dynamic_array.h"
#include <stdio.h> // for snprintf

struct StringBuilder
{
	DynamicArray<char> buffer;
};

inline void
Init(StringBuilder *builder, Allocator allocator)
{
	builder->buffer.allocator = allocator;
}

inline void
Write(StringBuilder *builder, char ch)
{
	Append(&builder->buffer, ch);
}

inline void
Write(StringBuilder *builder, string str)
{
	AppendMany(&builder->buffer, str);
}

inline void
Write(StringBuilder *builder, bool value)
{
	Write(builder, value ? string{"true"} : string{"false"});
}

inline void
Write(StringBuilder *builder, const char *value)
{
	for (const char *it = value; *it; it++)
	{
		Write(builder, *it);
	}
}

inline void
Write(StringBuilder *builder, u64 value)
{
	if (value == 0)
	{
		Append(&builder->buffer, '0');
		return;
	}

	u64 magnitude = 1;
	for (u64 v = value/10; v > 0; v /= 10)
	{
		magnitude *= 10;
	}

	while (magnitude > 0)
	{
		char ch = '0' + ((value / magnitude) % 10);
		Append(&builder->buffer, ch);
		magnitude /= 10;
	}
}

inline void
Write(StringBuilder *builder, i64 value)
{
	if (value < 0)
	{
		Append(&builder->buffer, '-');
		value = -value;
	}

	Write(builder, (u64)value);
}

inline void
Write(StringBuilder *builder, u32 value)
{
	Write(builder, (u64)value);
}

inline void
Write(StringBuilder *builder, i32 value)
{
	Write(builder, (i64)value);
}

inline void
WriteHex(StringBuilder *builder, u64 value)
{
	if (value == 0)
	{
		Append(&builder->buffer, '0');
		return;
	}

	u64 magnitude = 1;
	for (u64 v = value/16; v > 0; v /= 16)
	{
		magnitude *= 16;
	}

	char alphabet[16] =
	{
		'0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F'
	};

	while (magnitude > 0)
	{
		char ch = alphabet[(value / magnitude) % 16];
		Append(&builder->buffer, ch);
		magnitude /= 16;
	}
}

inline void
WriteHex(StringBuilder *builder, u32 value)
{
	WriteHex(builder, (u64)value);
}

inline void
Write(StringBuilder *builder, f64 value)
{
	int length = snprintf(nullptr, 0, "%f", value) + 1;

	Reserve(&builder->buffer, builder->buffer.count + length);

	// TODO: get a portable float to string function
	snprintf(builder->buffer.end(), length, "%f", value);

	builder->buffer.count += length;

	// pop the null terminator
	builder->buffer.count--;
}

inline void
Write(StringBuilder *builder, f32 value)
{
	Write(builder, (f64)value);
}

inline string
ToString(StringBuilder builder)
{
	string result = {builder.buffer.data, builder.buffer.count};
	return result;
}
