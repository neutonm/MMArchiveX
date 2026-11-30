#pragma once
#include <QDialog>
#include <QList>
#include <functional>
class QAction;
class QComboBox;
class QAbstractButton;
class QSlider;
class QListWidget;
class QStackedWidget;
class QVBoxLayout;

// Preferences stage edits locally; Cancel leaves the live controls unchanged.
// Shared QAction/widget bindings keep quick settings and the dialog in sync.
class PreferencesDialog final : public QDialog {
public:
    explicit PreferencesDialog(QWidget *parent=nullptr);
    void addPage(const QString &title,const QString &description,const QList<QAction*> &actions);
    void addChoice(const QString &title,const QList<QAction*> &actions);
    void addCombo(const QString &title,QComboBox *source);
    void addCheck(const QString &title,QAbstractButton *source);
    void addSlider(const QString &title,QSlider *source);
    void addCommand(QAction *action,const QString &description={});
    void addBackupOptions();
private:
    void apply();
    QListWidget *navigation_;
    QStackedWidget *pages_;
    QVBoxLayout *page_=nullptr;
    QList<std::function<void()>> changes_;
};
