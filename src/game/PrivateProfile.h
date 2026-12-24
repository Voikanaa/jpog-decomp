#pragma once

#include "common/abi.h"

// Reads ini files like GetPrivateProfileString of Windows, but through the kernel's file system (SimJP.exe). The value
// of a missing key is `defaultValue`. Returns the length of the value, and 0 for a missing one. The text of the last
// file is kept until HUnloadFile.
int TSTDCALL HGetPrivateProfileString(const char* section, const char* key, const char* defaultValue, char* value,
                                      unsigned int size, const char* fileName);
void TSTDCALL HUnloadFile();
