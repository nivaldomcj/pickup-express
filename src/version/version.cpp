#include "version/version.h"

#include "pux_version.h"  // generated into the build folder (cmake/version.cmake)

// Alone in its file: a new name rebuilds this file only.
const char* pux::version() { return PUX_VERSION; }
