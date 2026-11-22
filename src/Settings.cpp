#include <iostream>
#include <boost/filesystem.hpp>
#include <SDL/SDL.h>

#include <boost/algorithm/string.hpp>

#include "Configuration.h"
#include "Theme.h"
#include "I18n.h"
#include "Settings.h"
#include "Exception.h"



Settings::Settings(Configuration& cfg, I18n& i18n,
                   int minValue, int maxValue, int delta) 
    : cfg(cfg), i18n(i18n), 
      minValue(minValue), maxValue(maxValue), delta(delta) {
}

AppSettings::AppSettings(Configuration& cfg, I18n& i18n, 
                               int minValue, int maxValue, int delta)
    : Settings(cfg, i18n, minValue, maxValue, delta) {

        defaultKeys = {
#ifndef POWKIDDY
        Configuration::VOLUME, Configuration::BRIGHTNESS, Configuration::SCREEN_REFRESH,
        Configuration::SHOW_FPS, Configuration::OVERCLOCK, Configuration::THEME,
        Configuration::THUMBNAIL_TYPE,
        Configuration::USB_MODE, Configuration::WIFI, Configuration::ROTATION,
        Configuration::LANGUAGE, Configuration::FOLDER_VIEW,
        Configuration::UPDATE_CACHES, Configuration::CORE_SETTINGS,
        Configuration::RESTART, Configuration::QUIT
#else
        Configuration::THEME,
        Configuration::BRIGHTNESS,
        Configuration::LANGUAGE,
        Configuration::THUMBNAIL_TYPE,
        Configuration::AUTORUN,
        Configuration::FOLDER_VIEW,
        Configuration::UPDATE_CACHES, 
        Configuration::HELP,
        Configuration::ADVANCED,
        Configuration::QUIT
#endif
    };
}

SystemSettings::SystemSettings(Configuration& cfg, I18n& i18n, 
                               int minValue, int maxValue, int delta)
    : Settings(cfg, i18n, minValue, maxValue, delta) {
        defaultKeys = {Configuration::CORE_SELECTION};
}

RomSettings::RomSettings(Configuration& cfg, I18n& i18n,
                          int minValue, int maxValue, int delta)
        : Settings(cfg, i18n, minValue, maxValue, delta) {
    defaultKeys = {
#ifndef POWKIDDY
    Configuration::ROM_OVERCLOCK, Configuration::ROM_AUTOSTART,Configuration::CORE_OVERRIDE
#else
    Configuration::CORE_OVERRIDE
#endif
    };    

}

FilterSystemSettings::FilterSystemSettings(Configuration& cfg, I18n& i18n,
                          int minValue, int maxValue, int delta)
        : Settings(cfg, i18n, minValue, maxValue, delta) {
     
}

void Settings::
navigateUp() {
    std::cout << "navigate Up" << std::endl;
     if (!enabledKeys.empty()) {
        currentIndex--;
        if (currentIndex < 0) {
            currentIndex = enabledKeys.size() - 1; // wrap around to the end
        }
        currentKey = enabledKeys[currentIndex];
    }
}

void Settings::navigateDown() {
    std::cout << "navigate Down" << std::endl;
    if (!enabledKeys.empty()) {
        currentIndex++;
        if (currentIndex >= enabledKeys.size()) {
            currentIndex = 0; // wrap around to the start
        }
        currentKey = enabledKeys[currentIndex];
    }
}

std::vector<Settings::I18nSetting> AppSettings::getAppSettings() {
    std::vector<I18nSetting> i18nSettings;

    for (const auto& key : enabledKeys) {

        if (key.find("APPLICATION.") == 0) {
        
            size_t pos = key.find_last_of(".");
            
            if (pos != std::string::npos) {
                try {
                    i18nSettings.push_back({i18n.get(key.substr(pos + 1)), 
                                            settingsMap[key].value
                                            });
                } catch (boost::property_tree::ptree_bad_path e) {
                    throw ItemNotFoundException("Language translation not found for " 
                    + key + " in " + i18n.getLang());
                }
            } else {
                throw ItemNotFoundException("Setting key format unknown: " 
                    + key);
            }
        }
    }
    return i18nSettings;
}

std::vector<Settings::I18nSetting> SystemSettings::getSystemSettings() {
    std::vector<I18nSetting> i18nSettings;

    // FIXME: REDO this whole method
    for (const auto& key : enabledKeys) {

        if (key.find("SYSTEM.") == 0) {
        
            size_t pos = key.find_last_of(".");
            
            if (pos != std::string::npos) {
                try {
                    i18nSettings.push_back({i18n.get(key.substr(pos + 1)), 
                                            settingsMap[key].value
                                            });
                } catch (boost::property_tree::ptree_bad_path e) {
                    throw ItemNotFoundException("Language translation not found for " 
                    + key + " in " + i18n.getLang());
                }
            } else {
                throw ItemNotFoundException("Setting key format unknown: " 
                    + key);
            }
        }
    }
    // Add the system settings
    return i18nSettings;
}

std::vector<Settings::I18nSetting> RomSettings::getRomSettings() {
    
    std::vector<I18nSetting> i18nSettings;
    
    for (const auto& key : enabledKeys) {

        if (key.find("GAME.") == 0) {
        
            size_t pos = key.find_last_of(".");
            
            if (pos != std::string::npos) {
                try {
                    i18nSettings.push_back({i18n.get(key.substr(pos + 1)), 
                                            settingsMap[key].value
                                            });
                } catch (boost::property_tree::ptree_bad_path e) {
                    throw ItemNotFoundException("Language translation not found for " 
                    + key + " in " + i18n.getLang());
                }
            } else {
                throw ItemNotFoundException("Setting key format unknown: " 
                    + key);
            }
        }
    }

    return i18nSettings;
}


void Settings::initializeSettings() {

    std::string themePath = 
        cfg.get(Configuration::HOME_PATH) +
        cfg.get(Configuration::THEME_PATH) +
        "/";

    for (const auto& entry : boost::filesystem::directory_iterator(themePath)) {
        if (entry.is_directory()) {
                themeFolders.insert(entry.path().filename().string());
        }
    }
    
    for (const auto& theme: themeFolders) {
        std::cout << "theme: " << theme << std::endl;
    }

    for (const auto& key : defaultKeys) {
        std::string value = cfg.get(key);
        if (!value.empty()) {
            settingsMap[key] = {key, value, true}; // enabled
            notifySettingsChange(key, value);
        } else {
            settingsMap[key] = {key, "", false}; // disabled
        }
    }

    enabledKeys = getEnabledKeys();

    currentIndex = 0;
    if(!enabledKeys.empty()) {
        currentKey = enabledKeys[currentIndex];
    }
}

std::vector<std::string> Settings::getEnabledKeys() {
    std::vector<std::string> enabledKeys;
    for (const auto& key : defaultKeys) {
        if (settingsMap[key].enabled) {
            enabledKeys.push_back(key);
        }
    }

    return enabledKeys;
}

void Settings::updateInt(bool increase, std::string setting,
                         int min, int max, int inc) {
    int intValue = std::stoi(settingsMap[setting].value);
    if (increase) {
        if (intValue + inc <= max) {
            intValue += inc; 
        }

    } else if (!increase && intValue - inc >= min) {
        intValue -= inc;
    }

    currentValue = std::to_string(intValue);
    settingsMap[setting].value = currentValue;
}

void Settings::updateListSetting(const std::set<std::string>& values, bool increase) {
    auto it = values.find(currentValue);
    
    if (!increase) {
        if (it == values.begin()) {
            it = std::prev(values.end());
        } else {
            --it;
        }
    } else {
        ++it;
        if (it == values.end()) {
            it = values.begin();
        }
    }
    currentValue = *it;
}

void AppSettings::updateTheme(bool increase) {
    updateListSetting(themeFolders, increase);
    
    settingsMap[Configuration::THEME].value = currentValue;

    std::cout << "UPDATING THEME" << std::endl;
}

void AppSettings::updateThumbnailType(bool increase) {
    updateListSetting(cfg.getList(Configuration::THUMBNAIL_TYPE_VALUES), increase);

    settingsMap[Configuration::THUMBNAIL_TYPE].value = currentValue;

    std::cout << "UPDATING THUMBNAIL TYPE" << std::endl;
}

void AppSettings::updateUSBMode(bool increase) {
    updateListSetting(cfg.getList(Configuration::USB_MODE_VALUES), increase);

    settingsMap[Configuration::USB_MODE].value = currentValue;

    std::cout << "UPDATING USB MODE" << std::endl;
}

void AppSettings::updateLanguage(bool increase) {
    // First we need to normalize the value
    currentValue = boost::algorithm::to_upper_copy(settingsMap[currentKey].value);
    std::cout << "CURRENT LANGUAGE " << currentValue << std::endl;

    updateListSetting(i18n.getLanguages(), increase);

    std::cout << "UPDATING LANGUAGE TO " << currentValue << std::endl;

    settingsMap[currentKey].value = currentValue;
}

void AppSettings::updateOverclock(bool increase) {
    updateListSetting(cfg.getList(Configuration::OVERCLOCK_VALUES), increase);

    settingsMap[Configuration::OVERCLOCK].value = currentValue;

    std::cout << "UPDATING OVERCLOCK" << std::endl;
}

void Settings::updateBoolSetting() {
    bool value = settingsMap[currentKey].value == "true"; 
    value = !value; // Toggle the value
    currentValue = value ? "true" : "false";
    settingsMap[currentKey].value = currentValue;
}

void AppSettings::updateShowFPS() {
    updateBoolSetting();

    std::cout << "UPDATING FPS SHOW" << std::endl;
}

void AppSettings::updateBrightness(bool increase)
{
    updateInt(increase, currentKey, minValue, maxValue, delta);
    std::cout << "UPDATING BRIGHTNESS " << std::endl;
}

void AppSettings::updateWifi() {
    updateBoolSetting();
    std::cout << "UPDATING Wifi" << std::endl;
}

void AppSettings::updateRotation() {
    updateBoolSetting();
    std::cout << "UPDATING Rotation" << std::endl;
}

void AppSettings::coreSelectionMenu() {
    std::cout << "CORE SELECTION..." << std::endl;
    State currentState = cfg.loadState();
    currentState.currentMenuLevel = MenuLevel::APP_SETTINGS;
}

void AppSettings::restartApplication() {
    std::cout << "RESTART..." << std::endl;
}

void AppSettings::quitApplication() {
    std::cout << "QUIT..." << std::endl;
    notifySettingsChange(Configuration::QUIT, "QUIT");
}
void AppSettings::updateCache() {
    std::cout << "UPDATE CACHE ..." << std::endl;
    notifySettingsChange(Configuration::UPDATE_CACHES, "UPDATE_CACHE");
}
void AppSettings::showHelp() {
    std::cout << "SHOW HELP ..." << std::endl;
    notifySettingsChange(Configuration::HELP, "HELP");
}
void AppSettings::showAdvanced() {
    std::cout << "SHOW ADVANCED ..." << std::endl;
    notifySettingsChange(Configuration::ADVANCED, "ADVANCED");
}
void AppSettings::disableAutorun() {
    std::cout << "DISABLE AUTORUN" << std::endl;
    currentValue = "OFF";
    settingsMap[Configuration::AUTORUN].value = currentValue;
    cfg.set(Configuration::AUTORUN_PATH, "");
    cfg.set(Configuration::AUTORUN_SYSTEM, "");
    notifySettingsChange(Configuration::AUTORUN, currentValue);
}

const RomSettings::ListOption& RomSettings::scalingOption() {
    static const ListOption opt = {
        Configuration::SCALING_PREFIX,
        {
            {"fullscreen", "Full Screen"},
            {"core",       "Core Output"},
            {"integer",    "Integer Scale"},
            {"fullheight", "Scale Full Height"}
        },
        "fullscreen",
        "SIMPLERMENU_SCALING"
    };
    return opt;
}

const RomSettings::ListOption& RomSettings::filterOption() {
    static const ListOption opt = {
        Configuration::FILTER_PREFIX,
        {
            {"bicubic",          "Bicubic"},
            {"bilinear",         "Bilinear"},
            {"nearest",          "Nearest"},
            {"software_nearest", "Software Nearest"},
            {"catmull",          "Catmull"},
            {"sharp_bilinear",   "Sharp Bilinear"},
            {"lanczos",          "Lanczos"}
        },
        "nearest",
        "SIMPLERMENU_FILTER"
    };
    return opt;
}

const std::vector<const RomSettings::ListOption*>& RomSettings::listOptions() {
    static const std::vector<const ListOption*> options = { &scalingOption(), &filterOption() };
    return options;
}

std::string RomSettings::getOptionValue(Configuration& cfg, const ListOption& opt,
                                        const std::string& system, const std::string& rom) {
    std::string id = cfg.getOrDefault(getOptionKey(opt, system, rom), opt.defaultId);
    for (const auto& v : opt.values)
        if (v.first == id) return id;
    return opt.defaultId; // unknown value in ini -> default
}

std::string RomSettings::getOptionLabel(const ListOption& opt) {
    std::string id = getOptionValue(cfg, opt, currentSystem, currentRom);
    for (const auto& v : opt.values)
        if (v.first == id) return v.second;
    return id;
}

void RomSettings::updateOption(const ListOption& opt, bool increase) {
    std::string id = getOptionValue(cfg, opt, currentSystem, currentRom);
    int n = opt.values.size();
    int idx = 0;
    for (int i = 0; i < n; i++)
        if (opt.values[i].first == id) idx = i;
    idx = (idx + (increase ? 1 : n - 1)) % n;
    std::cout << "UPDATING " << opt.prefix << " " << opt.values[idx].first << std::endl;
    notifySettingsChange(getOptionKey(opt, currentSystem, currentRom), opt.values[idx].first);
}

bool RomSettings::isAutorun() {
    return cfg.getOrDefault(Configuration::AUTORUN, "OFF") != "OFF"
        && !currentPath.empty()
        && cfg.getOrDefault(Configuration::AUTORUN_PATH, "") == currentPath;
}

void RomSettings::toggleAutorun() {
    std::string value;
    if (isAutorun()) {
        cfg.set(Configuration::AUTORUN_PATH, "");
        cfg.set(Configuration::AUTORUN_SYSTEM, "");
        value = "OFF";
    } else {
        // only one ROM can be autorun: this replaces any previous one
        cfg.set(Configuration::AUTORUN_PATH, currentPath);
        cfg.set(Configuration::AUTORUN_SYSTEM, currentSystem);
        value = currentRom;
    }
    std::cout << "UPDATING AUTORUN: " << value << std::endl;
    notifySettingsChange(Configuration::AUTORUN, value);
}

void RomSettings::updateRomOverclock(bool increase) {
    updateInt(increase, Configuration::ROM_OVERCLOCK, minValue, maxValue, delta);

    settingsMap[Configuration::ROM_OVERCLOCK].value = currentValue;

    std::cout << "UPDATING ROM OVERCLOCK" << std::endl;
}

void RomSettings::updateAutoStart(bool increase) {
    updateBoolSetting();

    settingsMap[Configuration::ROM_AUTOSTART].value = currentValue;

    std::cout << "UPDATING AUTO START" << std::endl;
}

void RomSettings::updateCoreOverride(bool increase) {
    updateListSetting(cores, increase);

    std::cout << "***** co current core: " << currentValue << std::endl;
    std::cout << "***** co previous value: " << settingsMap[currentKey].value << std::endl;

    settingsMap[currentKey].value = currentValue;

    notifySettingsChange(currentKey, currentValue);

    std::cout << "UPDATING CORE OVERRIDE" << std::endl;
}

void SystemSettings::updateCoreOverride(bool increase) {
    updateListSetting(cores, increase);

    std::cout << "***** co current core: " << currentValue << std::endl;
    std::cout << "***** co previous value: " << settingsMap[currentKey].value << std::endl;

    settingsMap[currentKey].value = currentValue;

    notifySettingsChange(currentKey, currentValue);

    std::cout << "UPDATING DEFAULT SYSTEM CORE OVERRIDE" << std::endl;
}
std::string Settings::getCurrentKey() {
    return currentKey;
};

std::string Settings::getCurrentValue() {
    return settingsMap[currentKey].value;
};

void AppSettings::reloadI18nSettings() {
    i18nSettings.clear();

    for (const auto& key : enabledKeys) {

        std::cout << key << std::endl;
        
        if (key.find("APPLICATION.") == 0) {

            size_t pos = key.find_last_of(".");
            
            if (pos != std::string::npos) {
                try {
                    i18nSettings.push_back({i18n.get(key.substr(pos + 1)), 
                                            settingsMap[key].value
                                            });
                } catch (boost::property_tree::ptree_bad_path e) {
                    throw ItemNotFoundException("Language translation not found for " 
                    + key + " in " + i18n.getLang());
                }
            } else {
                throw ItemNotFoundException("Setting key format unknown: " 
                    + key);
            }
        }
    }
}

////////////
// Methods to manage SETTINGS OBSERVERS

void Settings::attach(ISettingsObserver *observer) {
    observers.push_back(observer);
    std::cout << "SettingsObserver added to " << getName() << " object: " << observer->getName() << "\n";
}

void Settings::detach(ISettingsObserver *observer) {
    observers.erase(std::remove(observers.begin(), observers.end(), observer), observers.end());
}

void Settings::notifySettingsChange(const std::string &key, const std::string &value) {
    for (ISettingsObserver *observer : observers) {
        observer->settingsChanged(key, value);
        std::cout << "SettingsObserver " << observer->getName() << " notified by " 
                  << getName() << std::endl;
    }

    // TODO one possible improvement here is not to reload everything but
    //      only the affected value, exception made of the Language System
    //      setting that should trigger the reload call for the SystemSettings
    //      class that doesn't implement the LanguageObserver
    //reloadI18nSettings();
}

/////////
// ILanguageObserver methods

void RomSettings::languageChanged() {

   std::cout << "Reloading system settings labels due to language change" 
            << std::endl;

    //reloadI18nSettings();
}

/////////////////
// ISettingsObserver and ILanguageSubject common methods

std::string AppSettings::getName() {
    return "AppSettings::" + std::to_string((unsigned long long)(void**)this);
}

std::string SystemSettings::getName() {
    return "SystemSettings::" + std::to_string((unsigned long long)(void**)this);
}

std::string RomSettings::getName() {
    return "RomSettings::" + std::to_string((unsigned long long)(void**)this);
}
std::string FilterSystemSettings::getName() {
    return "FilterSystemSettings::" + std::to_string((unsigned long long)(void**)this);
}


//
/////////////