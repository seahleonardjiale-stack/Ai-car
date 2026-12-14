import torch
import torch.nn as nn
from torchvision import transforms
from PIL import Image
import os


# ==================================================
# SETTINGS
# ==================================================

MODEL_FILE = "models/car_cnn.pth"

IMAGE_SIZE = 128


# ==================================================
# CNN
# ==================================================

class CarCNN(nn.Module):

    def __init__(self, number_of_classes):

        super().__init__()

        self.network = nn.Sequential(

            nn.Conv2d(3, 16, 3, padding=1),
            nn.ReLU(),
            nn.MaxPool2d(2),

            nn.Conv2d(16, 32, 3, padding=1),
            nn.ReLU(),
            nn.MaxPool2d(2),

            nn.Conv2d(32, 64, 3, padding=1),
            nn.ReLU(),
            nn.MaxPool2d(2),

            nn.Flatten(),

            nn.Linear(64 * 16 * 16, 128),
            nn.ReLU(),

            nn.Linear(128, number_of_classes)
        )


    def forward(self, x):

        return self.network(x)


# ==================================================
# LOAD MODEL
# ==================================================

checkpoint = torch.load(
    MODEL_FILE,
    map_location="cpu"
)

commands = checkpoint["commands"]

print("Commands:", commands)


model = CarCNN(
    len(commands)
)

model.load_state_dict(
    checkpoint["model_state"]
)

model.eval()


# ==================================================
# IMAGE TRANSFORMATION
# ==================================================

transform = transforms.Compose([
    transforms.Resize(
        (IMAGE_SIZE, IMAGE_SIZE)
    ),
    transforms.ToTensor()
])


# ==================================================
# GET IMAGE
# ==================================================

image_path = input(
    "Enter image path: "
)

if not os.path.exists(image_path):

    print("Image does not exist.")

    exit()


image = Image.open(
    image_path
).convert("RGB")


image_tensor = transform(
    image
).unsqueeze(0)


# ==================================================
# PREDICTION
# ==================================================

with torch.no_grad():

    output = model(
        image_tensor
    )

    probabilities = torch.softmax(
        output,
        dim=1
    )

    prediction = torch.argmax(
        probabilities,
        dim=1
    ).item()


command = commands[prediction]

confidence = probabilities[
    0,
    prediction
].item() * 100


# ==================================================
# RESULT
# ==================================================

print()
print("Prediction:", command)
print(
    f"Confidence: {confidence:.1f}%"
)

print()
print("All predictions:")

for i, command_name in enumerate(commands):

    percentage = (
        probabilities[0, i].item()
        * 100
    )

    print(
        f"{command_name}: {percentage:.1f}%"
    )
