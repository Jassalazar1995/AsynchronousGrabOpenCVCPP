cmake_minimum_required(VERSION 3.10)
project(VimbaXOpenCVCapture)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(OpenCV REQUIRED)
find_package(PkgConfig REQUIRED)

# VimbaX paths (adjust if needed)
set(VIMBAX_ROOT "/opt/VimbaX_2025-2")
set(VIMBAX_INCLUDE_DIR "${VIMBAX_ROOT}/api/include")
set(VIMBAX_LIB_DIR "${VIMBAX_ROOT}/api/lib")

# Check if VimbaX directories exist
if(NOT EXISTS ${VIMBAX_INCLUDE_DIR})
    message(FATAL_ERROR "VimbaX include directory not found: ${VIMBAX_INCLUDE_DIR}")
endif()

if(NOT EXISTS ${VIMBAX_LIB_DIR})
    message(FATAL_ERROR "VimbaX library directory not found: ${VIMBAX_LIB_DIR}")
endif()

# Include directories
include_directories(${OpenCV_INCLUDE_DIRS})
include_directories(${VIMBAX_INCLUDE_DIR})

# Add executable
add_executable(VimbaXCapture main.cpp)

# Link libraries
target_link_libraries(VimbaXCapture 
    ${OpenCV_LIBS}
    ${VIMBAX_LIB_DIR}/libVmbC.so
    ${VIMBAX_LIB_DIR}/libVmbCPP.so
)

# Add runtime library path
set_target_properties(VimbaXCapture PROPERTIES
    INSTALL_RPATH "${VIMBAX_LIB_DIR}"
    BUILD_WITH_INSTALL_RPATH TRUE
)

# Print some information
message(STATUS "OpenCV version: ${OpenCV_VERSION}")
message(STATUS "OpenCV include dirs: ${OpenCV_INCLUDE_DIRS}")
message(STATUS "OpenCV libraries: ${OpenCV_LIBS}")
message(STATUS "VimbaX include dir: ${VIMBAX_INCLUDE_DIR}")
message(STATUS "VimbaX library dir: ${VIMBAX_LIB_DIR}")