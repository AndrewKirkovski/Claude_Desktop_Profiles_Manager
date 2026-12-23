/* Paint production rows and tiles to memory only. No desktop DC or HWND. */
static BOOL PaintFixture(Profile *profile,const ClaudePackage *pkg,Design *base,int dpi)
{
    static const WCHAR *names[]={L"Personal",L"Work",L"Sandbox"};
    (void)base;
    HDC dc=CreateCompatibleDC(NULL);
    BITMAPINFO info={0};
    BITMAPFILEHEADER file={0};
    void *pixels=NULL;
    HBITMAP image;
    HGDIOBJ old;
    FILE *stream=NULL;
    WCHAR path[80];
    int i,scale=dpi/96;
    RECT canvas={0,0,1040*scale,244*scale};
    BOOL ok=FALSE;
    if(!dc)return FALSE;
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=canvas.right;
    info.bmiHeader.biHeight=-canvas.bottom;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,NULL,0);
    if(!image){DeleteDC(dc);return FALSE;}
    old=SelectObject(dc,image);
    /* The real dialog and its statics must use the same brush as every
     * custom button, including the corners outside its rounded outline. */
    {
        HBRUSH bg=(HBRUSH)Theme_CtlColor(WM_CTLCOLORDLG,(WPARAM)dc,0,0);
        HBRUSH label=(HBRUSH)Theme_CtlColor(WM_CTLCOLORSTATIC,(WPARAM)dc,0,0);
        HIGHCONTRASTW contrast={sizeof contrast};
        SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof contrast,&contrast,0);
        if(!(contrast.dwFlags&HCF_HIGHCONTRASTON) && (bg!=Theme_Brush(THEME_FACE)||label!=bg))goto done;
        FillRect(dc,&canvas,bg?bg:Theme_Brush(THEME_FACE));
        if(bg && GetPixel(dc,0,0)!=Theme_Color(THEME_FACE))goto done;
    }
    for(i=0;i<3;i++){
        HICON icon;
        RECT row={12*scale,(14+72*i)*scale,584*scale,(86+72*i)*scale};
        RECT tile={(602+i*140)*scale,40*scale,(742+i*140)*scale,204*scale};
        ZeroMemory(&profile->art,sizeof profile->art);
        profile->art.mode=i==2?1:0;
        profile->art.tint=i!=0;
        profile->art.letter=names[i][0];
        profile->color=i==1?3:5;
        profile->art.design.v[D_EXTENT]=46;
        profile->art.design.v[D_RIM]=1;
        profile->art.design.v[D_ACCENT]=i?2:5;
        profile->art.design.v[D_BADGE]=i==1;
        icon=Icons_Create(pkg,profile,58*scale);
        if(!icon)goto done;
        Theme_ProfileCard(dc,row,dpi,icon,names[i],i?L"":L"Default",i!=2,i==1,FALSE,TRUE);
        Theme_PickerCard(dc,tile,dpi,icon,names[i],i+1,i==1,i==1);
        DestroyIcon(icon);
    }
    GdiFlush();
    file.bfType=0x4d42;
    file.bfOffBits=sizeof file+sizeof info.bmiHeader;
    file.bfSize=file.bfOffBits+(DWORD)(canvas.right*canvas.bottom*4);
    StringCchPrintfW(path,ARRAYSIZE(path),L"build\\test\\native-%d.bmp",dpi);
    if(!_wfopen_s(&stream,path,L"wb") && stream){
        ok=fwrite(&file,sizeof file,1,stream)==1 && fwrite(&info.bmiHeader,sizeof info.bmiHeader,1,stream)==1 &&
            fwrite(pixels,file.bfSize-file.bfOffBits,1,stream)==1;
        fclose(stream);
    }
done:
    SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);
    return ok;
}
