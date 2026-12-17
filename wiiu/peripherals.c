#include "shared.h"
#include "peripherals.h"
#include "controller_store.h"
#include "ui.h"
#include "pad_diagram.h"
#include "video.h"
#include "localization.h"
#include <stdio.h>
#include <string.h>

/* Slots 0/1 follow the two freely assigned players. Slot 2 is the chained gun. */
static const int port[]={0,4,5};
static int fixed[2], md, compatible, bank;
static int base_x,base_y;
static aim_view_t view;
static aim_state_t state[3];
static int waiting[3], instance[3], active[3];
static const int devices[]={SYSTEM_MOUSE,SYSTEM_XE_1AP,SYSTEM_PADDLE,SYSTEM_SPORTSPAD,
    SYSTEM_GRAPHIC_BOARD,SYSTEM_LIGHTPHASER,SYSTEM_MENACER,SYSTEM_JUSTIFIER};
static const char *names[]={"Mega Mouse","XE-1 AP","Paddle Control","Sports Pad",
    "Graphic Board","Light Phaser","Menacer","Justifier"};

static int system_for(int slot) { return input.system[slot ? 1 : 0]; }
static int channel(int slot)
{
    if (slot<2) return wiiu_controls_assignment(slot);
    return controller_prefs.second==wiiu_controls_assignment(0) || controller_prefs.second==wiiu_controls_assignment(1) ? -1 : controller_prefs.second;
}

int peripheral_active(int slot)
{
    if (slot==2 && input.system[1]!=SYSTEM_JUSTIFIER) return 0;
    switch (input.dev[port[slot]]) {
        case DEVICE_MOUSE: case DEVICE_XE_1AP: case DEVICE_LIGHTGUN:
        case DEVICE_GRAPHIC_BOARD: case DEVICE_PADDLE: case DEVICE_SPORTSPAD:
            return system_for(slot)<=SYSTEM_GRAPHIC_BOARD;
        default: return 0;
    }
}

static aim_config_t *config_for(int slot)
{
    static aim_config_t offline;
    int ch=channel(slot);
    if (!wiiu_controls_connected(ch)) {
        offline=aim_defaults;
        return &offline;
    }
    return &controller_prefs.aim[ch][wiiu_pad_family(ch)][system_for(slot)];
}

static void neutral(int slot)
{
    int p=port[slot],sys=system_for(slot);
    int rest=sys==SYSTEM_MOUSE ? 0 : input.dev[p]==DEVICE_LIGHTGUN ? 512 : 128;
    input.pad[p]=0;
    input.analog[p][0]=input.analog[p][1]=rest;
    if (sys==SYSTEM_XE_1AP) input.analog[p+1][0]=128;
    state[slot]=(aim_state_t){.u=.5f,.v=.5f};
    waiting[slot]=1;
    active[slot]=0;
}

void peripheral_reset(void)
{
    for (int i=0;i<3;i++) if (peripheral_active(i)) neutral(i);
}

void peripheral_disconnect(int c)
{
    for (int i=0;i<3;i++)
        if (channel(i)==c && peripheral_active(i)) neutral(i);
}

void peripheral_view(int x,int y,int w,int h,int curve)
{
    aim_view_t next={x,y,w,h,bitmap.viewport.x,bitmap.viewport.y,
                     bitmap.viewport.w,bitmap.viewport.h,curve};
    if (memcmp(&view,&next,sizeof(view))) {
        for (int i=0;i<3;i++) {
            state[i].touching=0;
            state[i].rem_x=state[i].rem_y=0;
        }
        view=next;
    }
}

static void restore_offsets(void)
{
    if (!fixed[1]) {
        input.x_offset=input.system[1]==SYSTEM_MENACER ? 64 : base_x;
        input.y_offset=base_y;
    }
}

static void apply_ports(void)
{
    restore_offsets();
    io_init();
    input_reset();
    wiiu_controls_reset_gameplay();
    wiiu_controls_reset_pause();
}

void peripheral_restore_defaults(void)
{
    peripheral_reset();
    for (int i=0;i<2;i++) {
        if (!fixed[i]) input.system[i]=SYSTEM_GAMEPAD;
        config.input[i].padtype=DEVICE_PAD2B|DEVICE_PAD3B|DEVICE_PAD6B;
    }
    apply_ports();
}

void peripheral_start(void)
{
    md=system_hw==SYSTEM_MD || system_hw==SYSTEM_MCD;
    compatible=(md || system_hw==SYSTEM_SMS || system_hw==SYSTEM_SMS2 ||
                system_hw==SYSTEM_MARKIII) && input.dev[0]!=DEVICE_TEREBI;
    bank=compatible ? md : 2;
    base_x=input.x_offset;
    base_y=input.y_offset;
    memset(&view,0,sizeof(view));
    int changed=0;
    for (int i=0;i<2;i++) {
        fixed[i]=input.system[i]!=SYSTEM_GAMEPAD || old_system[i]!=-1;
        int choice=controller_prefs.system[bank][i];
        if (input.dev[0]!=DEVICE_TEREBI && !fixed[i] && choice &&
            aim_allowed(md,i,choice,input.system[1-i])) {
            input.system[i]=choice;
            if (choice==SYSTEM_GAMEPAD) config.input[i].padtype=controller_prefs.type[bank][i];
            changed=1;
        }
    }
    if (changed) apply_ports();
    peripheral_reset();
}

int peripheral_locked(int p)
{
    return fixed[p] || input.dev[0]==DEVICE_TEREBI;
}

const char *peripheral_name(int p)
{
    for (unsigned i=0;i<sizeof(devices)/sizeof(*devices);i++)
        if (devices[i]==system_for(p)) return names[i];
    if (input.dev[0]==DEVICE_TEREBI || input.system[p]!=SYSTEM_GAMEPAD)
        return TR("SPECIAL_DEVICE");
    return wiiu_device_mode_name(wiiu_device_get_mode(p));
}

void peripheral_cycle(int p,int direction)
{
    if (peripheral_locked(p)) return;
    int list[16],count=0,current=0;
    for (int i=0;i<SEGA_PAD_COUNT;i++)
        if (wiiu_device_mode_allowed(i)) list[count++]=i;
    if (compatible)
        for (unsigned i=0;i<sizeof(devices)/sizeof(*devices);i++)
            if (aim_allowed(md,p,devices[i],input.system[1-p]))
                list[count++]=SEGA_PAD_COUNT+devices[i];
    if (!count) return;
    int now=input.system[p]==SYSTEM_GAMEPAD ? (int)wiiu_device_get_mode(p) :
            SEGA_PAD_COUNT+input.system[p];
    for (int i=0;i<count;i++) if (list[i]==now) current=i;
    int next=list[(current+direction+count)%count];
    peripheral_reset();
    input.system[p]=next<SEGA_PAD_COUNT ? SYSTEM_GAMEPAD : next-SEGA_PAD_COUNT;
    controller_prefs.system[bank][p]=input.system[p];
    if (next<SEGA_PAD_COUNT && (int)wiiu_device_get_mode(p)!=next) {
        restore_offsets();
        wiiu_device_set_mode(p,next);
    } else apply_ports();
    controller_prefs.type[bank][p]=config.input[p].padtype;
}

static aim_touch_t touch_for(int c)
{
    if (c==0 && SDL_GetNumTouchDevices()>0 && SDL_GetNumTouchFingers(0)>0) {
        SDL_Finger *f=SDL_GetTouchFinger(0,0);
        if (f) {
            SDL_Renderer *renderer=wiiu_video_get_renderer();
            int w,h;
            SDL_GetWindowSize(SDL_RenderGetWindow(renderer),&w,&h);
            aim_touch_t result={.down=1};
            SDL_RenderWindowToLogical(renderer,f->x*w,f->y*h,&result.x,&result.y);
            return result;
        }
    }
    return (aim_touch_t){0};
}

static void simulate(int slot,aim_state_t *out,const pad_sample_t *sample,aim_touch_t t)
{
    int c=channel(slot);
    pad_mapping_t *m=pad_profile(c,wiiu_pad_family(c),SEGA_PAD_6B);
    uint16_t keys=m ? pad_translate(m,sample->held) : 0;
    aim_step(out,config_for(slot),&view,system_for(slot),sample,keys,t);
}

void peripheral_update(int slot)
{
    int c=channel(slot),p=port[slot],id=wiiu_pad_instance(c);
    pad_sample_t raw;
    if (instance[slot]!=id) {
        instance[slot]=id;
        neutral(slot);
    }
    if (!wiiu_pad_sample(c,&raw) || view.width<=0 || view.height<=0) {
        neutral(slot);
        return;
    }
    aim_touch_t t=touch_for(c);
    if (waiting[slot]) {
        aim_config_t *c_settings=config_for(slot);
        if ((raw.held&0xffff) || (c_settings->touch && t.down)) return;
        for (int i=0;i<raw.axes;i++)
            if (aim_axis(raw.axis[i],c_settings->dead)) return;
        waiting[slot]=0;
        return;
    }
    aim_state_t *s=&state[slot];
    simulate(slot,s,&raw,t);
    input.pad[p]=s->buttons;
    input.analog[p][0]=s->x;
    input.analog[p][1]=s->y;
    if (system_for(slot)==SYSTEM_XE_1AP) input.analog[p+1][0]=s->z;
    active[slot]=1;
}

static void marker(float u,float v,SDL_Color color)
{
    float x,y;
    aim_project(&view,u,v,&x,&y);
    SDL_Color black={0,0,0,255};
    wiiu_ui_rect(x-10,y-2,21,5,black);
    wiiu_ui_rect(x-2,y-10,5,21,black);
    wiiu_ui_rect(x-9,y-1,19,3,color);
    wiiu_ui_rect(x-1,y-9,3,19,color);
}

static void pointer(int slot,const aim_state_t *s)
{
    if (s->off) return;
    float u=s->x/255.f,v=s->y/255.f;
    if (input.dev[port[slot]]==DEVICE_LIGHTGUN) {
        u=(s->x+.5f)/view.width;
        v=(s->y+.5f)/view.height;
    } else if (system_for(slot)==SYSTEM_MOUSE) {
        u=s->u; v=s->v;
    }
    marker(u,v,slot==0 ? (SDL_Color){255,98,93,255} :
               slot==1 ? (SDL_Color){75,222,255,255} : (SDL_Color){123,255,125,255});
}

void peripheral_draw(void)
{
    for (int i=0;i<3;i++)
        if (peripheral_active(i) && active[i] && config_for(i)->cursor)
            pointer(i,&state[i]);
}

enum { TEST_VIEW, CALIBRATE, SPEED, DEAD, FLIP_X, FLIP_Y, OFFSET_X, OFFSET_Y,
       CURSOR, TOUCH, RESET_SETTINGS, EXTRA_CHANNEL, ROWS };
static const char *labels[]={"MAP_TEST","AIM_TARGET","AIM_SPEED","AIM_DEAD",
    "AIM_X","AIM_Y","AIM_DX","AIM_DY","AIM_CURSOR","AIM_TOUCH","AIM_RESET","CHANNEL"};
static int slot,row,confirm,release_keys,testing,exit_id,target,was_down;
static float sum_x,sum_y;
static Uint32 since;
static aim_state_t preview;
static pad_sample_t sample;
static const float targets[][2]={{.5f,.5f},{.16f,.19f},{.84f,.19f},{.84f,.81f},{.16f,.81f}};

int peripheral_testing(void) { return testing; }

void peripheral_open(int index)
{
    slot=index;
    row=index==2 ? EXTRA_CHANNEL : TEST_VIEW;
    confirm=testing=0;
    release_keys=1;
    preview=(aim_state_t){.u=.5f,.v=.5f};
    sample=(pad_sample_t){0};
    peripheral_reset();
}

static int enabled(int r)
{
    int sys=system_for(slot);
    int mouse=sys==SYSTEM_MOUSE, paddle=sys==SYSTEM_PADDLE;
    if (r==EXTRA_CHANNEL) return slot==2;
    if (!wiiu_controls_connected(channel(slot))) return r==TEST_VIEW;
    if (r==CALIBRATE) return channel(slot)==0 && config_for(slot)->touch && !mouse && !paddle;
    if (r==OFFSET_X || r==OFFSET_Y) return !mouse && !(r==OFFSET_Y && paddle);
    if (r==FLIP_Y) return !paddle;
    if (r==TOUCH) return channel(slot)==0;
    return 1;
}

static int bound(int n,int min,int max) { return n<min ? min : n>max ? max : n; }

static void change_setting(int d)
{
    aim_config_t *c=config_for(slot);
    switch (row) {
        case SPEED: c->speed=bound(c->speed+d*10,10,300); break;
        case DEAD: c->dead=bound(c->dead+d*819,0,16384); break;
        case FLIP_X: c->invert_x^=1; break;
        case FLIP_Y: c->invert_y^=1; break;
        case OFFSET_X: c->dx=bound(c->dx+d,-64,64); break;
        case OFFSET_Y: c->dy=bound(c->dy+d,-64,64); break;
        case CURSOR: c->cursor^=1; break;
        case TOUCH: c->touch^=1; break;
        case EXTRA_CHANNEL:
            for (int i=0;i<=WIIU_PHYSICAL_COUNT;i++) {
                controller_prefs.second+=d;
                if (controller_prefs.second>=WIIU_PHYSICAL_COUNT) controller_prefs.second=-1;
                if (controller_prefs.second< -1) controller_prefs.second=WIIU_PHYSICAL_COUNT-1;
                if (controller_prefs.second<0 || wiiu_controls_connected(channel(2))) break;
            }
            break;
    }
}

static void finish_test(void)
{
    testing=0;
    release_keys=1;
    wiiu_controls_reset_gameplay();
}

static void test_frame(void)
{
    int id=-1;
    for (int i=0;i<WIIU_PHYSICAL_COUNT;i++) {
        pad_sample_t other;
        if (wiiu_pad_sample(i,&other) && (other.held&0xc00)==0xc00) {
            id=wiiu_pad_instance(i);
            break;
        }
    }
    Uint32 now=SDL_GetTicks();
    if (exit_id!=id) { exit_id=id; since=now; }
    if (id>=0 && now-since>=1200) { finish_test(); return; }
    int ch=channel(slot);
    if (!wiiu_pad_sample(ch,&sample) || !view.width || !view.height) {
        preview=(aim_state_t){.u=.5f,.v=.5f};
        if (row==CALIBRATE) finish_test();
        return;
    }
    aim_touch_t t=touch_for(ch);
    simulate(slot,&preview,&sample,t);
    if (row==CALIBRATE && t.down && !was_down) {
        float u,v;
        aim_config_t *c=config_for(slot);
        if (aim_unproject(&view,t.x,t.y,&u,&v)) {
            if (c->invert_x) u=1-u;
            if (c->invert_y) v=1-v;
            sum_x+=(targets[target][0]-u)*view.width;
            sum_y+=(targets[target][1]-v)*view.height;
            if (++target==5) {
                c->dx=aim_calibrate(sum_x,5);
                c->dy=aim_calibrate(sum_y,5);
                finish_test();
            }
        }
    }
    was_down=t.down;
}

int peripheral_menu(uint32_t keys,uint32_t pressed)
{
    if (release_keys) {
        if (!keys && !touch_for(channel(slot)).down) release_keys=0;
        return 0;
    }
    if (testing) { test_frame(); return 0; }
    if (!enabled(row)) {
        confirm=0;
        row=slot==2 ? EXTRA_CHANNEL : TEST_VIEW;
    }
    if (confirm) {
        if (pressed&MENU_CONFIRM) *config_for(slot)=aim_defaults;
        if (pressed&(MENU_CONFIRM|MENU_BACK)) confirm=0;
        return 0;
    }
    if (pressed&MENU_BACK) return 1;
    if (pressed&(MENU_UP|MENU_DOWN)) {
        int d=(pressed&MENU_UP) ? -1 : 1;
        do { row=(row+d+ROWS)%ROWS; } while (!enabled(row));
    } else if (pressed&MENU_CONFIRM && row==RESET_SETTINGS) confirm=1;
    else if (pressed&MENU_CONFIRM && (row==TEST_VIEW || row==CALIBRATE)) {
        preview=(aim_state_t){.u=.5f,.v=.5f};
        exit_id=-1;
        testing=release_keys=1;
        target=was_down=0;
        sum_x=sum_y=0;
    } else if (pressed&(MENU_LEFT|MENU_RIGHT|MENU_CONFIRM))
        change_setting(pressed&MENU_LEFT ? -1 : 1);
    return 0;
}

static const SDL_Color white={233,238,245,255},cyan={139,194,255,255},
    highlight={41,75,114,255},dark={17,21,28,255},gold={255,205,83,255};

static const char *guide(int sys)
{
    switch (sys) {
        case SYSTEM_MOUSE: return "AIM_MOUSE";
        case SYSTEM_GRAPHIC_BOARD: return "AIM_BOARD";
        case SYSTEM_XE_1AP: return "AIM_XE";
        case SYSTEM_PADDLE: return "AIM_PADDLE";
        case SYSTEM_SPORTSPAD: return "AIM_SPORT";
        case SYSTEM_MENACER: return "AIM_MENACER";
        default: return "AIM_GUN";
    }
}

static void live_buttons(char *buf,size_t size)
{
    int sys=system_for(slot);
    const char *normal[]={"","","","","B","C","A","Start"};
    const char *xe[]={"","","","","D","C","B2","A2","B","A","Select","Start","E2","E1"};
    const char *board[]={"Menu","Do",TR("AIM_PEN"),"","","","","Start"};
    const char *mouse[]={"","","","","L","R","M","Start"};
    const char **list=sys==SYSTEM_XE_1AP ? xe : sys==SYSTEM_GRAPHIC_BOARD ? board :
                      sys==SYSTEM_MOUSE ? mouse : normal;
    for (int i=0;i<(sys==SYSTEM_XE_1AP ? 14 : 8);i++) if (preview.buttons&(1u<<i)) {
        size_t used=strlen(buf);
        snprintf(buf+used,size-used," %s",list[i]);
    }
}

void peripheral_panel(void)
{
    char buf[192];
    int sys=system_for(slot),ch=channel(slot);
    aim_config_t *c=config_for(slot);
    if (testing) {
        wiiu_video_draw_preview();
        if (view.width && view.height) {
            for (int i=0;i<5;i++)
                if (row!=CALIBRATE || i==target) marker(targets[i][0],targets[i][1],gold);
            if (wiiu_controls_connected(ch)) pointer(slot,&preview);
        }
        wiiu_ui_rect(0,0,854,30,dark);
        if (!view.width || !view.height) snprintf(buf,sizeof(buf),"%s",TR("NOT_AVAILABLE"));
        else if (!wiiu_controls_connected(ch)) snprintf(buf,sizeof(buf),"%s",TR("DISCONNECTED"));
        else if (row==CALIBRATE) snprintf(buf,sizeof(buf),"%s  %d/5",TR("AIM_TAP"),target+1);
        else {
            snprintf(buf,sizeof(buf),"%sX %d  %sY %d   %s",sys==SYSTEM_MOUSE?"Δ":"",preview.x,
                     sys==SYSTEM_MOUSE?"Δ":"",preview.y,
                     preview.off ? TR("AIM_OFFSCREEN") : "");
            if (sys==SYSTEM_PADDLE) snprintf(buf,sizeof(buf),"X %d",preview.x);
            if (sys==SYSTEM_XE_1AP) snprintf(buf,sizeof(buf),"X %d  Y %d  Z %d",preview.x,preview.y,preview.z);
            live_buttons(buf,sizeof(buf));
        }
        wiiu_ui_text_fit(buf,14,2,824,white,false);
        wiiu_ui_footer(TR("MAP_EXIT"),NULL,cyan,0);
        return;
    }
    snprintf(buf,sizeof(buf),"%s   /   %s",peripheral_name(slot),
        wiiu_controls_connected(ch) ? wiiu_controls_name(ch) : TR("DISCONNECTED"));
    wiiu_ui_text_fit(buf,24,9,810,cyan,true);
    int values[]={0,0,c->speed,c->dead,c->invert_x,c->invert_y,c->dx,c->dy,c->cursor,c->touch,0,ch};
    int y=50;
    for (int i=0;i<ROWS;i++) {
        if (!enabled(i)) continue;
        if (i==row) wiiu_ui_rect(18,y,413,28,highlight);
        wiiu_ui_text_fit(TR(labels[i]),27,y+3,275,white,false);
        if (i==FLIP_X || i==FLIP_Y || i==TOUCH || i==CURSOR)
            snprintf(buf,sizeof(buf),"%s",TR(values[i] ? "AIM_ON" : "AIM_OFF"));
        else if (i==EXTRA_CHANNEL && ch<0) snprintf(buf,sizeof(buf),"%s",TR("NONE"));
        else if (i==DEAD) snprintf(buf,sizeof(buf),"%d%%",(c->dead*100+16384)/32768);
        else if (i==TEST_VIEW || i==CALIBRATE || i==RESET_SETTINGS) snprintf(buf,sizeof(buf),">");
        else snprintf(buf,sizeof(buf),"%d%s",values[i],i==SPEED?"%":"");
        wiiu_ui_text_fit(buf,310,y+3,118,cyan,false);
        y+=29;
    }
    if (wiiu_controls_connected(ch)) {
        pad_sample_t idle={0};
        draw_physical_pad(wiiu_pad_family(ch),&idle,0);
    }
    wiiu_ui_text_fit(TR("CTRL_EXPERIMENT"),450,342,390,gold,false);
    wiiu_ui_text_fit(TR("AIM_PROFILE"),450,229,390,cyan,false);
    wiiu_ui_text_fit(TR(guide(sys)),450,264,390,white,false);
    wiiu_ui_text_fit(TR(sys==SYSTEM_XE_1AP ? "AIM_THROTTLE" :
        sys==SYSTEM_MENACER || sys==SYSTEM_JUSTIFIER || sys==SYSTEM_LIGHTPHASER ?
        "AIM_SHOT" : "AIM_STICK"),450,299,390,white,false);
    wiiu_ui_footer(TR(confirm ? "MAP_YES" : "MAP_NAV"),
                              confirm ? TR("AIM_CONFIRM") : NULL,gold,0);
}
