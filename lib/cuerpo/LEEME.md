# Cuerpo de M.O.R.

Montaje: tupper de ~11×13 cm, **4 motores N20 con rueda de 43 mm** (dos por lado), 2 DRV8833 (uno por lado), servo MG90S de cuello y otro de cabeza en el soporte pan-tilt con la pinza del móvil (en horizontal), HC-SR04 delante, 2 TCRT5000 mirando al suelo en el borde delantero y power bank de 10.000 mAh al fondo. Es el prototipo de BenchTwin «Mor - prototipo».

- `mor_cuerpo.ino`: programa de la placa (ESP32 DevKit V1 de 30 pines).
- `CONTRATO.md`: cómo hablan la mente (app de Mor) y el cuerpo. Lo que tenga que programar otra persona o IA, que siga ese contrato.

## Conexiones (las del montaje visual)
| Pieza | Va a |
|---|---|
| DRV8833 **izquierdo** AIN1 y BIN1 / AIN2 y BIN2 | GPIO26 / GPIO27 (rueda delantera izq. en AOUT1/AOUT2, trasera izq. en BOUT1/BOUT2) |
| DRV8833 **derecho** AIN1 y BIN1 / AIN2 y BIN2 | GPIO25 / GPIO33 (rueda delantera der. en AOUT1/AOUT2, trasera der. en BOUT1/BOUT2) |
| Los dos DRV8833: VCC / GND / SLP | VIN / GND / 3V3 (si la placa trae el SLP ya puenteado, déjalo) |
| Servo marrón / rojo / naranja | GND / VIN / GPIO18 |
| 2.º servo (subir y bajar la cabeza) marrón / rojo / naranja | GND / VIN / GPIO21 |
| HC-SR04 VCC / GND / TRIG | VIN / GND / GPIO5 |
| HC-SR04 ECHO | 1 kΩ → GPIO19, y 2 kΩ de GPIO19 a GND |
| TCRT5000 izquierdo VCC / GND / DO | 3V3 / GND / GPIO34 (AO sin conectar) |
| TCRT5000 derecho VCC / GND / DO | 3V3 / GND / GPIO35 (AO sin conectar) |
| Condensador 470–1000 µF | VIN (+) y GND (−, la franja), lo más cerca posible de los servos |
| Power bank | USB del ESP32 |

## Montaje sencillo (el pedido de diciembre: 2 motores, 1 servo, sin sensores de borde)
Con las piezas de ElectroHobby + Amazon: ESP32 DevKit V1, **un** DRV8833, 2 motores N20 de 100 rpm con ruedas de 34 mm, servo MG90S, HC-SR04, cables Dupont, resistencias de 1 kΩ y 2 kΩ, condensador de 1000 µF y power bank. El programa ya viene preparado (`CON_BORDES = false`).

| Pieza | Va a |
|---|---|
| DRV8833 AIN1 / AIN2 | GPIO26 / GPIO27 · motor **izquierdo** en AOUT1 / AOUT2 |
| DRV8833 BIN1 / BIN2 | GPIO25 / GPIO33 · motor **derecho** en BOUT1 / BOUT2 |
| DRV8833 VCC / GND / SLP (o EEP) | VIN / GND / 3V3 (si la placa trae el SLP ya puenteado, déjalo) |
| Servo MG90S marrón / rojo / naranja | GND / VIN / GPIO18 (es el cuello: gira a izquierda y derecha) |
| HC-SR04 VCC / GND / TRIG | VIN / GND / GPIO5 |
| HC-SR04 ECHO | resistencia de 1 kΩ hasta GPIO19, y la de 2 kΩ de GPIO19 a GND |
| Condensador 1000 µF | pata larga (+) a VIN, pata de la franja (−) a GND, cerca del servo y del DRV8833 |
| Power bank | USB del ESP32 (solo a la placa) |

- **El móvil no lo cargues con el mismo power bank** mientras Mor se mueve: si Mor nota que se está cargando, se queda quieto a propósito (piensa que está en el cargador).
- Si un motor gira al revés, no hace falta recablear: en `/cuerpo` marca «invertir».
- Antes de tener las piezas se puede probar todo con `/simular` (un cuerpo de mentira en una esquina de la pantalla).

## Programar la placa
1. Arduino IDE → Gestor de placas → «esp32 by Espressif» → elegir «ESP32 Dev Module».
2. Abrir `mor_cuerpo.ino` y subirlo. No necesita librerías extra.
3. En Mor (modo robot): ⚙ → «Conectar el cuerpo» → **MOR-CUERPO**.
4. En modo IA, `/cuerpo`: botones para probar adelante, atrás y giros, e «invertir» si una rueda va al revés.

## Pruebas, pieza a pieza
1. Ruedas en el aire: adelante y atrás en `/cuerpo`. Si un lado gira al revés: «invertir».
2. Cuello: ponte delante y muévete; debe seguirte. Si va al lado contrario: «gira al lado contrario».
3. Sensor: avanza hacia la mano; a menos de 15 cm se para solo.
4. Bordes: gira el potenciómetro azul de cada TCRT5000 hasta que su luz se encienda a 1 cm del suelo y se apague al levantarlo. Pon a Mor en el borde de una mesa (con la mano debajo): no debe avanzar. Si hace lo contrario, en el programa cambia `SUELO = LOW` por `HIGH`.
5. Radio: en el informe deben salir líneas «radio: N redes». Es lo que usa para saber la sala por la señal Wi-Fi (y por balizas Bluetooth si un día pones una en cada sala).
6. Seguridad: con las ruedas moviéndose, cierra Mor en el móvil; en menos de 1 s se para.

> Comprobado aquí solo que el código está bien escrito (sin placa ni el compilador de Arduino). Si al subirlo da un error, pega el mensaje.


## Cabeza que sube y baja (2.º servo)
Si el diseño lleva un segundo servo para inclinar el móvil, va al GPIO21 (señal), VIN y GND. Montadlo para que **a 90° el móvil mire recto** y a más grados mire hacia arriba. Mor lo usa para buscar la cara cuando desde el suelo solo ve piernas y, como Looi, para asentir, agachar la cabeza cuando está triste, mirar arriba y escanear (v143). Va en el pedido de diciembre (2.º MG90S). Si no lo montáis, no pasa nada: el cuello de lado a lado sigue igual.
