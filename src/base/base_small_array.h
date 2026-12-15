#pragma once

#include "base_types.h"
#include "base_arena.h"
#include "base_slice.h"
#include <string.h> // for memcpy

template <typename T, usize N>
struct small_array
{
	static constexpr usize capacity = N;

	T data[capacity];
	usize count;

	T &operator[](usize index)
	{
		Assert(index >= 0 && index < count);
		return data[index];
	}

	const T &operator[](usize index) const
	{
		Assert(index >= 0 && index < count);
		return data[index];
	}

	T *begin() { return &data[0]; }
	T *end()   { return &data[count]; }
};

template <typename T, usize N>
inline T *
array_add(small_array<T, N> *array, const IDENTITY(T) &value)
{
	Assert(array->count < array->capacity);

	T *result = &array->data[array->count];
	*result = value;
	array->count++;

	return result;
}

template <typename T, usize N>
inline slice<T>
copy_into_slice(small_array<T, N> array, Arena *arena)
{
	slice<T> result = {};
	result.data = (T *)push_size(arena, array.count*sizeof(T));
	result.count = array.count;

	memcpy(result.data, array.data, array.count*sizeof(T));

	return result;
}

template <typename T, usize N>
inline T
array_pop(small_array<T, N> *array)
{
	Assert(array->count > 0);

	T result = array->data[array->count - 1];
	array->count--;

	return result;
}

template <typename T>
template <usize N>
slice<T>::slice(const small_array<T, N> &array)
	: data((T *)array.data), count(array.count)
{}
