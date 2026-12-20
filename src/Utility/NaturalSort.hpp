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

#ifndef NATURALSORT_HPP
#define NATURALSORT_HPP

#include <QString>
#include <QStringList>

#include <algorithm>

/**
 * Sorts file names the way people count: "2.00 s.tif" before "10.00 s.tif".
 * Independent of the system language, unlike QCollator (which ignores its numeric mode
 * in the "C" locale and would then scramble the frames of a recording).
 */
namespace NaturalSort
{
    inline bool isDigit(QChar c) { return c >= '0' && c <= '9'; }
    
    inline bool lessThan(QString const& a, QString const& b)
    {
        int i = 0, j = 0;
        while (i < a.size() && j < b.size())
        {
            if (isDigit(a[i]) && isDigit(b[j]))
            {
                // compare whole numbers: skip leading zeros, then the longer one is larger
                while (i < a.size() && a[i] == '0') ++i;
                while (j < b.size() && b[j] == '0') ++j;
                int const startA = i, startB = j;
                while (i < a.size() && isDigit(a[i])) ++i;
                while (j < b.size() && isDigit(b[j])) ++j;
                if (i - startA != j - startB) return i - startA < j - startB;
                int const c = a.mid(startA, i - startA).compare(b.mid(startB, j - startB));
                if (c != 0) return c < 0;
            }
            else
            {
                QChar const x = a[i].toCaseFolded(), y = b[j].toCaseFolded();
                if (x != y) return x < y;
                ++i;
                ++j;
            }
        }
        if (a.size() - i != b.size() - j) return a.size() - i < b.size() - j;
        return a < b; // same order for names that differ only in case or leading zeros
    }
    
    inline void sort(QStringList& files) { std::sort(files.begin(), files.end(), lessThan); }
}

#endif // NATURALSORT_HPP
