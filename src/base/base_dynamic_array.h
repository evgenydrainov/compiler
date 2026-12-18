#pragma once

#include "base_types.h"
#include "base_slice.h"
#include "base_allocator.h"

template <typename T>
struct DynamicArray
{
	T *data;
	usize count;
	usize capacity;
	Allocator allocator;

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

template <typename T>
inline void
Reserve(DynamicArray<T> *array, usize wantCapacity)
{
	if (wantCapacity <= array->capacity)
	{
		return;
	}

	usize newCapacity = array->capacity;
	if (newCapacity == 0)
	{
		newCapacity = 8;
	}

	// TODO: change grow strategy for arena allocator maybe
	while (newCapacity < wantCapacity)
	{
		newCapacity *= 2;
	}

	array->data = (T *)MemResize(array->data, array->capacity*sizeof(T),
								 newCapacity*sizeof(T), array->allocator);
	array->capacity = newCapacity;
}

template <typename T>
inline void
Free(DynamicArray<T> *array)
{
	MemFree(array->data, array->capacity*sizeof(T), array->allocator);
	array->data = nullptr;
	array->count = 0;
	array->capacity = 0;
}

template <typename T>
inline T *
Append(DynamicArray<T> *array, const IDENTITY(T) &value)
{
	Reserve(array, array->count + 1);

	T *result = &array->data[array->count];
	*result = value;
	array->count++;

	return result;
}

template <typename T>
inline void
AppendMany(DynamicArray<T> *array, slice<IDENTITY(T)> values)
{
	Reserve(array, array->count + values.count);
	for (const T &value : values)
	{
		array->data[array->count++] = value;
	}
}

template <typename T>
slice<T>::slice(DynamicArray<T> array)
	: data(array.data), count(array.count)
{
}
