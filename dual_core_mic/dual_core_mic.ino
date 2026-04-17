#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

// Pin definitions
#define I2S_WS    6
#define I2S_SCK   5
#define I2S_SD    4

#define I2S_PORT  I2S_NUM_0
#define SAMPLE_RATE     16000
#define BUFFER_SIZE     512

int32_t i2s_buffer[BUFFER_SIZE];
int16_t audio_buffer[BUFFER_SIZE];

// Queue to pass audio between cores
QueueHandle_t audioQueue;

void i2sTask(void *param) {
  size_t bytes_read;

  while (true) {
    i2s_read(I2S_PORT, i2s_buffer, sizeof(i2s_buffer), &bytes_read, portMAX_DELAY);

    int samples = bytes_read / sizeof(int32_t);

    // Convert to 16-bit
    for (int i = 0; i < samples; i++) {
      audio_buffer[i] = i2s_buffer[i] >> 14;
    }

    // Send to processing task
    xQueueSend(audioQueue, audio_buffer, portMAX_DELAY);
  }
}

void processingTask(void *param) {
  int16_t recv_buffer[BUFFER_SIZE];

  while (true) {
    if (xQueueReceive(audioQueue, recv_buffer, portMAX_DELAY)) {

      int16_t peak = 0;

      for (int i = 0; i < BUFFER_SIZE; i++) {
        int16_t sample = recv_buffer[i];

        if (sample > peak) peak = sample;
        if (-sample > peak) peak = -sample;
      }

      Serial.println(peak);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("Initializing I2S...");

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

  // Create queue (holds 4 audio buffers)
  audioQueue = xQueueCreate(4, sizeof(audio_buffer));

  // Create tasks on different cores
  xTaskCreatePinnedToCore(i2sTask, "I2S Task", 4096, NULL, 1, NULL, 0);   // Core 0
  xTaskCreatePinnedToCore(processingTask, "Processing Task", 4096, NULL, 1, NULL, 1); // Core 1

  Serial.println("System ready!");
}

void loop() {
  // Nothing here anymore
}