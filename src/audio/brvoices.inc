// The Blue Reverie voices (0.86.0, owner 2026-11-24 16:05-16:08: Pharad'n kept, Atokera v2 "more crystalline" and Belkosea v2
// "a higher British tone" kept) - included by synth.cpp inside its namespace, after grim2.inc. MADE by
// tools/sound_drafts/make_brvoices_inc.py from tools/sound_drafts/draft10.cpp + draft11.cpp, exactly as he approved them
// (the round-10 Atokera / Belkosea recipes he replaced stay in, unused). 0.87.0: + draft12.cpp, the Qhet (on the sound page to
// mark); 0.88.0: + draft13.cpp, the Uydai; 0.90.01: + draft14.cpp, the Mahact kings of Twilight's Fall. Same maths rule as synth.cpp.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
// ------------------------------------------------------------------ draft10.cpp

// a feedback comb: the voice rung through a short metal tube (living metal)
void comb(std::vector<float>& v, float hz, float fb, float mix) {
    const size_t d = std::max<size_t>(1, size_t(float(R) / hz));
    std::vector<float> line(d, 0.f);
    size_t j = 0;
    OnePole lp;
    for (float& x : v) {
        const float y = x + lp.lp(line[j], 5000.f) * fb;
        line[j] = y;
        j = (j + 1) % d;
        x = x * (1.f - mix) + y * mix * 0.5f;
    }
}
// the loudness of v, smoothed (to make other layers follow the words)
std::vector<float> follow(const std::vector<float>& v, float hz) {
    std::vector<float> e(v.size());
    OnePole lp;
    for (size_t i = 0; i < v.size(); ++i) e[i] = lp.lp(std::fabs(v[i]), hz);
    return e;
}

// ATOKERA - living metal: slow and patient, the voice ringing through metal, a singing-bowl hum swelling with the words and a
// soft forge strike before it speaks
std::vector<float> atokeraVoice() {
    const uint32_t sd = 7301;
    VSpec s = vs(98.f, 0.12f, 4.f, 0.9f, sd);
    s.chorus = 2, s.detune = 0.004f, s.spread = 0.004f, s.breath = 0.08f, s.dur = 2.5f;
    std::vector<float> v = voice(s);
    comb(v, 196.f, 0.62f, 0.55f);  // rung through metal
    // the hum: inharmonic bell partials (a struck bowl) following the voice
    const std::vector<float> env = follow(v, 6.f);
    Ph p1, p2, p3;
    for (size_t i = 0; i < v.size(); ++i)
        v[i] += env[i] * 2.2f * (p1.sine(98.f * 2.f) * 0.5f + p2.sine(98.f * 5.43f) * 0.22f + p3.sine(98.f * 8.93f) * 0.1f);
    // a soft forge strike first: metal, long ring
    std::vector<float> out = silence(0.25f);
    const float res[4] = {392.f, 1065.f, 2128.f, 3500.f};
    addInto(out, clank(res, 4, 40.f, 0.5f, sd + 1), 0.22f);
    addInto(out, v, 1.f, 0.2f);
    return onAir(std::move(out), 0.025f, sd + 500);
}

// BELKOSEA - the Allied States: a cold, regal commander on a secured military channel - level pitch, clipped, every stressed
// syllable an order; the channel's two-tone authentication first and a superweapon's power hum under the words
std::vector<float> belkoseaVoice() {
    const uint32_t sd = 7302;
    VSpec s = vs(108.f, 0.09f, 5.2f, 0.95f, sd);
    s.cons = 0.85f, s.punch = 0.6f, s.breath = 0.05f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    VSpec low = s;  // the weight under a regal voice: a quiet octave below, in step
    low.f0 = 54.f, low.form = 0.85f, low.cons = 0.f;
    addInto(v, voice(low), 0.25f);
    for (float& x : v) x = soft(x * 2.2f) * 0.75f;  // the command speaker, a little driven
    // the superweapon's power hum: a low mains drone with a slow charge in it
    Ph h1, h2;
    for (size_t i = 0; i < v.size(); ++i) {
        const float t = Buf::t(i);
        v[i] += (h1.saw(50.f) * 0.5f + h2.sine(100.f)) * 0.018f * (0.6f + 0.4f * clamp01(t / 2.f));
    }
    // the secured channel: two short square tones, then the voice
    std::vector<float> out = silence(0.3f);
    for (int k = 0; k < 2; ++k) {
        Buf b(0.07f);
        Ph a;
        OnePole lp;
        for (size_t i = 0; i < b.n(); ++i) b.v[i] = lp.lp(a.sq(k == 0 ? 1320.f : 990.f, 0.5f), 3000.f) * passEnv(Buf::t(i), 0.07f, 0.2f) * 0.3f;
        addInto(out, b.v, 0.7f, 0.02f + 0.1f * float(k));
    }
    addInto(out, v, 1.f, 0.27f);
    return onAir(std::move(out), 0.012f, sd + 500);
}

// PHARAD'N - the undying empire: a solemn, very slow voice from a tomb; the dead whisper every word back a moment after it
// (the legions), dust in the air, the stone hall ringing
std::vector<float> pharadnVoice() {
    const uint32_t sd = 7303;
    VSpec s = vs(74.f, 0.1f, 3.1f, 0.82f, sd);
    s.breath = 0.22f, s.rough = 0.18f, s.dur = 2.7f;
    std::vector<float> v = voice(s);
    VSpec dead = s;  // the dead, whispering it back
    dead.src = 1, dead.chorus = 3, dead.spread = 0.05f, dead.f0 = 90.f, dead.form = 0.95f;
    std::vector<float> w = voice(dead);
    addInto(v, w, 0.35f, 0.16f);
    // dust: a faint dry hiss
    Noise nz(sd + 2);
    Band bd;
    for (float& x : v) x += bd.bp(nz.next(), 2500.f, 7000.f) * 0.012f;
    echo(v, 0.23f, 0.42f, 0.4f);  // the tomb
    return onAir(std::move(v), 0.02f, sd + 500);
}


// ------------------------------------------------------------------ draft11.cpp

// a glass ping: a few high inharmonic partials, a fast strike and a long clear ring
std::vector<float> glassPing(float f, float tau, float dur) {
    Buf b(dur);
    Ph p1, p2, p3, p4;
    for (size_t i = 0; i < b.n(); ++i) {
        const float t = Buf::t(i);
        const float e = std::min(1.f, t / 0.002f) * fexp(-t / tau);
        b.v[i] = e * (p1.sine(f) * 0.55f + p2.sine(f * 2.32f) * 0.25f * fexp(-t / (tau * 0.6f)) + p3.sine(f * 4.25f) * 0.14f * fexp(-t / (tau * 0.35f)) +
                      p4.sine(f * 6.63f) * 0.07f * fexp(-t / (tau * 0.2f)));
    }
    return b.v;
}

// ATOKERA v2 ("more crystalline"): a clearer, higher voice with a glassy shimmer - rung through two high resonances
// instead of the low metal tube, a halo of glass partials singing with the words (a wet finger round a crystal glass),
// glints sparkling over them, and a crystal ping before it speaks in place of the forge strike
std::vector<float> atokeraVoice2() {
    const uint32_t sd = 7311;
    VSpec s = vs(118.f, 0.14f, 4.f, 1.04f, sd);
    s.chorus = 3, s.detune = 0.006f, s.spread = 0.003f, s.breath = 0.05f, s.dur = 2.5f;
    std::vector<float> v = voice(s);
    comb(v, 880.f, 0.7f, 0.45f);   // glassy resonances, high
    comb(v, 1318.5f, 0.55f, 0.3f);
    // the singing glass: high pure partials (a crystal glass's ring), following the voice, with a slow beat
    const std::vector<float> env = follow(v, 5.f);
    Ph g1, g2, g3, g4;
    for (size_t i = 0; i < v.size(); ++i) {
        const float t = Buf::t(i);
        const float beat = 0.75f + 0.25f * std::sin(kTwoPi * 3.1f * t);
        v[i] += env[i] * 1.6f * beat * (g1.sine(1760.f) * 0.32f + g2.sine(1764.f) * 0.32f + g3.sine(2637.f) * 0.18f + g4.sine(3951.f) * 0.08f);
    }
    // glints: small high pings scattered over the words
    Noise pick(sd + 3);
    const float dur = float(v.size()) / float(R);
    for (int k = 0; k < 14; ++k) {
        const float at = 0.15f + uni(pick) * (dur - 0.4f);
        const float f = 2400.f + 2600.f * uni(pick);
        addInto(v, glassPing(f, 0.08f + 0.1f * uni(pick), 0.4f), 0.05f + 0.05f * uni(pick), at);
    }
    // a crystal ping first, ringing on under the first words
    std::vector<float> out = silence(0.25f);
    addInto(out, glassPing(1568.f, 0.7f, 1.6f), 0.28f);
    addInto(out, v, 1.f, 0.2f);
    return onAir(std::move(out), 0.02f, sd + 500, 280.f, 5600.f);  // (a wider radio band: the sparkle survives it)
}

// BELKOSEA v2 ("a higher British tone"): the same cold commander on the secured channel, but higher and clipped in a
// clipped, received-pronunciation way - a lighter, brighter throat, a precise rise and fall on each phrase (not flat),
// crisp consonants, clean (no drive), no lower voice under it
std::vector<float> belkoseaVoice2() {
    const uint32_t sd = 7312;
    VSpec s = vs(138.f, 0.24f, 5.4f, 1.07f, sd);
    s.cons = 0.9f, s.punch = 0.45f, s.breath = 0.04f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    for (float& x : v) x = soft(x * 1.3f);  // only a touch of the speaker's edge
    Ph h1, h2;  // the superweapon's power hum, kept low
    for (size_t i = 0; i < v.size(); ++i) {
        const float t = Buf::t(i);
        v[i] += (h1.saw(50.f) * 0.5f + h2.sine(100.f)) * 0.014f * (0.6f + 0.4f * clamp01(t / 2.f));
    }
    std::vector<float> out = silence(0.3f);  // the secured channel's two tones
    for (int k = 0; k < 2; ++k) {
        Buf b(0.07f);
        Ph a;
        OnePole lp;
        for (size_t i = 0; i < b.n(); ++i) b.v[i] = lp.lp(a.sq(k == 0 ? 1320.f : 990.f, 0.5f), 3000.f) * passEnv(Buf::t(i), 0.07f, 0.2f) * 0.3f;
        addInto(out, b.v, 0.7f, 0.02f + 0.1f * float(k));
    }
    addInto(out, v, 1.f, 0.27f);
    return onAir(std::move(out), 0.012f, sd + 500);
}

// ------------------------------------------------------------------ draft12.cpp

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

// ------------------------------------------------------------------ draft13.cpp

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

// ------------------------------------------------------------------ draft14.cpp

// the Mahact undertone: the same words an octave (or so) beneath, darker - every king has it, at his own strength
void undertone(std::vector<float>& v, const VSpec& s, float mul, float form, float rough, float g) {
    VSpec low = s;
    low.f0 = s.f0 * mul, low.form = form, low.rough = rough, low.cons = 0.f, low.breath = 0.05f;
    addInto(v, voice(low), g);
}

// cut a long quiet tail: from where the sound last rises above `frac` of its loudest 50 ms, keep `keep` s and fade it out
std::vector<float> trimTail(std::vector<float> v, float frac = 0.03f, float keep = 0.35f) {
    const size_t w = size_t(0.05f * float(R));
    float top = 0.f;
    std::vector<float> rms;
    for (size_t i = 0; i + w <= v.size(); i += w) {
        double q = 0;
        for (size_t j = i; j < i + w; ++j) q += double(v[j]) * v[j];
        rms.push_back(float(std::sqrt(q / double(w))));
        top = std::max(top, rms.back());
    }
    size_t last = 0;
    for (size_t k = 0; k < rms.size(); ++k)
        if (rms[k] > top * frac) last = k;
    const size_t end = std::min(v.size(), (last + 1) * w + size_t(keep * float(R)));
    v.resize(end);
    fadeOut(v, keep);
    return v;
}

// small metal pings (coins): bright inharmonic rings, short
std::vector<float> coin(uint32_t seed, float pitch) {
    const float res[3] = {3150.f * pitch, 5080.f * pitch, 7420.f * pitch};
    return clank(res, 3, 90.f, 0.09f, seed);
}
// a spill of coins: pings closer and closer together, then a few last ones
std::vector<float> coinSpill(float dur, int n, uint32_t seed) {
    std::vector<float> out = silence(dur + 0.3f);
    Noise rn(seed);
    for (int k = 0; k < n; ++k) {
        const float u = float(k) / float(n);
        const float at = dur * (1.f - (1.f - u) * (1.f - u)) + 0.03f * uni(rn);
        addInto(out, coin(seed + 11u * uint32_t(k), 0.85f + 0.3f * uni(rn)), 0.5f * (1.f - 0.5f * u), at);
    }
    return out;
}
// a short, low, self-satisfied laugh: breathy voiced bursts falling in pitch
std::vector<float> chuckle(float f0, uint32_t seed) {
    Buf b(0.75f);
    Ph p;
    Noise nz(seed);
    BP f1, f2;
    f1.set(520.f, 4.f), f2.set(1400.f, 5.f);
    for (size_t i = 0; i < b.n(); ++i) {
        const float t = Buf::t(i);
        const float k = std::fmod(t, 0.19f) / 0.19f;  // three bursts, "heh heh heh"
        const float env = (t < 0.57f ? std::sin(3.14159f * std::min(1.f, k * 1.6f)) * (k < 0.62f ? 1.f : 0.f) : 0.f) * (1.f - t * 0.9f);
        const float f = f0 * (1.f - 0.18f * t);
        const float src = p.saw(f) * 0.6f + nz.next() * 0.5f;
        b.v[i] = (f1.run(src) * 0.9f + f2.run(src) * 0.4f) * env;
    }
    return b.v;
}
// a great wing beat: a whoosh with a soft thump at its start
std::vector<float> wingBeat(uint32_t seed) {
    std::vector<float> w = whoosh(0.42f, 160.f, 1100.f, 0.7f, 0.08f, seed);
    Buf th(0.25f);
    Ph p;
    for (size_t i = 0; i < th.n(); ++i) {
        const float t = Buf::t(i);
        th.v[i] = p.sine(62.f - 20.f * t) * fexp(-t * 18.f);
    }
    addInto(w, th.v, 0.5f);
    return w;
}
// a sword drawn: a steel scrape rising, then the blade ringing a long while
std::vector<float> swordDraw(uint32_t seed) {
    std::vector<float> out = silence(1.6f);
    std::vector<float> scrape = sweep(0.34f, 1800.f, 6200.f, seed);
    gain(scrape, 0.9f);
    addInto(out, scrape, 1.f);
    const float res[4] = {1180.f, 2963.f, 4410.f, 6120.f};
    addInto(out, clank(res, 4, 260.f, 0.9f, seed + 1), 0.55f, 0.3f);
    return out;
}
// electric sparks: short crackling bursts
void sparks(std::vector<float>& v, float rate, float amt, uint32_t seed) {
    Noise nz(seed), g(seed + 1);
    OnePole hp;
    float env = 0.f;
    for (size_t i = 0; i < v.size(); ++i) {
        if (uni(g) < rate / float(R)) env = 0.6f + 0.4f * uni(g);
        env *= 0.9965f;
        const float n = nz.next();
        const float h = n - hp.lp(n, 2500.f);
        v[i] += h * env * amt * (uni(g) < 0.35f ? 1.f : 0.25f);
    }
}
// a slow, very low rumble swelling and falling (the black hole behind Lurch; the sun's weight behind Aur)
void rumble(std::vector<float>& v, float f, float amt, float swellHz, uint32_t seed) {
    Ph a, b;
    Noise nz(seed);
    OnePole lp;
    for (size_t i = 0; i < v.size(); ++i) {
        const float t = Buf::t(i);
        const float sw = 0.55f + 0.45f * std::sin(kTwoPi * swellHz * t - 1.3f);
        v[i] += (a.sine(f) + 0.5f * b.sine(f * 1.5f) + 2.f * lp.lp(nz.next(), 60.f)) * amt * sw;
    }
}
// a slow phaser sweep (comb whose delay drifts): the floating, many-placed sound of Janovet's voices
void drift(std::vector<float>& v, float msLo, float msHi, float hz, float mix) {
    const size_t maxd = size_t(msHi * 0.001f * float(R)) + 2;
    std::vector<float> line(maxd, 0.f);
    size_t j = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        const float t = Buf::t(i);
        const float d = (msLo + (msHi - msLo) * (0.5f + 0.5f * std::sin(kTwoPi * hz * t))) * 0.001f * float(R);
        line[j] = v[i];
        const float rp = float(j) - d;
        const float r0 = rp < 0 ? rp + float(maxd) : rp;
        const size_t k0 = size_t(r0) % maxd, k1 = (k0 + 1) % maxd;
        const float fr = r0 - std::floor(r0);
        const float y = line[k0] * (1.f - fr) + line[k1] * fr;
        v[i] = v[i] * (1.f - mix) + (v[i] + y) * 0.5f * mix;
        j = (j + 1) % maxd;
    }
}

// AVARICE REX (yellow) - the gold king: rich, slow and pleased with himself, every word weighed like coin; a spill of coins
// before he speaks, a vault's long ring round his words, a low chuckle at the end
std::vector<float> avariceVoice() {
    const uint32_t sd = 7401;
    VSpec s = vs(86.f, 0.17f, 4.2f, 0.88f, sd);
    s.breath = 0.14f, s.sway = 0.22f, s.cons = 0.55f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.74f, 0.12f, 0.38f);
    echo(v, 0.14f, 0.34f, 0.28f);  // the vault
    std::vector<float> out = silence(0.2f);
    addInto(out, coinSpill(0.55f, 11, sd + 1), 0.32f);
    addInto(out, v, 1.f, 0.45f);
    addInto(out, chuckle(96.f, sd + 2), 0.55f, 0.45f + float(v.size()) / float(R) - 0.25f);
    addInto(out, coin(sd + 3, 1.1f), 0.18f, 0.45f + float(v.size()) / float(R) + 0.35f);  // a last coin
    return onAir(trimTail(std::move(out)), 0.018f, sd + 500);
}

// EL'NEN JANOVET (pink) - the floating helm: one voice coming from several places at once (his helms), a little apart in
// pitch and time and slowly drifting, high and airy above the Mahact's low one; a shimmer of the nebula round the words
std::vector<float> janovetVoice() {
    const uint32_t sd = 7402;
    VSpec s = vs(108.f, 0.14f, 4.6f, 0.98f, sd);
    s.chorus = 3, s.detune = 0.022f, s.spread = 0.035f, s.breath = 0.22f, s.sway = 0.3f, s.dur = 2.4f;
    std::vector<float> v = voice(s);
    VSpec hi = s;  // the farthest helm: an octave above, faint, a breath behind
    hi.f0 = 216.f, hi.form = 1.12f, hi.chorus = 1, hi.breath = 0.45f, hi.seed = sd + 3;
    addInto(v, voice(hi), 0.22f, 0.08f);
    undertone(v, s, 0.5f, 0.78f, 0.08f, 0.3f);
    drift(v, 2.f, 9.f, 0.35f, 0.7f);
    // the nebula's shimmer: soft high partials swelling with the words
    const std::vector<float> env = follow(v, 4.f);
    Ph a, b, c;
    for (size_t i = 0; i < v.size(); ++i)
        v[i] += env[i] * (a.sine(1318.f) * 0.5f + b.sine(1975.f) * 0.3f + c.sine(2637.f) * 0.2f) * 0.55f;
    echo(v, 0.23f, 0.42f, 0.35f);
    std::vector<float> out = silence(0.25f);
    addInto(out, chime(1318.f, 1.f, sd + 5, 0.f), 0.08f, 0.f);
    addInto(out, v, 1.f, 0.2f);
    return onAir(trimTail(std::move(out)), 0.014f, sd + 500);
}

// IL NA VIROSET (purple) - the winged king: a high, ringing, proclaiming voice that rises and falls like a herald's, two
// great wing beats before he speaks and the wind of them under his words
std::vector<float> virosetVoice() {
    const uint32_t sd = 7403;
    VSpec s = vs(118.f, 0.3f, 4.7f, 0.96f, sd);
    s.breath = 0.12f, s.sway = 0.35f, s.vib = 0.012f, s.vibHz = 5.2f, s.cons = 0.5f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.8f, 0.1f, 0.3f);
    {   // the wind of the wings, falling away under the words
        Noise nz(sd + 2);
        Band bd;
        const float n = float(v.size()) / float(R);
        for (size_t i = 0; i < v.size(); ++i) {
            const float t = Buf::t(i);
            v[i] += bd.bp(nz.next(), 300.f, 1500.f) * 0.05f * fexp(-t * 1.2f) * std::min(1.f, (n - t) / 0.3f);
        }
    }
    echo(v, 0.19f, 0.36f, 0.3f);  // a high hall
    std::vector<float> out = silence(0.1f);
    addInto(out, wingBeat(sd + 4), 0.45f, 0.f);
    addInto(out, wingBeat(sd + 5), 0.4f, 0.42f);
    addInto(out, v, 1.f, 0.72f);
    return onAir(trimTail(std::move(out)), 0.016f, sd + 500);
}

// IL SAI LAKOE (green) - the bone king of the deep wood: very slow and ancient, a growl and a whisper speaking together like
// wind through bone, old wood creaking, leaves stirring; the forest goes quiet as he starts
std::vector<float> lakoeVoice() {
    const uint32_t sd = 7404;
    VSpec s = vs(68.f, 0.1f, 3.3f, 0.8f, sd);
    s.rough = 0.45f, s.breath = 0.3f, s.cons = 0.45f, s.dur = 2.6f;
    std::vector<float> v = voice(s);
    VSpec wh = s;  // the whisper beside it, through the hollow of the skull
    wh.src = 1, wh.f0 = 140.f, wh.form = 1.05f, wh.rough = 0.f, wh.seed = sd + 3;
    addInto(v, voice(wh), 0.5f, 0.02f);
    undertone(v, s, 0.5f, 0.7f, 0.35f, 0.32f);
    comb(v, 110.f, 0.45f, 0.3f);  // a hollow skull
    overlayCreak(v, 0.32f, sd + 4);
    echo(v, 0.27f, 0.3f, 0.25f);  // the trees
    std::vector<float> out = silence(0.15f);
    std::vector<float> leaves = rustle(1.1f, sd + 5);
    fadeOut(leaves, 0.6f);
    addInto(out, leaves, 0.35f, 0.f);
    addInto(out, v, 1.f, 0.55f);
    return onAir(trimTail(std::move(out)), 0.02f, sd + 500);
}

// RADIANT AUR (orange) - the sun king: a warm, booming voice that fills the hall, a strong Mahact voice under it, a solar
// flare roaring up before he speaks and its fire still burning low under the words, a bright bell of light at the end
std::vector<float> aurVoice() {
    const uint32_t sd = 7405;
    VSpec s = vs(94.f, 0.2f, 4.5f, 0.97f, sd);
    s.breath = 0.08f, s.punch = 0.35f, s.cons = 0.55f, s.sway = 0.15f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.76f, 0.15f, 0.5f);
    for (float& x : v) x = soft(x * 1.6f) * 0.85f;  // a big voice, a little driven
    {   // the fire under it
        std::vector<float> f = fire(float(v.size()) / float(R), 0.4f, sd + 2, false);
        addInto(v, f, 0.12f);
    }
    echo(v, 0.12f, 0.32f, 0.28f);
    std::vector<float> out = silence(0.1f);
    std::vector<float> flare = fire(0.9f, 0.8f, sd + 3, false);
    fadeOut(flare, 0.4f);
    addInto(out, flare, 0.4f, 0.f);
    addInto(out, riser(0.55f, 180.f, 900.f, sd + 4), 0.18f, 0.f);
    addInto(out, v, 1.f, 0.6f);
    addInto(out, fmBell(784.f, 1.4f, 1.6f, 0.22f, 0.8f), 0.07f, 0.6f + float(v.size()) / float(R) - 0.6f);
    return onAir(trimTail(std::move(out)), 0.016f, sd + 500);
}

// RADIANT AUR v2 (owner 15:23 marks: "I can barely hear his voice, but I like the direction") - the same sun king with his
// voice brought forward: a little brighter and clearer (presence lifted round 1-3 kHz), the Mahact voice beneath lighter, the
// flare over before he speaks, no fire under the words (a few embers crackling instead), less hall
float rmsOf(const std::vector<float>& v) {
    double q = 0;
    for (float x : v) q += double(x) * x;
    return float(std::sqrt(q / double(std::max<size_t>(1, v.size()))));
}
std::vector<float> aurVoice2() {
    const uint32_t sd = 7405;
    VSpec s = vs(96.f, 0.22f, 4.5f, 1.0f, sd);
    s.breath = 0.05f, s.punch = 0.4f, s.cons = 0.5f, s.sway = 0.15f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.78f, 0.12f, 0.3f);
    {   // presence: lift the band the words live in
        Band bd;
        for (float& x : v) x += bd.bp(x, 900.f, 3200.f) * 0.35f;
    }
    for (float& x : v) x = soft(x * 1.3f) * 0.9f;
    const float voiceRms = rmsOf(v);
    // no fire under the words any more - only a few embers crackling now and then
    sparks(v, 3.f, 0.05f * voiceRms / 0.045f, sd + 2);
    const float fireG = 0.f;
    echo(v, 0.1f, 0.25f, 0.2f);
    std::vector<float> out = silence(0.05f);
    std::vector<float> flare = fire(0.7f, 0.8f, sd + 3, false);
    fadeOut(flare, 0.35f);
    addInto(out, flare, 0.35f * voiceRms / std::max(1e-6f, rmsOf(flare)), 0.f);
    addInto(out, riser(0.5f, 180.f, 900.f, sd + 4), 0.1f, 0.f);
    addInto(out, v, 1.f, 0.68f);
    addInto(out, fmBell(784.f, 1.4f, 1.6f, 0.22f, 0.8f), 0.05f, 0.68f + float(v.size()) / float(R) - 0.6f);
    std::fprintf(stderr, "aur v2: voice rms %.4f, fire gain %.3f\n", voiceRms, fireG);
    return onAir(trimTail(std::move(out)), 0.012f, sd + 500);
}

// RADIANT AUR v3 (owner 15:46 note: "Let's remove the solar flare. Have his voice booming with religious fervor") - the sun
// king as a prophet of his own light: no flare, no fire; a booming, preaching voice - slower, emphatic, big pitch swings that
// climb at the ends of phrases, a tremble of vibrato on the held vowels, a full low body - the Mahact voice beneath, a soft
// choir swelling under the words and a cathedral round them, a temple bell as he finishes
std::vector<float> choirUnder(const std::vector<float>& v, float f0, uint32_t seed) {
    // a sung "aah" chord (root, fifth, octave, tenth), slightly out of tune between its voices, following the speaker's
    // loudness slowly
    const std::vector<float> env = follow(v, 1.6f);
    std::vector<float> out(v.size(), 0.f);
    const float notes[4] = {f0, f0 * 1.5f, f0 * 2.f, f0 * 2.52f};
    Ph ph[8];
    BP fa, fb, fc;
    fa.set(720.f, 3.f), fb.set(1150.f, 4.f), fc.set(2550.f, 6.f);
    Noise nz(seed);
    for (size_t i = 0; i < v.size(); ++i) {
        const float t = Buf::t(i);
        float src = 0.f;
        for (int k = 0; k < 4; ++k) {
            const float vib = 1.f + 0.006f * std::sin(kTwoPi * (4.7f + 0.4f * float(k)) * t + float(k));
            src += ph[k].saw(notes[k] * vib * 1.003f) + ph[k + 4].saw(notes[k] * vib * 0.997f);
        }
        src = src * 0.12f + nz.next() * 0.04f;
        out[i] = (fa.run(src) + fb.run(src) * 0.6f + fc.run(src) * 0.25f) * env[i] * 6.f;
    }
    return out;
}
std::vector<float> aurVoice3() {
    const uint32_t sd = 7415;
    VSpec s = vs(100.f, 0.38f, 3.9f, 0.98f, sd);
    s.breath = 0.05f, s.punch = 0.65f, s.cons = 0.5f, s.sway = 0.25f, s.vib = 0.02f, s.vibHz = 5.4f, s.dur = 2.6f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.78f, 0.1f, 0.3f);
    {   // booming: a full low body under the voice, and presence for the words
        OnePole lo;
        Band bd;
        for (float& x : v) x = x + lo.lp(x, 260.f) * 0.7f + bd.bp(x, 900.f, 3200.f) * 0.3f;
    }
    for (float& x : v) x = soft(x * 1.5f) * 0.85f;
    const float voiceRms = rmsOf(v);
    std::vector<float> ch = choirUnder(v, 100.f, sd + 2);
    addInto(v, ch, 0.22f * voiceRms / std::max(1e-6f, rmsOf(ch)));
    echo(v, 0.19f, 0.38f, 0.26f);  // the cathedral
    echo(v, 0.31f, 0.25f, 0.16f);
    std::vector<float> out = silence(0.12f);
    addInto(out, v, 1.f, 0.f);
    addInto(out, fmBell(523.f, 1.4f, 1.4f, 0.3f, 1.0f), 0.05f, 0.12f + s.dur - 0.15f);  // the temple bell as his words end
    return onAir(trimTail(std::move(out)), 0.012f, sd + 500);
}

// RADIANT AUR v4 (owner 15:49 note: "Replace the solar flare with light religious bells. Remove the bell at the end") - v3's
// booming, fervent voice; before it, where the flare was, light altar bells shaken three times (a cluster of small bright bells
// each time, a little softer each shake); no bell at the end
std::vector<float> altarBells(uint32_t seed) {
    std::vector<float> out = silence(1.4f);
    Noise rn(seed);
    const float bells[3] = {1568.f, 2093.f, 2637.f};  // G6, C7, E7: three small bells on one handle
    for (int shake = 0; shake < 3; ++shake) {
        const float at = 0.18f * float(shake);
        const float g = 1.f - 0.22f * float(shake);
        for (int b = 0; b < 3; ++b) {
            const float jitter = 0.012f * float(b) + 0.01f * uni(rn);
            addInto(out, fmBell(bells[b] * (1.f + 0.004f * rn.next()), 2.76f, 0.9f, 0.16f, 0.6f), 0.33f * g, at + jitter);
        }
    }
    return out;
}
std::vector<float> aurVoice4() {
    const uint32_t sd = 7415;  // the same voice as v3
    VSpec s = vs(100.f, 0.38f, 3.9f, 0.98f, sd);
    s.breath = 0.05f, s.punch = 0.65f, s.cons = 0.5f, s.sway = 0.25f, s.vib = 0.02f, s.vibHz = 5.4f, s.dur = 2.6f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.78f, 0.1f, 0.3f);
    {
        OnePole lo;
        Band bd;
        for (float& x : v) x = x + lo.lp(x, 260.f) * 0.7f + bd.bp(x, 900.f, 3200.f) * 0.3f;
    }
    for (float& x : v) x = soft(x * 1.5f) * 0.85f;
    const float voiceRms = rmsOf(v);
    std::vector<float> ch = choirUnder(v, 100.f, sd + 2);
    addInto(v, ch, 0.22f * voiceRms / std::max(1e-6f, rmsOf(ch)));
    echo(v, 0.19f, 0.38f, 0.26f);
    echo(v, 0.31f, 0.25f, 0.16f);
    std::vector<float> bells = altarBells(sd + 7);
    echo(bells, 0.19f, 0.3f, 0.2f);  // the same cathedral
    std::vector<float> out = silence(0.06f);
    addInto(out, bells, 0.35f * voiceRms / std::max(1e-6f, rmsOf(bells)), 0.f);
    addInto(out, v, 1.f, 0.62f);
    return onAir(trimTail(std::move(out)), 0.012f, sd + 500);
}

// RUBY MONARCH (red) - the machine monarch: cold, clipped and imperious, the voice threaded through his cables (a light ring
// modulation, a power hum), sparks crackling along them, a power-up whine before he speaks and a relay's clack after
std::vector<float> rubyVoice() {
    const uint32_t sd = 7406;
    VSpec s = vs(92.f, 0.09f, 5.1f, 0.93f, sd);
    s.cons = 0.8f, s.punch = 0.55f, s.breath = 0.04f, s.dur = 2.2f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.78f, 0.1f, 0.35f);
    {   // threaded through the cables: a light ring modulation, mixed in
        Ph rm;
        for (float& x : v) x = x * 0.7f + x * rm.sine(47.f) * 0.45f;
    }
    for (float& x : v) x = soft(x * 2.f) * 0.8f;
    {   // the power hum
        Ph h1, h2;
        for (size_t i = 0; i < v.size(); ++i) v[i] += (h1.saw(60.f) * 0.4f + h2.sine(120.f)) * 0.016f;
    }
    sparks(v, 5.f, 0.12f, sd + 2);
    echo(v, 0.09f, 0.25f, 0.2f);
    std::vector<float> out = silence(0.1f);
    {   // power-up: a whine rising, sparks on it
        Buf b(0.55f);
        Ph p;
        for (size_t i = 0; i < b.n(); ++i) {
            const float t = Buf::t(i);
            b.v[i] = (p.saw(glide(90.f, 760.f, t, 0.5f)) * 0.4f) * smooth01(t / 0.1f) * (1.f - smooth01((t - 0.42f) / 0.12f));
        }
        sparks(b.v, 18.f, 0.25f, sd + 3);
        addInto(out, b.v, 0.3f, 0.f);
    }
    addInto(out, v, 1.f, 0.58f);
    const float res[3] = {820.f, 2100.f, 3900.f};  // the relay
    addInto(out, clank(res, 3, 40.f, 0.06f, sd + 4), 0.22f, 0.58f + float(v.size()) / float(R) + 0.05f);
    return onAir(trimTail(std::move(out)), 0.022f, sd + 500);
}

// SAINT OF SWORDS (blue) - the knight king: clear, noble and measured, every word placed like a blade; a sword drawn and
// ringing before he speaks, the ring hanging in a cathedral hall under his words
std::vector<float> saintVoice() {
    const uint32_t sd = 7407;
    VSpec s = vs(110.f, 0.13f, 4.6f, 0.97f, sd);
    s.cons = 0.75f, s.breath = 0.06f, s.punch = 0.25f, s.dur = 2.3f;
    std::vector<float> v = voice(s);
    undertone(v, s, 0.5f, 0.8f, 0.05f, 0.28f);
    {   // the blade's hum under the words
        const std::vector<float> env = follow(v, 3.f);
        Ph a, b;
        for (size_t i = 0; i < v.size(); ++i) v[i] += (a.sine(220.f) * 0.6f + b.sine(330.7f) * 0.4f) * env[i] * 0.3f;
    }
    echo(v, 0.21f, 0.45f, 0.32f);  // the cathedral
    std::vector<float> out = silence(0.05f);
    addInto(out, swordDraw(sd + 2), 0.5f, 0.f);
    addInto(out, v, 1.f, 0.62f);
    return onAir(trimTail(std::move(out)), 0.014f, sd + 500);
}

// SICKENING LURCH (black) - the flesh king: many wet throats speaking out of step, the pitch lurching and sagging as if the
// body under it shifted, a gasp before and after; a black hole's deep rumble under it all
std::vector<float> lurchVoice() {
    const uint32_t sd = 7408;
    VSpec s = vs(72.f, 0.34f, 3.9f, 0.74f, sd);
    s.chorus = 3, s.detune = 0.035f, s.spread = 0.03f, s.rough = 0.6f, s.breath = 0.25f, s.cons = 0.35f, s.dur = 2.4f;
    std::vector<float> v = voice(s);
    VSpec hi = s;  // a thin wrong voice in it, out of step
    hi.f0 = 150.f, hi.form = 1.08f, hi.chorus = 1, hi.rough = 0.2f, hi.seed = sd + 3, hi.backwards = true;
    addInto(v, voice(hi), 0.25f, 0.06f);
    undertone(v, s, 0.5f, 0.66f, 0.7f, 0.4f);
    {   // the lurch: the whole voice sags and lifts (a slow, uneven tape-like wobble of its loudness and tone)
        OnePole lp;
        for (size_t i = 0; i < v.size(); ++i) {
            const float t = Buf::t(i);
            const float l = 0.5f + 0.5f * std::sin(kTwoPi * 0.9f * t) * std::sin(kTwoPi * 0.37f * t + 1.f);
            v[i] = lp.lp(v[i], 900.f + 2600.f * l) * (0.75f + 0.35f * l);
        }
    }
    rumble(v, 34.f, 0.06f, 0.4f, sd + 4);
    echo(v, 0.17f, 0.3f, 0.22f);
    // a gasp before and after: a breath drawn in through a wet throat
    auto gasp = [&](uint32_t seed, float g) {
        Buf b(0.45f);
        Noise nz(seed);
        BP f1;
        f1.set(700.f, 2.5f);
        for (size_t i = 0; i < b.n(); ++i) {
            const float t = Buf::t(i);
            b.v[i] = f1.run(nz.next()) * std::sin(3.14159f * clamp01(t / 0.42f)) * g;
        }
        return b.v;
    };
    std::vector<float> out = silence(0.05f);
    addInto(out, gasp(sd + 5, 0.5f), 1.f, 0.f);
    addInto(out, v, 1.f, 0.4f);
    addInto(out, gasp(sd + 6, 0.35f), 1.f, 0.4f + float(v.size()) / float(R) - 0.1f);
    return onAir(trimTail(std::move(out)), 0.02f, sd + 500);
}

// ------------------------------------------------------------------ the table
// the Blue Reverie factions' places in kFactions (65..69) and their voices
struct BrVoice { const char* key; std::vector<float> (*make)(); };
const BrVoice kBrVoices[] = {
    {"uydai", uydaiVoice}, {"pharadn", pharadnVoice}, {"qhet", qhetVoice}, {"atokera", atokeraVoice2}, {"belkosea", belkoseaVoice2},
};
// (0.90.01, owner 2026-11-29 21:17 "Negotiation heads weren't implemented ingame") the eight Mahact kings of Twilight's Fall, kFactions
// 70-77, with the voices he kept on 2026-11-26 15:55 ("V3 of aur is good. The rest all looks good!")
const BrVoice kTfVoices[] = {
    {"redtf", rubyVoice},       {"orangetf", aurVoice3},     {"yellowtf", avariceVoice}, {"greentf", lakoeVoice},
    {"bluetf", saintVoice},     {"purpletf", virosetVoice},  {"pinktf", janovetVoice},   {"blacktf", lurchVoice},
};
constexpr int kBrVoiceFirst = 65, kBrVoiceCount = int(sizeof kBrVoices / sizeof kBrVoices[0]);
constexpr int kTfVoiceFirst = kBrVoiceFirst + kBrVoiceCount, kTfVoiceCount = int(sizeof kTfVoices / sizeof kTfVoices[0]);
const BrVoice* brVoiceOf(int f) {
    if (f >= kBrVoiceFirst && f < kBrVoiceFirst + kBrVoiceCount) return &kBrVoices[f - kBrVoiceFirst];
    if (f >= kTfVoiceFirst && f < kTfVoiceFirst + kTfVoiceCount) return &kTfVoices[f - kTfVoiceFirst];
    return nullptr;
}
std::vector<int16_t> brVoiceSound(int f) {
    const BrVoice* v = brVoiceOf(f);
    if (!v || !v->make) return {};
    return grim(v->make(), 0.09f, 0.1f);  // (mastered as every voice: factionVoiceSound)
}
const char* brVoiceKey(int f) {
    const BrVoice* v = brVoiceOf(f);
    return v ? v->key : "";
}
#pragma GCC diagnostic pop
