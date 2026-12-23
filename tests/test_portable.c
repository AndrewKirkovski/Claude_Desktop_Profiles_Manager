/* Exercise handler registration without touching the registry or Explorer. */
#include "../src/app.h"
#include <shlobj.h>
#include <stdio.h>
static unsigned seen;
static BOOL Capture(HKEY root,const WCHAR *key,const WCHAR *name,const WCHAR *value,BOOL *changed)
{
    (void)changed;
    if(root!=HKEY_CURRENT_USER || wcsstr(key,L"UserChoice"))return FALSE;
    if(!wcscmp(key,REG_PROGID L"\\shell\\open\\command") && !name &&
       !wcscmp(value,L"\"D:\\My Tools\\ClaudeStudio.exe\" --url \"%1\""))seen|=1;
    if(!wcscmp(key,REG_REGISTERED) && name && !wcscmp(name,L"Claude Studio Portable") &&
       !wcscmp(value,REG_CAPABILITIES))seen|=2;
    if(!wcscmp(key,REG_CAPABILITIES L"\\URLAssociations") && name && !wcscmp(name,L"claude") &&
       !wcscmp(value,L"ClaudeStudioPortable.Url"))seen|=4;
    return TRUE;
}
static BOOL Exists(HKEY root,const WCHAR *key,const WCHAR *name)
{
    (void)root;(void)key;(void)name;
    return TRUE;
}
#define Util_RegSetStringIfDifferent Capture
#define Util_RegValueExists Exists
#define Handler_Register TestRegister
#define Handler_AskUser TestAsk
#define Handler_Unregister TestUnregister
#define Handler_UserChoice TestChoice
#include "../src/handler.c"
int main(void)
{
    WCHAR path[MAX_PATH],self[MAX_PATH];
    if(!Util_InstallExe(path,ARRAYSIZE(path)) || !Util_SelfExe(self,ARRAYSIZE(self)) || wcscmp(path,self))return 1;
    if(!TestRegister(L"D:\\My Tools\\ClaudeStudio.exe") || seen!=7)return 2;
    puts("Portable handler: executable path, quoted URL, app identity and protocol mapping passed.");
    return 0;
}
