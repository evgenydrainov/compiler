#include "compiler.h"

#include "lexer.h"
#include "parser.h"
#include "codegen.h"
#include "semantic_pass.h"
#include "print_code.h"
#include "profiler.h"

#pragma warning(push, 0)
#define MICROSOFT_CRAZINESS_IMPLEMENTATION
#include "microsoft_craziness.h"
#pragma warning(pop)

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <io.h>
#include <process.h>

internal string
FindNasm(CompileOptions *options)
{
	PROFILE_FUNCTION();

	string nasmPath = string_format(GetTempAllocator(), "%svendor\\nasm\\nasm.exe", options->compilerInstallDir);

	char *cstr = to_cstring(nasmPath, GetTempAllocator());

	if (_access(cstr, 0) == 0)
	{
		return nasmPath;
	}

	fprintf(stderr, "could not find nasm.exe\n");
	exit(1);
}

internal string
FindLLDLink(CompileOptions *options)
{
	PROFILE_FUNCTION();

	string lldPath = string_format(GetTempAllocator(), "%svendor\\LLVM\\lld-link.exe", options->compilerInstallDir);

	char *cstr = to_cstring(lldPath, GetTempAllocator());

	if (_access(cstr, 0) == 0)
	{
		return lldPath;
	}

	fprintf(stderr, "could not find lld-link.exe\n");
	exit(1);
}

internal Find_Result
FindMSVCLinker()
{
	PROFILE_FUNCTION();

	Find_Result res = find_visual_studio_and_windows_sdk();

	if (res.windows_sdk_version != 0)
	{
		return res;
	}

	fprintf(stderr, "could not find link.exe\n");
	exit(1);
}

internal int
CompilerRunProcess(CompileOptions *options, slice<string> commandLine)
{
	if (options->verboseMode)
	{
		file_print(stdout, "[VERBOSE] running command: ");
		for (string it : commandLine)
		{
			file_print(stdout, "%s ", it);
		}
		file_print(stdout, "\n");
	}

	return run_process(commandLine);
}

internal void
PrintSize(usize value)
{
	f64 valueF64 = (f64)value;
	if (valueF64 >= 1024)
	{
		valueF64 /= 1024;
		if (valueF64 >= 1024)
		{
			valueF64 /= 1024;
			printf("%.2f MB", valueF64);
		}
		else
		{
			printf("%.2f KB", valueF64);
		}
	}
	else
	{
		printf("%.2f B", valueF64);
	}
}

internal void
PrintArenaUsage(Arena *arena)
{
	f32 percentage = 100.0f*(arena->maxPos/(float)arena->capacity);
	printf("%.2f%% (", percentage);
	PrintSize(arena->maxPos);
	printf(" / ");
	PrintSize(arena->capacity);
	printf(") (num times reallocated: %u)\n", arena->numTimesReallocated);
}

CompileResult
Compile(CompileOptions *options)
{
	PROFILE_FUNCTION();

	options->compilerInstallDir = get_executable_dir(GetHeapAllocator());

	LexerContext lexerContext = {};
	lexerContext.compilerInstallDir = options->compilerInstallDir;
	lexerContext.modulesDir = string_concat(options->compilerInstallDir, "modules/", GetHeapAllocator());

	Lexer lexer = {};
	lexer.context = &lexerContext;

	{
		string builtinFilePath = string_concat(options->compilerInstallDir, "modules/builtin/builtin.lang", GetHeapAllocator());

		string builtinFileSrc = read_entire_file(builtinFilePath, GetHeapAllocator());
		if (!builtinFileSrc)
		{
			file_print(stderr, "cannot open file '%s' for reading\n", builtinFilePath);
			return CompileResult_CannotReadFile;
		}

		lexer.line = 1;
		lexer.current = builtinFileSrc.data;
		lexer.fileName = builtinFilePath;
		lexer.lineStart = lexer.current;
	}

	{
		string sourceCode = read_entire_file(options->inputFilePath, GetHeapAllocator());
		if (!sourceCode)
		{
			file_print(stderr, "cannot open file '%s' for reading\n", options->inputFilePath);
			return CompileResult_CannotReadFile;
		}

		LexerFrame frame = {};
		frame.current = sourceCode.data;
		frame.line = 1;
		frame.fileName = options->inputFilePath;
		frame.lineStart = frame.current;

		Append(&lexer.includeStack, frame);
	}

	Arena arena = {};
	arena.capacity = Megabytes(4);
	arena.data = (u8 *)malloc(arena.capacity);

	Parser parser = {};
	parser.current = GetToken(&lexer);

	Node *program = ParseProgram(&parser, &lexer, &arena);

	ResetTemporaryStorage();

	if (!program
		|| parser.hadError)
	{
		return CompileResult_ParseError;
	}

	SemanticContext semanticContext = {};
	semanticContext.arena = &arena;
	semanticContext.options = options;
	SemanticPass(program, &semanticContext, &arena);

	ResetTemporaryStorage();

	if (options->printCode)
	{
		PrintContext context = {};
		PrintProgram(&context, program);

		ResetTemporaryStorage();
	}

	if (semanticContext.hadError)
	{
		return CompileResult_SemanticError;
	}

	CodegenContext codegenContext = {};
	codegenContext.cstringLiterals = semanticContext.cstringLiterals;
	codegenContext.stringLiterals = semanticContext.stringLiterals;

	string asmFilePath = string_concat(options->outputFilePathNoExt, ".asm", GetHeapAllocator());
	string objFilePath = string_concat(options->outputFilePathNoExt, ".obj", GetHeapAllocator());

	{
		char *asmFilePathCStr = to_cstring(asmFilePath, GetTempAllocator());

		FILE *out;
		fopen_s(&out, asmFilePathCStr, "wb");

		if (!out)
		{
			fprintf(stderr, "cannot open file '%s' for writing\n", asmFilePathCStr);
			return CompileResult_CannotWriteFile;
		}

		codegenContext.out = out;
		Generate_x86_64(program, &codegenContext);

		ResetTemporaryStorage();

		fclose(out);
	}

	{
		string nasmPath = FindNasm(options);

		PROFILE_SCOPE("nasm.exe");

		dynamic_array<string> commandLine = {};
		commandLine.allocator = GetTempAllocator();

		Append(&commandLine, nasmPath);

		if (options->generateDebugInfo)
		{
			Append(&commandLine, "-g");
		}

		Append(&commandLine, "-f");
		Append(&commandLine, "win64");
		Append(&commandLine, "-o");
		Append(&commandLine, objFilePath);
		Append(&commandLine, asmFilePath);

		if (CompilerRunProcess(options, commandLine) != 0)
		{
			return CompileResult_AssemblerError;
		}
	}

	if (options->useVendorLld)
	{
		string lldExePath = FindLLDLink(options);

		PROFILE_SCOPE("lld-link.exe");

		dynamic_array<string> commandLine = {};
		commandLine.allocator = GetTempAllocator();

		Append(&commandLine, lldExePath);

		if (options->generateDebugInfo)
		{
			Append(&commandLine, "/DEBUG");
		}

		Append(&commandLine, "/OPT:REF");
		Append(&commandLine, "/OPT:ICF");

		switch (options->subsystem)
		{
			case Subsystem_Console: {Append(&commandLine, "/SUBSYSTEM:CONSOLE");} break;
			case Subsystem_Windows: {Append(&commandLine, "/SUBSYSTEM:WINDOWS");} break;
		}

		Append(&commandLine, objFilePath);

		for (string lib : options->libraries)
		{
			Append(&commandLine, lib);
		}

		if (CompilerRunProcess(options, commandLine) != 0)
		{
			return CompileResult_LinkerError;
		}
	}
	else
	{
		Find_Result res = FindMSVCLinker();

		PROFILE_SCOPE("link.exe");

		string linkExePath    = string_format(GetTempAllocator(), "\"%s\\link.exe\"", res.vs_exe_path_a);
		string vsLibpathArg   = string_format(GetTempAllocator(), "/LIBPATH:\"%s\"",  res.vs_library_path_a);
		string ucrtLibpathArg = string_format(GetTempAllocator(), "/LIBPATH:\"%s\"",  res.windows_sdk_ucrt_library_path_a);
		string umLibpathArg   = string_format(GetTempAllocator(), "/LIBPATH:\"%s\"",  res.windows_sdk_um_library_path_a);

		dynamic_array<string> commandLine = {};
		commandLine.allocator = GetTempAllocator();

		Append(&commandLine, linkExePath);
		Append(&commandLine, "/NOLOGO");

		if (options->generateDebugInfo)
		{
			Append(&commandLine, "/DEBUG");
		}

		Append(&commandLine, "/INCREMENTAL:NO");
		Append(&commandLine, "/OPT:REF");
		Append(&commandLine, "/OPT:ICF");
		
		switch (options->subsystem)
		{
			case Subsystem_Console: {Append(&commandLine, "/SUBSYSTEM:CONSOLE");} break;
			case Subsystem_Windows: {Append(&commandLine, "/SUBSYSTEM:WINDOWS");} break;
		}

		Append(&commandLine, objFilePath);

		for (string lib : options->libraries)
		{
			Append(&commandLine, lib);
		}

		for (string lib : options->systemLibraries)
		{
			Append(&commandLine, lib);
		}

		if (options->vcruntimeType == VCRuntimeType_Static)
		{
			Append(&commandLine, "libcmt.lib");
		}
		else if (options->vcruntimeType == VCRuntimeType_Dynamic)
		{
			Append(&commandLine, "msvcrt.lib");
			Append(&commandLine, "legacy_stdio_definitions.lib");
		}

		Append(&commandLine, vsLibpathArg);
		Append(&commandLine, ucrtLibpathArg);
		Append(&commandLine, umLibpathArg);

		if (CompilerRunProcess(options, commandLine) != 0)
		{
			return CompileResult_LinkerError;
		}
	}

	if (options->verboseMode)
	{
		printf("[VERBOSE] arena usage: ");
		PrintArenaUsage(&arena);
		printf("[VERBOSE] temp arena usage: ");
		PrintArenaUsage(&g_tempArena);
	}

	ResetTemporaryStorage();

	return CompileResult_Success;
}
