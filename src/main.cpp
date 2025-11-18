#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include <ESP32Servo.h>


// Pin definitions
#define LED_PIN 8
#define LED_COUNT 1
#define PPM_PIN 10
#define TEST_SERVO_PIN 5
#define CHANNEL_2_PIN 6
#define CHANNEL_3_PIN 7

// NeoPixel setup
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Web server

// Servo
Servo servo1, channel2, channel3;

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
}

void setup() {
  Serial.begin(115200);
  delay(2000); 
  Serial.println("🚀 ESP32-C3 RC Dashboard Starting...");
  
  // Initialize servo
  servo1.attach(TEST_SERVO_PIN);
  servo1.write(90);
  channel2.attach(CHANNEL_2_PIN);
  channel2.write(90);
  channel3.attach(CHANNEL_3_PIN);
  channel3.write(90);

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

}

void loop() {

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

    int ch1 = channels[0];   // Read CH1 safely
    int ch2 = channels[1];
    int ch3 = channels[2];

    int angle1 = map(ch1, 1000, 2000, 0, 180);
    int angle2 = map(ch2, 1000, 2000, 0, 180);
    int angle3 = map(ch3, 1000, 2000, 0, 180);
    // Write to servo
    servo1.write(angle1);
    channel2.write(angle2);
    channel3.write(angle3);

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

      // servo1.write(servoPos);
      strip.setPixelColor(0, color);
      strip.show();
    }
  }
}