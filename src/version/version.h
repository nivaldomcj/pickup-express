#pragma once
// The build's name (docs/project/versioning.md): `git describe --tags --dirty`, e.g.
// v0.1.0-14-gabc1234, made by cmake/version.cmake at every build.
namespace pux {
const char* version();
}
