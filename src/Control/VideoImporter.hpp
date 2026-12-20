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

#ifndef VIDEOIMPORTER_HPP
#define VIDEOIMPORTER_HPP

#include <QString>
#include <QStringList>

#include <functional>

/**
 * Turns a video into the images FIMTrack works with: all frames are saved as grayscale PNG files
 * in the folder "<video name>_frames" next to the video. The Results Viewer uses the same images.
 */
namespace VideoImporter
{
    struct Result
    {
        QStringList images;     ///< paths of all frames in order; empty if something went wrong
        double      fps = 0;    ///< frames per second of the recording; 0 if unknown
        QString     error;      ///< why there are no images
        QString     warning;    ///< e.g. the video has fewer frames than it should
    };
    
    /// file name filter for open dialogs, e.g. "*.avi *.mp4"
    extern QString const fileFormats;
    
    bool isVideo(QString const& path);
    
    /**
     * @param progress is called with the number of finished frames and the expected total (0 if
     * unknown); return false to cancel.
     */
    Result import(QString const& video, std::function<bool(int, int)> progress = nullptr);
}

#endif // VIDEOIMPORTER_HPP
