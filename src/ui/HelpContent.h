// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace rc::ui {

/// One help topic. The same list feeds the F1 window, the "?" button of each dialog and the exported
/// guide (docs/guia.html), so they can never disagree.
struct HelpTopic {
    QString id;      ///< stable key used by the "?" buttons, e.g. "sync"
    QString title;   ///< entry in the topic list
    QString summary; ///< one line: what it is for
    QString html;    ///< full text: what it does, how, an example, limits
};

/// All topics, in reading order (built once).
const QList<HelpTopic>& helpTopics();

/// Topic by id; a null topic (empty id) when unknown.
HelpTopic helpTopic(const QString& id);

/// The whole guide as one HTML page (table of contents + every topic).
QString helpGuideHtml();

} // namespace rc::ui
