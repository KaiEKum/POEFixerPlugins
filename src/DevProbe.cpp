#include "sdk/PluginSDK.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace {

std::string JsonEscape(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 8);
    for (char ch : value) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"':  out += "\\\""; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(ch) < 0x20) {
                out += "?";
            } else {
                out += ch;
            }
            break;
        }
    }
    return out;
}

const char* BoolText(bool value) {
    return value ? "true" : "false";
}

}  // namespace

class DevProbePlugin final : public PluginSDK::Plugin {
public:
    const char* GetName() const override {
        return "DevProbe";
    }

    void OnEnable(bool isGameAttached) override {
        m_enabled = true;
        if (HostCompatible()) {
            ctx()->Log.Info(isGameAttached
                ? "DevProbe enabled; game already attached"
                : "DevProbe enabled; waiting for game attach");
            WriteState(true);
        }
    }

    void OnDisable() override {
        if (HostCompatible()) {
            ctx()->Log.Info("DevProbe disabled");
        }
        m_enabled = false;
    }

    void DrawUI() override {
        if (!m_enabled || !HostCompatible()) {
            return;
        }

        const auto now = std::chrono::steady_clock::now();
        if (now - m_lastWrite < std::chrono::seconds(1)) {
            return;
        }

        m_lastWrite = now;
        WriteState(false);
    }

    void SaveSettings() override {
        if (m_enabled && HostCompatible()) {
            WriteState(false);
        }
    }

private:
    void WriteState(bool force) {
        const auto dir = DirectoryPath();
        if (dir.empty()) {
            return;
        }

        const auto configDir = dir / "config";
        std::error_code ec;
        std::filesystem::create_directories(configDir, ec);
        if (ec) {
            if (force) {
                ctx()->Log.Warn("DevProbe could not create config directory");
            }
            return;
        }

        const PluginSDK::Snapshot snap = ctx()->Game.GetSnapshot();

        size_t entitiesWithLife = 0;
        size_t aliveEntities = 0;
        for (const auto& entity : snap.Entities) {
            if (entity.Components.HasLife()) {
                ++entitiesWithLife;
            }
            if (entity.CurrentHP > 0) {
                ++aliveEntities;
            }
        }

        std::ostringstream json;
        json << "{\n";
        json << "  \"plugin\":\"DevProbe\",\n";
        json << "  \"hostCompatible\":" << BoolText(HostCompatible()) << ",\n";
        json << "  \"gameState\":" << static_cast<int>(snap.State) << ",\n";
        json << "  \"isAttached\":" << BoolText(snap.IsAttached) << ",\n";
        json << "  \"isWindowValid\":" << BoolText(snap.IsWindowValid) << ",\n";
        json << "  \"isForeground\":" << BoolText(snap.GameWindowForeground) << ",\n";
        json << "  \"isTown\":" << BoolText(snap.IsTown) << ",\n";
        json << "  \"isHideout\":" << BoolText(snap.IsHideout) << ",\n";
        json << "  \"isPaused\":" << BoolText(snap.Vitals.IsPaused) << ",\n";
        json << "  \"areaName\":\"" << JsonEscape(snap.CurrentAreaName) << "\",\n";
        json << "  \"areaHash\":" << snap.CurrentAreaHash << ",\n";
        json << "  \"areaLevel\":" << snap.CurrentAreaLevel << ",\n";
        json << "  \"areaChangeCounter\":" << snap.AreaChangeCounter << ",\n";
        json << "  \"screenWidth\":" << snap.ScreenWidth << ",\n";
        json << "  \"screenHeight\":" << snap.ScreenHeight << ",\n";
        json << "  \"processId\":" << snap.ProcessId << ",\n";
        json << "  \"player\":{\n";
        json << "    \"id\":" << snap.Player.Id << ",\n";
        json << "    \"gridX\":" << snap.Player.GridPositionX << ",\n";
        json << "    \"gridY\":" << snap.Player.GridPositionY << ",\n";
        json << "    \"worldX\":" << snap.Player.WorldX << ",\n";
        json << "    \"worldY\":" << snap.Player.WorldY << ",\n";
        json << "    \"worldZ\":" << snap.Player.WorldZ << ",\n";
        json << "    \"hp\":" << snap.Vitals.HPPercent << ",\n";
        json << "    \"es\":" << snap.Vitals.ESPercent << ",\n";
        json << "    \"mana\":" << snap.Vitals.MPPercent << "\n";
        json << "  },\n";
        json << "  \"entities\":{\n";
        json << "    \"total\":" << snap.Entities.size() << ",\n";
        json << "    \"withLife\":" << entitiesWithLife << ",\n";
        json << "    \"alive\":" << aliveEntities << "\n";
        json << "  }\n";
        json << "}\n";

        const auto statePath = configDir / "dev_state.json";
        std::ofstream out(statePath, std::ios::trunc);
        if (!out.is_open()) {
            if (force) {
                ctx()->Log.Warn("DevProbe could not open dev_state.json");
            }
            return;
        }

        out << json.str();
    }

    bool m_enabled = false;
    std::chrono::steady_clock::time_point m_lastWrite{};
};

extern "C" PLUGIN_API PluginSDK::Plugin* CreatePlugin() {
    return new DevProbePlugin();
}

extern "C" PLUGIN_API void DestroyPlugin(PluginSDK::Plugin* plugin) {
    delete plugin;
}
