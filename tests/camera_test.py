import cv2
import numpy as np
import requests

url = "http://192.168.4.1:81/stream"

print("Connecting to ESP32...")

response = requests.get(url, stream=True)

if response.status_code != 200:
    print("Could not connect:", response.status_code)
    exit()

print("Connected!")

buffer = b""

for chunk in response.iter_content(chunk_size=1024):

    buffer += chunk

    start = buffer.find(b'\xff\xd8')
    end = buffer.find(b'\xff\xd9')

    if start != -1 and end != -1 and end > start:

        jpg = buffer[start:end + 2]
        buffer = buffer[end + 2:]

        frame = cv2.imdecode(
            np.frombuffer(jpg, dtype=np.uint8),
            cv2.IMREAD_COLOR
        )

        if frame is None:
            continue

        cv2.imshow("ESP32-CAM", frame)

        if cv2.waitKey(1) & 0xFF == ord("q"):
            break

cv2.destroyAllWindows()