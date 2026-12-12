#ifndef COOP_H
#define COOP_H

#include "bible.h"
#include "enemy.h"
#include "player_visual.h"

enum { COOP_DEVICES = 6, COOP_LEFT = -1, COOP_CENTER = 0, COOP_RIGHT = 1 };

typedef struct CoopSeat {
    bool joined;
    int side, axis;
} CoopSeat;

typedef struct Coop {
    CoopSeat seats[COOP_DEVICES];
    bool active, targetTwo;
    int devices[2], weapons[2];
    int map, health, maxHealth, facing, weaponLevel;
    int aimFacing, attackFacing, swingId, dodgeFacing;
    PlayerWalkCycle walk;
    float dodge, dodgeCooldown, hitCooldown, hitFlash, swing, swingCooldown;
    float dodgeProtectionRemaining;
    Vector2 position, aim, swingAim, dodgeDirection, hitSource;
    bool moving, dodging, dodgeProtected, swingHits[ENEMY_COUNT];
    float bibleCooldowns[ENEMY_COUNT];
    float dashPose;
    PlayerArt art;
    Gun gun;
    Bible bible;
} Coop;

void ResetCoopSeats(Coop *coop);
int UpdateCoopSeats(Coop *coop);
void DrawCoopSeats(const Coop *coop);
void SpawnCoopPlayer(Coop *coop, const Clearing *map, Vector2 leader, int maxHealth, bool newRun);
void UpdateCoopPlayer(Coop *coop, const Clearing *map, EnemyGroup *enemies,
                      Camera2D camera, float dt, float speed, float dodgeRecovery,
                      int level, float multiplier);
bool CoopTargetsSecond(const Coop *coop, const EnemyGroup *enemies, Vector2 leader);
float CoopDodgeLift(const Coop *coop);
void DrawCoopPlayer(const Coop *coop, const Clearing *map, bool shadow, float idlePhase);

#endif
