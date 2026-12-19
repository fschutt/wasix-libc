cmake_minimum_required (VERSION 3.5.0)
project (c_signals_132)

add_executable(main main.c)
target_compile_definitions(main PRIVATE _WASI_EMULATED_PROCESS_CLOCKS)
