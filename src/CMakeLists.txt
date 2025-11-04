cmake_minimum_required(VERSION 3.16)
project(FIMTrack VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Set up AUTOMOC and some sensible defaults for runtime execution
# When using Qt 6.3, you can replace the code block below with
# qt_standard_project_setup()
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Gui)
find_package(Qt6 OPTIONAL_COMPONENTS PrintSupport Widgets)

qt_add_executable(FIMTrack WIN32 MACOSX_BUNDLE
    Algorithm/Hungarian.cpp Algorithm/Hungarian.hpp
    Calculation/SpineIPAN.cpp Calculation/SpineIPAN.hpp
    Configuration/FIMTrack.hpp
    Configuration/TrackerConfig.cpp Configuration/TrackerConfig.hpp
    Control/Backgroundsubtractor.cpp Control/Backgroundsubtractor.hpp
    Control/Calc.cpp Control/Calc.hpp
    Control/InputGenerator.cpp Control/InputGenerator.hpp
    Control/LarvaeContainer.cpp Control/LarvaeContainer.hpp
    Control/Logger.cpp Control/Logger.hpp
    Control/OutputGenerator.cpp Control/OutputGenerator.hpp
    Control/Preprocessor.cpp Control/Preprocessor.hpp
    Control/QtOpencvCore.cpp Control/QtOpencvCore.hpp
    Control/Tracker.cpp Control/Tracker.hpp
    Control/Undistorter.cpp Control/Undistorter.hpp
    Data/Larva.cpp Data/Larva.hpp
    Data/RawLarva.cpp Data/RawLarva.hpp
    GUI/Arrow.cpp GUI/Arrow.hpp
    GUI/InvertDialog.cpp GUI/InvertDialog.hpp GUI/InvertDialog.ui
    GUI/LOGWindow.cpp GUI/LOGWindow.hpp GUI/LOGWindow.ui
    GUI/Landmark.cpp GUI/Landmark.hpp
    GUI/LandmarkContainer.cpp GUI/LandmarkContainer.hpp
    GUI/LarvaTab.cpp GUI/LarvaTab.hpp GUI/LarvaTab.ui
    GUI/MainGUI.cpp GUI/MainGUI.hpp GUI/MainGUI.ui
    GUI/PlotSettings.cpp GUI/PlotSettings.hpp GUI/PlotSettings.ui
    GUI/PlotWindow.cpp GUI/PlotWindow.hpp
    GUI/PlottingTab.cpp GUI/PlottingTab.hpp GUI/PlottingTab.ui
    GUI/PreferencesDialogWindow.cpp GUI/PreferencesDialogWindow.hpp GUI/PreferencesDialogWindow.ui
    GUI/RegionOfInterest.cpp GUI/RegionOfInterest.hpp
    GUI/RegionOfInterestContainer.cpp GUI/RegionOfInterestContainer.hpp
    GUI/ResultsViewer.cpp GUI/ResultsViewer.hpp GUI/ResultsViewer.ui
    GUI/TrackerGraphicsView.cpp GUI/TrackerGraphicsView.hpp
    GUI/TrackerScene.cpp GUI/TrackerScene.hpp
    GUI/TrackerSceneLarva.cpp GUI/TrackerSceneLarva.hpp
    GUI/TrackerSceneLarvaCircle.cpp GUI/TrackerSceneLarvaCircle.hpp
    GUI/UniteDialog.cpp GUI/UniteDialog.hpp GUI/UniteDialog.ui
    Main/main.cpp
    Utility/FileStorageUtility.cpp Utility/FileStorageUtility.hpp
    Utility/Plotter.cpp Utility/Plotter.hpp
    Utility/qcustomplot.cpp Utility/qcustomplot.h
)
target_link_libraries(FIMTrack PRIVATE
    Qt::Core
    Qt::Gui
)


# Resources:
set(Icons_resource_files
    "GUI/Icons/addRegionOfInterest.png"
    "GUI/Icons/color.png"
    "GUI/Icons/exit.png"
    "GUI/Icons/gnome_list_add.png"
    "GUI/Icons/invert.png"
    "GUI/Icons/landmark.png"
    "GUI/Icons/media-playback-pause.png"
    "GUI/Icons/media-playback-start.png"
    "GUI/Icons/media-seek-backward.png"
    "GUI/Icons/media-seek-forward.png"
    "GUI/Icons/media-skip-backward.png"
    "GUI/Icons/media-skip-forward.png"
    "GUI/Icons/pathfinder.png"
    "GUI/Icons/rect2985.png"
    "GUI/Icons/removeLandmark.png"
    "GUI/Icons/removeRegionOfInterest.png"
    "GUI/Icons/split.png"
    "GUI/Icons/unite.png"
)

qt_add_resources(FIMTrack "Icons"
    PREFIX
        "/ResultViewer/Icons"
    BASE
        "GUI"
    FILES
        ${Icons_resource_files}
)

if((QT_VERSION_MAJOR GREATER 4))
    target_link_libraries(FIMTrack PRIVATE
        Qt::PrintSupport
        Qt::Widgets
    )
endif()

if(MACOS)
    target_include_directories(FIMTrack PRIVATE
        /usr/local/include
    )

    target_link_directories(FIMTrack PRIVATE
        /usr/local/lib
    )

    target_link_libraries(FIMTrack PRIVATE
        opencv_core
        opencv_highgui
        opencv_imgproc
    )

    target_compile_options(FIMTrack
        -Wall
        -stdlib=libc++
    )
endif()

if(UNIX)
    target_include_directories(FIMTrack PRIVATE
        /usr/include
    )

    target_link_libraries(FIMTrack PRIVATE
        opencv_core
        opencv_highgui
        opencv_imgproc
    )

    target_compile_options(FIMTrack
        -Wall
        -Wno-unknown-pragmas
        -pedantic
        -std=c++11
    )
endif()

if(WIN32)
    target_include_directories(FIMTrack PRIVATE
        C:\OpenCV\2.4.11\build\include
    )
endif()

if(CMAKE_BUILD_TYPE STREQUAL Debug AND WIN32)
    target_link_libraries(FIMTrack PRIVATE
        C:\OpenCV\2.4.11\build\x86\vc10\lib\opencv_core2411d.lib
        C:\OpenCV\2.4.11\build\x86\vc10\lib\opencv_highgui2411d.lib
        C:\OpenCV\2.4.11\build\x86\vc10\lib\opencv_imgproc2411d.lib
    )
endif()

if(CMAKE_BUILD_TYPE STREQUAL Release AND WIN32)
    target_link_libraries(FIMTrack PRIVATE
        C:\OpenCV\2.4.11\build\x86\vc10\lib\opencv_core2411.lib
        C:\OpenCV\2.4.11\build\x86\vc10\lib\opencv_highgui2411.lib
        C:\OpenCV\2.4.11\build\x86\vc10\lib\opencv_imgproc2411.lib
    )
endif()

install(TARGETS FIMTrack
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Consider using qt_generate_deploy_app_script() for app deployment if
# the project can use Qt 6.3. In that case rerun qmake2cmake with
# --min-qt-version=6.3.
