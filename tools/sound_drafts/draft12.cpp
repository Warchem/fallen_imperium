// Build: g++ -std=c++17 -O2 -Isrc tools/sound_drafts/draft12.cpp -o draft12 && ./draft12 OUTDIR   (writes the WAVs)
// Sound drafts, round 12 (0.87.0): the Qhet Republic's voice, in the manner of its lines (tools/lines/br.txt [qhet]) - a
// military republic of shock troops and quiet operatives: clipped, precise, speaks in operations and casualty reports.
// Built on the same helpers as rounds 10-11 (draft10.cpp: synth.cpp + grim.inc + grim2.inc).
#define DRAFT10_NO_MAIN
#include "draft10.cpp"

namespace audio {
namespace {

// a tactical headset: sample-and-hold at a lower rate and a few quantising steps (a light digital crunch), mixed in
void crunch(std::vector<float>& v, int hold, float steps, float mix) {
    float held = 0.f;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i % size_t(hold) == 0) held = std::round(v[i] * steps) / steps;
        v[i] = v[i] * (1.f - mix) + held * mix;
    }
}

// QHET - the Republic's command: a clipped, level commander's voice through a tactical headset (a light digital crunch), an
// encrypted data burst before it speaks (fast chirps), a click as the channel closes, and the far-off thud of artillery under
// the words
std::vector<float> qhetVoice() {
    const uint32_t sd = 7313;
    VSpec s = vs(102.f, 0.07f, 5.6f, 0.96f, sd);
    s.cons = 0.95f, s.punch = 0.7f, s.breath = 0.04f, s.dur = 2.2f;
    std::vector<float> v = voice(s);
    for (float& x : v) x = soft(x * 1.6f) * 0.85f;  // the headset's edge
    crunch(v, 3, 22.f, 0.35f);
    // distant artillery: two low thuds under the words
    for (float at : {0.55f, 1.45f}) {
        Buf b(0.6f);
        Ph a;
        Noise nz(sd + uint32_t(at * 100.f));
        OnePole lp;
        for (size_t i = 0; i < b.n(); ++i) {
            const float t = Buf::t(i);
            b.v[i] = (a.sine(46.f - 10.f * t) * 0.7f + lp.lp(nz.next(), 180.f) * 0.6f) * std::min(1.f, t / 0.01f) * fexp(-t / 0.18f);
        }
        addInto(v, b.v, 0.045f, at);
    }
    // the encrypted burst: 9 fast two-tone chirps, then the voice
    std::vector<float> out = silence(0.32f);
    Noise pick(sd + 7);
    for (int k = 0; k < 9; ++k) {
        Buf b(0.022f);
        Ph a;
        const float f0 = 1400.f + 1600.f * uni(pick), f1 = f0 * (uni(pick) < 0.5f ? 1.5f : 0.66f);
        for (size_t i = 0; i < b.n(); ++i) {
            const float t = Buf::t(i);
            b.v[i] = a.sq(f0 + (f1 - f0) * t / 0.022f, 0.5f) * passEnv(t, 0.022f, 0.15f) * 0.22f;
        }
        addInto(out, b.v, 0.6f, 0.02f + 0.026f * float(k));
    }
    addInto(out, v, 1.f, 0.3f);
    // the channel closes: a short click and a breath of static
    {
        Buf b(0.06f);
        Noise nz(sd + 9);
        Band bd;
        for (size_t i = 0; i < b.n(); ++i) {
            const float t = Buf::t(i);
            b.v[i] = (i < 40 ? 0.6f : 0.f) + bd.bp(nz.next(), 1800.f, 6000.f) * 0.25f * fexp(-t / 0.02f);
        }
        addInto(out, b.v, 0.5f, 0.3f + float(v.size()) / float(R) + 0.04f);
    }
    return onAir(std::move(out), 0.014f, sd + 500);
}

}  // namespace
}  // namespace audio

int main(int argc, char** argv) {
    using namespace audio;
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::vector<float> v = qhetVoice();
    bool bad = false;
    for (float s : v) bad |= !(s == s) || std::fabs(s) > 1e6f;
    const std::vector<int16_t> out = grim(v, 0.09f, 0.1f);  // as every voice (factionVoiceSound)
    double sq = 0;
    int peak = 0;
    for (int16_t s : out) sq += double(s) * s, peak = std::max(peak, std::abs(int(s)));
    std::printf("%-12s %4.2f s  peak %5d  rms %5.0f %s\n", "v_qhet", double(out.size()) / R, peak, std::sqrt(sq / double(std::max<size_t>(1, out.size()))), bad ? "BAD" : "");
    writeWav10(dir + "/v_qhet.wav", out);
    return 0;
}
