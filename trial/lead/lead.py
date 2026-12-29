"""Lockstep over a relay in virtual time: how long do two machines wait for each other, and how late is an order?

Every seat sends exactly one bundle per step, in order. When its clock says that step n is due, a seat sends its bundles
up to n + LEAD, then runs n as soon as every seat's bundle for it is here. It may change its own lead at any time without asking (send two bundles in one
step, or none), so no agreement is needed for a change. Lines are streams (TCP): a late packet holds the later ones.
The result does not depend on how busy the computer is: no real clock is read."""
import heapq, random, sys

def war(legs, lead, adapt, minutes=20, seed=1, hold=20, skew=300.0, top=8, STEP=100.0):
    """legs: per seat (one-way ms seat<->relay, jitter ms, loss 0..1). Returns stalls/min, ms waited/min, longest, mean lead."""
    rnd = random.Random(seed)
    n = len(legs)
    now = 0.0
    seq = 0
    q = []
    up = [0.0] * n; down = [0.0] * n          # when the stream's last byte lands
    def trip(k, t, last):
        base, jit, loss = legs[k]
        d = base + rnd.expovariate(1 / jit) if jit else base
        if rnd.random() < loss:
            d += max(200.0, 4 * base)         # a lost packet is sent again after about this long
        last[k] = max(last[k], t + d)
        return last[k]
    have = [[-1] * n for _ in range(n)]       # have[me][seat]: newest step whose bundle is here
    sent = [-1] * n; done = [-1] * n
    want = [lead] * n
    calm = [0] * n
    due = [k * skew for k in range(n)]        # when the next step may run
    stall = [0] * n; waited = [0.0] * n; longest = 0.0
    leadsum = 0; leadn = 0
    end = minutes * 60000.0
    def push(t, what, *a):
        nonlocal seq
        seq += 1
        heapq.heappush(q, (t, seq, what, a))
    def send(k, t):
        while sent[k] < done[k] + 1 + want[k]:
            sent[k] += 1
            have[k][k] = sent[k]
            at = trip(k, t, up)
            push(at, 'relay', k, sent[k], tell[k])
        tell[k] = 0
    tell = [0] * n
    for k in range(n):
        push(due[k], 'due', k)
    waiting = [None] * n
    def step(k, t):
        nonlocal leadsum, leadn, longest
        s = done[k] + 1
        send(k, t)
        if min(have[k]) < s:
            if waiting[k] is None:
                waiting[k] = t
            return
        if waiting[k] is not None:
            w = t - waiting[k]
            waiting[k] = None
            if s > 10000 / STEP:                       # the first 10 s are the settling
                stall[k] += w > 1; waited[k] += w; longest = max(longest, w)
            if adapt and w > 20:
                tell[k] = 1; calm[k] = 0
                want[k] = min(top, want[k] + 1)
        else:
            calm[k] += 1
            if adapt and calm[k] >= hold * 1000 / STEP:
                calm[k] = 0
                want[k] = max(2, want[k] - 1)
        done[k] = s
        leadsum += want[k]; leadn += 1
        push(t + STEP, 'due', k)
    while q:
        now, _, what, a = heapq.heappop(q)
        if now > end:
            break
        if what == 'due':
            step(a[0], now)
        elif what == 'relay':
            k, s, told = a
            for o in range(n):
                if o != k:
                    push(trip(o, now, down), 'in', o, k, s, told)
        else:
            o, k, s, told = a
            have[o][k] = max(have[o][k], s)
            if adapt and told:
                calm[o] = 0
                want[o] = min(top, want[o] + 1)
            if waiting[o] is not None:
                step(o, now)
    m = minutes * n
    return sum(stall) / m, sum(waited) / m, longest, leadsum / leadn, min(done)

LINES = {
    'same town      10 ms': [(10, 2, .001)] * 2,
    'same country   20 ms': [(20, 5, .002)] * 2,
    'Europe         40 ms': [(40, 8, .005)] * 2,
    'poor wifi      40 ms': [(40, 30, .02)] * 2,
    'over an ocean 100 ms': [(30, 5, .002), (100, 15, .01)],
    'both far      120 ms': [(120, 20, .01)] * 2,
}
if __name__ == '__main__':
    only = sys.argv[1:]                       # "100" or "50": the length of a step in ms
    for ms in [float(x) for x in only] or [100.0]:
        print('a step of %.0f ms\n%-22s %-9s %9s %12s %9s %10s' % (ms, 'line (one way a leg)', 'lead', 'waits/min', 'ms wait/min', 'longest', 'mean lead'))
        top = int(800 / ms)
        for name, legs in LINES.items():
            for lead, adapt in ((2, 0), (3, 0), (4, 0), (6, 0), (3, 1)):
                r = [war(legs, lead, adapt, seed=s, top=top, STEP=ms) for s in range(1, 5)]
                a = [sum(x[i] for x in r) / len(r) for i in range(4)]
                print('%-22s %-9s %9.1f %12.0f %9.0f %7.1f' % (name, 'adaptive' if adapt else lead, a[0], a[1], max(x[2] for x in r), a[3]))
