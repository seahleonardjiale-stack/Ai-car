import cv2
import pygame
import requests
import time
import os
import csv
import numpy as np
import threading

CAMERA_URL = "http://192.168.4.1:81/stream"
MOTOR_URL = "http://192.168.4.1:82"

DATASET_FOLDER = "rc_car_dataset"
IMAGE_FOLDER = os.path.join(DATASET_FOLDER, "images")
CSV_FILE = os.path.join(DATASET_FOLDER, "labels.csv")

os.makedirs(IMAGE_FOLDER, exist_ok=True)


# ==================================================
# IMAGE NUMBER
# ==================================================

existing_images = [
    f for f in os.listdir(IMAGE_FOLDER)
    if f.endswith(".jpg")
]

image_number = 0

if existing_images:

    numbers = []

    for filename in existing_images:
        try:
            number = int(filename.replace(".jpg", ""))
            numbers.append(number)
        except ValueError:
            pass

    if numbers:
        image_number = max(numbers) + 1


# ==================================================
# MOTOR COMMANDS
# ==================================================

COMMANDS = {
    "forward": "/forward",
    "left": "/left",
    "right": "/right",
    "stop": "/stop"
}


# ==================================================
# MOTOR THREAD
# ==================================================

current_command = "stop"
command_lock = threading.Lock()

motor_running = True


def motor_thread():

    session = requests.Session()

    last_sent = None

    while motor_running:

        with command_lock:
            command = current_command

        if command != last_sent:

            try:
                session.get(
                    MOTOR_URL + COMMANDS[command],
                    timeout=0.3
                )
            except requests.RequestException:
                pass

            last_sent = command

        time.sleep(0.03)

    try:
        session.get(
            MOTOR_URL + "/stop",
            timeout=0.5
        )
    except requests.RequestException:
        pass

    session.close()


motor_thread_obj = threading.Thread(
    target=motor_thread,
    daemon=True
)

motor_thread_obj.start()


def set_command(command):

    global current_command

    with command_lock:
        current_command = command


# ==================================================
# CAMERA THREAD
# ==================================================

latest_frame = None

camera_running = True


def camera_thread():

    global latest_frame
    global camera_running

    print("Connecting to ESP32 camera...")

    try:

        response = requests.get(
            CAMERA_URL,
            stream=True,
            timeout=(5, None)
        )

        print("Camera connected.")

        buffer = b""

        for chunk in response.iter_content(
            chunk_size=4096
        ):

            if not camera_running:
                break

            if not chunk:
                continue

            buffer += chunk

            start = buffer.find(
                b"\xff\xd8"
            )

            if start == -1:
                continue

            end = buffer.find(
                b"\xff\xd9",
                start + 2
            )

            if end == -1:
                continue

            jpg = buffer[start:end + 2]

            buffer = buffer[end + 2:]

            frame = cv2.imdecode(
                np.frombuffer(
                    jpg,
                    dtype=np.uint8
                ),
                cv2.IMREAD_COLOR
            )

            if frame is not None:
                latest_frame = frame

        response.close()

    except requests.RequestException as e:

        print("Camera connection failed:")
        print(e)

    camera_running = False


camera_thread_obj = threading.Thread(
    target=camera_thread,
    daemon=True
)

camera_thread_obj.start()


# ==================================================
# PYGAME
# ==================================================

pygame.init()

screen = pygame.display.set_mode(
    (500, 250)
)

pygame.display.set_caption(
    "RC Car Controller"
)

font = pygame.font.Font(
    None,
    30
)


print()
print("CONTROLS")
print("W = forward")
print("S = reverse")
print("A = regular left")
print("D = regular right")
print("Q = gentle left")
print("E = gentle right")
print("SPACE = stop")
print("ESC = quit")
print()


# ==================================================
# CSV
# ==================================================

csv_exists = os.path.exists(
    CSV_FILE
)

csv_file = open(
    CSV_FILE,
    "a",
    newline=""
)

csv_writer = csv.writer(
    csv_file
)

if not csv_exists:

    csv_writer.writerow([
        "image",
        "command",
        "timestamp"
    ])


# ==================================================
# MAIN LOOP
# ==================================================

running = True

last_save_time = 0

IMAGE_INTERVAL = 0.25


while running:

    # ----------------------------------------------
    # Pygame events
    # ----------------------------------------------

    for event in pygame.event.get():

        if event.type == pygame.QUIT:
            running = False

        elif event.type == pygame.KEYDOWN:

            if event.key == pygame.K_ESCAPE:
                running = False

            elif event.key == pygame.K_SPACE:
                set_command("stop")


    # ----------------------------------------------
    # Read keyboard
    # ----------------------------------------------

    keys = pygame.key.get_pressed()

    command = "stop"

    if keys[pygame.K_w]:
        command = "forward"

    elif keys[pygame.K_a]:
        command = "left"

    elif keys[pygame.K_d]:
        command = "right"


    set_command(command)


    # ----------------------------------------------
    # Display status
    # ----------------------------------------------

    screen.fill((30, 30, 30))

    text = font.render(
        "Command: " + command,
        True,
        (255, 255, 255)
    )

    screen.blit(
        text,
        (30, 40)
    )

    text2 = font.render(
        "W A S D | Q E | SPACE",
        True,
        (255, 255, 255)
    )

    screen.blit(
        text2,
        (30, 100)
    )

    pygame.display.flip()


    # ----------------------------------------------
    # Save camera image
    # ----------------------------------------------

    frame = latest_frame

    if frame is not None:

        height = frame.shape[0]

        frame = frame[height//3:, : ]

        now = time.time()

        if (
            command != "stop"
            and now - last_save_time >= IMAGE_INTERVAL
        ):

            filename = f"{image_number:06d}.jpg"

            filepath = os.path.join(
                IMAGE_FOLDER,
                filename
            )

            cv2.imwrite(
                filepath,
                frame
            )

            csv_writer.writerow([
                filename,
                command,
                now
            ])

            csv_file.flush()

            image_number += 1

            last_save_time = now


    # ----------------------------------------------
    # Keep CPU usage reasonable
    # ----------------------------------------------

    pygame.time.delay(10)


# ==================================================
# CLEANUP
# ==================================================

print("Stopping car...")

set_command("stop")

time.sleep(0.2)

motor_running = False
camera_running = False

csv_file.close()

pygame.quit()

print("Data collection stopped.")
print("Dataset saved to:", DATASET_FOLDER)
