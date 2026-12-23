/* No URL enters this dialog. The caller retains the sanitized link. */
#include "app.h"
#include "resource.h"
#include <commctrl.h>
#include <limits.h>

#define PAGE 9
typedef struct {
    const ClaudePackage *pkg;
    const ProfileList *profiles;
    int suggestion;
    BOOL auth;
    int first, count, columns, capacity;
    HICON icons[PAGE];
} Choice;

static void Page(HWND dlg,Choice *c,int first)
{
    int i, dpi=(int)GetDpiForWindow(dlg);
    if(first<0 || first>=c->profiles->count)return;
    c->first=first;
    c->count=min(c->capacity,c->profiles->count-first);
    for(i=0;i<PAGE;i++){
        HWND button=GetDlgItem(dlg,IDC_TILE+i);
        if(c->icons[i])DestroyIcon(c->icons[i]);
        c->icons[i]=NULL;
        if(i<c->count){
            const Profile *p=&c->profiles->items[first+i];
            WCHAR label[256];
            int side=MulDiv(58,dpi,96);
            c->icons[i]=Icons_Create(c->pkg,p,side);
            if(!c->icons[i]) c->icons[i]=(HICON)LoadImageW(g_hInst,MAKEINTRESOURCEW(IDI_APP),IMAGE_ICON,side,side,0);
            StringCchPrintfW(label,ARRAYSIZE(label),L"%d. %s",i+1,p->name);
            SetWindowTextW(button,label);
        }
        ShowWindow(button,i<c->count?SW_SHOW:SW_HIDE);
        InvalidateRect(button,NULL,FALSE);
    }
    if(c->profiles->count<=c->capacity){
        WCHAR keys[96];
        WCHAR caption[64];
        const WCHAR *open=TR(Theme_MainCaption(IDC_OPEN,0));
        int n=0;
        /* Drop the menu mnemonic even when it is inside a translated word. */
        while(*open && n<(int)ARRAYSIZE(caption)-1){
            if(*open!=L'&')caption[n++]=*open;
            ++open;
        }
        caption[n]=0;
        StringCchPrintfW(keys,ARRAYSIZE(keys),L"1  \x00B7  %s",caption);
        if(c->count>1)StringCchPrintfW(keys,ARRAYSIZE(keys),L"1\x2013%d  \x00B7  %s",c->count,caption);
        SetDlgItemTextW(dlg,IDC_KEYS,keys);
    }else{
        WCHAR keys[48];
        StringCchPrintfW(keys,ARRAYSIZE(keys),L"%d / %d",first/c->capacity+1,
            (c->profiles->count+c->capacity-1)/c->capacity);
        SetDlgItemTextW(dlg,IDC_KEYS,keys);
    }
    EnableWindow(GetDlgItem(dlg,IDC_PREV_PAGE),first>0);
    EnableWindow(GetDlgItem(dlg,IDC_NEXT_PAGE),first+c->count<c->profiles->count);
    SetFocus(GetDlgItem(dlg,IDC_TILE+(c->suggestion>=first && c->suggestion<first+c->count?c->suggestion-first:0)));
}

static LRESULT CALLBACK QuickKey(HWND w,UINT msg,WPARAM key,LPARAM flags,UINT_PTR id,DWORD_PTR context)
{
    HWND dlg=GetParent(w);
    Choice *c=(Choice *)context;
    int index=GetDlgCtrlID(w)-IDC_TILE;
    BOOL tile=index>=0 && index<PAGE;
    if(msg==WM_GETDLGCODE && tile)return DLGC_WANTARROWS|DLGC_BUTTON;
    if(msg==WM_KEYDOWN && GetActiveWindow()==dlg){
        int row=Core_PickerIndex((UINT)key,c->count,(flags & (1L<<30)) ||
            ((GetKeyState(VK_CONTROL)|GetKeyState(VK_SHIFT)|GetKeyState(VK_MENU)|
            GetKeyState(VK_LWIN)|GetKeyState(VK_RWIN)) & 0x8000));
        if(row>=0){EndDialog(dlg,c->first+row+1);return 0;}
        if(key==VK_NEXT || key==VK_PRIOR){Page(dlg,c,c->first+(key==VK_NEXT?c->capacity:-c->capacity));return 0;}
        if(tile && key>=VK_LEFT && key<=VK_DOWN){
            int step=Localize_IsRTL()?-1:1;
            int next=index+(key==VK_LEFT?-step:key==VK_RIGHT?step:key==VK_UP?-c->columns:c->columns);
            if(key==VK_DOWN && next>=c->count && index/c->columns<(c->count-1)/c->columns)next=c->count-1;
            if(next>=0 && next<c->count)SetFocus(GetDlgItem(dlg,IDC_TILE+next));
            return 0;
        }
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,QuickKey,id);
    return DefSubclassProc(w,msg,key,flags);
}

static INT_PTR CALLBACK ChooseProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp)
{
    Choice *c=(Choice *)GetWindowLongPtrW(dlg,DWLP_USER);
    int i;
    if(msg==WM_INITDIALOG){
        int dpi=(int)GetDpiForWindow(dlg),rows,width,height;
        RECT r={0};
        MONITORINFO m={sizeof m};
        int pitch=MulDiv(148,dpi,96),row=MulDiv(148,dpi,96),pad=MulDiv(16,dpi,96),head=MulDiv(54,dpi,96);
        int minWidth=MulDiv(360,dpi,96),maxWidth=INT_MAX;
        BOOL paged;
        c=(Choice *)lp;
        SetWindowLongPtrW(dlg,DWLP_USER,lp);
        if(!c->profiles->count){EndDialog(dlg,0);return TRUE;}
        c->columns=min(c->profiles->count,3);
        c->capacity=PAGE;
        if(GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&m)){
            /* A keycap must still fit on a small high-DPI monitor. Page
             * whole rows instead of shrinking the controls into each other. */
            int available=max(1,m.rcWork.bottom-m.rcWork.top-3*head);
            int fit=max(1,min(3,available/MulDiv(120,dpi,96)));
            maxWidth=max(1,m.rcWork.right-m.rcWork.left-2*pad);
            c->columns=min(c->columns,max(1,(maxWidth-2*pad)/MulDiv(108,dpi,96)));
            c->capacity=fit*c->columns;
            row=min(row,available/min(fit,(c->profiles->count+c->columns-1)/c->columns));
        }
        paged=c->profiles->count>c->capacity;
        rows=(min(c->capacity,c->profiles->count)+c->columns-1)/c->columns;
        width=min(maxWidth,max(minWidth,pitch*c->columns+2*pad));
        height=head*2+rows*row;
        r.right=width;r.bottom=height;
        AdjustWindowRectExForDpi(&r,(DWORD)GetWindowLongW(dlg,GWL_STYLE),FALSE,(DWORD)GetWindowLongW(dlg,GWL_EXSTYLE),(UINT)dpi);
        SetWindowPos(dlg,NULL,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        SetDlgItemTextW(dlg,IDC_PROMPT,c->auth?TR(L"Which profile started sign-in?"):TR(L"Open link with"));
        MoveWindow(GetDlgItem(dlg,IDC_PROMPT),pad,0,width-2*pad,head,FALSE);
        for(i=0;i<PAGE;i++){
            int cell=(width-2*pad)/c->columns;
            HWND w=CreateWindowExW(0,L"Button",L"",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,
                pad+i%c->columns*cell,head+i/c->columns*row,cell,row,dlg,(HMENU)(INT_PTR)(IDC_TILE+i),g_hInst,NULL);
            if(!w || !SetWindowSubclass(w,QuickKey,1,(DWORD_PTR)c)){EndDialog(dlg,-1);return TRUE;}
            Theme_TrackTile(w);
        }
        MoveWindow(GetDlgItem(dlg,IDC_KEYS),paged?7*pad:pad,height-head,
            max(1,width-(paged?15:9)*pad),head,FALSE);
        for(i=0;i<3;i++){
            HWND w=GetDlgItem(dlg,i==2?IDCANCEL:IDC_PREV_PAGE+i);
            MoveWindow(w,i==2?width-7*pad:pad+i*3*pad,height-head+pad/2,i==2?6*pad:3*pad-pad/3,head-pad,FALSE);
            if(i<2){
                SetWindowTextW(w,i?L"\x2192":L"\x2190");
                if(paged)ShowWindow(w,SW_SHOW);
            }
            SetWindowSubclass(w,QuickKey,1,(DWORD_PTR)c);
        }
        if(c->suggestion>=0 && c->suggestion<c->profiles->count)
            Page(dlg,c,c->suggestion/c->capacity*c->capacity);
        else {
            Page(dlg,c,0);
            SetFocus(GetDlgItem(dlg,IDCANCEL));
        }
        return FALSE;
    }
    if(!c)return FALSE;
    if(msg==WM_DRAWITEM){
        DRAWITEMSTRUCT *item=(DRAWITEMSTRUCT *)lp;
        i=(int)wp-IDC_TILE;
        if(wp==IDC_PROMPT){Theme_Heading(item,TRUE);return TRUE;}
        if(i>=0 && i<c->count){
            BOOL focus=(item->itemState&ODS_FOCUS)!=0;
            Theme_PickerCard(item->hDC,item->rcItem,(int)GetDpiForWindow(dlg),c->icons[i],
                c->profiles->items[c->first+i].name,i+1,focus||Theme_TileHot(item->hwndItem)||(item->itemState&ODS_SELECTED),focus);
            return TRUE;
        }
    }
    if(msg==WM_DESTROY){
        for(i=0;i<PAGE;i++)if(c->icons[i])DestroyIcon(c->icons[i]);
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){EndDialog(dlg,0);return TRUE;}
    if(msg!=WM_COMMAND || HIWORD(wp)!=BN_CLICKED)return FALSE;
    if(LOWORD(wp)==IDC_PREV_PAGE || LOWORD(wp)==IDC_NEXT_PAGE){
        Page(dlg,c,c->first+(LOWORD(wp)==IDC_NEXT_PAGE?c->capacity:-c->capacity));return TRUE;
    }
    i=(LOWORD(wp)==IDOK?GetDlgCtrlID(GetFocus()):LOWORD(wp))-IDC_TILE;
    if(i>=0 && i<c->count)EndDialog(dlg,c->first+i+1);
    return TRUE;
}
int Picker_Choose(const ClaudePackage *pkg,const ProfileList *profiles,int suggested,BOOL auth)
{
    Choice choice={pkg,profiles,suggested,auth};
    INITCOMMONCONTROLSEX init={sizeof init,ICC_STANDARD_CLASSES};
    if(!InitCommonControlsEx(&init))return -2;
    return (int)Ui_Dialog(NULL,IDD_PICKER,ChooseProc,(LPARAM)&choice)-1;
}
