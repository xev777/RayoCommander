# RayoCommander

Administrador de archivos de doble panel, orientado a teclado, inspirado en el flujo de
trabajo clásico de Norton Commander (fiel a la última versión que salió al mercado,
5.51 de 1998). Multiplataforma (Windows/Linux/macOS), C++20 + Qt 6, GPLv3.

Proyecto separado de [RayoCopy](../Turbocopy) (motor de copia rápida para el menú
contextual de Windows) — ambos comparten la misma filosofía de copia paralela para
muchos archivos pequeños, pero son herramientas y códigos distintos. RayoCopy queda en
pausa por ahora.

## Funciones

**Núcleo (doble panel):**
- Dos paneles muestran directorios reales, con navegación completa por teclado (flechas,
  Home/End, PgUp/PgDn, Enter entra a carpeta, Backspace sube).
- Tab cambia el panel activo; Insert marca/desmarca archivos.
- F5 copia con un motor asíncrono paralelo y **configurable** (F9 → Opciones →
  Configuración): no bloquea la interfaz, con **doble barra de progreso** (archivo
  actual + total, avanzando de verdad en archivos grandes gracias a copia por bloques),
  cancelación, y **política de conflicto configurable** (saltar / sobrescribir /
  renombrar).
- F10 sale de la aplicación.

**Estilo Norton Commander 5.51:**
- **F2 — Menú de usuario**: comandos personalizados (etiqueta + línea de comando) que se
  ejecutan en la carpeta del panel activo. Editable desde el propio menú.
- **F3 — Ver**: visor de solo lectura, texto o hexadecimal.
- **F4 — Editar**: editor de texto integrado (abrir, modificar, guardar).
- **F9 — Menú de aplicación** (oculto hasta pulsar F9, igual que el original): Archivos,
  Comandos, Opciones.
- **Alt+F7 — Buscar archivos**: búsqueda recursiva por patrón de nombre desde el panel
  activo hacia abajo.
- **Ctrl+D — Marcadores**: carpetas favoritas, agregar/quitar/saltar.
- **NCD (Comandos → Saltar a directorio)**: salta directo a cualquiera de los últimos 20
  directorios visitados por panel, sin navegar carpeta por carpeta.
- **Ctrl+M — Renombrado múltiple**: busca/reemplaza y numeración secuencial sobre los
  archivos marcados, con vista previa antes de aplicar.
- **Comparar directorios** (Comandos): marca en ambos paneles los archivos que faltan o
  difieren (tamaño/fecha) entre el panel izquierdo y el derecho.
- **Comparar archivos** (Archivos): compara byte a byte el archivo seleccionado en cada
  panel y reporta si son idénticos o en qué byte difieren.
- **Sumas de verificación MD5/SHA-256** (Archivos): calcula ambos hashes del archivo
  seleccionado.
- **Dividir/unir archivos** (Archivos): parte un archivo en trozos de tamaño configurable
  (`.001`, `.002`...) o los vuelve a unir.

**Idioma y tema:**
- Español (idioma nativo/prioritario, texto fuente de la app) e inglés (catálogo de
  traducción) seleccionables.
- Tres temas (F9 → Opciones → Configuración): **Clásico** (recreación original de la
  paleta azul/cian retro, sin assets de Norton Commander, con la fuente libre
  [Px437 IBM VGA 8x16](themes/classic/fonts/ATTRIBUTION.md) CC BY-SA 4.0 para el look
  bitmap DOS auténtico), **Oscuro** y **Claro** (modernos).

## Por qué no usa Robocopy

El motor de copia es propio (C++/`QThreadPool`, no Robocopy): Robocopy es exclusivo de
Windows y este proyecto es multiplataforma por diseño. El motor propio ya iguala su
velocidad para muchos archivos pequeños (misma estrategia validada en RayoCopy: enumerar
primero, copiar en paralelo con un pool acotado) y funciona igual en Linux y macOS. El
número de hilos es ajustable desde Opciones si el automático no es el ideal para tu disco.

## Instalador de Windows

`RayoCommander-Setup.exe`: instalador por usuario (sin privilegios de administrador),
autocontenido — no requiere Qt ni el runtime de Visual C++ instalados aparte. Ver
[docs/packaging.md](docs/packaging.md) para generarlo.

## Pendiente (fases posteriores)

Archivos ZIP/7z navegables como carpeta (necesita una librería externa), instaladores
nativos para Linux/macOS, verificación real en Linux/macOS (el CI de GitHub Actions ya
compila y corre las pruebas en los 3 sistemas en cada push, pero conviene probarlo a mano
también).

## CI

Cada push corre `cmake --build` + `ctest` en Windows, Linux y macOS vía GitHub Actions
(`.github/workflows/build.yml`).

## Compilar

Requiere: CMake ≥ 3.24, Ninja, un compilador C++20 (MSVC 2022 en Windows), y Qt 6
(probado con 6.7.2).

```
cmake --preset windows-msvc
cmake --build --preset windows-msvc
ctest --test-dir build/windows-msvc
```

(En Linux/macOS: `cmake --preset linux-gcc && cmake --build --preset linux-gcc`, con Qt 6
instalado y `QT_DIR` apuntando a su ubicación. `ninja` debe estar instalado aparte y en el
`PATH` — en Windows lo puso ahí winget, pero en Linux/macOS hay que instalarlo a mano,
ej. `apt install ninja-build` / `brew install ninja`.)

## Licencia

[GPLv3](LICENSE).
