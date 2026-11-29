# Contrato mente ↔ cuerpo de M.O.R.

**Mente:** la app de Mor (Chrome en el móvil Android). **Cuerpo:** ESP32 con 2 motores N20 (ruedas traseras), servo del cuello, HC-SR04.

## Conexión
Bluetooth **BLE**, servicio UART de Nordic. El cuerpo se anuncia como **`MOR-CUERPO`**.

| | UUID |
|---|---|
| Servicio | `6e400001-b5a3-f393-e0a9-e50e24dcca9e` |
| RX (la mente escribe, *write without response*) | `6e400002-b5a3-f393-e0a9-e50e24dcca9e` |
| TX (el cuerpo avisa, *notify*) | `6e400003-b5a3-f393-e0a9-e50e24dcca9e` |

Mensajes de texto ASCII, uno por línea, terminados en `\n`, campos separados por comas.

## Mente → cuerpo
| Orden | Qué hace |
|---|---|
| `M,<izq>,<der>` | velocidad de cada lado de −100 a 100 (negativo = atrás). Se mantiene hasta la siguiente orden. |
| `S` | parar los dos motores |
| `C,<grados>` | cuello de 0 a 180. **90 = de frente**, 0 = todo a la derecha de Mor, 180 = todo a su izquierda |
| `A,<grados>` | cabeza arriba/abajo (2.º servo, opcional) de 45 a 160. **90 = recto**, más = mirando hacia arriba. Reposo: 100 |
| `P` | «sigo aquí» (no cambia nada) |

La mente manda una orden cada 200 ms mientras está conectada (`M`, `S` o `P`).

## Cuerpo → mente
| Mensaje | Cuándo |
|---|---|
| `D,<cm>` | distancia al obstáculo de delante, cada ~150 ms (400 = nada) |
| `E,obstaculo` | ha frenado solo porque había algo a menos de 15 cm delante |
| `V,<mV>` | opcional: voltaje de batería (con power bank no hace falta) |

## Seguridad del cuerpo (aunque la mente falle)
1. Sin ninguna orden en **600 ms** → para.
2. Si se pierde la conexión → para, cuello a 90 y cabeza a 100.
3. Si las dos ruedas van hacia delante y `D` < **15 cm** → no avanza (sí deja ir atrás y girar).

## Qué hace la mente con esto (ya programado en Mor)
- «Mor, ven», «sígueme», «adelante», «atrás», «gira», «date una vuelta», «baila», «para».
- El cuello sigue con la mirada a la persona que tiene delante; al girar el cuerpo, el cuello vuelve al centro.
- Ante un obstáculo a menos de 45 cm mira con la cámara qué es y decide si pasa, lo rodea o se da la vuelta.
- Se para si está «quieto», si lo levantan o vuelcan, o si está cargando.
