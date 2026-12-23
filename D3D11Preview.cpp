#include "D3D11Preview.h"
#include <QDebug>
#include <cstring>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace
{
using Microsoft::WRL::ComPtr;

// The GPU reads nine packed floats per triangle. Vertex ID determines the
// face, preserving XML ordering even for overlapping or repeated geometry.
struct Triangle
{
  float position[3][3];
};
struct CameraData
{
  float rows[5][4];
};
static_assert(sizeof(Triangle) == 36, "Unexpected triangle padding");
static_assert(sizeof(CameraData) == 80, "Unexpected camera padding");

const char Shader[] = R"HLSL(
struct TriangleData
{
  float3 a;
  float3 b;
  float3 c;
};
StructuredBuffer<TriangleData> mesh : register(t0);
cbuffer Camera : register(b0)
{
  float4 rightRow;
  float4 upRow;
  float4 eyeRow;
  float4 lightRow;
  float4 centerRow;
};

struct VertexOut
{
  float4 position : SV_Position;
  nointerpolation uint value : TEXCOORD0;
};

VertexOut projectFace(uint vertexID : SV_VertexID)
{
  uint face = vertexID / 3u;
  uint corner = vertexID % 3u;
  TriangleData f = mesh[face];
  float3 v = (corner == 0u ? f.a : (corner == 1u ? f.b : f.c)) - centerRow.xyz;
  float3 n = cross(f.b - f.a, f.c - f.a);
  float len2 = dot(n, n);
  if (len2 > 0.0f)
    n *= rsqrt(len2);
  if (dot(n, eyeRow.xyz) < 0.0f)
    n = -n;
  uint shade = (uint)clamp(155.0f + 96.0f * dot(n, lightRow.xyz), 1.0f, 255.0f);
  VertexOut result;
  result.position = float4(dot(v, rightRow.xyz) + rightRow.w,
                           dot(v, upRow.xyz) + upRow.w,
                           0.5f - dot(v, eyeRow.xyz) * eyeRow.w, 1.0f);
  result.value = ((face + 1u) << 8u) | shade;
  return result;
}

uint visibleFace(VertexOut input) : SV_Target0
{
  return input.value;
}
)HLSL";

bool compileShader(const char *aEntry, const char *aProfile, ComPtr<ID3DBlob> &aCode)
{
  ComPtr<ID3DBlob> tErrors;
  const HRESULT tResult = D3DCompile(Shader, sizeof(Shader) - 1, "3MFColorMixMapper preview", nullptr,
                                     nullptr, aEntry, aProfile, D3DCOMPILE_ENABLE_STRICTNESS,
                                     0, aCode.GetAddressOf(), tErrors.GetAddressOf());
  if (FAILED(tResult) && tErrors)
    qWarning() << "Direct3D shader:" << static_cast<const char *>(tErrors->GetBufferPointer());
  return SUCCEEDED(tResult);
}
} // namespace

/** All state belongs to one preview widget and is used on the GUI thread. */
struct D3D11Preview::State
{
  ComPtr<ID3D11Device> device;
  ComPtr<ID3D11DeviceContext> context;
  ComPtr<ID3D11VertexShader> vertex;
  ComPtr<ID3D11PixelShader> pixel;
  ComPtr<ID3D11RasterizerState> raster;
  ComPtr<ID3D11Buffer> camera;
  ComPtr<ID3D11ShaderResourceView> mesh;
  ComPtr<ID3D11Texture2D> ids;
  ComPtr<ID3D11RenderTargetView> target;
  ComPtr<ID3D11DepthStencilView> depth;
  ComPtr<ID3D11Texture2D> staging;
  QSize size;

  bool initialize()
  {
    const D3D_FEATURE_LEVEL tLevel = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &tLevel, 1,
                                 D3D11_SDK_VERSION, device.GetAddressOf(), nullptr,
                                 context.GetAddressOf())))
      return false;

    ComPtr<ID3DBlob> tVS, tPS;
    if (!compileShader("projectFace", "vs_5_0", tVS) ||
        !compileShader("visibleFace", "ps_5_0", tPS) ||
        FAILED(device->CreateVertexShader(tVS->GetBufferPointer(), tVS->GetBufferSize(),
                                          nullptr, vertex.GetAddressOf())) ||
        FAILED(device->CreatePixelShader(tPS->GetBufferPointer(), tPS->GetBufferSize(),
                                         nullptr, pixel.GetAddressOf())))
      return false;

    D3D11_RASTERIZER_DESC tRaster = {};
    tRaster.FillMode = D3D11_FILL_SOLID;
    tRaster.CullMode = D3D11_CULL_NONE;
    tRaster.DepthClipEnable = TRUE;
    D3D11_BUFFER_DESC tCamera = {};
    tCamera.ByteWidth = sizeof(CameraData);
    tCamera.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    return SUCCEEDED(device->CreateRasterizerState(&tRaster, raster.GetAddressOf())) &&
           SUCCEEDED(device->CreateBuffer(&tCamera, nullptr, camera.GetAddressOf()));
  }

  /** Upload geometry once per project, avoiding a second CPU mesh copy. */
  bool upload(const QVector<Face> &aFaces)
  {
    if (aFaces.isEmpty() || aFaces.size() > 3000000)
      return false;
    D3D11_BUFFER_DESC tDesc = {};
    tDesc.ByteWidth = UINT(aFaces.size()) * UINT(sizeof(Triangle));
    tDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    tDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    tDesc.StructureByteStride = sizeof(Triangle);
    ComPtr<ID3D11Buffer> tBuffer;
    if (FAILED(device->CreateBuffer(&tDesc, nullptr, tBuffer.GetAddressOf())))
      return false;
    // Structured buffers use DEFAULT usage. Upload bounded chunks in face order.
    const int tBatch = 4096;
    QVector<Triangle> tData(tBatch);
    for (int i = 0; i < aFaces.size(); i += tBatch)
    {
      const int tCount = qMin(tBatch, int(aFaces.size()) - i);
      for (int j = 0; j < tCount; ++j)
      {
        const Face &f = aFaces.at(i + j);
        tData[j] = Triangle{{{f.a.x(), f.a.y(), f.a.z()}, {f.b.x(), f.b.y(), f.b.z()},
                             {f.c.x(), f.c.y(), f.c.z()}}};
      }
      D3D11_BOX tBox = {UINT(i * sizeof(Triangle)), 0, 0,
                        UINT((i + tCount) * sizeof(Triangle)), 1, 1};
      context->UpdateSubresource(tBuffer.Get(), 0, &tBox, tData.constData(), 0, 0);
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC tView = {};
    tView.Format = DXGI_FORMAT_UNKNOWN;
    tView.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    tView.Buffer.NumElements = UINT(aFaces.size());
    return SUCCEEDED(device->CreateShaderResourceView(tBuffer.Get(), &tView, mesh.GetAddressOf()));
  }

  bool resize(const QSize &aSize)
  {
    if (aSize == size)
      return true;
    ids.Reset();
    target.Reset();
    depth.Reset();
    staging.Reset();
    D3D11_TEXTURE2D_DESC tDesc = {};
    tDesc.Width = UINT(aSize.width());
    tDesc.Height = UINT(aSize.height());
    tDesc.ArraySize = tDesc.MipLevels = tDesc.SampleDesc.Count = 1;
    tDesc.Format = DXGI_FORMAT_R32_UINT;
    tDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
    if (FAILED(device->CreateTexture2D(&tDesc, nullptr, ids.GetAddressOf())) ||
        FAILED(device->CreateRenderTargetView(ids.Get(), nullptr, target.GetAddressOf())))
      return false;
    tDesc.BindFlags = 0;
    tDesc.Usage = D3D11_USAGE_STAGING;
    tDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device->CreateTexture2D(&tDesc, nullptr, staging.GetAddressOf())))
      return false;
    tDesc.Format = DXGI_FORMAT_D32_FLOAT;
    tDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    tDesc.Usage = D3D11_USAGE_DEFAULT;
    tDesc.CPUAccessFlags = 0;
    ComPtr<ID3D11Texture2D> tDepth;
    if (FAILED(device->CreateTexture2D(&tDesc, nullptr, tDepth.GetAddressOf())) ||
        FAILED(device->CreateDepthStencilView(tDepth.Get(), nullptr, depth.GetAddressOf())))
      return false;
    size = aSize;
    return true;
  }

  bool render(const CameraData &aCamera, UINT aCount, quint32 *aPixels)
  {
    context->UpdateSubresource(camera.Get(), 0, nullptr, &aCamera, 0, 0);
    const D3D11_VIEWPORT tViewport = {0, 0, float(size.width()), float(size.height()), 0, 1};
    context->RSSetViewports(1, &tViewport);
    context->RSSetState(raster.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vertex.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 1, camera.GetAddressOf());
    context->VSSetShaderResources(0, 1, mesh.GetAddressOf());
    context->PSSetShader(pixel.Get(), nullptr, 0);
    // The default depth state uses LESS, so the first equal-depth face wins.
    context->OMSetRenderTargets(1, target.GetAddressOf(), depth.Get());
    const float tClear[4] = {};
    context->ClearRenderTargetView(target.Get(), tClear);
    context->ClearDepthStencilView(depth.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
    context->Draw(aCount, 0);
    context->OMSetRenderTargets(0, nullptr, nullptr);
    context->CopyResource(staging.Get(), ids.Get());

    D3D11_MAPPED_SUBRESOURCE tMapped = {};
    if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &tMapped)))
      return false;
    const char *tBytes = static_cast<const char *>(tMapped.pData);
    for (int y = 0; y < size.height(); ++y)
      std::memcpy(aPixels + y * size.width(), tBytes + size_t(y) * tMapped.RowPitch,
                  size.width() * sizeof(quint32));
    context->Unmap(staging.Get(), 0);
    return SUCCEEDED(device->GetDeviceRemovedReason());
  }
};

D3D11Preview::D3D11Preview() : mState(new State) {}
D3D11Preview::~D3D11Preview() = default;

void D3D11Preview::clearMesh()
{
  if (mState && mState->mesh)
  {
    ID3D11ShaderResourceView *tEmpty = nullptr;
    mState->context->VSSetShaderResources(0, 1, &tEmpty);
    mState->mesh.Reset();
  }
}

bool D3D11Preview::draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
                       const QVector3D &aRight, const QVector3D &aUp, const QVector3D &aEye,
                       const QVector3D &aLight, float aScale, float aX, float aY, float aRadius,
                       quint32 *aPixels)
{
  if (!mState || qEnvironmentVariableIntValue("INDX_FORCE_CPU"))
    return false;
  State &s = *mState;
  const float w = float(aSize.width()), h = float(aSize.height());
  const QVector3D r = aRight * (2.f * aScale / w);
  const QVector3D u = aUp * (2.f * aScale / h);
  const CameraData tCamera = {{{r.x(), r.y(), r.z(), 2.f * aX / w - 1.f},
                               {u.x(), u.y(), u.z(), 1.f - 2.f * aY / h},
                               {aEye.x(), aEye.y(), aEye.z(), .49f / aRadius},
                               {aLight.x(), aLight.y(), aLight.z(), 0.f},
                               {aCenter.x(), aCenter.y(), aCenter.z(), 0.f}}};
  if ((!s.device && !s.initialize()) || (!s.mesh && !s.upload(aFaces)) ||
      !s.resize(aSize) || !s.render(tCamera, UINT(aFaces.size()) * 3, aPixels))
  {
    qWarning() << "3MFColorMixMapper preview: Direct3D 11 unavailable, switching to CPU";
    mState.reset();
    return false;
  }
  return true;
}
