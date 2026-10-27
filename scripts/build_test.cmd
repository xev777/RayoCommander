@echo off
rem Local dev helper: loads MSVC env + Qt on PATH, builds, and runs the tests.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set PATH=C:\Qt\6.7.2\msvc2019_64\bin;%PATH%
cd /d %~dp0..
cmake --build --preset windows-msvc -- -j2 2>&1 | findstr /c:"error" /c:"FAILED" /c:"no work" /c:"Linking"
ctest --test-dir build/windows-msvc 2>&1 | findstr /c:"tests passed" /c:"Failed"
