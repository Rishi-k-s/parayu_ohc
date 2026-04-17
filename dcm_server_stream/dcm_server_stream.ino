#include <WiFi.h>
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

// WiFi
const char* ssid = "Heckrrr";
const char* password = "123qweasd";
const char* server_ip = "172.20.124.32"; // CHANGE THIS
const int server_port = 5000;

WiFiClient client;

// I2S Pins
#define I2S_WS    6
#define I2S_SCK   5
#define I2S_SD    4

#define I2S_PORT  I2S_NUM_0
#define SAMPLE_RATE     16000
#define BUFFER_SIZE     512

int32_t i2s_buffer[BUFFER_SIZE];
int16_t audio_buffer[BUFFER_SIZE];

QueueHandle_t audioQueue;

// 🔹 I2S Task (Core 0)
void i2sTask(void *param) {
  size_t bytes_read;

  while (true) {
    i2s_read(I2S_PORT, i2s_buffer, sizeof(i2s_buffer), &bytes_read, portMAX_DELAY);

    int samples = bytes_read / sizeof(int32_t);

    for (int i = 0; i < samples; i++) {
      audio_buffer[i] = i2s_buffer[i] >> 14;
    }

    xQueueSend(audioQueue, audio_buffer, portMAX_DELAY);
  }
}

// 🔹 Processing + Streaming Task (Core 1)
void processingTask(void *param) {
  int16_t recv_buffer[BUFFER_SIZE];

  while (true) {

    // Reconnect if needed
    if (!client.connected()) {
      Serial.println("Connecting to server...");
      client.connect(server_ip, server_port);
      client.setNoDelay(true);
    }

    if (xQueueReceive(audioQueue, recv_buffer, portMAX_DELAY)) {

      // 🔸 Calculate peak (optional)
      int16_t peak = 0;
      for (int i = 0; i < BUFFER_SIZE; i++) {
        int16_t s = recv_buffer[i];
        if (s > peak) peak = s;
        if (-s > peak) peak = -s;
      }
      Serial.println(peak);

      // 🔸 Send framed packet
      if (client.connected()) {
        uint16_t packet_size = BUFFER_SIZE * sizeof(int16_t);

        client.write((uint8_t*)&packet_size, 2);
        client.write((uint8_t*)recv_buffer, packet_size);
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // WiFi connect
  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");

  // I2S config
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = BUFFER_SIZE,
    .use_apll = true,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };

  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pin_config);
  i2s_zero_dma_buffer(I2S_PORT);

  // Queue
  audioQueue = xQueueCreate(4, sizeof(audio_buffer));

  // Tasks
  xTaskCreatePinnedToCore(i2sTask, "I2S Task", 4096, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(processingTask, "Processing Task", 6144, NULL, 1, NULL, 1);

  Serial.println("Streaming started!");
}

void loop() {}