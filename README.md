# Mrs. Claus — North Pole Magic Center 🎄✨

A two-device ESP32-S3 touchscreen control system built with Arduino IDE, featuring wireless Bluetooth communication, interactive touchscreen navigation, custom graphics, and animated Christmas portal effects.

This project uses two Waveshare ESP32-S3 displays that communicate through Bluetooth Low Energy (BLE). One device acts as a handheld remote, while the other serves as the central display and animation system.

## Project Overview

The system consists of two independently programmed ESP32-S3 devices:

| Device | Display | Primary Function |
|---|---|---|
| North Pole Magic Remote | Waveshare ESP32-S3 Touch LCD 1.69 | Touchscreen controller and BLE client |
| North Pole Magic Center | Waveshare ESP32-S3 Touch LCD 2.1 | Main display, BLE server, and animation system |

The handheld remote allows users to navigate between commands and activate different visual experiences on the circular display.

## Hardware

### 1. North Pole Magic Remote

**Waveshare ESP32-S3 Touch LCD 1.69**

- Display controller: ST7789
- Resolution: 240 × 280
- Touch controller: CST816T
- Communication: Bluetooth Low Energy
- Graphics library: Arduino_GFX

Features:
- Interactive touchscreen interface.
- Swipe left and right to navigate.
- Tap to select a command.
- Activate button to transmit commands.
- Long press to return to the home screen.
- Automatic BLE reconnection attempts.

### 2. North Pole Magic Center

**Waveshare ESP32-S3 Touch LCD 2.1**

- Display controller: ST7701
- Resolution: 480 × 480
- Touch controller: CST820
- Communication: Bluetooth Low Energy
- Custom graphics rendered using display drawing functions.

Features:
- Custom North Pole home screen.
- Animated snowfall.
- Gift delivery interface.
- Christmas portal visualization.
- Rotating portal decorations.
- Pulsing center animation.
- Local touchscreen navigation.
- BLE command reception using a FreeRTOS queue.

## System Architecture

The two devices communicate using Bluetooth Low Energy.

```text
       NORTH POLE MAGIC REMOTE
       Waveshare ESP32-S3 1.69
                  |
                  |
                  | BLE
                  |
                  v
       NORTH POLE MAGIC CENTER
       Waveshare ESP32-S3 2.1
                  |
                  |
           Display Graphics
                  |
        +---------+---------+
        |         |         |
      Snowfall   Gifts    Portal
```

The remote operates as a BLE client, while the circular display operates as a BLE server.

## Bluetooth Communication

The project uses a custom BLE service and command characteristic shared between both devices.

**BLE Device Names**

| Device | Bluetooth Name |
|---|---|
| Remote | MrsClaus-Remote |
| Magic Center | MrsClaus-MagicCenter |

**BLE UUIDs**

Service UUID:

```text
7c3a1000-8d2b-4f6a-9e1c-123456789abc
```

Command Characteristic UUID:

```text
7c3a1001-8d2b-4f6a-9e1c-123456789abc
```

### Supported Commands

| Command | Function |
|---|---|
| `SNOW` | Activates animated snowfall |
| `GIFT` | Opens the gift delivery interface |
| `PORTAL` | Opens the Christmas portal |
| `HOME` | Returns to the North Pole home screen |

Commands are transmitted from the handheld remote to the circular display.

## Remote Interface

The handheld remote provides three selectable experiences:

### Snowfall

Displays an enchanted snow globe command.

### Gift Delivery

Opens the North Pole dispatch interface.

### Christmas Portal

Activates the Christmas portal visualization on the circular display.

**Touch Controls**

| Gesture | Action |
|---|---|
| Swipe Left | Select next command |
| Swipe Right | Select previous command |
| Single Tap | Open selected command |
| Tap Activate | Send BLE command |
| Long Press | Return to home screen |

## Magic Center Interface

The circular display includes four primary modes.

### Home Screen

Displays the North Pole Magic Center menu with three selectable options.

### Snowfall

Features:
- Animated snow particles.
- Randomized snow positions.
- Variable falling speeds.
- Custom North Pole winter scenery.

### Gift Delivery

Features:
- Custom illustrated gift graphics.
- North Pole dispatch interface.
- Gift delivery status display.

### Christmas Portal

Features:
- Custom portal artwork.
- RGB565 image rendering.
- Rotating decorative rings.
- Animated particle effects.
- Pulsing center sparkle.

The portal artwork is stored in a separate header file named `portal_image.h`.

## Project Structure

Recommended Arduino project organization:

```text
Mrs-Claus-Magic-Center/
│
├── Magic_Remote/
│   └── Magic_Remote.ino
│
└── Magic_Center/
    ├── Magic_Center.ino
    ├── portal_image.h
    └── convert_portal.py
```

`portal_image.h` contains the converted RGB565 portal image data used by the circular display.

`convert_portal.py` generates the image header from the original portal artwork.

The circular display sketch also requires the Waveshare driver files:

- `I2C_Driver.h`
- `TCA9554PWR.h`
- `Display_ST7701.h`
- `Touch_CST820.h`

These should be available through the appropriate Waveshare example/library setup.

## Software Requirements

- Arduino IDE
- ESP32 Arduino Board Package
- Arduino_GFX_Library
- ESP32 BLE libraries
- Waveshare ESP32-S3 display drivers
- FreeRTOS (included with the ESP32 Arduino framework)

## Installation

### Step 1 — Configure Arduino IDE

Install Arduino IDE and configure the ESP32 board support package.

Select the appropriate ESP32-S3 board configuration for each Waveshare device.

### Step 2 — Upload the Magic Center

1. Open the Magic Center `.ino` sketch.
2. Ensure all Waveshare driver files are available.
3. Place `portal_image.h` in the sketch directory.
4. Connect the circular Waveshare display.
5. Compile and upload the sketch.

Open Serial Monitor at:

```text
115200 baud
```

Expected startup message:

```text
BLE receiver ready.
Waiting for Mrs Claus wrist remote...
MRS CLAUS NORTH POLE MAGIC CENTER READY
```

### Step 3 — Upload the Magic Remote

1. Open the Magic Remote `.ino` sketch.
2. Install or configure Arduino_GFX and ESP32 BLE support.
3. Connect the smaller Waveshare display.
4. Compile and upload the sketch.

Open Serial Monitor at:

```text
115200 baud
```

### Step 4 — Connect the Devices

1. Power on the Magic Center.
2. Wait for its BLE advertising to start.
3. Power on the Magic Remote.
4. Allow the remote to scan for the Magic Center.
5. Confirm the Bluetooth connection.

Expected connection message:

```text
Magic Center found!
CONNECTED TO NORTH POLE MAGIC CENTER!
```

The remote can now transmit commands to the circular display.

## Future Development

The project is designed to evolve into a larger interactive dimensional portal system.

Potential future additions include:

- TouchDesigner integration.
- MacBook webcam input.
- Projector-based portal visualization.
- Wi-Fi and UDP communication.
- Synchronized animations across both displays.
- Motion-responsive portal effects.
- Physical portal activation controls.
- LED lighting and mechanical servo integration.

The long-term goal is to transform the two-display system into an interactive handheld dimensional control device connected to a projected visual environment.

## Project Concept

**Mrs. Claus — North Pole Magic Center** began as an interactive Christmas-themed touchscreen project, combining embedded programming, custom graphics, wireless communication, and physical computing.

It demonstrates how multiple ESP32-S3 devices can work together to create an interactive hardware experience.

Built with Arduino IDE, C++, Waveshare ESP32-S3 hardware, and Bluetooth Low Energy.

---

**Technologies:** Arduino · C++ · ESP32-S3 · BLE · FreeRTOS · Arduino_GFX · ST7701 · ST7789 · CST820 · CST816T · Embedded Systems · Touchscreen Interfaces
