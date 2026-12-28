/* Stereo depth from the game's state: see stereo_depth.h. */
#include "stereo_depth.h"

#include <stdio.h>
#include <string.h>

#include "modern_api.h"

int stereo_shift(int depth, float slider, int max_px) {
    if (depth <= 0 || slider <= 0.0f || max_px <= 0) return 0;
    if (depth > STEREO_MAX_DEPTH) depth = STEREO_MAX_DEPTH;
    if (slider > 1.0f) slider = 1.0f;
    float v = (float) depth * slider * (float) max_px / (float) STEREO_MAX_DEPTH;
    return (int) (v + 0.5f);
}

bool stereo_layout(const uint8_t* ewram, float slider, int max_px, StereoLayout* out) {
    memset(out, 0, sizeof *out);
    if (!ewram) return false;
    struct RomGbaSceneDepth d;
    memset(&d, 0, sizeof d);
    out->scene = RomGbaSceneDepthClassify(ewram, &d);
    out->stereo = (d.flags & 1u) != 0;
    for (int i = 0; i < 4; ++i) {
        out->bg_role[i] = d.bgRole[i];
        out->bg_depth[i] = d.bgDepth[i];
        out->obj_depth[i] = d.objDepth[i];
        if (!out->stereo) continue;
        out->bg_shift[i] = (int8_t) stereo_shift(d.bgDepth[i], slider, max_px);
        out->obj_shift[i] = (int8_t) stereo_shift(d.objDepth[i], slider, max_px);
    }
    return out->stereo;
}

const char* stereo_scene_name(uint8_t scene) {
    static const char* const n[] = { "UNKNOWN", "OVERWORLD", "BATTLE", "PET_MAIN", "JACK_IN",
                                     "CONTINUE", "BOOT", "TITLE", "PET_SUBMENU", "BRACKET" };
    return scene < sizeof n / sizeof n[0] ? n[scene] : "?";
}

const char* stereo_role_name(uint8_t role) {
    static const char* const n[] = { "OFF", "HUD", "FG", "MID", "BACKDROP" };
    return role < sizeof n / sizeof n[0] ? n[role] : "?";
}

void stereo_describe(const StereoLayout* l, char* buf, size_t cap) {
    snprintf(buf, cap, "scene=%s stereo=%d bg=%u:%s,%u:%s,%u:%s,%u:%s obj=%u,%u,%u,%u", stereo_scene_name(l->scene),
             l->stereo ? 1 : 0, l->bg_depth[0], stereo_role_name(l->bg_role[0]), l->bg_depth[1],
             stereo_role_name(l->bg_role[1]), l->bg_depth[2], stereo_role_name(l->bg_role[2]), l->bg_depth[3],
             stereo_role_name(l->bg_role[3]), l->obj_depth[0], l->obj_depth[1], l->obj_depth[2], l->obj_depth[3]);
}

bool stereo_changed(const StereoLayout* a, const StereoLayout* b) {
    return a->scene != b->scene || a->stereo != b->stereo || memcmp(a->bg_role, b->bg_role, 4) ||
           memcmp(a->bg_depth, b->bg_depth, 4) || memcmp(a->obj_depth, b->obj_depth, 4);
}

static bool all_off(const StereoLayout* l) {
    for (int i = 0; i < 4; ++i)
        if (l->bg_role[i] != 0) return false;  /* ROM_DEPTH_ROLE_OFF */
    return true;
}

bool stereo_track(StereoTracker* t, const StereoLayout* in, StereoLayout* out) {
    if (all_off(in) && t->have && t->last.scene == in->scene && t->blank < STEREO_HOLD_FRAMES) {
        ++t->blank;
        *out = t->last;
        return true;
    }
    t->blank = all_off(in) ? t->blank + 1 : 0;
    if (!all_off(in)) {
        t->last = *in;
        t->have = true;
    }
    *out = *in;
    return false;
}
