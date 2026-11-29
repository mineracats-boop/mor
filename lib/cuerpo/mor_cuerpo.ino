/* =====================================================================
   M.O.R. — CUERPO  (ESP32 DevKit V1 30 pines + DRV8833 + 2 motores N20
                     + servo MG90S del cuello + HC-SR04 + power bank)
   Habla con la mente (la app de Mor en Chrome de Android) por Bluetooth
   BLE con el servicio UART de Nordic. Contrato completo: CONTRATO.md
     mente → cuerpo:  "M,izq,der\n"  (-100..100)   "S\n" parar
                      "C,grados\n"   cuello 0..180 (90 = de frente)
                      "P\n"          sigo aquí
     cuerpo → mente:  "D,cm\n" cada 150 ms   "E,obstaculo\n"   "E,hola\n"
   Seguridad propia: sin órdenes 0,6 s → para; si se pierde la conexión →
   para y cuello al centro; si va hacia delante y hay algo a < 15 cm → no
   avanza (sí puede ir marcha atrás o girar).
   Núcleo Arduino-ESP32 2.x o 3.x. Sin librerías extra.
   ===================================================================== */
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ---- pines (los del montaje visual) ----
const int IN1 = 26, IN2 = 27;   // motor izquierdo (DRV8833 OUT1/OUT2)
const int IN3 = 25, IN4 = 33;   // motor derecho   (DRV8833 OUT3/OUT4)
const int SERVO = 18;           // servo del cuello: girar (cable naranja)
const int SERVO2 = 21;          // servo de la cabeza: subir y bajar (opcional, cable naranja)
const int INCL_REPOSO = 100;    // cabeza: 90 = recto, más = mirando hacia arriba
const int TRIG = 5, ECHO = 19;  // HC-SR04 (ECHO con divisor 1k / 2k)
const int VEL_MAX = 255;        // bájalo si va demasiado rápido
const int FRENO_CM = 15;        // no avanza si hay algo más cerca que esto

#define SERVICIO "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define RX_UUID  "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define TX_UUID  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

BLECharacteristic *tx;
volatile bool conectado = false;
volatile unsigned long ultimaOrden = 0;
String buf = "";
int velI = 0, velD = 0;     // lo último que pidió la mente
long dist = 400;
bool avisadoObs = false;

// ---- servo con LEDC (50 Hz) ----
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void servoIniciar() { ledcAttach(SERVO, 50, 14); ledcAttach(SERVO2, 50, 14); }
void servoEscribir(int duty) { ledcWrite(SERVO, duty); }
void servo2Escribir(int duty) { ledcWrite(SERVO2, duty); }
#else
const int CANAL_SERVO = 7, CANAL_SERVO2 = 6;
void servoIniciar() { ledcSetup(CANAL_SERVO, 50, 14); ledcAttachPin(SERVO, CANAL_SERVO); ledcSetup(CANAL_SERVO2, 50, 14); ledcAttachPin(SERVO2, CANAL_SERVO2); }
void servoEscribir(int duty) { ledcWrite(CANAL_SERVO, duty); }
void servo2Escribir(int duty) { ledcWrite(CANAL_SERVO2, duty); }
#endif
void cuello(int grados) {
  grados = constrain(grados, 0, 180);
  long us = map(grados, 0, 180, 500, 2400);          // MG90S: 0,5–2,4 ms
  servoEscribir((int)(us * 16384L / 20000L));          // 14 bits en 20 ms
}
void cabeza(int grados) {                                // subir y bajar la cabeza (si está montado el 2.º servo)
  grados = constrain(grados, 45, 160);
  long us = map(grados, 0, 180, 500, 2400);
  servo2Escribir((int)(us * 16384L / 20000L));
}

// ---- motores con DRV8833 (PWM en las entradas) ----
void motor(int a, int b, int v) {                       // v de -100 a 100
  v = constrain(v, -100, 100);
  int d = map(abs(v), 0, 100, 0, VEL_MAX);
  if (v > 0)      { analogWrite(a, d); analogWrite(b, 0); }
  else if (v < 0) { analogWrite(a, 0); analogWrite(b, d); }
  else            { analogWrite(a, 0); analogWrite(b, 0); }
}
void aplicar() {
  int i = velI, d = velD;
  if (dist < FRENO_CM && i > 0 && d > 0) { i = 0; d = 0; }   // no avanzar contra un obstáculo
  motor(IN1, IN2, i); motor(IN3, IN4, d);
}
void parar() { velI = velD = 0; aplicar(); }

void enviar(const String &s) { if (!conectado) return; tx->setValue((uint8_t*)s.c_str(), s.length()); tx->notify(); }

void orden(String s) {
  s.trim(); if (!s.length()) return;
  ultimaOrden = millis();
  char c = s[0];
  if (c == 'S') { parar(); return; }
  if (c == 'P') return;
  int a = s.indexOf(','), b = s.indexOf(',', a + 1);
  if (c == 'M' && a > 0 && b > a) { velI = s.substring(a + 1, b).toInt(); velD = s.substring(b + 1).toInt(); aplicar(); return; }
  if (c == 'C' && a > 0) { cuello(s.substring(a + 1).toInt()); return; }
  if (c == 'A' && a > 0) { cabeza(s.substring(a + 1).toInt()); return; }
}

class Conexion : public BLEServerCallbacks {
  void onConnect(BLEServer *s) { conectado = true; ultimaOrden = millis(); }
  void onDisconnect(BLEServer *s) { conectado = false; parar(); cuello(90); cabeza(INCL_REPOSO); delay(200); s->getAdvertising()->start(); }
};
class Recibir : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) {
    String v = String(c->getValue().c_str());
    for (size_t i = 0; i < v.length(); i++) { char ch = v[i]; if (ch == '\n') { orden(buf); buf = ""; } else buf += ch; }
    if (buf.length() > 40) buf = "";
  }
};

long medir() {
  digitalWrite(TRIG, LOW); delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10); digitalWrite(TRIG, LOW);
  long t = pulseIn(ECHO, HIGH, 25000);
  return t ? t / 58 : 400;
}

void setup() {
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(TRIG, OUTPUT); pinMode(ECHO, INPUT);
  servoIniciar(); cuello(90); cabeza(INCL_REPOSO); parar();
  BLEDevice::init("MOR-CUERPO");
  BLEServer *srv = BLEDevice::createServer(); srv->setCallbacks(new Conexion());
  BLEService *svc = srv->createService(SERVICIO);
  tx = svc->createCharacteristic(TX_UUID, BLECharacteristic::PROPERTY_NOTIFY); tx->addDescriptor(new BLE2902());
  BLECharacteristic *rx = svc->createCharacteristic(RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new Recibir());
  svc->start();
  BLEAdvertising *ad = BLEDevice::getAdvertising(); ad->addServiceUUID(SERVICIO); ad->setScanResponse(true); BLEDevice::startAdvertising();
}

unsigned long ultMedida = 0;
void loop() {
  if (millis() - ultimaOrden > 600 && (velI || velD)) parar();     // sin órdenes: quieto
  if (millis() - ultMedida > 150) {
    ultMedida = millis(); dist = medir(); aplicar();
    if (dist < FRENO_CM && velI > 0 && velD > 0) { if (!avisadoObs) { enviar("E,obstaculo\n"); avisadoObs = true; } } else avisadoObs = false;
    enviar("D," + String(dist) + "\n");
  }
  delay(5);
}
