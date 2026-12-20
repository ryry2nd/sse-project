include(FetchContent)

set(BUILD_SHARED_LIBS ON)
set(BUILD_STATIC_LIBS OFF)

# --- CORE  ---
set(SDL_VIDEO ON)
set(SDL_PTHREADS ON)
set(SDL_LIBC ON)

# --- WINDOW BACKENDS  ---
set(SDL_X11 ON)

if (SSE_MINIMAL)
set(SDL_WAYLAND OFF)
else()
set(SDL_WAYLAND ON)
endif()

# --- EVERYTHING ELSE OFF ---
set(SDL_AUDIO OFF)
set(SDL_CAMERA OFF)
set(SDL_JOYSTICK OFF)
set(SDL_HAPTIC OFF)
set(SDL_HIDAPI OFF)
set(SDL_SENSOR OFF)
set(SDL_DIALOG OFF)
set(SDL_POWER OFF)
set(SDL_GPU OFF)
set(SDL_TRAY OFF)
set(SDL_ASSEMBLY OFF)
set(SDL_AVX512F OFF)
set(SDL_CLOCK_GETTIME OFF)
set(SDL_DLOPEN_NOTES OFF)
set(SDL_DUMMYVIDEO OFF)
set(SDL_MMX OFF)
set(SDL_OFFSCREEN OFF)
set(SDL_RPATH OFF)
set(SDL_SYSTEM_ICONV OFF)
set(SDL_GCC_ATOMICS OFF)

# --- RENDERING OFF ---
set(SDL_RENDER_D3D OFF)
set(SDL_RENDER_D3D11 OFF)
set(SDL_RENDER_D3D12 OFF)
set(SDL_RENDER_GPU OFF)
set(SDL_RENDER_METAL OFF)
set(SDL_RENDER_VULKAN OFF)

# --- AUDIO BACKENDS ---
set(SDL_ALSA OFF)
set(SDL_PIPEWIRE OFF)
set(SDL_PULSEAUDIO OFF)
set(SDL_JACK OFF)
set(SDL_OSS OFF)
set(SDL_SNDIO OFF)

# --- INPUT / DEVICE BACKENDS ---
set(SDL_HIDAPI OFF)
set(SDL_LIBUDEV OFF)
set(SDL_DBUS OFF)
set(SDL_IBUS OFF)

# --- GRAPHICS API SUPPORT ---
set(SDL_OPENGL USE_OPENGL)
set(SDL_VULKAN USE_VULKAN)
set(SDL_OPENGLES OFF)

# --- DEV / BLOAT OFF ---
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_CLANG_TIDY OFF)
set(SDL_ASAN OFF)
set(SDL_CCACHE OFF)

# --- CPU OPTIMIZATION (safe ON) ---
set(SDL_SSE OFF)
set(SDL_SSE2 OFF)
set(SDL_SSE3 OFF)
set(SDL_SSE4_1 OFF)
set(SDL_SSE4_2 OFF)
set(SDL_AVX OFF)
set(SDL_AVX2 OFF)


set(SDL_TEST_LIBRARY OFF)
set(SDL_VENDORED TRUE)
set(SDL_RENDER OFF)


FetchContent_Declare(
	sdl
	GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
	GIT_TAG release-3.4.18
)
set(CMAKE_PLATFORM_NO_VERSIONED_SONAME ON)
FetchContent_MakeAvailable(sdl)
unset(CMAKE_PLATFORM_NO_VERSIONED_SONAME)


# Clang 20 + older MinGW intrinsic compatibility
if(CMAKE_SYSTEM_NAME STREQUAL "Windows"
   AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")

    foreach(target SDL3-shared SDL3-static)
        if(TARGET ${target})
            target_compile_definitions(${target} PRIVATE
                __INTRINSIC_DEFINED___cpuidex
            )
        endif()
    endforeach()

endif()

# if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
# set_property(TARGET SDL3-shared PROPERTY NO_SONAME ON)
# endif()


# --- GENERATED KEYCODES ---

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(KEYCODES_HEADER
    "${CMAKE_BINARY_DIR}/include/engine/KeyCodes.hpp"
)

add_custom_command(
    OUTPUT "${KEYCODES_HEADER}"

    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "${CMAKE_BINARY_DIR}/include/engine"

    COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/cmake/exportScancode.py"
        "${sdl_SOURCE_DIR}/include/SDL3/SDL_scancode.h"
        "${sdl_SOURCE_DIR}/include/SDL3/SDL_keycode.h"
        "${sdl_SOURCE_DIR}/include/SDL3/SDL_video.h"
        "${KEYCODES_HEADER}"

    DEPENDS
        "${CMAKE_SOURCE_DIR}/cmake/exportScancode.py"
        "${sdl_SOURCE_DIR}/include/SDL3/SDL_scancode.h"
        "${sdl_SOURCE_DIR}/include/SDL3/SDL_keycode.h"
        "${sdl_SOURCE_DIR}/include/SDL3/SDL_video.h"

    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Generating SDL keycodes"
    VERBATIM
)

add_custom_target(generate_keycodes
    DEPENDS "${KEYCODES_HEADER}"
)

add_library(sse_keycodes INTERFACE)

add_dependencies(sse_keycodes generate_keycodes)

target_include_directories(sse_keycodes INTERFACE
    "${CMAKE_BINARY_DIR}/include"
)
