#ifndef PLAYER_VISUAL_H
#define PLAYER_VISUAL_H

#include "bible.h"
#include "gun.h"

typedef struct KatanaSprites {
    Texture2D idle, walk, attack[3];
} KatanaSprites;

typedef struct PlayerArt {
    Texture2D body, dash;
    KatanaSprites katana;
    Texture2D gunIdle, gunWalk, gunShot;
    Texture2D bibleIdle, bibleWalk, bibleCast;
} PlayerArt;

typedef struct PlayerPose {
    Texture2D texture;
    Rectangle source, destination;
    Vector2 origin;
    float rotation;
    bool attackEffects;
} PlayerPose;

typedef struct PlayerWalkCycle {
    float stride, lean;
    int facing;
} PlayerWalkCycle;

#define PLAYER_DODGE_DURATION 0.36f
#define PLAYER_DODGE_PROTECTION_AFTER 0.15f
#define PLAYER_DODGE_SPEED 460.0f

typedef struct PlayerVisualState {
    Vector2 feet;
    int weapon, facing, walkFacing, attackFacing, gunAimFacing, katanaAttackId;
    float stride, lean, gunStride, idlePhase, dashPose;
    float katanaRemaining, katanaDuration;
    bool walking, dodging, gunFiring, sharedLocomotion;
} PlayerVisualState;

Vector2 FacingVector(int facing);
int PlayerWalkFacing(Vector2 traveled, int previousFacing);
int PlayerInputFacing(Vector2 direction, int previousFacing);
bool UpdatePlayerWalk(PlayerWalkCycle *walk, int *facing, Vector2 direction, Vector2 traveled,
                      bool frozen, float dt);
bool UpdatePlayerDodgeProtection(float *remaining, bool dodging, float dt, float movementTime);
float PlayerDodgePose(float remaining, float duration, int facing);
float PlayerDodgeLift(float remaining, float duration);
PlayerPose SelectPlayerPose(const PlayerArt *art, const PlayerVisualState *state,
                            const Gun *gun, const Bible *bible);
void DrawPlayerPoseShadow(const Clearing *map, const PlayerArt *art, const PlayerVisualState *state,
                          PlayerPose pose, float lift);
bool InitPartnerArt(PlayerArt *partner, const PlayerArt *original);
void UnloadPartnerArt(PlayerArt *art);

#endif
