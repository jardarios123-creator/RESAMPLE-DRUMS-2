# Resample Kicks · VST3

Instrumento de percusión para el Channel Rack de FL Studio. Abre un archivo, compara las tomas del bombo con el resultado aislado, ajusta su duración y dispara el golpe con MIDI o expórtalo como WAV.

![Panel de Resample Kicks con una señal de prueba](docs/Panel.png)

**Esta carpeta contiene código fuente.** Los VST3 se generan en tu repositorio. Si recibiste el ZIP, abre primero `EMPIEZA-AQUI.html` en la carpeta extraída. La imagen se renderizó con el mismo panel y la misma geometría del editor, sin ejecutar FL Studio.

## 1. Compilar en tu GitHub

El flujo usa CMake y JUCE 8.0.12. No necesitas instalar un compilador en tu computadora si usas GitHub Actions. El servicio usa los minutos y los recursos disponibles en tu cuenta.

1. Crea un [repositorio vacío](https://github.com/new) llamado `Resample-Kicks`. Puedes elegir **Private**. Deja desactivada la creación de README, licencia y .gitignore.
2. **Con navegador**, abre la guía del ZIP. Incluye el texto exacto para crear el flujo si el navegador omite la carpeta oculta. **Con Git**, abre una terminal en la carpeta donde está este README, cambia TU_USUARIO por tu usuario y ejecuta los comandos de abajo. Escoge solo un método.
3. Confirma que en la raíz del repositorio figuren `CMakeLists.txt`, `Source`, `Assets`, `Tests` y `.github/workflows/build.yml`. El primer envío a main inicia la compilación. También puedes ir a **Actions → Compilar Resample Kicks → Run workflow → Run workflow**.
4. Abre la ejecución y baja hasta **Artifacts**. Descarga el ZIP correspondiente a tu sistema. El flujo conserva los resultados 14 días, salvo límites del repositorio.

```sh
git init -b main
git add .
git commit -m "Resample Kicks VST3"
git remote add origin https://github.com/TU_USUARIO/Resample-Kicks.git
git push -u origin main
```

Si no aparece la ejecución, comprueba que Actions esté habilitado y que el archivo YML esté en la rama predeterminada. Si aparece una X roja, abre el trabajo y busca el primer mensaje de error de compilación o la prueba que falló. El flujo no entrega el paquete de una plataforma cuando falla una de sus pruebas.

## 2. Instalar y abrir en FL Studio

Cierra FL Studio, extrae el ZIP de **Artifacts** y copia el paquete completo `Resample Kicks.vst3`. Conserva su estructura interna.

| Plataforma de destino | Archivo de GitHub Actions | Carpeta de destino |
| --- | --- | --- |
| Windows 10/11 de 64 bits, x64 | Resample-Kicks-Windows-x64.zip | `C:\Program Files\Common Files\VST3\` |
| macOS 11 o posterior, Apple Silicon e Intel | Resample-Kicks-macOS-Universal.zip | `~/Library/Audio/Plug-Ins/VST3/` |

En macOS, usa **Finder → Ir → Ir a la carpeta**. Se genera una firma local ad hoc, sin notarización ni certificado Developer ID. En Windows no se aplica Authenticode. Si el sistema bloquea la carga, revisa el origen del paquete y considera una compilación local. Conserva activas las protecciones del equipo.

En FL Studio, abre **Options → Manage plugins** y activa **Verify plugins**. Pulsa **Find installed plugins** o **Find more plugins**, según la versión. Busca **Resample Kicks** en los instrumentos y añádelo con el botón **+** del Channel Rack. Si no aparece, vuelve a escanear con **Rescan previously verified plugins** y revisa la ruta. [Manual de Image-Line](https://www.image-line.com/fl-studio-learning-content/fl-studio-online-manual/html/basics_externalplugins.htm)

## 3. Prueba de un minuto

1. Baja el volumen de escucha. Pulsa **ABRIR** y elige `Tests/Prueba-RK.wav` en esta carpeta. Es una señal de prueba de 6,218 segundos con ruido y dos clases de bombo sintético. El motor detectó siete repeticiones por clase en las pruebas de Linux. El orden A/B puede variar.
2. Pulsa **KICK A** y **KICK B**. Elige una **TOMA** para escuchar una de las cinco capturas disponibles. Al seleccionar una toma con la limpieza al 100 %, el plugin pasa a **ORIGINAL** para que se oiga la diferencia.
3. Alterna **ORIGINAL** y **AISLADO**. Usa **LIMPIEZA** para recuperar parte del ataque original cuando la separación lo atenúe. Todos los golpes de una familia comparten el mismo aislado.
4. Pulsa **ESCUCHAR**. Programa notas en el Piano Roll. Cualquier nota dispara el mismo tono y la velocidad controla el volumen. La nota siguiente corta la anterior con una transición muy corta.
5. Pulsa **GUARDAR WAV** o mantén presionado **ARRASTRAR** y suelta el archivo sobre la Playlist. Comprueba el ataque, la cola y la duración. Guarda el FLP y vuelve a abrirlo para comprobar que se recuperan las tomas.

## Controles

| Control | Uso |
| --- | --- |
| ABRIR o soltar archivo | WAV, AIFF, FLAC y MP3. Se lee un archivo cada vez. Espera a que acabe el análisis. |
| Pestañas verdes superiores | Arrástralas para recortar el inicio y el final. |
| Cuadrados claros inferiores | Arrastra horizontalmente para cambiar los milisegundos del fundido y verticalmente para ajustar su curva. |
| ENTRADA / SALIDA | Duración de los fundidos inicial y final. |
| NIVEL | De −36 a +6 dB. Si el medidor llega a 0 dBFS, baja el nivel para evitar recortes. |
| Doble clic / Mayús | Doble clic en una perilla para restaurarla o sobre la onda para reiniciar recorte y fundidos. Mantén Mayús al iniciar un giro para ajustes finos. |
| Medidor / LED MIDI | Pico de salida en dBFS con caída visual. El LED se enciende al recibir una nota. |
| ARRASTRAR | Escribe un WAV en la carpeta Música del usuario, dentro de `Resample Kicks/Exports`. Se conserva aunque se cancele el arrastre. Evita borrar archivos que estén en uso por un proyecto. |

## Alcance y limitaciones

- El archivo se analiza localmente en segundo plano. Los dos canales de una fuente estéreo se promedian a mono. El instrumento envía esa señal a ambas salidas. Un archivo con los graves fuera de fase puede perder parte del bombo al sumarse.
- Admite 8 a 192 kHz, de 5 ms a 60 millones de muestras por canal, unos 20 min 50 s a 48 kHz. Para ahorrar memoria y mejorar la detección, empieza con un fragmento de 8 a 16 compases con el mismo bombo.
- Se valoran hasta 256 ataques fuertes. El algoritmo agrupa hasta dos familias por correlación, afina la alineación en muestras y combina hasta 24 ataques por grupo mediante una transformada de Fourier por ventanas. Reduce frecuencias con poca coherencia entre tomas. La segunda familia necesita al menos dos coincidencias. Puede detectar otro sonido grave o perder golpes débiles y muy próximos.
- El análisis toma hasta un segundo por golpe y puede terminar antes del siguiente ataque. Las colas de subgraves largas pueden quedar recortadas. Con un solo golpe, solo se estima el ruido disponible justo antes del ataque. Un bajo, una voz o un hi-hat que coincida siempre con el bombo puede permanecer en el resultado.
- El WAV es PCM mono de 24 bits a la frecuencia de la fuente. El plugin usa la misma edición para exportar y reproducir. Para comparar en el DAW, usa velocidad 127, sin efectos, el mismo volumen y la misma frecuencia. A otra frecuencia se aplica interpolación cúbica.
- El estado guarda las tomas y el aislado, los controles y el nombre del archivo, sin incluir la pista entera. Cada nueva carga sustituye el análisis anterior una vez que termina. Es un instrumento de disparo único, sin afinación por tecla ni entrada directa desde el mezclador.
- Implementación independiente. No incluye código, muestras ni marcas gráficas de otros plugins. No se ha demostrado equivalencia sonora con un producto comercial. Usa material propio o autorizado.

## Desarrollo

Compilación manual desde la raíz, con Git, CMake 3.22 o posterior y acceso a GitHub para descargar JUCE. Para usar una copia local del framework agrega `-DFETCHCONTENT_SOURCE_DIR_JUCE=/ruta/a/JUCE` al comando de configuración.

**Windows, Visual Studio 2022 con la carga de trabajo de C++ de escritorio**

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

**macOS, con las herramientas de Xcode**

```sh
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --parallel 2
codesign --force --sign - --timestamp=none "build/ResampleKicks_artefacts/Release/VST3/Resample Kicks.vst3"
ctest --test-dir build -C Release --output-on-failure
```

Resultado en `build/ResampleKicks_artefacts/Release/VST3/`. Para probar únicamente el motor de audio sin descargar JUCE, configura con `-DRK_ENGINE_ONLY=ON`. Consulta [pruebas y comprobaciones](docs/Pruebas.md).

## Licencia y referencias

Se incluye la licencia **AGPL-3.0** del proyecto en [LICENSE](LICENSE). Se seleccionó la opción de código abierto de [JUCE](https://github.com/juce-framework/JUCE/tree/8.0.12). Antes de distribuir el plugin, revisa la licencia y los avisos del framework, sus componentes y el [SDK VST3](https://github.com/steinbergmedia/vst3sdk). Esta versión se preparó para compilarla en tu propia cuenta.

[Archivos en GitHub](https://docs.github.com/en/repositories/working-with-files/managing-files/adding-a-file-to-a-repository) · [Ejecutar el flujo](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/manually-run-a-workflow) · [Descargar resultados](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts) · [Referencia funcional](https://imperiumsounds.com/products/kick-clone)
