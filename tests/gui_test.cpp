/*
 * Clicks through FIMTrack without a display: tracks synthetic larvae, then loads,
 * edits, plots and saves them in the Results Viewer.
 * Build with -DFIMTRACK_BUILD_TESTS=ON, run with "ctest" (or QT_QPA_PLATFORM=offscreen).
 */
#include "Configuration/TrackerConfig.hpp"
#include "Control/Tracker.hpp"
#include "Control/VideoImporter.hpp"
#include "GUI/MainGUI.hpp"
#include "GUI/ResultsViewer.hpp"
#include "GUI/TrackerScene.hpp"
#include "Utility/MissingImages.hpp"
#include "Utility/NaturalSort.hpp"

#include <opencv2/videoio.hpp>

#include <QtTest>
#include <QtWidgets>

#include <cmath>
#include <functional>

using Column = QVector<double>;                     // one value per frame, NaN if empty
using Table  = QMap<int, QMap<QString, Column>>;    // larva ID -> parameter -> values

int const FRAMES = 60;

static Table readTable(QString const& path)
{
    Table table;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return table;
    QStringList const larvae = QString(f.readLine()).trimmed().split(',');
    QRegularExpression const index("(.*)\\((\\d+)\\)");
    while (!f.atEnd())
    {
        QStringList const cells = QString(f.readLine()).trimmed().split(',');
        auto const row = index.match(cells[0]);
        for (int i = 1; i < cells.size() && i < larvae.size(); ++i)
        {
            if (larvae[i].isEmpty()) continue;
            Column& c = table[index.match(larvae[i]).captured(2).toInt()][row.captured(1)];
            if (c.isEmpty()) c.fill(qQNaN(), FRAMES);
            c[row.captured(2).toInt()] = cells[i].isEmpty() ? qQNaN() : cells[i].toDouble();
        }
    }
    return table;
}

/* Velocity must match the tail movement of the same larva over one second */
static int wrongVelocities(QMap<QString, Column> const& larva)
{
    int wrong = 0, window = cvRound(CameraParameter::dFPS);
    for (int t = window; t < FRAMES; ++t)
    {
        bool continuous = true;
        for (int i = t - window; i <= t; ++i) continuous &= !std::isnan(larva["tail_x"][i]);
        if (!continuous) continue;
        double const d = std::hypot(larva["tail_x"][t] - larva["tail_x"][t - window], larva["tail_y"][t] - larva["tail_y"][t - window]);
        wrong += std::abs(larva["velocity"][t] - d / window) > 1e-3;
    }
    return wrong;
}

class GuiTest : public QObject
{
    Q_OBJECT
    
    QTemporaryDir _dir;
    QStringList   _images;
    QString       _yml;
    QTimer        _clicker;         // answers the modal dialogs
    QList<QStringList> _files;      // queued answers for file dialogs
    QStringList   _texts;           // queued answers for text dialogs
    QStringList   _messages;        // message boxes seen
    QMessageBox::StandardButton _answer = QMessageBox::Yes; // to yes/no questions
    int           _saves = 0;
    
    void answerDialogs()
    {
        for (QWidget* w : QApplication::topLevelWidgets())
        {
            if (!w->isVisible()) continue;
            if (auto* d = qobject_cast<QFileDialog*>(w))
            {
                if (_files.isEmpty() || _files.first().isEmpty())
                {
                    if (!_files.isEmpty()) _files.removeFirst();
                    d->reject();
                    return;
                }
                QStringList const files = _files.takeFirst();
                d->setDirectory(QFileInfo(files[0]).absolutePath());
                QStringList names;
                for (QString const& f : files) names << '"' + QFileInfo(f).fileName() + '"';
                d->findChild<QLineEdit*>("fileNameEdit")->setText(files.size() > 1 ? names.join(' ') : QFileInfo(files[0]).fileName());
                QMetaObject::invokeMethod(d, "accept");
                return;
            }
            if (auto* d = qobject_cast<QInputDialog*>(w))
            {
                if (!_texts.isEmpty()) d->setTextValue(_texts.takeFirst());
                d->accept();
                return;
            }
            if (auto* d = qobject_cast<QMessageBox*>(w))
            {
                _messages << d->text() + " " + d->informativeText();
                if (auto* yesNo = d->button(_answer)) yesNo->click();
                else if (auto* ok = d->button(QMessageBox::Ok)) ok->click(); else d->accept();
                return;
            }
        }
    }
    
    template<class T> static T* find(QWidget* parent, char const* name)
    {
        T* w = parent->findChild<T*>(name);
        if (!w) qFatal("widget %s not found", name);
        return w;
    }
    static void click(QWidget* parent, char const* name)
    {
        auto* b = find<QAbstractButton>(parent, name);
        if (!b->isEnabled()) qFatal("button %s is disabled", name);
        b->click();
        QApplication::processEvents();
    }
    static QWidget* larvaTab(ResultsViewer& v, int id)
    {
        auto* tabs = find<QTabWidget>(&v, "larvaTabWidget");
        for (int i = 0; i < tabs->count(); ++i)
            if (tabs->tabText(i).split(' ').last().toInt() == id) return tabs->widget(i);
        return nullptr;
    }
    static void goTo(ResultsViewer& v, int frame)
    {
        find<QSlider>(&v, "horizontalSlider_images")->setValue(frame + 1);
        QApplication::processEvents();
    }
    void load(ResultsViewer& v)
    {
        _files = {{_yml}};
        click(&v, "pushButton_loadAllResults");
        QVERIFY(_files.isEmpty());
    }
    Table save(ResultsViewer& v, QString name = QString(), QString* yml = nullptr)
    {
        if (name.isEmpty()) name = QString("saved%1").arg(++_saves);
        QString const base = _dir.filePath(name);
        _files = {{base + ".yml"}, {base + ".csv"}, {base + ".tif"}};
        click(&v, "pushButton_SaveResults");
        if (yml) *yml = base + ".yml";
        return readTable(base + ".csv");
    }
    
    // results in another folder than during tracking, with the image paths of a Windows computer
    QString movedResults(QString const& folder, bool withImages)
    {
        QDir(_dir.path()).mkpath(folder + "/output");
        QString const base = _dir.filePath(folder);
        QFile in(_yml), out(base + "/output/moved.yml");
        if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly)) qFatal("cannot copy the results");
        QByteArray text = in.readAll();
        for (QString const& image : _images)
        {
            QString const name = QFileInfo(image).fileName();
            QByteArray const before = text;
            text.replace(image.toUtf8(), "C:\\\\data\\\\" + name.toUtf8());
            if (text == before) qFatal("image not listed in the results");
            if (withImages) QFile::copy(image, base + "/" + name);
        }
        out.write(text);
        return out.fileName();
    }
    
private slots:
    void initTestCase()
    {
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        connect(&_clicker, &QTimer::timeout, this, &GuiTest::answerDialogs);
        _clicker.start(20);
        
        // Four crawling larvae (numbered from the bottom up). The second leaves for 10 frames and comes back as a new track.
        for (int t = 0; t < FRAMES; ++t)
        {
            cv::Mat img(400, 500, CV_8UC1, cv::Scalar(10));
            for (int k = 0; k < 4; ++k)
            {
                if (k == 2 && t >= 25 && t < 35) continue;
                cv::ellipse(img, cv::Point(60 + (4 + k) * t, 60 + 90 * k), cv::Size(22, 6), 0, 0, 360, cv::Scalar(200), cv::FILLED);
                cv::circle(img, cv::Point(72 + (4 + k) * t, 60 + 90 * k), 8, cv::Scalar(200), cv::FILLED);
            }
            QString const path = _dir.filePath(QString("%1.0 s.png").arg(t)); // un-padded on purpose
            QVERIFY(cv::imwrite(path.toStdString(), img));
            _images << path;
        }
        std::vector<std::string> paths;
        for (QString const& p : _images) paths.push_back(p.toStdString());
        GeneralParameters::iGrayThreshold = 60;
        GeneralParameters::iMinLarvaeArea = 100;
        GeneralParameters::iMaxLarvaeArea = 1000;
        GeneralParameters::bShowTrackingProgress = false;
        Tracker tracker;
        tracker.startTrackingSlot({paths}, false, Undistorter(), nullptr);
        QDir const out(_dir.filePath(QDir(_dir.path()).entryList({"output_*"}, QDir::Dirs).value(0)));
        _yml = out.filePath(out.entryList({"output_*.yml"}).value(0));
        Table const table = readTable(out.filePath(out.entryList({"table_*.csv"}).value(0)));
        QCOMPARE(table.keys(), QList<int>({0, 1, 2, 3, 4}));
        for (int id : table.keys()) QCOMPARE(wrongVelocities(table[id]), 0);
    }
    void init()
    {
        _messages.clear(); _files.clear(); _texts.clear();
#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
        // a connection to a signal or slot that does not exist is only reported while running
        QTest::failOnWarning(QRegularExpression("QObject::connect|connectSlotsByName|QMetaObject::invokeMethod"));
#endif
    }
    
    void mainWindow()
    {
        MainGUI w;
        auto* tree = find<QTreeWidget>(&w, "treeView");
        QMetaObject::invokeMethod(&w, "on_btnPreview_clicked"); // nothing loaded: must not crash
        for (int job = 1; job <= 2; ++job)
        {
            _files = {_images};
            click(&w, "btnLoad");
            QCOMPARE(tree->topLevelItemCount(), job);
        }
        QCOMPARE(tree->topLevelItem(0)->childCount(), FRAMES);
        QCOMPARE(tree->topLevelItem(0)->child(10)->text(1), QString("10.0 s.png")); // natural order
        click(&w, "btnPreview");                                // no image selected
        tree->setCurrentItem(tree->topLevelItem(0)->child(3), 0);
        click(&w, "btnPreview");                                // first column selected
        QVERIFY2(_messages.isEmpty(), qPrintable(_messages.join('\n')));
        
        tree->setCurrentItem(tree->topLevelItem(0));
        click(&w, "btnDelete");
        QCOMPARE(tree->topLevelItemCount(), 1);
        QCOMPARE(tree->topLevelItem(0)->text(0), QString("Job 1"));
        
        // stop a running job, then track it completely
        auto* track = find<QPushButton>(&w, "btnTrack");
        auto outputs = [&] { return QDir(_dir.path()).entryList({"output_*"}, QDir::Dirs).size(); };
        int const before = outputs();
        QTest::qWait(1100);                                     // output folders are named by second
        track->click();
        QCOMPARE(track->text(), QString("Stop"));
        track->click();
        QTRY_COMPARE_WITH_TIMEOUT(track->text(), QString("Track"), 30000);
        QTest::qWait(1100);
        track->click();
        QTRY_COMPARE_WITH_TIMEOUT(track->text(), QString("Track"), 30000);
        QCOMPARE(outputs(), before + 2);
        
        click(&w, "btnReset");
        QCOMPARE(tree->topLevelItemCount(), 0);
    }
    
    void naturalSorting()
    {
        QStringList expected, padded;
        for (int i = 1; i <= 1800; ++i) expected << QString::number(i / 30.0, 'f', 2) + " s.tif";
        QStringList files = expected;
        files.sort();
        QVERIFY(files != expected);
        NaturalSort::sort(files);
        QCOMPARE(files, expected);
        files = QStringList{"b10", "B9", "a-00010", "a-00002", "a", "b010"};
        NaturalSort::sort(files);
        QCOMPARE(files, QStringList({"a", "a-00002", "a-00010", "B9", "b010", "b10"}));
    }
    
    void missingImages()
    {
        auto names = [](std::initializer_list<int> numbers, QString const& pattern) {
            QStringList files;
            for (int n : numbers) files << pattern.arg(n, 4, 10, QChar('0'));
            return files;
        };
        QCOMPARE(MissingImages::warning(names({1, 2, 3, 4}, "/a/plate 2_%1.png")), QString());
        QCOMPARE(MissingImages::warning(names({10, 20, 30, 40}, "%1.png")), QString());      // every tenth image
        QCOMPARE(MissingImages::warning(names({7}, "%1.png")), QString());
        QCOMPARE(MissingImages::warning({"b.png", "c.png", "d.png", "x.png"}), QString());
        QCOMPARE(MissingImages::warning({"2025-01-02_10.png", "2025-01-03_50.png", "2025-01-04_80.png"}), QString());
        QString const gap = MissingImages::warning(names({1, 2, 3, 7, 8, 9}, "img%1.png"));
        QVERIFY2(gap.contains("About 3 ") && gap.contains("img0003.png and img0007.png"), qPrintable(gap));
        for (double fps : {30., 25., 7.}) // times rounded to two decimals
        {
            QStringList files;
            for (int i = 0; i < 1800; ++i) files << QString::number(i / fps, 'f', 2) + " s.tif";
            QCOMPARE(MissingImages::warning(files), QString());
            files.removeAt(1000);
            files.removeAt(1000);
            QVERIFY(MissingImages::warning(files).contains("About 2 "));
        }
        
        MainGUI w;
        auto* tree = find<QTreeWidget>(&w, "treeView");
        _answer = QMessageBox::No;
        _files = {_images.mid(0, 10) + _images.mid(12, 10)};
        click(&w, "btnLoad");
        QTRY_VERIFY(_messages.join(' ').contains("About 2 images"));
        QVERIFY(_messages.join(' ').contains(QString("selected 20 of the %1 images").arg(FRAMES)));
        QCOMPARE(tree->topLevelItem(0)->childCount(), 20);
        
        _answer = QMessageBox::Yes;                             // only a part selected: load all, in the right order
        for (QStringList const& part : {_images.mid(5, 10), _images.mid(7, 1)})
        {
            _files = {part};
            click(&w, "btnLoad");
            auto* job = tree->topLevelItem(tree->topLevelItemCount() - 1);
            QCOMPARE(job->childCount(), FRAMES);
            QCOMPARE(job->child(FRAMES - 1)->text(1), QFileInfo(_images.last()).fileName());
        }
        
        QTemporaryDir dir;                                      // other recordings in the same folder stay out
        for (char const* name : {"p1_001.png", "p1_002.png", "p1_003.png", "p2_001.png", "p2_002.png", "other.png", "p1_004.tif"})
        {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QCOMPARE(MissingImages::wholeSequence({dir.filePath("p1_001.png"), dir.filePath("p1_003.png")}).size(), 3);
        QCOMPARE(MissingImages::wholeSequence({dir.filePath("p2_002.png")}).size(), 2);
        QVERIFY(MissingImages::wholeSequence({dir.filePath("p1_001.png"), dir.filePath("other.png")}).isEmpty());
        QVERIFY(MissingImages::wholeSequence({dir.filePath("other.png")}).isEmpty());
    }
    
    void preview() // marks what tracking detects: moving larvae, but not the bright edge of the plate
    {
        QTemporaryDir dir;
        QStringList files;
        std::vector<std::string> paths;
        for (int t = 0; t < 12; ++t)
        {
            cv::Mat img(200, 300, CV_8UC1, cv::Scalar(10));
            cv::rectangle(img, cv::Rect(200, 100, 40, 20), cv::Scalar(150), cv::FILLED);
            cv::ellipse(img, cv::Point(60 + 10 * t, 50), cv::Size(20, 6), 0, 0, 360, cv::Scalar(200), cv::FILLED);
            files << dir.filePath(QString("%1.png").arg(t));
            paths.push_back(files.last().toStdString());
            QVERIFY(cv::imwrite(paths.back(), img));
        }
        MainGUI w;
        auto* scene = find<QGraphicsView>(&w, "graphicsView")->scene();
        auto shown = [&] {
            for (auto* item : scene->items())
                if (auto* p = qgraphicsitem_cast<QGraphicsPixmapItem*>(item)) return p->pixmap().toImage().convertToFormat(QImage::Format_RGB32);
            return QImage();
        };
        auto colored = [](QImage const& image, QRect const& area) {
            int n = 0;
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x)
                {
                    QRgb const p = image.pixel(x, y);
                    n += qRed(p) != qGreen(p) || qGreen(p) != qBlue(p);
                }
            return n;
        };
        QRect const larva(30, 35, 60, 30), edge(190, 110, 60, 40);
        _files = {files};
        click(&w, "btnLoad");
        QVERIFY(!Backgroundsubtractor::isCalculated(paths));
        QCOMPARE(colored(shown(), shown().rect()), 0);          // nothing marked before the background is known
        click(&w, "btnPreview");
        QVERIFY(Backgroundsubtractor::isCalculated(paths));
        QVERIFY(colored(shown(), larva) > 50);
        QCOMPARE(colored(shown(), edge), 0);
        QCOMPARE(qRed(shown().pixel(220, 115)), 150);
        
        auto* view = find<QComboBox>(&w, "comboBoxPreview");
        view->setCurrentIndex(1);
        QCOMPARE(colored(shown(), shown().rect()), 0);
        QCOMPARE(qRed(shown().pixel(60, 50)), 10);
        QCOMPARE(qRed(shown().pixel(220, 115)), 150);
        view->setCurrentIndex(2);
        QVERIFY(colored(shown(), larva) > 50);
        QCOMPARE(qRed(shown().pixel(220, 115)), 0);
        QVERIFY2(_messages.isEmpty(), qPrintable(_messages.join('\n')));
        
        // a changed image needs a new background
        cv::Mat img = cv::imread(paths[5], cv::IMREAD_GRAYSCALE);
        img(cv::Rect(200, 100, 40, 20)) = 20;
        QVERIFY(cv::imwrite(paths[5], img));
        QVERIFY(!Backgroundsubtractor::isCalculated(paths));
        QCOMPARE(int(Backgroundsubtractor(paths, Undistorter()).getBackground().at<uchar>(110, 220)), 20);
        QVERIFY(Backgroundsubtractor(paths, Undistorter()).getBackground().at<uchar>(50, 60) == 10);
        
        // cancelled: nothing is kept
        QVERIFY(cv::imwrite(paths[5], cv::Mat(img * 0.5)));
        QVERIFY(Backgroundsubtractor(paths, Undistorter(), nullptr, [](int, int) { return false; }).getBackground().empty());
        QVERIFY(!Backgroundsubtractor::isCalculated(paths));
    }
    
    void brightness()
    {
        ResultsViewer v;
        load(v);
        goTo(v, 20);
        Table const t = save(v);
        // larva 2 has no neighbour nearby: all pixels of 200 in its row
        cv::Mat const img = cv::imread(_images[20].toStdString(), cv::IMREAD_GRAYSCALE);
        cv::Mat const row = img.rowRange(120, 180);
        QCOMPARE(t[2]["brightness"][20], 200.0 * cv::countNonZero(row == 200));
        auto* model = find<QTableView>(&v, "tableView")->model();
        QCOMPARE(model->headerData(17, Qt::Vertical).toString(), QString("brightness:"));
        QCOMPARE(model->index(17, 2).data().toDouble(), t[2]["brightness"][20]);
        
        // results of older versions have no brightness
        QFile in(_yml), old(_dir.filePath("old.yml"));
        QVERIFY(in.open(QIODevice::ReadOnly) && old.open(QIODevice::WriteOnly));
        while (!in.atEnd())
        {
            QByteArray const line = in.readLine();
            if (!line.contains("brightness")) old.write(line);
        }
        old.close();
        ResultsViewer w;
        _files = {{old.fileName()}};
        click(&w, "pushButton_loadAllResults");
        Table const before = save(w);
        QCOMPARE(before.keys(), t.keys());
        QCOMPARE(before[2]["area"][20], t[2]["area"][20]);
        QVERIFY(std::isnan(before[2]["brightness"][20]));
    }
    
    void video()
    {
        QTemporaryDir dir;
        QString const path = dir.filePath("My larvae.avi");
        {
            cv::VideoWriter writer(path.toStdString(), cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 25, cv::Size(320, 240));
            QVERIFY(writer.isOpened());
            for (int t = 0; t < 12; ++t) writer.write(cv::Mat(240, 320, CV_8UC3, cv::Scalar::all(20 + 15 * t)));
        }
        double const fps = CameraParameter::dFPS;
        MainGUI w;
        auto* tree = find<QTreeWidget>(&w, "treeView");
        _files = {{path}};
        click(&w, "btnLoad");
        QCOMPARE(tree->topLevelItemCount(), 1);
        QCOMPARE(tree->topLevelItem(0)->childCount(), 12);
        QCOMPARE(CameraParameter::dFPS, 25.0);
        CameraParameter::dFPS = fps;
        QDir const frames(dir.filePath("My larvae_frames"));
        QStringList const images = frames.entryList({"*.png"}, QDir::Files);
        QCOMPARE(images.size(), 12);
        for (int t = 0; t < 12; ++t)
        {
            cv::Mat const image = cv::imread(frames.filePath(images[t]).toStdString(), cv::IMREAD_UNCHANGED);
            QCOMPARE(image.type(), CV_8UC1);
            QVERIFY(std::abs(cv::mean(image)[0] - (20 + 15 * t)) < 2); // frames in order, gray values kept
        }
        
        // loading again uses the same frames; a folder with other content is left alone
        QCOMPARE(VideoImporter::import(path).images.size(), 12);
        QVERIFY(!QFileInfo::exists(dir.filePath("My larvae_frames_2")));
        QVERIFY(QFile::remove(frames.filePath(images[3])));
        QVERIFY(VideoImporter::import(path).images.value(0).contains("_frames_2"));
        QCOMPARE(frames.entryList({"*.png"}, QDir::Files).size(), 11);
        
        // cancelled and unreadable videos leave nothing behind
        QStringList const before = QDir(dir.path()).entryList();
        QVERIFY(QFile::remove(frames.filePath(images[4])));
        QVERIFY(QDir(dir.filePath("My larvae_frames_2")).removeRecursively());
        QVERIFY(VideoImporter::import(path, [](int n, int) { return n < 5; }).images.isEmpty());
        QVERIFY(!QFileInfo::exists(dir.filePath("My larvae_frames_2")));
        QCOMPARE(QDir(dir.path()).entryList().size(), before.size() - 1);
        QFile broken(dir.filePath("broken.mp4"));
        QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("no video") > 0);
        broken.close();
        QVERIFY(!VideoImporter::import(broken.fileName()).error.isEmpty());
    }
    
    void uncompressedVideo_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("bits");
        QTest::newRow("gray palette") << 300 << 8;
        QTest::newRow("RGB") << 300 << 24;
        QTest::newRow("RGB, padded rows") << 301 << 24;
        QTest::newRow("RGB, 32 bit") << 301 << 32;
    }
    void uncompressedVideo() // rows from bottom to top, as most programs write them
    {
        QFETCH(int, width);
        QFETCH(int, bits);
        int const height = 200, frames = 3, row = (width * bits / 8 + 3) / 4 * 4, size = row * height;
        auto le = [](std::initializer_list<int> values) {
            QByteArray a;
            for (int v : values) for (int i = 0; i < 4; ++i) a.append(static_cast<char>(v >> (8 * i)));
            return a;
        };
        auto chunk = [&](char const* id, QByteArray const& data) { return QByteArray(id) + le({int(data.size())}) + data; };
        QByteArray format = le({40, width, height, 1 | bits << 16, 0, size, 0, 0, bits == 8 ? 256 : 0, 0});
        if (bits == 8) for (int g = 0; g < 256; ++g) format += le({g | g << 8 | g << 16});
        QByteArray const header = "hdrl" + chunk("avih", le({40000, 0, 0, 0x10, frames, 0, 1, size, width, height, 0, 0, 0, 0})) +
            chunk("LIST", "strl" + chunk("strh", "vidsDIB " + le({0, 0, 0, 1, 25, 0, frames, size, -1, 0, 0, width | height << 16})) + chunk("strf", format));
        QByteArray movie = "movi", index;
        for (int t = 0; t < frames; ++t)
        {
            QByteArray image(size, char(10));
            for (int y = 20; y < 30; ++y) // bright square near the upper left corner, moving right
                image.replace((height - 1 - y) * row + (40 + 50 * t) * bits / 8, 10 * bits / 8, QByteArray(10 * bits / 8, char(200)));
            index += "00db" + le({0x10, int(movie.size()), size});
            movie += chunk("00db", image);
        }
        QTemporaryDir dir;
        QFile file(dir.filePath("raw.avi"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(chunk("RIFF", "AVI " + chunk("LIST", header) + chunk("LIST", movie) + chunk("idx1", index)));
        file.close();
        
        VideoImporter::Result const video = VideoImporter::import(file.fileName());
        QCOMPARE(video.error + video.warning, QString());
        QCOMPARE(video.images.size(), frames);
        QCOMPARE(video.fps, 25.0);
        for (int t = 0; t < frames; ++t)
        {
            cv::Mat expected(height, width, CV_8UC1, cv::Scalar(10));
            expected(cv::Rect(40 + 50 * t, 20, 10, 10)) = 200;
            cv::Mat const image = cv::imread(video.images[t].toStdString(), cv::IMREAD_UNCHANGED);
            QCOMPARE(image.size(), expected.size());
            QCOMPARE(cv::norm(image, expected, cv::NORM_INF), 0.0);
        }
    }
    
    void nothingDetected()
    {
        QTemporaryDir empty;
        std::vector<std::string> paths;
        for (int t = 0; t < 3; ++t)
        {
            paths.push_back(empty.filePath(QString("%1.png").arg(t)).toStdString());
            cv::imwrite(paths.back(), cv::Mat(100, 100, CV_8UC1, cv::Scalar(10)));
        }
        Tracker tracker;
        tracker.startTrackingSlot({paths}, false, Undistorter(), nullptr); // must not crash
        QCOMPARE(QDir(empty.path()).entryList({"output_*"}, QDir::Dirs).size(), 1);
    }
    
    void loadAndBrowse()
    {
        ResultsViewer v;
        load(v);
        QCOMPARE(find<QTabWidget>(&v, "larvaTabWidget")->count(), 5);
        click(&v, "pbtOneStepNextTime");
        QCOMPARE(find<QLabel>(&v, "label_imageNumber")->text(), QString("2/60"));
        click(&v, "pbtOneStepPrevTime");
        click(&v, "pbtOneStepPrevTime");                        // wraps around
        QCOMPARE(find<QLabel>(&v, "label_imageNumber")->text(), QString("60/60"));
        goTo(v, 0);
        click(&v, "pbtPlayPause");
        QTRY_VERIFY(find<QSlider>(&v, "horizontalSlider_images")->value() > 3);
        click(&v, "pbtPlayPause");
        
        // the table shows the values of the current frame
        goTo(v, 20);
        Table const saved = save(v);
        auto* model = find<QTableView>(&v, "tableView")->model();
        QCOMPARE(model->columnCount(), 5);
        QCOMPARE(model->index(1, 2).data().toDouble(), saved[2]["mom_x"][20]);
        
        // the image under the tracks is the right one: larva 2 is at 60 + 5 * t
        auto* scene = find<QGraphicsView>(&v, "graphicsView")->scene();
        QImage shown(500, 400, QImage::Format_RGB32);
        for (auto* item : scene->items())
            if (auto* p = qgraphicsitem_cast<QGraphicsPixmapItem*>(item)) shown = p->pixmap().toImage();
        QVERIFY(qGray(shown.pixel(60 + 5 * 20, 150)) > 150);
        QVERIFY(qGray(shown.pixel(60 + 5 * 2, 150)) < 50);
    }
    
    void movedImages()
    {
        _messages.clear();
        ResultsViewer v;
        _files = {{movedResults("moved", true)}};
        click(&v, "pushButton_loadAllResults");
        QVERIFY(_messages.isEmpty());
        QCOMPARE(find<QLabel>(&v, "label_imagePath")->text(), QFileInfo(_dir.filePath("moved")).filePath());
        QCOMPARE(find<QTabWidget>(&v, "larvaTabWidget")->count(), 5);
        
        ResultsViewer w;                                        // not found: the user selects them
        _files = {{movedResults("lost", false)}, _images.mid(3, 1)}; // one is enough
        click(&w, "pushButton_loadAllResults");
        QVERIFY(_messages.join(' ').contains("Please select them"));
        QCOMPARE(find<QTabWidget>(&w, "larvaTabWidget")->count(), 5);
    }
    
    void wrongNumberOfImages()
    {
        QStringList other;                                      // not the images of these results
        for (int i = 0; i < 10; ++i)
        {
            other << _dir.filePath(QString("lost/other%1.png").arg(i));
            QFile::copy(_images[i], other.last());
        }
        ResultsViewer v;
        _files = {{movedResults("lost", false)}, other};
        click(&v, "pushButton_loadAllResults");
        QTRY_VERIFY(_messages.join(' ').contains("does not fit"));
        QCOMPARE(find<QTabWidget>(&v, "larvaTabWidget")->count(), 0);
    }
    
    void deleteThenUnite()
    {
        ResultsViewer v;
        load(v);
        Table const before = save(v);
        click(larvaTab(v, 0), "pushDeleteLarva");               // now IDs differ from list positions
        QCOMPARE(find<QTabWidget>(&v, "larvaTabWidget")->count(), 4);
        
        click(larvaTab(v, 1), "pushAttach");
        auto* dialog = larvaTab(v, 1)->findChild<UniteDialog*>();
        auto* box = find<QComboBox>(dialog, "comboBox");
        box->setCurrentIndex(box->findText("Larva 4"));
        click(dialog, "pushButton");
        QVERIFY(larvaTab(v, 4) == nullptr);
        
        Table const after = save(v);
        QCOMPARE(after.keys(), QList<int>({1, 2, 3}));
        for (int t = 0; t < FRAMES; ++t)                        // larva 1 = old 1 + old 4
        {
            double const a = before[1]["mom_x"][t], b = before[4]["mom_x"][t], c = after[1]["mom_x"][t];
            QVERIFY(std::isnan(c) ? std::isnan(a) && std::isnan(b) : c == (std::isnan(b) ? a : b));
        }
        for (int id : after.keys()) QCOMPARE(wrongVelocities(after[id]), 0);
        for (QString const& p : before[2].keys())               // others untouched
            for (int t = 0; t < FRAMES; ++t)
            {
                double const a = before[2][p][t], b = after[2][p][t];
                QVERIFY2((std::isnan(a) && std::isnan(b)) || a == b, qPrintable(QString("%1(%2)").arg(p).arg(t)));
            }
    }
    
    void uniteLastLarva()
    {
        ResultsViewer v;
        load(v);
        click(larvaTab(v, 0), "pushDeleteLarva");
        goTo(v, 40);
        click(larvaTab(v, 4), "pushAttach");
        auto* dialog = larvaTab(v, 4)->findChild<UniteDialog*>();
        auto* box = find<QComboBox>(dialog, "comboBox");
        box->setCurrentIndex(box->findText("Larva 1"));
        click(dialog, "pushButton");
        Table const after = save(v);
        QCOMPARE(after.keys(), QList<int>({2, 3, 4}));
        QCOMPARE(wrongVelocities(after[4]), 0);
    }
    
    void copyAndDeleteTimeSteps()
    {
        ResultsViewer v;
        load(v);
        Table const before = save(v);
        click(larvaTab(v, 0), "pushDeleteLarva");
        goTo(v, 24);                                            // last frame of larva 1
        click(larvaTab(v, 1), "pushCopy2Succ");
        goTo(v, 35);                                            // first frame of larva 4
        click(larvaTab(v, 4), "pushCopy2Prev");
        goTo(v, 10);
        click(larvaTab(v, 3), "pushDeleteCurrent");
        Table const after = save(v);
        QCOMPARE(after[1]["mom_x"][25], before[1]["mom_x"][24]);
        QCOMPARE(after[4]["mom_x"][34], before[4]["mom_x"][35]);
        QVERIFY(std::isnan(after[4]["brightness"][34]));        // not measured in that image
        QVERIFY(std::isnan(after[3]["mom_x"][10]));
        QCOMPARE(after[3]["mom_x"][11], before[3]["mom_x"][11]);
        // copying is only allowed into empty frames
        _messages.clear();
        goTo(v, 12);
        click(larvaTab(v, 1), "pushCopy2Succ");
        QVERIFY(_messages.join(' ').contains("already"));
        for (int t = 0; t < FRAMES; ++t)
            QVERIFY(std::isnan(before[2]["go_phase"][t]) || after[2]["go_phase"][t] == before[2]["go_phase"][t]);
    }
    
    void invert()
    {
        ResultsViewer v;
        load(v);
        Table const before = save(v);
        goTo(v, 30);
        click(larvaTab(v, 2), "pushInvert");
        auto* dialog = larvaTab(v, 2)->findChild<InvertDialog*>();
        find<QRadioButton>(dialog, "rbAfter")->setChecked(true);
        auto* after = find<QComboBox>(dialog, "cbAfter");
        after->setCurrentIndex(after->findText("41"));
        click(dialog, "pbtOK");
        Table const now = save(v);
        for (int t = 0; t < FRAMES; ++t)
        {
            bool const inverted = t >= 30 && t <= 40;
            QCOMPARE(now[2]["head_x"][t], before[2][inverted ? "tail_x" : "head_x"][t]);
        }
    }
    
    void removeShortTracks()
    {
        ResultsViewer v;
        load(v);
        _texts = QStringList{"30"};
        click(&v, "pbtRemoveAllWhichAreShorterThen");
        QCOMPARE(save(v).keys(), QList<int>({0, 2, 3}));
    }
    
    void landmarksAndPlots()
    {
        ResultsViewer v;
        load(v);
        auto* scene = dynamic_cast<TrackerScene*>(find<QGraphicsView>(&v, "graphicsView")->scene());
        _texts = QStringList{"food", "wall", "box", "oval"};
        scene->addLandmark(QPointF(250, 240), Landmark::POINT);
        scene->addLandmark(QPointF(50, 50), Landmark::LINE);
        scene->addLandmark(QPointF(100, 100), Landmark::RECTANGLE);
        scene->addLandmark(QPointF(300, 300), Landmark::ELLIPSE);
        goTo(v, 5);
        Table const t = save(v);
        double const d = std::hypot(t[2]["mom_x"][5] - 250, t[2]["mom_y"][5] - 240);
        QVERIFY(std::abs(t[2]["dist_to_food"][5] - d) < 0.01);
        
        find<QTabWidget>(&v, "tabWidget_images")->setCurrentIndex(2);
        auto* larva = find<QComboBox>(&v, "cbAvailableLarvaIDs");
        larva->setCurrentIndex(2);
        QApplication::processEvents();
        QComboBox* parameter = nullptr;
        for (auto* p : v.findChildren<PlotSettings*>())
            if (p->isVisibleTo(&v)) parameter = find<QComboBox>(p, "comboBox");
        QVERIFY(parameter);
        for (int i = parameter->count() - 1; i >= 0; --i)
        {
            parameter->setCurrentIndex(i);
            QApplication::processEvents();
        }
        QVERIFY(find<QMdiArea>(&v, "mdiArea")->subWindowList().size() > 0);
        goTo(v, 30);
        v.grab();
    }
    
    void savedResultsCanBeReloaded()
    {
        ResultsViewer v;
        load(v);
        click(larvaTab(v, 0), "pushDeleteLarva");
        QString yml;
        Table const first = save(v, "first", &yml);
        QVERIFY(QFile::exists(_dir.filePath("first.tif")));
        ResultsViewer w;
        _files = {{yml}};
        click(&w, "pushButton_loadAllResults");
        Table const second = save(w, "second");
        QCOMPARE(second.keys(), first.keys());
        for (int id : first.keys())
            for (QString const& p : first[id].keys())
                for (int t = 0; t < FRAMES; ++t)
                {
                    double const a = first[id][p][t], b = second[id][p][t];
                    QVERIFY2((std::isnan(a) && std::isnan(b)) || std::abs(a - b) < 1e-3, qPrintable(QString("larva %1 %2(%3): %4 %5").arg(id).arg(p).arg(t).arg(a).arg(b)));
                }
    }
    
    void undistortedResultsAskForCalibration()
    {
        QFile in(_yml);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QByteArray text = in.readAll();
        QVERIFY(text.contains("useUndist: false") || text.contains("useUndist: 0"));
        text.replace("useUndist: false", "useUndist: 1").replace("useUndist: 0", "useUndist: 1");
        QFile out(_dir.filePath("undist.yml"));
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(text);
        out.close();
        ResultsViewer v;
        _files = {{out.fileName()}, {"cancelled"}};
        _files[1].clear();                                      // cancel the calibration dialog
        click(&v, "pushButton_loadAllResults");
        QVERIFY2(_files.isEmpty(), "results recorded with a calibration must ask for the calibration file");
    }
};

int main(int argc, char** argv)
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    GuiTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "gui_test.moc"
