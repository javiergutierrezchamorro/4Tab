/* 4TabZip.h — the updater's portable core, included by 4TabUpdate.cpp and by tests/ (Build 4.45).
   The includer provides BYTE/WORD/WCHAR/ULONGLONG, <string.h>, <stdlib.h>, UPD_MEMBER, UPD_EXE_CAP
   and UPD_INI_CAP. No Win32 calls belong here. */
#pragma once

/* ============================================================================================
   Portable core: 32-bit readers, raw DEFLATE (RFC 1951), the ZIP central directory
   (PK\5\6 / PK\1\2 / PK\3\4) and the VERSIONINFO walk. No Win32 here.
   ============================================================================================ */
typedef unsigned int   U32;    /* the portable core's 32-bit type; windows.h owns BYTE/WORD/DWORD */

#if defined(_MSC_VER) && !defined(__clang__)
#define UPD_INLINE __forceinline
#else
#define UPD_INLINE inline
#endif
static UPD_INLINE U32 UpdRd16(const BYTE* p) { return (U32)p[0] | ((U32)p[1] << 8); }
static UPD_INLINE U32 UpdRd32(const BYTE* p) { return (U32)p[0] | ((U32)p[1] << 8) | ((U32)p[2] << 16) | ((U32)p[3] << 24); }

static int UpdNameEq(const char* a, const char* b)      /* case-insensitive, ASCII */
{
    while (*a && *b) {
        char ca = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a;
        char cb = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

static int UpdPrefixEq(const char* n, const char* pre)  /* case-insensitive prefix, ASCII */
{
    while (*pre) {
        char ca = *n >= 'A' && *n <= 'Z' ? (char)(*n + 32) : *n;
        char cb = *pre >= 'A' && *pre <= 'Z' ? (char)(*pre + 32) : *pre;
        if (ca != cb) return 0;
        n++; pre++;
    }
    return 1;
}

static int UpdIsIniMember(const char* n)
{
    int len = 0, i;
    if (!n) return 0;
    while (len <= 14 && n[len]) len++;
    /* "4Tab-xx.ini" or "4Tab-xx-XX.ini": letters and one dash only, so no path can hide in it */
    if ((len != 11 && len != 14) || !UpdPrefixEq(n, "4Tab-") || !UpdNameEq(n + len - 4, ".ini")) return 0;
    for (i = 5; i < len - 4; i++) {
        int c = (unsigned char)n[i];
        if (i == 7) { if (c != '-') return 0; }
        else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return 0;
    }
    return 1;
}

static void UpdVerCopy(WCHAR* dst, const WCHAR* src, int cch)
{
    int i = 0;
    while (i + 1 < cch && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static int UpdNameEqW(const WCHAR* a, const WCHAR* b)   /* case-insensitive wide compare */
{
    while (*a && *b) {
        WCHAR ca = *a >= L'A' && *a <= L'Z' ? *a + 32 : *a;
        WCHAR cb = *b >= L'A' && *b <= L'Z' ? *b + 32 : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

/* narrow member name -> wide (release ZIP names are pure ASCII) */
static void UpdAtoW(WCHAR* dst, const char* src, int cch)
{
    int i = 0;
    while (i + 1 < cch && src[i]) { dst[i] = (WCHAR)(BYTE)src[i]; i++; }
    dst[i] = 0;
}

/* ---- raw DEFLATE decoder (RFC 1951; the classic canonical-Huffman walk) ---- */
#define INFBITS_MAX 15

typedef struct {
    const BYTE* in;  size_t inlen;  size_t inpos;
    BYTE*       out; size_t outlen; size_t outpos;
    int bitbuf, bitcnt;
} Inf;

typedef struct { short count[INFBITS_MAX + 1]; short symbol[288]; } Huff;

static int InfBits(Inf* s, int need)
{
    long val = (long)s->bitbuf;
    if (need == 0) return 0;
    while (s->bitcnt < need) {
        if (s->inpos >= s->inlen) return -1;            /* out of input */
        val |= (long)(s->in[s->inpos++]) << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = (int)(val >> need);
    s->bitcnt -= need;
    return (int)(val & ((1L << need) - 1));
}

/* build a canonical Huffman table from the code lengths; < 0 = over-subscribed */
static int InfConstruct(Huff* h, const short* length, int n)
{
    int symbol, len, left;
    short offs[INFBITS_MAX + 1];
    for (len = 0; len <= INFBITS_MAX; len++) h->count[len] = 0;
    for (symbol = 0; symbol < n; symbol++) h->count[length[symbol]]++;
    if (h->count[0] == n) return 0;                     /* empty code: caller decides */
    left = 1;
    for (len = 1; len <= INFBITS_MAX; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) return left;
    }
    offs[1] = 0;
    for (len = 1; len < INFBITS_MAX; len++) offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (symbol = 0; symbol < n; symbol++)
        if (length[symbol]) h->symbol[offs[length[symbol]]++] = (short)symbol;
    return left;
}

static int InfDecode(Inf* s, const Huff* h)
{
    int len, code = 0, first = 0, index = 0, count;
    for (len = 1; len <= INFBITS_MAX; len++) {
        int b = InfBits(s, 1);
        if (b < 0) return b;
        code |= b;
        count = h->count[len];
        /* An incomplete Huffman tree has bit patterns with no symbol. Reject those instead
           of letting a negative (code - first) index walk before the symbol table. */
        if (code >= first && code - first < count) {
            int slot = index + (code - first);
            if (slot < 0 || slot >= (int)(sizeof(h->symbol) / sizeof(h->symbol[0]))) return -10;
            return h->symbol[slot];
        }
        index += count; first += count; first <<= 1; code <<= 1;
    }
    return -10;                                         /* ran out of codes */
}

static int InfCodes(Inf* s, const Huff* lit, const Huff* dist)
{
    static const short lens[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const short lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const short dsts[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const short dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    int symbol, len, eb;
    do {
        symbol = InfDecode(s, lit);
        if (symbol < 0) return symbol;
        if (symbol < 256) {                             /* literal */
            if (s->outpos >= s->outlen) return -5;
            s->out[s->outpos++] = (BYTE)symbol;
        } else if (symbol > 256) {                      /* length/distance pair */
            unsigned d;
            symbol -= 257;
            if (symbol >= 29) return -10;
            if ((eb = InfBits(s, lext[symbol])) < 0) return eb;
            len = lens[symbol] + eb;
            symbol = InfDecode(s, dist);
            if (symbol < 0 || symbol >= 30) return -10;
            if ((eb = InfBits(s, dext[symbol])) < 0) return eb;
            d = (unsigned)(dsts[symbol] + eb);
            if ((size_t)d > s->outpos) return -11;      /* match before the output start */
            while (len--) {
                if (s->outpos >= s->outlen) return -5;
                s->out[s->outpos] = s->out[s->outpos - d];
                s->outpos++;
            }
        }
    } while (symbol != 256);                            /* 256 = end of block */
    return 0;
}

static int InfStored(Inf* s)
{
    unsigned len;
    s->bitbuf = 0; s->bitcnt = 0;                       /* stored blocks start on a byte edge */
    if (s->inpos > s->inlen || s->inlen - s->inpos < 4) return -2;
    len = (unsigned)s->in[s->inpos] | ((unsigned)s->in[s->inpos + 1] << 8);
    if (len != (~UpdRd16(s->in + s->inpos + 2) & 0xFFFFu)) return -3;
    s->inpos += 4;
    if ((size_t)len > s->inlen - s->inpos) return -2;
    if (s->outpos > s->outlen || (size_t)len > s->outlen - s->outpos) return -5;
    memcpy(s->out + s->outpos, s->in + s->inpos, len);
    s->outpos += len; s->inpos += len;
    return 0;
}

static int InfFixed(Inf* s)
{
    short lengths[288];
    int symbol;
    Huff lit, dist;
    for (symbol = 0; symbol < 144; symbol++) lengths[symbol] = 8;
    for (; symbol < 256; symbol++) lengths[symbol] = 9;
    for (; symbol < 280; symbol++) lengths[symbol] = 7;
    for (; symbol < 288; symbol++) lengths[symbol] = 8;  /* RFC 1951 fixed codes 280–287 are 8 bits */
    if (InfConstruct(&lit, lengths, 288)) return -7;     /* the fixed literal tree is complete */
    for (symbol = 0; symbol < 30; symbol++) lengths[symbol] = 5;
    if (InfConstruct(&dist, lengths, 30) != 2048) return -7; /* 30 five-bit codes; 2 codes are reserved */
    return InfCodes(s, &lit, &dist);
}

static int InfDynamic(Inf* s)
{
    static const short ORDER[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    short lengths[286 + 30];
    int nlen, ndist, ncode, index = 0, symbol, err;
    Huff lit, dist;
    nlen  = InfBits(s, 5);
    ndist = InfBits(s, 5);
    ncode = InfBits(s, 4);
    if (nlen < 0 || ndist < 0 || ncode < 0) return -1;          /* checked BEFORE the bias is added */
    nlen += 257; ndist += 1; ncode += 4;
    if (nlen > 286 || ndist > 30) return -8;
    for (index = 0; index < ncode; index++) {
        symbol = InfBits(s, 3);
        if (symbol < 0) return symbol;
        lengths[ORDER[index]] = (short)symbol;
    }
    for (; index < 19; index++) lengths[ORDER[index]] = 0;
    if (InfConstruct(&lit, lengths, 19)) return -7;     /* the code-length code */
    index = 0;
    while (index < nlen + ndist) {
        symbol = InfDecode(s, &lit);
        if (symbol < 0) return symbol;
        if (symbol < 16) lengths[index++] = (short)symbol;
        else {
            int len = 0, rep, extra;
            if (symbol == 16) {
                if (index == 0) return -5;
                len = lengths[index - 1];
                extra = InfBits(s, 2);
                if (extra < 0) return extra;
                rep = 3 + extra;
            } else if (symbol == 17) {
                extra = InfBits(s, 3);
                if (extra < 0) return extra;
                rep = 3 + extra;
            } else {
                extra = InfBits(s, 7);
                if (extra < 0) return extra;
                rep = 11 + extra;
            }
            if (index + rep > nlen + ndist) return -5;
            while (rep--) lengths[index++] = (short)len;
        }
    }
    if (!lengths[256]) return -9;                       /* no end-of-block code */
    /* an incomplete code is legal only for a lone symbol (zlib/7-Zip emit one distance code when
       every match shares a distance); anything else incomplete or over-subscribed is corrupt */
    err = InfConstruct(&lit, lengths, nlen);
    if (err && (err < 0 || nlen != lit.count[0] + lit.count[1])) return -7;
    err = InfConstruct(&dist, lengths + nlen, ndist);
    if (err && (err < 0 || ndist != dist.count[0] + dist.count[1])) return -7;
    return InfCodes(s, &lit, &dist);
}

/* inflate exactly dstlen bytes out of src; 0 = the block stream ended and the sizes matched */
static int ZipInflate(const BYTE* src, size_t srclen, BYTE* dst, size_t dstlen)
{
    Inf s;
    s.in = src; s.inlen = srclen; s.inpos = 0;
    s.out = dst; s.outlen = dstlen; s.outpos = 0;
    s.bitbuf = 0; s.bitcnt = 0;
    for (;;) {
        int last = InfBits(&s, 1), type = InfBits(&s, 2), err;
        if (last < 0 || type < 0) return -1;
        err = type == 0 ? InfStored(&s) : type == 1 ? InfFixed(&s) : type == 2 ? InfDynamic(&s) : -4;
        if (err) return err;
        if (last) break;
    }
    return s.outpos == dstlen && s.inpos == srclen ? 0 : -6;
}

/* ---- ZIP central-directory walk ---- */
typedef struct { char name[64]; U32 flags, method, crc, csize, usize, lho; } ZipEnt;
typedef struct { const BYTE* p; size_t cdOff; U32 n, i, left; const BYTE* cd; } ZipWalk;

/* locate the end-of-central-directory record (comments can be up to 64 KB) */
static int ZipOpen(ZipWalk* z, const BYTE* p, size_t cb)
{
    long e, floor;
    size_t off;
    U32 n, cdOff, cdSize;
    if (!z || !p || cb < 22) return 0;
    floor = cb > 66000 ? (long)(cb - 66000) : 0;
    for (e = (long)cb - 22; e >= floor; e--)
        if (p[e] == 0x50 && p[e + 1] == 0x4B && p[e + 2] == 0x05 && p[e + 3] == 0x06) break;
    if (e < floor) return 0;
    off = (size_t)e;
    /* EOCD must end exactly at EOF; reject false signatures inside the comment/body. */
    if ((size_t)UpdRd16(p + off + 20) != cb - off - 22) return 0;
    n = UpdRd16(p + off + 10);                      /* total entries */
    if (!n || n > 64 || UpdRd16(p + off + 8) != n ||
        UpdRd16(p + off + 4) || UpdRd16(p + off + 6)) return 0; /* no multi-disk; small known package */
    cdOff = UpdRd32(p + off + 16);
    cdSize = UpdRd32(p + off + 12);
    /* subtraction-based bounds checks do not wrap on 32-bit x86. */
    if ((size_t)cdOff > off || (size_t)cdSize > off - (size_t)cdOff) return 0;
    z->p = p; z->cdOff = (size_t)cdOff;
    z->n = n; z->i = 0; z->left = cdSize; z->cd = p + (size_t)cdOff;
    return 1;
}

/* next central-directory entry; 0 when the walk is done (or the directory is malformed) */
static int ZipNext(ZipWalk* z, ZipEnt* ent)
{
    const BYTE* c;
    unsigned nlen, elen, clen, i;
    size_t step;
    if (!z || !ent || z->i >= z->n || z->left < 46) return 0;
    c = z->cd;
    if (!(c[0] == 0x50 && c[1] == 0x4B && c[2] == 0x01 && c[3] == 0x02)) return 0;
    nlen = UpdRd16(c + 28); elen = UpdRd16(c + 30); clen = UpdRd16(c + 32);
    step = 46u + (size_t)nlen + elen + clen;
    if (step > z->left || nlen >= sizeof(ent->name)) return 0;
    /* Names are strict printable ASCII. Embedded NULs, controls and Unicode aliases
       must not alias one of the allow-listed member names or reach path construction. */
    if (!nlen) return 0;
    for (i = 0; i < nlen; i++) if (c[46 + i] < 0x20 || c[46 + i] > 0x7E) return 0;
    memcpy(ent->name, c + 46, nlen);
    ent->name[nlen] = 0;
    ent->flags  = UpdRd16(c + 8);
    ent->method = UpdRd16(c + 10);
    ent->crc    = UpdRd32(c + 16);
    ent->csize  = UpdRd32(c + 20);
    ent->usize  = UpdRd32(c + 24);
    ent->lho    = UpdRd32(c + 42);
    if (ent->flags & (0x0001u | 0x0040u)) return 0;    /* encrypted / strong-encryption ZIPs unsupported */
    z->cd += step;
    z->left -= (U32)step;
    z->i++;
    return 1;
}

/* A central directory is valid only when exactly its declared entries consume all bytes. */
static int ZipWalkComplete(const ZipWalk* z)
{
    return z && z->i == z->n && z->left == 0;
}

/* CRC-32 (ZIP/IEEE): one 256-entry table, rebuilt cheaply and kept local to this worker. */
static U32 ZipCrc32(const BYTE* p, size_t cb)
{
    U32 table[256], crc = 0xFFFFFFFFu;
    unsigned i, bit;
    size_t j;
    for (i = 0; i < 256; i++) {
        U32 c = i;
        for (bit = 0; bit < 8; bit++) c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
        table[i] = c;
    }
    for (j = 0; j < cb; j++) crc = table[(crc ^ p[j]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

/* extract one member into a malloc'ed buffer; returns the byte count or 0 */
static U32 ZipExtract(const ZipWalk* z, const ZipEnt* ent, BYTE** out)
{
    const BYTE* c;
    const BYTE* data;
    size_t off, dataOff, nameLen;
    U32 memberCap;
    unsigned nlen, elen;
    BYTE* buf;
    if (!out) return 0;
    *out = NULL;
    if (!z || !ent || !z->p) return 0;
    if (UpdNameEq(ent->name, UPD_MEMBER)) memberCap = UPD_EXE_CAP;
    else if (UpdIsIniMember(ent->name)) memberCap = UPD_INI_CAP;
    else return 0;                                  /* never extract an unconsumed ZIP member */
    off = (size_t)ent->lho;
    if (off > z->cdOff || z->cdOff - off < 30) return 0;
    c = z->p + off;
    if (!(c[0] == 0x50 && c[1] == 0x4B && c[2] == 0x03 && c[3] == 0x04)) return 0;
    nlen = UpdRd16(c + 26); elen = UpdRd16(c + 28);
    if ((size_t)nlen > z->cdOff - off - 30 ||
        (size_t)elen > z->cdOff - off - 30 - (size_t)nlen) return 0;
    nameLen = strlen(ent->name);
    if (nameLen != nlen || memcmp(c + 30, ent->name, nameLen) != 0) return 0;
    if (UpdRd16(c + 6) != ent->flags || UpdRd16(c + 8) != ent->method) return 0;
    dataOff = off + 30u + (size_t)nlen + (size_t)elen;
    if (dataOff > z->cdOff || (size_t)ent->csize > z->cdOff - dataOff) return 0;
    if (!ent->usize || ent->usize > memberCap) return 0; /* per-type cap prevents oversized expansion */
    buf = (BYTE*)malloc((size_t)ent->usize);
    if (!buf) return 0;
    data = z->p + dataOff;
    if (ent->method == 0) {                             /* stored */
        if (ent->csize != ent->usize) { free(buf); return 0; }
        memcpy(buf, data, ent->usize);
    } else if (ent->method == 8) {                      /* deflate */
        if (ZipInflate(data, ent->csize, buf, ent->usize)) { free(buf); return 0; }
    } else { free(buf); return 0; }
    if (ZipCrc32(buf, ent->usize) != ent->crc) { free(buf); return 0; }
    *out = buf;
    return ent->usize;
}

/* ---- VERSIONINFO straight from the PE (file layout, not the resource table) ---- */

/* RVA -> file offset through the section table (raw bytes only); -1 = unmapped.
   The raw-pointer + RVA delta is checked before addition, including on 32-bit x86. */
static long UpdRvaToOff(const BYTE* pSec, WORD nSec, U32 rva, size_t cb)
{
    WORD i;
    for (i = 0; i < nSec; i++) {
        const BYTE* s = pSec + (size_t)i * 40;
        U32 va = UpdRd32(s + 12), rawSize = UpdRd32(s + 16);
        if (rawSize && rva >= va && rva - va < rawSize) {
            U32 delta = rva - va, rawOff = UpdRd32(s + 20);
            U32 off;
            if (delta > 0xFFFFFFFFu - rawOff) return -1;
            off = rawOff + delta;
            if ((size_t)off > cb || off > 0x7FFFFFFFu) return -1;
            return (long)off;
        }
    }
    return -1;
}

/* quad -> "maj.min" (or "maj.min.rev.build" when the low words are set) */
static void UpdVerText(U32 hi, U32 lo, WCHAR* psz, int cch)
{
    WCHAR b[24], *p = b;
    U32 part[4];
    int i, k = 0;
    part[0] = hi >> 16; part[1] = hi & 0xFFFF; part[2] = lo >> 16; part[3] = lo & 0xFFFF;
    if (part[2] || part[3]) k = 4; else k = 2;
    for (i = 0; i < k; i++) {
        WCHAR num[8], *q = num;
        U32 v = part[i];
        if (i) *p++ = L'.';
        do { *q++ = (WCHAR)(L'0' + v % 10); v /= 10; } while (v);
        while (q > num) *p++ = *--q;
    }
    *p = 0;
    UpdVerCopy(psz, b, cch);
}

static int UpdWcsEq(const WCHAR* a, const WCHAR* b, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] != b[i]) return 0;
    return 1;
}

/* walk DOS header -> PE -> .rsrc -> RT_VERSION leaf -> VS_FIXEDFILEINFO.
   Every read is bounds-checked; the 0xFEEF04BD signature gates the result,
   so a malformed member can never invent a version. */
static int UpdVerFromMem(const BYTE* p, size_t cb, ULONGLONG* pqVer, WCHAR* pszText, int cchText)
{
    static const WCHAR prodKey[] = L"ProductVersion";
    U32 lfanew, rvaRsrc, rva, offEnt, dataSize;
    const BYTE *pe, *dd, *sec, *v;
    WORD nSec, sizeOpt, magic, wLen, wValLen;
    size_t peOff, secOff, ddOff, o, oPick, oLeaf, oData;
    size_t i;
    int havePick, lvl, oSig, j, k;
    *pqVer = 0;
    if (pszText && cchText > 0) pszText[0] = 0;
    if (!p || cb < 0x40 || p[0] != 0x4D || p[1] != 0x5A) return 0;       /* MZ */
    lfanew = UpdRd32(p + 0x3C);
    if ((size_t)lfanew > cb || cb - (size_t)lfanew < 24 || lfanew < 0x40) return 0;
    peOff = (size_t)lfanew;
    pe = p + peOff;
    if (pe[0] != 0x50 || pe[1] != 0x45 || pe[2] || pe[3]) return 0;      /* PE\0\0 */
    nSec = (WORD)UpdRd16(pe + 6);
    sizeOpt = (WORD)UpdRd16(pe + 20);
    if (!nSec || cb - peOff < 24 || (size_t)sizeOpt > cb - peOff - 24) return 0;
    magic = (WORD)UpdRd16(pe + 24);
    if (magic == 0x20B) {                              /* PE32+ */
        if (sizeOpt < 136 || UpdRd32(pe + 24 + 108) < 3) return 0;
        ddOff = 112;
    } else if (magic == 0x10B) {                       /* PE32 */
        if (sizeOpt < 120 || UpdRd32(pe + 24 + 92) < 3) return 0;
        ddOff = 96;
    } else return 0;
    secOff = peOff + 24 + (size_t)sizeOpt;
    if ((size_t)nSec > (cb - secOff) / 40) return 0;  /* complete section table */
    dd = pe + 24 + ddOff + 16;                         /* DataDirectory[2] = .rsrc */
    rvaRsrc = UpdRd32(dd);
    if (!rvaRsrc) return 0;
    sec = p + secOff;

    /* resource tree: type RT_VERSION (16) -> first id -> first language */
    rva = rvaRsrc;
    for (lvl = 0; lvl < 3; lvl++) {
        WORD nNamed, nId;
        long mapped = UpdRvaToOff(sec, nSec, rva, cb);
        if (mapped < 0) return 0;
        o = (size_t)mapped;
        if (o > cb || cb - o < 16) return 0;
        nNamed = (WORD)UpdRd16(p + o + 12);
        nId = (WORD)UpdRd16(p + o + 14);
        if (nNamed) return 0;                           /* strict: ids only */
        oPick = 0; havePick = 0;
        for (i = 0; i < nId; i++) {
            size_t oEnt = o + 16 + (i << 3);
            if (oEnt > cb || cb - oEnt < 8) return 0;
            if (lvl == 0 && UpdRd32(p + oEnt) != 16) continue;
            oPick = oEnt;
            havePick = 1;
            break;
        }
        if (!havePick) return 0;
        offEnt = UpdRd32(p + oPick + 4);
        if (lvl < 2) {
            if (!(offEnt & 0x80000000u)) return 0;     /* must be a subdirectory */
            offEnt &= 0x7FFFFFFFu;
        } else if (offEnt & 0x80000000u) return 0;      /* must be a leaf */
        if (offEnt > 0xFFFFFFFFu - rvaRsrc) return 0;  /* resource-relative RVA addition */
        rva = rvaRsrc + offEnt;
    }

    /* leaf: IMAGE_RESOURCE_DATA_ENTRY (OffsetToData, Size) */
    {
        long mapped = UpdRvaToOff(sec, nSec, rva, cb);
        if (mapped < 0) return 0;
        oLeaf = (size_t)mapped;
    }
    if (oLeaf > cb || cb - oLeaf < 8) return 0;
    dataSize = UpdRd32(p + oLeaf + 4);
    {
        long mapped = UpdRvaToOff(sec, nSec, UpdRd32(p + oLeaf), cb);
        if (mapped < 0) return 0;
        oData = (size_t)mapped;
    }
    if (dataSize < 40 || oData > cb || (size_t)dataSize > cb - oData || (oData & 1u)) return 0;

    /* VS_VERSIONINFO: wLength, wValueLength, wType, L"VS_VERSION_INFO", value aligned to 4 */
    v = p + oData;
    wLen = (WORD)UpdRd16(v);
    wValLen = (WORD)UpdRd16(v + 2);
    if (wValLen < 52 || wLen < wValLen || (U32)wLen > dataSize) return 0;
    oSig = -1;
    for (o = 38; o + 4 <= wLen && o <= 56; o += 2) /* tolerate a non-canonical pad */
        if (UpdRd32(v + o) == 0xFEEF04BDu) { oSig = (int)o; break; }
    if (oSig < 0 || oSig + 16 > (int)wLen) return 0; /* demand the full FIXEDFILEINFO */
    *pqVer = ((ULONGLONG)UpdRd32(v + oSig + 8) << 32) | UpdRd32(v + oSig + 12);

    /* The ProductVersion string lives in the StringFileInfo that follows. */
    if (pszText && cchText > 0) {
        const WCHAR* blob = (const WCHAR*)v;           /* v is two-byte aligned above */
        int cchBlob = (int)(wLen >> 1);
        j = 0;
        while (j + 14 <= cchBlob && !UpdWcsEq(blob + j, prodKey, 14)) j++;
        if (j + 14 <= cchBlob) {
            j += 14;
            while (j < cchBlob && !blob[j]) j++;       /* key NUL + 32-bit pad */
            k = 0;
            while (j + k < cchBlob && k < cchText - 1 && blob[j + k]) k++;
            if (k > 0) UpdVerCopy(pszText, blob + j, k + 1);
        }
        if (!pszText[0]) UpdVerText((U32)(*pqVer >> 32), (U32)*pqVer, pszText, cchText);
    }
    return 1;
}
