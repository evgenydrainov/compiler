#pragma once

#include "base_types.h"
#include "base_assert.h"

template <typename T>
struct DynamicArray;

template <typename T, usize N>
struct SmallArray;

struct string;

template <typename T>
struct slice
{
	T *data;
	usize count;

	NO_STEP_INTO slice() = default;

	NO_STEP_INTO slice(DynamicArray<T> array);

	template <usize N>
	NO_STEP_INTO slice(SmallArray<T, N> &array);

	// this is implemented only for T=char
	NO_STEP_INTO slice(string str) = delete;

	NO_STEP_INTO slice(T *data, usize count) : data(data), count(count) {}

	template <usize N>
	NO_STEP_INTO slice(T (&array)[N]) : data(array), count(N) {}

	NO_STEP_INTO T &operator[](usize index)
	{
		Assert(index >= 0 && index < count);
		return data[index];
	}

	NO_STEP_INTO const T &operator[](usize index) const
	{
		Assert(index >= 0 && index < count);
		return data[index];
	}

	NO_STEP_INTO T *begin() { return &data[0]; }
	NO_STEP_INTO T *end()   { return &data[count]; }
};
