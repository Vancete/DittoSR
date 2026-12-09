// Offline test of the DLL: drives <dir>\<dll> through the FidelityFX API as a game does, upscaling a synthetic HDR scene
// rendered jittered at render size with reversed-Z depth and motion vectors. What upscales follows <dir>\dittosr.ini
// (enabled=0 with AMD's DLL next to it as <dll>.orig.dll: AMD's FSR, for comparison).
//   harness.exe <dir> <png prefix> [key=value ...]
//     dll=amd_fidelityfx_dx12.dll (or amd_fidelityfx_loader_dx12.dll)
//     scene=tiles     a detailed background panning, a nearer square moving the other way (disocclusion, ghosting)
//     scene=glints    a dark ground with small, very bright HDR sparks panning (flashes: flick=1's sparkle)
//     scene=grass     thin grass blades over a cracked ground, the camera panning (one motion for every depth: a turn)
//     scene=wires     power cables 0.3 - 1.5 output pixels thick and a chain-link fence (bars 0.7 pixels, 11 apart)
//                     against a bright sky, panning by vel as the grass (vel=0: at rest) - geometry thinner than a render
//                     pixel at 3x, what flickers most there
//     scene=fire      a fire: a flipbook particle - an ellipse of bright HDR noise (1 - 8) whose texture is another
//                     every flip= frames (3), as games animate fire and smoke, with no motion vectors and no depth of its
//                     own - over a dim textured wall, the camera panning by vel (vel=0: still)
//     scene=corner    a wall receding to the right under a ceiling, a thin bright HDR strip of light along their joint,
//                     the camera still - Ditto Relight's GI from a light nearly in a surface's plane (it should fade
//                     smoothly down the wall); the scene's own lighting flat, so what Relight adds shows alone;
//                     dolly=0.01: the camera moving toward it that much a frame (driving: every depth changing)
//     scene=orbit     the camera turning round a car by vel degrees a frame (3; 0.3 - 1.7 x that by turns, as a hand on a
//                     gamepad's right stick), 12 thin posts round it, a ground and a city's walls under a sky: parallax
//                     at every depth and the background uncovered round the car - frame generation's hardest case
//     frames=64, ratio=1.5 (output / render; output 1440x810), vel=3 (grass: output pixels a frame), sharpen=0,
//                     dense=1 (grass: blades x dense, thinner by its square root), wobble=0 (grass: the speed vel - wobble, vel,
//                     vel + wobble in turn), blur=0 (grass: motion blur over
//                     blur x vel output pixels, in the render and the reference alike - the game's, before the upscale)
//     stop=0          grass: the pan stops after this frame (stop=24: how fast the image gets sharp again at rest)
//     fg=0            1: FSR 3.1's frame generation through the DLL (D3D12; its own context: no AMD's DLL alongside) -
//                     the in-between image (half a frame back) measured against the scene then; 2: the frame itself
//                     measured the same way (as if shown twice - the baseline); 3: the mean of that frame and the one
//                     before (a blend - the other baseline). fgn=8: the last this many in-between images measured; with
//                     fg=, also the contours' PSNR - on the pixels within 6 of a jump of more than 1 pixel in the
//                     scene's motion (the edges an in-between image gets wrong first)
//     sky=0           grass: 1 - dark blades against a bright HDR sky (6 - 25)
//     wind=0          grass: the blades sway in the wind, their tips this many pixels (period ~19 frames), with no
//                     motion vectors of their own - as games animate foliage and hair
//     spec=0          1: bright reflections sliding at half the pan's speed, no motion vectors of their own
//     light=0         1: a shadow sweeping across the screen with no motion vectors (a change only the clip and the
//                     reaction catch)
//     radiance=1      the colour handed over x this (a game in physical units: pair it with exposure_scale=1/K in the
//                     ini); the output / K is compared. A NaN or infinite output pixel counts as black
//     velocity=, reactive=  FSR 3.1's velocity factor and reactiveness scale through ffxConfigure (OptiScaler's sliders
//                     and presets; DittoSR: the frame weight)
//     maxres=0        1: the inputs' textures at the output size, the render in their top-left (magenta outside)
//     switch=N:R      the ratio R from frame N on, in the same textures (a resolution change, a ratio override)
//     autoexp=0       1: FSR's auto exposure flag (no exposure texture given - the upscaler measures it, as The Witcher 3 asks)
//     mvs=1           the motion vectors handed to the upscaler x this (0.8: 20 % short - a game's imprecise ones; the
//                     clip has to catch what they miss)
//     ghost=0         1: the ghosting - over the last 8 frames, the pixels uncovered within the 8 frames before (their
//                     centre's depth farther now than then: a moving object's trail), the output's mean error there
//                     against the reference (x 1000, perceptual; tiles: the square's trail)
//     out=1440x810    the output size (the render: out / ratio); psnr=0: the GPU time alone (no reference, no PNGs)
//     api=dx12        or dx11: the upscaler on D3D11 through the DLL's NGX exports (dll=nvngx.dll), as OptiScaler hands
//                     it a game's DLSS inputs (DITTO_D3D11_DEBUG=1: the D3D11 debug layer); or vk: the upscaler on
//                     Vulkan (dll=amd_fidelityfx_vk.dll) - a device with no extension and no
//                     optional feature, as the least a game may hand over; gpu= its physical device's index
//     outfmt=rgba16f  or rgba8: the output's format (the Vulkan passes are compiled per output format); r11g11b10 (D3D12
//                     only): R11G11B10_FLOAT, as many D3D12 games hand FSR theirs
//     (DITTO_D3D12_DEBUG=1 in the environment: the D3D12 debug layer, its warnings and errors printed; 2: with
//     GPU-based validation)
// Reported: the upscale's GPU time (timestamps either side of its dispatch, the median); PSNR against the scene
// supersampled 4x4 at output size (in a perceptual domain: sqrt of Reinhard), at the
// middle and last frames, PNGs of both; with an integer pan (grass), the shimmer - the mean difference between frame t
// and frame t - 1 shifted by the pan over the last 16 frames, 0 for a perfect upscaler (x 1000, perceptual); the flicker,
// any scene and speed, with flick=1: over the last 8 frames, on a central 640 x 360, the output's change between frames against the
// reference's (x 1000, perceptual); the ghosting with ghost=1 (see above).
// test/bench.py runs a matrix of these at 1x and 3x, DittoSR against AMD's FSR.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_6.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>

#include "ffx_api/ffx_api.h"
#include "ffx_api/ffx_upscale.h"
#include "ffx_api/ffx_framegeneration.h"
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include "ffx_api/vk/ffx_api_vk.h"
#include <string>
#include "ngx_abi.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12 0x0000002u
struct ffxCreateBackendDX12Desc {
    ffxCreateContextDescHeader header;
    ID3D12Device *device;
};

static uint32_t OW = 1440, OH = 810;  // (out=)
static uint32_t RW = 960, RH = 540;
static bool g_grass, g_glints, g_corner, g_wires, g_fire, g_orbit;
static int g_flip = 3;  // (fire: a new texture every this many frames)
static bool g_out11;  // (outfmt=r11g11b10: the output R11G11B10_FLOAT, as many D3D12 games hand FSR theirs)
static float g_vel = 3.0f, g_dense = 1.0f, g_blur = 0.0f, g_mvs = 1.0f, g_radiance = 1.0f;
static int g_wobble = 0, g_light = 0, g_sky = 0, g_spec = 0;
static int g_stop = 0;  // (stop=: the pan stops after this frame - how fast the image gets sharp again)
static float g_dolly = 0.0f;  // (dolly=: the corner's camera moving forward this much a frame)
static float g_wind = 0.0f;  // (wind=: the blades' tips sway this many output pixels, with no motion vectors of their own)
// the pan's speed at frame t (output pixels): vel, or vel - wobble, vel, vel + wobble in turn - a hand on the mouse
// (the time a float: fg= compares the in-between images with the scene half a frame back)
static float pan_vel(float t) {
    if (g_stop > 0 && t > g_stop) return 0.0f;
    int ti = (int)floorf(t);
    return t <= 0 ? g_vel : g_vel + g_wobble * ((ti * 7) % 3 - 1);
}
static float pan_pos(float t) {  // (the sum of pan_vel(1 .. t))
    if (g_stop > 0 && t > g_stop) t = (float)g_stop;
    int ti = (int)floorf(t);
    return g_vel * t + (ti % 3 == 2 ? g_wobble : 0);
}
static const float BG_VEL[2] = {1.7f, 0.6f};  // (tiles: output pixels per frame)
static const float FG_VEL[2] = {-4.3f, 2.1f};

#define CHECK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { printf("%s failed 0x%08x (line %d)\n", #x, (unsigned)hr_, __LINE__); exit(1); } } while (0)

// ---- the scenes, in output pixels at frame t
struct Sample { float rgb[3]; float depth; float mv[2]; };  // mv: output pixels, the previous position - this one

static float bg(float x, float y) {
    // fine diagonal lines, a zone plate, and hard-edged bright tiles (HDR highlights)
    float r2 = (x - 700) * (x - 700) + (y - 400) * (y - 400);
    float zp = 0.5f + 0.5f * cosf(r2 * 0.00035f);
    float lines = fmodf(fabsf(x * 0.7f + y * 0.3f), 9.0f) < 1.2f ? 1.0f : 0.0f;
    int tx = (int)floorf(x / 64.0f), ty = (int)floorf(y / 64.0f);
    float tile = ((tx + ty) & 1) ? 0.15f : 0.05f;
    float bright = ((tx * 7 + ty * 3) % 11 == 0) ? 8.0f : 0.0f;
    return tile + 0.4f * zp + 0.6f * lines + bright * (fmodf(x, 64.0f) > 32.0f ? 1.0f : 0.0f);
}
static Sample tiles(float x, float y, float t) {
    Sample s;
    float fx = 300 + FG_VEL[0] * t, fy = 200 + FG_VEL[1] * t;
    fx = fmodf(fmodf(fx, (float)OW) + OW, (float)OW), fy = fmodf(fmodf(fy, (float)OH) + OH, (float)OH);
    float lx = x - fx, ly = y - fy;
    if (lx >= 0 && lx < 220 && ly >= 0 && ly < 160) {
        float v = (fmodf(lx, 20.0f) < 3.0f || fmodf(ly, 20.0f) < 3.0f) ? 1.0f : 0.3f;
        s.rgb[0] = 1.5f * v, s.rgb[1] = 0.4f * v, s.rgb[2] = 0.2f * v;
        s.depth = 0.8f;  // (reversed-Z: nearer)
        s.mv[0] = -FG_VEL[0], s.mv[1] = -FG_VEL[1];  // (the square moves by +FG_VEL: it was FG_VEL back)
        return s;
    }
    float sx = x + BG_VEL[0] * t, sy = y + BG_VEL[1] * t;
    float v = bg(sx, sy);
    s.rgb[0] = v, s.rgb[1] = v * 0.9f + 0.05f, s.rgb[2] = v * 0.8f + 0.1f * bg(sx * 0.5f, sy * 0.5f);
    s.depth = 0.1f;
    s.mv[0] = BG_VEL[0], s.mv[1] = BG_VEL[1];
    return s;
}

// corner (scene=corner): the view's ray through output pixel (x, y) (the camera's vertical fov 1 radian, as the dispatch
// says), against a wall through (0, 0, 4) turned 0.6 radians (receding to the right) and a ceiling at y = 1 in front of
// it; the ceiling within 0.06 of the wall a strip of light (HDR 12, 8, 3), the rest dim, the wall a flat grey
static Sample corner(float x, float y, float t) {
    Sample s;
    float ty = tanf(0.5f), tx = ty * OW / OH;
    float dx = (2.0f * x / OW - 1.0f) * tx, dy = (1.0f - 2.0f * y / OH) * ty;
    float cz = g_dolly * t;  // (the camera at (0, 0, cz), looking down z)
    const float a = 0.6f, nx = -sinf(a), nz = -cosf(a), d0 = nz * 4.0f;  // (the wall: n . p = d0, n toward the camera)
    float tw = (d0 - nz * cz) / (nx * dx + nz);
    float tc = dy > 1e-4f ? 1.0f / dy : 1e30f;
    float tt = fminf(tw, tc);
    // (the motion: the point seen from the last frame's camera, g_dolly behind)
    float zp = tt + g_dolly, dxp = tt * dx / zp, dyp = tt * dy / zp;
    s.mv[0] = (dxp / tx + 1.0f) * 0.5f * OW - x, s.mv[1] = (1.0f - dyp / ty) * 0.5f * OH - y;
    if (tc < tw) {
        float px = tt * dx, pz = cz + tt;
        float dist = (nx * px + nz * pz) - d0;  // (from the wall, in front of it)
        if (dist < 0.06f) s.rgb[0] = 12.0f, s.rgb[1] = 8.0f, s.rgb[2] = 3.0f;
        else s.rgb[0] = s.rgb[1] = s.rgb[2] = 0.04f;
    } else {
        s.rgb[0] = s.rgb[1] = s.rgb[2] = 0.12f;
    }
    s.depth = 0.1f / tt;  // (reversed-Z, the dispatch's near 0.1, far 1e6)
    return s;
}

static uint32_t hash(int32_t a, int32_t b) {
    uint32_t h = (uint32_t)a * 0x8da6b343u ^ (uint32_t)b * 0xd8163841u;
    h ^= h >> 13, h *= 0x5bd1e995u, h ^= h >> 15;
    return h;
}
static float hf(int32_t a, int32_t b, int k) { return (float)(hash(a * 7 + k, b * 13 - k) & 0xffff) / 65535.0f; }

// orbit (scene=orbit): the camera turning round a car as a gamepad's right stick turns it - a third-person game's view,
// what frame generation finds hardest (parallax at every depth, the background uncovered round the car, thin posts
// crossing everything). The car (a panelled body and a cabin with dark windows) at the centre; 12 posts 5 cm thick and
// 3 m high, banded - 8 at 4.5 m round the car (the camera passes close by them), 4 at 12 m -; a ground of 1 m tiles; a
// city's walls of lit windows at 40 m under a sky. The camera 7 m from the car, 1.6 m up, looking at it (the vertical
// fov 1 radian, as the dispatch says): its turn vel degrees a frame on average, speeding up and easing off (0.3 - 1.7 x)
// every 32 frames
struct V3 {
    float x, y, z;
};
static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
static float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross3(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 norm3(V3 a) { return a * (1.0f / sqrtf(dot3(a, a))); }
struct OrbitCam {
    V3 c, f, r, u;
    float tx, ty;
};
static OrbitCam orbit_cam(float t) {
    const float w = g_vel * 0.0174533f, P = 32.0f;
    float a = 0.6f + w * t + 0.7f * w * P / 6.2832f * sinf(6.2832f * t / P);
    OrbitCam k;
    k.c = {7.0f * sinf(a), 1.6f, 7.0f * cosf(a)};
    k.f = norm3(V3{0.0f, 0.7f, 0.0f} - k.c), k.r = norm3(cross3(k.f, V3{0, 1, 0})), k.u = cross3(k.r, k.f);
    k.ty = tanf(0.5f), k.tx = k.ty * OW / OH;
    return k;
}
// a ray against a box: nearer than tn, the distance and the face's normal
static bool orbit_box(V3 o, V3 d, V3 b0, V3 b1, float &tn, V3 &n) {
    float t0 = 0.0f, t1 = 1e30f;
    const float *po = &o.x, *pd = &d.x, *p0 = &b0.x, *p1 = &b1.x;
    int axis = -1;
    float sgn = 1;
    for (int i = 0; i < 3; i++) {
        if (fabsf(pd[i]) < 1e-9f) {
            if (po[i] < p0[i] || po[i] > p1[i]) return false;
            continue;
        }
        float a = (p0[i] - po[i]) / pd[i], b = (p1[i] - po[i]) / pd[i];
        float s = -1;
        if (a > b) std::swap(a, b), s = 1;
        if (a > t0) t0 = a, axis = i, sgn = s;
        t1 = fminf(t1, b);
    }
    if (t0 > t1 || axis < 0 || t0 >= tn) return false;
    tn = t0, n = {0, 0, 0}, (&n.x)[axis] = sgn;
    return true;
}
static Sample orbit(float x, float y, float t) {
    Sample s;
    OrbitCam k = orbit_cam(t);
    V3 d = norm3(k.f + k.r * ((2.0f * x / OW - 1.0f) * k.tx) + k.u * ((1.0f - 2.0f * y / OH) * k.ty)), o = k.c;
    float tn = 1e30f;
    V3 n = {0, 1, 0}, col = {0, 0, 0};
    int what = 0;  // (0 the sky, 1 the ground, 2 the walls, 3 the body, 4 the cabin, 5 a post)
    if (d.y < 0) tn = -o.y / d.y, what = 1;
    {  // (the walls: the cylinder of radius 40 round the car, from inside)
        float a = d.x * d.x + d.z * d.z, b = o.x * d.x + o.z * d.z, c = o.x * o.x + o.z * o.z - 1600.0f;
        float tw = (-b + sqrtf(b * b - a * c)) / a;
        if (tw < tn) {
            V3 p = o + d * tw;
            float ang = atan2f(p.z, p.x) * 40.0f;  // (along the walls, in metres)
            int bi = (int)floorf(ang / 9.0f);
            if (p.y < 6.0f + 16.0f * hf(bi, 3, 30)) tn = tw, what = 2, n = norm3(V3{-p.x, 0, -p.z});
        }
    }
    if (orbit_box(o, d, {-0.9f, 0.25f, -2.1f}, {0.9f, 1.0f, 2.1f}, tn, n)) what = 3;
    if (orbit_box(o, d, {-0.75f, 1.0f, -1.1f}, {0.75f, 1.45f, 0.9f}, tn, n)) what = 4;
    for (int i = 0; i < 12; i++) {  // (the posts: vertical cylinders)
        float pa = i < 8 ? 0.3927f + i * 0.7854f : 0.17f + (i - 8) * 1.5708f, pr = i < 8 ? 4.5f : 12.0f;
        float px = pr * cosf(pa), pz = pr * sinf(pa), ox = o.x - px, oz = o.z - pz;
        float a = d.x * d.x + d.z * d.z, b = ox * d.x + oz * d.z, c = ox * ox + oz * oz - 0.025f * 0.025f, disc = b * b - a * c;
        if (disc < 0) continue;
        float tp = (-b - sqrtf(disc)) / a;
        float py = o.y + d.y * tp;
        if (tp > 0 && tp < tn && py < 3.0f) tn = tp, what = 5, n = norm3(V3{ox + d.x * tp, 0, oz + d.z * tp});
    }
    const V3 L = norm3(V3{0.4f, 0.8f, 0.3f});
    float lit = 0.35f + 0.9f * fmaxf(dot3(n, L), 0.0f);
    V3 p = o + d * tn;
    if (what == 0) {
        float h = fmaxf(d.y, 0.0f);
        col = V3{1.6f, 2.2f, 3.4f} * (1.0f - 0.5f * h) + V3{2.0f, 1.5f, 1.0f} * (6.0f * powf(fmaxf(dot3(d, L), 0.0f), 32.0f));
    } else if (what == 1) {
        int ix = (int)floorf(p.x), iz = (int)floorf(p.z);
        float g = ((ix + iz) & 1) ? 0.30f : 0.22f;
        g *= 0.8f + 0.4f * hf((int)floorf(p.x * 8.0f), (int)floorf(p.z * 8.0f), 31);
        if (fabsf(p.x - roundf(p.x)) < 0.03f || fabsf(p.z - roundf(p.z)) < 0.03f) g = 0.9f;  // (the joints, light)
        col = V3{g, g * 0.95f, g * 0.85f} * lit;
    } else if (what == 2) {
        float ang = atan2f(p.z, p.x) * 40.0f;
        int wx = (int)floorf(ang / 1.5f), wy = (int)floorf(p.y / 1.8f);
        float fx = ang / 1.5f - wx, fy = p.y / 1.8f - wy;
        bool win = fx > 0.25f && fx < 0.75f && fy > 0.3f && fy < 0.8f;
        float on = hf(wx, wy, 32) < 0.35f ? 3.0f + 4.0f * hf(wx, wy, 33) : 0.08f;
        col = win ? V3{on, on * 0.85f, on * 0.6f} : V3{0.35f, 0.33f, 0.3f} * (0.8f + 0.4f * hf((int)floorf(ang / 9.0f), 4, 34));
    } else if (what == 3) {
        float panel = fabsf(fmodf(p.z + 10.25f, 0.7f) - 0.35f) > 0.33f || fabsf(p.y - 0.6f) < 0.012f ? 0.25f : 1.0f;
        col = V3{0.9f, 0.12f, 0.08f} * (lit * panel);
    } else if (what == 4) {
        bool glass = p.y > 1.07f && p.y < 1.4f && fabsf(n.y) < 0.5f;
        col = glass ? V3{0.05f, 0.07f, 0.1f} + V3{1.0f, 1.0f, 1.0f} * (0.3f * powf(fmaxf(dot3(n, L), 0.0f), 4.0f))
                    : V3{0.8f, 0.1f, 0.07f} * lit;
    } else {
        bool band = fmodf(p.y, 0.5f) < 0.25f;
        col = (band ? V3{1.1f, 1.1f, 1.05f} : V3{0.06f, 0.06f, 0.06f}) * lit;
    }
    s.rgb[0] = col.x, s.rgb[1] = col.y, s.rgb[2] = col.z;
    // the depth (reversed-Z, the dispatch's near 0.1 and an infinite far plane) and the motion: the point (the sky's
    // direction: a point at infinity) seen from the frame before's camera
    OrbitCam kp = orbit_cam(t - 1.0f);
    V3 rel = what == 0 ? d : p - kp.c;
    float z = dot3(rel, kp.f);
    s.mv[0] = (dot3(rel, kp.r) / (z * kp.tx) + 1.0f) * 0.5f * OW - x, s.mv[1] = (1.0f - dot3(rel, kp.u) / (z * kp.ty)) * 0.5f * OH - y;
    s.depth = what == 0 ? 0.0f : 0.1f / dot3(p - k.c, k.f);
    return s;
}
// grass: blades (thin slanted segments, nearer) every few pixels in rows, over a sunlit cracked ground; the camera pans
// by vel output pixels a frame, every depth alike (a turn of the camera)
static Sample grass(float x, float y, float t) {
    Sample s;
    float sx = x + pan_pos(t), sy = y;
    s.mv[0] = pan_vel(t), s.mv[1] = 0;
    const float CW = 5.0f / g_dense, RHt = 70.0f;
    int cx0 = (int)floorf(sx / CW), ry0 = (int)floorf(sy / RHt);
    int reach = (int)ceilf(20.0f / CW);
    for (int ry = ry0; ry <= ry0 + 1; ry++)
        for (int cx = cx0 - reach; cx <= cx0 + reach; cx++) {
            if (hf(cx, ry, 0) < 0.35f) continue;
            float bx = (cx + hf(cx, ry, 1)) * CW, by = ry * RHt + 20.0f * hf(cx, ry, 2);  // (the base)
            float h = 25.0f + 45.0f * hf(cx, ry, 3), lean = (hf(cx, ry, 4) - 0.5f) * 0.9f;
            float w = (0.6f + 0.9f * hf(cx, ry, 5)) / sqrtf(g_dense);
            float u = (by - sy) / h;  // (0 at the base, 1 at the tip)
            if (u < 0 || u > 1) continue;
            float px = bx + lean * h * u * u;
            if (g_wind > 0.0f) px += g_wind * sinf(0.33f * t + 6.2832f * hf(cx, ry, 17)) * u * u;
            float hw = 0.5f * w * (1.0f - 0.7f * u);
            if (fabsf(sx - px) < hw) {
                float v = 0.35f + 0.9f * hf(cx, ry, 6) * (0.4f + u);
                if (g_sky) v *= 0.15f;  // (sky=1: dark blades against it)
                s.rgb[0] = 1.1f * v, s.rgb[1] = 0.9f * v, s.rgb[2] = 0.45f * v;
                s.depth = 0.4f + 0.1f * hf(cx, ry, 7);
                return s;
            }
        }
    if (g_sky) {  // sky=1: a bright HDR sky behind the blades, 6 - 25 (foliage against the sky, a neon wall)
        float k = 6.0f + 19.0f * (0.5f + 0.5f * sinf(sx * 0.004f + sy * 0.003f));
        s.rgb[0] = 0.8f * k, s.rgb[1] = 0.9f * k, s.rgb[2] = k;
        s.depth = 0.0f;
        return s;
    }
    // the ground: sunlit, cracks (a dark polygonal network) and grains
    float g = 1.4f + 0.25f * sinf(sx * 0.031f) * sinf(sy * 0.047f);
    float cxf = sx / 37.0f, cyf = sy / 29.0f;
    int ix = (int)floorf(cxf), iy = (int)floorf(cyf);
    float fx = cxf - ix - 0.5f + 0.3f * (hf(ix, iy, 8) - 0.5f), fy = cyf - iy - 0.5f + 0.3f * (hf(ix, iy, 9) - 0.5f);
    float edge = 0.5f - fmaxf(fabsf(fx), fabsf(fy));
    if (edge < 0.025f) g *= 0.35f;
    g *= 0.85f + 0.3f * hf((int)floorf(sx * 0.7f), (int)floorf(sy * 0.7f), 10);
    s.rgb[0] = g, s.rgb[1] = 0.8f * g, s.rgb[2] = 0.55f * g;
    s.depth = 0.2f;
    return s;
}
// light=1: a shadow - a disc of radius 160 with a 3-pixel edge, 70 % darker - sweeping across the screen by (5, 2.5)
// output pixels a frame, with no motion vectors of its own (the surfaces' stay): a change only the clip and the reaction
// catch, as a game's moving shadows, flashlights and animated lights
static float lightAt(float x, float y, float t) {
    float cx = fmodf(200.0f + 5.0f * t, (float)OW), cy = fmodf(150.0f + 2.5f * t, (float)OH);
    float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
    float in = fminf(fmaxf((160.0f - d) / 3.0f + 0.5f, 0.0f), 1.0f);
    return 1.0f - 0.7f * in;
}
static Sample sceneLit(float x, float y, float t);
static Sample scene(float x, float y, float t) {
    Sample s = sceneLit(x, y, t);
    if (g_spec) {  // spec=1: reflections - bright spots (15 - 50, 1.5 - 4 pixels, soft-edged) sliding at half the
                   // pan's speed across the surface, with the surface's motion vectors only (a reflection's parallax)
        float sx = x + 0.5f * pan_pos(t), sy = y;
        const float C = 61.0f;
        int cx0 = (int)floorf(sx / C), cy0 = (int)floorf(sy / C);
        float add = 0.0f;
        for (int cy = cy0 - 1; cy <= cy0 + 1; cy++)
            for (int cx = cx0 - 1; cx <= cx0 + 1; cx++) {
                if (hf(cx, cy, 20) > 0.6f) continue;
                float px = (cx + hf(cx, cy, 21)) * C, py = (cy + hf(cx, cy, 22)) * C, r = 1.5f + 2.5f * hf(cx, cy, 23);
                float d = sqrtf((sx - px) * (sx - px) + (sy - py) * (sy - py));
                add += (15.0f + 35.0f * hf(cx, cy, 24)) * fminf(fmaxf((r - d) / 1.0f + 0.5f, 0.0f), 1.0f);
            }
        for (int c = 0; c < 3; c++) s.rgb[c] += add;
    }
    if (g_light) {
        float l = lightAt(x, y, t);
        for (int c = 0; c < 3; c++) s.rgb[c] *= l;
    }
    return s;
}
// glints: a dark ground with small, very bright HDR sparks - discs of 0.25 - 0.9 pixels at 6 - 40, a few short
// streaks - panning by vel as the grass (a city's distant lights, sun on wet stones, specular sparkles): what a blend
// that overshoots shows as a flash
static Sample glints(float x, float y, float t) {
    Sample s;
    float sx = x + pan_pos(t), sy = y;
    s.mv[0] = pan_vel(t), s.mv[1] = 0;
    s.depth = 0.2f;
    float g = 0.08f + 0.06f * hf((int)floorf(sx * 0.5f), (int)floorf(sy * 0.5f), 11) + 0.04f * sinf(sx * 0.02f) * sinf(sy * 0.03f);
    const float CX = 23.0f, CY = 19.0f;
    int cx0 = (int)floorf(sx / CX), cy0 = (int)floorf(sy / CY);
    float v = 0.0f;
    for (int cy = cy0 - 1; cy <= cy0 + 1; cy++)
        for (int cx = cx0 - 1; cx <= cx0 + 1; cx++) {
            float p = hf(cx, cy, 12);
            if (p > 0.45f) continue;
            float px = (cx + hf(cx, cy, 13)) * CX, py = (cy + hf(cx, cy, 14)) * CY;
            float in = 6.0f + 34.0f * hf(cx, cy, 15);
            if (p < 0.08f) {  // (a streak: 1 x 7 pixels, slanted)
                float u = (sx - px) * 0.94f + (sy - py) * 0.34f, w = -(sx - px) * 0.34f + (sy - py) * 0.94f;
                if (fabsf(u) < 3.5f && fabsf(w) < 0.5f) v = fmaxf(v, in * 0.5f);
            } else {
                float r = 0.25f + 0.65f * hf(cx, cy, 16);
                if ((sx - px) * (sx - px) + (sy - py) * (sy - py) < r * r) v = fmaxf(v, in);
            }
        }
    float c = g + v;
    s.rgb[0] = c, s.rgb[1] = 0.95f * c, s.rgb[2] = 0.85f * c;
    return s;
}
// wires: power cables - 6 gently curving lines 0.3 - 1.55 output pixels thick, dark - and below, a chain-link fence (2
// diagonal families of bars 0.7 pixels wide, 11 apart, nearer) over a ground, against a bright HDR sky; the camera pans by
// vel output pixels a frame, every depth alike (a turn)
static Sample wires(float x, float y, float t) {
    Sample s;
    float sx = x + pan_pos(t), sy = y;
    s.mv[0] = pan_vel(t), s.mv[1] = 0;
    if (sy > OH * 0.55f) {
        float u = fmodf(sx + sy + 100000.0f, 11.0f), v = fmodf(sx - sy + 100000.0f, 11.0f);
        if (u < 0.7f * 1.41421f || v < 0.7f * 1.41421f) {  // (0.7 wide across the diagonal)
            s.rgb[0] = 0.55f, s.rgb[1] = 0.55f, s.rgb[2] = 0.6f;
            s.depth = 0.5f;
            return s;
        }
        float g = 0.25f + 0.08f * sinf(sx * 0.05f) * sinf(sy * 0.07f);
        s.rgb[0] = g, s.rgb[1] = 0.85f * g, s.rgb[2] = 0.6f * g;
        s.depth = 0.2f;
        return s;
    }
    for (int i = 0; i < 6; i++) {
        float yc = 60.0f + i * 55.0f + 25.0f * sinf(sx * 0.004f + i * 1.7f), sl = 25.0f * 0.004f * cosf(sx * 0.004f + i * 1.7f);
        float th = 0.3f + 0.25f * i, d = fabsf(sy - yc) / sqrtf(1.0f + sl * sl);
        if (d < 0.5f * th) {
            s.rgb[0] = s.rgb[1] = s.rgb[2] = 0.03f;
            s.depth = 0.3f;
            return s;
        }
    }
    float k = 3.0f + 2.0f * (1.0f - sy / OH);
    s.rgb[0] = 0.75f * k, s.rgb[1] = 0.85f * k, s.rgb[2] = k;
    s.depth = 0.0f;
    return s;
}
// fire: value noise (cells of 9 output pixels, bilinear between their random values) with a new seed every g_flip
// frames - each flipbook frame a different pattern - in an ellipse fading at its border, over a dim wall
static float vnoise(float x, float y, int seed) {
    float cx = x / 9.0f, cy = y / 9.0f;
    int ix = (int)floorf(cx), iy = (int)floorf(cy);
    float fx = cx - ix, fy = cy - iy;
    fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
    float a = hf(ix + seed * 131, iy, 30), b = hf(ix + 1 + seed * 131, iy, 30), c = hf(ix + seed * 131, iy + 1, 30), d = hf(ix + 1 + seed * 131, iy + 1, 30);
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
}
static Sample fire(float x, float y, float t) {
    Sample s;
    float sx = x + pan_pos(t), sy = y;
    s.mv[0] = pan_vel(t), s.mv[1] = 0;
    s.depth = 0.2f;
    float w = 0.08f + 0.04f * hf((int)floorf(sx * 0.25f), (int)floorf(sy * 0.25f), 31);  // (the wall)
    s.rgb[0] = w, s.rgb[1] = 0.9f * w, s.rgb[2] = 0.8f * w;
    float ex = (sx - pan_pos(0) - OW * 0.5f) / (OW * 0.22f), ey = (sy - OH * 0.5f) / (OH * 0.3f);
    float r = ex * ex + ey * ey;
    if (r < 1.0f) {
        int seed = (int)floorf(t / g_flip);
        float n = vnoise(sx, sy, seed) * 0.7f + vnoise(sx * 2.3f, sy * 2.3f, seed + 7) * 0.3f;
        float k = (1.0f - r) * (1.0f + 7.0f * n * n);
        s.rgb[0] += 1.0f * k, s.rgb[1] += 0.55f * k, s.rgb[2] += 0.15f * k;
    }
    return s;
}
static Sample sceneLit(float x, float y, float t) {
    if (g_fire) return fire(x, y, t);
    if (g_glints) return glints(x, y, t);
    if (g_wires) return wires(x, y, t);
    if (g_corner) return corner(x, y, t);
    if (g_orbit) return orbit(x, y, t);
    if (!g_grass) return tiles(x, y, t);
    if (g_blur <= 0.0f) return grass(x, y, t);
    // (the game's motion blur, before the upscale: the pan averaged over blur x vel output pixels)
    Sample s = grass(x, y, t), a;
    for (int c = 0; c < 3; c++) s.rgb[c] = 0;
    for (int k = 0; k < 8; k++) {
        a = grass(x + pan_vel(t) * g_blur * ((k + 0.5f) / 8 - 0.5f), y, t);
        for (int c = 0; c < 3; c++) s.rgb[c] += a.rgb[c] / 8;
    }
    return s;
}

static float perceptual(float c) {
    c = c > 0 ? c : 0;
    return sqrtf(c / (1 + c));
}

static uint16_t f2h(float f) {
    uint32_t x;
    memcpy(&x, &f, 4);
    uint32_t sign = (x >> 16) & 0x8000, e = (x >> 23) & 0xff, m = x & 0x7fffff;
    if (e == 0xff) return (uint16_t)(sign | 0x7c00 | (m ? 0x200 : 0));
    int ne = (int)e - 127 + 15;
    if (ne >= 31) return (uint16_t)(sign | 0x7c00);
    if (ne <= 0) {
        if (ne < -10) return (uint16_t)sign;
        m |= 0x800000;
        return (uint16_t)(sign | (m >> (14 - ne)));
    }
    return (uint16_t)(sign | (ne << 10) | (m >> 13));
}
static float h2f(uint16_t h) {
    uint32_t sign = (h & 0x8000) << 16, e = (h >> 10) & 0x1f, m = h & 0x3ff, x;
    if (e == 0) {
        if (!m) x = sign;
        else { e = 127 - 15 + 1; while (!(m & 0x400)) m <<= 1, e--; m &= 0x3ff; x = sign | (e << 23) | (m << 13); }
    } else if (e == 31) x = sign | 0x7f800000 | (m << 13);
    else x = sign | ((e - 15 + 127) << 23) | (m << 13);
    float f;
    memcpy(&f, &x, 4);
    return f;
}

static float halton(int i, int b) {
    float f = 1, r = 0;
    for (; i > 0; i /= b) f /= (float)b, r += f * (float)(i % b);
    return r;
}

struct Gpu {
    ID3D12Device *dev;
    ID3D12CommandQueue *q;
    ID3D12CommandAllocator *ca;
    ID3D12GraphicsCommandList *cl;
    ID3D12Fence *fence;
    UINT64 fv = 0;
    HANDLE ev;
    void wait() {
        q->Signal(fence, ++fv);
        if (fence->GetCompletedValue() < fv) fence->SetEventOnCompletion(fv, ev), WaitForSingleObject(ev, INFINITE);
    }
};

static ID3D12Resource *tex(Gpu &g, uint32_t w, uint32_t h, DXGI_FORMAT f, bool uav, D3D12_RESOURCE_STATES st) {
    D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_DEFAULT};
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, rd.Width = w, rd.Height = h, rd.DepthOrArraySize = 1, rd.MipLevels = 1;
    rd.Format = f, rd.SampleDesc.Count = 1, rd.Flags = uav ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;
    ID3D12Resource *r;
    CHECK(g.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, st, nullptr, IID_PPV_ARGS(&r)));
    return r;
}
static ID3D12Resource *buffer(Gpu &g, UINT64 size, D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES hp = {type};
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, rd.Width = size, rd.Height = 1, rd.DepthOrArraySize = 1, rd.MipLevels = 1;
    rd.SampleDesc.Count = 1, rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ID3D12Resource *r;
    CHECK(g.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                                         type == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : D3D12_RESOURCE_STATE_COPY_DEST,
                                         nullptr, IID_PPV_ARGS(&r)));
    return r;
}
static void barrier(ID3D12GraphicsCommandList *cl, ID3D12Resource *r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
    D3D12_RESOURCE_BARRIER br = {};
    br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, br.Transition.pResource = r;
    br.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, br.Transition.StateBefore = a, br.Transition.StateAfter = b;
    cl->ResourceBarrier(1, &br);
}
// an upload of rows (bpp bytes a texel) into a texture (in COPY_DEST)
static void upload(Gpu &g, ID3D12Resource *up, UINT64 &off, ID3D12Resource *dst, const void *data, uint32_t w, uint32_t h, uint32_t bpp) {
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp;
    D3D12_RESOURCE_DESC dd = dst->GetDesc();
    UINT64 total;
    g.dev->GetCopyableFootprints(&dd, 0, 1, off, &fp, nullptr, nullptr, &total);
    uint8_t *p;
    up->Map(0, nullptr, (void **)&p);
    for (uint32_t y = 0; y < h; y++) memcpy(p + fp.Offset + (UINT64)y * fp.Footprint.RowPitch, (const uint8_t *)data + (size_t)y * w * bpp, (size_t)w * bpp);
    up->Unmap(0, nullptr);
    D3D12_TEXTURE_COPY_LOCATION s = {up, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, d = {dst, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    s.PlacedFootprint = fp;
    g.cl->CopyTextureRegion(&d, 0, 0, 0, &s, nullptr);
    off = (fp.Offset + total + 511) & ~511ull;
}

static FfxApiResource res(ID3D12Resource *r, uint32_t state) {
    FfxApiResource a = {};
    a.resource = r, a.state = state;
    if (r) {
        D3D12_RESOURCE_DESC d = r->GetDesc();
        a.description.type = FFX_API_RESOURCE_TYPE_TEXTURE2D, a.description.width = (uint32_t)d.Width, a.description.height = d.Height;
        a.description.depth = 1, a.description.mipCount = 1;
    }
    return a;
}

// ---- the graphics API the upscaler runs on: D3D12 (api=dx12) or Vulkan (api=vk) ----
enum Kind { K_COLOR, K_DEPTH, K_MV, K_OUT };
static uint32_t ffx_format(Kind k, bool out8) {
    return k == K_COLOR ? FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT : k == K_DEPTH ? FFX_API_SURFACE_FORMAT_R32_FLOAT
           : k == K_MV ? FFX_API_SURFACE_FORMAT_R16G16_FLOAT : out8 ? FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM
           : g_out11 ? FFX_API_SURFACE_FORMAT_R11G11B10_FLOAT : FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT;
}

// an unsigned small float of R11G11B10 (5 exponent bits, bias 15, mbits of mantissa)
static float uf_decode(uint32_t v, int mbits) {
    uint32_t e = v >> mbits, m = v & ((1u << mbits) - 1);
    if (e == 31) return m ? NAN : INFINITY;
    if (e == 0) return ldexpf((float)m, -14 - mbits);
    return ldexpf(1.0f + (float)m / (float)(1u << mbits), (int)e - 15);
}
struct Tex {
    void *r = nullptr;
    Kind k;
    uint32_t w, h;
    bool out8 = false;
    int layout = 0;  // (Vulkan: 0 undefined, 1 its working layout)
};
struct Api {
    virtual ~Api() {}
    virtual bool init(int gpu) = 0;
    virtual const char *adapter() = 0;
    virtual ffxCreateContextDescHeader *backend() = 0;  // (the context's backend description)
    virtual void *device() = 0;
    virtual Tex texture(uint32_t w, uint32_t h, Kind k, bool out8) = 0;
    // the render's three inputs (rows of w texels: 8, 4 and 4 bytes) uploaded, submitted, waited for
    virtual void upload(Tex *const in[3], const void *const data[3], uint32_t w, uint32_t h) = 0;
    virtual void *begin() = 0;  // the dispatch's command list, its first timestamp written
    virtual void end(Tex &out, bool grab) = 0;  // the second timestamp, the output copied (grab), submitted, waited for
    virtual double gpu_ms() = 0;
    virtual const uint8_t *map(size_t *pitch) = 0;  // (the output end(grab) copied)
    virtual void unmap() = 0;
    virtual bool lost() = 0;
    double wallMs = 0.0;  // (the last end()'s submit to idle)
    FfxApiResource res(const Tex &t) {
        FfxApiResource a = {};
        a.resource = t.r;
        a.state = t.k == K_OUT ? FFX_API_RESOURCE_STATE_UNORDERED_ACCESS : FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ;
        a.description.type = FFX_API_RESOURCE_TYPE_TEXTURE2D, a.description.width = t.w, a.description.height = t.h;
        a.description.depth = 1, a.description.mipCount = 1, a.description.format = ffx_format(t.k, t.out8);
        if (t.k == K_OUT) a.description.usage = FFX_API_RESOURCE_USAGE_UAV;
        return a;
    }
};
static double qpc_ms() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return 1000.0 * t.QuadPart / f.QuadPart;
}

struct Dx12 : Api {
    Gpu g = {};
    ffxCreateBackendDX12Desc be = {};
    ID3D12Resource *up = nullptr, *rb = nullptr, *qrb = nullptr;
    ID3D12QueryHeap *qh = nullptr;
    UINT64 tsFreq = 1;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT ofp = {};
    char name[256] = "";
    const D3D12_RESOURCE_STATES SRV = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    bool first = true;
    bool init(int gpu) override {
        // the GPU with the most memory (not the integrated one), or gpu=: DXGI's adapter index
        IDXGIFactory6 *fac;
        CHECK(CreateDXGIFactory2(0, IID_PPV_ARGS(&fac)));
        IDXGIAdapter1 *best = nullptr, *a;
        SIZE_T bestMem = 0;
        for (UINT i = 0; fac->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; i++) {
            DXGI_ADAPTER_DESC1 d;
            a->GetDesc1(&d);
            if (gpu >= 0 ? (int)i == gpu : !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && d.DedicatedVideoMemory > bestMem)
                best = a, bestMem = d.DedicatedVideoMemory;
        }
        if (!best) return false;
        DXGI_ADAPTER_DESC1 ad;
        best->GetDesc1(&ad);
        snprintf(name, sizeof name, "%ls (D3D12)", ad.Description);
        // DITTO_D3D12_DEBUG=1: the D3D12 debug layer (2: with GPU-based validation - the resources' states as the
        // shaders find them)
        if (int dbg = atoi(getenv("DITTO_D3D12_DEBUG") ? getenv("DITTO_D3D12_DEBUG") : "0")) {
            ID3D12Debug *d = nullptr;
            if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&d)))) {
                d->EnableDebugLayer();
                ID3D12Debug1 *d1 = nullptr;
                if (dbg > 1 && SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&d1)))) d1->SetEnableGPUBasedValidation(TRUE), d1->Release();
                d->Release();
            }
        }
        CHECK(D3D12CreateDevice(best, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&g.dev)));
        D3D12_COMMAND_QUEUE_DESC qd = {D3D12_COMMAND_LIST_TYPE_DIRECT};
        CHECK(g.dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&g.q)));
        CHECK(g.dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g.ca)));
        CHECK(g.dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g.ca, nullptr, IID_PPV_ARGS(&g.cl)));
        CHECK(g.dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g.fence)));
        g.ev = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        g.cl->Close();
        be = {{FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12, nullptr}, g.dev};
        up = buffer(g, 192ull << 20, D3D12_HEAP_TYPE_UPLOAD);  // (a frame's inputs: 16 bytes a render texel - 133 MB at 4K native)
        D3D12_QUERY_HEAP_DESC qhd = {D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 2};
        CHECK(g.dev->CreateQueryHeap(&qhd, IID_PPV_ARGS(&qh)));
        qrb = buffer(g, 16, D3D12_HEAP_TYPE_READBACK);
        g.q->GetTimestampFrequency(&tsFreq);
        return true;
    }
    const char *adapter() override { return name; }
    ffxCreateContextDescHeader *backend() override { return &be.header; }
    void *device() override { return g.dev; }
    Tex texture(uint32_t w, uint32_t h, Kind k, bool out8) override {
        Tex t;
        t.k = k, t.w = w, t.h = h, t.out8 = out8;
        DXGI_FORMAT f = k == K_COLOR ? DXGI_FORMAT_R16G16B16A16_FLOAT : k == K_DEPTH ? DXGI_FORMAT_R32_TYPELESS
                        : k == K_MV ? DXGI_FORMAT_R16G16_FLOAT : out8 ? DXGI_FORMAT_R8G8B8A8_UNORM
                        : g_out11 ? DXGI_FORMAT_R11G11B10_FLOAT : DXGI_FORMAT_R16G16B16A16_FLOAT;
        ID3D12Resource *r = tex(g, w, h, f, k == K_OUT, k == K_OUT ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : D3D12_RESOURCE_STATE_COPY_DEST);
        t.r = r;
        if (k == K_OUT) {
            D3D12_RESOURCE_DESC od = r->GetDesc();
            UINT64 obytes;
            g.dev->GetCopyableFootprints(&od, 0, 1, 0, &ofp, nullptr, nullptr, &obytes);
            rb = buffer(g, obytes, D3D12_HEAP_TYPE_READBACK);
        }
        return t;
    }
    void upload(Tex *const in[3], const void *const data[3], uint32_t w, uint32_t h) override {
        g.ca->Reset();
        g.cl->Reset(g.ca, nullptr);
        if (!first)
            for (int i = 0; i < 3; i++) barrier(g.cl, (ID3D12Resource *)in[i]->r, SRV, D3D12_RESOURCE_STATE_COPY_DEST);
        UINT64 off = 0;
        const uint32_t bpp[3] = {8, 4, 4};
        for (int i = 0; i < 3; i++) ::upload(g, up, off, (ID3D12Resource *)in[i]->r, data[i], w, h, bpp[i]);
        for (int i = 0; i < 3; i++) barrier(g.cl, (ID3D12Resource *)in[i]->r, D3D12_RESOURCE_STATE_COPY_DEST, SRV);
        CHECK(g.cl->Close());
        ID3D12CommandList *lists[1] = {g.cl};
        g.q->ExecuteCommandLists(1, lists);
        g.wait();
        first = false;
    }
    void *begin() override {
        g.ca->Reset();
        g.cl->Reset(g.ca, nullptr);
        g.cl->EndQuery(qh, D3D12_QUERY_TYPE_TIMESTAMP, 0);
        return g.cl;
    }
    void end(Tex &out, bool grab) override {
        ID3D12Resource *o = (ID3D12Resource *)out.r;
        g.cl->EndQuery(qh, D3D12_QUERY_TYPE_TIMESTAMP, 1);
        g.cl->ResolveQueryData(qh, D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, qrb, 0);
        if (grab) {
            barrier(g.cl, o, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
            D3D12_TEXTURE_COPY_LOCATION s = {o, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, d = {rb, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            d.PlacedFootprint = ofp;
            g.cl->CopyTextureRegion(&d, 0, 0, 0, &s, nullptr);
            barrier(g.cl, o, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        }
        CHECK(g.cl->Close());
        ID3D12CommandList *lists[1] = {g.cl};
        double t0 = qpc_ms();
        g.q->ExecuteCommandLists(1, lists);
        g.wait();
        wallMs = qpc_ms() - t0;
        // (the debug layer's warnings and errors, DITTO_D3D12_DEBUG=1: printed, the first 32)
        ID3D12InfoQueue *iq = nullptr;
        static int shown;
        if (SUCCEEDED(g.dev->QueryInterface(IID_PPV_ARGS(&iq)))) {
            for (UINT64 i = 0, n = iq->GetNumStoredMessages(); i < n; i++) {
                SIZE_T len = 0;
                iq->GetMessage(i, nullptr, &len);
                std::vector<char> b(len);
                auto *msg = (D3D12_MESSAGE *)b.data();
                if (SUCCEEDED(iq->GetMessage(i, msg, &len)) && msg->Severity <= D3D12_MESSAGE_SEVERITY_WARNING && shown++ < 32)
                    printf("D3D12 debug: %.*s\n", (int)msg->DescriptionByteLength, msg->pDescription);
            }
            iq->ClearStoredMessages();
            iq->Release();
        }
    }
    double gpu_ms() override {
        UINT64 *ts;
        D3D12_RANGE rr = {0, 16};
        qrb->Map(0, &rr, (void **)&ts);
        double ms = 1000.0 * (double)(ts[1] - ts[0]) / (double)tsFreq;
        qrb->Unmap(0, nullptr);
        return ms;
    }
    const uint8_t *map(size_t *pitch) override {
        uint8_t *mp;
        rb->Map(0, nullptr, (void **)&mp);
        *pitch = ofp.Footprint.RowPitch;
        return mp;
    }
    void unmap() override { rb->Unmap(0, nullptr); }
    bool lost() override {
        if (g.dev->GetDeviceRemovedReason() == S_OK) return false;
        printf("device removed 0x%08x\n", (unsigned)g.dev->GetDeviceRemovedReason());
        return true;
    }
};

#define VKCHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { printf("%s failed %d (line %d)\n", #x, (int)r_, __LINE__); exit(1); } } while (0)
// (AMD's FSR on Vulkan - as <dll>.orig.dll, the comparison - needs device features this bare device lacks: DittoSR alone)
struct Vk : Api {
    PFN_vkGetInstanceProcAddr gipa = nullptr;
    PFN_vkGetDeviceProcAddr gdpa = nullptr;
#define VKI(n) PFN_##n n = nullptr;
    VKI(vkCreateInstance) VKI(vkEnumeratePhysicalDevices) VKI(vkGetPhysicalDeviceProperties) VKI(vkGetPhysicalDeviceQueueFamilyProperties)
    VKI(vkGetPhysicalDeviceMemoryProperties) VKI(vkCreateDevice) VKI(vkEnumerateInstanceLayerProperties)
    VKI(vkGetDeviceQueue) VKI(vkCreateCommandPool) VKI(vkAllocateCommandBuffers) VKI(vkBeginCommandBuffer) VKI(vkEndCommandBuffer)
    VKI(vkQueueSubmit) VKI(vkQueueWaitIdle) VKI(vkResetCommandPool) VKI(vkCreateImage) VKI(vkGetImageMemoryRequirements)
    VKI(vkAllocateMemory) VKI(vkBindImageMemory) VKI(vkCreateBuffer) VKI(vkGetBufferMemoryRequirements) VKI(vkBindBufferMemory)
    VKI(vkMapMemory) VKI(vkCmdPipelineBarrier) VKI(vkCmdCopyBufferToImage) VKI(vkCmdCopyImageToBuffer) VKI(vkCreateQueryPool)
    VKI(vkCmdResetQueryPool) VKI(vkCmdWriteTimestamp) VKI(vkGetQueryPoolResults)
#undef VKI
    VkInstance inst = VK_NULL_HANDLE;
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    VkQueue q = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cb = VK_NULL_HANDLE;
    VkQueryPool qp = VK_NULL_HANDLE;
    double tickMs = 0.0;
    VkPhysicalDeviceMemoryProperties mp = {};
    uint8_t *upMap = nullptr, *rbMap = nullptr;
    VkBuffer up = VK_NULL_HANDLE, rb = VK_NULL_HANDLE;
    size_t rbPitch = 0;
    ffxCreateBackendVKDesc be = {};
    char name[300] = "";

    uint32_t memtype(uint32_t bits, VkMemoryPropertyFlags want) {
        for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
            if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want) return i;
        printf("no memory type 0x%x\n", (unsigned)want), exit(1);
    }
    VkDeviceMemory alloc(VkMemoryRequirements mr, VkMemoryPropertyFlags want) {
        VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize = mr.size, ai.memoryTypeIndex = memtype(mr.memoryTypeBits, want);
        VkDeviceMemory m;
        VKCHECK(vkAllocateMemory(dev, &ai, nullptr, &m));
        return m;
    }
    uint8_t *hostBuffer(VkDeviceSize size, VkBufferUsageFlags use, VkBuffer *b) {
        VkBufferCreateInfo bc = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bc.size = size, bc.usage = use;
        VKCHECK(vkCreateBuffer(dev, &bc, nullptr, b));
        VkMemoryRequirements mr;
        vkGetBufferMemoryRequirements(dev, *b, &mr);
        VkDeviceMemory m = alloc(mr, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        VKCHECK(vkBindBufferMemory(dev, *b, m, 0));
        void *p;
        VKCHECK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, &p));
        return (uint8_t *)p;
    }
    bool init(int gpu) override {
        HMODULE lib = LoadLibraryA("vulkan-1.dll");
        if (!lib || !(gipa = (PFN_vkGetInstanceProcAddr)GetProcAddress(lib, "vkGetInstanceProcAddr"))) return printf("no vulkan-1.dll\n"), false;
#define G(n) n = (PFN_##n)gipa(inst, #n);
        G(vkCreateInstance) G(vkEnumerateInstanceLayerProperties)
        VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "DittoSR harness", app.apiVersion = VK_API_VERSION_1_1;
        VkInstanceCreateInfo ic = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ic.pApplicationInfo = &app;
        // (the validation layer where it is installed - the Vulkan SDK's)
        const char *val = "VK_LAYER_KHRONOS_validation";
        uint32_t nl = 0;
        vkEnumerateInstanceLayerProperties(&nl, nullptr);
        std::vector<VkLayerProperties> lp(nl);
        vkEnumerateInstanceLayerProperties(&nl, lp.data());
        for (auto &l : lp)
            if (!strcmp(l.layerName, val)) ic.enabledLayerCount = 1, ic.ppEnabledLayerNames = &val, printf("validation layer on\n");
        VKCHECK(vkCreateInstance(&ic, nullptr, &inst));
        G(vkEnumeratePhysicalDevices) G(vkGetPhysicalDeviceProperties) G(vkGetPhysicalDeviceQueueFamilyProperties)
        G(vkGetPhysicalDeviceMemoryProperties) G(vkCreateDevice)
#undef G
        gdpa = (PFN_vkGetDeviceProcAddr)gipa(inst, "vkGetDeviceProcAddr");
        uint32_t n = 0;
        vkEnumeratePhysicalDevices(inst, &n, nullptr);
        std::vector<VkPhysicalDevice> pd(n);
        vkEnumeratePhysicalDevices(inst, &n, pd.data());
        // (the discrete GPU, or gpu=: the physical device's index)
        VkPhysicalDeviceProperties pp = {};
        for (uint32_t i = 0; i < n; i++) {
            VkPhysicalDeviceProperties p;
            vkGetPhysicalDeviceProperties(pd[i], &p);
            if (gpu >= 0 ? (int)i == gpu : (!phys || p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) && pp.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
                phys = pd[i], pp = p;
        }
        if (!phys) return printf("no Vulkan device\n"), false;
        snprintf(name, sizeof name, "%s (Vulkan %u.%u)", pp.deviceName, VK_VERSION_MAJOR(pp.apiVersion), VK_VERSION_MINOR(pp.apiVersion));
        tickMs = pp.limits.timestampPeriod * 1e-6;
        vkGetPhysicalDeviceMemoryProperties(phys, &mp);
        uint32_t nq = 0, qf = UINT32_MAX;
        vkGetPhysicalDeviceQueueFamilyProperties(phys, &nq, nullptr);
        std::vector<VkQueueFamilyProperties> qfp(nq);
        vkGetPhysicalDeviceQueueFamilyProperties(phys, &nq, qfp.data());
        for (uint32_t i = 0; i < nq && qf == UINT32_MAX; i++)
            if ((qfp[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) == (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) qf = i;
        float prio = 1.0f;
        VkDeviceQueueCreateInfo qc = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qc.queueFamilyIndex = qf, qc.queueCount = 1, qc.pQueuePriorities = &prio;
        VkDeviceCreateInfo dc = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        dc.queueCreateInfoCount = 1, dc.pQueueCreateInfos = &qc;  // (no extension, no feature)
        VKCHECK(vkCreateDevice(phys, &dc, nullptr, &dev));
#define D(n) n = (PFN_##n)gdpa(dev, #n);
        D(vkGetDeviceQueue) D(vkCreateCommandPool) D(vkAllocateCommandBuffers) D(vkBeginCommandBuffer) D(vkEndCommandBuffer)
        D(vkQueueSubmit) D(vkQueueWaitIdle) D(vkResetCommandPool) D(vkCreateImage) D(vkGetImageMemoryRequirements)
        D(vkAllocateMemory) D(vkBindImageMemory) D(vkCreateBuffer) D(vkGetBufferMemoryRequirements) D(vkBindBufferMemory)
        D(vkMapMemory) D(vkCmdPipelineBarrier) D(vkCmdCopyBufferToImage) D(vkCmdCopyImageToBuffer) D(vkCreateQueryPool)
        D(vkCmdResetQueryPool) D(vkCmdWriteTimestamp) D(vkGetQueryPoolResults)
#undef D
        vkGetDeviceQueue(dev, qf, 0, &q);
        VkCommandPoolCreateInfo pc = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pc.queueFamilyIndex = qf;
        VKCHECK(vkCreateCommandPool(dev, &pc, nullptr, &pool));
        VkCommandBufferAllocateInfo ca = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ca.commandPool = pool, ca.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, ca.commandBufferCount = 1;
        VKCHECK(vkAllocateCommandBuffers(dev, &ca, &cb));
        VkQueryPoolCreateInfo qpc = {VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qpc.queryType = VK_QUERY_TYPE_TIMESTAMP, qpc.queryCount = 2;
        VKCHECK(vkCreateQueryPool(dev, &qpc, nullptr, &qp));
        upMap = hostBuffer(192ull << 20, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &up);
        be = {{FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK, nullptr}, dev, phys, gdpa};
        return true;
    }
    const char *adapter() override { return name; }
    ffxCreateContextDescHeader *backend() override { return &be.header; }
    void *device() override { return dev; }
    Tex texture(uint32_t w, uint32_t h, Kind k, bool out8) override {
        Tex t;
        t.k = k, t.w = w, t.h = h, t.out8 = out8;
        VkImageCreateInfo ic = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ic.imageType = VK_IMAGE_TYPE_2D, ic.extent = {w, h, 1}, ic.mipLevels = 1, ic.arrayLayers = 1, ic.samples = VK_SAMPLE_COUNT_1_BIT;
        ic.format = k == K_COLOR ? VK_FORMAT_R16G16B16A16_SFLOAT : k == K_DEPTH ? VK_FORMAT_R32_SFLOAT : k == K_MV ? VK_FORMAT_R16G16_SFLOAT
                    : out8 ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R16G16B16A16_SFLOAT;
        ic.tiling = VK_IMAGE_TILING_OPTIMAL, ic.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        ic.usage = VK_IMAGE_USAGE_SAMPLED_BIT | (k == K_OUT ? VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT : VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        VkImage im;
        VKCHECK(vkCreateImage(dev, &ic, nullptr, &im));
        VkMemoryRequirements mr;
        vkGetImageMemoryRequirements(dev, im, &mr);
        VKCHECK(vkBindImageMemory(dev, im, alloc(mr, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), 0));
        t.r = (void *)im;
        if (k == K_OUT) rbPitch = (size_t)w * (out8 ? 4 : 8), rbMap = hostBuffer(rbPitch * h, VK_BUFFER_USAGE_TRANSFER_DST_BIT, &rb);
        return t;
    }
    void layout(Tex &t, VkImageLayout from, VkImageLayout to) {
        VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        b.oldLayout = from, b.newLayout = to, b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = (VkImage)t.r, b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    }
    void record() {
        VKCHECK(vkResetCommandPool(dev, pool, 0));
        VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VKCHECK(vkBeginCommandBuffer(cb, &bi));
    }
    void submit() {
        VKCHECK(vkEndCommandBuffer(cb));
        VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
        si.commandBufferCount = 1, si.pCommandBuffers = &cb;
        VKCHECK(vkQueueSubmit(q, 1, &si, VK_NULL_HANDLE));
        VKCHECK(vkQueueWaitIdle(q));
    }
    void upload(Tex *const in[3], const void *const data[3], uint32_t w, uint32_t h) override {
        record();
        const uint32_t bpp[3] = {8, 4, 4};
        VkDeviceSize off = 0;
        for (int i = 0; i < 3; i++) {
            Tex &t = *in[i];
            memcpy(upMap + off, data[i], (size_t)w * h * bpp[i]);
            layout(t, t.layout ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkBufferImageCopy c = {};
            c.bufferOffset = off, c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, c.imageExtent = {w, h, 1};
            vkCmdCopyBufferToImage(cb, up, (VkImage)t.r, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
            layout(t, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            t.layout = 1;
            off = (off + (VkDeviceSize)w * h * bpp[i] + 255) & ~255ull;
        }
        submit();
    }
    Tex *outTex = nullptr;
    void *begin() override {
        record();
        vkCmdResetQueryPool(cb, qp, 0, 2);
        vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qp, 0);
        return (void *)cb;
    }
    void end(Tex &out, bool grab) override {
        vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, qp, 1);
        if (grab) {
            layout(out, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkBufferImageCopy c = {};
            c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, c.imageExtent = {out.w, out.h, 1};
            vkCmdCopyImageToBuffer(cb, (VkImage)out.r, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &c);
            layout(out, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
        }
        double t0 = qpc_ms();
        submit();
        wallMs = qpc_ms() - t0;
    }
    // (the output: GENERAL from the start, as the dispatch is told it is - UNORDERED_ACCESS)
    void prepare(Tex &out) {
        record();
        layout(out, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
        submit();
    }
    double gpu_ms() override {
        uint64_t ts[2] = {};
        if (vkGetQueryPoolResults(dev, qp, 0, 2, sizeof ts, ts, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT) != VK_SUCCESS) return 0.0;
        return (double)(ts[1] - ts[0]) * tickMs;
    }
    const uint8_t *map(size_t *pitch) override { return *pitch = rbPitch, rbMap; }
    void unmap() override {}
    bool lost() override { return false; }  // (a lost device fails the next submit: VKCHECK)
};

// D3D11 (api=dx11): the upscale through the DLL's NGX exports (nvngx.dll), as OptiScaler hands it a game's DLSS inputs
struct Dx11 : Api {
    ID3D11Device *dev = nullptr;
    ID3D11DeviceContext *ctx = nullptr;
    ID3D11Texture2D *staging = nullptr;
    ID3D11Query *qd = nullptr, *qa = nullptr, *qb = nullptr, *qe = nullptr;
    char name[256] = "";
    bool init(int gpu) override {
        IDXGIFactory1 *fac;
        CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&fac)));
        IDXGIAdapter1 *best = nullptr, *a;
        SIZE_T bestMem = 0;
        for (UINT i = 0; fac->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; i++) {
            DXGI_ADAPTER_DESC1 d;
            a->GetDesc1(&d);
            if (gpu >= 0 ? (int)i == gpu : !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && d.DedicatedVideoMemory > bestMem)
                best = a, bestMem = d.DedicatedVideoMemory;
        }
        if (!best) return false;
        DXGI_ADAPTER_DESC1 ad;
        best->GetDesc1(&ad);
        snprintf(name, sizeof name, "%ls (D3D11)", ad.Description);
        D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
        UINT flags = atoi(getenv("DITTO_D3D11_DEBUG") ? getenv("DITTO_D3D11_DEBUG") : "0") ? D3D11_CREATE_DEVICE_DEBUG : 0;
        CHECK(D3D11CreateDevice(best, D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, &fl, 1, D3D11_SDK_VERSION, &dev, nullptr, &ctx));
        D3D11_QUERY_DESC d = {D3D11_QUERY_TIMESTAMP_DISJOINT}, t = {D3D11_QUERY_TIMESTAMP}, e = {D3D11_QUERY_EVENT};
        CHECK(dev->CreateQuery(&d, &qd));
        CHECK(dev->CreateQuery(&t, &qa));
        CHECK(dev->CreateQuery(&t, &qb));
        CHECK(dev->CreateQuery(&e, &qe));
        return true;
    }
    const char *adapter() override { return name; }
    ffxCreateContextDescHeader *backend() override { return nullptr; }
    void *device() override { return dev; }
    Tex texture(uint32_t w, uint32_t h, Kind k, bool out8) override {
        Tex t;
        t.k = k, t.w = w, t.h = h, t.out8 = out8;
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = w, td.Height = h, td.MipLevels = 1, td.ArraySize = 1, td.SampleDesc.Count = 1, td.Usage = D3D11_USAGE_DEFAULT;
        td.Format = k == K_COLOR ? DXGI_FORMAT_R16G16B16A16_FLOAT : k == K_DEPTH ? DXGI_FORMAT_R32_TYPELESS
                    : k == K_MV ? DXGI_FORMAT_R16G16_FLOAT : out8 ? DXGI_FORMAT_R8G8B8A8_UNORM
                    : g_out11 ? DXGI_FORMAT_R11G11B10_FLOAT : DXGI_FORMAT_R16G16B16A16_FLOAT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | (k == K_OUT ? D3D11_BIND_UNORDERED_ACCESS : 0);
        ID3D11Texture2D *r;
        CHECK(dev->CreateTexture2D(&td, nullptr, &r));
        t.r = r;
        if (k == K_OUT) {
            td.Usage = D3D11_USAGE_STAGING, td.BindFlags = 0, td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            CHECK(dev->CreateTexture2D(&td, nullptr, &staging));
        }
        return t;
    }
    void wait() {
        ctx->End(qe);
        BOOL done = FALSE;
        while (ctx->GetData(qe, &done, sizeof done, 0) != S_OK || !done) {}
    }
    void upload(Tex *const in[3], const void *const data[3], uint32_t w, uint32_t h) override {
        const uint32_t bpp[3] = {8, 4, 4};
        for (int i = 0; i < 3; i++) {
            D3D11_BOX box = {0, 0, 0, w, h, 1};
            ctx->UpdateSubresource((ID3D11Texture2D *)in[i]->r, 0, &box, data[i], w * bpp[i], 0);
        }
        wait();
    }
    void *begin() override {
        ctx->Begin(qd), ctx->End(qa);
        return ctx;
    }
    void end(Tex &out, bool grab) override {
        ctx->End(qb), ctx->End(qd);
        if (grab) ctx->CopyResource(staging, (ID3D11Texture2D *)out.r);
        double t0 = qpc_ms();
        wait();
        wallMs = qpc_ms() - t0;
        // (the debug layer's warnings and errors, DITTO_D3D11_DEBUG=1: printed, the first 32)
        ID3D11InfoQueue *iq = nullptr;
        static int shown;
        if (SUCCEEDED(dev->QueryInterface(__uuidof(ID3D11InfoQueue), (void **)&iq))) {
            for (UINT64 i = 0, n = iq->GetNumStoredMessages(); i < n; i++) {
                SIZE_T len = 0;
                iq->GetMessage(i, nullptr, &len);
                std::vector<char> b(len);
                auto *msg = (D3D11_MESSAGE *)b.data();
                if (FAILED(iq->GetMessage(i, msg, &len))) continue;
                // (a query's results left unread - the first frames' timings: valid)
                bool abandoned = msg->ID == D3D11_MESSAGE_ID_QUERY_BEGIN_ABANDONING_PREVIOUS_RESULTS ||
                                 msg->ID == D3D11_MESSAGE_ID_QUERY_END_ABANDONING_PREVIOUS_RESULTS;
                if (!abandoned && msg->Severity <= D3D11_MESSAGE_SEVERITY_WARNING && shown++ < 32)
                    printf("D3D11 debug: %.*s\n", (int)msg->DescriptionByteLength, msg->pDescription);
            }
            iq->ClearStoredMessages();
            iq->Release();
        }
    }
    double gpu_ms() override {
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj = {};
        UINT64 a = 0, b = 0;
        while (ctx->GetData(qd, &dj, sizeof dj, 0) == S_FALSE) {}
        ctx->GetData(qa, &a, sizeof a, 0), ctx->GetData(qb, &b, sizeof b, 0);
        return dj.Disjoint || !dj.Frequency ? 0.0 : 1000.0 * (double)(b - a) / (double)dj.Frequency;
    }
    const uint8_t *map(size_t *pitch) override {
        D3D11_MAPPED_SUBRESOURCE m = {};
        CHECK(ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m));
        *pitch = m.RowPitch;
        return (const uint8_t *)m.pData;
    }
    void unmap() override { ctx->Unmap(staging, 0); }
    bool lost() override {
        if (dev->GetDeviceRemovedReason() == S_OK) return false;
        printf("device removed 0x%08x\n", (unsigned)dev->GetDeviceRemovedReason());
        return true;
    }
};

// The NGX parameters a game (through OptiScaler) hands DLSS: named values of the types NGX's interface has
struct NgxParams : NVSDK_NGX_Parameter {
    struct V { int type; unsigned long long u; double d; void *p; };
    std::vector<std::pair<std::string, V>> vals;
    V *at(const char *n) {
        for (auto &kv : vals)
            if (kv.first == n) return &kv.second;
        return nullptr;
    }
    const V *at(const char *n) const { return const_cast<NgxParams *>(this)->at(n); }
    void put(const char *n, V v) {
        if (V *o = at(n)) *o = v;
        else vals.push_back({n, v});
    }
    // (types: 0 an integer, 1 a float, 2 a pointer)
    void Set(const char *n, unsigned long long v) override { put(n, {0, v, (double)v, nullptr}); }
    void Set(const char *n, float v) override { put(n, {1, 0, v, nullptr}); }
    void Set(const char *n, double v) override { put(n, {1, 0, v, nullptr}); }
    void Set(const char *n, unsigned int v) override { put(n, {0, v, (double)v, nullptr}); }
    void Set(const char *n, int v) override { put(n, {0, (unsigned long long)(long long)v, (double)v, nullptr}); }
    void Set(const char *n, ID3D11Resource *v) override { put(n, {2, 0, 0, v}); }
    void Set(const char *n, ID3D12Resource *v) override { put(n, {2, 0, 0, v}); }
    void Set(const char *n, void *v) override { put(n, {2, 0, 0, v}); }
    template <class T> NVSDK_NGX_Result num(const char *n, T *o) const {
        const V *v = at(n);
        if (!v || v->type == 2 || !o) return NVSDK_NGX_Result_Fail;
        *o = v->type ? (T)v->d : (T)v->u;
        return NVSDK_NGX_Result_Success;
    }
    NVSDK_NGX_Result ptr(const char *n, void **o) const {
        const V *v = at(n);
        if (!v || v->type != 2 || !o) return NVSDK_NGX_Result_Fail;
        *o = v->p;
        return NVSDK_NGX_Result_Success;
    }
    NVSDK_NGX_Result Get(const char *n, unsigned long long *o) const override { return num(n, o); }
    NVSDK_NGX_Result Get(const char *n, float *o) const override { return num(n, o); }
    NVSDK_NGX_Result Get(const char *n, double *o) const override { return num(n, o); }
    NVSDK_NGX_Result Get(const char *n, unsigned int *o) const override { return num(n, o); }
    NVSDK_NGX_Result Get(const char *n, int *o) const override { return num(n, o); }
    NVSDK_NGX_Result Get(const char *n, ID3D11Resource **o) const override { return ptr(n, (void **)o); }
    NVSDK_NGX_Result Get(const char *n, ID3D12Resource **o) const override { return ptr(n, (void **)o); }
    NVSDK_NGX_Result Get(const char *n, void **o) const override { return ptr(n, o); }
    void Reset() override { vals.clear(); }
};
typedef NVSDK_NGX_Result (*PfnNgxInitExt)(unsigned long long, const wchar_t *, ID3D11Device *, int, const void *);
typedef NVSDK_NGX_Result (*PfnNgxCreate)(ID3D11DeviceContext *, NVSDK_NGX_Feature, NVSDK_NGX_Parameter *, NVSDK_NGX_Handle **);
typedef NVSDK_NGX_Result (*PfnNgxEvaluate)(ID3D11DeviceContext *, const NVSDK_NGX_Handle *, const NVSDK_NGX_Parameter *, void *);
typedef NVSDK_NGX_Result (*PfnNgxRelease)(NVSDK_NGX_Handle *);
typedef NVSDK_NGX_Result (*PfnNgxShutdown)();

static const char *opt(int argc, char **argv, const char *key, const char *def) {
    size_t n = strlen(key);
    for (int i = 3; i < argc; i++)
        if (!strncmp(argv[i], key, n) && argv[i][n] == '=') return argv[i] + n + 1;
    return def;
}

int main(int argc, char **argv) {
    if (argc < 3) return printf("harness.exe <dir> <png prefix> [dll=] [scene=tiles|grass] [frames=] [out=WxH] [ratio=] [vel=] [dense=] [wobble=] [blur=] [mvs=] [light=] [sharpen=] [psnr=1] [flick=0] [gpu=index]\n"), 1;
    const char *dir = argv[1], *prefix = argv[2];
    bool vk = !strcmp(opt(argc, argv, "api", "dx12"), "vk"), dx11 = !strcmp(opt(argc, argv, "api", "dx12"), "dx11");
    bool out8 = !strcmp(opt(argc, argv, "outfmt", "rgba16f"), "rgba8");
    g_out11 = !strcmp(opt(argc, argv, "outfmt", "rgba16f"), "r11g11b10");
    if (g_out11 && vk) return printf("outfmt=r11g11b10: D3D12 only\n"), 1;
    const char *dll = opt(argc, argv, "dll", vk ? "amd_fidelityfx_vk.dll" : dx11 ? "nvngx.dll" : "amd_fidelityfx_dx12.dll");
    int frames = atoi(opt(argc, argv, "frames", "64"));
    sscanf(opt(argc, argv, "out", "1440x810"), "%ux%u", &OW, &OH);
    bool measure = atoi(opt(argc, argv, "psnr", "1")) != 0;
    bool flick = atoi(opt(argc, argv, "flick", "0")) != 0;
    bool sharpen = atoi(opt(argc, argv, "sharpen", "0")) != 0;
    g_grass = !strcmp(opt(argc, argv, "scene", "tiles"), "grass");
    g_glints = !strcmp(opt(argc, argv, "scene", "tiles"), "glints");
    g_corner = !strcmp(opt(argc, argv, "scene", "tiles"), "corner");
    g_wires = !strcmp(opt(argc, argv, "scene", "tiles"), "wires");
    g_fire = !strcmp(opt(argc, argv, "scene", "tiles"), "fire");
    g_orbit = !strcmp(opt(argc, argv, "scene", "tiles"), "orbit");
    g_flip = atoi(opt(argc, argv, "flip", "3"));
    if (g_flip < 1) g_flip = 1;
    bool ghost = atoi(opt(argc, argv, "ghost", "0")) != 0;
    g_vel = (float)atof(opt(argc, argv, "vel", "3"));
    g_wobble = atoi(opt(argc, argv, "wobble", "0"));
    g_stop = atoi(opt(argc, argv, "stop", "0"));
    g_dense = (float)atof(opt(argc, argv, "dense", "1"));
    g_blur = (float)atof(opt(argc, argv, "blur", "0"));
    g_mvs = (float)atof(opt(argc, argv, "mvs", "1"));
    g_radiance = (float)atof(opt(argc, argv, "radiance", "1"));
    g_light = atoi(opt(argc, argv, "light", "0"));
    g_sky = atoi(opt(argc, argv, "sky", "0"));
    g_spec = atoi(opt(argc, argv, "spec", "0"));
    g_wind = (float)atof(opt(argc, argv, "wind", "0"));
    g_dolly = (float)atof(opt(argc, argv, "dolly", "0"));
    int fgMode = atoi(opt(argc, argv, "fg", "0")), fgN = atoi(opt(argc, argv, "fgn", "8"));
    float ratio = (float)atof(opt(argc, argv, "ratio", "1.5"));
    RW = (uint32_t)(OW / ratio), RH = (uint32_t)(OH / ratio);
    float r = (float)OW / RW;
    // maxres=1: the colour, depth and motion textures at the output size, the render in their top-left RW x RH - as a game
    // with dynamic resolution or an upscale ratio override renders; the rest magenta (a read outside shows). switch=N:R:
    // the ratio R from frame N on (with maxres), the textures as they were - a game's resolution change mid-play
    int swFrame = -1;
    float swRatio = 0;
    if (const char *sw = opt(argc, argv, "switch", nullptr)) sscanf(sw, "%d:%f", &swFrame, &swRatio);
    bool maxres = atoi(opt(argc, argv, "maxres", swFrame >= 0 ? "1" : "0")) != 0;
    const uint32_t TW = maxres ? OW : RW, TH = maxres ? OH : RH;
    // (a pan by a whole number of pixels every lag frames: frame t = frame t - lag shifted, for a perfect upscaler - lag 1
    // for an integer speed, 2 for x.5 (the history then resampled half a pixel off: the worst case), 4 for x.25)
    int lag = 0;
    for (int k : {1, 2, 4})
        if (!lag && (k == 1 || !g_wobble) && fabsf(g_vel * k - roundf(g_vel * k)) < 1e-4f) lag = k;
    bool shimmer = (g_grass || g_glints || g_wires) && lag > 0 && !g_light && !g_spec && g_wind <= 0.0f && !fgMode;  // (the light breaks the pan's shift: no shimmer then)

    Api *api = vk ? (Api *)new Vk() : dx11 ? (Api *)new Dx11() : (Api *)new Dx12();
    if (!api->init(atoi(opt(argc, argv, "gpu", "-1")))) return printf("no GPU\n"), 1;
    printf("adapter: %s; %s, %s scene, %ux%u -> %ux%u%s\n", api->adapter(), dll, g_glints ? "glints" : g_corner ? "corner" : g_orbit ? "orbit" : g_grass ? "grass" : "tiles", RW, RH,
           OW, OH, out8 ? ", RGBA8 output" : "");

    char p[MAX_PATH];
    SetDllDirectoryA(dir);  // (AMD's loader, as <dll>.orig.dll, loads its upscaler DLL by name: the folder, as a game's)
    snprintf(p, sizeof p, "%s\\%s", dir, dll);
    HMODULE m = LoadLibraryA(p);
    if (!m) return printf("cannot load %s (%lu)\n", p, GetLastError()), 1;
    ffxContext ctx = nullptr;
    int32_t phases = 0;
    // (D3D11: the NGX exports - DLSS's create flags as the FSR ones below: HDR, reversed-Z, render-size vectors)
    NgxParams np;
    NVSDK_NGX_Handle *nh = nullptr;
    auto ngxEval = (PfnNgxEvaluate)GetProcAddress(m, "NVSDK_NGX_D3D11_EvaluateFeature");
    if (dx11) {
        auto ngxInit = (PfnNgxInitExt)GetProcAddress(m, "NVSDK_NGX_D3D11_Init_Ext");
        auto ngxCreate = (PfnNgxCreate)GetProcAddress(m, "NVSDK_NGX_D3D11_CreateFeature");
        if (!ngxInit || !ngxCreate || !ngxEval) return printf("NGX D3D11 exports missing\n"), 1;
        if (ngxInit(0x2448, L".", (ID3D11Device *)api->device(), 0x15, nullptr) != NVSDK_NGX_Result_Success) return printf("NGX init failed\n"), 1;
        unsigned flags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_DepthInverted | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes;
        if (atoi(opt(argc, argv, "autoexp", "0"))) flags |= NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
        np.Set(NGX_DLSS_Feature_Create_Flags, flags);
        np.Set(NGX_Width, RW), np.Set(NGX_Height, RH), np.Set(NGX_OutWidth, OW), np.Set(NGX_OutHeight, OH);
        NVSDK_NGX_Result nr = ngxCreate(((Dx11 *)api)->ctx, NVSDK_NGX_Feature_SuperSampling, &np, &nh);
        if (nr != NVSDK_NGX_Result_Success) return printf("NGX CreateFeature failed 0x%x\n", (unsigned)nr), 1;
        phases = (int32_t)(8.0f * r * r);
        printf("NGX feature %u (D3D11)\n", nh->Id);
    }
    auto create = (PfnFfxCreateContext)GetProcAddress(m, "ffxCreateContext");
    auto destroy = (PfnFfxDestroyContext)GetProcAddress(m, "ffxDestroyContext");
    auto dispatch = (PfnFfxDispatch)GetProcAddress(m, "ffxDispatch");
    auto query = (PfnFfxQuery)GetProcAddress(m, "ffxQuery");
    if (!create || !destroy || !dispatch || !query) return printf("FidelityFX API exports missing\n"), 1;
    if (!dx11) {
    ffxCreateContextDescUpscale cd = {};
    cd.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, cd.header.pNext = api->backend();
    cd.flags = FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE | FFX_UPSCALE_ENABLE_DEPTH_INVERTED | FFX_UPSCALE_ENABLE_DEPTH_INFINITE;
    if (atoi(opt(argc, argv, "autoexp", "0"))) cd.flags |= FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;  // (no exposure given: the upscaler's own)
    cd.maxRenderSize = {RW, RH}, cd.maxUpscaleSize = {OW, OH};
    if (create(&ctx, &cd.header, nullptr) != FFX_API_RETURN_OK) return printf("ffxCreateContext failed\n"), 1;
    // velocity=, reactive=: FSR 3.1's velocity factor and reactiveness scale configured, as OptiScaler's sliders and
    // presets do (DittoSR: the frame weight)
    for (int k = 0; k < 2; k++)
        if (const char *v = opt(argc, argv, k ? "reactive" : "velocity", nullptr)) {
            auto configure = (PfnFfxConfigure)GetProcAddress(m, "ffxConfigure");
            float vf = (float)atof(v);
            ffxConfigureDescUpscaleKeyValue kv = {};
            kv.header.type = FFX_API_CONFIGURE_DESC_TYPE_UPSCALE_KEYVALUE;
            kv.key = k ? FFX_API_CONFIGURE_UPSCALE_KEY_FREACTIVENESSSCALE : FFX_API_CONFIGURE_UPSCALE_KEY_FVELOCITYFACTOR, kv.ptr = &vf;
            printf("ffxConfigure %s %g: %u\n", k ? "reactiveness scale" : "velocity factor", vf, (unsigned)configure(&ctx, &kv.header));
        }
    ffxQueryDescUpscaleGetJitterPhaseCount pq = {{FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTERPHASECOUNT}, RW, OW, &phases};
    query(&ctx, &pq.header);
    // (the upscaler's providers, as a game lists them before choosing one)
    uint64_t nv = 8, ids[8];
    const char *names[8];
    ffxQueryDescGetVersions gv = {{FFX_API_QUERY_DESC_TYPE_GET_VERSIONS}, FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, api->device(), &nv, ids, names};
    if (query(nullptr, &gv.header) == FFX_API_RETURN_OK) {
        printf("providers:");
        for (uint64_t i = 0; i < nv && i < 8; i++) printf(" %s (0x%llx)", names[i] ? names[i] : "?", (unsigned long long)ids[i]);
        printf("\n");
    }
    ffxQueryGetProviderVersion pv = {{FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION}};
    if (query(&ctx, &pv.header) == FFX_API_RETURN_OK && pv.versionName) printf("provider: %s\n", pv.versionName);
    }

    Tex color = api->texture(TW, TH, K_COLOR, false), depth = api->texture(TW, TH, K_DEPTH, false), mv = api->texture(TW, TH, K_MV, false);
    Tex out = api->texture(OW, OH, K_OUT, out8);
    // fg=1 (D3D12): a frame generation context of the DLL's, and its in-between image - what is measured, against the
    // scene half a frame back; fg=2: the frame itself measured the same way (as if each were shown twice - the baseline)
    ffxContext fgc = nullptr;
    Tex fgOut = {};
    if (fgMode == 1) {
        if (vk) return printf("fg=1: D3D12 only\n"), 1;
        ffxCreateContextDescFrameGeneration fd = {};
        fd.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION, fd.header.pNext = api->backend();
        fd.flags = FFX_FRAMEGENERATION_ENABLE_DEPTH_INVERTED | FFX_FRAMEGENERATION_ENABLE_DEPTH_INFINITE | FFX_FRAMEGENERATION_ENABLE_HIGH_DYNAMIC_RANGE;
        fd.displaySize = {OW, OH}, fd.maxRenderSize = {RW, RH}, fd.backBufferFormat = FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT;
        if (create(&fgc, &fd.header, nullptr) != FFX_API_RETURN_OK) return printf("ffxCreateContext (frame generation) failed\n"), 1;
        fgOut = api->texture(OW, OH, K_OUT, false);
    }
    if (vk) ((Vk *)api)->prepare(out);
    std::vector<double> gpuMs;

    std::vector<uint16_t> cbuf(TW * TH * 4), mbuf(TW * TH * 2, 0);
    std::vector<float> dbuf(TW * TH, 0.0f), cur(OW * OH * 3);
    for (size_t i = 0; i < (size_t)TW * TH; i++)  // (outside the render: magenta, bright)
        cbuf[i * 4] = f2h(20.0f), cbuf[i * 4 + 1] = f2h(0.0f), cbuf[i * 4 + 2] = f2h(20.0f), cbuf[i * 4 + 3] = f2h(1.0f);
    std::vector<std::vector<float>> ring(lag > 0 ? lag : 1, std::vector<float>(OW * OH * 3));
    double psnrSum = 0, shimSum = 0, upMs = 0, flickSum = 0, sparkSum = 0, sparkPx = 0;
    int sparkN = 0;
    double sparkMax = 0;  // (the worst pixel: its excess over the reference's 3x3 brightest, x that brightest)
    int psnrN = 0, shimN = 0, flickN = 0;
    double ghostSum = 0;
    size_t ghostPx = 0;
    const int GHOST_N = 8, GHOST_BACK = 8;
    const uint32_t FLICK_W = OW < 640 ? OW : 640, FLICK_H = OH < 360 ? OH : 360;
    const int FLICK_N = 9;
    std::vector<float> fo(FLICK_W * FLICK_H * 3), fop(fo.size()), fg(fo.size()), fgp(fo.size()), lo(fo.size()), lg(fo.size());
    std::vector<float> curLin(OW * OH * 3), lastLin(fgMode == 3 ? OW * OH * 3 : 0);
    double edgeSum = 0;
    int edgeN = 0;
    // (psnr=0, the GPU time alone: the first 16 frames rendered once and replayed - the CPU's render between upscales
    // left the GPU idle long enough to drop its clocks, and the time measured was its power saving)
    const int kCached = 16;
    std::vector<std::vector<uint16_t>> cc(measure ? 0 : kCached), mc(measure ? 0 : kCached);
    std::vector<std::vector<float>> dc(measure ? 0 : kCached);
    for (int t = 0; t < frames; t++) {
        if (t == swFrame && swRatio > 0) {  // (the new ratio: a new render size inside the same textures, a new jitter cycle)
            RW = (uint32_t)(OW / swRatio), RH = (uint32_t)(OH / swRatio), r = (float)OW / RW;
            ffxQueryDescUpscaleGetJitterPhaseCount pq2 = {{FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTERPHASECOUNT}, RW, OW, &phases};
            if (dx11) phases = (int32_t)(8.0f * r * r);
            else query(&ctx, &pq2.header);
            printf("frame %d: render %ux%u\n", t, RW, RH);
        }
        int k = t % phases + 1;
        float jx = halton(k, 2) - 0.5f, jy = halton(k, 3) - 0.5f;
        bool replay = !measure && t >= kCached;
        if (replay) cbuf = cc[t % kCached], dbuf = dc[t % kCached], mbuf = mc[t % kCached];
        // the render: each pixel's one sample where the jitter put it (p + 0.5 - jitter), in output pixels
        for (uint32_t y = 0; y < RH && !replay; y++)
            for (uint32_t x = 0; x < RW; x++) {
                Sample s = scene((x + 0.5f - jx) * r, (y + 0.5f - jy) * r, t);
                size_t i = (size_t)y * TW + x;
                for (int c = 0; c < 3; c++) cbuf[i * 4 + c] = f2h(s.rgb[c] * g_radiance);
                cbuf[i * 4 + 3] = f2h(1.0f);
                dbuf[i] = s.depth;
                // (the previous position = this one + mv x scale, here in uv with scale = render size)
                mbuf[i * 2] = f2h(g_mvs * s.mv[0] / OW), mbuf[i * 2 + 1] = f2h(g_mvs * s.mv[1] / OH);
            }
        if (!measure && t < kCached) cc[t] = cbuf, dc[t] = dbuf, mc[t] = mbuf;
        {
            Tex *in[3] = {&color, &depth, &mv};
            const void *data[3] = {cbuf.data(), dbuf.data(), mbuf.data()};
            api->upload(in, data, TW, TH);
        }
        // the upscale alone in its own command list (its wall-clock time)
        if (dx11) {  // (the evaluation's parameters, as DLSS takes them: the vectors x their scale in render pixels)
            ID3D11DeviceContext *c11 = (ID3D11DeviceContext *)api->begin();
            np.Set(NGX_Color, (ID3D11Resource *)color.r), np.Set(NGX_Depth, (ID3D11Resource *)depth.r);
            np.Set(NGX_MotionVectors, (ID3D11Resource *)mv.r), np.Set(NGX_Output, (ID3D11Resource *)out.r);
            np.Set(NGX_Jitter_Offset_X, jx), np.Set(NGX_Jitter_Offset_Y, jy);
            np.Set(NGX_MV_Scale_X, (float)RW), np.Set(NGX_MV_Scale_Y, (float)RH);
            np.Set(NGX_DLSS_Render_Subrect_Width, RW), np.Set(NGX_DLSS_Render_Subrect_Height, RH);
            np.Set(NGX_Sharpness, sharpen ? 0.5f : 0.0f), np.Set(NGX_DLSS_Pre_Exposure, 1.0f), np.Set(NGX_Reset, t == 0 ? 1 : 0);
            NVSDK_NGX_Result nr = ngxEval(c11, nh, &np, nullptr);
            if (nr != NVSDK_NGX_Result_Success) return printf("NGX EvaluateFeature failed 0x%x at frame %d\n", (unsigned)nr, t), 1;
        } else {
            ffxDispatchDescUpscale dd = {};
            dd.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
            dd.commandList = api->begin();
            dd.color = api->res(color), dd.depth = api->res(depth), dd.motionVectors = api->res(mv), dd.output = api->res(out);
            dd.jitterOffset = {jx, jy};
            dd.motionVectorScale = {(float)RW, (float)RH};
            dd.renderSize = {RW, RH}, dd.upscaleSize = {OW, OH};
            dd.enableSharpening = sharpen, dd.sharpness = sharpen ? 0.5f : 0.0f;
            dd.frameTimeDelta = 16.6f, dd.preExposure = 1.0f, dd.reset = t == 0;
            dd.cameraNear = 0.1f, dd.cameraFar = 1e6f, dd.cameraFovAngleVertical = 1.0f, dd.viewSpaceToMetersFactor = 1.0f;
            ffxReturnCode_t rc = dispatch(&ctx, &dd.header);
            if (rc != FFX_API_RETURN_OK) return printf("ffxDispatch failed %u at frame %d\n", rc, t), 1;
            if (fgMode == 1) {  // (the frame generation's prepare and dispatch: between the previous frame and this one)
                ffxDispatchDescFrameGenerationPrepare pp = {};
                pp.header.type = FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATION_PREPARE;
                pp.frameID = (uint64_t)t, pp.commandList = dd.commandList, pp.renderSize = {RW, RH};
                pp.jitterOffset = {jx, jy}, pp.motionVectorScale = {(float)RW, (float)RH}, pp.frameTimeDelta = 16.6f;
                pp.cameraNear = 0.1f, pp.cameraFar = 1e6f, pp.cameraFovAngleVertical = 1.0f, pp.viewSpaceToMetersFactor = 1.0f;
                pp.depth = api->res(depth), pp.motionVectors = api->res(mv);
                if (dispatch(&fgc, &pp.header) != FFX_API_RETURN_OK) return printf("frame generation prepare failed at frame %d\n", t), 1;
                ffxDispatchDescFrameGeneration fg = {};
                fg.header.type = FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATION;
                fg.commandList = dd.commandList, fg.presentColor = api->res(out), fg.outputs[0] = api->res(fgOut);
                fg.numGeneratedFrames = 1, fg.reset = t == 0, fg.frameID = (uint64_t)t, fg.generationRect = {0, 0, (int32_t)OW, (int32_t)OH};
                if (dispatch(&fgc, &fg.header) != FFX_API_RETURN_OK) return printf("frame generation dispatch failed at frame %d\n", t), 1;
            }
        }
        float tr = fgMode ? (float)t - 0.5f : (float)t;  // (the scene's time what is measured stands for)
        // (with stop=: also the frames 1, 2, 4, 8 ... after the pan stopped)
        int ts = t - g_stop;
        bool psnrFrame = measure && (fgMode ? t >= frames - fgN && t > 0
                                            : t == frames - 1 || t == frames / 2 || (g_stop > 0 && ts > 0 && (ts & (ts - 1)) == 0));
        bool lastFrame = measure && fgMode == 3 && t == frames - fgN - 1;  // (fg=3: the frame before the first measured)
        bool shimFrame = shimmer && t >= frames - 16 - lag;
        bool flickFrame = measure && flick && t >= frames - FLICK_N;
        bool ghostFrame = measure && ghost && t >= frames - GHOST_N && t >= GHOST_BACK;
        bool grab = psnrFrame || shimFrame || flickFrame || ghostFrame || lastFrame;
        api->end(fgMode == 1 ? fgOut : out, grab);
        if (t >= 8) upMs += api->wallMs, gpuMs.push_back(api->gpu_ms());
        if (api->lost()) return 1;
        if (!grab) continue;
        size_t pitch;
        const uint8_t *mp = api->map(&pitch);
        for (uint32_t y = 0; y < OH; y++) {
            const uint16_t *row = (const uint16_t *)(mp + (size_t)y * pitch);
            const uint8_t *row8 = mp + (size_t)y * pitch;
            for (uint32_t x = 0; x < OW; x++)
                for (int c = 0; c < 3; c++) {
                    uint32_t p11 = g_out11 ? ((const uint32_t *)row8)[x] : 0;
                    float v = (out8 ? row8[x * 4 + c] / 255.0f
                               : g_out11 ? uf_decode(c == 2 ? p11 >> 22 : (p11 >> (11 * c)) & 0x7ff, c == 2 ? 5 : 6)
                                         : h2f(row[x * 4 + c])) / g_radiance;
                    if (!(v == v) || v > 1e30f) v = -1.0f;  // (NaN or infinite: counted as black, as a tonemapper shows it)
                    cur[((size_t)y * OW + x) * 3 + c] = perceptual(v), curLin[((size_t)y * OW + x) * 3 + c] = v;
                }
        }
        api->unmap();
        if (fgMode == 3) {  // (the blend: this frame and the one before, half each)
            std::swap(curLin, lastLin);
            if (lastFrame) continue;
            for (size_t i = 0; i < curLin.size(); i++) curLin[i] = 0.5f * (curLin[i] + lastLin[i]), cur[i] = perceptual(curLin[i]);
        }
        // the shimmer: this frame against the one lag frames back, shifted by the pan (away from the borders)
        if (shimFrame && t >= frames - 16) {
            const std::vector<float> &prev = ring[t % lag];
            int sh = (int)lroundf(pan_pos(t) - pan_pos(t - lag));
            double sum = 0;
            size_t n = 0;
            for (uint32_t y = 8; y < OH - 8; y++)
                for (uint32_t x = 8; x + sh < OW - 8; x++)
                    for (int c = 0; c < 3; c++, n++) sum += fabs(cur[((size_t)y * OW + x) * 3 + c] - prev[((size_t)y * OW + x + sh) * 3 + c]);
            shimSum += sum / n, shimN++;
        }
        // the flicker, any motion: on a central crop, the output's change from the previous frame against the
        // reference's - mean |(out_t - out_t-1) - (ref_t - ref_t-1)|, 0 for a perfect upscaler at any speed
        if (flickFrame) {
            uint32_t cx0 = (OW - FLICK_W) / 2, cy0 = (OH - FLICK_H) / 2;
            for (uint32_t y = 0; y < FLICK_H; y++)
                for (uint32_t x = 0; x < FLICK_W; x++) {
                    float ref[3] = {0, 0, 0};
                    for (int sy = 0; sy < 4; sy++)
                        for (int sx = 0; sx < 4; sx++) {
                            Sample s = scene(cx0 + x + (sx + 0.5f) / 4, cy0 + y + (sy + 0.5f) / 4, tr);
                            for (int c = 0; c < 3; c++) ref[c] += s.rgb[c] / 16;
                        }
                    for (int c = 0; c < 3; c++) {
                        size_t i = ((size_t)y * FLICK_W + x) * 3 + c;
                        fo[i] = cur[((size_t)(cy0 + y) * OW + cx0 + x) * 3 + c], fg[i] = perceptual(ref[c]);
                        lo[i] = curLin[((size_t)(cy0 + y) * OW + cx0 + x) * 3 + c], lg[i] = ref[c];
                    }
                }
            if (t > frames - FLICK_N) {
                double sum = 0;
                for (size_t i = 0; i < fo.size(); i++) sum += fabs((fo[i] - fop[i]) - (fg[i] - fgp[i]));
                flickSum += sum / fo.size(), flickN++;
            }
            // the sparkle: light that is not there - in linear HDR, as the game's bloom after the upscale sees it: the
            // output's luma above the reference's brightest in its 3 x 3 (0 for a perfect upscaler; near white the
            // perceptual domain hides it - a small error there is a large linear one: a flash once bloomed)
            {
                auto Y = [&](const std::vector<float> &v, size_t i) { return 0.25f * v[i * 3] + 0.5f * v[i * 3 + 1] + 0.25f * v[i * 3 + 2]; };
                double ex = 0;
                float emax = 0;
                size_t nb = 0, np = 0;
                for (uint32_t y = 1; y + 1 < FLICK_H; y++)
                    for (uint32_t x = 1; x + 1 < FLICK_W; x++, np++) {
                        float rm = 0;
                        for (int j = -1; j <= 1; j++)
                            for (int i = -1; i <= 1; i++) rm = fmaxf(rm, Y(lg, (size_t)(y + j) * FLICK_W + x + i));
                        float e = Y(lo, (size_t)y * FLICK_W + x) - rm;
                        if (e > 0.0f) ex += e;
                        emax = fmaxf(emax, rm > 0 ? e / rm : 0);
                        if (e > 1.0f) nb++;  // (a pixel a whole unit of light too bright)
                    }
                sparkSum += ex / np, sparkPx += 100.0 * nb / np, sparkN++;
                sparkMax = fmax(sparkMax, emax);
            }
            std::swap(fo, fop), std::swap(fg, fgp);
        }
        // the ghosting: the pixels uncovered within the last GHOST_BACK frames (their centre farther now than then -
        // reversed-Z: a smaller depth), the output's error there against the scene supersampled 4x4
        if (ghostFrame) {
            for (uint32_t y = 0; y < OH; y++)
                for (uint32_t x = 0; x < OW; x++) {
                    float d0 = scene(x + 0.5f, y + 0.5f, tr).depth;
                    bool un = false;
                    for (int k = 1; k <= GHOST_BACK && !un; k++) un = scene(x + 0.5f, y + 0.5f, tr - k).depth > d0 + 1e-4f;
                    if (!un) continue;
                    float ref[3] = {0, 0, 0};
                    for (int sy = 0; sy < 4; sy++)
                        for (int sx = 0; sx < 4; sx++) {
                            Sample s = scene(x + (sx + 0.5f) / 4, y + (sy + 0.5f) / 4, tr);
                            for (int c = 0; c < 3; c++) ref[c] += s.rgb[c] / 16;
                        }
                    for (int c = 0; c < 3; c++) ghostSum += fabs(cur[((size_t)y * OW + x) * 3 + c] - perceptual(ref[c]));
                    ghostPx++;
                }
        }
        if (shimFrame) ring[t % lag] = cur;
        if (!psnrFrame) continue;
        const std::vector<float> &o = cur;
        // the comparison: the output against the scene supersampled 4x4 at output size
        std::vector<uint8_t> img(OW * OH * 3), gt(OW * OH * 3);
        std::vector<float> refP(OW * OH * 3);
        double se = 0;
        for (uint32_t y = 0; y < OH; y++)
            for (uint32_t x = 0; x < OW; x++) {
                float ref[3] = {0, 0, 0};
                for (int sy = 0; sy < 4; sy++)
                    for (int sx = 0; sx < 4; sx++) {
                        Sample s = scene(x + (sx + 0.5f) / 4, y + (sy + 0.5f) / 4, tr);
                        for (int c = 0; c < 3; c++) ref[c] += s.rgb[c] / 16;
                    }
                for (int c = 0; c < 3; c++) {
                    size_t i = ((size_t)y * OW + x) * 3 + c;
                    float e = perceptual(ref[c]);
                    refP[i] = e;
                    se += (double)(o[i] - e) * (o[i] - e);
                    img[i] = (uint8_t)(fminf(o[i], 1.0f) * 255 + 0.5f);
                    gt[i] = (uint8_t)(fminf(e, 1.0f) * 255 + 0.5f);
                }
            }
        double mse = se / (OW * OH * 3.0), psnr = 10 * log10(1.0 / (mse > 1e-12 ? mse : 1e-12));
        psnrSum += psnr, psnrN++;
        // fg=: the contours - the pixels within 6 of a jump of more than 1 pixel in the scene's motion at this frame
        double edgePsnr = 0;
        if (fgMode) {
            std::vector<float> mx(OW * OH), my(OW * OH);
            for (uint32_t y = 0; y < OH; y++)
                for (uint32_t x = 0; x < OW; x++) {
                    Sample s = scene(x + 0.5f, y + 0.5f, (float)t);
                    mx[(size_t)y * OW + x] = s.mv[0], my[(size_t)y * OW + x] = s.mv[1];
                }
            std::vector<uint8_t> jump(OW * OH, 0), row(OW * OH, 0), band(OW * OH, 0);
            for (uint32_t y = 0; y < OH; y++)
                for (uint32_t x = 0; x < OW; x++) {
                    size_t i = (size_t)y * OW + x;
                    for (size_t j : {x + 1 < OW ? i + 1 : i, y + 1 < OH ? i + OW : i}) {
                        float dx = mx[i] - mx[j], dy = my[i] - my[j];
                        if (dx * dx + dy * dy > 1.0f) jump[i] = jump[j] = 1;
                    }
                }
            const int R = 6;
            for (uint32_t y = 0; y < OH; y++)
                for (uint32_t x = 0; x < OW; x++)
                    for (int k = -R; k <= R && !row[(size_t)y * OW + x]; k++)
                        if ((int)x + k >= 0 && (int)x + k < (int)OW) row[(size_t)y * OW + x] = jump[(size_t)y * OW + x + k];
            for (uint32_t y = 0; y < OH; y++)
                for (uint32_t x = 0; x < OW; x++)
                    for (int k = -R; k <= R && !band[(size_t)y * OW + x]; k++)
                        if ((int)y + k >= 0 && (int)y + k < (int)OH) band[(size_t)y * OW + x] = row[(size_t)(y + k) * OW + x];
            double es = 0;
            size_t en = 0;
            for (size_t i = 0; i < band.size(); i++)
                if (band[i])
                    for (int c = 0; c < 3; c++, en++) {
                        double e = (double)refP[i * 3 + c] - o[i * 3 + c];
                        es += e * e;
                    }
            if (en) {
                double m2 = es / en;
                edgePsnr = 10 * log10(1.0 / (m2 > 1e-12 ? m2 : 1e-12));
                edgeSum += edgePsnr, edgeN++;
            }
        }
        if (fgMode) printf("frame %d: PSNR %.2f dB, contours %.2f dB\n", t, psnr, edgePsnr);
        else printf("frame %d: PSNR %.2f dB\n", t, psnr);
        char f[MAX_PATH];
        snprintf(f, sizeof f, "%s_f%03d.png", prefix, t);
        stbi_write_png(f, OW, OH, 3, img.data(), OW * 3);
        snprintf(f, sizeof f, "%s_gt_f%03d.png", prefix, t);
        stbi_write_png(f, OW, OH, 3, gt.data(), OW * 3);
    }
    // (the GPU time: the median of the frames after the first 8 - the pipelines and caches warm)
    std::sort(gpuMs.begin(), gpuMs.end());
    double gmed = gpuMs.empty() ? 0.0 : gpuMs[gpuMs.size() / 2];
    if (psnrN) printf("mean PSNR %.2f dB, ", psnrSum / psnrN);
    if (edgeN) printf("contours %.2f dB, ", edgeSum / edgeN);
    if (shimN) printf("shimmer %.2f, ", 1000.0 * shimSum / shimN);
    if (flickN) printf("flicker %.2f, ", 1000.0 * flickSum / flickN);
    if (ghostPx) printf("ghost %.2f, ", 1000.0 * ghostSum / (ghostPx * 3.0));
    if (sparkN) printf("sparkle %.3f (%.3f %% px, worst x%.2f), ", 1000.0 * sparkSum / sparkN, sparkPx / sparkN, sparkMax);
    printf("%.3f ms GPU an upscale (median; %.3f ms wall clock)\n", gmed, upMs / (frames - 8));
    // menu=WxH: the in-game menu as the Vulkan window draws it (its frame times those of these upscales), over a grey
    // checkerboard - <prefix>_menu.png
    if (const char *mo = opt(argc, argv, "menu", nullptr)) {
        typedef int (*SnapFn)(int, int, int, uint32_t *);
        auto snap = (SnapFn)GetProcAddress(m, "DittoSRMenuSnapshot");
        int mw = 1920, mh = 1080, sel = atoi(opt(argc, argv, "menusel", "2"));
        sscanf(mo, "%dx%d", &mw, &mh);
        std::vector<uint32_t> px((size_t)mw * mh);
        double s0 = qpc_ms();
        bool got = snap && snap(mw, mh, sel, px.data());  // (the first: the atlas built too)
        double atlasMs = qpc_ms() - s0;
        s0 = qpc_ms();
        for (int i = 0; got && i < 4; i++) snap(mw, mh, sel, px.data());
        double snapMs = (qpc_ms() - s0) / 4;
        if (!got) printf("no menu snapshot\n");
        else {
            std::vector<uint8_t> img((size_t)mw * mh * 3);
            for (int y = 0; y < mh; y++)
                for (int x = 0; x < mw; x++) {
                    uint32_t p = px[(size_t)y * mw + x];
                    float a = (p >> 24) / 255.0f, bg = ((x / 16 + y / 16) & 1) ? 0.55f : 0.45f;
                    for (int c = 0; c < 3; c++)
                        img[((size_t)y * mw + x) * 3 + c] = (uint8_t)fminf(((p >> (16 - 8 * c)) & 255) + bg * 255.0f * (1.0f - a) + 0.5f, 255.0f);
                }
            char f[MAX_PATH];
            snprintf(f, sizeof f, "%s_menu.png", prefix);
            stbi_write_png(f, mw, mh, 3, img.data(), mw * 3);
            printf("menu: %s (%.1f ms a draw; the first, with the font atlas, %.1f ms)\n", f, snapMs, atlasMs);
        }
    }
    if (dx11) {
        auto rel = (PfnNgxRelease)GetProcAddress(m, "NVSDK_NGX_D3D11_ReleaseFeature");
        auto sd = (PfnNgxShutdown)GetProcAddress(m, "NVSDK_NGX_D3D11_Shutdown");
        if (rel) rel(nh);
        if (sd) sd();
    } else {
        if (fgc) destroy(&fgc, nullptr);
        destroy(&ctx, nullptr);
    }
    return 0;
}
