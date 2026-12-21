#include "Studio.hpp"
#include "Canvas.hpp"
#include "BatchStudio.hpp"
#include "RecipePanel.hpp"
#include <QtTest>
#include <QtWidgets>
#include <cmath>

namespace {
QString sample(){return QStringLiteral(SAMPLE_DIR "/comparison/original.png");}
template<class T> T *get(QWidget &w, const char *key) {
    auto *v=w.findChild<T*>(key);
    if (!v) qFatal("Control absent: %s",key);
    return v;
}
void press(QWidget &w,const char *key){get<QPushButton>(w,key)->click();}
void selectOp(QWidget &w,QString name){
    auto *op=get<QComboBox>(w,"operation");
    op->setCurrentIndex(op->findData(name));
}
void drag(QWidget &w,QPoint start,QPoint end){
    QTest::mousePress(&w,Qt::LeftButton,{},start);
    QMouseEvent move(QEvent::MouseMove,QPointF(end),QPointF(w.mapToGlobal(end)),Qt::NoButton,Qt::LeftButton,{});
    QApplication::sendEvent(&w,&move);
    QTest::mouseRelease(&w,Qt::LeftButton,{},end);
}
QByteArray bytes(QString path){
    QFile f(path);
    return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};
}
void shot(QWidget &w,QString file){
    auto dir=qEnvironmentVariable("PF_DISPLAY");
    if (dir.isEmpty()) return;
    QTest::qWait(90);
    auto picture=w.screen()->grabWindow(w.winId());
    QVERIFY(!picture.isNull());
    qInfo()<<file<<w.size()<<picture.size()<<w.devicePixelRatioF();
    QVERIFY(picture.save(dir+"/"+file+".png"));
}
}
class Refinement : public QObject {
    Q_OBJECT
private slots:
    void categoriesAndPreviews(){
        Studio w;
        w.show();w.openPath(sample());
        QTRY_VERIFY(!w.working());
        auto *op=get<QComboBox>(w,"operation");
        auto *list=qobject_cast<QListView*>(op->view());
        QVERIFY(list);
        get<QSpinBox>(w,"value0")->setValue(77);
        QMetaObject::invokeMethod(get<QTimer>(w,"previewTimer"),"timeout",Qt::DirectConnection);
        press(w,"category1");
        QCOMPARE(op->currentData().toString(),QString("blur"));
        QVERIFY(list->isRowHidden(0) && !list->isRowHidden(8));
        selectOp(w,"sharpen");
        press(w,"category2");
        selectOp(w,"crop");
        QVERIFY(get<QPushButton>(w,"drawCrop")->isVisible());
        press(w,"category3");
        QVERIFY(!op->isVisible());
        auto *presets=get<QComboBox>(w,"presets");
        QVERIFY(presets->isVisible());
        presets->setCurrentIndex(2);
        QTRY_COMPARE(w.displayedEdit().width(),256);
        press(w,"category0");
        press(w,"cancelPreview");
        QTRY_VERIFY(!get<QPushButton>(w,"cancelPreview")->isEnabled());
        QCOMPARE(w.displayedEdit(),w.committed().edited);
        QVERIFY(!w.committed().dirty);
    }
    void directories(){
        QTemporaryDir temp;
        QDir dir(temp.path());
        QVERIFY(dir.mkdir("scan-é"));
        QVERIFY(dir.cd("scan-é"));
        QVERIFY(dir.mkdir("sub"));
        QVERIFY(QFile::copy(sample(),dir.filePath("sub/nested.png")));
        QVERIFY(QFile::copy(sample(),dir.filePath("ignored.txt")));
        BatchStudio b(nullptr);
        b.show();
        auto *files=get<QListWidget>(b,"batchFiles");
        auto *feedback=get<QLabel>(b,"batchResult");
        auto *start=get<QPushButton>(b,"batchRun");
        auto *output=get<QLineEdit>(b,"batchFolder");
        b.addFolder(dir.filePath("absent"));
        QTRY_VERIFY(start->isEnabled());
        QVERIFY(feedback->text().contains("Cannot read"));
        b.addFolder(dir.path());
        QTRY_VERIFY(start->isEnabled());
        QVERIFY(feedback->text().contains("No supported"));
        for(auto name:{"é.PNG","B.jpeg","a.PpM","Z.jpg"}) QVERIFY(QFile::copy(sample(),dir.filePath(name)));
        output->setText(dir.path());
        b.addFolder(dir.path());
        QCOMPARE(files->count(),0);
        output->clear();
        for(int pass=1;pass<=2;++pass){
            b.addFolder(dir.path());
            QTRY_VERIFY(start->isEnabled());
            QCOMPARE(files->count(),pass*4);
            QCOMPARE(files->item(0)->text(),QString("B.jpeg"));
            QCOMPARE(files->item(3)->text(),QString("é.PNG"));
        }
        output->setText(dir.path());
        start->click();
        QVERIFY(feedback->text().contains("matches"));
        output->clear();
        b.addFiles(QStringList(9990,sample()));
        b.addFolder(dir.path());
        QTRY_VERIFY(start->isEnabled());
        QCOMPARE(files->count(),9998);
        QVERIFY(feedback->text().contains("10,000"));
        b.addFiles({sample(),sample()});
        QCOMPARE(files->count(),10000);
        b.addFiles({sample()});
        QCOMPARE(files->count(),10000);
    }
    void structuredSteps(){
        RecipePanel panel(nullptr,{},true,"gray");
        panel.show();
        auto *op=get<QComboBox>(panel,"recipeOperation");
        auto *v=get<QSpinBox>(panel,"param0");
        auto choose=[&](QString key){op->setCurrentIndex(op->findData(key));};
        choose("brightness");v->setValue(-250);press(panel,"addStep");
        choose("contrast");QCOMPARE(v->suffix(),QString("%"));v->setValue(120);press(panel,"addStep");
        choose("blur");QCOMPARE(v->maximum(),50);v->setValue(4);press(panel,"addStep");
        choose("rotate");get<QComboBox>(panel,"recipeAngle")->setCurrentIndex(2);press(panel,"addStep");
        choose("resize");v->setValue(100);get<QSpinBox>(panel,"param1")->setValue(200);press(panel,"addStep");
        choose("crop");v->setValue(4);get<QSpinBox>(panel,"param1")->setValue(3);
        get<QSpinBox>(panel,"param2")->setValue(20);get<QSpinBox>(panel,"param3")->setValue(24);
        press(panel,"addStep");
        auto *steps=get<QListWidget>(panel,"steps");
        steps->item(0)->setCheckState(Qt::Unchecked);
        steps->setCurrentRow(1);
        QCOMPARE(v->value(),120);
        v->setValue(150);press(panel,"editStep");
        QTemporaryDir dir;
        auto a=dir.filePath("a.pfr"),b=dir.filePath("b.pfr");
        QVERIFY(panel.saveTo(a));
        QVERIFY(panel.loadFrom(a));
        QVERIFY(panel.saveTo(b));
        QCOMPARE(bytes(a),bytes(b));
        QCOMPARE(bytes(a),QByteArray("PIXELFORGE-RECIPE 1\n0 brightness=-250\n1 contrast=150\n1 blur=4\n1 rotate=270\n1 resize=100,200\n1 crop=4,3,20,24\n"));
        QVERIFY(!panel.saveTo(a));
    }
    void documentAndGeometry(){
        Studio w;
        w.show();w.openPath(sample());
        QTRY_VERIFY(!w.working());
        auto *tabs=get<QTabWidget>(w,"tabs");
        tabs->setCurrentIndex(2);
        get<QSpinBox>(w,"paperBrightness")->setValue(11);
        get<QCheckBox>(w,"paperGray")->setChecked(false);
        press(w,"applyDoc");
        QTRY_VERIFY(!w.working());
        QCOMPARE(w.committed().history.first(),QString("brightness=11"));
        QVERIFY(!w.committed().history.contains("gray"));
        press(w,"documentPreset");
        QCOMPARE(get<QSpinBox>(w,"paperBrightness")->value(),0);
        QVERIFY(get<QCheckBox>(w,"paperGray")->isChecked());
        for (auto key:{"doc-crop","doc-resize","doc-rotate"}){
            tabs->setCurrentIndex(2);
            press(w,key);
            QCOMPARE(tabs->currentIndex(),0);
            QCOMPARE(get<QComboBox>(w,"operation")->currentData().toString(),QString(key).mid(4));
        }
        press(w,"apply");QTRY_VERIFY(!w.working());
        QVERIFY(!w.committed().aligned);
        tabs->setCurrentIndex(1);
        press(w,"readPixel");QTRY_VERIFY(!w.working());
        QVERIFY(get<QLabel>(w,"pixelResult")->text().contains("unavailable"));
    }
    void splitRendering(){
        Canvas c;c.show();
        QImage a(40,40,QImage::Format_RGB32),b=a;
        a.fill(Qt::red); b.fill(Qt::blue);
        auto ink=[](const QImage &im,QRect region){
            int total=0;
            for(int x=region.left();x<=region.right();++x)
                for(int y=region.top();y<=region.bottom();++y)
                    if (im.pixelColor(x,y).lightness()>130) ++total;
            return total;
        };
        for(int width:{264,820}){
            c.resize(width,450);
            c.showImages(a,b,false,true);
            c.setMode(Canvas::Mode::Vertical);
            for(int position:{5,50,95}){
                c.resetDivider();
                const auto key=position<50?Qt::Key_Left:Qt::Key_Right;
                for(int i=0;i<std::abs(position-50)*2/5;++i) QTest::keyClick(&c,key);
                auto im=c.grab().toImage();
                int x=12+int((width-24)*c.dividerPosition());
                QVERIFY(ink(im,{12,3,x-12,34})>0);
                QVERIFY(ink(im,{x,3,width-12-x,34})>0);
                if(position!=50) QVERIFY(ink(im,{width/2-14,3,28,34})<150);
                QCOMPARE(im.pixelColor(x,100),QColor("#E8AF5B"));
                c.showImages(a,b,true,true);
                const auto changed=c.grab().toImage();
                QCOMPARE(im.copy(12,3,x-12,34),changed.copy(12,3,x-12,34));
                if (width==820 && position<95) QVERIFY(im!=changed);
                c.showImages(a,b,false,true);
            }
            c.setMode(Canvas::Mode::Horizontal);
            c.resetDivider();
            auto im=c.grab().toImage();
            QCOMPARE(im.pixelColor(width/2,155),QColor(Qt::red));
            QCOMPARE(im.pixelColor(width/2,325),QColor(Qt::blue));
            QVERIFY(ink(im,{12,3,width-24,34})>0);
            QVERIFY(ink(im,{12,435,width-24,15})>0);
            c.showImages(a,b,false,false);
            QCOMPARE(c.effectiveMode(),Canvas::Mode::SideBySide);
        }
    }
    void boundedPan(){
        Canvas c;c.resize(650,460);c.show();
        QImage a(100,80,QImage::Format_RGB32);a.fill(Qt::red);
        c.showImages(a,a,false,true);
        for (auto mode:{Canvas::Mode::Original,Canvas::Mode::Edited,Canvas::Mode::SideBySide,
                       Canvas::Mode::Horizontal,Canvas::Mode::Vertical}){
            c.setMode(mode);
            for (double factor:{16.,0.01,4.}) {
                c.zoomBy(factor);
                for (int sign:{1,-1}){
                    drag(c,{82,90},{sign*9000,sign*8000});
                    c.resize(sign==1?QSize(364,260):QSize(650,460));
                    QApplication::processEvents();
                    auto im=c.grab().toImage();
                    int n=0;
                    for (int y=42;y<c.height()-14;y+=2)
                        for(int x=12;x<c.width()-12;x+=2)
                            n+=im.pixelColor(x,y)==QColor(Qt::red);
                    QVERIFY(n>0);
                }
            }
            c.fit();
        }
        c.setMode(Canvas::Mode::Edited);c.zoomBy(2);
        drag(c,{90,100},{191,100});
        QRect chosen;
        c.selectRegion({100,80},[&](QRect r){chosen=r;});
        drag(c,{425,243},{525,343});
        QCOMPARE(chosen.topLeft(),QPoint(50,40));
        QCOMPARE(chosen.size(),QSize(10,10));
        c.selectRegion({100,80},[&](QRect r){chosen=r;});
        drag(c,{425,243},{425,243});
        QCOMPARE(chosen,QRect(50,40,1,1));
    }
    void fullPixel(){
        QTemporaryDir dir;
        auto file=dir.filePath("constructed.png");
        QImage image(2049,111,QImage::Format_RGB888);
        image.fill(Qt::black);
        image.setPixelColor(2048,110,QColor(250,11,0));
        QVERIFY(image.save(file));
        Studio w; w.show();w.openPath(file);QTRY_VERIFY(!w.working());
        selectOp(w,"invert");press(w,"apply");QTRY_VERIFY(!w.working());
        get<QTabWidget>(w,"tabs")->setCurrentIndex(1);
        get<QSpinBox>(w,"pixelX")->setValue(2048);get<QSpinBox>(w,"pixelY")->setValue(110);
        press(w,"readPixel");QTRY_VERIFY(!w.working());
        auto text=get<QLabel>(w,"pixelResult")->text();
        for (auto word:{"(2048, 110)","#05F4FF","#FA0B00","-245, +233, +255","5, 244, 255"})
            QVERIFY2(text.contains(word),qPrintable(text));
        QCOMPARE(get<QLabel>(w,"pixelGrid")->pixmap().toImage().pixelColor(36,36),QColor(5,244,255));
        press(w,"copyPixel");QCOMPARE(QApplication::clipboard()->text(),QString("#05F4FF"));
    }
    void responsive(){
        const auto display=qEnvironmentVariable("PF_DISPLAY");
        if (!display.isEmpty()) QCOMPARE(QGuiApplication::platformName(),QString("xcb"));
        Studio w;
        w.show();
        QTRY_VERIFY(w.isVisible());
        auto *tabs=get<QTabWidget>(w,"tabs");
        auto *area=get<QScrollArea>(w,"inspectorScroll");
        auto *canvas=dynamic_cast<Canvas*>(get<QWidget>(w,"canvas"));
        QVERIFY(canvas);
        QTemporaryDir dir;
        const bool scaled=w.devicePixelRatioF()>1.1;
        if (scaled) {
            auto font=w.font();
            font.setPointSizeF(font.pointSizeF()*1.1);
            w.setFont(font);
            qInfo()<<"Simulated larger font"<<font.pointSizeF();
        }
        auto longPath=dir.filePath(QString(176,'w')+"-é.png");
        QVERIFY(QFile::copy(sample(),longPath));
        w.openPath(longPath);
        QTRY_VERIFY(!w.working());
        QVERIFY(w.windowTitle().contains("é.png"));

        const auto sizes=scaled?QList<QSize>{{1024,576}}:QList<QSize>{{1920,1080},{1440,900},{1280,720},{1024,640},{620,690}};
        int change=30;
        for(auto size:sizes) {
            w.resize(size);
            QCoreApplication::processEvents();
            QCOMPARE(w.size(),size);
            tabs->setCurrentIndex(0);
            press(w,"category0");
            get<QSpinBox>(w,"value0")->setValue(++change);
            QTRY_VERIFY(w.displayedEdit()!=w.committed().edited);
            canvas->setMode(Canvas::Mode::Vertical);
            canvas->resetDivider();
            for(int i=0;i<9;++i) QTest::keyClick(canvas,Qt::Key_Right);
            shot(w,QString("adjust-%1").arg(size.width()));
            press(w,"cancelPreview");
            tabs->setCurrentIndex(1);
            press(w,"readPixel");QTRY_VERIFY(!w.working());
            area->ensureWidgetVisible(get<QPushButton>(w,"copyPixel"));
            QCoreApplication::processEvents();
            QVERIFY(area->viewport()->rect().intersects(QRect(get<QPushButton>(w,"copyPixel")->mapTo(area->viewport(),QPoint()),get<QPushButton>(w,"copyPixel")->size())));
            if (size.width()<=1024 || size.width()==1440) shot(w,QString("inspect-%1").arg(size.width()));
            if (size.width()==620) {
                QVERIFY(area->verticalScrollBar()->maximum()>0);
                area->verticalScrollBar()->setValue(area->verticalScrollBar()->maximum());
                shot(w,"inspector-scroll");
                area->verticalScrollBar()->setValue(0);
            }
            tabs->setCurrentIndex(2);
            area->verticalScrollBar()->setValue(0);
            if(size.width()==1280 || scaled) shot(w,"document");
            QVERIFY(canvas->width()>=200 && canvas->height()>=140);
            QVERIFY(area->verticalScrollBar()->maximum()>=0);
        }
        w.resize(1024,580);
        auto checkDialog=[&](QDialog &d,QString name){
            d.show();
            QTest::qWait(50);
            qInfo()<<name<<d.size()<<d.minimumSizeHint();
            QVERIFY(d.width()<=1024 && d.height()<=576);
            for(auto *b:d.findChildren<QPushButton*>())
                if(b->isVisible()) QVERIFY(d.rect().contains(b->mapTo(&d,b->rect().center())));
            shot(d,name);
            d.close();
        };
        RecipePanel recipe(&w,RecipeDocument{{{true,"gray"},{true,"crop=0,0,80,90"}}},true,"gray");
        checkDialog(recipe,"recipe");
        BatchStudio batch(&w);
        batch.addFiles({longPath});
        checkDialog(batch,"batch");
        w.activateWindow(); QTRY_VERIFY(w.isActiveWindow());
        get<QAction>(w,"lab")->trigger();
        QTRY_VERIFY(QApplication::activeModalWidget());
        auto *lab=QApplication::activeModalWidget();
        get<QSpinBox>(*lab,"labX")->setValue(269);
        get<QSpinBox>(*lab,"labY")->setValue(44);
        press(*lab,"labRead");
        QTRY_VERIFY(!w.working());
        get<QComboBox>(*lab,"kernel")->setCurrentIndex(1);
        shot(*lab,"laboratory");
        qInfo()<<"Lab size"<<lab->size();
        QVERIFY(lab->height()<=w.screen()->availableGeometry().height());
        lab->close();
        w.activateWindow();
        QTRY_VERIFY(w.isActiveWindow());
        tabs->setCurrentIndex(1);
        auto *x=get<QSpinBox>(w,"pixelX");
        x->setFocus();QTRY_VERIFY(x->hasFocus());
        QTest::keyClick(x,Qt::Key_Tab);
        auto *focus=get<QSpinBox>(w,"pixelY");
        QVERIFY(focus->hasFocus());
        QTimer::singleShot(120,&w,[]{
            if (auto *modal=QApplication::activeModalWidget()) modal->close();
        });
        get<QAction>(w,"recipes")->trigger();
        QTRY_VERIFY(focus->hasFocus());
        bool bounded=false;
        QTimer dismiss;
        connect(&dismiss,&QTimer::timeout,this,[&]{
            if(auto *error=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                dismiss.stop();
                bounded=error->width()<1024 && error->height()<570;
                shot(*error,"error");
                error->accept();
            }
        });
        dismiss.start(50);
        w.openPath(dir.filePath(QString(210,'a')+".png"));
        QTRY_VERIFY(!w.working());
        QVERIFY(bounded);
        QVERIFY(!w.committed().edited.isNull());
    }
    void publicationAndLimits(){
        Image strip(Image::maxSide,1);
        strip.setPixel(Image::maxSide-1,0,Pixel(1,2,3));
        QCOMPARE(displayImage(strip).size(),QSize(1440,1));
        QCOMPARE(inspectPixel(strip,Image::maxSide-1,0).hex,std::string("#010203"));
        QVERIFY_EXCEPTION_THROWN(Image(Image::maxSide+1,1),std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(Image(6000,4001),std::invalid_argument);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        std::atomic<bool> cancelled{false};
        const auto src=std::filesystem::u8path(sample().toStdString());
        const auto dest=std::filesystem::u8path(dir.path().toStdString());
        auto report=processQueue({src,src,src},dest,".png",makeRecipe({"gray"}),cancelled,
            [&](const QueueEntry &,std::size_t n,std::size_t) {
                if (n==1) {cancelled=true;throw std::runtime_error("observer failure");}
            });
        QVERIFY(report.entries.front().state==QueueState::Published);
        QCOMPARE(report.notificationFailures,size_t(1));
        QVERIFY(report.entries[1].state==QueueState::Cancelled);
        QVERIFY(std::filesystem::is_regular_file(report.entries[0].destination));
        const auto first=bytes(QString::fromStdString(report.entries[0].destination.u8string()));
        BatchStudio batch(nullptr);
        batch.show();
        batch.addFiles({sample()});
        auto *run=get<QPushButton>(batch,"batchRun");
        auto *folder=get<QLineEdit>(batch,"batchFolder");
        folder->setText(sample());
        run->click();QTRY_VERIFY(run->isEnabled());
        QVERIFY(get<QLabel>(batch,"batchResult")->text().contains("1 failed"));
        folder->setText(dir.path());
        for(int cycle=0;cycle<3;++cycle){
            run->click();QTRY_VERIFY(run->isEnabled());
            QVERIFY(get<QLabel>(batch,"batchResult")->text().contains("1 saved"));
            QCOMPARE(QDir(dir.path()).entryList(QDir::Files).count(),cycle+2);
        }
        QCOMPARE(first,bytes(QString::fromStdString(report.entries[0].destination.u8string())));
    }
    void laboratoryNavigation(){
        Studio w; w.show();w.openPath(sample());QTRY_VERIFY(!w.working());
        Editor oracle;oracle.open(sample());
        for(int pass=0;pass<3;++pass){
            get<QAction>(w,"lab")->trigger();
            QTRY_VERIFY(QApplication::activeModalWidget()!=nullptr);
            auto *d=QApplication::activeModalWidget();
            for(auto pt:{QPoint(269,44),QPoint(359,239),QPoint(0,0)}){
                get<QSpinBox>(*d,"labX")->setValue(pt.x());
                get<QSpinBox>(*d,"labY")->setValue(pt.y());
                press(*d,"labRead");
                QTRY_VERIFY(!w.working());
                QVERIFY(get<QLabel>(*d,"labPixel")->text().contains(QString("(%1, %2)").arg(pt.x()).arg(pt.y())));
                for(int i=0;i<2;++i){
                    get<QComboBox>(*d,"kernel")->setCurrentIndex(i);
                    auto v=oracle.preview(i?"edges":"sharpen").pixelColor(pt);
                    QVERIFY(get<QLabel>(*d,"labResult")->text().endsWith(QString("%1, %2, %3").arg(v.red()).arg(v.green()).arg(v.blue())));
                }
            }
            press(*d,"labRead");
            d->close();
            QTRY_VERIFY(!w.working());
            QVERIFY(!w.committed().dirty);
        }
    }
};
QTEST_MAIN(Refinement)
#include "refinement.moc"
