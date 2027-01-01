# Vendored dependencies (versions, licenses and hashes in README.md). They build with their own
# settings: the project's warning flags and definitions (WIN32_LEAN_AND_MEAN hides the COM headers
# shaderc needs) are dropped for this directory, and their own warnings are not ours to fix.
set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "")
set_property(DIRECTORY PROPERTY COMPILE_DEFINITIONS "")
if(MSVC)
  add_compile_options(/W0 /utf-8)
else()
  add_compile_options(-w)
endif()

add_library(doctest INTERFACE)
target_include_directories(doctest SYSTEM INTERFACE doctest)

# The portable build's platform stack. The x86 verification build runs on the original engine
# DLLs and needs none of it.
if(JPOG_X86)
  return()
endif()

# Sanitizer builds (linux-asan) instrument our code only: shaderc runs during the build, and
# reports from upstream code would fail it.
foreach(flags CMAKE_C_FLAGS CMAKE_CXX_FLAGS CMAKE_EXE_LINKER_FLAGS)
  string(REGEX REPLACE "-fsanitize[^ ]*|-fno-sanitize[^ ]*" "" ${flags} "${${flags}}")
endforeach()

# --- SDL3 (zlib): window, input, events -------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(sdl3 EXCLUDE_FROM_ALL SYSTEM)

# --- bgfx, bx, bimg (BSD-2) and the shaderc tool, via bgfx.cmake -------------------------------
# shaderc is most of the compile time of a clean build: JPOG_SHADERC uses a prebuilt one instead
# (tools/build_shaderc.py; relative paths start at the project root). It must come from the bgfx
# version vendored here.
set(JPOG_SHADERC "" CACHE STRING "Prebuilt shaderc to use instead of building it")
if(JPOG_SHADERC)
  get_filename_component(prebuilt_shaderc "${JPOG_SHADERC}" ABSOLUTE BASE_DIR "${PROJECT_SOURCE_DIR}")
  if(NOT EXISTS "${prebuilt_shaderc}")
    message(FATAL_ERROR "JPOG_SHADERC: ${prebuilt_shaderc} does not exist (run tools/build_shaderc.py)")
  endif()
  set(build_shaderc OFF)
else()
  set(build_shaderc ON)
endif()
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS ON CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_SHADER ${build_shaderc} CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "" FORCE)
set(BGFX_INSTALL OFF CACHE BOOL "" FORCE)
set(BGFX_CUSTOM_TARGETS OFF CACHE BOOL "" FORCE)
set(BGFX_CONFIG_VIDEO OFF CACHE BOOL "" FORCE) # videos go through FFmpeg
# shaderc copies a prebuilt DirectX Shader Compiler from bgfx's tree next to itself after linking.
# We vendor no binaries (JPOG_DXC below fetches it instead), so that one step is dropped while bgfx
# is configured; shaderc loads the compiler only on demand. Every other call passes through.
function(add_custom_command)
  if(JPOG_SKIP_DXCOMPILER_COPY AND ARGV MATCHES "dxcompiler" AND NOT EXISTS "${DXCOMPILER_RUNTIME}")
    return()
  endif()
  _add_custom_command(${ARGV})
endfunction()
set(JPOG_SKIP_DXCOMPILER_COPY ON)
add_subdirectory(bgfx EXCLUDE_FROM_ALL SYSTEM)
set(JPOG_SKIP_DXCOMPILER_COPY OFF)
if(APPLE)
  # bgfx.cmake asks for Objective-C++ with -ObjC++, which sccache does not know: it then compiles the
  # Vulkan and WebGPU renderers as plain C++, and they fail. The same request in a form it knows:
  target_compile_options(bgfx PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-x objective-c++>")
endif()
set(shaderc_dir "${CMAKE_BINARY_DIR}/tools")
if(JPOG_SHADERC)
  # Run from the build tree, next to the DirectX Shader Compiler below.
  file(COPY "${prebuilt_shaderc}" DESTINATION "${shaderc_dir}")
  get_filename_component(shaderc_name "${prebuilt_shaderc}" NAME)
  add_executable(bgfx::shaderc IMPORTED GLOBAL)
  set_target_properties(bgfx::shaderc PROPERTIES IMPORTED_LOCATION "${shaderc_dir}/${shaderc_name}")
endif()
# --- DirectX Shader Compiler (build tool, Windows only): DXIL shaders for Direct3D 12 ------------
# Not vendored or distributed: Microsoft's license allows using dxil.dll on Windows but not
# sharing it, so each Windows build downloads the pinned release (checked by SHA-256) from
# Microsoft's GitHub into .cache/. With JPOG_DXC=OFF (e.g. offline), Direct3D 12 uses DXBC.
if(WIN32)
  option(JPOG_DXC "Compile DXIL shaders for Direct3D 12 (downloads the DirectX Shader Compiler)" ON)
else()
  set(JPOG_DXC OFF)
endif()
if(JPOG_DXC)
  set(dxc_version 1.10.2611)
  set(dxc_dir "${PROJECT_SOURCE_DIR}/.cache/dxc/${dxc_version}")
  if(NOT EXISTS "${dxc_dir}/bin/x64/dxil.dll")
    message(STATUS "Downloading the DirectX Shader Compiler ${dxc_version}")
    file(DOWNLOAD
      "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v${dxc_version}/dxc_2026_11_26.zip"
      "${dxc_dir}.zip"
      EXPECTED_HASH SHA256=c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113
      TLS_VERIFY ON
      STATUS status)
    list(GET status 0 code)
    if(code)
      file(REMOVE "${dxc_dir}.zip")
      message(FATAL_ERROR "DirectX Shader Compiler download failed (${status}); configure with -DJPOG_DXC=OFF to build without DXIL")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${dxc_dir}.zip" DESTINATION "${dxc_dir}"
      PATTERNS bin/x64/dxcompiler.dll bin/x64/dxil.dll LICENSE-MS.txt LICENSE-LLVM.txt LICENCE-MIT.txt)
    file(REMOVE "${dxc_dir}.zip")
  endif()
  # shaderc loads dxcompiler.dll, which loads dxil.dll to sign the shaders, from its own directory.
  if(TARGET shaderc)
    set_target_properties(shaderc PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${shaderc_dir}")
  endif()
  file(COPY "${dxc_dir}/bin/x64/dxcompiler.dll" "${dxc_dir}/bin/x64/dxil.dll" DESTINATION "${shaderc_dir}")
endif()

# bgfx_compile_shaders() (only loaded by bgfx.cmake's examples) and the bgfx_shader.sh includes.
include(bgfx/cmake/bgfxToolUtils.cmake)
set(JPOG_BGFX_SHADER_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/bgfx/bgfx/src" CACHE INTERNAL "")

find_package(Threads REQUIRED) # miniaudio and Tracy on Linux/macOS

# --- Dear ImGui (MIT): development menu -------------------------------------------------------
add_library(imgui STATIC EXCLUDE_FROM_ALL
  imgui/imgui.cpp
  imgui/imgui_demo.cpp
  imgui/imgui_draw.cpp
  imgui/imgui_tables.cpp
  imgui/imgui_widgets.cpp
  imgui/backends/imgui_impl_sdl3.cpp
)
target_include_directories(imgui SYSTEM PUBLIC imgui imgui/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)

# --- miniaudio (MIT-0 / public domain): audio output ------------------------------------------
add_library(miniaudio STATIC EXCLUDE_FROM_ALL miniaudio/miniaudio.c)
target_include_directories(miniaudio SYSTEM PUBLIC miniaudio)
if(APPLE)
  # Link the audio frameworks instead of loading them at run time.
  target_compile_definitions(miniaudio PUBLIC MA_NO_RUNTIME_LINKING)
  target_link_libraries(miniaudio PUBLIC "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
elseif(UNIX)
  target_link_libraries(miniaudio PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

# --- FFmpeg 9.1 headers (LGPL-2.1): Bink video, loaded at run time ---------------------------
# Headers only: jpog loads the shared libraries itself (src/shell/FFmpeg.cpp), so nothing links.
add_library(ffmpeg INTERFACE)
target_include_directories(ffmpeg SYSTEM INTERFACE ffmpeg/include)

# --- Tracy (BSD-3): profiler client, compiled in only with JPOG_TRACY ---------------------------
option(JPOG_TRACY "Build with the Tracy profiler client" OFF)
if(JPOG_TRACY)
  add_library(tracy STATIC EXCLUDE_FROM_ALL tracy/public/TracyClient.cpp)
  target_compile_definitions(tracy PUBLIC TRACY_ENABLE)
  if(UNIX)
    target_link_libraries(tracy PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
  elseif(WIN32)
    target_link_libraries(tracy PUBLIC ws2_32 dbghelp)
  endif()
else()
  add_library(tracy INTERFACE)
endif()
target_include_directories(tracy SYSTEM INTERFACE tracy/public)

# --- stb_image_write (public domain / MIT): screenshots and texture dumps ----------------------
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE stb)

# --- libmspack (LGPL-2.1) and compoundfilereader (MIT): the installer on the game disc ----------
# Only the cabinet reader (Data1.cab, LZX). Its configure script would find these values.
add_library(mspack STATIC EXCLUDE_FROM_ALL
  libmspack/mspack/cabd.c
  libmspack/mspack/lzxd.c
  libmspack/mspack/mszipd.c
  libmspack/mspack/qtmd.c
  libmspack/mspack/system.c
)
target_compile_definitions(mspack PRIVATE HAVE_INTTYPES_H=1 HAVE_LIMITS_H=1)
if(WIN32)
  target_compile_definitions(mspack PRIVATE SIZEOF_OFF_T=4)
else()
  target_compile_definitions(mspack PRIVATE SIZEOF_OFF_T=8 HAVE_FSEEKO=1)
endif()
target_include_directories(mspack PRIVATE libmspack/mspack)
target_include_directories(mspack SYSTEM INTERFACE libmspack)
add_library(compoundfilereader INTERFACE)
target_include_directories(compoundfilereader SYSTEM INTERFACE compoundfilereader)
