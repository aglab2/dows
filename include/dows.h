#ifndef __DOWS_H
#define __DOWS_H

#include <windef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Initializes dows for the executable 'module' (its &__ImageBase) and runs fn.
 * Call it from main() and do not use any of the Win32 API before fn is entered.
 *
 * On macOS fn runs in a secondary thread, the main one is left for Cocoa. There this
 * function never returns: the process exits with the result of fn. */
int dows_run_main( HMODULE module, int (*fn)( int argc, char **argv ), int argc, char **argv );

#ifdef __cplusplus
}
#endif

#endif /* __DOWS_H */
