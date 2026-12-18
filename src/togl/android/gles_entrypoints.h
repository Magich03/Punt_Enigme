#pragma once
namespace portal2_android
{
void *GetProcAddress(const char *name, bool &okay, bool required, void *fallback);
bool HasExtension(const char *name);
bool HasFunctionality(const char *name);
}
