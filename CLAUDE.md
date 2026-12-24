# Marea: notas para Claude Code

**Marea** es un reloj de pulsera con esferas animadas y apps propias, sobre la **Waveshare ESP32-S3-Touch-AMOLED-2.06** (AMOLED 410×502, táctil, batería, RTC, acelerómetro, altavoz, microSD). Tiene una app Android que se queda conectada por Bluetooth mientras el reloj está cerca y actualizaciones por internet (desde el móvil, o por WiFi sin él). El WiFi solo existe en el modo actualización.

- **Repositorio público:** https://github.com/CarlosNS/c6-fx-clock (GPL-3.0-or-later). El nombre viene del primer reloj, con un ESP32-C6, que ya no se usa ni se mantiene.
- **Plan en curso:** [docs/PLAN-marea.md](docs/PLAN-marea.md). Siguiente gran proyecto, aún sin empezar: la tienda de esferas, [docs/PLAN-tienda.md](docs/PLAN-tienda.md). Históricos: `docs/PLAN-s3.md` (paso del C6 a la S3) y `docs/PLAN-bluetooth.md`.
- **Estilo visual del sistema:** «Marea Solsticial» (pixel art nocturno junto al mar), resumido en `docs/PLAN-marea.md`. Cada esfera tiene su propio estilo.
- **Documentación de usuario y de desarrollo:** la wiki, cuyo código fuente está en `docs/wiki/`.

## Normas del dueño (obligatorias)

- **Todo en español:** respuestas, lista de tareas, resúmenes, documentación y mensajes de commit. Los comentarios del código están en inglés; mantén ese estilo.
- **Commits:** autor `CarlosNS <19167897+CarlosNS@users.noreply.github.com>`, ya configurado en el repositorio. **Nunca** escribas el correo personal del dueño en ningún archivo del repositorio. Termina cada commit con la línea `Co-Authored-By` que indique el sistema.
- **Publicar** necesita permiso explícito **cada vez**: `tools/release.py` (GitHub Pages, manifiesto que leen los relojes y releases) y `tools/publish_wiki.py`. Hacer push a `main` también se pregunta, salvo que el dueño ya lo haya pedido en esa tarea.
- **Esferas:** las nuevas van **siempre al final** de `fx_list`, porque los relojes guardan el número de la esfera elegida. Nunca reordenes. Para quitar una, se **retira** (entrada `.retired`, ver la guía) y su número no se reutiliza. Retiradas para siempre: WiFi (9), El grito (10), Acuario (16) y Cuento (20); el dueño no quiere dedicarles más tiempo. Usa `python tools/new_face.py` y sigue la guía de la wiki `Crear-una-esfera.md`, que el dueño quiere completa y al día.
- **Documentación:** cada cambio visible para el usuario se documenta en el README, en `docs/wiki/` y en `CHANGELOG.md`.
- **Derechos:** nada de arte, marcas ni personajes copiados. Solo obras de dominio público o inspiración libre (ver THIRD-PARTY-NOTICES.md).

## Estructura

| Ruta | Qué es |
|---|---|
| `src/` | Firmware (ESP-IDF 5.5 con PlatformIO). Detalle en la wiki, página `Arquitectura.md` |
| `src/board.h`, `src/board.c` | Pines y arranque de la placa: bus I2C, AXP2101, táctil, acelerómetro |
| `src/lcd_co5300.c` | Pantalla: QSPI a 80 MHz, búferes en PSRAM, envío en el núcleo 1. Lienzos: nativo 410×502 (sistema, Plasma), ancho 274×336 ×1,5 (las demás esferas) y el antiguo 172×320 (ya sin uso) |
| `src/pmu_axp2101.c`, `src/rtc_pcf85063.c`, `src/touch_ft3168.c`, `src/imu_qmi8658.c`, `src/i2c_bus.c` | Batería, reloj de hardware, táctil, acelerómetro y bus I2C |
| `src/fx_*.c`, `src/fx_common.c` | Esferas y su catálogo `fx_list` (`FX_COUNT` en `fx.h`) |
| `src/settings.c` | Tabla de ajustes: una línea da orden, guardado en NVS y campo en el estado JSON |
| `src/control.c` | Órdenes de texto, iguales por Bluetooth y por la consola serie (`control.h` las lista) |
| `src/update.c`, `src/upd_ui.c`, `src/net.c` | Modo actualización (el único con WiFi): manifiesto, HTTPS y SHA-256; las pantallas (redes, teclado, oferta, resultado) cuando lo pide el reloj (`update here`, *Ajustes → Sistema → Actualizar por WiFi*); y el WiFi (red guardada en NVS, escaneo, nodos de malla sin IP) |
| `src/index.html`, `src/transport.js` | Página de control, dentro de la app (o por Web Bluetooth desde `http://localhost`); ya no va en el firmware. Secciones con `#` (Inicio, Esferas, Alarmas, Archivos, Ajustes), estilo Marea Solsticial, español/inglés con `data-en` y `tr()` |
| `src/web/` | Vistas previas (`fxN.webp`, `alarmN.webp`, con `tools/web_previews.py`, que captura por la consola serie) y fuentes de la página; la app copia la carpeta |
| `src/thumbs/` | Miniaturas del selector de esferas (`fxN.jpg`, 200×245), hechas desde las vistas previas con `tools/face_thumbs.py` (`web_previews.py` lo lanza); van en `web.pack` (lo genera `tools/web_pack.py` al compilar) como `thumb/fxN.jpg`; `web_assets.c` las busca |
| `android/` | App Kotlin «Marea» (paquete `io.github.carlosns.c6clock`, que no cambia para que se actualice sobre la instalada) |
| `tests/` | pytest por fases (`tests/README.md`), con `clocklib/` como código compartido |
| `tools/` | `new_face.py`, `ble_shot.py`, `ble_console.py`, `bootlog.py`, `release.py`, `publish_wiki.py`, `build_webflasher.py`, `gen_fonts.py`, `make_fonts.py`, `web_pack.py` (lo lanza PlatformIO), `web_previews.py`, `face_thumbs.py`, `social_preview.py` (la imagen al compartir el repositorio y cabecera del README, `docs/img/social.png`, desde las capturas en inglés de `docs/img/social/`; se sube a mano en *Settings → Social preview*) |
| `src/sys.c`, `src/ui.c`, `src/app_*.c` | Sistema (vistas, gestos, lanzador), estilo Marea Solsticial y apps |
| `src/usbdisk.c` | Modo USB: la microSD como disco (TinyUSB, `src/idf_component.yml`) |
| `src/store.c` | Memoria propia del reloj: LittleFS (`joltwallet/littlefs`) en la partición `storage` (~18 MB), en `/st`. Guarda Mis esferas. Todas las operaciones van en su propia tarea con pila interna |
| `src/voice.c`, `android/.../Voice.kt`, `VoiceCommands.kt` | Órdenes de voz: el reloj graba (ES7210, `audio.c`) y manda IMA ADPCM; la app usa el reconocedor de Android con `EXTRA_AUDIO_SOURCE` e interpreta la frase |
| `src/art.c` | Lienzo de pixel art de 137×168 (cada píxel, 2×2 del lienzo ancho) para las esferas dibujadas así: Engranajes y Disfruta |
| `tools/sculpt/`, `src/fx_sculpt_art.h` | El arte de El escultor (esfera 26): `arte.py` (fondo y escultor en pixel art), `foto.py` (la estatua desde las fotos de museo de `fotos/`) y `to_c.py`, que lo pasa a `fx_sculpt_art.h`. Vuelve a lanzarlos si cambias el arte |
| `tools/coloso_art.py`, `src/fx_coloso.c` | Coloso (esfera 14): la escena se calcula por trazado de rayos en el PC y se guarda en `src/coloso.z` (mapas comprimidos, 79 KB) y `src/fx_coloso_art.h`; el reloj dibuja con ellos cualquier minuto. Vuelve a lanzarlo si cambias la escena |
| `tools/metal_art.py`, `src/fx_metal_art.h` | Las escenas de Trueno y peluches (esfera 27) pintadas en pixel art: formas suaves con volumen, rampas de tonos, tramado y contornos; el generador escribe imágenes con paleta (RLE) y `fx_metal.c` anima encima. Vuelve a lanzarlo si cambias una escena |
| `src/fx_custom.c`, `src/webapp/`, `android/.../CustomFaces.kt` | Mis esferas (esfera 28): fondo de la memoria del reloj y hora configurable; el editor de la app (`miesferas.js`, solo en la app) y la copia en el móvil. `tools/font_atlas.py` genera `src/webapp/fuentes.png/json` con las fuentes del firmware: regenéralo si cambias una fuente |
| `tools/app_icon.py` | Pinta el icono de la app en pixel art y escribe sus vectores (`ic_launcher_*`, `ic_stat_marea` en `android/.../res/drawable/`) y el favicon de `src/index.html` y `webflasher/index.html`. Vuelve a lanzarlo si cambias el dibujo |
| `src/web/novedades.json` | Tablón de novedades de Inicio, de la versión más nueva a la más vieja; `release.py` lo copia a GitHub Pages. Añade una entrada en cada versión |

## Compilar, flashear y probar (Windows)

```bash
PIO="$USERPROFILE/.platformio/penv/Scripts/pio.exe"
"$PIO" run                          # compilar (en limpio, unos 5 min)
"$PIO" run -t upload                # flashear por COM7
python tools/bootlog.py             # reinicia el reloj por RTS y muestra su arranque
python tools/build_webflasher.py    # imágenes marea.bin / marea-ota.bin (instalador web, tests de actualización)
cd tests && python -m pytest -m now   # unitarios
```

- `pio run` tarda varios minutos en limpio: lánzalo en segundo plano y espera el aviso. No hagas sondeos con `sleep`.
- **Abrir COM7 no reinicia el reloj.** `tools/bootlog.py` y `SerialSession` lo reinician por RTS (en Windows hay que reescribir DTR para que `usbser.sys` mande el cambio).
- **Si cambias `sdkconfig.defaults`, borra `sdkconfig.s3amoled`** para que se regenere.
- **Consola serie:** acepta cualquier orden de `control.h` (`status`, `fx 3`, `mode update`, `time <epoch> <ms>`, `dbgtime h m`) y las suyas: `tap x y` (un toque, también en modo actualización), `alarms`, `sershot`, `batlog`, `pm`… Úsala desde `tests/clocklib/board.py` con `SerialSession`.
- **Probar la actualización por WiFi:** `python tests/update/update_server.py webflasher/marea-ota.bin` sirve manifiestos de prueba (`good` dice 9.9.9 con la misma imagen; `same`, `badsha`…) y `update here http://<IP del PC>:8770/good.json` por la consola lanza el flujo interactivo contra él; se maneja con `tap` y `sershot`.
- **Las órdenes guardan los ajustes del reloj:** restaura lo que cambies (esfera, `fxoff`, `auto`, `aon`…).
- **Capturas:** `python tools/ble_shot.py` por Bluetooth (el lienzo de la esfera) o la orden `sershot` por la consola serie: el último fotograma en filas hexadecimales (RGB565 en el orden del panel; `tools/web_previews.py` lo convierte).
- **Herramientas:** JDK 21 en `%LOCALAPPDATA%\DevTools\jdk-21.0.13+9` (pon `JAVA_HOME` antes de `android\gradlew.bat`), Android SDK en `%LOCALAPPDATA%\Android\Sdk` y `gh` en `%LOCALAPPDATA%\Programs\gh\bin\gh.exe`. `build_webflasher.py` se ejecuta con el `python` del sistema, que trae esptool.
- **App:** cada versión publicada necesita un `versionCode` mayor. La clave de firma está en `%USERPROFILE%\.c6clock\`; si se pierde, habrá que desinstalar la app para actualizar. Para `adb install`, el móvil (POCO F7, HyperOS) necesita «Instalar vía USB» y que alguien toque «Instalar».

## Rarezas conocidas

- **Esquinas redondeadas:** radio de unos 120 px (`BOARD_LCD_CORNER_R`), y los 2 px exteriores de cada borde pueden no verse. Ten en cuenta siempre esa zona perdida al colocar cualquier cosa.
- **RAM interna:** es lo que se agota. Sin el WiFi en el modo normal quedan unos 87 KB libres al arrancar (`Free heap after start`; con WiFi eran unos 13 KB). Lo grande va a la PSRAM, incluidos los búferes de NimBLE (y los de WiFi y TLS en el modo actualización).
- **Arrays `static` de las esferas, a la PSRAM** con `EXT_RAM_BSS_ATTR` (o reservados en `enter()`): unos pocos KB de más en RAM interna bastan para que la microSD deje de leer (`sdmmc_send_cmd_send_scr: not enough mem`). Pasó el 21/11/2026 con Globos (6 KB): al arrancar quedaban 8,7 KB libres en vez de unos 14 KB. Mira la línea `Free heap after start` de `tools/bootlog.py` tras añadir una esfera.
- **microSD y RAM interna:** el driver de la tarjeta necesita memoria DMA; si le das un búfer en PSRAM, pide uno interno tan grande como toda la transferencia, y con el Bluetooth en marcha quedan unos 20 KB. Lee y escribe archivos grandes a trozos con `s_io` (`app_files.c`, `sd_read_file`/`sd_write_file`) y monta la tarjeta antes de reservar memoria (`sd_hold`).
- **Nada de «Service Changed»:** el reloj no lo manda nunca. Al llegar mientras Android negociaba el MTU desordenaba la cola ATT de su pila («command queue out of sync») y la app no conectaba en un minuto o más tras cada actualización. Si cambias los servicios o características, añade la nueva a la comprobación de `onServicesDiscovered` (`ClockBle.kt`): cuando falta una, la app tira la caché de Android y vuelve a leerlos.
- **La OTA por Bluetooth corre en `ble_worker`**, no en una tarea propia: una pila de 8 KB nueva no cabe en la RAM interna troceada (el bloque libre más grande ronda los 7,5 KB), y escribir en la flash exige pila interna. Mientras dura, el worker no lee órdenes; `ota abort`/`file abort` las atiende directamente `clock_access`.
- **Fallo de ESP-IDF 5.5.0:** `vStreamBufferDeleteWithCaps` libera dos veces (llama a `vSemaphoreDelete` y luego libera otra vez) y corrompe el montón. No la uses: `bleota.c` tiene un stream buffer estático que se reutiliza (`sb_get`).
- **Doble búfer:** `fb` trae el fotograma de hace dos, así que cada esfera debe repintar todos los píxeles.
  Excepción: Coloso recuerda qué pintó en cada búfer y repinta solo eso (copiar la imagen entera cuesta 24 ms por fotograma). Para hacerlo sin dejar restos hay que mirar `lcd_native_flushes()` (otra pantalla usó los búferes) y `fx_covered` (un aviso o el contador de `ovl` tapó filas).
- **La PSRAM también se agota:** las esferas no sueltan sus búferes al salir. Medido el 24/12/2026: 6,4 MB libres al arrancar y solo 134 KB tras pasar por todas; con tan poco falla hasta `sershot`. Mira `heap` en `status`.
- **La caché de datos de 64 KB del S3 cuelga la placa al arrancar:** no la actives.
- **Medir el consumo:** la orden `sleeptest <s>` deja dormir al chip aunque esté el cable (el puerto serie se cae y vuelve), y `pm` da el tiempo en cada modo y quién lo despierta; la diferencia entre dos `pm` dice qué parte de la ventana durmió. Los contadores `rtos0`/`rtos1` cuentan sobre todo los tics del sistema (1000 por segundo) mientras está despierto, no tareas que despierten. Con batería, la columna `awake_pct` de `batlog`. El AXP2101 no mide la corriente, y su porcentaje no está calibrado para esta batería: baja deprisa por arriba y despacio por debajo del 20 %.
- **Corrientes sin medidor (`battest`, consola):** el AXP2101 convierte el voltaje de la batería **una vez por segundo** por su cuenta (`adcrate`), así que una lectura 1,3 s o más después de un cambio da la corriente tras él, y una tomada con el chip dormido da la del reposo. `battest cal` (con cable) alterna el cargador a 50 mA. **No calibres casi llena**: por encima de unos 4,1 V el cargador entra en tensión constante y la corriente ya no es la fijada. La resistencia (batería, conector y protección) baja con la carga: unos 0,6 Ω a 3,6 V, 0,5 Ω a 3,8 V y 0,45 Ω a 4,0 V (medida el 26/11/2026 con el cargador en CC a 400 mA). Las corrientes de abajo se midieron hacia 4,0–4,1 V con 0,47 Ω. `battest [cambio] [cambio]` para el cargador, espera a que se desenchufe y mide el salto (corriente despierto), 6 ciclos despierto/dormido y 12 ciclos por cada cambio con el chip dormido (`pins`, `mic`, `spk`, `imu`, `pan`). Pide desenchufar unos 5 minutos. Medido (pantalla apagada, móvil conectado): despierto ≈ 36 mA, dormido ≈ 10,5 mA con la microSD ya leída y ≈ 3,5 mA sin ella (Espressif da 3,3 mA para el S3 dormido con Bluetooth y el cristal de 40 MHz encendido; sin cristal de 32 kHz no se puede bajar). **Ese reposo es el suelo**: una lectura por segundo no ve los picos (Bluetooth, despertares). La descarga real de la tarde del 25/11, con la microSD leída, fue de unos 20 mA de media, el doble. **La batería es de unos 200 mAh** (carga completa contada el 26/11/2026). La placa viene cargando a 400 mA (0x62 = 0x0A, unos 2C); `pmu_charger_init()` lo pone a 200 mA al arrancar. Sin efecto medible: el reposo profundo de la pantalla (4Fh), las salidas ALDO3, ALDO4 y DLDO1, fijar las patas sueltas, apagar del todo los códecs y parar el acelerómetro. **No apagues ALDO2** (habilita la alimentación de la pantalla): sube el consumo unos 13–20 mA.
- **El AXP2101 conserva sus registros mientras tiene batería:** lo que cambies con `pmureg` sigue igual tras reiniciar o flashear el ESP32. El 25/11/2026 una medida cortada dejó el cargador apagado (18h bit 1) y el reloj pasó la noche enchufado sin cargar; ahora `pmu_charger_init()` lo enciende al arrancar. Devuelve a su valor cualquier otro registro que toques.
- **La microSD gasta unos 6 mA desde que se le habla hasta que pierde la corriente** (la placa no puede cortársela): recién metida, sin tocar, casi nada; tras inicializarla, +6 mA; en idle (CMD0) o deseleccionada (CMD7), +48 mA. Dar ciclos de reloj al acabar o dejar el controlador encendido no cambia nada. Por eso nada la lee en segundo plano (`app_files.c`) y Mis esferas viven en la flash (`store.c`); solo `custom_migrate()` la lee una vez para copiar las antiguas.
- **No llames a `sdmmc_host_deinit()`:** recorre las dos ranuras y «restaura» las patas de la ranura 0, sin usar y guardadas a cero, así que la GPIO0 (BOOT) pierde la entrada y se lee como pulsada. Libera la ranura 1 con `sdmmc_host_deinit_slot()`.
- **Memoria propia (`store.c`) y la flash por encima de 16 MB:** la partición `storage` empieza en 0xE20000 y llega a 32 MB. El driver de IDF solo pasa de 16 MB con chips que tienen direcciones de 4 bytes (Winbond, GD, MXIC OPI); con otro, limita el tamaño a 16 MB y las lecturas o escrituras más allá fallan (no dan la vuelta). Leer o escribir la flash apaga las cachés: **ninguna tarea con la pila en PSRAM** puede hacerlo (assert en `spi_flash_disable_interrupts_caches_and_other_cpu`). Por eso `store.c` hace todo en su tarea (`store`, pila interna) y el cargador de Mis esferas, con la pila en PSRAM, le pide los archivos. La tabla de particiones no cambia con OTA: la partición sigue siendo de tipo `spiffs` y LittleFS la busca por nombre.
- **Pines en el sueño ligero:** `CONFIG_PM_SLP_DISABLE_GPIO` suelta todos los pines mientras el chip duerme. Los que deban quedarse fijos (amplificador, reinicios de pantalla y táctil) llevan `gpio_sleep_sel_dis()`.
- **Último fallo (`crash.c`):** el manejador de pánico está envuelto (`-Wl,--wrap=esp_panic_handler`) y guarda en RTC la tarea, el motivo y el backtrace hasta que se corta la corriente; `why` por la consola lo enseña. Las direcciones se traducen con `xtensa-esp32s3-elf-addr2line -pfiaC -e <ELF de esa misma versión>`: guarda el ELF de cada versión publicada en `C:\Users\Carlos\Esp32\backups\elf\`. **Abrir COM7 con pyserial a veces reinicia el reloj por USB**: pregunta `why` en la primera conexión.
- **Vigilante:** si el bucle principal pasa 8 s sin avanzar, el reloj se reinicia y al arrancar dice en qué paso estaba (`hang.h`).
- **Pantalla sin esp_lcd:** `lcd_co5300.c` habla con el panel directamente por `spi_master`. Cada fotograma es una sola escritura de píxeles con el bus tomado y el CS activo de principio a fin. El `esp_lcd_panel_io` de antes, que mezclaba órdenes por sondeo con transferencias encoladas, a veces se quedaba esperando para siempre: ese era el bloqueo del reloj.
- **La PSRAM es lo lento:** escribir un fotograma completo de 410×502 cuesta unos 13 ms mientras la tarea de envío lo lee. Una esfera animada a pantalla completa ronda los 25–30 fps; las de fondo quieto van sobradas.
- **El táctil a veces no responde a una lectura:** el driver conserva el último estado; los errores de `i2c.master` están silenciados. Lo normal son unos 6 fallos por minuto (`touch: N failed reads`); muchos más indican un problema.
- **No leas el AXP2101 justo antes del táctil:** una lectura del AXP2101 (el botón PWR, `poll_pwrkey`) colocada en el bucle justo antes de `input_poll` hacía fallar casi todas las lecturas del FT3168. Va después del acelerómetro.
- **Panel o táctil colgados:** tras un fallo grave, el panel puede quedarse negro aunque el reloj dibuje (la captura sale bien). Reiniciar el ESP32 no basta: hace falta cortar la corriente (PWR 10 s). Pasó el 10/11/2026 tras el desbordamiento de pila de Archivos.
- **Manifiesto de actualizaciones:** la entrada de Marea es `boards.s3amoled`. Las claves de arriba son de los relojes C6 (2.1.0) y **nunca** se tocan. Los C6 solo leen 1023 bytes: `release.py` lo comprueba.
- **`project(c6-fx-demo)` no se renombra:** `ota.c` exige que la imagen nueva tenga el mismo nombre de proyecto que la instalada.
- **HyperOS:** bloquea escaneos Bluetooth en segundo plano y mata apps; la app tiene que guiar para quitar las restricciones de batería.
- **Reconocimiento de voz:** el de Google del POCO funciona sin internet y exige `RECORD_AUDIO` aunque el audio venga del reloj. En segundo plano solo funciona si `LinkService` es también servicio de tipo micrófono, y Android solo deja añadir ese tipo con la app en pantalla. El resultado final a veces llega vacío: se usa el último parcial. Prueba: `adb shell am start -n io.github.carlosns.c6clock/.MainActivity --es voicewav es.wav` (WAV de 16 kHz en `Android/data/<paquete>/files/`); en el reloj, `voicetest <ms>` y `mictest` por consola.
- **Red WiFi «Merlos»:** es una red mallada. Un nodo (`00:31:92:26:5c:de`) puede asociar el reloj sin darle IP; `net.c` lo vigila (10 s) y se pasa a otro nodo. Los escaneos a veces devuelven pocas redes.
- **No renombres el repositorio:** los relojes y la app leen `https://carlosns.github.io/c6-fx-clock/manifest.json`.

## Estado (noviembre de 2026)

- **En el reloj del dueño:** `3.0.0-beta.1`, instalada por la actualización real desde GitHub (solo `boards.s3amoled` en Pages).
- **En `main` (sin publicar):** el sistema Marea con apps, todas las esferas a pantalla completa, modo USB y la app 0.4.0 con conexión permanente, música y llamadas. Falta probar en el móvil y con el dedo; ver «Pendiente» al final de [docs/PLAN-marea.md](docs/PLAN-marea.md).
- **Copia del firmware de fábrica:** `C:\Users\Carlos\Esp32\backups\s3-amoled-fabrica\`.
