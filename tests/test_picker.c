/* Native modal smoke test. Run only on a private desktop. No account data. */
#include "../src/app.h"
#include "../src/resource.h"
#include <commctrl.h>
#include <stdio.h>
static int scenario, errors, capacity;
static VOID CALLBACK Inspect(HWND unused,UINT msg,UINT_PTR timer,DWORD time)
{
    HWND dlg=GetActiveWindow(),first=GetDlgItem(dlg,IDC_TILE);
    (void)unused;(void)msg;(void)time;
    if(!first)return;
    KillTimer(NULL,timer);
    if(!IsWindowVisible(first)||!IsWindowVisible(GetDlgItem(dlg,IDC_TILE+1)) ||
       IsWindowVisible(GetDlgItem(dlg,IDC_TILE+2))!=(scenario>=3) ||
       GetFocus()!=(scenario?GetDlgItem(dlg,IDCANCEL):first))++errors;
    switch(scenario){
    case 0: PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);break;
    case 1: SendDlgItemMessageW(dlg,IDC_TILE+1,BM_CLICK,0,0);break;
    case 2: SendMessageW(GetFocus(),WM_KEYDOWN,'2',0);break;
    case 3: SendMessageW(GetFocus(),WM_KEYDOWN,VK_NUMPAD3,0);break;
    case 4:
        for(capacity=0;capacity<9 && IsWindowVisible(GetDlgItem(dlg,IDC_TILE+capacity));capacity++){}
        SendMessageW(GetFocus(),WM_KEYDOWN,VK_NEXT,0);
        if(IsWindowVisible(GetDlgItem(dlg,IDC_TILE+1))!=(10-capacity>1))++errors;
        SendMessageW(GetFocus(),WM_KEYDOWN,'1',0);break;
    }
    /* A failed activation must not strand the modal test. */
    PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);
}
int wmain(void)
{
    ProfileList list={0};
    ClaudePackage pkg={0};
    static const int expected[]={-1,1,1,2,9};
    g_hInst=GetModuleHandleW(NULL);
    Theme_Init();
    for(int i=0;i<10;i++)StringCchPrintfW(list.items[i].name,LABEL_CCH,L"Example %d",i+1);
    for(scenario=0;scenario<(int)ARRAYSIZE(expected);scenario++){
        UINT_PTR timer=SetTimer(NULL,0,100,Inspect);
        if(!timer)return 1;
        list.count=scenario<3?2:scenario==3?3:10;
        {
            int chosen=Picker_Choose(&pkg,&list,scenario?-1:0,scenario);
            if(chosen!=(scenario==4?capacity:expected[scenario]))++errors;
        }
        KillTimer(NULL,timer);
    }
    printf("Picker: %d failures\n",errors);
    return errors?1:0;
}
