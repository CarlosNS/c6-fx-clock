# Plan: la tienda de esferas

El 30 de noviembre de 2026 el dueño decidió que Marea tenga una **tienda de esferas**, al estilo de una tienda de apps pero solo de esferas. El reloj traerá unas pocas de serie y el resto se descargará desde la app o desde una web. Cualquiera podrá enviar las suyas, y el dueño aprobará cada una antes de publicarla. Habrá descripciones, comentarios, valoraciones, donaciones y un simulador para desarrolladores y usuarios.

Este documento recoge las decisiones y el plan. **Todavía no hay nada implementado.**

## Decisiones del dueño

- **Marea es un reloj y siempre lo será.** La tienda es solo de esferas: nada de apps.
- **De serie, 13 esferas más Mis esferas:** Plasma, Lava, Dunas, Corriente, Aventura, RPG, Estrellada, Caleidoscopio, Lluvia, Globos, Clásico, Ónix y Engranajes. La base es así de corta por limpieza visual y para dar vida a la tienda.
- **Las otras 17 se portan al formato de la tienda** y se publican en ella: Cubo 3D, Túnel, Vida, Synthwave, Mariposa, HUD, Gol, Earthrise, Trueno y peluches, Sakura, Agujero negro, Disfruta, WiFi, Coloso, Tiempo, Feria de Sevilla y El escultor. Solo se portan estas; las de serie siguen en C dentro del firmware.
- **Dos tipos de esfera desde el principio:**
  - de diseño, hechas con el editor sin programar;
  - de código, para desarrolladores.
- **Toda clase de esferas, siempre que el dueño las valide,** juegos incluidos. Norma fija: toda esfera muestra la hora.
- **Siempre gratis.** Donaciones al estilo «Invítame a un café», tanto para el proyecto como para cada esfera. El dinero va del usuario al autor sin pasar por la tienda.
- **Se acepta un servidor propio** para comentarios y valoraciones; no tiene que ir todo en GitHub.
- **Instalación desde la app y desde la web,** con el reloj conectado al ordenador por USB.
- **Licencias:**
  - el kit de esferas, con licencia MIT;
  - cada autor elige una licencia abierta para su esfera;
  - al enviarla, acepta un texto corto (ver «Licencias y envío»).

## Viabilidad

Viable, con un riesgo principal. Hoy cada esfera es C compilado dentro del firmware; una esfera descargable necesita un formato que el reloj ejecute sin recompilarse.

- **Esferas de diseño:** son la evolución de Mis esferas (`fx_custom.c`), que ya hace esto con un `face.json` e imágenes. Sin riesgo técnico serio.
- **Esferas de código:** WebAssembly con el motor WAMR, compilado por adelantado (AOT) para el Xtensa del S3 en el CI de la tienda.
  - **A favor:** el mismo `.wasm` corre en el navegador, así que el simulador da exactamente lo mismo que el reloj. Además, la esfera solo puede hacer lo que la API le deja.
  - **Riesgos:**
    - la velocidad: el reloj ya va justo, a 25–30 fps en nativo;
    - la RAM interna: unos 70 KB libres con WiFi y Bluetooth, y unos pocos KB de más bastan para que la microSD deje de leer.
  - **Primero se comprueba (fase 0).**
- **Plan B si WebAssembly no da la talla:** C nativo cargable (ELF), pero **compilado siempre por el CI de la tienda** a partir de código revisado por el dueño, y firmado. El reloj solo carga ELF con esa firma. Se pierde el aislamiento, y queda la revisión del código como garantía. El simulador compilaría el mismo C a WebAssembly para el navegador.
- **Espacio:** la partición `storage` de la flash, de unos 18 MB, está sin usar. Las esferas instaladas van ahí y no a la microSD, por dos razones:
  - funcionan sin tarjeta;
  - no gastan los 6 mA que cuesta la tarjeta desde que se le habla.

## Conceptos

### Los dos tipos de esfera

| | De diseño | De código |
|---|---|---|
| Quién las hace | Cualquiera, con el editor de la app o de la web | Desarrolladores, en C (u otro lenguaje que compile a WebAssembly) con el kit |
| Qué son | `esfera.json` con capas: fondos e imágenes por tramos del día, animaciones, agujas propias, textos, datos (pasos, batería, tiempo…) | Un `.wasm` con `enter()` y `render(fb, t, dt)`, como las esferas actuales, más sus recursos |
| Cómo se pintan | Un único intérprete en el firmware y otro en JavaScript (el del editor) que siguen las mismas reglas | El mismo `.wasm` en el reloj (AOT) y en el navegador |

### El paquete `.marea`

Un zip con:
- `esfera.json`:
  - `id` estable (`autor.nombre`), nombre y descripción en español e inglés;
  - autor, licencia del código y licencia del arte;
  - `version` y `api` (la versión mínima de la API);
  - tipo, etiquetas, enlace de donación del autor y ajustes propios.
- Recursos: imágenes, animaciones y fuentes.
- El `.wasm` en las de código. El CI añade la versión AOT; nunca la manda el autor.

### Identificadores estables

Hoy los relojes guardan la esfera elegida por su posición en `fx_list` (por eso nunca se reordena y las retiradas no se reutilizan), con un máximo de 62 por las máscaras `fx_off`. Con la tienda:
- **Las de serie** reciben también un id de texto (`marea.plasma`…) sin perder su número.
- **Las instaladas** viven fuera de `fx_list`, como ya hacen las de Mis esferas con sus carpetas. El límite de 62 no les afecta.
- **Las 17 que salen de la base** quedan en `fx_list` como entradas «trasladadas a la tienda», con su id. Un reloj que tenga elegida una de ellas sabe cuál pedir.

## Arquitectura

| Pieza | Qué hace |
|---|---|
| **Reloj** | Disco de esferas en la partición `storage` (LittleFS); instala, actualiza y quita paquetes por Bluetooth, WiFi y USB. Ejecuta los dos tipos y vuelve a una esfera de serie si una falla |
| **Kit de esferas** (MIT) | Cabecera de la API, las ayudas de dibujo que usan las esferas de hoy (fuentes, `hsv565`, tablas de seno, lienzo de pixel art de `art.c`, escenas pintadas), una plantilla y el compilador listo para usar (contenedor o descarga) |
| **Simulador** | Pantalla de 410×502 con las esquinas reales (radio de unos 120 px y los 2 px del borde que se pierden), control de la hora para pasar el día acelerado, datos simulados, toques y un medidor de coste orientativo. Funciona en la web de la tienda, dentro de la app y en local con un comando |
| **Repositorio `marea-esferas`** | Una carpeta por esfera. Un envío es un Pull Request; aprobarlo es fusionarlo |
| **CI** (GitHub Actions) | Comprueba esquema, tamaños, licencias, que muestre la hora y que no falle en el simulador. Compila el AOT, genera la ficha (capturas animadas y miniaturas como `fxN.webp` y `thumb/fxN.jpg`) y publica el catálogo |
| **Catálogo** | `catalogo.json` y los paquetes en GitHub Pages. La app, la web y el reloj lo leen igual que el manifiesto de actualizaciones |
| **Tienda en la app** | Sección nueva: explorar, buscar, ficha con vista en el simulador, instalar, actualizar, quitar, comentar, valorar y donar |
| **Web de la tienda** | Lo mismo en una página pública. Instala con el reloj conectado por USB mediante Web Serial (solo Chrome y Edge de escritorio, como el instalador web) |
| **Servidor** (Cloudflare Workers con su base de datos, gratis a esta escala) | Comentarios, valoraciones, denuncias, contador de descargas, envíos desde la app y panel de moderación para el dueño |

## API v1 de las esferas de código

Pequeña a propósito: una esfera dibuja y lee, nada más.

- **Dibujar:**
  - en el lienzo ancho (274×336, ampliado ×1,5) o en el nativo (410×502);
  - el lienzo está en la memoria del `.wasm`, así que la ampliación lo lee de ahí sin copias extra;
  - funciones del kit para texto, imágenes y figuras.
- **Leer:**
  - hora y fecha, formato de 12 o 24 h e idioma;
  - batería y carga, pasos, el tiempo de la ciudad elegida (lo usa Tiempo);
  - inclinación (acelerómetro), temperatura del chip y batería (las usa HUD);
  - redes WiFi cercanas, solo intensidades y número (las usa la esfera WiFi).
- **Recibir:** toques y arrastres.
- **Ajustes propios:** se declaran en `esfera.json` (color, lista, interruptor…) y la app dibuja su panel sola, como hoy los bloques `wx` y `cl`.
- **Prohibido:** red, archivos, Bluetooth, sonido, ejecutar con la pantalla apagada y cambiar ajustes del reloj.
- **Límites:**
  - memoria máxima por esfera (en la PSRAM);
  - tiempo máximo por fotograma;
  - tamaño máximo del paquete.

  Si una esfera se pasa o se cuelga, el reloj la para, vuelve a una esfera de serie y la marca para no volver a cargarla al arrancar. Así se evita un bucle de reinicios con el vigilante de 8 s. Las cifras salen de la fase 0.
- **Versionado:** cada esfera declara la `api` que necesita; el reloj dice cuál tiene, y la tienda solo ofrece las compatibles.

## Licencias y envío

**Por qué hacen falta.** Sin licencia, todos los derechos son del autor, y la tienda no podría publicar, compilar, hacer capturas, adaptar la esfera a una API nueva ni corregirla si el autor desaparece.

- **Kit con MIT:** si fuera GPL, como el firmware, toda esfera de código tendría que ser GPL.
- **Licencias admitidas:**
  - código: cualquier licencia abierta reconocida por la OSI (MIT, GPL, Apache…);
  - arte: CC0, CC BY o CC BY-SA;
  - fuentes: OFL.
- **Texto que el autor acepta al enviar:** «Acepto que Marea publique esta esfera, la compile, genere sus capturas y la adapte a versiones nuevas del reloj. Sigue siendo mía y puedo pedir que se retire. Todo lo que contiene es obra mía o tiene licencia libre, y no muestra a nadie sin su permiso.»
- **Retirada:** procedimiento para que un autor o un tercero con derechos pida quitar una esfera.

## Normas de revisión (lo que valida el dueño)

El CI hace lo automático; el dueño mira lo que no se puede automatizar:
- muestra la hora y se lee bien con las esquinas redondeadas;
- sin marcas, relojes famosos, personajes ni arte copiado (como exige ya `THIRD-PARTY-NOTICES.md`);
- sin fotos de personas identificables, salvo que conste su permiso: ojo con las esferas del editor hechas con fotos personales;
- contenido apto para todo el mundo;
- calidad mínima y consumo razonable.

## Donaciones

- **Del proyecto:** un botón «Invitar a un café» en la app, la web del reloj, la web de la tienda y el README.
- **De cada esfera:** el enlace del autor (Ko-fi, Buy Me a Coffee, GitHub Sponsors…) en su `esfera.json`, visible en la ficha.
- **La tienda no toca el dinero:** sin pasarela ni impuestos que gestionar.

## Fases

| Fase | Qué | Esfuerzo |
|---|---|---|
| 0 | Prueba de concepto de WebAssembly | Medio |
| 1 | Cimientos en el reloj | Alto |
| 2 | Esferas de diseño | Medio |
| 3 | Esferas de código y portar las 17 | Muy alto |
| 4 | La tienda (catálogo, app y web) | Alto |
| 5 | Envíos de la comunidad | Medio |
| 6 | Servidor: comentarios, valoraciones y moderación | Medio-alto |
| 7 | Versión con la base de 13 y apertura de la tienda | Medio |

La fase 6 puede hacerse en paralelo con la 3 o la 4. La tienda abre al público en la fase 7, a la vez que la versión del firmware con la base corta: quien actualice tiene que poder recuperar las esferas que salen.

### Fase 0: prueba de concepto de WebAssembly

1. Integrar WAMR en el firmware (ESP-IDF 5.5) con sus búferes en la PSRAM.
2. Portar **Lava** (lienzo ancho y sencilla) a C contra un borrador de la API y compilarla a `.wasm` y a AOT para Xtensa.
3. Medir:
   - fps frente a la versión nativa;
   - RAM interna libre al arrancar (línea `Free heap after start` de `tools/bootlog.py`);
   - que la microSD siga leyendo con el Bluetooth en marcha;
   - tamaño del motor en la flash.
4. Ejecutar el mismo `.wasm` en una página y comparar fotogramas con el reloj.

**Hecho cuando:**
- Lava en WebAssembly da al menos el 80 % de los fps nativos;
- la RAM interna libre no baja más de unos 2 KB;
- el navegador pinta lo mismo que el reloj.

Si no se cumple, se pasa al plan B (ELF firmado).

### Fase 1: cimientos en el reloj

1. Partición `storage` formateada como LittleFS: el disco de esferas.
2. Paquete `.marea` y su lectura.
3. Órdenes para instalar, listar, actualizar y quitar, iguales por Bluetooth, WiFi y consola serie (`control.c`). La transferencia, por trozos y con reanudación.
4. Ids estables para las de serie y para las instaladas. Las instaladas entran en el orden del reloj (selector, deslizar, BOOT) detrás de las de serie.
5. Esfera de reserva cuando una instalada falla o falta, y aviso en la app.
6. Comprobar que la consola serie por USB convive con el modo USB de la microSD (TinyUSB).

**Hecho cuando:** un paquete de prueba se instala por las tres vías, se elige, sobrevive a un reinicio y se quita.

### Fase 2: esferas de diseño

1. Ampliar el formato de Mis esferas a capas:
   - fondos e imágenes por tramos del día;
   - animaciones;
   - agujas e imágenes propias;
   - textos y datos (pasos, batería, tiempo, fecha).
2. Separar el pintado del editor (`src/webapp/`) como librería compartida: es el simulador de las esferas de diseño.
3. El editor, también en la web de la tienda y no solo en la app.
4. Exportar e importar paquetes `.marea`. Las Mis esferas actuales se convierten solas.

**Hecho cuando:** una esfera hecha en el editor se ve igual en el simulador y en el reloj, y se puede pasar a otro reloj como paquete.

### Fase 3: esferas de código y portar las 17

1. API v1 cerrada y kit con licencia MIT: cabecera, ayudas de dibujo, plantilla y compilador listo para usar.
2. Simulador de `.wasm` en el navegador y comando local para desarrolladores.
3. **Modo desarrollador «Probar en mi reloj»:** instalar una esfera propia sin aprobación, solo en el reloj de quien la hace.
4. Portar las 17 que salen de la base. Son la mejor prueba del kit: las más exigentes son Trueno y peluches y El escultor, por las escenas pintadas, y Tiempo, HUD y WiFi, por los datos.
5. Reescribir la guía de la wiki `Crear-una-esfera.md` en dos: con el editor y con código.

**Hecho cuando:** las 17 funcionan instaladas desde paquetes, con los mismos fps que en nativo (o casi), y un desarrollador puede hacer una esfera siguiendo solo la guía.

### Fase 4: la tienda

1. Repositorio `marea-esferas` con las 17 portadas como contenido inicial.
2. CI: validar, compilar el AOT, generar fichas y capturas y publicar `catalogo.json` en Pages.
3. Sección Tienda en la app: explorar, buscar por grupo y etiqueta, ficha con simulador, instalar, actualizar y quitar.
4. Web de la tienda con lo mismo e instalación por USB (Web Serial).
5. Donaciones: botón del proyecto y enlace de cada autor.
6. Aviso de actualizaciones de esferas instaladas.

**Hecho cuando:** se instala una esfera desde la app y otra desde la web con el reloj por USB, y una versión nueva en el repositorio llega como actualización.

### Fase 5: envíos de la comunidad

1. Desarrolladores: Pull Request con plantilla y comprobaciones del CI.
2. Usuarios del editor: botón «Publicar» en la app y en la web, que manda el paquete al servidor y este abre el Pull Request.
3. Casilla de licencia y el texto de aceptación; lista de revisión para el dueño.
4. Página de normas para autores y procedimiento de retirada.

**Hecho cuando:** una esfera enviada desde la app llega como Pull Request lista para revisar, y al fusionarla aparece en la tienda.

### Fase 6: servidor

1. Comentarios y valoraciones de 1 a 5, con cuenta (ver «Por decidir»).
2. Denuncias, ocultación y bloqueo de usuarios; panel de moderación.
3. Contador de descargas sin datos personales.
4. Política de privacidad (RGPD) y condiciones de uso. Si la app entrara en Google Play, su política de contenido generado por usuarios exige justo esto.

**Hecho cuando:** se puede comentar y valorar desde la app y la web, y el dueño modera desde el panel.

### Fase 7: base de 13 y apertura

1. Quitar del firmware el código de las 17 portadas; sus entradas quedan como «trasladadas a la tienda».
2. Migración: si un reloj tenía elegida una de ellas, la app o el reloj por WiFi la instalan desde la tienda al conectar. Mientras tanto, se muestra una de serie con un aviso.
3. Documentación: README, wiki (página nueva de la tienda, manual y guías), `CHANGELOG.md`, `novedades.json` y la norma de las esferas nuevas en `CLAUDE.md` (las nuevas irán a la tienda, no al firmware).
4. Publicar firmware, app y tienda a la vez (con permiso expreso del dueño, como siempre).

## Por decidir

- **Cuenta para comentar y valorar:** con Google, con GitHub o con ambas.
- **Dirección de la web de la tienda:** dentro de las Pages actuales o en un repositorio propio.
- **Plataforma de donaciones del proyecto:** Ko-fi, Buy Me a Coffee o GitHub Sponsors.
- **Cifras de la API:** memoria y tiempo por fotograma, y tamaño máximo del paquete (salen de la fase 0).
- **Modo siempre encendida:** si las esferas deben ofrecer una versión reducida para él.
