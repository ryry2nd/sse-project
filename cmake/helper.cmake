find_package(Python3 COMPONENTS Interpreter REQUIRED)

function(merge_compile_commands OUTPUT_FILE)
	set(CMD
		${Python3_EXECUTABLE}
		${CMAKE_SOURCE_DIR}/cmake/merge.py
		${OUTPUT_FILE}
	)

	foreach(FILE ${ARGN})
		if(NOT EXISTS ${FILE})
			message(WARNING "Skipping missing compile DB: ${FILE}")
			return()
		endif()

		list(APPEND CMD ${FILE})
	endforeach()

	execute_process(
		COMMAND ${CMD}
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		OUTPUT_VARIABLE OUT
	)

	message(STATUS "${OUT}")
	message(STATUS "Merged compile_commands -> ${OUTPUT_FILE}")
endfunction()

function(get_module_order OUT_VAR)
    set(oneValueArgs)
    set(multiValueArgs MODULE_FILES)

    cmake_parse_arguments(ARG "" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    execute_process(
        COMMAND python3
            ${CMAKE_SOURCE_DIR}/cmake/modOrder.py
            ${ARG_MODULE_FILES}
        OUTPUT_VARIABLE RAW_OUT
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )

    set(${OUT_VAR} "${RAW_OUT}" PARENT_SCOPE)
endfunction()

function(get_module_deps)
    set(oneValueArgs OUT_VAR MODULE_FILE)
    set(multiValueArgs)

    cmake_parse_arguments(ARG "" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

	file(GLOB CONFIG_FILES "${CMAKE_SOURCE_DIR}/src/modules/*/config.txt")

	execute_process(
		COMMAND
			python3
			${CMAKE_SOURCE_DIR}/cmake/listDeps.py
			${ARG_MODULE_FILE}
			${CONFIG_FILES}
		OUTPUT_VARIABLE RAW_OUT
	)

    set(${ARG_OUT_VAR} "${RAW_OUT}" PARENT_SCOPE)
endfunction()

function(compile_executable EXE_NAME)
	add_executable(${MODULE_NAME}_exe ${CMAKE_SOURCE_DIR}/src/main.cpp)

	target_link_libraries(${MODULE_NAME}_exe PRIVATE
		Scripting
		RenderingBase
	)
	target_compile_definitions(${MODULE_NAME}_exe PRIVATE DEFAULT_MODULE=\"${MOD_PATH}\")
	set_target_properties(${MODULE_NAME}_exe PROPERTIES OUTPUT_NAME "${EXE_NAME}")

	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	target_compile_options(${MODULE_NAME}_exe PRIVATE
        -fsanitize=address
        -fno-omit-frame-pointer
    )

    target_link_options(${MODULE_NAME}_exe PRIVATE
        -fsanitize=address
    )
	endif()
endfunction()



# Creates a CMake-managed LLVM bitcode library.
#
# Usage:
# add_llvm_bitcode_library(MyLibrary
#     SOURCES source1.cpp source2.cpp
#     INCLUDE_DIRECTORIES ...
#     COMPILE_DEFINITIONS ...
#     COMPILE_OPTIONS ...
#     OUTPUT_DIR ...
#     OUTPUT_NAME ...
# )
function(add_llvm_bitcode_library TARGET_NAME)

    cmake_parse_arguments(PARSE_ARGV 1 BC
        ""
        "OUTPUT_DIR;OUTPUT_NAME"
        "SOURCES;INCLUDE_DIRECTORIES;COMPILE_DEFINITIONS;COMPILE_OPTIONS;DEPENDENCIES"
    )

    if(NOT BC_SOURCES)
        message(FATAL_ERROR
            "add_llvm_bitcode_library: No sources provided for ${TARGET_NAME}"
        )
    endif()

    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR
            "LLVM bitcode compilation requires Clang."
        )
    endif()

    # Find the matching llvm-link.
    if(NOT LLVM_LINK_EXECUTABLE)
        string(REGEX MATCH "^[0-9]+" LLVM_MAJOR
            "${CMAKE_CXX_COMPILER_VERSION}"
        )

        find_program(LLVM_LINK_EXECUTABLE
            NAMES llvm-link-${LLVM_MAJOR} llvm-link
            REQUIRED
        )
    endif()

    if(NOT BC_OUTPUT_DIR)
        set(BC_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    endif()

    if(NOT IS_ABSOLUTE "${BC_OUTPUT_DIR}")
        get_filename_component(BC_OUTPUT_DIR
            "${BC_OUTPUT_DIR}"
            ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}"
        )
    endif()

    if(NOT BC_OUTPUT_NAME)
        set(BC_OUTPUT_NAME "${TARGET_NAME}")
    endif()

    file(MAKE_DIRECTORY "${BC_OUTPUT_DIR}")

    # CMake compiles each source using its normal compiler pipeline.
    set(OBJECT_TARGET "${TARGET_NAME}_objects")

    add_library(${OBJECT_TARGET} OBJECT
        ${BC_SOURCES}
    )

    target_compile_features(${OBJECT_TARGET} PRIVATE
        cxx_std_20
    )

    target_compile_options(${OBJECT_TARGET} PRIVATE
        -emit-llvm
        ${BC_COMPILE_OPTIONS}
    )

	if(MODULE_LINK_LIBRARIES)
		target_link_libraries(${OBJECT_TARGET} PRIVATE
			${MODULE_LINK_LIBRARIES}
		)
	endif()

    if(BC_INCLUDE_DIRECTORIES)
        target_include_directories(${OBJECT_TARGET} PRIVATE
            ${BC_INCLUDE_DIRECTORIES}
        )
    endif()

    if(BC_COMPILE_DEFINITIONS)
        target_compile_definitions(${OBJECT_TARGET} PRIVATE
            ${BC_COMPILE_DEFINITIONS}
        )
    endif()

    if(BC_DEPENDENCIES)
        add_dependencies(${OBJECT_TARGET} ${BC_DEPENDENCIES})
    endif()

    # Determine output format.
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(MODULE_FILE "${BC_OUTPUT_DIR}/${BC_OUTPUT_NAME}.ll")
        set(LLVM_LINK_FLAGS -S)
    else()
        set(MODULE_FILE "${BC_OUTPUT_DIR}/${BC_OUTPUT_NAME}.bc")
        set(LLVM_LINK_FLAGS)
    endif()

    # Combine CMake's generated LLVM object files.
    add_custom_command(
        OUTPUT "${MODULE_FILE}"

        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${BC_OUTPUT_DIR}"

        COMMAND "${LLVM_LINK_EXECUTABLE}"
            ${LLVM_LINK_FLAGS}
            "$<TARGET_OBJECTS:${OBJECT_TARGET}>"
            -o "${MODULE_FILE}"

        DEPENDS
            "$<TARGET_OBJECTS:${OBJECT_TARGET}>"

        COMMAND_EXPAND_LISTS
        VERBATIM
    )

    # Expose a normal CMake build target.
    add_custom_target(${TARGET_NAME} ALL
        DEPENDS "${MODULE_FILE}"
    )

    add_dependencies(${TARGET_NAME} ${OBJECT_TARGET})

    set(${TARGET_NAME}_BITCODE_FILE
        "${MODULE_FILE}"
        PARENT_SCOPE
    )

endfunction()



function(compile_module)

    # Parse named arguments.
    cmake_parse_arguments(PARSE_ARGV 0 ARG
        ""
        "MAKE_SO"
        ""
    )

    # Export executable symbols for LLVM ORC.
    get_property(LOCAL_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)

    foreach(TARGET_NAME IN LISTS LOCAL_TARGETS)
        get_target_property(TARGET_TYPE ${TARGET_NAME} TYPE)

        if(TARGET_TYPE STREQUAL "EXECUTABLE")
            set_target_properties(${TARGET_NAME} PROPERTIES
                ENABLE_EXPORTS ON
            )
        endif()
    endforeach()

    # Collect module sources.
    file(GLOB CPP_SOURCES CONFIGURE_DEPENDS
        "${MODULE}/src/*.cpp"
    )

    if(NOT CPP_SOURCES)
        message(FATAL_ERROR "No C++ sources found in ${MODULE}/src")
    endif()

    # Module include directories.
    set(MODULE_INCLUDE_DIRS
        "${CMAKE_BINARY_DIR}/include/Engine"
        "${CMAKE_BINARY_DIR}/include/Rendering"
        "${glm_SOURCE_DIR}"
        "${sdl_SOURCE_DIR}/include"
        "${MODULE}/include"
        "${CMAKE_SOURCE_DIR}/src/modules/std/include"
    )

    # Resolve module dependencies.
    get_module_deps(
        OUT_VAR DEPS
        MODULE_FILE "${MODULE}/config.txt"
    )

    foreach(dep IN LISTS DEPS)
        if(NOT "${dep}" STREQUAL "")
            list(APPEND MODULE_INCLUDE_DIRS "${dep}/include")
        endif()
    endforeach()

    # Module-specific definitions.
    set(MODULE_DEFINITIONS
        "$<$<CONFIG:Debug>:DEBUG>"
    )

    # Header-copy dependency, if available.
    set(MODULE_DEPENDENCIES)

    if(TARGET copy_src_headers)
        list(APPEND MODULE_DEPENDENCIES copy_src_headers)
    endif()

    # --------------------------------------------------
    # Normal shared library compilation.
    # --------------------------------------------------

    if(SSE_MINIMAL OR ARG_MAKE_SO)

        add_library(${MODULE_NAME}_build SHARED
            ${CPP_SOURCES}
        )

        target_compile_features(${MODULE_NAME}_build PRIVATE
            cxx_std_20
        )

        target_include_directories(${MODULE_NAME}_build PRIVATE
            ${MODULE_INCLUDE_DIRS}
        )

        target_compile_definitions(${MODULE_NAME}_build PRIVATE
            ${MODULE_DEFINITIONS}
        )

        # Only module-specific compiler options.
        if(CMAKE_BUILD_TYPE STREQUAL "Release")
            target_compile_options(${MODULE_NAME}_build PRIVATE
                -Oz
                -fdata-sections
                -ffunction-sections
            )

        elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
            target_compile_options(${MODULE_NAME}_build PRIVATE
                -O0
                -g3
                -fno-omit-frame-pointer
            )
        endif()

        set_target_properties(${MODULE_NAME}_build PROPERTIES
            PREFIX ""
            OUTPUT_NAME "module"

            LIBRARY_OUTPUT_DIRECTORY "${MODULE_OUT_DIR}"
            RUNTIME_OUTPUT_DIRECTORY "${MODULE_OUT_DIR}"
            ARCHIVE_OUTPUT_DIRECTORY "${MODULE_OUT_DIR}"
        )

        if(MODULE_DEPENDENCIES)
            add_dependencies(${MODULE_NAME}_build
                ${MODULE_DEPENDENCIES}
            )
        endif()

		if(MODULE_LINK_LIBRARIES)
			target_link_libraries(${MODULE_NAME}_build PRIVATE
				${MODULE_LINK_LIBRARIES}
			)
		endif()

    # --------------------------------------------------
    # LLVM bitcode compilation.
    # --------------------------------------------------

    else()

        set(MODULE_COMPILE_OPTIONS)

        if(CMAKE_BUILD_TYPE STREQUAL "Release")
            list(APPEND MODULE_COMPILE_OPTIONS
                -O3
                -fdata-sections
                -ffunction-sections
            )

        elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
            list(APPEND MODULE_COMPILE_OPTIONS
                -O0
                -g3
                -fno-omit-frame-pointer
            )
        endif()

        add_llvm_bitcode_library(${MODULE_NAME}_build

            SOURCES
                ${CPP_SOURCES}

            OUTPUT_DIR
                "${MODULE_OUT_DIR}"

            OUTPUT_NAME
                "module"

            INCLUDE_DIRECTORIES
                ${MODULE_INCLUDE_DIRS}

            COMPILE_DEFINITIONS
                ${MODULE_DEFINITIONS}

            COMPILE_OPTIONS
                ${MODULE_COMPILE_OPTIONS}

            DEPENDENCIES
                ${MODULE_DEPENDENCIES}
        )

    endif()

    # --------------------------------------------------
    # Common module build target.
    # --------------------------------------------------

    add_custom_target(${MODULE_NAME}_target ALL)

    add_dependencies(${MODULE_NAME}_target
        ${MODULE_NAME}_build
    )

endfunction()


function(copy_assets)
	if(EXISTS "${MODULE}/assets")
	add_custom_target(copy_assets_target_${MODULE_NAME} ALL
		COMMAND ${CMAKE_COMMAND} -E make_directory
			"${MODULE_OUT_DIR}/assets"
		COMMAND ${CMAKE_COMMAND} -E copy_directory
			${MODULE}/assets
			${MODULE_OUT_DIR}/assets
		COMMENT "---- Copying assets ----"
	)
	endif()
endfunction()


function(compile_shaders)
	set(ALL_ITEMS "")

    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        set(SLANGC_CMD "wine" "${slang_SOURCE_DIR}/${SLANGC_BIN}")
    else()
        set(SLANGC_CMD "${slang_SOURCE_DIR}/${SLANGC_BIN}")
    endif()

    if(EXISTS "${MODULE}/shaders")
        file(GLOB SLANG_SHADERS
            "${MODULE}/shaders/*.slang"
        )

        list(FILTER SLANG_SHADERS EXCLUDE REGEX "/\\.[^/]*$")

        add_custom_target(compile_slang_shaders_${MODULE_NAME} ALL
            COMMAND ${CMAKE_COMMAND} -E make_directory
                "${MODULE_OUT_DIR}/shaders/gl"
        )

		list(APPEND ALL_ITEMS "-I${MODULE}/shaders_include")

		get_module_deps(OUT_VAR DEPS MODULE_FILE "${MODULE}/config.txt")

		foreach(dep IN LISTS DEPS)
			if(NOT "${dep}" STREQUAL "")
				list(APPEND ALL_ITEMS "-I${dep}/shaders_include")
			endif()
		endforeach()

        foreach(SHADER IN LISTS SLANG_SHADERS)
            get_filename_component(NAME "${SHADER}" NAME_WE)
            file(READ "${SHADER}" SHADER_SOURCE)

            set(HAS_ENTRY_POINT FALSE)

            # Compile vertex stage if vertMain exists.
            if(SHADER_SOURCE MATCHES "(^|[^A-Za-z0-9_])vertMain[ \t\r\n]*\\(")
                set(HAS_ENTRY_POINT TRUE)

                add_custom_command(
                    TARGET compile_slang_shaders_${MODULE_NAME}
                    POST_BUILD
                    COMMAND ${SLANGC_CMD}
                        "${SHADER}"
						${ALL_ITEMS}
                        -O3 -line-directive-mode none -matrix-layout-column-major
                        -target spirv -stage vertex
                        -DGL
                        -entry vertMain
                        -o "${MODULE_OUT_DIR}/shaders/gl/${NAME}.vert.spv"
                    COMMENT "Compiling ${NAME} vertex shader"
                    VERBATIM
                )
            endif()

            # Compile fragment stage if fragMain exists.
            if(SHADER_SOURCE MATCHES "(^|[^A-Za-z0-9_])fragMain[ \t\r\n]*\\(")
                set(HAS_ENTRY_POINT TRUE)

                add_custom_command(
                    TARGET compile_slang_shaders_${MODULE_NAME}
                    POST_BUILD
                    COMMAND ${SLANGC_CMD}
                        "${SHADER}"
						${ALL_ITEMS}
                        -O3 -line-directive-mode none -matrix-layout-column-major
                        -target spirv -stage fragment
                        -DGL
                        -entry fragMain
                        -o "${MODULE_OUT_DIR}/shaders/gl/${NAME}.frag.spv"
                    COMMENT "Compiling ${NAME} fragment shader"
                    VERBATIM
                )
            endif()

            # Compile compute stage if computeMain exists.
            if(SHADER_SOURCE MATCHES "(^|[^A-Za-z0-9_])computeMain[ \t\r\n]*\\(")
                set(HAS_ENTRY_POINT TRUE)

                add_custom_command(
                    TARGET compile_slang_shaders_${MODULE_NAME}
                    POST_BUILD
                    COMMAND ${SLANGC_CMD}
                        "${SHADER}"
						${ALL_ITEMS}
                        -O3 -line-directive-mode none -matrix-layout-column-major
                        -target spirv -stage compute
                        -DGL
                        -entry computeMain
                        -o "${MODULE_OUT_DIR}/shaders/gl/${NAME}.comp.spv"
                    COMMENT "Compiling ${NAME} compute shader"
                    VERBATIM
                )
            endif()

            if(NOT HAS_ENTRY_POINT)
                message(WARNING
                    "No recognized shader entry point found in ${SHADER}"
                )
            endif()
        endforeach()
    endif()
endfunction()
