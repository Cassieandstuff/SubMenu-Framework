#pragma once

#include "PCH.h"

namespace SubMenuFramework {

    class PrismaUIManager {
    public:
        static PrismaUIManager* GetSingleton();

        bool Initialize();
        bool IsReady() const;

        bool CreateMasterView();
        void DestroyMasterView();

        void ShowMasterView();
        void HideMasterView();
        bool IsMasterViewVisible() const;

        void InvokeJS(const char* script);
        void InteropCall(const char* functionName, const char* argument);
        void RegisterJSListener(const char* functionName, PRISMA_UI_API::JSListenerCallback callback);
        // Like RegisterJSListener but safe to call before OnDomReady.
        // Queues the listener if the view isn't ready yet; flushes on OnDomReady.
        void RegisterJSListenerOrQueue(const char* functionName, PRISMA_UI_API::JSListenerCallback callback);

        PRISMA_UI_API::IVPrismaUI1* GetAPI() const { return api_; }
        PrismaView GetMasterView() const { return masterView_; }

    private:
        PrismaUIManager() = default;
        ~PrismaUIManager() = default;
        PrismaUIManager(const PrismaUIManager&) = delete;
        PrismaUIManager& operator=(const PrismaUIManager&) = delete;

        static void OnDomReady(PrismaView view);

        PRISMA_UI_API::IVPrismaUI1* api_ = nullptr;
        PrismaView masterView_ = 0;
        bool ready_ = false;

        // Listeners registered before OnDomReady fires are queued here
        // and flushed once the view is ready.
        struct PendingListener {
            std::string name;
            PRISMA_UI_API::JSListenerCallback callback;
        };
        std::vector<PendingListener> pendingListeners_;
    };

}
