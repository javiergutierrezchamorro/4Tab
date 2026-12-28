/* 4TabUpdate.cpp — background self-update (Build 1.58)
   ---------------------------------------------------------------------------------------
   4More's tested update mechanics, ported to 4Tab (built as C++23 like the rest):

   CHECK   The CI release ZIP for this architecture is fetched from GitHub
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
#define UPD_CAP         (4u * 1024u * 1024u)         /* whole-ZIP cap: the three-architecture ZIP is ~600 KB */
#define UPD_EXE_CAP     (32u * 1024u * 1024u)        /* bounded executable member */
#define UPD_INI_CAP     (256u * 1024u)               /* catalogues are tiny; cap ZIP bombs early */
#define UPD_THROTTLE    (7LL * 86400LL)              /* one real fetch per week at most */

#include "4TabZip.h"

/* ============================================================================================
   Win32 plumbing: state, paths, WinHTTP fetch, staging and the startup swap.
   ============================================================================================ */
struct UpdState {
    HWND  hNotify;                 /* read/written atomically across UI and worker threads */
    volatile LONG bRunning;       /* one worker at a time; shared with the UI thread */
    int   bSwapped;
    WCHAR szExe[MAX_PATH], szDir[MAX_PATH], szTmp[MAX_PATH], szNew[MAX_PATH], szOld[MAX_PATH];
};
static struct UpdState s_upd;

WCHAR g_szUpdResult[512] = L"";
WCHAR g_szUpdVer[32] = L"";

void UpdSetNotifyWindow(HWND hWnd)
{
    InterlockedExchangePointer((PVOID volatile*)&s_upd.hNotify, (PVOID)hWnd);
}
int UpdSwappedThisStart(void)
{
    return s_upd.bSwapped;
}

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
    HINTERNET hSess, hConn = NULL, hReq = NULL;
    *ppBody = NULL; *pcbBody = 0;
    hSess = WinHttpOpen(UPD_UA, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) return FALSE;
    /* resolve 3s / connect 5s / send+recv 10s: offline machines return in a few seconds */
    WinHttpSetTimeouts(hSess, 3000, 5000, UPD_TIMEOUT_MS, UPD_TIMEOUT_MS);
    /* Keep GitHub's HTTPS asset redirects, but explicitly forbid an HTTPS→HTTP downgrade.
       WinHTTP currently defaults to this policy; set it here so a future default change or
       per-session policy cannot silently weaken the updater's transport. */
    {
        DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
        if (!WinHttpSetOption(hSess, WINHTTP_OPTION_REDIRECT_POLICY,
                              &redirectPolicy, sizeof(redirectPolicy))) goto fail;
    }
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
        if (!WinHttpQueryDataAvailable(hReq, &avail)) goto fail;
        if (!avail) break;                              /* clean end of response body */
        if (used == cap) {
            BYTE* bigger;
            DWORD next;
            if (cap >= UPD_CAP) goto fail;              /* refuse a response beyond the hard cap */
            next = cap < UPD_CAP / 2 ? cap << 1 : UPD_CAP;
            bigger = (BYTE*)realloc(body, next);
            if (!bigger) goto fail;
            body = bigger;
            cap = next;
        }
        if (avail > cap - used) avail = cap - used;
        if (!WinHttpReadData(hReq, body + used, avail, &got) || !got) goto fail;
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
    if (n < 5 || n >= (int)ARRAYSIZE(tmp) || !UpdNameEqW(dstNew + n - 4, L".new"))
        return 0;                                        /* contract: a bounded .new target */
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
        /* pass 1: validate the entire central directory before trusting any member. */
        if (ZipOpen(&z, pZip, cbZip)) {
            ZipEnt selected;
            int duplicateExe = 0;
            while (ZipNext(&z, &ent)) {
                if (UpdNameEq(ent.name, UPD_MEMBER)) {
                    if (haveMember) duplicateExe = 1;
                    else { selected = ent; haveMember = 1; }
                }
            }
            if (!ZipWalkComplete(&z) || duplicateExe) haveMember = 0;
            else if (haveMember) cbExe = ZipExtract(&z, &selected, &pExe);
        }
        if (pExe) exeOk = UpdVerFromMem(pExe, cbExe, &qRem, szVer, 32);

        if (!haveMember || !pExe) lstrcpynW(g_szUpdResult, L"The update package is malformed or does not include this architecture.", 512);
        else if (!exeOk) lstrcpynW(g_szUpdResult, L"Could not read the update's version.", 512);
        else if (!haveLoc) lstrcpynW(g_szUpdResult, L"Could not read the running version.", 512);
        else if (qRem <= qLoc) lstrcpynW(g_szUpdResult, L"Your 4Tab is up to date.", 512);
        else if (!UpdStageBytes(pExe, cbExe, s_upd.szNew, 1))
            lstrcpynW(g_szUpdResult, L"Could not stage the update (read-only directory?).", 512);
        else {
            /* Collect and validate all catalogues before staging any of them. A corrupt or
               duplicate late member must not leave the new EXE paired with a partial locale set. */
            struct IniMember { char name[64]; BYTE* data; DWORD cb; } ini[64] = {};
            int iniCount = 0, iniOk = 1, stagedCount = 0, i;
            if (ZipOpen(&z, pZip, cbZip)) {
                while (ZipNext(&z, &ent)) {
                    if (UpdIsIniMember(ent.name)) {
                        int j;
                        BYTE* pIni = NULL;
                        DWORD cbIni;
                        for (j = 0; j < iniCount; j++)
                            if (UpdNameEq(ini[j].name, ent.name)) break;
                        if (j != iniCount || iniCount >= (int)ARRAYSIZE(ini)) { iniOk = 0; break; }
                        cbIni = ZipExtract(&z, &ent, &pIni);
                        if (!pIni || !cbIni) { if (pIni) free(pIni); iniOk = 0; break; }
                        lstrcpynA(ini[iniCount].name, ent.name, ARRAYSIZE(ini[iniCount].name));
                        ini[iniCount].data = pIni;
                        ini[iniCount].cb = cbIni;
                        iniCount++;
                    }
                }
                if (!ZipWalkComplete(&z)) iniOk = 0;
            } else iniOk = 0;
            if (!iniCount) iniOk = 0;                 /* a release must ship its UI catalogues */

            for (i = 0; iniOk && i < iniCount; i++) {
                WCHAR dst[MAX_PATH], nm[MAX_PATH];
                UpdAtoW(nm, ini[i].name, MAX_PATH);
                wnsprintfW(dst, MAX_PATH, L"%s\\%s.new", s_upd.szDir, nm);
                if (!UpdStageBytes(ini[i].data, ini[i].cb, dst, 0)) iniOk = 0;
                else stagedCount++;
            }
            if (!iniOk) {
                /* Roll back only the staged names from this package, then discard its EXE. */
                for (i = 0; i < stagedCount; i++) {
                    WCHAR dst[MAX_PATH], nm[MAX_PATH];
                    UpdAtoW(nm, ini[i].name, MAX_PATH);
                    wnsprintfW(dst, MAX_PATH, L"%s\\%s.new", s_upd.szDir, nm);
                    DeleteFileW(dst);
                }
                DeleteFileW(s_upd.szNew);
                lstrcpynW(g_szUpdResult, L"The update's language catalogues are missing, duplicated or invalid.", 512);
            } else {
                wnsprintfW(g_szUpdResult, ARRAYSIZE(g_szUpdResult),
                           L"New version %s downloaded. It is applied the next time 4Tab starts.", szVer);
                lstrcpynW(g_szUpdVer, szVer, 32);
            }
            for (i = 0; i < iniCount; i++) free(ini[i].data);
        }
        free(pExe);
        free(pZip);
    }

    /* Hand the verdict to the UI thread. If the notify window is gone (or PostMessage fails),
       clear bRunning here — otherwise a dead handoff leaves UpdateCheck permanently stuck. */
    {
        HWND hNotify = (HWND)InterlockedCompareExchangePointer((PVOID volatile*)&s_upd.hNotify, NULL, NULL);
        if (!hNotify || !PostMessageW(hNotify, WM_APP_UPDATEDONE,
                (WPARAM)(bManual ? 2 : 1), (LPARAM)(answered ? 1 : 0)))
            InterlockedExchange(&s_upd.bRunning, 0);
    }
    return 0;
}

/* ---- public surface (see 4TabUpdate.h) ---- */

int UpdStart(int bManual)
{
    HANDLE h;
    if (!UpdInitPaths()) return 0;
    if (InterlockedCompareExchange(&s_upd.bRunning, 1, 0) != 0) return 0;
    h = CreateThread(NULL, 0, UpdThreadProc, (LPVOID)(INT_PTR)(bManual ? 1 : 0), 0, NULL);
    if (!h) { InterlockedExchange(&s_upd.bRunning, 0); return 0; }
    CloseHandle(h);
    return 1;
}

static int s_updLastValid;                        /* in-memory mirror of the INI stamp: the
                                                     settings dialog reads it on every open and
                                                     the updater's UI-thread write refreshes it */
static long s_updLastCache;

int UpdAutoDue(void)
{
    LPCWSTR ini = UpdIniPath();
    long last;
    if (!ini) return 0;
    if (!GetPrivateProfileIntW(L"Settings", L"UpdateCheck", 1, ini)) return 0;
    last = UpdLastCheckTime();
    return last <= 0 || last > UpdNow() || UpdNow() - last >= UPD_THROTTLE;   /* a stamp from the future (clock was wrong) is stale */
}

long UpdLastCheckTime(void)
{
    LPCWSTR ini = UpdIniPath();
    /* First reader pays the INI open-read-parse; every later one (each settings open) takes the
       mirror. All readers and the writer below are the UI thread — no locking needed. The INI
       stays authoritative: a restart re-reads it, and an external edit of the stamp mid-session
       only delays the "Last check:" label, never the throttle decision itself. */
    if (!s_updLastValid) {
        s_updLastCache = ini ? (long)GetPrivateProfileIntW(L"Settings", L"LastUpdateCheck", 0, ini) : 0;
        s_updLastValid = 1;
    }
    return s_updLastCache;
}

/* UI thread: one worker at a time; a real server answer burns the throttle day */
void UpdNoteCheckDone(int bServerAnswered)
{
    LPCWSTR ini;
    WCHAR b[16];
    long now;
    InterlockedExchange(&s_upd.bRunning, 0);
    if (!bServerAnswered) return;
    ini = UpdIniPath();
    if (!ini) return;
    now = UpdNow();
    wnsprintfW(b, 16, L"%ld", now);
    WritePrivateProfileStringW(L"Settings", L"LastUpdateCheck", b, ini);
    s_updLastCache = now;                         /* the mirror follows the write immediately */
    s_updLastValid = 1;
}

/* promote a staged ".new" — called BEFORE any window exists. The staged files are
   re-validated from disk: they could have sat there for days; a corrupt ".new" is
   dropped, never applied. */
void UpdApplyStaged(void)
{
    WIN32_FIND_DATAW fd;
    HANDLE h;
    WCHAR pat[MAX_PATH];
    int stale = 0;
    if (!UpdInitPaths()) return;
    if (GetFileAttributesW(s_upd.szNew) != INVALID_FILE_ATTRIBUTES) {
        ULONGLONG qCur = 0, qNew = 0;
        /* staged before the user installed something as new or newer by hand: never go back */
        if (UpdVerFile(s_upd.szNew, &qNew) && UpdVerFile(s_upd.szExe, &qCur) && qNew <= qCur) stale = 1;
        if (stale || !UpdPeMachineOk(s_upd.szNew)) {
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
            if (stale) DeleteFileW(src);
            else MoveFileExW(src, dst, MOVEFILE_REPLACE_EXISTING);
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
