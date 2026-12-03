## Lo que necesitas

- Una placa **Waveshare ESP32-S3-Touch-AMOLED-2.06** (ver [[Hardware]]) y un cable USB-C de datos.
- Un ordenador con **Chrome o Edge** (el instalador usa Web Serial; Firefox y Safari no lo tienen).
- Para la app: un móvil **Android 10 o superior** con Bluetooth.
- Si quieres guardar el firmware de fábrica antes, mira [[Hardware]].

## 1. Instalar el firmware (USB, desde el navegador)

1. Conecta la placa al ordenador.
2. Abre el instalador web: <https://carlosns.github.io/c6-fx-clock/flasher/>. Siempre instala la última versión publicada, y elige sola la imagen de tu placa.
3. Pulsa **Instalar el reloj** y elige el puerto de la placa (en Windows suele ser `COMx`; en Linux `/dev/ttyACM0`). Si no aparece o no entra en modo de grabación: mantén **BOOT**, pulsa y suelta **RESET** (o desconecta y conecta el cable) y suelta BOOT.
4. Si te pregunta si quieres **borrar el dispositivo**:
   - **Sí** en una placa nueva o para empezar de cero (se pierden los ajustes, la red WiFi guardada, las alarmas y los móviles emparejados).
   - **No** para conservarlos.
5. Al terminar, el reloj se reinicia y enseña su esfera.

> Sin internet en el ordenador: descarga `marea.bin` de las [releases](https://github.com/CarlosNS/c6-fx-clock/releases) y grábalo en la dirección `0x0` con [esptool](https://docs.espressif.com/projects/esptool/) o con el `webflasher/` del repositorio (`Abrir flasher.bat`).

## 2. Conectar el móvil (app Android)

1. Descarga en el móvil el APK de la app (`c6-clock-app.apk`) de la última [release](https://github.com/CarlosNS/c6-fx-clock/releases) y ábrelo. Android pedirá permiso para instalar apps de esa fuente (navegador o gestor de archivos).
2. Abre **Marea** y acepta los permisos de **Dispositivos cercanos** y **Notificaciones**.
3. Pulsa **Buscar el reloj**, elige **Marea XXXX** en la lista del sistema y escribe la **clave de 6 cifras** que aparece en el reloj. Tienes 30 segundos (la barra de encima de la clave los cuenta).
4. En *Ajustes → Móvil y conexión*, permite que funcione en segundo plano y, si quieres ver la música y las llamadas en el reloj, *Música y llamadas → Permitir*. Todo el proceso, con los ajustes de Xiaomi/HyperOS y otros fabricantes, está en [[App Android]].

Empareja **siempre desde la app**, no desde los ajustes de Bluetooth de Android.

## 3. La red WiFi (opcional)

No hace falta: el móvil trae la hora, el tiempo y las actualizaciones por Bluetooth. El reloj solo usa el WiFi para actualizarse **sin el móvil** (*Ajustes → Sistema → Actualizar por WiFi*, ver [[Actualizaciones]]), y el resto del tiempo lo tiene apagado.

La primera vez, la introducción del reloj ofrece hacerlo justo después del idioma. La red se puede elegir allí mismo, en el reloj, escribiendo la clave con el teclado de la pantalla, o guardarla antes desde la app: *Ajustes → Móvil y conexión → Red para actualizar → Guardar esta red*. El reloj solo usa **2,4 GHz**: una red solo de 5 GHz no sirve.
