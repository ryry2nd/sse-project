find_package(Python3 COMPONENTS Interpreter REQUIRED)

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


function(_sse_link_module_to_host MODULE_TARGET)
    if(NOT WIN32)
        return()
    endif()

    get_property(HOST_TARGET GLOBAL PROPERTY SSE_HOST_EXECUTABLE)

    if(HOST_TARGET AND TARGET "${HOST_TARGET}")
        target_link_libraries(${MODULE_TARGET} PRIVATE
            "${HOST_TARGET}"
        )

        add_dependencies(${MODULE_TARGET} "${HOST_TARGET}")
    else()
        set_property(GLOBAL APPEND PROPERTY
            SSE_MODULES_WAITING_FOR_HOST
            "${MODULE_TARGET}"
        )
    endif()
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
			-fno-omit-frame-pointer
		)

		if(NOT WIN32)
			target_compile_options(${MODULE_NAME}_exe PRIVATE
				-fsanitize=address
			)

			target_link_options(${MODULE_NAME}_exe PRIVATE
				-fsanitize=address
			)
		endif()
    endif()

	if(WIN32)
		# Windows executable output directories.
		get_filename_component(
			_SSE_OUTPUT_ROOT
			"${MODULE_OUT_DIR}/../.."
			ABSOLUTE
			BASE_DIR "${CMAKE_BINARY_DIR}"
		)

		set_target_properties(${MODULE_NAME}_exe PROPERTIES
			ENABLE_EXPORTS ON
			RUNTIME_OUTPUT_DIRECTORY "${_SSE_OUTPUT_ROOT}/bin"
			ARCHIVE_OUTPUT_DIRECTORY "${_SSE_OUTPUT_ROOT}/lib"
		)

		# Export executable symbols for dynamically loaded modules.
		target_link_options(${MODULE_NAME}_exe PRIVATE
			"LINKER:--export-all-symbols"
		)

		# Register the host executable.
		set_property(GLOBAL PROPERTY
			SSE_HOST_EXECUTABLE "${MODULE_NAME}_exe"
		)

		# Link modules that were created before the executable.
		get_property(PENDING_MODULES GLOBAL PROPERTY
			SSE_MODULES_WAITING_FOR_HOST
		)

		foreach(MODULE_TARGET IN LISTS PENDING_MODULES)
			if(TARGET "${MODULE_TARGET}")
				target_link_libraries(${MODULE_TARGET} PRIVATE
					"${MODULE_NAME}_exe"
				)
			endif()
		endforeach()

		set_property(GLOBAL PROPERTY
			SSE_MODULES_WAITING_FOR_HOST ""
		)

		# Locate MinGW runtime DLLs.
		set(_MINGW_RUNTIME_DLLS)

		foreach(_runtime IN ITEMS
			libstdc++-6.dll
			libgcc_s_seh-1.dll
		)
			execute_process(
				COMMAND "${CMAKE_CXX_COMPILER}"
					"--target=${CMAKE_CXX_COMPILER_TARGET}"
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

		# Deploy runtime dependencies beside the executable.
		add_custom_command(TARGET ${MODULE_NAME}_exe POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
				$<TARGET_RUNTIME_DLLS:${MODULE_NAME}_exe>
				${_MINGW_RUNTIME_DLLS}
				"$<TARGET_FILE_DIR:${MODULE_NAME}_exe>"
			COMMAND_EXPAND_LISTS
			VERBATIM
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


function(_sse_vfs_quote INPUT OUT_VAR)
    set(_value "${INPUT}")
    string(REPLACE "\\" "\\\\" _value "${_value}")
    string(REPLACE "\"" "\\\"" _value "${_value}")
    set(${OUT_VAR} "\"${_value}\"" PARENT_SCOPE)
endfunction()


function(_sse_vfs_contents REAL_DIR OUT_VAR)
    file(GLOB _entries LIST_DIRECTORIES TRUE "${REAL_DIR}/*")
    set(_contents "")

    foreach(_entry IN LISTS _entries)
        get_filename_component(_name "${_entry}" NAME)
        _sse_vfs_quote("${_name}" _name_yaml)

        if(IS_DIRECTORY "${_entry}")
            # Do not expose Rendering/api or any nested api directory.
            if(_name STREQUAL "api" OR _name STREQUAL "apis")
				continue()
			endif()

            _sse_vfs_contents("${_entry}" _child_contents)

            if(NOT "${_child_contents}" STREQUAL "")
                string(APPEND _contents
                    "{ 'type': 'directory', "
                    "'name': ${_name_yaml}, "
                    "'contents': [ ${_child_contents} ] },\n"
                )
            endif()
        else()
            file(TO_CMAKE_PATH "${_entry}" _external_path)
            _sse_vfs_quote("${_external_path}" _external_yaml)

            string(APPEND _contents
                "{ 'type': 'file', "
                "'name': ${_name_yaml}, "
                "'external-contents': ${_external_yaml} },\n"
            )
        endif()
    endforeach()

    set(${OUT_VAR} "${_contents}" PARENT_SCOPE)
endfunction()


function(_sse_apply_vfs_to_directory DIR)
    get_property(_targets DIRECTORY "${DIR}" PROPERTY BUILDSYSTEM_TARGETS)

    foreach(_target IN LISTS _targets)
        get_target_property(_type "${_target}" TYPE)

        if(_type MATCHES "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|MODULE_LIBRARY|OBJECT_LIBRARY)$")
            target_include_directories(${_target} PRIVATE
                "${ENGINE_VFS_INCLUDE_DIR}"
            )

            target_compile_options(${_target} PRIVATE
                "-ivfsoverlay"
                "${ENGINE_VFS_OVERLAY}"
            )
        endif()
    endforeach()

    get_property(_subdirs DIRECTORY "${DIR}" PROPERTY SUBDIRECTORIES)

    foreach(_subdir IN LISTS _subdirs)
        _sse_apply_vfs_to_directory("${_subdir}")
    endforeach()
endfunction()


function(compile_module)
    # Parse named arguments.
    cmake_parse_arguments(PARSE_ARGV 0 ARG
        ""
        "MAKE_SO"
        ""
    )

	set(ENGINE_VFS_INCLUDE_DIR "${CMAKE_BINARY_DIR}/sse-vfs/include")
	set(ENGINE_VFS_OVERLAY "${CMAKE_BINARY_DIR}/sse-engine-vfs.yaml")

	set(ENGINE_RENDERING_DIR "${CMAKE_SOURCE_DIR}/src/engine/Rendering")

	if(NOT IS_DIRECTORY "${ENGINE_RENDERING_DIR}")
		message(FATAL_ERROR "Engine Rendering directory not found: ${ENGINE_RENDERING_DIR}")
	endif()

	_sse_vfs_contents("${ENGINE_RENDERING_DIR}" ENGINE_RENDERING_CONTENTS)

	file(TO_CMAKE_PATH "${ENGINE_VFS_INCLUDE_DIR}" ENGINE_VFS_INCLUDE_PATH)
	_sse_vfs_quote("${ENGINE_VFS_INCLUDE_PATH}" ENGINE_VFS_INCLUDE_YAML)

	get_property(_vfs_applied GLOBAL PROPERTY SSE_ENGINE_VFS_APPLIED)

    if(NOT _vfs_applied)
        _sse_apply_vfs_to_directory(
            "${CMAKE_SOURCE_DIR}/src/engine"
        )

        set_property(GLOBAL PROPERTY SSE_ENGINE_VFS_APPLIED TRUE)
    endif()

	file(WRITE "${ENGINE_VFS_OVERLAY}"
	"{
		'version': 0,
		'case-sensitive': 'true',
		'roots': [
			{
				'type': 'directory',
				'name': ${ENGINE_VFS_INCLUDE_YAML},
				'contents': [
					{
						'type': 'directory',
						'name': 'engine',
						'contents': [
							{
								'type': 'directory',
								'name': 'Rendering',
								'contents': [
									${ENGINE_RENDERING_CONTENTS}
								]
							}
						]
					}
				]
			}
		]
	}
	")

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
		"${CMAKE_SOURCE_DIR}/src/engine/Scripting/Standard"
        "${MODULE}/include"
		"${ENGINE_VFS_INCLUDE_DIR}"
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

		_sse_link_module_to_host("${MODULE_NAME}_build")


        target_compile_features(${MODULE_NAME}_build PRIVATE
            cxx_std_20
        )

        target_include_directories(${MODULE_NAME}_build PRIVATE
            ${MODULE_INCLUDE_DIRS}
        )

        target_compile_definitions(${MODULE_NAME}_build PRIVATE
            ${MODULE_DEFINITIONS}
        )

		if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
			message(FATAL_ERROR
				"The filtered engine include tree uses a Clang VFS overlay. "
				"Use Clang to compile shared modules."
			)
		endif()

		target_compile_options(${MODULE_NAME}_build PRIVATE
			-ivfsoverlay "${ENGINE_VFS_OVERLAY}"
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

		if(WIN32 AND TARGET "${MODULE_NAME}_build")
			add_custom_command(TARGET ${MODULE_NAME}_build POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E make_directory
					"${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}"

				COMMAND ${CMAKE_COMMAND} -E copy_if_different
					$<TARGET_RUNTIME_DLLS:${MODULE_NAME}_build>
					"${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}"

				COMMAND_EXPAND_LISTS
				VERBATIM
			)
		endif()

		if(WIN32)
			target_link_libraries(${MODULE_NAME}_build PRIVATE
				Scripting
				RenderingBase
			)

			if(TARGET RenderingOpenGL)
				target_link_libraries(${MODULE_NAME}_build PRIVATE
					RenderingOpenGL
				)
			endif()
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

        list(APPEND MODULE_COMPILE_OPTIONS
			-ivfsoverlay "${ENGINE_VFS_OVERLAY}"
		)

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

	add_dependencies(${MODULE_NAME}_build generate_keycodes)
endfunction()


function(disable_mingw_lto TARGET_NAME)
    if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        set_property(TARGET ${TARGET_NAME} PROPERTY
            INTERPROCEDURAL_OPTIMIZATION FALSE
        )

        target_compile_options(${TARGET_NAME} PRIVATE -fno-lto)
        target_link_options(${TARGET_NAME} PRIVATE -fno-lto)
    endif()
endfunction()


function(copy_assets)

    set(ASSET_SOURCE "${MODULE}/assets")
    set(ASSET_OUTPUT "${MODULE_OUT_DIR}/assets")
    set(ASSET_STAMP "${MODULE_OUT_DIR}/assets.stamp")

    if(NOT IS_DIRECTORY "${ASSET_SOURCE}")
        return()
    endif()

    # --------------------------------------------------
    # Track all asset files and directory structure
    # --------------------------------------------------

    file(GLOB_RECURSE ASSET_FILES
        CONFIGURE_DEPENDS
        LIST_DIRECTORIES false
        "${ASSET_SOURCE}/*"
    )

    # --------------------------------------------------
    # Create a stable manifest.
    # This detects added and removed files.
    # --------------------------------------------------

    set(ASSET_MANIFEST
        "${CMAKE_CURRENT_BINARY_DIR}/${MODULE_NAME}.assets.manifest"
    )

    string(JOIN "\n" ASSET_MANIFEST_CONTENT ${ASSET_FILES})

    set(ASSET_MANIFEST_INPUT
        "${CMAKE_CURRENT_BINARY_DIR}/${MODULE_NAME}.assets.manifest.in"
    )

    file(WRITE "${ASSET_MANIFEST_INPUT}"
        "${ASSET_MANIFEST_CONTENT}"
    )

    configure_file(
        "${ASSET_MANIFEST_INPUT}"
        "${ASSET_MANIFEST}"
        COPYONLY
    )

    # --------------------------------------------------
    # Incremental asset synchronization
    # --------------------------------------------------

    add_custom_command(
        OUTPUT "${ASSET_STAMP}"

        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${MODULE_OUT_DIR}"

        COMMAND ${CMAKE_COMMAND} -E remove_directory
            "${ASSET_OUTPUT}"

        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${ASSET_OUTPUT}"

        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${ASSET_SOURCE}"
            "${ASSET_OUTPUT}"

        COMMAND ${CMAKE_COMMAND} -E touch
            "${ASSET_STAMP}"

        DEPENDS
            ${ASSET_FILES}
            "${ASSET_MANIFEST}"

        COMMENT "Synchronizing ${MODULE_NAME} assets"

        VERBATIM
    )

    add_custom_target(copy_assets_target_${MODULE_NAME} ALL
        DEPENDS "${ASSET_STAMP}"
    )

endfunction()


function(compile_shaders)
    if(NOT IS_DIRECTORY "${MODULE}/shaders")
        return()
    endif()

    # --------------------------------------------------
    # Slang compiler
    # --------------------------------------------------

	set(SLANGC_CMD
		"${slang_SOURCE_DIR}/${SLANGC_BIN}"
	)

    set(SLANGC_EXECUTABLE "${slang_SOURCE_DIR}/${SLANGC_BIN}")

    # --------------------------------------------------
    # Find shader sources
    # --------------------------------------------------

    file(GLOB SLANG_SHADERS CONFIGURE_DEPENDS
        "${MODULE}/shaders/*.slang"
    )

    list(FILTER SLANG_SHADERS EXCLUDE REGEX "/\\.[^/]*$")

    # --------------------------------------------------
    # Shader include directories
    # --------------------------------------------------

    set(SLANG_INCLUDE_ARGS
        "-I${MODULE}/shaders_include"
    )

    get_module_deps(
        OUT_VAR DEPS
        MODULE_FILE "${MODULE}/config.txt"
    )

    foreach(dep IN LISTS DEPS)
        if(NOT "${dep}" STREQUAL "")
            list(APPEND SLANG_INCLUDE_ARGS
                "-I${dep}/shaders_include"
            )
        endif()
    endforeach()

    # --------------------------------------------------
    # Track shader include files
    # --------------------------------------------------

    set(SHADER_INCLUDES)

    if(IS_DIRECTORY "${MODULE}/shaders_include")
        file(GLOB_RECURSE MODULE_SHADER_INCLUDES CONFIGURE_DEPENDS
            "${MODULE}/shaders_include/*"
        )

        list(APPEND SHADER_INCLUDES ${MODULE_SHADER_INCLUDES})
    endif()

    foreach(dep IN LISTS DEPS)
        if(IS_DIRECTORY "${dep}/shaders_include")
            file(GLOB_RECURSE DEP_SHADER_INCLUDES CONFIGURE_DEPENDS
                "${dep}/shaders_include/*"
            )

            list(APPEND SHADER_INCLUDES ${DEP_SHADER_INCLUDES})
        endif()
    endforeach()

    list(REMOVE_DUPLICATES SHADER_INCLUDES)

    # --------------------------------------------------
    # Compile shader stages independently
    # --------------------------------------------------

    set(SHADER_OUTPUTS)

    foreach(SHADER IN LISTS SLANG_SHADERS)

        get_filename_component(NAME "${SHADER}" NAME_WE)

        file(READ "${SHADER}" SHADER_SOURCE)

        set(STAGES)

        if(SHADER_SOURCE MATCHES
            "(^|[^A-Za-z0-9_])vertMain[ \t\r\n]*\\(")
            list(APPEND STAGES vertex)
        endif()

        if(SHADER_SOURCE MATCHES
            "(^|[^A-Za-z0-9_])fragMain[ \t\r\n]*\\(")
            list(APPEND STAGES fragment)
        endif()

        if(SHADER_SOURCE MATCHES
            "(^|[^A-Za-z0-9_])computeMain[ \t\r\n]*\\(")
            list(APPEND STAGES compute)
        endif()

        if(NOT STAGES)
            message(WARNING
                "No recognized shader entry point found in ${SHADER}"
            )
            continue()
        endif()

        foreach(STAGE IN LISTS STAGES)

            if(STAGE STREQUAL "vertex")
                set(ENTRY vertMain)
                set(EXT vert)
            elseif(STAGE STREQUAL "fragment")
                set(ENTRY fragMain)
                set(EXT frag)
            elseif(STAGE STREQUAL "compute")
                set(ENTRY computeMain)
                set(EXT comp)
            endif()

            set(OUTPUT
                "${MODULE_OUT_DIR}/shaders/gl/${NAME}.${EXT}.spv"
            )

            set(CONFIG_FILE "${OUTPUT}.config")

            # --------------------------------------------------
            # Track compiler arguments
            # --------------------------------------------------

            string(JOIN "\n" CONFIG_CONTENT
                "${SLANGC_EXECUTABLE}"
                "${STAGE}"
                "${ENTRY}"
                "-O3"
                "-target spirv"
                "-DGL"
                "-line-directive-mode none"
                "-matrix-layout-column-major"
                ${SLANG_INCLUDE_ARGS}
            )

            file(CONFIGURE
                OUTPUT "${CONFIG_FILE}"
                CONTENT "${CONFIG_CONTENT}"
                @ONLY
            )

            # --------------------------------------------------
            # Incremental shader compilation
            # --------------------------------------------------

            add_custom_command(
                OUTPUT "${OUTPUT}"

                COMMAND ${CMAKE_COMMAND} -E make_directory
                    "${MODULE_OUT_DIR}/shaders/gl"

                COMMAND ${SLANGC_CMD}
                    "${SHADER}"
                    ${SLANG_INCLUDE_ARGS}
                    -O3
                    -line-directive-mode none
                    -matrix-layout-column-major
                    -target spirv
                    -stage "${STAGE}"
                    -DGL
                    -entry "${ENTRY}"
                    -o "${OUTPUT}"

                DEPENDS
                    "${SHADER}"
                    "${SLANGC_EXECUTABLE}"
                    "${CONFIG_FILE}"
                    ${SHADER_INCLUDES}

                COMMENT "Compiling ${NAME} ${STAGE} shader"

                COMMAND_EXPAND_LISTS
                VERBATIM
            )

            list(APPEND SHADER_OUTPUTS "${OUTPUT}")

        endforeach()
    endforeach()

    # --------------------------------------------------
    # CMake-managed shader target
    # --------------------------------------------------

    set(SHADER_TARGET "${MODULE_NAME}_shaders")

    if(NOT TARGET "${SHADER_TARGET}")
        add_library("${SHADER_TARGET}" INTERFACE)
    endif()

    add_custom_target(compile_slang_shaders_${MODULE_NAME} ALL
        DEPENDS ${SHADER_OUTPUTS}
    )

    add_dependencies(
        "${SHADER_TARGET}"
        compile_slang_shaders_${MODULE_NAME}
    )

endfunction()
