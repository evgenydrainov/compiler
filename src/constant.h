#pragma once

#include "base/base.h"

// TODO: why not just use TypeKind?
enum ConstantKind : u32
{
	ConstantKind_Int64,
	ConstantKind_Float32,
	ConstantKind_Float64,
	ConstantKind_Bool,
};

struct ConstantValue
{
	ConstantKind kind;
	union
	{
		i64 int64Value;
		f32 float32Value;
		f64 float64Value;
		bool boolValue;
	};
};
