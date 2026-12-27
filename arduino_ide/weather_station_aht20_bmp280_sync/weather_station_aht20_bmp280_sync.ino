#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_BMP280.h>
#include <WiFi.h>
#include <WiFiManager.h>   // 라이브러리 매니저에서 "WiFiManager by tzapu" 설치 필요
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <stdlib.h>
#include <time.h>
#include <sys/time.h>

// 10분 정각 측정 스케치. 매시 0, 10, 20, 30, 40, 50분에 온도·습도·기압을 측정하고
// 서버가 기기별로 정해 준 지연 뒤에 전송한다.
// 필요 라이브러리:
// - Adafruit SSD1306, Adafruit GFX Library
// - Adafruit AHTX0, Adafruit BMP280 Library
// - Adafruit Unified Sensor, Adafruit BusIO
// - WiFiManager by tzapu
//
// 배선 (ESP32, OLED와 센서는 I2C를 나눈다):
// OLED SSD1306     SDA -> GPIO 21, SCL -> GPIO 22, VCC -> 3.3V, GND -> GND
// AHT20+BMP280 VDD -> 3.3V
// AHT20+BMP280 GND -> GND
// AHT20+BMP280 SDA -> GPIO 4
// AHT20+BMP280 SCL -> GPIO 16
#define SENSOR_SDA 4
#define SENSOR_SCL 16

// ===== OLED 디스플레이 설정 =====
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ===== AHT20 + BMP280 센서 설정 =====
Adafruit_AHTX0 aht;
Adafruit_BMP280 bmp(&Wire1);
bool ahtReady = false;
bool bmpReady = false;
uint8_t bmpAddress = 0;

// ===== 조이스틱 설정 (ESP32 ADC1 핀 사용: Wi-Fi 사용 시에도 안전) =====
#define JOY_VRX 34
#define JOY_VRY 35   // 현재는 미사용 (추후 상하 기능 확장용)
#define JOY_SW  32

#define JOY_CENTER    2048   // ESP32 ADC 12비트(0~4095) 기준 중앙값
#define JOY_THRESHOLD 1200   // 이 값 이상 벗어나야 "기울임"으로 판정
#define JOY_RETURN_BAND 300  // 중앙 근처로 이 값 이내로 돌아오면 "중립"으로 인정

// ===== WiFiManager 인스턴스 =====
WiFiManager wm;
const char* WIFI_AP_NAME = "ESP32-Setup";
const unsigned long WIFI_PORTAL_TIMEOUT = 180;

// ===== Weather Station 플랫폼 전송 설정 =====
// 시트 화면의 토큰만 캡티브 포털에서 입력한다.
// 전송 주소는 아래 고정 주소 뒤에 토큰을 붙여 만든다.
const char* INGEST_BASE_URL = "https://weatherstation.schub.kr/api/ingest/";
// 구글 시트용으로 저장해 둔 값은 쓰지 않도록 저장 공간을 분리했다.
Preferences prefs;
String ingestToken = "";
String senderName = "";
String deviceName = "";
String sensorName = "";
String locationName = "";
String deviceLat = "";
String deviceLng = "";

#define INGEST_TOKEN_MAX_LEN 20
#define SENDER_NAME_MAX_LEN 40
#define DEVICE_NAME_MAX_LEN 40
#define SENSOR_NAME_MAX_LEN 40
#define LOCATION_NAME_MAX_LEN 40
#define LAT_LNG_MAX_LEN 24

char ingestTokenBuffer[INGEST_TOKEN_MAX_LEN] = "";
char senderNameBuffer[SENDER_NAME_MAX_LEN] = "";
char deviceNameBuffer[DEVICE_NAME_MAX_LEN] = "";
char sensorNameBuffer[SENSOR_NAME_MAX_LEN] = "";
char locationNameBuffer[LOCATION_NAME_MAX_LEN] = "";
char latBuffer[LAT_LNG_MAX_LEN] = "";
char lngBuffer[LAT_LNG_MAX_LEN] = "";

WiFiManagerParameter customIngestTokenParam("token", "Token", ingestTokenBuffer, INGEST_TOKEN_MAX_LEN);
WiFiManagerParameter customDeviceNameParam("devicename", "Device Name", deviceNameBuffer, DEVICE_NAME_MAX_LEN);
WiFiManagerParameter customSensorNameParam("sensorname", "Sensor Name", sensorNameBuffer, SENSOR_NAME_MAX_LEN);
WiFiManagerParameter customLocationNameParam("locname", "Location Name", locationNameBuffer, LOCATION_NAME_MAX_LEN);
WiFiManagerParameter customLatParam("lat", "Latitude (e.g. 35.53847)", latBuffer, LAT_LNG_MAX_LEN);
WiFiManagerParameter customLngParam("lng", "Longitude (e.g. 129.31142)", lngBuffer, LAT_LNG_MAX_LEN);
WiFiManagerParameter customSenderNameParam("sendername", "Sender Name", senderNameBuffer, SENDER_NAME_MAX_LEN);

// ===== 화면 상태 정의 =====
enum ScreenState { HOME, MENU, MEASURING, WIFI_CONNECT };
ScreenState currentState = HOME;

const char* menuItems[] = {
  "1. Start Measure",
  "2. WiFi Connect",
  "3. Reboot"
};
const int MENU_COUNT = 3;
int menuIndex = 0;

// ===== 정각 측정과 전송 =====
const long KST_OFFSET_SEC = 9 * 3600;
const time_t MIN_VALID_TIME = 1700000000;
const uint32_t INTERVAL_SEC = 600;
// 정각에서 이만큼 지나 측정 기회를 놓치면 그 회차는 건너뛴다.
const uint32_t MEASURE_GRACE_SEC = 60;

const int BUFFER_SIZE = 144;  // 10분 간격 하루치
const int BATCH_SIZE = 20;
const uint32_t DEFAULT_SEND_WINDOW_SEC = 60;
const uint32_t MAX_SEND_DELAY_SEC = 480;
const uint32_t RETRY_BASE_SEC = 15;
const uint32_t RETRY_MAX_SEC = 600;
const unsigned long WIFI_RETRY_MS = 30000UL;

struct Reading {
  uint32_t measuredAt;
  float temperature;
  float humidity;
  float pressure;
};

Reading buffer[BUFFER_SIZE];
int bufferHead = 0;
int bufferCount = 0;

char deviceId[13] = "";
uint32_t deviceHash = 0;
uint32_t sendDelaySec = 0;

int64_t lastSlot = -1;
bool sendScheduled = false;
unsigned long sendDueAt = 0;
int failCount = 0;
bool serverSynced = false;
bool sendBlocked = false;
bool clockFromServer = false;

bool wifiAutoConnect = false;
bool wifiWasConnected = false;
unsigned long lastWifiAttempt = 0;
unsigned long wifiConnectedAt = 0;

Reading lastReading;
bool hasLastReading = false;
bool sensorError = false;
bool screenDirty = false;

bool lastButtonReading = HIGH;
bool buttonState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long DEBOUNCE_DELAY = 50;
bool buttonClicked = false;

bool joyYNeutral = true;

const unsigned long EXIT_HOLD_DURATION = 3000;
const unsigned long HOLD_DISPLAY_INTERVAL = 100;
bool exitHoldActive = false;
unsigned long exitHoldStart = 0;
unsigned long lastHoldDisplayUpdate = 0;

bool wifiInputArmed = true;

void scanI2CBus(TwoWire& bus, const char* label, const char* emptyHint) {
  Serial.print(label);
  Serial.println(" 장치 검색:");
  int found = 0;
  for (uint8_t address = 1; address < 127; address++) {
    bus.beginTransmission(address);
    if (bus.endTransmission() == 0) {
      Serial.print("  발견: 0x");
      if (address < 16) Serial.print("0");
      Serial.println(address, HEX);
      found++;
    }
  }
  if (found == 0) {
    Serial.print("  장치 없음. ");
    Serial.println(emptyHint);
  }
}

void scanI2C() {
  scanI2CBus(Wire, "OLED I2C(GPIO 21/22)", "SDA(GPIO 21), SCL(GPIO 22), 전원을 확인하세요.");
  scanI2CBus(Wire1, "센서 I2C(GPIO 4/16)", "SDA(GPIO 4), SCL(GPIO 16), 전원을 확인하세요.");
}

bool beginBmp280() {
  if (bmp.begin(0x76)) {
    bmpAddress = 0x76;
    return true;
  }
  if (bmp.begin(0x77)) {
    bmpAddress = 0x77;
    return true;
  }
  bmpAddress = 0;
  return false;
}

bool readSensors(float& temperature, float& humidity, float& pressureHpa) {
  if (!ahtReady || !bmpReady) return false;

  sensors_event_t humidityEvent;
  sensors_event_t tempEvent;
  if (!aht.getEvent(&humidityEvent, &tempEvent)) return false;

  temperature = tempEvent.temperature;
  humidity = humidityEvent.relative_humidity;
  float pressurePa = bmp.readPressure();

  if (isnan(temperature) || isnan(humidity) || isnan(pressurePa) || pressurePa <= 0) {
    return false;
  }

  pressureHpa = pressurePa / 100.0F;
  if (pressureHpa < 300.0F || pressureHpa > 1100.0F) return false;
  if (temperature < -40.0F || temperature > 85.0F) return false;
  if (humidity < 0.0F || humidity > 100.0F) return false;
  return true;
}

void setupDeviceId() {
  uint64_t mac = ESP.getEfuseMac();
  snprintf(deviceId, sizeof(deviceId), "%04X%08X", (uint16_t)(mac >> 32), (uint32_t)mac);

  deviceHash = 2166136261UL;
  for (int i = 0; deviceId[i] != '\0'; i++) {
    deviceHash ^= (uint8_t)deviceId[i];
    deviceHash *= 16777619UL;
  }
  sendDelaySec = deviceHash % DEFAULT_SEND_WINDOW_SEC;
}

void setup() {
  Serial.begin(115200);
  pinMode(JOY_SW, INPUT_PULLUP);
  setupDeviceId();
  setenv("TZ", "KST-9", 1);
  tzset();

  prefs.begin("wscfg", true);
  ingestToken = prefs.getString("token", "");
  senderName = prefs.getString("sender", "");
  deviceName = prefs.getString("devname", "");
  sensorName = prefs.getString("sensor", "");
  locationName = prefs.getString("locname", "");
  deviceLat = prefs.getString("lat", "");
  deviceLng = prefs.getString("lng", "");
  prefs.end();

  wm.addParameter(&customIngestTokenParam);
  wm.addParameter(&customDeviceNameParam);
  wm.addParameter(&customSensorNameParam);
  wm.addParameter(&customLocationNameParam);
  wm.addParameter(&customLatParam);
  wm.addParameter(&customLngParam);
  wm.addParameter(&customSenderNameParam);

  Wire.begin();
  Wire1.begin(SENSOR_SDA, SENSOR_SCL);
  scanI2C();

  ahtReady = aht.begin(&Wire1);
  if (ahtReady) {
    Serial.println("AHT20 초기화 성공 (온도, 습도)");
  } else {
    Serial.println("AHT20 초기화 실패. 주소 0x38과 GPIO 4/16 배선을 확인하세요.");
  }

  bmpReady = beginBmp280();
  if (bmpReady) {
    Serial.print("BMP280 초기화 성공 (기압), 주소 0x");
    Serial.println(bmpAddress, HEX);
  } else {
    Serial.println("BMP280 초기화 실패. 주소 0x76/0x77과 GPIO 4/16 배선을 확인하세요.");
  }

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 OLED 초기화 실패"));
    for (;;);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 20);
  display.println("Initializing...");
  display.display();
  delay(1000);

  if (hasPlatformConfig()) {
    WiFi.mode(WIFI_STA);
    if (wm.getWiFiIsSaved()) {
      startSavedWifi();
      enterMeasuring();
      return;
    }
  }

  currentState = HOME;
  drawHomeScreen();
}

void loop() {
  updateButton();
  int joyYMove = readJoystickY();
  maintainWifi();

  switch (currentState) {
    case HOME:
      if (buttonClicked) {
        currentState = MENU;
        menuIndex = 0;
        drawMenuScreen();
      }
      break;

    case MENU:
      if (joyYMove != 0) {
        menuIndex = (menuIndex + joyYMove + MENU_COUNT) % MENU_COUNT;
        drawMenuScreen();
      }
      if (buttonClicked) {
        handleMenuSelect();
      }
      break;

    case MEASURING:
      if (buttonState == LOW) {
        if (!exitHoldActive) {
          exitHoldActive = true;
          exitHoldStart = millis();
        }
        unsigned long heldTime = millis() - exitHoldStart;
        if (heldTime >= EXIT_HOLD_DURATION) {
          exitHoldActive = false;
          currentState = MENU;
          drawMenuScreen();
        } else if (millis() - lastHoldDisplayUpdate >= HOLD_DISPLAY_INTERVAL) {
          lastHoldDisplayUpdate = millis();
          drawHoldProgress(heldTime);
        }
      } else {
        if (exitHoldActive) {
          exitHoldActive = false;
          screenDirty = true;
        }
        runMeasurement();
        runUpload();
        if (screenDirty) {
          screenDirty = false;
          drawMeasuringScreen();
        }
      }
      break;

    case WIFI_CONNECT: {
      bool wifiConnected = (WiFi.status() == WL_CONNECTED);

      if (!wifiConnected) {
        if (buttonClicked) {
          currentState = MENU;
          drawMenuScreen();
        }
        break;
      }

      if (!wifiInputArmed) {
        if (buttonState == HIGH) {
          wifiInputArmed = true;
        }
        break;
      }

      if (buttonState == LOW) {
        if (!exitHoldActive) {
          exitHoldActive = true;
          exitHoldStart = millis();
        }
        unsigned long heldTime = millis() - exitHoldStart;
        if (heldTime >= EXIT_HOLD_DURATION) {
          exitHoldActive = false;
          resetWiFiCredentials();
        } else if (millis() - lastHoldDisplayUpdate >= HOLD_DISPLAY_INTERVAL) {
          lastHoldDisplayUpdate = millis();
          drawHoldProgress(heldTime);
        }
      } else if (exitHoldActive) {
        exitHoldActive = false;
        currentState = MENU;
        drawMenuScreen();
      }
      break;
    }
  }

  buttonClicked = false;
}

void updateButton() {
  bool reading = digitalRead(JOY_SW);

  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading != buttonState) {
      buttonState = reading;
      if (buttonState == LOW) {
        buttonClicked = true;
      }
    }
  }

  lastButtonReading = reading;
}

int readJoystickY() {
  int yVal = analogRead(JOY_VRX);

  if (joyYNeutral) {
    if (yVal < JOY_CENTER - JOY_THRESHOLD) {
      joyYNeutral = false;
      return -1;
    } else if (yVal > JOY_CENTER + JOY_THRESHOLD) {
      joyYNeutral = false;
      return 1;
    }
  } else {
    if (abs(yVal - JOY_CENTER) < JOY_RETURN_BAND) {
      joyYNeutral = true;
    }
  }
  return 0;
}

void drawWifiStatusIcon() {
  bool connected = (WiFi.status() == WL_CONNECTED);

  const int baseX = SCREEN_WIDTH - 10;
  const int baseY = 7;

  if (connected) {
    const int barWidth = 2;
    const int barGap = 1;
    const int barHeights[3] = {2, 4, 6};
    for (int i = 0; i < 3; i++) {
      int barX = baseX + i * (barWidth + barGap);
      int barH = barHeights[i];
      int barY = baseY - barH;
      display.fillRect(barX, barY, barWidth, barH, SSD1306_WHITE);
    }
  } else {
    display.drawLine(baseX, baseY - 6, baseX + 7, baseY, SSD1306_WHITE);
    display.drawLine(baseX, baseY, baseX + 7, baseY - 6, SSD1306_WHITE);
  }
}

String formatClock(time_t value) {
  struct tm parts;
  localtime_r(&value, &parts);
  char text[6];
  snprintf(text, sizeof(text), "%02d:%02d", parts.tm_hour, parts.tm_min);
  return String(text);
}

void drawHomeScreen() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 12);
  display.println("Weather Station");
  display.setCursor(16, 26);
  display.println("AHT20+BMP280");
  display.setCursor(40, 38);
  display.println("sync");
  display.setCursor(5, 52);
  display.println("Press button: Menu");
  drawWifiStatusIcon();
  display.display();
}

void drawMenuScreen() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("== MENU ==");

  for (int i = 0; i < MENU_COUNT; i++) {
    display.setCursor(0, 14 + i * 12);
    display.print(i == menuIndex ? "> " : "  ");
    display.println(menuItems[i]);
  }
  drawWifiStatusIcon();
  display.display();
}

void handleMenuSelect() {
  switch (menuIndex) {
    case 0:
      if (hasPlatformConfig() && !wifiAutoConnect && WiFi.status() != WL_CONNECTED) {
        WiFi.mode(WIFI_STA);
        if (wm.getWiFiIsSaved()) startSavedWifi();
      }
      enterMeasuring();
      break;

    case 1:
      startWiFiSetup();
      break;

    case 2:
      display.clearDisplay();
      display.setTextSize(1);
      display.setCursor(20, 28);
      display.println("Rebooting...");
      display.display();
      delay(800);
      ESP.restart();
      break;
  }
}

void enterMeasuring() {
  currentState = MEASURING;
  exitHoldActive = false;
  // 다음 10분 정각부터 측정한다.
  time_t now = time(nullptr);
  lastSlot = clockValid(now) ? (int64_t)(now / INTERVAL_SEC) : -1;
  sendBlocked = false;
  if (bufferCount > 0 && !sendScheduled) {
    scheduleSend(sendDelaySec * 1000UL);
  }
  screenDirty = false;
  drawMeasuringScreen();
}

bool clockValid(time_t value) {
  return value > MIN_VALID_TIME;
}

void startSavedWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  wifiAutoConnect = true;
  lastWifiAttempt = millis();
  WiFi.begin();
}

void maintainWifi() {
  bool connected = (WiFi.status() == WL_CONNECTED);

  if (connected && !wifiWasConnected) {
    wifiConnectedAt = millis();
    configTime(KST_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    Serial.print("WiFi 연결됨: ");
    Serial.println(WiFi.localIP().toString());
    // 끊긴 동안 밀린 전송이 한꺼번에 몰리지 않게 다시 분산한다.
    if (sendScheduled && sendDue()) scheduleSend(sendDelaySec * 1000UL);
    screenDirty = true;
  } else if (!connected && wifiWasConnected) {
    lastWifiAttempt = millis();
    Serial.println("WiFi 연결 끊김");
    screenDirty = true;
  }
  wifiWasConnected = connected;

  if (!connected && wifiAutoConnect && millis() - lastWifiAttempt >= WIFI_RETRY_MS) {
    lastWifiAttempt = millis();
    Serial.println("저장된 WiFi로 다시 연결합니다.");
    WiFi.disconnect();
    WiFi.begin();
  }
}

void copyToParam(const String& value, char* buffer, int length, WiFiManagerParameter& param) {
  value.toCharArray(buffer, length);
  param.setValue(buffer, length);
}

void startWiFiSetup() {
  if (WiFi.status() == WL_CONNECTED) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("WIFI SETUP");
    display.println("------------");
    display.setCursor(0, 20);
    display.println("Already connected:");
    display.println(WiFi.SSID());
    display.println(WiFi.localIP().toString());
    display.setCursor(0, 48);
    display.println("Btn:Menu Hold:Reset");
    drawWifiStatusIcon();
    display.display();

    currentState = WIFI_CONNECT;
    wifiInputArmed = false;
    return;
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("WIFI SETUP");
  display.println("------------");
  display.setCursor(0, 16);
  display.println("Connect phone to:");
  display.setCursor(0, 26);
  display.print("  ");
  display.println(WIFI_AP_NAME);
  display.setCursor(0, 40);
  display.println("Open 192.168.4.1");
  display.setCursor(0, 50);
  display.println("if no popup appears");
  drawWifiStatusIcon();
  display.display();

  copyToParam(ingestToken, ingestTokenBuffer, INGEST_TOKEN_MAX_LEN, customIngestTokenParam);
  copyToParam(senderName, senderNameBuffer, SENDER_NAME_MAX_LEN, customSenderNameParam);
  copyToParam(deviceName, deviceNameBuffer, DEVICE_NAME_MAX_LEN, customDeviceNameParam);
  copyToParam(sensorName, sensorNameBuffer, SENSOR_NAME_MAX_LEN, customSensorNameParam);
  copyToParam(locationName, locationNameBuffer, LOCATION_NAME_MAX_LEN, customLocationNameParam);
  copyToParam(deviceLat, latBuffer, LAT_LNG_MAX_LEN, customLatParam);
  copyToParam(deviceLng, lngBuffer, LAT_LNG_MAX_LEN, customLngParam);

  String previousToken = ingestToken;
  wm.setConfigPortalTimeout(WIFI_PORTAL_TIMEOUT);
  bool connected = wm.autoConnect(WIFI_AP_NAME);

  if (connected) {
    String enteredToken = customIngestTokenParam.getValue();
    enteredToken.trim();
    if (enteredToken.length() > 0) ingestToken = enteredToken;

    String enteredSender = customSenderNameParam.getValue();
    enteredSender.trim();
    if (enteredSender.length() > 0) senderName = enteredSender;

    String enteredName = customDeviceNameParam.getValue();
    enteredName.trim();
    if (enteredName.length() > 0) deviceName = enteredName;

    String enteredSensor = customSensorNameParam.getValue();
    enteredSensor.trim();
    if (enteredSensor.length() > 0) sensorName = enteredSensor;

    String enteredLocation = customLocationNameParam.getValue();
    enteredLocation.trim();
    if (enteredLocation.length() > 0) locationName = enteredLocation;

    String enteredLat = customLatParam.getValue();
    enteredLat.trim();
    if (enteredLat.length() > 0) deviceLat = enteredLat;

    String enteredLng = customLngParam.getValue();
    enteredLng.trim();
    if (enteredLng.length() > 0) deviceLng = enteredLng;

    prefs.begin("wscfg", false);
    prefs.putString("token", ingestToken);
    prefs.putString("sender", senderName);
    prefs.putString("devname", deviceName);
    prefs.putString("sensor", sensorName);
    prefs.putString("locname", locationName);
    prefs.putString("lat", deviceLat);
    prefs.putString("lng", deviceLng);
    prefs.end();

    Serial.print("토큰 저장됨: ");
    Serial.println(ingestToken);
    Serial.print("발신자명/기기명/센서명/위치명: ");
    Serial.print(senderName);
    Serial.print(" / ");
    Serial.print(deviceName);
    Serial.print(" / ");
    Serial.print(sensorName);
    Serial.print(" / ");
    Serial.println(locationName);
    Serial.print("위도/경도: ");
    Serial.print(deviceLat);
    Serial.print(", ");
    Serial.println(deviceLng);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("WIFI SETUP");
  display.println("------------");

  if (connected) {
    display.setCursor(0, 20);
    display.println("Connected!");
    display.println(WiFi.SSID());
    display.println(WiFi.localIP().toString());
  } else {
    display.setCursor(0, 20);
    display.println("Setup timed out");
    display.println("or failed.");
    display.println("Try again later.");
  }

  if (connected && hasPlatformConfig()) {
    display.setCursor(0, 56);
    display.println("Starting measure...");
    drawWifiStatusIcon();
    display.display();

    if (previousToken != ingestToken) {
      bufferHead = 0;
      bufferCount = 0;
    }
    serverSynced = false;
    sendScheduled = false;
    failCount = 0;
    wifiAutoConnect = true;
    WiFi.setAutoReconnect(true);
    maintainWifi();
    delay(1500);
    enterMeasuring();
    return;
  }

  display.setCursor(0, 56);
  display.println("Press button: Menu");
  drawWifiStatusIcon();
  display.display();

  currentState = WIFI_CONNECT;
  wifiInputArmed = false;
}

void resetWiFiCredentials() {
  wifiAutoConnect = false;
  wm.resetSettings();
  wifiWasConnected = false;

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("WIFI SETUP");
  display.println("------------");
  display.setCursor(0, 24);
  display.println("WiFi info erased.");
  display.println("Set up again from");
  display.println("the menu.");
  display.setCursor(0, 56);
  display.println("Press button: Menu");
  drawWifiStatusIcon();
  display.display();
}

void drawHoldProgress(unsigned long heldTime) {
  int barWidth = map(heldTime, 0, EXIT_HOLD_DURATION, 0, SCREEN_WIDTH - 2);
  barWidth = constrain(barWidth, 0, SCREEN_WIDTH - 2);

  display.fillRect(0, 59, SCREEN_WIDTH, 5, SSD1306_BLACK);
  display.drawRect(0, 59, SCREEN_WIDTH, 5, SSD1306_WHITE);
  if (barWidth > 0) {
    display.fillRect(1, 60, barWidth, 3, SSD1306_WHITE);
  }
  display.display();
}

String jsonEscape(const String& value) {
  String out;
  out.reserve(value.length() + 4);
  for (unsigned int i = 0; i < value.length(); i++) {
    char c = value.charAt(i);
    if (c == '"' || c == '\\') out += '\\';
    if (c == '\n' || c == '\r') continue;
    out += c;
  }
  return out;
}

bool isDecimal(const String& value) {
  if (value.length() == 0) return false;
  char* end = nullptr;
  strtod(value.c_str(), &end);
  return end != value.c_str() && *end == '\0';
}

bool hasPlatformConfig() {
  return ingestToken.length() > 0 && senderName.length() > 0 && deviceName.length() > 0 &&
         sensorName.length() > 0 && locationName.length() > 0 && isDecimal(deviceLat) && isDecimal(deviceLng);
}

void scheduleSend(unsigned long delayMs) {
  sendScheduled = true;
  sendDueAt = millis() + delayMs;
}

bool sendDue() {
  return sendScheduled && (long)(millis() - sendDueAt) >= 0;
}

void pushReading(uint32_t measuredAt, float temp, float humi, float pressure) {
  int index = (bufferHead + bufferCount) % BUFFER_SIZE;
  if (bufferCount == BUFFER_SIZE) {
    bufferHead = (bufferHead + 1) % BUFFER_SIZE;
  } else {
    bufferCount++;
  }
  buffer[index].measuredAt = measuredAt;
  buffer[index].temperature = temp;
  buffer[index].humidity = humi;
  buffer[index].pressure = pressure;
}

void dropReadings(int count) {
  if (count > bufferCount) count = bufferCount;
  bufferHead = (bufferHead + count) % BUFFER_SIZE;
  bufferCount -= count;
}

bool readJsonNumber(const String& body, const char* key, long& out) {
  String pattern = String("\"") + key + "\":";
  int at = body.indexOf(pattern);
  if (at < 0) return false;
  const char* start = body.c_str() + at + pattern.length();
  char* end = nullptr;
  long value = strtol(start, &end, 10);
  if (end == start) return false;
  out = value;
  return true;
}

void applyServerTime(long serverTime) {
  if (!clockValid((time_t)serverTime)) return;
  time_t now = time(nullptr);
  long drift = (long)(now - (time_t)serverTime);
  if (drift < 0) drift = -drift;

  // NTP가 막힌 망에서는 서버 시각으로 시계를 맞춘다.
  if (!clockValid(now) || (clockFromServer && drift > 3) || drift > 60) {
    struct timeval tv;
    tv.tv_sec = (time_t)serverTime;
    tv.tv_usec = 0;
    settimeofday(&tv, nullptr);
    clockFromServer = true;
    Serial.println("서버 시각으로 시계를 맞췄습니다.");
  }
}

String buildPayload(int count) {
  String payload;
  payload.reserve(320 + count * 80);
  payload += "{\"deviceId\":\"";
  payload += deviceId;
  payload += "\",\"deviceName\":\"" + jsonEscape(deviceName) +
             "\",\"sensorName\":\"" + jsonEscape(sensorName) +
             "\",\"locationName\":\"" + jsonEscape(locationName) +
             "\",\"latitude\":" + deviceLat +
             ",\"longitude\":" + deviceLng +
             ",\"senderName\":\"" + jsonEscape(senderName) +
             "\",\"readings\":[";

  for (int i = 0; i < count; i++) {
    const Reading& reading = buffer[(bufferHead + i) % BUFFER_SIZE];
    if (i > 0) payload += ',';
    payload += "{\"measuredAt\":";
    payload += String(reading.measuredAt);
    payload += ",\"temperature\":" + String(reading.temperature, 1) +
               ",\"humidity\":" + String(reading.humidity, 1) +
               ",\"pressure\":" + String(reading.pressure, 1) + "}";
  }
  payload += "]}";
  return payload;
}

void scheduleRetry(long retryAfterSec) {
  failCount++;
  int shift = failCount - 1;
  if (shift > 6) shift = 6;
  uint32_t waitSec = RETRY_BASE_SEC << shift;
  if (retryAfterSec > 0 && (uint32_t)retryAfterSec > waitSec) waitSec = (uint32_t)retryAfterSec;
  if (waitSec > RETRY_MAX_SEC) waitSec = RETRY_MAX_SEC;
  // 기기별 지연을 더해 여러 기기가 동시에 재시도하지 않게 한다.
  waitSec += sendDelaySec % 30;
  Serial.print(waitSec);
  Serial.println("초 뒤 다시 전송합니다.");
  scheduleSend(waitSec * 1000UL);
}

// 버퍼가 비어 있으면 빈 묶음을 보내 전송 지연과 서버 시각만 받는다.
void sendToPlatform() {
  int count = bufferCount < BATCH_SIZE ? bufferCount : BATCH_SIZE;
  String url = String(INGEST_BASE_URL) + ingestToken;
  WiFiClientSecure secureClient;
  secureClient.setInsecure();
  HTTPClient http;

  if (!http.begin(secureClient, url)) {
    Serial.println("플랫폼 전송: HTTP 연결 시작 실패");
    scheduleRetry(0);
    return;
  }

  const char* headers[] = { "Retry-After" };
  http.collectHeaders(headers, 1);
  http.setTimeout(8000);
  http.addHeader("Content-Type", "application/json");

  int httpCode = http.POST(buildPayload(count));
  String response = httpCode > 0 ? http.getString() : String("");
  long retryAfter = httpCode > 0 ? http.header("Retry-After").toInt() : 0;
  String errorText = httpCode <= 0 ? http.errorToString(httpCode) : String("");
  http.end();

  long value = 0;
  if (readJsonNumber(response, "serverTime", value)) applyServerTime(value);

  if (httpCode >= 200 && httpCode < 300) {
    if (readJsonNumber(response, "sendDelaySec", value) && value >= 0) {
      sendDelaySec = (uint32_t)value > MAX_SEND_DELAY_SEC ? MAX_SEND_DELAY_SEC : (uint32_t)value;
    }
    serverSynced = true;
    failCount = 0;
    dropReadings(count);
    Serial.print("플랫폼 전송 완료 (");
    Serial.print(count);
    Serial.print("건, 지연 ");
    Serial.print(sendDelaySec);
    Serial.println("초)");

    if (bufferCount > 0) {
      scheduleSend(2000UL + (deviceHash % 3000));
    } else {
      sendScheduled = false;
    }
    return;
  }

  if (httpCode > 0) {
    Serial.print("플랫폼 전송 거절 (");
    Serial.print(httpCode);
    Serial.print(") ");
    Serial.println(response);
  } else {
    Serial.print("플랫폼 전송 실패: ");
    Serial.println(errorText);
  }

  if (httpCode == 409) {
    // 시계가 앞서 미래로 기록된 값은 버리고 다음 정각부터 다시 측정한다.
    time_t now = time(nullptr);
    while (bufferCount > 0 && buffer[bufferHead].measuredAt > (uint32_t)now + 60) dropReadings(1);
    int kept = 0;
    while (kept < bufferCount && buffer[(bufferHead + kept) % BUFFER_SIZE].measuredAt <= (uint32_t)now + 60) kept++;
    bufferCount = kept;
    lastSlot = clockValid(now) ? (int64_t)(now / INTERVAL_SEC) : -1;
    scheduleRetry(0);
    return;
  }

  if (httpCode == 400 || httpCode == 413) {
    // 다시 보내도 거절될 묶음은 버린다.
    dropReadings(count);
    if (count == 0) {
      sendBlocked = true;
      sendScheduled = false;
    } else {
      scheduleRetry(0);
    }
    return;
  }

  if (httpCode == 403 || httpCode == 404) {
    // 토큰 문제는 다음 측정 때 다시 확인한다.
    sendBlocked = true;
    sendScheduled = false;
    return;
  }

  scheduleRetry(retryAfter);
}

void runUpload() {
  if (WiFi.status() != WL_CONNECTED || !hasPlatformConfig() || sendBlocked) return;

  if (!sendScheduled && !serverSynced) {
    bool valid = clockValid(time(nullptr));
    // 시계가 없으면 NTP를 잠시 기다린 뒤 서버 시각을 받는다.
    uint32_t waitSec = valid ? sendDelaySec : 10 + deviceHash % 20;
    unsigned long elapsed = millis() - wifiConnectedAt;
    unsigned long waitMs = waitSec * 1000UL;
    scheduleSend(elapsed >= waitMs ? 0 : waitMs - elapsed);
  }

  if (!sendDue()) return;
  if (bufferCount == 0 && serverSynced) {
    sendScheduled = false;
    return;
  }
  sendToPlatform();
  screenDirty = true;
}

void runMeasurement() {
  time_t now = time(nullptr);
  if (!clockValid(now)) return;

  int64_t slot = now / INTERVAL_SEC;
  if (lastSlot < 0 || slot < lastSlot) {
    lastSlot = slot;
    screenDirty = true;
    return;
  }
  if (slot == lastSlot) return;
  lastSlot = slot;
  screenDirty = true;

  uint32_t measuredAt = (uint32_t)(slot * INTERVAL_SEC);
  uint32_t late = (uint32_t)now - measuredAt;
  if (late > MEASURE_GRACE_SEC) {
    Serial.println("측정 시각을 놓쳐 이번 회차를 건너뜁니다.");
    return;
  }

  float h = NAN;
  float t = NAN;
  float p = NAN;
  if (!readSensors(t, h, p)) {
    Serial.println("AHT20 또는 BMP280 값을 읽어올 수 없습니다.");
    sensorError = true;
    return;
  }

  sensorError = false;
  hasLastReading = true;
  lastReading.measuredAt = measuredAt;
  lastReading.temperature = t;
  lastReading.humidity = h;
  lastReading.pressure = p;

  Serial.print(formatClock(measuredAt));
  Serial.print(" 온도: ");
  Serial.print(t);
  Serial.print(" °C | 습도: ");
  Serial.print(h);
  Serial.print(" % | 기압: ");
  Serial.print(p);
  Serial.println(" hPa");

  if (!hasPlatformConfig()) {
    Serial.println("플랫폼 전송 생략: 토큰, 발신자명, 기기명, 센서명, 위치명, 위도, 경도를 WiFi 설정에서 입력하세요.");
    return;
  }

  pushReading(measuredAt, t, h, p);
  sendBlocked = false;
  if (failCount > 0 && sendScheduled) return;

  uint32_t waitSec = sendDelaySec > late ? sendDelaySec - late : 0;
  unsigned long waitMs = waitSec * 1000UL;
  if (sendScheduled && (long)(sendDueAt - (millis() + waitMs)) < 0) return;
  scheduleSend(waitMs);
}

void drawMeasuringScreen() {
  time_t now = time(nullptr);
  bool valid = clockValid(now);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  if (valid) {
    uint32_t next = (uint32_t)((now / INTERVAL_SEC + 1) * INTERVAL_SEC);
    display.print("Next ");
    display.print(formatClock(next));
  } else {
    display.print("TEMP HUMI PRES");
  }

  if (sensorError) {
    display.setCursor(0, 18);
    display.println("Sensor Read Error!");
    display.setCursor(0, 30);
    display.println("Check I2C wiring");
  } else if (hasLastReading) {
    display.setTextSize(2);
    display.setCursor(0, 12);
    display.print("T ");
    display.print(lastReading.temperature, 1);
    display.write(167);
    display.print("C");

    display.setCursor(0, 30);
    display.print("H ");
    display.print(lastReading.humidity, 1);
    display.println("%");

    display.setTextSize(1);
    display.setCursor(0, 46);
    display.print("P ");
    display.print(lastReading.pressure, 1);
    display.print(" hPa");
  } else {
    display.setCursor(0, 18);
    if (!hasPlatformConfig()) {
      display.println("Setup required");
      display.setCursor(0, 30);
      display.println("Use WiFi Connect");
    } else if (WiFi.status() != WL_CONNECTED && !valid) {
      display.println("Connecting WiFi...");
    } else if (!valid) {
      display.println("Syncing time...");
    } else {
      display.println("Waiting for next");
      display.setCursor(0, 30);
      display.println("10-minute mark");
    }
  }

  display.setTextSize(1);
  display.setCursor(0, 56);
  if (sendBlocked) {
    display.print("Send error ");
    display.print(bufferCount);
  } else if (bufferCount > 0) {
    display.print("Queued ");
    display.print(bufferCount);
  } else {
    display.print("Hold 3s: Menu");
  }

  drawWifiStatusIcon();
  display.display();
}
