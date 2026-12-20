include(${CMAKE_SOURCE_DIR}/cmake/helper.cmake)

# Rendering Section
file(GLOB rendering_SOURCES "Rendering/*.cpp")

add_library(RenderingBase SHARED ${rendering_SOURCES})
disable_mingw_lto(RenderingBase)

target_include_directories(RenderingBase PUBLIC
	${CMAKE_BINARY_DIR}/include/Rendering
)

set_target_properties(RenderingBase PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
	LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
	ARCHIVE_OUTPUT_DIRECTORY "${INTERMEDIATE_DIRECTORY}"
)

target_link_libraries(RenderingBase PRIVATE
	SDL3::SDL3
	glm::glm
	spdlog::spdlog
	stb::stb
	OBJ::OBJ
)

if(WIN32)
set_target_properties(RenderingBase PROPERTIES
	WINDOWS_EXPORT_ALL_SYMBOLS ON
)
endif()

if(USE_OPENGL)
	add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/Rendering/apis/opengl")
endif()

if(USE_VULKAN)
	add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/Rendering/apis/vulkan")
endif()


# Scripting Section
file(GLOB scriptingJIT_SOURCES "Scripting/JIT/*.cpp")
file(GLOB scripting_SOURCES "Scripting/*.cpp")

add_library(Scripting SHARED
	${scriptingJIT_SOURCES}
	${scripting_SOURCES}
)

disable_mingw_lto(Scripting)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	set_property(TARGET Scripting PROPERTY
		INTERPROCEDURAL_OPTIMIZATION FALSE
	)

	target_compile_options(Scripting PRIVATE
		-fno-lto
	)

	target_link_options(Scripting PRIVATE
		-fno-lto
	)
endif()

set_target_properties(Scripting PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
	LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
	ARCHIVE_OUTPUT_DIRECTORY "${INTERMEDIATE_DIRECTORY}"
)

target_link_libraries(Scripting PRIVATE
	spdlog::spdlog glm::glm RenderingBase SDL3::SDL3 spdlog::spdlog
)

if(UNIX AND NOT APPLE)
	target_link_options(Scripting PRIVATE
		"LINKER:--exclude-libs,ALL"
	)
endif()

if(SSE_MINIMAL OR DISABLE_LLVM)
	target_compile_definitions(Scripting PRIVATE DISABLE_LLVM)

	add_custom_command(
		TARGET Scripting POST_BUILD
		COMMAND ${CMAKE_STRIP} $<TARGET_FILE:Scripting>
		COMMENT "---- Stripping JIT ----"
	)
else()
	target_link_libraries(Scripting PRIVATE CLANG::CLANG)
endif()

if(WIN32)
	set_target_properties(Scripting PROPERTIES
		WINDOWS_EXPORT_ALL_SYMBOLS ON
	)
	target_link_options(Scripting PRIVATE
		"LINKER:--export-all-symbols"
	)
endif()


# Debug Sanitizers
function(enable_debug_sanitizers target)
	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
		target_compile_options(${target} PRIVATE
			-fno-omit-frame-pointer
		)

		if(NOT WIN32)
			target_compile_options(${target} PRIVATE
				-fsanitize=address
			)

			target_link_options(${target} PRIVATE
				-fsanitize=address
			)
		endif()
	endif()
endfunction()

add_library(gameLoop SHARED "${CMAKE_CURRENT_SOURCE_DIR}/gameLoop.cpp")
set_target_properties(gameLoop PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
	LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
	ARCHIVE_OUTPUT_DIRECTORY "${INTERMEDIATE_DIRECTORY}"
)

target_link_libraries(gameLoop PRIVATE Scripting spdlog::spdlog)

# Apply to relevant targets
foreach(target IN ITEMS
	Scripting
	RenderingBase
	gameLoop
)
	enable_debug_sanitizers(${target})
endforeach()

# Tracy
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT WIN32)
	target_link_libraries(RenderingBase PUBLIC TracyClient)
	target_link_libraries(Scripting PUBLIC TracyClient)
endif()
