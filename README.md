# VAIVEN — Voice Chopper (VST3)

Plugin para FL Studio (Windows) para hacer **tartamudeos, reversas y ecos de voz** ("E E E E ESTAMOS BI BI BI BIEN") sincronizados al BPM del proyecto, con **FX finales** (teléfono, saturación, chorus, flanger, phaser, bitcrush, reverb, delay). Elegís una sílaba, suena el corte, y **arrastrás el WAV al Playlist**.

## Workflow rápido

1. Poné Vaiven como efecto en el canal de la voz y dale play al tema. Ves el **espectro en vivo** y la onda de lo último que sonó (4 / 8 / 16 / 30 s).
2. **CAPTURAR** congela esa ventana. El plugin detecta solo el **inicio de cada sílaba** y los marca sobre la onda.
3. **Un clic** sobre la onda elige esa sílaba. Suena enseguida el corte ("E E E E ESTAMOS").
4. Para tartamudear en más de un lugar: **arrastrá** un rango que cubra varias sílabas y **hacé clic en los marcadores** donde quieras el corte (se marcan con "E E"). Otro clic lo saca.
5. Ajustá estilo, largo del corte, repeticiones, pitch, reversa. Todo se re-renderiza y suena solo.
6. Pestaña **FX**: prendé los que quieras y elegí si se aplican a **todo**, **solo a los cortes** o **solo a la voz original**.
7. **ARRASTRAR WAV** → soltalo en el Playlist (estéreo 24-bit, largo exacto en la grilla del BPM). `GUARDAR` lo guarda donde quieras.

## La onda

| Acción | Qué hace |
|---|---|
| Clic | Elige la sílaba entre dos marcadores |
| Arrastrar | Elige un rango (se pega a los marcadores si **IMAN** está prendido) |
| Arrastrar un borde / el interior | Ajusta o mueve la selección |
| Clic en un marcador (dentro de la selección) | Activa / desactiva un corte ahí |
| Clic derecho | Agrega un marcador manual (o quita uno manual) |

## Estilos

| Estilo | Resultado |
|---|---|
| **Tartamudeo** | `E E E E ESTAMOS`: repite el inicio del punto y sigue la palabra |
| **Eco final** | `ESTAMOS MOS MOS MOS`: la palabra y después repite su final |
| **Reversa** | una reversa que desemboca en la palabra (swell hacia el ataque) |
| Vaivén / Shuffle / Gate | trabajan sobre toda la selección (adelante-atrás, orden al azar, corte on/off) |

## Controles

- **Largo del corte**: duración de cada repetición en grilla (1/4 … 1/32, tresillos, compases).
- **Repeticiones**: cuántas veces se repite (1–16). En Reversa define el largo (repeticiones × largo).
- **Pitch**: normal, arriba/abajo, escalera (sube/baja en cada repetición), alternado, aleatorio. **Semitonos** define cuánto.
- **Reversa** (por repetición): ninguna, alternadas, última, todas.
- **Rampa**: cuánto baja el volumen a lo largo de las repeticiones.
- **Sensib.**: cuántos marcadores detecta. **Iman**: la selección se pega a los marcadores. **En borde**: pone también un corte al borde de la selección.
- **Dado**: nueva semilla (shuffle y pitch aleatorio).
- 22 presets (menú + flechas).

El BPM se lee del host. Cada corte agregado se suma en la grilla, así que el WAV mide "la sílaba + los cortes": ubicalo para que la sílaba caiga donde la querés.

## Compilar

Necesitás CMake ≥ 3.22 y Visual Studio (Windows). JUCE se descarga solo.

```
cmake -S . -B build -DVAIVEN_FORMATS="VST3"
cmake --build build --config Release
```

El plugin queda en `build/Vaiven_artefacts/Release/VST3/Vaiven.vst3` (carpeta). Copiala a `C:\Program Files\Common Files\VST3\` y en FL: *Options → Manage plugins → Find installed plugins*.

### Con GitHub Actions

Cada push compila y deja `Vaiven-Windows.zip` en **Actions → (corrida) → Artifacts**. Es un zip dentro de otro zip: descomprimí dos veces hasta ver la carpeta `Vaiven.vst3`.

## Tests

```
g++ -std=c++17 -O1 -o engine_test tests/engine_test.cpp && ./engine_test        # motor
cmake -S . -B build -DVAIVEN_BUILD_TESTS=ON                                     # flujo completo (Linux + Xvfb)
```

## Tips para FL Studio

- Si al tocar `ESCUCHAR` con el tema parado no suena nada, desactivá **Smart disable** en el engranaje del plugin.
- Si el silencio dura más de 1.5 s, Vaiven congela la captura para no perder lo último que sonó.
- El WAV de arrastre se guarda en `%TEMP%\Vaiven`.

## Estructura

```
Source/ChopEngine.h      motor: puntos, tartamudeo/eco/reversa, detección de sílabas, presets (sin JUCE)
Source/FxChain.h         FX finales (offline)
Source/PluginProcessor.* captura en tiempo real, parámetros, preview, BPM del host
Source/PluginEditor.*    interfaz: espectro, onda con marcadores, pestañas CORTES / FX
tests/                   tests del motor y del flujo completo
```
