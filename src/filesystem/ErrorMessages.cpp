// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/ErrorMessages.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace rc::filesystem {

namespace {
QString tr(const char* text) {
    return QCoreApplication::translate("rc::filesystem::ErrorMessages", text);
}
} // namespace

QString explainWindowsError(unsigned long code) {
    switch (code) {
    case 2: // ERROR_FILE_NOT_FOUND
    case 3: // ERROR_PATH_NOT_FOUND
        return tr("El archivo o la carpeta ya no existe (¿se movió o se borró?). Actualiza el panel con Ctrl+R.");
    case 5: // ERROR_ACCESS_DENIED
    case 1314: // ERROR_PRIVILEGE_NOT_HELD
        return tr("Acceso denegado: tu usuario no tiene permiso. Comprueba los permisos de la carpeta o ejecuta la acción como administrador.");
    case 19: // ERROR_WRITE_PROTECT
        return tr("El disco o el archivo está protegido contra escritura. Quita la protección (interruptor de la memoria USB, atributo de solo lectura) e inténtalo de nuevo.");
    case 21: // ERROR_NOT_READY
        return tr("La unidad no está lista (sin disco, desconectada o dormida). Compruébala e inténtalo de nuevo.");
    case 23: // ERROR_CRC
    case 1392: // ERROR_FILE_CORRUPT
    case 1393: // ERROR_DISK_CORRUPT
        return tr("Error de datos: el archivo o el disco puede estar dañado. Prueba a copiarlo desde otro origen y revisa el disco con chkdsk.");
    case 32: // ERROR_SHARING_VIOLATION
    case 33: // ERROR_LOCK_VIOLATION
        return tr("El archivo está en uso por otro programa. Ciérralo e inténtalo de nuevo.");
    case 39: // ERROR_HANDLE_DISK_FULL
    case 112: // ERROR_DISK_FULL
        return tr("No hay espacio suficiente en el disco de destino. Libera espacio o elige otro destino.");
    case 53: // ERROR_BAD_NETPATH
    case 64: // ERROR_NETNAME_DELETED
    case 67: // ERROR_BAD_NET_NAME
    case 1203: // ERROR_NO_NET_OR_BAD_PATH
    case 1231: // ERROR_NETWORK_UNREACHABLE
        return tr("No se puede acceder al recurso de red (desconectado o nombre incorrecto). Comprueba la conexión y la ruta.");
    case 80: // ERROR_FILE_EXISTS
    case 183: // ERROR_ALREADY_EXISTS
        return tr("Ya existe un elemento con ese nombre.");
    case 87: // ERROR_INVALID_PARAMETER
    case 123: // ERROR_INVALID_NAME
    case 161: // ERROR_BAD_PATHNAME
        return tr("El nombre o la ruta no son válidos (caracteres prohibidos como \\ / : * ? \" < > |, o nombre reservado).");
    case 145: // ERROR_DIR_NOT_EMPTY
        return tr("La carpeta no está vacía.");
    case 206: // ERROR_FILENAME_EXCED_RANGE
        return tr("La ruta es demasiado larga (más de 260 caracteres). Acórtala o usa una carpeta más cercana a la raíz.");
    case 225: // ERROR_VIRUS_INFECTED
    case 226: // ERROR_VIRUS_DELETED
        return tr("El antivirus bloqueó el archivo porque lo considera peligroso.");
    case 362: // ERROR_CLOUD_FILE_PROVIDER_NOT_RUNNING
    case 365: // ERROR_CLOUD_FILE_NOT_IN_SYNC
    case 378: // ERROR_CLOUD_FILE_UNSUCCESSFUL
    case 389: // ERROR_CLOUD_FILE_REQUEST_TIMEOUT
    case 4350: // ERROR_FILE_OFFLINE
        return tr("El archivo está solo en la nube (OneDrive u otro servicio) y no se pudo descargar. Comprueba la conexión o márcalo como \"Conservar siempre en este dispositivo\".");
    case 1117: // ERROR_IO_DEVICE
    case 1128: // ERROR_BAD_DEVICE (approx.)
        return tr("Error de entrada/salida del dispositivo: el disco o el cable pueden estar fallando.");
    case 1920: // ERROR_CANT_ACCESS_FILE
        return tr("No se puede acceder a este elemento (enlace roto o servicio asociado detenido).");
    default:
        return {};
    }
}

QString explainErrno(int err) {
#ifdef Q_OS_WIN
    Q_UNUSED(err);
    return {};
#else
    switch (err) {
    case ENOENT:
        return tr("El archivo o la carpeta ya no existe (¿se movió o se borró?). Actualiza el panel con Ctrl+R.");
    case EACCES:
    case EPERM:
        return tr("Acceso denegado: tu usuario no tiene permiso. Comprueba los permisos o usa un usuario con más privilegios.");
    case EBUSY:
    case ETXTBSY:
        return tr("El archivo está en uso por otro programa. Ciérralo e inténtalo de nuevo.");
    case ENOSPC:
#ifdef EDQUOT
    case EDQUOT:
#endif
        return tr("No hay espacio suficiente (o se superó tu cuota) en el destino. Libera espacio o elige otro destino.");
    case EEXIST:
        return tr("Ya existe un elemento con ese nombre.");
    case ENOTEMPTY:
        return tr("La carpeta no está vacía.");
    case ENAMETOOLONG:
        return tr("El nombre o la ruta son demasiado largos.");
    case EROFS:
        return tr("El sistema de archivos es de solo lectura.");
    case EIO:
        return tr("Error de entrada/salida: el disco o el cable pueden estar fallando.");
    case EXDEV:
        return tr("No se puede mover directamente entre dos discos distintos.");
    case EMFILE:
    case ENFILE:
        return tr("Demasiados archivos abiertos a la vez. Cierra otros programas e inténtalo de nuevo.");
    case ENOTDIR:
        return tr("Una parte de la ruta no es una carpeta.");
    case ELOOP:
        return tr("Enlaces simbólicos encadenados en exceso (posible bucle).");
    default:
        return {};
    }
#endif
}

QString explainShellExecuteError(long code) {
    switch (code) {
    case 0: // SE_ERR_OOM-ish
    case 8: // SE_ERR_OOM
        return tr("Windows no tiene memoria suficiente para abrirlo.");
    case 2: // ERROR_FILE_NOT_FOUND
    case 3: // ERROR_PATH_NOT_FOUND
        return tr("El archivo ya no existe (¿se movió o se borró?).");
    case 5: // SE_ERR_ACCESSDENIED
        return tr("Acceso denegado: no tienes permiso para abrirlo.");
    case 26: // SE_ERR_SHARE
        return tr("Está en uso por otro programa.");
    case 27: // SE_ERR_ASSOCINCOMPLETE
    case 31: // SE_ERR_NOASSOC
        return tr("No hay ninguna aplicación asociada a este tipo de archivo. Usa \"Abrir con\" en el Explorador de Windows para elegir una.");
    case 28: // SE_ERR_DDETIMEOUT
    case 29: // SE_ERR_DDEFAIL
    case 30: // SE_ERR_DDEBUSY
        return tr("La aplicación asociada no respondió. Inténtalo de nuevo.");
    case 32: // SE_ERR_DLLNOTFOUND
        return tr("Falta un componente (DLL) que necesita el programa para iniciarse.");
    default:
        return {};
    }
}

QString explainCurlExit(int exitCode) {
    switch (exitCode) {
    case 3:
        return tr("La dirección no es válida.");
    case 6:
        return tr("No se encontró el servidor: comprueba el nombre o tu conexión a Internet.");
    case 7:
        return tr("No se pudo conectar: el servidor no responde, está apagado o el puerto es incorrecto.");
    case 9:
    case 78:
        return tr("La ruta remota no existe o no tienes permiso para leerla.");
    case 10:
    case 12:
        return tr("El servidor no aceptó la conexión de datos. Prueba de nuevo; si falla siempre, puede bloquearlo un cortafuegos.");
    case 18:
        return tr("La transferencia se cortó antes de terminar (archivo incompleto).");
    case 23:
        return tr("No se pudo escribir el archivo en tu equipo (¿disco lleno o sin permiso?).");
    case 25:
        return tr("El servidor rechazó la subida: no tienes permiso de escritura o no hay espacio.");
    case 28:
        return tr("Se agotó el tiempo de espera: el servidor tardó demasiado en responder.");
    case 35:
    case 52:
        return tr("Falló la conexión segura (TLS): el servidor puede no admitir FTPS. Prueba con FTP o revisa el puerto.");
    case 56:
        return tr("Se perdió la conexión durante la transferencia.");
    case 60:
    case 58:
    case 77:
        return tr("No se pudo verificar el certificado de seguridad del servidor.");
    case 67:
    case 69:
        return tr("El servidor rechazó el usuario o la contraseña.");
    case 8:
    case 13:
    case 14:
    case 15:
        return tr("El servidor respondió algo inesperado (puede no ser un servidor FTP estándar).");
    default:
        return {};
    }
}

QString explainScpFailure(int exitCode, const QString& stderrText) {
    const QString err = stderrText.toLower();
    if (err.contains(QLatin1String("permission denied (publickey")) || err.contains(QLatin1String("permission denied, please try again")))
        return tr("El servidor rechazó tu clave SSH. Comprueba que el usuario es correcto y que tu clave pública está autorizada en el servidor (o que el agente ssh la tiene cargada).");
    if (err.contains(QLatin1String("host key verification failed")) || err.contains(QLatin1String("remote host identification has changed")))
        return tr("La huella del servidor cambió respecto a la que se guardó: podría ser un servidor distinto (o un ataque). Si sabes que el cambio es legítimo, elimina la entrada antigua de known_hosts.");
    if (err.contains(QLatin1String("could not resolve hostname")) || err.contains(QLatin1String("name or service not known")))
        return tr("No se encontró el servidor: comprueba el nombre o tu conexión.");
    if (err.contains(QLatin1String("connection refused")))
        return tr("El servidor rechazó la conexión: el servicio SSH no está activo o el puerto es incorrecto.");
    if (err.contains(QLatin1String("timed out")) || err.contains(QLatin1String("no route to host")))
        return tr("No se pudo llegar al servidor (tiempo agotado o sin ruta).");
    if (err.contains(QLatin1String("no such file or directory")))
        return tr("La ruta remota no existe.");
    if (err.contains(QLatin1String("not a regular file")))
        return tr("La ruta remota es una carpeta; elige un archivo.");
    if (err.contains(QLatin1String("permission denied")))
        return tr("No tienes permiso para acceder a esa ruta en el servidor.");
    Q_UNUSED(exitCode);
    return {};
}

QString explainFileFailure(const QString& path, FileAccess access, const QString& fallback) {
    const QString native = QDir::toNativeSeparators(path);
    const QFileInfo info(path);

#ifdef Q_OS_WIN
    if (native.size() >= 260 && !native.startsWith(QLatin1String("\\\\?\\")))
        return tr("La ruta es demasiado larga (más de 260 caracteres). Acórtala o usa una carpeta más cercana a la raíz.");

    const auto probe = [&](const QString& target, DWORD desiredAccess) -> DWORD {
        HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(target).utf16()), desiredAccess,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                               FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return GetLastError();
        CloseHandle(h);
        return 0;
    };

    DWORD code = 0;
    switch (access) {
    case FileAccess::Read:
        code = probe(path, GENERIC_READ);
        break;
    case FileAccess::Delete:
        code = probe(path, DELETE);
        break;
    case FileAccess::Write:
        if (info.exists()) {
            code = probe(path, GENERIC_WRITE);
        } else {
            // Nothing to open yet: what matters is whether the folder it would go in is usable.
            const QFileInfo parent(info.absolutePath());
            if (!parent.exists())
                return tr("La carpeta de destino no existe.");
            code = probe(parent.absoluteFilePath(), FILE_ADD_FILE);
            if (code == 0) {
                const QStorageInfo storage(parent.absoluteFilePath());
                if (storage.isValid() && storage.bytesAvailable() == 0)
                    code = ERROR_DISK_FULL;
            }
        }
        break;
    }
    if (code != 0) {
        const QString text = explainWindowsError(code);
        if (!text.isEmpty())
            return text;
    }
    return fallback;
#else
    int err = 0;
    switch (access) {
    case FileAccess::Read: {
        const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY);
        if (fd >= 0)
            ::close(fd);
        else
            err = errno;
        break;
    }
    case FileAccess::Write: {
        if (info.exists()) {
            const int fd = ::open(QFile::encodeName(path).constData(), O_WRONLY);
            if (fd >= 0)
                ::close(fd);
            else
                err = errno;
        } else {
            const QFileInfo parent(info.absolutePath());
            if (!parent.exists())
                err = ENOENT;
            else if (!parent.isWritable())
                err = EACCES;
            else if (QStorageInfo(parent.absoluteFilePath()).bytesAvailable() == 0)
                err = ENOSPC;
        }
        break;
    }
    case FileAccess::Delete:
        if (!info.exists() && !info.isSymLink())
            err = ENOENT;
        else if (!QFileInfo(info.absolutePath()).isWritable())
            err = EACCES; // removing an entry needs write access to its folder
        break;
    }
    if (err != 0) {
        const QString text = explainErrno(err);
        if (!text.isEmpty())
            return text;
    }
    return fallback;
#endif
}

} // namespace rc::filesystem
