#pragma once

#include <HalStorage.h>

#include "CrossPointSettings.h"

// The folder the Library lists: the chosen one, or the whole card when that is gone.
inline const char* booksFolderOnCard() { return Storage.exists(SETTINGS.booksFolder) ? SETTINGS.booksFolder : "/"; }
