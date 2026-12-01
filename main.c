#define _CRT_SECURE_NO_WARNINGS
#define SDL_MAIN_HANDLED

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

#if __GNUC__
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#define _EnterCriticalSection(x)
#define EnterCriticalSection(x)
#define ExitCriticalSection()
#endif

#include "psx/types.h"
#include "psx/libetc.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"
#include "psx/libspu.h"
#include "psx/libcd.h"
#include "psx/libapi.h"
#include "psx/strings.h"
#include "psx/inline_c.h"
#include "platform/native_assets.h"
#include "platform/native_bigfile.h"
#include "platform/native_log.h"
#include "platform/native_perf.h"
#include "platform/native_replay_scheduler.h"
#include "platform/native_savestate.h"
#include "platform/native_mods.h"
#include "platform/native_netplay.h"

#if !defined(__GNUC__) || defined(__LP64__)
#undef _Static_assert
#define _Static_assert(...)
#ifndef __GNUC__
#define __attribute__(x)
#endif
#endif

#define RECT RECT16
typedef enum
{
        PAD_ID_MOUSE = 0x1,
        PAD_ID_NEGCON = 0x2,
        PAD_ID_IRQ10_GUN = 0x3,
        PAD_ID_DIGITAL = 0x4,
        PAD_ID_ANALOG_STICK = 0x5,
        PAD_ID_GUNCON = 0x6,
        PAD_ID_ANALOG = 0x7,
        PAD_ID_MULTITAP = 0x8,
        PAD_ID_JOGCON = 0xe,
        PAD_ID_CONFIG_MODE = 0xf,
        PAD_ID_NONE = 0xf
} PadTypeID;

#include "platform.h"

#include "game_includes.h"

#include "game/zGlobal_RDATA.c"
#include "game/zGlobal_DATA.c"
#include "game/zGlobal_SDATA.c"

#undef RECT

#include "platform/native_assets.c"
#include "platform/native_bigfile.c"
#include "platform/native_audio.c"
#include "platform/native_memory.c"
#include "platform/native_checkpoint.c"
#include "platform/native_checkpoint_file.c"
#include "platform/native_cd.c"
#include "platform/native_gpu.c"
#include "platform/native_gte_core.c"
#include "platform/native_glad.c"
#include "platform/native_input.c"
#include "platform/native_inline_c.c"
#include "platform/native_libapi.c"
#include "platform/native_libetc.c"
#include "platform/native_libgte.c"
#include "platform/native_libgpu.c"
#include "platform/native_libpad.c"
#include "platform/native_libspu.c"
#include "platform/native_log.c"
#include "platform/native_memcard.c"
#include "platform/native_perf.c"
#include "platform/native_platform.c"
#include "platform/native_replay_scheduler.c"
#include "platform/native_renderer.c"
#include "platform/native_savestate.c"
#include "platform/native_state.c"
#include "platform/native_str.c"
#include "platform/native_mods.c"
#include "platform/native_netplay.c"
#include "platform/native_config.c"
#ifdef CTR_NATIVE_DEV_HUD_EDITOR
#include "platform/native_hud_editor.c"
#endif

#ifndef CC
#if __GNUC__
#if _WIN32
#ifndef __clang__
#define CC "MINGW-GCC"
#else
#define CC "MINGW-CLANG"
#endif
#else
#ifndef __clang__
#define CC "GCC"
#else
#define CC "CLANG"
#endif
#endif
#elif defined(_MSC_VER)
#define CC "MSVC"
#else
#define CC "Unknown"
#endif
#endif

#ifndef CTR_NATIVE_VERSION
#define CTR_NATIVE_VERSION "0.0.0-dev"
#endif

#ifndef CTR_NATIVE_BUILD_ID
#define CTR_NATIVE_BUILD_ID "unknown"
#endif

static int NativeConsole_ShouldPauseOnError(void)
{
#if defined(_WIN32)
        DWORD consoleProcesses[2];
        DWORD consoleProcessCount;

        if (GetConsoleWindow() == NULL)
                return 0;

        consoleProcessCount = GetConsoleProcessList(consoleProcesses, (DWORD)(sizeof(consoleProcesses) / sizeof(consoleProcesses[0])));
        return (consoleProcessCount == 1) && (consoleProcesses[0] == GetCurrentProcessId());
#else
        return 0;
#endif
}

static int NativeConsole_Return(int result)
{
        if ((result != 0) && NativeConsole_ShouldPauseOnError())
        {
                fflush(stdout);
                fflush(stderr);
                fprintf(stderr, "\n[CTR Native] Press Enter to close this window...");
                fflush(stderr);

                while (getchar() != '\n' && !feof(stdin))
                {
                }
        }

        return result;
}

// TODO(aalhendi): just make an argparser?
static int NativeArg_IsVersion(const char *arg)
{
        return (arg != NULL) && ((strcmp(arg, "--version") == 0) || (strcmp(arg, "-v") == 0));
}

struct NativeNetplayArgs
{
        int  enable;
        int  isHost;
        char connectAddress[64];
        u16  port;
        char playerName[32];
        int  playerCount;
        char interfaceName[32];
};

internal void NativeArg_DefaultNetplayArgs(struct NativeNetplayArgs *args)
{
        args->enable = 0;
        args->isHost = 0;
        memset(args->connectAddress, 0, sizeof(args->connectAddress));
        args->port = NETPLAY_DEFAULT_PORT;
        memset(args->playerName, 0, sizeof(args->playerName));
        args->playerCount = 2;
        memset(args->interfaceName, 0, sizeof(args->interfaceName));
        snprintf(args->playerName, sizeof(args->playerName) - 1, "Player");
}

#if !defined(_WIN32)
#include <signal.h>
#include <execinfo.h>
#include <time.h>

static void ctr_crash_handler(int sig)
{
        void *callstack[128];
        int frames = backtrace(callstack, 128);
        char **strs = backtrace_symbols(callstack, frames);
        FILE *f = NULL;
        const char *home = getenv("HOME");
        if (home && home[0]) {
                char path[512];
                snprintf(path, sizeof(path), "%s/Library/Logs/CTR Native/ctr_crash.log", home);
                f = fopen(path, "a");
        }
        if (!f) f = fopen("/tmp/ctr_crash.log", "a");
        if (!f) f = stderr;
        fprintf(f, "\n==== CRASH at unix time %ld ====\nCRASH SIGNAL %d (%s)\n", (long)time(NULL), sig, strsignal(sig));
        fprintf(stderr, "\n[CTR NATIVE CRASH] SIGNAL %d (%s)\n", sig, strsignal(sig));
        for (int i = 0; i < frames; i++) {
                fprintf(f, "%s\n", strs[i]);
                fprintf(stderr, "  %s\n", strs[i]);
        }
        fflush(f);
        fflush(stderr);
        if (f != stderr) fclose(f);
        signal(sig, SIG_DFL);
        raise(sig);
}
#endif

int main(int argc, char *argv[])
{
#if !defined(_WIN32)
        signal(SIGSEGV, ctr_crash_handler);
        signal(SIGBUS, ctr_crash_handler);
        signal(SIGABRT, ctr_crash_handler);
        signal(SIGILL, ctr_crash_handler);
        signal(SIGFPE, ctr_crash_handler);
#endif
        struct NativeNetplayArgs netplayArgs;

        NativeArg_DefaultNetplayArgs(&netplayArgs);

        for (int argIndex = 1; argIndex < argc; argIndex++)
        {
                if (NativeArg_IsVersion(argv[argIndex]))
                {
                        printf("CTR Native %s (%s)\n", CTR_NATIVE_VERSION, CTR_NATIVE_BUILD_ID);
                        return 0;
                }

                if (strcmp(argv[argIndex], "--host") == 0)
                {
                        netplayArgs.enable = 1;
                        netplayArgs.isHost = 1;
                        if (argIndex + 1 < argc && argv[argIndex + 1][0] >= '0' && argv[argIndex + 1][0] <= '9')
                        {
                                netplayArgs.port = (u16)atoi(argv[++argIndex]);
                        }
                }
                else if (strcmp(argv[argIndex], "--connect") == 0)
                {
                        if (argIndex + 1 < argc)
                        {
                                netplayArgs.enable = 1;
                                netplayArgs.isHost = 0;

                                const char *addrArg = argv[++argIndex];
                                const char *colon = strchr(addrArg, ':');

                                if (colon != NULL)
                                {
                                        size_t addrLen = (size_t)(colon - addrArg);
                                        if (addrLen >= sizeof(netplayArgs.connectAddress))
                                                addrLen = sizeof(netplayArgs.connectAddress) - 1;
                                        memcpy(netplayArgs.connectAddress, addrArg, addrLen);
                                        netplayArgs.connectAddress[addrLen] = '\0';
                                        netplayArgs.port = (u16)atoi(colon + 1);
                                }
                                else
                                {
                                        strncpy(netplayArgs.connectAddress, addrArg, sizeof(netplayArgs.connectAddress) - 1);
                                }
                        }
                }
                else if (strcmp(argv[argIndex], "--name") == 0)
                {
                        if (argIndex + 1 < argc)
                        {
                                strncpy(netplayArgs.playerName, argv[++argIndex], sizeof(netplayArgs.playerName) - 1);
                        }
                }
                else if (strcmp(argv[argIndex], "--players") == 0)
                {
                        if (argIndex + 1 < argc)
                        {
                                int count = atoi(argv[++argIndex]);
                                if (count >= 2 && count <= NETPLAY_MAX_PLAYERS)
                                        netplayArgs.playerCount = count;
                        }
                }
                else if (strcmp(argv[argIndex], "--interface") == 0)
                {
                        if (argIndex + 1 < argc)
                        {
                                strncpy(netplayArgs.interfaceName, argv[++argIndex],
                                        sizeof(netplayArgs.interfaceName) - 1);
                        }
                }
                else if (strcmp(argv[argIndex], "--list-interfaces") == 0)
                {
                        Netplay_ListInterfaces();
                        return 0;
                }
        }

        printf("[CTR Native] Starting...\n");
        fflush(stdout);

        const char *sdlBasePath = SDL_GetBasePath();
        printf("[CTR Native] SDL base path: %s\n", sdlBasePath ? sdlBasePath : "(null)");
        fflush(stdout);

        if (!NativeAssets_Init(sdlBasePath))
        {
                fprintf(stderr, "[CTR Native] Failed to initialize asset paths.\n");
                return NativeConsole_Return(1);
        }

        printf("[CTR Native] Version: %s (%s)\n", CTR_NATIVE_VERSION, CTR_NATIVE_BUILD_ID);
        printf("[CTR Native] Built with: " CC "\n");
        printf("[CTR Native] Base: %s\n", NativeAssets_GetBaseDir());
        printf("[CTR Native] Assets: %s\n", NativeAssets_GetAssetDir());
        fflush(stdout);

        if (chdir(NativeAssets_GetBaseDir()) != 0)
        {
                fprintf(stderr, "[CTR Native] Failed to enter base directory: %s\n", NativeAssets_GetBaseDir());
                return NativeConsole_Return(1);
        }

        if (!NativeAssets_Validate())
                return NativeConsole_Return(1);

        if (!NativeMods_Init())
                fprintf(stderr, "[CTR Native] Failed to initialize mod system.\n");
        else
        {
                NativeMods_ScanMods();
                NativeMods_LoadModScripts();
        }

#if defined(CTR_INTERNAL)
        if (NativeReplayScheduler_PrepareReportFromArgs(argc, argv) != 0)
                return NativeConsole_Return(1);
#endif

#ifdef USE_16BY9
        printf("[CTR Native] Widescreen\n");
        if (!Platform_Init("Crash Team Racing", 1280, 720))
                return NativeConsole_Return(1);
#else
        printf("[CTR Native] 4:3\n");
        if (!Platform_Init("Crash Team Racing", 800, 600))
                return NativeConsole_Return(1);
#endif

        // Load configuration (settings, key bindings)
        NativeConfig_Load();
        // Apply loaded display settings
        {
                extern void NativeRenderer_SetAspectMode(int mode);
                extern void NativeRenderer_SetResolutionScale(int scale);
                extern void NativeRenderer_UpdateSwapIntervalState(int swapInterval);
                extern int g_cfg_aspectMode;
                extern int g_cfg_60fpsMode;
                extern int g_cfg_fullscreen;
                extern int g_cfg_resolutionScale;

                NativeRenderer_SetAspectMode(g_cfg_aspectMode);
                NativeRenderer_UpdateSwapIntervalState(g_cfg_60fpsMode != 0 ? 1 : -1);
                NativeRenderer_SetResolutionScale(g_cfg_resolutionScale);

                if (g_cfg_fullscreen)
                {
                        extern void Platform_ToggleFullscreen(void);
                        Platform_ToggleFullscreen();
                }
        }

#if defined(CTR_INTERNAL)
        if (NativePerf_ConfigureFromArgs(argc, argv) != 0)
        {
                Platform_LogFlush();
                Platform_Shutdown();
                return NativeConsole_Return(1);
        }
#endif

        Platform_InitScratchpad();
        Platform_RepairResidentPointers(0);

        // Initialize netplay if requested
        if (netplayArgs.enable)
        {
                Netplay_SetPlayerName(netplayArgs.playerName);
                if (netplayArgs.interfaceName[0] != '\0')
                        Netplay_SetInterfaceName(netplayArgs.interfaceName);
                Netplay_Init();

                if (netplayArgs.isHost)
                {
                        if (!Netplay_Host(netplayArgs.port))
                        {
                                fprintf(stderr, "[CTR Native] Failed to host netplay on port %u\n", netplayArgs.port);
                                Netplay_Shutdown();
                        }
                        else
                        {
                                /* Enforce the --players N cap. The host counts as 1, so the
                                 * expected total = N. The lobby will reject HELLOs beyond N. */
                                Netplay_SetExpectedPlayerCount(netplayArgs.playerCount);

                                printf("[CTR Native] Netplay host on port %u, waiting for up to %d players...\n",
                                       netplayArgs.port, netplayArgs.playerCount);
                        }
                }
                else if (netplayArgs.connectAddress[0] != '\0')
                {
                        if (!Netplay_Connect(netplayArgs.connectAddress, netplayArgs.port))
                        {
                                fprintf(stderr, "[CTR Native] Failed to connect to %s:%u\n",
                                        netplayArgs.connectAddress, netplayArgs.port);
                                Netplay_Shutdown();
                        }
                        else
                        {
                                printf("[CTR Native] Netplay connecting to %s:%u...\n",
                                       netplayArgs.connectAddress, netplayArgs.port);
                        }
                }

                g_NetplayAutoJoin = 1;
                fflush(stdout);
        }

#if defined(CTR_INTERNAL)
        if (NativeReplayScheduler_ConfigureFromArgs(argc, argv) != 0)
        {
                Platform_LogFlush();
                Platform_Shutdown();
                return NativeConsole_Return(1);
        }
#else
        (void)argc;
        (void)argv;
#endif

        int result = CTR_Main();

        if (Netplay_GetState() != NETPLAY_STATE_DISCONNECTED)
                Netplay_Disconnect();
        Netplay_Shutdown();
        NativeMods_Shutdown();
        Platform_Shutdown();
        return NativeConsole_Return(result);
}
