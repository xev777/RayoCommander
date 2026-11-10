// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/HelpContent.h"

#include <QCoreApplication>

namespace rc::ui {

namespace {

// Each topic: what it is, what it is for, how it works, an example, and the limits (for experts).
// Keep this file as the ONLY source of help text: the F1 window, the "?" buttons and the exported
// guide all read it. Update it whenever a feature is added or changed.
QList<HelpTopic> build() {
    const auto tr = [](const char* s) { return QCoreApplication::translate("HelpContent", s); };
    QList<HelpTopic> t;

    t.append({QStringLiteral("intro"), tr("¿Qué es RayoCommander?"),
              tr("Administrador de archivos de dos paneles."),
              QStringLiteral(R"(
<p><b>RayoCommander</b> es un administrador de archivos de <b>dos paneles</b>, inspirado en Norton Commander
y Total Commander. Cada panel muestra una carpeta; lo que marcas en uno se copia o mueve al otro con una sola
tecla.</p>
<p><b>¿Para qué sirve?</b> Copiar, mover, borrar, buscar, comparar y organizar archivos rápido y con el teclado,
viendo origen y destino a la vez.</p>
<p><b>¿Cómo se usa?</b> Muévete con las flechas, <b>Tab</b> cambia de panel, <b>Enter</b> entra a una carpeta,
<b>F5</b> copia y <b>F6</b> mueve al panel contrario. Todo tiene también menú (<b>F9</b>) y se puede usar con
el ratón.</p>
<p><b>Ejemplo:</b> abre la carpeta «Fotos» en el panel izquierdo y «Copia» en el derecho, marca varias fotos con
<b>Insert</b> (o Ctrl+clic) y pulsa <b>F5</b>.</p>
<p><i>Técnico:</i> C++20/Qt 6, licencia GPLv3. Las operaciones largas corren en segundo plano y aparecen en la
ventana «Transferencias»; nada bloquea la interfaz.</p>)")});

    t.append({QStringLiteral("keys"), tr("Teclas y atajos"), tr("Todas las teclas en una tabla."),
              QStringLiteral(R"(
<h3>Teclas de función</h3>
<table cellpadding="3">
<tr><td><b>F1</b></td><td>Ayuda (esta ventana)</td></tr>
<tr><td><b>F2</b></td><td>Menú de usuario (comandos propios)</td></tr>
<tr><td><b>F3</b> / <b>F4</b></td><td>Ver (texto/hex) / Editar</td></tr>
<tr><td><b>F5</b> / <b>F6</b></td><td>Copiar / Mover al panel contrario</td></tr>
<tr><td><b>Mayús+F6</b></td><td>Renombrar rápido</td></tr>
<tr><td><b>F7</b></td><td>Crear carpeta</td></tr>
<tr><td><b>F8</b> o <b>Supr</b></td><td>Borrar (a la papelera)</td></tr>
<tr><td><b>F9</b> / <b>F10</b></td><td>Menú / Salir</td></tr>
</table>
<h3>Moverse y marcar</h3>
<table cellpadding="3">
<tr><td><b>Tab</b></td><td>Cambiar de panel</td></tr>
<tr><td><b>Flechas, Inicio, Fin, RePág, AvPág</b></td><td>Mover el cursor</td></tr>
<tr><td><b>Enter</b> / <b>Retroceso</b></td><td>Entrar a la carpeta / subir un nivel</td></tr>
<tr><td><b>Insert</b> o <b>Espacio</b></td><td>Marcar o desmarcar el archivo actual</td></tr>
<tr><td><b>Ctrl+A</b></td><td>Marcar todo</td></tr>
<tr><td><b>Ctrl+clic / Mayús+clic</b></td><td>Marcar sueltos / marcar un rango (como en Windows)</td></tr>
<tr><td><b>Letras</b></td><td>Escribir el inicio de un nombre salta a ese archivo</td></tr>
<tr><td><b>Alt+←</b> / <b>Alt+→</b></td><td>Atrás / adelante en el historial</td></tr>
<tr><td><b>Alt+F1</b> / <b>Alt+F2</b></td><td>Cambiar el disco del panel izquierdo / derecho</td></tr>
<tr><td><b>Esc</b></td><td>Cancelar</td></tr>
</table>
<h3>Otros</h3>
<table cellpadding="3">
<tr><td><b>Alt+F7</b></td><td>Buscar archivos</td></tr>
<tr><td><b>Ctrl+Q</b></td><td>Vista rápida en el otro panel</td></tr>
<tr><td><b>Ctrl+Mayús+S</b></td><td>Sincronizar directorios</td></tr>
<tr><td><b>Ctrl+Mayús+F</b></td><td>Copiar desde/hacia un servidor</td></tr>
<tr><td><b>Ctrl+F1 … Ctrl+F4</b></td><td>Vista Breve / Media / Completa / Miniaturas</td></tr>
<tr><td><b>Ctrl+T / Ctrl+W / Ctrl+Tab</b></td><td>Nueva pestaña / cerrar / siguiente</td></tr>
<tr><td><b>Ctrl+D</b></td><td>Marcadores</td></tr>
<tr><td><b>Ctrl+M</b></td><td>Renombrado múltiple</td></tr>
<tr><td><b>Ctrl+Z</b></td><td>Deshacer (último borrado o movimiento)</td></tr>
<tr><td><b>Ctrl+C / Ctrl+X / Ctrl+V</b></td><td>Copiar / cortar / pegar (también desde el Explorador)</td></tr>
<tr><td><b>Ctrl+Mayús+C</b></td><td>Copiar la ruta al portapapeles</td></tr>
<tr><td><b>Ctrl+R</b> / <b>Ctrl+Mayús+R</b></td><td>Refrescar el panel / los dos</td></tr>
<tr><td><b>Alt+Enter</b></td><td>Propiedades</td></tr>
<tr><td><b>Ctrl+`</b></td><td>Mostrar/ocultar la terminal</td></tr>
</table>
<h3>En el editor (F4)</h3>
<table cellpadding="3">
<tr><td><b>Ctrl+S</b></td><td>Guardar</td></tr>
<tr><td><b>Ctrl+F</b> / <b>Ctrl+H</b></td><td>Buscar / buscar y reemplazar</td></tr>
<tr><td><b>Ctrl+G</b></td><td>Ir a la línea</td></tr>
<tr><td><b>F3</b></td><td>Buscar siguiente</td></tr>
</table>)")});

    t.append({QStringLiteral("panels"), tr("Paneles, pestañas y discos"),
              tr("Dos paneles con pestañas, historial y barra de discos."),
              QStringLiteral(R"(
<p><b>Qué hace:</b> cada lado tiene hasta <b>10 pestañas</b>, cada una con su carpeta, su historial y su vista.</p>
<ul>
<li><b>Pestañas:</b> Ctrl+T abre una, Ctrl+W la cierra. Clic derecho en una pestaña: duplicar, cerrar, cerrar las demás.</li>
<li><b>Barra de discos:</b> un botón por unidad; la unidad del panel activo aparece resaltada. Debajo, una
barra muestra el espacio usado; <b>haz clic en ella</b> para ver qué ocupa el espacio (tema «Espacio en disco»).</li>
<li><b>Historial:</b> Alt+← y Alt+→ van atrás y adelante; el botón de la flecha despliega la lista de carpetas visitadas.</li>
<li><b>Marcadores:</b> Ctrl+D guarda o abre carpetas favoritas; los marcadores también están en una barra de botones.</li>
<li><b>Sesión:</b> al cerrar, la aplicación recuerda tus pestañas y la ventana, y las restaura al abrir
(se puede desactivar en Configuración).</li>
</ul>
<p><b>Ejemplo:</b> con «Descargas» en una pestaña y «Proyectos» en otra, cambia con Ctrl+Tab sin perder tu sitio.</p>)")});

    t.append({QStringLiteral("select"), tr("Marcar archivos"),
              tr("Elegir varios archivos para copiar, mover o borrar."),
              QStringLiteral(R"(
<p><b>Para qué sirve:</b> las operaciones (F5, F6, F8…) actúan sobre lo <b>marcado</b>; si no hay nada marcado, sobre el
archivo donde está el cursor.</p>
<ul>
<li><b>Insert / Espacio:</b> marca o desmarca el actual y baja una fila.</li>
<li><b>Ctrl+clic:</b> añade o quita un archivo sin tocar los demás. <b>Mayús+clic:</b> marca desde el último que pulsaste hasta este.</li>
<li><b>Ctrl+A:</b> marca todo. Arrastrar un rectángulo desde un espacio vacío también marca.</li>
<li>Lo marcado se ve con fondo ámbar y barra de color. Se <b>desmarca solo</b> al cambiar de carpeta y al terminar una copia o un movimiento.</li>
<li><b>Escribir letras</b> (por ejemplo «inf») salta al primer archivo que empieza así; la pausa de 1 segundo reinicia la búsqueda.</li>
</ul>
<p><b>Ejemplo:</b> pulsa «f», salta a «fotos»; Mayús+clic en otra fila marca todo el tramo; F5 los copia.</p>)")});

    t.append({QStringLiteral("copy"), tr("Copiar, mover y borrar"),
              tr("F5, F6 y F8, con avisos para no perder datos."),
              QStringLiteral(R"(
<p><b>Copiar (F5)</b> y <b>Mover (F6)</b> llevan lo marcado a la carpeta del <b>otro panel</b>. Mover en el mismo
disco es instantáneo (solo cambia de sitio). Las copias grandes van a la ventana <b>Transferencias</b>, donde
puedes pausar, cancelar o quitar filas.</p>
<ul>
<li><b>Si el nombre ya existe</b> aparece la ventana «Ya existe»: compara tamaño y fecha de cada pareja y deja elegir
<i>Omitir</i>, <i>Reemplazar</i>, <i>Conservar ambos</i> (renombra) o <i>Reemplazar solo si es más nuevo</i>, para todos a la vez.</li>
<li><b>Espacio libre:</b> antes de copiar se comprueba que el destino tenga sitio; si no, se avisa antes de empezar.</li>
<li><b>Borrar (F8 / Supr)</b> manda a la <b>Papelera</b> y pide confirmación mostrando los nombres. <b>Ctrl+Z</b> lo restaura.</li>
<li><b>Protecciones:</b> no deja copiar una carpeta dentro de sí misma, ni borrar «..», ni tocar carpetas del sistema; avisa de nombres no válidos.</li>
<li><b>Arrastrar y soltar:</b> arrastra archivos entre paneles, al Explorador u otras aplicaciones. Ctrl copia, Mayús mueve; sin tecla, copia entre discos y mueve en el mismo disco.</li>
<li><b>Errores:</b> si algo falla (archivo en uso, sin permiso, disco lleno…) se explica en lenguaje claro y qué hacer.</li>
</ul>
<p><b>Ejemplo:</b> mueves «Informe.docx» a una carpeta que ya tiene uno igual: en «Ya existe» ves cuál es más nuevo y eliges.</p>)")});

    t.append({QStringLiteral("search"), tr("Buscar archivos (Alt+F7)"),
              tr("Búsqueda por nombre y contenido, con índice instantáneo."),
              QStringLiteral(R"(
<p><b>Para qué sirve:</b> encontrar archivos por nombre (con comodín <code>*</code> y <code>?</code>) o por el texto que contienen.</p>
<ul>
<li><b>Buscar en:</b> «Carpeta actual», «Todo el equipo» (recorre todas las unidades listas, incluidos USB) o
«<b>Índice instantáneo</b>» (todos los discos locales, por nombre).</li>
<li><b>Nombre:</b> admite varios patrones separados por «;», por ejemplo <code>*.txt; foto_*.jpg</code>. <b>Contiene texto:</b> es opcional.</li>
<li><b>Índice instantáneo:</b> una lista de todos los archivos de tus discos guardada en tu equipo. La primera vez se construye
(unos minutos en segundo plano); luego una búsqueda tarda décimas de segundo. Se descarga de memoria tras 2 minutos sin uso.</li>
<li><b>Abrir ubicación</b> lleva el panel a la carpeta del resultado. <b>Reconstruir índice</b> vuelve a recorrer los discos para incluir archivos nuevos o movidos.</li>
</ul>
<p><b>Ejemplo:</b> escribe <code>*.pdf</code> con «Índice instantáneo» y verás al instante todos tus PDF.</p>
<p><i>Técnico:</i> el índice es UTF-8 compacto (~80–100 MB para 1,8 millones de entradas); la búsqueda ignora mayúsculas y acentos.</p>)")});

    t.append({QStringLiteral("views"), tr("Modos de vista"),
              tr("Completa, Media, Breve y Miniaturas."),
              QStringLiteral(R"(
<p>Cada panel puede verse de cuatro formas (Ctrl+F1…F4, o menú Opciones):</p>
<ul>
<li><b>Breve</b> (Ctrl+F1): solo nombres en varias columnas — más archivos a la vez.</li>
<li><b>Media</b> (Ctrl+F2): nombre, tamaño y fecha.</li>
<li><b>Completa</b> (Ctrl+F3): además extensión y atributos. Clic en la cabecera ordena.</li>
<li><b>Miniaturas</b> (Ctrl+F4): vista previa de imágenes (JPG, PNG, GIF, BMP, WebP, TIFF según el equipo).</li>
</ul>
<p>Se recuerda el modo de cada lado. La selección y el cursor se conservan al cambiar de modo.</p>)")});

    t.append({QStringLiteral("quickview"), tr("Vista rápida (Ctrl+Q)"),
              tr("Ver el contenido del archivo del otro panel."),
              QStringLiteral(R"(
<p><b>Qué hace:</b> convierte el panel contrario en una vista previa del archivo donde está el cursor: texto, imágenes,
y para las carpetas, cuántos elementos tienen. Al mover el cursor, la vista se actualiza sola. Ctrl+Q otra vez vuelve a la lista.</p>
<p><b>Ejemplo:</b> recorre una carpeta de fotos con las flechas y ve cada una en grande sin abrirla.</p>
<p><i>Límites:</i> del texto lee solo los primeros 64 KB; los archivos binarios se indican como tales (para verlos en hex usa F3); las imágenes se decodifican reducidas para ahorrar memoria.</p>)")});

    t.append({QStringLiteral("sync"), tr("Sincronizar directorios (Ctrl+Mayús+S)"),
              tr("Comparar dos carpetas y copiar lo que falta o es más nuevo."),
              QStringLiteral(R"(
<p><b>Para qué sirve:</b> dejar dos carpetas iguales (una copia de seguridad, un disco externo…).</p>
<p><b>Cómo funciona:</b> compara las carpetas de los dos paneles (con subcarpetas) y lista cada diferencia, con una flecha
que indica el sentido de la copia: <i>solo a la izquierda →</i>, <i>← solo a la derecha</i>, <i>más nuevos</i> (la versión más
reciente se copia sobre la antigua) e <i>iguales / en conflicto</i>. Las casillas de arriba filtran qué filas ves;
<b>Sincronizar</b> copia las filas <b>visibles</b> en la dirección de su flecha, como una transferencia normal.
<b>Volver a comparar</b> actualiza la lista.</p>
<p><b>Ejemplo:</b> panel izquierdo = «Documentos», derecho = «USB\Respaldo». Sincronizar copia a la USB lo nuevo.</p>
<p><i>Importante:</i> nunca borra nada; solo copia. Se compara por tamaño y fecha de modificación.</p>)")});

    t.append({QStringLiteral("remote"), tr("Copiar desde/hacia un servidor"),
              tr("FTP, FTPS y SFTP (solo copiar)."),
              QStringLiteral(R"(
<p><b>Para qué sirve:</b> subir o bajar archivos de un servidor (hosting, NAS, servidor de la empresa).</p>
<p><b>Cómo funciona:</b> elige protocolo, servidor, puerto, usuario, contraseña y ruta remota. En «Acción» decide si
<b>descargas</b> a la carpeta del panel activo o <b>subes</b> lo seleccionado en él, y pulsa <b>Copiar</b>.
«Listar carpeta remota» (solo FTP/FTPS) muestra su contenido para que elijas archivos (varios con Ctrl/Mayús).</p>
<ul>
<li><b>FTP / FTPS:</b> con usuario y contraseña (no se guarda y se pasa a la herramienta por un canal interno, no por la línea de comandos). Usuario vacío = anónimo. FTPS cifra la conexión.</li>
<li><b>Sobrescribir archivos locales existentes</b> (al descargar): si no se marca, los que ya existen se omiten.</li>
<li><b>SFTP (SSH):</b> solo con <b>llave o agente SSH</b>; no pide contraseña por seguridad.</li>
<li>Si la conexión se detiene, se aborta sola en vez de quedarse colgada.</li>
</ul>
<p><b>Ejemplo:</b> selecciona <code>index.html</code> y <code>estilo.css</code>, abre esta ventana, elige «Subir» y ruta <code>public_html</code> en tu servidor.</p>
<p><i>Límites:</i> solo se copian <b>archivos</b> (las carpetas se omiten) y no hay panel remoto para renombrar o borrar. Usa <code>curl.exe</code> y <code>scp</code> de Windows 10/11.</p>)")});

    t.append({QStringLiteral("archives"), tr("Archivos comprimidos"),
              tr("Entrar a ZIP, 7z, tar y más como si fueran carpetas."),
              QStringLiteral(R"(
<p><b>Qué hace:</b> con <b>Enter</b> sobre un .zip, .7z, .tar, .tar.gz, .rar… se abre como una carpeta. Puedes mirar dentro y
<b>copiar</b> archivos fuera con F5. Para salir, Retroceso.</p>
<ul>
<li>Es de <b>solo lectura</b>: no se puede borrar ni mover dentro del comprimido.</li>
<li>El contenido se extrae a una carpeta temporal que se limpia al cerrar.</li>
<li>Se descarta cualquier enlace simbólico extraído por seguridad.</li>
</ul>
<p>Menú <b>Archivos</b>: «Comprimir a ZIP…» crea un .zip con lo marcado (el nivel de compresión se ajusta en Configuración) y «Extraer aquí» lo descomprime.</p>)")});

    t.append({QStringLiteral("diskusage"), tr("Espacio en disco"),
              tr("Ver qué carpetas ocupan más."),
              QStringLiteral(R"(
<p><b>Cómo se abre:</b> haz clic en la barra de espacio usado bajo los discos, o menú <b>Comandos → Espacio en disco…</b>.</p>
<p><b>Qué muestra:</b> un <b>mapa de rectángulos</b>: cada uno es una carpeta o archivo y su área es proporcional a lo que ocupa.
Doble clic en una carpeta con contenido entra en ella; doble clic en un archivo (o carpeta vacía) lleva el panel a ese lugar; los archivos pequeños se agrupan para ahorrar memoria.</p>
<p><b>Ejemplo:</b> el disco C: está lleno; el mapa enseña que «Descargas\Videos» es el bloque gigante.</p>)")});

    t.append({QStringLiteral("rename"), tr("Renombrado múltiple (Ctrl+M)"),
              tr("Cambiar muchos nombres con una regla."),
              QStringLiteral(R"(
<p><b>Para qué sirve:</b> renombrar decenas de archivos a la vez con un patrón (por ejemplo «Foto_001», «Foto_002»…).</p>
<p><b>Cómo:</b> marca los archivos, pulsa Ctrl+M y define la regla: <b>buscar</b> un texto y <b>reemplazar</b> por otro, y/o <b>agregar numeración secuencial</b> (número inicial y dígitos). Revisa la <b>vista previa</b> antes de aplicar.
Para un solo archivo usa <b>Mayús+F6</b> (renombrar rápido).</p>
<p>No se aplica nada hasta que confirmas; si dos nombres nuevos chocan o son inválidos, se avisa.</p>)")});

    t.append({QStringLiteral("tools"), tr("Otras herramientas"),
              tr("Comparar, verificar, dividir, ir a carpeta, red."),
              QStringLiteral(R"(
<p>Están en los menús <b>Archivos</b> y <b>Comandos</b>:</p>
<ul>
<li><b>Comparar archivos…</b> y <b>Comparar directorios</b>: muestran qué difiere entre los dos paneles.</li>
<li><b>Sumas de verificación (MD5/SHA-256)</b>: la «huella» de un archivo, para comprobar que una descarga o copia no se corrompió.</li>
<li><b>Dividir / Unir archivo</b>: parte un archivo grande en trozos (para un USB pequeño o un correo) y luego lo recompone.</li>
<li><b>Saltar a directorio (NCD)</b>: escribe parte del nombre de una carpeta y salta a ella.</li>
<li><b>Abrir ruta de red</b>: abre una carpeta compartida (<code>\\servidor\recurso</code>).</li>
<li><b>Símbolo del sistema aquí</b> (y como administrador) y la <b>terminal integrada</b> (Ctrl+`).</li>
<li><b>Menú de usuario (F2)</b>: tus propios comandos, con editor propio.</li>
</ul>)")});

    t.append({QStringLiteral("transfers"), tr("Transferencias"),
              tr("La cola de copias y movimientos en curso."),
              QStringLiteral(R"(
<p><b>Qué muestra:</b> cada copia o movimiento con su barra de progreso, velocidad y resultado.</p>
<ul>
<li><b>Pausar / Cancelar</b> una operación en curso.</li>
<li><b>Quitar de la lista:</b> solo oculta la fila de una operación ya terminada; <b>no borra archivos</b>.</li>
<li><b>Limpiar completadas:</b> quita de la lista todas las terminadas.</li>
<li>«Terminado con errores» indica que algo no se pudo copiar; el motivo aparece en la fila.</li>
</ul>)")});

    t.append({QStringLiteral("settings"), tr("Configuración y temas"),
              tr("Apariencia, comportamiento y atajos."),
              QStringLiteral(R"(
<p><b>Opciones → Configuración…</b> permite elegir: hilos de copia (F5), qué hacer si el archivo ya existe («Preguntar» por defecto),
tema (Automático, Clásico retro DOS, Oscuro, Claro), idioma (Español/English o un paquete .qm propio), nivel de compresión ZIP,
mostrar archivos ocultos, restaurar pestañas al iniciar y modo compacto (letra pequeña, más filas).</p>
<p>La terminal integrada (Ctrl+`) abre una línea de comandos en la carpeta del panel activo.</p>
<p><b>Archivo de registro</b> (para soporte): <code>%APPDATA%\RayoCommander\RayoCommander\rayocommander.log</code>.</p>)")});

    t.append({QStringLiteral("safety"), tr("Seguridad y errores"),
              tr("Cómo te protege la aplicación."),
              QStringLiteral(R"(
<ul>
<li>El borrado va a la <b>Papelera</b> y se puede deshacer (Ctrl+Z).</li>
<li>Antes de copiar se comprueba el <b>espacio libre</b>; antes de sobrescribir se <b>pregunta</b>.</li>
<li>No se resuelven accesos directos (.lnk) para evitar fugas de credenciales por red; las DLL solo se cargan de la carpeta de la aplicación.</li>
<li>Los errores de Windows (acceso denegado, archivo en uso, disco lleno, ruta muy larga…) se traducen a mensajes claros.</li>
<li>Detalle técnico en <code>docs/security-review.md</code>.</li>
</ul>)")});

    return t;
}

} // namespace

const QList<HelpTopic>& helpTopics() {
    static const QList<HelpTopic> topics = build();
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
