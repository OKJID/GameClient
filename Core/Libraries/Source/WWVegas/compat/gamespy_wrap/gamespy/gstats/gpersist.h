#pragma once

// GameSpy defines min and max macros that break libstdc++ headers, so they are removed after the include.
#include_next <gamespy/gstats/gpersist.h>
#undef min
#undef max
