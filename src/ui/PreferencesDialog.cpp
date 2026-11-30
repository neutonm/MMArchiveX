#include "PreferencesDialog.h"
#include <QAction>
#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QTimer>
#include <QPointer>

PreferencesDialog::PreferencesDialog(QWidget *parent):QDialog(parent) {
    setWindowTitle(tr("Preferences")); resize(680,490); setMinimumSize(440,320);
    auto *outer=new QVBoxLayout(this);
    auto *body=new QHBoxLayout; outer->addLayout(body,1);
    navigation_=new QListWidget(this); navigation_->setMaximumWidth(145); navigation_->setMinimumWidth(105);
    navigation_->setSpacing(3); navigation_->setUniformItemSizes(true);
    pages_=new QStackedWidget(this); body->addWidget(navigation_); body->addWidget(pages_,1);
    connect(navigation_,&QListWidget::currentRowChanged,pages_,&QStackedWidget::setCurrentIndex);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::Apply,this);
    outer->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,this,[this]{apply();accept();});
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Apply),&QPushButton::clicked,this,[this]{apply();});
}
void PreferencesDialog::addPage(const QString &title,const QString &description,const QList<QAction*> &actions) {
    auto *scroll=new QScrollArea(pages_); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame);
    auto *content=new QWidget(scroll); auto *layout=new QVBoxLayout(content); layout->setContentsMargins(12,8,12,8);layout->setSpacing(10);
    auto *heading=new QLabel(title,content); auto font=heading->font(); font.setPointSizeF(font.pointSizeF()+4);font.setBold(true);heading->setFont(font);layout->addWidget(heading);
    auto *sub=new QLabel(description,content);sub->setWordWrap(true); layout->addWidget(sub);
    auto *rule=new QFrame(content);rule->setFrameShape(QFrame::HLine);rule->setFrameShadow(QFrame::Sunken);layout->addWidget(rule);
    page_=new QVBoxLayout;page_->setSpacing(8);layout->addLayout(page_);layout->addStretch(1);
    for(auto *action:actions) {
        auto *check=new QCheckBox(QString(action->text()).remove('&'),content);check->setChecked(action->isChecked());check->setToolTip(action->toolTip());page_->addWidget(check);
        changes_.append([action,check]{if(action->isChecked()!=check->isChecked())action->trigger();});
    }
    scroll->setWidget(content);pages_->addWidget(scroll); navigation_->addItem(title);
    if(navigation_->currentRow()<0)navigation_->setCurrentRow(0);
}
void PreferencesDialog::addChoice(const QString &title,const QList<QAction*> &actions){
    page_->addWidget(new QLabel(title));auto *combo=new QComboBox;int selected=0;
    for(int i=0;i<actions.size();++i){combo->addItem(actions.at(i)->text());if(actions.at(i)->isChecked())selected=i;}
    combo->setCurrentIndex(selected);page_->addWidget(combo);
    changes_.append([actions,combo]{const int i=combo->currentIndex();if(i>=0&&i<actions.size()&&!actions.at(i)->isChecked())actions.at(i)->trigger();});
}
void PreferencesDialog::addCombo(const QString &title,QComboBox *source){
    page_->addWidget(new QLabel(title));auto *combo=new QComboBox;
    for(int i=0;i<source->count();++i)combo->addItem(source->itemText(i));combo->setCurrentIndex(source->currentIndex());page_->addWidget(combo);
    changes_.append([source,combo]{source->setCurrentIndex(combo->currentIndex());});
}
void PreferencesDialog::addCheck(const QString &title,QAbstractButton *source){
    auto *check=new QCheckBox(title);check->setChecked(source->isChecked());page_->addWidget(check);
    changes_.append([source,check]{source->setChecked(check->isChecked());});
}
void PreferencesDialog::addSlider(const QString &title,QSlider *source){
    page_->addWidget(new QLabel(title));auto *row=new QHBoxLayout;auto *slider=new QSlider(Qt::Horizontal);slider->setRange(source->minimum(),source->maximum());slider->setValue(source->value());auto *value=new QLabel(QString::number(slider->value())+"%");
    connect(slider,&QSlider::valueChanged,value,[value](int n){value->setText(QString::number(n)+"%");});row->addWidget(slider,1);row->addWidget(value);page_->addLayout(row);
    changes_.append([source,slider]{source->setValue(slider->value());});
}
void PreferencesDialog::addCommand(QAction *action,const QString &description){
    auto *button=new QPushButton(action->icon(),QString(action->text()).remove('&'));button->setEnabled(action->isEnabled());page_->addWidget(button);
    if(!description.isEmpty()){auto *label=new QLabel(description);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);page_->addWidget(label);}
    // Commands intentionally leave Preferences, applying changes only on request.
    connect(button,&QPushButton::clicked,this,[this,action]{
        apply();accept(); QTimer::singleShot(0,action,[action]{action->trigger();});
    });
    button->setToolTip(tr("Apply preferences and run this command"));
}
void PreferencesDialog::addBackupOptions(){
    QSettings settings;
    page_->addWidget(new QLabel(tr("Maximum retained backups per archive")));
    auto *limit=new QSpinBox;limit->setRange(0,10000);limit->setSpecialValueText(tr("Unlimited"));limit->setValue(settings.value("archive/backupLimit",0).toInt());page_->addWidget(limit);
    page_->addWidget(new QLabel(tr("Backup directory")));auto *row=new QHBoxLayout;auto *path=new QLineEdit(settings.value("archive/backupDirectory").toString());path->setPlaceholderText(tr("Empty = beside archive"));auto *browse=new QPushButton(tr("Browse…"));auto *reset=new QPushButton(tr("Reset"));row->addWidget(path,1);row->addWidget(browse);row->addWidget(reset);page_->addLayout(row);
    connect(browse,&QPushButton::clicked,this,[this,path]{const auto dir=QFileDialog::getExistingDirectory(this,tr("Choose backup directory"),path->text().isEmpty()?QDir::homePath():path->text());if(!dir.isEmpty())path->setText(dir);});connect(reset,&QPushButton::clicked,path,&QLineEdit::clear);
    changes_.append([limit,path]{QSettings settings;settings.setValue("archive/backupLimit",limit->value());const auto dir=path->text().trimmed();settings.setValue("archive/backupDirectory",dir.isEmpty()?QString():QDir(dir).absolutePath());});
}
void PreferencesDialog::apply(){for(const auto &change:changes_)change();}
