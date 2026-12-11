# DIY Bluetooth Speaker with 16x8 LED Visualizer & Voice Q&A

![Finished Speaker](media/build_photo.jpg)

A custom 3D-printed portable Bluetooth speaker built around an ESP32-C3 SuperMini, a 128-LED (16x8) WS2812B matrix, and a passive radiator. 

Instead of splitting Bluetooth audio inside the microcontroller, the phone streams straight to a dedicated Bluetooth Class-D amplifier while an onboard INMP441 I2S microphone listens to the room. This keeps the audio path clean and noise-free while letting the ESP32 drive real-time audio visualizers and a voice-activated YES/NO/IDK Q&A mode powered by the Gemini API.

## Demo

https://github.com/YOUR_USERNAME/esp32-led-matrix-speaker/raw/main/media/demo.mp4

## Features
* **Stereo Audio + Passive Radiator:** Two full-range drivers paired with a passive radiator in a sealed 3D-printed enclosure.
* **16x8 RGB Matrix Visualizer:** Multiple sound-reactive modes (bars, wave, ripple, etc.) cycled via a rear push button.
* **Voice Q&A Mode:** Listens for a spoken question, records a 16kHz WAV clip over I2S, streams it to Gemini (`gemini-3.5-flash-lite`), and displays **YES**, **NO**, or **IDK** on the matrix.
* **Battery Monitoring:** Uses a resistor voltage divider on the 3S pack to show charge status on a dedicated rear RGB LED, rechargeable via USB-C.

---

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
| 12V to 5V Buck Converter | 1 | 3A step-down regulator for ESP32 & LEDs |
| Single WS2812B LED | 1 | Rear battery indicator pixel |
| SPST Switch & Tactile Button | 1 ea | Main power toggle + mode cycle button |
| Resistors | 3 | 1x 330Ω (LED data), 1x 100kΩ & 1x 27kΩ (battery divider) |

---

## Wiring & Pinout

![Wiring Diagram](hardware/wiring_diagram.png)

### Power Distribution
* **USB-C Charger** connects directly to the **12V 3S Battery Pack**.
* **Battery (+)** runs through the **Main Power Switch** to feed both the **Bluetooth Amp (12V)** and the **12V-to-5V Buck Converter**.
* **5V Buck Output** powers the **ESP32-C3 (5V pin)**, the **16x8 LED Matrix**, and the **Battery Status LED**.
* All modules share a common ground.

### ESP32-C3 Connections
*(Update these GPIO numbers to match your sketch)*
* **16x8 Matrix DIN:** `GPIO X` (via 330Ω resistor)
* **Battery Status LED DIN:** `GPIO X`
* **Mode Button:** `GPIO X` (wired to GND, uses internal pull-up)
* **Battery Voltage Sense:** `GPIO X` (midpoint of 100kΩ to 12V and 27kΩ to GND)
* **INMP441 Mic:**
  * `VDD` → `3V3`
  * `GND` & `L/R` → `GND`
  * `SD` → `GPIO X`
  * `WS` → `GPIO X`
  * `SCK` → `GPIO X`

---

## 3D Printing & Assembly

All STL files are in the `enclosure_stl/` folder.

1. **Print Settings:** Printed in PLA at `0.2 mm` layer height, `20–30%` infill, and `3–4` perimeters for rigidity.
2. **Front Baffle:** Mount the two speaker drivers and the two chained 8x8 LED matrices. Leave a thin diffuser layer (~0.6–0.8 mm) in front of the LEDs or cover with a diffuser sheet.
3. **Rear Panel:** Install the USB-C charger, power switch, mode button, and status LED.
4. **Airtight Sealing:** The passive radiator only works properly if the enclosure has zero air leaks. Seal around all speaker frames, switches, ports, and wire pass-throughs from the inside using hot glue or silicone, and use a thin foam gasket around the rear cover.

---

## Firmware Setup

1. Open `firmware/speaker_visualizer.ino` in the **Arduino IDE**.
2. Install the required libraries via Library Manager:
   * `Adafruit NeoPixel`
   * `Adafruit NeoMatrix`
   * `Adafruit GFX Library`
3. Under **Tools**, select **ESP32C3 Dev Module** and set **USB CDC On Boot** to **Enabled**.
4. Add your Wi-Fi credentials and a free [Google AI Studio](https://aistudio.google.com/api-keys) Gemini API key at the top of the sketch (or in `secrets.h`).
5. Flash the board over USB-C.

## Usage
* Flip the rear switch on and pair your phone to the Bluetooth amp.
* Press the rear mode button to cycle through the visualizer effects.
* On the final mode (blinking blue center dots), ask a yes/no question out loud—the dots turn red while recording, yellow while querying Gemini, and display **YES** (green), **NO** (red), or **IDK** (yellow) on the matrix.
