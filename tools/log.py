# Usage: python log.py COM3 normal run1
# Labels: normal, rising, disturbance
import sys, serial

port, label, run = sys.argv[1:4]
with serial.Serial(port, 115200, timeout=2) as ser, open(f"{label}_{run}.csv", "w") as f:
    f.write("zone,smoke,temp,flame,vib,mcp,state,exit,relay,fault,label\n")
    print("Logging. Press Ctrl+C to stop.")
    try:
        while True:
            line = ser.readline().decode(errors="ignore").strip()
            if line.startswith("A,") and line.count(",") == 9:
                f.write(f"{line},{label}\n")
                f.flush()
                print(line)
    except KeyboardInterrupt:
        pass
