// Start the standalone relay only when NotProton loads this plugin.
#define _DARWIN_C_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <mach/machine.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static void start_bridge(void) __attribute__((constructor));
static void start_bridge(void)
{
    const char *enabled = getenv("DISCORD_RPC_PLUGIN");
    const char *root = getenv("CX_ROOT");
    const char *prefix = getenv("WINEPREFIX");
    if (!enabled || strcmp(enabled, "1") || !root || root[0] != '/' ||
        !prefix || prefix[0] != '/') return;

    char executable[PATH_MAX];
    uint32_t size = sizeof(executable);
    if (_NSGetExecutablePath(executable, &size)) return;
    const char *name = strrchr(executable, '/');
    if (!name || strcmp(name, "/wine")) return;

    Dl_info info;
    if (!dladdr((const void *)start_bridge, &info)) return;
    const char *slash = strrchr(info.dli_fname, '/');
    if (!slash || info.dli_fname[0] != '/') return;
    int length = (int)(slash - info.dli_fname);

#ifdef __arm64__
    const char *loader_suffix = "/lib/wine/aarch64-unix/wine.app/Contents/MacOS/wine";
#else
    const char *loader_suffix = "/lib/wine/x86_64-unix/wine";
#endif
    char host[PATH_MAX], helper[PATH_MAX], loader[PATH_MAX], parent[32];
    if (snprintf(host, sizeof(host), "%.*s/host", length, info.dli_fname) >= (int)sizeof(host) ||
        snprintf(helper, sizeof(helper), "%.*s/notproton-discord.exe", length, info.dli_fname) >= (int)sizeof(helper) ||
        snprintf(loader, sizeof(loader), "%s%s", root, loader_suffix) >= (int)sizeof(loader) ||
        access(host, X_OK) || access(helper, R_OK) || access(loader, X_OK)) return;

    size_t count = 0;
    while (environ[count]) ++count;
    char **env = calloc(count + 1, sizeof(*env));
    if (!env) return;
    size_t kept = 0;
    for (size_t i = 0; i < count; ++i) {
        const char *entry = environ[i];
        if (!strncmp(entry, "DYLD_", 5) ||
            !strncmp(entry, "STEAM_DYLD_", 11) ||
            !strncmp(entry, "NOTPROTON_PLUGIN_", 17) ||
            !strncmp(entry, "NOTPROTON_OVERLAY_", 18) ||
            !strncmp(entry, "NOTPROTON_GAME_LOADER=", 22) ||
            !strncmp(entry, "DISCORD_RPC_PLUGIN=", sizeof("DISCORD_RPC_PLUGIN=") - 1) ||
            !strncmp(entry, "NOTPROTON_FEATURE_DYLIBS=", 25) ||
            !strncmp(entry, "WINELOADER=", 11) ||
            !strncmp(entry, "WINEDLLPATH=", 12)) continue;
        env[kept++] = environ[i];
    }

    snprintf(parent, sizeof(parent), "%ld", (long)getpid());
    char *argv[] = {host, parent, loader, helper, NULL};
    pid_t child;
    posix_spawnattr_t attributes;
    int error = posix_spawnattr_init(&attributes);
    if (!error) {
        // Do not inherit Steam's preference for the relay's x86_64 slice.
        // The ARM64 relay must apply CrossArch's 4K-page spawn setting.
#ifdef __arm64__
        cpu_type_t architecture = CPU_TYPE_ARM64;
        error = posix_spawnattr_setbinpref_np(&attributes, 1, &architecture, NULL);
#endif
        if (!error) error = posix_spawn(&child, host, NULL, &attributes, argv, env);
        posix_spawnattr_destroy(&attributes);
    }
    free(env);
    if (!error) unsetenv("DISCORD_RPC_PLUGIN");
    else fprintf(stderr, "NotProton Discord: could not start bridge: %s\n", strerror(error));
}
