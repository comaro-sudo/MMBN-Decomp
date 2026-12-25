"""WP-D5: models of BN4_PA_CHECK_ROW, the original (one * stands in once) and the patched rule
(any number of *, the other codes one run). Run alone it checks that the new rule accepts every
hand the old one accepts and adds only hands with two or three *. pa_emu.py runs the real code."""
import itertools
S = 26
def orig(codes):                      # faithful to BN4_PA_CHECK_ROW (0x0801F46A), ids assumed equal
    n = len(codes); used = 0
    for i in range(n):
        c = codes[i]; base = codes[0]
        if base == S:
            base = codes[1] - 1
            if base < 0: base = 0
        if (c - base) * 2 == 2 * i:   # lsls r1,#1 ; cmp r1,r2 (r2 = 2i)
            continue
        if c != S or used: return False
        used = S
    return True
def new(codes):                       # proposed: any number of *, others one consecutive run
    base = None
    for i, c in enumerate(codes):
        if c == S: continue
        b = c - i
        if b < 0 or (base is not None and b != base): return False
        base = b
    return True
if __name__ == "__main__":
    codes = list(range(26)) + [S]
    lost, gained = [], []
    for t in itertools.product(codes, repeat=3):
        o, n = orig(t), new(t)
        if o and not n: lost.append(t)
        if n and not o: gained.append(t)
    f = lambda t: ''.join('*' if c == S else chr(65 + c) for c in t)
    print("hands accepted before but not after:", len(lost), [f(t) for t in lost[:10]])
    print("newly accepted:", len(gained), sorted({''.join('*' if c==S else 'x' for c in t) for t in gained}), [f(t) for t in gained[:8]])
    print("orig accepts ***?", orig((S,S,S)), " new:", new((S,S,S)))
    assert not lost, "the new rule rejects a hand the original accepts"
    assert all(sum(c == S for c in t) >= 2 for t in gained), "a newly accepted hand has fewer than two *"
    print("PASS")
