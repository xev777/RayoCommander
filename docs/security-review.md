# Revisión de seguridad (octubre 2026)

Alcance: el código añadido desde la primera revisión — copia remota (FTP/FTPS/SFTP), índice de búsqueda,
apertura de archivos comprimidos, borrado con deshacer, selección/protecciones, iconos y registro.
Método: lectura del código, pruebas unitarias dirigidas y comprobaciones contra un servidor FTP local.

## Corregido en esta revisión

| Riesgo | Antes | Ahora |
|---|---|---|
| **Fuga de credenciales NTLM por iconos** | Al listar una carpeta, el icono "real" de un `.lnk`/`.url` se resolvía siguiendo su destino; un acceso directo malicioso apuntando a `\\atacante\x.ico` hacía que Windows contactara al servidor y le enviara el hash NTLM del usuario. | `.lnk`, `.url` y `.appref-ms` usan el icono genérico del tipo. Solo `.exe/.ico/.cur/.ani/.scr/.msi` (icono dentro del archivo local) cargan icono propio. |
| **Planta de DLL** (DLL hijacking) | Windows podía resolver una DLL por nombre desde el directorio actual (p. ej. Descargas). | En Release se restringe la carga a la carpeta de la aplicación y System32 (`SetDefaultDllDirectories`, `SetDllDirectoryW("")`). |
| **Índice de búsqueda manipulado** | El archivo guardado en `%APPDATA%` se leía y se indexaba sin validar: un archivo corrupto/alterado podía provocar accesos fuera de rango o un bucle infinito (ciclos de carpetas). | En cada carga se valida que todo índice esté en rango, que los offsets crezcan y que cada carpeta tenga como padre una carpeta anterior (sin ciclos); si no, se descarta y se reconstruye. Prueba automática incluida. |
| **curl fuera de FTP** | La configuración de `curl` no restringía el protocolo. | `proto = "=ftp"`: nunca sigue una redirección ni cambia de protocolo (comprobado: `http://` queda bloqueado). |
| **Caída por falta de memoria** | Una excepción `bad_alloc` en el hilo del índice abortaba toda la aplicación. | Los hilos del índice capturan excepciones; el fallo queda en el registro y la app sigue. |
| **Datos perdidos por error humano** | Borrar/mover unidades o carpetas del sistema, copiar una carpeta dentro de sí misma, operar dentro de un archivo comprimido abierto (copia temporal de solo lectura). | Bloqueos y avisos (ver README, "Selección como en Windows y protección contra errores humanos"). |

## Revisado y considerado correcto

- **Contraseñas FTP/FTPS**: se pasan a `curl` por la entrada estándar (`--config -`), nunca por la línea de
  comandos; no se guardan ni se escriben en el registro. Servidor, usuario y rutas se validan y escapan
  (`RemoteCommand`, con pruebas); un salto de línea en cualquier valor se rechaza.
- **SFTP**: `scp` solo con clave/agente (`BatchMode=yes`), `--` antes de las rutas, `StrictHostKeyChecking=accept-new`
  (una huella que *cambia* se rechaza). El host no puede empezar por `-` ni contener caracteres de opción.
  Nota: las rutas remotas las interpreta el servidor; con OpenSSH ≥ 9 `scp` usa el protocolo SFTP (sin shell).
- **ZIP**: protección Zip-Slip, no recrea enlaces simbólicos, límites contra "zip bombs".
- **7z/tar/rar** (`bsdtar` del sistema): sin `-P`, así que rechaza rutas absolutas y `..`; además, tras extraer
  se eliminan todos los enlaces simbólicos/junctions del contenido.
- **Recorridos de directorios** (búsqueda, espacio en disco, sincronizar, índice, conflictos): nunca siguen
  enlaces simbólicos ni junctions.
- **Portapapeles**: al pegar solo se aceptan URL `file:`.
- **Comandos externos**: terminal integrada y comando inferior con comillas por intérprete (cmd/PowerShell/POSIX);
  `ShellExecuteW` para abrir archivos (UAC nativo, sin elevación automática).
- **Instalador**: por usuario, sin privilegios de administrador.

## Revisión de 2026-11-12 (funciones nuevas)

- **Comprimir a 7z / tar.gz**: los nombres van tras `-C carpeta`; los que empiezan por `-` o `@` se prefijan con `./`
  (bsdtar trata `@x` como "copiar las entradas del archivo x"). Probado con el `tar` real.
- **Abrir tar/7z/rar**: se añade un freno contra "tar bombs": si el disco temporal baja de 512 MB libres durante la
  extracción, se mata el proceso y se avisa (el ZIP ya tenía su control de tamaño irreal). Sigue sin `-P`
  (rutas absolutas y `..` rechazadas) y se borran los enlaces simbólicos extraídos.
- **Buscar actualizaciones**: solo bajo demanda; `curl` con `--proto =https`, tiempos límite, tope de 1 MB y
  solo `api.github.com`. La respuesta es dato no confiable: se lee `tag_name` y `html_url`, y la página solo se abre
  si es `https://github.com/...` sin credenciales. Nunca se descarga ni ejecuta nada.
- **Atajos personalizables**: guardados como texto de teclas; no admiten letras sueltas (chocarían con la escritura
  rápida) ni duplicados. Un valor corrupto en el archivo de ajustes solo produce una tecla sin efecto.
- **Textos de Qt en español**: `qtbase_es.qm` se incluye en los recursos del programa (no se lee del disco).

## Revisión de 2026-11-14 (renombrado, rehacer, tema, columnas)

Encontrado y corregido:
- **Renombrado múltiple sin protección**: a diferencia del renombrado simple, no consultaba `protectedPathReason` ni
  el aviso de «archivo comprimido abierto». Ahora se niega a renombrar unidades o carpetas del sistema marcadas y no
  actúa dentro de una copia de solo lectura de un archivo comprimido.
- **Buscar duplicados / carpetas vacías**: se podían enviar a la Papelera DLL duplicadas o carpetas vacías dentro de
  carpetas del sistema o de programas con una confirmación normal. Ahora, si algo marcado está en esa zona, la
  pregunta lo advierte y por defecto es «No» (igual que F8); las carpetas protegidas nunca se eliminan.
- **Carpeta temporal de archivos abiertos**: su nombre era predecible (`RayoCommander_zip_<pid>`), lo que en un
  `/tmp` compartido (Linux/macOS) permitía a otro usuario crearla antes o leerla. Ahora el nombre lleva un sufijo
  aleatorio y la carpeta es solo del propietario.

Revisado sin hallazgos:
- **Renombrar en el lugar / rehacer**: el nombre pasa por `invalidNameReason` (sin `/`, `..`, nombres reservados)
  y el origen por `protectedPathReason`; rehacer solo repite renombrados y movimientos ya permitidos, comprueba que
  el origen exista y que el destino no, y no sobrescribe nada.
- **Ajustes nuevos** (anchos de columna, tamaño de letra, etiquetas de la barra): se leen con límites estrictos; un
  valor corrupto se ignora.
- **Expresión regular del renombrado múltiple**: es del propio usuario; un patrón patológico puede congelar la
  ventana un rato (no hay efecto fuera del programa). Riesgo aceptado.
- **Pantalla de inicio**: solo muestra texto e imagen de los recursos.

## Riesgos aceptados / pendientes

- **Instalador sin firma digital**: SmartScreen mostrará "Editor desconocido". Requiere certificado de firma de código.
- **Sin actualizaciones automáticas**: solo hay aviso manual (Ayuda → Buscar actualizaciones); cada versión nueva se instala a mano.
- **Decodificadores de imagen de Qt**: las miniaturas y la vista previa abren imágenes de cualquier origen con los
  plugins de Qt (límite de 64 MB por archivo). Un fallo del decodificador sería un fallo de Qt; mantener Qt al día.
- **Rutas UNC**: navegar a `\\servidor\recurso` (o pegar archivos de allí) contacta con ese servidor y envía
  credenciales de Windows, como el Explorador; es una acción explícita del usuario.
- **Registro** (`rayocommander.log`): contiene rutas de archivos y mensajes de error, nunca contraseñas; se rota a 1 MB.
