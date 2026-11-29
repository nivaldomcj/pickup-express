// The native OpenGL device (src/render/gtgl.h) through src/cc's plugin loader,
// without game data: a hidden SDL window, GtEnumDevices / GtOpenDevice of
// "gtgl.dll", SetMode(640, 480), then one frame drawn through GtDevice's own
// blits (Cc.dll's Fill and BlitStretch, which call the device's Begin,
// DrawTriangle and End) and WriteScreen: two filled rectangles, a half
// transparent one over them, a textured quad from a generated 16x16 texture
// (four coloured quadrants) and a written picture. The frame is presented,
// presented again without drawing (the device keeps it, as DirectDraw does),
// and read back with ReadScreen; a few pixels are compared.
//
//   pux-gtgl-check
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "cc/gtdevice.h"
#include "cc/gtimage.h"
#include "cc/gttexture.h"
#include "render/gtgl.h"

namespace {

CcColorInt Argb(unsigned v) {
    CcColorInt c;
    c.value = v;
    return c;
}

struct Probe {
    const char* what;
    int x, y;
    int r, g, b;
};

// The ARGB8888 pixel (x, y) of img: bytes B, G, R, A.
void PixelOf(GtImage* img, int x, int y, int* r, int* g, int* b) {
    const auto* p = static_cast<const unsigned char*>(img->GetImagePtr(0)) + y * img->GetPitch(0) + x * 4;
    *b = p[0], *g = p[1], *r = p[2];
}

int CheckPixels(GtImage* img, const Probe* probes, int n) {
    int bad = 0;
    for (int i = 0; i < n; ++i) {
        const Probe& p = probes[i];
        int r, g, b;
        PixelOf(img, p.x, p.y, &r, &g, &b);
        const bool same = std::abs(r - p.r) <= 2 && std::abs(g - p.g) <= 2 && std::abs(b - p.b) <= 2;
        std::printf("    %-24s (%3d,%3d): %3d %3d %3d  want %3d %3d %3d%s\n", p.what, p.x, p.y, r, g, b, p.r, p.g, p.b,
                    same ? "" : "  MISMATCH");
        bad += !same;
    }
    return bad;
}

}  // namespace

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\nFAILED\n", SDL_GetError());
        return 1;
    }
    pux::render::gl_window_attributes();
    SDL_Window* const win = SDL_CreateWindow("pux-gtgl-check", 640, 480, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!win) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\nFAILED\n", SDL_GetError());
        return 1;
    }
    pux::render::register_gl_device(win);

    int bad = 0;
    std::printf("device through the plugin loader:\n");
    int found = 0;
    GtEnumDevices([](char* file, char* name, void* user) {
        if (!std::strcmp(file, pux::render::kGlDeviceFile) && !std::strcmp(name, pux::render::kGlDeviceName)) ++*static_cast<int*>(user);
        return true;
    }, &found);
    char file[] = "gtgl.dll";
    GtDevice* const d = GtOpenDevice(file, nullptr);
    std::printf("    GtEnumDevices found it: %d, GtOpenDevice: %s\n", found, d ? "ok" : "failed");
    if (!found || !d) {
        std::printf("FAILED\n");
        return 1;
    }
    if (!d->Init() || !d->SetMode(640, 480, false)) {
        std::printf("    SetMode(640, 480) failed\nFAILED\n");
        return 1;
    }
    std::printf("    SetMode(640, 480): ok, screen format %d\n", int(d->GetScreenFormat()));

    // A 16x16 texture through a texture group (the device's CreateTexture,
    // slot 48): yellow, cyan / magenta, white quadrants, opaque.
    GtTextureGroup* const group = new GtTextureGroup(d);
    GtTextureReference* const ref = group->CreateTexture(16, 16, GT_FMT_ARGB8888);
    GtTexture* const t = ref ? ref->GetTexture() : nullptr;
    if (!t) {
        std::printf("    CreateTexture(16, 16) failed\nFAILED\n");
        return 1;
    }
    for (int y = 0; y < 16; ++y) {
        auto* row = static_cast<unsigned*>(t->GetImagePtr(0)) + y * t->GetPitch(0) / 4;
        for (int x = 0; x < 16; ++x) {
            const unsigned q[4] = {0xffffff00u, 0xff00ffffu, 0xffff00ffu, 0xffffffffu};
            row[x] = q[(y >= 8) * 2 + (x >= 8)];
        }
    }
    t->NotifyUpdate();

    // A 32x32 green picture for WriteScreen. (The images can live on the
    // stack: nothing keeps a Ptr32 to them, only to their pixels.)
    GtImage pic_image;
    GtImage* const pic = &pic_image;
    pic->Create(32, 32, GT_FMT_ARGB8888);
    for (int y = 0; y < 32; ++y) {
        auto* row = static_cast<unsigned*>(pic->GetImagePtr(0)) + y * pic->GetPitch(0) / 4;
        for (int x = 0; x < 32; ++x) row[x] = 0xff00c000u;
    }

    d->ResetClipWindow();
    d->Clear();
    d->Fill(Argb(0xffff0000u), 20.0f, 20.0f, 100.0f, 80.0f, false);   // red
    d->Fill(Argb(0xff0000ffu), 200.0f, 50.0f, 60.0f, 60.0f, false);   // blue
    d->Fill(Argb(0x80ffffffu), 80.0f, 60.0f, 100.0f, 80.0f, GT_ALPHA_BLEND, false);  // white, half, over the red's corner
    d->BlitStretch(t, 300.0f, 200.0f, 128.0f, 128.0f, false);
    d->WriteScreen(pic, 500, 400);
    d->Present();
    d->Present();  // nothing drawn: the frame stays (RestoreFrame)

    GtImage shot_image;
    GtImage* const shot = &shot_image;
    if (d->ReadScreen(shot) != shot || shot->GetFormat() != GT_FMT_ARGB8888 || shot->GetWidth(0) != 640 || shot->GetHeight(0) != 480) {
        std::printf("    ReadScreen failed\n");
        ++bad;
    } else {
        std::printf("ReadScreen after two Presents, 640x480:\n");
        const Probe probes[] = {
            {"background", 5, 5, 0, 0, 0},
            {"red fill", 40, 40, 255, 0, 0},
            {"blue fill", 230, 80, 0, 0, 255},
            {"half white over red", 100, 80, 255, 128, 128},
            {"half white over black", 150, 120, 128, 128, 128},
            {"texture top left", 332, 232, 255, 255, 0},
            {"texture top right", 396, 232, 0, 255, 255},
            {"texture bottom left", 332, 296, 255, 0, 255},
            {"texture bottom right", 396, 296, 255, 255, 255},
            {"WriteScreen", 516, 416, 0, 192, 0},
            {"right of the picture", 540, 416, 0, 0, 0},
        };
        bad += CheckPixels(shot, probes, int(sizeof probes / sizeof probes[0]));
    }

    delete group;  // the reference, then the texture (no reference left)
    d->Release();  // Shutdown: the GL context
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(bad ? "FAILED\n" : "ok\n");
    return bad ? 1 : 0;
}
