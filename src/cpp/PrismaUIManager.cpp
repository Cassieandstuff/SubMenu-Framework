#include "PrismaUIManager.h"
#include "TabManager.h"

namespace SubMenuFramework {

    static constexpr const char* kMasterViewPath = "SubMenuFramework/submenu.html";

    PrismaUIManager* PrismaUIManager::GetSingleton() {
        static PrismaUIManager singleton;
        return &singleton;
    }

    bool PrismaUIManager::Initialize() {
        spdlog::info("SubMenuFramework: Requesting PrismaUI API...");

        auto* rawAPI = PRISMA_UI_API::RequestPluginAPI(PRISMA_UI_API::InterfaceVersion::V1);
        if (!rawAPI) {
            spdlog::error("SubMenuFramework: PrismaUI not found. Make sure PrismaUI.dll is installed.");
            return false;
        }

        api_ = static_cast<PRISMA_UI_API::IVPrismaUI1*>(rawAPI);
        spdlog::info("SubMenuFramework: PrismaUI API acquired.");
        return true;
    }

    bool PrismaUIManager::IsReady() const {
        return api_ != nullptr && masterView_ != 0;
    }

    bool PrismaUIManager::CreateMasterView() {
        if (!api_) {
            spdlog::error("SubMenuFramework: Cannot create view — PrismaUI API not initialized.");
            return false;
        }

        if (masterView_ != 0 && api_->IsValid(masterView_)) {
            spdlog::debug("SubMenuFramework: Master view already exists.");
            return true;
        }

        spdlog::info("SubMenuFramework: Creating master view from '{}'", kMasterViewPath);
        masterView_ = api_->CreateView(kMasterViewPath, OnDomReady);

        if (masterView_ == 0) {
            spdlog::error("SubMenuFramework: Failed to create master view.");
            return false;
        }

        api_->SetOrder(masterView_, 100);
        api_->Hide(masterView_);
        spdlog::info("SubMenuFramework: Master view created (hidden, order=100). View ID: {}", masterView_);
        return true;
    }

    void PrismaUIManager::DestroyMasterView() {
        if (api_ && masterView_ != 0) {
            api_->Destroy(masterView_);
            masterView_ = 0;
            ready_ = false;
            spdlog::info("SubMenuFramework: Master view destroyed.");
        }
    }

    void PrismaUIManager::ShowMasterView() {
        if (api_ && masterView_ != 0) {
            bool valid = api_->IsValid(masterView_);
            bool hidden = api_->IsHidden(masterView_);
            int order = api_->GetOrder(masterView_);
            spdlog::debug("SubMenuFramework: ShowMasterView — valid={}, hidden={}, order={}", valid, hidden, order);

            api_->Show(masterView_);
            spdlog::debug("SubMenuFramework: Master view shown.");
        }
    }

    void PrismaUIManager::HideMasterView() {
        if (api_ && masterView_ != 0) {
            api_->Hide(masterView_);
            spdlog::debug("SubMenuFramework: Master view hidden.");
        }
    }

    bool PrismaUIManager::IsMasterViewVisible() const {
        if (api_ && masterView_ != 0) {
            return !api_->IsHidden(masterView_);
        }
        return false;
    }

    void PrismaUIManager::InvokeJS(const char* script) {
        if (api_ && masterView_ != 0) {
            api_->Invoke(masterView_, script);
        }
    }

    void PrismaUIManager::InteropCall(const char* functionName, const char* argument) {
        if (api_ && masterView_ != 0) {
            api_->InteropCall(masterView_, functionName, argument);
        }
    }

    void PrismaUIManager::RegisterJSListener(const char* functionName, PRISMA_UI_API::JSListenerCallback callback) {
        if (api_ && masterView_ != 0) {
            api_->RegisterJSListener(masterView_, functionName, callback);
        }
    }

    void PrismaUIManager::RegisterJSListenerOrQueue(const char* functionName, PRISMA_UI_API::JSListenerCallback callback) {
        if (ready_ && api_ && masterView_ != 0) {
            api_->RegisterJSListener(masterView_, functionName, callback);
            spdlog::debug("SubMenuFramework: JS listener '{}' registered immediately.", functionName);
        } else {
            pendingListeners_.push_back({ functionName, callback });
            spdlog::debug("SubMenuFramework: JS listener '{}' queued (view not ready yet).", functionName);
        }
    }

    void PrismaUIManager::OnDomReady([[maybe_unused]] PrismaView view) {
        spdlog::info("SubMenuFramework: Master view DOM ready.");
        auto* mgr = GetSingleton();
        mgr->ready_ = true;

        mgr->RegisterJSListener("SMF_OnTabSwitch", [](const char* argument) {
            spdlog::debug("SubMenuFramework: Tab switch event from JS: {}", argument ? argument : "null");
        });

        // Flush any listeners that were registered before the view was ready.
        for (auto& pending : mgr->pendingListeners_) {
            mgr->api_->RegisterJSListener(mgr->masterView_, pending.name.c_str(), pending.callback);
            spdlog::info("SubMenuFramework: Flushed queued JS listener '{}'.", pending.name);
        }
        mgr->pendingListeners_.clear();

        TabManager::GetSingleton()->SendTabListToUI();
    }

}
