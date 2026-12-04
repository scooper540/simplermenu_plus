#include <string>

enum MenuLevel {
    MENU_SECTION,
    MENU_SYSTEM,
    MENU_ROM,
    APP_SETTINGS,
    SYSTEM_SETTINGS,
    ROM_SETTINGS,
    FILTER_SYSTEM_SETTINGS,
    SEARCH_KEYBOARD,
    ADVANCED_MENU,
    ADVANCED_RESULT
};

struct State {
    MenuLevel currentMenuLevel = MENU_SYSTEM;
    MenuLevel previousMenuLevel = MENU_SYSTEM; // where BACK goes from the ROM list
    int currentSectionIndex = 0;
    int currentSystemIndex = 0;
    int currentRomIndex = 0;
    int currentFilterCategory = 0;
    bool launcherCallback = false;
    // List held by the menu, the indexes above are relative to it:
    // "" = all systems, "Favorites", "History" or "CATEGORY:<name>"
    std::string menuSource;
};