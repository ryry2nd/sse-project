diff --git a/src/engine/CMakeLists.txt b/src/engine/CMakeLists.txt
index 7ebdf2d..1ebb749 100644
--- a/src/engine/CMakeLists.txt
+++ b/src/engine/CMakeLists.txt
@@ -1,16 +1,27 @@
-#Rendering Section
+include(${CMAKE_SOURCE_DIR}/cmake/helper.cmake)
+
+# Rendering Section
 file(GLOB rendering_SOURCES "Rendering/*.cpp")
 
 add_library(RenderingBase SHARED ${rendering_SOURCES})
+disable_mingw_lto(RenderingBase)
+
 target_include_directories(RenderingBase PUBLIC
 	${CMAKE_BINARY_DIR}/include/Rendering
 )
+
 set_target_properties(RenderingBase PROPERTIES
-	RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}/lib"
+    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}/lib"
+    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}/lib"
 )
 
-target_link_libraries(RenderingBase PRIVATE PUBLIC SDL3::SDL3 glm::glm spdlog::spdlog stb::stb OBJ::OBJ)
-
+target_link_libraries(RenderingBase PRIVATE PUBLIC
+	SDL3::SDL3
+	glm::glm
+	spdlog::spdlog
+	stb::stb
+	OBJ::OBJ
+)
 
 if(USE_OPENGL)
 	add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/Rendering/apis/opengl")
@@ -20,56 +31,89 @@ if(USE_VULKAN)
 	add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/Rendering/apis/vulkan")
 endif()
 
+
 # Scripting Section
 file(GLOB scriptingJIT_SOURCES "Scripting/JIT/*.cpp")
 file(GLOB scripting_SOURCES "Scripting/*.cpp")
 
-add_library(Scripting SHARED ${scriptingJIT_SOURCES} ${scripting_SOURCES})
+add_library(Scripting SHARED
+	${scriptingJIT_SOURCES}
+	${scripting_SOURCES}
+)
+
+disable_mingw_lto(Scripting)
+
+if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
+	set_property(TARGET Scripting PROPERTY
+		INTERPROCEDURAL_OPTIMIZATION FALSE
+	)
+
+	target_compile_options(Scripting PRIVATE
+		-fno-lto
+	)
+
+	target_link_options(Scripting PRIVATE
+		-fno-lto
+	)
+endif()
 
 set_target_properties(Scripting PROPERTIES
 	RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}/lib"
 )
 
-target_link_libraries(Scripting PRIVATE RenderingBase PUBLIC spdlog::spdlog)
-
-target_link_options(Scripting PRIVATE
-    "-Wl,--exclude-libs,ALL"
+target_link_libraries(Scripting PRIVATE
+	RenderingBase
+	PUBLIC spdlog::spdlog
 )
 
-if (SSE_MINIMAL)
-target_compile_definitions(Scripting PRIVATE MINIMAL)
-add_custom_command(
-	TARGET Scripting POST_BUILD
-	COMMAND ${CMAKE_STRIP} $<TARGET_FILE:Scripting>
-	COMMENT "---- Stripping JIT ----"
-)
+if(UNIX AND NOT APPLE)
+	target_link_options(Scripting PRIVATE
+		"LINKER:--exclude-libs,ALL"
+	)
+endif()
+
+if(SSE_MINIMAL)
+	target_compile_definitions(Scripting PRIVATE MINIMAL)
+
+	add_custom_command(
+		TARGET Scripting POST_BUILD
+		COMMAND ${CMAKE_STRIP} $<TARGET_FILE:Scripting>
+		COMMENT "---- Stripping JIT ----"
+	)
 else()
-target_link_libraries(Scripting PRIVATE CLANG::CLANG)
+	target_link_libraries(Scripting PRIVATE CLANG::CLANG)
 endif()
 
 
-if(CMAKE_BUILD_TYPE STREQUAL "Debug")
+# Debug Sanitizers
 function(enable_debug_sanitizers target)
-    target_compile_options(${target} PRIVATE
-        -fsanitize=address
-        -fno-omit-frame-pointer
-    )
-
-    target_link_options(${target} PRIVATE
-        -fsanitize=address
-    )
+	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
+		target_compile_options(${target} PRIVATE
+			-fno-omit-frame-pointer
+		)
+
+		if(NOT WIN32)
+			target_compile_options(${target} PRIVATE
+				-fsanitize=address
+			)
+
+			target_link_options(${target} PRIVATE
+				-fsanitize=address
+			)
+		endif()
+	endif()
 endfunction()
 
-# Apply to all relevant targets
+# Apply to relevant targets
 foreach(target IN ITEMS
-    Scripting
-    RenderingBase
+	Scripting
+	RenderingBase
 )
-    enable_debug_sanitizers(${target})
+	enable_debug_sanitizers(${target})
 endforeach()
-endif()
 
-if(CMAKE_BUILD_TYPE STREQUAL "Debug")
-target_link_libraries(RenderingBase PUBLIC TracyClient)
-target_link_libraries(Scripting PUBLIC TracyClient)
-endif()
+# Tracy
+if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT WIN32)
+	target_link_libraries(RenderingBase PUBLIC TracyClient)
+	target_link_libraries(Scripting PUBLIC TracyClient)
+endif()
\ No newline at end of file
