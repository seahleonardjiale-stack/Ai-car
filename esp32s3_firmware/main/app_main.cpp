#include "dl_model_base.hpp"
#include "dl_tensor_base.hpp"
#include "driver/ledc.h"

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

#include "esp_jpeg_dec.h"

static const char *TAG = "JPEG_DECODE";

#define WIFI_SSID "MY car"
#define WIFI_PASS "12345678"

#define CAMERA_URL "http://192.168.4.1/process"

#define JPEG_BUFFER_SIZE (100 * 1024)

static uint8_t *jpegBuffer = NULL;
static uint8_t *rgbBuffer = NULL;

static bool wifiConnected = false;


// ============================================================
// Wi-Fi event handler
// ============================================================

static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    }

    else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_DISCONNECTED) {

        wifiConnected = false;

        ESP_LOGI(TAG, "Wi-Fi disconnected. Reconnecting...");
        esp_wifi_connect();
    }

    else if (event_base == IP_EVENT &&
             event_id == IP_EVENT_STA_GOT_IP) {

        ip_event_got_ip_t *event =
            (ip_event_got_ip_t *)event_data;

        ESP_LOGI(TAG, "Got IP: " IPSTR,
                 IP2STR(&event->ip_info.ip));

        wifiConnected = true;
    }
}


// ============================================================
// Wi-Fi initialization
// ============================================================

static void wifi_init()
{
    ESP_ERROR_CHECK(esp_netif_init());

    ESP_ERROR_CHECK(
        esp_event_loop_create_default()
    );

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(
        esp_wifi_init(&cfg)
    );

    ESP_ERROR_CHECK(
        esp_event_handler_register(
            WIFI_EVENT,
            ESP_EVENT_ANY_ID,
            &wifi_event_handler,
            NULL
        )
    );

    ESP_ERROR_CHECK(
        esp_event_handler_register(
            IP_EVENT,
            IP_EVENT_STA_GOT_IP,
            &wifi_event_handler,
            NULL
        )
    );

    wifi_config_t wifi_config = {};

    strcpy(
        (char *)wifi_config.sta.ssid,
        WIFI_SSID
    );

    strcpy(
        (char *)wifi_config.sta.password,
        WIFI_PASS
    );

    wifi_config.sta.threshold.authmode =
        WIFI_AUTH_WPA_PSK;

    ESP_ERROR_CHECK(
        esp_wifi_set_mode(WIFI_MODE_STA)
    );

    ESP_ERROR_CHECK(
        esp_wifi_set_config(
            WIFI_IF_STA,
            &wifi_config
        )
    );

    ESP_ERROR_CHECK(
        esp_wifi_start()
    );

    ESP_LOGI(TAG, "Connecting to %s...", WIFI_SSID);

    while (!wifiConnected) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    ESP_LOGI(TAG, "Wi-Fi ready.");
}


// ============================================================
// Decode JPEG
// ============================================================

static bool decodeJPEG(
    uint8_t *jpegData,
    int jpegSize
)
{
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "=== STARTING JPEG DECODE ===");
    ESP_LOGI(TAG, "JPEG size: %d bytes", jpegSize);

    jpeg_dec_config_t config =
        DEFAULT_JPEG_DEC_CONFIG();

    config.output_type =
        JPEG_PIXEL_FORMAT_RGB888;

    config.scale.width = 0;
    config.scale.height = 0;

    config.clipper.width = 0;
    config.clipper.height = 0;

    config.rotate =
        JPEG_ROTATE_0D;

    config.block_enable = false;


    // --------------------------------------------------------
    // Open decoder
    // --------------------------------------------------------

    jpeg_dec_handle_t decoder = NULL;

    jpeg_error_t ret =
        jpeg_dec_open(
            &config,
            &decoder
        );

    if (ret != JPEG_ERR_OK) {
        ESP_LOGE(
            TAG,
            "jpeg_dec_open failed: %d",
            ret
        );

        return false;
    }


    // --------------------------------------------------------
    // Prepare input
    // --------------------------------------------------------

    jpeg_dec_io_t io = {};

    io.inbuf = jpegData;
    io.inbuf_len = jpegSize;
    io.inbuf_remain = 0;
    io.outbuf = NULL;
    io.out_size = 0;


    // --------------------------------------------------------
    // Parse JPEG header
    // --------------------------------------------------------

    jpeg_dec_header_info_t header = {};

    ret =
        jpeg_dec_parse_header(
            decoder,
            &io,
            &header
        );

    if (ret != JPEG_ERR_OK) {

        ESP_LOGE(
            TAG,
            "jpeg_dec_parse_header failed: %d",
            ret
        );

        jpeg_dec_close(decoder);

        return false;
    }


    ESP_LOGI(
        TAG,
        "JPEG dimensions: %d x %d",
        header.width,
        header.height
    );


    // --------------------------------------------------------
    // Ask decoder how much output memory is needed
    // --------------------------------------------------------

    int outputSize = 0;

    ret =
        jpeg_dec_get_outbuf_len(
            decoder,
            &outputSize
        );

    if (ret != JPEG_ERR_OK) {

        ESP_LOGE(
            TAG,
            "jpeg_dec_get_outbuf_len failed: %d",
            ret
        );

        jpeg_dec_close(decoder);

        return false;
    }


    ESP_LOGI(
        TAG,
        "Required RGB buffer: %d bytes",
        outputSize
    );


    // --------------------------------------------------------
    // Allocate aligned output buffer in PSRAM
    // --------------------------------------------------------

    rgbBuffer =
        (uint8_t *)heap_caps_aligned_alloc(
            16,
            outputSize,
            MALLOC_CAP_SPIRAM
        );

    if (rgbBuffer == NULL) {

        ESP_LOGE(
            TAG,
            "Failed to allocate RGB buffer"
        );

        jpeg_dec_close(decoder);

        return false;
    }


    ESP_LOGI(
        TAG,
        "RGB buffer allocated in PSRAM"
    );


    // --------------------------------------------------------
    // Decode
    // --------------------------------------------------------

    io.outbuf = rgbBuffer;
    io.out_size = outputSize;

    ret =
        jpeg_dec_process(
            decoder,
            &io
        );

    if (ret != JPEG_ERR_OK) {

        ESP_LOGE(
            TAG,
            "jpeg_dec_process failed: %d",
            ret
        );

        heap_caps_free(rgbBuffer);
        rgbBuffer = NULL;

        jpeg_dec_close(decoder);

        return false;
    }


    // --------------------------------------------------------
    // Success
    // --------------------------------------------------------

    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "=== JPEG DECODE SUCCESS ===");

    ESP_LOGI(
        TAG,
        "RGB output size: %d bytes",
        outputSize
    );

    ESP_LOGI(
        TAG,
        "First RGB pixel: R=%d G=%d B=%d",
        rgbBuffer[0],
        rgbBuffer[1],
        rgbBuffer[2]
    );


    // Pixel in the middle of the image
    int middlePixel =
        ((header.height / 2) * header.width +
         (header.width / 2)) * 3;

    ESP_LOGI(
        TAG,
        "Centre RGB pixel: R=%d G=%d B=%d",
        rgbBuffer[middlePixel],
        rgbBuffer[middlePixel + 1],
        rgbBuffer[middlePixel + 2]
    );


    jpeg_dec_close(decoder);

    return true;
}


// ============================================================
// Motor pins
// ============================================================

#define IN1 11
#define IN2 12
#define IN3 13
#define IN4 14

// PWM settings
#define PWM_FREQ 1000
#define PWM_RESOLUTION LEDC_TIMER_8_BIT

// LEDC channels
#define CH_IN1 LEDC_CHANNEL_0
#define CH_IN2 LEDC_CHANNEL_1
#define CH_IN3 LEDC_CHANNEL_2
#define CH_IN4 LEDC_CHANNEL_3

void setupMotors()
{
    // --------------------------------------------------------
    // PWM timer
    // --------------------------------------------------------

    ledc_timer_config_t timerConfig = {};

    timerConfig.speed_mode =
        LEDC_LOW_SPEED_MODE;

    timerConfig.timer_num =
        LEDC_TIMER_0;

    timerConfig.duty_resolution =
        PWM_RESOLUTION;

    timerConfig.freq_hz =
        PWM_FREQ;

    timerConfig.clk_cfg =
        LEDC_AUTO_CLK;

    ESP_ERROR_CHECK(
        ledc_timer_config(&timerConfig)
    );

    // --------------------------------------------------------
    // IN1
    // --------------------------------------------------------

    ledc_channel_config_t channel1 = {};

    channel1.gpio_num = IN1;
    channel1.speed_mode = LEDC_LOW_SPEED_MODE;
    channel1.channel = CH_IN1;
    channel1.intr_type = LEDC_INTR_DISABLE;
    channel1.timer_sel = LEDC_TIMER_0;
    channel1.duty = 0;
    channel1.hpoint = 0;

    ESP_ERROR_CHECK(
        ledc_channel_config(&channel1)
    );

    // --------------------------------------------------------
    // IN2
    // --------------------------------------------------------

    ledc_channel_config_t channel2 = {};

    channel2.gpio_num = IN2;
    channel2.speed_mode = LEDC_LOW_SPEED_MODE;
    channel2.channel = CH_IN2;
    channel2.intr_type = LEDC_INTR_DISABLE;
    channel2.timer_sel = LEDC_TIMER_0;
    channel2.duty = 0;
    channel2.hpoint = 0;

    ESP_ERROR_CHECK(
        ledc_channel_config(&channel2)
    );

    // --------------------------------------------------------
    // IN3
    // --------------------------------------------------------

    ledc_channel_config_t channel3 = {};

    channel3.gpio_num = IN3;
    channel3.speed_mode = LEDC_LOW_SPEED_MODE;
    channel3.channel = CH_IN3;
    channel3.intr_type = LEDC_INTR_DISABLE;
    channel3.timer_sel = LEDC_TIMER_0;
    channel3.duty = 0;
    channel3.hpoint = 0;

    ESP_ERROR_CHECK(
        ledc_channel_config(&channel3)
    );

    // --------------------------------------------------------
    // IN4
    // --------------------------------------------------------

    ledc_channel_config_t channel4 = {};

    channel4.gpio_num = IN4;
    channel4.speed_mode = LEDC_LOW_SPEED_MODE;
    channel4.channel = CH_IN4;
    channel4.intr_type = LEDC_INTR_DISABLE;
    channel4.timer_sel = LEDC_TIMER_0;
    channel4.duty = 0;
    channel4.hpoint = 0;

    ESP_ERROR_CHECK(
        ledc_channel_config(&channel4)
    );

    ESP_LOGI(
        TAG,
        "Motor PWM initialized"
    );
}

void setMotorPWM(
    int channel,
    int speed
)
{
    if (speed < 0) {
        speed = 0;
    }

    if (speed > 255) {
        speed = 255;
    }

    ledc_set_duty(
        LEDC_LOW_SPEED_MODE,
        (ledc_channel_t)channel,
        speed
    );

    ledc_update_duty(
        LEDC_LOW_SPEED_MODE,
        (ledc_channel_t)channel
    );
}


void forward(int speed)
{
    setMotorPWM(CH_IN1, 0);
    setMotorPWM(CH_IN2, speed);

    setMotorPWM(CH_IN3, 0);
    setMotorPWM(CH_IN4, speed);
}


void reverse(int speed)
{
    setMotorPWM(CH_IN1, speed);
    setMotorPWM(CH_IN2, 0);

    setMotorPWM(CH_IN3, speed);
    setMotorPWM(CH_IN4, 0);
}


void left(int speed)
{
    setMotorPWM(CH_IN1, 0);
    setMotorPWM(CH_IN2, speed);

    setMotorPWM(CH_IN3, speed);
    setMotorPWM(CH_IN4, 0);
}


void right(int speed)
{
    setMotorPWM(CH_IN1, speed);
    setMotorPWM(CH_IN2, 0);

    setMotorPWM(CH_IN3, 0);
    setMotorPWM(CH_IN4, speed);
}


void stopMotors()
{
    setMotorPWM(CH_IN1, 0);
    setMotorPWM(CH_IN2, 0);
    setMotorPWM(CH_IN3, 0);
    setMotorPWM(CH_IN4, 0);
}

// ============================================================
// Main
// ============================================================

extern const uint8_t model_espdl_start[] asm("_binary_model_espdl_start");
extern const uint8_t model_espdl_end[]   asm("_binary_model_espdl_end");

extern "C" void app_main(void)
{
    ESP_LOGI(
        TAG,
        "=== ESP32-S3 AUTONOMOUS CAR TEST ==="
    );

    // --------------------------------------------------------
    // NVS
    // --------------------------------------------------------

    esp_err_t ret =
        nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {

        ESP_ERROR_CHECK(
            nvs_flash_erase()
        );

        ESP_ERROR_CHECK(
            nvs_flash_init()
        );
    }

    // --------------------------------------------------------
    // Wi-Fi
    // --------------------------------------------------------

    wifi_init();

setupMotors();
stopMotors();

    // --------------------------------------------------------
    // Allocate JPEG buffer ONCE
    // --------------------------------------------------------

    jpegBuffer =
        (uint8_t *)heap_caps_malloc(
            JPEG_BUFFER_SIZE,
            MALLOC_CAP_SPIRAM
        );

    if (jpegBuffer == NULL) {

        ESP_LOGE(
            TAG,
            "Failed to allocate JPEG buffer"
        );

        return;
    }

    ESP_LOGI(
        TAG,
        "JPEG buffer allocated in PSRAM"
    );

    // --------------------------------------------------------
    // Load Car CNN ONCE
    // --------------------------------------------------------

    ESP_LOGI(
        TAG,
        "=============================="
    );

    ESP_LOGI(
        TAG,
        "LOADING CAR CNN"
    );

    ESP_LOGI(
        TAG,
        "=============================="
    );

    dl::Model model(
        (const char *)model_espdl_start,
        fbs::MODEL_LOCATION_IN_FLASH_RODATA
    );

    ESP_LOGI(
        TAG,
        "Car CNN loaded!"
    );

    model.print();

    dl::TensorBase *input =
        model.get_input();

    if (input == NULL) {

        ESP_LOGE(
            TAG,
            "Failed to get CNN input"
        );

        heap_caps_free(jpegBuffer);
        jpegBuffer = NULL;

        return;
    }

    ESP_LOGI(
        TAG,
        "CNN input ready"
    );

    // ========================================================
    // CONTINUOUS AUTONOMOUS LOOP
    // ========================================================

    int frameNumber = 0;

    while (true) {

        frameNumber++;

        ESP_LOGI(
            TAG,
            ""
        );

        ESP_LOGI(
            TAG,
            "================================"
        );

        ESP_LOGI(
            TAG,
            "FRAME %d",
            frameNumber
        );

        ESP_LOGI(
            TAG,
            "================================"
        );

        // ----------------------------------------------------
        // Create HTTP client for this frame
        // ----------------------------------------------------

        esp_http_client_config_t config = {};

        config.url = CAMERA_URL;
        config.timeout_ms = 5000;
        config.buffer_size = 4096;

        esp_http_client_handle_t client =
            esp_http_client_init(&config);

        if (client == NULL) {

            ESP_LOGE(
                TAG,
                "Failed to create HTTP client"
            );

            vTaskDelay(
                pdMS_TO_TICKS(500)
            );

            continue;
        }

        // ----------------------------------------------------
        // Open connection to ESP32-CAM
        // ----------------------------------------------------

        ESP_LOGI(
            TAG,
            "Requesting camera image..."
        );

        esp_err_t err =
            esp_http_client_open(
                client,
                0
            );

        if (err != ESP_OK) {

            ESP_LOGE(
                TAG,
                "HTTP connection failed: %s",
                esp_err_to_name(err)
            );

            esp_http_client_cleanup(client);

            vTaskDelay(
                pdMS_TO_TICKS(500)
            );

            continue;
        }

        // ----------------------------------------------------
        // Read HTTP headers
        // ----------------------------------------------------

        int status =
            esp_http_client_fetch_headers(client);

        int httpStatus =
            esp_http_client_get_status_code(client);

        ESP_LOGI(
            TAG,
            "HTTP status: %d",
            httpStatus
        );

        if (status < 0) {

            ESP_LOGE(
                TAG,
                "Failed to fetch HTTP headers"
            );

            esp_http_client_close(client);
            esp_http_client_cleanup(client);

            vTaskDelay(
                pdMS_TO_TICKS(500)
            );

            continue;
        }

        // ----------------------------------------------------
        // Read complete JPEG
        // ----------------------------------------------------

        int jpegSize = 0;

        uint8_t readBuffer[2048];

        while (true) {

            int len =
                esp_http_client_read(
                    client,
                    (char *)readBuffer,
                    sizeof(readBuffer)
                );

            if (len < 0) {

                ESP_LOGE(
                    TAG,
                    "HTTP read failed"
                );

                jpegSize = 0;
                break;
            }

            if (len == 0) {
                break;
            }

            if (jpegSize + len >
                JPEG_BUFFER_SIZE) {

                ESP_LOGE(
                    TAG,
                    "JPEG too large: %d bytes",
                    jpegSize + len
                );

                jpegSize = 0;
                break;
            }

            memcpy(
                jpegBuffer + jpegSize,
                readBuffer,
                len
            );

            jpegSize += len;
        }

        // ----------------------------------------------------
        // Close HTTP connection
        // ----------------------------------------------------

        esp_http_client_close(client);
        esp_http_client_cleanup(client);

        // ----------------------------------------------------
        // Check JPEG
        // ----------------------------------------------------

        if (jpegSize < 4) {

            ESP_LOGE(
                TAG,
                "Invalid JPEG received"
            );

            vTaskDelay(
                pdMS_TO_TICKS(100)
            );

            continue;
        }

        ESP_LOGI(
            TAG,
            "JPEG received: %d bytes",
            jpegSize
        );

        ESP_LOGI(
            TAG,
            "First bytes: %02X %02X",
            jpegBuffer[0],
            jpegBuffer[1]
        );

        ESP_LOGI(
            TAG,
            "Last bytes: %02X %02X",
            jpegBuffer[jpegSize - 2],
            jpegBuffer[jpegSize - 1]
        );
	
	ESP_LOGI(
	    TAG,
    	    "Response text: %.*s",
    	    jpegSize,
     	    (char *)jpegBuffer
		);

        // ----------------------------------------------------
        // Decode JPEG
        // ----------------------------------------------------

        bool decoded =
            decodeJPEG(
                jpegBuffer,
                jpegSize
            );

        if (!decoded) {

            ESP_LOGE(
                TAG,
                "JPEG decode failed"
            );

            vTaskDelay(
                pdMS_TO_TICKS(100)
            );

            continue;
        }

        // ----------------------------------------------------
        // Check RGB buffer
        // ----------------------------------------------------

        if (rgbBuffer == NULL) {

            ESP_LOGE(
                TAG,
                "RGB buffer is NULL"
            );

            vTaskDelay(
                pdMS_TO_TICKS(100)
            );

            continue;
        }

        // ----------------------------------------------------
        // Convert RGB888 image to float tensor
        // ----------------------------------------------------

        ESP_LOGI(
            TAG,
            "Running CNN..."
        );

        float *floatImage =
            (float *)heap_caps_malloc(
                128 * 128 * 3 * sizeof(float),
                MALLOC_CAP_SPIRAM
            );

        if (floatImage == NULL) {

            ESP_LOGE(
                TAG,
                "Failed to allocate float image"
            );

            heap_caps_free(rgbBuffer);
            rgbBuffer = NULL;

            vTaskDelay(
                pdMS_TO_TICKS(100)
            );

            continue;
        }

        for (
            int i = 0;
            i < 128 * 128 * 3;
            i++
        ) {

            floatImage[i] =
                (float)rgbBuffer[i]/255.0f;
        }

        // ----------------------------------------------------
        // Create temporary float tensor
        // ----------------------------------------------------

        dl::TensorBase floatTensor(
            {1, 128, 128, 3},
            floatImage,
            0,
            dl::DATA_TYPE_FLOAT,
            false
        );

        // ----------------------------------------------------
        // Copy + quantise into CNN input
        // ----------------------------------------------------

        bool assigned =
            input->assign(
                &floatTensor
            );

        if (!assigned) {

            ESP_LOGE(
                TAG,
                "Failed to assign image to CNN input"
            );

            heap_caps_free(floatImage);

            heap_caps_free(rgbBuffer);
            rgbBuffer = NULL;

            vTaskDelay(
                pdMS_TO_TICKS(100)
            );

            continue;
        }

        // ----------------------------------------------------
        // Run CNN
        // ----------------------------------------------------

        model.run();

        ESP_LOGI(
            TAG,
            "CNN inference complete"
        );

// ----------------------------------------------------
// Read CNN output
// ----------------------------------------------------

dl::TensorBase *output =
    model.get_output();

int8_t *outputData =
    output->get_element_ptr<int8_t>();

float scale =
    DL_SCALE(output->exponent);

float forwardScore =
    outputData[0] * scale;

float leftScore =
    outputData[1] * scale;

float rightScore =
    outputData[2] * scale;

// Print raw CNN output
ESP_LOGI(
    TAG,
    "RAW CNN: %d %d %d",
    outputData[0],
    outputData[1],
    outputData[2]
);

// Print converted scores
ESP_LOGI(
    TAG,
    "SCORES: forward=%.3f left=%.3f right=%.3f",
    forwardScore,
    leftScore,
    rightScore
);

// ----------------------------------------------------
// Choose prediction
// ----------------------------------------------------

int prediction = 0;

if (leftScore > forwardScore &&
    leftScore > rightScore) {

    prediction = 1;

} else if (rightScore > forwardScore &&
           rightScore > leftScore) {

    prediction = 2;
}

// ----------------------------------------------------
// Drive motors
// ----------------------------------------------------

const int MOTOR_SPEED = 128;   // 50%

if (prediction == 0) {

    ESP_LOGI(
        TAG,
        "PREDICTION: FORWARD"
    );

    forward(MOTOR_SPEED);

} else if (prediction == 1) {

    ESP_LOGI(
        TAG,
        "PREDICTION: LEFT"
    );

    left(MOTOR_SPEED);

} else {

    ESP_LOGI(
        TAG,
        "PREDICTION: RIGHT"
    );

    right(MOTOR_SPEED);
}
        // ----------------------------------------------------
        // Free per-frame buffers
        // ----------------------------------------------------

        heap_caps_free(floatImage);

        heap_caps_free(rgbBuffer);
        rgbBuffer = NULL;

        // ----------------------------------------------------
        // Small delay before next frame
        // ----------------------------------------------------

        vTaskDelay(
            pdMS_TO_TICKS(100)
        );
    }
}
