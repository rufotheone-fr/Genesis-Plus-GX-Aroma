#include "version.h"
#include "notifications.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <whb/log.h>

#include "browser.h"
#include "storage.h"
#include "ui.h"
#include "controls.h"
#include "covers.h"

#define BROWSER_VISIBLE_ROWS 8
#define BROWSER_ROW_HEIGHT 36

static SDL_Renderer *browser_renderer = NULL;

static storage_list_t browser_list = {0};

static char browser_path[STORAGE_PATH_MAX];

static size_t selected = 0;
static size_t first_visible = 0;

static bool directory_ready = false;

static Uint32 selection_time = 0;

static char pending_rom[STORAGE_PATH_MAX] = {0};

int wiiu_browser_take_rom(
    char *path,
    size_t capacity)
{
    if (!pending_rom[0] || !path ||
        strlen(pending_rom) >= capacity)
        return 0;

    strcpy(path, pending_rom);

    pending_rom[0] = '\0';

    return 1;
}


/* Selected ROM cover */

#define COVER_LOAD_DELAY 200

static cover_t selected_cover = {0};
static bool cover_checked = false;

static void reset_cover(void)
{
    wiiu_cover_free(&selected_cover);
    cover_checked = false;
}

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

static const SDL_Color folder_color =
    {226, 187, 112, 255};

static const SDL_Color border =
    {52, 65, 82, 255};

/* Initialize browser */

int wiiu_browser_init(SDL_Renderer *renderer)
{
    if (!renderer)
        return 0;

    browser_renderer = renderer;

    if (SDL_RenderSetLogicalSize(
            renderer,
            UI_WIDTH,
            UI_HEIGHT) != 0)
    {
        return 0;
    }

    strcpy(browser_path, BROWSER_ROOT);

    selected = 0;
    first_visible = 0;
    selection_time = SDL_GetTicks();
    reset_cover();

    directory_ready = wiiu_storage_list(
        browser_path,
        &browser_list
    );

    WHBLogPrintf(
        "Browser: initialized"
    );

    WHBLogPrintf(
        "Browser: directory: %s",
        browser_path
    );

    WHBLogPrintf(
        "Browser: %u entries",
        (unsigned int)browser_list.count
    );

    return 1;
}


/* Navigation state */

#define MENU_REPEAT_DELAY 350
#define MENU_REPEAT_INTERVAL 90

static uint32_t previous_keys = 0;
static uint32_t repeat_key = 0;
static Uint32 repeat_time = 0;

static bool wait_release = false;

void wiiu_browser_reset_input(void)
{
    previous_keys = 0;
    repeat_key = 0;
    repeat_time = 0;

    wait_release = true;
}


/* Check whether a parent directory exists */

static bool has_parent(void)
{
    return strcmp(browser_path, BROWSER_ROOT) != 0;
}

/* Number of displayed entries, including parent */

static size_t entry_count(void)
{
    return browser_list.count + (has_parent() ? 1 : 0);
}

/* Resolve a displayed index */

static storage_entry_t *get_entry(size_t index)
{
    if (has_parent())
    {
        if (index == 0)
            return NULL;

        index--;
    }

    if (index >= browser_list.count)
        return NULL;

    return &browser_list.entries[index];
}

/* Keep selection inside visible area */

static void adjust_scroll(void)
{
    size_t count = entry_count();

    if (!count)
    {
        selected = 0;
        first_visible = 0;
        return;
    }

    if (selected >= count)
        selected = count - 1;

    if (selected < first_visible)
        first_visible = selected;

    if (selected >= first_visible + BROWSER_VISIBLE_ROWS)
        first_visible =
            selected - BROWSER_VISIBLE_ROWS + 1;

    size_t max_first =
        count > BROWSER_VISIBLE_ROWS ?
        count - BROWSER_VISIBLE_ROWS : 0;

    if (first_visible > max_first)
        first_visible = max_first;
}

/* Open directory without losing current list on error */

static int open_directory(const char *path)
{
    if (strlen(path) >= sizeof(browser_path))
        return 0;

    storage_list_t new_list = {0};

    if (!wiiu_storage_list(path, &new_list))
    {
        WHBLogPrintf(
            "Browser: cannot open %s", path
        );

        return 0;
    }

    wiiu_storage_free(&browser_list);

    browser_list = new_list;

    strcpy(browser_path, path);

    directory_ready = true;
    selected = 0;
    first_visible = 0;
    selection_time = SDL_GetTicks();

    reset_cover();

    WHBLogPrintf(
        "Browser: directory: %s (%u entries)",
        browser_path,
        (unsigned int)browser_list.count
    );

    return 1;
}

/* Return to parent and restore selection */

static void go_parent(void)
{
    if (!has_parent())
        return;

    char parent[STORAGE_PATH_MAX];
    char previous_folder[STORAGE_NAME_MAX];

    strcpy(parent, browser_path);

    size_t length = strlen(parent);

    if (length && parent[length - 1] == '/')
        parent[length - 1] = '\0';

    char *slash = strrchr(parent, '/');

    if (!slash)
        return;

    snprintf(
        previous_folder,
        sizeof(previous_folder),
        "%s",
        slash + 1
    );

    slash[1] = '\0';

    if (strlen(parent) < strlen(BROWSER_ROOT))
        return;

    if (!open_directory(parent))
        return;

    for (size_t i = 0; i < browser_list.count; i++)
    {
        if (browser_list.entries[i].is_directory &&
            strcmp(browser_list.entries[i].name,
                   previous_folder) == 0)
        {
            selected = i + (has_parent() ? 1 : 0);
            break;
        }
    }

    adjust_scroll();
}

/* Open selected entry */

static void open_selected(void)
{
    if (has_parent() && selected == 0)
    {
        go_parent();
        return;
    }

    storage_entry_t *entry = get_entry(selected);

    if (!entry)
        return;

    if (!entry->is_directory)
    {
        int length = snprintf(
            pending_rom,
            sizeof(pending_rom),
            "%s%s",
            browser_path,
            entry->name
        );

        if (length < 0 ||
            (size_t)length >= sizeof(pending_rom))
        {
            pending_rom[0] = '\0';

            WHBLogPrintf("Browser: ROM path too long");

            return;
        }

        WHBLogPrintf(
            "Browser: launch requested: %s",
            pending_rom
        );

        return;
    }

    char path[STORAGE_PATH_MAX];

    int length = snprintf(
        path,
        sizeof(path),
        "%s%s/",
        browser_path,
        entry->name
    );

    if (length < 0 ||
        (size_t)length >= sizeof(path))
    {
        WHBLogPrintf("Browser: path too long");
        return;
    }

    open_directory(path);
}

/* Move selection */

static void move_selection(int direction, size_t step)
{
    size_t old_selected = selected;
    size_t count = entry_count();

    if (!count)
        return;

    if (direction < 0)
    {
        selected = selected > step ?
                   selected - step : 0;
    }
    else
    {
        size_t remaining = count - 1 - selected;

        selected += step < remaining ?
                    step : remaining;
    }

    adjust_scroll();

    if (selected != old_selected)
    {
        selection_time = SDL_GetTicks();
        reset_cover();
    }
}

/* Update navigation */

void wiiu_browser_update(void)
{
    uint32_t keys = wiiu_controls_menu();

    if (wait_release)
    {
        previous_keys = keys;

        if (keys == 0)
            wait_release = false;

        return;
    }

    uint32_t pressed = keys & ~previous_keys;

    previous_keys = keys;

    Uint32 now = SDL_GetTicks();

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
        repeat_time = now + MENU_REPEAT_DELAY;
        action = direction;
    }
    else if (SDL_TICKS_PASSED(now, repeat_time))
    {
        repeat_time = now + MENU_REPEAT_INTERVAL;
        action = direction;
    }

    if (pressed & MENU_BACK)
    {
        go_parent();
        return;
    }

    if (pressed & MENU_CONFIRM)
    {
        open_selected();
        return;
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
            move_selection(-1, BROWSER_VISIBLE_ROWS);
            break;

        case MENU_PAGE_DOWN:
            move_selection(1, BROWSER_VISIBLE_ROWS);
            break;
    }
}

/* Draw folder icon */

static void draw_folder(int x, int y)
{
    wiiu_ui_rect(
        x + 2, y,
        9, 5,
        folder_color
    );

    wiiu_ui_rect(
        x, y + 4,
        23, 15,
        folder_color
    );
}

/* Draw cartridge icon */

static void draw_cartridge(int x, int y)
{
    wiiu_ui_rect(
        x + 2, y,
        19, 21,
        muted
    );

    wiiu_ui_rect(
        x + 5, y + 3,
        13, 9,
        border
    );

    wiiu_ui_rect(
        x + 5, y + 17,
        13, 3,
        folder_color
    );
}

/* Build display name without modifying filename */

static void display_name(
    const storage_entry_t *entry,
    bool is_parent,
    char *buffer,
    size_t capacity)
{
    snprintf(
        buffer,
        capacity,
        "%s",
        is_parent ? ".." :
        (entry ? entry->name : "")
    );

    if (entry && !entry->is_directory)
    {
        char *extension = strrchr(buffer, '.');

        if (extension && extension != buffer)
            *extension = '\0';
    }
}

/* Load cover only after selection stabilizes */

static void update_cover(void)
{
    if (cover_checked)
        return;

    storage_entry_t *entry = get_entry(selected);

    if (!entry || entry->is_directory)
    {
        cover_checked = true;
        return;
    }

    if (SDL_GetTicks() - selection_time <
        COVER_LOAD_DELAY)
        return;

    cover_checked = true;

    const char *relative =
        browser_path + strlen(BROWSER_ROOT);

    wiiu_cover_find(
        browser_renderer,
        relative,
        entry->name,
        &selected_cover
    );
}

/* Draw browser */

int wiiu_browser_draw(void)
{
    if (!browser_renderer)
        return 0;

    SDL_SetRenderDrawColor(
        browser_renderer,
        background.r,
        background.g,
        background.b,
        background.a
    );

    SDL_RenderClear(browser_renderer);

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
        "SD CARD",
        735, 20,
        muted, false
    );

    /* Current directory */

    wiiu_ui_rect(
        24, 81,
        806, 34,
        panel
    );

    const char *relative =
        browser_path + strlen(BROWSER_ROOT);

    char display_path[STORAGE_PATH_MAX];

    snprintf(
        display_path,
        sizeof(display_path),
        "ROMs / %s",
        relative
    );

    SDL_Rect path_clip =
        {36, 81, 782, 34};

    SDL_RenderSetClipRect(
        browser_renderer,
        &path_clip
    );

    wiiu_ui_text(
        display_path,
        36, 85,
        text, false
    );

    SDL_RenderSetClipRect(
        browser_renderer,
        NULL
    );

    /* File list and cover panel */

    wiiu_ui_rect(
        24, 125,
        525, 305,
        panel
    );

    wiiu_ui_rect(
        563, 125,
        267, 305,
        panel
    );

    /* File list */

    if (!directory_ready)
    {
        wiiu_ui_text(
            "Cannot open directory",
            42, 145,
            muted, false
        );
    }
    else if (!entry_count())
    {
        wiiu_ui_text(
            "Empty directory",
            42, 145,
            muted, false
        );
    }

    for (size_t row = 0;
         row < BROWSER_VISIBLE_ROWS;
         row++)
    {
        size_t index =
            first_visible + row;

        if (index >= entry_count())
            break;

        storage_entry_t *entry =
            get_entry(index);

        bool is_parent =
            has_parent() && index == 0;

        char name[STORAGE_NAME_MAX];

        display_name(
            entry, is_parent,
            name, sizeof(name)
        );

        bool is_directory =
            is_parent ||
            (entry && entry->is_directory);

        int y = 133 +
            (int)row * BROWSER_ROW_HEIGHT;

        if (index == selected)
        {
            wiiu_ui_rect(
                30, y,
                513, 34,
                selection
            );
        }

        if (is_directory)
            draw_folder(42, y + 7);
        else
            draw_cartridge(42, y + 6);

        SDL_Rect name_clip =
            {75, y, 459, 34};

        SDL_RenderSetClipRect(
            browser_renderer,
            &name_clip
        );

        if (index == selected)
        {
            wiiu_ui_text_scroll(
                name,
                75, y + 4,
                459,
                text, false,
                SDL_GetTicks() - selection_time
            );
        }
        else
        {
            wiiu_ui_text_fit(
                name,
                75, y + 4,
                459,
                text, false
            );
        }

        SDL_RenderSetClipRect(
            browser_renderer,
            NULL
        );
    }

    /* Selected ROM cover */

    update_cover();

    SDL_Rect cover_area =
    {
        578, 135,
        237, 222
    };

    wiiu_ui_rect(
        cover_area.x,
        cover_area.y,
        cover_area.w,
        cover_area.h,
        background
    );

    if (!wiiu_cover_draw(
            browser_renderer,
            &selected_cover,
            &cover_area))
    {
        const char *message =
            cover_checked ?
            "No cover" : "Loading...";

        int width =
            wiiu_ui_text_width(message, false);

        wiiu_ui_text(
            message,
            cover_area.x +
                (cover_area.w - width) / 2,
            235,
            muted, false
        );
    }

    /* Selected entry information */

    if (selected < entry_count())
    {
        storage_entry_t *entry =
            get_entry(selected);

        bool is_parent =
            has_parent() && selected == 0;

        char name[STORAGE_NAME_MAX];

        display_name(
            entry, is_parent,
            name, sizeof(name)
        );

        bool is_directory =
            is_parent ||
            (entry && entry->is_directory);

        SDL_Rect info_clip =
            {578, 365, 237, 32};

        SDL_RenderSetClipRect(
            browser_renderer,
            &info_clip
        );

        wiiu_ui_text_fit(
            name,
            578, 369,
            237,
            text, false
        );

        SDL_RenderSetClipRect(
            browser_renderer,
            NULL
        );

        const char *format = NULL;

        if (entry && !entry->is_directory)
            format = strrchr(entry->name, '.');

        char details[64];

        if (format)
            snprintf(details, sizeof(details),
                     "Format : %s", format + 1);
        else
            snprintf(details, sizeof(details),
                     "%s",
                     is_parent ? "Parent directory" :
                     (is_directory ? "Directory" : "ROM"));

        wiiu_ui_text_fit(
            details,
            578, 399,
            237,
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
        "%u entries",
        (unsigned int)browser_list.count
    );

    wiiu_ui_text(
        counter,
        24, 449,
        muted, false
    );

    wiiu_ui_text(
        "A : Open",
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

    wiiu_osd_draw(browser_renderer);
    SDL_RenderPresent(browser_renderer);

    return 1;
}

/* Release browser resources */

void wiiu_browser_shutdown(void)
{
    reset_cover();

    wiiu_storage_free(&browser_list);

    browser_renderer = NULL;

    browser_path[0] = '\0';

    selected = 0;
    first_visible = 0;

    directory_ready = false;
}
