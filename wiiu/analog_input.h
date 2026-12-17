#ifndef WIIU_ANALOG_INPUT_H
#define WIIU_ANALOG_INPUT_H
#include "pad_mapping.h"
typedef struct {
    int x,y,w,h, border_x,border_y,width,height,curve;
} aim_view_t;
typedef struct { int speed,dead,invert_x,invert_y,dx,dy,cursor,touch; } aim_config_t;
typedef struct {
    float u,v,last_x,last_y,rem_x,rem_y;
    int touching,x,y,z,off;
    uint16_t buttons;
} aim_state_t;
typedef struct { int down; float x,y; } aim_touch_t;
int aim_allowed(int md,int port,int system,int other);
void aim_project(const aim_view_t *view,float u,float v,float *x,float *y);
int aim_unproject(const aim_view_t *view,float x,float y,float *u,float *v);
float aim_axis(int value,int dead);
int aim_calibrate(float total,int count);
void aim_step(aim_state_t *state,const aim_config_t *cfg,const aim_view_t *view,
              int system,const pad_sample_t *sample,uint16_t keys,aim_touch_t touch);
#endif
