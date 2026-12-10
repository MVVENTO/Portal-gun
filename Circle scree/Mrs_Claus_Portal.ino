/*
  MRS CLAUS — NORTH POLE MAGIC CENTER
  Waveshare ESP32-S3 Touch LCD 2.1
  480 x 480
  ST7701 display + CST820 touch

  BLE RECEIVER:
  SNOW   -> Snowfall
  GIFT   -> Gift Delivery
  PORTAL -> Christmas Portal
  HOME   -> North Pole Home

  Portal artwork is loaded from portal_image.h.
  Generate portal_image.h with convert_portal.py.
*/
#include <Arduino.h>
#include <pgmspace.h>
#include <math.h>
#include <string.h>

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "I2C_Driver.h"
#include "TCA9554PWR.h"
#include "Display_ST7701.h"
#include "Touch_CST820.h"
#include "portal_image.h"

// ---------------- BLE SETTINGS ----------------

#define BLE_DEVICE_NAME "MrsClaus-MagicCenter"

#define BLE_SERVICE_UUID \
  "7c3a1000-8d2b-4f6a-9e1c-123456789abc"

#define BLE_COMMAND_UUID \
  "7c3a1001-8d2b-4f6a-9e1c-123456789abc"

static QueueHandle_t commandQueue = nullptr;

// ---------------- DISPLAY ----------------

static const int W = 480;
static const int H = 480;

static uint16_t rowPixels[W];

// ---------------- PORTAL IMAGE ----------------
// convert_portal.py creates a 300 x 300 RGB565 image header.

#define PORTAL_IMAGE_W 300
#define PORTAL_IMAGE_H 300
#define PORTAL_IMAGE_X 90
#define PORTAL_IMAGE_Y 85

static int portalRotation = 0;

// ---------------- TOUCH STATE ----------------

static bool previousTouch = false;

static int touchStartX = 0;
static int touchStartY = 0;
static int touchEndX = 0;
static int touchEndY = 0;

static uint32_t lastTap = 0;
static uint32_t lastDraw = 0;

// ---------------- SCREEN MODES ----------------

#define MODE_HOME       0
#define MODE_SNOWFALL   1
#define MODE_GIFTS      2
#define MODE_PORTAL     3

static uint8_t screenMode = MODE_HOME;

// ---------------- COLORS ----------------

#define ICE_BLUE       0x9F7F
#define DEEP_BLUE      0x001F
#define PALE_BLUE      0xDFFF
#define SILVER         0xC618
#define WHITE          0xFFFF

#define CRANBERRY      0x8808
#define DARK_RED       0x5000
#define RED            0xD104
#define GOLD           0xFEA0
#define PALE_GOLD      0xFF58
#define CREAM          0xFFDB

#define PURPLE         0x781F
#define DARK_PURPLE    0x300D
#define LIGHT_PURPLE   0xD7BF
#define EMERALD        0x04A0
#define DARK_GREEN     0x0220
#define LIGHT_GREEN    0x87F0

#define HOME_RED       0x7808
#define HOME_GREEN     0x0320

// ---------------- DRAWING HELPERS ----------------

uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3);
}

void rect(int x, int y, int w, int h, uint16_t c) {
  if (x < 0) {
    w += x;
    x = 0;
  }

  if (y < 0) {
    h += y;
    y = 0;
  }

  if (x + w > W) w = W - x;
  if (y + h > H) h = H - y;

  if (w <= 0 || h <= 0) return;

  for (int k = 0; k < w; k++) {
    rowPixels[k] = c;
  }

  for (int yy = y; yy < y + h; yy++) {
    LCD_addWindow(
      x, yy, x + w - 1, yy,
      (uint8_t*)rowPixels
    );
  }
}

void disk(int cx, int cy, int r, uint16_t c) {
  for (int dy = -r; dy <= r; dy++) {
    int half = (int)sqrtf((float)(r * r - dy * dy));
    rect(cx - half, cy + dy, 2 * half + 1, 1, c);
  }
}

void ring(int cx, int cy, int radius, int thickness, uint16_t c) {
  for (int dy = -radius; dy <= radius; dy++) {
    int outer = (int)sqrtf(
      (float)(radius * radius - dy * dy)
    );

    int inner = 0;

    if (abs(dy) < radius - thickness) {
      int ir = radius - thickness;
      inner = (int)sqrtf(
        (float)(ir * ir - dy * dy)
      );
    }

    if (inner > 0) {
      rect(cx - outer, cy + dy, outer - inner + 1, 1, c);
      rect(cx + inner, cy + dy, outer - inner + 1, 1, c);
    } else {
      rect(cx - outer, cy + dy, outer * 2 + 1, 1, c);
    }
  }
}

// ---------------- PORTAL IMAGE DRAWING ----------------

void drawPortalImage() {
  for (int y = 0; y < PORTAL_IMAGE_H; y++) {
    for (int x = 0; x < PORTAL_IMAGE_W; x++) {
      rowPixels[x] = pgm_read_word(
        &portalImage[y * PORTAL_IMAGE_W + x]
      );
    }

    LCD_addWindow(
      PORTAL_IMAGE_X,
      PORTAL_IMAGE_Y + y,
      PORTAL_IMAGE_X + PORTAL_IMAGE_W - 1,
      PORTAL_IMAGE_Y + y,
      (uint8_t*)rowPixels
    );
  }
}

// ---------------- SIMPLE FONT ----------------

const uint8_t font[][5] = {
  {0x7e,0x11,0x11,0x11,0x7e},
  {0x7f,0x49,0x49,0x49,0x36},
  {0x3e,0x41,0x41,0x41,0x22},
  {0x7f,0x41,0x41,0x22,0x1c},
  {0x7f,0x49,0x49,0x49,0x41},
  {0x7f,0x09,0x09,0x09,0x01},
  {0x3e,0x41,0x49,0x49,0x7a},
  {0x7f,0x08,0x08,0x08,0x7f},
  {0x00,0x41,0x7f,0x41,0x00},
  {0x20,0x40,0x41,0x3f,0x01},
  {0x7f,0x08,0x14,0x22,0x41},
  {0x7f,0x40,0x40,0x40,0x40},
  {0x7f,0x02,0x0c,0x02,0x7f},
  {0x7f,0x04,0x08,0x10,0x7f},
  {0x3e,0x41,0x41,0x41,0x3e},
  {0x7f,0x09,0x09,0x09,0x06},
  {0x3e,0x41,0x51,0x21,0x5e},
  {0x7f,0x09,0x19,0x29,0x46},
  {0x46,0x49,0x49,0x49,0x31},
  {0x01,0x01,0x7f,0x01,0x01},
  {0x3f,0x40,0x40,0x40,0x3f},
  {0x1f,0x20,0x40,0x20,0x1f},
  {0x3f,0x40,0x38,0x40,0x3f},
  {0x63,0x14,0x08,0x14,0x63},
  {0x07,0x08,0x70,0x08,0x07},
  {0x61,0x51,0x49,0x45,0x43}
};

void label(const char* s, int x, int y, int scale, uint16_t c) {
  while (*s) {
    char a = *s++;

    if (a == ' ') {
      x += 6 * scale;
      continue;
    }

    if (a >= 'a' && a <= 'z') a -= 32;

    if (a >= 'A' && a <= 'Z') {
      const uint8_t* glyph = font[a - 'A'];

      for (int xx = 0; xx < 5; xx++) {
        for (int yy = 0; yy < 7; yy++) {
          if (glyph[xx] & (1 << yy)) {
            rect(
              x + xx * scale,
              y + yy * scale,
              scale,
              scale,
              c
            );
          }
        }
      }
    }

    x += 6 * scale;
  }
}

// ---------------- GENERAL DECORATIONS ----------------

void drawFrame(uint16_t background, uint16_t border) {
  rect(0, 0, W, H, background);

  ring(240, 240, 231, 3, border);
  ring(240, 240, 219, 1, border);

  disk(240, 15, 4, border);
  disk(240, 465, 4, border);
  disk(15, 240, 4, border);
  disk(465, 240, 4, border);
}

void drawSparkle(int x, int y, int size, uint16_t c) {
  rect(x - 1, y - size, 3, size * 2 + 1, c);
  rect(x - size, y - 1, size * 2 + 1, 3, c);
  disk(x, y, 2, WHITE);
}

// ---------------- NORTH POLE HOME ----------------

void drawNorthPoleHome() {
  drawFrame(HOME_RED, GOLD);

  label("MRS CLAUS", 137, 42, 3, PALE_GOLD);
  label("NORTH POLE MAGIC", 135, 76, 2, CREAM);

  rect(55, 120, 370, 78, DEEP_BLUE);
  ring(95, 159, 29, 2, SILVER);
  drawSparkle(95, 159, 19, PALE_BLUE);
  label("SNOWFALL", 150, 148, 3, WHITE);

  rect(55, 220, 370, 78, DARK_RED);
  ring(95, 259, 29, 2, GOLD);

  rect(80, 250, 30, 25, RED);
  rect(92, 250, 6, 25, GOLD);
  rect(80, 258, 30, 5, GOLD);
  label("GIFT DELIVERY", 145, 248, 2, CREAM);

  rect(55, 320, 370, 78, DARK_PURPLE);
  ring(95, 359, 29, 3, EMERALD);
  ring(95, 359, 20, 2, LIGHT_PURPLE);
  drawSparkle(95, 359, 13, LIGHT_PURPLE);
  label("CHRISTMAS PORTAL", 145, 350, 2, LIGHT_GREEN);

  label("TAP TO OPEN", 174, 432, 2, PALE_GOLD);
}

// ---------------- SNOWFALL ----------------

#define SNOW_COUNT 30

int snowX[SNOW_COUNT];
int snowY[SNOW_COUNT];
int snowSpeed[SNOW_COUNT];

void initializeSnow() {
  for (int i = 0; i < SNOW_COUNT; i++) {
    snowX[i] = random(35, 445);
    snowY[i] = random(85, 410);
    snowSpeed[i] = random(1, 4);
  }
}

void drawSnowfallBase() {
  drawFrame(DEEP_BLUE, SILVER);

  label("MRS CLAUS", 135, 35, 2, PALE_BLUE);
  label("MAGICAL SNOWFALL", 104, 68, 2, WHITE);

  disk(240, 445, 95, SILVER);
  rect(0, 420, 480, 60, DEEP_BLUE);

  rect(92, 310, 72, 85, SILVER);
  rect(80, 300, 96, 13, WHITE);
  rect(107, 330, 17, 25, DEEP_BLUE);
  rect(137, 330, 17, 25, DEEP_BLUE);

  rect(195, 270, 90, 125, SILVER);
  rect(180, 257, 120, 16, WHITE);
  rect(222, 310, 28, 85, DEEP_BLUE);
  rect(205, 290, 16, 20, ICE_BLUE);
  rect(260, 290, 16, 20, ICE_BLUE);

  rect(320, 320, 65, 75, SILVER);
  rect(310, 310, 85, 13, WHITE);
  rect(335, 340, 15, 20, DEEP_BLUE);
  rect(360, 340, 15, 20, DEEP_BLUE);

  drawSparkle(85, 125, 12, WHITE);
  drawSparkle(390, 130, 13, PALE_BLUE);
  drawSparkle(245, 155, 9, SILVER);

  label("LET IT SNOW", 156, 438, 2, WHITE);
}

void drawSnowfall() {
  drawSnowfallBase();
  initializeSnow();
}

void updateSnowfall() {
  for (int i = 0; i < SNOW_COUNT; i++) {
    disk(snowX[i], snowY[i], 2, DEEP_BLUE);

    snowY[i] += snowSpeed[i];

    if (snowY[i] > 415) {
      snowY[i] = random(85, 120);
      snowX[i] = random(35, 445);
    }

    disk(snowX[i], snowY[i], 2, WHITE);
  }
}

// ---------------- GIFT DELIVERY ----------------

void drawPresent(int x, int y, int size) {
  rect(x - size / 2, y - size / 2, size, size, RED);

  rect(x - 5, y - size / 2, 10, size, GOLD);
  rect(x - size / 2, y - 5, size, 10, GOLD);

  ring(x, y - size / 2, 12, 3, PALE_GOLD);
}

void drawGiftDelivery() {
  drawFrame(DARK_RED, GOLD);

  label("MRS CLAUS", 135, 35, 2, PALE_GOLD);
  label("GIFT DELIVERY", 112, 70, 3, CREAM);

  drawPresent(240, 175, 100);

  label("NORTH POLE", 155, 255, 2, PALE_GOLD);
  label("DISPATCH CENTER", 127, 283, 2, CREAM);

  rect(65, 325, 350, 100, CRANBERRY);
  ring(240, 350, 9, 3, GOLD);

  label("GIFTS READY", 162, 370, 2, WHITE);
  label("READY FOR DELIVERY", 123, 398, 1, PALE_GOLD);

  drawPresent(100, 150, 35);
  drawPresent(380, 150, 35);
  drawPresent(105, 285, 30);
  drawPresent(375, 285, 30);
}

// ---------------- CHRISTMAS PORTAL ----------------

void drawPortalBase() {
  drawFrame(DARK_PURPLE, EMERALD);

  label("MRS CLAUS", 135, 35, 2, LIGHT_PURPLE);
  label("CHRISTMAS MAGIC", 113, 70, 2, LIGHT_GREEN);

  // 300 x 300 portal image, centered below the heading.
  drawPortalImage();

  // Decorative rings around the portal artwork.
  ring(240, 235, 158, 4, EMERALD);
  ring(240, 235, 150, 2, LIGHT_GREEN);

  drawSparkle(75, 150, 9, LIGHT_GREEN);
  drawSparkle(405, 150, 9, LIGHT_PURPLE);
  drawSparkle(75, 330, 9, LIGHT_PURPLE);
  drawSparkle(405, 330, 9, LIGHT_GREEN);

  label("TIMELINE 003", 165, 395, 2, LIGHT_GREEN);
  label("CHRISTMAS PORTAL", 144, 430, 2, LIGHT_PURPLE);
}

void drawChristmasPortal() {
  portalRotation = 0;
  drawPortalBase();
}

// Draw the portal image again before drawing particles.
// This clears the previous particle positions without leaving trails.
void updatePortal() {
  static uint32_t frame = 0;

  drawPortalBase();

  float a = portalRotation * 0.0174533f;

  int x1 = 240 + (int)(158 * cosf(a));
  int y1 = 235 + (int)(158 * sinf(a));

  int x2 = 240 + (int)(158 * cosf(a + 3.14159f));
  int y2 = 235 + (int)(158 * sinf(a + 3.14159f));

  disk(x1, y1, 5, LIGHT_GREEN);
  disk(x2, y2, 5, LIGHT_PURPLE);

  // A small pulsing center sparkle.
  int pulseSize = 3 + (int)(2.0f * (1.0f + sinf(frame * 0.18f)));
  disk(240, 235, pulseSize, PALE_GOLD);

  portalRotation += 5;
  if (portalRotation >= 360) portalRotation = 0;

  frame++;
}

// ---------------- SCREEN CONTROL ----------------

void showHome() {
  screenMode = MODE_HOME;
  drawNorthPoleHome();
}

void showSnowfall() {
  screenMode = MODE_SNOWFALL;
  drawSnowfall();
}

void showGifts() {
  screenMode = MODE_GIFTS;
  drawGiftDelivery();
}

void showPortal() {
  screenMode = MODE_PORTAL;
  drawChristmasPortal();
}

// ---------------- BLUETOOTH COMMAND HANDLER ----------------

void handleRemoteCommand(const char* command) {
  Serial.print("Received command: ");
  Serial.println(command);

  if (strcmp(command, "SNOW") == 0) {
    showSnowfall();
  }
  else if (strcmp(command, "GIFT") == 0) {
    showGifts();
  }
  else if (strcmp(command, "PORTAL") == 0) {
    showPortal();
  }
  else if (strcmp(command, "HOME") == 0) {
    showHome();
  }
}

// ---------------- BLE CALLBACKS ----------------

class RemoteCommandCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* characteristic) override {
    String value = characteristic->getValue();

    if (value.length() == 0 || value.length() >= 16) {
      return;
    }

    char command[16] = {0};
    value.toCharArray(command, sizeof(command));

    if (commandQueue != nullptr) {
      xQueueSend(commandQueue, command, 0);
    }
  }
};

class ServerCallbacks : public BLEServerCallbacks {
  void onDisconnect(BLEServer* server) override {
    Serial.println("Wrist remote disconnected. Restarting advertising.");
    BLEDevice::startAdvertising();
  }
};

// ---------------- START BLUETOOTH RECEIVER ----------------

void startBluetoothReceiver() {
  commandQueue = xQueueCreate(5, 16);

  if (commandQueue == nullptr) {
    Serial.println("ERROR: Could not create BLE command queue.");
    return;
  }

  BLEDevice::init(BLE_DEVICE_NAME);

  BLEServer* server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  BLEService* service =
    server->createService(BLE_SERVICE_UUID);

  BLECharacteristic* commandCharacteristic =
    service->createCharacteristic(
      BLE_COMMAND_UUID,
      BLECharacteristic::PROPERTY_WRITE
    );

  commandCharacteristic->setCallbacks(
    new RemoteCommandCallbacks()
  );

  service->start();

  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(BLE_SERVICE_UUID);
  advertising->start();

  Serial.println("BLE receiver ready.");
  Serial.println("Waiting for Mrs Claus wrist remote...");
}

// ---------------- PROCESS BLUETOOTH COMMAND ----------------

void processBluetoothCommand() {
  if (commandQueue == nullptr) return;

  char command[16] = {0};

  if (xQueueReceive(commandQueue, command, 0) == pdTRUE) {
    handleRemoteCommand(command);
  }
}

// ---------------- LOCAL TOUCH CONTROL ----------------

void handleTap(int x, int y) {
  if (screenMode == MODE_HOME) {
    if (y >= 120 && y < 210) {
      showSnowfall();
    }
    else if (y >= 220 && y < 310) {
      showGifts();
    }
    else if (y >= 320 && y < 410) {
      showPortal();
    }

    return;
  }

  showHome();
}

// ---------------- SETUP ----------------

void setup() {
  Serial.begin(115200);
  delay(400);

  I2C_Init();

  TCA9554PWR_Init(0x00);
  Set_EXIO(EXIO_PIN8, Low);

  LCD_Init();
  Touch_Init();

  randomSeed(micros());

  showHome();

  startBluetoothReceiver();

  Serial.println("MRS CLAUS NORTH POLE MAGIC CENTER READY");
}

// ---------------- LOOP ----------------

void loop() {
  // Process commands received over BLE.
  processBluetoothCommand();

  // Existing touchscreen handling.
  Touch_Read_Data();

  bool down = touch_data.points > 0;
  uint32_t now = millis();

  if (down && !previousTouch) {
    touchStartX = touch_data.x;
    touchStartY = touch_data.y;
  }

  if (down) {
    touchEndX = touch_data.x;
    touchEndY = touch_data.y;
  }

  if (!down && previousTouch && now - lastTap > 220) {
    int x = touchEndX;
    int y = touchEndY;

    if (touchStartY < 100 && y - touchStartY > 70) {
      showHome();
    }
    else if (
      abs(x - touchStartX) < 45 &&
      abs(y - touchStartY) < 45
    ) {
      handleTap(x, y);
    }

    lastTap = now;
  }

  previousTouch = down;

  // Snowfall animation.
  if (
    screenMode == MODE_SNOWFALL &&
    now - lastDraw >= 65
  ) {
    lastDraw = now;
    updateSnowfall();
  }

  // Portal animation.
  if (
    screenMode == MODE_PORTAL &&
    now - lastDraw >= 180
  ) {
    lastDraw = now;
    updatePortal();
  }

  delay(15);
}
