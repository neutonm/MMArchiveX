#pragma once
#include <QString>
#include <functional>
class QWidget;
// Edits a TSV document with original record endings. Leaves text unchanged on Cancel.
bool editSpreadsheet(QWidget *parent, const QString &name, QString &text, const std::function<bool(const QString&)> &validate = {});
