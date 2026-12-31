#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const unsigned long TOTAL_MS = 6UL * 3600UL * 1000UL;
const int BAR_X = 4, BAR_Y = 10, BAR_W = 120, BAR_H = 16;
const int JOY_SW_PIN  = A0;
const int JOY_VRX_PIN = A1;
const int JOY_VRY_PIN = A2;

const int DEADZONE   = 80;
const unsigned long STEP_MS = 60000;       // 1 minute per step
const unsigned long REPEAT_MS = 500;        // repeat every 500ms while held

int VRX_CENTER = 512;
int VRY_CENTER = 512;

unsigned long accumulatedMs = 0;
unsigned long segmentStart  = 0;
unsigned long lastStepTime  = 0;
bool paused = false;
bool done   = false;
bool lastSwState   = HIGH;

void drawDotPattern(int x, int y, int w, int h) {
  for (int dy = 1; dy < h - 1; dy += 3)
    for (int dx = 1; dx < w - 1; dx += 3)
      display.drawPixel(x + dx, y + dy, SSD1306_WHITE);
}

void setup() {
  pinMode(JOY_SW_PIN, INPUT_PULLUP);
  Wire.begin();
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.begin(9600);
    Serial.println(F("OLED not found"));
    for (;;);
  }
  display.setRotation(2);
  display.clearDisplay();
  display.display();

  display.setTextSize(1);
  display.setCursor(10, 20);
  display.print(F("Calibrating..."));
  display.display();
  delay(2000);

  int sumX = 0, sumY = 0;
  for (int i = 0; i < 20; i++) {
    sumX += analogRead(JOY_VRX_PIN);
    sumY += analogRead(JOY_VRY_PIN);
    delay(10);
  }
  VRX_CENTER = sumX / 20;
  VRY_CENTER = sumY / 20;

  display.clearDisplay();
  char calBuf[32];
  snprintf(calBuf, sizeof(calBuf), "VRx:%d VRy:%d", VRX_CENTER, VRY_CENTER);
  display.setCursor(4, 20);
  display.print(calBuf);
  display.display();
  delay(2000);

  display.clearDisplay();
  display.display();
  segmentStart = millis();
}

void loop() {
  if (done) {
    int vr = analogRead(JOY_VRX_PIN);
    if (vr > VRX_CENTER + DEADZONE) {
      accumulatedMs = TOTAL_MS - STEP_MS;
      done = false;
      segmentStart = millis();
      delay(500);
    }
    return;
  }

  // --- Pause/Resume (SW button) ---
  bool swState = digitalRead(JOY_SW_PIN);
  if (swState == LOW && lastSwState == HIGH) {
    if (!paused) {
      accumulatedMs += millis() - segmentStart;
      paused = true;
    } else {
      segmentStart = millis();
      paused = false;
    }
    delay(200);
  }
  lastSwState = swState;

  // --- VRx: hold left = continuous rewind, hold right = continuous advance ---
  int vr = analogRead(JOY_VRX_PIN);
  int dir = 0;
  if (vr > VRX_CENTER + DEADZONE) dir = -1;  // screen-left = rewind
  else if (vr < VRX_CENTER - DEADZONE) dir = 1; // screen-right = advance

  if (dir != 0) {
    // Apply a step immediately on first detection, then repeat every REPEAT_MS
    if (millis() - lastStepTime >= REPEAT_MS) {
      lastStepTime = millis();

      if (dir == -1) {
        if (paused) {
          if (accumulatedMs >= STEP_MS) accumulatedMs -= STEP_MS;
          else accumulatedMs = 0;
        } else {
          unsigned long current = accumulatedMs + (millis() - segmentStart);
          if (current >= STEP_MS) accumulatedMs = current - STEP_MS;
          else accumulatedMs = 0;
          segmentStart = millis();
        }
      } else {
        accumulatedMs += STEP_MS;
        if (accumulatedMs >= TOTAL_MS) {
          accumulatedMs = TOTAL_MS;
          done = true;
        }
        segmentStart = millis();
      }
    }
  }

  // --- VRy: up = milestone, down = FISH (only while held) ---
  int vy = analogRead(JOY_VRY_PIN);
  bool showUp   = (vy < VRY_CENTER - DEADZONE);
  bool showDown = (vy > VRY_CENTER + DEADZONE);

  // --- Compute elapsed ---
  unsigned long elapsed;
  if (paused)
    elapsed = accumulatedMs;
  else
    elapsed = accumulatedMs + (millis() - segmentStart);

  if (elapsed >= TOTAL_MS) {
    elapsed = TOTAL_MS;
    done = true;
  }

  // --- Draw display ---
  display.clearDisplay();

  int pct = (int)((float)elapsed / TOTAL_MS * 100.0f);
  char pctBuf[6];
  snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(2, 2);
  display.print(pctBuf);

  display.drawRect(BAR_X, BAR_Y, BAR_W, BAR_H, SSD1306_WHITE);
  int filled = (int)((float)elapsed / TOTAL_MS * BAR_W);
  display.fillRect(BAR_X + 1, BAR_Y + 1, filled - 1, BAR_H - 2, SSD1306_WHITE);

  int emptyX = BAR_X + filled;
  int emptyW = BAR_W - filled - 1;
  if (emptyW > 2)
    drawDotPattern(emptyX, BAR_Y + 1, emptyW, BAR_H - 2);

  unsigned long s = elapsed / 1000;
  char buf[12];
  snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", s / 3600, (s % 3600) / 60, s % 60);
  display.setTextSize(2);
  display.setCursor(16, 36);
  display.print(buf);

  // --- Overlays: only visible while stick is held ---
  if (showUp) {
    unsigned long hours = elapsed / 3600000UL;
    char msBuf[24];
    snprintf(msBuf, sizeof(msBuf), "%lu hr of 6 hrs", hours);
    display.setTextSize(1);
    display.setCursor(10, 52);
    display.print(msBuf);
  } else if (showDown) {
    display.setTextSize(2);
    display.setCursor(30, 48);
    display.print(F("FISH"));
  }

  if (paused) {
    display.setTextSize(1);
    display.setCursor(90, 2);
    display.print(F("PAUSED"));
  }

  display.display();
  delay(1000);
}   