//! mmbn-net: zero-dependency GGPO-style rollback NetBattle engine (Phase C-5 / R4).
//!
//! Exports both a safe Rust API and a C99 FFI (`include/mmbn_net.h`) so `ports/pc/`
//! (and future console ports) can link `libmmbn_net.a` directly.

use std::collections::VecDeque;
use std::slice;

const HISTORY: usize = 64;
const REDUNDANT_INPUTS: usize = 8;
const PACKET_MAGIC: &[u8; 4] = b"MNET";
pub const MAX_PACKET_SIZE: usize = 96;

#[repr(C)]
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct MmbnInput {
    pub keys: u16,
    pub aux: u16,
}

#[repr(C)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MmbnNetConfig {
    pub local_player: u8,
    pub input_delay: u8,
    pub max_rollback: u8,
    pub _pad: u8,
}

#[repr(u32)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum MmbnNetEventKind {
    None = 0,
    SaveState = 1,
    LoadState = 2,
    AdvanceFrame = 3,
    Desync = 4,
}

#[repr(C)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MmbnNetEvent {
    pub kind: u32,
    pub frame: u32,
    pub p1_input: MmbnInput,
    pub p2_input: MmbnInput,
    pub local_hash: u64,
    pub remote_hash: u64,
}

impl Default for MmbnNetEvent {
    fn default() -> Self {
        Self {
            kind: MmbnNetEventKind::None as u32,
            frame: 0,
            p1_input: MmbnInput::default(),
            p2_input: MmbnInput::default(),
            local_hash: 0,
            remote_hash: 0,
        }
    }
}

#[derive(Debug, Clone, Copy, Default)]
struct FrameSlot {
    frame: u32,
    valid: bool,
    input: MmbnInput,
}

#[derive(Debug, Clone, Copy, Default)]
struct ChecksumSlot {
    frame: u32,
    valid: bool,
    hash: u64,
}

pub struct MmbnNetSession {
    local_player: u8,
    input_delay: u32,
    max_rollback: u32,
    current_frame: u32,
    confirmed_frame: i32,
    last_local_input_frame: i32,
    last_remote_confirmed: MmbnInput,
    last_checksum: Option<(u32, u64)>,
    rollback_count: u32,
    local_inputs: [FrameSlot; HISTORY],
    remote_confirmed: [FrameSlot; HISTORY],
    remote_used: [FrameSlot; HISTORY],
    local_checksums: [ChecksumSlot; HISTORY],
    events: VecDeque<MmbnNetEvent>,
}

impl MmbnNetSession {
    pub fn new(cfg: MmbnNetConfig) -> Result<Self, &'static str> {
        if cfg.local_player > 1 {
            return Err("local_player must be 0 or 1");
        }
        if cfg.input_delay > 8 {
            return Err("input_delay must be 0..=8");
        }
        if cfg.max_rollback == 0 || cfg.max_rollback > 16 {
            return Err("max_rollback must be 1..=16");
        }

        let mut sess = Self {
            local_player: cfg.local_player,
            input_delay: cfg.input_delay as u32,
            max_rollback: cfg.max_rollback as u32,
            current_frame: 0,
            confirmed_frame: -1,
            last_local_input_frame: -1,
            last_remote_confirmed: MmbnInput::default(),
            last_checksum: None,
            rollback_count: 0,
            local_inputs: [FrameSlot::default(); HISTORY],
            remote_confirmed: [FrameSlot::default(); HISTORY],
            remote_used: [FrameSlot::default(); HISTORY],
            local_checksums: [ChecksumSlot::default(); HISTORY],
            events: VecDeque::with_capacity(64),
        };

        // Seed zero inputs for the initial input_delay frames so frame 0 can run immediately.
        for f in 0..sess.input_delay {
            sess.set_local_slot(f, MmbnInput::default());
            sess.set_remote_confirmed_slot(f, MmbnInput::default());
            sess.confirmed_frame = f as i32;
            sess.last_local_input_frame = f as i32;
        }
        Ok(sess)
    }

    #[inline]
    fn set_local_slot(&mut self, frame: u32, input: MmbnInput) {
        self.local_inputs[frame as usize % HISTORY] = FrameSlot {
            frame,
            valid: true,
            input,
        };
    }

    #[inline]
    fn get_local_slot(&self, frame: u32) -> Option<MmbnInput> {
        let s = self.local_inputs[frame as usize % HISTORY];
        if s.valid && s.frame == frame {
            Some(s.input)
        } else {
            None
        }
    }

    #[inline]
    fn set_remote_confirmed_slot(&mut self, frame: u32, input: MmbnInput) {
        self.remote_confirmed[frame as usize % HISTORY] = FrameSlot {
            frame,
            valid: true,
            input,
        };
    }

    #[inline]
    fn get_remote_confirmed_slot(&self, frame: u32) -> Option<MmbnInput> {
        let s = self.remote_confirmed[frame as usize % HISTORY];
        if s.valid && s.frame == frame {
            Some(s.input)
        } else {
            None
        }
    }

    #[inline]
    fn set_remote_used_slot(&mut self, frame: u32, input: MmbnInput) {
        self.remote_used[frame as usize % HISTORY] = FrameSlot {
            frame,
            valid: true,
            input,
        };
    }

    #[inline]
    fn get_remote_used_slot(&self, frame: u32) -> Option<MmbnInput> {
        let s = self.remote_used[frame as usize % HISTORY];
        if s.valid && s.frame == frame {
            Some(s.input)
        } else {
            None
        }
    }

    fn pair_inputs(&self, local: MmbnInput, remote: MmbnInput) -> (MmbnInput, MmbnInput) {
        if self.local_player == 0 {
            (local, remote)
        } else {
            (remote, local)
        }
    }

    /// Submit local input for `current_frame + input_delay` and enqueue `SaveState` + `AdvanceFrame`.
    /// Returns `false` if we have hit the `max_rollback` window limit and must wait for remote packets.
    pub fn add_local_input(&mut self, input: MmbnInput) -> bool {
        let unconfirmed = self.current_frame as i64 - self.confirmed_frame as i64;
        if unconfirmed > self.max_rollback as i64 {
            return false;
        }

        let target_frame = self.current_frame + self.input_delay;
        self.set_local_slot(target_frame, input);
        if target_frame as i32 > self.last_local_input_frame {
            self.last_local_input_frame = target_frame as i32;
        }

        let f = self.current_frame;
        let local = self.get_local_slot(f).unwrap_or_default();
        let remote = match self.get_remote_confirmed_slot(f) {
            Some(confirmed) => {
                self.last_remote_confirmed = confirmed;
                confirmed
            }
            None => self.last_remote_confirmed,
        };
        self.set_remote_used_slot(f, remote);

        let (p1, p2) = self.pair_inputs(local, remote);
        self.events.push_back(MmbnNetEvent {
            kind: MmbnNetEventKind::SaveState as u32,
            frame: f,
            ..Default::default()
        });
        self.events.push_back(MmbnNetEvent {
            kind: MmbnNetEventKind::AdvanceFrame as u32,
            frame: f,
            p1_input: p1,
            p2_input: p2,
            ..Default::default()
        });

        self.current_frame += 1;
        true
    }

    pub fn set_checksum(&mut self, frame: u32, hash: u64) {
        self.local_checksums[frame as usize % HISTORY] = ChecksumSlot {
            frame,
            valid: true,
            hash,
        };
        self.last_checksum = Some((frame, hash));
    }

    /// Encodes a compact UDP packet containing up to 8 redundant local inputs + latest checksum.
    /// Wire format (little-endian):
    ///   [0..4]   "MNET"
    ///   [4]      sender_player (0 or 1)
    ///   [5]      count (0..=8)
    ///   [6]      has_checksum (0 or 1)
    ///   [7]      reserved (0)
    ///   [8..12]  ack_frame (i32)
    ///   [12..16] checksum_frame (u32)
    ///   [16..24] checksum_hash (u64)
    ///   [24..]   count * (u32 frame, u16 keys, u16 aux)  [8 bytes each -> max 24 + 64 = 88 bytes]
    pub fn build_packet(&self, out: &mut [u8]) -> usize {
        if out.len() < MAX_PACKET_SIZE {
            return 0;
        }

        let mut inputs: [(u32, MmbnInput); REDUNDANT_INPUTS] = [(0, MmbnInput::default()); REDUNDANT_INPUTS];
        let mut count = 0usize;
        if self.last_local_input_frame >= 0 {
            let latest = self.last_local_input_frame as u32;
            let start = latest.saturating_sub((REDUNDANT_INPUTS - 1) as u32);
            for f in start..=latest {
                if let Some(inp) = self.get_local_slot(f) {
                    inputs[count] = (f, inp);
                    count += 1;
                }
            }
        }

        out[0..4].copy_from_slice(PACKET_MAGIC);
        out[4] = self.local_player;
        out[5] = count as u8;
        // Only transmit checksums for confirmed frames (speculative frames may still roll back).
        let (has_chk, chk_frame, chk_hash) = if self.confirmed_frame >= 0 {
            let cf = self.confirmed_frame as u32;
            let slot = self.local_checksums[cf as usize % HISTORY];
            if slot.valid && slot.frame == cf {
                (1u8, cf, slot.hash)
            } else {
                (0u8, 0u32, 0u64)
            }
        } else {
            (0u8, 0u32, 0u64)
        };
        out[6] = has_chk;
        out[7] = 0;
        out[8..12].copy_from_slice(&self.confirmed_frame.to_le_bytes());
        out[12..16].copy_from_slice(&chk_frame.to_le_bytes());
        out[16..24].copy_from_slice(&chk_hash.to_le_bytes());

        let mut p = 24;
        for &(f, inp) in &inputs[..count] {
            out[p..p + 4].copy_from_slice(&f.to_le_bytes());
            out[p + 4..p + 6].copy_from_slice(&inp.keys.to_le_bytes());
            out[p + 6..p + 8].copy_from_slice(&inp.aux.to_le_bytes());
            p += 8;
        }
        p
    }

    pub fn recv_packet(&mut self, buf: &[u8]) -> bool {
        if buf.len() < 24 || &buf[0..4] != PACKET_MAGIC {
            return false;
        }
        let sender = buf[4];
        if sender > 1 || sender == self.local_player {
            return false;
        }
        let count = buf[5] as usize;
        if count > REDUNDANT_INPUTS || buf.len() < 24 + count * 8 {
            return false;
        }

        let has_chk = buf[6] != 0;
        let chk_frame = u32::from_le_bytes(buf[12..16].try_into().unwrap());
        let chk_hash = u64::from_le_bytes(buf[16..24].try_into().unwrap());
        if has_chk && (chk_frame as i32) <= self.confirmed_frame {
            let slot = self.local_checksums[chk_frame as usize % HISTORY];
            if slot.valid && slot.frame == chk_frame && slot.hash != chk_hash {
                self.events.push_back(MmbnNetEvent {
                    kind: MmbnNetEventKind::Desync as u32,
                    frame: chk_frame,
                    local_hash: slot.hash,
                    remote_hash: chk_hash,
                    ..Default::default()
                });
            }
        }

        let mut first_mispredict: Option<u32> = None;
        let mut p = 24;
        for _ in 0..count {
            let f = u32::from_le_bytes(buf[p..p + 4].try_into().unwrap());
            let keys = u16::from_le_bytes(buf[p + 4..p + 6].try_into().unwrap());
            let aux = u16::from_le_bytes(buf[p + 6..p + 8].try_into().unwrap());
            p += 8;

            // Ignore inputs older than our rollback window.
            if (f as i32) <= self.confirmed_frame {
                continue;
            }
            let inp = MmbnInput { keys, aux };
            self.set_remote_confirmed_slot(f, inp);

            if f < self.current_frame {
                if let Some(used) = self.get_remote_used_slot(f) {
                    if used != inp {
                        first_mispredict = Some(match first_mispredict {
                            Some(prev) => prev.min(f),
                            None => f,
                        });
                    }
                }
            }
        }

        // Advance confirmed_frame contiguously.
        while let Some(inp) = self.get_remote_confirmed_slot((self.confirmed_frame + 1) as u32) {
            self.confirmed_frame += 1;
            self.last_remote_confirmed = inp;
        }

        // Schedule rollback + deterministic replay if any executed frame was mispredicted.
        if let Some(rb_frame) = first_mispredict {
            self.rollback_count += 1;
            self.events.push_back(MmbnNetEvent {
                kind: MmbnNetEventKind::LoadState as u32,
                frame: rb_frame,
                ..Default::default()
            });

            let mut pred = if rb_frame > 0 {
                self.get_remote_confirmed_slot(rb_frame - 1)
                    .or_else(|| self.get_remote_used_slot(rb_frame - 1))
                    .unwrap_or_default()
            } else {
                MmbnInput::default()
            };

            for f in rb_frame..self.current_frame {
                let local = self.get_local_slot(f).unwrap_or_default();
                let remote = match self.get_remote_confirmed_slot(f) {
                    Some(c) => {
                        pred = c;
                        c
                    }
                    None => pred,
                };
                self.set_remote_used_slot(f, remote);
                let (p1, p2) = self.pair_inputs(local, remote);
                self.events.push_back(MmbnNetEvent {
                    kind: MmbnNetEventKind::SaveState as u32,
                    frame: f,
                    ..Default::default()
                });
                self.events.push_back(MmbnNetEvent {
                    kind: MmbnNetEventKind::AdvanceFrame as u32,
                    frame: f,
                    p1_input: p1,
                    p2_input: p2,
                    ..Default::default()
                });
            }
        }

        true
    }

    pub fn poll_event(&mut self) -> Option<MmbnNetEvent> {
        self.events.pop_front()
    }

    pub fn current_frame(&self) -> u32 {
        self.current_frame
    }

    pub fn confirmed_frame(&self) -> i32 {
        self.confirmed_frame
    }

    pub fn rollback_count(&self) -> u32 {
        self.rollback_count
    }
}

/// FNV-1a 64-bit hash helper for deterministic battle RAM checksums.
pub fn fnv1a_64(bytes: &[u8]) -> u64 {
    let mut h: u64 = 0xCBF2_9CE4_8422_2325;
    for &b in bytes {
        h ^= b as u64;
        h = h.wrapping_mul(0x0000_0100_0000_01B3);
    }
    h
}

// ============================================================================
// C99 FFI exports (matching include/mmbn_net.h)
// ============================================================================

#[no_mangle]
pub extern "C" fn mmbn_net_create(cfg: MmbnNetConfig) -> *mut MmbnNetSession {
    match MmbnNetSession::new(cfg) {
        Ok(sess) => Box::into_raw(Box::new(sess)),
        Err(_) => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_destroy(sess: *mut MmbnNetSession) {
    if !sess.is_null() {
        drop(Box::from_raw(sess));
    }
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_add_local_input(
    sess: *mut MmbnNetSession,
    input: MmbnInput,
) -> i32 {
    let Some(s) = sess.as_mut() else { return 0 };
    if s.add_local_input(input) { 1 } else { 0 }
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_set_checksum(
    sess: *mut MmbnNetSession,
    frame: u32,
    hash: u64,
) {
    if let Some(s) = sess.as_mut() {
        s.set_checksum(frame, hash);
    }
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_build_packet(
    sess: *const MmbnNetSession,
    out_buf: *mut u8,
    out_cap: usize,
) -> usize {
    let Some(s) = sess.as_ref() else { return 0 };
    if out_buf.is_null() || out_cap < MAX_PACKET_SIZE {
        return 0;
    }
    let slice = slice::from_raw_parts_mut(out_buf, out_cap);
    s.build_packet(slice)
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_recv_packet(
    sess: *mut MmbnNetSession,
    buf: *const u8,
    len: usize,
) -> i32 {
    let Some(s) = sess.as_mut() else { return 0 };
    if buf.is_null() || len == 0 {
        return 0;
    }
    let slice = slice::from_raw_parts(buf, len);
    if s.recv_packet(slice) { 1 } else { 0 }
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_poll_event(
    sess: *mut MmbnNetSession,
    out_evt: *mut MmbnNetEvent,
) -> i32 {
    let Some(s) = sess.as_mut() else { return 0 };
    if out_evt.is_null() {
        return 0;
    }
    match s.poll_event() {
        Some(ev) => {
            *out_evt = ev;
            1
        }
        None => 0,
    }
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_current_frame(sess: *const MmbnNetSession) -> u32 {
    sess.as_ref().map_or(0, |s| s.current_frame())
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_confirmed_frame(sess: *const MmbnNetSession) -> i32 {
    sess.as_ref().map_or(-1, |s| s.confirmed_frame())
}

#[no_mangle]
pub unsafe extern "C" fn mmbn_net_rollback_count(sess: *const MmbnNetSession) -> u32 {
    sess.as_ref().map_or(0, |s| s.rollback_count())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    /// Minimal deterministic 2-player battle state to prove rollback convergence.
    #[derive(Clone, Default, PartialEq, Eq, Debug)]
    struct DummyBattle {
        p1_x: i32,
        p2_x: i32,
        p1_hp: i32,
        p2_hp: i32,
        rng: u32,
    }

    impl DummyBattle {
        fn step(&mut self, p1: MmbnInput, p2: MmbnInput) {
            if (p1.keys & 1) != 0 { self.p1_x += 1; }
            if (p1.keys & 2) != 0 { self.p2_hp -= 10 + p1.aux as i32; }
            if (p2.keys & 1) != 0 { self.p2_x += 1; }
            if (p2.keys & 2) != 0 { self.p1_hp -= 10 + p2.aux as i32; }
            self.rng = self.rng.wrapping_mul(1664525).wrapping_add(1013904223)
                ^ ((p1.keys as u32) | ((p2.keys as u32) << 16));
        }

        fn hash(&self) -> u64 {
            let mut buf = [0u8; 20];
            buf[0..4].copy_from_slice(&self.p1_x.to_le_bytes());
            buf[4..8].copy_from_slice(&self.p2_x.to_le_bytes());
            buf[8..12].copy_from_slice(&self.p1_hp.to_le_bytes());
            buf[12..16].copy_from_slice(&self.p2_hp.to_le_bytes());
            buf[16..20].copy_from_slice(&self.rng.to_le_bytes());
            fnv1a_64(&buf)
        }
    }

    fn drain_events(
        sess: &mut MmbnNetSession,
        state: &mut DummyBattle,
        saves: &mut HashMap<u32, DummyBattle>,
    ) -> Option<MmbnNetEvent> {
        let mut desync = None;
        while let Some(ev) = sess.poll_event() {
            match ev.kind {
                x if x == MmbnNetEventKind::SaveState as u32 => {
                    saves.insert(ev.frame, state.clone());
                }
                x if x == MmbnNetEventKind::LoadState as u32 => {
                    *state = saves.get(&ev.frame).expect("missing saved frame").clone();
                }
                x if x == MmbnNetEventKind::AdvanceFrame as u32 => {
                    state.step(ev.p1_input, ev.p2_input);
                    sess.set_checksum(ev.frame, state.hash());
                }
                x if x == MmbnNetEventKind::Desync as u32 => {
                    desync = Some(ev);
                }
                _ => {}
            }
        }
        desync
    }

    #[test]
    fn rollback_with_latency_and_packet_loss_converges_identically() {
        let mut p1 = MmbnNetSession::new(MmbnNetConfig {
            local_player: 0,
            input_delay: 1,
            max_rollback: 8,
            _pad: 0,
        })
        .unwrap();
        let mut p2 = MmbnNetSession::new(MmbnNetConfig {
            local_player: 1,
            input_delay: 1,
            max_rollback: 8,
            _pad: 0,
        })
        .unwrap();

        let mut s1 = DummyBattle { p1_hp: 1000, p2_hp: 1000, ..Default::default() };
        let mut s2 = s1.clone();
        let mut saves1 = HashMap::new();
        let mut saves2 = HashMap::new();

        // Simulated network queues with 3-frame latency + periodic packet drops.
        let mut in_flight_1to2: VecDeque<(u32, Vec<u8>)> = VecDeque::new();
        let mut in_flight_2to1: VecDeque<(u32, Vec<u8>)> = VecDeque::new();
        let mut pkt = [0u8; MAX_PACKET_SIZE];

        for tick in 0..90u32 {
            // Deliver packets that arrived on this tick.
            while in_flight_1to2.front().is_some_and(|(t, _)| *t <= tick) {
                let (_, data) = in_flight_1to2.pop_front().unwrap();
                assert!(p2.recv_packet(&data));
            }
            while in_flight_2to1.front().is_some_and(|(t, _)| *t <= tick) {
                let (_, data) = in_flight_2to1.pop_front().unwrap();
                assert!(p1.recv_packet(&data));
            }
            assert!(drain_events(&mut p1, &mut s1, &mut saves1).is_none());
            assert!(drain_events(&mut p2, &mut s2, &mut saves2).is_none());

            // Submit varied inputs for 80 ticks, then flush tail packets for 10 ticks.
            if tick < 80 {
                let i1 = MmbnInput { keys: ((tick % 5 == 0) as u16) | (((tick % 7 == 0) as u16) << 1), aux: (tick % 4) as u16 };
                let i2 = MmbnInput { keys: ((tick % 3 == 0) as u16) | (((tick % 11 == 0) as u16) << 1), aux: (tick % 3) as u16 };
                assert!(p1.add_local_input(i1));
                assert!(p2.add_local_input(i2));
                assert!(drain_events(&mut p1, &mut s1, &mut saves1).is_none());
                assert!(drain_events(&mut p2, &mut s2, &mut saves2).is_none());
            }

            // Drop every 4th packet to verify redundant 8-frame history recovery.
            if tick % 4 != 2 {
                let n1 = p1.build_packet(&mut pkt);
                in_flight_1to2.push_back((tick + 3, pkt[..n1].to_vec()));
            }
            if tick % 4 != 1 {
                let n2 = p2.build_packet(&mut pkt);
                in_flight_2to1.push_back((tick + 3, pkt[..n2].to_vec()));
            }
        }

        // Both peers must have executed real rollbacks and converged to identical state!
        assert!(p1.rollback_count() > 0);
        assert!(p2.rollback_count() > 0);
        assert_eq!(s1, s2);
        assert_eq!(s1.hash(), s2.hash());
    }

    #[test]
    fn detects_desync_via_checksum_mismatch() {
        let mut p1 = MmbnNetSession::new(MmbnNetConfig {
            local_player: 0,
            input_delay: 0,
            max_rollback: 8,
            _pad: 0,
        })
        .unwrap();
        let mut p2 = MmbnNetSession::new(MmbnNetConfig {
            local_player: 1,
            input_delay: 0,
            max_rollback: 8,
            _pad: 0,
        })
        .unwrap();

        p1.add_local_input(MmbnInput::default());
        p2.add_local_input(MmbnInput::default());
        while p1.poll_event().is_some() {}
        while p2.poll_event().is_some() {}

        // Confirm frame 0 on both peers first (desync checks only apply to confirmed frames).
        let mut pkt = [0u8; MAX_PACKET_SIZE];
        let n1 = p1.build_packet(&mut pkt);
        assert!(p2.recv_packet(&pkt[..n1]));
        let n2 = p2.build_packet(&mut pkt);
        assert!(p1.recv_packet(&pkt[..n2]));

        p1.set_checksum(0, 0x1111_2222_3333_4444);
        p2.set_checksum(0, 0xDEAD_BEEF_CAFE_BABE);

        let n = p2.build_packet(&mut pkt);
        assert!(p1.recv_packet(&pkt[..n]));

        let mut saw_desync = false;
        while let Some(ev) = p1.poll_event() {
            if ev.kind == MmbnNetEventKind::Desync as u32 {
                assert_eq!(ev.frame, 0);
                assert_eq!(ev.local_hash, 0x1111_2222_3333_4444);
                assert_eq!(ev.remote_hash, 0xDEAD_BEEF_CAFE_BABE);
                saw_desync = true;
            }
        }
        assert!(saw_desync);
    }
}
