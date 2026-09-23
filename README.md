# RayoCommander

Administrador de archivos de doble panel, orientado a teclado, inspirado en el flujo de
trabajo clásico de Norton Commander (fiel a la última versión que salió al mercado,
5.51 de 1998). Multiplataforma (Windows/Linux/macOS), C++20 + Qt 6, GPLv3.

Proyecto separado de [RayoCopy](../Turbocopy) (motor de copia rápida para el menú
contextual de Windows) — ambos comparten la misma filosofía de copia paralela para
muchos archivos pequeños, pero son herramientas y códigos distintos. RayoCopy queda en
pausa por ahora. Al arrancar, muestra una breve pantalla de bienvenida (~3 segundos)
con el logo de la aplicación, igual que RayoCopy.

## Funciones

**Núcleo (doble panel):**
- Dos paneles muestran directorios reales, con navegación completa por teclado (flechas,
  Home/End, PgUp/PgDn, Enter entra a carpeta, Backspace sube).
- Tab cambia el panel activo; una **luz** junto a cada unidad (verde = activo, gris =
  inactivo) lo indica sin depender solo del color del borde. **Insert o Espacio**
  marcan/desmarcan el archivo actual y avanzan a la siguiente fila (igual que el Norton
  Commander original). También se puede marcar **arrastrando el mouse** (selección
  rectangular): el marcado sigue siendo el bitset propio de la app (resaltado en
  amarillo), no la selección nativa de Qt, para no perder el look clásico de "fila
  actual" vs. "archivos marcados".
- **Clic derecho** en un panel abre un menú contextual (Ver, Editar, Copiar, Mover,
  Borrar, Comprimir/Extraer, Crear directorio, Renombrado múltiple, Propiedades), con las
  opciones no aplicables (p. ej. "Ver" sobre una carpeta) deshabilitadas en vez de
  ocultas.
- Una **unidad/volumen** desplegable arriba de cada panel (letras en Windows, puntos de
  montaje en Linux/macOS) permite saltar de disco con un clic; se actualiza sola cada
  ~2 segundos, así que conectar una memoria USB la hace aparecer sin reiniciar la app.
- **Barra de estado** (abajo): archivos/carpetas del panel activo y su tamaño (o cuántos
  hay marcados y su tamaño, cuando hay marca), más el espacio libre/total de la unidad
  actual, siempre visible a la derecha.
- **Tooltips** en la barra F1-F10, en las unidades, en la línea de comandos y en las
  rutas de los paneles; los ítems del menú F9 muestran una ayuda equivalente en la barra
  de estado al pasar el mouse por encima.
- F5 copia y **F6 mueve** con el mismo motor asíncrono paralelo y **configurable** (F9 →
  Opciones → Configuración): no bloquea la interfaz, con **doble barra de progreso**
  (archivo actual + total, avanzando de verdad en archivos grandes gracias a copia por
  bloques), cancelación, y **política de conflicto configurable** (saltar / sobrescribir /
  renombrar). F6 nunca borra un origen antes de confirmar que su copia terminó bien, y
  solo limpia carpetas de origen que quedaron realmente vacías. La ventana de progreso
  tiene tamaño fijo (no crece con nombres de archivo largos: se acortan con "..." en su
  lugar) y también se usa al comprimir/extraer ZIP.
- **F7 crea directorios**; **F8 borra** enviando a la papelera del sistema
  (`QFile::moveToTrash`, no un borrado permanente) tras confirmar. Un archivo con el
  atributo de sistema protegido de Windows **no se puede borrar** desde la app —F8 lo
  informa y borra el resto de lo marcado igual.
- **Alt+Enter — Propiedades**: nombre (renombrar), ubicación, tamaño, fechas de
  creación/modificación/acceso, y atributos editables (solo lectura/oculto/sistema en
  Windows, permisos rwx de propietario/grupo/otros en Linux/macOS).
- F10 sale de la aplicación.

**Estilo Norton Commander 5.51:**
- **F1 — Ayuda**: referencia de todas las teclas, más una pestaña **Acerca de** (versión,
  licencia, créditos).
- **F2 — Menú de usuario**: comandos personalizados (etiqueta + línea de comando) que se
  ejecutan en la carpeta del panel activo. Editable desde el propio menú.
- **F3 — Ver**: visor de solo lectura — texto, hexadecimal, o la imagen en sí para
  cualquier formato que Qt sepa decodificar en este build (PNG/JPEG/GIF/BMP/ICO/SVG...,
  detectado por extensión contra los codecs realmente cargados, no una lista fija).
- **F4 — Editar**: editor integrado con números de línea, resaltado de sintaxis
  (C/C++, Python, JSON, XML/HTML, Markdown, INI, Shell — según la extensión), buscar
  (Ctrl+F), buscar y reemplazar (Ctrl+H), ir a la línea (Ctrl+G), ajuste de línea
  opcional, y barra de estado (línea/columna, codificación).
- **F9 — Menú de aplicación** (oculto hasta pulsar F9, igual que el original): Archivos,
  Comandos, Opciones, Ayuda.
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
- **Comprimir a ZIP... / Extraer aquí** (Archivos, y en el menú contextual): crea un
  `.zip` con los elementos marcados (nivel de compresión configurable en Opciones), o
  extrae el `.zip` seleccionado a una subcarpeta con su mismo nombre — ambas con su
  propia barra de progreso (cancelable). Sin librerías externas nuevas — usa las clases
  `QZipReader`/`QZipWriter` internas de Qt. La extracción está protegida contra
  "Zip Slip" (una ruta como `../../evil` dentro del archivo) y contra "zip bomb" (un
  tamaño declarado desproporcionado): ambas cancelan toda la extracción con un aviso en
  vez de escribir nada fuera de la carpeta destino.
- **Línea de comandos** (abajo, con su prompt `ruta>`): escribe un comando y Enter lo
  ejecuta en una terminal real del sistema, en la carpeta del panel activo — `cmd.exe`
  en Windows, `Terminal.app` en macOS (vía AppleScript), y en Linux la primera terminal
  disponible entre `x-terminal-emulator`, `gnome-terminal`, `konsole`, `xfce4-terminal` o
  `xterm`. No hay una consola embebida ni ejecución oculta: siempre se abre una ventana
  de terminal de verdad, exactamente como hacía Norton Commander (que corría *dentro* de
  la consola de DOS).
- **Nombres y rutas largas**: el `.exe` de Windows declara `longPathAware`, así que los
  nombres de archivo/carpeta y rutas por encima del límite clásico de 260 caracteres
  funcionan en todo el explorador de archivos y el editor (requiere tener las rutas
  largas habilitadas también a nivel de Windows).
- **Archivos ocultos y de sistema**: ocultos por defecto (F9 → Opciones → Configuración
  → "Mostrar archivos y carpetas ocultos" para verlos) — igual que el propio Explorador.
  Un archivo/carpeta oculto que sí se muestra, y uno con el atributo de sistema
  protegido de Windows, se pintan en un color distinto al resto de la fila (no solo el
  nombre), como hacía el propio Norton Commander con sus atributos; los de sistema
  además no se pueden borrar desde F8 (ver más abajo).

**Idioma y tema:**
- Español (idioma nativo/prioritario, texto fuente de la app) e inglés (catálogo de
  traducción) seleccionables en F9 → Opciones → Configuración. También se pueden
  **cargar paquetes de idioma adicionales**: cualquier archivo `.qm` (formato estándar
  de traducción de Qt) desde "Cargar paquete de idioma...", sin recompilar la app —
  quedan recordados entre sesiones.
- Tres temas/skins (F9 → Opciones → Configuración): **Clásico** (recreación original de
  la paleta azul/cian retro, sin assets de Norton Commander, con la fuente libre
  [Px437 IBM VGA 8x16](themes/classic/fonts/ATTRIBUTION.md) CC BY-SA 4.0 para el look
  bitmap DOS auténtico, texto puro sin iconos), y **Oscuro**/**Claro** (look moderno tipo
  Explorador: fuente proporcional del sistema en vez de monoespaciada, iconos reales de
  archivo/carpeta por fila — vía `QFileIconProvider`, los del propio sistema operativo —
  y el estilo Qt "Fusion" aplicado a toda la app, diálogos incluidos, para una apariencia
  consistente y estilizada en los tres sistemas operativos).

## Por qué no usa Robocopy

El motor de copia es propio (C++/`QThreadPool`, no Robocopy): Robocopy es exclusivo de
Windows y este proyecto es multiplataforma por diseño. El motor propio ya iguala su
velocidad para muchos archivos pequeños (misma estrategia validada en RayoCopy: enumerar
primero, copiar en paralelo con un pool acotado) y funciona igual en Linux y macOS. El
número de hilos es ajustable desde Opciones si el automático no es el ideal para tu disco.

## Seguridad

Revisión propia sobre todo lo agregado en las últimas fases (no un audit externo):

- **Extracción de ZIP**: protegida contra *Zip Slip* (una entrada con `../` que escriba
  fuera de la carpeta destino) y contra *zip bomb* (un tamaño declarado
  desproporcionado) — ambas casos cancelan toda la extracción con un aviso claro, sin
  escribir nada. Cubierto por tests dedicados
  (`tests/filesystem/PathUtilsTest.cpp`, `tests/ui/ZipOperationsTest.cpp`), incluyendo
  uno que craftea un ZIP adversarial directamente para confirmar que la defensa
  realmente se ejerce. Las entradas symlink de un ZIP nunca se recrean (evita usarlas
  para redirigir una escritura posterior fuera del destino).
- **Propiedades → renombrar**: el campo "Nombre" rechaza `/` y `\`, para que no pueda
  convertirse en un mover-oculto hacia una ruta arbitraria (`../../otra_carpeta/x`); para
  mover un archivo a propósito está F6.
- **Línea de comandos / F2 Menú de usuario**: ejecutan lo que el usuario escribe a
  propósito, en su propia terminal/shell local — mismo modelo de confianza que abrir una
  terminal manualmente, no una superficie nueva de "inyección" (el texto nunca viene de
  una fuente externa/remota).
- **Motor de copia/mover**: no sigue symlinks ni junctions al enumerar (evita bucles
  infinitos y copiar fuera del árbol seleccionado); F6 solo borra un archivo de origen
  después de confirmar que su copia particular terminó bien, y solo limpia carpetas de
  origen que quedaron realmente vacías (ver los tests de `CopyJobTest.cpp`).
- **Borrar (F8)**: va a la papelera del sistema (`QFile::moveToTrash`), no es un borrado
  permanente; un archivo con el atributo de sistema protegido de Windows se excluye de
  raíz (nunca llega a intentarse), con un aviso explícito de cuáles se saltaron y por qué.
- QZipReader/QZipWriter son API *privada* de QtGui (no pública/estable entre versiones
  de Qt) — se aceptó ese trade-off para no sumar una librería externa nueva solo para
  ZIP; ver el comentario en `src/ui/ZipOperations.h`.

## Instalador de Windows

`RayoCommander-Setup.exe`: instalador por usuario (sin privilegios de administrador),
autocontenido — no requiere Qt ni el runtime de Visual C++ instalados aparte. Ver
[docs/packaging.md](docs/packaging.md) para generarlo.

## Pendiente (fases posteriores)

Navegar *dentro* de un ZIP como si fuera una carpeta más (distinto de comprimir/extraer,
que ya existe); formatos de archivo comprimido además de ZIP (7z, tar.gz); instaladores
nativos para Linux/macOS; verificación real en Linux/macOS (el CI de GitHub Actions ya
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
