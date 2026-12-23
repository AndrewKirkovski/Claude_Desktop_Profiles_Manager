/* No UI, shell, account, registry or taskbar changes. Files live under build/test. */
#include "../src/app.h"
#include <stdio.h>
#include <objbase.h>
#include <string.h>
#define CHECK(e) do {if(!(e)){fprintf(stderr,"Failure at line %d: %s\n",__LINE__,#e); return 1;} ++checks;}while(0)
static IconData a,b;
static DWORD src[128*128], pix[576], previous[576];
static BYTE mask[ART_SIDE*ART_SIDE];
#include "paint.inc"
int wmain(int argc,WCHAR **argv)
{
    Profile p={0};
    ClaudePackage pkg={0};
    int i,j,n,checks=0,scores[12];
    Design options[12],d;
    WCHAR path[MAX_PATH];
    g_hInst=GetModuleHandleW(NULL);
    CHECK(SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)));
    if(argc>1){
        StringCchCopyW(pkg.exe,ARRAYSIZE(pkg.exe),argv[1]);pkg.found=TRUE;
        CHECK(Icons_Source(&pkg,src));
    }
    for(i=0;i<9;i++){
        CHECK(Core_PickerIndex((UINT)('1'+i),9,FALSE)==i);
        CHECK(Core_PickerIndex((UINT)(VK_NUMPAD1+i),9,FALSE)==i);
        CHECK(Core_PickerIndex((UINT)('1'+i),9,TRUE)<0);
        CHECK(Core_PickerIndex((UINT)('1'+i),i,FALSE)<0);
    }
    CHECK(Core_PickerIndex('0',9,FALSE)<0 && Core_PickerIndex('A',9,FALSE)<0);
    Design_Default(&d);
    CHECK(Design_Valid(&d));
    for(i=0;i<D_COUNT;i++){
        Design changed=d;
        changed.v[i]=g_spec[i].high+1;CHECK(!Design_Valid(&changed));
        d.locks=1ULL<<i;
        for(j=0;j<20;j++){
            Design_Variant(&changed,&d,(DWORD)(j+117),j%2);
            CHECK(Design_Valid(&changed)&&changed.v[i]==d.v[i]&&changed.locks==d.locks);
        }
    }
    d.locks=0;Icons_Mask(L'P',mask);
    Design_Render(&d,24,previous,NULL,NULL,mask);
    n=Design_Rank(&d,71,NULL,NULL,mask,previous,1,options,scores);
    CHECK(n==12);
    for(i=1;i<n;i++) CHECK(scores[i]<=scores[i-1]);
    d.locks=~0ULL;
    CHECK(!Design_Rank(&d,34,NULL,NULL,mask,previous,1,options,scores));
    d.locks=0;
    CHECK(Art_Decode(L"src\\app.ico",&a));
    a.spec.mode=3;
    a.spec.design=d;
    a.spec.design.v[D_TWIST]=-61;
    a.spec.design.v[D_MATERIAL]=1;
    a.spec.design.locks=0x8000000000000001ULL;
    CHECK(Design_SaveJson(L"build\\test\\studio.json",&a));
    CHECK(Design_LoadJson(L"build\\test\\studio.json",&b));
    CHECK(!memcmp(&a.spec.design,&b.spec.design,sizeof(Design))&&!memcmp(a.pixels,b.pixels,sizeof a.pixels));
    CHECK(!Design_LoadJson(L"src\\app.h",&b));
    StringCchCopyW(p.name,ARRAYSIZE(p.name),L"Work");
    p.art=a.spec;p.draftPixels=a.pixels;
    CHECK(Design_Export(L"build\\test\\studio.ico",3,&p,&pkg));
    CHECK(Design_Export(L"build\\test\\studio.svg",2,&p,&pkg));
    CHECK(Design_Export(L"build\\test\\studio.png",1,&p,&pkg));
    CHECK(Art_Decode(L"build\\test\\studio.png",&b));
    for(i=0;i<24;i++) {
        Design_Variant(&p.art.design,&d,(DWORD)i,TRUE);
        CHECK(Design_Valid(&p.art.design));
        CHECK(Icons_Bitmap(&pkg,&p,24,pix));
        if(argc>1){
            StringCchPrintfW(path,ARRAYSIZE(path),L"build\\test\\preset%02d.png",i);
            CHECK(Design_Export(path,1,&p,&pkg));
        }
    }
    for(i=0;i<D_COUNT;i++) {
        Design changed=d;
        changed.v[i]=g_spec[i].high;
        Design_Render(&changed,24,pix,NULL,a.pixels,mask);
    }
    Theme_Init();
    CHECK(PaintFixture(&p,&pkg,&d,96));
    CHECK(PaintFixture(&p,&pkg,&d,192));
    printf("Design checks passed: %d\n",checks);
    CoUninitialize();return 0;
}
