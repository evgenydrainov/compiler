#pragma once

#include "base_types.h"

struct SourceCodeLocation
{
	char *file;
	char *func;
	int line;
};

inline SourceCodeLocation
GetCallerLocation(char *file = (char *)__builtin_FILE(),
				  char *func = (char *)__builtin_FUNCTION(),
				  int line = __builtin_LINE())
{
	SourceCodeLocation result = {};

	result.file = file;
	result.func = func;
	result.line = line;

	return result;
}
