#include "Studio.hpp"
#include "BatchStudio.hpp"
#include "RecipePanel.hpp"
#include "Canvas.hpp"
#include "Output.hpp"
#include "Operations.hpp"
#include <iterator>
#include <QActionGroup>
#include <QShortcut>
#include <QtWidgets>
#include <algorithm>

namespace {
using forge::operations;
QString describe(QSize size) { return QString("%1 × %2").arg(size.width()).arg(size.height()); }
QString suffixFor(const QString &filter) {
    if (filter.startsWith("JPEG"))
        return "jpg";
    if (filter.startsWith("PPM"))
        return "ppm";
    return "png";
}
} // namespace
Studio::Studio(FaultHook hook, Editor::FaultHook editorHook)
    : editor(std::move(editorHook)), worker(nullptr), fault(std::move(hook)) {
    setWindowTitle(tr("PixelForge Studio — The Forge Edition"));
    setAcceptDrops(true);
    resize(1100, 680);
    debounce.setParent(this);
    debounce.setObjectName("previewTimer");
    debounce.setSingleShot(true);
    debounce.setInterval(160);
    connect(&debounce, &QTimer::timeout, this, [this] {
        pendingPreview = true;
        preview();
    });
    layoutStudio();
    configure();
    refresh();
    completionTimer.setInterval(10);
    connect(&completionTimer, &QTimer::timeout, this, [this] { collect(); });
    worker = new QObject;
    worker->moveToThread(&thread);
    connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
    thread.start();
}
Studio::~Studio() {
    completionTimer.stop();
    debounce.stop();
    thread.quit();
    thread.wait();
}
void Studio::layoutStudio() {
    setStyleSheet(R"(
        QMainWindow, QStackedWidget, QScrollArea, QDialog { background: #121417; }
        QPushButton[category=true]:checked {background:#453826;color:#E8AF5B;border:1px solid #E8AF5B;}
        QTabWidget::pane {border:0;border-top:1px solid #353B42;}
        QSpinBox {min-height:20px;padding-right:18px;}
        QComboBox:hover, QSpinBox:hover, QLineEdit:hover {border-color:#AEB7C1;}
        QComboBox:disabled, QSpinBox:disabled, QCheckBox:disabled {color:#89929D;}
        QToolButton {min-height:20px;}
        QToolButton#compareMode {padding-right:16px;}
        QToolButton#qt_toolbar_ext_button {min-width:18px;border:0;background:#353B42;}
        QToolButton#qt_toolbar_ext_button:hover {background:#555F69;}
        QToolButton#qt_toolbar_ext_button:focus {border:1px solid #E8AF5B;}
        QLineEdit:disabled {color:#89929D;}
        QToolBar QToolButton {border:1px solid transparent;background:#1C2025;}
        QToolBar QToolButton:hover {background:#353B42;}
        QToolBar QToolButton:focus {border:1px solid #E8AF5B;}
        QToolBar QToolButton:disabled {color:#838D97;}
        QLabel#workspaceTitle {font-weight:bold;font-size:18px;}
        QLabel#pixelResult {padding:6px 0;}
        QCheckBox {spacing:8px;}
        QMenu::item {padding:6px 26px 6px 12px;}
        QMenu::item:disabled {color:#90979E;}
        QToolBar {spacing:2px;}
        QGroupBox {border:1px solid #353B42;}
        QTabWidget::pane {background:#1C2025;}
        QProgressBar { background:#353B42; text-align:center; border:1px solid #4A5159; border-radius:3px; }
        QProgressBar::chunk {background:#78552B;}
        QToolButton#qt_toolbar_ext_button {color:#E9EDF0;}
        QToolButton#qt_toolbar_ext_button:pressed {background:#E8AF5B;}
        QToolBar::separator {width:1px;background:#353B42;margin:4px;}
        QScrollBar:vertical {background:#1C2025;width:9px;margin:0;}
        QScrollBar::handle:vertical {background:#555F69;border-radius:4px;min-height:24px;}
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {background:transparent;}
        QTabBar::tab:selected {color:#E8AF5B;}
        QListWidget::item {padding:4px;}
        QLineEdit, QPlainTextEdit { background: #24282D; border: 1px solid #4A5159; padding: 5px; }
        QSlider::groove:horizontal { height: 4px; background: #353B42; }
        QSlider::sub-page:horizontal { background: #E8AF5B; }
        QSlider::handle:horizontal { width: 12px; margin: -5px 0; background: #E9EDF0; border-radius: 4px; }
        QWidget { color: #E9EDF0; }
        QToolBar, QMenuBar, QMenu, QStatusBar, QWidget#inspector, QTabWidget::pane { background: #1C2025; }
        QToolBar { spacing: 5px; padding: 5px; border-bottom: 1px solid #353B42; }
        QToolButton, QPushButton, QComboBox, QSpinBox { background: #24282D; border: 1px solid #4A5159; border-radius: 4px; padding: 5px 8px; }
        QToolButton:disabled, QPushButton:disabled { color: #818992; background: #1C2025; }
        QToolButton:hover, QPushButton:hover, QMenu::item:selected { background: #353B42; }
        QPushButton#apply:enabled, QPushButton#emptyOpen, QPushButton#batchRun:enabled, QPushButton#applyRecipe:enabled, QPushButton#applyDoc { background: #E8AF5B; color: #121417; font-weight: bold; }
        QPushButton:focus, QSpinBox:focus, QComboBox:focus, QToolButton:focus, QSlider:focus, QListWidget:focus, QLineEdit:focus { border: 2px solid #E8AF5B; }
        QComboBox QAbstractItemView, QListWidget, QTabBar::tab { background: #24282D; color: #E9EDF0; selection-background-color: #45403A; }
        QTabBar::tab { padding: 8px 12px; } QTabBar::tab:selected { border-bottom: 2px solid #E8AF5B; }
        QLabel#heading { font-size: 20px; font-weight: bold; } QLabel#secondary { color: #AEB7C1; }
        QSplitter::handle { background: #353B42; } QMenuBar::item:selected { background: #353B42; }
    )");
    auto *file = menuBar()->addMenu(tr("&File"));
    auto *edit = menuBar()->addMenu(tr("&Edit"));
    auto *view = menuBar()->addMenu(tr("&View"));
    auto *tools = menuBar()->addMenu(tr("&Studio"));
    auto *bar = addToolBar(tr("Image tools"));
    bar->setMovable(false);
    if (auto *more=bar->findChild<QToolButton*>("qt_toolbar_ext_button")) {
        QPixmap dots(16,16);
        dots.fill(Qt::transparent);
        QPainter painter(&dots);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#E9EDF0"));
        for (int x:{3,8,13}) painter.drawEllipse(QPointF(x,8),1.6,1.6);
        painter.end();
        more->setIcon(QIcon(dots));
        more->setAccessibleName(tr("More image commands"));
    }
    auto action = [&](QMenu *menu, QString title, QKeySequence shortcut, auto callback,
                      bool onBar) {
        auto *a = menu->addAction(title);
        a->setShortcut(shortcut);
        a->setToolTip(title);
        connect(a, &QAction::triggered, this, callback);
        if (onBar)
            bar->addAction(a);
        return a;
    };
    openAction =
        action(file, tr("Open image…"), QKeySequence::Open, [this] { chooseOpen(); }, true);
    saveAction = action(file, tr("Save as…"), QKeySequence::SaveAs, [this] { saveAs(); }, true);
    closeAction = action(
        file, tr("Close image"), QKeySequence::Close, [this] { leave([this] { closeImage(); }); },
        false);
    action(file, tr("Exit"), QKeySequence::Quit, [this] { close(); }, false);
    bar->addSeparator();
    auto *batch=action(tools,tr("Batch Studio…"),QKeySequence("Ctrl+B"),[this]{
        if (busy) return;
        cancelPreview();
        QPointer<QWidget> focus=focusWidget();
        BatchStudio dialog(this,pipeline);
        dialog.exec();
        activateWindow();
        if (focus) focus->setFocus();
    },false);
    batch->setObjectName("batch");
    auto *recipes=action(tools,tr("Forge Recipes…"),QKeySequence("Ctrl+R"),[this]{
        if (busy) return;
        cancelPreview();
        QPointer<QWidget> focus=focusWidget();
        RecipePanel dialog(this,pipeline,!filename.isEmpty(),token());
        const int choice=dialog.exec();
        activateWindow();
        if (focus) focus->setFocus();
        if (!choice) return;
        pipeline=dialog.document();
        if (choice!=RecipePanel::Keep) processRecipe(pipeline,choice==RecipePanel::Preview);
    },false);
    recipes->setObjectName("recipes");
    undoAction = action(
        edit, tr("Undo"), QKeySequence::Undo,
        [this] { updateFrame(tr("Undoing"), [this] { return editor.undo(); }); }, true);
    resetAction = action(
        edit, tr("Reset"), {},
        [this] { updateFrame(tr("Resetting"), [this] { return editor.reset(); }); }, true);
    bar->addSeparator();
    viewActions
        << action(
               view, tr("Fit to window"), QKeySequence("F"), [this] { canvas->fit(); }, true)
        << action(
               view, tr("Zoom in"), QKeySequence::ZoomIn, [this] { canvas->zoomBy(1.25); }, true)
        << action(
               view, tr("Zoom out"), QKeySequence::ZoomOut, [this] { canvas->zoomBy(0.8); }, true);
    auto *compareMenu = view->addMenu(tr("Forge Compare"));
    auto *compare=new QToolButton;
    compare->setText(tr("Compare"));
    compare->setToolTip(tr("Compare views · Alt+1 to Alt+5"));
    compare->setObjectName("compareMode");
    compare->setAccessibleName(tr("Comparison mode"));
    compare->setMenu(compareMenu);
    compare->setPopupMode(QToolButton::InstantPopup);
    bar->addWidget(compare);
    bar->addSeparator();
    bar->addAction(batch);
    bar->addAction(recipes);
    auto *modes = new QActionGroup(this);
    modes->setExclusive(true);
    const std::array<std::pair<const char*,Canvas::Mode>,5> compareModes{{
        {"Side by side",Canvas::Mode::SideBySide}, {"Original only",Canvas::Mode::Original},
        {"Edited only",Canvas::Mode::Edited}, {"Vertical split",Canvas::Mode::Vertical},
        {"Horizontal split",Canvas::Mode::Horizontal}}};
    for (const auto& item : compareModes) {
        auto *a=action(compareMenu,tr(item.first),{},[this,mode=item.second]{canvas->setMode(mode);},false);
        a->setCheckable(true);
        modes->addAction(a);
        if(item.second==Canvas::Mode::SideBySide)a->setChecked(true);
        if(item.second==Canvas::Mode::Edited) editedView=a;
        a->setShortcut(QKeySequence(QStringLiteral("Alt+%1").arg(modes->actions().size())));
        viewActions<<a;
    }
    viewActions<<action(compareMenu,tr("Reset divider"),{},[this]{canvas->resetDivider();},false);
    action(edit,tr("Command Centre…"),QKeySequence(QStringLiteral("Ctrl+K")),[this]{commandCentre();},false);
    saveAction->setObjectName("save");
    undoAction->setObjectName("undo");
    resetAction->setObjectName("reset");
    closeAction->setObjectName("closeImage");
    workspace = new QStackedWidget;
    setCentralWidget(workspace);
    auto *empty = new QWidget;
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->addStretch();
    auto *brand=new QLabel;
    brand->setAccessibleName(tr("PixelForge Studio — The Forge Edition"));
    brand->setPixmap(QPixmap(":/forge/B1-colour-256.png").scaled(72,72,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    emptyLayout->addWidget(brand,0,Qt::AlignHCenter);
    emptyLayout->addSpacing(10);
    auto *product=new QLabel(tr("PixelForge Studio"));
    product->setStyleSheet("font-size:26px;font-weight:600;");
    emptyLayout->addWidget(product,0,Qt::AlignHCenter);
    auto *heading = new QLabel(tr("Precision in every pixel."));
    heading->setStyleSheet("font-size:15px;color:#E8AF5B;");
    auto *hint = new QLabel(tr("Native image processing. Local by design.\nDrop a PNG, JPEG or PPM image here."));
    hint->setAlignment(Qt::AlignCenter);
    hint->setObjectName("secondary");
    auto *start = new QPushButton(tr("Open image…"));
    start->setObjectName("emptyOpen");
    for (QWidget *widget : QList<QWidget *>{heading, hint, start})
        emptyLayout->addWidget(widget, 0, Qt::AlignHCenter);
    emptyLayout->addStretch();
    connect(start, &QPushButton::clicked, this, [this] { chooseOpen(); });
    workspace->addWidget(empty);
    auto *split = new QSplitter;
    split->setObjectName("imageSplit");
    canvas = new Canvas;
    canvas->setObjectName("canvas");
    split->addWidget(canvas);
    auto *scroll = new QScrollArea;
    scroll->setObjectName("inspectorScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    inspector = new QWidget;
    inspector->setObjectName("inspector");
    auto *column = new QVBoxLayout(inspector);
    column->setContentsMargins(14, 14, 14, 14);
    column->setSpacing(10);
    auto *label = new QLabel(tr("Image Studio"));
    label->setObjectName("workspaceTitle");
    column->addWidget(label);
    state = new QLabel;
    column->addWidget(state);
    auto *tabs = new QTabWidget;
    tabs->setObjectName("tabs");
    column->addWidget(tabs);
    auto *adjust = new QWidget;
    auto *controls = new QVBoxLayout(adjust);
    controls->setSpacing(8);
    auto *groups=new QGridLayout;
    groups->setSpacing(4);
    controls->addLayout(groups);
    auto *categories=new QButtonGroup(this);
    const QStringList titles{tr("Colour"),tr("Detail"),tr("Geometry"),tr("Presets")};
    for (int i=0;i<4;++i) {
        auto *choice=new QPushButton(titles[i]);
        choice->setObjectName(QString("category%1").arg(i));
        choice->setCheckable(true);
        choice->setProperty("category",true);
        categories->addButton(choice,i);
        groups->addWidget(choice,i/2,i%2);
    }
    auto *params=new QWidget;
    auto *fields=new QVBoxLayout(params);
    fields->setContentsMargins(0,6,0,0);
    controls->addWidget(params);
    operation = new QComboBox;
    operation->setView(new QListView);
    operation->setObjectName("operation");
    operation->setAccessibleName(tr("Adjustment"));
    for (std::size_t i=0;i<std::size(operations);++i) {
        const auto& op=operations[i];
        operation->addItem(tr(op.label),op.key);
        operation->setItemData(static_cast<int>(i),i<7?tr("Colour"):i<11?tr("Detail"):tr("Geometry"),Qt::ToolTipRole);
    }
    fields->addWidget(operation);
    parameters = new QFormLayout;
    fields->addLayout(parameters);
    for (int i = 0; i < 4; ++i) {
        values[i] = new QSpinBox;
        values[i]->setObjectName(QString("value%1").arg(i));
        parameters->addRow(new QLabel, values[i]);
        connect(values[i], &QSpinBox::valueChanged, this, [this, i](int n) {
            if (i == 0) {
                QSignalBlocker block(slider);
                slider->setValue(n);
            }
            changed();
        });
    }
    rotation = new QComboBox;
    rotation->addItems({"90°", "180°", "270°"});
    fields->addWidget(rotation);
    slider = new QSlider(Qt::Horizontal);
    slider->setAccessibleName(tr("Adjustment strength"));
    rotation->setAccessibleName(tr("Clockwise rotation"));
    fields->addWidget(slider);
    cropButton = new QPushButton(tr("Draw crop on image"));
    cropButton->setObjectName("drawCrop");
    fields->addWidget(cropButton);
    connect(cropButton,&QPushButton::clicked,this,[this]{ beginSelection(true); });
    connect(slider, &QSlider::valueChanged, values[0], &QSpinBox::setValue);
    connect(rotation, &QComboBox::currentIndexChanged, this, [this] { changed(); });
    auto *buttons = new QHBoxLayout;
    controls->addLayout(buttons);
    applyButton = new QPushButton(tr("Apply"));
    applyButton->setObjectName("apply");
    cancelButton = new QPushButton(tr("Cancel preview"));
    cancelButton->setObjectName("cancelPreview");
    buttons->addWidget(applyButton);
    buttons->addWidget(cancelButton);
    connect(applyButton, &QPushButton::clicked, this, [this] {
        if (!pendingRecipe.steps.empty()) {processRecipe(pendingRecipe,false);return;}
        const auto word = token();
        updateFrame(tr("Applying adjustment"), [this, word] { return editor.apply(word); });
    });
    connect(cancelButton, &QPushButton::clicked, this, [this] { cancelPreview(); });

    presets = new QComboBox;
    presets->setObjectName("presets");
    presets->setAccessibleName(tr("Preset"));
    presets->addItem(tr("Black and white"), "bw");
    presets->addItem(tr("Document enhancement"), "document");
    presets->addItem(tr("Thumbnail"), "thumbnail");
    presets->addItem(tr("Vintage"), "vintage");
    controls->insertWidget(2,presets);
    auto *usePreset = new QPushButton(tr("Apply preset"));
    usePreset->setObjectName("applyPreset");
    buttons->insertWidget(0,usePreset);
    auto selectGroup=[this,categories,params,usePreset](int group){
        category=group;
        categories->button(group)->setChecked(true);
        params->setVisible(group!=3);
        presets->setVisible(group==3);
        usePreset->setVisible(group==3);
        applyButton->setVisible(group!=3);
        auto *list=qobject_cast<QListView*>(operation->view());
        for (int i=0;i<operation->count();++i)
            list->setRowHidden(i,(i<7?0:i<11?1:2)!=group);
    };
    connect(categories,&QButtonGroup::idClicked,this,[this,selectGroup](int group){
        if (group==category) return;
        cancelPreview();
        selectGroup(group);
        if (group==3) changed();
        else operation->setCurrentIndex(group==0?0:group==1?7:11);
    });
    connect(presets,&QComboBox::currentIndexChanged,this,[this]{ if(category==3) changed(); });
    selectGroup(0);
    connect(usePreset, &QPushButton::clicked, this, [this] {
        const auto word = presets->currentData().toString();
        updateFrame(tr("Applying preset"), [this, word] { return editor.apply(word); });
    });
    controls->addStretch();
    tabs->addTab(adjust, tr("Adjust"));
    auto *inspect = new QWidget;
    auto *details = new QVBoxLayout(inspect);
    auto *scope=new QLabel(tr("Full resolution · committed pixels only"));
    scope->setObjectName("secondary");
    details->addWidget(scope);
    auto *coordinates = new QHBoxLayout;
    pixelX = new QSpinBox;
    pixelY = new QSpinBox;
    pixelX->setObjectName("pixelX");
    pixelY->setObjectName("pixelY");
    for (auto *box : {pixelX,pixelY}) {
        box->setPrefix(box==pixelX ? "X  " : "Y  ");
        box->setAccessibleName(box==pixelX ? tr("Pixel column") : tr("Pixel row"));
        coordinates->addWidget(box);
    }
    details->addLayout(coordinates);
    auto *read = new QPushButton(tr("Read pixel"));
    read->setObjectName("readPixel");
    auto *pick = new QPushButton(tr("Pick on image"));
    pick->setObjectName("pickPixel");
    auto *row = new QHBoxLayout;
    row->addWidget(read);
    row->addWidget(pick);
    details->addLayout(row);
    pixelText = new QLabel;
    pixelText->setObjectName("pixelResult");
    pixelText->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *strip=new QHBoxLayout;
    neighbours=new QLabel;
    neighbours->setObjectName("pixelGrid");
    neighbours->setAccessibleName(tr("Magnified 3 by 3 neighbourhood, sampled pixel at centre"));
    strip->addWidget(neighbours);
    swatch=new QLabel;
    swatch->setObjectName("swatch");
    swatch->setFixedSize(44,44);
    strip->addWidget(swatch);
    copyPixel=new QPushButton(tr("Copy HEX"));
    copyPixel->setObjectName("copyPixel");
    connect(copyPixel,&QPushButton::clicked,this,[this]{
        QApplication::clipboard()->setText(copyPixel->property("hex").toString());
        statusBar()->showMessage(tr("Edited HEX copied"),2500);
    });
    strip->addWidget(copyPixel);
    strip->addStretch();
    details->addLayout(strip);
    pixelText->setWordWrap(true);
    details->addWidget(pixelText);
    clearPixel();
    auto *lab=action(tools,tr("Forge Lab…"),QKeySequence("Ctrl+L"),[this]{openLab();},true);
    lab->setObjectName("lab");
    openAction->setIconText(tr("Open"));
    saveAction->setIconText(tr("Save as"));
    viewActions.front()->setIconText(tr("Fit"));
    batch->setIconText(tr("Batch"));
    recipes->setIconText(tr("Recipes"));
    lab->setIconText(tr("Forge Lab"));
    auto *study=new QPushButton(tr("Study pixel in Forge Lab"));
    connect(study,&QPushButton::clicked,lab,&QAction::trigger);
    details->addWidget(study);
    connect(read,&QPushButton::clicked,this,[this]{ readPixel(); });
    connect(pick,&QPushButton::clicked,this,[this]{ beginSelection(false); });
    for (auto *box : {pixelX,pixelY})
        connect(box,&QSpinBox::valueChanged,this,[this]{clearPixel();});
    details->addWidget(new QLabel(tr("RGB histogram")));
    chart = new HistogramView;
    chart->setMinimumHeight(100);
    details->addWidget(chart);
    meta = new QLabel;
    meta->setWordWrap(true);
    details->addWidget(meta);
    duration = new QLabel;
    details->addWidget(duration);
    details->addWidget(new QLabel(tr("Filter history")));
    history = new QListWidget;
    history->setAccessibleName(tr("Committed filter history"));
    chart->setAccessibleName(tr("RGB histogram from 0 to 255"));
    details->addWidget(history);
    tabs->addTab(inspect, tr("Inspect"));
    tabs->addTab(documentPanel(),tr("Document"));
    auto *document=action(tools,tr("Document Studio"),QKeySequence("Ctrl+3"),
                          [tabs]{tabs->setCurrentIndex(2);},false);
    document->setObjectName("documentStudio");
    for (int i=0;i<2;++i)
        action(view,i ? tr("Inspect pixels") : tr("Adjust image"),
               QKeySequence(i ? "Ctrl+2" : "Ctrl+1"),[tabs,i]{tabs->setCurrentIndex(i);},false);
    auto *applyKey = new QShortcut(QKeySequence("Ctrl+Return"),adjust);
    applyKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(applyKey,&QShortcut::activated,this,[this,usePreset]{(category==3?usePreset:applyButton)->click();});
    connect(tabs,&QTabWidget::currentChanged,this,[this,label](int i){
        label->setText(i==2?tr("Document Studio"):i==1?tr("Pixel Inspector"):tr("Image Studio"));
        if(i!=0) cancelPreview();
    });
    column->addStretch();
    scroll->setWidget(inspector);
    scroll->setMinimumWidth(260);
    split->addWidget(scroll);
    split->setChildrenCollapsible(false);
    split->setStretchFactor(0, 1);
    split->setSizes({748,352});
    workspace->addWidget(split);
    connect(operation, &QComboBox::currentIndexChanged, this, [this,selectGroup](int index) {
        selectGroup(index<7?0:index<11?1:2);
        configure();
        changed();
    });
    statusBar()->showMessage(tr("Ready"));
}
QWidget *Studio::documentPanel() {
    auto *page=new QWidget;
    auto *layout=new QVBoxLayout(page);

    auto *intro=new QLabel(tr("Enhance a scan or page photograph. Start with grayscale and adjust the ink and paper contrast."));
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *form=new QFormLayout;
    layout->addLayout(form);
    auto *brightness=new QSpinBox;
    brightness->setObjectName("paperBrightness");
    brightness->setRange(operations[0].low,operations[0].high);
    form->addRow(tr("&Brightness"),brightness);
    auto *gray=new QCheckBox(tr("Grayscale"));
    gray->setObjectName("paperGray");
    gray->setChecked(true);
    form->addRow(gray);
    auto *contrast=new QSpinBox;
    contrast->setObjectName("paperContrast");
    contrast->setRange(operations[1].low,operations[1].high);
    contrast->setValue(140);
    contrast->setSuffix("%");
    form->addRow(tr("&Contrast"),contrast);
    auto *sharpen=new QCheckBox(tr("Sharpen text"));
    sharpen->setChecked(true);
    form->addRow(sharpen);
    auto *binary=new QCheckBox(tr("Black and white"));
    binary->setChecked(true);
    binary->setObjectName("binary");
    form->addRow(binary);
    auto *cutoff=new QSpinBox;
    cutoff->setObjectName("inkThreshold");
    cutoff->setRange(operations[3].low,operations[3].high);
    cutoff->setValue(160);
    form->addRow(tr("&Ink threshold"),cutoff);
    connect(binary,&QCheckBox::toggled,cutoff,&QSpinBox::setEnabled);
    auto *defaults=new QPushButton(tr("Document Enhancement preset"));
    defaults->setObjectName("documentPreset");
    layout->addWidget(defaults);
    connect(defaults,&QPushButton::clicked,this,[=]{
        brightness->setValue(0); gray->setChecked(true); contrast->setValue(140);
        binary->setChecked(true); cutoff->setValue(160); sharpen->setChecked(true);
    });
    auto recipe=[=]{
        return RecipeDocument{{{brightness->value()!=0,"brightness="+std::to_string(brightness->value())},
                               {gray->isChecked(),"gray"},{true,"contrast="+std::to_string(contrast->value())},
                               {sharpen->isChecked(),"sharpen"},
                               {binary->isChecked(),"threshold="+std::to_string(cutoff->value())}}};
    };
    auto *previewButton=new QPushButton(tr("Preview document"));
    previewButton->setObjectName("previewDoc");
    auto *commit=new QPushButton(tr("Apply document settings"));
    commit->setObjectName("applyDoc");
    auto *reuse=new QPushButton(tr("Copy settings to Forge Recipes"));
    reuse->setObjectName("reuseDoc");
    for (auto *b:{previewButton,commit,reuse}) layout->addWidget(b);
    connect(previewButton,&QPushButton::clicked,this,[this,recipe]{processRecipe(recipe(),true);});
    connect(commit,&QPushButton::clicked,this,[this,recipe]{processRecipe(recipe(),false);});
    connect(reuse,&QPushButton::clicked,this,[this,recipe]{
        pipeline=recipe();
        statusBar()->showMessage(tr("Document recipe ready in Forge Recipes and Batch Studio"));
    });
    auto *explain=new QLabel(tr("Geometry is a separate edit. Apply it first, then return here for tone adjustments."));
    explain->setWordWrap(true);
    explain->setObjectName("secondary");
    layout->addWidget(explain);
    auto *geometry=new QHBoxLayout;
    layout->addLayout(geometry);
    for (auto key:{"crop","rotate","resize"}) {
        const int index=operation->findData(key);
        auto *b=new QPushButton(operation->itemText(index));
        b->setObjectName(QString("doc-")+key);
        geometry->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,index]{
            cancelPreview();
            findChild<QTabWidget*>("tabs")->setCurrentIndex(0);
            findChild<QPushButton*>("category2")->click();
            operation->setCurrentIndex(index);
            operation->setFocus();
        });
    }
    layout->addStretch();
    return page;
}
void Studio::processRecipe(RecipeDocument doc,bool previewOnly) {
    if (busy || filename.isEmpty()) return;
    if (!previewOnly) {
        updateFrame(tr("Applying recipe"),[this,doc]{return editor.applyRecipe(doc.compile());});
        return;
    }
    auto image=std::make_shared<QImage>();
    auto aligned=std::make_shared<bool>(false);
    job(tr("Rendering recipe"),[this,doc,image,aligned]{
        const auto recipe=doc.compile();
        *aligned=preservesCoordinates(recipe.steps);
        *image=editor.previewRecipe(recipe);
    },[this,doc,image,aligned]{
        if (category==3) findChild<QPushButton*>("category0")->click();
        cancelPreview();
        pendingRecipe=doc;
        recipeAligned=*aligned;
        temporary=std::move(*image);
        findChild<QTabWidget*>("tabs")->setCurrentIndex(0);
        refresh();
        statusBar()->showMessage(tr("Recipe preview · Apply recipe to commit all enabled steps"));
    });
}
void Studio::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    auto *split=findChild<QSplitter*>("imageSplit");
    const bool narrow=event->size().width()<680;
    if (!split || narrow==(split->orientation()==Qt::Vertical)) return;
    split->setOrientation(narrow?Qt::Vertical:Qt::Horizontal);
    split->widget(1)->setMinimumHeight(narrow?150:0);
    split->setSizes(narrow ? QList<int>{340,270} : QList<int>{780,340});
}
void Studio::beginSelection(bool crop) {
    if (busy || filename.isEmpty()) return;
    cancelPreview();
    editedView->trigger();
    canvas->selectRegion(current.dimensions,[this,crop](QRect region) {
        if (crop) {
            const int fields[]={region.x(),region.y(),region.width(),region.height()};
            for (int i=0;i<4;++i) {
                QSignalBlocker block(values[i]);
                values[i]->setValue(fields[i]);
            }
            changed();
        } else {
            pixelX->setValue(region.x());
            pixelY->setValue(region.y());
            readPixel();
        }
    });
    statusBar()->showMessage(crop ? tr("Drag across the image to crop · Esc cancels")
                                 : tr("Click the edited image to sample · Esc cancels"));
}
void Studio::clearPixel() {
    for (auto *widget:QList<QWidget*>{pixelText,swatch,neighbours,copyPixel}) widget->hide();
    pixelText->clear();
    copyPixel->setProperty("hex",QString());
}
void Studio::readPixel() {
    const int x=pixelX->value(), y=pixelY->value();
    const bool aligned=current.aligned;
    struct Sample {PixelReadout pixel, original; ConvolutionTrace area;};
    auto sample=std::make_shared<Sample>();
    job(tr("Reading full-resolution pixel"),[this,x,y,sample,aligned]{
        sample->pixel=editor.pixel(x,y);
        sample->area=editor.trace(x,y,false);
        if (aligned) sample->original=editor.originalPixel(x,y);
    },[this,sample,x,y,aligned]{
        const auto &p=sample->pixel.value, &o=sample->original.value;
        const auto hex=QString::fromStdString(sample->pixel.hex);
        auto rgb=[](Pixel v){return QString("%1, %2, %3").arg(v.getRed()).arg(v.getGreen()).arg(v.getBlue());};
        auto delta=[](int n){ return (n>0?QString("+"):QString())+QString::number(n); };
        auto message=tr("Committed (%1, %2)   %3\nEdited RGB   %4").arg(x).arg(y).arg(hex,rgb(p));
        if (aligned)
            message+=tr("\nOriginal RGB   %1   %2\nΔ RGB   %3, %4, %5").arg(rgb(o),QString::fromStdString(sample->original.hex),
                delta(p.getRed()-o.getRed()),delta(p.getGreen()-o.getGreen()),delta(p.getBlue()-o.getBlue()));
        else message+=tr("\nOriginal comparison unavailable after geometry changes.");
        pixelText->setText(message);
        copyPixel->setProperty("hex",hex);
        swatch->setAccessibleName(hex);
        swatch->setStyleSheet("background:"+hex+";border:1px solid #E9EDF0;");
        QImage grid(3,3,QImage::Format_RGB32);
        for (int i=0;i<9;++i) {
            const auto &v=sample->area.neighbourhood[i];
            grid.setPixel(i%3,i/3,qRgb(v.getRed(),v.getGreen(),v.getBlue()));
        }
        neighbours->setPixmap(QPixmap::fromImage(grid.scaled(72,72,Qt::IgnoreAspectRatio,Qt::FastTransformation)));
        for (auto *widget:QList<QWidget*>{pixelText,swatch,neighbours,copyPixel}) widget->show();
        refresh();
        statusBar()->showMessage(tr("Committed image · zero-based coordinates"));
    });
}
void Studio::commandCentre() {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Command Centre"));
    dialog.resize(600,420);
    auto *layout=new QVBoxLayout(&dialog);
    auto *query=new QLineEdit;
    query->setPlaceholderText(tr("Search file, edit, view and adjustment commands"));
    query->setAccessibleName(tr("Search commands"));
    auto *results=new QListWidget;
    results->setAccessibleName(tr("Matching commands"));
    auto *hint=new QLabel(tr("Up / Down: select   Enter: run   Esc: close"));
    layout->addWidget(query);layout->addWidget(results);layout->addWidget(hint);
    struct Entry {QString label; QString category; QAction* action; int operationIndex;};
    std::vector<Entry> entries;
    auto add=[&](const QString& category,QAction* a){
        auto label=a->text();label.remove('&');
        if(!a->shortcut().isEmpty())label+=QStringLiteral("   ")+a->shortcut().toString(QKeySequence::NativeText);
        entries.push_back({label,category,a,-1});
    };
    for(auto* a:{openAction,saveAction,closeAction})add(tr("File"),a);
    for(auto* a:{undoAction,resetAction})add(tr("Edit"),a);
    for(auto* a:viewActions)add(tr("View"),a);
    for (auto name:{"batch","recipes","documentStudio","lab"})
        add(tr("Studio"),findChild<QAction*>(name));
    for(std::size_t i=0;i<std::size(operations);++i) {
        const auto category=i<7?tr("Colour"):i<11?tr("Detail"):tr("Geometry");
        entries.push_back({tr(operations[i].label),category,nullptr,static_cast<int>(i)});
    }
    auto populate=[&]{
        results->clear();
        for(std::size_t i=0;i<entries.size();++i){const auto& e=entries[i];
            auto label=e.category+QStringLiteral("  /  ")+e.label;
            if(!label.contains(query->text(),Qt::CaseInsensitive))continue;
            const bool enabled=e.action?e.action->isEnabled():!filename.isEmpty()&&!busy;
            auto *item=new QListWidgetItem(label+(enabled?QString():tr("  (unavailable)")),results);
            item->setData(Qt::UserRole,static_cast<int>(i));
            if(!enabled)item->setFlags(item->flags()&~Qt::ItemIsEnabled&~Qt::ItemIsSelectable);
        }
        for(int i=0;i<results->count();++i)if(results->item(i)->flags()&Qt::ItemIsEnabled){results->setCurrentRow(i);break;}
        hint->setText(results->count()?tr("Up / Down: select   Enter: run   Esc: close"):tr("No matching commands"));
    };
    int chosen=-1;
    auto accept=[&]{auto* item=results->currentItem();if(item&&(item->flags()&Qt::ItemIsEnabled)){chosen=item->data(Qt::UserRole).toInt();dialog.accept();}};
    connect(query,&QLineEdit::textChanged,&dialog,populate);
    connect(query,&QLineEdit::returnPressed,&dialog,accept);
    connect(results,&QListWidget::itemActivated,&dialog,[&](QListWidgetItem*){accept();});
    auto *down=new QShortcut(QKeySequence(Qt::Key_Down),query); down->setContext(Qt::WidgetShortcut);
    auto *up=new QShortcut(QKeySequence(Qt::Key_Up),query); up->setContext(Qt::WidgetShortcut);
    auto move=[&](int delta){for(int i=results->currentRow()+delta;i>=0&&i<results->count();i+=delta)if(results->item(i)->flags()&Qt::ItemIsEnabled){results->setCurrentRow(i);break;}};
    connect(down,&QShortcut::activated,&dialog,[&]{move(1);});connect(up,&QShortcut::activated,&dialog,[&]{move(-1);});
    populate(); query->setFocus();
    if(dialog.exec()==QDialog::Accepted&&chosen>=0){const auto& e=entries[static_cast<std::size_t>(chosen)];
        if(e.action&&e.action->isEnabled())e.action->trigger();
        else if(e.operationIndex>=0&&!filename.isEmpty()&&!busy){
            findChild<QTabWidget*>("tabs")->setCurrentIndex(0);
            if (category==3 && operation->currentIndex()==e.operationIndex)
                findChild<QPushButton*>(e.operationIndex<7?"category0":e.operationIndex<11?"category1":"category2")->click();
            operation->setCurrentIndex(e.operationIndex);
            operation->setFocus();
        }
    }
}
void Studio::configure() {
    const auto &op = operations[operation->currentIndex()];
    const QString key = op.key;
    const bool crop = key == "crop", size = key == "resize" || key == "fit";
    int count = crop ? 4 : size ? 2 : op.low != op.high ? 1 : 0;
    for (int i = 0; i < 4; ++i) {
        auto *box = values[i];
        auto *label = static_cast<QLabel *>(parameters->labelForField(box));
        label->setVisible(i < count);
        box->setVisible(i < count);
        if (i >= count)
            continue;
        QSignalBlocker block(box);
        if (size || crop) {
            const bool offset = crop && i < 2;
            const int dimension = i % 2 ? current.dimensions.height() : current.dimensions.width();
            label->setText(offset ? (i ? tr("Top") : tr("Left"))
                                  : (i % 2 ? tr("Height") : tr("Width")));
            box->setRange(offset ? 0 : 1,
                          crop ? std::max(1, dimension) - (offset ? 1 : 0) : Image::maxSide);
            box->setValue(offset ? 0 : std::max(1, dimension));
        } else {
            label->setText(key=="threshold" ? tr("Cutoff") : key=="blur" ? tr("Radius")
                           : key=="pixelate" ? tr("Block size") : tr(op.label));
            box->setRange(op.low, op.high);
            box->setValue(op.initial);
        }
        box->setAccessibleName(label->text());
        box->setSuffix(key=="contrast"||key=="saturation" ? "%" : size||crop||key=="blur"||key=="pixelate" ? " px" : "");
    }
    {
        QSignalBlocker block(slider);
        slider->setRange(op.low, op.high);
        slider->setValue(op.initial);
    }
    rotation->setVisible(key == "rotate");
    cropButton->setVisible(crop);
    slider->setVisible(count == 1);
}
QString Studio::token() const {
    if (category==3) return presets->currentData().toString();
    const auto &op = operations[operation->currentIndex()];
    QString key = op.key;
    if (key == "rotate")
        return key + "=" + QString::number(90 * (1 + rotation->currentIndex()));
    const int count = key == "crop"                     ? 4
                      : key == "resize" || key == "fit" ? 2
                      : op.low != op.high               ? 1
                                                        : 0;
    QStringList args;
    for (int i = 0; i < count; ++i)
        args << QString::number(values[i]->value());
    return count ? key + "=" + args.join(",") : key;
}
bool Studio::valid() const {
    if (category==3) return true;
    auto key = operation->currentData().toString();
    if (key == "crop")
        return values[0]->value() + values[2]->value() <= current.dimensions.width() &&
               values[1]->value() + values[3]->value() <= current.dimensions.height();
    if (key == "resize")
        return qint64(values[0]->value()) * values[1]->value() <= Image::maxPixels;
    return true;
}
void Studio::changed() {
    cancelPreview();
    if (filename.isEmpty() || busy)
        return;
    if (!valid()) {
        statusBar()->showMessage(tr("Check the rectangle bounds or the 24-million-pixel limit."));
        refresh();
        return;
    }
    debounce.start();
    refresh();
    statusBar()->showMessage(tr("Preparing preview…"));
}
void Studio::cancelPreview() {
    pendingRecipe.steps.clear();
    canvas->endSelection();
    ++generation;
    debounce.stop();
    pendingPreview = false;
    temporary = {};
    refresh();
    statusBar()->showMessage(tr("Ready"));
}
void Studio::queue(const std::shared_ptr<Completion>& result, std::function<void()> work) {
    if (fault) fault(Fault::BeforeQueue);
    if (!thread.isRunning()) throw std::runtime_error("Editor worker is not running.");
    // Allocate completion storage before mutation. The GUI polls it rather than
    // relying on an allocation-dependent second queued invocation after a commit.
    if (!completionTimer.isActive()) completionTimer.start();
    if (!completionTimer.isActive()) throw std::runtime_error("Cannot start completion timer.");
    if (!QMetaObject::invokeMethod(worker, [this, result, work = std::move(work)] {
        try {
            if (fault) fault(Fault::BeforeWork);
            work();
        } catch (...) {
            result->failed = true;
            try { throw; }
            catch (const std::exception& e) {
                try { result->message = QString::fromUtf8(errorText(e).c_str()); }
                catch (...) {} // fallback is already prepared
            } catch (...) {}
        }
        result->ready.store(true, std::memory_order_release);
    }, Qt::QueuedConnection))
        throw std::runtime_error("Cannot queue editor work.");
}
void Studio::reportFailure(const QString& message) {
    afterSave = {};
    refresh();
    error(message);
}
void Studio::collect() {
    if (previewCompletion && previewCompletion->ready.load(std::memory_order_acquire)) {
        auto result = std::move(previewCompletion);
        previewActive = false;
        try { result->done(); }
        catch (...) { temporary = {}; try { refresh(); statusBar()->showMessage(tr("Preview unavailable")); } catch (...) {} }
    }
    if (jobCompletion && jobCompletion->ready.load(std::memory_order_acquire)) {
        auto result = std::move(jobCompletion);
        busy = false;
        if (result->failed) {
            try { reportFailure(result->message); }
            catch (...) {
                afterSave = {};
                try { refresh(); statusBar()->showMessage(tr("Operation failed; details unavailable.")); } catch (...) {}
            }
        } else {
            // First install the committed model, then project it to widgets.
            // Retrying projection never repeats the engine operation or export.
            try { result->done(); }
            catch (...) {
                afterSave = {};
                try { syncInspector(lastElapsed); refresh();
                    statusBar()->showMessage(tr("Operation completed; display update incomplete."));
                } catch (...) {} // model is already committed; never replay the operation
            }
        }
    }
    preview();
    if (!previewCompletion && !jobCompletion) completionTimer.stop();
}
void Studio::preview() {
    if (previewActive || busy || !pendingPreview) return;
    pendingPreview = false;
    try {
        const auto id = generation;
        const auto word = token();
        auto result = std::make_shared<Completion>();
        auto image = std::make_shared<QImage>();
        auto* record = result.get(); // collect owns the record while done executes
        result->done = [this, id, image, record] {
            if (generation == id && !busy) {
                temporary = record->failed ? QImage{} : std::move(*image);
                refresh();
                statusBar()->showMessage(record->failed ? record->message : tr("Preview only · Apply to keep this change"));
            } else refresh();
        };
        queue(result, [this, word, image] { *image = editor.preview(word); });
        previewCompletion = std::move(result);
        previewActive = true;
    } catch (...) {
        previewActive = false;
        temporary = {};
        refresh();
        statusBar()->showMessage(tr("Cannot schedule preview. Try again."));
    }
}
void Studio::refresh() {
    const bool loaded = !filename.isEmpty();
    workspace->setCurrentIndex(loaded ? 1 : 0);
    workspace->widget(0)->setEnabled(!busy);
    inspector->setEnabled(!busy);
    openAction->setEnabled(!busy);
    findChild<QAction*>("batch")->setEnabled(!busy);
    findChild<QAction*>("recipes")->setEnabled(!busy);
    findChild<QAction*>("documentStudio")->setEnabled(loaded && !busy);
    findChild<QAction*>("lab")->setEnabled(loaded && !busy);
    findChild<QToolButton*>("compareMode")->setEnabled(loaded);
    closeAction->setEnabled(loaded && !busy);
    undoAction->setEnabled(loaded && !busy && current.undo);
    resetAction->setEnabled(loaded && !busy && !current.history.isEmpty());
    saveAction->setEnabled(loaded && !busy);
    for (auto *a : viewActions)
        a->setEnabled(loaded);
    const bool recipePreview=!pendingRecipe.steps.empty();
    applyButton->setEnabled(recipePreview || valid());
    applyButton->setText(recipePreview?tr("Apply recipe"):tr("Apply"));
    cancelButton->setEnabled(previewActive || pendingPreview || debounce.isActive() ||
                             !temporary.isNull());
    // Alignment metadata is prepared on the worker before committing the frame.
    // The pending preview is tied to the current operation by generation invalidation.
    const bool previewAligned=recipePreview?recipeAligned:temporary.isNull() || (category==3 ? presets->currentData()!="thumbnail" : operation->currentIndex()<11);
    canvas->showImages(source, displayedEdit(), !temporary.isNull(), current.aligned && previewAligned);
    state->setText(!temporary.isNull() ? (current.dirty ? tr("Preview · unsaved edits") : tr("Preview · original unchanged"))
                                      : current.dirty ? tr("Unsaved changes") : tr("Saved"));
    const auto product=tr("PixelForge Studio — The Forge Edition");
    setWindowTitle(loaded ? QFileInfo(filename).fileName() + (current.dirty ? " *" : "") +
                                " — " + product : product);
}
void Studio::job(const QString &label, std::function<void()> work, std::function<void()> done) {
    if (busy) return;
    try {
        auto result = std::make_shared<Completion>();
        result->done = std::move(done);
        cancelPreview();
        busy = true;
        refresh();
        statusBar()->showMessage(label + "…");
        queue(result, std::move(work));
        jobCompletion = std::move(result);
    } catch (...) {
        busy = false;
        reportFailure(tr("Cannot schedule operation. No changes were committed."));
    }
}
void Studio::syncInspector(qint64 elapsed) {
    clearPixel();
    pixelX->setRange(0,std::max(0,current.dimensions.width()-1));
    pixelY->setRange(0,std::max(0,current.dimensions.height()-1));
    history->clear();
    history->addItems(current.history);
    chart->setBins(current.histogram);
    meta->setText(tr("Original   %1\nCurrent   %2\nPixels   %3\nInput extension   %4")
                      .arg(describe(current.sourceDimensions), describe(current.dimensions))
                      .arg(qint64(current.dimensions.width()) * current.dimensions.height())
                      .arg(QFileInfo(filename).suffix().toUpper()));
    duration->setText(tr("Last operation   %1 ms").arg(elapsed));
    configure();
}
void Studio::updateFrame(const QString &label, std::function<Frame()> work,
                         std::function<void()> done) {
    try {
        auto result = std::make_shared<Frame>();
        auto elapsed = std::make_shared<qint64>(0);
        job(label, [result, elapsed, work] {
            QElapsedTimer t;
            t.start();
            *result = work();
            *elapsed = t.elapsed();
        }, [this, result, elapsed, done] {
            current = std::move(*result);
            lastElapsed = *elapsed;
            if (!current.original.isNull()) source = current.original;
            if (done) done();
            if (fault) fault(Fault::BeforeProjection);
            syncInspector(lastElapsed);
            refresh();
            statusBar()->showMessage(tr("Ready"));
        });
    } catch (...) { reportFailure(tr("Cannot prepare operation.")); }
}
void Studio::chooseOpen() {
    if (busy)
        return;
    QString path = QFileDialog::getOpenFileName(
        this, tr("Open image"), {}, tr("Images (*.png *.jpg *.jpeg *.ppm);;All files (*)"));
    if (!path.isEmpty())
        openPath(path);
}
void Studio::openPath(const QString &path) {
    if (busy || path.isEmpty())
        return;
    leave([this, path] {
        updateFrame(
            tr("Opening image"), [this, path] { return editor.open(path); },
            [this, path] {
                filename = path;
                canvas->fit();
            });
    });
}
void Studio::saveAs() {
    if (busy || filename.isEmpty())
        return;
    QFileDialog picker(this, tr("Save image as"), QFileInfo(filename).absolutePath());
    picker.setAcceptMode(QFileDialog::AcceptSave);
    picker.setOption(QFileDialog::DontConfirmOverwrite);
    picker.setNameFilters({"PNG (*.png)", "JPEG (*.jpg *.jpeg)", "PPM (*.ppm)"});
    picker.selectNameFilter("PNG (*.png)");
    picker.setDefaultSuffix("png");
    connect(&picker, &QFileDialog::filterSelected, &picker,
            [&picker](const QString &f) { picker.setDefaultSuffix(suffixFor(f)); });
    picker.selectFile(QFileInfo(filename).completeBaseName() + "-edited");
    if (picker.exec() != QDialog::Accepted) {
        afterSave = {};
        return;
    }
    const auto path = picker.selectedFiles().value(0);
    const auto ext = QFileInfo(path).suffix().toLower(),
               expected = suffixFor(picker.selectedNameFilter());
    if (ext != expected && !(expected == "jpg" && ext == "jpeg")) {
        afterSave = {};
        error(tr("The filename extension must match the selected %1 format.")
                  .arg(expected.toUpper()));
        return;
    }
    struct Saved { QString path; bool degraded = false; };
    auto published = std::make_shared<Saved>();
    // Preconstruct fallback text before an irreversible publication.
    const auto savedFallback = tr("Image saved; display or notification incomplete. Do not overwrite the destination.");
    job(
        tr("Saving image"), [this, path, published] { published->path = editor.save(path, &published->degraded); },
        [this, published, savedFallback] {
            current.dirty = false;
            auto next = std::move(afterSave);
            afterSave = {};
            try {
                try { if (fault) fault(Fault::BeforeProjection); }
                catch (...) { published->degraded = true; }
                refresh();
                statusBar()->setToolTip(QDir::toNativeSeparators(published->path));
                statusBar()->showMessage((published->degraded ? tr("Saved %1 (notification recovered): %2") : tr("Saved %1 to %2"))
                                             .arg(QFileInfo(published->path).suffix().toUpper(),
                                                  fontMetrics().elidedText(QDir::toNativeSeparators(published->path),Qt::ElideMiddle,std::max(110,width()-300))));
            } catch (...) {
                // File already exists and the session is clean; never report failure
                // or repeat the save. Leave the user in the current workspace.
                try { refresh(); } catch (...) {}
                try { statusBar()->showMessage(savedFallback); } catch (...) {}
                return;
            }
            if (next) next();
        });
}
void Studio::leave(std::function<void()> next) {
    if (busy)
        return;
    if (current.dirty) {
        QMessageBox prompt(QMessageBox::Question, tr("Unsaved changes"),
                           tr("Save changes to %1?").arg(QFileInfo(filename).fileName()),
                           QMessageBox::NoButton, this);
        auto *save = prompt.addButton(tr("Save as…"), QMessageBox::AcceptRole);
        auto *discard = prompt.addButton(QMessageBox::Discard);
        prompt.addButton(QMessageBox::Cancel);
        prompt.setDefaultButton(QMessageBox::Cancel);
        prompt.exec();
        if (prompt.clickedButton() == save) {
            afterSave = std::move(next);
            saveAs();
            return;
        }
        if (prompt.clickedButton() != discard)
            return;
    }
    next();
}
void Studio::closeImage() {
    job(
        tr("Closing image"), [this] { editor.close(); },
        [this] {
            filename.clear();
            source = {};
            current = {};
            syncInspector(0);
            refresh();
            statusBar()->showMessage(tr("Ready"));
        });
}
void Studio::closeEvent(QCloseEvent *e) {
    if (allowExit) {
        cancelPreview();
        e->accept();
        return;
    }
    e->ignore();
    if (busy) {
        statusBar()->showMessage(tr("Finishing the current operation. Close again when ready."));
        return;
    }
    leave([this] {
        allowExit = true;
        QTimer::singleShot(0, this, [this] { close(); });
    });
}
void Studio::error(const QString &message) {
    statusBar()->showMessage(tr("Operation failed"));
    QMessageBox box(QMessageBox::Warning,tr("PixelForge Studio"),{},QMessageBox::Ok,this);
    box.setTextFormat(Qt::PlainText);
    box.setText(message.size()>160 ? tr("The operation could not be completed. Open details for the full error.") : message);
    if (message.size()>160) box.setDetailedText(message);
    box.exec();
}
void Studio::dragEnterEvent(QDragEnterEvent *e) {
    const auto urls = e->mimeData()->urls();
    if (!busy && urls.size() == 1 && urls.first().isLocalFile())
        e->acceptProposedAction();
}
void Studio::dropEvent(QDropEvent *e) {
    const auto urls = e->mimeData()->urls();
    if (!busy && urls.size() == 1 && urls.first().isLocalFile()) {
        e->acceptProposedAction();
        openPath(urls.first().toLocalFile());
    }
}
