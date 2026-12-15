######## Configure the file with build properties ########

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/BuildConfig.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/BuildConfig.cpp")

add_library(BuildConfig STATIC
    BuildConfig.h
    ${CMAKE_CURRENT_BINARY_DIR}/BuildConfig.cpp
)

# This generated source can contain API credentials. Keep its object file
# out of shared compiler caches, including on trusted Actions builds.
if(DEFINED ENV{GITHUB_ACTIONS})
    set_property(TARGET BuildConfig PROPERTY CXX_COMPILER_LAUNCHER "")
endif()

target_link_libraries(BuildConfig Qt${QT_VERSION_MAJOR}::Core)
target_include_directories(BuildConfig PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
