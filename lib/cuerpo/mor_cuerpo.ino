/* =====================================================================
   M.O.R. — CUERPO  (ESP32 DevKit V1 30 pines + driver L298N (o DRV8833)
                     + 2 motores TT con cables + 2 servos MG90S (cuello y
                     cabeza) + HC-SR04 + power bank. Sin soldar: ver LEEME)
   4 ruedas: los dos motores de cada lado van al mismo DRV8833 y a los
   mismos pines (IN1/IN2 y IN3/IN4 en paralelo), así que el programa sigue
   viendo «izquierda» y «derecha».
   Habla con la mente (la app de Mor en Chrome de Android) por Bluetooth
   BLE con el servicio UART de Nordic. Contrato completo: CONTRATO.md
     mente → cuerpo:  "M,izq,der\n"  (-100..100)   "S\n" parar
                      "K,n\n" fuerza mínima de arranque (0..200, se guarda)
                      "H\n" pedir el «hola»
                      "C,grados\n"   cuello 0..180 (90 = de frente)
                      "P\n"          sigo aquí
                      "W\n" escanear Wi-Fi   "R\n" escanear Bluetooth (balizas)
                      "Z,seg,respaldo\n" dormir seg segundos (sueño profundo) y despertar solo;
                        si al despertar nadie conecta en 10 min, vuelve a dormir «respaldo» s
     cuerpo → mente:  "H,motivo,fuerzaMin,version\n" al conectar (motivo «sueno» = despertó del sueño)
                      "k,n\n"   "z,seg\n" (me duermo)
                      "D,cm\n" cada 150 ms   "E,obstaculo\n"   "E,borde\n"
                      "B,izq,der\n" (1 = hay suelo) al cambiar
                      "w,<bssid>,<rssi>\n"… "w,fin\n"   "b,<mac>,<rssi>\n"… "b,fin\n"
   Seguridad propia: sin órdenes 0,6 s → para; si se pierde la conexión →
   para y cuello al centro; si va hacia delante y hay algo a < 15 cm, o
   uno de los sensores de borde no ve suelo (mesa, escalón) → no avanza
   (sí puede ir marcha atrás o girar).
   Núcleo Arduino-ESP32 2.x o 3.x. Sin librerías extra.
   ===================================================================== */
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <WiFi.h>
#include <Preferences.h>
#include "esp_system.h"
#include "esp_sleep.h"
#include "driver/gpio.h"

#define VERSION_CUERPO "3"

// ---- pines (los del montaje visual) ----
const int IN1 = 26, IN2 = 27;   // motor izquierdo (DRV8833 OUT1/OUT2)
const int IN3 = 25, IN4 = 33;   // motor derecho   (DRV8833 OUT3/OUT4)
const int SERVO = 18;           // servo del cuello: girar (cable naranja)
const int SERVO2 = 21;          // servo de la cabeza: subir y bajar (opcional, cable naranja)
const int INCL_REPOSO = 100;    // cabeza: 90 = recto, más = mirando hacia arriba
const int TRIG = 5, ECHO = 19;  // HC-SR04 (ECHO con divisor 1k / 2k)
const int BORDE_I = 34, BORDE_D = 35;   // TCRT5000 de borde (salida DO), mirando al suelo delante
const int SUELO = LOW;          // el módulo da LOW cuando ve suelo (luz verde encendida). Si va al revés, pon HIGH
const bool CON_BORDES = false;  // true cuando montes los 2 TCRT5000 (sin ellos, déjalo en false o no avanzará)
const int VEL_MAX = 255;        // bájalo si va demasiado rápido
const int VEL_MIN = 110;        // L298N: por debajo de esto el motor no arranca (pierde ~1,5 V). Con DRV8833 pon 0
const int FRENO_CM = 15;        // no avanza si hay algo más cerca que esto

#define SERVICIO "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define RX_UUID  "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define TX_UUID  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

BLECharacteristic *tx;
volatile bool conectado = false;
volatile unsigned long ultimaOrden = 0;
String buf = "";
int velI = 0, velD = 0;     // lo último que pidió la mente
int tgtI = 0, tgtD = 0;     // lo que toca (con frenos de seguridad)
int curI = 0, curD = 0;     // lo que reciben ahora los motores (arranque suave)
int velMin = VEL_MIN;       // se puede cambiar desde Mor sin reprogramar (orden K)
Preferences prefs;
bool pideHola = false;
unsigned long conectadoEn = 0;
long dist = 400;
bool avisadoObs = false;
bool sueloI = true, sueloD = true, avisadoBorde = false;
bool escaneandoWifi = false, pideBLE = false;
// ---- sueño profundo (horario de sueño) ----
RTC_DATA_ATTR uint32_t respaldoSeg = 3600;   // se conserva dormido
bool despiertoDeSueno = false, huboConexion = false;
uint32_t pideDormir = 0;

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

int acercar(int cur, int tgt, bool soloBajar);

// ---- motores (L298N o DRV8833, PWM en las entradas) ----
void motor(int a, int b, int v) {                       // v de -100 a 100
  v = constrain(v, -100, 100);
  int d = v == 0 ? 0 : map(abs(v), 1, 100, velMin, VEL_MAX);
  if (v > 0)      { analogWrite(a, d); analogWrite(b, 0); }
  else if (v < 0) { analogWrite(a, 0); analogWrite(b, d); }
  else            { analogWrite(a, 0); analogWrite(b, 0); }
}
void aplicar() {
  int i = velI, d = velD;
  if (dist < FRENO_CM && i > 0 && d > 0) { i = 0; d = 0; }   // no avanzar contra un obstáculo
  if (CON_BORDES && (!sueloI || !sueloD) && (i > 0 || d > 0)) { i = min(i, 0); d = min(d, 0); }   // borde delante: solo hacia atrás
  tgtI = i; tgtD = d;
  curI = acercar(curI, tgtI, true); curD = acercar(curD, tgtD, true);   // frenar o bajar: al momento
  motor(IN1, IN2, curI); motor(IN3, IN4, curD);
}
// arranque suave: subir de golpe pide mucha corriente y puede reiniciar la placa
int acercar(int cur, int tgt, bool soloBajar) {
  if (tgt == 0) return 0;
  if (cur != 0 && ((cur > 0) != (tgt > 0))) return 0;      // cambio de sentido: primero parar
  if (abs(tgt) <= abs(cur)) return tgt;
  if (soloBajar) return cur;
  int paso = min(15, abs(tgt - cur));
  return cur + (tgt > 0 ? paso : -paso);
}
unsigned long ultRampa = 0;
void rampa() {
  if (millis() - ultRampa < 25) return;
  ultRampa = millis();
  if (curI == tgtI && curD == tgtD) return;
  curI = acercar(curI, tgtI, false); curD = acercar(curD, tgtD, false);
  motor(IN1, IN2, curI); motor(IN3, IN4, curD);
}
void parar() { velI = velD = 0; aplicar(); }

void enviar(const String &s) { if (!conectado) return; tx->setValue((uint8_t*)s.c_str(), s.length()); tx->notify(); }

// «hola»: por qué se encendió la última vez (si dice «corriente», la batería no da para los motores)
void enviarHola() {
  esp_reset_reason_t r = esp_reset_reason();
  String m = despiertoDeSueno ? "sueno" : r == ESP_RST_POWERON ? "normal" : r == ESP_RST_BROWNOUT ? "corriente" : r == ESP_RST_SW ? "programa" : (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT) ? "fallo" : "otro";
  enviar("H," + m + "," + String(velMin) + "," + VERSION_CUERPO + "\n");
}

void orden(String s) {
  s.trim(); if (!s.length()) return;
  ultimaOrden = millis();
  char c = s[0];
  if (c == 'S') { parar(); return; }
  if (c == 'P') return;
  if (c == 'W') { if (!escaneandoWifi) { WiFi.scanDelete(); WiFi.scanNetworks(true, true, false, 120); escaneandoWifi = true; } return; }
  if (c == 'R') { pideBLE = true; return; }
  if (c == 'H') { pideHola = true; return; }
  int a = s.indexOf(','), b = s.indexOf(',', a + 1);
  if (c == 'M' && a > 0 && b > a) { velI = s.substring(a + 1, b).toInt(); velD = s.substring(b + 1).toInt(); aplicar(); return; }
  if (c == 'C' && a > 0) { cuello(s.substring(a + 1).toInt()); return; }
  if (c == 'A' && a > 0) { cabeza(s.substring(a + 1).toInt()); return; }
  if (c == 'Z' && a > 0) {
    uint32_t seg = constrain((long)s.substring(a + 1, b > a ? b : (int)s.length()).toInt(), 20L, 86400L);
    if (b > a) respaldoSeg = constrain((long)s.substring(b + 1).toInt(), 60L, 86400L);
    pideDormir = seg; return;
  }
  if (c == 'K' && a > 0) { velMin = constrain((int)s.substring(a + 1).toInt(), 0, 200); prefs.putInt("vmin", velMin); enviar("k," + String(velMin) + "\n"); return; }
}

class Conexion : public BLEServerCallbacks {
  void onConnect(BLEServer *s) { conectado = true; huboConexion = true; ultimaOrden = millis(); conectadoEn = millis(); pideHola = true; }
  void onDisconnect(BLEServer *s) { conectado = false; parar(); cuello(90); cabeza(INCL_REPOSO); delay(200); s->getAdvertising()->start(); }
};
class Recibir : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) {
    String v = String(c->getValue().c_str());
    for (size_t i = 0; i < v.length(); i++) { char ch = v[i]; if (ch == '\n') { orden(buf); buf = ""; } else buf += ch; }
    if (buf.length() > 40) buf = "";
  }
};

// ---- radio: Wi-Fi y Bluetooth de alrededor (para saber en qué sala está) ----
String limpiarMac(String m) { m.replace(":", ""); m.toLowerCase(); return m; }
void wifiListo() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  if (n >= 0) { for (int i = 0; i < n && i < 16; i++) enviar("w," + limpiarMac(WiFi.BSSIDstr(i)) + "," + String(WiFi.RSSI(i)) + "\n"); }
  enviar("w,fin\n"); WiFi.scanDelete(); escaneandoWifi = false;
}
const int MAXB = 14; String macB[MAXB]; int rssiB[MAXB]; int nB = 0;
class VerBaliza : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) {
    String m = limpiarMac(String(d.getAddress().toString().c_str())); int r = d.getRSSI();
    for (int i = 0; i < nB; i++) if (macB[i] == m) { if (r > rssiB[i]) rssiB[i] = r; return; }
    if (nB < MAXB) { macB[nB] = m; rssiB[nB] = r; nB++; }
    else { int k = 0; for (int i = 1; i < MAXB; i++) if (rssiB[i] < rssiB[k]) k = i; if (r > rssiB[k]) { macB[k] = m; rssiB[k] = r; } }
  }
};
void escanearBLE() {                     // ~1 s parado: solo se pide con Mor quieto
  parar(); nB = 0;
  static VerBaliza *cb = new VerBaliza();
  BLEScan *sc = BLEDevice::getScan(); sc->setAdvertisedDeviceCallbacks(cb, true); sc->setActiveScan(false); sc->setInterval(100); sc->setWindow(90);
  sc->start(1, false); sc->clearResults();
  for (int i = 0; i < nB; i++) enviar("b," + macB[i] + "," + String(rssiB[i]) + "\n");
  enviar("b,fin\n"); ultimaOrden = millis();
}
void leerBordes() {
  if (!CON_BORDES) return;
  bool i = digitalRead(BORDE_I) == SUELO, d = digitalRead(BORDE_D) == SUELO;
  if (i != sueloI || d != sueloD) {
    sueloI = i; sueloD = d; enviar("B," + String(i ? 1 : 0) + "," + String(d ? 1 : 0) + "\n");
    if ((!i || !d) && (velI > 0 || velD > 0)) { if (!avisadoBorde) { enviar("E,borde\n"); avisadoBorde = true; } } else avisadoBorde = false;
    aplicar();
  }
}

long medir() {
  digitalWrite(TRIG, LOW); delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10); digitalWrite(TRIG, LOW);
  long t = pulseIn(ECHO, HIGH, 25000);
  return t ? t / 58 : 400;
}

const int PINES_QUIETOS[] = { IN1, IN2, IN3, IN4, SERVO, SERVO2 };
void soltarPin(int p) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcDetach(p);
#else
  ledcDetachPin(p);
#endif
}
// duerme «seg» segundos con los motores y servos sujetos a 0 V (que no se muevan solos)
void dormir(uint32_t seg) {
  parar(); curI = curD = 0; motor(IN1, IN2, 0); motor(IN3, IN4, 0);
  enviar("z," + String((long)seg) + "\n"); delay(300);
  BLEDevice::getAdvertising()->stop();
  WiFi.mode(WIFI_OFF);
  for (int p : PINES_QUIETOS) { soltarPin(p); pinMode(p, OUTPUT); digitalWrite(p, LOW); gpio_hold_en((gpio_num_t)p); }
  gpio_deep_sleep_hold_en();
  esp_sleep_enable_timer_wakeup((uint64_t)seg * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  gpio_deep_sleep_hold_dis();
  for (int p : PINES_QUIETOS) gpio_hold_dis((gpio_num_t)p);
  despiertoDeSueno = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(TRIG, OUTPUT); pinMode(ECHO, INPUT);
  pinMode(BORDE_I, INPUT); pinMode(BORDE_D, INPUT);
  WiFi.mode(WIFI_STA); WiFi.disconnect();          // solo para escuchar las redes, no se conecta a ninguna
  prefs.begin("mor", false); velMin = prefs.getInt("vmin", VEL_MIN);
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
  if (pideDormir) { uint32_t s = pideDormir; pideDormir = 0; dormir(s); }
  if (despiertoDeSueno && !huboConexion && millis() > 600000UL) dormir(respaldoSeg);   // nadie me ha llamado: a dormir otra vez
  leerBordes();
  if (escaneandoWifi) wifiListo();
  if (pideBLE) { pideBLE = false; escanearBLE(); }
  if (pideHola && conectado && millis() - conectadoEn > 800) { pideHola = false; enviarHola(); }
  rampa();
  if (millis() - ultMedida > 150) {
    ultMedida = millis(); dist = medir(); aplicar();
    if (dist < FRENO_CM && velI > 0 && velD > 0) { if (!avisadoObs) { enviar("E,obstaculo\n"); avisadoObs = true; } } else avisadoObs = false;
    enviar("D," + String(dist) + "\n");
  }
  delay(5);
}
