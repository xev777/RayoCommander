// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MainWindow.h"
#include "operations/CopyJob.h"
#include "ui/CommandLineWidget.h"
#include "ui/FunctionKeyBar.h"
#include "ui/NcdDialog.h"
#include "ui/OptionsDialog.h"
#include "ui/PanelItemDelegate.h"
#include "ui/PanelTableModel.h"
#include "ui/PanelTableView.h"
#include "ui/ProgressDialog.h"
#include "ui/UserMenuDialog.h"
#include "ui/theme/ClassicTheme.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSet>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace rc::ui {

using core::CommandId;
using core::PanelSide;

namespace {

MainWindow::Panel buildPanel(QWidget* parentForFrame) {
    MainWindow::Panel p{};
    p.frame = new QFrame(parentForFrame);
    p.frame->setFrameShape(QFrame::Box);
    p.frame->setLineWidth(2);

    p.pathLabel = new QLabel(p.frame);
    p.model = new PanelTableModel(p.frame);
    p.view = new PanelTableView(p.frame);
    p.view->setModel(p.model);
    p.delegate = new PanelItemDelegate(p.frame);
    p.view->setItemDelegate(p.delegate);
    p.view->horizontalHeader()->setSectionResizeMode(PanelTableModel::NameColumn, QHeaderView::Stretch);

    auto* layout = new QVBoxLayout(p.frame);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->addWidget(p.pathLabel);
    layout->addWidget(p.view, 1);

    return p;
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    buildUi();

    connect(&m_themeManager, &ThemeManager::themeChanged, this, [this](const Theme&) { applyTheme(); });
    connect(&m_translationManager, &i18n::TranslationManager::languageChanged, this,
            [this](const QLocale&) { retranslateUi(); });

    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    navigateTo(PanelSide::Left, home);
    navigateTo(PanelSide::Right, home);

    applyTheme();
    m_left.view->setFocus();
}

void MainWindow::buildUi() {
    setWindowTitle(tr("RayoCommander"));
    resize(1000, 620);
    buildAppMenu();

    m_left = buildPanel(this);
    m_right = buildPanel(this);

    for (Panel* p : { &m_left, &m_right }) {
        const PanelSide side = (p == &m_left) ? PanelSide::Left : PanelSide::Right;
        connect(p->view, &PanelTableView::commandRequested, this,
                [this, side](CommandId cmd) { execute(cmd, side); });
        connect(p->view, &PanelTableView::focusReceived, this, [this, side]() {
            m_activeSide = side;
            applyTheme(); // re-paint borders to reflect the newly active panel
            m_commandLine->setPrompt(panel(side).model->currentPath());
        });
        connect(p->view, &QTableView::doubleClicked, this,
                [this, side](const QModelIndex&) { execute(CommandId::EnterDirectory, side); });
    }

    auto* panelsLayout = new QHBoxLayout;
    panelsLayout->addWidget(m_left.frame);
    panelsLayout->addWidget(m_right.frame);

    m_commandLine = new CommandLineWidget(this);
    m_functionKeyBar = new FunctionKeyBar(this);
    connect(m_functionKeyBar, &FunctionKeyBar::commandRequested, this,
            [this](CommandId cmd) { execute(cmd, m_activeSide); });

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(4, 4, 4, 4);
    rootLayout->addLayout(panelsLayout, 1);
    rootLayout->addWidget(m_commandLine);
    rootLayout->addWidget(m_functionKeyBar);
    setCentralWidget(central);
}

void MainWindow::buildAppMenu() {
    // F9 in Norton Commander toggles a pull-down menu bar that's otherwise hidden; we
    // reproduce that show/hide behavior (see the ToggleAppMenu case in execute()) rather
    // than leaving a menu bar permanently on screen, which the Classic theme's retro
    // look doesn't really have room for.
    auto* menu = menuBar();
    menu->setVisible(false);

    auto* filesMenu = menu->addMenu(tr("Archivos"));
    filesMenu->addAction(tr("Copiar\tF5"), this, [this]() { execute(CommandId::CopySelected, m_activeSide); });
    filesMenu->addAction(tr("Comparar archivos..."), this,
                          [this]() { execute(CommandId::CompareFiles, m_activeSide); });
    filesMenu->addAction(tr("Sumas de verificación (MD5/SHA-256)..."), this,
                          [this]() { execute(CommandId::ComputeChecksum, m_activeSide); });
    filesMenu->addSeparator();
    filesMenu->addAction(tr("Salir\tF10"), this, [this]() { execute(CommandId::Quit, m_activeSide); });

    auto* commandsMenu = menu->addMenu(tr("Comandos"));
    commandsMenu->addAction(tr("Saltar a directorio (NCD)..."), this,
                             [this]() { execute(CommandId::JumpToDirectory, m_activeSide); });
    commandsMenu->addAction(tr("Comparar directorios"), this,
                             [this]() { execute(CommandId::CompareDirectories, m_activeSide); });
    commandsMenu->addAction(tr("Menú de usuario...\tF2"), this,
                             [this]() { execute(CommandId::UserMenu, m_activeSide); });

    auto* optionsMenu = menu->addMenu(tr("Opciones"));
    optionsMenu->addAction(tr("Configuración..."), this, [this]() { execute(CommandId::OpenOptions, m_activeSide); });
}

void MainWindow::applyTheme() {
    const Theme& theme = m_themeManager.current();

    for (Panel* p : { &m_left, &m_right }) {
        const bool active = (p == &m_left ? PanelSide::Left : PanelSide::Right) == m_activeSide;
        const QColor border = active ? theme.activePanelBorder : theme.inactivePanelBorder;
        p->frame->setStyleSheet(QStringLiteral("QFrame { background-color: %1; border: 2px solid %2; }")
                                     .arg(theme.panelBackground.name(), border.name()));
        p->pathLabel->setStyleSheet(
            QStringLiteral("color: %1; background-color: %2;").arg(theme.menuForeground.name(), theme.menuBackground.name()));
        p->pathLabel->setFont(theme.monospaceFont);
        p->view->setStyleSheet(QStringLiteral("background-color: %1;").arg(theme.panelBackground.name()));
        p->delegate->setTheme(theme);
        p->view->viewport()->update();
    }

    m_functionKeyBar->setTheme(theme);
    m_commandLine->setTheme(theme);

    menuBar()->setStyleSheet(QStringLiteral("QMenuBar { background-color: %1; color: %2; }"
                                             "QMenuBar::item:selected { background-color: %3; }")
                                  .arg(theme.menuBackground.name(), theme.menuForeground.name(),
                                       theme.selectionBackground.name()));
}

void MainWindow::retranslateUi() {
    setWindowTitle(tr("RayoCommander"));
    // Panel headers/menus re-query tr() the next time they paint; PanelTableModel's
    // headerData() already calls tr() live, so a viewport update is enough here.
    m_left.view->viewport()->update();
    m_right.view->viewport()->update();
}

void MainWindow::navigateTo(PanelSide side, const QString& path) {
    Panel& p = panel(side);
    if (p.model->reload(path)) {
        p.pathLabel->setText(p.model->currentPath());
        if (side == m_activeSide)
            m_commandLine->setPrompt(p.model->currentPath());
        m_settings.addToDirectoryHistory(side, p.model->currentPath());
    }
}

void MainWindow::execute(CommandId command, PanelSide requestingSide) {
    switch (command) {
    case CommandId::SwitchPanel: {
        m_activeSide = core::otherPanel(m_activeSide);
        panel(m_activeSide).view->setFocus();
        break;
    }
    case CommandId::ToggleSelection: {
        Panel& p = panel(requestingSide);
        const int row = p.view->currentIndex().row();
        if (row >= 0)
            p.model->toggleMarked(row);
        break;
    }
    case CommandId::EnterDirectory: {
        Panel& p = panel(requestingSide);
        const int row = p.view->currentIndex().row();
        if (row >= 0 && p.model->entryAt(row).isDir)
            navigateTo(requestingSide, QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name));
        break;
    }
    case CommandId::ParentDirectory: {
        QDir dir(panel(requestingSide).model->currentPath());
        if (dir.cdUp())
            navigateTo(requestingSide, dir.absolutePath());
        break;
    }
    case CommandId::RefreshPanel:
        navigateTo(requestingSide, panel(requestingSide).model->currentPath());
        break;
    case CommandId::SelectLeftPanelLocation:
    case CommandId::SelectRightPanelLocation: {
        const PanelSide target =
            command == CommandId::SelectLeftPanelLocation ? PanelSide::Left : PanelSide::Right;
        const QString chosen = QFileDialog::getExistingDirectory(this, tr("Seleccionar carpeta"),
                                                                   panel(target).model->currentPath());
        if (!chosen.isEmpty())
            navigateTo(target, chosen);
        break;
    }
    case CommandId::CopySelected:
        startCopy();
        break;
    case CommandId::Cancel:
        if (m_activeJob)
            m_activeJob->cancel();
        break;
    case CommandId::Quit:
        close();
        break;
    case CommandId::UserMenu:
        openUserMenu();
        break;
    case CommandId::JumpToDirectory:
        openJumpToDirectory();
        break;
    case CommandId::CompareDirectories:
        compareDirectories();
        break;
    case CommandId::CompareFiles:
        compareFiles();
        break;
    case CommandId::ComputeChecksum:
        computeChecksum();
        break;
    case CommandId::OpenOptions:
        openOptions();
        break;
    case CommandId::ToggleAppMenu:
        menuBar()->setVisible(!menuBar()->isVisible());
        if (menuBar()->isVisible())
            menuBar()->setFocus();
        break;
    default:
        break; // MoveSelection* are handled natively by PanelTableView/QTableView.
    }
}

void MainWindow::startCopy() {
    Panel& source = panel(m_activeSide);
    Panel& destination = panel(core::otherPanel(m_activeSide));

    QVector<QString> selectedPaths;
    const int rowCount = source.model->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        if (source.model->isMarked(row))
            selectedPaths.push_back(QDir(source.model->currentPath()).filePath(source.model->entryAt(row).name));
    }
    if (selectedPaths.isEmpty()) {
        const int row = source.view->currentIndex().row();
        if (row < 0)
            return;
        selectedPaths.push_back(QDir(source.model->currentPath()).filePath(source.model->entryAt(row).name));
    }

    operations::CopyOptions options;
    if (const int configured = m_settings.copyThreadCount(); configured > 0)
        options.maxDegreeOfParallelism = configured;
    // 0 ("Automático") keeps CopyOptions' own default heuristic.

    auto* job = new operations::CopyJob(selectedPaths, destination.model->currentPath(), options);
    m_activeJob = job;

    auto* dialog = new ProgressDialog(this);
    connect(job, &operations::CopyJob::progressChanged, dialog, &ProgressDialog::onProgress);
    connect(job, &operations::CopyJob::fileFailed, dialog, &ProgressDialog::onFileFailed);
    connect(job, &operations::CopyJob::finished, dialog, &ProgressDialog::onFinished);
    connect(job, &operations::CopyJob::finished, this, [this, job]() {
        const PanelSide destinationSide = core::otherPanel(m_activeSide);
        navigateTo(destinationSide, panel(destinationSide).model->currentPath());
        job->deleteLater();
    });
    connect(dialog, &ProgressDialog::cancelRequested, job, &operations::CopyJob::cancel);
    connect(dialog, &QDialog::finished, dialog, &QDialog::deleteLater);

    dialog->show();
    job->start();
}

void MainWindow::openUserMenu() {
    UserMenuDialog dialog(m_settings, panel(m_activeSide).model->currentPath(), this);
    dialog.exec();
}

void MainWindow::openJumpToDirectory() {
    NcdDialog dialog(m_settings.directoryHistory(m_activeSide), this);
    if (dialog.exec() == QDialog::Accepted)
        navigateTo(m_activeSide, dialog.chosenPath());
}

void MainWindow::compareDirectories() {
    struct Info {
        qint64 size;
        QDateTime modified;
    };

    auto buildInfo = [](Panel& p) {
        QHash<QString, Info> map;
        for (int i = 0; i < p.model->rowCount(); ++i) {
            const auto& entry = p.model->entryAt(i);
            if (!entry.isDir)
                map.insert(entry.name, { entry.sizeBytes, entry.modified });
        }
        return map;
    };

    const QHash<QString, Info> leftInfo = buildInfo(m_left);
    const QHash<QString, Info> rightInfo = buildInfo(m_right);

    m_left.model->clearMarks();
    m_right.model->clearMarks();

    int diffCount = 0;
    for (int i = 0; i < m_left.model->rowCount(); ++i) {
        const auto& entry = m_left.model->entryAt(i);
        if (entry.isDir)
            continue;
        const auto it = rightInfo.constFind(entry.name);
        if (it == rightInfo.constEnd() || it->size != entry.sizeBytes || it->modified != entry.modified) {
            m_left.model->setMarked(i, true);
            ++diffCount;
        }
    }
    for (int i = 0; i < m_right.model->rowCount(); ++i) {
        const auto& entry = m_right.model->entryAt(i);
        if (entry.isDir)
            continue;
        const auto it = leftInfo.constFind(entry.name);
        if (it == leftInfo.constEnd() || it->size != entry.sizeBytes || it->modified != entry.modified)
            m_right.model->setMarked(i, true);
    }

    QMessageBox::information(this, tr("Comparar directorios"),
                              tr("%1 archivo(s) distinto(s) o faltante(s), marcados en ambos paneles.")
                                  .arg(diffCount));
}

void MainWindow::compareFiles() {
    const int leftRow = m_left.view->currentIndex().row();
    const int rightRow = m_right.view->currentIndex().row();
    if (leftRow < 0 || rightRow < 0 || m_left.model->entryAt(leftRow).isDir
        || m_right.model->entryAt(rightRow).isDir) {
        QMessageBox::warning(this, tr("Comparar archivos"), tr("Selecciona un archivo en cada panel."));
        return;
    }

    QFile a(QDir(m_left.model->currentPath()).filePath(m_left.model->entryAt(leftRow).name));
    QFile b(QDir(m_right.model->currentPath()).filePath(m_right.model->entryAt(rightRow).name));
    if (!a.open(QIODevice::ReadOnly) || !b.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Comparar archivos"), tr("No se pudieron abrir los archivos."));
        return;
    }
    if (a.size() != b.size()) {
        QMessageBox::information(
            this, tr("Comparar archivos"),
            tr("Los archivos difieren: tamaños distintos (%1 y %2 bytes).").arg(a.size()).arg(b.size()));
        return;
    }

    constexpr qint64 chunkSize = 1024 * 1024;
    qint64 offset = 0;
    while (!a.atEnd()) {
        const QByteArray chunkA = a.read(chunkSize);
        const QByteArray chunkB = b.read(chunkSize);
        if (chunkA != chunkB) {
            int firstDiff = 0;
            const int n = std::min(chunkA.size(), chunkB.size());
            while (firstDiff < n && chunkA[firstDiff] == chunkB[firstDiff])
                ++firstDiff;
            QMessageBox::information(this, tr("Comparar archivos"),
                                      tr("Los archivos difieren a partir del byte %1.").arg(offset + firstDiff));
            return;
        }
        offset += chunkA.size();
    }

    QMessageBox::information(this, tr("Comparar archivos"), tr("Los archivos son idénticos."));
}

void MainWindow::computeChecksum() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir) {
        QMessageBox::warning(this, tr("Sumas de verificación"), tr("Selecciona un archivo."));
        return;
    }

    QFile file(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name));
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Sumas de verificación"), tr("No se pudo abrir el archivo."));
        return;
    }

    QCryptographicHash md5(QCryptographicHash::Md5);
    QCryptographicHash sha256(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(1024 * 1024);
        md5.addData(chunk);
        sha256.addData(chunk);
    }

    QMessageBox::information(this, tr("Sumas de verificación"),
                              tr("%1\n\nMD5:\n%2\n\nSHA-256:\n%3")
                                  .arg(p.model->entryAt(row).name)
                                  .arg(QString::fromLatin1(md5.result().toHex()))
                                  .arg(QString::fromLatin1(sha256.result().toHex())));
}

void MainWindow::openOptions() {
    OptionsDialog dialog(m_settings, this);
    dialog.exec();
}

} // namespace rc::ui
