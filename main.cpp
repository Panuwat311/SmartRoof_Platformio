#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

const char* ssid = "ชุมชนหมา";
const char* password = "311025477";
const char* mqtt_server = "192.168.112.6";

// ===== Sensors =====
#define DHTPIN 4
#define DHTTYPE DHT22
#define LDR_PIN 35
#define RAIN_PIN 34

// ===== Actuators =====
#define RELAY_LED_PIN 18
#define RELAY_FAN_PIN 21
#define BUZZER_PIN 19

// ===== Thresholds =====
#define LDR_DARK_THRESHOLD 2000
#define RAIN_THRESHOLD 2000
#define TEMP_HOT_THRESHOLD 35.0

// ===== MQTT Topics =====
const char* temp_topic = "smartroof/sensor/temperature";
const char* hum_topic = "smartroof/sensor/humidity";
const char* ldr_topic = "smartroof/sensor/ldr";
const char* ldr_status_topic = "smartroof/sensor/light_status";
const char* rain_topic = "smartroof/sensor/rain";
const char* rain_value_topic = "smartroof/sensor/rain_value";
// const char* servo_topic = "smartroof/actuator/servo";  // ❌ ลบ
const char* led_topic = "smartroof/actuator/led";
const char* fan_topic = "smartroof/actuator/fan";
const char* buzzer_topic = "smartroof/actuator/buzzer";

DHT dht(DHTPIN, DHTTYPE);
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0;
bool currentLedState = false;
bool currentFanState = false;
unsigned long lastBuzzerTime = 0;

void setup_wifi() {
  delay(10);
  Serial.print("\nConnecting to ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ WiFi connected!");
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connecting to MQTT...");
    if (client.connect("ESP32_SmartRoof")) {
      Serial.println("✅ connected!");
      client.subscribe("smartroof/cmd/led");
      client.subscribe("smartroof/cmd/fan");
      client.subscribe("smartroof/cmd/buzzer");
    } else {
      Serial.print("❌ failed");
      delay(5000);
    }
  }
}

// ===== Buzzer =====
void beepTone(int frequency, int duration) {
  tone(BUZZER_PIN, frequency);
  delay(duration);
  noTone(BUZZER_PIN);
  delay(50);
}

void alertRain() {
  for (int i = 0; i < 3; i++) {
    beepTone(3000, 150);
    beepTone(1500, 150);
  }
  delay(100);
  for (int i = 0; i < 2; i++) {
    beepTone(2500, 200);
    beepTone(1200, 200);
  }
}

void alertHot() {
  for (int i = 0; i < 3; i++) {
    beepTone(2000, 400);
    delay(150);
  }
}

void alertFanOn() {
  for (int i = 0; i < 2; i++) {
    beepTone(2500, 200);
    delay(100);
  }
}

void callback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  
  Serial.printf("MQTT Received: %s = %s\n", topic, message.c_str());
  
  if (String(topic) == "smartroof/cmd/led") {
    if (message == "ON") {
      digitalWrite(RELAY_LED_PIN, LOW);
      currentLedState = true;
      client.publish(led_topic, "ON");
      Serial.println("💡 LED ON");
    } else if (message == "OFF") {
      digitalWrite(RELAY_LED_PIN, HIGH);
      currentLedState = false;
      client.publish(led_topic, "OFF");
      Serial.println("💡 LED OFF");
    }
  }
  
  if (String(topic) == "smartroof/cmd/fan") {
    if (message == "ON") {
      digitalWrite(RELAY_FAN_PIN, LOW);
      currentFanState = true;
      client.publish(fan_topic, "ON");
      Serial.println("💨 FAN ON");
      alertFanOn();
    } else if (message == "OFF") {
      digitalWrite(RELAY_FAN_PIN, HIGH);
      currentFanState = false;
      client.publish(fan_topic, "OFF");
      Serial.println("💨 FAN OFF");
    }
  }
  
  if (String(topic) == "smartroof/cmd/buzzer") {
    if (message == "ON") {
      beepTone(2000, 500);
      client.publish(buzzer_topic, "ACTIVE");
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== Smart Roof Complete System (No Servo) ===");
  
  dht.begin();
  pinMode(LDR_PIN, INPUT);
  pinMode(RAIN_PIN, INPUT);
  pinMode(RELAY_LED_PIN, OUTPUT);
  pinMode(RELAY_FAN_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  
  digitalWrite(RELAY_LED_PIN, HIGH);   // LED OFF
  digitalWrite(RELAY_FAN_PIN, HIGH);   // FAN OFF
  
  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
  
  // เสียงต้อนรับ
  delay(500);
  beepTone(2000, 300);
  delay(150);
  beepTone(2500, 300);
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();
  
  unsigned long now = millis();
  if (now - lastMsg > 3000) {
    lastMsg = now;
    
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();
    int ldrValue = analogRead(LDR_PIN);
    bool isDark = (ldrValue > LDR_DARK_THRESHOLD);
    int rainValue = analogRead(RAIN_PIN);
    bool isRaining = (rainValue < RAIN_THRESHOLD);
    bool isHot = (temp > TEMP_HOT_THRESHOLD);
    
    // ===== Auto LED =====
    bool shouldLedOn = (isDark || isRaining);
    if (shouldLedOn != currentLedState) {
      digitalWrite(RELAY_LED_PIN, shouldLedOn ? LOW : HIGH);
      currentLedState = shouldLedOn;
      client.publish(led_topic, shouldLedOn ? "ON" : "OFF");
      Serial.printf("💡 Auto LED: %s\n", shouldLedOn ? "ON" : "OFF");
    }
    
    // ===== Auto Fan =====
    bool shouldFanOn = isHot;
    if (shouldFanOn != currentFanState) {
      digitalWrite(RELAY_FAN_PIN, shouldFanOn ? LOW : HIGH);
      currentFanState = shouldFanOn;
      client.publish(fan_topic, shouldFanOn ? "ON" : "OFF");
      Serial.printf("💨 Auto Fan: %s (Temp: %.1f°C)\n", shouldFanOn ? "ON" : "OFF", temp);
      
      if (shouldFanOn) {
        alertFanOn();
        client.publish(buzzer_topic, "HOT_ALERT");
      }
    }
    
    // ===== Buzzer Alert (เฉพาะฝนตก) =====
    if (isRaining) {
      if (now - lastBuzzerTime > 15000) {
        alertRain();
        lastBuzzerTime = now;
        client.publish(buzzer_topic, "RAIN_ALERT");
        Serial.println("🔊 RAIN ALERT!");
      }
    }
    
    // Publish all sensor data
    if (!isnan(temp) && !isnan(hum)) {
      char tempStr[8], humStr[8], ldrStr[8], rainStr[8];
      dtostrf(temp, 6, 1, tempStr);
      dtostrf(hum, 6, 1, humStr);
      dtostrf(ldrValue, 6, 0, ldrStr);
      dtostrf(rainValue, 6, 0, rainStr);
      
      client.publish(temp_topic, tempStr);
      client.publish(hum_topic, humStr);
      client.publish(ldr_topic, ldrStr);
      client.publish(ldr_status_topic, isDark ? "DARK" : "BRIGHT");
      client.publish(rain_topic, isRaining ? "RAIN" : "DRY");
      client.publish(rain_value_topic, rainStr);
      
      Serial.printf("📤 T:%.1f°C H:%.1f%% LDR:%d Rain:%d\n", temp, hum, ldrValue, rainValue);
    }
  }
}