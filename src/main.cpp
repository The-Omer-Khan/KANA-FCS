#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// WiFi credentials
const char* ssid = "Tenda_51B820";
const char* password = "pakistan12345";

// Pin definitions
#define LED_PIN 8
#define LED_COUNT 1
#define PPM_PIN 10        // ESP32-C3 free pin connected to TXS0108E A1
#define TEST_SERVO_PIN 5 // Optional: Pin to test servo output

// NeoPixel setup
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Web server
WebServer server(80);

// servo
Servo servo1;

// RC PPM decoding - FIXED VERSION
#define CHANNELS 8
volatile uint16_t ppmValues[CHANNELS];
volatile uint16_t rotations[CHANNELS] = {0,0,0,0,0,0,0,0};
volatile uint8_t ppmIndex = 0;
volatile unsigned long lastMicros = 0;
volatile bool newPPMFrame = false;

// Debugging variables - updated in ISR, printed in loop
volatile uint16_t lastPulseWidth = 0;
volatile bool wasSync = false;
volatile uint8_t lastChannelCount = 0;

// Color definitions
const uint32_t COLOR_NEUTRAL = strip.Color(255, 255, 255);
const uint32_t COLOR_FORWARD = strip.Color(0, 255, 0);
const uint32_t COLOR_BACKWARD = strip.Color(255, 0, 0);
const uint32_t COLOR_LEFT = strip.Color(0, 0, 255);
const uint32_t COLOR_RIGHT = strip.Color(255, 255, 0);
const uint32_t COLOR_UP = strip.Color(255, 0, 255);
const uint32_t COLOR_DOWN = strip.Color(0, 255, 255);

String currentDirection = "Neutral";
String currentColor = "White";

// Safe PPM ISR - No Serial.print to prevent crashes
void IRAM_ATTR ppmISR() {
  unsigned long now = micros();
  unsigned long diff = now - lastMicros;
  lastMicros = now;
  
  // Store for debugging (safe to do in ISR)
  lastPulseWidth = diff;
  wasSync = false;

  if (diff > 3000) {
    // Sync pulse detected
    wasSync = true;
    if (ppmIndex > 0) {
      newPPMFrame = true;
      lastChannelCount = ppmIndex;
    }
    ppmIndex = 0;
  } else if (diff > 800 && diff < 2200) {
    // Valid channel data
    if (ppmIndex < CHANNELS) {
      ppmValues[ppmIndex] = diff;
      ppmIndex++;
    }
  }
  // Invalid pulses are simply ignored
}

void handleRoot() {
  String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32-C3 RC Dashboard</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { 
            font-family: Arial, sans-serif; 
            margin: 0; padding: 20px; 
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            color: white; min-height: 100vh;
        }
        .container { 
            max-width: 800px; margin: 0 auto; 
            background: rgba(255,255,255,0.1);
            border-radius: 20px; padding: 30px;
            backdrop-filter: blur(10px);
            box-shadow: 0 8px 32px rgba(0,0,0,0.3);
        }
        h1 { text-align: center; margin-bottom: 30px; font-size: 2.2em; }
        .grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
            gap: 20px; margin-bottom: 30px;
        }
        .card {
            background: rgba(255,255,255,0.2);
            border-radius: 15px; padding: 20px;
            text-align: center;
            box-shadow: 0 4px 16px rgba(0,0,0,0.2);
        }
        .value { font-size: 2em; font-weight: bold; margin: 10px 0; }
        .led-indicator {
            width: 40px; height: 40px; border-radius: 50%;
            margin: 10px auto; border: 3px solid rgba(255,255,255,0.5);
            box-shadow: 0 0 20px rgba(255,255,255,0.3);
        }
        .update-time { text-align: center; opacity: 0.7; margin-top: 20px; }
    </style>
</head>
<body>
    <div class="container">
        <h1>🎮 ESP32-C3 RC Dashboard</h1>
        <div class="grid">
            <div class="card">
                <div>CH1 (Roll)</div>
                <div class="value" id="ch1">--</div>
            </div>
            <div class="card">
                <div>CH2 (Pitch)</div>
                <div class="value" id="ch2">--</div>
            </div>
            <div class="card">
                <div>CH3 (Throttle)</div>
                <div class="value" id="ch3">--</div>
            </div>
            <div class="card">
                <div>CH4 (Yaw)</div>
                <div class="value" id="ch4">--</div>
            </div>
        </div>
        <div class="card">
            <div>Current Action</div>
            <div class="value" id="direction">--</div>
            <div class="led-indicator" id="led"></div>
            <div id="color-name">--</div>
        </div>
        <div class="update-time">
            Last updated: <span id="lastUpdate">--</span>
        </div>
    </div>

    <script>
        function updateData() {
            fetch('/data')
                .then(response => response.json())
                .then(data => {
                    document.getElementById('ch1').textContent = data.ch1;
                    document.getElementById('ch2').textContent = data.ch2;
                    document.getElementById('ch3').textContent = data.ch3;
                    document.getElementById('ch4').textContent = data.ch4;
                    document.getElementById('direction').textContent = data.direction;
                    document.getElementById('color-name').textContent = data.color;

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
        updateData();
        setInterval(updateData, 500);
    </script>
</body>
</html>
)";
  server.send(200, "text/html", html);
}

void handleData() {
  noInterrupts();
  uint16_t channels[CHANNELS];
  memcpy(channels, (const void*)ppmValues, sizeof(channels));
  interrupts();

  String json = "{";
  json += "\"ch1\":" + String(channels[0]) + ",";
  json += "\"ch2\":" + String(channels[1]) + ",";
  json += "\"ch3\":" + String(channels[2]) + ",";
  json += "\"ch4\":" + String(channels[3]) + ",";
  json += "\"direction\":\"" + currentDirection + "\",";
  json += "\"color\":\"" + currentColor + "\"";
  json += "}";
  
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  delay(2000); 
  Serial.println("🚀 ESP32-C3 RC Dashboard Starting...");
  
  Serial.println("setting up test servo rotation on pin 4"); 
  servo1.attach(TEST_SERVO_PIN);
  servo1.write(90); // Center position
  Serial.println("✅ Test servo ready on GPIO4");
  
  // Initialize NeoPixel
  strip.begin();
  strip.show();
  strip.setBrightness(50);

  // Setup PPM input
  pinMode(PPM_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, RISING);
  Serial.println("✅ PPM input ready on GPIO10");

  // Connect to WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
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
  server.handleClient();

  // Debug output - safe to print here
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug > 200) { // Print debug every 200ms
    Serial.print("Last pulse: ");
    Serial.print(lastPulseWidth);
    Serial.print("µs ");
    if (wasSync) {
      Serial.print("(SYNC) ");
    }
    Serial.println();
    lastDebug = millis();
  }

  // Process complete PPM frames
  if (newPPMFrame) {
    newPPMFrame = false;
    
    // Copy channel values safely
    noInterrupts();
    uint16_t channels[CHANNELS];
    uint8_t channelCount = lastChannelCount;
    memcpy(channels, (const void*)ppmValues, sizeof(channels));
    interrupts();

    // Print channel data
    Serial.print("🎮 Frame: ");
    Serial.print(channelCount);
    Serial.print(" channels | ");
    
    for (int i = 0; i < min((int)channelCount, 6); i++) {
      Serial.print("CH");
      Serial.print(i + 1);
      Serial.print(":");
      Serial.print(channels[i]);
      Serial.print(" ");
    }
    Serial.println();

    // Only control LED if we have at least 4 channels
    if (channelCount >= 4) {
      // Map RC channels to LED color
      uint32_t color = COLOR_NEUTRAL;
      currentDirection = "Neutral";
      currentColor = "White";
    
      
      if (channels[2] > 1600) { // Throttle high
        color = COLOR_FORWARD;
        currentDirection = "Throttle Up";
        if (rotations[2] < 180) {
          rotations[2] += 18; // Increase angle
        }
        servo1.write(rotations[2]); // Move servo
        currentColor = "Green";
      } else if (channels[2] < 1400) {
        color = COLOR_BACKWARD;
        currentDirection = "Throttle Down";
        if (rotations[2] > 0) {
          rotations[2] -= 18; // Increase angle
        }
        servo1.write(rotations[2]); // Move servo
        currentColor = "Red";
      } else if (channels[0] > 1600) { // Roll right
        color = COLOR_RIGHT;
        currentDirection = "Roll Right";
        currentColor = "Yellow";
      } else if (channels[0] < 1400) { // Roll left
        color = COLOR_LEFT;
        currentDirection = "Roll Left";
        currentColor = "Blue";
      } else if (channels[1] > 1600) { // Pitch forward
        color = COLOR_UP;
        currentDirection = "Pitch Forward";
        currentColor = "Magenta";
      } else if (channels[1] < 1400) { // Pitch back
        color = COLOR_DOWN;
        currentDirection = "Pitch Backward";
        currentColor = "Cyan";
      }

      strip.setPixelColor(0, color);
      strip.show();
    }
  }

  delay(50);
}