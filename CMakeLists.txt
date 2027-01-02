cmake_minimum_required(VERSION 3.10)

file(READ "${CMAKE_SOURCE_DIR}/src/version.h" _VER_H)
string(REGEX MATCH "#define VER_MAJOR ([0-9]+)" _ "${_VER_H}")
set(VER_MAJOR ${CMAKE_MATCH_1})
string(REGEX MATCH "#define VER_MINOR ([0-9]+)" _ "${_VER_H}")
set(VER_MINOR ${CMAKE_MATCH_1})
string(REGEX MATCH "#define VER_PATCH ([0-9]+)" _ "${_VER_H}")
set(VER_PATCH ${CMAKE_MATCH_1})
string(REGEX MATCH "#define VER_BUILD ([0-9]+)" _ "${_VER_H}")
set(BUILD_NUMBER ${CMAKE_MATCH_1})

project(LocalGen VERSION ${VER_MAJOR}.${VER_MINOR}.${VER_PATCH} LANGUAGES CXX)

# constants
set(TARGET_NAME LGen)
set(VERSIONINFO_OUTPUT_RC "${PROJECT_BINARY_DIR}/LocalGen.rc")

string(TIMESTAMP CURRENT_YEAR "%Y")
configure_file(LocalGen.rc.in ${VERSIONINFO_OUTPUT_RC})

# add resource file to project
set_source_files_properties(${VERSIONINFO_OUTPUT_RC} PROPERTIES LANGUAGE RC)

# EGE (Easy Graphics Engine) is vendored as a git submodule pinned to the
# 25.11 SDK, which ships prebuilt static libraries per architecture. Refresh
# it with:
#   git submodule update --init --recursive
# The SDK keeps one archive per target ABI, so the directory is chosen from the
# toolchain CMake was configured with; both the headers and that path are
# checked here, so a missing or uninitialised submodule fails at configure time
# with a hint instead of at link time with "cannot find -lgraphics".
set(EGE_ROOT "${CMAKE_SOURCE_DIR}/ege")

if(NOT DEFINED EGE_LIB_DIR)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(EGE_LIB_DIR "${EGE_ROOT}/lib/mingw64")
    else()
        set(EGE_LIB_DIR "${EGE_ROOT}/lib/devcpp/32")
    endif()
endif()

if(NOT EXISTS "${EGE_ROOT}/include/ege.h")
    message(FATAL_ERROR
        "EGE headers not found under ${EGE_ROOT}/include.\n"
        "The ege/ directory is a git submodule. Initialise it with:\n"
        "    git submodule update --init --recursive")
endif()

if(NOT EXISTS "${EGE_LIB_DIR}/libgraphics.a")
    message(FATAL_ERROR
        "EGE static library not found at ${EGE_LIB_DIR}/libgraphics.a.\n"
        "The 25.11 SDK ships one prebuilt archive per target ABI: MinGW-w64\n"
        "x86_64 (UCRT) under lib/mingw64/, i686 under lib/devcpp/32/. Check that the\n"
        "submodule is initialised, or point EGE_LIB_DIR at the right one:\n"
        "    git submodule update --init --recursive\n"
        "    cmake ... -DEGE_LIB_DIR=<path to the directory holding libgraphics.a>")
endif()

message(STATUS "EGE library: ${EGE_LIB_DIR} (${CMAKE_SIZEOF_VOID_P}-byte pointers)")

# A 64-bit windres invoked for a 32-bit build still emits an x86-64 COFF object,
# which the linker then rejects with "i386:x86-64 architecture of input file
# ... is incompatible with i386 output". A native i686 windres already defaults
# to this target, so spelling it out is only meaningful for -m32 builds driven
# from a 64-bit host toolchain.
if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND CMAKE_RC_COMPILER MATCHES "windres")
    set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} --target=pe-i386")
endif()

# set include & link directories
include_directories(${EGE_ROOT}/include)
link_directories(${EGE_LIB_DIR})

# add executable target; follow EGE 25.11's documented GCC link list
# (graphics must precede gdiplus/gdi32 and the Win32 support libraries)
add_executable(${TARGET_NAME}
    src/LGmain.cpp
    src/core/config.cpp
    src/core/web_wire.cpp
    ${VERSIONINFO_OUTPUT_RC})
target_link_libraries(${TARGET_NAME} -static -static-libgcc -mwindows
    graphics gdiplus gdi32 imm32 msimg32 ole32 oleaut32 winmm uuid ws2_32)

# set cxx standard
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_20)
set_target_properties(${TARGET_NAME} PROPERTIES CXX_EXTENSIONS OFF)

# Keep runtime data next to the executable for local runs and CI artifacts.
foreach(BUNDLED_DIR font maps sound)
    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/${BUNDLED_DIR}"
            "$<TARGET_FILE_DIR:${TARGET_NAME}>/${BUNDLED_DIR}"
        COMMENT "Bundling ${BUNDLED_DIR}/"
        VERBATIM)
endforeach()
