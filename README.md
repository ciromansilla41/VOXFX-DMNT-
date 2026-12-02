# VAIVEN — Voice Chopper (VST3)

Plugin para FL Studio (Windows) que **escucha lo que pasa por el canal en tiempo real**, te deja elegir una parte de la voz (o del beat) y la **choppea sincronizada al BPM del proyecto**: vaivén (adelante/atrás), stutter, reverse echo, reverse swell, shuffle y gate. Cuando te gusta, **arrastrás el WAV directo al Playlist**.

## Workflow

1. Poné Vaiven como efecto en el canal de la voz (Mixer) y dale play al tema.
2. Arriba ves el **espectro en vivo** y la **onda de los últimos segundos** (4 / 8 / 16 / 30 s, combo `CAPTURA`).
3. Apretá **CAPTURAR** para congelar esa ventana.
4. **Arrastrá sobre la onda** para elegir la parte. Los bordes se pueden ajustar y la selección se puede mover. Se muestra el largo en segundos y en beats.
5. Suena el chop solo (`ESCUCHAR`, `LOOP`). Cambiá preset, estilo, pitch, división, cantidad de cortes, decay. `DADO` cambia la semilla (shuffle / pitch aleatorio).
6. **ARRASTRAR WAV** → soltalo en el Playlist. El archivo es estéreo 24-bit, a la frecuencia del proyecto, con el largo exacto en el BPM del proyecto. `GUARDAR` lo guarda donde quieras.
7. `VOLVER A LIVE` para elegir otra parte.

## Parámetros

| Control | Qué hace |
|---|---|
| Estilo | Vaiven, Stutter, Reverse Echo, Reverse Swell, Shuffle, Gate Chop |
| Pitch | Normal, Arriba, Abajo, Escalera arriba/abajo, Alternado, Aleatorio |
| División | Duración de cada corte en subdivisiones del BPM (1/4, 1/8, 1/16, 1/32, tresillos, 1 y 2 compases) |
| Cortes | Cuántos cortes (1–32) |
| Semitonos | Cantidad de pitch (1–24 st) |
| Decay | Cuánto baja el volumen a lo largo de los cortes |
| Presets | 14 de fábrica (menú + flechas `<` `>`) |

El BPM se lee del host automáticamente (se ve arriba a la derecha).

## Compilar

Necesitás CMake ≥ 3.22 y Visual Studio 2022 (Windows). JUCE se descarga solo.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

El plugin queda en `build/Vaiven_artefacts/Release/VST3/Vaiven.vst3`. Copialo a `C:\Program Files\Common Files\VST3\` y en FL Studio hacé *Options → Manage plugins → Find installed plugins*.

### Con GitHub Actions (sin instalar nada)

Al hacer push, el workflow `Build VST3 (Windows)` compila y deja un `Vaiven-Windows.zip` en la pestaña **Actions → Artifacts**. Si subís un tag (`git tag v1.0.0 && git push --tags`) también lo publica en **Releases**.

## Tests

```
g++ -std=c++17 -O1 -o engine_test tests/engine_test.cpp && ./engine_test     # motor de chops
cmake -S . -B build -DVAIVEN_BUILD_TESTS=ON                                  # test de flujo completo (Linux + Xvfb)
```

## Tips para FL Studio

- Si al tocar `ESCUCHAR` con el tema parado no suena nada, desactivá **Smart disable** en el engranaje del plugin (Wrapper → Processing).
- Si el silencio dura más de 1.5 s, Vaiven congela la captura para no perder lo último que sonó.
- El WAV de arrastre se guarda en la carpeta temporal del sistema (`%TEMP%\Vaiven`).

## Estructura

```
Source/ChopEngine.h      motor de chops (C++ puro, sin JUCE)
Source/PluginProcessor.* captura en tiempo real, parámetros, preview, BPM del host
Source/PluginEditor.*    interfaz: espectro, ondas, presets, arrastrar WAV
tests/                   tests del motor y del flujo completo
```
