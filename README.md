# STUTER.byMatoo

Plugin VST3 para Windows (Ableton Live 12): soltás un sonido y te devuelve un **fill de stutter a tempo**
listo para arrastrar al arreglo.

- Grilla 1/2 a 1/32 con tresillos, siempre al tempo de Ableton.
- Rampa de velocidad por etapas (x2, x4, x8) y rampa de tono (±12 semitonos).
- KEY: afina el zumbido de las repeticiones rápidas (20 Hz o más) a la nota elegida.
- Fades sin clicks, paneo alternado, elección del golpe (anterior / siguiente).
- Escuchar original y resultado, arrastrar a Ableton o exportar WAV.

Descarga: [Releases](../../releases). Instalación y uso: [INSTALAR.txt](INSTALAR.txt).

## Compilar

JUCE 8 + CMake. GitHub Actions compila, corre las pruebas (`Tests/StuterTest.cpp`), guarda capturas de la
interfaz y valida con pluginval (strictness 10). Con un tag `v*` publica el release.

```
cmake -B build -A x64 -DSTUTER_BUILD_TESTS=ON
cmake --build build --config Release --target StuterByMatoo_VST3 StuterTest
```
