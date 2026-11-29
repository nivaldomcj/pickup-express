// Cc.dll's chunk streams (ccstream.h), following the original
// (0x10001870-0x10002480).
#include "ccstream.h"

#include "probe.h"
#include "runtime.h"
#include "x87mem.h"

extern "C" {
int __cdecl fseek(FILE* f, long off, int origin);
long __cdecl ftell(FILE* f);
size_t __cdecl fread(void* dst, size_t size, size_t n, FILE* f);
size_t __cdecl fwrite(const void* src, size_t size, size_t n, FILE* f);
void* __cdecl realloc(void* p, size_t n);
void __cdecl free(void* p);
}

// ---- reading --------------------------------------------------------------------

CcReadHeaderData::CcReadHeaderData() {}
CcReadHeaderData& CcReadHeaderData::operator=(const CcReadHeaderData& b) {
    CC_PROBE(ReadHeaderAssign);
    start = b.start, len = b.len, next = b.next;
    return *this;
}

namespace {
// Both constructors: no headers, no buffer; with a non-empty file the whole
// size is allocated (nothing read yet). The other fields stay as they were
// when the file is missing.
void open_read(CcChunkReadStream* s, const char* path) {
    s->buf = nullptr;
    s->headers = nullptr;
    s->file = fopen(path, "rb");
}
void alloc_read(CcChunkReadStream* s) {
    if (!s->file) return;
    fseek(s->file, 0, 2);
    s->size = ftell(s->file);
    fseek(s->file, 0, 0);
    if (s->size == 0) {
        fclose(s->file);
        s->file = nullptr;
        return;
    }
    s->buf = static_cast<unsigned char*>(::operator new((unsigned)s->size));
    s->loaded = 0;
    s->pos = 0;
}
// Reads 64 KB blocks (the last one shorter) until pos + n bytes are in. Past
// the end of the file this never returns, as in the original.
void need(CcChunkReadStream* s, int n) {
    while (s->loaded < s->pos + n) {
        unsigned block = 0x10000;
        if (s->size < s->loaded + 0x10000) block = (unsigned)(s->size - s->loaded);
        fread(s->buf + s->loaded, block, 1, s->file);
        s->loaded += (int)block;
    }
}
unsigned read_int(CcChunkReadStream* s) {
    need(s, 4);
    unsigned v;
    memcpy(&v, s->buf + s->pos, 4);
    s->pos += 4;
    if (s->swap) v = (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24);
    return v;
}
unsigned short read_short(CcChunkReadStream* s) {
    need(s, 2);
    unsigned short v;
    memcpy(&v, s->buf + s->pos, 2);
    s->pos += 2;
    if (s->swap) v = (unsigned short)((v >> 8) | (v << 8));
    return v;
}
// The link that points at the innermost header (the head or a next field),
// and the header before it.
Ptr32<CcReadHeaderData>* last_link(CcChunkReadStream* s) {
    Ptr32<CcReadHeaderData>* l = &s->headers;
    while ((*l)->next) l = &(*l)->next;
    return l;
}
}  // namespace

CcChunkReadStream::CcChunkReadStream(char* path) {
    CC_PROBE(ReadStreamCtor);
    open_read(this, path);
    swap = 0;
    alloc_read(this);
}
CcChunkReadStream::CcChunkReadStream(char* path, int) {
    CC_PROBE(ReadStreamCtorBig);
    open_read(this, path);
    alloc_read(this);
}
// The header stack is not freed.
CcChunkReadStream::~CcChunkReadStream() {
    CC_PROBE(ReadStreamDtor);
    if (file) fclose(file);
    if (buf) ::operator delete(buf);
}
CcChunkReadStream& CcChunkReadStream::operator=(const CcChunkReadStream& b) {
    CC_PROBE(ReadStreamAssign);
    headers = b.headers, buf = b.buf, loaded = b.loaded, pos = b.pos, file = b.file, swap = b.swap, size = b.size;
    return *this;
}
// A new innermost header at the position, then the id and length.
unsigned short CcChunkReadStream::OpenChunk() {
    CC_PROBE(ReadStreamOpenChunk);
    if (!file) return 0;
    Ptr32<CcReadHeaderData>* l = &headers;
    while (*l) l = &(*l)->next;
    auto* h = static_cast<CcReadHeaderData*>(::operator new(0xc));
    *l = h;
    h->start = pos;
    h->next = nullptr;
    const unsigned short id = read_short(this);
    h->len = (int)read_int(this);
    return id;
}
int CcChunkReadStream::ChunkLen() {
    CC_PROBE(ReadStreamChunkLen);
    if (!file || !headers) return 0;
    return (*last_link(this))->len - 6;
}
void CcChunkReadStream::CloseChunk() {
    CC_PROBE(ReadStreamCloseChunk);
    if (!file || !headers) return;
    Ptr32<CcReadHeaderData>* l = last_link(this);
    pos = (*l)->len + (*l)->start;
    ::operator delete(*l);
    *l = nullptr;
}
int CcChunkReadStream::ChunksLeft() {
    CC_PROBE(ReadStreamChunksLeft);
    if (!file || !headers) return 0;
    const CcReadHeaderData* h = *last_link(this);
    return pos < h->len + h->start;
}
void CcChunkReadStream::Skip(int n) {
    CC_PROBE(ReadStreamSkip);
    pos += n;
}
void CcChunkReadStream::SeekPos(int p) {
    CC_PROBE(ReadStreamSeekPos);
    pos = p;
}
int CcChunkReadStream::GetOffset() {
    CC_PROBE(ReadStreamGetOffset);
    return pos;
}
unsigned char CcChunkReadStream::ReadChar() {
    CC_PROBE(ReadStreamReadChar);
    need(this, 1);
    return buf[pos++];
}
unsigned short CcChunkReadStream::ReadShort() {
    CC_PROBE(ReadStreamReadShort);
    return read_short(this);
}
unsigned int CcChunkReadStream::ReadInt() {
    CC_PROBE(ReadStreamReadInt);
    return read_int(this);
}
// The int's bits loaded with fld (a signalling NaN comes back quiet).
float CcChunkReadStream::ReadFloat() {
    CC_PROBE(ReadStreamReadFloat);
    const unsigned v = read_int(this);
#ifdef CC_PORTABLE
    return pux::cc::x87::quiet(__builtin_bit_cast(float, v));
#else
    float f;
    __asm__ volatile("flds %1" : "=t"(f) : "m"(v));
    return f;
#endif
}
void CcChunkReadStream::ReadBlock(char* dst, int n) {
    CC_PROBE(ReadStreamReadBlock);
    need(this, n);
    for (int i = 0; i < n; ++i) dst[i] = (char)buf[pos++];
}

// ---- writing --------------------------------------------------------------------

CcWriteHeaderData::CcWriteHeaderData() {}
CcWriteHeaderData& CcWriteHeaderData::operator=(const CcWriteHeaderData& b) {
    CC_PROBE(WriteHeaderAssign);
    start = b.start, next = b.next;
    return *this;
}

namespace {
// One 64 KB step if pos + n does not fit (WriteBlock grows by more).
void grow(CcChunkWriteStream* s, int n) {
    if (s->cap < s->pos + n) {
        s->cap += 0x10000;
        s->buf = static_cast<unsigned char*>(realloc(s->buf, (size_t)s->cap));
    }
}
void written(CcChunkWriteStream* s, int n) {
    if (s->size < s->pos + n) s->size = s->pos + n;
}
}  // namespace

CcChunkWriteStream::CcChunkWriteStream(char* path) {
    CC_PROBE(WriteStreamCtor);
    headers = nullptr, buf = nullptr, pos = 0, size = 0, cap = 0;
    file = fopen(path, "wb");
}
// The buffer is written only if the file opened; then it is freed.
CcChunkWriteStream::~CcChunkWriteStream() {
    CC_PROBE(WriteStreamDtor);
    if (!file) return;
    if (buf) {
        fwrite(buf, 1, (size_t)size, file);
        free(buf);
    }
    fclose(file);
}
CcChunkWriteStream& CcChunkWriteStream::operator=(const CcChunkWriteStream& b) {
    CC_PROBE(WriteStreamAssign);
    headers = b.headers, buf = b.buf, pos = b.pos, size = b.size, cap = b.cap, file = b.file;
    return *this;
}
void CcChunkWriteStream::OpenHeader(unsigned short id) {
    CC_PROBE(WriteStreamOpenHeader);
    if (!file) return;
    Ptr32<CcWriteHeaderData>* l = &headers;
    while (*l) l = &(*l)->next;
    auto* h = static_cast<CcWriteHeaderData*>(::operator new(8));
    *l = h;
    h->start = pos;
    h->next = nullptr;
    grow(this, 2);
    written(this, 2);
    memcpy(buf + pos, &id, 2);
    pos += 2;
    grow(this, 4);
    written(this, 4);
    memset(buf + pos, 0, 4);
    pos += 4;
}
// The length (from the id to the position) goes after the id; the position
// stays where it was.
void CcChunkWriteStream::CloseHeader() {
    CC_PROBE(WriteStreamCloseHeader);
    if (!file || !headers) return;
    Ptr32<CcWriteHeaderData>* l = &headers;
    while ((*l)->next) l = &(*l)->next;
    const int end = pos, start = (*l)->start;
    pos = start + 2;
    if (cap < start + 6) {
        cap += 0x10000;
        buf = static_cast<unsigned char*>(realloc(buf, (size_t)cap));
    }
    written(this, 4);
    const int len = end - start;
    memcpy(buf + pos, &len, 4);
    pos += len - 2;
    ::operator delete(*l);
    *l = nullptr;
}
void CcChunkWriteStream::WriteChar(unsigned char v) {
    CC_PROBE(WriteStreamWriteChar);
    grow(this, 1);
    written(this, 1);
    buf[pos++] = v;
}
void CcChunkWriteStream::WriteShort(unsigned short v) {
    CC_PROBE(WriteStreamWriteShort);
    grow(this, 2);
    written(this, 2);
    memcpy(buf + pos, &v, 2);
    pos += 2;
}
void CcChunkWriteStream::WriteInt(unsigned int v) {
    CC_PROBE(WriteStreamWriteInt);
    grow(this, 4);
    written(this, 4);
    memcpy(buf + pos, &v, 4);
    pos += 4;
}
// Through the x87 (fld / fstp), as the original: a signalling NaN is written quiet.
void CcChunkWriteStream::WriteFloat(float v) {
    CC_PROBE(WriteStreamWriteFloat);
    grow(this, 4);
    written(this, 4);
#ifdef CC_PORTABLE
    const float q = pux::cc::x87::quiet(v);
    __builtin_memcpy(buf + pos, &q, 4);
#else
    __asm__ volatile("flds %1\n\tfstps %0" : "=m"(*reinterpret_cast<float*>(buf + pos)) : "m"(v));
#endif
    pos += 4;
}
// Grows once by n rounded down to 64 KB, plus 64 KB.
void CcChunkWriteStream::WriteBlock(char* src, int n) {
    CC_PROBE(WriteStreamWriteBlock);
    if (cap < pos + n) {
        cap += (int)((unsigned)n & 0xffff0000u) + 0x10000;
        buf = static_cast<unsigned char*>(realloc(buf, (size_t)cap));
    }
    written(this, n);
    for (int i = 0; i < n; ++i) buf[pos + i] = (unsigned char)src[i];
    pos += n;
}
