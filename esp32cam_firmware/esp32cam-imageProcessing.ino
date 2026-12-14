
#include <Arduino.h>
#include <esp_camera.h>
#include <img_converters.h>
#include <WiFi.h>
#include <WebServer.h>

// =====================================================
// Wi-Fi
// =====================================================

const char* ssid = "MY car";
const char* password = "12345678";

WebServer server(80);

// =====================================================
// ESP32-CAM AI Thinker camera pins
// =====================================================

#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// =====================================================
// Image dimensions
// =====================================================

#define INPUT_WIDTH       160
#define INPUT_HEIGHT      120

#define CROP_TOP          40
#define CROP_WIDTH        160
#define CROP_HEIGHT       80

#define OUTPUT_WIDTH      128
#define OUTPUT_HEIGHT     128

// =====================================================
// Camera setup
// =====================================================

void setupCamera() {

  camera_config_t config;

  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;

  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;

  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;

  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;

  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;

  config.xclk_freq_hz = 20000000;

  // Camera outputs JPEG directly
  config.pixel_format = PIXFORMAT_RGB565;

  // 320 x 240
  config.frame_size = FRAMESIZE_QQVGA;

  // JPEG quality
  config.jpeg_quality = 10;

  // Only one frame buffer
  config.fb_count = 1;

  if (psramFound()) {

    config.fb_location = CAMERA_FB_IN_PSRAM;

  } else {

    config.fb_location = CAMERA_FB_IN_DRAM;
  }

  // Don't continuously grab frames
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

  esp_err_t err = esp_camera_init(&config);

  if (err != ESP_OK) {

    Serial.printf(
      "Camera init failed: 0x%x\n",
      err
    );

    while (true) {
      delay(1000);
    }
  }

  Serial.println("Camera initialized!");
}

// =====================================================
// Process image
// =====================================================

bool processImage(
  camera_fb_t* frame,
  uint8_t* outputBuffer,
  size_t outputBufferSize,
  size_t& outputSize
) {

  Serial.println();
  Serial.println("------------------------------");
  Serial.println("Processing image");
  Serial.println("------------------------------");

  Serial.printf(
    "RGB565 frame size: %u bytes\n",
    frame->len
  );

  Serial.printf(
    "Frame dimensions: %u x %u\n",
    frame->width,
    frame->height
  );

  // ===================================================
  // 1. RGB565 → RGB888
  // ===================================================

  size_t rgbSize =
    INPUT_WIDTH *
    INPUT_HEIGHT *
    3;

  uint8_t* rgbBuffer =
    (uint8_t*)ps_malloc(rgbSize);

  if (rgbBuffer == nullptr) {

    Serial.println(
      "ERROR: RGB buffer allocation failed"
    );

    return false;
  }

  Serial.println(
    "Converting RGB565 → RGB888..."
  );

  bool converted = fmt2rgb888(
    frame->buf,
    frame->len,
    PIXFORMAT_RGB565,
    rgbBuffer
  );

  if (!converted) {

    Serial.println(
      "ERROR: RGB565 → RGB888 conversion failed"
    );

    free(rgbBuffer);

    return false;
  }

  Serial.println(
    "RGB565 → RGB888 successful"
  );

  // ===================================================
  // 2. Crop
  //
  // 160x120
  //     ↓
  // Remove top 40 pixels
  //     ↓
  // 160x80
  // ===================================================

  size_t croppedSize =
    CROP_WIDTH *
    CROP_HEIGHT *
    3;

  uint8_t* croppedBuffer =
    (uint8_t*)ps_malloc(croppedSize);

  if (croppedBuffer == nullptr) {

    Serial.println(
      "ERROR: Crop buffer allocation failed"
    );

    free(rgbBuffer);

    return false;
  }

  for (int y = 0; y < CROP_HEIGHT; y++) {

    int sourceY =
      y + CROP_TOP;

    memcpy(
      croppedBuffer +
        y * CROP_WIDTH * 3,

      rgbBuffer +
        sourceY * INPUT_WIDTH * 3,

      CROP_WIDTH * 3
    );
  }

  Serial.println(
    "Crop successful: 160x120 → 160x80"
  );

  // ===================================================
  // 3. Resize
  //
  // 160x80
  //     ↓
  // 128x128
  // ===================================================

  size_t resizedSize =
    OUTPUT_WIDTH *
    OUTPUT_HEIGHT *
    3;

  uint8_t* resizedBuffer =
    (uint8_t*)ps_malloc(resizedSize);

  if (resizedBuffer == nullptr) {

    Serial.println(
      "ERROR: Resize buffer allocation failed"
    );

    free(rgbBuffer);
    free(croppedBuffer);

    return false;
  }

  for (int y = 0; y < OUTPUT_HEIGHT; y++) {

    int sourceY =
      y * CROP_HEIGHT /
      OUTPUT_HEIGHT;

    for (int x = 0; x < OUTPUT_WIDTH; x++) {

      int sourceX =
        x * CROP_WIDTH /
        OUTPUT_WIDTH;

      int sourceIndex =
        (sourceY * CROP_WIDTH + sourceX) * 3;

      int destinationIndex =
        (y * OUTPUT_WIDTH + x) * 3;

      resizedBuffer[destinationIndex + 0] =
        croppedBuffer[sourceIndex + 0];

      resizedBuffer[destinationIndex + 1] =
        croppedBuffer[sourceIndex + 1];

      resizedBuffer[destinationIndex + 2] =
        croppedBuffer[sourceIndex + 2];
    }
  }

  Serial.println(
    "Resize successful: 160x80 → 128x128"
  );

  // ===================================================
  // 4. RGB888 → JPEG
  // ===================================================

  uint8_t* jpegBuffer = nullptr;
  size_t jpegSize = 0;

  Serial.println(
    "Compressing 128x128 image to JPEG..."
  );

  bool jpegSuccess = fmt2jpg(
    resizedBuffer,
    resizedSize,
    OUTPUT_WIDTH,
    OUTPUT_HEIGHT,
    PIXFORMAT_RGB888,
    12,
    &jpegBuffer,
    &jpegSize
  );

  if (!jpegSuccess) {

    Serial.println(
      "ERROR: JPEG compression failed"
    );

    free(rgbBuffer);
    free(croppedBuffer);
    free(resizedBuffer);

    return false;
  }

  if (jpegSize > outputBufferSize) {

    Serial.printf(
      "ERROR: JPEG too large: %u bytes\n",
      jpegSize
    );

    free(jpegBuffer);
    free(rgbBuffer);
    free(croppedBuffer);
    free(resizedBuffer);

    return false;
  }

  memcpy(
    outputBuffer,
    jpegBuffer,
    jpegSize
  );

  outputSize = jpegSize;

  free(jpegBuffer);

  Serial.printf(
    "Final JPEG size: %u bytes\n",
    outputSize
  );

  // ===================================================
  // Cleanup
  // ===================================================

  free(rgbBuffer);
  free(croppedBuffer);
  free(resizedBuffer);

  Serial.println(
    "Image processing complete!"
  );

  return true;
}


// =====================================================
// /process endpoint
// =====================================================

void handleProcess() {

  Serial.println();
  Serial.println("==============================");
  Serial.println("CAPTURING IMAGE");
  Serial.println("==============================");

  // Take one picture
  camera_fb_t* frame =
    esp_camera_fb_get();

  if (frame == nullptr) {

    Serial.println(
      "ERROR: Camera capture failed"
    );

    server.send(
      500,
      "text/plain",
      "Camera capture failed"
    );

    return;
  }

  Serial.println("Camera frame captured");

  // Allocate final JPEG buffer
  uint8_t* outputBuffer =
    (uint8_t*)ps_malloc(50000);

  if (outputBuffer == nullptr) {

    Serial.println(
      "ERROR: Output buffer allocation failed"
    );
    
    esp_camera_fb_return(frame);

    server.send(
      500,
      "text/plain",
      "Output buffer allocation failed"
    );

    return;
  }

  size_t outputSize = 0;

  bool success = processImage(
    frame,
    outputBuffer,
    50000,
    outputSize
  );

  // Return camera buffer immediately
  esp_camera_fb_return(frame);

  if (!success) {

    free(outputBuffer);

    server.send(
      500,
      "text/plain",
      "Image processing failed"
    );

    return;
  }

  // Send processed JPEG to browser

  WiFiClient client =
    server.client();

  server.setContentLength(outputSize);

  server.send(
    200,
    "image/jpeg",
    ""
  );

  client.write(
    outputBuffer,
    outputSize
  );

  free(outputBuffer);

  Serial.println(
    "Processed image sent!"
  );
}


// =====================================================
// Setup
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("==============================");
  Serial.println("ESP32-CAM IMAGE PROCESSOR");
  Serial.println("==============================");

  setupCamera();

  // Create Wi-Fi access point

  WiFi.mode(WIFI_AP);

  WiFi.softAP(
    ssid,
    password
  );

  Serial.println();
  Serial.println("Wi-Fi AP started");

  Serial.print("SSID: ");
  Serial.println(ssid);

  Serial.print("IP address: ");
  Serial.println(
    WiFi.softAPIP()
  );

  // Web server

  server.on(
    "/process",
    HTTP_GET,
    handleProcess
  );

  server.begin();

  Serial.println();
  Serial.println("Web server started");

  Serial.println(
    "Open http://192.168.4.1/process"
  );

  Serial.println();
  Serial.println("Ready!");
}


// =====================================================
// Main loop
// =====================================================

void loop() {

  server.handleClient();

  delay(1);
}
