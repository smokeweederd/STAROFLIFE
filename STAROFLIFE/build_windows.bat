@echo off
echo === STAROFLIFE: building VST3 ===

where cmake >nul 2>nul
if errorlevel 1 goto nocmake
where git >nul 2>nul
if errorlevel 1 goto nogit

cmake -B build -A x64
if errorlevel 1 goto cfgfail
cmake --build build --config Release --parallel
if errorlevel 1 goto buildfail

echo.
echo DONE. The plugin is here:
echo   %CD%\build\StarOfLife_artefacts\Release\VST3\STAROFLIFE.vst3
echo Copy the whole folder STAROFLIFE.vst3 to  C:\Program Files\Common Files\VST3
pause
exit /b 0

:nocmake
echo CMake was not found on this computer.
echo Install CMake (cmake.org) and Visual Studio Community with "Desktop development with C++", then run this file again.
echo EASIER: build it on GitHub without installing anything. See README.txt, method A.
pause
exit /b 1

:nogit
echo Git was not found. Install Git for Windows (git-scm.com), then run this file again.
echo EASIER: build it on GitHub without installing anything. See README.txt, method A.
pause
exit /b 1

:cfgfail
echo Configure failed. Visual Studio with "Desktop development with C++" is required.
echo EASIER: build it on GitHub. See README.txt, method A.
pause
exit /b 1

:buildfail
echo Build failed. Copy the error text above and send it to me.
pause
exit /b 1
