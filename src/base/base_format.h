#pragma once

#include "base_types.h"
#include "base_string.h"
#include "base_string_builder.h"
#include "base_assert.h"
#include "base_allocator.h"

enum FormatSpec : u32
{
	FormatSpec_v,
	FormatSpec_d,
	FormatSpec_u,
	FormatSpec_s,
	FormatSpec_f,
	FormatSpec_X,
	FormatSpec_zu,
	FormatSpec_lld,
	FormatSpec_llu,
	FormatSpec_llX,
};

struct FormatContext
{
	string format;
	FormatSpec spec;
	StringBuilder *builder;
};

inline void
Formatter(FormatContext *context, int value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_d);
	Write(context->builder, value);
}

inline void
Formatter(FormatContext *context, u32 value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_u
		   || context->spec == FormatSpec_X || context->spec == FormatSpec_zu);
	if (context->spec == FormatSpec_X)
	{
		WriteHex(context->builder, value);
	}
	else
	{
		Write(context->builder, value);
	}
}

inline void
Formatter(FormatContext *context, i64 value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_lld);
	Write(context->builder, value);
}

inline void
Formatter(FormatContext *context, u64 value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_llu
		   || context->spec == FormatSpec_llX || context->spec == FormatSpec_zu);
	if (context->spec == FormatSpec_llX)
	{
		WriteHex(context->builder, value);
	}
	else
	{
		Write(context->builder, value);
	}
}

inline void
Formatter(FormatContext *context, f32 value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_f);
	Write(context->builder, value);
}

inline void
Formatter(FormatContext *context, f64 value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_f);
	Write(context->builder, value);
}

inline void
Formatter(FormatContext *context, string value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_s);
	Write(context->builder, value);
}

inline void
Formatter(FormatContext *context, bool value)
{
	Assert(context->spec == FormatSpec_v);
	Write(context->builder, value);
}

inline void
Formatter(FormatContext *context, const char *value)
{
	Assert(context->spec == FormatSpec_v || context->spec == FormatSpec_s);
	Write(context->builder, value);
}

inline bool
WriteUntilPlaceholder(FormatContext *context)
{
	while (context->format)
	{
		if (context->format[0] != '%')
		{
			Write(context->builder, context->format[0]);
			Advance(&context->format);
			continue;
		}

		Advance(&context->format);

		if (!context->format)
		{
			Assert(false, "incomplete print format specifier");
			return false;
		}

		if (context->format[0] == '%')
		{
			Write(context->builder, '%');
			Advance(&context->format);
			continue;
		}
			
		usize length = 1;

		if (context->format[0] == 'v')
		{
			context->spec = FormatSpec_v;
		}
		else if (context->format[0] == 'd')
		{
			context->spec = FormatSpec_d;
		}
		else if (context->format[0] == 'u')
		{
			context->spec = FormatSpec_u;
		}
		else if (context->format[0] == 's')
		{
			context->spec = FormatSpec_s;
		}
		else if (context->format[0] == 'f')
		{
			context->spec = FormatSpec_f;
		}
		else if (context->format[0] == 'X')
		{
			context->spec = FormatSpec_X;
		}
		else if (StartsWith(context->format, "zu"))
		{
			context->spec = FormatSpec_zu;
			length = 2;
		}
		else if (StartsWith(context->format, "lld"))
		{
			context->spec = FormatSpec_lld;
			length = 3;
		}
		else if (StartsWith(context->format, "llu"))
		{
			context->spec = FormatSpec_llu;
			length = 3;
		}
		else if (StartsWith(context->format, "llX"))
		{
			context->spec = FormatSpec_llX;
			length = 3;
		}
		else
		{
			Assert(false, "invalid print format specifier");
		}

		Advance(&context->format, length);

		return true;
	}

	return false;
}

inline void
FormatString_Impl(FormatContext *context)
{
	while (WriteUntilPlaceholder(context))
	{
		Assert(false, "more placeholders than arguments");
	}
}

template <typename T, typename... Rest>
inline void
FormatString_Impl(FormatContext *context, T first, Rest... rest)
{
	bool found = WriteUntilPlaceholder(context);
	if (!found)
	{
		Assert(false, "more arguments than placeholders");
	}

	Formatter(context, first);

	FormatString_Impl(context, rest...);
}

//
// NOTE: The returned string shares the builder's buffer. Its count is the text
// length, which may be smaller than the allocation size, so the following is incorrect:
// 
// string s = FormatString(a, ...);
// MemFree(s.data, s.count, a); // this is wrong
// 
// The builder is local to FormatString. If you need to free the buffer
// explicitly, use a StringBuilder directly and call Free(&builder.buffer)
// when you're done with the string.
//
template <typename... Args>
inline string
FormatString(Allocator allocator, string format, Args... args)
{
	StringBuilder builder = {};
	Init(&builder, allocator);

	FormatContext context = {};
	context.format = format;
	context.builder = &builder;

	FormatString_Impl(&context, args...);

	string result = ToString(*context.builder);
	return result;
}

//template <typename... Args>
//inline void
//builder_print(StringBuilder *builder,
//			  string format,
//			  Args... args)
//{
//	FormatContext context = {};
//	context.format = format;
//	context.builder = builder;
//
//	FormatString_Impl(&context, args...);
//}
