#include "app.h"
#include <stdio.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <string.h>

BOOL Design_SaveJson(const WCHAR *path,const IconData *data)
{
    FILE *f;
    DWORD length=0;
    int i,ok;
    char *image=NULL;
    if(data->spec.image) {
        DWORD flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
        const BYTE *raw=(const BYTE *)data->pixels;
        if(!CryptBinaryToStringA(raw,sizeof data->pixels,flags,NULL,&length)) return FALSE;
        image=HeapAlloc(GetProcessHeap(),0,length);
        if(!image || !CryptBinaryToStringA(raw,sizeof data->pixels,flags,image,&length)) {
            if(image) HeapFree(GetProcessHeap(),0,image);
            return FALSE;
        }
    }
    if(_wfopen_s(&f,path,L"wb")) { if(image) HeapFree(GetProcessHeap(),0,image); return FALSE; }
    fprintf(f,"{\n  \"studio\": 1,\n  \"locksLow\": %lu,\n  \"locksHigh\": %lu,\n",
            (DWORD)data->spec.design.locks,(DWORD)(data->spec.design.locks>>32));
    for(i=0;i<D_COUNT;i++) fprintf(f,"  \"%s\": %d,\n",g_spec[i].key,data->spec.design.v[i]);
    fprintf(f,"  \"overlayBGRA144\": \"%s\"\n}\n",image?image:"");
    if(image) HeapFree(GetProcessHeap(),0,image);
    ok=!ferror(f);
    return fclose(f)==0 && ok;
}
static BOOL number(const char *json,DWORD length,const char *key,LONGLONG *out)
{
    const char *s;
    size_t n;
    ULONGLONG value;
    BOOL negative;
    if(!Core_JsonMember(json,length,key,&s,&n)||!n) return FALSE;
    negative=*s=='-';
    if(!Core_JsonNumber(s+negative,n-(size_t)negative,&value)||value>0xffffffffu) return FALSE;
    *out=negative?-(LONGLONG)value:(LONGLONG)value;
    return TRUE;
}
BOOL Design_LoadJson(const WCHAR *path,IconData *data)
{
    DWORD length,bytes=sizeof data->pixels;
    char *json=Util_ReadFile(path,200000,FALSE,&length);
    IconData *tmp=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *tmp);
    LONGLONG value,lo,hi;
    const char *raw;
    size_t n;
    BOOL ok=FALSE;
    int i;
    if(!json||!tmp||!number(json,length,"studio",&value)||value!=1 ||
       !number(json,length,"locksLow",&lo)||lo<0||!number(json,length,"locksHigh",&hi)||hi<0) goto done;
    tmp->spec.design.locks=((ULONGLONG)hi<<32)|(ULONGLONG)lo;
    tmp->spec.mode=3;
    for(i=0;i<D_COUNT;i++) {
        if(!number(json,length,g_spec[i].key,&value)||value<g_spec[i].low||value>g_spec[i].high) goto done;
        tmp->spec.design.v[i]=(int)value;
    }
    if(!Core_JsonMember(json,length,"overlayBGRA144",&raw,&n)||n<2||raw[0]!='"'||raw[n-1]!='"') goto done;
    if(n>2) {
        DWORD hash=2166136261u;
        if(!CryptStringToBinaryA(raw+1,(DWORD)n-2,CRYPT_STRING_BASE64,(BYTE *)tmp->pixels,&bytes,NULL,NULL) ||
            bytes!=sizeof tmp->pixels) goto done;
        for(i=0;i<ART_SIDE*ART_SIDE;i++) hash=(hash^tmp->pixels[i])*16777619u;
        tmp->spec.image=hash?hash:1;
    }
    *data=*tmp; ok=TRUE;
done:
    if(tmp) HeapFree(GetProcessHeap(),0,tmp);
    if(json) HeapFree(GetProcessHeap(),0,json);
    return ok;
}

static BOOL png(const WCHAR *path,DWORD *pixels,UINT side)
{
    IWICImagingFactory *factory=NULL;
    IWICBitmapEncoder *encoder=NULL;
    IWICBitmapFrameEncode *frame=NULL;
    IWICStream *stream=NULL;
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
    BOOL ok=FALSE;
    if(SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void **)&factory)) &&
       SUCCEEDED(IWICImagingFactory_CreateStream(factory,&stream)) &&
       SUCCEEDED(IWICStream_InitializeFromFilename(stream,path,GENERIC_WRITE)) &&
       SUCCEEDED(IWICImagingFactory_CreateEncoder(factory,&GUID_ContainerFormatPng,NULL,&encoder)) &&
       SUCCEEDED(IWICBitmapEncoder_Initialize(encoder,(IStream *)stream,WICBitmapEncoderNoCache)) &&
       SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(encoder,&frame,NULL)) &&
       SUCCEEDED(IWICBitmapFrameEncode_Initialize(frame,NULL)) &&
       SUCCEEDED(IWICBitmapFrameEncode_SetSize(frame,side,side)) &&
       SUCCEEDED(IWICBitmapFrameEncode_SetPixelFormat(frame,&format)) && IsEqualGUID(&format,&GUID_WICPixelFormat32bppBGRA) &&
       SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frame,side,side*4,side*side*4,(BYTE *)pixels)) &&
       SUCCEEDED(IWICBitmapFrameEncode_Commit(frame)) && SUCCEEDED(IWICBitmapEncoder_Commit(encoder))) ok=TRUE;
    if(frame) IWICBitmapFrameEncode_Release(frame);
    if(encoder) IWICBitmapEncoder_Release(encoder);
    if(stream) IWICStream_Release(stream);
    if(factory) IWICImagingFactory_Release(factory);
    return ok;
}
/* Horizontal runs preserve every effect including imported images without external references. */
static BOOL svg(const WCHAR *path,const DWORD *pixels,int side)
{
    FILE *f;
    int x,y,ok;
    if(_wfopen_s(&f,path,L"wb")) return FALSE;
    fprintf(f,"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %d %d\" shape-rendering=\"crispEdges\">\n",side,side);
    for(y=0;y<side;y++) for(x=0;x<side;) {
        int start=x;
        DWORD c=pixels[y*side+x++];
        while(x<side && pixels[y*side+x]==c) ++x;
        if(c>>24) fprintf(f,"<path fill=\"#%06lx\" opacity=\"0.%04lu\" d=\"M%d %dh%dv1H%dz\"/>\n",
                           c&0xffffff,((c>>24)*9999+127)/255,start,y,x-start,start);
    }
    fputs("</svg>\n",f); ok=!ferror(f);
    return fclose(f)==0 && ok;
}
BOOL Design_Export(const WCHAR *path,int format,const Profile *p,const ClaudePackage *pkg)
{
    int size=format==1?512:256;
    DWORD *pixels;
    BOOL ok;
    if(format==3) return Icons_ExportIco(path,pkg,p);
    pixels=HeapAlloc(GetProcessHeap(),0,(size_t)size*size*sizeof(DWORD));
    if(!pixels) return FALSE;
    ok=Icons_Bitmap(pkg,p,size,pixels) && (format==1?png(path,pixels,(UINT)size):svg(path,pixels,size));
    HeapFree(GetProcessHeap(),0,pixels);
    return ok;
}
