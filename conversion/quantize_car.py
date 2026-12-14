import os
import csv
import numpy as np
import torch
from PIL import Image
from torch.utils.data import Dataset, DataLoader

from esp_ppq.api import espdl_quantize_onnx

MODEL = "models/car_cnn_3class_new.onnx"
OUTPUT = "models/model.espdl"

IMAGE_DIR = "rc_car_dataset/images"
LABELS_FILE = "rc_car_dataset/labels.csv"

INPUT_SHAPE = [1, 3, 128, 128]

CALIBRATION_STEPS = 100


class CalibrationDataset(Dataset):

    def __init__(self, image_dir, labels_file):

        self.image_dir = image_dir

        with open(labels_file, newline="") as f:
            rows = list(csv.DictReader(f))

        self.images = []

        for row in rows:

            command = row["command"]

            if command not in ["forward", "left", "right"]:
                continue

            self.images.append(row["image"])

        self.images = self.images[:CALIBRATION_STEPS]

        print("Calibration images:", len(self.images))


    def __len__(self):
        return len(self.images)


    def __getitem__(self, index):

        filename = self.images[index]

        path = os.path.join(
            self.image_dir,
            filename
        )

        image = Image.open(path).convert("RGB")

        image = image.resize(
            (128, 128)
        )

        image = np.asarray(
            image,
            dtype=np.float32
        )

        image = image / 255.0

        image = image.transpose(
            2,
            0,
            1
        )

        return torch.from_numpy(image)


def collate_fn(batch):

    if isinstance(batch, torch.Tensor):
        return batch

    return torch.stack(batch)

print()
print("==============================")
print("ESP32-S3 MODEL QUANTIZATION")
print("==============================")
print()

dataset = CalibrationDataset(
    IMAGE_DIR,
    LABELS_FILE
)

dataloader = DataLoader(
    dataset,
    batch_size=1,
    shuffle=False
)

print("Model:", MODEL)
print("Output:", OUTPUT)
print("Input shape:", INPUT_SHAPE)
print("Calibration steps:", CALIBRATION_STEPS)
print()

print("Starting ESP-PPQ quantization...")
print()

quantized_graph = espdl_quantize_onnx(
    onnx_import_file=MODEL,
    espdl_export_file=OUTPUT,
    calib_dataloader=dataloader,
    calib_steps=CALIBRATION_STEPS,
    input_shape=INPUT_SHAPE,
    target="esp32s3",
    quant_type="w8a8",
    collate_fn=collate_fn,
    device="cpu",
    error_report=True,
    export_config=True,
    export_test_values=True,
    verbose=1
)

print()
print("==============================")
print("QUANTIZATION COMPLETE")
print("==============================")
print()

print("Generated:")
print(OUTPUT)

