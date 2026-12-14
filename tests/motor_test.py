import requests
import cv2
import numpy as np
import time

STREAM_URL = "http://192.168.4.1:81/stream"
MOTOR_URL = "http://192.168.4.1:82"

session = requests.Session()

print("Connecting to camera...")

stream = requests.get(
    STREAM_URL,
    stream=True,
    timeout=10
)

print("Camera connected.")

buffer = b""
last_command_time = 0

try:

    while True:

        chunk = stream.raw.read(4096)

        if not chunk:
            print("Camera stream lost")
            break

        buffer += chunk

        start = buffer.find(b"\xff\xd8")
        end = buffer.find(b"\xff\xd9", start + 2)

        if start == -1 or end == -1:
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

        if frame is None:
            continue

        now = time.time()

        if now - last_command_time >= 0.5:

            try:

                start_time = time.time()

                response = session.get(
                    f"{MOTOR_URL}/forward",
                    timeout=2
                )

                print(
                    "MOTOR:",
                    response.text,
                    "time:",
                    round(
                        time.time() - start_time,
                        3
                    )
                )

            except requests.RequestException as e:

                print(
                    "MOTOR ERROR:",
                    e
                )

            last_command_time = now

except KeyboardInterrupt:

    print("Stopping...")

finally:

    try:
        session.get(
            f"{MOTOR_URL}/stop",
            timeout=2
        )
    except:
        pass

    stream.close()
