#include "PCH.h"
#include "PrismaUIManager.h"
#include "JournalMenuHook.h"
#include "TabManager.h"

namespace SubMenuFramework {

    static void RegisterDefaultTabs() {
        TabInfo generalStats;
        generalStats.name = "General Stats";
        generalStats.priority = 0;
        generalStats.htmlPath = "SubMenuFramework/stats.html";
        generalStats.onSelected = []() {
            spdlog::debug("SubMenuFramework: General Stats tab selected.");
        };
        generalStats.onDeselected = []() {
            spdlog::debug("SubMenuFramework: General Stats tab deselected.");
        };

        TabManager::GetSingleton()->RegisterTab(generalStats);
    }

    static void OnMessage(SKSE::MessagingInterface::Message* msg) {
        if (!msg) return;
        switch (msg->type) {
            case SKSE::MessagingInterface::kPostLoad: {
                auto* prisma = PrismaUIManager::GetSingleton();
                if (prisma->Initialize()) {
                    prisma->CreateMasterView();
                }
                break;
            }

            case SKSE::MessagingInterface::kDataLoaded: {
                spdlog::info("SubMenuFramework: data loaded.");
                JournalMenuHook::GetSingleton()->Install();
                RegisterDefaultTabs();
                break;
            }

            case SKSE::MessagingInterface::kPostLoadGame:
            case SKSE::MessagingInterface::kNewGame:
                break;

            default:
                break;
        }
    }

}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse) {
    SKSE::Init(a_skse);
    PluginLogger::Init("SubMenuFramework", "SubMenuFramework");
    LOG_INFO("SubMenuFramework loading.");

    auto* messaging = SKSE::GetMessagingInterface();
    if (!messaging) {
        LOG_ERROR("Failed to get messaging interface.");
        return false;
    }
    messaging->RegisterListener(SubMenuFramework::OnMessage);

    LOG_INFO("SubMenuFramework loaded.");
    return true;
}