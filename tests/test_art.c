/* Render real HICONs against a neutral surface. No profile writes or app launches. */
#include "../src/app.h"
#include <stdio.h>
#include <objbase.h>
/* Submit bursts without a window. The final image must match a synchronous
 * render even after the caller overwrites its draft buffer. */
static BOOL CheckPreview(const ClaudePackage *pkg,Profile sample)
{
    static DWORD copy[ART_SIDE*ART_SIDE],expected[96*96],actual[96*96];
    IconPreview *preview=Preview_New(NULL,pkg);
    BITMAPINFO info={0};
    LARGE_INTEGER start,end,freq;
    int i,pass;
    HDC dc=CreateCompatibleDC(NULL);
    BOOL ok=FALSE;
    if(!preview || !dc)return FALSE;
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biBitCount=32;info.bmiHeader.biPlanes=1;
    QueryPerformanceFrequency(&freq);
    for(pass=0;pass<3;pass++){
        int size=pass==2?96:64;
        HICON result=NULL;
        ICONINFO parts;
        int lines;
        const DWORD *source=sample.draftPixels;
        CopyMemory(copy,source,sizeof copy);
        sample.draftPixels=copy;
        sample.art.mode=(BYTE)pass;
        QueryPerformanceCounter(&start);
        for(i=0;i<500;i++){
            sample.color=i%PALETTE_SIZE;
            sample.art.design.v[D_EXTENT]=25+i%46;
            Preview_Request(preview,&sample,size);
        }
        QueryPerformanceCounter(&end);
        ZeroMemory(copy,sizeof copy);
        sample.draftPixels=source;
        for(i=0;i<5000 && !(result=Preview_Take(preview));i++)Sleep(1);
        if(!result)goto done;
        printf("Mode %d: queued 500 updates in %.2f ms.\n",pass,1000.*(end.QuadPart-start.QuadPart)/freq.QuadPart);
        if(!GetIconInfo(result,&parts)){DestroyIcon(result);goto done;}
        DestroyIcon(result);
        info.bmiHeader.biWidth=size;info.bmiHeader.biHeight=-size;
        lines=GetDIBits(dc,parts.hbmColor,0,(UINT)size,actual,&info,DIB_RGB_COLORS);
        DeleteObject(parts.hbmColor);DeleteObject(parts.hbmMask);
        if(lines!=size || !Icons_Bitmap(pkg,&sample,size,expected) ||
           memcmp(actual,expected,(size_t)size*size*sizeof(DWORD)))goto done;
    }
    Preview_Request(preview,&sample,128);
    ok=TRUE;
done:
    Preview_Close(preview);
    DeleteDC(dc);
    return ok;
}
int wmain(int argc, WCHAR **argv)
{
    static IconData art;
    static ClaudePackage pkg;
    Profile p = {0};
    BITMAPINFO info = {0};
    BITMAPFILEHEADER header = {0};
    DWORD *bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP image;
    HGDIOBJ old;
    FILE *file;
    int col, row, i;
    const int sizes[] = {96, 48, 32, 24, 16};
    const int tops[] = {12, 132, 198, 250, 294};
    const int width = 720, height = 328;
    g_hInst = GetModuleHandleW(NULL);
    if (FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED))) return 1;
    if (argc > 1) {
        StringCchCopyW(pkg.exe, ARRAYSIZE(pkg.exe), argv[1]);
        pkg.found = TRUE;
    }
    if (!Art_Decode(L"src\\app.ico", &art) || !art.spec.image || Art_Decode(L"src\\app.h", &art)) return 2;
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    image = CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void **)&bits,NULL,0);
    if (!image) return 3;
    old = SelectObject(dc,image);
    for (i=0;i<width*height;++i) bits[i]=0xeeeef4;
    for (col=0;col<6;++col) {
        p.color = col==5?5:col%2 ? 3 : 1;
        p.art.mode = col < 2 ? 1 : col < 4 ? 0 : 2;
        p.art.tint = (BYTE)(col==1 || col==3 || col==5);
        p.art.design.v[D_EXTENT]=col==2?42:col==3?54:48;
        p.art.design.v[D_RIM]=col==3?0:1;
        p.art.design.v[D_BADGE]=col%2;
        p.art.design.v[D_SHADOW]=col%2;
        p.art.letter = (WCHAR)(col%2 ? L'S' : L'P');
        p.draftPixels = art.pixels;
        for (row=0;row<5;++row) {
            int side = sizes[row];
            HICON icon = Icons_Create(&pkg,&p,side);
            if (!icon || !DrawIconEx(dc,60+col*120-side/2,tops[row],icon,side,side,0,NULL,DI_NORMAL)) return 4;
            DestroyIcon(icon);
        }
    }
    GdiFlush();
    {
        DWORD baseline[48*48],variant[48*48];
        static const int fields[]={D_EXTENT,D_RIM,D_SHADOW,D_BADGE,D_ACCENT};
        p.art.mode=0;
        if(!Icons_Bitmap(&pkg,&p,48,baseline))return 6;
        for(i=0;i<5;i++){
            int oldValue=p.art.design.v[fields[i]];
            p.art.design.v[fields[i]]=i? !oldValue:25;
            if(!Icons_Bitmap(&pkg,&p,48,variant) || !memcmp(variant,baseline,sizeof variant))return 7+i;
            p.art.design.v[fields[i]]=oldValue;
        }
        p.art.mode=1;
        if(!Icons_Bitmap(&pkg,&p,48,baseline))return 11;
        p.art.design.v[D_SHADOW]=0;p.art.design.v[D_RIM]=0;
        if(!Icons_Bitmap(&pkg,&p,48,variant)||memcmp(variant,baseline,sizeof variant))return 12;
    }
    if(!CheckPreview(&pkg,p))return 13;
    if (argc > 2) {
        header.bfType=0x4d42;
        header.bfOffBits=sizeof header+sizeof(BITMAPINFOHEADER);
        header.bfSize=header.bfOffBits+(DWORD)(width*height*4);
        if (_wfopen_s(&file,argv[2],L"wb") != 0) return 5;
        fwrite(&header,sizeof header,1,file);
        fwrite(&info.bmiHeader,sizeof(BITMAPINFOHEADER),1,file);
        fwrite(bits,4,(size_t)width*height,file);
        fclose(file);
    }
    SelectObject(dc,old);
    DeleteObject(image);
    DeleteDC(dc);
    CoUninitialize();
    puts("30 icons rendered; WIC decode and invalid-input checks passed.");
    return 0;
}
