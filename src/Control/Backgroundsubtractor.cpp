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
#include "Backgroundsubtractor.hpp"

#include <list>

#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QMutex>

#include "QtOpencvCore.hpp"

namespace
{
/* The last calculated backgrounds, shared by Preview (main thread) and tracking (its own thread) */
struct CachedBackground
{
    QByteArray key;
    cv::Mat    image;
};
std::list<CachedBackground> cache;
QMutex                      cacheMutex;
size_t const                cacheSize = 4;

/* Which images the background is calculated from. The first image is always included. */
std::vector<std::string> imagesForBackground(std::vector<std::string> const& paths)
{
    if (BackgroundSubstraction::bUseDefault)
    {
        return paths;
    }
    std::vector<std::string> used{paths.at(0)};
    size_t const to     = std::min<size_t>(paths.size(), std::max(0, static_cast<int>(BackgroundSubstraction::iToImage)));
    size_t const offset = std::max(1, static_cast<int>(BackgroundSubstraction::iOffset));
    for (size_t i = std::max(0, static_cast<int>(BackgroundSubstraction::iFromImage)); i < to; i += offset)
    {
        used.push_back(paths[i]);
    }
    return used;
}

/* Changes if other images are used, or if one of them is modified */
QByteArray cacheKey(std::vector<std::string> const& used)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    for (std::string const& path : used)
    {
        QFileInfo const file(QtOpencvCore::str2qstr(path));
        hash.addData(file.absoluteFilePath().toUtf8());
        hash.addData(QByteArray(1, '\0') + QByteArray::number(file.size()) + ' ' + QByteArray::number(file.lastModified().toMSecsSinceEpoch()) + '\n');
    }
    return hash.result();
}

cv::Mat cached(QByteArray const& key)
{
    QMutexLocker const lock(&cacheMutex);
    for (CachedBackground const& b : cache)
    {
        if (b.key == key) return b.image;
    }
    return cv::Mat();
}
}

Backgroundsubtractor::Backgroundsubtractor(std::vector<std::string> const& imagePaths, Undistorter const& undist, QObject* parent, Progress const& progress)
    : QObject(parent)
{
    connect(this, SIGNAL(sendLogMessage(QString, LOGLEVEL)), Logger::getInstance(), SLOT(handleLogMessage(QString, LOGLEVEL)));
    
    if (!BackgroundSubstraction::bEnabled)
    {
        this->_backgroundImage = cv::imread(imagePaths.at(0), cv::IMREAD_GRAYSCALE);
        this->_backgroundImage.setTo(0);
        return;
    }
    
    std::vector<std::string> const used = imagesForBackground(imagePaths);
    QByteArray const key = cacheKey(used);
    this->_backgroundImage = cached(key);
    if (this->_backgroundImage.empty())
    {
        this->generateBackgroundImage(used, progress);
        if (this->_backgroundImage.empty())
        {
            return; // cancelled, or no readable image
        }
        QMutexLocker const lock(&cacheMutex);
        cache.push_front({key, this->_backgroundImage});
        if (cache.size() > cacheSize) cache.pop_back();
    }
    else
    {
        emit sendLogMessage(QString("Use the Backgroundimage that is already calculated"), INFO);
    }
    
    if (undist.isReady())
    {
        cv::Mat dst; // a new image: the one in the cache must stay as it is
        undist.getUndistortImage(this->_backgroundImage, dst);
        this->_backgroundImage = dst;
    }
}

bool Backgroundsubtractor::isCalculated(std::vector<std::string> const& imagePaths)
{
    return !BackgroundSubstraction::bEnabled || !cached(cacheKey(imagesForBackground(imagePaths))).empty();
}

void Backgroundsubtractor::substract(cv::Mat const& src, cv::Mat& dst) const
{
    dst = src - this->_backgroundImage;
}

void Backgroundsubtractor::subtractViaThresh(cv::Mat const& src, int const gThresh, cv::Mat& dst) const
{
    /*
     * Alternative implementation of subtract:
     * Since the background image is B(x,y) = min_{t=1,...,T} I(x,y,t), all pixel in
     * src get a bit darker (src(x,y,t) - B(x,y) < src(x,y,t)). Thus the threshold is
     * applied to the result of the subtraction and all pixel above the threshold are
     * used for further calculations:
     * dst(x,y,t) = src(x,y,t)  if src(x,y,t) - B(x,y) > gThresh     or
     *              0           otherwise
     */
    src.copyTo(dst);
    
    for (int row = 0; row < src.rows; ++row)
    {
        for (int col = 0; col < src.cols; ++col)
        {
            if (abs(src.at<uchar>(row, col) - this->_backgroundImage.at<uchar>(row, col)) <= abs(gThresh - this->_backgroundImage.at<uchar>(row, col)))
            {
                dst.at<uchar>(row, col) = 0;
            }
        }
    }
}

void Backgroundsubtractor::generateBackgroundImage(std::vector<std::string> const& paths, Progress const& progress)
{
    emit sendLogMessage(QString("Start calculating Backgroundimage from %1 images").arg(paths.size()), INFO);
    
    // images are read in parallel, in blocks to limit the memory
    cv::Mat background;
    int const total = static_cast<int>(paths.size()), block = 2 * std::max(1, cv::getNumThreads());
    for (int start = 0; start < total; start += block)
    {
        if (progress && !progress(start, total))
        {
            return;
        }
        std::vector<cv::Mat> images(std::min(block, total - start));
        cv::parallel_for_(cv::Range(0, static_cast<int>(images.size())), [&](cv::Range const& range) {
            for (int i = range.start; i < range.end; ++i)
            {
                images[i] = cv::imread(paths[start + i], cv::IMREAD_GRAYSCALE);
            }
        });
        if (start == 0)
        {
            if (images[0].empty()) return;
            background = images[0].clone();
        }
        for (cv::Mat const& image : images)
        {
            if (!image.empty()) cv::min(background, image, background);
        }
    }
    this->_backgroundImage = background;
    emit sendLogMessage(QString("Calculation of the Backgroundimage Done"), INFO);
}
