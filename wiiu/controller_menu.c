#include "controller_menu.h"
#include "controller_store.h"
#include "mapping_menu.h"
#include "peripherals.h"
#include "controls.h"
#include "controller_devices.h"
#include "shared.h"
#include "localization.h"
#include "notifications.h"
#include "ui.h"
#include <stdio.h>
#include <stdbool.h>

static SDL_Renderer *renderer;
static int selected;
static bool devices_open, resetting;
static bool mapping_open, calibration;
static uint32_t previous;
static bool wait_release;

void wiiu_controller_menu_open(SDL_Renderer *target)
{
    renderer = target;
    resetting = calibration = mapping_open = false;
    selected = 0;
    devices_open = false;
    previous = 0;
    wait_release = true;
}

static void change_assignment(int player, int direction)
{
    int c = wiiu_controls_assignment(player);
    if (c < -1) c = -1;
    for (int i = 0; i < WIIU_PHYSICAL_COUNT + 1; i++) {
        c += direction;
        if (c >= WIIU_PHYSICAL_COUNT) c = -1;
        if (c < -1) c = WIIU_PHYSICAL_COUNT - 1;
        if (c == -1 || wiiu_controls_connected(c)) {
            wiiu_controls_assign(player, c);
            break;
        }
    }
}

static int device_count(void)
{
    return peripheral_active(2) ? 6 : 5;
}

static int update_menu(void)
{
    uint32_t keys = wiiu_controls_menu();
    uint32_t pressed = keys & ~previous;
    previous = keys;

    if (wait_release) {
        if (!keys) wait_release = false;
        return 0;
    }

    if (mapping_open) {
        if (mapping_update(keys, pressed)) {
            mapping_open = false;
            wait_release = true;
        }
        return 0;
    }

    if (calibration) {
        if (peripheral_menu(keys,pressed)) {
            calibration=false;
            wait_release=true;
        }
        return 0;
    }
    if (resetting) {
        if (pressed&MENU_CONFIRM) controllers_reset();
        if (pressed&(MENU_CONFIRM|MENU_BACK)) {
            resetting=false;
            wait_release=true;
        }
        return 0;
    }
    int count = devices_open ? device_count() : 6;
    if ((pressed & MENU_BACK) ||
        (selected == count-1 && (pressed & MENU_CONFIRM))) {
        if (!devices_open) return 1;
        devices_open = false;
        selected = 2;
        wait_release = true;
        return 0;
    }

    if (pressed & MENU_UP)
        selected = (selected + count - 1) % count;
    else if (pressed & MENU_DOWN)
        selected = (selected + 1) % count;

    if (devices_open && selected>=2 && selected<count-1 &&
        (pressed & MENU_CONFIRM) && peripheral_active(selected-2)) {
        peripheral_open(selected-2);
        calibration=true;
    } else if (!devices_open && selected==4 && (pressed&MENU_CONFIRM)) {
        resetting=true;
        wait_release=true;
    } else if (!devices_open && selected == 3 && (pressed & MENU_CONFIRM)) {
        mapping_open = true;
        mapping_open_menu();
    } else if (!devices_open && selected == 2 &&
        (pressed & MENU_CONFIRM)) {
        devices_open = true;
        selected = 0;
        wait_release = true;
    } else if (selected < 2) {
        int d = (pressed & MENU_LEFT) ? -1 :
                (pressed & (MENU_RIGHT | MENU_CONFIRM)) ? 1 : 0;
        if (d) {
            if (devices_open) peripheral_cycle(selected, d);
            else change_assignment(selected, d);
        }
    }

    return 0;
}

int wiiu_controller_menu_update(void)
{
    int closed=update_menu();
    controllers_changed();
    return closed;
}

static const SDL_Color bg = {17,21,28,255};
static const SDL_Color panel = {27,34,45,255};
static const SDL_Color active = {41,75,114,255};
static const SDL_Color accent = {139,194,255,255};
static const SDL_Color text = {232,237,245,255};
static const SDL_Color muted = {154,168,186,255};

int wiiu_controller_menu_draw(void)
{
    SDL_RenderSetLogicalSize(renderer, UI_WIDTH, UI_HEIGHT);
    SDL_SetRenderDrawColor(renderer,bg.r,bg.g,bg.b,bg.a);
    SDL_RenderClear(renderer);
    if (resetting) {
        wiiu_ui_text_fit(TR("CTRL_RESET_Q"),32,185,790,accent,true);
        wiiu_ui_footer(TR("MAP_YES"),NULL,text,0);
        SDL_RenderPresent(renderer);
        return 1;
    }
    if (mapping_open || calibration) {
        if (calibration) peripheral_panel();
        else mapping_draw();
        wiiu_osd_draw(renderer);
        SDL_RenderPresent(renderer);
        return 1;
    }
    const char *title = TR(devices_open ? "SEGA_DEVICES" : "CONTROLLERS");
    wiiu_ui_text(title,(UI_WIDTH-wiiu_ui_text_width(title,true))/2,
                 20,accent,true);

    for (int p = 0; p < (devices_open ? device_count() : 6); p++) {
        int y = 56 + p * 36;
        char label[64], value[128];
        wiiu_ui_rect(30,y,794,36,p==selected?active:panel);
        if (devices_open && p>=2 && p<device_count()-1) {
            int slot=p-2;
            snprintf(label,sizeof(label),"%s %s",TR("AIM_SETTINGS"),
                     slot==2 ? "Justifier 2" : slot ? "B" : "A");
            wiiu_ui_text_centered(label,50,y,36,text,false);
            wiiu_ui_text_fit(peripheral_active(slot) ? peripheral_name(slot) :
                TR("NOT_AVAILABLE"),480,y+6,320,peripheral_active(slot)?accent:muted,false);
            continue;
        }
        if (p >= 2) {
            const char *key = devices_open || p == 5 ? "BACK" : p==4 ? "CTRL_RESET" :
                              p == 2 ? "SEGA_DEVICES" : "MAPPING";
            wiiu_ui_text_centered(TR(key),50,y,36,text,false);
            continue;
        }
        snprintf(label,sizeof(label),"%s %d",TR("PLAYER"),p+1);
        if (devices_open) {
            snprintf(value,sizeof(value),"%s%s",peripheral_name(p),
                peripheral_locked(p) ? " (Auto)" : "");
            const char *mode=value;
            wiiu_ui_text_centered(label,50,y,36,text,false);
            wiiu_ui_text_fit(mode,300,y+6,490,accent,false);
            continue;
        }
        int c = wiiu_controls_assignment(p);
        const char *name = wiiu_controls_name(c);
        if (c < 0)
            snprintf(value,sizeof(value),"%s",
                TR(c == -2 ? "AUTOMATIC" : "NONE"));
        else if (!name)
            snprintf(value,sizeof(value),"%s %d (%s)",
                TR("CHANNEL"),c,TR("DISCONNECTED"));
        else snprintf(value,sizeof(value),"%s",name);
        wiiu_ui_text_centered(label,50,y,36,text,false);
        wiiu_ui_text_fit(value,300,y+9,490,accent,false);
    }

    if (devices_open) {
        wiiu_ui_text_fit(TR("CTRL_EXPERIMENT"),40,276,790,accent,false);
        wiiu_ui_text(TR("ACTIVE_DEVICES"),40,306,accent,true);
        for (int p = 0; p < 2; p++) {
            const char *name;
            switch (input.dev[p*4]) {
                case DEVICE_PAD2B: name = TR("PAD_2B"); break;
                case DEVICE_PAD3B: name = TR("PAD_3B"); break;
                case DEVICE_PAD6B: name = TR("PAD_6B"); break;
                case NO_DEVICE: name = TR("NONE"); break;
                default: name = peripheral_name(p); break;
            }
            char line[160];
            snprintf(line,sizeof(line),"%s %d : %s",
                     TR("PLAYER"),p+1,name);
            wiiu_ui_text_fit(line,40,343+p*31,774,text,false);
        }
        wiiu_ui_footer(TR("MAP_NAV"),NULL,text,0);
        wiiu_osd_draw(renderer);
        SDL_RenderPresent(renderer);
        return 1;
    }

    int count = 0;
    for (int c = 0; c < WIIU_PHYSICAL_COUNT; c++)
        count += wiiu_controls_connected(c);

    char line[160];
    snprintf(line,sizeof(line),"%s : %d/%d",
        TR("PHYSICAL_CONTROLLERS"),count,WIIU_PHYSICAL_COUNT);
    wiiu_ui_text(line,40,276,accent,true);

    for (int c = 0; c < WIIU_PHYSICAL_COUNT; c++) {
        const char *name = wiiu_controls_name(c);
        if (name)
            snprintf(line,sizeof(line),"%d - %s",c,name);
        else
            snprintf(line,sizeof(line),"%s %d - %s",
                TR("CHANNEL"),c,TR("DISCONNECTED"));
        wiiu_ui_text_fit(line,40,306+c*23,760,
                         name?text:muted,false);
    }

    wiiu_ui_footer(TR("MAP_NAV"),NULL,text,0);
    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);
    return 1;
}
