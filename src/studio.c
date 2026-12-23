/* Edit a private draft. Keep legacy generated artwork until the user applies. */
#include "app.h"
#include "resource.h"
#include <commctrl.h>

typedef struct {
    IconData data;
    Profile sample;
    const ClaudePackage *pkg;
    IconPreview *preview;
    BOOL ready;
    int lastExtent;
} EditorState;

static void Active(HWND w,int id,BOOL active)
{
    HWND button=GetDlgItem(w,id);
    if(active)SetPropW(button,L"StudioActive",(HANDLE)(INT_PTR)1);
    else RemovePropW(button,L"StudioActive");
    InvalidateRect(button,NULL,FALSE);
}

/* Keep native mouse, keyboard and accessibility behavior. Draw the track
 * and thumb ourselves, including on transparent or dark dialog surfaces. */
static LRESULT CALLBACK SizePaint(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR ref)
{
    (void)ref;
    if(msg==WM_PAINT || msg==WM_PRINTCLIENT){
        PAINTSTRUCT ps;
        HDC dc=msg==WM_PAINT?BeginPaint(w,&ps):(HDC)wp;
        RECT r,thumb,bar;
        int dpi=(int)GetDpiForWindow(w),radius=MulDiv(7,dpi,96),x,y;
        HBRUSH bg=CreateSolidBrush(Theme_Color(THEME_FACE));
        HBRUSH track=CreateSolidBrush(Theme_IsDark()?RGB(83,95,115):RGB(211,219,232));
        HBRUSH ink=CreateSolidBrush(Theme_IsDark()?RGB(160,194,255):RGB(36,76,182));
        HGDIOBJ pen=SelectObject(dc,GetStockObject(NULL_PEN)),brush=SelectObject(dc,ink);
        GetClientRect(w,&r);
        FillRect(dc,&r,bg);
        SendMessageW(w,TBM_GETTHUMBRECT,0,(LPARAM)&thumb);
        x=(thumb.left+thumb.right)/2;y=r.bottom/2;
        radius=min(radius,min(x,r.right-x));
        SetRect(&bar,radius,y-MulDiv(2,dpi,96),r.right-radius,y+MulDiv(2,dpi,96));
        FillRect(dc,&bar,track);bar.right=x;FillRect(dc,&bar,ink);
        Ellipse(dc,x-radius,y-radius,x+radius,y+radius);
        SelectObject(dc,brush);SelectObject(dc,pen);
        if(GetFocus()==w)DrawFocusRect(dc,&r);
        DeleteObject(bg);DeleteObject(track);DeleteObject(ink);
        if(msg==WM_PAINT)EndPaint(w,&ps);
        return 0;
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,SizePaint,id);
    if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS)InvalidateRect(w,NULL,FALSE);
    return DefSubclassProc(w,msg,wp,lp);
}

static void RefreshIcon(HWND w,EditorState *s)
{
    WCHAR percent[12];
    int side=min(256,MulDiv(68,(int)GetDpiForWindow(w),96));
    if(s->lastExtent!=s->data.spec.design.v[D_EXTENT]){
        s->lastExtent=s->data.spec.design.v[D_EXTENT];
        StringCchPrintfW(percent,ARRAYSIZE(percent),L"%d%%",s->lastExtent);
        SetDlgItemTextW(w,2037,percent);
        InvalidateRect(GetDlgItem(w,2031),NULL,FALSE);
    }
    s->sample.art=s->data.spec;
    s->sample.draftPixels=s->data.pixels;
    Preview_Request(s->preview,&s->sample,side);
}

static void Sync(HWND w,EditorState *s)
{
    IconSpec *spec=&s->data.spec;
    int i,*v=spec->design.v;
    BOOL show=spec->mode!=1;
    for(i=0;i<PALETTE_SIZE;i++)InvalidateRect(GetDlgItem(w,IDC_SWATCH+i),NULL,FALSE);
    Active(w,2013,!spec->tint);
    for(i=0;i<3;i++)Active(w,2020+i,spec->mode==i);
    for(i=2040;i<=2041;i++)ShowWindow(GetDlgItem(w,i),spec->mode==0?SW_SHOW:SW_HIDE);
    for(i=2050;i<2050+PALETTE_SIZE;i++)ShowWindow(GetDlgItem(w,i),spec->mode==0?SW_SHOW:SW_HIDE);
    for(i=2030;i<=2037;i++)ShowWindow(GetDlgItem(w,i),show?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(w,IDC_P_LETTER),spec->mode==0?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(w,IDC_P_IMAGE),spec->mode==2?SW_SHOW:SW_HIDE);
    Active(w,2033,!v[D_BADGE]);Active(w,2034,v[D_BADGE]);
    CheckDlgButton(w,2035,v[D_RIM]?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(w,2036,v[D_SHADOW]?BST_CHECKED:BST_UNCHECKED);
    /* Collapse the whole overlay section when the user chooses None. */
    {
        MONITORINFO m={sizeof m};
        int height,y;
        int top=show?188:91;
        RECT client,frame,layout={0,0,276,top+29},cancel={120,top,186,top+19};
        RECT apply={190,top,262,top+19};
        MapDialogRect(w,&layout);MapDialogRect(w,&cancel);MapDialogRect(w,&apply);
        GetWindowRect(w,&frame);GetClientRect(w,&client);
        MoveWindow(GetDlgItem(w,IDCANCEL),cancel.left,cancel.top,cancel.right-cancel.left,cancel.bottom-cancel.top,FALSE);
        MoveWindow(GetDlgItem(w,IDOK),apply.left,apply.top,apply.right-apply.left,apply.bottom-apply.top,FALSE);
        height=frame.bottom-frame.top-client.bottom+layout.bottom;
        y=frame.top;
        if(GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m))
            y=max(m.rcWork.top,min(y,m.rcWork.bottom-height));
        SetWindowPos(w,NULL,frame.left,y,frame.right-frame.left,height,SWP_NOACTIVATE|SWP_NOZORDER);
        RedrawWindow(w,NULL,NULL,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    RefreshIcon(w,s);
}

static INT_PTR CALLBACK Editor(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
    EditorState *s=(EditorState *)GetWindowLongPtrW(w,DWLP_USER);
    int id=LOWORD(wp),i;
    IconSpec *spec;
    int *v;
    if(msg==WM_INITDIALOG){
        WCHAR letter[2],cue[2];
        s=(EditorState *)lp;
        SetWindowLongPtrW(w,DWLP_USER,lp);
        for(i=0;i<PALETTE_SIZE;i++){
            SetDlgItemTextW(w,IDC_SWATCH+i,TR(g_ColorNames[i]));
            Theme_TrackTile(GetDlgItem(w,IDC_SWATCH+i));
            SetDlgItemTextW(w,2050+i,TR(g_ColorNames[i]));
            Theme_TrackTile(GetDlgItem(w,2050+i));
        }
        letter[0]=s->data.spec.letter;letter[1]=0;
        cue[0]=Icons_ProfileInitial(s->sample.name);cue[1]=0;
        SendDlgItemMessageW(w,IDC_P_LETTER,EM_LIMITTEXT,1,0);
        SetDlgItemTextW(w,IDC_P_LETTER,letter);
        SendDlgItemMessageW(w,IDC_P_LETTER,EM_SETCUEBANNER,TRUE,(LPARAM)cue);
        SendDlgItemMessageW(w,2031,TBM_SETRANGE,FALSE,MAKELONG(25,70));
        SendDlgItemMessageW(w,2031,TBM_SETPOS,TRUE,s->data.spec.design.v[D_EXTENT]);
        SetWindowSubclass(GetDlgItem(w,2031),SizePaint,1,0);
        s->preview=Preview_New(w,s->pkg);
        s->ready=TRUE;
        Sync(w,s);
        return TRUE;
    }
    if(!s || !s->ready)return FALSE;
    if(msg==WM_ICON_READY){Preview_Display(s->preview,GetDlgItem(w,2012));return TRUE;}
    if(msg==WM_DESTROY){s->ready=FALSE;Preview_Close(s->preview);s->preview=NULL;return FALSE;}
    spec=&s->data.spec;v=spec->design.v;
    if(msg==WM_DRAWITEM && wp>=IDC_SWATCH && wp<IDC_SWATCH+PALETTE_SIZE){
        Theme_Swatch((DRAWITEMSTRUCT *)lp,(int)wp-IDC_SWATCH,spec->tint?s->sample.color:-1);
        return TRUE;
    }
    if(msg==WM_DRAWITEM && wp>=2050 && wp<2050+PALETTE_SIZE){
        Theme_Swatch((DRAWITEMSTRUCT *)lp,(int)wp-2050,v[D_ACCENT]-1);
        return TRUE;
    }
    if(msg==WM_HSCROLL && (HWND)lp==GetDlgItem(w,2031)){
        int value=(int)SendDlgItemMessageW(w,2031,TBM_GETPOS,0,0);
        if(value==v[D_EXTENT])return TRUE;
        v[D_EXTENT]=value;
        RefreshIcon(w,s);return TRUE;
    }
    if(msg==WM_DPICHANGED)PostMessageW(w,WM_APP+213,0,0);
    if(msg==WM_APP+213){Sync(w,s);return TRUE;}
    if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    if(id==IDC_P_LETTER && HIWORD(wp)==EN_CHANGE){
        WCHAR text[2];
        GetDlgItemTextW(w,id,text,ARRAYSIZE(text));
        spec->letter=Icons_ProfileInitial(text);
        RefreshIcon(w,s);return TRUE;
    }
    if(HIWORD(wp)!=BN_CLICKED)return FALSE;
    if(id==IDOK || id==IDCANCEL){EndDialog(w,id);return TRUE;}
    if(id>=2050 && id<2050+PALETTE_SIZE){
        if(v[D_ACCENT]==1+id-2050)return TRUE;
        InvalidateRect(GetDlgItem(w,2049+v[D_ACCENT]),NULL,FALSE);
        v[D_ACCENT]=1+id-2050;
        InvalidateRect(GetDlgItem(w,id),NULL,FALSE);
        RefreshIcon(w,s);return TRUE;
    }else if(id==2013 || (id>=IDC_SWATCH && id<IDC_SWATCH+PALETTE_SIZE)){
        if(spec->tint)InvalidateRect(GetDlgItem(w,IDC_SWATCH+s->sample.color),NULL,FALSE);
        spec->tint=(BYTE)(id!=2013);
        if(spec->tint){
            s->sample.color=id-IDC_SWATCH;
            InvalidateRect(GetDlgItem(w,id),NULL,FALSE);
        }
        Active(w,2013,!spec->tint);
        RefreshIcon(w,s);return TRUE;
    }else switch(id){
    case 2020:case 2021:spec->mode=(BYTE)(id-2020);break;
    case 2022:
        if(spec->image){spec->mode=2;break;}
        /* Fall through to the image chooser on first use. */
    case IDC_P_IMAGE:
        if(!Art_Select(w,&s->data))return TRUE;
        break;
    case 2033:case 2034:
        v[D_BADGE]=id-2033;
        Active(w,2033,!v[D_BADGE]);Active(w,2034,v[D_BADGE]);
        RefreshIcon(w,s);return TRUE;
    case 2035:v[D_RIM]=IsDlgButtonChecked(w,id)==BST_CHECKED;break;
    case 2036:v[D_SHADOW]=IsDlgButtonChecked(w,id)==BST_CHECKED;break;
    default:return FALSE;
    }
    if(id==2035 || id==2036 || id==IDC_P_IMAGE)RefreshIcon(w,s);
    else Sync(w,s);
    return TRUE;
}

BOOL Studio_Edit(HWND owner,IconData *data,const Profile *profile,int *color,const ClaudePackage *pkg)
{
    INITCOMMONCONTROLSEX init={sizeof init,ICC_BAR_CLASSES};
    EditorState *s=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *s);
    BOOL ok;
    int *v;
    if(!s)return FALSE;
    InitCommonControlsEx(&init);
    s->pkg=pkg;s->sample=*profile;s->data=*data;
    v=s->data.spec.design.v;
    if(s->data.spec.mode==3){
        s->data.spec.mode=!v[D_MARK]?1:(v[D_MATERIAL]==1 && s->data.spec.image)?2:0;
        s->data.spec.letter=(WCHAR)v[D_LETTER];
        s->data.spec.tint=1;
    }
    {
        int extent=v[D_EXTENT],circle=v[D_BADGE]==1,rim=!extent || v[D_RIM],shadow=v[D_SHADOW]!=0;
        int bg=v[D_ACCENT];
        ZeroMemory(&s->data.spec.design,sizeof(Design));
        v[D_EXTENT]=extent?max(25,min(70,extent)):46;
        v[D_ACCENT]=bg>=1 && bg<=PALETTE_SIZE?bg:(s->data.spec.tint?PALETTE_SIZE:s->sample.color+1);
        v[D_BADGE]=circle;v[D_RIM]=rim;v[D_SHADOW]=shadow;
    }
    ok=Ui_Dialog(owner,IDD_DESIGN,Editor,(LPARAM)s)==IDOK;
    if(ok){*data=s->data;*color=s->sample.color;}
    Preview_Close(s->preview);
    HeapFree(GetProcessHeap(),0,s);
    return ok;
}
