# Build only the libraries linked by the universal Release package.
include("${CMAKE_CURRENT_LIST_DIR}/universal-osx.cmake")
set(VCPKG_BUILD_TYPE release)
