#pragma once
#include <boost/property_tree/ptree.hpp>
#include <iostream>
#include <string>
#include <unordered_map>
#include <map>
#include <set>
#include <vector>
#include <memory>

#include "State.h"

struct SettingsMenuItem {
    std::string id;
    std::string type;
    std::string title;
    std::vector<std::string> options; // Empty for menu items that don't have options

    // Constructor
    SettingsMenuItem(const std::string& id, const std::string& type, 
             const std::string& title, const std::vector<std::string>& options = {})
        : id(id), type(type), title(title), options(options) {}
};

// class Configuration : public ISettingsSubject {
class Configuration {
private:

    std::string configIniFilepath;
    std::string stateFilepath;

    boost::property_tree::ptree mainPt;

public:

    /////////
    // CONFIG.INI
    ////////

    static const std::string GLOBAL;
    static const std::string APPLICATION;
    static const std::string SYSTEM;
    static const std::string GAME;

    // CONFIG . GLOBAL section
    static const std::string ALIAS_PATH;
    static const std::string HOME_PATH;
    static const std::string THEME_PATH;
    static const std::string ROMS_PATH;
    static const std::string IMAGES_PATH;
    static const std::string SCREEN_DEPTH;
    static const std::string GLOBAL_CACHE;

#ifdef _WIN32
    static const std::string SCREEN_WIDTH;
    static const std::string SCREEN_HEIGHT;
#endif

    // CONFIG . SYSTEM section
    static const std::string VOLUME;
    static const std::string BRIGHTNESS;
    static const std::string SCREEN_REFRESH;
    static const std::string SHOW_FPS;
    static const std::string OVERCLOCK_VALUES;
    static const std::string OVERCLOCK;
    static const std::string THEME;
    static const std::string THUMBNAIL_TYPE;
    static const std::string THUMBNAIL_TYPE_VALUES;
    static const std::string USB_MODE_VALUES;
    static const std::string USB_MODE;
    static const std::string WIFI;
    static const std::string ROTATION;
    static const std::string LANGUAGE;
    static const std::string UPDATE_CACHES;
    static const std::string CORE_SETTINGS;
    static const std::string RESTART;
    static const std::string QUIT;
    static const std::string AUTORUN;        // display name of the autorun ROM or "OFF"
    static const std::string AUTORUN_PATH;   // AUTORUN.path   : full path of the autorun ROM
    static const std::string AUTORUN_SYSTEM; // AUTORUN.system : system of the autorun ROM
    static const std::string SCALING_PREFIX; // SCALING.<system>-<rom> : per ROM scaling mode
    static const std::string FILTER_PREFIX;  // FILTER.<system>-<rom>  : per ROM video filter
    static const std::string GOVERNOR_PREFIX; // GOVERNOR.<system>-<rom> : per ROM CPU governor
    static const std::string HELP;
    static const std::string FOLDER_VIEW;
    static const std::string ADVANCED;


    // CONFIG . GAME section
    static const std::string ROM_OVERCLOCK;
    static const std::string ROM_AUTOSTART;
    static const std::string CORE_OVERRIDE;
    static const std::string CORE_SELECTION;

    /////////
    // THEME.INI
    /////////

    // THEME . DEFAULT section
    static const std::string SEL_ITEM_FONT_COLOR;
    static const std::string ITEMS_FONT_COLOR;
    static const std::string ROM_SEL_ITEM_FONT_COLOR;
    static const std::string ROM_ITEMS_FONT_COLOR;
    static const std::string THEME_BACKGROUND;
    static const std::string SETTINGS_BACKGROUND;
    static const std::string SETTINGS_FONT;
    static const std::string SETTINGS_TITLE_X;
    static const std::string SETTINGS_TITLE_Y;
    static const std::string SETTINGS_TITLE_COLOR;
    static const std::string SETTINGS_TITLE_ALIGNMENT; 
    static const std::string SETTINGS_ITEM_VALUE_X_OFFSET;
    static const std::string SETTINGS_ITEM_VALUE_TEXT_ALIGNEMENT;
    
    static const std::string THEME_GRID;
    
    // THEME . GENERAL section
    static const std::string ART_X;
    static const std::string ART_Y;
    static const std::string ART_MAX_W;
    static const std::string ART_MAX_H;
    static const std::string ART_TXT_X;
    static const std::string ART_TXT_Y;
    static const std::string DISPLAY_GAME_COUNT;
    static const std::string GAME_COUNT_FONT_COLOR;
    static const std::string GAME_COUNT_X;
    static const std::string GAME_COUNT_Y;
    static const std::string GAME_COUNT_ALIGNMENT;
    static const std::string GAME_LIST_X;
    static const std::string GAME_LIST_Y;
    static const std::string GAME_LIST_W;
    static const std::string GAME_LIST_TEXT_ITEM_OFFSET_X;
    static const std::string GAME_LIST_TEXT_ITEM_OFFSET_Y;
    static const std::string GAME_LIST_BG_ITEM;
    static const std::string GAME_LIST_BG_ITEM_SELECTED;
    static const std::string GAME_LIST_BG_ITEM_W;
    static const std::string GAME_LIST_BG_ITEM_H;
    static const std::string ITEMS;
    static const std::string ITEMS_SEPARATION;
    static const std::string TEXT1_X;
    static const std::string TEXT1_Y;
    static const std::string TEXT1_ALIGNMENT;
    static const std::string TEXT2_X;
    static const std::string TEXT2_Y;
    static const std::string TEXT2_ALIGNMENT;
    static const std::string THEME_FONT;
    static const std::string HELP_FILE;
    //battery
    static const std::string BATT_X;
    static const std::string BATT_Y;
    static const std::string BATT_W;
    static const std::string BATT_H;
    static const std::string BATT_1;
    static const std::string BATT_2;
    static const std::string BATT_3;
    static const std::string BATT_4;
    static const std::string BATT_5;
    static const std::string BATT_CHARGING;

    //favorite
    static const std::string FAVORITE_INDICATOR;
    static const std::string FAVORITE_INDICATOR_W;
    static const std::string FAVORITE_INDICATOR_H;
    /////////

    //settings
    static const std::string SETTINGS_ITEM_FONT_SIZE;
    static const std::string SETTINGS_TITLE_FONT_SIZE;
    static const std::string SETTINGS_ITEM_START_X;
    static const std::string SETTINGS_ITEM_START_Y;
    static const std::string SETTINGS_ITEM_STEP_Y;
    static const std::string SETTINGS_ITEM_PER_PAGE;
    
    static const std::string THEME_GRID_COL_COUNT;
    static const std::string THEME_GRID_ROW_COUNT;
    static const std::string THEME_GRID_TEXT_SYSTEM_COLOR;
    static const std::string THEME_GRID_TEXT_SYSTEM_FONT_PATH;
    static const std::string THEME_GRID_TEXT_SYSTEM_FONT_SIZE;
    static const std::string THEME_GRID_TEXT_SYSTEM_COLOR_SELECTED;
    static const std::string THEME_GRID_IMG_SYSTEM_W;
    static const std::string THEME_GRID_IMG_SYSTEM_H;
    static const std::string THEME_GRID_IMG_SYSTEM_START_X;
    static const std::string THEME_GRID_IMG_SYSTEM_START_Y;
    static const std::string THEME_GRID_IMG_SYSTEM_INCREMENT_COL;
    static const std::string THEME_GRID_IMG_SYSTEM_INCREMENT_ROW;
    static const std::string THEME_GRID_IMG_BG;
    static const std::string THEME_GRID_IMG_BACKGROUND;
    static const std::string THEME_GRID_IMG_BG_SELECTED;
    static const std::string THEME_GRID_IMG_BG_W;
    static const std::string THEME_GRID_IMG_BG_H;
    static const std::string THEME_GRID_IMG_SYSTEM_X;
    static const std::string THEME_GRID_IMG_SYSTEM_Y;
    static const std::string THEME_GRID_TEXT_SYSTEM_X;
    static const std::string THEME_GRID_TEXT_SYSTEM_Y;

    
    static const std::string SECTION_GRID_COL_COUNT;
    static const std::string SECTION_GRID_ROW_COUNT;
    static const std::string SECTION_GRID_TEXT_SYSTEM_COLOR;
    static const std::string SECTION_GRID_TEXT_SYSTEM_FONT_PATH;
    static const std::string SECTION_GRID_TEXT_SYSTEM_FONT_SIZE;
    static const std::string SECTION_GRID_TEXT_SYSTEM_COLOR_SELECTED;
    static const std::string SECTION_GRID_IMG_SYSTEM_W;
    static const std::string SECTION_GRID_IMG_SYSTEM_H;
    static const std::string SECTION_GRID_IMG_SYSTEM_START_X;
    static const std::string SECTION_GRID_IMG_SYSTEM_START_Y;
    static const std::string SECTION_GRID_IMG_SYSTEM_INCREMENT_COL;
    static const std::string SECTION_GRID_IMG_SYSTEM_INCREMENT_ROW;
    static const std::string SECTION_GRID_IMG_BG;
    static const std::string SECTION_GRID_IMG_BACKGROUND;
    static const std::string SECTION_GRID_IMG_BG_SELECTED;
    static const std::string SECTION_GRID_IMG_BG_W;
    static const std::string SECTION_GRID_IMG_BG_H;
    static const std::string SECTION_GRID_IMG_SYSTEM_X;
    static const std::string SECTION_GRID_IMG_SYSTEM_Y;
    static const std::string SECTION_GRID_TEXT_SYSTEM_X;
    static const std::string SECTION_GRID_TEXT_SYSTEM_Y;
    

    // <SECTION>.INI
    /////////

    static const std::string CONSOLES;

    // <SECTION> . CONSOLES section
    static const std::string CONSOLES_LIST;

    // <SECTION> . <CONSOLE_NAME> section
    static const std::string CONSOLE_EXECS;
    static const std::string CONSOLE_ROM_DIRS;
    static const std::string CONSOLE_ROM_EXTS;
    static const std::string CONSOLE_ALIAS_FILE;

    //////////
    // Savestate.json
    //////////
    static const std::string CURRENT_MENU_LEVEL;
    static const std::string PREVIOUS_MENU_LEVEL;
    static const std::string MENU_SOURCE;
    static const std::string CURRENT_SECTION_INDEX;
    static const std::string CURRENT_SYSTEM_INDEX;
    static const std::string CURRENT_ROM_INDEX;
    static const std::string CURRENT_CATEGORY_INDEX;
    static const std::string LAUNCHER_CALLBACK;


    Configuration(const std::string& configIniFilepath,
                  const std::string& stateFilepath);

    void set(const std::string& id, const std::string& value);

    std::string get(const std::string& id) const;
    // Same as get() but returns defaultValue instead of throwing when the key is missing
    std::string getOrDefault(const std::string& id, const std::string& defaultValue) const;
    bool getBool(const std::string& id) const;
    int getInt(const std::string& id) const;

    std::set<std::string> getList(const std::string& id, 
                                  const char delimiter = ',') const;
    std::string getThemePath() const;
    // std::map<std::string, ConsoleData> parseIniFile(const std::string& iniPath);

    // std::map<std::string, ConsoleData> parseSystemsFile(const std::string& jsonPath);
    // bool updateSelectedExec(const std::string& jsonPath, const std::string& systemName, const std::string& newExec);

    void saveConfigIni();

    State loadState();
    void saveState(const State& state);

    int getSectionSize(std::string section) {
        //std::cout << "Size of " << section << ": " <<mainPt.get_child(section).size() << std::endl;
        return mainPt.get_child(section).size();
    }
    bool existsKey(const std::string& key)
    {
        return mainPt.get_optional<std::string>(key).has_value();
    }
    boost::property_tree::ptree getSection(const std::string& section) {
        return mainPt.get_child(section);
    }

    std::string getKeyByIndex(const std::string& sectionName, std::size_t index) {
        auto section = mainPt.get_child(sectionName);
        std::size_t currentIndex = 0;
        for (const auto& kv : section) {
            if (currentIndex == index) {
                return kv.first;
            }
            ++currentIndex;
        }
        throw std::out_of_range("Index out of range");
    }

    std::string getValueByIndex(const std::string& sectionName, std::size_t index) {
        auto section = mainPt.get_child(sectionName);
        std::size_t currentIndex = 0;
        for (const auto& kv : section) {
            if (currentIndex == index) {
                return kv.second.get_value<std::string>();
            }
            ++currentIndex;
        }
        throw std::out_of_range("Index out of range");
    }

};
