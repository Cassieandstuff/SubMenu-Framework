#include "TabManager.h"
#include "PrismaUIManager.h"
#include "SubMenuFramework/SMF_API.h"

namespace SubMenuFramework {

    TabManager* TabManager::GetSingleton() {
        static TabManager singleton;
        return &singleton;
    }

    bool TabManager::RegisterTab(const TabInfo& tab) {
        for (const auto& existing : tabs_) {
            if (existing.name == tab.name) {
                spdlog::warn("SubMenuFramework: Tab '{}' already registered.", tab.name);
                return false;
            }
        }

        tabs_.push_back(tab);
        SortTabs();
        spdlog::info("SubMenuFramework: Tab '{}' registered (priority {}).", tab.name, tab.priority);

        SendTabListToUI();
        return true;
    }

    void TabManager::SwitchToNext() {
        if (tabs_.empty()) return;
        auto next = (currentIndex_ + 1) % tabs_.size();
        SwitchTo(next);
    }

    void TabManager::SwitchToPrev() {
        if (tabs_.empty()) return;
        auto prev = (currentIndex_ == 0) ? tabs_.size() - 1 : currentIndex_ - 1;
        SwitchTo(prev);
    }

    void TabManager::SwitchTo(std::size_t index) {
        if (index >= tabs_.size()) return;

        DeactivateCurrentTab();
        currentIndex_ = index;
        SendTabSwitchToUI(index);
        ActivateCurrentTab();
    }

    void TabManager::ActivateCurrentTab() {
        if (currentIndex_ < tabs_.size() && tabs_[currentIndex_].onSelected) {
            tabs_[currentIndex_].onSelected();
        }
    }

    void TabManager::DeactivateCurrentTab() {
        if (currentIndex_ < tabs_.size() && tabs_[currentIndex_].onDeselected) {
            tabs_[currentIndex_].onDeselected();
        }
    }

    const TabInfo* TabManager::GetCurrentTab() const {
        if (currentIndex_ < tabs_.size()) {
            return &tabs_[currentIndex_];
        }
        return nullptr;
    }

    void TabManager::SortTabs() {
        std::sort(tabs_.begin(), tabs_.end(), [](const TabInfo& a, const TabInfo& b) {
            return a.priority < b.priority;
        });
    }

    void TabManager::SendTabListToUI() {
        auto* prisma = PrismaUIManager::GetSingleton();
        if (!prisma->IsReady()) return;

        auto escapeJson = [](const std::string& s) {
            std::string out;
            out.reserve(s.size());
            for (char c : s) {
                if      (c == '\\') out += "\\\\";
                else if (c == '"')  out += "\\\"";
                else if (c == '\n') out += "\\n";
                else if (c == '\r') out += "\\r";
                else if (c == '\t') out += "\\t";
                else                out += c;
            }
            return out;
        };

        std::string json = "[";
        for (std::size_t i = 0; i < tabs_.size(); ++i) {
            if (i > 0) json += ",";
            json += std::format(R"({{"name":"{}","htmlPath":"{}","index":{}}})",
                escapeJson(tabs_[i].name), escapeJson(tabs_[i].htmlPath), i);
        }
        json += "]";

        prisma->InteropCall("SMF_SetTabs", json.c_str());
    }

    void TabManager::SendTabSwitchToUI(std::size_t index) {
        auto* prisma = PrismaUIManager::GetSingleton();
        if (!prisma->IsReady()) return;

        prisma->InteropCall("SMF_SwitchTab", std::to_string(index).c_str());
    }

}

extern "C" __declspec(dllexport) bool SMF_RegisterTab(const SubMenuFramework::TabRegistration* reg) {
    if (!reg || !reg->name || !reg->htmlPath) {
        spdlog::error("SubMenuFramework: SMF_RegisterTab called with invalid parameters.");
        return false;
    }

    SubMenuFramework::TabInfo tab;
    tab.name = reg->name;
    tab.priority = reg->priority;
    tab.htmlPath = reg->htmlPath;

    if (reg->onSelected) {
        auto fn = reg->onSelected;
        tab.onSelected = [fn]() { fn(); };
    }
    if (reg->onDeselected) {
        auto fn = reg->onDeselected;
        tab.onDeselected = [fn]() { fn(); };
    }

    return SubMenuFramework::TabManager::GetSingleton()->RegisterTab(tab);
}

extern "C" __declspec(dllexport) void SMF_SendToActiveTab(const char* functionName, const char* argument) {
    auto* prisma = SubMenuFramework::PrismaUIManager::GetSingleton();
    if (!prisma->IsReady()) return;
    if (!functionName) return;

    // Validate functionName: only allow JS identifier characters to prevent injection.
    for (const char* p = functionName; *p; ++p) {
        if (!std::isalnum(static_cast<unsigned char>(*p)) && *p != '_') {
            spdlog::error("SubMenuFramework: SMF_SendToActiveTab — invalid functionName '{}'.", functionName);
            return;
        }
    }

    // Escape the argument for safe embedding in a JS single-quoted string.
    std::string out;
    if (argument) {
        out.reserve(std::strlen(argument));
        for (const char* p = argument; *p; ++p) {
            if      (*p == '\\') out += "\\\\";
            else if (*p == '\'') out += "\\'";
            else if (*p == '\n') out += "\\n";
            else if (*p == '\r') out += "\\r";
            else if (*p == '\t') out += "\\t";
            else                 out += *p;
        }
    }

    auto script = std::format(
        "try {{ var f = document.getElementById('tab-content'); "
        "if (f && f.contentWindow && f.contentWindow.{0}) {{ f.contentWindow.{0}('{1}'); }} }} catch(e) {{}}",
        functionName, out);

    prisma->InvokeJS(script.c_str());
}

// SMF_RegisterListener — lets external plugins register a JS interop listener
// on SMF's master PrismaUI view. Safe to call at any time after kPostLoad;
// listeners arriving before OnDomReady are queued and flushed automatically.
extern "C" __declspec(dllexport) void SMF_RegisterListener(
    const char* functionName, PRISMA_UI_API::JSListenerCallback callback)
{
    if (!functionName || !callback) return;
    auto* prisma = SubMenuFramework::PrismaUIManager::GetSingleton();
    prisma->RegisterJSListenerOrQueue(functionName, callback);
}
