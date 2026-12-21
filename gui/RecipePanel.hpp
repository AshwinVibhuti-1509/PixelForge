#pragma once
#include "RecipeDocument.hpp"
#include <QDialog>
class QListWidget;
class QComboBox;
class QLabel;

class RecipePanel final : public QDialog {
public:
    enum Result { Keep=1, Preview, Apply };
    RecipePanel(QWidget *parent,const RecipeDocument &doc,bool loaded,QString adjustment);
    RecipeDocument document() const;
    bool saveTo(QString path);
    bool loadFrom(QString path);
private:
    QListWidget *steps;
    QComboBox *input;
    QLabel *status;
    void insert(QString token,bool enabled);
    void validate(int result);
};
