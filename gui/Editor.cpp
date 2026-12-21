#include "Editor.hpp"
#include "Output.hpp"
#include "PixelAnalysis.hpp"
#include <stdexcept>
#include <type_traits>

namespace {
std::filesystem::path nativePath(const QString &text) {
#ifdef Q_OS_WIN
    return std::filesystem::path(text.toStdWString());
#else
    return std::filesystem::u8path(text.toUtf8().toStdString());
#endif
}
QSize dimensions(const Image &image) { return {image.getWidth(), image.getHeight()}; }
QSize displaySize(QSize source) {
    QSize size = source;
    if (size.width() > 1440 || size.height() > 1440) {
        size.scale(1440, 1440, Qt::KeepAspectRatio);
        size = size.expandedTo(QSize(1, 1));
    }
    return size;
}
} // namespace

QImage displayImage(const Image &image) {
    const QSize source = dimensions(image);
    if (source.isEmpty())
        return {};
    const QSize size = displaySize(source);
    QImage result(size, QImage::Format_RGB888);
    if (result.isNull())
        throw std::bad_alloc();
    for (int y = 0; y < size.height(); ++y) {
        auto *out = result.scanLine(y);
        for (int x = 0; x < size.width(); ++x) {
            const auto &p = image.getPixel(x * source.width() / size.width(),
                                           y * source.height() / size.height());
            *out++ = static_cast<uchar>(p.getRed());
            *out++ = static_cast<uchar>(p.getGreen());
            *out++ = static_cast<uchar>(p.getBlue());
        }
    }
    return result;
}
static_assert(std::is_nothrow_move_constructible_v<Frame>);
static_assert(std::is_nothrow_move_assignable_v<Frame>);
Frame Editor::frame(const Image& image, const Image& original,
                    const std::vector<std::string>& history, bool dirty, bool undo) const {
    inject(Fault::Frame);
    Frame f;
    f.dimensions = dimensions(image);
    f.sourceDimensions = dimensions(original);
    f.edited = displayImage(image);
    f.histogram = rgbHistogram(image);
    inject(Fault::History);
    for (const auto &step : history)
        f.history << QString::fromStdString(step);
    f.aligned = preservesCoordinates(history);
    f.dirty = dirty;
    f.undo = undo;
    return f;
}
Frame Editor::open(const QString &path) {
    Image loaded;
    std::string error;
    if (!Image::loadImage(nativePath(path), loaded, error))
        throw std::runtime_error(error);
    auto next = std::make_unique<EditingSession>(std::move(loaded));
    Frame f = frame(next->image(), next->original(), next->history(), next->dirty(), next->canUndo());
    f.original = f.edited;
    session.swap(next);
    return f;
}
Frame Editor::apply(const QString &token) {
    return applyRecipe(makeRecipe({token.toStdString()}));
}
QImage Editor::previewRecipe(const Recipe &recipe) const {
    auto image=session->image();
    recipe.pipeline.apply(image);
    return displayImage(image);
}
Frame Editor::applyRecipe(const Recipe &recipe) {
    Frame f;
    session->apply(recipe, [&](const auto& image, const auto& history, bool dirty, bool undo) {
        f = frame(image, session->original(), history, dirty, undo);
    });
    return f;
}
Frame Editor::undo() {
    Frame f;
    session->undo([&](const auto& image, const auto& history, bool dirty, bool undo) {
        f = frame(image, session->original(), history, dirty, undo);
    });
    return f;
}
Frame Editor::reset() {
    Frame f;
    session->reset([&](const auto& image, const auto& history, bool dirty, bool undo) {
        f = frame(image, session->original(), history, dirty, undo);
    });
    return f;
}
QString Editor::save(const QString &path, bool* notificationDegraded) {
    // Prepare both the native destination and its Qt representation BEFORE publication.
    const auto destination = std::filesystem::absolute(nativePath(path));
    auto display = QString::fromUtf8(destination.u8string().c_str());
    if (notificationDegraded) *notificationDegraded = false;
    session->saveAs(destination);
    // Publication is irreversible. Notification faults cannot become save failures.
    try { inject(Fault::ExportNotification); }
    catch (...) { if (notificationDegraded) *notificationDegraded = true; }
    return display;
}
QImage Editor::preview(const QString &token) const {
    const Image &committed = session->image();
    const QSize full = dimensions(committed), size = displaySize(full);
    const QString operation = token.section('=', 0, 0);
    const bool pointwise = operation == "brightness" || operation == "contrast" ||
                           operation == "saturation" || operation == "threshold" ||
                           operation == "gray" || operation == "invert" || operation == "sepia";
    // A pointwise operation commutes with nearest-neighbour display sampling.
    // Spatial and geometry recipes need the original neighbourhoods and coordinates.
    Image temporary;
    if (pointwise && size != full) {
        temporary = Image(size.width(), size.height());
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x)
                temporary.setPixel(x, y,
                                   committed.getPixel(x * full.width() / size.width(),
                                                      y * full.height() / size.height()));
    } else {
        temporary = committed;
    }
    makeRecipe({token.toStdString()}).pipeline.apply(temporary);
    return displayImage(temporary);
}
