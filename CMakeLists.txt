cmake_minimum_required(VERSION 3.10)

project(LocalGen VERSION 4.3.3 LANGUAGES CXX)

# constants
set(TARGET_NAME LGen)
set(VERSIONINFO_OUTPUT_RC "${PROJECT_BINARY_DIR}/LocalGen.rc")

configure_file(LocalGen.rc.in ${VERSIONINFO_OUTPUT_RC})

# add resource file to project
set_source_files_properties(${VERSIONINFO_OUTPUT_RC} PROPERTIES LANGUAGE RC)

# EGE (Easy Graphics Engine) is vendored as a git submodule pinned to the
# 24.04 SDK, which ships prebuilt static libraries per architecture. Refresh
# it with:
#   git submodule update --init --recursive
# The 24.04 SDK keeps the MinGW-w64 x86_64 archive under an architecture
# specific directory, so both the headers and that path are checked here: a
# missing or uninitialised submodule then fails at configure time with a hint,
# instead of at link time with "cannot find -lgraphics".
set(EGE_ROOT "${CMAKE_SOURCE_DIR}/ege")
set(EGE_LIB_DIR "${EGE_ROOT}/lib/mingw64/mingw-w64-gcc-8.1.0-x86_64")

if(NOT EXISTS "${EGE_ROOT}/include/ege.h")
    message(FATAL_ERROR
        "EGE headers not found under ${EGE_ROOT}/include.\n"
        "The ege/ directory is a git submodule. Initialise it with:\n"
        "    git submodule update --init --recursive")
endif()

if(NOT EXISTS "${EGE_LIB_DIR}/libgraphics.a")
    message(FATAL_ERROR
        "EGE static library not found at ${EGE_LIB_DIR}/libgraphics.a.\n"
        "This build expects the MinGW-w64 x86_64 archive shipped by the EGE\n"
        "24.04 SDK. Check that the submodule is initialised and pinned to the\n"
        "24.04 commit:\n"
        "    git submodule update --init --recursive")
endif()

# set include & link directories
include_directories(${EGE_ROOT}/include)
link_directories(${EGE_LIB_DIR})

# add executable target
add_executable(${TARGET_NAME} src/LGmain.cpp ${VERSIONINFO_OUTPUT_RC})
target_link_libraries(${TARGET_NAME} -static -static-libgcc -mwindows graphics gdi32 gdiplus ws2_32)

# set cxx standard
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

# build number increment
add_custom_target(UpdateBuildNumber ALL
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_SOURCE_DIR}/increment_build_number.cmake
)

add_dependencies(${TARGET_NAME} UpdateBuildNumber)