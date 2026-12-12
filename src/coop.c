#include "coop.h"

#include <float.h>
#include <math.h>
#include <string.h>
#include "atmosphere.h"
#include "game_audio.h"
#include "game_input.h"
#include "game_text.h"
#include "raymath.h"
#include "weapon_select.h"

static const float swingDuration = .42f;
static const Color frame = {160, 111, 79, 255};
static const Color ink = {242, 217, 181, 255};
static const Color p1Tint = {238, 125, 125, 255};
static const Color p2Tint = {134, 208, 219, 255};

static bool Press(int device, int button) { return InputDeviceButton(device, button, false); }
static bool Hold(int device, int button) { return InputDeviceButton(device, button, true); }

void ResetCoopSeats(Coop *c) {
    memset(c->seats, 0, sizeof(c->seats));
    c->devices[0] = c->devices[1] = INPUT_AUTO;
    c->weapons[0] = c->weapons[1] = -1;
}

static int DeviceOnSide(const Coop *c, int side) {
    for (int i = 0; i < COOP_DEVICES; i++)
        if (c->seats[i].joined && c->seats[i].side == side) return i - 1;
    return INPUT_AUTO;
}

int UpdateCoopSeats(Coop *c) {
    bool ready = DeviceOnSide(c, COOP_RIGHT) != INPUT_AUTO &&
                 DeviceOnSide(c, COOP_LEFT) != INPUT_AUTO;
    bool keyActivity = false;
    for (int key = KEY_SPACE; key <= KEY_KB_MENU && !keyActivity; key++) keyActivity = KeyPressed(key);
    bool mouseActivity = Vector2LengthSqr(GetMouseDelta()) >= 9 ||
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
        IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) || GetMouseWheelMove() != 0;
    float w = GetScreenWidth(), h = GetScreenHeight();
    float width = fminf(w*.94f,1050), left = (w-width)/2;
    Vector2 pointer = GetMousePosition();
    bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    bool confirm = false;
    if (KeyPressed(KEY_ESCAPE)) return -1;
    for (int device = INPUT_DESKTOP; device <= INPUT_ARCADE; device++) {
        CoopSeat *seat = &c->seats[device + 1];
        if (!InputDeviceAvailable(device)) { *seat = (CoopSeat){0}; continue; }
        bool desktop = device == INPUT_DESKTOP;
        Vector2 stick = InputDeviceStick(device, GAMEPAD_AXIS_LEFT_X, GAMEPAD_AXIS_LEFT_Y);
        Vector2 aim = InputDeviceStick(device, GAMEPAD_AXIS_RIGHT_X, GAMEPAD_AXIS_RIGHT_Y);
        int axis = stick.x > .46f ? 1 : stick.x < -.46f ? -1 : fabsf(stick.x) < .23f ? 0 : seat->axis;
        int move = axis != seat->axis ? axis : 0;
        seat->axis = axis;
        bool any = desktop ? keyActivity || mouseActivity :
            Vector2LengthSqr(stick) > .24f || Vector2LengthSqr(aim) > .24f;
        for (int button = GAMEPAD_BUTTON_LEFT_FACE_UP; !any && button <= GAMEPAD_BUTTON_RIGHT_THUMB; button++)
            any = Press(device, button);
        bool back = Press(device, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        if (!seat->joined && any) {
            seat->joined = true;
            continue;
        }
        if (!seat->joined) continue;
        if (back) {
            if (seat->side == COOP_CENTER) return -1;
            seat->side = COOP_CENTER;
            ready = false;
            continue;
        }
        if ((desktop && (KeyPressed(KEY_LEFT) || KeyPressed(KEY_A))) ||
            Press(device, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) move = -1;
        if ((desktop && (KeyPressed(KEY_RIGHT) || KeyPressed(KEY_D))) ||
            Press(device, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) move = 1;
        int next = seat->side + move;
        if (desktop && click && CheckCollisionPointRec(pointer,(Rectangle){left,h*.32f,width,h*.42f})) {
            next = (int)Clamp((pointer.x-left)*3/width,0,2)-1;
            move = next-seat->side;
        }
        if (move && next >= COOP_LEFT && next <= COOP_RIGHT &&
            (next == COOP_CENTER || DeviceOnSide(c, next) == INPUT_AUTO)) {
            ready = false;
            seat->side = next;
        }
        if (seat->side != COOP_CENTER)
            confirm |= (desktop && (KeyPressed(KEY_ENTER) ||
                 (click && CheckCollisionPointRec(pointer,(Rectangle){left,h*.765f,width,h*.062f})))) ||
                Press(device, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || Press(device, GAMEPAD_BUTTON_MIDDLE_RIGHT);
    }
    c->devices[0] = DeviceOnSide(c, COOP_RIGHT);
    c->devices[1] = DeviceOnSide(c, COOP_LEFT);
    return ready && confirm && c->devices[0] != INPUT_AUTO && c->devices[1] != INPUT_AUTO;
}

static void SeatIcon(Vector2 at, bool keyboard, Color tint) {
    if (keyboard) {
        DrawRectangleRounded((Rectangle){at.x-27,at.y-11,42,22}, .19f, 4, tint);
        for (int row = 0; row < 2; row++) for (int col = 0; col < 6; col++)
            DrawRectangle((int)at.x-23+col*6, (int)at.y-7+row*7, 4, 4, (Color){31,23,34,255});
        DrawRectangleRounded((Rectangle){at.x+19,at.y-10,13,20}, .75f, 6, tint);
        DrawLine((int)at.x+25,(int)at.y-8,(int)at.x+25,(int)at.y-3,DARKPURPLE);
    } else {
        DrawRectangleRounded((Rectangle){at.x-25,at.y-12,50,24}, .7f, 8, tint);
        DrawCircleV((Vector2){at.x-17,at.y+7},9,tint);
        DrawCircleV((Vector2){at.x+17,at.y+7},9,tint);
        DrawRectangle((int)at.x-18,(int)at.y-2,12,4,DARKPURPLE);
        DrawRectangle((int)at.x-14,(int)at.y-6,4,12,DARKPURPLE);
        DrawCircleV((Vector2){at.x+15,at.y-4},2,DARKPURPLE);
        DrawCircleV((Vector2){at.x+20,at.y+1},2,DARKPURPLE);
    }
}

void DrawCoopSeats(const Coop *c) {
    float w = GetScreenWidth(), h = GetScreenHeight();
    float width = fminf(w*.94f,1050), left = (w-width)/2, col = width/3;
    DrawRectangleGradientV(0,0,(int)w,(int)h,(Color){38,18,36,255},(Color){11,9,18,255});
    DrawGameTextIn("Co-op Local", (Rectangle){left,h*.07f,width,h*.13f}, h*.087f, ink, GAME_TEXT_TITLE);
    DrawGameTextIn("Escolham um lado", (Rectangle){left,h*.21f,width,h*.075f},h*.041f,ink,GAME_TEXT_BODY);
    int stack[3] = {0};
    for (int i = 0; i < 3; i++) {
        Rectangle panel = {left+i*col+5,h*.32f,col-10,h*.42f};
        DrawRectangleRec(panel,(Color){27,18,31,255});
        Color label = i == 0 ? p2Tint : i == 2 ? p1Tint : ink;
        DrawRectangleLinesEx(panel,1,frame);
        DrawGameTextIn(i == 0 ? "P2" : i == 2 ? "P1" : "Dispositivos",
                       (Rectangle){panel.x+6,panel.y+6,panel.width-12,h*.065f},h*.04f,label,GAME_TEXT_TITLE);
        if (i != 1 && DeviceOnSide(c, i-1) == INPUT_AUTO)
            DrawGameTextIn("Livre",(Rectangle){panel.x,panel.y+h*.13f,panel.width,h*.06f},
                           h*.037f,Fade(label,.55f),GAME_TEXT_BODY);
    }
    for (int device = INPUT_DESKTOP; device <= INPUT_ARCADE; device++) {
        const CoopSeat *seat = &c->seats[device+1];
        if (!seat->joined) continue;
        int i = seat->side+1, row = stack[i]++;
        float x = left+i*col+col*.5f, y = h*.427f + row*h*.047f;
        Color tint = i == 0 ? p2Tint : i == 2 ? p1Tint : ink;
        SeatIcon((Vector2){x-col*.28f,y},device==INPUT_DESKTOP,tint);
        const char *name = device == INPUT_DESKTOP ? "Teclado e mouse" :
            device == INPUT_ARCADE ? "Arcade" : TextFormat("Controle %d",device+1);
        DrawGameTextIn(name, (Rectangle){x-col*.13f,y-h*.022f,col*.6f,h*.044f},h*.032f,tint,GAME_TEXT_BODY);
    }
    bool ready = DeviceOnSide(c, COOP_LEFT) != INPUT_AUTO && DeviceOnSide(c, COOP_RIGHT) != INPUT_AUTO;
    DrawGameTextIn(ready ? "Enter, A ou X para escolher as armas" : "Use o teclado, o mouse ou um controle para entrar",
                   (Rectangle){left,h*.765f,width,h*.062f},h*.036f, ready ? GOLD : ink,GAME_TEXT_BODY);
    DrawGameTextIn("Setas, direcional ou clique no lado  •  Esc para voltar",
                   (Rectangle){left,h*.865f,width,h*.056f},h*.027f,ink,GAME_TEXT_BODY);
}

void SpawnCoopPlayer(Coop *c, const Clearing *map, Vector2 leader, int maxHealth, bool newRun) {
    Vector2 side = {leader.x-68, leader.y};
    c->position = leader;
    FindFreeMapPosition(map,side,&c->position);
    if (Vector2DistanceSqr(c->position,leader) < 24*24) {
        side.x = leader.x+68;
        FindFreeMapPosition(map,side,&c->position);
    }
    c->map = ClearingMapId(map);
    c->health = newRun || c->health <= 0 ? maxHealth :
        (int)Clamp(c->health + maxHealth - c->maxHealth,1,maxHealth);
    c->maxHealth = maxHealth;
    c->facing = c->aimFacing = c->attackFacing = c->swingId = c->dodgeFacing = 0;
    c->walk = (PlayerWalkCycle){0};
    c->dashPose = 0;
    c->aim = (Vector2){0,1};
    c->dodge = c->dodgeCooldown = c->swing = c->swingCooldown = 0;
    c->dodgeProtectionRemaining = 0;
    c->dodgeProtected = false;
    c->hitCooldown = c->hitFlash = 0;
    c->targetTwo = c->moving = c->dodging = false;
    memset(c->bibleCooldowns,0,sizeof(c->bibleCooldowns));
    ResetGun(&c->gun);
    ResetBible(&c->bible);
}

static Vector2 Movement(int device) {
    if (device == INPUT_DESKTOP)
        return Vector2Normalize((Vector2){
            (KeyDown(KEY_D)||KeyDown(KEY_RIGHT))-(KeyDown(KEY_A)||KeyDown(KEY_LEFT)),
            (KeyDown(KEY_S)||KeyDown(KEY_DOWN))-(KeyDown(KEY_W)||KeyDown(KEY_UP))});
    Vector2 dpad = {
        Hold(device,GAMEPAD_BUTTON_LEFT_FACE_RIGHT)-Hold(device,GAMEPAD_BUTTON_LEFT_FACE_LEFT),
        Hold(device,GAMEPAD_BUTTON_LEFT_FACE_DOWN)-Hold(device,GAMEPAD_BUTTON_LEFT_FACE_UP)
    };
    return Vector2LengthSqr(dpad) > 0 ? Vector2Normalize(dpad) :
        InputDeviceStick(device,GAMEPAD_AXIS_LEFT_X,GAMEPAD_AXIS_LEFT_Y);
}

void UpdateCoopPlayer(Coop *c, const Clearing *map, EnemyGroup *enemies,
                      Camera2D camera, float dt, float speed, float dodgeRecovery,
                      int level, float multiplier) {
    c->hitFlash = fmaxf(0,c->hitFlash-dt);
    if (c->health <= 0) return;
    int device = c->devices[1], weapon = c->weapons[1];
    c->weaponLevel = level;
    bool desktop = device == INPUT_DESKTOP;
    Vector2 move = Movement(device);
    bool grabbed = c->targetTwo && IgrisHoldingPlayer(enemies);
    Vector2 center = {c->position.x,c->position.y-35};
    Vector2 aim = desktop ? Vector2Subtract(GetScreenToWorld2D(GetMousePosition(),camera),center) :
        InputDeviceStick(device,GAMEPAD_AXIS_RIGHT_X,GAMEPAD_AXIS_RIGHT_Y);
    bool hasAimStick = !desktop && Vector2LengthSqr(aim) >= .01f;
    if (!desktop && !hasAimStick) aim = move;
    if (Vector2LengthSqr(aim) > .0001f) c->aim = Vector2Normalize(aim);
    c->dodgeCooldown = fmaxf(0,c->dodgeCooldown-dt);
    c->swing = fmaxf(0,c->swing-dt);
    c->swingCooldown = fmaxf(0,c->swingCooldown-dt);
    bool dash = desktop ? KeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) :
        Press(device,GAMEPAD_BUTTON_LEFT_TRIGGER_1) || Press(device,GAMEPAD_BUTTON_LEFT_TRIGGER_2) ||
        Press(device,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    if (!grabbed && dash && c->dodgeCooldown <= 0 && c->dodge <= 0) {
        c->dodgeFacing = PlayerInputFacing(move,c->facing);
        c->dodgeDirection = Vector2LengthSqr(move) > 0 ? Vector2Normalize(move) : FacingVector(c->facing);
        c->dodge = PLAYER_DODGE_DURATION;
        c->dodgeProtectionRemaining = PLAYER_DODGE_PROTECTION_AFTER;
        c->dodgeCooldown = dodgeRecovery;
        c->walk.stride = 0;
        c->swing = 0;
        EmitSfx(SFX_DASH,c->position,1,1);
    }
    Vector2 before = c->position;
    c->dodging = c->dodge > 0;
    float dodgeMovementTime = 0.0f;
    if (!grabbed && c->dodging) {
        dodgeMovementTime = fminf(dt,c->dodge);
        MoveNecromancerPlayer(enemies,map,&c->position,
                              Vector2Scale(c->dodgeDirection,PLAYER_DODGE_SPEED*dodgeMovementTime));
        c->dodge -= dodgeMovementTime;
        c->facing = c->dodgeFacing;
        c->dashPose = PlayerDodgePose(c->dodge,PLAYER_DODGE_DURATION,c->dodgeFacing);
        if (Vector2DistanceSqr(before,c->position) < .01f) c->dodge = 0;
    } else if (!grabbed) {
        MoveNecromancerPlayer(enemies,map,&c->position,Vector2Scale(move,speed*dt));
    }
    c->dodgeProtected = UpdatePlayerDodgeProtection(&c->dodgeProtectionRemaining,c->dodging,dt,dodgeMovementTime);
    Vector2 traveled = Vector2Subtract(c->position,before);
    c->moving = UpdatePlayerWalk(&c->walk,&c->facing,move,traveled,grabbed || c->dodging,dt);
    bool attacking = !grabbed && !c->dodging && (desktop ? IsMouseButtonPressed(MOUSE_BUTTON_LEFT) :
        Press(device,GAMEPAD_BUTTON_RIGHT_TRIGGER_1) || Press(device,GAMEPAD_BUTTON_RIGHT_TRIGGER_2) ||
        Press(device,GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || (weapon == WEAPON_GUN && Hold(device,GAMEPAD_BUTTON_RIGHT_TRIGGER_2)));
    center = (Vector2){c->position.x,c->position.y-35};
    if (weapon == WEAPON_GUN) {
        Vector2 direction = c->aim;
        if (!desktop && attacking && c->gun.shotCooldown <= dt) {
            float assist = device == INPUT_ARCADE ? 34 : hasAimStick ? 16 : 26;
            direction = GunAssistedDirection(map,enemies,center,direction,assist);
        }
        c->aimFacing = PlayerWalkFacing(direction,c->aimFacing);
        if (!c->moving && !c->dodging) c->facing = c->aimFacing;
        float beforePose = c->gun.poseRemaining;
        UpdateGun(&c->gun,map,c->position,Vector2Add(center,Vector2Scale(direction,150)),dt,attacking,level);
        if (c->gun.poseRemaining > beforePose) c->attackFacing = c->aimFacing;
    } else if (weapon == WEAPON_BIBLE) {
        float before = c->bible.activationRemaining;
        UpdateBible(&c->bible,dt,attacking,level,true,c->position);
        if (c->bible.activationRemaining > before) {
            c->attackFacing = c->facing;
            EmitSfx(SFX_BIBLE,c->position,1,1);
        }
        for (int i = 0; i < ENEMY_PROJECTILE_COUNT; i++) {
            if (enemies->projectiles[i].remaining > 0 &&
                BibleBlocksCircle(&c->bible,c->position,enemies->projectiles[i].position,6)) {
                enemies->projectiles[i].remaining = 0;
                EmitSfx(SFX_BIBLE_BLOCK,enemies->projectiles[i].position,1,1);
            }
        }
    } else if (attacking && c->swingCooldown <= 0) {
        c->swing = swingDuration;
        c->swingId = c->swingId%3+1;
        c->attackFacing = PlayerWalkFacing(c->aim,c->facing);
        c->swingCooldown = level >= 1 ? .40f : .45f;
        c->swingAim = c->aim;
        memset(c->swingHits,0,sizeof(c->swingHits));
        EmitSfx(SFX_KATANA,c->position,1,1);
    }
    for (int i = 0; i < ENEMY_COUNT; i++) {
        Enemy *enemy = &enemies->list[i];
        c->bibleCooldowns[i] = fmaxf(0,c->bibleCooldowns[i]-dt);
        if (!EnemyCanBeHit(enemy)) continue;
        Vector2 point = EnemyCenter(enemy);
        float radius = EnemyHurtRadius(enemy);
        int damage = 0;
        if (weapon == WEAPON_GUN) {
            damage = GunHitEnemyCircle(&c->gun,i,point,radius);
        } else if (weapon == WEAPON_BIBLE && c->bibleCooldowns[i] <= 0 &&
                   BibleTouchesCircle(&c->bible,c->position,point,radius) &&
                   MapHasClearPath(map,c->position,enemy->position)) {
            damage = BibleContactDamage();
            c->bibleCooldowns[i] = BIBLE_HIT_COOLDOWN;
            if (level >= 1) KnockbackEnemy(enemy,map,c->position,BIBLE_L1_KNOCKBACK);
        } else if (weapon == WEAPON_KATANA && c->swing > 0 && c->swing <= .21f && !c->swingHits[i]) {
            Vector2 delta = Vector2Subtract(point,center);
            float range = Vector2Length(delta);
            float reach = level >= 1 ? 123 : 105;
            float alignment = level >= 3 ? .3007f : .4462f;
            if (range < reach+radius && Vector2DotProduct(delta,c->swingAim) >= range*alignment &&
                MapHasClearPath(map,c->position,enemy->position)) {
                damage = WeaponBaseDamage(weapon);
                c->swingHits[i] = true;
            }
        }
        int poolDamage = weapon == WEAPON_BIBLE && level >= 5 &&
            BibleHolyWaterHits(&c->bible,enemy->position,radius) ? BIBLE_POOL_DAMAGE : 0;
        if (!damage && !poolDamage) continue;
        int before = enemy->health;
        if (damage) DamageEnemyFrom(enemy,(int)ceilf(damage*multiplier),c->position);
        if (poolDamage) DamageEnemy(enemy,(int)ceilf(poolDamage*multiplier));
        if (weapon == WEAPON_KATANA && level >= 3 && enemy->health < before)
            KnockbackEnemy(enemy,map,c->position,42);
        if (enemy->health >= before) continue;
        if (enemy->damageLabelTime < .20f) enemy->displayedDamage = 0;
        enemy->displayedDamage += before-enemy->health;
        enemy->damageLabelTime = .75f;
        enemy->damageFlashTime = .14f;
        EmitSfx(weapon==WEAPON_GUN ? SFX_GUN_HIT : weapon==WEAPON_BIBLE ? SFX_BIBLE_HIT : SFX_KATANA_HIT,enemy->position,1,1);
        if (enemies->village && enemy->type == ENEMY_BOSS && enemy->health <= 0)
            enemies->villageBossDeathWeapon = weapon;
    }
}

bool CoopTargetsSecond(const Coop *c, const EnemyGroup *enemies, Vector2 leader) {
    if (!c->active || c->health <= 0) return false;
    if (IgrisHoldingPlayer(enemies)) return c->targetTwo;
    float p1 = FLT_MAX, p2 = FLT_MAX;
    for (int i = 0; i < ENEMY_COUNT; i++) {
        const Enemy *e = &enemies->list[i];
        if (!EnemyCanBeHit(e)) continue;
        p1 = fminf(p1,Vector2DistanceSqr(e->position,leader));
        p2 = fminf(p2,Vector2DistanceSqr(e->position,c->position));
    }
    return p2 < p1;
}

float CoopDodgeLift(const Coop *c) {
    return c->dodging ? PlayerDodgeLift(c->dodge,PLAYER_DODGE_DURATION) : 0;
}

void DrawCoopPlayer(const Coop *c, const Clearing *map, bool shadow, float idlePhase) {
    if (!c->active || c->health <= 0) return;
    int weapon = c->weapons[1];
    PlayerVisualState visual = {
        .feet=c->position,.weapon=weapon,.facing=c->facing,.walkFacing=c->walk.facing,
        .attackFacing=c->attackFacing,.gunAimFacing=c->aimFacing,.katanaAttackId=c->swingId,
        .stride=c->walk.stride,.lean=c->walk.lean,.idlePhase=idlePhase,
        .dashPose=c->dashPose,.katanaRemaining=c->swing,.katanaDuration=swingDuration,
        .walking=c->moving,.dodging=c->dodging,.gunFiring=c->gun.poseRemaining > 0,.sharedLocomotion=true
    };
    PlayerPose body = SelectPlayerPose(&c->art,&visual,&c->gun,&c->bible);
    if (shadow) {
        DrawPlayerPoseShadow(map,&c->art,&visual,body,CoopDodgeLift(c));
        return;
    }
    if (weapon == WEAPON_BIBLE) {
        DrawBible(&c->bible,c->position,false);
        DrawBibleActivation(&c->bible,c->position);
    }
    BeginAtmospherePlayer(map);
    DrawTexturePro(body.texture,body.source,body.destination,body.origin,body.rotation,WHITE);
    EndAtmosphereActors();
    if (weapon == WEAPON_GUN) DrawGun(&c->gun);
    if (weapon == WEAPON_BIBLE) DrawBible(&c->bible,c->position,true);
    if (weapon == WEAPON_KATANA && c->swing > 0 && c->swing <= .21f) {
        float angle = atan2f(c->swingAim.y,c->swingAim.x)*RAD2DEG;
        float arc = acosf(c->weaponLevel >= 3 ? .3007f : .4462f)*RAD2DEG;
        float reach = c->weaponLevel >= 1 ? 123 : 105;
        DrawRing((Vector2){c->position.x,c->position.y-35},reach-6,reach,angle-arc,angle+arc,30,Fade(p2Tint,c->swing/.21f));
    }
}
