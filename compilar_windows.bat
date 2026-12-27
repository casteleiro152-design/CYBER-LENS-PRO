@echo off
echo ============================================
echo   Compilando CyberLens Pro (VST3 Windows x64)
echo ============================================
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if %errorlevel% neq 0 exit /b %errorlevel%

cmake --build build --config Release --target CyberLensPro_VST3 CyberLensTests --parallel
if %errorlevel% neq 0 exit /b %errorlevel%

echo Ejecutando pruebas automatizadas...
build\Release\CyberLensTests.exe
if %errorlevel% neq 0 exit /b %errorlevel%

echo.
echo Compilacion exitosa!
echo Plugin generado en: build\CyberLensPro_artefacts\Release\VST3\CyberLens Pro.vst3
pause
