/* 4TabUpdate.cpp — background self-update (Build 1.58)
   ---------------------------------------------------------------------------------------
   4More's tested update mechanics, ported to 4Tab (built as C++23 like the rest):

   CHECK   The continuous release ZIP for this architecture is fetched from GitHub
           (github.com/.../releases/download/continuous/4Tab-<arch>.zip). The VERSIONINFO
           quad of the EXE member inside is compared against the running EXE's — a stale
           or equal package can never roll a build back.
   STAGE   When strictly newer, the EXE member and every language catalogue in the ZIP
           (4Tab-*.ini) are written to "<name>.tmp", flushed (the EXE is PE-checked too)
           and renamed atomically to "<name>.new". Nothing running is ever touched.
   APPLY   UpdApplyStaged() runs before any window exists at the next start: 4Tab.exe ->
           4Tab.exe.old, staged -> 4Tab.exe (restored if the chain breaks); each INI's
           ".new" replaces the catalogue. A ".new" is only ever complete and validated.

   Everything that touches bytes rather than handles is pure C on buffers — the ZIP walk,
   the raw DEFLATE decoder and the VERSIONINFO walk are free of Win32 calls, so they can
   be exercised verbatim by an off-platform harness against real archives and PEs.

   Network: WinHTTP, fail-fast timeouts (3/5/10 s), a 4 MB body cap, and a 7-day throttle
   (the last successful answer is stamped into the INI; a failed fetch burns no day).
   winhttp.dll is delay-loaded in the .vcxproj, so a start that never checks does not
   even map it.
   --------------------------------------------------------------------------------------- */
#include "4Tab.h"
#include "4TabUpdate.h"
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")
/* (no COM is used in this module; 4Tab.cpp links ole32 for the binary) */

/* ---- this build's identity inside the release ZIP (names from build.yml) ---- */
#if defined(_M_ARM64) || defined(_M_ARM64EC) || defined(__aarch64__)
#define UPD_ARCH        L"ARM64"
#define UPD_MEMBER      "4TabA64.exe"
#define UPD_MACHINE     0xAA64
#elif defined(_M_X64) || defined(__x86_64__)
#define UPD_ARCH        L"x64"
#define UPD_MEMBER      "4Tab64.exe"
#define UPD_MACHINE     0x8664
#else
#define UPD_ARCH        L"x86"
#define UPD_MEMBER      "4Tab32.exe"
#define UPD_MACHINE     0x14C
#endif

#define UPD_HOST        L"github.com"
#define UPD_ZIPPATH     L"/javiergutierrezchamorro/4Tab/releases/download/continuous/4Tab-" UPD_ARCH L".zip"
#define UPD_UA          L"4Tab"
#define UPD_TIMEOUT_MS  10000                        /* connect/send/receive; fail fast when offline */
#define UPD_CAP         (4u * 1024u * 1024u)         /* whole-ZIP cap: release zips are ~100 KB */
#define UPD_THROTTLE    (7LL * 86400LL)              /* one real fetch per week at most */

/* ============================================================================================
   Portable core: 32-bit readers, raw DEFLATE (RFC 1951), the ZIP central directory
   (PK\5\6 / PK\1\2 / PK\3\4) and the VERSIONINFO walk. No Win32 here.
   ============================================================================================ */
typedef unsigned int   U32;    /* the portable core's 32-bit type; windows.h owns BYTE/WORD/DWORD */

static U32 UpdRd16(const BYTE* p) { return (U32)p[0] | ((U32)p[1] << 8); }
static U32 UpdRd32(const BYTE* p) { return (U32)p[0] | ((U32)p[1] << 8) | ((U32)p[2] << 16) | ((U32)p[3] << 24); }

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

static int UpdIsIniMember(const char* n)                /* "4Tab-xx.ini", never "4Tab.ini" */
{
    int len = 0;
    while (n[len]) len++;
    return len > 10 && UpdPrefixEq(n, "4Tab-") && UpdNameEq(n + len - 4, ".ini");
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
        if (code - count < first) return h->symbol[index + (code - first)];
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
    if (s->inpos + 4 > s->inlen) return -2;
    len = (unsigned)s->in[s->inpos] | ((unsigned)s->in[s->inpos + 1] << 8);
    if (len != (~UpdRd16(s->in + s->inpos + 2) & 0xFFFFu)) return -3;
    s->inpos += 4;
    if (s->inpos + len > s->inlen) return -2;
    if (len > s->outlen - s->outpos) return -5;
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
    for (; symbol < 288; symbol++) lengths[symbol] = 5;
    InfConstruct(&lit, lengths, 288);
    for (symbol = 0; symbol < 30; symbol++) lengths[symbol] = 5;
    InfConstruct(&dist, lengths, 30);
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
            int len = 0, rep;
            if (symbol == 16) {
                if (index == 0) return -5;
                len = lengths[index - 1];
                rep = 3 + InfBits(s, 2);
            } else if (symbol == 17) rep = 3 + InfBits(s, 3);
            else rep = 11 + InfBits(s, 7);
            if (rep < 0) return rep;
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
    return s.outpos == dstlen ? 0 : -6;
}

/* ---- ZIP central-directory walk ---- */
typedef struct { char name[64]; U32 method, csize, usize, lho; } ZipEnt;
typedef struct { const BYTE* p; size_t cb; U32 n, i, left; const BYTE* cd; } ZipWalk;

/* locate the end-of-central-directory record (comments can be up to 64 KB) */
static int ZipOpen(ZipWalk* z, const BYTE* p, size_t cb)
{
    long e, floor;
    U32 n, cdOff, cdSize;
    if (cb < 22) return 0;
    floor = cb > 66000 ? (long)(cb - 66000) : 0;
    for (e = (long)cb - 22; e >= floor; e--)
        if (p[e] == 0x50 && p[e + 1] == 0x4B && p[e + 2] == 0x05 && p[e + 3] == 0x06) break;
    if (e < floor) return 0;
    n = UpdRd16(p + e + 10);                            /* total entries */
    if (!n || UpdRd16(p + e + 8) != n || UpdRd16(p + e + 6)) return 0;   /* no multi-disk */
    cdOff = UpdRd32(p + e + 16);
    cdSize = UpdRd32(p + e + 12);
    if ((size_t)cdOff + cdSize > cb) return 0;
    z->p = p; z->cb = cb; z->n = n; z->i = 0; z->left = cdSize; z->cd = p + cdOff;
    return 1;
}

/* next central-directory entry; 0 when the walk is done (or the directory is malformed) */
static int ZipNext(ZipWalk* z, ZipEnt* ent)
{
    const BYTE* c;
    unsigned nlen, elen, clen;
    if (z->i >= z->n || z->left < 46) return 0;
    c = z->cd;
    if (!(c[0] == 0x50 && c[1] == 0x4B && c[2] == 0x01 && c[3] == 0x02)) return 0;
    nlen = UpdRd16(c + 28); elen = UpdRd16(c + 30); clen = UpdRd16(c + 32);
    if (46u + nlen + elen + clen > z->left) return 0;
    if (nlen >= sizeof(ent->name)) return 0;
    memcpy(ent->name, c + 46, nlen);
    ent->name[nlen] = 0;
    ent->method = UpdRd16(c + 10);
    ent->csize  = UpdRd32(c + 20);
    ent->usize  = UpdRd32(c + 24);
    ent->lho    = UpdRd32(c + 42);
    z->cd += 46 + nlen + elen + clen;
    z->left -= 46 + nlen + elen + clen;
    z->i++;
    return 1;
}

/* extract one member into a malloc'ed buffer; returns the byte count or 0 */
static U32 ZipExtract(const ZipWalk* z, const ZipEnt* ent, BYTE** out)
{
    const BYTE* c = z->p + ent->lho;
    const BYTE* data;
    unsigned nlen, elen;
    BYTE* buf;
    *out = NULL;
    if ((size_t)ent->lho + 30 > z->cb) return 0;
    if (!(c[0] == 0x50 && c[1] == 0x4B && c[2] == 0x03 && c[3] == 0x04)) return 0;
    nlen = UpdRd16(c + 26); elen = UpdRd16(c + 28);
    if ((size_t)ent->lho + 30u + nlen + elen > z->cb) return 0;
    data = c + 30 + nlen + elen;
    if ((size_t)ent->csize > z->cb - (size_t)(data - z->p)) return 0;
    if (ent->usize > UPD_CAP * 16u) return 0;           /* a release EXE/INI is ~100 KB: refuse absurd sizes */
    buf = (BYTE*)malloc(ent->usize ? ent->usize : 1);
    if (!buf) return 0;
    if (ent->method == 0) {                             /* stored */
        if (ent->csize != ent->usize) { free(buf); return 0; }
        memcpy(buf, data, ent->usize);
    } else if (ent->method == 8) {                      /* deflate */
        if (ZipInflate(data, ent->csize, buf, ent->usize)) { free(buf); return 0; }
    } else { free(buf); return 0; }
    *out = buf;
    return ent->usize;
}

/* ---- VERSIONINFO straight from the PE (file layout, not the resource table) ---- */

/* RVA -> file offset through the section table (raw bytes only); -1 = unmapped */
static long UpdRvaToOff(const BYTE* pSec, WORD nSec, U32 rva)
{
    WORD i;
    for (i = 0; i < nSec; i++) {
        const BYTE* s = pSec + (size_t)i * 40;
        U32 va = UpdRd32(s + 12), rsz = UpdRd32(s + 16);
        if (rsz && rva >= va && rva - va < rsz) return (long)(rva - va + UpdRd32(s + 20));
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
    U32 lfanew, rvaRsrc, rva, offEnt;
    const BYTE *pe, *dd, *sec, *v;
    WORD nSec, sizeOpt, magic, wLen, wValLen;
    size_t offDD;
    long o, oPick, oLeaf, oData, oSig;
    int lvl, i;
    *pqVer = 0;
    if (pszText && cchText > 0) pszText[0] = 0;
    if (!p || cb < 0x40 || p[0] != 0x4D || p[1] != 0x5A) return 0;       /* MZ */
    lfanew = UpdRd32(p + 0x3C);
    if (lfanew < 0x40 || (size_t)lfanew + 24 > cb) return 0;
    pe = p + lfanew;
    if (pe[0] != 0x50 || pe[1] != 0x45 || pe[2] || pe[3]) return 0;      /* PE\0\0 */
    nSec = (WORD)UpdRd16(pe + 6);
    sizeOpt = (WORD)UpdRd16(pe + 20);
    if (!nSec || sizeOpt < 70 || (size_t)(pe - p) + 24 + sizeOpt + (size_t)nSec * 40 > cb) return 0;
    magic = (WORD)UpdRd16(pe + 24);
    offDD = magic == 0x20B ? 112 : 96;                  /* DataDirectory: PE32+ vs PE32 */
    dd = pe + 24 + offDD + 16;                          /* entry [2] = .rsrc */
    if ((size_t)(dd - p) + 8 > cb) return 0;
    rvaRsrc = UpdRd32(dd);
    if (!rvaRsrc) return 0;
    sec = pe + 24 + sizeOpt;

    /* resource tree: type RT_VERSION (16) -> first id -> first language */
    rva = rvaRsrc;
    for (lvl = 0; lvl < 3; lvl++) {
        WORD nNamed, nId;
        o = UpdRvaToOff(sec, nSec, rva);
        if (o < 0 || (size_t)o + 16 > cb) return 0;
        nNamed = (WORD)UpdRd16(p + o + 12);
        nId = (WORD)UpdRd16(p + o + 14);
        if (nNamed) return 0;                           /* strict: ids only */
        oPick = -1;
        for (i = 0; i < (int)nId; i++) {
            long oEnt = o + 16 + (long)i * 8;
            if ((size_t)oEnt + 8 > cb) return 0;
            if (lvl == 0 && UpdRd32(p + oEnt) != 16) continue;
            oPick = oEnt;
            break;
        }
        if (oPick < 0) return 0;
        offEnt = UpdRd32(p + oPick + 4);
        if (lvl < 2) {
            if (!(offEnt & 0x80000000u)) return 0;      /* must be a subdirectory */
            rva = rvaRsrc + (offEnt & 0x7FFFFFFFu);
        } else {
            if (offEnt & 0x80000000u) return 0;         /* must be a leaf */
            rva = rvaRsrc + offEnt;
        }
    }

    /* leaf: IMAGE_RESOURCE_DATA_ENTRY (OffsetToData, Size) */
    oLeaf = UpdRvaToOff(sec, nSec, rva);
    if (oLeaf < 0 || (size_t)oLeaf + 8 > cb) return 0;
    oData = UpdRvaToOff(sec, nSec, UpdRd32(p + oLeaf));
    if (oData < 0 || UpdRd32(p + oLeaf + 4) < 40 || (size_t)oData + UpdRd32(p + oLeaf + 4) > cb) return 0;

    /* VS_VERSIONINFO: wLength, wValueLength, wType, L"VS_VERSION_INFO", value aligned to 4 */
    v = p + oData;
    wLen = (WORD)UpdRd16(v);
    wValLen = (WORD)UpdRd16(v + 2);
    if (wValLen < 52 || wLen < wValLen || (U32)wLen > UpdRd32(p + oLeaf + 4)) return 0;
    oSig = -1;
    for (o = 38; o + 4 <= wLen && o <= 56; o += 2)      /* tolerate a non-canonical pad */
        if (UpdRd32(v + o) == 0xFEEF04BDu) { oSig = o; break; }
    if (oSig < 0 || oSig + 16 > (long)wLen) return 0;   /* demand the full FIXEDFILEINFO */
    *pqVer = ((ULONGLONG)UpdRd32(v + oSig + 8) << 32) | UpdRd32(v + oSig + 12);

    /* the ProductVersion string lives in the StringFileInfo that follows */
    if (pszText && cchText > 0) {
        const WCHAR* blob = (const WCHAR*)v;
        int cchBlob = (int)(wLen / 2), j = 0, k;
        while (j + 14 < cchBlob && !UpdWcsEq(blob + j, prodKey, 14)) j++;
        if (j + 14 < cchBlob) {
            j += 14;
            while (j < cchBlob && !blob[j]) j++;        /* key NUL + 32-bit pad */
            k = 0;
            while (j + k < cchBlob && k < cchText - 1 && blob[j + k]) k++;
            if (k > 0) UpdVerCopy(pszText, blob + j, k + 1);
        }
        if (!pszText[0]) UpdVerText((U32)(*pqVer >> 32), (U32)*pqVer, pszText, cchText);
    }
    return 1;
}

/* ============================================================================================
   Win32 plumbing: state, paths, WinHTTP fetch, staging and the startup swap.
   ============================================================================================ */
struct UpdState {
    HWND  hNotify;
    int   bRunning;
    int   bSwapped;
    WCHAR szExe[MAX_PATH], szDir[MAX_PATH], szTmp[MAX_PATH], szNew[MAX_PATH], szOld[MAX_PATH];
};
static struct UpdState s_upd;

WCHAR g_szUpdResult[512] = L"";
WCHAR g_szUpdVer[32] = L"";

void UpdSetNotifyWindow(HWND hWnd) { s_upd.hNotify = hWnd; }
int  UpdSwappedThisStart(void) { return s_upd.bSwapped; }

static long UpdNow(void)
{
    FILETIME ft;
    ULARGE_INTEGER u;
    GetSystemTimeAsFileTime(&ft);
    u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    return (long)(u.QuadPart / 10000000ULL - 11644473600ULL);
}

/* the five paths, resolved once; wnsprintfW everywhere: lstrcatW would happily run past the
   end for a module path near MAX_PATH */
static int UpdInitPaths(void)
{
    WCHAR szExe[MAX_PATH];
    WCHAR* slash;
    int cch;
    if (s_upd.szExe[0]) return 1;
    if (!GetModuleFileNameW(NULL, szExe, MAX_PATH) || !szExe[0]) return 0;
    lstrcpynW(s_upd.szExe, szExe, MAX_PATH);
    lstrcpynW(s_upd.szDir, szExe, MAX_PATH);
    slash = wcsrchr(s_upd.szDir, L'\\');
    if (!slash) return 0;
    *slash = 0;
    cch = lstrlenW(s_upd.szDir);
    if (cch <= 0 || cch > MAX_PATH - 20) return 0;      /* room for "\4Tab.exe.new" et al */
    wnsprintfW(s_upd.szTmp, MAX_PATH, L"%s\\4Tab.exe.tmp", s_upd.szDir);
    wnsprintfW(s_upd.szNew, MAX_PATH, L"%s\\4Tab.exe.new", s_upd.szDir);
    wnsprintfW(s_upd.szOld, MAX_PATH, L"%s\\4Tab.exe.old", s_upd.szDir);
    return s_upd.szTmp[0] && s_upd.szNew[0] && s_upd.szOld[0];
}

/* this module's INI round trip goes through the same catalogue as the rest of the app */
static LPCWSTR UpdIniPath(void)
{
    static WCHAR szIni[MAX_PATH];
    if (!szIni[0]) {
        if (!UpdInitPaths()) return NULL;
        wnsprintfW(szIni, MAX_PATH, L"%s\\%s", s_upd.szDir, INI_NAME);
    }
    return szIni;
}

/* an applied update replaced the EXE on disk, but the running process is still the old image:
   start the new one (the caller releases the single-instance mutex it still holds; the child
   waits for it) */
int UpdRelaunch(LPCWSTR args)
{
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    WCHAR cmd[MAX_PATH + 32];
    if (!UpdInitPaths()) return 0;
    wnsprintfW(cmd, ARRAYSIZE(cmd), L"\"%s\" %s", s_upd.szExe, args);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessW(s_upd.szExe, cmd, NULL, NULL, FALSE, 0, NULL, s_upd.szDir, &si, &pi)) return 0;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

/* one GET of the release ZIP for this arch only (~100 KB). FALSE = offline / 404 / etc.
   Resolve fails fast (3 s); the body is the only payload — no API JSON round-trip. */
static BOOL UpdFetch(BYTE** ppBody, DWORD* pcbBody)
{
    DWORD status = 0, used = 0, cap = 256 * 1024;      /* release zips land well under this */
    BYTE* body = NULL;
    HINTERNET hSess, hConn, hReq = NULL;
    *ppBody = NULL; *pcbBody = 0;
    hSess = WinHttpOpen(UPD_UA, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) return FALSE;
    /* resolve 3s / connect 5s / send+recv 10s: offline machines return in a few seconds */
    WinHttpSetTimeouts(hSess, 3000, 5000, UPD_TIMEOUT_MS, UPD_TIMEOUT_MS);
    hConn = WinHttpConnect(hSess, UPD_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConn) hReq = WinHttpOpenRequest(hConn, L"GET", UPD_ZIPPATH, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hReq || !WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hReq, NULL))
        goto fail;
    {
        DWORD len = sizeof(status);
        if (!WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &len, NULL) || status != 200)
            goto fail;                                  /* one number; the body is never parsed as text */
    }
    body = (BYTE*)malloc(cap);
    if (!body) goto fail;
    for (;;) {
        DWORD avail, got;
        if (used == cap) {
            BYTE* bigger;
            if (cap >= UPD_CAP) break;
            bigger = (BYTE*)realloc(body, cap < UPD_CAP / 2 ? cap * 2 : UPD_CAP);
            if (!bigger) break;
            body = bigger;
            cap = cap < UPD_CAP / 2 ? cap * 2 : UPD_CAP;
        }
        if (!WinHttpQueryDataAvailable(hReq, &avail) || !avail) break;
        if (avail > cap - used) avail = cap - used;
        if (!WinHttpReadData(hReq, body + used, avail, &got) || !got) break;
        used += got;
    }
    if (!used) goto fail;
    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    *ppBody = body;
    *pcbBody = used;
    return TRUE;
fail:
    if (body) free(body);
    if (hReq) WinHttpCloseHandle(hReq);
    if (hConn) WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return FALSE;
}

/* version quad of the running EXE, read from disk (whole-file read, capped) */
static int UpdVerFile(LPCWSTR path, ULONGLONG* pqVer)
{
    HANDLE h;
    LARGE_INTEGER li;
    int ok = 0;
    *pqVer = 0;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetFileSizeEx(h, &li) && li.QuadPart > 0 && li.QuadPart <= (256LL << 20)) {
        BYTE* p = (BYTE*)malloc((size_t)li.QuadPart);
        if (p) {
            DWORD got = 0;
            if (ReadFile(h, p, (DWORD)li.QuadPart, &got, NULL) && got == (DWORD)li.QuadPart)
                ok = UpdVerFromMem(p, got, pqVer, NULL, 0);
            free(p);
        }
    }
    CloseHandle(h);
    return ok;
}

/* PE sanity of a file on disk: MZ, PE\0\0 at e_lfanew, machine == this build. Reading from
   the file (not the buffer) validates exactly what the disk will hand the next start. */
static int UpdPeMachineOk(LPCWSTR path)
{
    HANDLE h;
    BYTE mz[2], off[4], pe[6];
    DWORD got = 0;
    LARGE_INTEGER li;
    int ok = 0;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, mz, 2, &got, NULL) && got == 2 && mz[0] == 0x4D && mz[1] == 0x5A) {
        li.QuadPart = 0x3C;
        if (SetFilePointerEx(h, li, NULL, FILE_BEGIN) && ReadFile(h, off, 4, &got, NULL) && got == 4) {
            DWORD e_lfanew = UpdRd32(off);
            if (e_lfanew >= 0x40 && e_lfanew < 0x1000) {
                li.QuadPart = e_lfanew;
                if (SetFilePointerEx(h, li, NULL, FILE_BEGIN) && ReadFile(h, pe, 6, &got, NULL) && got == 6 &&
                    pe[0] == 0x50 && pe[1] == 0x45 && !pe[2] && !pe[3])
                    ok = (int)UpdRd16(pe + 4) == UPD_MACHINE;
            }
        }
    }
    CloseHandle(h);
    return ok;
}

/* write bytes to "<dst-minus-.new>.tmp", flush them to disk, (optionally PE-check the tmp)
   and rename atomically to dst; 1 = staged. A failure at any point leaves at worst a .tmp —
   the same name UpdApplyStaged sweeps, so an aborted run never leaves debris. */
static int UpdStageBytes(const BYTE* p, DWORD cb, LPCWSTR dstNew, int bVerifyPe)
{
    HANDLE h;
    WCHAR tmp[MAX_PATH];
    DWORD wrote = 0;
    int ok, n = lstrlenW(dstNew);
    if (n < 5 || !UpdNameEqW(dstNew + n - 4, L".new")) return 0;    /* contract: a .new target */
    lstrcpynW(tmp, dstNew, MAX_PATH);
    lstrcpynW(tmp + n - 4, L".tmp", 5);
    h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(h, p, cb, &wrote, NULL) && wrote == cb;
    ok = ok && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok && bVerifyPe) ok = UpdPeMachineOk(tmp);
    if (!ok) { DeleteFileW(tmp); return 0; }
    if (!MoveFileExW(tmp, dstNew, MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmp); return 0; }
    return 1;
}

/* the worker: one fetch, one verdict, one staging pass; posts WM_APP_UPDATEDONE once */
static DWORD WINAPI UpdThreadProc(LPVOID pv)
{
    int bManual = (int)(INT_PTR)pv != 0;
    int answered = 0;
    BYTE *pZip = NULL, *pExe = NULL;
    DWORD cbZip = 0, cbExe = 0;
    ULONGLONG qLoc = 0, qRem = 0;
    int haveLoc, haveMember = 0, exeOk = 0;
    WCHAR szVer[32] = L"";

    lstrcpynW(g_szUpdResult, L"Update check failed (offline or server error).", 512);
    g_szUpdVer[0] = 0;
    haveLoc = UpdInitPaths() && UpdVerFile(s_upd.szExe, &qLoc);

    if (UpdFetch(&pZip, &cbZip)) {
        ZipWalk z;
        ZipEnt ent;
        answered = 1;
        /* pass 1: find this architecture's EXE member and read its version */
        if (ZipOpen(&z, pZip, cbZip)) {
            while (ZipNext(&z, &ent)) {
                if (UpdNameEq(ent.name, UPD_MEMBER)) {
                    haveMember = 1;
                    cbExe = ZipExtract(&z, &ent, &pExe);
                    break;
                }
            }
        }
        if (pExe) exeOk = UpdVerFromMem(pExe, cbExe, &qRem, szVer, 32);

        if (!haveMember) lstrcpynW(g_szUpdResult, L"The update package does not include this architecture.", 512);
        else if (!exeOk) lstrcpynW(g_szUpdResult, L"Could not read the update's version.", 512);
        else if (!haveLoc) lstrcpynW(g_szUpdResult, L"Could not read the running version.", 512);
        else if (qRem <= qLoc) lstrcpynW(g_szUpdResult, L"Your 4Tab is up to date.", 512);
        else if (!UpdStageBytes(pExe, cbExe, s_upd.szNew, 1))
            lstrcpynW(g_szUpdResult, L"Could not stage the update (read-only directory?).", 512);
        else {
            /* pass 2: the language catalogues ship with the EXE — stage them alongside */
            if (ZipOpen(&z, pZip, cbZip)) {
                while (ZipNext(&z, &ent)) {
                    if (UpdIsIniMember(ent.name)) {
                        BYTE* pIni = NULL;
                        DWORD cbIni = ZipExtract(&z, &ent, &pIni);
                        if (pIni) {
                            WCHAR dst[MAX_PATH], nm[MAX_PATH];
                            UpdAtoW(nm, ent.name, MAX_PATH);
                            wnsprintfW(dst, MAX_PATH, L"%s\\%s.new", s_upd.szDir, nm);
                            UpdStageBytes(pIni, cbIni, dst, 0);
                            free(pIni);
                        }
                    }
                }
            }
            lstrcpynW(g_szUpdResult, L"New version %s downloaded. It is applied the next time 4Tab starts.", 512);
            lstrcpynW(g_szUpdVer, szVer, 32);
        }
        free(pExe);
        free(pZip);
    }

    /* Hand the verdict to the UI thread. If the notify window is gone (or PostMessage fails),
       clear bRunning here — otherwise a dead handoff leaves UpdateCheck permanently stuck. */
    if (!s_upd.hNotify ||
        !PostMessageW(s_upd.hNotify, WM_APP_UPDATEDONE, (WPARAM)(bManual ? 2 : 1), (LPARAM)(answered ? 1 : 0)))
        s_upd.bRunning = 0;
    return 0;
}

/* ---- public surface (see 4TabUpdate.h) ---- */

int UpdStart(int bManual)
{
    HANDLE h;
    if (s_upd.bRunning || !UpdInitPaths()) return 0;
    s_upd.bRunning = 1;
    h = CreateThread(NULL, 0, UpdThreadProc, (LPVOID)(INT_PTR)(bManual ? 1 : 0), 0, NULL);
    if (!h) { s_upd.bRunning = 0; return 0; }
    CloseHandle(h);
    return 1;
}

int UpdAutoDue(void)
{
    LPCWSTR ini = UpdIniPath();
    long last;
    if (!ini) return 0;
    if (!GetPrivateProfileIntW(L"Settings", L"UpdateCheck", 1, ini)) return 0;
    last = (long)GetPrivateProfileIntW(L"Settings", L"LastUpdateCheck", 0, ini);
    return last <= 0 || UpdNow() - last >= UPD_THROTTLE;
}

long UpdLastCheckTime(void)
{
    LPCWSTR ini = UpdIniPath();
    return ini ? (long)GetPrivateProfileIntW(L"Settings", L"LastUpdateCheck", 0, ini) : 0;
}

/* UI thread: one worker at a time; a real server answer burns the throttle day */
void UpdNoteCheckDone(int bServerAnswered)
{
    LPCWSTR ini;
    WCHAR b[16];
    s_upd.bRunning = 0;
    if (!bServerAnswered) return;
    ini = UpdIniPath();
    if (!ini) return;
    wnsprintfW(b, 16, L"%ld", UpdNow());
    WritePrivateProfileStringW(L"Settings", L"LastUpdateCheck", b, ini);
}

/* promote a staged ".new" — called BEFORE any window exists. The staged files are
   re-validated from disk: they could have sat there for days; a corrupt ".new" is
   dropped, never applied. */
void UpdApplyStaged(void)
{
    WIN32_FIND_DATAW fd;
    HANDLE h;
    WCHAR pat[MAX_PATH];
    if (!UpdInitPaths()) return;
    if (GetFileAttributesW(s_upd.szNew) != INVALID_FILE_ATTRIBUTES) {
        if (!UpdPeMachineOk(s_upd.szNew)) {
            DeleteFileW(s_upd.szNew);                   /* corrupt while parked: drop it */
        } else {
            DeleteFileW(s_upd.szOld);                   /* retire the previous update's leftover */
            if (!MoveFileExW(s_upd.szExe, s_upd.szOld, 0))
                return;                                 /* AV holding the running EXE: keep both */
            if (!MoveFileExW(s_upd.szNew, s_upd.szExe, 0)) {
                MoveFileExW(s_upd.szOld, s_upd.szExe, 0);   /* restore; this start keeps the old build */
                return;
            }
            s_upd.bSwapped = 1;
        }
    }
    DeleteFileW(s_upd.szTmp);
    /* sweep the catalogues: every staged .new replaces its file, aborted .tmp files go away */
    wnsprintfW(pat, MAX_PATH, L"%s\\4Tab-*.ini.new", s_upd.szDir);
    h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            WCHAR dst[MAX_PATH], src[MAX_PATH];
            wnsprintfW(src, MAX_PATH, L"%s\\%s", s_upd.szDir, fd.cFileName);
            lstrcpynW(dst, src, MAX_PATH);
            dst[lstrlenW(src) - 4] = 0;                 /* strip ".new" */
            MoveFileExW(src, dst, MOVEFILE_REPLACE_EXISTING);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    wnsprintfW(pat, MAX_PATH, L"%s\\4Tab-*.ini.tmp", s_upd.szDir);
    h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            WCHAR src[MAX_PATH];
            wnsprintfW(src, MAX_PATH, L"%s\\%s", s_upd.szDir, fd.cFileName);
            DeleteFileW(src);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
}
