/*
 * ===================================================================================
 * Project:       DIY Bluetooth Speaker with 16x8 LED Visualizer & Voice Q&A
 * File:          speaker_code.ino
 * Author:        Ryan Hsieh (github.com/ryanhsiehrh)
 * Date created:  August 2026 - December 2026
 * Repo:          github.com/ryanhsiehrh/bluetooth-speaker-led-visualizer
 * Demo:          https://www.youtube.com/watch?v=kQ7nURNJXHs
 *
 * Description:
 *   Firmware for an ESP32-C3 SuperMini driving a dual 8x8 WS2812B LED matrix
 *   (128 LEDs), an INMP441 I2S MEMS microphone, and a common-cathode RGB
 *   battery status LED. Implements a 7-mode non-blocking state machine with
 *   audio-reactive visualizations, a 24-hour NTP clock (UTC-7), and a
 *   voice-activated YES/NO/IDK Q&A mode streamed over TLS to the Gemini API.
 * Board Settings:
 *   Board:           ESP32C3 Dev Module
 *   USB CDC On Boot: Enabled
 * =====================================================================================
*/

//Used libraries
#include <Adafruit_NeoPixel.h>
#include <ESP_I2S.h>
#include <WiFi.h>
#include <time.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "mbedtls/base64.h"

//========================================================================================= Global variables ===========================================================================================//
//Define used pins
const int LED_PIN = 10;
const int RED_PIN = 4;
const int GREEN_PIN = 3;
const int BLUE_PIN = 2;
const int ADC_PIN = 0;
const int I2S_WS = 5;
const int I2S_SCK = 6; 
const int I2S_SDA = 7; 
const int BTN_PIN = 21;

//Matrix variables
const int NUM_LEDS = 128;
const int BRIGHTNESS = 25;
const int ROWS = 16;
const int COLS = 8;

//Mode button variables
int current_mode = 0;
const int TOTAL_MODES = 7;
bool lastPress = 1;
long lastDebounceTime = 0;

//Non-blocking timers
long last_led_update = 0;
long last_batt_update = 0;

//Variables for checking time through NTP (network time protocol)
const char* ssid = "YOUR_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* tz_info = "PCT7"; //Vancouver time zone
// NTP servers used to get the current time from the internet
const char* ntpServer1 = "pool.ntp.org";
const char* ntpServer2 = "time.nist.gov"; //backup for server1

//Variables for displaying time or letters onto matrix
//3x7 bitmap for digits 0-9, Y, E, S, N, O, I, D, K (3 bits per row, 7 rows per digit)
const uint8_t DIGITS_3X7[18][7] = {
  {0b111, 0b101, 0b101, 0b101, 0b101, 0b101, 0b111}, // 0
  {0b010, 0b110, 0b010, 0b010, 0b010, 0b010, 0b111}, // 1
  {0b111, 0b001, 0b001, 0b111, 0b100, 0b100, 0b111}, // 2
  {0b111, 0b001, 0b001, 0b111, 0b001, 0b001, 0b111}, // 3
  {0b101, 0b101, 0b101, 0b111, 0b001, 0b001, 0b001}, // 4
  {0b111, 0b100, 0b100, 0b111, 0b001, 0b001, 0b111}, // 5
  {0b111, 0b100, 0b100, 0b111, 0b101, 0b101, 0b111}, // 6
  {0b111, 0b001, 0b001, 0b001, 0b001, 0b001, 0b001}, // 7
  {0b111, 0b101, 0b101, 0b111, 0b101, 0b101, 0b111}, // 8 
  {0b111, 0b101, 0b101, 0b111, 0b001, 0b001, 0b111}, // 9
  {0b101, 0b101, 0b101, 0b111, 0b001, 0b001, 0b111}, // Y (index 10)
  {0b111, 0b100, 0b100, 0b111, 0b100, 0b100, 0b111}, // E (index 11)
  {0b111, 0b100, 0b100, 0b111, 0b001, 0b001, 0b111}, // S (index 12)
  {0b111, 0b101, 0b101, 0b101, 0b101, 0b101, 0b101}, // N (index 13)
  {0b111, 0b101, 0b101, 0b101, 0b101, 0b101, 0b111}, // O (index 14)
  {0b111, 0b010, 0b010, 0b010, 0b010, 0b010, 0b111}, // I (index 15)
  {0b110, 0b101, 0b101, 0b101, 0b101, 0b101, 0b110}, // D (index 16)
  {0b101, 0b101, 0b110, 0b100, 0b110, 0b101, 0b101}  // K (index 17)
};
const uint8_t DIGIT_X[4] = {0, 4, 9, 13}; //top left corner of a digit's x value
uint8_t digits[4];
uint8_t prev_digits[4] = {255, 255, 255, 255};
unsigned long last_check = 0;

//Variables for connecting with Gemini AI using apiKEY
const char* apiKey = "YOUR_API_KEY";

// Pre-built 44-byte WAV header for 1.25s of 16kHz, 16-bit mono audio (40,000 bytes)
const uint8_t WAV_HEADER[44] = {
  'R','I','F','F', 0x64,0x9C,0x00,0x00, 'W','A','V','E', 'f','m','t',' ',
  16,0,0,0, 1,0, 1,0, 0x80,0x3E,0,0, 0x00,0x7D,0,0, 2,0, 16,0,
  'd','a','t','a', 0x40,0x9C,0x00,0x00
};

//Create 128 pixel memory buffer
Adafruit_NeoPixel matrix(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);  //800 kHz

I2SClass i2s;  //from I2S library

//================================================================================================== Set-up ==================================================================================================//

void setup() {
  Serial.begin(115200);
  //Matrix initialization
  matrix.begin();
  matrix.setBrightness(BRIGHTNESS);
  matrix.clear();
  matrix.show();
  //Microphone initialization
  i2s.setPins(I2S_SCK, I2S_WS, -1, I2S_SDA, -1);                                                        //DOUT and MCLK is -1
  i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT);  //16000 audio captures per second, left channel (L/R tied to gnd)

  pinMode(BTN_PIN, INPUT_PULLUP);  //default high
  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);

  //RGB LED starts off
  digitalWrite(RED_PIN, LOW);
  digitalWrite(GREEN_PIN, LOW);
  digitalWrite(BLUE_PIN, LOW);

  //Connect current time to esp's clk for time mode
  connectWifi();
  syncTime();

  Serial.printf("Free Heap: %u | Largest Block: %u\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
}

//================================================================================= Checking mode button and updating battery indicator ===========================================================================//

//Check if mode button is pressed every loop cycle
void checkButton(long now) {
  bool currentPress = digitalRead(BTN_PIN);  //0 if pressed

  if (lastPress == HIGH and currentPress == LOW && (now - lastDebounceTime > 200)) {
    current_mode = (current_mode + 1) % TOTAL_MODES;
    lastDebounceTime = now;
    Serial.print("Mode changes to ");
    Serial.print(current_mode);
    Serial.print("\n");
  }
  lastPress = currentPress;
}

//Setting the RGB LED colour
void setRGB(bool r, bool g, bool b) {
  digitalWrite(RED_PIN, r ? HIGH : LOW);
  digitalWrite(GREEN_PIN, g ? HIGH : LOW);
  digitalWrite(BLUE_PIN, b ? HIGH : LOW);
}
//Check if need to change the RGB LED
void updateBattery() {
  uint32_t totalMilliVolts = 0;
  //Average out 16 voltage readings
  for (int i = 0; i < 16; i++) {
    totalMilliVolts += analogReadMilliVolts(ADC_PIN); //changes analofRead value to mV
  }

  float adc_voltage = (totalMilliVolts / 16.0) / 1000.0; 
  float batt_voltage = adc_voltage / 0.09015916334;  //average voltage divider ratio

    if (batt_voltage > 12.3) {  //white
      setRGB(1, 1, 1);
    }
    else if (batt_voltage > 11.8) {  //green
      setRGB(0, 1, 0);
    }
    else if (batt_voltage >= 10.8) {  //yellow
      setRGB(1, 1, 0);
    }
    else if (batt_voltage >= 10) {  //red
      setRGB(1, 0, 0);
    }
    else {  //led off
      setRGB(0, 0, 0);
    }
}
//======================================================================================== Microphone Readings ============================================================================================//
//Get average mivrophone value of 256 samples
// Reads 256 samples and outputs smoothed volume + pitch column (0.0 to 7.0)
void readMicAudio(float &outVol, float &outPeakCol) {
  static float smoothVol = 0.0;
  static float smoothCol = 3.5;

  int32_t sum = 0;
  int count = 0;
  int zeroCrossings = 0;
  int16_t prevSample = 0;

  for (int i = 0; i < 256; i++) {
    if (i2s.available()) {
      int16_t sample = (int16_t)i2s.read();
      sum += abs(sample);

      // Count sign flips (ignore tiny background hiss below ±30)
      if (i > 0 && abs(sample) > 30) {
        if ((prevSample < 0 && sample >= 0) || (prevSample >= 0 && sample < 0)) {
          zeroCrossings++;
        }
      }
      prevSample = sample;
      count++;
    }
  }

  float rawVol = (count > 0) ? (float)sum / count : 0.0;

  // Smooth volume: fast attack, gradual decay
  if (rawVol > smoothVol) {
    smoothVol = smoothVol * 0.4 + rawVol * 0.6;
  } else {
    smoothVol = smoothVol * 0.85 + rawVol * 0.15;
  }

  // Only shift the peak column when actual sound is present (prevents random jitter)
  if (rawVol > 60) {
    // Typical speech/music produces ~10 to 95 zero-crossings per 256 samples
    float targetCol = map(constrain(zeroCrossings, 10, 45), 10, 45, 0, 70) / 10.0;
    smoothCol = smoothCol * 0.65 + targetCol * 0.35; // Smooth horizontal glide
  }

  outVol = smoothVol;
  outPeakCol = smoothCol;
}

//========================================================================================== LED mode selection ============================================================================================//
void matrixMode() {

  switch (current_mode) {
    case 0:  //single colour
      for (int i = 0; i < NUM_LEDS; i++) {
        matrix.setPixelColor(i, matrix.Color(100, 0, 0));
      }
      matrix.show();
      break;

    case 1:  //rainbow rows
      drawRainbow();
      break;

    case 2:  //outwards ripple
      ripple();
      break;
    case 3:  //wave
      wave();
      break;
    case 4:  //time
      updateTime(); 
      break;
    case 5:  //question
      askQuestion();
      break;
    case 6:  //off
      matrix.clear();
      matrix.show();
      break;
  }
}

//Setting colour to an LED, used for raindboy, ripple, and wave modes
void setXY(int x, int y, uint32_t colour) {
  if (x < 0 || x >= 8 || y < 0 || y >= 16)  //if out of matrix
    return;

  matrix.setPixelColor((y * 8) + x, colour);
}

// Draws a landscape pixel (lx: 0..15, ly: 0..7) using setXY(), used for time and question modes
void setLandscapeXY(int lx, int ly, uint32_t color) {
  setXY(7 - ly, lx, color);
}
//=================================================================================== Code for mode 2: Rainbow Rows ================================================================================//
void drawRainbow(void) {
  static uint16_t baseHue = 0;

  for (int row = 0; row < ROWS; row++) {

    //change hue across 16 rows
    uint16_t rowHue = baseHue + row * 2000;
    uint32_t rowColour = matrix.gamma32(matrix.ColorHSV(rowHue, 255, 255));

    for (int x = 0; x < COLS; x++) {
      setXY(x, row, rowColour);
    }
  }
  matrix.show();
  baseHue += 250;
}

//=================================================================================== Code for mode 3: Outwards Ripple ============================================================================//
void ripple(void) {
  static uint16_t baseHue = 0;
  float vol = 0.0;
  float peakCol = 3.5;
  readMicAudio(vol, peakCol);

  //keep volume b/w 40 to 1800, map radius to .8 to 8.5 pixels
  float maxRadius = map( constrain( int(vol), 40, 1800), 40, 1800, 8, 85) / 10.0;

  matrix.clear();

  for(int y = 0; y < ROWS; y++) {
    for(int x = 0; x < COLS; x++) {
      float dx = x - 3.5;
      float dy = y - 7.5;
      float distance = sqrt(dx*dx + dy*dy);

      if(distance <= maxRadius) {
        uint16_t hue = baseHue - (uint16_t)(distance * 4500);
        uint32_t color = matrix.gamma32(matrix.ColorHSV(hue, 255, 255));
        setXY(x, y, color);
      }
    }
  }
  matrix.show();
  baseHue += 250; //changes colout every time function gets called
}

//==================================================================== Code for mode 4: draws a wave depending on volume (row) and pitch (column) ==============================================================//
void wave() {
  static uint16_t baseHue = 0;

  float vol = 0.0;
  float peakCol = 3.5;
  readMicAudio(vol, peakCol);

  // Map loudness to maximum half-height (0.5 = bottom line, 16.0 = full 16-row height)
  float maxHalfHeight = map(constrain((int)vol, 40, 800), 40, 800, 5, 80) / 10.0; //800 for higher heights

  matrix.clear();

  for (int x = 0; x < 8; x++) {
    // Calculate how far this column is from the current frequency peak column
    float distFromPeak = fabs(x - peakCol);

    // Bell-curve falloff: tallest at peakCol (1.0), tapering smoothly on neighbor columns
    float falloff = exp(-0.32 * distFromPeak * distFromPeak);
    float colHalfHeight = maxHalfHeight * falloff;

    int barHeight = round(colHalfHeight * 2.0); // 1 to 16 rows tall
    for (int y = 15; y >= 16 - barHeight; y--) { //goes from bottom to top
      uint16_t hue = baseHue + (x * 4500) + ((15 - y) * 2000);
      setXY(x, y, matrix.gamma32(matrix.ColorHSV(hue, 255, 255)));
    }
  }
  matrix.show();
  baseHue += 250;
}

//================================================================== Code for mode 5: writes the current time onto the led matrix =================================================================================//
void connectWifi() {
  WiFi.mode(WIFI_STA); //station mode
  WiFi.setSleep(false); // disable power saving for fast HTTPS uploads
  WiFi.begin(ssid, password);

  //wait until connected or skip after 10 seconds
  hile (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000) {
    delay(200);
  }
}

void syncTime() {
  configTime(0, 0, ntpServer1, ntpServer2); //start servers

  setenv("TZ", tz_info, 1);
  tzset();

  //wait until valid time received by ntp server
  time_t now = 0;
  while (time(&now) < 1796532780 && millis() - startSync < 5000) {// 1796532780 is the Unix time for Dec 6, 2026, 9:53pm, time of writing this code, skip after 5 seconds
    delay(200);
  }
}

//update the current time to be displayed
void updateTime() {
  if(millis() - last_check < 100) { //check only every 100ms if time changed
    return;
  }
  last_check = millis();

  struct tm time_info;
  if (!getLocalTime(&time_info, 5)) { // Populate time_info with esp's internal clock set with current time (5ms timeout)
    matrix.clear();
    setLandscapeXY(0, 0, 0x00FF88);   // corner dot while waiting for Wi-Fi time
    matrix.show();
    return;
  }

  //buffer to store time in 24 hour format
  char time_string[5];
  strftime(time_string, sizeof(time_string), "%H%M", &time_info); //takes hour and minutes and null char from the internal clock value

  matrix.clear();

  for(uint8_t i = 0; i < 4; i ++) {
    digits[i] = time_string[i] - '0'; //change char to int
    drawDigits(digits[i], DIGIT_X[i], 0x1F3199); // blue colour
  }

  matrix.show(); //updates the time again
}

//Draws the numbers into correct spots
void drawDigits(int number, int startX, uint32_t color) {
  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < 3; col++) {
      //sets the LED if both are high
      if (DIGITS_3X7[number][row] & (1 << (2 - col))) { // checks 100, then 010, then 001 (shifts 1 by 2, then by 1, then by 0)
        setLandscapeXY(startX + col, row, color);
      }
    }
  }
}

//======================================================================================== Code for mode 6: Ask questions ====================================================================================//
//Displays answer to question: 1 is YES, 2 is NO, 3 is IDK
void drawAnswer(uint8_t num) {
  matrix.clear();

  switch(num) {
    case 1: //YES in green
      drawDigits(10, 2, matrix.Color(0,100,0)); 
      drawDigits(11, 6, matrix.Color(0,100,0)); 
      drawDigits(12, 10, matrix.Color(0,100,0)); 
      break;
    case 2: //NO in red
      drawDigits(13, 4, matrix.Color(100,0,0)); 
      drawDigits(14, 9, matrix.Color(100,0,0)); 
      break;
    case 3: //IDK in yellow
      drawDigits(15, 2, matrix.Color(70,70,0)); 
      drawDigits(16, 6, matrix.Color(70,70,0)); 
      drawDigits(17, 10, matrix.Color(70,70,0)); 
      break;
    default: //IDK in yellow if no proper number received
      drawDigits(15, 2, matrix.Color(70,70,0)); 
      drawDigits(16, 6, matrix.Color(70,70,0)); 
      drawDigits(17, 10, matrix.Color(70,70,0)); 
      break;
  }

  matrix.show();
}

//Records 1.25 seconds of audio and returns base 64 wav string
char* recordWav() {
  const uint32_t num_samples = 20000;
  const uint32_t wav_size = 44 + (num_samples * 2);

  //pointer to the wav samples to store in heap
  uint8_t* wav = (uint8_t*)malloc(wav_size);

  if(!wav) { //if fail to allocate wav to heap
    return nullptr;
  }

  memcpy(wav, WAV_HEADER, 44); //copy wave name 
 
  i2s.readBytes((char*)(wav + 44), num_samples * 2); //reads audio samples

  size_t b64_len = 0;
  // ask mbedtls how many text characters the base64 version will need (passing NULL just measures size) and stores into b64_len
  // format (destination, max space, actual length output, source data addr, source length)
  mbedtls_base64_encode(NULL, 0, &b64_len, wav, wav_size);
  
  // allocate needed space and \0
  char* b64 = (char*)malloc(b64_len + 1);
  if(b64) {
    // Convert raw binary WAV bytes into safe keyboard characters (A-Z, a-z, 0-9, +, /) so JSON won't break
    mbedtls_base64_encode((unsigned char*)b64, b64_len + 1, &b64_len, wav, wav_size);
    b64[b64_len] = '\0'; // Mark the end of the text string as b64_len should stay the same as above
  }
  // frees up wav from heap so it can be used again next time
  free(wav);
  return b64;
}

// Main code for mode 6: listens for voice, chooses when to record, asks Gemini, then displays answer
void askQuestion() {
  static unsigned long holdUntil = 0;
  if (millis() < holdUntil) return;

  // blinking blue center dots (every 400ms) while waiting for voice
  matrix.clear();
  if ((millis() / 400) % 2 == 0) {
    setLandscapeXY(7, 3, 0x0078FF);
    setLandscapeXY(8, 3, 0x0078FF);
  }
  matrix.show();

  // checks current volume in room
  float vol = 0.0, dummy = 0.0;
  readMicAudio(vol, dummy);
  if (vol < 750) // return if room too quiet
    return; 

  // solid red dots while recording for 1.25s
  matrix.clear();
  setLandscapeXY(7, 3, 0xFF0000);
  setLandscapeXY(8, 3, 0xFF0000);
  matrix.show();

  char* b64Audio = recordWav(); // record and return the audio text address
  if (!b64Audio) 
    return; // return if failed to record (gets nullptr)

  // Solid yellow dots while waiting for Gemini
  matrix.clear();
  setLandscapeXY(7, 3, 0xFFC800);
  setLandscapeXY(8, 3, 0xFFC800);
  matrix.show();

  unsigned long t0 = millis();
  WiFi.setSleep(false); // ensure wifi stays awake during upload

  // set up encrypted https connection to google's servers
  WiFiClientSecure client;
  client.setInsecure();
  client.setNoDelay(true); // send TCP packets immediately without Nagle delay
  client.setTimeout(5000);

  int ans_code = 3; // default to idk
  // connect to gemini api server over port 443
  if (client.connect("generativelanguage.googleapis.com", 443)) {
    Serial.printf("Connected: %lums | ", millis() - t0);

    // build json start and end around the audio data
    String head = "{\"contents\":[{\"parts\":[{\"text\":\"Transcribe the asked question, then a line |, then ONLY 1 for YES, 2 for NO, or 3 for IDK. If there is no clear speech or question, reply ONLY NONE|3. Example: Is the sky blue?|1\"},{\"inline_data\":{\"mime_type\":\"audio/wav\",\"data\":\"";
    String tail = "\"}}]}],\"generationConfig\":{\"maxOutputTokens\":150,\"thinkingConfig\":{\"thinkingLevel\":\"minimal\"}}}";
    size_t b64Len = strlen(b64Audio);
    size_t totalLen = head.length() + b64Len + tail.length(); // total byte size of request

    // send http post headers
    client.printf("POST /v1beta/models/gemini-3.5-flash-lite:generateContent?key=%s HTTP/1.1\r\n", apiKey);
    client.println("Host: generativelanguage.googleapis.com");
    client.println("Content-Type: application/json");
    client.printf("Content-Length: %u\r\nConnection: close\r\n\r\n", totalLen);

    // stream json head, audio in 1KB chunks, and tail
    client.print(head);
    for (size_t i = 0; i < b64Len; i += 1024) {
      size_t chunk = (b64Len - i < 1024) ? (b64Len - i) : 1024;
      client.write((const uint8_t*)(b64Audio + i), chunk);
    }
    client.print(tail);
    free(b64Audio); // free audio from heap
    Serial.printf("Sent: %lums\n", millis() - t0);

    // wait until google sends a reply back
    while (client.connected() && !client.available()) delay(10);

    // read line-by-line and stop the instant we get the "text": line
    while (client.connected() || client.available()) {
      String line_str = client.readStringUntil('\n');
      int textPos = line_str.indexOf("\"text\":");
      int line = line_str.indexOf('|', textPos);
      if (textPos > 0 && line > textPos) {
        int s = line_str.indexOf('"', textPos + 7) + 1;
        Serial.println("Question: " + line_str.substring(s, line));
        ans_code = line_str.substring(line + 1, line + 2).toInt();
        break;
      }
    }
    client.stop();
  } else {
    Serial.println("Connection failed");
    free(b64Audio);
  }

  // display result on led for 4 seconds
  drawAnswer(ans_code);
  holdUntil = millis() + 4000;
}
//================================================================================================ The main loop =============================================================================================//

void loop() {
  int32_t sum = 0;
  int samplesRead = 0;

  //Code for updating mode and battery LED
  unsigned long now = millis();

  checkButton(now);

  //Updates mode operation every 15ms
  if (now - last_led_update >= 15) { 
    last_led_update = now;
    matrixMode(); 
  }

  //Updates battery indicator LED every 500ms
  if (now - last_batt_update >= 500) {
    last_batt_update = now;
    updateBattery();
  }
}
