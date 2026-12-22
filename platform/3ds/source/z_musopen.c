// musopen (UNDERTALE only, CMakeLists.txt): a music file opens with fewer
// SD card calls.
//
// Before: a stream's FILE (ctr_audio_decoder.c's openSource) read its file through stdio with the decoder's 16 KB
// buffer. setvbuf asked the card for the file's size (fstat). Tremor's ov_open reads the headers from the start, asks
// where it is, seeks to the end, reads the last 64 KB for the last page (four 16 KB fills), seeks back to that page and
// then to the audio's start; stdio throws its buffer away at every seek and refills it from the card. The read-ahead
// ring then asked the size again and read the attach position's bytes again, though stdio still held them.
//
// Now the same FILE reads through this byte source: openSource calls CtrMusopen_setvbuf in place of setvbuf, and
// CtrDecoder_startReadAhead calls CtrMusopen_attach in place of CtrReadAhead_attachLate. stdio's buffer, its seeks and
// the decoder's reads are as they were; under them:
// - The descriptor is hidden from stdio (_file -1), so setvbuf asks nothing (its buffer flags are the same as before:
//   unoptimised seeks), and nothing reads the file but this source (stdio's own write, never called on this "rb"
//   FILE, fails on descriptor -1).
// - Tremor's end scan (the first fill after the first size query, when it starts in the last 64 KB) reads the rest of
//   the file in one card read; it serves the following fills in order. Any seek drops it.
// - The ring starts with the bytes stdio's buffer still holds from the decoder's position on (CtrReadAhead_attachSeeded):
//   no second read of them. It asks the card for the size itself, as stock's attach does.
// What a seek does is what stock's did: every SEEK_SET and SEEK_END drops every
// byte held here, SEEK_END asks the card for the size every time, and a fill after a seek reads the card. Only a
// position question (SEEK_CUR 0: ftell, and fseek's first step, which then seeks by SEEK_SET) keeps them. A file that
// changes between two fills in order can be served from the end scan's read-ahead as it was when read, as stock's ring
// serves its 32 KB ahead; music files are read-only game data, so nothing changes them during play.
// Results are stock's: a card error returns -1 with the card's errno, an empty read 0, and neither
// is retried. Fallback (logged "Audio: music source fallback UNEXPECTED <why>", registered in
// tools/analysis/fallback_table.json): "no state memory" (the FILE reads through stdio as before), "no block memory"
// (the end scan reads 16 KB at a time, as before).
//
// The open ends at the first fill after the first size query, at the ring's attach (taken or not),
// or never begins (a file never asked its size): moRead calls once-per-open code (MO_ONCE) at most once per FILE, and
// only while s->opening is set, which that one call clears on entry. Heap: the state (about 40 B) for the FILE's life;
// the end scan's block (at most 64 KB) until it is read out, a seek, the attach or the close. No static data.
//
// Placement: plain sections (UNDERTALE links are plain-S).
// MO_ONCE marks what an open, an attach or a close runs once.

#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)

#include "ctr_read_ahead.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void logInfo(const char* format, ...);
int CtrMusopen_setvbuf(FILE* f, char* buffer, int mode, size_t size);
CtrReadAhead* CtrMusopen_attach(FILE* file, void* fileBuffer, long pos);
// newlib's own FILE functions (stdio.c), which fopen gave the FILE.
_READ_WRITE_RETURN_TYPE __sread(struct _reent* r, void* cookie, char* buf, _READ_WRITE_BUFSIZE_TYPE n);
_fpos_t __sseek(struct _reent* r, void* cookie, _fpos_t offset, int whence);
int __sclose(struct _reent* r, void* cookie);

#define MO_ONCE __attribute__((noinline))
// Tremor's end scan reads from the end less its CHUNKSIZE (65535 bytes) on.
#define MO_TAIL 65536L
// moOpen's answer when it read nothing: the fill reads the card as usual.
#define MO_NONE (-2L)

// Bytes of the file held in memory: [at, at + len) at p.
typedef struct {
    char* p;
    long at, len;
} MoWindow;

typedef struct {
    int fd;
    FILE* file;   // the FILE this source reads for (moStock hands it back to stdio)
    bool opening; // the open's end scan may still come: cleared by moOpen (the one MO_ONCE call a fill makes) and the attach
    long pos;     // the next read's offset
    long size;    // from the last SEEK_END, -1 before the first
    MoWindow fill;  // stdio's buffer (the decoder's): the last fill's bytes while stdio still holds them, else len 0
    MoWindow ahead; // the end scan's block (its own memory), served in order; p NULL and len 0 when none
} MoSource;

static const char moFallbackLog[] = "Audio: music source fallback UNEXPECTED %s\n";
static const char moNoState[] = "no state memory";
static const char moNoBlock[] = "no block memory";

// How many of window w's bytes are at or after pos, 0 if pos is outside them.
static long moHeld(const MoWindow* w, long pos) {
    return pos >= w->at && w->at + w->len > pos ? w->at + w->len - pos : 0;
}

// Every byte held here goes: what a seek does to stdio's buffer.
static void moDrop(MoSource* s) {
    free(s->ahead.p);
    s->ahead.p = NULL;
    s->ahead.len = 0;
    s->fill.len = 0;
}

// The open's one MO_ONCE call from a fill (the first after the first size query): Tremor's end scan, when the fill starts
// in the file's last 64 KB, reads the rest of the file at once. Returns the read's result (bytes, 0 at the end, -1 with
// the card's errno), or MO_NONE when it read nothing (not the end scan, or no block memory).
MO_ONCE static long moOpen(MoSource* s, long pos, long n) {
    s->opening = false;
    long room = s->size - pos;
    if (pos < 0 || room <= n || room > MO_TAIL) return MO_NONE;
    char* block = (char*) malloc((size_t) room);
    if (block == NULL) {
        logInfo(moFallbackLog, moNoBlock);
        return MO_NONE;
    }
    long got = -1;
    if (lseek(s->fd, (off_t) pos, SEEK_SET) == (off_t) pos) got = (long) read(s->fd, block, (size_t) room);
    if (got <= 0) {
        int error = errno;
        free(block);
        errno = error;
        return got < 0 ? -1 : 0;
    }
    s->ahead.p = block;
    s->ahead.at = pos;
    s->ahead.len = got;
    return got;
}

static _READ_WRITE_RETURN_TYPE moRead(struct _reent* r, void* cookie, char* dst, _READ_WRITE_BUFSIZE_TYPE n) {
    (void) r;
    MoSource* s = (MoSource*) cookie;
    long pos = s->pos;
    long k = MO_NONE;
    if (s->opening && s->size >= 0) k = moOpen(s, pos, (long) n);
    long held = moHeld(&s->ahead, pos);
    if (held > 0) {
        k = (long) n < held ? (long) n : held;
        memcpy(dst, s->ahead.p + (pos - s->ahead.at), (size_t) k);
        if (k == held) { // read out: the block goes
            free(s->ahead.p);
            s->ahead.p = NULL;
            s->ahead.len = 0;
        }
    } else if (k == MO_NONE) {
        k = -1;
        if (lseek(s->fd, (off_t) pos, SEEK_SET) == (off_t) pos) k = (long) read(s->fd, dst, n);
    }
    // Bytes, 0 at the end or -1 with the card's errno: as stdio's own read, never read again here.
    if (k < 0) {
        s->fill.len = 0;
        return -1;
    }
    s->fill.at = pos;
    s->fill.len = dst == s->fill.p ? k : 0;
    s->pos = pos + k;
    return (_READ_WRITE_RETURN_TYPE) k;
}

// A seek before the FILE's first read: openSource seeking to a section of a bigger file (a data.win or audiogroup
// sound). Its open never asks the size, so this source saves it nothing, and through it such opens took 20 ms on
// Azahar and 56-68 ms on the Old 2DS against stock's 4 and 16-24. The FILE goes back to
// stdio's own descriptor and functions (setvbuf left its flags as stock's: unoptimised seeks) and seeks there.
static _fpos_t moStock(struct _reent* r, MoSource* s, _fpos_t offset) {
    FILE* f = s->file;
    f->_file = (short) s->fd;
    f->_cookie = f;
    f->_read = __sread;
    f->_seek = __sseek;
    f->_close = __sclose;
    free(s);
    return __sseek(r, f, offset, SEEK_SET);
}

static _fpos_t moSeek(struct _reent* r, void* cookie, _fpos_t offset, int whence) {
    MoSource* s = (MoSource*) cookie;
    if (s->opening && s->size < 0 && s->pos == 0 && s->fill.len == 0 && whence == SEEK_SET) return moStock(r, s, offset);
    if (whence == SEEK_CUR && offset == 0) return (_fpos_t) s->pos; // a position question: stdio keeps its buffer
    moDrop(s);
    long to;
    if (whence == SEEK_END) {
        off_t end = lseek(s->fd, (off_t) offset, SEEK_END); // the card's size now, and its errno if it fails
        if (end < 0) return -1;
        s->size = (long) end - (long) offset;
        to = (long) end;
    } else if (whence == SEEK_SET || whence == SEEK_CUR) {
        to = (whence == SEEK_CUR ? s->pos : 0) + (long) offset;
        if (to < 0) {
            errno = EINVAL;
            return -1;
        }
    } else {
        errno = EINVAL;
        return -1;
    }
    s->pos = to;
    return (_fpos_t) to;
}

MO_ONCE static int moClose(struct _reent* r, void* cookie) {
    (void) r;
    MoSource* s = (MoSource*) cookie;
    int fd = s->fd;
    free(s->ahead.p);
    free(s);
    return close(fd);
}

// openSource's setvbuf, for a decoder's FILE fresh from fopen (with its buffer: the decoder's 16 KB).
MO_ONCE int CtrMusopen_setvbuf(FILE* f, char* buffer, int mode, size_t size) {
    MoSource* s = f->_file >= 0 && buffer != NULL ? (MoSource*) calloc(1, sizeof(MoSource)) : NULL;
    if (s != NULL) {
        s->fd = f->_file;
        s->file = f;
        s->opening = true;
        s->size = -1;
        s->fill.p = buffer;
        f->_file = -1;
        f->_cookie = s;
        f->_read = moRead;
        f->_seek = moSeek;
        f->_close = moClose;
    } else if (buffer != NULL) { // (openSource opens no FILE without a descriptor)
        logInfo(moFallbackLog, moNoState);
    }
    return setvbuf(f, buffer, mode, size);
}

// CtrDecoder_startReadAhead's attach. A FILE of this source goes to a ring with the bytes stdio still holds from pos
// on (none: no pointer); any other the way it went before. The open is over either way.
MO_ONCE CtrReadAhead* CtrMusopen_attach(FILE* file, void* fileBuffer, long pos) {
    if (file == NULL || file->_read != moRead) return CtrReadAhead_attachLate(file, fileBuffer, pos);
    MoSource* s = (MoSource*) file->_cookie;
    s->opening = false;
    free(s->ahead.p);
    s->ahead.p = NULL;
    s->ahead.len = 0;
    long held = moHeld(&s->fill, pos);
    const char* seed = held > 0 ? s->fill.p + (pos - s->fill.at) : NULL;
    return CtrReadAhead_attachSeeded(file, fileBuffer, s->fd, pos, seed, held);
}

#else
typedef int CtrMusopenUnused; // builds without Tremor: nothing here
#endif
