/* 4TabUpdate.h — background self-update (Build 1.58)
   Port of 4More's proven update logic to 4Tab's C:
   - CHECK: one fetch of the continuous release ZIP for this architecture;
     the running EXE's Windows VERSIONINFO quad is compared against the one
     embedded in the ZIP's EXE member (strictly-newer gate).
   - STAGE: a newer EXE — plus every language catalogue (4Tab-*.ini) shipped in
     the same ZIP — is written to ".tmp", flushed, PE-checked and atomically
     renamed to ".new". Nothing is replaced while 4Tab runs.
   - APPLY: UpdApplyStaged() runs before any window exists at the next start
     and swaps the files in (with rollback if the rename chain breaks); the caller then
     relaunches the new build right away (UpdRelaunch) so it does not wait for yet another start.
   - The automatic check is opt-out, runs in the background and is throttled to
     one fetch every 7 days; the user is only told when something was staged. */
#pragma once
#ifndef _4TAB_UPDATE_H_
#define _4TAB_UPDATE_H_

#include <windows.h>

/* posted to the notify window when a check finished:
   wParam 1 = automatic, 2 = manual;  lParam 1 = the server actually answered */
#define WM_APP_UPDATEDONE   (WM_APP + 10)

/* the worker's one-line answer: an English Tr() key, possibly with one "%s"
   that the UI thread fills with g_szUpdVer before showing it */
extern WCHAR g_szUpdResult[512];
extern WCHAR g_szUpdVer[32];        /* remote version text; non-empty when staged */

void UpdSetNotifyWindow(HWND hWnd); /* where WM_APP_UPDATEDONE goes */
int  UpdStart(int bManual);         /* spawn the check worker (1 = tray/prefs, 0 = startup) */
int  UpdAutoDue(void);              /* enabled + the 7-day throttle */
long UpdLastCheckTime(void);        /* UTC seconds since 1970 of the last answered check; 0 = never */
void UpdNoteCheckDone(int bServerAnswered); /* UI thread: burn a throttle day only on a real answer */
void UpdApplyStaged(void);          /* swap a staged .new before any window exists */
int  UpdSwappedThisStart(void);     /* was the swap done? then this process is still the OLD image */
int  UpdRelaunch(LPCWSTR args);     /* start the (swapped-in) EXE with args; 1 = started */

#endif /* _4TAB_UPDATE_H_ */
