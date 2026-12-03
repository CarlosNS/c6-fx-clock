Guía para crear una esfera nueva y enviarla al proyecto. Una esfera es un fichero C que dibuja la pantalla entera 30 veces por segundo, hora incluida. No hace falta saber nada del resto del firmware: Bluetooth, ajustes, gestos y app ya funcionan solos con cualquier esfera nueva.

**Índice:** [En 5 minutos](#en-5-minutos) · [Cómo funciona](#cómo-funciona-una-esfera) · [La pantalla](#la-pantalla) · [El tiempo](#el-tiempo-animación-y-hora) · [Dibujar la hora](#dibujar-la-hora) · [Herramientas de dibujo](#herramientas-de-dibujo) · [Rendimiento](#rendimiento-30-fps) · [Memoria](#memoria) · [Interactiva](#esfera-interactiva) · [Ajustes propios](#ajustes-propios) · [El catálogo](#el-catálogo) · [Probarla](#probarla) · [Normas](#normas) · [Enviarla](#enviarla)

## En 5 minutos

Necesitas el entorno para compilar el firmware ([[Compilar y contribuir]]) y, para verla, el reloj por USB.

```bash
python tools/new_face.py burbujas "Burbujas"
pio run -t upload
```

El primer comando crea `src/fx_burbujas.c` con una esfera que ya funciona y la da de alta en el firmware. El segundo la compila y la graba en el reloj. Elígela en el reloj (deslizando o en la app Esferas), en la app del móvil (sale la última de su grupo) o con la orden `fx N`, y empieza a cambiar el dibujo.

La plantilla pinta un degradado que cambia de color, una bola de luz que se mueve (y que puedes empujar con el dedo desde la app) y la fecha, la hora y la barra de segundos.

Opciones de `tools/new_face.py`:

| Opción | Qué hace |
|---|---|
| `id` | Nombre interno: minúsculas, números y `_` (`burbujas`). Da nombre al fichero y a las funciones |
| `label` | Nombre en la app (`"Burbujas"`), con tildes si quieres |
| `--native` | A resolución nativa, 410×502, en vez del lienzo ancho de 274×336 ([cuál elegir](#la-pantalla)) |
| `--group` | Sección de la app: `effects` (Efectos, por defecto), `games` (Videojuegos), `art` (Arte), `nature` (Naturaleza y espacio), `clocks` (Relojes y útiles) |
| `--desc` | Una frase para la app: qué se ve |
| `--hint` | Qué hace el dedo en el panel táctil de la app; si la pones, la app muestra el panel ([interactiva](#esfera-interactiva)) |
| `--dry-run` | Enseña lo que cambiaría sin tocar nada |

Si prefieres hacerlo a mano, el script solo toca cuatro sitios:

1. Crea `src/fx_<id>.c` con dos funciones, `<id>_enter` y `<id>_render`.
2. Declara las dos funciones en `src/fx.h` y suma 1 a `FX_COUNT`.
3. Añade la esfera **al final** de `fx_list` en `src/fx_common.c` ([por qué al final](#el-catálogo)).
4. Añade el fichero a `SRCS` en `src/CMakeLists.txt`.

## Cómo funciona una esfera

```c
void burbujas_enter(void);                                        // al elegirla
void burbujas_render(uint16_t *fb, uint32_t t, uint32_t dt);      // cada fotograma
```

- **`enter()`** se llama cada vez que alguien elige la esfera, aunque ya la hubiera usado antes. Aquí se reinicia el estado y se preparan tablas. Puede estar vacía.
- **`render(fb, t, dt)`** dibuja un fotograma completo en `fb`. El bucle principal (`src/main.c`) la llama hasta 30 veces por segundo y luego manda la imagen a la pantalla.
- Solo funciona una esfera a la vez. Su estado vive en variables `static` del propio fichero.
- La esfera no se ocupa de nada más: el brillo, el modo noche, el apagado de pantalla, los avisos y el código de emparejamiento los pinta o gestiona el firmware por encima.

## La pantalla

La pantalla es una AMOLED de 410×502 con las **esquinas redondeadas** (radio de unos 120 píxeles) y los 2 píxeles de cada borde que pueden no verse. Una esfera dibuja siempre la pantalla entera, en uno de estos dos lienzos:

| | Lienzo ancho (por defecto) | Nativo (`--native`) |
|---|---|---|
| Tamaño | `WW` × `WH` = 274 × 336 | `FW` × `FH` = 410 × 502 |
| Al enviarlo | se amplía ×1,5 y se suaviza | tal cual |
| Radio de las esquinas | `WIDE_CORNER_R` = 80 | `BOARD_LCD_CORNER_R` = 120 |
| En `fx_list` | `.res = FX_WIDE` | `.res = FX_NATIVE` |
| Para | esferas animadas en toda la pantalla: cuesta la mitad de dibujar | esferas con detalle fino que se mueven poco (Plasma lo usa con bloques de 2×2) |

La plantilla define `W` y `H` al principio con las medidas de su lienzo. Hay un tercer lienzo, el antiguo de 172×320 (`FX_COMPAT`), que ya no usa ninguna esfera.

- **Esquinas:** no pongas texto ni nada importante en ellas. Una regla práctica en el lienzo ancho: en las 40 filas de arriba y de abajo, deja unos 30 píxeles a cada lado; en el centro, la anchura entera es visible. Un fondo que llegue a las esquinas queda bien, porque el panel las recorta.

- **Píxeles:** `fb[y * W + x]`, de arriba a la izquierda hacia la derecha y hacia abajo.
- **Color:** RGB565 con los bytes ya invertidos para el bus SPI. Crea siempre los colores con `rgb565(r, g, b)` (0–255) o `hsv565(h, s, v)` (los tres 0–255; `h` da la vuelta al llegar a 256). No escribas valores a mano como `0xF800`: saldrían otros colores.
- **Pinta todos los píxeles en cada fotograma.** Hay dos búferes que se alternan: el `fb` que recibes contiene la imagen de **hace dos fotogramas**, no la anterior. Lo que no pintes saldrá con parpadeo. Lo normal es empezar con un fondo completo (un degradado, `gfx_fill`, una imagen calculada).

## El tiempo: animación y hora

Hay dos relojes distintos, y conviene no mezclarlos:

**`t` y `dt`, para animar.** `t` son milisegundos de animación desde el arranque y `dt` los milisegundos desde el fotograma anterior. Los dos ya vienen multiplicados por el ajuste *Velocidad de las animaciones*: si el usuario la pone al 50 %, `t` avanza a la mitad. Anima siempre con `t` (posiciones, fases, colores) y con `dt` (física: `pos += vel * dt`). No uses `esp_timer_get_time()`, porque entonces tu esfera ignoraría la velocidad.

**`g_now`, para la hora real.** Se actualiza en cada fotograma (`src/clock.h`):

| Campo | Qué es |
|---|---|
| `g_now.valid` | `false` hasta que el móvil o internet le dan la hora. Los ayudantes de abajo ya pintan `--:--` |
| `g_now.h`, `m`, `s`, `ms` | Hora (0–23), minuto, segundo y milisegundo |
| `g_now.day`, `mon`, `year`, `wday` | Fecha; `mon` es 1–12 y `wday` 0 = domingo |
| `g_now.minute_ms` | Milisegundos dentro del minuto actual, para animaciones que duran un minuto exacto |

- Para la hora en pantalla usa `clock_display_hour()`, que respeta el ajuste de 12/24 h, en vez de `g_now.h`.
- Si dibujas segundos, respeta `g_app.show_secs` (ajuste *Mostrar segundos*). `clock_draw_seconds_bar` ya lo hace.
- Para efectos que dependen de la hora del día (cielo, sol, luna), la orden `dbgtime 21 30` finge esa hora y `dbgtime -1 0` vuelve a la real ([cómo mandar órdenes](#probarla)).

## Dibujar la hora

Cada esfera dibuja su propia hora, como mejor le quede. Ayudantes de `src/fx.h`:

| Función | Qué dibuja |
|---|---|
| `clock_draw_row(fb, &font, y, espacio, relleno, borde, modo)` | `HH:MM` en una fila centrada, con los dos puntos parpadeando |
| `clock_draw_stacked(fb, &font, y, hueco, relleno, borde, modo)` | Horas encima de minutos; devuelve la `y` de debajo |
| `clock_row_grad(fb, &font, cx, y, espacio, arriba, abajo, borde, sombra)` | `HH:MM` con relleno degradado y sombra |
| `clock_draw_seconds_bar(fb, x, y, w, h, color, fondo)` | Barra del minuto en curso (solo si los segundos están activados) |
| `clock_date_str(buf)` | Texto `"MIE 4 NOV"` |
| `clock_hhmm(buf, dos_puntos)` | Texto `"09:41"`, para dibujarlo a tu manera |

`modo` es `FONT_FILL`, `FONT_OUTLINE` o los dos (`FONT_FILL | FONT_OUTLINE`). El borde oscuro hace la hora legible sobre cualquier fondo.

Fuentes de dígitos grandes con antialias (`src/fonts.h`, generadas por `tools/gen_fonts.py`):

| Estilo | Enorme (176 px) | Grande (104 px) | Mediana (60 px) | Pequeña (34 px) |
|---|---|---|---|---|
| Redonda | `font_round_xxl` | `font_round_xl` | `font_round_m` | `font_round_s` |
| 7 segmentos | `font_seg_xxl` | `font_seg_xl` | `font_seg_m` | `font_seg_s` |
| Caligráfica | | | `font_nib_m` | `font_nib_s` |

Las enormes son para las esferas nativas (en el lienzo ancho, la grande ya ocupa casi la mitad de la pantalla).

Para otros textos:

| Función | Uso |
|---|---|
| `ui_text(fb, &ui_s, x, y, texto, relleno, borde, modo)` | Texto proporcional con antialias, admite tildes (`ui_s`, `ui_m`); `ui_width` mide |
| `gfx_text` / `gfx_text_ol(fb, x, y, texto, color, [borde,] escala, [grosor])` | Fuente pixelada 5×7 de cualquier tamaño (escala 1, 2, 3…); `gfx_text_width` mide |
| `pix_digits_draw(fb, x, y, texto, escala, degradado[4], borde)` | Dígitos de pixel art con biselado, para esferas de videojuego |

## Herramientas de dibujo

Todas recortan a la pantalla, así que puedes dibujar medio fuera sin miedo (`src/gfx.h`):

| Función | Dibuja |
|---|---|
| `gfx_fill`, `gfx_fill_rect` | Pantalla entera o rectángulo de un color |
| `gfx_line`, `gfx_tri`, `gfx_poly` | Línea, triángulo, polígono relleno (hasta 160 vértices) |
| `gfx_circle`, `gfx_ring` | Círculo relleno, anillo |
| `gfx_aa_capsule` | Segmento con extremos redondos y antialias (agujas, trazos); coordenadas en 1/16 de píxel |
| `gfx_glow` | Halo de luz que se difumina desde el centro |
| `gfx_darken_rect` | Oscurece un rectángulo redondeado, para paneles detrás de la hora |
| `gfx_blend(fondo, color, alfa)` | Mezcla dos colores (alfa 0–16) |
| `sprite_draw`, `sprite_draw_scaled` | Sprites de pixel art (`src/sprites.h`) |

Para cálculos:

| Ayudante | Para qué |
|---|---|
| `sin_q14[1024]` | Seno en 1024 pasos por vuelta, valores −16384…16384: `(sin_q14[fase & 1023] * radio) >> 14`. El coseno es `fase + 256` |
| `sin_u8[256]` | Seno de 0 a 255, para plasmas y paletas |
| `fx_hash(x, y)` | Número pseudoaleatorio fijo para cada `(x, y)`: ruido, estrellas, texturas que no parpadean |
| `fx_rand()` | Número aleatorio (cambia en cada llamada) |
| `gfx_isqrt32` | Raíz cuadrada entera |

Las esferas existentes son el mejor manual: `fx_plasma.c` (nativa, un efecto por píxel), `fx_tunnel.c` (tablas precalculadas), `fx_synth.c` (escena con perspectiva), `fx_weather.c` (esfera analógica y datos del móvil), `fx_classic.c` (reloj realista que sigue las esquinas de la pantalla) y `fx_goal.c` (una escena dibujada en su propio búfer y compuesta en la pantalla).

### Escenas pintadas de antemano

Para una ilustración con mucho detalle (volumen, tramado, contornos de color), lo mejor es pintarla en el PC y que el reloj solo la ponga y anime encima. Así está hecha *Trueno y peluches* (`fx_metal.c`):

- `tools/metal_art.py` pinta cada escena en el lienzo de `art.c` (137×168) con formas suaves (campos de distancia unidos con suavidad, nada de rectángulos planos), las ilumina con una luz de la escena y elige el tono de una rampa de 3 a 7 colores, con un tramado de damero donde se juntan dos. Los detalles pequeños (ojos, costuras) se ponen píxel a píxel.
- Escribe `src/fx_metal_art.h`: una paleta y cada fotograma comprimido en tramos de `<veces, color>` (unos 15–28 KB por fotograma; hay sitio de sobra en la flash). Un fotograma puede ser un *sprite*: el color `METAL_..._KEY` es transparente, y así lo que se mueve (postes, focos, fuego) va entre el fondo y lo de delante.
- En la esfera: `art_rle()` (o `art_rle_key()` para un sprite) pone la imagen en `art`, encima se anima con `art_px`/`art_tint`, `art_blit()` la lleva a la pantalla y al final se dibuja la hora.
- Revisa cada escena con `python tools/metal_art.py <carpeta> <escena>`, que deja una vista previa con las esquinas, y luego en el reloj con `dbgtime h m`.

## Rendimiento: 30 fps

El ESP32-S3 tiene dos núcleos a 240 MHz con coma flotante. La esfera se dibuja en un núcleo mientras el otro envía el fotograma anterior a la pantalla. Hay 33 ms por fotograma, y la esfera no debería pasar de unos 25 ms de media.

**Lo que más cuesta es escribir la memoria:** los fotogramas viven en la PSRAM, que se escribe a unos 30 MB/s mientras la pantalla lee a la vez. Solo rellenar el lienzo ancho cuesta unos 6 ms, y el nativo unos 13 ms. Por eso el lienzo ancho es el de por defecto.

- **Escribe cada píxel una vez.** Mejor calcular el color final y escribirlo que pintar el fondo y luego encima varias capas. Escribir filas enteras seguidas (o con `memcpy`) es más rápido que saltar por la pantalla.
- **`float` sí, pero con cuidado:** la FPU suma y multiplica rápido, pero `sinf`, `sqrtf`, `atan2f` y las divisiones siguen siendo caras dentro de un bucle por píxel. Las divisiones de 64 bits, todavía más: una sola por píxel puede costar 10 fps.
- **Saca del bucle lo que no cambia:** lo que depende solo de `y`, calcúlalo una vez por fila; lo que depende solo de `x`, en una tabla por fotograma (como `fx_plasma.c`).
- **Tablas en vez de funciones caras:** `sin_q14` en vez de `sinf`, tablas de distancia o ángulo creadas en `enter()`, paletas de 256 colores en vez de `hsv565` por píxel.
- **Evita divisiones dentro de los bucles:** usa desplazamientos (`>> 8`) o multiplica por un inverso calculado antes.
- **Dibuja a menos resolución lo que es suave** (cielos, nieblas) y amplíalo: `fx_goal.c` dibuja los jugadores a media resolución.

Para medir:
- **`ovl 1`** pinta en la pantalla el nombre de la esfera y los fps; `ovl 0` lo quita.
- **`status`** (por Bluetooth, `get status`) devuelve `fps`, `rus` (tiempo medio de dibujo en µs) y `rmax` (el peor del último segundo).
- **Todas las esferas:** con `ovl 1` puesto, pásalas con `fx N` y mira que ninguna baje de 30 fps.

## Memoria

El reloj tiene 8 MB de PSRAM, pero poca RAM interna libre: unos 87 KB al arrancar, compartidos con todo lo demás (Bluetooth, microSD, apps).

- Las tablas `static` de tu fichero ocupan RAM interna siempre, aunque la esfera no esté puesta: pocos KB, como mucho.
- **Búferes grandes, en la PSRAM**, reservados una sola vez en `enter()` con `heap_caps_calloc(1, tamaño, MALLOC_CAP_SPIRAM)` y guardados en una variable `static` (así no se reservan otra vez al volver a la esfera). Ejemplo: `fx_goal.c`.
- Para tablas grandes usa **`fx_scratch`**, 21 600 bytes compartidos entre esferas, porque solo una funciona a la vez. Resérvalo en `enter()` con un número propio (por convenio, el número de tu esfera), y rehaz las tablas solo si otra lo ha usado entretanto:

  ```c
  #define SCRATCH_ID 23  // el número de tu esfera: así no coincide con otra
  void burbujas_enter(void)
  {
      if (!fx_scratch_claim(SCRATCH_ID)) build_tables(fx_scratch);  // false = había otra: rehacer
  }
  ```

- Los datos que no cambian (paletas fijas, formas, sprites) decláralos `static const`: van a la flash, que sobra.
- No uses `malloc` en `render()`.

## Esfera interactiva

Si la esfera tiene `.hint` en `fx_list` (o usas `--hint` al crearla), la app muestra un panel táctil con ese texto. Al arrastrar el dedo, la esfera recibe el movimiento:

```c
int dx, dy;
app_take_drag(&dx, &dy);   // movimiento acumulado desde el fotograma anterior (y lo pone a 0)
```

También tienes `g_app.touch` (si el dedo está en el panel ahora mismo) y `g_app.tx`, `g_app.ty` (su posición, de 0 a 1000). Ejemplos: `fx_lava.c` (la bola sigue al dedo) y `fx_life.c` (dibujar células).

Un **toque** (dedo que se levanta sin moverse) llega como `g_app.touch` durante unos 120 ms sin ningún movimiento en `app_take_drag`: si al soltar no se ha movido nada, es un toque. Ejemplo: `fx_dunes.c` (arrastrar ilumina la arena, tocar lanza una onda).

**En el propio reloj** pasa lo mismo con la pantalla táctil: en una esfera interactiva, el dedo llega a la esfera como si fuera el panel de la app. Los gestos que empiezan en un borde siguen siendo del sistema (ajustes rápidos, lanzador), así que el dedo no se queda atrapado.

## Ajustes propios

Una esfera puede tener sus propios ajustes en la app, como el color de *Clásico* o la ciudad de *Tiempo*. Para un ajuste numérico:

1. **Valor:** un campo en `app_state_t` (`src/app.h`), por ejemplo `volatile int bub_size;`, y su valor por defecto en `g_app` (`src/main.c`).
2. **Ajuste:** una línea en `SETTINGS` de `src/settings.c`:

   ```c
   {"bsize", &g_app.bub_size, 1, 10, true, NULL},   // clave (≤ 15 letras), mín., máx., se guarda
   ```

   Con eso ya existe la orden `bsize 5` (por Bluetooth y por la consola), se guarda en el reloj y sale en `status`.
3. **Catálogo:** `.opts = "bb"` (dos letras cualesquiera) en la entrada de `fx_list`.
4. **App:** en `src/index.html`, dentro de la ventana de opciones de esfera (busca `data-opts="cl"`), un bloque que la app solo enseña con tu esfera, al pulsar *Opciones*:

   ```html
   <div class="hide stack" data-opts="bb">
     <span class="tt" data-en="Bubble size">Tamaño de las burbujas</span>
     <input type="range" id="bsize" min="1" max="10">
   </div>
   ```

   `data-en` es el texto en inglés. Después, en el script, `bind('bsize','bsize')` para que mover el control mande la orden. Añade `'bsize'` a la lista de `wks`, `nst`, `nen`, `chue` para que el control muestre el valor que tiene el reloj.
5. **Esfera:** lee `g_app.bub_size` en `render()`.

La app Android usa esta misma página, así que el ajuste sale también en la app al compilarla.

## El catálogo

Cada entrada de `fx_list` (`src/fx_common.c`) describe la esfera para el firmware y para la app:

| Campo | Ejemplo | Para qué |
|---|---|---|
| `.name` | `"BURBUJAS"` | Nombre corto en ASCII para el registro y la información de depuración |
| `.res` | `FX_WIDE` | Lienzo: `FX_WIDE` (274×336) o `FX_NATIVE` (410×502) |
| `.enter`, `.render` | `burbujas_enter`, … | Las dos funciones |
| `.label` | `"Burbujas"` | Nombre en la app |
| `.group` | `FX_G_EFFECTS` | Sección: `FX_G_EFFECTS`, `FX_G_GAMES`, `FX_G_ART`, `FX_G_NATURE`, `FX_G_CLOCKS` |
| `.hint` | `"Arrastra para…"` | Solo si es interactiva |
| `.desc` | `"Burbujas que…"` | Una o dos frases para la esfera actual en la sección Esferas de la app |
| `.opts` | `"bb"` | Solo si tiene [ajustes propios](#ajustes-propios) |

**Las esferas nuevas van siempre al final.** El número de cada esfera es su posición en la lista, y los relojes lo guardan (la esfera elegida, el cambio automático). Si insertas una en medio o reordenas, a quien actualice le cambiará la esfera. El cambio automático se salta las esferas que el usuario quita en la app (`fxoff` para las esferas 0 a 30 y `fxoff2` para las 31 a 61, dos máscaras de 31 bits: hay un `_Static_assert` en `fx.h` que avisa si pasas de 62 esferas). La app las agrupa por `.group`, así que el orden de la lista no se ve. La app lee el catálogo del propio reloj, así que no hay que tocarla.

**Para quitar una esfera, se retira, no se borra de la lista.** Su entrada se queda en `fx_list` como `{.name = "RETIRED", .retired = true, .label = "", .desc = ""}`, con un comentario que diga cuál era, y se borra su archivo `fx_*.c`, sus prototipos en `fx.h` y su línea en `src/CMakeLists.txt`. El reloj salta los números retirados (si uno estaba elegido, muestra la siguiente esfera), el catálogo los envía con grupo `-1` para que ni la app ni la página los enseñen, y `FX_COUNT` no cambia. Un número retirado no se reutiliza nunca: hoy lo están el 9, el 10, el 16 y el 20.

## Probarla

1. **Grábala:** `pio run -t upload`.
2. **Elígela:** deslizando en el reloj, en la app, o con la orden `fx N` (N = su número; el script lo dice).
3. **Órdenes:** cualquier orden (`fx 23`, `ovl 1`, `dbgtime 6 30`, `status`) se puede mandar:
   - por el **puerto serie**, como una línea de texto (115200 baudios; abrirlo no reinicia el reloj);
   - por **Bluetooth** desde el PC: `python tools/ble_console.py --cmd "fx 23"` (o sin `--cmd`, para escribirlas una a una);
4. **Captura:** `python tools/ble_shot.py --fx N --out fxNN.png` por Bluetooth, o `sershot` por la consola serie (el fotograma en texto hexadecimal; `tools/web_previews.py` lo convierte). Para otra hora, `dbgtime 21 30` antes. La captura es el lienzo de la esfera, sin las esquinas recortadas: comprueba que nada importante caiga en ellas.
5. **Comprueba:**
   - que va a 30 fps (`ovl 1`) con un `rus` medio por debajo de 25 000;
   - que nada importante cae en las esquinas redondeadas;
   - que se lee bien a distintas horas (`dbgtime`), en 12 y 24 h, con y sin segundos, y sin hora (`--:--` justo al encender);
   - que sigue bien al quitarla y volver a ponerla (`enter()` reinicia lo que debe);
   - si es interactiva, el panel táctil de la app.
6. **Vista previa para la app:** con el reloj por USB, `python tools/web_previews.py --faces N` (las capturas van por la consola serie y tardan unos segundos cada una) guarda `src/web/fxN.webp`, la imagen de la esfera en la app, y a partir de ella `src/thumbs/fxN.jpg`, su miniatura en el selector del reloj (`tools/face_thumbs.py`, 200×245; si cambias la vista previa a mano, lánzalo tú). Compila otra vez para que la miniatura entre en el firmware y la vista previa en la app.
7. **Tests:** `pytest -m now` (rápidos); con el reloj conectado, los de su modo (ver [[Compilar y contribuir]]). Cuentan las esferas a partir de `FX_COUNT`, así que una esfera nueva no los rompe.

## Normas

- **Todo dibujado por código.** Sin imágenes, fuentes ni sprites copiados de juegos, películas, series o webs. Inspirarse en un estilo (pixel art de 16 bits, Art Déco, un cuadro) está bien; copiar personajes o logotipos, no.
- **Obras de arte:** solo de dominio público, como *La noche estrellada* (Van Gogh, 1889), reinterpretadas por código. Indica la obra y el año en `.desc`.
- **Personas reales y marcas:** mejor no. Si la esfera se inspira en alguien, que no lo represente ni use su imagen ([THIRD-PARTY-NOTICES.md](https://github.com/CarlosNS/c6-fx-clock/blob/main/THIRD-PARTY-NOTICES.md)).
- **Estilo:** el del resto del código. Comentarios en inglés, textos de la app en español, un comentario al principio del fichero que explique la esfera.
- **Licencia:** al enviarla la aportas con la GPL-3.0-or-later, en las condiciones de [CONTRIBUTING.md](https://github.com/CarlosNS/c6-fx-clock/blob/main/CONTRIBUTING.md).

## Enviarla

Una pull request con:

- [ ] `src/fx_<id>.c` y los cambios de `fx.h`, `fx_common.c` y `CMakeLists.txt` (y de `app.h`, `settings.c`, `main.c` e `index.html` si tiene ajustes);
- [ ] una fila en la tabla de esferas del `README.md`, en su grupo;
- [ ] su vista previa para la app, `src/web/fxNN.webp`, y su miniatura del selector, `src/thumbs/fxNN.jpg`, hechas con `tools/web_previews.py`;
- [ ] su captura, `fxNN.png`, hecha con `tools/ble_shot.py`, adjunta a la pull request (el autor la añade a la página [[Esferas]] de la wiki);
- [ ] los fps y el `rus` medio que has medido, en la descripción;
- [ ] una línea en `CHANGELOG.md`, en la versión en preparación.

¿Dudas o una idea a medias? Abre una [issue](https://github.com/CarlosNS/c6-fx-clock/issues/new/choose) con la plantilla *Idea o esfera nueva* y lo hablamos antes de que le dediques horas.
