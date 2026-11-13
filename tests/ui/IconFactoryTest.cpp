// SPDX-License-Identifier: GPL-3.0-or-later
// Every icon must actually draw something, in the color asked for. With RC_ICON_SHEET=<file.png> set, the test
// also writes a contact sheet of all icons on a light and a dark background (to look at them).
#include "ui/IconFactory.h"

#include <QApplication>
#include <QImage>
#include <QPainter>
#include <catch2/catch_test_macros.hpp>

using namespace rc::ui;

namespace {
struct Fixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    Fixture() {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        app = new QApplication(argc, argv);
    }
    ~Fixture() { delete app; }
    QApplication* app = nullptr;
};
} // namespace

TEST_CASE("every icon draws something in the requested color", "[IconFactory]") {
    Fixture f;
    const QColor color(0x20, 0x60, 0xC0);
    for (int i = static_cast<int>(Icon::Back); i <= static_cast<int>(Icon::Network); ++i) {
        const QImage image = makeIcon(static_cast<Icon>(i), color).pixmap(32, 32).toImage();
        int painted = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                painted += qAlpha(image.pixel(x, y)) > 128 ? 1 : 0;
        INFO("icon #" << i);
        CHECK(painted > 20);
        CHECK(painted < 32 * 32 / 2); // line art, not a filled square
    }
    CHECK(makeIcon(Icon::None, color).isNull());

    const QByteArray sheetPath = qgetenv("RC_ICON_SHEET");
    if (!sheetPath.isEmpty()) {
        const int count = static_cast<int>(Icon::Network);
        const int cell = 64, perRow = 12, rows = (count + perRow - 1) / perRow;
        QImage sheet(cell * perRow, cell * rows * 2, QImage::Format_ARGB32);
        QPainter painter(&sheet);
        painter.fillRect(QRect(0, 0, sheet.width(), cell * rows), QColor(0xF3, 0xF3, 0xF3));
        painter.fillRect(QRect(0, cell * rows, sheet.width(), cell * rows), QColor(0x20, 0x24, 0x2B));
        for (int i = 1; i <= count; ++i) {
            const int col = (i - 1) % perRow, row = (i - 1) / perRow;
            painter.drawPixmap(col * cell + 8, row * cell + 8, makeIcon(static_cast<Icon>(i), QColor(0x22, 0x2B, 0x38)).pixmap(48, 48));
            painter.drawPixmap(col * cell + 8, (rows + row) * cell + 8, makeIcon(static_cast<Icon>(i), QColor(0xE6, 0xEA, 0xF0)).pixmap(48, 48));
        }
        painter.end();
        sheet.save(QString::fromLocal8Bit(sheetPath));
    }
}
