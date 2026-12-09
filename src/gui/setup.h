// The windows where things are chosen: a new receiver, settings, hardware
// questions, parameters, errors and help. Part of Linrad 2026, MIT license.
// Included by main.cpp.
#pragma once
#include <ctime>
#include <set>

static Settings edit;
static std::string edit_for;         // configuration that is changed, empty for a new one
static bool edit_hardware = false;   // new answers are waiting in the scratch folder
static bool edit_was_running = false;

static void *native_window(GLFWwindow *w)
{
#ifdef _WIN32
    return (void *)glfwGetWin32Window(w);
#else
    (void)w;
    return NULL;
#endif
}

static void text_small(const char *t)
{
    ImGui::PushFont(font_small);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(ImColor(COL_DIM)));
    ImGui::TextWrapped("%s", t);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

// A large button with a title and an explanation.
static bool card(const char *title, const char *text, bool on, float width, float height)
{
    ImGui::PushID(title);
    float pad = 10 * S, wrap = width - 2 * pad;
    ImVec2 ts = font_ui->CalcTextSizeA(font_ui->FontSize, 1e9f, wrap, title), xs = font_small->CalcTextSizeA(font_small->FontSize, 1e9f, wrap, text);
    float h = std::max(height * S, ts.y + xs.y + 2 * pad + 2 * S);
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool r = toggle("##card", on, ImVec2(width, h));
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddText(font_ui, font_ui->FontSize, ImVec2(p.x + pad, p.y + pad), on ? IM_COL32(255, 255, 255, 255) : COL_TEXT, title, NULL, wrap);
    d->AddText(font_small, font_small->FontSize, ImVec2(p.x + pad, p.y + pad + ts.y + 2 * S), on ? IM_COL32(214, 232, 250, 255) : COL_DIM, text, NULL, wrap);
    ImGui::PopID();
    return r;
}

static void center_next(float width)
{
    ImGuiViewport *v = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(v->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(v->Size.x - 20 * S, v->Size.y - 20 * S));
    ImGui::SetNextWindowSize(ImVec2(std::min(width * S, v->Size.x - 20 * S), 0));
}

static const ImGuiWindowFlags DIALOG = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;

// ---------------------------------------------------- questions about hardware

// The original program knows how to set up each receiver and asks for it on a
// text screen. The engine sends that text here, and gets the answers back.
struct Hardware {
    const char *name;
    const char *text;
    char key; // in the original list
};

static const Hardware hardware[] = {
    {"RTL-SDR", "USB dongles with RTL2832", 'H'},
    {"Airspy R2 and Mini", "", 'O'},
    {"Airspy HF+", "", 'Q'},
    {"SDRplay", "RSP1, RSP1A, RSP2, RSPduo, RSPdx with API 3", 'T'},
    {"SDRplay with API 2", "Older driver, RSP1A, RSP2, RSPduo", 'S'},
    {"Mirics dongle", "Also the first RSP1", 'I'},
    {"Perseus", "", 'C'},
    {"SDR-14 and SDR-IQ", "RFSPACE", 'B'},
    {"SDR-IP", "RFSPACE, network", 'D'},
    {"CloudIQ", "RFSPACE, network", 'P'},
    {"Afedri", "Network", 'M'},
    {"OpenHPSDR", "Hermes and others, network", 'L'},
    {"bladeRF", "", 'J'},
    {"Excalibur", "WinRadio", 'E'},
#ifndef _WIN32
    {"ELAD FDM-S1", "", 'N'},
#endif
    {"PCIe-9842", "ADLINK card", 'K'},
    {"ExtIO", "Any receiver with an ExtIO library", 'F'},
    {"Soundcard, all choices", "Two channels, 24 bits, PortAudio, ASIO, Si570, FUNcube Pro+, WSE", 'A'},
};

struct QuestionLine {
    int row;
    std::string text;
    std::string key; // what a click sends
    bool entry;
};

enum Ask { ASK_OFF, ASK_WAIT, ASK_RUN, ASK_DONE, ASK_FAILED };
static Ask ask = ASK_OFF;
static int ask_task = 0;
static char ask_key = 0, ask_first = 0;
static uint32_t ask_seen = 0;
static double ask_time = 0;
static std::string ask_title, ask_error, ask_library;
static std::vector<QuestionLine> ask_lines;
static bool ask_entry = false, ask_yes_no = false, ask_any = false, ask_focus = false;
static char ask_buf[80];
static std::string ask_letters;
static bool ask_scroll = false;
static bool open_ask = false;

static void ask_hardware(const std::string &title, int task, char key, char first)
{
    ask_title = title;
    ask_task = task;
    ask_key = key;
    ask_first = first;
    ask_error.clear();
    ask_library.clear();
    ask_lines.clear();
    ask = ASK_WAIT;
    ask_time = glfwGetTime();
    open_ask = true;
    if (phase != OFF) {
        edit_was_running = true;
        stop_receiver();
    }
}

static void ask_send(const std::string &s)
{
    for (unsigned char c : s) {
        es->key[es->key_written & 255] = c;
        es->key_written = es->key_written + 1;
    }
    ask_lines.clear();
    ask_time = glfwGetTime();
}

static std::string trim(std::string s)
{
    while (!s.empty() && s.back() == ' ') s.pop_back();
    size_t i = s.find_first_not_of(' ');
    return i == std::string::npos ? "" : s.substr(i);
}

// "A = Soundcard", "0 = Tuner", "12: Something", " 3  Name of a device"
static std::string menu_key(const std::string &t, std::string &rest)
{
    size_t n = 0;
    while (n < t.size() && isalnum((unsigned char)t[n])) n++;
    bool digits = n > 0 && n <= 2 && std::all_of(t.begin(), t.begin() + n, [](unsigned char c) { return isdigit(c); });
    if (!digits && !(n == 1 && isupper((unsigned char)t[0]))) return "";
    size_t i = n;
    while (i < t.size() && t[i] == ' ') i++;
    bool sign = i < t.size() && (t[i] == '=' || t[i] == ':' || (t[i] == '-' && i + 1 < t.size() && t[i + 1] == '>'));
    if (!sign && !(digits && i >= n + 2)) return "";
    while (i < t.size() && (t[i] == '=' || t[i] == ':' || t[i] == '>' || t[i] == '-' || t[i] == ' ')) i++;
    if (i >= t.size()) return "";
    rest = t.substr(i);
    return t.substr(0, n);
}

// Answers that suit most people, and what the question means.
struct Advice {
    const char *question, *answer, *text;
};
static const Advice advice[] = {
    {"Set sampling speed in Hz (230000", "1024000", "The width of the band you see. 1024000 is 1 MHz. Higher values need a faster computer."},
    {"Enter gain mode (0 to 1)", "", "With Auto the dongle sets its gain. The other one lets you set the RF gain while you listen."},
    {"RF input modes", "0", "Tuner is the normal way. Direct sampling is for short wave on dongles that are made for it."},
    {"xtal error in ppb", "0", "0 if you do not know it."},
    {"frequency correction in ppm", "0", "0 if you do not know it."},
    {"ias", "N", "This puts a voltage on the antenna connector, for an amplifier at the antenna. It can destroy other equipment."},
    {"DC offset correction", "Y", "Removes the false signal in the middle of the band."},
    {"IQ imbalance correction", "Y", "Removes mirror images of strong stations."},
    {"mirror image suppression", "Y", "Removes mirror images of strong stations."},
    {"non-default IQ balancing", "N", ""},
    {"Enable HF LNA", "Y", ""},
    {"second Airspy", "N", "Only for two antennas with two receivers."},
    {"HDR mode", "N", ""},
    {"notch filter", "N", "Useful if a strong broadcast station is near."},
    {"Use Portaudio", "N", "Yes is for ASIO and other ways that Windows itself does not offer."},
    {"extended format", "N", "Yes is for more than two channels or 24 bits."},
    {"Up or down conversion", "", "D, down: a transverter or LNB. You listen to a higher band than the receiver. U, up: a converter for short wave."},
    {"Is LO below", "Y", "Yes for nearly all transverters. No if higher frequencies on the band become lower in the receiver."},
    {"converter in front of your receiver", "", ""},
    {"line number to change, 0 to exit", "0", "0 when address and format are right."},
};
static const Advice *ask_advice = NULL;

static void read_question()
{
    char copy[sizeof(es->question)];
    memcpy(copy, (const void *)es->question, sizeof(copy));
    copy[sizeof(copy) - 1] = 0;
    ask_lines.clear();
    ask_entry = ask_yes_no = ask_any = false;
    std::istringstream f(copy);
    std::string l;
    int end = 0;
    while (std::getline(f, l)) {
        int row = 0, col = 0, n = 0;
        if (sscanf(l.c_str(), "%d\t%d%n", &row, &col, &n) < 2 || (int)l.size() <= n) continue;
        std::string t = l.substr(n + 1);
        for (auto &c : t)
            if ((unsigned char)c > 126 || (unsigned char)c < 32) c = '?';
        if (trim(t) == "_") {
            ask_entry = true;
            if (ask_lines.empty() || ask_lines.back().row != row) ask_lines.push_back({row, "", "", false});
            ask_lines.back().entry = true;
            continue;
        }
        if (t.find("F1") != std::string::npos && (t.find("elp") != std::string::npos || t.find("info") != std::string::npos)) continue;
        if (t.find("with T on the main menu") != std::string::npos || t.find("save with W") != std::string::npos ||
            t.find("On exit from this routine") != std::string::npos || t.find("what will become enabled when send") != std::string::npos)
            continue;
        if (!ask_lines.empty() && ask_lines.back().row == row) ask_lines.back().text += std::string(col > end ? 1 : 0, ' ') + trim(t);
        else ask_lines.push_back({row, trim(t), "", false});
        end = col + (int)t.size() - 1;
    }
    std::string all;
    for (auto &q : ask_lines) all += q.text + "\n";
    size_t lib = all.find("Could not load library ");
    if (lib != std::string::npos) {
        ask_library = all.substr(lib + 23, all.find('\n', lib) - lib - 23);
        ask_library = ask_library.substr(ask_library.find_last_of("/\\") + 1);
        ask_send(" ");
        return;
    }
    // Earlier questions stay on the screen. The latest one is at the end.
    int end_i = (int)ask_lines.size() - 1;
    for (int i = 0; i <= end_i; i++)
        if (ask_lines[i].entry) end_i = i;
    ask_lines.resize(end_i + 1);
    std::string last = end_i >= 0 ? ask_lines[end_i].text : "", low = all, recent;
    for (int i = std::max(0, end_i - 1); i <= end_i; i++) recent += ask_lines[i].text + " ";
    for (auto &c : low) c = (char)tolower(c);
    if (!ask_entry) {
        ask_yes_no = recent.find("Y/N") != std::string::npos;
        ask_any = !ask_yes_no && (low.find("any key") != std::string::npos || low.find("press enter") != std::string::npos);
    }
    // A list belongs to this question if it is just above it.
    int skipped = 0;
    bool started = false;
    if (!ask_yes_no)
        for (int i = end_i; i >= 0; i--) {
            std::string rest, k = menu_key(ask_lines[i].text, rest);
            if (k.empty() || ask_lines[i].entry) {
                if (started || ++skipped > (ask_entry ? 1 : 2)) break;
                continue;
            }
            started = true;
            ask_lines[i].key = ask_entry ? k + "\n" : k;
            ask_lines[i].text = rest;
        }
    // "Select antenna (A/B/Z)" and "(A to D)"
    ask_letters.clear();
    size_t o = last.rfind('('), c = last.rfind(')');
    if (!ask_entry && !ask_yes_no && !started && o != std::string::npos && c != std::string::npos && c > o) {
        std::string t = last.substr(o + 1, c - o - 1);
        if (t.size() == 6 && t.substr(1, 4) == " to ")
            for (char x = t[0]; x <= t[5]; x++) ask_letters += x;
        else if (t.size() == 3 && t[1] == '-')
            for (char x = t[0]; x <= t[2]; x++) ask_letters += x;
        else
            for (size_t i = 0; i < t.size(); i += 2)
                if (isalnum((unsigned char)t[i]) && (i + 1 == t.size() || t[i + 1] == '/')) ask_letters += t[i];
                else {
                    ask_letters.clear();
                    break;
                }
    }
    ask_advice = NULL;
    for (auto &x : advice)
        if (recent.find(x.question) != std::string::npos && !(x.answer[0] == 'N' && !ask_yes_no)) ask_advice = &x;
    if (!ask_advice && ask_entry && all.rfind("RF input modes") != std::string::npos && last.find("Select") == 0 && last.size() < 12) ask_advice = &advice[2];
    snprintf(ask_buf, sizeof(ask_buf), "%s", ask_entry && ask_advice && !started ? ask_advice->answer : "");
    ask_focus = ask_scroll = true;
}

static void finish_question(bool ok)
{
    if (es) es->quit = 1;
    for (int i = 0; i < 60 && platform::engine_running(); i++) glfwWaitEventsTimeout(0.03);
    platform::kill_engine();
    if (!ok) {
        ask = ASK_FAILED;
        if (!ask_library.empty())
#ifdef _WIN32
            ask_error = "The driver for this receiver is not installed.\n\nLinrad needs the file " + ask_library +
                        " in its 64 bit version. It comes with the driver from the maker of the receiver. Copy it to the folder \"dll\" of Linrad 2026 and choose the receiver again.";
#else
            ask_error = "The driver for this receiver is not installed.\n\nLinrad needs the library " + ask_library +
                        ". Install it with the package manager of your system.";
#endif
        return;
    }
    ask = ASK_DONE;
    if (ask_task == LE_TASK_NETWORK) {
        edit.net_out = true;
    } else if (ask_key == 'A') {
        edit.device = trim((const char *)es->device_name);
        edit.device_rate = es->rate;
        edit.device_iq = es->iq;
        edit.device_channels = std::max(1, (int)es->rf_channels);
        edit.out_saved = false;
        edit.gain_set = false;
        if (edit.device.empty()) edit.device = "ExtIO";
    } else if (ask_key == 'B') {
        edit.out_saved = true;
        edit.out_name.clear();
    }
    edit_hardware = true;
}

static void watch_question()
{
    if (ask == ASK_WAIT && phase == OFF && !platform::engine_running()) {
        std::error_code e;
        fs::create_directories(P(scratch_dir()), e);
        audio::stop();
        es = platform::create_shared();
        if (!es) {
            ask_error = "There is not enough memory.";
            ask = ASK_FAILED;
            return;
        }
        es->task = ask_task;
        es->task_key = ask_key;
        es->out_device = LE_NO_SOUND;
        es->rx_mode = 3;
        ask_seen = 0;
        if (ask_first) ask_send(std::string(1, ask_first));
        if (!platform::start_engine(ask_error, scratch_dir())) {
            ask = ASK_FAILED;
            return;
        }
        ask = ASK_RUN;
        ask_time = glfwGetTime();
    }
    if (ask != ASK_RUN) return;
    es->gui_alive = es->gui_alive + 1;
    bool alive = platform::engine_running();
    if (es->state == LE_STOPPED) finish_question(true);
    else if (es->state == LE_ERROR) {
        ask_error = es->error_code > 0 ? error_text(es->error_code) : std::string((const char *)es->error_text);
        finish_question(false);
    } else if (!alive) {
        ask_error = "The setup stopped unexpectedly. The driver of this receiver may have a problem.";
        finish_question(false);
    } else if (es->question_seq != ask_seen && es->key_read == es->key_written) {
        ask_seen = es->question_seq;
        read_question();
    }
}

static void question_window()
{
    if (open_ask) open_ask = false, ImGui::OpenPopup("Receiver setup");
    center_next(620);
    if (!ImGui::BeginPopupModal("Receiver setup", NULL, DIALOG)) return;
    ImGui::TextUnformatted(ask_title.c_str());
    ImGui::Separator();
    if (ask == ASK_DONE || ask == ASK_OFF) {
        ask = ASK_OFF;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (ask == ASK_FAILED) {
        ImGui::TextWrapped("%s", ask_error.c_str());
        ImGui::Separator();
#ifdef _WIN32
        if (!ask_library.empty()) {
            if (ImGui::Button("Open that folder")) {
                platform::make_folder(platform::program_folder() + "\\dll");
                platform::open_folder(platform::program_folder() + "\\dll");
            }
            ImGui::SameLine();
        }
#endif
        if (ImGui::Button("Close", ImVec2(110 * S, 0))) ask = ASK_OFF, ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (ask_lines.empty()) {
        ImGui::TextDisabled("%s", glfwGetTime() - ask_time > 4 ? "Waiting for the receiver. This can take a while." : "Please wait");
    } else {
        std::string send;
        ImGui::BeginChild("q", ImVec2(0, std::min(430 * S, ImGui::GetMainViewport()->Size.y - 170 * S)), 0, 0);
        int row = -1;
        for (size_t i = 0; i < ask_lines.size(); i++) {
            auto &q = ask_lines[i];
            if (row >= 0 && q.row > row + 1) ImGui::Dummy(ImVec2(0, 2 * S));
            row = q.row;
            ImGui::PushID((int)i);
            if (!q.key.empty()) {
                ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0, 0.5f));
                bool best = ask_advice && ask_advice->answer[0] && (q.key == ask_advice->answer || q.key == std::string(ask_advice->answer) + "\n");
                if (toggle(q.text.c_str(), best, ImVec2(-1, 0))) send = q.key;
                ImGui::PopStyleVar();
            } else if (!q.text.empty()) {
                std::string t = q.text;
                for (const char *x : {"=>", "(Y/N)?", "(Y/N)"}) {
                    size_t p = t.rfind(x);
                    if (p != std::string::npos) t.erase(p, strlen(x));
                }
                ImGui::TextWrapped("%s", trim(t).c_str());
            }
            if (q.entry) {
                ImGui::SetNextItemWidth(220 * S);
                if (ask_focus) ImGui::SetKeyboardFocusHere(), ask_focus = false;
                bool enter = ImGui::InputText("##v", ask_buf, 40, ImGuiInputTextFlags_EnterReturnsTrue);
                ImGui::SameLine();
                if ((ImGui::Button("OK", ImVec2(70 * S, 0)) || enter) && ask_buf[0]) send = std::string(ask_buf) + "\n";
            }
            ImGui::PopID();
        }
        bool menu = std::any_of(ask_lines.begin(), ask_lines.end(), [](const QuestionLine &q) { return !q.key.empty(); });
        std::string best = ask_advice ? ask_advice->answer : "";
        if (ask_yes_no) {
            if (toggle("Yes", best == "Y", ImVec2(110 * S, 0))) send = "Y";
            ImGui::SameLine();
            if (toggle("No", best == "N", ImVec2(110 * S, 0))) send = "N";
        } else if (!ask_letters.empty()) {
            for (char x : ask_letters) {
                char b[2] = {x, 0};
                if (ImGui::Button(b, ImVec2(46 * S, 0))) send = b;
                ImGui::SameLine(0, 6 * S);
            }
            ImGui::NewLine();
        } else if (ask_any) {
            if (ImGui::Button("Continue", ImVec2(130 * S, 0))) send = " ";
        } else if (!ask_entry && !menu) {
            ImGui::SetNextItemWidth(60 * S);
            ImGui::InputTextWithHint("##one", "key", ask_buf, 2);
            ImGui::SameLine();
            if (ImGui::Button("Send") && ask_buf[0]) send = ask_buf;
            ImGui::SameLine();
            if (ImGui::Button("Continue", ImVec2(130 * S, 0))) send = " ";
        }
        if (ask_advice && (ask_advice->text[0] || !best.empty())) {
            ImGui::Spacing();
            std::string t = ask_advice->text;
            if (!best.empty() && (menu || ask_yes_no)) t += std::string(t.empty() ? "" : " ") + "The blue button is right for most people.";
            text_small(t.c_str());
        }
        if (ask_scroll) ask_scroll = false, ImGui::SetScrollHereY(1);
        ImGui::EndChild();
        if (!send.empty()) ask_send(send);
    }
    ImGui::Separator();
    if (ImGui::Button("Cancel", ImVec2(110 * S, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ask_library.clear();
        finish_question(false);
        ask = ASK_OFF;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// ------------------------------------------------------------------ the input

static void device_combo(const char *id, const char *none, std::vector<std::string> &v, std::string &name)
{
    std::string shown = name.empty() ? none : name;
    if (!name.empty() && find_device(v, name) < 0) shown += "  (not connected)";
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(id, shown.c_str(), ImGuiComboFlags_HeightLarge)) {
        if (ImGui::IsWindowAppearing()) {
            in_devices = platform::sound_devices(false);
            out_devices = audio::outputs();
        }
        if (&v == &out_devices && ImGui::Selectable("No sound", name.empty())) name.clear();
        for (auto &s : v) {
            ImGui::PushID(&s);
            if (ImGui::Selectable(s.c_str(), s == name)) name = s;
            ImGui::PopID();
        }
        if (v.empty()) ImGui::TextDisabled("The system reports no device. Connect it and try again.");
        ImGui::EndCombo();
    }
}

struct SourceText {
    int source;
    const char *title, *text;
};
static const SourceText sources[] = {
    {RADIO_SOUND, "A radio, by its sound", "IC-705, FT-991, TS-590 and others, by USB or loudspeaker output"},
    {SDR, "An SDR receiver", "RTL-SDR, Airspy, SDRplay, Perseus, OpenHPSDR and more"},
    {RADIO_IF, "A radio with 12 kHz IF on USB", "IC-705 and others, with the USB output set to IF"},
    {IQ_SOUND, "I/Q on a soundcard", "SoftRock, FUNcube and other receivers with two sound channels"},
    {NETWORK, "Another computer", "Data that another Linrad sends on the network"},
    {RECORDING, "A recording", "WAV files, and what Linrad has recorded"},
};

static const char *source_title(int s)
{
    for (auto &x : sources)
        if (x.source == s) return x.title;
    return "";
}

static bool input_ready(const Settings &s)
{
    if (s.source < 0) return false;
    if (s.source == RECORDING) return !s.wav.empty();
    if (uses_questions(s.source)) return !s.device.empty();
    return !s.in_name.empty();
}

static std::string format_text(int rate, bool iq, int channels, int bits)
{
    char s[120];
    if (rate >= 1000000) snprintf(s, sizeof(s), "%.6g MHz", rate * 1e-6);
    else snprintf(s, sizeof(s), "%.6g kHz", rate * 1e-3);
    std::string r = s;
    if (bits) r += ", " + std::to_string(bits) + " bits";
    r += iq ? ", I/Q" : radio() ? ", sound" : ", one channel";
    if (channels == 2) r += ", two antennas";
    return r;
}

// What a WAV file is. The name often tells the frequency.
static void look_at_recording(Settings &s)
{
    std::string ini = s.wav.substr(0, s.wav.find_last_of('.')) + ".ini";
    Ini m = read_ini(ini);
    if (m.count("center")) {
        s.center_mhz = ini_num(m, "center", s.center_mhz, 0, 300000);
        s.dial_hz = ini_num(m, "dial", 0, 0, 3e11);
        s.mode = (int)ini_num(m, "mode", s.mode, 0, MODES - 1);
        s.wav_iq = ini_num(m, "iq", 1, 0, 1) != 0;
        s.wav_swap = false;
        return;
    }
    if (is_raw(s.wav)) return;
    unsigned char h[44] = {0};
    std::ifstream f(P(s.wav), std::ios::binary);
    f.read((char *)h, 44);
    if (f && !memcmp(h, "RIFF", 4) && !memcmp(h + 12, "fmt ", 4)) {
        int ch = h[22] + 256 * h[23], rate = h[24] + 256 * h[25] + 65536 * h[26];
        s.wav_iq = ch == 2 && rate >= 44100;
    }
    std::string n = s.wav.substr(s.wav.find_last_of("/\\") + 1);
    for (size_t i = 0; i < n.size(); i++) {
        if (!isdigit((unsigned char)n[i]) || (i && isdigit((unsigned char)n[i - 1]))) continue;
        size_t k = i;
        while (k < n.size() && isdigit((unsigned char)n[k])) k++;
        double v = atof(n.substr(i, k - i).c_str());
        std::string u = n.substr(k, 3);
        if (u == "kHz" && v > 10) s.center_mhz = v * 1e-3;
        else if (u.compare(0, 2, "Hz") == 0 && v > 10000) s.center_mhz = v * 1e-6;
    }
}

static void choose_recording(GLFWwindow *win, Settings &s)
{
    std::string f = platform::choose_wav_file(native_window(win));
    if (f.empty()) return;
    s.wav = f;
    look_at_recording(s);
}

static void frequency_field(const char *title, const char *text)
{
    heading(title);
    ImGui::SetNextItemWidth(200 * S);
    ImGui::InputDouble("MHz##center", &edit.center_mhz, 0, 0, "%.6f");
    edit.center_mhz = std::min(std::max(edit.center_mhz, 0.0), 300000.0);
    if (text) text_small(text);
}

static void hardware_result()
{
    if (edit.device.empty()) {
        ImGui::TextDisabled("Not chosen yet");
        return;
    }
    ImGui::TextColored(ImColor(COL_GREEN), "%s", edit.device.c_str());
    if (edit.device_rate > 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", format_text(edit.device_rate, edit.device_iq != 0, edit.device_channels, 0).c_str());
    }
}

// Everything about the input that is chosen in edit.source.
static void input_form(GLFWwindow *win)
{
    float gap = 6 * S;
    if (edit.source == RECORDING) {
        heading("FILE");
        ImGui::TextWrapped("%s", edit.wav.empty() ? "No file chosen" : edit.wav.substr(edit.wav.find_last_of("/\\") + 1).c_str());
        if (ImGui::Button("Choose file...")) choose_recording(win, edit);
#ifndef _WIN32
        char b[1000];
        snprintf(b, sizeof(b), "%s", edit.wav.c_str());
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##path", "or type the path here", b, sizeof(b))) edit.wav = b;
        if (ImGui::IsItemDeactivatedAfterEdit()) look_at_recording(edit);
#endif
        if (is_raw(edit.wav)) {
            text_small("The file tells its own frequency and format.");
            return;
        }
        ImGui::Checkbox("The file has I/Q data", &edit.wav_iq);
        text_small("Turn this off for an ordinary recording of sound.");
        if (edit.wav_iq) {
            ImGui::Checkbox("Swap I and Q", &edit.wav_swap);
            text_small("Use this if the band is a mirror image and stations are on the wrong side.");
            frequency_field("FREQUENCY IN THE MIDDLE OF THE RECORDING", NULL);
        }
        return;
    }
    if (edit.source == SDR) {
        heading("CHOOSE THE RECEIVER");
        ImGui::BeginChild("hw", ImVec2(0, 284 * S), ImGuiChildFlags_Border);
        float cw = std::floor((ImGui::GetContentRegionAvail().x - 2 * gap) / 3);
        int k = 0;
        for (auto &h : hardware) {
            if (k % 3) ImGui::SameLine(0, gap);
            ImGui::PushID(k++);
            if (ImGui::Button(h.name, ImVec2(cw, 36 * S))) ask_hardware(std::string("Set up: ") + h.name, LE_TASK_DEVICE, 'A', h.key);
            if (h.text[0]) hint(h.text);
            ImGui::PopID();
        }
        ImGui::EndChild();
        hardware_result();
        text_small("Linrad uses the driver that comes with the receiver. Connect the receiver before you choose it.");
        frequency_field("FREQUENCY TO START WITH", NULL);
        return;
    }
    if (edit.source == NETWORK) {
        heading("THE SENDING COMPUTER");
        if (ImGui::Button("Set up the network input...")) ask_hardware("Network input", LE_TASK_DEVICE, 'A', 'Y');
        hardware_result();
        text_small("The other Linrad must send the same format. Choose 0 in the list when address and format are right.");
        return;
    }
    heading(edit.source == IQ_SOUND ? "I/Q INPUT" : "SOUND FROM THE RADIO");
#ifdef _WIN32
    device_combo("##in", "Choose the input", in_devices, edit.in_name);
    if (edit.source == IQ_SOUND) {
        heading("SAMPLING RATE");
        static const int rates[] = {48000, 96000, 192000, 384000};
        for (int r : rates) {
            if (ImGui::RadioButton((std::to_string(r / 1000) + " kHz").c_str(), edit.iq_rate == r)) edit.iq_rate = r;
            ImGui::SameLine();
        }
        ImGui::NewLine();
    }
#else
    if (ImGui::Button("Choose the soundcard...")) ask_hardware("Sound input", LE_TASK_DEVICE, 'A', 'A');
    hardware_result();
    if (edit.source == RADIO_IF) text_small("Choose 48000 Hz and one channel without I/Q.");
    if (edit.source == RADIO_SOUND) text_small("Choose the lowest rate that is offered, and one channel without I/Q.");
#endif
    if (edit.source == RADIO_SOUND)
        text_small("USB cable: usually named USB Audio CODEC. Loudspeaker output: the microphone or line input of the computer.");
    if (edit.source == IQ_SOUND) {
#ifdef _WIN32
        ImGui::Checkbox("Swap I and Q", &edit.iq_swap);
        text_small("Use this if the band is a mirror image and stations are on the wrong side.");
#endif
        frequency_field("FREQUENCY IN THE MIDDLE", "The frequency that the receiver itself is tuned to. Linrad can not read it from the soundcard.");
    }
    if (edit.source == RADIO_IF)
        frequency_field("FREQUENCY ON THE DISPLAY OF THE RADIO", "Set the USB output of the radio to IF. The band around this frequency is then shown, about as wide as the filter of the radio.");
}

static void output_form()
{
    heading("LOUDSPEAKER OR HEADPHONES");
    device_combo("##out", "No sound", out_devices, edit.out_name);
    edit.out_saved = false;
    if (edit.mode == DIG) text_small("WSJT-X listens to a virtual audio cable. Choose the cable here and as input in WSJT-X.");
    else text_small("For WSJT-X and similar programs, choose a virtual audio cable.");
    heading("SOUND PATH");
    int sp = edit.original_output ? 1 : 0;
    ImGui::RadioButton("Quick", &sp, 0);
    ImGui::SameLine(110 * S);
    ImGui::TextDisabled("Short transforms, played by Linrad 2026. About 0.1 to 0.4 s delay.");
    ImGui::RadioButton("Steady", &sp, 1);
    ImGui::SameLine(110 * S);
    ImGui::TextDisabled("As the original Linrad. Finer spectrum, but up to some seconds of delay.");
    edit.original_output = sp == 1;
    text_small("Choose Steady if the sound has gaps. The number of gaps is in the status line.");
    if (!edit.original_output) {
        ImGui::Checkbox("Low delay", &edit.low_delay);
        text_small("Shorter transforms still, and a smaller buffer. Coarser spectrum, and more risk of gaps.");
    }
}

static void default_output(Settings &s)
{
    in_devices = platform::sound_devices(false);
    out_devices = audio::outputs();
    auto has = [](const std::string &a, const char *b) { return a.find(b) != std::string::npos; };
    if (s.in_name.empty())
        for (auto &d : in_devices)
            if (has(d, "USB Audio") || s.in_name.empty()) s.in_name = d;
    s.out_name.clear();
    for (auto &d : out_devices) {
        if (s.mode == DIG && has(d, "CABLE")) {
            s.out_name = d;
            return;
        }
        if (!has(d, "USB Audio") && !has(d, "CABLE") && s.out_name.empty()) s.out_name = d;
    }
}

// Same answers, same files: nothing to restart.
static bool same_input(const Settings &a, const Settings &b)
{
    return a.source == b.source && a.in_name == b.in_name && a.out_name == b.out_name && a.out_saved == b.out_saved && a.iq_rate == b.iq_rate &&
           a.iq_swap == b.iq_swap && a.center_mhz == b.center_mhz && a.wav == b.wav && a.wav_iq == b.wav_iq && a.wav_swap == b.wav_swap &&
           a.device == b.device && a.device_rate == b.device_rate && a.net_out == b.net_out && a.low_delay == b.low_delay && a.original_output == b.original_output;
}

static void no_mode_for_sound(Settings &s)
{
    bool sound = s.source == RADIO_SOUND || (s.source == RECORDING && !s.wav_iq && !is_raw(s.wav));
    if (sound && s.mode != CW && s.mode != DIG) s.mode = USB;
}

// ------------------------------------------------------------ configurations

static void use_config(const std::string &id, bool start)
{
    save_settings();
    app.config = id;
    st = read_settings(config_dir(id));
    save_program();
    if (start) start_receiver();
}

static void begin_edit(bool fresh)
{
    std::error_code e;
    fs::create_directories(P(scratch_dir()), e);
    clear_settings(scratch_dir());
    edit_hardware = false;
    edit_was_running = false;
    if (fresh) {
        edit = Settings();
        edit_for.clear();
    } else {
        edit = st;
        edit_for = app.config;
        copy_settings(config_dir(app.config), scratch_dir(), true);
    }
    in_devices = platform::sound_devices(false);
    out_devices = audio::outputs();
}

static void end_edit_unchanged()
{
    if (edit_was_running && st.source >= 0) start_receiver();
}

static void open_recording(GLFWwindow *win)
{
    Settings s;
    s.source = RECORDING;
    s.out_name = st.out_name;
    choose_recording(win, s);
    if (s.wav.empty()) return;
    // Recordings have a configuration of their own.
    std::string id;
    for (auto &c : configs)
        if (read_settings(config_dir(c.id)).source == RECORDING) id = c.id;
    save_settings();
    if (id.empty()) {
        id = new_config_id();
        s.name = free_name("Recordings");
        if (s.out_name.empty()) default_output(s);
    } else {
        Settings o = read_settings(config_dir(id));
        o.wav = s.wav;
        o.wav_iq = s.wav_iq;
        o.wav_swap = s.wav_swap;
        o.center_mhz = s.center_mhz;
        o.dial_hz = s.dial_hz;
        o.mode = s.mode;
        s = o;
    }
    no_mode_for_sound(s);
    app.config = id;
    st = s;
    save_settings();
    list_configs();
    start_receiver();
}

static int name_action = 0; // 1 duplicate, 2 rename, 3 delete
static char name_buf[60];

static void config_windows()
{
    if (name_action == 1 || name_action == 2) {
        if (!ImGui::IsPopupOpen("Name of the configuration")) ImGui::OpenPopup("Name of the configuration");
    } else if (name_action == 3 && !ImGui::IsPopupOpen("Delete this configuration?")) ImGui::OpenPopup("Delete this configuration?");
    center_next(420);
    if (ImGui::BeginPopupModal("Name of the configuration", NULL, DIALOG)) {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1);
        bool enter = ImGui::InputText("##n", name_buf, sizeof(name_buf), ImGuiInputTextFlags_EnterReturnsTrue);
        std::string n = trim(name_buf);
        bool taken = name_taken(n, name_action == 2 ? app.config : "");
        if (taken) ImGui::TextColored(ImColor(COL_WARN), "There is already one with this name.");
        else ImGui::TextDisabled("%s", name_action == 1 ? "The copy is used from now on. The original stays as it is." : " ");
        ImGui::BeginDisabled(n.empty() || taken);
        if (ImGui::Button("OK", ImVec2(100 * S, 0)) || (enter && !n.empty() && !taken)) {
            save_settings();
            if (name_action == 1) {
                std::string id = new_config_id();
                if (copy_settings(config_dir(app.config), config_dir(id))) app.config = id;
                else problem = "The copy could not be written.";
            }
            st.name = n;
            save_settings();
            list_configs();
            name_action = 0;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100 * S, 0))) name_action = 0, ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    center_next(420);
    if (ImGui::BeginPopupModal("Delete this configuration?", NULL, DIALOG)) {
        ImGui::TextWrapped("\"%s\" and its settings will be deleted. Recordings are kept.", st.name.c_str());
        ImGui::Separator();
        if (ImGui::Button("Delete", ImVec2(100 * S, 0))) {
            stop_receiver();
            std::error_code e;
            std::string old = app.config;
            // The engine may still use the folder. It is not listed without its ini file.
            fs::remove(P(config_dir(old) + "/config.ini"), e);
            list_configs();
            app.config.clear();
            st = Settings();
            if (!configs.empty()) use_config(configs[0].id, false);
            save_program();
            for (int i = 0; i < 100 && platform::engine_running(); i++) glfwWaitEventsTimeout(0.03);
            fs::remove_all(P(config_dir(old)), e);
            if (configs.empty()) open_wizard = true;
            name_action = 0;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100 * S, 0))) name_action = 0, ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

static void config_menu()
{
    for (auto &c : configs) {
        ImGui::PushID(c.id.c_str());
        if (ImGui::MenuItem(c.name.c_str(), NULL, c.id == app.config) && c.id != app.config) use_config(c.id, true);
        ImGui::PopID();
    }
    if (!configs.empty()) ImGui::Separator();
    if (ImGui::MenuItem("New...")) open_wizard = true;
    bool have = !app.config.empty() && st.source >= 0;
    if (ImGui::MenuItem("Save as...", NULL, false, have)) {
        snprintf(name_buf, sizeof(name_buf), "%s", free_name(st.name).c_str());
        name_action = 1;
    }
    if (ImGui::MenuItem("Rename...", NULL, false, have)) {
        snprintf(name_buf, sizeof(name_buf), "%s", st.name.c_str());
        name_action = 2;
    }
    if (ImGui::MenuItem("Delete...", NULL, false, have)) name_action = 3;
}

// ---------------------------------------------------------------- new receiver

static void source_cards()
{
    float gap = 8 * S, w = std::floor((ImGui::GetContentRegionAvail().x - gap) / 2);
    int k = 0;
    for (auto &s : sources) {
        if (k++ % 2) ImGui::SameLine(0, gap);
        if (card(s.title, s.text, edit.source == s.source, w, 66) && edit.source != s.source) {
            edit.source = s.source;
            edit.device.clear();
            edit.device_rate = 0;
        }
    }
}

static int task_cards(int chosen, const Settings &s)
{
    float gap = 8 * S, w = std::floor((ImGui::GetContentRegionAvail().x - gap) / 2);
    bool sound = s.source == RADIO_SOUND || (s.source == RECORDING && !s.wav_iq && !is_raw(s.wav));
    int k = 0;
    for (int i = 0; i < TASKS; i++) {
        if (sound && !tasks[i].on_radio) continue;
        if (k++ % 2) ImGui::SameLine(0, gap);
        if (card(tasks[i].name, tasks[i].text, chosen == i, w, 54)) chosen = i;
    }
    return chosen;
}

static void wizard(GLFWwindow *win)
{
    static int step = 0, task = 0;
    static bool named = false;
    if (open_wizard) {
        open_wizard = false;
        begin_edit(true);
        default_output(edit);
        step = 0;
        task = 0;
        named = false;
        ImGui::OpenPopup("New receiver");
    }
    center_next(700);
    bool keep = true;
    if (!ImGui::BeginPopupModal("New receiver", configs.empty() ? NULL : &keep, DIALOG)) return;
    static const char *title[] = {"What is connected?", "The input", "What do you want to do?", "Sound and name"};
    ImGui::TextUnformatted(title[step]);
    ImGui::SameLine(ImGui::GetContentRegionMax().x - 60 * S);
    ImGui::TextDisabled("%d of 4", step + 1);
    ImGui::Separator();
    if (step == 0) source_cards();
    if (step == 1) {
        ImGui::TextDisabled("%s", source_title(edit.source));
        input_form(win);
    }
    if (step == 2) task = task_cards(task, edit);
    if (step == 3) {
        output_form();
        heading("NAME OF THIS CONFIGURATION");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##name", name_buf, sizeof(name_buf))) named = true;
        text_small("You can have several, one for each receiver or use, and change between them at any time.");
        ImGui::Spacing();
        ImGui::TextDisabled("%s, %s", source_title(edit.source), tasks[task].name);
    }
    ImGui::Separator();
    if (step > 0) {
        if (ImGui::Button("Back", ImVec2(100 * S, 0))) step--;
        ImGui::SameLine();
    }
    bool ready = step == 0 ? edit.source >= 0 : step == 1 ? input_ready(edit) : step == 3 ? !trim(name_buf).empty() && !name_taken(trim(name_buf), "") : true;
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button(step == 3 ? "Start" : "Next", ImVec2(120 * S, 0))) {
        if (step == 2) {
            apply_task(edit, tasks[task]);
            if (edit.out_name.empty() || !named) default_output(edit);
            if (!named) {
                static const char *shorts[SOURCES] = {"Radio", "I/Q", "Recordings", "SDR", "Network", "Radio IF"};
                std::string n = edit.source == SDR ? edit.device : shorts[edit.source];
                snprintf(name_buf, sizeof(name_buf), "%s", free_name(n + ", " + tasks[task].tag).c_str());
            }
        }
        if (step < 3) step++;
        else {
            save_settings();
            std::string id = new_config_id();
            edit.name = trim(name_buf);
            if (edit.source != RECORDING) edit.dial_hz = edit.source == RADIO_SOUND ? 0 : edit.center_mhz * 1e6;
            // LSB below 10 MHz, as everybody does.
            if (edit.mode == USB && edit.source != RADIO_SOUND && edit.center_mhz > 1.5 && edit.center_mhz < 10 && edit.source != RADIO_IF &&
                !(edit.center_mhz > 5.2 && edit.center_mhz < 5.5))
                edit.mode = LSB;
            no_mode_for_sound(edit);
            app.config = id;
            st = edit;
            std::error_code e;
            fs::create_directories(P(config_dir(id)), e);
            if (edit_hardware && !copy_settings(scratch_dir(), config_dir(id), true)) problem = "The settings could not be written.";
            if (!save_settings()) problem = "The settings could not be written. Is the disk full?";
            list_configs();
            if (problem.empty()) start_receiver();
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    if (!configs.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100 * S, 0)) || !keep) {
            end_edit_unchanged();
            ImGui::CloseCurrentPopup();
        }
    }
    question_window();
    ImGui::EndPopup();
}

// -------------------------------------------------------------------- settings

static void settings_window(GLFWwindow *win)
{
    static int task = -1;
    static Program old;
    if (open_settings) {
        open_settings = false;
        if (st.source < 0 || app.config.empty()) {
            open_wizard = true;
        } else {
            begin_edit(false);
            task = -1;
            old = app;
            ImGui::OpenPopup("Settings");
        }
    }
    center_next(640);
    bool keep = true;
    if (!ImGui::BeginPopupModal("Settings", &keep, DIALOG)) return;
    ImGui::TextDisabled("%s", st.name.c_str());
    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem("Input")) {
            heading("WHAT IS CONNECTED?");
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo("##src", source_title(edit.source), ImGuiComboFlags_HeightLarge)) {
                for (auto &x : sources)
                    if (ImGui::Selectable(x.title, x.source == edit.source) && x.source != edit.source) {
                        edit.source = x.source;
                        edit.device.clear();
                        edit.device_rate = 0;
                    }
                ImGui::EndCombo();
            }
            input_form(win);
            if (app.level >= ADVANCED && uses_questions(edit.source) && edit.source != NETWORK) {
                heading("TRANSVERTER OR CONVERTER");
                if (ImGui::Button("Set up a converter...")) ask_hardware("Converter in front of the receiver", LE_TASK_DEVICE, 'E', 0);
                text_small("Linrad then shows the frequency on the band, and not the one the receiver is tuned to.");
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Sound")) {
            output_form();
            if (app.level >= ADVANCED) {
                heading("SEND TO OTHER PROGRAMS ON THE NETWORK");
                ImGui::Checkbox("Send", &edit.net_out);
                ImGui::SameLine();
                if (ImGui::Button("What to send...")) ask_hardware("Send on the network", LE_TASK_NETWORK, 'N', 0);
                text_small("For MAP65, QMAP and other computers with Linrad. Choose a format once before you turn this on.");
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Use")) {
            text_small("This sets mode, filter, AGC, noise filter and display to values that fit. You can change each of them afterwards.");
            task = task_cards(task, edit);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Program")) {
            heading("HOW MUCH TO SHOW");
            static const char *ln[3] = {"Basic", "Advanced", "Expert"};
            static const char *lt[3] = {"What is needed to listen.", "Also AGC, blanker, spectrum, recording of the input, network and converter.",
                                        "Also all parameters of the original Linrad, in the menu Receiver."};
            for (int i = 0; i < 3; i++) {
                ImGui::RadioButton(ln[i], &app.level, i);
                ImGui::SameLine(130 * S);
                ImGui::TextDisabled("%s", lt[i]);
            }
            heading("TEXT SIZE");
            ImGui::SetNextItemWidth(240 * S);
            static const char *names[] = {"Small", "Normal", "Large", "Very large"};
            static const float sz[] = {0.85f, 1.0f, 1.25f, 1.5f};
            int k = 1;
            for (int i = 0; i < 4; i++)
                if (std::fabs(app.text - sz[i]) < 0.05f) k = i;
            if (ImGui::Combo("##text", &k, names, 4)) app.text = sz[k];
            heading("TUNING STEP WITH CTRL AND WHEEL");
            static const int steps[] = {10, 100, 500, 1000, 5000, 12500, 25000};
            for (int s : steps) {
                char b[20];
                if (s >= 1000) snprintf(b, sizeof(b), "%g kHz", s * 0.001);
                else snprintf(b, sizeof(b), "%d Hz", s);
                if (ImGui::RadioButton(b, app.step == s)) app.step = s;
                ImGui::SameLine();
            }
            ImGui::NewLine();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::Separator();
    ImGui::BeginDisabled(!input_ready(edit));
    if (ImGui::Button("Save", ImVec2(120 * S, 0))) {
        if (task >= 0) apply_task(edit, tasks[task]);
        no_mode_for_sound(edit);
        bool restart = !same_input(st, edit) || edit_hardware || engine_mode[edit.mode] != engine_mode[st.mode];
        if (st.center_mhz != edit.center_mhz && edit.source != RADIO_SOUND) edit.dial_hz = edit.center_mhz * 1e6;
        st = edit;
        if (edit_hardware && !copy_settings(scratch_dir(), config_dir(app.config), true)) problem = "The settings could not be written.";
        if (!save_settings()) problem = "The settings could not be written. Is the disk full?";
        if (problem.empty() && (restart || edit_was_running)) start_receiver();
        else {
            send_controls();
            send_filter();
            send_tune();
        }
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(100 * S, 0)) || !keep) {
        app = old;
        end_edit_unchanged();
        ImGui::CloseCurrentPopup();
    }
    question_window();
    ImGui::EndPopup();
}

// ------------------------------------------------- parameters of the original

struct Parameter {
    int number;
    std::string name;
    int value, normal, lo, hi;
};
static std::vector<Parameter> parameters;
static bool open_parameters = false;

static std::string parameter_file(const char *pre) { return config_dir(app.config) + "/" + pre + std::to_string(engine_mode[st.mode]) + ".txt"; }

static std::string help_text(int number)
{
    static std::map<int, std::string> all;
    if (all.empty()) {
        std::ifstream f(P(platform::program_folder() + "/help.lir"));
        std::string l;
        int n = 0;
        while (std::getline(f, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            int k = 0, e = 0;
            if (!l.empty() && l[0] == '[' && sscanf(l.c_str(), "[%d]%n", &k, &e) == 1 && e > 0) n = k, l = l.substr(e);
            for (auto &c : l)
                if ((unsigned char)c > 126) c = '?';
            // The lines are broken for a narrow screen. Join them.
            if (n) all[n] += l + (l.size() > 45 && l.back() != '.' && l.back() != ':' ? " " : "\n");
        }
        all[0] = "";
    }
    auto i = all.find(number);
    return i == all.end() ? "" : i->second;
}

static void read_parameters()
{
    parameters.clear();
    std::ifstream f(P(parameter_file("parameters_")));
    std::string l;
    while (std::getline(f, l)) {
        std::vector<std::string> v;
        std::istringstream s(l);
        std::string x;
        while (std::getline(s, x, '|')) v.push_back(x);
        if (v.size() == 6) parameters.push_back({atoi(v[0].c_str()), v[1], atoi(v[2].c_str()), atoi(v[3].c_str()), atoi(v[4].c_str()), atoi(v[5].c_str())});
    }
}

static void write_changes()
{
    std::string r;
    for (auto &p : parameters)
        if (p.value != p.normal) r += std::to_string(p.number) + " " + std::to_string(p.value) + "\n";
    write_file(parameter_file("expert_"), r);
}

static void parameter_window()
{
    static int chosen = 0;
    static char find[40];
    if (open_parameters) {
        open_parameters = false;
        read_parameters();
        find[0] = 0;
        chosen = 0;
        ImGui::OpenPopup("Parameters of Linrad");
    }
    center_next(860);
    if (!ImGui::BeginPopupModal("Parameters of Linrad", NULL, DIALOG)) return;
    if (parameters.empty()) {
        ImGui::TextWrapped("Start the receiver once. The parameters depend on the input and the mode.");
    } else {
        text_small("These values are for this configuration and this kind of mode (SSB, CW and DIG together, AM, FM). Linrad 2026 chooses the normal values "
                   "for your input. Changed values are used from the next start.");
        ImGui::SetNextItemWidth(240 * S);
        ImGui::InputTextWithHint("##find", "Search", find, sizeof(find));
        float h = std::min(440 * S, ImGui::GetMainViewport()->Size.y - 260 * S), w = ImGui::GetContentRegionAvail().x;
        ImGui::BeginChild("list", ImVec2(w * 0.58f, h), ImGuiChildFlags_Border);
        if (ImGui::BeginTable("p", 3, ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Parameter");
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 110 * S);
            ImGui::TableSetupColumn("Normal", ImGuiTableColumnFlags_WidthFixed, 70 * S);
            ImGui::TableHeadersRow();
            std::string q = find;
            for (auto &c : q) c = (char)tolower(c);
            for (int i = 0; i < (int)parameters.size(); i++) {
                auto &p = parameters[i];
                std::string n = p.name;
                for (auto &c : n) c = (char)tolower(c);
                if (n.find(q) == std::string::npos) continue;
                ImGui::PushID(i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (ImGui::Selectable(p.name.c_str(), chosen == i)) chosen = i;
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                if (p.value != p.normal) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(ImColor(COL_WARN)));
                bool ch = p.value != p.normal;
                if (ImGui::InputInt("##v", &p.value, 0, 0)) p.value = std::min(std::max(p.value, p.lo), p.hi);
                if (ImGui::IsItemActive() || ImGui::IsItemFocused()) chosen = i;
                if (ch) ImGui::PopStyleColor();
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%d", p.normal);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("help", ImVec2(0, h), ImGuiChildFlags_Border);
        auto &p = parameters[std::min(chosen, (int)parameters.size() - 1)];
        ImGui::TextWrapped("%s", p.name.c_str());
        ImGui::TextDisabled("From %d to %d, normally %d", p.lo, p.hi, p.normal);
        if (p.number == 0) ImGui::TextDisabled("In hundredths of a Hz: %d is %.2f Hz", p.value, 0.01 * p.value);
        if (p.value != p.normal && ImGui::Button("Use the normal value")) p.value = p.normal;
        ImGui::Separator();
        std::string t = help_text(201 + p.number);
        ImGui::TextWrapped("%s", t.empty() ? "The original Linrad has no explanation for this one." : t.c_str());
        ImGui::EndChild();
    }
    if (!parameters.empty()) {
        if (ImGui::Button("Save and start", ImVec2(140 * S, 0))) {
            write_changes();
            start_receiver();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("All normal", ImVec2(110 * S, 0)))
            for (auto &p : parameters) p.value = p.normal;
        ImGui::SameLine();
    }
    if (ImGui::Button("Cancel", ImVec2(100 * S, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// ----------------------------------------------------------------- diagnostics

static std::string without_paths(std::string t)
{
    // Keep names of files, remove where they are.
    std::string r, word;
    auto flush = [&]() {
        size_t p = word.find_last_of("/\\");
        bool path = p != std::string::npos && (word[0] == '/' || word.find(":\\") != std::string::npos || word.find("Users") != std::string::npos || word.find("home") != std::string::npos);
        r += path ? word.substr(p + 1) : word;
        word.clear();
    };
    if (!data_dir.empty())
        for (size_t p; (p = t.find(data_dir)) != std::string::npos;) t.replace(p, data_dir.size(), "(data)");
    for (char c : t) {
        if (c == ' ' || c == '\n' || c == '"') flush(), r += c;
        else word += c;
    }
    flush();
    return r;
}

// ------------------------------------------------------------ delay diagnostics

static bool show_delay = false;

struct DelayPart {
    const char *name;
    float ms;
    const char *explain;
};

static std::vector<DelayPart> delay_parts()
{
    std::vector<DelayPart> v;
    if (phase != RUNNING || !es) return v;
    static const char *name[LE_DELAY_PARTS] = {"Input", "First FFT", "Between the FFTs", "Second FFT", "Before the third FFT", "Third FFT",
                                               "Baseband", "Sound buffer", "Sound card"};
    static const char *explain[LE_DELAY_PARTS] = {
        "Input that has come but is not yet transformed.",
        "First transforms that wait to be used.",
        "Back transformed data that waits for the second FFT.",
        "Second transforms that wait to be used.",
        "Signal of the chosen frequency that waits for the third FFT.",
        "Third transforms that wait.",
        "Sound in the baseband, before the filters and the AGC are done.",
        "Sound made but not yet given to the output.",
        "Sound given to the sound card of the original output and not yet played."};
    for (int i = 0; i < LE_DELAY_PARTS; i++) v.push_back({name[i], es->d_part[i], explain[i]});
    if (!st.original_output) v.push_back({"Player", es->d_out_queue, "The buffer of the player in Linrad 2026 and of the driver."});
    return v;
}

static std::string delay_report()
{
    std::string r;
    char b[300];
    if (phase != RUNNING || !es) return "Delay: the receiver is not running\n";
    snprintf(b, sizeof(b), "Sound path: %s%s, output %d Hz\n", st.original_output ? "Steady" : "Quick", st.original_output ? "" : st.low_delay ? ", Low delay on" : ", Low delay off",
             es->d_out_rate);
    r += b;
    if (es->d_test == 3)
        snprintf(b, sizeof(b), "Delay measured: %.0f ms = engine %.0f + queue %.0f (match %.2f)\n", es->d_measured, es->d_engine, es->d_queue_avg, es->d_match);
    else if (es->d_test == 4) snprintf(b, sizeof(b), "Delay measured: test not found in the sound (match %.2f)\n", es->d_match);
    else if (es->d_test == 1 || es->d_test == 2) snprintf(b, sizeof(b), "Delay measured: the test is running\n");
    else snprintf(b, sizeof(b), "Delay measured: no test made\n");
    r += b;
    float sum = 0;
    for (auto &p : delay_parts()) {
        snprintf(b, sizeof(b), "  %-20s %6.0f ms\n", p.name, p.ms);
        r += b;
        sum += p.ms;
    }
    snprintf(b, sizeof(b), "  %-20s %6.0f ms\n", "Sum of the parts", sum);
    r += b;
    if (st.original_output) snprintf(b, sizeof(b), "Original output: %d buffers of %d frames\n", es->d_out_blocks, es->d_out_block);
    else {
        audio::Stats ps = audio::stats();
        snprintf(b, sizeof(b), "Player: buffer %.0f ms (held at %.0f, highest %.0f), driver %.0f ms, gaps %d, fell behind %d, skipped %d\n"
                               "  longest wait for the engine %.0f ms, callback %.2f ms average %.3f ms of %.1f ms, late %d, speed %.4f\n",
                 ps.buffer_ms, ps.target_ms, ps.buffer_max_ms, ps.driver_ms, ps.gaps, ps.overruns, ps.skips, ps.wait_ms, ps.callback_max_ms, ps.callback_avg_ms,
                 ps.period_ms, ps.late_callbacks, ps.speed);
    }
    r += b;
    return r;
}

static std::string diagnostics();
static void delay_window()
{
    if (!show_delay) return;
    ImGui::SetNextWindowSize(ImVec2(520 * S, 0), ImGuiCond_Appearing);
    if (!ImGui::Begin("Delay diagnostics", &show_delay, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }
    if (phase != RUNNING || !es) {
        ImGui::TextWrapped("Start the receiver to see the delay.");
        ImGui::End();
        return;
    }
    ImGui::Text("Sound path: %s%s", st.original_output ? "Steady" : "Quick", st.low_delay && !st.original_output ? ", Low delay" : "");
    ImGui::SameLine();
    ImGui::TextDisabled("  Settings > Sound");
    ImGui::Spacing();
    ImGui::TextDisabled("FROM THE INPUT TO THE LOUDSPEAKER");
    bool busy = es->d_test == 1 || es->d_test == 2;
    ImGui::BeginDisabled(busy);
    if (ImGui::Button(busy ? "Measuring..." : "Measure", ImVec2(130 * S, 0))) es->d_test = 1;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (busy) ImGui::TextUnformatted("You hear beeps for some seconds. The result comes some seconds later.");
    else if (es->d_test == 3) ImGui::Text("%.0f ms = engine %.0f + %s %.0f   (match %.2f)", es->d_measured, es->d_engine,
                                          st.original_output ? "sound card" : "player", es->d_queue_avg, es->d_match);
    else if (es->d_test == 4) ImGui::TextColored(ImColor(COL_WARN), "The beeps were not found in the sound (match %.2f)", es->d_match);
    else ImGui::TextDisabled("Not measured yet");
    text_small("Measure adds beeps that go on and off in a known pattern to the input, at the frequency you listen to, and finds the "
               "pattern in the sound when it is played. AGC and noise do not matter. Keep the volume up and the sound not muted. "
               "Not counted: the converters of the sound card and the USB, usually 10 to 40 ms together.");
    ImGui::Spacing();
    ImGui::TextDisabled("PARTS");
    float sum = 0;
    if (ImGui::BeginTable("parts", 2, ImGuiTableFlags_SizingStretchProp)) {
        for (auto &p : delay_parts()) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(p.name);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", p.explain);
            ImGui::TableNextColumn();
            ImGui::Text("%6.0f ms", p.ms);
            sum += p.ms;
        }
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("Sum");
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%6.0f ms", sum);
        ImGui::EndTable();
    }
    ImGui::Text("Least for the transforms %.0f ms, extra kept by Linrad %.0f ms", es->d_least, es->d_margin);
    ImGui::Text("Blocks: input %.0f, FFT1 %.0f, FFT2 %.0f, FFT3 %.0f ms", es->d_in_block, es->d_fft1, es->d_fft2, es->d_fft3);
    text_small("What waits in each place, as the original Linrad counts it, once a second. Hold the mouse on a part to see what it is. "
               "If the measured delay is much larger than the sum, the sound waits somewhere that is not counted.");
    ImGui::Spacing();
    ImGui::TextDisabled("SOUND PATH");
    if (st.original_output) ImGui::Text("Steady: %d buffers of %.0f ms", es->d_out_blocks, es->d_out_rate > 0 ? 1000.0f * es->d_out_block / es->d_out_rate : 0.0f);
    else ImGui::Text("Quick: buffer %.0f ms, driver %.0f ms, gaps %d", 1000 * audio::delay(), es->player_ms, audio::gaps());
    ImGui::Spacing();
    if (ImGui::Button("Copy report")) {
        ImGui::SetClipboardText(diagnostics().c_str());
        say("The report is copied. Paste it into a message.");
    }
    ImGui::SameLine();
    text_small("Copies this with the other diagnostics.");
    ImGui::End();
}

static std::string diagnostics()
{
    std::string r = "Linrad 2026 " LINRAD2026_VERSION ", built " __DATE__ "\n";
#ifdef _WIN32
    r += "System: Windows, 64 bit\n";
#else
    r += "System: Linux, 64 bit\n";
#endif
    char b[300];
    static const char *ph[] = {"stopped", "starting", "receiving", "stopping"};
    r += std::string("State: ") + ph[phase] + "\n";
    r += std::string("Input: ") + (st.source < 0 ? "not chosen" : source_title(st.source)) + "\n";
    if (uses_questions(st.source)) r += "Device: " + (st.device.empty() ? "none" : st.device) + "\n";
    else if (st.source == RECORDING) r += std::string("File: ") + (is_raw(st.wav) ? "Linrad recording" : st.wav_iq ? "WAV with I/Q" : "WAV with sound") + "\n";
    else if (st.source >= 0) r += "Device: " + st.in_name + (find_device(in_devices, st.in_name) < 0 ? " (not connected)" : "") + "\n";
    r += "Sound output: " + (st.out_name.empty() ? std::string("none") : st.out_name) + "\n";
    if (phase == RUNNING) {
        r += "Format: " + format_text(es->rate, es->iq != 0, es->rf_channels, es->bits) + "\n";
        snprintf(b, sizeof(b), "Input level: %.0f dB of full scale%s\nSpectrum: %d points of %.2f Hz\nProcessor: %.0f%%, blanker %.0f%%\nTuned from here: %s\n", es->input_db,
                 es->input_missing ? ", no data now" : "", es->bins, es->bin_hz, es->cpu_percent, es->blanker_percent, es->tunable ? "yes" : "no");
        r += b;
        r += delay_report();
        if (es->gain_step) r += "RF gain: " + std::to_string(es->gain_now) + " dB\n";
    }
    snprintf(b, sizeof(b), "Mode: %s, %.6f MHz, filter %.0f to %.0f Hz\nAGC %d (%d %d %d), noise filter %d, blanker %d (%.0f)\nSwap I and Q: %s\n", mode_name[st.mode],
             st.dial_hz * 1e-6, st.lo[st.mode], st.hi[st.mode], st.agc, st.attack, st.release, st.hang, st.noise, st.blanker, st.blanker_level,
             (st.source == RECORDING ? st.wav_swap : st.iq_swap) ? "yes" : "no");
    r += b;
    if (!app.config.empty()) {
        std::ifstream f(P(parameter_file("expert_")));
        std::string l;
        bool any = false;
        read_parameters();
        while (std::getline(f, l)) {
            int a = 0, v = 0;
            if (sscanf(l.c_str(), "%d %d", &a, &v) != 2) continue;
            for (auto &p : parameters)
                if (p.number == a) r += "Changed parameter: " + p.name + " = " + std::to_string(v) + "\n", any = true;
        }
        if (!any) r += "Changed parameters: none\n";
    }
    if (!last_problem.empty()) r += "Latest problem: " + without_paths(last_problem) + "\n";
    return r;
}

static void copy_diagnostics()
{
    ImGui::SetClipboardText(diagnostics().c_str());
    say("The diagnostics are copied. Paste them into a message.");
}

// ------------------------------------------------------------- other windows

static bool show_about = false, show_help = false, show_frequency = false;

static void other_windows()
{
    delay_window();
    static std::string text;
    static bool back = false;
    bool busy = ImGui::IsPopupOpen("Settings") || ImGui::IsPopupOpen("New receiver") || open_settings || open_wizard;
    if (!problem.empty() && !busy) {
        text = problem;
        last_problem = problem;
        problem.clear();
        back = can_go_back();
        ImGui::OpenPopup("The receiver is not running");
    }
    center_next(560);
    if (ImGui::BeginPopupModal("The receiver is not running", NULL, DIALOG)) {
        ImGui::TextWrapped("%s", text.c_str());
        ImGui::Separator();
        if (back) {
            ImGui::TextWrapped("The settings that worked the last time are still there.");
            if (ImGui::Button("Go back to them", ImVec2(160 * S, 0))) {
                ImGui::CloseCurrentPopup();
                go_back();
                start_receiver();
            }
            ImGui::Separator();
        }
        if (ImGui::Button("Settings", ImVec2(110 * S, 0))) {
            ImGui::CloseCurrentPopup();
            open_settings = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Try again", ImVec2(110 * S, 0))) {
            ImGui::CloseCurrentPopup();
            start_receiver();
        }
        ImGui::SameLine();
        if (ImGui::Button("Copy diagnostics")) copy_diagnostics();
        ImGui::SameLine();
        if (ImGui::Button("Close", ImVec2(90 * S, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (show_frequency) ImGui::OpenPopup("Frequency");
    center_next(320);
    if (ImGui::BeginPopupModal("Frequency", NULL, DIALOG)) {
        static char b[40];
        if (show_frequency) {
            show_frequency = false;
            b[0] = 0;
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(170 * S);
        bool enter = ImGui::InputTextWithHint("MHz", "144.300", b, sizeof(b), ImGuiInputTextFlags_EnterReturnsTrue);
        for (char *c = b; *c; c++)
            if (*c == ',') *c = '.';
        double f = atof(b) * 1e6;
        bool ok = f > 0 && phase == RUNNING && (tunable() || (f >= band_low() && f <= band_low() + band_span()));
        if (b[0] && f > 0 && !ok) ImGui::TextColored(ImColor(COL_WARN), "Not in the band that is received.");
        else ImGui::TextDisabled("%s", " ");
        ImGui::BeginDisabled(!ok);
        if (ImGui::Button("Tune", ImVec2(90 * S, 0)) || (enter && ok)) {
            tune(f);
            save_settings();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(90 * S, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (show_about) ImGui::OpenPopup("About Linrad 2026"), show_about = false;
    center_next(520);
    if (ImGui::BeginPopupModal("About Linrad 2026", NULL, DIALOG)) {
        ImGui::TextWrapped("The receiver is Linrad by Leif \xC3\x85" "sbrink, SM5BSZ. Its signal processing is unchanged.");
        ImGui::TextWrapped("This interface and the noise filter are by TA2NC, written with the help of Claude, an AI assistant by Anthropic.");
        ImGui::TextWrapped("MIT license. The interface uses Dear ImGui, GLFW and the font Roboto. See the files that come with the program.");
        ImGui::TextDisabled("Version " LINRAD2026_VERSION ", github.com/gobris/linrad-2026");
        ImGui::Separator();
        if (ImGui::Button("Close", ImVec2(100 * S, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (show_help) ImGui::OpenPopup("Help"), show_help = false;
    center_next(680);
    if (ImGui::BeginPopupModal("Help", NULL, DIALOG)) {
        static const char *mouse[][2] = {{"Click", "Listen to that frequency"},
                                         {"Right button", "More choices for that frequency"},
                                         {"Wheel", "Zoom in and out"},
                                         {"Ctrl and wheel", "Tune in steps"},
                                         {"Drag", "Move the band sideways"},
                                         {"Drag the blue field", "Tune. With the sound of a radio: move the filter"},
                                         {"Drag its edges", "Change the filter"},
                                         {"Drag the top of the scale", "Divide spectrum and waterfall"},
                                         {"Wheel on a digit", "Change that digit of the frequency"},
                                         {NULL, NULL}};
        static const char *keys[][2] = {{"Space", "Start and stop"}, {"F", "Type a frequency"},  {"Left, right", "Tune in steps"},
                                        {"M", "Mute"},               {"F1", "This help"},        {"Tab and arrows", "Move between buttons. Space presses them"},
                                        {NULL, NULL}};
        static const char *controls[][2] = {
            {"DIG", "For WSJT-X and similar programs. Flat and with constant gain, no noise filter and no blanker"},
            {"AGC", "Automatic gain. Strong and weak stations get the same volume"},
            {"Hiss", "Lowers steady background noise"},
            {"SMPS/LED", "Also removes mains noise of power supplies and lamps, and steady tones"},
            {"Pulse blanker", "Removes short pulses from ignitions and electric fences before the filter"},
            {"Input level", "The strongest sample. Keep it between -50 and -6 dB. At 0 dB the input is overloaded"},
            {"Signal over noise", "Level in the filter compared with the noise around it"},
            {"RF gain", "Gain in the receiver itself. Just enough to make the noise rise when the antenna is connected"},
            {NULL, NULL}};
        ImGui::BeginChild("h", ImVec2(0, std::min(480 * S, ImGui::GetMainViewport()->Size.y - 120 * S)));
        auto part = [](const char *t, const char *(*r)[2]) {
            heading(t);
            if (ImGui::BeginTable(t, 2)) {
                ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthFixed, 190 * S);
                for (int i = 0; r[i][0]; i++) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(r[i][0]);
                    ImGui::TableNextColumn();
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(ImColor(COL_DIM)));
                    ImGui::TextWrapped("%s", r[i][1]);
                    ImGui::PopStyleColor();
                }
                ImGui::EndTable();
            }
        };
        part("MOUSE IN THE SPECTRUM", mouse);
        part("KEYBOARD", keys);
        part("WORDS", controls);
        ImGui::EndChild();
        if (ImGui::Button("Close", ImVec2(100 * S, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
