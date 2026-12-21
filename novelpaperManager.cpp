#include <thread>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>

namespace fs = std::filesystem;

// Reads simple key=value pairs from ~/.config/wallpaper-gen.conf
std::map<std::string, std::string> loadConfig(const fs::path& configPath) {
    std::map<std::string, std::string> cfg = {
        {"output_dir", std::string(std::getenv("HOME")) + "/Pictures/Wallpapers"},
        {"python_bin", std::string(std::getenv("HOME")) + "/openvino_env/bin/python"},
        {"script_path", std::string(std::getenv("HOME")) + "/sdxl_generate.py"},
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
        if (pos != std::string::npos && line[0] != '#') {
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
    // Wait up to 30 seconds for Wayland/X11 display socket to become available
    for (int i = 0; i < 30; ++i) {
        const char* wayland = std::getenv("WAYLAND_DISPLAY");
        const char* x11 = std::getenv("DISPLAY");
        if ((wayland && wayland[0] != '\0') || (x11 && x11[0] != '\0')) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    fs::path home = std::getenv("HOME");
    auto cfg = loadConfig(home / ".config/wallpaper-gen.conf");

    // 1. Ask user via native KDE dialog (returns 0 on Yes, non-zero on No)
    int answer = std::system("kdialog --title 'AI Wallpaper Generator' --yesno 'Generate a new 1920x1200 SDXL wallpaper now?'");
    if (answer != 0) return 0;

    // 2. Notify user that background iGPU generation has started
    std::system("notify-send 'AI Wallpaper' 'Generating & upscaling wallpaper on iGPU (~2 mins)...'");

    fs::path outDir = cfg["output_dir"];
    fs::create_directories(outDir);
    // Keep temp file on the SAME filesystem as outDir so fs::rename never crosses devices
    fs::path tempOut = outDir / ".pending_wallpaper.png";
    fs::path finalDest = outDir / timestampFilename();

    // 3. Run Python SDXL + Real-ESRGAN script
    std::string cmd = "\"" + cfg["python_bin"] + "\" \"" + cfg["script_path"] + "\" \"" +
    cfg["default_prompt"] + "\" \"" + tempOut.string() + "\"";

    if (std::system(cmd.c_str()) != 0 || !fs::exists(tempOut)) {
        std::system("kdialog --error 'Wallpaper generation failed. Check terminal logs or available RAM.'");
        return 1;
    }

    // 4. Atomic rename on the same filesystem & apply to KDE Plasma desktop
    fs::rename(tempOut, finalDest);
    std::string applyCmd = "plasma-apply-wallpaperimage \"" + finalDest.string() + "\"";
    std::system(applyCmd.c_str());

    std::system("notify-send 'AI Wallpaper' 'New wallpaper applied!'");
    return 0;
}
