@echo off
cd /d "%~dp0"
cmake -S . -B build -A x64 || goto :e
cmake --build build --config Release --parallel || goto :e
echo LISTO: build\DragonViolinFX_artefacts\Release\VST3
:e
pause
