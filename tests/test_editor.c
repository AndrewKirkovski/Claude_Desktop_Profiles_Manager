/* Only the modal editor is exercised, with no writes to the user's profiles. */
#define Gui_Run EditorGuiRun
#define Gui_MainWindowGeometry EditorGeometry
#define Gui_ShowSessions EditorSessions
#define Gui_LayoutProfileColumns EditorColumns
#include "../src/gui.c"
#include <stdio.h>
static int errors;
static VOID CALLBACK InspectStudio(HWND unused,UINT msg,UINT_PTR id,DWORD ticks)
{
    HWND dlg=GetActiveWindow();
    WCHAR value[16];
    (void)unused;(void)msg;(void)ticks;
    KillTimer(NULL,id);
    if(!GetDlgItem(dlg,2012)){++errors;PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);return;}
    if(IsWindowVisible(GetDlgItem(dlg,2031)))++errors;
    SendDlgItemMessageW(dlg,2020,BM_CLICK,0,0);
    if(!IsWindowVisible(GetDlgItem(dlg,2031)) || !IsWindowVisible(GetDlgItem(dlg,2051)))++errors;
    SetDlgItemTextW(dlg,IDC_P_LETTER,L"Z");
    SendDlgItemMessageW(dlg,2051,BM_CLICK,0,0);
    SendDlgItemMessageW(dlg,2031,TBM_SETPOS,TRUE,58);
    SendMessageW(dlg,WM_HSCROLL,TB_THUMBPOSITION,(LPARAM)GetDlgItem(dlg,2031));
    GetDlgItemTextW(dlg,2037,value,ARRAYSIZE(value));
    if(wcscmp(value,L"58%"))++errors;
    PostMessageW(dlg,WM_COMMAND,IDOK,0);
}
static VOID CALLBACK InspectEditor(HWND unused, UINT msg, UINT_PTR id, DWORD ticks)
{
    HWND dlg = GetActiveWindow();
    ProfileDialog *state;
    (void)unused; (void)msg; (void)ticks;
    if (!GetDlgItem(dlg, IDC_STUDIO)) return;
    KillTimer(NULL, id);
    state = (ProfileDialog *)GetWindowLongPtrW(dlg, DWLP_USER);
    if (!state || !state->preview || !state->art.spec.tint || state->art.spec.mode != 1) ++errors;
    SetDlgItemTextW(dlg, IDC_P_NAME, L"Example 8724");
    SendDlgItemMessageW(dlg, IDC_SWATCH+2, BM_CLICK, 0, 0);
    if(!state || state->color!=2 || !state->art.spec.tint)++errors;
    if(IsWindowVisible(GetDlgItem(dlg,IDC_P_COPY)))++errors;
    if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))++errors;
    if(SetTimer(NULL,0,150,InspectStudio)){
        SendDlgItemMessageW(dlg,IDC_STUDIO,BM_CLICK,0,0);
        if(!state || state->art.spec.letter!=L'Z' || state->art.spec.design.v[D_ACCENT]!=2 ||
           state->color!=2 || state->art.spec.design.v[D_EXTENT]!=58)++errors;
    }else ++errors;
    PostMessageW(dlg, WM_COMMAND, IDCANCEL, 0);
}
int wmain(void)
{
    INITCOMMONCONTROLSEX init = { sizeof init, ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES };
    static ProfileDialog draft;
    UINT_PTR timer;
    g_hInst = GetModuleHandleW(NULL);
    if (!InitCommonControlsEx(&init)) return 2;
    Theme_Init();
    timer = SetTimer(NULL, 0, 150, InspectEditor);
    if (!timer) return 3;
    if (Ui_Dialog(NULL, IDD_PROFILE, ProfileProc, (LPARAM)&draft) != IDCANCEL) ++errors;
    KillTimer(NULL, timer);
    printf("Editor test: %d failures\n", errors);
    return errors ? 1 : 0;
}
