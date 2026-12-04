#pragma once

#include <fcntl.h>
#include <unistd.h>

#define O_BINARY 0
#define _open open
#define _write write
#define _lseek lseek
#define _access access
