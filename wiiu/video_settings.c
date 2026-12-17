#include "video.h"
#include "menu_overlay.h"
#include "shared.h"
#include "video_settings.h"
#include "video_presets.h"
#include "video_effects.h"
#include "ntsc_filters.h"
#include "emulation.h"
#include "controls.h"
#include "notifications.h"
#include "ui.h"
#include "localization.h"
#include <stdio.h>
#include <stdbool.h>

typedef enum {
    ROOT, PRESETS, DISPLAY, SIGNAL, CRT, LCD,
    BEZELS, APPEARANCE, RESET
} page_t;

typedef enum {
    OPEN_PRESETS, OPEN_DISPLAY, OPEN_SIGNAL,
    OPEN_CRT, OPEN_LCD, OPEN_BEZELS,
    OPEN_APPEARANCE, OPEN_RESET, BACK,
    ASPECT, INTEGER, FILTER, LINEAR,
    SCANLINES, MASK, INTENSITY, CURVATURE,
    LCD_GRID, GHOSTING, BEZEL, OPACITY, LANGUAGE_ITEM,
    CANCEL_RESET, CONFIRM_RESET, PRESET_ITEM
} item_t;

static SDL_Renderer *renderer;
static page_t page;
static int selected, root_selected;
static uint32_t previous_keys;
static bool wait_release, preview;

static const item_t root_items[] = {
    OPEN_PRESETS, OPEN_DISPLAY, OPEN_SIGNAL,
    OPEN_CRT, OPEN_LCD, OPEN_BEZELS,
    OPEN_APPEARANCE, OPEN_RESET, BACK
};

static const item_t display_items[] = {ASPECT, INTEGER, BACK};
static const item_t signal_items[] = {FILTER, LINEAR, BACK};
static const item_t crt_items[] = {
    SCANLINES, MASK, INTENSITY, CURVATURE, BACK
};
static const item_t lcd_items[] = {LCD_GRID, GHOSTING, BACK};
static const item_t bezel_items[] = {BEZEL, BACK};
static const item_t appearance_items[] = {OPACITY, LANGUAGE_ITEM, BACK};
static const item_t reset_items[] = {CANCEL_RESET, CONFIRM_RESET};

static int item_count(void)
{
    static const int counts[] = {9, PRESET_COUNT+1, 3, 3, 5, 3, 2, 3, 2};
    return counts[page];
}

static item_t get_item(int i)
{
    switch (page)
    {
        case PRESETS: return i == PRESET_COUNT ? BACK : PRESET_ITEM;
        case DISPLAY: return display_items[i];
        case SIGNAL: return signal_items[i];
        case CRT: return crt_items[i];
        case LCD: return lcd_items[i];
        case BEZELS: return bezel_items[i];
        case APPEARANCE: return appearance_items[i];
        case RESET: return reset_items[i];
        default: return root_items[i];
    }
}

static void adjust(item_t item, int d)
{
    switch (item)
    {
        case ASPECT:
            video_effects.aspect = (video_effects.aspect+d+ASPECT_COUNT)%ASPECT_COUNT; break;
        case INTEGER:
            video_effects.integer_scaling ^= 1; break;
        case FILTER:
            if (!wiiu_ntsc_set((config.ntsc+d+4)%4))
                wiiu_osd_push(OSD_ERROR, "NTSC initialization failed");
            wiiu_emulation_invalidate_video(); break;
        case LINEAR:
            video_effects.linear ^= 1; break;
        case SCANLINES:
            video_effects.scanlines = (video_effects.scanlines+d*5+105)%105; break;
        case MASK:
            video_effects.mask = ((video_effects.mask == MASK_LCD ? 0 :
                video_effects.mask)+d+3)%3; break;
        case INTENSITY:
            video_effects.mask_intensity = (video_effects.mask_intensity+d*5+105)%105; break;
        case CURVATURE:
            video_effects.curvature = (video_effects.curvature+d*5+105)%105; break;
        case LCD_GRID:
            video_effects.mask = video_effects.mask == MASK_LCD ? MASK_NONE : MASK_LCD; break;
        case GHOSTING:
            if (!config.ntsc) {
                int level = ((config.lcd+32)/64+d+5)%5;
                config.lcd = level == 4 ? 255 : level*64;
                wiiu_emulation_invalidate_video();
            } break;
        case BEZEL:
            video_effects.bezel = (video_effects.bezel+d+BEZEL_COUNT)%BEZEL_COUNT; break;
        case LANGUAGE_ITEM:
            if (!wiiu_language_save(
                (wiiu_language_mode()+d+LANGUAGE_MODE_COUNT)%LANGUAGE_MODE_COUNT))
                wiiu_osd_push(OSD_ERROR, TR("LANG_SAVE_ERROR"));
            break;
        case OPACITY:
            menu_opacity += d*5;
            if (menu_opacity < 20) menu_opacity = 20;
            if (menu_opacity > 100) menu_opacity = 100;
            break;
        default: break;
    }
}

void wiiu_video_settings_open(SDL_Renderer *target)
{
    renderer = target;
    page = ROOT;
    selected = root_selected = previous_keys = 0;
    wait_release = true;
    preview = false;
}

static int go_back(void)
{
    if (page == ROOT) return 1;
    page = ROOT;
    selected = root_selected;
    return 0;
}

int wiiu_video_settings_update(void)
{
    uint32_t keys = wiiu_controls_menu();
    if (wait_release) {
        previous_keys = keys;
        if (!keys) wait_release = false;
        return 0;
    }

    uint32_t pressed = keys & ~previous_keys;
    previous_keys = keys;
    preview = (keys & MENU_PREVIEW) != 0;
    if (preview) return 0;
    if (pressed & MENU_BACK) return go_back();

    int count = item_count();
    if (pressed & MENU_UP) selected = (selected+count-1)%count;
    else if (pressed & MENU_DOWN) selected = (selected+1)%count;

    item_t item = get_item(selected);
    if (pressed & MENU_CONFIRM) {
        if (item <= OPEN_RESET) {
            root_selected = selected;
            page = (page_t)(item+1);
            selected = 0;
        } else if (item == BACK || item == CANCEL_RESET) return go_back();
        else if (item == PRESET_ITEM || item == CONFIRM_RESET) {
            if (!wiiu_preset_apply(item == CONFIRM_RESET ? PRESET_ORIGINAL : selected))
                wiiu_osd_push(OSD_ERROR, "Preset initialization failed");
            else if (item == CONFIRM_RESET) return go_back();
        }
    } else if (pressed & MENU_LEFT) adjust(item, -1);
    else if (pressed & MENU_RIGHT) adjust(item, 1);
    return 0;
}

static const char *page_title(void)
{
    static const char *titles[] = {
        "VIDEO SETTINGS", "PRESETS", "DISPLAY & SCALING",
        "SIGNAL & FILTERING", "CRT EFFECTS", "LCD EFFECTS",
        "BEZELS", "MENU APPEARANCE", "RESET SETTINGS"
    };
    if (page == APPEARANCE) return TR("APPEARANCE_TITLE");
    return titles[page];
}

static const char *item_label(item_t item, int i)
{
    static const char *labels[] = {
        "Presets", "Display & scaling", "Signal & filtering",
        "CRT effects", "LCD effects", "Bezels",
        "Menu appearance", "Reset video settings", "Back",
        "Aspect ratio", "Integer scaling", "Video filter",
        "Filtering", "Scanlines", "Screen mask",
        "Mask intensity", "CRT curvature", "LCD grid",
        "LCD ghosting", "Bezel", "Menu opacity", "Language",
        "Cancel", "Confirm reset", ""
    };
    switch (item) {
        case OPEN_APPEARANCE: return TR("APPEARANCE");
        case OPACITY: return TR("OPACITY");
        case LANGUAGE_ITEM: return TR("LANGUAGE");
        case BACK: return TR("BACK");
        default: break;
    }
    return item == PRESET_ITEM ? wiiu_preset_name(i) : labels[item];
}

static const char *item_value(item_t item, int i)
{
    static char buffer[32];
    static const char *filters[] = {"Original","Composite","S-Video","RGB"};
    static const char *masks[] = {"None","Aperture","Shadow","LCD Grid"};
    static const char *aspects[] = {"Auto","Pixel Perfect","4:3","16:9"};
    static const char *bezels[] = {"None","Square","Rounded"};
    int value;

    switch (item)
    {
        case OPEN_PRESETS: return wiiu_preset_name(wiiu_preset_current());
        case ASPECT: return aspects[video_effects.aspect];
        case INTEGER: return video_effects.integer_scaling ? "On" : "Off";
        case FILTER: return filters[config.ntsc];
        case LINEAR: return video_effects.linear ? "Linear" : "Nearest";
        case MASK: return masks[video_effects.mask];
        case LCD_GRID: return video_effects.mask == MASK_LCD ? "On" : "Off";
        case BEZEL: return bezels[video_effects.bezel];
        case PRESET_ITEM: return i == wiiu_preset_current() ? "Active" : "";
        case SCANLINES: value = video_effects.scanlines; break;
        case INTENSITY: value = video_effects.mask_intensity; break;
        case CURVATURE: value = video_effects.curvature; break;
        case LANGUAGE_ITEM:
            switch (wiiu_language_mode()) {
                case LANGUAGE_EN: return "English";
                case LANGUAGE_FR: return "Français";
                default: return TR("AUTOMATIC");
            }
        case OPACITY: value = menu_opacity; break;
        case GHOSTING:
            if (config.ntsc) return "Unavailable";
            value = (config.lcd*100+127)/255; break;
        default: return item < OPEN_RESET ? ">" : "";
    }
    snprintf(buffer, sizeof(buffer), "%d%%", value);
    return buffer;
}

int wiiu_video_settings_draw(void)
{
    if (!renderer) return 0;
    const SDL_Color bg = {17,21,28,255};
    const SDL_Color panel = {27,34,45,255};
    const SDL_Color active = {41,75,114,255};
    const SDL_Color accent = {139,194,255,255};
    const SDL_Color text = {232,237,245,255};


    SDL_RenderSetLogicalSize(renderer, UI_WIDTH, UI_HEIGHT);
    SDL_SetRenderDrawColor(renderer,bg.r,bg.g,bg.b,bg.a);
    SDL_RenderClear(renderer);
    wiiu_video_draw_preview();

    if (preview) {
        SDL_RenderPresent(renderer);
        return 1;
    }

    wiiu_menu_overlay_draw(renderer,12,12,400,456);
    const char *title = page_title();
    wiiu_ui_text(title,212-wiiu_ui_text_width(title,true)/2,
        30,accent,true);

    for (int i=0; i<item_count(); i++)
    {
        int y = 78+i*36;
        bool sel = i == selected;
        item_t item = get_item(i);
        const char *label = item_label(item,i);
        const char *value = item_value(item,i);

        wiiu_ui_rect(24,y,376,33,sel ? active : panel);
        if (sel) wiiu_ui_rect(24,y,4,33,accent);

        int x = item == BACK ? 212-wiiu_ui_text_width(label,sel)/2 : 40;
        wiiu_ui_text_centered(label,x,y,33,sel ? accent : text,sel);
        wiiu_ui_text_centered(value,384-wiiu_ui_text_width(value,false),
            y,33,accent,false);
    }

    int select = page==ROOT || page==PRESETS || page==RESET || get_item(selected)==BACK;
    wiiu_ui_panel_footer(TR(select ? "SELECT_HELP" : "ADJUST_HELP"));

    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);
    return 1;
}
