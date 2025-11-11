//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// gles_layer_entry.h: GLES layer entry.

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <string.h>
#include <cstring>
#include <string>
#include <unordered_map>

#include "BookKeeper.h"

#pragma clang diagnostic ignored "-Wunreachable-code"
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-libc-call"
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"

#define LOG_TAG "GLESObjectBookKeeper"

#define ALOGI(msg, ...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, (msg), __VA_ARGS__)

class StaticLogMessage
{
  public:
    StaticLogMessage(const char *msg) { ALOGI("%s", msg); }
};
StaticLogMessage g_initMessage(LOG_TAG " loaded");

typedef __eglMustCastToProperFunctionPointerType EGLFuncPointer;
typedef void *(*PFNEGLGETNEXTLAYERPROCADDRESSPROC)(void *, const char *);

static angle::BookKeeper g_bookKeeper;

namespace
{

std::unordered_map<std::string, EGLFuncPointer> funcMap;
std::unordered_map<std::string, EGLFuncPointer> bookKeeperMap;

EGLAPI GLuint BookKeeper_glCreateShader(GLenum shaderType)
{
    ALOGI("%s=%p(shaderType=%u)", __func__, BookKeeper_glCreateShader, shaderType);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glCreateShader"];
    ALOGI("orig glCreateShader = %p", entry);
    PFNGLCREATESHADERPROC next = reinterpret_cast<PFNGLCREATESHADERPROC>(entry);
    return next(shaderType);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glDeleteShader, shader);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry       = funcMap["glDeleteShader"];
    PFNGLDELETESHADERPROC next = reinterpret_cast<PFNGLDELETESHADERPROC>(entry);
    next(shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glShaderSource(GLuint shader,
                                                  GLsizei count,
                                                  const GLchar *const *string,
                                                  const GLint *length)
{
    ALOGI("%s=%p(shader=%u, count=%u, string=[hidden], length=%u)", __func__,
          BookKeeper_glShaderSource, shader, count, *length);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry       = funcMap["glShaderSource"];
    PFNGLSHADERSOURCEPROC next = reinterpret_cast<PFNGLSHADERSOURCEPROC>(entry);
    next(shader, count, string, length);
}

EGLAPI void EGLAPIENTRY BookKeeper_glCompileShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glCompileShader, shader);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry        = funcMap["glCompileShader"];
    PFNGLCOMPILESHADERPROC next = reinterpret_cast<PFNGLCOMPILESHADERPROC>(entry);
    next(shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBuffer(GLenum target, GLuint buffer)
{
    ALOGI("%s=%p(target=%u, buffer=%u)", __func__, BookKeeper_glBindBuffer, target, buffer);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry     = funcMap["glBindBuffer"];
    PFNGLBINDBUFFERPROC next = reinterpret_cast<PFNGLBINDBUFFERPROC>(entry);
    next(target, buffer);
}

EGLAPI void *EGLAPIENTRY BookKeeper_eglGetProcAddress(const char *procname)
{
    if (bookKeeperMap.find(procname) != bookKeeperMap.end())
    {
        ALOGI("BookKeeper_eglGetProcAddress: Intercept %s", procname);
        return reinterpret_cast<void *>(bookKeeperMap[procname]);
    }
    EGLFuncPointer entry = funcMap["eglGetProcAddress"];
    typedef void *(*PFNEGLGETPROCADDRESSPROC)(const char *);
    PFNEGLGETPROCADDRESSPROC next = reinterpret_cast<PFNEGLGETPROCADDRESSPROC>(entry);
    return next(procname);
}

EGLAPI void EGLAPIENTRY
BookKeeper_InitializeLayer(void *layer_id,
                           PFNEGLGETNEXTLAYERPROCADDRESSPROC get_next_layer_proc_address)
{
    ALOGI("%s%llu%s%llu", "BookKeeper_InitializeLayer called with layer_id (",
          (unsigned long long)layer_id, ") get_next_layer_proc_address (",
          (unsigned long long)get_next_layer_proc_address);

    bookKeeperMap["eglGetProcAddress"] =
        reinterpret_cast<EGLFuncPointer>(BookKeeper_eglGetProcAddress);
    bookKeeperMap["glCreateShader"]  = reinterpret_cast<EGLFuncPointer>(BookKeeper_glCreateShader);
    bookKeeperMap["glCompileShader"] = reinterpret_cast<EGLFuncPointer>(BookKeeper_glCompileShader);
    bookKeeperMap["glDeleteShader"]  = reinterpret_cast<EGLFuncPointer>(BookKeeper_glDeleteShader);
    bookKeeperMap["glShaderSource"]  = reinterpret_cast<EGLFuncPointer>(BookKeeper_glShaderSource);
}

EGLAPI EGLFuncPointer EGLAPIENTRY BookKeeper_GetLayerProcAddress(const char *funcName,
                                                                 EGLFuncPointer next)
{
    funcMap[funcName] = next;
    if (bookKeeperMap.find(funcName) != bookKeeperMap.end())
    {
        ALOGI("BookKeeper_GetLayerProcAddress: Intercept %s (orig:%p -> hook:%p)", funcName, next,
              bookKeeperMap[funcName]);
        return bookKeeperMap[funcName];
    }
    return next;
}

}  // namespace

extern "C" {

__attribute((visibility("default"))) EGLAPI void AndroidGLESLayer_Initialize(
    void *layer_id,
    PFNEGLGETNEXTLAYERPROCADDRESSPROC get_next_layer_proc_address)
{
    return (void)BookKeeper_InitializeLayer(layer_id, get_next_layer_proc_address);
}

__attribute((visibility("default"))) EGLAPI void *AndroidGLESLayer_GetProcAddress(
    const char *funcName,
    EGLFuncPointer next)
{
    return (void *)BookKeeper_GetLayerProcAddress(funcName, next);
}
}
