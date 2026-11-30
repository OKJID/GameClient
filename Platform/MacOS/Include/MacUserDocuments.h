#pragma once

#include <cstdlib>

inline const char* MacUserDocumentsDirectory()
{
    const char* launcherChoice = getenv("GENERALS_USER_DOCUMENTS_DIR");
    if (launcherChoice != nullptr && launcherChoice[0] != '\0') {
        return launcherChoice;
    }

    return getenv("HOME");
}
