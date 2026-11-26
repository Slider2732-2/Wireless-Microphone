/*
WiFi Audio with WAV recording
44.1kHz, 100m range, ESP32-CAM, INMP441
Almost any other ESP32 can be used

Slider2732_ November 2026
*/


#include <Arduino.h>
#include <WiFi.h>
#include "driver/i2s_std.h"
#include <math.h>

// -----------------------------
// WiFi settings
// -----------------------------
const char* ssid = ""; // Your WiFi network 
const char* password = ""; // Your WiFi password

const char* pcIP = "192.168.1.100"; // Your PC's network IP address 
const uint16_t udpPort = 12345;

WiFiUDP udp;

// -----------------------------------
// INMP441 connections
// -----------------------------------
#define I2S_BCLK 14
#define I2S_WS   13
#define I2S_DIN  36

// -----------------------------
// Audio settings
// -----------------------------
#define SAMPLE_RATE 44100
#define FRAMES 320

int32_t i2sBuffer[FRAMES];
int16_t audioBuffer[FRAMES * 2];

i2s_chan_handle_t rx_handle = NULL;

uint32_t packetCount = 0;
uint32_t lastReport = 0;

// -----------------------------
// I2S setup
// -----------------------------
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

// -----------------------------
// Setup
// -----------------------------
void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("INMP441 UDP audio streamer");

  setupI2S();

  Serial.println("I2S microphone started");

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

  udp.begin(12346);

  Serial.println("UDP streaming ready");
}

// -----------------------------
// Main audio loop
// -----------------------------
void loop() {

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

  int framesRead = bytesRead / sizeof(int32_t);

  int32_t peak = 0;
  int64_t sumSquares = 0;

  for (int i = 0; i < framesRead; i++) {

    // Extract signed 24-bit microphone sample
    int32_t sample = i2sBuffer[i] >> 8;

    int32_t magnitude = abs(sample);

    if (magnitude > peak)
      peak = magnitude;

    sumSquares += (int64_t)sample * sample;

    // Convert 24-bit to signed 16-bit
    int16_t pcm = (int16_t)(sample >> 8);

    // Duplicate mono into stereo
    audioBuffer[i * 2] = pcm;
    audioBuffer[i * 2 + 1] = pcm;
  }

  // Send only complete 320-frame packets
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

  // Report audio levels once per second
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
