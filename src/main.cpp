#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ===== OLED =====
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// WiFi credentials
const char* ssid = "FLIA DACUNHA 2.4G";
const char* password = "Eyleen0129#123";

// WebSocket server on port 80
WebSocketsServer webSocket = WebSocketsServer(80, "/ws");

// Sensors
#define DHT_PIN 4
#define DHT_TYPE DHT22
DHT dht(DHT_PIN, DHT_TYPE);

#define LED_PIN 5

// Timing
unsigned long lastSensorRead = 0;
const unsigned long sensorInterval = 2000; // 2 seconds

// Sensor data structure
struct SensorData {
  float temperature;
  float humidity;
  float pressure;
  int lightLevel;
  bool motionDetected;
  float voltage;
  float current;
  float power;
};

SensorData currentData;

// ===== Function prototypes =====
void readSensors();
void sendSensorData();
void sendSensorSignal(const char* id, float value, const char* label, const char* unit, float min, float max, const char* color);
void sendAllSensorData(uint8_t num);
void handleCommand(uint8_t num, char* cmd);
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);
void showOnOLED();  // <<--- nueva función para mostrar en pantalla

// ===== Setup =====
void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  // Initialize DHT sensor
  dht.begin();

  // Initialize WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println();
  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  
  // Initialize WebSocket server
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
  
  Serial.println("WebSocket server started");
  Serial.println("Waiting for connections...");

  // Inicializar OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
    for (;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("ESP8266 Ready...");
  display.display();
  delay(1000);
}

// ===== Loop =====
void loop() {
  webSocket.loop();
  
  // Read sensors periodically
  if (millis() - lastSensorRead >= sensorInterval) {
    readSensors();
    sendSensorData();
    showOnOLED();   // <<--- también actualizamos la pantalla
    lastSensorRead = millis();
  }
}

// ===== WebSocket Event =====
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  switch(type) {
    case WStype_DISCONNECTED:
      Serial.printf("[%u] Disconnected!\n", num);
      break;
      
    case WStype_CONNECTED: {
      IPAddress ip = webSocket.remoteIP(num);
      Serial.printf("[%u] Connected from %d.%d.%d.%d url: %s\n", 
                   num, ip[0], ip[1], ip[2], ip[3], payload);
      
      // Send initial data
      sendAllSensorData(num);
      break;
    }
    
    case WStype_TEXT:
      Serial.printf("[%u] Received: %s\n", num, payload);
      handleCommand(num, (char*)payload);
      break;
      
    case WStype_BIN:
      Serial.printf("[%u] Received binary length: %u\n", num, length);
      break;
      
    default:
      break;
  }
}

// ===== Sensor Reading (Mock data) =====
void readSensors() {
  // Mock DHT22 sensor with small random noise
  currentData.temperature = 25 + random(-50, 50) / 10.0;  // 20–30°C
  currentData.humidity    = 50 + random(-200, 200) / 10.0; // 30–70%
  
  // Mock pressure
  currentData.pressure = 1013.25 + random(-100, 100) / 10.0; // 1003–1023 hPa
  
  // Mock light sensor
  currentData.lightLevel = random(200, 900); // 200–900 lux
  
  // Mock motion
  currentData.motionDetected = random(0, 2); // 0 or 1
  
  // Mock voltage, current, power
  currentData.voltage = 220 + random(-50, 50) / 10.0; // ~220V ±5
  currentData.current = 5 + random(-10, 10) / 10.0;   // ~5A ±1
  currentData.power   = currentData.voltage * currentData.current; // P = V*I
}

// ===== Send Data =====
void sendSensorData() {
  sendSensorSignal("temp", currentData.temperature, "Temperature", "°C", -10, 50, "#FF6B35");
  sendSensorSignal("hum", currentData.humidity, "Humidity", "%", 0, 100, "#4ECDC4");
  sendSensorSignal("press", currentData.pressure, "Pressure", "hPa", 900, 1100, "#45B7D1");
  sendSensorSignal("light", currentData.lightLevel, "Light Level", "lux", 0, 1023, "#F7DC6F");
  sendSensorSignal("motion", currentData.motionDetected, "Motion", "", 0, 1, "#8E44AD");
  sendSensorSignal("volt", currentData.voltage, "Voltage", "V", 200, 240, "#2980B9");
  sendSensorSignal("curr", currentData.current, "Current", "A", 0, 10, "#27AE60");
  sendSensorSignal("power", currentData.power, "Power", "W", 0, 2500, "#C0392B");
}

// ===== JSON send =====
void sendSensorSignal(const char* id, float value, const char* label, const char* unit, float min, float max, const char* color) {
  StaticJsonDocument<256> doc;
  doc["id"] = id;
  doc["value"] = value;
  doc["label"] = label;
  doc["unit"] = unit;
  doc["min"] = min;
  doc["max"] = max;
  doc["color"] = color;
  
  char buffer[256];
  size_t len = serializeJson(doc, buffer);
  webSocket.broadcastTXT(buffer, len);
}

// ===== Send all in one JSON =====
void sendAllSensorData(uint8_t num) {
  StaticJsonDocument<512> doc;
  doc["temp"] = currentData.temperature;
  doc["hum"]  = currentData.humidity;
  doc["press"] = currentData.pressure;
  doc["light"] = currentData.lightLevel;
  doc["motion"] = currentData.motionDetected;
  doc["volt"] = currentData.voltage;
  doc["curr"] = currentData.current;
  doc["power"] = currentData.power;

  char buffer[512];
  size_t len = serializeJson(doc, buffer);
  webSocket.sendTXT(num, buffer, len);
}

// ===== Command handler =====
void handleCommand(uint8_t num, char* cmd) {
  Serial.printf("Handling command: %s\n", cmd);
  if (strcmp(cmd, "LED_ON") == 0) {
    digitalWrite(LED_PIN, HIGH);
  } else if (strcmp(cmd, "LED_OFF") == 0) {
    digitalWrite(LED_PIN, LOW);
  }
}

// ===== Mostrar en OLED =====
void showOnOLED() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.printf("T: %.1fC  H: %.1f%%\n", currentData.temperature, currentData.humidity);
  display.printf("V: %.1fV  I: %.1fA\n", currentData.voltage, currentData.current);
  display.printf("P: %.1fW\n", currentData.power);
  display.printf("Luz: %d\n", currentData.lightLevel);
  display.printf("Mov: %s\n", currentData.motionDetected ? "ON" : "OFF");

  display.display();
}
