#pragma once

#include <cstdint>
#include <cstddef>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace akira::rhi {

using GLenum = unsigned int;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLbyte = signed char;
using GLshort = short;
using GLint = int;
using GLsizei = int;
using GLubyte = unsigned char;
using GLushort = unsigned short;
using GLuint = unsigned int;
using GLfloat = float;
using GLclampf = float;
using GLdouble = double;
using GLclampd = double;
using GLvoid = void;
using GLchar = char;
using GLsizeiptr = ptrdiff_t;
using GLintptr = ptrdiff_t;

// OpenGL Constants
inline constexpr GLenum GL_COLOR_BUFFER_BIT        = 0x00004000;
inline constexpr GLenum GL_DEPTH_BUFFER_BIT        = 0x00000100;
inline constexpr GLenum GL_FALSE                   = 0;
inline constexpr GLenum GL_TRUE                    = 1;
inline constexpr GLenum GL_TRIANGLES               = 0x0004;
inline constexpr GLenum GL_FLOAT                   = 0x1406;
inline constexpr GLenum GL_UNSIGNED_BYTE           = 0x1401;
inline constexpr GLenum GL_UNSIGNED_INT            = 0x1405;
inline constexpr GLenum GL_ARRAY_BUFFER            = 0x8892;
inline constexpr GLenum GL_ELEMENT_ARRAY_BUFFER    = 0x8893;
inline constexpr GLenum GL_STATIC_DRAW             = 0x88E4;
inline constexpr GLenum GL_DYNAMIC_DRAW            = 0x88E8;
inline constexpr GLenum GL_FRAGMENT_SHADER         = 0x8B30;
inline constexpr GLenum GL_VERTEX_SHADER           = 0x8B31;
inline constexpr GLenum GL_COMPILE_STATUS          = 0x8B81;
inline constexpr GLenum GL_LINK_STATUS             = 0x8B82;
inline constexpr GLenum GL_INFO_LOG_LENGTH         = 0x8B84;
inline constexpr GLenum GL_TEXTURE_2D              = 0x0DE1;
inline constexpr GLenum GL_TEXTURE0                = 0x84C0;
inline constexpr GLenum GL_RGBA                    = 0x1908;
inline constexpr GLenum GL_RGB                     = 0x1907;
inline constexpr GLenum GL_NEAREST                 = 0x2600;
inline constexpr GLenum GL_LINEAR                  = 0x2601;
inline constexpr GLenum GL_TEXTURE_MAG_FILTER      = 0x2800;
inline constexpr GLenum GL_TEXTURE_MIN_FILTER      = 0x2801;
inline constexpr GLenum GL_TEXTURE_WRAP_S          = 0x2802;
inline constexpr GLenum GL_TEXTURE_WRAP_T          = 0x2803;
inline constexpr GLenum GL_CLAMP_TO_EDGE           = 0x812F;
inline constexpr GLenum GL_REPEAT                  = 0x2901;
inline constexpr GLenum GL_BLEND                   = 0x0BE2;
inline constexpr GLenum GL_SRC_ALPHA               = 0x0302;
inline constexpr GLenum GL_ONE_MINUS_SRC_ALPHA     = 0x0303;
inline constexpr GLenum GL_SCISSOR_TEST            = 0x0C11;

// WGL Constants
inline constexpr int WGL_CONTEXT_MAJOR_VERSION_ARB = 0x2091;
inline constexpr int WGL_CONTEXT_MINOR_VERSION_ARB = 0x2092;
inline constexpr int WGL_CONTEXT_FLAGS_ARB         = 0x2094;
inline constexpr int WGL_CONTEXT_PROFILE_MASK_ARB  = 0x9126;
inline constexpr int WGL_CONTEXT_CORE_PROFILE_BIT_ARB = 0x00000001;

// Function pointer typedefs
using PFNGLGENVERTEXARRAYSPROC       = void (APIENTRY *)(GLsizei n, GLuint *arrays);
using PFNGLBINDVERTEXARRAYPROC       = void (APIENTRY *)(GLuint array);
using PFNGLDELETEVERTEXARRAYSPROC     = void (APIENTRY *)(GLsizei n, const GLuint *arrays);
using PFNGLGENBUFFERSPROC            = void (APIENTRY *)(GLsizei n, GLuint *buffers);
using PFNGLBINDBUFFERPROC            = void (APIENTRY *)(GLenum target, GLuint buffer);
using PFNGLBUFFERDATAPROC            = void (APIENTRY *)(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
using PFNGLBUFFERSUBDATAPROC         = void (APIENTRY *)(GLenum target, GLintptr offset, GLsizeiptr size, const void *data);
using PFNGLDELETEBUFFERSPROC         = void (APIENTRY *)(GLsizei n, const GLuint *buffers);
using PFNGLVERTEXATTRIBPOINTERPROC   = void (APIENTRY *)(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer);
using PFNGLENABLEVERTEXATTRIBARRAYPROC = void (APIENTRY *)(GLuint index);
using PFNGLDISABLEVERTEXATTRIBARRAYPROC = void (APIENTRY *)(GLuint index);

using PFNGLCREATESHADERPROC          = GLuint (APIENTRY *)(GLenum type);
using PFNGLSHADERSOURCEPROC          = void (APIENTRY *)(GLuint shader, GLsizei count, const GLchar *const*string, const GLint *length);
using PFNGLCOMPILESHADERPROC         = void (APIENTRY *)(GLuint shader);
using PFNGLGETSHADERIVPROC           = void (APIENTRY *)(GLuint shader, GLenum pname, GLint *params);
using PFNGLGETSHADERINFOLOGPROC      = void (APIENTRY *)(GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
using PFNGLDELETESHADERPROC          = void (APIENTRY *)(GLuint shader);

using PFNGLCREATEPROGRAMPROC         = GLuint (APIENTRY *)(void);
using PFNGLATTACHSHADERPROC          = void (APIENTRY *)(GLuint program, GLuint shader);
using PFNGLLINKPROGRAMPROC           = void (APIENTRY *)(GLuint program);
using PFNGLGETPROGRAMIVPROC          = void (APIENTRY *)(GLuint program, GLenum pname, GLint *params);
using PFNGLGETPROGRAMINFOLOGPROC     = void (APIENTRY *)(GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
using PFNGLUSEPROGRAMPROC            = void (APIENTRY *)(GLuint program);
using PFNGLDELETEPROGRAMPROC         = void (APIENTRY *)(GLuint program);

using PFNGLGETUNIFORMLOCATIONPROC    = GLint (APIENTRY *)(GLuint program, const GLchar *name);
using PFNGLUNIFORMMATRIX4FVPROC      = void (APIENTRY *)(GLint location, GLsizei count, GLboolean transpose, const GLfloat *value);
using PFNGLUNIFORM1IPROC             = void (APIENTRY *)(GLint location, GLint v0);
using PFNGLUNIFORM2FPROC             = void (APIENTRY *)(GLint location, GLfloat v0, GLfloat v1);
using PFNGLUNIFORM4FPROC             = void (APIENTRY *)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3);

using PFNGLACTIVETEXTUREPROC         = void (APIENTRY *)(GLenum texture);
using PFNGLGENTEXTURESPROC           = void (APIENTRY *)(GLsizei n, GLuint *textures);
using PFNGLBINDTEXTUREPROC           = void (APIENTRY *)(GLenum target, GLuint texture);
using PFNGLTEXIMAGE2DPROC            = void (APIENTRY *)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels);
using PFNGLTEXPARAMETERIPROC         = void (APIENTRY *)(GLenum target, GLenum pname, GLint param);
using PFNGLDELETETEXTURESPROC        = void (APIENTRY *)(GLsizei n, const GLuint *textures);

using PFNGLVIEWPORTPROC              = void (APIENTRY *)(GLint x, GLint y, GLsizei width, GLsizei height);
using PFNGLSCISSORPROC               = void (APIENTRY *)(GLint x, GLint y, GLsizei width, GLsizei height);
using PFNGLCLEARPROC                 = void (APIENTRY *)(GLbitfield mask);
using PFNGLCLEARCOLORPROC            = void (APIENTRY *)(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
using PFNGLENABLEPROC                = void (APIENTRY *)(GLenum cap);
using PFNGLDISABLEPROC               = void (APIENTRY *)(GLenum cap);
using PFNGLBLENDFUNCPROC             = void (APIENTRY *)(GLenum sfactor, GLenum dfactor);
using PFNGLDRAWELEMENTSPROC          = void (APIENTRY *)(GLenum mode, GLsizei count, GLenum type, const void *indices);
using PFNGLDRAWARRAYSPROC            = void (APIENTRY *)(GLenum mode, GLint first, GLsizei count);
using PFNGLREADPIXELSPROC            = void (APIENTRY *)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels);

using PFNWGLCREATECONTEXTATTRIBSARBPROC = HGLRC (WINAPI *)(HDC hDC, HGLRC hShareContext, const int *attribList);
using PFNWGLSWAPINTERVALEXTPROC      = BOOL (WINAPI *)(int interval);

// Function pointer declarations
extern PFNGLGENVERTEXARRAYSPROC        glGenVertexArrays;
extern PFNGLBINDVERTEXARRAYPROC        glBindVertexArray;
extern PFNGLDELETEVERTEXARRAYSPROC      glDeleteVertexArrays;
extern PFNGLGENBUFFERSPROC             glGenBuffers;
extern PFNGLBINDBUFFERPROC             glBindBuffer;
extern PFNGLBUFFERDATAPROC             glBufferData;
extern PFNGLBUFFERSUBDATAPROC          glBufferSubData;
extern PFNGLDELETEBUFFERSPROC          glDeleteBuffers;
extern PFNGLVERTEXATTRIBPOINTERPROC    glVertexAttribPointer;
extern PFNGLENABLEVERTEXATTRIBARRAYPROC  glEnableVertexAttribArray;
extern PFNGLDISABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArray;

extern PFNGLCREATESHADERPROC           glCreateShader;
extern PFNGLSHADERSOURCEPROC           glShaderSource;
extern PFNGLCOMPILESHADERPROC          glCompileShader;
extern PFNGLGETSHADERIVPROC            glGetShaderiv;
extern PFNGLGETSHADERINFOLOGPROC       glGetShaderInfoLog;
extern PFNGLDELETESHADERPROC           glDeleteShader;

extern PFNGLCREATEPROGRAMPROC          glCreateProgram;
extern PFNGLATTACHSHADERPROC           glAttachShader;
extern PFNGLLINKPROGRAMPROC            glLinkProgram;
extern PFNGLGETPROGRAMIVPROC           glGetProgramiv;
extern PFNGLGETPROGRAMINFOLOGPROC      glGetProgramInfoLog;
extern PFNGLUSEPROGRAMPROC             glUseProgram;
extern PFNGLDELETEPROGRAMPROC          glDeleteProgram;

extern PFNGLGETUNIFORMLOCATIONPROC     glGetUniformLocation;
extern PFNGLUNIFORMMATRIX4FVPROC       glUniformMatrix4fv;
extern PFNGLUNIFORM1IPROC              glUniform1i;
extern PFNGLUNIFORM2FPROC              glUniform2f;
extern PFNGLUNIFORM4FPROC              glUniform4f;

extern PFNGLACTIVETEXTUREPROC          glActiveTexture;
extern PFNGLGENTEXTURESPROC            glGenTextures;
extern PFNGLBINDTEXTUREPROC            glBindTexture;
extern PFNGLTEXIMAGE2DPROC             glTexImage2D;
extern PFNGLTEXPARAMETERIPROC          glTexParameteri;
extern PFNGLDELETETEXTURESPROC         glDeleteTextures;

extern PFNGLVIEWPORTPROC               glViewport;
extern PFNGLSCISSORPROC                glScissor;
extern PFNGLCLEARPROC                  glClear;
extern PFNGLCLEARCOLORPROC             glClearColor;
extern PFNGLENABLEPROC                 glEnable;
extern PFNGLDISABLEPROC                glDisable;
extern PFNGLBLENDFUNCPROC              glBlendFunc;
extern PFNGLDRAWELEMENTSPROC           glDrawElements;
extern PFNGLDRAWARRAYSPROC             glDrawArrays;
extern PFNGLREADPIXELSPROC             glReadPixels;

extern PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB;
extern PFNWGLSWAPINTERVALEXTPROC       wglSwapIntervalEXT;

// Context and Loader API
bool CreateOpenGLCoreContext(HDC hdc, HGLRC& outContext, int major = 3, int minor = 3);
bool LoadOpenGLFunctions();
void DestroyOpenGLContext(HDC hdc, HGLRC context);

} // namespace akira::rhi

