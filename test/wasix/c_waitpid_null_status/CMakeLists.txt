cmake_minimum_required (VERSION 3.5.0)
project (c_waitpid_null_status)

add_executable(main main.c)
target_compile_definitions(main PRIVATE _WASI_EMULATED_PROCESS_CLOCKS)
