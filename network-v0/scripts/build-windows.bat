@echo off
setlocal
cd /d "%~dp0\.."
if not exist build mkdir build
where cl >nul 2>nul
if errorlevel 1 goto mingw
cl /nologo /std:c++17 /EHsc /W4 /utf-8 src\host.cpp /Fobuild\host.obj /Febuild\host.exe /link ws2_32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /utf-8 src\client.cpp /Fobuild\client.obj /Febuild\client.exe /link ws2_32.lib
if errorlevel 1 exit /b 1
goto done
:mingw
where g++ >nul 2>nul
if errorlevel 1 (
  echo No C++ compiler found. Use x64 Native Tools Command Prompt for VS or install MinGW-w64.
  exit /b 1
)
g++ -std=c++17 -Wall -Wextra -Wpedantic src\host.cpp -o build\host.exe -lws2_32
if errorlevel 1 exit /b 1
g++ -std=c++17 -Wall -Wextra -Wpedantic src\client.cpp -o build\client.exe -lws2_32
if errorlevel 1 exit /b 1
:done
echo Built: build\host.exe and build\client.exe
