#include "ScriptManager.h"
#include <iostream>
#include <cstdio>
#include <rapidjson/document.h>
#include <rapidjson/filereadstream.h>
#ifndef _WIN32
#include <sys/wait.h>
#endif

bool ScriptManager::load(const std::string& filePath) {
    scripts.clear();

    FILE* fp = fopen(filePath.c_str(), "r");
    if (!fp) {
        std::cerr << "ScriptManager: cannot open " << filePath << std::endl;
        return false;
    }

    char buf[32768];
    rapidjson::FileReadStream is(fp, buf, sizeof(buf));
    rapidjson::Document doc;
    doc.ParseStream(is);
    fclose(fp);

    if (!doc.IsArray()) {
        std::cerr << "ScriptManager: " << filePath << " is not a JSON array" << std::endl;
        return false;
    }

    for (const auto& v : doc.GetArray()) {
        if (!v.IsObject()) continue;
        ScriptItem item;
        if (v.HasMember("name") && v["name"].IsString())               item.name = v["name"].GetString();
        if (v.HasMember("command") && v["command"].IsString())         item.command = v["command"].GetString();
        if (v.HasMember("description") && v["description"].IsString()) item.description = v["description"].GetString();
        if (!item.name.empty() && !item.command.empty())
            scripts.push_back(item);
    }

    std::cout << "ScriptManager: loaded " << scripts.size() << " scripts from " << filePath << std::endl;
    return !scripts.empty();
}

ScriptResult ScriptManager::run(const std::string& command) {
    ScriptResult result;
    // subshell so that stderr of every command of the script is captured
    std::string full = "(" + command + "\n) 2>&1";
    std::cout << "ScriptManager: running " << command << std::endl;

#ifdef _WIN32
    FILE* pipe = _popen(full.c_str(), "r");
#else
    FILE* pipe = popen(full.c_str(), "r");
#endif
    if (!pipe) {
        result.lines.push_back("Cannot run: " + command);
        result.exitCode = -1;
        return result;
    }

    std::string output;
    char buf[4096];
    size_t n;
    const size_t maxOutput = 256 * 1024; // keep memory under control
    while ((n = fread(buf, 1, sizeof(buf), pipe)) > 0) {
        if (output.size() < maxOutput)
            output.append(buf, n);
    }

#ifdef _WIN32
    result.exitCode = _pclose(pipe);
#else
    int status = pclose(pipe);
    result.exitCode = (status != -1 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
#endif

    // split in lines, tabs -> spaces, drop \r
    std::string line;
    for (char c : output) {
        if (c == '\r') continue;
        if (c == '\n') {
            result.lines.push_back(line);
            line.clear();
        } else if (c == '\t') {
            line += "    ";
        } else {
            line += c;
        }
    }
    if (!line.empty())
        result.lines.push_back(line);
    return result;
}
