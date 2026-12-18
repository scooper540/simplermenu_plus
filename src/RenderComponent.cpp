#include <string>
#include <vector>
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <SDL/SDL_image.h>
#include <boost/filesystem.hpp>
//#include <SDL/SDL_gfxPrimitives.h>
//#include <SDL/SDL_rotozoom.h>
#include <SDL/SDL_image.h>
#include <fstream>

#include "RenderComponent.h"
#include "Configuration.h"

std::unordered_map<std::string, std::string> RenderComponent::aliasMap;

RenderComponent::RenderComponent(Configuration& cfg, Theme& theme, FavoritesManager& fav) 
    : cfg(cfg), theme(theme), fav(fav) {

    lastLoadedBackground = "";
    lastRom = -1;
    // Implementation
    loadAliases();
}

RenderComponent::~RenderComponent() {
    freeFullScreenImage();
    if(background) {
        SDL_FreeSurface(background);
    }
    if(thumbnail) {
        SDL_FreeSurface(thumbnail);
    }
    if(tmpThumbnail) {
        SDL_FreeSurface(tmpThumbnail);
    }
    if(favoritePicture) {
        SDL_FreeSurface(favoritePicture);
    }
    if(font) {
        TTF_CloseFont(font);
    }
    if(battSurface) {
        SDL_FreeSurface(battSurface);
    }
    if(screen) {
        SDL_FreeSurface(screen);
    }
    if(titleFont)
        TTF_CloseFont(titleFont);
    if(batteryPercentFont)
        TTF_CloseFont(batteryPercentFont);
    if(romListBg)
        SDL_FreeSurface(romListBg);
    if(romListBgSel)
        SDL_FreeSurface(romListBgSel);
    if(settingsFont)
        TTF_CloseFont(settingsFont);
    // Implementation
}
void RenderComponent::drawSectionGrid(std::vector<SectionItem> listSections, int selected) 
{    
    int col = theme.getIntValue(Configuration::SECTION_GRID_COL_COUNT);
    int row = theme.getIntValue(Configuration::SECTION_GRID_ROW_COUNT);
    SDL_Color textColor = theme.getColor(Configuration::SECTION_GRID_TEXT_SYSTEM_COLOR);
    SDL_Color selectedColor = theme.getColor(Configuration::SECTION_GRID_TEXT_SYSTEM_COLOR_SELECTED);
    std::string bg_item = theme.getValue(Configuration::SECTION_GRID_IMG_BG);

    std::string backgroundPath = theme.getValue(Configuration::SECTION_GRID_IMG_BACKGROUND);
    std::string bg_item_selected = theme.getValue(Configuration::SECTION_GRID_IMG_BG_SELECTED); 
    int img_w = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_W);
    int img_h = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_H);
    int bg_w = theme.getIntValue(Configuration::SECTION_GRID_IMG_BG_W);
    int bg_h = theme.getIntValue(Configuration::SECTION_GRID_IMG_BG_H);
    int start_x = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_START_X);
    int start_y = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_START_Y);
    int increment_col = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_INCREMENT_COL);
    int increment_row = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_INCREMENT_ROW);
    
    int img_x = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_X);
    int img_y = theme.getIntValue(Configuration::SECTION_GRID_IMG_SYSTEM_Y);
    int text_x = theme.getIntValue(Configuration::SECTION_GRID_TEXT_SYSTEM_X);
    int text_y = theme.getIntValue(Configuration::SECTION_GRID_TEXT_SYSTEM_Y);


    std::string font_path = cfg.getThemePath() + theme.getValue(Configuration::SECTION_GRID_TEXT_SYSTEM_FONT_PATH); 
    int font_size = theme.getIntValue(Configuration::SECTION_GRID_TEXT_SYSTEM_FONT_SIZE);

    //background
    if(backgroundPath != "NOT FOUND")
    {
        backgroundPath = cfg.getThemePath() +backgroundPath;
        if (background == nullptr || lastLoadedBackground != backgroundPath) 
        {
       	    setBackground(backgroundPath);
    	}
    	SDL_BlitSurface(background, NULL, screen, NULL);
    } 
    else 
    {
        clearScreen(); 
    }


    TTF_Font* font = TTF_OpenFont(font_path.c_str(),font_size);
    SDL_Surface *bg = nullptr, *bg_selected=nullptr;
    if(bg_item != "NOT FOUND")
    {
        bg_item = cfg.getThemePath() + bg_item; 
        bg = IMG_Load(bg_item.c_str());
    }
    if(bg_item_selected != "NOT FOUND")
    {
        bg_item_selected = cfg.getThemePath() + bg_item_selected;
        bg_selected = IMG_Load(bg_item_selected.c_str());
    }
    //resize if needed
    if(bg)
        bg = resizeImg(bg, bg_w, bg_h);
    if(bg_selected)
        bg_selected = resizeImg(bg_selected, bg_w, bg_h);


    //find system page to display
    int itemsPerPage = row * col;
    int page = selected / itemsPerPage;
    int firstIndex = page * itemsPerPage;
    int lastIndex = std::min(firstIndex + itemsPerPage,
                         (int)listSections.size());
    for(int i=0; i< row;i++)
    {
        for(int j=0; j<col;j++)
        {
            int index= firstIndex + i * col + j;
            if(index >= listSections.size())
                break;
            SDL_Rect destRect = {start_x + increment_col * j, start_y + increment_row*i, 0, 0}; 
            //blitbackgrond
            if(index == selected)
            {
                if(bg_selected)
                    SDL_BlitSurface(bg_selected, NULL, screen, &destRect);
            }
            else if(bg)
                SDL_BlitSurface(bg, NULL, screen, &destRect);
                        
            //get related image
            std::string sImg = theme.getValue("SECTION_" + listSections[index].name +".logo");
            if(sImg != "NOT FOUND")
            {
                sImg = cfg.getThemePath() + sImg;
                SDL_Surface* systemImg = IMG_Load(sImg.c_str());
                if(systemImg)
                {
                    systemImg = resizeImg(systemImg, img_w, img_h);
                    
                    destRect.x += img_x;
                    destRect.y += img_y;
                    destRect.w = destRect.h = 0;
                    SDL_BlitSurface(systemImg, NULL, screen, &destRect);
                    SDL_FreeSurface(systemImg);
                    systemImg=nullptr; 
                } 
            }
            else
            {
                std::string sImg = "NOT FOUND";
                if(index == selected)
                    sImg = theme.getValue("SECTION_" + listSections[index].name +".logo_selected");
                else
                    sImg = theme.getValue("SECTION_" + listSections[index].name +".logo_unselected");
                
                if(sImg != "NOT FOUND")
                {
                    sImg = cfg.getThemePath() + sImg;
                    SDL_Surface* systemImg = IMG_Load(sImg.c_str());
                    if(systemImg)
                    {
                        systemImg = resizeImg(systemImg, bg_w, bg_h);
                        
                        //destRect.x += img_x;
                        //destRect.y += img_y;
                        //destRect.w = destRect.h = 0;
                        SDL_BlitSurface(systemImg, NULL, screen, &destRect);
                        SDL_FreeSurface(systemImg);
                        systemImg=nullptr; 
                    } 
                }
            }
            std::string sSectionName = theme.getValue("SECTION_" + listSections[index].name + ".name");
            if(sSectionName == "NOT FOUND")
                sSectionName = listSections[index].name;
            renderText(sSectionName, font, text_x + start_x + increment_col*j, text_y + start_y + increment_row*i, selected == index ? selectedColor: textColor, 1);
        }
    }
    if(font != nullptr)
    {
        TTF_CloseFont(font);
        font=nullptr;
    }
    if(bg !=nullptr)
    {
        SDL_FreeSurface(bg);
        bg=nullptr;
    }
    if(bg_selected !=nullptr)
    {
        SDL_FreeSurface(bg_selected);
        bg_selected=nullptr;
    }   
}


void RenderComponent::drawSystemGrid(std::vector<System> listSystems, int selected, int numRoms) 
{    
    int col = theme.getIntValue(Configuration::THEME_GRID_COL_COUNT);
    int row = theme.getIntValue(Configuration::THEME_GRID_ROW_COUNT);
    SDL_Color textColor = theme.getColor(Configuration::THEME_GRID_TEXT_SYSTEM_COLOR);
    SDL_Color selectedColor = theme.getColor(Configuration::THEME_GRID_TEXT_SYSTEM_COLOR_SELECTED);
    std::string bg_item = theme.getValue(Configuration::THEME_GRID_IMG_BG);

    std::string backgroundPath = theme.getValue(Configuration::THEME_GRID_IMG_BACKGROUND);
    std::string bg_item_selected = theme.getValue(Configuration::THEME_GRID_IMG_BG_SELECTED); 
    int img_w = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_W);
    int img_h = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_H);
    int bg_w = theme.getIntValue(Configuration::THEME_GRID_IMG_BG_W);
    int bg_h = theme.getIntValue(Configuration::THEME_GRID_IMG_BG_H);
    int start_x = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_START_X);
    int start_y = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_START_Y);
    int increment_col = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_INCREMENT_COL);
    int increment_row = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_INCREMENT_ROW);
    
    int img_x = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_X);
    int img_y = theme.getIntValue(Configuration::THEME_GRID_IMG_SYSTEM_Y);
    int text_x = theme.getIntValue(Configuration::THEME_GRID_TEXT_SYSTEM_X);
    int text_y = theme.getIntValue(Configuration::THEME_GRID_TEXT_SYSTEM_Y);


    std::string font_path = cfg.getThemePath() + theme.getValue(Configuration::THEME_GRID_TEXT_SYSTEM_FONT_PATH); 
    int font_size = theme.getIntValue(Configuration::THEME_GRID_TEXT_SYSTEM_FONT_SIZE);

    //background
    if(backgroundPath != "NOT FOUND")
    {
        backgroundPath = cfg.getThemePath() + backgroundPath;
        if (background == nullptr || lastLoadedBackground != backgroundPath) 
        {
       	    setBackground(backgroundPath);
    	}
    	SDL_BlitSurface(background, NULL, screen, NULL);
    } 
    else 
    {
        clearScreen(); 
    }


    TTF_Font* font = TTF_OpenFont(font_path.c_str(),font_size);
    SDL_Surface *bg = nullptr, *bg_selected=nullptr;
    if(bg_item != "NOT FOUND")
    {
        bg_item = cfg.getThemePath() + bg_item; 
        bg = IMG_Load(bg_item.c_str());
    }
    if(bg_item_selected != "NOT FOUND")
    {
        bg_item_selected = cfg.getThemePath() + bg_item_selected;
        bg_selected = IMG_Load(bg_item_selected.c_str());
    }
    //resize if needed
    if(bg)
        bg = resizeImg(bg, bg_w, bg_h);
    if(bg_selected)
        bg_selected = resizeImg(bg_selected, bg_w, bg_h);


    //find system page to display
    int itemsPerPage = row * col;
    int page = selected / itemsPerPage;
    int firstIndex = page * itemsPerPage;
    int lastIndex = std::min(firstIndex + itemsPerPage,
                         (int)listSystems.size());
    for(int i=0; i< row;i++)
    {
        for(int j=0; j<col;j++)
        {
            int index= firstIndex + i * col + j;
            if(index >= listSystems.size())
                break;
            SDL_Rect destRect = {start_x + increment_col * j, start_y + increment_row*i, 0, 0}; 
            //blitbackgrond
            if(index == selected)
            {
                if(bg_selected)
                    SDL_BlitSurface(bg_selected, NULL, screen, &destRect);
            }
            else if(bg)
                SDL_BlitSurface(bg, NULL, screen, &destRect);
                        
            //get related image
            std::string sImg =theme.getValue(listSystems[index].getTitle()+".logo");
            if(sImg != "NOT FOUND")
            {
                sImg =  cfg.getThemePath() + sImg;
                SDL_Surface* systemImg = IMG_Load(sImg.c_str());
                if(systemImg)
                {
                    systemImg = resizeImg(systemImg, img_w, img_h);
                    
                    destRect.x += img_x;
                    destRect.y += img_y;
                    destRect.w = destRect.h = 0;
                    SDL_BlitSurface(systemImg, NULL, screen, &destRect);
                    SDL_FreeSurface(systemImg);
                    systemImg=nullptr; 
                } 
            }
            else
            {
                std::string sImg = "NOT FOUND";
                if(index == selected)
                    sImg = theme.getValue(listSystems[index].getTitle()+".logo_selected");
                else
                    sImg = theme.getValue(listSystems[index].getTitle()+".logo_unselected");
                
                if(sImg != "NOT FOUND")
                {
                    sImg = cfg.getThemePath() + sImg;
                    SDL_Surface* systemImg = IMG_Load(sImg.c_str());
                    if(systemImg)
                    {
                        systemImg = resizeImg(systemImg, bg_w, bg_h);
                        
                        //destRect.x += img_x;
                        //destRect.y += img_y;
                        //destRect.w = destRect.h = 0;
                        SDL_BlitSurface(systemImg, NULL, screen, &destRect);
                        SDL_FreeSurface(systemImg);
                        systemImg=nullptr; 
                    } 
                }
            }
            renderText(theme.getValue(listSystems[index].getTitle() + ".name"), font, text_x + start_x + increment_col*j, text_y + start_y + increment_row*i, selected == index ? selectedColor: textColor, 1);
        }
    }
    if(font != nullptr)
    {
        TTF_CloseFont(font);
        font=nullptr;
    }
    if(bg !=nullptr)
    {
        SDL_FreeSurface(bg);
        bg=nullptr;
    }
    if(bg_selected !=nullptr)
    {
        SDL_FreeSurface(bg_selected);
        bg_selected=nullptr;
    }        
}


void RenderComponent::drawSystem(const std::string& name, const std::string& path, int numRoms) {
    std::string backgroundPath = cfg.getThemePath() + theme.getValue(name + ".logo");

    if(theme.getValue(name + ".logo") != "NOT FOUND") {
	    if (background == nullptr || lastLoadedBackground != backgroundPath) {
       	    setBackground(backgroundPath);
    	}
    	SDL_BlitSurface(background, NULL, screen, NULL);
    } else {
        clearScreen();
        renderText(name, screenWidth / 2 , screenHeight / 2 , {255, 255, 255}, 1); 
    }

    // As before, determine x, y positions and styles
    //renderText(name, 50, 50, {255, 255, 255}); 
    //renderText(path, 50, 100, {200, 200, 200}); 

    if(theme.getIntValue(Configuration::DISPLAY_GAME_COUNT) == 1 ) {
        int x = theme.getIntValue(Configuration::GAME_COUNT_X);
        int y = theme.getIntValue(Configuration::GAME_COUNT_Y);
        SDL_Color color = theme.getColor(Configuration::GAME_COUNT_FONT_COLOR);
        renderText(std::to_string(numRoms) + (numRoms == 1 ? " GAME" : " GAMES"), x, y, color, theme.getIntValue(Configuration::GAME_COUNT_ALIGNMENT));
    }

}

void RenderComponent::drawRomList(const std::string& systemName, const std::vector<std::pair<std::string, std::string>>& romData, int currentRomIndex) {

    std::string backgroundPath =  theme.getValue(Configuration::THEME_BACKGROUND);
    if(backgroundPath != "NOT FOUND")
    {
        backgroundPath = cfg.getThemePath() + backgroundPath; 
        if (background == nullptr || lastLoadedBackground != backgroundPath) 
        {
            setBackground(backgroundPath);
        }
        SDL_BlitSurface(background, NULL, screen, NULL);
    }
    // Set rom list starting position and item separation
    int startX = theme.getIntValue(Configuration::GAME_LIST_X);
    int startY = theme.getIntValue(Configuration::GAME_LIST_Y);
    int startX_offset = theme.getIntValue(Configuration::GAME_LIST_TEXT_ITEM_OFFSET_X);
    int startY_offset = theme.getIntValue(Configuration::GAME_LIST_TEXT_ITEM_OFFSET_Y);
    int stepY = theme.getIntValue(Configuration::ITEMS_SEPARATION);

    int itemsPerPage = theme.getIntValue(Configuration::ITEMS);

    // Calculate number of pages FIXME: move that to the constructor
    int total_pages = (romData.size() + itemsPerPage - 1)/ itemsPerPage;

    int currentPage = currentRomIndex / itemsPerPage;
    int startIndex = currentPage * itemsPerPage;
    int endIndex = std::min<int>(startIndex + itemsPerPage, romData.size());

    //get background item non selected and selected if exsting
    // (loaded again only when the theme path changes, not at each frame)
    auto loadItemBg = [&](const std::string& key, std::string& lastPath, SDL_Surface*& surface) {
        std::string item = theme.getValue(key);
        std::string path = (item == "NOT FOUND") ? "" : cfg.getThemePath() + item;
        if (path == lastPath)
            return;
        lastPath = path;
        if (surface) { SDL_FreeSurface(surface); surface = nullptr; }
        if (path.empty())
            return;
        surface = IMG_Load(path.c_str());
        if (surface)
            surface = resizeImg(surface, theme.getIntValue(Configuration::GAME_LIST_BG_ITEM_W),
                                         theme.getIntValue(Configuration::GAME_LIST_BG_ITEM_H));
    };
    loadItemBg(Configuration::GAME_LIST_BG_ITEM, romListBgPath, romListBg);
    loadItemBg(Configuration::GAME_LIST_BG_ITEM_SELECTED, romListBgSelPath, romListBgSel);
    SDL_Surface* bg = romListBg;
    SDL_Surface* bg_sel = romListBgSel;
    // for (int i = 0; i < theme.getIntValue(Configuration::ITEMS); i++) {
    for (int i = startIndex; i < endIndex; i++) {
        SDL_Color color = (i == currentRomIndex) ? 
            theme.getColor(Configuration::ROM_SEL_ITEM_FONT_COLOR) :
            theme.getColor(Configuration::ROM_ITEMS_FONT_COLOR);
        std::string alias = getAlias(romData[i].first);

        // Determine text width
        SDL_Surface* textSurface = TTF_RenderUTF8_Blended(font, alias.c_str(), color);
        int titleWidth = textSurface->w;

        // TODO replace clipWidth the correct width based on theme.ini settings
        int clipWidth = theme.getIntValue(Configuration::GAME_LIST_W) - 2 * startX_offset; //2x x offset to center on the box 
        int textStartX = startX + startX_offset;
        int textStartY = startY + startY_offset;
        // Create the scrolling view for titles that are too wide
        if(i == currentRomIndex) 
        {
            //draw background if existing
            if(bg_sel)
            {
                SDL_Rect r = {startX, startY, 0,0};
                SDL_BlitSurface(bg_sel, NULL, screen, &r);
            }
            // another ROM selected: start its title from the beginning, after the pause
            if (i != scrollRomIndex || alias != scrollTitle) {
                scrollRomIndex = i;
                scrollTitle = alias;
                scrollPixelPosition = 0;
                scrollEndTime = 0;
                selectTime = SDL_GetTicks();
            }
            Uint32 now = SDL_GetTicks();
            if (titleWidth <= clipWidth) {
                // fits in the box: no scroll, no redraw needed
            } else if (now - selectTime <= SCROLL_TIMEOUT) {
                requestRedrawAt(selectTime + SCROLL_TIMEOUT + 1); // pause before scrolling
            } else if (scrollPixelPosition < titleWidth - clipWidth) {
                scrollPixelPosition += 1;  // Increment by 1 pixel. Adjust for faster scrolling.
                if (scrollPixelPosition == titleWidth - clipWidth) {
                    // Record the time when scrolling completes
                    scrollEndTime = now;
                    requestRedrawAt(scrollEndTime + END_SCROLL_PAUSE + 1);
                } else {
                    requestRedrawAt(now); // scrolling: next frame
                }
            } else if (now - scrollEndTime > END_SCROLL_PAUSE) {
                // Reset the scroll position after the timeout period has elapsed
                scrollPixelPosition = 0;
                selectTime = now;
                requestRedrawAt(selectTime + SCROLL_TIMEOUT + 1);
            } else {
                requestRedrawAt(scrollEndTime + END_SCROLL_PAUSE + 1); // pause at the end
            }
            SDL_Rect destRect = {static_cast<Sint16>(textStartX - scrollPixelPosition), textStartY, 0, 0};  // Adjust x position by scrollPixelPosition
            SDL_Rect clipRect = {textStartX, textStartY, clipWidth, static_cast<Uint16>(textSurface->h)}; // Ensure text doesn't spill over the intended area

            SDL_SetClipRect(screen, &clipRect);
            SDL_BlitSurface(textSurface, nullptr, screen, &destRect);
        } 
        else 
        {
            //draw background if existing
            if(bg)
            {
                SDL_Rect r = {startX, startY, 0,0};
                SDL_BlitSurface(bg, NULL, screen, &r);
            }
            SDL_Rect clipRect = {textStartX, textStartY, clipWidth, static_cast<Uint16>(textSurface->h)}; // Ensure text doesn't spill over the intended area
            SDL_Rect destRect = {textStartX, textStartY, 0, 0};
            SDL_SetClipRect(screen, &clipRect);
            SDL_BlitSurface(textSurface, nullptr, screen, &destRect);
        }

        SDL_SetClipRect(screen, NULL);  // Reset the clip rect
        SDL_FreeSurface(textSurface);
        textSurface = nullptr;

        if(i == currentRomIndex)
        {
            // text below picture if needed
            // Add Rom title 
            int x = theme.getIntValue(Configuration::ART_TXT_X);
            int y = theme.getIntValue(Configuration::ART_TXT_Y);
            if(x != -1 && y != -1) // display the text
            {
                if(alias.find("/") != std::string::npos) {
                    size_t position = alias.find("/");
                    std::string firstLine = alias.substr(0, position - 1);
                    std::string secondLine = alias.substr(position + 2);
                    int lineHeight = TTF_FontLineSkip(font);
                
                    renderText(firstLine, x, y - lineHeight, {255, 255, 255},1);
                    renderText(secondLine, x, y + lineHeight, {255, 255, 255},1);
                } else {
                    renderText(alias, x, y, {255, 255, 255},1);
                }
            }
        }
        startY += stepY;
    }

    // Display pagination page number / total_pages at the bottom
    if(total_pages > 1)
    {
        std::string pageInfo = std::to_string(currentPage + 1) + " / " + std::to_string(total_pages);
        int x = theme.getIntValue(Configuration::TEXT2_X);
        int y = theme.getIntValue(Configuration::TEXT2_Y);

        renderText(pageInfo, x, y, {255, 255, 255}, theme.getIntValue(Configuration::TEXT2_ALIGNMENT));
    }

    // Load Thumbnail
    if(thumbnail == nullptr || lastRom != currentRomIndex) {
        loadThumbnail(romData[currentRomIndex].second);
        lastRom = currentRomIndex;
    }
    if(thumbnail != nullptr)
    {
        Sint16 x = theme.getIntValue(Configuration::ART_X); 
        Sint16 y = theme.getIntValue(Configuration::ART_Y); 
        Uint16 w = theme.getIntValue(Configuration::ART_MAX_W); 
        Uint16 h = theme.getIntValue(Configuration::ART_MAX_H); 
        SDL_Rect destRect = {x, y, w, h};
        SDL_Rect srcRect = {0, 0, w, h};
        SDL_BlitSurface(thumbnail, &srcRect, screen, &destRect);
    }

    if(fav.isFavorite(romData[currentRomIndex].second))
    {
        //draw favorite picture   
        if (favoritePicture == nullptr)
        {
            //load picture
            std::string favImg = theme.getValue(Configuration::FAVORITE_INDICATOR);
            std::string imgPath = cfg.getThemePath() + favImg;
            if (imgPath.empty() || favImg == "NOT FOUND")
            {
            }
            else
            {
                SDL_Surface* raw = IMG_Load(imgPath.c_str());
                if (raw) 
                {
                    int fav_w = theme.getIntValue(Configuration::FAVORITE_INDICATOR_W);
                    int fav_h = theme.getIntValue(Configuration::FAVORITE_INDICATOR_H);
                    favoritePicture=resizeImg(raw, fav_w, fav_h);
                }
            }
        }
        if(favoritePicture)
        {
            //draw favorite on thumbnail position
            Sint16 x = theme.getIntValue(Configuration::ART_X); 
            Sint16 y = theme.getIntValue(Configuration::ART_Y); 
            SDL_Rect destRect = {x, y, 0, 0};
            SDL_BlitSurface(favoritePicture, nullptr, screen, &destRect);
        }
    }

    // Add Folder Title
    renderText(systemName, theme.getIntValue(Configuration::TEXT1_X), theme.getIntValue(Configuration::TEXT1_Y), {255, 255, 255}, theme.getIntValue(Configuration::TEXT1_ALIGNMENT)); 
}

////
void RenderComponent::drawSettingsMenu(
    const std::string& settingsTitle,
    const std::vector<Settings::I18nSetting>& settingList,
    int currentSettingIndex
) {
    //verify we are not out of bounds
    int sectionSize = settingList.size();
    if (!settingList.empty()) {
        currentSettingIndex = std::min(currentSettingIndex, (int)settingList.size() - 1);
    } else {
        currentSettingIndex = 0;
    }
    std::string backgroundPath =  cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_BACKGROUND);
    std::string settingsFontPath =  cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_FONT);
    int settingsFontSize = theme.getIntValue(Configuration::SETTINGS_ITEM_FONT_SIZE); 
    if(settingsFont == nullptr)
    {
        std::cout << "new font" <<std::endl;
        settingsFont = TTF_OpenFont(settingsFontPath.c_str(), settingsFontSize);
    }
    if (background == nullptr || lastLoadedBackground != backgroundPath) {
        std::cout << "new background" <<std::endl;
        setBackground(backgroundPath);
    }
    SDL_BlitSurface(background, NULL, screen, NULL);
    int titleFontSize = theme.getIntValue(Configuration::SETTINGS_TITLE_FONT_SIZE);
    if(titleFont == nullptr) 
    {
        std::cout << "new font" <<std::endl;
        titleFont = TTF_OpenFont(settingsFontPath.c_str(), titleFontSize);
    }
    renderText(settingsTitle.c_str(), titleFont, theme.getIntValue(Configuration::SETTINGS_TITLE_X), theme.getIntValue(Configuration::SETTINGS_TITLE_Y), theme.getColor(Configuration::SETTINGS_TITLE_COLOR), theme.getIntValue(Configuration::SETTINGS_TITLE_ALIGNMENT)); 

    /*SDL_Surface* titleSurface = TTF_RenderUTF8_Blended(titleFont, settingsTitle.c_str(), {255,255,255});
    SDL_Rect titlePos = {screenWidth / 2 - titleSurface->w /2 , theme.getIntValue(Configuration::SETTINGS_TITLE_FONT_SIZE), 0,0};
    SDL_BlitSurface(titleSurface, nullptr, screen, &titlePos);
    SDL_FreeSurface(titleSurface);
    titleSurface = nullptr;
    */
    int startX = theme.getIntValue(Configuration::SETTINGS_ITEM_START_X);
    int valueoffset_x = theme.getIntValue(Configuration::SETTINGS_ITEM_VALUE_X_OFFSET);
    int value_alignement = theme.getIntValue(Configuration::SETTINGS_ITEM_VALUE_TEXT_ALIGNEMENT);
    int startY = theme.getIntValue(Configuration::SETTINGS_ITEM_START_Y);
    int stepY = theme.getIntValue(Configuration::SETTINGS_ITEM_STEP_Y);
    int itemsPerPage = theme.getIntValue(Configuration::SETTINGS_ITEM_PER_PAGE);
    
    int total_pages = (sectionSize + itemsPerPage - 1) / itemsPerPage;
    int currentPage = currentSettingIndex / itemsPerPage;
    int startIndex = currentPage * itemsPerPage;
    if (startIndex >= settingList.size())
        startIndex = 0;
    int endIndex = std::min<int>(startIndex + itemsPerPage, settingList.size());

    for (int i = startIndex; i < endIndex; i++) {
        SDL_Color color = (i == currentSettingIndex) ? 
            theme.getColor(Configuration::SEL_ITEM_FONT_COLOR) :
            theme.getColor(Configuration::ITEMS_FONT_COLOR);
/*
        SDL_Surface* textSurface = TTF_RenderUTF8_Blended(
            settingsFont, 
            settingList[i].title.c_str(),
            color);

        int clipWidth = (int)screenWidth * 0.8;
        SDL_Rect clipRect = {startX, startY, clipWidth, static_cast<Uint16>(textSurface->h)};
        SDL_SetClipRect(screen, &clipRect);
        SDL_BlitSurface(textSurface, nullptr, screen, &clipRect);
        SDL_SetClipRect(screen, NULL);
        SDL_FreeSurface(textSurface);
        textSurface = nullptr;
*/
        renderText(settingList[i].title.c_str(), settingsFont, startX, startY, color, 0);
        std::string settingsValue = settingList[i].value;
        if (settingsValue == "INTERNAL" || settingsValue.empty()) { 
            settingsValue = ". . .";
        }

        renderText(settingsValue.c_str(), settingsFont, startX + valueoffset_x, startY, color, value_alignement);


     /*   SDL_Surface* valueSurface = TTF_RenderUTF8_Blended(settingsFont, settingsValue.c_str(), color);

        SDL_Rect valueDestRect = {static_cast<Sint16>(screenWidth - valueSurface->w - 10), startY, 0, 0};
        SDL_BlitSurface(valueSurface, nullptr, screen, &valueDestRect);
        SDL_FreeSurface(valueSurface);
        valueSurface = nullptr;
*/
        startY += stepY;
    }
    // Display pagination page number / total_pages at the bottom
    if(total_pages > 1)
    {
        std::string pageInfo = std::to_string(currentPage + 1) + " / " + std::to_string(total_pages);
        int x = theme.getIntValue(Configuration::TEXT2_X);
        int y = theme.getIntValue(Configuration::TEXT2_Y);
        renderText(pageInfo, x, y, {255, 255, 255}, theme.getIntValue(Configuration::TEXT2_ALIGNMENT));
    }
}
void RenderComponent::drawMessage(const std::string& msg)
{
    clearScreen();

    std::string settingsFontPath = cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_FONT);

    int settingsFontSize = theme.getIntValue(Configuration::SETTINGS_ITEM_FONT_SIZE);

    if(settingsFont == nullptr)
        settingsFont = TTF_OpenFont(settingsFontPath.c_str(), settingsFontSize);

    if (!settingsFont)
        return;

    std::vector<std::string> lines = wrapText(msg);

    int offsetY = 0;
    int lineHeight = TTF_FontLineSkip(settingsFont);

    for (const std::string& line : lines)
    {
        if (line.empty())
        {
            offsetY += lineHeight;
            continue;
        }

        SDL_Surface* text =
            TTF_RenderUTF8_Blended(settingsFont, line.c_str(), {255,255,255});

        if (!text)
            continue;

        SDL_Rect dst;

        dst.x = (screenWidth - text->w) / 2;
        dst.y = (screenHeight - text->h) / 2 + offsetY;

        SDL_BlitSurface(text, NULL, screen, &dst);

        SDL_FreeSurface(text);

        offsetY += lineHeight;
    }
}
void RenderComponent::drawHelp()
{
    std::string helpFile = cfg.getThemePath() + theme.getValue(Configuration::HELP_FILE);

    drawFullScreenImage(helpFile);
}

// Draw an image stretched to the whole screen.
// The surface is cached: the file is only loaded again when the path changes.
// Returns false if the image cannot be loaded (a black screen is drawn instead).
bool RenderComponent::drawFullScreenImage(const std::string& imagePath)
{
    if (!fullScreenImage || imagePath != lastFullScreenImagePath)
    {
        freeFullScreenImage();
        lastFullScreenImagePath = imagePath;

        SDL_Surface* loadedSurface = IMG_Load(imagePath.c_str());
        if (!loadedSurface)
        {
            std::cerr << "Failed to load fullscreen image " << imagePath
                      << ": " << IMG_GetError() << std::endl;
        }
        else
        {
            // resizeImg frees loadedSurface and returns a display-formatted surface
            fullScreenImage = resizeImg(loadedSurface, screen->w, screen->h);
        }
    }

    clearScreen();
    if (!fullScreenImage)
        return false;

    SDL_BlitSurface(fullScreenImage, nullptr, screen, nullptr);
    return true;
}

// Area used by drawTextScreen / wrapTextLines
static int textScreenMargin(int screenW) { return screenW / 20; }

std::vector<std::string> RenderComponent::wrapTextLines(const std::vector<std::string>& lines)
{
    std::string fontPath = cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_FONT);
    if (settingsFont == nullptr)
        settingsFont = TTF_OpenFont(fontPath.c_str(), theme.getIntValue(Configuration::SETTINGS_ITEM_FONT_SIZE));

    int maxW = screen->w - 2 * textScreenMargin(screen->w);
    std::vector<std::string> result;
    for (const std::string& line : lines) {
        int w = 0;
        if (!settingsFont || line.empty() || (TTF_SizeUTF8(settingsFont, line.c_str(), &w, nullptr) == 0 && w <= maxW)) {
            result.push_back(line);
            continue;
        }
        // too wide: cut on UTF-8 character boundaries, at the last space when possible
        std::string current;
        size_t i = 0;
        while (i < line.size()) {
            size_t len = 1;
            while (i + len < line.size() && (static_cast<unsigned char>(line[i + len]) & 0xC0) == 0x80)
                len++;
            std::string candidate = current + line.substr(i, len);
            TTF_SizeUTF8(settingsFont, candidate.c_str(), &w, nullptr);
            if (w > maxW && !current.empty()) {
                size_t sp = current.rfind(' ');
                if (sp != std::string::npos && sp > current.size() / 2) {
                    result.push_back(current.substr(0, sp));
                    current = current.substr(sp + 1);
                } else {
                    result.push_back(current);
                    current.clear();
                }
                continue; // retry this character on the new line
            }
            current = candidate;
            i += len;
        }
        result.push_back(current);
    }
    return result;
}

int RenderComponent::drawTextScreen(const std::string& title, const std::vector<std::string>& lines,
                                    int firstLine, const std::string& footer)
{
    std::string backgroundPath = cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_BACKGROUND);
    std::string fontPath = cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_FONT);
    if (settingsFont == nullptr)
        settingsFont = TTF_OpenFont(fontPath.c_str(), theme.getIntValue(Configuration::SETTINGS_ITEM_FONT_SIZE));
    if (titleFont == nullptr)
        titleFont = TTF_OpenFont(fontPath.c_str(), theme.getIntValue(Configuration::SETTINGS_TITLE_FONT_SIZE));
    if (background == nullptr || lastLoadedBackground != backgroundPath)
        setBackground(backgroundPath);
    if (background)
        SDL_BlitSurface(background, NULL, screen, NULL);
    else
        clearScreen();

    renderText(title, titleFont,
               theme.getIntValue(Configuration::SETTINGS_TITLE_X), theme.getIntValue(Configuration::SETTINGS_TITLE_Y),
               theme.getColor(Configuration::SETTINGS_TITLE_COLOR), theme.getIntValue(Configuration::SETTINGS_TITLE_ALIGNMENT));

    int W = screen->w;
    int H = screen->h;
    int margin = textScreenMargin(W);
    int lineH = settingsFont ? TTF_FontLineSkip(settingsFont) : 20;
    int top = theme.getIntValue(Configuration::SETTINGS_ITEM_START_Y) - lineH / 2;
    if (top < H / 10) top = H / 10;
    int bottom = H * 90 / 100;

    // dark box behind the text for readability
    SDL_Rect box = {(Sint16)(margin / 2), (Sint16)(top - 4), (Uint16)(W - margin), (Uint16)(bottom - top + 8)};
    SDL_FillRect(screen, &box, SDL_MapRGB(screen->format, 15, 15, 15));

    int visible = std::max(1, (bottom - top) / lineH);
    const SDL_Color textColor = {230, 230, 230};
    for (int i = 0; i < visible && firstLine + i < (int)lines.size(); i++) {
        const std::string& l = lines[firstLine + i];
        if (!l.empty())
            renderText(l, settingsFont, margin, top + i * lineH + lineH / 2, textColor, 0);
    }

    // scroll position on the right
    if ((int)lines.size() > visible) {
        int barH = std::max(10, (bottom - top) * visible / (int)lines.size());
        int barY = top + (bottom - top - barH) * firstLine / std::max(1, (int)lines.size() - visible);
        SDL_Rect bar = {(Sint16)(W - margin / 2 - 6), (Sint16)barY, 4, (Uint16)barH};
        SDL_Color sel = theme.getColor(Configuration::SEL_ITEM_FONT_COLOR);
        SDL_FillRect(screen, &bar, SDL_MapRGB(screen->format, sel.r, sel.g, sel.b));
    }

    renderText(footer, settingsFont, W / 2, H * 95 / 100, {255, 255, 255}, 1);
    return visible;
}

// On screen keyboard used by the ROM search
//  - title : window title
//  - query : text typed so far
//  - keys  : rows of keys (rows can have a different number of keys)
//  - info  : text displayed on the right of the query (number of results)
//  - hint  : controls help displayed at the bottom
void RenderComponent::drawSearchKeyboard(const std::string& title, const std::string& query,
                                         const std::vector<std::vector<std::string>>& keys, int selRow, int selCol,
                                         const std::string& info, const std::string& hint)
{
    std::string backgroundPath = cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_BACKGROUND);
    std::string fontPath = cfg.getThemePath() + theme.getValue(Configuration::SETTINGS_FONT);
    if (settingsFont == nullptr)
        settingsFont = TTF_OpenFont(fontPath.c_str(), theme.getIntValue(Configuration::SETTINGS_ITEM_FONT_SIZE));
    if (titleFont == nullptr)
        titleFont = TTF_OpenFont(fontPath.c_str(), theme.getIntValue(Configuration::SETTINGS_TITLE_FONT_SIZE));
    if (background == nullptr || lastLoadedBackground != backgroundPath)
        setBackground(backgroundPath);

    if (background)
        SDL_BlitSurface(background, NULL, screen, NULL);
    else
        clearScreen();

    renderText(title, titleFont,
               theme.getIntValue(Configuration::SETTINGS_TITLE_X), theme.getIntValue(Configuration::SETTINGS_TITLE_Y),
               theme.getColor(Configuration::SETTINGS_TITLE_COLOR), theme.getIntValue(Configuration::SETTINGS_TITLE_ALIGNMENT));

    const SDL_Color white = {255, 255, 255};
    const SDL_Color black = {0, 0, 0};
    const SDL_Color selColor = theme.getColor(Configuration::SEL_ITEM_FONT_COLOR);
    const Uint32 keyFill = SDL_MapRGB(screen->format, 45, 45, 45);
    const Uint32 boxFill = SDL_MapRGB(screen->format, 20, 20, 20);
    const Uint32 selFill = SDL_MapRGB(screen->format, selColor.r, selColor.g, selColor.b);

    int W = screen->w;
    int H = screen->h;
    int margin = W / 10;

    // Query box
    int boxY = H * 22 / 100;
    int boxH = H / 10;
    SDL_Rect box = {(Sint16)margin, (Sint16)boxY, (Uint16)(W - 2 * margin), (Uint16)boxH};
    SDL_FillRect(screen, &box, boxFill);
    renderText(query + "_", settingsFont, margin + 10, boxY + boxH / 2, white, 0);
    renderText(info, settingsFont, W - margin - 10, boxY + boxH / 2, selColor, 2);

    // Keys
    int kTop = H * 36 / 100;
    int kBottom = H * 88 / 100;
    int nbRows = keys.size();
    if (nbRows == 0) return;
    int rowH = (kBottom - kTop) / nbRows;
    for (int r = 0; r < nbRows; r++) {
        int n = keys[r].size();
        if (n == 0) continue;
        int keyW = (W - 2 * margin) / n;
        for (int c = 0; c < n; c++) {
            bool sel = (r == selRow && c == selCol);
            SDL_Rect k = {(Sint16)(margin + c * keyW + 2), (Sint16)(kTop + r * rowH + 2),
                          (Uint16)(keyW - 4), (Uint16)(rowH - 4)};
            SDL_FillRect(screen, &k, sel ? selFill : keyFill);
            renderText(keys[r][c], settingsFont, k.x + k.w / 2, k.y + k.h / 2, sel ? black : white, 1);
        }
    }

    // Controls help
    renderText(hint, settingsFont, W / 2, H * 94 / 100, white, 1);
}

void RenderComponent::freeFullScreenImage()
{
    if (fullScreenImage)
    {
        SDL_FreeSurface(fullScreenImage);
        fullScreenImage = nullptr;
    }
    lastFullScreenImagePath.clear();
}

void RenderComponent::loadThumbnail(const std::string& romPath) 
{
    boost::filesystem::path path(romPath);
    std::string romName = path.stem().string();
    std::string parentFolderName = path.parent_path().filename().string();

    // Dossiers à scanner : [Dossier actuel]/images et [Dossier parent]/images
    std::vector<boost::filesystem::path> searchDirs;
    searchDirs.push_back((path.parent_path() / cfg.get(Configuration::IMAGES_PATH)).lexically_normal());
    searchDirs.push_back((path.parent_path() / ".." / cfg.get(Configuration::IMAGES_PATH)).lexically_normal());

    boost::filesystem::path romImage;
    bool found = false;

    for (const auto& imagesDir : searchDirs) {
        if (boost::filesystem::exists(imagesDir) && boost::filesystem::is_directory(imagesDir)) {
            for (const auto& entry : boost::filesystem::directory_iterator(imagesDir)) {
                std::string entryStem = entry.path().stem().string();
                
                // Vérifie si l'image correspond au nom de la ROM OU au nom du dossier parent
                if (entryStem == romName || entryStem == parentFolderName) {
                    romImage = entry.path();
                    found = true;
                    break;
                }
            }
        }
        if (found) break;
    }

    if (!found) 
    {
        if (thumbnail != nullptr)
            SDL_FreeSurface(thumbnail);
        thumbnail = nullptr;
        return;
    }
    if(thumbnail != nullptr)
    {
        SDL_FreeSurface(thumbnail);
        thumbnail = nullptr;
    }
    
    if(tmpThumbnail != nullptr) //error when loading thumbnail image
    { 
        SDL_FreeSurface(tmpThumbnail);
        tmpThumbnail = nullptr;
    }
    std::string pathStr = romImage.string();
    tmpThumbnail = IMG_Load(pathStr.c_str());
    if(tmpThumbnail == nullptr) //error when loading thumbnail image
    { 
        return;
    }
    int thumbnailWidth = theme.getIntValue(Configuration::ART_MAX_W);
    int thumbnailHeight = theme.getIntValue(Configuration::ART_MAX_H);
    bool bScaleNeeded = cfg.get(Configuration::THUMBNAIL_TYPE) == "scaled";
    // "original": native size, but reduced (ratio kept) to fit in art_max_w x art_max_h
    if (!bScaleNeeded && thumbnailWidth > 0 && thumbnailHeight > 0 &&
        (tmpThumbnail->w > thumbnailWidth || tmpThumbnail->h > thumbnailHeight))
    {
        float ratio = std::min((float)thumbnailWidth / tmpThumbnail->w, (float)thumbnailHeight / tmpThumbnail->h);
        thumbnailWidth = std::max(1, (int)(tmpThumbnail->w * ratio + 0.5f));
        thumbnailHeight = std::max(1, (int)(tmpThumbnail->h * ratio + 0.5f));
        bScaleNeeded = true;
    }
    // Check if the thumbnail needs to be resized
    if (bScaleNeeded) 
    {
        SDL_Surface* formatted = SDL_DisplayFormat(tmpThumbnail);
        SDL_FreeSurface(tmpThumbnail);
        tmpThumbnail = nullptr;
        //tmpThumbnail = SDL_DisplayFormat(tmpThumbnail);
        SDL_Rect dest = {0, 0, thumbnailWidth, thumbnailHeight};
        SDL_Surface* temp = SDL_CreateRGBSurface(
                SDL_SWSURFACE,        // surface logicielle
                thumbnailWidth,
                thumbnailHeight,
                screen->format->BitsPerPixel,
                screen->format->Rmask,
                screen->format->Gmask,
                screen->format->Bmask,
                screen->format->Amask
        );
        SDL_SoftStretch(formatted, NULL, temp, &dest);
        //SDL_BlitSurface(formatted, NULL, temp, &dest);
        if (thumbnail) {
            SDL_FreeSurface(thumbnail);
            thumbnail = nullptr;
        }
        thumbnail = SDL_DisplayFormat(temp);

        if (temp) {
            SDL_FreeSurface(temp);
            temp = nullptr;
        }
        if (tmpThumbnail) {
            SDL_FreeSurface(tmpThumbnail);
            tmpThumbnail = nullptr;
        }
        if (formatted) {
            SDL_FreeSurface(formatted);
            formatted = nullptr;
        }
    }
    else
    {
        if (thumbnail != nullptr) 
            SDL_FreeSurface(thumbnail);
        thumbnail = nullptr;
        thumbnail = SDL_DisplayFormat(tmpThumbnail);
        SDL_FreeSurface(tmpThumbnail);
        tmpThumbnail = nullptr;
    }
}

void RenderComponent::printFPS(int fps) {
    // Display FPS page number / total_pages at the bottom
    if(cfg.getBool(Configuration::SHOW_FPS)) {

        std::string fpsText = "FPS: " + std::to_string(fps);

        SDL_Surface* rawTextSurface = TTF_RenderUTF8_Blended(font, fpsText.c_str(), {255,255,0});
        if (!rawTextSurface) {
            return;
        }

        SDL_Surface* textSurface = SDL_DisplayFormatAlpha(rawTextSurface);
        SDL_FreeSurface(rawTextSurface);
        rawTextSurface = nullptr;
        if(!textSurface) {
            return;
        }

        SDL_Rect destRect = {screenWidth - textSurface->w - 10, 10, 0, 0};  // Position for page counter
	    SDL_BlitSurface(textSurface, NULL, screen, &destRect);

        SDL_FreeSurface(textSurface);
        textSurface = nullptr;
    }
}

void RenderComponent::loadAliases() {
    std::ifstream infile(cfg.get(Configuration::HOME_PATH) + cfg.get(Configuration::ALIAS_PATH));
    std::string line;
    while (std::getline(infile, line)) {
        size_t pos = line.find('=');
        if (pos != std::string::npos) {
            std::string filename = line.substr(0, pos);
            std::string alias = line.substr(pos + 1);
            aliasMap[filename] = alias;
        }
    }
}

std::string RenderComponent::getAlias(const std::string& title) {
    std::string displayTitle = title;
	boost::filesystem::path romPath(title);
    std::string filenameWithoutExt = romPath.stem().string();
    // Check if the rom name exists in the alias map
    if (aliasMap.find(filenameWithoutExt) != aliasMap.end()) {
        displayTitle = aliasMap[filenameWithoutExt];
    } else {
        // If no alias is available, remove the file extension
        displayTitle = filenameWithoutExt;
    }
    
    return displayTitle;
}

void RenderComponent::update() {
    if (SDL_Flip(screen) == -1) {
        std::cerr << "SDL_Flip failed: " << SDL_GetError() << std::endl;
        return;  // or handle the error as appropriate
    }
}

void RenderComponent::drawBatteryPercent() {
    // refreshed every 5 seconds: the level goes up while charging
    Uint32 now = SDL_GetTicks();
    if (batteryPercent < 0 || now - batteryPercentTimer >= 5000) {
        batteryPercentTimer = now;
        int level;
        std::ifstream capFile("/sys/class/power_supply/battery/capacity");
        if (capFile >> level)
            batteryPercent = std::max(0, std::min(100, level));
    }
    if (batteryPercent < 0)
        return; // no battery information

    if (batteryPercentFont == nullptr) {
        std::string fontPath = cfg.getThemePath() + theme.getValue(Configuration::THEME_FONT);
        batteryPercentFont = TTF_OpenFont(fontPath.c_str(), std::max(16, screen->h / 8));
    }
    if (batteryPercentFont == nullptr)
        return;
    std::string text = std::to_string(batteryPercent) + "%";
    Sint16 x = screen->w / 2;
    Sint16 y = screen->h - screen->h / 8;
    int outline = std::max(1, screen->h / 240);
    // black outline to stay readable over any charging image
    for (int dx = -outline; dx <= outline; dx += outline)
        for (int dy = -outline; dy <= outline; dy += outline)
            if (dx || dy)
                renderText(text, batteryPercentFont, x + dx, y + dy, {0, 0, 0}, 1);
    renderText(text, batteryPercentFont, x, y, {255, 255, 255}, 1);
}

void RenderComponent::printBattery() {
    // Refresh battery level every 30 seconds
    Uint32 now = SDL_GetTicks();
    if (now - battTimer >= 30000 || battTimer == 0) {
        battTimer = now;

        // Read charging status
        std::ifstream statusFile("/sys/class/power_supply/battery/status");
        std::string status;
        if (statusFile >> status)
            battCharging = (status == "Charging");

        // Read capacity
        std::ifstream capFile("/sys/class/power_supply/battery/capacity");
        if (capFile >> battLevel) {
            if (battLevel < 0)   battLevel = 0;
            if (battLevel > 100) battLevel = 100;
        }
    }

    // Pick the right image key
    std::string imgKey;
    if (battCharging) {
        imgKey = theme.getValue(Configuration::BATT_CHARGING);
    } else if (battLevel <= 20) {
        imgKey = theme.getValue(Configuration::BATT_1);
    } else if (battLevel <= 40) {
        imgKey = theme.getValue(Configuration::BATT_2);
    } else if (battLevel <= 60) {
        imgKey = theme.getValue(Configuration::BATT_3);
    } else if (battLevel <= 80) {
        imgKey = theme.getValue(Configuration::BATT_4);
    } else {
        imgKey = theme.getValue(Configuration::BATT_5);
    }

    std::string imgPath = cfg.getThemePath() + imgKey;
    //printf("imgPath = %s\n", imgPath.c_str());
    if (imgPath.empty() || imgKey == "NOT FOUND") return;
    
    // Load image only if it changed
    if (imgPath != lastBattImage) {
        if (battSurface) { SDL_FreeSurface(battSurface); battSurface = nullptr; }
        //printf("imgPath = %s\n", imgPath.c_str());
        SDL_Surface* raw = IMG_Load(imgPath.c_str());
        if (raw) {
            int batt_w = theme.getIntValue(Configuration::BATT_W);
            int batt_h = theme.getIntValue(Configuration::BATT_H);
            battSurface=resizeImg(raw, batt_w, batt_h);
        }
        lastBattImage = imgPath;
    }

    if (!battSurface) return;

    int x = theme.getIntValue(Configuration::BATT_X);
    int y = theme.getIntValue(Configuration::BATT_Y);
    SDL_Rect dest = {(Sint16)x, (Sint16)y, 0, 0};
    //printf("display at %d %d\n",x,y);
    SDL_BlitSurface(battSurface, NULL, screen, &dest);
}
