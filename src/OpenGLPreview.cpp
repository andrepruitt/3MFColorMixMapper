// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file OpenGLPreview.cpp
 * @brief Resolve visible faces with an offscreen OpenGL context.
 * @date 2026-12-25
 *
 * @details The Linux renderer uses integer pixels for picking. The shared preview can fall back to
 *    software when a context is unavailable.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "OpenGLPreview.hpp"
#include <QDebug>
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#include <EGL/egl.h>

namespace ColorMapper
{
namespace
{
// One instance per triangle. All three invocations see the same positions,
// so flat lighting and the face ID stay independent of winding.
const char tVertexSource[] = R"GLSL(#version 330 core
layout(location = 0) in vec3 a;
layout(location = 1) in vec3 b;
layout(location = 2) in vec3 c;
uniform vec4 camera[5];
flat out uint faceAndShade;
void main()
{
  vec3 v = (gl_VertexID == 0 ? a : (gl_VertexID == 1 ? b : c)) - camera[4].xyz;
  vec3 n = cross(b - a, c - a);
  float len2 = dot(n, n);
  if (len2 > 0.0)
    n *= inversesqrt(len2);
  if (dot(n, camera[2].xyz) < 0.0)
    n = -n;
  uint shade = uint(clamp(155.0 + 96.0 * dot(n, camera[3].xyz), 1.0, 255.0));
  faceAndShade = ((uint(gl_InstanceID) + 1u) << 8u) | shade;
  // glReadPixels starts at the bottom. Invert clip Y so row zero is Qt's top.
  gl_Position = vec4(dot(v, camera[0].xyz) + camera[0].w,
                     -dot(v, camera[1].xyz) + camera[1].w,
                     -dot(v, camera[2].xyz) * camera[2].w, 1.0);
}
)GLSL";

const char tFragmentSource[] = R"GLSL(#version 330 core
flat in uint faceAndShade;
layout(location = 0) out uint result;
void main() { result = faceAndShade; }
)GLSL";

//------------------------------------------------------------------------------
/**
 * @brief Restore the caller's EGL binding even when shader or buffer setup fails.
 *
 * @details Capture both read and draw surfaces along with the current context so the caller can
 *    resume rendering after the preview pass.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Binding
{
   EGLenum mApi = eglQueryAPI();
   EGLDisplay mDisplay = eglGetCurrentDisplay();
   EGLContext mContext = eglGetCurrentContext();
   EGLSurface mDraw = eglGetCurrentSurface(EGL_DRAW);
   EGLSurface mRead = eglGetCurrentSurface(EGL_READ);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the previous context binding when the offscreen pass ends.
    *
    * @details Restore the calling thread's previous context binding on scope exit.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~Binding()
   {
      const EGLDisplay tActive = eglGetCurrentDisplay();
      if (tActive != EGL_NO_DISPLAY && eglGetCurrentContext() != mContext)
      {
         eglMakeCurrent(tActive, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      }
      eglBindAPI(mApi);
      if (mContext != EGL_NO_CONTEXT)
      {
         eglMakeCurrent(mDisplay, mDraw, mRead, mContext);
      }
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Compile and attach one stage to the offscreen shader program.
 *
 * @details Compilation must succeed before the shader can participate in program linking.
 *
 * @param aProgram Program receiving the compiled shader.
 * @param aType OpenGL shader stage.
 * @param aSource GLSL source text.
 *
 * @return True when the stage was compiled and attached.
 */
//------------------------------------------------------------------------------
bool attachShader(GLuint aProgram, GLenum aType, const char *aSource)
{
   const GLuint tShader = glCreateShader(aType);
   if (!tShader)
   {
      return false;
   }
   glShaderSource(tShader, 1, &aSource, nullptr);
   glCompileShader(tShader);
   GLint tOk = 0;
   glGetShaderiv(tShader, GL_COMPILE_STATUS, &tOk);
   if (tOk)
   {
      glAttachShader(aProgram, tShader);
   }
   else
   {
      char tLog[1024] = {};
      glGetShaderInfoLog(tShader, sizeof(tLog), nullptr, tLog);
      qWarning() << "3MFColorMixMapper OpenGL shader:" << tLog;
   }
   glDeleteShader(tShader);
   return tOk != 0;
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Device resources owned by the OpenGL renderer.
 *
 * @details The Linux renderer uses integer pixels for picking. The shared preview can fall back to
 *    software when a context is unavailable.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct OpenGLPreview::State
{
   EGLDisplay mDisplay = EGL_NO_DISPLAY;
   EGLSurface mSurface = EGL_NO_SURFACE;
   EGLContext mContext = EGL_NO_CONTEXT;
   GLuint mProgram = 0, mVao = 0, mMesh = 0, mFramebuffer = 0, mIds = 0, mDepth = 0;
   GLint mCamera = -1;
   QSize mSize;
   bool mUploaded = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Release graphics resources with the offscreen context active.
    *
    * @details Release objects while their owning context is available.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~State()
   {
      // Destroying this unshared context releases its buffers and shaders.
      // The default EGL display may also belong to Qt, so do not terminate it.
      if (mContext != EGL_NO_CONTEXT)
      {
         eglDestroyContext(mDisplay, mContext);
      }
      if (mSurface != EGL_NO_SURFACE)
      {
         eglDestroySurface(mDisplay, mSurface);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Make the offscreen surface current for this render pass.
    *
    * @details Establish an offscreen context for the current thread.
    *
    * @param None.
    *
    * @return True if the context can be used.
    */
   //------------------------------------------------------------------------------
   bool activate()
   {
      if (!eglBindAPI(EGL_OPENGL_API))
      {
         return false;
      }
      if (mContext == EGL_NO_CONTEXT)
      {
         mDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
         if (mDisplay == EGL_NO_DISPLAY || !eglInitialize(mDisplay, nullptr, nullptr))
         {
            return false;
         }
         const EGLint tConfigAttrs[] = {
             EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_NONE};
         EGLConfig tConfig = nullptr;
         EGLint tCount = 0;
         if (!eglChooseConfig(mDisplay, tConfigAttrs, &tConfig, 1, &tCount) || tCount != 1)
         {
            return false;
         }
         const EGLint tSurfaceAttrs[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
         mSurface = eglCreatePbufferSurface(mDisplay, tConfig, tSurfaceAttrs);
         if (mSurface == EGL_NO_SURFACE)
         {
            return false;
         }
         const EGLint tContextAttrs[] = {EGL_CONTEXT_MAJOR_VERSION,
                                         3,
                                         EGL_CONTEXT_MINOR_VERSION,
                                         3,
                                         EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                         EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                         EGL_NONE};
         mContext = eglCreateContext(mDisplay, tConfig, EGL_NO_CONTEXT, tContextAttrs);
      }
      return mContext != EGL_NO_CONTEXT && eglMakeCurrent(mDisplay, mSurface, mSurface, mContext);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Create the offscreen rendering pipeline.
    *
    * @details Set up the integer output and depth resources required by picking.
    *
    * @param None.
    *
    * @return True when the backend is ready for a mesh.
    */
   //------------------------------------------------------------------------------
   bool initialize()
   {
      const GLubyte *tName = glGetString(GL_RENDERER);
      if (!tName)
      {
         return false;
      }
      const QByteArray tRenderer(reinterpret_cast<const char *>(tName));
      qInfo() << "3MFColorMixMapper OpenGL renderer:" << tRenderer;
      const QByteArray tLower = tRenderer.toLower();
      if (!qEnvironmentVariableIntValue("INDX_ALLOW_SOFTWARE_GL") &&
          (tLower.contains("llvmpipe") || tLower.contains("softpipe") || tLower.contains("swrast") ||
           tLower.contains("software rasterizer") || tLower.contains("swiftshader")))
      {
         return false;
      }

      // Link the shader stages before looking up any program-specific bindings.
      mProgram = glCreateProgram();
      if (!mProgram || !attachShader(mProgram, GL_VERTEX_SHADER, tVertexSource) ||
          !attachShader(mProgram, GL_FRAGMENT_SHADER, tFragmentSource))
      {
         return false;
      }
      glLinkProgram(mProgram);
      GLint tLinked = 0;
      glGetProgramiv(mProgram, GL_LINK_STATUS, &tLinked);
      if (!tLinked)
      {
         char tLog[1024] = {};
         glGetProgramInfoLog(mProgram, sizeof(tLog), nullptr, tLog);
         qWarning() << "3MFColorMixMapper OpenGL link:" << tLog;
         return false;
      }
      glUseProgram(mProgram);
      mCamera = glGetUniformLocation(mProgram, "camera[0]");
      glGenVertexArrays(1, &mVao);
      glBindVertexArray(mVao);
      glGenBuffers(1, &mMesh);
      glBindBuffer(GL_ARRAY_BUFFER, mMesh);
      for (GLuint tI = 0; tI < 3; ++tI)
      {
         glEnableVertexAttribArray(tI);
         glVertexAttribPointer(tI, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float),
                               reinterpret_cast<const void *>(tI * 3 * sizeof(float)));
         glVertexAttribDivisor(tI, 1);
      }
      // Create the offscreen destination used for depth-tested picking.
      glGenFramebuffers(1, &mFramebuffer);
      glBindFramebuffer(GL_FRAMEBUFFER, mFramebuffer);
      glGenRenderbuffers(1, &mIds);
      glGenRenderbuffers(1, &mDepth);
      glEnable(GL_DEPTH_TEST);
      glDepthFunc(GL_LESS);
      return mCamera >= 0 && glGetError() == GL_NO_ERROR;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Cache scene geometry in GPU memory.
    *
    * @details Preserve the original face order when transferring vertices to the device.
    *
    * @param aFaces Triangles in scene order.
    *
    * @return True on successful upload.
    */
   //------------------------------------------------------------------------------
   bool upload(const QVector<Face> &aFaces)
   {
      const GLsizeiptr tBytes = GLsizeiptr(aFaces.size()) * 9 * sizeof(float);
      glBufferData(GL_ARRAY_BUFFER, tBytes, nullptr, GL_STATIC_DRAW);
      if (glGetError() != GL_NO_ERROR)
      {
         return false;
      }
      float *tOut = static_cast<float *>(glMapBufferRange(GL_ARRAY_BUFFER, 0, tBytes, GL_MAP_WRITE_BIT));
      if (!tOut)
      {
         return false;
      }
      for (const Face &tF : aFaces)
      {
         for (const QVector3D &tP : {tF.mA, tF.mB, tF.mC})
         {
            *tOut++ = tP.x();
            *tOut++ = tP.y();
            *tOut++ = tP.z();
         }
      }
      mUploaded = glUnmapBuffer(GL_ARRAY_BUFFER) == GL_TRUE;
      return mUploaded;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Prepare depth and face buffers for the current viewport.
    *
    * @details Allocate attachments at the requested sample resolution.
    *
    * @param aSize Render target dimensions in pixels.
    *
    * @return True when the requested dimensions are available.
    */
   //------------------------------------------------------------------------------
   bool resize(const QSize &aSize)
   {
      if (mSize == aSize)
      {
         return true;
      }
      glBindRenderbuffer(GL_RENDERBUFFER, mIds);
      glRenderbufferStorage(GL_RENDERBUFFER, GL_R32UI, aSize.width(), aSize.height());
      glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, mIds);
      glBindRenderbuffer(GL_RENDERBUFFER, mDepth);
      glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, aSize.width(), aSize.height());
      glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mDepth);
      glViewport(0, 0, aSize.width(), aSize.height());
      if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || glGetError() != GL_NO_ERROR)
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
    * @details Read back the integer visibility values in the order expected by the Qt image.
    *
    * @param aCamera Projection and lighting data for this frame.
    * @param aCount Number of triangles.
    * @param aPixels Output buffer for packed face IDs and brightness.
    *
    * @return True when the output is ready for recoloring.
    */
   //------------------------------------------------------------------------------
   bool render(const float *aCamera, GLsizei aCount, quint32 *aPixels)
   {
      const GLuint tClear[4] = {};
      const GLfloat tFar = 1.f;
      glClearBufferuiv(GL_COLOR, 0, tClear);
      glClearBufferfv(GL_DEPTH, 0, &tFar);
      glUniform4fv(mCamera, 5, aCamera);
      glDrawArraysInstanced(GL_TRIANGLES, 0, 3, aCount);
      glReadPixels(0, 0, mSize.width(), mSize.height(), GL_RED_INTEGER, GL_UNSIGNED_INT, aPixels);
      return glGetError() == GL_NO_ERROR;
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Initialize OpenGLPreview for offscreen triangle rendering.
 *
 * @details Hide OpenGL handles from the cross-platform widget interface.
 *
 * @param None.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
OpenGLPreview::OpenGLPreview() : mState(new State)
{
}

//------------------------------------------------------------------------------
/**
 * @brief Release resources owned by OpenGLPreview.
 *
 * @details The state object owns cleanup of the offscreen resources.
 *
 * @param None.
 *
 * @return No value is returned by a destructor.
 */
//------------------------------------------------------------------------------
OpenGLPreview::~OpenGLPreview() = default;

//------------------------------------------------------------------------------
/**
 * @brief Discard cached GPU geometry before replacing the scene.
 *
 * @details Invalidate uploaded positions when a new model replaces the current scene.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void OpenGLPreview::clearMesh()
{
   if (mState)
   {
      mState->mUploaded = false;
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Render face IDs and lighting for picking and recoloring both previews.
 *
 * @details A failed hardware pass allows the shared view to use its software implementation.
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
bool OpenGLPreview::draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
                         const QVector3D &aRight, const QVector3D &aUp, const QVector3D &aEye, const QVector3D &aLight,
                         float aScale, float aX, float aY, float aRadius, quint32 *aPixels)
{
   if (!mState || qEnvironmentVariableIntValue("INDX_FORCE_CPU"))
   {
      return false;
   }
   State &tS = *mState;
   const float tW = float(aSize.width()), tH = float(aSize.height());
   const QVector3D tR = aRight * (2.f * aScale / tW);
   const QVector3D tU = aUp * (2.f * aScale / tH);
   const float tCamera[] = {tR.x(),      tR.y(),      tR.z(),      2.f * aX / tW - 1.f,
                            tU.x(),      tU.y(),      tU.z(),      2.f * aY / tH - 1.f,
                            aEye.x(),    aEye.y(),    aEye.z(),    .98f / aRadius,
                            aLight.x(),  aLight.y(),  aLight.z(),  0.f,
                            aCenter.x(), aCenter.y(), aCenter.z(), 0.f};
   bool tOk = false;
   {
      Binding tRestore;
      tOk = tS.activate() && (tS.mProgram || tS.initialize()) && (tS.mUploaded || tS.upload(aFaces)) &&
            tS.resize(aSize) && tS.render(tCamera, GLsizei(aFaces.size()), aPixels);
   }
   if (!tOk)
   {
      qWarning() << "3MFColorMixMapper preview: OpenGL unavailable, switching to CPU";
      mState.reset();
   }
   return tOk;
}
} // namespace ColorMapper

// UNCLASSIFIED
