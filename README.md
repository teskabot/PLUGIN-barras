# BARRAS

Plugin VST3 que **transcribe en vivo** lo que cantás o rapeás en el canal donde lo ponés. Pensado para freestyle: tirás barras, y la letra va apareciendo, lista para editar.

- Corre **100 % en tu PC** con [whisper.cpp](https://github.com/ggml-org/whisper.cpp): sin internet (salvo para bajar el modelo una vez), sin cuentas, sin costos.
- No toca el audio: lo deja pasar tal cual.
- La letra se guarda **dentro del proyecto de Ableton**.

## Cómo se usa

1. Poné **BARRAS** como efecto en el canal de la voz (armado, con monitoreo en *In* o *Auto*).
2. La primera vez elegí un modelo y tocá **Descargar**.
3. Rapeá. Abajo ves lo que está escuchando en ese momento (gris); cuando hacés una pausa, la frase se escribe en la letra (aparece en verde y después queda en blanco).
4. Editá lo que quieras directo en el texto. **Copiar**, **Guardar .txt**, **Limpiar** (se deshace con Ctrl+Z), **A- / A+** para el tamaño.

| Botón de arriba | Qué significa |
|---|---|
| **Escuchando** | Transcribiendo. Tocalo para pausar. |
| **En pausa** | No escribe nada. Tocalo para seguir. |
| **Esperando REC** | Activaste "solo cuando el DAW graba" y Live no está grabando. |

Ajustes (icono de la derecha): modelo, idioma (Español / English / Auto), "solo cuando el DAW está grabando" y **vocabulario** (nombres o palabras que usás seguido, para que los escriba bien).

### Modelos

| Modelo | Archivo | Tamaño | Para qué |
|---|---|---|---|
| Rápido | ggml-base | 148 MB | PCs justas, menos preciso |
| Equilibrado (default) | ggml-small | 488 MB | Buen balance |
| Preciso | ggml-large-v3-turbo-q5_0 | 574 MB | Mejor calidad, más CPU |

Se guardan en `%APPDATA%\Barras\models` y los comparten todas las instancias.

## Cómo funciona

```
processBlock (audio thread) --mono--> FIFO sin locks
                                        |
              hilo de fondo: remuestrea a 16 kHz -> detector de voz por energía
                 - mientras hablás: cada ~0.9 s transcribe la frase parcial (rápido)
                 - pausa de 0.7 s (o 14 s seguidos, se corta en el punto más silencioso):
                   transcripción final, una barra por línea (corta en las comas/puntos de Whisper)
```

En español, Whisper recibe un **glosario de rap/trap argentino** (che, boludo, posta, laburo, guita, wacho, yuta, quilombo, fiaca, drip…) para escribir bien esas palabras, y después tu **Vocabulario** de los Ajustes. Si en algún momento recita el glosario o se traba repitiendo, esa frase se rehace sin él. Para agregar palabras al glosario: `glossary` en `Source/Transcriber.cpp`.

Un silencio largo (más de 4 s, o una pausa de la escucha) deja una línea en blanco: separa las tomas.

## Compilar

Proyecto independiente: la carpeta se puede mover a cualquier lado. JUCE y whisper.cpp se descargan solos la primera vez. Hace falta Visual Studio 2022/2026 con C++ (trae CMake).

Desde esta carpeta:

```bash
cmake -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target Barras_VST3
powershell -ExecutionPolicy Bypass -File install.ps1
```

Resultado: `build/Barras_artefacts/Release/VST3/Barras.vst3`.

La build es portable (AVX2, runtime de MSVC estático): sirve en cualquier PC con Windows de 64 bits de ~2015 en adelante. `-DBARRAS_NATIVE=ON` la optimiza solo para tu procesador (un poco más rápida, pero puede colgar el DAW en otras PCs).

## Instalador para compartir

```bash
powershell -ExecutionPolicy Bypass -File build_installer.ps1
```

Compila el plugin y arma `dist/BARRAS-Setup-<versión>.exe` con Inno Setup 6 (`winget install JRSoftware.InnoSetup`). La versión sale de `project(Barras VERSION …)` en el CMakeLists. El instalador:

- copia el VST3 a `C:\Program Files\Common Files\VST3` (si el DAW lo tiene abierto, ofrece cerrarlo),
- deja `LEEME.txt` (pasos en Ableton) y `THIRD_PARTY.txt` en `C:\Program Files\Barras`,
- no trae el modelo de voz: el plugin lo descarga la primera vez,
- al desinstalar pregunta si borrar los modelos descargados.

No está firmado: Windows muestra "Windows protegió su PC" → "Más información" → "Ejecutar de todas formas".

### Probar sin DAW

`barras_harness` le pasa un WAV al transcriptor en tiempo real (como lo haría el DAW) y muestra parciales y líneas con el tiempo en que aparecen:

```bash
cmake -B build -DBARRAS_BUILD_TESTS=ON
cmake --build build --config Release --target barras_harness
set BARRAS_DEBUG=1   (opcional: muestra cada resultado de Whisper y cuánto tardó)
build/barras_harness_artefacts/Release/barras_harness.exe toma.wav "%APPDATA%/Barras/models/ggml-small.bin" es
```
