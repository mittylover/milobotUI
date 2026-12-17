// Head-less render harness: drives the real menu code and rasterises the
// resulting ImGui draw data into a flat RGBA dump for visual comparison.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cmath>

#include "imgui.h"
#include "common.hpp"
#include "menu.hpp"
#include "menu_data.hpp"
#include "widgets.hpp"

using namespace mb;

// ---------------------------------------------------------------------------
//  Software rasteriser for ImGui draw data (triangles, one font atlas)
// ---------------------------------------------------------------------------
struct Bitmap {
    int w = 0, h = 0;
    std::vector<unsigned char> px;   // RGBA
    Bitmap(int W, int H) : w(W), h(H), px((size_t)W * H * 4, 0) {}
    inline void blend(int x, int y, float r, float g, float b, float a) {
        if (a <= 0.f) return;
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        unsigned char* d = &px[((size_t)y * w + x) * 4];
        float ia = 1.f - a;
        d[0] = (unsigned char)(r * a * 255.f + d[0] * ia + 0.5f);
        d[1] = (unsigned char)(g * a * 255.f + d[1] * ia + 0.5f);
        d[2] = (unsigned char)(b * a * 255.f + d[2] * ia + 0.5f);
        d[3] = (unsigned char)(a * 255.f + d[3] * ia + 0.5f);
    }
};

static const unsigned char* g_atlas = nullptr;
static int g_atlas_w = 0, g_atlas_h = 0;

static inline void sample(float u, float v, float* out) {
    float fx = u * g_atlas_w - 0.5f;
    float fy = v * g_atlas_h - 0.5f;
    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
    float tx = fx - x0, ty = fy - y0;
    auto at = [](int x, int y) -> const unsigned char* {
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x >= g_atlas_w) x = g_atlas_w - 1;
        if (y >= g_atlas_h) y = g_atlas_h - 1;
        return &g_atlas[((size_t)y * g_atlas_w + x) * 4];
    };
    const unsigned char* p00 = at(x0, y0);
    const unsigned char* p10 = at(x0 + 1, y0);
    const unsigned char* p01 = at(x0, y0 + 1);
    const unsigned char* p11 = at(x0 + 1, y0 + 1);
    for (int c = 0; c < 4; ++c) {
        float a = p00[c] + (p10[c] - p00[c]) * tx;
        float b = p01[c] + (p11[c] - p01[c]) * tx;
        out[c] = (a + (b - a) * ty) * (1.f / 255.f);
    }
}

static void raster_tri(Bitmap& bm, const ImDrawVert& v0, const ImDrawVert& v1, const ImDrawVert& v2,
                       const ImVec4& clip) {
    float minx = std::fmin(std::fmin(v0.pos.x, v1.pos.x), v2.pos.x);
    float maxx = std::fmax(std::fmax(v0.pos.x, v1.pos.x), v2.pos.x);
    float miny = std::fmin(std::fmin(v0.pos.y, v1.pos.y), v2.pos.y);
    float maxy = std::fmax(std::fmax(v0.pos.y, v1.pos.y), v2.pos.y);

    if (minx < clip.x) minx = clip.x;
    if (miny < clip.y) miny = clip.y;
    if (maxx > clip.z) maxx = clip.z;
    if (maxy > clip.w) maxy = clip.w;

    int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx);
    int y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
    if (x1 <= x0 || y1 <= y0) return;

    float ax = v0.pos.x, ay = v0.pos.y;
    float bx = v1.pos.x, by = v1.pos.y;
    float cx = v2.pos.x, cy = v2.pos.y;
    float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (std::fabs(area) < 1e-7f) return;
    float inv = 1.f / area;

    for (int y = y0; y < y1; ++y) {
        float py = y + 0.5f + 2e-3f;
        for (int x = x0; x < x1; ++x) {
            float px = x + 0.5f + 1e-3f;
            float w0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) * inv;
            float w1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) * inv;
            float w2 = 1.f - w0 - w1;
            if (w0 < -0.0001f || w1 < -0.0001f || w2 < -0.0001f) continue;

            float u = v0.uv.x * w0 + v1.uv.x * w1 + v2.uv.x * w2;
            float v = v0.uv.y * w0 + v1.uv.y * w1 + v2.uv.y * w2;
            float tex[4];
            sample(u, v, tex);

            auto ch = [](ImU32 c, int s) { return ((c >> s) & 0xFF) * (1.f / 255.f); };
            float r = ch(v0.col, 0) * w0 + ch(v1.col, 0) * w1 + ch(v2.col, 0) * w2;
            float g = ch(v0.col, 8) * w0 + ch(v1.col, 8) * w1 + ch(v2.col, 8) * w2;
            float bb = ch(v0.col, 16) * w0 + ch(v1.col, 16) * w1 + ch(v2.col, 16) * w2;
            float al = ch(v0.col, 24) * w0 + ch(v1.col, 24) * w1 + ch(v2.col, 24) * w2;

            bm.blend(x, y, r * tex[0], g * tex[1], bb * tex[2], al * tex[3]);
        }
    }
}

static void raster(ImDrawData* dd, Bitmap& bm) {
    if (!dd) return;
    ImVec2 off = dd->DisplayPos;
    (void)off;
    for (int n = 0; n < dd->CmdListsCount; ++n) {
        const ImDrawList* list = dd->CmdLists[n];
        for (int ci = 0; ci < list->CmdBuffer.Size; ++ci) {
            const ImDrawCmd& cmd = list->CmdBuffer[ci];
            if (cmd.UserCallback) continue;
            const ImDrawIdx* idx = list->IdxBuffer.Data + cmd.IdxOffset;
            const ImDrawVert* vtx = list->VtxBuffer.Data + cmd.VtxOffset;
            for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const ImDrawVert& a = vtx[idx[i]];
                const ImDrawVert& b = vtx[idx[i + 1]];
                const ImDrawVert& c = vtx[idx[i + 2]];
                raster_tri(bm, a, b, c, cmd.ClipRect);
            }
        }
    }
}

// ---------------------------------------------------------------------------
int main(int argc, char** argv) {
    int W = 840, H = 560;
    int style = Style_Default;
    int tab = 0, sub = 0;
    const char* out = "/tmp/opencode/render.raw";
    float click_x = -1.f, click_y = -1.f;
    float rclick_x = -1.f, rclick_y = -1.f;
    float click2_x = -1.f, click2_y = -1.f;
    float hover_x = -1.f, hover_y = -1.f;
    bool menu_closed = false;
    int frames = 150;
    float font_size = 0.f;
    float mw = 0.f, mh = 0.f;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--nested")) style = Style_Nested;
        else if (!strcmp(argv[i], "--tab") && i + 1 < argc) tab = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sub") && i + 1 < argc) sub = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "--w") && i + 1 < argc) W = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--h") && i + 1 < argc) H = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--click") && i + 2 < argc) { click_x = (float)atof(argv[++i]); click_y = (float)atof(argv[++i]); }
        else if (!strcmp(argv[i], "--hover") && i + 2 < argc) { hover_x = (float)atof(argv[++i]); hover_y = (float)atof(argv[++i]); }
        else if (!strcmp(argv[i], "--closed")) menu_closed = true;
        else if (!strcmp(argv[i], "--font") && i + 1 < argc) font_size = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--rclick") && i + 2 < argc) { rclick_x = (float)atof(argv[++i]); rclick_y = (float)atof(argv[++i]); }
        else if (!strcmp(argv[i], "--click2") && i + 2 < argc) { click2_x = (float)atof(argv[++i]); click2_y = (float)atof(argv[++i]); }
        else if (!strcmp(argv[i], "--size") && i + 2 < argc) { mw = (float)atof(argv[++i]); mh = (float)atof(argv[++i]); }
    }

    bool notify_demo = false;
    bool clean_demo = false;
    bool measure_only = false;
    bool kb_test = false;
    bool drag_wm = false, drag_kb = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--measure")) measure_only = true;
        if (!strcmp(argv[i], "--clean"))   clean_demo = true;
        if (!strcmp(argv[i], "--notify"))  notify_demo = true;
        if (!strcmp(argv[i], "--kb-test")) kb_test = true;
        if (!strcmp(argv[i], "--drag-wm")) drag_wm = true;
        if (!strcmp(argv[i], "--drag-kb")) drag_kb = true;
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2((float)W, (float)H);
    io.DeltaTime = 1.f / 60.f;

    if (font_size > 0.f) settings().font_size = font_size;
    if (mw > 0.f) { settings().menu_w = mw; settings().menu_h = mh; }
    if (!font_init()) { fprintf(stderr, "font init failed\n"); return 1; }
    unsigned char* pix = nullptr;
    int tw = 0, th = 0;
    io.Fonts->GetTexDataAsRGBA32(&pix, &tw, &th);
    mb::font_crisp();
    io.Fonts->GetTexDataAsRGBA32(&pix, &tw, &th);
    g_atlas = pix;
    g_atlas_w = tw;
    g_atlas_h = th;

    if (measure_only) {
        static const char* kProbe[] = {
            "hitscan aimbot", "multi hitbox", "switch to secondary if lethal",
            "aimbot", "mouse4", "aim mode", "on key", "hit chance", "head only",
            "players, sentries, dispensers, teleporters, stickies, pumpkins, npcs",
        };
        for (int i = 0; i < (int)(sizeof(kProbe)/sizeof(kProbe[0])); ++i)
            printf("%s\t%.2f\n", kProbe[i], text_width(kProbe[i]));
        return 0;
    }

    Settings& s = settings();
    s.style = style;
    s.menu_x = 0.f;
    s.menu_y = 0.f;      // render at the top-left so the bitmap matches 1:1
    State& st = state_mut();
    st.menu_open = !menu_closed;
    st.tab = tab;
    st.sub = sub;

    if (clean_demo) menu::set_clean_ui(true);
    menu::declare_vars();
    // Give the screenshot the same option state as the reference images.
    auto seti = [](const char* n, int v) { int id = var_find(n); if (id >= 0) var_set_int(id, v); };
    auto setb = [](const char* n, bool v) { int id = var_find(n); if (id >= 0) var_set_bool(id, v); };
    auto setf = [](const char* n, float v) { int id = var_find(n); if (id >= 0) var_set_float(id, v); };
    setb("aimbot.enabled", true);   seti("aimbot.mode", 0);  seti("aimbot.style", 0);
    setf("aimbot.fov", 1.f);        seti("aimbot.hitbox", 0); setb("aimbot.autoshoot", true);
    setb("aimbot.wait_headshot", true); setb("aimbot.wait_charge", false); setb("aimbot.wait_accuracy", false);
    seti("aimbot.hitchance", 0);    setb("triggerbot.enabled", true); setb("triggerbot.head_only", false);
    seti("triggerbot.delay", 60);   seti("aimbot.targets", 0x7F); seti("aimbot.ignore", 0x7);
    seti("aimbot.priority", 0);     setb("aimbot.multi_hitbox", true); setb("aimbot.multipoint", true);
    setf("aimbot.point_scale", 70.f); setb("aimbot.visible_only", true); setb("aimbot.auto_switch", false);
    seti("aimbot.key", VK_XBUTTON1);
    seti("triggerbot.key", VK_XBUTTON1);

    if (kb_test) {
        if (menu::clean_ui()) {
            // Clean mode intentionally exposes no feature pages, so there are
            // no feature keybinds to exercise.
            printf("keybind test: skipped (clean UI)\n");
            return 0;
        }
        // The menu is closed for the whole test: keybinds have to be resolved
        // by menu_tick(), not by the menu's draw pass.
        st.menu_open = false;
        int aim = var_find("aimbot.enabled");
        int key = var_find("aimbot.key");
        if (aim < 0 || key < 0) { fprintf(stderr, "keybind vars missing\n"); return 1; }
        var_set_int(key, VK_XBUTTON1);
        auto run = [&](int frames, bool down) {
            mb_test_set_key(VK_XBUTTON1, down);
            for (int i = 0; i < frames; ++i) mb::menu::menu_tick(1.f / 60.f);
        };
        int fails = 0;
        // toggle: press flips on, release keeps it on, press flips off
        var_set_bool(aim, false); var_mode_set(aim, TM_Toggle);
        run(1, false);
        run(1, true); run(4, true);
        bool t1 = var_bool(aim);
        run(1, false); run(4, false);
        bool t2 = var_bool(aim);
        run(1, true); run(4, true);
        bool t3 = var_bool(aim);
        // hold: on while held
        var_set_bool(aim, false); var_mode_set(aim, TM_Hold);
        run(1, false); run(1, true); run(3, true);
        bool h1 = var_bool(aim);
        run(1, false); run(3, false);
        bool h2 = var_bool(aim);
        // always on
        var_set_bool(aim, false); var_mode_set(aim, TM_AlwaysOn);
        run(1, false); run(2, false);
        bool a1 = var_bool(aim);
        // off hold: off while held, on when released
        var_set_bool(aim, false); var_mode_set(aim, TM_OffHold);
        run(1, false); run(2, false);
        bool o1 = var_bool(aim);
        run(1, true); run(3, true);
        bool o2 = var_bool(aim);
        printf("toggle press=%d release=%d second=%d\n", (int)t1, (int)t2, (int)t3);
        printf("hold held=%d released=%d\n", (int)h1, (int)h2);
        printf("always=%d\n", (int)a1);
        printf("offhold released=%d held=%d\n", (int)o1, (int)o2);
        if (!t1 || !t2 || t3) ++fails;
        if (!h1 || h2) ++fails;
        if (!a1) ++fails;
        if (!o1 || o2) ++fails;
        printf("keybind test: %s\n", fails ? "FAIL" : "PASS");
        return fails ? 1 : 0;
    }

    if (notify_demo) {
        mb::menu::notify("Spatial started spectating you");
        mb::menu::notify("ladyboylover started spectating you");
        mb::menu::notify("hit ladyboylover for 104 dmg (71 left)");
        mb::menu::notify("1001110 01101111 stopped spectating you");
    }

    if (drag_wm || drag_kb) { menu_closed = true; state_mut().menu_open = false; }
    const int drag_sx = drag_wm ? 22 : (W - 22);
    Bitmap bm(W, H);
    for (int f = 0; f < (menu_closed ? 300 : frames); ++f) {
        io.DisplaySize = ImVec2((float)W, (float)H);
        io.DeltaTime = 1.f / 60.f;
        if (hover_x >= 0.f) io.AddMousePosEvent(hover_x, hover_y);
        else if (!drag_wm && !drag_kb) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        if (drag_wm || drag_kb) {
            if (f < 30) io.AddMousePosEvent((float)drag_sx, 15.f);
            if (f == 30) { io.AddMousePosEvent((float)drag_sx, 15.f); io.AddMouseButtonEvent(0, true); }
            if (f > 30 && f < 46) io.AddMousePosEvent((float)(drag_sx + (f - 30) * 3), 15.f + (float)((f - 30) * 2));
            if (f == 46) { io.AddMousePosEvent((float)(drag_sx + 45), 45.f); io.AddMouseButtonEvent(0, false); }
            if (f > 46) io.AddMousePosEvent((float)(drag_sx + 45), 45.f);
        }
        if (click_x >= 0.f) {
            if (f == 2) { io.AddMousePosEvent(click_x, click_y); io.AddMouseButtonEvent(0, true); }
            if (f == 3) io.AddMouseButtonEvent(0, false);
            if (f >= 2) io.AddMousePosEvent(click_x, click_y);
        }
        if (click2_x >= 0.f) {
            if (f == 8) { io.AddMousePosEvent(click2_x, click2_y); io.AddMouseButtonEvent(0, true); }
            if (f == 9) io.AddMouseButtonEvent(0, false);
            if (f >= 8) io.AddMousePosEvent(click2_x, click2_y);
        }
        if (rclick_x >= 0.f) {
            if (f == 2) { io.AddMousePosEvent(rclick_x, rclick_y); io.AddMouseButtonEvent(1, true); }
            if (f == 3) io.AddMouseButtonEvent(1, false);
            if (f >= 2) io.AddMousePosEvent(rclick_x, rclick_y);
        }
        ImGui::NewFrame();

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                 ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground |
                                 ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 0));
        ImGui::Begin("##root", nullptr, flags);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        menu::menu_tick(1.f / 60.f);
        menu::menu_draw(dl, 1.f / 60.f);
        menu::overlays_draw(dl, 1.f / 60.f);
        mb::ui::popup_render(dl, 1.f / 60.f, 1.f);
        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);

        ImGui::Render();
        if (f == frames - 1) {
            // clear to black before the final raster
            memset(bm.px.data(), 0, bm.px.size());
            raster(ImGui::GetDrawData(), bm);
        }
    }

    FILE* fp = fopen(out, "wb");
    if (!fp) { fprintf(stderr, "cannot write %s\n", out); return 1; }
    int hdr[2] = { W, H };
    fwrite(hdr, sizeof(int), 2, fp);
    fwrite(bm.px.data(), 1, bm.px.size(), fp);
    fclose(fp);
    printf("wrote %s (%dx%d)\n", out, W, H);
    if (drag_wm) printf("watermark pos %.1f %.1f\n", settings().watermark_x, settings().watermark_y);
    if (drag_kb) printf("keybind pos %.1f %.1f\n", settings().keybind_x, settings().keybind_y);
    return 0;
}