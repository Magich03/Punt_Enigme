#include "togl/rendermechanism.h"
#include "tier0/icommandline.h"
#include "appframework/ilaunchermgr.h"
extern void *CreateSDLMgr();
#include <SDL.h>
#include <android/log.h>
#include <cstring>
#include <dlfcn.h>
#include "inputsystem/iinputsystem.h"
#include "inputsystem/itouchinput.h"
#include "interfaces/interfaces.h"

namespace
{
ILauncherMgr *s_Launcher = nullptr;
CreateInterfaceFn s_VstdlibFactory = nullptr;
void *InputFactory(const char *name, int *result)
{
    if (!std::strcmp(name, SDLMGR_INTERFACE_VERSION))
    {
        if (result) *result = IFACE_OK;
        return s_Launcher;
    }
    return s_VstdlibFactory ? s_VstdlibFactory(name, result) : nullptr;
}

struct GeometryProbe
{
    IDirect3DVertexShader9 *vertexShader = nullptr;
    IDirect3DPixelShader9 *pixelShader = nullptr;
    IDirect3DVertexBuffer9 *vertices = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    bool Initialize(IDirect3DDevice9 *device)
    {
        const DWORD vertexCode[] = {0xfffe0200,0x0200001f,0x80000000,0x900f0000,
            0x02000001,0xc00f0000,0x90e40000,0x0000ffff};
        const DWORD pixelCode[] = {0xffff0200,0x02000001,0x800f0800,0xa0e40000,0x0000ffff};
        const D3DVERTEXELEMENT9 elements[] = {
            {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0}, D3DDECL_END()};
        const float positions[] = {0,0,0,0, -1,-1,0,1, 3,-1,0,1, -1,3,0,1};
        const unsigned short triangle[] = {0,1,2};
        if (device->CreateVertexShader(vertexCode,&vertexShader,"AndroidGeometry") != S_OK ||
            device->CreatePixelShader(pixelCode,&pixelShader,"AndroidGeometry") != S_OK ||
            device->CreateVertexDeclaration(elements,&declaration) != S_OK ||
            device->CreateVertexBuffer(sizeof(positions),D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&vertices,nullptr) != S_OK ||
            device->CreateIndexBuffer(sizeof(triangle),D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_DEFAULT,&indices,nullptr) != S_OK)
            return false;
        void *data = nullptr;
        if (vertices->Lock(0,sizeof(positions),&data,0) != S_OK) return false;
        std::memcpy(data,positions,sizeof(positions)); vertices->Unlock();
        if (indices->Lock(0,sizeof(triangle),&data,0) != S_OK) return false;
        std::memcpy(data,triangle,sizeof(triangle)); indices->Unlock();
        return true;
    }
    bool Draw(IDirect3DDevice9 *device)
    {
        const float color[] = {0.25f,0.5f,0.75f,1.0f};
        device->SetVertexShader(vertexShader); device->SetPixelShader(pixelShader);
        device->SetVertexDeclaration(declaration);
        device->SetStreamSource(0,vertices,0,4*sizeof(float)); device->SetIndices(indices);
        device->SetPixelShaderConstantF(0,color,1);
        device->SetRenderState(D3DRS_ZENABLE,FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
        device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);
        device->BeginScene();
        const HRESULT result = device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,1,0,3,0,1);
        device->EndScene();
        return result == S_OK;
    }
    void Release()
    {
        if (declaration) declaration->Release();
        if (vertices) vertices->Release();
        if (indices) indices->Release();
        if (vertexShader) vertexShader->Release();
        if (pixelShader) pixelShader->Release();
    }
};
}

extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char **argv)
{
    CommandLine()->CreateCmdLine(argc, argv);
    if (SDL_Init(SDL_INIT_EVENTS | SDL_INIT_AUDIO) != 0)
    {
        __android_log_print(ANDROID_LOG_ERROR,"Portal2SDL","SDL_Init: %s",SDL_GetError());
        return 1;
    }
    ILauncherMgr *launcher = static_cast<ILauncherMgr *>(CreateSDLMgr());
    if (!launcher || !launcher->CreateGameWindow("Portal 2 Android platform",false,1280,720)) return 2;
    SDL_Window *window = static_cast<SDL_Window *>(launcher->GetWindowRef());
    s_Launcher = launcher;
    void *vstdlibModule = dlopen("libvstdlib.so",RTLD_NOW | RTLD_LOCAL);
    s_VstdlibFactory = vstdlibModule ? reinterpret_cast<CreateInterfaceFn>(dlsym(vstdlibModule,"CreateInterface")) : nullptr;
    void *inputModule = dlopen("libinputsystem.so",RTLD_NOW | RTLD_LOCAL);
    if (!inputModule) { __android_log_print(ANDROID_LOG_ERROR,"Portal2SDL","Input load failed: %s",dlerror()); return 13; }
    auto inputFactory = reinterpret_cast<CreateInterfaceFn>(dlsym(inputModule,"CreateInterface"));
    if (!inputFactory || !s_VstdlibFactory) return 14;
    auto input = static_cast<IInputSystem *>(inputFactory(INPUTSYSTEM_INTERFACE_VERSION,nullptr));
    auto touch = static_cast<ITouchInputSystem *>(inputFactory(TOUCH_INPUT_INTERFACE_VERSION,nullptr));
    if (!input || !touch || !input->Connect(InputFactory) || input->Init() != INIT_OK) return 15;
    input->EnableMessagePump(false);
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","InputSystem initialized with real SDL manager; TouchInputSystem001 connected");
    GLMRendererInfoFields renderer;
    launcher->GetDesiredPixelFormatAttribsAndRendererInfo(nullptr,nullptr,&renderer);
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Engine SDL manager ready: framebufferBlit=%d aniso=%d",
        renderer.m_hasFramebufferBlit,renderer.m_maxAniso);
    COpenGLEntryPoints *entries = GetOpenGLEntryPoints(nullptr);
    SDL_GL_SetSwapInterval(1);
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","TOGL ready GLES %d.%d, video=%s, audio=%s",
        entries->m_nOpenGLVersionMajor,entries->m_nOpenGLVersionMinor,
        SDL_GetCurrentVideoDriver(),SDL_GetCurrentAudioDriver());
    IDirect3D9 *d3d = Direct3DCreate9(0);
    if (!d3d || !d3d->GetAdapterCount()) return 3;
    int drawableWidth, drawableHeight;
    SDL_GL_GetDrawableSize(window,&drawableWidth,&drawableHeight);
    D3DPRESENT_PARAMETERS present = {};
    present.BackBufferWidth = drawableWidth;
    present.BackBufferHeight = drawableHeight;
    present.BackBufferFormat = D3DFMT_A8R8G8B8;
    present.BackBufferCount = 1;
    present.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    present.SwapEffect = D3DSWAPEFFECT_DISCARD;
    present.hDeviceWindow = window;
    present.Windowed = true;
    present.EnableAutoDepthStencil = true;
    present.AutoDepthStencilFormat = D3DFMT_D24S8;
    IDirect3DDevice9 *device = nullptr;
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Creating TOGL device");
    const HRESULT created = d3d->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&present,&device);
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","TOGL device result=%x GLerror=0x%x",static_cast<unsigned>(created),entries->glGetError());
    if (created != S_OK || !device) return 4;
    IDirect3DTexture9 *texture = nullptr;
    if (device->CreateTexture(4,4,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&texture,nullptr,"AndroidTextureProbe") != S_OK) return 5;
    IDirect3DSurface9 *surface = nullptr;
    if (texture->GetSurfaceLevel(0,&surface) != S_OK) return 6;
    const RECT rectangle = {0,0,4,4};
    D3DLOCKED_RECT locked;
    if (surface->LockRect(&locked,&rectangle,0) != S_OK) return 6;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x)
            reinterpret_cast<unsigned *>(static_cast<char *>(locked.pBits) + y * locked.Pitch)[x] = 0xff123456;
    surface->UnlockRect();
    if (surface->LockRect(&locked,&rectangle,D3DLOCK_READONLY | D3DLOCK_NOSYSLOCK) != S_OK) return 7;
    bool matches = true;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x)
            matches = matches && reinterpret_cast<unsigned *>(static_cast<char *>(locked.pBits) + y * locked.Pitch)[x] == 0xff123456;
    surface->UnlockRect(); surface->Release(); texture->Release();
    const GLenum textureError = entries->glGetError();
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","D3D texture upload/readback matches=%d GLerror=0x%x",matches,textureError);
    if (!matches || textureError) return 8;
    GeometryProbe geometry;
    __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Creating geometry probe");
    if (!geometry.Initialize(device)) return 10;
    bool running = true, foreground = true;
    unsigned frames = 0;
    while (running)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_APP_DIDENTERBACKGROUND) foreground = false;
            if (event.type == SDL_APP_DIDENTERFOREGROUND) { foreground = true; frames = 0; }
            if (event.type == SDL_APP_DIDENTERBACKGROUND || event.type == SDL_APP_DIDENTERFOREGROUND)
                __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Lifecycle foreground=%d",foreground);
            if (event.type == SDL_FINGERDOWN || event.type == SDL_FINGERUP)
                __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Touch type=%u id=%lld x=%.3f y=%.3f",
                    event.type,static_cast<long long>(event.tfinger.fingerId),event.tfinger.x,event.tfinger.y);
        }
        input->PollInputState();
        TouchInputEvent_t touchEvent;
        unsigned released = 0;
        while (touch->PollTouchEvent(touchEvent))
        {
            if (touchEvent.type == TOUCH_INPUT_UP) ++released;
            if (touchEvent.type == TOUCH_INPUT_DOWN)
                __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Engine touch down slot=%d",touchEvent.finger);
        }
        if (released) __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Engine touch releases=%u",released);
        if (!foreground || !running) { SDL_Delay(20); continue; }
        int width, height;
        SDL_GL_GetDrawableSize(window,&width,&height);
        device->Clear(0,nullptr,D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,0xff05202e,1.0f,0);
        if (frames == 0)
        {
            unsigned char pixel[4] = {};
            glReadPixels(width/2,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
            __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","D3D clear pixel=%u,%u,%u,%u GLerror=0x%x",
                pixel[0],pixel[1],pixel[2],pixel[3],entries->glGetError());
            if (pixel[0] != 5 || pixel[1] != 32 || pixel[2] != 46 || pixel[3] != 255) return 9;
        }
        if (!geometry.Draw(device)) return 11;
        if (frames == 0)
        {
            unsigned char pixel[4] = {};
            glReadPixels(width/2,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
            const GLenum error = entries->glGetError();
            __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","D3D indexed triangle pixel=%u,%u,%u,%u GLerror=0x%x",
                pixel[0],pixel[1],pixel[2],pixel[3],error);
            if (pixel[0] != 64 || pixel[1] != 128 || pixel[2] != 191 || pixel[3] != 255 || error) return 12;
        }
        device->Present(nullptr,nullptr,nullptr,nullptr);
        if (++frames == 60)
            __android_log_print(ANDROID_LOG_INFO,"Portal2SDL","Presented 60 frames %dx%d GLerror=0x%x",
                width,height,entries->glGetError());
    }
    input->Shutdown(); input->Disconnect();
    geometry.Release(); device->Release(); d3d->Release(); launcher->Shutdown(); SDL_Quit();
    return 0;
}
