#include "stdafx.h"

#include "SdcardFsUI.h"
#include <cstdio>

CAtlBaseModule	_AtlBaseModule;

__attribute__((visibility("hidden"))) IMAGE_DOS_HEADER __ImageBase;
extern "C" void dows_init(HMODULE hm);

int main(void) {
    dows_init((HMODULE) &__ImageBase);

    HMODULE comctl32 = LoadLibraryW(L"comctl32.dll");
    if (!comctl32) {
        std::fputs("playground: failed to load comctl32.dll (list-view controls unavailable)\n", stderr);
        return 1;
    }

    auto initCommonControlsEx = reinterpret_cast<BOOL(WINAPI*)(const INITCOMMONCONTROLSEX*)>(
        GetProcAddress(comctl32, "InitCommonControlsEx"));
    if (!initCommonControlsEx) {
        std::fputs("playground: InitCommonControlsEx not found in comctl32.dll\n", stderr);
        return 1;
    }

    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
    if (!initCommonControlsEx(&controls)) {
        std::fputs("playground: InitCommonControlsEx failed\n", stderr);
        return 1;
    }

    CSdcardFsUI().Display(NULL);

    return 0;
}
