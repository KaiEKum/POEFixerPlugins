#include "PluginSDK.h"
#include "imgui.h"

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
constexpr int kRarityCount = 4;

struct RaritySettings {
    bool enabled = false;
    float radius = 80.0f;
    float thickness = 5.0f;
    ImVec4 color = {1.0f, 1.0f, 1.0f, 0.95f};
};

struct Settings {
    std::array<RaritySettings, kRarityCount> rarity = {
        RaritySettings{false, 80.0f, 5.0f, {0.92f, 0.92f, 0.88f, 0.95f}},
        RaritySettings{false, 80.0f, 5.0f, {0.25f, 0.55f, 1.00f, 0.95f}},
        RaritySettings{true, 80.0f, 5.0f, {1.00f, 0.86f, 0.10f, 0.95f}},
        RaritySettings{true, 80.0f, 5.0f, {1.00f, 0.28f, 0.08f, 0.95f}},
    };
    bool showMovementLines = false;
    float movementLineMultiplier = 3.0f;
    float movementLineThickness = 2.0f;
    float destinationMarkerRadius = 15.0f;
    bool useFreshRenderPosition = false;
    int scanIntervalMs = 250;
    int maxTargets = 48;
    int ringSegments = 18;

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
    if (rarity < 0 || rarity >= kRarityCount) {
        return false;
    }
    return settings.rarity[static_cast<size_t>(rarity)].enabled;
}

const char* RarityLabel(int rarity) {
    switch (rarity) {
    case kRarityNormal: return "Normal";
    case kRarityMagic: return "Magic";
    case kRarityRare: return "Rare";
    case kRarityUnique: return "Unique";
    default: return "Unknown";
    }
}

const char* RarityKey(int rarity) {
    switch (rarity) {
    case kRarityNormal: return "normal";
    case kRarityMagic: return "magic";
    case kRarityRare: return "rare";
    case kRarityUnique: return "unique";
    default: return "unknown";
    }
}

}  // namespace

struct HighlightTarget {
    uint32_t id = 0;
    int rarity = 0;
    uintptr_t render = 0;
    uintptr_t life = 0;
    uintptr_t actor = 0;
    uintptr_t pathfinding = 0;
    float worldX = 0.0f;
    float worldY = 0.0f;
    float worldZ = 0.0f;
    float gridX = 0.0f;
    float gridY = 0.0f;
    float terrainHeight = 0.0f;
    float modelBoundsZ = 0.0f;
    int destinationGridX = 0;
    int destinationGridY = 0;
    bool destinationIsAttack = false;
    bool hasDestination = false;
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
        for (int rarity = 0; rarity < kRarityCount; ++rarity) {
            RaritySettings& settings = m_settings.rarity[static_cast<size_t>(rarity)];
            if (!ImGui::CollapsingHeader(RarityLabel(rarity), ImGuiTreeNodeFlags_DefaultOpen)) {
                continue;
            }

            ImGui::PushID(rarity);
            changed |= ImGui::Checkbox("Enabled", &settings.enabled);
            changed |= ImGui::SliderFloat("Size", &settings.radius, 8.0f, 120.0f, "%.0f px");
            changed |= ImGui::SliderFloat("Width", &settings.thickness, 1.0f, 16.0f, "%.1f px");
            changed |= ImGui::ColorEdit4("Color", &settings.color.x, ImGuiColorEditFlags_AlphaBar);
            ImGui::PopID();
        }

        if (ImGui::CollapsingHeader("Movement Lines", ImGuiTreeNodeFlags_DefaultOpen)) {
            changed |= ImGui::Checkbox("Show destination lines", &m_settings.showMovementLines);
            changed |= ImGui::SliderFloat("Line width", &m_settings.movementLineThickness, 1.0f, 10.0f, "%.1f px");
            changed |= ImGui::SliderFloat("Target circle", &m_settings.destinationMarkerRadius, 4.0f, 40.0f, "%.0f px");
        }

        if (ImGui::CollapsingHeader("Performance", ImGuiTreeNodeFlags_DefaultOpen)) {
            changed |= ImGui::Checkbox("Use fresh render positions", &m_settings.useFreshRenderPosition);
            changed |= ImGui::SliderInt("Scan interval", &m_settings.scanIntervalMs, 100, 2000, "%d ms");
            changed |= ImGui::SliderInt("Max targets", &m_settings.maxTargets, 16, 512);
            changed |= ImGui::SliderInt("Ring segments", &m_settings.ringSegments, 8, 48);
        }

        if (ImGui::Button("Reset defaults")) {
            m_settings.Reset();
            changed = true;
        }

        if (changed) {
            ClampSettings();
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

            const RaritySettings& settings = m_settings.rarity[static_cast<size_t>(target.rarity)];

            if (screenX < -settings.radius || screenY < -settings.radius ||
                screenX > screenSize.Width + settings.radius ||
                screenY > screenSize.Height + settings.radius) {
                continue;
            }

            drawList->AddCircle(
                ImVec2(screenX, screenY),
                settings.radius,
                ColorForRarity(target.rarity),
                m_settings.ringSegments,
                settings.thickness);

            DrawMovementLine(drawList, target, screenX, screenY);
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
        for (int rarity = 0; rarity < kRarityCount; ++rarity) {
            const RaritySettings& settings = m_settings.rarity[static_cast<size_t>(rarity)];
            const char* key = RarityKey(rarity);
            out << "  \"" << key << "Enabled\": " << (settings.enabled ? "true" : "false") << ",\n";
            out << "  \"" << key << "Radius\": " << settings.radius << ",\n";
            out << "  \"" << key << "Thickness\": " << settings.thickness << ",\n";
            out << "  \"" << key << "ColorR\": " << settings.color.x << ",\n";
            out << "  \"" << key << "ColorG\": " << settings.color.y << ",\n";
            out << "  \"" << key << "ColorB\": " << settings.color.z << ",\n";
            out << "  \"" << key << "ColorA\": " << settings.color.w << ",\n";
        }
        out << "  \"showMovementLines\": " << (m_settings.showMovementLines ? "true" : "false") << ",\n";
        out << "  \"movementLineMultiplier\": " << m_settings.movementLineMultiplier << ",\n";
        out << "  \"movementLineThickness\": " << m_settings.movementLineThickness << ",\n";
        out << "  \"destinationMarkerRadius\": " << m_settings.destinationMarkerRadius << ",\n";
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

        LoadRaritySettings(json);
        m_settings.showMovementLines = ParseBool(json, "showMovementLines", m_settings.showMovementLines);
        m_settings.movementLineMultiplier = ParseFloat(json, "movementLineMultiplier", m_settings.movementLineMultiplier);
        m_settings.movementLineThickness = ParseFloat(json, "movementLineThickness", m_settings.movementLineThickness);
        m_settings.destinationMarkerRadius = ParseFloat(json, "destinationMarkerRadius", m_settings.destinationMarkerRadius);
        m_settings.useFreshRenderPosition = ParseBool(json, "useFreshRenderPosition", m_settings.useFreshRenderPosition);
        m_settings.scanIntervalMs = ParseInt(json, "scanIntervalMs", m_settings.scanIntervalMs);
        m_settings.maxTargets = ParseInt(json, "maxTargets", m_settings.maxTargets);
        m_settings.ringSegments = ParseInt(json, "ringSegments", m_settings.ringSegments);
        ClampSettings();

        m_settingsLoaded = true;
        m_settingsDirty = false;
    }

    void LoadRaritySettings(const std::string& json) {
        static constexpr const char* legacyShowKeys[kRarityCount] = {
            "showNormal",
            "showMagic",
            "showRare",
            "showUnique",
        };

        for (int rarity = 0; rarity < kRarityCount; ++rarity) {
            RaritySettings& settings = m_settings.rarity[static_cast<size_t>(rarity)];
            const char* key = RarityKey(rarity);
            const std::string enabledKey = std::string(key) + "Enabled";
            const std::string radiusKey = std::string(key) + "Radius";
            const std::string thicknessKey = std::string(key) + "Thickness";
            const std::string colorRKey = std::string(key) + "ColorR";
            const std::string colorGKey = std::string(key) + "ColorG";
            const std::string colorBKey = std::string(key) + "ColorB";
            const std::string colorAKey = std::string(key) + "ColorA";

            settings.enabled = ParseBool(json, enabledKey.c_str(),
                ParseBool(json, legacyShowKeys[rarity], settings.enabled));
            settings.radius = ParseFloat(json, radiusKey.c_str(), settings.radius);
            settings.thickness = ParseFloat(json, thicknessKey.c_str(), settings.thickness);
            settings.color.x = ParseFloat(json, colorRKey.c_str(), settings.color.x);
            settings.color.y = ParseFloat(json, colorGKey.c_str(), settings.color.y);
            settings.color.z = ParseFloat(json, colorBKey.c_str(), settings.color.z);
            settings.color.w = ParseFloat(json, colorAKey.c_str(),
                ParseFloat(json, "alpha", settings.color.w));
        }
    }

    void ClampSettings() {
        for (RaritySettings& settings : m_settings.rarity) {
            settings.radius = std::clamp(settings.radius, 8.0f, 120.0f);
            settings.thickness = std::clamp(settings.thickness, 1.0f, 16.0f);
            settings.color.x = std::clamp(settings.color.x, 0.0f, 1.0f);
            settings.color.y = std::clamp(settings.color.y, 0.0f, 1.0f);
            settings.color.z = std::clamp(settings.color.z, 0.0f, 1.0f);
            settings.color.w = std::clamp(settings.color.w, 0.10f, 1.0f);
        }
        m_settings.movementLineMultiplier = std::clamp(m_settings.movementLineMultiplier, 0.5f, 10.0f);
        m_settings.movementLineThickness = std::clamp(m_settings.movementLineThickness, 1.0f, 10.0f);
        m_settings.destinationMarkerRadius = std::clamp(m_settings.destinationMarkerRadius, 4.0f, 40.0f);
        m_settings.scanIntervalMs = std::clamp(m_settings.scanIntervalMs, 100, 2000);
        m_settings.maxTargets = std::clamp(m_settings.maxTargets, 16, 512);
        m_settings.ringSegments = std::clamp(m_settings.ringSegments, 8, 48);
    }

    ImU32 ColorForRarity(int rarity) const {
        if (rarity >= 0 && rarity < kRarityCount) {
            return ImGui::ColorConvertFloat4ToU32(m_settings.rarity[static_cast<size_t>(rarity)].color);
        }
        return ImGui::ColorConvertFloat4ToU32({1.00f, 1.00f, 1.00f, 0.95f});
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
            target.actor = entity.Components.Actor;
            target.pathfinding = entity.Components.Pathfinding;
            target.worldX = entity.WorldX;
            target.worldY = entity.WorldY;
            target.worldZ = entity.WorldZ;
            target.gridX = entity.GridPositionX;
            target.gridY = entity.GridPositionY;
            target.terrainHeight = entity.TerrainHeight;
            target.modelBoundsZ = entity.ModelBoundsZ;
            AddDestination(target);
            AddTarget(target);

            return true;
        });
    }

    void AddDestination(HighlightTarget& target) const {
        if (target.actor != 0) {
            const PluginSDK::Actor actor = ctx()->Components.ReadActor(target.actor);
            if (actor.IsUsingAbility() && (actor.ActionDestX != 0 || actor.ActionDestY != 0)) {
                target.destinationGridX = actor.ActionDestX;
                target.destinationGridY = actor.ActionDestY;
                target.destinationIsAttack = true;
                target.hasDestination = true;
                return;
            }
        }

        if (target.pathfinding != 0) {
            const std::vector<PluginSDK::PathNode> nodes = ctx()->Components.ReadPathfinding(target.pathfinding);
            if (!nodes.empty()) {
                target.destinationGridX = nodes.front().X;
                target.destinationGridY = nodes.front().Y;
                target.hasDestination = true;
            }
        }
    }

    bool GridDestinationToWorld(const HighlightTarget& target,
                                float& worldX,
                                float& worldY,
                                float& worldZ,
                                float& terrainHeight) const {
        if (!target.hasDestination) {
            return false;
        }

        const float converter = ctx()->Terrain.GetWorldToGridConvertor();
        if (converter <= 0.0f) {
            return false;
        }

        const float dx = (static_cast<float>(target.destinationGridX) - target.gridX) * converter;
        const float dy = (static_cast<float>(target.destinationGridY) - target.gridY) * converter;
        worldX = target.worldX + dx;
        worldY = target.worldY + dy;
        terrainHeight = ctx()->Terrain.GetTerrainHeight(target.destinationGridX, target.destinationGridY);
        worldZ = terrainHeight;

        const float distanceSq = dx * dx + dy * dy;
        return distanceSq > 1.0f;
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

        return ProjectFeet(worldX, worldY, worldZ, target.terrainHeight, target.modelBoundsZ, screenX, screenY);
    }

    void DrawMovementLine(ImDrawList* drawList, const HighlightTarget& target, float startX, float startY) const {
        if (!m_settings.showMovementLines || !target.hasDestination) {
            return;
        }

        float endWorldX = 0.0f;
        float endWorldY = 0.0f;
        float endWorldZ = 0.0f;
        float endTerrainHeight = 0.0f;
        if (!GridDestinationToWorld(target, endWorldX, endWorldY, endWorldZ, endTerrainHeight)) {
            return;
        }

        float endX = 0.0f;
        float endY = 0.0f;
        if (!ProjectFeet(endWorldX, endWorldY, endWorldZ, endTerrainHeight, target.modelBoundsZ, endX, endY)) {
            return;
        }

        drawList->AddLine(
            ImVec2(startX, startY),
            ImVec2(endX, endY),
            ColorForRarity(target.rarity),
            m_settings.movementLineThickness);
        drawList->AddCircle(
            ImVec2(endX, endY),
            m_settings.destinationMarkerRadius,
            ColorForRarity(target.rarity),
            m_settings.ringSegments,
            m_settings.movementLineThickness);
    }

    bool ProjectFeet(float worldX, float worldY, float worldZ, float terrainHeight, float modelBoundsZ,
                     float& screenX, float& screenY) const {
        bool projected = false;
        float bestX = 0.0f;
        float bestY = -3.4e38f;

        auto tryProject = [&](float z) {
            float x = 0.0f;
            float y = 0.0f;
            if (!ctx()->Render.WorldToScreen(worldX, worldY, z, x, y)) {
                return;
            }
            if (!projected || y > bestY) {
                projected = true;
                bestX = x;
                bestY = y;
            }
        };

        tryProject(worldZ);
        if (terrainHeight != 0.0f) {
            tryProject(terrainHeight);
        }
        if (modelBoundsZ > 0.0f) {
            tryProject(worldZ - modelBoundsZ);
            tryProject(worldZ + modelBoundsZ);
            tryProject(worldZ - (modelBoundsZ * 0.5f));
            tryProject(worldZ + (modelBoundsZ * 0.5f));
        }

        if (!projected) {
            return false;
        }

        screenX = bestX;
        screenY = bestY;
        return true;
    }

    Settings m_settings;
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
