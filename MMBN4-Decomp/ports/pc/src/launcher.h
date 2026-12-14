/* E-2a first-run screen: pick a clean ROM (file dialog or drag and drop), check its SHA-1,
 * apply the Violet Eclipse patch and cache the result in the data folder. */
#ifndef MMBN4_PC_LAUNCHER_H
#define MMBN4_PC_LAUNCHER_H

#include <stdbool.h>

#include "config.h"

typedef struct {
    const char* pick_rom;   /* test: behave as if the dialog returned this path (then run once) */
    const char* notice;     /* shown as the first status line (e.g. "a new patch needs your clean ROM again") */
    int require_version;    /* when notice is set: only this version (0/1) is accepted */
    const char* shot;       /* test: save the first frame as a BMP and return 0 */
} LauncherOpts;

/* Returns 1 when a patched ROM is cached and cfg->version names it (cfg is saved), 0 if the player quit
 * or the scripted run failed. want_version is the version the player asked for (shown in the text). */
int launcher_run(const char* data_dir, PcConfig* cfg, const char* cfg_path, int want_version, const LauncherOpts* opts);

#endif
