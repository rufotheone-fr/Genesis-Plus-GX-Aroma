#include "version.h"
#include "notifications.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <whb/log.h>

#include "zip_browser.h"
#include "storage.h"
#include "ui.h"
#include "controls.h"

#define ZIP_VISIBLE_ROWS 8
#define ZIP_ROW_HEIGHT 36

static SDL_Renderer *renderer = NULL;

static zip_list_t zip_list = {0};

static char archive_path[STORAGE_PATH_MAX];

static size_t selected = 0;
static size_t first_visible = 0;

static Uint32 selection_time = 0;

/* Navigation state */

#define ZIP_REPEAT_DELAY 350
#define ZIP_REPEAT_INTERVAL 90

static uint32_t previous_keys = 0;
static uint32_t repeat_key = 0;
static Uint32 repeat_time = 0;

static bool wait_release = true;


/* Interface colors */

static const SDL_Color background =
    {16, 22, 32, 255};

static const SDL_Color accent =
    {105, 183, 255, 255};

static const SDL_Color text =
    {240, 244, 250, 255};

static const SDL_Color muted =
    {166, 184, 207, 255};

static const SDL_Color panel =
    {25, 35, 50, 255};

static const SDL_Color selection =
    {36, 87, 138, 255};

static const SDL_Color border =
    {52, 65, 82, 255};

static const SDL_Color warning =
    {255, 130, 130, 255};

/* Release ZIP browser resources */

void wiiu_zip_browser_close(void)
{
    wiiu_zip_free(&zip_list);

    renderer = NULL;
    archive_path[0] = '\0';

    selected = 0;
    first_visible = 0;
    selection_time = 0;

    previous_keys = 0;
    repeat_key = 0;
    repeat_time = 0;
    wait_release = true;

}

/* Open archive inventory */

zip_browser_result_t wiiu_zip_browser_open(
    SDL_Renderer *target,
    const char *path)
{
    wiiu_zip_browser_close();

    if (!target || !path ||
        strlen(path) >= sizeof(archive_path))
        return ZIP_BROWSER_ERROR;

    if (!wiiu_zip_list(path, &zip_list))
        return ZIP_BROWSER_ERROR;

    renderer = target;

    strcpy(archive_path, path);

    selection_time = SDL_GetTicks();

    WHBLogPrintf(
        "ZIP browser: %u ROMs",
        (unsigned int)zip_list.count
    );

    if (zip_list.count == 0)
        return ZIP_BROWSER_EMPTY;

    if (zip_list.count == 1)
        return ZIP_BROWSER_SINGLE;

    return ZIP_BROWSER_MULTIPLE;
}

/* Return currently selected entry */

const zip_entry_t *wiiu_zip_browser_selected(void)
{
    if (selected >= zip_list.count)
        return NULL;

    return &zip_list.entries[selected];
}


/* Keep selected ROM inside the visible list */

static void adjust_scroll(void)
{
    if (!zip_list.count)
    {
        selected = 0;
        first_visible = 0;
        return;
    }

    if (selected >= zip_list.count)
        selected = zip_list.count - 1;

    if (selected < first_visible)
        first_visible = selected;

    if (selected >= first_visible + ZIP_VISIBLE_ROWS)
    {
        first_visible =
            selected - ZIP_VISIBLE_ROWS + 1;
    }

    size_t max_first =
        zip_list.count > ZIP_VISIBLE_ROWS ?
        zip_list.count - ZIP_VISIBLE_ROWS : 0;

    if (first_visible > max_first)
        first_visible = max_first;
}

/* Move selection without wrapping */

static void move_selection(
    int direction,
    size_t step)
{
    if (!zip_list.count)
        return;

    size_t old_selected = selected;

    if (direction < 0)
    {
        selected = selected > step ?
                   selected - step : 0;
    }
    else
    {
        size_t remaining =
            zip_list.count - 1 - selected;

        selected += step < remaining ?
                    step : remaining;
    }

    adjust_scroll();

    if (selected != old_selected)
        selection_time = SDL_GetTicks();
}

/* Process controller input */

zip_browser_action_t wiiu_zip_browser_update(void)
{
    if (!renderer || !zip_list.count)
        return ZIP_ACTION_NONE;

    uint32_t keys = wiiu_controls_menu();

    /* Prevent inherited button presses */

    if (wait_release)
    {
        previous_keys = keys;

        if (keys == 0)
            wait_release = false;

        return ZIP_ACTION_NONE;
    }

    uint32_t pressed = keys & ~previous_keys;

    previous_keys = keys;

    Uint32 now = SDL_GetTicks();

    /* Back takes priority over launch */

    if (pressed & MENU_BACK)
        return ZIP_ACTION_BACK;

    if (pressed & MENU_CONFIRM)
    {
        const zip_entry_t *entry =
            wiiu_zip_browser_selected();

        if (entry)
        {
            WHBLogPrintf(
                "ZIP browser: selected index %lu: %s",
                entry->index,
                entry->name
            );

            return ZIP_ACTION_LAUNCH;
        }
    }

    uint32_t direction = 0;

    if (keys & MENU_UP)
        direction = MENU_UP;
    else if (keys & MENU_DOWN)
        direction = MENU_DOWN;
    else if (keys & MENU_PAGE_UP)
        direction = MENU_PAGE_UP;
    else if (keys & MENU_PAGE_DOWN)
        direction = MENU_PAGE_DOWN;

    uint32_t action = 0;

    if (!direction)
    {
        repeat_key = 0;
    }
    else if (direction != repeat_key)
    {
        repeat_key = direction;
        repeat_time = now + ZIP_REPEAT_DELAY;
        action = direction;
    }
    else if (SDL_TICKS_PASSED(now, repeat_time))
    {
        repeat_time = now + ZIP_REPEAT_INTERVAL;
        action = direction;
    }

    switch (action)
    {
        case MENU_UP:
            move_selection(-1, 1);
            break;

        case MENU_DOWN:
            move_selection(1, 1);
            break;

        case MENU_PAGE_UP:
            move_selection(-1, ZIP_VISIBLE_ROWS);
            break;

        case MENU_PAGE_DOWN:
            move_selection(1, ZIP_VISIBLE_ROWS);
            break;
    }

    return ZIP_ACTION_NONE;
}

/* Format uncompressed ROM size */

static void format_size(
    unsigned long size,
    char *buffer,
    size_t capacity)
{
    if (size >= 1048576UL)
    {
        snprintf(
            buffer, capacity,
            "%.2f MiB",
            (double)size / 1048576.0
        );
    }
    else if (size >= 1024UL)
    {
        snprintf(
            buffer, capacity,
            "%.0f KiB",
            (double)size / 1024.0
        );
    }
    else
    {
        snprintf(
            buffer, capacity,
            "%lu B", size
        );
    }
}

/* Check supported ZIP entry properties */

static bool entry_supported(
    const zip_entry_t *entry)
{
    return entry->size > 0 &&
           !(entry->flags & 1) &&
           (entry->method == 0 ||
            entry->method == 8);
}

/* Draw cartridge icon */

static void draw_cartridge(int x, int y)
{
    wiiu_ui_rect(
        x + 2, y,
        19, 21, muted
    );

    wiiu_ui_rect(
        x + 5, y + 3,
        13, 9, border
    );

    wiiu_ui_rect(
        x + 5, y + 17,
        13, 3, accent
    );
}

/* Draw ZIP browser */

int wiiu_zip_browser_draw(void)
{
    if (!renderer)
        return 0;

    SDL_SetRenderDrawColor(
        renderer,
        background.r,
        background.g,
        background.b,
        background.a
    );

    SDL_RenderClear(renderer);

    /* Header */

    wiiu_ui_rect(
        0, 0,
        UI_WIDTH, 5,
        accent
    );

    wiiu_ui_text(
        "GENESIS PLUS GX",
        24, 12,
        accent, true
    );

    wiiu_ui_text(
        APP_BUILD_LABEL,
        24, 52,
        muted, false
    );

    wiiu_ui_text(
        "ZIP ARCHIVE",
        685, 20,
        muted, false
    );

    /* Archive name */

    wiiu_ui_rect(
        24, 81,
        806, 34,
        panel
    );

    const char *name =
        strrchr(archive_path, '/');

    name = name ? name + 1 : archive_path;

    wiiu_ui_text_fit(
        name,
        36, 85,
        782,
        text, false
    );

    /* ROM list */

    wiiu_ui_rect(
        24, 125,
        806, 305,
        panel
    );

    for (size_t row = 0;
         row < ZIP_VISIBLE_ROWS;
         row++)
    {
        size_t index = first_visible + row;

        if (index >= zip_list.count)
            break;

        const zip_entry_t *entry =
            &zip_list.entries[index];

        int y = 133 +
            (int)row * ZIP_ROW_HEIGHT;

        if (index == selected)
        {
            wiiu_ui_rect(
                30, y,
                794, 34,
                selection
            );
        }

        draw_cartridge(42, y + 6);

        SDL_Color color =
            entry_supported(entry) ?
            text : warning;

        if (index == selected)
        {
            wiiu_ui_text_scroll(
                entry->name,
                75, y + 4,
                585,
                color, false,
                SDL_GetTicks() - selection_time
            );
        }
        else
        {
            wiiu_ui_text_fit(
                entry->name,
                75, y + 4,
                585,
                color, false
            );
        }

        char size[64];

        format_size(
            entry->size,
            size, sizeof(size)
        );

        int width =
            wiiu_ui_text_width(size, false);

        wiiu_ui_text(
            size,
            806 - width,
            y + 4,
            muted, false
        );
    }

    /* Footer */

    wiiu_ui_rect(
        24, 442,
        806, 1,
        border
    );

    char counter[64];

    snprintf(
        counter,
        sizeof(counter),
        "%u ROMs",
        (unsigned int)zip_list.count
    );

    wiiu_ui_text(
        counter,
        24, 449,
        muted, false
    );

    wiiu_ui_text(
        "A : Launch",
        185, 449,
        muted, false
    );

    wiiu_ui_text(
        "B : Back",
        305, 449,
        muted, false
    );

    wiiu_ui_text(
        "L/R : Page",
        425, 449,
        muted, false
    );

    wiiu_ui_text(
        "HOME : Quitter",
        650, 449,
        muted, false
    );

    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);

    return 1;
}
