#include "game_text.h"
#include "hud.h"
#include "raymath.h"
#include "speedrun.h"
#include <math.h>

#define HUD_WIDTH 2082.0f
#define HUD_HEIGHT 640.0f

static void DrawBossPhasePulse(Rectangle track, float threshold, float elapsed) {
    const float duration = .65f;
    if (elapsed < 0 || elapsed >= duration) return;
    float progress = elapsed/duration;
    float intensity = fminf(1,elapsed/.05f)*powf(1-progress,.8f);
    Color violet = {203,97,255,255};
    float markerX = track.x+2+(track.width-4)*threshold;
    float floorY = track.y+track.height;
    DrawCircleGradient((int)markerX,(int)(track.y+15),20+10*progress,
                       Fade(violet,intensity*.58f),BLANK);
    DrawRectangleRec((Rectangle){markerX-1,track.y-2,3,9},Fade(violet,intensity));
    DrawRectangleRec((Rectangle){markerX-1,floorY-7,3,9},Fade(violet,intensity));
    for (int side=-1;side<=1;side+=2) {
        for (int spark=0;spark<14;spark++) {
            float x = markerX+side*(track.width*.30f*progress-spark*3);
            if (x < track.x || x+3 > track.x+track.width) continue;
            Color light = Fade(violet,intensity*(1-spark/14.0f));
            DrawRectangleRec((Rectangle){x,track.y-1,3,2},light);
            DrawRectangleRec((Rectangle){x,floorY-1,3,2},light);
        }
    }
    // A caveira fica no rodapé para liberar o nome e os PV.
    const char *skull[] = {"..####..",".######.","########","##..##..",
                           "##..##..","########",".##..##.","..####.."};
    int top = (int)(floorY+3-6*progress);
    for (int row=0;row<8;row++) for (int col=0;col<8;col++) {
        if (skull[row][col] != '#') continue;
        if (progress>.55f && (col*13+row*7)%17 < (progress-.55f)*38) continue;
        Color bone = row<3 ? (Color){247,207,255,255} : (Color){216,144,255,255};
        DrawRectangle((int)markerX+(col-4)*2,top+row,2,1,Fade(bone,intensity));
    }
    for (int i=0;i<10;i++) {
        float x = markerX+((i*17)%41-20)*progress*1.5f;
        float y = floorY+4-((i*9)%13)*progress;
        DrawRectangle((int)x,(int)y,2,2,Fade(violet,intensity*.65f));
    }
}

void DrawBossHealthHud(const char *name, const char *phase, int health, int maxHealth,
                       Color fill, const float *phaseMarkers, int markerCount, int bottomOffset,
                       int transitionMarker, float transitionTime) {
    if (maxHealth <= 0) return;

    const Color bronze = {179, 133, 93, 255};
    float width = floorf(fminf(800, GetScreenWidth() * .78f));
    float x = floorf((GetScreenWidth() - width) * .5f);
    float y = GetScreenHeight() - bottomOffset - 46;
    Rectangle track = {x, y, width, 30};
    DrawRectangleRec((Rectangle){x-3, y-3, width+6, 38}, Fade(BLACK, .83f));
    DrawRectangleRec(track, (Color){24, 15, 21, 255});
    float ratio = fmaxf(0, fminf(1, (float)health / maxHealth));
    if (ratio > 0) {
        Rectangle filled = {x+2, y+2, (width-4)*ratio, 26};
        Color highlight = ColorBrightness(fill, .24f);
        DrawRectangleGradientEx(filled, highlight, fill, fill, highlight);
    }
    DrawRectangleLinesEx(track, 1, bronze);
    for (int i = 0; i < markerCount; i++) {
        float markerX = x+2 + (width-4)*phaseMarkers[i];
        DrawRectangleRec((Rectangle){markerX-1, y+2, 2, 5}, bronze);
        DrawRectangleRec((Rectangle){markerX-1, y+23, 2, 5}, bronze);
    }
    for (int side = -1; side <= 1; side += 2) {
        float edge = side < 0 ? x : x+width;
        float cy = y+15;
        DrawPoly((Vector2){edge,cy}, 4, 13, 0, (Color){27,17,23,255});
        DrawPolyLinesEx((Vector2){edge,cy},4,12,0,1.5f,bronze);
        DrawCircleLines((int)edge,(int)cy,4,bronze);
        DrawLine((int)edge,(int)cy-7,(int)edge,(int)cy+7,bronze);
        DrawLine((int)edge-6,(int)cy,(int)edge+6,(int)cy,bronze);
        DrawPixel((int)edge,(int)cy,(Color){245,94,91,255});
        DrawLineEx((Vector2){edge+side*13,cy},(Vector2){edge+side*24,cy},1,bronze);
    }
    DrawLineEx((Vector2){x+13,y-2},(Vector2){x+52,y-2},1,Fade(bronze,.7f));
    DrawLineEx((Vector2){x+width-52,y-2},(Vector2){x+width-13,y-2},1,Fade(bronze,.7f));

    if (transitionMarker >= 0 && transitionMarker < markerCount)
        DrawBossPhasePulse(track,phaseMarkers[transitionMarker],transitionTime);

    Rectangle title = {x, y-30, width, 29};
    Rectangle shadow = title;
    shadow.y += 2;
    DrawGameTextIn(name, shadow, 25, BLACK, GAME_TEXT_TITLE);
    DrawGameTextIn(name, title, 25, (Color){255, 221, 183, 255}, GAME_TEXT_TITLE);

    const char *status = phase && *phase ? TextFormat("%d/%d  |  %s", health, maxHealth, phase)
                                         : TextFormat("%d/%d", health, maxHealth);
    Rectangle label = {x+12, y+2, width-24, 26};
    shadow = label;
    shadow.y += 1;
    DrawGameTextIn(status, shadow, 19, BLACK, GAME_TEXT_BODY);
    DrawGameTextIn(status, label, 19, RAYWHITE, GAME_TEXT_BODY);
}

bool InitHud(Hud *hud) {
    hud->base = LoadTexture("assets/hud_base.png");
    hud->medium = LoadTexture("assets/hud_media.png");
    hud->critical = LoadTexture("assets/hud_critica.png");
    hud->defeated = LoadTexture("assets/hud_derrota.png");
    hud->healthFill = LoadTexture("assets/hud_vida.png");
    hud->dodgeFill = LoadTexture("assets/hud_esquiva.png");
    if (hud->base.id == 0 || hud->medium.id == 0 || hud->critical.id == 0 ||
        hud->defeated.id == 0 || hud->healthFill.id == 0 || hud->dodgeFill.id == 0 ||
        hud->base.width != (int) HUD_WIDTH || hud->base.height != (int) HUD_HEIGHT ||
        hud->medium.width != (int) HUD_WIDTH || hud->medium.height != (int) HUD_HEIGHT ||
        hud->critical.width != (int) HUD_WIDTH || hud->critical.height != (int) HUD_HEIGHT ||
        hud->defeated.width != (int) HUD_WIDTH || hud->defeated.height != (int) HUD_HEIGHT ||
        hud->healthFill.width != (int) HUD_WIDTH ||
        hud->healthFill.height != (int) HUD_HEIGHT ||
        hud->dodgeFill.width != (int) HUD_WIDTH ||
        hud->dodgeFill.height != (int) HUD_HEIGHT) {
        TraceLog(LOG_ERROR, "Nao foi possivel carregar os assets da HUD");
        UnloadHud(hud);
        return false;
    }
    SetTextureFilter(hud->base, TEXTURE_FILTER_POINT);
    SetTextureFilter(hud->medium, TEXTURE_FILTER_POINT);
    SetTextureFilter(hud->critical, TEXTURE_FILTER_POINT);
    SetTextureFilter(hud->defeated, TEXTURE_FILTER_POINT);
    SetTextureFilter(hud->healthFill, TEXTURE_FILTER_POINT);
    SetTextureFilter(hud->dodgeFill, TEXTURE_FILTER_POINT);
    return true;
}

static void DrawBar(const Texture2D *texture, float start, float length,
                    float ratio, float x, float y, float scale) {
    if (ratio <= 0.0f) return;
    if (ratio > 1.0f) ratio = 1.0f;
    float visible = length * ratio;
    DrawTexturePro(*texture,
        (Rectangle) { start, 0.0f, visible, HUD_HEIGHT },
        (Rectangle) { x + start * scale, y, visible * scale, HUD_HEIGHT * scale },
        (Vector2) { 0, 0 }, 0.0f, WHITE);
}

static void DrawCenteredLabel(const char *label, float centerX, float top,
                              int fontSize) {
    int width = MeasureGameText(label, fontSize);
    int x = (int) (centerX - width / 2.0f);
    int y = (int) top;
    DrawGameText(label, x, y + 1, fontSize, BLACK);
    DrawGameText(label, x, y, fontSize, RAYWHITE);
}

void DrawHud(const Hud *hud, int health, int maxHealth,
             float dodgeCooldown, float dodgeRecovery, double runSeconds) {
    float width = fminf(650.0f, GetScreenWidth() * 0.38f);
    float scale = width / HUD_WIDTH;
    float x = GetScreenWidth() - width - 16.0f;
    float y = 12.0f;
    float healthRatio = maxHealth > 0 ? (float) health / (float) maxHealth : 0.0f;
    const Texture2D *frame = &hud->base;
    if (healthRatio <= 0.0f) frame = &hud->defeated;
    else if (healthRatio <= 0.35f) frame = &hud->critical;
    else if (healthRatio <= 0.60f) frame = &hud->medium;
    DrawTexturePro(*frame,
        (Rectangle) { 0, 0, HUD_WIDTH, HUD_HEIGHT },
        (Rectangle) { x, y, width, HUD_HEIGHT * scale },
        (Vector2) { 0, 0 }, 0.0f, WHITE);

    int fontSize = (int) fmaxf(12.0f, 62.0f * scale);
    if (healthRatio <= 0.0f) {
        DrawCenteredLabel("DERROTA", x + 930.0f * scale,
                          y + 228.0f * scale - 1.0f, fontSize);
        return;
    }
    float dodgeRatio = dodgeRecovery > 0.0f
        ? 1.0f - dodgeCooldown / dodgeRecovery : 1.0f;
    DrawBar(&hud->healthFill, 285.0f, 1260.0f, healthRatio, x, y, scale);
    DrawBar(&hud->dodgeFill, 340.0f, 1110.0f, dodgeRatio, x, y, scale);

    DrawCenteredLabel(TextFormat("%d/%d", health, maxHealth),
                      x + 930.0f * scale, y + 228.0f * scale - 1.0f, fontSize);
    const char *dodgeLabel = dodgeCooldown > 0.0f
        ? TextFormat("%.1fs", dodgeCooldown) : "Esquiva pronta";
    DrawCenteredLabel(dodgeLabel, x + 945.0f * scale,
                      y + 373.0f * scale - 1.0f, fontSize);
    char timeLabel[40];
    SpeedrunFormat(timeLabel,sizeof(timeLabel),runSeconds);
    DrawCenteredLabel(timeLabel,x + 945.0f*scale,
                      y + HUD_HEIGHT*scale + 3.0f, fmaxf(16.0f,fontSize));
}

void DrawCombatStats(const char *weaponName, int level, const char *attackLabel, int weaponDamage,
                     const char *extraLabel, int extraDamage, int maxHealth, float speed, float multiplier) {
    const Color gold = {248, 208, 147, 255};
    const int x = 16, y = 14, width = 204;
    int height = extraLabel ? 112 : 94;
    DrawRectangle(x, y, width, height, (Color){22, 16, 28, 224});
    DrawRectangleLines(x, y, width, height, (Color){133, 92, 70, 255});
    DrawGameText(TextFormat("%s  ·  Nv. %d", weaponName, level), x+10, y+7, 20, gold);
    DrawGameText(TextFormat("%d %s", weaponDamage, attackLabel), x+10, y+31, 17, RAYWHITE);
    int row = y+50;
    if (extraLabel) {
        DrawGameText(TextFormat("%d %s", extraDamage, extraLabel), x+10, row, 17, RAYWHITE);
        row += 18;
    }
    DrawGameText(TextFormat("PV máx. %d  ·  Vel. %.0f", maxHealth, speed), x+10, row, 16, RAYWHITE);
    DrawGameText(TextFormat("Multiplicador de dano %.2fx", multiplier), x+10, row+18, 16, RAYWHITE);
}

void DrawDamageDealt(Vector2 center, float radius, int damage, float labelTime, float flashTime) {
    if (labelTime <= 0) return;
    if (flashTime > 0) {
        const Color glow = {255, 234, 177, 255};
        DrawCircleGradient((int)center.x, (int)center.y, Clamp(radius, 14, 44),
                           Fade(glow, flashTime/.14f*.73f), Fade(glow, 0));
    }
    const char *text = TextFormat("%d", damage);
    int size = 22;
    int x = (int)(center.x - MeasureGameText(text, size)*.5f);
    int y = (int)(center.y - Clamp(radius, 14, 44) - size - 11*(1-labelTime/.75f));
    float alpha = Clamp(labelTime/.24f, 0, 1);
    DrawGameText(text, x-1, y, size, Fade(BLACK, alpha));
    DrawGameText(text, x+1, y+2, size, Fade(BLACK, alpha));
    DrawGameText(text, x, y, size, Fade((Color){255, 224, 151, 255}, alpha));
}

void DrawDamageReceived(Camera2D camera, Vector2 player, Vector2 source, float remaining) {
    if (remaining <= 0) return;
    float width = GetScreenWidth(), height = GetScreenHeight();
    float band = fminf(65, height*.12f);
    float pulse = Clamp(remaining/.40f, 0, 1);
    Color red = Fade((Color){206, 31, 42, 255}, .68f*pulse);
    DrawRectangleGradientEx((Rectangle){0, 0, width, band}, red, BLANK, BLANK, red);
    DrawRectangleGradientEx((Rectangle){0, height-band, width, band}, BLANK, red, red, BLANK);
    DrawRectangleGradientEx((Rectangle){0, 0, band, height}, red, red, BLANK, BLANK);
    DrawRectangleGradientEx((Rectangle){width-band, 0, band, height}, BLANK, BLANK, red, red);

    Vector2 goal = GetWorldToScreen2D(source, camera);
    if (goal.x >= 0 && goal.x <= width && goal.y >= 0 && goal.y <= height) return;
    const float margin = 29;
    Vector2 start = GetWorldToScreen2D(player, camera);
    start.x = Clamp(start.x, margin, width-margin);
    start.y = Clamp(start.y, margin, height-margin);
    Vector2 dir = Vector2Normalize(Vector2Subtract(goal, start));
    float edgeX = fabsf(dir.x) < .001f ? INFINITY :
        ((dir.x > 0 ? width-margin : margin)-start.x)/dir.x;
    float edgeY = fabsf(dir.y) < .001f ? INFINITY :
        ((dir.y > 0 ? height-margin : margin)-start.y)/dir.y;
    Vector2 tip = Vector2Add(start, Vector2Scale(dir, fminf(edgeX, edgeY)));
    // Nos cantos, mantenha a seta junto à borda e fora dos painéis do jogador.
    if (tip.x < 240 && tip.y < 145) tip = (Vector2){margin, 145};
    float hudWidth = fminf(650, width*.38f);
    float hudBottom = 32 + hudWidth*HUD_HEIGHT/HUD_WIDTH;
    if (tip.x > width-hudWidth-36 && tip.y < hudBottom)
        tip = (Vector2){width-margin, hudBottom};
    Vector2 base = Vector2Subtract(tip, Vector2Scale(dir, 19));
    Vector2 side = Vector2Scale((Vector2){-dir.y, dir.x}, 9);
    float opacity = Clamp(remaining/.16f, 0, 1);
    DrawTriangle(Vector2Add(tip, Vector2Scale(dir, 4)),
                 Vector2Subtract(base, Vector2Scale(side, 1.35f)),
                 Vector2Add(base, Vector2Scale(side, 1.35f)), Fade(BLACK, opacity));
    DrawTriangle(tip, Vector2Subtract(base, side), Vector2Add(base, side),
                 Fade((Color){255, 110, 113, 255}, opacity));
}

void UnloadHud(Hud *hud) {
    if (hud->base.id != 0) UnloadTexture(hud->base);
    if (hud->medium.id != 0) UnloadTexture(hud->medium);
    if (hud->critical.id != 0) UnloadTexture(hud->critical);
    if (hud->defeated.id != 0) UnloadTexture(hud->defeated);
    if (hud->healthFill.id != 0) UnloadTexture(hud->healthFill);
    if (hud->dodgeFill.id != 0) UnloadTexture(hud->dodgeFill);
    *hud = (Hud) { 0 };
}
