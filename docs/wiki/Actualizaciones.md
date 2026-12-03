Hay cuatro formas de actualizar el reloj. La normal es la primera.

| Forma | Cuándo | Necesita |
|---|---|---|
| **Desde la app, por Bluetooth** | Siempre que haya versión nueva, en cualquier sitio | La app Marea con internet en el móvil; el reloj desde la 3.0.0-beta.6 |
| **Desde el reloj, por WiFi** | Sin móvil a mano | Una red WiFi con internet; la guardada o la que elijas en el reloj |
| **Desde el PC, por Bluetooth** | Versiones de prueba, sin internet | El archivo `marea-ota.bin` y un adaptador Bluetooth |
| **Por USB** | Primera instalación, recuperación o cambio de particiones | Cable y Chrome/Edge (ver [[Instalación]]) |

## Desde la app, por Bluetooth

1. En la app: **Actualizaciones → Buscar actualización**. La app lo hace sola al abrirse y avisa con una notificación cuando sale una versión.
2. Si hay versión nueva, pulsa **Actualizar a la X** y confirma.
3. El **móvil** descarga la imagen de GitHub y comprueba su tamaño y su **SHA-256**.
4. Después se la pasa al reloj por Bluetooth. El reloj la va guardando en su otro hueco de memoria mientras sigue funcionando, con una pantalla que enseña el progreso.
5. Al terminar, el reloj vuelve a comprobar la huella, se reinicia con la versión nueva y la tarjeta dice cómo fue.

Tarda unos minutos. Durante ese tiempo, deja la app abierta (la pantalla del móvil no se apaga sola) y el reloj cerca. **El reloj no necesita WiFi**: funciona en la calle, con los datos del móvil.

Si se corta el Bluetooth, cierras la app o la imagen llega mal, el reloj lo descarta y **sigue con la versión que tenía**.

**Si hay versión nueva del reloj y de la app a la vez**, la app dice cuál va primero y solo deja pulsar esa: normalmente el reloj, y la app cuando la versión del reloj la necesita (se publica con `tools/release.py --first app`). El otro botón espera con «Después del reloj» o «Primero, la app».

## Desde el reloj, por WiFi

Para actualizar sin el móvil. Es el único momento en que el reloj usa el WiFi: el resto del tiempo lo tiene apagado.

1. En el reloj: **Ajustes → Sistema → Actualizar por WiFi**, y **Seguir**.
2. El reloj se reinicia en **modo actualización** y se conecta a la red guardada. Si no tiene ninguna, o no la encuentra, enseña las redes de alrededor (con candado las que piden clave y la señal de cada una). Toca la tuya y escribe la clave con el teclado de la pantalla; *Otra red…* sirve para una red oculta. Si la clave está mal, lo dice y te deja corregirla. La red se guarda para la próxima vez.
3. Mira el manifiesto. Si ya tienes la última versión, lo dice y vuelve a la esfera.
4. Si hay versión nueva, dice cuál es y cuánto ocupa, y **pregunta** antes de instalarla. Con menos del 30 % de batería pide enchufarlo primero.
5. Descarga la imagen (máximo 5 minutos), comprueba que es de este proyecto, su tamaño y su **SHA-256**, la instala y vuelve **solo** a la esfera. Tarda de 1 a 3 minutos.

Si no tocas nada en 2 minutos, vuelve a la esfera sin hacer nada.

Un reloj nuevo lo ofrece también en la **introducción**, justo después de elegir el idioma: *Buscar* hace todo esto y, al volver (con versión nueva o sin ella), la introducción sigue en los gestos; *Más tarde* lo deja para luego, desde la app o desde los ajustes. La red también se puede guardar desde la app, en *Ajustes → Red para actualizar*.

Los relojes anteriores a la 3.0.0-beta.6 no saben recibir la versión por Bluetooth: con ellos, la app le pide al reloj que se actualice por su WiFi, con la red que tenga guardada.

Las versiones se publican en GitHub Pages: el manifiesto <https://carlosns.github.io/c6-fx-clock/manifest.json> dice cuál es la última, dónde está y su huella. La app también se actualiza desde ese mismo manifiesto (ver [[App Android]]).

### Resultados

| Mensaje | Qué pasó |
|---|---|
| Actualizado | Todo bien: ya tiene la versión nueva |
| Ya tenía la última versión | No había nada que instalar |
| Se cortó el Bluetooth a mitad | El reloj se alejó o se apagó el Bluetooth del móvil |
| Cancelada | Se cerró la app durante el envío |
| No pudo conectarse a su red WiFi | (por WiFi) Red mal guardada, clave cambiada o fuera de alcance |
| Su red no tenía internet | (por WiFi) Se conectó, pero no llegó a GitHub |
| No pudo leer la información de la versión | Manifiesto inaccesible o roto |
| La descarga no era válida | Tamaño o SHA-256 incorrectos: no se instala nada |
| La descarga tardó demasiado | El móvil dejó de enviar 20 s, o por WiFi pasaron los 5 minutos |
| Se cortó a mitad | Reinicio o corte de corriente durante la actualización |

En todos los casos de error **el reloj sigue con la versión que tenía**.

## Desde el PC, por Bluetooth

`python tools/ble_ota.py` manda `webflasher/marea-ota.bin` (o la que digas con `--image`, por ejemplo una de las releases) desde el PC por Bluetooth, igual que la app. Solo acepta firmware de este proyecto. Ver [[Compilar y contribuir]].

## Por qué es seguro

- La memoria tiene **dos huecos de 3,5 MB** para el programa. La versión nueva se escribe en el que no está en uso, así que un corte a medias no estropea la que funciona.
- **Vuelta atrás automática:** una versión nueva tiene que funcionar 30 segundos para quedar confirmada. Si se cuelga antes, en el siguiente arranque el reloj vuelve solo a la anterior.
- Por Bluetooth solo acepta la imagen el móvil **emparejado** (el enlace va cifrado), y la huella SHA-256 se comprueba dos veces: en el móvil y en el reloj.
- Si el modo actualización por WiFi falla o se reinicia, el reloj ya ha guardado el modo al que debe volver: nunca se queda atrapado en él.

## Cuándo hace falta el USB

- Placa nueva o borrada.
- Si una versión cambia la tabla de particiones (pasó en la 2.0.0). Las notas de la versión lo dirían.
- Si algo saliese tan mal que el reloj no arranca: el instalador web lo recupera siempre.
