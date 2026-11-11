#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <libultraship/libultra.h>
#include <libultraship/color.h>
/* Ghostship plugin notifications are absent in the embedded vanilla runtime. */
#define DEFINE_EVENT(name, ...)
#define DECLARE_EVENT(name)
#define CALL_EVENT(...) ((void)0)
int sk64_allow_event(const char* name);
#define CALL_CANCELLABLE_EVENT(name, ...) if (sk64_allow_event(#name))
#define CALL_CANCELLABLE_RETURN_EVENT(...) ((void)0)
#define CHECK_IF_NOT_CANCELLED(...) if (1)
int32_t CVarGetInteger(const char*, int32_t);
float CVarGetFloat(const char*, float);
void* ResourceGetDataByName(const char*);
