#pragma once
#include <string>
#include <vector>

// Script of the "Advanced" window, loaded from advanced.json:
// [
//   { "name": "RAM usage", "command": "free -m", "description": "optional" },
//   ...
// ]
struct ScriptItem {
    std::string name;        // displayed in the list
    std::string command;     // shell command (sh -c), stdout and stderr are displayed
    std::string description; // optional, displayed on the right of the name
};

struct ScriptResult {
    std::vector<std::string> lines; // output, one entry per line
    int exitCode = 0;
};

class ScriptManager {
public:
    bool load(const std::string& filePath);
    const std::vector<ScriptItem>& getScripts() const { return scripts; }

    // Run a command and capture its output (blocking)
    static ScriptResult run(const std::string& command);

private:
    std::vector<ScriptItem> scripts;
};
