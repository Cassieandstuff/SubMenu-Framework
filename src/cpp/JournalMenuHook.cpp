#include "JournalMenuHook.h"
#include "PrismaUIManager.h"
#include "TabManager.h"

namespace SubMenuFramework {

    static constexpr const char* kStatsFaderPath = "_root.QuestJournalFader.Menu_mc.StatsFader";
    static constexpr const char* kMenuMcPath = "_root.QuestJournalFader.Menu_mc";
    static constexpr std::size_t kAdvanceMovieVFuncIdx = 0x5;

    JournalMenuHook* JournalMenuHook::GetSingleton() {
        static JournalMenuHook singleton;
        return &singleton;
    }

    void JournalMenuHook::Install() {
        auto ui = RE::UI::GetSingleton();
        if (ui) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(this);
            spdlog::info("SubMenuFramework: JournalMenuHook installed.");
        } else {
            spdlog::error("SubMenuFramework: Failed to get UI singleton for event sink.");
        }

        auto* inputManager = RE::BSInputDeviceManager::GetSingleton();
        if (inputManager) {
            inputManager->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(this));
            spdlog::info("SubMenuFramework: Input event sink installed.");
        }

        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_JournalMenu[0] };
        originalAdvanceMovie_ = vtable.write_vfunc(kAdvanceMovieVFuncIdx, Hook_AdvanceMovie);
        spdlog::info("SubMenuFramework: AdvanceMovie hook installed.");
    }

    void JournalMenuHook::Hook_AdvanceMovie(RE::IMenu* a_menu, float a_interval, std::uint32_t a_currentTime) {
        originalAdvanceMovie_(a_menu, a_interval, a_currentTime);

        auto* self = GetSingleton();
        if (!self->journalOpen_) return;

        self->UpdateStatsTabState(static_cast<RE::JournalMenu*>(a_menu));
    }

    RE::BSEventNotifyControl JournalMenuHook::ProcessEvent(
        const RE::MenuOpenCloseEvent* a_event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) {

        if (!a_event || a_event->menuName != RE::JournalMenu::MENU_NAME) {
            return RE::BSEventNotifyControl::kContinue;
        }

        if (a_event->opening) {
            journalOpen_ = true;
            statsFaderHidden_ = false;
            viewShowing_ = false;
            spdlog::debug("SubMenuFramework: Journal Menu opened.");
        } else {
            OnJournalClose();
            journalOpen_ = false;
        }

        return RE::BSEventNotifyControl::kContinue;
    }

    RE::BSEventNotifyControl JournalMenuHook::ProcessEvent(
        RE::InputEvent* const* a_event,
        RE::BSTEventSource<RE::InputEvent*>*) {

        if (!journalOpen_ || !viewShowing_ || !a_event) {
            return RE::BSEventNotifyControl::kContinue;
        }

        auto* prisma = PrismaUIManager::GetSingleton();
        if (!prisma->IsReady()) return RE::BSEventNotifyControl::kContinue;

        bool handled = false;

        for (auto event = *a_event; event; event = event->next) {

            // Re-evaluate per event so a tab switch mid-batch doesn't stale-route later events.
            const bool isGeneralStats = [&]() {
                auto* tab = TabManager::GetSingleton()->GetCurrentTab();
                return tab && tab->name == "General Stats";
            }();

            // ---- Thumbstick axis events (gamepad left stick / right stick) ----
            // These fire as kThumbstick, not kButton. We convert sustained axis
            // deflection into discrete Up/Down/Left/Right nav calls using a small
            // deadzone and a repeat timer baked into the held-value threshold.
            if (event->eventType == RE::INPUT_EVENT_TYPE::kThumbstick) {
                auto* thumb = event->AsThumbstickEvent();
                if (!thumb) continue;
                constexpr float kDeadzone = 0.5f;
                const float x = thumb->xValue;
                const float y = thumb->yValue;
                if (!isGeneralStats) {
                    if      (y >  kDeadzone) { prisma->InteropCall("SMF_NavUp",    ""); handled = true; }
                    else if (y < -kDeadzone) { prisma->InteropCall("SMF_NavDown",  ""); handled = true; }
                    else if (x < -kDeadzone) { prisma->InteropCall("SMF_NavLeft",  ""); handled = true; }
                    else if (x >  kDeadzone) { prisma->InteropCall("SMF_NavRight", ""); handled = true; }
                } else {
                    if      (y >  kDeadzone) { prisma->InteropCall("SMF_PrevCategory", ""); handled = true; }
                    else if (y < -kDeadzone) { prisma->InteropCall("SMF_NextCategory", ""); handled = true; }
                }
                continue;
            }

            if (event->eventType != RE::INPUT_EVENT_TYPE::kButton) continue;

            auto* button = event->AsButtonEvent();
            if (!button || !button->IsDown()) continue;

            auto userEvent = button->QUserEvent();
            auto device    = button->device.get();
            auto idCode    = button->GetIDCode();

            // Tab switching — always active regardless of which sub-tab is open.
            bool prevTab = false;
            bool nextTab = false;
            if (device == RE::INPUT_DEVICE::kGamepad) {
                prevTab = (idCode == 0x0100);  // LB
                nextTab = (idCode == 0x0200);  // RB
            } else if (device == RE::INPUT_DEVICE::kKeyboard) {
                prevTab = (idCode == 0x10);    // Q
                nextTab = (idCode == 0x12);    // E
            }
            if (prevTab && TabManager::GetSingleton()->GetTabCount() > 1) {
                TabManager::GetSingleton()->SwitchToPrev();
                handled = true;
                continue;
            }
            if (nextTab && TabManager::GetSingleton()->GetTabCount() > 1) {
                TabManager::GetSingleton()->SwitchToNext();
                handled = true;
                continue;
            }

            // Directional / accept — routed per active tab.
            if (isGeneralStats) {
                if (userEvent == "Up")   { prisma->InteropCall("SMF_PrevCategory", ""); handled = true; }
                if (userEvent == "Down") { prisma->InteropCall("SMF_NextCategory", ""); handled = true; }
            } else {
                if      (userEvent == "Up")     { prisma->InteropCall("SMF_NavUp",     ""); handled = true; }
                else if (userEvent == "Down")   { prisma->InteropCall("SMF_NavDown",   ""); handled = true; }
                else if (userEvent == "Left")   { prisma->InteropCall("SMF_NavLeft",   ""); handled = true; }
                else if (userEvent == "Right")  { prisma->InteropCall("SMF_NavRight",  ""); handled = true; }
                else if (userEvent == "Accept") { prisma->InteropCall("SMF_NavAccept", ""); handled = true; }
                else if (userEvent == "Cancel") { prisma->InteropCall("SMF_NavCancel", ""); handled = true; }
            }
        }

        return handled ? RE::BSEventNotifyControl::kStop : RE::BSEventNotifyControl::kContinue;
    }

    void JournalMenuHook::OnJournalClose() {
        spdlog::debug("SubMenuFramework: Journal Menu closed.");

        if (statsFaderHidden_) {
            auto ui = RE::UI::GetSingleton();
            if (ui) {
                auto journal = ui->GetMenu<RE::JournalMenu>(RE::JournalMenu::MENU_NAME);
                if (journal) {
                    ShowStatsFader(journal.get());
                }
            }
        }

        if (viewShowing_) {
            auto* prisma = PrismaUIManager::GetSingleton();
            if (prisma->IsReady()) {
                TabManager::GetSingleton()->DeactivateCurrentTab();
                prisma->HideMasterView();
            }
            viewShowing_ = false;
        }
    }

    void JournalMenuHook::UpdateStatsTabState(RE::JournalMenu* journal) {
        int currentTab = GetCurrentTab(journal);
        if (currentTab < 0) return;

        bool onStatsTab = (currentTab == kStatsTabIndex);
        auto* prisma = PrismaUIManager::GetSingleton();

        if (onStatsTab && !viewShowing_) {
            HideStatsFader(journal);
            if (prisma->IsReady()) {
                prisma->ShowMasterView();
                TabManager::GetSingleton()->ActivateCurrentTab();
                viewShowing_ = true;
                spdlog::debug("SubMenuFramework: Stats tab active — view shown.");
            }
        } else if (onStatsTab && viewShowing_ && !statsFaderHidden_) {
            HideStatsFader(journal);
        } else if (!onStatsTab && viewShowing_) {
            ShowStatsFader(journal);
            if (prisma->IsReady()) {
                prisma->HideMasterView();
                viewShowing_ = false;
                spdlog::debug("SubMenuFramework: Stats tab inactive — view hidden.");
            }
        }
    }

    int JournalMenuHook::GetCurrentTab(RE::JournalMenu* journal) {
        if (!journal) return -1;

        auto view = journal->questsTab.view;
        if (!view) view = journal->uiMovie;
        if (!view) return -1;

        RE::GFxValue menuMc;
        if (!view->GetVariable(&menuMc, kMenuMcPath)) return -1;

        RE::GFxValue tabVal;
        if (menuMc.GetMember("iCurrentTab", &tabVal) && tabVal.IsNumber()) {
            return static_cast<int>(tabVal.GetNumber());
        }
        return -1;
    }

    void JournalMenuHook::HideStatsFader(RE::JournalMenu* journal) {
        if (!journal || statsFaderHidden_) return;

        auto view = journal->statsTab.view;
        if (!view) return;

        RE::GFxValue statsFader;
        if (view->GetVariable(&statsFader, kStatsFaderPath)) {
            statsFader.SetMember("_visible", false);
            statsFaderHidden_ = true;
        }
    }

    void JournalMenuHook::ShowStatsFader(RE::JournalMenu* journal) {
        if (!journal || !statsFaderHidden_) return;

        auto view = journal->statsTab.view;
        if (!view) return;

        RE::GFxValue statsFader;
        if (view->GetVariable(&statsFader, kStatsFaderPath)) {
            statsFader.SetMember("_visible", true);
            statsFaderHidden_ = false;
        }
    }

}
