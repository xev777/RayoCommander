// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace rc::core {

enum class PanelSide { Left, Right };

inline PanelSide otherPanel(PanelSide side) {
    return side == PanelSide::Left ? PanelSide::Right : PanelSide::Left;
}

} // namespace rc::core
