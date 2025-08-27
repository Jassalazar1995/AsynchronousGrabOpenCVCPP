cmake_minimum_required(VERSION 3.10)
project(VimbaXWebRTCServer)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(OpenCV REQUIRED)
find_package(PkgConfig REQUIRED)

# Find additional libraries for WebRTC
pkg_check_modules(JSONCPP jsoncpp)

# VimbaX paths (adjust if needed)
set(VIMBAX_ROOT "/opt/VimbaX_2025-2")
set(VIMBAX_INCLUDE_DIR "${VIMBAX_ROOT}/api/include")
set(VIMBAX_LIB_DIR "${VIMBAX_ROOT}/api/lib")

# Include directories
include_directories(${OpenCV_INCLUDE_DIRS})
include_directories(${VIMBAX_INCLUDE_DIR})

# Add executable
add_executable(VimbaXWebRTCServer main.cpp)

# Link libraries
target_link_libraries(VimbaXWebRTCServer 
    ${OpenCV_LIBS}
    ${VIMBAX_LIB_DIR}/libVmbC.so
    ${VIMBAX_LIB_DIR}/libVmbCPP.so
    ${JSONCPP_LIBRARIES}
    pthread
)

# Add compile flags
target_compile_options(VimbaXWebRTCServer PRIVATE ${JSONCPP_CFLAGS_OTHER})

# Add runtime library path
set_target_properties(VimbaXWebRTCServer PROPERTIES
    INSTALL_RPATH "${VIMBAX_LIB_DIR}"
    BUILD_WITH_INSTALL_RPATH TRUE
)