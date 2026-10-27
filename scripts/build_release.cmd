@echo off
rem Local dev helper: builds only the Release app (used to measure memory with optimisations on).
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set PATH=C:\Qt\6.7.2\msvc2019_64\bin;%PATH%
cd /d %~dp0..
cmake --preset windows-msvc-release >nul && cmake --build --preset windows-msvc-release --target rayocommander_app -- -j2 2>&1 | findstr /c:"error" /c:"FAILED" /c:"no work" /c:"Linking"
