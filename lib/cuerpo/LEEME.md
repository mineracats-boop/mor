# Cuerpo de M.O.R.

Montaje (diseño completo): tupper de ~11×13 cm, **4 motores N20 con rueda de 43 mm** (dos por lado), 2 DRV8833 (uno por lado), servo MG90S de cuello y otro de cabeza en el soporte pan-tilt con la pinza del móvil (en horizontal), HC-SR04 delante, 2 TCRT5000 mirando al suelo en el borde delantero y power bank de 10.000 mAh al fondo. Es el prototipo de BenchTwin «Mor - prototipo».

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

## Montaje SIN SOLDAR (el pedido de diciembre)
Piezas de ElectroHobby: ESP32 DevKit V1, **driver L298N**, 2 **motores TT con cables** + 2 ruedas TT, **rueda loca**, 2 servos MG90S (cuello y cabeza), HC-SR04, protoboard de 830 puntos, cables Dupont M-M y M-H, kit de resistencias. De Amazon: condensador de 1000 µF y power bank Cellularline 10.000 (trae cable USB-A → USB-C).
Todo se conecta pinchando cables o apretando tornillitos. La **protoboard hace de "regleta"**: la fila roja (+) será VIN (5 V) y la azul (−) GND. La placa ESP32 va suelta (no pinchada en la protoboard), con cables de hembra en sus patitas.

| Pieza | Va a |
|---|---|
| ESP32 VIN / GND | fila + / fila − de la protoboard (cable M-H) |
| L298N IN1 / IN2 | GPIO26 / GPIO27 → motor **izquierdo** en los tornillos OUT1 / OUT2 |
| L298N IN3 / IN4 | GPIO25 / GPIO33 → motor **derecho** en los tornillos OUT3 / OUT4 |
| L298N ENA y ENB | dejar sus puentecitos (jumpers) **puestos** |
| L298N tornillo +12V y tornillo +5V | los dos a la fila + (VIN), con la punta macho de un cable M-M apretada en el tornillo |
| L298N jumper «5V-EN» (junto a los tornillos) | **quitarlo** (a 5 V su regulador no sirve; la lógica la alimenta el tornillo +5V) |
| L298N tornillo GND | fila − |
| Servo del cuello marrón / rojo / naranja | fila − / fila + / GPIO18 |
| Servo de la cabeza marrón / rojo / naranja | fila − / fila + / GPIO21 |
| HC-SR04 VCC / GND / TRIG | fila + / fila − / GPIO5 |
| HC-SR04 ECHO | a una columna libre de la protoboard; de ahí resistencia de **1 kΩ** a otra columna que va a GPIO19, y desde esa columna la de **2 kΩ** a la fila − |
| Condensador 1000 µF | pata larga (+) a la fila +, pata de la franja (−) a la fila − |
| Power bank | cable USB-A → USB-C al ESP32 |

- Los motores y la rueda loca se pegan al bote con pegamento caliente o cinta de doble cara fuerte. Las ruedas TT entran a presión en el eje del motor.
- Con el L298N a 5 V los motores reciben ~3,5 V: Mor va tranquilo (unos 20 cm/s). Por eso el programa tiene `VEL_MIN = 110` (si no, a poca velocidad no arrancan).
- Si algún día se cambia a DRV8833, poner `VEL_MIN = 0`.
- **Sin reprogramar:** en `/cuerpo` hay «Fuerza mínima». Si a poca velocidad los motores pitan pero no giran, súbela; si dan tirones, bájala. Se guarda en la placa.
- **Horario de sueño (programa v3):** en Mor, menú → «😴 Horario de sueño del cuerpo». Para cuando el cuerpo no está en la base de carga: duerme y solo se despierta en su horario (por defecto 18:00-19:00), avisa a Mor Control al despertar y al dormirse, y se quita solo en la fecha que pongas. Botón «🧪 Prueba: dormir 2 minutos» para comprobarlo. Ojo: algunos power banks se apagan solos si gastas muy poco; pruébalo una noche antes de fiarte.
- Si al arrancar los motores la placa se reinicia, Mor lo dice («me he quedado sin corriente»): es el power bank o un cable de alimentación flojo (ver checklist del día D en la guía).

- **El móvil no lo cargues con el mismo power bank** mientras Mor se mueve: si Mor nota que se está cargando, se queda quieto a propósito (piensa que está en el cargador).
- Si un motor gira al revés, no hace falta recablear: en `/cuerpo` marca «invertir».
- Antes de tener las piezas se puede probar todo con `/simular` (un cuerpo de mentira en una esquina de la pantalla).

## Programar la placa
1. Arduino IDE → Gestor de placas → «esp32 by Espressif» → elegir «ESP32 Dev Module».
   En Tools → Partition Scheme elegir «Huge APP (3MB No OTA/1MB SPIFFS)»: con la partición por defecto (1,2 MB) el programa no cabe (ocupa ~1,6 MB por Bluetooth + Wi-Fi).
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


## Sensores de borde (opcional, para escaleras)
2 × TCRT5000 (módulo con salida DO) mirando al suelo delante, a 1-2 cm: DO izquierdo → GPIO34, DO derecho → GPIO35, VCC → fila +, GND → fila −. En `mor_cuerpo.ino` poner `CON_BORDES = true`. Mor (v154) se asusta, avisa y se aparta hacia un lado cuando la placa dice «E,borde».
