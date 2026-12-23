/* Never switch desktops. Verify a child is off the input desktop before running any fixture. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <strsafe.h>
#include <stdio.h>
#include <wchar.h>

static BOOL NameOf(HDESK desk, WCHAR *name, DWORD bytes)
{
    DWORD used;
    return desk && GetUserObjectInformationW(desk, UOI_NAME, name, bytes, &used);
}

static int Probe(const WCHAR *expected)
{
    WCHAR name[256], active[256];
    HDESK input = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    BOOL ok = NameOf(GetThreadDesktop(GetCurrentThreadId()), name, sizeof name) &&
              NameOf(input, active, sizeof active) && !wcscmp(name, expected) && _wcsicmp(name, active);
    if (input) CloseDesktop(input);
    return ok ? 0 : 125;
}

static DWORD Run(WCHAR *desktop, const WCHAR *exe, WCHAR *args, DWORD timeout)
{
    STARTUPINFOW start = {0};
    PROCESS_INFORMATION process = {0};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {0};
    DWORD status = 125;
    HANDLE job = CreateJobObjectW(NULL, NULL);
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job) return 125;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits)) goto end;
    start.cb = sizeof start;
    start.lpDesktop = desktop;
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    start.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    start.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    if (!CreateProcessW(exe, args, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                        NULL, NULL, &start, &process)) {
        fprintf(stderr, "Cannot start isolated child (%lu).\n", GetLastError());
        goto end;
    }
    if (!AssignProcessToJobObject(job, process.hProcess) || ResumeThread(process.hThread) == (DWORD)-1) {
        TerminateProcess(process.hProcess, 125);
    } else if (WaitForSingleObject(process.hProcess, timeout) == WAIT_OBJECT_0) {
        GetExitCodeProcess(process.hProcess, &status);
    } else {
        fprintf(stderr, "Isolated test exceeded its deadline.\n");
        status = 124;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
end:
    CloseHandle(job);
    return status;
}

int wmain(int argc, WCHAR **argv)
{
    WCHAR name[96], self[MAX_PATH], args[MAX_PATH * 2];
    HDESK desktop;
    DWORD status, length;
    if (argc == 3 && !wcscmp(argv[1], L"--probe")) return Probe(argv[2]);
    if (argc != 2) return 125;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    length = GetModuleFileNameW(NULL, self, ARRAYSIZE(self));
    if (!length || length >= ARRAYSIZE(self)) return 125;
    StringCchPrintfW(name, ARRAYSIZE(name), L"ClaudeTest-%lu-%llu", GetCurrentProcessId(), GetTickCount64());
    desktop = CreateDesktopW(name, NULL, NULL, 0, DESKTOP_CREATEWINDOW | DESKTOP_READOBJECTS |
                             DESKTOP_WRITEOBJECTS | DESKTOP_ENUMERATE | DESKTOP_CREATEMENU, NULL);
    if (!desktop) {
        fprintf(stderr, "Private desktop unavailable (%lu). No UI tests started.\n", GetLastError());
        return 125;
    }
    StringCchPrintfW(args, ARRAYSIZE(args), L"\"%s\" --probe %s", self, name);
    status = Run(name, self, args, 10000);
    if (status) {
        fprintf(stderr, "Desktop separation unverified. No UI tests started.\n");
        status = 125;
    } else if (!wcscmp(argv[1], L"--check")) {
        puts("Windowless probe confirmed a separate desktop.");
    } else if (SUCCEEDED(StringCchPrintfW(args, ARRAYSIZE(args), L"\"%s\"", argv[1]))) {
        status = Run(name, argv[1], args, 300000);
    } else status = 125;
    CloseDesktop(desktop);
    return (int)status;
}
