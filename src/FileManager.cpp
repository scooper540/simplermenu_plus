#include "FileManager.h"
#include "Configuration.h"
#include <vector>
#include <string>
#include <set>
#include <boost/filesystem.hpp>
#include <iostream>
#include <algorithm>
#include <functional>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

std::vector<std::string> FileManager::getFolders(const std::string& path) {
    std::vector<std::string> systems;
    
    for (const auto& entry : boost::filesystem::directory_iterator(path)) {
        if (entry.is_directory()) {
            if(entry.path().filename().string() != "bios") {
                systems.push_back(entry.path().filename().string());
            }
        }
    }

    std::sort(systems.begin(), systems.end());
    return systems;
}

// Retrieve the list of ROMs of a given system folder, recursively.
// Files in sub folders are returned with their relative path ("folder/sub/file.ext"),
// used by the folder view of the ROM list.
std::vector<std::string> FileManager::getFiles(const std::string& system, const std::vector<std::string>& allowedExts) {
    std::vector<std::string> files;

    // Thumbnails folder ("images/" in config.ini): never contains ROMs, don't scan it
    std::string imagesDir = cfg.getOrDefault(Configuration::IMAGES_PATH, "images/");
    imagesDir.erase(std::remove(imagesDir.begin(), imagesDir.end(), '/'), imagesDir.end());

    const int maxDepth = 8; // protection against symlink loops

    auto isAllowed = [&](const std::string& filename) -> bool {
        size_t dot = filename.rfind('.');
        if (dot == std::string::npos || dot == 0) return false;
        std::string ext = filename.substr(dot);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c){ return std::tolower(c); });
        return std::find(allowedExts.begin(), allowedExts.end(), ext) != allowedExts.end();
    };

#ifdef _WIN32
    std::function<void(const boost::filesystem::path&, const std::string&, int)> scan =
        [&](const boost::filesystem::path& dir, const std::string& relative, int depth) {
        try {
            for (const auto& entry : boost::filesystem::directory_iterator(dir)) {
                std::string name = entry.path().filename().string();
                // Exclude hidden files/folders (., ._ ...)
                if (name.empty() || name[0] == '.') continue;
                std::string relPath = relative.empty() ? name : relative + "/" + name;
                if (entry.is_regular_file()) {
                    if (isAllowed(name)) files.push_back(relPath);
                } else if (entry.is_directory() && depth < maxDepth && name != imagesDir) {
                    scan(entry.path(), relPath, depth + 1);
                }
            }
        } catch (const boost::filesystem::filesystem_error& e) {
            std::cerr << "Error accessing directory " << dir << ": " << e.what() << std::endl;
        }
    };
    scan(boost::filesystem::path(system), "", 0);
#else
    // dirent is much faster than boost on the console SD card.
    // Fallback for filesystems that return DT_UNKNOWN (FAT32, exFAT...)
    auto getType = [](const std::string& fullPath, unsigned char d_type) -> unsigned char {
        if (d_type != DT_UNKNOWN) return d_type;
        struct ::stat st;
        if (::stat(fullPath.c_str(), &st) != 0) return DT_UNKNOWN;
        if (S_ISREG(st.st_mode)) return DT_REG;
        if (S_ISDIR(st.st_mode)) return DT_DIR;
        return DT_UNKNOWN;
    };

    std::function<void(const std::string&, const std::string&, int)> scan =
        [&](const std::string& dirPath, const std::string& relative, int depth) {
        DIR* dir = opendir(dirPath.c_str());
        if (!dir) {
            std::cerr << "Cannot open: " << dirPath << std::endl;
            return;
        }
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            // Skip hidden files/dirs and . ..
            if (entry->d_name[0] == '.') continue;
            std::string name(entry->d_name);
            std::string fullPath = dirPath + "/" + name;
            std::string relPath = relative.empty() ? name : relative + "/" + name;
            unsigned char type = getType(fullPath, entry->d_type);
            if (type == DT_LNK) {
                // follow symlinks
                struct ::stat st;
                if (::stat(fullPath.c_str(), &st) != 0) continue;
                type = S_ISREG(st.st_mode) ? DT_REG : (S_ISDIR(st.st_mode) ? DT_DIR : DT_UNKNOWN);
            }
            if (type == DT_REG) {
                if (isAllowed(name)) files.push_back(relPath);
            } else if (type == DT_DIR && depth < maxDepth && name != imagesDir) {
                scan(fullPath, relPath, depth + 1);
            }
        }
        closedir(dir);
    };
    scan(system, "", 0);
#endif
    std::sort(files.begin(), files.end());
    return files;
}


