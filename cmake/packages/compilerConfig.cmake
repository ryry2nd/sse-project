
if(NOT SSE_MINIMAL AND NOT DISABLE_LLVM)

    add_library(CLANG_IMPL INTERFACE)

    include(FetchContent)

    # ============================================================
    # ZSTD
    # ============================================================

    if(WIN32)

        set(ZSTD_BUILD_SHARED ON CACHE BOOL "" FORCE)
        set(ZSTD_BUILD_STATIC OFF CACHE BOOL "" FORCE)
        set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
        set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(
            zstd
            GIT_REPOSITORY https://github.com/meta/zstd.git
            GIT_TAG v1.5.7
            GIT_SHALLOW TRUE
            SOURCE_SUBDIR build/cmake
        )

        FetchContent_MakeAvailable(zstd)

        if(NOT TARGET libzstd_shared)
            message(FATAL_ERROR "zstd shared target missing")
        endif()

        if(NOT TARGET zstd::libzstd_shared)
            add_library(
                zstd::libzstd_shared
                ALIAS libzstd_shared
            )
        endif()

    else()

        find_package(PkgConfig REQUIRED)

        pkg_check_modules(
            ZSTD REQUIRED IMPORTED_TARGET GLOBAL libzstd
        )

        if(NOT TARGET zstd::libzstd_shared)
            add_library(
                zstd::libzstd_shared
                INTERFACE IMPORTED GLOBAL
            )

            set_property(
                TARGET zstd::libzstd_shared
                PROPERTY INTERFACE_LINK_LIBRARIES PkgConfig::ZSTD
            )
        endif()

    endif()

    # ============================================================
    # LLVM
    # ============================================================

    if(WIN32)

        set(LLVM_PACKAGE_VERSION 20.1.8)
        set(LLVM_PACKAGE_REVISION 2)

        set(LLVM_ARCHIVE_NAME
            "mingw-w64-x86_64-llvm-${LLVM_PACKAGE_VERSION}-${LLVM_PACKAGE_REVISION}-any.pkg.tar.zst"
        )

        set(LLVM_LIBS_ARCHIVE_NAME
            "mingw-w64-x86_64-llvm-libs-${LLVM_PACKAGE_VERSION}-${LLVM_PACKAGE_REVISION}-any.pkg.tar.zst"
        )

        set(LLVM_TOOLS_ARCHIVE_NAME
            "mingw-w64-x86_64-llvm-tools-${LLVM_PACKAGE_VERSION}-${LLVM_PACKAGE_REVISION}-any.pkg.tar.zst"
        )

        set(LLVM_REPOSITORY
            "https://repo.msys2.org/mingw/mingw64"
        )

        set(LLVM_EXTRACT_DIR
            "${CMAKE_BINARY_DIR}/_deps/llvm-mingw"
        )

        set(LLVM_WINDOWS_PREFIX
            "${LLVM_EXTRACT_DIR}/mingw64"
        )

        set(LLVM_WINDOWS_CMAKE_DIR
            "${LLVM_WINDOWS_PREFIX}/lib/cmake/llvm"
        )

        # --------------------------------------------------------
        # Download LLVM core package
        # --------------------------------------------------------

        FetchContent_Declare(
            llvm_mingw_binary

            URL
                "${LLVM_REPOSITORY}/${LLVM_ARCHIVE_NAME}"

            DOWNLOAD_NO_EXTRACT TRUE
        )

        FetchContent_MakeAvailable(llvm_mingw_binary)

        # --------------------------------------------------------
        # Download LLVM libraries package
        # --------------------------------------------------------

        FetchContent_Declare(
            llvm_mingw_libs_binary

            URL
                "${LLVM_REPOSITORY}/${LLVM_LIBS_ARCHIVE_NAME}"

            DOWNLOAD_NO_EXTRACT TRUE
        )

        FetchContent_MakeAvailable(llvm_mingw_libs_binary)

        # --------------------------------------------------------
        # Download LLVM tools package
        #
        # THIS PACKAGE CONTAINS libLTO.dll.a
        # --------------------------------------------------------

        FetchContent_Declare(
            llvm_mingw_tools_binary

            URL
                "${LLVM_REPOSITORY}/${LLVM_TOOLS_ARCHIVE_NAME}"

            DOWNLOAD_NO_EXTRACT TRUE
        )

        FetchContent_MakeAvailable(llvm_mingw_tools_binary)

        # --------------------------------------------------------
        # Resolve downloaded archive paths
        # --------------------------------------------------------

        set(LLVM_ARCHIVE
            "${llvm_mingw_binary_SOURCE_DIR}/${LLVM_ARCHIVE_NAME}"
        )

        set(LLVM_LIBS_ARCHIVE
            "${llvm_mingw_libs_binary_SOURCE_DIR}/${LLVM_LIBS_ARCHIVE_NAME}"
        )

        set(LLVM_TOOLS_ARCHIVE
            "${llvm_mingw_tools_binary_SOURCE_DIR}/${LLVM_TOOLS_ARCHIVE_NAME}"
        )

        foreach(LLVM_PACKAGE_ARCHIVE IN ITEMS
            "${LLVM_ARCHIVE}"
            "${LLVM_LIBS_ARCHIVE}"
            "${LLVM_TOOLS_ARCHIVE}"
        )

            if(NOT EXISTS "${LLVM_PACKAGE_ARCHIVE}")
                message(FATAL_ERROR
                    "LLVM package download missing:\n"
                    "${LLVM_PACKAGE_ARCHIVE}"
                )
            endif()

        endforeach()

        # --------------------------------------------------------
        # Extract all three packages into ONE prefix
        # --------------------------------------------------------

        file(REMOVE_RECURSE "${LLVM_EXTRACT_DIR}")

        file(MAKE_DIRECTORY "${LLVM_EXTRACT_DIR}")

        message(STATUS "Extracting LLVM core package")

        file(ARCHIVE_EXTRACT
            INPUT "${LLVM_ARCHIVE}"
            DESTINATION "${LLVM_EXTRACT_DIR}"
        )

        message(STATUS "Extracting LLVM libraries package")

        file(ARCHIVE_EXTRACT
            INPUT "${LLVM_LIBS_ARCHIVE}"
            DESTINATION "${LLVM_EXTRACT_DIR}"
        )

        message(STATUS "Extracting LLVM tools package")

        file(ARCHIVE_EXTRACT
            INPUT "${LLVM_TOOLS_ARCHIVE}"
            DESTINATION "${LLVM_EXTRACT_DIR}"
        )

        # --------------------------------------------------------
        # Validate complete installation
        # --------------------------------------------------------

        if(NOT EXISTS "${LLVM_WINDOWS_CMAKE_DIR}/LLVMConfig.cmake")
            message(FATAL_ERROR
                "LLVMConfig.cmake missing:\n"
                "${LLVM_WINDOWS_CMAKE_DIR}"
            )
        endif()

        if(NOT EXISTS "${LLVM_WINDOWS_PREFIX}/lib/libLTO.dll.a")
            message(FATAL_ERROR
                "libLTO.dll.a is still missing after extracting "
                "the LLVM tools package."
            )
        endif()

        if(NOT EXISTS "${LLVM_WINDOWS_PREFIX}/bin/libLTO.dll")
            message(FATAL_ERROR
                "libLTO.dll runtime is missing after extracting "
                "the LLVM libraries package."
            )
        endif()

        message(STATUS "LLVM core, tools and libraries extracted successfully")

        # --------------------------------------------------------
        # Discover LLVM
        # --------------------------------------------------------

        set(LLVM_DIR "${LLVM_WINDOWS_CMAKE_DIR}")

        find_package(
            LLVM 20.1 REQUIRED CONFIG
            PATHS "${LLVM_WINDOWS_CMAKE_DIR}"
            NO_DEFAULT_PATH
        )

    else()

        # --------------------------------------------------------
        # Native Ubuntu LLVM
        # --------------------------------------------------------

        set(LLVM_PACKAGE_VERSION 20.1.8)

        set(LLVM_DIR "/usr/lib/llvm-20/lib/cmake/llvm")

        find_package(
            LLVM 20.1 REQUIRED CONFIG
            PATHS "${LLVM_DIR}"
            NO_DEFAULT_PATH
        )

    endif()

    message(STATUS "LLVM version: ${LLVM_PACKAGE_VERSION}")
    message(STATUS "LLVM config: ${LLVM_DIR}")
    message(STATUS "LLVM includes: ${LLVM_INCLUDE_DIRS}")

    # ============================================================
    # LLVM COMPONENTS
    # ============================================================

    set(LLVM_COMPONENTS
        OrcJIT
        Core
        Support
        X86CodeGen
        X86AsmParser
    )

    set(LLVM_DEBUG_COMPONENTS
        OrcDebugging
        OrcTargetProcess
        JITLink
    )

    llvm_map_components_to_libnames(
        LLVM_LIBS
        ${LLVM_COMPONENTS}
    )

    llvm_map_components_to_libnames(
        LLVM_DEBUG_LIBS
        ${LLVM_DEBUG_COMPONENTS}
    )

    # ============================================================
    # LLVM INCLUDES
    # ============================================================

    target_include_directories(CLANG_IMPL SYSTEM INTERFACE
        ${LLVM_INCLUDE_DIRS}
    )

    # ============================================================
    # LLVM DEFINITIONS
    # ============================================================

    separate_arguments(
        LLVM_DEFINITIONS_LIST
        NATIVE_COMMAND
        "${LLVM_DEFINITIONS}"
    )

    foreach(LLVM_DEF IN LISTS LLVM_DEFINITIONS_LIST)

        string(REGEX REPLACE "^[-/]D" "" LLVM_DEF
            "${LLVM_DEF}"
        )

        if(NOT LLVM_DEF STREQUAL "")
            target_compile_definitions(CLANG_IMPL INTERFACE
                "${LLVM_DEF}"
            )
        endif()

    endforeach()

    # ============================================================
    # LINKING
    # ============================================================

    target_link_libraries(CLANG_IMPL INTERFACE
        ${LLVM_LIBS}
        zstd::libzstd_shared
    )

    # ============================================================
    # DEBUG COMPONENTS
    # ============================================================

    foreach(LLVM_DEBUG_LIB IN LISTS LLVM_DEBUG_LIBS)

        target_link_libraries(CLANG_IMPL INTERFACE
            "$<$<CONFIG:Debug>:${LLVM_DEBUG_LIB}>"
        )

    endforeach()

    # ============================================================
    # ALIAS
    # ============================================================

    add_library(CLANG::CLANG ALIAS CLANG_IMPL)

endif()
