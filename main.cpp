#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_ADDR     0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const unsigned long TOTAL_MS = 6UL * 3600UL * 1000UL;
const int BAR_X = 4, BAR_Y = 10, BAR_W = 120, BAR_H = 16;

unsigned long startTime = 0;
bool done = false;

void drawDotPattern(int x, int y, int w, int h) {
  for (int dy = 1; dy < h - 1; dy += 3) {
    for (int dx = 1; dx < w - 1; dx += 3) {
      display.drawPixel(x + dx, y + dy, SSD1306_WHITE);
    }
  }
}

void setup() {
  Wire.begin();
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.begin(9600);
    Serial.println(F("OLED not found"));
    for (;;);
  }
  display.clearDisplay();
  display.display();
  startTime = millis();
}

void loop() {
  if (done) return;

  unsigned long elapsed = millis() - startTime;
  if (elapsed >= TOTAL_MS) { elapsed = TOTAL_MS; done = true; }

  display.clearDisplay();

  // --- Percentage (top-left corner) ---
  int pct = (int)((float)elapsed / TOTAL_MS * 100.0f);
  char pctBuf[6];
  snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(2, 2);
  display.print(pctBuf);

  // --- Progress bar outline ---
  display.drawRect(BAR_X, BAR_Y, BAR_W, BAR_H, SSD1306_WHITE);

  int filled = (int)((float)elapsed / TOTAL_MS * BAR_W);

  // --- Loaded section: solid fill ---
  display.fillRect(BAR_X + 1, BAR_Y + 1, filled - 1, BAR_H - 2, SSD1306_WHITE);

  // --- Unloaded section: dot pattern ---
  int emptyX = BAR_X + filled;
  int emptyW = BAR_W - filled - 1;
  if (emptyW > 2) {
    drawDotPattern(emptyX, BAR_Y + 1, emptyW, BAR_H - 2);
  }

  // --- Elapsed time HH:MM:SS ---
  unsigned long s = elapsed / 1000;
  char buf[12];
  snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu",
           s / 3600, (s % 3600) / 60, s % 60);

  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(16, 36);
  display.print(buf);

  display.display();
  delay(1000);
}   