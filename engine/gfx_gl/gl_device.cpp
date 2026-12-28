// OpenGL 4.1 core is the newest macOS has; OpenGL is deprecated there but still part of the system.
#define GL_SILENCE_DEPRECATION
#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#endif
#include <SDL.h>
#include <d3d9.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace {

// Direct3D 9 puts the centre of pixel i at i, OpenGL at i + 0.5, hence the half pixel. y goes down, because the frame
// has row 0 on top, and the depth from 0..w to -w..w.
constexpr char kVertexShader[] = R"(#version 410 core
layout(location = 0) in vec4 position;
layout(location = 1) in vec4 diffuse;
layout(location = 2) in vec2 texel;
uniform mat4 matrix;
uniform vec2 screen;
uniform bool flat_on_screen;
invariant gl_Position;
out vec4 color;
out vec2 uv;
void main() {
    vec4 p;
    if (flat_on_screen)
        p = vec4(position.x * 2.0 / screen.x - 1.0, 1.0 - position.y * 2.0 / screen.y, position.z, 1.0);
    else
        p = matrix * vec4(position.xyz, 1.0);
    p.x += p.w / screen.x;
    p.y -= p.w / screen.y;
    gl_Position = vec4(p.x, -p.y, 2.0 * p.z - p.w, p.w);
    color = diffuse;
    uv = texel;
}
)";

// One texture stage: colour is texel times vertex colour times 2 or the vertex colour, alpha that of one of them.
constexpr char kPixelShader[] = R"(#version 410 core
in vec4 color;
in vec2 uv;
uniform sampler2D image;
uniform bool textured;
uniform bool diffuse_alpha;
uniform ivec2 alpha_test;  // 0 none, 1 at least, 2 less than; the value
out vec4 result;
void main() {
    vec4 texel = texture(image, uv);
    result.rgb = textured ? min(texel.rgb * color.rgb * 2.0, 1.0) : color.rgb;
    result.a = diffuse_alpha ? color.a : texel.a;
    int alpha = int(result.a * 255.0 + 0.5);
    if (alpha_test.x == 1 && alpha < alpha_test.y) discard;
    if (alpha_test.x == 2 && alpha >= alpha_test.y) discard;
}
)";

GLuint compile(GLenum kind, const char* source) {
    const GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok) return shader;
    char log[1024] = {};
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    glDeleteShader(shader);
    throw std::runtime_error(std::string("A shader does not compile: ") + log);
}

GLenum blend_factor(DWORD d3d) {
    return d3d == D3DBLEND_SRCALPHA      ? GL_SRC_ALPHA
           : d3d == D3DBLEND_INVSRCALPHA ? GL_ONE_MINUS_SRC_ALPHA
           : d3d == D3DBLEND_ZERO        ? GL_ZERO
                                         : GL_ONE;
}

void enable(GLenum what, bool on) {
    on ? glEnable(what) : glDisable(what);
}

HRESULT outcome() {
    return glGetError() == GL_NO_ERROR ? D3D_OK : D3DERR_INVALIDCALL;
}

void sharp_and_clamped() {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

}  // namespace

HRESULT IDirect3DTexture9::LockRect(UINT level, D3DLOCKED_RECT* out, const RECT* area, DWORD /*flags*/) {
    if (level != 0 || !out) return D3DERR_INVALIDCALL;
    const std::ptrdiff_t first = area ? static_cast<std::ptrdiff_t>(area->top) * width_ + area->left : 0;
    out->Pitch = width_ * static_cast<int>(sizeof(std::uint32_t));
    out->pBits = texels_.data() + first;
    return D3D_OK;
}

// ponytail: the whole texture goes to the card again; the largest that changes is one page of 256 x 256.
HRESULT IDirect3DTexture9::UnlockRect(UINT level) {
    if (level != 0) return D3DERR_INVALIDCALL;
    device_->use();
    glBindTexture(GL_TEXTURE_2D, name_);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width_, height_, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels_.data());
    return outcome();
}

ULONG IDirect3DTexture9::Release() {
    device_->use();
    glDeleteTextures(1, &name_);
    delete this;
    return 0;
}

IDirect3DDevice9::IDirect3DDevice9(void* window, void* context) : window_(window), context_(context) {
    use();
    try {
        const GLuint vertex = compile(GL_VERTEX_SHADER, kVertexShader);
        const GLuint pixel = compile(GL_FRAGMENT_SHADER, kPixelShader);
        program_ = glCreateProgram();
        glAttachShader(program_, vertex);
        glAttachShader(program_, pixel);
        glLinkProgram(program_);
        glDeleteShader(vertex);
        glDeleteShader(pixel);
        GLint linked = 0;
        glGetProgramiv(program_, GL_LINK_STATUS, &linked);
        if (!linked) throw std::runtime_error("The shaders do not link.");
    } catch (...) {
        release();
        throw;
    }
    at_matrix_ = glGetUniformLocation(program_, "matrix");
    at_screen_ = glGetUniformLocation(program_, "screen");
    at_flat_ = glGetUniformLocation(program_, "flat_on_screen");
    at_textured_ = glGetUniformLocation(program_, "textured");
    at_diffuse_alpha_ = glGetUniformLocation(program_, "diffuse_alpha");
    at_test_ = glGetUniformLocation(program_, "alpha_test");
    glGenVertexArrays(1, &array_);
    glBindVertexArray(array_);
    glGenBuffers(1, &buffer_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    for (GLuint i = 0; i < 3; ++i) glEnableVertexAttribArray(i);
    glGenTextures(1, &picture_);
    glBindTexture(GL_TEXTURE_2D, picture_);
    sharp_and_clamped();
    glGenFramebuffers(1, &picture_frame_);
}

IDirect3DDevice9::~IDirect3DDevice9() {
    use();
    release();
}

void IDirect3DDevice9::release() {
    glDeleteProgram(program_);
    glDeleteBuffers(1, &buffer_);
    glDeleteVertexArrays(1, &array_);
    glDeleteTextures(1, &picture_);
    glDeleteFramebuffers(1, &picture_frame_);
    glDeleteFramebuffers(1, &frame_);
    glDeleteTextures(1, &color_);
    glDeleteRenderbuffers(1, &depth_);
}

void IDirect3DDevice9::use() const {
    if (SDL_GL_GetCurrentContext() != context_) SDL_GL_MakeCurrent(static_cast<SDL_Window*>(window_), context_);
}

HRESULT IDirect3DDevice9::resize(int width, int height) {
    use();
    if (width == width_ && height == height_) return D3D_OK;
    glDeleteFramebuffers(1, &frame_);
    glDeleteTextures(1, &color_);
    glDeleteRenderbuffers(1, &depth_);
    glGenTextures(1, &color_);
    glBindTexture(GL_TEXTURE_2D, color_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, nullptr);
    sharp_and_clamped();
    glGenRenderbuffers(1, &depth_);
    glBindRenderbuffer(GL_RENDERBUFFER, depth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glGenFramebuffers(1, &frame_);
    glBindFramebuffer(GL_FRAMEBUFFER, frame_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    width_ = complete ? width : 0;
    height_ = complete ? height : 0;
    return complete ? outcome() : D3DERR_INVALIDCALL;
}

HRESULT IDirect3DDevice9::CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format,
                                        D3DPOOL /*pool*/, IDirect3DTexture9** out, void* /*shared*/) {
    if (!out || !width || !height || levels != 1 || usage != 0 || format != D3DFMT_A8R8G8B8) return D3DERR_INVALIDCALL;
    use();
    auto* t = new IDirect3DTexture9;
    t->device_ = this;
    t->width_ = static_cast<int>(width);
    t->height_ = static_cast<int>(height);
    t->texels_.assign(static_cast<std::size_t>(width) * height, 0);
    glGenTextures(1, &t->name_);
    glBindTexture(GL_TEXTURE_2D, t->name_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t->width_, t->height_, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV,
                 t->texels_.data());
    sharp_and_clamped();
    const HRESULT hr = outcome();
    if (FAILED(hr))
        t->Release();
    else
        *out = t;
    return hr;
}

HRESULT IDirect3DDevice9::EndScene() {
    return outcome();
}

HRESULT IDirect3DDevice9::Clear(DWORD /*count*/, const void* /*rects*/, DWORD flags, D3DCOLOR color, float z,
                                DWORD /*stencil*/) {
    use();
    glBindFramebuffer(GL_FRAMEBUFFER, frame_);
    glDepthMask(GL_TRUE);
    glClearColor(((color >> 16) & 255) / 255.0f, ((color >> 8) & 255) / 255.0f, (color & 255) / 255.0f, 1);
    glClearDepth(z);
    glClear(((flags & D3DCLEAR_TARGET) ? GL_COLOR_BUFFER_BIT : 0) |
            ((flags & D3DCLEAR_ZBUFFER) ? GL_DEPTH_BUFFER_BIT : 0));
    return outcome();
}

HRESULT IDirect3DDevice9::SetTransform(D3DTRANSFORMSTATETYPE which, const D3DMATRIX* matrix) {
    (which == D3DTS_VIEW ? view_ : projection_) = *matrix;
    return D3D_OK;
}

HRESULT IDirect3DDevice9::SetFVF(DWORD format) {
    flat_ = format == (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    return flat_ || format == (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1) ? D3D_OK : D3DERR_INVALIDCALL;
}

HRESULT IDirect3DDevice9::SetTexture(DWORD stage, IDirect3DTexture9* texture) {
    if (stage != 0) return D3DERR_INVALIDCALL;
    texture_ = texture ? texture->name_ : 0;
    return D3D_OK;
}

HRESULT IDirect3DDevice9::SetRenderState(D3DRENDERSTATETYPE state, DWORD value) {
    switch (state) {
        case D3DRS_ZENABLE:
            z_test_ = value != D3DZB_FALSE;
            return D3D_OK;
        case D3DRS_ZWRITEENABLE:
            z_write_ = value != 0;
            return D3D_OK;
        case D3DRS_ZFUNC:
            z_func_ = value;
            return value == D3DCMP_LESSEQUAL ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DRS_ALPHATESTENABLE:
            alpha_test_ = value != 0;
            return D3D_OK;
        case D3DRS_ALPHAFUNC:
            alpha_func_ = value;
            return value == D3DCMP_LESS || value == D3DCMP_GREATEREQUAL ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DRS_ALPHAREF:
            alpha_ref_ = value;
            return D3D_OK;
        case D3DRS_ALPHABLENDENABLE:
            blend_ = value != 0;
            return D3D_OK;
        case D3DRS_SRCBLEND:
            source_ = value;
            return D3D_OK;
        case D3DRS_DESTBLEND:
            destination_ = value;
            return D3D_OK;
        case D3DRS_BLENDOP:
            operation_ = value;
            return value == D3DBLENDOP_ADD || value == D3DBLENDOP_REVSUBTRACT ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DRS_CULLMODE:
            cull_ = value;
            return D3D_OK;
        case D3DRS_FOGENABLE:
        case D3DRS_LIGHTING:
            return value == 0 ? D3D_OK : D3DERR_INVALIDCALL;
    }
    return D3DERR_INVALIDCALL;
}

HRESULT IDirect3DDevice9::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value) {
    if (stage != 0) return D3DERR_INVALIDCALL;
    switch (state) {
        case D3DTSS_COLOROP:
            color_op_ = value;
            return value == D3DTOP_MODULATE2X || value == D3DTOP_SELECTARG2 ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DTSS_COLORARG1:
            return value == D3DTA_TEXTURE ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DTSS_COLORARG2:
            return value == D3DTA_DIFFUSE ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DTSS_ALPHAOP:
            return value == D3DTOP_SELECTARG1 ? D3D_OK : D3DERR_INVALIDCALL;
        case D3DTSS_ALPHAARG1:
            alpha_arg_ = value;
            return D3D_OK;
    }
    return D3DERR_INVALIDCALL;
}

HRESULT IDirect3DDevice9::SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE state, DWORD value) {
    const bool address = state == D3DSAMP_ADDRESSU || state == D3DSAMP_ADDRESSV;
    const DWORD only = address ? static_cast<DWORD>(D3DTADDRESS_CLAMP) : static_cast<DWORD>(D3DTEXF_POINT);
    return sampler == 0 && value == only ? D3D_OK : D3DERR_INVALIDCALL;
}

HRESULT IDirect3DDevice9::DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT count, const void* vertices, UINT stride) {
    if (type != D3DPT_TRIANGLELIST) return D3DERR_INVALIDCALL;
    if (!count) return D3D_OK;
    use();
    glBindFramebuffer(GL_FRAMEBUFFER, frame_);
    glViewport(0, 0, width_, height_);
    glUseProgram(program_);
    // Row vectors as in Direct3D: the product lies in memory just as OpenGL reads a matrix for column vectors.
    float matrix[4][4] = {};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) matrix[i][j] += view_.m[i][k] * projection_.m[k][j];
    glUniformMatrix4fv(at_matrix_, 1, GL_FALSE, &matrix[0][0]);
    glUniform2f(at_screen_, static_cast<float>(width_), static_cast<float>(height_));
    glUniform1i(at_flat_, flat_);
    glUniform1i(at_textured_, color_op_ == D3DTOP_MODULATE2X);
    glUniform1i(at_diffuse_alpha_, alpha_arg_ == D3DTA_DIFFUSE);
    glUniform2i(at_test_,
                !alpha_test_                         ? 0
                : alpha_func_ == D3DCMP_GREATEREQUAL ? 1
                                                     : 2,
                static_cast<GLint>(alpha_ref_));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);

    enable(GL_DEPTH_TEST, z_test_);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(z_write_ ? GL_TRUE : GL_FALSE);
    enable(GL_BLEND, blend_);
    glBlendFunc(blend_factor(source_), blend_factor(destination_));
    glBlendEquation(operation_ == D3DBLENDOP_REVSUBTRACT ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD);
    // Clockwise on the screen is the front in Direct3D; with row 0 on top OpenGL sees it the other way round.
    enable(GL_CULL_FACE, cull_ != D3DCULL_NONE);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);

    glBindVertexArray(array_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(count) * 3 * stride, vertices, GL_STREAM_DRAW);
    const auto offset = [](std::size_t bytes) { return reinterpret_cast<const void*>(bytes); };
    const std::size_t color_at = (flat_ ? 4 : 3) * sizeof(float);
    const auto step = static_cast<GLsizei>(stride);
    glVertexAttribPointer(0, flat_ ? 4 : 3, GL_FLOAT, GL_FALSE, step, nullptr);
    glVertexAttribPointer(1, GL_BGRA, GL_UNSIGNED_BYTE, GL_TRUE, step, offset(color_at));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, step, offset(color_at + sizeof(D3DCOLOR)));
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(count) * 3);
    return D3D_OK;
}

HRESULT IDirect3DDevice9::stretch(const std::uint32_t* pixels, int width, int height, const RECT& to, bool smooth) {
    use();
    glBindTexture(GL_TEXTURE_2D, picture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, picture_frame_);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture_, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, frame_);
    glBlitFramebuffer(0, 0, width, height, to.left, to.top, to.right, to.bottom, GL_COLOR_BUFFER_BIT,
                      smooth ? GL_LINEAR : GL_NEAREST);
    return outcome();
}

HRESULT IDirect3DDevice9::read(std::vector<std::uint32_t>& pixels) {
    use();
    pixels.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, frame_);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width_, height_, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels.data());
    return outcome();
}

HRESULT IDirect3DDevice9::present(int window_width, int window_height) {
    use();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, frame_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, width_, height_, 0, window_height, window_width, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    SDL_GL_SwapWindow(static_cast<SDL_Window*>(window_));
    return outcome();
}
