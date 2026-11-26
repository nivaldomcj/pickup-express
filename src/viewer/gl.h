// Minimal OpenGL 3.3 core loader through SDL_GL_GetProcAddress (no vendored
// loader). Only the functions the viewer uses.
#pragma once

// GL 1.x entry points are loaded at runtime too, so ask SDL for their typedefs
// and leave out the static prototypes.
#define SDL_OPENGL_1_NO_PROTOTYPES
#define SDL_OPENGL_1_FUNCTION_TYPEDEFS
#include <SDL3/SDL_opengl.h>

#define PUX_GL_FUNCTIONS(X)                                                   \
    X(PFNGLCLEARPROC, glClear)                                                \
    X(PFNGLCLEARCOLORPROC, glClearColor)                                      \
    X(PFNGLVIEWPORTPROC, glViewport)                                          \
    X(PFNGLENABLEPROC, glEnable)                                              \
    X(PFNGLDISABLEPROC, glDisable)                                            \
    X(PFNGLBLENDFUNCPROC, glBlendFunc)                                        \
    X(PFNGLDEPTHMASKPROC, glDepthMask)                                        \
    X(PFNGLPOLYGONMODEPROC, glPolygonMode)                                    \
    X(PFNGLGETERRORPROC, glGetError)                                          \
    X(PFNGLGETSTRINGPROC, glGetString)                                        \
    X(PFNGLREADPIXELSPROC, glReadPixels)                                      \
    X(PFNGLGENTEXTURESPROC, glGenTextures)                                    \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures)                              \
    X(PFNGLBINDTEXTUREPROC, glBindTexture)                                    \
    X(PFNGLTEXIMAGE2DPROC, glTexImage2D)                                      \
    X(PFNGLTEXPARAMETERIPROC, glTexParameteri)                                \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei)                                    \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                                \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap)                              \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                                      \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                                \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                                      \
    X(PFNGLBUFFERDATAPROC, glBufferData)                                      \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                            \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)                      \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                            \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)            \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)                    \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays)                                      \
    X(PFNGLDRAWELEMENTSPROC, glDrawElements)                                  \
    X(PFNGLDEPTHFUNCPROC, glDepthFunc)                                        \
    X(PFNGLSCISSORPROC, glScissor)                                            \
    X(PFNGLCREATESHADERPROC, glCreateShader)                                  \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                                  \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                                \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                                    \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                          \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                                  \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                                  \
    X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation)                      \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                    \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                  \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                        \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                                \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                                      \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                      \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                                        \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                                        \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                                        \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                                        \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)

namespace gl {
#define PUX_GL_DECLARE(type, name) extern type name;
PUX_GL_FUNCTIONS(PUX_GL_DECLARE)
#undef PUX_GL_DECLARE

// Loads every function; returns the name of the first missing one, or nullptr.
const char* load();
}  // namespace gl
