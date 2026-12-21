#pragma once
#include "Histogram.hpp"
#include <QImage>
#include <QWidget>
#include <functional>

class Canvas : public QWidget {
  public:
    explicit Canvas(QWidget *parent = nullptr);
    enum class Mode { SideBySide, Original, Edited, Vertical, Horizontal };
    void showImages(QImage original, QImage edited, bool preview, bool aligned = true);
    void setMode(Mode value);
    void resetDivider();
    Mode effectiveMode() const;
    double dividerPosition() const { return divider; }
    void zoomBy(double factor);
    void fit();
    void selectRegion(QSize full, std::function<void(QRect)> finish);
    void endSelection();

  protected:
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

  private:
    QImage before, after;
    bool temporary = false, aligned = false, draggingDivider = false;
    Mode mode = Mode::SideBySide;
    double divider = 0.5;
    double zoom = 1;
    QPointF pan, last;
    void limitPan();
    QRectF targetFor(QSize size, QRect viewport) const;
    QPoint imagePoint(QPointF pos) const;
    QSize dimensions;
    std::function<void(QRect)> selection;
    QPointF origin;
    bool selecting = false;
};
class HistogramView : public QWidget {
  public:
    using QWidget::QWidget;
    void setBins(const Histogram &value) {
        bins = value;
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    Histogram bins{};
};
