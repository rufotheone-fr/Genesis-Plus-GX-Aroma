#ifdef PAD_HOST_TEST
#include "../core/input_hw/input.h"
#else
#include "shared.h"
#include "ui.h"
#endif
#include "mapping_menu.h"
#include "pad_diagram.h"
#include "localization.h"
#include <stdio.h>

enum { CHANNEL, DEVICE, TEST, RESET, FIRST_LINE };
enum { EDIT, CAPTURE, SHARE, RESTORE, MONITOR };
/* Presentation only. Each row references the original core line. */
static const uint16_t two[] = {
    INPUT_UP, INPUT_DOWN, INPUT_LEFT, INPUT_RIGHT, INPUT_BUTTON1, INPUT_BUTTON2, INPUT_START
};
static const uint16_t three[] = {
    INPUT_UP, INPUT_DOWN, INPUT_LEFT, INPUT_RIGHT, INPUT_A, INPUT_B, INPUT_C, INPUT_START
};
static const uint16_t six[] = {
    INPUT_UP, INPUT_DOWN, INPUT_LEFT, INPUT_RIGHT, INPUT_A, INPUT_B, INPUT_C,
    INPUT_X, INPUT_Y, INPUT_Z, INPUT_START, INPUT_MODE
};
static struct {
    int channel, instance, row, state, waiting, exit_instance;
    sega_pad_mode_t mode;
    pad_family_t family;
    pad_sample_t sample;
    uint32_t candidate, exit_since, progress;
} menu;

static int line_count(void)
{
    return menu.mode == SEGA_PAD_2B ? 7 : menu.mode == SEGA_PAD_3B ? 8 : 12;
}

static const uint16_t *rows(void)
{
    return menu.mode == SEGA_PAD_2B ? two : menu.mode == SEGA_PAD_3B ? three : six;
}

static const char *line_name(int i)
{
    static const char *names[] = {
        "\u2191","\u2193","\u2190","\u2192","A","B","C","X","Y","Z"
    };
    if (rows()[i] == INPUT_START) return "Start";
    if (rows()[i] == INPUT_MODE) return "Mode";
    if (menu.mode == SEGA_PAD_2B && i >= 4) return i == 4 ? "1" : "2";
    return names[i];
}

static uint16_t selected_line(void)
{
    return menu.row < FIRST_LINE ? 0 : rows()[menu.row-FIRST_LINE];
}

static pad_mapping_t *profile(void)
{
    return pad_profile(menu.channel, menu.family, menu.mode);
}

static void enter(int state)
{
    menu.state = state;
    menu.waiting = 1;
    menu.exit_instance = -1;
    menu.progress = 0;
    if (state != SHARE) menu.candidate = 0;
}

static void choose_channel(int c)
{
    menu.channel = c;
    menu.family = wiiu_pad_family(c);
    menu.instance = wiiu_pad_instance(c);
    wiiu_pad_sample(c,&menu.sample);
    for (int p=0; p<WIIU_PLAYER_COUNT; ++p)
        if (wiiu_controls_assignment(p) == c && wiiu_active_pad(p) != SEGA_PAD_AUTO)
            menu.mode = wiiu_active_pad(p);
}

void mapping_open_menu(void)
{
    menu.row = CHANNEL;
    menu.mode = SEGA_PAD_6B;
    int c = wiiu_controls_assignment(0);
    if (!wiiu_controls_connected(c)) {
        c = 0;
        while (c < WIIU_PHYSICAL_COUNT-1 && !wiiu_controls_connected(c)) ++c;
    }
    choose_channel(c);
    wiiu_controls_reset_gameplay();
    enter(EDIT);
}

static uint16_t visible_lines(void)
{
    uint16_t mask = 0;
    for (int i=0; i<line_count(); ++i) mask |= rows()[i];
    return mask;
}

static void commit_binding(int transfer)
{
    pad_mapping_t *m = profile();
    if (transfer)
        m->lines[__builtin_ctz(menu.candidate)] &= ~visible_lines();
    pad_bind(m,selected_line(),pad_sources(m,selected_line()) | menu.candidate);
    enter(EDIT);
}

int mapping_testing(void)
{
    return menu.state == MONITOR;
}

enum { EXIT_MS = 1200 };

static void monitor_exit(void)
{
    /* Never combine buttons from different controllers or across reconnects. */
    int instance = -1;
    for (int c=0; c<WIIU_PHYSICAL_COUNT; ++c) {
        pad_sample_t sample;
        unsigned chord = (1u<<10) | (1u<<11);
        if (wiiu_pad_sample(c,&sample) && (sample.held & chord) == chord) {
            instance = wiiu_pad_instance(c);
            break;
        }
    }
    uint32_t now = SDL_GetTicks();
    if (instance != menu.exit_instance) {
        menu.exit_instance = instance;
        menu.exit_since = now;
    }
    menu.progress = instance < 0 ? 0 : now-menu.exit_since;
    if (menu.progress >= EXIT_MS) {
        wiiu_controls_reset_gameplay();
        enter(EDIT);
    }
}

static void capture(void)
{
    capture_result_t result = pad_capture(&menu.candidate,menu.sample.held);
    if (result == CAPTURE_REARM) enter(CAPTURE);
    if (result != CAPTURE_READY) return;
    if (pad_conflicts(profile(),visible_lines(),selected_line(),
                      menu.candidate,0))
        enter(SHARE);
    else commit_binding(0);
}

int mapping_update(uint32_t keys, uint32_t pressed)
{
    int instance = wiiu_pad_instance(menu.channel);
    if (instance != menu.instance) {
        menu.instance = instance;
        if (instance >= 0) menu.family = wiiu_pad_family(menu.channel);
        enter(menu.state == MONITOR ? MONITOR : EDIT);
    }
    wiiu_pad_sample(menu.channel,&menu.sample);
    if (menu.state == CAPTURE) {
        unsigned cancel = menu.family == PAD_WIIMOTE ? (3u<<6) : 3u;
        if ((menu.sample.held & cancel) == cancel) {
            enter(EDIT);
            return 0;
        }
    }
    if (menu.waiting) {
        if (!keys && (menu.state != CAPTURE || !menu.sample.held))
            menu.waiting = 0;
        return 0;
    }
    if (menu.state == MONITOR) {
        monitor_exit();
        return 0;
    }
    if (menu.state == CAPTURE) {
        capture();
        return 0;
    }
    if (pressed & MENU_BACK) {
        if (menu.state == EDIT) return 1;
        enter(EDIT);
        return 0;
    }
    if (menu.state == SHARE) {
        if (pressed & MENU_CONFIRM) commit_binding(0);
        else if (pressed & MENU_MINUS) commit_binding(1);
        return 0;
    }
    if (menu.state == RESTORE) {
        if (pressed & MENU_CONFIRM) {
            *profile() = pad_defaults(menu.family);
            enter(EDIT);
        }
        return 0;
    }
    int count = FIRST_LINE + line_count();
    int d = (pressed & MENU_LEFT) ? -1 : (pressed & MENU_RIGHT) ? 1 : 0;
    if (pressed & MENU_UP) menu.row = (menu.row+count-1)%count;
    else if (pressed & MENU_DOWN) menu.row = (menu.row+1)%count;
    else if (menu.row == CHANNEL && (d || (pressed & MENU_CONFIRM))) {
        for (int n=1; n<=WIIU_PHYSICAL_COUNT; ++n) {
            int c = (menu.channel + (d<0 ? -n : n) + WIIU_PHYSICAL_COUNT)%WIIU_PHYSICAL_COUNT;
            if (wiiu_controls_connected(c)) {
                choose_channel(c);
                break;
            }
        }
    } else if (menu.row == DEVICE && (d || (pressed & MENU_CONFIRM))) {
        menu.mode = 1 + ((int)menu.mode-1+(d<0 ? 2 : 1))%3;
    } else if (instance >= 0 && menu.row >= FIRST_LINE && (pressed & MENU_MINUS)) {
        pad_bind(profile(),selected_line(),0);
    } else if (instance >= 0 && (pressed & MENU_CONFIRM)) {
        if (menu.row == TEST) enter(MONITOR);
        else if (menu.row == RESET) enter(RESTORE);
        else if (menu.row >= FIRST_LINE) enter(CAPTURE);
    }
    return 0;
}

#ifndef PAD_HOST_TEST
static const SDL_Color panel={27,34,45,255}, active={41,75,114,255},
    text={232,237,245,255}, blue={139,194,255,255}, warning={255,192,103,255},
    green={102,236,170,255};

static void bindings(int i, int y, uint16_t result)
{
    char buf[256] = "";
    uint32_t sources = pad_sources(profile(),rows()[i]);
    int shared = 0;
    for (int k=0; k<PAD_SOURCES; ++k) {
        if (!(sources & (1u<<k))) continue;
        if (profile()->lines[k] & visible_lines() & ~rows()[i]) shared = 1;
        size_t used = strlen(buf);
        snprintf(buf+used,sizeof(buf)-used,"%s%s",used ? " / " : "",pad_label(menu.family,k));
    }
    wiiu_ui_text(line_name(i),30,y,result & rows()[i] ? green : text,false);
    if (shared) wiiu_ui_text("!",98,y,warning,false);
    if (!sources)
        wiiu_ui_text(TR("MAP_EMPTY"),120,y,warning,false);
    else if (menu.row == i+FIRST_LINE)
        wiiu_ui_text_scroll(buf,120,y,288,blue,false,SDL_GetTicks());
    else wiiu_ui_text_fit(buf,120,y,288,blue,false);
}

static void footer(uint16_t result)
{
    char buf[256] = "";
    const char *help = "MAP_NAV";
    if (menu.instance < 0) {
        help = menu.state == MONITOR ? "MAP_EXIT" : "MAP_NAV";
        snprintf(buf,sizeof(buf),"%s",TR("DISCONNECTED"));
    } else if (menu.state == MONITOR) {
        help = "MAP_EXIT";
        snprintf(buf,sizeof(buf),"%s   %s",TR("MAP_TEST"),TR("MAP_LIVE"));
        for (int i=0; i<line_count(); ++i)
            if (result & rows()[i]) {
                size_t used = strlen(buf);
                snprintf(buf+used,sizeof(buf)-used," %s",line_name(i));
            }
    } else if (menu.state == RESTORE) {
        help = "MAP_YES";
        snprintf(buf,sizeof(buf),"%s",TR("MAP_RESET_Q"));
    } else if (menu.state == SHARE) {
        help = "MAP_CONFLICT";
        uint16_t other = pad_conflicts(profile(),visible_lines(),selected_line(),menu.candidate,0);
        snprintf(buf,sizeof(buf),"%s %s :",TR("MAP_SHARE"),
                 pad_label(menu.family,__builtin_ctz(menu.candidate)));
        for (int i=0; i<line_count(); ++i)
            if (other & rows()[i]) {
                size_t used = strlen(buf);
                snprintf(buf+used,sizeof(buf)-used," %s",line_name(i));
            }
    } else if (menu.state == CAPTURE) {
        help = menu.family == PAD_WIIMOTE ? "MAP_CANCEL_REMOTE" : "MAP_CANCEL";
        snprintf(buf,sizeof(buf),"%s  %s  %s",line_name(menu.row-FIRST_LINE),
                 TR(menu.waiting || menu.candidate ? "MAP_RELEASE" : "MAP_PRESS"),
                 menu.candidate ? pad_label(menu.family,__builtin_ctz(menu.candidate)) : "");
    } else {
        if (menu.row >= FIRST_LINE) help = "MAP_OP";
        snprintf(buf,sizeof(buf),"%s",TR("MAP_COLORS"));
    }
    wiiu_ui_footer(TR(help),buf,menu.state == EDIT ? blue : warning,
                              806*menu.progress/EXIT_MS);
}

void mapping_draw(void)
{
    char buf[128];
    const pad_sample_t idle = {0};
    const pad_sample_t *sample = mapping_testing() ? &menu.sample : &idle;
    uint16_t result = pad_translate(profile(),sample->held) & visible_lines();
    uint16_t focus = selected_line();
    wiiu_ui_text(TR(mapping_testing() ? "MAP_TEST" : "MAPPING"),21,9,blue,true);
    int top = mapping_testing() ? FIRST_LINE : SDL_max(0,menu.row-9);
    int height = mapping_testing() ? 29 : 35;
    int limit = mapping_testing() ? 12 : 10;
    for (int r=top; r<top+limit && r<FIRST_LINE+line_count(); ++r) {
        int y = 47+(r-top)*height;
        wiiu_ui_rect(20,y,398,height-2,menu.row == r ? active : panel);
        if (r >= FIRST_LINE) bindings(r-FIRST_LINE,y+2,result);
        else {
            if (r == CHANNEL) snprintf(buf,sizeof(buf),"< %s %d >",TR("CHANNEL"),menu.channel);
            else if (r == DEVICE) snprintf(buf,sizeof(buf),"< %s >",wiiu_device_mode_name(menu.mode));
            else snprintf(buf,sizeof(buf),"%s",TR(r == TEST ? "MAP_TEST" : "MAP_RESET"));
            wiiu_ui_text_fit(buf,30,y+4,370,text,false);
        }
    }
    int total = FIRST_LINE+line_count();
    if (!mapping_testing()) wiiu_ui_rect(419,47+top*height*limit/total,3,height*limit*limit/total,blue);
    const char *name = wiiu_controls_name(menu.channel);
    snprintf(buf,sizeof(buf),"%d  %s",menu.channel,name ? name : TR("DISCONNECTED"));
    wiiu_ui_text_fit(buf,442,16,394,name ? blue : warning,false);
    draw_physical_pad(menu.family,sample,pad_sources(profile(),focus));
    if (sample->axes) {
        snprintf(buf,sizeof(buf),"LX %d   LY %d",sample->axis[0],sample->axis[1]);
        if (sample->axes == 4)
            snprintf(buf,sizeof(buf),"L %d/%d  R %d/%d",sample->axis[0],sample->axis[1],
                     sample->axis[2],sample->axis[3]);
        wiiu_ui_text_fit(buf,439,218,402,text,false);
    }
    snprintf(buf,sizeof(buf),"Sega %dB    %s",menu.mode == SEGA_PAD_2B ? 2 :
             menu.mode == SEGA_PAD_3B ? 3 : 6,sample->axes ? TR("MAP_ZONE") : "");
    wiiu_ui_text_fit(buf,439,243,402,blue,false);
    draw_sega_pad(menu.mode,result,focus);
    footer(result);
}
#endif
