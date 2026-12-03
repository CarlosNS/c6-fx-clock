La misma página de control funciona por dos caminos, los dos por Bluetooth. Lo único que cambia es cómo llega al reloj (`src/transport.js`):

| Camino | Enlace | Dónde |
|---|---|---|
| **App Android** | Bluetooth | Dentro de la app (ver [[App Android]]) |
| **Web Bluetooth** | Bluetooth | Chrome o Edge de escritorio o Android abriendo la página desde un servidor local (`src/index.html` en `http://localhost`) y pulsando *Buscar el reloj* |

## Secciones

La página tiene el estilo del reloj (*Marea Solsticial*: pixel art nocturno, con las fuentes Jersey 10 y VT323). Se abre en **Inicio** y cada sección vuelve con **‹** arriba a la izquierda (o con el botón atrás del móvil).

- **Inicio:** si el reloj está conectado, su batería y su hora. Los **avisos** que piden algo: una versión nueva del reloj o de la app (con su botón *Actualizar*) y un permiso que falta en el móvil. Debajo, la **esfera que se ve** en el reloj y las secciones: Esferas, Alarmas, Archivos y Ajustes. En la app, la tarjeta **Buscar el reloj** (y un aviso si el reloj está buscando el móvil). Abajo, el tablón de **Novedades**: lo que trae cada versión del reloj y de la app, de la más reciente a la más antigua (las dos últimas, y el resto con *Ver versiones anteriores*). Lo lee de GitHub Pages, así que también enseña versiones que aún no tienes; sin internet, la lista que vino con la página.
- **Esferas:** arriba, la esfera actual con su descripción, su **velocidad de animación** y, si los tiene, los botones **Tocar** (panel táctil de las esferas interactivas: Plasma, Cubo 3D, Túnel, Lava, Vida, Dunas, Mariposa, Corriente y Globos) y **Opciones** (color de Clásico y Ónix, ciudad de Tiempo; en Dunas, color, forma de las dunas, hora, puntos y brillo; en Mariposa, atractor, color, hora, estela y brillo; en Corriente, estilo, color, hora, partículas, turbulencia y brillo; en Globos, colores, cielo, cantidad y sonido). En la app, **Mis esferas**: las esferas propias con foto o GIF, con su editor (ver [[App Android]]). Luego el **cambio automático** cada 30 s y todas las esferas por grupos, cada una con su **vista previa**. Tocar una la pone en el reloj; el **ojo** de su esquina la incluye o la saca del cambio automático.
- **Alarmas:** cada alarma con su **etiqueta**, su hora, sus días y su animación, y un interruptor para encenderla o apagarla. Al tocarla se despliegan la etiqueta (hasta 23 bytes), **Animación de alarma**, que abre una ventana con la vista previa de cada animación (Amanecer y Bomba), *Probar en el reloj* y *Eliminar alarma*. Al desplegarla también se cambian su **hora** y cuándo se **repite**: *Una vez* (suena una vez y se borra al pararla), *Todos los días*, *Laborables*, *Fin de semana* o los días que elijas. **+ Nueva alarma** crea una de una vez para dentro de una hora (hasta 6).
- **Archivos:** la **microSD** del reloj, solo para mirar: espacio libre, carpetas y archivos con tamaño y fecha. Las carpetas se abren y la ruta de arriba lleva de vuelta; los archivos no se abren ni se borran (eso, en la app Archivos del reloj).
- **Ajustes:**
  - **Idioma:** español o inglés, en el reloj y en la página a la vez.
  - **Pantalla:** brillo, siempre encendida, levantar la muñeca, tocar para encender, apagar tras y modo noche (horas y brillo).
  - **Órdenes de voz:** el interruptor y ejemplos (ver [[Manual del reloj]]). Solo funcionan con la app de Android; al activarlas, la app pide el permiso de micrófono.
  - **Hora:** formato 24 h y segundos. La hora llega sola desde el móvil.
  - **Objetivo de pasos diario:** de 1.000 a 50.000, en saltos de 500.
  - **Móvil y conexión:** si el reloj está conectado, olvidarlo, los permisos de la app (segundo plano, música y llamadas, y micrófono si las órdenes de voz están activas) y la **red para actualizar**: la red WiFi que usa el reloj cuando se actualiza sin el móvil (*Ajustes → Sistema → Actualizar por WiFi*, en el reloj). El reloj no usa el WiFi para nada más.
  - **Actualizaciones:** versión del reloj y de la app, y botones para actualizar (ver [[Actualizaciones]]).
  - **Avanzado:** restablecer los ajustes (con una ventana que explica qué vuelve a fábrica y qué se queda), calibrar el podómetro (grabar el acelerómetro en la microSD), sincronizar la hora a mano, la sincronización de la app, batería, firmware, rendimiento e información de depuración en la pantalla.

Los nombres y las descripciones de las esferas vienen del firmware y por ahora solo están en español.

Hasta la 3.0.0-beta.14 el reloj servía también esta página por WiFi, en su propia dirección IP. Ya no: el WiFi solo se enciende para actualizarse (ver [[Actualizaciones]]). Para depurar o integrarlo con otras cosas están el [[Protocolo Bluetooth]] y la consola serie (ver [[Compilar y contribuir]]).
