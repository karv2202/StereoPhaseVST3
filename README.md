# STEREO PHASE — JUCE / CMake VST3 project

Proyecto inicial para compilar un efecto VST3 mono-in / stereo-out en Windows mediante GitHub Actions.

## Qué incluye

- INPUT: ganancia aplicada antes de dividir la señal; afecta a ambas ramas.
- Ruta MID: señal mono original -> Mono Delay -> Mid Gain.
- Ruta paralela: duplicación mono -> retardos independientes Phase L / Phase R -> inversión de polaridad L/R opcional -> extracción Side -> Side Delay -> Side Gain.
- Suma estéreo: L = Mid + Side; R = Mid - Side.
- OUTPUT: ganancia después de la suma.
- LINK: al activarlo, Mono Delay y Side Delay quedan sincronizados al mismo valor.
- Medidores Peak MID, SIDE, L y R, con escala visual de -30 a 0 dB.
- Estado de parámetros guardado en el proyecto del DAW.

## Importante sobre la arquitectura

La rama paralela conserva la señal mono hasta después de los retardos/inversiones L/R. Después calcula Side = (L - R) / 2 y descarta Mid. La rama MID original no pasa por el procesamiento de creación Side.

Los retardos creativos son buffers internos y NO se declaran como latencia PDC del plugin. El plugin no llama a `setLatencySamples()` para los retardos creativos. La latencia técnica real del procesamiento es 0 muestras declaradas; los retrasos intencionales siguen apareciendo en la señal renderizada.

**Nota de diseño:** con los dos botones de inversión apagados y los retardos L/R iguales, Side será cero y la salida será mono centrada. Para generar Side, crea una diferencia entre L y R usando retardos distintos y/o invierte la polaridad de uno de los canales.

## Compilar en GitHub

1. Crea una cuenta en https://github.com si todavía no tienes una.
2. Crea un repositorio nuevo. Para mantener el código privado, elige Private.
3. Descomprime este proyecto y sube todos sus archivos a la raíz del repositorio.
4. Abre la pestaña **Actions** del repositorio.
5. Si GitHub pide habilitar Actions, acepta.
6. Ejecuta **Build Stereo Phase VST3** con **Run workflow**, o haz un push a `main` / `master`.
7. Espera a que el trabajo termine en verde.
8. Abre la ejecución y descarga el artefacto **StereoPhase-Windows-VST3**.
9. Descomprime el ZIP y copia la carpeta `Stereo Phase.vst3` a la carpeta VST3 de Windows, normalmente:
   `C:\Program Files\Common Files\VST3`
10. Reinicia FL Studio y busca **Stereo Phase** en el administrador de plugins.

GitHub Actions descarga JUCE durante la compilación; no hace falta instalar JUCE, CMake ni Visual Studio en tu PC para este flujo.

## Compilación local opcional

Se necesita CMake, un compilador C++ compatible y conexión a Internet para descargar JUCE:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --target StereoPhase_VST3
```

## Controles

- Input: -24 a +24 dB
- Mono Delay: 0 a 50 ms
- Side Delay: 0 a 50 ms
- Phase L Delay / Phase R Delay: 0 a 50 ms
- Invert L / Invert R: inversión de polaridad independiente
- Mid Gain / Side Gain: -60 a +12 dB
- Output: -24 a +24 dB

## Limitaciones conocidas de esta primera versión

- La entrada está configurada como mono y la salida como estéreo. El host debe admitir un efecto VST3 mono-in / stereo-out.
- LINK sincroniza los controles Mono Delay y Side Delay: al activarlo, Side Delay toma el valor de Mono Delay; después, mover cualquiera de los dos mueve el otro al mismo valor.
- Los medidores son Peak, no RMS ni correlación de fase.
- El proyecto necesita pruebas en la versión concreta de FL Studio y durante exportaciones offline antes de considerarse validado para uso final.
- No se ha ejecutado una compilación de este proyecto en este entorno; la primera compilación verificable será la de GitHub Actions.

## Licencia

JUCE se obtiene desde su repositorio oficial y está sujeto a sus propios términos de licencia. Revisa las condiciones vigentes de JUCE antes de distribuir comercialmente el plugin.


## KARV Stereo Phase UI revision
The editor uses a fixed 960 x 600 layout based on the approved blue reference.
The visible controls are Mid Gain, Mono Delay, Phase, Side Gain, Side Delay,
Mix, Output, Meter Speed and Link. The three meter groups are MID, SIDE and
STEREO (independent L/R bars). The plugin manufacturer metadata is KARV.

The single Phase parameter maps 0–180 degrees to a relative L/R time offset
referenced to 1 kHz (0–0.5 ms). This is a practical delay-based phase offset,
not a frequency-independent phase rotator. Mix controls the Side contribution.
