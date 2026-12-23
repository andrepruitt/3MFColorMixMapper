#include "OpenGLPreview.h"
#include <QDebug>
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#include <EGL/egl.h>

namespace
{
// One instance per triangle. All three invocations see the same positions,
// so flat lighting and the face ID stay independent of winding.
const char VertexSource[] = R"GLSL(#version 330 core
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

const char FragmentSource[] = R"GLSL(#version 330 core
flat in uint faceAndShade;
layout(location = 0) out uint result;
void main() { result = faceAndShade; }
)GLSL";

/** Restore the caller's EGL binding even when shader or buffer setup fails. */
struct Binding
{
  EGLenum api = eglQueryAPI();
  EGLDisplay display = eglGetCurrentDisplay();
  EGLContext context = eglGetCurrentContext();
  EGLSurface draw = eglGetCurrentSurface(EGL_DRAW);
  EGLSurface read = eglGetCurrentSurface(EGL_READ);

  ~Binding()
  {
    const EGLDisplay tActive = eglGetCurrentDisplay();
    if (tActive != EGL_NO_DISPLAY && eglGetCurrentContext() != context)
      eglMakeCurrent(tActive, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglBindAPI(api);
    if (context != EGL_NO_CONTEXT)
      eglMakeCurrent(display, draw, read, context);
  }
};

bool attachShader(GLuint aProgram, GLenum aType, const char *aSource)
{
  const GLuint tShader = glCreateShader(aType);
  if (!tShader)
    return false;
  glShaderSource(tShader, 1, &aSource, nullptr);
  glCompileShader(tShader);
  GLint tOk = 0;
  glGetShaderiv(tShader, GL_COMPILE_STATUS, &tOk);
  if (tOk)
    glAttachShader(aProgram, tShader);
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

/** Private, unshared context. The framebuffer never depends on a window
 * surface, and the widget can continue painting with Qt's raster engine. */
struct OpenGLPreview::State
{
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLSurface surface = EGL_NO_SURFACE;
  EGLContext context = EGL_NO_CONTEXT;
  GLuint program = 0, vao = 0, mesh = 0, framebuffer = 0, ids = 0, depth = 0;
  GLint camera = -1;
  QSize size;
  bool uploaded = false;

  ~State()
  {
    // Destroying this unshared context releases its buffers and shaders.
    // The default EGL display may also belong to Qt, so do not terminate it.
    if (context != EGL_NO_CONTEXT)
      eglDestroyContext(display, context);
    if (surface != EGL_NO_SURFACE)
      eglDestroySurface(display, surface);
  }

  bool activate()
  {
    if (!eglBindAPI(EGL_OPENGL_API))
      return false;
    if (context == EGL_NO_CONTEXT)
    {
      display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
      if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr))
        return false;
      const EGLint tConfigAttrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE,
                                     EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_NONE};
      EGLConfig tConfig = nullptr;
      EGLint tCount = 0;
      if (!eglChooseConfig(display, tConfigAttrs, &tConfig, 1, &tCount) || tCount != 1)
        return false;
      const EGLint tSurfaceAttrs[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
      surface = eglCreatePbufferSurface(display, tConfig, tSurfaceAttrs);
      if (surface == EGL_NO_SURFACE)
        return false;
      const EGLint tContextAttrs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
                                      EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                      EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
      context = eglCreateContext(display, tConfig, EGL_NO_CONTEXT, tContextAttrs);
    }
    return context != EGL_NO_CONTEXT && eglMakeCurrent(display, surface, surface, context);
  }

  bool initialize()
  {
    const GLubyte *tName = glGetString(GL_RENDERER);
    if (!tName)
      return false;
    const QByteArray tRenderer(reinterpret_cast<const char *>(tName));
    qInfo() << "3MFColorMixMapper OpenGL renderer:" << tRenderer;
    const QByteArray tLower = tRenderer.toLower();
    if (!qEnvironmentVariableIntValue("INDX_ALLOW_SOFTWARE_GL") &&
        (tLower.contains("llvmpipe") || tLower.contains("softpipe") ||
         tLower.contains("swrast") || tLower.contains("software rasterizer") ||
         tLower.contains("swiftshader")))
      return false;

    program = glCreateProgram();
    if (!program || !attachShader(program, GL_VERTEX_SHADER, VertexSource) ||
        !attachShader(program, GL_FRAGMENT_SHADER, FragmentSource))
      return false;
    glLinkProgram(program);
    GLint tLinked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &tLinked);
    if (!tLinked)
    {
      char tLog[1024] = {};
      glGetProgramInfoLog(program, sizeof(tLog), nullptr, tLog);
      qWarning() << "3MFColorMixMapper OpenGL link:" << tLog;
      return false;
    }
    glUseProgram(program);
    camera = glGetUniformLocation(program, "camera[0]");
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &mesh);
    glBindBuffer(GL_ARRAY_BUFFER, mesh);
    for (GLuint i = 0; i < 3; ++i)
    {
      glEnableVertexAttribArray(i);
      glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float),
                            reinterpret_cast<const void *>(i * 3 * sizeof(float)));
      glVertexAttribDivisor(i, 1);
    }
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glGenRenderbuffers(1, &ids);
    glGenRenderbuffers(1, &depth);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    return camera >= 0 && glGetError() == GL_NO_ERROR;
  }

  /** Stream directly into mapped storage once per scene. */
  bool upload(const QVector<Face> &aFaces)
  {
    const GLsizeiptr tBytes = GLsizeiptr(aFaces.size()) * 9 * sizeof(float);
    glBufferData(GL_ARRAY_BUFFER, tBytes, nullptr, GL_STATIC_DRAW);
    if (glGetError() != GL_NO_ERROR)
      return false;
    float *tOut = static_cast<float *>(glMapBufferRange(GL_ARRAY_BUFFER, 0, tBytes,
                                                        GL_MAP_WRITE_BIT));
    if (!tOut)
      return false;
    for (const Face &f : aFaces)
      for (const QVector3D &p : {f.a, f.b, f.c})
      {
        *tOut++ = p.x();
        *tOut++ = p.y();
        *tOut++ = p.z();
      }
    uploaded = glUnmapBuffer(GL_ARRAY_BUFFER) == GL_TRUE;
    return uploaded;
  }

  bool resize(const QSize &aSize)
  {
    if (size == aSize)
      return true;
    glBindRenderbuffer(GL_RENDERBUFFER, ids);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_R32UI, aSize.width(), aSize.height());
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, ids);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, aSize.width(), aSize.height());
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    glViewport(0, 0, aSize.width(), aSize.height());
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE ||
        glGetError() != GL_NO_ERROR)
      return false;
    size = aSize;
    return true;
  }

  bool render(const float *aCamera, GLsizei aCount, quint32 *aPixels)
  {
    const GLuint tClear[4] = {};
    const GLfloat tFar = 1.f;
    glClearBufferuiv(GL_COLOR, 0, tClear);
    glClearBufferfv(GL_DEPTH, 0, &tFar);
    glUniform4fv(camera, 5, aCamera);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 3, aCount);
    glReadPixels(0, 0, size.width(), size.height(), GL_RED_INTEGER, GL_UNSIGNED_INT, aPixels);
    return glGetError() == GL_NO_ERROR;
  }
};

OpenGLPreview::OpenGLPreview() : mState(new State) {}
OpenGLPreview::~OpenGLPreview() = default;

void OpenGLPreview::clearMesh()
{
  if (mState)
    mState->uploaded = false;
}

bool OpenGLPreview::draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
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
  const float tCamera[] = {r.x(), r.y(), r.z(), 2.f * aX / w - 1.f,
                           u.x(), u.y(), u.z(), 2.f * aY / h - 1.f,
                           aEye.x(), aEye.y(), aEye.z(), .98f / aRadius,
                           aLight.x(), aLight.y(), aLight.z(), 0.f,
                           aCenter.x(), aCenter.y(), aCenter.z(), 0.f};
  bool tOk = false;
  {
    Binding tRestore;
    tOk = s.activate() && (s.program || s.initialize()) && (s.uploaded || s.upload(aFaces)) &&
          s.resize(aSize) && s.render(tCamera, GLsizei(aFaces.size()), aPixels);
  }
  if (!tOk)
  {
    qWarning() << "3MFColorMixMapper preview: OpenGL unavailable, switching to CPU";
    mState.reset();
  }
  return tOk;
}
