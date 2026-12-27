// Typed commands over the USB serial port, for testing without a microphone.
#ifndef WALLE_CONSOLE_H
#define WALLE_CONSOLE_H

class WalleFaceDisplay;

// Starts a task that reads lines from UART0 (the USB port used for logs):
//   face <name>   show a face for 8 seconds (works offline)
//   faces         cycle through every face
//   emotion <name> set the face as if the AI had sent that emotion
//   say <text>    send typed text to the AI as if it had been spoken
//   help          list commands
void StartWalleConsole(WalleFaceDisplay* face);

#endif  // WALLE_CONSOLE_H
