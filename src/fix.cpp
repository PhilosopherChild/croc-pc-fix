#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "video.h"

// The 1997 game's data, key maps, saves and preferences are relative paths.
// Set the directory at process startup, before the game opens any of them.
BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        WCHAR path[MAX_PATH];
        DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!n||n>=MAX_PATH)return FALSE;
        WCHAR *slash=wcsrchr(path,L'\\');
        if(!slash)return FALSE;
        slash[1]=0;
        if(!SetCurrentDirectoryW(path))return FALSE;
    }
    return TRUE;
}
static const char ini[]=".\\CrocPlay.ini";
static HKEY local=(HKEY)&local;
static WNDPROC gameProc;
void padMovie(HWND win);
static const UINT_PTR padTimer=0xC10C;
static bool borderless=false;
static WINDOWPLACEMENT saved={sizeof(WINDOWPLACEMENT)};
static void toggleBorderless(HWND w){
    if(!borderless){
        MONITORINFO mon={sizeof(MONITORINFO)};
        if(!GetWindowPlacement(w,&saved)||
           !GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&mon))return;
        RECT r=mon.rcMonitor;
        if(IsZoomed(w))ShowWindow(w,SW_RESTORE);
        SetWindowLongW(w,GWL_STYLE,WS_VISIBLE|WS_POPUP);
        SetWindowPos(w,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }else{
        SetWindowLongW(w,GWL_STYLE,WS_VISIBLE|WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(w,&saved);
        SetWindowPos(w,NULL,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
    }
    borderless=!borderless;
}
static LRESULT CALLBACK windowProc(HWND w,UINT msg,WPARAM key,LPARAM param){
    if(msg==WM_TIMER && key==padTimer){padMovie(w);return 0;}
    if(msg==WM_DESTROY)KillTimer(w,padTimer);
    if(msg==WM_KEYDOWN && key==VK_F11){
        if(!(param&(1L<<30)))toggleBorderless(w);
        return 0;
    }
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(w,&ps);
        FillRect(dc,&ps.rcPaint,(HBRUSH)GetStockObject(BLACK_BRUSH));
        paintFrame(dc);
        EndPaint(w,&ps);
        return 0;
    }
    if(msg==WM_SIZE)InvalidateRect(w,nullptr,FALSE);
    if(msg==WM_SETCURSOR && LOWORD(param)!=HTCLIENT)
        return DefWindowProcA(w,msg,key,param);
    return CallWindowProcA(gameProc,w,msg,key,param);
}
extern "C" {
// BRender asks for DDRAW by name and then looks up DirectDrawCreate.
// Direct it to our private implementation, only inside the patched EXE.
HMODULE WINAPI Library(LPCSTR name){
    if(!_stricmp(name,"DDRAW")){
        HMODULE module=nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCSTR)&GameDraw,&module);
        return module;
    }
    return LoadLibraryA(name);
}
int WINAPI GameCaps(HDC dc,int index){
    if(index==SIZEPALETTE||index==NUMCOLORS)return 256;
    if(index==NUMRESERVED)return 2;
    return GetDeviceCaps(dc,index);
}
UINT WINAPI InitialColors(HDC,UINT first,UINT n,LPPALETTEENTRY p){
    if(p)for(UINT i=0;i<n;i++){
        BYTE a=(BYTE)(first+i);
        p[i]={a,a,a,0};
    }
    return n;
}
HWND WINAPI LocalWindow(DWORD ex,LPCSTR cls,LPCSTR title,DWORD style,int x,int y,int w,int h,HWND parent,HMENU menu,HINSTANCE inst,LPVOID param){
    if(IS_INTRESOURCE(cls)||strcmp(cls,"CrocClass")!=0)
        return CreateWindowExA(ex,cls,title,style,x,y,w,h,parent,menu,inst,param);
    SetProcessDPIAware();
    RECT work={};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int wide=work.right-work.left,high=work.bottom-work.top;
    int unit=min(240,min((wide-48)/4,(high-100)/3));
    if(unit<80)unit=80;
    RECT client={0,0,unit*4,unit*3};
    style=WS_OVERLAPPEDWINDOW|(style&WS_VISIBLE);
    AdjustWindowRectEx(&client,style,FALSE,0);
    w=client.right-client.left;h=client.bottom-client.top;
    x=work.left+(wide-w)/2;y=work.top+(high-h)/2;
    HWND win=CreateWindowExA(0,cls,title,style,x,y,w,h,parent,menu,inst,param);
    if(win){
        gameWindow=win;
        gameProc=(WNDPROC)SetWindowLongPtrA(win,GWLP_WNDPROC,(LONG_PTR)windowProc);
        SetTimer(win,padTimer,30,nullptr);
    }
    return win;
}

// Install information and per-game preferences. BRender's own read-only
// settings lookups retain their original Windows provider.
LSTATUS WINAPI LocalOpen(HKEY root,LPCSTR key,DWORD,LPSTR,DWORD,REGSAM,LPSECURITY_ATTRIBUTES,PHKEY out,LPDWORD how){
    if(root!=HKEY_LOCAL_MACHINE || !key || _stricmp(key,"Software\\Argonaut Software\\Croc"))return ERROR_FILE_NOT_FOUND;
    *out=local;
    if(how)*how=REG_OPENED_EXISTING_KEY;
    return ERROR_SUCCESS;
}
LSTATUS WINAPI LocalQuery(HKEY key,LPCSTR name,LPDWORD reserved,LPDWORD type,LPBYTE data,LPDWORD length){
    if(key!=local)return RegQueryValueExA(key,name,reserved,type,data,length);
    char buf[512]={};
    DWORD val=0,kind=REG_DWORD,need=4;
    const void *ptr=&val;
    if(!_stricmp(name,"Directory")||!_stricmp(name,"Driver name")){
        if(!_stricmp(name,"Directory"))GetCurrentDirectoryA(sizeof buf,buf);
        else strcpy(buf,"ddraw");
        ptr=buf;kind=REG_SZ;need=(DWORD)strlen(buf)+1;
    } else {
        const char *def=!strcmp(name,"Screen X")?"640":!strcmp(name,"Screen Y")?"480":
                        !strcmp(name,"Pixel size")?"1":!strcmp(name,"Bpp")?"8":"";
        if(!GetPrivateProfileStringA("Game",name,def,buf,sizeof buf,ini))return ERROR_FILE_NOT_FOUND;
        val=strtoul(buf,NULL,10);
    }
    if(type)*type=kind;
    if(length){
        DWORD size=*length;
        *length=need;
        if(data){if(size<need)return ERROR_MORE_DATA;memcpy(data,ptr,need);}
    }
    return ERROR_SUCCESS;
}
LSTATUS WINAPI LocalSet(HKEY key,LPCSTR name,DWORD,DWORD type,const BYTE *data,DWORD len){
    if(key!=local)return ERROR_ACCESS_DENIED;
    if(type==REG_DWORD && len==4){
        char buf[32];sprintf(buf,"%lu",*(const DWORD*)data);
        if(!WritePrivateProfileStringA("Game",name,buf,ini))return ERROR_WRITE_FAULT;
    }
    return ERROR_SUCCESS;
}
LSTATUS WINAPI LocalClose(HKEY key){return key==local?ERROR_SUCCESS:RegCloseKey(key);}

// The engine expects a mixer even when no hardware controls exist. Present
// one empty device so the engine retains DirectSound and never touches the
// desktop mixer. The optional AWE32 MIDI hardware probe sees no such device.
UINT WINAPI MidiCount(){return 0;}
UINT WINAPI CountMixer(){return 1;}
MMRESULT WINAPI MixerCaps(UINT_PTR,LPMIXERCAPSA p,UINT bytes){
    if(!p||bytes<sizeof(*p))return MMSYSERR_INVALPARAM;
    *p={};return MMSYSERR_NOERROR;
}
MMRESULT WINAPI OpenMixer(LPHMIXER h,UINT,DWORD_PTR,DWORD_PTR,DWORD){
    *h=(HMIXER)&local;return MMSYSERR_NOERROR;
}
MMRESULT WINAPI MixerId(HMIXEROBJ,UINT *id,DWORD){*id=0;return MMSYSERR_NOERROR;}
MMRESULT WINAPI CloseMixer(HMIXER){return MMSYSERR_NOERROR;}
MMRESULT WINAPI LocalVolume(HMIXEROBJ,LPMIXERCONTROLDETAILS,DWORD){return MMSYSERR_NOTSUPPORTED;}
}
