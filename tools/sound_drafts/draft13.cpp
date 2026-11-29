// Build: g++ -std=c++17 -O2 -Isrc tools/sound_drafts/draft13.cpp -o draft13 && ./draft13 OUTDIR   (writes the WAVs)
// Sound drafts, round 13 (0.88.0): the Uydai Conclave's voice, in the manner of its lines (tools/lines/br.txt [uydai]) - desert
// seers who walk a path they have already foreseen: calm, unhurried, speaks of paths, signs, sand and stars.
// Built on the same helpers as rounds 10-12 (draft10.cpp: synth.cpp + grim.inc + grim2.inc).
#define DRAFT10_NO_MAIN
#include "draft10.cpp"

namespace audio {
namespace {

// UYDAI - the Conclave: two seers speaking as one, slow and level (a little apart in pitch and time - the second voice a
// breath behind, as if it already knew the words), desert wind rising under them, a glass chime (fulgurite) before they
// speak and a long soft echo over the dunes after
std::vector<float> uydaiVoice() {
    const uint32_t sd = 7323;
    VSpec s = vs(112.f, 0.12f, 3.7f, 0.92f, sd);
    s.breath = 0.18f, s.sway = 0.25f, s.cons = 0.35f, s.dur = 2.5f;
    std::vector<float> v = voice(s);
    VSpec seer = s;  // the second seer, a breath behind
    seer.f0 = 131.f, seer.form = 1.0f, seer.breath = 0.3f, seer.seed = sd + 3;
    addInto(v, voice(seer), 0.4f, 0.05f);
    // the wind over the sand: a bandpassed hiss swelling and fading
    {
        Noise nz(sd + 2);
        Band bd;
        const float n = float(v.size()) / float(R);
        for (size_t i = 0; i < v.size(); ++i) {
            const float t = float(i) / float(R);
            const float swell = 0.5f + 0.5f * std::sin(kTwoPi * 0.31f * t - 1.2f);
            v[i] += bd.bp(nz.next(), 380.f + 260.f * swell, 1800.f + 900.f * swell) * (0.02f + 0.03f * swell) * std::min(1.f, (n - t) / 0.3f);
        }
    }
    echo(v, 0.31f, 0.38f, 0.32f);  // the dunes answering
    // the glass chime, then the voices
    std::vector<float> out = silence(0.35f);
    addInto(out, chime(1480.f, 1.1f, sd + 5, 0.15f), 0.13f, 0.03f);
    addInto(out, chime(1975.f, 0.9f, sd + 6, 0.f), 0.07f, 0.12f);
    addInto(out, v, 1.f, 0.3f);
    return onAir(std::move(out), 0.016f, sd + 500);
}

}  // namespace
}  // namespace audio

int main(int argc, char** argv) {
    using namespace audio;
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::vector<float> v = uydaiVoice();
    bool bad = false;
    for (float s : v) bad |= !(s == s) || std::fabs(s) > 1e6f;
    const std::vector<int16_t> out = grim(v, 0.09f, 0.1f);  // as every voice (factionVoiceSound)
    double sq = 0;
    int peak = 0;
    for (int16_t s : out) sq += double(s) * s, peak = std::max(peak, std::abs(int(s)));
    std::printf("%-12s %4.2f s  peak %5d  rms %5.0f %s\n", "v_uydai", double(out.size()) / R, peak, std::sqrt(sq / double(std::max<size_t>(1, out.size()))), bad ? "BAD" : "");
    writeWav10(dir + "/v_uydai.wav", out);
    return 0;
}
