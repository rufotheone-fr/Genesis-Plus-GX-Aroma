#include "analog_input.h"
#ifdef PAD_HOST_TEST
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int16_t int16;
#include "../core/input_hw/input.h"
#else
#include "shared.h"
#endif

int aim_allowed(int md,int port,int system,int other)
{
    if ((unsigned)port>1) return 0;
    switch (system) {
        case SYSTEM_GAMEPAD: return 1;
        case SYSTEM_MOUSE: return md && other!=system;
        case SYSTEM_XE_1AP: return md;
        case SYSTEM_MENACER: case SYSTEM_JUSTIFIER:
            return md && port==1 && other!=SYSTEM_LIGHTPHASER;
        case SYSTEM_GRAPHIC_BOARD: return !md && other!=system;
        case SYSTEM_LIGHTPHASER:
            return !md && other!=SYSTEM_MENACER && other!=SYSTEM_JUSTIFIER;
        case SYSTEM_PADDLE: case SYSTEM_SPORTSPAD: return !md;
        default: return 0;
    }
}

static float limit(float n,float lo,float hi)
{
    return n<lo ? lo : n>hi ? hi : n;
}

/* Normalized active pixels -> texture (including borders) -> logical SDL. */
void aim_project(const aim_view_t *r,float u,float v,float *x,float *y)
{
    float a=(2*u-1)*r->width/(r->width+2*r->border_x);
    float b=(2*v-1)*r->height/(r->height+2*r->border_y);
    float k=r->curve*.0015f;
    *x=r->x+(1+a*(1-k*b*b))*r->w*.5f;
    *y=r->y+(1+b*(1-k*a*a))*r->h*.5f;
}

int aim_unproject(const aim_view_t *r,float x,float y,float *u,float *v)
{
    if (r->w<=0 || r->h<=0 || r->width<=0 || r->height<=0) return 0;
    float a=2*(x-r->x)/r->w-1, b=2*(y-r->y)/r->h-1;
    float p=limit(a,-1,1),q=limit(b,-1,1),k=r->curve*.0015f;
    for (int i=0;i<10 && k;i++) {
        p=limit(a/(1-k*q*q),-1,1);
        q=limit(b/(1-k*p*p),-1,1);
    }
    *u=.5f+.5f*p*(r->width+2*r->border_x)/r->width;
    *v=.5f+.5f*q*(r->height+2*r->border_y)/r->height;
    return a>=-1 && a<=1 && b>=-1 && b<=1 && *u>=0 && *u<=1 && *v>=0 && *v<=1 &&
           a*a<=(1-k*q*q)*(1-k*q*q)+.0001f && b*b<=(1-k*p*p)*(1-k*p*p)+.0001f;
}

float aim_axis(int value,int dead)
{
    int n=value<0 ? -value : value;
    if (n<=dead || dead>=32767) return 0;
    return (value<0 ? -1.f : 1.f)*limit((float)(n-dead)/(32767-dead),0,1);
}

static int byte_axis(float n)
{
    return (int)(limit(n,0,1)*255+.5f);
}

int aim_calibrate(float total,int count)
{
    if (count<=0) return 0;
    return (int)limit(total/count+(total<0 ? -.5f : .5f),-64,64);
}

static int relative(float delta,float *remainder)
{
    if (!delta) { *remainder=0; return 0; }
    float n=limit(delta+*remainder,-255,255);
    *remainder=n-(int)n;
    return (int)n;
}

void aim_step(aim_state_t *s,const aim_config_t *c,const aim_view_t *r,
              int sys,const pad_sample_t *raw,uint16_t keys,aim_touch_t t)
{
    float gain=c->speed*.01f;
    float x=aim_axis(raw->axis[0],c->dead), y=aim_axis(raw->axis[1],c->dead);
    if (!raw->axes) {
        x=!!(keys&INPUT_RIGHT)-!!(keys&INPUT_LEFT);
        y=!!(keys&INPUT_DOWN)-!!(keys&INPUT_UP);
    }
    float sx=c->invert_x ? -1 : 1, sy=c->invert_y ? -1 : 1;
    x*=sx*gain; y*=sy*gain;
    float u=.5f,v=.5f;
    int touch=c->touch && t.down;
    int inside=touch && aim_unproject(r,t.x,t.y,&u,&v);
    if (c->invert_x) u=1-u;
    if (c->invert_y) v=1-v;
    s->buttons=keys&INPUT_START;
    s->off=0;
    s->z=128;
    if (sys==SYSTEM_MOUSE) {
        float mx=x*12,my=y*12;
        if (touch) {
            mx=inside && s->touching ? (u-s->last_x)*r->width*gain : 0;
            my=inside && s->touching ? (v-s->last_y)*r->height*gain : 0;
        }
        s->touching=inside;
        s->last_x=u; s->last_y=v;
        s->x=relative(mx,&s->rem_x);
        s->y=relative(-my,&s->rem_y);
        s->buttons|=keys&(INPUT_MOUSE_LEFT|INPUT_MOUSE_RIGHT|INPUT_MOUSE_CENTER);
        s->u=limit(s->u+s->x/(float)r->width,0,1);
        s->v=limit(s->v-s->y/(float)r->height,0,1);
        return;
    }
    if (sys==SYSTEM_PADDLE || sys==SYSTEM_XE_1AP || sys==SYSTEM_SPORTSPAD) {
        s->u=touch ? u : .5f+x*.5f;
        s->v=sys==SYSTEM_PADDLE ? .5f : touch ? v : .5f+y*.5f;
        if (sys==SYSTEM_XE_1AP) {
            s->z=byte_axis(.5f+.5f*gain*aim_axis(raw->axis[2],c->dead));
            s->buttons=0;
            const uint16_t from[]={INPUT_A,INPUT_B,INPUT_C,INPUT_X,INPUT_Y,INPUT_Z,INPUT_START,INPUT_MODE};
            const uint16_t to[]={INPUT_XE_A,INPUT_XE_B,INPUT_XE_C,INPUT_XE_D,INPUT_XE_E1,INPUT_XE_E2,INPUT_XE_START,INPUT_XE_SELECT};
            for (int i=0;i<8;i++) if (keys&from[i]) s->buttons|=to[i];
            if (raw->held&(1u<<8)) s->buttons|=INPUT_XE_A2;
            if (raw->held&(1u<<9)) s->buttons|=INPUT_XE_B2;
        } else {
            s->buttons|=keys&INPUT_BUTTON1;
            if (sys==SYSTEM_SPORTSPAD) s->buttons|=keys&INPUT_BUTTON2;
        }
    } else {
        s->u=touch ? u : s->u+x*5/r->width;
        s->v=touch ? v : s->v+y*5/r->height;
        if (sys==SYSTEM_GRAPHIC_BOARD) {
            if (inside || (keys&INPUT_A)) s->buttons|=INPUT_GRAPHIC_PEN;
            if (keys&INPUT_B) s->buttons|=INPUT_GRAPHIC_DO;
            if (keys&INPUT_C) s->buttons|=INPUT_GRAPHIC_MENU;
        } else {
            s->off=(touch && !inside) || (keys&INPUT_X);
            if (touch || s->off || (keys&INPUT_A)) s->buttons|=INPUT_A;
            if (sys==SYSTEM_MENACER) s->buttons|=keys&(INPUT_B|INPUT_C);
        }
    }
    s->u=limit(s->u,0,1); s->v=limit(s->v,0,1);
    int gun=sys==SYSTEM_MENACER || sys==SYSTEM_JUSTIFIER || sys==SYSTEM_LIGHTPHASER;
    float a=s->u+c->dx/(float)r->width, b=s->v+c->dy/(float)r->height;
    s->x=gun ? (int)limit(a*r->width,0,r->width-1) : byte_axis(a);
    s->y=gun ? (int)limit(b*r->height,0,r->height-1) : byte_axis(b);
    if (s->off) s->x=s->y=512;
}
