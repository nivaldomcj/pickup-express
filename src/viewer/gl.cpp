#include "viewer/gl.h"

#include <SDL3/SDL_video.h>

namespace gl {
#define PUX_GL_DEFINE(type, name) type name = nullptr;
PUX_GL_FUNCTIONS(PUX_GL_DEFINE)
#undef PUX_GL_DEFINE

const char* load() {
#define PUX_GL_LOAD(type, name)                                                  \
    name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));                 \
    if (!name) return #name;
    PUX_GL_FUNCTIONS(PUX_GL_LOAD)
#undef PUX_GL_LOAD
    return nullptr;
}
}  // namespace gl
