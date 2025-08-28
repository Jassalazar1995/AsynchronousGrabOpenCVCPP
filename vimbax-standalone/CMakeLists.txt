cmake_minimum_required(VERSION 3.10)
project(VimbaXStandaloneApp)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(OpenCV REQUIRED)
find_package(PkgConfig REQUIRED)

# VimbaX paths
set(VIMBAX_ROOT "/opt/VimbaX_2025-2")
set(VIMBAX_INCLUDE_DIR "${VIMBAX_ROOT}/api/include")
set(VIMBAX_LIB_DIR "${VIMBAX_ROOT}/api/lib")

# Include directories
include_directories(${OpenCV_INCLUDE_DIRS})
include_directories(${VIMBAX_INCLUDE_DIR})

# Add executable
add_executable(VimbaXStandaloneApp main.cpp)

# Link libraries
target_link_libraries(VimbaXStandaloneApp 
    ${OpenCV_LIBS}
    ${VIMBAX_LIB_DIR}/libVmbC.so
    ${VIMBAX_LIB_DIR}/libVmbCPP.so
    pthread
)

# Add runtime library path
set_target_properties(VimbaXStandaloneApp PROPERTIES
    INSTALL_RPATH "${VIMBAX_LIB_DIR}"
    BUILD_WITH_INSTALL_RPATH TRUE
)

# Install Crow web framework (header-only)
find_path(CROW_INCLUDE_DIR crow.h
    HINTS /usr/include /usr/local/include
    PATH_SUFFIXES crow
)

if(NOT CROW_INCLUDE_DIR)
    message(STATUS "Crow not found, downloading...")
    file(DOWNLOAD 
        https://raw.githubusercontent.com/CrowCpp/Crow/master/include/crow.h
        ${CMAKE_BINARY_DIR}/crow.h
    )
    target_include_directories(VimbaXStandaloneApp PRIVATE ${CMAKE_BINARY_DIR})
else()
    target_include_directories(VimbaXStandaloneApp PRIVATE ${CROW_INCLUDE_DIR})
endif()

message(STATUS "Building VimbaX Standalone Application")
message(STATUS "OpenCV version: ${OpenCV_VERSION}")
message(STATUS "VimbaX path: ${VIMBAX_ROOT}")