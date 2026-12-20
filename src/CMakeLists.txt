cmake_minimum_required(VERSION 3.20)

# Must be set before project() to take effect
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(FIMTrack LANGUAGES CXX)

# --- Configuration ---
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# --- Dependencies ---
find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets PrintSupport)
find_package(OpenCV REQUIRED)
# OpenCV 5 moved initUndistortRectifyMap from calib3d into imgproc
set(FIMTRACK_OPENCV_LIBS opencv_core opencv_imgproc opencv_imgcodecs)
if(OpenCV_VERSION_MAJOR LESS 5)
    list(APPEND FIMTRACK_OPENCV_LIBS opencv_calib3d)
endif()
message(STATUS "OpenCV ${OpenCV_VERSION}: linking ${FIMTRACK_OPENCV_LIBS}")

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Utility/qcustomplot.cpp")
    message(FATAL_ERROR "QCustomPlot 1.3.2 not found: place qcustomplot.h/.cpp in src/Utility/")
endif()

# --- Sources ---
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    Algorithm/*.cpp
    Calculation/*.cpp
    Configuration/*.cpp
    Control/*.cpp
    Data/*.cpp
    GUI/*.cpp
    Main/*.cpp
    Utility/*.cpp
)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS
    Algorithm/*.hpp
    Calculation/*.hpp
    Configuration/*.hpp
    Control/*.hpp
    Data/*.hpp
    GUI/*.hpp
    Main/*.hpp
    Utility/*.hpp
    Utility/*.h
)

# --- Executable ---
add_executable(FIMTrack
    ${SOURCES}
    ${HEADERS}
    GUI/Icons.qrc
)
target_link_libraries(FIMTrack PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::PrintSupport
    ${FIMTRACK_OPENCV_LIBS}
)
target_include_directories(FIMTrack PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${OpenCV_INCLUDE_DIRS}
)

# --- Install ---
install(TARGETS FIMTrack RUNTIME DESTINATION bin)
