#include "ui/PreferencesDialog.h"
#include <QAction>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QComboBox>
#include <QTest>

class PreferencesTests : public QObject {
    Q_OBJECT
private slots:
    void stagedChanges(){
        QAction setting("Example",nullptr);setting.setCheckable(true);
        PreferencesDialog dialog;dialog.addPage("General","General options",{&setting});
        auto *check=dialog.findChild<QCheckBox*>();QVERIFY(check);check->setChecked(true);
        QVERIFY(!setting.isChecked());
        auto *buttons=dialog.findChild<QDialogButtonBox*>();QVERIFY(buttons);
        buttons->button(QDialogButtonBox::Apply)->click();QVERIFY(setting.isChecked());
        check->setChecked(false);buttons->button(QDialogButtonBox::Cancel)->click();QVERIFY(setting.isChecked());
    }
    void comboBinding(){
        QComboBox source;source.addItems({"One","Two"});
        PreferencesDialog dialog;dialog.addPage("Browser","Browser options",{});dialog.addCombo("Example",&source);
        auto *combo=dialog.findChild<QComboBox*>();QVERIFY(combo);combo->setCurrentIndex(1);QCOMPARE(source.currentIndex(),0);
        dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();QCOMPARE(source.currentIndex(),1);
    }
};
QTEST_MAIN(PreferencesTests)
#include "PreferencesTests.moc"
