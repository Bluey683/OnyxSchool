#include "pch.h"
#include "App.h"
#include <wrl/client.h>
#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_3.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <algorithm>
#include <vector>
#include <array>
#include <cstring>

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace OnyxSchoolUWP {

static void checkHr(HRESULT hr, const wchar_t* message) {
    if (FAILED(hr)) throw ref new Platform::Exception(hr, ref new Platform::String(message));
}

struct Renderer {
    struct Vertex { XMFLOAT3 position; XMFLOAT3 color; };
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain1> swapChain;
    ComPtr<ID3D11RenderTargetView> renderTarget;
    ComPtr<ID3D11Texture2D> depthTexture;
    ComPtr<ID3D11DepthStencilView> depthView;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11InputLayout> inputLayout;
    ComPtr<ID3D11Buffer> vertexBuffer;
    ComPtr<ID3D11Buffer> matrixBuffer;
    ComPtr<ID3D11DepthStencilState> depthState;
    std::vector<Vertex> vertices;
    uint32_t width = 1280;
    uint32_t height = 720;

    void addBox(float x, float y, float z, float hx, float hy, float hz, const XMFLOAT3& color) {
        const XMFLOAT3 p[8] = {
            {x-hx,y-hy,z-hz},{x+hx,y-hy,z-hz},{x+hx,y+hy,z-hz},{x-hx,y+hy,z-hz},
            {x-hx,y-hy,z+hz},{x+hx,y-hy,z+hz},{x+hx,y+hy,z+hz},{x-hx,y+hy,z+hz}
        };
        const int faces[6][4] = {{0,1,2,3},{5,4,7,6},{4,0,3,7},{1,5,6,2},{3,2,6,7},{4,5,1,0}};
        const float shades[6] = {0.78f,1.0f,0.68f,0.86f,1.12f,0.58f};
        for (int f=0; f<6; ++f) {
            XMFLOAT3 c(color.x*shades[f],color.y*shades[f],color.z*shades[f]);
            const int* q=faces[f];
            vertices.push_back({p[q[0]],c}); vertices.push_back({p[q[1]],c}); vertices.push_back({p[q[2]],c});
            vertices.push_back({p[q[0]],c}); vertices.push_back({p[q[2]],c}); vertices.push_back({p[q[3]],c});
        }
    }

    void buildGeometry() {
        vertices.clear();
        addBox(0,-0.20f,8,7,0.20f,19,{0.24f,0.28f,0.30f});
        addBox(-7,2.3f,8,0.18f,2.3f,19,{0.66f,0.70f,0.72f});
        addBox(7,2.3f,8,0.18f,2.3f,19,{0.58f,0.63f,0.66f});
        addBox(0,2.3f,27,7,2.3f,0.18f,{0.48f,0.53f,0.56f});
        addBox(0,2.5f,26.75f,2.1f,1.1f,0.08f,{0.08f,0.20f,0.19f});
        for (float z : {1.0f,7.0f,13.0f,19.0f}) {
            addBox(-3.3f,0.72f,z,1.05f,0.12f,0.62f,{0.48f,0.29f,0.14f});
            addBox( 3.3f,0.72f,z,1.05f,0.12f,0.62f,{0.48f,0.29f,0.14f});
            addBox(-3.3f,0.34f,z,0.09f,0.38f,0.09f,{0.25f,0.16f,0.09f});
            addBox( 3.3f,0.34f,z,0.09f,0.38f,0.09f,{0.25f,0.16f,0.09f});
        }
    }

    void createTargets() {
        renderTarget.Reset(); depthView.Reset(); depthTexture.Reset();
        ComPtr<ID3D11Texture2D> backBuffer;
        HRESULT hr=swapChain->GetBuffer(0,IID_PPV_ARGS(backBuffer.ReleaseAndGetAddressOf()));
        if(SUCCEEDED(hr)) hr=device->CreateRenderTargetView(backBuffer.Get(),nullptr,renderTarget.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 render target");
        D3D11_TEXTURE2D_DESC dd{};
        dd.Width=width; dd.Height=height; dd.MipLevels=1; dd.ArraySize=1;
        dd.Format=DXGI_FORMAT_D24_UNORM_S8_UINT; dd.SampleDesc.Count=1;
        dd.Usage=D3D11_USAGE_DEFAULT; dd.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        hr=device->CreateTexture2D(&dd,nullptr,depthTexture.ReleaseAndGetAddressOf());
        if(SUCCEEDED(hr)) hr=device->CreateDepthStencilView(depthTexture.Get(),nullptr,depthView.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 depth buffer");
    }

    void createPipeline() {
        static const char shader[] =
            "cbuffer MatrixBuffer : register(b0) { float4x4 mvp; };\n"
            "struct VSIn { float3 position : POSITION; float3 color : COLOR; };\n"
            "struct VSOut { float4 position : SV_POSITION; float3 color : COLOR; };\n"
            "VSOut VSMain(VSIn i) { VSOut o; o.position=mul(float4(i.position,1.0),mvp); o.color=i.color; return o; }\n"
            "float4 PSMain(VSOut i) : SV_TARGET { return float4(saturate(i.color),1.0); }\n";
        ComPtr<ID3DBlob> vs,ps,errors;
        HRESULT hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"VSMain","vs_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,vs.ReleaseAndGetAddressOf(),errors.ReleaseAndGetAddressOf());
        checkHr(hr,L"D3D11 vertex shader compilation failed");
        errors.Reset();
        hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"PSMain","ps_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,ps.ReleaseAndGetAddressOf(),errors.ReleaseAndGetAddressOf());
        checkHr(hr,L"D3D11 pixel shader compilation failed");
        hr=device->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,vertexShader.ReleaseAndGetAddressOf());
        if(SUCCEEDED(hr)) hr=device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,pixelShader.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 shaders");
        const D3D11_INPUT_ELEMENT_DESC layout[] = {
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        hr=device->CreateInputLayout(layout,ARRAYSIZE(layout),vs->GetBufferPointer(),vs->GetBufferSize(),inputLayout.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 input layout");
        D3D11_BUFFER_DESC vb{}; vb.ByteWidth=static_cast<UINT>(vertices.size()*sizeof(Vertex));
        vb.Usage=D3D11_USAGE_DEFAULT; vb.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA init{}; init.pSysMem=vertices.data();
        hr=device->CreateBuffer(&vb,&init,vertexBuffer.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 vertex buffer");
        D3D11_BUFFER_DESC cb{}; cb.ByteWidth=sizeof(XMFLOAT4X4); cb.Usage=D3D11_USAGE_DEFAULT; cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        hr=device->CreateBuffer(&cb,nullptr,matrixBuffer.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 matrix buffer");
        D3D11_DEPTH_STENCIL_DESC ds{}; ds.DepthEnable=TRUE; ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL; ds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
        hr=device->CreateDepthStencilState(&ds,depthState.ReleaseAndGetAddressOf());
        checkHr(hr,L"Could not create D3D11 depth state");
    }

    void initialize(Windows::UI::Core::CoreWindow^ window) {
        auto bounds=window->Bounds;
        width=static_cast<uint32_t>(std::max(1.0f,bounds.Width));
        height=static_cast<uint32_t>(std::max(1.0f,bounds.Height));
        const D3D_FEATURE_LEVEL levelsWith11_1[]={
            D3D_FEATURE_LEVEL_11_1,D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0
        };
        const D3D_FEATURE_LEVEL levelsWithout11_1[]={
            D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0
        };
        D3D_FEATURE_LEVEL selected{};
        auto createDevice=[&](D3D_DRIVER_TYPE driver,const D3D_FEATURE_LEVEL* levels,UINT count) {
            return D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                levels,count,D3D11_SDK_VERSION,device.ReleaseAndGetAddressOf(),
                &selected,context.ReleaseAndGetAddressOf());
        };
        // Some Windows 10-era runtimes reject an explicit 11_1 request with
        // E_INVALIDARG. Retry without 11_1 before falling back to WARP.
        HRESULT hr=createDevice(D3D_DRIVER_TYPE_HARDWARE,levelsWith11_1,ARRAYSIZE(levelsWith11_1));
        if(hr==E_INVALIDARG) {
            device.Reset(); context.Reset();
            hr=createDevice(D3D_DRIVER_TYPE_HARDWARE,levelsWithout11_1,ARRAYSIZE(levelsWithout11_1));
        }
        if(FAILED(hr)) {
            device.Reset(); context.Reset();
            hr=createDevice(D3D_DRIVER_TYPE_WARP,levelsWithout11_1,ARRAYSIZE(levelsWithout11_1));
            OutputDebugStringW(SUCCEEDED(hr)
                ? L"[OnyxSchool] D3D11: hardware device unavailable; using WARP software adapter.\\n"
                : L"[OnyxSchool] D3D11: hardware and WARP device creation failed.\\n");
        }
        checkHr(hr,L"D3D11CreateDevice failed (hardware and WARP)");
        wchar_t featureLevelMessage[128]{};
        swprintf_s(featureLevelMessage,L"[OnyxSchool] D3D11 feature level: 0x%04X\\n",static_cast<unsigned>(selected));
        OutputDebugStringW(featureLevelMessage);
        // Probe native D3D12 support on the same hardware adapter. The current
        // UWP scene renderer remains D3D11 until its complete pipeline is ported.
        ComPtr<ID3D12Device> d3d12Probe;
        const HRESULT d3d12Status = D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,
            IID_PPV_ARGS(d3d12Probe.ReleaseAndGetAddressOf()));
        OutputDebugStringW(SUCCEEDED(d3d12Status)
            ? L"[OnyxSchool] UWP: Direct3D 12 device available; active scene renderer: Direct3D 11.\\n"
            : L"[OnyxSchool] UWP: Direct3D 12 unavailable; using Direct3D 11.\\n");
        ComPtr<IDXGIDevice> dxgiDevice; ComPtr<IDXGIAdapter> adapter; ComPtr<IDXGIFactory2> factory;
        hr=device.As(&dxgiDevice);
        if(SUCCEEDED(hr)) hr=dxgiDevice->GetAdapter(adapter.ReleaseAndGetAddressOf());
        if(SUCCEEDED(hr)) hr=adapter->GetParent(IID_PPV_ARGS(factory.ReleaseAndGetAddressOf()));
        checkHr(hr,L"Could not obtain DXGI factory");
        DXGI_SWAP_CHAIN_DESC1 desc{}; desc.Width=width; desc.Height=height;
        desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM; desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; desc.BufferCount=2;
        desc.Scaling=DXGI_SCALING_STRETCH; desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode=DXGI_ALPHA_MODE_IGNORE;
        hr=factory->CreateSwapChainForCoreWindow(device.Get(),reinterpret_cast<IUnknown*>(window),&desc,nullptr,swapChain.ReleaseAndGetAddressOf());
        checkHr(hr,L"CreateSwapChainForCoreWindow failed");
        createTargets(); buildGeometry(); createPipeline();
    }

    void resize(uint32_t w,uint32_t h) {
        if(!swapChain || !context || !w || !h) return;
        width=w; height=h; context->OMSetRenderTargets(0,nullptr,nullptr);
        renderTarget.Reset(); depthView.Reset(); depthTexture.Reset();
        HRESULT hr=swapChain->ResizeBuffers(0,width,height,DXGI_FORMAT_UNKNOWN,0);
        if(SUCCEEDED(hr)) createTargets();
    }

    void render(float cameraX,float cameraZ) {
        if(!context || !swapChain || !renderTarget || !depthView) return;
        float aspect=static_cast<float>(width)/static_cast<float>(height);
        auto eye=XMVectorSet(cameraX,1.8f,cameraZ,1);
        auto target=XMVectorSet(cameraX,1.5f,cameraZ+10.0f,1);
        auto view=XMMatrixLookAtLH(eye,target,XMVectorSet(0,1,0,0));
        auto projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(70.0f),aspect,0.1f,100.0f);
        XMFLOAT4X4 matrix{}; XMStoreFloat4x4(&matrix,XMMatrixTranspose(view*projection));
        context->UpdateSubresource(matrixBuffer.Get(),0,nullptr,&matrix,0,0);
        const float clear[4]={0.055f,0.075f,0.095f,1.0f};
        context->ClearRenderTargetView(renderTarget.Get(),clear);
        context->ClearDepthStencilView(depthView.Get(),D3D11_CLEAR_DEPTH,1.0f,0);
        context->OMSetRenderTargets(1,renderTarget.GetAddressOf(),depthView.Get());
        context->OMSetDepthStencilState(depthState.Get(),0);
        D3D11_VIEWPORT vp{}; vp.Width=static_cast<float>(width); vp.Height=static_cast<float>(height); vp.MinDepth=0; vp.MaxDepth=1;
        context->RSSetViewports(1,&vp);
        UINT stride=sizeof(Vertex),offset=0;
        context->IASetInputLayout(inputLayout.Get()); context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->IASetVertexBuffers(0,1,vertexBuffer.GetAddressOf(),&stride,&offset);
        context->VSSetShader(vertexShader.Get(),nullptr,0); context->VSSetConstantBuffers(0,1,matrixBuffer.GetAddressOf());
        context->PSSetShader(pixelShader.Get(),nullptr,0);
        context->Draw(static_cast<UINT>(vertices.size()),0);
        swapChain->Present(1,0);
    }
};

GameView::GameView() : m_renderer(new Renderer()), m_exit(false), m_cameraX(0.0f), m_cameraZ(-9.0f) {
    std::memset(m_keys,0,sizeof(m_keys));
}

IFrameworkView^ App::CreateView() { return ref new GameView(); }

void GameView::Initialize(Windows::ApplicationModel::Core::CoreApplicationView^ applicationView) {
    applicationView->Activated += ref new Windows::Foundation::TypedEventHandler<
        Windows::ApplicationModel::Core::CoreApplicationView^,
        Windows::ApplicationModel::Activation::IActivatedEventArgs^>(this,&GameView::OnActivated);
}

void GameView::SetWindow(Windows::UI::Core::CoreWindow^ window) {
    m_window=window;
    m_window->Closed += ref new Windows::Foundation::TypedEventHandler<Windows::UI::Core::CoreWindow^,Windows::UI::Core::CoreWindowEventArgs^>(this,&GameView::OnWindowClosed);
    m_window->SizeChanged += ref new Windows::Foundation::TypedEventHandler<Windows::UI::Core::CoreWindow^,Windows::UI::Core::WindowSizeChangedEventArgs^>(this,&GameView::OnSizeChanged);
    m_window->KeyDown += ref new Windows::Foundation::TypedEventHandler<Windows::UI::Core::CoreWindow^,Windows::UI::Core::KeyEventArgs^>(this,&GameView::OnKeyDown);
    m_window->KeyUp += ref new Windows::Foundation::TypedEventHandler<Windows::UI::Core::CoreWindow^,Windows::UI::Core::KeyEventArgs^>(this,&GameView::OnKeyUp);
    m_renderer->initialize(m_window);
}

void GameView::Load(Platform::String^) {}

void GameView::Run() {
    if(m_window) m_window->Activate();
    while(!m_exit) {
        m_window->Dispatcher->ProcessEvents(Windows::UI::Core::CoreProcessEventsOption::ProcessAllIfPresent);
        const float speed=0.10f;
        if(m_keys[static_cast<unsigned>('W')]) m_cameraZ+=speed;
        if(m_keys[static_cast<unsigned>('S')]) m_cameraZ-=speed;
        if(m_keys[static_cast<unsigned>('A')]) m_cameraX-=speed;
        if(m_keys[static_cast<unsigned>('D')]) m_cameraX+=speed;
        if(!m_exit) m_renderer->render(m_cameraX,m_cameraZ);
    }
}

void GameView::Uninitialize() {
    delete m_renderer; m_renderer=nullptr;
}

void GameView::OnActivated(Windows::ApplicationModel::Core::CoreApplicationView^,
    Windows::ApplicationModel::Activation::IActivatedEventArgs^) { if(m_window) m_window->Activate(); }
void GameView::OnWindowClosed(Windows::UI::Core::CoreWindow^,Windows::UI::Core::CoreWindowEventArgs^) { m_exit=true; }
void GameView::OnSizeChanged(Windows::UI::Core::CoreWindow^,Windows::UI::Core::WindowSizeChangedEventArgs^ args) {
    if(m_renderer) m_renderer->resize(static_cast<uint32_t>(std::max(1.0f,args->Size.Width)),static_cast<uint32_t>(std::max(1.0f,args->Size.Height)));
}
void GameView::OnKeyDown(Windows::UI::Core::CoreWindow^,Windows::UI::Core::KeyEventArgs^ args) {
    unsigned key=static_cast<unsigned>(args->VirtualKey); if(key<256) m_keys[key]=true;
}
void GameView::OnKeyUp(Windows::UI::Core::CoreWindow^,Windows::UI::Core::KeyEventArgs^ args) {
    unsigned key=static_cast<unsigned>(args->VirtualKey); if(key<256) m_keys[key]=false;
}

}
