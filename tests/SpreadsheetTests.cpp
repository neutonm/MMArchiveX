#include <QtTest/QTest>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTableView>
#include <QPlainTextEdit>
#include <QAction>
#include <QTimer>
#include "ui/SpreadsheetEditor.h"
class SpreadsheetTests : public QObject {
    Q_OBJECT
private slots:
    void previewDetection() {
        QWidget parent;
        QVERIFY(!createSpreadsheetPreview(&parent, "notes.txt", "one\tline\nplain text", {}));
        QVERIFY(!createSpreadsheetPreview(&parent, "script.lua", "\tfirst()\n\tsecond()", {}));
        QVERIFY(!createSpreadsheetPreview(&parent, "bad.tsv", QString(QChar(0)), {}));
        auto *page = createSpreadsheetPreview(&parent, "one.TSV", "single", {});
        QVERIFY(page);
        QVERIFY(page->findChild<QPlainTextEdit*>()->isReadOnly());
    }
    void editPreviewCell() {
        QWidget parent;
        QString saved;
        auto *page = createSpreadsheetPreview(&parent, "dialogue.txt",
            "id\ttext\r\n1\tFirst\nsecond\r\nshort\r\n",
            [&](const QString &text) { saved = text; return true; });
        QVERIFY(page);
        auto *table = page->findChild<QTableView*>();
        QCOMPARE(table->model()->rowCount(), 3);
        table->setCurrentIndex(table->model()->index(1, 1));
        auto *cell = page->findChild<QPlainTextEdit*>();
        QCOMPARE(cell->toPlainText(), QString("First\nsecond"));
        cell->setPlainText("New\nvalue");
        page->findChild<QPushButton*>()->click();
        QCOMPARE(saved, QString("id\ttext\r\n1\tNew\nvalue\r\nshort\r\n"));
    }
    void unchangedRagged() {
        QString text="a\tb\t\nshort\n\nend\t\n";const auto original=text;
        QTimer::singleShot(0,[] {auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d){QFAIL("Spreadsheet dialog not active");return;}d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();});
        QVERIFY(editSpreadsheet(nullptr,"fixture.txt",text));QCOMPARE(text,original);
    }
    void editLongCellAndInsertRow() {
        QString text="a\tb\nshort\n";
        QTimer::singleShot(0,[] {auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d){QFAIL("Spreadsheet dialog not active");return;}auto *table=d->findChild<QTableView*>();table->setCurrentIndex(table->model()->index(1,0));d->findChild<QPlainTextEdit*>()->setPlainText("A long description");
            for(auto *a:d->findChildren<QAction*>())if(a->text()=="Insert rows before selection"){a->trigger();break;}
            d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();});
        QVERIFY(editSpreadsheet(nullptr,"fixture.txt",text));QCOMPARE(text,QString("a\tb\n\t\nA long description\n"));
    }
    void multilineMMRoundTrip() {
        QString text="id\tdialogue\r\n1\tFirst line\nSecond line\r\n2\tAnother\r\n";
        QTimer::singleShot(0,[] {auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d){QFAIL("Spreadsheet dialog not active");return;}auto *table=d->findChild<QTableView*>();QCOMPARE(table->model()->rowCount(),3);QCOMPARE(table->model()->index(1,1).data().toString(),QString("First line\nSecond line"));table->setCurrentIndex(table->model()->index(1,1));d->findChild<QPlainTextEdit*>()->setPlainText("Changed\nTwo lines");d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();});
        QVERIFY(editSpreadsheet(nullptr,"NPCText.txt",text));QCOMPARE(text,QString("id\tdialogue\r\n1\tChanged\nTwo lines\r\n2\tAnother\r\n"));
    }
    void unchangedCRLFAndCR() {
        for(QString text: {QString("a\tb\r\nshort\t\r\n"),QString("a\tb\rshort\t\r")}){const auto original=text;QTimer::singleShot(0,[]{auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(d)d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();});QVERIFY(editSpreadsheet(nullptr,"fixture.txt",text));QCOMPARE(text,original);}
    }
    void cancelDoesNotChange() {
        QString text="a\tb\n";const auto original=text;
        QTimer::singleShot(0,[] {auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d){QFAIL("Spreadsheet dialog not active");return;}auto *table=d->findChild<QTableView*>();table->model()->setData(table->model()->index(0,0),"modified",Qt::EditRole);d->reject();});
        QVERIFY(!editSpreadsheet(nullptr,"fixture.txt",text));QCOMPARE(text,original);
    }
};
QTEST_MAIN(SpreadsheetTests)
#include "SpreadsheetTests.moc"
