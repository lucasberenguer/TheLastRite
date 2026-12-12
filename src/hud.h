#ifndef HUD_H
#define HUD_H

#include "raylib.h"

#define PRACTICE_FOOTER_HEIGHT 28

typedef enum HudHealthBand { HUD_HEALTH_BASE, HUD_HEALTH_MEDIUM, HUD_HEALTH_CRITICAL,
                            HUD_HEALTH_DEFEATED, HUD_HEALTH_BANDS } HudHealthBand;

typedef struct Hud {
    Texture2D primary[HUD_HEALTH_BANDS];
    Texture2D partner[HUD_HEALTH_BANDS];
    Texture2D healthFill;
    Texture2D dodgeFill;
    Shader coopPortrait;
} Hud;

typedef struct HudPlayerState {
    int health, maxHealth;
    float dodgeCooldown, dodgeRecovery;
} HudPlayerState;

bool InitHud(Hud *hud);
bool InitCoopHud(Hud *hud);
HudHealthBand PlayerHudHealthBand(HudPlayerState player);
void DrawHud(const Hud *hud, int health, int maxHealth,
             float dodgeCooldown, float dodgeRecovery, double runSeconds);
void DrawCoopHud(const Hud *hud, HudPlayerState p1,
                 HudPlayerState p2, double runSeconds);
void DrawCombatStats(const char *weaponName, int level, const char *attackLabel, int weaponDamage,
                     const char *extraLabel, int extraDamage, int maxHealth, float speed, float multiplier);
void DrawDamageDealt(Vector2 center, float radius, int damage, float labelTime, float flashTime);
void DrawDamageReceived(Camera2D camera, Vector2 player, Vector2 source, float remaining);
void UnloadHud(Hud *hud);
void DrawBossHealthHud(const char *name, const char *phase, int health, int maxHealth,
                       Color fill, const float *phaseMarkers, int markerCount, int bottomOffset,
                       int transitionMarker, float transitionTime);

#endif
