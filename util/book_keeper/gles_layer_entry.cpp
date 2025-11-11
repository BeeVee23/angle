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
#include <string_view>

#include "BookKeeper.h"

#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"

#define LOG_TAG "BookKeeperGLESLayer"

#define ALOGI(msg, ...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, (msg), __VA_ARGS__)

class StaticLogMessage
{
  public:
    StaticLogMessage(const char *msg) { ALOGI("%s", msg); }
};
StaticLogMessage g_initMessage(LOG_TAG " loaded");

static angle::BookKeeper g_bookKeeper;

namespace
{

EGLAPI void EGLAPIENTRY BookKeeper_glBindAttribLocation(GLuint program,
                                                        GLuint index,
                                                        const GLchar *name)
{
    ALOGI("%s=%p(program=%u, target=%u, name=%p)", __func__, BookKeeper_glBindAttribLocation,
          program, index, name);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindAttribLocation");
    auto next            = reinterpret_cast<PFNGLBINDATTRIBLOCATIONPROC>(entry);
    next(program, index, name);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBuffer(GLenum target, GLuint buffer)
{
    ALOGI("%s=%p(target=%u, buffer=%u)", __func__, BookKeeper_glBindBuffer, target, buffer);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindBuffer");
    auto next            = reinterpret_cast<PFNGLBINDBUFFERPROC>(entry);
    next(target, buffer);
    g_bookKeeper.LogGlBindEvent(buffer, angle::BookKeeper::Type::BUFFER);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindFramebuffer(GLenum target, GLuint framebuffer)
{
    ALOGI("%s=%p(target=%u, framebuffer=%u)", __func__, BookKeeper_glBindFramebuffer, target,
          framebuffer);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindFramebuffer");
    auto next            = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(entry);
    next(target, framebuffer);
    g_bookKeeper.LogGlBindEvent(framebuffer, angle::BookKeeper::Type::FRAMEBUFFER);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindRenderbuffer(GLenum target, GLuint renderbuffer)
{
    ALOGI("%s=%p(target=%u, renderbuffer=%u)", __func__, BookKeeper_glBindRenderbuffer, target,
          renderbuffer);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindRenderbuffer");
    auto next            = reinterpret_cast<PFNGLBINDRENDERBUFFERPROC>(entry);
    next(target, renderbuffer);
    g_bookKeeper.LogGlBindEvent(renderbuffer, angle::BookKeeper::Type::RENDERBUFFER);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindTexture(GLenum target, GLuint texture)

{
    ALOGI("%s=%p(target=%u, texture=%u)", __func__, BookKeeper_glBindTexture, target, texture);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindTexture");
    auto next            = reinterpret_cast<PFNGLBINDTEXTUREPROC>(entry);
    next(target, texture);
    g_bookKeeper.LogGlBindEvent(texture, angle::BookKeeper::Type::TEXTURE);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindVertexArray(GLuint array)
{
    ALOGI("%s=%p(array=%u)", __func__, BookKeeper_glBindVertexArray, array);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindVertexArray");
    auto next            = reinterpret_cast<PFNGLBINDVERTEXARRAYPROC>(entry);
    next(array);
    g_bookKeeper.LogGlBindEvent(array, angle::BookKeeper::Type::VERTEX_ARRAY);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBufferRange(GLenum target,
                                                     GLuint index,
                                                     GLuint buffer,
                                                     GLintptr offset,
                                                     GLsizeiptr size)
{
    ALOGI("%s=%p(target=%u, index=%u, buffer=%u, offset=%ld, size=%ld)", __func__,
          BookKeeper_glBindBufferRange, target, index, buffer, offset, size);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindBufferRange");
    auto next            = reinterpret_cast<PFNGLBINDBUFFERRANGEPROC>(entry);
    next(target, index, buffer, offset, size);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBufferBase(GLenum target, GLuint index, GLuint buffer)

{

    ALOGI("%s=%p(target=%u, index=%u, buffer=%u)", __func__, BookKeeper_glBindBufferBase, target,
          index, buffer);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindBufferBase");
    auto next            = reinterpret_cast<PFNGLBINDBUFFERBASEPROC>(entry);
    next(target, index, buffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindSampler(GLuint unit, GLuint sampler)
{

    ALOGI("%s=%p(unit=%u, sampler=%u)", __func__, BookKeeper_glBindSampler, unit, sampler);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindSampler");
    auto next            = reinterpret_cast<PFNGLBINDSAMPLERPROC>(entry);
    next(unit, sampler);
    g_bookKeeper.LogGlBindEvent(sampler, angle::BookKeeper::Type::SAMPLER);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindTransformFeedback(GLenum target, GLuint id)
{

    ALOGI("%s=%p(target=%u, id=%u)", __func__, BookKeeper_glBindTransformFeedback, target, id);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glBindTransformFeedback");
    auto next            = reinterpret_cast<PFNGLBINDTRANSFORMFEEDBACKPROC>(entry);
    next(target, id);
    g_bookKeeper.LogGlBindEvent(id, angle::BookKeeper::Type::TRANSFORM_FEEDBACK);
}

EGLAPI GLuint EGLAPIENTRY BookKeeper_glCreateProgram(void)
{

    ALOGI("%s=%p()", __func__, BookKeeper_glCreateProgram);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glCreateProgram");
    auto next            = reinterpret_cast<PFNGLCREATEPROGRAMPROC>(entry);
    GLuint program       = next();
    g_bookKeeper.LogGlGenEvent(program, angle::BookKeeper::Type::PROGRAM);
    return program;
}

EGLAPI GLuint EGLAPIENTRY BookKeeper_glCreateShader(GLenum shaderType)
{
    ALOGI("%s=%p(shaderType=%u)", __func__, BookKeeper_glCreateShader, shaderType);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glCreateShader");
    auto next            = reinterpret_cast<PFNGLCREATESHADERPROC>(entry);
    GLuint shader        = next(shaderType);
    g_bookKeeper.LogGlGenEvent(shader, angle::BookKeeper::Type::SHADER);
    return shader;
}

EGLAPI void EGLAPIENTRY BookKeeper_glAttachShader(GLuint program, GLuint shader)
{
    ALOGI("%s=%p(program=%u, shader=%u)", __func__, BookKeeper_glAttachShader, program, shader);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glAttachShader");
    auto next            = reinterpret_cast<PFNGLATTACHSHADERPROC>(entry);
    g_bookKeeper.LogGlBindEvent(shader, angle::BookKeeper::Type::PROGRAM);
    return next(program, shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenBuffers(GLsizei n, GLuint *buffers)

{

    ALOGI("%s=%p(n=%d, buffers=%p)", __func__, BookKeeper_glGenBuffers, n, buffers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenBuffers");
    auto next            = reinterpret_cast<PFNGLGENBUFFERSPROC>(entry);
    next(n, buffers);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, buffers[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(buffers[i]),
                                   angle::BookKeeper::Type::BUFFER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenerateMipmap(GLenum target)
{

    ALOGI("%s=%p(target=%u)", __func__, BookKeeper_glGenerateMipmap, target);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenerateMipmap");
    auto next            = reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(entry);
    next(target);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenFramebuffers(GLsizei n, GLuint *framebuffers)
{

    ALOGI("%s=%p(n=%d, framebuffers=%p)", __func__, BookKeeper_glGenFramebuffers, n, framebuffers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenFramebuffers");
    auto next            = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(entry);
    next(n, framebuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, framebuffers[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(framebuffers[i]),
                                   angle::BookKeeper::Type::FRAMEBUFFER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenRenderbuffers(GLsizei n, GLuint *renderbuffers)
{

    ALOGI("%s=%p(n=%d, renderbuffers=%p)", __func__, BookKeeper_glGenRenderbuffers, n,
          renderbuffers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenRenderbuffers");
    auto next            = reinterpret_cast<PFNGLGENRENDERBUFFERSPROC>(entry);
    next(n, renderbuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, renderbuffers[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(renderbuffers[i]),
                                   angle::BookKeeper::Type::RENDERBUFFER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenTextures(GLsizei n, GLuint *textures)
{
    ALOGI("%s=%p(n=%d, textures=%p)", __func__, BookKeeper_glGenTextures, n, textures);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenTextures");
    auto next            = reinterpret_cast<PFNGLGENTEXTURESPROC>(entry);
    next(n, textures);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, textures[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(textures[i]),
                                   angle::BookKeeper::Type::TEXTURE);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenQueries(GLsizei n, GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glGenQueries, n, ids);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenQueries");
    auto next            = reinterpret_cast<PFNGLGENQUERIESPROC>(entry);
    next(n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, ids[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(ids[i]), angle::BookKeeper::Type::QUERY);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenVertexArrays(GLsizei n, GLuint *arrays)
{

    ALOGI("%s=%p(n=%d, arrays=%p)", __func__, BookKeeper_glGenVertexArrays, n, arrays);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenVertexArrays");
    auto next            = reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(entry);
    next(n, arrays);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, arrays[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(arrays[i]),
                                   angle::BookKeeper::Type::VERTEX_ARRAY);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenSamplers(GLsizei count, GLuint *samplers)
{

    ALOGI("%s=%p(count=%d, samplers=%p)", __func__, BookKeeper_glGenSamplers, count, samplers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenSamplers");
    auto next            = reinterpret_cast<PFNGLGENSAMPLERSPROC>(entry);
    next(count, samplers);
    for (GLsizei i = 0; i < count; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, samplers[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(samplers[i]),
                                   angle::BookKeeper::Type::SAMPLER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenTransformFeedbacks(GLsizei n, GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glGenTransformFeedbacks, n, ids);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glGenTransformFeedbacks");
    auto next            = reinterpret_cast<PFNGLGENTRANSFORMFEEDBACKSPROC>(entry);
    next(n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, ids[i]);
        g_bookKeeper.LogGlGenEvent(static_cast<uint64_t>(ids[i]),
                                   angle::BookKeeper::Type::TRANSFORM_FEEDBACK);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteBuffers(GLsizei n, const GLuint *buffers)
{

    ALOGI("%s=%p(n=%d, buffers=%p)", __func__, BookKeeper_glDeleteBuffers, n, buffers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteBuffers");
    auto next            = reinterpret_cast<PFNGLDELETEBUFFERSPROC>(entry);
    next(n, buffers);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, buffers[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(buffers[i]),
                                      angle::BookKeeper::Type::BUFFER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers)
{

    ALOGI("%s=%p(n=%d, framebuffers=%p)", __func__, BookKeeper_glDeleteFramebuffers, n,
          framebuffers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteFramebuffers");
    auto next            = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(entry);
    next(n, framebuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, framebuffers[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(framebuffers[i]),
                                      angle::BookKeeper::Type::FRAMEBUFFER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteProgram(GLuint program)
{

    ALOGI("%s=%p(program=%u)", __func__, BookKeeper_glDeleteProgram, program);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteProgram");
    auto next            = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(entry);
    next(program);
    g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(program), angle::BookKeeper::Type::PROGRAM);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteRenderbuffers(GLsizei n, const GLuint *renderbuffers)

{
    ALOGI("%s=%p(n=%d, renderbuffers=%p)", __func__, BookKeeper_glDeleteRenderbuffers, n,
          renderbuffers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteRenderbuffers");
    auto next            = reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(entry);
    next(n, renderbuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, renderbuffers[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(renderbuffers[i]),
                                      angle::BookKeeper::Type::RENDERBUFFER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glDeleteShader, shader);
    EGLFuncPointer entry       = g_bookKeeper.GetGlFunctionEntry("glDeleteShader");
    PFNGLDELETESHADERPROC next = reinterpret_cast<PFNGLDELETESHADERPROC>(entry);
    next(shader);
    g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(shader), angle::BookKeeper::Type::SHADER);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteTextures(GLsizei n, const GLuint *textures)
{

    ALOGI("%s=%p(n=%d, textures=%p)", __func__, BookKeeper_glDeleteTextures, n, textures);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteTextures");
    auto next            = reinterpret_cast<PFNGLDELETETEXTURESPROC>(entry);
    next(n, textures);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, textures[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(textures[i]),
                                      angle::BookKeeper::Type::TEXTURE);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteQueries(GLsizei n, const GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glDeleteQueries, n, ids);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteQueries");
    auto next            = reinterpret_cast<PFNGLDELETEQUERIESPROC>(entry);
    next(n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, ids[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(ids[i]),
                                      angle::BookKeeper::Type::QUERY);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteVertexArrays(GLsizei n, const GLuint *arrays)
{
    ALOGI("%s=%p(n=%d, arrays=%p)", __func__, BookKeeper_glDeleteVertexArrays, n, arrays);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteVertexArrays");
    auto next            = reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(entry);
    next(n, arrays);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, arrays[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(arrays[i]),
                                      angle::BookKeeper::Type::VERTEX_ARRAY);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteSync(GLsync sync)
{
    ALOGI("%s=%p(sync=%p)", __func__, BookKeeper_glDeleteSync, sync);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteSync");
    auto next            = reinterpret_cast<PFNGLDELETESYNCPROC>(entry);
    next(sync);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteSamplers(GLsizei count, const GLuint *samplers)
{

    ALOGI("%s=%p(count=%d, samplers=%p)", __func__, BookKeeper_glDeleteSamplers, count, samplers);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteSamplers");
    auto next            = reinterpret_cast<PFNGLDELETESAMPLERSPROC>(entry);
    next(count, samplers);
    for (GLsizei i = 0; i < count; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, samplers[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(samplers[i]),
                                      angle::BookKeeper::Type::SAMPLER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteTransformFeedbacks(GLsizei n, const GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glDeleteTransformFeedbacks, n, ids);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glDeleteTransformFeedbacks");
    auto next            = reinterpret_cast<PFNGLDELETETRANSFORMFEEDBACKSPROC>(entry);
    next(n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        ALOGI("    %s(idx=%d, name=%u)", __func__, i, ids[i]);
        g_bookKeeper.LogGlDeleteEvent(static_cast<uint64_t>(ids[i]),
                                      angle::BookKeeper::Type::TRANSFORM_FEEDBACK);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glShaderSource(GLuint shader,
                                                  GLsizei count,
                                                  const GLchar *const *string,
                                                  const GLint *length)
{
    ALOGI("%s=%p(shader=%u, count=%u, string=%p, length=%p)", __func__, BookKeeper_glShaderSource,
          shader, count, string, length);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glShaderSource");
    auto next            = reinterpret_cast<PFNGLSHADERSOURCEPROC>(entry);
    next(shader, count, string, length);
    g_bookKeeper.LogGlBindEvent(shader, angle::BookKeeper::Type::SHADER);
}

GL_APICALL void GL_APIENTRY BookKeeper_glShaderBinary(GLsizei count,
                                                      const GLuint *shaders,
                                                      GLenum binaryFormat,
                                                      const void *binary,
                                                      GLsizei length)
{
    ALOGI("%s=%p(count=%d, shaders=%p, binaryFormat=%u, binary=%p, length=%d)", __func__,
          BookKeeper_glShaderBinary, count, shaders, binaryFormat, binary, length);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glShaderBinary");
    auto next            = reinterpret_cast<PFNGLSHADERBINARYPROC>(entry);
    next(count, shaders, binaryFormat, binary, length);
    for (GLsizei i = 0; i < count; i++)
    {
        g_bookKeeper.LogGlBindEvent(shaders[i], angle::BookKeeper::Type::SHADER);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glCompileShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glCompileShader, shader);
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("glCompileShader");
    auto next            = reinterpret_cast<PFNGLCOMPILESHADERPROC>(entry);
    next(shader);
    g_bookKeeper.LogGlBindEvent(shader, angle::BookKeeper::Type::SHADER);
}

EGLAPI void *EGLAPIENTRY BookKeeper_eglGetProcAddress(const char *procname)
{
    ALOGI("%s=%p(procname=%s)", __func__, BookKeeper_eglGetProcAddress, procname);
    std::string_view proc_name(procname);
    if (proc_name == "ANGLEPerfTestPerformBookKeeping")
    {
        g_bookKeeper.PerformBookKeeping();
        return nullptr;
    }
    else if (proc_name == "ANGLEPerfTestGetStoryNamePointer")
    {
        return g_bookKeeper.GetStoryNamePointer();
    }
    EGLFuncPointer entry = g_bookKeeper.GetGlFunctionEntry("eglGetProcAddress");
    typedef void *(*PFNEGLGETPROCADDRESSPROC)(const char *);
    auto next = reinterpret_cast<PFNEGLGETPROCADDRESSPROC>(entry);
    return next(procname);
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
    g_bookKeeper.SetGlFunctionEntry(funcName, next);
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
    GETPROCADDR(eglGetProcAddress)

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
