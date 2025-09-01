#include <Adafruit_NeoPixel.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>

// WiFi credentials
const char* ssid = "Tenda_51B820";
const char* password = "pakistan12345";

// Pin definitions
#define LED_PIN 8
#define LED_COUNT 1
#define SDA_PIN 3   // BMP280 SDA
#define SCL_PIN 2   // BMP280 SCL

// NeoPixel setup
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Sensor setup
Adafruit_MPU6050 mpu;
Adafruit_BMP280 bmp;

// Web server
WebServer server(80);

// Movement threshold
const float TILT_THRESHOLD = 2.0;

// Color definitions
const uint32_t COLOR_NEUTRAL = strip.Color(255, 255, 255);
const uint32_t COLOR_FORWARD = strip.Color(0, 255, 0);
const uint32_t COLOR_BACKWARD = strip.Color(255, 0, 0);
const uint32_t COLOR_LEFT = strip.Color(0, 0, 255);
const uint32_t COLOR_RIGHT = strip.Color(255, 255, 0);
const uint32_t COLOR_UP = strip.Color(255, 0, 255);
const uint32_t COLOR_DOWN = strip.Color(0, 255, 255);

// Global variables for sensor data
float temperature = 0;
float pressure = 0;
float altitude = 0;
String currentDirection = "Neutral";
String currentColor = "White";

// Function declarations
void handleRoot();
void handleData();
void scanI2C();

void scanI2C() {
  Serial.println("🔍 Scanning I2C bus (SCL=2, SDA=3)...");
  Wire.begin(SDA_PIN, SCL_PIN);
  
  int deviceCount = 0;
  for (byte i = 8; i < 120; i++) {
    Wire.beginTransmission(i);
    if (Wire.endTransmission() == 0) {
      Serial.print("✅ Found device at 0x");
      if (i < 16) Serial.print("0");
      Serial.print(i, HEX);
      
      // Identify common sensors
      if (i == 0x68) Serial.print(" (MPU6050 - ADO→GND)");
      else if (i == 0x69) Serial.print(" (MPU6050 - ADO→VCC)");
      else if (i == 0x76) Serial.print(" (BMP280 - SDO→GND)");
      else if (i == 0x77) Serial.print(" (BMP280 - SDO→VCC)");
      else Serial.print(" (Unknown device)");
      
      Serial.println();
      deviceCount++;
    }
  }
  
  if (deviceCount == 0) {
    Serial.println("❌ No I2C devices found! Check wiring.");
  } else {
    Serial.print("🎉 Found ");
    Serial.print(deviceCount);
    Serial.println(" I2C device(s) total");
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(2000); 
  
  Serial.println("🚀 ESP32-C3 Sensor Dashboard Starting...");
  Serial.println("📍 Expected wiring:");
  Serial.println("   Both sensors: SCL→Pin 2, SDA→Pin 3, VCC→3.3V, GND→GND");
  Serial.println("   MPU6050 ADO→GND (address 0x68)");
  Serial.println("   BMP280 SDO→GND (address 0x76)");
  Serial.println();
  
  // Initialize NeoPixel
  strip.begin();
  strip.show();
  strip.setBrightness(50);
  
  // Initialize I2C
  Wire.begin(SDA_PIN, SCL_PIN);
  
  // Scan for I2C devices first
  scanI2C();
  
  // Initialize MPU6050
  if (!mpu.begin(0x68)) { 
    if (!mpu.begin(0x69)) { 
      Serial.println("❌ MPU6050 not found! Check wiring to pins 2 & 3");
      while (1) {
        strip.setPixelColor(0, COLOR_BACKWARD); // Flash red
        strip.show();
        delay(500);
        strip.setPixelColor(0, 0);
        strip.show();
        delay(500);
      }
    } else {
      Serial.println("✅ MPU6050 initialized at 0x69!");
    }
  } else {
    Serial.println("✅ MPU6050 initialized at 0x68!");
  }
  
  // Initialize BMP280
  if (!bmp.begin(0x76)) { 
    if (!bmp.begin(0x77)) { 
      Serial.println("❌ BMP280 not found! Check wiring to pins 2 & 3");
      while (1) {
        strip.setPixelColor(0, COLOR_RIGHT); // Flash yellow
        strip.show();
        delay(300);
        strip.setPixelColor(0, 0);
        strip.show();
        delay(300);
      }
    } else {
      Serial.println("✅ BMP280 initialized at 0x77!");
    }
  } else {
    Serial.println("✅ BMP280 initialized at 0x76!");
  }
  
  Serial.println("Sensors initialized!");
  
  // Configure sensors
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  
  // BMP280 settings
  bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                  Adafruit_BMP280::SAMPLING_X2,
                  Adafruit_BMP280::SAMPLING_X16,
                  Adafruit_BMP280::FILTER_X16,
                  Adafruit_BMP280::STANDBY_MS_500);
  
  // Connect to WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    // Flash blue while connecting
    strip.setPixelColor(0, COLOR_LEFT);
    strip.show();
    delay(250);
    strip.setPixelColor(0, 0);
    strip.show();
    delay(250);
  }
  
  Serial.println();
  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  
  // Setup web server routes
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  
  Serial.println("Web server started!");
  
  // Flash green to indicate ready
  for (int i = 0; i < 3; i++) {
    strip.setPixelColor(0, COLOR_FORWARD);
    strip.show();
    delay(200);
    strip.setPixelColor(0, 0);
    strip.show();
    delay(200);
  }
}

void loop() {
  // Handle web server
  server.handleClient();
  
  // Read BMP280
  temperature = bmp.readTemperature();
  pressure = bmp.readPressure() / 100.0; // Convert to hPa
  altitude = bmp.readAltitude(1013.25); // Standard sea level pressure
  
  // Read MPU6050
  sensors_event_t accel, gyro, temp;
  mpu.getEvent(&accel, &gyro, &temp);
  
  float x = accel.acceleration.x;
  float y = accel.acceleration.y;
  float z = accel.acceleration.z;
  
  // Determine movement direction and color
  uint32_t color = COLOR_NEUTRAL;
  currentDirection = "Neutral";
  currentColor = "White";
  
  if (abs(x) > TILT_THRESHOLD) {
    if (x > 0) {
      color = COLOR_FORWARD;
      currentDirection = "Forward";
      currentColor = "Green";
    } else {
      color = COLOR_BACKWARD;
      currentDirection = "Backward";
      currentColor = "Red";
    }
  } else if (abs(y) > TILT_THRESHOLD) {
    if (y > 0) {
      color = COLOR_LEFT;
      currentDirection = "Left";
      currentColor = "Blue";
    } else {
      color = COLOR_RIGHT;
      currentDirection = "Right";
      currentColor = "Yellow";
    }
  } else if (abs(z - 9.8) > TILT_THRESHOLD) {
    if (z > 9.8 + TILT_THRESHOLD) {
      color = COLOR_UP;
      currentDirection = "Up";
      currentColor = "Magenta";
    } else if (z < 9.8 - TILT_THRESHOLD) {
      color = COLOR_DOWN;
      currentDirection = "Down";
      currentColor = "Cyan";
    }
  }
  
  // Update LED
  strip.setPixelColor(0, color);
  strip.show();
  
  delay(100);
}

void handleRoot() {
  String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32-C3 Sensor Dashboard</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { 
            font-family: Arial, sans-serif; 
            margin: 0; 
            padding: 20px; 
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            color: white;
            min-height: 100vh;
        }
        .container { 
            max-width: 800px; 
            margin: 0 auto; 
            background: rgba(255,255,255,0.1);
            border-radius: 20px;
            padding: 30px;
            backdrop-filter: blur(10px);
            box-shadow: 0 8px 32px rgba(0,0,0,0.3);
        }
        h1 { 
            text-align: center; 
            margin-bottom: 30px;
            font-size: 2.5em;
            text-shadow: 2px 2px 4px rgba(0,0,0,0.5);
        }
        .sensor-grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(250px, 1fr));
            gap: 20px;
            margin-bottom: 30px;
        }
        .sensor-card {
            background: rgba(255,255,255,0.2);
            border-radius: 15px;
            padding: 20px;
            text-align: center;
            box-shadow: 0 4px 16px rgba(0,0,0,0.2);
        }
        .sensor-value {
            font-size: 2em;
            font-weight: bold;
            margin: 10px 0;
            text-shadow: 1px 1px 2px rgba(0,0,0,0.5);
        }
        .sensor-label {
            font-size: 1.2em;
            opacity: 0.9;
        }
        .motion-card {
            background: rgba(255,255,255,0.2);
            border-radius: 15px;
            padding: 20px;
            text-align: center;
            margin-top: 20px;
            box-shadow: 0 4px 16px rgba(0,0,0,0.2);
        }
        .led-indicator {
            width: 40px;
            height: 40px;
            border-radius: 50%;
            margin: 10px auto;
            border: 3px solid rgba(255,255,255,0.5);
            box-shadow: 0 0 20px rgba(255,255,255,0.3);
        }
        .update-time {
            text-align: center;
            opacity: 0.7;
            margin-top: 20px;
        }
        .ip-info {
            text-align: center;
            opacity: 0.8;
            margin-bottom: 20px;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>🌡️ ESP32-C3 Sensor Dashboard</h1>
        <div class="ip-info">Connected to: <span id="ip"></span></div>
        
        <div class="sensor-grid">
            <div class="sensor-card">
                <div class="sensor-label">🌡️ Temperature</div>
                <div class="sensor-value" id="temperature">--°C</div>
            </div>
            <div class="sensor-card">
                <div class="sensor-label">📊 Pressure</div>
                <div class="sensor-value" id="pressure">-- hPa</div>
            </div>
            <div class="sensor-card">
                <div class="sensor-label">⛰️ Altitude</div>
                <div class="sensor-value" id="altitude">-- m</div>
            </div>
        </div>
        
        <div class="motion-card">
            <div class="sensor-label">🎯 Motion Direction</div>
            <div class="sensor-value" id="direction">--</div>
            <div class="led-indicator" id="led"></div>
            <div id="color-name">--</div>
        </div>
        
        <div class="update-time">
            Last updated: <span id="lastUpdate">--</span>
        </div>
    </div>

    <script>
        // Display current IP
        document.getElementById('ip').textContent = window.location.hostname;
        
        function updateData() {
            fetch('/data')
                .then(response => response.json())
                .then(data => {
                    document.getElementById('temperature').textContent = data.temperature.toFixed(1) + '°C';
                    document.getElementById('pressure').textContent = data.pressure.toFixed(1) + ' hPa';
                    document.getElementById('altitude').textContent = data.altitude.toFixed(1) + ' m';
                    document.getElementById('direction').textContent = data.direction;
                    document.getElementById('color-name').textContent = data.color;
                    
                    // Update LED indicator color
                    const led = document.getElementById('led');
                    const colorMap = {
                        'White': '#FFFFFF',
                        'Green': '#00FF00',
                        'Red': '#FF0000',
                        'Blue': '#0000FF',
                        'Yellow': '#FFFF00',
                        'Magenta': '#FF00FF',
                        'Cyan': '#00FFFF'
                    };
                    led.style.backgroundColor = colorMap[data.color] || '#FFFFFF';
                    
                    document.getElementById('lastUpdate').textContent = new Date().toLocaleTimeString();
                })
                .catch(error => console.error('Error:', error));
        }
        
        // Update every 500ms
        updateData();
        setInterval(updateData, 500);
    </script>
</body>
</html>
)";
  
  server.send(200, "text/html", html);
}

void handleData() {
  String json = "{";
  json += "\"temperature\":" + String(temperature) + ",";
  json += "\"pressure\":" + String(pressure) + ",";
  json += "\"altitude\":" + String(altitude) + ",";
  json += "\"direction\":\"" + currentDirection + "\",";
  json += "\"color\":\"" + currentColor + "\"";
  json += "}";
  
  server.send(200, "application/json", json);
}