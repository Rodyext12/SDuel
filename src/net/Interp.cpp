// Smooth movement for other players: plays their snapshots back a little in the past.

#include "Interp.hpp"

#include "../core/Utils.hpp"

void TrailClear(Fighter& f) { f.trail.n = 0; }

Vector3 TrailNewest(const Fighter& f) { return f.trail.n > 0 ? f.trail.s[f.trail.n - 1].pos : f.pos; }

void TrailSnap(Fighter& f, float t, Vector3 pos, float yaw, float pitch) {
    f.trail.n = 0;
    TrailAdd(f, t, pos, yaw, pitch);
    f.pos = pos; f.yaw = yaw; f.pitch = pitch;
}

void TrailAdd(Fighter& f, float t, Vector3 pos, float yaw, float pitch) {
    NetTrail& tr = f.trail;
    if (tr.n > 0 && t <= tr.s[tr.n - 1].t) return;  // late or repeated packet: we already have something newer
    if (tr.n == NetTrail::CAP) {
        for (int i = 1; i < tr.n; i++) tr.s[i - 1] = tr.s[i];
        tr.n--;
    }
    tr.s[tr.n++] = {t, pos, yaw, pitch};
    if (tr.n == 1) tr.playT = t - INTERP_DELAY;
}

void TrailStep(Fighter& f, float dt) {
    NetTrail& tr = f.trail;
    if (tr.n == 0) return;
    const NetSample& last = tr.s[tr.n - 1];

    // Our playback clock runs at normal speed and gently follows the sender's clock, so small timing
    // wobbles don't show. If it's far off (a long hiccup), it simply jumps.
    tr.playT += dt;
    const float err = (last.t - INTERP_DELAY) - tr.playT;
    if (fabsf(err) > 0.3f) tr.playT += err;
    else tr.playT += err * Clamp(dt * 2.f, 0.f, 1.f);
    const float t = tr.playT;

    NetSample out = last;
    if (t <= tr.s[0].t) {
        out = tr.s[0];
    } else if (t >= last.t) {
        // Past the newest packet: keep going the same way for a moment.
        if (tr.n >= 2) {
            const NetSample& prev = tr.s[tr.n - 2];
            const float span = last.t - prev.t;
            if (span > 1e-4f) {
                const float ex = std::min(t - last.t, INTERP_EXTRAP) / span;
                out.pos = Vector3Add(last.pos, Vector3Scale(Vector3Subtract(last.pos, prev.pos), ex));
                out.yaw = last.yaw + WrapAngle(last.yaw - prev.yaw) * ex;
                out.pitch = Clamp(last.pitch + (last.pitch - prev.pitch) * ex, -1.5f, 1.5f);
            }
        }
    } else {
        // Between two packets: blend.
        int i = 0;
        while (i + 1 < tr.n && tr.s[i + 1].t <= t) i++;
        const NetSample &a = tr.s[i], &b = tr.s[i + 1];
        const float k = (t - a.t) / std::max(b.t - a.t, 1e-4f);
        out.pos = Vector3Lerp(a.pos, b.pos, k);
        out.yaw = a.yaw + WrapAngle(b.yaw - a.yaw) * k;
        out.pitch = Lerp(a.pitch, b.pitch, k);
    }
    f.pos = out.pos;
    f.yaw = out.yaw;
    f.pitch = out.pitch;
}
