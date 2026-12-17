#include "localization.h"
#include <string.h>

typedef struct
{
    const char *key;
    const char *english;
    const char *french;
} translation_t;

static language_t current = LANG_ENGLISH;

static const translation_t dictionary[] =
{
    {"BACK", "Back", "Retour"},
    {"CANCEL", "Cancel", "Annuler"},
    {"CONFIRM", "Confirm", "Confirmer"},
    {"SETTINGS", "Settings", "Paramètres"},
    {"LANGUAGE", "Language", "Langue"},
    {"CONTROLLERS", "Controllers", "Manettes"},
    {"MAPPING", "Button mapping & test", "Commandes et test"},
    {"MAP_TEST", "Live test", "Test en direct"},
    {"MAP_RESET", "Reset this profile", "Réinitialiser ce profil"},
    {"MAP_RESET_Q", "Restore defaults for this controller and Sega pad?", "Restaurer ce profil pour cette manette et ce type Sega ?"},
    {"MAP_YES", "A / 2|Confirm;B / 1|Cancel", "A / 2|Confirmer;B / 1|Annuler"},
    {"MAP_NAV", "↑ ↓|Navigate;← →|Adjust;A / 2|Select;B / 1|Back", "↑ ↓|Naviguer;← →|Régler;A / 2|Choisir;B / 1|Retour"},
    {"MAP_EXIT", "PLUS + MINUS|Hold for 1.2 s to exit", "PLUS + MINUS|Maintenir 1,2 s pour quitter"},
    {"MAP_CANCEL", "A + B|Press together on this controller to cancel", "A + B|Appuyer ensemble sur cette manette pour annuler"},
    {"MAP_CANCEL_REMOTE", "1 + 2|Press together on this remote to cancel", "1 + 2|Appuyer ensemble sur cette Wiimote pour annuler"},
    {"MAP_LIVE", "Green: active    Sega:", "Vert : actif    Sega :"},
    {"MAP_SHARE", "Conflict. Already assigned", "Conflit. Déjà affecté"},
    {"MAP_CONFLICT", "A / 2|Share;MINUS|Transfer;B / 1|Cancel", "A / 2|Partager;MINUS|Transférer;B / 1|Annuler"},
    {"MAP_RELEASE", "Release all controls", "Relâchez les commandes"},
    {"MAP_PRESS", "Press one button or move one axis", "Appuyez sur un bouton ou déplacez un axe"},
    {"MAP_OP", "↑ ↓|Navigate;A / 2|Capture;MINUS|Clear row;B / 1|Back", "↑ ↓|Naviguer;A / 2|Capturer;MINUS|Effacer la ligne;B / 1|Retour"},
    {"MAP_COLORS", "Blue: assigned    / Multiple inputs    ! Shared", "Bleu : affectation    / Entrées multiples    ! Partage"},
    {"MAP_EMPTY", "Unassigned", "Non affectée"},
    {"MAP_ZONE", "Dead zone ±6553", "Zone morte ±6553"},
    {"PLAYER", "Player", "Joueur"},
    {"AUTOMATIC", "Automatic", "Automatique"},
    {"DISABLED", "Disabled", "Désactivé"},
    {"CONNECTED", "Connected", "Connecté"},
    {"DISCONNECTED", "Disconnected", "Déconnecté"},
    {"UNKNOWN", "Unknown", "Inconnu"},
    {"RECENT", "Recent", "Récents"},
    {"CREDITS", "Credits", "Crédits"},
    {"ROM_BROWSER", "ROM Browser", "Navigateur de ROMs"},

    {"PAUSED", "PAUSED", "PAUSE"},
    {"RESUME", "Resume game", "Reprendre le jeu"},
    {"RESTART", "Restart game", "Redémarrer le jeu"},
    {"VIDEO_SETTINGS", "Video settings", "Paramètres vidéo"},
    {"EXIT", "Exit emulator", "Quitter l'émulateur"},
    {"RESTART_TITLE", "RESTART GAME?", "REDÉMARRER LE JEU ?"},
    {"RESTART_WARNING", "Current unsaved progress will be lost.", "La progression non sauvegardée sera perdue."},
    {"RESTART_NOTICE", "SRAM will be saved before restarting.", "La SRAM sera sauvegardée avant le redémarrage."},
    {"RESTART_HELP", "↑ ↓|Navigate;A / 2|Select;B / 1|Cancel", "↑ ↓|Naviguer;A / 2|Choisir;B / 1|Annuler"},
    {"PAUSE_HELP", "↑ ↓|Navigate;A / 2|Select;B / 1|Resume", "↑ ↓|Naviguer;A / 2|Choisir;B / 1|Reprendre"},
    {"ENTRIES", "entries", "entrées"},
    {"ROM_HELP", "↑ ↓|Navigate;A / 2|Open;B / 1|Back;L/R|Page;HOME|Quit", "↑ ↓|Naviguer;A / 2|Ouvrir;B / 1|Retour;L/R|Page;HOME|Quitter"},
    {"ZIP_HELP", "↑ ↓|Navigate;A / 2|Launch;B / 1|Back;L/R|Page;HOME|Quit", "↑ ↓|Naviguer;A / 2|Lancer;B / 1|Retour;L/R|Page;HOME|Quitter"},
    {"QUIT_HELP", "HOME|Quit", "HOME|Quitter"},
    {"ERROR_HELP", "A / B / 1 / 2|Return", "A / B / 1 / 2|Retour"},
    {"APPEARANCE", "Menu appearance", "Apparence du menu"},
    {"APPEARANCE_TITLE", "MENU APPEARANCE", "APPARENCE DU MENU"},
    {"OPACITY", "Menu opacity", "Opacité du menu"},
    {"SELECT_HELP", "↑ ↓|Navigate;A / 2|Select;B / 1|Back;PLUS|Hold to preview", "↑ ↓|Naviguer;A / 2|Choisir;B / 1|Retour;PLUS|Aperçu (tenir)"},
    {"ADJUST_HELP", "↑ ↓|Navigate;← →|Adjust;B / 1|Back;PLUS|Hold to preview", "↑ ↓|Naviguer;← →|Régler;B / 1|Retour;PLUS|Aperçu (tenir)"},
    {"LANG_SAVE_ERROR", "Language save failed", "Enregistrement de la langue impossible"},
    {"NONE", "None", "Aucune"},
    {"CHANNEL", "Channel", "Canal"},
    {"PHYSICAL_CONTROLLERS", "Physical controllers", "Manettes physiques"},
    {"PAD_2B", "2-button pad", "Manette 2 boutons"},
    {"PAD_3B", "3-button pad", "Manette 3 boutons"},
    {"PAD_6B", "6-button pad", "Manette 6 boutons"},
    {"SEGA_DEVICES", "Sega devices", "P\u00e9riph\u00e9riques Sega"},
    {"NOT_AVAILABLE", "Not available", "Indisponible"},
    {"ACTIVE_DEVICES", "Active devices", "Périphériques actifs"},
    {"SPECIAL_DEVICE", "Special device", "Périphérique spécial"},
    {"AIM_SETTINGS", "Calibration / test", "Calibration / test"},
    {"AIM_PEN", "Pen", "Stylet"},
    {"AIM_TARGET", "Touch calibration", "Calibrage tactile"},
    {"AIM_SPEED", "Sensitivity", "Sensibilité"},
    {"AIM_DEAD", "Dead zone", "Zone morte"},
    {"AIM_X", "Invert X", "Inverser X"},
    {"AIM_Y", "Invert Y", "Inverser Y"},
    {"AIM_DX", "X offset (px)", "Décalage X (px)"},
    {"AIM_DY", "Y offset (px)", "Décalage Y (px)"},
    {"AIM_CURSOR", "Crosshair", "Réticule"},
    {"AIM_TOUCH", "GamePad touch", "Tactile GamePad"},
    {"AIM_RESET", "Restore defaults", "Réinitialiser"},
    {"AIM_CONFIRM", "Reset this device on this port?", "Réinitialiser ce périphérique sur ce port ?"},
    {"AIM_ON", "On", "Activé"},
    {"AIM_OFF", "Off", "Désactivé"},
    {"AIM_OFFSCREEN", "Off screen", "Hors écran"},
    {"AIM_TAP", "Tap each yellow target", "Touchez chaque cible jaune"},
    {"AIM_PROFILE", "Controls from the 6B profile", "Commandes du profil 6B"},
    {"AIM_MOUSE", "B left / C right / A middle", "B gauche / C droit / A milieu"},
    {"AIM_BOARD", "A pen / B Do / C menu", "A stylet / B action / C menu"},
    {"AIM_XE", "X D / Y E1 / Z E2 / Mode Select", "X D / Y E1 / Z E2 / Mode Select"},
    {"AIM_PADDLE", "B button 1 / Start pause", "B bouton 1 / Start pause"},
    {"AIM_SPORT", "B 1 / C 2 / Start pause", "B 1 / C 2 / Start pause"},
    {"AIM_MENACER", "A fire / B / C / Start", "A tir / B / C / Start"},
    {"AIM_GUN", "A fire / Start", "A tir / Start"},
    {"AIM_SHOT", "X off screen / touch to fire", "X hors écran / toucher pour tirer"},
    {"AIM_THROTTLE", "RX throttle / ZL A2 / ZR B2", "RX gaz / ZL A2 / ZR B2"},
    {"AIM_STICK", "Left stick / touch on GamePad", "Stick gauche / tactile GamePad"},
    {"CTRL_RESET","Reset all controllers","Réinitialiser toutes les manettes"},
    {"CTRL_RESET_Q","Reset all assignments, profiles and calibration?","Effacer les attributions, profils et calibrages ?"},
    {"CTRL_ERROR","Controller settings save failed","Échec de sauvegarde des manettes"},
    {"CTRL_BACKUP","Controller backup loaded","Copie de secours des manettes chargée"},
    {"CTRL_INVALID","Controller defaults loaded","Manettes rétablies par défaut"},
    {"CTRL_EXPERIMENT","Experimental: analog devices and light guns","Expérimental : analogique et pistolets"},
    {NULL, NULL, NULL}
};

void wiiu_language_set(language_t language)
{
    current = (language >= 0 && language < LANG_COUNT)
        ? language : LANG_ENGLISH;
}

language_t wiiu_language_get(void)
{
    return current;
}

const char *wiiu_language_name(language_t language)
{
    switch (language)
    {
        case LANG_FRENCH: return "Français";
        default: return "English";
    }
}

const char *wiiu_translate(const char *key)
{
    if (!key)
        return "";

    for (int i = 0; dictionary[i].key; i++)
    {
        if (strcmp(dictionary[i].key, key) == 0)
        {
            if (current == LANG_FRENCH &&
                dictionary[i].french)
                return dictionary[i].french;

            return dictionary[i].english;
        }
    }

    return key;
}
