#include "PluginSDK.h"
#include "imgui.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string JsonEscape(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 16);
    for (char ch : value) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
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

std::string Hex(uintptr_t value) {
    std::ostringstream out;
    out << "0x" << std::hex << std::uppercase << value;
    return out.str();
}

void WriteStringField(std::ostream& out, const char* name, const std::string& value) {
    out << "\"" << name << "\":\"" << JsonEscape(value) << "\"";
}

}  // namespace

class InventoryInspectorPlugin final : public PluginSDK::Plugin {
public:
    const char* GetName() const override {
        return "InventoryInspector";
    }

    void OnEnable(bool) override {
        AttachImGui();
        ctx()->Log.Info("InventoryInspector enabled");
    }

    void OnDisable() override {
        ctx()->Log.Info("InventoryInspector disabled");
    }

    void DrawSettings() override {
        AttachImGui();

        ImGui::InputInt("Scan inventory id", &m_scanInventoryId);
        ImGui::Checkbox("Read fallback names", &m_readFallbackNames);
        if (ImGui::Button("Scan & Dump")) {
            ScanAndDump();
        }
        ImGui::TextUnformatted(m_status.c_str());
    }

private:
    void AttachImGui() const {
        if (ctx()->ImGuiContext) {
            ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
        }
    }

    std::filesystem::path ConfigDir() const {
        const auto dir = DirectoryPath();
        if (dir.empty()) {
            return {};
        }
        return dir / "config";
    }

    void ScanAndDump() {
        ctx()->Inventory.Scan(m_scanInventoryId);
        const std::vector<PluginSDK::Inventory> inventories = ctx()->Inventory.GetAll();

        const auto dir = ConfigDir();
        if (dir.empty()) {
            m_status = "No plugin directory";
            return;
        }

        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (ec) {
            m_status = "Could not create config dir";
            ctx()->Log.Warn("InventoryInspector could not create config directory");
            return;
        }

        size_t itemCount = 0;
        size_t namedItemCount = 0;
        size_t validGridCount = 0;
        for (const auto& inv : inventories) {
            itemCount += inv.Items.size();
            if (inv.Grid.Valid) {
                ++validGridCount;
            }
            for (const auto& item : inv.Items) {
                if (!item.BaseTypeName.empty() || !item.UniqueName.empty() || !item.Path.empty()) {
                    ++namedItemCount;
                }
            }
        }

        WriteDump(dir / "inventory_dump.json", inventories, itemCount, namedItemCount, validGridCount);

        std::ostringstream status;
        status << "Dumped " << inventories.size() << " inventories"
               << " | items " << itemCount
               << " | named " << namedItemCount
               << " | valid grids " << validGridCount;
        m_status = status.str();
        ctx()->Log.Info(m_status.c_str());
    }

    void WriteDump(const std::filesystem::path& path,
                   const std::vector<PluginSDK::Inventory>& inventories,
                   size_t itemCount,
                   size_t namedItemCount,
                   size_t validGridCount) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) {
            ctx()->Log.Warn("InventoryInspector could not write inventory_dump.json");
            return;
        }

        out << "{\n";
        out << "  \"scanInventoryId\":" << m_scanInventoryId << ",\n";
        out << "  \"inventoryCount\":" << inventories.size() << ",\n";
        out << "  \"itemCount\":" << itemCount << ",\n";
        out << "  \"namedItemCount\":" << namedItemCount << ",\n";
        out << "  \"validGridCount\":" << validGridCount << ",\n";
        out << "  \"inventories\":[\n";
        for (size_t i = 0; i < inventories.size(); ++i) {
            WriteInventoryJson(out, inventories[i], i + 1 < inventories.size());
        }
        out << "  ]\n";
        out << "}\n";
    }

    void WriteInventoryJson(std::ostream& out, const PluginSDK::Inventory& inv, bool trailingComma) const {
        const char* invName = ctx()->Inventory.GetName(inv.InventoryId);
        if (!invName) {
            invName = "";
        }

        out << "    {";
        out << "\"inventoryId\":" << inv.InventoryId << ",";
        WriteStringField(out, "name", invName);
        out << ",";
        out << "\"address\":\"" << Hex(inv.Address) << "\",";
        out << "\"totalBoxesX\":" << inv.TotalBoxesX << ",";
        out << "\"totalBoxesY\":" << inv.TotalBoxesY << ",";
        out << "\"serverRequestCounter\":" << inv.ServerRequestCounter << ",";
        out << "\"grid\":{";
        out << "\"valid\":" << (inv.Grid.Valid ? "true" : "false") << ",";
        out << "\"x\":" << inv.Grid.GridScreenX << ",";
        out << "\"y\":" << inv.Grid.GridScreenY << ",";
        out << "\"cellSize\":" << inv.Grid.CellSize << "},";
        out << "\"itemCount\":" << inv.Items.size() << ",";
        out << "\"items\":[";
        for (size_t i = 0; i < inv.Items.size(); ++i) {
            WriteItemJson(out, inv.Items[i]);
            if (i + 1 < inv.Items.size()) {
                out << ",";
            }
        }
        out << "]}";
        out << (trailingComma ? ",\n" : "\n");
    }

    void WriteItemJson(std::ostream& out, const PluginSDK::InventoryItem& item) const {
        out << "{";
        out << "\"address\":\"" << Hex(item.Address) << "\",";
        out << "\"slotX\":" << item.SlotX << ",";
        out << "\"slotY\":" << item.SlotY << ",";
        out << "\"width\":" << item.Width << ",";
        out << "\"height\":" << item.Height << ",";
        out << "\"stackCount\":" << item.StackCount << ",";
        out << "\"rarity\":" << item.Rarity << ",";
        out << "\"itemLevel\":" << item.ItemLevel << ",";
        out << "\"requiredLevel\":" << item.RequiredLevel << ",";
        out << "\"identified\":" << (item.IsIdentified ? "true" : "false") << ",";
        out << "\"corrupted\":" << (item.IsCorrupted ? "true" : "false") << ",";
        out << "\"currency\":" << (item.IsCurrency ? "true" : "false") << ",";
        out << "\"craftedModCount\":" << item.CraftedModCount << ",";
        WriteStringField(out, "path", item.Path);
        out << ",";
        WriteStringField(out, "baseTypeName", item.BaseTypeName);
        out << ",";
        WriteStringField(out, "uniqueName", item.UniqueName);

        if (m_readFallbackNames && item.Address != 0) {
            out << ",";
            WriteStringField(out, "readPath", ctx()->Inventory.ReadItemPath(item.Address));
            out << ",";
            WriteStringField(out, "readBaseTypeName", ctx()->Inventory.ReadItemBaseTypeName(item.Address));
            out << ",";
            WriteStringField(out, "readUniqueName", ctx()->Inventory.ReadItemUniqueName(item.Address));
            out << ",";
            out << "\"readRarity\":" << ctx()->Inventory.ReadItemRarity(item.Address) << ",";
            out << "\"readStackCount\":" << ctx()->Inventory.ReadItemStackCount(item.Address);
        }

        out << "}";
    }

    int m_scanInventoryId = -1;
    bool m_readFallbackNames = true;
    std::string m_status = "Idle";
};

extern "C" PLUGIN_API PluginSDK::Plugin* CreatePlugin() {
    return new InventoryInspectorPlugin();
}

extern "C" PLUGIN_API void DestroyPlugin(PluginSDK::Plugin* plugin) {
    delete plugin;
}
