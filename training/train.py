import os
import pandas as pd
import torch
import torch.nn as nn

from torch.utils.data import Dataset, DataLoader
from torchvision import transforms

from PIL import Image

from sklearn.model_selection import train_test_split


# ==================================================
# SETTINGS
# ==================================================

DATASET_FOLDER = "rc_car_dataset"

IMAGE_FOLDER = os.path.join(
    DATASET_FOLDER,
    "images"
)

CSV_FILE = os.path.join(
    DATASET_FOLDER,
    "labels.csv"
)

IMAGE_SIZE = 128

IMAGE_HEIGHT = IMAGE_SIZE/3

BATCH_SIZE = 32

EPOCHS = 15

LEARNING_RATE = 0.001


# ==================================================
# LOAD DATA
# ==================================================

data = pd.read_csv(CSV_FILE)

data = data[
    data["command"].isin([
        "forward",
        "left",
        "right"
    ])
]

print("Total images:", len(data))

print()
print("Images per command:")
print(data["command"].value_counts())


# ==================================================
# COMMAND LABELS
# ==================================================

commands = sorted(
    data["command"].unique()
)

command_to_number = {
    command: i
    for i, command in enumerate(commands)
}

number_to_command = {
    i: command
    for command, i in command_to_number.items()
}

print()
print("Commands:")
print(command_to_number)


# ==================================================
# TRAIN / VALIDATION SPLIT
# ==================================================

train_data, validation_data = train_test_split(
    data,
    test_size=0.2,
    random_state=42,
    stratify=data["command"]
)

print()
print("Training images:", len(train_data))
print("Validation images:", len(validation_data))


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
# DATASET
# ==================================================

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

        label = command_to_number[
            row["command"]
        ]

        return image, label


# ==================================================
# DATA LOADERS
# ==================================================

train_dataset = CarDataset(
    train_data
)

validation_dataset = CarDataset(
    validation_data
)


train_loader = DataLoader(
    train_dataset,
    batch_size=BATCH_SIZE,
    shuffle=True
)

validation_loader = DataLoader(
    validation_dataset,
    batch_size=BATCH_SIZE,
    shuffle=False
)


# ==================================================
# CNN
# ==================================================

class CarCNN(nn.Module):

    def __init__(self, number_of_classes):

        super().__init__()

        self.network = nn.Sequential(

            # 128 x 128
            nn.Conv2d(
                3,
                16,
                kernel_size=3,
                padding=1
            ),

            nn.ReLU(),

            nn.MaxPool2d(2),

            # 64 x 64
            nn.Conv2d(
                16,
                32,
                kernel_size=3,
                padding=1
            ),

            nn.ReLU(),

            nn.MaxPool2d(2),

            # 32 x 32
            nn.Conv2d(
                32,
                64,
                kernel_size=3,
                padding=1
            ),

            nn.ReLU(),

            nn.MaxPool2d(2),

            # 16 x 16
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


# ==================================================
# DEVICE
# ==================================================

if torch.backends.mps.is_available():

    device = torch.device("mps")

else:

    device = torch.device("cpu")


print()
print("Training device:", device)


# ==================================================
# CREATE MODEL
# ==================================================

model = CarCNN(
    len(commands)
)

model = model.to(device)


# ==================================================
# LOSS + OPTIMIZER
# ==================================================

loss_function = nn.CrossEntropyLoss()

optimizer = torch.optim.Adam(
    model.parameters(),
    lr=LEARNING_RATE
)


# ==================================================
# TRAIN
# ==================================================

for epoch in range(EPOCHS):

    model.train()

    total_loss = 0

    correct = 0

    total = 0


    for images, labels in train_loader:

        images = images.to(device)

        labels = labels.to(device)


        optimizer.zero_grad()


        outputs = model(images)


        loss = loss_function(
            outputs,
            labels
        )


        loss.backward()


        optimizer.step()


        total_loss += loss.item()


        predictions = outputs.argmax(
            dim=1
        )


        correct += (
            predictions == labels
        ).sum().item()


        total += labels.size(0)


    train_accuracy = (
        correct / total
    ) * 100


    # ----------------------------------------------
    # VALIDATION
    # ----------------------------------------------

    model.eval()

    validation_correct = 0

    validation_total = 0


    with torch.no_grad():

        for images, labels in validation_loader:

            images = images.to(device)

            labels = labels.to(device)


            outputs = model(images)


            predictions = outputs.argmax(
                dim=1
            )


            validation_correct += (
                predictions == labels
            ).sum().item()


            validation_total += labels.size(0)


    validation_accuracy = (
        validation_correct /
        validation_total
    ) * 100


    average_loss = (
        total_loss /
        len(train_loader)
    )


    print(
        f"Epoch {epoch + 1}/{EPOCHS} "
        f"| Loss: {average_loss:.4f} "
        f"| Train: {train_accuracy:.1f}% "
        f"| Validation: {validation_accuracy:.1f}%"
    )


# ==================================================
# SAVE MODEL
# ==================================================

torch.save(
    {
        "model_state": model.state_dict(),
        "commands": commands
    },
    "models/car_cnn.pth"
)


print()
print("Training complete.")

print(
    "Model saved as car_cnn.pth"
)
