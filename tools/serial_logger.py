import sys
import serial
from datetime import datetime

port = "/dev/cu.usbmodem1103"
baud = 115200
timestamp = datetime.now().strftime("%Y%m%d%H%M%S")
out_file = "serial_log" + timestamp + ".txt"

try:
    with serial.Serial(port, baud, timeout=1) as ser, open(out_file, "w") as f:
        while True:
            line = ser.readline().decode("ascii", "replace").rstrip()
            if line:
                f.write(line + "\n")
                f.flush()
                print(line, flush=True)
except KeyboardInterrupt:
    pass
