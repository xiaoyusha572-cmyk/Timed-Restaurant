@echo off
setlocal
cd /d "%~dp0\.."
call network-v0\scripts\build-windows.bat
if errorlevel 1 exit /b 1
if not exist enemy-v0\build mkdir enemy-v0\build
where cl >nul 2>nul
if errorlevel 1 goto mingw
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /Ienemy-v0\include enemy-v0\src\demo.cpp /Foenemy-v0\build\demo.obj /Feenemy-v0\build\enemy_demo.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /Ienemy-v0\include enemy-v0\tests\fixed_attack_test.cpp /Foenemy-v0\build\test.obj /Feenemy-v0\build\enemy_test.exe
if errorlevel 1 exit /b 1
goto done
:mingw
g++ -std=c++17 -Wall -Wextra -Wpedantic -Ienemy-v0\include enemy-v0\src\demo.cpp -o enemy-v0\build\enemy_demo.exe
if errorlevel 1 exit /b 1
g++ -std=c++17 -Wall -Wextra -Wpedantic -Ienemy-v0\include enemy-v0\tests\fixed_attack_test.cpp -o enemy-v0\build\enemy_test.exe
if errorlevel 1 exit /b 1
:done
echo V0 build complete: network-v0\build and enemy-v0\build
