# Verificación de Resample Kicks

## Ejecutado durante la preparación del proyecto

Se compiló el motor portátil con GCC 14.2 y C++17 en Linux x86-64. Se ejecutaron las pruebas en modo optimizado y con AddressSanitizer y UndefinedBehaviorSanitizer. La detección de fugas de LeakSanitizer quedó desactivada porque el entorno de ejecución usa trazado de procesos.

| Caso | Resultado observado |
| --- | --- |
| Archivo vacío, silencio, cancelación y bordes | Superado. Se incluyeron muestras de 5 ms y transitorios en los extremos. |
| Golpe aislado | Superado a 8, 44,1, 48, 96 y 192 kHz. |
| Dos familias sintéticas | Se detectaron 7 y 7 repeticiones a 44,1 y 48 kHz. |
| Interferencia grave sostenida | 16 golpes de una sola familia a 44,1, 48 y 96 kHz. |
| Doce repeticiones con ruido blanco | Reducción aproximada de 20 dB en el error cuadrático frente a la señal sintética conocida durante los primeros 200 ms, corrigiendo el desfase. No predice la reducción en una mezcla musical. |
| Audio, exportación y estado | Coincidencia con el WAV a 24 bits con una tolerancia de 0,0000002 por muestra al reproducir con ganancia MIDI unitaria a la frecuencia de origen. Se verificó el recorte, los fundidos y la recuperación del estado. |
| Actualización simultánea del audio | Se publicaron 20 000 cambios mientras un lector consultaba las muestras. |
| Interfaz | Se generó la vista previa con la geometría compartida de Scene.h y la placa PNG. La tipografía dinámica puede variar entre sistemas. |

Comando reproducible en Linux con un compilador C++17, desde la raíz del repositorio.

```bash
g++ -std=c++17 -O3 -Wall -Wextra -Wpedantic -ISource Tests/EngineTests.cpp Source/Engine.cpp Source/Analysis.cpp -pthread -o /tmp/rk-tests
/tmp/rk-tests
```

## Verificación nativa programada en GitHub Actions

El flujo compila el instrumento y ejecuta el motor portátil y el programa RKProbe antes de crear los ZIP. RKProbe comprueba la lectura WAV, el estado, la salida estéreo, el disparo MIDI en bloques de 64, 257 y 1024 muestras a tres frecuencias, una captura interna del editor, el escaneo y la instancia del módulo VST3 compilado. La prueba de carga ejecuta un bloque en silencio sin una muestra. La prueba de audio con muestra usa la clase del procesador directamente. En Mac se inspeccionan las dos arquitecturas del binario y se ejecuta en la arquitectura del servidor.

Estas pruebas nativas quedaron pendientes de ejecución en GitHub. Tampoco se ejecutó FL Studio durante la preparación del ZIP.

## Prueba manual en el equipo de producción

- [ ] FL Studio reconoce el VST3 como instrumento. Cambia el tamaño del editor y comprueba la alineación de los marcadores.
- [ ] Abre Tests/Prueba-RK.wav y compara ambos tipos de bombo. Comprueba MIDI y velocidad. Prueba notas coincidentes y sucesivas.
- [ ] Importa un WAV propio con el botón y después por arrastre. Prueba un archivo estéreo y un MP3.
- [ ] Compara original, aislado y mezcla al 50 %. Comprueba los fundidos y el final del golpe.
- [ ] Exporta un WAV y arrastra otro a la Playlist. Verifica que sigan disponibles después de guardar y volver a abrir el FLP.
- [ ] Comprueba reproducción y render offline a 44,1 y 48 kHz. Si la vista previa en reposo no se oye, prueba una nota MIDI y revisa Smart Disable en el wrapper del instrumento.
- [ ] Comprueba la recuperación del estado después de cambiar la ubicación de una copia de prueba del audio fuente.

## Regenerar los recursos opcionales

Los recursos necesarios ya están en el repositorio. Los scripts gráficos requieren Node.js, el paquete sharp y las fuentes Liberation Sans y Liberation Serif. No intervienen en la compilación normal.

```bash
node Tools/Panel.cjs
g++ -std=c++17 -O2 -ISource -ITests Tools/Preview.cpp Source/Engine.cpp Source/Analysis.cpp -pthread -o /tmp/rk-preview
/tmp/rk-preview > /tmp/rk-front.svg
node Tools/Preview.cjs /tmp/rk-front.svg
g++ -std=c++17 -O2 -ISource -ITests Tools/Fixture.cpp Source/Engine.cpp Source/Analysis.cpp -pthread -o /tmp/rk-fixture
/tmp/rk-fixture Tests/Prueba-RK.wav
```
