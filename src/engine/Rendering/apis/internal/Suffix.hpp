#pragma once

#if defined(_WIN32)
#define EXE_EXT ".exe"
#define BIN_PREFIX ""
#define LIBRARY_SUFFIX ".dll"
#elif defined(__linux__) || defined(__ANDROID__) || \
      (defined(__APPLE__) && defined(__MACH__))
#define EXE_EXT ""
#define BIN_PREFIX "./"
#if (defined(__APPLE__) && defined(__MACH__))
#define LIBRARY_SUFFIX ".dylib"
#else
#define LIBRARY_SUFFIX ".so"
#endif
#else
#error "Unsupported platform: runtime loading is not implemented"
#endif