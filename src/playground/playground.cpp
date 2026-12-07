#include "stdafx.h"

#include "SdcardFsUI.h"

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved ) { return TRUE; }

extern "C" int playground(void) {
    CSdcardFsUI().Display(NULL);
    return 0;
}

