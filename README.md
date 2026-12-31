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
  bloques), y **política de conflicto configurable** (saltar / sobrescribir /
  renombrar). F6 nunca borra un origen antes de confirmar que su copia terminó bien, y
  solo limpia carpetas de origen que quedaron realmente vacías. También se usa (con su
  propia ventana simple de progreso) al comprimir/extraer ZIP.
- **Administrador de cola de transferencias**: cada F5/F6 se agrega a una única ventana
  no modal de "Transferencias" en vez de abrir un diálogo aparte por operación, y corren
  de a una (en cola) — la siguiente arranca sola apenas termina la anterior. Cada fila
  tiene su propio **Pausar/Reanudar** (cooperativo: los archivos en curso terminan su
  bloque actual y esperan, sin dejar nada a medio escribir) y **Cancelar/Quitar**; un
  límite de velocidad opcional (MB/s, "Sin límite" por defecto) se aplica a la
  transferencia activa, útil para dejar disco/red libres para otra cosa mientras se
  copian muchos archivos.
- **F7 crea directorios**; **F8 borra** enviando a la papelera del sistema
  (`QFile::moveToTrash`, no un borrado permanente) tras confirmar. Un archivo con el
  atributo de sistema protegido de Windows **no se puede borrar** desde la app —F8 lo
  informa y borra el resto de lo marcado igual.
- **Alt+Enter — Propiedades**: nombre (renombrar), ubicación, tamaño, fechas de
  creación/modificación/acceso, y atributos editables (solo lectura/oculto/sistema en
  Windows, permisos rwx de propietario/grupo/otros en Linux/macOS).
- **Ctrl+Z — Deshacer** (Archivos → Deshacer): revierte la última copia (F5), movimiento
  (F6), carpeta creada (F7) o renombrado (Alt+Enter o Ctrl+M) — uno a la vez, hasta 20
  acciones atrás. Deshacer una copia manda lo copiado a la papelera (no lo borra
  permanentemente); deshacer un movimiento lo regresa a su ubicación original. **F8
  Borrar no está en esta pila**: como ya manda el archivo a la papelera del sistema,
  restaurarlo desde ahí (con la propia papelera de Windows/macOS/Linux) es más confiable
  que reinventar esa función con APIs internas del sistema no documentadas.
- F10 sale de la aplicación.

**Motor y rendimiento:**
- **Navegación asíncrona**: cada panel ya renderiza solo las filas visibles (el modelo/
  vista de Qt lo da gratis), pero además el *listado* de una carpeta corre en un hilo
  aparte (`filesystem::DirectoryScanner`) en vez de bloquear la interfaz — entrar a una
  carpeta con cientos de miles de archivos no congela la ventana, y navegar dos veces
  seguido cancela el escaneo anterior en vez de esperarlo. Mientras el escaneo corre, la
  ruta del panel muestra "(cargando…)" como confirmación de que el clic/Enter sí se
  registró.
- **Actualización automática ante cambios externos**: cada panel vigila su carpeta actual
  con `QFileSystemWatcher`, así que crear/borrar/renombrar algo desde fuera de la
  app (otro programa, una copia externa, `git checkout`...) refresca el panel solo, sin
  necesidad de Ctrl+R — las ráfagas de cambios (p. ej. una copia grande escribiendo muchos
  archivos) se agrupan en una sola actualización cada ~500 ms en vez de re-escanear en
  cada notificación individual. En rutas de red que no soportan notificaciones de cambio a
  nivel de sistema operativo, esto simplemente no dispara (sigue funcionando Ctrl+R como
  antes).

**Estilo Norton Commander 5.51:**
- **F1 — Ayuda**: referencia de todas las teclas, más una pestaña **Acerca de** (versión,
  licencia, créditos).
- **F12 — Menú de usuario**: comandos personalizados (etiqueta + línea de comando) que se
  ejecutan en la carpeta del panel activo. Editable desde el propio menú.
- **F3 — Ver**: visor de solo lectura — texto, hexadecimal, o la imagen en sí para
  cualquier formato que Qt sepa decodificar en este build (PNG/JPEG/GIF/BMP/ICO/SVG...,
  detectado por extensión contra los codecs realmente cargados, no una lista fija). En
  modo texto/hexadecimal usa un **mapeo en memoria** (`QFile::map()`) del archivo en vez
  de leerlo: abrir un log o una ISO de varios gigabytes es prácticamente instantáneo (el
  sistema operativo trae las páginas a memoria bajo demanda, no de una vez), y el botón
  **"Cargar más"** extiende lo mostrado en bloques de 5 MB sin volver a tocar el disco.
- **F4 — Editar**: editor integrado con números de línea, resaltado de sintaxis
  (C/C++, Python, JSON, XML/HTML, Markdown, INI, Shell — según la extensión), buscar
  (Ctrl+F), buscar y reemplazar (Ctrl+H), ir a la línea (Ctrl+G), ajuste de línea
  opcional, y barra de estado (línea/columna, codificación). Al cerrar con cambios sin
  guardar, pregunta explícitamente **Guardar / No guardar / Cancelar** — igual que
  Notepad, VS Code o Word — en vez de solo ofrecer descartarlos.
- **F9 — Menú de aplicación**: Archivos, Comandos, Opciones, Ayuda. Visible por defecto
  (a diferencia del Norton Commander original, que lo escondía) — F9 lo oculta/muestra,
  para quien prefiera esa pantalla más limpia.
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
  `xterm`. Cada comando abre (o reutiliza) una ventana de terminal nueva — pensado para
  comandos sueltos, uno a la vez.
- **Terminal integrado** (Ctrl+\` o Comandos → Terminal integrado): a diferencia de la
  línea de comandos de arriba, este es un panel inferior desplegable con una shell real y
  persistente (PowerShell, CMD o WSL en Windows; Bash o Sh en Linux/macOS, elegible desde
  su propio desplegable) que sigue viva entre comandos y **sincroniza su carpeta actual
  con el panel activo automáticamente** al navegar. No es un emulador de terminal
  completo (no hay color ANSI ni redibujado tipo readline dentro de la shell, y
  programas de pantalla completa como `vim`/`htop` no van a funcionar bien — la
  entrada/salida va por tuberías, no por un pseudo-terminal) pero para lanzar comandos
  reales y ver su salida, con historial (flechas arriba/abajo) e integrado en la ventana
  en vez de abrir algo aparte, cumple bien su función.
- **Pestañas por panel** (Ctrl+T abre, Ctrl+W cierra, Ctrl+Tab/Ctrl+Shift+Tab cambia entre
  ellas, clic o el botón "+" también): cada lado del panel dual admite hasta 10 pestañas
  independientes — su propia carpeta, cursor, marcas y posición de scroll — igual que las
  pestañas de un navegador o terminal. Una pestaña nueva (Ctrl+T o el "+" junto a la barra
  de pestañas) arranca en la carpeta actual de la pestaña activa (duplicarla, no reiniciar
  al directorio de inicio); el título de cada pestaña se actualiza solo al navegar. No se
  puede cerrar la última pestaña de un lado — un panel siempre muestra algo.
- **Navegar al directorio padre con ".."**: cada panel muestra una fila `[..]` al
  principio del listado (salvo en la raíz de una unidad) — doble clic o Enter sube un
  nivel, igual que en el Norton Commander original. No cuenta como archivo/carpeta propia
  del directorio (no aparece en "N archivo(s), M carpeta(s)") y no se puede marcar,
  copiar, mover ni borrar.
- **Doble clic/Enter abre archivos** (no solo carpetas): un archivo reconocido como imagen
  (jpg, png, bmp, gif, tif...) abre en el visor integrado (el mismo de F3); cualquier otro
  tipo (.pdf, .docx, .xlsx, .exe, lo que sea) se abre con la aplicación que Windows/macOS/
  Linux tenga asociada — el mismo comportamiento estándar del Explorador/Finder. Un
  ejecutable cuyo propio manifiesto pida privilegios (típico de un instalador) hace que
  Windows muestre su aviso de UAC normal, igual que al abrirlo desde el Explorador — la
  app nunca decide elevar nada por su cuenta salvo que el usuario lo pida explícitamente.
- **Clic derecho en un archivo** (Windows): "Abrir" primero (en negrita, la acción por
  defecto, igual que el Explorador), y **"Ejecutar como administrador"** para ejecutables
  (.exe/.bat/.cmd/.com/.msi) — ejecuta normal por defecto, como pediste; elevar es siempre
  una acción explícita.
- **Copiar/Cortar/Pegar por el portapapeles** (Ctrl+C/Ctrl+X/Ctrl+V): interoperable con el
  Explorador/Finder — copiar algo aquí y pegarlo allá (o al revés) funciona, incluyendo
  que "Cortar" mueva en vez de copiar al pegar (usa el formato de portapapeles estándar de
  Windows para eso, el mismo que ya respeta el propio Explorador). Distinto de F5/F6, que
  siempre mueven/copian entre los dos paneles de la app.
- **Renombrar al instante** (Shift+F6, atajo de Total Commander): cambia el nombre del
  elemento actual de inmediato, sin el flujo de patrones de Renombrado múltiple (Ctrl+M).
- **Atrás / Adelante** (Alt+Izquierda / Alt+Derecha, o los botones de la barra de
  herramientas): historial de navegación por pestaña, igual que un navegador — cada
  pestaña recuerda su propio recorrido independientemente.
- **Barra de herramientas** con iconos y tooltips para las funciones más usadas del menú
  (atrás/adelante/subir/refrescar, crear carpeta, borrar, buscar, marcadores, espacio en
  disco, terminal integrado, paleta de comandos, configuración) — no reemplaza los menús
  ni los atajos, es un acceso rápido adicional.
- **Más información por archivo**: además de nombre/tamaño/fecha, cada panel muestra la
  **extensión** en su propia columna (más fácil de ordenar/distinguir que mirar el
  nombre completo) y los **atributos** en formato compacto tipo Total Commander (`R`
  solo lectura, `H` oculto, `S` sistema, `L` symlink/junction — cada letra solo aparece
  si aplica).
- **Modo compacto** (F9 → Opciones → Configuración → "Modo compacto"): reduce el tamaño
  de letra y el alto de fila de los paneles para que quepa más información en pantalla,
  a costa de legibilidad — independiente del tema de color elegido.
- **Encabezados de columna ordenables y redimensionables**: clic en "Nombre"/"Ext."/
  "Tamaño"/"Modificado"/"Atrib." ordena por esa columna (otro clic invierte el orden);
  las carpetas siempre se agrupan antes que los archivos, sin importar la columna, igual
  que el Explorador/Total Commander. Arrastra el borde de una columna para cambiar su
  ancho, o doble clic en el borde para ajustarlo al contenido (comportamiento nativo de
  Qt). Ordenar limpia las marcas (Insert/Espacio) del panel, igual que navegar a otra
  carpeta — las marcas se guardan por posición de fila, que un reordenamiento invalida.
- **Tecla Supr** funciona igual que F8 (enviar a la papelera) — la tecla que el propio
  Explorador de Windows usa como principal para borrar.
- **Aplicación de 64 bits**: compilada nativamente para x86-64 (no hay build de 32 bits).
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
- Cuatro temas/skins (F9 → Opciones → Configuración): **Automático** (sigue el modo
  claro/oscuro de Windows 11/macOS/Linux en tiempo real — vía `QStyleHints::colorScheme()`
  — y cambia solo si lo cambias en el sistema con la app ya abierta, sin reiniciar),
  **Clásico** (recreación original de la paleta azul/cian retro, sin assets de Norton
  Commander, con la fuente libre
  [Px437 IBM VGA 8x16](themes/classic/fonts/ATTRIBUTION.md) CC BY-SA 4.0 para el look
  bitmap DOS auténtico, texto puro sin iconos), y **Oscuro**/**Claro** (look moderno tipo
  Explorador: fuente proporcional del sistema en vez de monoespaciada, iconos reales de
  archivo/carpeta por fila — vía `QFileIconProvider`, los del propio sistema operativo —
  y el estilo Qt "Fusion" aplicado a toda la app, diálogos incluidos, para una apariencia
  consistente y estilizada en los tres sistemas operativos). "Automático" elige entre
  Oscuro y Claro según el sistema — Clásico no tiene noción de claro/oscuro propia, es una
  paleta fija.
- **Paleta de comandos** (Ctrl+Shift+P, funciona sin importar qué widget tenga el foco):
  un buscador rápido con autocompletado en vivo sobre todos los comandos con nombre de la
  app (copiar, mover, buscar, espacio en disco, deshacer...), cada uno con su atajo de
  teclado real al lado (tomado de la misma tabla de atajos, nunca puede desincronizarse).
  Escribe para filtrar, flechas para moverte, Enter ejecuta.
- **Indicador visual de capacidad**: una barra discreta junto a cada selector de unidad,
  coloreada verde/amarillo/rojo según qué tan llena está (mismo criterio que el
  Explorador/Finder), con el detalle exacto en libras/usados al pasar el mouse. Se
  actualiza junto con el resto de la barra de unidades, cada ~2 segundos.

**Herramientas avanzadas:**
- **Espacio en disco** (clic derecho → "Espacio en disco aquí...", o Comandos → "Espacio
  en disco..."): mapa visual proporcional del espacio ocupado (*treemap*), coloreado por
  categoría de archivo (imágenes, vídeo, audio, documentos, comprimidos, código,
  ejecutables), con carpetas anidadas dentro de carpetas hasta donde el tamaño del
  rectángulo lo permite mostrar con claridad. El escaneo corre en un hilo aparte —la
  ventana no se congela ni con cientos de miles de archivos— con progreso en vivo
  (archivos/bytes analizados y ruta actual) y botón de cancelar. **El mapa y la leyenda se
  dibujan progresivamente mientras el análisis sigue en curso** (una instantánea de lo ya
  analizado cada ~500ms), así que en una carpeta grande se puede ver y explorar lo que ya
  se descubrió sin esperar a que termine todo; el árbol de la izquierda, en cambio, se
  llena una sola vez al terminar, para no perder su selección/expansión mientras tanto. Un
  panel lateral muestra el desglose por categoría con su tamaño y porcentaje, y un árbol
  expandible con nombre/tamaño/%/elementos junto al mapa, **con su selección sincronizada
  en ambos sentidos**: elegir una carpeta en el árbol resalta (y si hace falta, abre) su
  rectángulo en el mapa, y clic en un rectángulo selecciona esa misma fila en el árbol.
  Doble clic en una carpeta del mapa la explora (zoom dentro de ella); "Ir a esta carpeta"
  navega el panel activo hasta ahí; "Abrir ubicación" hace lo mismo con el archivo
  seleccionado en el árbol; "Eliminar..." lo manda a la papelera (con la misma protección
  de archivos de sistema que F8) y recalcula los totales al instante, sin tener que volver
  a analizar todo. **Clic derecho en el árbol** ofrece las mismas acciones ("Ir a esta
  carpeta"/"Abrir ubicación", Propiedades, Eliminar) sin tener que usar los botones de
  abajo. El encabezado muestra el **espacio libre de la unidad** analizada, igual que la
  barra de unidades de los paneles. La implementación (algoritmo de *squarified treemap*
  de Bruls/Huizing/van Wijk, coloreado y trazado) es propia, no una copia de ninguna otra
  herramienta de análisis de disco.
- **Búsqueda eficiente** (Alt+F7, ampliada): localiza archivos por patrón de nombre (con
  comodines, y varios patrones separados por `;`, p. ej. `*.txt;*.log`), corriendo en
  segundo plano (nunca bloquea la ventana, aunque la búsqueda tarde), y **puede buscar
  texto dentro de los archivos** (case-insensitive, se salta binarios y archivos muy
  grandes automáticamente). Un selector **"Carpeta actual" / "Todo el equipo"** define el
  alcance: la segunda opción recorre todas las unidades listas (discos internos, USB
  conectados, unidades de red ya montadas), una tras otra. Resultados en vivo a medida que
  aparecen, con tamaño de cada uno; "Abrir ubicación" (o doble clic) salta el panel activo
  directo ahí. La ruta/alcance de búsqueda se muestra en su propia línea, con el texto
  recortado (`...`) si es muy larga — nunca compartiendo espacio con los campos de
  entrada, que antes se reducían a un par de caracteres cuando la ruta de una búsqueda
  anterior era larga (corregido).
- **Símbolo del sistema aquí** (clic derecho, y en Comandos): abre una terminal real ya
  posicionada en la carpeta **sobre la que se hizo clic derecho** (o la del panel activo,
  desde el menú Comandos), sin tener que escribir `cd`. En Windows hay una segunda opción,
  **"...(administrador)"**, que la abre elevada (UAC) para tareas que lo requieran; en
  macOS/Linux el equivalente eleva con `sudo` dentro de la misma terminal. La variante
  administrador estaba aterrizando siempre en `C:\Windows\System32` en vez de la carpeta
  elegida — un límite conocido de Windows (el proceso elevado se lanza por un camino
  distinto que ignora el directorio de trabajo pedido) — corregido haciendo que la propia
  consola haga `cd /d` a la carpeta correcta como primera acción, en vez de depender de
  cómo Windows la lanzó.
- **Rutas de red / UNC**: la línea de comandos también sirve de barra de direcciones —
  escribir `cd \\servidor\recurso` (o `\\servidor\recurso` directamente, o una ruta con
  letra de unidad como `D:\datos`) navega el panel activo ahí en vez de intentar
  ejecutarlo como comando; un texto que no sea una ruta reconocible (p. ej. `dir` o
  `git status`) se sigue mandando a la terminal, sin cambiar el comportamiento anterior.
  Una unidad de red ya conectada aparece igual que cualquier otra en la barra de unidades
  y en "Todo el equipo" de la búsqueda. **Comandos → "Abrir ruta de red..."** hace lo
  mismo desde un diálogo, para quien no sepa que se puede escribir la ruta directamente en
  la línea de comandos. Conectar/desconectar una unidad de red con letra propia (el
  equivalente a "Conectar a unidad de red" del Explorador) se deja al propio sistema
  operativo en vez de reimplementarlo aquí — una vez conectada por Windows, aparece sola
  en RayoCommander sin nada que configurar de este lado.
- **Ventanas de diálogo de tamaño fijo**: los diálogos simples (Buscar, Propiedades,
  Marcadores, Menú de usuario, Renombrado múltiple, NCD, Opciones, Ayuda...) tienen tamaño
  fijo y ningún campo/combo cambia de tamaño por contenido dinámico — cualquier texto
  potencialmente largo (una ruta, un estado de búsqueda) va en su propia línea con recorte
  (`...` + tooltip con el texto completo) en vez de compartir fila con un campo de
  entrada. El Editor, el Visor y Espacio en disco siguen siendo redimensionables a
  propósito (edición/lectura de archivos grandes, mapa de disco), pero tampoco tienen ese
  problema: sus etiquetas dinámicas ya usaban su propia fila con prioridad de espacio.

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
- **Renombrado múltiple (Ctrl+M) → misma brecha, encontrada y corregida en esta revisión**:
  a diferencia de Propiedades, el resultado de "Buscar/Reemplazar" no se validaba antes de
  renombrar — un texto de reemplazo con `/` o `../` podía convertir un renombrado por lotes
  en un mover-oculto (o uno que escapa la carpeta actual) exactamente igual que el caso ya
  cubierto en Propiedades, pero sin esa protección. Corregido con la misma regla (rechaza
  `/` y `\` en el nombre resultante, marcado en rojo en la vista previa antes de aplicar
  nada); es el hallazgo concreto de esta revisión de seguridad, no solo teoría.
- **Línea de comandos / F12 Menú de usuario**: ejecutan lo que el usuario escribe a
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
- **Espacio en disco → Eliminar...**: reutiliza exactamente la misma protección que F8
  (un archivo de sistema protegido de Windows se rechaza antes de intentar nada) y el
  mismo `QFile::moveToTrash` (no hay borrado permanente nuevo en esta función).
- **Ctrl+Z Deshacer**: no abre ninguna superficie nueva — deshacer una copia reutiliza el
  mismo `QFile::moveToTrash` de F8 (nunca borra permanentemente), y deshacer un
  movimiento/renombrado son las mismas llamadas `QFile::rename`/`QFile::copy` que F6 y
  Renombrar ya usan, solo en sentido inverso. Deliberadamente no cubre F8 Borrar: como esa
  papelera ya es la del propio sistema operativo, "deshacerla" de forma confiable
  necesitaría API internas de shell no documentadas y dependientes de la versión de
  Windows/macOS/Linux — se prefirió no construir sobre eso. Cubierto por
  `tests/operations/UndoManagerTest.cpp` y por aserciones nuevas en `CopyJobTest.cpp`
  que verifican que el registro (origen, destino real) es correcto incluso cuando
  `Rename-on-conflict` cambia el nombre de destino, o cuando `Skip` no llega a escribir
  nada (para que deshacer no intente tocar un archivo que nunca se tocó).
- **Símbolo del sistema aquí (administrador)**: solo se activa con una acción explícita
  del usuario (clic en ese ítem del menú) y pasa por el propio diálogo de UAC de Windows
  (o `sudo` interactivo en macOS/Linux) — la app nunca eleva privilegios por sí sola ni
  guarda/reutiliza la contraseña.
- **Navegación por ruta en la línea de comandos**: interceptar `cd <ruta>` o una ruta UNC
  tecleada solo hace una comprobación de existencia (`QFileInfo::exists()/isDir()`) y
  navega el panel — no ejecuta nada nuevo; cualquier otro texto sigue yendo, sin cambios,
  a la terminal real del sistema como ya hacía antes.
- QZipReader/QZipWriter son API *privada* de QtGui (no pública/estable entre versiones
  de Qt) — se aceptó ese trade-off para no sumar una librería externa nueva solo para
  ZIP; ver el comentario en `src/ui/ZipOperations.h`.

### Opciones de red

- **Navegar a una ruta UNC** (`\\servidor\recurso`, ya sea escrita a mano o pegada) hace
  que Windows intente autenticarse contra ese servidor automáticamente — esto es
  comportamiento del propio Windows (idéntico a escribirla en el Explorador), no algo que
  RayoCommander agregue o pueda evitar. El riesgo real y conocido es que un atacante
  induzca a pegar/escribir una ruta hacia un servidor SMB bajo su control para capturar el
  intento de autenticación NTLM ("UNC/NTLM relay") — la mitigación vive a nivel de
  Windows/red (firma SMB, restringir NTLM, no a nivel de esta app), igual que para
  cualquier otro programa consciente de rutas.
- **Búsqueda "Todo el equipo"** solo recorre unidades que `QStorageInfo` ya reporta como
  montadas y listas (`isReady()`) — esto incluye una unidad de red ya conectada con letra
  de unidad, pero nunca intenta descubrir ni conectarse a recursos nuevos por su cuenta.
  Una unidad de red lenta o que se desconecta a mitad de la búsqueda puede hacer que tarde
  más de lo esperado; el botón "Detener" sigue disponible en todo momento.
- **Símbolo del sistema aquí (administrador)**: verificado en vivo durante esta revisión
  que el propio diálogo de Control de Cuentas de Usuario (UAC) de Windows aparece en el
  *escritorio seguro* — una superficie aislada del sistema operativo que ignora por
  diseño la entrada de teclado/mouse sintética de cualquier proceso, incluido este mismo
  agente de IA controlando el equipo. No hay (ni puede haber, por diseño de Windows) forma
  de que la app, ni nada que la controle, apruebe esa elevación por sí sola.
- **Nada de esto agregado en esta fase envía datos fuera del equipo**: la búsqueda, el
  mapa de espacio en disco y el símbolo del sistema son puramente locales; la única
  conexión de red que cualquiera de ellos puede iniciar es la que el propio Windows hace
  al resolver una ruta UNC que el usuario tecleó a propósito.

## Colores por tipo de archivo

Estilo Total Commander: ejecutables (rojo), comprimidos (naranja), imágenes (magenta),
audio/video (celeste) y código (verde) se colorean por extensión; el brillo se adapta al
fondo del tema.

## Vista rápida (Ctrl+Q)

Como en Total Commander: reemplaza el panel inactivo por una previsualización del archivo
bajo el cursor del panel activo (imagen, texto hasta 64 KB, resumen para carpetas/binarios).
Se actualiza al mover el cursor; Ctrl+Q de nuevo restaura los dos paneles.

## Sincronizar directorios

Menú Comandos → *Sincronizar directorios...* (Ctrl+Shift+S): compara recursivamente las carpetas de ambos
paneles (en segundo plano, sin seguir enlaces simbólicos), lista las diferencias (solo en un
lado / más nuevo) con filtros, y copia en la dirección de la flecha (→ / ←) con "gana el más
nuevo". **Nunca borra nada**: lo que solo existe de un lado se copia al otro. Los conflictos
(archivo vs. carpeta, o mismo sello de tiempo con distinto tamaño) se muestran pero no se tocan.

## Vistas del panel (Ctrl+F1 / F2 / F3 / F4)

Por panel (se recuerda al reiniciar): **Breve** (Ctrl+F1: solo nombres, repartidos en varias columnas
como la vista breve de Total Commander, con desplazamiento horizontal), **Media** (Ctrl+F2: nombre, tamaño,
fecha), **Completa** (Ctrl+F3: además extensión y atributos) y **Miniaturas** (Ctrl+F4). Las vistas
comparten modelo y cursor, así que cambiar de una a otra no pierde la posición ni lo marcado; las flechas
Izquierda/Derecha cambian de columna en Breve.

## Arrastrar y soltar

Arrastra archivos desde un panel al otro, a una carpeta concreta (se resalta), al Explorador o a otra
aplicación, y suelta archivos de fuera sobre un panel. Como en el Explorador: **Ctrl** copia, **Mayús**
mueve y, sin teclas, mueve dentro del mismo disco y copia entre discos. Lo soltado pasa por la misma cola
que F5/F6 (ventana "Ya existe", comprobación de espacio, protecciones, deshacer). Arrastrar una fila
arrastra todo lo marcado si esa fila está marcada; el recuadro de selección empieza en el área vacía.

## Navegar dentro de un archivo comprimido

(ZIP, y también 7z, tar, tar.gz/tgz, tar.bz2, tar.xz y rar — lectura.)

Enter / doble clic sobre un `.zip` lo abre como una carpeta más: se extrae a una carpeta
temporal propia (con la protección Zip-Slip de siempre), el encabezado del panel muestra
`[ZIP] archivo.zip > ruta`, y `..` en su raíz vuelve a la carpeta que contiene el archivo.
F5/F6 desde ahí sacan archivos del ZIP. Es una **copia de solo lectura**: los cambios hechos
dentro no se guardan en el archivo. Los formatos que no son ZIP se extraen con el `tar` (bsdtar)
que trae Windows 10/11 — sin dependencias nuevas; rechaza rutas absolutas y `..`, y tras extraer
se eliminan los enlaces simbólicos/junctions que el archivo traiga. Las copias temporales se borran al cerrar la aplicación.

## Copiar desde/hacia un servidor (Ctrl+Shift+F)

Menú Comandos → *Copiar desde/hacia servidor FTP/SFTP...*: copia **archivos** entre la carpeta
del panel activo y un servidor (no es un panel remoto). **FTP** y **FTPS** (TLS explícito, no
cae a texto plano) usan el `curl` que trae Windows; **SFTP** usa el `scp` de OpenSSH, solo con
**clave SSH/agente** (sin contraseña: no hay forma segura de pasarla a `scp`). FTP/FTPS permiten
"Listar carpeta remota" y elegir varios archivos. Descargar o subir; los archivos se descargan a
un `.rcpart` que se renombra al terminar (nunca queda un archivo truncado), y las carpetas se
omiten. La contraseña no se guarda y se entrega a `curl` por stdin, no por la línea de comandos;
servidor/usuario/ruta se validan y escapan (hay pruebas) para que nada se pueda colar como opción
o directiva. No se agrega ninguna biblioteca de red.

## Enviar a otro equipo (tipo AirDrop, por la red local)

Menú Comandos → *Enviar a otro equipo...* y *Recibir archivos de otros equipos*. Pasa archivos y
carpetas entre dos RayoCommander de la **misma red**, sin internet ni cuentas.

- **Recibir está apagado por defecto**: hasta que lo actives, la aplicación no escucha nada en la red.
  Mientras está activo envía una baliza UDP (puerto 47021: id, nombre y puerto TCP, nada más) para
  que otros equipos te vean; la carpeta de destino se elige en *Carpeta de recepción...*.
- **Emparejamiento la primera vez**: el receptor muestra un código de un solo uso (8 símbolos, ~39
  bits, sin caracteres ambiguos) que se escribe en el emisor. De ahí sale un secreto de pareja que
  se guarda en ambos y evita pedir código después. Un código erróneo no empareja nada.
- **Siempre confirmas**: el receptor ve quién envía, cuántos archivos y cuánto ocupan; hasta que
  acepta no se escribe nada. Nada se sobrescribe (si existe, se guarda como `nombre (2)`), se
  comprueba el espacio libre y se rechazan rutas inseguras (`..`, absolutas, nombres de dispositivo
  de Windows, enlaces simbólicos). Máximo 20 000 archivos por envío.
- **Seguridad, con sus límites**: cada trama lleva una firma HMAC-SHA256 con numeración (nadie puede
  alterar, inyectar, repetir ni reordenar), pero **el contenido no va cifrado** (Qt no trae AES ni
  genera certificados TLS; el transporte queda aislado en `src/share/ShareChannel` para poder añadir
  TLS más adelante). Quien capture el emparejamiento podría probar códigos sin conexión: empareja
  solo en redes de confianza. Los secretos se guardan en la configuración del usuario, sin cifrar.
- Código en `src/share/` (cripto, canal, descubrimiento, emisor, receptor) con pruebas de extremo a
  extremo por loopback en `tests/share/`; la interfaz está en `ShareService` y `SendToDeviceDialog`.

## Archivo que ya existe (F5 / F6)

Por defecto ("Preguntar" en Opciones), si al copiar o mover algo ya existe en el destino aparece
la ventana **Ya existe**: una tabla con el archivo nuevo y el existente lado a lado (tamaño, fecha
y qué es más reciente, también dentro de carpetas) y una elección para toda la operación:
*Sobrescribir todos*, *Solo si es más nuevo*, *Mantener ambos* (preseleccionado: no pierde nada) u
*Omitir todos*; *Cancelar* no toca nada. Con **Mover**, el origen se elimina de lo que se copia
(sobrescrito o renombrado); lo omitido se queda donde está. Copiar/mover un elemento a la carpeta
donde ya está se ignora (con sobrescritura, truncaría el propio archivo). En Opciones puedes fijar
una política sin preguntar.

## Barra de marcadores, pestañas y espacio en disco

- **Marcadores a un clic**: una segunda barra bajo la de herramientas con un botón por carpeta
  favorita (clic = ir en el panel activo; clic derecho = otro panel / pestaña nueva / quitar).
  *＋ Agregar* guarda la carpeta actual; *⚙ Administrar* abre Ctrl+D. Se oculta desde Opciones.
- **Pestañas**: hasta **10 por panel**; clic derecho en una pestaña: duplicar, abrir la carpeta en el
  otro panel, cerrar, cerrar las demás, copiar ruta.
- **Barra de capacidad del disco** (la verde/amarilla/roja junto a la unidad): un clic abre *Espacio
  en disco*.
- **Transferencias**: al terminar, el botón dice *Quitar de la lista* (solo borra la fila del
  historial, no toca archivos) y hay un botón *Limpiar completadas*.

## Más comodidades

- **Deshacer (Ctrl+Z)** cubre copiar, mover, renombrar, crear carpeta y **borrar** (restaura desde
  la Papelera de Windows con el verbo "Restaurar" del propio Shell).
- **Mover en el mismo disco = renombrar**: instantáneo, sin importar el tamaño; entre discos copia y
  borra como antes. Se puede deshacer.
- **Espacio insuficiente**: antes de copiar/mover se comprueba el destino; si no cabe, no se copia
  nada y la fila de transferencias explica por qué.
- **Copiar ruta completa** (Ctrl+Shift+C / menú contextual) y **copiar nombre**.
- **Búsqueda instantánea** (Alt+F7 → *Índice instantáneo*): índice en memoria de los nombres de los
  discos locales (≈1,8 millones de entradas en ~0,1 s, resultados mientras escribes; admite `*`, `?` y
  varios términos con `;`). Es una instantánea guardada en disco: *Reconstruir índice* incluye archivos
  nuevos (no usa el diario NTFS, así que no requiere administrador). Los resultados borrados se filtran.
- **Restaurar sesión**: al iniciar vuelven las pestañas, la activa y el tamaño de la ventana
  (desactivable en Opciones).
- **Vista de miniaturas** (Ctrl+F4): filas altas con miniatura real de las imágenes (se cargan en
  segundo plano y se cachean) o icono grande.
- **Atrás/Adelante con historial**: la flechita junto a los botones lista las carpetas visitadas y
  salta varias de una vez.

## Errores en lenguaje claro

Los errores del sistema se traducen a un mensaje que dice qué pasó y qué hacer, p. ej. *"El archivo está
en uso por otro programa. Ciérralo e inténtalo de nuevo."*, *"No hay espacio suficiente en el disco de
destino"*, *"La ruta es demasiado larga (más de 260 caracteres)"*, *"Acceso denegado: ... ejecuta la
acción como administrador"*, archivos solo-en-la-nube de OneDrive, unidades de red caídas, antivirus,
disco protegido contra escritura... Al fallar una operación se repite la apertura con `CreateFile` para
leer el código exacto de Windows (en Linux/macOS, `errno`); solo ocurre en el camino de error. Cubre
copiar/mover, renombrar, crear carpeta, borrar, abrir, dividir/unir (que además ya no produce un
archivo truncado en silencio) y FTP/FTPS/SFTP (códigos de `curl` y mensajes de `scp`). Los avisos y
errores internos van a `%APPDATA%\RayoCommander\RayoCommanderayocommander.log`.

## Selección como en Windows y protección contra errores humanos

- **Selección**: clic = empieza de nuevo; **Ctrl+clic** añade/quita un archivo; **Mayús+clic** (y
  Mayús+flechas/RePág/Inicio/Fin) marca la serie desde el ancla; **Ctrl+A** marca todo; **Esc**
  deselecciona; arrastrar dibuja un recuadro. Los marcados se ven en ámbar con negrita (visible en
  tema claro, oscuro y clásico). Tras copiar/mover, el panel de origen se deselecciona solo, y al
  cambiar de carpeta la selección se borra.
- **Antes de actuar**: el borrado lista los nombres que van a la papelera (y avisa, con "No" por
  defecto, dentro de carpetas del sistema); no se puede borrar/mover/renombrar una unidad completa,
  `C:\Windows`, `Program Files`, `Users` ni tu carpeta de usuario; no se puede copiar/mover una carpeta
  dentro de sí misma; los nombres se validan (caracteres prohibidos, `CON`/`NUL`..., punto o espacio
  final, 255 caracteres); cambiar solo mayúsculas ("a.txt" → "A.txt") ya no da "ya existe"; copiar,
  borrar o crear dentro de un archivo comprimido abierto (copia de solo lectura) se rechaza avisando.
- **Fluidez**: una sola vigilancia de unidades en segundo plano (antes cada pestaña consultaba los
  discos en el hilo de la interfaz cada 2 s) y los iconos del Shell se cargan sin bloquear la ventana.
  Si algo bloquea la interfaz más de 250 ms queda una línea `[LAG]` en `rayocommander.log`.

## Escribir para ir a un archivo y refrescar

- **Escribir para buscar en la lista**: con el foco en un panel, teclear letras mueve el cursor al primer
  elemento (carpetas incluidas) cuyo nombre empieza así: `a` salta al primero, `ab` afina, repetir la
  misma letra recorre los que empiezan por ella. El texto se reinicia tras un segundo sin teclear y la
  barra de estado muestra "Ir a: ...". Las combinaciones con Ctrl/Alt siguen siendo atajos.
- **Refrescar** (botón de la barra, **Ctrl+R**; **Ctrl+Shift+R** refresca ambos paneles): vuelve a leer la
  carpeta *sin perder el cursor ni lo marcado*, descarta los iconos y miniaturas en caché y vuelve a
  consultar el espacio libre. Lo mismo ocurre en los refrescos automáticos al cambiar algo fuera de la app.
  Al subir de carpeta el cursor cae sobre la carpeta de la que vienes.
- El índice de búsqueda instantánea ya no se carga al arrancar (ocupaba ~400 MB): se carga la primera vez
  que se usa, y un fallo de memoria al cargarlo ya no cierra la aplicación.

## Uso de memoria

Medido en la versión Release (Windows): ~17 MB privados / ~50 MB de memoria de trabajo en uso normal,
sin crecer al recorrer carpetas de miles de archivos; ~2 MB cuando la ventana está minimizada (se
devuelven las páginas inactivas al sistema).

- **Búsqueda instantánea**: el índice de ~1,8 millones de entradas pasó de ~410 MB a ~80-97 MB (nombres
  en una sola cadena UTF-8, carpetas guardadas una vez y rutas reconstruidas al vuelo, búsqueda directa
  sobre esa memoria). Solo se carga al usarla (≈1,5 s desde disco), se libera sola tras 2 minutos sin
  uso (~2 MB residuales) y el pico de carga/guardado es menor. Las consultas amplias (2000 resultados)
  bajaron de ~650 ms a ~100-170 ms (los `stat` de los resultados se reparten entre varios hilos).
  Prueba oculta: `rc_tests "[bench]"` indexa los discos locales y mide memoria y tiempos.
- **Espacio en disco**: el árbol ya no guarda una ruta completa por nodo ni un nodo por cada archivo
  pequeño (< 256 KB se agrupan en "(N archivos pequeños)" por carpeta; los totales siguen siendo exactos).
  Una unidad completa deja de costar cientos de MB.
- **Paneles**: las carpetas enormes se ordenan y reciben el ".." sobre el propio vector recién leído
  (antes se copiaba dos veces); la caché de miniaturas está limitada a ~16 MB y la vista rápida decodifica
  las imágenes grandes ya reducidas.
- **Selector de unidad**: ahora sigue la ubicación real del panel (mostraba C: estando en D:).

## Inglés, atajos, 7z/tar.gz y actualizaciones

- **Inglés completo**: *Opciones → Configuración → Idioma*. El catálogo `translations/rayocommander_en.ts`
  (≈770 textos) está al 100 % y una prueba falla si queda algo sin traducir; la ayuda (F1) también cambia
  de idioma. Al añadir textos: `scripts\update_translations.cmd` y traducir lo nuevo.
- **Atajos personalizables** (*Opciones → Atajos de teclado…*): cambia la tecla de cada comando de la paleta;
  no deja guardar teclas repetidas ni letras sueltas (chocarían con la escritura rápida). Se guardan por
  la tecla original, así que no se rompen al añadir comandos nuevos.
- **Comprimir a 7z / tar.gz** (menú Archivos y clic derecho) con el `tar` de Windows; si falla no deja un
  archivo a medias.
- **Buscar duplicados** (*Comandos*): archivos con el mismo contenido en una carpeta y sus subcarpetas
  (tamaño → inicio → SHA-256, así casi nada se lee completo). Marca todas menos la más antigua y envía a la
  Papelera; nunca deja marcar todas las copias de un grupo.
- **Reintentar** en la ventana Transferencias: si una copia dejó archivos omitidos o fallidos, repite la
  operación con otra opción (solo si es más nuevo, conservar ambos o sobrescribir todos).
- **Verificar copia**: botón en una copia terminada; compara byte a byte cada archivo con su original.
- **Carpetas vacías** (*Comandos*): las carpetas sin ningún archivo (también las que solo tienen carpetas
  vacías), a la Papelera; se comprueba de nuevo justo antes de borrar cada una.
- **Filtro rápido** (Ctrl+F) por nombre, con `*` y `?`; lo oculto no se puede marcar, así que nada se opera por error.
- **Renombrado múltiple con etiquetas MP3**: plantilla como `[Pista] - [Artista] - [Título]` (ID3v1, v2.2, v2.3 y v2.4).
- **Barra de herramientas personalizable** (*Opciones → Botones de la barra de herramientas…*).
- **Barra de herramientas** con iconos propios (dibujados en el programa con trazos vectoriales, sin imágenes de
  terceros; siguen los colores del tema): ver, editar, copiar, mover, deshacer, vista rápida, sincronizar, ZIP,
  servidor y transferencias. Los menús están ordenados en **Archivos / Panel / Comandos / Opciones / Ayuda**,
  con iconos, y se vuelven a construir al cambiar de idioma (sin reiniciar).
- **Servidor FTP de prueba** local: `scripts\start_test_ftp.cmd` (solo 127.0.0.1:2121, usuario `test`,
  contraseña `test1234`) para probar *Copiar desde/hacia servidor* sin internet.
- **Buscar actualizaciones** (*Ayuda*): consulta manualmente a GitHub (solo `https://api.github.com`, con el
  `curl` de Windows) y, si hay versión nueva, ofrece abrir la página de descargas. No descarga ni instala nada.

## Instalador de Windows

`RayoCommander-Setup.exe`: instalador por usuario (sin privilegios de administrador),
autocontenido — no requiere Qt ni el runtime de Visual C++ instalados aparte. Ver
[docs/packaging.md](docs/packaging.md) para generarlo.

## Pendiente (fases posteriores)

Instaladores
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

## Ayuda

F1 dentro de la aplicación (un tema por función, con ejemplos) y cada diálogo tiene un botón «?». La misma guía está en [docs/guia.html](docs/guia.html), generada con `RayoCommander --export-guide docs/guia.html`.

## Créditos

**Autor y dirección del proyecto:** Fernando Erazo ([@xev777](https://github.com/xev777)).
**Desarrollo asistido por IA:** Claude (Anthropic). Aparecen en *Ayuda → Acerca de*, en la pantalla de
bienvenida, en las propiedades del `.exe` y en el instalador. Software de terceros: Qt, curl, libarchive
(bsdtar), OpenSSH, Catch2 y la fuente Px437 IBM VGA (VileR / int10h.org, CC BY-SA 4.0).

## Licencia

[GPLv3](LICENSE).

## Teclas como el Explorador, barra con texto, columnas, renombrado inteligente
- **F2** renombra (con varios marcados abre el renombrado múltiple); **F12** es ahora el Menú de usuario (antes F2); **F11** pantalla completa; **Alt+Arriba** sube; **Ctrl+Mayús+N** crea carpeta; **Ctrl+L** salta a directorio; **Ctrl+E** busca. Todo se puede cambiar en Opciones → Atajos.
- Opciones → *Botones con texto e iconos*: la barra muestra un texto corto bajo cada icono (o solo iconos).
- Todas las columnas del panel se ensanchan/estrechan arrastrando su divisor (doble clic = ajustar al contenido); «Nombre» ocupa el espacio libre hasta que lo arrastras.
- Renombrado múltiple: regex, limpiar nombres, quitar acentos, mayúsculas/minúsculas, fecha de modificación, aviso de nombres repetidos. Ctrl+Z guarda las últimas 100 acciones (un lote = una acción).
