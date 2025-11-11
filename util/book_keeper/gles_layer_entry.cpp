//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// gles_layer_entry.h: GLES layer entry.

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <jni.h>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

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

namespace
{

std::unordered_map<std::string, EGLFuncPointer> funcMap;

std::unordered_set<GLuint> g_buffers;
std::unordered_set<GLuint> g_framebuffers;
std::unordered_set<GLuint> g_renderbuffers;
std::unordered_set<GLuint> g_textures;
std::unordered_set<GLuint> g_queries;
std::unordered_set<GLuint> g_vertexArrays;
std::unordered_set<GLuint> g_samplers;
std::unordered_set<GLuint> g_transformFeedbacks;
std::unordered_set<GLuint> g_programs;
std::unordered_set<GLuint> g_shaders;

EGLAPI void EGLAPIENTRY BookKeeper_glBindAttribLocation(GLuint program,
                                                        GLuint index,
                                                        const GLchar *name)
{

    ALOGI("%s=%p(program=%u, target=%u, name=%p)", __func__, BookKeeper_glBindAttribLocation,
          program, index, name);
    EGLFuncPointer entry = funcMap["glBindAttribLocation"];
    auto next            = reinterpret_cast<PFNGLBINDATTRIBLOCATIONPROC>(entry);
    next(program, index, name);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBuffer(GLenum target, GLuint buffer)
{
    ALOGI("%s=%p(target=%u, buffer=%u)", __func__, BookKeeper_glBindBuffer, target, buffer);
    EGLFuncPointer entry = funcMap["glBindBuffer"];
    auto next            = reinterpret_cast<PFNGLBINDBUFFERPROC>(entry);
    next(target, buffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindFramebuffer(GLenum target, GLuint framebuffer)
{

    ALOGI("%s=%p(target=%u, framebuffer=%u)", __func__, BookKeeper_glBindFramebuffer, target,
          framebuffer);
    EGLFuncPointer entry = funcMap["glBindFramebuffer"];
    auto next            = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(entry);
    next(target, framebuffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindRenderbuffer(GLenum target, GLuint renderbuffer)
{

    ALOGI("%s=%p(target=%u, renderbuffer=%u)", __func__, BookKeeper_glBindRenderbuffer, target,
          renderbuffer);
    EGLFuncPointer entry = funcMap["glBindRenderbuffer"];
    auto next            = reinterpret_cast<PFNGLBINDRENDERBUFFERPROC>(entry);
    next(target, renderbuffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindTexture(GLenum target, GLuint texture)

{

    ALOGI("%s=%p(target=%u, texture=%u)", __func__, BookKeeper_glBindTexture, target, texture);
    EGLFuncPointer entry = funcMap["glBindTexture"];
    auto next            = reinterpret_cast<PFNGLBINDTEXTUREPROC>(entry);
    next(target, texture);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindVertexArray(GLuint array)
{

    ALOGI("%s=%p(array=%u)", __func__, BookKeeper_glBindVertexArray, array);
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
    EGLFuncPointer entry = funcMap["glBindBufferRange"];
    auto next            = reinterpret_cast<PFNGLBINDBUFFERRANGEPROC>(entry);
    next(target, index, buffer, offset, size);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindBufferBase(GLenum target, GLuint index, GLuint buffer)

{

    ALOGI("%s=%p(target=%u, index=%u, buffer=%u)", __func__, BookKeeper_glBindBufferBase, target,
          index, buffer);
    EGLFuncPointer entry = funcMap["glBindBufferBase"];
    auto next            = reinterpret_cast<PFNGLBINDBUFFERBASEPROC>(entry);
    next(target, index, buffer);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindSampler(GLuint unit, GLuint sampler)
{

    ALOGI("%s=%p(unit=%u, sampler=%u)", __func__, BookKeeper_glBindSampler, unit, sampler);
    EGLFuncPointer entry = funcMap["glBindSampler"];
    auto next            = reinterpret_cast<PFNGLBINDSAMPLERPROC>(entry);
    next(unit, sampler);
}

EGLAPI void EGLAPIENTRY BookKeeper_glBindTransformFeedback(GLenum target, GLuint id)
{

    ALOGI("%s=%p(target=%u, id=%u)", __func__, BookKeeper_glBindTransformFeedback, target, id);
    EGLFuncPointer entry = funcMap["glBindTransformFeedback"];
    auto next            = reinterpret_cast<PFNGLBINDTRANSFORMFEEDBACKPROC>(entry);
    next(target, id);
}

EGLAPI GLuint EGLAPIENTRY BookKeeper_glCreateProgram(void)
{

    ALOGI("%s=%p()", __func__, BookKeeper_glCreateProgram);
    EGLFuncPointer entry = funcMap["glCreateProgram"];
    auto next            = reinterpret_cast<PFNGLCREATEPROGRAMPROC>(entry);
    GLuint program       = next();
    if (program != 0)
    {
        g_programs.insert(program);
    }
    return program;
}

EGLAPI GLuint EGLAPIENTRY BookKeeper_glCreateShader(GLenum shaderType)
{
    ALOGI("%s=%p(shaderType=%u)", __func__, BookKeeper_glCreateShader, shaderType);
    EGLFuncPointer entry = funcMap["glCreateShader"];
    auto next            = reinterpret_cast<PFNGLCREATESHADERPROC>(entry);
    GLuint shader        = next(shaderType);
    if (shader != 0)
    {
        g_shaders.insert(shader);
    }
    return shader;
}

EGLAPI void EGLAPIENTRY BookKeeper_glAttachShader(GLuint program, GLuint shader)
{
    ALOGI("%s=%p(program=%u, shader=%u)", __func__, BookKeeper_glAttachShader, program, shader);
    EGLFuncPointer entry = funcMap["glAttachShader"];
    auto next            = reinterpret_cast<PFNGLATTACHSHADERPROC>(entry);
    return next(program, shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenBuffers(GLsizei n, GLuint *buffers)

{

    ALOGI("%s=%p(n=%d, buffers=%p)", __func__, BookKeeper_glGenBuffers, n, buffers);
    EGLFuncPointer entry = funcMap["glGenBuffers"];
    auto next            = reinterpret_cast<PFNGLGENBUFFERSPROC>(entry);
    next(n, buffers);
    for (GLsizei i = 0; i < n; i++)
    {
        g_buffers.insert(buffers[i]);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenerateMipmap(GLenum target)
{

    ALOGI("%s=%p(target=%u)", __func__, BookKeeper_glGenerateMipmap, target);
    EGLFuncPointer entry = funcMap["glGenerateMipmap"];
    auto next            = reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(entry);
    next(target);
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenFramebuffers(GLsizei n, GLuint *framebuffers)
{

    ALOGI("%s=%p(n=%d, framebuffers=%p)", __func__, BookKeeper_glGenFramebuffers, n, framebuffers);
    EGLFuncPointer entry = funcMap["glGenFramebuffers"];
    auto next            = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(entry);
    next(n, framebuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        g_framebuffers.insert(framebuffers[i]);
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenRenderbuffers(GLsizei n, GLuint *renderbuffers)
{

    ALOGI("%s=%p(n=%d, renderbuffers=%p)", __func__, BookKeeper_glGenRenderbuffers, n,
          renderbuffers);
    EGLFuncPointer entry = funcMap["glGenRenderbuffers"];
    auto next            = reinterpret_cast<PFNGLGENRENDERBUFFERSPROC>(entry);
    next(n, renderbuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        if (renderbuffers[i] != 0)
        {
            g_renderbuffers.insert(renderbuffers[i]);
        }
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenTextures(GLsizei n, GLuint *textures)
{
    ALOGI("%s=%p(n=%d, textures=%p)", __func__, BookKeeper_glGenTextures, n, textures);
    EGLFuncPointer entry = funcMap["glGenTextures"];
    auto next            = reinterpret_cast<PFNGLGENTEXTURESPROC>(entry);
    next(n, textures);
    for (GLsizei i = 0; i < n; i++)
    {
        if (textures[i] != 0)
        {
            g_textures.insert(textures[i]);
        }
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenQueries(GLsizei n, GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glGenQueries, n, ids);
    EGLFuncPointer entry = funcMap["glGenQueries"];
    auto next            = reinterpret_cast<PFNGLGENQUERIESPROC>(entry);
    next(n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        if (ids[i] != 0)
        {
            g_queries.insert(ids[i]);
        }
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenVertexArrays(GLsizei n, GLuint *arrays)
{

    ALOGI("%s=%p(n=%d, arrays=%p)", __func__, BookKeeper_glGenVertexArrays, n, arrays);
    EGLFuncPointer entry = funcMap["glGenVertexArrays"];
    auto next            = reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(entry);
    next(n, arrays);
    for (GLsizei i = 0; i < n; i++)
    {
        if (arrays[i] != 0)
        {
            g_vertexArrays.insert(arrays[i]);
        }
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenSamplers(GLsizei count, GLuint *samplers)
{

    ALOGI("%s=%p(count=%d, samplers=%p)", __func__, BookKeeper_glGenSamplers, count, samplers);
    EGLFuncPointer entry = funcMap["glGenSamplers"];
    auto next            = reinterpret_cast<PFNGLGENSAMPLERSPROC>(entry);
    next(count, samplers);
    for (GLsizei i = 0; i < count; i++)
    {
        if (samplers[i] != 0)
        {
            g_samplers.insert(samplers[i]);
        }
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glGenTransformFeedbacks(GLsizei n, GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glGenTransformFeedbacks, n, ids);
    EGLFuncPointer entry = funcMap["glGenTransformFeedbacks"];
    auto next            = reinterpret_cast<PFNGLGENTRANSFORMFEEDBACKSPROC>(entry);
    next(n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        if (ids[i] != 0)
        {
            g_transformFeedbacks.insert(ids[i]);
        }
    }
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteBuffers(GLsizei n, const GLuint *buffers)
{

    ALOGI("%s=%p(n=%d, buffers=%p)", __func__, BookKeeper_glDeleteBuffers, n, buffers);
    for (GLsizei i = 0; i < n; i++)
    {
        g_buffers.erase(buffers[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteBuffers"];
    auto next            = reinterpret_cast<PFNGLDELETEBUFFERSPROC>(entry);
    next(n, buffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers)
{

    ALOGI("%s=%p(n=%d, framebuffers=%p)", __func__, BookKeeper_glDeleteFramebuffers, n,
          framebuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        g_framebuffers.erase(framebuffers[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteFramebuffers"];
    auto next            = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(entry);
    next(n, framebuffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteProgram(GLuint program)
{

    ALOGI("%s=%p(program=%u)", __func__, BookKeeper_glDeleteProgram, program);
    g_programs.erase(program);
    EGLFuncPointer entry = funcMap["glDeleteProgram"];
    auto next            = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(entry);
    next(program);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteRenderbuffers(GLsizei n, const GLuint *renderbuffers)

{
    ALOGI("%s=%p(n=%d, renderbuffers=%p)", __func__, BookKeeper_glDeleteRenderbuffers, n,
          renderbuffers);
    for (GLsizei i = 0; i < n; i++)
    {
        g_renderbuffers.erase(renderbuffers[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteRenderbuffers"];
    auto next            = reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(entry);
    next(n, renderbuffers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glDeleteShader, shader);
    g_shaders.erase(shader);
    EGLFuncPointer entry       = funcMap["glDeleteShader"];
    PFNGLDELETESHADERPROC next = reinterpret_cast<PFNGLDELETESHADERPROC>(entry);
    next(shader);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteTextures(GLsizei n, const GLuint *textures)
{

    ALOGI("%s=%p(n=%d, textures=%p)", __func__, BookKeeper_glDeleteTextures, n, textures);
    for (GLsizei i = 0; i < n; i++)
    {
        g_textures.erase(textures[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteTextures"];
    auto next            = reinterpret_cast<PFNGLDELETETEXTURESPROC>(entry);
    next(n, textures);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteQueries(GLsizei n, const GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glDeleteQueries, n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        g_queries.erase(ids[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteQueries"];
    auto next            = reinterpret_cast<PFNGLDELETEQUERIESPROC>(entry);
    next(n, ids);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteVertexArrays(GLsizei n, const GLuint *arrays)
{
    ALOGI("%s=%p(n=%d, arrays=%p)", __func__, BookKeeper_glDeleteVertexArrays, n, arrays);
    for (GLsizei i = 0; i < n; i++)
    {
        g_vertexArrays.erase(arrays[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteVertexArrays"];
    auto next            = reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(entry);
    next(n, arrays);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteSync(GLsync sync)
{

    ALOGI("%s=%p(sync=%p)", __func__, BookKeeper_glDeleteSync, sync);
    EGLFuncPointer entry = funcMap["glDeleteSync"];
    auto next            = reinterpret_cast<PFNGLDELETESYNCPROC>(entry);
    next(sync);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteSamplers(GLsizei count, const GLuint *samplers)
{

    ALOGI("%s=%p(count=%d, samplers=%p)", __func__, BookKeeper_glDeleteSamplers, count, samplers);
    for (GLsizei i = 0; i < count; i++)
    {
        g_samplers.erase(samplers[i]);
    }
    EGLFuncPointer entry = funcMap["glDeleteSamplers"];
    auto next            = reinterpret_cast<PFNGLDELETESAMPLERSPROC>(entry);
    next(count, samplers);
}

EGLAPI void EGLAPIENTRY BookKeeper_glDeleteTransformFeedbacks(GLsizei n, const GLuint *ids)
{

    ALOGI("%s=%p(n=%d, ids=%p)", __func__, BookKeeper_glDeleteTransformFeedbacks, n, ids);
    for (GLsizei i = 0; i < n; i++)
    {
        g_transformFeedbacks.erase(ids[i]);
    }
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
    EGLFuncPointer entry = funcMap["glShaderBinary"];
    auto next            = reinterpret_cast<PFNGLSHADERBINARYPROC>(entry);
    next(count, shaders, binaryFormat, binary, length);
}

EGLAPI void EGLAPIENTRY BookKeeper_glCompileShader(GLuint shader)
{
    ALOGI("%s=%p(shader=%u)", __func__, BookKeeper_glCompileShader, shader);
    EGLFuncPointer entry = funcMap["glCompileShader"];
    auto next            = reinterpret_cast<PFNGLCOMPILESHADERPROC>(entry);
    next(shader);
}

void checkForLeaks();
static std::string storyName = "";

EGLAPI void *EGLAPIENTRY BookKeeper_eglGetProcAddress(const char *procname)
{
    ALOGI("%s=%p(procname=%s)", __func__, BookKeeper_eglGetProcAddress, procname);
    std::string_view proc_name(procname);
    if (proc_name == "ANGLEPerfTestPerformBookKeeping")
    {
        checkForLeaks();
        return nullptr;
    }
    else if (proc_name == "ANGLEPerfTestGetStoryNamePointer")
    {
        return &storyName;
    }
    EGLFuncPointer entry = funcMap["eglGetProcAddress"];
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
    GETPROCADDR(eglGetProcAddress)

#undef GETPROCADDR

    return next;
}

#if 0
void DeallocateLeakedObjects()
{
    ALOGI("%s()", __func__);
    if (!g_buffers.empty())
    {
        ALOGI("Deleting %zu leaked buffers", g_buffers.size());
        for (auto it = g_buffers.begin(); it != g_buffers.end(); ++it)
        {
            ALOGI("Deleting buffer name: %u", *it);
        }
        std::vector<GLuint> buffers(g_buffers.begin(), g_buffers.end());
        EGLFuncPointer entry = funcMap["glDeleteBuffers"];
        auto next            = reinterpret_cast<PFNGLDELETEBUFFERSPROC>(entry);
        next(static_cast<GLsizei>(buffers.size()), buffers.data());
        g_buffers.clear();
    }
    if (!g_framebuffers.empty())
    {
        ALOGI("Deleting %zu leaked framebuffers", g_framebuffers.size());
        for (auto it = g_framebuffers.begin(); it != g_framebuffers.end(); ++it)
        {
            ALOGI("Deleting framebuffer name: %u", *it);
        }
        std::vector<GLuint> framebuffers(g_framebuffers.begin(), g_framebuffers.end());
        EGLFuncPointer entry = funcMap["glDeleteFramebuffers"];
        auto next            = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(entry);
        next(static_cast<GLsizei>(framebuffers.size()), framebuffers.data());
        g_framebuffers.clear();
    }
    if (!g_renderbuffers.empty())
    {
        ALOGI("Deleting %zu leaked renderbuffers", g_renderbuffers.size());
        for (auto it = g_renderbuffers.begin(); it != g_renderbuffers.end(); ++it)
        {
            ALOGI("Deleting renderbuffer name: %u", *it);
        }
        std::vector<GLuint> renderbuffers(g_renderbuffers.begin(), g_renderbuffers.end());
        EGLFuncPointer entry = funcMap["glDeleteRenderbuffers"];
        auto next            = reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(entry);
        next(static_cast<GLsizei>(renderbuffers.size()), renderbuffers.data());
        g_renderbuffers.clear();
    }
    if (!g_textures.empty())
    {
        ALOGI("Deleting %zu leaked textures", g_textures.size());
        for (auto it = g_textures.begin(); it != g_textures.end(); ++it)
        {
            ALOGI("Deleting texture name: %u", *it);
        }
        std::vector<GLuint> textures(g_textures.begin(), g_textures.end());
        EGLFuncPointer entry = funcMap["glDeleteTextures"];
        auto next            = reinterpret_cast<PFNGLDELETETEXTURESPROC>(entry);
        next(static_cast<GLsizei>(textures.size()), textures.data());
        g_textures.clear();
    }
    if (!g_queries.empty())
    {
        ALOGI("Deleting %zu leaked queries", g_queries.size());
        for (auto it = g_queries.begin(); it != g_queries.end(); ++it)
        {
            ALOGI("Deleting query name: %u", *it);
        }
        std::vector<GLuint> queries(g_queries.begin(), g_queries.end());
        EGLFuncPointer entry = funcMap["glDeleteQueries"];
        auto next            = reinterpret_cast<PFNGLDELETEQUERIESPROC>(entry);
        next(static_cast<GLsizei>(queries.size()), queries.data());
        g_queries.clear();
    }
    if (!g_vertexArrays.empty())
    {
        ALOGI("Deleting %zu leaked vertexArrays", g_vertexArrays.size());
        for (auto it = g_vertexArrays.begin(); it != g_vertexArrays.end(); ++it)
        {
            ALOGI("Deleting vertexArray name: %u", *it);
        }
        std::vector<GLuint> vertexArrays(g_vertexArrays.begin(), g_vertexArrays.end());
        EGLFuncPointer entry = funcMap["glDeleteVertexArrays"];
        auto next            = reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(entry);
        next(static_cast<GLsizei>(vertexArrays.size()), vertexArrays.data());
        g_vertexArrays.clear();
    }
    if (!g_samplers.empty())
    {
        ALOGI("Deleting %zu leaked samplers", g_samplers.size());
        for (auto it = g_samplers.begin(); it != g_samplers.end(); ++it)
        {
            ALOGI("Deleting sampler name: %u", *it);
        }
        std::vector<GLuint> samplers(g_samplers.begin(), g_samplers.end());
        EGLFuncPointer entry = funcMap["glDeleteSamplers"];
        auto next            = reinterpret_cast<PFNGLDELETESAMPLERSPROC>(entry);
        next(static_cast<GLsizei>(samplers.size()), samplers.data());
        g_samplers.clear();
    }
    if (!g_transformFeedbacks.empty())
    {
        ALOGI("Deleting %zu leaked transformFeedbacks", g_transformFeedbacks.size());
        for (auto it = g_transformFeedbacks.begin(); it != g_transformFeedbacks.end(); ++it)
        {
            ALOGI("Deleting transformFeedback name: %u", *it);
        }
        std::vector<GLuint> transformFeedbacks(g_transformFeedbacks.begin(),
                                               g_transformFeedbacks.end());
        EGLFuncPointer entry = funcMap["glDeleteTransformFeedbacks"];
        auto next            = reinterpret_cast<PFNGLDELETETRANSFORMFEEDBACKSPROC>(entry);
        next(static_cast<GLsizei>(transformFeedbacks.size()), transformFeedbacks.data());
        g_transformFeedbacks.clear();
    }
    if (!g_programs.empty())
    {
        ALOGI("Deleting %zu leaked programs", g_programs.size());
        EGLFuncPointer entry = funcMap["glDeleteProgram"];
        auto next            = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(entry);
        for (auto it = g_programs.begin(); it != g_programs.end(); ++it)
        {
            ALOGI("Deleting program name: %u", *it);
            next(*it);
        }
        g_programs.clear();
    }
    if (!g_shaders.empty())
    {
        ALOGI("Deleting %zu leaked shaders", g_shaders.size());
        EGLFuncPointer entry = funcMap["glDeleteShader"];
        auto next            = reinterpret_cast<PFNGLDELETESHADERPROC>(entry);
        for (auto it = g_shaders.begin(); it != g_shaders.end(); ++it)
        {
            ALOGI("Deleting shader name: %u", *it);
            next(*it);
        }
        g_shaders.clear();
    }
}
#endif

void checkForLeaks()
{
    ALOGI("%s(), storyName=%s", __func__, storyName.c_str());
    if (!g_buffers.empty())
    {
        ALOGI("Leaked buffers: %zu", g_buffers.size());
        for (auto it = g_buffers.begin(); it != g_buffers.end(); ++it)
        {
            ALOGI("Leaked buffer name: %u", *it);
        }
    }
    if (!g_framebuffers.empty())
    {
        ALOGI("Leaked framebuffers: %zu", g_framebuffers.size());
        for (auto it = g_framebuffers.begin(); it != g_framebuffers.end(); ++it)
        {
            ALOGI("Leaked framebuffer name: %u", *it);
        }
    }
    if (!g_renderbuffers.empty())
    {
        ALOGI("Leaked renderbuffers: %zu", g_renderbuffers.size());
        for (auto it = g_renderbuffers.begin(); it != g_renderbuffers.end(); ++it)
        {
            ALOGI("Leaked renderbuffer name: %u", *it);
        }
    }
    if (!g_textures.empty())
    {
        ALOGI("Leaked textures: %zu", g_textures.size());
        for (auto it = g_textures.begin(); it != g_textures.end(); ++it)
        {
            ALOGI("Leaked texture name: %u", *it);
        }
    }
    if (!g_queries.empty())
    {
        ALOGI("Leaked queries: %zu", g_queries.size());
        for (auto it = g_queries.begin(); it != g_queries.end(); ++it)
        {
            ALOGI("Leaked query name: %u", *it);
        }
    }
    if (!g_vertexArrays.empty())
    {
        ALOGI("Leaked vertexArrays: %zu", g_vertexArrays.size());
        for (auto it = g_vertexArrays.begin(); it != g_vertexArrays.end(); ++it)
        {
            ALOGI("Leaked vertexArray name: %u", *it);
        }
    }
    if (!g_samplers.empty())
    {
        ALOGI("Leaked samplers: %zu", g_samplers.size());
        for (auto it = g_samplers.begin(); it != g_samplers.end(); ++it)
        {
            ALOGI("Leaked sampler name: %u", *it);
        }
    }
    if (!g_transformFeedbacks.empty())
    {
        ALOGI("Leaked transformFeedbacks: %zu", g_transformFeedbacks.size());
        for (auto it = g_transformFeedbacks.begin(); it != g_transformFeedbacks.end(); ++it)
        {
            ALOGI("Leaked transformFeedback name: %u", *it);
        }
    }
    if (!g_programs.empty())
    {
        ALOGI("Leaked programs: %zu", g_programs.size());
        for (auto it = g_programs.begin(); it != g_programs.end(); ++it)
        {
            ALOGI("Leaked program name: %u", *it);
        }
    }
    if (!g_shaders.empty())
    {
        ALOGI("Leaked shaders: %zu", g_shaders.size());
        for (auto it = g_shaders.begin(); it != g_shaders.end(); ++it)
        {
            ALOGI("Leaked shader name: %u", *it);
        }
    }
#if 0
    DeallocateLeakedObjects();
#endif
    storyName = "";
    g_buffers.clear();
    g_framebuffers.clear();
    g_renderbuffers.clear();
    g_textures.clear();
    g_queries.clear();
    g_vertexArrays.clear();
    g_samplers.clear();
    g_transformFeedbacks.clear();
    g_programs.clear();
    g_shaders.clear();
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
