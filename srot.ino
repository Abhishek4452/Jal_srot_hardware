
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <time.h>
#include <sys/time.h>

// ==================================================
// OLED CONFIGURATION
// ==================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET   -1
#define OLED_ADDR    0x3C

#define SDA_PIN 21
#define SCL_PIN 22

// ==================================================
// ULTRASONIC SENSOR
// ==================================================

#define TRIG_PIN 18
#define ECHO_PIN 19

#define MAX_DISTANCE_CM 200

// ==================================================
// DHT22
// ==================================================

#define DHT_PIN 4
#define DHT_TYPE DHT22

// ==================================================
// A7670C MODEM
// ==================================================

#define MODEM_RX 16
#define MODEM_TX 17
#define MODEM_BAUD 115200

// Change this APN according to your SIM operator.
// Airtel India: airtelgprs.com

const char* APN = "airtelgprs.com";

// ==================================================
// BACKEND CONFIGURATION
// ==================================================

// IMPORTANT:
// Use a publicly accessible server address.
// A private LAN IP or localhost will not work
// directly through the cellular network.

const char* API_URL =
  "https://jalshrot-backend.vercel.app:443/api/hardware/readings";

const char* HARDWARE_API_KEY =
  "76704452";

const char* SOURCE_ID =
  "6b12c67d1a1516f5e9de3a79";

const char* DEVICE_ID =
  "2300103";

// ==================================================
// TIME CONFIGURATION
// ==================================================

#define NTP_SERVER "pool.ntp.org"
#define NTP_TZ_QH 22

// ==================================================
// INTERVALS
// ==================================================

#define ULTRA_INTERVAL_MS 200
#define DHT_INTERVAL_MS 2000

#define UPLOAD_INTERVAL_MS 30000UL

#define TIME_SYNC_INTERVAL      600000UL  // 10 min
#define TIME_RETRY_INTERVAL     30000UL   // 30 s
#define NETWORK_RETRY_INTERVAL  30000UL   // 30 s

// ==================================================
// OBJECTS
// ==================================================

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

DHT dht(DHT_PIN, DHT_TYPE);

// ==================================================
// GLOBAL VARIABLES
// ==================================================

float distanceCm = -1;
float temperatureC = NAN;
float humidity = NAN;

bool timeValid = false;
bool simReady = false;
bool networkReady = false;
bool dataReady = false;

unsigned long lastUltra = 0;
unsigned long lastDht = 0;
unsigned long lastUpload = 0;
unsigned long lastSync = 0;
unsigned long lastNetworkCheck = 0;

// ==================================================
// MODEM RESPONSE HANDLING
// ==================================================

String readModem(uint32_t timeout, const char* expected = "OK") {

  String response = "";
  unsigned long start = millis();

  while (millis() - start < timeout) {

    while (Serial2.available()) {
      response += (char)Serial2.read();
    }

    if (response.indexOf(expected) >= 0 ||
        response.indexOf("ERROR") >= 0) {
      break;
    }

    delay(5);
  }

  return response;
}

String sendAT(
  const String &cmd,
  uint32_t timeout = 2000,
  const char* expected = "OK"
) {

  while (Serial2.available()) {
    Serial2.read();
  }

  Serial2.println(cmd);

  Serial.println(">> " + cmd);

  String response = readModem(timeout, expected);

  Serial.println(response);

  return response;
}

// ==================================================
// MODEM INITIALIZATION
// ==================================================

bool modemAlive() {

  for (int i = 0; i < 5; i++) {

    String r = sendAT("AT", 1000);

    if (r.indexOf("OK") >= 0) {
      return true;
    }

    delay(500);
  }

  return false;
}

// ==================================================
// SIM CHECK
// ==================================================

bool checkSIM() {

  String r = sendAT("AT+CPIN?", 2000);

  if (r.indexOf("READY") >= 0) {

    simReady = true;

    Serial.println("SIM READY");

    return true;
  }

  simReady = false;

  Serial.println("SIM NOT READY");

  return false;
}

// ==================================================
// NETWORK REGISTRATION
// ==================================================

bool waitForNetwork(uint32_t timeoutMs) {

  unsigned long start = millis();

  while (millis() - start < timeoutMs) {

    String r = sendAT("AT+CEREG?", 2000);

    if (r.indexOf(",1") >= 0 ||
        r.indexOf(",5") >= 0) {

      networkReady = true;

      Serial.println("LTE NETWORK REGISTERED");

      return true;
    }

    r = sendAT("AT+CREG?", 2000);

    if (r.indexOf(",1") >= 0 ||
        r.indexOf(",5") >= 0) {

      networkReady = true;

      Serial.println("NETWORK REGISTERED");

      return true;
    }

    delay(2000);
  }

  networkReady = false;

  Serial.println("NETWORK REGISTRATION FAILED");

  return false;
}

// ==================================================
// MOBILE DATA CONFIGURATION
// ==================================================

bool setupMobileData() {

  Serial.println("Configuring mobile data...");

  // Configure PDP context
  String r = sendAT(
    String("AT+CGDCONT=1,\"IP\",\"") +
    APN + "\"",
    3000
  );

  if (r.indexOf("ERROR") >= 0) {
    return false;
  }

  // Attach to packet service
  r = sendAT("AT+CGATT=1", 10000);

  if (r.indexOf("ERROR") >= 0) {
    return false;
  }

  // Activate PDP context
  r = sendAT("AT+CGACT=1,1", 15000);

  if (r.indexOf("ERROR") >= 0) {

    // Check whether context is already active
    r = sendAT("AT+CGACT?", 3000);

    if (r.indexOf("+CGACT: 1,1") < 0) {
      return false;
    }
  }

  Serial.println("MOBILE DATA CONFIGURED");

  dataReady = true;

  return true;
}

// ==================================================
// COMPLETE NETWORK INITIALIZATION
// ==================================================

bool initializeNetwork() {

  Serial.println("\nInitializing A7670C...");

  dataReady = false;
  networkReady = false;
  simReady = false;

  if (!modemAlive()) {
    Serial.println("MODEM NOT RESPONDING");
    return false;
  }

  sendAT("ATE0");

  if (!checkSIM()) {
    return false;
  }

  sendAT("AT+CTZU=1");

  if (!waitForNetwork(60000)) {
    return false;
  }

  if (!setupMobileData()) {
    Serial.println("MOBILE DATA FAILED");
    return false;
  }

  // Useful diagnostics: is packet data attached and did we get an IP?
  sendAT("AT+CGATT?", 2000);
  String pdp = sendAT("AT+CGPADDR=1", 3000);

  if (pdp.indexOf("+CGPADDR: 1,") < 0 || pdp.indexOf("0.0.0.0") >= 0) {
    Serial.println("WARNING: PDP context has no IP address. Check APN/SIM data.");
  }

  sendAT("AT+CSQ", 2000);

  Serial.println("A7670C INTERNET READY");

  return true;
}

// ==================================================
// CLOCK SYNCHRONIZATION
// ==================================================

bool setClockFromModem() {

  String r = sendAT("AT+CCLK?", 2000);

  int p = r.indexOf("+CCLK: \"");

  if (p < 0) {
    return false;
  }

  int yy, mo, dd, hh, mi, ss;

  if (sscanf(
    r.c_str() + p + 8,
    "%d/%d/%d,%d:%d:%d",
    &yy, &mo, &dd, &hh, &mi, &ss
  ) != 6) {
    return false;
  }

  if (yy < 24) {
    return false;
  }

  struct tm t = {};

  t.tm_year = yy + 100;
  t.tm_mon = mo - 1;
  t.tm_mday = dd;
  t.tm_hour = hh;
  t.tm_min = mi;
  t.tm_sec = ss;

  time_t epoch = mktime(&t);

  struct timeval tv = { epoch, 0 };

  settimeofday(&tv, NULL);

  return true;
}

bool syncTime() {

  if (!simReady || !networkReady) {
    return false;
  }

  // First try network-provided time
  if (setClockFromModem()) {
    Serial.println("TIME UPDATED FROM MODEM");
    return true;
  }

  // NTP fallback through cellular data
  sendAT(
    String("AT+CNTP=\"") +
    NTP_SERVER + "\"," + String(NTP_TZ_QH),
    3000
  );

  sendAT("AT+CNTP", 15000);

  return setClockFromModem();
}

// ==================================================
// ULTRASONIC SENSOR
// ==================================================

float readDistanceCm() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(
    ECHO_PIN,
    HIGH,
    30000
  );

  if (duration == 0) {
    return -1;
  }

  float distance = duration * 0.0343 / 2.0;

  if (distance <= 0 || distance > MAX_DISTANCE_CM) {
    return -1;
  }

  return distance;
}

// ==================================================
// HTTP POST USING A7670C
// ==================================================

bool pushDistance(float distance) {

  Serial.println("\n[UPLOAD] pushDistance() called");
  Serial.print("[UPLOAD] dataReady=");
  Serial.print(dataReady);
  Serial.print(" networkReady=");
  Serial.print(networkReady);
  Serial.print(" simReady=");
  Serial.println(simReady);

  if (!dataReady || !networkReady) {

    Serial.println("INTERNET NOT READY");

    return false;
  }

  Serial.println("\nUploading ultrasonic distance...");

  // Construct JSON
  char body[300];

  snprintf(
    body,
    sizeof(body),
    "{\"sourceId\":\"%s\","
    "\"deviceId\":\"%s\","
    "\"height\":%.1f,"
    "\"unit\":\"cm\"}",
    SOURCE_ID,
    DEVICE_ID,
    distance
  );

  Serial.println("JSON DATA:");
  Serial.println(body);

  // Initialize HTTP service
  String r = sendAT("AT+HTTPINIT", 3000);

  if (r.indexOf("ERROR") >= 0) {
    sendAT("AT+HTTPTERM", 2000);
    r = sendAT("AT+HTTPINIT", 3000);

    if (r.indexOf("ERROR") >= 0) {
      return false;
    }
  }

  // A76XX HTTPS setup. A7670 uses the SSL-context API, not the old
  // SIM800-style AT+HTTPSSL command.
  //   sslversion 4      = allow TLS 1.0/1.1/1.2 (Vercel will pick TLS 1.2)
  //   authmode 0        = do not verify the server certificate (test mode)
  //   ignorelocaltime 1 = don't fail if the module clock is wrong
  //   enableSNI 1       = required by Vercel and most modern HTTPS hosts
  sendAT("AT+CSSLCFG=\"sslversion\",0,4", 2000);
  sendAT("AT+CSSLCFG=\"authmode\",0,0", 2000);
  sendAT("AT+CSSLCFG=\"ignorelocaltime\",0,1", 2000);
  sendAT("AT+CSSLCFG=\"enableSNI\",0,1", 2000);

  // Tell the HTTP stack to use SSL context 0.
  r = sendAT("AT+HTTPPARA=\"SSLCFG\",0", 2000);

  if (r.indexOf("ERROR") >= 0) {
    Serial.println("WARNING: could not select SSL context 0");
  }

  // Configure PDP context
  r = sendAT("AT+HTTPPARA=\"CID\",1", 2000);

  if (r.indexOf("ERROR") >= 0) {
    sendAT("AT+HTTPTERM");
    return false;
  }

  // Vercel can be slow on a cold start; allow more time to connect and read.
  sendAT("AT+HTTPPARA=\"CONNECTTO\",120", 2000);
  sendAT("AT+HTTPPARA=\"RECVTO\",60", 2000);

  // Configure backend URL
  r = sendAT(
    String("AT+HTTPPARA=\"URL\",\"") +
    API_URL + "\"",
    3000
  );

  if (r.indexOf("ERROR") >= 0) {
    sendAT("AT+HTTPTERM");
    return false;
  }

  // Configure JSON content type
  r = sendAT(
    "AT+HTTPPARA=\"CONTENT\",\"application/json\"",
    2000
  );

  if (r.indexOf("ERROR") >= 0) {
    sendAT("AT+HTTPTERM");
    return false;
  }

  // Configure API key header
  r = sendAT(
    String("AT+HTTPPARA=\"USERDATA\",\"x-api-key: ") +
    HARDWARE_API_KEY + "\"",
    3000
  );

  if (r.indexOf("ERROR") >= 0) {
    sendAT("AT+HTTPTERM");
    return false;
  }

  // Send JSON body
  int bodyLength = strlen(body);

  r = sendAT(
    String("AT+HTTPDATA=") +
    String(bodyLength) + ",10000",
    5000,
    "DOWNLOAD"
  );

  if (r.indexOf("DOWNLOAD") < 0) {
    Serial.println("HTTP DATA DOWNLOAD FAILED");
    sendAT("AT+HTTPTERM");
    return false;
  }

  // Send actual JSON data
  Serial2.print(body);

  r = readModem(15000, "OK");

  Serial.println("HTTP BODY RESPONSE:");
  Serial.println(r);

  if (r.indexOf("OK") < 0) {
    sendAT("AT+HTTPTERM");
    return false;
  }

  // Start HTTP POST. The +HTTPACTION URC can arrive in the same read as the
  // "OK" reply, so keep whatever sendAT() already received.
  r = sendAT("AT+HTTPACTION=1", 3000);

  if (r.indexOf("+HTTPACTION:") < 0) {
    r += readModem(60000, "+HTTPACTION:");
  }

  // Give the modem a moment to finish the URC line, then drain any remaining
  // bytes (the status code can arrive in a later chunk).
  delay(300);
  while (Serial2.available()) {
    r += (char)Serial2.read();
  }

  Serial.println("HTTP ACTION RESULT:");
  Serial.println(r);

  // Expected format:
  // +HTTPACTION: 1,200,xx

  int actionPos = r.indexOf("+HTTPACTION:");

  int statusCode = -1;

  if (actionPos >= 0) {

    int firstComma = r.indexOf(',', actionPos);
    int secondComma = r.indexOf(',', firstComma + 1);

    if (firstComma >= 0 && secondComma >= 0) {

      statusCode = r.substring(
        firstComma + 1,
        secondComma
      ).toInt();
    }
  }

  Serial.print("HTTP STATUS: ");
  Serial.println(statusCode);

  // Quick hints for the most common failures.
  if (statusCode == 401) {
    Serial.println("HINT: x-api-key header missing or rejected");
  } else if (statusCode == 404) {
    Serial.println("HINT: deviceId/sourceId does not match a water source");
  } else if (statusCode == 605 || statusCode == 606 || statusCode == 719) {
    Serial.println("HINT: TLS handshake/certificate failed");
  } else if (statusCode == 713) {
    Serial.println("HINT: DNS failed - check APN/mobile data");
  } else if (statusCode == 714 || statusCode == 715 || statusCode == 0 ||
             statusCode == -1) {
    Serial.println("HINT: no HTTP response - check APN/data/TLS");
  }

  // Read backend response
  if (statusCode >= 200 && statusCode < 300) {

    r = sendAT("AT+HTTPREAD", 10000);

    Serial.println("BACKEND RESPONSE:");
    Serial.println(r);
  }

  sendAT("AT+HTTPTERM", 3000);

  if (statusCode >= 200 && statusCode < 300) {

    Serial.println("DATA UPLOAD SUCCESS");

    return true;
  }

  Serial.println("DATA UPLOAD FAILED");

  return false;
}

// ==================================================
// OLED MESSAGE
// ==================================================

void showMessage(const char* msg) {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.println(msg);

  display.display();
}

// ==================================================
// OLED DISPLAY
// ==================================================

void drawScreen() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  struct tm t;

  time_t now = time(nullptr);

  localtime_r(&now, &t);

  // DATE
  display.setTextSize(1);
  display.setCursor(0, 0);

  if (timeValid) {

    display.printf(
      "%02d/%02d/%04d",
      t.tm_mday,
      t.tm_mon + 1,
      t.tm_year + 1900
    );

  } else {

    display.print("Syncing time...");
  }

  // NETWORK STATUS
  display.setCursor(104, 0);

  if (dataReady) {
    display.print("4G");
  } else {
    display.print("---");
  }

  // TIME
  display.setTextSize(2);
  display.setCursor(0, 12);

  if (timeValid) {

    display.printf(
      "%02d:%02d:%02d",
      t.tm_hour,
      t.tm_min,
      t.tm_sec
    );

  } else {

    display.print("--:--:--");
  }

  // TEMPERATURE + HUMIDITY
  display.setTextSize(1);
  display.setCursor(0, 36);

  if (isnan(temperatureC)) {
    display.print("T: --  ");
  } else {
    display.printf("T:%.1fC ", temperatureC);
  }

  if (isnan(humidity)) {
    display.print("H: --");
  } else {
    display.printf("H:%.0f%%", humidity);
  }

  // ULTRASONIC DISTANCE
  display.setCursor(0, 48);

  if (distanceCm < 0) {

    display.print("Dist: no echo");

  } else {

    display.printf(
      "Dist: %.1f cm",
      distanceCm
    );
  }

  display.display();
}

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  Serial2.begin(
    MODEM_BAUD,
    SERIAL_8N1,
    MODEM_RX,
    MODEM_TX
  );

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  dht.begin();

  Wire.begin(SDA_PIN, SCL_PIN);

  if (!display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDR
  )) {

    Serial.println("SSD1306 INIT FAILED");

    while (true) {
      delay(1000);
    }
  }

  showMessage("Starting A7670C...");

  delay(3000);

  showMessage("Registering network...");

  bool connected = initializeNetwork();

  if (connected) {

    showMessage("Synchronizing time...");

    timeValid = syncTime();

  } else {

    showMessage("Network unavailable");
  }

  lastSync = millis();
  lastNetworkCheck = millis();

  // Trigger the first upload on the very next loop instead of waiting 30 s.
  lastUpload = millis() - UPLOAD_INTERVAL_MS;

  Serial.println("\nSYSTEM INITIALIZED");
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {

  unsigned long now = millis();

  // 1. ULTRASONIC READING
  if (now - lastUltra >= ULTRA_INTERVAL_MS) {

    lastUltra = now;

    distanceCm = readDistanceCm();

    Serial.print("Distance: ");

    if (distanceCm >= 0) {

      Serial.print(distanceCm);
      Serial.println(" cm");

    } else {

      Serial.println("No Echo");
    }
  }

  // 2. DHT22 READING
  if (now - lastDht >= DHT_INTERVAL_MS) {

    lastDht = now;

    float h = dht.readHumidity();
    float tc = dht.readTemperature();

    if (!isnan(h) && !isnan(tc)) {

      humidity = h;
      temperatureC = tc;

      Serial.print("Temperature: ");
      Serial.print(temperatureC);
      Serial.println(" C");

      Serial.print("Humidity: ");
      Serial.print(humidity);
      Serial.println(" %");
    }
  }

  // 3. NETWORK RECOVERY
  if (!dataReady &&
      now - lastNetworkCheck >= NETWORK_RETRY_INTERVAL) {

    lastNetworkCheck = now;

    Serial.println("Retrying network...");

    initializeNetwork();

    if (dataReady && !timeValid) {
      timeValid = syncTime();
    }
  }

  // 4. PERIODIC TIME SYNCHRONIZATION
  unsigned long syncInterval = timeValid
    ? TIME_SYNC_INTERVAL
    : TIME_RETRY_INTERVAL;

  if (dataReady &&
      now - lastSync >= syncInterval) {

    lastSync = now;

    if (syncTime()) {
      timeValid = true;
    }
  }

  // 5. UPLOAD ULTRASONIC DISTANCE ONLY
  if (now - lastUpload >= UPLOAD_INTERVAL_MS) {

    lastUpload = now;

    if (distanceCm >= 0) {

      pushDistance(distanceCm);

    } else {

      Serial.println(
        "Invalid ultrasonic reading. Upload skipped."
      );
    }
  }

  // 6. OLED DISPLAY
  drawScreen();

  delay(100);
}
