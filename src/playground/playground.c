#include <windows.h>

extern void dows_init();

int main(void) {
    dows_init();

    MessageBoxA(NULL, "A", "B", MB_OK);
    return 0;
}
