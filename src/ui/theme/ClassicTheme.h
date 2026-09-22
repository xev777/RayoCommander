// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

namespace rc::ui {

/// Original recreation of the classic blue/cyan two-panel retro look (EGA/CGA-era RGB
/// values, not copied assets) -- panel blue, cyan menu bar, yellow selection, bright
/// white active-panel border. Never bundles proprietary Norton artwork/fonts/binaries.
Theme classicTheme();

} // namespace rc::ui
