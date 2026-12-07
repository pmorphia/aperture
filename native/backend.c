/* Aperture's native backend: a window, input, a batched 2D renderer, text, 3D meshes with
   lighting, render targets, shaders, and audio, on SDL3 and OpenGL 3.3 core.

   aperture.fw imports this file with `import c native.backend`; every non-static function
   below is a Flywheel function. Resources are named by small integers (0 is "none"), colors
   are four ints from 0 to 255, angles are degrees, and 2D coordinates have y pointing down.
   Failures raise NativeError in Flywheel through fw_foreign_fail. */

// flywheel: pkg sdl3 >= 3.2
// flywheel(unix): link m

#define _USE_MATH_DEFINES
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include "font5x7.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_FAILURE_USERMSG
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#include "stb_image.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
/* Ogg Vorbis (stb_vorbis v1.24, public domain): .ogg sounds and streamed music. */
#define STB_VORBIS_NO_PUSHDATA_API
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#include "stb_vorbis.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif


void fw_foreign_fail(const char *message);

#ifndef APIENTRY
#define APIENTRY
#endif

/* --- OpenGL entry points -------------------------------------------------------------- */
/* Loaded through SDL after the context exists, so nothing here needs a GL loader library. */
#define AP_GL_FUNCTIONS(F)                                                                         \
    F(void, ActiveTexture, (GLenum))                                                               \
    F(void, AttachShader, (GLuint, GLuint))                                                        \
    F(void, BindBuffer, (GLenum, GLuint))                                                          \
    F(void, BindFramebuffer, (GLenum, GLuint))                                                     \
    F(void, BindRenderbuffer, (GLenum, GLuint))                                                    \
    F(void, BindTexture, (GLenum, GLuint))                                                         \
    F(void, BindVertexArray, (GLuint))                                                             \
    F(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum))                                   \
    F(void, BlitFramebuffer,                                                                       \
      (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum))               \
    F(void, BufferData, (GLenum, ptrdiff_t, const void *, GLenum))                                 \
    F(void, BufferSubData, (GLenum, ptrdiff_t, ptrdiff_t, const void *))                           \
    F(GLenum, CheckFramebufferStatus, (GLenum))                                                    \
    F(void, Clear, (GLbitfield))                                                                   \
    F(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat))                                      \
    F(void, CompileShader, (GLuint))                                                               \
    F(GLuint, CreateProgram, (void))                                                               \
    F(GLuint, CreateShader, (GLenum))                                                              \
    F(void, CullFace, (GLenum))                                                                    \
    F(void, DeleteBuffers, (GLsizei, const GLuint *))                                              \
    F(void, DeleteFramebuffers, (GLsizei, const GLuint *))                                         \
    F(void, DeleteProgram, (GLuint))                                                               \
    F(void, DeleteRenderbuffers, (GLsizei, const GLuint *))                                        \
    F(void, DeleteShader, (GLuint))                                                                \
    F(void, DeleteTextures, (GLsizei, const GLuint *))                                             \
    F(void, DeleteVertexArrays, (GLsizei, const GLuint *))                                         \
    F(void, DepthFunc, (GLenum))                                                                   \
    F(void, DepthMask, (GLboolean))                                                                \
    F(void, Disable, (GLenum))                                                                     \
    F(void, DrawArrays, (GLenum, GLint, GLsizei))                                                  \
    F(void, DrawBuffer, (GLenum))                                                                  \
    F(void, DrawBuffers, (GLsizei, const GLenum *))                                                \
    F(void, ClearBufferfv, (GLenum, GLint, const GLfloat *))                                       \
    F(void, ColorMaski, (GLuint, GLboolean, GLboolean, GLboolean, GLboolean))                      \
    F(void, Disablei, (GLenum, GLuint))                                                            \
    F(void, Uniform2fv, (GLint, GLsizei, const GLfloat *))                                         \
    F(void, Uniform1fv, (GLint, GLsizei, const GLfloat *))                                         \
    F(void, DrawElements, (GLenum, GLsizei, GLenum, const void *))                                 \
    F(void, GetBufferSubData, (GLenum, ptrdiff_t, ptrdiff_t, void *))                              \
    F(void, DrawElementsInstanced, (GLenum, GLsizei, GLenum, const void *, GLsizei))               \
    F(void, Enable, (GLenum))                                                                      \
    F(void, EnableVertexAttribArray, (GLuint))                                                     \
    F(void, FramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint))                             \
    F(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))                         \
    F(void, GenBuffers, (GLsizei, GLuint *))                                                       \
    F(void, GenFramebuffers, (GLsizei, GLuint *))                                                  \
    F(void, GenRenderbuffers, (GLsizei, GLuint *))                                                 \
    F(void, GenTextures, (GLsizei, GLuint *))                                                      \
    F(void, GenVertexArrays, (GLsizei, GLuint *))                                                  \
    F(void, GenerateMipmap, (GLenum))                                                              \
    F(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, char *))                               \
    F(void, GetProgramiv, (GLuint, GLenum, GLint *))                                               \
    F(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *))                                \
    F(void, GetShaderiv, (GLuint, GLenum, GLint *))                                                \
    F(GLint, GetUniformLocation, (GLuint, const char *))                                           \
    F(void, LinkProgram, (GLuint))                                                                 \
    F(void, PixelStorei, (GLenum, GLint))                                                          \
    F(void, PolygonMode, (GLenum, GLenum))                                                         \
    F(void, PolygonOffset, (GLfloat, GLfloat))                                                     \
    F(void, ReadBuffer, (GLenum))                                                                  \
    F(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *))                  \
    F(void, RenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei))                               \
    F(void, Scissor, (GLint, GLint, GLsizei, GLsizei))                                             \
    F(void, ShaderSource, (GLuint, GLsizei, const char *const *, const GLint *))                   \
    F(void, TexImage2D,                                                                            \
      (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *))               \
    F(void, TexParameterfv, (GLenum, GLenum, const GLfloat *))                                     \
    F(void, TexParameteri, (GLenum, GLenum, GLint))                                                \
    F(void, TexSubImage2D,                                                                         \
      (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *))               \
    F(void, Uniform1f, (GLint, GLfloat))                                                           \
    F(void, Uniform1i, (GLint, GLint))                                                             \
    F(void, Uniform2f, (GLint, GLfloat, GLfloat))                                                  \
    F(void, Uniform3f, (GLint, GLfloat, GLfloat, GLfloat))                                         \
    F(void, Uniform3fv, (GLint, GLsizei, const GLfloat *))                                         \
    F(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))                                \
    F(void, Uniform4fv, (GLint, GLsizei, const GLfloat *))                                         \
    F(void, UniformMatrix3fv, (GLint, GLsizei, GLboolean, const GLfloat *))                        \
    F(void, UniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *))                        \
    F(void, UseProgram, (GLuint))                                                                  \
    F(void, VertexAttribDivisor, (GLuint, GLuint))                                                 \
    F(void, VertexAttribIPointer, (GLuint, GLint, GLenum, GLsizei, const void *))                  \
    F(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *))        \
    F(void, Viewport, (GLint, GLint, GLsizei, GLsizei))

#define AP_GL_DECLARE(result, name, arguments) static result(APIENTRY *gl##name##_) arguments;
AP_GL_FUNCTIONS(AP_GL_DECLARE)

/* --- The web (flywheel --web) ------------------------------------------------------------ */
/* WebGL 2 is OpenGL ES 3.0 in the browser. It lacks a few OpenGL 3.3 calls; these stand in for
   them, through browser extensions where the browser has one (else they do nothing). Shaders are
   rewritten from GLSL 330 to GLSL ES 300 as they compile. Each frame waits for the browser's next
   animation frame, through Asyncify, so a game's `while ap.frame() do` loop runs unchanged. */
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
EM_JS(void, ap_web_color_mask_i, (unsigned i, int r, int g, int b, int a), {
    var e = GLctx.getExtension('OES_draw_buffers_indexed');
    if (e) e.colorMaskiOES(i, !!r, !!g, !!b, !!a);
});
EM_JS(void, ap_web_disable_i, (unsigned cap, unsigned i), {
    var e = GLctx.getExtension('OES_draw_buffers_indexed');
    if (e) e.disableiOES(cap, i);
});
EM_JS(void, ap_web_polygon_mode, (unsigned face, unsigned mode), {
    var e = GLctx.getExtension('WEBGL_polygon_mode');
    if (e) e.polygonModeWEBGL(face, mode);
});
/* Resolves at the browser's next animation frame (or soon, when the tab is hidden). */
EM_ASYNC_JS(void, ap_web_next_frame, (void), {
    await new Promise(function (resolve) {
        var done = false;
        var finish = function () { if (!done) { done = true; resolve(); } };
        requestAnimationFrame(finish);
        if (document.hidden) setTimeout(finish, 100);
    });
});
EM_JS(void, ap_web_get_buffer_sub_data, (unsigned target, int offset, int size, void *data), {
    GLctx.getBufferSubData(target, offset, HEAPU8, data, size);
});
static void APIENTRY web_get_buffer_sub_data(GLenum target, ptrdiff_t offset, ptrdiff_t size,
                                             void *data) {
    ap_web_get_buffer_sub_data(target, (int)offset, (int)size, data);
}
static void APIENTRY web_draw_buffer(GLenum buffer) {
    glDrawBuffers_(1, &buffer);
}
static void APIENTRY web_color_mask_i(GLuint i, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    ap_web_color_mask_i(i, r, g, b, a);
}
static void APIENTRY web_disable_i(GLenum cap, GLuint i) {
    ap_web_disable_i(cap, i);
}
static void APIENTRY web_polygon_mode(GLenum face, GLenum mode) {
    ap_web_polygon_mode(face, mode);
}
/* GLSL 330 core to GLSL ES 300: the version line, and default precisions ES requires. */
static const char *web_glsl_header =
    "#version 300 es\n"
    "precision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
    "precision highp sampler2DShadow;\nprecision highp sampler3D;\n"
    "precision highp samplerCube;\nprecision highp sampler2DArray;\n";
#endif

/* --- State ------------------------------------------------------------------------------ */
typedef struct {
    float x, y, u, v;
    unsigned char r, g, b, a;
} Vertex2;
/* tangent: xyz along +u, w the handedness of the bitangent; joints and weights skin a vertex
   to up to four bones of a skeleton (all weights zero leaves it unskinned). */
typedef struct {
    float x, y, z, nx, ny, nz, u, v;
    unsigned char r, g, b, a;
    float tx, ty, tz, tw;
    unsigned short joints[4];
    float weights[4];
} Vertex3;
typedef struct {
    GLuint id;
    int width, height;
    bool used, flipped; /* flipped: a render target's texture, whose rows run bottom up */
} Texture;
typedef struct {
    float x, y, w, h, xoff, yoff, advance;
    bool present;
} Glyph;
typedef struct {
    bool used;
    int texture;
    float pixel_size, line_height;
    Glyph glyphs[256];
} Font;
typedef struct {
    bool used;
    GLuint vao, vbo, ebo;
    int index_count, vertex_count;
    float radius; /* of the bounding sphere around the origin */
    float low[3], high[3];
    bool skinned;
} Mesh;
/* A surface: PBR metallic-roughness, as in glTF. Colors are linear. Textures are ids in
   A.textures (0 for none); `owned` ones are freed with the material. */
enum { MAP_BASE, MAP_NORMAL, MAP_METAL_ROUGH, MAP_EMISSIVE, MAP_OCCLUSION, MAP_COUNT };
typedef struct {
    bool used, unlit, double_sided, blend;
    float sway[3];  /* wind: how far, how fast, and 1 when anchored at the mesh's base */
    float water[4]; /* 1 when water, then wave strength, size, and speed */
    float color[4], emissive[3];
    float metallic, roughness, normal_scale, occlusion_strength, alpha_cutoff;
    float triplanar; /* textures wrap around by position, this many times a unit (0: off) */
    int maps[MAP_COUNT];
    bool owned[MAP_COUNT];
} Material;
typedef struct {
    bool used;
    GLuint framebuffer, depth;
    int texture, width, height;
} Canvas;
typedef struct {
    bool used;
    GLuint program;
} Shader;
typedef struct {
    bool used;
    SDL_AudioSpec spec;
    Uint8 *data;
    Uint32 length;
    float *mono;        /* the sound as 32-bit float mono, made the first time it plays in space */
    Uint32 mono_frames;
} Sound;
/* A voice plays one sound. Voices in space (ap_sound_play_at) are fed by spatial_feed on the
   audio thread from the sound's mono samples, panned and muffled for where they are relative
   to the listener; the main thread sets their targets in audio_update. */
typedef struct {
    SDL_AudioStream *stream;
    int sound;
    bool looping;
    bool spatial, finished;
    float position[3];
    float near, far;
    float left, right, cutoff;            /* targets: ear gains and low-pass amount, 0 to 1 */
    float heard_left, heard_right, heard_cutoff; /* where the audio thread is */
    float filter;                         /* low-pass state */
    Uint32 at;                            /* next frame of the sound */
} Voice;

/* Uniforms of the 3D programs, looked up by name once per program. */
#define AP_UNIFORMS(F)                                                                             \
    F(model) F(stack) F(viewproj) F(normal) F(instanced) F(skinned) F(joints) F(light_viewproj)   \
    F(shadow_offset) F(texture) F(tint) F(lit) F(ambient) F(sun_direction) F(sun_color)           \
    F(light_count) F(light_position) F(light_color) F(eye) F(shininess) F(specular) F(fog_color)  \
    F(fog_range) F(pbr) F(metallic) F(roughness) F(emissive) F(normal_map) F(normal_scale)        \
    F(has_normal_map) F(metal_rough) F(emissive_map) F(occlusion_map) F(occlusion_strength)       \
    F(alpha_cutoff) F(shadow_map) F(shadows) F(shadow_strength) F(shadow_texel) F(time) F(hdr)  \
    F(sway) F(water) F(shadow_soft) F(sun_strength) F(mark) F(triplanar)
/* The sky's uniforms, shared by the 3D shader (light and reflections from the sky), the sky
   itself, and the effects that need its colors (haze). */
#define AP_SKY_UNIFORMS(F)                                                                         \
    F(sky) F(sky_zenith) F(sky_horizon) F(sky_ground) F(sky_sun_dir) F(sky_sun) F(sky_moon)       \
    F(sky_glow) F(sky_clouds) F(sky_cloud_color) F(sky_stars) F(sky_ambient) F(sky_cloud_shape)
#define AP_UNIFORM_ENUM(name) U_##name,
enum { AP_UNIFORMS(AP_UNIFORM_ENUM) U_COUNT };
#define AP_SKY_ENUM(name) S_##name,
enum { AP_SKY_UNIFORMS(AP_SKY_ENUM) S_COUNT };
typedef struct {
    GLuint id;
    GLint u[U_COUNT];
    GLint sky[S_COUNT];
} Program3;
struct Model;

#define AP_MAX_TEXTURES 1024
#define AP_MAX_FONTS 64
#define AP_MAX_MESHES 4096
#define AP_MAX_MATERIALS 1024
#define AP_MAX_MODELS 256
#define AP_MAX_JOINTS 256
#define AP_MAX_CANVASES 64
#define AP_MAX_SHADERS 64
#define AP_MAX_SOUNDS 256
#define AP_MAX_VOICES 32
#define AP_MAX_LIGHTS 8
#define AP_MAX_GAMEPADS 4
#define AP_STACK_DEPTH 32
#define AP_BATCH_VERTICES 16384
#define AP_KEYS 512

static struct {
    SDL_Window *window;
    SDL_GLContext context;
    bool open, closing, frame_started;
    int width, height;             /* the window in points */
    int pixel_width, pixel_height; /* its drawable in pixels */
    int virtual_width, virtual_height;
    /* On the web the window fills the page; a window opened at a fixed size keeps that size
       as its coordinate space, scaled to fit (virtual_size(0, 0) returns to it). */
    int fixed_width, fixed_height;
    int view_x, view_y, view_w, view_h; /* viewport of the current target, in pixels */
    float logical_w, logical_h;         /* coordinate space of the current target */
    /* time */
    Uint64 last_ticks, start_ticks;
    double delta, time, fps;
    int target_fps;
    long frames;
    /* input */
    bool keys[AP_KEYS], previous_keys[AP_KEYS];
    Uint32 buttons, previous_buttons;
    /* Buttons pressed and released by this frame's events, so a click (or a tap) that both
       starts and ends between two frames still counts as pressed and released. */
    Uint32 clicks, unclicks;
    float mouse_x, mouse_y, mouse_dx, mouse_dy, wheel_x, wheel_y;
    char text[128];
    SDL_Gamepad *gamepads[AP_MAX_GAMEPADS];
    bool pad_buttons[AP_MAX_GAMEPADS][SDL_GAMEPAD_BUTTON_COUNT];
    bool previous_pad_buttons[AP_MAX_GAMEPADS][SDL_GAMEPAD_BUTTON_COUNT];
    /* 2D batch */
    GLuint vao2, vbo2, program2;
    GLint mvp2, texture2, time2, resolution2;
    Vertex2 *batch;
    int batch_count;
    GLuint batch_texture;
    int white, blend, shader;
    float projection[16];
    float transform[AP_STACK_DEPTH][6]; /* 2D affine: x' = a x + c y + e, y' = b x + d y + f */
    int transform_depth;
    float polygon[256][2];
    int polygon_count;
    /* 3D */
    bool in3d, lighting, wireframe, culling, depth_writing;
    Program3 lit3, depth3; /* the 3D shader, and the one that draws into the shadow map */
    GLuint vao3, vbo3;
    GLuint instance_vbo, joint_texture;
    int instance_capacity;
    float *instance_data;
    float view[16], proj3[16], viewproj[16], eye[3];
    /* shadows of the sun */
    bool shadows, shadow_pass, shadow_ready;
    int shadow_size;
    GLuint shadow_fbo, shadow_depth;
    float shadow_viewproj[16], shadow_strength, shadow_offset;
    float model[AP_STACK_DEPTH][16];
    int model_depth;
    float ambient[3], sun_direction[3], sun_color[3];
    float light_position[AP_MAX_LIGHTS][4]; /* w is the range */
    float light_color[AP_MAX_LIGHTS][3];
    bool light_on[AP_MAX_LIGHTS];
    float shininess, specular, fog_color[3], fog_start, fog_end;
    float sun_strength, shadow_soft;
    float clear_color[4]; /* the last clear(): the background effects tone with the scene */
    Vertex3 *batch3;
    int batch3_count;
    GLenum batch3_mode;
    GLuint batch3_texture;
    /* mesh under construction */
    Vertex3 *build_vertices;
    unsigned *build_indices;
    int build_vertex_count, build_vertex_capacity, build_index_count, build_index_capacity;
    unsigned char build_color[4];
    bool build_tangents; /* the loader gave tangents; otherwise ap_mesh_end computes them */
    /* pixel buffer under construction */
    unsigned char *pixels;
    int pixels_w, pixels_h;
    /* resources */
    Texture textures[AP_MAX_TEXTURES];
    Font fonts[AP_MAX_FONTS];
    Mesh meshes[AP_MAX_MESHES];
    Material materials[AP_MAX_MATERIALS];
    struct Model *models[AP_MAX_MODELS];
    Canvas canvases[AP_MAX_CANVASES];
    Shader shaders[AP_MAX_SHADERS];
    Sound sounds[AP_MAX_SOUNDS];
    Voice voices[AP_MAX_VOICES];
    float listener[3], listener_forward[3], listener_right[3];
    int canvas; /* the render target being drawn to, or 0 */
    SDL_AudioDeviceID audio;
    float master_volume;
    float result[16]; /* values returned by ap_project, ap_screen_ray, and node transforms */
    float mark;       /* the mark 3D drawing writes into the surface info (ap_mark) */
} A;

/* Counts windows opened, so handles from an earlier window are never freed in a later one. */
static long session_count;
long ap_session(void) {
    return A.open ? session_count : 0;
}
static void fail(const char *format, ...) {
    char message[512];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message, sizeof message, format, arguments);
    va_end(arguments);
    fw_foreign_fail(message);
}
static bool ready(void) {
    if (!A.open)
        fail("no window is open; call aperture.open first");
    return A.open;
}
static unsigned char channel(long value) {
    return (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
}

/* --- Matrices (column-major, as OpenGL takes them) ---------------------------------------- */
static void m4_identity(float *m) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1;
}
static void m4_multiply(float *out, const float *a, const float *b) {
    float r[16];
    for (int c = 0; c < 4; c++)
        for (int row = 0; row < 4; row++)
            r[c * 4 + row] = a[0 * 4 + row] * b[c * 4 + 0] + a[1 * 4 + row] * b[c * 4 + 1] +
                             a[2 * 4 + row] * b[c * 4 + 2] + a[3 * 4 + row] * b[c * 4 + 3];
    memcpy(out, r, sizeof r);
}
static void m4_ortho(float *m, float left, float right, float bottom, float top, float near,
                     float far) {
    m4_identity(m);
    m[0] = 2 / (right - left);
    m[5] = 2 / (top - bottom);
    m[10] = -2 / (far - near);
    m[12] = -(right + left) / (right - left);
    m[13] = -(top + bottom) / (top - bottom);
    m[14] = -(far + near) / (far - near);
}
static void m4_perspective(float *m, float fov_degrees, float aspect, float near, float far) {
    float f = 1.0f / tanf(fov_degrees * (float)M_PI / 360.0f);
    memset(m, 0, 16 * sizeof(float));
    m[0] = f / aspect;
    m[5] = f;
    m[10] = (far + near) / (near - far);
    m[11] = -1;
    m[14] = 2 * far * near / (near - far);
}
static void v3_normalize(float *v) {
    float length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (length > 1e-12f) {
        v[0] /= length;
        v[1] /= length;
        v[2] /= length;
    }
}
static void v3_cross(float *out, const float *a, const float *b) {
    float r[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    memcpy(out, r, sizeof r);
}
static void m4_look_at(float *m, const float *eye, const float *target, const float *up) {
    float f[3] = {target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]}, s[3], u[3];
    v3_normalize(f);
    v3_cross(s, f, up);
    v3_normalize(s);
    v3_cross(u, s, f);
    m4_identity(m);
    m[0] = s[0], m[4] = s[1], m[8] = s[2];
    m[1] = u[0], m[5] = u[1], m[9] = u[2];
    m[2] = -f[0], m[6] = -f[1], m[10] = -f[2];
    m[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    m[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    m[14] = f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2];
}
static void m4_translate(float *m, float x, float y, float z) {
    float t[16];
    m4_identity(t);
    t[12] = x, t[13] = y, t[14] = z;
    m4_multiply(m, m, t);
}
static void m4_scale(float *m, float x, float y, float z) {
    float s[16];
    m4_identity(s);
    s[0] = x, s[5] = y, s[10] = z;
    m4_multiply(m, m, s);
}
static void m4_rotate(float *m, float degrees, float x, float y, float z) {
    float axis[3] = {x, y, z}, r[16];
    v3_normalize(axis);
    float angle = degrees * (float)M_PI / 180.0f, c = cosf(angle), s = sinf(angle), t = 1 - c;
    x = axis[0], y = axis[1], z = axis[2];
    m4_identity(r);
    r[0] = t * x * x + c, r[1] = t * x * y + s * z, r[2] = t * x * z - s * y;
    r[4] = t * x * y - s * z, r[5] = t * y * y + c, r[6] = t * y * z + s * x;
    r[8] = t * x * z + s * y, r[9] = t * y * z - s * x, r[10] = t * z * z + c;
    m4_multiply(m, m, r);
}
static bool m4_invert(float *out, const float *m) {
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] +
             m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] -
             m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] +
             m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] -
              m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] -
             m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] +
             m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] -
             m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] +
              m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] +
             m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] -
             m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] +
              m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] -
              m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] -
             m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] +
             m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] -
              m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] +
              m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    float determinant = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (fabsf(determinant) < 1e-20f)
        return false;
    for (int i = 0; i < 16; i++)
        out[i] = inv[i] / determinant;
    return true;
}
static void m4_transform(float *out, const float *m, const float *v) {
    float r[4];
    for (int row = 0; row < 4; row++)
        r[row] = m[row] * v[0] + m[4 + row] * v[1] + m[8 + row] * v[2] + m[12 + row] * v[3];
    memcpy(out, r, sizeof r);
}

/* --- Shaders ------------------------------------------------------------------------------ */
static const char *vertex2_source =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_position;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "layout(location = 2) in vec4 a_color;\n"
    "uniform mat4 u_mvp;\n"
    "out vec2 v_uv;\nout vec4 v_color;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n    v_color = a_color;\n"
    "    gl_Position = u_mvp * vec4(a_position, 0.0, 1.0);\n"
    "}\n";
static const char *fragment2_header =
    "#version 330 core\n"
    "in vec2 v_uv;\nin vec4 v_color;\n"
    "uniform sampler2D u_texture;\n"
    "uniform float u_time;\n"
    "uniform vec2 u_resolution;\n"
    "out vec4 o_color;\n";
static const char *fragment2_default =
    "vec4 effect(vec4 color, sampler2D image, vec2 uv) { return texture(image, uv) * color; }\n";
static const char *fragment2_main = "void main() { o_color = effect(v_color, u_texture, v_uv); }\n";
/* One vertex shader for every 3D draw: plain, skinned (joint matrices in a float texture, four
   texels a joint), and instanced (a model matrix and a color per instance). Materials that
   sway move their vertices in the wind. */
static const char *vertex3_source =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_position;\n"
    "layout(location = 1) in vec3 a_normal;\n"
    "layout(location = 2) in vec2 a_uv;\n"
    "layout(location = 3) in vec4 a_color;\n"
    "layout(location = 4) in vec4 a_tangent;\n"
    "layout(location = 5) in uvec4 a_joints;\n"
    "layout(location = 6) in vec4 a_weights;\n"
    "layout(location = 7) in mat4 a_instance;\n"
    "layout(location = 11) in vec4 a_instance_color;\n"
    "uniform mat4 u_model;\n"
    "uniform mat4 u_stack;\n"
    "uniform mat4 u_viewproj;\n"
    "uniform mat3 u_normal;\n"
    "uniform int u_instanced;\n"
    "uniform int u_skinned;\n"
    "uniform sampler2D u_joints;\n"
    "uniform mat4 u_light_viewproj;\n"
    "uniform float u_shadow_offset;\n"
    "uniform float u_time;\n"
    "uniform vec3 u_sway;\n"
    "out vec3 v_world;\n"
    "out vec3 v_normal;\n"
    "out vec4 v_tangent;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_color;\n"
    "out vec4 v_shadow;\n"
    "out vec3 v_object;\n"
    "out vec3 v_object_normal;\n"
    "out mat3 v_axes;\n"
    "mat4 joint(uint j) {\n"
    "    int x = int(j) * 4;\n"
    "    return mat4(texelFetch(u_joints, ivec2(x, 0), 0), texelFetch(u_joints, ivec2(x + 1, 0), 0),\n"
    "                texelFetch(u_joints, ivec2(x + 2, 0), 0), texelFetch(u_joints, ivec2(x + 3, 0), 0));\n"
    "}\n"
    "/* Wind: layered waves whose phase depends on where the vertex is, with slow gusts. */\n"
    "vec3 wind(vec3 world, float height) {\n"
    "    float phase = dot(world.xz, vec2(0.37, 0.23)) + world.y * 0.15;\n"
    "    float t = u_time * u_sway.y;\n"
    "    float gust = sin(t * 0.37 + phase * 0.3) * 0.5 + 0.5;\n"
    "    float x = sin(t + phase) * 0.55 + sin(t * 2.17 + phase * 1.7) * 0.3 + sin(t * 4.63 + phase * 2.9) * 0.15;\n"
    "    float z = sin(t * 1.31 + phase * 1.1) * 0.4 + sin(t * 3.7 + phase * 2.3) * 0.15;\n"
    "    float weight = u_sway.z > 0.5 ? clamp(height, 0.0, 4.0) : 1.0;\n"
    "    return vec3(x * (0.6 + gust * 0.8), x * 0.08, z) * u_sway.x * weight;\n"
    "}\n"
    "void main() {\n"
    "    vec4 position = vec4(a_position, 1.0);\n"
    "    vec3 normal = a_normal, tangent = a_tangent.xyz;\n"
    "    mat3 bend = mat3(1.0);\n"
    "    if (u_skinned != 0) {\n"
    "        mat4 skin = a_weights.x * joint(a_joints.x) + a_weights.y * joint(a_joints.y) +\n"
    "                    a_weights.z * joint(a_joints.z) + a_weights.w * joint(a_joints.w);\n"
    "        position = skin * position;\n"
    "        normal = mat3(skin) * normal;\n"
    "        tangent = mat3(skin) * tangent;\n"
    "        bend = mat3(skin);\n"
    "    }\n"
    "    mat4 model = u_model;\n"
    "    mat3 normal_matrix = u_normal;\n"
    "    v_color = a_color;\n"
    "    if (u_instanced != 0) {\n"
    "        model = u_stack * a_instance * u_model;\n"
    "        normal_matrix = transpose(inverse(mat3(model)));\n"
    "        v_color *= a_instance_color;\n"
    "    }\n"
    "    vec4 world = model * position;\n"
    "    if (u_sway.x != 0.0)\n"
    "        world.xyz += wind(world.xyz, a_position.y);\n"
    "    v_world = world.xyz;\n"
    "    v_normal = normal_matrix * normal;\n"
    "    v_object = a_position;\n"
    "    v_object_normal = a_normal;\n"
    "    v_axes = normal_matrix * bend;\n"
    "    v_tangent = vec4(mat3(model) * tangent, a_tangent.w);\n"
    "    v_uv = a_uv;\n"
    "    float n = length(v_normal);\n"
    "    vec3 offset = n > 0.0 ? v_normal / n * u_shadow_offset : vec3(0.0);\n"
    "    v_shadow = u_light_viewproj * vec4(world.xyz + offset, 1.0);\n"
    "    gl_Position = u_viewproj * world;\n"
    "}\n";

/* The sky as a function of direction: a gradient from the ground to the horizon to the top,
   a glow around the sun, the sun and moon, stars, and moving clouds. Included by the 3D
   shader (light from the sky, reflections), the sky itself, and the haze effect. */
static const char *sky_source =
    "uniform int u_sky;\n"
    "uniform vec3 u_sky_zenith;\n"
    "uniform vec3 u_sky_horizon;\n"
    "uniform vec3 u_sky_ground;\n"
    "uniform vec3 u_sky_sun_dir;\n"
    "uniform vec4 u_sky_sun;\n"
    "uniform vec4 u_sky_moon;\n"
    "uniform vec3 u_sky_glow;\n"
    "uniform vec4 u_sky_clouds;\n"
    "uniform vec4 u_sky_cloud_shape;\n"
    "uniform vec3 u_sky_cloud_color;\n"
    "uniform float u_sky_stars;\n"
    "uniform float u_sky_ambient;\n"
    "float sky_hash(vec2 p) {\n"
    "    p = fract(p * vec2(123.34, 456.21));\n"
    "    p += dot(p, p + 45.32);\n"
    "    return fract(p.x * p.y);\n"
    "}\n"
    "float sky_noise(vec2 p) {\n"
    "    vec2 i = floor(p), f = fract(p);\n"
    "    f = f * f * (3.0 - 2.0 * f);\n"
    "    return mix(mix(sky_hash(i), sky_hash(i + vec2(1.0, 0.0)), f.x),\n"
    "               mix(sky_hash(i + vec2(0.0, 1.0)), sky_hash(i + vec2(1.0, 1.0)), f.x), f.y);\n"
    "}\n"
    "float sky_fbm(vec2 p, int octaves) {\n"
    "    float sum = 0.0, amplitude = 0.5;\n"
    "    mat2 turn = mat2(1.6, 1.2, -1.2, 1.6);\n"
    "    for (int i = 0; i < 6; i++) {\n"
    "        if (i >= octaves) break;\n"
    "        sum += amplitude * sky_noise(p);\n"
    "        p = turn * p;\n"
    "        amplitude *= 0.5;\n"
    "    }\n"
    "    return sum;\n"
    "}\n"
    "/* The sky without its sun, moon, stars, and clouds: the light it gives. */\n"
    "vec3 sky_base(vec3 d) {\n"
    "    vec3 c;\n"
    "    if (d.y >= 0.0)\n"
    "        c = mix(u_sky_horizon, u_sky_zenith, pow(d.y, 0.5));\n"
    "    else\n"
    "        c = mix(u_sky_horizon, u_sky_ground, clamp(-d.y * 5.0, 0.0, 1.0));\n"
    "    float s = max(dot(d, u_sky_sun_dir), 0.0);\n"
    "    float horizon = 1.0 - clamp(abs(d.y), 0.0, 1.0);\n"
    "    c += u_sky_glow * (pow(s, 6.0) * 0.5 * (0.4 + horizon) + pow(s, 48.0) * 1.2);\n"
    "    return c;\n"
    "}\n"
    "/* The sky blurred, as rough surfaces reflect it and as it lights things from all around. */\n"
    "vec3 sky_soft(vec3 d) {\n"
    "    vec3 high = mix(u_sky_horizon, u_sky_zenith, 0.65);\n"
    "    vec3 low = mix(u_sky_horizon, u_sky_ground, 0.6);\n"
    "    return mix(low, high, smoothstep(-0.6, 0.6, d.y)) +\n"
    "           u_sky_glow * 0.15 * max(dot(d, u_sky_sun_dir), 0.0);\n"
    "}\n"
    "/* How much cloud covers a direction (0 to 1), and how lit the cloud is there. */\n"
    "float sky_cloud(vec3 d, out float light) {\n"
    "    light = 1.0;\n"
    "    if (u_sky_clouds.x <= 0.0 || d.y <= 0.0) return 0.0;\n"
    "    vec2 p = d.xz / (d.y + u_sky_cloud_shape.x) * u_sky_clouds.z;\n"
    "    p += vec2(1.0, 0.35) * u_time * u_sky_clouds.w;\n"
    "    int detail = int(u_sky_cloud_shape.z);\n"
    "    float n = sky_fbm(p, detail);\n"
    "    float edge = 1.0 - u_sky_clouds.x;\n"
    "    float cover = smoothstep(edge, edge + u_sky_cloud_shape.y, n);\n"
    "    vec2 toward = normalize(u_sky_sun_dir.xz + vec2(1e-4)) * 0.2;\n"
    "    float thick = smoothstep(edge, edge + 0.45, sky_fbm(p + toward, max(detail - 2, 2)));\n"
    "    light = mix(1.0, exp(-thick * 2.5), 0.85);\n"
    "    return cover * smoothstep(0.0, 0.12, d.y);\n"
    "}\n"
    "vec3 sky_color(vec3 d, bool clouds, bool discs) {\n"
    "    vec3 c = sky_base(d);\n"
    "    float s = dot(d, u_sky_sun_dir);\n"
    "    if (discs) {\n"
    "        if (u_sky_stars > 0.0 && d.y > 0.0) {\n"
    "            vec3 q = d * 260.0;\n"
    "            vec3 cell = floor(q);\n"
    "            float h = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
    "            if (h > 0.996) {\n"
    "                float r = length(fract(q) - 0.5);\n"
    "                float twinkle = 0.6 + 0.4 * sin(u_time * (2.0 + h * 40.0) + h * 100.0);\n"
    "                c += vec3(0.9, 0.95, 1.0) * u_sky_stars * 3.0 * smoothstep(0.35, 0.0, r) * twinkle *\n"
    "                     smoothstep(0.0, 0.2, d.y);\n"
    "            }\n"
    "        }\n"
    "        float sun = cos(radians(u_sky_sun.w));\n"
    "        c += u_sky_sun.rgb * smoothstep(sun - (1.0 - sun) * 0.25, sun, s);\n"
    "        float m = -s;\n"
    "        float moon = cos(radians(u_sky_moon.w));\n"
    "        c += u_sky_moon.rgb * (smoothstep(moon - (1.0 - moon) * 0.3, moon, m) +\n"
    "                               0.03 * pow(max(m, 0.0), 32.0));\n"
    "    }\n"
    "    if (clouds) {\n"
    "        float light;\n"
    "        float cover = sky_cloud(d, light);\n"
    "        if (cover > 0.0) {\n"
    "            float toward = max(s, 0.0);\n"
    "            vec3 shade = mix(u_sky_horizon, u_sky_zenith, 0.35) * 0.55;\n"
    "            vec3 lit = u_sky_cloud_color + u_sky_glow * pow(toward, 6.0) * 0.8;\n"
    "            vec3 cloud = mix(shade, lit, light) + u_sky_sun.rgb * 0.004 * pow(toward, 24.0) * light;\n"
    "            c = mix(c, cloud, cover * u_sky_clouds.y);\n"
    "        }\n"
    "    }\n"
    "    return c;\n"
    "}\n";

/* Tone curves: light of any brightness to the 0 to 1 of the screen. 0 none (clipped), 1 ACES,
   2 filmic, 3 Reinhard, 4 AgX. */
static const char *tonemap_source =
    "vec3 aces(vec3 v) {\n"
    "    const mat3 i = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);\n"
    "    const mat3 o = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);\n"
    "    v = i * v;\n"
    "    vec3 a = v * (v + 0.0245786) - 0.000090537;\n"
    "    vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;\n"
    "    return clamp(o * (a / b), 0.0, 1.0);\n"
    "}\n"
    "vec3 uncharted(vec3 x) {\n"
    "    const float A = 0.15, B = 0.50, C = 0.10, D = 0.20, E = 0.02, F = 0.30;\n"
    "    return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;\n"
    "}\n"
    "vec3 filmic(vec3 c) {\n"
    "    return clamp(uncharted(c * 2.0) / uncharted(vec3(11.2)), 0.0, 1.0);\n"
    "}\n"
    "vec3 agx(vec3 v) {\n"
    "    const mat3 m = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,\n"
    "                        0.0784335999999992, 0.878468636469772, 0.0784336,\n"
    "                        0.0792237451477643, 0.0791661274605434, 0.879142973793104);\n"
    "    const mat3 back = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,\n"
    "                           -0.0980208811401368, 1.15190312990417, -0.0980434501171241,\n"
    "                           -0.0990297440797205, -0.0989611768448433, 1.15107367264116);\n"
    "    const float low = -12.47393, high = 4.026069;\n"
    "    v = m * max(v, vec3(1e-10));\n"
    "    v = (clamp(log2(v), low, high) - low) / (high - low);\n"
    "    vec3 x2 = v * v, x4 = x2 * x2;\n"
    "    v = 15.5 * x4 * x2 - 40.14 * x4 * v + 31.96 * x4 - 6.868 * x2 * v + 0.4298 * x2 + 0.1191 * v - 0.00232;\n"
    "    return clamp(pow(max(back * v, 0.0), vec3(2.2)), 0.0, 1.0);\n"
    "}\n"
    "vec3 tonemap(vec3 c, int mode) {\n"
    "    if (mode == 1) return aces(c);\n"
    "    if (mode == 2) return filmic(c);\n"
    "    if (mode == 3) return c / (1.0 + dot(c, vec3(0.2126, 0.7152, 0.0722)));\n"
    "    if (mode == 4) return agx(c);\n"
    "    return clamp(c, 0.0, 1.0);\n"
    "}\n";

static const char *fragment3_head =
    "#version 330 core\n"
    "in vec3 v_world;\n"
    "in vec3 v_normal;\n"
    "in vec4 v_tangent;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_color;\n"
    "in vec4 v_shadow;\n"
    "in vec3 v_object;\n"
    "in vec3 v_object_normal;\n"
    "in mat3 v_axes;\n"
    "uniform float u_triplanar;\n"
    "uniform sampler2D u_texture;\n"
    "uniform sampler2D u_normal_map;\n"
    "uniform sampler2D u_metal_rough;\n"
    "uniform sampler2D u_emissive_map;\n"
    "uniform sampler2D u_occlusion_map;\n"
    "uniform sampler2DShadow u_shadow_map;\n"
    "uniform vec4 u_tint;\n"
    "uniform int u_lit;\n"
    "uniform int u_pbr;\n"
    "uniform int u_has_normal_map;\n"
    "uniform int u_shadows;\n"
    "uniform int u_hdr;\n"
    "uniform vec3 u_ambient;\n"
    "uniform vec3 u_sun_direction;\n"
    "uniform vec3 u_sun_color;\n"
    "uniform float u_sun_strength;\n"
    "uniform int u_light_count;\n"
    "uniform vec4 u_light_position[8];\n"
    "uniform vec3 u_light_color[8];\n"
    "uniform vec3 u_eye;\n"
    "uniform float u_shininess;\n"
    "uniform float u_specular;\n"
    "uniform vec3 u_fog_color;\n"
    "uniform vec2 u_fog_range;\n"
    "uniform float u_metallic;\n"
    "uniform float u_roughness;\n"
    "uniform vec3 u_emissive;\n"
    "uniform float u_normal_scale;\n"
    "uniform float u_occlusion_strength;\n"
    "uniform float u_alpha_cutoff;\n"
    "uniform float u_shadow_strength;\n"
    "uniform float u_shadow_soft;\n"
    "uniform vec2 u_shadow_texel;\n"
    "uniform vec4 u_water;\n"
    "uniform float u_time;\n"
    "uniform float u_mark;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "layout(location = 1) out vec4 o_info;\n";

/* Lighting: the original Blinn-Phong for plain draws, or PBR metallic-roughness (computed in
   linear light) for draws with a material. The sun casts soft shadows through the shadow map;
   with a sky, the sky lights and is reflected; water waves and reflects. With effects on, the
   result stays linear for them. */
static const char *fragment3_body =
    "const float PI = 3.14159265;\n"
    "const vec2 POISSON[16] = vec2[](\n"
    "    vec2(-0.94201624, -0.39906216), vec2(0.94558609, -0.76890725), vec2(-0.09418410, -0.92938870),\n"
    "    vec2(0.34495938, 0.29387760), vec2(-0.91588581, 0.45771432), vec2(-0.81544232, -0.87912464),\n"
    "    vec2(-0.38277543, 0.27676845), vec2(0.97484398, 0.75648379), vec2(0.44323325, -0.97511554),\n"
    "    vec2(0.53742981, -0.47373420), vec2(-0.26496911, -0.41893023), vec2(0.79197514, 0.19090188),\n"
    "    vec2(-0.24188840, 0.99706507), vec2(-0.81409955, 0.91437590), vec2(0.19984126, 0.78641367),\n"
    "    vec2(0.14383161, -0.14100790));\n"
    "vec3 linear(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }\n"
    "/* Soft shadows: sixteen filtered taps of the shadow map in a disc turned differently at every\n"
    "   pixel, so the edge blurs instead of stepping. */\n"
    "float sunlit() {\n"
    "    if (u_shadows == 0) return 1.0;\n"
    "    vec3 p = v_shadow.xyz / v_shadow.w * 0.5 + 0.5;\n"
    "    if (p.x <= 0.0 || p.x >= 1.0 || p.y <= 0.0 || p.y >= 1.0 || p.z >= 1.0) return 1.0;\n"
    "    float a = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));\n"
    "    mat2 turn = mat2(cos(a), sin(a), -sin(a), cos(a));\n"
    "    vec2 spread = u_shadow_texel * u_shadow_soft;\n"
    "    float lit = 0.0;\n"
    "    for (int i = 0; i < 16; i++)\n"
    "        lit += texture(u_shadow_map, vec3(p.xy + turn * POISSON[i] * spread, p.z - 0.0005));\n"
    "    return mix(1.0, lit / 16.0, u_shadow_strength);\n"
    "}\n"
    "/* Triplanar mapping: a texture projected along the three axes of the mesh's own space and\n"
    "   blended by which way the surface faces, for meshes without texture coordinates. */\n"
    "vec3 triplanar_weights() {\n"
    "    vec3 w = pow(abs(normalize(v_object_normal)), vec3(4.0));\n"
    "    return w / max(w.x + w.y + w.z, 1e-5);\n"
    "}\n"
    "vec4 sample_map(sampler2D map) {\n"
    "    if (u_triplanar <= 0.0) return texture(map, v_uv);\n"
    "    vec3 p = v_object * u_triplanar, w = triplanar_weights();\n"
    "    return texture(map, p.zy) * w.x + texture(map, p.xz) * w.y + texture(map, p.xy) * w.z;\n"
    "}\n"
    "vec3 surface_normal() {\n"
    "    vec3 n = normalize(v_normal);\n"
    "    if (!gl_FrontFacing) n = -n;\n"
    "    if (u_has_normal_map != 0 && u_triplanar > 0.0) {\n"
    "        /* each projection's bumps turned onto its axis (whiteout blend), then into the world */\n"
    "        vec3 on = normalize(v_object_normal), w = triplanar_weights(), p = v_object * u_triplanar;\n"
    "        vec3 tx = texture(u_normal_map, p.zy).xyz * 2.0 - 1.0;\n"
    "        vec3 ty = texture(u_normal_map, p.xz).xyz * 2.0 - 1.0;\n"
    "        vec3 tz = texture(u_normal_map, p.xy).xyz * 2.0 - 1.0;\n"
    "        tx.xy *= u_normal_scale; ty.xy *= u_normal_scale; tz.xy *= u_normal_scale;\n"
    "        tx.x *= sign(on.x); ty.x *= sign(on.y); tz.x *= -sign(on.z);\n"
    "        tx = vec3(tx.xy + on.zy, abs(tx.z) * on.x);\n"
    "        ty = vec3(ty.xy + on.xz, abs(ty.z) * on.y);\n"
    "        tz = vec3(tz.xy + on.xy, abs(tz.z) * on.z);\n"
    "        vec3 bent = normalize(tx.zyx * w.x + ty.xzy * w.y + tz.xyz * w.z);\n"
    "        n = normalize(v_axes * bent);\n"
    "        if (!gl_FrontFacing) n = -n;\n"
    "    } else if (u_has_normal_map != 0 && dot(v_tangent.xyz, v_tangent.xyz) > 1e-10) {\n"
    "        vec3 t = normalize(v_tangent.xyz - n * dot(n, v_tangent.xyz));\n"
    "        vec3 b = cross(n, t) * (v_tangent.w < 0.0 ? -1.0 : 1.0);\n"
    "        vec3 m = texture(u_normal_map, v_uv).xyz * 2.0 - 1.0;\n"
    "        m.xy *= u_normal_scale;\n"
    "        n = normalize(mat3(t, b, n) * m);\n"
    "    }\n"
    "    return n;\n"
    "}\n"
    "/* Water: moving waves bend the normal (in world space, so neighboring tiles join up). */\n"
    "float water_height(vec2 p) {\n"
    "    float t = u_time * u_water.w;\n"
    "    float h = sin(dot(p, vec2(0.8, 0.6)) + t * 1.3) * 0.5;\n"
    "    h += sin(dot(p, vec2(-0.7, 0.9)) * 1.7 + t * 1.9) * 0.3;\n"
    "    h += sky_noise(p * 1.9 + vec2(t * 0.4, t * 0.25)) * 0.45;\n"
    "    h += sky_noise(p * 4.3 - vec2(t * 0.6, -t * 0.3)) * 0.2;\n"
    "    h += sky_noise(p * 9.7 + vec2(-t * 0.9, t * 0.7)) * 0.08;\n"
    "    return h;\n"
    "}\n"
    "vec3 water_normal(vec3 n) {\n"
    "    vec2 p = v_world.xz / max(u_water.z, 0.01);\n"
    "    float e = 0.05;\n"
    "    float h = water_height(p);\n"
    "    float dx = (water_height(p + vec2(e, 0.0)) - h) / e, dz = (water_height(p + vec2(0.0, e)) - h) / e;\n"
    "    return normalize(n + vec3(-dx, 0.0, -dz) * u_water.y * 0.18);\n"
    "}\n"
    "vec3 brdf(vec3 n, vec3 v, vec3 l, vec3 albedo, float metal, float rough, vec3 radiance) {\n"
    "    float nl = dot(n, l);\n"
    "    if (nl <= 0.0) return vec3(0.0);\n"
    "    vec3 h = normalize(v + l);\n"
    "    float nv = max(dot(n, v), 1e-4), nh = max(dot(n, h), 0.0), vh = max(dot(v, h), 0.0);\n"
    "    float a = rough * rough, a2 = a * a;\n"
    "    float d = nh * nh * (a2 - 1.0) + 1.0;\n"
    "    float D = a2 / (PI * d * d);\n"
    "    float k = (rough + 1.0) * (rough + 1.0) / 8.0;\n"
    "    float G = nv / (nv * (1.0 - k) + k) * nl / (nl * (1.0 - k) + k);\n"
    "    vec3 f0 = mix(vec3(0.04), albedo, metal);\n"
    "    vec3 F = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);\n"
    "    vec3 specular = D * G * F / max(4.0 * nv * nl, 1e-4);\n"
    "    vec3 diffuse = (1.0 - F) * (1.0 - metal) * albedo / PI;\n"
    "    return (diffuse + specular) * radiance * nl;\n"
    "}\n"
    "/* How much of the surroundings a surface reflects, by angle and roughness (Karis' fit). */\n"
    "vec2 env_brdf(float nv, float rough) {\n"
    "    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);\n"
    "    const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);\n"
    "    vec4 r = rough * c0 + c1;\n"
    "    float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;\n"
    "    return vec2(-1.04, 1.04) * a + r.zw;\n"
    "}\n"
    "void main() {\n"
    "    vec4 base = sample_map(u_texture) * v_color * u_tint;\n"
    "    if (base.a < max(u_alpha_cutoff, 0.004)) discard;\n"
    "    vec3 color = base.rgb;\n"
    "    float alpha = base.a;\n"
    "    bool water = u_water.x > 0.5;\n"
    "    if (u_pbr != 0) {\n"
    "        vec3 albedo = linear(base.rgb);\n"
    "        color = albedo;\n"
    "        if (u_lit != 0) {\n"
    "            vec4 mr = sample_map(u_metal_rough);\n"
    "            float rough = clamp(u_roughness * mr.g, 0.04, 1.0);\n"
    "            float metal = clamp(u_metallic * mr.b, 0.0, 1.0);\n"
    "            vec3 n = surface_normal();\n"
    "            if (water) n = water_normal(n);\n"
    "            vec3 v = normalize(u_eye - v_world);\n"
    "            float nv = max(dot(n, v), 1e-4);\n"
    "            float occlusion = mix(1.0, sample_map(u_occlusion_map).r, u_occlusion_strength);\n"
    "            vec3 f0 = water ? vec3(0.02) : mix(vec3(0.04), albedo, metal);\n"
    "            if (u_sky != 0) {\n"
    "                /* the sky lights the surface from all around, and shows in it */\n"
    "                vec3 r = reflect(-v, n);\n"
    "                vec3 sharp = sky_color(r, rough < 0.35, false);\n"
    "                vec3 surroundings = mix(sharp, sky_soft(r), smoothstep(0.0, 0.8, rough)) * u_sky_ambient;\n"
    "                vec2 ab = env_brdf(nv, rough);\n"
    "                vec3 irradiance = sky_soft(n) * u_sky_ambient + linear(u_ambient);\n"
    "                color = (irradiance * albedo * (1.0 - metal) * (water ? 0.35 : 1.0) +\n"
    "                         surroundings * (f0 * ab.x + ab.y)) * occlusion;\n"
    "            } else {\n"
    "                /* no environment: metals reflect the ambient light and some sky */\n"
    "                vec3 sky = linear(u_ambient) + linear(u_sun_color) * 0.25;\n"
    "                color = (linear(u_ambient) * albedo * (1.0 - metal) + sky * f0 * (1.0 - rough * 0.5)) *\n"
    "                        occlusion;\n"
    "            }\n"
    "            color += brdf(n, v, normalize(-u_sun_direction), water ? albedo * 0.35 : albedo, metal,\n"
    "                          rough, linear(u_sun_color) * PI * u_sun_strength) * sunlit();\n"
    "            for (int i = 0; i < u_light_count; i++) {\n"
    "                vec3 delta = u_light_position[i].xyz - v_world;\n"
    "                float distance = length(delta);\n"
    "                float reach = clamp(1.0 - distance / u_light_position[i].w, 0.0, 1.0);\n"
    "                color += brdf(n, v, delta / max(distance, 0.0001), albedo, metal, rough,\n"
    "                              linear(u_light_color[i]) * PI * reach * reach);\n"
    "            }\n"
    "            if (water)\n"
    "                alpha = mix(base.a, 1.0, 0.02 + 0.98 * pow(1.0 - nv, 5.0));\n"
    "        }\n"
    "        color += u_emissive * linear(sample_map(u_emissive_map).rgb);\n"
    "        if (u_hdr == 0) color = pow(max(color, 0.0), vec3(1.0 / 2.2));\n"
    "    } else if (u_lit != 0) {\n"
    "        vec3 n = surface_normal();\n"
    "        vec3 to_eye = normalize(u_eye - v_world);\n"
    "        vec3 light = u_ambient;\n"
    "        if (u_sky != 0)\n"
    "            light += pow(sky_soft(n) * u_sky_ambient, vec3(1.0 / 2.2));\n"
    "        vec3 shine = vec3(0.0);\n"
    "        vec3 l = normalize(-u_sun_direction);\n"
    "        vec3 sun_color = u_sun_color * u_sun_strength;\n"
    "        float d = max(dot(n, l), 0.0);\n"
    "        float sun = d > 0.0 ? sunlit() : 1.0;\n"
    "        light += sun_color * d * sun;\n"
    "        if (d > 0.0 && u_specular > 0.0)\n"
    "            shine += sun_color * sun * pow(max(dot(n, normalize(l + to_eye)), 0.0), u_shininess);\n"
    "        for (int i = 0; i < u_light_count; i++) {\n"
    "            vec3 delta = u_light_position[i].xyz - v_world;\n"
    "            float distance = length(delta);\n"
    "            float reach = clamp(1.0 - distance / u_light_position[i].w, 0.0, 1.0);\n"
    "            reach *= reach;\n"
    "            l = delta / max(distance, 0.0001);\n"
    "            d = max(dot(n, l), 0.0) * reach;\n"
    "            light += u_light_color[i] * d;\n"
    "            if (d > 0.0 && u_specular > 0.0)\n"
    "                shine += u_light_color[i] * reach *\n"
    "                         pow(max(dot(n, normalize(l + to_eye)), 0.0), u_shininess);\n"
    "        }\n"
    "        color = color * light + shine * u_specular;\n"
    "    }\n"
    "    vec3 fog_color = u_fog_color;\n"
    "    if (u_hdr != 0) {\n"
    "        /* effects take linear light: plain draws are converted, and so is the fog */\n"
    "        if (u_pbr == 0) color = linear(color);\n"
    "        fog_color = linear(fog_color);\n"
    "    }\n"
    "    if (u_fog_range.y > u_fog_range.x) {\n"
    "        float fog = clamp((distance(u_eye, v_world) - u_fog_range.x) /\n"
    "                          (u_fog_range.y - u_fog_range.x), 0.0, 1.0);\n"
    "        color = mix(color, fog_color, fog);\n"
    "    }\n"
    "    o_color = vec4(color, alpha);\n"
    "    /* what passes read about the surface: its mark and metalness, its normal, its roughness */\n"
    "    vec3 info_n = surface_normal();\n"
    "    if (water) info_n = water_normal(info_n);\n"
    "    float info_rough = 1.0, info_metal = 0.0;\n"
    "    if (u_pbr != 0) {\n"
    "        vec4 mr = sample_map(u_metal_rough);\n"
    "        info_rough = clamp(u_roughness * mr.g, 0.04, 1.0);\n"
    "        info_metal = clamp(u_metallic * mr.b, 0.0, 1.0);\n"
    "    }\n"
    "    vec2 oct = info_n.xy / (abs(info_n.x) + abs(info_n.y) + abs(info_n.z));\n"
    "    if (info_n.z < 0.0) oct = (1.0 - abs(oct.yx)) * vec2(oct.x >= 0.0 ? 1.0 : -1.0, oct.y >= 0.0 ? 1.0 : -1.0);\n"
    "    o_info = vec4(u_mark * 4.0 + floor(info_metal * 3.0 + 0.5), oct, info_rough);\n"
    "}\n";

/* Effects draw one triangle over the whole target. */
static const char *fullscreen_source =
    "#version 330 core\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
    "    v_uv = p;\n"
    "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char *post_head =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "layout(location = 1) out vec4 o_info;\n"
    "uniform sampler2D u_color;\n"
    "uniform sampler2D u_depth;\n"
    "uniform sampler2D u_extra;\n"
    "uniform sampler2D u_extra2;\n"
    "uniform sampler2D u_rays;\n"
    "uniform sampler2DShadow u_shadow_map;\n"
    "uniform mat4 u_inverse;\n"
    "uniform mat4 u_viewproj;\n"
    "uniform mat4 u_light_viewproj;\n"
    "uniform vec3 u_eye;\n"
    "uniform vec2 u_texel;\n"
    "uniform float u_time;\n"
    "uniform vec3 u_sun_direction;\n"
    "uniform vec3 u_sun_light;\n"
    "uniform int u_hdr;\n"
    "uniform vec4 u_params[4];\n"
    "float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"
    "vec3 world_at(vec2 uv, float depth) {\n"
    "    vec4 p = u_inverse * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);\n"
    "    return p.xyz / p.w;\n"
    "}\n"
    "vec3 ray_at(vec2 uv) { return normalize(world_at(uv, 1.0) - world_at(uv, 0.0)); }\n"
    "float luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }\n";

static const char *sky_main =
    "void main() {\n"
    "    vec3 c = sky_color(ray_at(v_uv), true, true);\n"
    "    if (u_hdr == 0) c = pow(aces(c), vec3(1.0 / 2.2));\n"
    "    o_color = vec4(c, 1.0);\n"
    "    o_info = vec4(0.0);\n"
    "}\n";

static const char *ssao_source =
    "vec3 position_at(vec2 uv) { return world_at(uv, texture(u_depth, uv).r); }\n"
    "void main() {\n"
    "    vec2 t = u_texel;\n"
    "    vec2 uv = (floor(v_uv / t) + 0.5) * t; /* the middle of a full-size texel */\n"
    "    float depth = texture(u_depth, uv).r;\n"
    "    if (depth >= 1.0) { o_color = vec4(1.0); return; }\n"
    "    vec3 p = world_at(uv, depth);\n"
    "    vec3 x1 = position_at(uv + vec2(t.x, 0.0)) - p, x0 = p - position_at(uv - vec2(t.x, 0.0));\n"
    "    vec3 y1 = position_at(uv + vec2(0.0, t.y)) - p, y0 = p - position_at(uv - vec2(0.0, t.y));\n"
    "    vec3 n = normalize(cross(length(x1) < length(x0) ? x1 : x0, length(y1) < length(y0) ? y1 : y0));\n"
    "    if (dot(n, u_eye - p) < 0.0) n = -n;\n"
    "    float radius = u_params[0].x;\n"
    "    float a = ign(gl_FragCoord.xy) * 6.2831853;\n"
    "    vec3 side = normalize(abs(n.y) < 0.99 ? cross(n, vec3(0.0, 1.0, 0.0)) : cross(n, vec3(1.0, 0.0, 0.0)));\n"
    "    vec3 other = cross(n, side);\n"
    "    vec3 tx = side * cos(a) + other * sin(a), ty = -side * sin(a) + other * cos(a);\n"
    "    float eye_distance = length(p - u_eye);\n"
    "    float hidden = 0.0;\n"
    "    for (int i = 0; i < 12; i++) {\n"
    "        float fi = float(i) + 0.5;\n"
    "        float r = sqrt(fi / 12.0);\n"
    "        float turn = fi * 2.39996;\n"
    "        vec3 h = vec3(cos(turn) * r, sin(turn) * r, sqrt(max(1.0 - r * r, 0.0)));\n"
    "        float reach = mix(0.2, 1.0, fract(fi * 0.618 + ign(gl_FragCoord.yx)));\n"
    "        vec3 s = p + (tx * h.x + ty * h.y + n * h.z) * radius * reach;\n"
    "        vec4 clip = u_viewproj * vec4(s, 1.0);\n"
    "        if (clip.w <= 0.0) continue;\n"
    "        vec2 suv = clip.xy / clip.w * 0.5 + 0.5;\n"
    "        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) continue;\n"
    "        vec3 found = position_at(suv);\n"
    "        if (length(found - u_eye) < length(s - u_eye) - 0.02 * radius)\n"
    "            hidden += smoothstep(0.0, 1.0, radius / max(length(found - p), 1e-4));\n"
    "    }\n"
    "    float ao = clamp(1.0 - hidden / 12.0, 0.0, 1.0);\n"
    "    o_color = vec4(vec3(pow(ao, u_params[0].y)), 1.0);\n"
    "}\n";

static const char *volume_source =
    "void main() {\n"
    "    float depth = texture(u_depth, v_uv).r;\n"
    "    vec3 start = world_at(v_uv, 0.0);\n"
    "    vec3 end = world_at(v_uv, depth);\n"
    "    vec3 ray = end - start;\n"
    "    float length_ = min(length(ray), u_params[0].z);\n"
    "    vec3 dir = normalize(ray);\n"
    "    int steps = int(u_params[1].z);\n"
    "    float step_ = length_ / float(steps);\n"
    "    float jitter = ign(gl_FragCoord.xy);\n"
    "    float g = u_params[0].w;\n"
    "    float c = dot(dir, -u_sun_direction);\n"
    "    float phase = (1.0 - g * g) / (12.566 * pow(max(1.0 + g * g - 2.0 * g * c, 1e-4), 1.5));\n"
    "    float through = 1.0;\n"
    "    float light = 0.0;\n"
    "    for (int i = 0; i < 64; i++) {\n"
    "        if (i >= steps) break;\n"
    "        vec3 p = start + dir * (step_ * (float(i) + jitter));\n"
    "        float density = u_params[0].y * exp(-max(p.y - u_params[1].y, 0.0) * u_params[1].x);\n"
    "        float lit = 1.0;\n"
    "        if (u_params[1].w > 0.5) {\n"
    "            vec4 s = u_light_viewproj * vec4(p, 1.0);\n"
    "            vec3 q = s.xyz / s.w * 0.5 + 0.5;\n"
    "            if (q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0 && q.z < 1.0)\n"
    "                lit = texture(u_shadow_map, vec3(q.xy, q.z - 0.001));\n"
    "        }\n"
    "        light += through * density * step_ * lit;\n"
    "        through *= exp(-density * step_);\n"
    "    }\n"
    "    o_color = vec4(u_sun_light * light * phase * u_params[0].x, 1.0);\n"
    "}\n";

static const char *rays_mask_source =
    "void main() {\n"
    "    if (texture(u_depth, v_uv).r < 1.0) { o_color = vec4(0.0, 0.0, 0.0, 1.0); return; }\n"
    "    float s = max(dot(ray_at(v_uv), -u_sun_direction), 0.0);\n"
    "    vec3 c = min(texture(u_color, v_uv).rgb, vec3(8.0));\n"
    "    o_color = vec4(c * pow(s, u_params[0].w), 1.0);\n"
    "}\n";

static const char *rays_source =
    "void main() {\n"
    "    vec2 uv = v_uv;\n"
    "    vec2 delta = (uv - u_params[0].xy) * (u_params[1].x / 64.0);\n"
    "    uv -= delta * ign(gl_FragCoord.xy);\n"
    "    float weight = 1.0;\n"
    "    vec3 sum = vec3(0.0);\n"
    "    for (int i = 0; i < 64; i++) {\n"
    "        uv -= delta;\n"
    "        sum += texture(u_color, uv).rgb * weight;\n"
    "        weight *= u_params[0].w;\n"
    "    }\n"
    "    o_color = vec4(sum / 64.0 * u_params[0].z, 1.0);\n"
    "}\n";

static const char *combine_source =
    "void main() {\n"
    "    vec4 scene = texture(u_color, v_uv);\n"
    "    float depth = texture(u_depth, v_uv).r;\n"
    "    vec3 c = scene.rgb;\n"
    "    if (u_params[0].x > 0.0 && depth < 1.0) {\n"
    "        float ao = 0.0;\n"
    "        for (int x = -1; x <= 1; x++)\n"
    "            for (int y = -1; y <= 1; y++)\n"
    "                ao += texture(u_extra, v_uv + vec2(x, y) * u_texel * 2.0).r;\n"
    "        c *= mix(1.0, ao / 9.0, u_params[0].x);\n"
    "    }\n"
    "    if (u_params[0].y > 0.0 && depth < 1.0) {\n"
    "        vec3 p = world_at(v_uv, depth);\n"
    "        vec3 d = p - u_eye;\n"
    "        float far = length(d);\n"
    "        float height = max(min(p.y, u_eye.y) - u_params[0].w, 0.0);\n"
    "        float amount = 1.0 - exp(-far * u_params[0].y * exp(-height * u_params[0].z));\n"
    "        vec3 haze = u_params[1].w > 0.5 ? sky_base(d / far) * u_sky_ambient : u_params[1].rgb;\n"
    "        c = mix(c, haze, amount);\n"
    "    }\n"
    "    if (u_params[2].x > 0.0) {\n"
    "        vec3 v = vec3(0.0);\n"
    "        v += texture(u_extra2, v_uv + vec2(-0.5, -0.5) * u_texel * 2.0).rgb;\n"
    "        v += texture(u_extra2, v_uv + vec2(0.5, -0.5) * u_texel * 2.0).rgb;\n"
    "        v += texture(u_extra2, v_uv + vec2(-0.5, 0.5) * u_texel * 2.0).rgb;\n"
    "        v += texture(u_extra2, v_uv + vec2(0.5, 0.5) * u_texel * 2.0).rgb;\n"
    "        c += v * 0.25;\n"
    "    }\n"
    "    if (u_params[2].y > 0.0)\n"
    "        c += texture(u_rays, v_uv).rgb;\n"
    "    o_color = vec4(c, scene.a);\n"
    "}\n";

static const char *dof_source =
    "float blur_at(vec2 uv, float focus) {\n"
    "    float d = length(world_at(uv, texture(u_depth, uv).r) - u_eye);\n"
    "    return clamp(abs(d - focus) / max(u_params[0].z, 1e-3), 0.0, 1.0);\n"
    "}\n"
    "void main() {\n"
    "    float focus = u_params[0].y;\n"
    "    if (focus <= 0.0) {\n"
    "        focus = 0.0;\n"
    "        for (int i = 0; i < 5; i++) {\n"
    "            vec2 o = vec2(i == 1 ? 0.02 : i == 2 ? -0.02 : 0.0, i == 3 ? 0.02 : i == 4 ? -0.02 : 0.0);\n"
    "            focus += length(world_at(vec2(0.5) + o, texture(u_depth, vec2(0.5) + o).r) - u_eye);\n"
    "        }\n"
    "        focus /= 5.0;\n"
    "    }\n"
    "    float own = blur_at(v_uv, focus);\n"
    "    vec4 center = texture(u_color, v_uv);\n"
    "    vec3 sum = center.rgb;\n"
    "    float total = 1.0;\n"
    "    float spin = ign(gl_FragCoord.xy) * 6.2831853;\n"
    "    for (int i = 0; i < 32; i++) {\n"
    "        float fi = float(i) + 0.5;\n"
    "        float r = sqrt(fi / 32.0);\n"
    "        float a = fi * 2.39996 + spin;\n"
    "        vec2 uv = v_uv + vec2(cos(a), sin(a)) * r * own * u_params[0].x * u_texel;\n"
    "        float theirs = blur_at(uv, focus);\n"
    "        float w = smoothstep(r * own - 0.1, r * own + 0.05, theirs);\n"
    "        sum += texture(u_color, uv).rgb * w;\n"
    "        total += w;\n"
    "    }\n"
    "    o_color = vec4(sum / total, center.a);\n"
    "}\n";

static const char *bloom_down_source =
    "vec3 tap(vec2 o) { return texture(u_color, v_uv + o * u_texel).rgb; }\n"
    "void main() {\n"
    "    vec3 a = tap(vec2(-2.0, 2.0)), b = tap(vec2(0.0, 2.0)), c = tap(vec2(2.0, 2.0));\n"
    "    vec3 d = tap(vec2(-2.0, 0.0)), e = tap(vec2(0.0)), f = tap(vec2(2.0, 0.0));\n"
    "    vec3 g = tap(vec2(-2.0, -2.0)), h = tap(vec2(0.0, -2.0)), i = tap(vec2(2.0, -2.0));\n"
    "    vec3 j = tap(vec2(-1.0, 1.0)), k = tap(vec2(1.0, 1.0)), l = tap(vec2(-1.0, -1.0)), m = tap(vec2(1.0, -1.0));\n"
    "    vec3 down = e * 0.125 + (a + c + g + i) * 0.03125 + (b + d + f + h) * 0.0625 + (j + k + l + m) * 0.125;\n"
    "    if (u_params[0].z > 0.5) {\n"
    "        down = min(down, vec3(64.0));\n"
    "        float bright = max(down.r, max(down.g, down.b));\n"
    "        float knee = max(u_params[0].y, 1e-4);\n"
    "        float soft = clamp(bright - u_params[0].x + knee, 0.0, 2.0 * knee);\n"
    "        soft = soft * soft / (4.0 * knee);\n"
    "        down *= max(soft, bright - u_params[0].x) / max(bright, 1e-4);\n"
    "    }\n"
    "    o_color = vec4(down, 1.0);\n"
    "}\n";

static const char *bloom_up_source =
    "vec3 tap(vec2 o) { return texture(u_color, v_uv + o * u_texel * u_params[0].x).rgb; }\n"
    "void main() {\n"
    "    vec3 s = tap(vec2(-1.0, 1.0)) + 2.0 * tap(vec2(0.0, 1.0)) + tap(vec2(1.0, 1.0)) +\n"
    "             2.0 * tap(vec2(-1.0, 0.0)) + 4.0 * tap(vec2(0.0)) + 2.0 * tap(vec2(1.0, 0.0)) +\n"
    "             tap(vec2(-1.0, -1.0)) + 2.0 * tap(vec2(0.0, -1.0)) + tap(vec2(1.0, -1.0));\n"
    "    o_color = vec4(s / 16.0, 1.0);\n"
    "}\n";

static const char *adapt_source =
    "void main() {\n"
    "    float total = 0.0;\n"
    "    for (int y = 0; y < 8; y++)\n"
    "        for (int x = 0; x < 8; x++) {\n"
    "            vec3 c = texture(u_color, (vec2(x, y) + 0.5) / 8.0).rgb;\n"
    "            total += log2(max(luma(c), 1e-4));\n"
    "        }\n"
    "    float average = exp2(total / 64.0);\n"
    "    float wanted = clamp(0.3 / max(average, 1e-4), u_params[0].z, u_params[0].w);\n"
    "    float before = texture(u_extra, vec2(0.5)).r;\n"
    "    if (before <= 0.0 || before > 100.0) before = wanted;\n"
    "    float k = 1.0 - exp(-u_params[0].y * u_params[0].x);\n"
    "    o_color = vec4(mix(before, wanted, k), 0.0, 0.0, 1.0);\n"
    "}\n";

static const char *tone_source =
    "void main() {\n"
    "    vec4 hdr = texture(u_color, v_uv);\n"
    "    vec3 c = hdr.rgb;\n"
    "    if (u_params[0].y > 0.0) c += texture(u_extra, v_uv).rgb * u_params[0].y;\n"
    "    c *= u_params[0].x * mix(1.0, texture(u_extra2, vec2(0.5)).r, u_params[2].w);\n"
    "    float warmth = u_params[1].z;\n"
    "    c *= vec3(1.0 + warmth * 0.12, 1.0 + warmth * 0.015, 1.0 - warmth * 0.12);\n"
    "    c = tonemap(max(c, 0.0), int(u_params[0].z));\n"
    "    vec3 g = pow(c, vec3(1.0 / 2.2));\n"
    "    g = clamp((g - 0.5) * u_params[0].w + 0.5, 0.0, 1.0);\n"
    "    float l = luma(g);\n"
    "    float spread = max(g.r, max(g.g, g.b)) - min(g.r, min(g.g, g.b));\n"
    "    float saturation = u_params[1].x * (1.0 + u_params[1].y * (1.0 - spread));\n"
    "    g = mix(vec3(l), g, saturation);\n"
    "    vec3 tint = mix(u_params[2].rgb, u_params[3].rgb, smoothstep(0.0, 1.0, l));\n"
    "    g = mix(g, g * tint, u_params[1].w);\n"
    "    o_color = vec4(clamp(g, 0.0, 1.0), 1.0);\n"
    "}\n";

static const char *final_source =
    "vec3 tap(vec2 uv) { return texture(u_color, uv).rgb; }\n"
    "vec3 fxaa(vec2 uv) {\n"
    "    vec2 t = u_texel;\n"
    "    vec3 nw = tap(uv + vec2(-1.0, -1.0) * t), ne = tap(uv + vec2(1.0, -1.0) * t);\n"
    "    vec3 sw = tap(uv + vec2(-1.0, 1.0) * t), se = tap(uv + vec2(1.0, 1.0) * t);\n"
    "    vec3 m = tap(uv);\n"
    "    float lnw = luma(nw), lne = luma(ne), lsw = luma(sw), lse = luma(se), lm = luma(m);\n"
    "    float lo = min(lm, min(min(lnw, lne), min(lsw, lse)));\n"
    "    float hi = max(lm, max(max(lnw, lne), max(lsw, lse)));\n"
    "    if (hi - lo < max(0.0312, hi * 0.125)) return m;\n"
    "    vec2 dir = vec2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));\n"
    "    float reduce = max((lnw + lne + lsw + lse) * 0.03125, 1.0 / 128.0);\n"
    "    float smallest = 1.0 / (min(abs(dir.x), abs(dir.y)) + reduce);\n"
    "    dir = clamp(dir * smallest, vec2(-8.0), vec2(8.0)) * t;\n"
    "    vec3 a = 0.5 * (tap(uv + dir * (1.0 / 3.0 - 0.5)) + tap(uv + dir * (2.0 / 3.0 - 0.5)));\n"
    "    vec3 b = a * 0.5 + 0.25 * (tap(uv - dir * 0.5) + tap(uv + dir * 0.5));\n"
    "    float lb = luma(b);\n"
    "    return lb < lo || lb > hi ? a : b;\n"
    "}\n"
    "vec3 sample_(vec2 uv) { return u_params[0].x > 0.5 ? fxaa(uv) : tap(uv); }\n"
    "void main() {\n"
    "    vec2 uv = v_uv;\n"
    "    vec3 c;\n"
    "    if (u_params[0].w > 0.0) {\n"
    "        vec2 o = (uv - 0.5) * u_params[0].w * 0.012;\n"
    "        c = vec3(sample_(uv + o).r, sample_(uv).g, sample_(uv - o).b);\n"
    "    } else\n"
    "        c = sample_(uv);\n"
    "    if (u_params[1].x > 0.0) {\n"
    "        vec3 around = tap(uv + vec2(u_texel.x, 0.0)) + tap(uv - vec2(u_texel.x, 0.0)) +\n"
    "                      tap(uv + vec2(0.0, u_texel.y)) + tap(uv - vec2(0.0, u_texel.y));\n"
    "        c = max(c + (c * 4.0 - around) * u_params[1].x * 0.25, 0.0);\n"
    "    }\n"
    "    if (u_params[0].y > 0.0) {\n"
    "        vec2 d = (uv - 0.5) * vec2(u_texel.y / u_texel.x, 1.0);\n"
    "        c *= 1.0 - u_params[0].y * smoothstep(0.25, 0.95, length(d) * 1.2);\n"
    "    }\n"
    "    if (u_params[0].z > 0.0) {\n"
    "        float n = fract(sin(dot(gl_FragCoord.xy + fract(u_time) * 517.0, vec2(12.9898, 78.233))) * 43758.5453);\n"
    "        c += (n - 0.5) * u_params[0].z * 0.12 * (1.0 - luma(c) * 0.5);\n"
    "    }\n"
    "    o_color = vec4(clamp(c, 0.0, 1.0), 1.0);\n"
    "}\n";
/* The shadow pass only writes depth; cut-out (alpha tested) surfaces leave holes. */
static const char *depth3_source =
    "#version 330 core\n"
    "in vec2 v_uv;\nin vec4 v_color;\n"
    "uniform sampler2D u_texture;\nuniform vec4 u_tint;\nuniform float u_alpha_cutoff;\n"
    "void main() {\n"
    "    float a = texture(u_texture, v_uv).a * v_color.a * u_tint.a;\n"
    "    if (a < (u_alpha_cutoff > 0.0 ? u_alpha_cutoff : 0.1)) discard;\n"
    "}\n";

static GLuint compile(GLenum kind, const char **parts, int count, char *log, int log_size) {
    GLuint shader = glCreateShader_(kind);
#ifdef __EMSCRIPTEN__
    /* The first part opens with the version line; ES needs its own and default precisions. */
    const char *web_parts[16];
    char *first = NULL;
    if (count > 0 && count <= 15 && strncmp(parts[0], "#version", 8) == 0) {
        const char *rest = strchr(parts[0], '\n');
        rest = rest ? rest + 1 : "";
        first = (char *)malloc(strlen(web_glsl_header) + strlen(rest) + 1);
        strcpy(first, web_glsl_header);
        strcat(first, rest);
        web_parts[0] = first;
        for (int i = 1; i < count; i++)
            web_parts[i] = parts[i];
        parts = web_parts;
    }
    glShaderSource_(shader, count, parts, NULL);
    free(first);
#else
    glShaderSource_(shader, count, parts, NULL);
#endif
    glCompileShader_(shader);
    GLint ok = 0;
    glGetShaderiv_(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glGetShaderInfoLog_(shader, log_size, NULL, log);
        glDeleteShader_(shader);
        return 0;
    }
    return shader;
}
/* Links a program from vertex and fragment sources; 0 with `log` filled on failure. */
static GLuint program(const char **vertex, int vertex_count, const char **fragment,
                      int fragment_count, char *log, int log_size) {
    GLuint v = compile(GL_VERTEX_SHADER, vertex, vertex_count, log, log_size);
    if (!v)
        return 0;
    GLuint f = compile(GL_FRAGMENT_SHADER, fragment, fragment_count, log, log_size);
    if (!f) {
        glDeleteShader_(v);
        return 0;
    }
    GLuint p = glCreateProgram_();
    glAttachShader_(p, v);
    glAttachShader_(p, f);
    glLinkProgram_(p);
    glDeleteShader_(v);
    glDeleteShader_(f);
    GLint ok = 0;
    glGetProgramiv_(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog_(p, log_size, NULL, log);
        glDeleteProgram_(p);
        return 0;
    }
    return p;
}

/* --- Textures ------------------------------------------------------------------------------ */
static int texture_slot(void) {
    for (int i = 1; i < AP_MAX_TEXTURES; i++)
        if (!A.textures[i].used)
            return i;
    fail("too many textures (%d)", AP_MAX_TEXTURES - 1);
    return 0;
}
static Texture *texture_of(long id) {
    if (id <= 0 || id >= AP_MAX_TEXTURES || !A.textures[id].used)
        return NULL;
    return &A.textures[id];
}
static int texture_create(const unsigned char *rgba, int width, int height, bool smooth) {
    int slot = texture_slot();
    if (!slot)
        return 0;
    Texture *t = &A.textures[slot];
    glGenTextures_(1, &t->id);
    glBindTexture_(GL_TEXTURE_2D, t->id);
    glPixelStorei_(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D_(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    GLint filter = smooth ? GL_LINEAR : GL_NEAREST;
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    t->width = width;
    t->height = height;
    t->used = true;
    t->flipped = false;
    A.batch_texture = 0; /* the binding changed under the batch */
    return slot;
}

/* --- The 2D batch -------------------------------------------------------------------------- */
static void flush3(void);
static void use_blend(int mode) {
    switch (mode) {
    case 1: /* additive */
        glBlendFuncSeparate_(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE);
        break;
    case 2: /* multiply */
        glBlendFuncSeparate_(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case 3: /* premultiplied alpha */
        glBlendFuncSeparate_(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    default:
        glBlendFuncSeparate_(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                             GL_ONE_MINUS_SRC_ALPHA);
    }
}
static void flush(void) {
    if (!A.batch_count)
        return;
    GLuint active = A.program2;
    GLint mvp = A.mvp2, sampler = A.texture2, time = A.time2, resolution = A.resolution2;
    if (A.shader && A.shaders[A.shader].used) {
        active = A.shaders[A.shader].program;
        mvp = glGetUniformLocation_(active, "u_mvp");
        sampler = glGetUniformLocation_(active, "u_texture");
        time = glGetUniformLocation_(active, "u_time");
        resolution = glGetUniformLocation_(active, "u_resolution");
    }
    glUseProgram_(active);
    glUniformMatrix4fv_(mvp, 1, GL_FALSE, A.projection);
    glUniform1i_(sampler, 0);
    glUniform1f_(time, (float)A.time);
    glUniform2f_(resolution, A.logical_w, A.logical_h);
    glActiveTexture_(GL_TEXTURE0);
    glBindTexture_(GL_TEXTURE_2D, A.batch_texture);
    glBindVertexArray_(A.vao2);
    glBindBuffer_(GL_ARRAY_BUFFER, A.vbo2);
    glBufferData_(GL_ARRAY_BUFFER, AP_BATCH_VERTICES * sizeof(Vertex2), NULL, GL_STREAM_DRAW);
    glBufferSubData_(GL_ARRAY_BUFFER, 0, A.batch_count * sizeof(Vertex2), A.batch);
    glDrawArrays_(GL_TRIANGLES, 0, A.batch_count);
    A.batch_count = 0;
}
/* Makes room for `count` vertices drawn with texture `id` (a GL name). */
static Vertex2 *reserve(GLuint id, int count) {
    if (A.in3d)
        flush3();
    if (A.batch_texture != id || A.batch_count + count > AP_BATCH_VERTICES) {
        flush();
        A.batch_texture = id;
    }
    Vertex2 *out = A.batch + A.batch_count;
    A.batch_count += count;
    return out;
}
static void put(Vertex2 *v, float x, float y, float u, float w, const unsigned char *color) {
    const float *t = A.transform[A.transform_depth];
    v->x = t[0] * x + t[2] * y + t[4];
    v->y = t[1] * x + t[3] * y + t[5];
    v->u = u;
    v->v = w;
    v->r = color[0], v->g = color[1], v->b = color[2], v->a = color[3];
}
static GLuint white(void) {
    return A.textures[A.white].id;
}
static void quad(GLuint texture, const float *xy, const float *uv, const unsigned char *color) {
    Vertex2 *v = reserve(texture, 6);
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; i++) {
        int k = order[i];
        put(v + i, xy[k * 2], xy[k * 2 + 1], uv[k * 2], uv[k * 2 + 1], color);
    }
}
static const float unit_uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};

/* The projection and viewport of the current target: the window (letterboxed when a virtual
   size is set) or a canvas. */
static void set_target(void) {
    flush();
    if (A.canvas) {
        Canvas *c = &A.canvases[A.canvas];
        glBindFramebuffer_(GL_FRAMEBUFFER, c->framebuffer);
        A.view_x = A.view_y = 0;
        A.view_w = c->width;
        A.view_h = c->height;
        A.logical_w = (float)c->width;
        A.logical_h = (float)c->height;
    } else {
        glBindFramebuffer_(GL_FRAMEBUFFER, 0);
        A.view_x = A.view_y = 0;
        A.view_w = A.pixel_width;
        A.view_h = A.pixel_height;
        A.logical_w = (float)A.width;
        A.logical_h = (float)A.height;
        if (A.virtual_width > 0 && A.virtual_height > 0) {
            float scale = fminf((float)A.pixel_width / A.virtual_width,
                                (float)A.pixel_height / A.virtual_height);
            A.view_w = (int)(A.virtual_width * scale);
            A.view_h = (int)(A.virtual_height * scale);
            A.view_x = (A.pixel_width - A.view_w) / 2;
            A.view_y = (A.pixel_height - A.view_h) / 2;
            A.logical_w = (float)A.virtual_width;
            A.logical_h = (float)A.virtual_height;
        }
    }
    glViewport_(A.view_x, A.view_y, A.view_w, A.view_h);
    m4_ortho(A.projection, 0, A.logical_w, A.logical_h, 0, -1, 1);
}

/* --- 3D vertex layout ---------------------------------------------------------------------- */
static void lookup_sky(GLuint program, GLint *sky) {
#define AP_SKY_LOOKUP(name) sky[S_##name] = glGetUniformLocation_(program, "u_" #name);
    AP_SKY_UNIFORMS(AP_SKY_LOOKUP)
}
static void lookup_uniforms(Program3 *p) {
#define AP_UNIFORM_LOOKUP(name) p->u[U_##name] = glGetUniformLocation_(p->id, "u_" #name);
    AP_UNIFORMS(AP_UNIFORM_LOOKUP)
    lookup_sky(p->id, p->sky);
}
/* Attributes 0 to 6 of Vertex3, from the bound array buffer, into the bound vertex array. */
static void vertex3_layout(void) {
    for (int i = 0; i < 7; i++)
        glEnableVertexAttribArray_(i);
    glVertexAttribPointer_(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex3), (void *)0);
    glVertexAttribPointer_(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex3),
                           (void *)offsetof(Vertex3, nx));
    glVertexAttribPointer_(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex3),
                           (void *)offsetof(Vertex3, u));
    glVertexAttribPointer_(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex3),
                           (void *)offsetof(Vertex3, r));
    glVertexAttribPointer_(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex3),
                           (void *)offsetof(Vertex3, tx));
    glVertexAttribIPointer_(5, 4, GL_UNSIGNED_SHORT, sizeof(Vertex3),
                            (void *)offsetof(Vertex3, joints));
    glVertexAttribPointer_(6, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex3),
                           (void *)offsetof(Vertex3, weights));
}
/* Attributes 7 to 11 (a model matrix and a color per instance) from the instance buffer. */
static void instance_layout(void) {
    glBindBuffer_(GL_ARRAY_BUFFER, A.instance_vbo);
    for (int i = 0; i < 5; i++) {
        glEnableVertexAttribArray_(7 + i);
        glVertexAttribPointer_(7 + i, 4, GL_FLOAT, GL_FALSE, 20 * sizeof(float),
                               (void *)(i * 4 * sizeof(float)));
        glVertexAttribDivisor_(7 + i, 1);
    }
}

/* --- Window and frames --------------------------------------------------------------------- */
static void refresh_size(void) {
    SDL_GetWindowSize(A.window, &A.width, &A.height);
    SDL_GetWindowSizeInPixels(A.window, &A.pixel_width, &A.pixel_height);
    if (A.width < 1)
        A.width = 1;
    if (A.height < 1)
        A.height = 1;
}
static void audio_close(void);
void ap_music_stop(void);
static void build_font(void);
static void model_release(struct Model *model);
static void post_close(void);
static void cloths_close(void);
static void vfx_close(void);

/* flags: 1 resizable, 2 fullscreen, 4 no vsync, 8 hidden (for tests and tools), 16 4x
   multisampling, 32 borderless, 64 see-through (what is drawn with alpha shows the desktop
   behind). */
void ap_open(const char *title, long width, long height, long flags) {
    if (A.open) {
        fail("a window is already open");
        return;
    }
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        fail("window size must be between 1 and 16384");
        return;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        fail("cannot start the video system: %s", SDL_GetError());
        return;
    }
#ifdef __EMSCRIPTEN__
    /* WebGL 2 */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, flags & 64 ? 8 : 0);
    if (flags & 16) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
    }
    SDL_WindowFlags window_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (flags & 1)
        window_flags |= SDL_WINDOW_RESIZABLE;
#ifdef __EMSCRIPTEN__
    /* The page sizes the canvas to the browser window; SDL follows it only when resizable. */
    window_flags |= SDL_WINDOW_RESIZABLE;
#endif
    if (flags & 2)
        window_flags |= SDL_WINDOW_FULLSCREEN;
    if (flags & 8)
        window_flags |= SDL_WINDOW_HIDDEN;
    if (flags & 32)
        window_flags |= SDL_WINDOW_BORDERLESS;
    if (flags & 64)
        window_flags |= SDL_WINDOW_TRANSPARENT;
    SDL_Window *window = SDL_CreateWindow(title, (int)width, (int)height, window_flags);
    if (!window) {
        fail("cannot create the window: %s", SDL_GetError());
        SDL_Quit();
        return;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (!context) {
        fail("cannot create an OpenGL 3.3 context: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return;
    }
    const char *missing = NULL;
#define AP_GL_LOAD(result, name, arguments)                                                        \
    gl##name##_ = (result(APIENTRY *) arguments)SDL_GL_GetProcAddress("gl" #name);                 \
    if (!gl##name##_ && !missing)                                                                  \
        missing = "gl" #name;
    AP_GL_FUNCTIONS(AP_GL_LOAD)
#ifdef __EMSCRIPTEN__
    glDrawBuffer_ = web_draw_buffer;
    glColorMaski_ = web_color_mask_i;
    glDisablei_ = web_disable_i;
    glPolygonMode_ = web_polygon_mode;
    glGetBufferSubData_ = web_get_buffer_sub_data;
    missing = NULL;
#define AP_GL_CHECK(result, name, arguments)                                                       \
    if (!gl##name##_ && !missing)                                                                  \
        missing = "gl" #name;
    AP_GL_FUNCTIONS(AP_GL_CHECK)
    /* Float render targets (HDR, captured passes) and their filtering and blending. */
    {
        EMSCRIPTEN_WEBGL_CONTEXT_HANDLE web = emscripten_webgl_get_current_context();
        emscripten_webgl_enable_extension(web, "EXT_color_buffer_float");
        emscripten_webgl_enable_extension(web, "EXT_color_buffer_half_float");
        emscripten_webgl_enable_extension(web, "OES_texture_float_linear");
        emscripten_webgl_enable_extension(web, "EXT_float_blend");
        emscripten_webgl_enable_extension(web, "OES_draw_buffers_indexed");
        emscripten_webgl_enable_extension(web, "WEBGL_polygon_mode");
    }
#endif
    if (missing) {
        fail("the OpenGL driver lacks %s (OpenGL 3.3 is required)", missing);
        SDL_GL_DestroyContext(context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return;
    }
    memset(&A, 0, sizeof A);
    A.window = window;
    A.context = context;
    A.open = true;
    session_count++;
    A.master_volume = 1;
    A.listener_forward[2] = -1;
    A.listener_right[0] = 1;
    SDL_GL_SetSwapInterval(flags & 4 ? 0 : 1);
    refresh_size();
#ifdef __EMSCRIPTEN__
    if (!(flags & 1)) {
        A.fixed_width = A.virtual_width = (int)width;
        A.fixed_height = A.virtual_height = (int)height;
    }
#endif

    char log[1024] = "";
    const char *vertex[] = {vertex2_source};
    const char *fragment[] = {fragment2_header, fragment2_default, fragment2_main};
    A.program2 = program(vertex, 1, fragment, 3, log, sizeof log);
    const char *vertex3[] = {vertex3_source};
    const char *fragment3[] = {fragment3_head, sky_source, fragment3_body};
    const char *depth3[] = {depth3_source};
    A.lit3.id = A.program2 ? program(vertex3, 1, fragment3, 3, log, sizeof log) : 0;
    A.depth3.id = A.lit3.id ? program(vertex3, 1, depth3, 1, log, sizeof log) : 0;
    if (!A.program2 || !A.lit3.id || !A.depth3.id) {
        fail("cannot build the built-in shaders: %s", log);
        A.open = false;
        SDL_GL_DestroyContext(context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return;
    }
    A.mvp2 = glGetUniformLocation_(A.program2, "u_mvp");
    A.texture2 = glGetUniformLocation_(A.program2, "u_texture");
    A.time2 = glGetUniformLocation_(A.program2, "u_time");
    A.resolution2 = glGetUniformLocation_(A.program2, "u_resolution");
    lookup_uniforms(&A.lit3);
    lookup_uniforms(&A.depth3);

    A.batch = malloc(AP_BATCH_VERTICES * sizeof(Vertex2));
    A.batch3 = malloc(AP_BATCH_VERTICES * sizeof(Vertex3));
    glGenVertexArrays_(1, &A.vao2);
    glBindVertexArray_(A.vao2);
    glGenBuffers_(1, &A.vbo2);
    glBindBuffer_(GL_ARRAY_BUFFER, A.vbo2);
    glBufferData_(GL_ARRAY_BUFFER, AP_BATCH_VERTICES * sizeof(Vertex2), NULL, GL_STREAM_DRAW);
    glEnableVertexAttribArray_(0);
    glVertexAttribPointer_(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2), (void *)0);
    glEnableVertexAttribArray_(1);
    glVertexAttribPointer_(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2),
                           (void *)offsetof(Vertex2, u));
    glEnableVertexAttribArray_(2);
    glVertexAttribPointer_(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex2),
                           (void *)offsetof(Vertex2, r));
    glGenVertexArrays_(1, &A.vao3);
    glBindVertexArray_(A.vao3);
    glGenBuffers_(1, &A.vbo3);
    glBindBuffer_(GL_ARRAY_BUFFER, A.vbo3);
    glBufferData_(GL_ARRAY_BUFFER, AP_BATCH_VERTICES * sizeof(Vertex3), NULL, GL_STREAM_DRAW);
    vertex3_layout();
    /* One instance buffer shared by every mesh's vertex array; never empty, so plain draws can
       read instance 0 from it harmlessly. */
    A.instance_capacity = 256;
    A.instance_data = malloc((size_t)A.instance_capacity * 20 * sizeof(float));
    glGenBuffers_(1, &A.instance_vbo);
    glBindBuffer_(GL_ARRAY_BUFFER, A.instance_vbo);
    glBufferData_(GL_ARRAY_BUFFER, (ptrdiff_t)A.instance_capacity * 20 * sizeof(float), NULL,
                  GL_STREAM_DRAW);
    glBindVertexArray_(A.vao3);
    instance_layout();
    glBindVertexArray_(0);
    glGenTextures_(1, &A.joint_texture);
    glBindTexture_(GL_TEXTURE_2D, A.joint_texture);
    glTexImage2D_(GL_TEXTURE_2D, 0, 0x8814 /* GL_RGBA32F */, AP_MAX_JOINTS * 4, 1, 0, GL_RGBA,
                  GL_FLOAT, NULL);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    A.shadow_strength = 0.75f;
    A.shadow_soft = 1.5f;
    A.sun_strength = 1;

    static const unsigned char white_pixel[4] = {255, 255, 255, 255};
    A.white = texture_create(white_pixel, 1, 1, false);
    build_font();
    for (int i = 0; i < AP_STACK_DEPTH; i++) {
        A.transform[i][0] = A.transform[i][3] = 1;
        m4_identity(A.model[i]);
    }
    A.lighting = true;
    A.ambient[0] = A.ambient[1] = A.ambient[2] = 0.35f;
    A.sun_direction[0] = -0.4f, A.sun_direction[1] = -1.0f, A.sun_direction[2] = -0.6f;
    A.sun_color[0] = A.sun_color[1] = A.sun_color[2] = 0.8f;
    A.shininess = 32;
    A.build_color[0] = A.build_color[1] = A.build_color[2] = A.build_color[3] = 255;
    glEnable_(GL_BLEND);
    use_blend(0);
    glDisable_(GL_DEPTH_TEST);
    glDisable_(GL_CULL_FACE);
#ifndef __EMSCRIPTEN__ /* WebGL multisamples by the context's antialias attribute */
    if (flags & 16)
        glEnable_(0x809D /* GL_MULTISAMPLE */);
#endif
    set_target();
    A.start_ticks = A.last_ticks = SDL_GetPerformanceCounter();
    A.delta = 1.0 / 60.0;
    SDL_StartTextInput(window);
}
bool ap_is_open(void) {
    return A.open;
}
void ap_close(void) {
    if (!A.open)
        return;
    audio_close();
    for (int i = 0; i < AP_MAX_GAMEPADS; i++)
        if (A.gamepads[i])
            SDL_CloseGamepad(A.gamepads[i]);
    for (int i = 1; i < AP_MAX_TEXTURES; i++)
        if (A.textures[i].used)
            glDeleteTextures_(1, &A.textures[i].id);
    for (int i = 1; i < AP_MAX_MESHES; i++)
        if (A.meshes[i].used) {
            glDeleteVertexArrays_(1, &A.meshes[i].vao);
            glDeleteBuffers_(1, &A.meshes[i].vbo);
            glDeleteBuffers_(1, &A.meshes[i].ebo);
        }
    for (int i = 1; i < AP_MAX_CANVASES; i++)
        if (A.canvases[i].used) {
            glDeleteFramebuffers_(1, &A.canvases[i].framebuffer);
            glDeleteRenderbuffers_(1, &A.canvases[i].depth);
        }
    for (int i = 1; i < AP_MAX_SHADERS; i++)
        if (A.shaders[i].used)
            glDeleteProgram_(A.shaders[i].program);
    for (int i = 1; i < AP_MAX_SOUNDS; i++)
        if (A.sounds[i].used)
            SDL_free(A.sounds[i].data);
    for (int i = 1; i < AP_MAX_MODELS; i++)
        if (A.models[i])
            model_release(A.models[i]);
    if (A.shadow_fbo) {
        glDeleteFramebuffers_(1, &A.shadow_fbo);
        glDeleteTextures_(1, &A.shadow_depth);
    }
    post_close();
    cloths_close();
    vfx_close();
    glDeleteTextures_(1, &A.joint_texture);
    glDeleteBuffers_(1, &A.instance_vbo);
    free(A.instance_data);
    free(A.batch);
    free(A.batch3);
    free(A.build_vertices);
    free(A.build_indices);
    free(A.pixels);
    SDL_GL_DestroyContext(A.context);
    SDL_DestroyWindow(A.window);
    SDL_Quit();
    memset(&A, 0, sizeof A);
}
void ap_request_close(void) {
    A.closing = true;
}
static void audio_update(void);
void ap_screenshot(const char *path);
void ap_shadow_end(void);
static void to_logical(float px, float py, float *x, float *y) {
    /* Window points to the coordinates of the window's drawing area: the same thing, unless
       a virtual size letterboxes it. */
    *x = px;
    *y = py;
    if (A.virtual_width <= 0 || A.virtual_height <= 0)
        return;
    double sx = (double)A.pixel_width / A.width, sy = (double)A.pixel_height / A.height;
    double scale = fmin((double)A.pixel_width / A.virtual_width,
                        (double)A.pixel_height / A.virtual_height);
    double ox = (A.pixel_width - A.virtual_width * scale) / 2;
    double oy = (A.pixel_height - A.virtual_height * scale) / 2;
    *x = (float)((px * sx - ox) / scale);
    *y = (float)((py * sy - oy) / scale);
}
static void handle(const SDL_Event *e) {
    switch (e->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        A.closing = true;
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (e->key.scancode < AP_KEYS)
            A.keys[e->key.scancode] = e->type == SDL_EVENT_KEY_DOWN;
        break;
    case SDL_EVENT_MOUSE_MOTION: {
        float x, y, x0, y0;
        to_logical(e->motion.x, e->motion.y, &x, &y);
        to_logical(e->motion.x - e->motion.xrel, e->motion.y - e->motion.yrel, &x0, &y0);
        A.mouse_x = x;
        A.mouse_y = y;
        A.mouse_dx += x - x0;
        A.mouse_dy += y - y0;
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        A.buttons |= 1u << e->button.button;
        A.clicks |= 1u << e->button.button;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        A.buttons &= ~(1u << e->button.button);
        A.unclicks |= 1u << e->button.button;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        A.wheel_x += e->wheel.x;
        A.wheel_y += e->wheel.y;
        break;
    case SDL_EVENT_TEXT_INPUT:
        strncat(A.text, e->text.text, sizeof A.text - strlen(A.text) - 1);
        break;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        refresh_size();
        if (!A.canvas)
            set_target();
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        for (int i = 0; i < AP_MAX_GAMEPADS; i++)
            if (!A.gamepads[i]) {
                A.gamepads[i] = SDL_OpenGamepad(e->gdevice.which);
                break;
            }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (int i = 0; i < AP_MAX_GAMEPADS; i++)
            if (A.gamepads[i] && SDL_GetGamepadID(A.gamepads[i]) == e->gdevice.which) {
                SDL_CloseGamepad(A.gamepads[i]);
                A.gamepads[i] = NULL;
            }
        break;
    }
}
/* Shows what the frame drew and keeps the frame rate. */
static void end3d(void);
static void present(void) {
    if (A.in3d && A.shadow_pass)
        ap_shadow_end();
    if (A.in3d)
        end3d();
    flush();
    if (A.canvas) {
        A.canvas = 0;
        set_target();
    }
    SDL_GL_SwapWindow(A.window);
#ifdef __EMSCRIPTEN__
    /* The browser shows the canvas once control returns to it: wait for its next animation
       frame, and more of them while a lower frame rate's budget is unspent. */
    for (;;) {
        ap_web_next_frame();
        if (A.target_fps <= 0)
            break;
        double spent = (double)(SDL_GetPerformanceCounter() - A.last_ticks) /
                       (double)SDL_GetPerformanceFrequency();
        if (spent >= 1.0 / A.target_fps - 0.004)
            break;
    }
#else
    if (A.target_fps > 0) {
        double budget = 1.0 / A.target_fps;
        double spent = (double)(SDL_GetPerformanceCounter() - A.last_ticks) /
                       (double)SDL_GetPerformanceFrequency();
        if (spent < budget)
            SDL_DelayPrecise((Uint64)((budget - spent) * 1e9));
    }
#endif
}
/* Seconds every frame counts as, whatever it really took (0: the real time). */
static double fixed_delta = 0;
void ap_fixed_delta(double seconds) {
    fixed_delta = seconds > 0 ? seconds : 0;
}
/* Starts a frame: presents the previous one, reads input, and advances the clock. Returns
   false once the window should close. */
bool ap_frame(void) {
    if (!ready())
        return false;
    /* APERTURE_FRAMES=n ends the loop after n frames, and APERTURE_SCREENSHOT=path saves the
       last one: for running a game unattended (tests, CI, thumbnails). */
    const char *limit = getenv("APERTURE_FRAMES");
    if (limit && *limit && A.frame_started && A.frames >= atol(limit)) {
        const char *shot = getenv("APERTURE_SCREENSHOT");
        if (shot && *shot && !A.closing)
            ap_screenshot(shot);
        A.closing = true;
    }
    if (A.frame_started)
        present();
    A.frame_started = true;
    Uint64 now = SDL_GetPerformanceCounter();
    A.delta = (double)(now - A.last_ticks) / (double)SDL_GetPerformanceFrequency();
    if (A.frames == 0)
        A.delta = A.target_fps > 0 ? 1.0 / A.target_fps : 1.0 / 60.0;
    if (A.delta > 0.25)
        A.delta = 0.25; /* a stall (a breakpoint, a dragged window) is not one long step */
    /* Unattended runs are deterministic: every frame is exactly one frame at the target rate,
       however fast the machine draws, so ticks and timers give the same result every run. */
    bool fixed = (limit && *limit) || fixed_delta > 0;
    if (fixed)
        A.delta = fixed_delta > 0 ? fixed_delta : A.target_fps > 0 ? 1.0 / A.target_fps : 1.0 / 60.0;
    A.last_ticks = now;
    A.time = fixed ? A.time + A.delta
                             : (double)(now - A.start_ticks) / (double)SDL_GetPerformanceFrequency();
    double instant = A.delta > 0 ? 1.0 / A.delta : 0;
    A.fps = A.frames == 0 ? instant : A.fps * 0.9 + instant * 0.1;
    A.frames++;

    memcpy(A.previous_keys, A.keys, sizeof A.keys);
    memcpy(A.previous_pad_buttons, A.pad_buttons, sizeof A.pad_buttons);
    A.previous_buttons = A.buttons;
    A.clicks = A.unclicks = 0;
    A.mouse_dx = A.mouse_dy = A.wheel_x = A.wheel_y = 0;
    A.text[0] = 0;
    SDL_Event event;
    while (SDL_PollEvent(&event))
        handle(&event);
    for (int i = 0; i < AP_MAX_GAMEPADS; i++)
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
            A.pad_buttons[i][b] =
                A.gamepads[i] && SDL_GetGamepadButton(A.gamepads[i], (SDL_GamepadButton)b);
    audio_update();
    A.transform_depth = 0;
    A.model_depth = 0;
    m4_identity(A.model[0]);
    A.shadow_ready = false; /* each frame draws its own shadows */
    set_target();
    return !A.closing;
}
double ap_delta(void) {
    return A.delta;
}
double ap_time(void) {
    return A.time;
}
double ap_fps(void) {
    return A.fps;
}
long ap_frame_count(void) {
    return A.frames;
}
void ap_target_fps(long fps) {
    A.target_fps = fps < 0 ? 0 : (int)fps;
}
void ap_vsync(bool on) {
    if (ready())
        SDL_GL_SetSwapInterval(on ? 1 : 0);
}
long ap_width(void) {
    return A.canvas ? A.canvases[A.canvas].width : A.virtual_width > 0 ? A.virtual_width : A.width;
}
long ap_height(void) {
    return A.canvas  ? A.canvases[A.canvas].height
           : A.virtual_height > 0 ? A.virtual_height
                                  : A.height;
}
long ap_window_width(void) {
    return A.fixed_width > 0 ? A.fixed_width : A.width;
}
long ap_window_height(void) {
    return A.fixed_height > 0 ? A.fixed_height : A.height;
}
/* Draw in a fixed coordinate space scaled to the window with bars; 0, 0 turns it off. */
void ap_virtual_size(long width, long height) {
    if (!ready())
        return;
    A.virtual_width = width > 0 ? (int)width : A.fixed_width;
    A.virtual_height = height > 0 ? (int)height : A.fixed_height;
    if (!A.canvas)
        set_target();
}
void ap_set_title(const char *title) {
    if (ready())
        SDL_SetWindowTitle(A.window, title);
}
void ap_set_size(long width, long height) {
    if (ready() && width > 0 && height > 0) {
#ifdef __EMSCRIPTEN__
        /* The page sizes the canvas; a fixed-size game gets the new size to scale instead. */
        if (A.fixed_width > 0) {
            if (A.virtual_width == A.fixed_width && A.virtual_height == A.fixed_height) {
                A.virtual_width = (int)width;
                A.virtual_height = (int)height;
            }
            A.fixed_width = (int)width;
            A.fixed_height = (int)height;
        }
#else
        SDL_SetWindowSize(A.window, (int)width, (int)height);
#endif
        refresh_size();
        if (!A.canvas)
            set_target();
    }
}
void ap_fullscreen(bool on) {
    if (ready())
        SDL_SetWindowFullscreen(A.window, on);
}
bool ap_is_fullscreen(void) {
    return A.open && (SDL_GetWindowFlags(A.window) & SDL_WINDOW_FULLSCREEN) != 0;
}
void ap_show_cursor(bool on) {
    if (!ready())
        return;
    if (on)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}
/* --- See-through windows ------------------------------------------------------------------- */

/* The parts of a see-through window that take the mouse; clicks elsewhere go to whatever is
   behind it. Areas are gathered with ap_input_add between ap_input_begin and ap_input_apply,
   and the window's shape is only rebuilt when they (or the window's size) change, because
   setting a shape is slow. */
#define AP_MAX_INPUT_AREAS 64
static struct {
    int pending[AP_MAX_INPUT_AREAS][4], pending_count;
    int applied[AP_MAX_INPUT_AREAS][4], applied_count;
    int width, height;
    bool shaped;
    SDL_Window *window;
} input_shape;

void ap_input_begin(void) {
    input_shape.pending_count = 0;
}
void ap_input_add(double x, double y, double w, double h) {
    if (input_shape.pending_count >= AP_MAX_INPUT_AREAS) {
        fail("at most %d input areas", AP_MAX_INPUT_AREAS);
        return;
    }
    int *r = input_shape.pending[input_shape.pending_count++];
    r[0] = (int)floor(x), r[1] = (int)floor(y);
    r[2] = (int)ceil(x + w) - r[0], r[3] = (int)ceil(y + h) - r[1];
}
/* False when the system cannot shape the window (then every part takes the mouse). */
bool ap_input_apply(void) {
    if (!ready())
        return false;
    if (!(SDL_GetWindowFlags(A.window) & SDL_WINDOW_TRANSPARENT)) {
        fail("input areas need a see-through window: open it with SEE_THROUGH");
        return false;
    }
    if (input_shape.shaped && input_shape.window == A.window &&
        input_shape.width == A.width && input_shape.height == A.height &&
        input_shape.applied_count == input_shape.pending_count &&
        memcmp(input_shape.applied, input_shape.pending,
               sizeof(int) * 4 * (size_t)input_shape.pending_count) == 0)
        return true;
    SDL_Surface *shape = SDL_CreateSurface(A.width, A.height, SDL_PIXELFORMAT_ARGB8888);
    if (!shape)
        return false;
    SDL_FillSurfaceRect(shape, NULL, 0);
    for (int i = 0; i < input_shape.pending_count; i++) {
        int *r = input_shape.pending[i];
        SDL_Rect area = {r[0], r[1], r[2], r[3]};
        SDL_FillSurfaceRect(shape, &area, 0xffffffffu);
    }
    bool ok = SDL_SetWindowShape(A.window, shape);
    SDL_DestroySurface(shape);
    memcpy(input_shape.applied, input_shape.pending,
           sizeof(int) * 4 * (size_t)input_shape.pending_count);
    input_shape.applied_count = input_shape.pending_count;
    input_shape.width = A.width, input_shape.height = A.height;
    input_shape.window = A.window;
    input_shape.shaped = ok;
    return ok;
}
void ap_input_everywhere(void) {
    if (ready() && input_shape.shaped && input_shape.window == A.window)
        SDL_SetWindowShape(A.window, NULL);
    input_shape.shaped = false;
}
bool ap_see_through(void) {
    return A.open && (SDL_GetWindowFlags(A.window) & SDL_WINDOW_TRANSPARENT) != 0;
}

/* The part of the main display that windows may use (without docks and panels), field 0 to
   3: x, y, width, height. Works before a window is open. */
double ap_desktop_area(long field) {
    if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_Init(SDL_INIT_VIDEO)) {
        fail("cannot start the video system: %s", SDL_GetError());
        return 0;
    }
    SDL_Rect area = {0, 0, 0, 0};
    SDL_DisplayID display = A.open ? SDL_GetDisplayForWindow(A.window) : SDL_GetPrimaryDisplay();
    if (!SDL_GetDisplayUsableBounds(display, &area))
        SDL_GetDisplayBounds(display, &area);
    return field == 0 ? area.x : field == 1 ? area.y : field == 2 ? area.w : area.h;
}
void ap_move_window(long x, long y) {
    if (ready())
        SDL_SetWindowPosition(A.window, (int)x, (int)y);
}
double ap_window_position(long field) {
    int x = 0, y = 0;
    if (A.open)
        SDL_GetWindowPosition(A.window, &x, &y);
    return field == 0 ? x : y;
}
void ap_keep_on_top(bool on) {
    if (ready())
        SDL_SetWindowAlwaysOnTop(A.window, on);
}

/* Captures the mouse for camera control: the cursor is hidden and motion is unbounded. */
void ap_capture_mouse(bool on) {
    if (ready())
        SDL_SetWindowRelativeMouseMode(A.window, on);
}

/* When a file last changed, in seconds (an arbitrary epoch), or -1 when it cannot be read:
   for reloading frame data and other assets while the game runs. */
double ap_file_time(const char *path) {
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE)
        return -1;
    return (double)info.modify_time / 1e9;
}

/* --- Ticks -------------------------------------------------------------------------------- */
/* During a fixed-step tick (aperture.tick), "pressed" and "released" compare with the input of
   the previous tick instead of the previous frame: a press lands on exactly one tick, however
   many ticks a frame runs (none, when frames are faster than ticks; several, when slower). */
static struct {
    bool ticking;
    bool keys[AP_KEYS], frame_keys[AP_KEYS];
    bool pad[AP_MAX_GAMEPADS][SDL_GAMEPAD_BUTTON_COUNT];
    bool frame_pad[AP_MAX_GAMEPADS][SDL_GAMEPAD_BUTTON_COUNT];
    unsigned buttons, frame_buttons;
} T;
void ap_tick_begin(void) {
    if (T.ticking)
        return;
    memcpy(T.frame_keys, A.previous_keys, sizeof T.frame_keys);
    memcpy(A.previous_keys, T.keys, sizeof T.keys);
    memcpy(T.frame_pad, A.previous_pad_buttons, sizeof T.frame_pad);
    memcpy(A.previous_pad_buttons, T.pad, sizeof T.pad);
    T.frame_buttons = A.previous_buttons;
    A.previous_buttons = T.buttons;
    T.ticking = true;
}
void ap_tick_end(void) {
    if (!T.ticking)
        return;
    memcpy(T.keys, A.keys, sizeof T.keys);
    memcpy(A.previous_keys, T.frame_keys, sizeof T.frame_keys);
    memcpy(T.pad, A.pad_buttons, sizeof T.pad);
    memcpy(A.previous_pad_buttons, T.frame_pad, sizeof T.frame_pad);
    T.buttons = A.buttons;
    A.previous_buttons = T.frame_buttons;
    A.clicks = A.unclicks = 0;
    T.ticking = false;
}

/* --- Input --------------------------------------------------------------------------------- */
bool ap_key_down(long key) {
    return key >= 0 && key < AP_KEYS && A.keys[key];
}
bool ap_key_pressed(long key) {
    return key >= 0 && key < AP_KEYS && A.keys[key] && !A.previous_keys[key];
}
bool ap_key_released(long key) {
    return key >= 0 && key < AP_KEYS && !A.keys[key] && A.previous_keys[key];
}
/* The scancode of a key by name ("A", "Space", "Left"), or 0. */
long ap_key_code(const char *name) {
    return SDL_GetScancodeFromName(name);
}
const char *ap_key_name(long key) {
    return key > 0 && key < AP_KEYS ? SDL_GetScancodeName((SDL_Scancode)key) : "";
}
/* Any key that went down this frame, or 0. */
long ap_key_any(void) {
    for (int i = 1; i < AP_KEYS; i++)
        if (A.keys[i] && !A.previous_keys[i])
            return i;
    return 0;
}
const char *ap_text_input(void) {
    return A.text;
}
double ap_mouse_x(void) {
    return A.mouse_x;
}
double ap_mouse_y(void) {
    return A.mouse_y;
}
double ap_mouse_dx(void) {
    return A.mouse_dx;
}
double ap_mouse_dy(void) {
    return A.mouse_dy;
}
double ap_wheel_x(void) {
    return A.wheel_x;
}
double ap_wheel_y(void) {
    return A.wheel_y;
}
/* Buttons: 1 left, 2 middle, 3 right. */
bool ap_mouse_down(long button) {
    return button > 0 && button < 32 && (A.buttons >> button & 1);
}
bool ap_mouse_pressed(long button) {
    return button > 0 && button < 32 &&
           (((A.buttons >> button & 1) && !(A.previous_buttons >> button & 1)) ||
            (A.clicks >> button & 1));
}
bool ap_mouse_released(long button) {
    return button > 0 && button < 32 &&
           ((!(A.buttons >> button & 1) && (A.previous_buttons >> button & 1)) ||
            (A.unclicks >> button & 1));
}
bool ap_gamepad_connected(long pad) {
    return pad >= 0 && pad < AP_MAX_GAMEPADS && A.gamepads[pad] != NULL;
}
const char *ap_gamepad_name(long pad) {
    const char *name = ap_gamepad_connected(pad) ? SDL_GetGamepadName(A.gamepads[pad]) : NULL;
    return name ? name : "";
}
/* Axes: 0 left x, 1 left y, 2 right x, 3 right y, 4 left trigger, 5 right trigger; -1 to 1. */
double ap_gamepad_axis(long pad, long axis) {
    if (!ap_gamepad_connected(pad) || axis < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT)
        return 0;
    double value = SDL_GetGamepadAxis(A.gamepads[pad], (SDL_GamepadAxis)axis) / 32767.0;
    if (value < -1)
        value = -1;
    return fabs(value) < 0.08 ? 0 : value; /* a small dead zone */
}
bool ap_gamepad_down(long pad, long button) {
    return pad >= 0 && pad < AP_MAX_GAMEPADS && button >= 0 &&
           button < SDL_GAMEPAD_BUTTON_COUNT && A.pad_buttons[pad][button];
}
bool ap_gamepad_pressed(long pad, long button) {
    return ap_gamepad_down(pad, button) && !A.previous_pad_buttons[pad][button];
}
void ap_gamepad_rumble(long pad, double low, double high, double seconds) {
    if (ap_gamepad_connected(pad))
        SDL_RumbleGamepad(A.gamepads[pad], (Uint16)(fmin(fmax(low, 0), 1) * 65535),
                          (Uint16)(fmin(fmax(high, 0), 1) * 65535), (Uint32)(seconds * 1000));
}
/* Synthetic input, for tests and replays: seen by the next frame like real input. */
void ap_inject_key(long key, bool down) {
    if (!ready() || key <= 0 || key >= AP_KEYS)
        return;
    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.scancode = (SDL_Scancode)key;
    e.key.down = down;
    SDL_PushEvent(&e);
}
void ap_inject_mouse(double x, double y, long button, bool down) {
    if (!ready())
        return;
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = (float)x;
    e.motion.y = (float)y;
    SDL_PushEvent(&e);
    if (button > 0 && button < 32) {
        SDL_zero(e);
        e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.button = (Uint8)button;
        e.button.down = down;
        e.button.x = (float)x;
        e.button.y = (float)y;
        SDL_PushEvent(&e);
    }
}

/* --- 2D drawing ---------------------------------------------------------------------------- */
void ap_clear(long r, long g, long b, long a) {
    if (!ready())
        return;
    flush();
    A.batch_count = 0;
    glDepthMask_(GL_TRUE);
    A.clear_color[0] = channel(r) / 255.0f, A.clear_color[1] = channel(g) / 255.0f;
    A.clear_color[2] = channel(b) / 255.0f, A.clear_color[3] = channel(a) / 255.0f;
    glClearColor_(A.clear_color[0], A.clear_color[1], A.clear_color[2], A.clear_color[3]);
    glClear_(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}
/* Blend modes: 0 alpha, 1 additive, 2 multiply, 3 premultiplied alpha. */
void ap_blend(long mode) {
    if (!ready() || mode == A.blend)
        return;
    flush();
    if (A.in3d)
        flush3();
    A.blend = (int)mode;
    use_blend(A.blend);
}
/* Limits drawing to a rectangle of the current target; a zero size removes the limit. */
void ap_scissor(double x, double y, double w, double h) {
    if (!ready())
        return;
    flush();
    if (w <= 0 || h <= 0) {
        glDisable_(GL_SCISSOR_TEST);
        return;
    }
    float sx = A.view_w / A.logical_w, sy = A.view_h / A.logical_h;
    /* A canvas is stored bottom up like the screen, so both flip the same way. */
    glEnable_(GL_SCISSOR_TEST);
    glScissor_(A.view_x + (int)(x * sx), A.view_y + A.view_h - (int)((y + h) * sy), (int)(w * sx),
               (int)(h * sy));
}
void ap_push(void) {
    if (A.transform_depth + 1 >= AP_STACK_DEPTH) {
        fail("too many nested transforms (%d)", AP_STACK_DEPTH);
        return;
    }
    memcpy(A.transform[A.transform_depth + 1], A.transform[A.transform_depth],
           sizeof A.transform[0]);
    A.transform_depth++;
}
void ap_pop(void) {
    if (A.transform_depth > 0)
        A.transform_depth--;
}
static void transform_apply(float a, float b, float c, float d, float e, float f) {
    float *t = A.transform[A.transform_depth], r[6];
    r[0] = t[0] * a + t[2] * b;
    r[1] = t[1] * a + t[3] * b;
    r[2] = t[0] * c + t[2] * d;
    r[3] = t[1] * c + t[3] * d;
    r[4] = t[0] * e + t[2] * f + t[4];
    r[5] = t[1] * e + t[3] * f + t[5];
    memcpy(t, r, sizeof r);
}
void ap_translate(double x, double y) {
    transform_apply(1, 0, 0, 1, (float)x, (float)y);
}
void ap_rotate(double degrees) {
    float angle = (float)(degrees * M_PI / 180.0), c = cosf(angle), s = sinf(angle);
    transform_apply(c, s, -s, c, 0, 0);
}
void ap_scale(double x, double y) {
    transform_apply((float)x, 0, 0, (float)y, 0, 0);
}
/* A 2D camera: the world point (target_x, target_y) appears at (offset_x, offset_y). */
void ap_camera(double target_x, double target_y, double offset_x, double offset_y,
               double rotation, double zoom) {
    ap_push();
    ap_translate(offset_x, offset_y);
    ap_rotate(rotation);
    ap_scale(zoom, zoom);
    ap_translate(-target_x, -target_y);
}
/* The point under screen position (x, y) in the current transform's coordinates. */
void ap_untransform(double x, double y) {
    const float *t = A.transform[A.transform_depth];
    float determinant = t[0] * t[3] - t[1] * t[2];
    if (fabsf(determinant) < 1e-12f) {
        A.result[0] = (float)x;
        A.result[1] = (float)y;
        return;
    }
    float px = (float)x - t[4], py = (float)y - t[5];
    A.result[0] = (t[3] * px - t[2] * py) / determinant;
    A.result[1] = (-t[1] * px + t[0] * py) / determinant;
}
double ap_result(long index) {
    return index >= 0 && index < 16 ? A.result[index] : 0;
}
#define AP_COLOR(name) unsigned char name[4] = {channel(r), channel(g), channel(b), channel(a)}
void ap_rect(double x, double y, double w, double h, long r, long g, long b, long a) {
    if (!ready())
        return;
    AP_COLOR(color);
    float xy[8] = {(float)x,       (float)y,       (float)(x + w), (float)y,
                   (float)(x + w), (float)(y + h), (float)x,       (float)(y + h)};
    quad(white(), xy, unit_uv, color);
}
/* A rectangle with a different color at each corner (top left, top right, bottom right,
   bottom left), each packed as 0xRRGGBBAA. */
void ap_rect_gradient(double x, double y, double w, double h, long top_left, long top_right,
                      long bottom_right, long bottom_left) {
    if (!ready())
        return;
    long packed[4] = {top_left, top_right, bottom_right, bottom_left};
    float xy[8] = {(float)x,       (float)y,       (float)(x + w), (float)y,
                   (float)(x + w), (float)(y + h), (float)x,       (float)(y + h)};
    Vertex2 *v = reserve(white(), 6);
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; i++) {
        int k = order[i];
        unsigned char color[4] = {(unsigned char)(packed[k] >> 24), (unsigned char)(packed[k] >> 16),
                                  (unsigned char)(packed[k] >> 8), (unsigned char)packed[k]};
        put(v + i, xy[k * 2], xy[k * 2 + 1], 0, 0, color);
    }
}
void ap_line(double x1, double y1, double x2, double y2, double thickness, long r, long g, long b,
             long a) {
    if (!ready())
        return;
    AP_COLOR(color);
    float dx = (float)(x2 - x1), dy = (float)(y2 - y1), length = sqrtf(dx * dx + dy * dy);
    if (length < 1e-6f)
        return;
    float nx = -dy / length * (float)thickness / 2, ny = dx / length * (float)thickness / 2;
    float xy[8] = {(float)x1 + nx, (float)y1 + ny, (float)x2 + nx, (float)y2 + ny,
                   (float)x2 - nx, (float)y2 - ny, (float)x1 - nx, (float)y1 - ny};
    quad(white(), xy, unit_uv, color);
}
void ap_rect_lines(double x, double y, double w, double h, double thickness, long r, long g,
                   long b, long a) {
    double t = thickness;
    ap_rect(x, y, w, t, r, g, b, a);
    ap_rect(x, y + h - t, w, t, r, g, b, a);
    ap_rect(x, y + t, t, h - 2 * t, r, g, b, a);
    ap_rect(x + w - t, y + t, t, h - 2 * t, r, g, b, a);
}
void ap_triangle(double x1, double y1, double x2, double y2, double x3, double y3, long r, long g,
                 long b, long a) {
    if (!ready())
        return;
    AP_COLOR(color);
    Vertex2 *v = reserve(white(), 3);
    put(v, (float)x1, (float)y1, 0, 0, color);
    put(v + 1, (float)x2, (float)y2, 0, 0, color);
    put(v + 2, (float)x3, (float)y3, 0, 0, color);
}
static int segments_for(double radius) {
    /* Enough segments that the edge looks round at the current scale. */
    const float *t = A.transform[A.transform_depth];
    float scale = sqrtf(fabsf(t[0] * t[3] - t[1] * t[2]));
    float pixels = (float)fabs(radius) * scale * (A.view_w / A.logical_w);
    int n = (int)(sqrtf(pixels) * 4.5f);
    return n < 12 ? 12 : n > 128 ? 128 : n;
}
/* A filled ellipse sector between two angles (degrees, clockwise from the +x axis). */
void ap_sector(double x, double y, double rx, double ry, double from, double to, long r, long g,
               long b, long a) {
    if (!ready())
        return;
    AP_COLOR(color);
    int n = segments_for(fmax(rx, ry));
    n = (int)ceil(n * fmin(fabs(to - from) / 360.0, 1.0));
    if (n < 2)
        n = 2;
    Vertex2 *v = reserve(white(), n * 3);
    double start = from * M_PI / 180.0, step = (to - from) * M_PI / 180.0 / n;
    for (int i = 0; i < n; i++) {
        double p = start + step * i, q = start + step * (i + 1);
        put(v++, (float)x, (float)y, 0, 0, color);
        put(v++, (float)(x + cos(p) * rx), (float)(y + sin(p) * ry), 0, 0, color);
        put(v++, (float)(x + cos(q) * rx), (float)(y + sin(q) * ry), 0, 0, color);
    }
}
void ap_circle(double x, double y, double radius, long r, long g, long b, long a) {
    ap_sector(x, y, radius, radius, 0, 360, r, g, b, a);
}
void ap_ellipse(double x, double y, double rx, double ry, long r, long g, long b, long a) {
    ap_sector(x, y, rx, ry, 0, 360, r, g, b, a);
}
/* A ring: the outline of an ellipse sector, `thickness` wide, centered on the radius. */
void ap_ring(double x, double y, double rx, double ry, double from, double to, double thickness,
             long r, long g, long b, long a) {
    if (!ready())
        return;
    AP_COLOR(color);
    int n = segments_for(fmax(rx, ry));
    n = (int)ceil(n * fmin(fabs(to - from) / 360.0, 1.0));
    if (n < 2)
        n = 2;
    double start = from * M_PI / 180.0, step = (to - from) * M_PI / 180.0 / n, half = thickness / 2;
    for (int i = 0; i < n; i++) {
        double p = start + step * i, q = start + step * (i + 1);
        float xy[8] = {(float)(x + cos(p) * (rx + half)), (float)(y + sin(p) * (ry + half)),
                       (float)(x + cos(q) * (rx + half)), (float)(y + sin(q) * (ry + half)),
                       (float)(x + cos(q) * (rx - half)), (float)(y + sin(q) * (ry - half)),
                       (float)(x + cos(p) * (rx - half)), (float)(y + sin(p) * (ry - half))};
        quad(white(), xy, unit_uv, color);
    }
}
void ap_circle_lines(double x, double y, double radius, double thickness, long r, long g, long b,
                     long a) {
    ap_ring(x, y, radius, radius, 0, 360, thickness, r, g, b, a);
}
/* Polygons: add points, then fill (convex) or stroke them. */
void ap_polygon_begin(void) {
    A.polygon_count = 0;
}
void ap_polygon_point(double x, double y) {
    if (A.polygon_count < 256) {
        A.polygon[A.polygon_count][0] = (float)x;
        A.polygon[A.polygon_count][1] = (float)y;
        A.polygon_count++;
    }
}
void ap_polygon_fill(long r, long g, long b, long a) {
    if (!ready() || A.polygon_count < 3)
        return;
    AP_COLOR(color);
    Vertex2 *v = reserve(white(), (A.polygon_count - 2) * 3);
    for (int i = 1; i + 1 < A.polygon_count; i++) {
        put(v++, A.polygon[0][0], A.polygon[0][1], 0, 0, color);
        put(v++, A.polygon[i][0], A.polygon[i][1], 0, 0, color);
        put(v++, A.polygon[i + 1][0], A.polygon[i + 1][1], 0, 0, color);
    }
}
void ap_polygon_stroke(double thickness, bool closed, long r, long g, long b, long a) {
    int n = A.polygon_count;
    for (int i = 0; i + 1 < n; i++)
        ap_line(A.polygon[i][0], A.polygon[i][1], A.polygon[i + 1][0], A.polygon[i + 1][1],
                thickness, r, g, b, a);
    if (closed && n > 2)
        ap_line(A.polygon[n - 1][0], A.polygon[n - 1][1], A.polygon[0][0], A.polygon[0][1],
                thickness, r, g, b, a);
}

/* --- Textures and images ------------------------------------------------------------------- */
static int texture_from_surface(SDL_Surface *loaded, bool smooth) {
    SDL_Surface *rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (!rgba) {
        fail("cannot convert the image: %s", SDL_GetError());
        return 0;
    }
    unsigned char *tight = malloc((size_t)rgba->w * rgba->h * 4);
    for (int y = 0; y < rgba->h; y++)
        memcpy(tight + (size_t)y * rgba->w * 4, (unsigned char *)rgba->pixels + (size_t)y * rgba->pitch,
               (size_t)rgba->w * 4);
    int id = texture_create(tight, rgba->w, rgba->h, smooth);
    free(tight);
    SDL_DestroySurface(rgba);
    return id;
}
static SDL_Surface *load_surface(const char *path) {
    size_t length = strlen(path);
    bool png = length > 4 && SDL_strcasecmp(path + length - 4, ".png") == 0;
#if SDL_VERSION_ATLEAST(3, 4, 0)
    SDL_Surface *surface = png ? SDL_LoadPNG(path) : SDL_LoadBMP(path);
    if (!surface)
        fail("cannot load image '%s': %s", path, SDL_GetError());
#else
    SDL_Surface *surface = png ? NULL : SDL_LoadBMP(path);
    if (!surface)
        fail(png ? "cannot load '%s': PNG images need SDL 3.4 or newer (this is an older SDL); "
                   "use a BMP image"
                 : "cannot load image '%s': %s",
             path, SDL_GetError());
#endif
    return surface;
}
/* Loads a PNG or BMP image. `smooth` filters it when scaled; pixel art wants false. */
/* Loads a PNG, JPEG, BMP, or TGA image. */
long ap_texture_load(const char *path, bool smooth) {
    if (!ready())
        return 0;
    int width, height, channels;
    unsigned char *pixels = stbi_load(path, &width, &height, &channels, 4);
    if (pixels) {
        int id = width <= 16384 && height <= 16384 ? texture_create(pixels, width, height, smooth)
                                                   : 0;
        stbi_image_free(pixels);
        if (!id)
            fail("image '%s' is larger than 16384 pixels", path);
        return id;
    }
    SDL_Surface *surface = load_surface(path);
    return surface ? texture_from_surface(surface, smooth) : 0;
}
/* A texture from width * height RGBA bytes at `pixels` (the address of a buffer). */
long ap_texture_from_memory(const unsigned char *pixels, long width, long height, bool smooth) {
    if (!ready())
        return 0;
    if (!pixels || width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        fail("invalid texture data");
        return 0;
    }
    return texture_create(pixels, (int)width, (int)height, smooth);
}
long ap_texture_width(long id) {
    Texture *t = texture_of(id);
    return t ? t->width : 0;
}
long ap_texture_height(long id) {
    Texture *t = texture_of(id);
    return t ? t->height : 0;
}
void ap_texture_smooth(long id, bool smooth) {
    Texture *t = texture_of(id);
    if (!t)
        return;
    flush();
    glBindTexture_(GL_TEXTURE_2D, t->id);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    A.batch_texture = 0;
}
void ap_texture_repeat(long id, bool repeat) {
    Texture *t = texture_of(id);
    if (!t)
        return;
    flush();
    glBindTexture_(GL_TEXTURE_2D, t->id);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    A.batch_texture = 0;
}
void ap_texture_free(long id) {
    Texture *t = texture_of(id);
    if (!t || id == A.white)
        return;
    flush();
    if (A.in3d)
        flush3();
    glDeleteTextures_(1, &t->id);
    memset(t, 0, sizeof *t);
    A.batch_texture = 0;
}
/* Draws the source rectangle of a texture into a destination rectangle, rotated by
   `rotation` degrees around the point (origin_x, origin_y) inside the destination. A negative
   source width or height mirrors the image. */
void ap_texture_draw(long id, double sx, double sy, double sw, double sh, double dx, double dy,
                     double dw, double dh, double origin_x, double origin_y, double rotation,
                     long r, long g, long b, long a) {
    if (!ready())
        return;
    Texture *t = texture_of(id);
    if (!t) {
        fail("drawing a texture that is not loaded (or was freed)");
        return;
    }
    AP_COLOR(color);
    float u0 = (float)(sx / t->width), v0 = (float)(sy / t->height);
    float u1 = (float)((sx + sw) / t->width), v1 = (float)((sy + sh) / t->height);
    if (t->flipped) {
        v0 = 1 - v0;
        v1 = 1 - v1;
    }
    float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
    float corners[8] = {(float)-origin_x,       (float)-origin_y,       (float)(dw - origin_x),
                        (float)-origin_y,       (float)(dw - origin_x), (float)(dh - origin_y),
                        (float)-origin_x,       (float)(dh - origin_y)};
    float angle = (float)(rotation * M_PI / 180.0), c = cosf(angle), s = sinf(angle), xy[8];
    for (int i = 0; i < 4; i++) {
        float px = corners[i * 2], py = corners[i * 2 + 1];
        xy[i * 2] = (float)dx + px * c - py * s;
        xy[i * 2 + 1] = (float)dy + px * s + py * c;
    }
    quad(t->id, xy, uv, color);
}
/* Pixel buffers: build an image in memory, then make a texture of it. */
void ap_pixels_begin(long width, long height) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192) {
        fail("pixel buffer size must be between 1 and 8192");
        return;
    }
    free(A.pixels);
    A.pixels = calloc((size_t)width * height, 4);
    A.pixels_w = (int)width;
    A.pixels_h = (int)height;
}
void ap_pixels_set(long x, long y, long r, long g, long b, long a) {
    if (!A.pixels || x < 0 || y < 0 || x >= A.pixels_w || y >= A.pixels_h)
        return;
    unsigned char *p = A.pixels + ((size_t)y * A.pixels_w + x) * 4;
    p[0] = channel(r), p[1] = channel(g), p[2] = channel(b), p[3] = channel(a);
}
void ap_pixels_fill(long x, long y, long w, long h, long r, long g, long b, long a) {
    for (long row = y; row < y + h; row++)
        for (long column = x; column < x + w; column++)
            ap_pixels_set(column, row, r, g, b, a);
}
long ap_pixels_texture(bool smooth) {
    if (!ready())
        return 0;
    if (!A.pixels) {
        fail("no pixel buffer; call pixels_begin first");
        return 0;
    }
    return texture_create(A.pixels, A.pixels_w, A.pixels_h, smooth);
}
/* Replaces the pixels of an existing texture of the same size with the pixel buffer. */
void ap_pixels_update(long id) {
    Texture *t = texture_of(id);
    if (!t || !A.pixels || t->width != A.pixels_w || t->height != A.pixels_h) {
        fail("the pixel buffer and the texture must have the same size");
        return;
    }
    flush();
    glBindTexture_(GL_TEXTURE_2D, t->id);
    glPixelStorei_(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D_(GL_TEXTURE_2D, 0, 0, 0, t->width, t->height, GL_RGBA, GL_UNSIGNED_BYTE,
                     A.pixels);
    A.batch_texture = 0;
}

/* --- Reading the screen -------------------------------------------------------------------- */
/* The color drawn at a position of the current target, packed as 0xRRGGBBAA. */
long ap_read_pixel(double x, double y) {
    if (!ready())
        return 0;
    flush();
    if (A.in3d)
        flush3();
    int px = A.view_x + (int)(x * A.view_w / A.logical_w);
    int py = A.view_y + A.view_h - 1 - (int)(y * A.view_h / A.logical_h);
    unsigned char p[4] = {0, 0, 0, 0};
    glReadPixels_(px, py, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
    return (long)p[0] << 24 | (long)p[1] << 16 | (long)p[2] << 8 | p[3];
}
/* Saves the current target as a PNG (or a BMP, by extension). */
void ap_screenshot(const char *path) {
    if (!ready())
        return;
    flush();
    if (A.in3d)
        flush3();
    int w = A.view_w, h = A.view_h;
    unsigned char *pixels = malloc((size_t)w * h * 4), *row = malloc((size_t)w * 4);
    glPixelStorei_(GL_PACK_ALIGNMENT, 1);
    glReadPixels_(A.view_x, A.view_y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    for (int y = 0; y < h / 2; y++) { /* OpenGL rows run bottom up */
        unsigned char *top = pixels + (size_t)y * w * 4, *bottom = pixels + (size_t)(h - 1 - y) * w * 4;
        memcpy(row, top, (size_t)w * 4);
        memcpy(top, bottom, (size_t)w * 4);
        memcpy(bottom, row, (size_t)w * 4);
    }
    for (size_t i = 3; i < (size_t)w * h * 4; i += 4)
        pixels[i] = 255; /* the window's alpha is not part of the picture */
    SDL_Surface *surface = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels, w * 4);
    size_t length = strlen(path);
    bool bmp = length > 4 && SDL_strcasecmp(path + length - 4, ".bmp") == 0;
    bool saved = false;
    if (surface) {
#if SDL_VERSION_ATLEAST(3, 4, 0)
        saved = bmp ? SDL_SaveBMP(surface, path) : SDL_SavePNG(surface, path);
#else
        saved = SDL_SaveBMP(surface, path);
        (void)bmp;
#endif
    }
    if (!saved)
        fail("cannot save '%s': %s", path, SDL_GetError());
    SDL_DestroySurface(surface);
    free(pixels);
    free(row);
}

/* --- Canvases (render targets) ------------------------------------------------------------- */
long ap_canvas_create(long width, long height, bool smooth) {
    if (!ready())
        return 0;
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        fail("canvas size must be between 1 and 16384");
        return 0;
    }
    int slot = 0;
    for (int i = 1; i < AP_MAX_CANVASES && !slot; i++)
        if (!A.canvases[i].used)
            slot = i;
    if (!slot) {
        fail("too many canvases (%d)", AP_MAX_CANVASES - 1);
        return 0;
    }
    flush();
    Canvas *c = &A.canvases[slot];
    c->texture = texture_create(NULL, (int)width, (int)height, smooth);
    if (!c->texture)
        return 0;
    A.textures[c->texture].flipped = true;
    c->width = (int)width;
    c->height = (int)height;
    glGenFramebuffers_(1, &c->framebuffer);
    glBindFramebuffer_(GL_FRAMEBUFFER, c->framebuffer);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                            A.textures[c->texture].id, 0);
    glGenRenderbuffers_(1, &c->depth);
    glBindRenderbuffer_(GL_RENDERBUFFER, c->depth);
    glRenderbufferStorage_(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, (int)width, (int)height);
    glFramebufferRenderbuffer_(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, c->depth);
    bool complete = glCheckFramebufferStatus_(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    c->used = true;
    set_target();
    if (!complete)
        fail("the graphics driver rejected a %ldx%ld canvas", width, height);
    return slot;
}
long ap_canvas_texture(long id) {
    return id > 0 && id < AP_MAX_CANVASES && A.canvases[id].used ? A.canvases[id].texture : 0;
}
/* Draw to a canvas (0 draws to the window again). */
void ap_canvas_target(long id) {
    if (!ready())
        return;
    if (id != 0 && (id < 0 || id >= AP_MAX_CANVASES || !A.canvases[id].used)) {
        fail("drawing to a canvas that does not exist (or was freed)");
        return;
    }
    if (A.in3d)
        flush3();
    flush();
    A.canvas = (int)id;
    set_target();
}
void ap_canvas_free(long id) {
    if (id <= 0 || id >= AP_MAX_CANVASES || !A.canvases[id].used)
        return;
    if (A.canvas == id)
        ap_canvas_target(0);
    Canvas *c = &A.canvases[id];
    glDeleteFramebuffers_(1, &c->framebuffer);
    glDeleteRenderbuffers_(1, &c->depth);
    ap_texture_free(c->texture);
    memset(c, 0, sizeof *c);
}

/* --- Shaders for 2D drawing ---------------------------------------------------------------- */
/* `source` defines `vec4 effect(vec4 color, sampler2D image, vec2 uv)` in GLSL; u_time and
   u_resolution are available, and uniforms it declares are set with ap_shader_set. */
long ap_shader_create(const char *source) {
    if (!ready())
        return 0;
    int slot = 0;
    for (int i = 1; i < AP_MAX_SHADERS && !slot; i++)
        if (!A.shaders[i].used)
            slot = i;
    if (!slot) {
        fail("too many shaders (%d)", AP_MAX_SHADERS - 1);
        return 0;
    }
    char log[1024] = "";
    const char *vertex[] = {vertex2_source};
    const char *fragment[] = {fragment2_header, source, "\n", fragment2_main};
    GLuint built = program(vertex, 1, fragment, 4, log, sizeof log);
    if (!built) {
        fail("shader error: %s", log);
        return 0;
    }
    A.shaders[slot].used = true;
    A.shaders[slot].program = built;
    return slot;
}
/* Draw with a shader (0 returns to plain drawing). */
void ap_shader_use(long id) {
    if (!ready() || id == A.shader)
        return;
    if (id != 0 && (id < 0 || id >= AP_MAX_SHADERS || !A.shaders[id].used)) {
        fail("using a shader that does not exist (or was freed)");
        return;
    }
    flush();
    A.shader = (int)id;
}
/* Sets a float, vec2, vec3, or vec4 uniform by its number of components. */
void ap_shader_set(long id, const char *name, long components, double x, double y, double z,
                   double w) {
    if (!ready() || id <= 0 || id >= AP_MAX_SHADERS || !A.shaders[id].used)
        return;
    flush();
    glUseProgram_(A.shaders[id].program);
    GLint location = glGetUniformLocation_(A.shaders[id].program, name);
    if (location < 0)
        return; /* unused uniforms are removed by the GLSL compiler */
    if (components <= 1)
        glUniform1f_(location, (float)x);
    else if (components == 2)
        glUniform2f_(location, (float)x, (float)y);
    else if (components == 3)
        glUniform3f_(location, (float)x, (float)y, (float)z);
    else
        glUniform4f_(location, (float)x, (float)y, (float)z, (float)w);
}
void ap_shader_free(long id) {
    if (id <= 0 || id >= AP_MAX_SHADERS || !A.shaders[id].used)
        return;
    if (A.shader == id)
        ap_shader_use(0);
    glDeleteProgram_(A.shaders[id].program);
    memset(&A.shaders[id], 0, sizeof A.shaders[id]);
}

/* --- Text ---------------------------------------------------------------------------------- */
/* The built-in font: every glyph in a 6x10 cell of a 96x60 atlas. Glyphs are 9 rows, but the
   font is 8 pixels tall (7 rows of letter and a gap) so descenders hang below the line. */
static void build_font(void) {
    enum { cell_w = 6, cell_h = 10, columns = 16, rows = 6, height = 8 };
    unsigned char *atlas = calloc(cell_w * columns * cell_h * rows, 4);
    Font *font = &A.fonts[0];
    memset(font, 0, sizeof *font);
    for (int index = 0; index < 95; index++) {
        int ox = index % columns * cell_w, oy = index / columns * cell_h;
        for (int y = 0; y < 9; y++)
            for (int x = 0; x < 5; x++)
                if (ap_font5x7[index][y] >> (4 - x) & 1) {
                    unsigned char *p = atlas + ((oy + y) * cell_w * columns + ox + x) * 4;
                    p[0] = p[1] = p[2] = p[3] = 255;
                }
        Glyph *glyph = &font->glyphs[32 + index];
        glyph->x = (float)ox, glyph->y = (float)oy;
        glyph->w = cell_w, glyph->h = 9;
        glyph->advance = cell_w;
        glyph->present = true;
    }
    font->texture = texture_create(atlas, cell_w * columns, cell_h * rows, false);
    font->pixel_size = height;
    font->line_height = height + 2;
    font->used = true;
    free(atlas);
}
static Font *font_of(long id) {
    return id >= 0 && id < AP_MAX_FONTS && A.fonts[id].used ? &A.fonts[id] : NULL;
}
/* A font over a texture atlas whose glyphs are `pixel_size` tall; add glyphs with
   ap_font_glyph. Font 0 is the built-in one. */
long ap_font_create(long texture, double pixel_size, double line_height) {
    if (!ready())
        return 0;
    if (!texture_of(texture) || pixel_size <= 0) {
        fail("a font needs a loaded texture and a positive size");
        return 0;
    }
    for (int i = 1; i < AP_MAX_FONTS; i++)
        if (!A.fonts[i].used) {
            memset(&A.fonts[i], 0, sizeof A.fonts[i]);
            A.fonts[i].used = true;
            A.fonts[i].texture = (int)texture;
            A.fonts[i].pixel_size = (float)pixel_size;
            A.fonts[i].line_height = (float)(line_height > 0 ? line_height : pixel_size * 1.2);
            return i;
        }
    fail("too many fonts (%d)", AP_MAX_FONTS - 1);
    return 0;
}
/* Where character `code` (0..255) lies in the atlas, and how it is placed and advanced. */
void ap_font_glyph(long id, long code, double x, double y, double w, double h, double xoff,
                   double yoff, double advance) {
    Font *font = font_of(id);
    if (!font || id == 0 || code < 0 || code > 255)
        return;
    Glyph *glyph = &font->glyphs[code];
    glyph->x = (float)x, glyph->y = (float)y, glyph->w = (float)w, glyph->h = (float)h;
    glyph->xoff = (float)xoff, glyph->yoff = (float)yoff, glyph->advance = (float)advance;
    glyph->present = true;
}
void ap_font_free(long id) {
    Font *font = font_of(id);
    if (font && id != 0)
        memset(font, 0, sizeof *font);
}
/* The next character of UTF-8 text; characters outside Latin-1 become '?'. */
static int next_code(const char **text) {
    const unsigned char *p = (const unsigned char *)*text;
    int code = *p++;
    if (code >= 0xF0 && p[0] && p[1] && p[2])
        code = '?', p += 3;
    else if (code >= 0xE0 && p[0] && p[1])
        code = '?', p += 2;
    else if (code >= 0xC0 && p[0]) {
        code = (code & 0x1F) << 6 | (p[0] & 0x3F);
        p += 1;
        if (code > 255)
            code = '?';
    }
    *text = (const char *)p;
    return code;
}
static const Glyph *glyph_of(const Font *font, int code) {
    if (code >= 0 && code < 256 && font->glyphs[code].present)
        return &font->glyphs[code];
    return font->glyphs['?'].present ? &font->glyphs['?'] : NULL;
}
/* Draws text with its top left corner at (x, y), `size` pixels tall; "\n" starts a line. */
void ap_text(long id, const char *text, double x, double y, double size, long r, long g, long b,
             long a) {
    if (!ready())
        return;
    Font *font = font_of(id);
    if (!font) {
        fail("drawing text with a font that is not loaded (or was freed)");
        return;
    }
    Texture *atlas = texture_of(font->texture);
    if (!atlas)
        return;
    AP_COLOR(color);
    float scale = (float)size / font->pixel_size, pen_x = (float)x, pen_y = (float)y;
    /* Glyph quads are snapped to device pixels, each with the same pixel size, so a pixel font
       at a fractional scale samples every copy of a letter the same way instead of splitting
       its texels differently wherever it lands. The pen itself is not rounded, so the text's
       width still matches ap_text_width. */
    float device_x = A.view_w / A.logical_w, device_y = A.view_h / A.logical_h;
    while (*text) {
        int code = next_code(&text);
        if (code == '\n') {
            pen_x = (float)x;
            pen_y += font->line_height * scale;
            continue;
        }
        const Glyph *glyph = glyph_of(font, code);
        if (!glyph)
            continue;
        if (glyph->w > 0 && glyph->h > 0 && code != ' ') {
            float left = roundf((pen_x + glyph->xoff * scale) * device_x) / device_x;
            float top = roundf((pen_y + glyph->yoff * scale) * device_y) / device_y;
            float right = left + fmaxf(1, roundf(glyph->w * scale * device_x)) / device_x;
            float bottom = top + fmaxf(1, roundf(glyph->h * scale * device_y)) / device_y;
            float xy[8] = {left, top, right, top, right, bottom, left, bottom};
            float u0 = glyph->x / atlas->width, v0 = glyph->y / atlas->height;
            float u1 = (glyph->x + glyph->w) / atlas->width;
            float v1 = (glyph->y + glyph->h) / atlas->height;
            float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
            quad(atlas->id, xy, uv, color);
        }
        pen_x += glyph->advance * scale;
    }
}
/* The width of the widest line of `text` at `size`. */
double ap_text_width(long id, const char *text, double size) {
    Font *font = font_of(id);
    if (!font)
        return 0;
    float scale = (float)size / font->pixel_size, width = 0, widest = 0;
    while (*text) {
        int code = next_code(&text);
        if (code == '\n') {
            width = 0;
            continue;
        }
        const Glyph *glyph = glyph_of(font, code);
        if (glyph)
            width += glyph->advance * scale;
        if (width > widest)
            widest = width;
    }
    return widest;
}
double ap_text_height(long id, const char *text, double size) {
    Font *font = font_of(id);
    if (!font)
        return 0;
    int lines = 1;
    for (; *text; text++)
        if (*text == '\n')
            lines++;
    float scale = (float)size / font->pixel_size;
    return (lines - 1) * font->line_height * scale + size;
}

/* --- 3D ------------------------------------------------------------------------------------ */
static bool post_active(void);
static void sky_upload(const GLint *location);
/* What one 3D draw call needs besides its vertices. */
typedef struct {
    const float *model; /* the model matrix; for instanced draws, what applies before each
                           instance's own matrix (the current 3D transform goes after it) */
    GLuint texture;     /* the texture of a draw without a material */
    const unsigned char *tint;
    bool lit, instanced, skinned;
    const Material *material; /* or NULL */
} Draw3;
static float to_srgb(float c) {
    return powf(c > 0 ? c : 0, 1 / 2.2f);
}
static GLuint map_texture(const Material *m, int map) {
    Texture *t = m && m->maps[map] > 0 && m->maps[map] < AP_MAX_TEXTURES &&
                         A.textures[m->maps[map]].used
                     ? &A.textures[m->maps[map]]
                     : NULL;
    return t ? t->id : 0;
}
static void upload3(const Draw3 *d) {
    Program3 *p = A.shadow_pass ? &A.depth3 : &A.lit3;
    const GLint *u = p->u;
    const Material *m = d->material;
    glUseProgram_(p->id);
    glUniformMatrix4fv_(u[U_model], 1, GL_FALSE, d->model);
    glUniformMatrix4fv_(u[U_stack], 1, GL_FALSE, A.model[A.model_depth]);
    glUniformMatrix4fv_(u[U_viewproj], 1, GL_FALSE, A.viewproj);
    /* Normals use the inverse transpose of the model's upper 3x3, so scaling keeps them right. */
    float inverse[16], normal[9];
    if (!m4_invert(inverse, d->model))
        m4_identity(inverse);
    for (int c = 0; c < 3; c++)
        for (int r = 0; r < 3; r++)
            normal[c * 3 + r] = inverse[r * 4 + c];
    glUniformMatrix3fv_(u[U_normal], 1, GL_FALSE, normal);
    glUniform1i_(u[U_instanced], d->instanced);
    glUniform1i_(u[U_skinned], d->skinned);
    float tint[4] = {d->tint[0] / 255.0f, d->tint[1] / 255.0f, d->tint[2] / 255.0f,
                     d->tint[3] / 255.0f};
    if (m) /* the material's linear color, back in the sRGB of the texture and the tint */
        for (int i = 0; i < 4; i++)
            tint[i] *= i < 3 ? to_srgb(m->color[i]) : m->color[3];
    glUniform4fv_(u[U_tint], 1, tint);
    glUniform1f_(u[U_alpha_cutoff], m ? m->alpha_cutoff : 0);
    glUniform1i_(u[U_texture], 0);
    glUniform1i_(u[U_normal_map], 1);
    glUniform1i_(u[U_metal_rough], 2);
    glUniform1i_(u[U_emissive_map], 3);
    glUniform1i_(u[U_occlusion_map], 4);
    glUniform1i_(u[U_shadow_map], 5);
    glUniform1i_(u[U_joints], 6);
    GLuint base = m ? map_texture(m, MAP_BASE) : d->texture;
    GLuint maps[5] = {base ? base : white(), map_texture(m, MAP_NORMAL),
                      map_texture(m, MAP_METAL_ROUGH), map_texture(m, MAP_EMISSIVE),
                      map_texture(m, MAP_OCCLUSION)};
    for (int i = 0; i < 5; i++) {
        glActiveTexture_(GL_TEXTURE0 + i);
        glBindTexture_(GL_TEXTURE_2D, maps[i] ? maps[i] : white());
    }
    glActiveTexture_(GL_TEXTURE6);
    glBindTexture_(GL_TEXTURE_2D, A.joint_texture);
    static const float still[3] = {0, 0, 0}, dry[4] = {0, 0, 0, 0};
    glUniform1f_(u[U_time], (float)A.time);
    glUniform3fv_(u[U_sway], 1, m ? m->sway : still);
    if (A.shadow_pass) {
        glActiveTexture_(GL_TEXTURE0);
        return;
    }
    bool shadowed = A.shadows && A.shadow_ready;
    glActiveTexture_(GL_TEXTURE5);
    glBindTexture_(GL_TEXTURE_2D, shadowed ? A.shadow_depth : 0);
    glActiveTexture_(GL_TEXTURE0);
    glUniform1i_(u[U_shadows], shadowed);
    if (shadowed) {
        glUniformMatrix4fv_(u[U_light_viewproj], 1, GL_FALSE, A.shadow_viewproj);
        glUniform1f_(u[U_shadow_offset], A.shadow_offset);
        glUniform1f_(u[U_shadow_strength], A.shadow_strength);
        glUniform2f_(u[U_shadow_texel], 1.0f / A.shadow_size, 1.0f / A.shadow_size);
    } else {
        float identity[16];
        m4_identity(identity);
        glUniformMatrix4fv_(u[U_light_viewproj], 1, GL_FALSE, identity);
        glUniform1f_(u[U_shadow_offset], 0);
    }
    glUniform1i_(u[U_lit], d->lit && A.lighting && !(m && m->unlit));
    glUniform1i_(u[U_pbr], m != NULL);
    glUniform1i_(u[U_hdr], post_active());
    glUniform1f_(u[U_mark], A.mark);
    glDisablei_(GL_BLEND, 1); /* the surface info is replaced, never blended */
    glUniform4fv_(u[U_water], 1, m ? m->water : dry);
    glUniform1f_(u[U_triplanar], m ? m->triplanar : 0.0f);
    glUniform1f_(u[U_shadow_soft], A.shadow_soft);
    glUniform1f_(u[U_sun_strength], A.sun_strength);
    sky_upload(p->sky);
    if (m) {
        glUniform1f_(u[U_metallic], m->metallic);
        glUniform1f_(u[U_roughness], m->roughness);
        glUniform3fv_(u[U_emissive], 1, m->emissive);
        glUniform1f_(u[U_normal_scale], m->normal_scale);
        glUniform1i_(u[U_has_normal_map], maps[1] != 0);
        glUniform1f_(u[U_occlusion_strength], maps[4] ? m->occlusion_strength : 0);
    } else
        glUniform1i_(u[U_has_normal_map], 0);
    glUniform3fv_(u[U_ambient], 1, A.ambient);
    float direction[3] = {A.sun_direction[0], A.sun_direction[1], A.sun_direction[2]};
    v3_normalize(direction);
    glUniform3fv_(u[U_sun_direction], 1, direction);
    glUniform3fv_(u[U_sun_color], 1, A.sun_color);
    float positions[AP_MAX_LIGHTS * 4], colors[AP_MAX_LIGHTS * 3];
    int count = 0;
    for (int i = 0; i < AP_MAX_LIGHTS; i++)
        if (A.light_on[i]) {
            memcpy(positions + count * 4, A.light_position[i], 4 * sizeof(float));
            memcpy(colors + count * 3, A.light_color[i], 3 * sizeof(float));
            count++;
        }
    glUniform1i_(u[U_light_count], count);
    if (count) {
        glUniform4fv_(u[U_light_position], count, positions);
        glUniform3fv_(u[U_light_color], count, colors);
    }
    glUniform3fv_(u[U_eye], 1, A.eye);
    glUniform1f_(u[U_shininess], A.shininess);
    glUniform1f_(u[U_specular], A.specular);
    glUniform3fv_(u[U_fog_color], 1, A.fog_color);
    glUniform2f_(u[U_fog_range], A.fog_start, A.fog_end);
}
/* Draws the lines and billboards collected since the last flush. */
static void flush3(void) {
    if (!A.batch3_count)
        return;
    static const unsigned char no_tint[4] = {255, 255, 255, 255};
    float identity[16];
    m4_identity(identity);
    Draw3 draw = {identity, A.batch3_texture ? A.batch3_texture : white(), no_tint, false, false,
                  false, NULL};
    upload3(&draw); /* batched vertices are already in world space */
    glColorMaski_(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); /* lines and sprites leave it */
    glBindVertexArray_(A.vao3);
    glBindBuffer_(GL_ARRAY_BUFFER, A.vbo3);
    glBufferData_(GL_ARRAY_BUFFER, AP_BATCH_VERTICES * sizeof(Vertex3), NULL, GL_STREAM_DRAW);
    glBufferSubData_(GL_ARRAY_BUFFER, 0, A.batch3_count * sizeof(Vertex3), A.batch3);
    glDrawArrays_(A.batch3_mode, 0, A.batch3_count);
    glColorMaski_(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    A.batch3_count = 0;
}
static Vertex3 *reserve3(GLenum mode, GLuint texture, int count) {
    if (A.batch3_mode != mode || A.batch3_texture != texture ||
        A.batch3_count + count > AP_BATCH_VERTICES) {
        flush3();
        A.batch3_mode = mode;
        A.batch3_texture = texture;
    }
    Vertex3 *out = A.batch3 + A.batch3_count;
    A.batch3_count += count;
    return out;
}
static void post_begin(void);
static void post_finish(void);
/* Enters 3D drawing with a camera. A positive `fov` (degrees, vertical) is a perspective
   view; zero or less is an orthographic view `-fov` units tall. Ends with ap_end3d. */
void ap_begin3d(double eye_x, double eye_y, double eye_z, double target_x, double target_y,
                double target_z, double up_x, double up_y, double up_z, double fov, double near,
                double far) {
    if (!ready())
        return;
    if (A.shadow_pass) {
        fail("begin_3d inside begin_shadows; call end_shadows first");
        return;
    }
    flush();
    float eye[3] = {(float)eye_x, (float)eye_y, (float)eye_z};
    float target[3] = {(float)target_x, (float)target_y, (float)target_z};
    float up[3] = {(float)up_x, (float)up_y, (float)up_z};
    float aspect = A.logical_w / A.logical_h;
    if (near <= 0)
        near = 0.05;
    if (far <= near)
        far = near + 1000;
    if (fov > 0)
        m4_perspective(A.proj3, (float)fov, aspect, (float)near, (float)far);
    else {
        float half = (float)(fov < 0 ? -fov : 10) / 2;
        m4_ortho(A.proj3, -half * aspect, half * aspect, -half, half, (float)near, (float)far);
    }
    m4_look_at(A.view, eye, target, up);
    m4_multiply(A.viewproj, A.proj3, A.view);
    memcpy(A.eye, eye, sizeof eye);
    A.in3d = true;
    A.model_depth = 0;
    m4_identity(A.model[0]);
    glEnable_(GL_DEPTH_TEST);
    glDepthFunc_(GL_LEQUAL);
    glDepthMask_(GL_TRUE);
    glEnable_(GL_CULL_FACE);
    glCullFace_(GL_BACK);
    A.culling = A.depth_writing = true;
    post_begin();
    glPolygonMode_(GL_FRONT_AND_BACK, A.wireframe ? GL_LINE : GL_FILL);
}
/* Leaves 3D drawing: with effects on, this is where they run and land on the target. */
static void end3d(void) {
    flush3();
    A.in3d = false;
    glDisable_(GL_DEPTH_TEST);
    glDisable_(GL_CULL_FACE);
    glPolygonMode_(GL_FRONT_AND_BACK, GL_FILL);
    post_finish();
}
void ap_end3d(void) {
    if (!A.open || !A.in3d || A.shadow_pass)
        return;
    end3d();
}
static bool in3d(void) {
    if (!ready())
        return false;
    if (!A.in3d)
        fail("3D drawing needs a camera; call begin_3d first");
    return A.in3d;
}
void ap_push3d(void) {
    if (A.model_depth + 1 >= AP_STACK_DEPTH) {
        fail("too many nested transforms (%d)", AP_STACK_DEPTH);
        return;
    }
    memcpy(A.model[A.model_depth + 1], A.model[A.model_depth], sizeof A.model[0]);
    A.model_depth++;
}
void ap_pop3d(void) {
    if (A.model_depth > 0)
        A.model_depth--;
}
void ap_translate3d(double x, double y, double z) {
    m4_translate(A.model[A.model_depth], (float)x, (float)y, (float)z);
}
void ap_rotate3d(double degrees, double x, double y, double z) {
    m4_rotate(A.model[A.model_depth], (float)degrees, (float)x, (float)y, (float)z);
}
void ap_scale3d(double x, double y, double z) {
    m4_scale(A.model[A.model_depth], (float)x, (float)y, (float)z);
}
void ap_ambient(long r, long g, long b) {
    A.ambient[0] = channel(r) / 255.0f, A.ambient[1] = channel(g) / 255.0f;
    A.ambient[2] = channel(b) / 255.0f;
}
/* The directional light: the direction it shines in, and its color. */
void ap_sun(double x, double y, double z, long r, long g, long b) {
    A.sun_direction[0] = (float)x, A.sun_direction[1] = (float)y, A.sun_direction[2] = (float)z;
    A.sun_color[0] = channel(r) / 255.0f, A.sun_color[1] = channel(g) / 255.0f;
    A.sun_color[2] = channel(b) / 255.0f;
}
/* Point light `index` (0..7), fading to nothing at `range`. A zero range turns it off. */
void ap_light(long index, double x, double y, double z, long r, long g, long b, double range) {
    if (index < 0 || index >= AP_MAX_LIGHTS) {
        fail("light index must be between 0 and %d", AP_MAX_LIGHTS - 1);
        return;
    }
    A.light_on[index] = range > 0;
    A.light_position[index][0] = (float)x, A.light_position[index][1] = (float)y;
    A.light_position[index][2] = (float)z, A.light_position[index][3] = (float)range;
    A.light_color[index][0] = channel(r) / 255.0f, A.light_color[index][1] = channel(g) / 255.0f;
    A.light_color[index][2] = channel(b) / 255.0f;
}
void ap_lighting(bool on) {
    A.lighting = on;
}
/* How strong (0..1) and how tight (higher is tighter) highlights are. */
void ap_shine(double strength, double shininess) {
    A.specular = (float)fmax(strength, 0);
    A.shininess = (float)fmax(shininess, 1);
}
/* Fog from `start` to `end` units away; end <= start turns it off. */
void ap_fog(long r, long g, long b, double start, double end) {
    A.fog_color[0] = channel(r) / 255.0f, A.fog_color[1] = channel(g) / 255.0f;
    A.fog_color[2] = channel(b) / 255.0f;
    A.fog_start = (float)start, A.fog_end = (float)end;
}
void ap_wireframe(bool on) {
    A.wireframe = on;
    if (A.open && A.in3d && !A.shadow_pass) {
        flush3();
        glPolygonMode_(GL_FRONT_AND_BACK, on ? GL_LINE : GL_FILL);
    }
}
/* Whether triangles facing away from the camera are skipped (on by default). */
void ap_cull(bool on) {
    if (!A.open || !A.in3d)
        return;
    flush3();
    A.culling = on;
    if (on)
        glEnable_(GL_CULL_FACE);
    else
        glDisable_(GL_CULL_FACE);
}
/* Whether drawing writes depth; turn off for transparent things drawn last. */
void ap_depth_write(bool on) {
    if (!A.open)
        return;
    flush3();
    A.depth_writing = on;
    glDepthMask_(on ? GL_TRUE : GL_FALSE);
}
void ap_line3d(double x1, double y1, double z1, double x2, double y2, double z2, long r, long g,
               long b, long a) {
    if (!in3d() || A.shadow_pass)
        return;
    AP_COLOR(color);
    Vertex3 *v = reserve3(GL_LINES, 0, 2);
    const float *m = A.model[A.model_depth];
    float ends[2][4] = {{(float)x1, (float)y1, (float)z1, 1}, {(float)x2, (float)y2, (float)z2, 1}};
    for (int i = 0; i < 2; i++) {
        float world[4];
        m4_transform(world, m, ends[i]);
        memset(&v[i], 0, sizeof v[i]);
        v[i].x = world[0], v[i].y = world[1], v[i].z = world[2];
        v[i].ny = 1;
        v[i].r = color[0], v[i].g = color[1], v[i].b = color[2], v[i].a = color[3];
    }
}
/* A square grid of lines on the ground plane, centered on the origin. */
void ap_grid(long cells, double spacing, long r, long g, long b, long a) {
    double half = cells * spacing / 2;
    for (long i = 0; i <= cells; i++) {
        double p = -half + i * spacing;
        ap_line3d(p, 0, -half, p, 0, half, r, g, b, a);
        ap_line3d(-half, 0, p, half, 0, p, r, g, b, a);
    }
}
/* A texture region facing the camera at a point in space, `width` by `height` units. */
void ap_billboard(long id, double sx, double sy, double sw, double sh, double x, double y,
                  double z, double width, double height, long r, long g, long b, long a) {
    if (!in3d() || A.shadow_pass)
        return;
    Texture *t = texture_of(id);
    if (!t) {
        fail("drawing a texture that is not loaded (or was freed)");
        return;
    }
    AP_COLOR(color);
    float center[4] = {(float)x, (float)y, (float)z, 1}, world[4];
    m4_transform(world, A.model[A.model_depth], center);
    float right[3] = {A.view[0], A.view[4], A.view[8]}, up[3] = {A.view[1], A.view[5], A.view[9]};
    float u0 = (float)(sx / t->width), v0 = (float)(sy / t->height);
    float u1 = (float)((sx + sw) / t->width), v1 = (float)((sy + sh) / t->height);
    if (t->flipped) {
        v0 = 1 - v0;
        v1 = 1 - v1;
    }
    float hw = (float)width / 2, hh = (float)height / 2;
    float corner[4][5] = {
        {-hw, hh, u0, v0, 0}, {hw, hh, u1, v0, 0}, {hw, -hh, u1, v1, 0}, {-hw, -hh, u0, v1, 0}};
    static const int order[6] = {0, 2, 1, 0, 3, 2};
    Vertex3 *v = reserve3(GL_TRIANGLES, t->id, 6);
    for (int i = 0; i < 6; i++) {
        const float *c = corner[order[i]];
        memset(&v[i], 0, sizeof v[i]);
        v[i].x = world[0] + right[0] * c[0] + up[0] * c[1];
        v[i].y = world[1] + right[1] * c[0] + up[1] * c[1];
        v[i].z = world[2] + right[2] * c[0] + up[2] * c[1];
        v[i].ny = 1;
        v[i].u = c[2], v[i].v = c[3];
        v[i].r = color[0], v[i].g = color[1], v[i].b = color[2], v[i].a = color[3];
    }
}
/* Where a point in space appears on screen: result 0 and 1 are x and y, result 2 is its
   depth (above 1, or negative, when it is outside the view). */
void ap_project(double x, double y, double z) {
    float point[4] = {(float)x, (float)y, (float)z, 1}, clip[4];
    m4_transform(clip, A.viewproj, point);
    if (fabsf(clip[3]) < 1e-9f) {
        A.result[0] = A.result[1] = 0;
        A.result[2] = -1;
        return;
    }
    A.result[0] = (clip[0] / clip[3] * 0.5f + 0.5f) * A.logical_w;
    A.result[1] = (1 - (clip[1] / clip[3] * 0.5f + 0.5f)) * A.logical_h;
    A.result[2] = clip[3] < 0 ? -1 : clip[2] / clip[3] * 0.5f + 0.5f;
}
/* The ray from the camera through a screen position: results 0..2 are its origin and 3..5
   its direction. */
void ap_screen_ray(double x, double y) {
    float inverse[16];
    if (!m4_invert(inverse, A.viewproj)) {
        memset(A.result, 0, sizeof A.result);
        return;
    }
    float nx = (float)(x / A.logical_w) * 2 - 1, ny = 1 - (float)(y / A.logical_h) * 2;
    float near[4] = {nx, ny, -1, 1}, far[4] = {nx, ny, 1, 1}, a[4], b[4];
    m4_transform(a, inverse, near);
    m4_transform(b, inverse, far);
    for (int i = 0; i < 3; i++) {
        a[i] /= a[3];
        b[i] /= b[3];
    }
    float direction[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    v3_normalize(direction);
    memcpy(A.result, a, 3 * sizeof(float));
    memcpy(A.result + 3, direction, 3 * sizeof(float));
}

/* --- Meshes -------------------------------------------------------------------------------- */
void ap_mesh_begin(void) {
    A.build_vertex_count = A.build_index_count = 0;
    A.build_tangents = false;
    A.build_color[0] = A.build_color[1] = A.build_color[2] = A.build_color[3] = 255;
}
void ap_mesh_color(long r, long g, long b, long a) {
    A.build_color[0] = channel(r), A.build_color[1] = channel(g);
    A.build_color[2] = channel(b), A.build_color[3] = channel(a);
}
/* Adds a vertex and returns its index. */
long ap_mesh_vertex(double x, double y, double z, double nx, double ny, double nz, double u,
                    double v) {
    if (A.build_vertex_count == A.build_vertex_capacity) {
        A.build_vertex_capacity = A.build_vertex_capacity ? A.build_vertex_capacity * 2 : 256;
        A.build_vertices = realloc(A.build_vertices, A.build_vertex_capacity * sizeof(Vertex3));
    }
    Vertex3 *out = &A.build_vertices[A.build_vertex_count];
    out->x = (float)x, out->y = (float)y, out->z = (float)z;
    out->nx = (float)nx, out->ny = (float)ny, out->nz = (float)nz;
    out->u = (float)u, out->v = (float)v;
    memcpy(&out->r, A.build_color, 4);
    out->tx = 1, out->ty = out->tz = 0, out->tw = 1;
    memset(out->joints, 0, sizeof out->joints);
    memset(out->weights, 0, sizeof out->weights);
    return A.build_vertex_count++;
}
/* Adds a triangle of three vertex indices, counterclockwise seen from its front. */
void ap_mesh_triangle(long a, long b, long c) {
    if (a < 0 || b < 0 || c < 0 || a >= A.build_vertex_count || b >= A.build_vertex_count ||
        c >= A.build_vertex_count) {
        fail("mesh triangle refers to a vertex that was not added");
        return;
    }
    if (A.build_index_count + 3 > A.build_index_capacity) {
        A.build_index_capacity = A.build_index_capacity ? A.build_index_capacity * 2 : 768;
        A.build_indices = realloc(A.build_indices, A.build_index_capacity * sizeof(unsigned));
    }
    A.build_indices[A.build_index_count++] = (unsigned)a;
    A.build_indices[A.build_index_count++] = (unsigned)b;
    A.build_indices[A.build_index_count++] = (unsigned)c;
}
/* Replaces every normal with the average of the faces around its vertex. */
void ap_mesh_smooth(void) {
    for (int i = 0; i < A.build_vertex_count; i++)
        A.build_vertices[i].nx = A.build_vertices[i].ny = A.build_vertices[i].nz = 0;
    for (int i = 0; i + 2 < A.build_index_count; i += 3) {
        Vertex3 *p = &A.build_vertices[A.build_indices[i]];
        Vertex3 *q = &A.build_vertices[A.build_indices[i + 1]];
        Vertex3 *s = &A.build_vertices[A.build_indices[i + 2]];
        float e1[3] = {q->x - p->x, q->y - p->y, q->z - p->z};
        float e2[3] = {s->x - p->x, s->y - p->y, s->z - p->z}, n[3];
        v3_cross(n, e1, e2);
        Vertex3 *corners[3] = {p, q, s};
        for (int k = 0; k < 3; k++) {
            corners[k]->nx += n[0];
            corners[k]->ny += n[1];
            corners[k]->nz += n[2];
        }
    }
    for (int i = 0; i < A.build_vertex_count; i++)
        v3_normalize(&A.build_vertices[i].nx);
}
/* Tangents along the texture's u direction, for normal maps (per vertex, from the triangles
   around it; w says whether the v direction is mirrored). */
static void compute_tangents(void) {
    int n = A.build_vertex_count;
    float *sum = calloc((size_t)n * 6, sizeof(float)); /* tangent then bitangent */
    for (int i = 0; i + 2 < A.build_index_count; i += 3) {
        unsigned k[3] = {A.build_indices[i], A.build_indices[i + 1], A.build_indices[i + 2]};
        Vertex3 *p = &A.build_vertices[k[0]], *q = &A.build_vertices[k[1]],
                *r = &A.build_vertices[k[2]];
        float e1[3] = {q->x - p->x, q->y - p->y, q->z - p->z};
        float e2[3] = {r->x - p->x, r->y - p->y, r->z - p->z};
        float du1 = q->u - p->u, dv1 = q->v - p->v, du2 = r->u - p->u, dv2 = r->v - p->v;
        float det = du1 * dv2 - du2 * dv1;
        if (fabsf(det) < 1e-12f)
            continue;
        float f = 1 / det;
        for (int c = 0; c < 3; c++) {
            float t = (e1[c] * dv2 - e2[c] * dv1) * f, b = (e2[c] * du1 - e1[c] * du2) * f;
            for (int j = 0; j < 3; j++) {
                sum[k[j] * 6 + c] += t;
                sum[k[j] * 6 + 3 + c] += b;
            }
        }
    }
    for (int i = 0; i < n; i++) {
        Vertex3 *v = &A.build_vertices[i];
        float *t = sum + i * 6, *b = t + 3, nn[3] = {v->nx, v->ny, v->nz};
        float d = nn[0] * t[0] + nn[1] * t[1] + nn[2] * t[2];
        float o[3] = {t[0] - nn[0] * d, t[1] - nn[1] * d, t[2] - nn[2] * d};
        if (o[0] * o[0] + o[1] * o[1] + o[2] * o[2] < 1e-20f) {
            /* no usable texture direction: any direction across the normal */
            float axis[3] = {fabsf(nn[0]) < 0.9f ? 1.0f : 0.0f, fabsf(nn[0]) < 0.9f ? 0.0f : 1.0f, 0};
            float c[3];
            v3_cross(c, axis, nn);
            v3_cross(o, nn, c);
        }
        v3_normalize(o);
        float c[3];
        v3_cross(c, nn, o);
        v->tx = o[0], v->ty = o[1], v->tz = o[2];
        v->tw = c[0] * b[0] + c[1] * b[1] + c[2] * b[2] < 0 ? -1.0f : 1.0f;
    }
    free(sum);
}
/* Finishes the mesh being built and returns its handle. */
long ap_mesh_end(void) {
    if (!ready())
        return 0;
    if (A.build_index_count < 3) {
        fail("a mesh needs at least one triangle");
        return 0;
    }
    int slot = 0;
    for (int i = 1; i < AP_MAX_MESHES && !slot; i++)
        if (!A.meshes[i].used)
            slot = i;
    if (!slot) {
        fail("too many meshes (%d)", AP_MAX_MESHES - 1);
        return 0;
    }
    if (!A.build_tangents)
        compute_tangents();
    flush3();
    Mesh *mesh = &A.meshes[slot];
    glGenVertexArrays_(1, &mesh->vao);
    glBindVertexArray_(mesh->vao);
    glGenBuffers_(1, &mesh->vbo);
    glBindBuffer_(GL_ARRAY_BUFFER, mesh->vbo);
    glBufferData_(GL_ARRAY_BUFFER, A.build_vertex_count * sizeof(Vertex3), A.build_vertices,
                  GL_STATIC_DRAW);
    glGenBuffers_(1, &mesh->ebo);
    glBindBuffer_(GL_ELEMENT_ARRAY_BUFFER, mesh->ebo);
    glBufferData_(GL_ELEMENT_ARRAY_BUFFER, A.build_index_count * sizeof(unsigned), A.build_indices,
                  GL_STATIC_DRAW);
    vertex3_layout();
    instance_layout();
    glBindVertexArray_(0);
    mesh->index_count = A.build_index_count;
    mesh->vertex_count = A.build_vertex_count;
    mesh->radius = 0;
    mesh->skinned = false;
    for (int c = 0; c < 3; c++) {
        mesh->low[c] = INFINITY;
        mesh->high[c] = -INFINITY;
    }
    for (int i = 0; i < A.build_vertex_count; i++) {
        Vertex3 *v = &A.build_vertices[i];
        float d = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
        if (d > mesh->radius)
            mesh->radius = d;
        for (int c = 0; c < 3; c++) {
            mesh->low[c] = fminf(mesh->low[c], (&v->x)[c]);
            mesh->high[c] = fmaxf(mesh->high[c], (&v->x)[c]);
        }
        if (v->weights[0] + v->weights[1] + v->weights[2] + v->weights[3] > 0)
            mesh->skinned = true;
    }
    mesh->used = true;
    return slot;
}
static Mesh *mesh_of(long id) {
    return id > 0 && id < AP_MAX_MESHES && A.meshes[id].used ? &A.meshes[id] : NULL;
}
long ap_mesh_triangles(long id) {
    Mesh *mesh = mesh_of(id);
    return mesh ? mesh->index_count / 3 : 0;
}
double ap_mesh_radius(long id) {
    Mesh *mesh = mesh_of(id);
    return mesh ? mesh->radius : 0;
}
void ap_mesh_free(long id) {
    Mesh *mesh = mesh_of(id);
    if (!mesh)
        return;
    glDeleteVertexArrays_(1, &mesh->vao);
    glDeleteBuffers_(1, &mesh->vbo);
    glDeleteBuffers_(1, &mesh->ebo);
    memset(mesh, 0, sizeof *mesh);
}
/* A placement: translated, rotated by x, y, then z degrees, and scaled. */
static void placement(float *m, double x, double y, double z, double rx, double ry, double rz,
                      double sx, double sy, double sz) {
    m4_translate(m, (float)x, (float)y, (float)z);
    if (rz != 0)
        m4_rotate(m, (float)rz, 0, 0, 1);
    if (ry != 0)
        m4_rotate(m, (float)ry, 0, 1, 0);
    if (rx != 0)
        m4_rotate(m, (float)rx, 1, 0, 0);
    m4_scale(m, (float)sx, (float)sy, (float)sz);
}
static Material *material_of(long id) {
    return id > 0 && id < AP_MAX_MATERIALS && A.materials[id].used ? &A.materials[id] : NULL;
}
/* Draws `mesh` (`instances` times from the instance buffer when above 0), honoring the
   material's two-sidedness and transparency. */
/* Counts what is drawn in 3D, so the particles' copies of the scene are only remade when it
   changed. */
static long vx_scene_serial = 1;
static void draw_mesh(const Mesh *mesh, const Draw3 *d, int instances) {
    vx_scene_serial++;
    upload3(d);
    const Material *m = d->material;
    bool two_sided = m && m->double_sided && A.culling;
    bool see_through = m && m->blend && A.depth_writing && !A.shadow_pass;
    if (two_sided)
        glDisable_(GL_CULL_FACE);
    if (see_through)
        glDepthMask_(GL_FALSE);
    glBindVertexArray_(mesh->vao);
    if (instances > 0)
        glDrawElementsInstanced_(GL_TRIANGLES, mesh->index_count, GL_UNSIGNED_INT, (void *)0,
                                 instances);
    else
        glDrawElements_(GL_TRIANGLES, mesh->index_count, GL_UNSIGNED_INT, (void *)0);
    if (two_sided)
        glEnable_(GL_CULL_FACE);
    if (see_through)
        glDepthMask_(GL_TRUE);
}
/* Draws a mesh at a position, rotated by x, y, then z degrees, scaled, and tinted. Texture 0
   leaves it untextured; a material replaces the texture and lights it physically. The current
   3D transform applies first. */
void ap_mesh_draw(long id, long texture, long material, double x, double y, double z, double rx,
                  double ry, double rz, double sx, double sy, double sz, long r, long g, long b,
                  long a) {
    if (!in3d())
        return;
    Mesh *mesh = mesh_of(id);
    if (!mesh) {
        fail("drawing a mesh that does not exist (or was freed)");
        return;
    }
    flush3();
    AP_COLOR(color);
    float model[16];
    memcpy(model, A.model[A.model_depth], sizeof model);
    placement(model, x, y, z, rx, ry, rz, sx, sy, sz);
    Texture *t = texture_of(texture);
    Draw3 d = {model, t ? t->id : white(), color, true, false, false, material_of(material)};
    draw_mesh(mesh, &d, 0);
}
/* Fills the instance buffer from `count` column-major matrices of 16 doubles and, when
   `color_count` is `count`, colors of four 64-bit integers each (else every instance is white). */
static bool fill_instances(const double *matrices, long count, const long long *colors,
                           long color_count) {
    if (count <= 0)
        return false;
    if (count > 1000000) {
        fail("too many instances in one draw (%ld; at most 1000000)", count);
        return false;
    }
    if (count > A.instance_capacity) {
        while (A.instance_capacity < count)
            A.instance_capacity *= 2;
        A.instance_data =
            realloc(A.instance_data, (size_t)A.instance_capacity * 20 * sizeof(float));
        glBindBuffer_(GL_ARRAY_BUFFER, A.instance_vbo);
        glBufferData_(GL_ARRAY_BUFFER, (ptrdiff_t)A.instance_capacity * 20 * sizeof(float), NULL,
                      GL_STREAM_DRAW);
    }
    for (long i = 0; i < count; i++) {
        float *out = A.instance_data + i * 20;
        for (int k = 0; k < 16; k++)
            out[k] = (float)matrices[i * 16 + k];
        for (int k = 0; k < 4; k++)
            out[16 + k] = colors && color_count == count ? channel((long)colors[i * 4 + k]) / 255.0f
                                                         : 1.0f;
    }
    glBindBuffer_(GL_ARRAY_BUFFER, A.instance_vbo);
    glBufferData_(GL_ARRAY_BUFFER, (ptrdiff_t)A.instance_capacity * 20 * sizeof(float), NULL,
                  GL_STREAM_DRAW);
    glBufferSubData_(GL_ARRAY_BUFFER, 0, (ptrdiff_t)count * 20 * sizeof(float), A.instance_data);
    return true;
}
/* Draws a mesh once per matrix in one call: `matrices` holds `count` Mat4 values, `colors`
   `color_count` Color values (tinting each instance when there is one per matrix). */
void ap_mesh_draw_many(long id, long texture, long material, const void *matrices, long count,
                       const void *colors, long color_count, long r, long g, long b, long a) {
    if (!in3d())
        return;
    Mesh *mesh = mesh_of(id);
    if (!mesh) {
        fail("drawing a mesh that does not exist (or was freed)");
        return;
    }
    flush3();
    if (!matrices || !fill_instances((const double *)matrices, count, (const long long *)colors,
                                     color_count))
        return;
    AP_COLOR(color);
    float identity[16];
    m4_identity(identity);
    Texture *t = texture_of(texture);
    Draw3 d = {identity, t ? t->id : white(), color, true, true, false, material_of(material)};
    draw_mesh(mesh, &d, (int)count);
}

/* --- Materials ----------------------------------------------------------------------------- */
static float to_linear(float c) {
    return powf(c > 0 ? c : 0, 2.2f);
}
static int material_create(void) {
    int slot = 0;
    for (int i = 1; i < AP_MAX_MATERIALS && !slot; i++)
        if (!A.materials[i].used)
            slot = i;
    if (!slot) {
        fail("too many materials (%d)", AP_MAX_MATERIALS - 1);
        return 0;
    }
    Material *m = &A.materials[slot];
    memset(m, 0, sizeof *m);
    m->used = true;
    m->color[0] = m->color[1] = m->color[2] = m->color[3] = 1;
    m->metallic = 0;
    m->roughness = 0.5f;
    m->normal_scale = 1;
    m->occlusion_strength = 1;
    return slot;
}
/* A material: white, not metallic, half rough, with no textures. */
long ap_material_create(void) {
    return ready() ? material_create() : 0;
}
/* The base color (sRGB, 0 to 255 like every other color). */
void ap_material_color(long id, long r, long g, long b, long a) {
    Material *m = material_of(id);
    if (!m)
        return;
    m->color[0] = to_linear(channel(r) / 255.0f), m->color[1] = to_linear(channel(g) / 255.0f);
    m->color[2] = to_linear(channel(b) / 255.0f), m->color[3] = channel(a) / 255.0f;
}
/* How metallic (0 to 1) and how rough (0 polished to 1 matte) the surface is. */
void ap_material_surface(long id, double metallic, double roughness) {
    Material *m = material_of(id);
    if (!m)
        return;
    m->metallic = (float)fmin(fmax(metallic, 0), 1);
    m->roughness = (float)fmin(fmax(roughness, 0), 1);
}
/* Light the surface gives off by itself, `strength` times a color. */
void ap_material_emissive(long id, long r, long g, long b, double strength) {
    Material *m = material_of(id);
    if (!m)
        return;
    m->emissive[0] = to_linear(channel(r) / 255.0f) * (float)strength;
    m->emissive[1] = to_linear(channel(g) / 255.0f) * (float)strength;
    m->emissive[2] = to_linear(channel(b) / 255.0f) * (float)strength;
}
/* Texture `map`: 0 the base color, 1 the normal map, 2 metallic (blue) and roughness (green),
   3 emission, 4 ambient occlusion (red). Texture 0 removes it. */
void ap_material_map(long id, long map, long texture) {
    Material *m = material_of(id);
    if (!m || map < 0 || map >= MAP_COUNT)
        return;
    if (m->owned[map] && m->maps[map] != texture)
        ap_texture_free(m->maps[map]);
    m->maps[map] = texture_of(texture) ? (int)texture : 0;
    m->owned[map] = false;
}
/* How strongly the normal map bends the surface (1 as painted). */
void ap_material_normal_scale(long id, double scale) {
    Material *m = material_of(id);
    if (m)
        m->normal_scale = (float)scale;
}
/* Pixels less opaque than `cutoff` are not drawn (0 keeps them): leaves, fences, hair. */
void ap_material_cutoff(long id, double cutoff) {
    Material *m = material_of(id);
    if (m)
        m->alpha_cutoff = (float)fmin(fmax(cutoff, 0), 1);
}
/* Options: 1 two-sided, 2 transparent (blended, without hiding what is behind it), 4 unlit. */
void ap_material_options(long id, long options) {
    Material *m = material_of(id);
    if (!m)
        return;
    m->double_sided = options & 1;
    m->blend = options & 2;
    m->unlit = options & 4;
}
/* Wind: vertices sway `amount` units at `speed`; `anchored` sways more the higher a vertex is
   above the mesh's origin (grass, plants on the ground), otherwise all alike (leaves). */
void ap_material_sway(long id, double amount, double speed, bool anchored) {
    Material *m = material_of(id);
    if (!m)
        return;
    m->sway[0] = (float)amount, m->sway[1] = (float)speed, m->sway[2] = anchored ? 1.0f : 0.0f;
}
/* Water: waves of `strength` (how much they bend the light) and `size` (units), moving at
   `speed`; it reflects the sky, more at a glancing angle. */
void ap_material_water(long id, bool on, double strength, double size, double speed) {
    Material *m = material_of(id);
    if (!m)
        return;
    m->water[0] = on ? 1.0f : 0.0f, m->water[1] = (float)strength;
    m->water[2] = (float)size, m->water[3] = (float)speed;
}
void ap_material_free(long id) {
    Material *m = material_of(id);
    if (!m)
        return;
    for (int i = 0; i < MAP_COUNT; i++)
        if (m->owned[i])
            ap_texture_free(m->maps[i]);
    memset(m, 0, sizeof *m);
}

/* --- Shadows ------------------------------------------------------------------------------- */
/* Shadows of the sun, through a `size` pixel square shadow map; `strength` 0 to 1 is how dark
   they are. */
void ap_shadows(bool on, long size, double strength) {
    if (!ready())
        return;
    if (A.shadow_pass) {
        fail("changing shadows inside begin_shadows");
        return;
    }
    A.shadow_strength = (float)fmin(fmax(strength, 0), 1);
    if (size < 64)
        size = 64;
    if (size > 8192)
        size = 8192;
    if (A.shadow_fbo && (!on || A.shadow_size != size)) {
        glDeleteFramebuffers_(1, &A.shadow_fbo);
        glDeleteTextures_(1, &A.shadow_depth);
        A.shadow_fbo = A.shadow_depth = 0;
    }
    A.shadows = on;
    A.shadow_ready = false;
    if (!on || A.shadow_fbo)
        return;
    flush();
    A.shadow_size = (int)size;
    glGenTextures_(1, &A.shadow_depth);
    glBindTexture_(GL_TEXTURE_2D, A.shadow_depth);
#ifdef __EMSCRIPTEN__ /* WebGL 2 pairs DEPTH_COMPONENT24 with UNSIGNED_INT only */
    glTexImage2D_(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, (int)size, (int)size, 0,
                  GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
#else
    glTexImage2D_(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, (int)size, (int)size, 0,
                  GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
#endif
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
#ifdef __EMSCRIPTEN__ /* no border color in WebGL; the shaders treat points outside as lit */
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#else
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812D /* GL_CLAMP_TO_BORDER */);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812D);
    static const float border[4] = {1, 1, 1, 1};
    glTexParameterfv_(GL_TEXTURE_2D, 0x1004 /* GL_TEXTURE_BORDER_COLOR */, border);
#endif
    glTexParameteri_(GL_TEXTURE_2D, 0x884C /* GL_TEXTURE_COMPARE_MODE */,
                     0x884E /* GL_COMPARE_REF_TO_TEXTURE */);
    glTexParameteri_(GL_TEXTURE_2D, 0x884D /* GL_TEXTURE_COMPARE_FUNC */, GL_LEQUAL);
    glGenFramebuffers_(1, &A.shadow_fbo);
    glBindFramebuffer_(GL_FRAMEBUFFER, A.shadow_fbo);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, A.shadow_depth, 0);
    glDrawBuffer_(GL_NONE);
    glReadBuffer_(GL_NONE);
    bool complete = glCheckFramebufferStatus_(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    set_target();
    if (!complete) {
        fail("the graphics driver rejected a %ldx%ld shadow map", size, size);
        ap_shadows(false, size, strength);
    }
}
/* Starts drawing the things that cast shadows, as seen from the sun, over a sphere around a
   point (everything outside it casts and receives no shadow). Ends with ap_shadow_end; 3D
   drawing afterwards in this frame is shadowed. */
void ap_shadow_begin(double x, double y, double z, double radius) {
    if (!ready())
        return;
    if (A.in3d) {
        fail(A.shadow_pass ? "begin_shadows twice; call end_shadows first"
                           : "begin_shadows inside begin_3d; call end_3d first");
        return;
    }
    if (!A.shadows || !A.shadow_fbo) {
        fail("shadows are off; call shadows(true) first");
        return;
    }
    flush();
    float r = (float)(radius > 0.01 ? radius : 0.01);
    float direction[3] = {A.sun_direction[0], A.sun_direction[1], A.sun_direction[2]};
    v3_normalize(direction);
    float center[3] = {(float)x, (float)y, (float)z};
    float eye[3] = {center[0] - direction[0] * r * 2, center[1] - direction[1] * r * 2,
                    center[2] - direction[2] * r * 2};
    float up[3] = {0, 1, 0};
    if (fabsf(direction[1]) > 0.99f)
        up[1] = 0, up[2] = 1;
    float view[16], projection[16];
    m4_look_at(view, eye, center, up);
    m4_ortho(projection, -r, r, -r, r, 0, r * 4);
    m4_multiply(A.shadow_viewproj, projection, view);
    /* Snap to whole shadow texels so the edges of shadows do not shimmer as the area moves. */
    float origin[4] = {0, 0, 0, 1}, clip[4];
    m4_transform(clip, A.shadow_viewproj, origin);
    float half = A.shadow_size / 2.0f;
    projection[12] += (roundf(clip[0] * half) - clip[0] * half) / half;
    projection[13] += (roundf(clip[1] * half) - clip[1] * half) / half;
    m4_multiply(A.shadow_viewproj, projection, view);
    memcpy(A.viewproj, A.shadow_viewproj, sizeof A.viewproj);
    memcpy(A.eye, eye, sizeof eye);
    A.shadow_offset = 2 * r / A.shadow_size * 1.5f;
    glBindFramebuffer_(GL_FRAMEBUFFER, A.shadow_fbo);
    glViewport_(0, 0, A.shadow_size, A.shadow_size);
    glDepthMask_(GL_TRUE);
    glClear_(GL_DEPTH_BUFFER_BIT);
    glEnable_(GL_DEPTH_TEST);
    glDepthFunc_(GL_LEQUAL);
    glDisable_(GL_CULL_FACE); /* thin and open shapes cast shadows from both sides */
    A.culling = false;
    A.depth_writing = true;
    glEnable_(0x8037 /* GL_POLYGON_OFFSET_FILL */);
    glPolygonOffset_(1.5f, 3.0f);
    glPolygonMode_(GL_FRONT_AND_BACK, GL_FILL);
    A.in3d = A.shadow_pass = true;
    A.model_depth = 0;
    m4_identity(A.model[0]);
}
void ap_shadow_end(void) {
    if (!A.open || !A.shadow_pass)
        return;
    A.in3d = A.shadow_pass = false;
    A.shadow_ready = true;
    glDisable_(0x8037);
    glDisable_(GL_DEPTH_TEST);
    set_target();
}
bool ap_shadows_on(void) {
    return A.shadows;
}
/* Whether draws are going into the shadow map now (so a scene can skip what casts none). */
bool ap_shadow_casting(void) {
    return A.shadow_pass;
}

/* --- Sky ----------------------------------------------------------------------------------- */
/* What ap_sky takes, in order: on (0 or 1), the zenith, horizon, and ground colors, the glow
   around the sun, the direction toward the sun, the sun's color times its brightness and its
   size in degrees, the same for the moon (opposite the sun), clouds (coverage, opacity, size,
   speed), their shape (layer curve, softness, detail octaves, unused), their color, stars, and
   how strongly the sky lights the world. Colors are linear. */
enum {
    SKY_ON,
    SKY_ZENITH = 1,
    SKY_HORIZON = 4,
    SKY_GROUND = 7,
    SKY_GLOW = 10,
    SKY_SUN_DIR = 13,
    SKY_SUN = 16,
    SKY_MOON = 20,
    SKY_CLOUDS = 24,
    SKY_CLOUD_SHAPE = 28,
    SKY_CLOUD_COLOR = 32,
    SKY_STARS = 35,
    SKY_AMBIENT = 36,
    SKY_COUNT = 37
};
static float sky_values[SKY_COUNT];
void ap_sky(const double *values, long count) {
    if (!values)
        return;
    for (long i = 0; i < count && i < SKY_COUNT; i++)
        sky_values[i] = (float)values[i];
    float *d = sky_values + SKY_SUN_DIR;
    v3_normalize(d);
}
bool ap_sky_on(void) {
    return sky_values[SKY_ON] > 0.5f;
}
static void sky_upload(const GLint *location) {
    const float *v = sky_values;
    bool on = v[SKY_ON] > 0.5f;
    glUniform1i_(location[S_sky], on);
    if (!on)
        return;
    glUniform3fv_(location[S_sky_zenith], 1, v + SKY_ZENITH);
    glUniform3fv_(location[S_sky_horizon], 1, v + SKY_HORIZON);
    glUniform3fv_(location[S_sky_ground], 1, v + SKY_GROUND);
    glUniform3fv_(location[S_sky_glow], 1, v + SKY_GLOW);
    glUniform3fv_(location[S_sky_sun_dir], 1, v + SKY_SUN_DIR);
    glUniform4fv_(location[S_sky_sun], 1, v + SKY_SUN);
    glUniform4fv_(location[S_sky_moon], 1, v + SKY_MOON);
    glUniform4fv_(location[S_sky_clouds], 1, v + SKY_CLOUDS);
    glUniform4fv_(location[S_sky_cloud_shape], 1, v + SKY_CLOUD_SHAPE);
    glUniform3fv_(location[S_sky_cloud_color], 1, v + SKY_CLOUD_COLOR);
    glUniform1f_(location[S_sky_stars], v[SKY_STARS]);
    glUniform1f_(location[S_sky_ambient], v[SKY_AMBIENT]);
}

/* --- Effects --------------------------------------------------------------------------------- */
/* With effects on, 3D drawing goes into a floating-point picture of the light (with a depth
   texture), and end_3d makes the screen's picture from it: ambient occlusion, volumetric
   light, sun rays, haze, depth of field, bloom, exposure and a tone curve, grading, smoothed
   edges, and the touches of a lens. What ap_effects takes, in order: */
enum {
    FX_ON,
    FX_EXPOSURE,
    FX_TONEMAP,
    FX_CONTRAST,
    FX_SATURATION,
    FX_VIBRANCE,
    FX_WARMTH,
    FX_SHADOW_TINT, /* 3 */
    FX_HIGHLIGHT_TINT = FX_SHADOW_TINT + 3, /* 3 */
    FX_SPLIT = FX_HIGHLIGHT_TINT + 3,
    FX_BLOOM,
    FX_BLOOM_THRESHOLD,
    FX_BLOOM_SPREAD,
    FX_RAYS,
    FX_RAYS_LENGTH,
    FX_RAYS_DECAY,
    FX_VOLUME,
    FX_VOLUME_DENSITY,
    FX_VOLUME_FAR,
    FX_VOLUME_SCATTER,
    FX_VOLUME_FALLOFF,
    FX_VOLUME_BASE,
    FX_VOLUME_STEPS,
    FX_AO,
    FX_AO_RADIUS,
    FX_HAZE,
    FX_HAZE_FALLOFF,
    FX_HAZE_BASE,
    FX_HAZE_COLOR, /* 3, or a negative red to take it from the sky */
    FX_DOF = FX_HAZE_COLOR + 3,
    FX_FOCUS,
    FX_FOCUS_RANGE,
    FX_VIGNETTE,
    FX_GRAIN,
    FX_ABERRATION,
    FX_SHARPEN,
    FX_FXAA,
    FX_AUTO_EXPOSURE,
    FX_ADAPTATION,
    FX_COUNT
};
typedef struct {
    GLuint fbo, texture;
    int width, height;
} Target;
#define AP_BLOOM_LEVELS 6
static struct {
    float fx[FX_COUNT];
    bool built, failed, active;
    int width, height;
    Target scene, hdr[2], ao, volume, rays[2], ldr, bloom[AP_BLOOM_LEVELS];
    Target adapted[2]; /* the eye's exposure (1x1), this frame's and last frame's */
    int adapted_index;
    GLuint depth; /* the scene's depth, sampled by the effects */
    /* What 3D drawing tells passes about each pixel's surface: its mark * 4 + metalness (0 to 3),
       its normal (octahedral), and its roughness. */
    GLuint info;
    /* With capture on, end_3d leaves the picture of the light, its depth, and the surface info
       for passes (ap_pass_run) instead of making the screen's picture from them. */
    bool capture, captured;
    float view[16], projection[16], near, far;
    float current_viewproj[16], current_eye[3], previous_viewproj[16], previous_eye[3];
    long matrix_frame;
    bool perspective;
    int bloom_levels;
    GLuint vao;
    GLuint sky, ssao, volume_program, rays_mask, rays_program, combine, dof, down, up, tone, final,
        adapt;
    GLint sky_locations[S_COUNT], combine_sky[S_COUNT];
    float inverse[16]; /* of the camera's view and projection */
} P;

static bool post_active(void) {
    return P.active;
}
void ap_effects(const double *values, long count) {
    if (!values)
        return;
    for (long i = 0; i < count && i < FX_COUNT; i++)
        P.fx[i] = (float)values[i];
}
bool ap_effects_on(void) {
    return P.fx[FX_ON] > 0.5f || P.capture;
}
/* Builds the programs of the sky and the effects the first time they are needed. */
static GLuint post_program(const char *main_part, bool with_sky, char *log, int log_size) {
    const char *vertex[] = {fullscreen_source};
    const char *fragment[] = {post_head, tonemap_source, with_sky ? sky_source : "", main_part};
    return program(vertex, 1, fragment, 4, log, log_size);
}
static bool post_build(void) {
    if (P.built)
        return true;
    if (P.failed)
        return false;
    char log[1024] = "";
    GLuint *programs[] = {&P.sky,  &P.ssao, &P.volume_program, &P.rays_mask, &P.rays_program, &P.combine,
                          &P.dof,  &P.down, &P.up,             &P.tone,      &P.final,        &P.adapt};
    const char *sources[] = {sky_main,        ssao_source,     volume_source, rays_mask_source,
                             rays_source,     combine_source,  dof_source,    bloom_down_source,
                             bloom_up_source, tone_source,     final_source,  adapt_source};
    for (int i = 0; i < 12; i++) {
        bool with_sky = programs[i] == &P.sky || programs[i] == &P.combine;
        *programs[i] = post_program(sources[i], with_sky, log, sizeof log);
        if (!*programs[i]) {
            P.failed = true;
            fail("cannot build the effects' shaders: %s", log);
            return false;
        }
    }
    lookup_sky(P.sky, P.sky_locations);
    lookup_sky(P.combine, P.combine_sky);
    glGenVertexArrays_(1, &P.vao);
    P.built = true;
    return true;
}
static void target_free(Target *t) {
    if (t->fbo)
        glDeleteFramebuffers_(1, &t->fbo);
    if (t->texture)
        glDeleteTextures_(1, &t->texture);
    memset(t, 0, sizeof *t);
}
static void target_make(Target *t, int width, int height, GLint format, GLenum type) {
    target_free(t);
    t->width = width > 1 ? width : 1;
    t->height = height > 1 ? height : 1;
    glGenTextures_(1, &t->texture);
    glBindTexture_(GL_TEXTURE_2D, t->texture);
    glTexImage2D_(GL_TEXTURE_2D, 0, format, t->width, t->height, 0, GL_RGBA, type, NULL);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F /* GL_CLAMP_TO_EDGE */);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    glGenFramebuffers_(1, &t->fbo);
    glBindFramebuffer_(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->texture, 0);
}
static void post_release(void) {
    Target *all[] = {&P.scene, &P.hdr[0], &P.hdr[1], &P.ao, &P.volume, &P.rays[0], &P.rays[1], &P.ldr};
    for (int i = 0; i < 8; i++)
        target_free(all[i]);
    for (int i = 0; i < AP_BLOOM_LEVELS; i++)
        target_free(&P.bloom[i]);
    target_free(&P.adapted[0]);
    target_free(&P.adapted[1]);
    if (P.depth)
        glDeleteTextures_(1, &P.depth);
    P.depth = 0;
    if (P.info)
        glDeleteTextures_(1, &P.info);
    P.info = 0;
    P.captured = false;
    P.width = P.height = 0;
}
#define AP_RGBA16F 0x881A
#define AP_HALF_FLOAT 0x140B
#define AP_RGBA8 0x8058
/* The pictures the effects work in, the size of the target's drawing area. */
static bool post_targets(int width, int height) {
    if (P.width == width && P.height == height)
        return true;
    post_release();
    P.width = width, P.height = height;
    int hw = (width + 1) / 2, hh = (height + 1) / 2;
    target_make(&P.scene, width, height, AP_RGBA16F, AP_HALF_FLOAT);
    glGenTextures_(1, &P.depth);
    glBindTexture_(GL_TEXTURE_2D, P.depth);
    glTexImage2D_(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT,
                  GL_UNSIGNED_INT, NULL);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    glGenTextures_(1, &P.info);
    glBindTexture_(GL_TEXTURE_2D, P.info);
    glTexImage2D_(GL_TEXTURE_2D, 0, AP_RGBA16F, width, height, 0, GL_RGBA, AP_HALF_FLOAT, NULL);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    glBindFramebuffer_(GL_FRAMEBUFFER, P.scene.fbo);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, P.depth, 0);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + 1, GL_TEXTURE_2D, P.info, 0);
    static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1};
    glDrawBuffers_(2, both);
    bool complete = glCheckFramebufferStatus_(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    target_make(&P.hdr[0], width, height, AP_RGBA16F, AP_HALF_FLOAT);
    target_make(&P.hdr[1], width, height, AP_RGBA16F, AP_HALF_FLOAT);
    target_make(&P.ldr, width, height, AP_RGBA8, GL_UNSIGNED_BYTE);
    target_make(&P.ao, hw, hh, AP_RGBA8, GL_UNSIGNED_BYTE);
    target_make(&P.volume, hw, hh, AP_RGBA16F, AP_HALF_FLOAT);
    target_make(&P.rays[0], hw, hh, AP_RGBA16F, AP_HALF_FLOAT);
    target_make(&P.rays[1], hw, hh, AP_RGBA16F, AP_HALF_FLOAT);
    for (int i = 0; i < 2; i++) { /* starts unknown (0): the first frame takes its own */
        target_make(&P.adapted[i], 1, 1, AP_RGBA16F, AP_HALF_FLOAT);
        glClearColor_(0, 0, 0, 1);
        glClear_(GL_COLOR_BUFFER_BIT);
    }
    P.bloom_levels = 0;
    int w = hw, h = hh;
    for (int i = 0; i < AP_BLOOM_LEVELS && w >= 4 && h >= 4; i++) {
        target_make(&P.bloom[i], w, h, AP_RGBA16F, AP_HALF_FLOAT);
        P.bloom_levels++;
        w = (w + 1) / 2, h = (h + 1) / 2;
    }
    if (!complete) {
        post_release();
        fail("the graphics driver rejected the effects' %dx%d floating-point picture", width,
             height);
        return false;
    }
    return true;
}
static void bind_unit(int unit, GLuint texture) {
    glActiveTexture_(GL_TEXTURE0 + unit);
    glBindTexture_(GL_TEXTURE_2D, texture);
}
/* Starts a full-target pass into `out` (or the bound target when NULL) reading textures of
   `texel_w` by `texel_h` texels. */
static void pass(GLuint program, const Target *out, float texel_w, float texel_h,
                 const float *params, int param_count) {
    if (out) {
        glBindFramebuffer_(GL_FRAMEBUFFER, out->fbo);
        glViewport_(0, 0, out->width, out->height);
    }
    glUseProgram_(program);
    static const char *samplers[] = {"u_color", "u_depth", "u_extra", "u_extra2", "u_rays",
                                     "u_shadow_map"};
    for (int i = 0; i < 6; i++)
        glUniform1i_(glGetUniformLocation_(program, samplers[i]), i);
    glUniformMatrix4fv_(glGetUniformLocation_(program, "u_inverse"), 1, GL_FALSE, P.inverse);
    glUniformMatrix4fv_(glGetUniformLocation_(program, "u_viewproj"), 1, GL_FALSE, A.viewproj);
    glUniformMatrix4fv_(glGetUniformLocation_(program, "u_light_viewproj"), 1, GL_FALSE,
                        A.shadow_viewproj);
    glUniform3fv_(glGetUniformLocation_(program, "u_eye"), 1, A.eye);
    glUniform2f_(glGetUniformLocation_(program, "u_texel"), texel_w, texel_h);
    glUniform1f_(glGetUniformLocation_(program, "u_time"), (float)A.time);
    float direction[3] = {A.sun_direction[0], A.sun_direction[1], A.sun_direction[2]};
    v3_normalize(direction);
    glUniform3fv_(glGetUniformLocation_(program, "u_sun_direction"), 1, direction);
    float light[3];
    for (int i = 0; i < 3; i++)
        light[i] = to_linear(A.sun_color[i]) * A.sun_strength;
    glUniform3fv_(glGetUniformLocation_(program, "u_sun_light"), 1, light);
    glUniform1i_(glGetUniformLocation_(program, "u_hdr"), 1);
    if (params)
        glUniform4fv_(glGetUniformLocation_(program, "u_params"), param_count, params);
}
static void pass_draw(void) {
    glBindVertexArray_(P.vao);
    glDrawArrays_(GL_TRIANGLES, 0, 3);
}
/* The sky behind everything, drawn first in 3D: into the effects' picture of the light, or
   straight onto the target (toned there) without effects. */
static void sky_draw(bool hdr) {
    if (!ap_sky_on() || !post_build())
        return;
    glDisable_(GL_DEPTH_TEST);
    glDepthMask_(GL_FALSE);
    glDisable_(GL_BLEND);
    glPolygonMode_(GL_FRONT_AND_BACK, GL_FILL);
    pass(P.sky, NULL, 1.0f / A.view_w, 1.0f / A.view_h, NULL, 0);
    glUniform1i_(glGetUniformLocation_(P.sky, "u_hdr"), hdr);
    sky_upload(P.sky_locations);
    pass_draw();
    glBindVertexArray_(0);
    glEnable_(GL_BLEND);
    use_blend(A.blend);
    glEnable_(GL_DEPTH_TEST);
    glDepthMask_(GL_TRUE);
}
/* Called by begin_3d once the camera is set. */
static void post_begin(void) {
    vx_scene_serial++;
    if (!m4_invert(P.inverse, A.viewproj))
        m4_identity(P.inverse);
    P.active = false;
    /* The camera of this frame and of the one before, for passes that look back (motion). */
    long frame = (long)A.frames + 1;
    if (P.matrix_frame != frame) {
        bool first = P.matrix_frame == 0;
        P.matrix_frame = frame;
        memcpy(P.previous_viewproj, first ? A.viewproj : P.current_viewproj, sizeof P.current_viewproj);
        memcpy(P.previous_eye, first ? A.eye : P.current_eye, sizeof P.current_eye);
    }
    memcpy(P.current_viewproj, A.viewproj, sizeof P.current_viewproj);
    memcpy(P.current_eye, A.eye, sizeof P.current_eye);
    memcpy(P.view, A.view, sizeof P.view);
    memcpy(P.projection, A.proj3, sizeof P.projection);
    P.perspective = A.proj3[11] != 0;
    /* near and far from the projection */
    if (P.perspective) {
        P.near = A.proj3[14] / (A.proj3[10] - 1);
        P.far = A.proj3[14] / (A.proj3[10] + 1);
    } else {
        P.near = (A.proj3[14] + 1) / A.proj3[10];
        P.far = (A.proj3[14] - 1) / A.proj3[10];
    }
    if (ap_effects_on() && post_build() && post_targets(A.view_w, A.view_h)) {
        P.active = true;
        glBindFramebuffer_(GL_FRAMEBUFFER, P.scene.fbo);
        glViewport_(0, 0, P.width, P.height);
        glClearColor_(to_linear(A.clear_color[0]), to_linear(A.clear_color[1]),
                      to_linear(A.clear_color[2]), 1);
        glClear_(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        static const GLfloat nothing[4] = {0, 0, 0, 0};
        glClearBufferfv_(GL_COLOR, 1, nothing);
    }
    sky_draw(P.active);
}
/* Called by end_3d: makes the screen's picture from the light and draws it on the target. */
static void post_finish(void) {
    if (!P.active)
        return;
    P.active = false;
    if (P.capture) {
        /* left for passes */
        P.captured = true;
        set_target();
        glDepthMask_(GL_TRUE);
        glEnable_(GL_BLEND);
        use_blend(A.blend);
        return;
    }
    const float *fx = P.fx;
    float tw = 1.0f / P.width, th = 1.0f / P.height;
    float hw = 1.0f / P.ao.width, hh = 1.0f / P.ao.height;
    glDisable_(GL_BLEND);
    glDisable_(GL_DEPTH_TEST);
    glDisable_(GL_CULL_FACE);
    glDepthMask_(GL_FALSE);
    for (int i = 0; i < 6; i++)
        bind_unit(i, white());
    bind_unit(0, P.scene.texture);
    bind_unit(1, P.depth);
    bool shadowed = A.shadows && A.shadow_ready;
    bind_unit(5, shadowed ? A.shadow_depth : 0);

    bool ao = fx[FX_AO] > 0;
    if (ao) {
        float params[4] = {fmaxf(fx[FX_AO_RADIUS], 0.01f), 1.0f + fx[FX_AO], 0, 0};
        pass(P.ssao, &P.ao, tw, th, params, 1);
        pass_draw();
    }
    bool volume = fx[FX_VOLUME] > 0;
    if (volume) {
        int steps = (int)fx[FX_VOLUME_STEPS];
        float params[8] = {fx[FX_VOLUME],
                           fmaxf(fx[FX_VOLUME_DENSITY], 0),
                           fmaxf(fx[FX_VOLUME_FAR], 0.1f),
                           fminf(fmaxf(fx[FX_VOLUME_SCATTER], -0.95f), 0.95f),
                           fmaxf(fx[FX_VOLUME_FALLOFF], 0),
                           fx[FX_VOLUME_BASE],
                           (float)(steps < 4 ? 4 : steps > 64 ? 64 : steps),
                           shadowed ? 1.0f : 0.0f};
        pass(P.volume_program, &P.volume, tw, th, params, 2);
        pass_draw();
    }
    /* Rays need the sun in front of the camera, and fade as it leaves the view. */
    bool rays = false;
    float sun_uv[2] = {0, 0}, visible = 0;
    if (fx[FX_RAYS] > 0) {
        float d[3] = {A.sun_direction[0], A.sun_direction[1], A.sun_direction[2]};
        v3_normalize(d);
        float point[4] = {A.eye[0] - d[0] * 100, A.eye[1] - d[1] * 100, A.eye[2] - d[2] * 100, 1},
              clip[4];
        m4_transform(clip, A.viewproj, point);
        if (clip[3] > 1e-4f) {
            sun_uv[0] = clip[0] / clip[3] * 0.5f + 0.5f;
            sun_uv[1] = clip[1] / clip[3] * 0.5f + 0.5f;
            float outside = fmaxf(fabsf(sun_uv[0] - 0.5f), fabsf(sun_uv[1] - 0.5f)) - 0.5f;
            visible = fminf(fmaxf(1 - outside / 0.6f, 0), 1);
        }
        rays = visible > 0;
    }
    if (rays) {
        float mask[4] = {0, 0, 0, 24};
        pass(P.rays_mask, &P.rays[0], tw, th, mask, 1);
        pass_draw();
        bind_unit(0, P.rays[0].texture);
        float length = fminf(fmaxf(fx[FX_RAYS_LENGTH], 0.05f), 1.5f);
        float decay = fminf(fmaxf(fx[FX_RAYS_DECAY], 0.8f), 1.0f);
        float params[8] = {sun_uv[0], sun_uv[1], fx[FX_RAYS] * visible, decay, length, 0, 0, 0};
        pass(P.rays_program, &P.rays[1], hw, hh, params, 2);
        pass_draw();
        bind_unit(0, P.scene.texture);
    }
    /* The scene with what was gathered. */
    bind_unit(2, ao ? P.ao.texture : white());
    bind_unit(3, volume ? P.volume.texture : white());
    bind_unit(4, rays ? P.rays[1].texture : white());
    bool sky_haze = fx[FX_HAZE_COLOR] < 0 && ap_sky_on();
    float combine[12] = {ao ? fminf(fx[FX_AO], 1) : 0,
                         fmaxf(fx[FX_HAZE], 0),
                         fmaxf(fx[FX_HAZE_FALLOFF], 0),
                         fx[FX_HAZE_BASE],
                         fmaxf(fx[FX_HAZE_COLOR], 0),
                         fmaxf(fx[FX_HAZE_COLOR + 1], 0),
                         fmaxf(fx[FX_HAZE_COLOR + 2], 0),
                         sky_haze ? 1.0f : 0.0f,
                         volume ? 1.0f : 0.0f,
                         rays ? 1.0f : 0.0f,
                         0,
                         0};
    if (fx[FX_HAZE_COLOR] < 0 && !ap_sky_on())
        for (int i = 0; i < 3; i++)
            combine[4 + i] = to_linear(A.fog_color[i]);
    pass(P.combine, &P.hdr[0], hw, hh, combine, 3);
    sky_upload(P.combine_sky);
    pass_draw();
    int current = 0;
    if (fx[FX_DOF] > 0) {
        bind_unit(0, P.hdr[0].texture);
        float params[4] = {fx[FX_DOF], fx[FX_FOCUS], fmaxf(fx[FX_FOCUS_RANGE], 0.01f), 0};
        pass(P.dof, &P.hdr[1], tw, th, params, 1);
        pass_draw();
        current = 1;
    }
    /* Bloom: down the levels, then back up, adding each to the one above. */
    bool bloom = fx[FX_BLOOM] > 0 && P.bloom_levels > 0;
    if (bloom) {
        for (int i = 0; i < P.bloom_levels; i++) {
            const Target *from = i == 0 ? &P.hdr[current] : &P.bloom[i - 1];
            bind_unit(0, from->texture);
            float threshold = fmaxf(fx[FX_BLOOM_THRESHOLD], 0);
            float params[4] = {threshold, fmaxf(threshold * 0.5f, 0.05f), i == 0 ? 1.0f : 0.0f, 0};
            pass(P.down, &P.bloom[i], 1.0f / from->width, 1.0f / from->height, params, 1);
            pass_draw();
        }
        glEnable_(GL_BLEND);
        glBlendFuncSeparate_(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
        for (int i = P.bloom_levels - 1; i > 0; i--) {
            bind_unit(0, P.bloom[i].texture);
            float params[4] = {fmaxf(fx[FX_BLOOM_SPREAD], 0.1f), 0, 0, 0};
            pass(P.up, &P.bloom[i - 1], 1.0f / P.bloom[i].width, 1.0f / P.bloom[i].height, params, 1);
            pass_draw();
        }
        glDisable_(GL_BLEND);
    }
    /* The eye adapts to how bright the scene is. */
    bool adapting = fx[FX_AUTO_EXPOSURE] > 0;
    if (adapting) {
        int next = 1 - P.adapted_index;
        bind_unit(0, P.hdr[current].texture);
        bind_unit(2, P.adapted[P.adapted_index].texture);
        float params[4] = {fmaxf(fx[FX_ADAPTATION], 0.01f), (float)A.delta, 0.5f, 4.0f};
        pass(P.adapt, &P.adapted[next], tw, th, params, 1);
        pass_draw();
        P.adapted_index = next;
    }
    /* Light to color. */
    bind_unit(0, P.hdr[current].texture);
    bind_unit(2, bloom ? P.bloom[0].texture : white());
    bind_unit(3, adapting ? P.adapted[P.adapted_index].texture : white());
    float tone[16] = {fmaxf(fx[FX_EXPOSURE], 0),
                      bloom ? fx[FX_BLOOM] : 0,
                      fx[FX_TONEMAP],
                      fx[FX_CONTRAST],
                      fx[FX_SATURATION],
                      fx[FX_VIBRANCE],
                      fx[FX_WARMTH],
                      fx[FX_SPLIT],
                      fx[FX_SHADOW_TINT],
                      fx[FX_SHADOW_TINT + 1],
                      fx[FX_SHADOW_TINT + 2],
                      adapting ? fminf(fx[FX_AUTO_EXPOSURE], 1) : 0,
                      fx[FX_HIGHLIGHT_TINT],
                      fx[FX_HIGHLIGHT_TINT + 1],
                      fx[FX_HIGHLIGHT_TINT + 2],
                      0};
    pass(P.tone, &P.ldr, tw, th, tone, 4);
    pass_draw();
    /* Onto the target. */
    set_target();
    bind_unit(0, P.ldr.texture);
    float last[8] = {fx[FX_FXAA], fx[FX_VIGNETTE], fx[FX_GRAIN], fx[FX_ABERRATION], fx[FX_SHARPEN],
                     0, 0, 0};
    pass(P.final, NULL, tw, th, last, 2);
    pass_draw();
    glBindVertexArray_(0);
    for (int i = 5; i >= 0; i--)
        bind_unit(i, 0);
    glDepthMask_(GL_TRUE);
    glEnable_(GL_BLEND);
    use_blend(A.blend);
}
static void passes_close(void);
static void post_close(void) {
    passes_close();
    post_release();
    GLuint programs[] = {P.sky,  P.ssao, P.volume_program, P.rays_mask, P.rays_program, P.combine,
                         P.dof,  P.down, P.up,             P.tone,      P.final,        P.adapt};
    for (int i = 0; i < 12; i++)
        if (programs[i])
            glDeleteProgram_(programs[i]);
    if (P.vao)
        glDeleteVertexArrays_(1, &P.vao);
    memset(&P, 0, sizeof P);
    memset(sky_values, 0, sizeof sky_values);
}
/* A placement matrix, column-major, as vecmath's Mat4 holds it. */
typedef struct {
    double m[16];
} ApMatrix;
static void matrix_floats(float *out, const ApMatrix *m) {
    for (int i = 0; i < 16; i++)
        out[i] = (float)m->m[i];
}

/* --- Buffers and passes: post-processing written by the program ---------------------------- */
/* With capture on (ap_capture), 3D drawing lands in a picture of the light, a depth texture,
   and the surface info, and end_3d leaves them there. Passes are full-target triangles running
   a fragment program that defines `vec4 pass(vec2 uv)`; they read the captured scene and up to
   eight inputs (buffers, textures), and write into a buffer or onto the current target. Vernier
   is built on these. */
#define AP_MAX_BUFFERS 128
#define AP_MAX_PASSES 128
#define AP_PASS_INPUTS 8
enum { INPUT_NONE, INPUT_BUFFER, INPUT_TEXTURE, INPUT_SCENE, INPUT_DEPTH, INPUT_INFO };
static struct {
    bool used, mipmaps;
    int format;
    bool linear;
    Target target;
} buffers[AP_MAX_BUFFERS];
static struct {
    bool used;
    GLuint program;
    GLint sky[S_COUNT];
    int input_kind[AP_PASS_INPUTS];
    long input_id[AP_PASS_INPUTS];
} passes[AP_MAX_PASSES];

void ap_capture(bool on) {
    P.capture = on;
}
bool ap_capturing(void) {
    return P.capture;
}
/* Whether the scene was captured since the window opened (and is the current size). */
bool ap_captured(void) {
    return P.captured && P.width > 0;
}
long ap_scene_width(void) {
    return P.width;
}
long ap_scene_height(void) {
    return P.height;
}
/* What 3D drawing marks its surfaces with from now on (0 to 255; 0 is unmarked). */
void ap_mark(long id) {
    if (A.in3d)
        flush3();
    A.mark = (float)(id < 0 ? 0 : id > 255 ? 255 : id);
}
long ap_current_mark(void) {
    return (long)A.mark;
}

static bool buffer_ok(long id) {
    return id > 0 && id < AP_MAX_BUFFERS && buffers[id].used;
}
static void buffer_build(long id, int width, int height) {
    Target *t = &buffers[id].target;
    static const GLint formats[3] = {AP_RGBA8, AP_RGBA16F, 0x8814 /* GL_RGBA32F */};
    static const GLenum types[3] = {GL_UNSIGNED_BYTE, AP_HALF_FLOAT, GL_FLOAT};
    int f = buffers[id].format;
    target_make(t, width, height, formats[f], types[f]);
    GLint filter = buffers[id].linear ? GL_LINEAR : GL_NEAREST;
    glBindTexture_(GL_TEXTURE_2D, t->texture);
    if (buffers[id].mipmaps) {
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                         buffers[id].linear ? 0x2703 /* LINEAR_MIPMAP_LINEAR */
                                            : 0x2700 /* NEAREST_MIPMAP_NEAREST */);
        glGenerateMipmap_(GL_TEXTURE_2D);
    } else
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glClearColor_(0, 0, 0, 0);
    glClear_(GL_COLOR_BUFFER_BIT);
    glBindTexture_(GL_TEXTURE_2D, 0);
}
/* A picture passes write and read: format 0 is 8 bits a channel, 1 half floats (light
   brighter than white), 2 full floats. */
long ap_buffer_create(long width, long height, long format, bool linear, bool mipmaps) {
    if (!ready())
        return 0;
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        fail("buffer size must be between 1 and 16384");
        return 0;
    }
    long slot = 0;
    for (long i = 1; i < AP_MAX_BUFFERS && !slot; i++)
        if (!buffers[i].used)
            slot = i;
    if (!slot) {
        fail("too many buffers (%d)", AP_MAX_BUFFERS - 1);
        return 0;
    }
    flush();
    buffers[slot].used = true;
    buffers[slot].format = format < 0 ? 0 : format > 2 ? 2 : (int)format;
    buffers[slot].linear = linear;
    buffers[slot].mipmaps = mipmaps;
    buffer_build(slot, (int)width, (int)height);
    bool complete = glCheckFramebufferStatus_(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    set_target();
    if (!complete) {
        fail("the graphics driver rejected a %ldx%ld buffer", width, height);
        target_free(&buffers[slot].target);
        buffers[slot].used = false;
        return 0;
    }
    return slot;
}
/* Changes a buffer's size (its contents are cleared). */
void ap_buffer_resize(long id, long width, long height) {
    if (!buffer_ok(id) || width <= 0 || height <= 0)
        return;
    Target *t = &buffers[id].target;
    if (t->width == width && t->height == height)
        return;
    flush();
    buffer_build(id, (int)width, (int)height);
    set_target();
}
long ap_buffer_width(long id) {
    return buffer_ok(id) ? buffers[id].target.width : 0;
}
long ap_buffer_height(long id) {
    return buffer_ok(id) ? buffers[id].target.height : 0;
}
void ap_buffer_clear(long id, double r, double g, double b, double a) {
    if (!buffer_ok(id))
        return;
    flush();
    glBindFramebuffer_(GL_FRAMEBUFFER, buffers[id].target.fbo);
    glClearColor_((float)r, (float)g, (float)b, (float)a);
    glClear_(GL_COLOR_BUFFER_BIT);
    set_target();
}
/* Makes the smaller versions of a mipmapped buffer from what was written to it. */
void ap_buffer_mipmaps(long id) {
    if (!buffer_ok(id) || !buffers[id].mipmaps)
        return;
    glBindTexture_(GL_TEXTURE_2D, buffers[id].target.texture);
    glGenerateMipmap_(GL_TEXTURE_2D);
    glBindTexture_(GL_TEXTURE_2D, 0);
}
/* One channel (0 to 3) of a texel, read back from the graphics card (slow: for tests, and for
   small results such as a 1x1 buffer). */
double ap_buffer_pixel(long id, long x, long y, long channel) {
    if (!buffer_ok(id))
        return 0;
    Target *t = &buffers[id].target;
    if (x < 0 || y < 0 || x >= t->width || y >= t->height)
        return 0;
    flush();
    float texel[4] = {0, 0, 0, 0};
    glBindFramebuffer_(GL_FRAMEBUFFER, t->fbo);
    glReadPixels_((GLint)x, (GLint)y, 1, 1, GL_RGBA, GL_FLOAT, texel);
    set_target();
    return texel[channel < 0 ? 0 : channel > 3 ? 3 : channel];
}
void ap_buffer_free(long id) {
    if (!buffer_ok(id))
        return;
    target_free(&buffers[id].target);
    memset(&buffers[id], 0, sizeof buffers[id]);
    for (int p = 0; p < AP_MAX_PASSES; p++)
        for (int i = 0; i < AP_PASS_INPUTS; i++)
            if (passes[p].input_kind[i] == INPUT_BUFFER && passes[p].input_id[i] == id)
                passes[p].input_kind[i] = INPUT_NONE;
}

/* What every pass has: the captured scene, the camera, the sun, the sky, and helpers. */
static const char *pass_head =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "uniform sampler2D u_scene;\n"
    "uniform sampler2D u_depth;\n"
    "uniform sampler2D u_info;\n"
    "uniform sampler2DShadow u_shadow_map;\n"
    "uniform sampler2D u_input0, u_input1, u_input2, u_input3, u_input4, u_input5, u_input6, u_input7;\n"
    "uniform vec2 u_resolution;\n"
    "uniform vec2 u_texel;\n"
    "uniform vec2 u_scene_size;\n"
    "uniform vec2 u_scene_texel;\n"
    "uniform float u_time;\n"
    "uniform float u_delta;\n"
    "uniform int u_frame;\n"
    "uniform mat4 u_inverse;\n"
    "uniform mat4 u_viewproj;\n"
    "uniform mat4 u_previous_viewproj;\n"
    "uniform mat4 u_view;\n"
    "uniform mat4 u_projection;\n"
    "uniform mat4 u_light_viewproj;\n"
    "uniform vec3 u_eye;\n"
    "uniform vec3 u_previous_eye;\n"
    "uniform float u_near;\n"
    "uniform float u_far;\n"
    "uniform int u_perspective;\n"
    "uniform vec3 u_toward_sun;\n"
    "uniform vec3 u_sun_light;\n"
    "uniform vec3 u_ambient_light;\n"
    "uniform int u_shadows;\n"
    "uniform vec2 u_shadow_texel;\n"
    "uniform vec3 u_fog_light;\n";
static const char *pass_helpers =
    "const float PI = 3.14159265359;\n"
    "float luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }\n"
    "float ign(vec2 pixel) { return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }\n"
    "float hash12(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }\n"
    "vec2 hash22(vec2 p) { vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return fract((q.xx + q.yz) * q.zy); }\n"
    "float depth_at(vec2 uv) { return texture(u_depth, uv).r; }\n"
    "bool sky_at(vec2 uv) { return texture(u_depth, uv).r >= 1.0; }\n"
    "vec3 world_at(vec2 uv, float depth) {\n"
    "    vec4 p = u_inverse * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);\n"
    "    return p.xyz / p.w;\n"
    "}\n"
    "vec3 world_at(vec2 uv) { return world_at(uv, depth_at(uv)); }\n"
    "vec3 ray_at(vec2 uv) { return normalize(world_at(uv, 1.0) - world_at(uv, 0.0)); }\n"
    "/* Distance along the view direction (not to the eye), for a depth texel. */\n"
    "float linear_depth(float depth) {\n"
    "    float z = depth * 2.0 - 1.0;\n"
    "    if (u_perspective != 0) return 2.0 * u_near * u_far / (u_far + u_near - z * (u_far - u_near));\n"
    "    return u_near + depth * (u_far - u_near);\n"
    "}\n"
    "float view_depth(vec2 uv) { return linear_depth(depth_at(uv)); }\n"
    "/* Distance from the eye to what the pixel shows (the far plane for sky). */\n"
    "float distance_at(vec2 uv) {\n"
    "    float d = depth_at(uv);\n"
    "    if (d >= 1.0) return u_far;\n"
    "    return length(world_at(uv, d) - u_eye);\n"
    "}\n"
    "vec4 info_at(vec2 uv) { return texture(u_info, uv); }\n"
    "vec3 normal_at(vec2 uv) {\n"
    "    vec2 e = texture(u_info, uv).yz;\n"
    "    if (dot(e, e) == 0.0 && sky_at(uv)) return -ray_at(uv);\n"
    "    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));\n"
    "    float t = max(-n.z, 0.0);\n"
    "    n.x += n.x >= 0.0 ? -t : t;\n"
    "    n.y += n.y >= 0.0 ? -t : t;\n"
    "    return normalize(n);\n"
    "}\n"
    "int mark_at(vec2 uv) { return int(texture(u_info, uv).x + 0.5) / 4; }\n"
    "float metal_at(vec2 uv) { return float(int(texture(u_info, uv).x + 0.5) % 4) / 3.0; }\n"
    "float rough_at(vec2 uv) { float r = texture(u_info, uv).w; return r > 0.0 ? r : 1.0; }\n"
    "/* Where a world point appears: uv in xy, the depth texel's value in z (outside 0 to 1 when\n"
    "   off screen or behind the eye). */\n"
    "vec3 project(vec3 world) {\n"
    "    vec4 c = u_viewproj * vec4(world, 1.0);\n"
    "    if (c.w <= 1e-5) return vec3(-1.0);\n"
    "    return c.xyz / c.w * 0.5 + 0.5;\n"
    "}\n"
    "/* Where the surface at uv was on the screen the frame before (the camera's motion). */\n"
    "vec2 previous_uv(vec2 uv) {\n"
    "    vec4 c = u_previous_viewproj * vec4(world_at(uv), 1.0);\n"
    "    return c.w > 1e-5 ? c.xy / c.w * 0.5 + 0.5 : uv;\n"
    "}\n"
    "/* Sunlight reaching a world point, 0 to 1, through the shadow map. */\n"
    "float sunlit_at(vec3 world) {\n"
    "    if (u_shadows == 0) return 1.0;\n"
    "    vec4 c = u_light_viewproj * vec4(world, 1.0);\n"
    "    vec3 p = c.xyz / c.w * 0.5 + 0.5;\n"
    "    if (p.x <= 0.0 || p.x >= 1.0 || p.y <= 0.0 || p.y >= 1.0 || p.z >= 1.0) return 1.0;\n"
    "    return texture(u_shadow_map, vec3(p.xy, p.z - 0.001));\n"
    "}\n"
    "vec3 sky_at_direction(vec3 d, bool clouds, bool discs) { return u_sky != 0 ? sky_color(d, clouds, discs) : u_fog_light; }\n";
static const char *pass_main = "\nvoid main() { o_color = pass(v_uv); }\n";

static bool pass_ok(long id) {
    return id > 0 && id < AP_MAX_PASSES && passes[id].used;
}
/* Builds a pass from GLSL defining `vec4 pass(vec2 uv)`; 0 (and an error) if it does not
   compile. */
long ap_pass_create(const char *source) {
    if (!ready() || !post_build())
        return 0;
    long slot = 0;
    for (long i = 1; i < AP_MAX_PASSES && !slot; i++)
        if (!passes[i].used)
            slot = i;
    if (!slot) {
        fail("too many passes (%d)", AP_MAX_PASSES - 1);
        return 0;
    }
    char log[4096] = "";
    const char *vertex[] = {fullscreen_source};
    const char *fragment[] = {pass_head, sky_source, pass_helpers, source, pass_main};
    GLuint built = program(vertex, 1, fragment, 5, log, sizeof log);
    if (!built) {
        fail("pass shader error: %s", log);
        return 0;
    }
    memset(&passes[slot], 0, sizeof passes[slot]);
    passes[slot].used = true;
    passes[slot].program = built;
    lookup_sky(built, passes[slot].sky);
    return slot;
}
static GLint pass_uniform(long id, const char *name) {
    if (!pass_ok(id))
        return -1;
    glUseProgram_(passes[id].program);
    return glGetUniformLocation_(passes[id].program, name);
}
/* Sets a float, vec2, vec3, or vec4 uniform by its number of components. */
void ap_pass_set(long id, const char *name, long components, double x, double y, double z,
                 double w) {
    GLint location = pass_uniform(id, name);
    if (location < 0)
        return;
    if (components <= 1)
        glUniform1f_(location, (float)x);
    else if (components == 2)
        glUniform2f_(location, (float)x, (float)y);
    else if (components == 3)
        glUniform3f_(location, (float)x, (float)y, (float)z);
    else
        glUniform4f_(location, (float)x, (float)y, (float)z, (float)w);
}
void ap_pass_set_int(long id, const char *name, long value) {
    GLint location = pass_uniform(id, name);
    if (location >= 0)
        glUniform1i_(location, (GLint)value);
}
/* An array uniform of floats, vec2s, vec3s, or vec4s (`components` each) from `count` numbers. */
void ap_pass_set_array(long id, const char *name, long components, const double *values,
                       long count) {
    GLint location = pass_uniform(id, name);
    if (location < 0 || !values || count <= 0)
        return;
    if (components < 1)
        components = 1;
    if (components > 4)
        components = 4;
    long items = count / components;
    if (items <= 0)
        return;
    float *f = malloc(sizeof(float) * (size_t)(items * components));
    for (long i = 0; i < items * components; i++)
        f[i] = (float)values[i];
    if (components == 1)
        glUniform1fv_(location, (GLsizei)items, f);
    else if (components == 2)
        glUniform2fv_(location, (GLsizei)items, f);
    else if (components == 3)
        glUniform3fv_(location, (GLsizei)items, f);
    else
        glUniform4fv_(location, (GLsizei)items, f);
    free(f);
}
void ap_pass_set_matrix(long id, const char *name, ApMatrix value) {
    GLint location = pass_uniform(id, name);
    if (location < 0)
        return;
    float m[16];
    matrix_floats(m, &value);
    glUniformMatrix4fv_(location, 1, GL_FALSE, m);
}
/* What u_input<slot> reads: a buffer, a texture, the captured scene, its depth, or its
   surface info (kinds 1 to 5; 0 is plain white). */
void ap_pass_input(long id, long slot, long kind, long handle) {
    if (!pass_ok(id) || slot < 0 || slot >= AP_PASS_INPUTS)
        return;
    passes[id].input_kind[slot] = (int)(kind < 0 || kind > INPUT_INFO ? INPUT_NONE : kind);
    passes[id].input_id[slot] = handle;
}
static GLuint input_texture(int kind, long handle) {
    switch (kind) {
    case INPUT_BUFFER:
        return buffer_ok(handle) ? buffers[handle].target.texture : white();
    case INPUT_TEXTURE: {
        Texture *t = texture_of(handle);
        return t ? t->id : white();
    }
    case INPUT_SCENE:
        return P.scene.texture ? P.scene.texture : white();
    case INPUT_DEPTH:
        return P.depth ? P.depth : white();
    case INPUT_INFO:
        return P.info ? P.info : white();
    }
    return white();
}
/* Runs a pass over all of a buffer, or (with buffer 0) over the current target: blend 0
   replaces what is there, 1 adds to it, 2 mixes by alpha, 3 multiplies. */
void ap_pass_run(long id, long buffer, long blend) {
    if (!ready())
        return;
    if (!pass_ok(id)) {
        fail("running a pass that does not exist (or was freed)");
        return;
    }
    if (A.in3d) {
        fail("passes run outside 3D drawing: call ap.end_3d first");
        return;
    }
    if (buffer != 0 && !buffer_ok(buffer)) {
        fail("a pass writing to a buffer that does not exist (or was freed)");
        return;
    }
    for (int i = 0; i < AP_PASS_INPUTS; i++)
        if (buffer && passes[id].input_kind[i] == INPUT_BUFFER && passes[id].input_id[i] == buffer) {
            fail("a pass cannot read the buffer it writes to; use two buffers in turn");
            return;
        }
    flush();
    float out_w, out_h;
    if (buffer) {
        Target *t = &buffers[buffer].target;
        glBindFramebuffer_(GL_FRAMEBUFFER, t->fbo);
        glViewport_(0, 0, t->width, t->height);
        out_w = (float)t->width, out_h = (float)t->height;
    } else {
        set_target();
        out_w = (float)A.view_w, out_h = (float)A.view_h;
    }
    glDisable_(GL_DEPTH_TEST);
    glDisable_(GL_CULL_FACE);
    glDepthMask_(GL_FALSE);
    glPolygonMode_(GL_FRONT_AND_BACK, GL_FILL);
    if (blend == 0)
        glDisable_(GL_BLEND);
    else {
        glEnable_(GL_BLEND);
        if (blend == 1)
            glBlendFuncSeparate_(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
        else if (blend == 3)
            glBlendFuncSeparate_(GL_DST_COLOR, GL_ZERO, GL_DST_ALPHA, GL_ZERO);
        else
            glBlendFuncSeparate_(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                                 GL_ONE_MINUS_SRC_ALPHA);
    }
    GLuint program = passes[id].program;
    glUseProgram_(program);
#define AP_PASS_U(name) glGetUniformLocation_(program, name)
    static const char *samplers[] = {"u_scene",  "u_depth",  "u_info",   "u_shadow_map",
                                     "u_input0", "u_input1", "u_input2", "u_input3",
                                     "u_input4", "u_input5", "u_input6", "u_input7"};
    for (int i = 0; i < 12; i++)
        glUniform1i_(AP_PASS_U(samplers[i]), i);
    bind_unit(0, P.scene.texture ? P.scene.texture : white());
    bind_unit(1, P.depth ? P.depth : white());
    bind_unit(2, P.info ? P.info : white());
    bool shadowed = A.shadows && A.shadow_ready;
    bind_unit(3, shadowed ? A.shadow_depth : 0);
    for (int i = 0; i < AP_PASS_INPUTS; i++)
        bind_unit(4 + i, input_texture(passes[id].input_kind[i], passes[id].input_id[i]));
    glUniform2f_(AP_PASS_U("u_resolution"), out_w, out_h);
    glUniform2f_(AP_PASS_U("u_texel"), 1.0f / out_w, 1.0f / out_h);
    float sw = P.width > 0 ? (float)P.width : out_w, sh = P.height > 0 ? (float)P.height : out_h;
    glUniform2f_(AP_PASS_U("u_scene_size"), sw, sh);
    glUniform2f_(AP_PASS_U("u_scene_texel"), 1.0f / sw, 1.0f / sh);
    glUniform1f_(AP_PASS_U("u_time"), (float)A.time);
    glUniform1f_(AP_PASS_U("u_delta"), (float)A.delta);
    glUniform1i_(AP_PASS_U("u_frame"), (GLint)(A.frames & 0x7fffffff));
    glUniformMatrix4fv_(AP_PASS_U("u_inverse"), 1, GL_FALSE, P.inverse);
    glUniformMatrix4fv_(AP_PASS_U("u_viewproj"), 1, GL_FALSE, P.current_viewproj);
    glUniformMatrix4fv_(AP_PASS_U("u_previous_viewproj"), 1, GL_FALSE, P.previous_viewproj);
    glUniformMatrix4fv_(AP_PASS_U("u_view"), 1, GL_FALSE, P.view);
    glUniformMatrix4fv_(AP_PASS_U("u_projection"), 1, GL_FALSE, P.projection);
    glUniformMatrix4fv_(AP_PASS_U("u_light_viewproj"), 1, GL_FALSE, A.shadow_viewproj);
    glUniform3fv_(AP_PASS_U("u_eye"), 1, P.current_eye);
    glUniform3fv_(AP_PASS_U("u_previous_eye"), 1, P.previous_eye);
    glUniform1f_(AP_PASS_U("u_near"), P.near);
    glUniform1f_(AP_PASS_U("u_far"), P.far);
    glUniform1i_(AP_PASS_U("u_perspective"), P.perspective);
    float toward[3] = {-A.sun_direction[0], -A.sun_direction[1], -A.sun_direction[2]};
    v3_normalize(toward);
    glUniform3fv_(AP_PASS_U("u_toward_sun"), 1, toward);
    float light[3], ambient[3], fog[3];
    for (int i = 0; i < 3; i++) {
        light[i] = to_linear(A.sun_color[i]) * A.sun_strength;
        ambient[i] = to_linear(A.ambient[i]);
        fog[i] = to_linear(A.fog_color[i]);
    }
    glUniform3fv_(AP_PASS_U("u_sun_light"), 1, light);
    glUniform3fv_(AP_PASS_U("u_ambient_light"), 1, ambient);
    glUniform3fv_(AP_PASS_U("u_fog_light"), 1, fog);
    glUniform1i_(AP_PASS_U("u_shadows"), shadowed);
    glUniform2f_(AP_PASS_U("u_shadow_texel"), 1.0f / (A.shadow_size > 0 ? A.shadow_size : 1),
                 1.0f / (A.shadow_size > 0 ? A.shadow_size : 1));
    sky_upload(passes[id].sky);
#undef AP_PASS_U
    pass_draw();
    glBindVertexArray_(0);
    for (int i = 11; i >= 0; i--)
        bind_unit(i, 0);
    glDepthMask_(GL_TRUE);
    glEnable_(GL_BLEND);
    use_blend(A.blend);
    if (buffer)
        set_target();
}
void ap_pass_free(long id) {
    if (!pass_ok(id))
        return;
    glDeleteProgram_(passes[id].program);
    memset(&passes[id], 0, sizeof passes[id]);
}
static void passes_close(void) {
    for (long i = 1; i < AP_MAX_PASSES; i++)
        if (passes[i].used)
            ap_pass_free(i);
    for (long i = 1; i < AP_MAX_BUFFERS; i++)
        if (buffers[i].used)
            ap_buffer_free(i);
}

/* How bright the sun is, times its color (1 as given; more for strong daylight with effects). */
void ap_sun_strength(double strength) {
    A.sun_strength = (float)fmax(strength, 0);
}
/* How far shadows blur at their edges, in shadow-map texels (1.5 by default). */
void ap_shadow_softness(double texels) {
    A.shadow_soft = (float)fmin(fmax(texels, 0), 16);
}

/* Built-in shapes, centered on the origin. */
static void face(const float *origin, const float *across, const float *up, const float *normal,
                 float tiles_u, float tiles_v) {
    long base = A.build_vertex_count;
    for (int i = 0; i < 4; i++) {
        float s = (i == 1 || i == 2) ? 1.0f : 0.0f, t = i >= 2 ? 1.0f : 0.0f;
        ap_mesh_vertex(origin[0] + across[0] * s + up[0] * t, origin[1] + across[1] * s + up[1] * t,
                       origin[2] + across[2] * s + up[2] * t, normal[0], normal[1], normal[2],
                       s * tiles_u, (1 - t) * tiles_v);
    }
    ap_mesh_triangle(base, base + 1, base + 2);
    ap_mesh_triangle(base, base + 2, base + 3);
}
long ap_mesh_cube(double width, double height, double depth) {
    float w = (float)width / 2, h = (float)height / 2, d = (float)depth / 2;
    ap_mesh_begin();
    float faces[6][12] = {
        {-w, -h, d, 2 * w, 0, 0, 0, 2 * h, 0, 0, 0, 1},    /* front (+z) */
        {w, -h, -d, -2 * w, 0, 0, 0, 2 * h, 0, 0, 0, -1},  /* back */
        {w, -h, d, 0, 0, -2 * d, 0, 2 * h, 0, 1, 0, 0},    /* right */
        {-w, -h, -d, 0, 0, 2 * d, 0, 2 * h, 0, -1, 0, 0},  /* left */
        {-w, h, d, 2 * w, 0, 0, 0, 0, -2 * d, 0, 1, 0},    /* top */
        {-w, -h, -d, 2 * w, 0, 0, 0, 0, 2 * d, 0, -1, 0}}; /* bottom */
    for (int i = 0; i < 6; i++)
        face(faces[i], faces[i] + 3, faces[i] + 6, faces[i] + 9, 1, 1);
    return ap_mesh_end();
}
/* A flat rectangle on the ground facing up; the texture repeats `tiles` times across it. */
long ap_mesh_plane(double width, double depth, double tiles) {
    float w = (float)width / 2, d = (float)depth / 2;
    float origin[3] = {-w, 0, d}, across[3] = {2 * w, 0, 0}, up[3] = {0, 0, -2 * d};
    float normal[3] = {0, 1, 0};
    ap_mesh_begin();
    face(origin, across, up, normal, (float)tiles, (float)tiles);
    return ap_mesh_end();
}
long ap_mesh_sphere(double radius, long rings, long slices) {
    if (rings < 3)
        rings = 3;
    if (slices < 3)
        slices = 3;
    ap_mesh_begin();
    for (long ring = 0; ring <= rings; ring++) {
        double phi = M_PI * ring / rings, y = cos(phi), band = sin(phi);
        for (long slice = 0; slice <= slices; slice++) {
            double theta = 2 * M_PI * slice / slices;
            double x = band * cos(theta), z = -band * sin(theta);
            ap_mesh_vertex(x * radius, y * radius, z * radius, x, y, z, (double)slice / slices,
                           (double)ring / rings);
        }
    }
    for (long ring = 0; ring < rings; ring++)
        for (long slice = 0; slice < slices; slice++) {
            long a = ring * (slices + 1) + slice, b = a + slices + 1;
            if (ring != 0)
                ap_mesh_triangle(a, b, a + 1);
            if (ring != rings - 1)
                ap_mesh_triangle(a + 1, b, b + 1);
        }
    return ap_mesh_end();
}
/* A cylinder standing on the y axis; a different top radius makes a cone or a frustum. */
long ap_mesh_cylinder(double bottom_radius, double top_radius, double height, long slices) {
    if (slices < 3)
        slices = 3;
    double h = height / 2, slope = (bottom_radius - top_radius) / (height != 0 ? height : 1);
    ap_mesh_begin();
    for (long slice = 0; slice <= slices; slice++) {
        double theta = 2 * M_PI * slice / slices, x = cos(theta), z = -sin(theta);
        double length = sqrt(1 + slope * slope);
        ap_mesh_vertex(x * bottom_radius, -h, z * bottom_radius, x / length, slope / length,
                       z / length, (double)slice / slices, 1);
        ap_mesh_vertex(x * top_radius, h, z * top_radius, x / length, slope / length, z / length,
                       (double)slice / slices, 0);
    }
    for (long slice = 0; slice < slices; slice++) {
        long a = slice * 2;
        ap_mesh_triangle(a, a + 2, a + 1);
        ap_mesh_triangle(a + 1, a + 2, a + 3);
    }
    for (int cap = 0; cap < 2; cap++) {
        double radius = cap ? top_radius : bottom_radius, y = cap ? h : -h, ny = cap ? 1 : -1;
        if (radius <= 0)
            continue;
        long center = ap_mesh_vertex(0, y, 0, 0, ny, 0, 0.5, 0.5);
        for (long slice = 0; slice <= slices; slice++) {
            double theta = 2 * M_PI * slice / slices, x = cos(theta), z = -sin(theta);
            ap_mesh_vertex(x * radius, y, z * radius, 0, ny, 0, x / 2 + 0.5, z / 2 + 0.5);
        }
        for (long slice = 0; slice < slices; slice++) {
            if (cap)
                ap_mesh_triangle(center, center + 1 + slice, center + 2 + slice);
            else
                ap_mesh_triangle(center, center + 2 + slice, center + 1 + slice);
        }
    }
    return ap_mesh_end();
}
/* A capsule around the y axis: a sphere of `top_radius` centered at `top_y` joined smoothly to
   one of `bottom_radius` at `bottom_y` (a rounded limb when they differ). */
long ap_mesh_capsule(double top_radius, double bottom_radius, double top_y, double bottom_y,
                     long slices, long rings) {
    if (slices < 3)
        slices = 3;
    if (rings < 2)
        rings = 2;
    if (top_y < bottom_y) {
        double y = top_y, r = top_radius;
        top_y = bottom_y, top_radius = bottom_radius;
        bottom_y = y, bottom_radius = r;
    }
    double gap = top_y - bottom_y;
    /* where the cone joining the spheres touches them, as a latitude */
    double tangent = gap > fabs(top_radius - bottom_radius)
                         ? asin((top_radius - bottom_radius) / (gap > 0 ? gap : 1))
                         : 0;
    double total = top_y + top_radius - (bottom_y - bottom_radius);
    ap_mesh_begin();
    long rows = 0;
    for (int cap = 0; cap < 2; cap++)
        for (long ring = 0; ring <= rings; ring++, rows++) {
            double from = cap ? tangent : M_PI / 2, to = cap ? -M_PI / 2 : tangent;
            double latitude = from + (to - from) * ring / rings;
            double radius = cap ? bottom_radius : top_radius, center = cap ? bottom_y : top_y;
            double ny = sin(latitude), across = cos(latitude);
            double y = center + ny * radius;
            for (long slice = 0; slice <= slices; slice++) {
                double theta = 2 * M_PI * slice / slices, x = cos(theta), z = -sin(theta);
                ap_mesh_vertex(x * across * radius, y, z * across * radius, x * across, ny,
                               z * across, (double)slice / slices,
                               (top_y + top_radius - y) / (total > 0 ? total : 1));
            }
        }
    long width = slices + 1;
    for (long row = 0; row + 1 < rows; row++)
        for (long slice = 0; slice < slices; slice++) {
            long a = row * width + slice, b = a + width;
            ap_mesh_triangle(a, b, a + 1);
            ap_mesh_triangle(a + 1, b, b + 1);
        }
    return ap_mesh_end();
}
/* Draws a mesh placed by a matrix (after the current 3D transform). */
void ap_mesh_draw_matrix(long id, long texture, long material, ApMatrix placement, long r, long g,
                         long b, long a) {
    if (!in3d())
        return;
    Mesh *mesh = mesh_of(id);
    if (!mesh) {
        fail("drawing a mesh that does not exist (or was freed)");
        return;
    }
    flush3();
    AP_COLOR(color);
    float local[16], model[16];
    matrix_floats(local, &placement);
    m4_multiply(model, A.model[A.model_depth], local);
    Texture *t = texture_of(texture);
    Draw3 d = {model, t ? t->id : white(), color, true, false, false, material_of(material)};
    draw_mesh(mesh, &d, 0);
}
/* A ring around the y axis: `radius` to the middle of the tube, `tube` the tube's radius. */
long ap_mesh_torus(double radius, double tube, long rings, long sides) {
    if (rings < 3)
        rings = 3;
    if (sides < 3)
        sides = 3;
    ap_mesh_begin();
    for (long ring = 0; ring <= rings; ring++) {
        double theta = 2 * M_PI * ring / rings, cx = cos(theta), cz = -sin(theta);
        for (long side = 0; side <= sides; side++) {
            double phi = 2 * M_PI * side / sides, nx = cos(phi) * cx, ny = sin(phi),
                   nz = cos(phi) * cz;
            ap_mesh_vertex(cx * radius + nx * tube, ny * tube, cz * radius + nz * tube, nx, ny, nz,
                           (double)ring / rings, (double)side / sides);
        }
    }
    for (long ring = 0; ring < rings; ring++)
        for (long side = 0; side < sides; side++) {
            long a = ring * (sides + 1) + side, b = a + sides + 1;
            ap_mesh_triangle(a, b, a + 1);
            ap_mesh_triangle(a + 1, b, b + 1);
        }
    return ap_mesh_end();
}
/* Loads a Wavefront OBJ file: positions, texture coordinates, normals, and faces of any
   number of corners. Normals are computed when the file has none. */
long ap_mesh_load(const char *path) {
    if (!ready())
        return 0;
    FILE *file = fopen(path, "rb");
    if (!file) {
        fail("cannot open mesh '%s'", path);
        return 0;
    }
    float *positions = NULL, *uvs = NULL, *normals = NULL;
    int position_count = 0, uv_count = 0, normal_count = 0;
    int position_capacity = 0, uv_capacity = 0, normal_capacity = 0;
    bool had_normals = true, bad = false;
    char line[1024];
    ap_mesh_begin();
#define AP_GROW(array, count, capacity, width)                                                     \
    if ((count) == (capacity)) {                                                                   \
        (capacity) = (capacity) ? (capacity) * 2 : 1024;                                           \
        (array) = realloc((array), (size_t)(capacity) * (width) * sizeof(float));                  \
    }
    while (fgets(line, sizeof line, file)) {
        if (line[0] == 'v' && line[1] == ' ') {
            AP_GROW(positions, position_count, position_capacity, 3);
            float *p = positions + position_count++ * 3;
            p[0] = p[1] = p[2] = 0;
            sscanf(line + 2, "%f %f %f", &p[0], &p[1], &p[2]);
        } else if (line[0] == 'v' && line[1] == 't') {
            AP_GROW(uvs, uv_count, uv_capacity, 2);
            float *p = uvs + uv_count++ * 2;
            p[0] = p[1] = 0;
            sscanf(line + 3, "%f %f", &p[0], &p[1]);
        } else if (line[0] == 'v' && line[1] == 'n') {
            AP_GROW(normals, normal_count, normal_capacity, 3);
            float *p = normals + normal_count++ * 3;
            p[0] = p[1] = p[2] = 0;
            sscanf(line + 3, "%f %f %f", &p[0], &p[1], &p[2]);
        } else if (line[0] == 'f' && line[1] == ' ') {
            long corners[64];
            int count = 0;
            char *cursor = line + 2;
            while (count < 64) {
                while (*cursor == ' ' || *cursor == '\t')
                    cursor++;
                if (!*cursor || *cursor == '\n' || *cursor == '\r')
                    break;
                long v = strtol(cursor, &cursor, 10), vt = 0, vn = 0;
                if (*cursor == '/') {
                    cursor++;
                    if (*cursor != '/')
                        vt = strtol(cursor, &cursor, 10);
                    if (*cursor == '/') {
                        cursor++;
                        vn = strtol(cursor, &cursor, 10);
                    }
                }
                if (v < 0)
                    v += position_count + 1;
                if (vt < 0)
                    vt += uv_count + 1;
                if (vn < 0)
                    vn += normal_count + 1;
                if (v < 1 || v > position_count || vt > uv_count || vn > normal_count) {
                    bad = true;
                    break;
                }
                const float *p = positions + (v - 1) * 3;
                const float *t = vt > 0 ? uvs + (vt - 1) * 2 : NULL;
                const float *n = vn > 0 ? normals + (vn - 1) * 3 : NULL;
                if (!n)
                    had_normals = false;
                corners[count++] = ap_mesh_vertex(p[0], p[1], p[2], n ? n[0] : 0, n ? n[1] : 0,
                                                  n ? n[2] : 0, t ? t[0] : 0, t ? 1 - t[1] : 0);
            }
            for (int i = 1; i + 1 < count; i++)
                ap_mesh_triangle(corners[0], corners[i], corners[i + 1]);
        }
    }
    fclose(file);
    free(positions);
    free(uvs);
    free(normals);
    if (bad || A.build_index_count < 3) {
        fail(bad ? "mesh '%s' has a face that refers to missing data"
                 : "mesh '%s' has no faces",
             path);
        return 0;
    }
    if (!had_normals)
        ap_mesh_smooth();
    return ap_mesh_end();
}

/* --- Sculpting ----------------------------------------------------------------------------- */
#include "sculpt.h"

/* Meshes a shape program (see sculpt.h): `detail` cells along its longest side, creases
   darkened by `occlusion`, sharp edges worn toward a color by `wear`. With `skin`, every
   vertex is weighted to up to four bones: by the bone each solid was tagged with, or (for a
   shape without tags) by the nearest of `segment_count` bone segments of seven numbers each
   (bone, start, end), blending over `blend` units. */
long ap_sculpt_mesh(const double *program, long length, long detail, double occlusion,
                    double wear, long wr, long wg, long wb, bool skin, double blend,
                    const double *segments, long segment_count) {
    if (!ready())
        return 0;
    Sculpt s;
    if (!sc_load(&s, program, length)) {
        sc_free(&s);
        fail("a shape could not be read (its program is damaged)");
        return 0;
    }
    ScOptions o = {(int)detail, (float)occlusion, (float)wear,
                   {channel(wr) / 255.0f, channel(wg) / 255.0f, channel(wb) / 255.0f},
                   (float)blend, segments, (int)segment_count, skin};
    long id = sc_mesh(&s, &o);
    sc_free(&s);
    return id;
}
/* The distance from a point to a shape (negative inside); its color at the nearest surface
   goes to results 0 to 2 (0 to 255). */
double ap_sculpt_distance(const double *program, long length, double x, double y, double z) {
    Sculpt s;
    if (!sc_load(&s, program, length)) {
        sc_free(&s);
        return 1e9;
    }
    float p[3] = {(float)x, (float)y, (float)z}, color[3];
    float d = sc_eval(&s, 0, p, color, NULL);
    for (int c = 0; c < 3; c++)
        A.result[c] = sc_clampf(color[c], 0, 1) * 255;
    sc_free(&s);
    return d;
}
/* A box around a shape: low corner in results 0 to 2, high corner in 3 to 5. */
bool ap_sculpt_bounds(const double *program, long length) {
    Sculpt s;
    bool ok = sc_load(&s, program, length);
    if (ok) {
        float lo[3], hi[3];
        sc_bounds(&s, 0, lo, hi);
        ok = lo[0] <= hi[0] && lo[1] <= hi[1] && lo[2] <= hi[2];
        for (int c = 0; c < 3; c++)
            A.result[c] = lo[c], A.result[3 + c] = hi[c];
    }
    sc_free(&s);
    return ok;
}
double ap_noise(double x, double y, double z, long seed) {
    return sc_noise3((float)x, (float)y, (float)z, (unsigned)seed);
}
double ap_fbm(double x, double y, double z, long octaves, long seed) {
    return sc_fbm3((float)x, (float)y, (float)z, (int)(octaves < 1 ? 1 : octaves > 12 ? 12 : octaves),
                   (unsigned)seed);
}
/* Cellular noise: the distance to the nearest scattered point; the second nearest goes to
   result 0 and a random number for the nearest point's cell to result 1. */
double ap_cells(double x, double y, double z, long seed) {
    float f1, f2, id;
    sc_cells3p((float)x, (float)y, (float)z, (unsigned)seed, 0, 1.0f, &f1, &f2, &id);
    A.result[0] = f2;
    A.result[1] = id;
    return f1;
}
/* A texture that repeats and keeps smaller copies of itself (mipmaps), so it stays calm when
   seen far away or at a glancing angle. */
static int repeating_texture(const unsigned char *rgba, int size) {
    int id = texture_create(rgba, size, size, true);
    if (!id)
        return 0;
    glBindTexture_(GL_TEXTURE_2D, A.textures[id].id);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 0x2703 /* LINEAR_MIPMAP_LINEAR */);
    glGenerateMipmap_(GL_TEXTURE_2D);
    A.batch_texture = 0;
    return id;
}
/* Paints a procedural surface (SF_ kinds in sculpt.h) into three tileable textures, `size`
   pixels square: the color (base, second, and accent colors mixed by the pattern), a normal
   map from its height (`bump` strong), and a metallic-roughness map. Returns the color
   texture; the normal map's id goes to result 0 and the other's to result 1. */
long ap_surface_make(long kind, long size, long period, long seed, long r1, long g1, long b1,
                     long r2, long g2, long b2, long r3, long g3, long b3, double roughness,
                     double metallic, double bump) {
    if (!ready())
        return 0;
    if (kind < 0 || kind >= SF_COUNT) {
        fail("no surface of kind %ld", kind);
        return 0;
    }
    int n = (int)(size < 16 ? 16 : size > 2048 ? 2048 : size);
    int per = (int)(period < 1 ? 1 : period > 64 ? 64 : period);
    float colors[3][3] = {{channel(r1), channel(g1), channel(b1)}, {channel(r2), channel(g2), channel(b2)},
                          {channel(r3), channel(g3), channel(b3)}};
    size_t count = (size_t)n * n;
    float *height = malloc(count * sizeof(float));
    unsigned char *base = malloc(count * 4), *normal = malloc(count * 4), *surface = malloc(count * 4);
    if (!height || !base || !normal || !surface) {
        free(height), free(base), free(normal), free(surface);
        fail("out of memory painting a surface");
        return 0;
    }
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            SfPoint p = sf_point((int)kind, ((float)x + 0.5f) / n, ((float)y + 0.5f) / n, per,
                                 (unsigned)seed, (float)roughness, (float)metallic);
            size_t i = (size_t)y * n + x;
            height[i] = p.height;
            float t = sc_clampf(p.t, 0, 1), a = sc_clampf(p.accent, 0, 1);
            float shade = 0.82f + 0.18f * sc_clampf(p.height, 0, 1); /* low places a little darker */
            for (int c = 0; c < 3; c++) {
                float v = colors[0][c] + (colors[1][c] - colors[0][c]) * t;
                v += (colors[2][c] - v) * a;
                base[i * 4 + c] = (unsigned char)sc_clampf(v * shade + 0.5f, 0, 255);
            }
            base[i * 4 + 3] = 255;
            surface[i * 4] = 255;
            surface[i * 4 + 1] = (unsigned char)(sc_clampf(p.rough, 0.02f, 1) * 255 + 0.5f);
            surface[i * 4 + 2] = (unsigned char)(sc_clampf(p.metal, 0, 1) * 255 + 0.5f);
            surface[i * 4 + 3] = 255;
        }
    /* normals from the slope of the height, wrapping around so the tile repeats seamlessly;
       `bump` is how many texels high a full step of height stands */
    float strength = (float)bump * (float)n / 64.0f;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            float l = height[(size_t)y * n + (x + n - 1) % n], r = height[(size_t)y * n + (x + 1) % n];
            float u = height[(size_t)((y + n - 1) % n) * n + x], d = height[(size_t)((y + 1) % n) * n + x];
            float nx = (l - r) * strength, ny = (u - d) * strength, nz = 1;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            size_t i = ((size_t)y * n + x) * 4;
            normal[i] = (unsigned char)((nx / len * 0.5f + 0.5f) * 255 + 0.5f);
            normal[i + 1] = (unsigned char)((ny / len * 0.5f + 0.5f) * 255 + 0.5f);
            normal[i + 2] = (unsigned char)((nz / len * 0.5f + 0.5f) * 255 + 0.5f);
            normal[i + 3] = 255;
        }
    flush();
    int color_id = repeating_texture(base, n), normal_id = repeating_texture(normal, n),
        surface_id = repeating_texture(surface, n);
    free(height), free(base), free(normal), free(surface);
    A.result[0] = (float)normal_id;
    A.result[1] = (float)surface_id;
    return color_id;
}
/* Whether a material's textures wrap around meshes by position instead of their texture
   coordinates (triplanar mapping): `scale` repeats per unit, 0 turns it off. Sculpted meshes
   have no texture coordinates of their own, so their materials use this. */
void ap_material_triplanar(long id, double scale) {
    Material *m = material_of(id);
    if (m)
        m->triplanar = (float)scale;
}
/* Draws a skinned mesh placed by a matrix, its vertices moved by `count` joint matrices (each
   bone's place now times the inverse of its place when the mesh was bound). */
void ap_mesh_draw_skinned(long id, long material, ApMatrix placement, const ApMatrix *joints,
                          long count, long r, long g, long b, long a) {
    if (!in3d())
        return;
    Mesh *mesh = mesh_of(id);
    if (!mesh) {
        fail("drawing a mesh that does not exist (or was freed)");
        return;
    }
    flush3();
    AP_COLOR(color);
    float local[16], model[16];
    matrix_floats(local, &placement);
    m4_multiply(model, A.model[A.model_depth], local);
    static float floats[AP_MAX_JOINTS * 16];
    int n = (int)(count < 0 ? 0 : count > AP_MAX_JOINTS ? AP_MAX_JOINTS : count);
    for (int j = 0; j < n; j++)
        matrix_floats(floats + j * 16, &joints[j]);
    if (n > 0) {
        glBindTexture_(GL_TEXTURE_2D, A.joint_texture);
        glTexSubImage2D_(GL_TEXTURE_2D, 0, 0, 0, n * 4, 1, GL_RGBA, GL_FLOAT, floats);
    }
    Draw3 d = {model, white(), color, true, false, mesh->skinned && n > 0, material_of(material)};
    draw_mesh(mesh, &d, 0);
}

/* --- Visual effects ------------------------------------------------------------------------ */
/* Particles simulated here and drawn with their own shader (soft where they meet surfaces, lit
   like smoke or glowing like fire, bright enough to bloom, bending the picture behind them),
   ribbons that trail behind moving things, lightning, and the sprites they are drawn with,
   painted procedurally. */

#define VX_MAX_EMITTERS 2048
#define VX_MAX_TRAILS 512
#define VX_KEYS 8
#define VX_TRAIL_POINTS 32
#define VX_TRAIL_SAMPLES 256

/* What ap_vfx_settings takes, in order. */
enum {
    V_SHAPE, /* 0 point, 1 sphere, 2 box, 3 disc (xz), 4 line (x), 5 hemisphere (y up) */
    V_SHAPE_X,
    V_SHAPE_Y,
    V_SHAPE_Z,
    V_SURFACE, /* from the shape's surface (a disc's edge) rather than inside it */
    V_RATE,    /* a second */
    V_PER_UNIT, /* for each unit the emitter moves */
    V_LIMIT,
    V_LIFE_MIN,
    V_LIFE_MAX,
    V_SPEED_MIN,
    V_SPEED_MAX,
    V_DIR_X,
    V_DIR_Y,
    V_DIR_Z,
    V_SPREAD, /* degrees across the cone of directions (360: every way) */
    V_RADIAL, /* outward from the shape's center instead */
    V_INHERIT, /* of the emitter's own velocity */
    V_GRAVITY_X,
    V_GRAVITY_Y,
    V_GRAVITY_Z,
    V_DRAG,
    V_TURBULENCE,
    V_TURBULENCE_SCALE,
    V_TURBULENCE_SPEED,
    V_VORTEX, /* around the emitter's y axis */
    V_ATTRACT, /* toward the emitter (negative: away) */
    V_SIZE_MIN,
    V_SIZE_MAX,
    V_ASPECT, /* width / height */
    V_SPIN_MIN,
    V_SPIN_MAX,
    V_RANDOM_ANGLE,
    V_FACING, /* 0 camera, 1 velocity (stretched), 2 ground, 3 upright, 4 the emitter's plane */
    V_STRETCH,
    V_GLOW, /* 0 blended over, 1 added (light) */
    V_INTENSITY,
    V_LIT,
    V_SOFT,
    V_DISTORT,
    V_JITTER, /* brightness varies between particles */
    V_COLUMNS,
    V_ROWS,
    V_FRAMES,
    V_FRAME_MODE, /* 0 over life, 1 one at random, 2 looping at a rate */
    V_FRAME_RATE,
    V_FLOOR,
    V_FLOOR_Y,
    V_BOUNCE,
    V_FRICTION,
    V_DIE_ON_HIT,
    V_WORLD,
    V_LOCAL,
    V_TRAIL, /* points */
    V_TRAIL_TIME,
    V_TRAIL_WIDTH,
    V_DEATH_EMITTER,
    V_DEATH_COUNT,
    V_HIT_EMITTER,
    V_HIT_COUNT,
    V_SORT,
    V_SEED,
    V_COUNT
};

typedef struct {
    float p[3], v[3];
    float age, life, size, angle, spin, seed, shade, pick;
    float axis[3];
    float trail_clock;
    int trail_count, trail_head;
} VxParticle;

typedef struct {
    bool used, placed;
    float s[V_COUNT];
    float colors[2][VX_KEYS][6];
    int color_keys[2];
    float sizes[VX_KEYS][2];
    int size_keys;
    float matrix[16], previous[16], velocity[3];
    VxParticle *items;
    float *trails;
    int count, capacity, trail_points;
    float carry, travel;
    unsigned rng;
    double time;
    int texture;
} VxEmitter;

typedef struct {
    float x, y, z, u0, v0, u1, v1, r, g, b, a, blend, lx, ly, seed;
} VxVertex;

enum { T_LIFE, T_WIDTH, T_BLADE, T_GLOW, T_INTENSITY, T_LIT, T_SOFT, T_MIN_DISTANCE, T_TAPER,
       T_SMOOTH, T_COUNT };
typedef struct {
    bool used;
    float s[T_COUNT];
    float colors[VX_KEYS][6];
    int color_keys;
    float points[VX_TRAIL_SAMPLES][7]; /* newest first: one edge, the other, age */
    int count;
    int texture;
} VxTrail;

static struct {
    VxEmitter emitters[VX_MAX_EMITTERS];
    VxTrail trails[VX_MAX_TRAILS];
    GLuint program, vao, vbo;
    int vbo_capacity;
    GLint u_viewproj, u_texture, u_depth, u_scene, u_soft, u_near, u_far, u_perspective,
        u_has_depth, u_screen, u_lit, u_ambient, u_sun_direction, u_sun_light, u_light_count,
        u_light_position, u_light_color, u_fog_color, u_fog_range, u_hdr, u_glow, u_distort, u_time,
        u_eye, u_right, u_up, u_sky_top, u_sky_side, u_sky_bottom;
    bool failed;
    VxVertex *verts;
    int vert_count, vert_capacity;
    int *order;
    float *keys;
    int order_capacity;
    /* copies of the scene's depth and light, for soft particles and distortion */
    GLuint depth_fbo, depth_texture, color_fbo, color_texture;
    int copy_w, copy_h;
    long depth_serial, color_serial;
} VX;


/* --- Random numbers ------------------------------------------------------------------------ */
static float vx_random(unsigned *state) {
    unsigned x = *state ? *state : 0x9E3779B9u;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    *state = x;
    return (x >> 8) * (1.0f / 16777216.0f);
}
static float vx_between(unsigned *state, float a, float b) {
    return a + (b - a) * vx_random(state);
}
static void vx_unit(unsigned *state, float *out) {
    float z = vx_random(state) * 2 - 1, a = vx_random(state) * 6.2831853f;
    float r = sqrtf(fmaxf(0, 1 - z * z));
    out[0] = r * cosf(a), out[1] = z, out[2] = r * sinf(a);
}

/* --- Curves -------------------------------------------------------------------------------- */
/* Keys of time, red, green, blue, alpha, and brightness; out gets the last five. */
static void vx_gradient(const float (*keys)[6], int count, float t, float *out) {
    if (count <= 0) {
        out[0] = out[1] = out[2] = out[3] = out[4] = 1;
        return;
    }
    if (t <= keys[0][0] || count == 1) {
        memcpy(out, keys[0] + 1, 5 * sizeof(float));
        return;
    }
    for (int i = 1; i < count; i++)
        if (t <= keys[i][0]) {
            float span = keys[i][0] - keys[i - 1][0];
            float f = span > 1e-6f ? (t - keys[i - 1][0]) / span : 1;
            for (int c = 0; c < 5; c++)
                out[c] = keys[i - 1][c + 1] + (keys[i][c + 1] - keys[i - 1][c + 1]) * f;
            return;
        }
    memcpy(out, keys[count - 1] + 1, 5 * sizeof(float));
}
static float vx_curve(const float (*keys)[2], int count, float t) {
    if (count <= 0)
        return 1;
    if (t <= keys[0][0] || count == 1)
        return keys[0][1];
    for (int i = 1; i < count; i++)
        if (t <= keys[i][0]) {
            float span = keys[i][0] - keys[i - 1][0];
            float f = span > 1e-6f ? (t - keys[i - 1][0]) / span : 1;
            f = f * f * (3 - 2 * f);
            return keys[i - 1][1] + (keys[i][1] - keys[i - 1][1]) * f;
        }
    return keys[count - 1][1];
}
static float vx_linear(float c) {
    return powf(fmaxf(c, 0), 2.2f);
}

/* --- Emitters ------------------------------------------------------------------------------ */
static VxEmitter *vx_emitter(long id) {
    if (id <= 0 || id >= VX_MAX_EMITTERS || !VX.emitters[id].used)
        return NULL;
    return &VX.emitters[id];
}
static void vx_defaults(VxEmitter *e) {
    float *s = e->s;
    memset(s, 0, sizeof e->s);
    s[V_LIMIT] = 1000;
    s[V_LIFE_MIN] = s[V_LIFE_MAX] = 1;
    s[V_SPEED_MIN] = s[V_SPEED_MAX] = 1;
    s[V_DIR_Y] = 1;
    s[V_SPREAD] = 30;
    s[V_TURBULENCE_SCALE] = 1;
    s[V_TURBULENCE_SPEED] = 0.5f;
    s[V_SIZE_MIN] = s[V_SIZE_MAX] = 0.1f;
    s[V_ASPECT] = 1;
    s[V_GLOW] = 1;
    s[V_INTENSITY] = 1;
    s[V_SOFT] = 0.2f;
    s[V_COLUMNS] = s[V_ROWS] = s[V_FRAMES] = 1;
    s[V_TRAIL_WIDTH] = 1;
    s[V_SORT] = 1;
}
long ap_vfx_new(void) {
    for (int i = 1; i < VX_MAX_EMITTERS; i++)
        if (!VX.emitters[i].used) {
            VxEmitter *e = &VX.emitters[i];
            memset(e, 0, sizeof *e);
            e->used = true;
            vx_defaults(e);
            m4_identity(e->matrix);
            m4_identity(e->previous);
            e->rng = 0x2545F491u * (unsigned)(i + 1);
            return i;
        }
    fail("too many particle emitters (%d)", VX_MAX_EMITTERS - 1);
    return 0;
}
void ap_vfx_free(long id) {
    VxEmitter *e = vx_emitter(id);
    if (!e)
        return;
    free(e->items);
    free(e->trails);
    memset(e, 0, sizeof *e);
}
static void vx_reserve(VxEmitter *e, int limit, int trail_points) {
    if (trail_points != e->trail_points) {
        free(e->trails);
        e->trails = NULL;
        e->trail_points = trail_points;
        for (int i = 0; i < e->count; i++)
            e->items[i].trail_count = 0;
        if (trail_points > 0 && e->capacity > 0)
            e->trails = calloc((size_t)e->capacity * trail_points * 3, sizeof(float));
    }
    if (limit <= e->capacity)
        return;
    int capacity = e->capacity ? e->capacity : 64;
    while (capacity < limit)
        capacity *= 2;
    e->items = realloc(e->items, (size_t)capacity * sizeof(VxParticle));
    if (e->trail_points > 0)
        e->trails = realloc(e->trails, (size_t)capacity * e->trail_points * 3 * sizeof(float));
    e->capacity = capacity;
}
void ap_vfx_settings(long id, const double *values, long count) {
    VxEmitter *e = vx_emitter(id);
    if (!e || !values)
        return;
    float seed = e->s[V_SEED];
    for (long i = 0; i < count && i < V_COUNT; i++)
        e->s[i] = (float)values[i];
    if (e->s[V_SEED] != seed && e->s[V_SEED] != 0)
        e->rng = 0x9E3779B9u ^ (unsigned)(e->s[V_SEED] * 7919.0f);
    int limit = (int)fminf(fmaxf(e->s[V_LIMIT], 1), 200000);
    int trail = (int)fminf(fmaxf(e->s[V_TRAIL], 0), VX_TRAIL_POINTS);
    vx_reserve(e, limit, trail);
    if (e->count > limit)
        e->count = limit;
}
/* Colors over a particle's life: `count` keys of time, red, green, blue, alpha (0 to 1, as
   colors are written), and brightness. `which` 1 sets a second gradient: each particle then takes its own
   blend of the two. */
void ap_vfx_colors(long id, long which, const double *values, long count) {
    VxEmitter *e = vx_emitter(id);
    if (!e || !values || which < 0 || which > 1)
        return;
    int keys = (int)(count / 6);
    if (keys > VX_KEYS)
        keys = VX_KEYS;
    for (int k = 0; k < keys; k++)
        for (int c = 0; c < 6; c++)
            e->colors[which][k][c] = (float)values[k * 6 + c];
    e->color_keys[which] = keys;
}
/* Sizes over life, as multipliers: keys of time and size. */
void ap_vfx_sizes(long id, const double *values, long count) {
    VxEmitter *e = vx_emitter(id);
    if (!e || !values)
        return;
    int keys = (int)(count / 2);
    if (keys > VX_KEYS)
        keys = VX_KEYS;
    for (int k = 0; k < keys; k++)
        e->sizes[k][0] = (float)values[k * 2], e->sizes[k][1] = (float)values[k * 2 + 1];
    e->size_keys = keys;
}
void ap_vfx_texture(long id, long texture) {
    VxEmitter *e = vx_emitter(id);
    if (e)
        e->texture = (int)texture;
}
/* Where the emitter is (and which way it faces) now. `jump` moves it without filling the
   way between with particles. */
void ap_vfx_place(long id, ApMatrix m, bool jump, double dt) {
    VxEmitter *e = vx_emitter(id);
    if (!e)
        return;
    float next[16];
    for (int i = 0; i < 16; i++)
        next[i] = (float)m.m[i];
    if (!e->placed || jump) {
        memcpy(e->previous, next, sizeof next);
        e->velocity[0] = e->velocity[1] = e->velocity[2] = 0;
    } else {
        memcpy(e->previous, e->matrix, sizeof next);
        if (dt > 1e-6)
            for (int c = 0; c < 3; c++)
                e->velocity[c] = (next[12 + c] - e->matrix[12 + c]) / (float)dt;
    }
    memcpy(e->matrix, next, sizeof next);
    e->placed = true;
}
static void vx_direction(VxEmitter *e, const float *local, float *out) {
    const float *m = e->matrix;
    for (int c = 0; c < 3; c++)
        out[c] = m[c] * local[0] + m[4 + c] * local[1] + m[8 + c] * local[2];
}
/* A new particle `fraction` of the way from where the emitter was to where it is, already
   `age` seconds old; `at`, when given, is where it starts instead (in the world), moving with
   `base` added to its own velocity. */
static void vx_spawn(VxEmitter *e, float fraction, float age, const float *at, const float *base) {
    int limit = (int)e->s[V_LIMIT];
    if (e->count >= limit || e->count >= e->capacity)
        return;
    const float *s = e->s;
    unsigned *r = &e->rng;
    VxParticle *p = &e->items[e->count++];
    memset(p, 0, sizeof *p);
    float local[3] = {0, 0, 0}, sx = s[V_SHAPE_X], sy = s[V_SHAPE_Y], sz = s[V_SHAPE_Z];
    bool surface = s[V_SURFACE] > 0.5f;
    switch ((int)s[V_SHAPE]) {
    case 1:
    case 5: {
        vx_unit(r, local);
        float k = surface ? 1 : cbrtf(vx_random(r));
        if ((int)s[V_SHAPE] == 5)
            local[1] = fabsf(local[1]);
        local[0] *= sx * k, local[1] *= (sy > 0 ? sy : sx) * k, local[2] *= (sz > 0 ? sz : sx) * k;
        break;
    }
    case 2:
        for (int c = 0; c < 3; c++)
            local[c] = vx_between(r, -1, 1);
        if (surface) {
            int face = (int)(vx_random(r) * 3) % 3;
            local[face] = local[face] < 0 ? -1.0f : 1.0f;
        }
        local[0] *= sx, local[1] *= sy, local[2] *= sz;
        break;
    case 3: {
        float a = vx_random(r) * 6.2831853f, k = surface ? 1 : sqrtf(vx_random(r));
        local[0] = cosf(a) * sx * k, local[2] = sinf(a) * (sz > 0 ? sz : sx) * k;
        local[1] = sy > 0 ? vx_between(r, -sy, sy) : 0;
        break;
    }
    case 4:
        local[0] = vx_between(r, -0.5f, 0.5f) * sx;
        break;
    default:
        break;
    }
    /* direction */
    float dir[3];
    if (s[V_RADIAL] > 0.5f) {
        float len = sqrtf(local[0] * local[0] + local[1] * local[1] + local[2] * local[2]);
        if (len > 1e-5f)
            for (int c = 0; c < 3; c++)
                dir[c] = local[c] / len;
        else
            vx_unit(r, dir);
        if ((int)s[V_SHAPE] == 3 && len > 1e-5f) { /* a disc throws out flat, then up a little */
            dir[1] += vx_between(r, 0, 1) * s[V_SPREAD] / 180.0f;
            float l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            for (int c = 0; c < 3; c++)
                dir[c] /= l;
        }
    } else {
        float axis[3] = {s[V_DIR_X], s[V_DIR_Y], s[V_DIR_Z]};
        float len = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        if (len < 1e-6f)
            axis[1] = 1, len = 1;
        for (int c = 0; c < 3; c++)
            axis[c] /= len;
        float half = fminf(fmaxf(s[V_SPREAD], 0), 360) * 0.5f * 3.14159265f / 180.0f;
        float z = vx_between(r, cosf(half), 1), a = vx_random(r) * 6.2831853f;
        float q = sqrtf(fmaxf(0, 1 - z * z));
        float t1[3], t2[3];
        float helper[3] = {fabsf(axis[1]) < 0.9f ? 0.0f : 1.0f, fabsf(axis[1]) < 0.9f ? 1.0f : 0.0f, 0};
        v3_cross(t1, axis, helper);
        v3_normalize(t1);
        v3_cross(t2, axis, t1);
        for (int c = 0; c < 3; c++)
            dir[c] = axis[c] * z + (t1[c] * cosf(a) + t2[c] * sinf(a)) * q;
    }
    float speed = vx_between(r, s[V_SPEED_MIN], s[V_SPEED_MAX]);
    if (s[V_LOCAL] > 0.5f) {
        memcpy(p->p, local, sizeof local);
        for (int c = 0; c < 3; c++)
            p->v[c] = dir[c] * speed;
    } else {
        float world_dir[3];
        vx_direction(e, dir, world_dir);
        float world[3];
        vx_direction(e, local, world);
        for (int c = 0; c < 3; c++) {
            float origin = at ? at[c]
                              : e->previous[12 + c] + (e->matrix[12 + c] - e->previous[12 + c]) * fraction;
            p->p[c] = origin + world[c];
            p->v[c] = world_dir[c] * speed + e->velocity[c] * s[V_INHERIT] + (base ? base[c] : 0);
        }
    }
    p->life = fmaxf(vx_between(r, s[V_LIFE_MIN], s[V_LIFE_MAX]), 0.001f);
    p->size = vx_between(r, s[V_SIZE_MIN], s[V_SIZE_MAX]);
    p->angle = s[V_RANDOM_ANGLE] > 0.5f ? vx_random(r) * 360 : 0;
    p->spin = vx_between(r, s[V_SPIN_MIN], s[V_SPIN_MAX]);
    p->seed = vx_random(r);
    p->pick = vx_random(r);
    p->shade = 1 + (vx_random(r) * 2 - 1) * s[V_JITTER];
    vx_unit(r, p->axis);
    p->age = age;
    for (int c = 0; c < 3; c++)
        p->p[c] += p->v[c] * age;
}
/* Emits `count` particles now, from the emitter's shape. */
void ap_vfx_emit(long id, long count) {
    VxEmitter *e = vx_emitter(id);
    if (!e)
        return;
    for (long i = 0; i < count; i++)
        vx_spawn(e, 1, 0, NULL, NULL);
}
/* Emits `count` particles at a point in the world (for sub-emitters and hits). */
void ap_vfx_emit_at(long id, long count, double x, double y, double z) {
    VxEmitter *e = vx_emitter(id);
    if (!e)
        return;
    float at[3] = {(float)x, (float)y, (float)z};
    for (long i = 0; i < count; i++)
        vx_spawn(e, 1, 0, at, NULL);
}
void ap_vfx_clear(long id) {
    VxEmitter *e = vx_emitter(id);
    if (e)
        e->count = 0;
}
long ap_vfx_count(long id) {
    VxEmitter *e = vx_emitter(id);
    return e ? e->count : 0;
}
/* Swirling noise that moves without gathering anywhere (the curl of three noises). */
static void vx_curl(float x, float y, float z, unsigned seed, float *out) {
    const float h = 0.15f;
#define VXN(k, a, b, c) sc_noise3p(a, b, c, seed + k * 101u, 0)
    float dz_dy = VXN(2, x, y + h, z) - VXN(2, x, y - h, z);
    float dy_dz = VXN(1, x, y, z + h) - VXN(1, x, y, z - h);
    float dx_dz = VXN(0, x, y, z + h) - VXN(0, x, y, z - h);
    float dz_dx = VXN(2, x + h, y, z) - VXN(2, x - h, y, z);
    float dy_dx = VXN(1, x + h, y, z) - VXN(1, x - h, y, z);
    float dx_dy = VXN(0, x, y + h, z) - VXN(0, x, y - h, z);
#undef VXN
    float k = 1 / (2 * h);
    out[0] = (dz_dy - dy_dz) * k, out[1] = (dx_dz - dz_dx) * k, out[2] = (dy_dx - dx_dy) * k;
}
double ap_world_raycast(long id, double ox, double oy, double oz, double dx, double dy, double dz,
                        double reach);
double ap_world_result(long index);
static void vx_kill(VxEmitter *e, int i) {
    e->count--;
    if (i != e->count) {
        e->items[i] = e->items[e->count];
        if (e->trails)
            memcpy(e->trails + (size_t)i * e->trail_points * 3,
                   e->trails + (size_t)e->count * e->trail_points * 3,
                   (size_t)e->trail_points * 3 * sizeof(float));
    }
}
static void vx_step(VxEmitter *e, float h, bool spawning, float fraction_from, float fraction_to);
/* Moves the particles on by `dt` seconds and, when `spawning`, emits new ones at the rate: in
   steps of at most a thirtieth, for up to two seconds. */
void ap_vfx_update(long id, double dt, bool spawning) {
    VxEmitter *e = vx_emitter(id);
    if (!e || dt <= 0)
        return;
    double total = fmin(dt, 2.0);
    int steps = (int)ceil(total * 30 - 1e-9);
    if (steps < 1)
        steps = 1;
    for (int i = 0; i < steps; i++)
        vx_step(e, (float)(total / steps), spawning, (float)i / steps, (float)(i + 1) / steps);
}
static void vx_step(VxEmitter *e, float h, bool spawning, float fraction_from, float fraction_to) {
    const float *s = e->s;
    e->time += h;
    if (spawning) {
        float moved = 0;
        for (int c = 0; c < 3; c++) {
            float d = e->matrix[12 + c] - e->previous[12 + c];
            moved += d * d;
        }
        moved = sqrtf(moved) * (fraction_to - fraction_from);
        e->carry += s[V_RATE] * h + s[V_PER_UNIT] * moved;
        int n = (int)e->carry;
        e->carry -= n;
        for (int k = 0; k < n; k++) {
            float f = (k + 1.0f) / n;
            vx_spawn(e, fraction_from + (fraction_to - fraction_from) * f, (1 - f) * h, NULL, NULL);
        }
    }
    /* sub-emitters */
    VxEmitter *death = s[V_DEATH_EMITTER] > 0 ? vx_emitter((long)s[V_DEATH_EMITTER]) : NULL;
    VxEmitter *hit = s[V_HIT_EMITTER] > 0 ? vx_emitter((long)s[V_HIT_EMITTER]) : NULL;
    if (death == e)
        death = NULL;
    if (hit == e)
        hit = NULL;
    float center[3] = {e->matrix[12], e->matrix[13], e->matrix[14]};
    float up[3] = {e->matrix[4], e->matrix[5], e->matrix[6]};
    v3_normalize(up);
    bool local = s[V_LOCAL] > 0.5f;
    if (local)
        center[0] = center[1] = center[2] = 0, up[0] = 0, up[1] = 1, up[2] = 0;
    float drag = expf(-s[V_DRAG] * h);
    float turbulence = s[V_TURBULENCE], scale = fmaxf(s[V_TURBULENCE_SCALE], 1e-3f);
    float flow = (float)e->time * s[V_TURBULENCE_SPEED];
    bool floor = s[V_FLOOR] > 0.5f && !local;
    long world = local ? 0 : (long)s[V_WORLD];
    unsigned noise_seed = 17u + (unsigned)s[V_SEED];
    int points = e->trail_points;
    float interval = points > 1 ? fmaxf(s[V_TRAIL_TIME], 0.01f) / (points - 1) : 0;
    for (int i = 0; i < e->count;) {
        VxParticle *p = &e->items[i];
        p->age += h;
        if (p->age >= p->life) {
            if (death && !local) {
                float base[3] = {p->v[0], p->v[1], p->v[2]};
                for (int c = 0; c < 3; c++)
                    base[c] *= death->s[V_INHERIT];
                for (int k = 0; k < (int)s[V_DEATH_COUNT]; k++)
                    vx_spawn(death, 1, 0, p->p, base);
            }
            vx_kill(e, i);
            continue;
        }
        float *v = p->v;
        v[0] += s[V_GRAVITY_X] * h, v[1] += s[V_GRAVITY_Y] * h, v[2] += s[V_GRAVITY_Z] * h;
        if (turbulence != 0) {
            float curl[3];
            vx_curl(p->p[0] / scale, p->p[1] / scale + flow * 0.3f, p->p[2] / scale + flow,
                    noise_seed, curl);
            for (int c = 0; c < 3; c++)
                v[c] += curl[c] * turbulence * h;
        }
        if (s[V_VORTEX] != 0 || s[V_ATTRACT] != 0) {
            float d[3] = {p->p[0] - center[0], p->p[1] - center[1], p->p[2] - center[2]};
            float along = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
            float flat[3] = {d[0] - up[0] * along, d[1] - up[1] * along, d[2] - up[2] * along};
            float len = sqrtf(flat[0] * flat[0] + flat[1] * flat[1] + flat[2] * flat[2]);
            if (len > 1e-4f) {
                float around[3];
                v3_cross(around, up, flat);
                for (int c = 0; c < 3; c++)
                    v[c] += (around[c] / len * s[V_VORTEX] - flat[c] / len * s[V_ATTRACT]) * h;
            }
        }
        for (int c = 0; c < 3; c++)
            v[c] *= drag;
        float from[3] = {p->p[0], p->p[1], p->p[2]};
        for (int c = 0; c < 3; c++)
            p->p[c] += v[c] * h;
        bool hit_now = false;
        if (world > 0) {
            float d[3] = {p->p[0] - from[0], p->p[1] - from[1], p->p[2] - from[2]};
            float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (len > 1e-6f) {
                double at = ap_world_raycast(world, from[0], from[1], from[2], d[0], d[1], d[2], len);
                if (at >= 0) {
                    float n[3] = {(float)ap_world_result(3), (float)ap_world_result(4),
                                  (float)ap_world_result(5)};
                    float into = v[0] * n[0] + v[1] * n[1] + v[2] * n[2];
                    for (int c = 0; c < 3; c++) {
                        float normal_part = n[c] * into;
                        v[c] = (v[c] - normal_part) * (1 - s[V_FRICTION]) - normal_part * s[V_BOUNCE];
                        p->p[c] = (float)ap_world_result((long)c) + n[c] * 0.002f;
                    }
                    hit_now = true;
                }
            }
        }
        if (floor && p->p[1] < s[V_FLOOR_Y]) {
            p->p[1] = s[V_FLOOR_Y];
            if (v[1] < 0) {
                v[1] = -v[1] * s[V_BOUNCE];
                v[0] *= 1 - s[V_FRICTION], v[2] *= 1 - s[V_FRICTION];
                hit_now = true;
            }
        }
        if (hit_now && hit) {
            for (int k = 0; k < (int)s[V_HIT_COUNT]; k++)
                vx_spawn(hit, 1, 0, p->p, NULL);
        }
        if (hit_now && s[V_DIE_ON_HIT] > 0.5f) {
            vx_kill(e, i);
            continue;
        }
        p->angle += p->spin * h;
        if (points > 0) {
            p->trail_clock -= h;
            if (p->trail_count == 0 || p->trail_clock <= 0) {
                float *ring = e->trails + (size_t)i * points * 3;
                p->trail_head = (p->trail_head + 1) % points;
                memcpy(ring + p->trail_head * 3, p->p, 3 * sizeof(float));
                if (p->trail_count < points)
                    p->trail_count++;
                p->trail_clock = interval;
            }
        }
        i++;
    }
}
/* A particle for the game to read: position (results 0-2), velocity (3-5), age (6), life (7),
   size (8). */
bool ap_vfx_particle(long id, long index) {
    VxEmitter *e = vx_emitter(id);
    if (!e || index < 0 || index >= e->count)
        return false;
    VxParticle *p = &e->items[index];
    float world[3];
    memcpy(world, p->p, sizeof world);
    if (e->s[V_LOCAL] > 0.5f) {
        float v4[4] = {p->p[0], p->p[1], p->p[2], 1}, o[4];
        m4_transform(o, e->matrix, v4);
        memcpy(world, o, sizeof world);
    }
    for (int c = 0; c < 3; c++)
        A.result[c] = world[c], A.result[3 + c] = p->v[c];
    A.result[6] = p->age, A.result[7] = p->life, A.result[8] = p->size;
    return true;
}

/* --- Drawing ------------------------------------------------------------------------------- */
static const char *vx_vertex_source =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_position;\n"
    "layout(location = 1) in vec4 a_uv;\n"
    "layout(location = 2) in vec4 a_color;\n"
    "layout(location = 3) in vec4 a_misc;\n"
    "uniform mat4 u_viewproj;\n"
    "out vec3 v_world;\nout vec4 v_uv;\nout vec4 v_color;\nout vec4 v_misc;\n"
    "void main() {\n"
    "    v_world = a_position;\n    v_uv = a_uv;\n    v_color = a_color;\n    v_misc = a_misc;\n"
    "    gl_Position = u_viewproj * vec4(a_position, 1.0);\n"
    "}\n";
static const char *vx_fragment_source =
    "#version 330 core\n"
    "in vec3 v_world;\nin vec4 v_uv;\nin vec4 v_color;\nin vec4 v_misc;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "uniform sampler2D u_texture;\nuniform sampler2D u_depth;\nuniform sampler2D u_scene;\n"
    "uniform float u_soft, u_near, u_far, u_lit, u_glow, u_distort, u_time;\n"
    "uniform int u_perspective, u_has_depth, u_hdr, u_light_count;\n"
    "uniform vec2 u_screen, u_fog_range;\n"
    "uniform vec3 u_eye, u_right, u_up, u_ambient, u_sun_direction, u_sun_light, u_fog_color;\n"
    "uniform vec3 u_sky_top, u_sky_side, u_sky_bottom;\n"
    "uniform vec4 u_light_position[8];\nuniform vec3 u_light_color[8];\n"
    "vec3 linear(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }\n"
    "float distance_of(float d) {\n"
    "    if (u_perspective != 0) {\n"
    "        float z = d * 2.0 - 1.0;\n"
    "        return 2.0 * u_near * u_far / (u_far + u_near - z * (u_far - u_near));\n"
    "    }\n"
    "    return u_near + d * (u_far - u_near);\n"
    "}\n"
    "void main() {\n"
    "    vec4 t = mix(texture(u_texture, v_uv.xy), texture(u_texture, v_uv.zw), v_misc.x);\n"
    "    float a = t.a * v_color.a;\n"
    "    vec2 screen = gl_FragCoord.xy / u_screen;\n"
    "    float here = distance_of(gl_FragCoord.z);\n"
    "    if (u_has_depth != 0 && u_soft > 0.0) {\n"
    "        float behind = distance_of(texture(u_depth, screen).r);\n"
    "        a *= smoothstep(0.0, 1.0, clamp((behind - here) / u_soft, 0.0, 1.0));\n"
    "    }\n"
    "    a *= clamp((here - u_near) / 0.25, 0.0, 1.0);\n"
    "    if (a < 0.002) discard;\n"
    "    if (u_distort > 0.0) {\n"
    "        vec2 bend = v_misc.yz * 0.6 + vec2(sin(v_misc.y * 7.0 + u_time * 5.0 + v_misc.w * 40.0),\n"
    "                                          cos(v_misc.z * 6.0 + u_time * 4.3 + v_misc.w * 27.0)) * 0.4;\n"
    "        vec2 offset = bend * u_distort * a * 0.04 / max(here * 0.25, 1.0);\n"
    "        vec3 seen = texture(u_scene, screen - offset).rgb;\n"
    "        float cover = clamp(a * 1.5, 0.0, 1.0);\n"
    "        o_color = vec4(seen * cover, cover);\n"
    "        return;\n"
    "    }\n"
    "    vec3 c = v_color.rgb * t.rgb;\n"
    "    if (u_lit > 0.0) {\n"
    "        vec3 toward = normalize(u_eye - v_world);\n"
    "        float r2 = dot(v_misc.yz, v_misc.yz);\n"
    "        vec3 n = normalize(u_right * v_misc.y + u_up * v_misc.z + toward * sqrt(max(1.0 - r2, 0.1)));\n"
    "        vec3 l = normalize(-u_sun_direction);\n"
    "        float facing = dot(n, l);\n"
    "        /* light wraps around a puff, and some passes through it */\n"
    "        vec3 sky = n.y > 0.0 ? mix(u_sky_side, u_sky_top, n.y) : mix(u_sky_side, u_sky_bottom, -n.y);\n"
    "        vec3 light = linear(u_ambient) * 1.1 + sky * 1.2 + u_sun_light * (max(facing * 0.6 + 0.4, 0.0) * 0.8 +\n"
    "                     pow(max(dot(-toward, l), 0.0), 4.0) * 0.5);\n"
    "        for (int i = 0; i < u_light_count; i++) {\n"
    "            vec3 d = u_light_position[i].xyz - v_world;\n"
    "            float dist = length(d);\n"
    "            float reach = clamp(1.0 - dist / u_light_position[i].w, 0.0, 1.0);\n"
    "            light += linear(u_light_color[i]) * 3.0 * reach * reach *\n"
    "                     (0.45 + 0.55 * max(dot(n, d / max(dist, 1e-4)), 0.0));\n"
    "        }\n"
    "        c = mix(c, c * light, u_lit);\n"
    "    }\n"
    "    if (u_fog_range.y > u_fog_range.x) {\n"
    "        float fog = clamp((distance(u_eye, v_world) - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0);\n"
    "        c = mix(c, linear(u_fog_color) * (1.0 - u_glow), fog);\n"
    "    }\n"
    "    if (u_hdr == 0) c = pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));\n"
    "    o_color = vec4(c * a, a * (1.0 - u_glow));\n"
    "}\n";

static bool vx_build(void) {
    if (VX.program)
        return true;
    if (VX.failed)
        return false;
    char log[1024] = "";
    const char *vertex[] = {vx_vertex_source}, *fragment[] = {vx_fragment_source};
    VX.program = program(vertex, 1, fragment, 1, log, sizeof log);
    if (!VX.program) {
        VX.failed = true;
        fail("cannot build the particle shader: %s", log);
        return false;
    }
    GLuint p = VX.program;
#define VX_LOOKUP(name) VX.name = glGetUniformLocation_(p, #name);
    VX_LOOKUP(u_viewproj) VX_LOOKUP(u_texture) VX_LOOKUP(u_depth) VX_LOOKUP(u_scene)
    VX_LOOKUP(u_soft) VX_LOOKUP(u_near) VX_LOOKUP(u_far) VX_LOOKUP(u_perspective)
    VX_LOOKUP(u_has_depth) VX_LOOKUP(u_screen) VX_LOOKUP(u_lit) VX_LOOKUP(u_ambient)
    VX_LOOKUP(u_sun_direction) VX_LOOKUP(u_sun_light) VX_LOOKUP(u_light_count)
    VX_LOOKUP(u_light_position) VX_LOOKUP(u_light_color) VX_LOOKUP(u_fog_color)
    VX_LOOKUP(u_fog_range) VX_LOOKUP(u_hdr) VX_LOOKUP(u_glow) VX_LOOKUP(u_distort)
    VX_LOOKUP(u_time) VX_LOOKUP(u_eye) VX_LOOKUP(u_right) VX_LOOKUP(u_up)
    VX_LOOKUP(u_sky_top) VX_LOOKUP(u_sky_side) VX_LOOKUP(u_sky_bottom)
#undef VX_LOOKUP
    glGenVertexArrays_(1, &VX.vao);
    glGenBuffers_(1, &VX.vbo);
    glBindVertexArray_(VX.vao);
    glBindBuffer_(GL_ARRAY_BUFFER, VX.vbo);
    for (int i = 0; i < 4; i++)
        glEnableVertexAttribArray_(i);
    glVertexAttribPointer_(0, 3, GL_FLOAT, GL_FALSE, sizeof(VxVertex), (void *)0);
    glVertexAttribPointer_(1, 4, GL_FLOAT, GL_FALSE, sizeof(VxVertex), (void *)offsetof(VxVertex, u0));
    glVertexAttribPointer_(2, 4, GL_FLOAT, GL_FALSE, sizeof(VxVertex), (void *)offsetof(VxVertex, r));
    glVertexAttribPointer_(3, 4, GL_FLOAT, GL_FALSE, sizeof(VxVertex), (void *)offsetof(VxVertex, blend));
    glBindVertexArray_(0);
    return true;
}
static VxVertex *vx_room(int count) {
    if (VX.vert_count + count > VX.vert_capacity) {
        int capacity = VX.vert_capacity ? VX.vert_capacity : 4096;
        while (capacity < VX.vert_count + count)
            capacity *= 2;
        VX.verts = realloc(VX.verts, (size_t)capacity * sizeof(VxVertex));
        VX.vert_capacity = capacity;
    }
    VxVertex *out = VX.verts + VX.vert_count;
    VX.vert_count += count;
    return out;
}
#define AP_READ_FRAMEBUFFER 0x8CA8
#define AP_DRAW_FRAMEBUFFER 0x8CA9
/* Copies the scene's depth (and its light) so particles can read them while drawing into it. */
static void vx_copy(bool color) {
    if (!P.active)
        return;
    int w = P.width, h = P.height;
    if (VX.copy_w != w || VX.copy_h != h) {
        if (VX.depth_fbo) {
            glDeleteFramebuffers_(1, &VX.depth_fbo);
            glDeleteTextures_(1, &VX.depth_texture);
            glDeleteFramebuffers_(1, &VX.color_fbo);
            glDeleteTextures_(1, &VX.color_texture);
        }
        glGenTextures_(1, &VX.depth_texture);
        glBindTexture_(GL_TEXTURE_2D, VX.depth_texture);
        glTexImage2D_(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT,
                      GL_UNSIGNED_INT, NULL);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
        glGenFramebuffers_(1, &VX.depth_fbo);
        glBindFramebuffer_(GL_FRAMEBUFFER, VX.depth_fbo);
        glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, VX.depth_texture, 0);
        glDrawBuffer_(GL_NONE);
        glReadBuffer_(GL_NONE);
        glGenTextures_(1, &VX.color_texture);
        glBindTexture_(GL_TEXTURE_2D, VX.color_texture);
        glTexImage2D_(GL_TEXTURE_2D, 0, AP_RGBA16F, w, h, 0, GL_RGBA, AP_HALF_FLOAT, NULL);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
        glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
        glGenFramebuffers_(1, &VX.color_fbo);
        glBindFramebuffer_(GL_FRAMEBUFFER, VX.color_fbo);
        glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, VX.color_texture, 0);
        VX.copy_w = w, VX.copy_h = h;
        VX.depth_serial = VX.color_serial = 0;
    }
    bool depth = VX.depth_serial != vx_scene_serial;
    color = color && VX.color_serial != vx_scene_serial;
    if (depth || color) {
        glBindFramebuffer_(AP_READ_FRAMEBUFFER, P.scene.fbo);
        if (depth) {
            glBindFramebuffer_(AP_DRAW_FRAMEBUFFER, VX.depth_fbo);
            glBlitFramebuffer_(0, 0, w, h, 0, 0, w, h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
            VX.depth_serial = vx_scene_serial;
        }
        if (color) {
            glReadBuffer_(GL_COLOR_ATTACHMENT0);
            glBindFramebuffer_(AP_DRAW_FRAMEBUFFER, VX.color_fbo);
            glBlitFramebuffer_(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            VX.color_serial = vx_scene_serial;
        }
    }
    glBindFramebuffer_(GL_FRAMEBUFFER, P.scene.fbo);
    static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1};
    glDrawBuffers_(2, both);
}
/* Draws the vertices collected with a texture and how they shine. */
static void vx_flush(GLuint texture, float glow, float lit, float soft, float distort) {
    if (!VX.vert_count)
        return;
    if (!vx_build()) {
        VX.vert_count = 0;
        return;
    }
    if (distort > 0 && !P.active) { /* nothing to bend without the effects' picture */
        VX.vert_count = 0;
        return;
    }
    flush3();
    vx_copy(distort > 0);
    glUseProgram_(VX.program);
    glUniformMatrix4fv_(VX.u_viewproj, 1, GL_FALSE, A.viewproj);
    glUniform1i_(VX.u_texture, 0);
    glUniform1i_(VX.u_depth, 1);
    glUniform1i_(VX.u_scene, 2);
    glActiveTexture_(GL_TEXTURE0);
    glBindTexture_(GL_TEXTURE_2D, texture ? texture : white());
    glActiveTexture_(GL_TEXTURE1);
    glBindTexture_(GL_TEXTURE_2D, P.active ? VX.depth_texture : 0);
    glActiveTexture_(GL_TEXTURE2);
    glBindTexture_(GL_TEXTURE_2D, P.active ? VX.color_texture : 0);
    glActiveTexture_(GL_TEXTURE0);
    float near = 0.05f, far = 1000;
    bool perspective = A.proj3[11] != 0;
    if (perspective)
        near = A.proj3[14] / (A.proj3[10] - 1), far = A.proj3[14] / (A.proj3[10] + 1);
    else
        near = (A.proj3[14] + 1) / A.proj3[10], far = (A.proj3[14] - 1) / A.proj3[10];
    glUniform1f_(VX.u_near, near);
    glUniform1f_(VX.u_far, far);
    glUniform1i_(VX.u_perspective, perspective);
    glUniform1i_(VX.u_has_depth, P.active);
    glUniform2f_(VX.u_screen, P.active ? (float)P.width : (float)A.view_w,
                 P.active ? (float)P.height : (float)A.view_h);
    glUniform1f_(VX.u_soft, soft);
    glUniform1f_(VX.u_lit, A.lighting ? lit : 0);
    glUniform1f_(VX.u_glow, glow);
    glUniform1f_(VX.u_distort, distort);
    glUniform1f_(VX.u_time, (float)A.time);
    glUniform1i_(VX.u_hdr, P.active);
    glUniform3fv_(VX.u_eye, 1, A.eye);
    float right[3] = {A.view[0], A.view[4], A.view[8]}, up[3] = {A.view[1], A.view[5], A.view[9]};
    glUniform3fv_(VX.u_right, 1, right);
    glUniform3fv_(VX.u_up, 1, up);
    glUniform3fv_(VX.u_ambient, 1, A.ambient);
    float direction[3] = {A.sun_direction[0], A.sun_direction[1], A.sun_direction[2]};
    v3_normalize(direction);
    glUniform3fv_(VX.u_sun_direction, 1, direction);
    float sun[3];
    for (int i = 0; i < 3; i++)
        sun[i] = to_linear(A.sun_color[i]) * A.sun_strength;
    glUniform3fv_(VX.u_sun_light, 1, sun);
    float positions[AP_MAX_LIGHTS * 4], colors[AP_MAX_LIGHTS * 3];
    int count = 0;
    for (int i = 0; i < AP_MAX_LIGHTS; i++)
        if (A.light_on[i]) {
            memcpy(positions + count * 4, A.light_position[i], 4 * sizeof(float));
            memcpy(colors + count * 3, A.light_color[i], 3 * sizeof(float));
            count++;
        }
    glUniform1i_(VX.u_light_count, count);
    if (count) {
        glUniform4fv_(VX.u_light_position, count, positions);
        glUniform3fv_(VX.u_light_color, count, colors);
    }
    float top[3] = {0, 0, 0}, side[3] = {0, 0, 0}, bottom[3] = {0, 0, 0};
    if (ap_sky_on())
        for (int i = 0; i < 3; i++) {
            float k = sky_values[SKY_AMBIENT];
            top[i] = sky_values[SKY_ZENITH + i] * k;
            side[i] = sky_values[SKY_HORIZON + i] * k;
            bottom[i] = sky_values[SKY_GROUND + i] * k;
        }
    glUniform3fv_(VX.u_sky_top, 1, top);
    glUniform3fv_(VX.u_sky_side, 1, side);
    glUniform3fv_(VX.u_sky_bottom, 1, bottom);
    glUniform3fv_(VX.u_fog_color, 1, A.fog_color);
    glUniform2f_(VX.u_fog_range, A.fog_start, A.fog_end);
    glDepthMask_(GL_FALSE);
    glDisable_(GL_CULL_FACE);
    glEnable_(GL_BLEND);
    glBlendFuncSeparate_(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColorMaski_(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glBindVertexArray_(VX.vao);
    glBindBuffer_(GL_ARRAY_BUFFER, VX.vbo);
    if (VX.vert_count > VX.vbo_capacity) {
        VX.vbo_capacity = VX.vert_capacity;
        glBufferData_(GL_ARRAY_BUFFER, (ptrdiff_t)VX.vbo_capacity * sizeof(VxVertex), NULL,
                      GL_STREAM_DRAW);
    } else
        glBufferData_(GL_ARRAY_BUFFER, (ptrdiff_t)VX.vbo_capacity * sizeof(VxVertex), NULL,
                      GL_STREAM_DRAW);
    glBufferSubData_(GL_ARRAY_BUFFER, 0, (ptrdiff_t)VX.vert_count * sizeof(VxVertex), VX.verts);
    glDrawArrays_(GL_TRIANGLES, 0, VX.vert_count);
    glBindVertexArray_(0);
    glColorMaski_(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask_(A.depth_writing ? GL_TRUE : GL_FALSE);
    if (A.culling)
        glEnable_(GL_CULL_FACE);
    use_blend(A.blend);
    VX.vert_count = 0;
    vx_scene_serial++; /* what is behind later particles changed */
}
static void vx_frame_uv(const VxEmitter *e, float frame, float *uv) {
    int columns = (int)fmaxf(e->s[V_COLUMNS], 1), rows = (int)fmaxf(e->s[V_ROWS], 1);
    int index = (int)frame;
    float w = 1.0f / columns, h = 1.0f / rows;
    uv[0] = (index % columns) * w, uv[1] = ((index / columns) % rows) * h;
    uv[2] = uv[0] + w, uv[3] = uv[1] + h;
}
/* The frame (with a fraction to blend toward the next) a particle shows. */
static float vx_frame(const VxEmitter *e, const VxParticle *p) {
    float frames = fmaxf(e->s[V_FRAMES], 1);
    switch ((int)e->s[V_FRAME_MODE]) {
    case 1:
        return floorf(p->seed * frames);
    case 2:
        return fmodf(p->age * e->s[V_FRAME_RATE] + p->seed * frames, frames);
    default:
        return fminf(p->age / p->life, 0.9999f) * (frames - 1);
    }
}
/* The color of a particle now: linear, its brightness included. */
static void vx_color(const VxEmitter *e, const VxParticle *p, float t, float *out, bool linear) {
    float c[5];
    vx_gradient((const float (*)[6])e->colors[0], e->color_keys[0], t, c);
    if (e->color_keys[1] > 0) {
        float d[5];
        vx_gradient((const float (*)[6])e->colors[1], e->color_keys[1], t, d);
        for (int i = 0; i < 5; i++)
            c[i] += (d[i] - c[i]) * p->pick;
    }
    float k = e->s[V_INTENSITY] * p->shade * c[4];
    for (int i = 0; i < 3; i++)
        out[i] = linear ? vx_linear(c[i]) * k : fminf(c[i] * k, 1);
    out[3] = fminf(fmaxf(c[3], 0), 1);
}
static void vx_world_of(const VxEmitter *e, const float *p, float *out) {
    if (e->s[V_LOCAL] > 0.5f) {
        float v4[4] = {p[0], p[1], p[2], 1}, o[4];
        m4_transform(o, e->matrix, v4);
        out[0] = o[0], out[1] = o[1], out[2] = o[2];
    } else
        out[0] = p[0], out[1] = p[1], out[2] = p[2];
}
static float *vx_sort_keys;
static int vx_by_distance(const void *a, const void *b) {
    float x = vx_sort_keys[*(const int *)a], y = vx_sort_keys[*(const int *)b];
    return x < y ? 1 : x > y ? -1 : 0;
}
/* Appends a ribbon through `n` points (each x, y, z, then width, then linear r, g, b, a, then
   along: 9 floats) facing the camera. With `edges`, the ribbon instead runs between each
   point and its pair in `edges` (3 floats a point). */
static void vx_ribbon(const float *pts, int n, const float *edges, float seed) {
    if (n < 2)
        return;
    VxVertex *v = vx_room((n - 1) * 6);
    for (int i = 0; i < n - 1; i++) {
        float side[2][2][3]; /* for both ends: the two corners */
        for (int k = 0; k < 2; k++) {
            int j = i + k;
            const float *q = pts + j * 9;
            if (edges) {
                memcpy(side[k][0], q, 3 * sizeof(float));
                memcpy(side[k][1], edges + j * 3, 3 * sizeof(float));
                continue;
            }
            const float *a = pts + (j > 0 ? j - 1 : j) * 9, *b = pts + (j < n - 1 ? j + 1 : j) * 9;
            float tangent[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            float view[3] = {A.eye[0] - q[0], A.eye[1] - q[1], A.eye[2] - q[2]};
            float s[3];
            v3_cross(s, tangent, view);
            float len = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
            if (len < 1e-8f)
                s[0] = 1, s[1] = s[2] = 0, len = 1;
            float half = q[3] * 0.5f / len;
            for (int c = 0; c < 3; c++)
                side[k][0][c] = q[c] - s[c] * half, side[k][1][c] = q[c] + s[c] * half;
        }
        static const int corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (int c = 0; c < 6; c++) {
            int end = corner[c][0], across = corner[c][1];
            const float *q = pts + (i + end) * 9;
            VxVertex *o = &v[i * 6 + c];
            o->x = side[end][across][0], o->y = side[end][across][1], o->z = side[end][across][2];
            o->u0 = o->u1 = q[8];
            o->v0 = o->v1 = (float)across;
            o->r = q[4], o->g = q[5], o->b = q[6], o->a = q[7];
            o->blend = 0, o->lx = 0, o->ly = across ? 0.8f : -0.8f, o->seed = seed;
        }
    }
}
/* Draws an emitter's particles in 3D, sorted far to near when they cover what is behind. */
void ap_vfx_draw(long id) {
    VxEmitter *e = vx_emitter(id);
    if (!e || !e->count || !in3d() || A.shadow_pass)
        return;
    Texture *texture = texture_of(e->texture);
    const float *s = e->s;
    int n = e->count;
    if (n > VX.order_capacity) {
        VX.order_capacity = n * 2;
        VX.order = realloc(VX.order, (size_t)VX.order_capacity * sizeof(int));
        VX.keys = realloc(VX.keys, (size_t)VX.order_capacity * sizeof(float));
    }
    float forward[3] = {-A.view[2], -A.view[6], -A.view[10]};
    for (int i = 0; i < n; i++) {
        float w[3];
        vx_world_of(e, e->items[i].p, w);
        VX.order[i] = i;
        VX.keys[i] = (w[0] - A.eye[0]) * forward[0] + (w[1] - A.eye[1]) * forward[1] +
                     (w[2] - A.eye[2]) * forward[2];
    }
    if (s[V_SORT] > 0.5f && s[V_GLOW] < 0.999f) {
        vx_sort_keys = VX.keys;
        qsort(VX.order, (size_t)n, sizeof(int), vx_by_distance);
    }
    float right[3] = {A.view[0], A.view[4], A.view[8]}, up[3] = {A.view[1], A.view[5], A.view[9]};
    int facing = (int)s[V_FACING];
    float plane_x[3] = {e->matrix[0], e->matrix[1], e->matrix[2]};
    float plane_y[3] = {e->matrix[8], e->matrix[9], e->matrix[10]};
    v3_normalize(plane_x);
    v3_normalize(plane_y);
    int points = e->trail_points;
    for (int k = 0; k < n; k++) {
        const VxParticle *p = &e->items[VX.order[k]];
        float t = p->age / p->life;
        float color[4];
        vx_color(e, p, t, color, true);
        if (color[3] <= 0.001f)
            continue;
        float size = p->size * vx_curve((const float (*)[2])e->sizes, e->size_keys, t);
        float w[3];
        vx_world_of(e, p->p, w);
        if (points > 1 && p->trail_count > 1) {
            float buffer[(VX_TRAIL_POINTS + 1) * 9];
            const float *ring = e->trails + (size_t)VX.order[k] * points * 3;
            int count = 0;
            for (int j = 0; j <= p->trail_count; j++) {
                float q[3];
                if (j == 0)
                    memcpy(q, w, sizeof q);
                else {
                    int at = ((p->trail_head - (j - 1)) % points + points) % points;
                    vx_world_of(e, ring + at * 3, q);
                    if (j == 1) {
                        float d = (q[0] - w[0]) * (q[0] - w[0]) + (q[1] - w[1]) * (q[1] - w[1]) +
                                  (q[2] - w[2]) * (q[2] - w[2]);
                        if (d < 1e-8f)
                            continue;
                    }
                }
                float along = (float)j / p->trail_count;
                float *o = buffer + count * 9;
                memcpy(o, q, sizeof q);
                o[3] = size * s[V_TRAIL_WIDTH] * (1 - along * 0.85f);
                o[4] = color[0], o[5] = color[1], o[6] = color[2];
                o[7] = color[3] * (1 - along) * (1 - along);
                o[8] = 0.5f;
                count++;
            }
            vx_ribbon(buffer, count, NULL, p->seed);
        }
        float frame = vx_frame(e, p);
        float uv[4], uv2[4];
        vx_frame_uv(e, frame, uv);
        float next = floorf(frame) + 1;
        if ((int)s[V_FRAME_MODE] == 2 && next >= fmaxf(s[V_FRAMES], 1))
            next = 0;
        vx_frame_uv(e, fminf(next, fmaxf(s[V_FRAMES], 1) - 1), uv2);
        float blend = (int)s[V_FRAME_MODE] == 1 ? 0 : frame - floorf(frame);
        if (texture && texture->flipped) {
            uv[1] = 1 - uv[1], uv[3] = 1 - uv[3], uv2[1] = 1 - uv2[1], uv2[3] = 1 - uv2[3];
        }
        /* the quad's two axes, each half its extent */
        float ax[3], ay[3];
        float hw = size * 0.5f * s[V_ASPECT], hh = size * 0.5f;
        float center[3] = {w[0], w[1], w[2]};
        float angle = p->angle * 3.14159265f / 180.0f, ca = cosf(angle), sa = sinf(angle);
        const float *bx = right, *by = up;
        float gx[3], gy[3];
        if (facing == 1) {
            float vel[3] = {p->v[0], p->v[1], p->v[2]};
            if (e->s[V_LOCAL] > 0.5f)
                vx_direction(e, p->v, vel);
            float speed = sqrtf(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]);
            if (speed > 1e-5f) {
                float dir[3] = {vel[0] / speed, vel[1] / speed, vel[2] / speed};
                float view[3] = {A.eye[0] - w[0], A.eye[1] - w[1], A.eye[2] - w[2]};
                float side[3];
                v3_cross(side, dir, view);
                v3_normalize(side);
                float length = size + speed * s[V_STRETCH];
                for (int c = 0; c < 3; c++) {
                    ax[c] = dir[c] * length * 0.5f;
                    ay[c] = side[c] * hw;
                    center[c] = w[c] - dir[c] * (length - size) * 0.5f;
                }
                goto emit;
            }
        } else if (facing == 2) {
            gx[0] = 1, gx[1] = 0, gx[2] = 0, gy[0] = 0, gy[1] = 0, gy[2] = -1;
            bx = gx, by = gy;
        } else if (facing == 3) {
            float view[3] = {A.eye[0] - w[0], 0, A.eye[2] - w[2]};
            float yaxis[3] = {0, 1, 0};
            v3_cross(gx, yaxis, view);
            v3_normalize(gx);
            gy[0] = 0, gy[1] = 1, gy[2] = 0;
            bx = gx, by = gy;
        } else if (facing == 4) {
            bx = plane_x, by = plane_y;
        }
        for (int c = 0; c < 3; c++) {
            ax[c] = (bx[c] * ca + by[c] * sa) * hw;
            ay[c] = (by[c] * ca - bx[c] * sa) * hh;
        }
    emit:;
        static const float corners[6][2] = {{-1, 1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
        VxVertex *v = vx_room(6);
        /* corner directions on screen, for the lighting of round puffs */
        float sx_ = 0, sy_ = 0, tx_ = 0, ty_ = 0;
        float lax = sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
        float lay = sqrtf(ay[0] * ay[0] + ay[1] * ay[1] + ay[2] * ay[2]);
        if (lax > 1e-8f && lay > 1e-8f) {
            sx_ = (ax[0] * right[0] + ax[1] * right[1] + ax[2] * right[2]) / lax;
            sy_ = (ax[0] * up[0] + ax[1] * up[1] + ax[2] * up[2]) / lax;
            tx_ = (ay[0] * right[0] + ay[1] * right[1] + ay[2] * right[2]) / lay;
            ty_ = (ay[0] * up[0] + ay[1] * up[1] + ay[2] * up[2]) / lay;
        }
        for (int c = 0; c < 6; c++) {
            float cx = corners[c][0], cy = corners[c][1];
            VxVertex *o = &v[c];
            o->x = center[0] + ax[0] * cx + ay[0] * cy;
            o->y = center[1] + ax[1] * cx + ay[1] * cy;
            o->z = center[2] + ax[2] * cx + ay[2] * cy;
            float u = cx * 0.5f + 0.5f, vv = 0.5f - cy * 0.5f;
            o->u0 = uv[0] + (uv[2] - uv[0]) * u, o->v0 = uv[1] + (uv[3] - uv[1]) * vv;
            o->u1 = uv2[0] + (uv2[2] - uv2[0]) * u, o->v1 = uv2[1] + (uv2[3] - uv2[1]) * vv;
            o->r = color[0], o->g = color[1], o->b = color[2], o->a = color[3];
            o->blend = blend;
            o->lx = sx_ * cx + tx_ * cy, o->ly = sy_ * cx + ty_ * cy;
            o->seed = p->seed;
        }
    }
    vx_flush(texture ? texture->id : 0, s[V_GLOW], s[V_LIT], s[V_SOFT], s[V_DISTORT]);
}
/* Draws an emitter's particles as copies of a mesh, tumbling, tinted by their colors. */
void ap_vfx_draw_mesh(long id, long mesh_id, long material) {
    VxEmitter *e = vx_emitter(id);
    Mesh *mesh = mesh_of(mesh_id);
    if (!e || !e->count || !mesh || !in3d())
        return;
    flush3();
    int n = e->count;
    if (n > A.instance_capacity) {
        while (A.instance_capacity < n)
            A.instance_capacity *= 2;
        A.instance_data = realloc(A.instance_data, (size_t)A.instance_capacity * 20 * sizeof(float));
    }
    for (int i = 0; i < n; i++) {
        const VxParticle *p = &e->items[i];
        float t = p->age / p->life;
        float color[4];
        vx_color(e, p, t, color, false);
        float size = p->size * vx_curve((const float (*)[2])e->sizes, e->size_keys, t);
        float w[3];
        vx_world_of(e, p->p, w);
        float m[16], scaled[16], rot[16];
        m4_identity(rot);
        m4_rotate(rot, p->angle, p->axis[0], p->axis[1], p->axis[2]);
        m4_identity(scaled);
        m4_scale(scaled, size, size, size);
        m4_multiply(m, rot, scaled);
        m[12] = w[0], m[13] = w[1], m[14] = w[2];
        float *out = A.instance_data + i * 20;
        memcpy(out, m, sizeof m);
        out[16] = color[0], out[17] = color[1], out[18] = color[2], out[19] = color[3];
    }
    glBindBuffer_(GL_ARRAY_BUFFER, A.instance_vbo);
    glBufferData_(GL_ARRAY_BUFFER, (ptrdiff_t)A.instance_capacity * 20 * sizeof(float), NULL,
                  GL_STREAM_DRAW);
    glBufferSubData_(GL_ARRAY_BUFFER, 0, (ptrdiff_t)n * 20 * sizeof(float), A.instance_data);
    static const unsigned char tint[4] = {255, 255, 255, 255};
    float identity[16];
    m4_identity(identity);
    Draw3 d = {identity, white(), tint, true, true, false, material_of(material)};
    draw_mesh(mesh, &d, n);
}
/* Draws an emitter's particles in 2D: units are `scale` pixels, y up becomes y down. */
void ap_vfx_draw2d(long id, double scale) {
    VxEmitter *e = vx_emitter(id);
    if (!e || !e->count || !ready())
        return;
    Texture *texture = texture_of(e->texture);
    GLuint gl = texture ? texture->id : white();
    const float *s = e->s;
    float k = (float)scale;
    flush();
    /* glowing particles add their light; the others cover what is behind */
    use_blend(s[V_GLOW] >= 0.5f ? 1 : 0);
    int facing = (int)s[V_FACING];
    for (int i = 0; i < e->count; i++) {
        const VxParticle *p = &e->items[i];
        float t = p->age / p->life;
        float color[4];
        vx_color(e, p, t, color, false);
        if (color[3] <= 0.004f)
            continue;
        float size = p->size * vx_curve((const float (*)[2])e->sizes, e->size_keys, t) * k;
        float w[3];
        vx_world_of(e, p->p, w);
        float x = w[0] * k, y = -w[1] * k;
        float ax[2], ay[2];
        float hw = size * 0.5f * s[V_ASPECT], hh = size * 0.5f;
        float vx_ = p->v[0], vy_ = -p->v[1];
        float speed = sqrtf(vx_ * vx_ + vy_ * vy_);
        if (facing == 1 && speed > 1e-5f) {
            float dx = vx_ / speed, dy = vy_ / speed;
            float length = size + speed * k * s[V_STRETCH];
            ax[0] = dx * length * 0.5f, ax[1] = dy * length * 0.5f;
            ay[0] = -dy * hw, ay[1] = dx * hw;
            x -= dx * (length - size) * 0.5f, y -= dy * (length - size) * 0.5f;
        } else {
            float a = -p->angle * 3.14159265f / 180.0f, ca = cosf(a), sa = sinf(a);
            ax[0] = ca * hw, ax[1] = sa * hw;
            ay[0] = -sa * hh, ay[1] = ca * hh;
            if (facing == 2) /* flat on the ground: seen from the side, squashed */
                ax[1] *= 0.3f, ay[1] *= 0.3f;
        }
        float uv[4];
        vx_frame_uv(e, roundf(vx_frame(e, p)), uv);
        float xy[8] = {x - ax[0] - ay[0], y - ax[1] - ay[1], x + ax[0] - ay[0], y + ax[1] - ay[1],
                       x + ax[0] + ay[0], y + ax[1] + ay[1], x - ax[0] + ay[0], y - ax[1] + ay[1]};
        float uvs[8] = {uv[0], uv[1], uv[2], uv[1], uv[2], uv[3], uv[0], uv[3]};
        unsigned char rgba[4] = {(unsigned char)(fminf(color[0], 1) * 255),
                                 (unsigned char)(fminf(color[1], 1) * 255),
                                 (unsigned char)(fminf(color[2], 1) * 255),
                                 (unsigned char)(color[3] * 255)};
        quad(gl, xy, uvs, rgba);
    }
    flush();
    use_blend(A.blend);
}

/* --- Trails -------------------------------------------------------------------------------- */
static VxTrail *vx_trail(long id) {
    if (id <= 0 || id >= VX_MAX_TRAILS || !VX.trails[id].used)
        return NULL;
    return &VX.trails[id];
}
long ap_trail_new(void) {
    for (int i = 1; i < VX_MAX_TRAILS; i++)
        if (!VX.trails[i].used) {
            VxTrail *t = &VX.trails[i];
            memset(t, 0, sizeof *t);
            t->used = true;
            t->s[T_LIFE] = 0.3f, t->s[T_WIDTH] = 0.2f, t->s[T_GLOW] = 1, t->s[T_INTENSITY] = 1;
            t->s[T_MIN_DISTANCE] = 0.02f, t->s[T_TAPER] = 0, t->s[T_SMOOTH] = 4;
            return i;
        }
    fail("too many trails (%d)", VX_MAX_TRAILS - 1);
    return 0;
}
void ap_trail_free(long id) {
    VxTrail *t = vx_trail(id);
    if (t)
        memset(t, 0, sizeof *t);
}
void ap_trail_settings(long id, const double *values, long count) {
    VxTrail *t = vx_trail(id);
    if (!t || !values)
        return;
    for (long i = 0; i < count && i < T_COUNT; i++)
        t->s[i] = (float)values[i];
}
void ap_trail_colors(long id, const double *values, long count) {
    VxTrail *t = vx_trail(id);
    if (!t || !values)
        return;
    int keys = (int)(count / 6);
    if (keys > VX_KEYS)
        keys = VX_KEYS;
    for (int k = 0; k < keys; k++)
        for (int c = 0; c < 6; c++)
            t->colors[k][c] = (float)values[k * 6 + c];
    t->color_keys = keys;
}
void ap_trail_texture(long id, long texture) {
    VxTrail *t = vx_trail(id);
    if (t)
        t->texture = (int)texture;
}
/* The trail's head is now here (and, for a blade, its other edge there). */
void ap_trail_add(long id, double x, double y, double z, double x2, double y2, double z2) {
    VxTrail *t = vx_trail(id);
    if (!t)
        return;
    float q[7] = {(float)x, (float)y, (float)z, (float)x2, (float)y2, (float)z2, 0};
    if (t->count >= 2) {
        /* while the head has not moved far from the point before it, it only moves */
        const float *b = t->points[1];
        float d = sqrtf((q[0] - b[0]) * (q[0] - b[0]) + (q[1] - b[1]) * (q[1] - b[1]) +
                        (q[2] - b[2]) * (q[2] - b[2]));
        float d2 = sqrtf((q[3] - b[3]) * (q[3] - b[3]) + (q[4] - b[4]) * (q[4] - b[4]) +
                         (q[5] - b[5]) * (q[5] - b[5]));
        if (fmaxf(d, d2) < t->s[T_MIN_DISTANCE]) {
            memcpy(t->points[0], q, sizeof q);
            return;
        }
    }
    int keep = t->count < VX_TRAIL_SAMPLES ? t->count : VX_TRAIL_SAMPLES - 1;
    memmove(t->points[1], t->points[0], (size_t)keep * sizeof t->points[0]);
    memcpy(t->points[0], q, sizeof q);
    t->count = keep + 1;
}
void ap_trail_update(long id, double dt) {
    VxTrail *t = vx_trail(id);
    if (!t)
        return;
    for (int i = 0; i < t->count; i++)
        t->points[i][6] += (float)dt;
    while (t->count > 0 && t->points[t->count - 1][6] > t->s[T_LIFE])
        t->count--;
}
void ap_trail_clear(long id) {
    VxTrail *t = vx_trail(id);
    if (t)
        t->count = 0;
}
long ap_trail_count(long id) {
    VxTrail *t = vx_trail(id);
    return t ? t->count : 0;
}
static void vx_catmull(const float *a, const float *b, const float *c, const float *d, float t,
                       int n, float *out) {
    float t2 = t * t, t3 = t2 * t;
    for (int i = 0; i < n; i++)
        out[i] = 0.5f * (2 * b[i] + (-a[i] + c[i]) * t + (2 * a[i] - 5 * b[i] + 4 * c[i] - d[i]) * t2 +
                         (-a[i] + 3 * b[i] - 3 * c[i] + d[i]) * t3);
}
void ap_trail_draw(long id) {
    VxTrail *t = vx_trail(id);
    if (!t || t->count < 2 || !in3d() || A.shadow_pass)
        return;
    int steps = (int)fminf(fmaxf(t->s[T_SMOOTH], 1), 12);
    int total = (t->count - 1) * steps + 1;
    float *pts = malloc((size_t)total * 9 * sizeof(float));
    float *edges = malloc((size_t)total * 3 * sizeof(float));
    bool blade = t->s[T_BLADE] > 0.5f;
    float life = fmaxf(t->s[T_LIFE], 1e-3f);
    int at = 0;
    for (int i = 0; i < t->count - 1; i++)
        for (int k = 0; k < steps || (i == t->count - 2 && k == steps); k++) {
            float f = (float)k / steps;
            const float *a = t->points[i > 0 ? i - 1 : 0], *b = t->points[i], *c = t->points[i + 1],
                        *d = t->points[i + 2 < t->count ? i + 2 : t->count - 1];
            float q[7];
            vx_catmull(a, b, c, d, f, 7, q);
            float age = fminf(fmaxf(q[6] / life, 0), 1);
            float color[5];
            vx_gradient((const float (*)[6])t->colors, t->color_keys, age, color);
            float *o = pts + at * 9;
            o[0] = q[0], o[1] = q[1], o[2] = q[2];
            o[3] = t->s[T_WIDTH] * (1 + (t->s[T_TAPER] - 1) * age);
            for (int c2 = 0; c2 < 3; c2++)
                o[4 + c2] = vx_linear(color[c2]) * t->s[T_INTENSITY] * color[4];
            o[7] = color[3];
            o[8] = age;
            edges[at * 3] = q[3], edges[at * 3 + 1] = q[4], edges[at * 3 + 2] = q[5];
            at++;
        }
    if (blade) /* the far edge narrows toward the end too */
        for (int i = 0; i < at; i++) {
            float k = 1 + (t->s[T_TAPER] - 1) * pts[i * 9 + 8];
            for (int c = 0; c < 3; c++)
                edges[i * 3 + c] = pts[i * 9 + c] + (edges[i * 3 + c] - pts[i * 9 + c]) * k;
        }
    vx_ribbon(pts, at, blade ? edges : NULL, 0.5f);
    free(pts);
    free(edges);
    Texture *texture = texture_of(t->texture);
    vx_flush(texture ? texture->id : 0, t->s[T_GLOW], t->s[T_LIT], t->s[T_SOFT], 0);
}

/* --- Lightning ----------------------------------------------------------------------------- */
static void vx_bolt_points(unsigned *r, const float *from, const float *to, float jag, int depth,
                           float *out, int *count, int capacity) {
    /* midpoint displacement: each level halves the segments and the sideways reach */
    int n = 1 << depth;
    if (*count + n + 1 > capacity)
        return;
    float *pts = out + *count * 3;
    for (int i = 0; i <= n; i++)
        for (int c = 0; c < 3; c++)
            pts[i * 3 + c] = from[c] + (to[c] - from[c]) * i / n;
    float axis[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    float length = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    float reach = length * jag * 0.5f;
    for (int step = n / 2; step >= 1; step /= 2) {
        for (int i = step; i < n; i += step * 2) {
            float *m = pts + i * 3, *a = pts + (i - step) * 3, *b = pts + (i + step) * 3;
            float off[3];
            vx_unit(r, off);
            float along = (off[0] * axis[0] + off[1] * axis[1] + off[2] * axis[2]) / (length * length + 1e-9f);
            for (int c = 0; c < 3; c++)
                m[c] = (a[c] + b[c]) * 0.5f + (off[c] - axis[c] * along) * reach;
        }
        reach *= 0.5f;
    }
    *count += n + 1;
}
/* Lightning from one point to another: a jagged bolt with forks, glowing (`seed` picks the
   shape: change it to flicker). */
void ap_vfx_bolt(double x1, double y1, double z1, double x2, double y2, double z2, long seed,
                 double jag, long branches, double width, double r, double g, double b,
                 double intensity, long texture) {
    if (!in3d() || A.shadow_pass)
        return;
    unsigned rng = 0x51ED270Bu ^ (unsigned)(seed * 2654435761u);
    float from[3] = {(float)x1, (float)y1, (float)z1}, to[3] = {(float)x2, (float)y2, (float)z2};
    float spine[65 * 3];
    int count = 0;
    vx_bolt_points(&rng, from, to, (float)jag, 6, spine, &count, 65);
    float color[3] = {vx_linear((float)r), vx_linear((float)g), vx_linear((float)b)};
    float len = sqrtf((to[0] - from[0]) * (to[0] - from[0]) + (to[1] - from[1]) * (to[1] - from[1]) +
                      (to[2] - from[2]) * (to[2] - from[2]));
    /* the bolt and its forks, each drawn wide and faint, then narrow and bright */
    for (int branch = -1; branch < (int)branches; branch++) {
        float pts[65 * 3];
        int n = 0;
        float thin = 1;
        if (branch < 0) {
            memcpy(pts, spine, (size_t)count * 3 * sizeof(float));
            n = count;
        } else {
            int start = 4 + (int)(vx_random(&rng) * (count - 12));
            float *origin = spine + start * 3;
            float dir[3];
            vx_unit(&rng, dir);
            float ahead[3] = {to[0] - origin[0], to[1] - origin[1], to[2] - origin[2]};
            float ahead_len = sqrtf(ahead[0] * ahead[0] + ahead[1] * ahead[1] + ahead[2] * ahead[2]) + 1e-6f;
            float reach = len * vx_between(&rng, 0.15f, 0.35f);
            float end[3];
            for (int c = 0; c < 3; c++)
                end[c] = origin[c] + (ahead[c] / ahead_len * 0.7f + dir[c] * 0.6f) * reach;
            vx_bolt_points(&rng, origin, end, (float)jag * 1.2f, 4, pts, &n, 65);
            thin = 0.5f;
        }
        float ribbon[65 * 9];
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < n; i++) {
                float *o = ribbon + i * 9;
                float along = (float)i / (n - 1);
                float fade = branch < 0 ? 1 : 1 - along;
                memcpy(o, pts + i * 3, 3 * sizeof(float));
                if (pass == 0) {
                    o[3] = (float)width * 7 * thin * (0.4f + 0.6f * fade);
                    for (int c = 0; c < 3; c++)
                        o[4 + c] = color[c] * (float)intensity * 0.35f;
                    o[7] = fade;
                } else {
                    o[3] = (float)width * thin * (0.3f + 0.7f * fade);
                    for (int c = 0; c < 3; c++)
                        o[4 + c] = (color[c] * 0.5f + 0.5f) * (float)intensity * 2.5f;
                    o[7] = fade;
                }
                o[8] = 0.5f;
            }
            vx_ribbon(ribbon, n, NULL, 0.5f);
        }
    }
    Texture *t = texture_of(texture);
    vx_flush(t ? t->id : 0, 1, 0, 0.1f, 0);
}

/* --- Sprites ------------------------------------------------------------------------------- */
enum { SP_GLOW, SP_DOT, SP_SPARK, SP_SMOKE, SP_FIRE, SP_RING, SP_STAR, SP_FLARE, SP_SHARD,
       SP_FLAKE, SP_CLOUD, SP_RUNE, SP_DROP, SP_BUBBLE, SP_TRAIL, SP_SLASH, SP_PIXEL, SP_COUNT };
static float vx_smooth(float a, float b, float x) {
    float t = fminf(fmaxf((x - a) / (b - a), 0), 1);
    return t * t * (3 - 2 * t);
}
/* Distance from a point to a segment. */
static float vx_segment(float px, float py, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay;
    float t = fminf(fmaxf(((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy + 1e-9f), 0), 1);
    float x = ax + dx * t - px, y = ay + dy * t - py;
    return sqrtf(x * x + y * y);
}
/* One pixel of a sprite: x and y from -1 to 1 (y up), `frame` from 0 to 1 for flipbooks. */
static void vx_sprite_pixel(int kind, float x, float y, float frame, unsigned seed, float pixel,
                            float *rgba) {
    float r = sqrtf(x * x + y * y);
    float a = 0, light = 1;
    switch (kind) {
    case SP_GLOW:
        a = powf(fmaxf(1 - r, 0), 2.2f) * 0.75f + expf(-r * r * 22) * 0.25f;
        break;
    case SP_DOT:
        a = 1 - vx_smooth(0.62f, 0.98f, r);
        break;
    case SP_SPARK:
        a = expf(-y * y * 30) * powf(fmaxf(1 - x * x, 0), 1.5f) + expf(-(x * x * 4 + y * y * 200)) * 0.5f;
        break;
    case SP_SMOKE:
    case SP_CLOUD: {
        float t = kind == SP_SMOKE ? frame : 0.3f;
        float n = sc_fbm3p(x * 1.6f + 3, y * 1.6f + 7, t * 1.2f + (float)(seed % 97), 5, seed, 0);
        float n2 = sc_fbm3p(x * 4 + 11, y * 4 - 5, t * 2.0f, 3, seed + 7, 0);
        float edge = r + n * 0.45f + n2 * 0.1f;
        float reach = kind == SP_SMOKE ? 0.7f + 0.12f * t : 0.72f;
        float m = 1 - vx_smooth(reach - 0.35f, reach + 0.18f, edge);
        float density = m * (0.75f + 0.5f * n + 0.25f * n2);
        if (kind == SP_SMOKE) /* wisps thin out as the puff ages */
            density -= t * 0.35f * (1 - m) + t * 0.2f * fmaxf(0, -n2);
        a = fminf(fmaxf(density, 0), 1);
        light = 0.8f + 0.2f * fminf(fmaxf(n * 2 + 0.5f, 0), 1);
        break;
    }
    case SP_FIRE: {
        float t = frame * 2.0f;
        float n = sc_fbm3p(x * 2.2f, y * 1.6f - t * 2.5f, t * 0.7f, 5, seed, 0);
        float n2 = sc_fbm3p(x * 5, y * 3.5f - t * 4, t, 3, seed + 3, 0);
        float h = (y + 1) * 0.5f; /* 0 at the bottom, 1 at the top */
        float width = 0.78f * powf(fmaxf(1 - h, 0), 0.6f) * vx_smooth(-0.1f, 0.3f, h) + 0.06f;
        float sway = n * 0.35f * h;
        float across = fabsf(x - sway) / (width + n2 * 0.12f + 0.02f);
        float body = 1 - vx_smooth(0.45f, 1.0f, across);
        body *= vx_smooth(0.0f, 0.18f, h + n * 0.1f) * (1 - vx_smooth(0.55f, 1.0f, h + n * 0.35f));
        float heat = fminf(fmaxf(body * (0.75f + 0.55f * n + 0.3f * n2), 0), 1.2f);
        a = fminf(heat * 1.4f, 1);
        light = fminf(0.45f + heat * 0.75f, 1);
        break;
    }
    case SP_RING:
        a = expf(-powf((r - 0.8f) / 0.075f, 2)) + 0.18f * vx_smooth(0.2f, 0.8f, r) * (1 - vx_smooth(0.8f, 0.86f, r));
        break;
    case SP_STAR: {
        float rays = expf(-fabsf(x) * 22) * expf(-fabsf(y) * 2.6f) + expf(-fabsf(y) * 22) * expf(-fabsf(x) * 2.6f);
        float diag = (expf(-fabsf(x - y) * 26) + expf(-fabsf(x + y) * 26)) * expf(-r * 4.5f) * 0.5f;
        a = (rays + diag) * fmaxf(1 - r, 0) + expf(-r * r * 40) + powf(fmaxf(1 - r, 0), 3) * 0.25f;
        break;
    }
    case SP_FLARE: {
        float angle = atan2f(y, x);
        float rays = powf(fabsf(cosf(angle * 3)), 80) * powf(fmaxf(1 - r, 0), 2) * 0.8f;
        float rays2 = powf(fabsf(cosf(angle * 3 + 0.52f)), 140) * powf(fmaxf(1 - r, 0), 3) * 0.4f;
        float ring = expf(-powf((r - 0.62f) / 0.035f, 2)) * 0.22f;
        a = expf(-r * r * 45) + powf(fmaxf(1 - r, 0), 4) * 0.45f + rays + rays2 + ring;
        break;
    }
    case SP_SHARD: {
        /* a convex shard: corners on an ellipse at random angles */
        float corners[7][2];
        unsigned s = seed * 747796405u + 2891336453u;
        float angles[7];
        for (int i = 0; i < 7; i++)
            angles[i] = vx_random(&s) * 6.2831853f;
        for (int i = 0; i < 7; i++)
            for (int j = i + 1; j < 7; j++)
                if (angles[j] < angles[i]) {
                    float tmp = angles[i];
                    angles[i] = angles[j], angles[j] = tmp;
                }
        for (int i = 0; i < 7; i++)
            corners[i][0] = cosf(angles[i]) * 0.92f, corners[i][1] = sinf(angles[i]) * 0.6f;
        float inside = 1e9f;
        for (int i = 0; i < 7; i++) {
            const float *p = corners[i], *q = corners[(i + 1) % 7];
            float ex = q[0] - p[0], ey = q[1] - p[1];
            float len = sqrtf(ex * ex + ey * ey) + 1e-6f;
            float d = ((x - p[0]) * ey - (y - p[1]) * ex) / len; /* negative inside (ccw) */
            inside = fminf(inside, -d);
        }
        a = fminf(fmaxf(inside / (pixel * 1.5f) + 0.5f, 0), 1);
        light = 0.65f + 0.35f * (x * 0.6f + y * 0.8f > 0.1f ? 1.0f : 0.45f);
        break;
    }
    case SP_FLAKE: {
        float best = 1e9f;
        for (int i = 0; i < 6; i++) {
            float ang = i * 1.0471976f + 0.5236f, cx = cosf(ang), cy = sinf(ang);
            best = fminf(best, vx_segment(x, y, 0, 0, cx * 0.92f, cy * 0.92f));
            for (int side = -1; side <= 1; side += 2)
                for (int k = 0; k < 2; k++) {
                    float at = k ? 0.62f : 0.38f, len = k ? 0.2f : 0.28f;
                    float bx = cx * at, by = cy * at, sa = ang + side * 0.8f;
                    best = fminf(best, vx_segment(x, y, bx, by, bx + cosf(sa) * len, by + sinf(sa) * len));
                }
        }
        a = 1 - vx_smooth(0.035f, 0.075f, best);
        a = fmaxf(a, expf(-r * r * 30) * 0.6f);
        break;
    }
    case SP_RUNE: {
        float line = 1e9f;
        line = fminf(line, fabsf(r - 0.94f));
        line = fminf(line, fabsf(r - 0.84f) * 1.3f);
        line = fminf(line, fabsf(r - 0.5f));
        float angle = atan2f(y, x);
        /* ticks between the outer rings */
        float tick = fabsf(fmodf(angle / 6.2831853f * 48 + 48.5f, 1.0f) - 0.5f) * 6.2831853f / 48 * r;
        if (r > 0.84f && r < 0.94f)
            line = fminf(line, tick * 1.2f);
        /* a six-pointed star */
        for (int tri = 0; tri < 2; tri++)
            for (int i = 0; i < 3; i++) {
                float a0 = tri * 1.0472f + i * 2.0944f + 1.5708f, a1 = a0 + 2.0944f;
                line = fminf(line, vx_segment(x, y, cosf(a0) * 0.84f, sinf(a0) * 0.84f, cosf(a1) * 0.84f,
                                              sinf(a1) * 0.84f));
            }
        /* small circles at the points, and glyphs: short arcs */
        for (int i = 0; i < 6; i++) {
            float ang = i * 1.0472f + 1.5708f;
            float cx = cosf(ang) * 0.67f, cy = sinf(ang) * 0.67f;
            line = fminf(line, fabsf(sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) - 0.07f));
        }
        unsigned s = seed;
        for (int i = 0; i < 12; i++) {
            float start = vx_random(&s) * 6.2831853f, span = vx_between(&s, 0.1f, 0.35f);
            float radius = vx_between(&s, 0.56f, 0.78f);
            float rel = fmodf(angle - start + 12.566f, 6.2831853f);
            if (rel < span)
                line = fminf(line, fabsf(r - radius) * 1.4f);
        }
        a = 1 - vx_smooth(0.012f, 0.03f, line);
        a = fmaxf(a, expf(-powf((line) / 0.06f, 2)) * 0.35f);
        a *= 1 - vx_smooth(0.97f, 1.0f, r);
        break;
    }
    case SP_DROP: {
        float body = sqrtf(x * x + (y + 0.3f) * (y + 0.3f));
        float cone = fabsf(x) - (0.9f - y) * 0.42f;
        float shape = y > -0.3f ? fmaxf(cone, -0.0f) + fmaxf(body - 0.6f, -1.0f) * 0.0f : body - 0.55f;
        if (y > -0.3f)
            shape = fminf(body - 0.55f, fmaxf(cone, y - 0.9f));
        a = (1 - vx_smooth(-0.02f, 0.03f, shape)) * 0.85f;
        float spec = expf(-((x + 0.18f) * (x + 0.18f) + (y + 0.12f) * (y + 0.12f)) * 60);
        light = 0.75f + 0.25f * (-x * 0.5f + 0.5f) + spec;
        break;
    }
    case SP_BUBBLE: {
        float rim = expf(-powf((r - 0.86f) / 0.07f, 2)) * 0.8f;
        float spec = expf(-((x + 0.35f) * (x + 0.35f) + (y - 0.38f) * (y - 0.38f)) * 70);
        a = (rim + 0.1f + spec) * (1 - vx_smooth(0.92f, 0.97f, r));
        light = 1;
        break;
    }
    case SP_TRAIL: { /* x along (-1 the head, 1 the tail), y across */
        float n = sc_fbm3p(x * 3, y * 9, 0.5f, 3, seed, 0);
        a = expf(-y * y * 4.5f) * (0.75f + 0.4f * n);
        break;
    }
    case SP_SLASH: { /* y from -1 (the base) to 1 (the tip edge) */
        float v = (y + 1) * 0.5f;
        float n = sc_fbm3p(x * 2.5f, y * 14, 0.5f, 3, seed, 0);
        float body = powf(v, 1.6f) * (0.6f + 0.55f * n) * (1 - vx_smooth(0.9f, 1.0f, v));
        float edge = expf(-powf((v - 0.88f) / 0.035f, 2));
        a = fminf(body * 0.75f + edge, 1);
        break;
    }
    case SP_PIXEL:
        a = fmaxf(fabsf(x), fabsf(y)) < 0.8f ? 1.0f : 0.0f;
        break;
    default:
        a = 1 - r;
        break;
    }
    a = fminf(fmaxf(a, 0), 1);
    rgba[0] = rgba[1] = rgba[2] = fminf(fmaxf(light, 0), 1);
    rgba[3] = a;
}
/* Paints a sprite for particles; flipbooks (smoke and fire) are 4 by 4 frames. Result 0 and 1:
   its columns and rows of frames. */
long ap_vfx_sprite(long kind, long size, long seed) {
    if (!ready())
        return 0;
    if (kind < 0 || kind >= SP_COUNT) {
        fail("there is no particle sprite %ld", kind);
        return 0;
    }
    int frame = (int)(size > 8 ? (size > 512 ? 512 : size) : 8);
    int grid = (kind == SP_SMOKE || kind == SP_FIRE) ? 4 : 1;
    int w = frame * grid, h = frame * grid;
    unsigned char *rgba = malloc((size_t)w * h * 4);
    float pixel = 2.0f / frame;
    for (int fy = 0; fy < grid; fy++)
        for (int fx = 0; fx < grid; fx++) {
            float t = grid > 1 ? (float)(fy * grid + fx) / (grid * grid - 1) : 0;
            for (int py = 0; py < frame; py++)
                for (int px = 0; px < frame; px++) {
                    float x = ((px + 0.5f) / frame) * 2 - 1, y = 1 - ((py + 0.5f) / frame) * 2;
                    float c[4];
                    if (kind == SP_TRAIL || kind == SP_SLASH)
                        vx_sprite_pixel((int)kind, x, -y, t, (unsigned)seed, pixel, c);
                    else
                        vx_sprite_pixel((int)kind, x, y, t, (unsigned)seed, pixel, c);
                    if (grid > 1) /* frames fade at their borders so they never bleed */
                        c[3] *= vx_smooth(1.0f, 0.93f, fmaxf(fabsf(x), fabsf(y)));
                    unsigned char *o = rgba + ((size_t)(fy * frame + py) * w + fx * frame + px) * 4;
                    for (int i = 0; i < 4; i++)
                        o[i] = (unsigned char)(fminf(fmaxf(c[i], 0), 1) * 255 + 0.5f);
                }
        }
    int id = texture_create(rgba, w, h, true);
    free(rgba);
    if (!id)
        return 0;
    glBindTexture_(GL_TEXTURE_2D, A.textures[id].id);
    glGenerateMipmap_(GL_TEXTURE_2D);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 0x2703 /* LINEAR_MIPMAP_LINEAR */);
    A.result[0] = (float)grid, A.result[1] = (float)grid;
    return id;
}

/* A point light whose color may be brighter than white (for flashes and fires with effects on). */
void ap_light_glow(long index, double x, double y, double z, double r, double g, double b,
                   double range) {
    if (index < 0 || index >= AP_MAX_LIGHTS) {
        fail("light index must be between 0 and %d", AP_MAX_LIGHTS - 1);
        return;
    }
    A.light_on[index] = range > 0 && (r > 0 || g > 0 || b > 0);
    A.light_position[index][0] = (float)x, A.light_position[index][1] = (float)y;
    A.light_position[index][2] = (float)z, A.light_position[index][3] = (float)range;
    A.light_color[index][0] = (float)fmax(r, 0), A.light_color[index][1] = (float)fmax(g, 0);
    A.light_color[index][2] = (float)fmax(b, 0);
}

/* Which effect holds each point light and how much it wants it, so the brightest and briefest
   get lights when there are too few. Owners are numbers from ap_vfx_light_owner(). */
static long vx_light_owners[AP_MAX_LIGHTS];
static double vx_light_wants[AP_MAX_LIGHTS];
static long vx_light_next = 0;
long ap_vfx_light_owner(void) {
    return ++vx_light_next;
}
/* The light `owner` may use, of those in `mask` (a bit for each), wanting it `priority` much:
   its index, or -1. A stronger want takes the weakest light held by another. */
long ap_vfx_light_take(long owner, double priority, long mask) {
    int weakest = -1;
    for (int i = 0; i < AP_MAX_LIGHTS; i++) {
        if (!(mask & (1L << i)))
            continue;
        if (vx_light_owners[i] == owner) {
            vx_light_wants[i] = priority;
            return i;
        }
        if (weakest >= 0 && vx_light_owners[weakest] == 0)
            continue;
        if (weakest < 0 || vx_light_owners[i] == 0 || vx_light_wants[i] < vx_light_wants[weakest])
            weakest = i;
    }
    if (weakest < 0 || (vx_light_owners[weakest] != 0 && vx_light_wants[weakest] >= priority))
        return -1;
    vx_light_owners[weakest] = owner;
    vx_light_wants[weakest] = priority;
    return weakest;
}
/* Gives a light back, if `owner` still holds it, and puts it out. */
void ap_vfx_light_give(long slot, long owner) {
    if (slot < 0 || slot >= AP_MAX_LIGHTS || vx_light_owners[slot] != owner)
        return;
    vx_light_owners[slot] = 0;
    A.light_on[slot] = false;
}

static void vfx_close(void) {
    for (int i = 0; i < AP_MAX_LIGHTS; i++)
        vx_light_owners[i] = 0;
    for (int i = 1; i < VX_MAX_EMITTERS; i++)
        if (VX.emitters[i].used) {
            free(VX.emitters[i].items);
            free(VX.emitters[i].trails);
        }
    if (VX.program) {
        glDeleteProgram_(VX.program);
        glDeleteVertexArrays_(1, &VX.vao);
        glDeleteBuffers_(1, &VX.vbo);
    }
    if (VX.depth_fbo) {
        glDeleteFramebuffers_(1, &VX.depth_fbo);
        glDeleteTextures_(1, &VX.depth_texture);
        glDeleteFramebuffers_(1, &VX.color_fbo);
        glDeleteTextures_(1, &VX.color_texture);
    }
    free(VX.verts);
    free(VX.order);
    free(VX.keys);
    memset(&VX, 0, sizeof VX);
}

/* --- Models -------------------------------------------------------------------------------- */
#include "model.h"

static Model *model_of(long id) {
    return id > 0 && id < AP_MAX_MODELS ? A.models[id] : NULL;
}
static Model *model_or_fail(long id) {
    Model *model = model_of(id);
    if (!model)
        fail("using a model that is not loaded (or was freed)");
    return model;
}
/* Loads a glTF 2.0 model (.gltf or .glb) or an OBJ model with its MTL materials. */
long ap_model_load(const char *path) {
    if (!ready())
        return 0;
    int slot = 0;
    for (int i = 1; i < AP_MAX_MODELS && !slot; i++)
        if (!A.models[i])
            slot = i;
    if (!slot) {
        fail("too many models (%d)", AP_MAX_MODELS - 1);
        return 0;
    }
    size_t length = strlen(path);
    bool obj = length > 4 && SDL_strcasecmp(path + length - 4, ".obj") == 0;
    char error[512] = "";
    Model *model = obj ? load_obj(path, error, sizeof error) : load_gltf(path, error, sizeof error);
    if (!model) {
        fail("%s", error);
        return 0;
    }
    model_bounds(model);
    A.models[slot] = model;
    return slot;
}
void ap_model_free(long id) {
    Model *model = model_of(id);
    if (!model)
        return;
    if (A.in3d)
        flush3();
    model_destroy(model);
    A.models[id] = NULL;
}
long ap_model_triangles(long id) {
    Model *model = model_of(id);
    long total = 0;
    for (int i = 0; model && i < model->primitive_count; i++)
        total += ap_mesh_triangles(model->primitives[i].mesh);
    return total;
}
/* The box around the model as loaded: results 0 to 2 are its low corner, 3 to 5 its high. */
void ap_model_bounds(long id) {
    Model *model = model_or_fail(id);
    if (!model)
        return;
    memcpy(A.result, model->low, 3 * sizeof(float));
    memcpy(A.result + 3, model->high, 3 * sizeof(float));
}
long ap_model_material_count(long id) {
    Model *model = model_of(id);
    return model ? model->material_count : 0;
}
/* Material `index` of the model, to change its settings (it stays the model's). */
long ap_model_material(long id, long index) {
    Model *model = model_of(id);
    return model && index >= 0 && index < model->material_count ? model->materials[index] : 0;
}
long ap_model_clip_count(long id) {
    Model *model = model_of(id);
    return model ? model->clip_count : 0;
}
const char *ap_model_clip_name(long id, long clip) {
    Model *model = model_of(id);
    return model && clip >= 0 && clip < model->clip_count ? model->clips[clip].name : "";
}
/* The clip's glTF "extras" as JSON text ("" when it has none): where frame data can live. */
const char *ap_model_clip_extras(long id, long clip) {
    Model *model = model_of(id);
    return model && clip >= 0 && clip < model->clip_count && model->clips[clip].extras
               ? model->clips[clip].extras
               : "";
}
double ap_model_clip_length(long id, long clip) {
    Model *model = model_of(id);
    return model && clip >= 0 && clip < model->clip_count ? model->clips[clip].length : 0;
}
/* The clip with a name, or -1. */
long ap_model_clip_find(long id, const char *name) {
    Model *model = model_of(id);
    for (int i = 0; model && i < model->clip_count; i++)
        if (!strcmp(model->clips[i].name, name))
            return i;
    return -1;
}
long ap_model_node_count(long id) {
    Model *model = model_of(id);
    return model ? model->node_count : 0;
}
const char *ap_model_node_name(long id, long node) {
    Model *model = model_of(id);
    return model && node >= 0 && node < model->node_count ? model->nodes[node].name : "";
}
long ap_model_node_find(long id, const char *name) {
    Model *model = model_of(id);
    for (int i = 0; model && i < model->node_count; i++)
        if (!strcmp(model->nodes[i].name, name))
            return i;
    return -1;
}
/* Back to the pose the model was loaded in. */
void ap_model_reset(long id) {
    Model *model = model_or_fail(id);
    if (!model)
        return;
    for (int i = 0; i < model->node_count; i++) {
        Node *n = &model->nodes[i];
        memcpy(n->t, n->rest_t, sizeof n->t);
        memcpy(n->r, n->rest_r, sizeof n->r);
        memcpy(n->s, n->rest_s, sizeof n->s);
    }
    model->posed = false;
}
/* Poses the model as clip `clip` is at `time` seconds (wrapped around when `loop`), mixed into
   the current pose by `weight` (1 replaces it; less blends toward it, for crossfades). Nodes the
   clip does not move keep their pose. */
void ap_model_animate(long id, long clip, double time, double weight, bool loop) {
    Model *model = model_or_fail(id);
    if (!model)
        return;
    if (clip < 0 || clip >= model->clip_count) {
        fail("the model has no animation %ld (it has %d)", clip, model->clip_count);
        return;
    }
    Clip *c = &model->clips[clip];
    float t = (float)time;
    if (loop && c->length > 0) {
        t = fmodf(t, c->length);
        if (t < 0)
            t += c->length;
    }
    float w = (float)fmin(fmax(weight, 0), 1);
    if (w <= 0)
        return;
    for (int i = 0; i < c->channel_count; i++) {
        Channel *channel = &c->channels[i];
        Node *n = &model->nodes[channel->node];
        float value[4];
        sample(channel, t, value);
        float *target = channel->path == PATH_TRANSLATION ? n->t
                        : channel->path == PATH_ROTATION  ? n->r
                                                          : n->s;
        int width = channel->path == PATH_ROTATION ? 4 : 3;
        if (channel->path == PATH_ROTATION) {
            float dot = 0;
            for (int k = 0; k < 4; k++)
                dot += target[k] * value[k];
            if (dot < 0)
                for (int k = 0; k < 4; k++)
                    value[k] = -value[k];
        }
        for (int k = 0; k < width; k++)
            target[k] += (value[k] - target[k]) * w;
        if (channel->path == PATH_ROTATION)
            quat_normalize(target);
        n->has_matrix = false;
    }
    model->posed = false;
}
/* Sets a node's own translation, rotation (a quaternion), and scale, relative to its parent. */
void ap_model_node_set(long id, long node, double tx, double ty, double tz, double qx, double qy,
                       double qz, double qw, double sx, double sy, double sz) {
    Model *model = model_or_fail(id);
    if (!model)
        return;
    if (node < 0 || node >= model->node_count) {
        fail("the model has no node %ld", node);
        return;
    }
    Node *n = &model->nodes[node];
    n->t[0] = (float)tx, n->t[1] = (float)ty, n->t[2] = (float)tz;
    n->r[0] = (float)qx, n->r[1] = (float)qy, n->r[2] = (float)qz, n->r[3] = (float)qw;
    quat_normalize(n->r);
    n->s[0] = (float)sx, n->s[1] = (float)sy, n->s[2] = (float)sz;
    n->has_matrix = false;
    model->posed = false;
}
/* A node's own transform: results 0 to 2 translation, 3 to 6 rotation, 7 to 9 scale. */
void ap_model_node_local(long id, long node) {
    Model *model = model_or_fail(id);
    if (!model || node < 0 || node >= model->node_count)
        return;
    Node *n = &model->nodes[node];
    memcpy(A.result, n->t, 3 * sizeof(float));
    memcpy(A.result + 3, n->r, 4 * sizeof(float));
    memcpy(A.result + 7, n->s, 3 * sizeof(float));
}
/* A node's transform in the model's space, in the current pose: results 0 to 15, column-major. */
void ap_model_node_world(long id, long node) {
    Model *model = model_or_fail(id);
    if (!model)
        return;
    if (node < 0 || node >= model->node_count) {
        fail("the model has no node %ld", node);
        return;
    }
    model_pose(model);
    memcpy(A.result, model->nodes[node].world, 16 * sizeof(float));
}
/* Draws every primitive of the model: opaque ones first, then see-through ones. `base` is the
   placement (for instanced draws, what each instance's matrix applies to). */
static void draw_model(Model *model, const float *base, long material, const unsigned char *tint,
                       int instances) {
    model_pose(model);
    Material *override = material_of(material);
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < model->node_count; k++) {
            Node *n = &model->nodes[model->order[k]];
            if (n->mesh < 0)
                continue;
            ModelMesh *mesh = &model->meshes[n->mesh];
            bool skinned = n->skin >= 0 && model->skins[n->skin].count > 0;
            bool joints_ready = false;
            float matrix[16];
            if (skinned) /* skinned vertices are placed by their joints, not by the node */
                memcpy(matrix, base, sizeof matrix);
            else
                m4_multiply(matrix, base, n->world);
            for (int p = mesh->first; p < mesh->first + mesh->count; p++) {
                Primitive *primitive = &model->primitives[p];
                Material *m = override ? override : material_of(primitive->material);
                if ((m && m->blend && !A.shadow_pass) != (pass == 1))
                    continue;
                Mesh *gpu = mesh_of(primitive->mesh);
                if (!gpu)
                    continue;
                if (skinned && gpu->skinned && !joints_ready) {
                    Skin *skin = &model->skins[n->skin];
                    static float joints[AP_MAX_JOINTS * 16];
                    for (int j = 0; j < skin->count; j++)
                        m4_multiply(joints + j * 16, model->nodes[skin->joints[j]].world,
                                    skin->inverse_bind + j * 16);
                    glBindTexture_(GL_TEXTURE_2D, A.joint_texture);
                    glTexSubImage2D_(GL_TEXTURE_2D, 0, 0, 0, skin->count * 4, 1, GL_RGBA, GL_FLOAT,
                                     joints);
                    joints_ready = true;
                }
                Draw3 d = {matrix, white(), tint, true, instances > 0, skinned && gpu->skinned, m};
                draw_mesh(gpu, &d, instances);
            }
        }
}
/* Draws a model like ap_mesh_draw; material 0 keeps the model's own materials. */
void ap_model_draw(long id, long material, double x, double y, double z, double rx, double ry,
                   double rz, double sx, double sy, double sz, long r, long g, long b, long a) {
    if (!in3d())
        return;
    Model *model = model_or_fail(id);
    if (!model)
        return;
    flush3();
    AP_COLOR(color);
    float base[16];
    memcpy(base, A.model[A.model_depth], sizeof base);
    placement(base, x, y, z, rx, ry, rz, sx, sy, sz);
    draw_model(model, base, material, color, 0);
}
/* Draws a model placed by a matrix (after the current 3D transform). */
void ap_model_draw_matrix(long id, long material, ApMatrix placement, long r, long g, long b,
                          long a) {
    if (!in3d())
        return;
    Model *model = model_or_fail(id);
    if (!model)
        return;
    flush3();
    AP_COLOR(color);
    float local[16], base[16];
    matrix_floats(local, &placement);
    m4_multiply(base, A.model[A.model_depth], local);
    draw_model(model, base, material, color, 0);
}
/* A node's parent (-1 for a root). */
long ap_model_node_parent(long id, long node) {
    Model *model = model_of(id);
    return model && node >= 0 && node < model->node_count ? model->nodes[node].parent : -1;
}
/* The node `k`th in an order where parents come before their children. */
long ap_model_node_order(long id, long k) {
    Model *model = model_of(id);
    return model && k >= 0 && k < model->node_count ? model->order[k] : -1;
}
/* A node's transform as loaded: results 0 to 2 translation, 3 to 6 rotation, 7 to 9 scale. */
void ap_model_node_rest(long id, long node) {
    Model *model = model_or_fail(id);
    if (!model || node < 0 || node >= model->node_count)
        return;
    Node *n = &model->nodes[node];
    memcpy(A.result, n->rest_t, 3 * sizeof(float));
    memcpy(A.result + 3, n->rest_r, 4 * sizeof(float));
    memcpy(A.result + 7, n->rest_s, 3 * sizeof(float));
}
/* Draws a model once per matrix, like ap_mesh_draw_many (all in the same pose). */
void ap_model_draw_many(long id, long material, const void *matrices, long count,
                        const void *colors, long color_count, long r, long g, long b, long a) {
    if (!in3d())
        return;
    Model *model = model_or_fail(id);
    if (!model)
        return;
    flush3();
    if (!matrices || !fill_instances((const double *)matrices, count, (const long long *)colors,
                                     color_count))
        return;
    AP_COLOR(color);
    float identity[16];
    m4_identity(identity);
    draw_model(model, identity, material, color, (int)count);
}

/* --- Collision worlds ---------------------------------------------------------------------- */
/* Static triangles (boxes, meshes, models, or loose
   triangles) in a bounding volume hierarchy, with ray casts, sphere tests and sweeps, and
   capsule movement that slides along walls, stands on slopes, climbs steps, and keeps to the
   ground going down. Worlds do not need a window except to add meshes and
   models (whose triangles are read back from the graphics card), so a game server can use
   them with boxes and triangles alone. Everything is double precision. */

#define AP_MAX_WORLDS 64

typedef struct {
    double a[3], b[3], c[3], n[3];
    int group;
} Tri;
typedef struct {
    double low[3], high[3];
    int left, right; /* children; a leaf has left = -1 and its triangles in order[first..] */
    int first, count;
} BvhNode;
typedef struct {
    bool used, dirty;
    Tri *tris;
    int count, capacity;
    bool *off; /* by group */
    int groups, group_capacity;
    BvhNode *nodes;
    int node_count, node_capacity;
    int *order;
} World;
static World worlds[AP_MAX_WORLDS];
static double world_results[16];
static int *world_found;
static int world_found_count, world_found_capacity;

/* --- Vectors ------------------------------------------------------------------------------- */
static void d3_sub(double *o, const double *a, const double *b) {
    o[0] = a[0] - b[0], o[1] = a[1] - b[1], o[2] = a[2] - b[2];
}
static void d3_add_scaled(double *o, const double *a, const double *b, double s) {
    o[0] = a[0] + b[0] * s, o[1] = a[1] + b[1] * s, o[2] = a[2] + b[2] * s;
}
static double d3_dot(const double *a, const double *b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
static void d3_cross(double *o, const double *a, const double *b) {
    double r[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    memcpy(o, r, sizeof r);
}
static double d3_length(const double *a) {
    return sqrt(d3_dot(a, a));
}
static void d3_copy(double *o, const double *a) {
    memcpy(o, a, 3 * sizeof(double));
}
static double clamp01(double x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

/* --- Building ------------------------------------------------------------------------------ */
static World *world_of(long id) {
    if (id > 0 && id < AP_MAX_WORLDS && worlds[id].used)
        return &worlds[id];
    fail("using a collision world that does not exist (or was freed)");
    return NULL;
}
long ap_world_new(void) {
    for (int i = 1; i < AP_MAX_WORLDS; i++)
        if (!worlds[i].used) {
            memset(&worlds[i], 0, sizeof worlds[i]);
            worlds[i].used = true;
            worlds[i].groups = 1; /* group 0 is never handed out */
            return i;
        }
    fail("too many collision worlds (%d)", AP_MAX_WORLDS - 1);
    return 0;
}
void ap_world_free(long id) {
    if (id <= 0 || id >= AP_MAX_WORLDS || !worlds[id].used)
        return;
    World *w = &worlds[id];
    free(w->tris);
    free(w->off);
    free(w->nodes);
    free(w->order);
    memset(w, 0, sizeof *w);
}
/* A new group: the triangles added with it can be removed or switched off together. */
long ap_world_group(long id) {
    World *w = world_of(id);
    if (!w)
        return 0;
    if (w->groups >= w->group_capacity) {
        w->group_capacity = w->group_capacity ? w->group_capacity * 2 : 64;
        w->off = realloc(w->off, (size_t)w->group_capacity * sizeof(bool));
    }
    w->off[w->groups] = false;
    return w->groups++;
}
static bool group_ok(World *w, long group) {
    if (group > 0 && group < w->groups)
        return true;
    fail("collision group %ld is not one of this world's", group);
    return false;
}
/* Adds a triangle (degenerate ones are skipped). */
static void world_add(World *w, int group, const double *a, const double *b, const double *c) {
    double e1[3], e2[3], n[3];
    d3_sub(e1, b, a);
    d3_sub(e2, c, a);
    d3_cross(n, e1, e2);
    double length = d3_length(n);
    if (length < 1e-12)
        return;
    if (w->count == w->capacity) {
        w->capacity = w->capacity ? w->capacity * 2 : 256;
        w->tris = realloc(w->tris, (size_t)w->capacity * sizeof(Tri));
    }
    Tri *t = &w->tris[w->count++];
    d3_copy(t->a, a);
    d3_copy(t->b, b);
    d3_copy(t->c, c);
    for (int i = 0; i < 3; i++)
        t->n[i] = n[i] / length;
    t->group = group;
    w->dirty = true;
}
static void transform_point(double *out, const float *m, const double *p) {
    double r[3];
    for (int row = 0; row < 3; row++)
        r[row] = m[row] * p[0] + m[4 + row] * p[1] + m[8 + row] * p[2] + m[12 + row];
    d3_copy(out, r);
}
/* A box: the unit cube centered on the origin, placed like a drawn mesh. */
void ap_world_box(long id, long group, double x, double y, double z, double rx, double ry,
                  double rz, double sx, double sy, double sz) {
    World *w = world_of(id);
    if (!w || !group_ok(w, group))
        return;
    float m[16];
    m4_identity(m);
    placement(m, x, y, z, rx, ry, rz, sx, sy, sz);
    double corner[8][3];
    for (int i = 0; i < 8; i++) {
        double p[3] = {i & 1 ? 0.5 : -0.5, i & 2 ? 0.5 : -0.5, i & 4 ? 0.5 : -0.5};
        transform_point(corner[i], m, p);
    }
    /* Each face as two triangles, wound outward. */
    static const int faces[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4},
                                    {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    for (int f = 0; f < 6; f++) {
        const int *q = faces[f];
        world_add(w, (int)group, corner[q[0]], corner[q[1]], corner[q[2]]);
        world_add(w, (int)group, corner[q[0]], corner[q[2]], corner[q[3]]);
    }
}
/* Loose triangles: `count` points (doubles, three per point), three per triangle. */
void ap_world_triangles(long id, long group, const void *points, long count) {
    World *w = world_of(id);
    if (!w || !group_ok(w, group) || !points)
        return;
    const double *p = (const double *)points;
    for (long i = 0; i + 2 < count; i += 3)
        world_add(w, (int)group, p + i * 3, p + i * 3 + 3, p + i * 3 + 6);
}
/* The triangles of a mesh on the graphics card, placed by `m`. */
static void world_add_mesh(World *w, int group, const Mesh *mesh, const float *m) {
    if (!mesh || mesh->index_count < 3)
        return;
    Vertex3 *vertices = malloc((size_t)mesh->vertex_count * sizeof(Vertex3));
    unsigned *indices = malloc((size_t)mesh->index_count * sizeof(unsigned));
    glBindBuffer_(0x8F36 /* GL_COPY_READ_BUFFER */, mesh->vbo);
    glGetBufferSubData_(0x8F36, 0, (ptrdiff_t)mesh->vertex_count * (ptrdiff_t)sizeof(Vertex3),
                        vertices);
    glBindBuffer_(0x8F36, mesh->ebo);
    glGetBufferSubData_(0x8F36, 0, (ptrdiff_t)mesh->index_count * (ptrdiff_t)sizeof(unsigned),
                        indices);
    glBindBuffer_(0x8F36, 0);
    for (int i = 0; i + 2 < mesh->index_count; i += 3) {
        double p[3][3];
        for (int k = 0; k < 3; k++) {
            unsigned index = indices[i + k];
            if (index >= (unsigned)mesh->vertex_count)
                goto next;
            const Vertex3 *v = &vertices[index];
            double local[3] = {v->x, v->y, v->z};
            transform_point(p[k], m, local);
        }
        world_add(w, group, p[0], p[1], p[2]);
    next:;
    }
    free(vertices);
    free(indices);
}
void ap_world_mesh(long id, long group, long mesh, double x, double y, double z, double rx,
                   double ry, double rz, double sx, double sy, double sz) {
    World *w = world_of(id);
    if (!w || !group_ok(w, group) || !ready())
        return;
    Mesh *gpu = mesh_of(mesh);
    if (!gpu) {
        fail("adding a mesh that does not exist (or was freed) to a collision world");
        return;
    }
    float m[16];
    m4_identity(m);
    placement(m, x, y, z, rx, ry, rz, sx, sy, sz);
    world_add_mesh(w, (int)group, gpu, m);
}
/* A model's triangles in its current pose (skinned meshes in their bind pose). */
void ap_world_model(long id, long group, long model_id, double x, double y, double z, double rx,
                    double ry, double rz, double sx, double sy, double sz) {
    World *w = world_of(id);
    if (!w || !group_ok(w, group) || !ready())
        return;
    Model *model = model_or_fail(model_id);
    if (!model)
        return;
    model_pose(model);
    float base[16];
    m4_identity(base);
    placement(base, x, y, z, rx, ry, rz, sx, sy, sz);
    for (int k = 0; k < model->node_count; k++) {
        Node *n = &model->nodes[k];
        if (n->mesh < 0)
            continue;
        ModelMesh *mesh = &model->meshes[n->mesh];
        bool skinned = n->skin >= 0 && model->skins[n->skin].count > 0;
        float m[16];
        if (skinned)
            memcpy(m, base, sizeof m);
        else
            m4_multiply(m, base, n->world);
        for (int p = mesh->first; p < mesh->first + mesh->count; p++)
            world_add_mesh(w, (int)group, mesh_of(model->primitives[p].mesh), m);
    }
}
/* Takes a group's triangles out of the world (the group can be added to again). */
void ap_world_remove(long id, long group) {
    World *w = world_of(id);
    if (!w || !group_ok(w, group))
        return;
    int kept = 0;
    for (int i = 0; i < w->count; i++)
        if (w->tris[i].group != group)
            w->tris[kept++] = w->tris[i];
    w->count = kept;
    w->dirty = true;
}
/* Switches a group off (a door that opened) or back on, without rebuilding anything. */
void ap_world_enable(long id, long group, bool on) {
    World *w = world_of(id);
    if (w && group_ok(w, group))
        w->off[group] = !on;
}
void ap_world_clear(long id) {
    World *w = world_of(id);
    if (!w)
        return;
    w->count = 0;
    w->dirty = true;
}
long ap_world_count(long id) {
    World *w = world_of(id);
    return w ? w->count : 0;
}

/* --- The hierarchy --------------------------------------------------------------------------- */
static void tri_bounds(const Tri *t, double *low, double *high) {
    for (int c = 0; c < 3; c++) {
        low[c] = fmin(t->a[c], fmin(t->b[c], t->c[c]));
        high[c] = fmax(t->a[c], fmax(t->b[c], t->c[c]));
    }
}
static double tri_center(const Tri *t, int axis) {
    return (t->a[axis] + t->b[axis] + t->c[axis]) / 3;
}
static int bvh_node(World *w) {
    if (w->node_count == w->node_capacity) {
        w->node_capacity = w->node_capacity ? w->node_capacity * 2 : 256;
        w->nodes = realloc(w->nodes, (size_t)w->node_capacity * sizeof(BvhNode));
    }
    return w->node_count++;
}
static World *sorting_world;
static int sorting_axis;
static int by_center(const void *x, const void *y) {
    double a = tri_center(&sorting_world->tris[*(const int *)x], sorting_axis);
    double b = tri_center(&sorting_world->tris[*(const int *)y], sorting_axis);
    return a < b ? -1 : a > b;
}
static int bvh_build(World *w, int first, int count) {
    int index = bvh_node(w);
    BvhNode node = {{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}, -1, -1,
                    first, count};
    double center_low[3] = {INFINITY, INFINITY, INFINITY},
           center_high[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (int i = first; i < first + count; i++) {
        const Tri *t = &w->tris[w->order[i]];
        double low[3], high[3];
        tri_bounds(t, low, high);
        for (int c = 0; c < 3; c++) {
            node.low[c] = fmin(node.low[c], low[c]);
            node.high[c] = fmax(node.high[c], high[c]);
            double m = tri_center(t, c);
            center_low[c] = fmin(center_low[c], m);
            center_high[c] = fmax(center_high[c], m);
        }
    }
    if (count > 4) {
        int axis = 0;
        for (int c = 1; c < 3; c++)
            if (center_high[c] - center_low[c] > center_high[axis] - center_low[axis])
                axis = c;
        if (center_high[axis] > center_low[axis]) {
            sorting_world = w;
            sorting_axis = axis;
            qsort(w->order + first, (size_t)count, sizeof(int), by_center);
            int half = count / 2;
            int left = bvh_build(w, first, half);
            int right = bvh_build(w, first + half, count - half);
            node.left = left;
            node.right = right;
        }
    }
    w->nodes[index] = node; /* after the children: building them can move the array */
    return index;
}
static void world_ready(World *w) {
    if (!w->dirty)
        return;
    w->dirty = false;
    w->node_count = 0;
    w->order = realloc(w->order, (size_t)(w->count ? w->count : 1) * sizeof(int));
    for (int i = 0; i < w->count; i++)
        w->order[i] = i;
    if (w->count > 0)
        bvh_build(w, 0, w->count);
}
/* The enabled triangles whose bounds meet a box, into world_found. */
static void world_query(World *w, const double *low, const double *high) {
    world_ready(w);
    world_found_count = 0;
    if (w->count == 0)
        return;
    int stack[128], depth = 0;
    stack[depth++] = 0;
    while (depth > 0) {
        const BvhNode *node = &w->nodes[stack[--depth]];
        bool apart = false;
        for (int c = 0; c < 3; c++)
            if (node->low[c] > high[c] || node->high[c] < low[c])
                apart = true;
        if (apart)
            continue;
        if (node->left < 0) {
            for (int i = node->first; i < node->first + node->count; i++) {
                const Tri *t = &w->tris[w->order[i]];
                if (w->off[t->group])
                    continue;
                double tl[3], th[3];
                tri_bounds(t, tl, th);
                if (tl[0] > high[0] || th[0] < low[0] || tl[1] > high[1] || th[1] < low[1] ||
                    tl[2] > high[2] || th[2] < low[2])
                    continue;
                if (world_found_count == world_found_capacity) {
                    world_found_capacity = world_found_capacity ? world_found_capacity * 2 : 256;
                    world_found = realloc(world_found, (size_t)world_found_capacity * sizeof(int));
                }
                world_found[world_found_count++] = w->order[i];
            }
        } else if (depth + 2 <= 128) {
            stack[depth++] = node->left;
            stack[depth++] = node->right;
        }
    }
}

/* --- Closest points ------------------------------------------------------------------------ */
/* The point of triangle abc closest to p (Ericson, Real-Time Collision Detection 5.1.5). */
static void closest_on_triangle(double *out, const double *p, const double *a, const double *b,
                                const double *c) {
    double ab[3], ac[3], ap[3], bp[3], cp[3];
    d3_sub(ab, b, a);
    d3_sub(ac, c, a);
    d3_sub(ap, p, a);
    double d1 = d3_dot(ab, ap), d2 = d3_dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) {
        d3_copy(out, a);
        return;
    }
    d3_sub(bp, p, b);
    double d3 = d3_dot(ab, bp), d4 = d3_dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) {
        d3_copy(out, b);
        return;
    }
    double vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        d3_add_scaled(out, a, ab, d1 / (d1 - d3));
        return;
    }
    d3_sub(cp, p, c);
    double d5 = d3_dot(ab, cp), d6 = d3_dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) {
        d3_copy(out, c);
        return;
    }
    double vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        d3_add_scaled(out, a, ac, d2 / (d2 - d6));
        return;
    }
    double va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) {
        double bc[3];
        d3_sub(bc, c, b);
        d3_add_scaled(out, b, bc, (d4 - d3) / ((d4 - d3) + (d5 - d6)));
        return;
    }
    double denominator = 1 / (va + vb + vc), v = vb * denominator, w = vc * denominator;
    for (int i = 0; i < 3; i++)
        out[i] = a[i] + ab[i] * v + ac[i] * w;
}
/* The closest points of segments p1q1 and p2q2 (Ericson 5.1.9). */
static void closest_segments(double *c1, double *c2, const double *p1, const double *q1,
                             const double *p2, const double *q2) {
    double d1[3], d2[3], r[3];
    d3_sub(d1, q1, p1);
    d3_sub(d2, q2, p2);
    d3_sub(r, p1, p2);
    double a = d3_dot(d1, d1), e = d3_dot(d2, d2), f = d3_dot(d2, r), s, t;
    if (a <= 1e-18 && e <= 1e-18) {
        s = t = 0;
    } else if (a <= 1e-18) {
        s = 0;
        t = clamp01(f / e);
    } else {
        double c = d3_dot(d1, r);
        if (e <= 1e-18) {
            t = 0;
            s = clamp01(-c / a);
        } else {
            double b = d3_dot(d1, d2), denominator = a * e - b * b;
            s = denominator > 1e-18 ? clamp01((b * f - c * e) / denominator) : 0;
            t = (b * s + f) / e;
            if (t < 0) {
                t = 0;
                s = clamp01(-c / a);
            } else if (t > 1) {
                t = 1;
                s = clamp01((b - c) / a);
            }
        }
    }
    d3_add_scaled(c1, p1, d1, s);
    d3_add_scaled(c2, p2, d2, t);
}
/* Where segment pq crosses the triangle (t along it), or -1. */
static double segment_crosses(const Tri *tri, const double *p, const double *q) {
    double d[3], e1[3], e2[3], h[3], s[3], k[3];
    d3_sub(d, q, p);
    d3_sub(e1, tri->b, tri->a);
    d3_sub(e2, tri->c, tri->a);
    d3_cross(h, d, e2);
    double a = d3_dot(e1, h);
    if (fabs(a) < 1e-14)
        return -1;
    double f = 1 / a;
    d3_sub(s, p, tri->a);
    double u = f * d3_dot(s, h);
    if (u < 0 || u > 1)
        return -1;
    d3_cross(k, s, e1);
    double v = f * d3_dot(d, k);
    if (v < 0 || u + v > 1)
        return -1;
    double t = f * d3_dot(e2, k);
    return t >= 0 && t <= 1 ? t : -1;
}
/* The closest points of segment pq (on_segment) and a triangle (on_tri); returns the distance. */
static double segment_triangle(double *on_segment, double *on_tri, const Tri *tri,
                               const double *p, const double *q) {
    double t = segment_crosses(tri, p, q);
    if (t >= 0) {
        double d[3];
        d3_sub(d, q, p);
        d3_add_scaled(on_segment, p, d, t);
        d3_copy(on_tri, on_segment);
        return 0;
    }
    double best = INFINITY, cs[3], ct[3], gap[3];
    const double *ends[2] = {p, q};
    for (int i = 0; i < 2; i++) {
        closest_on_triangle(ct, ends[i], tri->a, tri->b, tri->c);
        d3_sub(gap, ends[i], ct);
        double distance = d3_length(gap);
        if (distance < best) {
            best = distance;
            d3_copy(on_segment, ends[i]);
            d3_copy(on_tri, ct);
        }
    }
    const double *corners[3] = {tri->a, tri->b, tri->c};
    for (int i = 0; i < 3; i++) {
        closest_segments(cs, ct, p, q, corners[i], corners[(i + 1) % 3]);
        d3_sub(gap, cs, ct);
        double distance = d3_length(gap);
        if (distance < best) {
            best = distance;
            d3_copy(on_segment, cs);
            d3_copy(on_tri, ct);
        }
    }
    return best;
}

/* --- Queries ------------------------------------------------------------------------------- */
/* The nearest triangle along a ray within `reach`: its distance, or -1. Results: the point
   (0-2), the surface's normal facing the ray (3-5), and the group (6). */
double ap_world_raycast(long id, double ox, double oy, double oz, double dx, double dy, double dz,
                        double reach) {
    World *w = world_of(id);
    if (!w)
        return -1;
    double origin[3] = {ox, oy, oz}, direction[3] = {dx, dy, dz};
    double length = d3_length(direction);
    if (length < 1e-12 || reach <= 0)
        return -1;
    for (int i = 0; i < 3; i++)
        direction[i] /= length;
    world_ready(w);
    if (w->count == 0)
        return -1;
    double best = reach;
    int hit = -1;
    int stack[128], depth = 0;
    stack[depth++] = 0;
    while (depth > 0) {
        const BvhNode *node = &w->nodes[stack[--depth]];
        double near = 0, far = best;
        bool miss = false;
        for (int c = 0; c < 3 && !miss; c++) {
            if (fabs(direction[c]) < 1e-15) {
                if (origin[c] < node->low[c] || origin[c] > node->high[c])
                    miss = true;
            } else {
                double a = (node->low[c] - origin[c]) / direction[c];
                double b = (node->high[c] - origin[c]) / direction[c];
                near = fmax(near, fmin(a, b));
                far = fmin(far, fmax(a, b));
                if (near > far)
                    miss = true;
            }
        }
        if (miss)
            continue;
        if (node->left < 0) {
            double end[3];
            d3_add_scaled(end, origin, direction, best);
            for (int i = node->first; i < node->first + node->count; i++) {
                const Tri *t = &w->tris[w->order[i]];
                if (w->off[t->group])
                    continue;
                double along = segment_crosses(t, origin, end);
                if (along >= 0 && along * best < best) {
                    best *= along;
                    hit = w->order[i];
                    d3_add_scaled(end, origin, direction, best);
                }
            }
        } else if (depth + 2 <= 128) {
            stack[depth++] = node->left;
            stack[depth++] = node->right;
        }
    }
    if (hit < 0)
        return -1;
    const Tri *t = &w->tris[hit];
    double facing = d3_dot(t->n, direction) > 0 ? -1 : 1;
    for (int i = 0; i < 3; i++) {
        world_results[i] = origin[i] + direction[i] * best;
        world_results[3 + i] = t->n[i] * facing;
    }
    world_results[6] = t->group;
    return best;
}
/* How deep a sphere is in the nearest surface (0 when clear); results 0-2 the way out. */
static double sphere_depth(World *w, const double *center, double radius, double *out) {
    double low[3], high[3];
    for (int c = 0; c < 3; c++)
        low[c] = center[c] - radius, high[c] = center[c] + radius;
    world_query(w, low, high);
    double deepest = 0;
    for (int i = 0; i < world_found_count; i++) {
        const Tri *t = &w->tris[world_found[i]];
        double q[3], gap[3];
        closest_on_triangle(q, center, t->a, t->b, t->c);
        d3_sub(gap, center, q);
        double distance = d3_length(gap);
        if (distance < radius && radius - distance > deepest) {
            deepest = radius - distance;
            if (out) {
                if (distance > 1e-9)
                    for (int c = 0; c < 3; c++)
                        out[c] = gap[c] / distance;
                else
                    d3_copy(out, t->n);
            }
        }
    }
    return deepest;
}
bool ap_world_overlaps(long id, double x, double y, double z, double radius) {
    World *w = world_of(id);
    double center[3] = {x, y, z};
    return w && sphere_depth(w, center, radius, NULL) > 0;
}
/* How far (0 to 1) a sphere moves from one point toward another before touching anything
   (1 when it gets there): for cameras that should not go through walls, and thrown things. */
double ap_world_sweep(long id, double fx, double fy, double fz, double tx, double ty, double tz,
                      double radius) {
    World *w = world_of(id);
    if (!w || radius <= 0)
        return 1;
    double from[3] = {fx, fy, fz}, to[3] = {tx, ty, tz}, d[3], p[3];
    d3_sub(d, to, from);
    if (sphere_depth(w, from, radius, NULL) > 0)
        return 0;
    double length = d3_length(d);
    int steps = (int)ceil(length / (radius * 0.5));
    if (steps < 1)
        steps = 1;
    if (steps > 4096)
        steps = 4096;
    double clear = 0;
    for (int i = 1; i <= steps; i++) {
        double t = (double)i / steps;
        d3_add_scaled(p, from, d, t);
        if (sphere_depth(w, p, radius, NULL) > 0) {
            double blocked = t;
            for (int k = 0; k < 10; k++) {
                double mid = (clear + blocked) / 2;
                d3_add_scaled(p, from, d, mid);
                if (sphere_depth(w, p, radius, NULL) > 0)
                    blocked = mid;
                else
                    clear = mid;
            }
            return clear;
        }
        clear = t;
    }
    return 1;
}

/* --- Moving capsules ------------------------------------------------------------------------ */
/* An upright capsule standing on `position` (its lowest point). */
typedef struct {
    double radius, height, slope; /* slope: the cosine of the steepest walkable surface */
    double step;                  /* edges of walkable ground this high count as ground */
} Capsule;
typedef struct {
    bool ground, wall, ceiling;
    double ground_normal[3], wall_normal[3];
    int ground_group;
} Contacts;
static void capsule_segment(const Capsule *k, const double *position, double *p, double *q) {
    double top = fmax(k->height - k->radius, k->radius);
    p[0] = q[0] = position[0];
    p[2] = q[2] = position[2];
    p[1] = position[1] + k->radius;
    q[1] = position[1] + top;
}
/* Pushes a capsule out of everything it is inside, deepest first, and says what it touched.
   On walkable ground the push is straight up, so standing on a slope does not slide down it.
   The rounded bottom touching the edge of walkable ground no higher than `step` (a stair) is
   on that ground too, and lifted straight up onto it, so stairs are climbed smoothly. */
static void capsule_resolve(World *w, const Capsule *k, double *position, Contacts *contacts) {
    /* Wide enough for every push the passes below can make. */
    double margin = k->radius * 2 + 0.05;
    double low[3] = {position[0] - margin, position[1] - margin, position[2] - margin};
    double high[3] = {position[0] + margin, position[1] + k->height + margin,
                      position[2] + margin};
    world_query(w, low, high);
    for (int pass = 0; pass < 8; pass++) {
        double p[3], q[3], deepest = 0, way[3] = {0, 1, 0}, lift = 0;
        int which = -1;
        bool ledge = false;
        capsule_segment(k, position, p, q);
        for (int i = 0; i < world_found_count; i++) {
            const Tri *t = &w->tris[world_found[i]];
            double on_segment[3], on_tri[3], gap[3], n[3];
            double distance = segment_triangle(on_segment, on_tri, t, p, q);
            if (distance >= k->radius)
                continue;
            if (distance > 1e-9) {
                d3_sub(gap, on_segment, on_tri);
                for (int c = 0; c < 3; c++)
                    n[c] = gap[c] / distance;
            } else {
                /* The segment passes through the triangle: out the side its middle is on. */
                double middle[3] = {(p[0] + q[0]) / 2, (p[1] + q[1]) / 2, (p[2] + q[2]) / 2};
                d3_sub(gap, middle, t->a);
                double side = d3_dot(gap, t->n) >= 0 ? 1 : -1;
                for (int c = 0; c < 3; c++)
                    n[c] = t->n[c] * side;
            }
            double depth = k->radius - distance;
            /* An edge under the bottom sphere, of a surface that is walkable, low enough. */
            bool on_edge = false;
            double up = 0;
            if (n[1] < k->slope && on_segment[1] <= p[1] + 1e-9 && on_tri[1] < on_segment[1] &&
                on_tri[1] <= position[1] + k->step) {
                double middle[3] = {(p[0] + q[0]) / 2, (p[1] + q[1]) / 2, (p[2] + q[2]) / 2};
                d3_sub(gap, middle, t->a);
                double face_up = t->n[1] * (d3_dot(gap, t->n) >= 0 ? 1 : -1);
                if (face_up >= k->slope) {
                    double dx = on_segment[0] - on_tri[0], dz = on_segment[2] - on_tri[2];
                    double across = dx * dx + dz * dz, r2 = k->radius * k->radius;
                    if (across < r2) {
                        on_edge = true;
                        up = sqrt(r2 - across) - (on_segment[1] - on_tri[1]);
                    }
                }
            }
            /* Deepest first; at the same depth, an edge to stand on before a wall. */
            if (depth > deepest + 1e-9 || (on_edge && !ledge && depth > deepest - 1e-9)) {
                deepest = depth;
                d3_copy(way, n);
                which = world_found[i];
                ledge = on_edge;
                lift = up;
            }
        }
        if (which < 0)
            return;
        double push = deepest + 1e-6;
        if (ledge) {
            position[1] += lift + 1e-6;
            contacts->ground = true;
            double flat[3] = {0, 1, 0};
            d3_copy(contacts->ground_normal, flat);
            contacts->ground_group = w->tris[which].group;
        } else if (way[1] >= k->slope) {
            /* walkable: straight up by as much as the slope needs */
            position[1] += fmin(push / way[1], push * 4);
            contacts->ground = true;
            d3_copy(contacts->ground_normal, way);
            contacts->ground_group = w->tris[which].group;
        } else {
            d3_add_scaled(position, position, way, push);
            if (way[1] < -0.5) {
                contacts->ceiling = true;
            } else {
                contacts->wall = true;
                d3_copy(contacts->wall_normal, way);
            }
        }
    }
}
static bool capsule_clear(World *w, const Capsule *k, const double *position) {
    double at[3];
    Contacts ignored = {0};
    d3_copy(at, position);
    capsule_resolve(w, k, at, &ignored);
    return !ignored.ground && !ignored.wall && !ignored.ceiling;
}
/* Moves by `motion` in steps of at most half the radius, pushing out after each and taking out
   the part of the remaining motion that goes into what it hit. */
static void capsule_slide(World *w, const Capsule *k, double *position, const double *motion,
                          Contacts *contacts) {
    double left[3];
    d3_copy(left, motion);
    double length = d3_length(left);
    int steps = (int)ceil(length / (k->radius * 0.5));
    if (steps < 1)
        steps = 1;
    if (steps > 256)
        steps = 256;
    for (int i = 0; i < steps; i++) {
        double step[3];
        for (int c = 0; c < 3; c++)
            step[c] = left[c] / (steps - i);
        d3_add_scaled(position, position, step, 1);
        for (int c = 0; c < 3; c++)
            left[c] -= step[c];
        Contacts now = {0};
        capsule_resolve(w, k, position, &now);
        if (now.wall) {
            /* Walls (and slopes too steep to walk) stop horizontal motion into them only, so
               walking into a steep slope does not climb it. */
            double n[3] = {now.wall_normal[0], 0, now.wall_normal[2]};
            double flat = d3_length(n);
            if (flat > 1e-9) {
                for (int c = 0; c < 3; c++)
                    n[c] /= flat;
                double into = d3_dot(left, n);
                if (into < 0)
                    d3_add_scaled(left, left, n, -into);
            }
            contacts->wall = true;
            d3_copy(contacts->wall_normal, now.wall_normal);
        }
        if (now.ceiling) {
            if (left[1] > 0)
                left[1] = 0;
            contacts->ceiling = true;
        }
        if (now.ground) {
            if (left[1] < 0)
                left[1] = 0;
            contacts->ground = true;
            d3_copy(contacts->ground_normal, now.ground_normal);
            contacts->ground_group = now.ground_group;
        }
    }
}
/* Looks below for walkable ground within `reach` and stands on it. */
static bool capsule_settle(World *w, const Capsule *k, double *position, double reach,
                           Contacts *contacts) {
    double probe = fmax(k->radius * 0.25, 0.01), went = 0, at[3];
    d3_copy(at, position);
    while (went < reach) {
        double step = fmin(probe, reach - went);
        at[1] -= step;
        went += step;
        if (capsule_clear(w, k, at))
            continue;
        /* Find where it first touches, so a rounded bottom meeting an edge is judged by the
           surface at the touch, not by how far a probe went into it. */
        double clear = at[1] + step, blocked = at[1];
        for (int i = 0; i < 12; i++) {
            double mid[3] = {at[0], (clear + blocked) / 2, at[2]};
            if (capsule_clear(w, k, mid))
                clear = mid[1];
            else
                blocked = mid[1];
        }
        double touch[3] = {at[0], clear - 1e-4, at[2]};
        Contacts now = {0};
        capsule_resolve(w, k, touch, &now);
        if (!now.ground)
            return false;
        d3_copy(position, touch);
        contacts->ground = true;
        d3_copy(contacts->ground_normal, now.ground_normal);
        contacts->ground_group = now.ground_group;
        return true;
    }
    return false;
}
/* Moves an upright capsule standing at (x, y, z) by `motion`: it slides along walls, stands
   on surfaces up to `slope_degrees` steep, climbs steps up to `step` high while it was on the
   ground, and, when it was on the ground and is not jumping, follows the ground down up to
   `snap`. Results: the new position (0-2), on the ground (3), the ground's normal (4-6),
   touched a wall (7), the wall's normal (8-10), touched a ceiling (11), the ground's group
   (12). */
void ap_world_move(long id, double x, double y, double z, double mx, double my, double mz,
                   double radius, double height, double slope_degrees, double step, double snap,
                   bool was_grounded) {
    memset(world_results, 0, sizeof world_results);
    world_results[0] = x, world_results[1] = y, world_results[2] = z;
    World *w = world_of(id);
    if (!w)
        return;
    if (radius <= 0) {
        fail("a moving capsule needs a radius above 0");
        return;
    }
    Capsule k = {radius, fmax(height, 2 * radius),
                 cos(fmin(fmax(slope_degrees, 0), 89.9) * M_PI / 180),
                 was_grounded ? fmax(step, 0) : 0};
    double position[3] = {x, y, z}, motion[3] = {mx, my, mz};
    Contacts contacts = {0};
    capsule_slide(w, &k, position, motion, &contacts);

    /* Steps: when a wall stopped a grounded capsule, try the same move from `step` higher and
       come back down onto the step; keep it when it went further across. */
    double flat_motion = sqrt(mx * mx + mz * mz);
    if (contacts.wall && was_grounded && step > 0 && flat_motion > 1e-9 && my <= 1e-9) {
        double start[3] = {x, y, z}, up[3], across[3] = {mx, 0, mz};
        d3_copy(up, start);
        up[1] += step;
        if (capsule_clear(w, &k, up)) {
            Contacts high = {0};
            capsule_slide(w, &k, up, across, &high);
            Contacts landing = {0};
            if (capsule_settle(w, &k, up, step + 0.01, &landing)) {
                double before = (position[0] - x) * mx + (position[2] - z) * mz;
                double after = (up[0] - x) * mx + (up[2] - z) * mz;
                if (after > before + 1e-4 * flat_motion && up[1] - y <= step + 1e-6) {
                    d3_copy(position, up);
                    contacts = landing;
                    contacts.wall = high.wall;
                    d3_copy(contacts.wall_normal, high.wall_normal);
                }
            }
        }
    }
    /* Down slopes and stairs: stay on the ground. */
    if (!contacts.ground && was_grounded && snap > 0 && my <= 1e-9)
        capsule_settle(w, &k, position, snap, &contacts);
    /* Resting on the ground counts as on it, though nothing pushed this frame. */
    if (!contacts.ground && my <= 1e-9) {
        double below[3] = {position[0], position[1] - 0.002, position[2]};
        Contacts touch = {0};
        capsule_resolve(w, &k, below, &touch);
        if (touch.ground) {
            contacts.ground = true;
            d3_copy(contacts.ground_normal, touch.ground_normal);
            contacts.ground_group = touch.ground_group;
        }
    }
    d3_copy(world_results, position);
    world_results[3] = contacts.ground;
    d3_copy(world_results + 4, contacts.ground_normal);
    world_results[7] = contacts.wall;
    d3_copy(world_results + 8, contacts.wall_normal);
    world_results[11] = contacts.ceiling;
    world_results[12] = contacts.ground_group;
}
double ap_world_result(long index) {
    return index >= 0 && index < 16 ? world_results[index] : 0;
}
/* Draws every enabled triangle's edges (for debugging). */
void ap_world_draw(long id, long r, long g, long b, long a) {
    World *w = world_of(id);
    if (!w || !in3d())
        return;
    for (int i = 0; i < w->count; i++) {
        const Tri *t = &w->tris[i];
        if (w->off[t->group])
            continue;
        ap_line3d(t->a[0], t->a[1], t->a[2], t->b[0], t->b[1], t->b[2], r, g, b, a);
        ap_line3d(t->b[0], t->b[1], t->b[2], t->c[0], t->c[1], t->c[2], r, g, b, a);
        ap_line3d(t->c[0], t->c[1], t->c[2], t->a[0], t->a[1], t->a[2], r, g, b, a);
    }
}

/* --- Navigation ---------------------------------------------------------------------------- */
/* A grid of the places an upright capsule can stand in a World, for finding paths. Each cell
   (`cell` units square) holds every walkable floor in its column (stacked floors, bridges, the
   tops of crates), found where the column crosses surfaces flat enough (within `slope`
   degrees) with room above for the capsule (`radius` wide, `height` tall: things lower than
   `step` don't count, being stepped over). Floors in neighboring cells are linked when they
   are within a step (or the slope's rise) of each other; diagonals only when both sides are
   open. Paths are A* searches over the links, then pulled straight wherever the straight line
   stays on linked floors. Navigation needs no window (but drawing it does). */
#define AP_MAX_NAVS 32
#define AP_NAV_LAYERS 6
typedef struct {
    float y, cost;
    int x, z;
    int link[8]; /* the node in each direction, or -1 */
} NavNode;
typedef struct {
    bool used;
    long world;
    double low[3], high[3], cell, radius, height, step, slope;
    int nx, nz;
    int *column_first; /* nx * nz + 1 */
    NavNode *nodes;
    int count;
    /* search */
    float *g;
    int *parent, *stamp, *heap, stamp_now;
    /* the last path */
    double *path;
    int path_count, path_capacity;
    bool reached;
} Nav;
static Nav navs[AP_MAX_NAVS];
static double nav_results[4];
static const int nav_dx[8] = {1, 0, -1, 0, 1, -1, -1, 1};
static const int nav_dz[8] = {0, 1, 0, -1, 1, 1, -1, -1};

static Nav *nav_of(long id) {
    if (id > 0 && id < AP_MAX_NAVS && navs[id].used)
        return &navs[id];
    fail("using a navigation grid that does not exist (or was freed)");
    return NULL;
}
static void nav_position(const Nav *n, const NavNode *node, double *out) {
    out[0] = n->low[0] + (node->x + 0.5) * n->cell;
    out[1] = node->y;
    out[2] = n->low[2] + (node->z + 0.5) * n->cell;
}
/* Whether the capsule fits standing at `foot`. */
static bool nav_clear(World *w, const Nav *n, const double *foot) {
    double r = n->radius;
    double bottom = foot[1] + n->step + r + 0.02, top = foot[1] + n->height - r;
    if (top < bottom)
        top = bottom;
    for (double y = bottom;; y += r) {
        if (y > top)
            y = top;
        double c[3] = {foot[0], y, foot[2]};
        if (sphere_depth(w, c, r, NULL) > 0)
            return false;
        if (y >= top)
            break;
    }
    return true;
}
static int nav_cmp_float(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}
static void nav_release(Nav *n) {
    free(n->column_first);
    free(n->nodes);
    free(n->g);
    free(n->parent);
    free(n->stamp);
    free(n->heap);
    n->column_first = NULL, n->nodes = NULL, n->g = NULL, n->parent = NULL, n->stamp = NULL;
    n->heap = NULL;
    n->count = 0;
}
static void nav_build(Nav *n) {
    World *w = world_of(n->world);
    nav_release(n);
    if (!w)
        return;
    world_ready(w);
    int nx = n->nx, nz = n->nz;
    n->column_first = calloc((size_t)nx * nz + 1, sizeof(int));
    int capacity = nx * nz + 16;
    n->nodes = malloc(sizeof(NavNode) * (size_t)capacity);
    double min_up = cos(n->slope * M_PI / 180);
    for (int z = 0; z < nz; z++)
        for (int x = 0; x < nx; x++) {
            n->column_first[z * nx + x] = n->count;
            double cx = n->low[0] + (x + 0.5) * n->cell, cz = n->low[2] + (z + 0.5) * n->cell;
            double top[3] = {cx, n->high[1], cz}, bottom[3] = {cx, n->low[1], cz};
            double ql[3] = {cx - 1e-4, n->low[1], cz - 1e-4}, qh[3] = {cx + 1e-4, n->high[1], cz + 1e-4};
            world_query(w, ql, qh);
            float floors[64];
            int found = 0;
            for (int i = 0; i < world_found_count && found < 64; i++) {
                const Tri *t = &w->tris[world_found[i]];
                /* either way up: what counts is room above it, tested next */
                if (fabs(t->n[1]) < min_up)
                    continue;
                double along = segment_crosses(t, top, bottom);
                if (along < 0)
                    continue;
                floors[found++] = (float)(top[1] + (bottom[1] - top[1]) * along);
            }
            qsort(floors, (size_t)found, sizeof(float), nav_cmp_float);
            int layers = 0;
            float last = 1e30f;
            for (int i = found - 1; i >= 0 && layers < AP_NAV_LAYERS; i--) {
                if (last - floors[i] < 0.05f) /* the same floor, from two triangles */
                    continue;
                last = floors[i];
                double foot[3] = {cx, floors[i], cz};
                if (!nav_clear(w, n, foot))
                    continue;
                if (n->count == capacity) {
                    capacity *= 2;
                    n->nodes = realloc(n->nodes, sizeof(NavNode) * (size_t)capacity);
                }
                NavNode *node = &n->nodes[n->count++];
                node->y = floors[i];
                node->cost = 1;
                node->x = x, node->z = z;
                for (int d = 0; d < 8; d++)
                    node->link[d] = -1;
                layers++;
            }
        }
    n->column_first[nx * nz] = n->count;
    /* Links: to the floor in each neighboring column nearest in height, within reach. */
    double rise = fmax(n->step, n->cell * tan(fmin(n->slope, 89) * M_PI / 180)) + 0.02;
    bool check_middle = n->cell > n->radius * 1.5;
    for (int i = 0; i < n->count; i++) {
        NavNode *a = &n->nodes[i];
        for (int d = 0; d < 4; d++) {
            int x = a->x + nav_dx[d], z = a->z + nav_dz[d];
            if (x < 0 || z < 0 || x >= nx || z >= nz)
                continue;
            int best = -1;
            double nearest = rise * (d < 4 ? 1 : 1.42);
            for (int j = n->column_first[z * nx + x]; j < n->column_first[z * nx + x + 1]; j++) {
                double dy = fabs(n->nodes[j].y - a->y);
                if (dy <= nearest)
                    nearest = dy, best = j;
            }
            if (best < 0)
                continue;
            if (check_middle) {
                double p[3], q[3], m[3];
                nav_position(n, a, p);
                nav_position(n, &n->nodes[best], q);
                for (int c = 0; c < 3; c++)
                    m[c] = (p[c] + q[c]) / 2;
                m[1] = fmax(p[1], q[1]);
                if (!nav_clear(w, n, m))
                    continue;
            }
            a->link[d] = best;
            n->nodes[best].link[(d + 2) % 4] = i;
        }
    }
    /* Diagonals: only around a corner that is open on both sides. */
    for (int i = 0; i < n->count; i++) {
        NavNode *a = &n->nodes[i];
        for (int d = 4; d < 8; d++) {
            int side_x = d == 4 || d == 7 ? 0 : 2, side_z = d == 4 || d == 5 ? 1 : 3;
            int via_x = a->link[side_x], via_z = a->link[side_z];
            if (via_x < 0 || via_z < 0)
                continue;
            int to1 = n->nodes[via_x].link[side_z], to2 = n->nodes[via_z].link[side_x];
            if (to1 >= 0 && to1 == to2)
                a->link[d] = to1;
        }
    }
    n->g = malloc(sizeof(float) * (size_t)(n->count + 1));
    n->parent = malloc(sizeof(int) * (size_t)(n->count + 1));
    n->stamp = calloc((size_t)(n->count + 1), sizeof(int));
    n->heap = malloc(sizeof(int) * (size_t)(n->count * 8 + 16));
    n->stamp_now = 0;
}
/* A grid over the box from (lx, ly, lz) to (hx, hy, hz) of a World. */
long ap_nav_new(long world, double lx, double ly, double lz, double hx, double hy, double hz,
                double cell, double radius, double height, double step, double slope) {
    if (!world_of(world))
        return 0;
    if (cell <= 0.01 || hx <= lx || hz <= lz || hy <= ly) {
        fail("a navigation grid needs a box with size and cells larger than 0.01");
        return 0;
    }
    double cells = ((hx - lx) / cell) * ((hz - lz) / cell);
    if (cells > 16e6) {
        fail("a navigation grid of %.0f cells is too large (16 million at most)", cells);
        return 0;
    }
    for (int i = 1; i < AP_MAX_NAVS; i++)
        if (!navs[i].used) {
            Nav *n = &navs[i];
            memset(n, 0, sizeof *n);
            n->used = true;
            n->world = world;
            double low[3] = {lx, ly, lz}, high[3] = {hx, hy, hz};
            d3_copy(n->low, low);
            d3_copy(n->high, high);
            n->cell = cell;
            n->radius = radius > 0.01 ? radius : 0.01;
            n->height = height > n->radius * 2 ? height : n->radius * 2;
            n->step = step > 0 ? step : 0;
            n->slope = slope > 0 ? slope : 0;
            n->nx = (int)ceil((hx - lx) / cell);
            n->nz = (int)ceil((hz - lz) / cell);
            nav_build(n);
            return i;
        }
    fail("too many navigation grids (%d)", AP_MAX_NAVS - 1);
    return 0;
}
/* Builds it again from the World as it is now (after a door opens), clearing costs. */
void ap_nav_rebuild(long id) {
    Nav *n = nav_of(id);
    if (n)
        nav_build(n);
}
void ap_nav_free(long id) {
    if (id <= 0 || id >= AP_MAX_NAVS || !navs[id].used)
        return;
    nav_release(&navs[id]);
    free(navs[id].path);
    memset(&navs[id], 0, sizeof navs[id]);
}
long ap_nav_count(long id) {
    Nav *n = nav_of(id);
    return n ? n->count : 0;
}
/* The floor nearest a point: in its column within a step below and its height above, or
   else the nearest within `within` units. -1 if none. */
static int nav_find_node(const Nav *n, const double *p, double within) {
    int cx = (int)floor((p[0] - n->low[0]) / n->cell), cz = (int)floor((p[2] - n->low[2]) / n->cell);
    int reach = (int)ceil(within / n->cell);
    int best = -1;
    double best_score = 1e30;
    for (int ring = 0; ring <= reach; ring++) {
        for (int z = cz - ring; z <= cz + ring; z++)
            for (int x = cx - ring; x <= cx + ring; x++) {
                if (abs(x - cx) != ring && abs(z - cz) != ring)
                    continue;
                if (x < 0 || z < 0 || x >= n->nx || z >= n->nz)
                    continue;
                for (int j = n->column_first[z * n->nx + x]; j < n->column_first[z * n->nx + x + 1]; j++) {
                    const NavNode *node = &n->nodes[j];
                    if (node->cost < 0)
                        continue;
                    double q[3];
                    nav_position(n, node, q);
                    double dy = p[1] - q[1];
                    /* standing on it: a little below the feet to the head above */
                    double vertical = dy < -n->step - 0.05 ? (-dy) * 4 : dy > n->height ? dy * 2 : fabs(dy) * 0.25;
                    double dx = p[0] - q[0], dz = p[2] - q[2];
                    double score = sqrt(dx * dx + dz * dz) + vertical;
                    if (score < best_score)
                        best_score = score, best = j;
                }
            }
        if (best >= 0 && best_score <= (ring + 0.5) * n->cell + n->step)
            break;
    }
    return best_score <= within + n->height ? best : -1;
}
bool ap_nav_walkable(long id, double x, double y, double z) {
    Nav *n = nav_of(id);
    if (!n)
        return false;
    int cx = (int)floor((x - n->low[0]) / n->cell), cz = (int)floor((z - n->low[2]) / n->cell);
    if (cx < 0 || cz < 0 || cx >= n->nx || cz >= n->nz)
        return false;
    for (int j = n->column_first[cz * n->nx + cx]; j < n->column_first[cz * n->nx + cx + 1]; j++) {
        double dy = y - n->nodes[j].y;
        if (n->nodes[j].cost >= 0 && dy > -n->step - 0.05 && dy < n->step + 0.5)
            return true;
    }
    return false;
}
/* The nearest place to stand, within `within` units: results 0-2; false if none. */
bool ap_nav_nearest(long id, double x, double y, double z, double within) {
    Nav *n = nav_of(id);
    if (!n)
        return false;
    double p[3] = {x, y, z};
    int i = nav_find_node(n, p, within);
    if (i < 0)
        return false;
    nav_position(n, &n->nodes[i], nav_results);
    return true;
}
double ap_nav_result(long index) {
    return index >= 0 && index < 4 ? nav_results[index] : 0;
}
/* Sets the cost of crossing the floors in a box: 1 is normal, more is avoided (mud, fire,
   the open), less than 0 forbids them (a closed door, a trap). */
void ap_nav_cost(long id, double lx, double ly, double lz, double hx, double hy, double hz,
                 double cost) {
    Nav *n = nav_of(id);
    if (!n)
        return;
    for (int i = 0; i < n->count; i++) {
        double p[3];
        nav_position(n, &n->nodes[i], p);
        if (p[0] >= lx && p[0] <= hx && p[1] >= ly && p[1] <= hy && p[2] >= lz && p[2] <= hz)
            n->nodes[i].cost = (float)(cost < 0 ? -1 : cost);
    }
}

/* A*: a binary heap ordered by g + h. */
static float *nav_f;
static int nav_f_capacity;
static void nav_heap_push(int *heap, int *size, int node) {
    int i = (*size)++;
    heap[i] = node;
    while (i > 0) {
        int up = (i - 1) / 2;
        if (nav_f[heap[up]] <= nav_f[heap[i]])
            break;
        int t = heap[up];
        heap[up] = heap[i], heap[i] = t;
        i = up;
    }
}
static int nav_heap_pop(int *heap, int *size) {
    int top = heap[0];
    heap[0] = heap[--(*size)];
    int i = 0;
    for (;;) {
        int l = i * 2 + 1, r = l + 1, m = i;
        if (l < *size && nav_f[heap[l]] < nav_f[heap[m]])
            m = l;
        if (r < *size && nav_f[heap[r]] < nav_f[heap[m]])
            m = r;
        if (m == i)
            break;
        int t = heap[m];
        heap[m] = heap[i], heap[i] = t;
        i = m;
    }
    return top;
}
static double nav_heuristic(const Nav *n, const NavNode *a, const NavNode *b) {
    double dx = abs(a->x - b->x), dz = abs(a->z - b->z);
    double flat = (dx + dz + (1.41421356 - 2) * fmin(dx, dz)) * n->cell;
    return flat + fabs(a->y - b->y);
}
/* Whether a straight line from node a to the point `to` (over node b) keeps to linked floors
   no costlier than `most`: walked column by column. */
static bool nav_straight(const Nav *n, int a, int b, double most) {
    const NavNode *from = &n->nodes[a], *to = &n->nodes[b];
    double fx = from->x + 0.5, fz = from->z + 0.5, tx = to->x + 0.5, tz = to->z + 0.5;
    double dx = tx - fx, dz = tz - fz;
    double length = sqrt(dx * dx + dz * dz);
    int steps = (int)ceil(length * 4);
    int current = a;
    for (int s = 1; s <= steps; s++) {
        double t = (double)s / steps;
        /* the capsule's width: test the line and both its sides */
        int x = (int)floor(fx + dx * t), z = (int)floor(fz + dz * t);
        const NavNode *c = &n->nodes[current];
        if (x == c->x && z == c->z)
            continue;
        int sx = x - c->x, sz = z - c->z;
        if (abs(sx) > 1 || abs(sz) > 1)
            return false;
        int d = -1;
        for (int k = 0; k < 8; k++)
            if (nav_dx[k] == sx && nav_dz[k] == sz)
                d = k;
        int next = d >= 0 ? c->link[d] : -1;
        if (next < 0 || n->nodes[next].cost < 0 || n->nodes[next].cost > most + 1e-3)
            return false;
        current = next;
    }
    return current == b;
}
static void nav_path_push(Nav *n, const double *p) {
    if (n->path_count == n->path_capacity) {
        n->path_capacity = n->path_capacity ? n->path_capacity * 2 : 64;
        n->path = realloc(n->path, sizeof(double) * 3 * (size_t)n->path_capacity);
    }
    d3_copy(n->path + 3 * n->path_count++, p);
}
/* Finds a path; returns how many points it has (from the start to the goal), 0 if there is
   none. With `partial`, a goal that can't be reached still gives a path to the nearest
   place that can (ap_nav_reached tells which). With `smooth`, corners are cut wherever the
   straight line stays on the grid. */
long ap_nav_find(long id, double sx, double sy, double sz, double gx, double gy, double gz,
                 bool smooth, bool partial) {
    Nav *n = nav_of(id);
    if (!n)
        return 0;
    n->path_count = 0;
    n->reached = false;
    double start_p[3] = {sx, sy, sz}, goal_p[3] = {gx, gy, gz};
    int start = nav_find_node(n, start_p, n->cell * 4);
    int goal = nav_find_node(n, goal_p, partial ? n->cell * 8 : n->cell * 2);
    if (start < 0 || (goal < 0 && !partial))
        return 0;
    if (nav_f_capacity < n->count + 1) {
        nav_f_capacity = n->count + 1;
        nav_f = realloc(nav_f, sizeof(float) * (size_t)nav_f_capacity);
    }
    /* With no goal on the grid, aim at the grid's floor nearest the goal point. */
    if (goal < 0) {
        goal = nav_find_node(n, goal_p, 1e9);
        if (goal < 0)
            return 0;
    }
    int stamp = ++n->stamp_now;
    if (stamp == 0x7fffffff) {
        memset(n->stamp, 0, sizeof(int) * (size_t)(n->count + 1));
        stamp = n->stamp_now = 1;
    }
    /* stamp: visited this search; stamp is negated once closed */
    int size = 0, heap_capacity = n->count * 8 + 16;
    const NavNode *target = &n->nodes[goal];
    n->g[start] = 0;
    n->parent[start] = -1;
    n->stamp[start] = stamp;
    nav_f[start] = (float)nav_heuristic(n, &n->nodes[start], target);
    nav_heap_push(n->heap, &size, start);
    int best = start;
    double best_h = nav_f[start];
    while (size > 0) {
        int i = nav_heap_pop(n->heap, &size);
        if (n->stamp[i] == -stamp)
            continue;
        n->stamp[i] = -stamp;
        if (i == goal) {
            best = goal;
            break;
        }
        const NavNode *a = &n->nodes[i];
        double h = nav_heuristic(n, a, target);
        if (h < best_h)
            best_h = h, best = i;
        for (int d = 0; d < 8; d++) {
            int j = a->link[d];
            if (j < 0 || n->stamp[j] == -stamp)
                continue;
            const NavNode *b = &n->nodes[j];
            if (b->cost < 0)
                continue;
            double flat = (d < 4 ? 1 : 1.41421356) * n->cell;
            double cost = (flat + fabs(b->y - a->y)) * (a->cost + b->cost) * 0.5;
            double g = n->g[i] + cost;
            if (n->stamp[j] == stamp && g >= n->g[j])
                continue;
            n->stamp[j] = stamp;
            n->g[j] = (float)g;
            n->parent[j] = i;
            nav_f[j] = (float)(g + nav_heuristic(n, b, target));
            if (size < heap_capacity)
                nav_heap_push(n->heap, &size, j);
        }
    }
    n->reached = best == goal;
    if (!n->reached && !partial)
        return 0;
    /* The nodes from the start to the end, in order. */
    int length = 0;
    for (int i = best; i >= 0; i = n->parent[i])
        length++;
    int *chain = malloc(sizeof(int) * (size_t)length);
    int k = length;
    for (int i = best; i >= 0; i = n->parent[i])
        chain[--k] = i;
    double p[3];
    nav_path_push(n, start_p);
    if (smooth) {
        int anchor = 0;
        while (anchor < length - 1) {
            /* the farthest node in a straight line, not crossing costlier ground than the
               path itself */
            int reach = anchor + 1;
            double most = n->nodes[chain[anchor]].cost;
            for (int j = anchor + 2; j < length; j++) {
                most = fmax(most, n->nodes[chain[j]].cost);
                if (!nav_straight(n, chain[anchor], chain[j], most))
                    break;
                reach = j;
            }
            anchor = reach;
            if (anchor < length - 1) {
                nav_position(n, &n->nodes[chain[anchor]], p);
                nav_path_push(n, p);
            }
        }
    } else
        for (int j = 1; j < length - 1; j++) {
            nav_position(n, &n->nodes[chain[j]], p);
            nav_path_push(n, p);
        }
    if (n->reached) {
        /* to the goal point itself, standing on the goal's floor */
        double end[3] = {gx, n->nodes[goal].y, gz};
        nav_path_push(n, end);
    } else {
        nav_position(n, &n->nodes[best], p);
        nav_path_push(n, p);
    }
    free(chain);
    return n->path_count;
}
bool ap_nav_reached(long id) {
    Nav *n = nav_of(id);
    return n && n->reached;
}
double ap_nav_point(long id, long index, long axis) {
    Nav *n = nav_of(id);
    if (!n || index < 0 || index >= n->path_count || axis < 0 || axis > 2)
        return 0;
    return n->path[index * 3 + axis];
}
/* Draws each floor as a small cross, and with `links` the links between them (between
   begin_3d and end_3d). */
void ap_nav_draw(long id, long r, long g, long b, long a, bool links) {
    Nav *n = nav_of(id);
    if (!n || !in3d())
        return;
    double s = n->cell * 0.2;
    for (int i = 0; i < n->count; i++) {
        double p[3];
        nav_position(n, &n->nodes[i], p);
        p[1] += 0.03;
        long rr = r, gg = g, bb = b;
        if (n->nodes[i].cost < 0)
            rr = 255, gg = 40, bb = 40;
        else if (n->nodes[i].cost > 1)
            rr = 255, gg = 170, bb = 40;
        if (links) {
            for (int d = 0; d < 2; d++) {
                int j = n->nodes[i].link[d];
                if (j < 0)
                    continue;
                double q[3];
                nav_position(n, &n->nodes[j], q);
                ap_line3d(p[0], p[1], p[2], q[0], q[1] + 0.03, q[2], rr, gg, bb, a);
            }
        } else {
            ap_line3d(p[0] - s, p[1], p[2], p[0] + s, p[1], p[2], rr, gg, bb, a);
            ap_line3d(p[0], p[1], p[2] - s, p[0], p[1], p[2] + s, rr, gg, bb, a);
        }
    }
}

/* --- Cloth ---------------------------------------------------------------------------------- */
/* A sheet of points joined by links (along, across, diagonally, and two apart to resist
   bending), moved by Verlet integration in fixed steps of 1/120 s: gravity, damping, wind that
   pushes on each triangle by how squarely it meets it, then the links solved a few times over
   and collisions with spheres, capsules, a floor, and a collision world. Pinned points follow
   where they are pinned (a cape's shoulders, a flag's pole), moved smoothly across the steps.
   The sheet draws as a two-sided mesh whose vertices are rewritten each frame. */
#define AP_MAX_CLOTHS 64
#define AP_CLOTH_COLLIDERS 24
typedef struct {
    float p[3], prev[3];
    float pin_from[3], pin_to[3];
    bool pinned;
} ClothPoint;
typedef struct {
    int a, b;
    float rest, stiffness;
} ClothLink;
enum {
    CLOTH_GRAVITY,      /* 3 */
    CLOTH_WIND = 3,     /* 3 */
    CLOTH_TURBULENCE = 6,
    CLOTH_DAMPING,
    CLOTH_STRETCH,
    CLOTH_BEND,
    CLOTH_DRAG,
    CLOTH_THICKNESS,
    CLOTH_ITERATIONS,
    CLOTH_FRICTION,
    CLOTH_SETTINGS
};
typedef struct {
    bool used;
    int columns, rows;
    ClothPoint *points;
    ClothLink *links;
    int link_count;
    float settings[CLOTH_SETTINGS];
    float spheres[AP_CLOTH_COLLIDERS][4];
    float capsules[AP_CLOTH_COLLIDERS][7];
    int sphere_count, capsule_count;
    bool has_floor;
    float floor;
    int world;
    double waiting; /* time not yet stepped */
    double clock;
    int mesh;
    Vertex3 *vertices;
} Cloth;
static Cloth cloths[AP_MAX_CLOTHS];
static Cloth *cloth_of(long id) {
    if (id > 0 && id < AP_MAX_CLOTHS && cloths[id].used)
        return &cloths[id];
    fail("using a cloth that does not exist (or was freed)");
    return NULL;
}
static void cloth_link(Cloth *c, int a, int b, float stiffness) {
    ClothLink *l = &c->links[c->link_count++];
    l->a = a, l->b = b, l->stiffness = stiffness;
    const float *p = c->points[a].p, *q = c->points[b].p;
    l->rest = sqrtf((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) +
                    (p[2] - q[2]) * (p[2] - q[2]));
}
/* Places every point of the sheet: `columns` across `width` along x, `rows` down `height`
   along -y, through a matrix, at rest. */
static void cloth_lay(Cloth *c, const float *m, float width, float height) {
    for (int r = 0; r < c->rows; r++)
        for (int k = 0; k < c->columns; k++) {
            ClothPoint *p = &c->points[r * c->columns + k];
            float local[4] = {((float)k / (c->columns - 1) - 0.5f) * width,
                              -(float)r / (c->rows - 1) * height, 0, 1};
            float world[4];
            m4_transform(world, m, local);
            memcpy(p->p, world, 3 * sizeof(float));
            memcpy(p->prev, world, 3 * sizeof(float));
            memcpy(p->pin_from, world, 3 * sizeof(float));
            memcpy(p->pin_to, world, 3 * sizeof(float));
        }
}
long ap_cloth_new(long columns, long rows, double width, double height) {
    if (!ready())
        return 0;
    if (columns < 2 || rows < 2 || columns > 256 || rows > 256) {
        fail("a cloth has 2 to 256 columns and rows");
        return 0;
    }
    int slot = 0;
    for (int i = 1; i < AP_MAX_CLOTHS && !slot; i++)
        if (!cloths[i].used)
            slot = i;
    if (!slot) {
        fail("too many cloths (%d)", AP_MAX_CLOTHS - 1);
        return 0;
    }
    Cloth *c = &cloths[slot];
    memset(c, 0, sizeof *c);
    c->columns = (int)columns, c->rows = (int)rows;
    int count = c->columns * c->rows;
    c->points = calloc((size_t)count, sizeof(ClothPoint));
    c->links = calloc((size_t)count * 6, sizeof(ClothLink));
    float identity[16];
    m4_identity(identity);
    cloth_lay(c, identity, (float)width, (float)height);
    for (int r = 0; r < c->rows; r++)
        for (int k = 0; k < c->columns; k++) {
            int i = r * c->columns + k;
            if (k + 1 < c->columns)
                cloth_link(c, i, i + 1, 1);
            if (r + 1 < c->rows)
                cloth_link(c, i, i + c->columns, 1);
            if (k + 1 < c->columns && r + 1 < c->rows) {
                cloth_link(c, i, i + c->columns + 1, 0.7f);
                cloth_link(c, i + 1, i + c->columns, 0.7f);
            }
            if (k + 2 < c->columns)
                cloth_link(c, i, i + 2, -1); /* bending: stiffness from the settings */
            if (r + 2 < c->rows)
                cloth_link(c, i, i + 2 * c->columns, -1);
        }
    /* the mesh: a grid of the same points, rewritten as they move */
    ap_mesh_begin();
    for (int r = 0; r < c->rows; r++)
        for (int k = 0; k < c->columns; k++) {
            const float *p = c->points[r * c->columns + k].p;
            ap_mesh_vertex(p[0], p[1], p[2], 0, 0, 1, (double)k / (c->columns - 1),
                           (double)r / (c->rows - 1));
        }
    for (int r = 0; r + 1 < c->rows; r++)
        for (int k = 0; k + 1 < c->columns; k++) {
            int i = r * c->columns + k;
            ap_mesh_triangle(i, i + c->columns, i + 1);
            ap_mesh_triangle(i + 1, i + c->columns, i + c->columns + 1);
        }
    c->mesh = (int)ap_mesh_end();
    if (!c->mesh) {
        free(c->points);
        free(c->links);
        memset(c, 0, sizeof *c);
        return 0;
    }
    c->vertices = malloc((size_t)count * sizeof(Vertex3));
    memcpy(c->vertices, A.build_vertices, (size_t)count * sizeof(Vertex3));
    float defaults[CLOTH_SETTINGS] = {0, -9.8f, 0, 0, 0, 0, 0.3f, 0.01f, 1, 0.4f, 0.6f, 0.02f, 8, 0.5f};
    memcpy(c->settings, defaults, sizeof defaults);
    c->used = true;
    return slot;
}
void ap_cloth_free(long id) {
    if (id <= 0 || id >= AP_MAX_CLOTHS || !cloths[id].used)
        return;
    Cloth *c = &cloths[id];
    if (A.open)
        ap_mesh_free(c->mesh);
    free(c->points);
    free(c->links);
    free(c->vertices);
    memset(c, 0, sizeof *c);
}
static void cloths_close(void) {
    for (int i = 1; i < AP_MAX_CLOTHS; i++)
        if (cloths[i].used)
            ap_cloth_free(i);
}
/* Settings in the order of the CLOTH_ names above. */
void ap_cloth_settings(long id, const double *values, long count) {
    Cloth *c = cloth_of(id);
    if (!c || !values)
        return;
    for (long i = 0; i < count && i < CLOTH_SETTINGS; i++)
        c->settings[i] = (float)values[i];
}
/* Lays the sheet out flat again, through a placement matrix (its top edge along the x axis,
   hanging down y). */
void ap_cloth_reset(long id, ApMatrix placement, double width, double height) {
    Cloth *c = cloth_of(id);
    if (!c)
        return;
    float m[16];
    matrix_floats(m, &placement);
    cloth_lay(c, m, (float)width, (float)height);
    c->waiting = 0;
}
/* Pins point `index` (row * columns + column) at a position, from now until unpinned; the
   point glides there over the next update. */
void ap_cloth_pin(long id, long index, double x, double y, double z) {
    Cloth *c = cloth_of(id);
    if (!c || index < 0 || index >= c->columns * c->rows)
        return;
    ClothPoint *p = &c->points[index];
    if (!p->pinned) {
        memcpy(p->pin_from, p->p, sizeof p->pin_from);
        p->pinned = true;
    } else
        memcpy(p->pin_from, p->pin_to, sizeof p->pin_from);
    p->pin_to[0] = (float)x, p->pin_to[1] = (float)y, p->pin_to[2] = (float)z;
}
void ap_cloth_unpin(long id, long index) {
    Cloth *c = cloth_of(id);
    if (c && index >= 0 && index < c->columns * c->rows)
        c->points[index].pinned = false;
}
/* Colliders, set again every frame: clear, then add spheres and capsules. */
void ap_cloth_clear_colliders(long id) {
    Cloth *c = cloth_of(id);
    if (c)
        c->sphere_count = c->capsule_count = 0;
}
void ap_cloth_sphere(long id, double x, double y, double z, double radius) {
    Cloth *c = cloth_of(id);
    if (!c || c->sphere_count >= AP_CLOTH_COLLIDERS)
        return;
    float *s = c->spheres[c->sphere_count++];
    s[0] = (float)x, s[1] = (float)y, s[2] = (float)z, s[3] = (float)radius;
}
void ap_cloth_capsule(long id, double ax, double ay, double az, double bx, double by, double bz,
                      double radius) {
    Cloth *c = cloth_of(id);
    if (!c || c->capsule_count >= AP_CLOTH_COLLIDERS)
        return;
    float *s = c->capsules[c->capsule_count++];
    s[0] = (float)ax, s[1] = (float)ay, s[2] = (float)az;
    s[3] = (float)bx, s[4] = (float)by, s[5] = (float)bz, s[6] = (float)radius;
}
void ap_cloth_floor(long id, bool on, double y) {
    Cloth *c = cloth_of(id);
    if (c)
        c->has_floor = on, c->floor = (float)y;
}
/* A collision world the cloth drapes over (0 for none). */
void ap_cloth_world(long id, long world) {
    Cloth *c = cloth_of(id);
    if (c)
        c->world = world > 0 && world < AP_MAX_WORLDS && worlds[world].used ? (int)world : 0;
}
/* Pushes a point out of a sphere, letting friction take some of its sliding. */
static void cloth_push(ClothPoint *p, const float *center, float radius, float friction) {
    float d[3] = {p->p[0] - center[0], p->p[1] - center[1], p->p[2] - center[2]};
    float length = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (length >= radius || p->pinned)
        return;
    if (length < 1e-6f)
        d[1] = 1, length = 1;
    for (int i = 0; i < 3; i++) {
        p->p[i] = center[i] + d[i] / length * radius;
        p->prev[i] += (p->p[i] - p->prev[i]) * friction;
    }
}
static void cloth_collide(Cloth *c) {
    float thickness = c->settings[CLOTH_THICKNESS], friction = c->settings[CLOTH_FRICTION];
    int count = c->columns * c->rows;
    World *w = c->world ? &worlds[c->world] : NULL;
    if (w && !w->used)
        w = NULL, c->world = 0;
    for (int i = 0; i < count; i++) {
        ClothPoint *p = &c->points[i];
        if (p->pinned)
            continue;
        for (int s = 0; s < c->sphere_count; s++)
            cloth_push(p, c->spheres[s], c->spheres[s][3] + thickness, friction);
        for (int s = 0; s < c->capsule_count; s++) {
            const float *k = c->capsules[s];
            float ab[3] = {k[3] - k[0], k[4] - k[1], k[5] - k[2]};
            float ap[3] = {p->p[0] - k[0], p->p[1] - k[1], p->p[2] - k[2]};
            float along = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
            float t = along > 1e-9f ? (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / along : 0;
            t = fminf(fmaxf(t, 0), 1);
            float center[3] = {k[0] + ab[0] * t, k[1] + ab[1] * t, k[2] + ab[2] * t};
            cloth_push(p, center, k[6] + thickness, friction);
        }
        if (c->has_floor && p->p[1] < c->floor + thickness) {
            p->p[1] = c->floor + thickness;
            p->prev[0] += (p->p[0] - p->prev[0]) * friction;
            p->prev[2] += (p->p[2] - p->prev[2]) * friction;
        }
        if (w) {
            double center[3] = {p->p[0], p->p[1], p->p[2]}, out[3];
            double depth = sphere_depth(w, center, thickness + 0.01, out);
            if (depth > 0)
                for (int k = 0; k < 3; k++) {
                    p->p[k] += (float)(out[k] * depth);
                    p->prev[k] += (p->p[k] - p->prev[k]) * friction;
                }
        }
    }
}
static float cloth_noise(float x) {
    return sinf(x) * 0.5f + sinf(x * 2.3f + 1.7f) * 0.3f + sinf(x * 5.1f + 4.1f) * 0.2f;
}
static void cloth_step(Cloth *c, float h, float blend) {
    const float *s = c->settings;
    int count = c->columns * c->rows;
    float keep = 1 - fminf(fmaxf(s[CLOTH_DAMPING], 0), 1);
    float h2 = h * h;
    /* wind on each triangle, by how squarely it meets the wind (and the cloth's own motion) */
    static float *force;
    static int force_capacity;
    if (force_capacity < count) {
        force_capacity = count;
        force = realloc(force, (size_t)count * 3 * sizeof(float));
    }
    memset(force, 0, (size_t)count * 3 * sizeof(float));
    float t = (float)c->clock;
    float turbulence = s[CLOTH_TURBULENCE], drag = s[CLOTH_DRAG];
    float gust = 1 + turbulence * cloth_noise(t * 1.3f);
    float wind[3] = {s[CLOTH_WIND] * gust, s[CLOTH_WIND + 1] * gust, s[CLOTH_WIND + 2] * gust};
    bool windy = drag > 0 && (wind[0] != 0 || wind[1] != 0 || wind[2] != 0 || turbulence > 0);
    if (windy || drag > 0)
        for (int r = 0; r + 1 < c->rows; r++)
            for (int k = 0; k + 1 < c->columns; k++)
                for (int half = 0; half < 2; half++) {
                    int i = r * c->columns + k;
                    int tri[3] = {i, i + c->columns, i + 1};
                    if (half)
                        tri[0] = i + 1, tri[1] = i + c->columns, tri[2] = i + c->columns + 1;
                    const float *a = c->points[tri[0]].p, *b = c->points[tri[1]].p,
                                *d = c->points[tri[2]].p;
                    float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                    float e2[3] = {d[0] - a[0], d[1] - a[1], d[2] - a[2]};
                    float n[3];
                    v3_cross(n, e1, e2); /* twice the area, along the normal */
                    float local = turbulence * cloth_noise(t * 2.1f + a[0] * 0.9f + a[2] * 0.7f + a[1] * 0.5f);
                    float relative[3];
                    for (int q = 0; q < 3; q++) {
                        float velocity = 0;
                        for (int v = 0; v < 3; v++)
                            velocity += (c->points[tri[v]].p[q] - c->points[tri[v]].prev[q]) / h;
                        relative[q] = wind[q] * (1 + local) - velocity / 3;
                    }
                    float area = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                    if (area < 1e-9f)
                        continue;
                    float meet = (n[0] * relative[0] + n[1] * relative[1] + n[2] * relative[2]) / area;
                    for (int v = 0; v < 3; v++)
                        for (int q = 0; q < 3; q++)
                            force[tri[v] * 3 + q] += n[q] * meet * drag * 0.5f / 3;
                }
    for (int i = 0; i < count; i++) {
        ClothPoint *p = &c->points[i];
        if (p->pinned) {
            memcpy(p->prev, p->p, sizeof p->prev);
            for (int q = 0; q < 3; q++)
                p->p[q] = p->pin_from[q] + (p->pin_to[q] - p->pin_from[q]) * blend;
            continue;
        }
        for (int q = 0; q < 3; q++) {
            float velocity = (p->p[q] - p->prev[q]) * keep;
            p->prev[q] = p->p[q];
            p->p[q] += velocity + (s[CLOTH_GRAVITY + q] + force[i * 3 + q] * 20) * h2;
        }
    }
    int iterations = (int)s[CLOTH_ITERATIONS];
    if (iterations < 1)
        iterations = 1;
    if (iterations > 50)
        iterations = 50;
    float stretch = fminf(fmaxf(s[CLOTH_STRETCH], 0), 1), bend = fminf(fmaxf(s[CLOTH_BEND], 0), 1);
    for (int it = 0; it < iterations; it++) {
        for (int i = 0; i < c->link_count; i++) {
            ClothLink *l = &c->links[i];
            ClothPoint *a = &c->points[l->a], *b = &c->points[l->b];
            float d[3] = {b->p[0] - a->p[0], b->p[1] - a->p[1], b->p[2] - a->p[2]};
            float length = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (length < 1e-7f)
                continue;
            float k = l->stiffness < 0 ? bend : l->stiffness * stretch;
            float wa = a->pinned ? 0 : 1, wb = b->pinned ? 0 : 1;
            if (wa + wb == 0)
                continue;
            float correction = (length - l->rest) / length * k / (wa + wb);
            for (int q = 0; q < 3; q++) {
                a->p[q] += d[q] * correction * wa;
                b->p[q] -= d[q] * correction * wb;
            }
        }
        if (it == iterations - 1 || it % 3 == 2)
            cloth_collide(c);
    }
    c->clock += h;
}
/* Moves the cloth on by `dt` seconds, in steps of 1/120 s (at most 16 a call). */
void ap_cloth_update(long id, double dt) {
    Cloth *c = cloth_of(id);
    if (!c)
        return;
    const double h = 1.0 / 120;
    c->waiting += fmin(fmax(dt, 0), 0.25);
    int steps = (int)(c->waiting / h);
    if (steps > 16) {
        steps = 16;
        c->waiting = steps * h;
    }
    for (int i = 0; i < steps; i++)
        cloth_step(c, (float)h, (float)(i + 1) / steps);
    c->waiting -= steps * h;
    if (steps > 0)
        for (int i = 0; i < c->columns * c->rows; i++)
            if (c->points[i].pinned)
                memcpy(c->points[i].pin_from, c->points[i].pin_to, sizeof c->points[i].pin_from);
}
/* Where point `index` is: results 0 to 2. */
void ap_cloth_point(long id, long index) {
    Cloth *c = cloth_of(id);
    if (!c || index < 0 || index >= c->columns * c->rows)
        return;
    for (int i = 0; i < 3; i++)
        A.result[i] = c->points[index].p[i];
}
/* Draws the cloth where it is (its points are already in world space), from both sides. */
void ap_cloth_draw(long id, long texture, long material, long r, long g, long b, long a) {
    if (!in3d())
        return;
    Cloth *c = cloth_of(id);
    Mesh *mesh = c ? mesh_of(c->mesh) : NULL;
    if (!mesh)
        return;
    flush3();
    int count = c->columns * c->rows;
    for (int i = 0; i < count; i++) {
        Vertex3 *v = &c->vertices[i];
        v->x = c->points[i].p[0], v->y = c->points[i].p[1], v->z = c->points[i].p[2];
        v->nx = v->ny = v->nz = 0;
    }
    for (int row = 0; row + 1 < c->rows; row++)
        for (int k = 0; k + 1 < c->columns; k++)
            for (int half = 0; half < 2; half++) {
                int i = row * c->columns + k;
                int tri[3] = {i, i + c->columns, i + 1};
                if (half)
                    tri[0] = i + 1, tri[1] = i + c->columns, tri[2] = i + c->columns + 1;
                Vertex3 *p = &c->vertices[tri[0]], *q = &c->vertices[tri[1]], *s = &c->vertices[tri[2]];
                float e1[3] = {q->x - p->x, q->y - p->y, q->z - p->z};
                float e2[3] = {s->x - p->x, s->y - p->y, s->z - p->z}, n[3];
                v3_cross(n, e1, e2);
                for (int v = 0; v < 3; v++) {
                    c->vertices[tri[v]].nx += n[0];
                    c->vertices[tri[v]].ny += n[1];
                    c->vertices[tri[v]].nz += n[2];
                }
            }
    for (int row = 0; row < c->rows; row++)
        for (int k = 0; k < c->columns; k++) {
            Vertex3 *v = &c->vertices[row * c->columns + k];
            float n[3] = {v->nx, v->ny, v->nz};
            v3_normalize(n);
            v->nx = n[0], v->ny = n[1], v->nz = n[2];
            /* the tangent runs along the columns, as u does */
            const Vertex3 *next = &c->vertices[row * c->columns + (k + 1 < c->columns ? k + 1 : k)];
            const Vertex3 *before = &c->vertices[row * c->columns + (k > 0 ? k - 1 : k)];
            float t[3] = {next->x - before->x, next->y - before->y, next->z - before->z};
            v3_normalize(t);
            v->tx = t[0], v->ty = t[1], v->tz = t[2], v->tw = 1;
        }
    glBindBuffer_(GL_ARRAY_BUFFER, mesh->vbo);
    glBufferSubData_(GL_ARRAY_BUFFER, 0, (ptrdiff_t)count * sizeof(Vertex3), c->vertices);
    AP_COLOR(color);
    float identity[16];
    m4_identity(identity);
    Texture *t = texture_of(texture);
    Draw3 d = {identity, t ? t->id : white(), color, true, false, false, material_of(material)};
    bool culling = A.culling;
    if (culling)
        glDisable_(GL_CULL_FACE);
    draw_mesh(mesh, &d, 0);
    if (culling)
        glEnable_(GL_CULL_FACE);
}

/* --- Audio --------------------------------------------------------------------------------- */
/* The music track (see ap_music_play). */
static struct {
    SDL_AudioStream *stream;
    stb_vorbis *vorbis;      /* .ogg, read from the file as it plays */
    Uint8 *wav;              /* .wav, loaded whole */
    Uint32 wav_length, wav_at;
    SDL_AudioSpec spec;
    bool loop, ended, paused;
    float volume;
    Sint64 decoded;          /* sample frames decoded since the start of the track */
    Sint64 total;            /* sample frames in the track */
} M;
static float music_speed = 1; /* kept from track to track (see ap_music_speed) */
static bool audio_open(void) {
    if (A.audio)
        return true;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO))
        return false;
    A.audio = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    return A.audio != 0;
}
static void audio_close(void) {
    ap_music_stop();
    for (int i = 0; i < AP_MAX_VOICES; i++)
        if (A.voices[i].stream)
            SDL_DestroyAudioStream(A.voices[i].stream);
    if (A.audio)
        SDL_CloseAudioDevice(A.audio);
    A.audio = 0;
}
static void spatial_aim(Voice *voice);
/* Refills looping voices, aims voices in space, and frees the ones that finished. */
static void audio_update(void) {
    for (int i = 0; i < AP_MAX_VOICES; i++) {
        Voice *voice = &A.voices[i];
        if (!voice->stream)
            continue;
        if (voice->spatial) {
            SDL_LockAudioStream(voice->stream);
            spatial_aim(voice);
            bool finished = voice->finished;
            SDL_UnlockAudioStream(voice->stream);
            if (finished && SDL_GetAudioStreamAvailable(voice->stream) <= 0) {
                SDL_DestroyAudioStream(voice->stream);
                voice->stream = NULL;
            }
            continue;
        }
        Sound *sound = &A.sounds[voice->sound];
        int queued = SDL_GetAudioStreamQueued(voice->stream);
        if (voice->looping && sound->used) {
            if (queued < (int)sound->length)
                SDL_PutAudioStreamData(voice->stream, sound->data, (int)sound->length);
        } else if (queued <= 0 && SDL_GetAudioStreamAvailable(voice->stream) <= 0) {
            SDL_DestroyAudioStream(voice->stream);
            voice->stream = NULL;
        }
    }
}
static int sound_slot(void) {
    for (int i = 1; i < AP_MAX_SOUNDS; i++)
        if (!A.sounds[i].used)
            return i;
    fail("too many sounds (%d)", AP_MAX_SOUNDS - 1);
    return 0;
}
static bool ends_with(const char *text, const char *suffix) {
    size_t n = strlen(text), m = strlen(suffix);
    return n >= m && SDL_strcasecmp(text + n - m, suffix) == 0;
}
/* Decodes a whole .ogg file into 16-bit samples. */
static bool load_ogg(const char *path, Sound *sound) {
    int channels = 0, rate = 0;
    short *samples = NULL;
    int frames = stb_vorbis_decode_filename(path, &channels, &rate, &samples);
    if (frames < 0 || !samples) {
        SDL_SetError("not a readable Ogg Vorbis file");
        return false;
    }
    size_t bytes = (size_t)frames * (size_t)channels * sizeof(short);
    sound->data = SDL_malloc(bytes ? bytes : 1);
    memcpy(sound->data, samples, bytes);
    free(samples);
    sound->length = (Uint32)bytes;
    sound->spec.format = SDL_AUDIO_S16;
    sound->spec.channels = channels;
    sound->spec.freq = rate;
    return true;
}
/* Loads a WAV or Ogg Vorbis (.ogg) file. */
long ap_sound_load(const char *path) {
    if (!ready())
        return 0;
    int slot = sound_slot();
    if (!slot)
        return 0;
    Sound *sound = &A.sounds[slot];
    if (ends_with(path, ".ogg") ? !load_ogg(path, sound)
                                : !SDL_LoadWAV(path, &sound->spec, &sound->data, &sound->length)) {
        fail("cannot load sound '%s': %s", path, SDL_GetError());
        return 0;
    }
    sound->used = true;
    return slot;
}
/* Makes a sound: a tone of `frequency` Hz lasting `seconds`, sliding to `end_frequency`,
   fading out. Waves: 0 sine, 1 square, 2 sawtooth, 3 triangle, 4 noise. */
long ap_sound_tone(long wave, double frequency, double end_frequency, double seconds,
                   double volume) {
    if (!ready())
        return 0;
    if (seconds <= 0 || seconds > 60) {
        fail("a tone lasts between 0 and 60 seconds");
        return 0;
    }
    int slot = sound_slot();
    if (!slot)
        return 0;
    const int rate = 44100;
    int count = (int)(seconds * rate);
    if (count < 1)
        count = 1;
    Sint16 *samples = SDL_malloc((size_t)count * sizeof(Sint16));
    double phase = 0;
    unsigned noise = 0x1234567u;
    for (int i = 0; i < count; i++) {
        double t = (double)i / count, f = frequency + (end_frequency - frequency) * t, value;
        phase += f / rate;
        double cycle = phase - floor(phase);
        switch (wave) {
        case 1:
            value = cycle < 0.5 ? 1 : -1;
            break;
        case 2:
            value = cycle * 2 - 1;
            break;
        case 3:
            value = cycle < 0.5 ? cycle * 4 - 1 : 3 - cycle * 4;
            break;
        case 4:
            noise = noise * 1664525u + 1013904223u;
            value = (noise >> 8 & 0xFFFF) / 32767.5 - 1;
            break;
        default:
            value = sin(cycle * 2 * M_PI);
        }
        /* A short attack avoids a click; the rest fades out. */
        double envelope = fmin(i / (rate * 0.004), 1.0) * (1 - t);
        samples[i] = (Sint16)(value * envelope * fmin(fmax(volume, 0), 1) * 32000);
    }
    Sound *sound = &A.sounds[slot];
    sound->spec.format = SDL_AUDIO_S16;
    sound->spec.channels = 1;
    sound->spec.freq = rate;
    sound->data = (Uint8 *)samples;
    sound->length = (Uint32)count * sizeof(Sint16);
    sound->used = true;
    return slot;
}
double ap_sound_seconds(long id) {
    if (id <= 0 || id >= AP_MAX_SOUNDS || !A.sounds[id].used)
        return 0;
    Sound *sound = &A.sounds[id];
    int frame = SDL_AUDIO_FRAMESIZE(sound->spec);
    return frame > 0 && sound->spec.freq > 0
               ? (double)sound->length / frame / sound->spec.freq
               : 0;
}
/* Plays a sound and returns a voice number (0 when no voice is free or there is no audio
   device). `pitch` 1 is unchanged; 2 is an octave up. */
long ap_sound_play(long id, double volume, double pitch, bool loop) {
    if (!ready())
        return 0;
    if (id <= 0 || id >= AP_MAX_SOUNDS || !A.sounds[id].used) {
        fail("playing a sound that is not loaded (or was freed)");
        return 0;
    }
    if (!audio_open())
        return 0;
    Sound *sound = &A.sounds[id];
    for (int i = 0; i < AP_MAX_VOICES; i++) {
        Voice *voice = &A.voices[i];
        if (voice->stream)
            continue;
        memset(voice, 0, sizeof *voice);
        voice->stream = SDL_CreateAudioStream(&sound->spec, NULL);
        if (!voice->stream || !SDL_BindAudioStream(A.audio, voice->stream)) {
            if (voice->stream)
                SDL_DestroyAudioStream(voice->stream);
            voice->stream = NULL;
            return 0;
        }
        SDL_SetAudioStreamGain(voice->stream, (float)(fmax(volume, 0) * A.master_volume));
        SDL_SetAudioStreamFrequencyRatio(voice->stream, (float)fmin(fmax(pitch, 0.05), 8));
        SDL_PutAudioStreamData(voice->stream, sound->data, (int)sound->length);
        if (!loop)
            SDL_FlushAudioStream(voice->stream);
        voice->sound = (int)id;
        voice->looping = loop;
        return i + 1;
    }
    return 0;
}
/* --- Sound in space ------------------------------------------------------------------------ */
/* Where the listener is and which way it faces (y is up); voices in space follow at once. */
void ap_listener(double x, double y, double z, double fx, double fy, double fz) {
    A.listener[0] = (float)x, A.listener[1] = (float)y, A.listener[2] = (float)z;
    float forward[3] = {(float)fx, (float)fy, (float)fz}, up[3] = {0, 1, 0}, right[3];
    if (forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2] < 1e-12f)
        return;
    v3_normalize(forward);
    v3_cross(right, forward, up);
    /* Looking straight up or down keeps the last right-hand direction. */
    if (right[0] * right[0] + right[2] * right[2] > 1e-8f) {
        right[1] = 0;
        v3_normalize(right);
        memcpy(A.listener_right, right, sizeof right);
    }
    memcpy(A.listener_forward, forward, sizeof forward);
    for (int i = 0; i < AP_MAX_VOICES; i++)
        if (A.voices[i].stream && A.voices[i].spatial) {
            SDL_LockAudioStream(A.voices[i].stream);
            spatial_aim(&A.voices[i]);
            SDL_UnlockAudioStream(A.voices[i].stream);
        }
}
/* How loud a voice in space is in each ear, and how muffled, for where it is: full volume
   within `near`, falling off with distance (inverse, as sound does) and fading to silence at
   `far`; panned between the ears with equal power, never fully into one ear; and quieter and
   darker behind the listener, so front and back can be told apart. Called with the voice's
   stream locked. */
static void spatial_aim(Voice *voice) {
    float d[3] = {voice->position[0] - A.listener[0], voice->position[1] - A.listener[1],
                  voice->position[2] - A.listener[2]};
    float distance = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    float gain = 1, side = 0, ahead = 1;
    if (distance > 1e-4f) {
        if (distance > voice->near)
            gain = voice->near / distance;
        if (voice->far > voice->near) {
            float fade = (voice->far - distance) / (voice->far - voice->near);
            gain *= fminf(fmaxf(fade * 4, 0), 1); /* the last quarter fades out */
        }
        side = (d[0] * A.listener_right[0] + d[1] * A.listener_right[1] +
                d[2] * A.listener_right[2]) / distance;
        ahead = (d[0] * A.listener_forward[0] + d[1] * A.listener_forward[1] +
                 d[2] * A.listener_forward[2]) / distance;
        /* Very close sounds are heard more evenly by both ears. */
        float closeness = fminf(distance / fmaxf(voice->near * 0.5f, 1e-3f), 1);
        side *= closeness;
        ahead = ahead * closeness + (1 - closeness);
    }
    float behind = fmaxf(-ahead, 0);
    gain *= 1 - 0.3f * behind;
    float angle = (side * 0.85f + 1) * (float)M_PI / 4;
    voice->left = cosf(angle) * gain * (float)M_SQRT2;
    voice->right = sinf(angle) * gain * (float)M_SQRT2;
    voice->cutoff = behind;
}
/* Feeds a voice in space: the next samples of its sound, low-passed when behind the listener
   and spread over the two ears, gliding to the latest targets so moving sounds do not click.
   Runs on the audio thread with the stream locked. */
static void SDLCALL spatial_feed(void *userdata, SDL_AudioStream *stream, int additional,
                                 int total) {
    (void)total;
    Voice *voice = (Voice *)userdata;
    if (voice->finished || voice->sound <= 0 || !A.sounds[voice->sound].mono)
        return;
    const Sound *sound = &A.sounds[voice->sound];
    float rate = sound->spec.freq > 0 ? (float)sound->spec.freq : 44100;
    float chunk[512 * 2];
    float glide = 1 - expf(-1 / (0.01f * rate)); /* about 10 ms to reach a new target */
    int wanted = additional / (int)(2 * sizeof(float));
    while (wanted > 0 && !voice->finished) {
        int n = wanted < 512 ? wanted : 512, made = 0;
        for (; made < n; made++) {
            if (voice->at >= sound->mono_frames) {
                if (!voice->looping || sound->mono_frames == 0) {
                    voice->finished = true;
                    break;
                }
                voice->at = 0;
            }
            voice->heard_left += (voice->left - voice->heard_left) * glide;
            voice->heard_right += (voice->right - voice->heard_right) * glide;
            voice->heard_cutoff += (voice->cutoff - voice->heard_cutoff) * glide;
            /* One pole: open at 18 kHz in front, about 2.5 kHz straight behind. */
            float hz = 18000 - 15500 * voice->heard_cutoff;
            float a = 1 - expf(-2 * (float)M_PI * hz / rate);
            voice->filter += (sound->mono[voice->at++] - voice->filter) * a;
            chunk[made * 2] = voice->filter * voice->heard_left;
            chunk[made * 2 + 1] = voice->filter * voice->heard_right;
        }
        if (made > 0)
            SDL_PutAudioStreamData(stream, chunk, made * (int)(2 * sizeof(float)));
        wanted -= n;
    }
    if (voice->finished)
        SDL_FlushAudioStream(stream);
}
/* The sound as float mono, for playing in space (stereo files are mixed down). */
static bool sound_mono(Sound *sound) {
    if (sound->mono)
        return true;
    SDL_AudioSpec mono = {SDL_AUDIO_F32, 1, sound->spec.freq};
    Uint8 *out = NULL;
    int bytes = 0;
    if (!SDL_ConvertAudioSamples(&sound->spec, sound->data, (int)sound->length, &mono, &out,
                                 &bytes))
        return false;
    sound->mono = (float *)out;
    sound->mono_frames = (Uint32)(bytes / (int)sizeof(float));
    return true;
}
/* Plays a sound at a point in space and returns its voice (0 when none is free or there is no
   audio device). Full volume within `near`, silent beyond `far`. */
long ap_sound_play_at(long id, double x, double y, double z, double volume, double pitch,
                      bool loop, double near, double far) {
    if (!ready())
        return 0;
    if (id <= 0 || id >= AP_MAX_SOUNDS || !A.sounds[id].used) {
        fail("playing a sound that is not loaded (or was freed)");
        return 0;
    }
    if (!audio_open())
        return 0;
    Sound *sound = &A.sounds[id];
    if (!sound_mono(sound)) {
        fail("cannot play the sound in space: %s", SDL_GetError());
        return 0;
    }
    for (int i = 0; i < AP_MAX_VOICES; i++) {
        Voice *voice = &A.voices[i];
        if (voice->stream)
            continue;
        memset(voice, 0, sizeof *voice);
        voice->sound = (int)id;
        voice->looping = loop;
        voice->spatial = true;
        voice->position[0] = (float)x, voice->position[1] = (float)y, voice->position[2] = (float)z;
        voice->near = (float)fmax(near, 0.01);
        voice->far = (float)fmax(far, 0);
        spatial_aim(voice);
        voice->heard_left = voice->left;
        voice->heard_right = voice->right;
        voice->heard_cutoff = voice->cutoff;
        SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, sound->spec.freq};
        voice->stream = SDL_CreateAudioStream(&spec, NULL);
        if (!voice->stream) {
            voice->spatial = false;
            return 0;
        }
        SDL_SetAudioStreamGain(voice->stream, (float)(fmax(volume, 0) * A.master_volume));
        SDL_SetAudioStreamFrequencyRatio(voice->stream, (float)fmin(fmax(pitch, 0.05), 8));
        SDL_SetAudioStreamGetCallback(voice->stream, spatial_feed, voice);
        if (!SDL_BindAudioStream(A.audio, voice->stream)) {
            SDL_DestroyAudioStream(voice->stream);
            voice->stream = NULL;
            voice->spatial = false;
            return 0;
        }
        return i + 1;
    }
    return 0;
}
static Voice *voice_of(long voice);
/* Moves a voice in space (a sound that travels with its source). */
void ap_voice_move(long id, double x, double y, double z) {
    Voice *voice = voice_of(id);
    if (!voice || !voice->spatial)
        return;
    SDL_LockAudioStream(voice->stream);
    voice->position[0] = (float)x, voice->position[1] = (float)y, voice->position[2] = (float)z;
    spatial_aim(voice);
    SDL_UnlockAudioStream(voice->stream);
}
/* The ear gains a voice in space has now: results 0 (left) and 1 (right), and 2 how muffled it
   is (0 in front, 1 straight behind). */
void ap_voice_ears(long id) {
    Voice *voice = voice_of(id);
    A.result[0] = A.result[1] = A.result[2] = 0;
    if (!voice || !voice->spatial)
        return;
    SDL_LockAudioStream(voice->stream);
    A.result[0] = voice->left, A.result[1] = voice->right, A.result[2] = voice->cutoff;
    SDL_UnlockAudioStream(voice->stream);
}
static Voice *voice_of(long voice) {
    return voice > 0 && voice <= AP_MAX_VOICES && A.voices[voice - 1].stream ? &A.voices[voice - 1]
                                                                             : NULL;
}
void ap_voice_stop(long id) {
    Voice *voice = voice_of(id);
    if (voice) {
        SDL_DestroyAudioStream(voice->stream);
        voice->stream = NULL;
    }
}
bool ap_voice_playing(long id) {
    return voice_of(id) != NULL;
}
void ap_voice_volume(long id, double volume) {
    Voice *voice = voice_of(id);
    if (voice)
        SDL_SetAudioStreamGain(voice->stream, (float)(fmax(volume, 0) * A.master_volume));
}
void ap_voice_pitch(long id, double pitch) {
    Voice *voice = voice_of(id);
    if (voice)
        SDL_SetAudioStreamFrequencyRatio(voice->stream, (float)fmin(fmax(pitch, 0.05), 8));
}
void ap_voice_pause(long id, bool paused) {
    Voice *voice = voice_of(id);
    if (!voice)
        return;
    if (paused)
        SDL_UnbindAudioStream(voice->stream);
    else
        SDL_BindAudioStream(A.audio, voice->stream);
}
void ap_stop_all(void) {
    for (int i = 1; i <= AP_MAX_VOICES; i++)
        ap_voice_stop(i);
}
/* The volume of everything, 0 to 1; applies to sounds played after the call. */
void ap_master_volume(double volume) {
    A.master_volume = (float)fmin(fmax(volume, 0), 1);
    if (M.stream)
        SDL_SetAudioStreamGain(M.stream, M.volume * A.master_volume);
}
bool ap_audio_available(void) {
    return A.open && audio_open();
}
/* --- Music: one track streamed from its file, decoded on the audio thread as it plays ------ */
static void SDLCALL music_feed(void *userdata, SDL_AudioStream *stream, int additional, int total) {
    (void)userdata;
    (void)total;
    short chunk[4096 * 2];
    int channels = M.spec.channels, frame = channels * (int)sizeof(short), empty_passes = 0;
    while (additional > 0 && !M.ended) {
        int got = 0;
        if (M.vorbis) {
            int want = (int)(sizeof chunk / sizeof chunk[0]) / channels * channels;
            got = stb_vorbis_get_samples_short_interleaved(M.vorbis, channels, chunk, want) * frame;
            if (got > 0)
                SDL_PutAudioStreamData(stream, chunk, got);
        } else if (M.wav) {
            Uint32 left = M.wav_length - M.wav_at;
            got = (int)(left < (Uint32)additional ? left : (Uint32)additional);
            if (got > 0)
                SDL_PutAudioStreamData(stream, M.wav + M.wav_at, got);
            M.wav_at += (Uint32)got;
        }
        if (got > 0) {
            M.decoded += got / frame;
            additional -= got;
            empty_passes = 0;
            continue;
        }
        if (!M.loop || ++empty_passes > 1) { /* the end (or an empty file) */
            M.ended = true;
            SDL_FlushAudioStream(stream);
            break;
        }
        if (M.vorbis)
            stb_vorbis_seek_start(M.vorbis);
        M.wav_at = 0;
        M.decoded = 0;
    }
}
void ap_music_stop(void) {
    if (M.stream)
        SDL_DestroyAudioStream(M.stream);
    if (M.vorbis)
        stb_vorbis_close(M.vorbis);
    SDL_free(M.wav);
    memset(&M, 0, sizeof M);
}
/* Starts streaming a .ogg or .wav file as the music, replacing any playing. */
bool ap_music_play(const char *path, double volume, bool loop) {
    ap_music_stop();
    if (!ready() || !audio_open())
        return false;
    if (ends_with(path, ".ogg")) {
        int error = 0;
        M.vorbis = stb_vorbis_open_filename(path, &error, NULL);
        if (!M.vorbis) {
            fail("cannot play music '%s': not a readable Ogg Vorbis file", path);
            return false;
        }
        stb_vorbis_info info = stb_vorbis_get_info(M.vorbis);
        M.spec.format = SDL_AUDIO_S16;
        M.spec.channels = info.channels;
        M.spec.freq = (int)info.sample_rate;
        M.total = stb_vorbis_stream_length_in_samples(M.vorbis);
    } else {
        if (!SDL_LoadWAV(path, &M.spec, &M.wav, &M.wav_length)) {
            fail("cannot play music '%s': %s", path, SDL_GetError());
            memset(&M, 0, sizeof M);
            return false;
        }
        M.total = M.wav_length / SDL_AUDIO_FRAMESIZE(M.spec);
    }
    M.loop = loop;
    M.volume = (float)fmax(volume, 0);
    M.stream = SDL_CreateAudioStream(&M.spec, NULL);
    if (!M.stream || !SDL_BindAudioStream(A.audio, M.stream)) {
        ap_music_stop();
        return false;
    }
    SDL_SetAudioStreamGain(M.stream, M.volume * A.master_volume);
    SDL_SetAudioStreamFrequencyRatio(M.stream, music_speed);
    SDL_SetAudioStreamGetCallback(M.stream, music_feed, NULL);
    return true;
}
bool ap_music_playing(void) {
    if (!M.stream)
        return false;
    SDL_LockAudioStream(M.stream);
    bool playing = !M.ended || SDL_GetAudioStreamQueued(M.stream) > 0;
    SDL_UnlockAudioStream(M.stream);
    return playing;
}
void ap_music_pause(bool paused) {
    if (!M.stream || M.paused == paused)
        return;
    M.paused = paused;
    if (paused)
        SDL_UnbindAudioStream(M.stream);
    else
        SDL_BindAudioStream(A.audio, M.stream);
}
void ap_music_volume(double volume) {
    M.volume = (float)fmax(volume, 0);
    if (M.stream)
        SDL_SetAudioStreamGain(M.stream, M.volume * A.master_volume);
}
/* How fast the music plays (and how high): 1 as recorded, 2 twice as fast and an octave up. */
void ap_music_speed(double ratio) {
    music_speed = (float)fmin(fmax(ratio, 0.01), 100);
    if (M.stream)
        SDL_SetAudioStreamFrequencyRatio(M.stream, music_speed);
}
/* Seconds into the track that are being heard (decoded, less what waits in the stream). */
double ap_music_position(void) {
    if (!M.stream || M.spec.freq <= 0)
        return 0;
    SDL_LockAudioStream(M.stream);
    Sint64 heard = M.decoded - SDL_GetAudioStreamQueued(M.stream) / SDL_AUDIO_FRAMESIZE(M.spec);
    SDL_UnlockAudioStream(M.stream);
    if (heard < 0)
        heard += M.total; /* just looped */
    return (double)heard / M.spec.freq;
}
double ap_music_length(void) {
    return M.stream && M.spec.freq > 0 ? (double)M.total / M.spec.freq : 0;
}
void ap_music_seek(double seconds) {
    if (!M.stream)
        return;
    SDL_LockAudioStream(M.stream);
    Sint64 frame = (Sint64)(fmax(seconds, 0) * M.spec.freq);
    if (frame >= M.total)
        frame = M.total > 0 ? M.total - 1 : 0;
    if (M.vorbis)
        stb_vorbis_seek(M.vorbis, (unsigned)frame);
    else
        M.wav_at = (Uint32)(frame * SDL_AUDIO_FRAMESIZE(M.spec));
    M.decoded = frame;
    M.ended = false;
    SDL_ClearAudioStream(M.stream);
    SDL_UnlockAudioStream(M.stream);
}
void ap_sound_free(long id) {
    if (id <= 0 || id >= AP_MAX_SOUNDS || !A.sounds[id].used)
        return;
    for (int i = 0; i < AP_MAX_VOICES; i++)
        if (A.voices[i].stream && A.voices[i].sound == id) {
            SDL_DestroyAudioStream(A.voices[i].stream);
            A.voices[i].stream = NULL;
        }
    SDL_free(A.sounds[id].data);
    SDL_free(A.sounds[id].mono);
    memset(&A.sounds[id], 0, sizeof A.sounds[id]);
}
