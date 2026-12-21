#include "Canvas.hpp"
#include <QMouseEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

Canvas::Canvas(QWidget *parent) : QWidget(parent) {
    setMinimumSize(200, 140);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Image comparison canvas"));
    setCursor(Qt::OpenHandCursor);
    setToolTip(tr("Drag to pan. Drag the split divider or focus the canvas and use arrow keys. Wheel zooms relative to Fit."));
}
void Canvas::showImages(QImage original, QImage edited, bool preview, bool coordinatesAligned) {
    before = std::move(original);
    after = std::move(edited);
    temporary = preview;
    aligned = coordinatesAligned && before.size()==after.size();
    limitPan();
    update();
}
void Canvas::setMode(Mode value) {endSelection(); mode=value;limitPan();update();}
void Canvas::resizeEvent(QResizeEvent *) {limitPan();}
void Canvas::limitPan() {
    const auto active=effectiveMode();
    const int w=active==Mode::SideBySide ? width()/2-24 : width()-24;
    const int h=height()-56;
    if (w<=0 || h<=0) return;
    auto limit=[&](const QImage &image) {
        if (image.isNull()) return;
        QSizeF scaled=image.size();
        scaled.scale(w,h,Qt::KeepAspectRatio);
        scaled*=zoom;
        auto bound=[](double viewport,double side) {
            return ((viewport+side)/2.-std::min({32.,side*.25,viewport*.25})-1.)/viewport;
        };
        const auto mx=bound(w,scaled.width()), my=bound(h,scaled.height());
        pan.setX(std::clamp(pan.x(),-mx,mx));
        pan.setY(std::clamp(pan.y(),-my,my));
    };
    if (active!=Mode::Edited) limit(before);
    if (active!=Mode::Original) limit(after);
}
QRectF Canvas::targetFor(QSize imageSize, QRect viewport) const {
    QSizeF size=imageSize;
    size.scale(viewport.size(),Qt::KeepAspectRatio);
    QRectF target(QPointF(),(size*zoom).expandedTo(QSizeF(1,1)));
    target.moveCenter(QPointF(viewport.center())+QPointF(pan.x()*viewport.width(),pan.y()*viewport.height()));
    return target;
}
void Canvas::selectRegion(QSize full, std::function<void(QRect)> finish) {
    dimensions=full;
    selection=std::move(finish);
    selecting=false;
    setCursor(Qt::CrossCursor);
    setFocus();
    update();
}
void Canvas::endSelection() {
    selecting=false;
    selection={};
    setCursor(Qt::OpenHandCursor);
    update();
}
QPoint Canvas::imagePoint(QPointF pos) const {
    const auto target=targetFor(after.size(),rect().adjusted(12,42,-12,-14));
    return {std::clamp(int((pos.x()-target.left())*dimensions.width()/target.width()),0,dimensions.width()-1),
            std::clamp(int((pos.y()-target.top())*dimensions.height()/target.height()),0,dimensions.height()-1)};
}
void Canvas::resetDivider() {divider=0.5;update();}
Canvas::Mode Canvas::effectiveMode() const {
    if(!aligned&&(mode==Mode::Vertical||mode==Mode::Horizontal))return Mode::SideBySide;
    return mode;
}
void Canvas::fit() {zoom=1;pan={};update();}
void Canvas::zoomBy(double factor) {zoom=std::clamp(zoom*factor,0.25,16.0);limitPan();update();}
void Canvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#121417"));
    const auto active=effectiveMode();
    const bool split=active==Mode::Vertical||active==Mode::Horizontal;
    const QRect area=rect().adjusted(12,42,-12,-14);
    auto draw=[&](const QImage& image,const QRect& viewport,const QRect& clip){
        if(image.isNull()||viewport.isEmpty()||clip.isEmpty())return;
        auto target=targetFor(image.size(),viewport);
        p.save();p.setClipRect(clip);p.drawImage(target,image);p.restore();
    };
    const QString edited=temporary?tr("Preview"):tr("After");
    auto title=[&](QRect region,const QString &label) {
        if (region.width()<6 || region.height()<5) return;
        p.save();
        p.setClipRect(region);
        p.setPen(QColor("#E9EDF0"));
        auto text=p.fontMetrics().elidedText(label,Qt::ElideRight,region.width());
        if (text.isEmpty() || text==QStringLiteral("…")) text=label.left(1);
        p.drawText(region,Qt::AlignCenter,text);
        p.restore();
    };
    auto header=[](QRect region){return QRect(region.x(),3,region.width(),34);};
    if(active==Mode::SideBySide){
        QRect left(0,0,width()/2,height()),right(width()/2,0,width()-width()/2,height());
        const QRect la=left.adjusted(12,42,-12,-14),ra=right.adjusted(12,42,-12,-14);
        draw(before,la,la);draw(after,ra,ra);title(header(la),tr("Before"));title(header(ra),edited);
        p.setPen(QColor("#353B42"));p.drawLine(width()/2,0,width()/2,height());
        if(mode!=active){p.setPen(QColor("#E8AF5B"));p.drawText(QRect(4,height()-17,width()-8,17),Qt::AlignCenter,p.fontMetrics().elidedText(tr("Geometry changed — side by side"),Qt::ElideRight,width()-8));}
    }else if(split&&!area.isEmpty()){
        const int x=area.x()+static_cast<int>(divider*area.width()),y=area.y()+static_cast<int>(divider*area.height());
        QRect first=area,second=area;
        if(active==Mode::Vertical){first.setRight(x-1);second.setLeft(x);}else{first.setBottom(y-1);second.setTop(y);}
        draw(before,area,first);draw(after,area,second);
        p.setPen(QPen(QColor("#E8AF5B"),2));p.setBrush(QColor("#1C2025"));
        if(active==Mode::Vertical){p.drawLine(x,area.top(),x,area.bottom());p.drawEllipse(QPoint(x,area.center().y()),8,8);title(header(first),tr("Before"));title(header(second),edited);}
        else{p.drawLine(area.left(),y,area.right(),y);p.drawEllipse(QPoint(area.center().x(),y),8,8);title(header(area),tr("Before · top"));title(QRect(area.x(),area.bottom()-1,area.width(),15),edited+tr(" · bottom"));}
    }else{draw(active==Mode::Original?before:after,area,area);title(header(area),active==Mode::Original?tr("Before"):edited);}
    if (selecting) {
        p.setPen(QPen(QColor("#E8AF5B"),2));
        p.setBrush(QColor(232,175,91,38));
        p.drawRect(QRectF(origin,last).normalized().intersected(targetFor(after.size(),area)));
    }
    p.setPen(QColor("#AEB7C1"));
    if (!split && width()>440 && (mode==active)) p.drawText(QRect(width()-90,0,82,36),Qt::AlignRight|Qt::AlignVCenter,
               zoom==1?tr("Fit"):tr("%1× Fit").arg(zoom,0,'f',2));
    if(hasFocus()){p.setPen(QPen(QColor("#A8C8FF"),2));p.setBrush(Qt::NoBrush);p.drawRect(rect().adjusted(1,1,-2,-2));}
}
void Canvas::mousePressEvent(QMouseEvent *e) {
    if(e->button()!=Qt::LeftButton)return;
    setFocus(Qt::MouseFocusReason);last=e->position();
    const auto active=effectiveMode();const QRect area=rect().adjusted(12,42,-12,-14);
    if (selection) {
        selecting=area.contains(last.toPoint()) && targetFor(after.size(),area).contains(last);
        origin=last;
        return;
    }
    draggingDivider=area.contains(last.toPoint())&&((active==Mode::Vertical&&std::abs(last.x()-(area.x()+divider*area.width()))<=12)||
        (active==Mode::Horizontal&&std::abs(last.y()-(area.y()+divider*area.height()))<=12));
    setCursor(draggingDivider?(active==Mode::Vertical?Qt::SplitHCursor:Qt::SplitVCursor):Qt::ClosedHandCursor);
}
void Canvas::mouseMoveEvent(QMouseEvent *e) {
    if(!(e->buttons()&Qt::LeftButton))return;
    if (selection) {last=e->position();update();return;}
    const QRect area=rect().adjusted(12,42,-12,-14);
    if(draggingDivider){const auto active=effectiveMode();
        if(active==Mode::Vertical)divider=std::clamp((e->position().x()-area.x())/std::max(1,area.width()),0.05,0.95);
        else if(active==Mode::Horizontal)divider=std::clamp((e->position().y()-area.y())/std::max(1,area.height()),0.05,0.95);
    }else{const QPointF delta=e->position()-last;pan+=QPointF(delta.x()/std::max(1,effectiveMode()==Mode::SideBySide?width()/2-24:width()-24),delta.y()/std::max(1,height()-56));}
    limitPan();last=e->position();update();
}
void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    draggingDivider=false;
    if (selection && selecting && e->button()==Qt::LeftButton) {
        auto done=std::move(selection);
        const QPoint a=imagePoint(origin), b=imagePoint(e->position());
        endSelection();
        done(QRect(QPoint(std::min(a.x(),b.x()),std::min(a.y(),b.y())),
                   QPoint(std::max(a.x(),b.x()),std::max(a.y(),b.y()))));
    }
    if (!selection) setCursor(Qt::OpenHandCursor);
}
void Canvas::wheelEvent(QWheelEvent *e) {if(e->angleDelta().y()!=0)zoomBy(e->angleDelta().y()>0?1.25:0.8);e->accept();}
void Canvas::keyPressEvent(QKeyEvent* e) {
    if (e->key()==Qt::Key_Escape && selection) {endSelection();return;}
    const auto active=effectiveMode();const int k=e->key();
    if((active==Mode::Vertical&&(k==Qt::Key_Left||k==Qt::Key_Right))||
       (active==Mode::Horizontal&&(k==Qt::Key_Up||k==Qt::Key_Down))){divider=std::clamp(divider+((k==Qt::Key_Left||k==Qt::Key_Up)?-0.025:0.025),0.05,0.95);update();e->accept();return;}
    QWidget::keyPressEvent(e);
}
void HistogramView::paintEvent(QPaintEvent *) {
    QPainter p(this);p.fillRect(rect(),QColor("#121417"));
    std::uint64_t peak=0;
    for(const auto& channel:bins)peak=std::max(peak,*std::max_element(channel.begin(),channel.end()));
    const QRect plot=rect().adjusted(6,18,-6,-20);
    if(plot.isEmpty())return;
    p.setPen(QColor("#AEB7C1"));p.drawText(6,13,tr("R / G / B"));p.drawText(6,height()-4,QStringLiteral("0"));p.drawText(QRect(0,height()-18,width()-5,18),Qt::AlignRight,QStringLiteral("255"));
    p.setPen(QColor("#353B42"));p.drawLine(plot.bottomLeft(),plot.bottomRight());
    if(!peak)return;
    const QColor colors[]{QColor("#F18B85"),QColor("#8BD3A7"),QColor("#8AB8FF")};
    p.setRenderHint(QPainter::Antialiasing);p.setClipRect(plot);
    for(int c=0;c<3;++c){QPainterPath path;for(int i=0;i<256;++i){const QPointF point(plot.left()+i*(plot.width()-1)/255.0,plot.bottom()-(plot.height()-1)*(static_cast<double>(bins[c][i])/peak));if(i==0)path.moveTo(point);else path.lineTo(point);}p.setPen(QPen(colors[c],1.5));p.drawPath(path);}
}
