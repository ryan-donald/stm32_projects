import sys
import serial

port = "/dev/ttyACM0"
baud = 115200

try:
    with serial.Serial(port, baud, timeout=1) as ser:
        while True:
            line = ser.readline().decode("ascii", "replace").rstrip()
            if line:
                print(line, flush=True)
except KeyboardInterrupt:
    pass
