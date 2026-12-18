#include "tier1/uniqueid.h"
#include "tier1/utlbuffer.h"
#include "tier0/dbg.h"
#include <sys/random.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>

static const unsigned char kTextOrder[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 };
static int HexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
void CreateUniqueId(UniqueId_t *dest)
{
    size_t filled = 0;
    while (filled < sizeof(dest->m_Value))
    {
        ssize_t n = getrandom(dest->m_Value + filled, sizeof(dest->m_Value) - filled, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) Error("CreateUniqueId: getrandom failed (%d)\n", errno);
        filled += static_cast<size_t>(n);
    }
    dest->m_Value[7] = (dest->m_Value[7] & 15) | 0x40;
    dest->m_Value[8] = (dest->m_Value[8] & 63) | 0x80;
}
void InvalidateUniqueId(UniqueId_t *dest) { memset(dest, 0, sizeof(*dest)); }
bool IsUniqueIdEqual(const UniqueId_t &a, const UniqueId_t &b) { return memcmp(&a, &b, sizeof(a)) == 0; }
bool IsUniqueIdValid(const UniqueId_t &id) { UniqueId_t zero = {}; return !IsUniqueIdEqual(id, zero); }
void CopyUniqueId(const UniqueId_t &src, UniqueId_t *dest) { *dest = src; }
bool UniqueIdFromString(UniqueId_t *dest, const char *text, int maxLen)
{
    InvalidateUniqueId(dest);
    if (!text || maxLen < 0) return false;
    size_t length = maxLen ? strnlen(text, maxLen) : strlen(text);
    while (length && (*text == ' ' || *text == '\t' || *text == '\n' || *text == '\r')) { ++text; --length; }
    while (length && (text[length-1] == ' ' || text[length-1] == '\t' || text[length-1] == '\n' || text[length-1] == '\r')) --length;
    if (length != 36) return false;
    UniqueId_t value = {};
    size_t cursor = 0;
    for (int i = 0; i < 16; ++i)
    {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            if (text[cursor++] != '-') return false;
        int hi = HexDigit(text[cursor++]), lo = HexDigit(text[cursor++]);
        if (hi < 0 || lo < 0) return false;
        value.m_Value[kTextOrder[i]] = static_cast<unsigned char>((hi << 4) | lo);
    }
    *dest = value;
    return true;
}
void UniqueIdToString(const UniqueId_t &id, char *out, int size)
{
    if (size <= 0) return;
    char text[37];
    const char *hex = "0123456789abcdef";
    int cursor = 0;
    for (int i = 0; i < 16; ++i)
    {
        if (i == 4 || i == 6 || i == 8 || i == 10) text[cursor++] = '-';
        unsigned char value = id.m_Value[kTextOrder[i]];
        text[cursor++] = hex[value >> 4]; text[cursor++] = hex[value & 15];
    }
    text[cursor] = 0;
    snprintf(out, size, "%s", text);
}
bool Serialize(CUtlBuffer &buf, const UniqueId_t &id)
{
    if (buf.IsText()) { char text[37]; UniqueIdToString(id, text, sizeof(text)); buf.PutString(text); }
    else buf.Put(&id, sizeof(id));
    return buf.IsValid();
}
bool Unserialize(CUtlBuffer &buf, UniqueId_t &id)
{
    if (buf.IsText())
    {
        char text[38];
        buf.GetString(text, sizeof(text));
        return buf.IsValid() && UniqueIdFromString(&id, text);
    }
    buf.Get(&id, sizeof(id));
    return buf.IsValid();
}
