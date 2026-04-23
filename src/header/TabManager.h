#pragma once

#include "PCH.h"

namespace SubMenuFramework {

    struct TabInfo {
        std::string name;
        int32_t     priority = 0;
        std::string htmlPath;

        using OnTabSelectedFn = std::function<void()>;
        using OnTabDeselectedFn = std::function<void()>;

        OnTabSelectedFn   onSelected;
        OnTabDeselectedFn onDeselected;
    };

    class TabManager {
    public:
        static TabManager* GetSingleton();

        bool RegisterTab(const TabInfo& tab);

        void SwitchToNext();
        void SwitchToPrev();
        void SwitchTo(std::size_t index);

        void ActivateCurrentTab();
        void DeactivateCurrentTab();

        const TabInfo* GetCurrentTab() const;
        std::size_t    GetCurrentIndex() const { return currentIndex_; }
        std::size_t    GetTabCount() const { return tabs_.size(); }

        const std::vector<TabInfo>& GetTabs() const { return tabs_; }

        void SendTabListToUI();

    private:
        TabManager() = default;
        ~TabManager() = default;
        TabManager(const TabManager&) = delete;
        TabManager& operator=(const TabManager&) = delete;

        void SortTabs();
        void SendTabSwitchToUI(std::size_t index);

        std::vector<TabInfo> tabs_;
        std::size_t          currentIndex_ = 0;
    };

}
