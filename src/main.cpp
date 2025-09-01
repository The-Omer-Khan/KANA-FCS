// GPS Auto-detect & Fix-check for ESP32
// Wiring: GPS TX -> ESP32 RX (GPS_RX_PIN), GPS RX -> ESP32 TX (GPS_TX_PIN) optional
// Note: Replace pins if you used different pins.

#include <HardwareSerial.h>
#include <vector>  // Added missing include for std::vector

#define GPS_RX_PIN 2   // GPS TX -> ESP32 RX (keeping your original pins)
#define GPS_TX_PIN 3   // GPS RX -> ESP32 TX (keeping your original pins)
HardwareSerial GPS(1);

const unsigned long SCAN_TIME_MS = 2000;   // how long to listen per baud during scan
const unsigned long REPORT_INTERVAL = 1000; // ms

int availableBaud = 0;
int chosenBaud = 0;

String readLineFromGPS(unsigned long timeout_ms) {
  String line = "";
  unsigned long start = millis();
  while (millis() - start < timeout_ms) {
    while (GPS.available()) {
      char c = GPS.read();
      if (c == '\r') continue;
      if (c == '\n') {
        if (line.length()) return line;
        // else keep waiting for a non-empty line
      } else {
        line += c;
        // avoid runaway memory
        if (line.length() > 512) return line;
      }
    }
    delay(1);
  }
  return ""; // timeout
}

// simple parse helper for GGA (not exhaustive, but works)
bool parseGGA(const String &gga, double &lat, double &lon, int &fixQuality) {
  // example: $GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47
  if (!gga.startsWith("$GP") && !gga.startsWith("$GN") && !gga.startsWith("$GL")) return false;
  if (gga.indexOf("GGA") < 0) return false;

  // split by commas
  std::vector<String> fields;
  int start = 0;
  for (int i = 0; i <= (int)gga.length(); ++i) {  // Fixed: <= to catch last field
    if (i == (int)gga.length() || gga[i] == ',' || gga[i] == '*') {
      fields.push_back(gga.substring(start, i));
      start = i + 1;
    }
  }
  
  // minimal fields check (need at least 7 fields for fix quality)
  if (fields.size() < 7) return false;

  String latField = fields[2];
  String latHem = fields[3];
  String lonField = fields[4];
  String lonHem = fields[5];
  String fixStr = fields[6];

  fixQuality = fixStr.toInt();

  // If no fix, set coordinates to 0 and return success for fix status
  if (fixQuality == 0 || latField.length() < 4 || lonField.length() < 5) {
    lat = 0.0;
    lon = 0.0;
    return true;  // Still return true so we can report "no fix"
  }

  // convert NMEA lat/lon (ddmm.mmmm) to decimal degrees
  auto nmeaToDecimal = [](const String &fld, const String &hem) -> double {
    double val = fld.toDouble();
    double degrees = floor(val / 100.0);
    double minutes = val - (degrees * 100.0);
    double dec = degrees + minutes / 60.0;
    if (hem == "S" || hem == "W") dec = -dec;
    return dec;
  };

  lat = nmeaToDecimal(latField, latHem);
  lon = nmeaToDecimal(lonField, lonHem);
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);  // Increased delay for stability
  Serial.println();
  Serial.println("🛰️ ESP32 GPS Auto-detect & Fix Test");
  Serial.printf("GPS RX Pin: %d, GPS TX Pin: %d\n", GPS_RX_PIN, GPS_TX_PIN);
  Serial.println("Make sure GPS TX -> GPIO3, GPS RX -> GPIO2 (optional), and GND/VCC connected.");

  // We'll scan common GPS baud rates (ordered by most common first)
  int baudList[] = {9600, 38400, 4800, 57600, 115200, 19200};

  for (int i = 0; i < (int)(sizeof(baudList)/sizeof(baudList[0])); ++i) {
    int baud = baudList[i];
    Serial.printf("Trying baud %d ...\n", baud);
    
    GPS.begin(baud, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    delay(100);  // Give GPS time to initialize
    
    unsigned long start = millis();
    bool gotAnything = false;
    
    while (millis() - start < SCAN_TIME_MS) {
      if (GPS.available()) {
        String ln = readLineFromGPS(200);
        if (ln.length() > 0 && (ln.startsWith("$GP") || ln.startsWith("$GN") || ln.startsWith("$GL"))) {
          Serial.printf("  -> Detected NMEA at %d: %s\n", baud, ln.c_str());
          chosenBaud = baud;
          gotAnything = true;
          break;
        }
      }
      delay(10);  // Slightly longer delay for stability
    }
    
    if (gotAnything) break;
    
    // Clean shutdown before trying next baud
    GPS.end();
    delay(100);
  }

  Serial.println("Testing basic serial communication...");
  GPS.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  GPS.println("AT");  // Try basic AT command
  delay(100);
  while(GPS.available()) {
    Serial.write(GPS.read());  // Echo any response
}

  if (chosenBaud == 0) {
    Serial.println("❌ No NMEA sentences detected on common baud rates.");
    Serial.println("Check: wiring, power (3.3V or 5V), module type, and antenna connection.");
    Serial.println("Some modules may use different baud rates or need configuration commands.");
  } else {
    Serial.printf("✅ Using baud %d. Listening for sentences and fix status...\n", chosenBaud);
    // re-init GPS at chosen baud to be sure
    GPS.end();
    delay(50);
    GPS.begin(chosenBaud, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    delay(100);
  }
}

unsigned long lastReport = 0;
bool hasShownFirstFix = false;

void loop() {
  // Only proceed if we found a working baud rate
  if (chosenBaud == 0) {
    delay(1000);
    return;
  }

  // Read and echo all lines
  String line = readLineFromGPS(100);
  if (line.length() > 0) {
    Serial.print("> "); 
    Serial.println(line);

    // If it's GGA, parse fix quality
    if (line.indexOf("GGA") >= 0) {
      double lat = 0, lon = 0;
      int fix = 0;
      if (parseGGA(line, lat, lon, fix)) {
        if (fix > 0) {
          if (!hasShownFirstFix) {
            Serial.println("🎯 FIRST GPS FIX ACQUIRED!");
            hasShownFirstFix = true;
          }
          Serial.printf(">>> GPS FIX (quality=%d). Lat: %.6f° Lon: %.6f°\n", fix, lat, lon);
        } else {
          Serial.println(">>> GPS detected but NO FIX yet (fixQuality=0). Keep module outdoors with clear sky view.");
        }
      } else {
        Serial.println(">>> GGA parse failed (possibly malformed sentence).");
      }
    }
  }

  // Periodic status updates
  if (millis() - lastReport > 5000) {
    lastReport = millis();
    Serial.printf("Status: Using baud %d, waiting for NMEA data... (Reset to re-scan)\n", chosenBaud);
  }
}

