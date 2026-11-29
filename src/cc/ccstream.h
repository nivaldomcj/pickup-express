// Cc.dll's chunk streams, the .ccf reader and writer, layouts and exported
// members as the original (docs/cc-replacement.md, "Step 4.2"). Definitions in
// ccstream.cpp.
#pragma once

#include "ptr32.h"

CC_LAYOUT_BEGIN

struct FILE;

// A chunk header on the reader's stack (operator new(0xc)).
class CcReadHeaderData {
protected:
    CcReadHeaderData();

public:
    CcReadHeaderData& operator=(const CcReadHeaderData& b);

    int start;               // +0x00  offset of the chunk's id
    int len;                 // +0x04  its length (id and length included)
    Ptr32<CcReadHeaderData> next;  // +0x08  the next (inner) open chunk
};

// The reader (0x1c): the whole file in one buffer (operator new), read from the
// file in 64 KB blocks as far as needed. Chunks: u16 id, u32 length (both
// byte-swapped when +0x14 is set), then the data.
class CcChunkReadStream {
public:
    CcChunkReadStream(char* path);          // swap = 0
    CcChunkReadStream(char* path, int big);  // swap left as it was (argument unused)
    ~CcChunkReadStream();
    CcChunkReadStream& operator=(const CcChunkReadStream& b);
    unsigned short OpenChunk();  // pushes a header; returns the id
    int ChunkLen();              // innermost chunk's length - 6
    void CloseChunk();           // pops the innermost, position at its end
    int ChunksLeft();            // position before the innermost chunk's end
    void Skip(int n);
    void SeekPos(int pos);
    int GetOffset();
    unsigned char ReadChar();
    unsigned short ReadShort();
    unsigned int ReadInt();
    float ReadFloat();
    void ReadBlock(char* dst, int n);

    Ptr32<CcReadHeaderData> headers;  // +0x00
    Ptr32<unsigned char> buf;         // +0x04
    int loaded;                 // +0x08  bytes read from the file so far
    int pos;                    // +0x0c
    Ptr32<FILE> file;                 // +0x10  0 if the file is missing or empty
    int swap;                   // +0x14
    int size;                   // +0x18
};

// A chunk header on the writer's stack (operator new(8)).
class CcWriteHeaderData {
protected:
    CcWriteHeaderData();

public:
    CcWriteHeaderData& operator=(const CcWriteHeaderData& b);

    int start;                // +0x00
    Ptr32<CcWriteHeaderData> next;  // +0x04
};

// The writer (0x18): the file built in a buffer (realloc in 64 KB steps),
// written and freed by the destructor. No byte swapping.
class CcChunkWriteStream {
public:
    CcChunkWriteStream(char* path);
    ~CcChunkWriteStream();
    CcChunkWriteStream& operator=(const CcChunkWriteStream& b);
    void OpenHeader(unsigned short id);  // id and a 0 length, header pushed
    void CloseHeader();                  // the length filled in, header popped
    void WriteChar(unsigned char v);
    void WriteShort(unsigned short v);
    void WriteInt(unsigned int v);
    void WriteFloat(float v);
    void WriteBlock(char* src, int n);

    Ptr32<CcWriteHeaderData> headers;  // +0x00
    Ptr32<unsigned char> buf;          // +0x04
    int pos;                     // +0x08
    int size;                    // +0x0c  bytes to write
    int cap;                     // +0x10
    Ptr32<FILE> file;                  // +0x14
};

static_assert(sizeof(CcChunkReadStream) == 0x1c);
static_assert(sizeof(CcChunkWriteStream) == 0x18);
static_assert(sizeof(CcReadHeaderData) == 0xc && sizeof(CcWriteHeaderData) == 8);

CC_LAYOUT_END
