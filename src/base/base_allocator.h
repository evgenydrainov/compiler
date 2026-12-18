#pragma once

#include "base_types.h"
#include "base_assert.h"
#include <stdlib.h> // for malloc, free

enum AllocatorMode : u32
{
	AllocatorMode_Allocate,
	AllocatorMode_Resize,
	AllocatorMode_Free,
};

typedef void * (*AllocatorProc)(AllocatorMode mode, usize size, usize alignment,
								void *oldMemory, usize oldSize, void *userdata);

struct Allocator
{
	AllocatorProc proc;
	void *userdata;
};

inline Allocator GetHeapAllocator();

inline void *
MemAlloc(usize size, usize alignment, Allocator allocator)
{
	if (!allocator.proc)
	{
		allocator = GetHeapAllocator(); // default allocator
	}
	void *result = allocator.proc(AllocatorMode_Allocate, size, alignment, nullptr, 0, allocator.userdata);
	return result;
}

inline void *
MemResize(void *oldMemory, usize oldSize, usize newSize, Allocator allocator)
{
	if (!allocator.proc)
	{
		allocator = GetHeapAllocator(); // default allocator
	}
	void *result = allocator.proc(AllocatorMode_Resize, newSize, 0, oldMemory, oldSize, allocator.userdata);
	return result;
}

inline void
MemFree(void *oldMemory, usize oldSize, Allocator allocator)
{
	if (!allocator.proc)
	{
		allocator = GetHeapAllocator(); // default allocator
	}
	allocator.proc(AllocatorMode_Free, 0, 0, oldMemory, oldSize, allocator.userdata);
}

inline void *
HeapAllocatorProc(AllocatorMode mode, usize size, usize alignment,
				  void *oldMemory, usize oldSize, void *userdata)
{
	void *result = nullptr;

	switch (mode)
	{
		case AllocatorMode_Allocate:
		{
			result = malloc(size);
		} break;

		case AllocatorMode_Resize:
		{
			result = realloc(oldMemory, size);
		} break;

		case AllocatorMode_Free:
		{
			free(oldMemory);
		} break;
	}

	return result;
}

NO_STEP_INTO inline Allocator
GetHeapAllocator()
{
	Allocator result = {HeapAllocatorProc, nullptr};
	return result;
}
