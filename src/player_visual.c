#include "player_visual.h"

#include <math.h>
#include "atmosphere.h"
#include "raymath.h"
#include "weapon_select.h"

Vector2 FacingVector(int facing) {
    switch (facing) {
        case 1: return (Vector2){0,-1};
        case 2: return (Vector2){-1,0};
        case 3: return (Vector2){1,0};
        default: return (Vector2){0,1};
    }
}

int PlayerWalkFacing(Vector2 traveled, int previousFacing) {
    float horizontal = fabsf(traveled.x), vertical = fabsf(traveled.y);
    // Keep the previous axis near a diagonal to avoid flickering between rows.
    bool useHorizontal = horizontal > vertical * (previousFacing >= 2 ? .80f : 1.25f);
    return useHorizontal ? (traveled.x < 0 ? 2 : 3) : (traveled.y < 0 ? 1 : 0);
}

int PlayerInputFacing(Vector2 direction, int previousFacing) {
    if (direction.x != 0 && fabsf(direction.x) >= fabsf(direction.y))
        return direction.x < 0 ? 2 : 3;
    if (direction.y != 0) return direction.y < 0 ? 1 : 0;
    return previousFacing;
}

bool UpdatePlayerWalk(PlayerWalkCycle *walk, int *facing, Vector2 direction, Vector2 traveled,
                      bool frozen, float dt) {
    if (frozen) {
        walk->facing = *facing;
        walk->lean = 0;
        return false;
    }
    bool moving = Vector2LengthSqr(direction) > 0 && Vector2LengthSqr(traveled) > .0001f;
    float lean = 0;
    if (moving) {
        *facing = walk->facing = PlayerWalkFacing(traveled,walk->facing);
        float distance = Vector2Length(traveled);
        walk->stride = fmodf(walk->stride+distance/PLAYER_BASE_SPEED,4);
        Vector2 motion = Vector2Scale(traveled,1/distance);
        lean = motion.x*(3+6*fabsf(motion.y));
    } else {
        *facing = PlayerInputFacing(direction,*facing);
    }
    walk->lean = Lerp(walk->lean,lean,1-expf(-16*dt));
    return moving;
}

bool UpdatePlayerDodgeProtection(float *remaining, bool dodging, float dt, float movementTime) {
    bool protected = dodging || *remaining > 0.0f;
    *remaining = fmaxf(0.0f, *remaining - (dt - movementTime));
    return protected;
}

float PlayerDodgePose(float remaining, float duration, int facing) {
    int frames = facing < 2 ? 5 : 6;
    return Clamp((1-remaining/duration)*frames,0,frames-1);
}

float PlayerDodgeLift(float remaining, float duration) {
    return sinf(PI*Clamp(remaining/duration,0,1));
}

static Rectangle SpriteSource(float pose, int facing, float width, float height) {
    int frame = (int)(pose*3);
    return (Rectangle){(frame/3)*width,(facing+4*(frame%3))*height,width,height};
}

static void ApplyFootRotation(PlayerPose *pose, Vector2 feet, float degrees) {
    pose->origin = Vector2Subtract(feet,(Vector2){pose->destination.x,pose->destination.y});
    pose->destination.x = feet.x;
    pose->destination.y = feet.y;
    pose->rotation = degrees;
}

// The complete neutral cells span rows 7 through 74 in all four directions.
static const float coopBodyHeight = 68*.9375f;
static const float coopFootInset = 72-75*.9375f;

static Rectangle CoopBodyBounds(Vector2 feet, Rectangle source, float bodyHeight,
                                float footLine, float stretch) {
    float scale = coopBodyHeight/bodyHeight;
    return (Rectangle){feet.x-source.width*scale*.5f,feet.y-coopFootInset-footLine*scale*stretch,
                       source.width*scale,source.height*scale*stretch};
}

static float CoopBreath(float phase) {
    return 1+.012f*sinf(phase*2*PI);
}

static PlayerPose CoopIdleWeaponPose(const PlayerArt *art, const PlayerVisualState *s, const Gun *gun) {
    PlayerPose body = {0};
    float bodyHeight, footLine;
    if (s->weapon == WEAPON_GUN) {
        int row = s->gunAimFacing < 2 ? s->gunAimFacing : 5-s->gunAimFacing;
        GunBodyFrame reference = gun->idleFit.frames[row][0];
        body.texture = art->gunIdle;
        body.source = (Rectangle){0,row*80,64,80};
        bodyHeight = reference.bottom > reference.top ? reference.bottom-reference.top : 68;
        footLine = reference.bottom ? reference.bottom : 75;
    } else {
        // Bottom and top of the body in the first katana cell of each facing.
        static const int top[] = {39,39,42,43};
        static const int bottom[] = {106,106,107,108};
        body.texture = art->katana.idle;
        body.source = (Rectangle){0,s->facing*112,160,112};
        bodyHeight = bottom[s->facing]-top[s->facing];
        footLine = bottom[s->facing];
    }
    body.destination = CoopBodyBounds(s->feet,body.source,bodyHeight,footLine,CoopBreath(s->idlePhase));
    if (fabsf(s->lean) > .01f) ApplyFootRotation(&body,s->feet,s->lean);
    return body;
}

static PlayerPose CoopLocomotionPose(const PlayerArt *art, const PlayerVisualState *s) {
    int facing = s->walking ? s->walkFacing : s->facing;
    if (!s->walking && s->weapon == WEAPON_GUN) facing = s->gunAimFacing;
    // Use only complete cells for locomotion. The idle frame breathes around the ground pivot.
    int frame = s->walking ? 1+(int)(s->stride*7)%4 : 0;
    float breath = s->walking ? 1.0f : CoopBreath(s->idlePhase);
    PlayerPose body = {
        .texture=art->body,.source={(float)(frame*64),(float)(facing*80),64,80}
    };
    body.destination = CoopBodyBounds(s->feet,body.source,68,75,breath);
    if (fabsf(s->lean) > .01f) ApplyFootRotation(&body,s->feet,s->lean);
    return body;
}

PlayerPose SelectPlayerPose(const PlayerArt *art, const PlayerVisualState *s,
                            const Gun *gun, const Bible *bible) {
    Vector2 p = s->feet;
    PlayerPose body = {.texture=art->body};
    if (s->dodging) {
        body.texture = art->dash;
        body.source = SpriteSource(s->dashPose,s->facing,112,80);
        body.destination = (Rectangle){p.x-52.5f,p.y-72,105,75};
        body.attackEffects = true;
        return body;
    }
    float pose = s->walking ? 1+fmodf(s->stride*7,4) : 0;
    float walkPose = fmodf(s->stride*10,8);
    int facing = s->walking ? s->walkFacing : s->facing;
    bool attacking = s->weapon == WEAPON_KATANA && s->katanaRemaining > 0;
    bool firing = s->weapon == WEAPON_GUN && s->gunFiring;
    bool invoking = s->weapon == WEAPON_BIBLE && bible->activationRemaining > 0;
    if (s->sharedLocomotion && !attacking && !firing && !invoking) {
        if (!s->walking && (s->weapon == WEAPON_GUN || s->weapon == WEAPON_KATANA))
            return CoopIdleWeaponPose(art,s,gun);
        return CoopLocomotionPose(art,s);
    }
    body.destination = (Rectangle){p.x-30,p.y-72,60,75};
    if (s->weapon == WEAPON_KATANA) {
        body.texture = s->walking ? art->katana.walk : art->katana.idle;
        pose = s->walking ? walkPose : s->idlePhase;
        if (attacking) {
            body.texture = art->katana.attack[(s->katanaAttackId-1)%3];
            pose = Clamp((1-s->katanaRemaining/s->katanaDuration)*6,0,5);
            facing = s->attackFacing;
        }
        body.source = SpriteSource(pose,facing,160,112);
        body.destination = (Rectangle){p.x-80,p.y-108,160,112};
    } else if (s->weapon == WEAPON_GUN) {
        int row = !s->walking && s->gunAimFacing >= 2 ? 5-s->gunAimFacing : s->gunAimFacing;
        body.texture = firing ? art->gunShot : s->walking ? art->gunWalk : art->gunIdle;
        if (firing) {
            pose = Clamp((1-gun->poseRemaining/GUN_POSE_DURATION)*GUN_POSE_FRAMES,0,GUN_POSE_FRAMES-1);
            body.source = (Rectangle){(int)pose*64,s->attackFacing*80,64,80};
        } else {
            pose = s->walking ? s->gunStride : s->idlePhase;
            body.source = SpriteSource(pose,row,64,80);
        }
        body.destination = GunBodyDestination(gun,body.source,p,
            firing ? s->attackFacing : s->gunAimFacing,s->walking,firing);
    } else if (invoking) {
        pose = Clamp((1-bible->activationRemaining/BIBLE_ACTIVATION_DURATION)*
                     BIBLE_ACTIVATION_FRAMES,0,BIBLE_ACTIVATION_FRAMES-1);
        body.texture = art->bibleCast;
        body.source = (Rectangle){(int)pose*128,s->attackFacing*112,128,112};
        body.destination = (Rectangle){p.x-60,p.y-102,120,105};
    } else {
        if (s->weapon == WEAPON_BIBLE) {
            body.texture = s->walking ? art->bibleWalk : art->bibleIdle;
            pose = s->walking ? walkPose : fmodf(bible->animationTime*6,8);
        }
        body.source = SpriteSource(pose,facing,64,80);
    }
    body.attackEffects = attacking || firing || invoking;
    if (s->sharedLocomotion && body.attackEffects) {
        // Measure the resting body in each attack atlas, excluding the weapon and its trail.
        // Keep that scale through the whole attack so recoil and crouching remain visible.
        static const int katanaHeight[] = {67,67,62};
        float height = attacking ? katanaHeight[(s->katanaAttackId-1)%3] : firing ? 68 : 66;
        float footLine = attacking ? 107 : firing ? 75 : 106;
        body.destination = CoopBodyBounds(p,body.source,height,footLine,1);
    }
    if (fabsf(s->lean) > .01f && !attacking && !firing && !invoking)
        ApplyFootRotation(&body,p,s->lean);
    return body;
}

void DrawPlayerPoseShadow(const Clearing *map, const PlayerArt *art, const PlayerVisualState *s,
                          PlayerPose pose, float lift) {
    if (pose.attackEffects) {
        int frame = s->walking ? 1+(int)(s->stride*7)%4 : 0;
        if (s->sharedLocomotion) pose = CoopLocomotionPose(art,s);
        else pose = (PlayerPose){art->body,SpriteSource(frame,s->facing,64,80),
            (Rectangle){s->feet.x-30,s->feet.y-72,60,75},{0},0,false};
    }
    DrawAtmospherePlayerShadow(map,s->feet,pose.texture,pose.source,pose.destination,pose.origin,pose.rotation,lift);
}

static Color PartnerPalette(Color pixel, bool hair) {
    // Preserve the alpha silhouette, warm reflected light, metal and gold trim.
    float r = pixel.r, g = pixel.g, b = pixel.b;
    if (pixel.a == 0 || r-g < 8 || g-b > 16) return pixel;
    if (hair && r >= 27 && r < 186 && g >= r*.22f) {
        float value = Clamp((r-22)/93,0,1);
        pixel.r = (unsigned char)Lerp(45,231,value);
        pixel.g = (unsigned char)Lerp(34,213,value);
        pixel.b = (unsigned char)Lerp(36,209,value);
    } else if (r >= 24 && g <= r*.55f && b >= g-5 && b > r*.12f) {
        float value = Clamp((r-22)/170,0,1);
        pixel.r = (unsigned char)Lerp(12,78,value);
        pixel.g = (unsigned char)Lerp(19,108,value);
        pixel.b = (unsigned char)Lerp(20,103,value);
    }
    return pixel;
}

static Texture2D PartnerTexture(Texture2D original, int width, int height, bool dash) {
    Image image = LoadImageFromTexture(original);
    if (!image.data) return (Texture2D){0};
    ImageFormat(&image,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *pixels = image.data;
    int headBottom = height == 112 ? 65 : dash ? 39 : 35;
    int headHalfWidth = dash ? 44 : 22;
    for (int y = 0; y < image.height; y++) {
        bool headRow = y%height < headBottom;
        for (int x = 0; x < image.width; x++) {
            int localX = x%width - width/2;
            bool hair = headRow && localX >= -headHalfWidth && localX <= headHalfWidth;
            int pixel = y*image.width+x;
            pixels[pixel] = PartnerPalette(pixels[pixel],hair);
        }
    }
    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
    if (texture.id) SetTextureFilter(texture,TEXTURE_FILTER_POINT);
    return texture;
}

static bool TransferArt(PlayerArt *partner, const PlayerArt *original) {
    struct Atlas {
        Texture2D *target;
        Texture2D source;
        int width, height;
    } atlases[] = {
        {&partner->body,original->body,64,80}, {&partner->dash,original->dash,112,80},
        {&partner->katana.idle,original->katana.idle,160,112},
        {&partner->katana.walk,original->katana.walk,160,112},
        {&partner->katana.attack[0],original->katana.attack[0],160,112},
        {&partner->katana.attack[1],original->katana.attack[1],160,112},
        {&partner->katana.attack[2],original->katana.attack[2],160,112},
        {&partner->gunIdle,original->gunIdle,64,80}, {&partner->gunWalk,original->gunWalk,64,80},
        {&partner->gunShot,original->gunShot,64,80},
        {&partner->bibleIdle,original->bibleIdle,64,80}, {&partner->bibleWalk,original->bibleWalk,64,80},
        {&partner->bibleCast,original->bibleCast,128,112}
    };
    bool loaded = true;
    for (unsigned i=0;i<sizeof(atlases)/sizeof(atlases[0]);i++) {
        Texture2D *target = atlases[i].target;
        if (atlases[i].source.id) {
            *target = PartnerTexture(atlases[i].source,atlases[i].width,atlases[i].height,target==&partner->dash);
            loaded = loaded && target->id;
        } else if (target->id) {
            UnloadTexture(*target);
            *target = (Texture2D){0};
        }
    }
    return loaded;
}

bool InitPartnerArt(PlayerArt *partner, const PlayerArt *original) {
    if (partner->body.id) return true;
    if (TransferArt(partner,original)) return true;
    UnloadPartnerArt(partner);
    return false;
}

void UnloadPartnerArt(PlayerArt *art) {
    TransferArt(art,&(PlayerArt){0});
}
