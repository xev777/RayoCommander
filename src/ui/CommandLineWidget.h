// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QWidget>

class QLabel;
class QLineEdit;

namespace rc::ui {

/// The classic bottom command-line strip: "<path>> " prompt + an entry field. Visual
/// only for the vertical slice -- actually executing typed OS commands is deferred to a
/// later phase (it needs its own careful design: working directory, quoting, output
/// capture), not part of the F1-F10/copy-engine scope approved for this milestone.
class CommandLineWidget : public QWidget {
    Q_OBJECT
public:
    explicit CommandLineWidget(QWidget* parent = nullptr);

    void setPrompt(const QString& path);
    void setTheme(const Theme& theme);

private:
    QLabel* m_promptLabel;
    QLineEdit* m_entry;
};

} // namespace rc::ui
