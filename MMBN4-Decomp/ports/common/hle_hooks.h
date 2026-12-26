/* ROM-traced C hooked into the live game (plan C-1). Each hook wraps a
 * decomp/src/modern/ function and reproduces the asm's register, flag and
 * stack side effects, so a --diff run can prove the C byte for byte. */
#ifndef MMBN4_HLE_HOOKS_H
#define MMBN4_HLE_HOOKS_H

#include <stdio.h>

#include "emu_backend.h"

/* Installs the hooks named in list ("all", or names joined with ','; see
 * hle_list()). mutate names one hook whose result is deliberately broken
 * (the plan's mutation check), or NULL. Returns the number installed, or -1
 * if a name is unknown or a function is not where it should be. US Red Sun
 * and Blue Moon only (the Blue Moon addresses are derived). */
int hle_install(Emu* emu, const char* list, const char* mutate);

/* One line per installed hook: name, address, hits. */
void hle_report(const Emu* emu, FILE* out);

/* Probe mode: runs the asm unchanged and measures, per function, the cycles
 * from its entry to its return instruction (to calibrate the hooks). */
int hle_probe_install(Emu* emu);
void hle_probe_report(FILE* out);

/* Check mode: per call, runs the C wrapper on a snapshot, undoes it, lets
 * the asm run, and compares registers, NZCV and all of EWRAM/IWRAM at the
 * asm's return. Timing-independent. mutate as in hle_install. log gets one
 * line per mismatch (or NULL).
 * hle_check_report returns the number of functions with mismatches. */
int hle_check_install(Emu* emu, const char* list, const char* mutate, FILE* log);
int hle_check_report(FILE* out);
/* After a check run: calls each checked function n times with random inputs
 * (seeded) so the check also covers inputs the run never reached. Uses the
 * last real call's sp and sl; destroys the game state. Returns the number of
 * calls that did not return, or -1 if no real call was seen. */
int hle_check_fuzz(Emu* emu, int n, uint32_t seed, FILE* out);

/* The hook names, joined with ','. */
const char* hle_list(void);

/* The hooks the smoke test's game runs must reach (HleDef.required), joined
 * with ','. mmbn4 --hle-required prints it for smoke.py and mmbn-qa. */
const char* hle_required_list(void);

#endif
