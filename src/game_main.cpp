#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <mmsystem.h>
#include <Xinput.h>
#include "resource.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {
constexpr int MAP_W=40, SPR=16, HUD_H=112;
struct Enemy {
    int type=4;
    float x=8.0f,y=8.0f,hp=3.0f;
    bool alive=true;
    int attackCooldown=0,stagger=0;
};
struct Weapon { std::wstring name=L"Pistola"; int pellets=1,mag=12; float rate=3.0f; };
struct Bullet { float x=0,y=0,angle=0; int age=0; };
struct WorldProp { int type=6; float x=0,y=0; bool active=true; };
HINSTANCE instanceHandle{};
HWND mainWindow{};
std::array<int,MAP_W*MAP_W> level{};
std::vector<Enemy> enemies;
std::vector<WorldProp> props;
std::vector<Weapon> weapons;
std::vector<Bullet> bullets;
std::vector<std::vector<COLORREF>> bulletSprites;
std::vector<bool> keyState(256,false);
std::wstring gameTitle=L"Blockast";
float playerX=3.5f,playerY=3.5f,playerAngle=0;
int playerHealth=100,playerArmor=35,ammo=12,weaponIndex=0;
bool paused=false,started=false,gameOver=false,levelComplete=false;
bool showHud=true,showCrosshair=true,showStartScreen=true;
bool hudHealth=true,hudAmmo=true,hudArmor=true;
int hudStyle=0;
int musicBpm=112,musicStyle=0,musicVolume=55,sfxTone=660,sfxDuration=120,sfxWave=0,sfxVolume=48;
std::array<int,16> musicSteps{1,0,4,0,6,0,4,0,8,0,6,0,4,0,2,0};
bool musicEnabled=true,musicPlaying=false; ULONGLONG musicResumeFrame=0;
POINT mouseCenterScreen{};
COLORREF skyColor=RGB(72,92,139),floorColor=RGB(70,58,56);
ULONGLONG frameNumber=0,nextShotFrame=0,damageFlashUntil=0;
bool mouseCaptured=false; WORD previousPadButtons=0; int activeController=-1; bool controllerConnected=false;
std::vector<unsigned char> soundShot,soundHit,soundDefeat,soundDamage,soundMenu,musicTrack;

int tileAt(int x,int y) {
    if(x<0||y<0||x>=MAP_W||y>=MAP_W) return 1;
    return level[y*MAP_W+x];
}
bool blocked(float x,float y) { return tileAt((int)std::floor(x),(int)std::floor(y))!=0; }
float pointSegmentDistance(float px,float py,float ax,float ay,float bx,float by) {
    float vx=bx-ax,vy=by-ay,den=vx*vx+vy*vy;
    float t=den>0?((px-ax)*vx+(py-ay)*vy)/den:0;
    t=std::clamp(t,0.0f,1.0f);
    return std::hypot(px-(ax+t*vx),py-(ay+t*vy));
}
void fillRect(HDC dc,int x,int y,int w,int h,COLORREF color) {
    if(w<=0||h<=0) return;
    HBRUSH b=CreateSolidBrush(color); RECT r{x,y,x+w,y+h};
    FillRect(dc,&r,b); DeleteObject(b);
}
void drawOval(HDC dc,int x,int y,int w,int h,COLORREF color) {
    HBRUSH b=CreateSolidBrush(color); HPEN p=CreatePen(PS_SOLID,1,color);
    HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,p);
    Ellipse(dc,x,y,x+w,y+h);
    SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(p);
}
void drawText(HDC dc,int x,int y,const std::wstring& value,COLORREF color=RGB(245,242,235),int height=18) {
    HFONT font=CreateFontW(height,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
    TextOutW(dc,x,y,value.c_str(),(int)value.size());
    SelectObject(dc,old); DeleteObject(font);
}
void beveledPanel(HDC dc,int x,int y,int w,int h,COLORREF base,COLORREF light,COLORREF dark) {
    fillRect(dc,x,y,w,h,base);
    fillRect(dc,x,y,w,3,light); fillRect(dc,x,y,3,h,light);
    fillRect(dc,x,y+h-3,w,3,dark); fillRect(dc,x+w-3,y,3,h,dark);
}
void put16(std::vector<unsigned char>& b,size_t p,uint16_t v){b[p]=(unsigned char)(v&255);b[p+1]=(unsigned char)(v>>8);}
void put32(std::vector<unsigned char>& b,size_t p,uint32_t v){for(int i=0;i<4;i++)b[p+i]=(unsigned char)((v>>(i*8))&255);}
std::vector<unsigned char> makeTone(float startHz,float endHz,int milliseconds,float volume,float grit){const uint32_t rate=22050,samples=rate*(uint32_t)milliseconds/1000,bytes=samples*2;std::vector<unsigned char>b(44+bytes,0);memcpy(b.data(),"RIFF",4);put32(b,4,36+bytes);memcpy(b.data()+8,"WAVEfmt ",8);put32(b,16,16);put16(b,20,1);put16(b,22,1);put32(b,24,rate);put32(b,28,rate*2);put16(b,32,2);put16(b,34,16);memcpy(b.data()+36,"data",4);put32(b,40,bytes);double phase=0;for(uint32_t i=0;i<samples;i++){float t=(float)i/(float)(samples>1?samples-1:1),freq=startHz+(endHz-startHz)*t;phase+=6.28318530718*freq/rate;float env=std::min(1.0f,t*22.0f)*std::pow(std::max(0.0f,1.0f-t),1.4f);float raw=(float)std::sin(phase)+grit*(float)std::sin(phase*2.73);float sample=std::clamp(raw*env*volume,-1.0f,1.0f);int16_t pcm=(int16_t)(sample*32767);put16(b,44+i*2,(uint16_t)pcm);}return b;}
std::vector<unsigned char> makeMusicWav(){
    const uint32_t rate=22050;
    musicBpm=std::clamp(musicBpm,60,180);
    const uint32_t samples=rate*240u/(uint32_t)musicBpm;
    const uint32_t bytes=samples*2u;
    std::vector<unsigned char> out(44+bytes,0);
    memcpy(out.data(),"RIFF",4);put32(out,4,36+bytes);
    memcpy(out.data()+8,"WAVEfmt ",8);put32(out,16,16);
    put16(out,20,1);put16(out,22,1);put32(out,24,rate);
    put32(out,28,rate*2);put16(out,32,2);put16(out,34,16);
    memcpy(out.data()+36,"data",4);put32(out,40,bytes);
    const uint32_t stepSamples=std::max(1u,samples/16u);
    std::vector<double> phase(16,0.0);
    for(uint32_t i=0;i<samples;i++){
        uint32_t step=std::min(15u,i/stepSamples);
        int note=std::clamp(musicSteps[step],0,12);
        double value=0.0;
        if(note>0){
            double freq=261.625565*std::pow(2.0,(note-1)/12.0);
            phase[step]+=6.28318530718*freq/rate;
            double p=std::fmod(phase[step],6.28318530718);
            double wave=musicStyle==1?(2.0/3.14159265359)*std::asin(std::sin(p)):
                         musicStyle==2?(std::sin(p)>=0?1.0:-1.0):std::sin(p);
            double local=(double)(i%stepSamples)/(double)stepSamples;
            double env=std::min(1.0,local*16.0)*std::pow(std::max(0.0,1.0-local),0.45);
            value+=wave*env*0.55;
        }
        if(step%4==0){
            double t=(double)(i%stepSamples)/(double)stepSamples;
            value+=std::sin(6.28318530718*(65.0+25.0*t)*(double)i/rate)*std::pow(std::max(0.0,1.0-t),8.0)*0.20;
        }
        double amplitude=(double)std::clamp(musicVolume,0,100)/100.0;
        int16_t pcm=(int16_t)(std::clamp(value*amplitude*0.62,-1.0,1.0)*32767.0);
        put16(out,44+i*2,(uint16_t)pcm);
    }
    return out;
}
void initAudio(){
    soundShot=makeTone((float)sfxTone,(float)sfxTone*0.32f,sfxDuration,(float)sfxVolume/100.0f,sfxWave==2?0.65f:sfxWave==1?0.25f:0.08f);
    soundHit=makeTone(510,290,95,.32f,.08f);
    soundDefeat=makeTone(340,120,240,.38f,.25f);
    soundDamage=makeTone(180,95,160,.28f,.2f);
    soundMenu=makeTone(420,760,190,.25f,.04f);
    musicTrack=makeMusicWav();
}
void startMusicLoop(){
    if(!musicEnabled||musicTrack.empty()||musicPlaying)return;
    PlaySoundW(reinterpret_cast<LPCWSTR>(musicTrack.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_LOOP|SND_NODEFAULT);
    musicPlaying=true;
}
void stopMusicLoop(){if(musicPlaying){PlaySoundW(nullptr,nullptr,0);musicPlaying=false;}}
void playAudio(const std::vector<unsigned char>& wave){
    if(!wave.empty()){PlaySoundW(reinterpret_cast<LPCWSTR>(wave.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);musicPlaying=false;musicResumeFrame=frameNumber+22;}
}
void initBulletSprites() {
    bulletSprites.assign(4,std::vector<COLORREF>(SPR*SPR,RGB(0,0,0)));
    for(int f=0;f<4;f++) for(int y=0;y<SPR;y++) for(int x=0;x<SPR;x++) {
        int dx=x-8,dy=y-8;
        bool core=dx>=-1&&dx<=2&&dy>=-1&&dy<=1;
        bool glow=dx>=-3&&dx<=3&&dy>=-2&&dy<=2;
        bool tail=x<8&&y>=7&&y<=8&&x>=4-f;
        auto& c=bulletSprites[f][y*SPR+x];
        if(core)c=RGB(255,255,235);
        else if(glow)c=RGB(255,205-20*f,65);
        else if(tail)c=RGB(255,120+25*f,35);
    }
}
std::wstring sidecarPath(const wchar_t* name) {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr,exe,MAX_PATH);
    std::wstring path=exe;
    size_t slash=path.find_last_of(L"\\/");
    path=slash==std::wstring::npos?L"":path.substr(0,slash+1);
    return path+name;
}
bool loadProject() {
    std::wstring path=sidecarPath(L"Blockast.blk");
    size_t slash=path.find_last_of(L"\\/");
    std::wstring exeDir=slash==std::wstring::npos?L"":path.substr(0,slash+1);
    wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr,exe,MAX_PATH);
    std::wstring exePath=exe; size_t dot=exePath.find_last_of(L'.');
    if(dot!=std::wstring::npos) {
        std::wstring named=exePath.substr(0,dot)+L".blk";
        std::wifstream test(named);
        if(test.good()) path=named;
    }
    std::wifstream f(path);
    std::wstring tag;
    int version=1;
    if(!(f>>tag>>version)||tag!=L"BLOCKAST_NATIVE") return false;
    f>>playerX>>playerY>>playerAngle>>playerHealth;
    unsigned c1=0,c2=0; f>>c1>>c2;
    skyColor=(COLORREF)c1; floorColor=(COLORREF)c2;
    if(version>=4) f>>showHud>>showCrosshair>>showStartScreen;
    if(version>=5) f>>hudStyle>>hudHealth>>hudAmmo>>hudArmor;
    if(version>=6){f>>musicBpm>>musicStyle>>musicVolume>>sfxTone>>sfxDuration>>sfxWave>>sfxVolume;for(auto&step:musicSteps)f>>step;}
    f.ignore((std::numeric_limits<std::streamsize>::max)(),L'\n');
    std::getline(f,gameTitle);
    for(auto& cell:level) f>>cell;
    size_t n=0; f>>n;
    enemies.clear(); props.clear(); enemies.reserve(std::min<size_t>(n,10000));
    for(size_t i=0;i<std::min<size_t>(n,10000);i++) {
        Enemy e; bool solid=true; float deadTime=0;
        f>>e.type>>e.x>>e.y>>e.hp>>solid;
        if(version>=3) { f>>e.alive>>deadTime; }
        if(e.type==4||e.type==5) {
            e.attackCooldown=25+(int)(i%25);
            enemies.push_back(e);
        } else if(e.type==6||e.type==10) props.push_back({e.type,e.x,e.y,e.alive});
    }
    f>>n; weapons.clear();
    for(size_t i=0;i<std::clamp<size_t>(n,1,100);i++) {
        Weapon w; std::wstring name; std::getline(f>>std::ws,name);
        int type=0,extraAmmo=0; unsigned color=0;
        f>>type>>extraAmmo>>w.pellets>>w.mag>>w.rate>>color;
        w.name=name.empty()?L"Arma":name;
        w.pellets=std::clamp(w.pellets,1,16); w.mag=std::clamp(w.mag,1,250);
        w.rate=std::clamp(w.rate,1.0f,15.0f);
        weapons.push_back(w);
    }
    f>>n; f.ignore((std::numeric_limits<std::streamsize>::max)(),L'\n');
    std::wstring discarded;
    for(size_t i=0;i<std::min<size_t>(n,1000);i++) std::getline(f,discarded);
    f>>n;
    for(size_t i=0;i<std::min<size_t>(n,64);i++)
        for(int k=0;k<64*64;k++){unsigned color;f>>color;}
    f>>n;
    for(size_t i=0;i<std::clamp<size_t>(n,1,200);i++) {
        float a=0,b=0,c=0,d=0; bool flag=false;
        f>>a>>b>>c>>d>>flag;
        for(int k=0;k<64*64;k++){unsigned color;f>>color;}
    }
    if(version>=3) {
        f>>n;
        bulletSprites.assign(std::clamp<size_t>(n,1,100),std::vector<COLORREF>(SPR*SPR));
        for(auto& sprite:bulletSprites) for(auto& color:sprite) { unsigned v=0; f>>v; color=(COLORREF)v; }
    }
    if(!f||weapons.empty()) return false;
    if(bulletSprites.empty()) initBulletSprites();
    weaponIndex=0; ammo=weapons[0].mag;
    if(blocked(playerX,playerY)){playerX=3.5f;playerY=3.5f;}
    return true;
}
void fireBullet() {
    if(weapons.empty()||ammo<=0) return;
    --ammo; playAudio(soundShot);
    int count=std::clamp(weapons[weaponIndex].pellets,1,16);
    for(int i=0;i<count;i++) {
        float spread=(i-(count-1)*.5f)*.018f;
        float a=playerAngle+spread;
        bullets.push_back({playerX+cosf(a)*.42f,playerY+sinf(a)*.42f,a,0});
    }
}
void moveEnemy(Enemy& e) {
    if(!e.alive) return;
    float dx=playerX-e.x,dy=playerY-e.y,d=std::hypot(dx,dy);
    if(e.attackCooldown>0) --e.attackCooldown;
    if(d>11.5f) return;
    if(d<0.92f) {
        if(e.attackCooldown<=0) {
            int absorbed=std::min(playerArmor,1);
            playerArmor-=absorbed;
            playerHealth=std::max(0,playerHealth-(absorbed?1:2)); playAudio(soundDamage);
            e.attackCooldown=52;
            damageFlashUntil=frameNumber+8;
            if(playerHealth==0) gameOver=true;
        }
        return;
    }
    if(e.stagger>0) { --e.stagger; return; }
    float speed=(e.type==5?0.022f:0.017f);
    float sx=dx/d*speed,sy=dy/d*speed;
    if(!blocked(e.x+sx,e.y+sy)) { e.x+=sx;e.y+=sy; }
    else if(!blocked(e.x+sx,e.y)) e.x+=sx;
    else if(!blocked(e.x,e.y+sy)) e.y+=sy;
}
void updateBullets() {
    for(auto it=bullets.begin();it!=bullets.end();) {
        float ox=it->x,oy=it->y;
        float nx=ox+cosf(it->angle)*0.23f,ny=oy+sinf(it->angle)*0.23f;
        ++it->age;
        bool hit=false;
        for(auto& e:enemies) {
            if(!e.alive) continue;
            if(pointSegmentDistance(e.x,e.y,ox,oy,nx,ny)<0.43f) {
                e.hp-=1.0f; e.stagger=5;
                if(e.hp<=0.0f){e.alive=false;playAudio(soundDefeat);}else playAudio(soundHit);
                hit=true; break;
            }
        }
        bool wall=blocked(nx,ny);
        if(hit||wall||it->age>65) it=bullets.erase(it);
        else {it->x=nx;it->y=ny;++it;}
    }
}
void updateMouseClip(){if(!mouseCaptured||!mainWindow)return;RECT r{};GetClientRect(mainWindow,&r);POINT a{r.left,r.top},b{r.right,r.bottom};ClientToScreen(mainWindow,&a);ClientToScreen(mainWindow,&b);RECT clip{a.x,a.y,b.x,b.y};ClipCursor(&clip);}
void recenterMouse(){if(!mouseCaptured||!mainWindow)return;RECT r{};GetClientRect(mainWindow,&r);mouseCenterScreen={(r.left+r.right)/2,(r.top+r.bottom)/2};ClientToScreen(mainWindow,&mouseCenterScreen);SetCursorPos(mouseCenterScreen.x,mouseCenterScreen.y);}
void beginMouseCapture(){if(mouseCaptured||!mainWindow)return;mouseCaptured=true;SetCapture(mainWindow);updateMouseClip();recenterMouse();SetCursor(nullptr);}
void endMouseCapture(){if(!mouseCaptured)return;mouseCaptured=false;ClipCursor(nullptr);if(GetCapture()==mainWindow)ReleaseCapture();SetCursor(LoadCursorW(nullptr,IDC_ARROW));}
float stickAxis(SHORT value,SHORT deadZone){if(std::abs((int)value)<deadZone)return 0.0f;float v=value>0?(float)(value-deadZone)/(32767.0f-deadZone):(float)(value+deadZone)/(32768.0f-deadZone);return std::clamp(v,-1.0f,1.0f);}
void resetGame();
void updateGame() {
    ++frameNumber;
    if(started&&!paused&&!gameOver&&!musicPlaying&&musicEnabled&&frameNumber>=musicResumeFrame)startMusicLoop();
    XINPUT_STATE pad{}; int padSlot=-1;
    for(int i=0;i<XUSER_MAX_COUNT;i++)if(XInputGetState(i,&pad)==ERROR_SUCCESS){padSlot=i;break;}
    bool hasPad=padSlot>=0;
    if(padSlot!=activeController){previousPadButtons=0;activeController=padSlot;}
    controllerConnected=hasPad;
    WORD buttons=hasPad?pad.Gamepad.wButtons:0;
    auto pressed=[&](WORD mask){return (buttons&mask)!=0&&(previousPadButtons&mask)==0;};
    if(!started) {
        if(pressed(XINPUT_GAMEPAD_START)||pressed(XINPUT_GAMEPAD_A)) {
            started=true;playAudio(soundMenu);beginMouseCapture();musicResumeFrame=frameNumber+24;
        }
        previousPadButtons=buttons;
        return;
    }
    if(gameOver) {
        if(pressed(XINPUT_GAMEPAD_A)||pressed(XINPUT_GAMEPAD_START))resetGame();
        previousPadButtons=buttons;
        return;
    }
    if(pressed(XINPUT_GAMEPAD_BACK)) {
        paused=!paused;
        if(paused){endMouseCapture();stopMusicLoop();}else{beginMouseCapture();musicResumeFrame=frameNumber+8;}
        playAudio(soundMenu);
    }
    if(pressed(XINPUT_GAMEPAD_B)) {
        paused=!paused;
        if(paused){endMouseCapture();stopMusicLoop();}else{beginMouseCapture();musicResumeFrame=frameNumber+8;}
        playAudio(soundMenu);
    }
    if(paused) {
        if(pressed(XINPUT_GAMEPAD_A)||pressed(XINPUT_GAMEPAD_START))resetGame();
        previousPadButtons=buttons;
        return;
    }
    const float turn=0.052f,step=0.070f;
    if(keyState[VK_LEFT])playerAngle-=turn;
    if(keyState[VK_RIGHT])playerAngle+=turn;
    float forward=(keyState['W']?1.0f:0.0f)-(keyState['S']?1.0f:0.0f);
    float side=(keyState['D']?1.0f:0.0f)-(keyState['A']?1.0f:0.0f);
    float padForward=0.0f,padSide=0.0f;
    if(hasPad) {
        padForward=stickAxis(pad.Gamepad.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        padSide=stickAxis(pad.Gamepad.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        if(buttons&XINPUT_GAMEPAD_DPAD_UP)padForward=1.0f;
        if(buttons&XINPUT_GAMEPAD_DPAD_DOWN)padForward=-1.0f;
        if(buttons&XINPUT_GAMEPAD_DPAD_LEFT)playerAngle-=turn;
        if(buttons&XINPUT_GAMEPAD_DPAD_RIGHT)playerAngle+=turn;
        playerAngle+=stickAxis(pad.Gamepad.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE)*0.065f;
        if(pressed(XINPUT_GAMEPAD_X)&&!weapons.empty())ammo=weapons[weaponIndex].mag;
        if(pressed(XINPUT_GAMEPAD_Y)&&weapons.size()>1){weaponIndex=(weaponIndex+1)%(int)weapons.size();ammo=weapons[weaponIndex].mag;}
    }
    forward=std::clamp(forward+padForward,-1.0f,1.0f);
    side=std::clamp(side+padSide,-1.0f,1.0f);
    float nx=playerX+cosf(playerAngle)*step*forward-sinf(playerAngle)*step*side;
    float ny=playerY+sinf(playerAngle)*step*forward+cosf(playerAngle)*step*side;
    if(!blocked(nx,playerY))playerX=nx;
    if(!blocked(playerX,ny))playerY=ny;
    bool padFire=hasPad&&pad.Gamepad.bRightTrigger>55;
    if((keyState[VK_SPACE]||padFire)&&frameNumber>=nextShotFrame) {
        fireBullet();
        float rate=weapons.empty()?3.0f:weapons[weaponIndex].rate;
        nextShotFrame=frameNumber+(ULONGLONG)std::max(1.0f,60.0f/rate);
    }
    if(keyState['R']){if(!weapons.empty())ammo=weapons[weaponIndex].mag;keyState['R']=false;}
    for(auto& e:enemies)moveEnemy(e);
    updateBullets();
    for(auto& p:props)if(p.active){float d=std::hypot(playerX-p.x,playerY-p.y);if(d<0.68f){p.active=false;if(p.type==6){playerHealth=std::min(100,playerHealth+30);playAudio(soundHit);}else if(p.type==10){levelComplete=true;gameOver=true;stopMusicLoop();playAudio(soundDefeat);}}}
    previousPadButtons=buttons;
}
void renderStartScreen(HDC dc,int w,int h) {
    fillRect(dc,0,0,w,h,RGB(16,14,25));
    for(int i=0;i<8;i++) {
        int inset=i*13;
        fillRect(dc,inset,inset,w-2*inset,2,RGB(48+i*4,36,68+i*4));
        fillRect(dc,inset,h-inset-2,w-2*inset,2,RGB(48+i*4,36,68+i*4));
    }
    beveledPanel(dc,w/2-250,h/2-140,500,280,RGB(35,30,48),RGB(141,112,178),RGB(8,7,14));
    drawText(dc,w/2-130,h/2-90,gameTitle,RGB(220,190,255),36);
    drawText(dc,w/2-120,h/2-18,L"ARCADE EDITION",RGB(220,184,100),20);
    drawText(dc,w/2-130,h/2+44,L"ENTER / CLIC IZQUIERDO PARA JUGAR",RGB(246,239,220),16);
    drawText(dc,w/2-110,h/2+88,L"ESC  ·  SALIR",RGB(160,150,180),14);
    drawText(dc,w/2-115,h/2+116,controllerConnected?L"MANDO XINPUT DETECTADO":L"WASD + RATÓN",RGB(165,155,185),12);
}
void renderHud(HDC dc,int w,int h) {
    const int top=h-HUD_H;
    COLORREF base=RGB(26,24,34),light=RGB(120,105,135),dark=RGB(8,8,14),accent=RGB(215,166,75);
    if(hudStyle==1){base=RGB(35,20,55);light=RGB(155,102,205);dark=RGB(10,6,20);accent=RGB(186,128,255);}
    if(hudStyle==2){base=RGB(18,34,27);light=RGB(91,150,111);dark=RGB(5,15,9);accent=RGB(123,230,151);}
    fillRect(dc,0,top,w,HUD_H,RGB(5,5,8));
    beveledPanel(dc,8,top+6,w-16,HUD_H-12,base,light,dark);
    const int labelY=top+18,valueY=top+39;
    const int center=w/2;
    const int healthX=24;
    const int ammoX=std::max(center+170,w-205);
    if(hudHealth){
        drawText(dc,healthX,labelY,L"VIDA",accent,14);
        drawText(dc,healthX,valueY,std::to_wstring(std::clamp(playerHealth,0,100)),RGB(245,242,235),27);
        fillRect(dc,healthX,valueY+37,150,10,RGB(8,8,12));
        fillRect(dc,healthX,valueY+37,150*std::clamp(playerHealth,0,100)/100,10,RGB(178,65,76));
    }
    if(hudArmor){
        drawText(dc,center-190,labelY,L"BLINDAJE",accent,12);
        drawText(dc,center-175,valueY+4,std::to_wstring(std::clamp(playerArmor,0,100)),RGB(245,242,235),21);
    }
    beveledPanel(dc,center-48,top+15,96,72,RGB(15,13,22),light,dark);
    drawOval(dc,center-18,top+24,36,36,RGB(175,137,112));
    drawOval(dc,center-12,top+34,8,8,RGB(28,24,29));
    drawOval(dc,center+4,top+34,8,8,RGB(28,24,29));
    fillRect(dc,center-9,top+52,18,3,RGB(78,39,47));
    if(hudAmmo){
        drawText(dc,ammoX,labelY,L"MUNICIÓN",accent,14);
        drawText(dc,ammoX,valueY,std::to_wstring(std::max(0,ammo)),RGB(245,242,235),27);
        if(!weapons.empty())drawText(dc,ammoX,valueY+39,weapons[weaponIndex].name,RGB(205,195,215),12);
    }
    drawText(dc,center-53,top+91,L"BLOCKAST",RGB(170,160,185),10);
}
void renderScene(HDC dc,int w,int sceneH) {
    fillRect(dc,0,0,w,sceneH,skyColor);
    fillRect(dc,0,sceneH/2,w,sceneH/2,floorColor);
    std::vector<float> depth(std::max(1,w),1e9f);
    for(int x=0;x<w;x++) {
        float camera=2.0f*x/std::max(1,w)-1.0f;
        float rayX=cosf(playerAngle)-sinf(playerAngle)*0.66f*camera;
        float rayY=sinf(playerAngle)+cosf(playerAngle)*0.66f*camera;
        int mx=(int)playerX,my=(int)playerY,stepX=rayX<0?-1:1,stepY=rayY<0?-1:1,side=0,wall=0;
        float deltaX=fabsf(1.0f/(rayX==0?0.0001f:rayX));
        float deltaY=fabsf(1.0f/(rayY==0?0.0001f:rayY));
        float nextX=(rayX<0?playerX-mx:mx+1-playerX)*deltaX;
        float nextY=(rayY<0?playerY-my:my+1-playerY)*deltaY;
        for(int i=0;i<100&&!wall;i++) {
            if(nextX<nextY){nextX+=deltaX;mx+=stepX;side=0;}
            else {nextY+=deltaY;my+=stepY;side=1;}
            wall=tileAt(mx,my);
        }
        float distance=std::max(0.06f,side?nextY-deltaY:nextX-deltaX);
        depth[x]=distance;
        int wallHeight=std::min(sceneH*3,(int)(sceneH/distance));
        COLORREF c=wall==1?RGB(117,94,143):RGB(105,115,133);
        if(wall==2)c=RGB(132,103,71);
        float wallU=side?playerY+distance*rayY:playerX+distance*rayX;wallU-=std::floor(wallU);int texU=(int)(wallU*64.0f);
        if((texU%16)==0)c=RGB((int)(GetRValue(c)*.72),(int)(GetGValue(c)*.72),(int)(GetBValue(c)*.72));
        if(side)c=RGB((int)(GetRValue(c)*0.70),(int)(GetGValue(c)*0.70),(int)(GetBValue(c)*0.70));
        int top=(sceneH-wallHeight)/2;
        fillRect(dc,x,top,1,wallHeight,c);
        for(int seam=1;seam<4;seam++){int sy=top+(wallHeight*seam)/4;if(sy>=top&&sy<top+wallHeight&&((texU/8+my+mx)%3)==0)fillRect(dc,x,sy,1,1,RGB(36,31,42));}
        if((x%24)==0) fillRect(dc,x,top,1,wallHeight,RGB(14,12,20));
    }
    for(auto& e:enemies) {
        float dx=e.x-playerX,dy=e.y-playerY;
        float forward=dx*cosf(playerAngle)+dy*sinf(playerAngle);
        float lateral=dy*cosf(playerAngle)-dx*sinf(playerAngle);
        if(forward<=0.12f) continue;
        int size=std::clamp((int)(sceneH/forward*0.46f),3,sceneH*2);
        int sx=(int)(w*0.5f+lateral/forward*w*0.68f-size*0.5f);
        for(int x=std::max(0,sx);x<std::min(w,sx+size);x++) {
            if(forward>=depth[x]) continue;
            if(e.alive) {
                COLORREF body=e.type==5?RGB(142,78,94):RGB(91,153,119);
                fillRect(dc,x,sceneH/2-size/2,size>48?2:1,size,body);
                if(x==sx+size/3) {
                    drawOval(dc,x,sceneH/2-size/2,size/3,size/3,RGB(213,190,157));
                    fillRect(dc,x+size/12,sceneH/2-size/3,size/7,std::max(2,size/18),RGB(30,26,34));
                }
            } else {
                drawOval(dc,sx,sceneH/2+size/4,size,std::max(4,size/4),RGB(70,65,84));
                drawOval(dc,sx+size/8,sceneH/2+size/5,size/4,size/5,RGB(115,100,122));
            }
        }
    }
    for(const auto& p:props)if(p.active){
        float dx=p.x-playerX,dy=p.y-playerY;
        float forward=dx*cosf(playerAngle)+dy*sinf(playerAngle);
        float lateral=dy*cosf(playerAngle)-dx*sinf(playerAngle);
        if(forward<=0.15f)continue;
        int center=(int)(w*0.5f+lateral/forward*w*0.68f);
        if(center<0||center>=w||forward>=depth[center])continue;
        int size=std::clamp((int)(sceneH/forward*0.10f),5,50);
        int sy=sceneH/2+size*2;
        COLORREF color=p.type==6?RGB(90,230,130):RGB(245,190,75);
        drawOval(dc,center-size/2,sy-size/2,size,size,color);
        drawOval(dc,center-size/4,sy-size/4,size/2,size/2,RGB(242,235,214));
    }
    if(!bulletSprites.empty()) {
        const auto& sprite=bulletSprites[(frameNumber/5)%bulletSprites.size()];
        for(const auto& b:bullets) {
            float dx=b.x-playerX,dy=b.y-playerY;
            float forward=dx*cosf(playerAngle)+dy*sinf(playerAngle);
            float lateral=dy*cosf(playerAngle)-dx*sinf(playerAngle);
            if(forward<=0.08f) continue;
            int center=(int)(w*0.5f+lateral/forward*w*0.68f);
            if(center<0||center>=w||forward>=depth[center]) continue;
            int scale=std::clamp((int)(sceneH/forward*0.012f),1,7);
            int ox=center-SPR*scale/2,oy=sceneH/2-SPR*scale/2;
            for(int sy=0;sy<SPR;sy++)for(int sx=0;sx<SPR;sx++) {
                COLORREF c=sprite[sy*SPR+sx];
                if(c!=RGB(0,0,0)) fillRect(dc,ox+sx*scale,oy+sy*scale,scale,scale,c);
            }
        }
    }
    if(showCrosshair) {
        fillRect(dc,w/2-1,sceneH/2-8,2,16,RGB(255,255,245));
        fillRect(dc,w/2-8,sceneH/2-1,16,2,RGB(255,255,245));
    }
    if(frameNumber<damageFlashUntil) fillRect(dc,0,0,w,4,RGB(210,64,78));
}
void render(HDC dc,int w,int h) {
    if(!started) {renderStartScreen(dc,w,h);return;}
    if(gameOver) {
        fillRect(dc,0,0,w,h,RGB(18,14,24));
        drawText(dc,w/2-(levelComplete?105:80),h/2-42,levelComplete?L"NIVEL COMPLETADO":L"FIN DE PARTIDA",levelComplete?RGB(145,230,174):RGB(233,145,151),26);
        drawText(dc,w/2-130,h/2+16,L"Pulsa ENTER para volver a jugar",RGB(235,225,210),16);
        return;
    }
    int sceneH=std::max(100,showHud?h-HUD_H:h);
    renderScene(dc,w,sceneH);
    if(showHud) renderHud(dc,w,h);
    else drawText(dc,12,h-24,L"HUD desactivado  ·  Salud "+std::to_wstring(playerHealth)+L"  ·  Munición "+std::to_wstring(ammo),RGB(235,230,220),14);
    drawText(dc,std::max(12,w-205),12,controllerConnected?L"MANDO XINPUT OK":L"RATÓN / TECLADO",RGB(220,210,232),12);
    if(paused) {
        beveledPanel(dc,w/2-175,sceneH/2-72,350,144,RGB(34,28,47),RGB(158,123,195),RGB(8,7,15));
        drawText(dc,w/2-43,sceneH/2-38,L"PAUSA",RGB(220,190,255),26);
        drawText(dc,w/2-105,sceneH/2+8,L"ESC  ·  CONTINUAR",RGB(245,235,216),15);
        drawText(dc,w/2-78,sceneH/2+42,L"ENTER  ·  REINICIAR",RGB(180,170,195),13);
    }
}
void resetGame() {
    playerX=3.5f;playerY=3.5f;playerAngle=0;
    playerHealth=100;playerArmor=35;ammo=weapons.empty()?12:weapons[0].mag;
    weaponIndex=0;paused=false;gameOver=false;bullets.clear();frameNumber=0;
    for(auto& e:enemies){e.alive=true;e.hp=e.type==5?5.0f:3.0f;e.attackCooldown=25;e.stagger=0;}
    for(auto& p:props)p.active=true;levelComplete=false;
}
LRESULT CALLBACK gameProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    switch(message) {
    case WM_KEYDOWN:
        if(!started) {
            if(wp==VK_RETURN){started=true;playAudio(soundMenu);beginMouseCapture();InvalidateRect(hwnd,nullptr,FALSE);}
            else if(wp==VK_ESCAPE){DestroyWindow(hwnd);}
            return 0;
        }
        if(gameOver) {if(wp==VK_RETURN)resetGame();return 0;}
        if(wp<256)keyState[wp]=true;
        if(wp==VK_ESCAPE||wp==VK_RETURN&&paused){if(wp==VK_ESCAPE)paused=!paused;else paused=false;if(paused){endMouseCapture();stopMusicLoop();}else{beginMouseCapture();musicResumeFrame=frameNumber+8;}playAudio(soundMenu);}
        if(paused&&wp==VK_RETURN)resetGame();
        if(wp=='Q'&&weapons.size()>1){weaponIndex=(weaponIndex+1)%(int)weapons.size();ammo=weapons[weaponIndex].mag;}
        if(wp=='R'&&!weapons.empty())ammo=weapons[weaponIndex].mag;
        return 0;
    case WM_LBUTTONDOWN:
        if(!started){started=true;beginMouseCapture();playAudio(soundMenu);musicResumeFrame=frameNumber+24;}
        else if(gameOver){resetGame();beginMouseCapture();}
        else if(paused){paused=false;beginMouseCapture();}
        else keyState[VK_SPACE]=true;
        InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_LBUTTONUP: keyState[VK_SPACE]=false;return 0;
    case WM_INPUT: {
        if(mouseCaptured&&started&&!paused&&!gameOver){
            RAWINPUT raw{};UINT size=sizeof(raw);
            if(GetRawInputData((HRAWINPUT)lp,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER))==size&&raw.header.dwType==RIM_TYPEMOUSE){
                playerAngle+=(float)raw.data.mouse.lLastX*0.0045f;
                if(mouseCenterScreen.x||mouseCenterScreen.y)SetCursorPos(mouseCenterScreen.x,mouseCenterScreen.y);
                InvalidateRect(hwnd,nullptr,FALSE);
            }
        }
        return DefWindowProcW(hwnd,message,wp,lp);
    }
    case WM_SETFOCUS: if(started&&!paused&&!gameOver)beginMouseCapture();return 0;
    case WM_KILLFOCUS: endMouseCapture();std::fill(keyState.begin(),keyState.end(),false);return 0;
    case WM_SIZE: updateMouseClip();if(mouseCaptured)recenterMouse();return 0;
    case WM_CAPTURECHANGED: if(mouseCaptured&&GetCapture()!=hwnd)endMouseCapture();return 0;
    case WM_SETCURSOR: if(mouseCaptured){SetCursor(nullptr);return TRUE;}break;
    case WM_KEYUP: if(wp<256)keyState[wp]=false;return 0;
    case WM_TIMER: updateGame();InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);RECT r;GetClientRect(hwnd,&r);
        int w=std::max(1,(int)r.right),h=std::max(1,(int)r.bottom);
        HDC memory=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,w,h);
        HGDIOBJ old=SelectObject(memory,bitmap);
        render(memory,w,h);BitBlt(dc,0,0,w,h,memory,0,0,SRCCOPY);
        SelectObject(memory,old);DeleteObject(bitmap);DeleteDC(memory);EndPaint(hwnd,&ps);return 0;
    }
    case WM_DESTROY:KillTimer(hwnd,1);endMouseCapture();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE hInstance,HINSTANCE,PWSTR,int show) {
    instanceHandle=hInstance;initBulletSprites();
    if(!loadProject()) {
        MessageBoxW(nullptr,L"No se encontró un proyecto .blk válido junto a este ejecutable. Exporta el juego desde Blockast y conserva los dos archivos juntos.",L"Blockast",MB_ICONWARNING|MB_OK);
        return 2;
    }
    initAudio();
    started=!showStartScreen;
    WNDCLASSW cls{};cls.lpfnWndProc=gameProc;cls.hInstance=hInstance;
    cls.lpszClassName=L"BlockastGameWindow";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hIcon=LoadIconW(hInstance,MAKEINTRESOURCEW(IDI_APP_ICON));
    cls.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    if(!RegisterClassW(&cls))return 1;
    mainWindow=CreateWindowExW(WS_EX_COMPOSITED,cls.lpszClassName,gameTitle.c_str(),
        WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,
        nullptr,nullptr,hInstance,nullptr);
    if(!mainWindow)return 2;
    RAWINPUTDEVICE mouseDevice{};mouseDevice.usUsagePage=0x01;mouseDevice.usUsage=0x02;mouseDevice.dwFlags=RIDEV_INPUTSINK;mouseDevice.hwndTarget=mainWindow;if(!RegisterRawInputDevices(&mouseDevice,1,sizeof(mouseDevice)))MessageBoxW(mainWindow,L"No se pudo registrar la entrada de ratón. Comprueba los permisos del sistema.",L"Blockast",MB_ICONWARNING|MB_OK);
    SetTimer(mainWindow,1,16,nullptr);
    ShowWindow(mainWindow,show);UpdateWindow(mainWindow);if(started)beginMouseCapture();
    MSG message{};
    while(GetMessageW(&message,nullptr,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
    return (int)message.wParam;
}
