#include "../src/render.h"
#include "../src/core.h"
#include <d3d11.h>
#include <MinHook.h>
#include <cstdio>
#include <cstdlib>
void check(bool b, const char* n)
{
    if (!b)
    {
        printf("FAIL %s\n", n);
        exit(1);
    }
    printf("PASS %s\n", n);
}
#include "crash_info.h"
#include "draw_fixture.h"
int main()
{
    SetUnhandledExceptionFilter(CrashInfo);
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("Starting DirectX test\n");
    dti::Settings grayMode;
    grayMode.hideInactive = false;
    check(dti::render::Configure(grayMode), "optional gray behavior can be selected");
    check(dti::render::Initialize(), "DX11 native texture hooks initialize");
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    D3D_FEATURE_LEVEL fl;
    check(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                                      D3D11_SDK_VERSION, &dev, &fl, &ctx)),
          "real DirectX device created");
    SetupPipeline(dev, ctx);
    auto pixels = dti::Pixels(false);
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = 128;
    d.Height = 64;
    d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data = {pixels.data(), 512, 0};
    ID3D11Texture2D* tex = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&d, &data, &tex)), "native icon texture created");
    check(dti::render::TextureCount() == 1, "only fingerprinted native resource retained");
    auto unrelated = pixels;
    unrelated[0].r ^= 1;
    data.pSysMem = unrelated.data();
    ID3D11Texture2D* other = nullptr;
    dev->CreateTexture2D(&d, &data, &other);
    check(dti::render::TextureCount() == 1, "same-size unrelated image was not captured");
    ID3D11Texture2D* deferred = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &deferred)), "deferred native texture created");
    ctx->UpdateSubresource(deferred, 0, nullptr, pixels.data(), 512, 0);
    check(dti::render::TextureCount() == 2, "deferred image upload is recognized");
    D3D11_TEXTURE2D_DESC uploadDesc = d;
    uploadDesc.Usage = D3D11_USAGE_STAGING;
    uploadDesc.BindFlags = 0;
    uploadDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Texture2D* upload = nullptr;
    ID3D11Texture2D* copied = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&uploadDesc, nullptr, &upload)), "CPU upload resource created");
    check(SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &copied)), "GPU copy destination created");
    D3D11_MAPPED_SUBRESOURCE written = {};
    check(SUCCEEDED(ctx->Map(upload, 0, D3D11_MAP_WRITE, 0, &written)), "CPU image upload mapped");
    for (unsigned y = 0; y < 64; y++)
        memcpy(static_cast<char*>(written.pData) + y * written.RowPitch, pixels.data() + y * 128, 512);
    ctx->Unmap(upload, 0);
    ctx->CopyResource(copied, upload);
    check(dti::render::TextureCount() == 3, "mapped upload and copy identify native GPU resource");
    dti::render::SetState(true, true);
    ctx->Draw(3, 0);
    printf("Draw returned\n");
    D3D11_TEXTURE2D_DESC s = d;
    s.Usage = D3D11_USAGE_STAGING;
    s.BindFlags = 0;
    s.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* stage = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&s, nullptr, &stage)), "readback texture created");
    ctx->CopyResource(stage, tex);
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    {
        HRESULT mapResult = ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped);
        printf("Map HRESULT=%08lx DeviceReason=%08lx\n", mapResult, dev->GetDeviceRemovedReason());
        check(SUCCEEDED(mapResult), "native image readback mapped");
    }
    auto pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 255 && pixel.g == 180 && pixel.b == 0, "render hook updates native resource to amber");
    ctx->Unmap(stage, 0);
    ctx->CopyResource(stage, copied);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "copied image readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 255 && pixel.g == 180 && pixel.b == 0, "mapped upload copy becomes amber");
    ctx->Unmap(stage, 0);
    ctx->UpdateSubresource(tex, 0, nullptr, pixels.data(), 512, 0);
    ctx->Draw(3, 0);
    ctx->CopyResource(stage, tex);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "reupload readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 255 && pixel.g == 180 && pixel.b == 0, "same-state reupload restores amber");
    ctx->Unmap(stage, 0);
    ctx->CopyResource(stage, other);
    {
        HRESULT mapResult = ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped);
        printf("Map HRESULT=%08lx DeviceReason=%08lx\n", mapResult, dev->GetDeviceRemovedReason());
        check(SUCCEEDED(mapResult), "native image readback mapped");
    }
    pixel = static_cast<dti::Color*>(mapped.pData)[0];
    check(pixel.r == 16 && pixel.g == 23 && pixel.b == 31, "unrelated resource pixels remain unchanged");
    ctx->Unmap(stage, 0);
    dti::render::SetState(false, false);
    ctx->DrawIndexed(3, 0, 0);
    ctx->CopyResource(stage, tex);
    {
        HRESULT mapResult = ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped);
        printf("Map HRESULT=%08lx DeviceReason=%08lx\n", mapResult, dev->GetDeviceRemovedReason());
        check(SUCCEEDED(mapResult), "native image readback mapped");
    }
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.a == 0, "disabled or unavailable state becomes transparent");
    ctx->Unmap(stage, 0);
    ctx->UpdateSubresource(tex, 0, nullptr, unrelated.data(), 512, 0);
    check(dti::render::TextureCount() == 2, "foreign full upload relinquishes reused texture");
    dti::render::SetState(true, true);
    ctx->Draw(3, 0);
    ctx->CopyResource(stage, tex);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "reused resource readback mapped");
    pixel = static_cast<dti::Color*>(mapped.pData)[0];
    check(pixel.r == 16 && pixel.g == 23 && pixel.b == 31, "reused unrelated resource remains untouched");
    ctx->Unmap(stage, 0);
    D3D11_BOX part = {0, 0, 0, 1, 1, 1};
    dti::Color foreign = {1, 2, 3, 255};
    ctx->UpdateSubresource(deferred, 0, &part, &foreign, 4, 0);
    check(dti::render::TextureCount() == 1, "foreign partial upload relinquishes tracked image");
    dti::render::Shutdown();
    dti::render::Shutdown();
    check(dti::render::TextureCount() == 0, "shutdown idempotently releases tracked resources");
    check(dti::render::Initialize(), "native hooks reenable after shutdown");
    ID3D11Texture2D* restarted = nullptr;
    data.pSysMem = pixels.data();
    check(SUCCEEDED(dev->CreateTexture2D(&d, &data, &restarted)), "restarted icon resource created");
    dti::render::SetState(true, true);
    ctx->Draw(3, 0);
    ctx->CopyResource(stage, restarted);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "restarted readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 255 && pixel.g == 180 && pixel.b == 0, "reenabled callbacks update amber");
    ctx->Unmap(stage, 0);
    dti::render::SetState(false, true);
    check(dti::render::WantsSlotVisible(), "gray mode requests a native slot while inactive");
    ctx->DrawIndexedInstanced(3, 1, 0, 0, 0);
    ctx->CopyResource(stage, restarted);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "instanced draw readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 145 && pixel.g == 145 && pixel.b == 145, "instanced draw applies gray state");
    ctx->Unmap(stage, 0);
    D3D11_TEXTURE2D_DESC initialStage = uploadDesc;
    ID3D11Texture2D* initializedStage = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&initialStage, &data, &initializedStage)),
          "initialized staging upload created");
    check(SUCCEEDED(ctx->Map(initializedStage, 0, D3D11_MAP_WRITE, 0, &written)),
          "initialized staging texture keeps CPU write access");
    ctx->Unmap(initializedStage, 0);
    initializedStage->Release();
    ID3D11Texture2D* opaqueUpload = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &opaqueUpload)), "opaque upload destination created");
    ID3D11Device* hardware = nullptr;
    ID3D11DeviceContext* hardwareContext = nullptr;
    check(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                      D3D11_SDK_VERSION, &hardware, &fl, &hardwareContext)),
          "discover hardware upload observer");
    void* updateTarget = (*reinterpret_cast<void***>(hardwareContext))[48];
    hardwareContext->Release();
    hardware->Release();
    check(MH_DisableHook(updateTarget) == MH_OK, "simulate loader path outside update observer");
    ctx->UpdateSubresource(opaqueUpload, 0, nullptr, pixels.data(), 512, 0);
    check(MH_EnableHook(updateTarget) == MH_OK, "restore update observer");
    dti::render::SetState(true, true);
    for (unsigned attempt = 0; attempt < 40 && dti::render::TextureCount() < 2; attempt++)
    {
        ctx->Draw(3, 0);
        ctx->Flush();
        Sleep(20);
    }
    check(dti::render::TextureCount() == 2, "finished GPU image fingerprint identifies unobserved upload");
    ctx->Draw(3, 0);
    ctx->CopyResource(stage, opaqueUpload);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "GPU-detected image readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 255 && pixel.g == 180 && pixel.b == 0, "GPU-detected image receives amber state");
    ctx->Unmap(stage, 0);
    ID3D11Texture2D* propagated = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &propagated)),
          "verified-image copy destination created");
    ctx->CopyResource(propagated, opaqueUpload);
    check(dti::render::TextureCount() == 3, "GPU-verified identity follows subsequent image copy");
    propagated->Release();
    ID3D11Texture2D* stale = nullptr;
    check(SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &stale)), "stale probe candidate created");
    check(MH_DisableHook(updateTarget) == MH_OK, "bypass upload observer for pending probe");
    ctx->UpdateSubresource(stale, 0, nullptr, pixels.data(), 512, 0);
    check(MH_EnableHook(updateTarget) == MH_OK, "restore observer before foreign write");
    Sleep(20);
    ctx->Draw(3, 0);
    ctx->Flush();
    ctx->UpdateSubresource(stale, 0, nullptr, unrelated.data(), 512, 0);
    for (unsigned attempt = 0; attempt < 5; attempt++)
    {
        Sleep(20);
        ctx->Draw(3, 0);
        ctx->Flush();
    }
    check(dti::render::TextureCount() == 3, "foreign write invalidates pending GPU identity evidence");
    ctx->CopyResource(stage, stale);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "stale probe resource readback mapped");
    pixel = static_cast<dti::Color*>(mapped.pData)[0];
    check(pixel.r == 16 && pixel.g == 23 && pixel.b == 31,
          "stale GPU evidence cannot repaint foreign content");
    ctx->Unmap(stage, 0);
    stale->Release();
    opaqueUpload->Release();
    dti::render::Shutdown();
    restarted->Release();
    dti::Settings customStyle;
    customStyle.active = {30, 20, 10, 255};
    customStyle.opacity = 40;
    customStyle.hideInactive = true;
    check(dti::render::Configure(customStyle), "renderer accepts startup config while stopped");
    check(dti::render::Initialize(), "configured renderer initializes");
    check(!dti::render::Configure(dti::Settings{}),
          "runtime style rebuild is refused while hooks are active");
    ID3D11Texture2D* configured = nullptr;
    data.pSysMem = pixels.data();
    check(SUCCEEDED(dev->CreateTexture2D(&d, &data, &configured)), "configured image resource created");
    dti::render::SetState(false, true);
    check(!dti::render::WantsSlotVisible(), "inactive hide mode requests native slot removal");
    ctx->Draw(3, 0);
    ctx->CopyResource(stage, configured);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "hidden config readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.a == 0, "inactive hide config reaches actual GPU texture");
    ctx->Unmap(stage, 0);
    dti::render::SetState(true, true);
    check(dti::render::WantsSlotVisible(), "active hide mode requests native slot participation");
    ctx->DrawIndexed(3, 0, 0);
    ctx->CopyResource(stage, configured);
    check(SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &mapped)), "custom active readback mapped");
    pixel = static_cast<dti::Color*>(
        static_cast<void*>(static_cast<char*>(mapped.pData) + mapped.RowPitch * 14))[25];
    check(pixel.r == 10 && pixel.g == 20 && pixel.b == 30 && pixel.a == 102,
          "custom color and opacity reach actual GPU texture");
    ctx->Unmap(stage, 0);
    dti::render::Shutdown();
    configured->Release();
    stage->Release();
    copied->Release();
    upload->Release();
    deferred->Release();
    other->Release();
    tex->Release();
    ctx->ClearState();
    ctx->Release();
    dev->Release();
    printf("Native DX11 tests passed\n");
}
