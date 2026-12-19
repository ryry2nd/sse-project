
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(TARGET_TRIPLE x86_64-w64-mingw32)
set(MINGW_SYSROOT /usr/${TARGET_TRIPLE})

# Compilers
set(CMAKE_C_COMPILER /usr/bin/clang-20)
set(CMAKE_CXX_COMPILER /usr/bin/clang++-20)

set(CMAKE_C_COMPILER_TARGET ${TARGET_TRIPLE})
set(CMAKE_CXX_COMPILER_TARGET ${TARGET_TRIPLE})

# IMPORTANT:
# Do not set CMAKE_SYSROOT here.
# Let Clang discover the MinGW GCC installation.

# LLD
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-fuse-ld=lld")

# Resource compiler
set(CMAKE_RC_COMPILER
    /usr/bin/x86_64-w64-mingw32-windres
)

# CMake dependency discovery
set(CMAKE_FIND_ROOT_PATH ${MINGW_SYSROOT})


# Project options
option(USE_VULKAN "Use Vulkan" OFF)
option(USE_OPENGL "Use OpenGL" ON)

option(DISABLE_LLVM "Disables llvm" ON)
option(DISABLE_TRACY "Disables llvm" ON)



# disable security warnings
add_definitions(-D_CRT_SECURE_NO_WARNINGS)
