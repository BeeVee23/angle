//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// gles_layer_entry.h: GLES layer entry.

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cstring>
#include <string>
#include <unordered_map>

#include "BookKeeper.h"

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

EGLAPI void EGLAPIENTRY BookKeeper_glBindAttribLocation(GLuint program,
                                                        GLuint index,
                                                        const GLchar *name)
{

    ALOGI("%s=%p(program=%u, target=%u, name=%p)", __func__, BookKeeper_glBindAttribLocation,
          program, index, name);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindAttribLocation"];
    auto next            = reinterpret_cast<PFNGLBINDATTRIBLOCATIONPROC>(entry);
    next(program, index, name);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBuffer(GLenum target, GLuint buffer)
{
    ALOGI("%s=%p(target=%u, buffer=%u)", __func__, BookKeeper_glBindBuffer, target, buffer);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindBuffer"];
    auto next            = reinterpret_cast<PFNGLBINDBUFFERPROC>(entry);
    next(target, buffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindFramebuffer(GLenum target, GLuint framebuffer)
{

    ALOGI("%s=%p(target=%u, framebuffer=%u)", __func__, BookKeeper_glBindFramebuffer, target,
          framebuffer);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindFramebuffer"];
    auto next            = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(entry);
    next(target, framebuffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindRenderbuffer(GLenum target, GLuint renderbuffer)
{

    ALOGI("%s=%p(target=%u, renderbuffer=%u)", __func__, BookKeeper_glBindRenderbuffer, target,
          renderbuffer);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindRenderbuffer"];
    auto next            = reinterpret_cast<PFNGLBINDRENDERBUFFERPROC>(entry);
    next(target, renderbuffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindTexture(GLenum target, GLuint texture)

{

    ALOGI("%s=%p(target=%u, texture=%u)", __func__, BookKeeper_glBindTexture, target, texture);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindTexture"];
    auto next            = reinterpret_cast<PFNGLBINDTEXTUREPROC>(entry);
    next(target, texture);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindVertexArray(GLuint array)
{

    ALOGI("%s=%p(array=%u)", __func__, BookKeeper_glBindVertexArray, array);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindVertexArray"];
    auto next            = reinterpret_cast<PFNGLBINDVERTEXARRAYPROC>(entry);
    next(array);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBufferRange(GLenum target,
                                                     GLuint index,
                                                     GLuint buffer,
                                                     GLintptr offset,
                                                     GLsizeiptr size)
{
    ALOGI("%s=%p(target=%u, index=%u, buffer=%u, offset=%ld, size=%ld)", __func__,
          BookKeeper_glBindBufferRange, target, index, buffer, offset, size);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindBufferRange"];
    auto next            = reinterpret_cast<PFNGLBINDBUFFERRANGEPROC>(entry);
    next(target, index, buffer, offset, size);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBufferBase(GLenum target, GLuint index, GLuint buffer)

{

    ALOGI("%s=%p(target=%u, index=%u, buffer=%u)", __func__, BookKeeper_glBindBufferBase, target,
          index, buffer);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindBufferBase"];
    auto next            = reinterpret_cast<PFNGLBINDBUFFERBASEPROC>(entry);
    next(target, index, buffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindSampler(GLuint unit, GLuint sampler)
{

    ALOGI("%s=%p(unit=%u, sampler=%u)", __func__, BookKeeper_glBindSampler, unit, sampler);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindSampler"];
    auto next            = reinterpret_cast<PFNGLBINDSAMPLERPROC>(entry);
    next(unit, sampler);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindTransformFeedback(GLenum target, GLuint id)
{

    ALOGI("%s=%p(target=%u, id=%u)", __func__, BookKeeper_glBindTransformFeedback, target, id);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glBindTransformFeedback"];
    auto next            = reinterpret_cast<PFNGLBINDTRANSFORMFEEDBACKPROC>(entry);
    next(target, id);
}

EGLAPI GLuint EGLAPIENTRY BookKeeper_glCreateProgram(void)
{

    ALOGI("%s=%p()", __func__, BookKeeper_glCreateProgram);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glCreateProgram"];
    auto next            = reinterpret_cast<PFNGLCREATEPROGRAMPROC>(entry);
    return next();
}

EGLAPI GLuint EGLAPIENTRY BookKeeper_glCreateShader(GLenum shaderType)
{
    ALOGI("%s=%p(shaderType=%u)", __func__, BookKeeper_glCreateShader, shaderType);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glCreateShader"];
    auto next            = reinterpret_cast<PFNGLCREATESHADERPROC>(entry);
    return next(shaderType);
}

EGLAPI void EGLAPIENTRY BookKeeper_glAttachShader(GLuint program, GLuint shader)
{
    ALOGI("%s=%p(program=%u, shader=%u)", __func__, BookKeeper_glAttachShader, program, shader);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glAttachShader"];
    auto next            = reinterpret_cast<PFNGLATTACHSHADERPROC>(entry);
    return next(program, shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenBuffers(GLsizei n, GLuint *buffers)

{

    ALOGI("%s=%p(n=%d, buffers=%p)", __func__, BookKeeper_glGenBuffers, n, buffers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenBuffers"];
    auto next            = reinterpret_cast<PFNGLGENBUFFERSPROC>(entry);
    next(n, buffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenerateMipmap(GLenum target)
{

    ALOGI("%s=%p(target=%u)", __func__, BookKeeper_glGenerateMipmap, target);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenerateMipmap"];
    auto next            = reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(entry);
    next(target);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenFramebuffers(GLsizei n, GLuint *framebuffers)
{

    ALOGI("%s=%p(n=%d, framebuffers=%p)", __func__, BookKeeper_glGenFramebuffers, n, framebuffers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenFramebuffers"];
    auto next            = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(entry);
    next(n, framebuffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenRenderbuffers(GLsizei n, GLuint *renderbuffers)
{

    ALOGI("%s=%p(n=%d, renderbuffers=%p)", __func__, BookKeeper_glGenRenderbuffers, n,
          renderbuffers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenRenderbuffers"];
    auto next            = reinterpret_cast<PFNGLGENRENDERBUFFERSPROC>(entry);
    next(n, renderbuffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenTextures(GLsizei n, GLuint *textures)
{
    ALOGI("%s=%p(n=%d, textures=%p)", __func__, BookKeeper_glGenTextures, n, textures);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenTextures"];
    auto next            = reinterpret_cast<PFNGLGENTEXTURESPROC>(entry);
    next(n, textures);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenQueries(GLsizei n, GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glGenQueries, n, ids);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenQueries"];
    auto next            = reinterpret_cast<PFNGLGENQUERIESPROC>(entry);
    next(n, ids);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenVertexArrays(GLsizei n, GLuint *arrays)
{

    ALOGI("%s=%p(n=%d, arrays=%p)", __func__, BookKeeper_glGenVertexArrays, n, arrays);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenVertexArrays"];
    auto next            = reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(entry);
    next(n, arrays);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenSamplers(GLsizei count, GLuint *samplers)
{

    ALOGI("%s=%p(count=%d, samplers=%p)", __func__, BookKeeper_glGenSamplers, count, samplers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenSamplers"];
    auto next            = reinterpret_cast<PFNGLGENSAMPLERSPROC>(entry);
    next(count, samplers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenTransformFeedbacks(GLsizei n, GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glGenTransformFeedbacks, n, ids);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glGenTransformFeedbacks"];
    auto next            = reinterpret_cast<PFNGLGENTRANSFORMFEEDBACKSPROC>(entry);
    next(n, ids);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteBuffers(GLsizei n, const GLuint *buffers)
{

    ALOGI("%s=%p(n=%d, buffers=%p)", __func__, BookKeeper_glDeleteBuffers, n, buffers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteBuffers"];
    auto next            = reinterpret_cast<PFNGLDELETEBUFFERSPROC>(entry);
    next(n, buffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers)
{

    ALOGI("%s=%p(n=%d, framebuffers=%p)", __func__, BookKeeper_glDeleteFramebuffers, n,
          framebuffers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteFramebuffers"];
    auto next            = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(entry);
    next(n, framebuffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteProgram(GLuint program)
{

    ALOGI("%s=%p(program=%u)", __func__, BookKeeper_glDeleteProgram, program);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteProgram"];
    auto next            = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(entry);
    next(program);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteRenderbuffers(GLsizei n, const GLuint *renderbuffers)

{
    ALOGI("%s=%p(n=%d, renderbuffers=%p)", __func__, BookKeeper_glDeleteRenderbuffers, n,
          renderbuffers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteRenderbuffers"];
    auto next            = reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(entry);
    next(n, renderbuffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glDeleteShader, shader);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry       = funcMap["glDeleteShader"];
    PFNGLDELETESHADERPROC next = reinterpret_cast<PFNGLDELETESHADERPROC>(entry);
    next(shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteTextures(GLsizei n, const GLuint *textures)
{

    ALOGI("%s=%p(n=%d, textures=%p)", __func__, BookKeeper_glDeleteTextures, n, textures);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteTextures"];
    auto next            = reinterpret_cast<PFNGLDELETETEXTURESPROC>(entry);
    next(n, textures);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteQueries(GLsizei n, const GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glDeleteQueries, n, ids);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteQueries"];
    auto next            = reinterpret_cast<PFNGLDELETEQUERIESPROC>(entry);
    next(n, ids);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteVertexArrays(GLsizei n, const GLuint *arrays)
{
    ALOGI("%s=%p(n=%d, arrays=%p)", __func__, BookKeeper_glDeleteVertexArrays, n, arrays);
    EGLFuncPointer entry = funcMap["glDeleteVertexArrays"];
    g_bookKeeper.Append(__func__);
    auto next = reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(entry);
    next(n, arrays);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteSync(GLsync sync)
{

    ALOGI("%s=%p(sync=%p)", __func__, BookKeeper_glDeleteSync, sync);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteSync"];
    auto next            = reinterpret_cast<PFNGLDELETESYNCPROC>(entry);
    next(sync);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteSamplers(GLsizei count, const GLuint *samplers)
{

    ALOGI("%s=%p(count=%d, samplers=%p)", __func__, BookKeeper_glDeleteSamplers, count, samplers);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteSamplers"];
    auto next            = reinterpret_cast<PFNGLDELETESAMPLERSPROC>(entry);
    next(count, samplers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteTransformFeedbacks(GLsizei n, const GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glDeleteTransformFeedbacks, n, ids);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glDeleteTransformFeedbacks"];
    auto next            = reinterpret_cast<PFNGLDELETETRANSFORMFEEDBACKSPROC>(entry);
    next(n, ids);
}

EGLAPI void EGLAPIENTRY BookKeeper_glShaderSource(GLuint shader,
                                                  GLsizei count,
                                                  const GLchar *const *string,
                                                  const GLint *length)
{
    ALOGI("%s=%p(shader=%u, count=%u, string=%p, length=%p)", __func__, BookKeeper_glShaderSource,
          shader, count, string, length);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glShaderSource"];
    auto next            = reinterpret_cast<PFNGLSHADERSOURCEPROC>(entry);
    next(shader, count, string, length);
}

GL_APICALL void GL_APIENTRY BookKeeper_glShaderBinary(GLsizei count,
                                                      const GLuint *shaders,
                                                      GLenum binaryFormat,
                                                      const void *binary,
                                                      GLsizei length)
{
    ALOGI("%s=%p(count=%d, shaders=%p, binaryFormat=%u, binary=%p, length=%d)", __func__,
          BookKeeper_glShaderBinary, count, shaders, binaryFormat, binary, length);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glShaderBinary"];
    auto next            = reinterpret_cast<PFNGLSHADERBINARYPROC>(entry);
    next(count, shaders, binaryFormat, binary, length);
}

EGLAPI void EGLAPIENTRY BookKeeper_glCompileShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glCompileShader, shader);
    g_bookKeeper.Append(__func__);
    EGLFuncPointer entry = funcMap["glCompileShader"];
    auto next            = reinterpret_cast<PFNGLCOMPILESHADERPROC>(entry);
    next(shader);
}

EGLAPI void EGLAPIENTRY
BookKeeper_InitializeLayer(void *layer_id,
                           PFNEGLGETNEXTLAYERPROCADDRESSPROC get_next_layer_proc_address)
{
    ALOGI(
        "BookKeeper_InitializeLayer called with layer_id (%p) get_next_layer_proc_address "
        "(%p)",
        layer_id, get_next_layer_proc_address);
}

EGLAPI EGLFuncPointer EGLAPIENTRY BookKeeper_GetLayerProcAddress(const char *funcName,
                                                                 EGLFuncPointer next)
{
#if 0
    ALOGI("BookKeeper_GetLayerProcAddress called with funcName (%p) next (%p)",
          funcName,
          next);
#endif
    funcMap[funcName] = next;
    std::string_view func_name(funcName);

#define GETPROCADDR(func)                                           \
    if (func_name == #func)                                         \
    {                                                               \
        return reinterpret_cast<EGLFuncPointer>(BookKeeper_##func); \
    }

    GETPROCADDR(glCompileShader)
    GETPROCADDR(glShaderBinary)
    GETPROCADDR(glShaderSource)
    GETPROCADDR(glBindAttribLocation)
    GETPROCADDR(glBindBuffer)
    GETPROCADDR(glBindFramebuffer)
    GETPROCADDR(glBindRenderbuffer)
    GETPROCADDR(glBindTexture)
    GETPROCADDR(glBindVertexArray)
    GETPROCADDR(glBindBufferRange)
    GETPROCADDR(glBindBufferBase)
    GETPROCADDR(glBindSampler)
    GETPROCADDR(glBindTransformFeedback)
    GETPROCADDR(glCreateProgram)
    GETPROCADDR(glCreateShader)
    GETPROCADDR(glAttachShader)
    GETPROCADDR(glGenBuffers)
    GETPROCADDR(glGenerateMipmap)
    GETPROCADDR(glGenFramebuffers)
    GETPROCADDR(glGenRenderbuffers)
    GETPROCADDR(glGenTextures)
    GETPROCADDR(glGenQueries)
    GETPROCADDR(glGenVertexArrays)
    GETPROCADDR(glGenSamplers)
    GETPROCADDR(glGenTransformFeedbacks)
    GETPROCADDR(glDeleteBuffers)
    GETPROCADDR(glDeleteFramebuffers)
    GETPROCADDR(glDeleteProgram)
    GETPROCADDR(glDeleteRenderbuffers)
    GETPROCADDR(glDeleteShader)
    GETPROCADDR(glDeleteTextures)
    GETPROCADDR(glDeleteQueries)
    GETPROCADDR(glDeleteVertexArrays)
    GETPROCADDR(glDeleteSync)
    GETPROCADDR(glDeleteSamplers)
    GETPROCADDR(glDeleteTransformFeedbacks)

#undef GETPROCADDR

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
