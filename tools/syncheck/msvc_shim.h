#pragma once
#include <windows.h>
#include <eh.h>
typedef void (__cdecl *_se_translator_function)(unsigned int, struct _EXCEPTION_POINTERS*);
static inline _se_translator_function _set_se_translator(_se_translator_function f) { return f; }
