dows is a native compilation of wine libraries for Linux linked with native C without using wineserver.

To make it work, 2 main design choices are taken:
1) UTF-32 are used instead of UTF-16 so we can use native glibc functions. UTF-16 is never used in the code. You must prefer native glibc UTF-32 to custom string functions.
2) No wineserver - it is completely stubbed so ntdll is reimplemented in src/dows.
