/* Automatic routing suggests a row. Only the confirmed profile gets the link. */
#include "app.h"
#include <wchar.h>

/* The manager, from this same program. */
static void OpenManager(void)
{
    WCHAR exe[MAX_PATH];
    if (!Util_SelfExe(exe, ARRAYSIZE(exe)) || !Util_Spawn(exe, L"", NULL))
        Util_Log(L"could not open the manager (error %lu)", GetLastError());
}

static void ReportMissingClaude(void)
{
    Util_Log(L"Claude Desktop is not installed");
    if (Ui_Message(NULL, MB_ICONWARNING | MB_YESNO, TR(L"Claude Desktop is not installed.\n\nOpen the download page?")) == IDYES)
        Util_OpenUrl(APP_DOWNLOAD_URL);
}

/* Opens a profile, with a claude:// link or without, and watches it. Whether
 * its Claude runs is looked at again: the caller's profile can be older, and
 * one quit a moment ago must start with a watcher of its own. A profile about
 * to start first gets the session changes waiting for it (sessionedit.c): its
 * Claude reads its sessions as it starts. */
HRESULT Launcher_Open(const ClaudePackage *pkg, const Profile *p, const WCHAR *url, DWORD *pid, BOOL *identity)
{
    Profile watched = *p;
    DWORD launched = 0;
    HRESULT hr;
    Claude_RefreshRunning(&watched);
    if (!watched.running) SessionEdit_ApplyPending(NULL, p);
    hr = Claude_Launch(pkg, p, url, &launched, identity);
    if (pid) *pid = launched;
    if (SUCCEEDED(hr)) {
        if (!watched.running) watched.pid = launched;   /* the watcher waits for this process only */
        if (!watched.running || !Taskbar_IsWatched(&watched)) Taskbar_Watch(&watched);
    }
    return hr;
}

int Launcher_Run(const WCHAR *folder)
{
    ProfileList list;
    ClaudePackage pkg;
    BOOL identity = FALSE, havePackage = Claude_FindPackage(&pkg);
    DWORD pid = 0;
    HRESULT hr;
    int i;

    Profiles_Load(&list, &pkg);
    i = Profiles_Find(&list, folder);
    if (i < 0) {
        /* Its name went with it: the folder, without the prefix, is the name it had by default. */
        const WCHAR *name = Core_IsProfileFolder(folder) ? folder + wcslen(PROFILE_PREFIX) : folder;
        Util_Log(L"shortcut for %s, which no longer exists", folder);
        if (Ui_Message(NULL, MB_ICONWARNING | MB_YESNO,
                       TR(L"This shortcut opens the Claude profile \x201C%s\x201D, which no longer exists.\n\nOpen " APP_NAME L"?"),
                       name) == IDYES)
            OpenManager();
        return 1;
    }
    if (!havePackage) {
        ReportMissingClaude();
        return 1;
    }
    hr = Launcher_Open(&pkg, &list.items[i], NULL, &pid, &identity);
    if (FAILED(hr)) {
        Util_Log(L"could not open %s (0x%08lX)", list.items[i].folder, (unsigned long)hr);
        Ui_Message(NULL, MB_ICONERROR, TR(L"Claude could not be started (error 0x%08lX)."), (unsigned long)hr);
        return 1;
    }
    Util_Log(L"opened %s (pid %lu)%s", list.items[i].folder, pid, identity ? L"" : L" without package identity");
    return 0;
}

int Router_Run(const WCHAR *rawUrl)
{
    WCHAR url[URL_CCH];
    ProfileList list;
    ClaudePackage pkg;
    ULONGLONG signIn[MAX_PROFILES];
    int running[MAX_PROFILES], targets[MAX_PROFILES];
    int runningCount = 0, targetCount, i, topmostIndex, defaultIndex, topmostPosition = -1, defaultPosition = -1;
    BOOL signInUrl, identity = FALSE;
    int suggested, selected;
    HRESULT lastFailure = S_OK;
    RouteReason reason;

    if (!Core_SanitizeUrl(rawUrl, url, ARRAYSIZE(url))) {
        Util_Log(L"ignored a link that is not a claude:// link");
        return 1;
    }
    if (!Claude_FindPackage(&pkg)) {
        ReportMissingClaude();
        return 1;
    }

    Profiles_Load(&list, &pkg);
    signInUrl = Core_IsSignInUrl(url);
    topmostIndex = Claude_TopmostProfile(&list);
    defaultIndex = Profiles_DefaultIndex(&list);
    if (defaultIndex < 0) {
        Util_Log(L"link: no profile found");
        return 1;
    }
    for (i = 0; i < list.count; i++) {
        if (!list.items[i].running) continue;
        if (i == topmostIndex) topmostPosition = runningCount;
        if (i == defaultIndex) defaultPosition = runningCount;
        running[runningCount++] = i;
    }
    /* Reading the logs matters only when several windows could claim the link. */
    for (i = 0; i < runningCount; i++) {
        signIn[i] = 0;
        if (signInUrl && runningCount > 1) Claude_LastSignInStart(&pkg, &list.items[running[i]], &signIn[i]);
    }

    targetCount = Core_SelectTargets(runningCount, signIn, Util_LocalNowTicks(), SIGNIN_MAX_AGE_MINUTES * 60 * TICKS_PER_SECOND,
                                     signInUrl, topmostPosition, defaultPosition, targets, &reason);
    suggested = targetCount == 1 ? running[targets[0]] : defaultIndex;
    if (signInUrl && reason != ROUTE_SIGNIN && runningCount != 1) suggested = -1;
    selected = Picker_Choose(&pkg, &list, suggested, signInUrl);
    if (selected == -1) return 0;
    if (selected < 0 || selected >= list.count) {
        Util_Log(L"link picker failed");
        return 1;
    }
    lastFailure = Launcher_Open(&pkg, &list.items[selected], url, NULL, &identity);
    if (SUCCEEDED(lastFailure)) {
        Util_Log(L"link -> %s (user choice)%s", list.items[selected].folder,
                 identity ? L"" : L" without package identity");
        return 0;
    }
    Util_Log(L"link -> %s FAILED (0x%08lX)", list.items[selected].folder, (unsigned long)lastFailure);
    Ui_Message(NULL, MB_ICONERROR, TR(L"Claude could not be started (error 0x%08lX)."), (unsigned long)lastFailure);
    return 1;
}
