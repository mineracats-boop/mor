# Contrato mente ↔ cuerpo de M.O.R.

**Mente:** la app de Mor (Chrome en el móvil Android). **Cuerpo:** ESP32 con 4 motores N20 (dos por lado, en paralelo), servos del cuello y de la cabeza, HC-SR04 y 2 sensores de borde TCRT5000.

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
| `K,<n>` | fuerza mínima de arranque de los motores (0–200; L298N ≈110, DRV8833 0). Se guarda en la placa. Responde `k,<n>` |
| `H` | pedir el «hola» |
| `W` | escanear las redes Wi-Fi de alrededor (no se conecta a ninguna) |
| `R` | escanear Bluetooth de alrededor (balizas): ~1 s, para los motores mientras tanto. Solo con Mor quieto |
| `Z,<seg>,<respaldo>` | (v3) dormir `seg` segundos (20–86400) en sueño profundo, con motores y servos sujetos a 0 V. Despierta solo. Si al despertar nadie conecta en 10 min, vuelve a dormir `respaldo` segundos (60–86400, por defecto 3600). Responde `z,<seg>` justo antes de dormirse |

La mente manda una orden cada 200 ms mientras está conectada (`M`, `S` o `P`).

## Cuerpo → mente
| Mensaje | Cuándo |
|---|---|
| `H,<motivo>,<fuerzaMin>,<versión>` | al conectar (y si se pide con `H`). Motivo del último arranque: `normal`, `corriente` (le faltó corriente: se reinició), `fallo`, `programa`, `otro`, `sueno` (v3: se ha despertado del sueño profundo) |
| `D,<cm>` | distancia al obstáculo de delante, cada ~150 ms (400 = nada) |
| `E,obstaculo` | ha frenado solo porque había algo a menos de 15 cm delante |
| `V,<mV>` | opcional: voltaje de batería (con power bank no hace falta) |
| `B,<izq>,<der>` | sensores de borde al cambiar: 1 = ve suelo, 0 = no (borde de mesa, escalón, o lo han levantado) |
| `E,borde` | ha frenado solo porque delante no hay suelo |
| `w,<bssid>,<rssi>` … `w,fin` | resultado de `W`: hasta 16 redes (bssid sin «:», rssi en dBm) |
| `b,<mac>,<rssi>` … `b,fin` | resultado de `R`: hasta 14 aparatos Bluetooth |
| `z,<seg>` | (v3) me duermo ahora durante `seg` segundos |

## Seguridad del cuerpo (aunque la mente falle)
0. Arranque suave: al acelerar sube poco a poco (~0,2 s hasta el máximo) para no pedir de golpe mucha corriente; frenar es inmediato.
1. Sin ninguna orden en **600 ms** → para.
2. Si se pierde la conexión → para, cuello a 90 y cabeza a 100.
3. Si las dos ruedas van hacia delante y `D` < **15 cm** → no avanza (sí deja ir atrás y girar).
4. Si un sensor de borde no ve suelo → solo deja ir hacia atrás.

## Qué hace la mente con esto (ya programado en Mor)
- «Mor, ven», «sígueme», «adelante», «atrás», «gira», «date una vuelta», «baila», «para».
- El cuello sigue con la mirada a la persona que tiene delante; al girar el cuerpo, el cuello vuelve al centro.
- Ante un obstáculo a menos de 45 cm mira con la cámara qué es y decide si pasa, lo rodea o se da la vuelta.
- Se para si está «quieto», si lo levantan o vuelcan, o si está cargando.
- Tareas: «ve a la cocina (y mira quién hay)», «busca a Carmen y dile que…», «patrulla la casa», también con hora («a las 8 ve a buscar a Guille»). Explora girando a saltos y avanzando; sabe que ha llegado por la sala en la que cree estar (mejor con los carteles QR de `/carteles`). Si no hay cuerpo conectado, las apunta y las hace al conectarlo.
- `/simular`: cuerpo de mentira que entiende `M`, `S` y devuelve la distancia, para probar sin piezas.
- Se ubica solo contando lo que anda (las órdenes `M` que manda) y hacia dónde mira (brújula del móvil, quitando el giro del cuello). El origen es su refugio («este es tu refugio»); cada vez que sabe seguro en qué sala está, apunta ese punto, y luego cambia de sala él solo al pasar por allí. Con eso va derecho al refugio a dormir (horario o batería al 20 %) y a las salas que ya conoce. La velocidad a 100 se supone de 18 cm/s; si se queda corto o se pasa, se ajusta con `MEM.odomK`.
- Localizarse en el plano (v136): con el plano cargado y las ruedas conectadas, junta tres cosas en un filtro de partículas: la huella Wi-Fi de cada sala (`W` cada 9–20 s, y cada 5 s si le han movido), lo que anda y gira, y la distancia `D` comparada con las paredes del plano. Publica su posición en el plano a Mor Control (mensaje `pos`) y va a las salas por las puertas. Una vez hay que orientar el plano (Mor Control → «🧭 Orientar»).
