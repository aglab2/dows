#pragma once

#include "corecrt.h"

_ACRTIMP _locale_t     __cdecl _create_locale(int, const char*);
_ACRTIMP void          __cdecl _free_locale(_locale_t);
