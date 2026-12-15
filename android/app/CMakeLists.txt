cmake_minimum_required(VERSION 3.22)
project(ReSettlered4 C CXX ASM)

get_filename_component(REPO "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
string(APPEND CMAKE_C_FLAGS_DEBUG " -O2")
string(APPEND CMAKE_CXX_FLAGS_DEBUG " -O2")
set(SDL_SHARED ON)
set(SDL_STATIC OFF)
set(SDL_TEST_LIBRARY OFF)
add_subdirectory("${SDL_SOURCE}" sdl)

file(GLOB RT CONFIGURE_DEPENDS "${REPO}/runtime/*.c" "${REPO}/runtime/win32/*.c")
list(REMOVE_ITEM RT "${REPO}/runtime/host_win32.c" "${REPO}/runtime/module_static.c")
file(GLOB RC CONFIGURE_DEPENDS "${REPO}/recomp/*.c" "${REPO}/common/*.c")
list(REMOVE_ITEM RC "${REPO}/recomp/main.c")
file(GLOB CS CONFIGURE_DEPENDS "${REPO}/third_party/capstone/*.c" "${REPO}/third_party/capstone/arch/X86/*.c")
file(GLOB DECODERS CONFIGURE_DEPENDS "${REPO}/third_party/tinf/*.c" "${REPO}/third_party/lzma/LzmaDec.c")

add_library(recompiler STATIC ${RC} ${CS})
target_compile_definitions(recompiler PUBLIC CAPSTONE_HAS_X86 CAPSTONE_USE_SYS_DYN_MEM)
target_include_directories(recompiler PUBLIC "${REPO}/common" "${REPO}/third_party/capstone/include"
    PRIVATE "${REPO}/third_party/capstone")
# Only lib*.so files get an executable path in nativeLibraryDir.
add_executable(translate "${REPO}/recomp/main.c")
set_target_properties(translate PROPERTIES OUTPUT_NAME librecomp.so
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
target_link_libraries(translate PRIVATE recompiler m)

set(TCC "${REPO}/runtime/libtcc/libtcc.c")
add_library(main SHARED switch.S android.c touch.c ${RT} ${DECODERS} ${TCC} "${S4R_BUILD}/icon.c" "${S4R_BUILD}/fonts.c")
add_dependencies(main translate)
target_include_directories(main PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${REPO}/runtime" "${S4R_BUILD}"
    "${REPO}/third_party/stb" "${REPO}/third_party/tinycc")
foreach(target main recompiler)
    target_compile_options(${target} PRIVATE -O2 -std=gnu11 -fno-strict-aliasing -fwrapv
        -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endforeach()
set_source_files_properties(${CS} ${TCC} ${DECODERS} PROPERTIES COMPILE_OPTIONS -w)
target_link_libraries(main PRIVATE recompiler SDL3::SDL3-shared m log android dl)
