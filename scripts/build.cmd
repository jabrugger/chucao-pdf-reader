@echo off
setlocal
rem Compila Release x64 con CMake (CMakeLists.txt es la unica definicion del build)
rem y deja los ejecutables, sus PDB y las DLL en build\.
cd /d "%~dp0.."
set "CMAKE="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto PathCMake
rem Preferir el CMake de Visual Studio: siempre conoce la version instalada.
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`) do set "CMAKE=%%I"
if defined CMAKE goto Build
:PathCMake
for /f "delims=" %%I in ('where cmake.exe 2^>nul') do if not defined CMAKE set "CMAKE=%%I"
if defined CMAKE goto Build
echo Falta CMake. Instalar "Desarrollo para el escritorio con C++" desde Visual Studio Installer.
exit /b 1

:Build
"%CMAKE%" -S . -B build\cmake -A x64 "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE=%CD:\=/%/build"
if errorlevel 1 exit /b 1
"%CMAKE%" --build build\cmake --config Release --parallel
if errorlevel 1 exit /b 1
echo Compilacion completada: build\Chucao.exe
exit /b 0
