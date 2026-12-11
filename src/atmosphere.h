#ifndef ATMOSPHERE_H
#define ATMOSPHERE_H

#include "clearing.h"
#include "scene_lighting.h"

void InitAtmosphere(void);
void UnloadAtmosphere(void);
bool UpdateAtmosphere(const Clearing *map, Camera2D camera, float dt);
bool MapHasAtmosphere(const Clearing *map);
void SetAtmosphereLighting(bool enabled);
void CollectAtmosphereSurfaces(const Clearing *map, SceneLights *scene);
void DrawAtmosphereBackground(const Clearing *map, int bossPhase);
void BeginAtmosphereActors(const Clearing *map);
void BeginAtmospherePlayer(const Clearing *map);
void EndAtmosphereActors(void);
void DrawAtmosphereBelow(const Clearing *map);
void DrawAtmosphereShadow(const Clearing *map, Vector2 feet, float radius);
bool MapHasPlayerSilhouette(const Clearing *map);
void DrawAtmospherePlayerShadow(const Clearing *map, Vector2 feet, Texture2D sprite, Rectangle source,
                              Rectangle destination, Vector2 origin, float rotation, float lift);
void DrawAtmosphereAbove(const Clearing *map);
void DrawAtmosphereGuides(const Clearing *map);
void DrawAtmospherePanel(const Clearing *map);

#endif
