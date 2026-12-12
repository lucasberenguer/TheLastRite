#ifndef CLEARING_H
#define CLEARING_H

#include <stdbool.h>
#include "raylib.h"
#include "scene_lighting.h"

enum { CLEARING_ALTAR_RADIUS = 72 };
enum { MAP_FOREGROUND_PARTS = 10 };

typedef struct MapForegroundPart {
    Rectangle source;
    Vector2 position;
    float depth;
} MapForegroundPart;

typedef struct MapObstacle {
    Vector2 vertices[16];
    int count;
    Vector2 min, max;
    bool hasBounds;
} MapObstacle;

typedef struct Clearing {
    Texture2D background;
    Texture2D collisionGuide;
    Texture2D foreground;
    MapForegroundPart foregroundParts[MAP_FOREGROUND_PARTS];
    int foregroundPartCount;
    Color *collisionPixels;
    Rectangle playableBounds;
    Vector2 boundary[192];
    int boundaryCount;
    Vector2 spawn;
    Vector2 pedestal;
    bool cemetery;
    bool village;
    bool chapel;
    bool basement;
    bool invertedChapel;
    bool boneland;
    bool templarField;
    bool necromancerArena;
    bool exitLocked;
    Rectangle obstacles[20];
    int obstacleCount;
    MapObstacle shapes[24];
    int shapeCount;
    Rectangle exit;
} Clearing;

void ConfigureClearingBoundary(Clearing *clearing);
void ConfigureCemeteryBoundary(Clearing *map);
void ConfigureVillageBoundary(Clearing *map);
bool InitClearing(Clearing *clearing);
bool InitCemetery(Clearing *clearing);
bool InitVillage(Clearing *clearing);
bool InitChapel(Clearing *clearing);
bool InitChapelBasement(Clearing *clearing);
bool InitInvertedChapel(Clearing *clearing);
bool InitBoneland(Clearing *map);
bool InitTemplarField(Clearing *map);
bool InitCampaignMap(Clearing *map, int mapId);
int ClearingMapId(const Clearing *map);
void DrawClearing(const Clearing *clearing);
void CollectMapLights(const Clearing *map, bool altarOpen, float time, SceneLights *scene);
void DrawClearingAltarGlow(const Clearing *clearing, float time);
void DrawClearingForeground(const Clearing *clearing, Vector2 player);
void DrawMapForegroundPart(const Clearing *map, int index);
void DrawClearingForegroundBetween(const Clearing *clearing, float backY, float frontY);
void DrawClearingCollisionGuide(const Clearing *clearing);
bool IsClearingBlocked(const Clearing *clearing, Vector2 point);
bool IsMapActorBlocked(const Clearing *map, Vector2 point);
bool MapHasClearPath(const Clearing *map, Vector2 from, Vector2 to);
bool FindFreeMapPosition(const Clearing *map, Vector2 origin, Vector2 *result);
void MoveMapActor(const Clearing *map, Vector2 *position, Vector2 delta);
void MoveMapPlayer(const Clearing *map, Vector2 *position, Vector2 delta);
void UnloadClearing(Clearing *clearing);

#endif
