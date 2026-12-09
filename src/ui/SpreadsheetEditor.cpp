#include "SpreadsheetEditor.h"
#include <QAbstractTableModel>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QKeyEvent>
#include <QMimeData>
#include <QKeySequence>
#include <QAction>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QScrollBar>
#include <QItemSelectionModel>
#include <algorithm>
#include <functional>
#include <utility>
namespace {
using Rows = QList<QStringList>;
constexpr int maxRows=100000, maxCols=2048;
constexpr qint64 maxCells=4000000;
bool validSize(qint64 r,qint64 c){return r>=1 && c>=1 && r<=maxRows && c<=maxCols && r*c<=maxCells;}
bool validCell(const QString &s){return !s.contains('\t')&&!s.contains('\r')&&!s.contains(QChar(0));}
QString recordSeparator(const QString &text) {
    if(text.contains("\r\n"))return "\r\n";
    if(text.contains('\r'))return "\r";
    return "\n";
}
Rows parse(const QString &text,const QString &sep) {
    Rows out;for(const auto &line:text.split(sep,Qt::KeepEmptyParts))out<<line.split('\t',Qt::KeepEmptyParts);return out;
}
QString serialize(const Rows &rows,const QString &sep="\r\n"){QStringList lines;for(const auto &r:rows)lines<<r.join('\t');return lines.join(sep);}
int width(const Rows &rows){int n=1;for(const auto &r:rows)n=qMax(n,int(r.size()));return n;}
class LongCell final: public QPlainTextEdit {
public:
    using QPlainTextEdit::QPlainTextEdit;
protected:
    void insertFromMimeData(const QMimeData *m) override {
        auto text=m->text();text.replace("\r\n","\n");text.replace('\r','\n');
        if(validCell(text))insertPlainText(text);
    }
};
class Sheet final:public QAbstractTableModel {
public:
    Sheet(Rows data,QObject *parent):QAbstractTableModel(parent),rows(std::move(data)),cols(width(rows)){}
    int rowCount(const QModelIndex &p={})const override{return p.isValid()?0:int(rows.size());}
    int columnCount(const QModelIndex &p={})const override{return p.isValid()?0:cols;}
    QVariant data(const QModelIndex &i,int role)const override{
        if(!i.isValid()||i.row()>=rowCount()||i.column()>=cols)return {};
        if(role==Qt::DisplayRole||role==Qt::EditRole||role==Qt::ToolTipRole)return rows[i.row()].value(i.column());return {};
    }
    QVariant headerData(int s,Qt::Orientation, int role)const override{return role==Qt::DisplayRole?QVariant(s+1):QVariant();}
    Qt::ItemFlags flags(const QModelIndex &i)const override{if(!i.isValid())return Qt::NoItemFlags;return Qt::ItemIsEnabled|Qt::ItemIsSelectable|Qt::ItemIsEditable;}
    bool setData(const QModelIndex &i,const QVariant &v,int role)override{
        if(role!=Qt::EditRole||!i.isValid()||!validCell(v.toString()))return false;
        auto &r=rows[i.row()];const auto s=v.toString();if(r.value(i.column())==s)return true;
        while(r.size()<=i.column())r<<QString();r[i.column()]=s;emit dataChanged(i,i);return true;
    }
    void replace(Rows next,int columns){beginResetModel();rows=std::move(next);cols=columns;endResetModel();}
    Rows rows;int cols;
};
struct Range{int r=0,c=0,nr=1,nc=1;};
Range range(QTableView *table){
    const auto selection=table->selectionModel()->selection();if(selection.isEmpty()){const auto i=table->currentIndex();return {qMax(0,i.row()),qMax(0,i.column()),1,1};}
    int r=selection.first().top(),c=selection.first().left(),b=selection.first().bottom(),d=selection.first().right();
    for(const auto &s:selection){r=qMin(r,s.top());c=qMin(c,s.left());b=qMax(b,s.bottom());d=qMax(d,s.right());}return {r,c,b-r+1,d-c+1};
}
}
QWidget *createSpreadsheetPreview(QWidget *parent, const QString &name, const QString &text,
                                  const std::function<bool(const QString &)> &save) {
    const auto suffix = QFileInfo(name).suffix().toLower();
    const bool explicitTable = suffix == "tsv" || suffix == "tab";
    if (!explicitTable && !text.contains('\t')) return nullptr;
    const auto sep = recordSeparator(text);
    const bool terminated = text.endsWith(sep);
    auto rows = parse(terminated ? text.chopped(sep.size()) : text, sep);
    if (!validSize(rows.size(), width(rows))) return nullptr;
    int tabularRows = 0;
    for (const auto &row : rows) {
        if (row.size() > 1 && !row.first().trimmed().isEmpty()) ++tabularRows;
        for (const auto &cell : row) if (!validCell(cell)) return nullptr;
    }
    if (!explicitTable && tabularRows < 2) return nullptr;

    auto *page = new QWidget(parent);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *table = new QTableView(page);
    auto *model = new Sheet(std::move(rows), table);
    table->setModel(model);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setWordWrap(false);
    layout->addWidget(table, 1);
    auto *cell = new LongCell(page);
    cell->setTabChangesFocus(true);
    cell->setReadOnly(!save);
    cell->setMaximumHeight(cell->fontMetrics().lineSpacing() * 5);
    layout->addWidget(cell);
    auto *button = new QPushButton(QObject::tr("Save cell to archive"), page);
    button->setVisible(bool(save));
    layout->addWidget(button);
    QObject::connect(table->selectionModel(), &QItemSelectionModel::currentChanged, page,
                     [cell, button](const QModelIndex &index) {
        cell->setPlainText(index.data().toString());
        button->setEnabled(false);
    });
    QObject::connect(cell, &QPlainTextEdit::textChanged, page, [=] {
        const auto value = cell->toPlainText();
        button->setEnabled(value != table->currentIndex().data().toString() && validCell(value)
                           && (sep != "\n" || !value.contains('\n')));
    });
    QObject::connect(table, &QTableView::doubleClicked, cell, [cell] { cell->setFocus(); });
    QObject::connect(button, &QPushButton::clicked, page, [=] {
        const auto index = table->currentIndex();
        auto next = model->rows;
        auto &row = next[index.row()];
        while (row.size() <= index.column()) row.append(QString());
        row[index.column()] = cell->toPlainText();
        auto output = serialize(next, sep);
        if (terminated || (next.size() == 1 && sep != "\n" && output.contains('\n'))) output += sep;
        if (save(output)) button->setEnabled(false);
    });
    table->setCurrentIndex(model->index(0, 0));
    return page;
}
bool editSpreadsheet(QWidget *parent,const QString &name,QString &text,const std::function<bool(const QString&)> &validate){
    // A final record terminator is distinct from a blank record. Keep it exact.
    const auto originalSep=recordSeparator(text);
    const bool finalLF=text.endsWith(originalSep);auto rows=parse(finalLF?text.chopped(originalSep.size()):text,originalSep);
    for(const auto &r:rows)for(const auto &c:r)if(!validCell(c)){QMessageBox::warning(parent,"Spreadsheet","Unsupported standalone CR or NUL in a cell. Use the text editor to inspect this file.");return false;}
    if(!validSize(rows.size(),width(rows))){QMessageBox::warning(parent,"Spreadsheet","Table exceeds 100,000 rows, 2,048 columns or 4 million logical cells. Use the text editor.");return false;}
    QDialog dialog(parent);dialog.setWindowTitle("Spreadsheet — "+name);dialog.resize(1050,700);
    auto *layout=new QVBoxLayout(&dialog);auto *menu=new QMenuBar(&dialog);layout->setMenuBar(menu);
    auto *bar=new QToolBar(&dialog);bar->setToolButtonStyle(Qt::ToolButtonTextOnly);layout->addWidget(bar);
    auto *findRow=new QHBoxLayout;auto *find=new QLineEdit(&dialog);find->setPlaceholderText("Find in all cells…");find->setClearButtonEnabled(true);findRow->addWidget(find,1);
    auto *back=new QPushButton("Previous",&dialog),*next=new QPushButton("Next",&dialog);findRow->addWidget(back);findRow->addWidget(next);auto *match=new QCheckBox("Match case",&dialog);findRow->addWidget(match);layout->addLayout(findRow);
    auto *split=new QSplitter(Qt::Vertical,&dialog);layout->addWidget(split,1);
    auto *table=new QTableView(split);auto *model=new Sheet(std::move(rows),table);table->setModel(model);table->setSelectionMode(QAbstractItemView::ContiguousSelection);table->setSelectionBehavior(QAbstractItemView::SelectItems);table->setSortingEnabled(false);table->horizontalHeader()->setDefaultSectionSize(145);table->horizontalHeader()->setSectionsClickable(true);table->verticalHeader()->setSectionsClickable(true);table->verticalHeader()->setDefaultSectionSize(25);table->setWordWrap(false);split->addWidget(table);
    auto *bottom=new QWidget(split);auto *bl=new QVBoxLayout(bottom);auto *label=new QLabel("Selected cell",bottom);bl->addWidget(label);auto *large=new LongCell(bottom);large->setTabChangesFocus(true);large->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);large->setLineWrapMode(QPlainTextEdit::WidgetWidth);large->setPlaceholderText("Select a cell to edit its full contents here.");bl->addWidget(large,1);split->addWidget(bottom);split->setStretchFactor(0,4);split->setStretchFactor(1,1);split->setSizes({475,125});
    auto *status=new QLabel(&dialog);layout->addWidget(status);
    auto *endings=new QComboBox(&dialog);endings->addItems({"CRLF records (MM / multiline)","LF records (Unix)","CR records (legacy)"});endings->setCurrentIndex(originalSep=="\r\n"?0:originalSep=="\n"?1:2);
    auto *endingRow=new QHBoxLayout;endingRow->addWidget(new QLabel("Record endings:",&dialog));endingRow->addWidget(endings);endingRow->addStretch();layout->addLayout(endingRow);
    auto output=[&]{const QString sep=endings->currentIndex()==0?QString("\r\n"):endings->currentIndex()==1?QString("\n"):QString("\r");auto value=serialize(model->rows,sep);const bool needsTerminator=sep!="\n" && model->rowCount()==1 && value.contains('\n');return value+((finalLF||needsTerminator)?sep:QString());};auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);layout->addWidget(buttons);
    auto update=[&]{const auto i=table->currentIndex();const QSignalBlocker block(large);large->setEnabled(i.isValid());large->setPlainText(i.data(Qt::EditRole).toString());label->setText(i.isValid()?QString("Row %1, column %2 — full cell text").arg(i.row()+1).arg(i.column()+1):QString("Selected cell"));status->setText(QString("%1 rows × %2 columns | Tabs delimit cells; Enter inserts a line break inside a cell.").arg(model->rowCount()).arg(model->columnCount()));};
    QObject::connect(table->selectionModel(),&QItemSelectionModel::currentChanged,&dialog,[&]{update();});
    QObject::connect(model,&QAbstractItemModel::dataChanged,&dialog,[&]{if(!large->hasFocus())update();});
    QObject::connect(large,&QPlainTextEdit::textChanged,&dialog,[&]{const auto i=table->currentIndex();if(!i.isValid())return;const auto value=large->toPlainText();if(validCell(value))model->setData(i,value,Qt::EditRole);else status->setText("Tabs and standalone CR are not valid inside a cell.");});
    // Never silently discard invalid content in the long-cell editor.
    auto safe=[&]{if(!validCell(large->toPlainText())){QMessageBox::warning(&dialog,"Invalid cell","A cell cannot contain tabs or standalone CR. Remove them first.");return false;}return true;};
    auto reset=[&](Rows data,int cols,int r,int c){if(!validSize(data.size(),cols)){QMessageBox::warning(&dialog,"Table limit","The operation exceeds the spreadsheet size limit.");return false;}model->replace(std::move(data),cols);table->setCurrentIndex(model->index(qBound(0,r,model->rowCount()-1),qBound(0,c,cols-1)));update();return true;};
    auto *edit=menu->addMenu("&Edit"),*rowMenu=menu->addMenu("&Rows"),*colMenu=menu->addMenu("&Columns");
    auto act=[&](QMenu *m,const QString &title,const QKeySequence &key,const std::function<void()> &fn,bool tool=false){auto *a=m->addAction(title);if(!key.isEmpty())a->setShortcut(key);QObject::connect(a,&QAction::triggered,&dialog,[&,fn]{if(safe())fn();});if(tool)bar->addAction(a);return a;};
    // A dedicated axis menu avoids ambiguity between deleting cells and deleting records.
    auto copy=[&](int axis,bool cut){const auto s=range(table);Rows out;for(int r=axis==2?0:s.r;r<(axis==2?model->rowCount():s.r+s.nr);++r){if(axis==1)out<<model->rows[r];else{QStringList line;for(int c=s.c;c<s.c+s.nc;++c)line<<model->rows[r].value(c);out<<line;}}auto *payload=new QMimeData;payload->setText(serialize(out));payload->setData("application/x-mmarchivex-tsv",serialize(out).toUtf8());QApplication::clipboard()->setMimeData(payload);if(!cut)return;auto data=model->rows;int cols=model->cols;if(axis==1){for(int n=0;n<s.nr;++n)data.removeAt(s.r);if(data.isEmpty())data<<QStringList{QString()};}else if(axis==2){for(auto &r:data){for(int c=0;c<s.nc&&s.c<r.size();++c)r.removeAt(s.c);if(r.isEmpty())r<<QString();}cols=qMax(1,cols-s.nc);}else{for(int r=s.r;r<s.r+s.nr;++r)for(int c=s.c;c<s.c+s.nc&&c<data[r].size();++c)data[r][c].clear();}reset(data,cols,s.r,s.c);};
    auto paste=[&](int axis){const auto s=range(table);const auto clip=QApplication::clipboard()->text();const auto *mime=QApplication::clipboard()->mimeData();if(!mime||!mime->hasText())return;const bool internal=mime->hasFormat("application/x-mmarchivex-tsv");const auto incoming=parse(internal?QString::fromUtf8(mime->data("application/x-mmarchivex-tsv")):clip,internal?QString("\r\n"):recordSeparator(clip));for(const auto &line:incoming)for(const auto &cell:line)if(!validCell(cell)){QMessageBox::warning(&dialog,"Invalid clipboard","Clipboard contains invalid cell data.");return;}const int w=width(incoming);auto data=model->rows;int cols=model->cols;if(axis==1){cols=qMax(cols,w);if(!validSize(data.size()+incoming.size(),cols)){QMessageBox::warning(&dialog,"Table limit","Too many rows or columns.");return;}for(int i=0;i<incoming.size();++i)data.insert(s.r+i,incoming[i]);}else if(axis==2){cols+=w;const int nr=qMax(int(data.size()),int(incoming.size()));if(!validSize(nr,cols)){QMessageBox::warning(&dialog,"Table limit","Too many rows or columns.");return;}while(data.size()<nr)data<<QStringList{QString()};for(int r=0;r<data.size();++r){auto &line=data[r];while(line.size()<s.c)line<<QString();for(int c=0;c<w;++c)line.insert(s.c+c,r<incoming.size()?incoming[r].value(c):QString());}}else{cols=qMax(cols,s.c+w);const int nr=qMax(int(data.size()),s.r+int(incoming.size()));if(!validSize(nr,cols)){QMessageBox::warning(&dialog,"Table limit","Too many rows or columns.");return;}while(data.size()<nr)data<<QStringList{QString()};for(int r=0;r<incoming.size();++r){auto &line=data[s.r+r];while(line.size()<s.c+incoming[r].size())line<<QString();for(int c=0;c<incoming[r].size();++c)line[s.c+c]=incoming[r][c];}}reset(data,cols,s.r,s.c);};
    auto structural=[&](bool column,bool remove){const auto s=range(table);auto data=model->rows;int cols=model->cols;if(column){if(remove){for(auto &line:data){for(int n=0;n<s.nc&&s.c<line.size();++n)line.removeAt(s.c);if(line.isEmpty())line<<QString();}cols=qMax(1,cols-s.nc);}else{if(!validSize(data.size(),cols+s.nc)){QMessageBox::warning(&dialog,"Table limit","Too many columns.");return;}cols+=s.nc;for(auto &line:data){while(line.size()<s.c)line<<QString();for(int n=0;n<s.nc;++n)line.insert(s.c,QString());}}}else if(remove){for(int n=0;n<s.nr;++n)data.removeAt(s.r);if(data.isEmpty())data<<QStringList{QString()};}else{if(!validSize(data.size()+s.nr,cols)){QMessageBox::warning(&dialog,"Table limit","Too many rows.");return;}for(int n=0;n<s.nr;++n){QStringList line;for(int c=0;c<cols;++c)line<<QString();data.insert(s.r,line);}}reset(data,cols,s.r,s.c);};
    act(edit,"Cut cells",{},[&]{copy(0,true);});act(edit,"Copy cells",{},[&]{copy(0,false);});act(edit,"Paste cells",{},[&]{paste(0);});
    // Scope standard clipboard shortcuts to the table, leaving normal text editing intact.
    for(const auto &pair:QList<QPair<QKeySequence,int>>{{QKeySequence(QKeySequence::Cut),0},{QKeySequence(QKeySequence::Copy),1},{QKeySequence(QKeySequence::Paste),2}}){auto *shortcut=new QShortcut(pair.first,table);shortcut->setContext(Qt::WidgetShortcut);QObject::connect(shortcut,&QShortcut::activated,&dialog,[&,n=pair.second]{if(safe()){if(n==2)paste(0);else copy(0,n==0);}});}
    act(rowMenu,"Insert rows before selection",{},[&]{structural(false,false);},true);act(rowMenu,"Remove rows",{},[&]{structural(false,true);},true);act(rowMenu,"Cut rows",{},[&]{copy(1,true);});act(rowMenu,"Copy rows",{},[&]{copy(1,false);});act(rowMenu,"Paste rows before selection",{},[&]{paste(1);});
    act(colMenu,"Insert columns before selection",{},[&]{structural(true,false);},true);act(colMenu,"Remove columns",{},[&]{structural(true,true);},true);act(colMenu,"Cut columns",{},[&]{copy(2,true);});act(colMenu,"Copy columns",{},[&]{copy(2,false);});act(colMenu,"Paste columns before selection",{},[&]{paste(2);});
    act(rowMenu,"Append row",{},[&]{auto data=model->rows;QStringList line;for(int c=0;c<model->cols;++c)line<<QString();data<<line;reset(data,model->cols,int(data.size())-1,0);});
    act(colMenu,"Append column",{},[&]{if(!validSize(model->rowCount(),model->cols+1)){QMessageBox::warning(&dialog,"Table limit","Too many columns.");return;}auto data=model->rows;for(auto &line:data){while(line.size()<model->cols)line<<QString();line<<QString();}reset(data,model->cols+1,0,model->cols);});
    auto seek=[&](int direction){if(!safe()||find->text().isEmpty())return;const auto i=table->currentIndex();const int count=model->rowCount()*model->cols;const int start=qMax(0,i.row())*model->cols+qMax(0,i.column());for(int k=1;k<=count;++k){const int p=(start+direction*k+count)%count;const auto cell=model->index(p/model->cols,p%model->cols);if(cell.data().toString().contains(find->text(),match->isChecked()?Qt::CaseSensitive:Qt::CaseInsensitive)){table->setCurrentIndex(cell);table->scrollTo(cell);return;}}status->setText("No matching cells.");};
    QObject::connect(next,&QPushButton::clicked,&dialog,[&]{seek(1);});QObject::connect(back,&QPushButton::clicked,&dialog,[&]{seek(-1);});QObject::connect(find,&QLineEdit::returnPressed,&dialog,[&]{seek(1);});auto *findKey=new QShortcut(QKeySequence::Find,&dialog);QObject::connect(findKey,&QShortcut::activated,find,[&]{find->setFocus();find->selectAll();});auto *f3=new QShortcut(QKeySequence(Qt::Key_F3),&dialog);QObject::connect(f3,&QShortcut::activated,&dialog,[&]{seek(1);});auto *sf3=new QShortcut(QKeySequence(Qt::SHIFT|Qt::Key_F3),&dialog);QObject::connect(sf3,&QShortcut::activated,&dialog,[&]{seek(-1);});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{if(!safe())return;
        if(endings->currentIndex()!=0){for(const auto &r:model->rows)for(const auto &c:r)if(c.contains('\n')){QMessageBox::warning(&dialog,"Multiline cells","Use CRLF records (MM / multiline) to save cells with embedded line breaks unambiguously.");return;}}
        if(!validate||validate(output()))dialog.accept();});table->setCurrentIndex(model->index(0,0));update();
    if(dialog.exec()!=QDialog::Accepted)return false;text=output();return true;
}
