include(${CMAKE_SOURCE_DIR}/cmake/helper.cmake)


file(GLOB GL_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

add_library(RenderingOpenGL SHARED ${GL_SOURCES})

disable_mingw_lto(RenderingOpenGL)

set_target_properties(RenderingOpenGL PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}/Rendering"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}/Rendering"
    ARCHIVE_OUTPUT_DIRECTORY "${INTERMEDIATE_DIRECTORY}/Rendering"
)
foreach(CONFIG DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set_target_properties(RenderingOpenGL PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${CONFIG} "${OUTPUT_DIRECTORY}/Rendering"
        LIBRARY_OUTPUT_DIRECTORY_${CONFIG} "${OUTPUT_DIRECTORY}/Rendering"
        ARCHIVE_OUTPUT_DIRECTORY_${CONFIG} "${INTERMEDIATE_DIRECTORY}/Rendering"
    )
endforeach()

target_link_libraries(RenderingOpenGL PRIVATE
    RenderingBase
    SDL3::SDL3
    glm::glm
    OPENGL::OPENGL
    spdlog::spdlog
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT WIN32)
    target_link_libraries(RenderingOpenGL PUBLIC TracyClient)
endif()
