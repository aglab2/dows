#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "initguid.h"
#include "ddk/hidclass.h"
#include "cfgmgr32.h"

#include "wine/debug.h"

#include "input.h"

WINE_DEFAULT_DEBUG_CHANNEL(cfgmgr);

extern "C" void dows_thread_init();

namespace {

using dows::input::DeviceInfo;

struct Registration
{
    CM_NOTIFY_FILTER filter;
    void *context;
    PCM_NOTIFY_CALLBACK callback;
    bool active = true;
};

class Dispatcher
{
public:
    static Dispatcher &instance()
    {
        static Dispatcher *dispatcher = new Dispatcher;
        return *dispatcher;
    }

    CONFIGRET add(const CM_NOTIFY_FILTER &filter, void *context, PCM_NOTIFY_CALLBACK callback, HCMNOTIFICATION *notify)
    {
        std::call_once(started_, [this] {
            dows::input::subscribe_hotplug([this](bool connected, const DeviceInfo &) { on_hotplug(connected); });
            std::thread([this] { run(); }).detach();
        });

        auto reg = std::make_shared<Registration>();
        reg->filter = filter;
        reg->context = context;
        reg->callback = callback;

        std::lock_guard<std::mutex> lock(mutex_);
        registrations_.push_back(reg);
        *notify = reg.get();
        return CR_SUCCESS;
    }

    CONFIGRET remove(HCMNOTIFICATION notify)
    {
        std::shared_ptr<Registration> reg;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto it = registrations_.begin(); it != registrations_.end(); ++it)
            {
                if (static_cast<HCMNOTIFICATION>(it->get()) != notify) continue;
                reg = *it;
                registrations_.erase(it);
                reg->active = false;
                break;
            }
        }
        if (!reg) return CR_INVALID_DATA;

        /* wait for a callback that may be running for this registration */
        std::lock_guard<std::recursive_mutex> delivery(delivery_);
        return CR_SUCCESS;
    }

private:
    void on_hotplug(bool connected)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(connected);
        cv_.notify_one();
    }

    void run()
    {
        dows_thread_init();
        for (;;)
        {
            std::deque<bool> events;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return !queue_.empty(); });
                events.swap(queue_);
            }

            std::lock_guard<std::recursive_mutex> delivery(delivery_);
            for (bool connected : events) deliver(connected);
        }
    }

    void deliver(bool connected)
    {
        std::vector<std::shared_ptr<Registration>> targets;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            targets = registrations_;
        }

        for (auto &reg : targets)
        {
            bool active;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                active = reg->active;
            }
            if (!active || !matches(reg->filter)) continue;

            std::vector<unsigned char> data = event_data();
            CM_NOTIFY_ACTION action = connected ? CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL : CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL;
            reg->callback((HCMNOTIFICATION)reg.get(), reg->context, action, reinterpret_cast<CM_NOTIFY_EVENT_DATA *>(data.data()), (DWORD)data.size());
        }
    }

    static bool matches(const CM_NOTIFY_FILTER &filter)
    {
        if (filter.FilterType != CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE) return false;
        if (filter.Flags & CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES) return true;
        return IsEqualGUID(filter.u.DeviceInterface.ClassGuid, GUID_DEVINTERFACE_HID);
    }

    /* CM_NOTIFY_EVENT_DATA for a HID device interface, with an empty SymbolicLink */
    static std::vector<unsigned char> event_data()
    {
        const size_t size = offsetof(CM_NOTIFY_EVENT_DATA, u.DeviceInterface.SymbolicLink) + sizeof(WCHAR);
        std::vector<unsigned char> data(size, 0);
        auto *event = reinterpret_cast<CM_NOTIFY_EVENT_DATA *>(data.data());
        event->FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
        event->u.DeviceInterface.ClassGuid = GUID_DEVINTERFACE_HID;
        return data;
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::shared_ptr<Registration>> registrations_;
    std::deque<bool> queue_;

    std::recursive_mutex delivery_;
    std::once_flag started_;
};

} // namespace

extern "C" {

CONFIGRET WINAPI CM_Register_Notification(CM_NOTIFY_FILTER *filter, void *context, PCM_NOTIFY_CALLBACK callback,
                                          HCMNOTIFICATION *notify)
{
    TRACE("filter %p, context %p, callback %p, notify %p.\n", filter, context, callback, notify);

    if (!notify) return CR_FAILURE;
    if (!filter || !callback || filter->cbSize != sizeof(*filter)) return CR_INVALID_DATA;

    if (filter->FilterType != CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE)
        abort();
    if (filter->Flags)
        abort();
    if (!IsEqualGUID(filter->u.DeviceInterface.ClassGuid, GUID_DEVINTERFACE_HID))
        abort();

    return Dispatcher::instance().add(*filter, context, callback, notify);
}

CONFIGRET WINAPI CM_Unregister_Notification(HCMNOTIFICATION notify)
{
    TRACE("notify %p.\n", notify);

    if (!notify) return CR_INVALID_DATA;
    return Dispatcher::instance().remove(notify);
}

} // extern "C"
