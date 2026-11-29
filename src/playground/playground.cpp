#include <windows.h>

extern void dows_init();

int main(void) {
    dows_init();

    MessageBoxA(NULL, "This a test message that I am expecting to show up!", "Title", MB_YESNOCANCEL);
    return 0;
}
