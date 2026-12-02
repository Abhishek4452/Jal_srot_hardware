#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <time.h>
#include <sys/time.h>

// ---------- OLED ----------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET   -1
#define OLED_ADDR    0x3C
#define SDA_PIN      21
#define SCL_PIN      22

// ---------- Ultrasonic ----------
#define TRIG_PIN     18
#define ECHO_PIN     19
#define MAX_DISTANCE_CM 200

// ---------- DHT22 ----------
#define DHT_PIN      4
#define DHT_TYPE     DHT22

// ---------- A7670 ----------
#define MODEM_RX     16   // ESP32 RX2  <- A7670 TXD
#define MODEM_TX     17   // ESP32 TX2  -> A7670 RXD
#define MODEM_BAUD   115200
#define NTP_SERVER   "pool.ntp.org"
#define NTP_TZ_QH    22   // time zone in quarter hours (+5:30 = 22)

// ---------- Timing ----------
#define ULTRA_INTERVAL_MS   200
#define DHT_INTERVAL_MS     2000
#define TIME_SYNC_INTERVAL  600000UL   // re-sync every 10 minutes
#define TIME_RETRY_INTERVAL 30000UL    // retry every 30 s until first success

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHT_PIN, DHT_TYPE);

float distanceCm = -1;
float temperatureC = NAN;
float humidity = NAN;

bool timeValid = false;
bool simReady = false;

unsigned long lastUltra = 0, lastDht = 0, lastSync = 0;

// ---------- Modem helpers ----------
String sendAT(const String &cmd, uint32_t timeout = 1000, const char *expect = "OK") {
  while (Serial2.available()) Serial2.read();
  Serial2.println(cmd);
  String resp;
  unsigned long start = millis();
  while (millis() - start < timeout) {
    while (Serial2.available()) resp += (char)Serial2.read();
    if (resp.indexOf(expect) >= 0 || resp.indexOf("ERROR") >= 0) break;
    delay(5);
  }
  Serial.println(">> " + cmd);
  Serial.println(resp);
  return resp;
}

bool modemAlive() {
  for (int i = 0; i < 5; i++) {
    if (sendAT("AT", 500).indexOf("OK") >= 0) return true;
    delay(500);
  }
  return false;
}

bool waitForNetwork(uint32_t timeoutMs) {
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    String r = sendAT("AT+CEREG?", 1000);   // LTE registration
    if (r.indexOf(",1") >= 0 || r.indexOf(",5") >= 0) return true;
    r = sendAT("AT+CREG?", 1000);           // fallback
    if (r.indexOf(",1") >= 0 || r.indexOf(",5") >= 0) return true;
    delay(2000);
  }
  return false;
}

// Parse +CCLK: "yy/MM/dd,hh:mm:ss+zz" and set the ESP32 system clock
bool setClockFromModem() {
  String r = sendAT("AT+CCLK?", 1500);
  int p = r.indexOf("+CCLK: \"");
  if (p < 0) return false;

  int yy, mo, dd, hh, mi, ss;
  if (sscanf(r.c_str() + p + 8, "%d/%d/%d,%d:%d:%d", &yy, &mo, &dd, &hh, &mi, &ss) != 6)
    return false;
  if (yy < 24) return false;   // modem default/unsynced date, reject

  struct tm t = {};
  t.tm_year = yy + 100;        // years since 1900
  t.tm_mon = mo - 1;
  t.tm_mday = dd;
  t.tm_hour = hh;
  t.tm_min = mi;
  t.tm_sec = ss;
  time_t epoch = mktime(&t);   // default TZ is UTC, so this stores local time as-is

  struct timeval tv = { epoch, 0 };
  settimeofday(&tv, NULL);
  return true;
}

bool syncTime() {
  if (!simReady) {
    if (!modemAlive()) return false;
    sendAT("ATE0");                   // echo off
    String pin = sendAT("AT+CPIN?");
    if (pin.indexOf("READY") < 0) return false;
    sendAT("AT+CTZU=1");              // update time zone/time from network
    if (!waitForNetwork(30000)) return false;
    simReady = true;
  }

  // 1) Try network (NITZ) time
  if (setClockFromModem()) return true;

  // 2) Fall back to NTP through the modem (needs mobile data/APN configured)
  sendAT("AT+CNTP=\"" NTP_SERVER "\"," + String(NTP_TZ_QH));
  sendAT("AT+CNTP", 10000, "+CNTP:");
  return setClockFromModem();
}

// ---------- Sensors ----------
float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;
  float d = duration * 0.0343 / 2.0;
  return (d > MAX_DISTANCE_CM) ? -1 : d;
}

// ---------- Display ----------
void showMessage(const char *msg) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(msg);
  display.display();
}

void drawScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Date + time
  struct tm t;
  time_t now = time(nullptr);
  localtime_r(&now, &t);

  display.setTextSize(1);
  display.setCursor(0, 0);
  if (timeValid) {
    display.printf("%02d/%02d/%04d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
  } else {
    display.print("Syncing time...");
  }
  display.setCursor(104, 0);
  display.print(simReady ? "NET" : "---");

  display.setTextSize(2);
  display.setCursor(0, 12);
  if (timeValid) {
    display.printf("%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
  } else {
    display.print("--:--:--");
  }

  // Temperature + humidity
  display.setTextSize(1);
  display.setCursor(0, 36);
  if (isnan(temperatureC)) display.print("T: --  ");
  else display.printf("T:%.1fC ", temperatureC);
  if (isnan(humidity)) display.print("H: --");
  else display.printf("H:%.0f%%", humidity);

  // Distance
  display.setCursor(0, 48);
  if (distanceCm < 0) display.print("Dist: no echo");
  else display.printf("Dist: %.1f cm", distanceCm);

  display.display();
}

// ---------- Main ----------
void setup() {
  Serial.begin(115200);
  Serial2.begin(MODEM_BAUD, SERIAL_8N1, MODEM_RX, MODEM_TX);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  dht.begin();

  Wire.begin(SDA_PIN, SCL_PIN);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("SSD1306 init failed");
    while (true) delay(1000);
  }

  showMessage("Starting A7670...");
  delay(3000);   // give the modem time to boot

  showMessage("Getting network time...");
  timeValid = syncTime();
  lastSync = millis();
}

void loop() {
  unsigned long now = millis();

  if (now - lastUltra >= ULTRA_INTERVAL_MS) {
    lastUltra = now;
    distanceCm = readDistanceCm();
  }

  if (now - lastDht >= DHT_INTERVAL_MS) {
    lastDht = now;
    float h = dht.readHumidity();
    float tc = dht.readTemperature();
    if (!isnan(h) && !isnan(tc)) {
      humidity = h;
      temperatureC = tc;
    }
  }

  unsigned long interval = timeValid ? TIME_SYNC_INTERVAL : TIME_RETRY_INTERVAL;
  if (now - lastSync >= interval) {
    lastSync = now;
    bool ok = syncTime();
    if (ok) timeValid = true;
  }

  drawScreen();
  delay(100);
}