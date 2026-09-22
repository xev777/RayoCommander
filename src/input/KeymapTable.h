// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "input/KeyBinding.h"

#include <QVector>

namespace rc::input {

/// The default key -> command bindings, as data (not a scattered switch statement),
/// so it's directly testable and matches the spec's keyboard matrix. Only the
/// vertical-slice commands are bound here; F1/F2/F3/F4/F6/F7/F8/F9/Ctrl+O/Ctrl+Q are
/// intentionally left unbound until their commands exist (later phases).
const QVector<KeyBinding>& defaultBindings();

} // namespace rc::input
