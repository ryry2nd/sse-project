set(GENERATE_EXE OFF PARENT_SCOPE)
set(MAKE_SO OFF PARENT_SCOPE)

include(FetchContent)

FetchContent_Declare(
    boost-config
    GIT_REPOSITORY https://github.com/boostorg/config.git
    GIT_TAG boost-1.91.0
)

FetchContent_Declare(
    multiprecision
    GIT_REPOSITORY https://github.com/boostorg/multiprecision.git
    GIT_TAG boost-1.91.0
)

FetchContent_MakeAvailable(
    boost-config
    multiprecision
)

# Declare Boost.Config as a dependency of Multiprecision itself.
target_link_libraries(
    boost_multiprecision
    INTERFACE
        Boost::config
)

set(MODULE_LINK_LIBRARIES
    Boost::multiprecision
    PARENT_SCOPE
)