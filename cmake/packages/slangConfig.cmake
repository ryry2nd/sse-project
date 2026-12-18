include(FetchContent)

set(SLANG_DOWNLOAD_PATH "https://github.com/shader-slang/slang/releases/download/v2026.8/slang-2026.8-linux-x86_64.zip" CACHE STRING "")
set(SLANGC_BIN "bin/slangc" CACHE STRING "")

FetchContent_Declare(
	slang
	URL ${SLANG_DOWNLOAD_PATH}
)

FetchContent_MakeAvailable(slang)
