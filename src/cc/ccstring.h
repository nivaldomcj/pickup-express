// Cc.dll's CcString and CcName, layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.1"). Definitions in ccstring.cpp.
#pragma once

#include "ptr32.h"

CC_LAYOUT_BEGIN

// CcString (0x10): a heap string (global operator new / delete, msvcrt) with
// its length and a cached hash.
class CcString {
public:
    CcString();
    CcString(const char* s);
    CcString(const CcString& b);
    ~CcString();
    void Clear();
    CcString& operator=(const char* s);
    CcString& operator=(const CcString& b);
    CcString operator+(const char* s);     // the concatenation; its work buffer is leaked
    CcString operator+(const CcString& b);  // sets *this = b first (as the original does), returns a copy
    bool operator==(const char* s) const;
    bool operator==(const CcString& b) const;
    bool operator==(int hash);  // GetHashValue() == hash
    const char* GetString() const;
    operator const char*() const;
    void Format(const char* fmt, ...);  // vsprintf into 1,024 bytes
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wignored-qualifiers"  // part of the mangled name (?BH)
    const int GetHashValue();  // cached until NotifyChange or a new value
#pragma clang diagnostic pop
    operator int();
    void NotifyChange();

protected:
    static int iPrimes[];  // 3, 5, 7, ... 59: the hash's factors

private:
    int Hash();  // GetHashValue's body (not exported)

public:
    bool hashed;  // +0x00
    int hash;     // +0x04
    int length;   // +0x08
    Ptr32<char> str;    // +0x0c
};

// CcName (8): a name and a prefix, both _strdup copies (msvcrt malloc heap),
// compared case-insensitively.
class CcName {
public:
    CcName();
    ~CcName();
    void Free();
    void Clear();  // forgets both pointers without freeing them
    void SetName(char* s);
    void SetPrefix(char* s);
    void operator=(CcName& b);
    bool Cmp(CcName& b);  // names and prefixes all present and equal
    bool operator==(CcName& b);
    bool CmpName(char* s);
    bool CmpPrefix(char* s);
    char* GetName();
    char* GetPrefix();
    bool IsVoid();

    Ptr32<char> name;    // +0x00
    Ptr32<char> prefix;  // +0x04
};

static_assert(sizeof(CcString) == 0x10);
static_assert(sizeof(CcName) == 8);

CC_LAYOUT_END
