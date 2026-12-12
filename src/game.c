#include "game_input.h"
#include "coop.h"
#include "game_text.h"
#include "raylib.h"
#include "raymath.h"
#include "clearing.h"
#include "hud.h"
#include "speedrun.h"
#include "menu.h"
#include "weapon_select.h"
#include "bible.h"
#include "gun.h"
#include "enemy.h"
#include "encounter.h"
#include "cutscene.h"
#include "guardian_cutscene.h"
#include "dev_tools.h"
#include "video_settings.h"
#include "atmosphere.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int DrawAngelRevival(const LogicMCQuestion *question) {
    const char *choices[] = {question->choices[0],question->choices[1],question->choices[2]};
    DrawRitualQuestion("A bênção do Anjo",question->questionText,
                       "Escolha a equivalente para voltar com metade da vida.",choices,3,RITUAL_GUIDE_EQUIVALENCE);
    return ReadRitualChoice(3);
}

static Camera2D FitClearing(const Clearing *clearing) {
    const float mapWidth = (float) clearing->background.width;
    const float mapHeight = (float) clearing->background.height;
    const float widthScale = (float) GetScreenWidth() / mapWidth;
    const float heightScale = (float) GetScreenHeight() / mapHeight;
    Camera2D camera = { 0 };
    camera.offset = (Vector2) { GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f };
    camera.zoom = widthScale < heightScale ? widthScale : heightScale;
    camera.target = (Vector2) { mapWidth / 2.0f, mapHeight / 2.0f };
    return camera;
}

static void DrawMapGuideArrow(Camera2D camera, Vector2 player, Vector2 target) {
    Vector2 actor=GetWorldToScreen2D(Vector2Subtract(player,(Vector2){0,35}),camera);
    Vector2 goal=GetWorldToScreen2D(target,camera);
    Vector2 direction=Vector2Normalize(Vector2Subtract(goal,actor));
    Vector2 tip=Vector2Add(actor,Vector2Scale(direction,46));
    if (Vector2DistanceSqr(actor,goal)<46*46) {
        tip=Vector2Subtract(actor,(Vector2){0,30});
        direction=Vector2Normalize(Vector2Subtract(goal,tip));
        if (Vector2LengthSqr(direction)<.01f) direction=(Vector2){0,1};
    }
    tip.x=Clamp(tip.x,19,GetScreenWidth()-19);
    tip.y=Clamp(tip.y,19,GetScreenHeight()-19);
    Vector2 side={-direction.y,direction.x};
    Vector2 base=Vector2Subtract(tip,Vector2Scale(direction,10));
    Vector2 tail=Vector2Subtract(tip,Vector2Scale(direction,18));
    Vector2 edge=Vector2Scale(side,5);
    Vector2 outlineBase=Vector2Subtract(base,Vector2Scale(direction,2));
    Vector2 outlineEdge=Vector2Scale(side,8);
    Color outline={29,19,27,230};
    Color gold={248,205,109,242};
    DrawLineEx(tail,base,6,outline);
    DrawTriangle(Vector2Add(tip,Vector2Scale(direction,3)),
                 Vector2Subtract(outlineBase,outlineEdge),Vector2Add(outlineBase,outlineEdge),outline);
    DrawLineEx(tail,base,2,gold);
    DrawTriangle(tip,Vector2Subtract(base,edge),Vector2Add(base,edge),gold);
}

static Vector2 RotateVector2(Vector2 dir, float radians) {
    float c = cosf(radians), s = sinf(radians);
    return (Vector2){dir.x * c - dir.y * s, dir.x * s + dir.y * c};
}

#define KATANA_BASE_RANGE 105.0f
#define KATANA_L1_RANGE 123.0f
#define KATANA_BASE_RECOVERY 0.45f
#define KATANA_L1_RECOVERY 0.40f
#define KATANA_BASE_ARC_DOT 0.4462f
#define KATANA_L3_ARC_DOT 0.3007f
#define KATANA_L3_KNOCKBACK 42.0f
#define KATANA_L2_DODGE_REDUCTION 0.8f
#define KATANA_MAX_SHOCKWAVES 12
#define KATANA_SHOCKWAVE_COOLDOWN 2.5f
#define KATANA_L5_SHOCKWAVE_COOLDOWN 1.8f
#define KATANA_L5_FAN_ANGLE_DEG 20.0f
#define KATANA_SHOCKWAVE_DAMAGE 16
#define KATANA_SHOCKWAVE_SPEED 620.0f
#define KATANA_SHOCKWAVE_LIFE 0.95f
#define KATANA_SHOCKWAVE_RADIUS 32.0f

typedef struct KatanaShockwave {
    Vector2 position;
    Vector2 direction;
    float life;
    bool hitEnemies[ENEMY_COUNT];
} KatanaShockwave;

static void UnloadKatanaSprites(KatanaSprites *sprites) {
    if (sprites->idle.id) UnloadTexture(sprites->idle);
    if (sprites->walk.id) UnloadTexture(sprites->walk);
    for (int i = 0; i < 3; i++)
        if (sprites->attack[i].id) UnloadTexture(sprites->attack[i]);
    *sprites = (KatanaSprites){0};
}

static bool InitKatanaSprites(KatanaSprites *sprites) {
    *sprites = (KatanaSprites){0};
    sprites->idle = LoadTexture("assets/protagonista/fluido/katana_idle_novo.png");
    sprites->walk = LoadTexture("assets/protagonista/fluido/katana_caminhada.png");
    for (int i = 0; i < 3; i++)
        sprites->attack[i] = LoadTexture(TextFormat("assets/protagonista/fluido/katana_golpe_%d.png", i + 1));
    if (!sprites->idle.id || !sprites->walk.id) { UnloadKatanaSprites(sprites); return false; }
    SetTextureFilter(sprites->idle, TEXTURE_FILTER_POINT);
    SetTextureFilter(sprites->walk, TEXTURE_FILTER_POINT);
    for (int i = 0; i < 3; i++) {
        if (!sprites->attack[i].id) { UnloadKatanaSprites(sprites); return false; }
        SetTextureFilter(sprites->attack[i], TEXTURE_FILTER_POINT);
    }
    return true;
}

int main(void) {
    const char *applicationDirectory = GetApplicationDirectory();
    if (DirectoryExists(TextFormat("%s/assets", applicationDirectory)) &&
        !ChangeDirectory(applicationDirectory))
        TraceLog(LOG_WARNING, "Nao foi possivel abrir a pasta de assets do executavel.");

    InitWindow(1280, 720, "Jogo PIF - Clareira");
    /* Opções de vídeo salvas em video_pif.cfg (padrão: tela cheia sem borda, 60 FPS, 100%). */
    VideoSettings *video = GetVideoSettings();
    LoadVideoSettings(video);
    if (video->fullscreen) ToggleGameFullscreen();
    else ApplyVideoWindowSize();
    SetExitKey(KEY_NULL);
    SetTargetFPS(video->fpsLimit);

    Clearing clearing = { 0 };
    if (!InitClearing(&clearing)) {
        CloseWindow();
        return 1;
    }

    Texture2D protagonist = LoadTexture("assets/protagonista/fluido/protagonista.png");
    if (protagonist.id == 0) {
        TraceLog(LOG_ERROR, "Nao foi possivel carregar a folha fluida do protagonista");
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }
    SetTextureFilter(protagonist, TEXTURE_FILTER_POINT);

    Texture2D dodgeSprites = LoadTexture("assets/protagonista/fluido/protagonista_dash.png");
    if (dodgeSprites.id == 0) {
        TraceLog(LOG_ERROR, "Nao foi possivel carregar a folha fluida de esquiva");
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }
    SetTextureFilter(dodgeSprites, TEXTURE_FILTER_POINT);

    KatanaSprites katanaSprites = {0};
    if (!InitKatanaSprites(&katanaSprites)) {
        TraceLog(LOG_ERROR, "Nao foi possivel carregar os sprites da katana");
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }

    Hud hud = { 0 };
    if (!InitHud(&hud)) {
        UnloadKatanaSprites(&katanaSprites);
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }

    Menu menu = { 0 };
    if (!InitMenu(&menu)) {
        UnloadKatanaSprites(&katanaSprites);
        UnloadHud(&hud);
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }
    WeaponSelect weaponSelect = { 0 };
    if (!InitWeaponSelect(&weaponSelect)) {
        UnloadKatanaSprites(&katanaSprites);
        UnloadMenu(&menu);
        UnloadHud(&hud);
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }
    Bible bible = { 0 };
    if (!InitBible(&bible)) {
        UnloadKatanaSprites(&katanaSprites);
        UnloadWeaponSelect(&weaponSelect);
        UnloadMenu(&menu);
        UnloadHud(&hud);
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }
    Gun gun = { 0 };
    if (!InitGun(&gun)) {
        UnloadKatanaSprites(&katanaSprites);
        UnloadBible(&bible);
        UnloadWeaponSelect(&weaponSelect);
        UnloadMenu(&menu);
        UnloadHud(&hud);
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }
    EnemyGroup enemies = { 0 };
    if (!InitEnemies(&enemies)) {
        UnloadGun(&gun);
        UnloadBible(&bible);
        UnloadWeaponSelect(&weaponSelect);
        UnloadMenu(&menu);
        UnloadHud(&hud);
        UnloadKatanaSprites(&katanaSprites);
        UnloadTexture(dodgeSprites);
        UnloadTexture(protagonist);
        UnloadClearing(&clearing);
        CloseWindow();
        return 1;
    }

    LoadGameFonts();
    Vector2 player = clearing.spawn;
    int playerHealth = 100;
    int playerMaxHealth = 100;
    float playerSpeed = PLAYER_BASE_SPEED;
    const float dodgeRecovery = 4.15f;
    float dodgeRemaining = 0.0f;
    float dodgeProtectionRemaining = 0.0f;
    float dodgeCooldown = 0.0f;
    Vector2 dodgeDirection = { 0.0f, 1.0f };
    int facing = 0; // 0: baixo, 1: cima, 2: esquerda, 3: direita
    int dodgeFacing = 0;
    PlayerWalkCycle walk = {0};
    bool walking = false;
    bool showCollisionGuide = false;
    bool showSpriteDebug = false;
    const float katanaAttackDuration = 0.42f;
    float katanaAttackRemaining = 0.0f;
    float katanaAttackCooldown = 0.0f;
    float katanaShockwaveCooldown = 0.0f;
    KatanaShockwave katanaShockwaves[KATANA_MAX_SHOCKWAVES] = {0};
    bool katanaDashReducedThisSwing = false;
    int katanaAttackFacing = 0;
    Vector2 katanaAttackDirection = {0.0f, 1.0f};
    int gunAttackFacing = 0;
    int gunAimFacing = 0;
    float gunWalkPose = 0.0f;
    int bibleAttackFacing = 0;
    int katanaAttackId = 0;
    enum { OPENING_SCREEN = 4, GUARDIAN_SCREEN = 5, COOP_SETUP_SCREEN = 6 };
    int screen = 0; /* 0: menu, 1: escolha da arma, 2: partida, 3: pausa */
    OpeningCutscene opening = {0};
    GuardianCutscene guardianIntro = {0};
    enum { GUARDIAN_STORY_INTRO, GUARDIAN_STORY_LIBERATION, GUARDIAN_STORY_PASSAGE,
           VILLAGE_STORY_AFTERMATH, ANGEL_STORY, IGRIS_STORY_INTRO, IGRIS_STORY_AFTERMATH,
           BONELAND_STORY_AFTERMATH } guardianStory=GUARDIAN_STORY_INTRO;
    DevTools devTools={.wave=1,.selected=6};
    bool devOpeningWasPaused=false,devGuardianWasPaused=false;
    bool openingPreview=false;
    int previewReturnScreen=0;
    bool openingSeen = false;
    bool deathHandled=false, revivalPending=false;
    LogicMCQuestion revivalQuestion={0};
    bool choosingWeaponAfterDeath=false;
    int currentWeapon = -1;
    Encounter encounter = {.progress = {.weapon=0}};
    SpeedrunBoard speedrunBoard;
    SpeedrunLoad(&speedrunBoard);
    bool speedrunRecorded=false;
    bool speedrunNamePending=false;
    char speedrunName[SPEEDRUN_NAME_BYTES]={0};
    int speedrunNameBytes=0, speedrunNameChars=0, speedrunLetter=0;
    const char speedrunAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";
    double completedRunTime=0;
    const float entryFadeDuration = 1.15f;
    float entryFadeRemaining = 0.0f;
    InitAtmosphere();
    Vector2 gamepadAimDirection = {0};

    const PlayerArt playerArt = {
        .body=protagonist,.dash=dodgeSprites,.katana=katanaSprites,
        .gunIdle=gun.idleBody,.gunWalk=gun.walkBody,.gunShot=gun.body,
        .bibleIdle=bible.idle,.bibleWalk=bible.walk,.bibleCast=bible.activation
    };
    Coop coop = {0};
    int coopPauseOwner = 0;
    bool audioDebug=false;
    int audioMap=ClearingMapId(&clearing), audioHealth=playerHealth, audioPartnerHealth=0;
    bool audioWasInRun=false;
    while (!WindowShouldClose()) {
        if (screen == 0 && coop.active) {
            coop.active = false;
            weaponSelect.coopPlayer = 0;
            SetCheckpointWritesEnabled(true);
        }
        if (screen == 2 && coop.active && coop.map != ClearingMapId(&clearing)) {
            bool revivePrimary = playerHealth<=0;
            Vector2 arrival = revivePrimary ? coop.position : player;
            SpawnCoopPlayer(&coop,&clearing,arrival,encounter.progress.maxHealth,false);
            if (revivePrimary) {
                player = coop.position;
                coop.position = arrival;
                playerHealth = encounter.progress.maxHealth;
                dodgeProtectionRemaining = dodgeRemaining = dodgeCooldown = 0;
                facing = 0;
                walk = (PlayerWalkCycle){0};
                gamepadAimDirection = (Vector2){0};
            }
        }
        bool p1Fallen = playerHealth <= 0;
        bool p2Fallen = coop.active && coop.health <= 0;
        bool partnerLeads = coop.active && p1Fallen && !p2Fallen;
        Vector2 *leaderPosition = partnerLeads ? &coop.position : &player;
        int *leaderHealth = partnerLeads ? &coop.health : &playerHealth;
        int coopDevice = INPUT_AUTO;
        if (coop.active) {
            int owner = 0;
            if (screen == 3) owner = coopPauseOwner;
            else if (screen == 1) owner = weaponSelect.coopPlayer == 2;
            else if (screen == 2 || screen == GUARDIAN_SCREEN) owner = partnerLeads;
            coopDevice = coop.devices[owner];
        }
        SelectInputDevice(coopDevice);
        UpdateGameInput();
        bool gamepadAiming = UsingGamepad();
        bool gesture=PadButtonPressed() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
            IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
        if (!menu.audio.unlocked && !gesture) {
            for (int key=KEY_SPACE; key<=KEY_KB_MENU; key++) {
                if (KeyPressed(key)) { gesture=true; break; }
            }
        }
        if (KeyPressed(KEY_F10)) {
            audioDebug=!audioDebug;
            if (!audioDebug) ResetAudioDebugMusic();
        }
        SetGameAudioContext(&menu.audio,*leaderPosition,gesture,!IsWindowFocused() || IsWindowMinimized(),
                            screen==3 || devTools.open || audioDebug);
        if (audioDebug) {
            BeginDrawing();
            ClearBackground((Color){24,17,27,255});
            DrawAudioDebug(&menu.audio,GetFrameTime());
            EndDrawing();
            continue;
        }
        bool audioInRun=screen==2 || screen==3 || screen==GUARDIAN_SCREEN;
        int mapNow=ClearingMapId(&clearing);
        if (audioInRun && (!audioWasInRun || mapNow!=audioMap)) PlaySfx(SFX_MAP);
        if (audioInRun && audioWasInRun && mapNow==audioMap) {
            if ((audioHealth>0 && p1Fallen) || (p2Fallen && audioPartnerHealth>0)) PlaySfx(SFX_PLAYER_DOWN);
            else if (playerHealth<audioHealth || (coop.active && coop.health<audioPartnerHealth)) PlaySfx(SFX_PLAYER_HURT);
            else if (playerHealth>audioHealth) PlaySfx(SFX_HEAL);
        }
        if (coop.active && p1Fallen && audioHealth>0) {
            ResetGun(&gun);
            ResetBible(&bible);
            dodgeProtectionRemaining = dodgeRemaining = katanaAttackRemaining = katanaAttackCooldown = katanaShockwaveCooldown = 0;
            memset(katanaShockwaves,0,sizeof(katanaShockwaves));
        }
        if (coop.active && IgrisHoldingPlayer(&enemies) &&
            (coop.targetTwo ? p2Fallen : p1Fallen))
            enemies.list[0].attackConnected = false;
        audioMap=mapNow;
        audioHealth=playerHealth;
        audioPartnerHealth=coop.active ? coop.health : 0;
        audioWasInRun=audioInRun;
        if ((screen==2 || screen==GUARDIAN_SCREEN || screen==OPENING_SCREEN) &&
            !devTools.open && !openingPreview && *leaderHealth>0 &&
            !(encounter.progress.map==NECROMANCER_MAP && encounter.phase==ENCOUNTER_CLEAR))
            SpeedrunTick(GetFrameTime());
        bool resolvingDeath=(screen==2 || screen==3) && p1Fallen && (!coop.active || p2Fallen);
        bool toolsBlocked=coop.active || screen==COOP_SETUP_SCREEN || resolvingDeath || choosingWeaponAfterDeath || speedrunNamePending;
        if (toolsBlocked) devTools.open=false;
        bool devToggle=!toolsBlocked && IsKeyPressed(KEY_F1);
        bool devWasOpen=devTools.open;
        if (devToggle && !devWasOpen) {
            devTools.open=true;
            devTools.status[0]=0;
            devTools.collision=showCollisionGuide;
            if ((screen==2 || screen==3 || screen==GUARDIAN_SCREEN) && encounter.progress.stage>0) {
                devTools.map=encounter.progress.map;
                devTools.wave=encounter.progress.stage>CLEARING_BOSS_STAGE ? CLEARING_BOSS_STAGE : encounter.progress.stage;
                if (clearing.necromancerArena && enemies.list[0].necromancerForm<3)
                    devTools.wave=enemies.list[0].necromancerForm>0?enemies.list[0].necromancerForm:1;
                devTools.weapon=encounter.progress.weapon;
                devTools.weaponLevel=encounter.progress.weaponLevel[devTools.weapon];
            }
            devOpeningWasPaused=opening.paused;
            devGuardianWasPaused=guardianIntro.paused;
            if (screen==OPENING_SCREEN) SetOpeningCutscenePaused(&opening,true);
            if (screen==GUARDIAN_SCREEN) SetGuardianCutscenePaused(&guardianIntro,true);
        }
        GameTrack track = TRACK_SILENT;
        int musicPhase=0;
        float musicStrength=1;
        if (screen==0) track=TRACK_MENU;
        else if ((screen==2 || screen==3) && *leaderHealth>0) {
            int map=ClearingMapId(&clearing);
            const Enemy *boss=&enemies.list[0];
            if (clearing.chapel || clearing.basement || clearing.invertedChapel) {
                if (encounter.phase!=ENCOUNTER_ANGEL_CINEMATIC) track=TRACK_CHAPEL;
            } else if (clearing.village &&
                       (encounter.phase==ENCOUNTER_VILLAGE_LETTER_READY || encounter.phase==ENCOUNTER_LETTER)) {
                track=TRACK_VILLAGE_LEADER;
                musicStrength=.62f;
            } else if (!encounter.guardianIntroPending &&
                       (encounter.phase==ENCOUNTER_FIGHT || encounter.phase==ENCOUNTER_REWARD ||
                        encounter.phase==ENCOUNTER_SEAL)) {
                if (clearing.village && encounter.villageHordeStarted) {
                    track=TRACK_VILLAGE_HORDE;
                } else if (encounter.phase==ENCOUNTER_FIGHT && EncounterBossVisible(&encounter,&enemies)) {
                    track=BossTrackForBattle(&menu.audio,map);
                    musicPhase=clearing.necromancerArena ? boss->necromancerForm :
                        boss->igrisFinalForm ? 3 : boss->guardianPhase==GUARDIAN_PHASE_ONE ? 1 : 2;
                } else if (!clearing.necromancerArena && encounter.progress.stage<CLEARING_BOSS_STAGE) {
                    track=TRACK_COMBAT;
                }
            }
            bool hordeArrival=track==TRACK_VILLAGE_HORDE && encounter.phase==ENCOUNTER_FIGHT;
            if (screen==3 || (EncounterPaused(&encounter) && !hordeArrival)) musicStrength=.42f;
        }
        if (devTools.open) musicStrength*=.15f;
        UpdateBossMusic(&menu.audio,track,musicPhase,musicStrength,GetFrameTime());
        if (devTools.open) {
            if (screen==2 || screen==3 || screen==GUARDIAN_SCREEN) SpeedrunInvalidate();
            bool inPractice=encounter.practice && (screen==2 || screen==3);
            DevAction action=devToggle && devWasOpen ? DEV_CLOSE : UpdateDevTools(&devTools,inPractice);
            if (action==DEV_CLOSE) {
                devTools.open=false;
                showCollisionGuide=devTools.collision;
                if (screen==OPENING_SCREEN) SetOpeningCutscenePaused(&opening,devOpeningWasPaused);
                if (screen==GUARDIAN_SCREEN) SetGuardianCutscenePaused(&guardianIntro,devGuardianWasPaused);
            } else if (action==DEV_OPENING) {
                OpeningCutscene preview={0};
                if (InitOpeningCutscene(&preview,menu.audio.volume[AUDIO_MUSIC]/100.0f,
                                         menu.audio.volume[AUDIO_EFFECTS]/100.0f)) {
                    previewReturnScreen=screen==OPENING_SCREEN || screen==GUARDIAN_SCREEN ? 0 : screen;
                    UnloadOpeningCutscene(&opening);
                    UnloadGuardianCutscene(&guardianIntro);
                    opening=preview;
                    openingPreview=true;
                    devOpeningWasPaused=devGuardianWasPaused=false;
                    screen=OPENING_SCREEN;
                    devTools.open=false;
                } else snprintf(devTools.status,sizeof(devTools.status),"Não foi possível carregar a abertura.");
            } else if (action==DEV_MENU) {
                UnloadOpeningCutscene(&opening);
                UnloadGuardianCutscene(&guardianIntro);
                openingPreview=false;
                devTools.open=false;
                screen=0;
            } else if (action==DEV_HEAL && inPractice && playerHealth>0) {
                playerHealth=encounter.progress.maxHealth;
                encounter.progress.health=playerHealth;
                ResetGun(&gun);
                ResetBible(&bible);
                dodgeProtectionRemaining=dodgeRemaining=dodgeCooldown=katanaAttackRemaining=katanaAttackCooldown=0;
                screen=2;
                devTools.open=false;
            } else if (action==DEV_CLEAR_STAGE && inPractice) {
                if (encounter.phase==ENCOUNTER_FIGHT && !encounter.guardianIntroPending) {
                    ClearEnemyAttacks(&enemies);
                    encounter.presentation=(StagePresentation){0};
                    if (encounter.progress.stage==CLEARING_BOSS_STAGE &&
                        (encounter.progress.map<=1 || encounter.progress.map==BONELAND_MAP ||
                         encounter.progress.map==TEMPLAR_FIELD_MAP ||
                         encounter.progress.map==NECROMANCER_MAP) &&
                        enemies.list[0].type==ENEMY_BOSS) {
                        Enemy *boss=&enemies.list[0];
                        boss->guardianPhase=GUARDIAN_PHASE_TWO;
                        boss->health=0;
                        boss->state=ENEMY_FALLEN;
                        boss->stateTime=0;
                        if (clearing.necromancerArena) {
                            boss->necromancerForm=3;
                            boss->position=clearing.pedestal;
                        }
                        player=boss->position;
                        OpenEncounterSeal(&encounter,&enemies,player);
                    } else {
                        for (int i=0; i<ENEMY_COUNT; i++) enemies.list[i]=(Enemy){.state=ENEMY_GONE};
                        UpdateEncounter(&encounter,&enemies,&clearing,player,&playerHealth);
                    }
                    screen=2;
                    devTools.open=false;
                } else snprintf(devTools.status,sizeof(devTools.status),"Conclua a recompensa ou o selamento antes de encerrar outra onda.");
            } else if (action==DEV_STAGE || action==DEV_BOSS_ONE || action==DEV_BOSS_TWO ||
                       action==DEV_GUARDIAN || action==DEV_SEAL || action==DEV_LIBERATION || action==DEV_PASSAGE) {
                if (StartDevEncounter(&devTools,action,&encounter,&enemies,&clearing,&player,&playerHealth)) {
                    UnloadOpeningCutscene(&opening);
                    UnloadGuardianCutscene(&guardianIntro);
                    openingPreview=false;
                    currentWeapon=encounter.progress.weapon;
                    playerMaxHealth=encounter.progress.maxHealth;
                    playerSpeed=encounter.progress.speed;
                    ResetGun(&gun);
                    ResetBible(&bible);
                    dodgeProtectionRemaining=dodgeRemaining=dodgeCooldown=katanaAttackRemaining=katanaAttackCooldown=0;
                    katanaAttackId=0;
                    walk.stride=0;
                    walk.lean=0;
                    gunWalkPose=0;
                    facing=walk.facing=0;
                    entryFadeRemaining=0;
                    showCollisionGuide=devTools.collision;
                    screen=2;
                    devTools.open=false;
                } else snprintf(devTools.status,sizeof(devTools.status),"Não foi possível carregar o cenário de teste.");
            }
            BeginGameFrame();
                ClearBackground(BLACK);
                if (devTools.open) DrawDevTools(&devTools,inPractice);
            EndGameFrame();
            continue;
        }
        if (screen == GUARDIAN_SCREEN) {
            GuardianCutsceneInput input=ReadGuardianCutsceneInput();
            if (guardianIntro.mouseAdvance && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) input.advance=true;
            UpdateGuardianCutscene(&guardianIntro,GetFrameTime(),input);
            if (guardianIntro.finished) {
                bool skipped=guardianIntro.skipped;
                UnloadGuardianCutscene(&guardianIntro);
                encounter.progress.health=*leaderHealth;
                if (guardianStory==GUARDIAN_STORY_INTRO) CompleteGuardianIntro(&encounter,true);
                else if (guardianStory==GUARDIAN_STORY_LIBERATION) {
                    CompleteGuardianLiberation(&encounter);
                    if (skipped) FindFreeMapPosition(&clearing,clearing.pedestal,leaderPosition);
                } else if (guardianStory==VILLAGE_STORY_AFTERMATH) CompleteVillageCinematic(&encounter);
                else if (guardianStory==ANGEL_STORY) CompleteAngelCinematic(&encounter,*leaderHealth);
                else if (guardianStory==IGRIS_STORY_INTRO) CompleteIgrisIntro(&encounter,&enemies);
                else if (guardianStory==IGRIS_STORY_AFTERMATH)
                    CompleteIgrisAftermath(&encounter,&enemies,&clearing,leaderPosition,*leaderHealth);
                else if (guardianStory==GUARDIAN_STORY_PASSAGE)
                    CompleteGuardianPassage(&encounter,&enemies,&clearing,leaderPosition,*leaderHealth);
                screen=2;
                entryFadeRemaining=guardianStory==IGRIS_STORY_INTRO ? 0 : entryFadeDuration;
            }
            BeginGameFrame();
                ClearBackground(BLACK);
                if (screen==GUARDIAN_SCREEN) DrawGuardianCutscene(&guardianIntro);
            EndGameFrame();
            continue;
        }
        if (screen == 0) {
            MenuAction action = UpdateMenu(&menu);
            if (action == MENU_QUIT) break;
            if (action == MENU_COOP && (!InitPartnerArt(&coop.art,&playerArt) || !InitCoopHud(&hud))) {
                TraceLog(LOG_WARNING,"Nao foi possivel carregar a arte ou o HUD do P2.");
                action = MENU_NONE;
            }
            if (action == MENU_COOP) {
                ResetCoopSeats(&coop);
                screen = COOP_SETUP_SCREEN;
                BeginGameFrame();
                DrawCoopSeats(&coop);
                EndGameFrame();
                continue;
            }
            if (action == MENU_START) {
                weaponSelect.selected = 0;
                screen = 1;
                continue;
            } else if (action == MENU_CONTINUE) {
                RunProgress progress;
                if (LoadClearingCheckpoint(&progress)) {
                    SpeedrunStart(progress.runSeconds,progress.runEligible);
                    speedrunRecorded=progress.map==NECROMANCER_MAP && progress.stage==CLEARING_COMPLETE_STAGE;
                    if (ClearingMapId(&clearing) != progress.map) {
                        Clearing next = {0};
                        if (!InitCampaignMap(&next, progress.map)) break;
                        UnloadClearing(&clearing);
                        clearing = next;
                    }
                    BeginEncounter(&encounter,&enemies,&clearing,progress,clearing.spawn);
                    currentWeapon=progress.weapon;
                    playerMaxHealth=progress.maxHealth;
                    playerHealth=progress.health;
                    playerSpeed=progress.speed;
                    screen=2;
                }
            }
            if (screen == 2) {
                player = clearing.spawn;
                dodgeProtectionRemaining = dodgeRemaining = 0.0f;
                dodgeCooldown = 0.0f;
                facing = walk.facing = 0;
                walk.stride = 0.0f;
                walk.lean = 0.0f;
                gunWalkPose = 0.0f;
                ResetBible(&bible);
                ResetGun(&gun);
                katanaAttackRemaining = 0.0f;
                katanaAttackCooldown = 0.0f;
                katanaAttackId = 0;
                katanaShockwaveCooldown = 0.0f;
                memset(katanaShockwaves, 0, sizeof(katanaShockwaves));
                entryFadeRemaining = entryFadeDuration;
            }
            BeginGameFrame();
                ClearBackground(BLACK);
                DrawMenu(&menu);
            EndGameFrame();
            continue;
        }
        if (screen == COOP_SETUP_SCREEN) {
            int action = UpdateCoopSeats(&coop);
            if (action < 0) { screen = 0; continue; }
            if (action > 0) {
                coop.active = true;
                coop.gun = gun;
                coop.bible = bible;
                SetCheckpointWritesEnabled(false);
                weaponSelect.coopPlayer = 1;
                weaponSelect.selected = 0;
                screen = 1;
            }
            BeginGameFrame();
            DrawCoopSeats(&coop);
            EndGameFrame();
            continue;
        }
        if (screen == 1 || screen == OPENING_SCREEN) {
            bool fromOpening = screen == OPENING_SCREEN;
            int choice;
            if (fromOpening) {
                UpdateOpeningCutscene(&opening, GetFrameTime());
                BeginGameFrame();
                    ClearBackground(BLACK);
                    if (!opening.finished) DrawOpeningCutscene(&opening);
                EndGameFrame();
                if (!opening.finished) continue;
                UnloadOpeningCutscene(&opening);
                if (openingPreview) {
                    openingPreview=false;
                    screen=previewReturnScreen;
                    devTools.open=true;
                    snprintf(devTools.status,sizeof(devTools.status),"Prévia da abertura concluída. Escolha outro teste ou feche o painel.");
                    continue;
                }
                choice = currentWeapon;
            } else {
                bool connected = !coop.active || InputDeviceAvailable(coopDevice);
                weaponSelect.coopDesktop = coopDevice == INPUT_DESKTOP;
                choice = connected ? UpdateWeaponSelect(&weaponSelect) :
                    KeyPressed(KEY_ESCAPE) ? -2 : -1;
            }
            if (choice == -2) {
                choosingWeaponAfterDeath=false;
                if (coop.active) {
                    coop.active = false;
                    weaponSelect.coopPlayer = 0;
                    SetCheckpointWritesEnabled(true);
                    screen = COOP_SETUP_SCREEN;
                    BeginGameFrame();
                    DrawCoopSeats(&coop);
                    EndGameFrame();
                } else screen = 0;
                continue;
            }
            if (choice >= 0) {
                choosingWeaponAfterDeath=false;
                if (coop.active && !fromOpening) {
                    coop.weapons[weaponSelect.coopPlayer-1] = choice;
                    if (weaponSelect.coopPlayer == 1) {
                        weaponSelect.coopPlayer = 2;
                        weaponSelect.selected = 0;
                        BeginGameFrame();
                        ClearBackground(BLACK);
                        DrawWeaponSelect(&weaponSelect);
                        EndGameFrame();
                        continue;
                    }
                    choice = coop.weapons[0];
                }
                if (!fromOpening) { SpeedrunStart(0,!coop.active); speedrunRecorded=false; }
                if (!openingSeen) {
                    openingSeen = true;
                    if (InitOpeningCutscene(&opening, menu.audio.volume[AUDIO_MUSIC]/100.0f,
                                            menu.audio.volume[AUDIO_EFFECTS]/100.0f)) {
                        currentWeapon = choice;
                        screen = OPENING_SCREEN;
                        BeginGameFrame();
                            ClearBackground(BLACK);
                            DrawOpeningCutscene(&opening);
                        EndGameFrame();
                        continue;
                    }
                    TraceLog(LOG_WARNING, "Abertura indisponivel. Iniciando a partida.");
                }
                if (ClearingMapId(&clearing) != 0) {
                    Clearing next={0};
                    if (!InitClearing(&next)) break;
                    UnloadClearing(&clearing);
                    clearing=next;
                }
                currentWeapon = choice;
                RunProgress progress=NewRunProgress(currentWeapon);
                BeginEncounter(&encounter,&enemies,&clearing,progress,clearing.spawn);
                if (fromOpening) encounter.presentation.areaSubtitle = "A Terra dos que Não Descansam";
                playerMaxHealth=progress.maxHealth;
                playerSpeed=progress.speed;
                if (!SaveClearingCheckpoint(&progress))
                    TraceLog(LOG_WARNING, "Nao foi possivel salvar a arma escolhida");
                player = clearing.spawn;
                playerHealth = playerMaxHealth;
                dodgeProtectionRemaining = dodgeRemaining = 0.0f;
                dodgeCooldown = 0.0f;
                facing = walk.facing = 0;
                walk.stride = 0.0f;
                walk.lean = 0.0f;
                gunWalkPose = 0.0f;
                ResetBible(&bible);
                ResetGun(&gun);
                katanaAttackRemaining = 0.0f;
                katanaAttackCooldown = 0.0f;
                katanaAttackId = 0;
                katanaShockwaveCooldown = 0.0f;
                memset(katanaShockwaves, 0, sizeof(katanaShockwaves));
                entryFadeRemaining = entryFadeDuration;
                if (coop.active) {
                    gamepadAimDirection = (Vector2){0};
                    SpawnCoopPlayer(&coop,&clearing,player,playerMaxHealth,true);
                }
                screen = 2;
            }
            if (fromOpening) continue;
            BeginGameFrame();
                ClearBackground(BLACK);
                DrawWeaponSelect(&weaponSelect);
                if (coop.active && !InputDeviceAvailable(coopDevice))
                    DrawGameTextIn("Reconecte o controle ou pressione Esc",
                        (Rectangle){0,GetScreenHeight()*.88f,GetScreenWidth(),35},20,GOLD,GAME_TEXT_BODY);
            EndGameFrame();
            continue;
        }
        if (clearing.necromancerArena && encounter.phase==ENCOUNTER_CLEAR &&
            encounter.presentation.remaining<=0 &&
            !speedrunRecorded && !encounter.practice && SpeedrunEligible()) {
            speedrunRecorded=true;
            speedrunNamePending=true;
            completedRunTime=SpeedrunTime();
            speedrunName[0]=0;
            speedrunNameBytes=speedrunNameChars=speedrunLetter=0;
        }
        if (speedrunNamePending) {
            const int alphabetSize = (int)sizeof(speedrunAlphabet) - 1;
            int step = (int)PadNavigate(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) -
                       (int)PadNavigate(GAMEPAD_BUTTON_LEFT_FACE_LEFT) +
                       6 * ((int)PadNavigate(GAMEPAD_BUTTON_LEFT_FACE_DOWN) -
                            (int)PadNavigate(GAMEPAD_BUTTON_LEFT_FACE_UP));
            speedrunLetter = (speedrunLetter + step + alphabetSize) % alphabetSize;
            int codepoint = PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ?
                            speedrunAlphabet[speedrunLetter] : TextInputPressed();
            for (; codepoint != 0; codepoint = TextInputPressed()) {
                if (codepoint<32 || codepoint>255 || (codepoint>=127 && codepoint<160) ||
                    speedrunNameChars>=24) continue;
                int utf8Size=0;
                const char *utf8=CodepointToUTF8(codepoint,&utf8Size);
                if (speedrunNameBytes+utf8Size>=SPEEDRUN_NAME_BYTES) continue;
                memcpy(speedrunName+speedrunNameBytes,utf8,(size_t)utf8Size);
                speedrunNameBytes+=utf8Size;
                speedrunName[speedrunNameBytes]=0;
                speedrunNameChars++;
            }
            if ((KeyPressed(KEY_BACKSPACE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) && speedrunNameBytes>0) {
                do {speedrunNameBytes--;} while (speedrunNameBytes>0 &&
                    ((unsigned char)speedrunName[speedrunNameBytes]&0xC0)==0x80);
                speedrunName[speedrunNameBytes]=0;
                speedrunNameChars--;
            }
            bool hasName=false;
            for (int i=0;i<speedrunNameBytes;i++)
                if (speedrunName[i]!=' ') {hasName=true;break;}
            if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
                speedrunNamePending=false;
                screen=0;
                continue;
            }
            if (hasName && (KeyPressed(KEY_ENTER) || PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
                if (SpeedrunRecord(&speedrunBoard,completedRunTime,speedrunName))
                    speedrunNamePending=false;
                else TraceLog(LOG_WARNING,"Nao foi possivel salvar o nome da run");
            }
            float sw=(float)GetScreenWidth(), sh=(float)GetScreenHeight();
            Rectangle panel={sw*.1f,sh*.2f,sw*.8f,sh*.6f};
            char timeText[40];
            SpeedrunFormat(timeText,sizeof(timeText),completedRunTime);
            BeginGameFrame();
                ClearBackground((Color){16,10,22,255});
                DrawRectangleRounded(panel,.08f,8,(Color){35,22,34,245});
                DrawRectangleRoundedLinesEx(panel,.08f,8,2,GOLD);
                DrawGameTextIn("Run concluída",(Rectangle){panel.x+12,panel.y+14,panel.width-24,panel.height*.19f},
                               48,GOLD,GAME_TEXT_TITLE);
                DrawGameTextIn(timeText,(Rectangle){panel.x+12,panel.y+panel.height*.24f,panel.width-24,panel.height*.15f},
                               38,RAYWHITE,GAME_TEXT_BODY);
                const char *namePrompt = "Nome de quem concluiu a run";
                if (UsingGamepad())
                    namePrompt = speedrunAlphabet[speedrunLetter] == ' '
                        ? "Direcional: escolher  ‹ espaço ›"
                        : TextFormat("Direcional: escolher  ‹ %c ›", speedrunAlphabet[speedrunLetter]);
                DrawGameTextIn(namePrompt,(Rectangle){panel.x+12,panel.y+panel.height*.42f,panel.width-24,panel.height*.12f},
                               27,RAYWHITE,GAME_TEXT_BODY);
                Rectangle input={panel.x+panel.width*.1f,panel.y+panel.height*.56f,panel.width*.8f,panel.height*.16f};
                DrawRectangleRec(input,Fade(BLACK,.65f));
                DrawRectangleLinesEx(input,2,GOLD);
                DrawGameTextIn(speedrunNameBytes?speedrunName:InputHint("Digite seu nome", "Escolha as letras com o direcional"),
                               (Rectangle){input.x+8,input.y+3,input.width-16,input.height-6},
                               30,speedrunNameBytes?RAYWHITE:LIGHTGRAY,GAME_TEXT_BODY);
                DrawGameTextIn(InputHint("Enter: salvar  |  Backspace: apagar", "[Cruz]: inserir  ·  [Quadrado]: apagar  ·  [Options]: salvar  ·  [Círculo]: sair"),
                               (Rectangle){panel.x+12,panel.y+panel.height*.78f,panel.width-24,panel.height*.12f},
                               22,LIGHTGRAY,GAME_TEXT_BODY);
            EndGameFrame();
            continue;
        }
        if (clearing.necromancerArena && encounter.phase==ENCOUNTER_CLEAR &&
            encounter.presentation.remaining<=0 &&
            (KeyPressed(KEY_ENTER) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN))) {
            screen=0;
            continue;
        }
        if (!resolvingDeath) {
            deathHandled=false;
            revivalPending=false;
        }
        if (resolvingDeath) {
            if (!deathHandled) {
                deathHandled=true;
                devTools.invincible=false;
                enemies.practiceInvincible=false;
                revivalPending=OpenAngelRevival(&encounter,(unsigned)GetRandomValue(1,2147483647),&revivalQuestion);
                if (!encounter.practice &&
                    !SaveMenuCheckpoint(encounter.progress.initialWeapon))
                    TraceLog(LOG_WARNING, "Nao foi possivel encerrar o checkpoint da tentativa");
            }
            bool revivalFailed=false;
            if (revivalPending) {
                BeginGameFrame();
                ClearBackground((Color){16,10,22,255});
                int choice=DrawAngelRevival(&revivalQuestion);
                EndGameFrame();
                if (choice<0) continue;
                revivalPending=false;
                if (AnswerAngelRevival(&encounter,&revivalQuestion,choice,&playerHealth)) {
                    enemies.playerHitCooldown=fmaxf(enemies.playerHitCooldown,1.2f);
                    dodgeProtectionRemaining=dodgeRemaining=0;
                    continue;
                }
                revivalFailed=true;
            }
            encounter.phase=ENCOUNTER_DEFEAT;
            bool restartImmediately=revivalFailed && !coop.active;
            float sw = (float)GetScreenWidth();
            float sh = (float)GetScreenHeight();
            float centerX = sw / 2.0f;
            float centerY = sh / 2.0f;
            float btnGap = 24.0f;
            float btnWidth = fminf(280.0f, (sw - 80.0f - btnGap) / 2.0f);
            float btnHeight = coop.active ? fminf(64,sh*.105f) : 64;
            float btnY = coop.active ? sh*.655f : centerY+38;
            Rectangle retry = {centerX - btnWidth - btnGap * 0.5f, btnY, btnWidth, btnHeight};
            Rectangle backToMenu = {centerX + btnGap * 0.5f, btnY, btnWidth, btnHeight};
            bool hoverRetry = CheckCollisionPointRec(GetMousePosition(), retry);
            bool hoverMenu = CheckCollisionPointRec(GetMousePosition(), backToMenu);
            bool p2Back=coop.active && InputDeviceButton(coop.devices[1],GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,false);
            bool p2Retry=coop.active && InputDeviceButton(coop.devices[1],GAMEPAD_BUTTON_RIGHT_FACE_DOWN,false);
            if (!restartImmediately && (KeyPressed(KEY_ESCAPE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || p2Back ||
                (hoverMenu && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))) {
                ResetMainMenu(&menu);
                screen = 0;
                // Finish the frame before UpdateMenu can see the same click or Escape.
                BeginGameFrame();
                ClearBackground(BLACK);
                DrawMenu(&menu);
                EndGameFrame();
                continue;
            }
            if (restartImmediately || KeyPressed(KEY_ENTER) || KeyPressed(KEY_R) ||
                PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || p2Retry ||
                (hoverRetry && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) {
                devTools.map=CLEARING_MAP;
                devTools.wave=1;
                choosingWeaponAfterDeath=true;
                if (coop.active) weaponSelect.coopPlayer = 1;
                weaponSelect.selected=0;
                openingSeen=true;
                screen=1;
                // Finish the frame so the restart click cannot select a weapon.
                BeginGameFrame();
                ClearBackground(BLACK);
                DrawWeaponSelect(&weaponSelect);
                EndGameFrame();
                continue;
            }
            BeginGameFrame();
            ClearBackground((Color){16,10,22,255});
            if (coop.active) {
                DrawRectangleGradientV(0,0,(int)sw,(int)sh,(Color){35,16,30,255},(Color){12,9,17,255});
                DrawCoopHud(&hud,(HudPlayerState){playerHealth,playerMaxHealth,dodgeCooldown,dodgeRecovery},
                            (HudPlayerState){coop.health,coop.maxHealth,coop.dodgeCooldown,dodgeRecovery},SpeedrunTime());
            }
            Rectangle title = {0,coop.active ? sh*.258f : centerY-190,sw,coop.active ? sh*.15f : 96};
            DrawGameTextIn("Game Over",title,fminf(92,title.height*.96f),
                           (Color){220,45,55,255},GAME_TEXT_TITLE);
            const char *defeatTitle=!coop.active ? "Fim da tentativa" :
                p2Fallen ? "P1 e P2 caíram" : "P1 caiu";
            Rectangle subtitle={0,coop.active ? sh*.435f : centerY-82,sw,coop.active ? sh*.085f : 52};
            DrawGameTextIn(defeatTitle,subtitle,fminf(48,subtitle.height*.93f),
                           (Color){255,119,103,255},GAME_TEXT_TITLE);
            DrawGameTextIn(coop.active ? "A tentativa da dupla terminou." : "Sua tentativa terminou.",
                           (Rectangle){0,coop.active ? sh*.54f : centerY-18,sw,32},
                           22,RAYWHITE,GAME_TEXT_BODY);
            DrawRectangleRec(retry,hoverRetry?MAROON:DARKGRAY);
            DrawRectangleLinesEx(retry,2,GOLD);
            DrawGameTextIn("Reiniciar", (Rectangle){retry.x + 12.0f, retry.y + 8.0f, retry.width - 24.0f, retry.height - 16.0f},
                           32.0f, RAYWHITE, GAME_TEXT_TITLE);
            DrawRectangleRec(backToMenu,hoverMenu?MAROON:DARKGRAY);
            DrawRectangleLinesEx(backToMenu,2,GOLD);
            DrawGameTextIn("Voltar ao Menu", (Rectangle){backToMenu.x + 12.0f, backToMenu.y + 8.0f, backToMenu.width - 24.0f, backToMenu.height - 16.0f},
                           32.0f, RAYWHITE, GAME_TEXT_TITLE);
            DrawGameTextIn(InputHint("Enter ou R: nova tentativa  |  Esc: voltar ao menu", "[Cruz]: nova tentativa  |  [Círculo]: menu"),
                           (Rectangle){0.0f, btnY + btnHeight + 24.0f, sw, 28.0f},
                           18.0f, LIGHTGRAY, GAME_TEXT_BODY);
            EndGameFrame();
            continue;
        }
        /* Ao trocar de janela (Alt+Tab, Cmd+Tab etc.), a partida pausa sozinha. */
        bool lostFocus = screen == 2 && !IsWindowFocused();
        bool p2Pausing = coop.active && InputDeviceButton(coop.devices[1],GAMEPAD_BUTTON_MIDDLE_RIGHT,false);
        if (screen == 2 && coop.active &&
            ((!p1Fallen && !InputDeviceAvailable(coop.devices[0])) ||
             (!p2Fallen && !InputDeviceAvailable(coop.devices[1])))) {
            if (KeyPressed(KEY_ESCAPE)) { screen = 0; continue; }
            BeginGameFrame();
            ClearBackground((Color){20,13,25,255});
            DrawGameTextIn("Controle desconectado",(Rectangle){0,GetScreenHeight()*.38f,GetScreenWidth(),75},
                           43,GOLD,GAME_TEXT_TITLE);
            DrawGameTextIn("Reconecte o controle ou use Esc para sair",(Rectangle){0,GetScreenHeight()*.52f,GetScreenWidth(),54},
                           21,RAYWHITE,GAME_TEXT_BODY);
            EndGameFrame();
            continue;
        }
        if (screen == 3 || KeyPressed(KEY_ESCAPE) ||
            PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) ||
            p2Pausing || lostFocus) {
            if (screen == 3) {
                PauseAction action = UpdatePauseMenu(&menu);
                if (action == PAUSE_RESUME) screen = 2;
                else if (action == PAUSE_MAIN_MENU) screen = 0;
            } else {
                coopPauseOwner = p2Pausing || partnerLeads;
                screen = 3;
                menu.pause.page = PAUSE_OPTIONS;
                menu.pause.selected = 0;
                for (int i = 0; i < 4; i++) menu.pause.buttonFocus[i] = i == 0 ? 1.0f : 0.0f;
            }
            BeginGameFrame();
                ClearBackground(BLACK);
                DrawPauseMenu(&menu);
            EndGameFrame();
            continue;
        }
        Camera2D camera = FitClearing(&clearing);
        bool atmosphereDebug = UpdateAtmosphere(&clearing, camera, fminf(GetFrameTime(),.05f));
        if (!atmosphereDebug && entryFadeRemaining<=0 && !encounter.guardianIntroPending)
            UpdateStagePresentation(&encounter.presentation,fminf(GetFrameTime(),.05f));
        if (!atmosphereDebug && entryFadeRemaining<=0 && encounter.phase==ENCOUNTER_VILLAGE_LETTER_READY &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 cursor=GetScreenToWorld2D(GetMousePosition(),FitClearing(&clearing));
            if (CheckCollisionPointCircle(cursor,enemies.list[0].position,31))
                ReadVillageLetter(&encounter,&enemies,*leaderPosition);
        }
        bool encounterChanged=!atmosphereDebug && entryFadeRemaining<=0 &&
            UpdateEncounter(&encounter,&enemies,&clearing,*leaderPosition,leaderHealth);
        // Exhausting the final seal attempts is a campaign defeat, independent of combat knockouts.
        if (coop.active && encounter.phase==ENCOUNTER_DEFEAT && *leaderHealth<=0) {
            playerHealth=coop.health=0;
            continue;
        }
        if (coop.active && coop.maxHealth!=encounter.progress.maxHealth) {
            if (coop.health>0 && !partnerLeads)
                coop.health+=encounter.progress.maxHealth-coop.maxHealth;
            coop.maxHealth=encounter.progress.maxHealth;
        }
        if (encounterChanged) {
            ResetGun(&gun);
            ResetBible(&bible);
            katanaAttackRemaining=0;
            katanaAttackCooldown=0;
            dodgeProtectionRemaining=dodgeRemaining=0;
        }
        if (encounter.phase==ENCOUNTER_IGRIS_CINEMATIC || encounter.phase==ENCOUNTER_IGRIS_AFTERMATH) {
            bool aftermath=encounter.phase==ENCOUNTER_IGRIS_AFTERMATH;
            StopGameMusic(&menu.audio);
            guardianStory=aftermath ? IGRIS_STORY_AFTERMATH : IGRIS_STORY_INTRO;
            ResetGun(&gun);
            ResetBible(&bible);
            ClearEnemyAttacks(&enemies);
            katanaAttackRemaining=katanaAttackCooldown=dodgeProtectionRemaining=dodgeRemaining=dodgeCooldown=0;
            katanaShockwaveCooldown=0;
            memset(katanaShockwaves,0,sizeof(katanaShockwaves));
            float music=menu.audio.volume[AUDIO_MUSIC]/100.0f;
            float effects=menu.audio.volume[AUDIO_EFFECTS]/100.0f;
            bool loaded=aftermath ? InitIgrisAftermath(&guardianIntro,music,effects)
                                  : InitIgrisCutscene(&guardianIntro,music,effects);
            if (loaded) screen=GUARDIAN_SCREEN;
            else if (aftermath) {
                CompleteIgrisAftermath(&encounter,&enemies,&clearing,leaderPosition,*leaderHealth);
                entryFadeRemaining=entryFadeDuration;
            }
            else CompleteIgrisIntro(&encounter,&enemies);
            BeginGameFrame();
            ClearBackground(BLACK);
            if (screen==GUARDIAN_SCREEN) DrawGuardianCutscene(&guardianIntro);
            EndGameFrame();
            continue;
        }
        if (encounter.phase==ENCOUNTER_ANGEL_CINEMATIC) {
            StopGameMusic(&menu.audio);
            guardianStory=ANGEL_STORY;
            if (InitAngelCutscene(&guardianIntro,menu.audio.volume[AUDIO_MUSIC]/100.0f,
                                  menu.audio.volume[AUDIO_EFFECTS]/100.0f))
                screen=GUARDIAN_SCREEN;
            else CompleteAngelCinematic(&encounter,*leaderHealth);
            BeginGameFrame();
            ClearBackground(BLACK);
            if (screen==GUARDIAN_SCREEN) DrawGuardianCutscene(&guardianIntro);
            EndGameFrame();
            continue;
        }
        if (encounter.phase==ENCOUNTER_VILLAGE_CINEMATIC) {
            if (!GameMusicPlaying(&menu.audio)) {
                guardianStory=VILLAGE_STORY_AFTERMATH;
                ResetGun(&gun);
                ResetBible(&bible);
                katanaAttackRemaining=katanaAttackCooldown=dodgeProtectionRemaining=dodgeRemaining=dodgeCooldown=0;
                memset(katanaShockwaves,0,sizeof(katanaShockwaves));
                if (InitVillageCutscene(&guardianIntro,menu.audio.volume[AUDIO_MUSIC]/100.0f,
                                         menu.audio.volume[AUDIO_EFFECTS]/100.0f))
                    screen=GUARDIAN_SCREEN;
                else CompleteVillageCinematic(&encounter);
            }
            BeginGameFrame();
            ClearBackground(BLACK);
            if (screen==GUARDIAN_SCREEN) DrawGuardianCutscene(&guardianIntro);
            EndGameFrame();
            continue;
        }
        if (GuardianLiberationPending(&encounter) || GuardianPassagePending(&encounter)) {
            bool passage=GuardianPassagePending(&encounter);
            guardianStory=passage ? GUARDIAN_STORY_PASSAGE : GUARDIAN_STORY_LIBERATION;
            ResetGun(&gun);
            ResetBible(&bible);
            ClearEnemyAttacks(&enemies);
            katanaAttackRemaining=katanaAttackCooldown=dodgeProtectionRemaining=dodgeRemaining=dodgeCooldown=0;
            memset(katanaShockwaves,0,sizeof(katanaShockwaves));
            StopGameMusic(&menu.audio);
            if (InitGuardianAftermath(&guardianIntro,passage,menu.audio.volume[AUDIO_MUSIC]/100.0f,
                                      menu.audio.volume[AUDIO_EFFECTS]/100.0f)) {
                screen=GUARDIAN_SCREEN;
                BeginGameFrame();
                    ClearBackground(BLACK);
                    DrawGuardianCutscene(&guardianIntro);
                EndGameFrame();
                continue;
            }
            TraceLog(LOG_WARNING,"Cutscene pos-Guardiao indisponivel. Aplicando o estado final.");
            if (passage) CompleteGuardianPassage(&encounter,&enemies,&clearing,leaderPosition,*leaderHealth);
            else {
                CompleteGuardianLiberation(&encounter);
                FindFreeMapPosition(&clearing,clearing.pedestal,leaderPosition);
            }
            entryFadeRemaining=entryFadeDuration;
            continue;
        }
        if (encounter.guardianIntroPending && (clearing.village ||
            clearing.chapel || clearing.basement || clearing.invertedChapel)) {
            encounter.guardianIntroPending = false;
        }
        if (encounter.guardianIntroPending) {
            guardianStory=GUARDIAN_STORY_INTRO;
            ResetGun(&gun);
            ResetBible(&bible);
            ClearEnemyAttacks(&enemies);
            katanaAttackRemaining=katanaAttackCooldown=dodgeProtectionRemaining=dodgeRemaining=dodgeCooldown=0;
            if ((clearing.cemetery || clearing.boneland) && GameMusicPlaying(&menu.audio)) {
                BeginGameFrame();
                ClearBackground(BLACK);
                EndGameFrame();
                continue;
            }
            float musicVolume=menu.audio.volume[AUDIO_MUSIC]/100.0f;
            float effectsVolume=menu.audio.volume[AUDIO_EFFECTS]/100.0f;
            bool loaded=clearing.cemetery
                ? InitCoveiroCutscene(&guardianIntro,musicVolume,effectsVolume)
                : clearing.boneland ? InitBonelandCutscene(&guardianIntro,musicVolume,effectsVolume)
                : InitGuardianCutscene(&guardianIntro,musicVolume,effectsVolume);
            if (loaded) {
                StopGameMusic(&menu.audio);
                screen=GUARDIAN_SCREEN;
                BeginGameFrame();
                    ClearBackground(BLACK);
                    DrawGuardianCutscene(&guardianIntro);
                EndGameFrame();
                continue;
            }
            TraceLog(LOG_WARNING,"Cutscene do Guardiao indisponivel. Usando a apresentacao do chefe.");
            CompleteGuardianIntro(&encounter,false);
        }
        currentWeapon=encounter.progress.weapon;
        playerMaxHealth=encounter.progress.maxHealth;
        playerSpeed=encounter.progress.speed;
        float deltaTime = EncounterPaused(&encounter) || encounterChanged ? 0 : GetFrameTime();
        if (deltaTime > 0.05f) deltaTime = 0.05f;
        bool entering = entryFadeRemaining > 0.0f || EncounterPaused(&encounter) || encounterChanged;
        if (entering) entryFadeRemaining = fmaxf(0.0f, entryFadeRemaining - fminf(GetFrameTime(),.05f));
        if (atmosphereDebug) {
            entering = true;
            deltaTime = 0;
        }
        if (!entering && KeyPressed(KEY_F3)) showCollisionGuide = !showCollisionGuide;
        if (!entering && KeyPressed(KEY_F6)) showSpriteDebug = !showSpriteDebug;
        if (clearing.templarField)
            clearing.exitLocked = encounter.progress.stage != CLEARING_COMPLETE_STAGE;
        bool altarOpen = ClearingAltarOpen(&encounter, &clearing);
        bool interactPressed = KeyPressed(KEY_E) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
        encounter.progress.health=*leaderHealth;
        if (!entering && *leaderHealth>0 && BeginGuardianPassage(&encounter,&clearing,*leaderPosition,interactPressed)) {
            PlaySfx(SFX_DOOR);
            continue;
        }
        bool toBoneland = CanEnterBoneland(&encounter,&clearing,*leaderPosition);
        bool toTemplarField = CanEnterTemplarField(&encounter, &clearing, *leaderPosition);
        bool toNecromancer = CanEnterNecromancer(&clearing,*leaderPosition);
        if (!entering && *leaderHealth > 0 &&
            (toNecromancer || toTemplarField || toBoneland || CanEnterVillage(&encounter, &clearing, *leaderPosition, interactPressed) ||
             CanEnterChapel(&encounter, &clearing, *leaderPosition, interactPressed) ||
             CanEnterBasement(&encounter, &clearing, *leaderPosition, interactPressed) ||
             CanEnterInvertedChapel(&encounter, &clearing, *leaderPosition))) {
            bool toInverted = clearing.basement;
            bool toBasement = clearing.chapel;
            bool toChapel = clearing.village;
            bool toVillage = clearing.cemetery;
            Clearing next = {0};
            int nextMap = toNecromancer ? NECROMANCER_MAP : toTemplarField ? TEMPLAR_FIELD_MAP : toBoneland ? BONELAND_MAP
                : toInverted ? 5 : toBasement ? 4 : toChapel ? 3 : toVillage ? 2 : 1;
            if (InitCampaignMap(&next, nextMap)) {
                PlaySfx(SFX_DOOR);
                UnloadClearing(&clearing);
                clearing = next;
                *leaderPosition = clearing.spawn;
                RunProgress nextProgress=encounter.progress;
                nextProgress.map = nextMap;
                nextProgress.stage = (toNecromancer || toTemplarField || toInverted ||
                                      toBasement || toChapel || toVillage) ? CLEARING_BOSS_STAGE : 1;
                if (toInverted || toBasement || toChapel || toVillage) nextProgress.guardianIntroSeen = true;
                if (toBoneland) nextProgress.guardianIntroSeen = false;
                nextProgress.bossPower=1;
                nextProgress.health=*leaderHealth;
                bool practice=encounter.practice;
                BeginEncounter(&encounter,&enemies,&clearing,nextProgress,*leaderPosition);
                encounter.practice=practice;
                if (!practice) SaveClearingCheckpoint(&nextProgress);
                ResetGun(&gun);
                ResetBible(&bible);
                dodgeProtectionRemaining = dodgeRemaining = katanaAttackRemaining = 0;
                katanaShockwaveCooldown = 0.0f;
                memset(katanaShockwaves, 0, sizeof(katanaShockwaves));
                entryFadeRemaining = entryFadeDuration;
                if (toTemplarField && InitBonelandAftermath(&guardianIntro,
                        menu.audio.volume[AUDIO_MUSIC]/100.0f,
                        menu.audio.volume[AUDIO_EFFECTS]/100.0f)) {
                    guardianStory=BONELAND_STORY_AFTERMATH;
                    screen=GUARDIAN_SCREEN;
                }
                continue;
            }
        }
        enemies.playerHitFlashTime = fmaxf(0, enemies.playerHitFlashTime - fminf(GetFrameTime(), .05f));
        if (!entering && playerHealth>0 && KeyPressed(KEY_F4)) {
            ApplyPlayerHealthLoss(&enemies, &playerHealth, playerHealth>5 ? playerHealth-5 : 0, player);
            if (playerHealth==0) continue;
        }
        if (!entering && playerHealth>0 && KeyPressed(KEY_F5)) {
            playerHealth += 5;
            if (playerHealth > playerMaxHealth) playerHealth = playerMaxHealth;
        }
        int weaponLevel = (currentWeapon >= 0 && currentWeapon < 3)
            ? encounter.progress.weaponLevel[currentWeapon] : 0;
        float damageMultiplier = EncounterDamage(&encounter);
        int baseDamage = currentWeapon == WEAPON_BIBLE ? BibleContactDamage() : WeaponBaseDamage(currentWeapon);
        int weaponDamage = (int)ceilf(baseDamage*damageMultiplier);
        float katanaAttackRange = (currentWeapon == WEAPON_KATANA && weaponLevel >= 1)
            ? KATANA_L1_RANGE : KATANA_BASE_RANGE;
        float katanaAttackRecovery = (currentWeapon == WEAPON_KATANA && weaponLevel >= 1)
            ? KATANA_L1_RECOVERY : KATANA_BASE_RECOVERY;
        float katanaArcDot = (currentWeapon == WEAPON_KATANA && weaponLevel >= 3)
            ? KATANA_L3_ARC_DOT : KATANA_BASE_ARC_DOT;

        if (dodgeCooldown > 0.0f) {
            dodgeCooldown -= deltaTime;
            if (dodgeCooldown <= 0.0f) PlaySfx(SFX_DASH_READY);
        }
        if (katanaAttackCooldown > 0.0f) katanaAttackCooldown -= deltaTime;
        if (katanaShockwaveCooldown > 0.0f) katanaShockwaveCooldown -= deltaTime;
        if (katanaAttackRemaining > 0.0f) {
            float before=katanaAttackRemaining;
            katanaAttackRemaining = fmaxf(0.0f, katanaAttackRemaining - deltaTime);
            if (before>katanaAttackDuration*.5f && katanaAttackRemaining<=katanaAttackDuration*.5f) {
                Vector2 tip=Vector2Add(player,Vector2Scale(katanaAttackDirection,katanaAttackRange));
                if (!MapHasClearPath(&clearing,player,tip)) EmitSfx(SFX_WALL,tip,.85f,1.16f);
            }
        }
        for (int s = 0; s < KATANA_MAX_SHOCKWAVES; s++) {
            if (katanaShockwaves[s].life <= 0.0f) continue;
            if (!entering) {
                katanaShockwaves[s].position = Vector2Add(
                    katanaShockwaves[s].position,
                    Vector2Scale(katanaShockwaves[s].direction, KATANA_SHOCKWAVE_SPEED * deltaTime));
                katanaShockwaves[s].life = fmaxf(0.0f, katanaShockwaves[s].life - deltaTime);
                if (IsClearingBlocked(&clearing, katanaShockwaves[s].position)) {
                    EmitSfx(SFX_WALL,katanaShockwaves[s].position,.7f,.83f);
                    katanaShockwaves[s].life = 0.0f;
                }
            }
        }
        bool grabbed = IgrisHoldingPlayer(&enemies) && (!coop.active || !coop.targetTwo);
        bool desktopP1 = playerHealth>0 && (!coop.active || coopDevice == INPUT_DESKTOP);
        Vector2 padMove = {0}, padAim = {0};
        bool padAttack = false, padDash = false, gunTriggerHeld = false;
        if (!entering && !grabbed && playerHealth>0) {
            padMove = PadMovement();
            if (!UsingArcade()) padAim = PadStick(GAMEPAD_AXIS_RIGHT_X, GAMEPAD_AXIS_RIGHT_Y);
            padAttack = PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
                        PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_2) ||
                        PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
            gunTriggerHeld = currentWeapon == WEAPON_GUN && PadDown(GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
            padDash = PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1) ||
                      PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_2) ||
                      PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        }
        bool mouseAttack = desktopP1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        bool attackPressed = mouseAttack || padAttack;
        gamepadAiming = !mouseAttack && (gamepadAiming || padAttack || gunTriggerHeld);
        if (Vector2LengthSqr(padAim) > 0.0f)
            gamepadAimDirection = Vector2Normalize(padAim);
        else if (Vector2LengthSqr(padMove) > 0.0f)
            gamepadAimDirection = Vector2Normalize(padMove);
        Vector2 combatAim = Vector2LengthSqr(gamepadAimDirection) > 0.0f
            ? gamepadAimDirection : FacingVector(facing);

        bool dodgePressed = !entering && !grabbed && ((desktopP1 && (KeyPressed(KEY_SPACE) ||
                            IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) || padDash);
        bool bibleActivationStarted = false;
        if (playerHealth>0 && currentWeapon == WEAPON_BIBLE) {
            float previousActivation = bible.activationRemaining;
            UpdateBible(&bible, entering ? 0.0f : deltaTime,
                        !entering && !grabbed && dodgeRemaining <= 0.0f && !dodgePressed &&
                        attackPressed,
                        weaponLevel, !entering && EnemiesRemaining(&enemies) > 0, player);
            bibleActivationStarted = previousActivation <= 0.0f &&
                                     bible.activationRemaining > 0.0f;
        }

        Vector2 direction = {
            entering || grabbed || !desktopP1 ? 0.0f : (float)(KeyDown(KEY_D) || KeyDown(KEY_RIGHT)) -
                                         (float)(KeyDown(KEY_A) || KeyDown(KEY_LEFT)),
            entering || grabbed || !desktopP1 ? 0.0f : (float)(KeyDown(KEY_S) || KeyDown(KEY_DOWN)) -
                                         (float)(KeyDown(KEY_W) || KeyDown(KEY_UP))
        };
        if (Vector2LengthSqr(direction) > 0.0f)
            direction = Vector2Normalize(direction);
        else
            direction = padMove;
        if (!entering && !grabbed && currentWeapon == WEAPON_KATANA &&
            attackPressed &&
            katanaAttackCooldown <= 0.0f && dodgeRemaining <= 0.0f) {
            Vector2 cursor = GetScreenToWorld2D(GetMousePosition(), camera);
            Vector2 aim = Vector2Subtract(cursor, (Vector2){player.x, player.y - 35.0f});
            katanaAttackDirection = gamepadAiming ? combatAim : Vector2LengthSqr(aim) > 0.0001f
                ? Vector2Normalize(aim) : FacingVector(facing);
            katanaAttackFacing = fabsf(katanaAttackDirection.x) >= fabsf(katanaAttackDirection.y)
                ? (katanaAttackDirection.x < 0.0f ? 2 : 3)
                : (katanaAttackDirection.y < 0.0f ? 1 : 0);
            katanaAttackId++;
            katanaDashReducedThisSwing = false;
            PlaySfx(SFX_KATANA);
            katanaAttackRemaining = katanaAttackDuration;
            katanaAttackCooldown = katanaAttackRecovery;
            if (weaponLevel >= 4 && katanaShockwaveCooldown <= 0.0f) {
                PlaySfx(SFX_KATANA_WAVE);
                static const float fanAnglesDeg[3] = {-KATANA_L5_FAN_ANGLE_DEG, 0.0f, KATANA_L5_FAN_ANGLE_DEG};
                int waveCount = weaponLevel >= 5 ? 3 : 1;
                for (int w = 0; w < waveCount; w++) {
                    float rad = (waveCount == 3 ? fanAnglesDeg[w] : 0.0f) * DEG2RAD;
                    Vector2 waveDir = RotateVector2(katanaAttackDirection, rad);
                    for (int s = 0; s < KATANA_MAX_SHOCKWAVES; s++) {
                        if (katanaShockwaves[s].life <= 0.0f) {
                            katanaShockwaves[s] = (KatanaShockwave){
                                .position = Vector2Add((Vector2){player.x, player.y - 35.0f},
                                                       Vector2Scale(waveDir, 28.0f)),
                                .direction = waveDir,
                                .life = KATANA_SHOCKWAVE_LIFE
                            };
                            break;
                        }
                    }
                }
                katanaShockwaveCooldown = weaponLevel >= 5
                    ? KATANA_L5_SHOCKWAVE_COOLDOWN : KATANA_SHOCKWAVE_COOLDOWN;
            }
        }
        if (dodgePressed && dodgeRemaining <= 0.0f && dodgeCooldown <= 0.0f) {
            katanaAttackRemaining = 0.0f;
            if (Vector2LengthSqr(direction) > 0.0f) {
                dodgeDirection = Vector2Normalize(direction);
                dodgeFacing = PlayerInputFacing(direction,facing);
            } else {
                dodgeFacing = facing;
                dodgeDirection = FacingVector(facing);
            }
            facing = dodgeFacing;
            PlaySfx(SFX_DASH);
            dodgeRemaining = PLAYER_DODGE_DURATION;
            dodgeProtectionRemaining = PLAYER_DODGE_PROTECTION_AFTER;
            dodgeCooldown = dodgeRecovery;
            walk.stride = 0.0f;
        }

        walking = false;
        Vector2 previous = player;
        bool dodging = playerHealth>0 && dodgeRemaining>0;
        float dodgePose = 0;
        float dodgeMovementTime = 0.0f;
        if (dodging) {
            dodgeMovementTime = fminf(deltaTime, dodgeRemaining);
            MoveNecromancerPlayer(&enemies, &clearing, &player,
                                  Vector2Scale(dodgeDirection, PLAYER_DODGE_SPEED * dodgeMovementTime));
            dodgeRemaining -= dodgeMovementTime;
            dodgePose = PlayerDodgePose(dodgeRemaining,PLAYER_DODGE_DURATION,dodgeFacing);
            if (Vector2DistanceSqr(previous, player) < 0.01f) dodgeRemaining = 0.0f;
        } else if (Vector2LengthSqr(direction) > 0.0f) {
            MoveNecromancerPlayer(&enemies, &clearing, &player,
                                  Vector2Scale(direction, playerSpeed * deltaTime));
        }
        bool dodgeProtected = UpdatePlayerDodgeProtection(&dodgeProtectionRemaining,dodging,deltaTime,dodgeMovementTime);
        Vector2 traveled = Vector2Subtract(player, previous);
        if (dodging) facing = dodgeFacing;
        walking = UpdatePlayerWalk(&walk,&facing,direction,traveled,dodging || entering,deltaTime);
        if (playerHealth>0 && currentWeapon == WEAPON_GUN) {
            Vector2 origin = {player.x, player.y - 35.0f};
            bool gunTrigger = !entering && !grabbed && !dodging && (attackPressed || gunTriggerHeld);
            Vector2 gunDirection = combatAim;
            if (gunTrigger && gamepadAiming && gun.shotCooldown <= deltaTime) {
                float assistAngle = 26.0f;
                if (UsingArcade()) assistAngle = 34.0f;
                else if (Vector2LengthSqr(padAim) > 0.0f) assistAngle = 16.0f;
                gunDirection = GunAssistedDirection(&clearing, &enemies, origin, combatAim, assistAngle);
            }
            Vector2 aimWorld = gamepadAiming
                ? Vector2Add(origin, Vector2Scale(gunDirection, 100.0f))
                : GetScreenToWorld2D(GetMousePosition(), camera);
            Vector2 aimDelta = Vector2Subtract(aimWorld, origin);
            if (!entering && !dodging) {
                if (Vector2LengthSqr(aimDelta) > 4.0f)
                    gunAimFacing = PlayerWalkFacing(aimDelta, gunAimFacing);
                if (walking)
                    gunWalkPose = GunAdvanceWalkPose(gunWalkPose, traveled, FacingVector(gunAimFacing));
                else
                    facing = gunAimFacing;
            }
            float previousPose = gun.poseRemaining;
            UpdateGun(&gun, &clearing, player, aimWorld,
                      entering ? 0.0f : deltaTime,
                      gunTrigger,
                      weaponLevel);
            if (gun.poseRemaining > previousPose) gunAttackFacing = gunAimFacing;
        }
        if (bibleActivationStarted) {
            PlaySfx(SFX_BIBLE);
            bibleAttackFacing = facing;
        }
        if (!entering) {
            Vector2 playerCenter = {player.x, player.y-35.0f};
            if (playerHealth>0 && currentWeapon == WEAPON_BIBLE) {
                for (int p = 0; p < ENEMY_PROJECTILE_COUNT; p++) {
                    if (enemies.projectiles[p].remaining > 0.0f &&
                        BibleBlocksCircle(&bible, player, enemies.projectiles[p].position, 6.0f)) {
                        EmitSfx(SFX_BIBLE_BLOCK,enemies.projectiles[p].position,1,1);
                        enemies.projectiles[p].remaining = 0.0f;
                    }
                }
            }
            for (int i=0; i<ENEMY_COUNT; i++) {
                Enemy *enemy = &enemies.list[i];
                enemy->damageFlashTime = fmaxf(0, enemy->damageFlashTime - deltaTime);
                enemy->damageLabelTime = fmaxf(0, enemy->damageLabelTime - deltaTime);
                if (playerHealth<=0 || !EnemyCanBeHit(enemy)) continue;
                int healthBefore = enemy->health;
                Vector2 center = EnemyCenter(enemy);
                if (currentWeapon == WEAPON_GUN) {
                    int damage = GunHitEnemyCircle(&gun, i, center, EnemyHurtRadius(enemy));
                    if (damage) DamageEnemyFrom(enemy, (int)ceilf(damage*damageMultiplier), player);
                } else if (currentWeapon == WEAPON_BIBLE) {
                    if (enemy->bibleHitCooldown <= 0.0f &&
                        BibleTouchesCircle(&bible, player, center, EnemyHurtRadius(enemy)) &&
                        MapHasClearPath(&clearing,player,enemy->position)) {
                        DamageEnemyFrom(enemy, weaponDamage, player);
                        if (weaponLevel >= 1)
                            KnockbackEnemy(enemy, &clearing, player, BIBLE_L1_KNOCKBACK);
                        enemy->bibleHitCooldown = BIBLE_HIT_COOLDOWN;
                    }
                    if (weaponLevel >= 5 && BibleHolyWaterHits(&bible, enemy->position, EnemyHurtRadius(enemy))) {
                        DamageEnemy(enemy, (int)ceilf(BIBLE_POOL_DAMAGE * damageMultiplier));
                    }
                } else if (currentWeapon == WEAPON_KATANA) {
                    if (katanaAttackRemaining > 0.0f &&
                        katanaAttackRemaining <= katanaAttackDuration*0.5f &&
                        enemy->lastKatanaSwing != katanaAttackId) {
                        Vector2 delta = Vector2Subtract(center, playerCenter);
                        float distance = Vector2Length(delta);
                        if (distance < katanaAttackRange+EnemyHurtRadius(enemy) && distance > 0.0f &&
                            Vector2DotProduct(delta, katanaAttackDirection) >= katanaArcDot*distance &&
                            MapHasClearPath(&clearing,player,enemy->position)) {
                            DamageEnemyFrom(enemy, weaponDamage, player);
                            enemy->lastKatanaSwing = katanaAttackId;
                            if (weaponLevel >= 2 && !katanaDashReducedThisSwing) {
                                float before=dodgeCooldown;
                                dodgeCooldown = fmaxf(0.0f, dodgeCooldown - KATANA_L2_DODGE_REDUCTION);
                                if (before>0 && dodgeCooldown<=0) PlaySfx(SFX_DASH_READY);
                                katanaDashReducedThisSwing = true;
                            }
                            if (weaponLevel >= 3) {
                                KnockbackEnemy(enemy, &clearing, player, KATANA_L3_KNOCKBACK);
                            }
                        }
                    }
                    for (int s = 0; s < KATANA_MAX_SHOCKWAVES; s++) {
                        KatanaShockwave *wave = &katanaShockwaves[s];
                        if (wave->life <= 0.0f || wave->hitEnemies[i]) continue;
                        float limit = KATANA_SHOCKWAVE_RADIUS + EnemyHurtRadius(enemy);
                        if (Vector2DistanceSqr(wave->position, center) <= limit * limit) {
                            DamageEnemyFrom(enemy, (int)ceilf(KATANA_SHOCKWAVE_DAMAGE * damageMultiplier), Vector2Subtract(wave->position, Vector2Scale(wave->direction, 100)));
                            wave->hitEnemies[i] = true;
                        }
                    }
                }
                if (enemy->health < healthBefore) {
                    if (enemy->damageLabelTime < .20f) enemy->displayedDamage = 0;
                    enemy->displayedDamage += healthBefore - enemy->health;
                    enemy->damageLabelTime = .75f;
                    enemy->damageFlashTime = .14f;
                    GameSfx hit=currentWeapon==WEAPON_GUN ? SFX_GUN_HIT :
                        currentWeapon==WEAPON_BIBLE ? SFX_BIBLE_HIT : SFX_KATANA_HIT;
                    EmitSfx(hit,enemy->position,1,1);
                }
                if (enemies.village && enemy->type == ENEMY_BOSS &&
                    healthBefore > 0 && enemy->health <= 0) {
                    enemies.villageBossDeathWeapon = currentWeapon;
                }
            }
            if (coop.active) {
                UpdateCoopPlayer(&coop,&clearing,&enemies,camera,deltaTime,playerSpeed,dodgeRecovery,
                                 weaponLevel,EncounterWeaponDamage(&encounter,coop.weapons[1],weaponLevel));
            }
            if (BeginIgrisAftermath(&encounter,&enemies,*leaderHealth)) continue;
            int remainingVillagers=enemies.villageSpawnRemaining;
            bool villageHorde=clearing.village && encounter.villageHordeStarted;
            bool initialEmergence=villageHorde && enemies.list[0].state==ENEMY_SPAWNING &&
                enemies.list[0].stateTime==0 && remainingVillagers==VILLAGE_HORDE_REINFORCEMENTS;
            enemies.practiceInvincible = encounter.practice && devTools.invincible;
            coop.targetTwo = coop.active && coop.health>0 && (playerHealth<=0 || CoopTargetsSecond(&coop,&enemies,player));
            if (coop.targetTwo) {
                float p1Cooldown = enemies.playerHitCooldown;
                float p1Flash = enemies.playerHitFlashTime;
                Vector2 p1Source = enemies.playerHitSource;
                enemies.playerHitCooldown = coop.hitCooldown;
                enemies.playerHitFlashTime = coop.hitFlash;
                enemies.playerHitSource = coop.hitSource;
                UpdateEnemies(&enemies,&clearing,coop.position,deltaTime,
                              coop.dodgeProtected || enemies.practiceInvincible,&coop.health,coop.maxHealth);
                coop.hitCooldown = enemies.playerHitCooldown;
                coop.hitFlash = enemies.playerHitFlashTime;
                coop.hitSource = enemies.playerHitSource;
                enemies.playerHitCooldown = fmaxf(0,p1Cooldown-deltaTime);
                enemies.playerHitFlashTime = p1Flash;
                enemies.playerHitSource = p1Source;
                if (coop.health > 0) ApplyIgrisGrab(&enemies,&clearing,&coop.position,deltaTime);
            } else {
                coop.hitCooldown = fmaxf(0,coop.hitCooldown-deltaTime);
                UpdateEnemies(&enemies, &clearing, player, deltaTime,
                              dodgeProtected || enemies.practiceInvincible,&playerHealth,playerMaxHealth);
                if (playerHealth > 0) ApplyIgrisGrab(&enemies,&clearing,&player,deltaTime);
            }
            if (playerHealth > 0) ApplyNecromancerPull(&enemies,&clearing,&player);
            if (coop.active && coop.health > 0) ApplyNecromancerPull(&enemies,&clearing,&coop.position);
            if (villageHorde && (initialEmergence || enemies.villageSpawnRemaining<remainingVillagers))
                PlayVillageEmergence(&menu.audio,initialEmergence);
        }
        bool showMapGuide=*leaderHealth>0 && !entering &&
            UpdateEncounterGuide(&encounter,&clearing,&enemies,deltaTime);
        int frame = walking ? 1 + (int)(walk.stride*7)%4 : 0;
        bool attacking = !dodging && currentWeapon == WEAPON_KATANA && katanaAttackRemaining > 0;
        PlayerVisualState playerVisual = {
            .feet=player,.weapon=currentWeapon,.facing=facing,.walkFacing=walk.facing,
            .attackFacing=currentWeapon == WEAPON_KATANA ? katanaAttackFacing :
                currentWeapon == WEAPON_GUN ? gunAttackFacing : bibleAttackFacing,
            .gunAimFacing=gunAimFacing,.katanaAttackId=katanaAttackId,
            .stride=walk.stride,.lean=walk.lean,.gunStride=gunWalkPose,
            .idlePhase=coop.active ? (float)fmod(GetTime()/2,1) : (float)fmod(GetTime()*6,4),
            .dashPose=dodgePose,.katanaRemaining=katanaAttackRemaining,.katanaDuration=katanaAttackDuration,
            .walking=walking,.dodging=dodging,.gunFiring=(coop.active || !walking) && gun.poseRemaining > 0,
            .sharedLocomotion=coop.active
        };
        PlayerPose body = SelectPlayerPose(&playerArt,&playerVisual,&gun,&bible);
        const bool playerSilhouette = MapHasPlayerSilhouette(&clearing);
        float dodgeLift = dodging ? PlayerDodgeLift(dodgeRemaining,PLAYER_DODGE_DURATION) : 0;
        SceneLights scene = {0};
        const bool dynamicLighting = GetVideoSettings()->dynamicLighting;
        const bool remastered = MapHasAtmosphere(&clearing);
        SetAtmosphereLighting(dynamicLighting);
        if (dynamicLighting) {
            CollectAtmosphereSurfaces(&clearing, &scene);
            if (playerSilhouette && playerHealth>0) {
                Vector2 center = {player.x,player.y-35.0f};
                if (currentWeapon == WEAPON_GUN) {
                    float flash = gun.flashRemaining / GUN_FLASH_DURATION;
                    AddSceneLight(&scene,gun.flashPosition,195,.62f*flash,(Vector3){1,.78f,.43f});
                } else if (currentWeapon == WEAPON_KATANA && katanaAttackRemaining <= katanaAttackDuration*.5f) {
                    float swing = katanaAttackRemaining / (katanaAttackDuration*.5f);
                    Vector2 blade = Vector2Add(center,Vector2Scale(katanaAttackDirection,64));
                    AddSceneLight(&scene,blade,166,.39f*swing,(Vector3){1,.34f,.25f});
                } else if (currentWeapon == WEAPON_BIBLE) {
                    float cast = bible.activationRemaining / BIBLE_ACTIVATION_DURATION;
                    AddSceneLight(&scene,center,190,.56f*sinf(cast*PI),(Vector3){1,.91f,.59f});
                }
            }
            /* Leave room for the current attack, then keep the main lights of the map. */
            CollectMapLights(&clearing, altarOpen, (float)GetTime(), &scene);
            if (coop.active && coop.health > 0) {
                Vector2 center = {coop.position.x,coop.position.y-35};
                if (coop.weapons[1] == WEAPON_GUN)
                    AddSceneLight(&scene,coop.gun.flashPosition,195,.62f*coop.gun.flashRemaining/GUN_FLASH_DURATION,(Vector3){1,.78f,.43f});
                if (coop.weapons[1] == WEAPON_BIBLE)
                    AddSceneLight(&scene,center,190,.56f*sinf(PI*coop.bible.activationRemaining/BIBLE_ACTIVATION_DURATION),(Vector3){1,.91f,.59f});
                if (coop.weapons[1] == WEAPON_KATANA && coop.swing <= .21f)
                    AddSceneLight(&scene,Vector2Add(center,Vector2Scale(coop.swingAim,64)),166,.39f*coop.swing/.21f,(Vector3){.4f,.85f,1});
            }
            if (remastered) scene.ambient = (Vector2){0};
            CollectEnemyLights(&enemies, &scene);
        }
        const bool firstVisible = playerHealth>0;
        const bool secondVisible = coop.active && coop.health>0;
        const bool sortBonelandLayers = clearing.boneland && enemies.boneland;
        float backActorY = leaderPosition->y;
        float frontActorY = backActorY;
        if (firstVisible && secondVisible) {
            backActorY = fminf(player.y,coop.position.y);
            frontActorY = fmaxf(player.y,coop.position.y);
        }
        if (dynamicLighting || remastered) {
            if (secondVisible && !playerSilhouette)
                AddPlayerShadowCaster(&scene,coop.position,CoopDodgeLift(&coop));
            CollectActorShadows(&enemies,player,dodgeLift,firstVisible && !playerSilhouette,&scene);
        }
        BeginWorldFrame();
            ClearBackground(BLACK);
            BeginMode2D(camera);
                DrawAtmosphereBackground(&clearing, enemies.list[0].necromancerForm);
                DrawAtmosphereBelow(&clearing);
                if (!remastered) DrawWorldContactShadows(camera, &scene);
                if (clearing.templarField && clearing.exitLocked) {
                    Vector2 left = {clearing.exit.x, clearing.exit.y + clearing.exit.height};
                    Vector2 right = {left.x + clearing.exit.width, left.y};
                    DrawLineEx(left, right, 7, Fade(MAROON, .85f));
                    DrawLineEx(left, right, 2, Fade(ORANGE, .8f));
                }
                if (altarOpen) DrawClearingAltarGlow(&clearing, (float)GetTime());
                if (clearing.chapel && encounter.chapelAltarDone) {
                    float w = (float)clearing.background.width, h = (float)clearing.background.height;
                    Vector2 door = {w * 0.225f, h * 0.27f};
                    float pulse = 0.78f + 0.22f * sinf((float)GetTime() * 4.0f);
                    DrawCircleV(door, 34.0f * pulse, Fade(GOLD, 0.22f));
                    DrawCircleLines((int)door.x, (int)door.y, 32.0f * pulse, Fade(GOLD, 0.80f));
                }
                if (clearing.basement) {
                    float w = (float)clearing.background.width, h = (float)clearing.background.height;
                    Vector2 sealCenter = {w * 0.50f, h * 0.56f};
                    float pulse = 0.75f + 0.25f * sinf((float)GetTime() * 3.5f);
                    static const float pPos[4][2] = {
                        {0.218f, 0.395f}, {0.782f, 0.395f}, {0.218f, 0.795f}, {0.782f, 0.795f}
                    };
                    static const float angles[4][2] = {
                        {180.0f, 270.0f}, {270.0f, 360.0f}, {90.0f, 180.0f}, {0.0f, 90.0f}
                    };
                    for (int i = 0; i < 4; i++) {
                        if (!encounter.basementSolved[i]) continue;
                        Vector2 p = {w * pPos[i][0], h * pPos[i][1]};
                        DrawCircleV((Vector2){p.x, p.y - 36.0f}, 18.0f * pulse, Fade(GOLD, 0.40f));
                        DrawLineEx(p, sealCenter, 5.0f, Fade(GOLD, 0.45f * pulse));
                        DrawCircleSector(sealCenter, 195.0f, angles[i][0], angles[i][1], 18, Fade(GOLD, 0.24f * pulse));
                        DrawCircleSectorLines(sealCenter, 195.0f, angles[i][0], angles[i][1], 18, Fade(GOLD, 0.80f));
                    }
                    if (encounter.basementComplete) {
                        Vector2 stairs = {w * 0.50f, h * 0.225f};
                        DrawCircleV(stairs, 36.0f * pulse, Fade((Color){175, 45, 75, 255}, 0.28f));
                        DrawCircleLines((int)stairs.x, (int)stairs.y, 34.0f * pulse, Fade(GOLD, 0.85f));
                    }
                }
                if (remastered) for (int i = 0; i < scene.casterCount; i++) {
                    const SceneCaster *caster = &scene.casters[i];
                    if (caster->kind != SCENE_PROP)
                        DrawAtmosphereShadow(&clearing, caster->feet, caster->halfWidth);
                }
                if (playerSilhouette) {
                    if (firstVisible) DrawPlayerPoseShadow(&clearing,&playerArt,&playerVisual,body,dodgeLift);
                    DrawCoopPlayer(&coop,&clearing,true,playerVisual.idlePhase);
                }
                CaptureWorldGround(&scene);
                if (firstVisible && currentWeapon == WEAPON_BIBLE) DrawBiblePools(&bible);
                if (coop.active && coop.health > 0 && coop.weapons[1] == WEAPON_BIBLE)
                    DrawBiblePools(&coop.bible);
                BeginAtmosphereActors(&clearing);
                if (sortBonelandLayers) DrawBonelandLayers(&clearing,&enemies,-INFINITY,backActorY);
                else DrawEnemies(&enemies,*leaderPosition,false);
                EndAtmosphereActors();
                if (encounter.phase==ENCOUNTER_VILLAGE_LETTER_READY) {
                    Vector2 letter=enemies.list[0].position;
                    DrawCircleLinesV(letter,31,Fade(GOLD,.76f));
                    DrawRectangle((int)letter.x-10,(int)letter.y-6,20,12,(Color){222,193,139,255});
                    DrawRectangleLines((int)letter.x-10,(int)letter.y-6,20,12,BROWN);
                    DrawLine((int)letter.x-9,(int)letter.y-5,(int)letter.x,(int)letter.y+1,BROWN);
                    DrawLine((int)letter.x+9,(int)letter.y-5,(int)letter.x,(int)letter.y+1,BROWN);
                }
                if (firstVisible && currentWeapon == WEAPON_BIBLE) {
                    DrawBible(&bible,player,false);
                    DrawBibleActivation(&bible,player);
                }
                if (secondVisible && (!firstVisible || coop.position.y <= player.y)) {
                    DrawCoopPlayer(&coop,&clearing,false,playerVisual.idlePhase);
                    if (firstVisible) {
                        if (sortBonelandLayers) {
                            BeginAtmosphereActors(&clearing);
                            DrawBonelandLayers(&clearing,&enemies,backActorY,frontActorY);
                            EndAtmosphereActors();
                        } else DrawClearingForegroundBetween(&clearing,coop.position.y,player.y);
                    }
                }
                BeginAtmospherePlayer(&clearing);
                if (firstVisible && attacking && katanaAttackRemaining <= katanaAttackDuration * .5f) {
                    Vector2 center = {player.x, player.y - 35};
                    float angle = atan2f(katanaAttackDirection.y, katanaAttackDirection.x) * RAD2DEG;
                    float halfArc = acosf(katanaArcDot) * RAD2DEG;
                    float opacity = katanaAttackRemaining / (katanaAttackDuration * .5f);
                    DrawRing(center, katanaAttackRange - 7, katanaAttackRange,
                             angle - halfArc, angle + halfArc, 32, Fade(MAROON, opacity * .55f));
                    DrawRing(center, katanaAttackRange - 2, katanaAttackRange,
                             angle - halfArc, angle + halfArc, 32, Fade(RAYWHITE, opacity * .75f));
                }
                if (firstVisible) DrawTexturePro(body.texture,body.source,body.destination,body.origin,body.rotation,WHITE);
                EndAtmosphereActors();
                for (int s = 0; s < KATANA_MAX_SHOCKWAVES; s++) {
                    const KatanaShockwave *wave = &katanaShockwaves[s];
                    if (wave->life <= 0.0f) continue;
                    float angle = atan2f(wave->direction.y, wave->direction.x) * RAD2DEG;
                    float alpha = fminf(1.0f, wave->life / 0.25f);
                    DrawRing(wave->position, 18.0f, 34.0f, angle - 48.0f, angle + 48.0f, 20,
                             Fade(RED, 0.72f * alpha));
                    DrawRing(wave->position, 26.0f, 34.0f, angle - 42.0f, angle + 42.0f, 20,
                             Fade((Color){255, 130, 130, 255}, 0.85f * alpha));
                }
                if (firstVisible && currentWeapon == WEAPON_BIBLE) DrawBible(&bible, player, true);
                if (firstVisible && currentWeapon == WEAPON_GUN) DrawGun(&gun);
                BeginAtmosphereActors(&clearing);
                if (sortBonelandLayers && secondVisible && firstVisible && coop.position.y > player.y) {
                    DrawBonelandLayers(&clearing,&enemies,backActorY,frontActorY);
                    EndAtmosphereActors();
                    DrawCoopPlayer(&coop,&clearing,false,playerVisual.idlePhase);
                    BeginAtmosphereActors(&clearing);
                }
                if (sortBonelandLayers) DrawBonelandLayers(&clearing,&enemies,frontActorY,INFINITY);
                else DrawEnemies(&enemies,*leaderPosition,true);
                EndAtmosphereActors();
                DrawEnemyProjectiles(&enemies);
                if (!sortBonelandLayers) {
                    if (secondVisible && firstVisible && coop.position.y > player.y) {
                        DrawClearingForegroundBetween(&clearing,player.y,coop.position.y);
                        DrawCoopPlayer(&coop,&clearing,false,playerVisual.idlePhase);
                        DrawClearingForeground(&clearing,coop.position);
                    } else if (firstVisible || secondVisible) DrawClearingForeground(&clearing,firstVisible ? player : coop.position);
                }
                DrawAtmosphereAbove(&clearing);
                DrawAtmosphereGuides(&clearing);
                if (showCollisionGuide) {
                    DrawClearingCollisionGuide(&clearing);
                }
                if (showSpriteDebug) {
                    DrawEnemyDebug(&enemies);
                    DrawCircleV(player, 3.0f, YELLOW);
                    DrawCircleLines((int)player.x, (int)player.y-35, 20.0f, SKYBLUE);
                    DrawGameText(TextFormat("P face:%d frame:%d scale:%.2f", facing, frame,
                                        camera.zoom*0.9375f),
                             (int)player.x-55, (int)player.y-100, 12, WHITE);
                }
            EndMode2D();
            DrawWorldFrame(camera, &scene);
            for (int i = 0; i < ENEMY_COUNT; i++) {
                const Enemy *enemy = &enemies.list[i];
                if (enemy->damageLabelTime <= 0) continue;
                Vector2 center = GetWorldToScreen2D(EnemyCenter(enemy), camera);
                DrawDamageDealt(center, EnemyHurtRadius(enemy)*camera.zoom, enemy->displayedDamage,
                                enemy->damageLabelTime, enemy->damageFlashTime);
            }

            if (coop.active) {
                DrawCoopHud(&hud,(HudPlayerState){playerHealth,playerMaxHealth,dodgeCooldown,dodgeRecovery},
                            (HudPlayerState){coop.health,coop.maxHealth,coop.dodgeCooldown,dodgeRecovery},SpeedrunTime());
                DrawDamageReceived(camera,coop.position,coop.hitSource,coop.hitFlash);
            } else DrawHud(&hud,playerHealth,playerMaxHealth,dodgeCooldown,dodgeRecovery,SpeedrunTime());
            const char *attackLabel = currentWeapon == WEAPON_GUN ? "por bala" :
                currentWeapon == WEAPON_BIBLE ? "por contato" : "por corte";
            const char *extraLabel = NULL;
            int extraDamage = 0;
            if (currentWeapon == WEAPON_BIBLE && weaponLevel >= 5) {
                extraLabel = "por acerto da poça";
                extraDamage = (int)ceilf(BIBLE_POOL_DAMAGE * damageMultiplier);
            } else if (currentWeapon == WEAPON_KATANA && weaponLevel >= 4) {
                extraLabel = "por onda";
                extraDamage = (int)ceilf(KATANA_SHOCKWAVE_DAMAGE * damageMultiplier);
            }
            if (!coop.active) DrawCombatStats(WeaponName(currentWeapon), weaponLevel, attackLabel, weaponDamage,
                            extraLabel, extraDamage, playerMaxHealth, playerSpeed, damageMultiplier);
            if (showMapGuide) DrawMapGuideArrow(camera,*leaderPosition,encounter.guideTarget);
            DrawDamageReceived(camera, player, enemies.playerHitSource, enemies.playerHitFlashTime);
            DrawEncounter(&encounter,&enemies);
            DrawAtmospherePanel(&clearing);
            if (encounter.practice) {
                DrawRectangle(0,GetScreenHeight()-PRACTICE_FOOTER_HEIGHT,GetScreenWidth(),PRACTICE_FOOTER_HEIGHT,Fade(BLACK,.8f));
                DrawGameTextIn(devTools.invincible ? "PRÁTICA · Invulnerável · F1 ferramentas" :
                    "PRÁTICA · F1 ferramentas",(Rectangle){8,GetScreenHeight()-PRACTICE_FOOTER_HEIGHT,GetScreenWidth()-16,PRACTICE_FOOTER_HEIGHT},
                    20,GOLD,GAME_TEXT_BODY);
            }
            if (entering) {
                float t = entryFadeRemaining / entryFadeDuration;
                float opacity = t*t*(3.0f - 2.0f*t);
                DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                              Fade(BLACK, opacity));
            }
        EndGameFrame();
    }

    UnloadPartnerArt(&coop.art);
    UnloadOpeningCutscene(&opening);
    UnloadGuardianCutscene(&guardianIntro);
    UnloadEnemies(&enemies);
    UnloadGun(&gun);
    UnloadBible(&bible);
    UnloadWeaponSelect(&weaponSelect);
    UnloadMenu(&menu);
    UnloadHud(&hud);
    UnloadKatanaSprites(&katanaSprites);
    UnloadTexture(dodgeSprites);
    UnloadTexture(protagonist);
    UnloadClearing(&clearing);
    UnloadVideoFrame();
    UnloadAtmosphere();
    UnloadEncounterRewardUi();
    UnloadGameFonts();
    CloseWindow();
    return 0;
}
