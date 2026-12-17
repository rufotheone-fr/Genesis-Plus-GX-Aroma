#include "shared.h"
#include "pad_diagram.h"
#include "ui.h"

static const SDL_Color shell = {53,68,88,255}, key = {17,21,28,255},
    ink = {232,237,245,255}, live = {102,236,170,255}, link_color = {139,194,255,255};

const char *pad_label(pad_family_t family, int i)
{
    static const char *names[] = {"A","B","X","Y","L3","R3","L","R","ZL","ZR",
        "+","-","\u2190","\u2191","\u2192","\u2193",
        "LX-","LX+","LY-","LY+","RX-","RX+","RY-","RY+"};
    if (family == PAD_NUNCHUK || family == PAD_WIIMOTE) {
        if (i == 6) return "1";
        if (i == 7) return "2";
        if (i == 2) return "Z";
        if (i == 3) return "C";
        if (family == PAD_WIIMOTE && i >= 12 && i < 16)
            return names[12 + (i-12+3)%4];
    }
    return names[i];
}

/* Rounded body and keycaps, in logical pixels. */
static void body(int x, int y, int w, int h, int r, SDL_Color color)
{
    wiiu_ui_rect(x,y+r,w,h-2*r,color);
    for (int i=0, inset=r; i<r; ++i) {
        while (inset && (r-inset+1)*(r-inset+1)+(r-i)*(r-i) <= r*r) --inset;
        wiiu_ui_rect(x+inset,y+i,w-2*inset,1,color);
        wiiu_ui_rect(x+inset,y+h-1-i,w-2*inset,1,color);
    }
}

static const SDL_Color rim={89,109,134,255}, rubber={34,43,57,255},
    remote={162,177,197,255}, glass={26,45,65,255};

static SDL_Color tint(int on, int selected)
{
    return on ? live : selected ? link_color : key;
}

static void cap(int x, int y, const char *name, int on, int selected)
{
    int label = wiiu_ui_text_width(name,false);
    int w = SDL_max(26,label+8);
    body(x-w/2-1,y-14,w+2,28,13,rim);
    body(x-w/2,y-13,w,26,12,tint(on,selected));
    wiiu_ui_text_centered(name,x-label/2,y-13,26,on || selected ? key : ink,false);
}

static void cross(int x, int y, unsigned bits, unsigned focus)
{
    body(x-34,y-12,68,24,5,rim);
    body(x-12,y-34,24,68,5,rim);
    wiiu_ui_rect(x-32,y-10,64,20,key);
    wiiu_ui_rect(x-10,y-32,20,64,key);
    for (int i=0; i<4; i++) {
        int dx = i==2 ? -1 : i==3 ? 1 : 0;
        int dy = i==0 ? -1 : i==1 ? 1 : 0;
        unsigned mask = 1u<<i;
        int lit = (bits|focus)&mask;
        int cx=x+dx*21, cy=y+dy*21;
        if (lit) wiiu_ui_rect(cx-10,cy-10,20,20,tint(bits&mask,focus&mask));
        for (int j=0;j<7;j++)
            wiiu_ui_rect(cx+dx*(4-j)-(dy?j:0),cy+dy*(4-j)-(dx?j:0),
                         dy?2*j+1:1,dx?2*j+1:1,lit?key:ink);
    }
}

static void stick(int x, int y, const pad_sample_t *s, int axis, uint32_t focus, int click)
{
    int start = PAD_BUTTONS+2*axis;
    unsigned push = click ? 1u<<(4+axis/2) : 0;
    body(x-22,y-22,44,44,21,rim);
    body(x-20,y-20,40,40,19,key);
    int dx=s->axis[axis]*10/32768, dy=s->axis[axis+1]*10/32768;
    body(x+dx-12,y+dy-12,24,24,11,(s->held&push)?live:(focus&push)?link_color:rim);
    body(x+dx-9,y+dy-9,18,18,8,rubber);
    for (int i=0;i<4;i++) {
        unsigned mask=1u<<(start+i);
        if (!((s->held|focus)&mask)) continue;
        int offset=(i&1)?16:-16;
        wiiu_ui_rect(x+(i<2?offset:0)-4,y+(i>=2?offset:0)-4,
                     8,8,tint(s->held&mask,focus&mask));
    }
    if ((s->held|focus)&push) cap(x,y,axis?"R3":"L3",s->held&push,focus&push);
}

/* Tapered grips flare outwards below the controller shoulders. */
static void grips(int left, int right, int y, int h, int radius)
{
    for (int j=0;j<h;j++) {
        int drift=j*21/h, half=radius-j*10/h;
        wiiu_ui_rect(left-drift-half,y+j,2*half,1,shell);
        wiiu_ui_rect(right+drift-half,y+j,2*half,1,shell);
    }
    int r=radius-10;
    body(left-21-r,y+h-r,2*r,2*r,r-1,shell);
    body(right+21-r,y+h-r,2*r,2*r,r-1,shell);
}

static void lights(int x, int y, int vertical)
{
    for (int i=0;i<4;i++)
        wiiu_ui_rect(x+(vertical?0:i*7),y+(vertical?i*7:0),4,4,rubber);
}

void draw_physical_pad(pad_family_t family, const pad_sample_t *s, uint32_t focus)
{
    uint32_t bits=s->held;
    pad_mapping_t defaults=pad_defaults(family);
    unsigned dpad=pad_translate(&defaults,bits&0xf000);
    unsigned marked=pad_translate(&defaults,focus&0xf000);
#define BUTTON(i,x,y) cap(x,y,pad_label(family,i),bits&(1u<<(i)),focus&(1u<<(i)))
    if (family==PAD_WIIMOTE) {
        body(451,94,372,89,13,rim);
        body(452,93,370,86,12,remote);
        cross(497,136,dpad,marked);
        BUTTON(0,554,136);
        body(533,65,42,28,9,shell);
        BUTTON(1,554,79);
        BUTTON(10,603,136); BUTTON(11,661,136);
        body(624,128,16,16,7,rim);
        for (int i=0;i<5;i++) wiiu_ui_rect(684+4*i,128,2,16,rim);
        BUTTON(6,736,136); BUTTON(7,780,136);
        lights(807,124,1);
    } else if (family==PAD_NUNCHUK) {
        /* Extension cable and rear triggers beside the front views. */
        body(530,170,171,45,20,rim);
        body(534,161,163,50,18,key);
        body(486,70,94,84,39,remote);
        body(501,108,64,92,31,remote);
        stick(533,107,s,0,focus,0);
        body(579,79,41,74,19,shell);
        BUTTON(3,599,96); BUTTON(2,599,132);
        body(648,48,100,161,12,remote);
        cross(698,86,dpad,marked);
        BUTTON(0,698,134);
        BUTTON(11,665,157); BUTTON(10,731,157);
        BUTTON(6,698,164); BUTTON(7,698,192);
        body(752,73,36,49,15,shell);
        BUTTON(1,770,94);
        lights(653,197,0);
    } else {
        int tablet=family==PAD_GAMEPAD, classic=family==PAD_CLASSIC;
        int left=classic?506:481, right=1274-left;
        body(left-27,50,90,37,15,rim);
        body(right-63,50,90,37,15,rim);
        if (family==PAD_PRO) grips(511,763,127,61,39);
        body(444,70,386,tablet?144:classic?131:106,tablet?36:51,shell);
        BUTTON(6,left,62); BUTTON(8,left+42,62);
        BUTTON(9,right-42,62); BUTTON(7,right,62);
        if (tablet) {
            body(545,85,180,111,8,key);
            wiiu_ui_rect(552,93,166,94,glass);
            wiiu_ui_rect(619,78,32,4,rubber);
            body(628,197,14,14,6,rim);
            lights(503,199,0);
            lights(743,199,0);
            BUTTON(10,814,173); BUTTON(11,810,201);
        } else {
            BUTTON(11,593,111); BUTTON(10,681,111);
            body(626,100,22,22,10,rim);
            lights(625,143,0);
        }
        cross(classic?511:tablet?508:539,classic?124:tablet?169:145,dpad,marked);
        int x=classic?763:tablet?765:735, y=classic?123:tablet?150:144;
        BUTTON(0,x+28,y); BUTTON(1,x,y+27);
        BUTTON(2,x,y-27); BUTTON(3,x-28,y);
        stick(classic?584:478,classic?168:104,s,0,focus,!classic);
        stick(classic?690:tablet?804:796,classic?168:104,s,2,focus,!classic);
    }
#undef BUTTON
}

void draw_sega_pad(sega_pad_mode_t mode, uint16_t bits, uint16_t focus)
{
#define LINE(id,x,y,label) cap(x,y,label,bits&INPUT_##id,focus&INPUT_##id)
    if (mode==SEGA_PAD_2B) {
        body(465,292,344,106,7,rim);
        body(468,295,338,100,5,rubber);
        body(483,303,85,85,8,shell);
        cross(526,345,bits,focus);
        for (int i=0;i<6;i++) wiiu_ui_rect(661,305+i*4,131,2,rim);
        body(674,336,117,50,22,shell);
        LINE(B,703,361,"1"); LINE(C,760,361,"2");
        /* Console pause / handheld START is separate on a two-button pad. */
        LINE(START,631,279,"Start");
    } else {
        int six_button=mode==SEGA_PAD_6B;
        grips(522,752,327,38,43);
        body(463,278,348,85,40,shell);
        body(461,282,123,107,52,shell);
        body(690,282,123,107,52,shell);
        body(477,291,90,90,44,rubber);
        cross(522,336,bits,focus);
        LINE(START,623,321,"Start");
        if (six_button) {
            LINE(MODE,742,277,"Mode");
            LINE(X,694,322,"X"); LINE(Y,735,313,"Y"); LINE(Z,777,305,"Z");
        }
        for (int i=0;i<3;i++)
            body(676+42*i, (six_button?345:328)-10*i,38,38,18,rubber);
        LINE(A,695,six_button?364:347,"A");
        LINE(B,737,six_button?354:337,"B");
        LINE(C,779,six_button?344:327,"C");
    }
#undef LINE
}
