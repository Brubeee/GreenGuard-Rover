// GreenGuard path guidance for the AI Thinker ESP32-CAM.
// Uses the camera as a green-row-edge sensor for rover steering.
// best.pt remains on the phone for single-photo crop-specific classification.

#include <Arduino.h>
#include "esp_camera.h"
#include "guidance_wire.h"

// AI Thinker ESP32-CAM pin map from Espressif's CameraWebServer example.
static constexpr int CAM_XCLK = 0;
static constexpr int CAM_PCLK = 22;
static constexpr int CAM_VSYNC = 25;
static constexpr int CAM_HREF = 23;
static constexpr int CAM_D0 = 5;
static constexpr int CAM_D1 = 18;
static constexpr int CAM_D2 = 19;
static constexpr int CAM_D3 = 21;
static constexpr int CAM_D4 = 36;
static constexpr int CAM_D5 = 39;
static constexpr int CAM_D6 = 34;
static constexpr int CAM_D7 = 35;
static constexpr int CAM_SDA = 26;
static constexpr int CAM_SCL = 27;
static constexpr int CAM_PWDN = 32;

// Keep the SD card interface disabled. Only TX is wired to the rover.
static constexpr int LINK_RX = 14;
static constexpr int LINK_TX = 13;
static constexpr uint32_t LINK_BAUD = 115200;
static constexpr uint32_t FRAME_PERIOD_MS = 120;

static uint16_t nextSequence = 0;
static uint32_t lastFrameMs = 0;
static bool cameraReady = false;

static bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = CAM_D0;
  config.pin_d1 = CAM_D1;
  config.pin_d2 = CAM_D2;
  config.pin_d3 = CAM_D3;
  config.pin_d4 = CAM_D4;
  config.pin_d5 = CAM_D5;
  config.pin_d6 = CAM_D6;
  config.pin_d7 = CAM_D7;
  config.pin_xclk = CAM_XCLK;
  config.pin_pclk = CAM_PCLK;
  config.pin_vsync = CAM_VSYNC;
  config.pin_href = CAM_HREF;
  config.pin_sccb_sda = CAM_SDA;
  config.pin_sccb_scl = CAM_SCL;
  config.pin_pwdn = CAM_PWDN;
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;
  config.fb_count = 1;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.jpeg_quality = 12;

  const esp_err_t result = esp_camera_init(&config);
  if (result != ESP_OK) {
    Serial.printf("Camera init failed: 0x%X\n", static_cast<unsigned>(result));
    return false;
  }
  sensor_t* sensor = esp_camera_sensor_get();
  if (sensor) {
    Serial.printf("Camera sensor PID=0x%04x\n", static_cast<unsigned>(sensor->id.PID));
    sensor->set_hmirror(sensor, 0);
    sensor->set_vflip(sensor, 0);
  }
  return true;
}

struct VisionSummary {
  uint16_t greenPermille = 0;
  uint16_t confidence = 0;
  int16_t steering = 0;
};

static uint16_t clampPermille(float value) {
  if (value < 0.0f) return 0;
  if (value > 1000.0f) return 1000;
  return static_cast<uint16_t>(value + 0.5f);
}

static VisionSummary inspectFrame(const camera_fb_t* frame) {
  VisionSummary result;
  if (!frame || frame->format != PIXFORMAT_RGB565 || frame->width < 32 || frame->height < 32) return result;

  // Sample the lower 58% of the frame, skipping pixels to keep inference light.
  const uint32_t xStart = frame->width / 12;
  const uint32_t xEnd = frame->width - xStart;
  const uint32_t yStart = frame->height * 42 / 100;
  const uint32_t yEnd = frame->height * 94 / 100;
  uint32_t counts[3] = {0, 0, 0};
  uint32_t samples[3] = {0, 0, 0};

  for (uint32_t y = yStart; y < yEnd; y += 2) {
    for (uint32_t x = xStart; x < xEnd; x += 2) {
      const uint32_t index = (y * frame->width + x) * 2;
      // Espressif's RGB565 camera frames are MSB-first (big-endian) by default.
      const uint16_t pixel = (static_cast<uint16_t>(frame->buf[index]) << 8) |
                             static_cast<uint16_t>(frame->buf[index + 1]);
      const uint8_t red = static_cast<uint8_t>(((pixel >> 11) & 0x1F) * 255 / 31);
      const uint8_t green = static_cast<uint8_t>(((pixel >> 5) & 0x3F) * 255 / 63);
      const uint8_t blue = static_cast<uint8_t>((pixel & 0x1F) * 255 / 31);
      const uint8_t zone = x < frame->width * 38 / 100 ? 0 : (x > frame->width * 62 / 100 ? 2 : 1);
      ++samples[zone];
      if (green > 38 && green > red * 1.12f && green > blue * 1.05f) ++counts[zone];
    }
  }

  const uint32_t greenTotal = counts[0] + counts[1] + counts[2];
  const uint32_t sampleTotal = samples[0] + samples[1] + samples[2];
  if (sampleTotal == 0 || samples[0] == 0 || samples[1] == 0 || samples[2] == 0) return result;

  const float left = static_cast<float>(counts[0]) / samples[0];
  const float center = static_cast<float>(counts[1]) / samples[1];
  const float right = static_cast<float>(counts[2]) / samples[2];
  const float total = static_cast<float>(greenTotal) / sampleTotal;
  result.greenPermille = static_cast<uint16_t>(clampPermille(total * 1000.0f));

  // More foliage on the left means the corridor center is to the right (positive steering).
  const float sideDifference = left - right;
  const float balance = (left + right + 0.04f);
  const float normalized = sideDifference / balance;
  float steering = normalized * 850.0f;
  if (steering < -1000.0f) steering = -1000.0f;
  if (steering > 1000.0f) steering = 1000.0f;
  result.steering = static_cast<int16_t>(steering);

  // Confidence is high only when foliage exists at the sides and the center remains open.
  const float sideSupport = (left < right ? left : right);
  const float centerClear = 1.0f - center;
  float confidence = (sideSupport * 1200.0f) + (centerClear * 280.0f) + (total * 160.0f);
  if (center > 0.55f) confidence *= 0.25f;
  if (total < 0.015f) confidence = 0.0f;
  result.confidence = clampPermille(confidence);
  return result;
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(LINK_BAUD, SERIAL_8N1, LINK_RX, LINK_TX);
  delay(300);
  cameraReady = initCamera();
  Serial.println(cameraReady ? "GreenGuard path sensor ready" : "GreenGuard path sensor stopped: camera unavailable");
}

void loop() {
  if (!cameraReady) {
    delay(100);
    return;
  }
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastFrameMs) < FRAME_PERIOD_MS) return;
  lastFrameMs = now;

  camera_fb_t* frame = esp_camera_fb_get();
  if (!frame) return;
  const VisionSummary vision = inspectFrame(frame);
  esp_camera_fb_return(frame);

  ggwire::Guidance output;
  output.sequence = nextSequence++;
  output.steering = vision.steering;
  output.confidence = vision.confidence;
  output.greenPermille = vision.greenPermille;
  char encoded[64];
  if (ggwire::encode(output, encoded, sizeof(encoded))) {
    Serial1.print(encoded);
    Serial.printf("seq=%u steer=%d conf=%u green=%u\n", output.sequence, output.steering,
                  output.confidence, output.greenPermille);
  }
}
