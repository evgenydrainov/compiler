#pragma once

#include "base_types.h"
#include "base_string.h"
#include "base_allocator.h"
#include "base_format.h"
#include <stdio.h> // for fopen

struct HINSTANCE__;

extern "C"
{
__declspec(dllimport) unsigned long __stdcall
GetModuleFileNameA(HINSTANCE__ *hModule, char *lpFilename, unsigned long nSize);

__declspec(dllimport) unsigned long __stdcall
GetFullPathNameA(const char *lpFileName, unsigned long nBufferLength,
				 char *lpBuffer, char **lpFilePart);
}

inline string
GetExecutableFilePath(Allocator allocator)
{
	char *buffer = (char *)MemAlloc(260, DEFAULT_ALIGNMENT, allocator);

	u32 size = GetModuleFileNameA(nullptr, buffer, 260);
	Assert(size != 0);

	string result = {buffer, size};
	return result;
}

inline string
GetAbsoluteFilePath(string relativePath, Allocator allocator)
{
	char *relativePathCStr = ToCString(relativePath, GetTempAllocator());

	u32 absolutePathSize = GetFullPathNameA(relativePathCStr, 0, nullptr, nullptr);
	if (absolutePathSize == 0)
	{
		return {};
	}

	char *absolutePath = (char *)MemAlloc(absolutePathSize, DEFAULT_ALIGNMENT, allocator);

	u32 written = GetFullPathNameA(relativePathCStr, absolutePathSize, absolutePath, nullptr);
	if (!(written != 0 && written < absolutePathSize))
	{
		return {};
	}

	string result = {};
	result.data = absolutePath;
	result.count = absolutePathSize - 1;

	return result;
}

inline string
LoadFile(char *filePath, Allocator allocator)
{
	string result = {};
	
	FILE *file;
	fopen_s(&file, filePath, "rb");
	if (file)
	{
		fseek(file, 0, SEEK_END);
		usize fileSize = ftell(file);

		char *fileData = (char *)MemAlloc(fileSize + 1, DEFAULT_ALIGNMENT, allocator);
		if (fileData)
		{
			fseek(file, 0, SEEK_SET);
			if (fread(fileData, 1, fileSize, file) == fileSize)
			{
				fileData[fileSize] = 0;
				result = {fileData, fileSize};
			}
		}
		
		fclose(file);
	}

	return result;
}

inline string
LoadFile(string filePath, Allocator allocator)
{
	char *cstr = ToCString(filePath, GetTempAllocator());
	string result = LoadFile(cstr, allocator);

	return result;
}

inline string
GetExecutableDir(Allocator allocator)
{
	string exeFilePath = GetExecutableFilePath(allocator);
	string result = StripFileName(exeFilePath);

	return result;
}

template <typename... Args>
inline void
FilePrint(FILE *file, string format, Args... args)
{
	Allocator allocator = GetTempAllocator();

	StringBuilder builder = {};
	Init(&builder, allocator);

	FormatContext context = {};
	context.format = format;
	context.builder = &builder;

	FormatString_Impl(&context, args...);

	string str = ToString(*context.builder);
	fwrite(str.data, 1, str.count, file);

	Free(&builder.buffer);
}
