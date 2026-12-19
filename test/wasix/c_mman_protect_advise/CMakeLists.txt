cmake_minimum_required (VERSION 3.5.0)
project (c_mman_protect_advise)

add_executable(main main.c)
target_compile_definitions(main PRIVATE _WASI_EMULATED_MMAN)
target_link_libraries(main wasi-emulated-mman)
