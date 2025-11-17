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
#define PPM_PIN 10
#define TEST_SERVO_PIN 5

// NeoPixel setup
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Web server
WebServer server(80);

// Servo
Servo servo1;

// RC PPM decoding
#define CHANNELS 8
volatile uint16_t ppmValues[CHANNELS];
volatile uint8_t ppmIndex = 0;
volatile unsigned long lastMicros = 0;
volatile bool newPPMFrame = false;
volatile uint16_t lastPulseWidth = 0;
volatile bool wasSync = false;
volatile uint8_t lastChannelCount = 0;

// Current servo position
int servoPos = 90;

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

// PPM ISR
void IRAM_ATTR ppmISR() {
  unsigned long now = micros();
  unsigned long diff = now - lastMicros;
  lastMicros = now;
  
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
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32-C3 RC Dashboard</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { 
            font-family: 'Segoe UI', Arial, sans-serif; 
            margin: 0; padding: 20px; 
            background: linear-gradient(135deg, #1e3c72 0%, #2a5298 100%);
            color: white; min-height: 100vh;
        }
        .container { 
            max-width: 1000px; margin: 0 auto; 
            background: rgba(255,255,255,0.1);
            border-radius: 20px; padding: 30px;
            backdrop-filter: blur(15px);
            box-shadow: 0 8px 32px rgba(0,0,0,0.3);
        }
        h1 { text-align: center; margin-bottom: 30px; font-size: 2.5em; text-shadow: 2px 2px 4px rgba(0,0,0,0.3); }
        .dashboard {
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 30px;
            margin-bottom: 30px;
        }
        .channels-grid {
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 15px;
        }
        .card {
            background: rgba(255,255,255,0.15);
            border-radius: 15px; padding: 20px;
            text-align: center;
            box-shadow: 0 4px 16px rgba(0,0,0,0.2);
            border: 1px solid rgba(255,255,255,0.2);
        }
        .value { font-size: 1.8em; font-weight: bold; margin: 10px 0; }
        .joystick-container {
            display: flex;
            flex-direction: column;
            align-items: center;
        }
        .joystick-canvas {
            border: 2px solid rgba(255,255,255,0.3);
            border-radius: 50%;
            background: radial-gradient(circle at center, #4a90e2 0%, #2c5aa0 100%);
            box-shadow: inset 0 0 30px rgba(0,0,0,0.3);
            margin: 20px 0;
        }
        .status-card {
            grid-column: 1 / -1;
            background: rgba(255,255,255,0.2);
        }
        .led-indicator {
            width: 50px; height: 50px; border-radius: 50%;
            margin: 15px auto; border: 3px solid rgba(255,255,255,0.5);
            box-shadow: 0 0 30px currentColor;
            transition: all 0.3s ease;
        }
        .update-time { text-align: center; opacity: 0.8; margin-top: 20px; font-size: 0.9em; }
        .channel-bar {
            width: 100%;
            height: 8px;
            background: rgba(255,255,255,0.2);
            border-radius: 4px;
            margin: 10px 0;
            overflow: hidden;
        }
        .channel-fill {
            height: 100%;
            background: linear-gradient(90deg, #ff4757, #ffa502, #2ed573);
            transition: width 0.2s ease;
            border-radius: 4px;
        }
    </style>
</head>
<body onload="startDashboard()">
    <div class="container">
        <h1> KANA Flight Controller Dashboard</h1>
        <div class="dashboard">
            <div class="channels-grid">
                <div class="card">
                    <div>CH1 - Roll</div>
                    <div class="value" id="ch1">1500</div>
                    <div class="channel-bar">
                        <div class="channel-fill" id="ch1-bar" style="width: 50%"></div>
                    </div>
                </div>
                <div class="card">
                    <div>CH2 - Pitch</div>
                    <div class="value" id="ch2">1500</div>
                    <div class="channel-bar">
                        <div class="channel-fill" id="ch2-bar" style="width: 50%"></div>
                    </div>
                </div>
                <div class="card">
                    <div>CH3 - Throttle</div>
                    <div class="value" id="ch3">1000</div>
                    <div class="channel-bar">
                        <div class="channel-fill" id="ch3-bar" style="width: 0%"></div>
                    </div>
                </div>
                <div class="card">
                    <div>CH4 - Yaw</div>
                    <div class="value" id="ch4">1500</div>
                    <div class="channel-bar">
                        <div class="channel-fill" id="ch4-bar" style="width: 50%"></div>
                    </div>
                </div>
            </div>
            
            <div class="joystick-container">
                <h3>Stick Positions</h3>
                <canvas id="leftStick" class="joystick-canvas" width="180" height="180"></canvas>
                <div style="font-size: 0.9em; margin: 5px 0;">Left: Throttle/Yaw</div>
                <canvas id="rightStick" class="joystick-canvas" width="180" height="180"></canvas>
                <div style="font-size: 0.9em; margin: 5px 0;">Right: Roll/Pitch</div>
            </div>
        </div>

        <div class="card status-card">
            <div>Current Action</div>
            <div class="value" id="direction">Waiting for signal...</div>
            <div class="led-indicator" id="led"></div>
            <div id="color-name">White</div>
        </div>

        <div class="update-time">
            Last updated: <span id="lastUpdate">--</span>
        </div>
    </div>

    <script>
        let leftStickCanvas, rightStickCanvas, leftCtx, rightCtx;
        let connectionLost = false;

        function mapValue(value, fromMin, fromMax, toMin, toMax) {
            return (value - fromMin) * (toMax - toMin) / (fromMax - fromMin) + toMin;
        }

        function updateChannelBar(channel, value) {
            const bar = document.getElementById(`ch${channel}-bar`);
            let percentage;
            
            if (channel === 3) {
                percentage = Math.max(0, Math.min(100, mapValue(value, 1000, 2000, 0, 100)));
            } else {
                percentage = Math.max(0, Math.min(100, mapValue(value, 1000, 2000, 0, 100)));
            }
            
            bar.style.width = percentage + '%';
        }

        function drawStick(canvas, ctx, x, y) {
            const centerX = canvas.width / 2;
            const centerY = canvas.height / 2;
            const radius = canvas.width / 2 - 10;
            
            ctx.clearRect(0, 0, canvas.width, canvas.height);
            
            // Draw outer circle
            ctx.strokeStyle = 'rgba(255,255,255,0.4)';
            ctx.lineWidth = 2;
            ctx.beginPath();
            ctx.arc(centerX, centerY, radius, 0, 2 * Math.PI);
            ctx.stroke();
            
            // Draw center lines
            ctx.strokeStyle = 'rgba(255,255,255,0.2)';
            ctx.lineWidth = 1;
            ctx.beginPath();
            ctx.moveTo(10, centerY);
            ctx.lineTo(canvas.width - 10, centerY);
            ctx.moveTo(centerX, 10);
            ctx.lineTo(centerX, canvas.height - 10);
            ctx.stroke();
            
            // Calculate stick position
            const stickX = centerX + (x * (radius - 15));
            const stickY = centerY + (y * (radius - 15));
            
            // Draw stick
            ctx.fillStyle = connectionLost ? '#ff6b6b' : '#4ecdc4';
            ctx.beginPath();
            ctx.arc(stickX, stickY, 12, 0, 2 * Math.PI);
            ctx.fill();
            
            // Draw stick border
            ctx.strokeStyle = 'rgba(255,255,255,0.8)';
            ctx.lineWidth = 2;
            ctx.beginPath();
            ctx.arc(stickX, stickY, 12, 0, 2 * Math.PI);
            ctx.stroke();
        }

        function updateData() {
            fetch('/data')
                .then(res => {
                    if (!res.ok) throw new Error('Network error');
                    return res.json();
                })
                .then(data => {
                    connectionLost = false;
                    
                    // Update channel displays
                    for (let i = 1; i <= 4; i++) {
                        const value = data[`ch${i}`] || 1500;
                        document.getElementById(`ch${i}`).textContent = value;
                        updateChannelBar(i, value);
                    }
                    
                    // Update status
                    document.getElementById('direction').textContent = data.direction || 'No Signal';
                    document.getElementById('color-name').textContent = data.color || 'White';

                    // Update LED indicator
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

                    // Map RC values to joystick positions (-1 to 1)
                    const ch1 = data.ch1 || 1500; // Roll
                    const ch2 = data.ch2 || 1500; // Pitch  
                    const ch3 = data.ch3 || 1000; // Throttle
                    const ch4 = data.ch4 || 1500; // Yaw

                    // Left stick: Throttle (Y) and Yaw (X)
                    const leftX = mapValue(ch4, 1000, 2000, -1, 1);
                    const leftY = mapValue(ch3, 1000, 2000, 1, -1);
                    
                    // Right stick: Roll (X) and Pitch (Y)  
                    const rightX = mapValue(ch1, 1000, 2000, -1, 1);
                    const rightY = mapValue(ch2, 1000, 2000, -1, 1);

                    // Draw joysticks
                    drawStick(leftStickCanvas, leftCtx, leftX, leftY);
                    drawStick(rightStickCanvas, rightCtx, rightX, rightY);

                    document.getElementById('lastUpdate').textContent = new Date().toLocaleTimeString();
                })
                .catch(err => {
                    console.log('Connection error:', err);
                    connectionLost = true;
                    document.getElementById('direction').textContent = 'Connection Lost';
                    
                    // Draw error state on joysticks
                    drawStick(leftStickCanvas, leftCtx, 0, 0);
                    drawStick(rightStickCanvas, rightCtx, 0, 0);
                });
        }

        function startDashboard() {
            // Initialize canvases
            leftStickCanvas = document.getElementById('leftStick');
            rightStickCanvas = document.getElementById('rightStick');
            leftCtx = leftStickCanvas.getContext('2d');
            rightCtx = rightStickCanvas.getContext('2d');

            // Start updates
            updateData();
            setInterval(updateData, 150);
        }
    </script>
</body>
</html>
)rawliteral";
  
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
  
  // Initialize servo
  servo1.attach(TEST_SERVO_PIN);
  servo1.write(90);
  Serial.println("✅ Test servo ready on GPIO5");
  
  // Initialize NeoPixel
  strip.begin();
  strip.show();
  strip.setBrightness(50);
  Serial.println("✅ NeoPixel ready");

  // Setup PPM input
  pinMode(PPM_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, RISING);
  Serial.println("✅ PPM input ready on GPIO10");

  // Connect to WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    strip.setPixelColor(0, COLOR_LEFT);
    strip.show();
    delay(250);
    strip.setPixelColor(0, 0);
    strip.show();
    delay(250);
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    
    // Success flash
    for (int i = 0; i < 3; i++) {
      strip.setPixelColor(0, COLOR_FORWARD);
      strip.show();
      delay(200);
      strip.setPixelColor(0, 0);
      strip.show();
      delay(200);
    }
  } else {
    Serial.println("\n❌ WiFi connection failed!");
  }

  // Setup web server
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("✅ Web server started!");
}

void loop() {
  server.handleClient();

  // Debug output
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug > 500) {
    Serial.print("Pulse: ");
    Serial.print(lastPulseWidth);
    Serial.print("µs");
    if (wasSync) {
      Serial.print(" [SYNC]");
    }
    Serial.println();
    lastDebug = millis();
  }

  // Process new PPM frames
  if (newPPMFrame) {
    newPPMFrame = false;
    
    noInterrupts();
    uint16_t channels[CHANNELS];
    uint8_t channelCount = lastChannelCount;
    memcpy(channels, (const void*)ppmValues, sizeof(channels));
    interrupts();

    // Print full frame data
    Serial.print("🎮 Frame [");
    Serial.print(channelCount);
    Serial.print(" ch]: ");
    
    for (int i = 0; i < min((int)channelCount, 6); i++) {
      Serial.print("CH");
      Serial.print(i + 1);
      Serial.print("=");
      Serial.print(channels[i]);
      Serial.print(" ");
    }
    Serial.println();

    // Control LED and servo if we have valid data
    if (channelCount >= 4) {
      uint32_t color = COLOR_NEUTRAL;
      currentDirection = "Neutral";
      currentColor = "White";
      
      // Throttle control with servo
      if (channels[2] > 1600) {
        color = COLOR_FORWARD;
        currentDirection = "Throttle Up";
        currentColor = "Green";
        servoPos = min(180, servoPos + 5);
      } else if (channels[2] < 1400) {
        color = COLOR_BACKWARD;
        currentDirection = "Throttle Down";
        currentColor = "Red";
        servoPos = max(0, servoPos - 5);
      } else if (channels[0] > 1600) {
        color = COLOR_RIGHT;
        currentDirection = "Roll Right";
        currentColor = "Yellow";
      } else if (channels[0] < 1400) {
        color = COLOR_LEFT;
        currentDirection = "Roll Left";
        currentColor = "Blue";
      } else if (channels[1] > 1600) {
        color = COLOR_UP;
        currentDirection = "Pitch Forward";
        currentColor = "Magenta";
      } else if (channels[1] < 1400) {
        color = COLOR_DOWN;
        currentDirection = "Pitch Backward";
        currentColor = "Cyan";
      }

      servo1.write(servoPos);
      strip.setPixelColor(0, color);
      strip.show();
    }
  }

  delay(20);
}