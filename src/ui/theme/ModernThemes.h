// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

namespace rc::ui {

/// Contemporary dark/light visual systems, same interaction model as Classic -- just
/// different data fed into the same Theme struct (spec section 7: "Theme definitions
/// shall be separate from core application logic").
Theme modernDarkTheme();
Theme modernGrayTheme();
Theme modernLightTheme();

} // namespace rc::ui
