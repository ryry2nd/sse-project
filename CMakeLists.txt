cmake_minimum_required(VERSION 3.15)

# SSE is a Small Engine
project(sse-project VERSION 0.0.2 LANGUAGES C CXX)

# MinGW + Clang: use emulated TLS for libstdc++ compatibility
if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	add_compile_options(
		"$<$<COMPILE_LANGUAGE:CXX>:-femulated-tls>"
	)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(USE_VULKAN "Enable Vulkan support" OFF)
option(USE_OPENGL "Enable OpenGL support" OFF)

if(POLICY CMP0135)
	cmake_policy(SET CMP0135 NEW)
endif()

add_compile_options(
	-Wdeprecated-literal-operator
	-Wdelete-abstract-non-virtual-dtor
	-Winconsistent-missing-override
)


if(SSE_MINIMAL)
	message(STATUS "Configuring Release build: stripping debug info")

	add_compile_options(
		-Oz
		-fdata-sections
		-ffunction-sections
	)

	add_link_options(
		-Wl,--gc-sections,-s
	)

	if(NOT WIN32)
		add_compile_options(-flto)
		add_link_options(-flto)
	endif()

elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
	message(STATUS "Configuring Release build: stripping debug info")

	add_compile_options(
		-O3
		-fdata-sections
		-ffunction-sections
	)

	add_link_options(
		-Wl,--gc-sections,-s
	)

	if(NOT WIN32)
		add_compile_options(-flto)
		add_link_options(-flto)
	endif()

elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
	message(STATUS "Configuring Debug build: fast compile")

	add_compile_options(
		-DDEBUG
		-O1
		-g3
		-fno-omit-frame-pointer
	)

endif()

# --------------------------------------------------
# Output directories
# --------------------------------------------------

set(OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${PROJECT_NAME}")
set(INTERMEDIATE_DIRECTORY "${CMAKE_BINARY_DIR}/intermediate")

# Runtime files and shared libraries
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}")

# Static libraries and Windows import libraries
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${INTERMEDIATE_DIRECTORY}")

# Multi-config generators
foreach(CONFIG DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG} "${OUTPUT_DIRECTORY}")
	set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${CONFIG} "${OUTPUT_DIRECTORY}")
	set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${CONFIG} "${INTERMEDIATE_DIRECTORY}")
endforeach()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
# Unix runtime lookup
set(CMAKE_BUILD_RPATH "$ORIGIN")
set(CMAKE_INSTALL_RPATH "$ORIGIN")
endif()


#Windows Libc
if(MINGW AND WIN32)
    set(_MINGW_RUNTIME_DLLS)

    foreach(_runtime IN ITEMS
        libstdc++-6.dll
        libgcc_s_seh-1.dll
        libwinpthread-1.dll
    )

        execute_process(
            COMMAND "${CMAKE_CXX_COMPILER}"
                "--target=x86_64-w64-mingw32"
                "-print-file-name=${_runtime}"
            OUTPUT_VARIABLE _runtime_path
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _result
        )
        if(NOT _result EQUAL 0 OR NOT EXISTS "${_runtime_path}")
            message(FATAL_ERROR
                "Could not locate MinGW runtime: ${_runtime}"
            )
        endif()
        list(APPEND _MINGW_RUNTIME_DLLS "${_runtime_path}")
    endforeach()

    file(MAKE_DIRECTORY "${OUTPUT_DIRECTORY}")
    foreach(_dll IN LISTS _MINGW_RUNTIME_DLLS)
        get_filename_component(_dll_name "${_dll}" NAME)
        set(_dst "${OUTPUT_DIRECTORY}/${_dll_name}")
        if(NOT EXISTS "${_dst}" OR "${_dll}" IS_NEWER_THAN "${_dst}")
            file(COPY_FILE "${_dll}" "${_dst}")
        endif()
    endforeach()
endif()



# Packages
list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_SOURCE_DIR}/cmake/packages")

find_package(sdl CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(stb CONFIG REQUIRED)
find_package(objloader CONFIG REQUIRED)

find_package(slang CONFIG REQUIRED)
find_package(compiler CONFIG REQUIRED)

if(USE_OPENGL)
find_package(glad CONFIG REQUIRED)
endif()
if(USE_VULKAN)
find_package(vulkan CONFIG REQUIRED)
endif()

find_package(tracy CONFIG REQUIRED)

# Add subdirectories
add_subdirectory(src/engine)

#compile modules
file(GLOB MODULE_DIRS LIST_DIRECTORIES true
	"${CMAKE_CURRENT_SOURCE_DIR}/src/modules/*"
)

include(${CMAKE_SOURCE_DIR}/cmake/helper.cmake)

#ToDo add a way to only depend on specific versions of programs and have a way to deny copies of the same program

file(GLOB CONFIG_FILES "${CMAKE_SOURCE_DIR}/src/modules/*/config.txt")

get_module_order(MODULE_ORDER
	MODULE_FILES ${CONFIG_FILES}
)

foreach(MODULE IN LISTS MODULE_ORDER)
	get_filename_component(MODULE_NAME ${MODULE} NAME)
	message(STATUS "module: ${MODULE_NAME}")
	set(MODULE_OUT_DIR "${OUTPUT_DIRECTORY}/modules/${MODULE_NAME}")
	set(MOD_PATH "modules/${MODULE_NAME}")
	set(GENERATE_EXE OFF)
	set(MAKE_SO OFF)
	set(AUTO_COMP ON)
	set(AUTO_COPY ON)
	set(COMPILE_SHADERS ON)

	execute_process(
		COMMAND python3
			"${CMAKE_SOURCE_DIR}/cmake/parse.py"
			"${MODULE}"
			all
		OUTPUT_VARIABLE PARSED_CONFIG
		OUTPUT_STRIP_TRAILING_WHITESPACE
		COMMAND_ERROR_IS_FATAL ANY
	)

	string(REPLACE "\t" ";" PARSED_CONFIG "${PARSED_CONFIG}")

	list(GET PARSED_CONFIG 0 MOD_ID)
	list(GET PARSED_CONFIG 1 MOD_VERSION)
	list(GET PARSED_CONFIG 2 MOD_SHORT_NAME)
	list(GET PARSED_CONFIG 3 MOD_DEPS)

	set(CONFIG_OUTPUT "${MODULE_OUT_DIR}/config.txt")

	add_custom_command(
		OUTPUT "${CONFIG_OUTPUT}"

		COMMAND ${CMAKE_COMMAND} -E make_directory
			"${MODULE_OUT_DIR}"

		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			"${MODULE}/config.txt"
			"${CONFIG_OUTPUT}"

		DEPENDS "${MODULE}/config.txt"

		COMMENT "Copying ${MODULE_NAME} config"

		VERBATIM
	)

	add_custom_target(conf_copy_${MODULE_NAME} ALL
		DEPENDS "${CONFIG_OUTPUT}"
	)

	set(MODULE_LINK_LIBRARIES glm::glm sse_keycodes)

	if (EXISTS "${MODULE}/CMakeLists.txt")
	add_subdirectory(${MODULE})
	endif()

	if(${AUTO_COMP})
	compile_module(MAKE_SO ${MAKE_SO})
	endif()

	if(${AUTO_COPY})
	copy_assets()
	endif()

	if(${COMPILE_SHADERS})
	compile_shaders()
	endif()

	if (${GENERATE_EXE})
	compile_executable(${MODULE_NAME})
	endif()
endforeach()
