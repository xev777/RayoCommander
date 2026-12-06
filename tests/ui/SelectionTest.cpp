// SPDX-License-Identifier: GPL-3.0-or-later
// Windows-style selection on the panel view: plain click starts over, Ctrl+click toggles one row,
// Shift+click and Shift+arrows mark a run. Driven with QTest's synthetic events, offscreen.
#include "ui/PanelTableModel.h"
#include "ui/PanelBriefView.h"
#include "ui/PanelTableView.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QTemporaryDir>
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

QPoint rowCenter(QTableView& view, int row) {
    return view.visualRect(view.model()->index(row, 0)).center();
}

QVector<int> markedRows(PanelTableModel& model) {
    QVector<int> rows;
    for (int r = 0; r < model.rowCount(); ++r) {
        if (model.isMarked(r))
            rows.push_back(r);
    }
    return rows;
}

} // namespace

TEST_CASE("Ctrl+click toggles, Shift+click marks a run, plain click starts over", "[Selection]") {
    Fixture fixture;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (int i = 1; i <= 8; ++i) {
        QFile f(dir.filePath(QStringLiteral("file%1.txt").arg(i)));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }

    PanelTableModel model;
    REQUIRE(model.reload(dir.path(), true)); // row 0 is ".." (never markable), files are rows 1..8
    PanelTableView view;
    view.setModel(&model);
    view.resize(500, 400);
    view.show();
    QApplication::processEvents();

    QWidget* vp = view.viewport();

    // Plain click on row 2: cursor moves, nothing marked.
    QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, rowCenter(view, 2));
    CHECK(markedRows(model).isEmpty());
    CHECK(view.currentIndex().row() == 2);

    // Ctrl+click adds rows one by one (and clicking a marked row again removes it).
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, rowCenter(view, 4));
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, rowCenter(view, 6));
    CHECK(markedRows(model) == QVector<int>({ 4, 6 }));
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, rowCenter(view, 4));
    CHECK(markedRows(model) == QVector<int>({ 6 }));

    // Shift+click marks the run from the anchor to the target, replacing the rest. As in Explorer the
    // anchor is the last row Ctrl+clicked -- here row 4, the one just toggled off.
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ShiftModifier, rowCenter(view, 8));
    CHECK(markedRows(model) == QVector<int>({ 4, 5, 6, 7, 8 }));
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ShiftModifier, rowCenter(view, 3)); // the anchor stays put
    CHECK(markedRows(model) == QVector<int>({ 3, 4 }));

    // Ctrl+Shift+click extends without discarding what is already marked.
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, rowCenter(view, 8)); // anchor -> 8
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier | Qt::ShiftModifier, rowCenter(view, 7));
    CHECK(markedRows(model).contains(3));
    CHECK(markedRows(model).contains(7));
    CHECK(markedRows(model).contains(8));

    // A plain click anywhere starts over.
    QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, rowCenter(view, 1));
    CHECK(markedRows(model).isEmpty());

    // ".." can never be marked, not even by a range that spans it.
    QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, rowCenter(view, 3));
    QTest::mouseClick(vp, Qt::LeftButton, Qt::ShiftModifier, rowCenter(view, 0));
    CHECK_FALSE(model.isMarked(0));
    CHECK(markedRows(model) == QVector<int>({ 1, 2, 3 }));
}

TEST_CASE("Shift+arrows extend the marked run from the anchor", "[Selection]") {
    Fixture fixture;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (int i = 1; i <= 6; ++i) {
        QFile f(dir.filePath(QStringLiteral("f%1.txt").arg(i)));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
    PanelTableModel model;
    REQUIRE(model.reload(dir.path(), true));
    PanelTableView view;
    view.setModel(&model);
    view.resize(500, 400);
    view.show();
    QApplication::processEvents();

    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, rowCenter(view, 2));
    QTest::keyClick(&view, Qt::Key_Down, Qt::ShiftModifier);
    QTest::keyClick(&view, Qt::Key_Down, Qt::ShiftModifier);
    CHECK(markedRows(model) == QVector<int>({ 2, 3, 4 }));
    QTest::keyClick(&view, Qt::Key_Up, Qt::ShiftModifier); // shrinking works too
    CHECK(markedRows(model) == QVector<int>({ 2, 3 }));
}

TEST_CASE("Typing letters jumps to the entry starting with them, folders included", "[Selection]") {
    Fixture fixture;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (const char* name : { "alpha.txt", "apple.txt", "banana.txt", "cherry.txt" }) {
        QFile f(dir.filePath(QString::fromLatin1(name)));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
    REQUIRE(QDir(dir.path()).mkdir("Documents"));

    PanelTableModel model;
    REQUIRE(model.reload(dir.path(), true));
    PanelTableView view;
    view.setModel(&model);
    view.resize(500, 400);
    view.show();
    QApplication::processEvents();

    const auto currentName = [&]() { return model.entryAt(view.currentIndex().row()).name; };

    QTest::keyClicks(&view, "b");
    CHECK(currentName() == "banana.txt");
    QTest::keyClicks(&view, "a"); // "ba" refines within the same second
    CHECK(currentName() == "banana.txt");

    QTest::qWait(1100); // the typed text resets after a pause
    QTest::keyClicks(&view, "ch");
    CHECK(currentName() == "cherry.txt");

    QTest::qWait(1100);
    QTest::keyClicks(&view, "doc"); // a folder, found by its real name (not "[Documents]")
    CHECK(currentName() == "Documents");

    QTest::qWait(1100);
    QTest::keyClicks(&view, "a");
    const QString first = currentName();
    CHECK(first.startsWith('a'));
    QTest::keyClicks(&view, "a"); // the same letter again cycles to the next "a..."
    CHECK(currentName().startsWith('a'));
    CHECK(currentName() != first);
    CHECK(markedRows(model).isEmpty()); // typing never marks or triggers anything else
}

TEST_CASE("Drag and drop: rows are carried as file URLs and drops are reported, not performed", "[DragDrop]") {
    Fixture fixture;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    REQUIRE(QDir(dir.path()).mkdir("folder"));
    for (const char* name : { "a.txt", "b.txt" }) {
        QFile f(dir.filePath(QString::fromLatin1(name)));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
    PanelTableModel model;
    REQUIRE(model.reload(dir.path(), true)); // rows: 0 "..", 1 "folder", 2 "a.txt", 3 "b.txt"
    PanelTableView view;
    view.setModel(&model);
    view.resize(500, 400);
    view.show();
    QApplication::processEvents();

    // ".." can never be dragged away; real rows can.
    CHECK_FALSE(model.flags(model.index(0, 0)) & Qt::ItemIsDragEnabled);
    CHECK(model.flags(model.index(2, 0)) & Qt::ItemIsDragEnabled);
    // Folders (and "..") accept drops; plain files do not; neither does the free area... except the free area
    // itself, which means "into the folder shown".
    CHECK(model.flags(model.index(1, 0)) & Qt::ItemIsDropEnabled);
    CHECK_FALSE(model.flags(model.index(2, 0)) & Qt::ItemIsDropEnabled);
    CHECK(model.flags(QModelIndex()) & Qt::ItemIsDropEnabled);

    std::unique_ptr<QMimeData> carried(model.mimeDataForRows({ 0, 2, 3 }));
    REQUIRE(carried);
    REQUIRE(carried->urls().size() == 2); // ".." skipped
    CHECK(carried->urls().at(0).toLocalFile() == QDir(dir.path()).filePath("a.txt"));

    QStringList droppedPaths;
    QString droppedInto;
    bool droppedMove = false;
    QObject::connect(&model, &PanelTableModel::filesDropped, [&](const QStringList& p, const QString& d, bool m) {
        droppedPaths = p;
        droppedInto = d;
        droppedMove = m;
    });

    // Dropping onto the folder row targets that folder; onto a plain file it is refused.
    QMimeData external;
    external.setUrls({ QUrl::fromLocalFile(QStringLiteral("C:/somewhere/else.txt")) });
    CHECK_FALSE(model.canDropMimeData(&external, Qt::CopyAction, -1, -1, model.index(2, 0)));
    REQUIRE(model.dropMimeData(&external, Qt::MoveAction, -1, -1, model.index(1, 0)));
    CHECK(droppedInto == QDir(dir.path()).filePath("folder"));
    CHECK(droppedMove);
    REQUIRE(model.dropMimeData(&external, Qt::CopyAction, -1, -1, QModelIndex()));
    CHECK(droppedInto == model.currentPath());
    CHECK_FALSE(droppedMove);

    // Web links are not files: nothing to do.
    QMimeData web;
    web.setUrls({ QUrl(QStringLiteral("https://example.com/x.zip")) });
    CHECK_FALSE(model.canDropMimeData(&web, Qt::CopyAction, -1, -1, QModelIndex()));

    // A real drop event on the view (from "another drive"/application) ends in the same signal.
    droppedPaths.clear();
    // (A real drag always announces itself first: enter, then move over the row, then drop.)
    const QPoint over = rowCenter(view, 1);
    QDragEnterEvent enter(over, Qt::CopyAction | Qt::MoveAction, &external, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view.viewport(), &enter);
    QDragMoveEvent hover(over, Qt::CopyAction | Qt::MoveAction, &external, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view.viewport(), &hover);
    QDropEvent drop(QPointF(over), Qt::CopyAction | Qt::MoveAction, &external, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view.viewport(), &drop);
#ifdef Q_OS_WIN // the sample path is a Windows drive path
    CHECK(droppedPaths == QStringList({ QStringLiteral("C:/somewhere/else.txt") }));
#else
    CHECK(droppedPaths.size() == 1);
#endif
    CHECK(droppedInto == QDir(dir.path()).filePath("folder"));
}

TEST_CASE("Brief view: names flow into columns, Left/Right change column, marking works like the table", "[BriefView]") {
    Fixture fixture;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (int i = 1; i <= 60; ++i) {
        QFile f(dir.filePath(QStringLiteral("file%1.txt").arg(i, 2, 10, QLatin1Char('0'))));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
    PanelTableModel model;
    REQUIRE(model.reload(dir.path(), true));
    PanelBriefView view;
    view.setModel(&model);
    view.setCellSize(150, 20);
    view.resize(450, 200); // ~10 rows per column, 3 columns visible, more to the right
    view.show();
    QApplication::processEvents();

    // First rows of the first column and the first row of the second column sit side by side.
    const QRect first = view.visualRect(model.index(1, 0));
    const QRect rowBelow = view.visualRect(model.index(2, 0));
    const QRect nextColumn = view.visualRect(model.index(30, 0)); // far enough to be in another column
    CHECK(rowBelow.top() > first.top());
    CHECK(rowBelow.left() == first.left());
    CHECK(nextColumn.left() > first.left());

    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, first.center());
    REQUIRE(view.currentIndex().row() == 1);
    QTest::keyClick(&view, Qt::Key_Down);
    CHECK(view.currentIndex().row() == 2);
    QTest::keyClick(&view, Qt::Key_Right); // moves into the next column, not "a command"
    CHECK(view.currentIndex().row() > 3);

    // Marking is the shared logic: Ctrl+click toggles, Shift+click marks a run, ".." never.
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, first.center());
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::ControlModifier, rowBelow.center());
    CHECK(markedRows(model) == QVector<int>({ 2 }));
    QTest::keyClick(&view, Qt::Key_Down, Qt::ShiftModifier);
    CHECK(markedRows(model).size() >= 2);

    // Type-ahead works here too.
    QTest::qWait(1100);
    QTest::keyClicks(&view, "file4");
    CHECK(model.entryAt(view.currentIndex().row()).name.startsWith("file4"));
}
