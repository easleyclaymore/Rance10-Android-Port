cmake_minimum_required(VERSION 3.14)
project(xsystem4 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(XS_ROOT "/home/alin/workspace/兰斯10/Rance10_Port/xsystem4-sdl3")
set(DEPS_PREFIX "/home/alin/android-deps/prefix")
set(CMAKE_PREFIX_PATH "${DEPS_PREFIX}" CACHE PATH "" FORCE)
set(FREETYPE_INCLUDE_DIRS "${DEPS_PREFIX}/include/freetype2" CACHE PATH "" FORCE)
set(FREETYPE_INCLUDE_DIR_freetype2 "${DEPS_PREFIX}/include/freetype2" CACHE PATH "" FORCE)
set(FREETYPE_LIBRARY "${DEPS_PREFIX}/lib/libfreetype.a" CACHE FILEPATH "" FORCE)
set(PNG_LIBRARY "${DEPS_PREFIX}/lib/libpng.a" CACHE FILEPATH "" FORCE)
set(PNG_PNG_INCLUDE_DIR "${DEPS_PREFIX}/include" CACHE PATH "" FORCE)
set(PNG_INCLUDE_DIR "${DEPS_PREFIX}/include" CACHE PATH "" FORCE)
set(libjpeg-turbo_DIR "${DEPS_PREFIX}/lib/cmake/libjpeg-turbo" CACHE PATH "" FORCE)
set(WebP_DIR "${DEPS_PREFIX}/share/WebP/cmake" CACHE PATH "" FORCE)

if(NOT TARGET SDL3::SDL3)
    find_package(SDL3 CONFIG REQUIRED)
endif()
find_package(Freetype REQUIRED)
find_package(PNG REQUIRED)
find_package(libjpeg-turbo REQUIRED)
find_package(ZLIB REQUIRED)

file(GLOB_RECURSE XS_SOURCES CONFIGURE_DEPENDS
    "${XS_ROOT}/src/*.c"
    "${XS_ROOT}/src/*/*.c"
)
list(FILTER XS_SOURCES EXCLUDE REGEX "/movie_ffmpeg\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/src/debug\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/src/debug_info\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/src/debug_info\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/src/debug-ffi\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/debugger_cmd\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/debugger_dap\\.c$")
list(FILTER XS_SOURCES EXCLUDE REGEX "/debugger_scm\\.c$")

add_subdirectory("${XS_ROOT}/subprojects/libsys4" "${CMAKE_CURRENT_BINARY_DIR}/libsys4")

add_library(main SHARED ${XS_SOURCES})
target_include_directories(main PRIVATE
    "${XS_ROOT}/include"
    "${XS_ROOT}/src"
    "${XS_ROOT}/subprojects/libsys4/include"
    "${XS_ROOT}/subprojects/libsys4/src"
    "${DEPS_PREFIX}/include"
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_compile_definitions(main PRIVATE
    _DEFAULT_SOURCE
    USE_GLES
    XSYS4_DEFAULT_DATA_DIR="/data/data/org.libsdl.app/files/rance10"
)
target_compile_options(main PRIVATE -include ${XS_ROOT}/src/sdl3_compat.h -Wno-unused-parameter -Wno-unused-variable)
target_link_libraries(main PRIVATE
    SDL3::SDL3
    sys4
    ${DEPS_PREFIX}/lib/libffi.a
    Freetype::Freetype
    ${DEPS_PREFIX}/lib/libsndfile.a
    PNG::PNG
    ${DEPS_PREFIX}/lib/libwebp.a
    ${DEPS_PREFIX}/lib/libsharpyuv.a
    ${DEPS_PREFIX}/lib/libturbojpeg.a
    ZLIB::ZLIB
    GLESv3
    m
    log
    android
)
# SDL3's Android entry point: keep main() exported by the app library.
set_target_properties(main PROPERTIES OUTPUT_NAME "main")
