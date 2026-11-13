// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QIcon>
#include <QStringList>
#include <QVector>

class QListWidget;

namespace rc::ui {

/// "Botones de la barra de herramientas": tick the buttons that should be shown.
class ToolbarButtonsDialog : public QDialog {
    Q_OBJECT
public:
    struct Entry {
        QString key;   ///< stable id stored in the settings
        QString label; ///< what the button does (its tooltip)
        QIcon icon;
        bool visible;
    };

    explicit ToolbarButtonsDialog(const QVector<Entry>& entries, QWidget* parent = nullptr);

    /// Keys of the buttons left unticked.
    QStringList hiddenKeys() const;

private:
    QListWidget* m_list;
};

} // namespace rc::ui
