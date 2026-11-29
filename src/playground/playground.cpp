#include "stdafx.h"

#include "SdcardFsUI.h"

extern "C" void dows_init();

int main(void) {
    dows_init();

    CSdcardFsUI().Display(NULL);

    return 0;
}
