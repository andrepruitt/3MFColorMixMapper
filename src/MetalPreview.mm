// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MetalPreview.mm
 * @brief Resolve visible faces with Metal on macOS.
 * @date 2026-12-25
 *
 * @details The shader writes a packed integer per visible sample. Shared CPU code applies the two
 *    palettes and interprets picks.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "MetalPreview.hpp"
#include <QDebug>
#include <cstring>

namespace ColorMapper
{
namespace
{
// The five groups of four floats match the shader's float4 array exactly.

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
static_assert(sizeof(CameraData) == 80, "Metal camera layout changed");

// A single unsigned integer preserves all 24 face bits and the shade byte.
// Metal's viewport maps positive clip Y toward the top of the Qt image.
const char Shader[] = R"MSL(
#include <metal_stdlib>
using namespace metal;

struct VertexOut
{
  float4 position [[position]];
  uint value [[flat]];
};

vertex VertexOut projectFace(uint index [[vertex_id]],
                             const device packed_float3 *points [[buffer(0)]],
                             constant float4 *camera [[buffer(1)]])
{
  uint face = index / 3u;
  uint base = 3u * face;
  float3 a = float3(points[base]);
  float3 b = float3(points[base + 1u]);
  float3 c = float3(points[base + 2u]);
  float3 n = cross(b - a, c - a);
  float lengthSquared = dot(n, n);
  if (lengthSquared > 0.0f)
    n *= rsqrt(lengthSquared);
  if (dot(n, camera[2].xyz) < 0.0f)
    n = -n;
  uint shade = uint(clamp(155.0f + 96.0f * dot(n, camera[3].xyz), 1.0f, 255.0f));
  float3 v = float3(points[index]) - camera[4].xyz;
  VertexOut result;
  result.position = float4(dot(v, camera[0].xyz) + camera[0].w,
                           dot(v, camera[1].xyz) + camera[1].w,
                           0.5f - dot(v, camera[2].xyz) * camera[2].w, 1.0f);
  result.value = ((face + 1u) << 8u) | shade;
  return result;
}

fragment uint visibleFace(VertexOut inVertex [[stage_in]])
{
  return inVertex.value;
}
)MSL";
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Device resources owned by the Metal renderer.
 *
 * @details The shader writes a packed integer per visible sample. Shared CPU code applies the two
 *    palettes and interprets picks.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct MetalPreview::State
{
   id<MTLDevice> mDevice = nil;
   id<MTLCommandQueue> mQueue = nil;
   id<MTLRenderPipelineState> mPipeline = nil;
   id<MTLDepthStencilState> mDepthTest = nil;
   id<MTLBuffer> mMesh = nil;
   id<MTLTexture> mIds = nil;
   id<MTLTexture> mDepth = nil;
   id<MTLBuffer> mReadback = nil;
   NSUInteger mPitch = 0;
   bool mFailed = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Create the offscreen rendering pipeline.
    *
    * @details The color attachment stores an integer identifier and the depth attachment resolves
    *    occlusion.
    *
    * @param None.
    *
    * @return True when the backend is ready for a mesh.
    */
   //------------------------------------------------------------------------------
   bool initialize()
   {
      mDevice = MTLCreateSystemDefaultDevice();
      if (!mDevice)
      {
         return false;
      }
      mQueue = [mDevice newCommandQueue];
      NSError *tError = nil;
      id<MTLLibrary> tLibrary = [mDevice newLibraryWithSource:[NSString stringWithUTF8String:Shader]
                                                      options:nil
                                                        error:&tError];
      if (!tLibrary)
      {
         qWarning() << "Metal shader compilation mFailed:" << tError.localizedDescription.UTF8String;
         return false;
      }

      MTLRenderPipelineDescriptor *tDesc = [MTLRenderPipelineDescriptor new];
      tDesc.vertexFunction = [tLibrary newFunctionWithName:@"projectFace"];
      tDesc.fragmentFunction = [tLibrary newFunctionWithName:@"visibleFace"];
      tDesc.colorAttachments[0].pixelFormat = MTLPixelFormatR32Uint;
      tDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
      mPipeline = [mDevice newRenderPipelineStateWithDescriptor:tDesc error:&tError];
      if (!mPipeline)
      {
         qWarning() << "Metal mPipeline mFailed:" << tError.localizedDescription.UTF8String;
         return false;
      }
      MTLDepthStencilDescriptor *tTest = [MTLDepthStencilDescriptor new];
      tTest.depthCompareFunction = MTLCompareFunctionLess;
      tTest.depthWriteEnabled = YES;
      mDepthTest = [mDevice newDepthStencilStateWithDescriptor:tTest];
      return mQueue && mDepthTest;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Cache scene geometry in GPU memory.
    *
    * @details Pack positions in triangle order to preserve the face index expected by picking.
    *
    * @param aFaces Triangles in scene order.
    *
    * @return True on successful upload.
    */
   //------------------------------------------------------------------------------
   bool upload(const QVector<Face> &aFaces)
   {
      const NSUInteger tBytes = NSUInteger(aFaces.size()) * 9 * sizeof(float);
      if (tBytes > mDevice.maxBufferLength)
      {
         return false;
      }
      mMesh = [mDevice newBufferWithLength:tBytes options:MTLResourceStorageModeShared];
      if (!mMesh)
      {
         return false;
      }
      float *tOut = static_cast<float *>(mMesh.contents);
      for (const Face &tFace : aFaces)
      {
         for (const QVector3D &tVertex : {tFace.mA, tFace.mB, tFace.mC})
         {
            *tOut++ = tVertex.x();
            *tOut++ = tVertex.y();
            *tOut++ = tVertex.z();
         }
      }
      return true;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Prepare depth and face buffers for the current viewport.
    *
    * @details Align readback rows before allocating the shared buffer.
    *
    * @param aWidth Render width in pixels.
    * @param aHeight Render height in pixels.
    *
    * @return True when the requested dimensions are available.
    */
   //------------------------------------------------------------------------------
   bool resize(NSUInteger aWidth, NSUInteger aHeight)
   {
      if (mIds && mIds.width == aWidth && mIds.height == aHeight)
      {
         return true;
      }
      mIds = nil;
      mDepth = nil;
      mReadback = nil;
      mPitch = (aWidth * sizeof(quint32) + 255) & ~NSUInteger(255);
      if (aWidth > 16384 || aHeight > 16384 || mPitch * aHeight > mDevice.maxBufferLength)
      {
         return false;
      }
      MTLTextureDescriptor *tDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Uint
                                                                                       width:aWidth
                                                                                      height:aHeight
                                                                                   mipmapped:NO];
      tDesc.storageMode = MTLStorageModePrivate;
      tDesc.usage = MTLTextureUsageRenderTarget;
      mIds = [mDevice newTextureWithDescriptor:tDesc];
      tDesc.pixelFormat = MTLPixelFormatDepth32Float;
      mDepth = [mDevice newTextureWithDescriptor:tDesc];
      mReadback = [mDevice newBufferWithLength:mPitch * aHeight options:MTLResourceStorageModeShared];
      return mIds && mDepth && mReadback;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visibility pass and copy the packed result to the CPU.
    *
    * @details Encode drawing and readback in order and inspect completion before reading the result.
    *
    * @param aCamera Projection and lighting data for this frame.
    * @param aCount Number of vertices, three per triangle.
    * @param aPixels Output buffer for packed face IDs and brightness.
    *
    * @return True when the output is ready for recoloring.
    */
   //------------------------------------------------------------------------------
   bool render(const CameraData &aCamera, NSUInteger aCount, quint32 *aPixels)
   {
      id<MTLCommandBuffer> tCommands = [mQueue commandBuffer];
      MTLRenderPassDescriptor *tPass = [MTLRenderPassDescriptor renderPassDescriptor];
      tPass.colorAttachments[0].texture = mIds;
      tPass.colorAttachments[0].loadAction = MTLLoadActionClear;
      tPass.colorAttachments[0].storeAction = MTLStoreActionStore;
      tPass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
      tPass.depthAttachment.texture = mDepth;
      tPass.depthAttachment.clearDepth = 1.0;
      tPass.depthAttachment.loadAction = MTLLoadActionClear;
      tPass.depthAttachment.storeAction = MTLStoreActionDontCare;
      id<MTLRenderCommandEncoder> tDraw = [tCommands renderCommandEncoderWithDescriptor:tPass];
      if (!tDraw)
      {
         return false;
      }
      // Bind the immutable mesh separately from the per-frame camera data.
      [tDraw setRenderPipelineState:mPipeline];
      [tDraw setDepthStencilState:mDepthTest];
      [tDraw setCullMode:MTLCullModeNone];
      [tDraw setVertexBuffer:mMesh offset:0 atIndex:0];
      [tDraw setVertexBytes:&aCamera length:sizeof(aCamera) atIndex:1];
      [tDraw drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:aCount];
      [tDraw endEncoding];

      // Copy the integer texture into CPU-visible memory for Qt picking and shading.
      id<MTLBlitCommandEncoder> tCopy = [tCommands blitCommandEncoder];
      if (!tCopy)
      {
         return false;
      }
      const NSUInteger tWidth = mIds.width, tHeight = mIds.height;
      [tCopy copyFromTexture:mIds
                       sourceSlice:0
                       sourceLevel:0
                      sourceOrigin:MTLOriginMake(0, 0, 0)
                        sourceSize:MTLSizeMake(tWidth, tHeight, 1)
                          toBuffer:mReadback
                 destinationOffset:0
            destinationBytesPerRow:mPitch
          destinationBytesPerImage:mPitch * tHeight];
      [tCopy endEncoding];
      [tCommands commit];
      // Picking and both palettes must consume the same completed camera frame.
      [tCommands waitUntilCompleted];
      // Check GPU completion before exposing any of the readback rows.
      if (tCommands.status != MTLCommandBufferStatusCompleted)
      {
         return false;
      }
      const char *tData = static_cast<const char *>(mReadback.contents);
      for (NSUInteger tRow = 0; tRow < tHeight; ++tRow)
      {
         std::memcpy(aPixels + tRow * tWidth, tData + tRow * mPitch, tWidth * sizeof(quint32));
      }
      return true;
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Initialize MetalPreview for offscreen triangle rendering.
 *
 * @details Device resources are kept in private state so callers need no Objective-C types.
 *
 * @param None.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
MetalPreview::MetalPreview() : mState(new State)
{
}

//------------------------------------------------------------------------------
/**
 * @brief Release resources owned by MetalPreview.
 *
 * @details The private state owns the Objective-C references associated with this renderer.
 *
 * @param None.
 *
 * @return No value is returned by a destructor.
 */
//------------------------------------------------------------------------------
MetalPreview::~MetalPreview() = default;

//------------------------------------------------------------------------------
/**
 * @brief Discard cached GPU geometry before replacing the scene.
 *
 * @details Discard the current mesh when the project changes but retain reusable device state.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MetalPreview::clearMesh()
{
   mState->mMesh = nil;
}

//------------------------------------------------------------------------------
/**
 * @brief Render face IDs and lighting for picking and recoloring both previews.
 *
 * @details A failed GPU operation returns control to the software preview.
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
bool MetalPreview::draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
                        const QVector3D &aRight, const QVector3D &aUp, const QVector3D &aEye, const QVector3D &aLight,
                        float aScale, float aX, float aY, float aRadius, quint32 *aPixels)
{
   @autoreleasepool
   {
      State &tState = *mState;
      if (tState.mFailed || qEnvironmentVariableIntValue("INDX_FORCE_CPU") != 0)
      {
         return false;
      }
      const float tWidth = float(aSize.width()), tHeight = float(aSize.height());
      const QVector3D tRight = aRight * (2.f * aScale / tWidth);
      const QVector3D tUp = aUp * (2.f * aScale / tHeight);
      const CameraData tCamera = {{{tRight.x(), tRight.y(), tRight.z(), 2.f * aX / tWidth - 1.f},
                                   {tUp.x(), tUp.y(), tUp.z(), 1.f - 2.f * aY / tHeight},
                                   {aEye.x(), aEye.y(), aEye.z(), .49f / aRadius},
                                   {aLight.x(), aLight.y(), aLight.z(), 0.f},
                                   {aCenter.x(), aCenter.y(), aCenter.z(), 0.f}}};
      if ((!tState.mPipeline && !tState.initialize()) || (!tState.mMesh && !tState.upload(aFaces)) ||
          !tState.resize(aSize.width(), aSize.height()) ||
          !tState.render(tCamera, NSUInteger(aFaces.size()) * 3, aPixels))
      {
         qWarning() << "3MFColorMixMapper preview: Metal unavailable, switching to CPU";
         mState.reset(new State);
         mState->mFailed = true;
         return false;
      }
      return true;
   }
}
} // namespace ColorMapper

// UNCLASSIFIED
