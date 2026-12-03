# Plan: fuera el WiFi, salvo para actualizarse sin móvil

Propuesta del 3 de diciembre de 2026. **Aprobada e implementada el mismo día** (fases 1 a 5), sin publicar todavía. Decisiones del dueño: la esfera WiFi se borra (retirada, número 9), la fila de Ajustes va sin subtítulo y el orden es el de las fases. Al final de este documento, lo que salió distinto de lo previsto.

## La idea del dueño

El WiFi sobra en el uso normal: el móvil trae la hora, el tiempo, la música, las esferas y las actualizaciones por Bluetooth. Solo se queda una opción en los ajustes para que el reloj **se actualice sin el móvil**: pide una red WiFi (si no tiene una guardada), dice si hay versión nueva y, si la hay, pregunta antes de instalarla.

## Qué usa hoy el WiFi (y qué pasa al quitarlo)

| Uso | Al quitarlo |
|---|---|
| Página de control en el navegador, por la IP del reloj (`web.c`: HTTP, WebSocket, capturas) y su punto de acceso propio | Desaparece. La app Android y la página por Web Bluetooth (Chrome de PC o Android) siguen. Además, hoy la página no pide contraseña: cualquiera en la misma red podía mandar órdenes. Para un producto público, mejor que no esté |
| Hora por SNTP | La da el móvil; el reloj de hardware la conserva. El modo de actualización la pondrá en hora de paso |
| Tiempo (`weather.c`) | Lo da el móvil |
| Esfera WiFi (escanea las redes de alrededor) | Sin radio no tiene sentido: se **retira** (su número no se reutiliza). Ya estaba entre las que iban a la tienda |
| Botón WiFi de los ajustes rápidos y ajuste `wifi` | Se quitan. La orden `wifi 0/1` responde sin hacer nada, por las apps antiguas |
| Sección «WiFi del reloj» de la página y la app, «Actualizar por WiFi (archivo)», orden de voz «enciende el WiFi» | Se quitan. Se queda solo «Red para actualizar»: guardar una red desde el móvil, como hoy |
| Tests y herramientas por WiFi (`tests/wifi`, `GET /screenshot`) | Se retiran. Quedan Bluetooth (`ble_shot.py`) y la consola serie (`sershot`) |

**Lo que se gana:** RAM interna (la tarea del servidor web tiene 6 KB de pila interna, más lwIP y el arranque de la red; se medirá), menos código, ninguna puerta abierta en la red de casa y nada de gasto si alguien deja el WiFi encendido.

**Lo que se pierde:** quien no tenga Android (iPhone) se queda sin control desde el navegador. Era una experiencia pobre de todos modos (misma red, buscar la IP, sin contraseña). El camino para iPhone será una app propia o un navegador con Bluetooth, no el WiFi.

## La función nueva: «Actualizar por WiFi»

En **Ajustes → Sistema**, fila «Actualizar por WiFi» (sin subtítulo, por decisión del dueño). Va en el **modo de actualización**, el arranque aparte que ya existe (`update.c`): allí el Bluetooth no arranca y su RAM se libera, así que el WiFi y el HTTPS caben de sobra. En el modo normal quedan unos 9 KB de RAM interna libres, poco para arrancar el WiFi.

### Pasos en el reloj

1. Ajustes → «Actualizar por WiFi» → «El reloj se reiniciará para buscar actualizaciones. ¿Seguir?».
2. Reinicia en modo actualización:
   - **Con red guardada:** «Conectando a Casa…», con un botón «Otra red».
   - **Sin red, o si falla:** la lista de redes de alrededor, ordenadas por señal y con candado si tienen contraseña, y abajo «Otra red…» para una oculta.
3. Al elegir una red con contraseña sale un **teclado en pantalla**: minúsculas, mayúsculas, números y símbolos, con un botón para ver u ocultar lo escrito. La red se guarda solo cuando la conexión funciona.
4. «Buscando versión nueva…», usando el mismo manifiesto que lee la app:
   - **Sin novedad:** «Tienes la última versión (3.0.0-beta.15)» y [Volver].
   - **Hay una:** «Hay una versión nueva: 3.0.0-beta.16 (2,1 MB). Tienes la 3.0.0-beta.15. Tarda de 1 a 3 minutos.» con [Actualizar] y [Ahora no].
   - **Si el reloj tiene una más nueva que la publicada** (una de prueba), no se ofrece la publicada.
5. Descarga con la barra de progreso de siempre, comprobando el SHA-256. Luego reinicia y avisa «Actualizado a 3.0.0-beta.16».

### Salvaguardas

- **Batería:** no empieza con menos del 30 % sin cable; lo dice y pide enchufarlo.
- **Sin tocar nada durante 2 minutos,** vuelve solo al modo normal.
- **Si algo falla** (sin WiFi, sin internet, descarga mala), lo dice con palabras claras y sigue con la versión que tiene. Eso ya lo hace hoy.
- **Redes con página de acceso** (hoteles, aeropuertos): no se pueden usar, y se avisa.
- La comparación de versiones entiende `beta.N`, así que nunca ofrece bajar de versión.

### Por qué un teclado en el reloj

Es la única forma de que funcione **de verdad sin otro aparato**. La alternativa era que el reloj abriera su propia red y la contraseña se escribiera en un navegador, pero eso vuelve a pedir un móvil o un ordenador. Escribir una contraseña larga en el reloj es incómodo, pero se hace una vez. Y quien tenga la app puede seguir mandando la red desde el móvil, como hoy.

## Fases

1. **Comparación de versiones y modo de actualización interactivo:** comprobar y preguntar antes de descargar, salvaguardas, toque en ese modo y orden de consola para probarlo con la red guardada. La orden `update apply` de la app sigue igual, sin preguntar, porque el usuario ya confirmó en el móvil.
2. **Lista de redes y teclado** en el modo de actualización, con el estilo Marea Solsticial y respetando las esquinas redondeadas.
3. **Fila en Ajustes → Sistema.** Probar de punta a punta con la red de casa y con el servidor de pruebas del PC (una versión «nueva» falsa).
4. **Quitar el WiFi del modo normal:** `web.c` y el punto de acceso, SNTP y tiempo por WiFi, ajuste y botón rápido, retirar la esfera WiFi, la página y la app («Red para actualizar»), la orden de voz y `tests/wifi`. Medir la RAM ganada en `Free heap after start`.
5. **Documentación:** README, wiki (Manual, Ajustes, Arquitectura, Protocolo, Página de control, Esferas), CHANGELOG, novedades y CLAUDE.md.

Esfuerzo orientativo: las fases 1–3 son lo grueso (el teclado, sobre todo); la 4 es sobre todo quitar y comprobar que nada se rompe.

## Cómo quedó

- **RAM:** `Free heap after start` pasó de 12 727 a 86 783 bytes al no arrancar el WiFi en el modo normal.
- **Probado en el reloj** con el servidor de pruebas del PC: al día, versión nueva (oferta, descarga, instalación y reinicio), SHA-256 erróneo y manifiesto roto; lista de redes, teclado y conexión a mano.
- **Red mallada:** un nodo asociaba sin dar IP; la vigilancia baja de 20 a 10 s y la conexión y la búsqueda del manifiesto tienen 45 s.
- **Ajustes rápidos:** el hueco del botón WiFi lo ocupa el modo noche; *Silencio* pasa a una campana.
- **HUD** enseña la batería en lugar de la señal WiFi.
- **Herramientas:** `tools/web_previews.py` captura por la consola serie (`sershot`), y la consola gana `tap x y`, `alarms` y `update here [manifiesto]`. Los tests restauran los ajustes por la consola serie en vez de por HTTP.
- **Pendiente:** la página de control ya no tiene dirección pública para quien no use la app (solo `http://localhost` con Web Bluetooth). Si hace falta, se puede publicar en GitHub Pages.
