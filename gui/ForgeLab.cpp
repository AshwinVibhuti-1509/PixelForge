#include "Studio.hpp"
#include <QtWidgets>
#include <algorithm>
#include <cstdlib>

namespace {
QString rgb(const Pixel &p) {
    return QString("%1, %2, %3").arg(p.getRed()).arg(p.getGreen()).arg(p.getBlue());
}
void paintSample(QLabel *label,Pixel p, bool center) {
    label->setText(rgb(p));
    const QColor color(p.getRed(),p.getGreen(),p.getBlue());
    label->setAlignment(Qt::AlignCenter);
    label->setMinimumSize(100,38);
    label->setStyleSheet(QString("background:%1;color:%2;border:2px solid %3;")
        .arg(color.name(),qGray(color.rgb())>132?"#121417":"white",center?"#E8AF5B":"#353B42"));

}
void channels(QHBoxLayout *row,const QImage &image) {
    const QImage source=image.scaled(216,116,Qt::KeepAspectRatio,Qt::FastTransformation);
    for (int c=0;c<3;++c) {
        auto *stack=new QVBoxLayout;
        row->addLayout(stack,1);
        auto *name=new QLabel(QStringList{"Red","Green","Blue"}[c]);
        stack->addWidget(name);
        QImage plane(source.size(),QImage::Format_RGB32);
        for (int y=0;y<source.height();++y)
            for (int x=0;x<source.width();++x) {
                const QRgb px=source.pixel(x,y);
                plane.setPixel(x,y,qRgb(c==0?qRed(px):0,c==1?qGreen(px):0,c==2?qBlue(px):0));
            }
        auto *view=new QLabel;
        view->setObjectName(QString("channel%1").arg(c));
        view->setAccessibleName(name->text()+QObject::tr(" channel thumbnail"));
        view->setAlignment(Qt::AlignCenter);
        view->setMinimumHeight(116);
        view->setStyleSheet("background:#1C2025");
        view->setPixmap(QPixmap::fromImage(plane));
        stack->addWidget(view);
    }
}
struct Study {
    PixelReadout pixel;
    std::array<ConvolutionTrace,2> traces;
};
}
void Studio::openLab() {
    if (busy || filename.isEmpty()) return;
    const int x=pixelX->value(), y=pixelY->value();
    auto data=std::make_shared<Study>();
    job(tr("Reading native neighbourhood"),[this,x,y,data] {
        data->pixel=editor.pixel(x,y);
        data->traces={editor.trace(x,y,false),editor.trace(x,y,true)};
    },[this,data] {
        refresh();
        statusBar()->showMessage(tr("Change X and Y in Inspect to study another pixel"));
        auto *window=new QDialog(this);
        window->setAttribute(Qt::WA_DeleteOnClose);
        QDialog &dialog=*window;
        dialog.setObjectName("labDialog");
        dialog.setWindowTitle(tr("Forge Lab"));
        auto *parentLayout=new QVBoxLayout(&dialog);
        parentLayout->setContentsMargins(0,0,0,0);
        auto *scroll=new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto *bodyWidget=new QWidget;
        bodyWidget->setStyleSheet("QWidget#labBody {background:#121417;}");
        bodyWidget->setObjectName("labBody");
        scroll->setWidget(bodyWidget);
        parentLayout->addWidget(scroll);
        auto *layout=new QVBoxLayout(bodyWidget);
        layout->setSpacing(10);
        auto *heading=new QLabel(tr("Forge Lab"));
        heading->setObjectName("heading");
        layout->addWidget(heading);
        auto *nav=new QHBoxLayout;
        auto *col=new QSpinBox;
        auto *row=new QSpinBox;
        col->setObjectName("labX");
        row->setObjectName("labY");
        col->setRange(0,current.dimensions.width()-1);
        row->setRange(0,current.dimensions.height()-1);
        col->setValue(data->pixel.x);
        row->setValue(data->pixel.y);
        col->setPrefix("X  ");
        row->setPrefix("Y  ");
        col->setAccessibleName(tr("Pixel column"));
        row->setAccessibleName(tr("Pixel row"));
        nav->addWidget(col);
        nav->addWidget(row);
        auto *sample=new QPushButton(tr("Study pixel"));
        sample->setObjectName("labRead");
        sample->setDefault(true);
        nav->addWidget(sample);
        auto *colour=new QLabel;
        colour->setFixedSize(30,30);
        colour->setObjectName("labSwatch");
        nav->addWidget(colour);
        auto *sourceLabel=new QLabel;
        sourceLabel->setObjectName("labPixel");
        sourceLabel->setWordWrap(true);
        nav->addWidget(sourceLabel,1);
        layout->addLayout(nav);
        auto *strip=new QHBoxLayout;
        layout->addLayout(strip);
        channels(strip,current.edited);
        auto *mode=new QComboBox;
        mode->setObjectName("kernel");
        mode->setAccessibleName(tr("Spatial operator"));
        mode->addItems({tr("Sharpen"),tr("Edge detection")});
        auto *body=new QHBoxLayout;
        layout->addLayout(body);
        auto *left=new QVBoxLayout;
        auto *right=new QVBoxLayout;
        body->addLayout(left,3);
        body->addSpacing(10);
        body->addLayout(right,2);
        left->addWidget(new QLabel(tr("3 × 3 neighbourhood · nearest border pixel repeated")));
        right->addWidget(mode);
        auto *cells=new QGridLayout;
        auto *matrix=new QGridLayout;
        left->addLayout(cells);
        right->addLayout(matrix);
        for (int i=0;i<9;++i) {
            auto *cell=new QLabel;
            paintSample(cell,data->traces[0].neighbourhood[i],i==4);
            cells->addWidget(cell,i/3,i%3);
            auto *number=new QLabel;
            number->setAlignment(Qt::AlignCenter);
            number->setMinimumHeight(38);
            number->setStyleSheet(i==4?"background:#E8AF5B;color:#121417;font-weight:bold":"background:#353B42");
            matrix->addWidget(number,i/3,i%3);
        }
        auto *calc=new QLabel;
        calc->setTextInteractionFlags(Qt::TextSelectableByMouse);
        calc->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        calc->setObjectName("accumulations");
        layout->addWidget(calc);
        auto *result=new QLabel;
        result->setObjectName("labResult");
        result->setStyleSheet("color:#E8AF5B;font-weight:bold;");
        layout->addWidget(result);
        auto render=[=](int index) {
            const auto &p=data->pixel;
            const auto hex=QString::fromStdString(p.hex);
            sourceLabel->setText(tr("Full resolution (%1, %2)   %3   RGB %4").arg(p.x).arg(p.y).arg(hex,rgb(p.value)));
            colour->setStyleSheet("background:"+hex+";border:1px solid #E9EDF0;");
            colour->setAccessibleName(hex);
            const auto &trace=data->traces[index];
            for (int i=0;i<9;++i)
                static_cast<QLabel*>(matrix->itemAtPosition(i/3,i%3)->widget())->setText(QString::number(trace.kernel[i]));
            QStringList lines;
            for (int c=0;c<3;++c) {
                auto get=[&](int i){
                    const auto &v=trace.neighbourhood[i];
                    return c==0?v.getRed():c==1?v.getGreen():v.getBlue();
                };
                const int sum=trace.accumulated[c];
                const int value=index?std::abs(sum):sum;
                lines << QString("%1   %2 × %3 − %4 − %5 − %6 − %7 = %8    %9    clamp → %10")
                    .arg(QString("RGB").at(c)).arg(trace.kernel[4]).arg(get(4)).arg(get(3))
                    .arg(get(5)).arg(get(1)).arg(get(7)).arg(sum)
                    .arg(index?QString("abs → %1").arg(value):tr("signed")).arg(std::clamp(value,0,255));
            }
            calc->setText(lines.join('\n'));
            result->setText(tr("Resulting pixel     RGB %1").arg(rgb(trace.output)));
        };
        connect(mode,&QComboBox::currentIndexChanged,&dialog,render);
        render(0);
        auto *note=new QLabel(tr("Multiply the centre, then subtract left, right, top and bottom. Integer coefficients need no rounding. "
                                 "Each channel is clamped to 0–255. A fixed kernel takes O(1) work per pixel and O(width × height) for the image."));
        note->setWordWrap(true);
        layout->addWidget(note);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        parentLayout->addWidget(buttons);
        dialog.resize(std::min(790,screen()->availableGeometry().width()-32),std::min(650,screen()->availableGeometry().height()-32));
        connect(sample,&QPushButton::clicked,window,[=]{
            if (busy) return;
            const int cx=col->value(), cy=row->value();
            auto next=std::make_shared<Study>();
            QPointer<QDialog> guard(window);
            job(tr("Reading neighbourhood"),[this,cx,cy,next]{
                next->pixel=editor.pixel(cx,cy);
                next->traces={editor.trace(cx,cy,false),editor.trace(cx,cy,true)};
            },[=] {
                refresh();
                statusBar()->showMessage(tr("Committed pixel sampled"));
                if (!guard) return;
                *data=*next;
                pixelX->setValue(cx);
                pixelY->setValue(cy);
                for (int i=0;i<9;++i) {
                    auto *original=static_cast<QLabel*>(cells->itemAtPosition(i/3,i%3)->widget());
                    paintSample(original,data->traces[0].neighbourhood[i],i==4);
                }
                render(mode->currentIndex());
            });
        });
        dialog.open();
    });
}
