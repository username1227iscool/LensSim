#pragma once
// Offscreen render target. Will back the ray viewport and image preview.
#include <cstdint>

namespace ls {
class Framebuffer {
public:
    Framebuffer(int width, int height);
    ~Framebuffer();
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    void Bind() const;
    static void Unbind();
    void Resize(int width, int height);

    uint32_t ColorTexture() const { return m_color; }
    int Width() const { return m_w; }
    int Height() const { return m_h; }

private:
    void Create();
    void Destroy();
    uint32_t m_fbo = 0, m_color = 0, m_depth = 0;
    int m_w, m_h;
};
}
