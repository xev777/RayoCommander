// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "input/KeyBinding.h"

#include <QMap>
#include <QString>
#include <QVector>

namespace rc::input {

/// The default key -> command bindings, as data (not a scattered switch statement),
/// so it's directly testable and matches the spec's keyboard matrix. Only the
/// vertical-slice commands are bound here; F1/F2/F3/F4/F6/F7/F8/F9/Ctrl+O/Ctrl+Q are
/// intentionally left unbound until their commands exist (later phases).
const QVector<KeyBinding>& defaultBindings();

/// The user's changes to the default keys: default sequence (PortableText, e.g. "Ctrl+Q") -> new sequence
/// ("" = the key is unbound). Keyed by the DEFAULT key, which stays stable when commands are added,
/// unlike a numeric command id. Process-wide, set from the UI thread when settings load or change.
using KeyRemap = QMap<QString, QString>;
void setKeyRemaps(const KeyRemap& remaps);
const KeyRemap& keyRemaps();

/// What the binding answers to right now: its default sequence, the user's replacement, or nothing.
QKeySequence effectiveSequence(const KeyBinding& binding);

} // namespace rc::input
