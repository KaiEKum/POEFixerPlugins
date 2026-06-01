#include "sdk/PluginSDK.h"
#include "imgui/imgui.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int kRarityNormal = 0;
constexpr int kRarityMagic = 1;
constexpr int kRarityRare = 2;
constexpr int kRarityUnique = 3;

struct Settings {
    bool showNormal = false;
    bool showMagic = false;
    bool showRare = true;
    bool showUnique = true;
    float radius = 24.0f;
    float thickness = 3.0f;
    float alpha = 0.95f;
    bool useFreshRenderPosition = false;
    int scanIntervalMs = 250;
    int maxTargets = 48;
    int ringSegments = 12;

    void Reset() {
        *this = Settings{};
    }
};

std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return {};
    }

    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

bool ParseBool(const std::string& json, const char* key, bool fallback) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t keyPos = json.find(needle);
    if (keyPos == std::string::npos) {
        return fallback;
    }

    const size_t colon = json.find(':', keyPos + needle.size());
    if (colon == std::string::npos) {
        return fallback;
    }

    size_t valuePos = colon + 1;
    while (valuePos < json.size() && std::isspace(static_cast<unsigned char>(json[valuePos]))) {
        ++valuePos;
    }

    if (json.compare(valuePos, 4, "true") == 0) {
        return true;
    }
    if (json.compare(valuePos, 5, "false") == 0) {
        return false;
    }
    return fallback;
}

float ParseFloat(const std::string& json, const char* key, float fallback) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t keyPos = json.find(needle);
    if (keyPos == std::string::npos) {
        return fallback;
    }

    const size_t colon = json.find(':', keyPos + needle.size());
    if (colon == std::string::npos) {
        return fallback;
    }

    const char* start = json.c_str() + colon + 1;
    char* end = nullptr;
    const float parsed = std::strtof(start, &end);
    return end == start ? fallback : parsed;
}

int ParseInt(const std::string& json, const char* key, int fallback) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t keyPos = json.find(needle);
    if (keyPos == std::string::npos) {
        return fallback;
    }

    const size_t colon = json.find(':', keyPos + needle.size());
    if (colon == std::string::npos) {
        return fallback;
    }

    const char* start = json.c_str() + colon + 1;
    char* end = nullptr;
    const long parsed = std::strtol(start, &end, 10);
    return end == start ? fallback : static_cast<int>(parsed);
}

bool IsSelectedRarity(int rarity, const Settings& settings) {
    switch (rarity) {
    case kRarityNormal: return settings.showNormal;
    case kRarityMagic: return settings.showMagic;
    case kRarityRare: return settings.showRare;
    case kRarityUnique: return settings.showUnique;
    default: return false;
    }
}

ImU32 ColorForRarityIndex(int rarity, float alpha) {
    const float a = std::clamp(alpha, 0.05f, 1.0f);
    switch (rarity) {
    case kRarityNormal: return ImGui::ColorConvertFloat4ToU32({0.92f, 0.92f, 0.88f, a});
    case kRarityMagic: return ImGui::ColorConvertFloat4ToU32({0.25f, 0.55f, 1.00f, a});
    case kRarityRare: return ImGui::ColorConvertFloat4ToU32({1.00f, 0.86f, 0.10f, a});
    case kRarityUnique: return ImGui::ColorConvertFloat4ToU32({1.00f, 0.28f, 0.08f, a});
    default: return ImGui::ColorConvertFloat4ToU32({1.00f, 1.00f, 1.00f, a});
    }
}

}  // namespace

struct HighlightTarget {
    uint32_t id = 0;
    int rarity = 0;
    uintptr_t render = 0;
    uintptr_t life = 0;
    float worldX = 0.0f;
    float worldY = 0.0f;
    float worldZ = 0.0f;
};

class WhereAreYouGoingPlugin final : public PluginSDK::Plugin {
public:
    const char* GetName() const override {
        return "WhereAreYouGoing";
    }

    void OnEnable(bool isGameAttached) override {
        if (!HostCompatible()) {
            return;
        }

        AttachImGui();
        LoadSettings();
        ctx()->Log.Info(isGameAttached
            ? "WhereAreYouGoing enabled; game already attached"
            : "WhereAreYouGoing enabled; waiting for game attach");
    }

    void OnDisable() override {
        if (HostCompatible()) {
            SaveSettings();
            ctx()->Log.Info("WhereAreYouGoing disabled");
        }
    }

    void DrawSettings() override {
        if (!HostCompatible()) {
            return;
        }

        AttachImGui();

        bool changed = false;
        changed |= ImGui::Checkbox("Normal monsters", &m_settings.showNormal);
        changed |= ImGui::Checkbox("Magic monsters", &m_settings.showMagic);
        changed |= ImGui::Checkbox("Rare monsters", &m_settings.showRare);
        changed |= ImGui::Checkbox("Unique monsters", &m_settings.showUnique);
        changed |= ImGui::SliderFloat("Ring radius", &m_settings.radius, 8.0f, 80.0f, "%.0f px");
        changed |= ImGui::SliderFloat("Ring thickness", &m_settings.thickness, 1.0f, 10.0f, "%.1f px");
        changed |= ImGui::SliderFloat("Ring alpha", &m_settings.alpha, 0.10f, 1.0f, "%.2f");
        changed |= ImGui::Checkbox("Use fresh render positions", &m_settings.useFreshRenderPosition);
        changed |= ImGui::SliderInt("Scan interval", &m_settings.scanIntervalMs, 100, 2000, "%d ms");
        changed |= ImGui::SliderInt("Max targets", &m_settings.maxTargets, 16, 512);
        changed |= ImGui::SliderInt("Ring segments", &m_settings.ringSegments, 8, 32);

        if (ImGui::Button("Reset defaults")) {
            m_settings.Reset();
            changed = true;
        }

        if (changed) {
            ClampSettings();
            RebuildColors();
            m_targets.clear();
            m_lastScan = {};
            m_settingsDirty = true;
        }
    }

    void DrawUI() override {
        if (!HostCompatible()) {
            return;
        }

        AttachImGui();

        if (!ctx()->Game.IsInGame()) {
            m_targets.clear();
            return;
        }

        ImDrawList* drawList = ImGui::GetBackgroundDrawList();
        if (!drawList) {
            return;
        }

        const PluginSDK::ScreenSize screenSize = ctx()->Game.GetScreenSize();
        const auto now = std::chrono::steady_clock::now();
        if (m_targets.empty() ||
            now - m_lastScan >= std::chrono::milliseconds(m_settings.scanIntervalMs)) {
            RefreshTargets();
            m_lastScan = now;
        }

        for (const HighlightTarget& target : m_targets) {
            float screenX = 0.0f;
            float screenY = 0.0f;
            if (!ProjectTarget(target, screenX, screenY)) {
                continue;
            }

            if (screenX < -m_settings.radius || screenY < -m_settings.radius ||
                screenX > screenSize.Width + m_settings.radius ||
                screenY > screenSize.Height + m_settings.radius) {
                continue;
            }

            drawList->AddCircle(
                ImVec2(screenX, screenY),
                m_settings.radius,
                ColorForRarity(target.rarity),
                m_settings.ringSegments,
                m_settings.thickness);
        }
    }

    void SaveSettings() override {
        if (!HostCompatible() || (!m_settingsDirty && m_settingsLoaded)) {
            return;
        }

        const auto settingsPath = SettingsPath();
        if (settingsPath.empty()) {
            return;
        }

        std::error_code ec;
        std::filesystem::create_directories(settingsPath.parent_path(), ec);
        if (ec) {
            ctx()->Log.Warn("WhereAreYouGoing could not create config directory");
            return;
        }

        std::ofstream out(settingsPath, std::ios::trunc);
        if (!out.is_open()) {
            ctx()->Log.Warn("WhereAreYouGoing could not open settings.json");
            return;
        }

        out << "{\n";
        out << "  \"showNormal\": " << (m_settings.showNormal ? "true" : "false") << ",\n";
        out << "  \"showMagic\": " << (m_settings.showMagic ? "true" : "false") << ",\n";
        out << "  \"showRare\": " << (m_settings.showRare ? "true" : "false") << ",\n";
        out << "  \"showUnique\": " << (m_settings.showUnique ? "true" : "false") << ",\n";
        out << "  \"radius\": " << m_settings.radius << ",\n";
        out << "  \"thickness\": " << m_settings.thickness << ",\n";
        out << "  \"alpha\": " << m_settings.alpha << ",\n";
        out << "  \"useFreshRenderPosition\": " << (m_settings.useFreshRenderPosition ? "true" : "false") << ",\n";
        out << "  \"scanIntervalMs\": " << m_settings.scanIntervalMs << ",\n";
        out << "  \"maxTargets\": " << m_settings.maxTargets << ",\n";
        out << "  \"ringSegments\": " << m_settings.ringSegments << "\n";
        out << "}\n";

        m_settingsDirty = false;
        m_settingsLoaded = true;
    }

private:
    void AttachImGui() const {
        if (ctx()->ImGuiContext) {
            ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
        }
    }

    std::filesystem::path SettingsPath() const {
        const auto dir = DirectoryPath();
        if (dir.empty()) {
            return {};
        }
        return dir / "config" / "settings.json";
    }

    void LoadSettings() {
        const auto settingsPath = SettingsPath();
        if (settingsPath.empty()) {
            return;
        }

        const std::string json = ReadFile(settingsPath);
        if (json.empty()) {
            m_settingsLoaded = true;
            m_settingsDirty = true;
            SaveSettings();
            return;
        }

        m_settings.showNormal = ParseBool(json, "showNormal", m_settings.showNormal);
        m_settings.showMagic = ParseBool(json, "showMagic", m_settings.showMagic);
        m_settings.showRare = ParseBool(json, "showRare", m_settings.showRare);
        m_settings.showUnique = ParseBool(json, "showUnique", m_settings.showUnique);
        m_settings.radius = ParseFloat(json, "radius", m_settings.radius);
        m_settings.thickness = ParseFloat(json, "thickness", m_settings.thickness);
        m_settings.alpha = ParseFloat(json, "alpha", m_settings.alpha);
        m_settings.useFreshRenderPosition = ParseBool(json, "useFreshRenderPosition", m_settings.useFreshRenderPosition);
        m_settings.scanIntervalMs = ParseInt(json, "scanIntervalMs", m_settings.scanIntervalMs);
        m_settings.maxTargets = ParseInt(json, "maxTargets", m_settings.maxTargets);
        m_settings.ringSegments = ParseInt(json, "ringSegments", m_settings.ringSegments);
        ClampSettings();
        RebuildColors();

        m_settingsLoaded = true;
        m_settingsDirty = false;
    }

    void ClampSettings() {
        m_settings.radius = std::clamp(m_settings.radius, 8.0f, 80.0f);
        m_settings.thickness = std::clamp(m_settings.thickness, 1.0f, 10.0f);
        m_settings.alpha = std::clamp(m_settings.alpha, 0.10f, 1.0f);
        m_settings.scanIntervalMs = std::clamp(m_settings.scanIntervalMs, 100, 2000);
        m_settings.maxTargets = std::clamp(m_settings.maxTargets, 16, 512);
        m_settings.ringSegments = std::clamp(m_settings.ringSegments, 8, 32);
    }

    void RebuildColors() {
        for (size_t i = 0; i < m_colors.size(); ++i) {
            m_colors[i] = ColorForRarityIndex(static_cast<int>(i), m_settings.alpha);
        }
    }

    ImU32 ColorForRarity(int rarity) const {
        if (rarity >= 0 && rarity < static_cast<int>(m_colors.size())) {
            return m_colors[static_cast<size_t>(rarity)];
        }
        return ColorForRarityIndex(rarity, m_settings.alpha);
    }

    bool ShouldTrack(const PluginSDK::Entity& entity) const {
        if (!entity.IsValid || entity.EntityType != PluginSDK::EntityType::Monster) {
            return false;
        }
        if (entity.EntityState == PluginSDK::EntityState::MonsterFriendly) {
            return false;
        }
        if (entity.CurrentHP <= 0 || entity.MaxHP <= 0) {
            return false;
        }
        return IsSelectedRarity(entity.Rarity, m_settings);
    }

    void RefreshTargets() {
        m_targets.clear();
        const int reserveCount = m_settings.maxTargets < 128 ? m_settings.maxTargets : 128;
        m_targets.reserve(static_cast<size_t>(reserveCount));

        ctx()->Entities.Enumerate([&](const PluginSDK::Entity& entity) {
            if (!ShouldTrack(entity)) {
                return true;
            }

            HighlightTarget target;
            target.id = entity.Id;
            target.rarity = entity.Rarity;
            target.render = entity.Components.Render;
            target.life = entity.Components.Life;
            target.worldX = entity.WorldX;
            target.worldY = entity.WorldY;
            target.worldZ = entity.WorldZ;
            AddTarget(target);

            return true;
        });
    }

    void AddTarget(const HighlightTarget& target) {
        if (static_cast<int>(m_targets.size()) < m_settings.maxTargets) {
            m_targets.push_back(target);
            return;
        }

        auto lowest = m_targets.end();
        for (auto it = m_targets.begin(); it != m_targets.end(); ++it) {
            if (it->rarity >= target.rarity) {
                continue;
            }
            if (lowest == m_targets.end() || it->rarity < lowest->rarity) {
                lowest = it;
            }
        }

        if (lowest != m_targets.end()) {
            *lowest = target;
        }
    }

    bool ProjectTarget(const HighlightTarget& target, float& screenX, float& screenY) const {
        float worldX = target.worldX;
        float worldY = target.worldY;
        float worldZ = target.worldZ;

        if (m_settings.useFreshRenderPosition && target.render != 0) {
            float freshX = 0.0f;
            float freshY = 0.0f;
            float freshZ = 0.0f;
            if (ctx()->Components.GetWorldPosition(target.render, freshX, freshY, freshZ)) {
                worldX = freshX;
                worldY = freshY;
                worldZ = freshZ;
            }
        }

        return ctx()->Render.WorldToScreen(worldX, worldY, worldZ, screenX, screenY);
    }

    Settings m_settings;
    std::array<ImU32, 4> m_colors = {
        ColorForRarityIndex(kRarityNormal, 0.95f),
        ColorForRarityIndex(kRarityMagic, 0.95f),
        ColorForRarityIndex(kRarityRare, 0.95f),
        ColorForRarityIndex(kRarityUnique, 0.95f),
    };
    std::vector<HighlightTarget> m_targets;
    std::chrono::steady_clock::time_point m_lastScan{};
    bool m_settingsLoaded = false;
    bool m_settingsDirty = false;
};

extern "C" PLUGIN_API PluginSDK::Plugin* CreatePlugin() {
    return new WhereAreYouGoingPlugin();
}

extern "C" PLUGIN_API void DestroyPlugin(PluginSDK::Plugin* plugin) {
    delete plugin;
}
