// Linux supervisor with independent Nickel recovery and panel clearing.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

// Identify each process by both PID and /proc start time before sending signals.
static pid_t owners[2];
static unsigned long long births[2];
static unsigned long long birth(pid_t pid) {
    char name[64], line[1024], *save = NULL;
    snprintf(name, sizeof(name), "/proc/%ld/stat", (long)pid);
    FILE *f = fopen(name, "r");
    if (!f) return 0;
    char *result = fgets(line, sizeof(line), f);
    fclose(f);
    if (!result) return 0;
    char *end = strrchr(line, ')');
    if (!end) return 0;
    char *token = strtok_r(end + 1, " ", &save);
    for (int field = 3; token && field < 22; ++field) token = strtok_r(NULL, " ", &save);
    return token ? strtoull(token, NULL, 10) : 0;
}
static int find_owner(int index, const char *variable, const char *expected) {
    const char *text = getenv(variable);
    if (!text || !*text) return 0;
    char *end;
    long id = strtol(text, &end, 10);
    if (*end || id < 2 || id > 4194304) return -1;
    char path[64], exe[512];
    snprintf(path, sizeof(path), "/proc/%ld/exe", id);
    ssize_t n = readlink(path, exe, sizeof(exe) - 1);
    if (n <= 0) return -1;
    exe[n] = 0;
#ifdef GUARD_TEST
    expected = "sleep";
#endif
    char *base = strrchr(exe, '/');
    if (strcmp(base ? base + 1 : exe, expected)) return -1;
    owners[index] = (pid_t)id;
    births[index] = birth(owners[index]);
    return births[index] ? 0 : -1;
}
static int owner_signal(int index, int sig) {
    if (!owners[index]) return 0;
    if (birth(owners[index]) != births[index]) return -1;
    return kill(owners[index], sig);
}
static void resume_owners(void) {
    // Resume Nickel first, then its watchdog.
    for (int i = 0; i < 2; ++i) owner_signal(i, SIGCONT);
}

#ifndef GUARD_TEST
#include <fbink.h>
static FBInkConfig config;
static FBInkState state;
static int fb;
static unsigned char *snapshot;
static size_t bytes;

static int capture(void) {
    config.is_quiet = true;
    config.is_flashing = true;
    config.wfm_mode = WFM_GC16;
    fb = fbink_open();
    if (fb < 0 || fbink_init(fb, &config) < 0)
        return -1;
    fbink_get_state(&config, &state);
    fprintf(stderr, "FBInk model %u, %ux%u, %u bpp, rotation %u\n", state.device_id, state.screen_width,
            state.screen_height, state.bpp, state.current_rota);
    if (state.device_id != DEVICE_KOBO_CLARA_BW || !state.is_mtk || state.is_tolino ||
        state.screen_width != 1072 || state.screen_height != 1448 || state.bpp != 32 ||
        fbink_rota_native_to_canonical(state.current_rota) != 0 || state.scanline_stride < 1072 * 4 ||
        state.scanline_stride > 8192)
        return -1;
    size_t mapped = 0;
    unsigned char *pixels = fbink_get_fb_pointer(fb, &mapped);
    bytes = state.scanline_stride * state.screen_height;
    if (!pixels || mapped < bytes || !(snapshot = malloc(bytes)))
        return -1;
    memcpy(snapshot, pixels, bytes);
    return 0;
}

static int restore(void) {
    // Never write a snapshot back to a differently configured panel.
    if (fbink_reinit(fb, &config) < 0)
        return -1;
    FBInkState current;
    fbink_get_state(&config, &current);
    size_t mapped = 0;
    unsigned char *pixels = fbink_get_fb_pointer(fb, &mapped);
    if (!pixels || mapped < bytes || current.screen_width != state.screen_width ||
        current.screen_height != state.screen_height || current.bpp != state.bpp ||
        current.scanline_stride != state.scanline_stride || current.current_rota != state.current_rota)
        return -1;
    memcpy(pixels, snapshot, bytes);
    int rc = fbink_refresh(fb, 0, 0, 0, 0, &config);
    fbink_close(fb);
    free(snapshot);
    return rc;
}
static int panel_refresh(void) { return fbink_refresh(fb, 0, 0, 0, 0, &config); }
static int white_screen(void) {
    size_t mapped = 0;
    unsigned char *pixels = fbink_get_fb_pointer(fb, &mapped);
    if (!pixels || mapped < bytes) return -1;
    // Complete a black-to-white transition before Qt redraws the board.
    // Waiting prevents the MTK update queue from coalescing both images.
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        pixels[i] = pixels[i + 1] = pixels[i + 2] = 0;
        pixels[i + 3] = 255;
    }
    if (panel_refresh() < 0) return -1;
    if (state.unreliable_wait_for || fbink_wait_for_complete(fb, LAST_MARKER) < 0) usleep(700000);
    memset(pixels, 255, bytes);
    if (panel_refresh() < 0) return -1;
    if (state.unreliable_wait_for || fbink_wait_for_complete(fb, LAST_MARKER) < 0) usleep(700000);
    return 0;
}
#define TIMEOUT_MS 30000
#define RESCUE_TIMEOUT_MS 45000
#else
static int capture(void) { return 0; }
static int panel_refresh(void) { puts("refreshed"); return 0; }
static int white_screen(void) { return 0; }
static int restore(void) {
    puts("restored");
    return 0;
}
#define TIMEOUT_MS 800
#define RESCUE_TIMEOUT_MS 5000
#endif

static volatile sig_atomic_t stopping;
static void stop(int sig) { stopping = sig; }

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    if (find_owner(0, "KOBOCHESS_NICKEL_PID", "nickel") < 0 ||
        find_owner(1, "KOBOCHESS_SICKEL_PID", "sickel") < 0) return 2;
#ifndef GUARD_TEST
    if (!owners[0]) { fputs("No verified Nickel process\n", stderr); return 2; }
#endif
    struct sigaction action = {.sa_handler = stop};
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);
    sigaction(SIGINT, &action, NULL);
    int pipefd[2], display[2];
    if (pipe(pipefd) < 0 || pipe(display) < 0)
        return 2;
#ifndef GUARD_TEST
    usleep(450000); // Allow the NickelMenu popup to close.
#endif
    if (stopping || capture() < 0) {
        fputs("Panel unavailable or unsupported, aborting\n", stderr);
        return 2;
    }
    // An independent process restores the panel and resumes Nickel if this
    // supervisor is killed or stops responding. Keep the launch lock until
    // recovery finishes so a second launch cannot race with panel restoration.
    int rescue[2];
    if (pipe(rescue) < 0) return 2;
    pid_t supervisor = getpid();
    pid_t recovery = fork();
    if (recovery < 0) return 2;
    if (!recovery) {
        setsid();
        signal(SIGTERM, SIG_IGN);
        signal(SIGHUP, SIG_IGN);
        signal(SIGINT, SIG_IGN);
        close(pipefd[0]);
        close(pipefd[1]);
        close(display[0]);
        close(display[1]);
        close(rescue[1]);
        struct pollfd watch = {.fd = rescue[0], .events = POLLIN};
        for (;;) {
            int rc = poll(&watch, 1, RESCUE_TIMEOUT_MS);
            char msg;
            if (rc > 0 && read(rescue[0], &msg, 1) == 1) {
                if (msg == 'D') _exit(0);
                continue;
            }
            // PDEATHSIG terminates the GUI when its supervisor disappears.
            if (getppid() == supervisor) kill(supervisor, SIGKILL);
            usleep(1200000);
            restore();
            resume_owners();
            _exit(0);
        }
    }
    close(rescue[0]);
    // Stop sickel before Nickel so it cannot treat the paused UI as a hang.
    if (owner_signal(1, SIGSTOP) < 0 || owner_signal(0, SIGSTOP) < 0 || white_screen() < 0) {
        resume_owners();
        write(rescue[1], "D", 1);
        close(rescue[1]);
        waitpid(recovery, NULL, 0);
        return 2;
    }
    pid_t parent = getpid(), child = fork();
    if (child < 0)
        return 2;
    if (!child) {
        close(rescue[1]);
        close(display[1]);
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) < 0 || getppid() != parent)
            _exit(126);
        close(pipefd[0]);
        char number[24];
        snprintf(number, sizeof(number), "%d", pipefd[1]);
        if (setenv("KOBOCHESS_HEARTBEAT", number, 1))
            _exit(126);
        snprintf(number, sizeof(number), "%d", display[0]);
        if (setenv("KOBOCHESS_DISPLAY_REPLY", number, 1)) _exit(126);
        execl("./kobochess", "./kobochess", (char *)NULL);
        _exit(127);
    }
    close(pipefd[1]);
    close(display[0]);
    struct pollfd watch = {.fd = pipefd[0], .events = POLLIN};
    while (!stopping) {
        int rc = poll(&watch, 1, TIMEOUT_MS);
        if (rc < 0 && errno == EINTR)
            continue;
        if (rc <= 0) {
            fputs("No GUI heartbeat\n", stderr);
            stopping = 1;
            break;
        }
        char buf[64];
        ssize_t received = read(pipefd[0], buf, sizeof(buf));
        if (received <= 0)
            break;
        for (ssize_t i = 0; i < received; ++i) {
            if (buf[i] == 'F') {
                if (white_screen() < 0 || write(display[1], "C", 1) != 1) stopping = 1;
            } else if (buf[i] == 'R') panel_refresh();
        }
        if (write(rescue[1], ".", 1) != 1) { stopping = 1; break; }
    }
    close(pipefd[0]);
    close(display[1]);
    int status;
    if (stopping)
        kill(child, SIGTERM);
    for (int i = 0;; ++i) {
        if (i == 20)
            kill(child, SIGKILL);
        int rc = waitpid(child, &status, i < 20 ? WNOHANG : 0);
        if (rc == child)
            break;
        if (rc < 0 && errno != EINTR)
            return 3;
        usleep(50000);
    }
    int restored = restore();
    resume_owners();
    write(rescue[1], "D", 1);
    close(rescue[1]);
    waitpid(recovery, NULL, 0);
    if (restored < 0) {
        fputs("Panel restore failed\n", stderr);
        return 4;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
