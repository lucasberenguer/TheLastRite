/* Uses the production renderer with a fixed clock and individual layers.
 * Run CTest atmosphere_audit from a built tree with the copied assets. */
#include "atmosphere.c"
#include "video_settings.h"

enum { WIDTH = 1280, HEIGHT = 720 };
static const char *output = "audit/atmosfera";
static Texture2D hero;

static Image Render(RenderTexture2D target, const Clearing *map, bool guides, int phase) {
    float zoom=fminf(WIDTH/(float)map->background.width,HEIGHT/(float)map->background.height);
    Camera2D camera={{WIDTH*.5f,HEIGHT*.5f},{map->background.width*.5f,map->background.height*.5f},0,zoom};
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode2D(camera);
    DrawAtmosphereBackground(map,phase);
    DrawAtmosphereBelow(map);
    Vector2 feet={map->background.width*.51f,map->background.height*.48f};
    DrawAtmosphereShadow(map,feet,22);
    BeginAtmosphereActors(map);
    DrawTextureRec(hero,(Rectangle){0,0,64,80},(Vector2){feet.x-32,feet.y-76},WHITE);
    EndAtmosphereActors();
    DrawClearingForeground(map,feet);
    DrawAtmosphereAbove(map);
    if (guides) DrawAtmosphereGuides(map);
    EndMode2D();
    EndTextureMode();
    Image image=LoadImageFromTexture(target.texture);
    ImageFlipVertical(&image);
    return image;
}

static double Difference(Image a, Image b, Rectangle region) {
    size_t sum=0, count=0;
    int left=(int)fmaxf(0,region.x*WIDTH), top=(int)fmaxf(0,region.y*HEIGHT);
    int right=(int)fminf(WIDTH,(region.x+region.width)*WIDTH);
    int bottom=(int)fminf(HEIGHT,(region.y+region.height)*HEIGHT);
    if (right<=left || bottom<=top) return 0;
    const Color *first=a.data,*second=b.data;
    for (int y=top;y<bottom;y++) for (int x=left;x<right;x++) {
        int i=y*WIDTH+x;
        sum+=abs(first[i].r-second[i].r)+abs(first[i].g-second[i].g)+abs(first[i].b-second[i].b);
        count+=3;
    }
    return (double)sum/count;
}

static double Sample(RenderTexture2D target, const Clearing *map, int flags,
                     Rectangle region, int phase) {
    atmosphere.flags=flags;
    Image first=Render(target,map,false,phase);
    AdvanceAtmosphere(.43f,true);
    Image second=Render(target,map,false,phase);
    double diff=Difference(first,second,region);
    UnloadImage(first);
    UnloadImage(second);
    return diff;
}

static Image RenderWater(const Clearing *map, SceneLights scene, Color marker, bool shadow) {
    float zoom=fminf(WIDTH/(float)map->background.width,HEIGHT/(float)map->background.height);
    Camera2D camera={{WIDTH*.5f,HEIGHT*.5f},{map->background.width*.5f,map->background.height*.5f},0,zoom};
    Vector4 pool=scene.puddles[2];
    BeginWorldFrame();
    ClearBackground(BLACK);
    BeginMode2D(camera);
    DrawAtmosphereBackground(map,1);
    DrawAtmosphereBelow(map);
    Vector2 feet={pool.x-1,pool.y-25};
    Rectangle source={0,0,64,80};
    Rectangle destination={feet.x-32,feet.y-76,64,80};
    if (shadow) DrawAtmospherePlayerShadow(map,feet,hero,source,destination,(Vector2){0},0,0);
    CaptureWorldGround(&scene);
    DrawTexturePro(hero,source,destination,(Vector2){0},0,WHITE);
    if (marker.a) {
        DrawRectangle(pool.x-29,pool.y-pool.w*2.7f,19,23,marker);
        DrawRectangle(pool.x+9,pool.y-6,20,12,marker);
    }
    DrawAtmosphereAbove(map);
    EndMode2D();
    DrawWorldFrame(camera,&scene);
    Image result=LoadImageFromScreen();
    EndGameFrame();
    return result;
}

static int CheckClearingWater(void) {
    Clearing map={0};
    if (!InitClearing(&map)) return 5;
    LoadMapAtmosphere(0);
    AdvanceAtmosphere(2.7f,true);
    SceneLights scene={0};
    CollectAtmosphereSurfaces(&map,&scene);
    Image wet=RenderWater(&map,scene,BLANK,true);
    SceneLights dryScene=scene;
    dryScene.puddleCount=0;
    Image dry=RenderWater(&map,dryScene,BLANK,true);
    Image red=RenderWater(&map,scene,RED,false);
    Image blue=RenderWater(&map,scene,SKYBLUE,false);
    Image dryRed=RenderWater(&map,dryScene,RED,false);
    Image noShadow=RenderWater(&map,dryScene,BLANK,false);
    Vector4 pool=scene.puddles[2];
    float x=pool.x/map.background.width, y=pool.y/map.background.height;
    double water=Difference(dry,wet,(Rectangle){x-.035f,y-.019f,.072f,.037f});
    double reflection=Difference(red,blue,(Rectangle){x-.019f,y-.012f,.011f,.014f});
    double covered=Difference(red,dryRed,(Rectangle){x+.009f,y-.003f,.007f,.005f});
    double outside=Difference(dry,wet,(Rectangle){.58f,.64f,.08f,.045f});
    Vector2 feet={pool.x-1,pool.y-25};
    Vector2 axis=PlayerShadowDirection(&map,feet);
    Vector2 tip=Vector2Add(feet,Vector2Scale(axis,66));
    double silhouette=Difference(dry,noShadow,(Rectangle){tip.x/map.background.width-.022f,
                                                         tip.y/map.background.height-.027f,.044f,.054f});
    double aboveFeet=Difference(dry,noShadow,(Rectangle){x-.064f,y-.142f,.045f,.035f});
    Vector2 sun=Vector2Multiply(atmosphere.config.rays[0].from,
                               (Vector2){map.background.width,map.background.height});
    Vector2 left=PlayerShadowDirection(&map,Vector2Add(sun,(Vector2){-200,250}));
    Vector2 right=PlayerShadowDirection(&map,Vector2Add(sun,(Vector2){200,250}));
    Vector2 center=PlayerShadowDirection(&map,Vector2Add(sun,(Vector2){0,250}));
    bool followsSun=left.x<0 && right.x>0 && left.y>0 && right.y>0 &&
                    Vector2Equals(center,(Vector2){0,1});
    printf("Clearing water: ground %.2f, live reflection %.2f, foreground %.2f, outside %.2f, "
           "projected silhouette %.2f, above feet %.2f\n",water,reflection,covered,outside,silhouette,aboveFeet);
    ExportImage(wet,TextFormat("%s/clareira-pos-chuva.png",output));
    UnloadImage(wet);
    UnloadImage(dry);
    UnloadImage(red);
    UnloadImage(blue);
    UnloadImage(dryRed);
    UnloadImage(noShadow);
    UnloadClearing(&map);
    return !(scene.puddleCount==4 && water>3.0 && reflection>3.0 && covered<1.0 && outside<1.0 &&
             silhouette>3.0 && aboveFeet<silhouette*.12 && followsSun);
}

static Image RenderWarmLight(const Clearing *map, Camera2D camera, Vector2 feet, bool lit) {
    SceneLights scene={0};
    BeginWorldFrame();
    ClearBackground(BLACK);
    BeginMode2D(camera);
    DrawAtmosphereBackground(map,1);
    DrawAtmosphereBelow(map);
    Rectangle source={0,0,64,80}, destination={feet.x-32,feet.y-76,64,80};
    SetAtmosphereLighting(lit);
    DrawAtmospherePlayerShadow(map,feet,hero,source,destination,(Vector2){0},0,0);
    BeginAtmospherePlayer(map);
    DrawTexturePro(hero,source,destination,(Vector2){0},0,WHITE);
    EndAtmosphereActors();
    SetAtmosphereLighting(true);
    DrawClearingForeground(map,feet);
    DrawAtmosphereAbove(map);
    EndMode2D();
    DrawWorldFrame(camera,&scene);
    Image frame=LoadImageFromScreen();
    EndGameFrame();
    return frame;
}

static double LightGain(Image lit, Image unlit, Vector2 center, int halfSize) {
    int sum=0;
    for (int y=(int)center.y-halfSize; y<(int)center.y+halfSize; y++)
        for (int x=(int)center.x-halfSize; x<(int)center.x+halfSize; x++) {
            Color a=GetImageColor(lit,x,y), b=GetImageColor(unlit,x,y);
            sum += a.r+a.g+a.b-b.r-b.g-b.b;
        }
    return (double)sum/(12*halfSize*halfSize);
}

static int CheckWarmLight(int mapId) {
    Clearing map={0};
    if (!InitCampaignMap(&map,mapId)) return 5;
    LoadMapAtmosphere(mapId);
    AdvanceAtmosphere(2.7f,true);
    Vector2 size={map.background.width,map.background.height};
    SceneLights surfaces={0};
    CollectAtmosphereSurfaces(&map,&surfaces);
    Vector2 offset=map.village ? (Vector2){-62,62} : (Vector2){39,29};
    Vector2 near=Vector2Add(Vector2Multiply(atmosphere.config.lights[0].at,size),offset);
    float fill=PlayerLocalLightFill(&map,near);
    float farFill=PlayerLocalLightFill(&map,Vector2Scale(size,.5f));
    Camera2D camera={{WIDTH*.5f,HEIGHT*.5f},Vector2Scale(size,.5f),0,fminf(WIDTH/size.x,HEIGHT/size.y)};
    Image lit=RenderWarmLight(&map,camera,near,true);
    Image unlit=RenderWarmLight(&map,camera,near,false);
    Vector2 body=GetWorldToScreen2D(Vector2Add(near,(Vector2){0,-48}),camera);
    Vector2 cast=Vector2Add(near,Vector2Scale(PlayerShadowDirection(&map,near),48));
    double actorGain=LightGain(lit,unlit,body,8);
    double shadowGain=LightGain(lit,unlit,GetWorldToScreen2D(cast,camera),5);
    printf("Map %d warm light: player gain %.2f, shadow gain %.2f, near %.2f, far %.2f\n",
           mapId,actorGain,shadowGain,fill,farFill);
    const char *name=map.village ? "vila-luz-da-forja" : "cemiterio-luz-das-velas";
    ExportImage(lit,TextFormat("%s/%s.png",output,name));
    UnloadImage(lit);
    UnloadImage(unlit);
    UnloadClearing(&map);
    return !(surfaces.puddleCount==0 && fill>.38f && farFill==0 && actorGain>3 && shadowGain>1.5);
}

static int CheckCampaignLighting(void) {
    enum { FIRST_MAP=3, CELL_W=640, CELL_H=360 };
    const Vector2 offsets[]={{48,65},{-40,49},{55,62},{-45,67},{46,55},{48,63}};
    const int localLights[]={0,0,0,0,1,1};
    Image overview=GenImageColor(CELL_W*3,CELL_H*2,BLACK);
    int failures=0;
    for (int i=0;i<6;i++) {
        int id=FIRST_MAP+i;
        Clearing map={0};
        if (!InitCampaignMap(&map,id)) { failures++; continue; }
        LoadMapAtmosphere(id);
        AdvanceAtmosphere(2.7f,true);
        Vector2 size={map.background.width,map.background.height};
        Vector2 source=Vector2Multiply(atmosphere.config.lights[localLights[i]].at,size);
        Vector2 near=Vector2Add(source,offsets[i]);
        if (!FindFreeMapPosition(&map,near,&near)) {
            UnloadClearing(&map);
            failures++;
            continue;
        }
        SceneLights surfaces={0};
        CollectAtmosphereSurfaces(&map,&surfaces);
        float fill=PlayerLocalLightFill(&map,near);
        Camera2D camera={{WIDTH*.5f,HEIGHT*.5f},Vector2Scale(size,.5f),0,fminf(WIDTH/size.x,HEIGHT/size.y)};
        Image lit=RenderWarmLight(&map,camera,near,true);
        Image unlit=RenderWarmLight(&map,camera,near,false);
        if (id <= 6) {
            Image background = LoadImageFromTexture(map.background);
            Image foreground = LoadImageFromTexture(map.foreground);
            if (!background.data || !foreground.data || !map.foregroundPartCount) {
                failures++;
            } else for (int partIndex = 0; partIndex < map.foregroundPartCount; partIndex++) {
                MapForegroundPart part = map.foregroundParts[partIndex];
                int visible = 0;
                for (int y = 0; y < (int)part.source.height; y += 3) {
                    for (int x = 0; x < (int)part.source.width; x += 3) {
                        Color pixel = GetImageColor(foreground, (int)part.source.x+x, (int)part.source.y+y);
                        if (!pixel.a) continue;
                        Color expected = GetImageColor(background, (int)part.position.x+x, (int)part.position.y+y);
                        if (pixel.r != expected.r || pixel.g != expected.g || pixel.b != expected.b) failures++;
                        visible++;
                    }
                }
                if (!visible) failures++;
            }
            if (background.data) UnloadImage(background);
            if (foreground.data) UnloadImage(foreground);
        }
        Vector2 body=GetWorldToScreen2D(Vector2Add(near,(Vector2){0,-44}),camera);
        Vector2 tip=Vector2Add(near,Vector2Scale(PlayerShadowDirection(&map,near),40));
        double actorGain=LightGain(lit,unlit,body,8);
        double shadowGain=LightGain(lit,unlit,GetWorldToScreen2D(tip,camera),6);
        printf("Map %d local light: player %.2f, shadow %.2f, fill %.2f\n",id,actorGain,shadowGain,fill);
        if (!MapHasPlayerSilhouette(&map) || surfaces.puddleCount || fill<.21f || actorGain<2 || shadowGain<.50f)
            failures++;
        ImageDraw(&overview,lit,(Rectangle){0,0,WIDTH,HEIGHT},
                  (Rectangle){(i%3)*CELL_W,(i/3)*CELL_H,CELL_W,CELL_H},WHITE);
        UnloadImage(lit);
        UnloadImage(unlit);
        UnloadClearing(&map);
    }
    if (!ExportImage(overview,TextFormat("%s/iluminacao-campanha.png",output))) failures++;
    UnloadImage(overview);
    return failures!=0;
}

int main(int argc, char **argv) {
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(WIDTH,HEIGHT,"Auditoria atmosfera");
    if (!IsWindowReady()) return 2;
    InitAtmosphere();
    if (atmosphere.fogPass<0 || atmosphere.surfaceZones<0 || atmosphere.actorCount<0) return 3;
    MakeDirectory(output);
    if (argc==2 && (!strcmp(argv[1],"--clearing-water") || !strcmp(argv[1],"--cemetery-candles") ||
                    !strcmp(argv[1],"--village-forge") || !strcmp(argv[1],"--campaign-lighting"))) {
        hero=LoadTexture("assets/protagonista.png");
        int result=!strcmp(argv[1],"--clearing-water") ? CheckClearingWater() :
                   !strcmp(argv[1],"--campaign-lighting") ? CheckCampaignLighting() :
                   CheckWarmLight(!strcmp(argv[1],"--village-forge") ? 2 : 1);
        UnloadTexture(hero);
        UnloadVideoFrame();
        UnloadAtmosphere();
        CloseWindow();
        return result;
    }
    FILE *csv=fopen(TextFormat("%s/medicoes.csv",output),"w");
    if (!csv) return 4;
    FILE *timeline=fopen(TextFormat("%s/quadros.csv",output),"w");
    if (!timeline) return 4;
    fputs("mapa,tempo_ms,regiao,delta_rgb_desde_zero\n",timeline);
    fputs("mapa,delta_nevoa,delta_luz,delta_raio_poeira,delta_particulas_meio,delta_vegetacao,"
          "delta_chama,delta_reflexo_local,delta_sombra,delta_fase,estatico,reduzido,oculto,fps_alta,fps_media,fps_baixa\n",csv);
    RenderTexture2D target=LoadRenderTexture(WIDTH,HEIGHT);
    hero=LoadTexture("assets/protagonista.png");
    if (!target.id || !hero.id) return 5;
    const Rectangle full={0,0,1,1}, middle={.22f,.34f,.56f,.32f}, edge={.014f,.74f,.18f,.23f};
    /* Trunk, stones, and masonry outside the wind masks. Mild light spill is allowed. */
    const Rectangle structures[]={
        [0]={.056f,.728f,.015f,.028f}, [1]={.067f,.094f,.014f,.020f},
        [2]={.041f,.242f,.012f,.026f}, [3]={.049f,.080f,.039f,.060f},
        [4]={.064f,.078f,.038f,.056f}, [5]={.050f,.076f,.038f,.057f}, [6]={.013f,.305f,.021f,.036f},
        [7]={.055f,.157f,.009f,.040f}, [8]={.852f,.136f,.009f,.029f}
    };
    const float times[]={0,.5f,1.f,2.f};
    int failures=0;
    for (int id=0;id<=8;id++) {
        Clearing map={0};
        if (!InitCampaignMap(&map,id)) return 6;
        if (IsMapActorBlocked(&map,map.spawn)) failures++;
        LoadMapAtmosphere(id);
        atmosphere.quality=2;
        atmosphere.flags=255;
        atmosphere.reduced=false;
        const AtmosphereConfig *cfg=&atmosphere.config;
        Image initial={0};
        for (int i=0;i<4;i++) {
            if (i) AdvanceAtmosphere(times[i]-times[i-1],true);
            Image frame=Render(target,&map,false,1);
            if (!ExportImage(frame,TextFormat("%s/mapa-%d-%dms.png",output,id,(int)(1000*times[i])))) failures++;
            if (!i) {
                initial=frame;
                continue;
            }
            int ms=(int)(1000*times[i]);
            fprintf(timeline,"%d,%d,centro,%.6f\n%d,%d,borda,%.6f\n",id,ms,
                    Difference(initial,frame,middle),id,ms,Difference(initial,frame,edge));
            double structure=Difference(initial,frame,structures[id]);
            fprintf(timeline,"%d,%d,estrutura_fixa,%.6f\n",id,ms,structure);
            if (structure>1.5) failures++;
            for (int j=0;j<VEGETATION && cfg->vegetation[j].width>0;j++)
                fprintf(timeline,"%d,%d,vegetacao_%d,%.6f\n",id,ms,j,
                        Difference(initial,frame,cfg->vegetation[j]));
            for (int j=0;j<FLAMES && cfg->flames[j].width>0;j++) {
                SurfaceEffect f=cfg->flames[j];
                Rectangle area={f.at.x-f.width,f.at.y-f.height,f.width*2,f.height*2};
                fprintf(timeline,"%d,%d,chama_%d,%.6f\n",id,ms,j,Difference(initial,frame,area));
            }
            for (int j=0;j<REFLECTIONS && cfg->reflections[j].width>0;j++) {
                SurfaceEffect r=cfg->reflections[j];
                Rectangle area={r.at.x-r.width,r.at.y-r.height,r.width*2,r.height*2};
                fprintf(timeline,"%d,%d,reflexo_%d,%.6f\n",id,ms,j,Difference(initial,frame,area));
            }
            for (int j=0;j<RAYS && cfg->rays[j].strength>0;j++) {
                const LightBeam *ray=&cfg->rays[j];
                Vector2 mid=Vector2Lerp(ray->from,ray->to,.5f);
                Rectangle area={mid.x-ray->width*.45f,mid.y-.025f,ray->width*.9f,.05f};
                fprintf(timeline,"%d,%d,feixe_%d,%.6f\n",id,ms,j,Difference(initial,frame,area));
            }
            UnloadImage(frame);
        }
        UnloadImage(initial);
        atmosphere.debug=atmosphere.guides=true;
        Image guide=Render(target,&map,true,1);
        ExportImage(guide,TextFormat("%s/mapa-%d-guias.png",output,id));
        UnloadImage(guide);
        atmosphere.debug=atmosphere.guides=false;
        double fog=Sample(target,&map,FOG,edge,1);
        double light=Sample(target,&map,LIGHT,full,1);
        double rays=Sample(target,&map,RAY,full,1);
        double particles=Sample(target,&map,PARTICLE,middle,1);
        double shadow=Sample(target,&map,SHADOW|LIGHT,full,1);
        double wind=0, fire=0, reflect=0, phaseDelta=0;
        for (int i=0;i<VEGETATION && cfg->vegetation[i].width>0;i++)
            wind=fmax(wind,Sample(target,&map,WIND,cfg->vegetation[i],1));
        for (int i=0;i<FLAMES && cfg->flames[i].width>0;i++) {
            SurfaceEffect f=cfg->flames[i];
            Rectangle roi={f.at.x-f.width,f.at.y-f.height,f.width*2,f.height*2};
            fire=fmax(fire,Sample(target,&map,FIRE,roi,1));
        }
        if (cfg->reflections[0].width>0) {
            SurfaceEffect r=cfg->reflections[0];
            reflect=Sample(target,&map,LIGHT,(Rectangle){r.at.x-r.width,r.at.y-r.height,r.width*2,r.height*2},1);
        }
        if (id==8) {
            atmosphere.flags=LIGHT;
            Image one=Render(target,&map,false,1), three=Render(target,&map,false,3);
            phaseDelta=Difference(one,three,(Rectangle){.25f,.34f,.5f,.40f});
            UnloadImage(one);
            UnloadImage(three);
        }
        double fixed=Sample(target,&map,0,full,1);
        atmosphere.flags=255;
        Image visible=Render(target,&map,false,1);
        Camera2D camera={.zoom=1};
        if (!IsWindowHidden()) failures++;
        UpdateAtmosphere(&map,camera,1.f);
        Image hidden=Render(target,&map,false,1);
        double frozen=Difference(visible,hidden,full);
        UnloadImage(visible);
        UnloadImage(hidden);
        atmosphere.reduced=true;
        double reduced=Sample(target,&map,255,full,1);
        atmosphere.reduced=false;
        double fps[3];
        for (int q=2;q>=0;q--) {
            atmosphere.quality=q;
            double start=GetTime();
            for (int f=0;f<24;f++) {
                AdvanceAtmosphere(1.f/60,true);
                Image frame=Render(target,&map,false,1);
                UnloadImage(frame);
            }
            fps[q]=24/(GetTime()-start);
        }
        fprintf(csv,"%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.1f,%.1f,%.1f\n",
                id,fog,light,rays,particles,wind,fire,reflect,shadow,phaseDelta,fixed,reduced,frozen,fps[2],fps[1],fps[0]);
        fflush(csv);
        if (fog<=0 || light<=0 || fixed!=0 || reduced!=0 || frozen!=0 ||
            (cfg->rays[0].strength>0 && rays<=0) ||
            (cfg->gustCount && particles<=0) ||
            (cfg->vegetation[0].width>0 && wind<=0) ||
            (cfg->flames[0].width>0 && fire<=0) ||
            (cfg->reflections[0].width>0 && reflect<=0) || (id==8 && phaseDelta<=0)) {
            fprintf(stderr,"Efeito sem movimento ou controle instavel no mapa %d\n",id);
            failures++;
        }
        UnloadClearing(&map);
    }
    fclose(csv);
    fclose(timeline);
    UnloadTexture(hero);
    UnloadRenderTexture(target);
    UnloadAtmosphere();
    CloseWindow();
    return failures!=0;
}
