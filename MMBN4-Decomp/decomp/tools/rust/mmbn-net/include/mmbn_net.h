/* mmbn_net.h: C99 FFI for mmbn-net rollback NetBattle engine (Phase C-5 / R4).
 *
 * Link against libmmbn_net.a (Rust staticlib). The caller owns game/emulator
 * state and executes SAVE_STATE / LOAD_STATE / ADVANCE_FRAME events returned
 * by mmbn_net_poll_event().
 */
#ifndef MMBN_NET_H
#define MMBN_NET_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MmbnNetSession MmbnNetSession;

typedef struct MmbnInput {
    uint16_t keys; /* GBA KEYINPUT active-high button mask (10 bits) */
    uint16_t aux;  /* Auxiliary NetBattle payload (chip select / custom) */
} MmbnInput;

typedef struct MmbnNetConfig {
    uint8_t local_player; /* 0 = P1, 1 = P2 */
    uint8_t input_delay;  /* 0..8 frames */
    uint8_t max_rollback; /* 1..16 frames */
    uint8_t _pad;
} MmbnNetConfig;

typedef enum MmbnNetEventKind {
    MMBN_NET_EVT_NONE          = 0,
    MMBN_NET_EVT_SAVE_STATE    = 1,
    MMBN_NET_EVT_LOAD_STATE    = 2,
    MMBN_NET_EVT_ADVANCE_FRAME = 3,
    MMBN_NET_EVT_DESYNC        = 4
} MmbnNetEventKind;

typedef struct MmbnNetEvent {
    uint32_t  kind;        /* MmbnNetEventKind */
    uint32_t  frame;
    MmbnInput p1_input;    /* valid for ADVANCE_FRAME */
    MmbnInput p2_input;    /* valid for ADVANCE_FRAME */
    uint64_t  local_hash;  /* valid for DESYNC */
    uint64_t  remote_hash; /* valid for DESYNC */
} MmbnNetEvent;

/* Create / destroy a 2-player rollback session. Returns NULL on invalid config. */
MmbnNetSession *mmbn_net_create(MmbnNetConfig cfg);
void            mmbn_net_destroy(MmbnNetSession *sess);

/* Submit local input for current_frame + input_delay and schedule the next frame.
 * Returns 1 if a frame was scheduled, 0 if stalled at the rollback window limit. */
int32_t mmbn_net_add_local_input(MmbnNetSession *sess, MmbnInput input);

/* Record a deterministic state hash (e.g. FNV-1a over battle RAM) for desync checks. */
void mmbn_net_set_checksum(MmbnNetSession *sess, uint32_t frame, uint64_t hash);

/* Encode an outgoing UDP packet (redundant last 8 local inputs + latest checksum).
 * Returns bytes written, or 0 if out_cap is too small (need at least 96 bytes). */
size_t mmbn_net_build_packet(const MmbnNetSession *sess, uint8_t *out_buf, size_t out_cap);

/* Ingest an incoming UDP packet from the remote peer; may enqueue LOAD_STATE +
 * replay ADVANCE_FRAME events on misprediction or DESYNC on hash mismatch.
 * Returns 1 on valid packet, 0 on malformed packet. */
int32_t mmbn_net_recv_packet(MmbnNetSession *sess, const uint8_t *buf, size_t len);

/* Pop the next event from the session queue into *out_evt.
 * Returns 1 if an event was returned, 0 if the queue is empty. */
int32_t mmbn_net_poll_event(MmbnNetSession *sess, MmbnNetEvent *out_evt);

/* Telemetry queries. */
uint32_t mmbn_net_current_frame(const MmbnNetSession *sess);
int32_t  mmbn_net_confirmed_frame(const MmbnNetSession *sess);
uint32_t mmbn_net_rollback_count(const MmbnNetSession *sess);

#ifdef __cplusplus
}
#endif

#endif /* MMBN_NET_H */
