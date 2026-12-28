cmake_minimum_required(VERSION 3.20)

set(CMAKE_UNITY_BUILD ON)
set(CMAKE_UNITY_BUILD_BATCH_SIZE 64)

set(CMAKE_CXX_STANDARD 17)

project(compiler)

add_executable(
    compiler
    src/base/base.h
    src/base/base_allocator.h
    src/base/base_arena.h
    src/base/base_assert.h
    src/base/base_bump_array.h
    src/base/base_defer.h
    src/base/base_dynamic_array.h
    src/base/base_file.h
    src/base/base_format.h
    src/base/base_list.h
    src/base/base_math.h
    src/base/base_process.h
    src/base/base_slice.h
    src/base/base_small_array.h
    src/base/base_string.h
    src/base/base_string_builder.h
    src/base/base_time.h
    src/base/base_types.h
    src/ast.h
    src/codegen.cpp
    src/codegen.h
    src/compiler.cpp
    src/compiler.h
    src/compiler.natvis
    src/constant_evaluation.h
    src/constant.h
    src/constants_table.h
    src/function_table.h
    src/instantiate_macro.cpp
    src/instantiate_macro.h
    src/lexer.cpp
    src/lexer.h
    src/macro_table.h
    src/main.cpp
    src/microsoft_craziness.h
    src/parser.cpp
    src/parser.h
    src/print_code.cpp
    src/print_code.h
    src/profiler.cpp
    src/profiler.h
    src/scope.h
    src/semantic_pass.cpp
    src/semantic_pass.h
    src/stack_frame.h
    src/subprocess.h
    src/symbol_table.h
    src/type.h
    src/type_table.h
)

add_executable(
    run_tests
    src/run_tests.cpp
)

add_dependencies(run_tests compiler)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    PROPERTY VS_STARTUP_PROJECT run_tests
)

set_target_properties(compiler PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
    VS_DEBUGGER_COMMAND_ARGUMENTS "00_temp.lang"
)

set_property(TARGET run_tests PROPERTY
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

set_target_properties(compiler PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_DEBUG          "${CMAKE_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL     "${CMAKE_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE        "${CMAKE_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_SOURCE_DIR}"
)

set(FLAGS
    /fp:fast /Oi /W4 /WX
    /wd4201 /wd4100 /wd4189 /wd4127 /wd4505 /wd4200 /wd4702
    /we4062 /we5262
    /Zc:strictStrings-
)
target_compile_options(compiler PRIVATE ${FLAGS})
target_compile_options(run_tests PRIVATE ${FLAGS})

set(LINK_FLAGS
    /INCREMENTAL:NO
)
target_link_options(compiler PRIVATE ${LINK_FLAGS})
target_link_options(run_tests PRIVATE ${LINK_FLAGS})

target_compile_definitions(compiler PRIVATE
    # ENABLE_ASSERTIONS=0
    # ENABLE_PROFILER=0
    # CLEAR_TEMP_MEMORY_WHEN_RESETTING=0
    TYPE_USE_DECLSPEC_PROPERTY=1
)

set_property(TARGET compiler PROPERTY
    MSVC_RUNTIME_LIBRARY
    "$<$<CONFIG:Debug>:MultiThreadedDebugDLL>$<$<NOT:$<CONFIG:Debug>>:MultiThreaded>"
)

set(CMAKE_INSTALL_PREFIX ${CMAKE_CURRENT_SOURCE_DIR}/distrib)

install(TARGETS compiler
    RUNTIME DESTINATION .
)
install(DIRECTORY examples/
    DESTINATION examples
    PATTERN "*.asm" EXCLUDE
    PATTERN "*.obj" EXCLUDE
    PATTERN "*.exe" EXCLUDE
    PATTERN "*.pdb" EXCLUDE
)
install(DIRECTORY modules/ DESTINATION modules)
install(DIRECTORY vendor/ DESTINATION vendor)
