#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0500
#include <windows.h>
#include <mmsystem.h>
#include <dinput.h>
#include <xinput.h>
#include <new>
#pragma comment(lib,"xinput.lib")
#pragma comment(lib,"dxguid.lib")

// A single controller follows the first connected XInput slot. Rescan only
// on disconnect or twice a second if there is no pad. No global key events.
static XINPUT_GAMEPAD readPad(){
    static DWORD slot=XUSER_MAX_COUNT;
    static ULONGLONG next=0;
    static XINPUT_STATE curr={};
    ULONGLONG now=GetTickCount64();
    if(now>=next){
        next=now+8;
        if(slot>=XUSER_MAX_COUNT || XInputGetState(slot,&curr)!=ERROR_SUCCESS){
            curr={};
            for(slot=0;slot<XUSER_MAX_COUNT;slot++)
                if(XInputGetState(slot,&curr)==ERROR_SUCCESS)break;
            if(slot>=XUSER_MAX_COUNT){curr={};next=now+500;}
        }
    }
    return curr.Gamepad;
}
static bool inFocus(){
    DWORD owner=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&owner);
    return owner==GetCurrentProcessId();
}
static void mergePad(BYTE *keys,XINPUT_GAMEPAD p){
    WORD b=p.wButtons;
    auto press=[&](int code,bool down){if(down)keys[code]|=0x80;};
    int x=p.sThumbLX,y=p.sThumbLY;
    const int dz=11600;
    press(DIK_UP,(b&XINPUT_GAMEPAD_DPAD_UP)||y>dz);
    press(DIK_DOWN,(b&XINPUT_GAMEPAD_DPAD_DOWN)||y< -dz);
    press(DIK_LEFT,(b&XINPUT_GAMEPAD_DPAD_LEFT)||x< -dz);
    press(DIK_RIGHT,(b&XINPUT_GAMEPAD_DPAD_RIGHT)||x>dz);
    press(DIK_SPACE,b&XINPUT_GAMEPAD_A);
    press(DIK_LCONTROL,b&XINPUT_GAMEPAD_X);
    press(DIK_LSHIFT,b&XINPUT_GAMEPAD_Y);
    press(DIK_ESCAPE,b&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START));
    press(DIK_RETURN,b&XINPUT_GAMEPAD_BACK);
    press(DIK_Z,(b&XINPUT_GAMEPAD_LEFT_SHOULDER)||p.bLeftTrigger>90);
    press(DIK_X,(b&XINPUT_GAMEPAD_RIGHT_SHOULDER)||p.bRightTrigger>90);
    press(DIK_W,b&XINPUT_GAMEPAD_RIGHT_THUMB);
    press(DIK_Q,p.sThumbRY>14500);
    press(DIK_A,p.sThumbRY< -14500);
}
// The logo movies listen to WM_KEYDOWN before the game starts polling.
void padMovie(HWND win){
    static WORD held=0;
    if(!inFocus()){held=0;return;}
    WORD down=readPad().wButtons&(XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
    if(down&~held){
        PostMessageA(win,WM_KEYDOWN,VK_SPACE,0x390001);
        PostMessageA(win,WM_KEYUP,VK_SPACE,0xc0390001);
    }
    held=down;
}

class Keyboard final:public IDirectInputDeviceA{
    IDirectInputDeviceA* dev;
    LONG refs=1;
public:
    explicit Keyboard(IDirectInputDeviceA* d):dev(d){}
    HRESULT WINAPI QueryInterface(REFIID i,void **out) override{
        if(IsEqualGUID(i,IID_IUnknown)||IsEqualGUID(i,IID_IDirectInputDeviceA)){
            *out=this;AddRef();return S_OK;
        }
        return dev->QueryInterface(i,out);
    }
    ULONG WINAPI AddRef() override{return InterlockedIncrement(&refs);}
    ULONG WINAPI Release() override{
        ULONG n=InterlockedDecrement(&refs);
        if(!n){dev->Release();delete this;}
        return n;
    }
    HRESULT WINAPI GetDeviceState(DWORD n,void* data) override{
        HRESULT r=dev->GetDeviceState(n,data);
        if(SUCCEEDED(r)&&n==256&&data&&inFocus())mergePad((BYTE*)data,readPad());
        return r;
    }
    HRESULT WINAPI GetCapabilities(LPDIDEVCAPS a) override{return dev->GetCapabilities(a);}
    HRESULT WINAPI EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA a,LPVOID b,DWORD c) override{return dev->EnumObjects(a,b,c);}
    HRESULT WINAPI GetProperty(REFGUID a,LPDIPROPHEADER b) override{return dev->GetProperty(a,b);}
    HRESULT WINAPI SetProperty(REFGUID a,LPCDIPROPHEADER b) override{return dev->SetProperty(a,b);}
    HRESULT WINAPI Acquire() override{return dev->Acquire();}
    HRESULT WINAPI Unacquire() override{return dev->Unacquire();}
    HRESULT WINAPI GetDeviceData(DWORD a,LPDIDEVICEOBJECTDATA b,LPDWORD c,DWORD d) override{return dev->GetDeviceData(a,b,c,d);}
    HRESULT WINAPI SetDataFormat(LPCDIDATAFORMAT a) override{return dev->SetDataFormat(a);}
    HRESULT WINAPI SetEventNotification(HANDLE a) override{return dev->SetEventNotification(a);}
    HRESULT WINAPI SetCooperativeLevel(HWND a,DWORD b) override{return dev->SetCooperativeLevel(a,b);}
    HRESULT WINAPI GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA a,DWORD b,DWORD c) override{return dev->GetObjectInfo(a,b,c);}
    HRESULT WINAPI GetDeviceInfo(LPDIDEVICEINSTANCEA a) override{return dev->GetDeviceInfo(a);}
    HRESULT WINAPI RunControlPanel(HWND a,DWORD b) override{return dev->RunControlPanel(a,b);}
    HRESULT WINAPI Initialize(HINSTANCE a,DWORD b,REFGUID c) override{return dev->Initialize(a,b,c);}
};

class Input final:public IDirectInputA{
    IDirectInputA* api;
    LONG refs=1;
public:
    explicit Input(IDirectInputA* a):api(a){}
    HRESULT WINAPI QueryInterface(REFIID i,void **out) override{
        if(IsEqualGUID(i,IID_IUnknown)||IsEqualGUID(i,IID_IDirectInputA)){
            *out=this;AddRef();return S_OK;
        }
        return api->QueryInterface(i,out);
    }
    ULONG WINAPI AddRef() override{return InterlockedIncrement(&refs);}
    ULONG WINAPI Release() override{
        ULONG n=InterlockedDecrement(&refs);
        if(!n){api->Release();delete this;}
        return n;
    }
    HRESULT WINAPI CreateDevice(REFGUID id,LPDIRECTINPUTDEVICEA* d,LPUNKNOWN outer) override{
        HRESULT r=api->CreateDevice(id,d,outer);
        if(SUCCEEDED(r)&&IsEqualGUID(id,GUID_SysKeyboard)){
            Keyboard *kb=new(std::nothrow) Keyboard(*d);
            if(kb)*d=kb;
        }
        return r;
    }
    HRESULT WINAPI EnumDevices(DWORD a,LPDIENUMDEVICESCALLBACKA b,LPVOID c,DWORD d) override{return api->EnumDevices(a,b,c,d);}
    HRESULT WINAPI GetDeviceStatus(REFGUID a) override{return api->GetDeviceStatus(a);}
    HRESULT WINAPI RunControlPanel(HWND a,DWORD b) override{return api->RunControlPanel(a,b);}
    HRESULT WINAPI Initialize(HINSTANCE a,DWORD b) override{return api->Initialize(a,b);}
};
extern "C" HRESULT WINAPI GameInput(HINSTANCE app,DWORD version,LPDIRECTINPUTA* d,LPUNKNOWN outer){
    static HMODULE lib=LoadLibraryExW(L"dinput.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)return E_FAIL;
    auto create=(decltype(&DirectInputCreateA))GetProcAddress(lib,"DirectInputCreateA");
    if(!create)return E_FAIL;
    HRESULT r=create(app,version,d,outer);
    if(SUCCEEDED(r)){
        Input *input=new(std::nothrow) Input(*d);
        if(input)*d=input;
    }
    return r;
}
// Suppress duplicate raw joystick readings and noisy uncalibrated axes.
extern "C" MMRESULT WINAPI NoLegacyPad(UINT,LPJOYINFOEX){return JOYERR_UNPLUGGED;}
