#include "BatchStudio.hpp"
#include <QtWidgets>
#include <algorithm>
namespace fs = std::filesystem;

BatchStudio::BatchStudio(QWidget *parent, RecipeDocument recipe)
    : QDialog(parent), custom(std::move(recipe)) {
    setWindowTitle(tr("Batch Studio"));
    resize(760,530);
    auto *column=new QVBoxLayout(this);
    auto *heading=new QLabel(tr("Batch Studio"));
    heading->setObjectName("heading");
    column->addWidget(heading);
    column->addWidget(new QLabel(tr("Each input creates a new file. Existing files are kept.")));
    inputs=new QWidget;
    auto *body=new QVBoxLayout(inputs);
    body->setContentsMargins(0,6,0,0);
    column->addWidget(inputs);
    auto *bar=new QHBoxLayout;
    body->addLayout(bar);
    auto button=[&](QHBoxLayout *layout,QString text,auto callback) {
        auto *b=new QPushButton(text);
        layout->addWidget(b);
        connect(b,&QPushButton::clicked,this,callback);
        b->setAutoDefault(false);
        return b;
    };
    files=new QListWidget;
    files->setObjectName("batchFiles");
    files->setAccessibleName(tr("Input images and export results"));
    files->setIconSize(QSize(64,44));
    files->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    files->setTextElideMode(Qt::ElideMiddle);
    files->setSelectionMode(QAbstractItemView::ExtendedSelection);
    body->addWidget(files,1);
    button(bar,tr("Add images…"),[this]{
        addFiles(QFileDialog::getOpenFileNames(this,tr("Choose images"),{},tr("Images (*.png *.jpg *.jpeg *.ppm)")));
    });
    button(bar,tr("Add folder…"),[this]{
        auto path=QFileDialog::getExistingDirectory(this,tr("Add images from folder · top level only"));
        if (!path.isEmpty()) addFolder(path);
    })->setObjectName("addFolder");
    button(bar,tr("Remove selected"),[this]{
        for (auto *item:files->selectedItems()) delete item;
        nextThumb=0;
        thumbs.start();
    });
    bar->addStretch();
    bar=new QHBoxLayout;
    body->addLayout(bar);
    bar->addWidget(new QLabel(tr("Processing recipe")));
    recipes=new QComboBox;
    recipes->setMinimumContentsLength(14);
    recipes->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    recipes->setObjectName("batchRecipes");
    recipes->setAccessibleName(tr("Batch recipe"));
    recipes->addItem(tr("Document"),"document");
    recipes->addItem(tr("Vintage"),"vintage");
    recipes->addItem(tr("Thumbnail"),"thumbnail");
    recipes->addItem(tr("Black and white"),"bw");
    auto selectCustom=[this](QString name) {
        if (recipes->count()>4) recipes->removeItem(4);
        recipes->addItem(name,"custom");
        recipes->setCurrentIndex(4);
    };
    if (!custom.steps.empty()) selectCustom(tr("Forge recipe"));
    bar->addWidget(recipes);
    button(bar,tr("Load recipe…"),[this,selectCustom]{
        auto path=QFileDialog::getOpenFileName(this,tr("Choose recipe"));
        if (path.isEmpty()) return;
        try {
            auto doc=loadRecipeDocument(fs::u8path(path.toStdString()));
            doc.compile();
            custom=std::move(doc);
            selectCustom(QFileInfo(path).fileName());
        } catch (const std::exception &e) {feedback->setText(QString::fromUtf8(e.what()));}
    });
    auto *paths=new QHBoxLayout;
    body->addLayout(paths);
    folder=new QLineEdit;
    folder->setPlaceholderText(tr("Output directory"));
    folder->setAccessibleName(tr("Output directory"));
    folder->setObjectName("batchFolder");
    paths->addWidget(folder,1);
    button(paths,tr("Browse…"),[this]{
        auto dir=QFileDialog::getExistingDirectory(this,tr("Choose output directory"));
        if (!dir.isEmpty()) folder->setText(dir);
    });
    format=new QComboBox;
    format->setAccessibleName(tr("Output format"));
    format->addItems({".png",".jpg",".ppm"});
    paths->addWidget(format);
    progress=new QProgressBar;
    progress->setAccessibleName(tr("Files completed"));
    progress->setValue(0);
    column->addWidget(progress);
    feedback=new QLabel(tr("Folders include the top level only. Repeated inputs produce separate files."));
    feedback->setWordWrap(true);
    feedback->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    feedback->setTextFormat(Qt::PlainText);
    feedback->setObjectName("batchResult");
    column->addWidget(feedback);
    auto *actions=new QHBoxLayout;
    column->addLayout(actions);
    button(actions,tr("Close"),[this]{reject();});
    actions->addStretch();
    cancel=button(actions,tr("Cancel remaining"),[this]{stop();});
    cancel->setObjectName("batchCancel");
    cancel->setEnabled(false);
    start=button(actions,tr("Export queue"),[this]{run();});
    start->setObjectName("batchRun");
    connect(&poll,&QTimer::timeout,this,[this]{collectTask();});
    thumbs.setInterval(18);
    connect(&thumbs,&QTimer::timeout,this,[this]{loadThumb();});
}
bool BatchStudio::conflicts(const QString &input) const {
    if (folder->text().isEmpty()) return false;
    return QFileInfo(input)==QFileInfo(folder->text());
}
void BatchStudio::addFolder(const QString &path) {
    if (task || path.isEmpty()) return;
    if (conflicts(path)) {
        feedback->setText(tr("Choose an input folder different from the output directory."));
        return;
    }
    const int remaining=10000-files->count();
    cancelled=false;
    completed=0;
    failure.clear();
    discovered.clear();
    scanning=path;
    task=QThread::create([this,path,remaining]{
        try {
            const auto dir=fs::u8path(path.toStdString());
            for (const auto &entry:fs::directory_iterator(dir)) {
                if (cancelled.load()) return;
                if (!fs::is_regular_file(entry.symlink_status())) continue;
                const auto file=QString::fromStdString(entry.path().u8string());
                const auto ext=QFileInfo(file).suffix().toLower();
                if (ext!="png" && ext!="jpg" && ext!="jpeg" && ext!="ppm") continue;
                if (discovered.size()>=remaining) {
                    failure=tr("Folder exceeds the 10,000 file limit. No images added.");
                    return;
                }
                discovered.append(file);
            }
            std::sort(discovered.begin(),discovered.end());
        } catch (const fs::filesystem_error &) {
            failure=tr("Cannot read this folder. Check its location and permissions.");
        } catch (...) {failure=tr("Could not finish reading the folder. No images added.");}
    });
    progress->setRange(0,0);
    inputs->setEnabled(false);
    start->setEnabled(false);
    cancel->setEnabled(true);
    thumbs.stop();
    feedback->setText(tr("Reading folder entries…"));
    poll.start(50);
    task->start();
}
void BatchStudio::collectTask() {
    if (!task) return;
    if (scanning.isEmpty()) progress->setValue(completed.load());
    if (!task->isFinished()) return;
    task->wait();
    delete task;
    task=nullptr;
    poll.stop();
    if (scanning.isEmpty()) {finish();return;}
    progress->setRange(0,1);
    progress->setValue(0);
    if (cancelled) feedback->setText(tr("Folder import cancelled. No images added."));
    else if (!failure.isEmpty()) feedback->setText(failure);
    else if (discovered.isEmpty()) feedback->setText(tr("No supported images in this folder. Subfolders are excluded."));
    else {
        const int first=files->count();
        addFiles(discovered);
        for (int i=first;i<files->count();++i) files->item(i)->setData(Qt::UserRole+1,scanning);
        feedback->setText(tr("%1 images added in filename order. Repeated inputs are separate jobs.").arg(discovered.size()));
    }
    discovered.clear();
    scanning.clear();
    inputs->setEnabled(true);
    start->setEnabled(true);
    cancel->setEnabled(false);
    thumbs.start();
}
void BatchStudio::addFiles(const QStringList &paths) {
    if (task) return;
    if (paths.size()>10000-files->count()) {
        feedback->setText(tr("The queue holds up to 10,000 images."));
        return;
    }
    for (const auto &path:paths) {
        auto *item=new QListWidgetItem(QFileInfo(path).fileName(),files);
        item->setData(Qt::UserRole,path);
        item->setToolTip(Qt::convertFromPlainText(path));
    }
    thumbs.start();
}
void BatchStudio::loadThumb() {
    if (nextThumb>=files->count() || nextThumb>=32) {thumbs.stop();return;}
    auto *item=files->item(nextThumb++);
    const auto path=item->data(Qt::UserRole).toString();
    if (!QFileInfo(path).isFile() || QFileInfo(path).size()>8*1024*1024) return;
    QImageReader reader(path);
    auto size=reader.size();
    if (size.isEmpty() || qint64(size.width())*size.height()>2000000) return;
    reader.setScaledSize(size.scaled(64,44,Qt::KeepAspectRatio).expandedTo({1,1}));
    item->setIcon(QPixmap::fromImage(reader.read()));
}
void BatchStudio::run() {
    if (task) return;
    if (!files->count() || !QDir::isAbsolutePath(folder->text())) {
        feedback->setText(tr("Add images and choose an absolute output directory."));
        return;
    }
    QSet<QString> checked;
    for (int i=0;i<files->count();++i) {
        const auto group=files->item(i)->data(Qt::UserRole+1).toString();
        if (group.isEmpty() || checked.contains(group)) continue;
        if (conflicts(group)) {
            feedback->setText(tr("Output directory matches an imported folder. Choose a separate destination."));
            return;
        }
        checked.insert(group);
    }
    std::vector<fs::path> paths;
    for (int i=0;i<files->count();++i) {
        auto *item=files->item(i);
        auto path=item->data(Qt::UserRole).toString();
        item->setText(QFileInfo(path).fileName());
        paths.push_back(fs::u8path(path.toStdString()));
    }
    auto doc=custom;
    if (recipes->currentIndex()!=4) doc.steps={{true,recipes->currentData().toString().toStdString()}};
    const auto dest=fs::u8path(folder->text().toStdString());
    const auto ext=format->currentText().toStdString();
    cancelled=false;
    completed=0;
    failure.clear();
    report={};
    progress->setRange(0,files->count());
    progress->setValue(0);
    task=QThread::create([this,paths=std::move(paths),doc,dest,ext]{
        try {
            report=processQueue(paths,dest,ext,doc.compile(),cancelled,
                [this](const QueueEntry&,std::size_t count,std::size_t){completed=int(count);});
        } catch (const std::exception &e) {failure=QString::fromUtf8(e.what());}
        catch (...) {failure=tr("Queue interrupted. Check the destination before trying again.");}
    });
    progress->setFormat(tr("%v of %m   ·   %p%"));
    inputs->setEnabled(false);
    start->setEnabled(false);
    cancel->setEnabled(true);
    thumbs.stop();
    feedback->setText(tr("Exporting · the current file can finish after cancellation."));
    poll.start(80);
    task->start();
}
void BatchStudio::finish() {
    progress->setValue(completed.load());
    int saved=0,failed=0,stopped=0,i=0;
    for (const auto &entry:report.entries) {
        auto *item=files->item(i++);
        QString status;
        if (entry.state==QueueState::Published) {
            ++saved;
            status=tr("Saved  ·  ")+QString::fromStdString(entry.destination.u8string());
        } else if (entry.state==QueueState::Cancelled) {++stopped;status=tr("Cancelled");}
        else {++failed;status=tr("Failed  ·  ")+QString::fromStdString(entry.error);}
        item->setText(status+"    ·    "+item->text());
        item->setToolTip(Qt::convertFromPlainText(item->data(Qt::UserRole).toString()+"\n"+status));
    }
    feedback->setText(failure.isEmpty()?tr("%1 saved   ·   %2 failed   ·   %3 cancelled").arg(saved).arg(failed).arg(stopped):failure);
    inputs->setEnabled(true);
    start->setEnabled(true);
    cancel->setEnabled(false);
    thumbs.start();
}
void BatchStudio::stop() {
    cancelled=true;
    cancel->setEnabled(false);
    feedback->setText(scanning.isEmpty()?tr("Cancelling after the current file…"):tr("Stopping folder import…"));
}
void BatchStudio::reject() {
    if (task) {stop();return;}
    QDialog::reject();
}
BatchStudio::~BatchStudio() {
    cancelled=true;
    if (task) {task->wait();delete task;}
}
