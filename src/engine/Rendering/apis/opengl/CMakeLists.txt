include(${CMAKE_SOURCE_DIR}/cmake/helper.cmake)


file(GLOB GL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_library(RenderingOpenGL SHARED ${GL_SOURCES})
disable_mingw_lto(RenderingOpenGL)
set_target_properties(RenderingOpenGL PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/Rendering)
target_link_libraries(RenderingOpenGL PRIVATE RenderingBase)
target_link_libraries(RenderingOpenGL PRIVATE SDL3::SDL3 glm::glm OPENGL::OPENGL spdlog::spdlog)
set_target_properties(RenderingOpenGL PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}/lib/rendering"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}/lib/rendering"
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT WIN32)
target_link_libraries(RenderingOpenGL PUBLIC TracyClient)
endif()
