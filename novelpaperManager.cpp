#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>

namespace fs = std::filesystem;

std::map<std::string, std::string> loadConfig(const fs::path& configPath) {
    std::string home = std::getenv("HOME");
    std::map<std::string, std::string> cfg = {
        {"output_dir", home + "/Pictures/Wallpapers"},
        {"python_bin", home + "/openvino_env/bin/python"},
        {"script_path", home + "/sdxl_generate.py"},
        {"default_prompt", "Powerful red electric arc, detailed spreading, angular, dark black background"}
    };

    if (!fs::exists(configPath)) {
        fs::create_directories(configPath.parent_path());
        std::ofstream out(configPath);
        for (const auto& [k, v] : cfg) out << k << "=" << v << "\n";
        return cfg;
    }

    std::ifstream in(configPath);
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('=');
        if (pos != std::string::npos && !line.empty() && line[0] != '#') {
            cfg[line.substr(0, pos)] = line.substr(pos + 1);
        }
    }
    return cfg;
}

std::string timestampFilename() {
    std::time_t now = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof(buf), "wallpaper_%Y%m%d_%H%M%S.png", std::localtime(&now));
    return std::string(buf);
}

int main() {
    fs::path home = std::getenv("HOME");
    auto cfg = loadConfig(home / ".config/wallpaper-gen.conf");

    // 1. Prompt user via KDE dialog
    int answer = std::system("kdialog --title 'AI Wallpaper Generator' --yesno 'Generate a new 1920x1200 SDXL wallpaper now?'");
    if (answer != 0) return 0;

    std::system("notify-send 'AI Wallpaper' 'Generating & upscaling wallpaper on iGPU (~2 mins)...'");

    // Keep temp file on the same filesystem as outDir so fs::rename never crosses devices
    fs::path outDir = cfg["output_dir"];
    fs::create_directories(outDir);
    fs::path tempOut = outDir / ".pending_wallpaper.png";
    fs::path finalDest = outDir / timestampFilename();

    // 2. Execute Python pipeline
    std::string cmd = "\"" + cfg["python_bin"] + "\" \"" + cfg["script_path"] + "\" \"" +
    cfg["default_prompt"] + "\" \"" + tempOut.string() + "\"";

    if (std::system(cmd.c_str()) != 0 || !fs::exists(tempOut)) {
        std::system("kdialog --error 'Wallpaper generation failed. Check journalctl logs or free RAM.'");
        return 1;
    }

    // 3. Atomic move & apply to KDE Plasma desktop
    fs::rename(tempOut, finalDest);
    std::string applyCmd = "plasma-apply-wallpaperimage \"" + finalDest.string() + "\"";
    std::system(applyCmd.c_str());

    std::system("notify-send 'AI Wallpaper' 'New wallpaper applied!'");
    return 0;
}
