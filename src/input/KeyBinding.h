// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"

#include <QKeySequence>

namespace rc::input {

struct KeyBinding {
    QKeySequence sequence;
    core::CommandId command;
};

} // namespace rc::input
