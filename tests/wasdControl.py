import pygame
import requests
import time

# =========================
# ESP32 SETTINGS
# =========================

BASE_URL = "http://192.168.4.1:82"

REQUEST_TIMEOUT = 1.0
COMMAND_INTERVAL = 0.10  # Send command every 100 ms

# =========================
# COMMAND URLs
# =========================

COMMANDS = {
    "forward": f"{BASE_URL}/forward",
    "reverse": f"{BASE_URL}/reverse",

    # Regular turns
    "left": f"{BASE_URL}/left",
    "right": f"{BASE_URL}/right",

    # Gentle turns
    "gentleLeft": f"{BASE_URL}/gentleLeft",
    "gentleRight": f"{BASE_URL}/gentleRight",

    "stop": f"{BASE_URL}/stop",
}

# =========================
# PYGAME SETUP
# =========================

pygame.init()

screen = pygame.display.set_mode((500, 300))
pygame.display.set_caption("ESP32 RC Car Controller")

clock = pygame.time.Clock()

# Persistent HTTP connection
session = requests.Session()

# =========================
# VARIABLES
# =========================

current_command = "stop"
last_send_time = 0

running = True


# =========================
# SEND COMMAND
# =========================

def send_command(command):

    try:
        session.get(
            COMMANDS[command],
            timeout=REQUEST_TIMEOUT
        )

        print(command)

    except requests.RequestException as e:
        print("Connection error:", e)


# =========================
# GET CURRENT KEY COMMAND
# =========================

def get_command_from_keys():

    keys = pygame.key.get_pressed()

    # Forward / reverse
    if keys[pygame.K_w]:
        return "forward"

    if keys[pygame.K_s]:
        return "reverse"

    # Regular turns
    if keys[pygame.K_a]:
        return "left"

    if keys[pygame.K_d]:
        return "right"

    # Gentle turns
    if keys[pygame.K_q]:
        return "gentleLeft"

    if keys[pygame.K_e]:
        return "gentleRight"

    return "stop"


# =========================
# MAIN LOOP
# =========================

while running:

    # -------------------------
    # Handle events
    # -------------------------

    for event in pygame.event.get():

        if event.type == pygame.QUIT:
            send_command("stop")
            running = False

        elif event.type == pygame.KEYDOWN:

            if event.key == pygame.K_ESCAPE:
                send_command("stop")
                running = False

            elif event.key == pygame.K_SPACE:
                current_command = "stop"

    # -------------------------
    # Read currently held keys
    # -------------------------

    if running:
        current_command = get_command_from_keys()

    # -------------------------
    # Continuously refresh command
    # -------------------------

    current_time = time.time()

    if current_time - last_send_time >= COMMAND_INTERVAL:

        send_command(current_command)

        last_send_time = current_time

    # -------------------------
    # Keep loop responsive
    # -------------------------

    clock.tick(60)


# =========================
# CLEANUP
# =========================

try:
    session.get(
        COMMANDS["stop"],
        timeout=REQUEST_TIMEOUT
    )
except requests.RequestException:
    pass

session.close()

pygame.quit()

print("Controller stopped.")
