cmake_minimum_required(VERSION 3.20)

# Must be set before project() to take effect
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
endif()

project(FIMTrack VERSION 2.2.0 LANGUAGES CXX)

# --- Configuration ---
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX) # M_PI; no min/max macros
    add_compile_options(/utf-8)
endif()

# --- Dependencies ---
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core) # Qt 6, or Qt 5.15 where that is all there is
set(QT "Qt${QT_VERSION_MAJOR}")
find_package(${QT} REQUIRED COMPONENTS Core Gui Widgets PrintSupport)
find_package(OpenCV REQUIRED)
# OpenCV 5 moved initUndistortRectifyMap from calib3d into imgproc
set(FIMTRACK_OPENCV_LIBS opencv_core opencv_imgproc opencv_imgcodecs opencv_videoio)
if(OpenCV_VERSION_MAJOR LESS 5)
    list(APPEND FIMTRACK_OPENCV_LIBS opencv_calib3d)
endif()
# OpenCV 5.0 has the contour functions in a geometry library of their own
if(TARGET opencv_geometry)
    list(APPEND FIMTRACK_OPENCV_LIBS opencv_geometry)
endif()
message(STATUS "OpenCV ${OpenCV_VERSION}: linking ${FIMTRACK_OPENCV_LIBS}")

# QCustomPlot 2.1.1: use the copy in src/Utility/ if there is one, otherwise download it
set(QCUSTOMPLOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Utility")
set(QCUSTOMPLOT_SOURCES)
if(NOT EXISTS "${QCUSTOMPLOT_DIR}/qcustomplot.cpp")
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    FetchContent_Declare(qcustomplot
        URL https://www.qcustomplot.com/release/2.1.1/QCustomPlot-source.tar.gz
        URL_HASH SHA256=5e2d22dec779db8f01f357cbdb25e54fbcf971adaee75eae8d7ad2444487182f
    )
    FetchContent_MakeAvailable(qcustomplot)
    set(QCUSTOMPLOT_DIR "${qcustomplot_SOURCE_DIR}")
    set(QCUSTOMPLOT_SOURCES "${QCUSTOMPLOT_DIR}/qcustomplot.cpp" "${QCUSTOMPLOT_DIR}/qcustomplot.h")
endif()

# warnings about code that is not ours
set_source_files_properties("${QCUSTOMPLOT_DIR}/qcustomplot.cpp" PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>")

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
add_compile_definitions(FIMTRACK_VERSION="${PROJECT_VERSION}")
add_executable(FIMTrack
    ${SOURCES}
    ${HEADERS}
    ${QCUSTOMPLOT_SOURCES}
    GUI/Icons.qrc
    GUI/AppIcon.qrc
)
if(WIN32)
    # icon of the .exe file, and no console window behind the GUI
    enable_language(RC)
    target_sources(FIMTrack PRIVATE ../packaging/windows/fimtrack.rc ../packaging/windows/fimtrack.manifest)
    set_target_properties(FIMTrack PROPERTIES WIN32_EXECUTABLE ON)
endif()
target_link_libraries(FIMTrack PRIVATE
    ${QT}::Core
    ${QT}::Gui
    ${QT}::Widgets
    ${QT}::PrintSupport
    ${FIMTRACK_OPENCV_LIBS}
)
target_include_directories(FIMTrack PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${QCUSTOMPLOT_DIR}
    ${OpenCV_INCLUDE_DIRS}
)

# --- Install ---
install(TARGETS FIMTrack RUNTIME DESTINATION bin)

# --- Tests ---
option(FIMTRACK_BUILD_TESTS "Build the automated GUI test" OFF)
if(FIMTRACK_BUILD_TESTS)
    enable_testing()
    find_package(${QT} REQUIRED COMPONENTS Test)
    set(TEST_SOURCES ${SOURCES})
    list(FILTER TEST_SOURCES EXCLUDE REGEX "Main/main\\.cpp$")
    add_executable(gui_test ../tests/gui_test.cpp ${TEST_SOURCES} ${HEADERS} ${QCUSTOMPLOT_SOURCES} GUI/Icons.qrc GUI/AppIcon.qrc)
    set_target_properties(gui_test PROPERTIES AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/GUI")
    target_link_libraries(gui_test PRIVATE ${QT}::Widgets ${QT}::PrintSupport ${QT}::Test ${FIMTRACK_OPENCV_LIBS})
    target_include_directories(gui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${QCUSTOMPLOT_DIR} ${OpenCV_INCLUDE_DIRS})
    add_test(NAME gui COMMAND gui_test)
    set_tests_properties(gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)
endif()
