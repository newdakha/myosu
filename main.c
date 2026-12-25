#include "raylib.h"
#include "miniz.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
void VideoClose(void); int VideoOpen(const char*,const char*,double); int VideoRead(unsigned char*,int);

typedef struct { int x,y,t,type,snd,num,col,slides,n,state,res,got,all; float len,dur,spin; Vector2 *p; double hitAt; } Obj;
static Obj ob[16000]; static int nob;
static struct { float t,beat,sv; int set; } tp[4000]; static int ntp;
static Color cols[8]; static int ncol;
static float CS,AR,OD,SM; static char audio[256],bg[256],vid[256]; static int vidOff;
enum{CIRC,OVER,APPR,CUR,BALL,H300,H100,H50,H0,D0,NTEX=D0+10};
static Texture2D tx[NTEX]; static float txs[NTEX]; static Sound snd[3][4];
static Font font; static float S,OX,OY; static int offsetMs=0; static float dim=0.7f;

static int mods; static float HP,hp,vol=0.8f,sfx=0.8f,cur=1;
static Vector2 P(float x,float y){return (Vector2){OX+x*S,OY+y*S};}
static void Text(const char*s,float x,float y,float sz,Color c){DrawTextEx(font,s,(Vector2){x,y},sz,0,c);}
static void Center(const char*s,Vector2 p,float sz,Color c){Vector2 m=MeasureTextEx(font,s,sz,0);Text(s,p.x-m.x/2,p.y-m.y/2,sz,c);}

static void Unzip(const char*zip,const char*root){
  mz_zip_archive z={0}; if(!mz_zip_reader_init_file(&z,zip,0)) return;
  char dir[600]; snprintf(dir,600,"%s/%s",root,GetFileNameWithoutExt(zip)); MakeDirectory(dir);
  for(unsigned i=0;i<mz_zip_reader_get_num_files(&z);i++){
    mz_zip_archive_file_stat st; if(!mz_zip_reader_file_stat(&z,i,&st)||st.m_is_directory) continue;
    if(strstr(st.m_filename,"..")||strchr(st.m_filename,':')||st.m_filename[0]=='/') continue;
    char out[1200]; snprintf(out,1200,"%s/%s",dir,st.m_filename);
    MakeDirectory(GetDirectoryPath(out)); mz_zip_reader_extract_to_file(&z,i,out,0);
  }
  mz_zip_reader_end(&z);
}

static Texture2D disc; static RenderTexture2D rt;
static float Cl(float v){return v<0?0:v>1?1:v;}
static Texture2D Gen(int kind){
  Image im=GenImageColor(256,256,BLANK); Color*px=im.data;
  for(int y=0;y<256;y++)for(int x=0;x<256;x++){ float X=(x-127.5f)/128,Y=(y-127.5f)/128,d=hypotf(X,Y),a=0; Color c=WHITE;
    if(kind==CIRC){a=Cl((0.93f-d)*128)*0.95f; unsigned char v=90+165*Cl(d*d*d); c=(Color){v,v,v,255};}
    else if(kind==OVER){a=fminf(Cl((d-0.86f)*128),Cl((0.98f-d)*128)); a=fmaxf(a,0.35f*Cl(1-hypotf(X/0.6f,(Y+0.45f)/0.3f))); a=fmaxf(a,0.25f*Cl((d-0.65f)*5)*Cl((0.86f-d)*128));}
    else if(kind==APPR)a=fminf(Cl((d-0.90f)*128),Cl((0.985f-d)*128));
    else if(kind==CUR){float g=Cl(1-d); a=fmaxf(Cl((0.24f-d)*64),g*g*1.1f); a=Cl(a); if(d>0.17f)c=(Color){255,110,180,255};}
    else if(kind==BALL){a=Cl((0.8f-d)*128); unsigned char v=255-140*Cl(hypotf(X+0.2f,Y+0.25f)); c=(Color){v,v,v,255};}
    else a=Cl((0.98f-d)*96);
    c.a=255*a; px[y*256+x]=c; }
  Texture2D t=LoadTextureFromImage(im); UnloadImage(im); GenTextureMipmaps(&t); SetTextureFilter(t,TEXTURE_FILTER_TRILINEAR); return t;
}
static void Disc(Vector2 p,float r,Color c){DrawTexturePro(disc,(Rectangle){0,0,256,256},(Rectangle){p.x-r,p.y-r,r*2,r*2},(Vector2){0,0},0,c);}
static void Body(Obj*o,float alpha,float frac,float R,Color c){
  if(alpha<=0)return; int W=GetScreenWidth(),H=GetScreenHeight(),n=1+(int)((o->n-1)*Cl(frac));
  if(rt.texture.width!=W||rt.texture.height!=H){if(rt.id)UnloadRenderTexture(rt);rt=LoadRenderTexture(W,H);}
  BeginTextureMode(rt); ClearBackground(BLANK);
  for(int pass=0;pass<9;pass++){ float k=pass==0?1:pass==1?0.88f:0.88f-(pass-1)*0.1f, g=(pass-1)/7.0f;
    Color col=pass==0?(Color){235,235,245,255}:ColorLerp((Color){14,12,24,255},(Color){c.r*0.55f,c.g*0.55f,c.b*0.55f,255},g);
    for(int j=0;j<n;j++)Disc(P(o->p[j].x,o->p[j].y),R*S*k,col); }
  EndTextureMode();
  DrawTextureRec(rt.texture,(Rectangle){0,0,W,-H},(Vector2){0,0},Fade(WHITE,alpha*0.92f));
}
static void LoadSkin(const char*d){
  static const char*nm[NTEX]={"hitcircle","hitcircleoverlay","approachcircle","cursor","sliderb0","hit300","hit100","hit50","hit0","default-0","default-1","default-2","default-3","default-4","default-5","default-6","default-7","default-8","default-9"};
  static const char*sets[3]={"normal","soft","drum"},*kinds[4]={"hitnormal","hitwhistle","hitfinish","hitclap"};
  for(int i=0;i<NTEX;i++){ if(tx[i].id){UnloadTexture(tx[i]);tx[i].id=0;} if(!d)continue;
    const char*f=TextFormat("%s/%s@2x.png",d,nm[i]); txs[i]=0.5f;
    if(!FileExists(f)){f=TextFormat("%s/%s.png",d,nm[i]);txs[i]=1;}
    if(FileExists(f)){tx[i]=LoadTexture(f);SetTextureFilter(tx[i],TEXTURE_FILTER_BILINEAR);} }
  if(!disc.id)disc=Gen(-1);
  for(int i=CIRC;i<=BALL;i++)if(!tx[i].id){tx[i]=Gen(i);txs[i]=0.5f;}
  for(int s=0;s<3;s++)for(int k=0;k<4;k++){ if(snd[s][k].frameCount){UnloadSound(snd[s][k]);snd[s][k].frameCount=0;}
    const char*ext[3]={"wav","ogg","mp3"}; for(int e=0;d&&e<3;e++){const char*f=TextFormat("%s/%s-%s.%s",d,sets[s],kinds[k],ext[e]); if(FileExists(f)){snd[s][k]=LoadSound(f);break;}} }
  if(!snd[0][0].frameCount){ static short b[1500]; for(int i=0;i<1500;i++) b[i]=(short)(9000*sinf(i*0.25f)*expf(-i/250.0f)); snd[0][0]=LoadSoundFromWave((Wave){1500,44100,16,1,b}); }
}
static void Hit(int t,int add){
  int set=1; for(int i=0;i<ntp&&tp[i].t<=t+2;i++) set=tp[i].set; set=set>=1&&set<=3?set-1:0;
  for(int k=0;k<4;k++) if(!k||(add&(1<<k))){ Sound s=snd[set][k].frameCount?snd[set][k]:snd[0][k]; if(s.frameCount){SetSoundVolume(s,sfx);PlaySound(s);} }
}
static void Tex(int i,Vector2 p,float unit,Color c){
  float k=txs[i]*unit,w=tx[i].width*k,h=tx[i].height*k;
  DrawTexturePro(tx[i],(Rectangle){0,0,tx[i].width,tx[i].height},(Rectangle){p.x-w/2,p.y-h/2,w,h},(Vector2){0,0},0,c);
}

static Vector2 Bez(Vector2*c,int n,float t){Vector2 q[64];memcpy(q,c,n*sizeof*c);for(int k=n-1;k>0;k--)for(int i=0;i<k;i++){q[i].x+=(q[i+1].x-q[i].x)*t;q[i].y+=(q[i+1].y-q[i].y)*t;}return q[0];}
static void Path(Obj*o,char type,Vector2*c,int n){
  static Vector2 r[8000]; int m=0; r[m++]=c[0];
  float ax=c[0].x,ay=c[0].y,bx=n>1?c[1].x:0,by=n>1?c[1].y:0,cx=n>2?c[2].x:0,cy=n>2?c[2].y:0;
  float d=2*(ax*(by-cy)+bx*(cy-ay)+cx*(ay-by));
  if(type=='P'&&n==3&&fabsf(d)>0.01f){
    float a=ax*ax+ay*ay,b=bx*bx+by*by,e=cx*cx+cy*cy;
    float ux=(a*(by-cy)+b*(cy-ay)+e*(ay-by))/d,uy=(a*(cx-bx)+b*(ax-cx)+e*(bx-ax))/d,R=hypotf(ax-ux,ay-uy);
    float a0=atan2f(ay-uy,ax-ux),dir=d>0?1:-1;
    for(float s=4;s<=o->len&&m<7999;s+=4){float g=a0+dir*s/R;r[m++]=(Vector2){ux+R*cosf(g),uy+R*sinf(g)};}
  } else if(type=='B'){
    for(int s=0,i=1;i<=n;i++) if(i==n||(c[i].x==c[i-1].x&&c[i].y==c[i-1].y)){
      int k=i-s; if(k>1&&k<=64) for(int j=1;j<=50&&m<7999;j++) r[m++]=Bez(c+s,k,j/50.0f); s=i; }
  } else for(int i=1;i<n;i++) r[m++]=c[i];
  /* resample every 4 px up to slider length */
  int N=(int)(o->len/4)+2; o->p=malloc(N*sizeof(Vector2)); o->n=0; o->p[o->n++]=r[0];
  float acc=0,next=4; int i=1; Vector2 u={1,0},last=r[0];
  for(;i<m&&o->n<N-1;i++){ float l=hypotf(r[i].x-last.x,r[i].y-last.y); if(l<1e-4f)continue; u=(Vector2){(r[i].x-last.x)/l,(r[i].y-last.y)/l};
    while(next<=acc+l&&next<=o->len&&o->n<N-1){o->p[o->n++]=(Vector2){last.x+u.x*(next-acc),last.y+u.y*(next-acc)};next+=4;}
    acc+=l; last=r[i]; }
  while(next<=o->len&&o->n<N-1){o->p[o->n++]=(Vector2){last.x+u.x*(next-acc),last.y+u.y*(next-acc)};next+=4;}
}

static Music pm; static Texture2D pbg; static char ppath[900]; static float pbeat=500,pfirst,age,pulse; static char mt[200],ma[200],mv[200],mc[100]; static float st[4]; static int mobj,mfirst,mlast;
static void Preview(const char*path,float volume){
  if(path&&!strcmp(path,ppath))return;
  if(pm.frameCount){StopMusicStream(pm);UnloadMusicStream(pm);pm=(Music){0};}
  *ppath=0; if(!path)return; snprintf(ppath,900,"%s",path);
  if(pbg.id){UnloadTexture(pbg);pbg.id=0;}
  char*txt=LoadFileText(path); if(!txt)return;
  char dir[700],au[256]="",im[256]=""; snprintf(dir,700,"%s",GetDirectoryPath(path)); int start=0,tps=0,got=0,hos=0; *mt=*ma=*mv=*mc=0; mobj=mfirst=mlast=0; pbeat=500; pfirst=0;
  for(char*l=strtok(txt,"\r\n");l;l=strtok(0,"\r\n")){
    if(*l=='['){tps=!strncmp(l,"[TimingPoints]",14);hos=!strncmp(l,"[HitObjects]",12);continue;}
    if(hos&&sscanf(l,"%*d,%*d,%d",&mlast)==1){if(!mobj++)mfirst=mlast; continue;}
    sscanf(l,"Title:%199[^\r\n]",mt); sscanf(l,"Artist:%199[^\r\n]",ma); sscanf(l,"Version:%199[^\r\n]",mv); sscanf(l,"Creator:%99[^\r\n]",mc);
    sscanf(l,"CircleSize:%f",&st[0]); sscanf(l,"ApproachRate:%f",&st[1]); sscanf(l,"OverallDifficulty:%f",&st[2]); sscanf(l,"HPDrainRate:%f",&st[3]);
    sscanf(l,"AudioFilename: %255[^\r\n]",au); sscanf(l,"PreviewTime:%d",&start); if(!*im)sscanf(l,"0,0,\"%255[^\"]",im);
    float a,b; if(tps&&!got&&sscanf(l,"%f,%f",&a,&b)==2&&b>0){pfirst=a;pbeat=b;got=1;}
  }
  UnloadFileText(txt);
  if(*im&&FileExists(TextFormat("%s/%s",dir,im))){pbg=LoadTexture(TextFormat("%s/%s",dir,im));SetTextureFilter(pbg,TEXTURE_FILTER_BILINEAR);}
  pm=LoadMusicStream(TextFormat("%s/%s",dir,au)); if(pm.frameCount){SetMusicVolume(pm,volume);PlayMusicStream(pm);if(start>0)SeekMusicStream(pm,start/1000.0f);}
}
static void Backdrop(int W,int H){
  float tm=GetTime(); float ph=fmodf(GetMusicTimePlayed(pm)*1000-pfirst,pbeat)/pbeat; if(ph<0)ph+=1; pulse=pm.frameCount?powf(1-ph,3):0;
  DrawRectangleGradientV(0,0,W,H,(Color){14,12,30,255},(Color){40,16,48,255});
  if(pbg.id){ float k=fmaxf((float)W/pbg.width,(float)H/pbg.height)*1.06f; Vector2 m=GetMousePosition();
    DrawTextureEx(pbg,(Vector2){(W-pbg.width*k)/2-(m.x-W/2)*0.02f,(H-pbg.height*k)/2-(m.y-H/2)*0.02f},0,k,Fade(WHITE,0.35f)); }
  for(int i=0;i<36;i++){ float z=0.3f+(i*37%100)/140.0f,x=fmodf(i*211.7f+sinf(tm*z+i)*30,(float)W),y=H+80-fmodf(tm*40*z+i*97.3f,H+160.0f);
    DrawPolyLinesEx((Vector2){x,y},i%3?3:32,(12+i*7%40)*(1+pulse*0.15f),tm*20*z+i*40,2,Fade(i%2?(Color){255,120,170,255}:(Color){90,200,255,255},0.12f+pulse*0.08f)); }
}
static int Button(Rectangle b,const char*label,float sz){
  static float hv[97]; int id=((int)b.x*31+(int)b.y)%97; if(id<0)id=0;
  int h=CheckCollisionPointRec(GetMousePosition(),b);
  hv[id]+=(h-hv[id])*fminf(1,GetFrameTime()*14); float a=hv[id];
  if(b.width>200){b.x+=a*16; b.x+=(1-fminf(1,age*3))*(1-fminf(1,age*3))*200;}
  DrawRectangleRounded(b,0.25f,8,ColorLerp((Color){8,8,18,190},(Color){90,40,90,230},a));
  DrawRectangleRec((Rectangle){b.x+6,b.y+b.height*(0.5f-0.3f*a),4,b.height*0.6f*a},(Color){255,120,170,255});
  DrawRectangleRoundedLinesEx(b,0.25f,8,1+a,Fade(WHITE,0.35f+0.65f*a));
  Center(label,(Vector2){b.x+b.width/2,b.y+b.height/2},sz*(1+0.06f*a),WHITE);
  return !h?0:IsMouseButtonPressed(0)?1:IsMouseButtonPressed(1)?-1:0;
}
static int Load(const char*file){
  char*txt=LoadFileText(file); if(!txt)return 0;
  for(int i=0;i<nob;i++)free(ob[i].p); memset(ob,0,sizeof ob); nob=ntp=ncol=0; CS=OD=HP=5; AR=-1; SM=1.4f; *audio=*bg=*vid=0; vidOff=0;
  char sec[32]=""; int num=0,ci=0;
  for(char*l=strtok(txt,"\r\n");l;l=strtok(0,"\r\n")){
    if(*l=='['){snprintf(sec,32,"%s",l);continue;}
    sscanf(l,"AudioFilename: %255[^\r\n]",audio); sscanf(l,"CircleSize:%f",&CS); sscanf(l,"ApproachRate:%f",&AR);
    sscanf(l,"OverallDifficulty:%f",&OD); sscanf(l,"SliderMultiplier:%f",&SM); sscanf(l,"HPDrainRate:%f",&HP);
    if(!strcmp(sec,"[Events]")){ char f[256];int a;
      if(sscanf(l,"Video,%d,\"%255[^\"]",&a,f)==2||sscanf(l,"1,%d,\"%255[^\"]",&a,f)==2){strcpy(vid,f);vidOff=a;}
      else if(sscanf(l,"0,0,\"%255[^\"]",f)==1)strcpy(bg,f); }
    int r,g,b; if(ncol<8&&sscanf(l,"Combo%*d : %d,%d,%d",&r,&g,&b)==3) cols[ncol++]=(Color){r,g,b,255};
    if(!strcmp(sec,"[TimingPoints]")&&ntp<4000){ float t,v; int meter=4,set=1,q,vol,un=1;
      if(sscanf(l,"%f,%f,%d,%d,%d,%d,%d",&t,&v,&meter,&set,&q,&vol,&un)>=2){
        float beat=ntp?tp[ntp-1].beat:500,sv=1; if(un&&v>0)beat=v; else if(v<0)sv=-100/v;
        tp[ntp].t=t;tp[ntp].beat=beat;tp[ntp].sv=sv<0.1f?0.1f:sv>10?10:sv;tp[ntp++].set=set; } }
    if(!strcmp(sec,"[HitObjects]")&&nob<16000){ Obj*o=&ob[nob]; int used=0;
      if(sscanf(l,"%d,%d,%d,%d,%d%n",&o->x,&o->y,&o->t,&o->type,&o->snd,&used)<5)continue;
      if(!nob||(o->type&12)){num=0;ci+=1+((o->type>>4)&7);} o->num=++num; o->col=ci; char*e=l+used; if(*e==',')e++;
      if(o->type&8) o->dur=atoi(e)-o->t;
      else if(o->type&2){ Vector2 c[256]; int n=1,k; c[0]=(Vector2){o->x,o->y}; char type=*e++;
        int x,y; while(n<256&&sscanf(e,"|%d:%d%n",&x,&y,&k)==2){c[n++]=(Vector2){x,y};e+=k;}
        if(sscanf(e,",%d,%f",&o->slides,&o->len)!=2)continue; if(o->len>20000)o->len=20000;
        float beat=500,sv=1; for(int i=0;i<ntp&&tp[i].t<=o->t+2;i++){beat=tp[i].beat;sv=tp[i].sv;}
        o->dur=o->len/(SM*100*sv)*beat*o->slides; Path(o,type,c,n); }
      nob++; }
  }
  UnloadFileText(txt); if(AR<0)AR=OD;
  if(!ncol){cols[0]=(Color){255,120,170,255};cols[1]=(Color){90,200,255,255};cols[2]=(Color){255,200,80,255};cols[3]=(Color){130,230,140,255};ncol=4;}
  return nob>0;
}
static void ApplyMods(void){
  float m=mods&2?1.4f:mods&1?0.5f:1; CS=fminf(10,CS*(mods&2?1.3f:m)); AR=fminf(10,AR*m); OD=fminf(10,OD*m); HP=fminf(10,HP*m);
  if(mods&2)for(int i=0;i<nob;i++){ob[i].y=384-ob[i].y; for(int j=0;j<ob[i].n;j++)ob[i].p[j].y=384-ob[i].p[j].y;}
}
static Vector2 At(Obj*o,float t){ /* slider ball at time */
  float u=o->dur>0?(t-o->t)/o->dur*o->slides:0; u=u<0?0:u>o->slides?o->slides:u; int s=(int)u; if(s>=o->slides)s=o->slides-1;
  float f=u-s; if(s&1)f=1-f; float k=f*(o->n-1); int i=(int)k; if(i>=o->n-1)return o->p[o->n-1]; k-=i;
  return (Vector2){o->p[i].x+(o->p[i+1].x-o->p[i].x)*k,o->p[i].y+(o->p[i+1].y-o->p[i].y)*k};
}

static int cnt[4],combo,maxc; static long score;
static void Judge(Obj*o,int res,double t){
  o->state=2;o->res=res;o->hitAt=t; cnt[res==300?0:res==100?1:res==50?2:3]++;
  hp=fminf(1,hp+(res==300?0.06f:res==100?0.02f:res==50?-0.01f:-(0.04f+HP*0.012f)));
  if(res){score+=res+res*combo/25;if(++combo>maxc)maxc=combo;}else combo=0;
}

int main(void){
  SetConfigFlags(FLAG_WINDOW_RESIZABLE|FLAG_MSAA_4X_HINT);
  InitWindow(1280,760,"myosu"); SetExitKey(0); InitAudioDevice(); ChangeDirectory(GetApplicationDirectory());
  MakeDirectory("Songs"); MakeDirectory("Skins"); SetTargetFPS(0);
  int cp[351],n=0; for(int i=32;i<127;i++)cp[n++]=i; for(int i=0x400;i<0x500;i++)cp[n++]=i;
  font=FileExists("C:/Windows/Fonts/segoeui.ttf")?LoadFontEx("C:/Windows/Fonts/segoeui.ttf",48,cp,n):GetFontDefault();
  GenTextureMipmaps(&font.texture); SetTextureFilter(font.texture,TEXTURE_FILTER_TRILINEAR);
  static char vp[900]; static double tl; int showFps=1,go=0,failed=0,en=0,tn=0,keys[2]={0}; float err[40],es=0,eq=0; char find[64]="",cur_map[900]=""; Vector2 trail[12]={0}; FILE*cfg=fopen("settings.txt","r"); if(cfg){if(fscanf(cfg,"%d %f %d %f %f %f",&offsetMs,&dim,&showFps,&vol,&sfx,&cur)<2){offsetMs=0;dim=0.7f;}fclose(cfg);}
  FilePathList maps=LoadDirectoryFilesEx("Songs",".osu",true),skins=LoadDirectoryFiles("Skins");
  int quit=0; Font logo=LoadFontEx("C:/Windows/Fonts/segoeuib.ttf",220,0,0); SetTextureFilter(logo.texture,TEXTURE_FILTER_BILINEAR);
  int sel=0,skin=-1,mode=3,paused=0,started=0,next=0; double t=0; Music mus={0};
  Texture2D back={0},vtx={0}; static unsigned char vbuf[640*360*4]; int vframe=0,hasVid=0; char mapdir[600];
  LoadSkin(0);
  float pop=0,scroll=0,wait=0; int pc=0,pmode=-1; double shown=0; if(maps.count)Preview(maps.paths[GetRandomValue(0,maps.count-1)],vol);
  while(!WindowShouldClose()&&!quit){
    int W=GetScreenWidth(),H=GetScreenHeight(); float dt=GetFrameTime();
    S=fminf(W/640.0f,H/480.0f); OX=(W-512*S)/2; OY=(H-384*S)/2+8*S;
    if(IsFileDropped()){ FilePathList d=LoadDroppedFiles();
      for(unsigned i=0;i<d.count;i++){ if(IsFileExtension(d.paths[i],".osz"))Unzip(d.paths[i],"Songs"); if(IsFileExtension(d.paths[i],".osk"))Unzip(d.paths[i],"Skins"); }
      UnloadDroppedFiles(d); Preview(0,0); UnloadDirectoryFiles(maps); UnloadDirectoryFiles(skins);
      maps=LoadDirectoryFilesEx("Songs",".osu",true); skins=LoadDirectoryFiles("Skins"); }
    if(IsKeyPressed(KEY_F11))ToggleBorderlessWindowed();
    BeginDrawing(); ClearBackground((Color){18,20,32,255});
    if(mode!=1&&pm.frameCount){UpdateMusicStream(pm);SetMusicVolume(pm,vol);}
    if(mode==3){
      float u=fminf(W/1920.0f,H/1080.0f),x=(W-1920*u)/2,y=(H-1080*u)/2;
      Backdrop(W,H); Vector2 lc={x+595*u,y+540*u};
      for(int i=0;i<64;i++){ float g=i*PI/32,l=(20+60*pulse*fabsf(sinf(i*1.7f+GetTime()*2)))*u; DrawLineEx((Vector2){lc.x+cosf(g)*300*u,lc.y+sinf(g)*300*u},(Vector2){lc.x+cosf(g)*(300*u+l),lc.y+sinf(g)*(300*u+l)},6*u,Fade(WHITE,0.25f)); }
      DrawCircleV(lc,(285+18*pulse)*u,(Color){255,120,170,255}); DrawCircleV(lc,(265+18*pulse)*u,(Color){30,18,46,255});
      float fs=(170+14*pulse)*u; Vector2 ms=MeasureTextEx(logo,"myosu",fs,0);
      DrawTextEx(logo,"myosu",(Vector2){lc.x-ms.x/2,lc.y-ms.y/2},fs,0,WHITE);
      Center("личный клиент",(Vector2){lc.x,y+660*u},30*u,GRAY);
      if(Button((Rectangle){x+960*u,y+282*u,729*u,136*u},"Играть",34*u)||IsKeyPressed(KEY_ENTER))mode=0;
      if(Button((Rectangle){x+960*u,y+472*u,729*u,136*u},"Настройки (Ctrl + O)",34*u)||(IsKeyDown(KEY_LEFT_CONTROL)&&IsKeyPressed(KEY_O)))mode=4;
      if(Button((Rectangle){x+960*u,y+661*u,729*u,136*u},"Выход",34*u))quit=1;
      Text("Версия 0.5",8,H-28,22,WHITE);
    } else if(mode==4){
      Backdrop(W,H);
      float w=fminf(700,W-40),x=(W-w)/2; int b;
      Center("Настройки",(Vector2){W/2,60},44,WHITE);
      Center("ЛКМ: вперёд, ПКМ: назад",(Vector2){W/2,100},20,GRAY);
      if((b=Button((Rectangle){x,130,w,56},TextFormat("Оффсет: %d мс",offsetMs),26)))offsetMs+=5*b;
      if((b=Button((Rectangle){x,198,w,56},TextFormat("Затемнение фона: %d%%",(int)(dim*100+.5f)),26)))dim=fminf(1,fmaxf(0,dim+0.1f*b));
      if((b=Button((Rectangle){x,266,w,56},TextFormat("Скин: %s",skin<0?"встроенный":GetFileName(skins.paths[skin])),26))&&skins.count){
        int c=skins.count+1; skin=(skin+1+b+c)%c-1; LoadSkin(skin<0?0:skins.paths[skin]); }
      if(Button((Rectangle){x,334,w,56},TextFormat("Счётчик FPS: %s",showFps?"вкл":"выкл"),26))showFps=!showFps;
      if(Button((Rectangle){x,402,w,56},"Полный экран (F11)",26))ToggleBorderlessWindowed();
      if((b=Button((Rectangle){x,470,w,56},TextFormat("Музыка: %d%%",(int)(vol*100+.5f)),26)))vol=fminf(1,fmaxf(0,vol+0.1f*b));
      if((b=Button((Rectangle){x,538,w,56},TextFormat("Звуки: %d%%",(int)(sfx*100+.5f)),26)))sfx=fminf(1,fmaxf(0,sfx+0.1f*b));
      if((b=Button((Rectangle){x,606,w,56},TextFormat("Размер курсора: %.1f",cur),26)))cur=fminf(2,fmaxf(0.5f,cur+0.1f*b));
      if(Button((Rectangle){x,674,w,56},"Назад",26)||IsKeyPressed(KEY_ESCAPE))mode=3;
    } else if(mode==0){
      Backdrop(W,H);
      for(int k;(k=GetCharPressed());){int n;const char*u=CodepointToUTF8(k,&n); if(strlen(find)+n<60)strncat(find,u,n); sel=0;}
      if((IsKeyPressed(KEY_BACKSPACE)||IsKeyPressedRepeat(KEY_BACKSPACE))&&*find){int n=strlen(find)-1; while(n>0&&(find[n]&0xC0)==0x80)n--; find[n]=0; sel=0;}
      static int idx[8000]; int c=0; char q[64]; snprintf(q,64,"%s",TextToLower(find));
      for(unsigned i=0;i<maps.count&&c<8000;i++) if(!*q||strstr(TextToLower(GetFileNameWithoutExt(maps.paths[i])),q)) idx[c++]=i;
      sel-=(int)GetMouseWheelMove(); if(IsKeyPressed(KEY_DOWN)||IsKeyPressedRepeat(KEY_DOWN))sel++; if(IsKeyPressed(KEY_UP)||IsKeyPressedRepeat(KEY_UP))sel--;
      if(IsKeyPressed(KEY_F2)&&c)sel=GetRandomValue(0,c-1);
      sel=sel<0||!c?0:sel>=c?c-1:sel;
      Text("Выбор карты",30,15,44,WHITE); if(Button((Rectangle){W-180,20,150,44},"Назад",24)||IsKeyPressed(KEY_ESCAPE))mode=3;
      Text(TextFormat("Поиск: %s_   (F2: случайная)",find),30,68,22,GRAY);
      if(c){ long bs; float ba; FILE*f=fopen(TextFormat("%s.best",maps.paths[idx[sel]]),"r");
        if(f){ if(fscanf(f,"%ld %f",&bs,&ba)==2)Text(TextFormat("Рекорд: %ld  (%.2f%%)",bs,ba),30,94,22,GOLD); fclose(f);} }
      if(!maps.count)Text("Перетащи сюда .osz (карты) и .osk (скины)",30,140,28,WHITE);
      if(c){ static int lastsel=-1; if(idx[sel]!=lastsel){lastsel=idx[sel];wait=0;} wait+=GetFrameTime(); if(wait>0.25f)Preview(maps.paths[idx[sel]],vol); }
      scroll+=(sel-scroll)*fminf(1,GetFrameTime()*12);
      float mid=(125+H-70)/2.0f;
      { float pw=W*0.4f; DrawRectangleRounded((Rectangle){20,130,pw,310},0.08f,8,(Color){8,8,18,205});
        BeginScissorMode(30,135,pw-20,300);
        if(c&&*ppath){ int sec=(mlast-mfirst)/1000;
          Text(mt,40,145,36,WHITE); Text(ma,40,188,24,LIGHTGRAY); Text(TextFormat("%s  /  маппер %s",mv,mc),40,220,22,(Color){255,150,190,255});
          Text(TextFormat("%d:%02d    %.0f BPM    %d объектов",sec/60,sec%60,60000/pbeat,mobj),40,254,22,WHITE);
          static const char*lb[4]={"CS","AR","OD","HP"}; static float sv[4];
          for(int i=0;i<4;i++){ sv[i]+=(st[i]-sv[i])*fminf(1,GetFrameTime()*10); float yy=296+i*32; Text(lb[i],40,yy,22,GRAY);
            DrawRectangleRounded((Rectangle){85,yy+8,pw-150,9},1,6,Fade(WHITE,0.15f)); DrawRectangleRounded((Rectangle){85,yy+8,(pw-150)*Cl(sv[i]/10),9},1,6,(Color){255,120,170,255});
            Text(TextFormat("%.1f",st[i]),pw-50,yy,22,WHITE); } }
        EndScissorMode(); }
      BeginScissorMode(W*0.4f+30,120,W,H-190);
      for(int i=0;i<c;i++){ float yy=mid+(i-scroll)*66-29; if(yy<60||yy>H)continue;
        float far=fabsf(i-scroll); Rectangle rc={W*0.47f+fminf(far,8)*fminf(far,8)*4-(i==sel?40:0),yy,W*0.6f,58};
        int hov=CheckCollisionPointRec(GetMousePosition(),rc)&&GetMouseY()>120&&GetMouseY()<H-70;
        if(hov&&i!=sel)rc.x-=20;
        DrawRectangleRounded(rc,0.3f,8,i==sel?(Color){255,120,170,230}:(Color){10,10,24,200});
        DrawRectangleRoundedLinesEx(rc,0.3f,8,1,Fade(WHITE,hov?1:0.25f));
        char nm[300]; snprintf(nm,300,"%s",GetFileNameWithoutExt(maps.paths[idx[i]])); char*br=strrchr(nm,'['); if(br&&br>nm){br[-1]=0;br++; char*e=strrchr(br,']'); if(e)*e=0;}
        Text(nm,rc.x+16,yy+6,23,WHITE); if(br)Text(br,rc.x+16,yy+33,18,i==sel?WHITE:GRAY);
        if(hov&&IsMouseButtonPressed(0)){ if(i==sel)go=1; else sel=i; } }
      EndScissorMode();
      static const char*mn[7]={"EZ","HR","HD","DT","HT","NF","Auto"};
      for(int i=0;i<7;i++){ Rectangle rc={20+i*88,H-60,80,44}; if(Button(rc,mn[i],24)){ mods^=1<<i; if(mods&(1<<i)){ if(i<2)mods&=~(i?1:2); if(i==3||i==4)mods&=~(i==3?16:8);} }
        if(mods&(1<<i))DrawRectangleLinesEx(rc,4,(Color){255,120,170,255}); }
      if(c&&(IsKeyPressed(KEY_ENTER)||go)){ const char*path=maps.paths[idx[sel]]; go=0;
        mode=0; snprintf(mapdir,600,"%s",GetDirectoryPath(path));
        if(Load(path)){ Preview(0,0); shown=0; ApplyMods(); snprintf(cur_map,900,"%s",path); hp=1; en=0; es=eq=0; keys[0]=keys[1]=0;
          mus=LoadMusicStream(TextFormat("%s/%s",mapdir,audio)); mus.looping=false; SetMusicVolume(mus,vol); SetMusicPitch(mus,mods&8?1.5f:mods&16?0.75f:1);
          if(back.id){UnloadTexture(back);back.id=0;} if(*bg&&FileExists(TextFormat("%s/%s",mapdir,bg)))back=LoadTexture(TextFormat("%s/%s",mapdir,bg));
           snprintf(vp,900,"%s/%s",mapdir,vid); hasVid=*vid&&FileExists("ffmpeg.exe")&&FileExists(vp)&&VideoOpen("ffmpeg.exe",vp,0); vframe=0;
          if(hasVid&&!vtx.id){Image im=GenImageColor(640,360,BLACK);vtx=LoadTextureFromImage(im);UnloadImage(im);}
          if(hasVid)UpdateTexture(vtx,GenImageColor(640,360,BLACK).data);
          memset(cnt,0,sizeof cnt);combo=maxc=0;score=0;next=0;paused=started=0; t=ob[0].t<2000?ob[0].t-2000:0; mode=1; HideCursor();
        }
      }
    } else if(mode==1){
      if(IsKeyPressed(KEY_ESCAPE)){paused=!paused; if(started){if(paused)PauseMusicStream(mus);else ResumeMusicStream(mus);}}
      if(paused&&IsKeyPressed(KEY_Q))mode=2;
      if(!paused){ t+=dt*1000*(mods&8?1.5f:mods&16?0.75f:1); if(!started&&t>=0){PlayMusicStream(mus);started=1;} }
      if(started&&!paused){UpdateMusicStream(mus); if(IsMusicStreamPlaying(mus)){double m=GetMusicTimePlayed(mus)*1000; if(fabs(m-t)>60)t=m;}}
      int skip=0; { int i=next; while(i<nob&&ob[i].state==2)i++;
        if(!paused&&i<nob&&ob[i].state==0&&ob[i].t-(t-offsetMs)>3000){ skip=1;
          Rectangle sb={W-270,H-130,240,60};
          if(IsKeyPressed(KEY_SPACE)||(CheckCollisionPointRec(GetMousePosition(),sb)&&IsMouseButtonPressed(0))){
            t=ob[i].t-2000+offsetMs; skip=0;
            if(t>0){ if(!started){PlayMusicStream(mus);started=1;} SeekMusicStream(mus,t/1000); }
            double vt=t-offsetMs-vidOff;
            if(hasVid&&vt>0){ vframe=(int)(vt*30/1000); hasVid=VideoOpen("ffmpeg.exe",vp,vframe/30.0); }
          } } }
      double now=t-offsetMs;
      float pre=AR<5?1200+600*(5-AR)/5:1200-750*(AR-5)/5, R=54.4f-4.48f*CS, w3=80-6*OD,w1=140-8*OD,w5=200-10*OD;
      if(hasVid){ int want=(int)((now-vidOff)*30/1000),got=0; while(vframe<want&&VideoRead(vbuf,sizeof vbuf)){vframe++;got=1;} if(got)UpdateTexture(vtx,vbuf); }
      Texture2D b=hasVid&&now>=vidOff?vtx:back; unsigned char lit=255*(1-dim);
      if(b.id){float k=fmaxf((float)W/b.width,(float)H/b.height);DrawTexturePro(b,(Rectangle){0,0,b.width,b.height},(Rectangle){(W-b.width*k)/2,(H-b.height*k)/2,b.width*k,b.height*k},(Vector2){0,0},0,(Color){lit,lit,lit,255});}
      Vector2 mp=GetMousePosition(),m={(mp.x-OX)/S,(mp.y-OY)/S};
      int press=!paused&&(IsKeyPressed(KEY_Z)+IsKeyPressed(KEY_X)+IsMouseButtonPressed(0)+IsMouseButtonPressed(1));
      int hold=IsKeyDown(KEY_Z)||IsKeyDown(KEY_X)||IsMouseButtonDown(0)||IsMouseButtonDown(1);
      if(!paused){keys[0]+=IsKeyPressed(KEY_Z)||IsMouseButtonPressed(0); keys[1]+=IsKeyPressed(KEY_X)||IsMouseButtonPressed(1);}
      if(mods&64){ press=0; hold=1; int i=next; while(i<nob&&ob[i].state==2)i++;
        if(i<nob){ Obj*o=&ob[i]; Vector2 a={256,192}; double at=o->t-600;
          if(i){Obj*v=&ob[i-1]; a=(v->type&2)?At(v,v->t+v->dur):(v->type&8)?a:(Vector2){v->x,v->y}; at=v->t+((v->type&10)?v->dur:0);}
          if(o->type&8){ if(now>=o->t){m=(Vector2){256+60*cosf(now/30),192+60*sinf(now/30)}; o->spin=1e6f;} }
          else if(o->state==1)m=At(o,now);
          else{ float f=o->t>at?(now-at)/(o->t-at):1; f=f<0?0:f>1?1:f; m=(Vector2){a.x+(o->x-a.x)*f,a.y+(o->y-a.y)*f}; if(now>=o->t){press=1;m=(Vector2){o->x,o->y};} } }
        mp=P(m.x,m.y); }
      while(next<nob&&ob[next].state==2&&now-ob[next].hitAt>600)next++;
      int last=next; while(last<nob&&ob[last].t-pre<=now)last++;
      for(int i=next;i<last&&!paused;i++){ Obj*o=&ob[i]; if(o->state==2)continue; double d=now-o->t;
        if(o->type&8){ static float prev; float a=atan2f(m.y-192,m.x-256);
          if(d>=0&&hold){float x=a-prev; while(x>PI)x-=2*PI; while(x<-PI)x+=2*PI; o->spin+=fabsf(x);} prev=a;
          if(d>=o->dur){float need=o->dur/1000*(1.5f+OD*0.1f)*2*PI,q=need>0?o->spin/need:1; Judge(o,q>=1?300:q>=0.75f?100:q>=0.4f?50:0,now);Hit(o->t,o->snd);} continue; }
        if(o->state==0){
          if(press&&fabs(d)<=w5&&hypotf(m.x-o->x,m.y-o->y)<=R){ press--; int res=fabs(d)<=w3?300:fabs(d)<=w1?100:50; Hit(o->t,o->snd); err[en%40]=d; en++; es+=d; eq+=d*d;
            if(o->type&2){o->state=1;o->got=o->all=1;}else Judge(o,res,now); }
          else if(d>w5){ if(o->type&2){o->state=1;o->all=1;combo=0;}else Judge(o,0,now); }
        }
        if(o->state==1){ Vector2 q=At(o,now);
          if(d>=0){o->all++; if(hold&&hypotf(m.x-q.x,m.y-q.y)<=R*2.4f)o->got++;}
          if(d>=o->dur){float f=(float)o->got/o->all; Judge(o,f>=0.9f?300:f>=0.5f?100:f>0.05f?50:0,now); if(o->res)Hit(o->t+o->dur,o->snd);} }
      }
      for(int i=next;i+1<last+1&&i+1<nob;i++){ Obj*a=&ob[i],*b=&ob[i+1]; if(b->num<2||(a->type&8)||(b->type&8)||b->state||now<b->t-pre)continue;
        Vector2 e=(a->type&2)?At(a,a->t+a->dur):(Vector2){a->x,a->y}; float dx=b->x-e.x,dy=b->y-e.y,l=hypotf(dx,dy);
        for(float k=R+8;k<l-R-4;k+=20)DrawCircleV(P(e.x+dx*k/l,e.y+dy*k/l),2.5f*S,Fade(WHITE,0.5f)); }
      for(int i=last-1;i>=next;i--){ Obj*o=&ob[i]; Vector2 p=P(o->x,o->y); float rs=R*S,unit=rs/64;
        if(o->state==2){ float a=1-(now-o->hitAt)/600; if(a<=0)continue; if(o->type&2)Body(o,1-(now-o->hitAt)/220,1,R,cols[o->col%ncol]); Vector2 q=(o->type&2)?P(At(o,o->t+o->dur).x,At(o,o->t+o->dur).y):p;
          if(!o->res)q.y+=(1-a)*(1-a)*40*S;
          int k=o->res==300?H300:o->res==100?H100:o->res==50?H50:H0;
          float e=(now-o->hitAt)/250; if(o->res&&e<1){ float rr=rs*(1+e*0.6f); DrawCircleV(q,rr,Fade(WHITE,0.3f*(1-e))); DrawRing(q,rr-5*S*(1-e),rr,0,360,48,Fade(cols[o->col%ncol],1-e));
            for(int j=0;j<6&&o->res==300;j++){float g=j*PI/3+o->t; DrawCircleV((Vector2){q.x+cosf(g)*rs*(1+e*1.4f),q.y+sinf(g)*rs*(1+e*1.4f)},4*S*(1-e),cols[o->col%ncol]);} }
          if(tx[k].id)Tex(k,q,unit,Fade(WHITE,a)); else Center(TextFormat("%d",o->res),q,rs*0.8f,Fade(o->res==300?SKYBLUE:o->res?GREEN:RED,a)); continue; }
        float al=fminf(1,(now-(o->t-pre))/(pre*0.6f)); if(al<0)al=0; float ha=al; if(mods&4){float e=now-(o->t-pre); ha=fminf(e/(pre*0.4f),1-(e-pre*0.4f)/(pre*0.3f)); ha=ha<0?0:ha>1?1:ha;} Color c=cols[o->col%ncol];
        if(o->type&8){ Vector2 q=P(256,192); float r=150*S*fminf(1,fmaxf(0,1-(now-o->t)/o->dur));
          DrawRing(q,150*S,156*S,0,360,64,Fade(WHITE,al)); DrawCircleLinesV(q,r,c); Center("крути!",q,40*S,Fade(WHITE,al)); continue; }
        if(o->type&2){ Body(o,al,(now-(o->t-pre))/(pre*0.45f),R,c);
          if(o->slides>1){Vector2 e=o->p[o->n-1];Center("<>",P(e.x,e.y),rs,Fade(WHITE,al));}
          if(now>=o->t){Vector2 q=At(o,now),v=P(q.x,q.y); if(tx[BALL].id)Tex(BALL,v,unit,WHITE);else DrawCircleV(v,rs*0.8f,c); DrawCircleLinesV(v,rs*2.4f,Fade(WHITE,0.5f));} }
        if(o->state==0){
          if(tx[CIRC].id){Tex(CIRC,p,unit,Fade(c,ha)); if(tx[OVER].id)Tex(OVER,p,unit,Fade(WHITE,ha));}
          else{DrawCircleV(p,rs,Fade(WHITE,ha));DrawCircleV(p,rs*0.88f,Fade(c,ha));}
          char num[12]; snprintf(num,12,"%d",o->num); int len=strlen(num);
          if(tx[D0].id){float w=tx[D0].width*txs[D0]*unit*0.8f; for(int j=0;j<len;j++)Tex(D0+num[j]-'0',(Vector2){p.x+(j-(len-1)/2.0f)*w,p.y},unit*0.8f,Fade(WHITE,ha));}
          else Center(num,p,rs,Fade(WHITE,ha));
          float k=1+3*fmaxf(0,(o->t-now)/pre);
          if(mods&4){} else if(tx[APPR].id)Tex(APPR,p,unit*k,Fade(c,al)); else DrawRing(p,rs*k-2,rs*k+1,0,360,64,Fade(c,al));
        }
      }
      int tot=cnt[0]+cnt[1]+cnt[2]+cnt[3];
      shown+=(score-shown)*fminf(1,dt*12); Text(TextFormat("%08ld",(long)(shown+0.5)),W-190,10,40,WHITE); Text(TextFormat("%.2f%%",tot?(cnt[0]*300+cnt[1]*100+cnt[2]*50)/(3.0*tot):100),W-130,50,28,WHITE);
      if(combo>pc)pop=1; pc=combo; pop=fmaxf(0,pop-dt*6); Text(TextFormat("%dx",combo),20,H-70-10*pop,56+20*pop,WHITE);
      if(skip)Button((Rectangle){W-270,H-130,240,60},"Пропустить (пробел)",22);
      if(GetTime()-tl>0.007){tl=GetTime();trail[tn++%12]=mp;} for(int i=0;i<12;i++)Tex(CUR,trail[(tn+i)%12],S/1.6f*cur*(0.3f+i/24.0f),Fade(WHITE,i/30.0f));
      if(tx[CUR].id)Tex(CUR,mp,S/1.6f*cur,WHITE); else DrawCircleV(mp,7*S*cur,YELLOW);
      DrawRectangle(20,16,W*0.4f,12,Fade(WHITE,0.2f)); DrawRectangle(20,16,W*0.4f*fmaxf(0,hp),12,(Color){255,120,170,255});
      DrawRectangle(W/2-w5*1.5f,H-24,w5*3,4,ORANGE); DrawRectangle(W/2-w1*1.5f,H-24,w1*3,4,GREEN); DrawRectangle(W/2-w3*1.5f,H-24,w3*3,4,SKYBLUE); DrawRectangle(W/2-1,H-34,2,24,WHITE);
      for(int i=0;i<en&&i<40;i++)DrawRectangle(W/2+err[i]*1.5f,H-32,2,20,Fade(WHITE,0.5f));
      for(int i=0;i<2;i++){Rectangle k={W-52,H/2-52+i*52,48,48}; DrawRectangleRec(k,IsKeyDown(i?KEY_X:KEY_Z)||IsMouseButtonDown(i)?(Color){255,120,170,255}:Fade(WHITE,0.15f)); Center(TextFormat("%d",keys[i]),(Vector2){W-28,H/2-28+i*52},22,WHITE);}
      if(paused){DrawRectangle(0,0,W,H,Fade(BLACK,0.6f));Center("Пауза. Esc: продолжить, R: заново, Q: выйти",(Vector2){W/2,H/2},36,WHITE);}
      if(next>=nob&&now>ob[nob-1].t+ob[nob-1].dur+1500)mode=2;
      failed=0; if(hp<=0&&!(mods&96)){mode=2;failed=1;}
      if(IsKeyPressed(KEY_R))go=1;
      if(mode==2&&!failed&&!go&&!(mods&64)){ long old=0; const char*bf=TextFormat("%s.best",cur_map); FILE*f=fopen(bf,"r"); if(f){if(fscanf(f,"%ld",&old)!=1)old=0;fclose(f);}
        float mul=(mods&1?0.5f:1)*(mods&2?1.06f:1)*(mods&4?1.06f:1)*(mods&8?1.12f:1)*(mods&16?0.3f:1)*(mods&32?0.5f:1); score*=mul;
        if(score>old&&(f=fopen(bf,"w"))){fprintf(f,"%ld %f",score,tot?(cnt[0]*300+cnt[1]*100+cnt[2]*50)/(3.0f*tot):100);fclose(f);} }
      if(mode==2||go){StopMusicStream(mus);UnloadMusicStream(mus);VideoClose();ShowCursor(); if(go)mode=0;}
    } else {
      int tot=cnt[0]+cnt[1]+cnt[2]+cnt[3]; float acc=tot?(cnt[0]*300+cnt[1]*100+cnt[2]*50)/(3.0f*tot):0;
      const char*g=failed?"Провал":acc>=100?"SS":acc>=93&&!cnt[3]?"S":acc>=85?"A":acc>=75?"B":acc>=65?"C":"D";
      Backdrop(W,H); float in=1-powf(1-fminf(1,age*2),3); DrawRing((Vector2){W/2,H/2-150},80*in,86*in,-90,-90+360*acc/100*fminf(1,age),64,GOLD);
      Center(g,(Vector2){W/2,H/2-150},(failed?60:110)*(2-in),Fade(GOLD,in));
      Center(TextFormat("Счёт %ld    %.2f%%    Комбо %dx",score,acc,maxc),(Vector2){W/2,H/2-40},40,WHITE);
      Center(TextFormat("300: %d    100: %d    50: %d    Мимо: %d",cnt[0],cnt[1],cnt[2],cnt[3]),(Vector2){W/2,H/2+20},30,WHITE);
      if(en){float avg=es/en; Center(TextFormat("UR %.0f    среднее отклонение %+.1f мс",10*sqrtf(fmaxf(0,eq/en-avg*avg))/(mods&8?1.5f:mods&16?0.75f:1),avg),(Vector2){W/2,H/2+65},26,SKYBLUE);}
      Center("R: заново    Enter или Esc: в меню",(Vector2){W/2,H/2+130},24,GRAY);
      if(IsKeyPressed(KEY_R)){go=1;mode=0;}
      if(IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_ESCAPE)){mode=0;EndDrawing();continue;}
    }
    if(mode!=pmode){pmode=mode;age=0;} age+=dt; if(age<0.35f)DrawRectangle(0,0,W,H,Fade(BLACK,1-age/0.35f));
    if(showFps){ const char*f=TextFormat("%d fps",GetFPS()); Text(f,W-MeasureTextEx(font,f,22,0).x-8,H-50,22,WHITE);
      f=TextFormat("%.1f ms",GetFrameTime()*1000); Text(f,W-MeasureTextEx(font,f,22,0).x-8,H-28,22,WHITE); }
    EndDrawing();
  }
  VideoClose(); cfg=fopen("settings.txt","w"); if(cfg){fprintf(cfg,"%d %f %d %f %f %f",offsetMs,dim,showFps,vol,sfx,cur);fclose(cfg);}
  CloseAudioDevice(); CloseWindow(); return 0;
}
