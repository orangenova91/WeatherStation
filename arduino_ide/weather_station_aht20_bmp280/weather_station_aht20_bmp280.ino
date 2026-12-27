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

// 시험용 스케치. 기존 DHT11용 weather_station.ino는 그대로 둔다.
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
enum ScreenState { HOME, MENU, MEASURING, SET_INTERVAL, WIFI_CONNECT };
ScreenState currentState = HOME;

const char* menuItems[] = {
  "1. Start Measure",
  "2. Set Interval",
  "3. WiFi Connect",
  "4. Reboot"
};
const int MENU_COUNT = 4;
int menuIndex = 0;

// 측정 주기이자 플랫폼 전송 주기. 전원 재시작 시 10분으로 돌아간다.
unsigned long measureInterval = 600000UL;
const unsigned long MIN_INTERVAL = 60000UL;
const unsigned long MAX_INTERVAL = 3600000UL;
const unsigned long INTERVAL_STEP = 60000UL;

unsigned long lastMeasureTime = 0;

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
  return true;
}

void setup() {
  Serial.begin(115200);
  pinMode(JOY_SW, INPUT_PULLUP);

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

  currentState = HOME;
  drawHomeScreen();
}

void loop() {
  updateButton();
  int joyYMove = readJoystickY();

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
          drawHoldProgress(0);
        }
        runMeasurement();
      }
      break;

    case SET_INTERVAL:
      if (joyYMove != 0) {
        long newInterval = (long)measureInterval - (joyYMove * (long)INTERVAL_STEP);
        newInterval = constrain(newInterval, (long)MIN_INTERVAL, (long)MAX_INTERVAL);
        measureInterval = (unsigned long)newInterval;
        drawSetIntervalScreen();
      }
      if (buttonClicked) {
        currentState = MENU;
        drawMenuScreen();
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

// 측정 화면 전용: WiFi 아이콘 바로 왼쪽에 주기(분) 표시
void drawIntervalNearWifi() {
  unsigned long minutes = measureInterval / 60000UL;
  String label = String(minutes) + "m";
  const int charWidth = 6;
  const int wifiLeft = SCREEN_WIDTH - 10;
  int x = wifiLeft - (int)label.length() * charWidth - 2;

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(x, 0);
  display.print(label);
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
  display.println("test");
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
      currentState = MEASURING;
      // lastMeasureTime=0은 부팅 후 measureInterval 동안 첫 측정을 막음.
      // 진입 즉시 1회 측정되도록 주기가 이미 지난 것처럼 맞춘다.
      lastMeasureTime = millis() - measureInterval;
      display.clearDisplay();
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 20);
      display.println("Measuring...");
      drawIntervalNearWifi();
      drawWifiStatusIcon();
      display.display();
      break;

    case 1:
      currentState = SET_INTERVAL;
      drawSetIntervalScreen();
      break;

    case 2:
      startWiFiSetup();
      break;

    case 3:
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

void drawSetIntervalScreen() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("SET INTERVAL");
  display.println("------------");

  display.setTextSize(2);
  display.setCursor(20, 28);
  display.print(measureInterval / 60000);
  display.println("m");

  display.setTextSize(1);
  display.setCursor(0, 54);
  display.println("Joy:+/-  Btn:OK");
  drawWifiStatusIcon();
  display.display();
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

  display.setCursor(0, 56);
  display.println("Press button: Menu");
  drawWifiStatusIcon();
  display.display();

  currentState = WIFI_CONNECT;
  wifiInputArmed = false;
}

void resetWiFiCredentials() {
  wm.resetSettings();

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

// 고정 주소 뒤에 토큰을 붙여 JSON을 POST 한다.
// pressure가 없으면 서버는 온도·습도만 저장한다. 있으면 hPa로 함께 저장한다.
void sendToPlatform(float temp, float humi, float pressureHpa) {
  if (WiFi.status() != WL_CONNECTED) return;
  if (ingestToken.length() == 0 || senderName.length() == 0 || deviceName.length() == 0 || sensorName.length() == 0 || locationName.length() == 0) {
    Serial.println("플랫폼 전송 생략: 토큰, 발신자명, 기기명, 센서명, 위치명을 WiFi 설정에서 입력하세요.");
    return;
  }
  if (!isDecimal(deviceLat) || !isDecimal(deviceLng)) {
    Serial.println("플랫폼 전송 생략: 위도와 경도는 숫자여야 합니다.");
    return;
  }

  String url = String(INGEST_BASE_URL) + ingestToken;
  WiFiClientSecure secureClient;
  secureClient.setInsecure();
  HTTPClient http;
  bool started = http.begin(secureClient, url);

  if (!started) {
    Serial.println("플랫폼 전송: HTTP 연결 시작 실패");
    return;
  }

  http.setTimeout(8000);
  http.addHeader("Content-Type", "application/json");

  String payload = "{\"deviceName\":\"" + jsonEscape(deviceName) +
                   "\",\"sensorName\":\"" + jsonEscape(sensorName) +
                   "\",\"temperature\":" + String(temp, 1) +
                   ",\"humidity\":" + String(humi, 1) +
                   ",\"pressure\":" + String(pressureHpa, 1) +
                   ",\"locationName\":\"" + jsonEscape(locationName) +
                   "\",\"latitude\":" + deviceLat +
                   ",\"longitude\":" + deviceLng +
                   ",\"senderName\":\"" + jsonEscape(senderName) + "\"}";

  int httpCode = http.POST(payload);
  String response = http.getString();

  if (httpCode >= 200 && httpCode < 300) {
    Serial.print("플랫폼 전송 완료 (");
    Serial.print(httpCode);
    Serial.print(") ");
    Serial.println(response);
  } else if (httpCode > 0) {
    Serial.print("플랫폼 전송 거절 (");
    Serial.print(httpCode);
    Serial.print(") ");
    Serial.println(response);
  } else {
    Serial.print("플랫폼 전송 실패: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
}

void runMeasurement() {
  unsigned long now = millis();
  if (now - lastMeasureTime < measureInterval) {
    return;
  }
  lastMeasureTime = now;

  float h = NAN;
  float t = NAN;
  float p = NAN;

  if (!readSensors(t, h, p)) {
    Serial.println("AHT20 또는 BMP280 값을 읽어올 수 없습니다.");

    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(0, 20);
    display.println("Sensor Read Error!");
    display.setCursor(0, 36);
    display.println("Check I2C wiring");
    drawIntervalNearWifi();
    drawWifiStatusIcon();
    display.display();
    return;
  }

  Serial.print("온도: ");
  Serial.print(t);
  Serial.print(" °C | 습도: ");
  Serial.print(h);
  Serial.print(" % | 기압: ");
  Serial.print(p);
  Serial.println(" hPa");

  if (WiFi.status() == WL_CONNECTED) {
    sendToPlatform(t, h, p);
  }

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("TEMP HUMI PRES");

  display.setTextSize(2);
  display.setCursor(0, 12);
  display.print("T ");
  display.print(t, 1);
  display.write(167);
  display.print("C");

  display.setCursor(0, 30);
  display.print("H ");
  display.print(h, 1);
  display.println("%");

  display.setTextSize(1);
  display.setCursor(0, 46);
  display.print("P ");
  display.print(p, 1);
  display.print(" hPa");

  display.setCursor(0, 54);
  display.println("Hold 3s: Menu");

  drawIntervalNearWifi();
  drawWifiStatusIcon();
  display.display();
}
