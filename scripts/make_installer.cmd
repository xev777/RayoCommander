@echo off
rem Local dev helper: Release build -> refresh deploy folder exe -> Inno Setup installer.
rem Assumes build\deploy\windows already holds the Qt/VC++ DLLs (see docs\packaging.md steps 2-3).
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set PATH=C:\Qt\6.7.2\msvc2019_64\bin;%PATH%
cd /d %~dp0..
cmake --preset windows-msvc-release >nul && cmake --build --preset windows-msvc-release --target rayocommander_app 2>&1 | findstr /c:"error" /c:"FAILED" /c:"no work" /c:"Linking"
copy /y build\windows-msvc-release\src\ui\rayocommander_app.exe build\deploy\windows\RayoCommander.exe >nul
rem Re-run windeployqt so every Qt plugin present (incl. qtiff/qwebp from the qtimageformats module) is copied.
windeployqt.exe --release --no-translations build\deploy\windows\RayoCommander.exe >nul
if exist "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" ("%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" packaging\windows\RayoCommander.iss) else ("C:\Program Files (x86)\Inno Setup 6\ISCC.exe" packaging\windows\RayoCommander.iss)
