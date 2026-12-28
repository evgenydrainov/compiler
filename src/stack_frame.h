#pragma once

#include "base/base.h"
#include "type.h"

struct StackFrame
{
	int stackSize;
	int maxStackSize;
};

inline int
AllocateStackSpace(StackFrame *frame, Type type)
{
	int size = SizeOfType(type);
	
	// TODO: this needs to be aligned to 8 because of function arguments
	// unpacking (from registers to the stack) on the callee side
	size = (int)AlignForward(size, 8);

	frame->stackSize += size;
	frame->maxStackSize = max(frame->maxStackSize, frame->stackSize);

	int stackOffset = frame->stackSize;
	return stackOffset;
}
