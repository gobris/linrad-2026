// Part of Linrad 2026, MIT license.
#ifdef _WIN32
#include "platform.h"
#include <windows.h>
#include <mmsystem.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cstdio>
#include <cstring>

static HANDLE mapping = NULL, engine = NULL, job = NULL;
static ENGINE_SHARED *shared = NULL;
static char shared_name[80];

static std::string narrow(const wchar_t *w, unsigned cp)
{
    char s[2048] = "";
    WideCharToMultiByte(cp, 0, w, -1, s, sizeof(s) - 1, NULL, NULL);
    return s;
}
static std::wstring widen(const std::string &s)
{
    wchar_t w[2048] = L"";
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w, 2047);
    return w;
}

std::string platform::program_folder()
{
    wchar_t w[MAX_PATH + 2] = L"";
    GetModuleFileNameW(NULL, w, MAX_PATH);
    std::string s = narrow(w, CP_UTF8);
    return s.substr(0, s.find_last_of('\\'));
}

void platform::make_folder(const std::string &f) { CreateDirectoryW(widen(f).c_str(), NULL); }

std::string platform::data_folder()
{
    wchar_t w[MAX_PATH + 2] = L"";
    SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, w);
    std::string s = narrow(w, CP_UTF8) + "\\Linrad 2026 data";
    make_folder(s);
    make_folder(s + "\\recordings");
    make_folder(s + "\\configs");
    return s;
}

ENGINE_SHARED *platform::create_shared()
{
    static int number = 0;
    close_shared();
    sprintf(shared_name, "Linrad2026-%lu-%d", GetCurrentProcessId(), ++number);
    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(ENGINE_SHARED), shared_name);
    if (!mapping) return NULL;
    shared = (ENGINE_SHARED *)MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(ENGINE_SHARED));
    if (shared) {
        shared->magic = LE_MAGIC;
        shared->version = LE_VERSION;
    }
    return shared;
}

void platform::close_shared()
{
    if (shared) UnmapViewOfFile(shared);
    if (mapping) CloseHandle(mapping);
    shared = NULL;
    mapping = NULL;
}

bool platform::start_engine(std::string &error, const std::string &folder)
{
    std::wstring exe = widen(program_folder() + "\\linrad-engine.exe");
    std::wstring cmd = L"\"" + exe + L"\" --engine " + widen(shared_name);
    std::wstring cwd = widen(folder);
    // The engine ends together with this program, whatever happens.
    if (!job) {
        job = CreateJobObjectW(NULL, NULL);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
        memset(&li, 0, sizeof(li));
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
    }
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    std::vector<wchar_t> line(cmd.begin(), cmd.end());
    line.push_back(0);
    if (!CreateProcessW(exe.c_str(), line.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, cwd.c_str(), &si, &pi)) {
        error = "linrad-engine.exe could not be started (Windows error " + std::to_string(GetLastError()) +
                "). Install Linrad 2026 again.";
        return false;
    }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    CloseHandle(pi.hThread);
    if (engine) CloseHandle(engine);
    engine = pi.hProcess;
    return true;
}

bool platform::engine_running() { return engine && WaitForSingleObject(engine, 0) == WAIT_TIMEOUT; }

void platform::kill_engine()
{
    if (!engine) return;
    if (engine_running()) {
        TerminateProcess(engine, 1);
        WaitForSingleObject(engine, 2000);
    }
    CloseHandle(engine);
    engine = NULL;
}

std::vector<std::string> platform::sound_devices(bool output)
{
    std::vector<std::string> v;
    UINT n = output ? waveOutGetNumDevs() : waveInGetNumDevs();
    for (UINT i = 0; i < n; i++) {
        WAVEINCAPSW ic;
        WAVEOUTCAPSW oc;
        memset(&ic, 0, sizeof(ic));
        memset(&oc, 0, sizeof(oc));
        if (output) waveOutGetDevCapsW(i, &oc, sizeof(oc));
        else waveInGetDevCapsW(i, &ic, sizeof(ic));
        v.push_back(narrow(output ? oc.szPname : ic.szPname, CP_UTF8));
    }
    return v;
}

std::string platform::choose_wav_file(void *window)
{
    wchar_t file[1024] = L"";
    OPENFILENAMEW o;
    memset(&o, 0, sizeof(o));
    o.lStructSize = sizeof(o);
    o.hwndOwner = (HWND)window;
    o.lpstrFilter = L"Recordings\0*.wav;*.raw\0All files\0*.*\0";
    o.lpstrFile = file;
    o.nMaxFile = 1000;
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&o)) return "";
    // The engine opens files by their name in the Windows code page. The
    // short name works for letters that are not in it.
    wchar_t s[1024];
    BOOL bad = FALSE;
    char a[1024];
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, file, -1, a, 1023, NULL, &bad);
    if (bad && GetShortPathNameW(file, s, 1000) > 0) return narrow(s, CP_UTF8);
    return narrow(file, CP_UTF8);
}

std::string platform::engine_path(const std::string &s) { return narrow(widen(s).c_str(), CP_ACP); }

void platform::open_folder(const std::string &f)
{
    ShellExecuteW(NULL, L"open", widen(f).c_str(), NULL, NULL, SW_SHOWNORMAL);
}
// Windows slows down programs it thinks are in the background, to save
// power. The player must not be. See also engine_no_throttling() in the engine.
void platform::run_steadily()
{
    struct Throttling {
        ULONG Version, ControlMask, StateMask;
    } t = {1, 1 | 4, 0}; // EXECUTION_SPEED and IGNORE_TIMER_RESOLUTION off
    typedef BOOL(WINAPI * SetInfo)(HANDLE, int, LPVOID, DWORD);
    HMODULE k = GetModuleHandleA("kernel32.dll");
    SetInfo f = k ? (SetInfo)(void *)GetProcAddress(k, "SetProcessInformation") : NULL;
    if (f) f(GetCurrentProcess(), 4, &t, sizeof(t)); // ProcessPowerThrottling
    timeBeginPeriod(1);
}
#endif
