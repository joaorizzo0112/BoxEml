#pragma once
// Central version definition. Override at build time with -DBOXEML_VERSION="x.y.z".
#ifndef BOXEML_VERSION
#define BOXEML_VERSION "0.13.0"
#endif

#define BOXEML_VERSION_STRING "BoxEml/" BOXEML_VERSION

#define BOXEML_WIDEN2(x) L##x
#define BOXEML_WIDEN(x) BOXEML_WIDEN2(x)
#define BOXEML_VERSION_W BOXEML_WIDEN(BOXEML_VERSION)
