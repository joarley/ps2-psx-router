/*
 * ps2-psx-router
 *
 * A tiny ELF that detects whether it is running on a retail PlayStation 2 or
 * on a Sony PSX (DESR) and launches a different ELF for each console.
 *
 * It reads an INI file that has the same name as the ELF itself
 * (e.g. mmce0:/apps/router/auto.elf -> mmce0:/apps/router/auto.ini), so one
 * binary can be copied under several names, one per launcher entry.
 *
 * SPDX-License-Identifier: MIT
 */

#include <kernel.h>
#include <sifrpc.h>
#include <iopcontrol.h>
#include <iopheap.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <elf-loader.h>
#include <debug.h>

#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define NEWLIB_PORT_AWARE
#include <fileXio_rpc.h>

#ifndef ROUTER_VERSION
#define ROUTER_VERSION "dev"
#endif

#define MAX_PATH     256
#define MAX_ENTRIES  8
#define INI_MAX_SIZE 4096

/* Embedded IOP modules (see Makefile). */
#define IRX_DEFINE(mod)                                              \
    extern unsigned char mod##_irx[] __attribute__((aligned(16))); \
    extern unsigned int size_##mod##_irx

IRX_DEFINE(sio2man);
IRX_DEFINE(mcman);
IRX_DEFINE(mcserv);
IRX_DEFINE(iomanX);
IRX_DEFINE(fileXio);
IRX_DEFINE(mmceman);

typedef struct
{
    char ps2[MAX_ENTRIES][MAX_PATH];
    int ps2_count;
    char psx[MAX_ENTRIES][MAX_PATH];
    int psx_count;
    char fallback[MAX_ENTRIES][MAX_PATH];
    int fallback_count;
    int verbose;
    int error_delay;
} router_config_t;

static router_config_t cfg;
static int screen_ready = 0;
static int self_mmce_slot = 0; /* slot the router was started from, preferred for "mmce?:" */
static int self_mc_slot = 0;   /* same for "mc?:" */

/* ------------------------------------------------------------------------- */
/* Screen output: only initialised when something has to be shown.           */
/* ------------------------------------------------------------------------- */

static void screen_init(void)
{
    if (!screen_ready) {
        init_scr();
        scr_setCursor(0);
        scr_printf("\n  ps2-psx-router %s\n\n", ROUTER_VERSION);
        screen_ready = 1;
    }
}

#define LOG(...)                       \
    do {                               \
        if (cfg.verbose) {             \
            screen_init();             \
            scr_printf("  " __VA_ARGS__); \
        }                              \
    } while (0)

#define ERR(...)                       \
    do {                               \
        screen_init();                 \
        scr_setfontcolor(0x0000ff);    \
        scr_printf("  " __VA_ARGS__);  \
        scr_setfontcolor(0xffffff);    \
    } while (0)

/* ------------------------------------------------------------------------- */
/* IOP setup                                                                 */
/* ------------------------------------------------------------------------- */

static void reset_iop(void)
{
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {}
    while (!SifIopSync()) {}
    SifInitRpc(0);
    SifInitIopHeap();
    SifLoadFileInit();
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
}

static int load_irx(const char *name, void *buf, unsigned int size)
{
    int ret = 0;
    int id = SifExecModuleBuffer(buf, size, 0, NULL, &ret);
    if (id < 0 || ret == 1) {
        ERR("Failed to load %s (id=%d ret=%d)\n", name, id, ret);
        return -1;
    }
    return 0;
}

static int load_modules(void)
{
    /* MMCEMAN needs the homebrew SIO2MAN plus iomanX/fileXio. */
    if (load_irx("SIO2MAN", sio2man_irx, size_sio2man_irx) < 0)
        return -1;
    load_irx("MCMAN", mcman_irx, size_mcman_irx);
    load_irx("MCSERV", mcserv_irx, size_mcserv_irx);
    if (load_irx("IOMANX", iomanX_irx, size_iomanX_irx) < 0)
        return -1;
    if (load_irx("FILEXIO", fileXio_irx, size_fileXio_irx) < 0)
        return -1;
    if (fileXioInit() < 0) {
        ERR("fileXioInit failed\n");
        return -1;
    }
    if (load_irx("MMCEMAN", mmceman_irx, size_mmceman_irx) < 0)
        return -1;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Helpers                                                                   */
/* ------------------------------------------------------------------------- */

static int file_exists(const char *path)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    close(fd);
    return 1;
}

static int is_psx(void)
{
    /* rom0:PSXVER only exists on the PSX (DESR) boot ROM. */
    return file_exists("rom0:PSXVER");
}

static char *trim(char *s)
{
    char *end;
    while (*s && isspace((unsigned char)*s))
        s++;
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return s;
}

/* Resolves "mmce?:" and "mc?:" to a slot that holds the file.
 * The slot the router itself was started from is tried first. */
static int resolve_path(const char *in, char *out, size_t out_len)
{
    if (!strncmp(in, "mmce?:", 6) || !strncmp(in, "mc?:", 4)) {
        int is_mmce = (in[1] == 'm');
        int pos = is_mmce ? 4 : 2;
        int first = is_mmce ? self_mmce_slot : self_mc_slot;
        int i;

        for (i = 0; i < 2; i++) {
            snprintf(out, out_len, "%s", in);
            out[pos] = (char)('0' + (i == 0 ? first : !first));
            if (file_exists(out))
                return 1;
        }
        return 0;
    }

    snprintf(out, out_len, "%s", in);
    return file_exists(out);
}

/* Builds "<dir>/<name>.ini" from argv[0] "<dir>/<name>.elf". */
static int ini_path_from_argv0(const char *argv0, char *out, size_t out_len)
{
    const char *slash, *dot;
    size_t base_len;

    if (argv0 == NULL || argv0[0] == '\0')
        return 0;

    slash = strrchr(argv0, '/');
    if (slash == NULL)
        slash = strrchr(argv0, ':');
    dot = strrchr(argv0, '.');

    base_len = (dot != NULL && (slash == NULL || dot > slash)) ? (size_t)(dot - argv0) : strlen(argv0);
    if (base_len + 5 > out_len)
        return 0;

    memcpy(out, argv0, base_len);
    strcpy(out + base_len, ".ini");
    return 1;
}

static void remember_self_slot(const char *argv0)
{
    if (argv0 == NULL)
        return;
    if (!strncmp(argv0, "mmce", 4) && (argv0[4] == '0' || argv0[4] == '1'))
        self_mmce_slot = argv0[4] - '0';
    else if (!strncmp(argv0, "mc", 2) && (argv0[2] == '0' || argv0[2] == '1'))
        self_mc_slot = argv0[2] - '0';
}

static void add_entry(char list[][MAX_PATH], int *count, const char *value)
{
    if (*count < MAX_ENTRIES && value[0] != '\0') {
        snprintf(list[*count], MAX_PATH, "%s", value);
        (*count)++;
    }
}

static int parse_ini(const char *path)
{
    static char buf[INI_MAX_SIZE + 1];
    char *line, *next;
    int fd, len, tries;

    /* The MMCE may need a moment after MMCEMAN loads. */
    fd = -1;
    for (tries = 0; tries < 20 && fd < 0; tries++) {
        fd = open(path, O_RDONLY);
        if (fd < 0)
            usleep(100 * 1000);
    }
    if (fd < 0)
        return -1;

    len = read(fd, buf, INI_MAX_SIZE);
    close(fd);
    if (len < 0)
        return -1;
    buf[len] = '\0';

    for (line = buf; line != NULL; line = next) {
        char *eq, *key, *value, *comment;

        next = strpbrk(line, "\r\n");
        if (next != NULL)
            *next++ = '\0';

        comment = strpbrk(line, ";#");
        if (comment != NULL)
            *comment = '\0';

        eq = strchr(line, '=');
        if (eq == NULL)
            continue;
        *eq = '\0';
        key = trim(line);
        value = trim(eq + 1);

        if (!strcasecmp(key, "PS2"))
            add_entry(cfg.ps2, &cfg.ps2_count, value);
        else if (!strcasecmp(key, "PSX"))
            add_entry(cfg.psx, &cfg.psx_count, value);
        else if (!strcasecmp(key, "FALLBACK"))
            add_entry(cfg.fallback, &cfg.fallback_count, value);
        else if (!strcasecmp(key, "VERBOSE"))
            cfg.verbose = atoi(value);
        else if (!strcasecmp(key, "ERROR_DELAY"))
            cfg.error_delay = atoi(value);
    }
    return 0;
}

/* Launches the first entry that exists. Only returns on failure. */
static void try_launch(char list[][MAX_PATH], int count, const char *label)
{
    char path[MAX_PATH];
    int i;

    for (i = 0; i < count; i++) {
        if (!resolve_path(list[i], path, sizeof(path))) {
            ERR("[%s] not found: %s\n", label, list[i]);
            continue;
        }
        LOG("[%s] launching %s\n", label, path);
        if (cfg.verbose)
            sleep(2);

        LoadELFFromFile(path, 0, NULL);
        ERR("[%s] failed to launch: %s\n", label, path);
    }
}

/* ------------------------------------------------------------------------- */

int main(int argc, char *argv[])
{
    char ini_path[MAX_PATH];
    const char *self = (argc > 0) ? argv[0] : NULL;
    int psx;

    memset(&cfg, 0, sizeof(cfg));
    cfg.error_delay = 5;

    reset_iop();
    if (load_modules() < 0) {
        sleep(cfg.error_delay);
        Exit(1);
    }

    remember_self_slot(self);
    psx = is_psx();

    if (!ini_path_from_argv0(self, ini_path, sizeof(ini_path))) {
        ERR("Cannot work out the INI path (argv[0] is empty)\n");
        sleep(cfg.error_delay);
        Exit(1);
    }

    if (parse_ini(ini_path) < 0) {
        ERR("Cannot read %s\n", ini_path);
        sleep(cfg.error_delay);
        Exit(1);
    }

    LOG("Console: %s\n", psx ? "PSX (DESR)" : "PS2");
    LOG("Config:  %s\n", ini_path);

    if (psx)
        try_launch(cfg.psx, cfg.psx_count, "PSX");
    else
        try_launch(cfg.ps2, cfg.ps2_count, "PS2");

    if ((psx ? cfg.psx_count : cfg.ps2_count) == 0)
        ERR("No %s entry in %s\n", psx ? "PSX" : "PS2", ini_path);

    try_launch(cfg.fallback, cfg.fallback_count, "FALLBACK");

    ERR("Nothing could be launched. Returning to the console menu.\n");
    sleep(cfg.error_delay);
    Exit(1); /* back to OSDSYS */
    return 1;
}
