#pragma once

#include <string>
#include <vector>
#include <algorithm>
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <SDL/SDL_image.h>
#include <iostream>
#include "Configuration.h"
#include "Theme.h"
#include "HelperUtils.h"
#include "Settings.h"
#include "Menu.h"
#include "FavoriteManager.h"
#include "SectionManager.h"

class RenderComponent {
private:
    SDL_Surface* screen;
    TTF_Font* font = nullptr;
    TTF_Font* settingsFont = nullptr;
    TTF_Font* titleFont = nullptr;
    TTF_Font* batteryPercentFont = nullptr;
    int batteryPercent = -1;
    Uint32 batteryPercentTimer = 0;

    Configuration& cfg;
    Theme& theme;
    FavoritesManager& fav;

    HelperUtils helper;
    SDL_Surface* thumbnail = nullptr;
    SDL_Surface* tmpThumbnail = nullptr;
    SDL_Surface* background = nullptr;
    SDL_Surface* favoritePicture = nullptr;
    SDL_Surface* battSurface = nullptr;
    std::string  lastBattImage;
    int          lastBattLevel = -1;
    Uint32       battTimer = 0;
    int          battLevel = 0;
    bool         battCharging = false;

    std::string lastLoadedBackground;
    int lastRom = -1;

    // Next time an animation needs a redraw (0 = none), see redrawTime()
    Uint32 nextRedrawTime = 0;
    void requestRedrawAt(Uint32 t) { if (nextRedrawTime == 0 || t < nextRedrawTime) nextRedrawTime = t; }
    // ROM list item backgrounds, loaded once per path
    std::string romListBgPath, romListBgSelPath;
    SDL_Surface* romListBg = nullptr;
    SDL_Surface* romListBgSel = nullptr;
    // Text scroll
    int scrollPixelPosition = 0;
    std::string scrollTitle;   // selected title the scroll position belongs to
    int scrollRomIndex = -1;
    Uint32 scrollEndTime = 0;
    Uint32 selectTime = 0;
    int titleWidth = 0;
    static const Uint32 SCROLL_TIMEOUT = 2000;
    static const Uint32 SCROLL_SPEED = 600;
    static const Uint32 END_SCROLL_PAUSE = 3000;

    int screenHeight;
    int screenWidth;

    std::string currentBackgroundPath;

    // Fullscreen image (help screen, etc.) - cached to avoid reloading each frame
    SDL_Surface* fullScreenImage = nullptr;
    std::string  lastFullScreenImagePath;

    static std::unordered_map<std::string, std::string> aliasMap;

    SDL_Surface* resizeImg(SDL_Surface* loadedSurface, int w, int h)
    {
        SDL_Surface* ret;
        if (loadedSurface->w != w || loadedSurface->h != h) 
        {   
            SDL_Surface* formatted = SDL_DisplayFormatAlpha(loadedSurface);
            SDL_FreeSurface(loadedSurface); 
            loadedSurface = nullptr;

            SDL_Rect dest = {0, 0, w, h};
            SDL_Surface* temp = SDL_CreateRGBSurface(
            SDL_SWSURFACE,        // surface logicielle
            w,
            h,
            formatted->format->BitsPerPixel,
            formatted->format->Rmask,
            formatted->format->Gmask,
            formatted->format->Bmask,
            formatted->format->Amask
            );
            SDL_SoftStretch(formatted, NULL, temp, &dest);
            SDL_FreeSurface(formatted); 
            formatted = nullptr;
            ret = SDL_DisplayFormatAlpha(temp);
            SDL_FreeSurface(temp);
            temp = nullptr;
        }
        else
        {
            ret = SDL_DisplayFormatAlpha(loadedSurface);
            SDL_FreeSurface(loadedSurface);       
            loadedSurface = nullptr;     
        }
        return ret;
    }
    // Common method to render text on screen
    void renderText(const std::string& text, Sint16 x, Sint16 y, SDL_Color color, int align = 0) {
       
        SDL_Surface* rawTextSurface = TTF_RenderUTF8_Blended(font, text.c_str(), color);
        if (!rawTextSurface) {
            // Handle the error, e.g., print an error message
            return;
        }

        // Convert the surface to the display format while preserving alpha
        SDL_Surface* textSurface = SDL_DisplayFormatAlpha(rawTextSurface);
        SDL_FreeSurface(rawTextSurface);  // Free the original surface

        if (!textSurface) {
            // Handle the error, e.g., print an error message
            return;
        }

        SDL_Rect destRect;

        switch(align) {
            case 1:
                destRect.x = x - textSurface->w / 2;
                destRect.y = y - textSurface->h / 2;
                break;
            case 2:
                destRect.x = x - textSurface->w;
                destRect.y = y - textSurface->h / 2;
                break;
            case 0:
            default:
                destRect.x = x;
                destRect.y = y - textSurface->h / 2;
                break;
        }


        SDL_Rect position = {x, y, 0, 0};  // Assuming width and height are determined by the textSurface
        SDL_BlitSurface(textSurface, NULL, screen, &destRect);

        SDL_FreeSurface(textSurface);  // Free the converted surface
        textSurface = nullptr;
    }
      // Common method to render text on screen
    void renderText(const std::string& text, const std::string& font_path, int fontsize, Sint16 x, Sint16 y, SDL_Color color, int align = 0) 
    {
        TTF_Font* f = TTF_OpenFont((cfg.getThemePath() + font_path).c_str(), fontsize);
        if(f == nullptr)
        {
            //fallback to standard renderText
            renderText(text,x,y,color,align);
            return;
        }
        SDL_Surface* rawTextSurface = TTF_RenderUTF8_Blended(f, text.c_str(), color);
        if (!rawTextSurface) {
            // Handle the error, e.g., print an error message
            return;
        }

        // Convert the surface to the display format while preserving alpha
        SDL_Surface* textSurface = SDL_DisplayFormatAlpha(rawTextSurface);
        SDL_FreeSurface(rawTextSurface);  // Free the original surface

        if (!textSurface) {
            // Handle the error, e.g., print an error message
            return;
        }

        SDL_Rect destRect;

        switch(align) {
            case 1:
                destRect.x = x - textSurface->w / 2;
                destRect.y = y - textSurface->h / 2;
                break;
            case 2:
                destRect.x = x - textSurface->w;
                destRect.y = y - textSurface->h / 2;
                break;
            case 0:
            default:
                destRect.x = x;
                destRect.y = y - textSurface->h / 2;
                break;
        }


        SDL_Rect position = {x, y, 0, 0};  // Assuming width and height are determined by the textSurface
        SDL_BlitSurface(textSurface, NULL, screen, &destRect);

        TTF_CloseFont(f);
        f = nullptr;
        SDL_FreeSurface(textSurface);  // Free the converted surface
        textSurface = nullptr;
    }
    void renderText(const std::string& text, TTF_Font* f, Sint16 x, Sint16 y, SDL_Color color, int align = 0) 
    {
        if(f == nullptr)
        {
            //fallback to standard renderText
            renderText(text,x,y,color,align);
            return;
        }
        SDL_Surface* rawTextSurface = TTF_RenderUTF8_Blended(f, text.c_str(), color);
        if (!rawTextSurface) {
            // Handle the error, e.g., print an error message
            return;
        }

        // Convert the surface to the display format while preserving alpha
        SDL_Surface* textSurface = SDL_DisplayFormatAlpha(rawTextSurface);
        SDL_FreeSurface(rawTextSurface);  // Free the original surface

        if (!textSurface) {
            // Handle the error, e.g., print an error message
            return;
        }

        SDL_Rect destRect;

        switch(align) {
            case 1:
                destRect.x = x - textSurface->w / 2;
                destRect.y = y - textSurface->h / 2;
                break;
            case 2:
                destRect.x = x - textSurface->w;
                destRect.y = y - textSurface->h / 2;
                break;
            case 0:
            default:
                destRect.x = x;
                destRect.y = y - textSurface->h / 2;
                break;
        }


        SDL_Rect position = {x, y, 0, 0};  // Assuming width and height are determined by the textSurface
        SDL_BlitSurface(textSurface, NULL, screen, &destRect);

        SDL_FreeSurface(textSurface);  // Free the converted surface
        textSurface = nullptr;
    }
    
    std::vector<std::string> wrapText(const std::string& text)
    {
        std::vector<std::string> result;
        std::string line, word;


        for (size_t i = 0; i < text.size(); i++)
        {
            char c = text[i];

            // CRLF handling
            if (c == '\r') continue;

            if (c == '\n')
            {
                if (!word.empty())
                {
                    result.push_back(word);
                    word = std::string();
                }
                continue;
            }

            word += c;
        }

        if (!word.empty())
            line += word;

        if (!line.empty())
            result.push_back(line);

        return result;
    }

    void old_setBackground(const std::string& backgroundPath) {
        SDL_Surface* loadedSurface = IMG_Load(backgroundPath.c_str());
        if (!loadedSurface) {
            std::cerr << "Failed to load background: " << IMG_GetError() << std::endl;
            return;
        }

        // Free the old background surface if it exists
        if (background) {
            //SDL_FreeSurface(background);
	    background = nullptr;
        }

        background = SDL_DisplayFormat(loadedSurface);
        SDL_FreeSurface(loadedSurface);

        if (!background) {
            std::cerr << "Failed to convert background format: " << IMG_GetError() << std::endl;
            return;
        }

        SDL_BlitSurface(background, NULL, screen, NULL);
    }

    void  setBackground(const std::string& backgroundPath) {
        if (background) {
            SDL_FreeSurface(background);
            background = nullptr;
        }
        lastLoadedBackground = backgroundPath;
        SDL_Surface* loadedSurface = IMG_Load(backgroundPath.c_str());
        if(loadedSurface) {
            //std::cerr << "SCREEN X:" << screen->w << " Y:"<<screen->h << " BACKGROUND X:" << loadedSurface->w << " Y:" << loadedSurface->h << std::endl;
            //resize background picture if not matching screen size
            if (loadedSurface->w != screen->w || loadedSurface->h != screen->h) 
            {
                SDL_Surface* formatted = SDL_DisplayFormat(loadedSurface);
                SDL_FreeSurface(loadedSurface); 
                loadedSurface = nullptr;

                SDL_Rect dest = {0, 0, screen->w, screen->h};
                SDL_Surface* temp = SDL_CreateRGBSurface(
                SDL_SWSURFACE,        // surface logicielle
                screen->w,
                screen->h,
                screen->format->BitsPerPixel,
                screen->format->Rmask,
                screen->format->Gmask,
                screen->format->Bmask,
                screen->format->Amask
                );
                SDL_SoftStretch(formatted, NULL, temp, &dest);
                SDL_FreeSurface(formatted); 
                formatted = nullptr;
                background = SDL_DisplayFormat(temp);
                SDL_FreeSurface(temp);
                temp = nullptr;
            }
            else {
                background = SDL_DisplayFormat(loadedSurface);
                SDL_FreeSurface(loadedSurface);       
                loadedSurface = nullptr;     
            }
            //std::cerr << "NOW SCREEN X:" << screen->w << " Y:"<<screen->h << " BACKGROUND X:" << loadedSurface->w << " Y:" << loadedSurface->h << std::endl;
        }
        if (!background) {
            std::cerr << "Failed to load background: " << IMG_GetError() << std::endl;
        }
    }

    void clearScreen() {
        SDL_FillRect(screen, nullptr, SDL_MapRGB(screen->format, 0, 0, 0));  // Filling with black
    }

public:

    RenderComponent(Configuration& cfg, Theme& theme, FavoritesManager& fav);
    ~RenderComponent(); // If needed

    // Animations (title scroll): time of the next redraw they need, 0 = none.
    // Cleared before each frame, set again by the drawing code.
    Uint32 redrawTime() const { return nextRedrawTime; }
    void clearRedrawTime() { nextRedrawTime = 0; }

    void resetValues() {
        lastLoadedBackground = "";
        lastRom = -1;
        scrollRomIndex = -1;
        selectTime = SDL_GetTicks();
        scrollPixelPosition = 0;
        scrollEndTime = 0;
        thumbnail = nullptr;
    }

    void loadMainFont() {
        std::string fontpath = cfg.getThemePath() + theme.getValue(Configuration::THEME_FONT);
        TTF_Font* newFont = TTF_OpenFont(fontpath.c_str(),theme.getIntValue("GENERAL.font_size"));
        if (!newFont) {
            // keep the previous font, if any
            std::cerr << "Failed to load font " << fontpath << ": " << TTF_GetError() << std::endl;
            return;
        }
        if (font)
            TTF_CloseFont(font);
        font = newFont;
        TTF_SetFontHinting(font, TTF_HINTING_NORMAL);  // or TTF_HINTING_LIGHT, TTF_HINTING_MONO, TTF_HINTING_NONE
        TTF_SetFontKerning(font, 1); // 1 to enable, 0 to disable
    }

    // Theme changed: drop what was cached from the previous one.
    // Everything except the main font is reloaded on the next draw.
    void reloadThemeResources() {
        loadMainFont();
        if (settingsFont) { TTF_CloseFont(settingsFont); settingsFont = nullptr; }
        if (titleFont) { TTF_CloseFont(titleFont); titleFont = nullptr; }
        if (batteryPercentFont) { TTF_CloseFont(batteryPercentFont); batteryPercentFont = nullptr; }
        if (favoritePicture) { SDL_FreeSurface(favoritePicture); favoritePicture = nullptr; }
    }

    void initialize() {

        screen = SDL_SetVideoMode(screenWidth, screenHeight,
            cfg.getInt(Configuration::SCREEN_DEPTH),
#ifndef TRIPLE_BUFFER
            SDL_HWSURFACE | SDL_DOUBLEBUF);
#else
            SDL_HWSURFACE | SDL_TRIPLEBUF);
#endif

        if (!screen) {
            std::cerr << "Unable to set video mode: " << SDL_GetError() << std::endl;
            SDL_Quit();
            exit(1);
        }

        if (TTF_Init() == -1) {
            std::cerr << "Unable to initialize TTF: " << TTF_GetError() << std::endl;
            SDL_Quit();
            exit(1);
        }
        loadMainFont();

        // Enable keyboard repeat (only for keys, not for buttons)
        SDL_EnableKeyRepeat(SDL_DEFAULT_REPEAT_DELAY, SDL_DEFAULT_REPEAT_INTERVAL);

        SDL_ShowCursor(SDL_DISABLE);
    }

    void drawSection(const std::string& name, int numSystems);
    void drawSystem(const std::string& name, const std::string& path, int numRoms);
    void drawRomList(const std::string& systemName, const std::vector<std::pair<std::string, std::string>>& romData, int currentRomIndex);
    void drawSettingsMenu(const std::string& settingsTitle, const std::vector<Settings::I18nSetting>& settingList, int currentSettingIndex);
    void drawAppSettings(const std::string& settingsTitle, std::vector<Settings::I18nSetting> settingList, int currentSettingIndex);
    void drawSystemSettings(const std::string& settingsTitle, std::vector<Settings::I18nSetting> settingList, int currentSettingIndex);
    void drawRomSettings(const std::string& settingsTitle, std::vector<Settings::I18nSetting> settingList, int currentSettingIndex);
    void loadThumbnail(const std::string& romPath);
    void printFPS(int fps);
    void printBattery();
    // Battery percentage in big characters, at the bottom of the screen (charging screen)
    void drawBatteryPercent();
    void loadAliases();
    void drawMessage(const std::string& msg);
    void drawHelp();
    bool drawFullScreenImage(const std::string& imagePath);
    // Text output window (Advanced scripts): lines must be wrapped with wrapTextLines()
    // Returns the number of lines visible on screen
    int drawTextScreen(const std::string& title, const std::vector<std::string>& lines,
                       int firstLine, const std::string& footer);
    std::vector<std::string> wrapTextLines(const std::vector<std::string>& lines);
    void drawSearchKeyboard(const std::string& title, const std::string& query,
                            const std::vector<std::vector<std::string>>& keys, int selRow, int selCol,
                            const std::string& info, const std::string& hint);
    void freeFullScreenImage();
    std::string getAlias(const std::string& title);
    void drawSystemGrid(std::vector<System> listSystems, int selected, int numRoms);
    void drawSectionGrid(std::vector<SectionItem> listSections, int selected);
    void update();

    void setScreenSize(int screenWidth, int screenHeight)
    {
        this->screenWidth = screenWidth;
        this->screenHeight = screenHeight;
    }
};
