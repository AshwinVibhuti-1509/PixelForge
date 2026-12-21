#pragma once
#include "BatchQueue.hpp"
#include "RecipeDocument.hpp"
#include <QDialog>
#include <QTimer>
class QListWidget;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QLineEdit;

class BatchStudio final : public QDialog {
public:
    explicit BatchStudio(QWidget *parent, RecipeDocument recipe = {});
    ~BatchStudio() override;
    void addFolder(const QString &path);
    void addFiles(const QStringList &paths);
    void reject() override;
private:
    void run();
    void finish();
    void collectTask();
    QStringList discovered;
    QString scanning;
    bool conflicts(const QString &input) const;
    void stop();
    void loadThumb();
    QListWidget *files;
    QComboBox *recipes, *format;
    QLineEdit *folder;
    QLabel *feedback;
    QPushButton *start, *cancel;
    QProgressBar *progress;
    QWidget *inputs;
    RecipeDocument custom;
    QThread *task = nullptr;
    std::atomic<bool> cancelled{false};
    std::atomic<int> completed{0};
    QueueReport report;
    QString failure;
    QTimer poll, thumbs;
    int nextThumb = 0;
};
