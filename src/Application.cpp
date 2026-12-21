#include <iostream>
#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <set>
#include <boost/filesystem.hpp>
#include <iostream>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string.hpp>
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>

#include "Application.h"
#include "Exception.h"
#include "platform.h"
#include "SectionManager.h"

static void setCpuGovernor(const std::string& governor);

// R1 (next page): same line on the next page, the last item on the last page,
// back to the first item when the last one is already selected
static int nextPageIndex(int index, int itemsPerPage, int count) {
    if (count <= 0)
        return 0;
    if (index >= count - 1)
        return 0;
    return std::min(index + itemsPerPage, count - 1);
}

#define SCREEN_TIMEOUT_MS 60000 // 60s
#define CHARGING_SCREEN_TIMEOUT_MS 10000 // 10s on the charging screen
#define CHARGER_CHECK_INTERVAL_MS 1000 // charger status polling on the charging screen
#define CHARGER_UNPLUGGED_CHECKS 3 // consecutive "unplugged" reads before switching off

#ifdef POWKIDDY
Application::Application() : Application(".", "./.state") {}
#else
Application::Application() : Application("/userdata/system/configs/simplermenu_plus", "/userdata/system/configs/simplermenu_plus/.state") {}
#endif
Application::Application(const std::string& szBasePath, const std::string& szStateFile) 
    : i18n(szBasePath + "/i18n.ini"),
      cfg(szBasePath + "/config.ini", 
          szStateFile),
      theme(cfg.get(Configuration::HOME_PATH), cfg.get(Configuration::THEME_PATH), cfg.get(Configuration::THEME)),
      controlMapping(cfg),
      renderComponent(cfg, theme, favManager),
      appSettings(cfg, i18n, 0, 100, 5),
      systemSettings(cfg, i18n, 0, 100, 5),
      romSettings(cfg, i18n, 0, 100, 5),
      filterSettings(cfg, i18n, 0, 100, 5)
 {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        exit(1);
    }
    const SDL_VideoInfo* vi;
    vi = SDL_GetVideoInfo();
    int width = vi->current_w;
    int height = vi->current_h;
#ifdef _WIN32
    width = cfg.getInt(Configuration::SCREEN_WIDTH);
    height = cfg.getInt(Configuration::SCREEN_HEIGHT);
#endif
    theme.setScreenSize(width, height);
    renderComponent.setScreenSize(width, height);
    isApplicationStarted = false;
    // Observe settings changes
    appSettings.attach(this);
    systemSettings.attach(this);
    romSettings.attach(this);

    // Language observers
    attach(&romSettings);

    // keys added after the first release: give them a default value if missing from config.ini
    cfg.set(Configuration::FOLDER_VIEW, cfg.getOrDefault(Configuration::FOLDER_VIEW, "false"));

    romSettings.initializeSettings();
    systemSettings.initializeSettings();
    appSettings.initializeSettings();
    filterSettings.initializeSettings();

    //initialize display at the begin to be able to display a building rom list during cache generation
    renderComponent.initialize();

#ifndef POWKIDDY
    bool rebuildCache = false;
    try {
        state = cfg.loadState();
        std::cout << "State loaded: " << state.currentMenuLevel << std::endl;
        std::cout << "Folder: " << state.currentSystemIndex << std::endl;
        std::cout << "Rom: " << state.currentRomIndex << std::endl;

        // Restore cache if coming back from a launcher callback
        if (!state.launcherCallback) {
            std::cout << "Regular launch (no callback)" << std::endl;
            rebuildCache = true;
        }

    } catch (const StateNotFoundException& e) {
        std::cout << "State not found, using default values" << std::endl;
        state.currentMenuLevel = MenuLevel::MENU_SYSTEM;
        state.currentSystemIndex = 0;
        state.currentRomIndex = 0;
        state.launcherCallback = false;
        state.currentFilterCategory = 0;

        cfg.saveState(state);

        rebuildCache = true;
    }

    if (rebuildCache) {
        // Initialize/Rebuild the cache - always create a new cache 
        // from disk contents on startup
        std::cout << "Rebuilding cache" << std::endl; 
        loadCache(true);

    } else {
        std::cout << "Loading cache from disk" << std::endl;
        loadCache(false);
        
    }
#else
    try {
        state = cfg.loadState();
        std::cout << "State loaded: " << state.currentMenuLevel << std::endl;
        std::cout << "Folder: " << state.currentSystemIndex << std::endl;
        std::cout << "Rom: " << state.currentRomIndex << std::endl;

    } catch (const StateNotFoundException& e) {
        std::cout << "State not found, using default values" << std::endl;
        state.currentMenuLevel = MenuLevel::MENU_SYSTEM;
        state.currentSystemIndex = 0;
        state.currentSectionIndex = 0;
        state.currentRomIndex = 0;
        state.launcherCallback = false;
        state.currentFilterCategory = 0;
        cfg.saveState(state);
    }
    loadCache(false);

#endif
    if (state.launcherCallback) {
        // If we are coming from a launcher callback, we need to reset the state
        std::cout << "Launcher callback processed" << std::endl;
        state.launcherCallback = false;
        cfg.saveState(state);
        
    }
    favManager.load(
        cfg.get(Configuration::HOME_PATH) + "favorites.json",
        cfg.get(Configuration::HOME_PATH) + "history.json"
    );
    sectionManager.load(cfg.get(Configuration::HOME_PATH) + "sections.json");

    // same list as before the restart (favorites, history, category...)
    loadMenuSource(state.menuSource);
    checkMenuIndexes();

    theme.loadTheme(cfg.get(Configuration::HOME_PATH), cfg.get(Configuration::THEME_PATH), cfg.get(Configuration::THEME));
    
    //load all category
    std::set<std::string> categories;
    categories.insert("All");
    auto consoleDataMap = cache.systemsCacheLoad(cfg.get(Configuration::HOME_PATH) + "systems.json");
    for (const auto& [key, data] : consoleDataMap) { // Structured binding (C++17)
        categories.insert(data.category);
    }
    lstUniqueCategories = std::vector<std::string>(categories.begin(), categories.end());
    filterSettings.iCurrentFilter = state.currentFilterCategory;
    filterSettings.allCategories = lstUniqueCategories;
    // Initialize joystick
#ifndef POWKIDDY
//disable joystick at this time, to be enabled again once SDL1.2 open all joystick when 1 is opened from client app
    if (SDL_Init(SDL_INIT_JOYSTICK) < 0) {
        std::cerr << "Failed to initialize SDL joystick subsystem: " << SDL_GetError() << std::endl;
    }

    if (SDL_NumJoysticks() > 0) {
        joystick = SDL_JoystickOpen(0);
        if (!joystick) {
            std::cerr << "Failed to open joystick: " << SDL_GetError() << std::endl;
            // Handle the error appropriately.
        } else {
            std::cout << "Joystick Name: " << SDL_JoystickName(0) << std::endl;
            std::cout << "Number of Axes: " << SDL_JoystickNumAxes(joystick) << std::endl;
            std::cout << "Number of Buttons: " << SDL_JoystickNumButtons(joystick) << std::endl;
        }
    }
#endif
    
}

void Application::drawCurrentState() {
    if (isChargingScreen) {
        if (!renderComponent.drawFullScreenImage(cfg.getThemePath() + "charging.png"))
            renderComponent.drawMessage(tr("charging", "Charging...") + "\n\n" + tr("chargingHint", "Press START to continue"));
        renderComponent.drawBatteryPercent();
        return; // battery level is drawn over by the main loop
    }
    if (isHelpDisplayed) {
        renderComponent.drawHelp();
        return;
    }
    if (state.currentMenuLevel == SEARCH_KEYBOARD) {
        drawSearchKeyboard();
        return;
    }
    if (state.currentMenuLevel == ADVANCED_MENU || state.currentMenuLevel == ADVANCED_RESULT) {
        drawAdvanced();
        return;
    }
    std::stringstream ss;
    switch (state.currentMenuLevel) {
        case MENU_SECTION:
        {
            renderComponent.drawSectionGrid(sectionManager.getSections(), state.currentSectionIndex);
            break;
        }
        case MENU_SYSTEM:
        {
            //check if theme is grid or standard
            if(!theme.getBoolValue(Configuration::THEME_GRID))
            {
                std::string systemName = menu.getSystems()[state.currentSystemIndex].getTitle();
                std::string systemPath = "";
                int numberOfRoms = menu.getSystems()[state.currentSystemIndex].getRoms().size();
                renderComponent.drawSystem(systemName, systemPath, numberOfRoms);
            }
            else
            {
                if(state.currentSystemIndex < menu.getSystems().size())
                {
                    int numberOfRoms = menu.getSystems()[state.currentSystemIndex].getRoms().size();
                    renderComponent.drawSystemGrid(menu.getSystems(), state.currentSystemIndex, numberOfRoms);
                }
            }
            break;
        }
        case MENU_ROM:
        {
            std::vector<std::pair<std::string, std::string>> romData;
            if (isFolderViewActive()) {
                syncFolderView();
                const System& system = menu.getSystems()[state.currentSystemIndex];
                const auto& roms = system.getRoms();
                // system root folder = rom path without its "folder/file" title
                std::string root;
                if (!roms.empty() && roms[0].getPath().size() >= roms[0].getTitle().size())
                    root = roms[0].getPath().substr(0, roms[0].getPath().size() - roms[0].getTitle().size());
                std::string prefix = currentFolder.empty() ? "" : currentFolder + "/";
                for (const FolderEntry& e : folderEntries) {
                    if (e.isFolder)
                        // ".folder" is removed by getAlias (stem), the fake path lets loadThumbnail
                        // find an image named like the folder
                        romData.push_back({"[" + e.name + "].folder", root + prefix + e.name + "/" + e.name});
                    else
                        romData.push_back({e.name, roms[e.romIndex].getPath()});
                }
                std::string title = system.getTitle() + (currentFolder.empty() ? "" : " / " + currentFolder);
                renderComponent.drawRomList(title, romData, folderIndex);
                break;
            }
            for (const Rom& rom : menu.getSystems()[state.currentSystemIndex].getRoms()) {
                romData.push_back({rom.getTitle(), rom.getPath()});
            }
            if(state.currentRomIndex < 0) state.currentRomIndex = 0;
            if(state.currentRomIndex >= menu.getSystems()[state.currentSystemIndex].getRoms().size() - 1) state.currentRomIndex = menu.getSystems()[state.currentSystemIndex].getRoms().size() - 1;
            renderComponent.drawRomList(menu.getSystems()[state.currentSystemIndex].getTitle(), romData, state.currentRomIndex);
            break;
        }
        case APP_SETTINGS:
        {
            renderComponent.drawSettingsMenu(i18n.get("appSettings"), appSettings.getAppSettings(), currentSettingsIndex);
            break;
        }
        case SYSTEM_SETTINGS:
        {
            // Order must match SystemSettings::SystemSettingLine
            const std::string& sys = systemSettings.currentSystem;
            std::vector<Settings::I18nSetting> systemData;
            systemData.push_back({tr("coreSelection", "Core Selection"), systemSettings.getDefaultCore(sys, cache)});
            for (const RomSettings::ListOption* opt : RomSettings::listOptions())
                systemData.push_back({tr(opt->i18nKey, opt->i18nKey),
                    RomSettings::getOptionValueLabel(*opt, RomSettings::getSystemOptionValue(cache, cfg, *opt, sys))});
            renderComponent.drawSettingsMenu(tr("systemSettings", "Folder Settings") + " - " + sys, systemData, currentSystemSettingsIndex);
            break;
        }
        case ROM_SETTINGS:
        {
            std::vector<Settings::I18nSetting> romData;
            // Order must match RomSettings::RomSettingLine
            romData.push_back({i18n.get("coreOverride"), romSettings.getDefaultCore(cache)}); //get selected core for this rom
            romData.push_back({i18n.get("autorun"), romSettings.isAutorun() ? "ON" : "OFF"});
            for (const RomSettings::ListOption* opt : RomSettings::listOptions())
                romData.push_back({tr(opt->i18nKey, opt->i18nKey), romSettings.getOptionLabel(cache, *opt)});
            renderComponent.drawSettingsMenu(i18n.get("romSettings"), romData, currentRomSettingsIndex);
            break;
        }
         case FILTER_SYSTEM_SETTINGS:
        {
            std::vector<Settings::I18nSetting> filterData;
            Settings::I18nSetting setting;
            setting.title = i18n.get("filterCategory");
            setting.value = lstUniqueCategories.at(currentCategory);
            filterData.push_back(setting);
            renderComponent.drawSettingsMenu(i18n.get("filterSetting"), filterData, currentCategory);
            break;
        }
    }
}

void Application::handleCommand(ControlMap cmd) {
    // Charging screen: only START leaves it
    if (isChargingScreen) {
        if (cmd == CMD_SYS_SETTINGS)
            exitChargingScreen();
        return;
    }
    // While the help image is displayed, only START (CMD_SYS_SETTINGS) closes it
    if (isHelpDisplayed) {
        if (cmd == CMD_SYS_SETTINGS) {
            isHelpDisplayed = false;
            isButtonHeld = false; // avoid key repeat right after closing
            renderComponent.freeFullScreenImage();
        }
        return;
    }
    if (state.currentMenuLevel == SEARCH_KEYBOARD) {
        handleSearchKeyboard(cmd);
        return;
    }
    if (state.currentMenuLevel == ADVANCED_MENU || state.currentMenuLevel == ADVANCED_RESULT) {
        handleAdvanced(cmd);
        return;
    }
    if (cmd == CMD_SEARCH) {
        if (state.currentMenuLevel == MENU_SECTION || state.currentMenuLevel == MENU_SYSTEM) {
            openSearch(true);   // all systems
            return;
        }
        if (state.currentMenuLevel == MENU_ROM) {
            openSearch(false);  // current system only (or refine the current search)
            return;
        }
    }
    // Leaving the search results: restore the menu as it was before the search
    if (inSearchResults && state.currentMenuLevel == MENU_ROM && cmd == CMD_BACK) {
        closeSearch();
        return;
    }
    if (state.currentMenuLevel == MENU_ROM && isFolderViewActive() && handleFolderView(cmd)) {
        cfg.saveState(state);
        return;
    }
    switch (state.currentMenuLevel) {
        case MenuLevel::MENU_SECTION:
        {
             if (cmd == CMD_ENTER) { // KEY_A/ENTER
                auto act = sectionManager.parseAction(sectionManager.getSections().at(state.currentSectionIndex).action);
                switch(act.type)
                {
                    case SectionActionType::SETTINGS:
                    cmd = CMD_SYS_SETTINGS;
                    break;
                    case SectionActionType::ROMLIST:
                    {
                        //virtual systems favorites and history
                        loadMenuSource(act.param);
                        int iSystemIndex = menu.getSystemIndexByName(act.param);
                        if(iSystemIndex == -1) break;
                        state.currentMenuLevel = MenuLevel::MENU_ROM;
                        state.previousMenuLevel = MenuLevel::MENU_SECTION;
                        state.currentSystemIndex = iSystemIndex;
                        state.currentRomIndex = 0;
                        break;
                    }
                    case SectionActionType::SYSTEMS:
                        loadMenuSource(act.param.empty() ? "" : "CATEGORY:" + act.param);
                        state.currentSystemIndex = 0;
                        state.currentMenuLevel = MenuLevel::MENU_SYSTEM;
                        state.previousMenuLevel = MenuLevel::MENU_SECTION;
                        state.currentRomIndex = 0;
                    break;
                    case SectionActionType::UNKNOWN:
                    default:
                    break;
                    
                }
                renderComponent.resetValues();
            } 
             if(cmd==CMD_LEFT)
            {
                if (state.currentSectionIndex > 0) state.currentSectionIndex--;
                else state.currentSectionIndex = sectionManager.getSections().size() - 1;
            }
            if(cmd==CMD_UP)
            { 
                int col = theme.getIntValue(Configuration::SECTION_GRID_COL_COUNT);
                int nbSections = sectionManager.getSections().size();
                if(state.currentSectionIndex == 0) ////first one-> then we go back to end  of list, else select first item
                {
                    int currentCol = state.currentSectionIndex;
                    state.currentSectionIndex = ((nbSections - 1) / col) * col + currentCol;
                }
                else if (state.currentSectionIndex - col >= 0)
                {
                    state.currentSectionIndex -= col;
                }
                else 
                {
                     state.currentSectionIndex = 0;
                }
            }
            if(cmd==CMD_RIGHT)
            {
                state.currentSectionIndex = (state.currentSectionIndex + 1) % sectionManager.getSections().size();
            }
            if(cmd==CMD_DOWN)      
            {
                int col = theme.getIntValue(Configuration::SECTION_GRID_COL_COUNT);
                int nbSections = sectionManager.getSections().size();
                if(state.currentSectionIndex == nbSections-1) ////last one-> then we go back to begin of list, else select last item
                {
                    int currentCol = state.currentSectionIndex % col;
                    state.currentSectionIndex = currentCol;
                }
                else if (state.currentSectionIndex + col < nbSections)
                {
                    state.currentSectionIndex += col;
                }
                else 
                {
                     state.currentSectionIndex = nbSections-1;
                }
            }
            // keep the selected section / opened list if the menu restarts
            cfg.saveState(state);
            break;
        }
        case MenuLevel::MENU_SYSTEM:
            if(cmd == CMD_BACK) // go to section
            {
                state.currentMenuLevel = MenuLevel::MENU_SECTION;
                state.previousMenuLevel = MenuLevel::MENU_SYSTEM;
                state.currentRomIndex = 0;
                renderComponent.resetValues();
            }
            if (cmd == CMD_ENTER) { // KEY_A/ENTER
                state.currentMenuLevel = MenuLevel::MENU_ROM;
                state.previousMenuLevel = MenuLevel::MENU_SYSTEM;
                state.currentRomIndex = 0;
                openFolderRoot();
                renderComponent.resetValues();
            } else if (cmd == CMD_UP || cmd == CMD_LEFT) { // UP
                //check if theme is grid or standard
                if(!theme.getBoolValue(Configuration::THEME_GRID))
                {
                    if (state.currentSystemIndex > 0) state.currentSystemIndex--;
                    else state.currentSystemIndex = menu.getSystems().size() - 1;
                }
                else
                {
                    if(cmd==CMD_LEFT)
                    {
                        if (state.currentSystemIndex > 0) state.currentSystemIndex--;
                        else state.currentSystemIndex = menu.getSystems().size() - 1;
                    }
                    else //up
                    {
                        int col = theme.getIntValue(Configuration::THEME_GRID_COL_COUNT);
                        int nbSystems = menu.getSystems().size();
                        if(state.currentSystemIndex == 0) ////first one-> then we go back to end  of list, else select first item
                        {
                            int currentCol = state.currentSystemIndex;
                            state.currentSystemIndex = ((nbSystems - 1) / col) * col + currentCol;
                        }
                        else if (state.currentSystemIndex - col >= 0)
                        {
                            state.currentSystemIndex -= col;
                        }
                        else 
                        {
                            state.currentSystemIndex = 0;
                        }
                    }
                }
            } else if (cmd == CMD_DOWN || cmd == CMD_RIGHT) 
            { // DOWN
                //check if theme is grid or standard
                if(!theme.getBoolValue(Configuration::THEME_GRID))
                {
                    state.currentSystemIndex = (state.currentSystemIndex + 1) % menu.getSystems().size();
                }
                else
                {
                    if(cmd==CMD_RIGHT)
                    {
                        state.currentSystemIndex = (state.currentSystemIndex + 1) % menu.getSystems().size();
                    }
                    else //down
                    { 
                        int col = theme.getIntValue(Configuration::THEME_GRID_COL_COUNT);
                        int nbSystems = menu.getSystems().size();
                        if(state.currentSystemIndex == nbSystems-1) ////last one-> then we go back to begin of list, else select last item
                        {
                            int currentCol = state.currentSystemIndex % col;
                            state.currentSystemIndex = currentCol;
                        }
                        else if (state.currentSystemIndex + col < nbSystems)
                        {
                            state.currentSystemIndex += col;
                        }
                        else 
                        {
                            state.currentSystemIndex = nbSystems-1;
                        }
                    }
                }
            } 
            else if (cmd == CMD_ROM_SETTINGS) 
            {
                if (!menu.getSystems()[state.currentSystemIndex].isVirtual())
                {
                    state.currentMenuLevel = MenuLevel::SYSTEM_SETTINGS;
                    currentSystemSettingsIndex = 0;
                    renderComponent.resetValues();
                    systemSettings.currentSystem = menu.getSystems()[state.currentSystemIndex].getTitle();
                    systemSettings.applyCurrentKey();
                    systemSettings.getCores(systemSettings.currentSystem, cache);
                }
            }
            else if (cmd == CMD_TOGGLE_FAVORITE) { //populate menu by category
                state.currentMenuLevel = MenuLevel::FILTER_SYSTEM_SETTINGS;
                renderComponent.resetValues();
                filterSettings.iCurrentFilter = currentCategory;
                filterSettings.allCategories = lstUniqueCategories;
            }
            // Save state after navigating, but not when entering the ROM settings
            if (cmd != CMD_ROM_SETTINGS) {
                cfg.saveState(state);
            }

            break;
        case MenuLevel::MENU_ROM:
            if (cmd == CMD_BACK) { // ESC
                state.currentMenuLevel = state.previousMenuLevel;
                renderComponent.resetValues();
            } else if (cmd == CMD_UP) { // UP
                const System& system = menu.getSystems()[state.currentSystemIndex];
                if (state.currentRomIndex > 0) state.currentRomIndex--;
                else state.currentRomIndex = system.getRoms().size() - 1;
            } else if (cmd == CMD_DOWN) { // DOWN
                const System& system = menu.getSystems()[state.currentSystemIndex];
                state.currentRomIndex = (state.currentRomIndex + 1) % system.getRoms().size();
            }
            else if (cmd == CMD_PREV_PAGE) { // PREV PAGE
                const System& system = menu.getSystems()[state.currentSystemIndex];
                int items = theme.getIntValue(Configuration::ITEMS);
                if (state.currentRomIndex >= items)
                    state.currentRomIndex -= items;
                else
                    state.currentRomIndex = 0;
            } else if (cmd == CMD_NEXT_PAGE) { // DOWN
                const System& system = menu.getSystems()[state.currentSystemIndex];
                state.currentRomIndex = nextPageIndex(state.currentRomIndex, theme.getIntValue(Configuration::ITEMS), system.getRoms().size());
            } else if (cmd == CMD_ENTER && inSearchResults) {
                // Launch from the search results: save the position from before the search,
                // so we come back there when leaving the game
                Rom rom = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex];
                state = savedState;
                launchRom(rom.getOriginalSystem(), rom.getTitle(), rom.getPath());
            } else if (cmd == CMD_ENTER) { // ENTER
                std::cout << "execute rom" << std::endl;
                launchRom();
                renderComponent.resetValues();
            } else if (cmd == CMD_ROM_SETTINGS) {
                state.currentMenuLevel = MenuLevel::ROM_SETTINGS;
                renderComponent.resetValues();
                const Rom& rom = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex];
                romSettings.currentRom    = rom.getTitle();
                romSettings.currentPath   = rom.getPath();
                romSettings.currentSystem = rom.getOriginalSystem().empty() ? menu.getSystems()[state.currentSystemIndex].getTitle() : rom.getOriginalSystem();
                romSettings.applyCurrentKey();
                romSettings.getCores(romSettings.currentSystem, cache);
            } else if (cmd == CMD_TOGGLE_FAVORITE && inSearchResults) {
                // keep the results list, don't rebuild the menu
                const Rom& rom = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex];
                favManager.toggleFavorite(rom.getOriginalSystem(), rom.getTitle(), rom.getPath());
            } else if (cmd == CMD_TOGGLE_FAVORITE) {
                int currentRomIndex = state.currentRomIndex;
                const Rom& rom = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex];
                const std::string sysName = menu.getSystems()[state.currentSystemIndex].getTitle();
                // from the favorites/history, keep the real system of the ROM
                favManager.toggleFavorite(rom.getOriginalSystem().empty() ? sysName : rom.getOriginalSystem(),
                                          rom.getTitle(), rom.getPath());
                //redo menu generation, with the same list
                loadMenuSource(state.menuSource);
                state.currentRomIndex = currentRomIndex;
                state.currentSystemIndex = menu.getSystemIndexByName(sysName);
                checkMenuIndexes(); // the last favorite may have been removed
                folderEntriesDirty = true;
                //renderComponent.resetValues();
            }

            // Save state after navigating, but not when entering the ROM settings
            // When launching a rom we should never get back here in any case
            // Never save the search results position: it doesn't exist after a restart
            if (cmd != CMD_ROM_SETTINGS && !inSearchResults) {
                cfg.saveState(state);
            }

            break;
        case APP_SETTINGS:
            if (cmd == CMD_BACK) { // ESC
                state = cfg.loadState();
                checkMenuIndexes(); // the caches may have been updated
                renderComponent.resetValues();
            } else if (cmd == CMD_UP) { // UP
                if (currentSettingsIndex > 0) currentSettingsIndex--;
                else currentSettingsIndex = appSettings.getEnabledKeys().size() - 1;
                std::cout << "currentSettingsIndex: " << currentSettingsIndex << std::endl;
            } else if (cmd == CMD_DOWN) { // DOWN
                currentSettingsIndex = (currentSettingsIndex + 1) % (appSettings.getEnabledKeys().size());
                std::cout << "currentSettingsIndex: " << currentSettingsIndex << std::endl;
            }
            break;
        case SYSTEM_SETTINGS:
            if (cmd == CMD_BACK) { // ESC
                state.currentMenuLevel = MenuLevel::MENU_SYSTEM;
                renderComponent.resetValues();
            } else if (cmd == CMD_UP) { // UP
                currentSystemSettingsIndex = (currentSystemSettingsIndex + SystemSettings::SYS_LINE_COUNT - 1) % SystemSettings::SYS_LINE_COUNT;
            } else if (cmd == CMD_DOWN) { // DOWN
                currentSystemSettingsIndex = (currentSystemSettingsIndex + 1) % SystemSettings::SYS_LINE_COUNT;
            }
            break;
        case FILTER_SYSTEM_SETTINGS:
            if (cmd == CMD_BACK) { // ESC
                if(currentCategory == 0) //all -> no filter
                    loadMenuSource("");
                else
                    loadMenuSource("CATEGORY:" + lstUniqueCategories.at(currentCategory));
                state.currentSystemIndex = 0;
                state.currentMenuLevel = MenuLevel::MENU_SYSTEM;
                state.previousMenuLevel = MenuLevel::MENU_SECTION;
                state.currentRomIndex = 0;
                renderComponent.resetValues();
            } 
            break;
        case ROM_SETTINGS:
            if (cmd == CMD_BACK) { // ESC
                // Flush pending core override to disk now
                if (hasPendingCoreOverride && !pendingCoreOverridePath.empty())
                {
                    cache.menuCacheUpdateItem(
                        cfg.get(Configuration::HOME_PATH) + "/" + cfg.get(Configuration::GLOBAL_CACHE),
                        pendingCoreOverridePath, pendingCoreOverrideValue);
                    hasPendingCoreOverride = false;
                    pendingCoreOverridePath.clear();
                    pendingCoreOverrideValue.clear();
                }
                state.currentMenuLevel = MenuLevel::MENU_ROM;
                renderComponent.resetValues();
            } else if (cmd == CMD_UP) { // UP
                if (currentRomSettingsIndex > 0) currentRomSettingsIndex--;
                else currentRomSettingsIndex = RomSettings::LINE_COUNT - 1;
            } else if (cmd == CMD_DOWN) { // DOWN
                currentRomSettingsIndex = (currentRomSettingsIndex + 1) % RomSettings::LINE_COUNT;
            } 
            break;
    }

    if (cmd == CMD_SYS_SETTINGS) {
        if(state.currentMenuLevel != MenuLevel::APP_SETTINGS) {
            cfg.saveState(state);
        }
        state.currentMenuLevel = MenuLevel::APP_SETTINGS;
        renderComponent.resetValues();
    }

    if(state.currentMenuLevel == MenuLevel::APP_SETTINGS) {
        if (cmd == CMD_UP) {
            appSettings.navigateUp();
        } else if (cmd == CMD_DOWN) {
            appSettings.navigateDown();
        } else if (cmd == CMD_LEFT) {
            appSettings.navigateLeft();
        } else if (cmd == CMD_RIGHT) {
            appSettings.navigateRight();
        } else if (cmd == CMD_ENTER) {
            appSettings.navigateEnter();
        }

        std::string currentKey = appSettings.getCurrentKey();
        std::string currentValue = appSettings.getCurrentValue();

    }

    if(state.currentMenuLevel == SYSTEM_SETTINGS && (cmd == CMD_LEFT || cmd == CMD_RIGHT)) {
        bool right = (cmd == CMD_RIGHT);
        if (currentSystemSettingsIndex == SystemSettings::SYS_LINE_CORE) {
            if (right) systemSettings.navigateRight();
            else       systemSettings.navigateLeft();
        } else {
            // scaling / filtering / CPU governor of the system, saved in systems.json
            const RomSettings::ListOption* opt =
                RomSettings::listOptions()[currentSystemSettingsIndex - SystemSettings::SYS_LINE_SCALING];
            const std::string& sys = systemSettings.currentSystem;
            std::string id = RomSettings::getSystemOptionValue(cache, cfg, *opt, sys);
            int n = opt->values.size();
            int idx = 0;
            for (int i = 0; i < n; i++)
                if (opt->values[i].first == id) idx = i;
            idx = (idx + (right ? 1 : n - 1)) % n;
            cache.systemCacheUpdateField(cfg.get(Configuration::HOME_PATH) + "systems.json",
                                         sys, opt->systemField, opt->values[idx].first);
        }
    }

    if(state.currentMenuLevel == ROM_SETTINGS) {
        bool left  = (cmd == CMD_LEFT);
        bool right = (cmd == CMD_RIGHT);
        switch (currentRomSettingsIndex) {
            case RomSettings::LINE_CORE:
                if (left)  romSettings.navigateLeft();
                if (right) romSettings.navigateRight();
                break;
            case RomSettings::LINE_AUTORUN:
                if (left || right || cmd == CMD_ENTER) romSettings.toggleAutorun();
                break;
            case RomSettings::LINE_SCALING:
            case RomSettings::LINE_FILTER:
            case RomSettings::LINE_GOVERNOR:
                // same order as RomSettings::listOptions()
                if (left || right)
                    romSettings.updateOption(*RomSettings::listOptions()[currentRomSettingsIndex - RomSettings::LINE_SCALING], right);
                break;
        }

    }
    if(state.currentMenuLevel == FILTER_SYSTEM_SETTINGS) {
        if (cmd == CMD_LEFT) {
            filterSettings.navigateLeft();
        } else if (cmd == CMD_RIGHT) {
            filterSettings.navigateRight();
        } else if (cmd == CMD_ENTER) {
            filterSettings.navigateEnter();
        }
        currentCategory = filterSettings.iCurrentFilter;
    }
       
}

bool Application::isInteger(const std::string &s) {
    return !s.empty() && std::find_if(s.begin(), s.end(), [](unsigned char c) { return !std::isdigit(c); }) == s.end();
}

void Application::run() {
    isApplicationStarted = true;
    // Charger plugged at boot: charging screen first, autorun is done when leaving it
    // menu governor, also restores it after a game that used another one
    setCpuGovernor("interactive");
    if (!checkChargingScreen())  // powersave while the charging screen is displayed
        checkAutorun();
    bool isRunning = true;
    SDL_Event event;

    int fps = 0;
    int frameCount = 0;
    Uint32 fpsTimer = 0;

    Uint32 frameStart = SDL_GetTicks();
    int screenRefresh = cfg.getInt(Configuration::SCREEN_REFRESH);
    Uint32 frameDelay = 1000 / screenRefresh;
    Uint32 now = SDL_GetTicks();
    lastInputTime = SDL_GetTicks();
    bool screenOff = false;

    Uint32 elapsed = now - frameStart;
    // The screen is only redrawn after a key, for the animations (ROM title scroll)
    // and once per second (battery...), not at each frame: much less CPU when idle
    bool needRedraw = true;
    Uint32 lastDrawTime = 0;
    const Uint32 IDLE_REDRAW_MS = 1000;
    while (isRunning) {
        screenRefresh = cfg.getInt(Configuration::SCREEN_REFRESH);
        frameDelay = 1000 / screenRefresh;
        
        now = SDL_GetTicks();
        elapsed = now - frameStart;
        if (elapsed < frameDelay) {
            SDL_Delay(frameDelay - elapsed);  // ← libère le CPU au lieu de busy-wait
            continue;
        }
/*
        frameStart = SDL_GetTicks();
        // Wait if last frame was drawn too fast
        if (SDL_GetTicks() - frameStart < frameDelay) {
            continue;
        }

        // // Fine tune FPS
        if (frameCount == screenRefresh && ((SDL_GetTicks() - fpsTimer) < 1000)) {
            continue;
        }
*/
        frameStart = SDL_GetTicks();

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_QUIT:
                    isRunning = false;
                    break;
                case SDL_KEYDOWN:
                case SDL_JOYAXISMOTION:
                case SDL_JOYBUTTONDOWN:
                case SDL_JOYHATMOTION:
                    needRedraw = true;
                    if (screenOff) 
                    {
                        std::ofstream(SYS_BACKLIGHT_POWER) << "0";
                        screenOff = false;
                        if (isChargingScreen) {
                            // on the charging screen the key only wakes the screen up
                            lastInputTime = SDL_GetTicks();
                            break;
                        }
                    }
                    lastInputTime = SDL_GetTicks();
                    isButtonHeld = true;
                    lastHeldEvent = event;
                    repeatStartTime = SDL_GetTicks() + 500;
                    repeatInterval = 100;
                    handleCommand(controlMapping.convertCommand(event));
                    break;
                case SDL_JOYBUTTONUP:
                case SDL_KEYUP:
                    isButtonHeld = false;
                    break;
            }
        }

        if (isButtonHeld && SDL_GetTicks() > repeatStartTime) {
            needRedraw = true;
            handleCommand(controlMapping.convertCommand(lastHeldEvent));
            repeatStartTime = SDL_GetTicks() + repeatInterval;
        }

        // Handle FPS information
        if (SDL_GetTicks() - fpsTimer >= 1000) {
            fps = frameCount;
            frameCount = 0;
            fpsTimer = SDL_GetTicks();
        }
        // also done when the screen is off, so before the "continue" below
        if (isChargingScreen)
            checkChargerUnplugged();
        Uint32 screenTimeout = isChargingScreen ? CHARGING_SCREEN_TIMEOUT_MS : SCREEN_TIMEOUT_MS;
        if (!screenOff && SDL_GetTicks() - lastInputTime > screenTimeout) 
        {
            std::ofstream(SYS_BACKLIGHT_POWER) << "1";
            screenOff = true;
        }
        if (screenOff) {
            // nothing to display: don't draw, just poll the buttons a few times per second
            SDL_Delay(200);
            needRedraw = true; // redraw when the screen comes back
            continue;
        }
        now = SDL_GetTicks();
        Uint32 animationTime = renderComponent.redrawTime();
        if (!needRedraw && now - lastDrawTime < IDLE_REDRAW_MS
                && (animationTime == 0 || now < animationTime))
            continue;
        needRedraw = false;
        lastDrawTime = now;
        renderComponent.clearRedrawTime(); // set again by the animations being drawn
        drawCurrentState();

        //renderComponent.printFPS(fps);
        renderComponent.printBattery();
        renderComponent.update();

        frameCount++;
    }
}

void Application::print_list() {
    for (const auto& system : menu.getSystems()) {
        std::cout << "  System: " << system.getTitle() << std::endl;
        for (const auto& rom : system.getRoms()) {
            std::cout << "  System: " << system.getTitle() <<  " -> Rom: " << rom.getTitle() << std::endl;
        }
    }
}

/////////////////
// Advanced window: list of scripts from advanced.json, output displayed on screen

void Application::openAdvanced() {
    // reloaded each time: the file can be edited without restarting
    scriptManager.load(cfg.get(Configuration::HOME_PATH) + "advanced.json");
    if (advancedIndex >= (int)scriptManager.getScripts().size())
        advancedIndex = 0;
    state.currentMenuLevel = ADVANCED_MENU;
    isButtonHeld = false;
    renderComponent.resetValues();
}

void Application::runAdvancedScript() {
    const auto& scripts = scriptManager.getScripts();
    if (advancedIndex < 0 || advancedIndex >= (int)scripts.size())
        return;
    const ScriptItem& script = scripts[advancedIndex];

    // the command is blocking: show a message while it runs
    renderComponent.drawMessage(tr("advancedRunning", "Running") + " " + script.name + " ...");
    renderComponent.update();

    ScriptResult result = ScriptManager::run(script.command);
    if (result.lines.empty())
        result.lines.push_back(tr("advancedNoOutput", "(no output)"));
    if (result.exitCode != 0) {
        result.lines.push_back("");
        result.lines.push_back(tr("advancedExitCode", "Exit code") + ": " + std::to_string(result.exitCode));
    }
    advancedLines = renderComponent.wrapTextLines(result.lines);
    advancedTitle = script.name;
    advancedScroll = 0;
    state.currentMenuLevel = ADVANCED_RESULT;

    // ignore the keys pressed while the script was running
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {}
    isButtonHeld = false;
    lastInputTime = SDL_GetTicks(); // don't turn the screen off right after a long script
    renderComponent.resetValues();
}

void Application::handleAdvanced(ControlMap cmd) {
    if (state.currentMenuLevel == ADVANCED_MENU) {
        int n = scriptManager.getScripts().size();
        switch (cmd) {
            case CMD_UP:    if (n) advancedIndex = (advancedIndex + n - 1) % n; break;
            case CMD_DOWN:  if (n) advancedIndex = (advancedIndex + 1) % n; break;
            case CMD_ENTER: runAdvancedScript(); break;
            case CMD_BACK:
            case CMD_SYS_SETTINGS:
                state.currentMenuLevel = APP_SETTINGS;
                isButtonHeld = false;
                renderComponent.resetValues();
                break;
            default: break;
        }
        return;
    }

    // ADVANCED_RESULT
    int maxScroll = std::max(0, (int)advancedLines.size() - advancedVisibleLines);
    int page = std::max(1, advancedVisibleLines - 1);
    switch (cmd) {
        case CMD_UP:        advancedScroll--; break;
        case CMD_DOWN:      advancedScroll++; break;
        case CMD_LEFT:
        case CMD_PREV_PAGE: advancedScroll -= page; break;
        case CMD_RIGHT:
        case CMD_NEXT_PAGE: advancedScroll += page; break;
        case CMD_ENTER:     runAdvancedScript(); return; // refresh
        case CMD_BACK:
            state.currentMenuLevel = ADVANCED_MENU;
            isButtonHeld = false;
            renderComponent.resetValues();
            break;
        case CMD_SYS_SETTINGS:
            state.currentMenuLevel = APP_SETTINGS;
            isButtonHeld = false;
            renderComponent.resetValues();
            break;
        default: break;
    }
    advancedScroll = std::max(0, std::min(advancedScroll, maxScroll));
}

void Application::drawAdvanced() {
    if (state.currentMenuLevel == ADVANCED_MENU) {
        std::vector<Settings::I18nSetting> items;
        for (const ScriptItem& s : scriptManager.getScripts())
            items.push_back({s.name, s.description});
        if (items.empty())
            items.push_back({tr("advancedNoScript", "No script found"), "advanced.json"});
        renderComponent.drawSettingsMenu(tr("advanced", "Advanced"), items, advancedIndex);
        return;
    }
    std::string footer = tr("advancedHint", "A: Refresh  B: Back  UP/DOWN L1/R1: Scroll");
    advancedVisibleLines = renderComponent.drawTextScreen(advancedTitle, advancedLines, advancedScroll, footer);
}

/////////////////
// Folder view

bool Application::isFolderViewActive() {
    if (inSearchResults)
        return false;
    if (cfg.getOrDefault(Configuration::FOLDER_VIEW, "false") != "true")
        return false;
    if (state.currentSystemIndex < 0 || state.currentSystemIndex >= (int)menu.getSystems().size())
        return false;
    return !menu.getSystems()[state.currentSystemIndex].isVirtual();
}

// (Re)build the entries when the system changed or the content changed
void Application::syncFolderView() {
    if (folderSystemIndex != state.currentSystemIndex)
        openFolderAtRom(state.currentRomIndex); // e.g. coming back from a game: reopen its folder
    else if (folderEntriesDirty)
        buildFolderEntries();
}

void Application::buildFolderEntries() {
    folderEntries.clear();
    folderEntriesDirty = false;
    const auto& roms = menu.getSystems()[state.currentSystemIndex].getRoms();
    std::string prefix = currentFolder.empty() ? "" : currentFolder + "/";

    std::set<std::string> folders;
    std::vector<FolderEntry> files;
    for (int i = 0; i < (int)roms.size(); i++) {
        const std::string& title = roms[i].getTitle();
        if (title.compare(0, prefix.size(), prefix) != 0)
            continue;
        std::string rest = title.substr(prefix.size());
        size_t pos = rest.find('/');
        if (pos == std::string::npos)
            files.push_back({false, rest, i});
        else
            folders.insert(rest.substr(0, pos));
    }
    // folders first (sorted), then the ROMs in the list order
    for (const auto& f : folders)
        folderEntries.push_back({true, f, -1});
    folderEntries.insert(folderEntries.end(), files.begin(), files.end());

    if (folderEntries.empty() && !currentFolder.empty()) {
        // folder doesn't exist anymore
        currentFolder.clear();
        buildFolderEntries();
        return;
    }
    if (folderIndex >= (int)folderEntries.size())
        folderIndex = folderEntries.empty() ? 0 : folderEntries.size() - 1;
    if (folderIndex < 0)
        folderIndex = 0;
    if (!folderEntries.empty() && !folderEntries[folderIndex].isFolder)
        state.currentRomIndex = folderEntries[folderIndex].romIndex;
}

void Application::openFolderAtRom(int romIndex) {
    folderSystemIndex = state.currentSystemIndex;
    const auto& roms = menu.getSystems()[state.currentSystemIndex].getRoms();
    currentFolder.clear();
    if (romIndex >= 0 && romIndex < (int)roms.size()) {
        const std::string& title = roms[romIndex].getTitle();
        size_t pos = title.rfind('/');
        if (pos != std::string::npos)
            currentFolder = title.substr(0, pos);
    }
    folderIndex = 0;
    buildFolderEntries();
    for (int i = 0; i < (int)folderEntries.size(); i++)
        if (folderEntries[i].romIndex == romIndex) {
            folderIndex = i;
            break;
        }
}

void Application::openFolderRoot() {
    folderSystemIndex = state.currentSystemIndex;
    currentFolder.clear();
    folderIndex = 0;
    folderEntriesDirty = true;
}

// Commands of the ROM list in folder view. Returns true if the command was handled,
// false to let the normal ROM list handle it (the selected ROM is in state.currentRomIndex)
bool Application::handleFolderView(ControlMap cmd) {
    syncFolderView();
    int n = folderEntries.size();
    if (n == 0)
        // empty system: block the ROM actions, let BACK / START... work
        return cmd == CMD_ENTER || cmd == CMD_ROM_SETTINGS || cmd == CMD_TOGGLE_FAVORITE;
    int items = theme.getIntValue(Configuration::ITEMS);
    bool onFolder = folderEntries[folderIndex].isFolder;

    switch (cmd) {
        case CMD_UP:        folderIndex = (folderIndex + n - 1) % n; break;
        case CMD_DOWN:      folderIndex = (folderIndex + 1) % n; break;
        case CMD_PREV_PAGE: folderIndex = std::max(0, folderIndex - items); break;
        case CMD_NEXT_PAGE: folderIndex = nextPageIndex(folderIndex, items, n); break;
        case CMD_ENTER:
            if (!onFolder)
                return false; // launch the ROM
            currentFolder = currentFolder.empty() ? folderEntries[folderIndex].name
                                                  : currentFolder + "/" + folderEntries[folderIndex].name;
            folderIndex = 0;
            buildFolderEntries();
            break;
        case CMD_BACK: {
            if (currentFolder.empty())
                return false; // leave the ROM list
            // parent folder, select the folder we come from
            std::string from;
            size_t pos = currentFolder.rfind('/');
            if (pos == std::string::npos) {
                from = currentFolder;
                currentFolder.clear();
            } else {
                from = currentFolder.substr(pos + 1);
                currentFolder = currentFolder.substr(0, pos);
            }
            folderIndex = 0;
            buildFolderEntries();
            for (int i = 0; i < (int)folderEntries.size(); i++)
                if (folderEntries[i].isFolder && folderEntries[i].name == from) {
                    folderIndex = i;
                    break;
                }
            break;
        }
        case CMD_ROM_SETTINGS:
        case CMD_TOGGLE_FAVORITE:
            return onFolder; // ROM only actions: ignored on a folder
        default:
            return false;
    }
    if (!folderEntries.empty() && !folderEntries[folderIndex].isFolder)
        state.currentRomIndex = folderEntries[folderIndex].romIndex;
    if (cmd == CMD_ENTER || cmd == CMD_BACK)
        renderComponent.resetValues(); // folder changed: reset title scroll and thumbnail
    return true;
}

/////////////////
// ROM search

std::string Application::tr(const std::string& key, const std::string& fallback) {
    try {
        return i18n.get(key);
    } catch (...) {
        return fallback;
    }
}

const std::vector<std::vector<std::string>>& Application::searchKeyboard() {
    static const std::vector<std::vector<std::string>> keys = {
        {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
        {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J"},
        {"K", "L", "M", "N", "O", "P", "Q", "R", "S", "T"},
        {"U", "V", "W", "X", "Y", "Z", "-", "'", ":", "."},
        {"SPACE", "DEL", "OK"}
    };
    return keys;
}

void Application::openSearch(bool global) {
    if (!inSearchResults) {
        // New search: remember where we are, and collect the ROMs to search in
        savedMenu = menu;
        savedState = state;
        searchQuery.clear();
        searchSource.clear();
        if (global) {
            searchScope.clear();
            for (const auto& item : cache.menuCacheLoad(cfg.get(Configuration::HOME_PATH) + "/" + cfg.get(Configuration::GLOBAL_CACHE)))
                searchSource.push_back(Rom(item.rom, item.path, item.system));
        } else {
            if (state.currentSystemIndex < 0 || state.currentSystemIndex >= (int)menu.getSystems().size())
                return;
            const System& system = menu.getSystems()[state.currentSystemIndex];
            searchScope = system.getTitle();
            for (const Rom& rom : system.getRoms())
                searchSource.push_back(Rom(rom.getTitle(), rom.getPath(),
                    rom.getOriginalSystem().empty() ? system.getTitle() : rom.getOriginalSystem()));
        }
        searchRow = 1; // start on the letters
        searchCol = 0;
    }
    // else: refine the current search, same scope and query
    state.currentMenuLevel = SEARCH_KEYBOARD;
    isButtonHeld = false;
    updateSearchResults();
    renderComponent.resetValues();
}

void Application::updateSearchResults() {
    // Case insensitive, every word typed must be found in the ROM title or its alias
    std::vector<std::string> words;
    std::string lowerQuery = boost::algorithm::to_lower_copy(searchQuery);
    boost::algorithm::split(words, lowerQuery, boost::algorithm::is_space(), boost::algorithm::token_compress_on);
    words.erase(std::remove(words.begin(), words.end(), std::string()), words.end());

    searchResults.clear();
    if (words.empty())
        return;
    for (const Rom& rom : searchSource) {
        std::string text = boost::algorithm::to_lower_copy(rom.getTitle() + " " + renderComponent.getAlias(rom.getTitle()));
        bool match = true;
        for (const auto& w : words) {
            if (text.find(w) == std::string::npos) {
                match = false;
                break;
            }
        }
        if (match)
            searchResults.push_back(rom);
    }
}

void Application::showSearchResults() {
    if (searchResults.empty())
        return; // stay on the keyboard, "0" results is displayed
    System results(tr("search", "Search") + ": " + searchQuery);
    for (const Rom& rom : searchResults)
        results.addRom(rom);
    menu = Menu();
    menu.addSystem(results);
    inSearchResults = true;
    state.currentSystemIndex = 0;
    state.currentRomIndex = 0;
    state.currentMenuLevel = MENU_ROM;
    isButtonHeld = false;
    renderComponent.resetValues();
}

void Application::closeSearch() {
    menu = savedMenu;
    state = savedState;
    inSearchResults = false;
    searchResults.clear();
    searchSource.clear();
    isButtonHeld = false;
    renderComponent.resetValues();
}

void Application::handleSearchKeyboard(ControlMap cmd) {
    const auto& keys = searchKeyboard();
    int nbRows = keys.size();
    // keep the same horizontal position when moving between rows of different sizes
    auto moveRow = [&](int newRow) {
        int oldN = keys[searchRow].size();
        int newN = keys[newRow].size();
        searchCol = ((2 * searchCol + 1) * newN) / (2 * oldN);
        searchRow = newRow;
    };
    bool changed = false;

    switch (cmd) {
        case CMD_UP:    moveRow((searchRow + nbRows - 1) % nbRows); break;
        case CMD_DOWN:  moveRow((searchRow + 1) % nbRows); break;
        case CMD_LEFT:  searchCol = (searchCol + keys[searchRow].size() - 1) % keys[searchRow].size(); break;
        case CMD_RIGHT: searchCol = (searchCol + 1) % keys[searchRow].size(); break;
        case CMD_ENTER: {
            const std::string& key = keys[searchRow][searchCol];
            if (key == "OK") {
                showSearchResults();
            } else if (key == "DEL") {
                if (!searchQuery.empty()) { searchQuery.pop_back(); changed = true; }
            } else if (searchQuery.size() < 32) {
                searchQuery += (key == "SPACE") ? " " : key;
                changed = true;
            }
            break;
        }
        case CMD_TOGGLE_FAVORITE: // X: space
            if (searchQuery.size() < 32 && !searchQuery.empty() && searchQuery.back() != ' ') {
                searchQuery += " ";
                changed = true;
            }
            break;
        case CMD_BACK: // B: delete last char, or leave the search when empty
            if (!searchQuery.empty()) {
                searchQuery.pop_back();
                changed = true;
            } else if (inSearchResults) {
                closeSearch();
            } else {
                state = savedState;
                isButtonHeld = false;
                renderComponent.resetValues();
            }
            break;
        case CMD_SYS_SETTINGS: // START: validate
            showSearchResults();
            break;
        case CMD_SEARCH: // Y: back to the results if any, else leave
            if (inSearchResults) {
                state.currentMenuLevel = MENU_ROM;
            } else {
                state = savedState;
            }
            isButtonHeld = false;
            renderComponent.resetValues();
            break;
        default:
            break;
    }
    if (changed)
        updateSearchResults();
}

void Application::drawSearchKeyboard() {
    std::string title = tr("search", "Search") + ": " +
        (searchScope.empty() ? tr("searchAll", "All systems") : searchScope);
    std::string info;
    if (!searchQuery.empty())
        info = std::to_string(searchResults.size()) + " " + tr("searchResults", "results");
    std::string hint = tr("searchHint", "A: Type  B: Delete  X: Space  START: Search");
    renderComponent.drawSearchKeyboard(title, searchQuery, searchKeyboard(), searchRow, searchCol, info, hint);
}

void Application::launchRom() {
    const Rom& currentRom = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex];
    std::string systemName = currentRom.getOriginalSystem().empty() ? menu.getSystems()[state.currentSystemIndex].getTitle() : currentRom.getOriginalSystem();
    launchRom(systemName, currentRom.getTitle(), currentRom.getPath());
}

// Charging screen, once per boot (same /tmp marker logic as the autorun)
// Set the CPU governor if the kernel supports it
static void setCpuGovernor(const std::string& governor) {
    std::string available;
    std::getline(std::ifstream(SYS_CPU_AVAILABLE_GOVERNORS), available);
    std::istringstream list(available);
    std::string name;
    while (list >> name) {
        if (name == governor) {
            std::ofstream(SYS_CPU_GOVERNOR) << governor;
            std::cout << "CPU governor: " << governor << std::endl;
            return;
        }
    }
    std::cerr << "CPU governor not available: " << governor << " (" << available << ")" << std::endl;
}

// "Full" = charger plugged and battery already full
static bool isChargerStatus(const std::string& status) {
    if (status == "Charging")
        return true;
    if (status != "Full")
        return false;
    // The driver keeps "Full" after the cable is removed: check the inputs themselves
    int usb = -1, wall = -1; // -1 = not available on this device
    if (!(std::ifstream(SYS_CHARGER_USB_ONLINE) >> usb)) usb = -1;
    if (!(std::ifstream(SYS_CHARGER_WALL_ONLINE) >> wall)) wall = -1;
    if (usb < 0 && wall < 0)
        return true; // no information: keep trusting the battery status
    return usb > 0 || wall > 0;
}

bool Application::checkChargingScreen() {
    const char* marker = "/tmp/simplermenu_charging.done";
    if (boost::filesystem::exists(marker))
        return false;
    std::ofstream(marker) << "1";

    std::string status;
    std::ifstream statusFile(SYS_BATTERY_STATUS);
    if (!(statusFile >> status))
        return false;
    if (!isChargerStatus(status))
        return false;

    std::cout << "Charger plugged at boot (" << status << "): charging screen" << std::endl;
    isChargingScreen = true;

    // Lower the power state while charging
    setCpuGovernor("powersave");
    return true;
}

// Only called on the charging screen. The status must be "unplugged" several times
// in a row: a bad contact or a transient status must not switch the console off.
void Application::checkChargerUnplugged() {
    Uint32 now = SDL_GetTicks();
    if (now - chargerCheckTimer < CHARGER_CHECK_INTERVAL_MS)
        return;
    chargerCheckTimer = now;

    std::string status;
    std::ifstream statusFile(SYS_BATTERY_STATUS);
    if (!(statusFile >> status) || status == "Unknown" || isChargerStatus(status)) {
        chargerUnpluggedCount = 0;
        return;
    }
    if (++chargerUnpluggedCount < CHARGER_UNPLUGGED_CHECKS)
        return;

    std::cout << "Charger unplugged (" << status << ") on the charging screen: shutdown" << std::endl;
    shutdownConsole();
}

void Application::shutdownConsole() {
    SDL_Quit();
    execlp("shutdown.sh", "shutdown.sh", NULL);
    exit(0);
}

void Application::exitChargingScreen() {
    isChargingScreen = false;
    setCpuGovernor("interactive"); // back to the menu governor
    isButtonHeld = false; // START must not repeat in the menu
    renderComponent.freeFullScreenImage();
    renderComponent.resetValues();
    checkAutorun(); // deferred autorun, if any
}

// Launch the autorun ROM once per boot.
// A marker file in /tmp (cleared at each boot) prevents launching it again when
// the menu restarts after leaving the game, or after a restart of the menu.
void Application::checkAutorun() {
    const char* marker = "/tmp/simplermenu_autorun.done";
    if (boost::filesystem::exists(marker))
        return;
    std::ofstream(marker) << "1";

    std::string romName    = cfg.getOrDefault(Configuration::AUTORUN, "OFF");
    std::string romPath    = cfg.getOrDefault(Configuration::AUTORUN_PATH, "");
    std::string systemName = cfg.getOrDefault(Configuration::AUTORUN_SYSTEM, "");
    if (romName == "OFF" || romPath.empty())
        return;
    if (!boost::filesystem::exists(romPath)) {
        std::cerr << "Autorun ROM not found: " << romPath << std::endl;
        return;
    }
    std::cout << "Autorun: " << romPath << std::endl;
    launchRom(systemName, romName, romPath);
}

void Application::launchRom(const std::string& systemName, const std::string& romName, const std::string& romPath) {
    // Save application state first and mark it as a launcher callback
    state.launcherCallback = true;
    if (state.menuSource == "History")
        state.currentRomIndex = 0; // the launched ROM moves to the top of the history
    cfg.saveState(state);

    //add to history
    favManager.addHistory(systemName, romName, romPath);

    //find core either default -> get it from cache defaultexec
    std::string coreName = cache.getMenuItemByPath(romPath).core;
    if (coreName.empty() || coreName == "default") {
        cache.systemsCacheLoad(cfg.get(Configuration::HOME_PATH) + "systems.json");
        ConsoleData sysData = cache.getSystemData(systemName);
        if (!sysData.selectedExec.empty())
            coreName = sysData.selectedExec;
        else if (!sysData.execs.empty())
            coreName = sysData.execs.front();
    }
    std::cout << "Launching rom: " << systemName << " -> " << romName << std::endl;

    std::string execLauncher = cfg.get(Configuration::HOME_PATH) + "launchers/" + coreName;

    // Launch emulator
    std::string command = "launcher.sh " + execLauncher + " '" + romPath + "'";
    std::cout << "Executing: " << command << std::endl;
#ifndef _WIN32
    setenv("SDL_NOMOUSE", "1", 1);
    // Options read by the launchers (ROM override, else system value from systems.json):
    //   SIMPLERMENU_SCALING  = fullscreen | core | integer | fullheight
    //   SIMPLERMENU_FILTER   = bicubic | bilinear | nearest | software_nearest | catmull | sharp_bilinear | lanczos
    //   SIMPLERMENU_GOVERNOR = conservative | ondemand | userspace | powersave | interactive | performance
    for (const RomSettings::ListOption* opt : RomSettings::listOptions()) {
        std::string value = RomSettings::resolveOptionValue(cache, cfg, *opt, systemName, romName);
        setenv(opt->envName.c_str(), value.c_str(), 1);
        std::cout << opt->envName << "=" << value << std::endl;
    }
    // CPU governor applied directly, if supported by the kernel
    setCpuGovernor(RomSettings::resolveOptionValue(cache, cfg, RomSettings::governorOption(), systemName, romName));

    pid_t pid = fork();
    if (pid == 0) {
            execlp("launcher.sh","launcher.sh", execLauncher.c_str(), romPath.c_str(), NULL);
            exit(1);
    } else if (pid > 0) {
            SDL_Quit();
            exit(0);
    } else {
            std::cerr << "Fork failed" << std::endl;
    }
#endif
    // Exit the application to free all resources
    SDL_Quit();
    exit(0);
}

/////////////////
// ISettingsObserver methods

void Application::settingsChanged(const std::string& key, const std::string& value) {
    std::cout << key << " changed to " << value << std::endl;
    if (key == Configuration::LANGUAGE) {
        i18n.setLang(value);
        notifyLanguageChange();

    } else if (key == Configuration::THEME) {
        theme.loadTheme(cfg.get(Configuration::HOME_PATH), cfg.get(Configuration::THEME_PATH), value);
    }
    else if (key == Configuration::QUIT) {
        if(value != "INTERNAL") {
            shutdownConsole();
        }
    }
    else if(isApplicationStarted && key == Configuration::HELP)
    {
        isHelpDisplayed = true;
        isButtonHeld = false; // avoid key repeat of ENTER
        return; // drawn by drawCurrentState(), nothing to save in ini
    }
    else if(key == Configuration::ADVANCED)
    {
        if (isApplicationStarted)
            openAdvanced();
        return; // nothing to save in ini
    }
    else if(key == Configuration::FOLDER_VIEW)
    {
        folderSystemIndex = -1; // rebuild, open the folder of the selected ROM
    }
    else if(key == Configuration::AUTORUN)
    {
        // Changed from the ROM settings or the SETTINGS window: keep both in sync.
        // AUTORUN.path / AUTORUN.system are already set in cfg, the ini is saved below.
        appSettings.setValue(Configuration::AUTORUN, value);
    }
    else if(std::any_of(RomSettings::listOptions().begin(), RomSettings::listOptions().end(),
                        [&](const RomSettings::ListOption* o) { return key.rfind(o->prefix, 0) == 0; }))
    {
        // per ROM scaling / filter / governor override, nothing special: saved in ini below
    }
    else if(key == Configuration::BRIGHTNESS)
    {            
        int maxBrightness = 0;
        std::ifstream(SYS_MAX_BRIGHTNESS) >> maxBrightness;
        //align currnet key value with max brightness
        int newBrightness = std::stoi(value) * maxBrightness / 100;
        std::ofstream(SYS_CURRENT_BRIGHTNESS) << newBrightness;
        std::cout << "BRIGHTNESS SET TO " << newBrightness << std::endl;
    }
    else if(isApplicationStarted && state.currentMenuLevel == MenuLevel::ROM_SETTINGS)
    {
         // Store pending override in memory — flushed to disk on CMD_BACK
        std::string romPath = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex].getPath();
        if (romPath != "")
        {
            hasPendingCoreOverride = true;
            pendingCoreOverridePath = romPath;
            pendingCoreOverrideValue = value;
        }
        //change of Core override for a specific ROM. update cache and ini file to have this setting persistant accross new cache generation
    /*    std::string romPath = menu.getSystems()[state.currentSystemIndex].getRoms()[state.currentRomIndex].getPath();
        if (romPath != "") 
        {
            cache.menuCacheUpdateItem(
                    cfg.get(Configuration::HOME_PATH) + "/" + cfg.get(Configuration::GLOBAL_CACHE), 
                    romPath, value);
        }*/
    }
    else if(isApplicationStarted && state.currentMenuLevel == MenuLevel::SYSTEM_SETTINGS)
    {
        cache.systemCacheUpdateSelectedExec(
                    cfg.get(Configuration::HOME_PATH) + "systems.json", 
                    menu.getSystems()[state.currentSystemIndex].getTitle(), value);
        return; //don't save ini file in that case
    }
    else if(isApplicationStarted && state.currentMenuLevel == MenuLevel::FILTER_SYSTEM_SETTINGS)
    {
        currentCategory = 1;
        return; //don't save ini file in that case
    }
    else if(isApplicationStarted && key == Configuration::UPDATE_CACHES) //renew the cache
    {
        loadCache(true);
        loadMenuSource(state.menuSource);
        return;
    }
    if(isApplicationStarted)
    {
        cfg.set(key, value);
        cfg.saveConfigIni();
        // after cfg.set(): the font paths are built from the theme stored in cfg
        if (key == Configuration::THEME)
            renderComponent.reloadThemeResources();
    }
}

/////////////////
// ILanguageSubject methods

void Application::attach(ILanguageObserver *observer) {
    langObservers.push_back(observer);
    std::cout << "LangObserver added to " << getName() 
              << " object: " << observer->getName() << "\n";
}

void Application::detach(ILanguageObserver *observer) {
    langObservers.erase(std::remove(langObservers.begin(), 
                                    langObservers.end(), 
                                    observer), 
                        langObservers.end());
}

void Application::notifyLanguageChange() {
    for (ILanguageObserver *observer : langObservers) {
        observer->languageChanged();
        std::cout << "LangObserver " << observer->getName() << " notified by " 
                  << getName() << std::endl;
    }
}

/////////////////
// ISettingsObserver and ILanguageSubject common methods

std::string Application::getName() {
    return "Application::" + std::to_string((unsigned long long)(void**)this);
}

//
/////////////////


/////////////////
// Private methods

void Application::loadCache(bool force) {
    // Get the path to the cache file from config.ini file
    std::string cacheFilePath = cfg.get(Configuration::HOME_PATH) + "/" + cfg.get(Configuration::GLOBAL_CACHE);

    if (force || !cache.menuCacheExists(cacheFilePath)) {
        // Cache does not exist or force update is requested:
        // Read all sections and create a new cache


        std::cout << "Force cache update" << std::endl;
        
        // get the path to the cache file by removing the filename
        // from the cacheFilePath
        boost::filesystem::path cacheFilePathObj(cacheFilePath);
        cacheFilePathObj.remove_filename();
        // create the directories if they do not exist
        boost::filesystem::create_directories(cacheFilePathObj.string());

        cache.menuCacheSave(cacheFilePath, populateCache());
        // check if we have any override for ROM in the ini file
        for (const auto& cachedItem : cache.menuCacheLoad(cacheFilePath)) {
            std::string iniKey = RomSettings::getKey(cachedItem.system, boost::filesystem::path(cachedItem.rom).stem().string());
            if(cfg.existsKey(iniKey))
            {
                std::string savedCore = cfg.get(iniKey);
                if (!savedCore.empty() && savedCore != "default") {
                    std::cout << "Restoring core override: " << iniKey << " = " << savedCore << std::endl;
                    cache.menuCacheUpdateItem(cacheFilePath, cachedItem.path, savedCore);
                }
            }
        }
    } else {

        std::cout << "Cache exists, loading from cache file" << std::endl;
        // Ignore the return value as we are not using it here, just
        // load the cache file contents into the in-memory cache
        cache.menuCacheLoad(cacheFilePath);
    }
}

std::vector<CachedMenuItem> Application::populateCache() {
    FileManager fileManager(cfg);

    // Load systems from systems.json
    auto consoleDataMap = cache.systemsCacheLoad(cfg.get(Configuration::HOME_PATH) + "systems.json");
    std::string romsPath = cfg.get(Configuration::ROMS_PATH);

    std::vector<CachedMenuItem> allCachedItems;
    std::string cacheGeneration = i18n.get("cacheGenerationProgress");
    boost::replace_all(cacheGeneration, "\\r", "\r");
    boost::replace_all(cacheGeneration, "\\n", "\n");
    for (const auto& [consoleName, data] : consoleDataMap) {
        lastInputTime = SDL_GetTicks();
        renderComponent.drawMessage(cacheGeneration + " " + consoleName);
        renderComponent.update();
        for (const auto& romDir : data.romDirs) {
            auto files = fileManager.getFiles(romsPath + romDir, data.romExts);
            for (const auto& file : files) {
                std::string romPath = romsPath + "/" + romDir + "/" + file;
                allCachedItems.push_back({consoleName, file, romPath});
            }
        }
    }

    return allCachedItems;
}

void Application::loadMenuSource(const std::string& source)
{
    const std::string categoryPrefix = "CATEGORY:";
    state.menuSource = source;

    if (source == "Favorites" || source == "History") {
        // virtual systems, left out of the menu when empty
        System system(source);
        if (source == "Favorites") {
            for (const auto& f : favManager.getFavorites())
                system.addRom(Rom(f.rom, f.path, f.system));
        } else {
            for (const auto& h : favManager.getHistory())
                system.addRom(Rom(h.rom, h.path, h.system));
        }
        menu = Menu();
        if (!system.getRoms().empty())
            menu.addSystem(system);
    } else if (source.compare(0, categoryPrefix.size(), categoryPrefix) == 0) {
        std::string category = source.substr(categoryPrefix.size());
        populateMenu(menu, category);
    } else {
        state.menuSource.clear();
        populateMenu(menu);
    }
}

void Application::checkMenuIndexes()
{
    int nbSystems = menu.getSystems().size();
    if (nbSystems == 0) {
        // nothing to display in this list: back to the sections
        state.currentMenuLevel = MENU_SECTION;
        state.currentSystemIndex = 0;
        state.currentRomIndex = 0;
        renderComponent.resetValues();
        return;
    }
    if (state.currentSystemIndex < 0 || state.currentSystemIndex >= nbSystems) {
        state.currentSystemIndex = 0;
        state.currentRomIndex = 0;
    }
    int nbRoms = menu.getSystems()[state.currentSystemIndex].getRoms().size();
    state.currentRomIndex = std::max(0, std::min(state.currentRomIndex, nbRoms - 1));
}

void Application::populateMenu(Menu& menu) 
{
    menu = Menu();
    
    // Loop through the cached items and populate the Menu structure
    for (const auto& cachedItem : cache.menuCacheLoad(cfg.get(Configuration::HOME_PATH) + "/" + cfg.get(Configuration::GLOBAL_CACHE))) {
        // cachedItem should have members: system, filename, path.

        // Check if the System already exists in the menu
        System* system = menu.getSystemByName(cachedItem.system);
        if (!system) {
            System newSystem(cachedItem.system);
            menu.addSystem(newSystem);
            system = menu.getSystemByName(cachedItem.system);
        }

        // Add the file to the system
        Rom rom(cachedItem.rom, cachedItem.path);
        system->addRom(rom);
    }
}

void Application::populateMenu(Menu& menu, std::string& category) 
{    
    menu = Menu();
    auto consoleDataMap = cache.systemsCacheLoad(cfg.get(Configuration::HOME_PATH) + "systems.json");
    // Loop through the cached items and populate the Menu structure
    for (const auto& cachedItem : cache.menuCacheLoad(cfg.get(Configuration::HOME_PATH) + "/" + cfg.get(Configuration::GLOBAL_CACHE))) 
    {
        // cachedItem should have members: system, filename, path.
        if(consoleDataMap[cachedItem.system].category == category)
        {
            // Check if the System already exists in the menu
            System* system = menu.getSystemByName(cachedItem.system);
            if (!system) {
                System newSystem(cachedItem.system);
                menu.addSystem(newSystem);
                system = menu.getSystemByName(cachedItem.system);
            }

            // Add the file to the system
            Rom rom(cachedItem.rom, cachedItem.path);
            system->addRom(rom);
        }
    }
}
