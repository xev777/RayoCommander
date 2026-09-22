// SPDX-License-Identifier: GPL-3.0-or-later
#include "input/KeyDispatcher.h"
#include "input/KeymapTable.h"

namespace rc::input {

std::optional<core::CommandId> KeyDispatcher::resolve(const QKeySequence& pressed) const {
    for (const KeyBinding& binding : defaultBindings()) {
        if (binding.sequence == pressed)
            return binding.command;
    }
    return std::nullopt;
}

} // namespace rc::input
