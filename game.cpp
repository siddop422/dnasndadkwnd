// Windows x64 builds are produced by .github/workflows/build-windows.yml
// ============================================================================
//  DOOMLIKE — a single-file DOOM-style raycaster in C++ (SDL2)
//
//  BUILD:
//    Linux : g++ -O2 -std=c++17 doomlike.cpp -o doomlike $(pkg-config --cflags --libs sdl2)
//    macOS : clang++ -O2 -std=c++17 doomlike.cpp -o doomlike $(pkg-config --cflags --libs sdl2)
//    Win   : g++ -O2 -std=c++17 doomlike.cpp -o doomlike.exe -lmingw32 -lSDL2main -lSDL2 -lSDL2  (MinGW + SDL2 dev)
//
//  CONTROLS: WASD move · mouse look · click/space shoot · E use doors/exit ·
//            Shift run · Tab map · M mute · P/Esc pause · 1/2/3 difficulty
// ============================================================================
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>
#include <algorithm>

// ---------------------------------------------------------------- constants
static const int VW = 640, VH = 352, HUDH = 48, FH = VH + HUDH; // view + hud
static const int TS = 64;                                       // texture size
static const float PI = 3.14159265358979f;
static const int MAXPART = 220;

static inline float clampf(float v, float a, float b){ return v<a?a:(v>b?b:v); }
static inline int   clampi(int v, int a, int b){ return v<a?a:(v>b?b:v); }
static uint32_t g_rng = 0x12345678;
static inline float rnd01(){ g_rng = g_rng*1664525u + 1013904223u; return (g_rng>>8)*(1.0f/16777216.0f); }
static inline float rnd(float a, float b){ return a + (b-a)*rnd01(); }
static inline int hash2(int x, int y, int s){
    uint32_t h = (uint32_t)(x*374761393 + y*668265263 + s*974711);
    h = (h^(h>>13))*1274126177u; return (int)((h^(h>>16))&255);
}
static inline uint32_t rgb(int r,int g,int b){ return 0xFF000000u|(clampi(r,0,255)<<16)|(clampi(g,0,255)<<8)|clampi(b,0,255); }

// ---------------------------------------------------------------- framebuffer
static uint32_t fb[VW*FH];
static float    zbuf[VW];
static uint16_t vign[VW*VH];

static inline void put(int x,int y,uint32_t c){ if((unsigned)x<(unsigned)VW && (unsigned)y<(unsigned)FH) fb[y*VW+x]=c; }
static inline void blendPut(int x,int y,int r,int g,int b,int a){
    if((unsigned)x>=(unsigned)VW||(unsigned)y>=(unsigned)FH) return;
    uint32_t d=fb[y*VW+x];
    fb[y*VW+x]=rgb(r*a/255+((d>>16)&255)*(255-a)/255, g*a/255+((d>>8)&255)*(255-a)/255, b*a/255+(d&255)*(255-a)/255);
}
static void fillRect(int x,int y,int w,int h,uint32_t c){ for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) put(i,j,c); }
static void fillRectA(int x,int y,int w,int h,int r,int g,int b,int a){ for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) blendPut(i,j,r,g,b,a); }

// ---------------------------------------------------------------- 5x7 font
static const uint8_t FONT[52][7] = {
{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},
{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},{0x1F,0x01,0x02,0x04,0x08,0x08,0x08},{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},
{0x1C,0x12,0x11,0x11,0x11,0x12,0x1C},{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F},{0x11,0x11,0x11,0x1F,0x11,0x11,0x11},{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},
{0x07,0x02,0x02,0x02,0x02,0x12,0x0C},{0x11,0x12,0x14,0x18,0x14,0x12,0x11},{0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
{0x11,0x1B,0x15,0x15,0x11,0x11,0x11},{0x11,0x19,0x15,0x13,0x11,0x11,0x11},{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},
{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D},{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},{0x1F,0x04,0x04,0x04,0x04,0x04,0x04},{0x11,0x11,0x11,0x11,0x11,0x11,0x0E},
{0x11,0x11,0x11,0x11,0x11,0x0A,0x04},{0x11,0x11,0x11,0x15,0x15,0x15,0x0A},{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
{0x11,0x11,0x0A,0x04,0x04,0x04,0x04},{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
{0,0,0,0,0,0,0},{0x19,0x19,0x02,0x04,0x08,0x13,0x13},{0,0,0,0,0,0x0C,0x0C},{0,0,0,0,0x0C,0x04,0x08},
{0x04,0x04,0x04,0x04,0x04,0,0x04},{0x0E,0x11,0x01,0x02,0x04,0,0x04},{0,0x0C,0x0C,0,0x0C,0x0C,0},
{0,0,0,0x1F,0,0,0},{0x01,0x01,0x02,0x04,0x08,0x10,0x10},{0x04,0x04,0x08,0,0,0,0},
{0x02,0x04,0x08,0x08,0x08,0x04,0x02},{0x08,0x04,0x02,0x02,0x02,0x04,0x08},{0,0x04,0x04,0x1F,0x04,0x04,0},
{0x02,0x04,0x08,0x10,0x08,0x04,0x02},{0x08,0x04,0x02,0x01,0x02,0x04,0x08},{0,0,0x1F,0,0x1F,0,0}};
static const uint8_t* glyph(char c){
    if(c>='0'&&c<='9') return FONT[c-'0'];
    if(c>='A'&&c<='Z') return FONT[10+c-'A'];
    if(c>='a'&&c<='z') return FONT[10+c-'a'];
    switch(c){case '%':return FONT[37];case '.':return FONT[38];case ',':return FONT[39];case '!':return FONT[40];
    case '?':return FONT[41];case ':':return FONT[42];case '-':return FONT[43];case '/':return FONT[44];
    case '\'':return FONT[45];case '(':return FONT[46];case ')':return FONT[47];case '+':return FONT[48];
    case '<':return FONT[49];case '>':return FONT[50];case '=':return FONT[51];default:return FONT[36];}
}
static void drawTextTo(uint32_t* buf,int bw,int bh,int x,int y,const char* s,int sc,uint32_t col){
    for(const char* p=s;*p;p++,x+=6*sc){ const uint8_t* g=glyph(*p);
        for(int r=0;r<7;r++) for(int c=0;c<5;c++) if(g[r]&(1<<(4-c)))
            for(int j=0;j<sc;j++) for(int i=0;i<sc;i++){ int px=x+c*sc+i,py=y+r*sc+j;
                if((unsigned)px<(unsigned)bw&&(unsigned)py<(unsigned)bh) buf[py*bw+px]=col; } }
}
static void drawText(int x,int y,const char* s,int sc,uint32_t col){ drawTextTo(fb,VW,FH,x,y,s,sc,col); }
static int textW(const char* s,int sc){ return (int)strlen(s)*6*sc-sc; }
static void drawTextC(int y,const char* s,int sc,uint32_t col){ drawText((VW-textW(s,sc))/2,y,s,sc,col); }
static void drawTextGrad(int x,int y,const char* s,int sc,int r0,int g0,int b0,int r1,int g1,int b1){
    for(const char* p=s;*p;p++,x+=6*sc){ const uint8_t* g=glyph(*p);
        for(int r=0;r<7;r++){ float t=r/6.0f; uint32_t col=rgb((int)(r0+(r1-r0)*t),(int)(g0+(g1-g0)*t),(int)(b0+(b1-b0)*t));
            for(int c=0;c<5;c++) if(g[r]&(1<<(4-c))) fillRect(x+c*sc,y+r*sc,sc,sc,col); } }
}

// ---------------------------------------------------------------- textures
enum { T_BRICK,T_TECH,T_STONE,T_METAL,T_DOOR,T_DOOR_R,T_DOOR_B,T_EXIT,T_FLOOR,T_CEIL, NTEX };
static uint32_t tex[NTEX][TS*TS];
static void genTextures(){
    for(int y=0;y<TS;y++) for(int x=0;x<TS;x++){
        int n=hash2(x,y,7), i=y*TS+x;
        { // brick
            int by=y/16, off=(by%2)*16, bx=(x+off)/32;
            bool mortar=(y%16<2)||(((x+off)%32)<2);
            int v=hash2(bx,by,3)*20/255-10;
            tex[T_BRICK][i]= mortar?rgb(62,52,50):rgb(142+v+n*10/255-5, 62+v/2, 46+v/2);
        }
        { // tech panel
            bool seam=(x%32<2)||(y%32<2);
            bool strip=(y>=28&&y<=33);
            bool rivet=((x%32==5||x%32==26)&&(y%32==5||y%32==26));
            int v=n*14/255-7;
            tex[T_TECH][i]= rivet?rgb(170,180,175): strip?rgb(50+v,200+v,110+v): seam?rgb(40,46,44):rgb(88+v,98+v,94+v);
        }
        { // stone
            bool mortar=(y%16<2)||(x%32<2);
            int v=hash2(x/32,y/16,11)*24/255-12;
            bool crack=hash2(x,y,23)>246;
            tex[T_STONE][i]= crack?rgb(50,48,46): mortar?rgb(58,56,54):rgb(112+v+n*12/255-6,108+v+n*12/255-6,102+v);
        }
        { // metal + hazard band
            bool rib=(x%8<2); int v=n*12/255-6;
            uint32_t c= rib?rgb(52,56,78):rgb(84+v,90+v,116+v);
            if(y>=24&&y<=39) c=((x+y)%16<8)?rgb(198+v,168+v,40):rgb(44,44,50);
            tex[T_METAL][i]=c;
        }
        { // doors
            bool rib=(y%10<2), seam=(x>=30&&x<=33); int v=n*10/255-5;
            uint32_t base= seam?rgb(40,42,48): rib?rgb(88,92,102):rgb(126+v,130+v,142+v);
            if(y>=52&&((x+y)%12<6)) base=rgb(190,160,40);
            tex[T_DOOR][i]=base;
            uint32_t r=base,b=base;
            if(x>=22&&x<=41&&y>=20&&y<=39){ bool edge=(x==22||x==41||y==20||y==39);
                r=edge?rgb(30,10,10):rgb(210,40,40); b=edge?rgb(10,10,30):rgb(50,90,230);
                if(x>=29&&x<=34&&y>=26&&y<=33){ r=rgb(40,8,8); b=rgb(8,8,40);} }
            tex[T_DOOR_R][i]=r; tex[T_DOOR_B][i]=b;
        }
        { // exit switch
            bool frame=(x<6||x>57||y<6||y>57);
            bool panel=(x>=16&&x<=47&&y>=16&&y<=47);
            tex[T_EXIT][i]= frame?rgb(110,115,130): panel?rgb(30,190+(n*40/255),80):rgb(46,50,56);
        }
        { // floor / ceiling
            bool grout=(x%32<2)||(y%32<2); int v=n*16/255-8;
            tex[T_FLOOR][i]= grout?rgb(38,32,30):rgb(74+v,62+v,56+v);
            bool light=((x%32>=12&&x%32<=19)&&(y%32>=12&&y%32<=19));
            tex[T_CEIL][i]= light?rgb(150,148,118): ((x%32<1||y%32<1)?rgb(30,28,34):rgb(48+v/2,45+v/2,54+v/2));
        }
    }
    drawTextTo(tex[T_EXIT],TS,TS,20,28,"EXIT",1,rgb(6,40,14));
}
static int cellTex(char c){
    switch(c){case '#':return T_BRICK;case 'T':return T_TECH;case 'S':return T_STONE;case 'M':return T_METAL;
    case 'D':return T_DOOR;case 'R':return T_DOOR_R;case 'B':return T_DOOR_B;case 'X':return T_EXIT;default:return T_BRICK;}
}

// ---------------------------------------------------------------- sprites
struct Sprite { int w,h; std::vector<uint32_t> px; };
typedef std::unordered_map<char,uint32_t> Pal;
static Sprite makeSprite(std::vector<std::string> rows, const Pal& pal, int sc=4){
    size_t w=0; for(auto&r:rows) w=std::max(w,r.size());
    Sprite s; s.w=(int)w*sc; s.h=(int)rows.size()*sc; s.px.assign(s.w*s.h,0);
    for(size_t y=0;y<rows.size();y++) for(size_t x=0;x<rows[y].size();x++){
        char c=rows[y][x]; if(c=='.') continue; auto it=pal.find(c); if(it==pal.end()) continue;
        for(int j=0;j<sc;j++) for(int i=0;i<sc;i++) s.px[(y*sc+j)*s.w+(x*sc+i)]=it->second;
    } return s;
}
enum { SP_GR_A,SP_GR_B,SP_GR_ATK,SP_GR_DEAD, SP_IM_A,SP_IM_B,SP_IM_ATK,SP_IM_DEAD,
       SP_BR_A,SP_BR_B,SP_BR_ATK,SP_BR_DEAD, SP_MED,SP_AMMO,SP_ARMOR,SP_RKEY,SP_BKEY,SP_FIRE,
       SP_GUN,SP_GUNFIRE, NSPR };
static Sprite spr[NSPR];
static void genSprites(){
    Pal gr={{'h',rgb(72,92,52)},{'H',rgb(46,60,36)},{'s',rgb(222,172,132)},{'e',rgb(20,20,20)},
            {'b',rgb(92,112,62)},{'B',rgb(60,76,46)},{'g',rgb(58,58,64)},{'G',rgb(124,124,134)},
            {'l',rgb(52,56,42)},{'k',rgb(28,28,28)},{'m',rgb(255,222,90)},{'r',rgb(178,28,28)}};
    std::vector<std::string> grTop={
    "................",".....hhhhhh.....","....hhhhhhhh....","....HssssssH....","....HsessseH....",
    ".....ssssss.....","....bbbbbbbb....","...BbbbbbbbbB...","...BbbggggbbB...","...sBgGGGGgBs...",
    "....bgggggb.....",".....llllll....."};
    auto mk=[&](std::vector<std::string> top,std::vector<std::string> legs){ top.insert(top.end(),legs.begin(),legs.end()); return makeSprite(top,gr); };
    spr[SP_GR_A]=mk(grTop,{".....ll..ll.....","....ll....ll....","....kk....kk....","................"});
    spr[SP_GR_B]=mk(grTop,{"....ll....ll....",".....ll..ll.....","....kk....kk....","................"});
    { auto t=grTop; t[6]="....bbbbbbm....."; t[7]="...BbbbbbmmBB..."; t[8]="...BbbgggGmmb...";
      spr[SP_GR_ATK]=mk(t,{".....ll..ll.....","....ll....ll....","....kk....kk....","................"}); }
    spr[SP_GR_DEAD]=makeSprite({"................","................","................","................","................","................",
    "................","................","................","................","...hhhh.........","..Hssssbbbbb....",
    ".rBsbbbbbblll...","rrbbbbbbbbllkk..",".rrrrrrrrrrr....","................"},gr);

    Pal im={{'d',rgb(152,82,50)},{'D',rgb(100,50,30)},{'e',rgb(255,64,30)},{'c',rgb(232,222,200)},
            {'h',rgb(222,202,172)},{'m',rgb(60,10,10)},{'f',rgb(255,150,40)},{'F',rgb(255,232,120)}};
    std::vector<std::string> imTop={
    "................","...h........h...","...hh......hh...","....dddddddd....","...ddeeddeed....",
    "...dddddddddd...","....dmmmmmmd....","...DddddddddD...","..cDddddddddDc..","..c.dddddddd.c..",
    "....DddddddD...."};
    auto mki=[&](std::vector<std::string> top,std::vector<std::string> legs){ top.insert(top.end(),legs.begin(),legs.end()); return makeSprite(top,im); };
    spr[SP_IM_A]=mki(imTop,{"....dd....dd....","...dd......dd...","...D........D...","..cc........cc..","................"});
    spr[SP_IM_B]=mki(imTop,{"...dd......dd...","....dd....dd....","....D......D....","...cc......cc...","................"});
    { auto t=imTop; t[0]="..f........f...."; t[1]=".fFf......fFf..."; t[2]="...h......h.....";
      spr[SP_IM_ATK]=mki(t,{"....dd....dd....","...dd......dd...","...D........D...","..cc........cc..","................"}); }
    spr[SP_IM_DEAD]=makeSprite({"................","................","................","................","................","................",
    "................","................","................","................","................","...dddddd.......",
    "..Dddeeddd......",".cdddddDddcc....","..DDDDDDDD......","................"},im);

    Pal br={{'p',rgb(202,112,112)},{'P',rgb(150,70,70)},{'e',rgb(255,255,90)},{'t',rgb(242,242,222)},
            {'m',rgb(120,20,20)},{'h',rgb(92,62,62)}};
    std::vector<std::string> brTop={
    "................","....pppppppp....","...pppppppppp...","..ppeppppppep...","..pppppppppppp..",
    "..pPmmmmmmmmPp..","..pPmtmtmttmPp..",".pppppppppppppp.",".pPppppppppppPp.",".pp.pppppppp.pp.",
    "....PppppppP...."};
    auto mkb=[&](std::vector<std::string> top,std::vector<std::string> legs){ top.insert(top.end(),legs.begin(),legs.end()); return makeSprite(top,br); };
    spr[SP_BR_A]=mkb(brTop,{"....pp....pp....","...pp......pp...","...Pp......pP...","..hh........hh..","................"});
    spr[SP_BR_B]=mkb(brTop,{"...pp......pp...","....pp....pp....","...pP......Pp...","..hh........hh..","................"});
    { auto t=brTop; t[5]="..pPmmmmmmmmPp.."; t[6]="..pPtmtmmtmtPp.."; t[3]="..ppeppppppep...";
      spr[SP_BR_ATK]=mkb(t,{"....pp....pp....","...pp......pp...","...Pp......pP...","..hh........hh..","................"}); }
    spr[SP_BR_DEAD]=makeSprite({"................","................","................","................","................","................",
    "................","................","................","................","..pppppppp......",".pPppppppppp....",
    "ppppppppppppp...",".PPPPPPPPPPP....","..mmmmmmmm......","................"},br);

    spr[SP_MED]=makeSprite({"................","................","................","................","....wwwwwwww....",
    "...wWWWWWWWWw...","...wWWWrrWWWw...","...wWWWrrWWWw...","...wWrrrrrrWw...","...wWrrrrrrWw...",
    "...wWWWrrWWWw...","...wWWWrrWWWw...","...wWWWWWWWWw...","....wwwwwwww....","................","................"},
    {{'w',rgb(196,196,196)},{'W',rgb(242,242,242)},{'r',rgb(222,30,30)}});
    spr[SP_AMMO]=makeSprite({"................","................","................","................","....gggggggg....",
    "...gGGGGGGGGg...","...gGyyyyyyGg...","...gGyGyGyGGg...","...gGyyyyyyGg...","...gGGGGGGGGg...",
    "....gggggggg....","................","................","................","................","................"},
    {{'g',rgb(60,80,44)},{'G',rgb(96,124,66)},{'y',rgb(232,196,60)}});
    spr[SP_ARMOR]=makeSprite({"................","................","................","....vvvvvvvv....","...vVVVVVVVVv...",
    "..vVVvVVVVvVVv..","..vVVVVVVVVVVv..","...vVVVVVVVVv...","...vVVVVVVVVv...","....vvvvvvvv....",
    "................","................","................","................","................","................"},
    {{'v',rgb(30,110,50)},{'V',rgb(60,200,96)}});
    auto key=[](uint32_t c){ return makeSprite({"................","................","................",".....kkkk.......",
    "....kk..kk......","....kk..kk......",".....kkkk.......","......kk........","......kk........",
    "......kkk.......","......kk........","......kkk.......","................","................","................","................"},{{'k',c}}); };
    spr[SP_RKEY]=key(rgb(230,40,40)); spr[SP_BKEY]=key(rgb(60,110,240));
    spr[SP_FIRE]=makeSprite({"................","................","......ffff......","....ffFFFFff....","...fFFFFFFFFf...",
    "..fFFFwwWWFFf...","..fFFwWWWWFFf...","..fFFwWWWWFFf...","..fFFFwwWWFFf...","...fFFFFFFFFf...",
    "....ffFFFFff....","......ffff......","................","................","................","................"},
    {{'f',rgb(255,120,20)},{'F',rgb(255,200,60)},{'w',rgb(255,240,180)},{'W',rgb(255,255,235)}});

    Pal gun={{'b',rgb(52,52,58)},{'B',rgb(120,122,132)},{'g',rgb(70,72,80)},{'w',rgb(110,70,40)},
             {'W',rgb(150,98,56)},{'h',rgb(222,172,132)},{'H',rgb(180,128,92)},{'m',rgb(255,200,70)},{'M',rgb(255,250,210)}};
    std::vector<std::string> gunRows={
    "..........bb............","..........bb............",".........bBBb...........",".........bBBb...........",
    ".........bBBb...........",".........bBBb...........",".........bBBb...........","........gbBBbg..........",
    "........gbbbbg..........","........wwwwww..........",".......wwWWWWww.........",".......wwWWWWww.........",
    "......hhhwwwwhhh........",".....hhHHhhhhHHhh.......",".....hHHHhhhhHHHh.......","....hhHHHhhhhHHHhh......",
    "....hHHHHhhhhHHHHh......","...hhHHHHhhhhHHHHhh.....","...hHHHHHhhhhHHHHHh.....","..hhHHHHHhhhhHHHHHhh...."};
    spr[SP_GUN]=makeSprite(gunRows,gun,4);
    { auto f=gunRows; f[0]="..........MM............"; f[1]=".....m...MMMM...m......."; f[2]="......m.MMMMMM.m........";
      f[3]=".......mMMMMMMm........."; f[4]="........mMMMMm.........."; spr[SP_GUNFIRE]=makeSprite(f,gun,4); }
}

// ---------------------------------------------------------------- audio
enum { SND_SHOTGUN,SND_PUMP,SND_EMPTY,SND_GSIGHT,SND_ISIGHT,SND_BSIGHT,SND_GFIRE,SND_FIREBALL,SND_EXPLODE,
       SND_BITE,SND_PAIN,SND_EPAIN,SND_EDEATH,SND_PDEATH,SND_PICKUP,SND_KEY,SND_DOOR,SND_EXIT,SND_HEART, NSND };
static std::vector<float> snd[NSND], music;
static struct Active { int id; size_t pos; float vol; };
static std::vector<Active> active;
static size_t musicPos=0; static bool muted=false; static SDL_AudioDeviceID adev=0;
static std::vector<float> synth(float dur,std::function<float(float)> f){
    int n=(int)(dur*44100); std::vector<float> v(n);
    for(int i=0;i<n;i++){ float s=f(i/44100.0f); v[i]=clampf(s,-1,1); } return v;
}
static void buildAudio(){
    float p2=2*PI;
    snd[SND_SHOTGUN]=synth(0.4f,[&](float t){ return rnd01()*2*expf(-t*16)*0.9f-0.9f*expf(-t*16)+sinf(p2*85*t)*expf(-t*9)*0.7f+sinf(p2*45*t)*expf(-t*6)*0.5f; });
    snd[SND_PUMP]=synth(0.12f,[&](float t){ float e=expf(-t*80)+(t>0.06f?expf(-(t-0.06f)*80):0); return (rnd01()*2-1)*0.4f*e; });
    snd[SND_EMPTY]=synth(0.06f,[&](float t){ return (rnd01()*2-1)*expf(-t*120)*0.4f; });
    snd[SND_GSIGHT]=synth(0.35f,[&](float t){ float e=fminf(t*20,1)*expf(-t*5); return (sinf(p2*(100*t-60*t*t))*0.6f+sinf(p2*(150*t-90*t*t))*0.3f+(rnd01()*2-1)*0.2f)*e; });
    snd[SND_ISIGHT]=synth(0.45f,[&](float t){ float e=fminf(t*25,1)*expf(-t*4)*(0.7f+0.3f*sinf(p2*18*t)); return (sinf(p2*(320*t-180*t*t))*0.5f+sinf(p2*(480*t-260*t*t))*0.25f+(rnd01()*2-1)*0.15f)*e; });
    snd[SND_BSIGHT]=synth(0.5f,[&](float t){ float e=fminf(t*15,1)*expf(-t*4); return (sinf(p2*(70*t-30*t*t))*0.7f+(rnd01()*2-1)*0.3f)*e; });
    snd[SND_GFIRE]=synth(0.18f,[&](float t){ return (rnd01()*2-1)*expf(-t*30)*0.8f+sinf(p2*120*t)*expf(-t*25)*0.4f; });
    snd[SND_FIREBALL]=synth(0.3f,[&](float t){ return (rnd01()*2-1)*0.5f*(0.5f+0.5f*sinf(p2*(500*t-600*t*t)))*expf(-t*6)+sinf(p2*(300*t-300*t*t))*0.3f*expf(-t*5); });
    snd[SND_EXPLODE]=synth(0.45f,[&](float t){ return (rnd01()*2-1)*expf(-t*10)*0.9f+sinf(p2*55*t)*expf(-t*8)*0.8f; });
    snd[SND_BITE]=synth(0.15f,[&](float t){ return (rnd01()*2-1)*expf(-t*40)*0.7f*(0.5f+0.5f*sinf(p2*30*t))+sinf(p2*90*t)*expf(-t*30)*0.4f; });
    snd[SND_PAIN]=synth(0.25f,[&](float t){ float e=expf(-t*8)*fminf(t*40,1); return ((sinf(p2*(130*t-120*t*t))>0?0.5f:-0.5f)+(rnd01()*2-1)*0.2f)*e; });
    snd[SND_EPAIN]=synth(0.18f,[&](float t){ return sinf(p2*(200*t-250*t*t))*0.6f*expf(-t*12); });
    snd[SND_EDEATH]=synth(0.5f,[&](float t){ return sinf(p2*(160*t-140*t*t))*0.6f*expf(-t*5)+(rnd01()*2-1)*0.3f*expf(-t*6); });
    snd[SND_PDEATH]=synth(0.8f,[&](float t){ return sinf(p2*(110*t-80*t*t))*0.7f*expf(-t*3)+(rnd01()*2-1)*0.3f*expf(-t*4); });
    snd[SND_PICKUP]=synth(0.12f,[&](float t){ return (t<0.06f?sinf(p2*660*t):sinf(p2*990*t))*0.4f*expf(-t*10); });
    snd[SND_KEY]=synth(0.3f,[&](float t){ float f=t<0.1f?523:(t<0.2f?659:784); return sinf(p2*f*t)*0.4f*expf(-fmodf(t,0.1f)*12); });
    snd[SND_DOOR]=synth(0.5f,[&](float t){ float e=fminf(t*8,1)*clampf((0.5f-t)*8,0,1); return ((rnd01()*2-1)*0.25f*(0.5f+0.5f*sinf(p2*8*t))+sinf(p2*(80*t+60*t*t))*0.2f)*e; });
    snd[SND_EXIT]=synth(0.9f,[&](float t){ float f=t<0.2f?329.6f:(t<0.4f?392:(t<0.6f?493.9f:659.3f)); return sinf(p2*f*t)*0.4f*expf(-fmodf(t,0.2f)*6)+sinf(p2*659.3f*t)*(t>0.6f?0.2f:0); });
    snd[SND_HEART]=synth(0.25f,[&](float t){ return sinf(p2*50*t)*expf(-t*25)*0.9f+(t>0.12f?sinf(p2*45*(t-0.12f))*expf(-(t-0.12f)*25)*0.7f:0); });
    // ambient music loop: dark bass pulse + eerie pad
    int n=44100*8; music.resize(n);
    const float notes[4]={82.4f,82.4f,98.0f,110.0f};
    for(int i=0;i<n;i++){ float t=i/44100.0f; int seg=(int)(t/2); float lt=fmodf(t,2.0f);
        float f=notes[seg]; float e=fminf(lt*6,1)*clampf((2-lt)*3,0,1);
        float bass=(sinf(p2*f*t)*0.4f+(2*fmodf(t*f,1)-1)*0.18f)*e;
        float pad=sinf(p2*329.6f*t)*0.05f*(0.5f+0.5f*sinf(p2*0.25f*t))+sinf(p2*493.9f*t)*0.04f*(0.5f+0.5f*sinf(p2*0.17f*t+1));
        music[i]=clampf(bass+pad+(rnd01()*2-1)*0.012f,-1,1);
    }
}
static void SDLCALL audioCB(void*,Uint8* stream,int len){
    int16_t* out=(int16_t*)stream; int n=len/2;
    if(muted){ memset(stream,0,len); musicPos=(musicPos+n)%music.size(); active.clear(); return; }
    for(int i=0;i<n;i++){
        float v=music[musicPos]*0.5f; musicPos++; if(musicPos>=music.size()) musicPos=0;
        for(auto& a:active){ if(a.pos<snd[a.id].size()){ v+=snd[a.id][a.pos]*a.vol; a.pos++; } }
        out[i]=(int16_t)(clampf(v,-1,1)*32000);
    }
    for(int i=(int)active.size()-1;i>=0;i--) if(active[i].pos>=snd[active[i].id].size()) active.erase(active.begin()+i);
}
static void playSound(int id,float vol=1){
    if(muted||!adev) return;
    SDL_LockAudioDevice(adev);
    if(active.size()>24) active.erase(active.begin());
    active.push_back({id,0,vol});
    SDL_UnlockAudioDevice(adev);
}

// ---------------------------------------------------------------- maps
static const char* L1[24]={
"########################","#......#.......#.......#","#.P....#...g...#...h...#","#......D.......D.......#",
"#......#...a...#...g...#","#..g...#.......#.......#","#......####D####.......#","####D###.......####D####",
"#......#...i...#.......#","#..h...#.......#...u...#","#......D.......D.......#","#..a...#...g...#...i...#",
"#......#.......#.......#","####D#######D#######D###","#......#.......#.......#","#..i...#...h...#...a...#",
"#......D.......D.......#","#......#...g...#...g...#","#......#.......#.......#","###D#######D#######B####",
"#......#.......#.......#","#..v...#...i...#...h...#","#......D...a...D.......#","####################X###"};
static const char* L2[24]={
"########################","#......T.......T.......#","#.P....T...i...T...a...#","#......D.......D.......#",
"#..g...T...g...T...i...#","#......T.......T.......#","####D######D######D#####","#......T.......T.......#",
"#..h...T...b...T...r...#","#......D.......D.......#","#..i...T...g...T...h...#","#......T.......T.......#",
"MMMDMMMMMMMRMMMMMMMDMMMM","#......T.......T.......#","#..a...T...i...T...b...#","#......D.......D.......#",
"#..g...T...h...T...a...#","#......T.......T.......#","####D######D######B#####","#......T.......T.......#",
"#..u...T...g...T...i...#","#......D.......D.......#","#..h...T...a...T...v...#","###########X############"};
static const char* L3[24]={
"########################","#......................#","#.P..g.....i.....g.....#","#......SS.....SS.......#",
"#......SS..b..SS....h..#","#......................#","####D##########D########","#......#.......#.......#",
"#..i...D...g...D...i...#","#......#.......#.......#","#..a...#...b...#...r...#","#......#.......#.......#",
"###D#######B#######D####","#......#.......#.......#","#..g...#...i...B...g...#","#......#.......#.......#",
"#..h...#...a...#...u...#","#......#.......#.......#","MMMMMMMMMMMRMMMMMMMMMMMM","#......................#",
"#..i.....g.....b....i..#","#......SS.....SS.......#","#..v...SS..h..SS....a..#","##########X#############"};
static const char* LEVELS[3]={ (const char*)L1,(const char*)L2,(const char*)L3 };
static const char* LNAMES[3]={"HANGAR","REFINERY","INFERNO"};

// ---------------------------------------------------------------- game state
enum { E_GRUNT,E_IMP,E_BRUTE };
struct EDef { float hp,speed,dmg,range,cool,windup,h,wf; int sight; };
static const EDef EDEF[3]={
    {30,1.5f,6,7.5f,1.5f,0.45f,0.78f,1.0f,SND_GSIGHT},
    {45,1.9f,14,8.5f,1.8f,0.5f,0.82f,1.0f,SND_ISIGHT},
    {90,2.7f,16,1.4f,1.0f,0.3f,0.90f,1.2f,SND_BSIGHT}};
enum { I_HEALTH,I_AMMO,I_ARMOR,I_REDKEY,I_BLUEKEY,I_AMMO_SMALL };
struct Enemy { int type; float x,y,hp; int state; bool alerted,moving; float cool,windup,painT,deathT,animT,wander; };
struct Item { int type; float x,y; bool taken; };
struct Proj { float x,y,dx,dy,life,trail; };
struct Part { float x,y,z,vx,vy,vz,life,max,size; uint32_t col; };
struct Msg { std::string text; float t; };
struct Door { float open=0,target=0,timer=0; };
struct Player { float x=2.5f,y=2.5f,ang=0,pitch=0,kick=0,bob=0,bobAmt=0,fireCd=0,weaponT=9,recoil=0;
                int hp=100,armor=0,shells=24; bool redKey=false,blueKey=false; };
enum { ST_TITLE,ST_PLAY,ST_PAUSE,ST_DEAD,ST_INTER,ST_VICTORY };
static struct G {
    int state=ST_TITLE,diff=1,level=0,mapW=24,mapH=24;
    std::vector<std::string> grid; std::unordered_map<int,Door> doors;
    std::vector<Enemy> enemies; std::vector<Item> items; std::vector<Proj> projs;
    std::vector<Part> parts; std::vector<Msg> msgs;
    Player p; float time=0,levelTime=0,totalTime=0,introT=0,dmgFlash=0,pickFlash=0,shake=0,light=0,heartT=0;
    int kills=0,totalKills=0,itemsGot=0,totalItems=0,allKills=0,allItems=0;
    int snapHp=100,snapArmor=0,snapShells=24;
    bool mapOn=false; std::string prompt; float glance=0,glanceT=0,fps=60;
} g;

static void msg(const char* t){ g.msgs.push_back({t,3.0f}); if(g.msgs.size()>4) g.msgs.erase(g.msgs.begin()); }
static char cellAt(int x,int y){ if(x<0||y<0||x>=g.mapW||y>=g.mapH) return '#'; return g.grid[y][x]; }
static bool solidChar(char c){ return c=='#'||c=='T'||c=='S'||c=='M'||c=='X'; }
static bool doorChar(char c){ return c=='D'||c=='R'||c=='B'; }
static Door* doorAt(int x,int y){ auto it=g.doors.find(y*g.mapW+x); return it==g.doors.end()?nullptr:&it->second; }
static bool blocksMove(int x,int y){ char c=cellAt(x,y); if(solidChar(c)) return true;
    if(doorChar(c)){ Door* d=doorAt(x,y); return !d||d->open<0.75f; } return false; }
static bool blocksShot(int x,int y){ char c=cellAt(x,y); if(solidChar(c)) return true;
    if(doorChar(c)){ Door* d=doorAt(x,y); return !d||d->open<0.6f; } return false; }
static bool circleBlocked(float x,float y,float r){
    return blocksMove((int)(x-r),(int)(y-r))||blocksMove((int)(x+r),(int)(y-r))||
           blocksMove((int)(x-r),(int)(y+r))||blocksMove((int)(x+r),(int)(y+r)); }
static bool lineOfSight(float x0,float y0,float x1,float y1){
    float dx=x1-x0,dy=y1-y0,d=sqrtf(dx*dx+dy*dy); int n=(int)(d/0.12f)+1;
    for(int i=1;i<n;i++){ float t=i/(float)n; if(blocksShot((int)(x0+dx*t),(int)(y0+dy*t))) return false; } return true; }
static float castRayDist(float px,float py,float ang){
    float rdx=cosf(ang),rdy=sinf(ang);
    if(fabsf(rdx)<1e-9f) rdx=1e-9f; if(fabsf(rdy)<1e-9f) rdy=1e-9f;
    int mx=(int)px,my=(int)py;
    float ddx=fabsf(1/rdx),ddy=fabsf(1/rdy);
    int sx,sy; float sdx,sdy;
    if(rdx<0){sx=-1;sdx=(px-mx)*ddx;}else{sx=1;sdx=(mx+1-px)*ddx;}
    if(rdy<0){sy=-1;sdy=(py-my)*ddy;}else{sy=1;sdy=(my+1-py)*ddy;}
    for(int i=0;i<80;i++){
        float perp; int side;
        if(sdx<sdy){sdx+=ddx;mx+=sx;side=0;perp=sdx-ddx;}else{sdy+=ddy;my+=sy;side=1;perp=sdy-ddy;}
        if(blocksShot(mx,my)) return fmaxf(perp,0.01f);
    } return 40;
}
static void spawnParts(float x,float y,float z,int n,uint32_t col,float spread,float life,float size=0.035f){
    for(int i=0;i<n;i++){ if(g.parts.size()>=MAXPART) g.parts.erase(g.parts.begin());
        Part p; p.x=x;p.y=y;p.z=z+rnd(-0.08f,0.08f);
        p.vx=rnd(-spread,spread);p.vy=rnd(-spread,spread);p.vz=rnd(0.5f,2.2f);
        p.life=p.max=rnd(life*0.6f,life);p.size=size;p.col=col; g.parts.push_back(p); }
}
static void loadLevel(int idx,int hp,int armor,int shells){
    g.level=idx; g.grid.assign(LEVELS[idx],LEVELS[idx]+24); g.mapW=24; g.mapH=24;
    g.doors.clear(); g.enemies.clear(); g.items.clear(); g.projs.clear(); g.parts.clear(); g.msgs.clear();
    g.kills=g.totalKills=g.itemsGot=g.totalItems=0; g.levelTime=0; g.introT=2.6f;
    g.dmgFlash=g.pickFlash=g.shake=g.light=0; g.prompt="";
    for(int y=0;y<24;y++) for(int x=0;x<24;x++){
        char c=g.grid[y][x]; float fx=x+0.5f,fy=y+0.5f;
        auto addE=[&](int t){ Enemy e; e.type=t;e.x=fx;e.y=fy;e.hp=EDEF[t].hp;e.state=0;e.alerted=false;e.moving=false;
            e.cool=rnd(0.2f,1);e.windup=0;e.painT=0;e.deathT=0;e.animT=rnd(0,2);e.wander=1; g.enemies.push_back(e); g.totalKills++; };
        auto addI=[&](int t){ g.items.push_back({t,fx,fy,false}); g.totalItems++; };
        switch(c){
            case 'P': g.p.x=fx;g.p.y=fy;g.p.ang=0;g.grid[y][x]='.'; break;
            case 'g': addE(E_GRUNT);g.grid[y][x]='.';break; case 'i': addE(E_IMP);g.grid[y][x]='.';break;
            case 'b': addE(E_BRUTE);g.grid[y][x]='.';break;
            case 'h': addI(I_HEALTH);g.grid[y][x]='.';break; case 'a': addI(I_AMMO);g.grid[y][x]='.';break;
            case 'v': addI(I_ARMOR);g.grid[y][x]='.';break; case 'r': addI(I_REDKEY);g.grid[y][x]='.';break;
            case 'u': addI(I_BLUEKEY);g.grid[y][x]='.';break;
            case 'D': case 'R': case 'B': g.doors[y*24+x]=Door{}; break;
            default: break;
        }
    }
    g.p.hp=hp;g.p.armor=armor;g.p.shells=shells;g.p.redKey=g.p.blueKey=false;
    g.p.pitch=g.p.kick=g.p.bob=g.p.bobAmt=0;g.p.fireCd=0;g.p.weaponT=9;g.p.recoil=0;
    g.snapHp=hp;g.snapArmor=armor;g.snapShells=shells;
    msg(LNAMES[idx]);
}
static void setState(int s){
    g.state=s;
    SDL_SetRelativeMouseMode(s==ST_PLAY?SDL_TRUE:SDL_FALSE);
}
static void startGame(){
    int shells[3]={40,24,16};
    g.totalTime=0;g.allKills=0;g.allItems=0;
    loadLevel(0,100,0,shells[g.diff]); setState(ST_PLAY);
}
static void damagePlayer(int dmg){
    if(g.state!=ST_PLAY) return;
    if(g.p.armor>0){ int ab=std::min(g.p.armor,dmg/3); g.p.armor-=ab; dmg-=ab; }
    g.p.hp-=dmg; g.dmgFlash=fminf(0.85f,g.dmgFlash+0.45f); g.shake=fminf(0.5f,g.shake+0.3f);
    playSound(SND_PAIN,0.9f);
    if(g.p.hp<=0){ g.p.hp=0; playSound(SND_PDEATH,1); setState(ST_DEAD); }
}
static void killEnemy(Enemy& e){
    e.state=3; e.deathT=0; g.kills++;
    float d=sqrtf((e.x-g.p.x)*(e.x-g.p.x)+(e.y-g.p.y)*(e.y-g.p.y));
    playSound(SND_EDEATH,clampf(1-d/14,0.15f,1));
    spawnParts(e.x,e.y,0.5f,14,rgb(190,30,30),2.2f,0.5f);
    if(e.type==E_GRUNT){ g.items.push_back({I_AMMO_SMALL,e.x,e.y,false}); }
}
static void tryFire(){
    if(g.p.fireCd>0) return;
    if(g.p.shells<=0){ g.p.fireCd=0.3f; playSound(SND_EMPTY,0.8f); msg("NO SHELLS LEFT!"); return; }
    g.p.shells--; g.p.fireCd=0.85f; g.p.weaponT=0; g.p.recoil=1; g.p.kick+=7; g.light=1; g.shake=fminf(0.4f,g.shake+0.12f);
    playSound(SND_SHOTGUN,1);
    float dmgMul[3]={1,1,1}; (void)dmgMul;
    for(int pel=0;pel<7;pel++){
        float ang=g.p.ang+rnd(-0.06f,0.06f);
        float ca=cosf(ang),sa=sinf(ang);
        float wallD=castRayDist(g.p.x,g.p.y,ang);
        Enemy* best=nullptr; float bestT=wallD;
        for(auto& e:g.enemies){ if(e.state==3) continue;
            float rx=e.x-g.p.x,ry=e.y-g.p.y; float t=rx*ca+ry*sa;
            if(t>0.2f&&t<bestT){ float perp=fabsf(-rx*sa+ry*ca); if(perp<0.38f){bestT=t;best=&e;} } }
        if(best){
            best->hp-=rnd(5,10); best->alerted=true;
            spawnParts(g.p.x+ca*bestT,g.p.y+sa*bestT,0.55f,5,rgb(200,40,40),1.6f,0.35f);
            if(best->hp<=0) killEnemy(*best);
            else { if(rnd01()<(best->type==E_BRUTE?0.25f:0.6f)){ best->painT=0.22f; best->state=0; playSound(SND_EPAIN,clampf(1-bestT/12,0.2f,1)); } }
        } else {
            float d=fmaxf(wallD-0.06f,0.1f);
            spawnParts(g.p.x+ca*d,g.p.y+sa*d,0.5f+rnd(-0.15f,0.15f),3,rgb(255,220,140),1.2f,0.22f,0.02f);
        }
    }
    for(auto& e:g.enemies){ if(e.state==3) continue;
        float d=sqrtf((e.x-g.p.x)*(e.x-g.p.x)+(e.y-g.p.y)*(e.y-g.p.y)); if(d<9) e.alerted=true; }
}
static void useAction(){
    float ca=cosf(g.p.ang),sa=sinf(g.p.ang);
    for(float d=0.7f;d<=1.6f;d+=0.45f){
        int cx=(int)(g.p.x+ca*d),cy=(int)(g.p.y+sa*d); char c=cellAt(cx,cy);
        if(doorChar(c)){
            if(c=='R'&&!g.p.redKey){ msg("RED KEYCARD REQUIRED."); playSound(SND_EMPTY,0.8f); return; }
            if(c=='B'&&!g.p.blueKey){ msg("BLUE KEYCARD REQUIRED."); playSound(SND_EMPTY,0.8f); return; }
            Door* dr=doorAt(cx,cy); if(dr){ dr->target=dr->open<0.5f?1:0; if(dr->target==1) playSound(SND_DOOR,0.9f); }
            return;
        }
        if(c=='X'){
            g.totalTime+=g.levelTime; g.allKills+=g.kills; g.allItems+=g.itemsGot;
            playSound(SND_EXIT,1); setState(ST_INTER); return;
        }
        if(solidChar(c)) return;
    }
}

// ---------------------------------------------------------------- update
static void updatePlayer(float dt){
    const Uint8* k=SDL_GetKeyboardState(NULL);
    float fwd=(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP]?1:0)-(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN]?1:0);
    float str=(k[SDL_SCANCODE_D]?1:0)-(k[SDL_SCANCODE_A]?1:0);
    if(k[SDL_SCANCODE_LEFT]) g.p.ang-=2.6f*dt;
    if(k[SDL_SCANCODE_RIGHT]) g.p.ang+=2.6f*dt;
    bool run=k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT];
    float sp=run?5.2f:3.3f;
    float ca=cosf(g.p.ang),sa=sinf(g.p.ang);
    float mx=(ca*fwd-sa*str),my=(sa*fwd+ca*str);
    float ml=sqrtf(mx*mx+my*my);
    if(ml>0){ mx/=ml;my/=ml;
        float nx=g.p.x+mx*sp*dt, ny=g.p.y+my*sp*dt;
        if(!circleBlocked(nx,g.p.y,0.22f)) g.p.x=nx;
        if(!circleBlocked(g.p.x,ny,0.22f)) g.p.y=ny;
        g.p.bob+=dt*sp*1.7f; g.p.bobAmt=fminf(1,g.p.bobAmt+dt*6);
    } else g.p.bobAmt=fmaxf(0,g.p.bobAmt-dt*6);
    for(auto& e:g.enemies){ if(e.state==3) continue;
        float dx=g.p.x-e.x,dy=g.p.y-e.y,d=sqrtf(dx*dx+dy*dy);
        if(d<0.5f&&d>0.001f){ float push=(0.5f-d); float nx=g.p.x+dx/d*push,ny=g.p.y+dy/d*push;
            if(!circleBlocked(nx,g.p.y,0.22f)) g.p.x=nx; if(!circleBlocked(g.p.x,ny,0.22f)) g.p.y=ny; } }
    g.p.fireCd-=dt; g.p.weaponT+=dt;
    Uint32 ms=SDL_GetMouseState(NULL,NULL);
    if((ms&SDL_BUTTON_LMASK)||k[SDL_SCANCODE_SPACE]||k[SDL_SCANCODE_LCTRL]) tryFire();
    g.p.recoil*=expf(-dt*8); g.p.kick*=expf(-dt*7);
    // prompt
    g.prompt="";
    for(float d=0.7f;d<=1.6f;d+=0.45f){
        int cx=(int)(g.p.x+ca*d),cy=(int)(g.p.y+sa*d); char c=cellAt(cx,cy);
        if(c=='R'){ g.prompt=g.p.redKey?"PRESS E - OPEN DOOR":"RED LOCKED - NEED KEYCARD"; break; }
        if(c=='B'){ g.prompt=g.p.blueKey?"PRESS E - OPEN DOOR":"BLUE LOCKED - NEED KEYCARD"; break; }
        if(c=='D'){ g.prompt="PRESS E - OPEN DOOR"; break; }
        if(c=='X'){ g.prompt="PRESS E - EXIT LEVEL"; break; }
        if(solidChar(c)) break;
    }
    if(g.p.hp<25){ g.heartT-=dt; if(g.heartT<=0){ playSound(SND_HEART,0.7f); g.heartT=0.9f; } }
}
static bool cellOccupied(int cx,int cy){
    if((int)g.p.x==cx&&(int)g.p.y==cy) return true;
    for(auto& e:g.enemies) if(e.state!=3&&(int)e.x==cx&&(int)e.y==cy) return true;
    return false;
}
static void updateDoors(float dt){
    for(auto& kv:g.doors){ Door& d=kv.second; int cx=kv.first%g.mapW,cy=kv.first/g.mapW;
        float prev=d.open;
        if(d.open<d.target) d.open=fminf(d.target,d.open+dt*1.5f);
        else if(d.open>d.target) d.open=fmaxf(d.target,d.open-dt*1.2f);
        if(prev<1&&d.open>=1) d.timer=4;
        if(d.open>=1){ if(cellOccupied(cx,cy)) d.timer=4; else { d.timer-=dt; if(d.timer<=0) d.target=0; } }
        if(d.target==0&&d.open>0&&cellOccupied(cx,cy)) d.target=1;
    }
}
static void updateEnemies(float dt){
    float dmgMul[3]={0.6f,1,1.4f}, spdMul[3]={0.9f,1,1.15f};
    float dm=dmgMul[g.diff], sm=spdMul[g.diff];
    for(auto& e:g.enemies){
        const EDef& def=EDEF[e.type];
        if(e.state==3){ e.deathT+=dt; continue; }
        e.cool-=dt;
        float dx=g.p.x-e.x,dy=g.p.y-e.y,dist=sqrtf(dx*dx+dy*dy);
        bool los=lineOfSight(e.x,e.y,g.p.x,g.p.y);
        if(!e.alerted){ if(los&&dist<11){ e.alerted=true; playSound(def.sight,clampf(1-dist/14,0.15f,0.9f)); } else continue; }
        if(e.painT>0){ e.painT-=dt; e.moving=false; continue; }
        if(e.state==1){ // attack windup
            e.windup-=dt; e.moving=false;
            if(e.windup<=0){
                e.state=0;
                float sv=clampf(1-dist/14,0.2f,1);
                if(e.type==E_GRUNT){
                    playSound(SND_GFIRE,sv);
                    float acc=0.7f-(g.p.bobAmt>0.5f?0.2f:0)-(dist>5?0.15f:0);
                    if(los&&dist<8.5f&&rnd01()<acc) damagePlayer((int)((5+rnd01()*5)*dm));
                    else { float wa=atan2f(dy,dx)+rnd(-0.1f,0.1f); float wd=castRayDist(e.x,e.y,wa);
                        spawnParts(e.x+cosf(wa)*(wd-0.05f),e.y+sinf(wa)*(wd-0.05f),0.5f,3,rgb(255,220,140),1,0.2f,0.02f); }
                } else if(e.type==E_IMP){
                    if(los){ Proj pr; float a=atan2f(dy,dx); pr.x=e.x+cosf(a)*0.4f; pr.y=e.y+sinf(a)*0.4f;
                        pr.dx=cosf(a)*5.5f; pr.dy=sinf(a)*5.5f; pr.life=4; pr.trail=0; g.projs.push_back(pr);
                        playSound(SND_FIREBALL,sv); }
                } else {
                    playSound(SND_BITE,sv);
                    if(dist<1.6f) damagePlayer((int)((14+rnd01()*6)*dm));
                }
            }
            continue;
        }
        if(dist<def.range&&los&&e.cool<=0){ e.state=1; e.windup=def.windup; e.cool=def.cool; continue; }
        // chase
        float sp=def.speed*sm; e.moving=true; e.animT+=dt*sp*2;
        float ux=dx/fmaxf(dist,0.001f),uy=dy/fmaxf(dist,0.001f);
        float nx=e.x+ux*sp*dt, ny=e.y+uy*sp*dt;
        bool movedX=false,movedY=false;
        if(!circleBlocked(nx,e.y,0.28f)){ e.x=nx; movedX=true; }
        if(!circleBlocked(e.x,ny,0.28f)){ e.y=ny; movedY=true; }
        if(!movedX&&!movedY){
            float px=-uy*e.wander,py=ux*e.wander;
            float wx=e.x+px*sp*dt,wy=e.y+py*sp*dt;
            if(!circleBlocked(wx,wy,0.28f)){ e.x=wx;e.y=wy; } else e.wander=-e.wander;
            int ax=(int)(e.x+ux*0.6f),ay=(int)(e.y+uy*0.6f); char c=cellAt(ax,ay);
            if(c=='D'){ Door* dr=doorAt(ax,ay); if(dr&&dr->target==0){ dr->target=1; playSound(SND_DOOR,clampf(1-dist/12,0.1f,0.7f)); } }
        }
        for(auto& o:g.enemies){ if(&o==&e||o.state==3) continue;
            float sx=e.x-o.x,sy=e.y-o.y,sd=sqrtf(sx*sx+sy*sy);
            if(sd<0.55f&&sd>0.001f){ float push=(0.55f-sd)*0.5f;
                float nx2=e.x+sx/sd*push,ny2=e.y+sy/sd*push;
                if(!circleBlocked(nx2,e.y,0.28f)) e.x=nx2; if(!circleBlocked(e.x,ny2,0.28f)) e.y=ny2; } }
    }
}
static void updateProjs(float dt){
    float dm[3]={0.6f,1,1.4f};
    for(int i=(int)g.projs.size()-1;i>=0;i--){ Proj& p=g.projs[i];
        p.x+=p.dx*dt; p.y+=p.dy*dt; p.life-=dt; p.trail-=dt;
        if(p.trail<=0){ spawnParts(p.x,p.y,0.5f,1,rgb(255,150,40),0.3f,0.25f,0.025f); p.trail=0.04f; }
        float dx=g.p.x-p.x,dy=g.p.y-p.y;
        bool hitP=(dx*dx+dy*dy)<0.16f;
        bool hitW=blocksShot((int)p.x,(int)p.y);
        if(hitP||hitW||p.life<=0){
            spawnParts(p.x,p.y,0.5f,12,rgb(255,140,30),2.5f,0.45f);
            spawnParts(p.x,p.y,0.5f,5,rgb(90,90,90),1.2f,0.6f,0.05f);
            playSound(SND_EXPLODE,clampf(1-sqrtf(dx*dx+dy*dy)/14,0.2f,1));
            if(hitP) damagePlayer((int)(14*dm[g.diff]));
            g.projs.erase(g.projs.begin()+i);
        }
    }
}
static void updateItems(){
    for(auto& it:g.items){ if(it.taken) continue;
        float dx=g.p.x-it.x,dy=g.p.y-it.y; if(dx*dx+dy*dy>0.3f) continue;
        switch(it.type){
            case I_HEALTH: if(g.p.hp>=100) continue; g.p.hp=std::min(100,g.p.hp+25); msg("PICKED UP A MEDIKIT."); break;
            case I_AMMO: if(g.p.shells>=99) continue; g.p.shells=std::min(99,g.p.shells+8); msg("PICKED UP A BOX OF SHELLS."); break;
            case I_AMMO_SMALL: if(g.p.shells>=99) continue; g.p.shells=std::min(99,g.p.shells+4); msg("PICKED UP 4 SHELLS."); break;
            case I_ARMOR: if(g.p.armor>=100) continue; g.p.armor=std::min(100,g.p.armor+50); msg("PICKED UP COMBAT ARMOR."); break;
            case I_REDKEY: g.p.redKey=true; msg("RED KEYCARD ACQUIRED."); playSound(SND_KEY,1); break;
            case I_BLUEKEY: g.p.blueKey=true; msg("BLUE KEYCARD ACQUIRED."); playSound(SND_KEY,1); break;
        }
        if(it.type!=I_REDKEY&&it.type!=I_BLUEKEY) playSound(SND_PICKUP,0.9f);
        g.pickFlash=0.5f; it.taken=true; g.itemsGot++;
    }
}
static void updateParts(float dt){
    for(int i=(int)g.parts.size()-1;i>=0;i--){ Part& p=g.parts[i];
        p.life-=dt; if(p.life<=0){ g.parts.erase(g.parts.begin()+i); continue; }
        p.x+=p.vx*dt; p.y+=p.vy*dt; p.z+=p.vz*dt; p.vz-=4.5f*dt;
        if(p.z<0.02f){ p.z=0.02f; p.vz*=-0.3f; }
    }
}
static void updateFX(float dt){
    g.dmgFlash=fmaxf(0,g.dmgFlash-dt*1.4f);
    g.pickFlash=fmaxf(0,g.pickFlash-dt*2.0f);
    g.shake*=expf(-dt*6); g.light*=expf(-dt*9);
    g.introT=fmaxf(0,g.introT-dt);
    for(int i=(int)g.msgs.size()-1;i>=0;i--){ g.msgs[i].t-=dt; if(g.msgs[i].t<=0) g.msgs.erase(g.msgs.begin()+i); }
    g.glanceT-=dt; if(g.glanceT<=0){ g.glance=rnd(-2,2); g.glanceT=rnd(0.8f,2.2f); }
}

// ---------------------------------------------------------------- render
static inline uint32_t shadePx(uint32_t c,int s){
    return 0xFF000000u|((((c>>16)&255)*s>>8)<<16)|((((c>>8)&255)*s>>8)<<8)|(((c&255)*s>>8));
}
static void renderWorld(float cx,float cy,float ang,float pitch,bool weapon){
    float dirX=cosf(ang),dirY=sinf(ang);
    float planeX=-dirY*0.66f,planeY=dirX*0.66f;
    float shakeY=(rnd01()-0.5f)*g.shake*16;
    int horizon=clampi((int)(VH/2+pitch+g.p.kick+shakeY),40,VH-40);
    float lightB=1+g.light*0.7f;
    // floor + ceiling
    float rd0x=dirX-planeX,rd0y=dirY-planeY,rd1x=dirX+planeX,rd1y=dirY+planeY;
    int pmax=std::max(horizon,VH-horizon);
    for(int p=1;p<=pmax;p++){
        float rowDist=(0.5f*VH)/p;
        float stepX=rowDist*(rd1x-rd0x)/VW, stepY=rowDist*(rd1y-rd0y)/VW;
        float fx=cx+rowDist*rd0x, fy=cy+rowDist*rd0y;
        int sh=clampi((int)(256*(1.15f-rowDist/11)*lightB),22,256);
        int yF=horizon+p, yC=horizon-p;
        for(int x=0;x<VW;x++){
            int tx=((int)((fx-(int)fx)*TS))&63, ty=((int)((fy-(int)fy)*TS))&63;
            if(yF<VH) fb[yF*VW+x]=shadePx(tex[T_FLOOR][ty*TS+tx],sh);
            if(yC>=0) fb[yC*VW+x]=shadePx(tex[T_CEIL][ty*TS+tx],sh);
            fx+=stepX; fy+=stepY;
        }
    }
    // walls (DDA, doors recorded then ray continues)
    for(int x=0;x<VW;x++){
        float camX=2.0f*x/VW-1;
        float rdx=dirX+planeX*camX, rdy=dirY+planeY*camX;
        if(fabsf(rdx)<1e-9f) rdx=1e-9f; if(fabsf(rdy)<1e-9f) rdy=1e-9f;
        int mx=(int)cx,my=(int)cy;
        float ddx=fabsf(1/rdx),ddy=fabsf(1/rdy);
        int sx,sy; float sdx,sdy;
        if(rdx<0){sx=-1;sdx=(cx-mx)*ddx;}else{sx=1;sdx=(mx+1-cx)*ddx;}
        if(rdy<0){sy=-1;sdy=(cy-my)*ddy;}else{sy=1;sdy=(my+1-cy)*ddy;}
        int side=0,hitTex=T_BRICK; float perp=40;
        bool doorHit=false; float dPerp=0,dWallX=0,dOpen=0; int dSide=0,dTex=T_DOOR; float dRdx=rdx,dRdy=rdy;
        for(int i=0;i<80;i++){
            if(sdx<sdy){sdx+=ddx;mx+=sx;side=0;}else{sdy+=ddy;my+=sy;side=1;}
            char c=cellAt(mx,my);
            float pp=side==0?sdx-ddx:sdy-ddy;
            if(doorChar(c)){
                Door* d=doorAt(mx,my); float op=d?d->open:0;
                if(op<0.98f){
                    if(!doorHit){ doorHit=true; dPerp=fmaxf(pp,0.01f); dSide=side; dTex=cellTex(c); dOpen=op;
                        dWallX=side==0?cy+dPerp*rdy:cx+dPerp*rdx; dWallX-=floorf(dWallX); dRdx=rdx; dRdy=rdy; }
                    continue;
                }
                continue;
            }
            if(solidChar(c)){ perp=fmaxf(pp,0.01f); hitTex=cellTex(c); break; }
        }
        zbuf[x]=perp;
        float wallX=side==0?cy+perp*rdy:cx+perp*rdx; wallX-=floorf(wallX);
        int texX=(int)(wallX*TS);
        if((side==0&&rdx>0)||(side==1&&rdy<0)) texX=TS-1-texX;
        float lineH=VH/perp;
        int ds=clampi((int)(horizon-lineH/2),0,VH-1), de=clampi((int)(horizon+lineH/2),0,VH-1);
        int sh=clampi((int)(256*(1.15f-perp/11)*(side==1?0.78f:1)*lightB),22,256);
        float step=TS/lineH, texPos=(ds-horizon+lineH/2)*step;
        for(int y=ds;y<=de;y++){
            int ty=clampi((int)texPos,0,TS-1); texPos+=step;
            fb[y*VW+x]=shadePx(tex[hitTex][ty*TS+texX],sh);
        }
        if(doorHit){
            zbuf[x]=fminf(zbuf[x],dPerp);
            float dH=VH/dPerp;
            int dtx=(int)(dWallX*TS);
            if((dSide==0&&dRdx>0)||(dSide==1&&dRdy<0)) dtx=TS-1-dtx;
            float top=horizon-dH/2, bot=horizon+dH/2-dOpen*dH;
            int ds2=clampi((int)top,0,VH-1), de2=clampi((int)bot,0,VH-1);
            int sh2=clampi((int)(256*(1.15f-dPerp/11)*(dSide==1?0.78f:1)*lightB),22,256);
            for(int y=ds2;y<=de2;y++){
                float v=(y-top)/dH; int ty=clampi((int)(v*TS),0,TS-1);
                fb[y*VW+x]=shadePx(tex[dTex][ty*TS+dtx],sh2);
            }
        }
    }
    // sprites (billboards, depth tested)
    struct R { float x,y,h,z,wf,tintR,tintW,dist; const Sprite* s; bool bright; };
    std::vector<R> rs;
    auto push=[&](float x,float y,const Sprite* s,float h,float z,float wf,float tR,float tW,bool bright){
        R r; r.x=x;r.y=y;r.s=s;r.h=h;r.z=z;r.wf=wf;r.tintR=tR;r.tintW=tW;r.bright=bright;
        r.dist=(x-cx)*(x-cx)+(y-cy)*(y-cy); rs.push_back(r); };
    for(auto& e:g.enemies){
        const Sprite* s; float h=EDEF[e.type].h, tR=0,tW=0;
        if(e.state==3){
            if(e.deathT<0.35f){ float t=e.deathT/0.35f; s=&spr[e.type==E_GRUNT?SP_GR_A:(e.type==E_IMP?SP_IM_A:SP_BR_A)]; h*=1-0.72f*t; tR=0.5f*t; }
            else { s=&spr[e.type==E_GRUNT?SP_GR_DEAD:(e.type==E_IMP?SP_IM_DEAD:SP_BR_DEAD)]; h=0.28f; }
        }
        else if(e.painT>0){ s=&spr[e.type==E_GRUNT?SP_GR_A:(e.type==E_IMP?SP_IM_A:SP_BR_A)]; tW=0.65f; }
        else if(e.state==1){ s=&spr[e.type==E_GRUNT?SP_GR_ATK:(e.type==E_IMP?SP_IM_ATK:SP_BR_ATK)]; }
        else { int base=e.type==E_GRUNT?SP_GR_A:(e.type==E_IMP?SP_IM_A:SP_BR_A);
            s=&spr[base+(e.moving&&((int)(e.animT*3)%2)?1:0)]; }
        push(e.x,e.y,s,h,0,EDEF[e.type].wf,tR,tW,false);
    }
    for(auto& it:g.items){ if(it.taken) continue;
        const Sprite* s; float h=0.32f; bool bright=false;
        switch(it.type){case I_HEALTH:s=&spr[SP_MED];break;case I_AMMO:s=&spr[SP_AMMO];break;
            case I_AMMO_SMALL:s=&spr[SP_AMMO];h=0.22f;break;case I_ARMOR:s=&spr[SP_ARMOR];break;
            case I_REDKEY:s=&spr[SP_RKEY];bright=true;break;default:s=&spr[SP_BKEY];bright=true;break;}
        float bob=sinf(g.time*3+it.x*7)*0.04f;
        push(it.x,it.y,s,h,0.04f+bob,1,0,0,bright);
    }
    for(auto& p:g.projs) push(p.x,p.y,&spr[SP_FIRE],0.24f+0.03f*sinf(g.time*20),0.45f,1,0,0,true);
    std::sort(rs.begin(),rs.end(),[](const R&a,const R&b){return a.dist>b.dist;});
    float invDet=1.0f/(planeX*dirY-dirX*planeY);
    for(auto& r:rs){
        float sx=r.x-cx,sy=r.y-cy;
        float trX=invDet*(dirY*sx-dirX*sy), trY=invDet*(-planeY*sx+planeX*sy);
        if(trY<=0.08f) continue;
        int scrX=(int)((VW/2)*(1+trX/trY));
        float lineH=VH/trY;
        float sprH=lineH*r.h, sprW=sprH*(r.s->w/(float)r.s->h)*r.wf;
        float bot=horizon+lineH*(0.5f-r.z), top=bot-sprH;
        int x0=clampi((int)(scrX-sprW/2),0,VW-1), x1=clampi((int)(scrX+sprW/2),0,VW-1);
        int y0=clampi((int)top,0,VH-1), y1=clampi((int)bot,0,VH-1);
        int sh=r.bright?256:clampi((int)(256*(1.15f-trY/11)),26,256);
        for(int x=x0;x<=x1;x++){
            if(trY>=zbuf[x]) continue;
            int tx=clampi((int)((x-(scrX-sprW/2))*r.s->w/sprW),0,r.s->w-1);
            for(int y=y0;y<=y1;y++){
                int ty=clampi((int)((y-top)*r.s->h/sprH),0,r.s->h-1);
                uint32_t c=r.s->px[ty*r.s->w+tx]; if(!(c>>24)) continue;
                int cr=(c>>16)&255,cg=(c>>8)&255,cb=c&255;
                if(r.tintW>0){ cr+=(int)((255-cr)*r.tintW); cg+=(int)((255-cg)*r.tintW); cb+=(int)((255-cb)*r.tintW); }
                if(r.tintR>0){ cr+=(int)((210-cr)*r.tintR); cg=(int)(cg*(1-r.tintR*0.8f)); cb=(int)(cb*(1-r.tintR*0.8f)); }
                fb[y*VW+x]=rgb(cr*sh>>8,cg*sh>>8,cb*sh>>8);
            }
        }
    }
    // particles
    for(auto& p:g.parts){
        float sx=p.x-cx,sy=p.y-cy;
        float trX=invDet*(dirY*sx-dirX*sy), trY=invDet*(-planeY*sx+planeX*sy);
        if(trY<=0.1f) continue;
        int scrX=(int)((VW/2)*(1+trX/trY)); if(scrX<0||scrX>=VW||trY>=zbuf[scrX]) continue;
        float lineH=VH/trY;
        int scrY=(int)(horizon+lineH*(0.5f-p.z));
        int sz=clampi((int)(lineH*p.size),1,6);
        float a=p.life/p.max; int sh=(int)(255*a);
        uint32_t c=shadePx(p.col,sh);
        for(int j=-sz/2;j<=sz/2;j++) for(int i=-sz/2;i<=sz/2;i++) put(scrX+i,scrY+j,c);
    }
    // weapon
    if(weapon){
        const Sprite* w=&spr[SP_GUN];
        int wy=VH-80+6, wx=(VW-96)/2;
        wx+=(int)(sinf(g.p.bob)*7*g.p.bobAmt);
        wy+=(int)(fabsf(cosf(g.p.bob))*5*g.p.bobAmt+g.p.recoil*20);
        if(g.p.weaponT<0.1f){ w=&spr[SP_GUNFIRE]; wy-=4; }
        else if(g.p.weaponT<0.45f){ wy+=12; if(g.p.weaponT>0.2f&&g.p.weaponT<0.24f) playSound(SND_PUMP,0.7f); }
        for(int y=0;y<w->h;y++) for(int x=0;x<w->w;x++){
            uint32_t c=w->px[y*w->w+x]; if(c>>24) put(wx+x,wy+y,c);
        }
    }
    // vignette + scanlines
    for(int y=0;y<VH;y++) for(int x=0;x<VW;x++){
        uint32_t c=fb[y*VW+x]; int m=vign[y*VW+x];
        fb[y*VW+x]=0xFF000000u|((((c>>16)&255)*m>>8)<<16)|((((c>>8)&255)*m>>8)<<8)|(((c&255)*m>>8));
    }
    // flashes
    if(g.dmgFlash>0){ int a=(int)(g.dmgFlash*140); fillRectA(0,0,VW,VH,190,10,10,a); }
    if(g.pickFlash>0){ int a=(int)(g.pickFlash*70); fillRectA(0,0,VW,VH,230,190,70,a); }
    if(weapon&&g.p.hp<25&&g.p.hp>0){ int a=(int)(30*(0.5f+0.5f*sinf(g.time*4))); fillRectA(0,0,VW,VH,160,10,10,a); }
    // crosshair
    if(weapon){ uint32_t cc=rgb(120,255,140);
        put(VW/2,VH/2,cc); put(VW/2-4,VH/2,cc); put(VW/2+4,VH/2,cc); put(VW/2,VH/2-4,cc); put(VW/2,VH/2+4,cc); }
}
static void drawFace(int fx,int fy){
    fillRect(fx-2,fy-2,36,36,rgb(20,18,22));
    int hp=g.p.hp; bool dead=hp<=0;
    int sr=dead?150:212,sg=dead?140:162,sb=dead?130:122;
    fillRect(fx,fy,32,32,rgb(sr,sg,sb));
    fillRect(fx,fy,32,6,rgb(92,62,40));
    fillRect(fx,fy+6,4,4,rgb(92,62,40)); fillRect(fx+28,fy+6,4,4,rgb(92,62,40));
    int gl=(int)g.glance;
    if(dead){
        for(int i=0;i<5;i++){ put(fx+7+i,fy+12+i,rgb(60,20,20)); put(fx+11-i,fy+12+i,rgb(60,20,20));
            put(fx+21+i,fy+12+i,rgb(60,20,20)); put(fx+25-i,fy+12+i,rgb(60,20,20)); }
        fillRect(fx+12,fy+23,8,5,rgb(60,20,20));
    } else {
        fillRect(fx+6,fy+11,7,5,rgb(240,240,240)); fillRect(fx+19,fy+11,7,5,rgb(240,240,240));
        fillRect(fx+8+gl,fy+12,3,3,rgb(30,30,40)); fillRect(fx+21+gl,fy+12,3,3,rgb(30,30,40));
        fillRect(fx+5,fy+9,8,2,rgb(70,45,30)); fillRect(fx+19,fy+9,8,2,rgb(70,45,30));
        fillRect(fx+14,fy+16,3,5,rgb(180,128,92));
        int mw=hp>45?10:14; fillRect(fx+16-mw/2,fy+24,mw,hp>45?2:4,rgb(90,40,35));
        if(hp<=45) fillRect(fx+16-mw/2,fy+24,mw,1,rgb(230,230,220));
    }
    int blood=dead?14:(100-hp)/7;
    for(int i=0;i<blood;i++){ int bx=fx+3+hash2(i,3,5)%26, by=fy+7+hash2(i,9,7)%22;
        fillRect(bx,by,2,2+(i%3),rgb(178,24,24)); }
}
static void renderHUD(){
    for(int y=VH;y<FH;y++) for(int x=0;x<VW;x++)
        fb[y*VW+x]=shadePx(tex[T_METAL][((y-VH)&63)*TS+(x&63)],150);
    fillRect(0,VH,VW,2,rgb(160,150,130));
    char buf[64];
    drawText(24,VH+5,"AMMO",1,rgb(190,90,80));
    snprintf(buf,64,"%d",g.p.shells); drawText(24,VH+14,buf,3,rgb(255,200,60));
    drawText(120,VH+5,"HEALTH",1,rgb(190,90,80));
    snprintf(buf,64,"%d",g.p.hp); drawText(120,VH+14,buf,3,g.p.hp<25?rgb(255,70,50):rgb(255,200,60));
    drawText(120+textW(buf,3)+4,VH+20,"%",2,rgb(255,200,60));
    drawFace(254,VH+8);
    drawText(330,VH+5,"ARMOR",1,rgb(190,90,80));
    snprintf(buf,64,"%d",g.p.armor); drawText(330,VH+14,buf,3,rgb(120,220,130));
    drawText(330+textW(buf,3)+4,VH+20,"%",2,rgb(120,220,130));
    drawText(436,VH+5,"KEYS",1,rgb(190,90,80));
    fillRect(436,VH+16,13,13,g.p.redKey?rgb(230,40,40):rgb(60,20,20));
    fillRect(453,VH+16,13,13,g.p.blueKey?rgb(60,110,240):rgb(18,24,60));
    drawText(490,VH+5,LNAMES[g.level],1,rgb(220,210,190));
    snprintf(buf,64,"KILLS %d/%d",g.kills,g.totalKills); drawText(490,VH+17,buf,1,rgb(170,165,155));
    int t=(int)g.levelTime; snprintf(buf,64,"TIME %d:%02d",t/60,t%60); drawText(490,VH+29,buf,1,rgb(170,165,155));
}
static void renderMinimap(){
    if(!g.mapOn) return;
    int cs=4, ox=VW-g.mapW*cs-10, oy=18;
    fillRectA(ox-4,oy-4,g.mapW*cs+8,g.mapH*cs+8,8,8,12,180);
    for(int y=0;y<g.mapH;y++) for(int x=0;x<g.mapW;x++){
        char c=g.grid[y][x]; uint32_t col=rgb(26,23,30);
        if(c=='#')col=rgb(120,60,50); else if(c=='T')col=rgb(70,110,85); else if(c=='S')col=rgb(100,98,92);
        else if(c=='M')col=rgb(75,80,110); else if(c=='D')col=rgb(200,170,50);
        else if(c=='R')col=rgb(220,50,50); else if(c=='B')col=rgb(60,100,230);
        else if(c=='X')col=rgb(50,230,90);
        fillRect(ox+x*cs,oy+y*cs,cs,cs,col);
    }
    for(auto& it:g.items){ if(it.taken) continue;
        uint32_t c=it.type==I_REDKEY?rgb(255,60,60):it.type==I_BLUEKEY?rgb(90,140,255):it.type==I_ARMOR?rgb(80,230,120):rgb(240,220,90);
        put(ox+(int)(it.x*cs),oy+(int)(it.y*cs),c); }
    for(auto& e:g.enemies){ if(e.state==3) continue;
        fillRect(ox+(int)(e.x*cs)-1,oy+(int)(e.y*cs)-1,2,2,e.alerted?rgb(255,70,60):rgb(150,60,55)); }
    int px=ox+(int)(g.p.x*cs),py=oy+(int)(g.p.y*cs);
    fillRect(px-1,py-1,3,3,rgb(255,255,255));
    for(int i=1;i<=4;i++) put(px+(int)(cosf(g.p.ang)*i),py+(int)(sinf(g.p.ang)*i),rgb(120,255,140));
}
static void renderMessages(){
    for(size_t i=0;i<g.msgs.size();i++){ auto& m=g.msgs[i];
        float a=clampf(m.t/0.5f,0,1); int v=(int)(230*a);
        drawText(8,8+(int)i*10,m.text.c_str(),1,rgb(v,v,(int)(v*0.85f))); }
    drawText(VW-58,6,muted?"SND OFF":"SND ON",1,muted?rgb(200,80,70):rgb(90,200,110));
    char buf[32]; snprintf(buf,32,"%d FPS",(int)g.fps); drawText(4,VH-10,buf,1,rgb(90,88,96));
    if(!g.prompt.empty()){
        int w=textW(g.prompt.c_str(),1);
        fillRectA((VW-w)/2-6,VH-98,w+12,13,8,8,12,170);
        drawTextC(VH-95,g.prompt.c_str(),1,rgb(255,220,120));
    }
    if(g.introT>0){
        float a=clampf(g.introT/0.6f,0,1); int v=(int)(255*a);
        char buf[48]; snprintf(buf,48,"LEVEL %d",g.level+1);
        drawTextC(84,buf,2,rgb(v,(int)(v*0.8f),(int)(v*0.4f)));
        drawTextC(106,LNAMES[g.level],3,rgb(v,(int)(v*0.85f),(int)(v*0.5f)));
    }
}
static void renderTitle(){
    float a=g.time*0.15f;
    renderWorld(11.5f,3.5f,a,sinf(g.time*0.3f)*18,false);
    fillRectA(0,0,VW,VH,6,4,10,150);
    const char* logo="DOOMLIKE";
    int lw=textW(logo,7), lx=(VW-lw)/2;
    drawTextGrad(lx+3,57,logo,7,40,4,4,60,10,6);
    drawTextGrad(lx,54,logo,7,225,45,30,255,205,70);
    drawTextC(112,"A RAYCAST DESCENT INTO MACHINE HELL",1,rgb(200,180,160));
    const char* dn[3]={"ROOKIE","VETERAN","NIGHTMARE"};
    drawTextC(152,"SELECT DIFFICULTY",1,rgb(180,170,160));
    for(int i=0;i<3;i++){
        char buf[40]; snprintf(buf,40,"%d - %s",i+1,dn[i]);
        int x=VW/2-150+i*110, sel=i==g.diff;
        if(sel) fillRectA(x-8,166,textW(buf,1)+16,15,120,30,20,180);
        drawText(x,170,buf,1,sel?rgb(255,210,90):rgb(150,145,140));
    }
    if(sinf(g.time*4)>-0.2f) drawTextC(200,"PRESS ENTER TO BEGIN",2,rgb(255,220,120));
    const char* ctl[]={"WASD - MOVE      MOUSE - LOOK      CLICK / SPACE - SHOOT",
                       "E - OPEN DOORS / EXIT      SHIFT - RUN      TAB - MAP",
                       "M - SOUND      P / ESC - PAUSE"};
    for(int i=0;i<3;i++) drawTextC(244+i*13,ctl[i],1,rgb(160,155,150));
    drawTextC(316,"SINGLE-FILE C++17 RAYCASTER - SDL2 - 3 LEVELS - 3 DEMON TYPES",1,rgb(110,105,105));
}
static void renderDead(){
    fillRectA(0,0,VW,VH,90,5,5,140);
    drawTextC(120,"YOU DIED",5,rgb(220,30,25));
    drawTextC(180,"THE DEMONS FEAST ON WHAT REMAINS",1,rgb(220,180,170));
    if(sinf(g.time*4)>-0.2f) drawTextC(212,"ENTER - RESTART LEVEL      ESC - TITLE",1,rgb(255,220,120));
}
static void renderInter(){
    fillRectA(0,0,VW,VH,6,8,10,170);
    drawTextC(72,"LEVEL CLEARED",3,rgb(90,230,120));
    drawTextC(102,LNAMES[g.level],2,rgb(220,210,190));
    char buf[64]; int t=(int)g.levelTime;
    snprintf(buf,64,"KILLS    %d / %d",g.kills,g.totalKills); drawTextC(146,buf,2,rgb(255,200,60));
    snprintf(buf,64,"ITEMS    %d / %d",g.itemsGot,g.totalItems); drawTextC(172,buf,2,rgb(255,200,60));
    snprintf(buf,64,"TIME     %d:%02d",t/60,t%60); drawTextC(198,buf,2,rgb(255,200,60));
    if(sinf(g.time*4)>-0.2f)
        drawTextC(246,g.level<2?"ENTER - DESCEND DEEPER":"ENTER - FACE THE RESULT",2,rgb(255,220,120));
}
static void renderVictory(){
    fillRectA(0,0,VW,VH,8,6,4,180);
    drawTextGrad((VW-textW("HELL CLEARED",4))/2,80,"HELL CLEARED",4,255,120,30,255,230,120);
    drawTextC(124,"THE MACHINE HELL FALLS SILENT. YOU WALK OUT ALIVE.",1,rgb(220,200,180));
    char buf[64]; int t=(int)g.totalTime;
    snprintf(buf,64,"TOTAL KILLS  %d",g.allKills); drawTextC(160,buf,2,rgb(255,200,60));
    snprintf(buf,64,"TOTAL ITEMS  %d",g.allItems); drawTextC(186,buf,2,rgb(255,200,60));
    snprintf(buf,64,"TOTAL TIME   %d:%02d",t/60,t%60); drawTextC(212,buf,2,rgb(255,200,60));
    if(sinf(g.time*4)>-0.2f) drawTextC(258,"ENTER - RETURN TO TITLE",2,rgb(255,220,120));
}
static void renderPause(){
    fillRectA(0,0,VW,VH,6,6,12,160);
    drawTextC(110,"PAUSED",4,rgb(255,210,90));
    drawTextC(166,"P / ENTER - RESUME",1,rgb(200,195,185));
    drawTextC(182,"R - RESTART LEVEL",1,rgb(200,195,185));
    drawTextC(198,"ESC - QUIT TO TITLE",1,rgb(200,195,185));
}

// ---------------------------------------------------------------- main
int main(int argc,char** argv){
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_TIMER)!=0){ fprintf(stderr,"SDL_Init: %s\n",SDL_GetError()); return 1; }
    SDL_Window* win=SDL_CreateWindow("DOOMLIKE - C++ Raycaster",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                                     1280,800,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(!win){ fprintf(stderr,"Window: %s\n",SDL_GetError()); SDL_Quit(); return 1; }
    SDL_Renderer* ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if(!ren) ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
    if(!ren) ren=SDL_CreateRenderer(win,-1,0);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    SDL_RenderSetLogicalSize(ren,VW,FH);
    SDL_Texture* tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,VW,FH);

    genTextures(); genSprites(); buildAudio();
    for(int y=0;y<VH;y++) for(int x=0;x<VW;x++){
        float dx=(x-VW/2.0f)/(VW/2.0f), dy=(y-VH/2.0f)/(VH/2.0f);
        float v=1-0.32f*(dx*dx+dy*dy); if(y&1) v*=0.92f;
        vign[y*VW+x]=(uint16_t)clampf(v*256,0,256);
    }
    SDL_AudioSpec spec{}; spec.freq=44100; spec.format=AUDIO_S16SYS; spec.channels=1; spec.samples=1024; spec.callback=audioCB;
    adev=SDL_OpenAudioDevice(NULL,0,&spec,NULL,0);
    if(adev) SDL_PauseAudioDevice(adev,0);

    loadLevel(0,100,0,24); setState(ST_TITLE);

    Uint64 prev=SDL_GetPerformanceCounter(); bool quit=false;
    while(!quit){
        Uint64 now=SDL_GetPerformanceCounter();
        float dt=(float)(now-prev)/(float)SDL_GetPerformanceFrequency(); prev=now;
        dt=clampf(dt,0.0001f,0.05f);
        g.time+=dt; g.fps=g.fps*0.95f+(1/dt)*0.05f;

        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT) quit=true;
            else if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_FOCUS_LOST&&g.state==ST_PLAY) setState(ST_PAUSE);
            else if(e.type==SDL_MOUSEMOTION&&g.state==ST_PLAY){
                g.p.ang+=e.motion.xrel*0.0022f;
                g.p.pitch=clampf(g.p.pitch-e.motion.yrel*0.35f,-110,110);
            }
            else if(e.type==SDL_KEYDOWN&&!e.key.repeat){
                SDL_Keycode k=e.key.keysym.sym;
                if(k==SDLK_m){ muted=!muted; msg(muted?"SOUND MUTED.":"SOUND ON."); }
                switch(g.state){
                    case ST_TITLE:
                        if(k==SDLK_1)g.diff=0; if(k==SDLK_2)g.diff=1; if(k==SDLK_3)g.diff=2;
                        if(k==SDLK_RETURN||k==SDLK_KP_ENTER) startGame();
                        if(k==SDLK_ESCAPE) quit=true;
                        break;
                    case ST_PLAY:
                        if(k==SDLK_e) useAction();
                        if(k==SDLK_TAB) g.mapOn=!g.mapOn;
                        if(k==SDLK_p||k==SDLK_ESCAPE) setState(ST_PAUSE);
                        break;
                    case ST_PAUSE:
                        if(k==SDLK_p||k==SDLK_RETURN) setState(ST_PLAY);
                        if(k==SDLK_r){ loadLevel(g.level,g.snapHp,g.snapArmor,g.snapShells); setState(ST_PLAY); }
                        if(k==SDLK_ESCAPE) setState(ST_TITLE);
                        break;
                    case ST_DEAD:
                        if(k==SDLK_RETURN||k==SDLK_KP_ENTER){ loadLevel(g.level,100,0,g.snapShells); setState(ST_PLAY); }
                        if(k==SDLK_ESCAPE) setState(ST_TITLE);
                        break;
                    case ST_INTER:
                        if(k==SDLK_RETURN||k==SDLK_KP_ENTER){
                            if(g.level<2){ loadLevel(g.level+1,g.p.hp,g.p.armor,g.p.shells); setState(ST_PLAY); }
                            else setState(ST_VICTORY);
                        }
                        break;
                    case ST_VICTORY:
                        if(k==SDLK_RETURN||k==SDLK_KP_ENTER||k==SDLK_ESCAPE) setState(ST_TITLE);
                        break;
                }
            }
        }
        if(g.state==ST_PLAY){
            g.levelTime+=dt;
            updatePlayer(dt); updateDoors(dt); updateEnemies(dt); updateProjs(dt); updateItems(); updateParts(dt); updateFX(dt);
        } else if(g.state==ST_TITLE){ updateDoors(dt); updateParts(dt); updateFX(dt); }
        else updateFX(dt);

        // render
        switch(g.state){
            case ST_TITLE: renderTitle(); break;
            case ST_PLAY: case ST_PAUSE: case ST_DEAD: case ST_INTER: {
                float pitch=g.p.pitch-(g.state==ST_DEAD?35:0);
                renderWorld(g.p.x,g.p.y,g.p.ang,pitch,g.state!=ST_DEAD);
                renderHUD(); renderMinimap(); renderMessages();
                if(g.state==ST_PAUSE) renderPause();
                if(g.state==ST_DEAD) renderDead();
                if(g.state==ST_INTER) renderInter();
                break; }
            case ST_VICTORY:
                renderWorld(g.p.x,g.p.y,g.p.ang,g.p.pitch,false);
                renderVictory(); break;
        }
        SDL_UpdateTexture(tex,NULL,fb,VW*4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren,tex,NULL,NULL);
        SDL_RenderPresent(ren);
    }
    if(adev) SDL_CloseAudioDevice(adev);
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
