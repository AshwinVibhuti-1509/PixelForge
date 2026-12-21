#pragma once
#include "Editor.hpp"
#include <QMainWindow>
#include <QThread>
#include <QTimer>
#include <array>
#include <atomic>
#include <functional>

class Canvas;
class HistogramView;
class QLabel;
class QComboBox;
class QSlider;
class QSpinBox;
class QPushButton;
class QStackedWidget;
class QListWidget;
class QFormLayout;
class Studio : public QMainWindow {
  public:
    enum class Fault { BeforeQueue, BeforeWork, BeforeProjection };
    using FaultHook = std::function<void(Fault)>;
    explicit Studio(FaultHook hook = {}, Editor::FaultHook editorHook = {});
    ~Studio() override;
    void openPath(const QString &);
    const Frame &committed() const { return current; }
    const QImage &displayedEdit() const { return temporary.isNull() ? current.edited : temporary; }
    bool working() const { return busy; }

  protected:
    void closeEvent(QCloseEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void resizeEvent(QResizeEvent *) override;

  private:
    Frame current;
    QImage source, temporary;
    QString filename;
    Editor editor;
    QThread thread;
    QObject *worker;
    QTimer debounce, completionTimer;
    struct Completion {
        std::atomic<bool> ready{false};
        bool failed = false;
        QString message = QStringLiteral("Operation failed (details unavailable).");
        std::function<void()> done;
    };
    std::shared_ptr<Completion> previewCompletion, jobCompletion;
    FaultHook fault;
    void queue(const std::shared_ptr<Completion>&, std::function<void()>);
    void collect();
    void reportFailure(const QString&);
    void syncInspector(qint64 elapsed);
    qint64 lastElapsed = 0;
    quint64 generation = 0;
    bool busy = false, previewActive = false, pendingPreview = false, allowExit = false;
    std::function<void()> afterSave;
    Canvas *canvas;
    QWidget *inspector;
    QStackedWidget *workspace;
    QComboBox *operation, *rotation, *presets;
    QSlider *slider;
    int category=0;
    std::array<QSpinBox *, 4> values{};
    QFormLayout *parameters;
    QPushButton *applyButton, *cancelButton;
    QPushButton *cropButton;
    QSpinBox *pixelX, *pixelY;
    QLabel *pixelText, *swatch, *neighbours;
    QPushButton *copyPixel;
    void clearPixel();
    QAction *editedView;
    void beginSelection(bool crop);
    void readPixel();
    RecipeDocument pipeline, pendingRecipe;
    bool recipeAligned = false;
    void processRecipe(RecipeDocument doc, bool previewOnly);
    QWidget *documentPanel();
    void openLab();
    QLabel *meta, *state, *duration;
    QListWidget *history;
    HistogramView *chart;
    QAction *openAction, *saveAction, *closeAction, *undoAction, *resetAction;
    QList<QAction *> viewActions;
    void layoutStudio();
    void commandCentre();
    void configure();
    QString token() const;
    bool valid() const;
    void changed();
    void preview();
    void cancelPreview();
    void refresh();
    void chooseOpen();
    void saveAs();
    void leave(std::function<void()> next);
    void closeImage();
    void error(const QString &);
    void job(const QString &, std::function<void()> work, std::function<void()> done);
    void updateFrame(const QString &, std::function<Frame()> work, std::function<void()> done = {});
};
