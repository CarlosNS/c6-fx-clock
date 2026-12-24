# Cambios

## Sin publicar: Marea (3.0.0)

### Próxima versión

- **Esfera nueva, Gato de tinta (número 34):** un gato negro dibujado a tinta sobre amarillo liso que curiosea y, cada poco, hace una de las suyas: tira el último número de la hora, sigue una mosca, caza un punto rojo, se esconde o saca la lengua. De 21:00 a 07:00 duerme, solo con líneas sobre negro puro. Un toque lo acaricia.
- **Coloso, rehecha:** un hombre de espaldas ante un reloj de arena inmenso, visto desde el suelo, en granos de luz sobre negro y a resolución completa. La arena tarda una hora en caer; cada minuto levanta polvo y a la hora en punto una sombra lo cubre todo y vuelve a empezar. El dedo aparta la arena. El color se elige en la app (`acol`, `ahue`).
- El estado que el reloj manda a la app tiene más sitio: con tantos ajustes estaba cerca del límite.
- **El reloj recuerda su último fallo.** Si se reinicia por un error, guarda qué tarea falló, por qué y dónde (las direcciones del backtrace), y lo conserva hasta que se le corta la corriente: lo dice al arrancar y con la orden de consola `why`. La consola gana también `stacks` (la pila que le sobra a cada tarea) y `crashtest` (un fallo a propósito, para probarlo).
- **Arreglado:** Mis esferas podía reiniciar el reloj si, al entrar por primera vez tras arrancar, faltaba memoria para sus búferes (escribía en un puntero nulo). Ahora lo reintenta y mientras tanto dice «sin memoria». También descarta una animación con la tabla de fotogramas cortada.

### 3.0.0-beta.15 y app 0.9.3 (03/12/2026)

- **App 0.9.3:** el espacio libre de Mis esferas en el reloj (barra, tamaño de cada esfera y aviso si no cabe), la red para actualizar por WiFi en *Ajustes → Móvil y conexión*, las opciones del Caleidoscopio y sin la orden de voz del WiFi.

- **Bloquear con PWR vuelve a la esfera:** al encender la pantalla después, sale tu esfera, aunque estuvieras en una app o un menú (salvo una llamada, una alarma o la introducción).
- **Adiós al WiFi en el día a día; queda para actualizar sin el móvil.** El móvil ya trae la hora, el tiempo y las actualizaciones por Bluetooth, así que el WiFi del reloj solo gastaba batería y memoria (y su página no pedía contraseña: cualquiera en la misma red podía mandarle órdenes).
  - **Actualizar por WiFi**, nuevo en *Ajustes → Sistema*: el reloj se reinicia en modo actualización, se conecta a la red guardada o te deja elegir una de las de alrededor y escribir la clave con un teclado en la pantalla (avisa si la clave está mal), dice si hay versión nueva y **pregunta** antes de instalarla. Con menos del 30 % de batería pide enchufarlo. Si ya tienes la última, lo dice y vuelve a la esfera. Al actualizar pone también la hora por internet.
  - Fuera: la página de control por la IP del reloj, su red propia «Marea», el tiempo traído por el propio reloj, el ajuste y el botón rápido del WiFi, la orden de voz «apaga el WiFi» y la subida de archivos por WiFi. La red se puede guardar desde la app, en *Ajustes → Móvil y conexión → Red para actualizar*.
  - **La esfera WiFi (número 9) se retira** para siempre: dibujaba las redes de alrededor y necesitaba el WiFi encendido. Su número no se vuelve a usar.
  - **HUD** enseña la batería donde antes iba la señal WiFi, y sus barras marcan el nivel (en naranja cuando queda poco).
  - **Introducción:** un reloj nuevo ofrece, justo después de elegir el idioma, buscar una versión nueva por WiFi o dejarlo *Más tarde* (la app también lo actualiza). Si buscas, el reloj se reinicia, se actualiza si hay versión nueva y la introducción sigue en los gestos, sin repetir el idioma. Con poca batería pide enchufarlo. *Ver la introducción* desde los ajustes no lo incluye. Los botones del idioma llevan ahora su bandera (España y Reino Unido) junto al nombre.
  - **Ajustes rápidos:** el botón del WiFi pasa a ser el del **modo noche**, y *Silencio* estrena icono de campana.
  - **Más memoria:** sin el WiFi arrancado, la RAM interna libre al arrancar pasa de unos 13 KB a unos 87 KB, lo que da margen a la microSD, a las esferas y al Bluetooth.
  - Desarrollo: la consola serie gana `tap x y` (un toque en la pantalla, también en modo actualización), `alarms` (las alarmas en JSON) y `update here [manifiesto]` (la actualización interactiva, contra el servidor de pruebas si se le da otro manifiesto). `tools/web_previews.py` saca ahora las capturas por la consola serie (`sershot`), sin WiFi.

- **La batería dura más con la pantalla apagada.** Medido con el reloj en reposo y sin WiFi, el procesador estaba despierto un 17 % del tiempo; ahora, un 11 %:
  - **Bluetooth:** con la pantalla apagada, el reloj puede saltarse dos de cada tres citas con el móvil cuando no tiene nada que decir; lo que manda el móvil puede tardar hasta un segundo y medio más.
  - **Táctil:** hiberna con la pantalla apagada si *Tocar para encender* está en *No*.
  - Durante el sueño, el amplificador del altavoz y los reinicios de la pantalla y el táctil se quedan fijos en vez de flotar.
  - El registro de batería (`batlog`) guarda cada 5 minutos el porcentaje de tiempo despierto, para ver con datos qué gasta.
  - **microSD:** el reloj ya no la lee por su cuenta al arrancar ni al encender la pantalla, solo cuando se usa (Archivos, Mis esferas, el modo USB, las transferencias, el registro del podómetro). Una tarjeta leída sigue gastando hasta que pierde la corriente: medido con la pantalla apagada, el reloj pasa de unos 10 mA a unos 3,5 mA con una tarjeta que nadie ha tocado. El icono de la tarjeta sale cuando se ha usado, y el escaparate y el cambio de esfera deslizando usan una copia de la lista de Mis esferas guardada en el reloj.
- **Mis esferas se guardan en la memoria del reloj, no en la microSD.** La tarjeta, una vez leída, gasta unos 6 mA hasta que pierde la corriente, y la app la leía cada vez que abría *Esferas*; con la pantalla apagada eso era casi la mitad del consumo (una noche: unos 16 mA de media, unas 12 horas de batería). Ahora van en los ~18 MB libres de la flash (LittleFS), así que no hace falta microSD para tenerlas y la tarjeta solo se usa con Archivos y el modo USB. La primera vez que arranca con esta versión, el reloj copia una vez las que había en la tarjeta (y la deja como estaba); para que deje de gastar, apágalo con PWR después.
  - **Espacio:** la app enseña arriba, debajo de «Mis esferas», una barra con el espacio libre en el reloj (en coral y con aviso cuando queda poco), y cada esfera dice cuánto ocupa, en la lista y al editarla. Antes de mandar una esfera comprueba que cabe; si no, lo dice (la esfera se queda guardada en el móvil) y pide borrar alguna. El reloj también rechaza un archivo que no cabe, con un aviso claro.
  - Los archivos se escriben en la memoria según llegan por Bluetooth (antes se juntaban enteros en la PSRAM) y solo sustituyen al anterior cuando han llegado bien.
  - El registro de batería (`batlog`) cuenta además los mensajes Bluetooth con el móvil cada 5 minutos (`ble_rx`, `ble_tx`), para ver si el móvil despierta al reloj de más.
  - `battest sd` mide el efecto de fijar las patas de la microSD (orden y datos arriba, reloj abajo) con el chip dormido.
- **Carga más suave:** el reloj carga la batería a 200 mA en vez de los 400 mA con que viene la placa. La batería es de unos 200 mAh (medidos contando una carga completa), así que eran unos 2C, lo que la calienta y la desgasta antes. La carga completa pasa de unos 55 a unos 75 minutos.
- **Arreglado:** la orden de consola `battest` podía dejar el cargador de la batería apagado (el reloj enchufado no cargaba): si se cortaba a medias, el AXP2101 conservaba el cargador apagado tras el reinicio, y la siguiente medida lo «restauraba» así. Ahora `battest` lo deja siempre encendido al acabar y el reloj lo enciende al arrancar si lo encuentra apagado.
- **Arreglado:** la orden de consola `sdinfo` dejaba el botón BOOT leyéndose como pulsado (la pantalla no se apagaba y empezaba la grabación de voz): liberaba el bus de la microSD con `sdmmc_host_deinit()`, que también «restaura» las patas de la ranura 0, sin usar y guardadas a cero, y así la GPIO0 perdía la entrada.

- **Esfera nueva, Caleidoscopio (número 33):** piezas de cristal dentro de un tubo, multiplicadas por espejos sobre negro puro: tres espejos cubren la pantalla de triángulos y dos forman un mandala de 3 a 12 sectores. Las piezas caen hacia donde inclinas la muñeca y cada minuto forma su propio mandala, con media vuelta del tubo al cambiar. La hora, en cifras finas (fuente Outfit, OFL) sobre una lente negra. Arrastrar en círculo gira el tubo y un toque lo agita. En la app se eligen el acabado (oro, cristal, nácar, tinta o joyas), los espejos, el visor, las piezas, el giro y la hora.

- **El escultor, rehecha entera** al estilo de la cerámica griega de figuras rojas y a resolución completa: un templo enmarcado por una greca, un escultor que talla con mazo y cincel desde un andamio, y la estatua de un atleta vencedor (sacada de fotos de museo de dominio público) que sale de la piedra cada 10 % del objetivo. Al 100 %, la estatua con corona de oro sobre un pedestal, un resplandor rojo y hojas de laurel cayendo, y el escultor agotado contra una columna. Sin textos: el porcentaje, la hora y los pasos.

### 3.0.0-beta.14 y app 0.9.2 (21/11/2026)

- **App 0.9.2:** las opciones de las esferas nuevas (Dunas, Mariposa, Corriente y Globos) en *Esferas → Opciones*, y el cambio automático con más de 31 esferas.

- **Esfera nueva, Dunas (número 29):** un desierto de puntos de luz sobre el negro de la AMOLED, visto en perspectiva, con dunas que avanzan despacio hacia ti. El relieve sale del ruido Perlin; los puntos cercanos son grandes, los lejanos se apagan con la distancia y las crestas tapan lo que hay detrás. La hora flota en el cielo hecha de puntos, que se recolocan uno a uno al cambiar el minuto. Pasar el dedo ilumina la arena y un toque lanza una onda. En la app se eligen el color (Hielo, Abismo, Aurora, Lavanda, Ámbar o Plata), la forma de las dunas (crestas, suaves o curvas de nivel), la hora (grande, pequeña o solo al tocar), el tamaño de los puntos y el brillo; la velocidad es la de cualquier esfera.
- **Esfera nueva, Mariposa (número 30):** una partícula de luz sigue las ecuaciones del caos de Lorenz y dibuja en 3D sus dos alas, con una estela que se apaga con el tiempo, girando sola despacio sobre negro. Cada hora vuelve a empezar desde otro punto. Arrastrar gira la figura; un toque lanza otra partícula a una millonésima de la primera, que acaba separándose (el efecto mariposa). En la app se eligen el atractor (Lorenz, Aizawa, Thomas o Halvorsen), el color (Hielo, Aurora, Fuego, Lavanda o Plata), dónde va la hora (arriba, abajo o solo al tocar), el largo de la estela y el brillo.
- **Esfera nueva, Corriente (número 31):** miles de partículas siguen las corrientes de un campo de ruido Perlin y dejan trazos finos de luz sobre negro, como seda o humo; la hora aparece tejida en el propio flujo. Arrastrar crea un remolino y un toque suelta un puñado de partículas. En la app se eligen el estilo (seda, humo o río), el color, la hora (tejida, encima o solo al tocar), las partículas, la turbulencia y el brillo.
- **Esfera nueva, Globos (número 32):** un cielo fotográfico (Poly Haven, dominio público) que se mueve despacio y cambia con la hora del día, con amanecer, día, atardecer y noche fundiéndose en media hora; la hora grande en blanco y globos de colores que suben por delante y por detrás, a veces uno muy cerca. Tocar un globo lo explota con un «pop» por el altavoz; arrastrar sopla viento; a la hora en punto, una suelta de globos. En la app se eligen los colores, el cielo, la cantidad y el sonido.
- El cambio automático admite ya hasta 62 esferas (antes, 31): las esferas 31 en adelante se guardan en un ajuste nuevo, `fxoff2`. Lo que tuvieras elegido se conserva.
- Arreglado: la microSD podía dejar de leer con «not enough mem»: la esfera Globos dejaba 6 KB de datos en la RAM interna que necesita el controlador de la tarjeta. Ahora van en la PSRAM.
- Arreglado: con el reloj en inglés, la fecha de las esferas seguía en español («LUN 16 NOV»); ahora sale en el idioma del reloj («MON 16 NOV»), y también «NO TIME» cuando aún no tiene hora.

### 3.0.0-beta.13 y app 0.9.1 (16/11/2026)

- **Arreglado: la actualización desde el móvil fallaba con «sin memoria»** en la beta.12. El reloj creaba una tarea nueva con 8 KB de pila en la RAM interna, y al arrancar el trozo libre más grande es de unos 7,5 KB. Ahora la recepción la hace la tarea de Bluetooth que ya existe; lo mismo para las esferas propias que manda la app. Quien tenga la beta.12 debe instalar la beta.13 por USB con el [instalador web](https://carlosns.github.io/c6-fx-clock/flasher/) (o por WiFi desde la página del reloj): la beta.12 no puede recibir ninguna actualización por Bluetooth.
- **Arreglado: después de actualizar, el móvil tardaba un minuto o más en volver a conectar.** El reloj avisaba al móvil de que sus servicios Bluetooth habían cambiado («Service Changed»), y ese aviso, al llegar mientras Android negociaba la conexión, desordenaba su pila Bluetooth. El reloj ya no lo manda nunca; la app comprueba en cada conexión que estén todos los servicios que usa y, si falta alguno, vuelve a leerlos.
- **App 0.9.1:** al terminar una actualización, la página dice «El reloj se reinicia con la X» y que no hace falta hacer nada; al volver comprueba la versión y pone «Actualizado a la X» (o avisa si arrancó con otra). Si a los 90 s no ha vuelto, explica qué hacer. Preparar la conexión tiene un límite de 20 s (antes podía quedarse atascada y «Reconectar» no hacía nada), el botón responde al momento, y abrir la app ya no corta una conexión que se está preparando.

### 3.0.0-beta.12 (16/11/2026)

- **Apagado con animación, sin textos** («Bajamar»): al mantener PWR sale una noche junto al mar con el símbolo de apagado, cuyo anillo dorado se llena mientras la luna se pone y el borde junto al botón brilla; si lo sueltas antes, la luna vuelve a subir. A los 3 s la luna se hunde, las estrellas se apagan de fuera hacia dentro y el horizonte se cierra en un punto de luz antes de apagarse. Los ajustes se guardan antes de la animación.
- **Cambiar entre tus esferas es instantáneo:** el reloj carga en segundo plano las esferas de *Mis esferas* vecinas en el orden de deslizar y guarda en memoria las últimas, así que deslizar entre ellas ya no espera a la microSD (antes, casi un segundo con la pantalla quieta). Al acercarte a la sección de tus esferas se precargan todas, de la más cercana a la más lejana; si una aún no está lista sale su nombre con la hora (antes se quedaba la anterior y parecía que el gesto no había funcionado). Al alejarte se libera la memoria.
- **Selector de esferas nuevo, «el escaparate»:** en vez de una rueda de nombres, cada esfera sale en miniatura con la forma de la pantalla. Al mantener el dedo en la esfera, esta se encoge hasta quedar en el centro, con las vecinas asomando a los lados. Se desliza a los lados para pasar de esfera (como en la esfera) y arriba o abajo para saltar de grupo; tocar la del centro la hace crecer hasta llenar la pantalla y la deja puesta. Arriba, el grupo; abajo, el nombre, un ✓ si es la puesta, un dedo verde si responde al dedo y su lugar en el grupo. Tus esferas salen con la miniatura de su imagen y borde lila. Abrirlo ya no lee la microSD (antes tardaba casi medio segundo).
- **Mantener el dedo abre el selector también en las esferas interactivas** (Plasma, Cubo 3D, Túnel, Lava y Vida): la esfera solo recibe el dedo cuando se mueve (o con un toque); si se queda quieto, se abre el escaparate. Antes, en esas esferas no había forma de abrirlo manteniendo el dedo. La introducción del reloj lo enseña con un gesto nuevo para practicar, «Mantén el dedo quieto».
- **Instalador web nuevo**, con el estilo Marea Solsticial: una noche junto al mar en pixel art animado (luna con su estela, faro, olas), el reloj pasando sus esferas, el botón de instalar con los pasos, qué hace el reloj, la galería de esferas, capturas del creador de esferas de la app, las últimas novedades, la descarga de la app y ayuda si algo falla. En inglés y español (inglés al entrar; el botón cambia y se recuerda).
- Las transiciones entre pantallas empiezan a contar desde su primer fotograma: una pantalla que tarda en abrirse ya no se salta la mitad de la animación.
- El reloj deja más RAM interna libre (unos 3 KB más): el decodificador de imágenes de *Mis esferas* trabaja en la PSRAM. La microSD, que necesita de esa RAM, falla menos al leer.
- **Enchufar el reloj apagado ya no lo enciende:** enseña la escena de carga unos segundos y se vuelve a apagar. Se enciende con PWR, también durante la escena.

### 3.0.0-beta.11 y app 0.9.0 (15/11/2026)

- **Al enchufar el USB, una escena animada sin textos** (solo la cifra de la batería): la clavija entra por el borde derecho, a la altura del conector real, y encaja en una batería tumbada que se llena como el mar. Sale al momento también con la pantalla apagada (antes el reloj podía tardar hasta 15 s en notar el cable). Con cargador, rayos dorados recorren el cable; con un ordenador baja además un monitor y corren datos en los dos sentidos; con la batería llena, mar en calma y estrellas.
- **El tiempo sigue al móvil** (opcional): en la app, *Esferas → Tiempo → Opciones → Seguir al móvil*. Con la ubicación aproximada del móvil (WiFi y antenas, sin GPS), al conectar y cada media hora, la ciudad del reloj pasa a ser la de donde esté el móvil si se ha movido más de 5 km. Pide el permiso de ubicación aproximada solo al activarlo y funciona con la app cerrada.
- **Icono nuevo de la app**, en pixel art: el reloj Marea de frente, con su correa metálica y los dos botones del lado derecho, enseñando una noche junto al mar (la luna en el horizonte, su estela dorada y dos olas). Se adapta a la forma de cada lanzador y tiene versión de un color para los iconos temáticos de Android 13. Las notificaciones de la app llevan su silueta (antes salía un cuadrado blanco). La página de control y el instalador web estrenan el mismo icono en la pestaña del navegador.
- Arreglado: deslizar en la esfera y BOOT seguían otro orden que la rueda del selector y solo pasaban por una de *Mis esferas*; ahora los tres usan el mismo orden (por grupos y al final todas las tuyas).

### 3.0.0-beta.10 y app 0.8.1 (15/11/2026)

- **Batería:** con la pantalla apagada el reloj duerme más del 80 % del tiempo (antes, un 60 %). Solo despierta para lo activado: el acelerómetro solo con pasos o *Levantar la muñeca*, el táctil y BOOT por interrupción, el botón PWR dos veces por segundo, la tarea del Bluetooth una vez por segundo y el estado al móvil cada 5 minutos (los cambios, al momento). Si el móvil acelera la conexión con la pantalla apagada, el reloj vuelve a pedir el ritmo lento.
- Arreglado: mantener BOOT para hablar reiniciaba el reloj con la pantalla apagada (la interrupción del botón saltaba sin parar mientras seguía pulsado).
- **Contar pasos** se puede apagar (Ajustes → General en el reloj, Ajustes en la app).
- **Registro de batería en la flash**, cada 15 minutos con la hora (32 horas): sobrevive a quedarse sin batería. Órdenes de diagnóstico `blediag` y `pmudiag` en la consola.
- Arreglado: en Xiaomi, música y llamadas dejaban de llegar al reloj si el sistema no dejaba arrancar el servicio (falta el *Inicio automático*); la app ahora lo vuelve a pedir y, si sigue bloqueado, lo avisa.
- **Introducción la primera vez**, en el reloj y en la app. El reloj: idioma, los gestos practicados, el QR de la app esperando a que el móvil se conecte (y entonces sigue solo) y «¡Listo!»; los relojes ya en uso no la ven. La app: idioma, emparejar con ayuda si falla, el segundo plano (con los pasos de Xiaomi) y las notificaciones, extras opcionales y unas preferencias del reloj. Los permisos se piden en su paso y no todos al abrir. Las dos se saltan y se repiten desde los ajustes.
- **Ajustes del reloj por secciones:** un menú (Pantalla, Sonido, Hora y esferas, General, Conexiones, Sistema y App del móvil) con lo que guarda cada una; BOOT vuelve al menú. Ahora también están en el reloj el formato de 24 h y la voz.
- **La app, desde el reloj:** *Ajustes → App del móvil* enseña un QR con el enlace a la última versión de la app para Android, por si se borra (no está en la Play Store).
- **Esferas nuevas:** *Disfruta* (un prado mecido por el viento que sigue la hora del día, con luciérnagas y fuegos artificiales de noche; sin hora, solo «Disfruta» o «Relax») y *El escultor* (la estatua de un corredor que se talla según los pasos de hoy, en once escenas hasta cumplir el objetivo).
- **Mis esferas:** en la app (*Esferas → Mis esferas*) se crean, cambian y borran esferas propias: un nombre, una foto o un GIF de la galería encuadrado a la pantalla, y la hora digital con fuente, tamaño, sitio, color, contorno o sombra, segundos y fecha, con vista previa exacta y *Probar en el reloj*. Se guardan en la microSD del reloj (hace falta una; la app avisa si no la hay) y el móvil guarda una copia para restaurarlas. Los GIF se repiten mientras la pantalla está encendida (hasta 40 fotogramas, 274×336). El reloj recibe archivos por Bluetooth a su tarjeta.
- **Editor de alarmas más seguro:** *Cancelar* y *Guardar*; *Borrar alarma* va aparte y pregunta antes. En Archivos, *Formatear* pasa a *Más…*.
- Arreglado: textos que se pisaban en Alarmas, Pasos, Cronómetro, Archivos y el lanzador.
- **La app sin el reloj:** una barra avisa en todas las secciones; lo que necesita el reloj se ve atenuado y, al tocarlo, explica que no está conectado (antes parecía cambiarse y se perdía); Inicio enseña lo último que se supo, y al reconectar se vuelve a leer todo. Sin reloj emparejado, Inicio es la bienvenida con los pasos.
- **Mis esferas:** los tramos del día van tras un interruptor; la fecha también se puede mover; **Probar en el reloj** funciona sin guardar (manda lo que ves a una esfera temporal y no toca la guardada), y guardar encima de una que ya estaba pide confirmación.
- **El reloj ya no se enciende al abrir la app:** las consultas que la app hace sola (estado, alarmas, lista de esferas, sincronización, archivos) no despiertan la pantalla; cambiar algo desde la app, sí.
- **Mis esferas, más completas:** tramos del día (cada uno con su imagen o GIF; cubren todo el día), reloj analógico clásico o con agujas que salen del borde además del digital, y nombre obligatorio que no puede repetir el de otra esfera.
- **Mis esferas:** el envío al reloj se ve en una ventana que bloquea la app hasta terminar; al reconectar, las que estaban solo en el móvil se mandan solas.
- Arreglado: al conectar, el reloj podía rechazar una orden por falta de búferes (mientras mandaba su estado); ahora deja búferes libres para las órdenes y la app reintenta.
- Arreglado: tras reiniciarse el reloj, la app podía no volver a conectar nunca (esperaba una respuesta del Bluetooth que Android no siempre da).
- Arreglado: en la app, el campo de la hora de las alarmas se salía de la tarjeta.
- **Alarmas de una vez, a la vista:** en la app, *Repetir* con *Una vez*, *Todos los días*, *Laborables* y *Fin de semana* además de los días sueltos; en el reloj, el editor dice en qué quedan los días (*una vez: se borra al pararla*, *laborables*…). Una alarma nueva es de una vez, en el reloj y en la app.
- **Tu esfera en la app:** con una de Mis esferas puesta, Inicio y Esferas enseñan su nombre y su miniatura. Mis esferas ya no entra en el cambio automático.
- Arreglado: en la app, los nombres largos de las esferas se cortaban; en el editor de alarmas del reloj, el título pisaba las flechas.
- **Lanzador en tres columnas:** todas las apps caben sin desplazar.
- **Cambiar de esfera con intención:** deslizar a los lados pide un gesto decidido y la esfera nueva enseña su nombre un momento; las primeras veces, unas asas recuerdan que se puede deslizar desde arriba y desde abajo.
- En la lista de alarmas, los días y «sin repetir» se leen más grandes.
- **Transiciones:** las pantallas del reloj se deslizan en la dirección del gesto (ajustes rápidos desde arriba, lanzador desde abajo, apps desde la derecha).
- **Ajustes rápidos rediseñados:** cada casilla con icono, nombre y estado; las activas, rellenas de dorado; tirador en la barra de brillo. *Siempre* pasa a *Pantalla*, *Buscar móvil* a *Buscar* y *Reconectar* a *Conectar*, todas a un mismo tamaño.
- **Volver paso a paso:** BOOT y el gesto desde el borde izquierdo cierran primero el diálogo o la pantalla interna (editor, carpeta, mes de Pasos) y luego salen a donde se abrió la app: el lanzador, los ajustes rápidos o la esfera. Los paneles se cierran con el gesto contrario al que los abrió.
- **App Esferas del reloj, en rueda:** una lista circular que da la vuelta, sigue con el impulso del dedo y se para en una esfera; la del centro sale grande con su grupo. Incluye al final las esferas propias de la microSD (Mis esferas).
- **Trueno y peluches**, esfera nueva: un día de un guitarrista de thrash metal en pixel art de 16 bits, con siete escenas animadas según la hora (dormido con su peluche rosa, el café al amanecer, la afinación, el garaje del ensayo, la furgoneta de gira, el concierto con la hora grande y la pizza en el sofá).
- **Coloso** sustituye a *Arena*: un reloj de arena del tamaño de una torre visto desde abajo; la arena tarda una hora en caer.
- **Engranajes**, rehecha: el interior de una torre del reloj gótica, con engranajes enormes, péndulo, cadenas y luz de luna.
- **Lluvia** responde al acelerómetro: las gotas resbalan hacia donde inclinas el reloj, y las que se van dejan sitio a gotas nuevas. (Se corrigió de paso la orientación de los ejes del acelerómetro.)
- Arreglado: con una captura de pantalla por WiFi lenta, el reloj podía reiniciarse.
- **Reconexión:** tras un corte la app hace un intento directo y luego deja a Android esperando al reloj, que conecta en cuanto vuelve a anunciarse (más rápido y con menos gasto que reintentar cada minuto); al abrir la app lo intenta en el acto. Inicio enseña qué está haciendo, con un botón **Reconectar**, y el reloj tiene la casilla **Reconectar** en los ajustes rápidos (se anuncia rápido 30 s).
- **Alarmas sin repetición:** una alarma sin días suena una vez y se borra al pararla (antes solo se apagaba).
- **Sin conexión, la app avisa:** un aviso en Inicio explica qué pasa; si el Bluetooth del móvil está apagado, pide activarlo con el diálogo de Android y reconecta en cuanto se enciende.
- **Restablecer ajustes** en el reloj y en la app, con confirmación; los valores de fábrica están en el manual.
- **Objetivo de pasos** editable en la app, y **calibración del podómetro** (graba el acelerómetro en la microSD; el archivo se guarda cada 15 s).
- **Podómetro más preciso:** contaba de más, sobre todo andando despacio (cada paso daba dos picos) y con la pantalla apagada, cuando leía solo la mitad de las muestras. Ahora el acelerómetro da 11 muestras por segundo, encienda o no la pantalla, el umbral es más alto, la media de fondo va por tiempo y cuenta tras 8 pasos seguidos. Con grabaciones reales: de 239 a unos 195 en 200 pasos contados, y 0 en 5 minutos sentado.
- Arreglado: en *Aventura* la fecha y el segundero pisaban la hora; en *Gol* el segundero también, y ya no sale el nombre de un jugador real; en *Pasos* el círculo pisaba el título; en el editor de alarmas las letras de los días se salían de sus casillas; la batería salía dos veces en los ajustes rápidos.


> **Marea: el reloj pasa a la Waveshare ESP32-S3-Touch-AMOLED-2.06.** Pantalla AMOLED táctil de 410×502, batería, reloj de hardware, acelerómetro, altavoz y microSD. El ESP32-C6 deja de mantenerse (su última versión es la 2.1.0).

- **Sistema nuevo** con el estilo *Marea Solsticial*: lanzador de apps (deslizar desde abajo), ajustes rápidos (desde arriba), selector de esferas (mantener el dedo) y volver deslizando desde la izquierda o con BOOT. Textos en español o inglés.
- **Apps:** Esferas, Alarmas (por el altavoz; se posponen al agitar la muñeca), Pasos (podómetro con objetivo diario), Cronómetro, Música, Linterna, Archivos y Ajustes. Llamadas entrantes en la muñeca: quién llama, rechazar o silenciar.
- **Todas las esferas a pantalla completa**, siguiendo las esquinas redondeadas y a 30 fps. Las que eran horizontales (Vida, HUD, Aventura, Estrellada, WiFi, Earthrise, Sakura, Synthwave, Agujero negro y Gol) pasan a verticales. Clásico usa la pantalla como caja; Feria, RPG, Túnel y Agujero negro cambian su composición.
- **App 0.4.0: conexión permanente.** Mientras el reloj está cerca, la app se queda conectada y vuelve a conectar sola; sincroniza la hora y el tiempo al conectar y cada 30 minutos. Con permiso para leer notificaciones, el reloj muestra y controla la música del móvil y avisa de las llamadas.
- **Modo USB:** el botón USB de Archivos reinicia el reloj como disco USB con la microSD; se vuelve con BOOT, expulsando el disco o desconectando el cable.
- **Alarma con amanecer:** mientras suena, el sol sale del mar en pixel art y el cielo pasa de la noche al oro; al posponer se hunde y al parar termina de salir.
- Arreglado: la pantalla no se encendía tras el primer apagado (3.0.0-beta.3).
- **Batería (3.0.0-beta.6):** el reloj gastaba alrededor de un 1 % por minuto incluso sin usarlo. Ahora:
  - El **WiFi viene apagado** (casilla *WiFi* en los ajustes rápidos y en la app). Antes, fuera de casa, buscaba la red sin parar.
  - Con la pantalla apagada y sin cable, el procesador **duerme**, con el Bluetooth en bajo consumo.
  - La pantalla ya no se enciende cada vez que el móvil se conecta o cambia la canción.
  - **Apagado seguro:** aviso al 10 %; por debajo de 3,30 V guarda los ajustes y se apaga. Se enciende con PWR.
  - Al enchufarlo, el ordenador vuelve a reconocer su USB aunque estuviera dormido.
- **Alarmas con etiqueta y animación:** desde la app (tarjeta Alarmas) se pone a cada alarma una etiqueta, que se ve en el reloj, y la animación con la que suena. Nueva animación **Bomba**: cuenta atrás con cables y unos alicates que no se atreven a cortar; +5 min reinicia la cuenta y Parar la desactiva en verde. El botón de posponer dice «+5 min».
- **Velocidad por esfera:** cada esfera guarda su propia velocidad de animación (75 % por defecto); el control de la app ajusta la esfera que se ve.
- **Iconos nuevos en la barra de estado:** la microSD (coral con «!» si no se puede leer) y el USB cuando el cable va a un ordenador.
- **microSD en exFAT:** el reloj lee tarjetas FAT32 y exFAT y formatea en exFAT. Una tarjeta ilegible se puede formatear desde Archivos.
- Arreglado: tras usar el modo USB, el reloj podía quedarse con el USB a medias. Su registro se quedaba esperando a un puerto que nadie leía, el Bluetooth dejaba de responder y la batería se vaciaba en una noche. Ahora devuelve el USB a la consola al arrancar y, sin ordenador o mientras duerme, no escribe el registro.
- Batería en reposo: con la pantalla apagada, el reloj comprueba sensores 10 veces por segundo (antes 20) y un toque lo despierta al instante. Pide al móvil un intervalo de conexión lento y apaga el códec de audio cuando no suena nada.
- Arreglado: al expulsar el disco en el ordenador, el modo USB no volvía solo al reloj.
- Arreglado: con una app abierta, la esfera se reiniciaba 30 veces por segundo por detrás (gasto de batería inútil).
- Arreglado: la página ofrecía versiones más viejas que la instalada; la app comparaba mal las betas.
- **Actualizaciones sin WiFi en el reloj (3.0.0-beta.6, app 0.5.0):** el móvil descarga la versión nueva y se la pasa al reloj por Bluetooth, que la instala mientras sigue funcionando, con una pantalla de progreso. Funciona en cualquier sitio con los datos del móvil. Los relojes anteriores siguen actualizándose por su WiFi. Desde el PC: `tools/ble_ota.py`.
- **App y página nuevas, con el estilo del reloj (3.0.0-beta.7, app 0.6.0)** (*Marea Solsticial*: pixel art nocturno, fuentes Jersey 10 y VT323). En vez de una lista larguísima, **Inicio** con los avisos que piden algo (versión nueva del reloj o de la app, permiso que falta), la esfera que se ve y cuatro secciones:
  - **Esferas:** vista previa de cada una; el **ojo** la incluye o la saca del cambio automático. La esfera actual reúne su velocidad, su panel táctil y sus opciones.
  - **Alarmas:** la etiqueta se ve sin abrirlas, cada una tiene interruptor, y **Animación de alarma** abre una ventana con la vista previa de cada animación.
  - **Archivos:** para mirar la microSD desde el móvil: carpetas, tamaños y fechas (no abre ni borra).
  - **Ajustes:** Idioma (español o inglés, en el reloj y en la app a la vez), Pantalla, Hora, Móvil y conexión, Actualizaciones y Avanzado (donde pasa *Sincronizar hora*, que ya se hace sola).
  - El botón atrás del móvil recorre las secciones antes de salir.
- **Animación de encendido:** al encender el reloj desde apagado, el mar de noche se ilumina a saltos, la luna sale por detrás de la isla del faro con su reflejo y caen las letras de «Marea», hasta la pantalla de bienvenida. En los reinicios no sale.
- **Botón PWR:** una pulsación corta apaga o enciende la pantalla (y para una alarma); mantenerlo enseña «¿Apagar?» con una barra y a los 3 s el reloj guarda todo y se apaga. El corte forzado del chip de alimentación pasa de 6 a 10 s.
- **Orden de las actualizaciones:** si hay versión nueva del reloj y de la app a la vez, la app solo deja pulsar la que va primero (el reloj, salvo que la versión se publique con `--first app`).
- **Órdenes de voz (3.0.0-beta.8, app 0.7.0):** con la opción activa, mantener BOOT graba con los micrófonos del reloj y el móvil lo entiende en el idioma del reloj (español o inglés, sin internet si el idioma está descargado). El reloj enseña lo que ha entendido y pregunta antes de hacerlo. Sabe crear alarmas, cambiar de esfera, activar o desactivar no molestar, WiFi, modo noche, pantalla siempre encendida y cambio automático, poner brillo y volumen y abrir apps. Necesita Android 13 y el permiso de micrófono (la app no graba con el del móvil).
- **Buscar el reloj y el móvil:** desde la app, el reloj suena al máximo (aunque esté en *No molestar*) y su pantalla parpadea hasta que se para en el reloj, en la app o a los 5 minutos; la app dice lo cerca que está por la señal Bluetooth y cuándo lo vio por última vez. Desde los ajustes rápidos del reloj, *Buscar móvil* hace sonar el móvil aunque esté en silencio.
- **Al enchufar el USB**, la pantalla se enciende y dice si está cargando, cargando y con el ordenador, o solo con el ordenador.
- **Novedades en Inicio:** un tablón con lo que trae cada versión del reloj y de la app, de la más reciente a la más antigua.
- **Alarmas desde la app (3.0.0-beta.8, app 0.7.0):** además de la etiqueta y la animación, se crean, se cambian de hora y de días y se borran desde la app o la página.
- **Tocar para encender:** ajuste nuevo en el reloj y en la app (Pantalla). Con la pantalla apagada, *un toque* la enciende (como hasta ahora), *doble toque* pide dos seguidos para evitar encendidos sin querer, y *no* deja solo los botones y la muñeca.
- **Barra de estado:** el Bluetooth parpadea mientras el reloj busca la app, y un icono de **WiFi** sale cuando está conectado a tu red.
- Al elegir una esfera en la app, el reloj vuelve a la esfera aunque estuviera en un menú.
- Arreglado (app 0.7.0): la app podía decir «conectado» sin estarlo. Android cerraba la conexión por dentro sin avisar y nada llegaba al reloj (ni el cambio de esfera); ahora la app lo detecta en unos segundos y vuelve a conectar.
- Arreglado: el aviso de apagado con PWR se salía de su caja; la pantalla de arranque decía «conectando a …» con el WiFi apagado (no se conectaba, solo lo decía).
- Arreglado (3.0.0-beta.7): abrir Archivos en la app podía reiniciar el reloj. La tarea de Bluetooth que lee la microSD se quedaba sin pila; ahora tiene el doble.
- Arreglado (app 0.4.1): la llamada entrante desaparecía del reloj al segundo en móviles como los Xiaomi, que cambian la notificación mientras suena. Ahora se queda hasta que se contesta, cuelga quien llama, se rechaza o silencia, o se corta el Bluetooth.
- **Esfera nueva: Ónix** (número 24). Analógica minimalista para AMOLED: negro puro, índices finos, agujas cálidas y una estela de luz como segundero. El color del acento se elige en la app (ajuste `ohue`) y el dibujo se desplaza un poco cada minuto para cuidar la pantalla.
- La barra de estado muestra el porcentaje de batería, y un rayo sobre el icono mientras está enchufado; los ajustes rápidos dicen «cargando» o «cargada».
- El tiempo que manda el móvil siempre gana sobre la descarga propia del reloj (es el más reciente).
- La hora se guarda en el reloj de hardware (PCF85063) y se conserva con el reloj apagado. WiFi y Bluetooth funcionan a la vez, sin modos que cambiar. La pantalla se enciende al levantar la muñeca.
- Red del punto de acceso: **Marea** (clave `mareamarea`); Bluetooth: **Marea XXXX**.
- Para crear esferas: `tools/new_face.py` hace esferas a pantalla completa (lienzo ancho o `--native`).

### Detalles de la etapa de paso a la S3

> **Esferas retiradas: El grito, Acuario y Cuento.** Quedan 21 esferas. Sus números (10, 16 y 20) no se reutilizan; si un reloj tenía elegida una de ellas, pasa a la siguiente.

- Placa ESP32-S3-Touch-AMOLED-2.06 (en desarrollo, ver `docs/PLAN-s3.md`): el firmware completo funciona en modo compatibilidad, y la hora se guarda en su reloj de hardware (PCF85063), que la conserva con el reloj apagado. En esta placa desaparece la espera de 60 s del Bluetooth al arrancar. Su pantalla táctil enciende la pantalla, cambia de esfera al deslizar el dedo y mueve las esferas interactivas. Usa el WiFi y el Bluetooth a la vez, sin modos que cambiar. La página de control muestra su batería; la pantalla se enciende al levantar la muñeca (se puede desactivar) y el panel se pone en reposo cuando está apagada.
- Actualizaciones por placa: el manifiesto conserva las claves del C6 y añade `boards.s3amoled`; el instalador web elige la imagen según el chip; la página y la app ofrecen la versión de la placa del reloj. El estado y el mensaje `info` dicen la placa (`board`).
- El catálogo de esferas (`/faces`, `get faces`) sigue teniendo una entrada por número; las retiradas llevan `"x":1` y grupo `-1`, y ninguna versión de la app ni de la página las muestra.

## 3.0.0 — preparada, sin publicar

Se publicará con `tools/release.py` cuando la app esté probada en un móvil real (`tests/MANUAL.md`). Antes de publicarla:

- `PROJECT_VER` a 3.0.0 en `CMakeLists.txt` y `versionName` a 1.0.0 en `android/app/build.gradle.kts`.
- `versionCode` de la app mayor que el publicado (la app solo se actualiza a un `versionCode` superior; `release.py` lo escribe en el bloque `app` del manifiesto).
- `BOOT_DEFAULT` a `BOOT_BLE` en `src/bootmode.h`. Solo afecta a las instalaciones nuevas, porque los relojes ya instalados conservan su modo.

Notas para la release:

> **Esferas que no salen solas.** En la app, *Esferas del cambio automático → Elegir* permite quitar esferas del cambio automático; siguen disponibles a mano. Ajuste `fxoff`.
>
> **Esfera nueva: Feria de Sevilla.** Cuenta atrás hasta el alumbrado de la Feria de Abril, con fuegos artificiales durante la Feria. La fecha se calcula sola cada año.

> **El reloj se controla desde el móvil.** Nueva app Android (*C6 Clock*): cambia de esfera y ajustes por Bluetooth, sin WiFi, y cada 30 minutos le pone la hora y el tiempo aunque la app esté cerrada. Se empareja una vez con la clave que aparece en la pantalla del reloj.
>
> - Al encender el reloj o al volver a estar cerca, el móvil le pone la hora en menos de un minuto, sin esperar a la siguiente sincronización (Android 12 o superior).
> - Al emparejar, una barra sobre la clave cuenta los 30 segundos que hay para escribirla.
> - La app avisa también de sus propias versiones nuevas y se actualiza sola (*Actualizaciones → Actualizar la app*), sin desinstalar ni perder el emparejamiento.
> - Las actualizaciones llegan por internet: *Actualizaciones → Buscar actualización*, en la app o en la página. Si algo falla, el reloj se queda con la versión que tenía.
> - El modo WiFi sigue disponible: BOOT 2 s en la pantalla de bienvenida.
> - ¿Quieres hacer tu propia esfera? `tools/new_face.py` crea una que ya funciona, y la wiki tiene la guía completa: [Crear una esfera](https://github.com/CarlosNS/c6-fx-clock/wiki/Crear-una-esfera).
> - Instalación por USB: <https://carlosns.github.io/c6-fx-clock/flasher/>

## 2.1.0 — 2026-11-03

- **Actualización por internet:** el reloj descarga el firmware de GitHub Pages y comprueba proyecto, tamaño y SHA-256. Funciona en modo WiFi y en modo Bluetooth (la orden llega desde la página o la app).
- **App Android** (primera versión, 0.1.0): la página de control dentro de la app, emparejamiento con el sistema y sincronización periódica.
- **Web Bluetooth:** la página de control funciona también desde Chrome o Edge por Bluetooth.
- **WiFi en redes malladas:** si un nodo no da IP, el reloj prueba con el siguiente.
- La red WiFi se puede guardar también en modo Bluetooth.

## 2.0.0

- Nueva tabla de particiones de 8 MB con dos huecos para OTA y vuelta atrás automática.
- Actualización por WiFi subiendo el archivo desde la web.
- Capa de control independiente del transporte (`control.c`, `settings.c`), preparada para el Bluetooth.
