// The fixed-function OpenGL that the game's renderer (gtgl.cpp) uses, written on
// WebGL2 (OpenGL ES 3.0) for the web build (ROADMAP 10.7.2, docs/port/web.md).
//
// gtgl.cpp draws as gtModern does, with OpenGL 1.x: client-side vertex arrays,
// a projection set by glOrtho, glShadeModel, the texture environment's
// modulate, BGRA and ARGB4444 (_REV) textures, GL_GENERATE_MIPMAP and
// glGetTexImage. WebGL2 has none of them. These functions take the same
// arguments and do the same with a shader, a stream buffer and textures
// converted to RGBA8 when they are uploaded; gtgl.cpp loads them in place of
// the driver's (LoadGl). Only what gtgl.cpp calls, with the arguments it
// passes, is written; anything else is a warning on stderr.
#pragma once

#if defined(__EMSCRIPTEN__)

#include <GLES3/gl3.h>

namespace pux::render::webgl {

void glBindTexture(GLenum target, GLuint texture);
void glBlendFunc(GLenum s, GLenum d);
void glClear(GLbitfield mask);
void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void glClearDepth(double d);
void glColorPointer(GLint size, GLenum type, GLsizei stride, const void* p);
void glCopyTexSubImage2D(GLenum target, GLint level, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h);
void glDeleteTextures(GLsizei n, const GLuint* t);
void glDepthFunc(GLenum f);
void glDepthMask(GLboolean m);
void glDisable(GLenum cap);
void glDisableClientState(GLenum array);
void glDrawArrays(GLenum mode, GLint first, GLsizei count);
void glEnable(GLenum cap);
void glEnableClientState(GLenum array);
void glGenTextures(GLsizei n, GLuint* t);
GLenum glGetError();
const GLubyte* glGetString(GLenum name);
void glGetTexImage(GLenum target, GLint level, GLenum format, GLenum type, void* pixels);
void glLoadIdentity();
void glMatrixMode(GLenum mode);
void glOrtho(double l, double r, double b, double t, double n, double f);
void glPixelStorei(GLenum name, GLint v);
void glReadBuffer(GLenum mode);
void glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void* pixels);
void glShadeModel(GLenum mode);
void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const void* p);
void glTexEnvi(GLenum target, GLenum name, GLint v);
void glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format, GLenum type,
                  const void* pixels);
void glTexParameteri(GLenum target, GLenum name, GLint v);
void glVertexPointer(GLint size, GLenum type, GLsizei stride, const void* p);
void glViewport(GLint x, GLint y, GLsizei w, GLsizei h);

}  // namespace pux::render::webgl

#endif
