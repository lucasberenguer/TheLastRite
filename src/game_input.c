#include "game_input.h"
#include "raymath.h"
#include <ctype.h>
#include <string.h>

#ifdef PIF_GLFW_ARCADE
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#endif

enum { ARCADE_AXES = 32, ARCADE_BUTTONS = 128, ARCADE_HATS = 8, ARCADE_DEVICES = 16 };
enum { ARCADE_REQUIRED = 8, ARCADE_ACTIONS = 9 };
typedef struct {
    char guid[33];
    float axes[ARCADE_AXES];
    unsigned char buttons[ARCADE_BUTTONS], hats[ARCADE_HATS];
    int buttonCount;
} ArcadeDevice;

static const int arcadeButtons[ARCADE_ACTIONS] = {
    GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
    GAMEPAD_BUTTON_LEFT_FACE_DOWN, GAMEPAD_BUTTON_LEFT_FACE_LEFT,
    GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
    GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_MIDDLE_RIGHT,
    GAMEPAD_BUTTON_RIGHT_FACE_UP
};
static bool arcadeDown[ARCADE_ACTIONS], arcadePressed[ARCADE_ACTIONS];
static bool usingArcade;
static int arcadeDevice = -1;

static void ReadArcadeDevice(int id, ArcadeDevice *device) {
    *device = (ArcadeDevice){0};
#ifdef PIF_GLFW_ARCADE
    if (!glfwJoystickPresent(id)) return;
    const char *guid = glfwGetJoystickGUID(id);
    if (!guid || strlen(guid) != sizeof(device->guid) - 1) return;
    memcpy(device->guid, guid, sizeof(device->guid));
    int count = 0;
    const float *axes = glfwGetJoystickAxes(id, &count);
    for (int i = 0; axes && i < count && i < ARCADE_AXES; ++i) device->axes[i] = axes[i];
    const unsigned char *buttons = glfwGetJoystickButtons(id, &device->buttonCount);
    const unsigned char *hats = glfwGetJoystickHats(id, &count);
    for (int i = 0; hats && i < count && i < ARCADE_HATS; ++i) device->hats[i] = hats[i];
    // Raylib's GLFW backend also reports the hat directions as virtual buttons.
    device->buttonCount = (int)fmaxf(0, device->buttonCount - 4 * count);
    for (int i = 0; buttons && i < device->buttonCount && i < ARCADE_BUTTONS; ++i)
        device->buttons[i] = buttons[i];
#else
    (void)id;
#endif
}

static bool IsGenericArcadeDevice(int id) {
#ifdef PIF_GLFW_ARCADE
    if (!glfwJoystickPresent(id)) return false;
    if (!glfwJoystickIsGamepad(id)) return true;
    const char *raw = glfwGetJoystickName(id);
    char name[128] = {0};
    for (int i = 0; raw && raw[i] && i < (int)sizeof(name) - 1; ++i)
        name[i] = (char)tolower((unsigned char)raw[i]);
    return strstr(name, "encoder") || strstr(name, "zero delay") ||
           strstr(name, "dragonrise") || strstr(name, "generic usb joystick");
#else
    (void)id;
    return false;
#endif
}

static int FindArcadeDevice(ArcadeDevice *device) {
    for (int i = 0; i < ARCADE_DEVICES; ++i) {
        if (!IsGenericArcadeDevice(i)) continue;
        ReadArcadeDevice(i, device);
        if (device->guid[0]) return i;
    }
    return -1;
}

static bool DefaultArcadeDown(const ArcadeDevice *device, int action, bool wasDown) {
    if (action < 4) {
        static const int hats[] = {1, 2, 4, 8};
        static const int axes[] = {1, 0, 1, 0};
        static const int signs[] = {-1, 1, 1, -1};
        return (device->hats[0] & hats[action]) ||
               device->axes[axes[action]] * signs[action] > (wasDown ? .35f : .55f);
    }
    // Encoders label the physical ports starting at 1, while GLFW starts at 0.
    static const int primaryButtons[] = {0, 1, 2, 3, 4};
    if (device->buttons[primaryButtons[action - 4]]) return true;
    return action == ARCADE_REQUIRED - 1 && (device->buttons[8] || device->buttons[9]);
}

static bool UpdateArcadeButtons(void) {
    ArcadeDevice device = {0};
    arcadeDevice = FindArcadeDevice(&device);
    bool pressed = false;
    for (int i = 0; i < ARCADE_ACTIONS; ++i) {
        bool down = arcadeDevice >= 0 && DefaultArcadeDown(&device, i, arcadeDown[i]);
        arcadePressed[i] = down && !arcadeDown[i];
        arcadeDown[i] = down;
        pressed |= arcadePressed[i];
    }
    return pressed;
}

bool KeyPressed(int key) { return IsKeyPressed(key); }
bool KeyDown(int key) { return IsKeyDown(key); }

int TextInputPressed(void) {
    if (!usingArcade) return GetCharPressed();
    while (GetCharPressed()) {}
    return 0;
}

static unsigned inputFrame;
static bool usingGamepad;
static bool playStation;
static bool padButtonPressed;
static int gamepad = -1;
static int stickHorizontal, stickVertical;
static Vector2 lastLeft, lastRight;
static bool navigate[4];
static int selectedDevice = INPUT_AUTO;

void SelectInputDevice(int device) { selectedDevice = device; }

bool InputDeviceAvailable(int device) {
    if (device == INPUT_DESKTOP) return true;
    if (device == INPUT_ARCADE) return arcadeDevice >= 0;
    if (device < 0 || device >= INPUT_ARCADE || device == arcadeDevice ||
        !IsGamepadAvailable(device)) return false;
#ifdef PIF_GLFW_ARCADE
    if (glfwJoystickPresent(device) && !glfwJoystickIsGamepad(device)) return false;
#endif
    return true;
}

bool InputDeviceButton(int device, int button, bool held) {
    if (!InputDeviceAvailable(device) || device == INPUT_DESKTOP) return false;
    if (device == INPUT_ARCADE) {
        for (int i = 0; i < ARCADE_ACTIONS; i++)
            if (arcadeButtons[i] == button) return held ? arcadeDown[i] : arcadePressed[i];
        return false;
    }
    return held ? IsGamepadButtonDown(device, button) : IsGamepadButtonPressed(device, button);
}

bool PadPressed(int button) {
    if (selectedDevice != INPUT_AUTO) return InputDeviceButton(selectedDevice, button, false);
    for (int i = 0; i < ARCADE_ACTIONS; ++i)
        if (arcadePressed[i] && arcadeButtons[i] == button) return true;
    return gamepad >= 0 && IsGamepadButtonPressed(gamepad, button);
}

bool PadDown(int button) {
    if (selectedDevice != INPUT_AUTO) return InputDeviceButton(selectedDevice, button, true);
    for (int i = 0; i < ARCADE_ACTIONS; ++i)
        if (arcadeDown[i] && arcadeButtons[i] == button) return true;
    return gamepad >= 0 && IsGamepadButtonDown(gamepad, button);
}

bool PadButtonPressed(void) { return padButtonPressed; }

Vector2 InputDeviceStick(int device, int xAxis, int yAxis) {
    if (device < 0 || device >= INPUT_ARCADE || !InputDeviceAvailable(device)) return (Vector2){0};
    const float deadzone = .22f;
    Vector2 stick = {GetGamepadAxisMovement(device, xAxis), GetGamepadAxisMovement(device, yAxis)};
    float magnitude = Vector2Length(stick);
    if (magnitude <= deadzone) return (Vector2){0};
    float strength = (fminf(magnitude, 1.0f) - deadzone) / (1.0f - deadzone);
    return Vector2Scale(stick, strength / magnitude);
}

Vector2 PadStick(int xAxis, int yAxis) { return InputDeviceStick(gamepad, xAxis, yAxis); }

Vector2 PadMovement(void) {
    bool direction[4];
    for (int i = 0; i < 4; ++i)
        direction[i] = usingArcade ? arcadeDown[i] :
                       gamepad >= 0 && IsGamepadButtonDown(gamepad, arcadeButtons[i]);
    Vector2 digital = {direction[1] - direction[3], direction[2] - direction[0]};
    if (Vector2LengthSqr(digital) > 0.0f) return Vector2Normalize(digital);
    if (usingArcade) return digital;
    return PadStick(GAMEPAD_AXIS_LEFT_X, GAMEPAD_AXIS_LEFT_Y);
}

static int StickDirection(float value, int previous) {
    if (value > .52f) return 1;
    if (value < -.52f) return -1;
    return fabsf(value) < .30f ? 0 : previous;
}

void UpdateGameInput(void) {
    inputFrame++;
    bool arcadeActivity = UpdateArcadeButtons();
    if (arcadeDevice < 0) usingArcade = false;
    gamepad = -1;
    for (int id = 0; id < 4; ++id) {
        if (!InputDeviceAvailable(id) || (selectedDevice != INPUT_AUTO && id != selectedDevice)) continue;
#ifdef PIF_GLFW_ARCADE
        if (glfwJoystickPresent(id) && !glfwJoystickIsGamepad(id)) continue;
#endif
        gamepad = id;
        break;
    }
    if (arcadeActivity) usingArcade = true;
    Vector2 left = PadStick(GAMEPAD_AXIS_LEFT_X, GAMEPAD_AXIS_LEFT_Y);
    Vector2 right = PadStick(GAMEPAD_AXIS_RIGHT_X, GAMEPAD_AXIS_RIGHT_Y);
    // A stick held at the same angle does not steal focus back from the mouse.
    const float stickChange = .07f;
    bool movedStick = (Vector2LengthSqr(left) > .01f &&
                       Vector2DistanceSqr(left, lastLeft) >= stickChange * stickChange) ||
                      (Vector2LengthSqr(right) > .01f &&
                       Vector2DistanceSqr(right, lastRight) >= stickChange * stickChange);
    if (movedStick || Vector2LengthSqr(left) <= .01f) lastLeft = left;
    if (movedStick || Vector2LengthSqr(right) <= .01f) lastRight = right;
    int x = StickDirection(left.x, stickHorizontal);
    int y = StickDirection(left.y, stickVertical);
    navigate[0] = y < 0 && y != stickVertical;
    navigate[1] = x > 0 && x != stickHorizontal;
    navigate[2] = y > 0 && y != stickVertical;
    navigate[3] = x < 0 && x != stickHorizontal;
    stickHorizontal = x;
    stickVertical = y;

    bool standardButton = false;
    for (int button = GAMEPAD_BUTTON_LEFT_FACE_UP; gamepad >= 0 && button <= GAMEPAD_BUTTON_RIGHT_THUMB; button++)
        standardButton |= IsGamepadButtonPressed(gamepad, button);
    padButtonPressed = arcadeActivity || standardButton;
    bool key = false;
    for (int code = KEY_SPACE; code <= KEY_KB_MENU && !key; code++)
        key = KeyPressed(code);
    Vector2 mouse = GetMouseDelta();
    bool mouseButton = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                       IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
                       IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE);
    if (arcadeActivity) {
        usingGamepad = false;
    } else if (key || mouseButton) {
        usingArcade = false;
        usingGamepad = false;
    } else if (standardButton || movedStick) {
        usingArcade = false;
        usingGamepad = true;
    } else if (!usingArcade && (Vector2LengthSqr(mouse) >= 4.0f || GetMouseWheelMove() != 0.0f)) {
        usingGamepad = false;
    }

    if (selectedDevice != INPUT_AUTO) {
        usingGamepad = gamepad >= 0;
        usingArcade = selectedDevice == INPUT_ARCADE && arcadeDevice >= 0;
    }

    if (usingGamepad) {
        char name[128] = {0};
        const char *raw = gamepad >= 0 ? GetGamepadName(gamepad) : NULL;
        if (raw)
            for (int i = 0; i < (int)sizeof(name) - 1 && raw[i]; i++)
                name[i] = (char)tolower((unsigned char)raw[i]);
        playStation = strstr(name, "dualsense") || strstr(name, "dualshock") ||
                      strstr(name, "playstation") || strstr(name, "sony") ||
                      strstr(name, "ps4") || strstr(name, "ps5") ||
                      strstr(name, "wireless controller");
        if (strstr(name, "xbox") || strstr(name, "xinput")) playStation = false;
    }
}

bool PadNavigate(int direction) {
    int index = direction - GAMEPAD_BUTTON_LEFT_FACE_UP;
    return index >= 0 && index < 4 && (PadPressed(direction) || navigate[index]);
}

unsigned GameInputFrame(void) {
    return inputFrame;
}

bool UsingGamepad(void) {
    return usingArcade || (usingGamepad && gamepad >= 0);
}

bool UsingArcade(void) { return usingArcade; }

const char *InputHint(const char *keyboardMouse, const char *gamepad) {
    if (!UsingGamepad()) return keyboardMouse;
    if (playStation && !usingArcade) return gamepad;
    // Translate PlayStation labels for Xbox and generic arcade encoders.
    static char buffers[8][256];
    static unsigned index;
    char *line = buffers[index++ % 8];
    static const char *const labels[][3] = {
        {"[Cruz]", "[A]", "[Botão 1]"}, {"[Círculo]", "[B]", "[Botão 2]"},
        {"[Quadrado]", "[X]", "[Botão 3]"}, {"[Triângulo]", "[Y]", "[Botão 5]"},
        {"[Options]", "[Menu]", "[Start / Botão 4]"}, {"[Share]", "[View]", "[Botão 3]"},
        {"R1/R2", "RB/RT", "Botão 1"}, {"L1/L2", "LB/LT", "Botão 2"},
        {"L1/R1", "LB/RB", "Botão 3"}
    };
    int labelColumn = usingArcade ? 2 : 1;
    size_t used = 0;
    while (*gamepad && used < sizeof(buffers[0]) - 1) {
        bool replaced = false;
        for (int i = 0; i < (int)(sizeof(labels) / sizeof(labels[0])); i++) {
            size_t length = strlen(labels[i][0]);
            if (strncmp(gamepad, labels[i][0], length) != 0) continue;
            const char *label = labels[i][labelColumn];
            size_t output = strlen(label);
            if (used + output >= sizeof(buffers[0])) break;
            memcpy(line + used, label, output);
            used += output;
            gamepad += length;
            replaced = true;
            break;
        }
        if (!replaced) line[used++] = *gamepad++;
    }
    line[used] = 0;
    return line;
}
