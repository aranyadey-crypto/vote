#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <Keypad.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ================= WIFI LOGGER (FILL IN THESE THREE) =================
const char* SSID     = "Redmtonikroos8i A7";
const char* PASSWORD = "";
const char* URL      = "https://evm-system-412ba-default-rtdb.asia-southeast1.firebasedatabase.app/logs.json";  // e.g. https://my-project-default-rtdb.firebaseio.com/logs.json

struct Event { const char* name; int option; uint32_t at; };
QueueHandle_t events;

// Queues an event and returns immediately
void logEvent(const char* name, int option = 0) {
  Event e = { name, option, millis() };
  xQueueSend(events, &e, 0);
}

// Sends queued events in the background
void senderTask(void*) {
  Event e;
  for (;;) {
    if (xQueuePeek(events, &e, portMAX_DELAY) != pdTRUE) continue;
    if (WiFi.status() == WL_CONNECTED) {
      WiFiClientSecure client;
      client.setInsecure();  // skips certificate check (class demo)
      HTTPClient http;
      http.begin(client, URL);
      http.addHeader("Content-Type", "application/json");
      char body[160];
      snprintf(body, sizeof(body),
               "{\"event\":\"%s\",\"option\":%d,\"age_ms\":%lu,\"received\":{\".sv\":\"timestamp\"}}",
               e.name, e.option, (unsigned long)(millis() - e.at));
      int code = http.POST(body);
      http.end();
      if (code == 200 || (code >= 400 && code < 500)) { xQueueReceive(events, &e, 0); continue; }  // sent or rejected
      Serial.printf("Send failed: %d\n", code);
    }
    vTaskDelay(pdMS_TO_TICKS(2000));  // retry later
  }
}

// ================= 1.3" SH1106 OLED CONFIGURATION (SDA = D21, SCL = D22) =================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SH1106G display = Adafruit_SH1106G(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ================= CUSTOM OLED EMOJI / ICON BITMAPS (16x16) =================
// Happy Smiley Emoji
const unsigned char smileyIcon[] PROGMEM = {
  0x07, 0xE0, 0x18, 0x18, 0x20, 0x04, 0x40, 0x02,
  0x4C, 0x32, 0x8C, 0x31, 0x80, 0x01, 0x80, 0x01,
  0x80, 0x01, 0x90, 0x09, 0x88, 0x11, 0x47, 0xE2,
  0x40, 0x02, 0x20, 0x04, 0x18, 0x18, 0x07, 0xE0
};

// Trophy Cup Icon
const unsigned char trophyIcon[] PROGMEM = {
  0x00, 0x00, 0x3F, 0xFC, 0x6F, 0xF6, 0x5F, 0xFA,
  0x5F, 0xFA, 0x2F, 0xF4, 0x17, 0xE8, 0x0B, 0xD0,
  0x07, 0xE0, 0x03, 0xC0, 0x01, 0x80, 0x01, 0x80,
  0x07, 0xE0, 0x0F, 0xF0, 0x0F, 0xF0, 0x00, 0x00
};

// Neutral / Tie Emoji
const unsigned char tieIcon[] PROGMEM = {
  0x07, 0xE0, 0x18, 0x18, 0x20, 0x04, 0x40, 0x02,
  0x4C, 0x32, 0x8C, 0x31, 0x80, 0x01, 0x80, 0x01,
  0x80, 0x01, 0x80, 0x01, 0x9F, 0xF9, 0x40, 0x02,
  0x40, 0x02, 0x20, 0x04, 0x18, 0x18, 0x07, 0xE0
};

// ================= KEYPAD CONFIGURATION (4x4, using Col 1-3 only) =================
const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

byte rowPins[ROWS] = {13, 14, 27, 26}; // Keypad Pins 1-4 (Rows 1-4)
byte colPins[COLS] = {25, 33, 32, 15}; // Col 4 (15) unused since A-D are disabled

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// ================= PIN CONFIGURATION (ESP32) =================
const int irSensor1     = 4;  // D4
const int irSensor2     = 5;  // D5
const int buzzerPin     = 12; // D12 -> 1k ohm resistor -> NPN BJT Base
const int safetyExitPin = 16; // D16 (Optocoupler Collector)
const int flameSensorPin = 17; // D17 (Flame sensor DO)

const int greenLed      = 18; // D18 (via 0.22k resistor)
const int redLed        = 19; // D19 (via 0.22k resistor)
const int yellowLed     = 23; // D23 (via 0.22k resistor)

// Physical IR module outputs LOW when hand/person is detected.
const int IR_TRIGGERED    = LOW;
// Most flame sensor modules output LOW on DO when a flame is detected.
const int FLAME_TRIGGERED = LOW;

// ================= 9 POLITICAL PARTIES & KEY MAPPING =================
const int NUM_CANDIDATES = 9;

const char candidateKeys[NUM_CANDIDATES] = {
  '1', '2', '3', '4', '5', '6', '7', '8', '9'
};

// Keep names short (3 chars) so all 9 fit cleanly in 3 columns on the 128x64 OLED
const char* candidateNames[NUM_CANDIDATES] = {
  "BNP",  // Key 1 - Bangladesh Nationalist Party
  "JAM",  // Key 2 - Bangladesh Jamaat-e-Islami
  "NCP",  // Key 3 - National Citizen Party
  "IAB",  // Key 4 - Islami Andolan Bangladesh
  "JP",   // Key 5 - Jatiya Party (Ershad)
  "GOP",  // Key 6 - Gono Odhikar Parishad
  "GSA",  // Key 7 - Ganosanhati Andolan
  "BKM",  // Key 8 - Bangladesh Khelafat Majlis
  "BJP"   // Key 9 - Bangladesh Jatiya Party
};

int votes[NUM_CANDIDATES] = {0};

bool voterApproved   = false;
bool warningActive   = false;
bool flameActive     = false;
bool safetyEmergency = false;

// ================= HELPER FUNCTIONS =================
int getCandidateIndex(char key) {
  for (int i = 0; i < NUM_CANDIDATES; i++) {
    if (candidateKeys[i] == key) {
      return i;
    }
  }
  return -1;
}

// Draw a 4-point star sparkle at (x, y) with given arm size
void drawSparkle(int x, int y, int size) {
  display.drawFastVLine(x, y - size, size * 2 + 1, SH110X_WHITE);
  display.drawFastHLine(x - size, y, size * 2 + 1, SH110X_WHITE);
  if (size >= 3) {
    display.drawPixel(x - 1, y - 1, SH110X_WHITE);
    display.drawPixel(x + 1, y - 1, SH110X_WHITE);
    display.drawPixel(x - 1, y + 1, SH110X_WHITE);
    display.drawPixel(x + 1, y + 1, SH110X_WHITE);
  }
}

// Live animated sparkle celebration screen for the champion
void showChampionWithSparkles(const char* winnerName, int maxVotes) {
  const int numSparkles = 10;
  // Safe coordinates around the borders and sides so they never hide the text
  const int sx[numSparkles] = { 10, 26, 98, 118,  8, 116, 18, 110,  28,  96 };
  const int sy[numSparkles] = { 30, 36, 36,  30, 48,  48, 56,  56,  28,  28 };

  // Animate 24 frames (~3.6 seconds total)
  for (int frame = 0; frame < 24; frame++) {
    display.clearDisplay();
    display.setTextColor(SH110X_WHITE);

    // Draw Trophy + Smiley Emoji on left and right
    display.drawBitmap(6, 4, trophyIcon, 16, 16, SH110X_WHITE);
    display.drawBitmap(106, 4, smileyIcon, 16, 16, SH110X_WHITE);

    // Flash border slightly on every other frame for celebratory effect
    if (frame % 4 < 2) {
      display.setCursor(28, 8);
      display.setTextSize(1);
      display.print("CONGRATS!");
    } else {
      display.setCursor(28, 8);
      display.setTextSize(1);
      display.print("WINNER!");
    }

    display.drawLine(0, 24, 128, 24, SH110X_WHITE);

    // Centered Winner Name
    display.setTextSize(2);
    display.setCursor(44, 30);
    display.print(winnerName);

    // Vote Count
    display.setTextSize(1);
    display.setCursor(24, 51);
    display.print("WON WITH " + String(maxVotes) + " VOTES!");

    // Live twinkling sparkles pulsing in staggered waves
    for (int i = 0; i < numSparkles; i++) {
      int phase = (frame + i) % 6;
      if (phase == 0 || phase == 4) {
        drawSparkle(sx[i], sy[i], 1);
      } else if (phase == 1 || phase == 3) {
        drawSparkle(sx[i], sy[i], 2);
      } else if (phase == 2) {
        drawSparkle(sx[i], sy[i], 3);
      }
      // phase 5 = off (gives twinkle effect)
    }

    display.display();
    delay(150);
  }
}

void showScreen(String line1, String line2 = "", String line3 = "") {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 6);
  display.print(line1);

  display.setCursor(0, 26);
  display.print(line2);

  display.setCursor(0, 46);
  display.print(line3);

  display.display();
}

void showMainScreen() {
  if (!voterApproved) {
    showScreen(
      "Smart Voting (Locked)",
      "Press 0 to Approve",
      "*: Result | #: Reset"
    );
  } else {
    showScreen(
      "VOTER APPROVED!",
      "Press 1 to 9",
      "to Cast Your Vote"
    );
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  // Start the logger
  events = xQueueCreate(50, sizeof(Event));
  WiFi.begin(SSID, PASSWORD);
  xTaskCreate(senderTask, "sender", 12288, NULL, 1, NULL);

  // Initialize I2C OLED on SDA = D21, SCL = D22
  Wire.begin(21, 22);
  Wire.setClock(100000);

  // Auto-detect OLED I2C address (0x3C or 0x3D)
  uint8_t oledAddr = 0x3C;
  Wire.beginTransmission(0x3D);
  if (Wire.endTransmission() == 0) {
    oledAddr = 0x3D;
  }

  if (!display.begin(oledAddr, true)) {
    Serial.println("SH1106 OLED not found! Check SDA(D21), SCL(D22), 3V3, GND.");
  }

  display.clearDisplay();
  display.display();

  keypad.setDebounceTime(25);

  pinMode(irSensor1, INPUT);
  pinMode(irSensor2, INPUT);
  pinMode(flameSensorPin, INPUT_PULLUP); // Stays HIGH (no flame) if the wire comes loose
  pinMode(safetyExitPin, INPUT_PULLUP);

  pinMode(buzzerPin, OUTPUT);
  pinMode(greenLed, OUTPUT);
  pinMode(redLed, OUTPUT);
  pinMode(yellowLed, OUTPUT);

  digitalWrite(buzzerPin, LOW);
  digitalWrite(greenLed, LOW);
  digitalWrite(redLed, LOW);
  digitalWrite(yellowLed, LOW);

  showMainScreen();
}

// ================= MAIN LOOP =================
void loop() {
  bool ir1Active     = (digitalRead(irSensor1) == IR_TRIGGERED);
  bool ir2Active     = (digitalRead(irSensor2) == IR_TRIGGERED);
  bool flameDetected = (digitalRead(flameSensorPin) == FLAME_TRIGGERED);
  bool exitPressed   = (digitalRead(safetyExitPin) == LOW);

  // Keep buzzer driven by flame detection state via D12 -> 1k -> NPN Base
  digitalWrite(buzzerPin, flameDetected ? HIGH : LOW);

  // Log only when the flame, exit or two-person state changes
  static bool lastFlame = false, lastExit = false, lastTwo = false;
  bool twoPersons = (ir1Active && ir2Active);
  if (flameDetected != lastFlame) {
    logEvent(flameDetected ? "fire_on" : "fire_off");
    lastFlame = flameDetected;
  }
  if (exitPressed != lastExit) {
    logEvent(exitPressed ? "exit_open" : "exit_closed");
    lastExit = exitPressed;
  }
  if (twoPersons != lastTwo) {
    logEvent(twoPersons ? "two_persons_on" : "two_persons_off");
    lastTwo = twoPersons;
  }

  // 1. SAFETY EXIT CHECK -> Yellow LED (D23) ON
  if (exitPressed) {
    digitalWrite(yellowLed, HIGH);
    digitalWrite(greenLed, LOW);
    digitalWrite(redLed, flameDetected ? HIGH : LOW);

    if (!safetyEmergency) {
      showScreen("SAFETY EXIT OPEN!", "Follow Yellow Light", "Voting Locked...");
      safetyEmergency = true;
      warningActive = false;
      flameActive = false;
    }
    return;
  }
  else if (safetyEmergency) {
    safetyEmergency = false;
    digitalWrite(yellowLed, LOW);
    showMainScreen();
  }

  // 2. FLAME ALARM CHECK -> Red LED (D19) ON + Buzzer ON via D12
  if (flameDetected) {
    digitalWrite(redLed, HIGH);
    digitalWrite(greenLed, LOW);

    if (!flameActive) {
      showScreen("!! FIRE ALERT !!", "Flame Detected!", "Use Safety Exit...");
      flameActive = true;
      warningActive = false;
    }
    return;
  }
  else if (flameActive) {
    flameActive = false;
    digitalWrite(redLed, LOW);
    showMainScreen();
  }

  // 3. IR SENSOR SECURITY LOGIC
  if (ir1Active && ir2Active) {
    // Both IR sensors active simultaneously -> Red LED (D19) ON, Voting Paused
    digitalWrite(redLed, HIGH);
    digitalWrite(greenLed, LOW);

    if (!warningActive) {
      showScreen("WARNING: 2 Persons!", "One Voter at a Time", "Voting Paused...");
      warningActive = true;
    }
    return;
  }
  else if (ir1Active || ir2Active) {
    // Single IR sensor active -> Green LED (D18) ON, Voting Allowed
    digitalWrite(greenLed, HIGH);
    digitalWrite(redLed, LOW);

    if (warningActive) {
      showMainScreen();
      warningActive = false;
    }
  }
  else {
    // Neither IR sensor active -> Green & Red LEDs OFF
    digitalWrite(greenLed, LOW);
    digitalWrite(redLed, LOW);

    if (warningActive) {
      showMainScreen();
      warningActive = false;
    }
  }

  // 4. KEYPAD HANDLING: APPROVE ('0'), VOTE ('1'-'9'), RESULT ('*'), RESET ('#')
  char key = keypad.getKey();
  if (key == NO_KEY) {
    return;
  }

  Serial.print("Key pressed: ");
  Serial.println(key);

  // PRESS '0' TO APPROVE THE NEXT VOTER
  if (key == '0') {
    if (!voterApproved) {
      logEvent("approve");
    }
    voterApproved = true;
    showMainScreen();
    return;
  }

  // CHECK IF KEY IS A VALID PARTY (1-9)
  int candidateIdx = getCandidateIndex(key);
  if (candidateIdx != -1) {
    if (!voterApproved) {
      logEvent("vote_denied", candidateIdx + 1);
      showScreen(
        "NOT APPROVED!",
        "Press 0 First to",
        "Unlock Voting"
      );
      delay(1000);
      showMainScreen();
      return;
    }

    votes[candidateIdx]++;
    logEvent("vote", candidateIdx + 1);
    voterApproved = false; // Auto-lock immediately after 1 vote

    showScreen(
      "Voted: " + String(candidateNames[candidateIdx]),
      "Vote Counted!",
      "Locked (Press 0)"
    );

    delay(1000);
    showMainScreen();
  }

  // SHOW LIVE SPARKLE CONGRATULATIONS + FULL 9-PARTY RESULT ('*')
  else if (key == '*') {
    int maxVotes = 0;
    int winner = -1;
    int tieCount = 0;

    for (int i = 0; i < NUM_CANDIDATES; i++) {
      if (votes[i] > maxVotes) {
        maxVotes = votes[i];
        winner = i;
        tieCount = 1;
      }
      else if (votes[i] == maxVotes && maxVotes > 0) {
        tieCount++;
      }
    }

    // --- PAGE 1: LIVE SPARKLE CHAMPION CELEBRATION ---
    if (maxVotes == 0) {
      display.clearDisplay();
      display.setTextColor(SH110X_WHITE);
      display.setTextSize(1);
      display.setCursor(10, 22);
      display.print("No Votes Cast Yet!");
      display.display();
      delay(2000);
    }
    else if (tieCount > 1) {
      display.clearDisplay();
      display.setTextColor(SH110X_WHITE);
      display.setTextSize(1);
      display.drawBitmap(56, 6, tieIcon, 16, 16, SH110X_WHITE);
      display.setCursor(22, 28);
      display.print("IT IS A TIE!");
      display.setCursor(20, 44);
      display.print("Top Votes: " + String(maxVotes));
      display.display();
      delay(3000);
    }
    else {
      showChampionWithSparkles(candidateNames[winner], maxVotes);
    }

    // --- PAGE 2: ALL 9 PARTIES IN 3x3 GRID ---
    display.clearDisplay();
    display.setTextColor(SH110X_WHITE);
    display.setTextSize(1);

    display.setCursor(0, 0);
    if (maxVotes == 0) {
      display.print("No Votes Cast Yet!");
    }
    else if (tieCount > 1) {
      display.print("TIE (" + String(maxVotes) + " votes)");
    }
    else {
      display.print("Win: " + String(candidateNames[winner]) + " (" + String(maxVotes) + ")");
    }
    display.drawLine(0, 11, 128, 11, SH110X_WHITE);

    for (int row = 0; row < 3; row++) {
      int y = 16 + (row * 13);
      for (int col = 0; col < 3; col++) {
        int idx = row * 3 + col;
        int x = col * 43;
        display.setCursor(x, y);
        display.print(String(candidateNames[idx]) + ":" + String(votes[idx]));
      }
    }

    display.setCursor(0, 55);
    display.print("Continuing voting...");
    display.display();

    delay(3000);
    showMainScreen();
  }

  // RESET ALL VOTES ('#')
  else if (key == '#') {
    for (int i = 0; i < NUM_CANDIDATES; i++) {
      votes[i] = 0;
    }
    logEvent("reset");
    voterApproved = false;

    showScreen(
      "SYSTEM RESET!",
      "All 9 Votes = 0",
      "Press 0 to Start"
    );

    delay(1000);
    showMainScreen();
  }
}
