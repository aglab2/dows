#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>

#include <atomic>
#include <cstdlib>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include <string.h>

#include "../dows/audio_endpoint.h"

namespace {

using dows::audio::Endpoint;
using dows::audio::EndpointEvent;

LPWSTR co_strdup(const std::wstring &text)
{
    const size_t size = (text.size() + 1) * sizeof(WCHAR);
    auto copy = static_cast<LPWSTR>(CoTaskMemAlloc(size));
    if (copy) memcpy(copy, text.c_str(), size);
    return copy;
}

template <typename Interface>
class ComObject : public Interface
{
public:
    virtual ~ComObject() = default;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!IsEqualIID(iid, __uuidof(IUnknown)) && !IsEqualIID(iid, __uuidof(Interface))) return E_NOINTERFACE;
        *out = static_cast<Interface *>(this);
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG refs = --refs_;
        if (!refs) delete this;
        return refs;
    }

private:
    std::atomic<ULONG> refs_{1};
};

class MMDevice final : public ComObject<IMMDevice>
{
public:
    explicit MMDevice(Endpoint endpoint) : endpoint_(std::move(endpoint)) {}

    HRESULT STDMETHODCALLTYPE Activate(REFIID, DWORD, PROPVARIANT *, void **) override { abort(); }

    /* The id is already the readable name, callers fall back to it */
    HRESULT STDMETHODCALLTYPE OpenPropertyStore(DWORD, IPropertyStore **store) override
    {
        if (!store) return E_POINTER;
        *store = nullptr;
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE GetId(LPWSTR *id) override
    {
        if (!id) return E_POINTER;
        *id = co_strdup(endpoint_.id);
        return *id ? S_OK : E_OUTOFMEMORY;
    }

    HRESULT STDMETHODCALLTYPE GetState(DWORD *) override { abort(); }

private:
    const Endpoint endpoint_;
};

class DeviceCollection final : public ComObject<IMMDeviceCollection>
{
public:
    explicit DeviceCollection(std::vector<Endpoint> endpoints) : endpoints_(std::move(endpoints)) {}

    HRESULT STDMETHODCALLTYPE GetCount(UINT *count) override
    {
        if (!count) return E_POINTER;
        *count = endpoints_.size();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Item(UINT index, IMMDevice **device) override
    {
        if (!device) return E_POINTER;
        *device = nullptr;
        if (index >= endpoints_.size()) return E_INVALIDARG;
        *device = new (std::nothrow) MMDevice(endpoints_[index]);
        return *device ? S_OK : E_OUTOFMEMORY;
    }

private:
    const std::vector<Endpoint> endpoints_;
};

class DeviceEnumerator final : public ComObject<IMMDeviceEnumerator>
{
public:
    ~DeviceEnumerator() override
    {
        if (token_) dows::audio::unsubscribe_endpoints(token_);
    }

    HRESULT STDMETHODCALLTYPE EnumAudioEndpoints(EDataFlow flow, DWORD mask, IMMDeviceCollection **devices) override
    {
        if (!devices) return E_POINTER;
        if (flow != eRender || mask != DEVICE_STATE_ACTIVE) abort();

        *devices = new (std::nothrow) DeviceCollection(dows::audio::endpoints());
        return *devices ? S_OK : E_OUTOFMEMORY;
    }

    HRESULT STDMETHODCALLTYPE GetDefaultAudioEndpoint(EDataFlow, ERole, IMMDevice **) override { abort(); }
    HRESULT STDMETHODCALLTYPE GetDevice(LPCWSTR, IMMDevice **) override { abort(); }

    HRESULT STDMETHODCALLTYPE RegisterEndpointNotificationCallback(IMMNotificationClient *client) override
    {
        if (!client) return E_POINTER;
        if (token_) abort(); /* one client per enumerator */
        token_ = dows::audio::subscribe_endpoints([client](EndpointEvent event, const Endpoint &endpoint) {
            if (event == EndpointEvent::added)
                client->OnDeviceAdded(endpoint.id.c_str());
            else
                client->OnDeviceRemoved(endpoint.id.c_str());
        });
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE UnregisterEndpointNotificationCallback(IMMNotificationClient *client) override
    {
        if (!client) return E_POINTER;
        if (!token_) return E_NOTFOUND;
        dows::audio::unsubscribe_endpoints(token_);
        token_ = 0;
        return S_OK;
    }

private:
    uint64_t token_ = 0;
};

class ClassFactory final : public ComObject<IClassFactory>
{
public:
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto enumerator = new (std::nothrow) DeviceEnumerator;
        if (!enumerator) return E_OUTOFMEMORY;
        HRESULT hr = enumerator->QueryInterface(iid, out);
        enumerator->Release();
        return hr;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { abort(); }
};

} // namespace

extern "C" HRESULT __cdecl __wine_register_resources(void);

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID)
{
    return TRUE;
}

/* __wine_register_resources finds the library by its return address, a tail call would hide it */
extern "C" __attribute__((disable_tail_calls)) HRESULT WINAPI DllRegisterServer(void)
{
    return __wine_register_resources();
}

extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!IsEqualCLSID(clsid, __uuidof(MMDeviceEnumerator))) return CLASS_E_CLASSNOTAVAILABLE;
    auto factory = new (std::nothrow) ClassFactory;
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr = factory->QueryInterface(iid, out);
    factory->Release();
    return hr;
}
