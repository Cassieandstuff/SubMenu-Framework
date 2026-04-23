#pragma once

#include "PCH.h"

namespace SubMenuFramework {

    class JournalMenuHook final :
        public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
        public RE::BSTEventSink<RE::InputEvent*> {
    public:
        static JournalMenuHook* GetSingleton();

        void Install();

    protected:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::MenuOpenCloseEvent* a_event,
            RE::BSTEventSource<RE::MenuOpenCloseEvent>* a_eventSource) override;

        RE::BSEventNotifyControl ProcessEvent(
            RE::InputEvent* const* a_event,
            RE::BSTEventSource<RE::InputEvent*>* a_eventSource) override;

    private:
        static constexpr int kStatsTabIndex = 1;

        JournalMenuHook() = default;
        ~JournalMenuHook() override = default;
        JournalMenuHook(const JournalMenuHook&) = delete;
        JournalMenuHook& operator=(const JournalMenuHook&) = delete;

        void OnJournalClose();
        void UpdateStatsTabState(RE::JournalMenu* journal);

        int  GetCurrentTab(RE::JournalMenu* journal);
        void HideStatsFader(RE::JournalMenu* journal);
        void ShowStatsFader(RE::JournalMenu* journal);

        static void Hook_AdvanceMovie(RE::IMenu* a_menu, float a_interval, std::uint32_t a_currentTime);
        static inline REL::Relocation<decltype(&Hook_AdvanceMovie)> originalAdvanceMovie_;

        bool statsFaderHidden_ = false;
        bool viewShowing_ = false;
        bool journalOpen_ = false;
    };

}
