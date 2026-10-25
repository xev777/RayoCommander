# Empaquetar el instalador de Windows

Genera `RayoCommander-Setup.exe`: un instalador por usuario (sin privilegios de
administrador), autocontenido (no requiere que el usuario tenga Qt ni el runtime de
Visual C++ instalados aparte).

Requiere, además de lo que ya pide "Compilar" en el [README](../README.md): Inno Setup 6
(`winget install JRSoftware.InnoSetup`).

1. Compilar en modo Release:
   ```
   cmake --preset windows-msvc-release
   cmake --build --preset windows-msvc-release --target rayocommander_app
   ```
   (Se compila solo el target de la app, no los tests: `windeployqt` más abajo necesita
   las DLLs de Qt en el PATH para que el descubrimiento de tests de CTest funcione, y no
   vale la pena resolver eso para un preset que no se usa para desarrollo.)

   (Qt debe incluir el módulo de formatos de imagen para que el visor abra .tif/.webp: 
   `aqt install-qt windows desktop 6.7.2 win64_msvc2019_64 -O C:\Qt -m qtimageformats`.)

2. Reunir el ejecutable y sus dependencias en `build/deploy/windows`:
   ```
   New-Item -ItemType Directory -Force -Path build\deploy\windows
   Copy-Item build\windows-msvc-release\src\ui\rayocommander_app.exe build\deploy\windows\RayoCommander.exe
   & "$env:QT_DIR\bin\windeployqt.exe" --release --no-translations build\deploy\windows\RayoCommander.exe
   ```
   `--no-translations` porque el español es el texto fuente de la app (ver
   `TranslationManager`), no un catálogo `.qm` que haya que desplegar.

3. Copiar las DLLs redistribuibles del runtime de Visual C++ (despliegue "app-local",
   forma soportada por Microsoft de no exigir el instalador de VC++ Redistributable
   aparte) desde la carpeta Redist del propio Visual Studio Build Tools, por ejemplo:
   ```
   Copy-Item "<VC install>\Redist\MSVC\<version>\x64\Microsoft.VC143.CRT\*.dll" build\deploy\windows
   ```

4. Compilar el instalador:
   ```
   ISCC.exe packaging\windows\RayoCommander.iss
   ```
   Resultado: `installer_output\RayoCommander-Setup.exe`.

## Pendiente

Instaladores nativos para Linux (`.deb`/AppImage) y macOS (`.dmg`) — ver la sección
"Pendiente" del README.
