dows is a native compilation of wine libraries for Linux linked with native C without using wineserver.

To make it work, 2 main design choices are taken:
1) No windows binary compatibility. Linux libraries are used, UTF-32 is used.
2) UTF-32 are used instead of UTF-16 so we can use native glibc functions. UTF-16 is never used in the code. 
  **ALWAYS** use glibc UTF-32 instead of writing custom converter.
  **NEVER** use iconv, use glibc functions.
3) No wineserver - it is completely stubbed so ntdll is reimplemented in src/dows.

For cmake, use `build` folder. Never use `buildx` folder.

When editing C++ files, prefer C++ to C. For example, use primitives like std::map, std::vector, std::unique_ptr instead of handwritten lists, manual memory management.
