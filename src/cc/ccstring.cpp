// Cc.dll's CcString and CcName (ccstring.h), following the original
// (0x10001000-0x10001850). The original inlines strlen / strcpy / strcmp;
// these copies do the same byte loops.
#include "ccstring.h"

#include "probe.h"
#include "runtime.h"

extern "C" {
int __cdecl vsprintf(char* buf, const char* fmt, __builtin_va_list ap);
char* __cdecl _strdup(const char* s);
void __cdecl free(void* p);
int __cdecl _stricmp(const char* a, const char* b);
}

namespace {
unsigned slen(const char* s) {
    unsigned n = 0;
    while (s[n]) ++n;
    return n;
}
void scopy(char* d, const char* s) {
    while ((*d++ = *s++)) {
    }
}
// The original's inlined Clear: the buffer deleted, every field 0.
void clear(CcString* t) {
    ::operator delete(t->str);
    t->str = nullptr;
    t->hashed = false;
    t->length = 0;
    t->hash = 0;
}
// Clear, then a copy of s (strlen + 1 bytes) if not null.
void assign(CcString* t, const char* s) {
    clear(t);
    if (!s) return;
    t->length = (int)slen(s);
    t->str = static_cast<char*>(::operator new((unsigned)t->length + 1));
    scopy(t->str, s);
}
// The constructors: fields 0, then the inlined Clear and copy.
void construct(CcString* t, const char* s) {
    t->hashed = false;
    t->length = 0;
    t->hash = 0;
    t->str = nullptr;
    assign(t, s);
}
// The inlined strcmp: same pointer equal, a null pointer unequal.
bool equal(const char* a, const char* b) {
    if (a == b) return true;
    if (!a || !b) return false;
    for (;; ++a, ++b) {
        if (*a != *b) return false;
        if (!*a) return true;
    }
}
}  // namespace

// ---- CcString ---------------------------------------------------------------

int CcString::iPrimes[16] = {3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59};

CcString::CcString() : hashed(false), hash(0), length(0), str(nullptr) { CC_PROBE(StringCtor); }
CcString::CcString(const char* s) {
    CC_PROBE(StringCtorStr);
    construct(this, s);
}
CcString::CcString(const CcString& b) {
    CC_PROBE(StringCopyCtor);
    construct(this, b.str);
}
CcString::~CcString() {
    CC_PROBE(StringDtor);
    CcString* volatile self = this;  // the stores must stay (docs: clang drops them in a destructor)
    clear(self);
}
void CcString::Clear() {
    CC_PROBE(StringClear);
    clear(this);
}
CcString& CcString::operator=(const char* s) {
    CC_PROBE(StringAssignStr);
    assign(this, s);
    return *this;
}
// Uses b's stored length.
CcString& CcString::operator=(const CcString& b) {
    CC_PROBE(StringAssign);
    clear(this);
    if (b.str) {
        length = b.length;
        str = static_cast<char*>(::operator new((unsigned)length + 1));
        scopy(str, b.str);
    }
    return *this;
}
// No argument: a copy of this. Else a buffer of strlen(s) + 1 + length
// (the stored length) gets strcpy(this) and strcat(s), and the result is a
// copy of it; the buffer is never freed.
CcString CcString::operator+(const char* s) {
    CC_PROBE(StringAddStr);
    if (!s) return CcString(str);
    char* buf = static_cast<char*>(::operator new(slen(s) + 1 + (unsigned)length));
    scopy(buf, str);
    scopy(buf + slen(buf), s);
    return CcString(buf);
}
// As compiled: *this becomes a copy of b (b's pointer is read before this's
// buffer is freed), and the result is a copy of that.
CcString CcString::operator+(const CcString& b) {
    CC_PROBE(StringAdd);
    assign(this, b.str);
    return CcString(str);
}
bool CcString::operator==(const char* s) const {
    CC_PROBE(StringEqStr);
    return equal(str, s);
}
bool CcString::operator==(const CcString& b) const {
    CC_PROBE(StringEq);
    return equal(str, b.str);
}
bool CcString::operator==(int h) {
    CC_PROBE(StringEqHash);
    return Hash() == h;
}
const char* CcString::GetString() const {
    CC_PROBE(StringGetString);
    return str;
}
CcString::operator const char*() const {
    CC_PROBE(StringToChars);
    return str;
}
// The length is strlen of the result; the hash is reset.
void CcString::Format(const char* fmt, ...) {
    CC_PROBE(StringFormat);
    char buf[1024];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    __builtin_va_end(ap);
    assign(this, buf);
}
// The last (up to) 16 characters and the terminating 0, from the end, each
// (signed) times the next prime; cached.
int CcString::Hash() {
    if (!hashed) {
        const int len = length;
        int lo = len - 16;
        if (lo < 1) lo = 0;
        hash = 0;
        const int* p = iPrimes;
        for (int i = len; i > lo; --i) hash += static_cast<signed char>(str[i]) * *p++;
        hashed = true;
    }
    return hash;
}
#pragma clang diagnostic ignored "-Wignored-qualifiers"
const int CcString::GetHashValue() {
    CC_PROBE(StringHash);
    return Hash();
}
CcString::operator int() {
    CC_PROBE(StringToInt);
    return Hash();
}
void CcString::NotifyChange() {
    CC_PROBE(StringNotifyChange);
    hashed = false;
}

// ---- CcName -------------------------------------------------------------------

namespace {
void free_both(CcName* n) {
    CcName* volatile self = n;
    if (n->name) free(n->name);
    if (n->prefix) free(n->prefix);
    self->name = nullptr;
    self->prefix = nullptr;
}
void set(Ptr32<char>& field, const char* s) {
    if (field) free(field), field = nullptr;
    if (s) field = _strdup(s);
}
// Both present, and the same pointer or equal ignoring case.
bool same(const char* a, const char* b) {
    if (!a || !b) return false;
    return a == b || _stricmp(a, b) == 0;
}
}  // namespace

CcName::CcName() : name(nullptr), prefix(nullptr) { CC_PROBE(NameCtor); }
CcName::~CcName() {
    CC_PROBE(NameDtor);
    free_both(this);
}
void CcName::Free() {
    CC_PROBE(NameFree);
    free_both(this);
}
void CcName::Clear() {
    CC_PROBE(NameClear);
    name = nullptr;
    prefix = nullptr;
}
void CcName::SetName(char* s) {
    CC_PROBE(NameSetName);
    set(name, s);
}
void CcName::SetPrefix(char* s) {
    CC_PROBE(NameSetPrefix);
    set(prefix, s);
}
// Both freed first; the prefix pointer is read after the name is copied.
void CcName::operator=(CcName& b) {
    CC_PROBE(NameAssign);
    free_both(this);
    if (b.name) name = _strdup(b.name);
    set(prefix, b.prefix);
}
bool CcName::Cmp(CcName& b) {
    CC_PROBE(NameCmp);
    return same(name, b.name) && same(prefix, b.prefix);
}
bool CcName::operator==(CcName& b) {
    CC_PROBE(NameEq);
    return same(name, b.name) && same(prefix, b.prefix);
}
bool CcName::CmpName(char* s) {
    CC_PROBE(NameCmpName);
    return same(name, s);
}
bool CcName::CmpPrefix(char* s) {
    CC_PROBE(NameCmpPrefix);
    return same(prefix, s);
}
char* CcName::GetName() {
    CC_PROBE(NameGetName);
    return name;
}
char* CcName::GetPrefix() {
    CC_PROBE(NameGetPrefix);
    return prefix;
}
bool CcName::IsVoid() {
    CC_PROBE(NameIsVoid);
    return !name && !prefix;
}
