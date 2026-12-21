#pragma once
#include "EditingSession.hpp"
#include "Histogram.hpp"
#include "PixelAnalysis.hpp"
#include "RecipeDocument.hpp"
#include <QImage>
#include <QStringList>
#include <memory>
#include <utility>

// Only the serial worker thread uses Editor. Frames own their RGB buffers.
QImage displayImage(const Image &image);
struct Frame {
    QImage edited, original;
    QSize dimensions, sourceDimensions;
    Histogram histogram{};
    QStringList history;
    bool dirty = false, undo = false, aligned = true;
};
class Editor {
  public:
    enum class Fault { Frame, History, ExportNotification };
    using FaultHook = std::function<void(Fault)>;
    explicit Editor(FaultHook hook = {}) : fault(std::move(hook)) {}
    Frame open(const QString &path);
    Frame apply(const QString &token);
    Frame applyRecipe(const Recipe &recipe);
    QImage previewRecipe(const Recipe &recipe) const;
    Frame undo();
    Frame reset();
    QString save(const QString &path, bool* notificationDegraded = nullptr);
    QImage preview(const QString &token) const;
    PixelReadout originalPixel(int x, int y) const { return inspectPixel(session->original(), x, y); }
    PixelReadout pixel(int x, int y) const { return inspectPixel(session->image(), x, y); }
    ConvolutionTrace trace(int x,int y,bool edges) const { return traceSpatial(session->image(),x,y,edges); }
    void close() { session.reset(); }

  private:
    Frame frame(const Image& image, const Image& original,
                const std::vector<std::string>& history, bool dirty, bool undo) const;
    void inject(Fault point) const { if (fault) fault(point); }
    FaultHook fault;
    std::unique_ptr<EditingSession> session;
};
