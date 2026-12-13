#include "modern_api.h"

/*
 * core_sound_rom.c
 *
 * ROM-traced Sound & Music high-level API (m4a SoundQueue wrappers and
 * gameState+0x19 BGM tracker) from MMBN4 (RS/BM):
 *   - 0x08000560 (sub_08000560): RomPlaySoundEffect / BN4_PLAY_SOUND (872 callers)
 *   - 0x08000568 (sub_08000568): RomPlayMusic / BN4_PLAY_MUSIC (17 callers)
 *   - 0x08000586 (sub_08000586): RomPlayMusicAgain / playmusic_again (1 caller)
 *   - 0x0800059E (sub_0800059E): RomSoundSongNumStart (3 callers)
 *   - 0x080005B0 (sub_080005B0): RomSoundMPlayAllStop (2 callers)
 *   - 0x080005C2 (sub_080005C2): RomSoundMPlayVolumeControl (4 callers)
 *   - 0x080005DA (sub_080005DA): RomSoundMPlayFadeOut (5 callers)
 *   - 0x080005F2 (sub_080005F2): RomSoundPlayMusicFadedIn (2 callers)
 *   - 0x080006D4 (sub_080006D4): RomSoundStopAllAndClearBgm (10 callers)
 *   - 0x080006F0 (sub_080006F0): RomSoundSongNumStop (1 caller)
 *
 * Total: 917 ROM callers, 0 CPSR-flag callers.
 * Plugs directly into RomSoundQueue (core_queues_rom.c, 0x08000702..0x08000754).
 */

/* sub_0800059E (SoundQueue_SongNumStart) */
u32 RomSoundSongNumStart(struct RomSoundQueue *q,
                         const struct RomM4aBackend *m4a,
                         u32 songId)
{
    if (!q || !m4a || !m4a->songNumStart) {
        return 0u;
    }
    return RomSoundQueueEnqueue(q, songId, 0u, 0u, m4a->songNumStart);
}

/* sub_080005B0 (SoundQueue_MPlayAllStop) */
u32 RomSoundMPlayAllStop(struct RomSoundQueue *q,
                         const struct RomM4aBackend *m4a)
{
    if (!q || !m4a || !m4a->mplayAllStop) {
        return 0u;
    }
    return RomSoundQueueEnqueue(q, 0u, 0u, 0u, m4a->mplayAllStop);
}

/* sub_08000560 (PlaySoundEffect / BN4_PLAY_SOUND): 872 callers */
u32 RomPlaySoundEffect(struct RomSoundQueue *q,
                       const struct RomM4aBackend *m4a,
                       u32 songId)
{
    return RomSoundSongNumStart(q, m4a, songId);
}

/* sub_08000568 (BN4_PLAY_MUSIC): deduplicated against gameState[+0x19] */
u32 RomPlayMusic(struct RomSoundQueue *q,
                 const struct RomM4aBackend *m4a,
                 u8 *ioCurrentBgm,
                 u8 songId)
{
    if (ioCurrentBgm) {
        if (*ioCurrentBgm == songId) {
            return 0u;
        }
        *ioCurrentBgm = songId;
    }
    if (songId == 0xFFu) {
        return RomSoundMPlayAllStop(q, m4a);
    }
    return RomSoundSongNumStart(q, m4a, (u32)songId);
}

/* sub_08000586 (playmusic_again): forces restart even if already playing */
u32 RomPlayMusicAgain(struct RomSoundQueue *q,
                      const struct RomM4aBackend *m4a,
                      u8 *ioCurrentBgm,
                      u8 songId)
{
    if (ioCurrentBgm) {
        *ioCurrentBgm = songId;
    }
    if (songId == 0xFFu) {
        return RomSoundMPlayAllStop(q, m4a);
    }
    return RomSoundSongNumStart(q, m4a, (u32)songId);
}

/* sub_080005C2 (SoundQueue_MPlayVolumeControl): playerIdx 0..31 */
u32 RomSoundMPlayVolumeControl(struct RomSoundQueue *q,
                               const struct RomM4aBackend *m4a,
                               u32 playerIdx,
                               u32 trackBits,
                               u32 volume)
{
    if (!q || !m4a || !m4a->mplayVolumeControl || playerIdx >= 32u) {
        return 0u;
    }
    return RomSoundQueueEnqueue(q, playerIdx, trackBits, volume, m4a->mplayVolumeControl);
}

/* sub_080005DA (SoundQueue_MPlayFadeOut): playerIdx 0..31 */
u32 RomSoundMPlayFadeOut(struct RomSoundQueue *q,
                         const struct RomM4aBackend *m4a,
                         u32 playerIdx,
                         u32 speed)
{
    if (!q || !m4a || !m4a->mplayFadeOut || playerIdx >= 32u) {
        return 0u;
    }
    return RomSoundQueueEnqueue(q, playerIdx, speed, 0u, m4a->mplayFadeOut);
}

/* sub_080005F2 (where_bn4_plays.faded): updates BGM if songId <= 0x21, then
 * enqueues the exact 5-step m4a fade-in command sequence. Returns # enqueued. */
u32 RomSoundPlayMusicFadedIn(struct RomSoundQueue *q,
                             const struct RomM4aBackend *m4a,
                             u8 *ioCurrentBgm,
                             u32 songId,
                             u32 speed,
                             u32 playerIdx)
{
    u32 enqueued = 0u;

    if (ioCurrentBgm && songId <= 0x21u) {
        *ioCurrentBgm = (u8)songId;
    }
    if (!q || !m4a || playerIdx >= 32u) {
        return 0u;
    }

    if (m4a->songNumStart) {
        enqueued += RomSoundQueueEnqueue(q, songId, speed, playerIdx, m4a->songNumStart);
    }
    if (m4a->mplayImmInit) {
        enqueued += RomSoundQueueEnqueue(q, playerIdx, 0u, 0u, m4a->mplayImmInit);
    }
    if (m4a->mplayVolumeControl) {
        enqueued += RomSoundQueueEnqueue(q, playerIdx, 0xFFu, 0u, m4a->mplayVolumeControl);
    }
    if (m4a->songNumStop) {
        enqueued += RomSoundQueueEnqueue(q, songId, 0u, 0u, m4a->songNumStop);
    }
    if (m4a->mplayFadeIn) {
        enqueued += RomSoundQueueEnqueue(q, playerIdx, speed, 0u, m4a->mplayFadeIn);
    }
    return enqueued;
}

/* sub_080006D4 (SoundQueue_StopAllAndClearBgm): stop all + gameState[+0x19] = 0xFF */
u32 RomSoundStopAllAndClearBgm(struct RomSoundQueue *q,
                               const struct RomM4aBackend *m4a,
                               u8 *ioCurrentBgm)
{
    u32 ok = RomSoundMPlayAllStop(q, m4a);
    if (ioCurrentBgm) {
        *ioCurrentBgm = 0xFFu;
    }
    return ok;
}

/* sub_080006F0 (SoundQueue_SongNumStop) */
u32 RomSoundSongNumStop(struct RomSoundQueue *q,
                        const struct RomM4aBackend *m4a,
                        u32 songId)
{
    if (!q || !m4a || !m4a->songNumStop) {
        return 0u;
    }
    return RomSoundQueueEnqueue(q, songId, 0u, 0u, m4a->songNumStop);
}
