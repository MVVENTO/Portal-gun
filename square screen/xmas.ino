
/*
  MRS CLAUS — NORTH POLE MAGIC REMOTE
  Waveshare ESP32-S3 Touch LCD 1.69
  ST7789 240 x 280
  CST816T Touch

  SWIPE LEFT/RIGHT: Select command
  TAP: Open command
  TAP ACTIVATE: Send command over BLE
  LONG PRESS: Return home
*/

#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEClient.h>
#include <BLEAdvertisedDevice.h>

// ---------------- DISPLAY PINS ----------------

#define LCD_DC    4
#define LCD_CS    5
#define LCD_SCK   6
#define LCD_MOSI  7
#define LCD_RST   8
#define LCD_BL    15

// ---------------- TOUCH PINS ----------------

#define TOUCH_SDA          11
#define TOUCH_SCL          10
#define TOUCH_RST          13
#define TOUCH_INT          14
#define TOUCH_ADDR         0x15
#define TOUCH_REG_GESTURE  0x01

// ---------------- COLORS ----------------

#define BLACK        0x0000
#define WHITE        0xFFFF
#define CRANBERRY    0x8808
#define RED          0xD104
#define DARK_RED     0x5000
#define GOLD         0xFEA0
#define PALE_GOLD    0xFF58
#define GREEN        0x04A0
#define DARK_GREEN   0x0220
#define CREAM        0xFFDB
#define PINK         0xF81F

#define ICE_BLUE     0x9F7F
#define SILVER       0xC618
#define PURPLE       0x781F
#define EMERALD      0x04A0

// ---------------- BLE SETTINGS ----------------

#define BLE_DEVICE_NAME "MrsClaus-MagicCenter"

#define BLE_SERVICE_UUID \
  "7c3a1000-8d2b-4f6a-9e1c-123456789abc"

#define BLE_COMMAND_UUID \
  "7c3a1001-8d2b-4f6a-9e1c-123456789abc"

static BLEClient* bleClient = nullptr;
static BLERemoteCharacteristic* commandCharacteristic = nullptr;

static bool bleConnected = false;
static unsigned long lastConnectionAttempt = 0;

// ---------------- DISPLAY ----------------

Arduino_DataBus *bus = new Arduino_ESP32SPI(
  LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI, GFX_NOT_DEFINED
);

Arduino_GFX *gfx = new Arduino_ST7789(
  bus, LCD_RST, 0, true, 240, 280
);

// ---------------- APP STATE ----------------

int selectedIcon = 0;
bool detailScreen = false;

const char* iconNames[] = {
  "SNOWFALL",
  "GIFT DELIVERY",
  "CHRISTMAS PORTAL"
};

const char* descriptions[] = {
  "ENCHANTED SNOW GLOBE",
  "NORTH POLE DISPATCH",
  "CHRISTMAS MAGIC"
};

const char* commandNames[] = {
  "SNOW",
  "GIFT",
  "PORTAL"
};

// ---------------- GESTURES ----------------

#define GESTURE_NONE        0x00
#define GESTURE_SWIPE_UP    0x01
#define GESTURE_SWIPE_DOWN  0x02
#define GESTURE_SWIPE_LEFT  0x03
#define GESTURE_SWIPE_RIGHT 0x04
#define GESTURE_SINGLE_TAP  0x05
#define GESTURE_DOUBLE_TAP  0x0B
#define GESTURE_LONG_PRESS  0x0C

// ---------------- TOUCH INIT ----------------

void touchInit() {
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
  Wire.setClock(100000);

  pinMode(TOUCH_RST, OUTPUT);

  digitalWrite(TOUCH_RST, HIGH);
  delay(20);
  digitalWrite(TOUCH_RST, LOW);
  delay(10);
  digitalWrite(TOUCH_RST, HIGH);
  delay(100);

  pinMode(TOUCH_INT, INPUT_PULLUP);

  Serial.println("Touch initialized");
}

// ---------------- READ TOUCH ----------------

bool readTouch(
  uint8_t &gesture,
  uint16_t &x,
  uint16_t &y,
  uint8_t &points
) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(TOUCH_REG_GESTURE);

  if (Wire.endTransmission(false) != 0) return false;

  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, (uint8_t)6) != 6) {
    return false;
  }

  uint8_t data[6];

  for (int i = 0; i < 6; i++) {
    data[i] = Wire.read();
  }

  gesture = data[0];
  points = data[1];

  x = ((data[2] & 0x0F) << 8) | data[3];
  y = ((data[4] & 0x0F) << 8) | data[5];

  return true;
}

// ---------------- BLE CONNECTION ----------------

bool connectToMagicCenter() {
  Serial.println("Searching for North Pole Magic Center...");

  BLEScan* scan = BLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);

  BLEScanResults results = scan->start(3, false);

  for (int i = 0; i < results.getCount(); i++) {
    BLEAdvertisedDevice device = results.getDevice(i);

    if (
      device.haveName() &&
      device.getName() == BLE_DEVICE_NAME &&
      device.isAdvertisingService(BLEUUID(BLE_SERVICE_UUID))
    ) {
      Serial.println("Magic Center found!");

      if (bleClient == nullptr) {
        bleClient = BLEDevice::createClient();
      }

      if (!bleClient->connect(&device)) {
        Serial.println("Connection failed.");
        scan->clearResults();
        return false;
      }

      BLERemoteService* service =
        bleClient->getService(BLEUUID(BLE_SERVICE_UUID));

      if (service == nullptr) {
        Serial.println("BLE service not found.");
        bleClient->disconnect();
        scan->clearResults();
        return false;
      }

      commandCharacteristic =
        service->getCharacteristic(BLEUUID(BLE_COMMAND_UUID));

      if (commandCharacteristic == nullptr) {
        Serial.println("BLE command characteristic not found.");
        bleClient->disconnect();
        scan->clearResults();
        return false;
      }

      bleConnected = true;

      Serial.println("CONNECTED TO NORTH POLE MAGIC CENTER!");

      scan->clearResults();
      return true;
    }
  }

  scan->clearResults();

  Serial.println("Magic Center not found.");
  return false;
}

void startBluetoothRemote() {
  BLEDevice::init("MrsClaus-Remote");

  Serial.println("Starting Bluetooth remote...");

  connectToMagicCenter();
}

void maintainBluetoothConnection() {
  if (bleClient != nullptr && bleClient->isConnected()) {
    bleConnected = true;
    return;
  }

  bleConnected = false;
  commandCharacteristic = nullptr;

  if (millis() - lastConnectionAttempt >= 5000) {
    lastConnectionAttempt = millis();
    connectToMagicCenter();
  }
}

void sendBluetoothCommand(const char* command) {
  maintainBluetoothConnection();

  if (
    !bleConnected ||
    commandCharacteristic == nullptr ||
    bleClient == nullptr ||
    !bleClient->isConnected()
  ) {
    Serial.println("Not connected. Command not sent.");
    return;
  }

  commandCharacteristic->writeValue(
    (uint8_t*)command,
    strlen(command),
    false
  );

  Serial.print("Sent Bluetooth command: ");
  Serial.println(command);
}

// ---------------- DECORATIONS ----------------

void drawBorder() {
  gfx->drawRoundRect(5, 5, 230, 270, 12, GOLD);
  gfx->drawRoundRect(9, 9, 222, 262, 10, PALE_GOLD);

  gfx->fillCircle(18, 18, 2, GOLD);
  gfx->fillCircle(222, 18, 2, GOLD);
  gfx->fillCircle(18, 262, 2, GOLD);
  gfx->fillCircle(222, 262, 2, GOLD);
}

void drawSnowDots() {
  int x[] = {25, 210, 38, 198, 20, 220, 55, 185};
  int y[] = {55, 65, 145, 165, 210, 225, 245, 42};

  for (int i = 0; i < 8; i++) {
    gfx->fillCircle(x[i], y[i], 2, CREAM);
  }
}

void drawSnowflake(int x, int y, uint16_t color) {
  gfx->drawLine(x-23,y,x+23,y,color);
  gfx->drawLine(x,y-23,x,y+23,color);
  gfx->drawLine(x-16,y-16,x+16,y+16,color);
  gfx->drawLine(x-16,y+16,x+16,y-16,color);

  gfx->drawLine(x-23,y,x-14,y-7,color);
  gfx->drawLine(x-23,y,x-14,y+7,color);
  gfx->drawLine(x+23,y,x+14,y-7,color);
  gfx->drawLine(x+23,y,x+14,y+7,color);

  gfx->drawLine(x,y-23,x-7,y-14,color);
  gfx->drawLine(x,y-23,x+7,y-14,color);
  gfx->drawLine(x,y+23,x-7,y+14,color);
  gfx->drawLine(x,y+23,x+7,y+14,color);
}

void drawGift(int x, int y) {
  gfx->fillRoundRect(x-27,y-9,54,42,5,RED);
  gfx->fillRect(x-5,y-9,10,42,GOLD);
  gfx->fillRect(x-27,y+5,54,7,GOLD);
  gfx->drawRoundRect(x-27,y-9,54,42,5,WHITE);

  gfx->drawLine(x,y-9,x-20,y-29,GOLD);
  gfx->drawLine(x-20,y-29,x-25,y-19,GOLD);
  gfx->drawLine(x-25,y-19,x,y-9,GOLD);

  gfx->drawLine(x,y-9,x+20,y-29,GOLD);
  gfx->drawLine(x+20,y-29,x+25,y-19,GOLD);
  gfx->drawLine(x+25,y-19,x,y-9,GOLD);
}

void drawStar(int x, int y, uint16_t color) {
  const int px[10] = {
    0,7,20,9,13,0,-13,-9,-20,-7
  };

  const int py[10] = {
    -23,-8,-6,3,18,10,18,3,-6,-8
  };

  for (int i = 0; i < 10; i++) {
    int next = (i+1)%10;
    gfx->drawLine(
      x+px[i], y+py[i],
      x+px[next], y+py[next],
      color
    );
  }

  gfx->fillCircle(x,y,4,color);
}

// ---------------- ICON DRAWING ----------------

void drawIcon(int index, int x, int y) {
  if (index == 0) drawSnowflake(x,y,WHITE);
  if (index == 1) drawGift(x,y);
  if (index == 2) drawStar(x,y,GOLD);
}

// ---------------- HOME SCREEN ----------------

void drawHomeScreen() {
  gfx->fillScreen(CRANBERRY);

  drawBorder();
  drawSnowDots();

  gfx->setTextColor(PALE_GOLD);
  gfx->setTextSize(2);
  gfx->setCursor(40,20);
  gfx->print("MRS CLAUS");

  gfx->setTextColor(CREAM);
  gfx->setTextSize(1);
  gfx->setCursor(64,43);
  gfx->print("NORTH POLE CONTROL");

  int positions[] = {100,165,230};

  for (int i = 0; i < 3; i++) {
    uint16_t circleColor =
      i == 0 ? DARK_GREEN :
      i == 1 ? RED : DARK_RED;

    gfx->fillCircle(58,positions[i],25,circleColor);
    gfx->drawCircle(58,positions[i],25,GOLD);

    drawIcon(i,58,positions[i]);

    gfx->setTextColor(CREAM);
    gfx->setTextSize(1);
    gfx->setCursor(100,positions[i]-4);
    gfx->print(iconNames[i]);

    if (i == selectedIcon) {
      gfx->drawRoundRect(
        17,positions[i]-31,206,62,10,PALE_GOLD
      );
    }
  }

  gfx->setTextColor(PALE_GOLD);
  gfx->setCursor(63,267);
  gfx->print("SWIPE TO SELECT");
}

// ---------------- DETAIL SCREEN ----------------

void drawDetailScreen() {
  gfx->fillScreen(DARK_RED);

  drawBorder();
  drawSnowDots();

  gfx->setTextColor(PALE_GOLD);
  gfx->setTextSize(1);
  gfx->setCursor(69,23);
  gfx->print("NORTH POLE");

  gfx->drawCircle(120,115,72,GOLD);
  gfx->drawCircle(120,115,65,PALE_GOLD);

  if (selectedIcon == 0) {
    gfx->fillCircle(120,115,54,ICE_BLUE);
  } else if (selectedIcon == 1) {
    gfx->fillCircle(120,115,54,RED);
  } else {
    gfx->fillCircle(120,115,54,EMERALD);
    gfx->drawCircle(120,115,61,PURPLE);
  }

  drawIcon(selectedIcon,120,115);

  gfx->setTextColor(CREAM);
  gfx->setTextSize(2);

  int textWidth = strlen(iconNames[selectedIcon])*12;
  gfx->setCursor((240-textWidth)/2,202);
  gfx->print(iconNames[selectedIcon]);

  gfx->setTextSize(1);
  gfx->setTextColor(PALE_GOLD);

  gfx->setCursor(
    120 - (strlen(descriptions[selectedIcon])*3),
    225
  );

  gfx->print(descriptions[selectedIcon]);

  gfx->fillRoundRect(62,240,116,24,7,GREEN);
  gfx->drawRoundRect(62,240,116,24,7,GOLD);

  gfx->setTextColor(WHITE);
  gfx->setCursor(91,248);
  gfx->print("ACTIVATE");
}

// ---------------- ACTIVATE COMMAND ----------------

void activateIcon() {
  Serial.print("MRS CLAUS COMMAND: ");
  Serial.println(commandNames[selectedIcon]);

  sendBluetoothCommand(commandNames[selectedIcon]);
}

// ---------------- NAVIGATION ----------------

void moveSelection(int direction) {
  selectedIcon += direction;

  if (selectedIcon < 0) selectedIcon = 2;
  if (selectedIcon > 2) selectedIcon = 0;

  drawHomeScreen();
}

// ---------------- TOUCH HANDLING ----------------

void handleTouch(
  uint8_t gesture,
  uint16_t x,
  uint16_t y,
  uint8_t points
) {
  if (gesture == GESTURE_SWIPE_LEFT) {
    if (!detailScreen) moveSelection(1);
    return;
  }

  if (gesture == GESTURE_SWIPE_RIGHT) {
    if (!detailScreen) moveSelection(-1);
    return;
  }

  if (gesture == GESTURE_LONG_PRESS) {
    detailScreen = false;
    drawHomeScreen();
    return;
  }

  if (gesture == GESTURE_SINGLE_TAP) {
    if (detailScreen) {
      // ACTIVATE button
      if (x >= 62 && x <= 178 && y >= 240 && y <= 264) {
        activateIcon();
      }
    } else {
      if (y < 133) selectedIcon = 0;
      else if (y < 198) selectedIcon = 1;
      else selectedIcon = 2;

      detailScreen = true;
      drawDetailScreen();
    }
  }
}

// ---------------- SETUP ----------------

void setup() {
  Serial.begin(115200);

  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);

  if (!gfx->begin()) {
    Serial.println("Display initialization failed!");
    while (true) delay(100);
  }

  touchInit();
  drawHomeScreen();

  startBluetoothRemote();

  Serial.println("Mrs Claus North Pole Remote Ready!");
}

// ---------------- LOOP ----------------

void loop() {
  static unsigned long lastTouchCheck = 0;

  if (millis() - lastTouchCheck >= 40) {
    lastTouchCheck = millis();

    uint8_t gesture = 0;
    uint8_t points = 0;
    uint16_t x = 0;
    uint16_t y = 0;

    if (readTouch(gesture, x, y, points)) {
      if (gesture != GESTURE_NONE || points > 0) {
        handleTouch(gesture, x, y, points);
        delay(220);
      }
    }
  }

  // Reconnect if the round screen disconnects.
  maintainBluetoothConnection();
}
