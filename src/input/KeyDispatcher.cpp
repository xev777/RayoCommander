// SPDX-License-Identifier: GPL-3.0-or-later
#include "input/KeyDispatcher.h"
#include "input/KeymapTable.h"

namespace rc::input {

std::optional<core::CommandId> KeyDispatcher::resolve(const QKeySequence& pressed) const {
    for (const KeyBinding& binding : defaultBindings()) {
        const QKeySequence effective = effectiveSequence(binding);
        if (!effective.isEmpty() && effective == pressed)
            return binding.command;
    }
    return std::nullopt;
}

} // namespace rc::input
