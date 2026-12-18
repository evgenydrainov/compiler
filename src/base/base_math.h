#pragma once

#include "base_types.h"
#include "base_assert.h"

template <typename T>
inline T
max(T a, T b)
{
	T result = (a < b) ? b : a;
	return result;
}

template <typename T>
inline T
min(T a, T b)
{
	T result = (a < b) ? a : b;
	return result;
}

inline bool
IsPowerOfTwo(usize x)
{
	bool result = (x != 0) && ((x & (x - 1)) == 0);
	return result;
}

inline usize
AlignForward(usize ptr, usize alignment)
{
	Assert(IsPowerOfTwo(alignment));
	usize result = (ptr + (alignment-1)) & ~(alignment-1);
	return result;
}

inline usize
AlignDownward(usize ptr, usize alignment)
{
	Assert(IsPowerOfTwo(alignment));
	usize result = ptr & ~(alignment-1);
	return result;
}
