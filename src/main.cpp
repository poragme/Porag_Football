// Porag Football 1.1.0 - 3D football game in C++ (SDL2 + OpenGL fixed pipeline)
// Runs on weak hardware: low-poly articulated players, no shaders required.
#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <unistd.h>
#include <limits.h>

static const float PI = 3.14159265f;
static float clampf(float v,float a,float b){return v<a?a:(v>b?b:v);}
static float len2(float x,float y){return sqrtf(x*x+y*y);}
static float dist2(float ax,float ay,float bx,float by){return len2(ax-bx,ay-by);}

// ---------- audio ----------
struct Wav{ std::vector<short> s; int rate=22050; };
static std::map<std::string,Wav> g_wavs;
struct Voice{ const Wav* w=nullptr; size_t pos=0; float gain=1; };
static Voice g_voices[8];
static SDL_AudioDeviceID g_audio=0;
static void audioCb(void*,Uint8* stream,int len){
  short* out=(short*)stream; int n=len/2;
  for(int i=0;i<n;i++){
    float mix=0;
    for(auto &v:g_voices){ if(v.w && v.pos<v.w->s.size()){ mix+=v.w->s[v.pos++]/32768.0f*v.gain; } }
    out[i]=(short)(clampf(mix,-1,1)*30000);
  }
}
static bool loadWav(const std::string& path,Wav& w){
  SDL_AudioSpec spec; Uint8* buf=nullptr; Uint32 blen=0;
  if(!SDL_LoadWAV(path.c_str(),&spec,&buf,&blen)) return false;
  // convert to mono s16 22050 via SDL
  SDL_AudioCVT cvt;
  if(SDL_BuildAudioCVT(&cvt,spec.format,spec.channels,spec.freq,AUDIO_S16SYS,1,22050)<0){SDL_FreeWAV(buf);return false;}
  cvt.len=blen; cvt.buf=(Uint8*)malloc(blen*cvt.len_mult);
  memcpy(cvt.buf,buf,blen); SDL_FreeWAV(buf);
  if(SDL_ConvertAudio(&cvt)<0){free(cvt.buf);return false;}
  w.rate=22050; w.s.assign((short*)cvt.buf,(short*)(cvt.buf+cvt.len_cvt));
  free(cvt.buf); return true;
}
static std::string assetDir(){
  const char* env=getenv("PORAG_FOOTBALL_ASSETS");
  if(env) return env;
  char exe[PATH_MAX]; ssize_t n=readlink("/proc/self/exe",exe,sizeof(exe)-1);
  std::vector<std::string> cand={"/usr/share/porag-football/audio","assets/audio","../assets/audio"};
  if(n>0){ exe[n]=0; std::string p(exe); auto sl=p.rfind('/');
    if(sl!=std::string::npos){ std::string d=p.substr(0,sl);
      cand.insert(cand.begin(),d+"/../share/porag-football/audio");
      cand.insert(cand.begin(),d+"/assets/audio"); } }
  for(auto&c:cand){ std::string t=c+"/goal.wav"; if(access(t.c_str(),R_OK)==0) return c; }
  return cand[0];
}
static void initAudio(){
  SDL_AudioSpec want{}; want.freq=22050; want.format=AUDIO_S16SYS; want.channels=1; want.samples=1024; want.callback=audioCb;
  g_audio=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);
  if(g_audio) SDL_PauseAudioDevice(g_audio,0);
  std::string d=assetDir();
  for(const char* name:{"goal","kickoff","shot","save","fulltime","conceded","whistle","kick","crowd","foul","penalty","offside","halftime","corner","throwin","goalkick","yellow","red"}){
    Wav w; if(loadWav(d+"/"+name+".wav",w)) g_wavs[name]=std::move(w);
  }
}
static void playSnd(const char* name,float gain=1.0f){
  auto it=g_wavs.find(name); if(it==g_wavs.end()||!g_audio) return;
  SDL_LockAudioDevice(g_audio);
  for(auto&v:g_voices) if(!v.w||v.pos>=v.w->s.size()){ v.w=&it->second; v.pos=0; v.gain=gain; break; }
  SDL_UnlockAudioDevice(g_audio);
}

// ---------- tiny 5x7 font ----------
static const std::map<char,std::vector<std::string>> FONT={
{'A',{"01110","10001","10001","11111","10001","10001","10001"}},
{'B',{"11110","10001","10001","11110","10001","10001","11110"}},
{'C',{"01110","10001","10000","10000","10000","10001","01110"}},
{'D',{"11100","10010","10001","10001","10001","10010","11100"}},
{'E',{"11111","10000","10000","11110","10000","10000","11111"}},
{'F',{"11111","10000","10000","11110","10000","10000","10000"}},
{'G',{"01110","10001","10000","10111","10001","10001","01111"}},
{'H',{"10001","10001","10001","11111","10001","10001","10001"}},
{'I',{"01110","00100","00100","00100","00100","00100","01110"}},
{'J',{"00111","00010","00010","00010","00010","10010","01100"}},
{'K',{"10001","10010","10100","11000","10100","10010","10001"}},
{'L',{"10000","10000","10000","10000","10000","10000","11111"}},
{'M',{"10001","11011","10101","10101","10001","10001","10001"}},
{'N',{"10001","11001","10101","10011","10001","10001","10001"}},
{'O',{"01110","10001","10001","10001","10001","10001","01110"}},
{'P',{"11110","10001","10001","11110","10000","10000","10000"}},
{'Q',{"01110","10001","10001","10001","10101","10010","01101"}},
{'R',{"11110","10001","10001","11110","10100","10010","10001"}},
{'S',{"01111","10000","10000","01110","00001","00001","11110"}},
{'T',{"11111","00100","00100","00100","00100","00100","00100"}},
{'U',{"10001","10001","10001","10001","10001","10001","01110"}},
{'V',{"10001","10001","10001","10001","10001","01010","00100"}},
{'W',{"10001","10001","10001","10101","10101","10101","01010"}},
{'X',{"10001","01010","00100","00100","00100","01010","10001"}},
{'Y',{"10001","10001","01010","00100","00100","00100","00100"}},
{'Z',{"11111","00001","00010","00100","01000","10000","11111"}},
{'0',{"01110","10001","10011","10101","11001","10001","01110"}},
{'1',{"00100","01100","00100","00100","00100","00100","01110"}},
{'2',{"01110","10001","00001","00110","01000","10000","11111"}},
{'3',{"11111","00010","00100","00010","00001","10001","01110"}},
{'4',{"00010","00110","01010","10010","11111","00010","00010"}},
{'5',{"11111","10000","11110","00001","00001","10001","01110"}},
{'6',{"00110","01000","10000","11110","10001","10001","01110"}},
{'7',{"11111","00001","00010","00100","01000","01000","01000"}},
{'8',{"01110","10001","10001","01110","10001","10001","01110"}},
{'9',{"01110","10001","10001","01111","00001","00010","01100"}},
{' ',{"00000","00000","00000","00000","00000","00000","00000"}},
{':',{"00000","00100","00100","00000","00100","00100","00000"}},
{'.',{"00000","00000","00000","00000","00000","00110","00110"}},
{'!',{"00100","00100","00100","00100","00100","00000","00100"}},
{'-',{"00000","00000","00000","01110","00000","00000","00000"}},
{'/',{"00001","00010","00010","00100","01000","01000","10000"}},
{'+',{"00000","00100","00100","01110","00100","00100","00000"}},
{'(',{"00010","00100","01000","01000","01000","00100","00010"}},
{')',{"01000","00100","00010","00010","00010","00100","01000"}},
};
static int textW(const std::string& t,float s){ return (int)(t.size()*6*s); }
static void drawText(float x,float y,float s,const std::string& t,float r,float g,float b){
  glColor3f(r,g,b); glBegin(GL_QUADS);
  float cx=x;
  for(char ch0:t){ char ch=toupper((unsigned char)ch0);
    auto it=FONT.find(ch); if(it!=FONT.end()){
      for(int row=0;row<7;row++) for(int col=0;col<5;col++) if(it->second[row][col]=='1'){
        float px=cx+col*s, py=y+row*s;
        glVertex2f(px,py); glVertex2f(px+s*0.92f,py); glVertex2f(px+s*0.92f,py+s*0.92f); glVertex2f(px,py+s*0.92f);
      }
    }
    cx+=6*s;
  }
  glEnd();
}
static void drawTextC(float cx,float y,float s,const std::string& t,float r,float g,float b){
  drawText(cx-textW(t,s)/2.0f,y,s,t,r,g,b);
}

// ---------- 3D helpers ----------
static void box(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
  // y is up; box centered at x,z, base at y
  float x0=x-sx/2,x1=x+sx/2,z0=z-sz/2,z1=z+sz/2,y0=y,y1=y+sy;
  auto quad=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,float sh){
    glColor3f(r*sh,g*sh,b*sh);
    glVertex3f(ax,ay,az);glVertex3f(bx,by,bz);glVertex3f(cx,cy,cz);glVertex3f(dx,dy,dz);};
  glBegin(GL_QUADS);
  quad(x0,y1,z0,x1,y1,z0,x1,y1,z1,x0,y1,z1,1.0f);       // top
  quad(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,0.82f);      // front
  quad(x1,y0,z0,x0,y0,z0,x0,y1,z0,x1,y1,z0,0.62f);      // back
  quad(x0,y0,z0,x0,y0,z1,x0,y1,z1,x0,y1,z0,0.72f);      // left
  quad(x1,y0,z1,x1,y0,z0,x1,y1,z0,x1,y1,z1,0.9f);       // right
  glEnd();
}
static void sphere(float x,float y,float z,float rad,float r,float g,float b){
  const int lat=10,lon=14;
  for(int i=0;i<lat;i++){
    float t0=PI*i/lat,t1=PI*(i+1)/lat;
    glBegin(GL_QUAD_STRIP);
    for(int j=0;j<=lon;j++){
      float p=2*PI*j/lon;
      bool dark=((i+j)%3==0);
      float sh=dark?0.25f:1.0f;
      glColor3f(r*sh,g*sh,b*sh);
      glVertex3f(x+rad*sinf(t0)*cosf(p),y+rad*cosf(t0),z+rad*sinf(t0)*sinf(p));
      glVertex3f(x+rad*sinf(t1)*cosf(p),y+rad*cosf(t1),z+rad*sinf(t1)*sinf(p));
    }
    glEnd();
  }
}
static void flatQuad(float x0,float z0,float x1,float z1,float y,float r,float g,float b){
  glColor3f(r,g,b); glBegin(GL_QUADS);
  glVertex3f(x0,y,z0);glVertex3f(x1,y,z0);glVertex3f(x1,y,z1);glVertex3f(x0,y,z1);glEnd();
}
// sun direction for cheap smooth shading
static float shadeOf(float nx,float ny,float nz){
  float d=nx*0.45f+ny*0.80f+nz*0.35f;
  return clampf(0.62f+0.48f*d,0.38f,1.12f);
}
static void ellipsoid(float x,float y,float z,float rx,float ry,float rz,float r,float g,float b,int lat=12,int lon=16){
  for(int i=0;i<lat;i++){
    float t0=PI*i/lat,t1=PI*(i+1)/lat;
    glBegin(GL_QUAD_STRIP);
    for(int j=0;j<=lon;j++){
      float ph=2*PI*j/lon;
      for(int k=0;k<2;k++){
        float t=k?t1:t0;
        float nx=sinf(t)*cosf(ph),ny=cosf(t),nz=sinf(t)*sinf(ph);
        float sh=shadeOf(nx,ny,nz);
        glColor3f(std::min(1.0f,r*sh),std::min(1.0f,g*sh),std::min(1.0f,b*sh));
        glVertex3f(x+rx*nx,y+ry*ny,z+rz*nz);
      }
    }
    glEnd();
  }
}
// vertical tapered cylinder, base at y0, elliptical cross-section (sx,sz scale)
static void cylY(float x,float y0,float z,float h,float rBot,float rTop,float r,float g,float b,float sx=1,float sz=1){
  const int seg=14;
  glBegin(GL_QUAD_STRIP);
  for(int j=0;j<=seg;j++){
    float ph=2*PI*j/seg, cx=cosf(ph), szz=sinf(ph);
    float sh=shadeOf(cx,0.25f,szz);
    glColor3f(std::min(1.0f,r*sh),std::min(1.0f,g*sh),std::min(1.0f,b*sh));
    glVertex3f(x+rBot*sx*cx,y0,z+rBot*sz*szz);
    glVertex3f(x+rTop*sx*cx,y0+h,z+rTop*sz*szz);
  }
  glEnd();
  // top cap
  glBegin(GL_TRIANGLE_FAN);
  float sh=shadeOf(0,1,0); glColor3f(std::min(1.0f,r*sh),std::min(1.0f,g*sh),std::min(1.0f,b*sh));
  glVertex3f(x,y0+h,z);
  for(int j=0;j<=seg;j++){ float ph=2*PI*j/seg;
    glVertex3f(x+rTop*sx*cosf(ph),y0+h,z+rTop*sz*sinf(ph)); }
  glEnd();
}
// limb segment hanging from origin down -Y, length len
static void limbSeg(float len,float rTop,float rBot,float r,float g,float b){
  cylY(0,-len,0,len,rBot,rTop,r,g,b);
  ellipsoid(0,0,0,rTop,rTop*0.9f,rTop,r,g,b,8,12);
  ellipsoid(0,-len,0,rBot,rBot*0.9f,rBot,r,g,b,8,12);
}
// pixel text on a vertical plane facing +z (for ad boards / jersey numbers)
static void textPlane(float cx,float cy,float cz,float sc,const std::string& t,float r,float g,float b,bool mirror=false){
  float totalW=t.size()*6*sc;
  glColor3f(r,g,b); glBegin(GL_QUADS);
  float curx=cx-totalW/2;
  for(char ch0:t){ char ch=toupper((unsigned char)ch0);
    auto it=FONT.find(ch);
    if(it!=FONT.end()) for(int row=0;row<7;row++) for(int col=0;col<5;col++)
      if(it->second[row][col]=='1'){
        float px=curx+(mirror?(4-col):col)*sc, py=cy+(6-row)*sc;
        glVertex3f(px,py,cz);glVertex3f(px+sc*0.92f,py,cz);
        glVertex3f(px+sc*0.92f,py+sc*0.92f,cz);glVertex3f(px,py+sc*0.92f,cz);
      }
    curx+=6*sc;
  }
  glEnd();
}

// ---------- game ----------
static const float PW=96, PH=60;          // pitch length (x) / width (z)
static const float GOAL_W=11, GOAL_H=2.6f;
static const int TEAM_N=11;               // 11v11 incl goalkeeper, 4-4-2
struct Player{
  float x=0,z=0,fx=1,fz=0,phase=0,speed=0;
  float hx=0,hz=0;                        // home position
  int team=0, role=0;                     // role 0 GK 1 DEF 2 MID 3 FWD
  float kickAnim=0, stealCd=0;
  bool active=true; int yellows=0;        // sent off when active=false
  float saveCd=0, reactCd=0, noTouch=0; // cannot re-touch own pass/shot               // goalkeeper reaction delay / one roll per shot
};
struct Game{
  Player p[TEAM_N*2];
  float bx=0,bz=0,bvx=0,bvz=0,by=0.35f,bvy=0;
  int owner=-1, controlled=9, score[2]={0,0};
  float clock=0, matchLen=180, stateT=0, passLock=0, shotCd=0;
  int state=0; // 0 menu 1 play 2 goalpause 3 fulltime 4 help 5 pause 6 setpiece 7 halftime
  std::string banner; float bannerT=0;
  int lastScorer=-1;
  // rules
  int lastTouch=0;                        // team that last touched the ball
  int pendingOffside=-1;                  // receiver who was offside at pass time
  bool noOffsideNext=false;               // throw-in / corner / goal kick: no offside
  int setKind=0,setTeam=0,setTaker=-1;    // 1 throw 2 corner 3 goalkick 4 freekick 5 penalty
  float setT=0,setX=0,setZ=0,foulCd=0;
  bool halfDone=false, penaltyLive=false;
  int cardShow=0; float cardT=0;          // 1 yellow 2 red (HUD + referee card)
  float refX=0,refZ=12,refFx=1,refFz=0,refPhase=0,refSpeed=0,ballSpin=0;
  int difficulty=0; // 0 Easy (default) 1 Normal 2 Hard
};
static Game G;
static float frand(float a,float b){ return a+(b-a)*(rand()/(float)RAND_MAX); }

static void formation(int team,int kickoffTeam){
  // home positions for team 0 (attacks +x); mirrored for team 1
  // 4-4-2: GK; LB CB CB RB; LM CM CM RM; ST ST (team 0 attacks +x)
  static const float hx[TEAM_N]={-45,-34,-36,-36,-34,-18,-20,-20,-18,-6,-6};
  static const float hz[TEAM_N]={0,-19,-6.5f,6.5f,19,-21,-7,7,21,-8,8};
  static const int role[TEAM_N]={0,1,1,1,1,2,2,2,2,3,3};
  for(int i=0;i<TEAM_N;i++){
    Player&pl=G.p[team*TEAM_N+i];
    float s=(team==0?1:-1);
    pl.team=team; pl.role=role[i];
    pl.hx=hx[i]*s; pl.hz=hz[i]*(team==0?1:-1);
    pl.x=pl.hx; pl.z=pl.hz; pl.fx=s; pl.fz=0; pl.speed=0; pl.kickAnim=0; pl.stealCd=0;
    if(!pl.active){ pl.x=(team*4-2); pl.z=PH/2+5; }
  }
  if(kickoffTeam==team){
    Player&fw=G.p[team*TEAM_N+9];
    fw.x=-1.2f*(team==0?1:-1); fw.z=0;
  }
}
static void kickoff(int kickoffTeam){
  formation(0,kickoffTeam); formation(1,kickoffTeam);
  G.bx=0;G.bz=0;G.bvx=0;G.bvz=0;G.by=0.35f;G.bvy=0;
  G.owner=kickoffTeam*TEAM_N+9; G.lastTouch=kickoffTeam; G.pendingOffside=-1;
  G.controlled=9; G.passLock=0.5f;
}
static void startMatch(){
  G.score[0]=G.score[1]=0; G.clock=0; G.state=1;
  G.halfDone=false; G.pendingOffside=-1; G.penaltyLive=false; G.cardShow=0; G.cardT=0;
  for(auto&pl:G.p){ pl.active=true; pl.yellows=0; }
  G.refX=0; G.refZ=12;
  kickoff(0); playSnd("whistle",0.7f); playSnd("kickoff");
  G.banner="KICK OFF"; G.bannerT=2;
}
static int nearestOpp(int idx,float& dOut){
  int best=-1; float bd=1e9;
  for(int i=0;i<TEAM_N*2;i++){ if(G.p[i].team==G.p[idx].team||!G.p[i].active) continue;
    float d=dist2(G.p[i].x,G.p[i].z,G.p[idx].x,G.p[idx].z);
    if(d<bd){bd=d;best=i;} }
  dOut=bd; return best;
}
static void giveBall(int idx){ G.owner=idx; G.bvx=G.bvz=0; G.lastTouch=G.p[idx].team; }
static bool isOffsidePos(int receiver); // defined with the rules below
static void shootBall(int idx,float power){
  Player&pl=G.p[idx];
  float gx=(pl.team==0?PW/2:-PW/2);
  float gz;
  if(idx==G.controlled && pl.team==0){
    // aim assist: pick the corner away from the goalkeeper, small spread
    float gkz=G.p[TEAM_N].z;
    float corner=(gkz>0?-1:1)*(GOAL_W/2-1.6f);
    float spread=(G.difficulty==0?1.1f:(G.difficulty==1?1.3f:2.0f));
    gz=clampf(corner+frand(-spread,spread),-GOAL_W/2+0.5f,GOAL_W/2-0.5f);
    power*= (G.difficulty==0?1.18f:1.08f);
  } else {
    gz=clampf(G.bz*0.3f+frand(-3.5f,3.5f),-GOAL_W/2+0.6f,GOAL_W/2-0.6f);
  }
  float dx=gx-G.bx,dz=gz-G.bz,d=len2(dx,dz);
  G.bvx=dx/d*power; G.bvz=dz/d*power;
  G.bvy=power*((idx==G.controlled&&pl.team==0)?0.065f:0.14f); // flatter, on-target human shots
  G.owner=-1; G.shotCd=0.6f; G.passLock=std::max(G.passLock,0.22f); pl.noTouch=0.45f; pl.kickAnim=0.35f; G.lastTouch=pl.team; G.pendingOffside=-1;
  playSnd("kick",0.9f);
  if(pl.team==0) playSnd("shot",0.8f);
}
static void passBall(int idx,float dirx,float dirz){
  Player&pl=G.p[idx];
  int best=-1; float bs=-1e9;
  for(int i=0;i<TEAM_N*2;i++){ if(i==idx||G.p[i].team!=pl.team||G.p[i].role==0||!G.p[i].active) continue;
    float dx=G.p[i].x-pl.x,dz=G.p[i].z-pl.z,d=len2(dx,dz)+0.001f;
    float score=(dx/d)*dirx+(dz/d)*dirz - d*0.012f;
    if(score>bs){bs=score;best=i;}
  }
  if(best<0) return;
  float tx=G.p[best].x+G.p[best].fx*1.5f, tz=G.p[best].z+G.p[best].fz*1.5f;
  float dx=tx-G.bx,dz=tz-G.bz,d=len2(dx,dz);
  float sp=clampf(d*1.5f,13,26);
  G.bvx=dx/d*sp; G.bvz=dz/d*sp; G.bvy=0;
  G.owner=-1; G.passLock=0.25f; pl.noTouch=0.4f; pl.kickAnim=0.3f; G.lastTouch=pl.team;
  G.pendingOffside=(!G.noOffsideNext && isOffsidePos(best))?best:-1;
  G.noOffsideNext=false;
  if(pl.team==0) G.controlled=best;
  playSnd("kick",0.6f);
}
static bool checkGoal(){
  if(fabsf(G.bz)<GOAL_W/2 && G.by<GOAL_H){
    if(G.bx>PW/2+0.15f) return true;
    if(G.bx<-PW/2-0.15f) return true;
  }
  return false;
}
static void onGoal(){
  int scorer=(G.bx>0?0:1);
  G.score[scorer]++; G.lastScorer=scorer;
  G.state=2; G.stateT=3.2f;
  G.banner=(scorer==0?"GOAL FOR PORAG!":"GOAL FOR VISITORS");
  G.bannerT=3.2f;
  playSnd("whistle",0.8f); playSnd("crowd");
  playSnd(scorer==0?"goal":"conceded");
}
static void movePlayer(Player&pl,float tx,float tz,float maxSp,float dt){
  float dx=tx-pl.x,dz=tz-pl.z,d=len2(dx,dz);
  if(d<0.4f){ pl.speed*=0.8f; return; }
  float sp=std::min(maxSp,d*2.2f);
  pl.x+=dx/d*sp*dt; pl.z+=dz/d*sp*dt;
  pl.x=clampf(pl.x,-PW/2+0.6f,PW/2-0.6f); pl.z=clampf(pl.z,-PH/2+0.6f,PH/2-0.6f);
  pl.fx=dx/d; pl.fz=dz/d; pl.speed=sp;
  pl.phase+=dt*sp*1.7f;
}

// ---------- football rules ----------
static bool isOffsidePos(int receiver){
  const Player&pl=G.p[receiver];
  if(!pl.active) return false;
  float dir=(pl.team==0?1:-1);
  if(pl.x*dir<=0) return false;                    // in own half: never offside
  if(pl.x*dir<=G.bx*dir) return false;             // behind the ball: onside
  // second-last opponent (including goalkeeper)
  float last=-1e9,second=-1e9;
  for(int i=0;i<TEAM_N*2;i++){ if(G.p[i].team==pl.team||!G.p[i].active) continue;
    float v=G.p[i].x*dir;
    if(v>last){second=last;last=v;} else if(v>second){second=v;}
  }
  return pl.x*dir>second+0.05f;
}
static int nearestActive(int team,float x,float z,bool includeGK){
  int best=-1; float bd=1e9;
  for(int i=0;i<TEAM_N*2;i++){ Player&pl=G.p[i];
    if(pl.team!=team||!pl.active||(!includeGK&&pl.role==0)) continue;
    float d=dist2(pl.x,pl.z,x,z); if(d<bd){bd=d;best=i;} }
  return best;
}
static void startSetPiece(int kind,int team,float x,float z,const char* banner,const char* voice){
  G.setKind=kind; G.setTeam=team; G.setX=x; G.setZ=z; G.setT=1.5f;
  G.state=6; G.owner=-1; G.pendingOffside=-1; G.penaltyLive=false;
  G.bx=x; G.bz=z; G.bvx=G.bvz=0; G.by=0.35f; G.bvy=0;
  G.banner=banner; G.bannerT=2.2f;
  playSnd("whistle",0.7f);
  if(voice) playSnd(voice,0.9f);
  G.setTaker=nearestActive(team,x,z,kind==3);
  if(G.setTaker>=0){
    Player&tk=G.p[G.setTaker];
    float dir=(team==0?1:-1);
    tk.x=clampf(x-dir*1.1f,-PW/2+0.6f,PW/2-0.6f);
    tk.z=clampf(z,-PH/2+0.6f,PH/2-0.6f);
    tk.fx=dir; tk.fz=0;
    if(team==0) G.controlled=G.setTaker;
  }
}
static void executeSetPiece(){
  int team=G.setTeam, taker=G.setTaker;
  float dir=(team==0?1:-1);
  G.state=1; G.passLock=0.3f;
  if(taker<0) return;
  if(team==0){
    // user takes it: give control of the ball
    giveBall(taker); G.controlled=taker;
    G.noOffsideNext=(G.setKind==1||G.setKind==2||G.setKind==3);
    if(G.setKind==5){ G.penaltyLive=true; G.banner="PENALTY - SPACE TO SHOOT"; G.bannerT=2.5f; }
    else { G.banner="X PASS - SPACE SHOOT"; G.bannerT=1.8f; }
    return;
  }
  // AI takes it
  giveBall(taker);
  switch(G.setKind){
    case 1: // throw-in: pass infield
      G.noOffsideNext=true; passBall(taker,dir*0.4f,(G.setZ>0?-1:1)); break;
    case 2: { // corner: cross into the box
      float tx=dir*(PW/2-8), tz=frand(-4,4);
      float dx=tx-G.bx,dz=tz-G.bz,d=len2(dx,dz);
      G.bvx=dx/d*20; G.bvz=dz/d*20; G.bvy=6.5f; G.owner=-1;
      G.lastTouch=team; G.noOffsideNext=true; G.p[taker].kickAnim=0.35f;
      playSnd("kick",0.7f); break; }
    case 3: // goal kick: long ball upfield
      G.noOffsideNext=true; passBall(taker,dir,frand(-0.3f,0.3f));
      G.bvx*=1.35f; G.bvz*=1.35f; G.bvy=5; break;
    case 5: // penalty
      shootBall(taker,27); break;
    default: { // free kick
      float dGoal=dist2(G.bx,G.bz,dir*PW/2,0);
      if(dGoal<27) shootBall(taker,clampf(30-dGoal*0.25f,18,29));
      else passBall(taker,dir,frand(-0.4f,0.4f));
      break; }
  }
}
static void commitFoul(int fouler,int victim){
  if(G.foulCd>0||G.state!=1) return;
  G.foulCd=2.5f;
  Player&f=G.p[fouler];
  float fx=G.bx,fz=G.bz;
  // card decision: hard fouls get booked
  int roll=rand()%100;
  bool red=false,yellow=false;
  if(roll<6) red=true; else if(roll<42) yellow=true;
  if(yellow){ f.yellows++; if(f.yellows>=2) red=true; }
  if(red){
    f.active=false; G.cardShow=2; G.cardT=2.6f;
    G.banner="RED CARD!"; playSnd("red",0.9f);
    if(G.controlled==fouler){
      int nb=nearestActive(0,G.bx,G.bz,false);
      if(nb>=0) G.controlled=nb;
    }
    f.x=0; f.z=PH/2+5;
  } else if(yellow){
    G.cardShow=1; G.cardT=2.6f; playSnd("yellow",0.9f);
  }
  // penalty if the fouler fouled inside his own penalty box
  bool inOwnBox=(f.team==0)?(fx<-PW/2+13&&fabsf(fz)<15):(fx>PW/2-13&&fabsf(fz)<15);
  int vteam=G.p[victim].team;
  if(inOwnBox){
    float dir=(vteam==0?1:-1);
    startSetPiece(5,vteam,dir*(PW/2-9),0,"PENALTY KICK!","penalty");
    if(red) G.banner="RED CARD - PENALTY!";
    else if(yellow) G.banner="YELLOW CARD - PENALTY!";
  } else {
    startSetPiece(4,vteam,clampf(fx,-PW/2+2,PW/2-2),clampf(fz,-PH/2+2,PH/2-2),
                  yellow?"YELLOW CARD - FREE KICK":(red?"RED CARD - FREE KICK":"FOUL - FREE KICK"),
                  "foul");
  }
  G.bannerT=2.6f;
}
// returns true if the ball went out and a set piece was started
static bool checkOutOfBounds(){
  if(fabsf(G.bz)>PH/2+0.25f){ // throw-in
    int team=1-G.lastTouch;
    startSetPiece(1,team,clampf(G.bx,-PW/2+2,PW/2-2),(G.bz>0?1:-1)*(PH/2-0.5f),
                  team==0?"THROW-IN FOR PORAG":"THROW-IN FOR VISITORS","throwin");
    return true;
  }
  if(fabsf(G.bx)>PW/2+0.25f){
    if(fabsf(G.bz)<GOAL_W/2 && G.by<GOAL_H) return false; // in the net: goal, not out
    int attacking=(G.bx>0?0:1);
    float sx=(G.bx>0?1:-1), sz=(G.bz>=0?1:-1);
    if(G.lastTouch==attacking){ // goal kick
      int team=1-attacking;
      startSetPiece(3,team,sx*(PW/2-5),sz*6,
                    team==0?"GOAL KICK FOR PORAG":"GOAL KICK FOR VISITORS","goalkick");
    } else { // corner kick
      startSetPiece(2,attacking,sx*(PW/2-0.9f),sz*(PH/2-0.9f),
                    attacking==0?"CORNER FOR PORAG":"CORNER FOR VISITORS","corner");
    }
    return true;
  }
  return false;
}

struct Input{ float mx=0,mz=0; bool sprint=false,pass=false,shoot=false,switchP=false,tackle=false; };
static void updateReferee(float dt){
  float tx=clampf(G.bx-9,-PW/2+3,PW/2-3), tz=clampf(G.bz+11,-PH/2+3,PH/2-3);
  float dx=tx-G.refX,dz=tz-G.refZ,d=len2(dx,dz);
  if(d>1.2f){
    float sp=std::min(9.0f,d*1.6f);
    G.refX+=dx/d*sp*dt; G.refZ+=dz/d*sp*dt;
    G.refFx=dx/d; G.refFz=dz/d; G.refSpeed=sp; G.refPhase+=dt*sp*1.7f;
  } else {
    G.refSpeed*=0.8f;
    float bx2=G.bx-G.refX,bz2=G.bz-G.refZ,bd=len2(bx2,bz2)+0.001f;
    G.refFx=bx2/bd; G.refFz=bz2/bd;
  }
}
static void updateGame(float dt,const Input& in){
  if(G.bannerT>0) G.bannerT-=dt;
  if(G.cardT>0) G.cardT-=dt;
  if(G.foulCd>0) G.foulCd-=dt;
  G.ballSpin+=dt*len2(G.bvx,G.bvz)*1.4f;
  if(G.state==6){ // set piece: players take positions, then play restarts
    G.setT-=dt;
    updateReferee(dt);
    for(int i=0;i<TEAM_N*2;i++){
      Player&pl=G.p[i]; if(!pl.active) continue;
      if(i==G.setTaker){ pl.speed=0; continue; }
      float tx,tz;
      if(G.setKind==5){ // penalty: everyone else outside the box
        float dir=(G.setTeam==0?1:-1);
        if(pl.role==0&&pl.team!=G.setTeam){ tx=dir*(PW/2-0.8f); tz=0; }
        else { tx=dir*(PW/2-16)+(i%3)*2.5f; tz=(i%5-2)*5.0f; }
      } else {
        tx=pl.hx+G.setX*0.45f; tz=pl.hz+G.setZ*0.25f;
        float d=dist2(tx,tz,G.setX,G.setZ);
        if(d<8){ float a=atan2f(tz-G.setZ,tx-G.setX);
          tx=G.setX+cosf(a)*8.5f; tz=G.setZ+sinf(a)*8.5f; }
      }
      movePlayer(pl,clampf(tx,-PW/2+1,PW/2-1),clampf(tz,-PH/2+1,PH/2-1),8.5f,dt);
    }
    if(G.setT<=0) executeSetPiece();
    return;
  }
  if(G.state==7){ // half time
    G.stateT-=dt;
    if(G.stateT<=0){ G.state=1; kickoff(1); playSnd("whistle",0.7f);
      G.banner="SECOND HALF"; G.bannerT=2; }
    return;
  }
  if(G.state==2){ G.stateT-=dt;
    // celebrate: scorers jump
    for(auto&pl:G.p) if(pl.team==G.lastScorer) pl.phase+=dt*8;
    if(G.stateT<=0){ if(G.clock>=G.matchLen){G.state=3;playSnd("fulltime");playSnd("whistle");}
      else { G.state=1; kickoff(1-G.lastScorer); playSnd("whistle",0.6f);} }
    return;
  }
  if(G.state!=1) return;
  G.clock+=dt;
  updateReferee(dt);
  if(!G.halfDone && G.clock>=G.matchLen/2){
    G.halfDone=true; G.state=7; G.stateT=3.0f;
    G.banner="HALF TIME"; G.bannerT=3.0f;
    playSnd("whistle"); playSnd("halftime");
    return;
  }
  if(G.clock>=G.matchLen){ G.state=3; playSnd("whistle"); playSnd("fulltime"); return; }
  if(G.passLock>0)G.passLock-=dt;
  if(G.shotCd>0)G.shotCd-=dt;
  for(auto&pl:G.p){ if(pl.kickAnim>0)pl.kickAnim-=dt; if(pl.stealCd>0)pl.stealCd-=dt; if(pl.saveCd>0)pl.saveCd-=dt; if(pl.reactCd>0)pl.reactCd-=dt; if(pl.noTouch>0)pl.noTouch-=dt; }

  // --- controlled player ---
  Player& cp=G.p[G.controlled];
  if(in.switchP){
    float bd=1e9; int best=G.controlled;
    for(int i=1;i<TEAM_N;i++){ if(!G.p[i].active) continue; float d=dist2(G.p[i].x,G.p[i].z,G.bx,G.bz);
      if(d<bd){bd=d;best=i;} }
    G.controlled=best;
  }
  {
    float m=len2(in.mx,in.mz);
    if(m>0.1f){
      float sp=in.sprint?11.5f:7.8f;
      if(G.owner==G.controlled) sp*=0.92f;
      cp.x+=in.mx/m*sp*dt; cp.z+=in.mz/m*sp*dt;
      cp.fx=in.mx/m; cp.fz=in.mz/m; cp.speed=sp; cp.phase+=dt*sp*1.7f;
    } else cp.speed*=0.7f;
    cp.x=clampf(cp.x,-PW/2+0.6f,PW/2-0.6f);
    cp.z=clampf(cp.z,-PH/2+0.6f,PH/2-0.6f);
  }
  if(G.owner==G.controlled){
    if(in.pass && !G.penaltyLive) passBall(G.controlled,cp.fx,cp.fz);
    else if(in.shoot || (in.pass&&G.penaltyLive)){
      G.penaltyLive=false;
      float d=dist2(cp.x,cp.z,PW/2,0);
      shootBall(G.controlled,clampf(33-d*0.25f,20,33));
    }
  } else if(in.shoot && G.owner<0 && dist2(cp.x,cp.z,G.bx,G.bz)<2.4f){
    // first-time shot on a loose ball
    giveBall(G.controlled);
    float d=dist2(cp.x,cp.z,PW/2,0);
    shootBall(G.controlled,clampf(33-d*0.25f,20,33));
  } else if(in.shoot && G.owner!=G.controlled){
    cp.kickAnim=0.3f; // swing feedback even without the ball
    if(G.bannerT<=0){ G.banner="GET THE BALL, THEN SPACE TO SHOOT"; G.bannerT=1.2f; }
  }
  if(in.tackle && G.owner>=0 && G.p[G.owner].team==1){
    if(dist2(cp.x,cp.z,G.p[G.owner].x,G.p[G.owner].z)<2.0f && cp.stealCd<=0){
      cp.kickAnim=0.3f; cp.stealCd=0.8f;
      int victim=G.owner;
      float behind=cp.fx*G.p[victim].fx+cp.fz*G.p[victim].fz; // >0 tackling from behind
      int foulChance=(behind>0.3f?34:18);
      if(rand()%100<foulChance){ commitFoul(G.controlled,victim); return; }
      if(rand()%100<65){ giveBall(G.controlled); playSnd("kick",0.5f); }
      else { G.bvx=frand(-6,6); G.bvz=frand(-6,6); G.owner=-1; G.lastTouch=0; }
    }
  }

  // --- AI players ---
  int ownerTeam=(G.owner>=0?G.p[G.owner].team:-1);
  for(int i=0;i<TEAM_N*2;i++){
    if(i==G.controlled) continue;
    Player&pl=G.p[i];
    if(!pl.active) continue;
    float atkX=(pl.team==0?PW/2:-PW/2);
    float defX=-atkX;
    if(pl.role==0){ // goalkeeper
      float gx=defX+(pl.team==0?2.2f:-2.2f);
      float gz=clampf(G.bz*0.55f,-GOAL_W/2+0.5f,GOAL_W/2-0.5f);
      // rush loose ball close to goal
      if(G.owner<0 && dist2(pl.x,pl.z,G.bx,G.bz)<9 && fabsf(G.bx-defX)<13)
        movePlayer(pl,G.bx,G.bz,9.5f,dt);
      else movePlayer(pl,gx,gz,(pl.team==1&&G.difficulty==0)?7.6f:8.5f,dt);
      pl.fx=(pl.team==0?1:-1); pl.fz=0;
      if(G.owner==i){ // GK distributes
        static float gkT=0; gkT+=dt;
        if(gkT>0.9f){ gkT=0; passBall(i,pl.fx,frand(-0.4f,0.4f)); }
      }
      continue;
    }
    if(G.owner==i){ // AI dribbling (opponent, or teammate briefly)
      float dGoal=dist2(pl.x,pl.z,atkX,0);
      float od; int opp=nearestOpp(i,od);
      float tx=atkX, tz=clampf(pl.z*0.4f,-8,8);
      if(od<5 && opp>=0){ // evade
        tz=pl.z+(pl.z>G.p[opp].z?7:-7);
      }
      movePlayer(pl,tx,tz,pl.team==1?(G.difficulty==0?7.9f:8.6f):7.6f,dt);
      if(pl.team==1){
        if(dGoal<23 && G.shotCd<=0) shootBall(i,clampf(29-dGoal*0.3f,16,28));
        else if(od<3.2f && rand()%100<2) passBall(i,pl.fx,pl.fz);
      } else {
        // teammate with ball: pass back to controlled soon
        if(rand()%100<3) passBall(i,cp.x-pl.x,cp.z-pl.z);
      }
      continue;
    }
    // off-ball positioning
    float roleShift=(pl.role==1?0.30f:(pl.role==2?0.42f:0.48f));
    float tx=pl.hx+G.bx*roleShift, tz=pl.hz*0.92f+G.bz*0.16f;
    bool myTeamHas=(ownerTeam==pl.team);
    bool chase=false;
    if(G.owner<0){
      // nearest two of each team chase loose ball
      int rank=0; float myd=dist2(pl.x,pl.z,G.bx,G.bz);
      for(int j=0;j<TEAM_N*2;j++) if(G.p[j].team==pl.team&&G.p[j].role>0&&j!=G.controlled&&G.p[j].active)
        if(dist2(G.p[j].x,G.p[j].z,G.bx,G.bz)<myd) rank++;
      chase=(rank<2);
    } else if(!myTeamHas){
      int rank=0; float myd=dist2(pl.x,pl.z,G.bx,G.bz);
      for(int j=0;j<TEAM_N*2;j++) if(G.p[j].team==pl.team&&G.p[j].role>0&&j!=G.controlled&&G.p[j].active)
        if(dist2(G.p[j].x,G.p[j].z,G.bx,G.bz)<myd) rank++;
      chase=(rank<2);
      if(chase && dist2(pl.x,pl.z,G.p[G.owner].x,G.p[G.owner].z)<1.7f && pl.stealCd<=0){
        pl.stealCd=1.1f; pl.kickAnim=0.3f;
        int victim=G.owner;
        if(rand()%100<16){ commitFoul(i,victim); return; }
        int chance=(pl.team==1?(G.difficulty==0?24:(G.difficulty==1?36:46)):30);
        if(rand()%100<chance){ giveBall(i); if(pl.team==0)G.controlled=i; }
      }
    } else {
      tx+= (pl.team==0?1:-1)*(pl.role==3?6:(pl.role==2?5:3)); // push up in attack
    }
    if(chase) movePlayer(pl,G.bx,G.bz,pl.team==1?(G.difficulty==0?8.4f:9.2f):8.8f,dt);
    else movePlayer(pl,tx,tz,7.2f,dt);
    pl.x=clampf(pl.x,-PW/2+0.6f,PW/2-0.6f);
    pl.z=clampf(pl.z,-PH/2+0.6f,PH/2-0.6f);
  }

  // --- ball ---
  if(G.owner>=0){
    Player&o=G.p[G.owner];
    float tx=o.x+o.fx*0.95f, tz=o.z+o.fz*0.95f;
    G.bx+=(tx-G.bx)*std::min(1.0f,dt*14);
    G.bz+=(tz-G.bz)*std::min(1.0f,dt*14);
    G.by=0.35f; G.bvy=0;
    if(checkOutOfBounds()) return;
  } else {
    G.bx+=G.bvx*dt; G.bz+=G.bvz*dt;
    G.by+=G.bvy*dt; G.bvy-=18*dt;
    if(G.by<0.35f){ G.by=0.35f; G.bvy=(G.bvy<-2?-G.bvy*0.45f:0); }
    float fr=expf(-0.85f*dt); G.bvx*=fr; G.bvz*=fr;
    if(checkGoal()){ onGoal(); return; }
    if(checkOutOfBounds()) return;
    // posts
    for(int s=-1;s<=1;s+=2) for(int e=-1;e<=1;e+=2){
      float px=s*PW/2,pz=e*GOAL_W/2;
      if(dist2(G.bx,G.bz,px,pz)<0.45f && G.by<GOAL_H){ G.bvx=-G.bvx*0.7f; G.bx+=G.bvx*dt*2; playSnd("kick",0.4f); }
    }
    // pickup / save
    float bsp=len2(G.bvx,G.bvz);
    if(G.passLock<=0){
      for(int i=0;i<TEAM_N*2;i++){
        Player&pl=G.p[i];
        if(!pl.active||pl.noTouch>0) continue;
        float d=dist2(pl.x,pl.z,G.bx,G.bz);
        float reach=(pl.role==0?((pl.team==1&&G.difficulty==0)?1.65f:1.9f):1.15f);
        if(pl.role==0&&pl.team==1&&bsp>14&&pl.reactCd<=0&&d<8){
          pl.reactCd=1.4f; // one reaction roll per shot
          int whiff=(G.difficulty==0?15:(G.difficulty==1?20:6));
          if(rand()%100<whiff) pl.saveCd=0.55f; // keeper beaten by pace/placement
        }
        if(d<reach && G.by<2.2f && !(pl.role==0&&pl.saveCd>0)){
          if(pl.role==0 && bsp>13){ // save: parry away
            G.bvx=(pl.team==0?1:-1)*frand(7,12); G.bvz=frand(-9,9); G.bvy=4;
            pl.kickAnim=0.4f; G.lastTouch=pl.team; G.pendingOffside=-1;
            playSnd("save",0.85f); playSnd("crowd",0.5f);
            G.passLock=0.35f;
          } else if(bsp<20 || pl.role==0){ // fast shots beat outfield blocks
            if(i==G.pendingOffside){ // offside! free kick to the other team
              G.pendingOffside=-1;
              startSetPiece(4,1-pl.team,clampf(G.bx,-PW/2+2,PW/2-2),
                            clampf(G.bz,-PH/2+2,PH/2-2),"OFFSIDE! FREE KICK","offside");
              return;
            }
            if(G.pendingOffside>=0 && pl.team!=G.p[G.pendingOffside].team)
              G.pendingOffside=-1;
            giveBall(i);
            if(pl.team==0 && pl.role>0) G.controlled=i;
          }
          break;
        }
      }
    }
  }
}


// ---------- TV broadcast camera ----------
struct Cam{ float x=0,y=26,z=48,tx=0,ty=0,tz=-4,fov=56; int mode=0; bool init=false; };
static Cam CAM; // mode 0 Broadcast 1 Wide 2 Close
static const char* camModeName(){ return CAM.mode==0?"BROADCAST":(CAM.mode==1?"WIDE":"CLOSE"); }
static float camLerp(float a,float b,float rate,float dt){
  return a+(b-a)*(1.0f-expf(-rate*dt));
}
static void updateCamera(float t,float dt,bool snap=false){
  float ex,ey,ez,tx,ty,tz,fov=56;
  if(G.state==0||G.state==4){
    // menu: slow orbit around the stadium
    float a=t*0.07f;
    ex=sinf(a)*58; ey=27+sinf(t*0.11f)*3; ez=cosf(a)*58;
    tx=0; ty=1; tz=0; fov=54;
    if(snap||!CAM.init){ CAM.x=ex;CAM.y=ey;CAM.z=ez;CAM.tx=tx;CAM.ty=ty;CAM.tz=tz;CAM.fov=fov;CAM.init=true; return; }
    float r=1.2f;
    CAM.x=camLerp(CAM.x,ex,r,dt); CAM.y=camLerp(CAM.y,ey,r,dt); CAM.z=camLerp(CAM.z,ez,r,dt);
    CAM.tx=camLerp(CAM.tx,tx,r,dt); CAM.ty=camLerp(CAM.ty,ty,r,dt); CAM.tz=camLerp(CAM.tz,tz,r,dt);
    CAM.fov=camLerp(CAM.fov,fov,r,dt);
    return;
  }
  float zoomBase=(CAM.mode==1?1.28f:(CAM.mode==2?0.72f:1.0f));
  if(G.state==2){
    // goal celebration close-up: low camera near the goal / scorers
    float gx=(G.lastScorer==0?PW/2:-PW/2);
    float fx=clampf(G.bx,-PW/2+4,PW/2-4);
    ex=fx+(gx>0?-9:9); ey=6.5f; ez=clampf(G.bz+17,10,34);
    tx=fx; ty=1.2f; tz=G.bz*0.7f; fov=50;
  } else if(G.state==6){
    // set-piece camera: frame the taker and the target area
    float dir=(G.setTeam==0?1:-1);
    float focusX=G.setX+dir*(G.setKind==5?6:4);
    ex=clampf(G.setX*0.82f,-34,34); ey=15*zoomBase+3; ez=33*zoomBase;
    tx=focusX; ty=0.5f; tz=G.setZ*0.55f; fov=52;
  } else {
    // open play: follow ball with look-ahead, zoom by pitch zone
    float attack=(G.owner>=0?(G.p[G.owner].team==0?1:-1):(G.bvx>1?1:(G.bvx<-1?-1:0)));
    float focusX=G.bx+G.bvx*0.30f+attack*4.5f;
    float zone=fabsf(G.bx)/(PW/2);            // 0 midfield .. 1 at goal
    float dist=(50-15*zone)*zoomBase;         // zoom in near goals/box
    float height=(30-9*zone)*zoomBase;
    ex=clampf(focusX*0.78f,-36,36); ey=height; ez=dist;
    tx=clampf(focusX,-PW/2+2,PW/2-2); ty=0; tz=-5+G.bz*0.22f;
    fov=56-5*zone+(CAM.mode==1?4:0);
  }
  ex=clampf(ex,-40,40); ey=clampf(ey,5,38); ez=clampf(ez,14,60);
  if(snap||!CAM.init){ CAM.x=ex;CAM.y=ey;CAM.z=ez;CAM.tx=tx;CAM.ty=ty;CAM.tz=tz;CAM.fov=fov;CAM.init=true; return; }
  // smooth critically-damped style follow: no jitter, gentle pan/zoom
  CAM.x=camLerp(CAM.x,ex,2.6f,dt); CAM.y=camLerp(CAM.y,ey,1.8f,dt); CAM.z=camLerp(CAM.z,ez,1.8f,dt);
  CAM.tx=camLerp(CAM.tx,tx,3.2f,dt); CAM.ty=camLerp(CAM.ty,ty,2.5f,dt); CAM.tz=camLerp(CAM.tz,tz,2.5f,dt);
  CAM.fov=camLerp(CAM.fov,fov,1.6f,dt);
}

// ---------- rendering ----------
static void drawPlayer(const Player&pl,bool isControlled,float t,int idx=0,bool referee=false){
  float ang=atan2f(pl.fx,pl.fz)*180/PI;
  // soft elongated shadow
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  for(int layer=0;layer<2;layer++){
    float rad=layer?0.62f:0.85f;
    glColor4f(0,0.05f,0,layer?0.34f:0.16f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(pl.x+0.35f,0.03f+layer*0.005f,pl.z+0.22f);
    for(int i=0;i<=16;i++){float a=2*PI*i/16;
      glVertex3f(pl.x+0.35f+cosf(a)*rad,0.03f+layer*0.005f,pl.z+0.22f+sinf(a)*rad*0.72f);}
    glEnd();
  }
  glDisable(GL_BLEND);
  if(isControlled){
    glColor3f(1,0.85f,0.1f); glLineWidth(3); glBegin(GL_LINE_LOOP);
    for(int i=0;i<28;i++){float a=2*PI*i/28;glVertex3f(pl.x+cosf(a)*0.95f,0.06f,pl.z+sinf(a)*0.95f);}
    glEnd();
    glBegin(GL_TRIANGLES);
    glVertex3f(pl.x-0.35f,3.05f,pl.z);glVertex3f(pl.x+0.35f,3.05f,pl.z);glVertex3f(pl.x,2.65f,pl.z);
    glEnd();
  }
  // per-player variation
  static const float skins[6][3]={{0.98f,0.76f,0.60f},{0.88f,0.62f,0.44f},{0.72f,0.50f,0.35f},
                                  {0.58f,0.38f,0.26f},{0.44f,0.29f,0.20f},{0.80f,0.58f,0.42f}};
  static const float hairs[5][3]={{0.08f,0.06f,0.05f},{0.25f,0.15f,0.08f},{0.55f,0.38f,0.18f},
                                  {0.75f,0.62f,0.35f},{0.35f,0.10f,0.06f}};
  const float* skin=skins[(idx*2+pl.team)%6];
  const float* hair=hairs[(idx+pl.team*2)%5];
  int hairStyle=referee?0:(idx+pl.team)%5;      // 0 cap 1 mohawk 2 bald 3 long 4 curly
  float hScale=referee?1.30f:1.22f+((idx*37)%10)*0.014f;  // varied heights
  static const int numbers[TEAM_N]={1,4,5,6,8,9,10};
  int number=numbers[idx%TEAM_N];

  glPushMatrix();
  glTranslatef(pl.x,0,pl.z); glScalef(hScale,hScale,hScale);
  glRotatef(ang,0,1,0);
  float run=clampf(pl.speed/8,0,1.35f);
  float swing=sinf(pl.phase)*0.85f*run;
  float bob=fabsf(sinf(pl.phase))*0.07f*run;
  bool celebrating=(G.state==2 && pl.team==G.lastScorer && !referee);
  if(celebrating) bob=fabsf(sinf(t*7+pl.phase))*0.30f;
  float lean=run*0.16f; // forward lean while sprinting
  // kit colours: jersey, shorts, socks, trim
  float jr,jg,jb,sr,sg,sb,kr,kg,kb,tr,tg,tb;
  if(referee){ jr=0.10f;jg=0.10f;jb=0.12f; sr=0.08f;sg=0.08f;sb=0.08f; kr=0.08f;kg=0.08f;kb=0.08f; tr=0.95f;tg=0.80f;tb=0.10f; }
  else if(pl.role==0){ jr=0.98f;jg=0.78f;jb=0.08f; sr=0.10f;sg=0.10f;sb=0.12f; kr=0.10f;kg=0.10f;kb=0.10f; tr=0.10f;tg=0.10f;tb=0.10f; }
  else if(pl.team==0){ jr=0.04f;jg=0.52f;jb=0.28f; sr=0.96f;sg=0.96f;sb=0.96f; kr=0.04f;kg=0.45f;kb=0.25f; tr=1;tg=1;tb=1; }
  else { jr=0.82f;jg=0.10f;jb=0.14f; sr=0.07f;sg=0.07f;sb=0.28f; kr=0.82f;kg=0.10f;kb=0.14f; tr=1;tg=1;tb=1; }

  // ---- legs: thigh (shorts+skin), knee, shin (sock), boot ----
  for(int sd=-1;sd<=1;sd+=2){
    float sw=(sd<0?swing:-swing);
    bool kicking=(pl.kickAnim>0 && sd>0);
    if(kicking) sw=-1.25f;
    float knee=kicking?0.25f:clampf(-sw,0,1)*0.95f*run+0.08f;
    glPushMatrix();
    glTranslatef(sd*0.15f,1.02f+bob,0);
    glRotatef(sw*57.3f,1,0,0);
    limbSeg(0.30f,0.135f,0.115f,sr,sg,sb);                    // shorts leg
    glTranslatef(0,-0.30f,0);
    limbSeg(0.18f,0.105f,0.085f,skin[0],skin[1],skin[2]);     // thigh skin
    glTranslatef(0,-0.18f,0);
    glRotatef(-knee*57.3f,1,0,0);                             // knee bend
    limbSeg(0.40f,0.080f,0.058f,kr,kg,kb);                    // sock / shin
    glTranslatef(0,-0.42f,0.05f);
    // boot with toe and accent stripe
    box(0,-0.055f,0.03f,0.13f,0.09f,0.34f,0.07f,0.07f,0.09f);
    box(0,-0.02f,0.16f,0.135f,0.035f,0.10f,tr,tg,tb);
    glPopMatrix();
  }
  // ---- hips / shorts ----
  cylY(0,0.86f+bob,0,0.30f,0.27f,0.24f,sr,sg,sb,1.05f,0.72f);
  box(0,0.88f+bob,0.17f,0.40f,0.05f,0.03f,tr,tg,tb);          // shorts trim
  // ---- torso: tapered jersey with chest stripe + side panels ----
  glPushMatrix();
  glTranslatef(0,1.12f+bob,0); glRotatef(lean*57.3f,1,0,0);
  cylY(0,0,0,0.58f,0.235f,0.285f,jr,jg,jb,1.12f,0.66f);
  cylY(0,0.34f,0,0.10f,0.272f,0.282f,tr,tg,tb,1.13f,0.67f);   // chest band
  cylY(0,0.02f,0,0.05f,0.240f,0.245f,tr,tg,tb,1.13f,0.67f);   // hem
  ellipsoid(0,0.58f,0,0.30f,0.11f,0.19f,jr,jg,jb);            // shoulders
  if(!referee){ // shirt number on the back
    char nb[4]; snprintf(nb,sizeof(nb),"%d",number);
    textPlane(0,0.16f,-0.205f,0.052f,nb,tr,tg,tb,true);
  }
  // ---- arms: sleeve, elbow, forearm, hand ----
  for(int sd=-1;sd<=1;sd+=2){
    float sw=(sd<0?-swing:swing)*0.85f;
    float raise=0;
    if(celebrating) raise=2.75f;
    if(referee&&G.cardT>0&&sd>0) raise=2.9f;                  // referee shows the card
    glPushMatrix();
    glTranslatef(sd*0.33f,0.55f,0);
    glRotatef((raise?raise:sw)*57.3f,1,0,0);
    glRotatef(sd*(raise?0.25f:0.14f)*57.3f,0,0,1);
    limbSeg(0.26f,0.095f,0.080f,jr,jg,jb);                    // sleeve
    glTranslatef(0,-0.26f,0);
    glRotatef(-(raise?0.1f:0.55f+run*0.4f)*57.3f,1,0,0);      // elbow bend
    limbSeg(0.28f,0.068f,0.052f,skin[0],skin[1],skin[2]);     // forearm
    ellipsoid(0,-0.32f,0,0.055f,0.075f,0.055f,skin[0],skin[1],skin[2],8,10); // hand
    if(referee&&G.cardT>0&&sd>0){                             // the card itself
      float cr=G.cardShow==2?0.9f:0.98f, cg=G.cardShow==2?0.1f:0.85f, cb=0.08f;
      box(0,-0.42f,0.03f,0.16f,0.22f,0.02f,cr,cg,cb);
    }
    glPopMatrix();
  }
  // ---- neck + head with face ----
  cylY(0,0.62f,0,0.14f,0.075f,0.070f,skin[0]*0.92f,skin[1]*0.92f,skin[2]*0.92f);
  float hy=0.92f;
  ellipsoid(0,hy,0,0.155f,0.195f,0.165f,skin[0],skin[1],skin[2],14,18);   // head
  ellipsoid(0,hy-0.10f,0.045f,0.115f,0.10f,0.12f,skin[0],skin[1],skin[2],10,14); // jaw/cheeks
  ellipsoid(-0.155f,hy,0,0.035f,0.055f,0.045f,skin[0],skin[1],skin[2],8,10);     // ears
  ellipsoid( 0.155f,hy,0,0.035f,0.055f,0.045f,skin[0],skin[1],skin[2],8,10);
  ellipsoid(0,hy-0.02f,0.165f,0.032f,0.05f,0.04f,skin[0]*0.95f,skin[1]*0.95f,skin[2]*0.95f,8,10); // nose
  for(int sd=-1;sd<=1;sd+=2){ // eyes: white + pupil + brow
    ellipsoid(sd*0.062f,hy+0.035f,0.148f,0.030f,0.022f,0.018f,0.98f,0.98f,0.98f,8,10);
    ellipsoid(sd*0.062f,hy+0.035f,0.163f,0.014f,0.016f,0.010f,0.05f,0.04f,0.04f,8,10);
    box(sd*0.062f,hy+0.085f,0.150f,0.075f,0.016f,0.02f,hair[0],hair[1],hair[2]);
  }
  box(0,hy-0.115f,0.150f,0.075f,0.018f,0.02f,0.45f,0.22f,0.20f);          // mouth
  // hair styles
  if(hairStyle==0){ // cap
    ellipsoid(0,hy+0.075f,-0.025f,0.165f,0.145f,0.175f,hair[0],hair[1],hair[2],12,16);
  } else if(hairStyle==1){ // mohawk
    for(int i=0;i<5;i++) box(0,hy+0.16f,0.10f-i*0.055f,0.05f,0.13f,0.06f,hair[0],hair[1],hair[2]);
    ellipsoid(0,hy+0.10f,-0.03f,0.16f,0.10f,0.17f,hair[0],hair[1],hair[2],10,14);
  } else if(hairStyle==3){ // long hair
    ellipsoid(0,hy+0.07f,-0.03f,0.17f,0.15f,0.18f,hair[0],hair[1],hair[2],12,16);
    box(0,hy-0.28f,-0.14f,0.26f,0.42f,0.08f,hair[0],hair[1],hair[2]);
  } else if(hairStyle==4){ // curly
    for(int i=0;i<9;i++){
      float a=i*2.4f;
      ellipsoid(cosf(a)*0.10f,hy+0.13f+((i%3)*0.03f),sinf(a)*0.10f-0.02f,
                0.065f,0.065f,0.065f,hair[0],hair[1],hair[2],8,10);
    }
  } // style 2 = bald
  glPopMatrix(); // torso lean
  glPopMatrix();
}
static void drawGoal(float gx,int dir){
  float w=GOAL_W/2;
  // posts + crossbar (white boxes)
  box(gx,0,-w,0.18f,GOAL_H,0.18f,0.95f,0.95f,0.95f);
  box(gx,0, w,0.18f,GOAL_H,0.18f,0.95f,0.95f,0.95f);
  box(gx,GOAL_H-0.09f,0,0.18f,0.18f,GOAL_W,0.95f,0.95f,0.95f);
  // net: translucent back + sides
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(1,1,1,0.22f);
  float bx=gx+dir*2.2f;
  glBegin(GL_QUADS);
  glVertex3f(bx,0,-w);glVertex3f(bx,0,w);glVertex3f(bx,GOAL_H,w);glVertex3f(bx,GOAL_H,-w);
  glVertex3f(gx,GOAL_H,-w);glVertex3f(gx,GOAL_H,w);glVertex3f(bx,GOAL_H-0.5f,w);glVertex3f(bx,GOAL_H-0.5f,-w);
  glVertex3f(gx,0,-w);glVertex3f(bx,0,-w);glVertex3f(bx,GOAL_H-0.5f,-w);glVertex3f(gx,GOAL_H,-w);
  glVertex3f(bx,0,w);glVertex3f(gx,0,w);glVertex3f(gx,GOAL_H,w);glVertex3f(bx,GOAL_H-0.5f,w);
  glEnd();
  glColor4f(1,1,1,0.45f); glLineWidth(1); glBegin(GL_LINES);
  for(float gy=0.4f;gy<GOAL_H;gy+=0.45f){ glVertex3f(bx,gy,-w);glVertex3f(bx,gy,w); }
  for(float gz=-w+0.5f;gz<w;gz+=0.55f){ glVertex3f(bx,0,gz);glVertex3f(bx,GOAL_H,gz); }
  glEnd(); glDisable(GL_BLEND);
}
static void drawCrowd(float cx,float cy,float cz,float width,int n,float t,int seed,bool facingNear){
  srand(seed);
  glBegin(GL_QUADS);
  for(int i=0;i<n;i++){
    float x=cx+frand(-width/2,width/2);
    float row=(rand()%4);
    float y=cy+row*0.85f+fabsf(sinf(t*3+i*1.7f))*0.10f;
    float z=cz+(facingNear?1:-1)*row*0.8f;
    float r=frand(0.25f,1),g=frand(0.25f,1),b=frand(0.25f,1);
    glColor3f(r,g,b); // body
    glVertex3f(x,y,z);glVertex3f(x+0.42f,y,z);glVertex3f(x+0.42f,y+0.55f,z);glVertex3f(x,y+0.55f,z);
    glColor3f(0.85f,0.65f,0.48f); // head
    glVertex3f(x+0.09f,y+0.55f,z);glVertex3f(x+0.33f,y+0.55f,z);
    glVertex3f(x+0.33f,y+0.82f,z);glVertex3f(x+0.09f,y+0.82f,z);
  }
  glEnd();
}
static void drawFloodlight(float x,float z){
  cylY(x,0,z,17,0.28f,0.20f,0.35f,0.38f,0.42f);
  box(x,16.6f,z,3.4f,1.7f,0.35f,0.16f,0.18f,0.22f);
  for(int r=0;r<2;r++) for(int c=0;c<4;c++)
    ellipsoid(x-1.2f+c*0.8f,17.05f+r*0.75f,z+(z<0?0.25f:-0.25f),
              0.26f,0.26f,0.10f,1.0f,0.97f,0.82f,8,10);
  // light cone glow
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(1,0.98f,0.85f,0.05f);
  glBegin(GL_TRIANGLES);
  glVertex3f(x,17,z);
  glVertex3f(x*0.35f-9,0,z*0.25f);
  glVertex3f(x*0.35f+9,0,z*0.25f);
  glEnd(); glDisable(GL_BLEND);
}
static void drawPitch(float t){
  // mowing stripes with grass speckle
  for(int i=0;i<16;i++){
    float x0=-PW/2-7+i*(PW+14)/16, x1=-PW/2-7+(i+1)*(PW+14)/16;
    if(i%2) flatQuad(x0,-PH/2-7,x1,PH/2+7,0,0.115f,0.47f,0.18f);
    else flatQuad(x0,-PH/2-7,x1,PH/2+7,0,0.155f,0.58f,0.22f);
  }
  srand(777);
  glBegin(GL_QUADS);
  for(int i=0;i<1600;i++){
    float x=frand(-PW/2-5,PW/2+5), z=frand(-PH/2-5,PH/2+5);
    float g=frand(0.38f,0.72f);
    glColor3f(g*0.28f,g,g*0.36f);
    float sz=frand(0.15f,0.42f);
    glVertex3f(x,0.012f,z);glVertex3f(x+sz,0.012f,z);
    glVertex3f(x+sz,0.012f,z+sz*0.5f);glVertex3f(x,0.012f,z+sz*0.5f);
  }
  glEnd();
  // worn centre patch
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(0.55f,0.48f,0.28f,0.16f);
  glBegin(GL_TRIANGLE_FAN); glVertex3f(0,0.015f,0);
  for(int i=0;i<=20;i++){float a=2*PI*i/20;glVertex3f(cosf(a)*7,0.015f,sinf(a)*5);}
  glEnd(); glDisable(GL_BLEND);
  float y=0.025f,w=0.24f;
  auto line=[&](float x0,float z0,float x1,float z1){ flatQuad(x0,z0,x1,z1,y,0.97f,0.97f,0.97f); };
  line(-PW/2,-PH/2,PW/2,-PH/2+w); line(-PW/2,PH/2-w,PW/2,PH/2);
  line(-PW/2,-PH/2,-PW/2+w,PH/2); line(PW/2-w,-PH/2,PW/2,PH/2);
  line(-w/2,-PH/2,w/2,PH/2);
  glColor3f(0.97f,0.97f,0.97f); glLineWidth(3); glBegin(GL_LINE_LOOP);
  for(int i=0;i<56;i++){float a=2*PI*i/56;glVertex3f(cosf(a)*8.5f,y,sinf(a)*8.5f);}
  glEnd();
  flatQuad(-0.32f,-0.32f,0.32f,0.32f,y,0.97f,0.97f,0.97f);
  for(int s=-1;s<=1;s+=2){
    float gx=s*PW/2, ix=gx-s*13;
    line(std::min(gx,ix),-15,std::max(gx,ix),-15+w);
    line(std::min(gx,ix),15-w,std::max(gx,ix),15);
    line(ix-w/2,-15,ix+w/2,15);
    float ix2=gx-s*5;
    line(std::min(gx,ix2),-8,std::max(gx,ix2),-8+w);
    line(std::min(gx,ix2),8-w,std::max(gx,ix2),8);
    line(ix2-w/2,-8,ix2+w/2,8);
    flatQuad(gx-s*9-0.3f,-0.3f,gx-s*9+0.3f,0.3f,y,0.97f,0.97f,0.97f); // penalty spot
    // penalty arc
    glColor3f(0.97f,0.97f,0.97f); glBegin(GL_LINE_STRIP);
    for(int i=0;i<=20;i++){ float a=-0.95f+1.9f*i/20;
      glVertex3f(gx-s*9-s*cosf(a)*8.5f,y,sinf(a)*8.5f); }
    glEnd();
    // corner flags
    for(int e=-1;e<=1;e+=2){
      float fx=s*PW/2, fz=e*PH/2;
      cylY(fx,0,fz,1.7f,0.035f,0.035f,0.95f,0.85f,0.1f);
      glColor3f(0.9f,0.15f,0.15f); glBegin(GL_TRIANGLES);
      glVertex3f(fx,1.7f,fz);glVertex3f(fx,1.35f,fz);glVertex3f(fx-s*0.55f,1.55f,fz);
      glEnd();
    }
  }
  drawGoal(-PW/2,-1); drawGoal(PW/2,1);
  // ---- far stand with tiers, crowd, roof and banner ----
  for(int tier=0;tier<4;tier++){
    float z=-(PH/2+10+tier*3.4f), h=2.4f+tier*1.9f;
    box(0,0,z,PW+30,h,3.2f,0.20f+tier*0.04f,0.24f,0.40f);
    drawCrowd(0,h-0.5f,z+1.65f,PW+24,240,t,100+tier,true);
  }
  box(0,10.6f,-(PH/2+17),PW+34,0.5f,13,0.13f,0.16f,0.26f);           // roof
  box(0,8.9f,-(PH/2+10.6f),PW+30,1.7f,0.3f,0.04f,0.42f,0.24f);       // fascia
  textPlane(0,9.15f,-(PH/2+10.4f),0.16f,"PORAG FOOTBALL",1,1,1);
  // ---- end stands behind goals ----
  for(int s=-1;s<=1;s+=2){
    for(int tier=0;tier<3;tier++){
      float x=s*(PW/2+11+tier*3.4f), h=2.2f+tier*1.8f;
      box(x,0,0,3.2f,h,PH+16,0.22f+tier*0.04f,0.25f,0.38f);
    }
    srand(300+s);
    glBegin(GL_QUADS);
    for(int i=0;i<320;i++){
      float z=frand(-PH/2-6,PH/2+6), yy=frand(2.0f,6.2f);
      float x=s*(PW/2+9.3f);
      glColor3f(frand(0.25f,1),frand(0.25f,1),frand(0.25f,1));
      glVertex3f(x,yy,z);glVertex3f(x,yy,z+0.42f);
      glVertex3f(x,yy+0.55f,z+0.42f);glVertex3f(x,yy+0.55f,z);
    }
    glEnd();
  }
  // ---- ad boards with text, both sides ----
  const char* ads[4]={"PORAG","FOOTBALL","PORAG APPS","PLAY FAIR"};
  for(int s=-1;s<=1;s+=2){
    for(int i=0;i<8;i++){
      float x=-PW/2+5.5f+i*11;
      float cols[4][3]={{0.04f,0.45f,0.26f},{0.08f,0.22f,0.65f},{0.92f,0.92f,0.92f},{0.75f,0.10f,0.14f}};
      auto&c=cols[i%4];
      box(x,0,s*(PH/2+3.4f),10.7f,1.05f,0.25f,c[0],c[1],c[2]);
      if(s<0){ // far boards face the camera
        bool dark=(i%4==2);
        textPlane(x,0.28f,s*(PH/2+3.4f)+0.16f,0.085f,ads[i%4],
                  dark?0.08f:1,dark?0.08f:1,dark?0.08f:1);
      }
    }
  }
  drawFloodlight(-PW/2-9,-PH/2-9); drawFloodlight(PW/2+9,-PH/2-9);
  drawFloodlight(-PW/2-9,PH/2+12); drawFloodlight(PW/2+9,PH/2+12);
}

static int W=1280,H=720;
static bool g_closeCam=false;
static void begin2D(){
  glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
  glOrtho(0,W,H,0,-1,1);
  glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
  glDisable(GL_DEPTH_TEST);
}
static void end2D(){
  glEnable(GL_DEPTH_TEST);
  glMatrixMode(GL_PROJECTION); glPopMatrix();
  glMatrixMode(GL_MODELVIEW); glPopMatrix();
}
static void panel(float x,float y,float w,float h,float r,float g,float b,float a){
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r,g,b,a); glBegin(GL_QUADS);
  glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
  glDisable(GL_BLEND);
}
static void drawHUD(){
  begin2D();
  panel(18,16,710,54,0.04f,0.10f,0.08f,0.82f);
  char buf[128];
  int mm=(int)(G.clock/60), ss=(int)G.clock%60;
  snprintf(buf,sizeof(buf),"PORAG %d - %d VISITORS   %02d:%02d %s",G.score[0],G.score[1],mm,ss,
           G.halfDone?"2ND":"1ST");
  panel(24,24,26,40,0.04f,0.52f,0.28f,1);
  drawText(60,30,3.4f,buf,1,1,1);
  if(G.cardT>0){
    panel(W-90,20,44,62,G.cardShow==2?0.9f:0.98f,G.cardShow==2?0.1f:0.85f,0.08f,1);
    drawText(W-150,86,2.2f,G.cardShow==2?"RED":"YELLOW",1,1,1);
  }
  panel(14,H-42,880,32,0.04f,0.10f,0.08f,0.75f);
  drawText(20,H-34,2.2f,"WASD MOVE  SHIFT SPRINT  X PASS  SPACE/K SHOOT  C SWITCH  V CAMERA  P PAUSE",0.9f,0.95f,0.9f);
  if(G.bannerT>0 && !G.banner.empty()){
    panel(W/2-330,H/2-120,660,92,0.03f,0.25f,0.14f,0.88f);
    drawTextC(W/2,H/2-92,6.0f,G.banner,1,0.9f,0.25f);
  }
  if(G.state==3){
    panel(W/2-360,H/2-170,720,320,0.03f,0.12f,0.09f,0.94f);
    drawTextC(W/2,H/2-130,7,"FULL TIME",1,1,1);
    snprintf(buf,sizeof(buf),"PORAG %d - %d VISITORS",G.score[0],G.score[1]);
    drawTextC(W/2,H/2-50,5,buf,1,0.9f,0.3f);
    const char* res=G.score[0]>G.score[1]?"YOU WIN!":(G.score[0]<G.score[1]?"VISITORS WIN":"DRAW");
    drawTextC(W/2,H/2+20,5,res,0.6f,1,0.7f);
    drawTextC(W/2,H/2+95,3,"PRESS ENTER FOR MENU",0.9f,0.9f,0.9f);
  }
  if(G.state==5){
    panel(W/2-260,H/2-110,520,220,0.03f,0.12f,0.09f,0.94f);
    drawTextC(W/2,H/2-70,6,"PAUSED",1,1,1);
    drawTextC(W/2,H/2+10,3,"P RESUME    Q MENU",0.9f,0.9f,0.9f);
  }
  end2D();
}
static void drawMenu(){
  begin2D();
  panel(0,0,W,H,0.02f,0.14f,0.08f,0.55f);
  drawTextC(W/2,110,11,"PORAG FOOTBALL",1,1,1);
  drawTextC(W/2,215,3.2f,"3D FOOTBALL - PORAG VS VISITORS - 11 V 11",0.75f,1,0.85f);
  panel(W/2-330,300,660,250,0.03f,0.10f,0.07f,0.9f);
  if(G.state==4){
    drawTextC(W/2,325,4,"CONTROLS",1,0.9f,0.3f);
    const char* lines[]={"WASD / ARROWS - MOVE","SHIFT - SPRINT","X - PASS / TACKLE (CAN FOUL!)","SPACE / K / L - SHOOT (AIM ASSIST)","C - SWITCH PLAYER","V - CAMERA: BROADCAST / WIDE / CLOSE","D - DIFFICULTY  1/2/3 - MATCH TIME","P - PAUSE"};
    for(int i=0;i<8;i++) drawTextC(W/2,368+i*25,2.8f,lines[i],1,1,1);
    drawTextC(W/2,575,3,"PRESS ENTER TO GO BACK",0.8f,0.9f,0.8f);
  } else {
    drawTextC(W/2,330,4.5f,"ENTER - PLAY MATCH",0.6f,1,0.7f);
    char mb[96];
    const char* dn=G.difficulty==0?"EASY":(G.difficulty==1?"NORMAL":"HARD");
    snprintf(mb,sizeof(mb),"D - DIFFICULTY: %s",dn);
    drawTextC(W/2,392,4.0f,mb,1,0.92f,0.45f);
    snprintf(mb,sizeof(mb),"1/2/3 - MATCH: %d MIN",(int)(G.matchLen/60));
    drawTextC(W/2,448,4.0f,mb,1,1,1);
    drawTextC(W/2,504,4.0f,"H - CONTROLS    ESC - QUIT",1,1,1);
  }
  drawTextC(W/2,H-60,2.6f,"REAL RULES: OFFSIDE - FOULS - PENALTY - CARDS - CORNERS - THROW-INS",0.85f,0.9f,0.85f);
  end2D();
}
static void render(float t){
  glViewport(0,0,W,H);
  glClearColor(0.55f,0.75f,0.95f,1);
  glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  { // sky gradient + distant glow
    begin2D();
    for(int i=0;i<24;i++){
      float f=i/24.0f;
      panel(0,H*f/1.6f,W,H/1.6f/24+2,0.30f+0.35f*f,0.55f+0.28f*f,0.92f-0.10f*f,1);
    }
    end2D();
    glClear(GL_DEPTH_BUFFER_BIT);
  }
  glMatrixMode(GL_PROJECTION); glLoadIdentity();
  { static float lastT=-1; float cdt=(lastT<0?0.016f:clampf(t-lastT,0,0.05f)); lastT=t;
    updateCamera(t,cdt); }
  float aspect=(float)W/H, f=1.0f/tanf(CAM.fov*0.5f*PI/180);
  float m[16]={f/aspect,0,0,0, 0,f,0,0, 0,0,-(300.1f)/(299.9f),-1, 0,0,-2*300*0.1f/299.9f,0};
  glLoadMatrixf(m);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  float ex=CAM.x,ey=CAM.y,ez=CAM.z, tx=CAM.tx,ty=CAM.ty,tz=CAM.tz;
  if(g_closeCam){ ex=1.5f;ey=4.6f;ez=19.5f;tx=0;ty=1.1f;tz=0; }
  float zx=ex-tx,zy=ey-ty,zz=ez-tz; float zl=len2(len2(zx,zy),zz); zx/=zl;zy/=zl;zz/=zl;
  float xx=zz,xy=0,xz=-zx; float xl=len2(xx,xz); xx/=xl;xz/=xl; // cross(up,z) approx
  float yx=zy*xz-zz*xy, yy=zz*xx-zx*xz, yz=zx*xy-zy*xx;
  float vm[16]={xx,yx,zx,0, xy,yy,zy,0, xz,yz,zz,0,
    -(xx*ex+xy*ey+xz*ez),-(yx*ex+yy*ey+yz*ez),-(zx*ex+zy*ey+zz*ez),1};
  glLoadMatrixf(vm);
  glEnable(GL_DEPTH_TEST);
  drawPitch(t);
  // ball shadow + ball
  glColor4f(0,0,0,0.3f); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glBegin(GL_TRIANGLE_FAN); glVertex3f(G.bx,0.04f,G.bz);
  for(int i=0;i<=12;i++){float a=2*PI*i/12;glVertex3f(G.bx+cosf(a)*0.4f,0.04f,G.bz+sinf(a)*0.4f);}
  glEnd(); glDisable(GL_BLEND);
  { // ball: white with black pentagon patches, spinning as it moves
    glPushMatrix();
    glTranslatef(G.bx,G.by,G.bz);
    glRotatef(G.ballSpin*57.3f,0.3f,0.2f,1);
    ellipsoid(0,0,0,0.35f,0.35f,0.35f,0.97f,0.97f,0.97f,14,18);
    static const float dirs[12][3]={{0,1,0.3f},{0,-1,0.3f},{1,0.3f,0},{-1,0.3f,0},
      {0.3f,0,1},{0.3f,0,-1},{0.7f,0.7f,0.4f},{-0.7f,0.7f,-0.4f},
      {0.7f,-0.7f,-0.4f},{-0.7f,-0.7f,0.4f},{0.4f,0.7f,-0.7f},{-0.4f,-0.7f,-0.7f}};
    for(auto&d:dirs){
      float l=sqrtf(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
      ellipsoid(d[0]/l*0.315f,d[1]/l*0.315f,d[2]/l*0.315f,0.13f,0.13f,0.13f,
                0.06f,0.06f,0.08f,8,10);
    }
    glPopMatrix();
  }
  // sort players by z for nicer overlap
  int order[TEAM_N*2]; for(int i=0;i<TEAM_N*2;i++)order[i]=i;
  std::sort(order,order+TEAM_N*2,[](int a,int b){return G.p[a].z<G.p[b].z;});
  for(int k=0;k<TEAM_N*2;k++){ int i=order[k];
    if(!G.p[i].active) continue;
    drawPlayer(G.p[i], i==G.controlled && G.state==1, t, i); }
  { // referee
    Player ref; ref.x=G.refX; ref.z=G.refZ; ref.fx=G.refFx; ref.fz=G.refFz;
    ref.phase=G.refPhase; ref.speed=G.refSpeed; ref.team=0; ref.role=2;
    drawPlayer(ref,false,t,3,true);
  }
  if(G.state==0||G.state==4) drawMenu(); else drawHUD();
}
static bool saveScreenshot(const char* path){
  std::vector<unsigned char> px(W*H*3);
  glReadPixels(0,0,W,H,GL_RGB,GL_UNSIGNED_BYTE,px.data());
  SDL_Surface* s=SDL_CreateRGBSurfaceFrom(px.data(),W,H,24,W*3,0x0000FF,0x00FF00,0xFF0000,0);
  if(!s) return false;
  // flip vertically into new surface
  SDL_Surface* f=SDL_CreateRGBSurface(0,W,H,24,0x0000FF,0x00FF00,0xFF0000,0);
  for(int y=0;y<H;y++){
    SDL_Rect src{0,H-1-y,W,1}, dst{0,y,W,1};
    SDL_BlitSurface(s,&src,f,&dst);
  }
  int r=SDL_SaveBMP(f,path);
  SDL_FreeSurface(s); SDL_FreeSurface(f);
  return r==0;
}
int main(int argc,char**argv){
  srand(12345);
  bool shotMode=false; const char* shotPath=nullptr; bool testMode=false;
  for(int i=1;i<argc;i++){
    if(!strcmp(argv[i],"--screenshot")&&i+1<argc){shotMode=true;shotPath=argv[++i];}
    if(!strcmp(argv[i],"--test")) testMode=true;
    if(!strcmp(argv[i],"--menu")){shotMode=true;shotPath="/tmp/pf-menu.bmp";}
  }
  if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)!=0){ fprintf(stderr,"SDL: %s\n",SDL_GetError()); return 1; }
  initAudio();
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
  SDL_Window* win=SDL_CreateWindow("Porag Football 1.2.0",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,
    SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE);
  if(!win){ fprintf(stderr,"Window: %s\n",SDL_GetError()); return 1; }
  SDL_GLContext ctx=SDL_GL_CreateContext(win);
  if(!ctx){ fprintf(stderr,"GL: %s\n",SDL_GetError()); return 1; }
  SDL_GL_SetSwapInterval(1);
  kickoff(0); G.state=0;
  if(testMode){
    // logic tests: goal detection, scoring, kickoff reset
    startMatch();
    G.owner=-1; G.bx=PW/2+0.5f; G.bz=0; G.by=0.35f;
    bool g=checkGoal(); if(g) onGoal();
    printf("TEST goal_detected=%d score=%d-%d state=%d\n",g,G.score[0],G.score[1],G.state);
    for(int i=0;i<240;i++){ Input in{}; updateGame(1/60.0f,in); }
    printf("TEST after_goal_pause state=%d ball=%.1f,%.1f owner=%d\n",G.state,G.bx,G.bz,G.owner);
    // simulate 30s of AI play with simple input toward ball
    for(int i=0;i<1800;i++){ Input in{};
      in.mx=G.bx-G.p[G.controlled].x; in.mz=G.bz-G.p[G.controlled].z;
      if(G.owner==G.controlled && i%90==0) in.pass=true;
      updateGame(1/60.0f,in);
      if(G.state==2){ Input e{}; for(int k=0;k<220;k++) updateGame(1/60.0f,e); }
    }
    printf("TEST sim30s score=%d-%d clock=%.0f ball=%.1f,%.1f\n",G.score[0],G.score[1],G.clock,G.bx,G.bz);
    printf("TEST audio_voices_loaded=%zu\n",g_wavs.size());
    bool rulesOk=true;
    // offside: receiver beyond second-last opponent
    startMatch(); G.state=1;
    G.bx=10; G.bz=0;
    G.p[9].x=30; G.p[5].z=0;                       // Porag forward
    G.p[TEAM_N].x=40; G.p[TEAM_N+1].x=20;          // GK + one defender behind him
    for(int i=TEAM_N+2;i<TEAM_N*2;i++) G.p[i].x=15;
    bool off=isOffsidePos(9);
    G.p[9].x=18; bool on=!isOffsidePos(9);
    printf("TEST offside_detected=%d onside_ok=%d\n",off,on);
    rulesOk=rulesOk&&off&&on;
    // throw-in / corner / goal kick decisions
    startMatch(); G.state=1; G.lastTouch=0; G.bx=0; G.bz=PH/2+1;
    bool th=checkOutOfBounds()&&G.setKind==1&&G.setTeam==1;
    startMatch(); G.state=1; G.lastTouch=1; G.bx=PW/2+1; G.bz=10;
    bool co=checkOutOfBounds()&&G.setKind==2&&G.setTeam==0;
    startMatch(); G.state=1; G.lastTouch=0; G.bx=PW/2+1; G.bz=10;
    bool gk=checkOutOfBounds()&&G.setKind==3&&G.setTeam==1;
    printf("TEST throwin=%d corner=%d goalkick=%d\n",th,co,gk);
    rulesOk=rulesOk&&th&&co&&gk;
    // foul in the box -> penalty; foul outside -> free kick
    startMatch(); G.state=1; G.foulCd=0; G.bx=PW/2-6; G.bz=0;
    commitFoul(TEAM_N+1,9);
    bool pen=(G.setKind==5&&G.setTeam==0);
    startMatch(); G.state=1; G.foulCd=0; G.bx=0; G.bz=0;
    commitFoul(TEAM_N+1,9);
    bool fk=(G.setKind==4&&G.setTeam==0);
    printf("TEST penalty_for_box_foul=%d freekick=%d\n",pen,fk);
    rulesOk=rulesOk&&pen&&fk;
    // half time triggers
    startMatch(); G.state=1; G.clock=G.matchLen/2-0.01f;
    { Input in{}; updateGame(0.05f,in); }
    bool ht=(G.state==7);
    printf("TEST halftime=%d\n",ht);
    rulesOk=rulesOk&&ht;
    // human-like shooting conversion on Easy (aim assist vs AI keeper)
    G.difficulty=0;
    int goals=0,trials=40;
    for(int tr2=0;tr2<trials;tr2++){
      startMatch(); G.state=1; G.clock=10; G.halfDone=true;
      int shooter=9; G.controlled=shooter;
      float sx=PW/2-14-(tr2%4)*4, sz=((tr2*7)%17)-8;
      G.p[shooter].x=sx; G.p[shooter].z=sz;
      G.bx=sx+1; G.bz=sz; G.by=0.35f; giveBall(shooter);
      float d=dist2(sx,sz,PW/2,0);
      shootBall(shooter,clampf(33-d*0.25f,20,33));
      int before=G.score[0];
      for(int i=0;i<150&&G.state==1;i++){ Input in{}; updateGame(1/60.0f,in); }
      if(G.score[0]>before) goals++;
    }
    printf("TEST easy_shot_conversion=%d/%d (%.0f%%)\n",goals,trials,100.0f*goals/trials);
    rulesOk=rulesOk&&(goals>=trials*0.30f);
    {
      startMatch(); G.state=1; G.clock=10; G.halfDone=true;
      int sh=9; G.controlled=sh;
      G.p[sh].x=25; G.p[sh].z=0; G.bx=26; G.bz=0; giveBall(sh);
      Input in{}; in.shoot=true; updateGame(1/60.0f,in);
      bool fired=(G.owner==-1&&G.bvx>10);
      float startX=G.bx;
      for(int i=0;i<30&&G.state==1;i++){ Input e{}; updateGame(1/60.0f,e); }
      bool travelled=(G.bx>startX+5);
      printf("TEST shoot_input_fired=%d ball_travelled=%d vx=%.0f\n",fired,travelled,G.bvx);
      rulesOk=rulesOk&&fired&&travelled;
      // loose-ball first-time shot
      startMatch(); G.state=1; G.clock=10; G.halfDone=true;
      G.controlled=sh; G.p[sh].x=25; G.p[sh].z=0;
      G.owner=-1; G.bx=26.2f; G.bz=0; G.bvx=G.bvz=0; G.passLock=0;
      Input in2{}; in2.shoot=true; updateGame(1/60.0f,in2);
      bool loose=(G.bvx>10);
      printf("TEST loose_ball_shot=%d\n",loose);
      rulesOk=rulesOk&&loose;
    }
    // 11v11 + 4-4-2 formation + broadcast camera movement
    startMatch();
    int cnt[2]={0,0}, roles[2][4]={{0,0,0,0},{0,0,0,0}};
    for(auto&pl:G.p){ cnt[pl.team]++; roles[pl.team][pl.role]++; }
    bool formOk=(cnt[0]==11&&cnt[1]==11&&roles[0][0]==1&&roles[0][1]==4&&roles[0][2]==4&&roles[0][3]==2
                 &&roles[1][0]==1&&roles[1][1]==4&&roles[1][2]==4&&roles[1][3]==2);
    printf("TEST players=%dv%d formation_442=%d\n",cnt[0],cnt[1],formOk);
    rulesOk=rulesOk&&formOk;
    G.state=1; CAM.mode=0; CAM.init=false;
    G.bx=0; G.bz=0; G.bvx=0; G.owner=6; updateCamera(0,0.016f,true);
    float camX0=CAM.x, camZmid=CAM.z;
    G.bx=38; G.owner=9; // attack near goal: camera pans right and zooms in
    for(int i=0;i<240;i++) updateCamera(i/60.0f,1/60.0f);
    bool camPan=(CAM.x>camX0+15), camZoom=(CAM.z<camZmid-5);
    G.bx=0; G.owner=6; // back to midfield: zooms out again
    for(int i=0;i<240;i++) updateCamera(4+i/60.0f,1/60.0f);
    bool camOut=(CAM.z>camZmid-4);
    bool camFinite=(CAM.x==CAM.x&&CAM.y==CAM.y&&CAM.z==CAM.z&&CAM.z<=60&&CAM.y<=38);
    printf("TEST camera_pan=%d zoom_in=%d zoom_out=%d finite=%d cam=%.1f,%.1f,%.1f\n",
           camPan,camZoom,camOut,camFinite,CAM.x,CAM.y,CAM.z);
    rulesOk=rulesOk&&camPan&&camZoom&&camOut&&camFinite;
    printf("TEST rules_ok=%d\n",rulesOk);
    return (g&&rulesOk)?0:2;
  }
  if(shotMode && shotPath && strstr(shotPath,"closeup")){
    startMatch();
    // line players up near the centre facing the camera for a close look
    for(int i=0;i<TEAM_N*2;i++){
      Player&pl=G.p[i];
      pl.x=-13.0f+(i%11)*2.6f; pl.z=(i<TEAM_N?-2.2f:3.4f);
      pl.fx=0.25f; pl.fz=1; pl.speed=(i%3==0?6:0); pl.phase=i*1.3f;
    }
    G.p[9].kickAnim=0.3f;
    G.bx=G.p[9].x+0.8f; G.bz=G.p[9].z+1.6f; G.by=0.35f; G.owner=-1;
    G.controlled=9; G.refX=16; G.refZ=-6; G.refFx=-0.4f; G.refFz=1;
    G.cardShow=1; G.cardT=2; G.bannerT=0; g_closeCam=true;
    render(1.0f); SDL_GL_SwapWindow(win); render(1.0f);
    bool ok=saveScreenshot(shotPath);
    printf("closeup screenshot %s\n",ok?"ok":"FAIL"); return ok?0:2;
  }
  if(shotMode && shotPath && strstr(shotPath,"menu")){
    render(0); SDL_GL_SwapWindow(win); render(0);
    bool ok=saveScreenshot(shotPath); printf("menu screenshot %s\n",ok?"ok":"FAIL"); return ok?0:2;
  }
  if(shotMode){
    startMatch();
    for(int i=0;i<420;i++){ Input in{}; in.mx=1; in.mz=(i%120<60?0.4f:-0.4f);
      if(i==300) in.pass=true;
      updateGame(1/60.0f,in); }
    CAM.init=false; updateCamera(1.0f,0.016f,true);
    render(1.0f); SDL_GL_SwapWindow(win);
    render(1.0f);
    bool ok=saveScreenshot(shotPath);
    printf("screenshot %s -> %s ball=%.1f,%.1f score=%d-%d\n",ok?"ok":"FAIL",shotPath,G.bx,G.bz,G.score[0],G.score[1]);
    return ok?0:2;
  }
  bool running=true;
  Uint32 last=SDL_GetTicks();
  float t=0;
  while(running){
    SDL_Event e; Input in{};
    bool keyPass=false,keyShoot=false,keySwitch=false;
    while(SDL_PollEvent(&e)){
      if(e.type==SDL_QUIT) running=false;
      if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED){W=e.window.data1;H=e.window.data2;}
      if(e.type==SDL_KEYDOWN&&!e.key.repeat){
        SDL_Keycode k=e.key.keysym.sym;
        if(G.state==0){
          if(k==SDLK_RETURN||k==SDLK_KP_ENTER) startMatch();
          else if(k==SDLK_h) G.state=4;
          else if(k==SDLK_v) CAM.mode=(CAM.mode+1)%3;
          else if(k==SDLK_d) G.difficulty=(G.difficulty+1)%3;
          else if(k==SDLK_1) G.matchLen=180;
          else if(k==SDLK_2) G.matchLen=360;
          else if(k==SDLK_3) G.matchLen=600;
          else if(k==SDLK_ESCAPE) running=false;
        } else if(G.state==4){
          if(k==SDLK_RETURN||k==SDLK_ESCAPE||k==SDLK_h) G.state=0;
        } else if(G.state==3){
          if(k==SDLK_RETURN) G.state=0;
        } else if(G.state==5){
          if(k==SDLK_p) G.state=1;
          else if(k==SDLK_q) G.state=0;
        } else if(G.state==1){
          if(k==SDLK_p||k==SDLK_ESCAPE) G.state=5;
          else if(k==SDLK_x||k==SDLK_j) keyPass=true;
          else if(k==SDLK_SPACE||k==SDLK_k||k==SDLK_l) keyShoot=true;
          else if(k==SDLK_c||k==SDLK_TAB) keySwitch=true;
          else if(k==SDLK_v){ CAM.mode=(CAM.mode+1)%3;
            G.banner=std::string("CAMERA: ")+camModeName(); G.bannerT=1.4f; }
        }
      }
    }
    const Uint8* ks=SDL_GetKeyboardState(nullptr);
    if(ks[SDL_SCANCODE_W]||ks[SDL_SCANCODE_UP]) in.mz-=1;
    if(ks[SDL_SCANCODE_S]||ks[SDL_SCANCODE_DOWN]) in.mz+=1;
    if(ks[SDL_SCANCODE_A]||ks[SDL_SCANCODE_LEFT]) in.mx-=1;
    if(ks[SDL_SCANCODE_D]||ks[SDL_SCANCODE_RIGHT]) in.mx+=1;
    in.sprint=ks[SDL_SCANCODE_LSHIFT]||ks[SDL_SCANCODE_RSHIFT];
    in.pass=keyPass; in.tackle=keyPass; in.shoot=keyShoot; in.switchP=keySwitch;
    Uint32 now=SDL_GetTicks();
    float dt=clampf((now-last)/1000.0f,0,0.05f); last=now; t+=dt;
    if(G.state==1||G.state==2||G.state==6||G.state==7) updateGame(dt,in);
    else if(G.bannerT>0) G.bannerT-=dt;
    render(t);
    SDL_GL_SwapWindow(win);
  }
  SDL_Quit();
  return 0;
}
