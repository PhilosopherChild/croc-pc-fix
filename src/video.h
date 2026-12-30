// The small DirectDraw 2 subset used by Croc's indexed software renderer.
// The game renders into system memory, GDI expands the palette on presentation.
#define CINTERFACE
#include <ddraw.h>
static HWND gameWindow;
static int width=640,height=480;
struct ScreenInfo {BITMAPINFOHEADER header; RGBQUAD colors[256];};
static ScreenInfo screen;
struct Surface {
    IDirectDrawSurface iface;
    int w,h,pitch;
    BYTE *bits;
    bool primary;
};
static Surface *front;
static IDirectDrawSurfaceVtbl surfaces;
static IDirectDraw2Vtbl drawers;
static IDirectDrawPaletteVtbl palettes;
static IDirectDrawPalette palette={&palettes};
static IDirectDraw2 device={&drawers};
static void paintFrame(HDC dc){
    if(!front||!gameWindow||!dc)return;
    RECT area;
    if(!GetClientRect(gameWindow,&area)||area.right<1||area.bottom<1)return;
    int w=area.right,h=area.bottom;
    if(3*w>4*h) w=4*h/3; else h=3*w/4;
    int x=(area.right-w)/2, y=(area.bottom-h)/2;
    screen.header.biSize=sizeof(BITMAPINFOHEADER);
    screen.header.biWidth=front->w;
    screen.header.biHeight=-front->h;
    screen.header.biPlanes=1;
    screen.header.biBitCount=8;
    screen.header.biCompression=BI_RGB;
    screen.header.biClrUsed=256;
    SetStretchBltMode(dc,COLORONCOLOR);
    StretchDIBits(dc,x,y,w,h,0,0,front->w,front->h,front->bits,(BITMAPINFO*)&screen,DIB_RGB_COLORS,SRCCOPY);
}
static void present(){
    if(!front || !gameWindow || IsIconic(gameWindow))return;
    HDC dc=GetDC(gameWindow);
    paintFrame(dc); ReleaseDC(gameWindow,dc);
    // Croc busy-waits after each frame. Give most of the interval back to
    // Windows, retaining the game's own final timing and simulation step.
    static HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
    static LARGE_INTEGER prev={},freq={};
    LARGE_INTEGER now;
    if(timer && QueryPerformanceCounter(&now)){
        if(!freq.QuadPart)QueryPerformanceFrequency(&freq);
        if(prev.QuadPart && freq.QuadPart){
            LONGLONG us=(now.QuadPart-prev.QuadPart)*1000000/freq.QuadPart;
            if(us>=0 && us<26000){
                LARGE_INTEGER due;
                due.QuadPart=-(26000-us)*10;
                if(SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer,30);
            }
        }
        QueryPerformanceCounter(&prev);
    }
}
static HRESULT WINAPI colors(IDirectDrawPalette*,DWORD,DWORD start,DWORD count,PALETTEENTRY *src){
    if(start>=256 || count>256-start || !src)return E_INVALIDARG;
    for(DWORD i=0;i<count;i++)screen.colors[start+i]={src[i].peBlue,src[i].peGreen,src[i].peRed,0};
    return DD_OK;
}
static HRESULT WINAPI createPalette(IDirectDraw2*,DWORD,PALETTEENTRY *p,LPDIRECTDRAWPALETTE *out,IUnknown*){
    *out=&palette;
    if(p)colors(&palette,0,0,256,p);
    return DD_OK;
}
static HRESULT WINAPI pixelFormat(IDirectDrawSurface*,DDPIXELFORMAT *f){
    *f={};f->dwSize=sizeof(*f);f->dwFlags=DDPF_RGB|DDPF_PALETTEINDEXED8;
    f->dwRGBBitCount=8;
    return DD_OK;
}
static void describe(DDSURFACEDESC *d,int w,int h){
    *d={};d->dwSize=sizeof(*d);d->dwFlags=DDSD_WIDTH|DDSD_HEIGHT|DDSD_PIXELFORMAT|DDSD_PITCH;
    d->dwWidth=w;d->dwHeight=h;d->lPitch=(w+3)&~3;
    pixelFormat(nullptr,&d->ddpfPixelFormat);
}
static HRESULT WINAPI getMode(IDirectDraw2*,DDSURFACEDESC *d){
    describe(d,width,height);return DD_OK;
}
static HRESULT WINAPI listModes(IDirectDraw2*,DWORD,DDSURFACEDESC*,void* ctx,LPDDENUMMODESCALLBACK cb){
    const int modes[][2]={{320,200},{320,240},{400,300},{512,384},{640,400},{640,480},{800,600}};
    for(auto &m:modes){
        DDSURFACEDESC d;describe(&d,m[0],m[1]);if(cb(&d,ctx)==DDENUMRET_CANCEL)break;
    }
    return DD_OK;
}
static HRESULT WINAPI setMode(IDirectDraw2*,DWORD w,DWORD h,DWORD depth,DWORD,DWORD){
    if(depth!=8||w>800||h>600||w<1||h<1)return DDERR_UNSUPPORTEDMODE;
    width=w;height=h;return DD_OK;
}
static HRESULT WINAPI makeSurface(IDirectDraw2*,DDSURFACEDESC* d,LPDIRECTDRAWSURFACE *out,IUnknown*){
    bool main=(d->ddsCaps.dwCaps&DDSCAPS_PRIMARYSURFACE)!=0;
    int w=main?width:d->dwWidth, h=main?height:d->dwHeight;
    if(w<=0 || w>2048 || h<=0 || h>2048)return E_INVALIDARG;
    Surface *s=(Surface*)calloc(1,sizeof(Surface));
    if(!s)return E_OUTOFMEMORY;
    s->iface.lpVtbl=&surfaces;s->w=w;s->h=h;s->pitch=(w+3)&~3;
    s->bits=(BYTE*)calloc(s->pitch,h);
    if(!s->bits){free(s);return E_OUTOFMEMORY;}
    s->primary=main;
    if(main)front=s;
    *out=&s->iface;
    return DD_OK;
}
static ULONG WINAPI releaseSurface(IDirectDrawSurface* obj){
    Surface *s=(Surface*)obj;
    if(front==s)front=nullptr;
    free(s->bits);free(s);return 0;
}
static HRESULT WINAPI lockSurface(IDirectDrawSurface *obj,RECT* r,DDSURFACEDESC* d,DWORD,HANDLE){
    Surface *s=(Surface*)obj;
    describe(d,s->w,s->h);
    if(r&&(r->left<0||r->top<0||r->right>s->w||r->bottom>s->h))return DDERR_INVALIDRECT;
    d->lpSurface=s->bits+(r?r->top*s->pitch+r->left:0);
    d->dwFlags|=DDSD_LPSURFACE;
    return DD_OK;
}
static HRESULT WINAPI unlockSurface(IDirectDrawSurface *obj,void*){
    if(((Surface*)obj)->primary)present();
    return DD_OK;
}
static HRESULT WINAPI blit(IDirectDrawSurface* obj, RECT* to,IDirectDrawSurface* source,RECT* from,DWORD flags,DDBLTFX* fx){
    Surface *a=(Surface*)obj,*b=(Surface*)source;
    RECT dst=to?*to:RECT{0,0,a->w,a->h};
    RECT src=from?*from:RECT{0,0,b?b->w:0,b?b->h:0};
    if(dst.left<0||dst.right>a->w||dst.top<0||dst.bottom>a->h||dst.left>=dst.right||dst.top>=dst.bottom)return DDERR_INVALIDRECT;
    if(b&&(src.left<0||src.top<0||src.right>b->w||src.bottom>b->h||src.left>=src.right||src.top>=src.bottom))return DDERR_INVALIDRECT;
    for(int j=dst.top;j<dst.bottom;j++){
        BYTE* p=a->bits+j*a->pitch+dst.left;
        int n=dst.right-dst.left;
        if(flags&DDBLT_COLORFILL){memset(p,fx?fx->dwFillColor:0,n);}
        else if(b){
            const BYTE *q=b->bits+(src.top+(j-dst.top)*(src.bottom-src.top)/(dst.bottom-dst.top))*b->pitch+src.left;
            if(n==src.right-src.left)memmove(p,q,n);
            else for(int i=0;i<n;i++)p[i]=q[i*(src.right-src.left)/n];
        }
    }
    if(a->primary)present();
    return DD_OK;
}
static HRESULT WINAPI queryInterface(IDirectDraw2* self,REFIID,void** out){*out=self;return DD_OK;}
static HRESULT WINAPI cooperative(IDirectDraw2*,HWND hwnd,DWORD flags){
    return DD_OK;
}
static HRESULT WINAPI attach(IDirectDrawSurface*,IDirectDrawPalette*){return DD_OK;}
static ULONG WINAPI releaseDD(IDirectDraw2*){return 1;}
static ULONG WINAPI releasePal(IDirectDrawPalette*){return 1;}
static HRESULT WINAPI ready(IDirectDrawSurface*){return DD_OK;}
extern "C" HRESULT WINAPI GameDraw(GUID*,LPDIRECTDRAW *out,IUnknown*){
    drawers.QueryInterface=queryInterface;drawers.Release=releaseDD;
    drawers.CreatePalette=createPalette;drawers.CreateSurface=makeSurface;
    drawers.EnumDisplayModes=listModes;drawers.GetDisplayMode=getMode;
    drawers.SetCooperativeLevel=cooperative;drawers.SetDisplayMode=setMode;
    surfaces.Release=releaseSurface;surfaces.GetPixelFormat=pixelFormat;
    surfaces.Lock=lockSurface;surfaces.Unlock=unlockSurface;surfaces.Blt=blit;
    surfaces.SetPalette=attach;surfaces.Restore=ready;surfaces.IsLost=ready;
    palettes.SetEntries=colors;palettes.Release=releasePal;
    *out=(LPDIRECTDRAW)&device;return DD_OK;
}
