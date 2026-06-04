#include "PluginSDK.h"
#include "imgui.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct DumpNode {
    uintptr_t address = 0;
    uintptr_t parent = 0;
    int depth = 0;
    int childIndex = -1;
    std::vector<int> path;
    PluginSDK::UiElement element;
    std::string stringId;
    std::string text;
    bool hasRect = false;
    float rectX = 0.0f;
    float rectY = 0.0f;
    float rectW = 0.0f;
    float rectH = 0.0f;
    std::vector<uintptr_t> children;
};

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

std::string ToLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool ContainsInsensitive(const std::string& haystack, const std::string& needle) {
    return ToLower(haystack).find(ToLower(needle)) != std::string::npos;
}

uintptr_t ParseAddress(const char* input) {
    if (!input || !*input) {
        return 0;
    }

    std::string value(input);
    value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) {
        return std::isspace(c) != 0;
    }), value.end());

    int base = 16;
    size_t start = 0;
    if (value.rfind("0x", 0) == 0 || value.rfind("0X", 0) == 0) {
        start = 2;
    }

    uintptr_t result = 0;
    for (size_t i = start; i < value.size(); ++i) {
        const char c = value[i];
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        if (c >= 'a' && c <= 'f') digit = 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') digit = 10 + (c - 'A');
        if (digit < 0 || digit >= base) {
            return 0;
        }
        result = (result * static_cast<uintptr_t>(base)) + static_cast<uintptr_t>(digit);
    }
    return result;
}

void WritePathJson(std::ostream& out, const std::vector<int>& path) {
    out << "[";
    for (size_t i = 0; i < path.size(); ++i) {
        if (i > 0) out << ",";
        out << path[i];
    }
    out << "]";
}

void WriteAddressArrayJson(std::ostream& out, const std::vector<uintptr_t>& addresses) {
    out << "[";
    for (size_t i = 0; i < addresses.size(); ++i) {
        if (i > 0) out << ",";
        out << "\"" << Hex(addresses[i]) << "\"";
    }
    out << "]";
}

void WriteNodeJson(std::ostream& out, const DumpNode& node) {
    const auto& e = node.element;
    out << "{";
    out << "\"address\":\"" << Hex(node.address) << "\",";
    out << "\"parent\":\"" << Hex(node.parent) << "\",";
    out << "\"depth\":" << node.depth << ",";
    out << "\"childIndex\":" << node.childIndex << ",";
    out << "\"path\":";
    WritePathJson(out, node.path);
    out << ",";
    out << "\"valid\":" << (e.Valid ? "true" : "false") << ",";
    out << "\"visible\":" << (e.IsVisible ? "true" : "false") << ",";
    out << "\"childCount\":" << e.ChildCount << ",";
    out << "\"stringId\":\"" << JsonEscape(node.stringId) << "\",";
    out << "\"text\":\"" << JsonEscape(node.text) << "\",";
    out << "\"rect\":{";
    out << "\"valid\":" << (node.hasRect ? "true" : "false") << ",";
    out << "\"x\":" << node.rectX << ",";
    out << "\"y\":" << node.rectY << ",";
    out << "\"w\":" << node.rectW << ",";
    out << "\"h\":" << node.rectH << "},";
    out << "\"relative\":{";
    out << "\"x\":" << e.RelativeX << ",";
    out << "\"y\":" << e.RelativeY << ",";
    out << "\"positionModX\":" << e.PositionModX << ",";
    out << "\"positionModY\":" << e.PositionModY << ",";
    out << "\"width\":" << e.UnscaledWidth << ",";
    out << "\"height\":" << e.UnscaledHeight << ",";
    out << "\"scale\":" << e.LocalScaleMultiplier << "},";
    out << "\"flags\":" << e.Flags << ",";
    out << "\"elementType\":" << e.ElementType << ",";
    out << "\"scaleIndex\":" << static_cast<int>(e.ScaleIndex) << ",";
    out << "\"stringIdAddress\":\"" << Hex(e.StringIdAddress) << "\",";
    out << "\"children\":";
    WriteAddressArrayJson(out, node.children);
    out << "}";
}

}  // namespace

class UiInspectorPlugin final : public PluginSDK::Plugin {
public:
    const char* GetName() const override {
        return "UiInspector";
    }

    void OnEnable(bool) override {
        if (!HostCompatible()) {
            return;
        }
        AttachImGui();
        ctx()->Log.Info("UiInspector enabled");
    }

    void OnDisable() override {
        if (HostCompatible()) {
            ctx()->Log.Info("UiInspector disabled");
        }
    }

    void DrawSettings() override {
        if (!HostCompatible()) {
            return;
        }

        AttachImGui();
        ImGui::InputText("Parent address", m_addressInput.data(), m_addressInput.size());
        ImGui::InputText("Search", m_searchInput.data(), m_searchInput.size());
        ImGui::InputInt("Max depth", &m_maxDepth);
        ImGui::InputInt("Max nodes", &m_maxNodes);
        m_maxDepth = std::clamp(m_maxDepth, 0, 64);
        m_maxNodes = std::clamp(m_maxNodes, 1, 100000);

        if (ImGui::Button("Dump Subtree")) {
            Dump(ParseAddress(m_addressInput.data()), "subtree");
        }
        ImGui::SameLine();
        if (ImGui::Button("Dump UI Root")) {
            Dump(ctx()->Ui.GetUiRoot(), "uiRoot");
        }
        ImGui::SameLine();
        if (ImGui::Button("Dump Game UI Root")) {
            Dump(ctx()->Ui.GetGameUiRoot(), "gameUiRoot");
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

    void Dump(uintptr_t root, const char* source) {
        if (root == 0) {
            m_status = "No valid root address";
            ctx()->Log.Warn("UiInspector dump skipped; no valid root address");
            return;
        }

        m_nodes.clear();
        m_hits.clear();
        m_nonEmptyTextCount = 0;
        m_nonEmptyStringIdCount = 0;
        std::vector<int> path;
        Visit(root, 0, -1, path);

        const auto dir = ConfigDir();
        if (dir.empty()) {
            m_status = "No plugin directory";
            return;
        }

        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (ec) {
            m_status = "Could not create config dir";
            ctx()->Log.Warn("UiInspector could not create config directory");
            return;
        }

        WriteDump(dir / "ui_dump.json", source, root);
        WriteHits(dir / "ui_hits.json", source, root);

        std::ostringstream status;
        status << "Dumped " << m_nodes.size() << " nodes, " << m_hits.size() << " hits"
               << " | text " << m_nonEmptyTextCount
               << " | stringId " << m_nonEmptyStringIdCount;
        m_status = status.str();
        ctx()->Log.Info(m_status.c_str());
    }

    void Visit(uintptr_t address, int depth, int childIndex, std::vector<int>& path) {
        if (address == 0 || depth > m_maxDepth || static_cast<int>(m_nodes.size()) >= m_maxNodes) {
            return;
        }

        DumpNode node;
        node.address = address;
        node.depth = depth;
        node.childIndex = childIndex;
        node.path = path;
        node.element = ctx()->Ui.Read(address);
        node.parent = node.element.ParentAddress;
        node.stringId = ctx()->Ui.GetStringId(address);
        node.text = ctx()->Ui.GetText(address);
        node.hasRect = ctx()->Ui.ComputeScreenRect(address, node.rectX, node.rectY, node.rectW, node.rectH);
        node.children = ctx()->Ui.GetChildren(address);

        if (!node.text.empty()) {
            ++m_nonEmptyTextCount;
        }
        if (!node.stringId.empty()) {
            ++m_nonEmptyStringIdCount;
        }

        if (IsHit(node)) {
            m_hits.push_back(node);
        }
        m_nodes.push_back(node);

        if (!node.element.Valid || depth >= m_maxDepth) {
            return;
        }

        for (size_t i = 0; i < node.children.size(); ++i) {
            if (static_cast<int>(m_nodes.size()) >= m_maxNodes) {
                return;
            }
            path.push_back(static_cast<int>(i));
            Visit(node.children[i], depth + 1, static_cast<int>(i), path);
            path.pop_back();
        }
    }

    bool IsHit(const DumpNode& node) const {
        const std::string query(m_searchInput.data());
        if (query.empty()) {
            return true;
        }
        return ContainsInsensitive(node.text, query) || ContainsInsensitive(node.stringId, query);
    }

    void WriteDump(const std::filesystem::path& path, const char* source, uintptr_t root) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) {
            ctx()->Log.Warn("UiInspector could not write ui_dump.json");
            return;
        }

        out << "{\n";
        out << "  \"source\":\"" << source << "\",\n";
        out << "  \"root\":\"" << Hex(root) << "\",\n";
        out << "  \"search\":\"" << JsonEscape(std::string(m_searchInput.data())) << "\",\n";
        out << "  \"maxDepth\":" << m_maxDepth << ",\n";
        out << "  \"maxNodes\":" << m_maxNodes << ",\n";
        out << "  \"nodeCount\":" << m_nodes.size() << ",\n";
        out << "  \"nonEmptyTextCount\":" << m_nonEmptyTextCount << ",\n";
        out << "  \"nonEmptyStringIdCount\":" << m_nonEmptyStringIdCount << ",\n";
        out << "  \"nodes\":[\n";
        for (size_t i = 0; i < m_nodes.size(); ++i) {
            out << "    ";
            WriteNodeJson(out, m_nodes[i]);
            out << (i + 1 < m_nodes.size() ? ",\n" : "\n");
        }
        out << "  ]\n";
        out << "}\n";
    }

    void WriteHits(const std::filesystem::path& path, const char* source, uintptr_t root) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) {
            ctx()->Log.Warn("UiInspector could not write ui_hits.json");
            return;
        }

        out << "{\n";
        out << "  \"source\":\"" << source << "\",\n";
        out << "  \"root\":\"" << Hex(root) << "\",\n";
        out << "  \"search\":\"" << JsonEscape(std::string(m_searchInput.data())) << "\",\n";
        out << "  \"nodeCount\":" << m_nodes.size() << ",\n";
        out << "  \"nonEmptyTextCount\":" << m_nonEmptyTextCount << ",\n";
        out << "  \"nonEmptyStringIdCount\":" << m_nonEmptyStringIdCount << ",\n";
        out << "  \"hitCount\":" << m_hits.size() << ",\n";
        out << "  \"hits\":[\n";
        for (size_t i = 0; i < m_hits.size(); ++i) {
            out << "    ";
            WriteNodeJson(out, m_hits[i]);
            out << (i + 1 < m_hits.size() ? ",\n" : "\n");
        }
        out << "  ]\n";
        out << "}\n";
    }

    std::array<char, 64> m_addressInput = {};
    std::array<char, 128> m_searchInput = {};
    int m_maxDepth = 8;
    int m_maxNodes = 2000;
    std::string m_status = "Idle";
    size_t m_nonEmptyTextCount = 0;
    size_t m_nonEmptyStringIdCount = 0;
    std::vector<DumpNode> m_nodes;
    std::vector<DumpNode> m_hits;
};

extern "C" PLUGIN_API PluginSDK::Plugin* CreatePlugin() {
    return new UiInspectorPlugin();
}

extern "C" PLUGIN_API void DestroyPlugin(PluginSDK::Plugin* plugin) {
    delete plugin;
}
