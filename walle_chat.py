#!/usr/bin/env python3
"""Type to the walle robot over USB, for testing without a microphone.

Usage:  .venv/bin/python tools/walle_chat.py [port]   (default: first board port found, Linux or macOS)

Commands (type and press Enter):
  face happy        show a face for 8 seconds (no internet needed)
  faces             cycle through all 22 faces
  emotion sad       set the face as if the AI sent that emotion
  sound welcome     play a test sound (also: sound, sound success)
  say hello there   send text to the AI; its reply's emotion shows on screen
  anything else     treated as "say <text>"
  quit              exit
Only face, emotion and chat lines from the robot are printed, so Wi-Fi
details in the boot log are never shown.
"""
import glob
import sys
import threading

import serial

COMMANDS = ("face", "faces", "emotion", "sound", "say", "help")
SHOW = ("WalleFace", "WalleConsole", "WalleBoard", "StateMachine", "Brownout", "rst:",
        "Application: <<", "Application: >>",
        "Activation", "activation", "error", "Error")


def reader(port: serial.Serial) -> None:
    buf = b""
    while True:
        data = port.read(256)
        if not data:
            continue
        buf += data
        while b"\n" in buf:
            raw, buf = buf.split(b"\n", 1)
            line = raw.decode("utf-8", "replace").strip()
            # Strip ANSI colours and the "I (12345) " prefix.
            while "\x1b[" in line:
                start = line.index("\x1b[")
                end = line.find("m", start)
                line = line[:start] + (line[end + 1:] if end != -1 else "")
            if not any(key in line for key in SHOW):
                continue
            if ") " in line[:20]:
                line = line.split(") ", 1)[1]
            line = line.replace("Application: << ", "robot says: ")
            line = line.replace("Application: >> ", "you said:   ")
            print(f"\r  {line}\n> ", end="", flush=True)


def main() -> None:
    # Linux names first, then macOS.
    ports = [p for pattern in ("/dev/ttyACM*", "/dev/cu.wchusbserial*", "/dev/cu.usbmodem*")
             for p in sorted(glob.glob(pattern))]
    device = sys.argv[1] if len(sys.argv) > 1 else (ports[0] if ports else "/dev/ttyACM0")
    print(f"Using {device}. The board restarts when this opens; wait for the face.")
    port = serial.Serial()
    port.port = device
    port.baudrate = 115200
    port.timeout = 0.2
    port.dtr = False  # opening must not reset the board
    port.rts = False
    port.open()
    threading.Thread(target=reader, args=(port,), daemon=True).start()
    print(__doc__.split("Commands", 1)[1].split("Only face", 1)[0].strip())
    print()
    try:
        while True:
            text = input("> ").strip()
            if not text:
                continue
            if text in ("quit", "exit"):
                break
            if text.split(" ", 1)[0] not in COMMANDS:
                text = "say " + text
            port.write((text + "\n").encode("utf-8"))
    except (EOFError, KeyboardInterrupt):
        pass
    port.close()


if __name__ == "__main__":
    main()
