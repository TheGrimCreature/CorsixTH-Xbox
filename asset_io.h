#pragma once
#include <windows.h>

// This NXDK's threaded PDCLib creates a mutex in fopen but does not
// destroy it on fclose. Use one synchronous handle for each asset.
static size_t readAsset(const char* path, void* buffer, size_t capacity) {
  HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return 0;
  DWORD high = 0, received = 0;
  DWORD length = GetFileSize(file, &high);
  bool ok = !high && length && length < capacity &&
            ReadFile(file, buffer, length, &received, nullptr) &&
            received == length;
  return CloseHandle(file) && ok ? received : 0;
}
