# DIY Bluetooth Speaker with 16x8 LED Visualizer & Voice Q&A

<img src="media/bluetoothspeakerled.png" width="800">

A custom 3D-printed portable Bluetooth speaker built around an ESP32-C3 SuperMini, a 128-LED (16x8) WS2812B matrix, and a passive radiator. 

Instead of splitting Bluetooth audio inside the microcontroller, the phone streams straight to a dedicated Bluetooth Class-D amplifier while an onboard INMP441 I2S microphone listens to the room. This keeps the audio path clean and noise-free while letting the ESP32 drive real-time audio visualizers, an NTP digital clock, and a voice-activated YES/NO/IDK Q&A mode powered by the Gemini API.

## Demo

Youtube link: https://www.youtube.com/watch?v=kQ7nURNJXHs 

## Features
- **Stereo Audio + Passive Radiator:** Two full-range drivers paired with a passive radiator in a sealed 3D-printed enclosure.
- **16x8 RGB Matrix Modes:** 7 modes cycled via a rear push button—solid color, flowing rainbow rows, volume-reactive ripple, pitch & volume wave, 24-hour NTP clock, Gemini Voice Q&A, and off.
- **Voice Q&A Mode:** Listens for a spoken question, records a 1.25s 16kHz WAV clip over I2S, streams it to Gemini (`gemini-3.5-flash-lite`), and displays **YES**, **NO**, or **IDK** on the matrix.
- **Battery Monitoring:** Uses a resistor voltage divider on the 3S pack to show charge status on a dedicated rear RGB LED, rechargeable via USB-C.

---

## LED Matrix Modes

Pressing the rear push button (`GPIO 21`) cycles through the 6 active modes plus an Off state:

| Mode | Name | Description |
| :---: | :--- | :--- |
| **0** | **Solid Color** | Lights all 128 LEDs in a steady solid red ambient glow. |
| **1** | **Rainbow Rows** | Smoothly scrolls an HSV color gradient across all 16 rows. |
| **2** | **Outwards Ripple** | Expands a color-shifting circular ripple from the center of the matrix in sync with room volume. |
| **3** | **Pitch & Volume Wave** | Renders an audio wave where bar height tracks loudness and the horizontal peak slides left-to-right with pitch (zero-crossing rate). |
| **4** | **Digital Clock** | Displays the current 24-hour time (`HH:MM`) synced over Wi-Fi via NTP. |
| **5** | **Gemini Voice Q&A** | Pulses blue while listening; turns red to record a 1.25s question when you speak, yellow while querying Gemini, and displays **YES** (green), **NO** (red), or **IDK** (yellow) for 4 seconds. |
| **6** | **Off** | Turns off the LED matrix while keeping the Bluetooth speaker active. |

## Parts List (BOM)

Most modules were sourced from AliExpress:

| Component | Qty | Notes / Specs |
| :--- | :---: | :--- |
| ESP32-C3 SuperMini | 1 | Main microcontroller |
| INMP441 I2S Microphone | 1 | Digital MEMS mic for visualizer & voice capture |
| 8x8 WS2812B LED Matrix | 2 | Chained together for a 16x8 (128-LED) grid |
| Bluetooth Class-D Amp | 1 | 15W + 15W stereo board (e.g., XY-P15W) |
| Full-Range Speakers | 2 | 2" or 2.5" drivers (4Ω–8Ω) |
| Passive Radiator | 1 | Improves low-end response in a sealed box |
| 12V 3S Li-ion Battery Pack | 1 | Includes built-in BMS |
| USB-C 3S Boost Charger | 1 | 5V USB-C to 12.6V charging module |
| 12V to 5V Buck Converter (LM2596) | 1 | 3A step-down regulator for ESP32 & LEDs |
| Common-Cathode RGB LED | 1 | 4-pin rear battery indicator LED |
| SPDT Slide Switch (wired as SPST) & Push Button | 1 ea | Main power toggle + mode cycle button |
| Resistors | 6 | 4x 330Ω (LED data + R/G/B legs), 1x 100kΩ & 1x 10kΩ (battery divider) |
| Ceramic Filter Capacitor | 1 | 1 nF (marked 102) low-pass filter across 10 kΩ divider resistor |

---

## Wiring & Pinout

![Wiring Diagram](hardware/BluetoothSpeaker_schematic.pdf)

### Power Distribution
- **USB-C Charger** connects directly to the **12V 3S Battery Pack**.
- **Battery (+)** runs through the **Main Power Switch** to feed both the **Bluetooth Amp (12V)** and the **12V-to-5V Buck Converter**.
- **5V Buck Output** powers the **ESP32-C3 (5V pin)** and the **16x8 LED Matrix**.
- All modules share a common ground.

### ESP32-C3 Connections
- **16x8 Matrix DIN:** `GPIO 10` (via 330Ω resistor)
- **Battery Status RGB LED (Common Cathode):**
  - `Red` → `GPIO 4` (via 330Ω resistor)
  - `Green` → `GPIO 3` (via 330Ω resistor)
  - `Blue` → `GPIO 2` (via 330Ω resistor)
  - `Common Cathode (-)` → `GND`
- **Mode Button:** `GPIO 21` (wired to `GND`, uses internal pull-up)
- **Battery Voltage Sense:** `GPIO 0` (midpoint of 100 kΩ to switched 12V and 10 kΩ to GND, with a 1 nF ceramic filter capacitor in parallel with the 10 kΩ resistor)
- **INMP441 Mic:**
  - `VDD` → `3V3`
  - `GND` & `L/R` → `GND`
  - `WS` → `GPIO 5`
  - `SCK` → `GPIO 6`
  - `SD` → `GPIO 7`

---

## 3D Printing & Assembly

All STL files are in the `enclosure_stl_files/` folder.

1. **Print Settings:** Printed in PLA at `0.2 mm` layer height, `20–30%` infill, and `3–4` perimeters for rigidity.
2. **Rear Panel:** Install the USB-C charger, power switch, mode button, and status RGB LED.
3. **Airtight Sealing:** The passive radiator only works properly if the enclosure has zero air leaks. Seal around all speaker frames, switches, ports, and wire pass-throughs from the inside using hot glue or silicone.

---

## Firmware Setup

1. Open `firmware/speaker_code.ino` in the **Arduino IDE**.
2. Install the required library via Library Manager:
   - `Adafruit NeoPixel` *(I2S, Wi-Fi, NTP time, and TLS client libraries are built into the ESP32 board core)*
3. Under **Tools**, select **ESP32C3 Dev Module** and set **USB CDC On Boot** to **Enabled**.
4. Add your Wi-Fi credentials (`ssid`, `password`) and a free [Google AI Studio](https://aistudio.google.com/api-keys) Gemini API key (`apiKey`) near the top of `speaker_code.ino`.
5. Flash the board over USB-C.

## Usage
- Flip the rear switch on and pair your phone to the Bluetooth amp.
- Press the rear mode button (`GPIO 21`) to cycle through the 7 matrix modes.
- On Mode 5 (blinking blue center dots), ask a yes/no question out loud—the dots turn red while recording, yellow while querying Gemini, and display **YES** (green), **NO** (red), or **IDK** (yellow) on the matrix.
