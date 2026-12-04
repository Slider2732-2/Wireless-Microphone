/*
ESP32 WiFi Microphone
Slider2732_
November/December 2026

 Improved version -
 OLED updates improved
 Removed unnecessary screen draws
 Periodic check of OLED connection
 Auto OLED reinit if screen data is omitted
 Heartbeat check of microphone to PC connection
 'On Air' means WiFi conection good and recording to WAV  :)
 */


#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "driver/i2s_std.h"
#include <math.h>
#include <string.h>

// ---------------------------------
// WiFi settings
// ---------------------------------
const char* ssid = ""; // Your network username
const char* password = ""; // your network password

const char* pcIP = "192.168.1.100"; // Replace with your PC's IP address on your network

const uint16_t udpPort = 12345;
const uint16_t localPort = 12346;

WiFiUDP udp;

// ---------------------------------
// OLED settings
// ---------------------------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_SDA 26 // Pin 3 on camera connector
#define OLED_SCL 27 // Pin 5 on camera connector
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  -1
);

bool displayReady = false;

uint32_t lastDisplayUpdate = 0;
uint32_t lastOLEDProbe = 0;

bool previousOnAir = false;
bool firstDisplay = true;

int previousRSSI = 999;
int previousDots = -1;

// ---------------------------------
// PC heartbeat
// ---------------------------------
uint32_t lastHeartbeat = 0;
bool pcSeen = false;

// ---------------------------------
// INMP441 connections
// ---------------------------------
#define I2S_BCLK 14
#define I2S_WS   13
#define I2S_DIN  36 // Pin 18 on camera connector

// ---------------------------------
// Audio settings
// ---------------------------------
#define SAMPLE_RATE 44100
#define FRAMES 320

// Audio gain multiplier
#define AUDIO_GAIN 10.0f // adjust if needed to environment noise

int32_t i2sBuffer[FRAMES];
int16_t audioBuffer[FRAMES * 2];

i2s_chan_handle_t rx_handle = NULL;

uint32_t packetCount = 0;
uint32_t lastReport = 0;

// ---------------------------------
// OLED initialisation
// ---------------------------------
bool initialiseOLED() {

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(50);

  if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS)) {

    Serial.println("OLED initialisation failed");
    displayReady = false;
    return false;
  }

  displayReady = true;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("INMP441 AUDIO");
  display.println();
  display.println("Display ready");
  display.display();

  firstDisplay = true;

  Serial.println("OLED ready");

  return true;
}

// ---------------------------------
// I2C bus recovery
// ---------------------------------
void recoverOLED() {

  Serial.println("Attempting OLED recovery");

  displayReady = false;

  Wire.end();

  // Release both I2C lines
  pinMode(OLED_SDA, OUTPUT_OPEN_DRAIN);
  pinMode(OLED_SCL, OUTPUT_OPEN_DRAIN);

  digitalWrite(OLED_SDA, HIGH);
  digitalWrite(OLED_SCL, HIGH);

  delayMicroseconds(10);

  // Clock the bus up to nine times
  // in case a device is holding SDA low

  for (int i = 0; i < 9; i++) {

    digitalWrite(OLED_SCL, LOW);
    delayMicroseconds(10);

    digitalWrite(OLED_SCL, HIGH);
    delayMicroseconds(10);
  }

  // Generate a STOP condition

  digitalWrite(OLED_SDA, LOW);
  delayMicroseconds(10);

  digitalWrite(OLED_SCL, HIGH);
  delayMicroseconds(10);

  digitalWrite(OLED_SDA, HIGH);
  delayMicroseconds(10);

  // Reinitialise the OLED
  if (initialiseOLED()) {

    Serial.println("OLED recovered");

  } else {

    Serial.println("OLED recovery unsuccessful");
  }

  firstDisplay = true;
}

// ---------------------------------
// Check OLED responds
// ---------------------------------
bool probeOLED() {

  Wire.beginTransmission(OLED_ADDRESS);

  return Wire.endTransmission() == 0;
}

// ---------------------------------
// Update display
// ---------------------------------
void updateDisplay() {

  uint32_t now = millis();

  // Check the OLED periodically
  if (now - lastOLEDProbe >= 5000) {

    lastOLEDProbe = now;

    if (displayReady && !probeOLED()) {

      Serial.println("OLED not responding");

      recoverOLED();
      return;
    }

    if (!displayReady) {

      recoverOLED();
      return;
    }
  }

  if (!displayReady) return;

  bool onAir =
    pcSeen &&
    (now - lastHeartbeat < 3000);

  // Connecting animation runs twice per second
  int dots = (now / 500) % 4;

  // Only refresh at the required interval
  uint32_t interval = onAir ? 1000 : 500;

  if (now - lastDisplayUpdate < interval)
    return;

  lastDisplayUpdate = now;

  int rssi = -127;

  if (WiFi.status() == WL_CONNECTED) {
    rssi = WiFi.RSSI();
  }

  // Avoid unnecessary redraws
  bool changed =
    firstDisplay ||
    onAir != previousOnAir ||
    rssi != previousRSSI ||
    (!onAir && dots != previousDots);

  if (!changed) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Heading
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("INMP441 AUDIO");

  display.drawLine(
    0, 12, 127, 12, SSD1306_WHITE
  );

  // Main status
  if (onAir) {

    display.setTextSize(2);
    display.setCursor(28, 25);
    display.print("ON AIR");

  } else {

    display.setTextSize(1);
    display.setCursor(7, 27);
    display.print("Connecting to PC");

    display.setCursor(103, 27);

    for (int i = 0; i < dots; i++) {
      display.print(".");
    }
  }

  // Bottom information
  // Five-bar WiFi signal indicator.
  // Bars grow from left to right; inactive bars are outlined.

  int signalBars = 0;

  if (WiFi.status() == WL_CONNECTED) {
    if (rssi >= -49)      signalBars = 5;
    else if (rssi >= -59) signalBars = 4;
    else if (rssi >= -69) signalBars = 3;
    else if (rssi >= -79) signalBars = 2;
    else                  signalBars = 1;
  }

  const int barX = 4;
  const int barWidth = 5;
  const int barGap = 3;
  const int barBottom = 63;
  const int barHeights[5] = {3, 5, 7, 9, 11};

  for (int i = 0; i < 5; i++) {
    int x = barX + i * (barWidth + barGap);
    int y = barBottom - barHeights[i] + 1;

    if (i < signalBars) {
      display.fillRect(
        x, y, barWidth, barHeights[i], SSD1306_WHITE);
    } else {
      display.drawRect(
        x, y, barWidth, barHeights[i], SSD1306_WHITE);
    }
  }

  // Restore small font for the bottom-right status text
  display.setTextSize(1);
  display.setCursor(96, 54);

  if (onAir) {
    display.print("PC OK");
  }

  display.display();

  previousOnAir = onAir;
  previousRSSI = rssi;
  previousDots = dots;

  firstDisplay = false;
}

// ---------------------------------
// Receive PC heartbeat
// ---------------------------------
void checkHeartbeat() {

  int packetSize = udp.parsePacket();

  if (packetSize <= 0) return;

  char incoming[32];

  int len = udp.read(
    incoming,
    sizeof(incoming) - 1
  );

  if (len <= 0) return;

  incoming[len] = '\0';

  if (strcmp(incoming, "PC_OK") == 0) {

    lastHeartbeat = millis();
    pcSeen = true;
  }
}

// ---------------------------------
// I2S setup
// ---------------------------------
void setupI2S() {

  i2s_chan_config_t chan_cfg =
    I2S_CHANNEL_DEFAULT_CONFIG(
      I2S_NUM_0,
      I2S_ROLE_MASTER
    );

  chan_cfg.dma_desc_num = 6;
  chan_cfg.dma_frame_num = FRAMES;

  ESP_ERROR_CHECK(
    i2s_new_channel(
      &chan_cfg,
      NULL,
      &rx_handle
    )
  );

  i2s_std_config_t std_cfg = {
    .clk_cfg =
      I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),

    .slot_cfg =
      I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
        I2S_DATA_BIT_WIDTH_32BIT,
        I2S_SLOT_MODE_MONO
      ),

    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = (gpio_num_t)I2S_BCLK,
      .ws = (gpio_num_t)I2S_WS,
      .dout = I2S_GPIO_UNUSED,
      .din = (gpio_num_t)I2S_DIN,

      .invert_flags = {
        .mclk_inv = false,
        .bclk_inv = false,
        .ws_inv = false
      }
    }
  };

  // INMP441 L/R grounded = LEFT channel
  std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

  ESP_ERROR_CHECK(
    i2s_channel_init_std_mode(
      rx_handle,
      &std_cfg
    )
  );

  ESP_ERROR_CHECK(
    i2s_channel_enable(rx_handle)
  );
}

// ---------------------------------
// Setup
// ---------------------------------
void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("INMP441 WiFi audio with OLED");

  // Initialise display
  initialiseOLED();

  // Start microphone
  setupI2S();

  Serial.println("I2S microphone started");

  // Connect WiFi
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("Connected: ");
  Serial.println(WiFi.localIP());

  // UDP port for PC heartbeat
  udp.begin(localPort);

  Serial.println("UDP streaming ready");
}

// ---------------------------------
// Main audio loop
// ---------------------------------
void loop() {

  // PC heartbeat
  checkHeartbeat();

  // OLED updates
  updateDisplay();

  size_t bytesRead = 0;

  esp_err_t result = i2s_channel_read(
    rx_handle,
    i2sBuffer,
    sizeof(i2sBuffer),
    &bytesRead,
    1000
  );

  if (result != ESP_OK || bytesRead == 0) {
    return;
  }

  int framesRead =
    bytesRead / sizeof(int32_t);

  int32_t peak = 0;
  int64_t sumSquares = 0;

  for (int i = 0; i < framesRead; i++) {

    int32_t sample = i2sBuffer[i] >> 8;

    int32_t magnitude = abs(sample);

    if (magnitude > peak)
      peak = magnitude;

    sumSquares +=
      (int64_t)sample * sample;

 
    // Convert 24-bit to signed 16-bit
    int16_t pcm = (int16_t)(sample >> 8);

    // Apply digital gain, then limit to the signed 16-bit range.
    // The same amplified sample is sent to both stereo channels.
    int32_t boosted = (int32_t)(pcm * AUDIO_GAIN);

    if (boosted > 32767) boosted = 32767;
    if (boosted < -32768) boosted = -32768;

    audioBuffer[2 * i]     = (int16_t)boosted;
    audioBuffer[2 * i + 1] = (int16_t)boosted;

  }

  // Only send complete packets
  if (framesRead != FRAMES) {
    return;
  }

  udp.beginPacket(pcIP, udpPort);

  udp.write(
    (uint8_t*)audioBuffer,
    sizeof(audioBuffer)
  );

  udp.endPacket();

  packetCount++;

  // Audio level report
  if (millis() - lastReport >= 1000) {

    float rms = sqrt(
      (double)sumSquares / framesRead
    );

    float rmsPercent =
      rms / 8388608.0 * 100.0;

    float peakPercent =
      peak / 8388608.0 * 100.0;

    Serial.printf(
      "Packets: %lu  RMS: %.3f%%  Peak: %.3f%%\n",
      (unsigned long)packetCount,
      rmsPercent,
      peakPercent
    );

    lastReport = millis();
  }
}
