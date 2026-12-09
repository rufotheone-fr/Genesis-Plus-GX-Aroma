#ifndef WIIU_ZIP_BROWSER_H
#define WIIU_ZIP_BROWSER_H

#include <SDL2/SDL.h>
#include "fileio.h"

typedef enum
{
    ZIP_BROWSER_ERROR = -1,
    ZIP_BROWSER_EMPTY = 0,
    ZIP_BROWSER_SINGLE = 1,
    ZIP_BROWSER_MULTIPLE = 2

} zip_browser_result_t;

zip_browser_result_t wiiu_zip_browser_open(
    SDL_Renderer *renderer,
    const char *path
);


typedef enum
{
    ZIP_ACTION_NONE = 0,
    ZIP_ACTION_LAUNCH,
    ZIP_ACTION_BACK

} zip_browser_action_t;

zip_browser_action_t wiiu_zip_browser_update(void);

int wiiu_zip_browser_draw(void);

const zip_entry_t *wiiu_zip_browser_selected(void);

void wiiu_zip_browser_close(void);

#endif
