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
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string.hpp>
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>

#include "RenderComponent.h"
#include "Configuration.h"
#include "Theme.h"
#include "FileManager.h"
#include "ControlMapping.h"
#include "Cache.h"
#include "Menu.h"
#include "HelperUtils.h"
#include "Settings.h"
#include "I18n.h"
#include "FavoriteManager.h"
#include "SectionManager.h"
#include "ScriptManager.h"


namespace pt = boost::property_tree;

class Configuration;
class RenderComponent;


class Application : public ISettingsObserver, public ILanguageSubject {
private:
    Menu menu;
    Cache cache;

    TTF_Font* font;
    SDL_Joystick *joystick = nullptr;

    Configuration cfg;
    Theme theme;
    I18n i18n;
    
    AppSettings appSettings;
    SystemSettings systemSettings;
    RomSettings romSettings;
    FilterSystemSettings filterSettings;

    ControlMapping controlMapping;
    RenderComponent renderComponent;

    HelperUtils helper;
    
    FavoritesManager favManager;
    SectionManager sectionManager;

    std::vector<ILanguageObserver *> langObservers;

    State state;

    int currentSettingsIndex = 0;
    int currentSystemSettingsIndex = 0;
    int currentRomSettingsIndex = 0;
    int currentSettingsValue = 0;
    std::vector<std::string> lstUniqueCategories;
    int currentCategory = 0;
    // Pending core override — flushed to disk only on CMD_BACK from ROM_SETTINGS
    bool hasPendingCoreOverride = false;
    std::string pendingCoreOverridePath;
    std::string pendingCoreOverrideValue;

    bool isButtonHeld = false;
    bool isApplicationStarted;
    bool isHelpDisplayed = false; // fullscreen help image shown, closed with START

    // ROM search (button Y): global from sections/systems, per system from a ROM list
    // Folder view of the ROM list (APPLICATION.folderView): ROMs stored in sub folders
    // ("folder/file" titles) are displayed as folders that can be opened
    struct FolderEntry {
        bool isFolder;
        std::string name;   // folder name or ROM file name
        int romIndex;       // index in the system ROM list, -1 for a folder
    };
    std::vector<FolderEntry> folderEntries;
    std::string currentFolder;             // "" = system root, else "a" or "a/b"
    int folderIndex = 0;                   // selected entry
    int folderSystemIndex = -1;            // system the entries were built for, -1 = rebuild
    bool folderEntriesDirty = true;

    bool isFolderViewActive();
    void syncFolderView();
    void buildFolderEntries();
    void openFolderAtRom(int romIndex);
    void openFolderRoot();
    bool handleFolderView(ControlMap cmd);

    // Advanced window (Settings > Advanced): scripts from advanced.json
    ScriptManager scriptManager;
    int advancedIndex = 0;                 // selected script
    std::string advancedTitle;             // name of the script displayed
    std::vector<std::string> advancedLines;// wrapped output of the last script
    int advancedScroll = 0;
    int advancedVisibleLines = 1;          // returned by the renderer, used for paging

    void openAdvanced();
    void runAdvancedScript();
    void handleAdvanced(ControlMap cmd);
    void drawAdvanced();

    bool inSearchResults = false;          // menu currently holds the search results
    std::string searchScope;               // system searched, empty = all systems
    std::string searchQuery;
    int searchRow = 0;                     // selected key on the keyboard
    int searchCol = 0;
    std::vector<Rom> searchSource;         // ROMs searched in
    std::vector<Rom> searchResults;        // ROMs matching searchQuery (updated live)
    Menu savedMenu;                        // menu and state before the search, restored on exit
    State savedState;

    static const std::vector<std::vector<std::string>>& searchKeyboard();
    void openSearch(bool global);
    void handleSearchKeyboard(ControlMap cmd);
    void updateSearchResults();
    void showSearchResults();
    void closeSearch();
    void drawSearchKeyboard();
    std::string tr(const std::string& key, const std::string& fallback);
    SDL_Event lastHeldEvent;
    unsigned int repeatStartTime;
    unsigned int repeatInterval;
    Uint32 lastInputTime;

    void loadCache(bool force = false);

    std::vector<CachedMenuItem> populateCache();
    
    void populateMenu(Menu& menu, std::string& category);
    void populateMenu(Menu& menu);
    // Fill the menu from a State::menuSource and remember it in the state
    void loadMenuSource(const std::string& source);
    // Keep the state indexes inside the current menu
    void checkMenuIndexes();

public:
    Application();
    Application(const std::string& szBasePath, const std::string& szStateFile);
    // ~Application();

    void drawCurrentState();

    void handleCommand(ControlMap cmd);

    void run();

    void print_list();
    
    void launchRom();
    void launchRom(const std::string& systemName, const std::string& romName, const std::string& romPath);
    void checkAutorun();

    // Charging screen: shown at boot when the charger is plugged, until START is pressed.
    // The screen is turned off quickly and the CPU governor set to powersave meanwhile.
    bool isChargingScreen = false;
    bool checkChargingScreen();
    void exitChargingScreen();
    // Charger unplugged while on the charging screen: switch the console off
    Uint32 chargerCheckTimer = 0;
    int chargerUnpluggedCount = 0;
    void checkChargerUnplugged();
    void shutdownConsole();

    bool isInteger(const std::string &s);

    /**
     * ISettingsObserver methods
    */
    void settingsChanged(const std::string &key, const std::string &value) override;

    /**
     * ILanguageSubject methods
     */
    void attach(ILanguageObserver *observer) override;
    void detach(ILanguageObserver *observer) override;
    void notifyLanguageChange() override;

    /**
     * ISettingsObserver and ILanguageSubject common methods 
     */
    std::string getName() override;

};
