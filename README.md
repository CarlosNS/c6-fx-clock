# Marea

![Marea: el escaparate de esferas, el menú principal y una alarma sonando, en relojes sobre una noche junto al mar en pixel art](docs/img/social.png)

Reloj de pulsera con **30 esferas a pantalla completa**, más las que hagas tú con una foto o un GIF, y apps propias, para la **Waveshare ESP32-S3-Touch-AMOLED-2.06** (AMOLED 410×502 táctil, batería, reloj de hardware, acelerómetro, altavoz y microSD). Funciona a 30 fps, se queda conectado al móvil por Bluetooth mientras está cerca y se actualiza por internet, desde el móvil o por WiFi sin él.

![Algunas esferas: Clásico, Tiempo, RPG, Engranajes, Plasma, Aventura, Synthwave y Estrellada](docs/img/esferas.png)

- **Instálalo en un clic** desde el navegador (Chrome o Edge, por USB): <https://carlosns.github.io/c6-fx-clock/flasher/>
- **Guía completa:** [wiki](https://github.com/CarlosNS/c6-fx-clock/wiki) (instalación, uso, app, esferas, solución de problemas, desarrollo)
- **Crea tu propia esfera:** [guía paso a paso](https://github.com/CarlosNS/c6-fx-clock/wiki/Crear-una-esfera)
- **Descargas** (firmware y app): [releases](https://github.com/CarlosNS/c6-fx-clock/releases)
- **Licencia:** software libre, [GPL-3.0-or-later](LICENSE): úsalo, modifícalo y compártelo; quien distribuya versiones debe publicar también su código ([más](#licencia))

El proyecto empezó como un reloj de sobremesa con un ESP32-C6 (de ahí el nombre del repositorio). Esa placa ya no se mantiene: su última versión es la 2.1.0.

## El reloj

![El sistema: esfera, lanzador, ajustes rápidos y ajustes](docs/img/sistema.png)

El sistema sigue el estilo **Marea Solsticial**: pixel art nocturno junto al mar, paneles índigo, texto crema y el oro como acento. Cada esfera tiene su propio estilo.

| Gesto | En la esfera | En una app o un menú |
|---|---|---|
| Deslizar desde el borde de arriba | Ajustes rápidos: brillo, modo noche, silencio, siempre encendida, linterna, buscar el móvil y conectar | |
| Deslizar desde el borde de abajo | Lanzador de apps | |
| Deslizar a izquierda o derecha | Esfera siguiente o anterior | |
| Mantener el dedo | Selector de esferas | |
| Deslizar desde el borde izquierdo | | Volver |
| **BOOT**, pulsación corta | Esfera siguiente | Volver |
| **BOOT**, pulsación larga | Cambio automático de esfera | |
| **BOOT** 10 s | Olvida los móviles emparejados | |

La pantalla se enciende con BOOT, con un toque o al levantar la muñeca, y se apaga sola (de 5 s a 10 min, o siempre encendida). Con ella apagada no se dibuja nada y el panel queda en reposo, pero el reloj sigue conectado al móvil y contando pasos.

**Manual:** [Manual del reloj](https://github.com/CarlosNS/c6-fx-clock/wiki/Manual-del-reloj) en la wiki.

**Apps:** Esferas (un escaparate con la miniatura de cada esfera, por grupos y con tus esferas personalizadas al final), Alarmas (suenan por el altavoz y se posponen al agitar la muñeca), Pasos (podómetro con objetivo diario), Cronómetro, Música (lo que suena en el móvil, con sus controles), Linterna, Archivos (la microSD, con modo USB) y Ajustes. Llamadas: cuando el móvil suena, el reloj muestra quién llama y permite rechazarla o silenciarla. Textos en español o inglés.

## Esferas

Todas ocupan la pantalla entera, respetan sus esquinas redondeadas y van a 30 fps.

| # | Esfera | Cómo muestra la hora |
|---|--------|----------------------|
| 0 | Plasma | HH / MM enormes sobre plasma a resolución nativa |
| 1 | Cubo 3D | hora bajo el cubo; el cubo da una vuelta rápida en cada minuto |
| 2 | Túnel | 7 segmentos del color complementario, en el fondo oscuro del túnel |
| 3 | Lava | dígitos oscuros con borde luminoso entre las bolas de lava |
| 4 | Vida | horas encima de minutos, de células inmortales; al cambiar el minuto, los viejos se disuelven en la simulación |
| 5 | HUD | interfaz sci-fi: hora, temperatura del chip, batería, tiempo encendido y anillo de segundos; glitch cada minuto |
| 6 | Aventura | viaje en pixel art con parallax, lago con reflejos y luz según la hora real (amanecer, día, atardecer, noche con faroles y luciérnagas) |
| 29 | Dunas | un desierto de puntos de luz sobre negro, visto en perspectiva, con dunas que avanzan despacio; la hora flota en el cielo hecha de puntos. El dedo ilumina la arena y un toque lanza una onda. Color, forma de las dunas, tamaño de la hora, puntos y brillo se eligen en la app |
| 30 | Mariposa | una partícula de luz sigue las ecuaciones del caos de Lorenz y dibuja en 3D sus dos alas, girando despacio sobre negro; cada hora empieza de nuevo. Arrastrar gira la figura y un toque lanza otra partícula casi en el mismo sitio, que acaba separándose (el efecto mariposa). En la app se eligen el atractor (Lorenz, Aizawa, Thomas o Halvorsen), el color, dónde va la hora, el largo de la estela y el brillo |
| 31 | Corriente | miles de partículas siguen las corrientes de un campo de ruido Perlin y dejan trazos finos de luz sobre negro, como seda o humo; la hora aparece tejida en el propio flujo. Arrastrar crea un remolino y un toque suelta un puñado de partículas. En la app se eligen el estilo (seda, humo o río), el color, la hora (tejida, encima o solo al tocar), las partículas, la turbulencia y el brillo |
| 32 | Globos | un cielo fotográfico que se mueve despacio y cambia con la hora del día (amanecer, día, atardecer y noche), la hora grande en blanco y globos de colores que suben por delante y por detrás; a veces pasa uno muy cerca. Tocar un globo lo explota con un «pop» y arrastrar sopla viento. En la app se eligen los colores de los globos, cuántos salen, el cielo y el sonido |
| 33 | Caleidoscopio | esquirlas de cristal, oro o nácar dentro de un tubo, multiplicadas por espejos sobre negro puro; inclinas la muñeca y las piezas caen, y cada minuto forma su propio mandala. La hora, en cifras finas sobre una lente negra. Arrastrar en círculo gira el tubo y un toque lo agita. En la app se eligen el acabado (oro, cristal, nácar, tinta o joyas), los espejos (mosaico o mandala), las piezas, el giro y la hora |
| 34 | Gato de tinta | un gato negro dibujado a tinta sobre amarillo, con la hora escrita a mano y una raya en el suelo que crece con los segundos. Cada poco hace una de las suyas: tira el último número de la hora, sigue una mosca hasta quedarse bizco, caza un punto rojo, se esconde o saca la lengua. De 21:00 a 07:00 duerme, solo con líneas sobre negro puro. Un toque lo acaricia (o le abre un ojo) |
| 7 | RPG | batalla 3D estilo JRPG: arena con círculo rúnico, cristal guardián y grupo; las barras de turno marcan los segundos y cada minuto se lanza un hechizo con la hora como daño |

**Basadas en obras famosas** (todas de dominio público; reinterpretaciones animadas, no copias):

| # | Esfera | Obra y animación |
|---|--------|------------------|
| 8 | Estrellada | *La noche estrellada* (Van Gogh, 1889): cielo de pinceladas en remolino, halos que laten, ciprés que se mece |
| 11 | Earthrise | Foto del Apolo 8 (NASA, 1968): Tierra 3D con continentes y nubes que giran saliendo sobre la Luna |

**Diseño libre:**

| # | Esfera | Descripción |
|---|--------|-------------|
| 12 | Sakura | cerezo en flor junto a un estanque: pétalos que caen revoloteando y ondas donde tocan el agua |
| 13 | Synthwave | sol a franjas, rejilla de neón, palmeras, números cromados |
| 14 | Coloso | un hombre, de espaldas, mira un reloj de arena tan grande que no cabe en la pantalla, todo en granos de luz sobre negro. La arena tarda una hora en caer; cada minuto levanta polvo que le mueve el abrigo y, a la hora en punto, una sombra lo cubre todo y vuelve a empezar. El dedo aparta la arena, pero no la detiene. El color se elige en la app |
| 15 | Engranajes | dentro de una torre del reloj gótica: engranajes que avanzan a tirones, péndulo, cadenas y luz de luna |
| 17 | Lluvia | gotas-lente en el cristal sobre una ciudad desenfocada, hora en neón que parpadea |
| 18 | Agujero negro | disco de acreción con efecto Doppler, lente gravitatoria y anillo de fotones; las estrellas se curvan alrededor |
| 19 | Gol | jugada de fútbol en 16 bits: regate, salto sobre una entrada, gol por la escuadra, confeti y celebración; la hora en el marcador del estadio |
| 21 | Tiempo | esfera analógica con segundero de barrido; debajo, icono animado, temperatura, máx/mín y estado del cielo de la ciudad elegida |
| 22 | Clásico | reloj de vestir Art Déco: la pantalla es la caja, esfera sunburst con reflejos que se mueven (el color se elige en la app), índices y agujas dauphine doradas, fecha a las 3 y pequeño segundero a las 6 |
| 23 | Feria de Sevilla | cuenta atrás hasta el alumbrado de la Feria de Abril (la fecha se calcula sola cada año): portada de bombillas, farolillos, toldo y traje de lunares; durante la Feria, fuegos artificiales |
| 24 | Ónix | analógica minimalista para AMOLED: negro puro con los píxeles apagados, índices finos, agujas cálidas y una estela de luz como segundero; el color del acento se elige en la app y el dibujo se desplaza un poco cada minuto para cuidar la pantalla |
| 25 | Disfruta | un prado al atardecer mecido por el viento, sin hora: solo «Disfruta» |
| 26 | El escultor | tus pasos de hoy esculpen la estatua de un atleta vencedor, en un templo al estilo de las vasijas griegas de figuras rojas: un escultor la talla con mazo y cincel y la figura sale de la piedra cada 10 % del objetivo; al cumplirlo luce su corona de oro mientras el escultor descansa agotado contra una columna. La estatua sale de fotos reales de museos (dominio público) |
| 27 | Trueno y peluches | un día de un guitarrista de thrash metal en pixel art de 16 bits, de dormir abrazado a un peluche rosa al concierto y la pizza; siete escenas animadas que cambian con la hora |
| 28 | Mis esferas | la tuya: una foto o un GIF de tu galería, con la hora digital a tu gusto (fuente, tamaño, sitio, color, contorno, segundos y fecha). Se hace en la app y se guarda en la memoria del reloj |

Los números 9, 10, 16 y 20 están **retirados** (WiFi, El grito, Acuario y Cuento) y no se vuelven a usar, para que ningún reloj cambie de esfera al actualizar.

**¿Quieres hacer la tuya?** `python tools/new_face.py burbujas "Burbujas"` crea una esfera a pantalla completa que ya funciona, lista para cambiarla. La guía está en la wiki: [Crear una esfera](https://github.com/CarlosNS/c6-fx-clock/wiki/Crear-una-esfera).

## El móvil

App Android **Marea** (Android 10 o superior), con la misma página de control que se abre en el navegador:

- **Conexión permanente:** mientras el reloj está cerca, la app se queda conectada por Bluetooth (con un aviso fijo de Android, como cualquier app de reloj). Al conectar le pone la hora y el tiempo de su ciudad, y lo repite cada 30 minutos. Si el reloj se aleja o se apaga, la app vuelve a conectar sola cuando reaparece.
- **Música y llamadas:** con el permiso de leer notificaciones, el reloj muestra lo que suena en cualquier app de música (y la controla: reproducir, pausa, pistas y volumen) y avisa de las llamadas entrantes, que se pueden rechazar o silenciar desde la muñeca. No pide permisos de teléfono ni de contactos.
- **Con el estilo del reloj:** Inicio con los avisos y la esfera que se ve; Esferas con vista previa de cada una (y un ojo para sacarla del cambio automático); Alarmas que se crean, cambian y borran, con etiqueta, interruptor y animación; **órdenes de voz** (mantén BOOT y habla: el móvil lo entiende y el reloj pregunta antes de hacerlo); **buscar el reloj** (suena y parpadea, y la app dice lo cerca que está) y, desde el reloj, **buscar el móvil**; un tablón de **novedades**; Archivos para mirar la microSD; Ajustes con idioma (español o inglés, en el reloj y en la app) y **actualizaciones** del reloj y de la propia app por internet.
- **Mis esferas:** crea esferas con una foto o un GIF de la galería, encuádralas a la pantalla y elige cómo se ve la hora, con vista previa exacta. Se guardan en la memoria del reloj (unos 18 MB, sin microSD), con copia en el móvil para restaurarlas; la app enseña el espacio libre y lo que ocupa cada una, y avisa si una no cabe.
- Se empareja una vez, con la clave de 6 cifras que aparece en el reloj. La primera vez, una **introducción** guía en el reloj (idioma, buscar una versión nueva por WiFi si quieres, gestos, el QR de la app) y en la app (emparejar, segundo plano, permisos).

## Instalar y actualizar

- **Primera vez, por USB:** abre <https://carlosns.github.io/c6-fx-clock/flasher/> en Chrome o Edge y pulsa *Instalar el reloj*. Después, empareja la app Android.
- **Desde el móvil:** *Actualizaciones → Buscar actualización*, en la app. El móvil descarga la imagen y se la pasa al reloj por Bluetooth.
- **Sin móvil, por WiFi:** *Ajustes → Sistema → Actualizar por WiFi*, en el reloj. Se reinicia en modo actualización, se conecta a la red guardada (o te deja elegir una y escribir la clave en la pantalla), mira si hay versión nueva y pregunta antes de instalarla. Comprueba proyecto, tamaño y SHA-256; si algo falla, se queda con la versión que tenía. Es el único momento en que el reloj usa el WiFi.
- **Vuelta atrás automática:** una versión nueva tiene que funcionar 30 s para quedar confirmada; si se cuelga antes, el reloj vuelve solo a la anterior.

`python tools/build_webflasher.py` (tras `pio run`) genera `webflasher/marea.bin` (instalación completa) y `webflasher/marea-ota.bin` (solo el firmware). La flash de 32 MB tiene dos huecos de 7 MB para las actualizaciones y una partición de datos de 18 MB para más adelante.

## Hora, tiempo y microSD

- **Hora:** la pone el móvil (o internet, al actualizar por WiFi), y la guarda el reloj de hardware de la placa, que sigue contando con el reloj apagado.
- **Tiempo:** [Open-Meteo](https://open-meteo.com), gratis y sin clave. Lo trae el móvil, cada 30 minutos mientras está conectado. La ciudad se elige en *Esferas → Tiempo → Opciones* de la app o la página; en la app, *Seguir al móvil* hace que sea la de donde esté el móvil (ubicación aproximada, solo si lo activas).
- **microSD:** la app Archivos muestra carpetas y archivos, borra y formatea. Su botón **USB** reinicia el reloj como disco USB para el ordenador; se vuelve al reloj con BOOT, expulsando el disco o desconectando el cable.

## Desarrollo

```bash
pio run -t upload                 # compilar y flashear (ESP-IDF 5.5 con PlatformIO, puerto COM7)
python tools/bootlog.py           # reinicia el reloj y muestra su arranque
cd tests && python -m pytest -m now   # tests unitarios
```

```
transportes   ble.c (GATT, NimBLE)     console.c (serie)
control       control.c (órdenes de texto y estado JSON)   settings.c (tabla de ajustes)
              ota.c / update.c (actualizaciones)   bootmode.c (normal / actualización / USB)
sistema       sys.c (vistas, lanzador, ajustes rápidos)   input.c (gestos)   ui.c (estilo Marea Solsticial)
              app_*.c (apps)   alarm.c   steps.c   audio.c (ES8311)   phone.c (música y llamadas)
servicios     net.c + upd_ui.c (WiFi, solo al actualizar)   clock.c (hora)   weather.c (tiempo)   usbdisk.c (modo USB)
pantalla      main.c (bucle a 30 fps, reposo, botón)   fx_*.c (esferas)   gfx.c   lcd_co5300.c
placa         board.c   pmu_axp2101.c   rtc_pcf85063.c   touch_ft3168.c   imu_qmi8658.c
```

- **Órdenes:** todo se controla con mensajes de texto (`bri 80`, `fx 3`, `loc 37.38 -5.98 Sevilla`, `ui launcher`…), iguales por Bluetooth y por la consola serie. La lista está en `src/control.h`.
- **Pantalla:** el sistema y Plasma dibujan a 410×502; las demás esferas, en un lienzo de 274×336 que se amplía ×1,5 al enviar, porque escribir la PSRAM es lo que más cuesta. Detalles en la wiki, página *Arquitectura*.
- **App:** `cd android && gradlew assembleRelease` (JDK 21 y el SDK de Android; la firma necesita `android/keystore.properties`, que no está en git).

Más en [CLAUDE.md](CLAUDE.md), la wiki *Compilar y contribuir* y [CONTRIBUTING.md](CONTRIBUTING.md).

## Licencia

Copyright 2026 CarlosNS. Es **software libre y open source**: puedes redistribuirlo y modificarlo según los términos de la Licencia Pública General de GNU, versión 3 o posterior ([GPL-3.0-or-later](LICENSE)).

- **Puedes**, sin pedir permiso y para cualquier fin (también comercial): usarlo, estudiarlo, modificarlo, compartirlo y venderlo.
- **A cambio**, quien distribuya el firmware o la app, originales o modificados (también instalados en un reloj que venda), debe hacerlo con la misma licencia, dar el código fuente completo de su versión y mantener el aviso de copyright. Nadie puede cerrar el código ni quedarse las mejoras para sí.
- **Otra licencia:** si quieres incluir el proyecto en un producto sin publicar tu código, abre una [issue](https://github.com/CarlosNS/c6-fx-clock/issues/new?title=Licencia%20comercial) con el título *Licencia comercial* y acordamos las condiciones.

Se ofrece sin ninguna garantía. Los componentes de terceros conservan sus licencias: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Para contribuir: [CONTRIBUTING.md](CONTRIBUTING.md).
