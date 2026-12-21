#include "RecipePanel.hpp"
#include <QtWidgets>
#include "Operations.hpp"
#include "Image.hpp"
#include <array>
namespace fs = std::filesystem;
RecipePanel::RecipePanel(QWidget *parent,const RecipeDocument &doc,bool loaded,QString adjustment)
    : QDialog(parent) {
    setWindowTitle(tr("Forge Recipes"));
    resize(680,550);
    auto *layout=new QVBoxLayout(this);
    auto *title=new QLabel(tr("Forge Recipes"));
    title->setObjectName("heading");
    layout->addWidget(title);
    layout->addWidget(new QLabel(tr("Run checked steps from top to bottom. Apply creates one undo revision.")));
    auto *form=new QGridLayout;
    auto *op=new QComboBox;
    op->setAccessibleName(tr("Recipe operation"));
    op->setObjectName("recipeOperation");
    for (const auto &item:forge::operations) op->addItem(tr(item.label),item.key);
    op->addItem(tr("Black and white"),"bw");
    op->addItem(tr("Document enhancement"),"document");
    op->addItem(tr("Thumbnail"),"thumbnail");
    op->addItem(tr("Vintage"),"vintage");
    auto *advanced=new QCheckBox(tr("Edit raw token"));
    advanced->setObjectName("advanced");
    auto *head=new QHBoxLayout;
    head->addWidget(op,1);
    head->addWidget(advanced);
    layout->addLayout(head);
    layout->addLayout(form);
    std::array<QSpinBox*,4> numbers;
    std::array<QLabel*,4> names;
    for (int i=0;i<4;++i) {
        numbers[i]=new QSpinBox;
        numbers[i]->setObjectName(QString("param%1").arg(i));
        names[i]=new QLabel;
        names[i]->setBuddy(numbers[i]);
        form->addWidget(names[i],i/2,2*(i%2));
        form->addWidget(numbers[i],i/2,2*(i%2)+1);
    }
    auto *angle=new QComboBox;
    angle->setObjectName("recipeAngle");
    angle->setAccessibleName(tr("Clockwise rotation"));
    angle->addItems({"90°","180°","270°"});
    layout->addWidget(angle);
    auto *edit=new QHBoxLayout;
    layout->addLayout(edit);
    input=new QComboBox;
    input->setObjectName("recipeToken");
    input->setEditable(true);
    input->setInsertPolicy(QComboBox::NoInsert);
    input->setAccessibleName(tr("Operation and parameters"));
    input->lineEdit()->setMaxLength(int(RecipeDocument::maxTokenBytes));
    input->addItems({"gray","invert","sepia","brightness=15","contrast=115","saturation=85","threshold=160",
                     "blur=2","sharpen","edges","pixelate=8","rotate=90","flip-h","flip-v","resize=640,480",
                     "fit=800,600","crop=0,0,100,100","bw","document","vintage","thumbnail"});
    edit->addWidget(input,1);
    input->hide();
    auto encode=[=] {
        QString word=op->currentData().toString();
        QStringList args;
        if (word=="rotate") args<<QString::number(90*(angle->currentIndex()+1));
        for (auto *field:numbers) if (!field->isHidden()) args<<QString::number(field->value());
        if (!args.isEmpty()) word+="="+args.join(',');
        QSignalBlocker silent(input);
        input->setEditText(word);
    };
    auto configure=[=](QString token) {
        int index=op->currentIndex();
        const auto key=op->currentData().toString();
        const bool crop=key=="crop", pair=key=="fit" || key=="resize";
        const auto *spec=index>=0 && index<int(std::size(forge::operations))?&forge::operations[index]:nullptr;
        const int count=crop?4:pair?2:spec && spec->low!=spec->high?1:0;
        QStringList args=token.section('=',1).split(',',Qt::SkipEmptyParts);
        angle->setVisible(key=="rotate");
        {
            QSignalBlocker silent(angle);
            angle->setCurrentIndex(key=="rotate" && args.size()==1?args[0].toInt()/90-1:0);
        }
        for (int i=0;i<4;++i) {
            auto *field=numbers[i];
            QSignalBlocker silent(field);
            names[i]->setVisible(i<count);
            field->setVisible(i<count);
            if (i>=count) continue;
            const bool offset=crop && i<2;
            const QString label=count==1?(key=="blur"?tr("Radius"):tr(spec->label)):
                offset?(i?tr("Y"):tr("X")):(i%2?tr("Height"):tr("Width"));
            names[i]->setText(label);
            field->setAccessibleName(label);
            field->setRange(count==1?spec->low:offset?0:1,count==1?spec->high:Image::maxSide-int(offset));
            field->setSuffix(key=="contrast" || key=="saturation"?"%":count>1 || key=="blur" || key=="pixelate"?" px":"");
            field->setValue(i<args.size()?args[i].toInt():count==1?spec->initial:offset?0:crop?100:i?480:640);
        }
    };
    auto decode=[=] {
        auto text=input->currentText();
        int i=op->findData(text.section('=',0,0));
        if (i<0) return;
        QSignalBlocker silent(op);
        op->setCurrentIndex(i);
        configure(text);
    };
    connect(op,&QComboBox::currentIndexChanged,this,[=]{configure({});encode();});
    for (auto *field:numbers) connect(field,&QSpinBox::valueChanged,this,encode);
    connect(angle,&QComboBox::currentIndexChanged,this,encode);
    connect(input,&QComboBox::currentTextChanged,this,decode);
    connect(advanced,&QCheckBox::toggled,this,[=](bool raw){
        input->setVisible(raw);
        op->setEnabled(!raw);
        angle->setEnabled(!raw);
        for (auto *field:numbers) field->setEnabled(!raw);
        if (!raw) { decode();encode(); }
    });
    decode();
    edit->addStretch();
    auto button=[&](QBoxLayout *row,QString text,const char *id,auto fn) {
        auto *b=new QPushButton(text);
        b->setAutoDefault(false);
        b->setObjectName(id);
        row->addWidget(b);
        connect(b,&QPushButton::clicked,this,fn);
        return b;
    };
    auto *body=new QHBoxLayout;
    layout->addLayout(body,1);
    steps=new QListWidget;
    steps->setObjectName("steps");
    steps->setSpacing(3);
    steps->setAccessibleName(tr("Processing order. Space toggles the selected step."));
    body->addWidget(steps,1);
    auto *order=new QVBoxLayout;
    body->addLayout(order);
    auto store=[this](bool replace) {
        try {
            const auto text=input->currentText().trimmed();
            RecipeDocument{{{true,text.toStdString()}}}.validate();
            if (replace) {
                if (!steps->currentItem()) {status->setText(tr("Select a step first."));return;}
                steps->currentItem()->setText(text);
            } else {
                if (steps->count()>=int(RecipeDocument::maxSteps)) {status->setText(tr("Maximum 128 steps."));return;}
                insert(text,true);
            }
        } catch (const std::exception &e) {status->setText(QString::fromUtf8(e.what()));}
    };
    button(edit,tr("Add"),"addStep",[store]{store(false);});
    button(edit,tr("Update selected"),"editStep",[store]{store(true);});
    auto move=[this](int delta) {
        int from=steps->currentRow(),to=from+delta;
        if (from<0 || to<0 || to>=steps->count()) return;
        auto *item=steps->takeItem(from);
        steps->insertItem(to,item);
        steps->setCurrentRow(to);
        status->setText(tr("Order changed"));
    };
    button(order,tr("Move up"),"stepUp",[move]{move(-1);})->setShortcut(QKeySequence("Alt+Up"));
    button(order,tr("Move down"),"stepDown",[move]{move(1);})->setShortcut(QKeySequence("Alt+Down"));
    button(order,tr("Remove"),"removeStep",[this]{
        if (steps->currentRow()<0) return;
        delete steps->takeItem(steps->currentRow());
        status->setText(tr("Step removed"));
    });
    order->addStretch();
    button(order,tr("Validate"),"validate",[this]{validate(0);});
    button(order,tr("Load…"),"loadRecipe",[this]{
        auto path=QFileDialog::getOpenFileName(this,tr("Load recipe"));
        if (!path.isEmpty()) loadFrom(path);
    });
    button(order,tr("Save new…"),"saveRecipe",[this]{
        auto path=QFileDialog::getSaveFileName(this,tr("Save new recipe"),"recipe.pfr",
                tr("Forge recipe (*.pfr)"),nullptr,QFileDialog::DontConfirmOverwrite);
        if (!path.isEmpty()) saveTo(path);
    });
    status=new QLabel;
    status->setWordWrap(true);
    status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    status->setTextFormat(Qt::PlainText);
    status->setObjectName("recipeStatus");
    layout->addWidget(status);
    auto *actions=new QHBoxLayout;
    layout->addLayout(actions);
    button(actions,tr("Cancel"),"discardRecipe",[this]{reject();});
    actions->addStretch();
    button(actions,tr("Keep for batch"),"keep",[this]{validate(Keep);});
    button(actions,tr("Preview"),"previewRecipe",[this]{validate(Preview);})->setEnabled(loaded);
    button(actions,tr("Apply recipe"),"applyRecipe",[this]{validate(Apply);})->setEnabled(loaded);
    connect(steps,&QListWidget::currentTextChanged,input,&QComboBox::setEditText);
    connect(steps,&QListWidget::itemChanged,this,[this]{status->setText(tr("Edited · validate before running"));});
    for (const auto &step:doc.steps) insert(QString::fromStdString(step.token),step.enabled);
    if (doc.steps.empty()) input->setEditText(adjustment);
    status->setText(tr("Choose an operation and its settings. Add appends a step. Space toggles the selected step."));
}
void RecipePanel::insert(QString token,bool enabled) {
    auto *item=new QListWidgetItem(token,steps);
    item->setCheckState(enabled?Qt::Checked:Qt::Unchecked);
    item->setSizeHint({180,30});
    steps->setCurrentItem(item);
}
RecipeDocument RecipePanel::document() const {
    RecipeDocument result;
    for (int i=0;i<steps->count();++i) {
        auto *item=steps->item(i);
        result.steps.push_back({item->checkState()==Qt::Checked,item->text().toStdString()});
    }
    return result;
}
void RecipePanel::validate(int result) {
    try {
        auto recipe=document().compile();
        status->setText(tr("Valid · %1 active operations").arg(recipe.steps.size()));
        if (result) done(result);
    } catch (const std::exception &e) {status->setText(QString::fromUtf8(e.what()));}
}
bool RecipePanel::saveTo(QString path) {
    try {
        saveRecipeDocument(fs::u8path(path.toStdString()),document());
        status->setText(tr("Saved %1").arg(path));
        return true;
    } catch (const std::exception &e) {status->setText(QString::fromUtf8(e.what()));return false;}
}
bool RecipePanel::loadFrom(QString path) {
    try {
        auto doc=loadRecipeDocument(fs::u8path(path.toStdString()));
        steps->clear();
        for (const auto &step:doc.steps) insert(QString::fromStdString(step.token),step.enabled);
        status->setText(tr("Loaded %1 steps").arg(steps->count()));
        return true;
    } catch (const std::exception &e) {status->setText(QString::fromUtf8(e.what()));return false;}
}
