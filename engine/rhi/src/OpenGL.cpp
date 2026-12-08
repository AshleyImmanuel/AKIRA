#include "akira/rhi/OpenGL.hpp"
#include "akira/core/Log.hpp"

#if defined(_WIN32)

namespace akira::rhi {

// Function pointer definitions
PFNGLGENVERTEXARRAYSPROC        glGenVertexArrays        = nullptr;
PFNGLBINDVERTEXARRAYPROC        glBindVertexArray        = nullptr;
PFNGLDELETEVERTEXARRAYSPROC      glDeleteVertexArrays     = nullptr;
PFNGLGENBUFFERSPROC             glGenBuffers             = nullptr;
PFNGLBINDBUFFERPROC             glBindBuffer             = nullptr;
PFNGLBUFFERDATAPROC             glBufferData             = nullptr;
PFNGLBUFFERSUBDATAPROC          glBufferSubData          = nullptr;
PFNGLDELETEBUFFERSPROC          glDeleteBuffers          = nullptr;
PFNGLVERTEXATTRIBPOINTERPROC    glVertexAttribPointer    = nullptr;
PFNGLENABLEVERTEXATTRIBARRAYPROC  glEnableVertexAttribArray = nullptr;

PFNGLCREATESHADERPROC           glCreateShader           = nullptr;
PFNGLSHADERSOURCEPROC           glShaderSource           = nullptr;
PFNGLCOMPILESHADERPROC          glCompileShader          = nullptr;
PFNGLGETSHADERIVPROC            glGetShaderiv            = nullptr;
PFNGLGETSHADERINFOLOGPROC       glGetShaderInfoLog       = nullptr;
PFNGLDELETESHADERPROC           glDeleteShader           = nullptr;

PFNGLCREATEPROGRAMPROC          glCreateProgram          = nullptr;
PFNGLATTACHSHADERPROC           glAttachShader           = nullptr;
PFNGLLINKPROGRAMPROC            glLinkProgram            = nullptr;
PFNGLGETPROGRAMIVPROC           glGetProgramiv           = nullptr;
PFNGLGETPROGRAMINFOLOGPROC      glGetProgramInfoLog      = nullptr;
PFNGLUSEPROGRAMPROC             glUseProgram             = nullptr;
PFNGLDELETEPROGRAMPROC          glDeleteProgram          = nullptr;

PFNGLGETUNIFORMLOCATIONPROC     glGetUniformLocation     = nullptr;
PFNGLUNIFORMMATRIX4FVPROC       glUniformMatrix4fv       = nullptr;
PFNGLUNIFORM1IPROC              glUniform1i              = nullptr;
PFNGLUNIFORM2FPROC              glUniform2f              = nullptr;
PFNGLUNIFORM4FPROC              glUniform4f              = nullptr;

PFNGLACTIVETEXTUREPROC          glActiveTexture          = nullptr;
PFNGLGENTEXTURESPROC            glGenTextures            = nullptr;
PFNGLBINDTEXTUREPROC            glBindTexture            = nullptr;
PFNGLTEXIMAGE2DPROC             glTexImage2D             = nullptr;
PFNGLTEXPARAMETERIPROC          glTexParameteri          = nullptr;
PFNGLDELETETEXTURESPROC         glDeleteTextures         = nullptr;

PFNGLVIEWPORTPROC               glViewport               = nullptr;
PFNGLSCISSORPROC                glScissor                = nullptr;
PFNGLCLEARPROC                  glClear                  = nullptr;
PFNGLCLEARCOLORPROC             glClearColor             = nullptr;
PFNGLENABLEPROC                 glEnable                 = nullptr;
PFNGLDISABLEPROC                glDisable                = nullptr;
PFNGLBLENDFUNCPROC              glBlendFunc              = nullptr;
PFNGLDRAWELEMENTSPROC           glDrawElements           = nullptr;
PFNGLDRAWARRAYSPROC             glDrawArrays             = nullptr;
PFNGLREADPIXELSPROC             glReadPixels             = nullptr;

PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB = nullptr;
PFNWGLSWAPINTERVALEXTPROC       wglSwapIntervalEXT       = nullptr;

static HMODULE s_opengl32 = nullptr;

static void* GetGLProc(const char* name) {
    void* proc = reinterpret_cast<void*>(wglGetProcAddress(name));
    if (!proc || proc == reinterpret_cast<void*>(0x1) ||
        proc == reinterpret_cast<void*>(0x2) || proc == reinterpret_cast<void*>(0x3) ||
        proc == reinterpret_cast<void*>(-1)) {
        if (!s_opengl32) {
            s_opengl32 = LoadLibraryA("opengl32.dll");
        }
        if (s_opengl32) {
            proc = reinterpret_cast<void*>(GetProcAddress(s_opengl32, name));
        }
    }
    return proc;
}

bool CreateOpenGLCoreContext(HDC hdc, HGLRC& outContext, int major, int minor) {
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pixelFormat = ChoosePixelFormat(hdc, &pfd);
    if (!pixelFormat) {
        core::Logger::Error("Failed to choose pixel format for HDC");
        return false;
    }

    if (!SetPixelFormat(hdc, pixelFormat, &pfd)) {
        core::Logger::Error("Failed to set pixel format");
        return false;
    }

    // Step 1: Create a temporary legacy context to query wglCreateContextAttribsARB
    HGLRC tempContext = wglCreateContext(hdc);
    if (!tempContext) {
        core::Logger::Error("Failed to create temporary legacy OpenGL context");
        return false;
    }

    if (!wglMakeCurrent(hdc, tempContext)) {
        core::Logger::Error("Failed to make temporary legacy context current");
        wglDeleteContext(tempContext);
        return false;
    }

    wglCreateContextAttribsARB = reinterpret_cast<PFNWGLCREATECONTEXTATTRIBSARBPROC>(
        GetGLProc("wglCreateContextAttribsARB"));

    HGLRC coreContext = nullptr;
    if (wglCreateContextAttribsARB) {
        int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, major,
            WGL_CONTEXT_MINOR_VERSION_ARB, minor,
            WGL_CONTEXT_FLAGS_ARB, 0,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0
        };
        coreContext = wglCreateContextAttribsARB(hdc, nullptr, attribs);
    }

    if (coreContext) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(tempContext);
        wglMakeCurrent(hdc, coreContext);
        outContext = coreContext;
        core::Logger::Info("Created OpenGL {}.{} Core Profile Context", major, minor);
    } else {
        core::Logger::Warn("wglCreateContextAttribsARB unavailable; falling back to legacy context");
        outContext = tempContext;
    }

    if (!LoadOpenGLFunctions()) {
        core::Logger::Error("Failed to load required OpenGL functions");
        return false;
    }

    wglSwapIntervalEXT = reinterpret_cast<PFNWGLSWAPINTERVALEXTPROC>(GetGLProc("wglSwapIntervalEXT"));
    if (wglSwapIntervalEXT) {
        wglSwapIntervalEXT(1); // Enable VSync
    }

    return true;
}

bool LoadOpenGLFunctions() {
#define LOAD_PROC(type, name) \
    name = reinterpret_cast<type>(GetGLProc(#name)); \
    if (!name) { \
        core::Logger::Error("Missing required OpenGL function: {}", #name); \
        return false; \
    }

    LOAD_PROC(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays);
    LOAD_PROC(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray);
    LOAD_PROC(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays);
    LOAD_PROC(PFNGLGENBUFFERSPROC, glGenBuffers);
    LOAD_PROC(PFNGLBINDBUFFERPROC, glBindBuffer);
    LOAD_PROC(PFNGLBUFFERDATAPROC, glBufferData);
    LOAD_PROC(PFNGLBUFFERSUBDATAPROC, glBufferSubData);
    LOAD_PROC(PFNGLDELETEBUFFERSPROC, glDeleteBuffers);
    LOAD_PROC(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer);
    LOAD_PROC(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray);

    LOAD_PROC(PFNGLCREATESHADERPROC, glCreateShader);
    LOAD_PROC(PFNGLSHADERSOURCEPROC, glShaderSource);
    LOAD_PROC(PFNGLCOMPILESHADERPROC, glCompileShader);
    LOAD_PROC(PFNGLGETSHADERIVPROC, glGetShaderiv);
    LOAD_PROC(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog);
    LOAD_PROC(PFNGLDELETESHADERPROC, glDeleteShader);

    LOAD_PROC(PFNGLCREATEPROGRAMPROC, glCreateProgram);
    LOAD_PROC(PFNGLATTACHSHADERPROC, glAttachShader);
    LOAD_PROC(PFNGLLINKPROGRAMPROC, glLinkProgram);
    LOAD_PROC(PFNGLGETPROGRAMIVPROC, glGetProgramiv);
    LOAD_PROC(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog);
    LOAD_PROC(PFNGLUSEPROGRAMPROC, glUseProgram);
    LOAD_PROC(PFNGLDELETEPROGRAMPROC, glDeleteProgram);

    LOAD_PROC(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation);
    LOAD_PROC(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv);
    LOAD_PROC(PFNGLUNIFORM1IPROC, glUniform1i);
    LOAD_PROC(PFNGLUNIFORM2FPROC, glUniform2f);
    LOAD_PROC(PFNGLUNIFORM4FPROC, glUniform4f);

    LOAD_PROC(PFNGLACTIVETEXTUREPROC, glActiveTexture);
    LOAD_PROC(PFNGLGENTEXTURESPROC, glGenTextures);
    LOAD_PROC(PFNGLBINDTEXTUREPROC, glBindTexture);
    LOAD_PROC(PFNGLTEXIMAGE2DPROC, glTexImage2D);
    LOAD_PROC(PFNGLTEXPARAMETERIPROC, glTexParameteri);
    LOAD_PROC(PFNGLDELETETEXTURESPROC, glDeleteTextures);

    LOAD_PROC(PFNGLVIEWPORTPROC, glViewport);
    LOAD_PROC(PFNGLSCISSORPROC, glScissor);
    LOAD_PROC(PFNGLCLEARPROC, glClear);
    LOAD_PROC(PFNGLCLEARCOLORPROC, glClearColor);
    LOAD_PROC(PFNGLENABLEPROC, glEnable);
    LOAD_PROC(PFNGLDISABLEPROC, glDisable);
    LOAD_PROC(PFNGLBLENDFUNCPROC, glBlendFunc);
    LOAD_PROC(PFNGLDRAWELEMENTSPROC, glDrawElements);
    LOAD_PROC(PFNGLDRAWARRAYSPROC, glDrawArrays);
    LOAD_PROC(PFNGLREADPIXELSPROC, glReadPixels);

#undef LOAD_PROC

    core::Logger::Info("Loaded OpenGL 3.3 Core function entry points successfully");
    return true;
}

void DestroyOpenGLContext(HDC hdc, HGLRC context) {
    (void)hdc;
    if (context) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(context);
    }
    if (s_opengl32) {
        FreeLibrary(s_opengl32);
        s_opengl32 = nullptr;
    }
}

} // namespace akira::rhi

#endif

