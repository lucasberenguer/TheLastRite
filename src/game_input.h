#ifndef GAME_INPUT_H
#define GAME_INPUT_H

#include "raylib.h"

enum { INPUT_AUTO = -2, INPUT_DESKTOP = -1, INPUT_ARCADE = 4 };
void SelectInputDevice(int device);
bool InputDeviceAvailable(int device);
bool InputDeviceButton(int device, int button, bool held);
Vector2 InputDeviceStick(int device, int xAxis, int yAxis);
void UpdateGameInput(void);
bool KeyPressed(int key);
bool KeyDown(int key);
int TextInputPressed(void);
bool PadButtonPressed(void);
bool PadPressed(int button);
bool PadDown(int button);
bool PadNavigate(int direction);
Vector2 PadMovement(void);
Vector2 PadStick(int xAxis, int yAxis);
unsigned GameInputFrame(void);
bool UsingGamepad(void);
bool UsingArcade(void);
const char *InputHint(const char *keyboardMouse, const char *gamepad);

#endif
