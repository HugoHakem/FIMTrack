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

#ifndef MISSINGIMAGES_HPP
#define MISSINGIMAGES_HPP

#include <algorithm>

#include <QCoreApplication>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>
#include <QVector>

/**
 * Finds gaps in an image sequence from the numbers in the file names ("img_0001.png" or "9.97 s.tif").
 * Images missing at the start or the end can't be noticed this way.
 */
namespace MissingImages
{
    /** Description of the gaps, or an empty text if there are none or the names don't tell. The files must be in order. */
    inline QString warning(QStringList const& files)
    {
        if (files.size() < 3) return QString();
        
        // names must be the same except for one number, with or without decimals
        static QRegularExpression const number("\\d+(?:\\.\\d+)?");
        QVector<QStringList> numbers;
        QString text;
        for (QString const& file : files)
        {
            QString name = QFileInfo(file).completeBaseName();
            QStringList found;
            auto it = number.globalMatch(name);
            while (it.hasNext()) found << it.next().captured();
            name.replace(number, "#");
            if (numbers.isEmpty()) text = name;
            if (name != text || found.size() != (numbers.isEmpty() ? found.size() : numbers[0].size())) return QString();
            numbers << found;
        }
        int counter = -1;
        for (int i = 0; i < numbers[0].size(); ++i)
        {
            bool const varies = std::any_of(numbers.begin(), numbers.end(), [&](QStringList const& n) { return n[i] != numbers[0][i]; });
            if (varies && counter >= 0) return QString(); // such as a date and a time
            if (varies) counter = i;
        }
        if (counter < 0) return QString();
        
        // in units of the last decimal, as times in names are rounded to it
        int const decimals = numbers[0][counter].section('.', 1).size();
        QVector<qint64> values, steps;
        for (QStringList const& n : numbers)
        {
            bool ok;
            if (n[counter].section('.', 1).size() != decimals) return QString();
            values << QString(n[counter]).remove('.').toLongLong(&ok);
            if (!ok) return QString();
            if (values.size() > 1) steps << values.last() - values[values.size() - 2];
        }
        QVector<qint64> sorted = steps;
        std::sort(sorted.begin(), sorted.end());
        qint64 const usual = sorted[(sorted.size() - 1) / 2];
        if (sorted[0] <= 0) return QString();
        
        qint64 missing = 0;
        QStringList gaps;
        for (int i = 0; i < steps.size(); ++i)
        {
            // two rounded times may differ by one unit more than their usual distance
            if (2 * steps[i] <= 3 * usual || (decimals > 0 && steps[i] <= usual + 1)) continue;
            missing += std::max<qint64>(1, (2 * steps[i] + usual) / (2 * usual) - 1);
            gaps << QCoreApplication::translate("MissingImages", "between %1 and %2").arg(QFileInfo(files[i]).fileName(), QFileInfo(files[i + 1]).fileName());
        }
        if (gaps.isEmpty()) return QString();
        int const shown = 5, more = gaps.size() - shown;
        QString const where = QStringList(gaps.mid(0, shown)).join("\n") + (more > 0 ? QCoreApplication::translate("MissingImages", "\nand %1 more gaps").arg(more) : QString());
        return QCoreApplication::translate("MissingImages", "About %1 images seem to be missing:\n%2\nSpeeds and times will be wrong there, as FIMTrack assumes a constant frame rate.").arg(missing).arg(where);
    }
}

#endif // MISSINGIMAGES_HPP
