@echo off
rem Re-extracts every tr() string into translations\rayocommander_en.ts. New strings come out as
rem "unfinished": translate them (the catalog test fails until none is left), then rebuild.
set PATH=C:\Qt\6.7.2\msvc2019_64\bin;%PATH%
cd /d %~dp0..
lupdate src -ts translations\rayocommander_en.ts -no-obsolete
findstr /c:"unfinished" translations\rayocommander_en.ts >nul && echo HAY TEXTOS SIN TRADUCIR en translations\rayocommander_en.ts
