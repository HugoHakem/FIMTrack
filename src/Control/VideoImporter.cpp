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

#include "Control/VideoImporter.hpp"
#include "Configuration/FIMTrack.hpp"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QTemporaryDir>

#include <cmath>

namespace
{
    /**
     * Video formats whose first plane is the 8 bit brightness. It is used as it was recorded:
     * the usual conversion to RGB stretches the gray values and cuts off the brightest ones.
     */
    bool hasBrightnessPlane(cv::VideoCapture const& video)
    {
        int const format = static_cast<int>(video.get(cv::CAP_PROP_CODEC_PIXEL_FORMAT));
        return format == cv::VideoWriter::fourcc('I', '4', '2', '0') ||
               format == cv::VideoWriter::fourcc('N', 'V', '1', '2') ||
               format == cv::VideoWriter::fourcc('Y', '8', '0', '0');
    }
    
    /**
     * Uncompressed RGB videos usually store their rows from bottom to top. OpenCV 5.1 crashes while
     * converting these, so they are read as plain bytes and unpacked here.
     */
    class BottomUpVideo
    {
    public:
        explicit BottomUpVideo(std::string const& path, cv::VideoCapture const& info)
        {
            if (info.get(cv::CAP_PROP_FOURCC) != 0) return; // 0: uncompressed
            _video.open(path, cv::CAP_FFMPEG, std::vector<int>{cv::CAP_PROP_FORMAT, -1});
            cv::Mat header;
            if (!_video.isOpened() || !_video.read(_next) || _next.empty() ||
                !_video.retrieve(header, static_cast<int>(_video.get(cv::CAP_PROP_CODEC_EXTRADATA_INDEX))) || header.empty()) return;
            std::string const text(reinterpret_cast<char const*>(header.data), header.total() * header.elemSize());
            if (text.find("BottomUp") == std::string::npos) return;
            
            _rows = static_cast<int>(info.get(cv::CAP_PROP_FRAME_HEIGHT));
            _cols = static_cast<int>(info.get(cv::CAP_PROP_FRAME_WIDTH));
            for (int channels : {3, 4})
            {
                if (bytes(_next) == rowBytes(channels) * _rows) _channels = channels;
            }
        }
        
        bool isUsed() const { return _channels > 0; }
        
        bool read(cv::Mat& frame)
        {
            if (_next.empty() || bytes(_next) != rowBytes(_channels) * _rows) return false;
            cv::flip(cv::Mat(_rows, _cols, CV_8UC(_channels), _next.data, rowBytes(_channels)), frame, 0);
            if (!_video.read(_next)) _next.release();
            return true;
        }
        
    private:
        static size_t bytes(cv::Mat const& m) { return m.total() * m.elemSize(); }
        size_t rowBytes(int channels) const { return (static_cast<size_t>(_cols) * channels + 3) / 4 * 4; }
        
        cv::VideoCapture _video;
        cv::Mat          _next;
        int              _rows = 0, _cols = 0, _channels = 0;
    };
    
    QStringList imagesIn(QString const& folder)
    {
        QStringList images;
        for (QString const& name : QDir(folder).entryList({"*.png"}, QDir::Files, QDir::Name))
        {
            images << QDir(folder).filePath(name);
        }
        return images;
    }
}

QString const VideoImporter::fileFormats = "*.avi *.mp4 *.mkv *.mov *.m4v *.mpg *.mpeg *.wmv";

bool VideoImporter::isVideo(QString const& path)
{
    return fileFormats.split(' ').contains("*." + QFileInfo(path).suffix().toLower());
}

VideoImporter::Result VideoImporter::import(QString const& path, std::function<bool(int, int)> progress)
{
    Result result;
    QFileInfo const info(path);
    
    std::string const file = QtOpencvCore::qstr2str(info.absoluteFilePath());
    cv::VideoCapture video(file);
    if (!video.isOpened())
    {
        result.error = QObject::tr("The video cannot be opened: %1").arg(path);
        return result;
    }
    double const fps = video.get(cv::CAP_PROP_FPS);
    result.fps = std::isfinite(fps) && fps > 0 ? fps : 0;
    double const count = video.get(cv::CAP_PROP_FRAME_COUNT);
    int const expected = count > 0 && count < 1e8 ? static_cast<int>(count) : 0;
    
    // use the frames of an earlier import, but never touch a folder with anything else in it
    QString const base = info.dir().filePath(info.completeBaseName() + "_frames");
    QString folder = base;
    for (int i = 2; QFileInfo::exists(folder); ++i)
    {
        QStringList const images = imagesIn(folder);
        if (expected > 0 && images.size() == expected && QFileInfo(images.first()).lastModified() >= info.lastModified())
        {
            result.images = images;
            return result;
        }
        folder = base + "_" + QString::number(i);
    }
    
    // the folder gets its final name once it is complete; until then it is removed on any problem
    QTemporaryDir part(folder + "_XXXXXX.part");
    if (!part.isValid())
    {
        result.error = QObject::tr("No permission to save the video frames in %1").arg(info.absolutePath());
        return result;
    }
    
    bool const direct = hasBrightnessPlane(video) && video.set(cv::CAP_PROP_CONVERT_RGB, 0);
    BottomUpVideo bottomUp(file, video);
    auto const read = [&](cv::Mat& frame) { return bottomUp.isUsed() ? bottomUp.read(frame) : video.read(frame) && !frame.empty(); };
    int frames = 0;
    for (cv::Mat frame, gray; read(frame); )
    {
        if (frame.channels() == 1) gray = frame;
        else cv::cvtColor(frame, gray, frame.channels() == 4 ? cv::COLOR_BGRA2GRAY : cv::COLOR_BGR2GRAY);
        if (!direct && gray.depth() != CV_8U)
        {
            result.error = QObject::tr("Unsupported video format: %1").arg(path);
            return result;
        }
        
        QString const image = part.filePath(QString("%1.png").arg(++frames, 6, 10, QChar('0')));
        bool saved = false;
        try { saved = cv::imwrite(QtOpencvCore::qstr2str(image), gray, {cv::IMWRITE_PNG_COMPRESSION, 1}); }
        catch (cv::Exception const&) {}
        if (!saved)
        {
            result.error = QObject::tr("The video frames cannot be saved. Is the disk full? %1").arg(info.absolutePath());
            return result;
        }
        if (progress && !progress(frames, expected))
        {
            result.error = QObject::tr("Cancelled");
            return result;
        }
    }
    if (frames == 0)
    {
        result.error = QObject::tr("The video contains no readable frames: %1").arg(path);
        return result;
    }
    if (frames < expected)
    {
        result.warning = QObject::tr("Only %1 of %2 frames could be read. The video may be damaged: %3").arg(frames).arg(expected).arg(path);
    }
    
    part.setAutoRemove(false);
    if (!QDir().rename(part.path(), folder))
    {
        part.setAutoRemove(true);
        result.error = QObject::tr("The folder cannot be created: %1").arg(folder);
        return result;
    }
    result.images = imagesIn(folder);
    return result;
}
