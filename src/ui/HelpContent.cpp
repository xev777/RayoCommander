// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/HelpContent.h"

#include <QCoreApplication>

namespace rc::ui {

namespace {

// Each topic: what it is, what it is for, how it works, an example, and the limits (for experts).
// Keep this file as the ONLY source of help text: the F1 window, the "?" buttons and the exported
// guide all read it. Update it whenever a feature is added or changed.
QList<HelpTopic> build() {
    QList<HelpTopic> t;
    // Texts are marked with QT_TRANSLATE_NOOP so lupdate extracts them; they are translated when the list is built.
    const auto add = [](QList<HelpTopic>& list, const char* id, const char* title, const char* summary, const char* html) {
        const auto tr = [](const char* s) { return QCoreApplication::translate("HelpContent", s); };
        list.append({QString::fromLatin1(id), tr(title), tr(summary), tr(html)});
    };

    add(t, "intro",
        QT_TRANSLATE_NOOP("HelpContent", "¿Qué es RayoCommander?"),
        QT_TRANSLATE_NOOP("HelpContent", "Administrador de archivos de dos paneles."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>RayoCommander</b> es un administrador de archivos de <b>dos paneles</b>, inspirado en Norton Commander\n"
            "y Total Commander. Cada panel muestra una carpeta; lo que marcas en uno se copia o mueve al otro con una sola\n"
            "tecla.</p>\n"
            "<p><b>¿Para qué sirve?</b> Copiar, mover, borrar, buscar, comparar y organizar archivos rápido y con el teclado,\n"
            "viendo origen y destino a la vez.</p>\n"
            "<p><b>¿Cómo se usa?</b> Muévete con las flechas, <b>Tab</b> cambia de panel, <b>Enter</b> entra a una carpeta,\n"
            "<b>F5</b> copia y <b>F6</b> mueve al panel contrario. Todo tiene también menú (<b>F9</b>) y se puede usar con\n"
            "el ratón.</p>\n"
            "<p><b>Ejemplo:</b> abre la carpeta «Fotos» en el panel izquierdo y «Copia» en el derecho, marca varias fotos con\n"
            "<b>Insert</b> (o Ctrl+clic) y pulsa <b>F5</b>.</p>\n"
            "<p><i>Técnico:</i> C++20/Qt 6, licencia GPLv3. Las operaciones largas corren en segundo plano y aparecen en la\n"
            "ventana «Transferencias»; nada bloquea la interfaz.</p>"));

    add(t, "keys",
        QT_TRANSLATE_NOOP("HelpContent", "Teclas y atajos"),
        QT_TRANSLATE_NOOP("HelpContent", "Todas las teclas en una tabla."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<h3>Teclas de función</h3>\n"
            "<table cellpadding=\"3\">\n"
            "<tr><td><b>F1</b></td><td>Ayuda (esta ventana)</td></tr>\n"
            "<tr><td><b>F2</b></td><td>Renombrar en el mismo lugar (como en el Explorador; con varios marcados abre el renombrado múltiple)</td></tr>\n"
            "<tr><td><b>F3</b> / <b>F4</b></td><td>Ver (texto/hex) / Editar</td></tr>\n"
            "<tr><td><b>F5</b> / <b>F6</b></td><td>Copiar / Mover al panel contrario</td></tr>\n"
            "<tr><td><b>Mayús+F6</b></td><td>Renombrar rápido</td></tr>\n"
            "<tr><td><b>F7</b></td><td>Crear carpeta</td></tr>\n"
            "<tr><td><b>F8</b> o <b>Supr</b></td><td>Borrar (a la papelera)</td></tr>\n"
            "<tr><td><b>F9</b> / <b>F10</b></td><td>Menú / Salir</td></tr>\n"
            "<tr><td><b>F11</b></td><td>Pantalla completa</td></tr>\n"
            "<tr><td><b>F12</b></td><td>Menú de usuario (tus comandos propios)</td></tr>\n"
            "<tr><td><b>Alt+Arriba</b></td><td>Subir a la carpeta padre</td></tr>\n"
            "<tr><td><b>Ctrl+Mayús+N</b></td><td>Crear carpeta</td></tr>\n"
            "<tr><td><b>Ctrl+L</b></td><td>Saltar a un directorio escribiendo su nombre</td></tr>\n"
            "<tr><td><b>Ctrl+E</b></td><td>Buscar archivos</td></tr>\n"
            "</table>\n"
            "<h3>Moverse y marcar</h3>\n"
            "<table cellpadding=\"3\">\n"
            "<tr><td><b>Tab</b></td><td>Cambiar de panel</td></tr>\n"
            "<tr><td><b>Flechas, Inicio, Fin, RePág, AvPág</b></td><td>Mover el cursor</td></tr>\n"
            "<tr><td><b>Enter</b> / <b>Retroceso</b></td><td>Entrar a la carpeta / subir un nivel</td></tr>\n"
            "<tr><td><b>Insert</b> o <b>Espacio</b></td><td>Marcar o desmarcar el archivo actual</td></tr>\n"
            "<tr><td><b>Ctrl+A</b></td><td>Marcar todo</td></tr>\n"
            "<tr><td><b>Ctrl+clic / Mayús+clic</b></td><td>Marcar sueltos / marcar un rango (como en Windows)</td></tr>\n"
            "<tr><td><b>Letras</b></td><td>Escribir el inicio de un nombre salta a ese archivo</td></tr>\n"
            "<tr><td><b>Alt+←</b> / <b>Alt+→</b></td><td>Atrás / adelante en el historial</td></tr>\n"
            "<tr><td><b>Alt+F1</b> / <b>Alt+F2</b></td><td>Cambiar el disco del panel izquierdo / derecho</td></tr>\n"
            "<tr><td><b>Esc</b></td><td>Cancelar</td></tr>\n"
            "</table>\n"
            "<h3>Otros</h3>\n"
            "<table cellpadding=\"3\">\n"
            "<tr><td><b>Alt+F7</b></td><td>Buscar archivos</td></tr>\n"
            "<tr><td><b>Ctrl+F</b></td><td>Filtrar el panel por nombre (Esc lo quita)</td></tr>\n"
            "<tr><td><b>Ctrl+Q</b></td><td>Vista rápida en el otro panel</td></tr>\n"
            "<tr><td><b>Ctrl+Mayús+S</b></td><td>Sincronizar directorios</td></tr>\n"
            "<tr><td><b>Ctrl+Mayús+F</b></td><td>Copiar desde/hacia un servidor</td></tr>\n"
            "<tr><td><b>Ctrl+F1 … Ctrl+F4</b></td><td>Vista Breve / Media / Completa / Miniaturas</td></tr>\n"
            "<tr><td><b>Ctrl+T / Ctrl+W / Ctrl+Tab</b></td><td>Nueva pestaña / cerrar / siguiente</td></tr>\n"
            "<tr><td><b>Ctrl+D</b></td><td>Marcadores</td></tr>\n"
            "<tr><td><b>Ctrl+M</b></td><td>Renombrado múltiple</td></tr>\n"
            "<tr><td><b>Ctrl+Z</b></td><td>Deshacer (último borrado o movimiento)</td></tr>\n"
            "<tr><td><b>Ctrl+Y</b> / <b>Ctrl+Mayús+Z</b></td><td>Rehacer un renombrado o movimiento que deshiciste</td></tr>\n"
            "<tr><td><b>Ctrl+C / Ctrl+X / Ctrl+V</b></td><td>Copiar / cortar / pegar (también desde el Explorador)</td></tr>\n"
            "<tr><td><b>Ctrl+Mayús+C</b></td><td>Copiar la ruta al portapapeles</td></tr>\n"
            "<tr><td><b>Ctrl+R</b> / <b>Ctrl+Mayús+R</b></td><td>Refrescar el panel / los dos</td></tr>\n"
            "<tr><td><b>Alt+Enter</b></td><td>Propiedades</td></tr>\n"
            "<tr><td><b>Ctrl+`</b></td><td>Mostrar/ocultar la terminal</td></tr>\n"
            "<tr><td><b>Ctrl++</b> / <b>Ctrl+-</b> / <b>Ctrl+0</b></td><td>Letra de los paneles más grande / más pequeña / original (también Ctrl+rueda del ratón); se recuerda al cerrar</td></tr>\n"
            "</table>\n"
            "<h3>En el editor (F4)</h3>\n"
            "<table cellpadding=\"3\">\n"
            "<tr><td><b>Ctrl+S</b></td><td>Guardar</td></tr>\n"
            "<tr><td><b>Ctrl+F</b> / <b>Ctrl+H</b></td><td>Buscar / buscar y reemplazar</td></tr>\n"
            "<tr><td><b>Ctrl+G</b></td><td>Ir a la línea</td></tr>\n"
            "<tr><td><b>F3</b></td><td>Buscar siguiente</td></tr>\n"
            "</table>"));

    add(t, "panels",
        QT_TRANSLATE_NOOP("HelpContent", "Paneles, pestañas y discos"),
        QT_TRANSLATE_NOOP("HelpContent", "Dos paneles con pestañas, historial y barra de discos."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Qué hace:</b> cada lado tiene hasta <b>10 pestañas</b>, cada una con su carpeta, su historial y su vista.</p>\n"
            "<ul>\n"
            "<li><b>Pestañas:</b> Ctrl+T abre una, Ctrl+W la cierra. Clic derecho en una pestaña: duplicar, cerrar, cerrar las demás.</li>\n"
            "<li><b>Barra de discos:</b> un botón por unidad; la unidad del panel activo aparece resaltada. Debajo, una\n"
            "barra muestra el espacio usado; <b>haz clic en ella</b> para ver qué ocupa el espacio (tema «Espacio en disco»).</li>\n"
            "<li><b>Historial:</b> Alt+← y Alt+→ van atrás y adelante; el botón de la flecha despliega la lista de carpetas visitadas.</li>\n"
            "<li><b>Marcadores:</b> Ctrl+D guarda o abre carpetas favoritas; los marcadores también están en una barra de botones.</li>\n"
            "<li><b>Sesión:</b> al cerrar, la aplicación recuerda tus pestañas y la ventana, y las restaura al abrir\n"
            "(se puede desactivar en Configuración).</li>\n"
            "<li><b>Filtro rápido:</b> Ctrl+F abre una casilla sobre el panel; al escribir solo quedan los nombres que la contienen (<code>*</code> y <code>?</code> sirven de comodín). Lo oculto no se puede marcar, así que nada se copia ni se borra por error. Esc lo quita; también se quita solo al cambiar de carpeta.</li>\n"
            "<li><b>Barra de herramientas:</b> botones para lo de todos los días: atrás/adelante, subir, refrescar, ver (F3), editar (F4), copiar (F5), mover (F6), deshacer, crear carpeta, borrar, buscar, marcadores, espacio en disco, terminal, vista rápida (Q), sincronizar (⇄), comprimir a ZIP, copiar a un servidor (FTP), transferencias (⇅) y configuración. Pasa el ratón por encima para ver qué hace cada uno.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> con «Descargas» en una pestaña y «Proyectos» en otra, cambia con Ctrl+Tab sin perder tu sitio.</p>"));

    add(t, "select",
        QT_TRANSLATE_NOOP("HelpContent", "Marcar archivos"),
        QT_TRANSLATE_NOOP("HelpContent", "Elegir varios archivos para copiar, mover o borrar."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Para qué sirve:</b> las operaciones (F5, F6, F8…) actúan sobre lo <b>marcado</b>; si no hay nada marcado, sobre el\n"
            "archivo donde está el cursor.</p>\n"
            "<ul>\n"
            "<li><b>Insert / Espacio:</b> marca o desmarca el actual y baja una fila.</li>\n"
            "<li><b>Ctrl+clic:</b> añade o quita un archivo sin tocar los demás. <b>Mayús+clic:</b> marca desde el último que pulsaste hasta este.</li>\n"
            "<li><b>Ctrl+A:</b> marca todo. Arrastrar un rectángulo desde un espacio vacío también marca.</li>\n"
            "<li>Lo marcado se ve con fondo ámbar y barra de color. Se <b>desmarca solo</b> al cambiar de carpeta y al terminar una copia o un movimiento.</li>\n"
            "<li><b>Escribir letras</b> (por ejemplo «inf») salta al primer archivo que empieza así; la pausa de 1 segundo reinicia la búsqueda.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> pulsa «f», salta a «fotos»; Mayús+clic en otra fila marca todo el tramo; F5 los copia.</p>"));

    add(t, "copy",
        QT_TRANSLATE_NOOP("HelpContent", "Copiar, mover y borrar"),
        QT_TRANSLATE_NOOP("HelpContent", "F5, F6 y F8, con avisos para no perder datos."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Copiar (F5)</b> y <b>Mover (F6)</b> llevan lo marcado a la carpeta del <b>otro panel</b>. Mover en el mismo\n"
            "disco es instantáneo (solo cambia de sitio). Las copias grandes van a la ventana <b>Transferencias</b>, donde\n"
            "puedes pausar, cancelar o quitar filas.</p>\n"
            "<ul>\n"
            "<li><b>Si el nombre ya existe</b> aparece la ventana «Ya existe»: compara tamaño y fecha de cada pareja y deja elegir\n"
            "<i>Omitir</i>, <i>Reemplazar</i>, <i>Conservar ambos</i> (renombra) o <i>Reemplazar solo si es más nuevo</i>, para todos a la vez.</li>\n"
            "<li><b>Espacio libre:</b> antes de copiar se comprueba que el destino tenga sitio; si no, se avisa antes de empezar.</li>\n"
            "<li><b>Borrar (F8 / Supr)</b> manda a la <b>Papelera</b> y pide confirmación mostrando los nombres. <b>Ctrl+Z</b> lo restaura.</li>\n"
            "<li><b>Protecciones:</b> no deja copiar una carpeta dentro de sí misma, ni borrar «..», ni tocar carpetas del sistema; avisa de nombres no válidos.</li>\n"
            "<li><b>Arrastrar y soltar:</b> arrastra archivos entre paneles, al Explorador u otras aplicaciones. Ctrl copia, Mayús mueve; sin tecla, copia entre discos y mueve en el mismo disco.</li>\n"
            "<li><b>Errores:</b> si algo falla (archivo en uso, sin permiso, disco lleno…) se explica en lenguaje claro y qué hacer.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> mueves «Informe.docx» a una carpeta que ya tiene uno igual: en «Ya existe» ves cuál es más nuevo y eliges.</p>"));

    add(t, "search",
        QT_TRANSLATE_NOOP("HelpContent", "Buscar archivos (Alt+F7)"),
        QT_TRANSLATE_NOOP("HelpContent", "Búsqueda por nombre y contenido, con índice instantáneo."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Para qué sirve:</b> encontrar archivos por nombre (con comodín <code>*</code> y <code>?</code>) o por el texto que contienen.</p>\n"
            "<ul>\n"
            "<li><b>Buscar en:</b> «Carpeta actual», «Todo el equipo» (recorre todas las unidades listas, incluidos USB) o\n"
            "«<b>Índice instantáneo</b>» (todos los discos locales, por nombre).</li>\n"
            "<li><b>Nombre:</b> admite varios patrones separados por «;», por ejemplo <code>*.txt; foto_*.jpg</code>. <b>Contiene texto:</b> es opcional.</li>\n"
            "<li><b>Índice instantáneo:</b> una lista de todos los archivos de tus discos guardada en tu equipo. La primera vez se construye\n"
            "(unos minutos en segundo plano); luego una búsqueda tarda décimas de segundo. Se descarga de memoria tras 2 minutos sin uso.</li>\n"
            "<li><b>Abrir ubicación</b> lleva el panel a la carpeta del resultado. <b>Reconstruir índice</b> vuelve a recorrer los discos para incluir archivos nuevos o movidos.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> escribe <code>*.pdf</code> con «Índice instantáneo» y verás al instante todos tus PDF.</p>\n"
            "<p><i>Técnico:</i> el índice es UTF-8 compacto (~80–100 MB para 1,8 millones de entradas); la búsqueda ignora mayúsculas y acentos.</p>"));

    add(t, "views",
        QT_TRANSLATE_NOOP("HelpContent", "Modos de vista"),
        QT_TRANSLATE_NOOP("HelpContent", "Completa, Media, Breve y Miniaturas."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p>Cada panel puede verse de cuatro formas (Ctrl+F1…F4, o menú Panel → Vista):</p>\n"
            "<ul>\n"
            "<li><b>Breve</b> (Ctrl+F1): solo nombres en varias columnas — más archivos a la vez.</li>\n"
            "<li><b>Media</b> (Ctrl+F2): nombre, tamaño y fecha.</li>\n"
            "<li><b>Completa</b> (Ctrl+F3): además extensión y atributos. Clic en la cabecera ordena.</li>\n"
            "<li><b>Miniaturas</b> (Ctrl+F4): vista previa de imágenes (JPG, PNG, GIF, BMP, WebP, TIFF según el equipo).</li>\n"
            "</ul>\n"
            "<p>Se recuerda el modo de cada lado. La selección y el cursor se conservan al cambiar de modo.</p>\n"
            "<h3>Zoom de las letras de los paneles</h3>\n"
            "<p>Hace más grandes o más pequeñas las letras de los paneles (nombres, tamaños, fechas), sin cambiar menús ni barras. Hay tres formas, y todas hacen lo mismo:</p>\n"
            "<ul>\n"
            "<li><b>Ctrl + rueda del ratón</b> sobre un panel: hacia arriba agranda, hacia abajo achica.</li>\n"
            "<li><b>Teclado:</b> Ctrl++ (más grande), Ctrl+- (más pequeña) y Ctrl+0 (tamaño original).</li>\n"
            "<li><b>Lista de zoom</b> en la barra de estado (abajo a la derecha): elige un valor predefinido (70 %, 80 %… hasta 180 %).</li>\n"
            "</ul>\n"
            "<p>El zoom tiene un mínimo y un máximo (de −3 a +8 puntos sobre el tamaño del tema) para que el texto nunca quede ilegible ni desborde. Se recuerda al cerrar el programa.</p>"));

    add(t, "quickview",
        QT_TRANSLATE_NOOP("HelpContent", "Vista rápida (Ctrl+Q)"),
        QT_TRANSLATE_NOOP("HelpContent", "Ver el contenido del archivo del otro panel."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Qué hace:</b> convierte el panel contrario en una vista previa del archivo donde está el cursor: texto, imágenes,\n"
            "y para las carpetas, cuántos elementos tienen. Al mover el cursor, la vista se actualiza sola. Ctrl+Q otra vez vuelve a la lista.</p>\n"
            "<p><b>Ejemplo:</b> recorre una carpeta de fotos con las flechas y ve cada una en grande sin abrirla.</p>\n"
            "<p><i>Límites:</i> del texto lee solo los primeros 64 KB; los archivos binarios se indican como tales (para verlos en hex usa F3); las imágenes se decodifican reducidas para ahorrar memoria.</p>"));

    add(t, "sync",
        QT_TRANSLATE_NOOP("HelpContent", "Sincronizar directorios (Ctrl+Mayús+S)"),
        QT_TRANSLATE_NOOP("HelpContent", "Comparar dos carpetas y copiar lo que falta o es más nuevo."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Para qué sirve:</b> dejar dos carpetas iguales (una copia de seguridad, un disco externo…).</p>\n"
            "<p><b>Cómo funciona:</b> compara las carpetas de los dos paneles (con subcarpetas) y lista cada diferencia, con una flecha\n"
            "que indica el sentido de la copia: <i>solo a la izquierda →</i>, <i>← solo a la derecha</i>, <i>más nuevos</i> (la versión más\n"
            "reciente se copia sobre la antigua) e <i>iguales / en conflicto</i>. Las casillas de arriba filtran qué filas ves;\n"
            "<b>Sincronizar</b> copia las filas <b>visibles</b> en la dirección de su flecha, como una transferencia normal.\n"
            "<b>Volver a comparar</b> actualiza la lista.</p>\n"
            "<p><b>Ejemplo:</b> panel izquierdo = «Documentos», derecho = «USB\\Respaldo». Sincronizar copia a la USB lo nuevo.</p>\n"
            "<p><i>Importante:</i> nunca borra nada; solo copia. Se compara por tamaño y fecha de modificación.</p>"));

    add(t, "remote",
        QT_TRANSLATE_NOOP("HelpContent", "Copiar desde/hacia un servidor"),
        QT_TRANSLATE_NOOP("HelpContent", "FTP, FTPS y SFTP (solo copiar)."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Para qué sirve:</b> subir o bajar archivos de un servidor (hosting, NAS, servidor de la empresa).</p>\n"
            "<p><b>Cómo funciona:</b> elige protocolo, servidor, puerto, usuario, contraseña y ruta remota. En «Acción» decide si\n"
            "<b>descargas</b> a la carpeta del panel activo o <b>subes</b> lo seleccionado en él, y pulsa <b>Copiar</b>.\n"
            "«Listar carpeta remota» (solo FTP/FTPS) muestra su contenido para que elijas archivos (varios con Ctrl/Mayús).</p>\n"
            "<ul>\n"
            "<li><b>FTP / FTPS:</b> con usuario y contraseña (no se guarda y se pasa a la herramienta por un canal interno, no por la línea de comandos). Usuario vacío = anónimo. FTPS cifra la conexión.</li>\n"
            "<li><b>Sobrescribir archivos locales existentes</b> (al descargar): si no se marca, los que ya existen se omiten.</li>\n"
            "<li><b>SFTP (SSH):</b> solo con <b>llave o agente SSH</b>; no pide contraseña por seguridad.</li>\n"
            "<li>Si la conexión se detiene, se aborta sola en vez de quedarse colgada.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> selecciona <code>index.html</code> y <code>estilo.css</code>, abre esta ventana, elige «Subir» y ruta <code>public_html</code> en tu servidor.</p>\n"
            "<p><i>Límites:</i> solo se copian <b>archivos</b> (las carpetas se omiten) y no hay panel remoto para renombrar o borrar. Usa <code>curl.exe</code> y <code>scp</code> de Windows 10/11.</p>"));

    add(t, "share",
        QT_TRANSLATE_NOOP("HelpContent", "Enviar a otro equipo"),
        QT_TRANSLATE_NOOP("HelpContent", "Pasar archivos a otro ordenador de tu red, sin cables ni servidores."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Para qué sirve:</b> mandar archivos y carpetas a otro ordenador con RayoCommander que esté en <b>tu misma red</b> (el mismo Wi-Fi o cable), "
            "de forma parecida a AirDrop. No necesita internet, cuentas ni configurar nada.</p>\n"
            "<p><b>Cómo funciona:</b></p>\n"
            "<ol>\n"
            "<li>En el equipo que va a <b>recibir</b>, abre <b>Comandos → «Recibir archivos de otros equipos»</b>. Viene <b>desactivado</b> y se recuerda; mientras está apagado, nadie puede enviarte nada. Con «Carpeta de recepción…» eliges dónde se guarda (por defecto, <code>Descargas\\RayoCommander</code>).</li>\n"
            "<li>En el equipo que <b>envía</b>, marca archivos o carpetas y elige <b>Comandos → «Enviar a otro equipo…»</b>. Aparece la lista de equipos de la red; elige uno y pulsa <b>Enviar</b>.</li>\n"
            "<li><b>La primera vez</b> hay que emparejar los equipos: el receptor muestra un <b>código de 8 letras y números</b> (vale una sola vez) y lo escribes en el emisor. Después quedan como equipos de confianza y no se vuelve a pedir.</li>\n"
            "<li>El receptor siempre ve <b>quién envía, cuántos archivos y cuánto ocupan</b>, y decide Aceptar o Rechazar. Hasta entonces no se escribe nada en su disco.</li>\n"
            "</ol>\n"
            "<p><b>Ejemplo:</b> marcas la carpeta «Fotos» en el portátil, eliges «Enviar a otro equipo…», seleccionas «Sobremesa», escribes el código que sale en la otra pantalla y, al aceptar allí, se copia a su carpeta de recepción.</p>\n"
            "<p><b>Seguridad (léelo):</b> cada mensaje va <b>firmado</b> (HMAC-SHA256) con una clave que solo conocen los dos equipos emparejados: nadie puede alterar ni inyectar archivos. "
            "Pero en esta versión el contenido <b>no va cifrado</b>: alguien con acceso a tu red podría leerlo. Empareja y envía solo en redes de confianza (tu casa, tu oficina), no en Wi-Fi públicos. "
            "El código vale una vez y un código erróneo no empareja nada. «Olvidar emparejamiento» (en la ventana de envío) quita a un equipo de tu lista de confianza.</p>\n"
            "<p><i>Límites:</i> hasta 20 000 archivos por envío (para más, comprímelos en un ZIP); los archivos recibidos <b>nunca sobrescriben</b> otros (si existe uno igual se guarda como «nombre (2)»); "
            "se omiten los enlaces simbólicos y los nombres no seguros; ambos equipos deben tener RayoCommander y estar en la misma red. Si el firewall pregunta, permite RayoCommander en redes privadas.</p>"));

    add(t, "archives",
        QT_TRANSLATE_NOOP("HelpContent", "Archivos comprimidos"),
        QT_TRANSLATE_NOOP("HelpContent", "Entrar a ZIP, 7z, tar y más como si fueran carpetas."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Qué hace:</b> con <b>Enter</b> sobre un .zip, .7z, .tar, .tar.gz, .rar… se abre como una carpeta. Puedes mirar dentro y\n"
            "<b>copiar</b> archivos fuera con F5. Para salir, Retroceso.</p>\n"
            "<ul>\n"
            "<li>Es de <b>solo lectura</b>: no se puede borrar ni mover dentro del comprimido.</li>\n"
            "<li>El contenido se extrae a una carpeta temporal que se limpia al cerrar.</li>\n"
            "<li>Se descarta cualquier enlace simbólico extraído por seguridad.</li>\n"
            "</ul>\n"
            "<p>Menú <b>Archivos</b>: «Comprimir a ZIP…» crea un .zip con lo marcado (el nivel de compresión se ajusta en Configuración) y «Extraer aquí» lo descomprime. «Comprimir a 7z / tar.gz…» crea esos formatos con la herramienta <code>tar</code> de Windows.</p>"));

    add(t, "diskusage",
        QT_TRANSLATE_NOOP("HelpContent", "Espacio en disco"),
        QT_TRANSLATE_NOOP("HelpContent", "Ver qué carpetas ocupan más."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Cómo se abre:</b> haz clic en la barra de espacio usado bajo los discos, o menú <b>Comandos → Espacio en disco…</b>.</p>\n"
            "<p><b>Qué muestra:</b> un <b>mapa de rectángulos</b>: cada uno es una carpeta o archivo y su área es proporcional a lo que ocupa.\n"
            "Doble clic en una carpeta con contenido entra en ella; doble clic en un archivo (o carpeta vacía) lleva el panel a ese lugar; los archivos pequeños se agrupan para ahorrar memoria.</p>\n"
            "<p><b>Ejemplo:</b> el disco C: está lleno; el mapa enseña que «Descargas\\Videos» es el bloque gigante.</p>"));

    add(t, "rename",
        QT_TRANSLATE_NOOP("HelpContent", "Renombrado múltiple (Ctrl+M)"),
        QT_TRANSLATE_NOOP("HelpContent", "Cambiar muchos nombres con una regla."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Para qué sirve:</b> renombrar decenas de archivos a la vez con un patrón (por ejemplo «Foto_001», «Foto_002»…).</p>\n"
            "<p><b>Cómo:</b> marca los archivos, pulsa Ctrl+M y define la regla: <b>buscar</b> un texto y <b>reemplazar</b> por otro, y/o <b>agregar numeración secuencial</b> (número inicial y dígitos). Revisa la <b>vista previa</b> antes de aplicar.\n"
            "Para un solo archivo usa <b>F2</b> (o Mayús+F6): renombrar rápido.</p>\n"
            "<p><b>Renombrado inteligente:</b> además de buscar/reemplazar (con expresiones regulares si las necesitas) puedes <b>limpiar</b> nombres («mi_archivo..final» → «mi archivo final»), <b>quitar acentos</b>, cambiar <b>mayúsculas/minúsculas</b> (MAYÚSCULAS, minúsculas, Primera Letra De Cada Palabra, Solo la primera) y <b>agregar la fecha de modificación</b> al inicio o al final. Todo se combina y se ve en la vista previa; los nombres repetidos se marcan en rojo y no se aplican.</p>\n"
            "<p><b>Deshacer:</b> cada renombrado (simple o múltiple) queda en la lista de <b>Ctrl+Z</b>, que guarda las últimas 100 acciones: cada Ctrl+Z revierte una acción completa (todo el lote de golpe), la más reciente primero. Si te arrepientes, <b>Ctrl+Y</b> vuelve a aplicar el renombrado o movimiento deshecho (no se puede rehacer una copia, un borrado ni una carpeta creada; y al hacer algo nuevo se pierde lo rehacible).</p>\n"
            "<p><b>Música MP3:</b> en «Plantilla con etiquetas MP3» escribe, por ejemplo, <code>[Pista] - [Artista] - [Título]</code> y cada archivo se llamará según sus etiquetas ID3 (también sirven [Álbum] y [Año]). Los archivos a los que les falte alguna etiqueta no se tocan y la vista previa lo indica.</p>\n"
            "<p>No se aplica nada hasta que confirmas; si dos nombres nuevos chocan o son inválidos, se avisa.</p>"));

    add(t, "tools",
        QT_TRANSLATE_NOOP("HelpContent", "Otras herramientas"),
        QT_TRANSLATE_NOOP("HelpContent", "Comparar, verificar, dividir, ir a carpeta, red."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p>Están en los menús <b>Archivos</b>, <b>Panel</b> y <b>Comandos</b>:</p>\n"
            "<ul>\n"
            "<li><b>Comparar archivos…</b> y <b>Comparar directorios</b>: muestran qué difiere entre los dos paneles.</li>\n"
            "<li><b>Sumas de verificación (MD5/SHA-256)</b>: la «huella» de un archivo, para comprobar que una descarga o copia no se corrompió.</li>\n"
            "<li><b>Dividir / Unir archivo</b>: parte un archivo grande en trozos (para un USB pequeño o un correo) y luego lo recompone.</li>\n"
            "<li><b>Saltar a directorio (NCD)</b>: escribe parte del nombre de una carpeta y salta a ella.</li>\n"
            "<li><b>Abrir ruta de red</b>: abre una carpeta compartida (<code>\\\\servidor\\recurso</code>).</li>\n"
            "<li><b>Símbolo del sistema aquí</b> (y como administrador) y la <b>terminal integrada</b> (Ctrl+`).</li>\n"
            "<li><b>Menú de usuario (F12)</b>: tus propios comandos, con editor propio.</li>\n"
            "</ul>"));

    add(t, "transfers",
        QT_TRANSLATE_NOOP("HelpContent", "Transferencias"),
        QT_TRANSLATE_NOOP("HelpContent", "La cola de copias y movimientos en curso."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Qué muestra:</b> cada copia o movimiento con su barra de progreso, velocidad y resultado.</p>\n"
            "<ul>\n"
            "<li><b>Pausar / Cancelar</b> una operación en curso.</li>\n"
            "<li><b>Quitar de la lista:</b> solo oculta la fila de una operación ya terminada; <b>no borra archivos</b>.</li>\n"
            "<li><b>Limpiar completadas:</b> quita de la lista todas las terminadas.</li>\n"
            "<li>«Terminado con errores» indica que algo no se pudo copiar; el motivo aparece en la fila.</li>\n"
            "<li><b>Verificar copia:</b> en una copia terminada (no en un movimiento), el botón compara cada archivo copiado byte a byte con su original y avisa si alguno no coincide. Útil para respaldos importantes.</li>\n"
            "<li><b>Reintentar:</b> en una fila terminada con omitidos o errores, el botón «Reintentar» repite la misma operación con otra opción (sobrescribir solo si es más nuevo, conservar ambos o sobrescribir todos).</li>\n"
            "<li><b>Omitidos</b> no son errores: son archivos que ya existían en el destino y se dejaron como estaban. «Si el archivo ya existe» (arriba) elige qué hacer en las próximas copias: saltar, sobrescribir, conservar ambos, sobrescribir solo si es más nuevo o preguntar.</li>\n"
            "</ul>"));

    add(t, "settings",
        QT_TRANSLATE_NOOP("HelpContent", "Configuración y temas"),
        QT_TRANSLATE_NOOP("HelpContent", "Apariencia, comportamiento y atajos."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Opciones → Configuración…</b> permite elegir: hilos de copia (F5), qué hacer si el archivo ya existe («Preguntar» por defecto),\n"
            "tema (Automático, Clásico retro DOS, Oscuro, Gris, Claro), idioma (Español/English o un paquete .qm propio), nivel de compresión ZIP,\n"
            "mostrar archivos ocultos, restaurar pestañas al iniciar y modo compacto (letra pequeña, más filas).</p>\n"
            "<p>La terminal integrada (Ctrl+`) abre una línea de comandos en la carpeta del panel activo.</p>\n"
            "<p><b>Ayuda → Buscar actualizaciones…</b> pregunta a GitHub (solo cuando tú lo pides) si hay una versión nueva; nunca descarga ni instala nada por sí sola: como mucho abre la página de descargas.</p>\n"
            "<p><b>Archivo de registro</b> (para soporte): <code>%APPDATA%\\RayoCommander\\RayoCommander\\rayocommander.log</code>.</p>"));

    add(t, "emptyfolders",
        QT_TRANSLATE_NOOP("HelpContent", "Carpetas vacías"),
        QT_TRANSLATE_NOOP("HelpContent", "Encontrar y borrar carpetas sin archivos."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Comandos → Buscar carpetas vacías…</b> lista las carpetas que no tienen ningún archivo, ni directamente ni en sus subcarpetas (una carpeta que solo contiene carpetas vacías también cuenta).</p>\n"
            "<ul>\n"
            "<li>Solo se muestran las carpetas más externas: al quitar una se va todo lo que tiene dentro.</li>\n"
            "<li>Los archivos ocultos y de sistema, y los accesos directos o enlaces, cuentan como contenido: esa carpeta no se ofrece.</li>\n"
            "<li>Todas vienen marcadas; desmarca las que quieras conservar y pulsa <b>Enviar a la Papelera</b>. Justo antes de borrar cada una se vuelve a comprobar que sigue vacía.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> después de mover tu música a otro disco quedan carpetas de álbumes vacías; esta herramienta las encuentra todas de una vez.</p>"));

    add(t, "toolbar",
        QT_TRANSLATE_NOOP("HelpContent", "Botones de la barra de herramientas"),
        QT_TRANSLATE_NOOP("HelpContent", "Elegir qué botones se ven."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Opciones → Botones de la barra de herramientas…</b> muestra todos los botones con su icono y una casilla.</p>\n"
            "<ul>\n"
            "<li>Desmarca los que no uses y pulsa Aceptar: desaparecen de la barra al instante. <b>Mostrar todos</b> los devuelve.</li>\n"
            "<li>La elección se recuerda al cerrar el programa y no cambia con el idioma. Los comandos siguen disponibles en los menús y con el teclado aunque su botón esté oculto.</li>\n"
            "</ul>"));

    add(t, "duplicates",
        QT_TRANSLATE_NOOP("HelpContent", "Buscar duplicados"),
        QT_TRANSLATE_NOOP("HelpContent", "Encontrar archivos repetidos y liberar espacio."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Comandos → Buscar duplicados…</b> busca, en la carpeta del panel y sus subcarpetas, archivos con <b>exactamente el mismo contenido</b> (aunque se llamen distinto).</p>\n"
            "<ul>\n"
            "<li>Es rápido: primero compara tamaños, luego el inicio de cada archivo y solo al final lee completos los que siguen iguales (huella SHA-256). Los archivos vacíos y los enlaces simbólicos se ignoran.</li>\n"
            "<li>Cada grupo muestra cuántas copias hay y cuánto espacio sobra. Las copias están ordenadas de la más antigua a la más nueva.</li>\n"
            "<li><b>Marcar todas menos la más antigua</b> deja sin marcar el original y marca el resto; también puedes marcar a mano.</li>\n"
            "<li><b>Enviar marcados a la Papelera</b> pide confirmación y se puede recuperar desde la Papelera. Nunca deja borrar todas las copias de un grupo.</li>\n"
            "<li><b>Ir a la carpeta</b> muestra en el panel la carpeta del archivo elegido.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> en tu carpeta de música, pulsa Buscar, luego «Marcar todas menos la más antigua» y envía los marcados a la Papelera: te quedas con una copia de cada canción.</p>"));

    add(t, "shortcuts",
        QT_TRANSLATE_NOOP("HelpContent", "Atajos personalizables"),
        QT_TRANSLATE_NOOP("HelpContent", "Cambiar las teclas de los comandos."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<p><b>Opciones → Atajos de teclado…</b> muestra cada comando con su tecla original y la actual.</p>\n"
            "<ul>\n"
            "<li>Haz clic en la columna <b>Atajo</b> y pulsa la combinación nueva. <b>Supr</b> o <b>Retroceso</b> la quitan.</li>\n"
            "<li><b>Restaurar originales</b> devuelve todo a como venía.</li>\n"
            "<li>No deja guardar si una tecla queda asignada a dos comandos (contando las teclas fijas del panel: flechas, Tab, Enter…) ni si usas una letra, número o signo suelto, porque chocaría con la escritura rápida de nombres.</li>\n"
            "<li>Los textos de los menús siguen mostrando el atajo original; la paleta de comandos (Ctrl+Mayús+P) sí muestra el actual.</li>\n"
            "</ul>\n"
            "<p><b>Ejemplo:</b> cambia «Vista rápida» de Ctrl+Q a Ctrl+Mayús+V si Ctrl+Q te resulta incómodo.</p>"));

    add(t, "safety",
        QT_TRANSLATE_NOOP("HelpContent", "Seguridad y errores"),
        QT_TRANSLATE_NOOP("HelpContent", "Cómo te protege la aplicación."),
        QT_TRANSLATE_NOOP("HelpContent",
            "<ul>\n"
            "<li>El borrado va a la <b>Papelera</b> y se puede deshacer (Ctrl+Z).</li>\n"
            "<li>Antes de copiar se comprueba el <b>espacio libre</b>; antes de sobrescribir se <b>pregunta</b>.</li>\n"
            "<li>No se resuelven accesos directos (.lnk) para evitar fugas de credenciales por red; las DLL solo se cargan de la carpeta de la aplicación.</li>\n"
            "<li>Los errores de Windows (acceso denegado, archivo en uso, disco lleno, ruta muy larga…) se traducen a mensajes claros.</li>\n"
            "<li>Detalle técnico en <code>docs/security-review.md</code>.</li>\n"
            "</ul>"));

    return t;
}

} // namespace

const QList<HelpTopic>& helpTopics() {
    // Rebuilt when the UI language changes (the help dialog is created on demand, so this is cheap).
    static QList<HelpTopic> topics;
    static QString builtFor;
    const QString language = QCoreApplication::translate("HelpContent", "es");
    if (topics.isEmpty() || builtFor != language) {
        topics = build();
        builtFor = language;
    }
    return topics;
}

HelpTopic helpTopic(const QString& id) {
    for (const HelpTopic& t : helpTopics())
        if (t.id == id)
            return t;
    return {};
}

QString helpGuideHtml() {
    QString out = QStringLiteral("<h1>RayoCommander — Guía</h1><ul>");
    for (const HelpTopic& t : helpTopics())
        out += QStringLiteral("<li><a href=\"#%1\">%2</a> — %3</li>").arg(t.id, t.title.toHtmlEscaped(), t.summary.toHtmlEscaped());
    out += QStringLiteral("</ul>");
    for (const HelpTopic& t : helpTopics())
        out += QStringLiteral("<h2 id=\"%1\">%2</h2>%3").arg(t.id, t.title.toHtmlEscaped(), t.html);
    return out;
}

} // namespace rc::ui
