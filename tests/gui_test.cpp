/*
 * Clicks through FIMTrack without a display: tracks synthetic larvae, then loads,
 * edits, plots and saves them in the Results Viewer.
 * Build with -DFIMTRACK_BUILD_TESTS=ON, run with "ctest" (or QT_QPA_PLATFORM=offscreen).
 */
#include "Configuration/TrackerConfig.hpp"
#include "Control/Tracker.hpp"
#include "GUI/MainGUI.hpp"
#include "GUI/ResultsViewer.hpp"
#include "GUI/TrackerScene.hpp"
#include "Utility/NaturalSort.hpp"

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
                if (auto* ok = d->button(QMessageBox::Ok)) ok->click(); else d->accept();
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
        _files = {_images, {_yml}};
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
    void init() { _messages.clear(); _files.clear(); _texts.clear(); }
    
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
    
    void wrongNumberOfImages()
    {
        ResultsViewer v;
        _files = {_images.mid(0, 10), {_yml}};
        click(&v, "pushButton_loadAllResults");
        QTRY_VERIFY(_messages.join(' ').contains("do not fit"));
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
        _files = {_images, {yml}};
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
        _files = {_images, {out.fileName()}, {"cancelled"}};
        _files[2].clear();                                      // cancel the calibration dialog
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
