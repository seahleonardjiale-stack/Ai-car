import torch
import torch.nn as nn


MODEL_FILE = "models/car_cnn.pth"
OUTPUT_FILE = "models/car_cnn_6class.onnx"

IMAGE_SIZE = 128


class CarCNN(nn.Module):

    def __init__(self, number_of_classes):

        super().__init__()

        self.network = nn.Sequential(

            nn.Conv2d(3, 16, kernel_size=3, padding=1),
            nn.ReLU(),
            nn.MaxPool2d(2),

            nn.Conv2d(16, 32, kernel_size=3, padding=1),
            nn.ReLU(),
            nn.MaxPool2d(2),

            nn.Conv2d(32, 64, kernel_size=3, padding=1),
            nn.ReLU(),
            nn.MaxPool2d(2),

            nn.Flatten(),

            nn.Linear(64 * 16 * 16, 128),
            nn.ReLU(),

            nn.Linear(128, number_of_classes)
        )


    def forward(self, x):

        return self.network(x)


# Load checkpoint

checkpoint = torch.load(
    MODEL_FILE,
    map_location="cpu"
)

commands = checkpoint["commands"]

print("Commands:", commands)


# Recreate model

model = CarCNN(
    len(commands)
)

model.load_state_dict(
    checkpoint["model_state"]
)

model.eval()


# Dummy input

dummy_input = torch.randn(
    1,
    3,
    IMAGE_SIZE,
    IMAGE_SIZE
)


# Export

torch.onnx.export(
    model,
    dummy_input,
    OUTPUT_FILE,
    input_names=["input"],
    output_names=["output"],
    opset_version=17
)


print()
print("ONNX model created:")
print(OUTPUT_FILE)
