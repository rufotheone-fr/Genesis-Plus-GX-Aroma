#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../wiiu/analog_input.h"
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int16_t int16;
#include "../core/input_hw/input.h"

static void ports(void)
{
    for (int p=0;p<2;p++) {
        assert(aim_allowed(1,p,SYSTEM_MENACER,SYSTEM_GAMEPAD)==p);
        assert(aim_allowed(1,p,SYSTEM_JUSTIFIER,SYSTEM_GAMEPAD)==p);
        assert(aim_allowed(1,p,SYSTEM_XE_1AP,SYSTEM_MOUSE));
        assert(!aim_allowed(1,p,SYSTEM_MOUSE,SYSTEM_MOUSE));
        assert(!aim_allowed(0,p,SYSTEM_GRAPHIC_BOARD,SYSTEM_GRAPHIC_BOARD));
        assert(aim_allowed(0,p,SYSTEM_GRAPHIC_BOARD,SYSTEM_GAMEPAD));
        assert(aim_allowed(0,p,SYSTEM_LIGHTPHASER,SYSTEM_GAMEPAD));
        assert(aim_allowed(0,p,SYSTEM_PADDLE,SYSTEM_SPORTSPAD));
        assert(!aim_allowed(1,p,SYSTEM_PADDLE,SYSTEM_GAMEPAD));
        assert(!aim_allowed(0,p,SYSTEM_MOUSE,SYSTEM_GAMEPAD));
        assert(!aim_allowed(1,p,SYSTEM_ACTIVATOR,SYSTEM_GAMEPAD));
    }
    assert(!aim_allowed(1,1,SYSTEM_JUSTIFIER,SYSTEM_LIGHTPHASER));
    assert(!aim_allowed(1,2,SYSTEM_GAMEPAD,SYSTEM_GAMEPAD));
}

static void geometry(void)
{
    aim_view_t cases[]={
        {107,0,640,480,0,0,320,224,0},{0,0,853,480,0,0,256,192,50},
        {147,30,560,420,8,12,256,192,100},{107,16,640,448,0,0,320,224,100}
    };
    float u,v,x,y;
    for (int r=0;r<4;r++)
        for (int i=0;i<21;i++)
            for (int j=0;j<21;j++) {
                aim_project(&cases[r],i*.05f,j*.05f,&x,&y);
                int inside=aim_unproject(&cases[r],x,y,&u,&v);
                if (i && j && i<20 && j<20) assert(inside);
                assert(fabsf(u-i*.05f)<.0001f && fabsf(v-j*.05f)<.0001f);
            }
    assert(!aim_unproject(&cases[0],106,240,&u,&v));
    assert(!aim_unproject(&cases[2],147,30,&u,&v));
    assert(!aim_unproject(&cases[3],108,17,&u,&v));
    assert(aim_unproject(&cases[0],427,240,&u,&v) && u==.5f && v==.5f);
    assert(aim_calibrate(23,5)==5 && aim_calibrate(-23,5)==-5);
    assert(aim_calibrate(500,5)==64 && aim_calibrate(-500,5)==-64);
}

int main(void)
{
    ports();
    geometry();
    assert(!aim_axis(6553,6553) && !aim_axis(-6553,6553));
    assert(aim_axis(6554,6553)>0 && aim_axis(-6554,6553)<0);
    assert(aim_axis(-32768,6553)==-1 && aim_axis(32767,6553)==1);
    aim_view_t r={107,0,640,480,0,0,320,224,0};
    aim_config_t c={100,6553,0,0,0,0,1,1};
    aim_state_t s={.u=.5f,.v=.5f};
    pad_sample_t pad={.axes=4};
    aim_touch_t t={1,427,240};
#define STEP(sys,k) aim_step(&s,&c,&r,SYSTEM_##sys,&pad,k,t)
    STEP(MOUSE,INPUT_B);
    assert(!s.x && !s.y && s.buttons==INPUT_MOUSE_LEFT);
    t.x+=40; t.y-=60;
    STEP(MOUSE,0);
    assert(s.x==20 && s.y==28 && !s.buttons);
    t.down=0;
    STEP(MOUSE,0);
    assert(!s.x && !s.y && !s.touching);
    t=(aim_touch_t){1,107,0};
    STEP(MOUSE,0);
    assert(!s.x && !s.y);
    t.x=747;
    STEP(MOUSE,0);
    assert(s.x==255);
    t=(aim_touch_t){1,427,240};
    c.dx=-7; c.dy=11;
    STEP(LIGHTPHASER,0);
    assert(s.x==153 && s.y==123 && s.buttons==INPUT_A);
    t.x=0;
    STEP(JUSTIFIER,0);
    assert(s.off && s.x==512 && s.y==512 && s.buttons==INPUT_A);
    t.down=0;
    STEP(MENACER,INPUT_X|INPUT_C);
    assert(s.off && s.buttons==(INPUT_A|INPUT_C));
    c.dx=c.dy=0;
    pad.axis[0]=-32768; pad.axis[1]=32767; pad.axis[2]=32767;
    STEP(XE_1AP,INPUT_X|INPUT_MODE);
    assert(!s.x && s.y==255 && s.z==255 && s.buttons==(INPUT_XE_D|INPUT_XE_SELECT));
    STEP(PADDLE,INPUT_B);
    assert(!s.x && s.buttons==INPUT_BUTTON1);
    c.invert_x=1;
    STEP(SPORTSPAD,INPUT_C);
    assert(s.x==255 && s.y==255 && s.buttons==INPUT_BUTTON2);
    t=(aim_touch_t){1,427,240};
    STEP(GRAPHIC_BOARD,INPUT_B|INPUT_C);
    assert(s.x==128 && s.y==128 && s.buttons==(INPUT_GRAPHIC_PEN|INPUT_GRAPHIC_DO|INPUT_GRAPHIC_MENU));
    puts("OK: 1764 projections, calibration, ports, dead zones, movement, 8 peripherals");
    return 0;
}
