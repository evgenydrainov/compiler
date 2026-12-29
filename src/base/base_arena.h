#pragma once

#include "base_types.h"
#include "base_slice.h"
#include "base_assert.h"
#include "base_math.h"
#include "base_allocator.h"
#include "base_source_code_location.h"
#include <string.h> // for memset
#include <stdlib.h> // for malloc

#ifndef CLEAR_TEMP_MEMORY_WHEN_RESETTING
#  ifdef NDEBUG
#    define CLEAR_TEMP_MEMORY_WHEN_RESETTING 0
#  else
#    define CLEAR_TEMP_MEMORY_WHEN_RESETTING 1
#  endif
#endif

struct Arena
{
	u8 *data;
	usize pos;
	usize capacity;
	usize maxPos;
	u32 numTimesReallocated;
};

extern Arena g_tempArena;

inline void *
PushSize(Arena *arena, usize size, usize alignment = DEFAULT_ALIGNMENT, SourceCodeLocation loc = GetCallerLocation())
{
	Assert(size <= arena->capacity);

	usize alignedPos = AlignForward(arena->pos, alignment);

	if (alignedPos + size > arena->capacity)
	{
		arena->data = (u8 *)malloc(arena->capacity);
		arena->pos = 0;
		arena->numTimesReallocated++;
		alignedPos = 0;
	}

	void *result = arena->data + alignedPos;
	arena->pos = alignedPos + size;

	arena->maxPos = max(arena->maxPos, arena->pos);

	memset(result, 0, size);

	return result;
}

template <typename T>
inline T *
PushStruct(Arena *arena, SourceCodeLocation loc = GetCallerLocation())
{
	T *result = (T *)PushSize(arena, sizeof(T), DEFAULT_ALIGNMENT, loc);
	return result;
}

inline Arena
PushArena(Arena *arena, usize capacity, SourceCodeLocation loc = GetCallerLocation())
{
	Arena result = {};
	result.data = (u8 *)PushSize(arena, capacity, DEFAULT_ALIGNMENT, loc);
	result.capacity = capacity;

	return result;
}

template <typename T>
inline slice<T>
PushSlice(Arena *arena, usize count, SourceCodeLocation loc = GetCallerLocation())
{
	slice<T> result = {};
	result.data = (T *)PushSize(arena, count*sizeof(T), DEFAULT_ALIGNMENT, loc);
	result.count = count;

	return result;
}

inline bool
IsLastAllocation(Arena *arena, void *ptr, usize size)
{
	bool result = (arena->data + arena->pos == (u8 *)ptr + size);
	return result;
}

inline void *
ResizeAllocation(Arena *arena, void *ptr, usize oldSize, usize newSize)
{
	if (!ptr)
	{
		return PushSize(arena, newSize);
	}

	if (newSize >= oldSize)
	{
		// grow

		if (IsLastAllocation(arena, ptr, oldSize))
		{
			// fast path

			usize growSize = newSize - oldSize;

			// assert that reallocation will not happen in push_size()
			Assert(arena->pos + growSize <= arena->capacity);
			PushSize(arena, growSize, 1);

			return ptr;
		}
		else
		{
			// slow path - we have to make a new allocation and copy the data

			void *newPtr = PushSize(arena, newSize);
			memcpy(newPtr, ptr, oldSize);
			return newPtr;
		}
	}
	else
	{
		// shrink

		if (IsLastAllocation(arena, ptr, oldSize))
		{
			usize shrinkSize = oldSize - newSize;

			arena->pos -= shrinkSize;

			return ptr;
		}
		else
		{
			// can't shrink - do nothing
			return ptr;
		}
	}
}

inline void *
ArenaAllocatorProc(AllocatorMode mode, usize size, usize alignment,
				   void *oldMemory, usize oldSize, void *userdata)
{
	void *result = nullptr;

	Arena *arena = (Arena *)userdata;

	switch (mode)
	{
		case AllocatorMode_Allocate:
		{
			result = PushSize(arena, size, alignment);
		} break;

		case AllocatorMode_Resize:
		{
			result = ResizeAllocation(arena, oldMemory, oldSize, size);
		} break;

		case AllocatorMode_Free:
		{
			ResizeAllocation(arena, oldMemory, oldSize, 0);
		} break;
	}

	return result;
}

NO_STEP_INTO inline Allocator
GetArenaAllocator(Arena *arena)
{
	Allocator result = {ArenaAllocatorProc, arena};
	return result;
}

NO_STEP_INTO inline Allocator
GetTempAllocator()
{
	Allocator result = {ArenaAllocatorProc, &g_tempArena};
	return result;
}

inline void
ResetTemporaryStorage()
{
#if CLEAR_TEMP_MEMORY_WHEN_RESETTING
	memset(g_tempArena.data, 0xff, g_tempArena.capacity);
#endif
	g_tempArena.pos = 0;
}
