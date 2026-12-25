# DRAGON VIOLIN FX (VST3) - DRAGON AUDIO

## Opcion A: compilar en GitHub (sin instalar nada)
1. Descomprime y sube TODO a un repositorio nuevo, incluida la carpeta oculta `.github`
   (con GitHub Desktop es lo mas facil).
2. Pestaña Actions > "Compilar Dragon VST3" > al terminar, descarga `DragonViolinFX-VST3`.

## Opcion B: compilar en tu PC
Instala Visual Studio 2022 (Desarrollo para escritorio con C++), CMake y Git.
Descomprime en `C:\DVFX` y abre `compilar_windows.bat`.

## Instalar
Copia la carpeta completa `DRAGON VIOLIN FX.vst3` a `C:\Program Files\Common Files\VST3\`.
En FL Studio: Options > Manage plugins > Find installed plugins.

## Uso
CC1 vibrato, CC11 expresion, CC64 sustain, pitch bend +-2 semitonos.
"Cargar WAV": elige uno o varios; pon la nota en el nombre (ej. `mi_violin_A4.wav`). Sin nota = C4.

## Sonidos y limites
- Muestras reales de VSCO 2 Community Edition (CC0): ensambles de violines y cellos, sostenidos.
- Chetra, Indian, Ethnic, Horror, etc. se logran con procesamiento (DSP), no son grabaciones de esas tecnicas.
- Probado en Linux (24 presets suenan). Falta probar en Windows y FL Studio.
- JUCE es AGPLv3 o licencia comercial: revisalo antes de vender el plugin.
