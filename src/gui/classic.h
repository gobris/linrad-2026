// The windows of the original Linrad: baseband, high resolution, S-meter and
// the others. The engine draws them on a screen that is not shown. Here they
// are shown as pictures, and the mouse is passed back, so they work as in the
// original program. Part of Linrad 2026, MIT license. Included by main.cpp.
#pragma once

struct ClassicWindow {
    int type;
    const char *name, *text;
};

static const ClassicWindow classic_windows[] = {
    {12, "Baseband", "Spectrum and controls of what you listen to: filter shape, AGC, BFO, FM and AM settings"},
    {2, "High resolution and blanker", "Close-up of the band around the station, with the settings of the noise blanker"},
    {16, "S-meter", "Signal level over time"},
    {14, "Coherent and oscilloscope", "Phase and amplitude of the signal, for CW and coherent AM"},
    {11, "AFC", "Frequency of the station over time, when AFC is on"},
    {13, "Polarization", "With two antennas"},
    {15, "EME", "Moon position and Doppler"},
    {4, "Frequency control", "Frequency and gain of the hardware"},
    {1, "Original main spectrum", "The wide spectrum as the original program draws it"},
    {3, "Transmit", ""},
    {5, "Radar", ""},
    {19, "Phasing", ""},
    {20, "Signal analysis", ""},
    {21, "Allan variance", ""},
    {22, "Allan frequency", ""},
    {17, "Elektor", ""},
    {18, "FUNcube Pro+", ""},
};

static GLuint classic_tex = 0;
static uint32_t classic_seen = 0;
static const int CT_W = 2048, CT_H = 1024; // power of two for old OpenGL

// Where the window is on the hidden screen, or false if it is not open there.
static bool classic_rect(int type, int r[4])
{
    if (!es || phase != RUNNING) return false;
    int n = std::min((int)es->windows, LE_WINDOWS);
    for (int i = 0; i < n; i++)
        if (es->window[i][0] == type) {
            for (int k = 0; k < 4; k++) r[k] = es->window[i][k + 1];
            r[0] = std::max(r[0], 0), r[1] = std::max(r[1], 0);
            r[2] = std::min(r[2], LE_SCREEN_W - 1), r[3] = std::min(r[3], LE_SCREEN_H - 1);
            return r[2] > r[0] && r[3] > r[1];
        }
    return false;
}

static void classic_menu()
{
    if (phase != RUNNING) {
        ImGui::TextDisabled("Start the receiver to see them");
        return;
    }
    int any = 0;
    for (auto &c : classic_windows) {
        int r[4];
        if (!classic_rect(c.type, r)) continue;
        bool on = (st.windows >> c.type) & 1;
        if (ImGui::MenuItem(c.name, NULL, on)) st.windows ^= 1u << c.type, save_settings();
        if (c.text[0]) hint(c.text);
        any++;
    }
    if (!any) ImGui::TextDisabled("None in this mode");
    ImGui::Separator();
    ImGui::TextDisabled("More appear when their function is on,");
    ImGui::TextDisabled("for example AFC, in Parameters of Linrad.");
}

static void classic_upload()
{
    if (!classic_tex) {
        glGenTextures(1, &classic_tex);
        glBindTexture(GL_TEXTURE_2D, classic_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        std::vector<ImU32> z((size_t)CT_W * CT_H, IM_COL32(0, 0, 0, 255));
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, CT_W, CT_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, z.data());
    }
    if (es->screen_seq == classic_seen) return;
    classic_seen = es->screen_seq;
    glBindTexture(GL_TEXTURE_2D, classic_tex);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, LE_SCREEN_W);
    for (auto &c : classic_windows) {
        int r[4];
        if (!((st.windows >> c.type) & 1) || !classic_rect(c.type, r)) continue;
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, r[0]);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, r[1]);
        glTexSubImage2D(GL_TEXTURE_2D, 0, r[0], r[1], r[2] - r[0] + 1, r[3] - r[1] + 1, GL_RGBA, GL_UNSIGNED_BYTE, (const void *)es->screen);
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
}

static bool classic_focus = false; // an original window gets the keyboard

static void classic_key(unsigned c)
{
    es->key[es->key_written & 255] = c;
    es->key_written = es->key_written + 1;
}

// Digits, point, sign, Enter and correction keys, as in the original number entry.
static void classic_keys()
{
    ImGuiIO &io = ImGui::GetIO();
    for (int i = 0; i < io.InputQueueCharacters.Size; i++) {
        ImWchar c = io.InputQueueCharacters[i];
        if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+') classic_key(c);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) classic_key(10);
    if (ImGui::IsKeyPressed(ImGuiKey_Backspace) || ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) classic_key(259);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) classic_key(258);
    if (ImGui::IsKeyPressed(ImGuiKey_Delete)) classic_key(262);
}

static void classic_mouse(int x, int y, int button)
{
    static int lx = -1, ly = -1, lb = 0;
    if (x == lx && y == ly && button == lb) return;
    lx = x, ly = y, lb = button;
    es->mouse_x = x;
    es->mouse_y = y;
    es->mouse_button = button;
    es->mouse_seq = es->mouse_seq + 1;
}

// The help texts of the original program, from help.lir, by number.
// The file is Latin-1; ImGui wants UTF-8.
static const std::string &classic_help(int no)
{
    static std::map<int, std::string> texts;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        std::ifstream f(P(platform::program_folder() + "/help.lir"));
        std::string l;
        int cur = -1;
        while (std::getline(f, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            if (!l.empty() && l[0] == '[') {
                size_t e = l.find(']');
                if (e != std::string::npos) cur = atoi(l.c_str() + 1), l = l.substr(e + 1);
            }
            if (cur < 0) continue;
            std::string &t = texts[cur];
            if (l.empty()) {
                if (!t.empty() && t.compare(t.size() - 2 < t.size() ? t.size() - 2 : 0, 2, "\n\n") != 0) t += "\n\n";
                continue;
            }
            if (!t.empty() && t.back() != '\n') t += ' ';
            for (unsigned char c : l) {
                if (c < 0x80) t += (char)c;
                else t += (char)(0xC0 | (c >> 6)), t += (char)(0x80 | (c & 0x3F));
            }
        }
        for (auto &x : texts) {
            std::string &t = x.second;
            std::string o;
            for (char c : t)
                if (!(c == ' ' && !o.empty() && (o.back() == ' ' || o.back() == '\n'))) o += c;
            while (!o.empty() && (o.back() == ' ' || o.back() == '\n')) o.pop_back();
            t = o;
        }
    }
    static const std::string none;
    auto it = texts.find(no);
    return it == texts.end() ? none : it->second;
}

// Shown when the mouse rests on a part of an original window.
static void classic_tooltip(bool hovered, bool active)
{
    static ImVec2 last(-1, -1);
    static double since = 0;
    ImVec2 m = ImGui::GetMousePos();
    double now = ImGui::GetTime();
    if (std::fabs(m.x - last.x) > 2 || std::fabs(m.y - last.y) > 2) last = m, since = now;
    if (!hovered || active || now - since < 0.5) return;
    // Read once: the engine may change it while this is drawn.
    int no = es->help_no;
    if (es->help_seq != es->mouse_seq || no < 0) return;
    const std::string &t = classic_help(no);
    if (t.empty()) return;
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32);
    if (t.size() > 1200) {
        size_t cut = t.rfind(' ', 1200);
        ImGui::TextUnformatted(t.c_str(), t.c_str() + (cut == std::string::npos ? 1200 : cut));
        ImGui::TextDisabled("...");
    } else {
        ImGui::TextUnformatted(t.c_str());
    }
    ImGui::PopTextWrapPos();
    ImGui::TextDisabled("Linrad help %d", no);
    ImGui::EndTooltip();
}

static void classic_draw()
{
    if (!es || phase != RUNNING) return;
    uint32_t want = 0;
    for (auto &c : classic_windows) {
        int r[4];
        if ((st.windows >> c.type) & 1 && classic_rect(c.type, r)) want |= 1u << c.type;
    }
    // Follow changes made in the original windows.
    static int agc = -1, nb = -1;
    if (es->agc_now != agc) {
        if (agc != -1 && st.mode != DIG && st.mode != FM) st.agc = es->agc_now;
        agc = es->agc_now;
    }
    if (es->blanker_now != nb) {
        if (nb != -1) (st.mode == DIG ? st.dig_blanker : st.blanker) = es->blanker_now;
        nb = es->blanker_now;
    }
    es->windows_wanted = want;
    if (!want) {
        classic_focus = false;
        return;
    }
    classic_upload();
    // Make the windows small enough to fit next to each other the first time.
    float total = 0, tallest = 0;
    for (auto &c : classic_windows) {
        int r[4];
        if ((want >> c.type) & 1 && classic_rect(c.type, r)) total += r[2] - r[0] + 1 + 8 * S, tallest = std::max(tallest, (float)(r[3] - r[1] + 1));
    }
    ImVec2 vs = ImGui::GetMainViewport()->Size;
    float fit = std::min(1.f, std::min((vs.x - 40 * S) / std::max(total, 1.f), 0.5f * vs.y / std::max(tallest, 1.f)));
    static bool held = false;
    bool any_hover = false, focus = false;
    int nth = 0;
    for (auto &c : classic_windows) {
        if (!((want >> c.type) & 1)) continue;
        int r[4];
        classic_rect(c.type, r);
        float w = (float)(r[2] - r[0] + 1), h = (float)(r[3] - r[1] + 1);
        ImGui::SetNextWindowSize(ImVec2(w * fit, h * fit + ImGui::GetFrameHeight()), ImGuiCond_Appearing);
        // Side by side from the lower left, where the waterfall is.
        static float next_x = 0;
        if (nth == 0) next_x = 30 * S;
        ImGui::SetNextWindowPos(ImVec2(std::min(next_x, std::max(0.f, vs.x - w * fit)), std::max(60 * S, vs.y - h * fit - ImGui::GetFrameHeight() - 30 * S)),
                                ImGuiCond_Appearing);
        next_x += w * fit + 8 * S;
        nth++;
        ImGui::SetNextWindowSizeConstraints(ImVec2(80, 60), ImVec2(1e5f, 1e5f));
        bool open = true;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::Begin(c.name, &open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse)) {
            ImVec2 a = ImGui::GetContentRegionAvail();
            float k = std::min(a.x / w, a.y / h);
            if (k > 0.97f && k < 1.03f) k = 1;
            k = std::max(k, 0.05f); // sharp at its own size
            ImVec2 p = ImGui::GetCursorScreenPos(), sz(w * k, h * k);
            ImGui::InvisibleButton("pic", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
            ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)classic_tex, p, ImVec2(p.x + sz.x, p.y + sz.y),
                                                 ImVec2(r[0] / (float)CT_W, r[1] / (float)CT_H),
                                                 ImVec2((r[2] + 1) / (float)CT_W, (r[3] + 1) / (float)CT_H));
            bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
            if (ImGui::IsWindowFocused()) focus = true;
            if (hov || act) {
                ImVec2 m = ImGui::GetMousePos();
                int x = r[0] + (int)((m.x - p.x) / k), y = r[1] + (int)((m.y - p.y) / k);
                x = std::min(std::max(x, r[0]), r[2]);
                y = std::min(std::max(y, r[1]), r[3]);
                int b = act ? (ImGui::IsMouseDown(ImGuiMouseButton_Right) ? 2 : ImGui::IsMouseDown(ImGuiMouseButton_Left) ? 1 : 0) : 0;
                classic_mouse(x, y, b);
                held = b != 0;
                any_hover = true;
            }
            classic_tooltip(hov, act);
        }
        ImGui::End();
        ImGui::PopStyleVar();
        if (!open) st.windows &= ~(1u << c.type), save_settings();
    }
    classic_focus = focus;
    if (focus) classic_keys();
    // Let go of the button if the mouse left the picture while it was held.
    if (held && !any_hover && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
        es->mouse_button = 0;
        es->mouse_seq = es->mouse_seq + 1;
        held = false;
    }
}
