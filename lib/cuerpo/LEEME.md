# Cuerpo de M.O.R.

Montaje del **montaje visual**: tupper de ~12×12 cm, 2 motores N20 en las ruedas traseras, 2 ruedas libres delante, servo MG90S de cuello con la pinza del móvil, HC-SR04 delante y power bank de 10.000 mAh al fondo.

- `mor_cuerpo.ino`: programa de la placa (ESP32 DevKit V1 de 30 pines).
- `CONTRATO.md`: cómo hablan la mente (app de Mor) y el cuerpo. Lo que tenga que programar otra persona o IA, que siga ese contrato.

## Conexiones (las del montaje visual)
| Pieza | Va a |
|---|---|
| DRV8833 IN1 / IN2 | GPIO26 / GPIO27 (motor izquierdo en OUT1/OUT2) |
| DRV8833 IN3 / IN4 | GPIO25 / GPIO33 (motor derecho en OUT3/OUT4) |
| DRV8833 VCC (VM) / GND | VIN / GND |
| Servo marrón / rojo / naranja | GND / VIN / GPIO18 |
| 2.º servo (subir y bajar la cabeza) marrón / rojo / naranja | GND / VIN / GPIO21 |
| HC-SR04 VCC / GND / TRIG | VIN / GND / GPIO5 |
| HC-SR04 ECHO | 1 kΩ → GPIO19, y 2 kΩ de GPIO19 a GND |
| Condensador 470–1000 µF | VIN (+) y GND (−, la franja) |
| Power bank | USB del ESP32 |

## Programar la placa
1. Arduino IDE → Gestor de placas → «esp32 by Espressif» → elegir «ESP32 Dev Module».
2. Abrir `mor_cuerpo.ino` y subirlo. No necesita librerías extra.
3. En Mor (modo robot): ⚙ → «Conectar el cuerpo» → **MOR-CUERPO**.
4. En modo IA, `/cuerpo`: botones para probar adelante, atrás y giros, e «invertir» si una rueda va al revés.

## Pruebas, pieza a pieza
1. Ruedas en el aire: adelante y atrás en `/cuerpo`. Si un lado gira al revés: «invertir».
2. Cuello: ponte delante y muévete; debe seguirte. Si va al lado contrario: «gira al lado contrario».
3. Sensor: avanza hacia la mano; a menos de 15 cm se para solo.
4. Seguridad: con las ruedas moviéndose, cierra Mor en el móvil; en menos de 1 s se para.

> No se ha podido compilar aquí (sin placa ni Arduino). Si al subirlo da un error, pega el mensaje.


## Cabeza que sube y baja (2.º servo)
Si el diseño lleva un segundo servo para inclinar el móvil, va al GPIO21 (señal), VIN y GND. Montadlo para que **a 90° el móvil mire recto** y a más grados mire hacia arriba. Mor lo usa para buscar la cara cuando desde el suelo solo ve piernas. Si no lo montáis, no pasa nada.
