#pragma once
#include <QString>
#include <functional>
class QWidget;
// Edits a TSV document with original record endings. Leaves text unchanged on Cancel.
bool editSpreadsheet(QWidget *parent, const QString &name, QString &text, const std::function<bool(const QString&)> &validate = {});

// Returns a preview for supported tab-delimited text, or nullptr for plain text.
// An empty save callback displays a read-only table.
QWidget *createSpreadsheetPreview(QWidget *parent, const QString &name, const QString &text,
                                  const std::function<bool(const QString &)> &save);
