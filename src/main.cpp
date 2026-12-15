// Porag Football 1.0.0 - 3D football game in C++ (SDL2 + OpenGL fixed pipeline)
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
  for(const char* name:{"goal","kickoff","shot","save","fulltime","conceded","whistle","kick","crowd"}){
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

// ---------- game ----------
static const float PW=84, PH=52;          // pitch length (x) / width (z)
static const float GOAL_W=11, GOAL_H=2.6f;
static const int TEAM_N=7;                // 7v7 incl goalkeeper
struct Player{
  float x=0,z=0,fx=1,fz=0,phase=0,speed=0;
  float hx=0,hz=0;                        // home position
  int team=0, role=0;                     // role 0 GK 1 DEF 2 MID 3 FWD
  float kickAnim=0, stealCd=0;
};
struct Game{
  Player p[TEAM_N*2];
  float bx=0,bz=0,bvx=0,bvz=0,by=0.35f,bvy=0;
  int owner=-1, controlled=5, score[2]={0,0};
  float clock=0, matchLen=180, stateT=0, passLock=0, shotCd=0;
  int state=0; // 0 menu 1 play 2 goalpause 3 fulltime 4 help 5 pause
  std::string banner; float bannerT=0;
  int lastScorer=-1;
};
static Game G;
static float frand(float a,float b){ return a+(b-a)*(rand()/(float)RAND_MAX); }

static void formation(int team,int kickoffTeam){
  // home positions for team 0 (attacks +x); mirrored for team 1
  static const float hx[TEAM_N]={-40,-30,-30,-16,-16,-4,-4};
  static const float hz[TEAM_N]={0,-12,12,-14,14,-9,9};
  static const int role[TEAM_N]={0,1,1,2,2,3,3};
  for(int i=0;i<TEAM_N;i++){
    Player&pl=G.p[team*TEAM_N+i];
    float s=(team==0?1:-1);
    pl.team=team; pl.role=role[i];
    pl.hx=hx[i]*s; pl.hz=hz[i]*(team==0?1:-1);
    pl.x=pl.hx; pl.z=pl.hz; pl.fx=s; pl.fz=0; pl.speed=0; pl.kickAnim=0; pl.stealCd=0;
  }
  if(kickoffTeam==team){
    Player&fw=G.p[team*TEAM_N+5];
    fw.x=-1.2f*(team==0?1:-1); fw.z=0;
  }
}
static void kickoff(int kickoffTeam){
  formation(0,kickoffTeam); formation(1,kickoffTeam);
  G.bx=0;G.bz=0;G.bvx=0;G.bvz=0;G.by=0.35f;G.bvy=0;
  G.owner=kickoffTeam*TEAM_N+5;
  G.controlled=5; G.passLock=0.5f;
}
static void startMatch(){
  G.score[0]=G.score[1]=0; G.clock=0; G.state=1;
  kickoff(0); playSnd("whistle",0.7f); playSnd("kickoff");
  G.banner="KICK OFF"; G.bannerT=2;
}
static int nearestOpp(int idx,float& dOut){
  int best=-1; float bd=1e9;
  for(int i=0;i<TEAM_N*2;i++){ if(G.p[i].team==G.p[idx].team) continue;
    float d=dist2(G.p[i].x,G.p[i].z,G.p[idx].x,G.p[idx].z);
    if(d<bd){bd=d;best=i;} }
  dOut=bd; return best;
}
static void giveBall(int idx){ G.owner=idx; G.bvx=G.bvz=0; }
static void shootBall(int idx,float power){
  Player&pl=G.p[idx];
  float gx=(pl.team==0?PW/2:-PW/2);
  float gz=clampf(G.bz*0.3f+frand(-3.5f,3.5f),-GOAL_W/2+0.6f,GOAL_W/2-0.6f);
  float dx=gx-G.bx,dz=gz-G.bz,d=len2(dx,dz);
  G.bvx=dx/d*power; G.bvz=dz/d*power; G.bvy=power*0.14f;
  G.owner=-1; G.shotCd=0.6f; pl.kickAnim=0.35f;
  playSnd("kick",0.9f);
  if(pl.team==0) playSnd("shot",0.8f);
}
static void passBall(int idx,float dirx,float dirz){
  Player&pl=G.p[idx];
  int best=-1; float bs=-1e9;
  for(int i=0;i<TEAM_N*2;i++){ if(i==idx||G.p[i].team!=pl.team||G.p[i].role==0) continue;
    float dx=G.p[i].x-pl.x,dz=G.p[i].z-pl.z,d=len2(dx,dz)+0.001f;
    float score=(dx/d)*dirx+(dz/d)*dirz - d*0.012f;
    if(score>bs){bs=score;best=i;}
  }
  if(best<0) return;
  float tx=G.p[best].x+G.p[best].fx*1.5f, tz=G.p[best].z+G.p[best].fz*1.5f;
  float dx=tx-G.bx,dz=tz-G.bz,d=len2(dx,dz);
  float sp=clampf(d*1.5f,13,26);
  G.bvx=dx/d*sp; G.bvz=dz/d*sp; G.bvy=0;
  G.owner=-1; G.passLock=0.25f; pl.kickAnim=0.3f;
  if(pl.team==0) G.controlled=best;
  playSnd("kick",0.6f);
}
static bool checkGoal(){
  if(fabsf(G.bz)<GOAL_W/2 && G.by<GOAL_H){
    if(G.bx>PW/2+0.4f) return true;
    if(G.bx<-PW/2-0.4f) return true;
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

struct Input{ float mx=0,mz=0; bool sprint=false,pass=false,shoot=false,switchP=false,tackle=false; };
static void updateGame(float dt,const Input& in){
  if(G.bannerT>0) G.bannerT-=dt;
  if(G.state==2){ G.stateT-=dt;
    // celebrate: scorers jump
    for(auto&pl:G.p) if(pl.team==G.lastScorer) pl.phase+=dt*8;
    if(G.stateT<=0){ if(G.clock>=G.matchLen){G.state=3;playSnd("fulltime");playSnd("whistle");}
      else { G.state=1; kickoff(1-G.lastScorer); playSnd("whistle",0.6f);} }
    return;
  }
  if(G.state!=1) return;
  G.clock+=dt;
  if(G.clock>=G.matchLen){ G.state=3; playSnd("whistle"); playSnd("fulltime"); return; }
  if(G.passLock>0)G.passLock-=dt;
  if(G.shotCd>0)G.shotCd-=dt;
  for(auto&pl:G.p){ if(pl.kickAnim>0)pl.kickAnim-=dt; if(pl.stealCd>0)pl.stealCd-=dt; }

  // --- controlled player ---
  Player& cp=G.p[G.controlled];
  if(in.switchP){
    float bd=1e9; int best=G.controlled;
    for(int i=1;i<TEAM_N;i++){ float d=dist2(G.p[i].x,G.p[i].z,G.bx,G.bz);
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
    if(in.pass) passBall(G.controlled,cp.fx,cp.fz);
    else if(in.shoot){
      float d=dist2(cp.x,cp.z,PW/2,0);
      shootBall(G.controlled,clampf(30-d*0.25f,17,30));
    }
  } else if(in.tackle && G.owner>=0 && G.p[G.owner].team==1){
    if(dist2(cp.x,cp.z,G.p[G.owner].x,G.p[G.owner].z)<2.0f && cp.stealCd<=0){
      cp.kickAnim=0.3f; cp.stealCd=0.8f;
      if(rand()%100<65){ giveBall(G.controlled); playSnd("kick",0.5f); }
      else { G.bvx=frand(-6,6); G.bvz=frand(-6,6); G.owner=-1; }
    }
  }

  // --- AI players ---
  int ownerTeam=(G.owner>=0?G.p[G.owner].team:-1);
  for(int i=0;i<TEAM_N*2;i++){
    if(i==G.controlled) continue;
    Player&pl=G.p[i];
    float atkX=(pl.team==0?PW/2:-PW/2);
    float defX=-atkX;
    if(pl.role==0){ // goalkeeper
      float gx=defX+(pl.team==0?2.2f:-2.2f);
      float gz=clampf(G.bz*0.55f,-GOAL_W/2+0.5f,GOAL_W/2-0.5f);
      // rush loose ball close to goal
      if(G.owner<0 && dist2(pl.x,pl.z,G.bx,G.bz)<9 && fabsf(G.bx-defX)<13)
        movePlayer(pl,G.bx,G.bz,9.5f,dt);
      else movePlayer(pl,gx,gz,8.5f,dt);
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
      movePlayer(pl,tx,tz,pl.team==1?8.6f:7.6f,dt);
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
    float shift=G.bx*0.35f;
    float tx=pl.hx+shift, tz=pl.hz+G.bz*0.18f;
    bool myTeamHas=(ownerTeam==pl.team);
    bool chase=false;
    if(G.owner<0){
      // nearest two of each team chase loose ball
      int rank=0; float myd=dist2(pl.x,pl.z,G.bx,G.bz);
      for(int j=0;j<TEAM_N*2;j++) if(G.p[j].team==pl.team&&G.p[j].role>0&&j!=G.controlled)
        if(dist2(G.p[j].x,G.p[j].z,G.bx,G.bz)<myd) rank++;
      chase=(rank<2);
    } else if(!myTeamHas){
      int rank=0; float myd=dist2(pl.x,pl.z,G.bx,G.bz);
      for(int j=0;j<TEAM_N*2;j++) if(G.p[j].team==pl.team&&G.p[j].role>0&&j!=G.controlled)
        if(dist2(G.p[j].x,G.p[j].z,G.bx,G.bz)<myd) rank++;
      chase=(rank<2);
      if(chase && dist2(pl.x,pl.z,G.p[G.owner].x,G.p[G.owner].z)<1.7f && pl.stealCd<=0){
        pl.stealCd=1.1f; pl.kickAnim=0.3f;
        int chance=(pl.team==1?42:30);
        if(rand()%100<chance){ giveBall(i); if(pl.team==0)G.controlled=i; }
      }
    } else {
      tx+= (pl.team==0?7:-7); // push up in attack
    }
    if(chase) movePlayer(pl,G.bx,G.bz,pl.team==1?9.2f:8.8f,dt);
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
  } else {
    G.bx+=G.bvx*dt; G.bz+=G.bvz*dt;
    G.by+=G.bvy*dt; G.bvy-=18*dt;
    if(G.by<0.35f){ G.by=0.35f; G.bvy=(G.bvy<-2?-G.bvy*0.45f:0); }
    float fr=expf(-0.85f*dt); G.bvx*=fr; G.bvz*=fr;
    if(checkGoal()){ onGoal(); return; }
    // side walls (throw-in simplified: bounce back in)
    if(G.bz>PH/2-0.3f){G.bz=PH/2-0.3f;G.bvz=-fabsf(G.bvz)*0.6f;}
    if(G.bz<-PH/2+0.3f){G.bz=-PH/2+0.3f;G.bvz=fabsf(G.bvz)*0.6f;}
    if(fabsf(G.bx)>PW/2-0.3f && !(fabsf(G.bz)<GOAL_W/2)){
      G.bx=(G.bx>0?PW/2-0.3f:-PW/2+0.3f); G.bvx=-G.bvx*0.55f;
    }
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
        float d=dist2(pl.x,pl.z,G.bx,G.bz);
        float reach=(pl.role==0?1.9f:1.15f);
        if(d<reach && G.by<2.2f){
          if(pl.role==0 && bsp>13){ // save: parry away
            G.bvx=(pl.team==0?1:-1)*frand(7,12); G.bvz=frand(-9,9); G.bvy=4;
            pl.kickAnim=0.4f; playSnd("save",0.85f); playSnd("crowd",0.5f);
            G.passLock=0.35f;
          } else if(bsp<24 || pl.role==0){
            giveBall(i);
            if(pl.team==0 && pl.role>0) G.controlled=i;
          }
          break;
        }
      }
    }
  }
}

// ---------- rendering ----------
static void drawPlayer(const Player&pl,bool isControlled,float t){
  float ang=atan2f(pl.fx,pl.fz)*180/PI; // rotation about Y
  // shadow
  glColor4f(0,0,0,0.3f); glBegin(GL_TRIANGLE_FAN);
  glVertex3f(pl.x,0.03f,pl.z);
  for(int i=0;i<=14;i++){float a=2*PI*i/14;glVertex3f(pl.x+cosf(a)*0.65f,0.03f,pl.z+sinf(a)*0.65f);}
  glEnd();
  if(isControlled){
    glColor3f(1,0.85f,0.1f); glBegin(GL_LINE_LOOP);
    for(int i=0;i<24;i++){float a=2*PI*i/24;glVertex3f(pl.x+cosf(a)*0.95f,0.06f,pl.z+sinf(a)*0.95f);}
    glEnd();
    // marker triangle above head
    glBegin(GL_TRIANGLES);
    glVertex3f(pl.x-0.35f,2.75f,pl.z);glVertex3f(pl.x+0.35f,2.75f,pl.z);glVertex3f(pl.x,2.35f,pl.z);
    glEnd();
  }
  glPushMatrix();
  glTranslatef(pl.x,0,pl.z); glScalef(1.28f,1.28f,1.28f);
  glRotatef(ang,0,1,0);
  float run=clampf(pl.speed/8,0,1.3f);
  float swing=sinf(pl.phase)*0.75f*run;
  float bob=fabsf(sinf(pl.phase))*0.09f*run;
  if(G.state==2 && pl.team==G.lastScorer) bob=fabsf(sinf(t*7+pl.phase))*0.35f;
  // team colors
  float jr,jg,jb,sr,sg,sb;
  if(pl.role==0){ jr=0.95f;jg=0.75f;jb=0.1f; sr=0.1f;sg=0.1f;sb=0.1f; }
  else if(pl.team==0){ jr=0.05f;jg=0.55f;jb=0.30f; sr=0.95f;sg=0.95f;sb=0.95f; }
  else { jr=0.80f;jg=0.12f;jb=0.15f; sr=0.08f;sg=0.08f;sb=0.25f; }
  float skinr=0.72f,sking=0.50f,skinb=0.35f;
  // legs (thigh+shin simplified as swinging boxes), local +z = facing
  for(int s=-1;s<=1;s+=2){
    float sw=(s<0?swing:-swing);
    if(pl.kickAnim>0 && s>0) sw=-1.1f;
    glPushMatrix();
    glTranslatef(s*0.17f,0.95f+bob,0);
    glRotatef(sw*57.3f,1,0,0);
    box(0,-0.48f,0,0.24f,0.48f,0.26f,sr,sg,sb);            // shorts leg
    box(0,-0.95f,0,0.19f,0.47f,0.21f,skinr,sking,skinb);   // shin
    box(0,-1.0f,0.09f,0.2f,0.1f,0.38f,0.08f,0.08f,0.08f); // boot
    glPopMatrix();
  }
  // torso (jersey)
  box(0,0.92f+bob,0,0.62f,0.72f,0.34f,jr,jg,jb);
  box(0,1.30f+bob,0.18f,0.5f,0.12f,0.02f,1,1,1); // chest stripe
  // arms
  for(int s=-1;s<=1;s+=2){
    float sw=(s<0?-swing:swing)*0.8f;
    if(G.state==2 && pl.team==G.lastScorer) sw=2.6f;
    glPushMatrix();
    glTranslatef(s*0.40f,1.58f+bob,0);
    glRotatef(sw*57.3f,1,0,0);
    box(0,-0.30f,0,0.18f,0.32f,0.2f,jr,jg,jb);        // sleeve
    box(0,-0.62f,0,0.15f,0.34f,0.17f,skinr,sking,skinb); // forearm
    glPopMatrix();
  }
  // head + hair
  box(0,1.66f+bob,0,0.38f,0.42f,0.38f,skinr,sking,skinb);
  box(0,2.02f+bob,-0.02f,0.42f,0.14f,0.42f,0.10f,0.07f,0.05f);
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
  glEnd(); glDisable(GL_BLEND);
}
static void drawPitch(){
  // mowing stripes
  for(int i=0;i<14;i++){
    float x0=-PW/2-6+i*(PW+12)/14, x1=-PW/2-6+(i+1)*(PW+12)/14;
    if(i%2) flatQuad(x0,-PH/2-6,x1,PH/2+6,0,0.13f,0.52f,0.20f);
    else flatQuad(x0,-PH/2-6,x1,PH/2+6,0,0.16f,0.60f,0.23f);
  }
  float y=0.02f,w=0.22f;
  auto line=[&](float x0,float z0,float x1,float z1){ flatQuad(x0,z0,x1,z1,y,0.95f,0.95f,0.95f); };
  line(-PW/2,-PH/2,PW/2,-PH/2+w); line(-PW/2,PH/2-w,PW/2,PH/2);
  line(-PW/2,-PH/2,-PW/2+w,PH/2); line(PW/2-w,-PH/2,PW/2,PH/2);
  line(-w/2,-PH/2,w/2,PH/2);
  // center circle
  glColor3f(0.95f,0.95f,0.95f); glLineWidth(3); glBegin(GL_LINE_LOOP);
  for(int i=0;i<48;i++){float a=2*PI*i/48;glVertex3f(cosf(a)*8,y,sinf(a)*8);}
  glEnd();
  flatQuad(-0.3f,-0.3f,0.3f,0.3f,y,0.95f,0.95f,0.95f);
  // boxes
  for(int s=-1;s<=1;s+=2){
    float gx=s*PW/2, ix=gx-s*13;
    line(std::min(gx,ix),-15,std::max(gx,ix),-15+w);
    line(std::min(gx,ix),15-w,std::max(gx,ix),15);
    line(ix-w/2,-15,ix+w/2,15);
    float ix2=gx-s*5;
    line(std::min(gx,ix2),-8,std::max(gx,ix2),-8+w);
    line(std::min(gx,ix2),8-w,std::max(gx,ix2),8);
    line(ix2-w/2,-8,ix2+w/2,8);
  }
  drawGoal(-PW/2,-1); drawGoal(PW/2,1);
  // stands: simple tiered crowd blocks both sides
  for(int s=-1;s<=1;s+=2){
    for(int tier=0;tier<(s<0?3:0);tier++){
      float z=s*(PH/2+9+tier*3.2f), h=2.2f+tier*1.7f;
      box(0,0,z,PW+24,h,3.0f,0.22f+tier*0.05f,0.25f,0.38f);
      // crowd dots
      glBegin(GL_QUADS);
      srand(42+tier);
      for(int i=0;i<260;i++){
        float cx=frand(-PW/2-10,PW/2+10), cy=h-0.4f+frand(0,0.9f);
        float r=frand(0.3f,1),g=frand(0.3f,1),b=frand(0.3f,1);
        glColor3f(r,g,b);
        float cz=z-s*1.55f;
        glVertex3f(cx,cy,cz);glVertex3f(cx+0.45f,cy,cz);glVertex3f(cx+0.45f,cy+0.55f,cz);glVertex3f(cx,cy+0.55f,cz);
      }
      glEnd();
    }
    // ad boards
    for(int i=0;i<8;i++){
      float x=-PW/2+5+i*11;
      float cols[3][3]={{0.05f,0.5f,0.3f},{0.1f,0.25f,0.7f},{0.85f,0.85f,0.85f}};
      auto&c=cols[i%3];
      box(x,0,s*(PH/2+3.2f),10.6f,1.0f,0.25f,c[0],c[1],c[2]);
    }
  }
}

static int W=1280,H=720;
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
  panel(18,16,590,54,0.04f,0.10f,0.08f,0.82f);
  char buf[128];
  int mm=(int)(G.clock/60), ss=(int)G.clock%60;
  snprintf(buf,sizeof(buf),"PORAG %d - %d VISITORS   %02d:%02d",G.score[0],G.score[1],mm,ss);
  drawText(34,30,3.4f,buf,1,1,1);
  panel(14,H-42,760,32,0.04f,0.10f,0.08f,0.75f);
  drawText(20,H-34,2.2f,"WASD MOVE  SHIFT SPRINT  X PASS  SPACE SHOOT  C SWITCH  P PAUSE",0.9f,0.95f,0.9f);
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
  drawTextC(W/2,215,3.2f,"3D FOOTBALL - PORAG VS VISITORS - 7 V 7",0.75f,1,0.85f);
  panel(W/2-270,300,540,250,0.03f,0.10f,0.07f,0.9f);
  if(G.state==4){
    drawTextC(W/2,325,4,"CONTROLS",1,0.9f,0.3f);
    const char* lines[]={"WASD / ARROWS - MOVE","SHIFT - SPRINT","X - PASS","SPACE - SHOOT","C - SWITCH PLAYER","X (DEFENDING) - TACKLE","P - PAUSE"};
    for(int i=0;i<7;i++) drawTextC(W/2,375+i*26,2.8f,lines[i],1,1,1);
    drawTextC(W/2,575,3,"PRESS ENTER TO GO BACK",0.8f,0.9f,0.8f);
  } else {
    drawTextC(W/2,345,4.5f,"ENTER - PLAY MATCH",0.6f,1,0.7f);
    drawTextC(W/2,415,4.5f,"H - CONTROLS",1,1,1);
    drawTextC(W/2,485,4.5f,"ESC - QUIT",1,1,1);
  }
  drawTextC(W/2,H-60,2.6f,"SINGLE PLAYER VS AI - ENGLISH COMMENTARY",0.85f,0.9f,0.85f);
  end2D();
}
static void render(float t){
  glViewport(0,0,W,H);
  glClearColor(0.45f,0.68f,0.92f,1);
  glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  glMatrixMode(GL_PROJECTION); glLoadIdentity();
  float aspect=(float)W/H, f=1.0f/tanf(28*PI/180);
  float m[16]={f/aspect,0,0,0, 0,f,0,0, 0,0,-(300.1f)/(299.9f),-1, 0,0,-2*300*0.1f/299.9f,0};
  glLoadMatrixf(m);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  float camX=clampf(G.bx*0.72f,-30,30);
  // lookAt: eye (camX,34,52) -> (camX*1.05,0,-2), up Y. Build manually.
  float ex=camX,ey=25,ez=43, tx=camX*1.08f,ty=0,tz=-4;
  float zx=ex-tx,zy=ey-ty,zz=ez-tz; float zl=len2(len2(zx,zy),zz); zx/=zl;zy/=zl;zz/=zl;
  float xx=zz,xy=0,xz=-zx; float xl=len2(xx,xz); xx/=xl;xz/=xl; // cross(up,z) approx
  float yx=zy*xz-zz*xy, yy=zz*xx-zx*xz, yz=zx*xy-zy*xx;
  float vm[16]={xx,yx,zx,0, xy,yy,zy,0, xz,yz,zz,0,
    -(xx*ex+xy*ey+xz*ez),-(yx*ex+yy*ey+yz*ez),-(zx*ex+zy*ey+zz*ez),1};
  glLoadMatrixf(vm);
  glEnable(GL_DEPTH_TEST);
  drawPitch();
  // ball shadow + ball
  glColor4f(0,0,0,0.3f); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glBegin(GL_TRIANGLE_FAN); glVertex3f(G.bx,0.04f,G.bz);
  for(int i=0;i<=12;i++){float a=2*PI*i/12;glVertex3f(G.bx+cosf(a)*0.4f,0.04f,G.bz+sinf(a)*0.4f);}
  glEnd(); glDisable(GL_BLEND);
  sphere(G.bx,G.by,G.bz,0.35f,0.97f,0.97f,0.97f);
  // sort players by z for nicer overlap
  int order[TEAM_N*2]; for(int i=0;i<TEAM_N*2;i++)order[i]=i;
  std::sort(order,order+TEAM_N*2,[](int a,int b){return G.p[a].z<G.p[b].z;});
  for(int k=0;k<TEAM_N*2;k++){ int i=order[k];
    drawPlayer(G.p[i], i==G.controlled && G.state==1, t); }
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
  SDL_Window* win=SDL_CreateWindow("Porag Football",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,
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
    return (g&&G.score[0]>=1)?0:2;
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
          else if(k==SDLK_SPACE||k==SDLK_k) keyShoot=true;
          else if(k==SDLK_c||k==SDLK_TAB) keySwitch=true;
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
    if(G.state==1||G.state==2) updateGame(dt,in);
    else if(G.bannerT>0) G.bannerT-=dt;
    render(t);
    SDL_GL_SwapWindow(win);
  }
  SDL_Quit();
  return 0;
}
