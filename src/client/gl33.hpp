#pragma once
// The few functions of OpenGL 3.3 that raylib does not offer: arrays of
// textures, volumes and multisampled targets. They come from the same loader.
#include <cstddef>
#include <type_traits>

extern "C" void *glfwGetProcAddress(const char *name);

namespace lb::gl33
{
#if defined(_WIN32) && !defined(_WIN64)
#define LB_GL __stdcall
#else
#define LB_GL
#endif
enum : unsigned
{
    Texture2D = 0x0DE1,
    Texture3D = 0x806F,
    Texture2DArray = 0x8C1A,
    CubePositiveX = 0x8515,
    Cube = 0x8513,
    Unit0 = 0x84C0,
    MagFilter = 0x2800,
    MinFilter = 0x2801,
    WrapS = 0x2802,
    WrapT = 0x2803,
    WrapR = 0x8072,
    BaseLevel = 0x813C,
    MaxLevel = 0x813D,
    MaxAnisotropy = 0x84FE,
    Nearest = 0x2600,
    Linear = 0x2601,
    LinearMipmapLinear = 0x2703,
    Repeat = 0x2901,
    ClampToEdge = 0x812F,
    Clamp = 0x812F,
    Red = 0x1903,
    Rgb = 0x1907,
    Rgba = 0x1908,
    Byte = 0x1401,
    HalfFloat = 0x140B,
    Float = 0x1406,
    Packed10F11F11F = 0x8C3B,
    R11FG11FB10F = 0x8C3A,
    Rgba8 = 0x8058,
    Rgba16F = 0x881A,
    Rgb8 = 0x8051,
    DepthComponent24 = 0x81A6,
    Bc3 = 0x83F3,     // linear
    Bc3Srgb = 0x8C4F,
    Bc5 = 0x8DBD,
    ReadFramebuffer = 0x8CA8,
    DrawFramebuffer = 0x8CA9,
    Framebuffer = 0x8D40,
    Renderbuffer = 0x8D41,
    ColorAttachment = 0x8CE0,
    DepthAttachment = 0x8D00,
    ColorBit = 0x4000,
    DepthBit = 0x100,
    Multisample = 0x809D,
    SeamlessCube = 0x884F,
    ArrayBuffer = 0x8892,
    StreamDraw = 0x88E0,
    Triangles = 0x0004,
    UnsignedInt = 0x1405
};

struct Functions
{
    void(LB_GL *genTextures)(int, unsigned *);
    void(LB_GL *deleteTextures)(int, const unsigned *);
    void(LB_GL *bindTexture)(unsigned, unsigned);
    void(LB_GL *activeTexture)(unsigned);
    void(LB_GL *texParameteri)(unsigned, unsigned, int);
    void(LB_GL *texParameterf)(unsigned, unsigned, float);
    void(LB_GL *pixelStorei)(unsigned, int);
    void(LB_GL *texImage3D)(unsigned, int, int, int, int, int, int, unsigned, unsigned, const void *);
    void(LB_GL *texSubImage3D)(unsigned, int, int, int, int, int, int, int, unsigned, unsigned, const void *);
    void(LB_GL *compressedTexImage3D)(unsigned, int, unsigned, int, int, int, int, int, const void *);
    void(LB_GL *compressedTexSubImage3D)(unsigned, int, int, int, int, int, int, int, unsigned, int, const void *);
    void(LB_GL *genFramebuffers)(int, unsigned *);
    void(LB_GL *deleteFramebuffers)(int, const unsigned *);
    void(LB_GL *bindFramebuffer)(unsigned, unsigned);
    void(LB_GL *framebufferTextureLayer)(unsigned, unsigned, unsigned, int, int);
    void(LB_GL *framebufferRenderbuffer)(unsigned, unsigned, unsigned, unsigned);
    void(LB_GL *genRenderbuffers)(int, unsigned *);
    void(LB_GL *deleteRenderbuffers)(int, const unsigned *);
    void(LB_GL *bindRenderbuffer)(unsigned, unsigned);
    void(LB_GL *renderbufferStorageMultisample)(unsigned, int, unsigned, int, int);
    void(LB_GL *blitFramebuffer)(int, int, int, int, int, int, int, int, unsigned, unsigned);
    void(LB_GL *enable)(unsigned);
    void(LB_GL *disable)(unsigned);
    unsigned(LB_GL *getError)();
    unsigned(LB_GL *checkFramebufferStatus)(unsigned);
    void(LB_GL *colorMask)(unsigned char, unsigned char, unsigned char, unsigned char);
    void(LB_GL *bufferData)(unsigned, std::ptrdiff_t, const void *, unsigned);
    void(LB_GL *drawElements)(unsigned, int, unsigned, const void *);
};

// Null where the driver lacks any of them.
inline const Functions *functions()
{
    static const struct Loaded
    {
        Functions f{};
        bool ok = true;
        Loaded()
        {
            auto take = [&](auto &slot, const char *name) {
                slot = reinterpret_cast<std::remove_reference_t<decltype(slot)>>(glfwGetProcAddress(name));
                ok &= slot != nullptr;
            };
            take(f.genTextures, "glGenTextures");
            take(f.deleteTextures, "glDeleteTextures");
            take(f.bindTexture, "glBindTexture");
            take(f.activeTexture, "glActiveTexture");
            take(f.texParameteri, "glTexParameteri");
            take(f.texParameterf, "glTexParameterf");
            take(f.pixelStorei, "glPixelStorei");
            take(f.texImage3D, "glTexImage3D");
            take(f.texSubImage3D, "glTexSubImage3D");
            take(f.compressedTexImage3D, "glCompressedTexImage3D");
            take(f.compressedTexSubImage3D, "glCompressedTexSubImage3D");
            take(f.genFramebuffers, "glGenFramebuffers");
            take(f.deleteFramebuffers, "glDeleteFramebuffers");
            take(f.bindFramebuffer, "glBindFramebuffer");
            take(f.framebufferTextureLayer, "glFramebufferTextureLayer");
            take(f.framebufferRenderbuffer, "glFramebufferRenderbuffer");
            take(f.genRenderbuffers, "glGenRenderbuffers");
            take(f.deleteRenderbuffers, "glDeleteRenderbuffers");
            take(f.bindRenderbuffer, "glBindRenderbuffer");
            take(f.renderbufferStorageMultisample, "glRenderbufferStorageMultisample");
            take(f.blitFramebuffer, "glBlitFramebuffer");
            take(f.enable, "glEnable");
            take(f.disable, "glDisable");
            take(f.getError, "glGetError");
            take(f.checkFramebufferStatus, "glCheckFramebufferStatus");
            take(f.colorMask, "glColorMask");
            take(f.bufferData, "glBufferData");
            take(f.drawElements, "glDrawElements");
        }
    } loaded;
    return loaded.ok ? &loaded.f : nullptr;
}
} // namespace lb::gl33
