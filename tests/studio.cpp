#include "Studio.hpp"
#include "Canvas.hpp"
#include <QtTest>
#include <QtWidgets>
#include <atomic>
#include <optional>
#include <stdexcept>

namespace {
QString sample(const char *name) { return QStringLiteral(SAMPLE_DIR) + "/" + name; }
template <class T> T *named(Studio &window, const char *name) {
    return window.findChild<T *>(name);
}
void click(Studio &window, const char *name) { named<QPushButton>(window, name)->click(); }
void action(Studio &window, const char *name) { named<QAction>(window, name)->trigger(); }
void pickFile(const QString &path, const QString &filter = {}) {
    QTimer::singleShot(50, [path, filter] {
        if (auto *d = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
            if (path.isEmpty()) {
                d->reject();
                return;
            }
            if (!filter.isEmpty())
                d->selectNameFilter(filter);
            // Type into the visible filename field. selectFile() is also used by
            // QFileDialog to preselect a model item and can keep an old selection.
            auto *name = d->findChild<QLineEdit *>("fileNameEdit");
            if (!name) {
                d->reject();
                return;
            }
            name->setText(QDir::toNativeSeparators(path));
            QMetaObject::invokeMethod(d, "accept");
        }
    });
}
void answer(QMessageBox::StandardButton choice) {
    QTimer::singleShot(50, [choice] {
        if (auto *d = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
            d->button(choice)->click();
    });
}
void saveOnLeave(const QString &file) {
    QTimer::singleShot(50, [file] {
        if (auto *d = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            for (auto *b : d->buttons())
                if (d->buttonRole(b) == QMessageBox::AcceptRole) {
                    pickFile(file);
                    b->click();
                    break;
                }
        }
    });
}
QByteArray bytes(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
}
} // namespace
class StudioTests : public QObject {
    Q_OBJECT
  private slots:
    void forgeCompare() {
        Canvas canvas;
        canvas.resize(640,480);
        QImage original(4,3,QImage::Format_RGB888), edited(4,3,QImage::Format_RGB888);
        original.fill(Qt::red); edited.fill(Qt::blue);
        canvas.showImages(original,edited,false,true);
        canvas.setMode(Canvas::Mode::Vertical);
        QVERIFY(canvas.effectiveMode()==Canvas::Mode::Vertical);
        QTest::keyClick(&canvas,Qt::Key_Right);
        QVERIFY(canvas.dividerPosition()>0.5);
        canvas.resetDivider(); QCOMPARE(canvas.dividerPosition(),0.5);
        canvas.showImages(original,edited,false,false); // equal dimensions, invalid correspondence
        QVERIFY(canvas.effectiveMode()==Canvas::Mode::SideBySide);
        canvas.setMode(Canvas::Mode::Edited);
        QVERIFY(canvas.effectiveMode()==Canvas::Mode::Edited);
        canvas.setMode(Canvas::Mode::Horizontal);
        QVERIFY(canvas.effectiveMode()==Canvas::Mode::SideBySide);
        canvas.showImages(original,edited,false,true);
        QVERIFY(canvas.effectiveMode()==Canvas::Mode::Horizontal);
        QTest::keyClick(&canvas,Qt::Key_Down);
        QVERIFY(canvas.dividerPosition()>0.5);
        canvas.showImages(original,QImage(3,4,QImage::Format_RGB888),false,true);
        QVERIFY(canvas.effectiveMode()==Canvas::Mode::SideBySide);
        Editor editor; auto before=editor.open(sample("test_card.ppm"));
        QVERIFY(before.aligned);
        auto turned=editor.apply("rotate=180");
        QVERIFY(!turned.aligned); QCOMPARE(turned.dimensions,before.dimensions);
        QVERIFY(editor.undo().aligned);
    }
    void strideAndOwnership() {
        Image input(3, 2);
        input.setPixel(2, 1, Pixel(12, 145, 217));
        QImage view = displayImage(input);
        input.setPixel(2, 1, Pixel(255, 0, 0));
        QCOMPARE(view.size(), QSize(3, 2));
        QVERIFY(view.bytesPerLine() >= 9);
        QCOMPARE(view.pixelColor(2, 1), QColor(12, 145, 217));
        QCOMPARE(view.pixelColor(0, 0), QColor(Qt::black));
        Image strip(2000, 1);
        QCOMPARE(displayImage(strip).size(), QSize(1440, 1));
    }
    void editing() {
        Studio w;
        w.show();
        w.openPath(sample("test_card.ppm"));
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().original.pixelColor(0, 0), QColor(0, 255, 0));
        QCOMPARE(w.committed().original, w.displayedEdit());
        auto *value = named<QSpinBox>(w, "value0");
        value->setValue(10);
        QTRY_COMPARE(w.displayedEdit().pixelColor(0, 0), QColor(10, 255, 10));
        value->setValue(20);
        QTRY_COMPARE(w.displayedEdit().pixelColor(0, 0), QColor(20, 255, 20));
        QVERIFY(!w.committed().dirty);
        QVERIFY(!w.committed().undo);
        QVERIFY(w.committed().history.isEmpty());
        click(w, "cancelPreview");
        QCOMPARE(w.displayedEdit(), w.committed().edited);
        click(w, "apply");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().edited.pixelColor(0, 0), QColor(20, 255, 20));
        QCOMPARE(w.committed().history, QStringList{"brightness=20"});
        QVERIFY(w.committed().undo);
        action(w, "reset");
        QTRY_VERIFY(!w.working());
        QVERIFY(!w.committed().dirty);
        QCOMPARE(w.displayedEdit().pixelColor(0, 0), QColor(0, 255, 0));
        action(w, "undo");
        QTRY_VERIFY(!w.working());
        QVERIFY(w.committed().dirty);
        QVERIFY(!w.committed().undo);
        QCOMPARE(w.committed().history, QStringList{"brightness=20"});
        answer(QMessageBox::Cancel);
        action(w, "closeImage");
        QVERIFY(w.committed().dirty);
        answer(QMessageBox::Cancel);
        w.openPath(sample("test_card.jpg"));
        QCOMPARE(w.committed().history.size(), 1);
        answer(QMessageBox::Cancel);
        w.close();
        QVERIFY(w.isVisible());
        answer(QMessageBox::Discard);
        action(w, "closeImage");
        QTRY_VERIFY(!w.working());
        QVERIFY(w.committed().edited.isNull());
    }
    void controlMappings() {
        Studio w;
        w.show();
        pickFile(sample("test_card.ppm"));
        click(w, "emptyOpen");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().dimensions, QSize(2, 2));
        auto *ops = named<QComboBox>(w, "operation");
        const QStringList words{"brightness=0", "contrast=100", "saturation=100", "threshold=128",
                                "gray",         "invert",       "sepia",          "blur=1",
                                "sharpen",      "edges",        "pixelate=8",     "rotate=90",
                                "flip-h",       "flip-v",       "resize=2,2",     "fit=2,2",
                                "crop=0,0,2,2"};
        QCOMPARE(ops->count(), words.size());
        Editor expected;
        expected.open(sample("test_card.ppm"));
        for (int i = 0; i < ops->count(); ++i) {
            ops->setCurrentIndex(i);
            click(w, "apply");
            QTRY_VERIFY(!w.working());
            QCOMPARE(w.committed().history.last(), words[i]);
            QCOMPARE(w.displayedEdit(), expected.apply(words[i]).edited);
        }
        auto *presets = named<QComboBox>(w, "presets");
        const QStringList keys{"bw", "document", "thumbnail", "vintage"};
        QCOMPARE(presets->count(), keys.size());
        for (int i = 0; i < presets->count(); ++i) {
            presets->setCurrentIndex(i);
            click(w, "applyPreset");
            QTRY_VERIFY(!w.working());
            const auto f = expected.apply(keys[i]);
            QCOMPARE(w.committed().history, f.history);
            QCOMPARE(w.displayedEdit(), f.edited);
        }
    }
    void geometryAndStaleResult() {
        Studio w;
        w.show();
        w.openPath(sample("test_card.ppm"));
        QTRY_VERIFY(!w.working());
        auto *ops = named<QComboBox>(w, "operation");
        QCOMPARE(ops->count(), 17);
        ops->setCurrentIndex(ops->findData("crop"));
        named<QSpinBox>(w, "value0")->setValue(1);
        QVERIFY(!named<QPushButton>(w, "apply")->isEnabled());
        named<QSpinBox>(w, "value2")->setValue(1);
        QTRY_COMPARE(w.displayedEdit().size(), QSize(1, 2));
        click(w, "apply");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().dimensions, QSize(1, 2));
        QCOMPARE(w.displayedEdit().pixelColor(0, 0), QColor(255, 0, 0));
        ops->setCurrentIndex(ops->findData("rotate"));
        click(w, "apply");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().dimensions, QSize(2, 1));
        QCOMPARE(w.displayedEdit().pixelColor(1, 0), QColor(255, 0, 0));
        ops->setCurrentIndex(ops->findData("invert"));
        auto *timer = named<QTimer>(w, "previewTimer");
        timer->stop();
        // Queue old work and cancel before the GUI thread can receive its result.
        QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection);
        click(w, "cancelPreview");
        QTRY_VERIFY(!named<QPushButton>(w, "cancelPreview")->isEnabled());
        QCOMPARE(w.displayedEdit(), w.committed().edited);
        answer(QMessageBox::Discard);
        w.openPath(sample("test_card.png"));
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().dimensions, QSize(2, 2));
        QVERIFY(w.committed().history.isEmpty());
    }
    void unicodeExportAndProtection() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString input = dir.filePath(QString::fromUtf8(u8"ಕನ್ನಡ-é-星.png"));
        QVERIFY(QFile::copy(sample("test_card.png"), input));
        const auto original = bytes(input);
        Studio w;
        w.show();
        w.openPath(input);
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().dimensions, QSize(2, 2));
        named<QSpinBox>(w, "value0")->setValue(15);
        click(w, "apply");
        QTRY_VERIFY(!w.working());
        saveOnLeave({});
        action(w, "closeImage");
        QVERIFY(w.committed().dirty);
        QVERIFY(w.committed().undo);
        QString error;
        QTimer dismiss;
        dismiss.setInterval(20);
        connect(&dismiss, &QTimer::timeout, this, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box && box->icon() == QMessageBox::Warning) {
                error = box->text();
                box->accept();
            }
        });
        dismiss.start();
        saveOnLeave(input);
        action(w, "closeImage");
        QTRY_VERIFY(!error.isEmpty());
        QVERIFY(error.contains("new output filename"));
        QCOMPARE(bytes(input), original);
        QVERIFY(w.committed().dirty);
        QVERIFY(w.committed().undo);
        QCOMPARE(w.committed().history.size(), 1);
        const auto path = dir.filePath(QString::fromUtf8(u8"ರಫ್ತು-é-星.png"));
        pickFile(path);
        action(w, "save");
        QTRY_VERIFY(!w.working());
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!w.committed().dirty);
        Editor check;
        QCOMPARE(check.open(path).edited, w.committed().edited);
        QVERIFY(w.statusBar()->currentMessage().contains(QFileInfo(path).fileName()));
        click(w, "applyPreset");
        QTRY_VERIFY(!w.working());
        QVERIFY(w.committed().dirty);
        const auto ppm = dir.filePath("edited.ppm");
        pickFile(ppm, "PPM (*.ppm)");
        action(w, "save");
        QTRY_VERIFY(!w.working());
        QVERIFY(bytes(ppm).startsWith("P3"));
        const auto jpg = dir.filePath("edited.jpg");
        pickFile(jpg, "JPEG (*.jpg *.jpeg)");
        action(w, "save");
        QTRY_VERIFY(!w.working());
        QVERIFY2(bytes(jpg).startsWith(QByteArray::fromHex("ffd8")),
                 qPrintable(w.statusBar()->currentMessage() + " / " + error + " / " +
                            QDir(dir.path()).entryList(QDir::Files).join(", ")));
        error.clear();
        w.openPath(sample("not-an-image.png"));
        QTRY_VERIFY(!error.isEmpty());
        QCOMPARE(w.committed().history.size(), 2);
        click(w, "applyPreset");
        QTRY_VERIFY(!w.working());
        const auto last = dir.filePath("last.png");
        saveOnLeave(last);
        action(w, "closeImage");
        QTRY_VERIFY(w.committed().edited.isNull());
        QVERIFY(QFileInfo::exists(last));
    }
    void transactionFaults() {
        std::optional<Editor::Fault> fail;
        Editor e([&](Editor::Fault point) {
            if (fail == point) throw std::bad_alloc();
        });
        const auto original = e.open(sample("test_card.ppm"));
        const auto edited = e.apply("brightness=20");
        const auto rotated = e.apply("rotate=90");
        auto same = [](const Frame& a, const Frame& b) {
            return a.edited == b.edited && a.dimensions == b.dimensions &&
                   a.sourceDimensions == b.sourceDimensions && a.history == b.history &&
                   a.histogram == b.histogram && a.dirty == b.dirty && a.undo == b.undo;
        };
        // Preview and no-op observation do not consume undo. Each failed
        // mutation must leave the same image and the prior undo target intact.
        for (auto point : {Editor::Fault::Frame, Editor::Fault::History}) {
            fail = point;
            QVERIFY_EXCEPTION_THROWN(e.apply("document"), std::bad_alloc);
            QVERIFY_EXCEPTION_THROWN(e.undo(), std::bad_alloc);
            QVERIFY_EXCEPTION_THROWN(e.reset(), std::bad_alloc);
            QVERIFY_EXCEPTION_THROWN(e.open(sample("test_card.jpg")), std::bad_alloc);
            fail.reset();
            QCOMPARE(e.preview("brightness=0"), rotated.edited);
        }
        QVERIFY_EXCEPTION_THROWN(e.apply("crop=0,0,50,50"), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(e.preview("crop=0,0,50,50"), std::invalid_argument);
        auto undone = e.undo();
        auto expected = edited; expected.undo = false;
        QVERIFY(same(undone, expected));
        QVERIFY(same(e.undo(), expected));
        auto reset = e.reset();
        auto clean = original; clean.undo = true;
        QVERIFY(same(reset, clean));
        QVERIFY(same(e.undo(), expected));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY_EXCEPTION_THROWN(e.save(dir.filePath("missing/x.png")), std::runtime_error);
        QVERIFY(same(e.undo(), expected)); // no-op still dirty
        const auto path = dir.filePath(QString::fromUtf8(u8"é-星.png"));
        bool degraded = false;
        fail = Editor::Fault::ExportNotification;
        QCOMPARE(QDir::fromNativeSeparators(e.save(path, &degraded)), QDir::fromNativeSeparators(path));
        QVERIFY(degraded);
        fail.reset();
        auto saved = expected; saved.dirty = false;
        QVERIFY(same(e.undo(), saved));
        const auto before = bytes(path);
        QVERIFY(!before.isEmpty());
        e.apply("invert");
        QVERIFY_EXCEPTION_THROWN(e.save(path), std::filesystem::filesystem_error);
        QCOMPARE(bytes(path), before);
        QVERIFY(same(e.undo(), saved));
    }
    void completionFaults() {
        std::atomic<int> fail{-1};
        Studio w([&](Studio::Fault point) {
            if (fail.load() == static_cast<int>(point)) throw std::bad_alloc();
        });
        w.show();
        w.openPath(sample("test_card.ppm"));
        QTRY_VERIFY(!w.working());
        const auto original = w.committed();
        QTimer dismiss;
        dismiss.setInterval(10);
        connect(&dismiss, &QTimer::timeout, this, [] {
            if (auto* d = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) d->accept();
        });
        dismiss.start();
        auto* value = named<QSpinBox>(w, "value0");
        value->setValue(20);
        for (auto point : {Studio::Fault::BeforeQueue, Studio::Fault::BeforeWork}) {
            fail.store(static_cast<int>(point));
            click(w, "apply");
            QTRY_VERIFY(!w.working());
            QCOMPARE(w.committed().edited, original.edited);
            QVERIFY(!w.committed().dirty && !w.committed().undo);
            QVERIFY(w.committed().history.isEmpty());
        }
        fail.store(static_cast<int>(Studio::Fault::BeforeProjection));
        click(w, "apply");
        QTRY_VERIFY(!w.working());
        QVERIFY(w.committed().dirty && w.committed().undo);
        QCOMPARE(w.committed().history, QStringList{"brightness=20"});
        QCOMPARE(w.displayedEdit(), w.committed().edited);
        QCOMPARE(w.committed().edited.pixelColor(0,0), QColor(20,255,20));
        QVERIFY(w.statusBar()->currentMessage().contains("completed"));
        fail.store(-1);
        action(w, "undo");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().edited, original.edited);
        QVERIFY(!w.committed().dirty);
    }
    void exportCompletionFault() {
        std::atomic<bool> fail{false};
        Studio w({}, [&](Editor::Fault point) {
            if (fail.load() && point == Editor::Fault::ExportNotification) throw std::bad_alloc();
        });
        w.show();
        w.openPath(sample("test_card.ppm"));
        QTRY_VERIFY(!w.working());
        named<QSpinBox>(w,"value0")->setValue(15);
        click(w,"apply");
        QTRY_VERIFY(!w.working());
        QVERIFY(w.committed().dirty);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath(QString::fromUtf8(u8"é-星.png"));
        fail.store(true);
        pickFile(path);
        action(w,"save");
        QTRY_VERIFY(!w.working());
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!w.committed().dirty);
        QVERIFY(w.statusBar()->currentMessage().contains("Saved"));
        QVERIFY(w.statusBar()->currentMessage().contains("notification recovered"));
        Editor check;
        QCOMPARE(check.open(path).edited, w.committed().edited);
    }
    void queuedPreviewLifecycle() {
        Studio w;
        w.show();
        w.openPath(sample("test_card.ppm"));
        QTRY_VERIFY(!w.working());
        const auto original = w.committed();
        auto* value = named<QSpinBox>(w, "value0");
        auto* timer = named<QTimer>(w, "previewTimer");
        auto queue = [&] (int n) {
            value->setValue(n);
            timer->stop();
            QMetaObject::invokeMethod(timer,"timeout",Qt::DirectConnection);
        };
        queue(5); queue(10); queue(15);
        QTRY_COMPARE(w.displayedEdit().pixelColor(0,0), QColor(15,255,15));
        queue(20);
        click(w, "cancelPreview");
        QTRY_VERIFY(!named<QPushButton>(w,"cancelPreview")->isEnabled());
        QCOMPARE(w.displayedEdit(), original.edited);
        queue(25);
        click(w,"apply");
        QVERIFY(w.working());
        // Committed work cannot be closed mid-operation; user can retry when ready.
        QVERIFY(!w.close());
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().history, QStringList{"brightness=25"});
        QCOMPARE(w.displayedEdit(), w.committed().edited);
        queue(30); action(w,"undo");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().edited, original.edited);
        QCOMPARE(w.displayedEdit(), original.edited);
        queue(35); click(w,"apply");
        QTRY_VERIFY(!w.working());
        queue(40); action(w,"reset");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.displayedEdit(), original.edited);
        QVERIFY(!w.committed().dirty);
        queue(45); w.openPath(sample("test_card.jpg"));
        QTRY_VERIFY(!w.working());
        QVERIFY(w.committed().history.isEmpty());
        QCOMPARE(w.displayedEdit(), w.committed().edited);
        queue(50);
        w.close(); // clean session: allow exit, invalidate preview, join on destruction
        QTRY_VERIFY(!w.isVisible());
    }
    void displayedWorkflow() {
        const auto folder = qEnvironmentVariable("PF_STUDIO_EVIDENCE");
        if (folder.isEmpty())
            QSKIP("Desktop capture runs separately with PF_STUDIO_EVIDENCE.");
        QVERIFY(QGuiApplication::platformName() != "offscreen");
        QDir dir(folder);
        QVERIFY(dir.exists());
        Studio w;
        auto available = w.screen()->availableGeometry();
        w.resize(qMin(1050, available.width() - 40), qMin(620, available.height() - 70));
        w.show();
        w.raise();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto capture = [&](QWidget &widget, const QString &file) {
            QTest::qWait(850);
            const auto shot = widget.screen()->grabWindow(widget.winId());
            return !shot.isNull() && shot.save(dir.filePath(file + ".png"));
        };
        int index = 0;
        QTimer recorder;
        QString frames = qEnvironmentVariable("PF_STUDIO_FRAMES");
        if (!frames.isEmpty()) {
            connect(&recorder, &QTimer::timeout, this, [&] {
                if (QApplication::activeModalWidget())
                    return;
                w.screen()->grabWindow(w.winId()).save(
                    QDir(frames).filePath(QString("%1.png").arg(index++, 4, 10, QChar('0'))));
            });
            recorder.start(150);
        }
        QVERIFY(capture(w, "01-empty"));
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(sample("comparison/original.png"))});
        QDragEnterEvent enter(QPoint(40, 40), Qt::CopyAction, &mime, Qt::LeftButton,
                              Qt::NoModifier);
        QApplication::sendEvent(&w, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(40, 40), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&w, &drop);
        QTRY_VERIFY(!w.working());
        QVERIFY(!w.displayedEdit().isNull());
        click(w, "applyPreset");
        QTRY_VERIFY(!w.working());
        QVERIFY(capture(w, "02-loaded"));
        named<QSpinBox>(w, "value0")->setValue(40);
        QTRY_VERIFY(w.displayedEdit() != w.committed().edited);
        QVERIFY(capture(w, "03-adjustment"));
        click(w, "apply");
        QTRY_VERIFY(!w.working());
        named<QTabWidget>(w, "tabs")->setCurrentIndex(1);
        QVERIFY(capture(w, "04-history-histogram"));
        QTemporaryDir temp(QDir(qEnvironmentVariable("PF_STUDIO_CAPTURE_TEMP", QDir::tempPath()))
                               .filePath("PixelForge-XXXXXX"));
        QVERIFY(temp.isValid());
        pickFile(temp.filePath("studio-export.png"));
        action(w, "save");
        QTRY_VERIFY(!w.working());
        QVERIFY(!w.committed().dirty);
        QVERIFY(capture(w, "05-export"));
        bool captured = false;
        QTimer dismiss;
        connect(&dismiss, &QTimer::timeout, this, [&] {
            if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                dismiss.stop();
                captured = capture(*dialog, "06-error");
                dialog->accept();
            }
        });
        const auto previousDir = QDir::currentPath();
        QVERIFY(QDir::setCurrent(QStringLiteral(SAMPLE_DIR)));
        dismiss.start(50);
        w.openPath("not-an-image.png");
        QTRY_VERIFY(captured);
        QVERIFY(QDir::setCurrent(previousDir));
        recorder.stop();
    }
};

int main(int argc, char **argv) {
    // Exercise the real QFileDialog selection flow without platform-specific dialog automation.
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    StudioTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "studio.moc"
