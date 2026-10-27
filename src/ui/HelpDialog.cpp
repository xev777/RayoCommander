// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/HelpDialog.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace rc::ui {

namespace {

QWidget* buildAyudaTab(QWidget* parent) {
    auto* browser = new QTextBrowser(parent);
    browser->setOpenExternalLinks(true);
    browser->setHtml(QStringLiteral(R"(
        <h3>Teclas de función</h3>
        <table cellpadding="4">
        <tr><td><b>F1</b></td><td>Ayuda (esta ventana)</td></tr>
        <tr><td><b>F2</b></td><td>Menú de usuario</td></tr>
        <tr><td><b>F3</b></td><td>Ver (visor de solo lectura, texto/hex)</td></tr>
        <tr><td><b>F4</b></td><td>Editar</td></tr>
        <tr><td><b>F5</b></td><td>Copiar</td></tr>
        <tr><td><b>F6</b></td><td>Mover</td></tr>
        <tr><td><b>F7</b></td><td>Crear directorio</td></tr>
        <tr><td><b>F8</b></td><td>Borrar (a la papelera)</td></tr>
        <tr><td><b>F9</b></td><td>Menú de la aplicación (mostrar/ocultar)</td></tr>
        <tr><td><b>F10</b></td><td>Salir</td></tr>
        </table>
        <h3>Navegación</h3>
        <table cellpadding="4">
        <tr><td><b>Tab</b></td><td>Cambiar de panel activo</td></tr>
        <tr><td><b>Flechas / Home / End / RePág / AvPág</b></td><td>Mover la selección</td></tr>
        <tr><td><b>Enter</b></td><td>Entrar a la carpeta seleccionada</td></tr>
        <tr><td><b>Retroceso</b></td><td>Subir a la carpeta padre</td></tr>
        <tr><td><b>Insert</b></td><td>Marcar/desmarcar el archivo actual</td></tr>
        <tr><td><b>Esc</b></td><td>Cancelar la operación en curso</td></tr>
        <tr><td><b>Alt+Enter</b></td><td>Propiedades del archivo/carpeta seleccionado</td></tr>
        <tr><td><b>Alt+F1 / Alt+F2</b></td><td>Cambiar la carpeta del panel izquierdo/derecho</td></tr>
        </table>
        <h3>Atajos adicionales</h3>
        <table cellpadding="4">
        <tr><td><b>Alt+F7</b></td><td>Buscar archivos</td></tr>
        <tr><td><b>Ctrl+D</b></td><td>Marcadores</td></tr>
        <tr><td><b>Ctrl+M</b></td><td>Renombrado múltiple</td></tr>
        <tr><td><b>Ctrl+R</b></td><td>Refrescar el panel activo</td></tr>
        </table>
        <h3>En el editor (F4)</h3>
        <table cellpadding="4">
        <tr><td><b>Ctrl+S</b></td><td>Guardar</td></tr>
        <tr><td><b>Ctrl+F</b></td><td>Buscar</td></tr>
        <tr><td><b>Ctrl+H</b></td><td>Buscar y reemplazar</td></tr>
        <tr><td><b>Ctrl+G</b></td><td>Ir a la línea...</td></tr>
        <tr><td><b>F3</b> (dentro del editor)</td><td>Buscar siguiente</td></tr>
        </table>
    )"));
    auto* layout = new QVBoxLayout(parent);
    layout->addWidget(browser);
    return parent;
}

QWidget* buildAcercaDeTab(QWidget* parent) {
    auto* layout = new QVBoxLayout(parent);

    auto* iconLabel = new QLabel(parent);
    iconLabel->setPixmap(
        QPixmap(QStringLiteral(":/icons/app.png")).scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    iconLabel->setAlignment(Qt::AlignHCenter);
    layout->addWidget(iconLabel);

    auto* title = new QLabel(QStringLiteral("<h2>RayoCommander</h2>"), parent);
    title->setAlignment(Qt::AlignHCenter);
    layout->addWidget(title);

    auto* body = new QLabel(parent);
    body->setAlignment(Qt::AlignHCenter);
    body->setOpenExternalLinks(true);
    body->setTextFormat(Qt::RichText);
    body->setText(QObject::tr(
        "<p>Versión 1.0.0</p>"
        "<p>Administrador de archivos de doble panel, inspirado en Norton Commander 5.51.</p>"
        "<p><b>Autor y dirección del proyecto:</b> Fernando Erazo<br>"
        "<b>Desarrollo asistido por IA:</b> Claude (Anthropic)<br>"
        "© 2026 Fernando Erazo</p>"
        "<p>Licencia <a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GPLv3</a> — "
        "<a href=\"https://github.com/xev777/RayoCommander\">github.com/xev777/RayoCommander</a></p>"
        "<p>Compilado con Qt %1.</p>"
        "<p>Tema Clásico: fuente "
        "<a href=\"https://int10h.org/oldschool-pc-fonts/\">Px437 IBM VGA 8x16</a> "
        "(VileR / int10h.org, CC BY-SA 4.0).</p>"
        "<p>Gracias a: <a href=\"https://www.qt.io/\">Qt</a> (interfaz), "
        "<a href=\"https://curl.se/\">curl</a> (FTP/FTPS), "
        "<a href=\"https://www.libarchive.org/\">libarchive/bsdtar</a> (7z, tar, rar), "
        "<a href=\"https://www.openssh.com/\">OpenSSH</a> (SFTP) y "
        "<a href=\"https://github.com/catchorg/Catch2\">Catch2</a> (pruebas).</p>")
        .arg(QStringLiteral(QT_VERSION_STR)));
    layout->addWidget(body);
    layout->addStretch(1);

    return parent;
}

} // namespace

HelpDialog::HelpDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Ayuda"));
    setFixedSize(560, 520);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(buildAyudaTab(new QWidget(m_tabs)), tr("Ayuda"));
    m_tabs->addTab(buildAcercaDeTab(new QWidget(m_tabs)), tr("Acerca de"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_tabs);
    layout->addWidget(buttons);
}

void HelpDialog::showTab(Tab tab) {
    m_tabs->setCurrentIndex(static_cast<int>(tab));
}

} // namespace rc::ui
