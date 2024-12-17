#pragma once

#define CL_NO_EXTENSION_PROTOTYPES
#include <angle_cl.h>
#include <stdint.h>

// Public functions are declared in trace_fixture.h.

// Private Functions

void ReplayFrame2(void);
void ReplayFrame3(void);
void ReplayFrame4(void);
void InitReplay(void);
void callbackFunc(cl_mem memobj, void* user_data);
void callbackFunc(cl_event event, cl_int event_command_status, void *user_data);
void callbackFunc(void *args);
void callbackFunc(const char *errinfo, const void *private_info, size_t cb, void *user_data);
void callbackFunc(cl_program program, void *user_data);
void callbackFunc(cl_context context, cl_uint printf_data_len, char *printf_data_ptr, void *user_data);

// Global variables

static clIcdGetPlatformIDsKHR_fn clIcdGetPlatformIDsKHR;
