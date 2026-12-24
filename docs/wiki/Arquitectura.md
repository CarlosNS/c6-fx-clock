## Capas del firmware

```
transportes   ble.c (GATT, NimBLE)     console.c (serie)
                         \                 /
control       control.c   órdenes de texto y JSON de estado
              settings.c  tabla única de ajustes (NVS + orden + JSON con la misma clave)
              ota.c       actualización por trozos, independiente del transporte
              update.c    modo actualización: manifiesto, HTTPS, SHA-256, resultado
              upd_ui.c    pantallas del modo actualización: redes, teclado, oferta y resultado
              bootmode.c  modos normal / UPDATE / USB en NVS
sistema       sys.c       vistas: esfera, ajustes rápidos, lanzador, app; gestos sobre la esfera
              input.c     gestos del táctil (toque, pulsación larga, arrastre, deslizar desde un borde)
              ui.c        dibujo con el estilo Marea Solsticial (paneles, texto, controles, fondos)
              app_*.c     apps    alarm.c    steps.c    audio.c (ES8311)    phone.c (música y llamadas)
servicios     net.c (WiFi, solo en UPDATE)    clock.c (hora)    weather.c (tiempo)    usbdisk.c (modo USB)
pantalla      main.c (bucle a 30 fps, reposo, botón)    fx_*.c (esferas)    gfx.c    lcd_co5300.c
placa         board.c    pmu_axp2101.c    rtc_pcf85063.c    touch_ft3168.c    imu_qmi8658.c    i2c_bus.c
```

La idea central: **todo se controla con mensajes de texto**. Un transporte solo tiene que pasar textos a `app_command()` y devolver `app_status_json()`. Por eso el Bluetooth y la consola serie hacen exactamente lo mismo.

## El bucle principal (`main.c`)

En cada vuelta: lee el táctil y lo convierte en gestos (`input_poll` → `sys_event`), atiende el botón BOOT, alimenta el podómetro con el acelerómetro y, con la pantalla apagada, vigila el gesto de levantar la muñeca. Cada minuto revisa las alarmas y cierra los pasos del día; cada 3 s, la batería y el enlace con el móvil.

Luego dibuja: si la vista es la esfera, la esfera en su lienzo; si no, la vista del sistema en el lienzo nativo, solo cuando ha cambiado (una vista quieta no se vuelve a dibujar ni a enviar). Con la pantalla apagada no se dibuja nada y el panel queda en reposo.

Un **vigilante** reinicia el reloj si el bucle pasa 8 s parado, y al arrancar dice en qué paso estaba (`hang.h`).

## La pantalla y los lienzos

| Lienzo | Tamaño | Al enviarlo | Lo usan |
|---|---|---|---|
| Nativo | 410×502 | tal cual | el sistema, las apps y Plasma (`FX_NATIVE`) |
| Ancho | 274×336 | ×1,5 con suavizado, recortado a 410×502 | las demás esferas (`FX_WIDE`) |
| Antiguo | 172×320 | ×1,5 en un recuadro | ninguna esfera (`FX_COMPAT`, para compatibilidad) |

Escribir la PSRAM es lo que más cuesta, así que el lienzo ancho, con la mitad de píxeles, deja a las esferas animadas llegar a 30 fps. La ampliación la hace la tarea de envío, por franjas, en RAM interna. Las capturas (`shot` por Bluetooth, `sershot` por la consola serie) devuelven el lienzo del último fotograma.

## El sistema (`sys.c`)

- **Vistas:** esfera, ajustes rápidos, lanzador y app activa. Cada app (`app_t` en `apps.h`) tiene `open`, `draw`, `event` y `close`.
- **Avisos:** una alarma o una llamada abren su pantalla por encima de lo que hubiera (`sys_alert`) y la cierran al acabar.
- **Gestos sobre la esfera:** deslizar desde arriba o abajo abre los ajustes rápidos o el lanzador, a los lados cambia de esfera, mantener abre el selector. En las esferas interactivas el dedo va a la esfera, salvo los gestos que empiezan en un borde.
- **Estilo:** `ui.c` dibuja con la paleta *Marea Solsticial* (`MS_*`), las fuentes Jersey 10 y VT323 en mapas de bits (`ui_fonts.c`, de `tools/make_fonts.py`), iconos de 16×16 (`ui_icons.c`) y los fondos de pixel art de noche y de atardecer.
- **Idiomas:** cada texto lleva sus dos versiones con `TR("español", "english")`, según el ajuste `lang`.

## Órdenes

Una por mensaje (lista completa en `src/control.h`):

| Orden | Qué hace |
|---|---|
| `<ajuste> <número>` | Cambia un ajuste (tabla de abajo), p. ej. `bri 80`, `fx 3` |
| `night <on> <desde> <hasta> <brillo>` | Modo noche de una vez |
| `time <epoch_s> <ms>` | Pone la hora (la manda el móvil) |
| `loc <lat> <lon> <nombre>` | Ciudad del tiempo |
| `wx <t10> <código> <hum> <viento> <máx10> <mín10> <es_de_día>` | Tiempo enviado por el móvil (temperaturas en décimas) |
| `wifi` + `\n<ssid>\n<contraseña>` | Guarda la red WiFi con la que se actualiza el reloj sin el móvil |
| `music <suena 0/1> <volumen>\|<título>\|<artista>`, `music off` | Lo que suena en el móvil |
| `call ring\|<quién>`, `call end` | Llamada entrante y su final |
| `ui home\|quick\|launcher\|app N|ring|tap X Y\|tap X Y\|swipe dir [borde]\|long X Y` | Maneja el sistema a distancia (tests y capturas) |
| `drag <x> <y> <dx> <dy>` / `up` | Panel táctil de las esferas interactivas |
| `dbgtime <h> <m>` | Previsualiza otra hora del día (`-1 0` = hora real) |
| `mode ble\|update\|usb` | Reinicia en ese modo |
| `update apply <url del manifiesto>` | Actualiza por internet con la red guardada, sin preguntar (relojes sin la actualización por Bluetooth) |
| `update here [<url del manifiesto>]` | Lo mismo que *Ajustes → Sistema → Actualizar por WiFi*: pide la red si hace falta y pregunta antes de instalar. Sin URL, el manifiesto publicado |
| `ota begin <tamaño> <sha256> <versión>` / `ota abort` | Actualización por Bluetooth desde el móvil (solo Bluetooth; ver [[Protocolo Bluetooth]]) |
| `reset settings` | Ajustes de fábrica, menos el idioma |
| `steplog 1` / `steplog 0` | Graba el acelerómetro para calibrar el podómetro y lo guarda en `/pasos/` de la microSD |
| `find 1` / `find 0`, `findphone 0` | Buscar el reloj; el móvil dejó de sonar (`find.c`) |
| `alarm add <h> <m> <días>` | Crea una alarma encendida (días: máscara, bit 0 = lunes; 0 = una vez) |
| `alarm <i> time <h> <m>` / `days <máscara>` / `del` | Cambia la hora o los días de una alarma, o la borra |
| `alarm <i> label <texto>` / `anim <n>` / `on <0\|1>` / `test` | Etiqueta, animación, encendido de una alarma, o hacerla sonar ya |
| `unpair` | Olvida todos los móviles emparejados |
| `cust list` / `sel <n>` / `try <n>` / `del <n>` / `reload <n>` | Mis esferas: lista de la memoria del reloj (con el espacio libre), poner una (0 = ninguna), enseñarla 8 s, borrarla, volver a leerla tras recibirla |
| `file begin <tamaño> <sha256> <ruta>` / `file abort` | Un archivo a `/esferas/` de la memoria del reloj (solo Bluetooth; ver [[Protocolo Bluetooth]]) |

Solo por Bluetooth: `get info`, `get status`, `get faces`, `get alarms`, `get files <ruta>`, `shot` (captura de pantalla) y `sync done` (fin de una sincronización). Ver [[Protocolo Bluetooth]].

Solo por la consola serie, para pruebas: `status` (el estado en JSON), `alarms` (las alarmas en JSON), `sershot` (captura en texto hexadecimal), `tap <x> <y>` (un toque en la pantalla, también en modo actualización), `batlog`, `pm` y otras de medida (ver `src/console.c`).

## Ajustes (`settings.c`)

| Clave | Rango | Significado |
|---|---|---|
| `fx` | 0–24 | Esfera (desde la app o la página, el reloj vuelve a la esfera si estaba en un menú) |
| `auto` | 0/1 | Cambio automático cada 30 s |
| `fxoff` | 0–2³¹−1 | Esferas que el cambio automático se salta: máscara de bits, el bit *n* es la esfera *n* (esferas 0 a 30) |
| `fxoff2` | 0–2³¹−1 | Lo mismo para las esferas 31 a 61: el bit *n* es la esfera 31 + *n* |
| `spd` | 10–300 | Velocidad de las animaciones (%) |
| `bri` | 5–100 | Brillo (%) |
| `h24` | 0/1 | Formato 24 h |
| `secs` | 0/1 | Mostrar segundos |
| `non` / `nst` / `nen` / `nbr` | 0/1, 0–23, 0–23, 1–100 | Modo noche: activo, hora de inicio, hora de fin, brillo |
| `aon` | 0/1 | Pantalla siempre encendida |
| `wks` | 3–600 | Segundos que se queda encendida |
| `raise` | 0/1 | Encender al levantar la muñeca |
| `tap` | 0–2 | Tocar la pantalla apagada: 0 no la enciende, 1 un toque, 2 doble toque |
| `voice` | 0/1 | Órdenes de voz: mantener BOOT graba una para la app (`voice.c`) |
| `lang` | 0/1 | Idioma: español o inglés |
| `dnd` | 0/1 | No molestar: alarmas y llamadas sin sonido |
| `vol` | 0–100 | Volumen del altavoz |
| `goal` | 1000–50000 | Objetivo diario de pasos |
| `chue` | 0–359 | Color de la esfera Clásico (tono) |
| `ohue` | 0–359 | Color del acento de la esfera Ónix (tono) |
| `dcol` | 0–5 | Esfera Dunas: color (Hielo, Abismo, Aurora, Lavanda, Ámbar, Plata) |
| `dani` | 0–2 | Esfera Dunas: crestas, suaves o curvas de nivel |
| `dtim` | 0–2 | Esfera Dunas: hora grande, pequeña o solo al tocar |
| `ddot` | 0–2 | Esfera Dunas: puntos finos, normales o gruesos |
| `dbri` | 30–100 | Esfera Dunas: brillo de los puntos (%) |
| `lfor` | 0–3 | Esfera Mariposa: atractor (Lorenz, Aizawa, Thomas, Halvorsen) |
| `lcol` | 0–4 | Esfera Mariposa: color (Hielo, Aurora, Fuego, Lavanda, Plata) |
| `ltim` | 0–2 | Esfera Mariposa: hora arriba, abajo o solo al tocar |
| `lest` | 6–40 | Esfera Mariposa: largo de la estela, en cientos de puntos |
| `lbri` | 30–100 | Esfera Mariposa: brillo (%) |
| `cest` | 0–2 | Esfera Corriente: estilo (seda, humo, río) |
| `ccol` | 0–4 | Esfera Corriente: color (Hielo, Aurora, Fuego, Lavanda, Plata) |
| `ctim` | 0–2 | Esfera Corriente: hora tejida, encima o solo al tocar |
| `cnum` | 4–30 | Esfera Corriente: partículas, en cientos |
| `ctur` | 5–25 | Esfera Corriente: turbulencia, en décimas (10 = normal) |
| `cbri` | 30–100 | Esfera Corriente: brillo (%) |
| `gcol` | 0–3 | Esfera Globos: colores (variados, pasteles, rojos, metalizados) |
| `gcan` | 3–25 | Esfera Globos: cantidad, en décimas (10 = normal) |
| `gcie` | 0–1 | Esfera Globos: cielo según la hora o siempre de día |
| `gson` | 0/1 | Esfera Globos: sonido al explotar un globo |
| `acol` | 0–8 | Esfera Coloso: color de la arena (Oro, Luna, Cobalto, Hielo, Jade, Rubí, Rosa, Violeta, tono propio) |
| `ahue` | 0–359 | Esfera Coloso: tono propio (solo con `acol` 8) |
| `ovl` | 0/1 | Información de depuración en pantalla |

Añadir un ajuste es **una línea** en la tabla de `settings.c`: se guarda en NVS, se controla por orden y aparece en el JSON de estado sin tocar nada más.

## Esferas

Cada esfera es un `src/fx_*.c` con una función que dibuja un fotograma completo, y una entrada en `fx_list` (`src/fx_common.c`) con su nombre, grupo, lienzo, descripción, si es interactiva y sus ajustes propios. La app y la página construyen su menú a partir de ese catálogo (`get faces`), así que una esfera nueva aparece sola. Ver [[Crear una esfera]].

**Mis esferas** (`fx_custom.c`, número 28, grupo -1 para que no salga en la lista del reloj) dibuja la esfera propia elegida (ajuste `cust`). Lee de la memoria del reloj (`store.c`) `/esferas/<n>/face.json` (con cJSON) y el fondo: `bg.jpg` de 410×502, o `anim.bin` («MAN1», una tabla con la duración, la posición y el tamaño de cada fotograma, y los fotogramas JPEG de 274×336, que se amplían ×1,5). Los JPEG se descodifican con el TJpgDec de la ROM. La hora se dibuja con las mismas fuentes y las mismas reglas que la vista previa de la app (`src/webapp/miesferas.js`): el alfa de cada glifo a una máscara, el contorno (dilatándola) o la sombra, y el color encima. `tools/font_atlas.py` saca las fuentes del firmware a `src/webapp/fuentes.png` y `fuentes.json` para el editor.

## Modos de arranque (`bootmode.c`)

- **Normal** (`ble` o `wifi`, nombres antiguos que significan lo mismo): solo Bluetooth. El WiFi no se arranca, y así quedan libres unos 87 KB de RAM interna.
- **UPDATE:** una sola vez, para descargar una actualización. Es el único modo con WiFi (`net.c`); sin la memoria del Bluetooth, el WiFi y el HTTPS caben de sobra. Si lo pidió el reloj (`update here`, ajuste *Actualizar por WiFi*), `upd_ui.c` enseña las redes, el teclado para la clave y la oferta de la versión nueva antes de instalar nada.
- **USB:** una sola vez, la microSD como disco USB (`usbdisk.c`); el puerto USB pasa a TinyUSB y la consola serie desaparece hasta el siguiente arranque.

En los dos de una sola vez, al entrar, el modo guardado ya es el de vuelta, así que un fallo nunca deja el reloj atrapado.

## La página de control

`src/index.html` es una página de una sola pieza con secciones (`#inicio`, `#esferas`, `#alarmas`, `#archivos`, `#ajustes`…): el `#` de la dirección dice cuál se ve, así que el botón atrás del navegador o del móvil recorre las secciones. Los textos están en español en el HTML y en inglés en `data-en`; `tr(es, en)` hace lo mismo en el script, y el idioma es el ajuste `lang` del reloj.

Sus imágenes y fuentes están en `src/web/`: vistas previas de las esferas (`fxN.webp`, N = número de la esfera) y de las animaciones de alarma (`alarmN.webp`), sacadas del reloj con `tools/web_previews.py`, y Jersey 10 y VT323 recortadas a los caracteres latinos. La app copia la carpeta tal cual. `tools/web_pack.py` junta en `src/web.pack`, antes de cada compilación (PlatformIO lo lanza solo), las miniaturas del selector de esferas, como `thumb/fxN.jpg` (`src/thumbs/`, 200×245, hechas desde las vistas previas con `tools/face_thumbs.py`); `app_faces.c` las descodifica con TJpgDec en una tarea de fondo, solo las siete más cercanas al centro.

## La app Android

Kotlin, con la misma página de control (`src/index.html`, `src/transport.js` y las imágenes y fuentes de `src/web/`, copiados al compilar) dentro de un WebView. Kotlin se ocupa de lo que una página no puede:

- emparejar con el Companion Device Manager;
- el enlace Bluetooth (`ClockBle`), que mantiene abierto un servicio en primer plano (`LinkService`) mientras el reloj está cerca;
- detectar el reloj cerca (`ClockPresence`), que arranca ese servicio;
- la música y las llamadas (`PhoneWatch`, un lector de notificaciones, y `Phone`, que habla con el reloj);
- la sincronización periódica de reserva con WorkManager (`SyncWorker`) y actualizarse (`AppUpdate`);
- Mis esferas (`CustomFaces`): la copia de cada esfera en el móvil (`files/esferas/<n>/`, que la página lee en `/mis/`), el selector de imágenes y el envío de archivos al reloj. El editor (`src/webapp/miesferas.js`) solo se copia en la app, no en el firmware.

La página habla con Kotlin por `window.ClockBridge`.
