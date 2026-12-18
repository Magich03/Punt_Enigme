# Foot-planted IK walk for Daniel's rig: heel strike -> flat -> heel off -> toe off -> swing.
# Feet are planted in ground distance s(t), so a walk driven by the real path speed does not slide.
import math
from rig import mmul, mT, mv, axang
def rx(d): return axang((1, 0, 0), d)
def rz(d): return axang((0, 0, 1), d)
def smooth(t): t = max(0.0, min(1.0, t)); return t * t * (3 - 2 * t)

class Gait:
    def __init__(self, rig, steps, s_of_t, first='r', track=6.6, lift=1.0):
        self.rig = rig; I = rig.idx; R = rig.rest; self.I = I; self.R = R
        self.S = steps; self.s = s_of_t; self.track = track; self.lift = lift
        hip = R[I['j:leg_r_thigh']][1]; knee = R[I['j:leg_r_calf']][1]; ank = R[I['j:leg_r_foot']][1]
        self.A = math.dist(hip, knee); self.Bl = math.dist(knee, ank); self.ankz = ank[2]
        # per foot list of plants: (land time, lift time, ground pos)
        self.plants = {'r': [], 'l': []}
        other = {'r': 'l', 'l': 'r'}; foot = first
        s0 = s_of_t(steps[0] - 1.0) if steps else s_of_t(0.0)
        for k, T in enumerate(steps):
            nxt = steps[k + 1] if k + 1 < len(steps) else T + (T - steps[k - 1] if k else 0.5)
            d = max(0.0, min(34.0, s_of_t(nxt) - s_of_t(T)))
            pos = s_of_t(T) + 0.5 * d
            prev_other = steps[k - 1] if k else T - 0.5
            gap = min(0.75, T - prev_other) if T - prev_other < 1.0 else 0.32
            lift_t = T - 0.8 * gap
            self.plants[foot].append((T, lift_t, pos))
            foot = other[foot]
        for f in 'rl': self.plants[f].insert(0, (-1e9, -1e9, s0))
    def foot(self, f, t, st):
        """returns (forward offset of the ankle vs pelvis, ankle height above flat, foot pitch, toe pitch, stance)"""
        P = self.plants[f]
        i = max(j for j in range(len(P)) if P[j][1] <= t) if any(p[1] <= t for p in P) else 0
        land, lift, pos = P[i]
        if t < land:      # swinging towards plant i from plant i-1
            prev = P[i - 1][2]; x = (t - lift) / max(1e-3, land - lift); e = smooth(x)
            g = prev + (pos - prev) * e
            d = abs(pos - prev)
            h = (1.0 + 0.13 * d) * self.lift * math.sin(math.pi * min(1, x)) ** 1.2
            pitch = 22 * (1 - smooth(x / 0.45)) - 12 * smooth((x - 0.55) / 0.45)
            return g - st, h, pitch, -pitch * 0.4 if x < 0.3 else 0.0, False
        # planted
        nxt = P[i + 1] if i + 1 < len(P) else None
        pitch = 0.0; toe = 0.0
        if land > -1e8:
            pitch = -12 * (1 - smooth((t - land) / 0.13))          # heel strike, foot rolls flat
        if nxt:
            ho = nxt[1] - (nxt[1] - land) * 0.35 if land > -1e8 else nxt[1] - 0.25
            if t > ho: pitch = 24 * smooth((t - ho) / max(1e-3, nxt[1] - ho)) * min(1.0, abs(nxt[2] - pos) / 14.0); toe = -pitch
        return pos - st, 0.0, pitch, toe, True
    def pose(self, t, sway=1.0, extra=None, rootxy=(0.0, 0.0)):
        """leg/pelvis/spine deltas and root offset (pelvis drop solved so the stance feet reach the ground)"""
        I, R = self.I, self.R; st = self.s(t)
        F = {f: self.foot(f, t, st) for f in 'rl'}
        stance = [f for f in 'rl' if F[f][4]]
        # weight shift / pelvis roll and yaw follow the swinging leg
        sw = 0.0
        for f, sg in (('r', 1), ('l', -1)):
            if not F[f][4]: sw += sg
        moving = min(1.0, abs(F['r'][0] - F['l'][0]) / 10.0 + (0 if len(stance) == 2 else 0.6))
        Dp = mmul(rz(3.5 * sway * (F['r'][0] - F['l'][0]) / 20.0), axang((0, 1, 0), -2.5 * sw * sway * moving))
        D = dict(extra or {}); D['j:pelvis'] = mmul(Dp, D['j:pelvis']) if 'j:pelvis' in D else Dp
        def targets(drop):
            W = self.rig.pose(D, (rootxy[0], rootxy[1], -drop))
            out = {}
            for f, sg in (('r', -1), ('l', 1)):
                fwd, h, pitch, toe, stn = F[f]
                hip = W[I['j:leg_%s_thigh' % f]][1]
                ank_flat = [sg * self.track, -fwd + rootxy[1], self.ankz + h]
                rest_ank = R[I['j:leg_%s_foot' % f]][1]
                if pitch > 0:       # rotate about the ball of the foot
                    ball = [ank_flat[0], ank_flat[1] - 5.9, ank_flat[2] - 3.6]
                    off = mv(rx(pitch), [0, 5.9, 3.6]); ank = [ball[j] + off[j] for j in range(3)]
                elif pitch < 0:     # about the heel
                    heel = [ank_flat[0], ank_flat[1] + 2.2, ank_flat[2] - 4.0]
                    off = mv(rx(pitch), [0, -2.2, 4.0]); ank = [heel[j] + off[j] for j in range(3)]
                else: ank = ank_flat
                out[f] = (hip, ank, pitch, toe, W)
            return out
        T = targets(0.0); drop = 0.5
        for f in 'rl':
            hip, ank, *_ = T[f]
            need = math.dist(hip, ank) - (self.A + self.Bl - 0.35)
            drop = max(drop, need * (hip[2] - ank[2]) / max(1e-3, math.dist(hip, ank)) + 0.4)
        return F, D, drop, targets
    def solve_legs(self, F, D, drop, targets):
        I, R = self.I, self.R
        T = targets(drop)
        for f in 'rl':
            hip, ank, pitch, toe, W = T[f]
            th, ca, ft, tt = ('j:leg_%s_%s' % (f, b) for b in ('thigh', 'calf', 'foot', 'foot_toe'))
            d = [ank[j] - hip[j] for j in range(3)]; L = max(1e-3, math.sqrt(sum(x * x for x in d)))
            L2 = min(L, self.A + self.Bl - 0.05); dn = [x / L for x in d]
            ca_ = max(-1, min(1, (self.A ** 2 + L2 ** 2 - self.Bl ** 2) / (2 * self.A * L2))); sa = math.sqrt(1 - ca_ * ca_)
            pole = [(-0.12 if f == 'r' else 0.12), -1.0, 0.0]
            pd = sum(pole[j] * dn[j] for j in range(3)); pn = [pole[j] - pd * dn[j] for j in range(3)]
            pl = math.sqrt(sum(x * x for x in pn)) or 1; pn = [x / pl for x in pn]
            knee = [hip[j] + dn[j] * self.A * ca_ + pn[j] * self.A * sa for j in range(3)]
            ankc = [hip[j] + dn[j] * L2 for j in range(3)]
            Pm = mmul(W[0][0], mT(R[0][0]))
            u0 = [R[I[ca]][1][j] - R[I[th]][1][j] for j in range(3)]
            D[th] = align(u0, mv(mT(Pm), [knee[j] - hip[j] for j in range(3)]))
            Mt = mmul(Pm, D[th])
            f0 = [R[I[ft]][1][j] - R[I[ca]][1][j] for j in range(3)]
            D[ca] = align(f0, mv(mT(mmul(Mt, D[th]) if False else Mt), [ankc[j] - knee[j] for j in range(3)]))
            Mc = mmul(Mt, D[ca])
            D[ft] = mmul(mT(Mc), rx(pitch))
            D[tt] = rx(toe)
        return D
def align(a, b):
    na = math.sqrt(sum(x * x for x in a)); nb = math.sqrt(sum(x * x for x in b))
    a = [x / na for x in a]; b = [x / nb for x in b]
    c = [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
    s = math.sqrt(sum(x * x for x in c)); d = sum(a[j] * b[j] for j in range(3))
    if s < 1e-8: return [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
    return axang(c, math.degrees(math.atan2(s, d)))

def path_distance(keys):
    """keys: [(t, (x,y,z))] linear path -> s(t) horizontal distance"""
    cum = [0.0]
    for k in range(1, len(keys)):
        (t0, a), (t1, b) = keys[k - 1], keys[k]; cum.append(cum[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    def s(t):
        if t <= keys[0][0]: return 0.0
        for k in range(1, len(keys)):
            if t <= keys[k][0]:
                t0, t1 = keys[k - 1][0], keys[k][0]; return cum[k - 1] + (cum[k] - cum[k - 1]) * (t - t0) / (t1 - t0)
        return cum[-1]
    return s
