/* Shared paint primitives. Coordinates are physical pixels except for type sizes. */
#define DIP(n) MulDiv((n),dpi,96)
static COLORREF Accent(void)
{
    return g_highContrast ? GetSysColor(COLOR_HIGHLIGHT) : g_dark ? RGB(164,196,255) : RGB(36,76,182);
}
static COLORREF Surface(BOOL active)
{
    if(g_highContrast) return GetSysColor(active?COLOR_HIGHLIGHT:COLOR_WINDOW);
    return active ? (g_dark?RGB(40,54,86):RGB(232,240,255)) :
                    (g_dark?RGB(34,41,56):RGB(246,248,252));
}
static COLORREF Edge(void)
{
    return g_highContrast?GetSysColor(COLOR_WINDOWTEXT):g_dark?RGB(70,80,100):RGB(214,221,233);
}
static void TypeLine(HDC dc,RECT r,int dpi,int size,int weight,COLORREF color,UINT align,const WCHAR *text,BOOL symbol)
{
    HFONT font=CreateFontW(-DIP(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,symbol?L"Segoe MDL2 Assets":L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,font);
    int mode=SetBkMode(dc,TRANSPARENT);
    COLORREF saved=SetTextColor(dc,color);
    DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|align);
    SetTextColor(dc,saved);SetBkMode(dc,mode);
    SelectObject(dc,old);DeleteObject(font);
}
void Theme_ProfileCard(HDC dc,RECT r,int dpi,HICON icon,const WCHAR *name,const WCHAR *role,
                       BOOL running,BOOL active,BOOL focus,BOOL enabled)
{
    RECT b=r;
    int y=(r.top+r.bottom)/2, side=DIP(40);
    int status=min(r.left+(r.right-r.left)/2,r.right-DIP(260));
    BOOL highlighted=active || focus;
    COLORREF ink=Theme_Color(THEME_TEXT), muted=Theme_Color(THEME_MUTED), action=Accent();
    FillSolid(dc,&r,Theme_Color(THEME_FIELD));
    InflateRect(&b,-DIP(2),-DIP(2));
    if(highlighted)RoundedBox(dc,&b,DIP(9),Surface(TRUE),Accent(),focus?DIP(1):0);
    if(highlighted && g_highContrast)ink=muted=action=GetSysColor(COLOR_HIGHLIGHTTEXT);
    if(icon)DrawIconEx(dc,r.left+DIP(12),y-side/2,icon,side,side,0,NULL,DI_NORMAL);
    b=r;
    b.left+=DIP(64);
    b.right=status-DIP(10);
    if(*role){b.top=y-DIP(22);b.bottom=y+DIP(1);}
    TypeLine(dc,b,dpi,16,600,ink,DT_NOPREFIX,name,FALSE);
    if(*role){
        b.top=y+DIP(1);b.bottom=y+DIP(21);
        TypeLine(dc,b,dpi,12,400,muted,DT_NOPREFIX,role,FALSE);
    }
    SetRect(&b,status,y-DIP(3),status+DIP(6),y+DIP(3));
    RoundedBox(dc,&b,DIP(3),running&&!g_highContrast?RGB(19,155,111):muted,0,0);
    SetRect(&b,status+DIP(13),r.top,r.right-DIP(150),r.bottom);
    TypeLine(dc,b,dpi,13,400,muted,DT_NOPREFIX,running?TR(L"Running"):TR(L"Closed"),FALSE);

    /* Keep this aligned with NM_CLICK. An invisible Open target made a
     * click on seemingly blank space launch an unselected profile. */
    if(enabled){
        SetRect(&b,r.right-DIP(146),y-DIP(16),r.right-DIP(54),y+DIP(16));
        if(highlighted && !g_highContrast) RoundedBox(dc,&b,DIP(7),Theme_Color(THEME_FIELD),Edge(),DIP(1));
        b.right-=DIP(24);b.left+=DIP(3);
        TypeLine(dc,b,dpi,13,600,action,DT_CENTER|DT_HIDEPREFIX,TR(L"&Open"),FALSE);
        b.left=b.right-DIP(2);b.right=r.right-DIP(62);
        TypeLine(dc,b,dpi,13,400,action,DT_CENTER,Localize_IsRTL()?L"\xE72B":L"\xE72A",TRUE);
    }
    SetRect(&b,r.right-DIP(54),r.top,r.right-DIP(2),r.bottom);
    TypeLine(dc,b,dpi,17,400,ink,DT_CENTER,L"\xE712",TRUE);
}
static BOOL ProfileRow(HWND list,HDC dc,int index)
{
    RECT r,client;
    LVITEMW item={0};
    WCHAR text[256],role[160],*status;
    HIMAGELIST images=ListView_GetImageList(list,LVSIL_SMALL);
    HICON icon;
    UINT state=ListView_GetItemState(list,index,LVIS_SELECTED|LVIS_FOCUSED);
    item.mask=LVIF_IMAGE;item.iItem=index;
    if(!ListView_GetItem(list,&item)||!ListView_GetItemRect(list,index,&r,LVIR_BOUNDS))return FALSE;
    GetClientRect(list,&client);r.right=client.right;
    ListView_GetItemText(list,index,0,text,ARRAYSIZE(text));
    ListView_GetItemText(list,index,1,role,ARRAYSIZE(role));
    status=wcsrchr(text,L'\t');if(status)*status++=0;
    icon=images && item.iImage>=0 ?ImageList_GetIcon(images,item.iImage,ILD_TRANSPARENT):NULL;
    Theme_ProfileCard(dc,r,(int)GetDpiForWindow(list),icon,text,role,status && !wcscmp(status,TR(L"Running")),
        (state&LVIS_SELECTED)||ListView_GetHotItem(list)==index,
        (state&LVIS_FOCUSED)&&GetFocus()==list&&ShowsFocusCues(list),GetPropW(list,L"StudioCanOpen")!=NULL);
    if(icon)DestroyIcon(icon);
    return TRUE;
}
void Theme_PickerCard(HDC dc,RECT r,int dpi,HICON icon,const WCHAR *name,int key,BOOL hot,BOOL focus)
{
    RECT b=r;
    int x=(r.left+r.right)/2,h=r.bottom-r.top;
    int keyHeight=min(DIP(24),h/5),gap=min(DIP(12),h/12);
    int keyTop=r.bottom-gap-keyHeight;
    int side=min(min(DIP(58),r.right-r.left-2*gap),max(1,keyTop-r.top-DIP(24)-2*gap));
    int iconTop=r.top+gap+(keyTop-r.top-2*gap-DIP(24)-side)/2;
    WCHAR number[4];
    COLORREF ink=hot && g_highContrast?GetSysColor(COLOR_HIGHLIGHTTEXT):Theme_Color(THEME_TEXT);
    FillSolid(dc,&r,Theme_Color(THEME_FACE));
    InflateRect(&b,-DIP(2),-DIP(2));
    RoundedBox(dc,&b,DIP(11),Surface(hot),focus?Accent():Edge(),DIP(focus?2:1));
    if(icon && side>0)DrawIconEx(dc,x-side/2,iconTop,icon,side,side,0,NULL,DI_NORMAL);
    b.left+=DIP(5);b.right-=DIP(5);b.top=iconTop+side;b.bottom=keyTop;
    TypeLine(dc,b,dpi,15,600,ink,DT_CENTER|DT_NOPREFIX,name,FALSE);
    StringCchPrintfW(number,ARRAYSIZE(number),L"%d",key);
    SetRect(&b,x-DIP(14),keyTop,x+DIP(14),keyTop+keyHeight);
    RoundedBox(dc,&b,DIP(5),focus?Accent():Theme_Color(THEME_FACE),focus?Accent():Edge(),DIP(1));
    TypeLine(dc,b,dpi,13,600,focus?(g_highContrast?GetSysColor(COLOR_HIGHLIGHTTEXT):Theme_Color(THEME_FACE)):Theme_Color(THEME_TEXT),DT_CENTER,number,FALSE);
}
void Theme_Heading(const DRAWITEMSTRUCT *item,BOOL link)
{
    WCHAR text[180];
    int dpi=(int)GetDpiForWindow(item->hwndItem);
    RECT r=item->rcItem;
    GetWindowTextW(item->hwndItem,text,ARRAYSIZE(text));
    FillSolid(item->hDC,&r,Theme_Color(THEME_FACE));
    if(link){
        RECT glyph=r;glyph.right=DIP(24);
        TypeLine(item->hDC,glyph,dpi,19,400,Accent(),DT_CENTER,L"\xE71B",TRUE);
        r.left+=DIP(33);
    }
    TypeLine(item->hDC,r,dpi,link?19:22,600,Theme_Color(THEME_TEXT),DT_NOPREFIX,text,FALSE);
}
static LRESULT ModernButton(const NMCUSTOMDRAW *draw,BOOL lock)
{
    HWND w=draw->hdr.hwndFrom,parent=GetParent(w);
    int id=GetDlgCtrlID(w),dpi=(int)GetDpiForWindow(w);
    BOOL main=GetDlgItem(parent,IDC_LIST)!=NULL,disabled=!IsWindowEnabled(w);
    BOOL checked=(lock && SendMessageW(w,BM_GETCHECK,0,0)==BST_CHECKED) || GetPropW(w,L"StudioActive");
    int color=(int)(INT_PTR)GetPropW(w,L"StudioColor")-1;
    BOOL hot=(draw->uItemState&(CDIS_HOT|CDIS_SELECTED))!=0,focus=GetFocus()==w;
    BOOL confirmation=GetDlgItem(parent,IDC_M_TEXT)!=NULL || GetDlgItem(parent,IDC_U_KEEP)!=NULL;
    int primaryId=confirmation && LOWORD(SendMessageW(parent,DM_GETDEFID,0,0))==IDCANCEL?IDCANCEL:IDOK;
    BOOL primary=(id==primaryId)&&!disabled;
    WCHAR text[160];
    RECT r=draw->rc;
    COLORREF ink=disabled?Theme_Color(THEME_MUTED):primary?Theme_Color(THEME_FACE):checked?Accent():Theme_Color(THEME_TEXT);
    const WCHAR *symbol=lock?(checked?L"\xE72E":L"\xE785"):main&&id==IDC_LANGUAGE?L"\xE713":
        main&&id==IDC_SESSIONS&&!SessionsView_Shown()?L"\xE81C":NULL;
    if(draw->dwDrawStage!=CDDS_PREPAINT)return CDRF_DODEFAULT;
    FillSolid(draw->hdc,&r,Theme_Color(THEME_FACE));
    InflateRect(&r,-1,-1);
    if(GetDlgItem(parent,2012) && ((id>=2020 && id<=2022) || id==2033 || id==2034 || id==2013)){
        if(checked || hot || focus)
            RoundedBox(draw->hdc,&r,DIP(6),Surface(checked),focus?Accent():Edge(),focus?DIP(1):0);
        GetWindowTextW(w,text,ARRAYSIZE(text));
        TypeLine(draw->hdc,r,dpi,13,checked?600:400,checked?Accent():Theme_Color(THEME_TEXT),DT_CENTER|DT_HIDEPREFIX,text,FALSE);
        return CDRF_SKIPDEFAULT;
    }
    if(id==IDCANCEL && !primary && !hot && !focus && !main){
        GetWindowTextW(w,text,ARRAYSIZE(text));
        TypeLine(draw->hdc,r,dpi,13,400,ink,DT_CENTER|DT_HIDEPREFIX,text,FALSE);
        return CDRF_SKIPDEFAULT;
    }
    if(!(main && symbol && !hot && !focus) && !(lock && !checked && !hot && !focus))
        RoundedBox(draw->hdc,&r,min(DIP(8),(r.bottom-r.top)/3),
        primary?(hot?(g_dark?RGB(204,222,255):RGB(25,57,145)):Accent()):Surface(hot||checked),
        focus?(primary?Theme_Color(THEME_TEXT):Accent()):hot?Accent():primary?Accent():Edge(),DIP(focus?2:1));
    if(color>=0){
        InflateRect(&r,-DIP(4),-DIP(4));
        RoundedBox(draw->hdc,&r,DIP(4),RGB(GetBValue(color),GetGValue(color),GetRValue(color)),Edge(),1);
        return CDRF_SKIPDEFAULT;
    }
    GetWindowTextW(w,text,ARRAYSIZE(text));
    if(main&&id==IDC_NEW){
        RECT plus=r;plus.left+=DIP(6);plus.right=plus.left+DIP(22);
        TypeLine(draw->hdc,plus,dpi,13,400,ink,DT_CENTER,L"\xE710",TRUE);
        r.left+=DIP(22);
    }
    TypeLine(draw->hdc,r,dpi,symbol?(lock?14:16):13,symbol?400:600,ink,DT_CENTER|DT_HIDEPREFIX,symbol?symbol:text,symbol!=NULL);
    return CDRF_SKIPDEFAULT;
}
void Theme_Swatch(DRAWITEMSTRUCT *item,int index,int selected)
{
    HDC dc=item->hDC;
    int dpi=(int)GetDpiForWindow(item->hwndItem),c=Icons_DesignColor(index);
    RECT r=item->rcItem;
    int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
    BOOL on=selected==index && !(item->itemState&ODS_DISABLED);
    BOOL focus=(item->itemState&(ODS_FOCUS|ODS_NOFOCUSRECT))==ODS_FOCUS;
    BOOL hot=Theme_TileHot(item->hwndItem);
    COLORREF color=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
    int radius=min(x-r.left,y-r.top)-DIP(hot||on?2:3);
    FillSolid(dc,&r,Theme_Color(THEME_FACE));
    /* Odd diameter gives the antialiased path a single center. No outer
     * selection ring. A separate small underline follows keyboard focus. */
    SetRect(&r,x-radius,y-radius,x+radius+1,y+radius+1);
    RoundedBox(dc,&r,radius,(item->itemState&ODS_DISABLED)?Edge():color,0,0);
    if(on)TypeLine(dc,r,dpi,12,600,RGB(255,255,255),DT_CENTER,L"\xE73E",TRUE);
    if(focus){
        int bottom=item->rcItem.bottom;
        SetRect(&r,x-DIP(4),bottom-DIP(1),x+DIP(4),bottom);
        FillSolid(dc,&r,Theme_Color(THEME_TEXT));
    }
}
#undef DIP

BOOL Theme_TileHot(HWND w){return GetPropW(w,L"StudioTileHot")!=NULL;}
static LRESULT CALLBACK TileMotion(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR context)
{
    (void)context;
    if(msg==WM_GETDLGCODE || msg==WM_KEYDOWN){
        int key=GetDlgCtrlID(w),base=(key>=2050 && key<2050+PALETTE_SIZE)?2050:IDC_SWATCH;
        if(key>=base && key<base+PALETTE_SIZE){
            if(msg==WM_GETDLGCODE)return DefSubclassProc(w,msg,wp,lp)|DLGC_WANTARROWS;
            if(wp==VK_LEFT || wp==VK_RIGHT){
                int direction=(wp==VK_RIGHT?1:-1)*(Localize_IsRTL()?-1:1);
                HWND next=GetDlgItem(GetParent(w),base+(key-base+PALETTE_SIZE+direction)%PALETTE_SIZE);
                if(next && IsWindowEnabled(next)){
                    SetFocus(next);
                    SendMessageW(next,BM_CLICK,0,0);
                }
                return 0;
            }
        }
    }
    if(msg==WM_MOUSEMOVE && !Theme_TileHot(w)){
        TRACKMOUSEEVENT track={sizeof track,TME_LEAVE,w,0};
        if(TrackMouseEvent(&track)){
            SetPropW(w,L"StudioTileHot",(HANDLE)(INT_PTR)1);
            InvalidateRect(w,NULL,FALSE);
        }
    }
    if(msg==WM_MOUSELEAVE || msg==WM_NCDESTROY){
        RemovePropW(w,L"StudioTileHot");
        if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,TileMotion,id);
        else InvalidateRect(w,NULL,FALSE);
    }
    return DefSubclassProc(w,msg,wp,lp);
}
void Theme_TrackTile(HWND w){SetWindowSubclass(w,TileMotion,1,0);}
