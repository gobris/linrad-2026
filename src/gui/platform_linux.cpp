// Part of Linrad 2026, MIT license.
#ifndef _WIN32
#include "platform.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t engine = 0;
static ENGINE_SHARED *shared = NULL;
static char shared_name[80];

std::string platform::program_folder()
{
    char s[4096];
    ssize_t n = readlink("/proc/self/exe", s, sizeof(s) - 1);
    if (n <= 0) return ".";
    s[n] = 0;
    std::string p = s;
    return p.substr(0, p.find_last_of('/'));
}

void platform::run_steadily() {}

void platform::make_folder(const std::string &f) { if (mkdir(f.c_str(), 0755) != 0) return; }

std::string platform::data_folder()
{
    const char *d = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
    std::string s = d ? d : std::string(h ? h : ".") + "/.local/share";
    if (!d && h) make_folder(std::string(h) + "/.local"), make_folder(s);
    s += "/linrad-2026";
    make_folder(s);
    make_folder(s + "/recordings");
    make_folder(s + "/configs");
    return s;
}

ENGINE_SHARED *platform::create_shared()
{
    static int number = 0;
    close_shared();
    sprintf(shared_name, "/linrad2026-%d-%d", (int)getpid(), ++number);
    int fd = shm_open(shared_name, O_CREAT | O_RDWR | O_EXCL, 0600);
    if (fd < 0) return NULL;
    if (ftruncate(fd, sizeof(ENGINE_SHARED)) != 0) { close(fd); return NULL; }
    void *p = mmap(NULL, sizeof(ENGINE_SHARED), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return NULL;
    shared = (ENGINE_SHARED *)p;
    shared->magic = LE_MAGIC;
    shared->version = LE_VERSION;
    return shared;
}

void platform::close_shared()
{
    if (!shared) return;
    munmap(shared, sizeof(ENGINE_SHARED));
    shm_unlink(shared_name);
    shared = NULL;
}

bool platform::start_engine(std::string &error, const std::string &cwd)
{
    std::string exe = program_folder() + "/linrad-engine";
    if (access(exe.c_str(), X_OK) != 0) {
        error = "The file " + exe + " is missing.";
        return false;
    }
    pid_t p = fork();
    if (p == 0) {
        if (chdir(cwd.c_str()) != 0) _exit(3);
        int in = open("/dev/null", O_RDONLY), out = open("engine.log", O_CREAT | O_TRUNC | O_WRONLY, 0644);
        dup2(in, 0);
        dup2(out, 1);
        dup2(out, 2);
        execl(exe.c_str(), "linrad-engine", "--engine", shared_name, (char *)NULL);
        _exit(3);
    }
    if (p < 0) { error = "The engine could not be started."; return false; }
    engine = p;
    return true;
}

bool platform::engine_running()
{
    if (engine <= 0) return false;
    if (waitpid(engine, NULL, WNOHANG) == 0) return true;
    engine = 0;
    return false;
}

void platform::kill_engine()
{
    if (engine <= 0) return;
    kill(engine, SIGKILL);
    waitpid(engine, NULL, 0);
    engine = 0;
}

std::vector<std::string> platform::sound_devices(bool) { return {}; }

std::string platform::choose_wav_file(void *)
{
    FILE *p = popen("zenity --file-selection --title='Open recording' --file-filter='Recordings | *.wav *.WAV *.raw' 2>/dev/null", "r");
    if (!p) return "";
    char s[4096] = "";
    if (!fgets(s, sizeof(s), p)) s[0] = 0;
    pclose(p);
    s[strcspn(s, "\n")] = 0;
    return s;
}

std::string platform::engine_path(const std::string &s) { return s; }

void platform::open_folder(const std::string &f)
{
    if (fork() == 0) {
        execlp("xdg-open", "xdg-open", f.c_str(), (char *)NULL);
        _exit(1);
    }
}
#endif
