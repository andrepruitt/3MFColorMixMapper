// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file D3D11Preview.cpp
 * @brief Resolve visible faces with Direct3D 11 on Windows.
 * @date 2026-12-25
 *
 * @details The render target carries integer face identifiers and lighting. The common preview applies
 *    palette changes after readback.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MeshLimits.hpp"
#include "D3D11Preview.hpp"
#include <QDebug>
#include <cstring>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace ColorMapper
{
namespace
{
using Microsoft::WRL::ComPtr;

// The GPU reads nine packed floats per triangle. Vertex ID determines the
// face, preserving XML ordering even for overlapping or repeated geometry.

//------------------------------------------------------------------------------
/**
 * @brief Packed triangle positions supplied to the Direct3D vertex stage.
 *
 * @details Each row holds one corner in XYZ order. Keep the three positions contiguous to match
 *    the GPU buffer layout.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Triangle
{
   float mPosition[3][3];
};

//------------------------------------------------------------------------------
/**
 * @brief Host-side layout of the camera constants supplied to the shader.
 *
 * @details Field order and alignment must agree with the constant buffer layout in the embedded
 *    shader.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct CameraData
{
   float mRows[5][4];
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

//------------------------------------------------------------------------------
/**
 * @brief Compile one stage of the embedded HLSL program.
 *
 * @details Compile the requested stage before creating the corresponding device object.
 *
 * @param aEntry Shader entry point.
 * @param aProfile Shader model profile.
 * @param aCode Receives the compiled bytecode.
 *
 * @return True when shader bytecode is available.
 */
//------------------------------------------------------------------------------
bool compileShader(const char *aEntry, const char *aProfile, ComPtr<ID3DBlob> &aCode)
{
   ComPtr<ID3DBlob> tErrors;
   const HRESULT tResult =
       D3DCompile(Shader, sizeof(Shader) - 1, "3MFColorMixMapper preview", nullptr, nullptr, aEntry, aProfile,
                  D3DCOMPILE_ENABLE_STRICTNESS, 0, aCode.GetAddressOf(), tErrors.GetAddressOf());
   if (FAILED(tResult) && tErrors)
   {
      qWarning() << "Direct3D shader:" << static_cast<const char *>(tErrors->GetBufferPointer());
   }
   return SUCCEEDED(tResult);
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Device resources owned by the D3D11 renderer.
 *
 * @details The render target carries integer face identifiers and lighting. The common preview applies
 *    palette changes after readback.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct D3D11Preview::State
{
   ComPtr<ID3D11Device> mDevice;
   ComPtr<ID3D11DeviceContext> mContext;
   ComPtr<ID3D11VertexShader> mVertex;
   ComPtr<ID3D11PixelShader> mPixel;
   ComPtr<ID3D11RasterizerState> mRaster;
   ComPtr<ID3D11Buffer> mCamera;
   ComPtr<ID3D11ShaderResourceView> mMesh;
   ComPtr<ID3D11Texture2D> mIds;
   ComPtr<ID3D11RenderTargetView> mTarget;
   ComPtr<ID3D11DepthStencilView> mDepth;
   ComPtr<ID3D11Texture2D> mStaging;
   QSize mSize;

   //------------------------------------------------------------------------------
   /**
    * @brief Create the offscreen rendering pipeline.
    *
    * @details The integer target keeps face identifiers exact during readback.
    *
    * @param None.
    *
    * @return True when the backend is ready for a mesh.
    */
   //------------------------------------------------------------------------------
   bool initialize()
   {
      const D3D_FEATURE_LEVEL tLevel = D3D_FEATURE_LEVEL_11_0;
      if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &tLevel, 1, D3D11_SDK_VERSION,
                                   mDevice.GetAddressOf(), nullptr, mContext.GetAddressOf())))
      {
         return false;
      }

      ComPtr<ID3DBlob> tVS, tPS;
      if (!compileShader("projectFace", "vs_5_0", tVS) || !compileShader("visibleFace", "ps_5_0", tPS) ||
          FAILED(mDevice->CreateVertexShader(tVS->GetBufferPointer(), tVS->GetBufferSize(), nullptr,
                                             mVertex.GetAddressOf())) ||
          FAILED(mDevice->CreatePixelShader(tPS->GetBufferPointer(), tPS->GetBufferSize(), nullptr,
                                            mPixel.GetAddressOf())))
      {
         return false;
      }

      D3D11_RASTERIZER_DESC tRaster = {};
      tRaster.FillMode = D3D11_FILL_SOLID;
      tRaster.CullMode = D3D11_CULL_NONE;
      tRaster.DepthClipEnable = TRUE;
      D3D11_BUFFER_DESC tCamera = {};
      tCamera.ByteWidth = sizeof(CameraData);
      tCamera.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
      return SUCCEEDED(mDevice->CreateRasterizerState(&tRaster, mRaster.GetAddressOf())) &&
             SUCCEEDED(mDevice->CreateBuffer(&tCamera, nullptr, mCamera.GetAddressOf()));
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Cache scene geometry in GPU memory.
    *
    * @details A change of camera does not require the vertex data to be uploaded again.
    *
    * @param aFaces Triangles in scene order.
    *
    * @return True on successful upload.
    */
   //------------------------------------------------------------------------------
   bool upload(const QVector<Face> &aFaces)
   {
      if (aFaces.isEmpty() || aFaces.size() > MeshLimits::PreviewFaces)
      {
         return false;
      }
      D3D11_BUFFER_DESC tDesc = {};
      tDesc.ByteWidth = UINT(aFaces.size()) * UINT(sizeof(Triangle));
      tDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      tDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
      tDesc.StructureByteStride = sizeof(Triangle);
      ComPtr<ID3D11Buffer> tBuffer;
      if (FAILED(mDevice->CreateBuffer(&tDesc, nullptr, tBuffer.GetAddressOf())))
      {
         return false;
      }
      // Structured buffers use DEFAULT usage. Upload bounded chunks in face order.
      const int tBatch = 4096;
      QVector<Triangle> tData(tBatch);
      for (int tOffset = 0; tOffset < aFaces.size(); tOffset += tBatch)
      {
         const int tCount = qMin(tBatch, int(aFaces.size()) - tOffset);
         for (int tIndex = 0; tIndex < tCount; ++tIndex)
         {
            const Face &tFace = aFaces.at(tOffset + tIndex);
            tData[tIndex] = Triangle{{{tFace.mA.x(), tFace.mA.y(), tFace.mA.z()},
                                      {tFace.mB.x(), tFace.mB.y(), tFace.mB.z()},
                                      {tFace.mC.x(), tFace.mC.y(), tFace.mC.z()}}};
         }
         D3D11_BOX tBox = {UINT(tOffset * sizeof(Triangle)), 0, 0, UINT((tOffset + tCount) * sizeof(Triangle)), 1, 1};
         mContext->UpdateSubresource(tBuffer.Get(), 0, &tBox, tData.constData(), 0, 0);
      }
      D3D11_SHADER_RESOURCE_VIEW_DESC tView = {};
      tView.Format = DXGI_FORMAT_UNKNOWN;
      tView.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
      tView.Buffer.NumElements = UINT(aFaces.size());
      return SUCCEEDED(mDevice->CreateShaderResourceView(tBuffer.Get(), &tView, mMesh.GetAddressOf()));
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Prepare depth and face buffers for the current viewport.
    *
    * @details The depth, render and staging resources must describe the same viewport.
    *
    * @param aSize Render target dimensions in pixels.
    *
    * @return True when the requested dimensions are available.
    */
   //------------------------------------------------------------------------------
   bool resize(const QSize &aSize)
   {
      if (aSize == mSize)
      {
         return true;
      }
      mIds.Reset();
      mTarget.Reset();
      mDepth.Reset();
      mStaging.Reset();
      D3D11_TEXTURE2D_DESC tDesc = {};
      tDesc.Width = UINT(aSize.width());
      tDesc.Height = UINT(aSize.height());
      tDesc.ArraySize = tDesc.MipLevels = tDesc.SampleDesc.Count = 1;
      tDesc.Format = DXGI_FORMAT_R32_UINT;
      tDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
      if (FAILED(mDevice->CreateTexture2D(&tDesc, nullptr, mIds.GetAddressOf())) ||
          FAILED(mDevice->CreateRenderTargetView(mIds.Get(), nullptr, mTarget.GetAddressOf())))
      {
         return false;
      }
      // The staging copy needs CPU access rather than render-target bindings.
      tDesc.BindFlags = 0;
      tDesc.Usage = D3D11_USAGE_STAGING;
      tDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
      if (FAILED(mDevice->CreateTexture2D(&tDesc, nullptr, mStaging.GetAddressOf())))
      {
         return false;
      }
      tDesc.Format = DXGI_FORMAT_D32_FLOAT;
      tDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
      tDesc.Usage = D3D11_USAGE_DEFAULT;
      tDesc.CPUAccessFlags = 0;
      ComPtr<ID3D11Texture2D> tDepth;
      if (FAILED(mDevice->CreateTexture2D(&tDesc, nullptr, tDepth.GetAddressOf())) ||
          FAILED(mDevice->CreateDepthStencilView(tDepth.Get(), nullptr, mDepth.GetAddressOf())))
      {
         return false;
      }
      mSize = aSize;
      return true;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visibility pass and copy the packed result to the CPU.
    *
    * @details The CPU reads the completed staging texture using the driver-provided row pitch.
    *
    * @param aCamera Projection and lighting data for this frame.
    * @param aCount Number of vertices, three per triangle.
    * @param aPixels Output buffer for packed face IDs and brightness.
    *
    * @return True when the output is ready for recoloring.
    */
   //------------------------------------------------------------------------------
   bool render(const CameraData &aCamera, UINT aCount, quint32 *aPixels)
   {
      mContext->UpdateSubresource(mCamera.Get(), 0, nullptr, &aCamera, 0, 0);
      const D3D11_VIEWPORT tViewport = {0, 0, float(mSize.width()), float(mSize.height()), 0, 1};
      mContext->RSSetViewports(1, &tViewport);
      mContext->RSSetState(mRaster.Get());
      mContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
      mContext->VSSetShader(mVertex.Get(), nullptr, 0);
      mContext->VSSetConstantBuffers(0, 1, mCamera.GetAddressOf());
      mContext->VSSetShaderResources(0, 1, mMesh.GetAddressOf());
      mContext->PSSetShader(mPixel.Get(), nullptr, 0);
      // The default depth state uses LESS, so the first equal-mDepth face wins.
      mContext->OMSetRenderTargets(1, mTarget.GetAddressOf(), mDepth.Get());
      const float tClear[4] = {};
      mContext->ClearRenderTargetView(mTarget.Get(), tClear);
      mContext->ClearDepthStencilView(mDepth.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
      mContext->Draw(aCount, 0);
      mContext->OMSetRenderTargets(0, nullptr, nullptr);
      mContext->CopyResource(mStaging.Get(), mIds.Get());

      D3D11_MAPPED_SUBRESOURCE tMapped = {};
      if (FAILED(mContext->Map(mStaging.Get(), 0, D3D11_MAP_READ, 0, &tMapped)))
      {
         return false;
      }
      const char *tBytes = static_cast<const char *>(tMapped.pData);
      for (int tRow = 0; tRow < mSize.height(); ++tRow)
      {
         std::memcpy(aPixels + tRow * mSize.width(), tBytes + size_t(tRow) * tMapped.RowPitch,
                     mSize.width() * sizeof(quint32));
      }
      mContext->Unmap(mStaging.Get(), 0);
      return SUCCEEDED(mDevice->GetDeviceRemovedReason());
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Initialize D3D11Preview for offscreen triangle rendering.
 *
 * @details Keep device objects behind the private state so platform headers stay out of the common
 *    view.
 *
 * @param None.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
D3D11Preview::D3D11Preview() : mState(new State)
{
}

//------------------------------------------------------------------------------
/**
 * @brief Release resources owned by D3D11Preview.
 *
 * @details Releasing the private state drops its device references.
 *
 * @param None.
 *
 * @return No value is returned by a destructor.
 */
//------------------------------------------------------------------------------
D3D11Preview::~D3D11Preview() = default;

//------------------------------------------------------------------------------
/**
 * @brief Discard cached GPU geometry before replacing the scene.
 *
 * @details The next frame must upload the replacement geometry.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void D3D11Preview::clearMesh()
{
   if (mState && mState->mMesh)
   {
      ID3D11ShaderResourceView *tEmpty = nullptr;
      mState->mContext->VSSetShaderResources(0, 1, &tEmpty);
      mState->mMesh.Reset();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Render face IDs and lighting for picking and recoloring both previews.
 *
 * @details Report failure to the shared view so software rasterization can take over.
 *
 * @param aFaces Triangles in scene order.
 * @param aSize Render target size in pixels.
 * @param aCenter Projection center.
 * @param aRight Camera right vector.
 * @param aUp Camera up vector.
 * @param aEye Viewing direction.
 * @param aLight Lighting direction.
 * @param aScale Projection scale.
 * @param aX Horizontal origin in pixels.
 * @param aY Vertical origin in pixels.
 * @param aRadius Scene bounding radius in model units.
 * @param aPixels Output buffer of packed face and shade values.
 *
 * @return True when the output buffer contains the rendered face IDs and shading.
 */
//------------------------------------------------------------------------------
bool D3D11Preview::draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
                        const QVector3D &aRight, const QVector3D &aUp, const QVector3D &aEye, const QVector3D &aLight,
                        float aScale, float aX, float aY, float aRadius, quint32 *aPixels)
{
   if (!mState || qEnvironmentVariableIntValue("INDX_FORCE_CPU"))
   {
      return false;
   }
   State &tState = *mState;
   const float tWidth = float(aSize.width()), tHeight = float(aSize.height());
   const QVector3D tRight = aRight * (2.f * aScale / tWidth);
   const QVector3D tUp = aUp * (2.f * aScale / tHeight);
   const CameraData tCamera = {{{tRight.x(), tRight.y(), tRight.z(), 2.f * aX / tWidth - 1.f},
                                {tUp.x(), tUp.y(), tUp.z(), 1.f - 2.f * aY / tHeight},
                                {aEye.x(), aEye.y(), aEye.z(), .49f / aRadius},
                                {aLight.x(), aLight.y(), aLight.z(), 0.f},
                                {aCenter.x(), aCenter.y(), aCenter.z(), 0.f}}};
   if ((!tState.mDevice && !tState.initialize()) || (!tState.mMesh && !tState.upload(aFaces)) ||
       !tState.resize(aSize) || !tState.render(tCamera, UINT(aFaces.size()) * 3, aPixels))
   {
      qWarning() << "3MFColorMixMapper preview: Direct3D 11 unavailable, switching to CPU";
      mState.reset();
      return false;
   }
   return true;
}
} // namespace ColorMapper

// UNCLASSIFIED
