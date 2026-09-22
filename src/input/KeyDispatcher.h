// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"

#include <QKeySequence>
#include <optional>

namespace rc::input {

/// Resolves a pressed key sequence to a command, using defaultBindings(). Pure lookup,
/// no Qt::Widgets/QApplication dependency -- directly testable with Catch2. Which panel
/// a command then applies to is a MainWindow concern (the "currently active panel"),
/// not this class's: none of the vertical-slice bindings resolve differently by focus.
class KeyDispatcher {
public:
    std::optional<core::CommandId> resolve(const QKeySequence& pressed) const;
};

} // namespace rc::input
