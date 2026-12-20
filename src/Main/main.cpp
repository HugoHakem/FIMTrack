/*****************************************************************************
 * Copyright (c) 2011-2016 The FIMTrack Team as listed in CREDITS.txt        *
 * http://fim.uni-muenster.de                                             	 *
 *                                                                           *
 * This file is part of FIMTrack.                                            *
 * FIMTrack is available under multiple licenses.                            *
 * The different licenses are subject to terms and condition as provided     *
 * in the files specifying the license. See "LICENSE.txt" for details        *
 *                                                                           *
 *****************************************************************************
 *                                                                           *
 * FIMTrack is free software: you can redistribute it and/or modify          *
 * it under the terms of the GNU General Public License as published by      *
 * the Free Software Foundation, either version 3 of the License, or         *
 * (at your option) any later version. See "LICENSE-gpl.txt" for details.    *
 *                                                                           *
 * FIMTrack is distributed in the hope that it will be useful,               *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of            *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the              *
 * GNU General Public License for more details.                              *
 *                                                                           *
 *****************************************************************************
 *                                                                           *
 * For non-commercial academic use see the license specified in the file     *
 * "LICENSE-academic.txt".                                                   *
 *                                                                           *
 *****************************************************************************
 *                                                                           *
 * If you are interested in other licensing models, including a commercial-  *
 * license, please contact the author at fim@uni-muenster.de      			 *
 *                                                                           *
 *****************************************************************************/

#include "GUI/MainGUI.hpp"
#include "Control/Tracker.hpp"
#include "Control/Undistorter.hpp"
#include "Configuration/TrackerConfig.hpp"
#include "Control/VideoImporter.hpp"
#include "Utility/MissingImages.hpp"
#include <opencv2/core/utils/logger.hpp>
#include "Utility/NaturalSort.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>

#include <algorithm>
#include <cstring>
#include <iostream>

namespace
{

/**
 * Tracks one folder of images or one video without opening a window ("FIMTrack --track <folder or video>").
 * Uses the same Tracker as the GUI; results go to the folder output_<date>_<time> next to the images.
 */
int track(QCommandLineParser const& args)
{
    QString folder = args.value("track"), fps = args.value("fps");
    if (QFileInfo(folder).isFile())
    {
        std::cout << "Reading the video " << folder.toStdString() << std::endl;
        VideoImporter::Result const video = VideoImporter::import(folder);
        if (video.images.isEmpty())
        {
            std::cerr << video.error.toStdString() << std::endl;
            return 1;
        }
        if (!video.warning.isEmpty()) std::cerr << "WARNING: " << video.warning.toStdString() << std::endl;
        folder = QFileInfo(video.images.first()).path();
        if (!args.isSet("fps") && video.fps > 0) fps = QString::number(video.fps, 'g', 10);
    }
    
    QDir const dir(folder);
    QStringList files = dir.entryList({"*.tif", "*.tiff", "*.png", "*.jpg", "*.jpeg", "*.bmp"}, QDir::Files);
    if (files.isEmpty())
    {
        std::cerr << "No images found in " << folder.toStdString() << std::endl;
        return 1;
    }
    
    // natural ordering, as in the GUI ("2.00 s.tif" before "10.00 s.tif")
    NaturalSort::sort(files);
    QString const missing = MissingImages::warning(files);
    if (!missing.isEmpty()) std::cerr << "WARNING: " << missing.toStdString() << std::endl;
    
    std::vector<std::string> paths;
    for (QString const& file : files)
    {
        paths.push_back(QtOpencvCore::qstr2str(dir.absoluteFilePath(file)));
    }
    
    bool ok[4];
    GeneralParameters::iGrayThreshold = args.value("gray").toInt(&ok[0]);
    GeneralParameters::iMinLarvaeArea = args.value("min-area").toInt(&ok[1]);
    GeneralParameters::iMaxLarvaeArea = args.value("max-area").toInt(&ok[2]);
    CameraParameter::dFPS             = fps.toDouble(&ok[3]);
    if (!std::all_of(ok, ok + 4, [](bool b) { return b; }) || CameraParameter::dFPS <= 0)
    {
        std::cerr << "--gray, --min-area, --max-area and --fps need numeric values" << std::endl;
        return 1;
    }
    GeneralParameters::bShowTrackingProgress = false;
    BackgroundSubstraction::bEnabled = !args.isSet("no-background");
    
    std::cout << "Tracking " << paths.size() << " images at " << CameraParameter::dFPS << " fps" << std::endl;
    Tracker tracker;
    tracker.startTrackingSlot({paths}, false, Undistorter(), nullptr);
    std::cout << "Done" << std::endl;
    return 0;
}

}

int main(int argc, char *argv[])
{    
    bool const headless = std::any_of(argv + 1, argv + argc, [](char const* a) {
        return std::strncmp(a, "--track", 7) == 0 || std::strcmp(a, "--help") == 0 || std::strcmp(a, "--version") == 0;
    });
    if (headless && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
    {
        qputenv("QT_QPA_PLATFORM", "offscreen"); // also works on machines without a display
    }
    
    QApplication a(argc, argv);
    a.addLibraryPath(QCoreApplication::applicationDirPath ()+"/plugins");
    QApplication::setApplicationName("FIMTrack");
    QApplication::setApplicationVersion(FIMTRACK_VERSION);
    QApplication::setWindowIcon(QIcon(":/app/fimtrack.png"));
    
    if (headless)
    {
        QCommandLineParser args;
        args.setApplicationDescription("Larval tracking for FIM images. Without options, the graphical interface opens.");
        args.addHelpOption();
        args.addVersionOption();
        args.addOptions({
            {"track",         "Track all images of a folder, or a video, without opening a window.", "folder or video"},
            {"gray",          "Gray threshold (default 40).", "value", "40"},
            {"min-area",      "Minimum larva area in pixels (default 200).", "pixels", "200"},
            {"max-area",      "Maximum larva area in pixels (default 500).", "pixels", "500"},
            {"fps",           "Frames per second of the recording (default: that of the video, 10 for images).", "value", "10"},
            {"no-background", "Skip background subtraction, for images that are already corrected."}
        });
        args.process(a);
        cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_ERROR); // TIFF files of ImageJ cause a warning per image
        return track(args);
    }
    
    MainGUI w;
    w.show();
    
    return a.exec();
}
