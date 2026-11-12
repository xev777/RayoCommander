// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/DuplicatesDialog.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QElapsedTimer>
#include <QTest>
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

void write(const QString& path, const QByteArray& data) {
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QPushButton* button(QDialog& d, const QString& text) {
    for (auto* b : d.findChildren<QPushButton*>())
        if (b->text().startsWith(text))
            return b;
    return nullptr;
}
} // namespace

TEST_CASE("the duplicates dialog finds a group and refuses to mark every copy for deletion", "[DuplicatesDialog]") {
    Fixture f;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.path() + "/a.txt", "same content here");
    write(dir.path() + "/b.txt", "same content here");
    write(dir.path() + "/c.txt", "different");

    DuplicatesDialog dialog(dir.path());
    auto* search = button(dialog, "Buscar");
    REQUIRE(search);
    search->click();

    auto* tree = dialog.findChild<QTreeWidget*>();
    REQUIRE(tree);
    QElapsedTimer timer;
    timer.start();
    while (tree->topLevelItemCount() == 0 && timer.elapsed() < 5000)
        QTest::qWait(20);
    REQUIRE(tree->topLevelItemCount() == 1);
    CHECK(tree->topLevelItem(0)->childCount() == 2);

    // "Marcar todas menos la más antigua": exactly one copy stays unmarked
    auto* mark = button(dialog, "Marcar todas");
    REQUIRE(mark);
    mark->click();
    int checked = 0;
    for (int i = 0; i < 2; ++i)
        checked += tree->topLevelItem(0)->child(i)->checkState(0) == Qt::Checked;
    CHECK(checked == 1);
}
