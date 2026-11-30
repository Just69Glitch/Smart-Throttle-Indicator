#include <d3dcompiler.h>
static void SetupPipeline(ID3D11Device* d, ID3D11DeviceContext* c)
{
    const char* vs = "float4 main(uint i:SV_VertexID):SV_Position { float2 "
                     "p[3]={float2(-1,-1),float2(0,1),float2(1,-1)}; return float4(p[i],0,1); }";
    const char* ps = "float4 main():SV_Target { return float4(1,1,1,1); }";
    ID3DBlob *vb = nullptr, *pb = nullptr;
    check(SUCCEEDED(
              D3DCompile(vs, strlen(vs), nullptr, nullptr, nullptr, "main", "vs_5_0", 0, 0, &vb, nullptr)),
          "test vertex shader compiled");
    check(SUCCEEDED(
              D3DCompile(ps, strlen(ps), nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, &pb, nullptr)),
          "test pixel shader compiled");
    ID3D11VertexShader* vertex = nullptr;
    ID3D11PixelShader* pixel = nullptr;
    check(SUCCEEDED(d->CreateVertexShader(vb->GetBufferPointer(), vb->GetBufferSize(), nullptr, &vertex)),
          "test vertex shader created");
    check(SUCCEEDED(d->CreatePixelShader(pb->GetBufferPointer(), pb->GetBufferSize(), nullptr, &pixel)),
          "test pixel shader created");
    c->VSSetShader(vertex, nullptr, 0);
    c->PSSetShader(pixel, nullptr, 0);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = td.Height = 16;
    td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D* rt = nullptr;
    ID3D11RenderTargetView* view = nullptr;
    check(SUCCEEDED(d->CreateTexture2D(&td, nullptr, &rt)), "test render target created");
    check(SUCCEEDED(d->CreateRenderTargetView(rt, nullptr, &view)), "test render target view created");
    c->OMSetRenderTargets(1, &view, nullptr);
    D3D11_VIEWPORT vp = {0, 0, 16, 16, 0, 1};
    c->RSSetViewports(1, &vp);
    UINT indices[3] = {0, 1, 2};
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(indices);
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA id = {indices, 0, 0};
    ID3D11Buffer* ib = nullptr;
    check(SUCCEEDED(d->CreateBuffer(&bd, &id, &ib)), "test index buffer created");
    c->IASetIndexBuffer(ib, DXGI_FORMAT_R32_UINT, 0);
    ib->Release();
    view->Release();
    rt->Release();
    pixel->Release();
    vertex->Release();
    pb->Release();
    vb->Release();
}
