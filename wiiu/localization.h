#ifndef WIIU_LOCALIZATION_H
#define WIIU_LOCALIZATION_H

typedef enum
{
    LANG_ENGLISH,
    LANG_FRENCH,
    LANG_COUNT
} language_t;

void wiiu_language_set(language_t language);
language_t wiiu_language_get(void);
language_t wiiu_language_detect(void);
const char *wiiu_language_name(language_t language);
const char *wiiu_translate(const char *key);

typedef enum
{
    LANGUAGE_AUTO,
    LANGUAGE_EN,
    LANGUAGE_FR,
    LANGUAGE_MODE_COUNT
} language_mode_t;

void wiiu_language_load(void);
int wiiu_language_save(language_mode_t mode);
language_mode_t wiiu_language_mode(void);

#define TR(key) wiiu_translate(key)

#endif
