/* Stereo depth for the 3DS port, from the game's own state (prototyped on PC).
 *
 * cprep47's RomGbaSceneDepthClassify reads EWRAM only (the MainSubsystem byte at
 * 0x0200A7E0 and the DISPCNT/BGxCNT shadows at 0x0200B150) and gives each BG layer
 * and each OAM priority a relative depth, 0 (screen plane) .. 4 (furthest back).
 * This turns that into horizontal shifts in pixels per eye for a 3D slider
 * setting, so the renderer can compose the two eye images layer by layer.
 * See plan/emulation-layer/04-3ds.md (3D-4) and docs/tests/stereo-depth.md. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STEREO_MAX_DEPTH 4

typedef struct {
    uint8_t scene;        /* enum RomGbaSceneId */
    bool    stereo;       /* the classifier enables depth for this scene */
    uint8_t bg_role[4];   /* enum RomGbaDepthRole per BG0..BG3 */
    uint8_t bg_depth[4];  /* 0..4 */
    uint8_t obj_depth[4]; /* 0..4, per OAM priority 0..3 */
    int8_t  bg_shift[4];  /* pixels; the left eye draws at -shift, the right eye at +shift */
    int8_t  obj_shift[4];
} StereoLayout;

/* Fills *out from EWRAM (256 KB at 0x02000000). slider 0..1 (the 3DS slider),
 * max_px: the shift at depth 4 with the slider at 1. With no EWRAM, or a scene
 * that has no depth, every shift is 0. Returns out->stereo. */
bool stereo_layout(const uint8_t* ewram, float slider, int max_px, StereoLayout* out);

/* The shift for a depth, rounded half away from zero; 0 for depth 0 or slider 0. */
int stereo_shift(int depth, float slider, int max_px);

/* Short names, for logs. */
const char* stereo_scene_name(uint8_t scene);
const char* stereo_role_name(uint8_t role);

/* One line: "scene=BATTLE stereo=1 bg=0:HUD,4:BACKDROP,3:MID,2:MID obj=0,1,2,3". */
void stereo_describe(const StereoLayout* l, char* buf, size_t cap);

/* True if two layouts differ in anything but the shifts. */
bool stereo_changed(const StereoLayout* a, const StereoLayout* b);

/* The game blanks every layer for a frame or a few around a map change or a fade;
 * a stereo renderer should keep the last layout through them instead of
 * flattening the picture. */
#define STEREO_HOLD_FRAMES 8

typedef struct {
    StereoLayout last;  /* the last layout with a layer on */
    int blank;          /* frames in a row with every BG off */
    bool have;
} StereoTracker;

/* Gives the layout to draw this frame: *in, or the last one while *in has every
 * BG off for at most STEREO_HOLD_FRAMES frames in the same scene. Returns true if
 * it held. */
bool stereo_track(StereoTracker* t, const StereoLayout* in, StereoLayout* out);
