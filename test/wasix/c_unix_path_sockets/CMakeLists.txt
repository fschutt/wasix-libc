cmake_minimum_required (VERSION 3.5.0)
project (c_unix_path_sockets)

add_executable(main main.c)
target_compile_definitions(main PRIVATE _WASI_EMULATED_PROCESS_CLOCKS)
