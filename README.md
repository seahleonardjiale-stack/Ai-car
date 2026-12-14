# AI RC Car

## 1. Project Overview

An autonomous RC car built around an ESP32-CAM and an ESP32-S3.

The ESP32-CAM captures images and serves them over Wi-Fi. The ESP32-S3 retrieves the images, runs a CNN model and controls the car based on the predicted driving direction.

The current model supports three classes:

- Forward
- Left
- Right

The project includes image collection, model training, model conversion, embedded firmware and manual motor testing.

## 2. Project Structure

```text
Ai car/
│
├── conversion/
│   ├── convert_to_onnx.py
│   └── quantize_car.py
│
├── esp32cam_firmware/
│   └── esp32cam-imageProcessing.ino
│
├── esp32s3_firmware/
│   ├── main/
│   │   ├── app_main.cpp
│   │   ├── CMakeLists.txt
│   │   └── idf_component.yml
│   ├── CMakeLists.txt
│   ├── dependencies.lock.esp32s3
│   ├── partitions.csv
│   ├── sdkconfig
│   └── sdkconfig.defaults.esp32s3
│
├── models/
│   ├── car_cnn.pth
│   ├── car_cnn_3class_new.onnx
│   ├── car_cnn_3class_new.espdl
│   ├── car_cnn_3class_new.info
│   ├── car_cnn_3class_new.json
│   └── model.espdl
│
├── rc_car_dataset/
│   ├── images/
│   └── labels.csv
│
├── requirements/
│   ├── training.txt
│   ├── conversion.txt
│   └── testing.txt
│
├── tests/
│   ├── camera_test.py
│   ├── motor_test.py
│   ├── test_model.py
│   └── wasd_control.py
│
├── training/
│   ├── data_collect.py
│   ├── train.py
│   └── evaluate.py
│
└── README.md
```

## 3. Folder and File Descriptions

### conversion/

Contains model conversion scripts.

| File | Description |
|---|---|
| `convert_to_onnx.py` | Converts the PyTorch checkpoint into ONNX format. |
| `quantize_car.py` | Quantises the ONNX model into ESP-DL format for the ESP32-S3. |

### esp32cam_firmware/

Contains the ESP32-CAM Arduino firmware.

| File | Description |
|---|---|
| `esp32cam-imageProcessing.ino` | Captures images, crops and resizes them to 128 × 128 pixels, then serves them through an HTTP endpoint. |

### esp32s3_firmware/

Contains the ESP32-S3 ESP-IDF firmware.

| File | Description |
|---|---|
| `main/app_main.cpp` | Main application for Wi-Fi, image retrieval, JPEG decoding, CNN inference and motor control. |
| `main/CMakeLists.txt` | Main component build configuration. |
| `main/idf_component.yml` | ESP-IDF component dependencies. |
| `CMakeLists.txt` | Main project build configuration. |
| `dependencies.lock.esp32s3` | Records resolved component versions. |
| `partitions.csv` | Defines the flash partition layout. |
| `sdkconfig` | ESP-IDF project configuration. |
| `sdkconfig.defaults.esp32s3` | Default ESP32-S3 configuration. |

### models/

Stores trained and converted model files.

| File | Description |
|---|---|
| `car_cnn.pth` | PyTorch training checkpoint. |
| `car_cnn_3class_new.onnx` | ONNX model used by the current quantisation script. |
| `car_cnn_3class_new.espdl` | ESP-DL model output. |
| `car_cnn_3class_new.info` | Model information generated during conversion. |
| `car_cnn_3class_new.json` | Model metadata. |
| `model.espdl` | ESP-DL model embedded into the ESP32-S3 firmware. |

### rc_car_dataset/

Stores the training dataset.

| File | Description |
|---|---|
| `images/` | Collected training images. |
| `labels.csv` | Image filenames, driving commands and timestamps. |

### requirements/

Contains Python dependencies.

| File | Description |
|---|---|
| `training.txt` | Data collection and training dependencies. |
| `conversion.txt` | Model conversion dependencies. |
| `testing.txt` | Testing dependencies, including Pygame. |

### tests/

Contains individual hardware and software tests.

| File | Description |
|---|---|
| `camera_test.py` | Camera testing. |
| `motor_test.py` | Motor testing. |
| `test_model.py` | CNN inference testing. |
| `wasd_control.py` | Manual keyboard control through HTTP commands. |

### training/

Contains the data collection and model training pipeline.

| File | Description |
|---|---|
| `data_collect.py` | Collects and labels camera images. |
| `train.py` | Trains the CNN using the collected dataset. |
| `evaluate.py` | Evaluates the trained model. |

## 4. Hardware and Component Structure

### 4.1 Main Components

| Component | Function |
|---|---|
| ESP32-CAM AI Thinker | Captures and processes camera images. |
| ESP32-S3-WROOM-1 N16R8 | Main controller. Runs CNN inference and controls the car. |
| L298N motor driver | Controls motor direction and movement. |
| DC geared motors | Drive the RC car wheels. |
| RC car chassis | Supports the electronics, motors and mechanical components. |
| Battery | Supplies power to the car. |

### 4.2 System Connection Structure

```text
             ESP32-CAM
          (Camera Module)
                 |
                 | Wi-Fi
                 |
                 v
             ESP32-S3
          (Main Controller)
                 |
                 | GPIO 11-14
                 |
                 v
             L298N Driver
              /       \
             /         \
            v           v
       Left Motor   Right Motor
            |           |
            v           v
         Left Wheel  Right Wheel
```

The ESP32-CAM handles image capture. The ESP32-S3 handles image inference and motor control.

### 4.3 ESP32-S3 to L298N Pinout

The current motor driver connections are:

| ESP32-S3 GPIO | L298N Pin | Function |
|---|---|---|
| GPIO 11 | IN1 | Motor control input 1 |
| GPIO 12 | IN2 | Motor control input 2 |
| GPIO 13 | IN3 | Motor control input 3 |
| GPIO 14 | IN4 | Motor control input 4 |
| 5V | 5V | Logic power connection |
| GND | GND | Common ground |

### 4.4 L298N Motor Connections

| L298N Terminal | Connection |
|---|---|
| OUT1 | Left motor terminal 1 |
| OUT2 | Left motor terminal 2 |
| OUT3 | Right motor terminal 1 |
| OUT4 | Right motor terminal 2 |
| Motor supply input | Battery positive |
| GND | Battery negative and common ground |

The battery supplies the motor driver. The ESP32-S3 and motor driver share a common ground.

The current build uses the L298N motor outputs for the left and right drive motors.

### 4.5 Power Distribution

```text
             Battery
                |
                v
             L298N
             /    \
            /      \
           v        v
       Left Motor  Right Motor

       ESP32-S3
           |
           +------ Common GND

       ESP32-CAM
           |
           +------ Wi-Fi communication
```

Check the actual board power connections before applying power. Confirm the battery voltage and regulator connections against the hardware.

## 5. Software and Communication Architecture

### 5.1 Image Processing

The ESP32-CAM:

1. Captures a 160 × 120 image.
2. Crops the image to 160 × 80 pixels.
3. Resizes it to 128 × 128 pixels.
4. Converts the image to JPEG.
5. Serves it through an HTTP endpoint.

Camera endpoint:

```text
http://192.168.4.1/process
```

### 5.2 ESP32-S3 Inference

The ESP32-S3:

1. Connects to the ESP32-CAM Wi-Fi access point.
2. Requests the processed JPEG.
3. Decodes the JPEG into RGB888.
4. Prepares the image for the CNN.
5. Runs model inference.
6. Selects the highest-scoring output.
7. Executes the corresponding motor command.

| Output Index | Prediction | Motor Function |
|---|---|---|
| 0 | Forward | `forward()` |
| 1 | Left | `left()` |
| 2 | Right | `right()` |

### 5.3 Network Configuration

The current ESP32-S3 firmware uses:

```cpp
#define WIFI_SSID "MY car"
#define WIFI_PASS "12345678"
#define CAMERA_URL "http://192.168.4.1/process"
```

The ESP32-CAM acts as the Wi-Fi access point, and the ESP32-S3 connects as a station.

## 6. Getting Started

### 6.1 Python Environment

From the project root, create and activate a virtual environment:

```bash
python3 -m venv .venv
source .venv/bin/activate
```

Install dependencies based on the task.

Training and data collection:

```bash
pip install -r requirements/training.txt
```

Model conversion:

```bash
pip install -r requirements/conversion.txt
```

Testing:

```bash
pip install -r requirements/testing.txt
```

### 6.2 Data Collection

Connect to the ESP32-CAM Wi-Fi network and run:

```bash
python training/data_collect.py
```

The script collects images and saves their corresponding labels.

### 6.3 Model Training

Run:

```bash
python training/train.py
```

The trained checkpoint is saved as:

```text
models/car_cnn.pth
```

Evaluate the model:

```bash
python training/evaluate.py
```

### 6.4 Model Conversion

Convert the PyTorch model to ONNX:

```bash
python conversion/convert_to_onnx.py
```

Quantise the ONNX model for ESP32-S3:

```bash
python conversion/quantize_car.py
```

The quantised model is saved as:

```text
models/model.espdl
```

Note: The current quantisation script uses `models/car_cnn_3class_new.onnx` as its input.

### 6.5 ESP32-CAM Firmware

1. Open `esp32cam_firmware/esp32cam-imageProcessing.ino` in Arduino IDE.
2. Select the AI Thinker ESP32-CAM board.
3. Select the correct upload port.
4. Build and upload the firmware.
5. Connect the ESP32-S3 to the camera's Wi-Fi access point.

### 6.6 ESP32-S3 Firmware

Install ESP-IDF and activate its environment:

```bash
source ~/esp-idf/export.sh
```

Navigate to the firmware directory:

```bash
cd esp32s3_firmware
```

Set the target:

```bash
idf.py set-target esp32s3
```

Build:

```bash
idf.py build
```

The build embeds `models/model.espdl` into the firmware.

### 6.7 Testing

Run individual tests from the project root:

```bash
python tests/camera_test.py
python tests/motor_test.py
python tests/test_model.py
```

For manual keyboard control:

```bash
python tests/wasd_control.py
```

| Key | Action |
|---|---|
| W | Forward |
| S | Reverse |
| A | Left |
| D | Right |
| Q | Gentle left |
| E | Gentle right |
| Space | Stop |
| Esc | Stop and exit |

The WASD controller uses the separate motor-control API at `http://192.168.4.1:82`. It requires compatible motor-control firmware. The current autonomous image-processing firmware uses `/process` and does not provide these motor-control endpoints.

## 7. Hardware and Technical References

Use these references when checking the board pinouts and hardware connections.

| Reference | Description |
|---|---|
| [ESP32-S3-WROOM-1 Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) | Module pinout, electrical specifications and hardware details. |
| [Espressif ESP32 Camera Modules](https://www.espressif.com/en/products/modules/esp32-camera-modules) | ESP32 camera module information. |
| [ESP-IDF Documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/index.html) | ESP32-S3 firmware development and configuration. |
| [ESP-DL Documentation](https://github.com/espressif/esp-dl) | Neural network deployment and inference on ESP devices. |

For the car-specific wiring, refer to Section 4 of this README and verify the connections against the assembled hardware.

## 8. Important Configuration

Before running the system, check:

- Wi-Fi credentials.
- Camera IP address and HTTP endpoint.
- ESP32-S3 GPIO assignments.
- L298N motor output connections.
- Battery and power supply connections.
- Model filename referenced by the firmware build.
- ESP-IDF target and component dependencies.