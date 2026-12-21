#include "Studio.hpp"
#include "BatchStudio.hpp"
#include "RecipePanel.hpp"
#include "Canvas.hpp"
#include <QtTest>
#include <QtWidgets>
#include <atomic>

namespace {
QString fixture(const char *file = "comparison/original.png") {
    return QStringLiteral(SAMPLE_DIR) + "/" + file;
}
template<class T> T *control(QWidget &window, const char *name) {
    auto *value = window.findChild<T *>(name);
    if (!value) qFatal("Missing control: %s", name);
    return value;
}
void press(QWidget &w, const char *name) { control<QPushButton>(w,name)->click(); }
void capture(QWidget &w, QString name) {
    const QString path = qEnvironmentVariable("PF_SHOTS");
    if (path.isEmpty()) return;
    QCoreApplication::processEvents();
    QVERIFY(w.grab().save(QDir(path).filePath(name + ".png")));
}
}
class WorkspaceTests : public QObject {
    Q_OBJECT
private slots:
    void integratedStateAndAccessibility() {
        Studio w;
        w.show();
        w.openPath(fixture());
        QTRY_VERIFY(!w.working());
        QTest::keyClick(&w,Qt::Key_3,Qt::ControlModifier);
        QCOMPARE(control<QTabWidget>(w,"tabs")->currentIndex(),2);
        press(w,"reuseDoc");
        press(w,"applyDoc");
        QTRY_VERIFY(!w.working());
        const auto frame=w.committed();
        QVERIFY(frame.dirty);
        bool linked=false;
        QTimer::singleShot(80,&w,[&]{
            auto *d=QApplication::activeModalWidget();
            if (!d) return;
            linked=control<QComboBox>(*d,"batchRecipes")->currentData()=="custom";
            d->close();
        });
        QTest::keyClick(&w,Qt::Key_B,Qt::ControlModifier);
        QVERIFY(linked);
        QCOMPARE(w.committed().edited,frame.edited);
        QCOMPARE(w.committed().history,frame.history);
        QVERIFY(w.committed().dirty && w.committed().undo);
        qInfo()<<"Main window active immediately after batch dialog:"<<w.isActiveWindow();
        w.activateWindow();
        QTRY_VERIFY(w.isActiveWindow());
        QTest::keyClick(&w,Qt::Key_2,Qt::ControlModifier);
        QCOMPARE(control<QTabWidget>(w,"tabs")->currentIndex(),1);
        for (auto name:{"operation","pixelX","pixelY","canvas","presets","readPixel"}) {
            QWidget *widget=control<QWidget>(w,name);
            auto *iface=QAccessible::queryAccessibleInterface(widget);
            QVERIFY(iface);
            QVERIFY2(!iface->text(QAccessible::Name).isEmpty(),name);
            QVERIFY(widget->focusPolicy()!=Qt::NoFocus);
        }
        QSignalSpy undo(control<QAction>(w,"undo"),&QAction::triggered);
        QTest::keyClick(&w,Qt::Key_Z,Qt::ControlModifier);
        QTRY_COMPARE(undo.count(),1);
        QTRY_VERIFY(!w.working());
        QVERIFY(!w.committed().dirty);
        w.close();
        QTRY_VERIFY(!w.isVisible());
    }
    void boundedResourcesAndShutdown() {
        QTemporaryDir dir;
        const auto path=dir.filePath("large.png");
        QImage image(2048,1536,QImage::Format_RGB888);
        image.fill(QColor(15,94,156));
        QVERIFY(image.save(path));
        image={};
        for (int cycle=0;cycle<4;++cycle) {
            Studio w;
            w.show();
            w.openPath(path);
            QTRY_VERIFY_WITH_TIMEOUT(!w.working(),10000);
            QCOMPARE(w.committed().edited.width(),1440);
            control<QSpinBox>(w,"value0")->setValue(15);
            press(w,"apply");
            QTRY_VERIFY_WITH_TIMEOUT(!w.working(),10000);
            QCOMPARE(w.committed().edited.pixelColor(0,0),QColor(30,109,171));
            control<QAction>(w,"undo")->trigger();
            QTRY_VERIFY_WITH_TIMEOUT(!w.working(),10000);
            QVERIFY(!w.committed().undo);
            QVERIFY(!w.committed().dirty);
            QFile stats("/proc/self/status");
            if (stats.open(QIODevice::ReadOnly))
                for (auto line:stats.readAll().split('\n'))
                    if (line.startsWith("VmRSS:")) qInfo()<<"cycle"<<cycle<<line;
        }
        Studio parent;
        BatchStudio batch(&parent);
        batch.show();
        batch.addFiles(QStringList(48,fixture()));
        auto *files=control<QListWidget>(batch,"batchFiles");
        QTRY_VERIFY(!files->item(31)->icon().isNull());
        QVERIFY(files->item(32)->icon().isNull());
        control<QLineEdit>(batch,"batchFolder")->setText(dir.path());
        press(batch,"batchRun");
        batch.reject();
        QTRY_VERIFY(control<QPushButton>(batch,"batchRun")->isEnabled());
        QVERIFY(batch.isVisible());
        batch.reject();
        QVERIFY(!batch.isVisible());
    }
    void spatialLab() {
        Studio w;
        w.show();
        w.openPath(fixture());
        QTRY_VERIFY(!w.working());
        control<QSpinBox>(w,"pixelX")->setValue(269);
        control<QSpinBox>(w,"pixelY")->setValue(44);
        bool studied=false;
        QTimer watch;
        connect(&watch,&QTimer::timeout,this,[&]{
            auto *dialog=QApplication::activeModalWidget();
            if (!dialog) return;
            watch.stop();
            QTimer::singleShot(1000,dialog,&QWidget::close);
            QVERIFY(control<QLabel>(*dialog,"labPixel")->text().contains("(269, 44)"));
            Editor oracle;
            oracle.open(fixture());
            for (int i=0;i<2;++i) {
                control<QComboBox>(*dialog,"kernel")->setCurrentIndex(i);
                const auto pixel=oracle.preview(i?"edges":"sharpen").pixelColor(269,44);
                QVERIFY(control<QLabel>(*dialog,"labResult")->text().endsWith(
                    QString("%1, %2, %3").arg(pixel.red()).arg(pixel.green()).arg(pixel.blue())));
            }
            QVERIFY(control<QLabel>(*dialog,"accumulations")->text().contains("abs"));
            const auto plane=control<QLabel>(*dialog,"channel0")->pixmap().toImage();
            QVERIFY(!plane.isNull());
            QCOMPARE(plane.pixelColor(0,0).green(),0);
            capture(*dialog,"lab");
            studied=true;
            dialog->close();
        });
        watch.start(20);
        control<QAction>(w,"lab")->trigger();
        QTRY_VERIFY(studied);
        QVERIFY(!w.committed().dirty);
    }
    void documentWorkflow() {
        Studio w;
        w.show();
        w.openPath(fixture());
        QTRY_VERIFY(!w.working());
        auto *action=control<QAction>(w,"documentStudio");
        action->trigger();
        QCOMPARE(control<QTabWidget>(w,"tabs")->currentIndex(),2);
        capture(w,"document");
        Editor oracle;
        oracle.open(fixture());
        const auto expected=oracle.apply("document");
        press(w,"previewDoc");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.displayedEdit(),expected.edited);
        QVERIFY(!w.committed().dirty);
        press(w,"cancelPreview");
        action->trigger();
        control<QCheckBox>(w,"binary")->setChecked(false);
        QVERIFY(!control<QSpinBox>(w,"inkThreshold")->isEnabled());
        control<QSpinBox>(w,"paperContrast")->setValue(130);
        press(w,"reuseDoc");
        press(w,"applyDoc");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().history,(QStringList{"gray","contrast=130","sharpen"}));
        control<QAction>(w,"undo")->trigger();
        QTRY_VERIFY(!w.working());
        QVERIFY(!w.committed().dirty);
        QVERIFY(w.committed().history.isEmpty());
    }
    void recipeEditing() {
        Studio w;
        w.show();
        w.openPath(fixture("test_card.ppm"));
        QTRY_VERIFY(!w.working());
        RecipePanel panel(&w,{},true,"invert");
        panel.show();
        auto *word=control<QComboBox>(panel,"recipeToken");
        auto *steps=control<QListWidget>(panel,"steps");
        press(panel,"addStep");
        word->setEditText("brightness=15");
        press(panel,"addStep");
        press(panel,"stepUp");
        QCOMPARE(steps->item(0)->text(),QString("brightness=15"));
        word->setEditText("brightness=20");
        press(panel,"editStep");
        steps->item(0)->setCheckState(Qt::Unchecked);
        word->setEditText("crop=x");
        press(panel,"addStep");
        QCOMPARE(steps->count(),2);
        press(panel,"validate");
        QCOMPARE(panel.document().compile().steps.size(),size_t(1));
        QTemporaryDir dir;
        auto file=dir.filePath("pipeline-é.pfr");
        QVERIFY(panel.saveTo(file));
        press(panel,"removeStep");
        QCOMPARE(steps->count(),1);
        QVERIFY(!panel.saveTo(file));
        QVERIFY(panel.loadFrom(file));
        QCOMPARE(steps->count(),2);
        QVERIFY(!panel.document().steps[0].enabled);
        capture(panel,"recipe");
        panel.close();
        QTimer::singleShot(60,&w,[&]{
            auto *d=dynamic_cast<RecipePanel*>(QApplication::activeModalWidget());
            if (!d) return;
            if (!d->loadFrom(file)) {d->reject();return;}
            press(*d,"previewRecipe");
        });
        control<QAction>(w,"recipes")->trigger();
        QTRY_VERIFY(!w.working());
        QVERIFY(!w.committed().dirty);
        QCOMPARE(w.displayedEdit().pixelColor(0,0),QColor(255,0,255));
        press(w,"apply");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().history,QStringList{"invert"});
        QVERIFY(w.committed().dirty);
    }
    void queuePublication() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Studio w;
        BatchStudio batch(&w,RecipeDocument{{{true,"invert"}}});
        batch.show();
        batch.addFiles({fixture("test_card.png"),fixture("test_card.png"),fixture("not-an-image.png")});
        control<QLineEdit>(batch,"batchFolder")->setText(dir.path());
        press(batch,"batchRun");
        auto *run=control<QPushButton>(batch,"batchRun");
        QTRY_VERIFY(run->isEnabled());
        auto *result=control<QLabel>(batch,"batchResult");
        QVERIFY2(result->text().contains("2 saved   ·   1 failed"),qPrintable(result->text()));
        const auto saved=QDir(dir.path()).entryList(QDir::Files);
        QCOMPARE(saved.size(),2);
        QCOMPARE(QImage(dir.filePath(saved.first())).pixelColor(0,0),QColor(255,0,255));
        capture(batch,"batch");
        batch.addFiles(QStringList(80,fixture()));
        press(batch,"batchRun");
        press(batch,"batchCancel");
        QTRY_VERIFY(run->isEnabled());
        QVERIFY(!result->text().endsWith(" 0 cancelled"));
        for (const auto &file:saved) QVERIFY(QFileInfo::exists(dir.filePath(file)));
    }
    void precisionAndCrop() {
        QTemporaryDir dir;
        QImage full(1800,80,QImage::Format_RGB888);
        full.fill(Qt::white);
        full.setPixelColor(1799,79,QColor(12,34,56));
        auto path=dir.filePath("wide.png");
        QVERIFY(full.save(path));
        Studio w;
        w.show();
        w.openPath(path);
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().edited.width(),1440);
        QTest::keyClick(&w,Qt::Key_2,Qt::ControlModifier);
        QCOMPARE(control<QTabWidget>(w,"tabs")->currentIndex(),1);
        control<QSpinBox>(w,"pixelX")->setValue(1799);
        control<QSpinBox>(w,"pixelY")->setValue(79);
        press(w,"readPixel");
        QTRY_VERIFY(!w.working());
        QVERIFY(control<QLabel>(w,"pixelResult")->text().contains("#0C2238"));
        QVERIFY(!w.committed().dirty);
        w.resize(560,680);
        QTRY_COMPARE(control<QSplitter>(w,"imageSplit")->orientation(),Qt::Vertical);
        w.resize(1080,720);
        w.openPath(fixture());
        QTRY_VERIFY(!w.working());
        QTest::keyClick(&w,Qt::Key_1,Qt::ControlModifier);
        auto *ops=control<QComboBox>(w,"operation");
        ops->setCurrentIndex(ops->findData("crop"));
        press(w,"drawCrop");
        auto *canvas=control<QWidget>(w,"canvas");
        auto center=canvas->rect().center();
        QTest::mousePress(canvas,Qt::LeftButton,{},center+QPoint(95,75));
        QTest::mouseRelease(canvas,Qt::LeftButton,{},center-QPoint(95,75));
        auto width=control<QSpinBox>(w,"value2")->value();
        QVERIFY(width>1 && width<w.committed().dimensions.width());
        press(w,"apply");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().dimensions.width(),width);
        QVERIFY(!w.committed().aligned);
        capture(w,"crop");
    }
    void nativeWorkspace() {
        QIcon icon(":/forge/B1-colour-256.png");
        QVERIFY(!icon.pixmap(64).isNull());
        qApp->setWindowIcon(icon);
        std::atomic<bool> worker{false}, projection{false};
        Studio w([&](Studio::Fault f) {
            if (f == Studio::Fault::BeforeWork) worker = QThread::currentThread() != qApp->thread();
            if (f == Studio::Fault::BeforeProjection) projection = QThread::currentThread() == qApp->thread();
        });
        w.show();
        w.openPath(fixture());
        QTRY_VERIFY(!w.working());
        QVERIFY(worker.load() && projection.load());
        w.resize(1050,620);
        auto *toolbar=w.findChild<QToolBar*>();
        QVERIFY(toolbar);
        for (auto name:{"batch","recipes","lab"}) {
            auto *widget=toolbar->widgetForAction(control<QAction>(w,name));
            QVERIFY(widget);
            QTRY_VERIFY(widget->isVisible());
        }
        QVERIFY(!w.windowIcon().isNull());
        for (const auto *color : {"#121417","#1C2025","#353B42","#E9EDF0","#E8AF5B"})
            QVERIFY(w.styleSheet().contains(color));
        auto *ops = control<QComboBox>(w,"operation");
        bool invoked = false;
        QTimer::singleShot(100,&w,[&] {
            auto *dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            if (auto *search = dialog->findChild<QLineEdit*>()) {
                QTest::keyClicks(search,"Sepia");
                QTest::keyClick(search,Qt::Key_Return);
                invoked = true;
            }
            if (dialog->isVisible()) dialog->reject();
        });
        QTest::keyClick(&w,Qt::Key_K,Qt::ControlModifier);
        QVERIFY(invoked);
        QCOMPARE(ops->currentData().toString(),QString("sepia"));
        press(w,"apply");
        QTRY_VERIFY(!w.working());
        control<QTabWidget>(w,"tabs")->setCurrentIndex(1);
        capture(w,"history");
    }
    void canvasAndHistogram() {
        Canvas canvas;
        canvas.resize(600,400);
        QImage a(120,90,QImage::Format_RGB32),b(a);
        a.fill(Qt::red); b.fill(Qt::blue);
        canvas.showImages(a,b,false,true);
        canvas.show();
        auto color = [&](int x,int y){return canvas.grab().toImage().pixelColor(x,y);};
        QCOMPARE(color(150,200),QColor(Qt::red));
        QCOMPARE(color(450,200),QColor(Qt::blue));
        canvas.setMode(Canvas::Mode::Original);
        QCOMPARE(color(350,200),QColor(Qt::red));
        canvas.setMode(Canvas::Mode::Edited);
        QCOMPARE(color(250,200),QColor(Qt::blue));
        const auto fit = canvas.grab().toImage();
        canvas.zoomBy(0.5);
        QVERIFY(fit!=canvas.grab().toImage());
        QTest::mousePress(&canvas,Qt::LeftButton,{},QPoint(300,200));
        QTest::mouseMove(&canvas,QPoint(470,200));
        QTest::mouseRelease(&canvas,Qt::LeftButton,{},QPoint(470,200));
        QVERIFY(color(300,200)!=QColor(Qt::blue));
        canvas.fit();
        QCOMPARE(color(300,200),QColor(Qt::blue));
        HistogramView chart;
        chart.resize(260,120);
        Histogram bins{};
        bins[0][50]=12;
        chart.setBins(bins);
        auto pixels=chart.grab().toImage();
        for (QRect area : {QRect(0,102,30,18),QRect(220,102,40,18),QRect(0,0,100,17)}) {
            bool text=false;
            for (int y=area.top();y<=area.bottom();++y)
                for (int x=area.left();x<=area.right();++x)
                    text |= pixels.pixelColor(x,y).lightness()>95;
            QVERIFY(text);
        }
    }
};
QTEST_MAIN(WorkspaceTests)
#include "workspaces.moc"
