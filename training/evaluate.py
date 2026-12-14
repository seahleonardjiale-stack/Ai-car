import os
import pandas as pd
import torch
import torch.nn as nn

from torch.utils.data import Dataset, DataLoader
from torchvision import transforms

from PIL import Image

from sklearn.model_selection import train_test_split
from sklearn.metrics import confusion_matrix, classification_report


DATASET_FOLDER = "rc_car_dataset"

IMAGE_FOLDER = os.path.join(
    DATASET_FOLDER,
    "images"
)

CSV_FILE = os.path.join(
    DATASET_FOLDER,
    "labels.csv"
)

MODEL_FILE = "models/car_cnn.pth"

IMAGE_SIZE = 128
BATCH_SIZE = 32


# Load dataset
data = pd.read_csv(CSV_FILE)

print("Total images:", len(data))


# Recreate the same validation split
train_data, validation_data = train_test_split(
    data,
    test_size=0.2,
    random_state=42,
    stratify=data["command"]
)

print("Validation images:", len(validation_data))


# Load model
checkpoint = torch.load(
    MODEL_FILE,
    map_location="cpu"
)

commands = checkpoint["commands"]

print()
print("Commands:")
print(commands)


class CarCNN(nn.Module):

    def __init__(self, number_of_classes):

        super().__init__()

        self.network = nn.Sequential(

            nn.Conv2d(
                3,
                16,
                kernel_size=3,
                padding=1
            ),

            nn.ReLU(),

            nn.MaxPool2d(2),

            nn.Conv2d(
                16,
                32,
                kernel_size=3,
                padding=1
            ),

            nn.ReLU(),

            nn.MaxPool2d(2),

            nn.Conv2d(
                32,
                64,
                kernel_size=3,
                padding=1
            ),

            nn.ReLU(),

            nn.MaxPool2d(2),

            nn.Flatten(),

            nn.Linear(
                64 * 16 * 16,
                128
            ),

            nn.ReLU(),

            nn.Linear(
                128,
                number_of_classes
            )
        )


    def forward(self, x):
        return self.network(x)


model = CarCNN(
    len(commands)
)

model.load_state_dict(
    checkpoint["model_state"]
)

model.eval()


# Image processing
transform = transforms.Compose([
    transforms.Resize(
        (IMAGE_SIZE, IMAGE_SIZE)
    ),
    transforms.ToTensor()
])


class CarDataset(Dataset):

    def __init__(self, dataframe):

        self.dataframe = dataframe.reset_index(
            drop=True
        )


    def __len__(self):

        return len(self.dataframe)


    def __getitem__(self, index):

        row = self.dataframe.iloc[index]

        image_path = os.path.join(
            IMAGE_FOLDER,
            row["image"]
        )

        image = Image.open(
            image_path
        ).convert("RGB")

        image = transform(image)

        label = commands.index(
            row["command"]
        )

        return image, label


validation_dataset = CarDataset(
    validation_data
)

validation_loader = DataLoader(
    validation_dataset,
    batch_size=BATCH_SIZE,
    shuffle=False
)


# Evaluate
all_predictions = []
all_labels = []

correct = 0
total = 0

with torch.no_grad():

    for images, labels in validation_loader:

        outputs = model(images)

        predictions = outputs.argmax(
            dim=1
        )

        correct += (
            predictions == labels
        ).sum().item()

        total += labels.size(0)

        all_predictions.extend(
            predictions.tolist()
        )

        all_labels.extend(
            labels.tolist()
        )


accuracy = (
    correct / total
) * 100


print()
print("==============================")
print("OVERALL RESULTS")
print("==============================")

print(
    f"Validation accuracy: {accuracy:.2f}%"
)


# Classification report
print()
print("==============================")
print("PER-CLASS RESULTS")
print("==============================")

print(
    classification_report(
        all_labels,
        all_predictions,
        target_names=commands,
        zero_division=0
    )
)


# Confusion matrix
print()
print("==============================")
print("CONFUSION MATRIX")
print("==============================")

matrix = confusion_matrix(
    all_labels,
    all_predictions
)

print()

print(
    "Actual rows / Predicted columns"
)

print(
    "          " +
    " ".join(
        f"{command[:8]:>10}"
        for command in commands
    )
)

for i, row in enumerate(matrix):

    print(
        f"{commands[i][:8]:>10} " +
        " ".join(
            f"{value:>10}"
            for value in row
        )
    )
