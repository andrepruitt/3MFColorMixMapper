#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "MetalPreview.h"
#include <QDebug>
#include <cstring>

namespace
{
// The five groups of four floats match the shader's float4 array exactly.
struct CameraData
{
  float rows[5][4];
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

struct MetalPreview::State
{
  id<MTLDevice> device = nil;
  id<MTLCommandQueue> queue = nil;
  id<MTLRenderPipelineState> pipeline = nil;
  id<MTLDepthStencilState> depthTest = nil;
  id<MTLBuffer> mesh = nil;
  id<MTLTexture> ids = nil;
  id<MTLTexture> depth = nil;
  id<MTLBuffer> readback = nil;
  NSUInteger pitch = 0;
  bool failed = false;

  bool initialize()
  {
    device = MTLCreateSystemDefaultDevice();
    if (!device)
      return false;
    queue = [device newCommandQueue];
    NSError *tError = nil;
    id<MTLLibrary> tLibrary =
        [device newLibraryWithSource:[NSString stringWithUTF8String:Shader]
                             options:nil error:&tError];
    if (!tLibrary)
    {
      qWarning() << "Metal shader compilation failed:" << tError.localizedDescription.UTF8String;
      return false;
    }

    MTLRenderPipelineDescriptor *tDesc = [MTLRenderPipelineDescriptor new];
    tDesc.vertexFunction = [tLibrary newFunctionWithName:@"projectFace"];
    tDesc.fragmentFunction = [tLibrary newFunctionWithName:@"visibleFace"];
    tDesc.colorAttachments[0].pixelFormat = MTLPixelFormatR32Uint;
    tDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    pipeline = [device newRenderPipelineStateWithDescriptor:tDesc error:&tError];
    if (!pipeline)
    {
      qWarning() << "Metal pipeline failed:" << tError.localizedDescription.UTF8String;
      return false;
    }
    MTLDepthStencilDescriptor *tTest = [MTLDepthStencilDescriptor new];
    tTest.depthCompareFunction = MTLCompareFunctionLess;
    tTest.depthWriteEnabled = YES;
    depthTest = [device newDepthStencilStateWithDescriptor:tTest];
    return queue && depthTest;
  }

  /** Upload only when the project changes. Vertex order is the original face ID. */
  bool upload(const QVector<Face> &aFaces)
  {
    const NSUInteger tBytes = NSUInteger(aFaces.size()) * 9 * sizeof(float);
    if (tBytes > device.maxBufferLength)
      return false;
    mesh = [device newBufferWithLength:tBytes options:MTLResourceStorageModeShared];
    if (!mesh)
      return false;
    float *tOut = static_cast<float *>(mesh.contents);
    for (const Face &f : aFaces)
      for (const QVector3D &v : {f.a, f.b, f.c})
      {
        *tOut++ = v.x();
        *tOut++ = v.y();
        *tOut++ = v.z();
      }
    return true;
  }

  /** Private render targets and a row-aligned shared buffer also work on
   * discrete GPUs. Never read a private texture directly from the CPU. */
  bool resize(NSUInteger aWidth, NSUInteger aHeight)
  {
    if (ids && ids.width == aWidth && ids.height == aHeight)
      return true;
    ids = nil;
    depth = nil;
    readback = nil;
    pitch = (aWidth * sizeof(quint32) + 255) & ~NSUInteger(255);
    if (aWidth > 16384 || aHeight > 16384 || pitch * aHeight > device.maxBufferLength)
      return false;
    MTLTextureDescriptor *tDesc =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Uint
                                                           width:aWidth height:aHeight mipmapped:NO];
    tDesc.storageMode = MTLStorageModePrivate;
    tDesc.usage = MTLTextureUsageRenderTarget;
    ids = [device newTextureWithDescriptor:tDesc];
    tDesc.pixelFormat = MTLPixelFormatDepth32Float;
    depth = [device newTextureWithDescriptor:tDesc];
    readback = [device newBufferWithLength:pitch * aHeight options:MTLResourceStorageModeShared];
    return ids && depth && readback;
  }

  bool render(const CameraData &aCamera, NSUInteger aCount, quint32 *aPixels)
  {
    id<MTLCommandBuffer> tCommands = [queue commandBuffer];
    MTLRenderPassDescriptor *tPass = [MTLRenderPassDescriptor renderPassDescriptor];
    tPass.colorAttachments[0].texture = ids;
    tPass.colorAttachments[0].loadAction = MTLLoadActionClear;
    tPass.colorAttachments[0].storeAction = MTLStoreActionStore;
    tPass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
    tPass.depthAttachment.texture = depth;
    tPass.depthAttachment.clearDepth = 1.0;
    tPass.depthAttachment.loadAction = MTLLoadActionClear;
    tPass.depthAttachment.storeAction = MTLStoreActionDontCare;
    id<MTLRenderCommandEncoder> tDraw = [tCommands renderCommandEncoderWithDescriptor:tPass];
    if (!tDraw)
      return false;
    [tDraw setRenderPipelineState:pipeline];
    [tDraw setDepthStencilState:depthTest];
    [tDraw setCullMode:MTLCullModeNone];
    [tDraw setVertexBuffer:mesh offset:0 atIndex:0];
    [tDraw setVertexBytes:&aCamera length:sizeof(aCamera) atIndex:1];
    [tDraw drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:aCount];
    [tDraw endEncoding];

    id<MTLBlitCommandEncoder> tCopy = [tCommands blitCommandEncoder];
    if (!tCopy)
      return false;
    const NSUInteger w = ids.width, h = ids.height;
    [tCopy copyFromTexture:ids sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                sourceSize:MTLSizeMake(w, h, 1) toBuffer:readback destinationOffset:0
       destinationBytesPerRow:pitch destinationBytesPerImage:pitch * h];
    [tCopy endEncoding];
    [tCommands commit];
    // Picking and both palettes must consume the same completed camera frame.
    [tCommands waitUntilCompleted];
    if (tCommands.status != MTLCommandBufferStatusCompleted)
      return false;
    const char *tData = static_cast<const char *>(readback.contents);
    for (NSUInteger y = 0; y < h; ++y)
      std::memcpy(aPixels + y * w, tData + y * pitch, w * sizeof(quint32));
    return true;
  }
};

MetalPreview::MetalPreview() : mState(new State) {}
MetalPreview::~MetalPreview() = default;

void MetalPreview::clearMesh() { mState->mesh = nil; }

bool MetalPreview::draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
                        const QVector3D &aRight, const QVector3D &aUp, const QVector3D &aEye,
                        const QVector3D &aLight, float aScale, float aX, float aY, float aRadius,
                        quint32 *aPixels)
{
  @autoreleasepool
  {
    State &s = *mState;
    if (s.failed || qEnvironmentVariableIntValue("INDX_FORCE_CPU") != 0)
      return false;
    const float w = float(aSize.width()), h = float(aSize.height());
    const QVector3D r = aRight * (2.f * aScale / w);
    const QVector3D u = aUp * (2.f * aScale / h);
    const CameraData tCamera = {{{r.x(), r.y(), r.z(), 2.f * aX / w - 1.f},
                                 {u.x(), u.y(), u.z(), 1.f - 2.f * aY / h},
                                 {aEye.x(), aEye.y(), aEye.z(), .49f / aRadius},
                                 {aLight.x(), aLight.y(), aLight.z(), 0.f},
                                 {aCenter.x(), aCenter.y(), aCenter.z(), 0.f}}};
    if ((!s.pipeline && !s.initialize()) || (!s.mesh && !s.upload(aFaces)) ||
        !s.resize(aSize.width(), aSize.height()) ||
        !s.render(tCamera, NSUInteger(aFaces.size()) * 3, aPixels))
    {
      qWarning() << "3MFColorMixMapper preview: Metal unavailable, switching to CPU";
      mState.reset(new State);
      mState->failed = true;
      return false;
    }
    return true;
  }
}
