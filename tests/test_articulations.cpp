// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The fretting hand's articulations (03/12/2026): a note born from the left hand (hammer-on, pull-off, tap) is no
// stroke of the right hand; a slide is stopped by each fret wire in turn; a bend raises every mode with the tension,
// up to what the finger can reach there (bend network); a vibrato across the string only rises above the note, along
// it (nylon) it goes around it; what the finger bends goes on when another finger lands. The roll's text keeps them,
// and older songs still open.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "../core/offline_renderer.hpp"
#include "../core/performance.hpp"
#include "../core/voice.hpp"
#include "support/rigs.hpp"

using namespace grmg;
using namespace grmg::models;

static int failures = 0, checks = 0;
static void check(bool ok, const char *what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

static const double SR = 48000.0;

// the amplitude near f from a to b seconds (Goertzel, Hann window)
static double partial(const std::vector<double> &y, double a, double b, double f)
{
    const size_t i0 = (size_t)(a * SR), i1 = std::min(y.size(), (size_t)(b * SR));
    const double w = 2 * PI * f / SR;
    double re = 0.0, im = 0.0;
    for (size_t i = i0; i < i1; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos(2 * PI * (double)(i - i0) / (double)(i1 - i0));
        re += h * y[i] * std::cos(w * (double)i);
        im += h * y[i] * std::sin(w * (double)i);
    }
    return std::hypot(re, im);
}

// the pitch (Hz) of the strongest component within +-300 cents of `guess`, from a to b seconds, to the cent
static double pitch(const std::vector<double> &y, double a, double b, double guess)
{
    double best = guess, top = -1.0;
    for (double c = -300.0; c <= 300.0; c += 1.0)
    {
        const double f = guess * std::pow(2.0, c / 1200.0), v = partial(y, a, b, f);
        if (v > top)
        {
            top = v;
            best = f;
        }
    }
    return best;
}

static double cents(double f, double ref) { return 1200.0 * std::log2(f / ref); }

static RollNote note(int string, int fret, double start, double length, int attack = RollNote::picked)
{
    RollNote n;
    n.string = string;
    n.fret = fret;
    n.start = start;
    n.length = length;
    n.attack = attack;
    return n;
}

static Song song_of(const std::vector<RollNote> &notes, double tempo = 120.0)
{
    Song s;
    s.bars = 2;
    s.tempo = tempo;
    s.notes = notes;
    s.sort();
    return s;
}

static std::unique_ptr<Performance> compile(const Song &song, std::shared_ptr<const Model> m)
{
    Compiler c;
    CompileOptions o;
    o.tempo = song.tempo;
    return c.compile(song, std::move(m), o);
}

static int count(const Performance &p, int string, EventType type, Kind kind = Kind::strike)
{
    int k = 0;
    for (const auto &e : p.events)
        k += e.string == string && e.type == type && (type != EventType::pluck || e.pluck.kind == kind);
    return k;
}

// a string struck at `fret`, its bridge force: `before` s, then `act` on the voice, then `after` s
template <class Act>
static std::vector<double> voice_run(const Model &m, int string, int fret, double before, Act act, double after, StringVoice &v)
{
    Pluck p;
    p.string = string;
    p.fret = fret;
    p.place = m.place[(size_t)string][(size_t)fret];
    p.gain = 0.5;
    p.tau = 1e-4;
    v.start(p, m.body, m.losses[(size_t)string], m.s.brightness, SR);
    std::vector<double> y((size_t)((before + after) * SR), 0.0);
    const size_t half = (size_t)(before * SR);
    v.render(y.data(), (int)half);
    act(v);
    for (size_t at = half; at < y.size(); at += 256)
        v.render(y.data() + at, (int)std::min<size_t>(256, y.size() - at));
    return y;
}

int main()
{
    auto settings = rigs::named("lead"); // an electric guitar's strings: a plain G
    auto model = std::make_shared<Model>();
    model->solve(settings, SR, nullptr, true);
    const Model &m = *model;

    // ---- the bend network: an open string cannot be bent, up the neck the finger reaches further than at the nut,
    // a full tone is within reach of a player on the high strings
    {
        check(m.bend_reach[5][0] == 0.0, "an open string cannot be bent");
        check(m.bend_reach[5][12] > m.bend_reach[5][1], "the finger bends further up the neck than at the first fret");
        check(m.bend_reach[5][12] >= 2.0 && m.bend_reach[5][12] <= 4.0, "a high E at the 12th fret: a tone and more, not past two");
        check(m.bend_reach[3][7] >= 1.5, "a plain G string at the 7th fret bends a tone and a half");
        Model acoustic;
        acoustic.solve(rigs::named("acoustic"), SR, nullptr, false);
        const auto &pad = acoustic.fingers[1];
        const auto wire = FrettingHand::wire(acoustic, 1, 5, 6, pad.speed, 1, nullptr);
        const double pressure = FRET_FINGER_FORCE * acoustic.s.fretting_pressure;
        check(pad.deflection > 0 && std::abs(pad.deflection * acoustic.tension[1] - pressure * pad.transfer) < 1e-5,
              "finger pressure and string tension determine the normal deflection");
        const auto render = [&](Pluck p, int block)
        {
            auto voice = std::make_unique<StringVoice>();
            voice->start(p, acoustic.body, acoustic.losses[1], acoustic.s.brightness, SR);
            std::vector<double> out(512);
            for (int k = 0; k < 512; k += block)
                voice->render(out.data() + k, std::min(block, 512 - k));
            return out;
        };
        const auto split = render(wire, 7), whole = render(wire, 512);
        double error = 0, peak = 0;
        for (size_t j = 0; j < split.size(); ++j)
        {
            peak = std::max(peak, std::abs(split[j]));
            error = std::max(error, std::abs(split[j] - whole[j]));
        }
        // An ordinary landing with the same displacement and release should
        // reproduce the entire bridge signal, including its first arrival.
        auto landing = FrettingHand::land(acoustic, 1, 6, wire.gain * Y_REF / acoustic.action[6].h, nullptr);
        landing.tau = wire.tau;
        const auto modal = render(landing, 512);
        double extra = 0;
        for (size_t j = 0; j < modal.size(); ++j)
            extra = std::max(extra, std::abs(modal[j] - whole[j]));
        check(peak > 0 && extra < 1e-8, "a wire excites the string without a separate bridge knock");
        check(error < 1e-8, "a fret crossing sounds the same across audio block boundaries");
        check(acoustic.bend_reach[3][7] < m.bend_reach[3][7], "a wound G (an acoustic's) bends less than a plain one");
        std::printf("bend reach (semitones): high E fret 1 %.2f, 12 %.2f; G fret 7 %.2f (acoustic's wound G %.2f); low E fret 5 %.2f\n",
                    m.bend_reach[5][1], m.bend_reach[5][12], m.bend_reach[3][7], acoustic.bend_reach[3][7], m.bend_reach[0][5]);
    }

    // ---- the voice bends: every partial follows the tension (the fundamental by sqrt(k))
    {
        StringVoice v;
        const double f0 = m.place[3][7].f1;
        const auto y = voice_run(m, 3, 7, 0.4, [](StringVoice &s)
                                 { s.bend(200.0, 0.15); }, 0.6, v);
        const double before = cents(pitch(y, 0.1, 0.4, f0), f0), after = cents(pitch(y, 0.65, 1.0, f0), f0);
        std::printf("bend 200 cents: %.1f -> %.1f cents\n", before, after);
        check(std::abs(after - before - 200.0) < 4.0, "a bend of a tone raises the note by a tone");
        // a finger lands while the string is bent: it stays bent
        StringVoice w;
        Pluck land;
        land.string = 3;
        land.fret = 9;
        land.place = m.place[3][9];
        land.kind = Kind::land;
        w.start(land, m.body, m.losses[3], m.s.brightness, SR, no_pickups(), &v);
        check(std::abs(w.cents() - 200.0) < 0.5, "a finger landing on a bent string keeps the bend");
    }

    // ---- the vibrato: across the string only above the note, along it (nylon) around it
    for (bool axial : {false, true})
    {
        StringVoice v;
        double lo = 1e9, hi = -1e9;
        voice_run(m, 3, 7, 0.05, [&](StringVoice &s)
                  { s.vibrato(40.0, 5.5, axial); }, 0.01, v);
        std::vector<double> sink(256, 0.0);
        for (int k = 0; k < 400; ++k)
        {
            v.render(sink.data(), 256);
            if (k > 100)
            { // once it reached its depth
                lo = std::min(lo, v.cents());
                hi = std::max(hi, v.cents());
            }
        }
        std::printf("vibrato %s: %.1f .. %.1f cents\n", axial ? "axial" : "lateral", lo, hi);
        check(std::abs(hi - lo - 40.0) < 2.0, "a vibrato of 40 cents swings 40 cents");
        check(axial ? std::abs(lo + 20.0) < 1.5 : lo > -0.5, axial ? "along the string: around the note" : "across the string: never below the note");
    }

    // ---- a hammer-on and a pull-off: no stroke, a finger lands then leaves, the first note is never damped
    {
        const auto perf = compile(song_of({note(2, 5, 0.0, 1.0), note(2, 7, 1.0, 1.0, RollNote::legato),
                                           note(2, 5, 2.0, 1.0, RollNote::legato)}),
                                  model);
        check(count(*perf, 2, EventType::pluck, Kind::strike) == 1, "hammer-on and pull-off: one stroke only");
        bool hammer = false, pull = false, early_damp = false;
        for (const auto &e : perf->events)
        {
            if (e.string != 2)
                continue;
            hammer |= e.type == EventType::pluck && e.pluck.kind == Kind::land && e.pluck.fret == 7 && e.pluck.gain > 0.0 &&
                      std::abs(e.beat - 1.0) < 0.05;
            pull |= e.type == EventType::pluck && e.pluck.kind == Kind::lift && e.pluck.fret == 5 && e.pluck.gain > 0.0 &&
                    std::abs(e.beat - 2.0) < 0.05;
            early_damp |= e.type == EventType::damp && e.beat > 0.2 && e.beat < 2.9;
        }
        check(hammer, "a hammer-on: the finger slams onto the 7th fret on the beat");
        check(pull, "a pull-off: the finger leaves for the 5th fret and plucks the string");
        check(!early_damp, "the notes are held to one another (no damp between them)");
        // heard: the hammered note sounds at its pitch, not much softer than the struck one. The finger lands on a
        // ringing string: its impulse adds to the vibration at whatever phase the string is in, from -13 to +5 dB.
        // So the landing is heard at several instants (tempos) and the levels averaged (power), each note read at its
        // own pitch (a fretted note sounds a few cents sharp, FrettedIntonation: read off it, a short window loses
        // decibels that are not in the sound)
        double power = 0.0, worst_cents = 0.0;
        const double tempos[] = {112.0, 114.0, 116.0, 118.0, 120.0, 122.0, 124.0, 126.0};
        for (double tempo : tempos)
        {
            OfflineRenderer r(settings, SR);
            const double spb = 60.0 / tempo;
            const auto take = r.render_song(song_of({note(2, 5, 0.0, 1.0), note(2, 7, 1.0, 1.0, RollNote::legato)}, tempo), 1, 0.2);
            const double f5 = r.model().place[2][5].f1, f7 = r.model().place[2][7].f1;
            const double p5 = pitch(take.force, 0.2 * spb, 0.9 * spb, f5), p7 = pitch(take.force, 1.2 * spb, 1.9 * spb, f7);
            const double ratio = partial(take.force, 1.2 * spb, 1.9 * spb, p7) / partial(take.force, 0.2 * spb, 0.9 * spb, p5);
            power += ratio * ratio / (double)std::size(tempos);
            worst_cents = std::max(worst_cents, std::abs(cents(p7, f7)));
        }
        const double drop = 10.0 * std::log10(power);
        std::printf("hammer-on: %.1f dB against the struck note (average over its landing phases), pitch at most %.1f cents off the 7th fret\n",
                    drop, worst_cents);
        // how loud against the struck note is not measured yet: the finger's landing time decides it (TAU_LAND), and
        // slammed from the action's height the string can ring as loud as a pick leaves it (KANBAN, noted 09/12/2026)
        check(std::abs(drop) < 15.0, "a hammered note: within 15 dB of the struck one");
        check(worst_cents < 8.0, "a hammered note at its fret's pitch");
    }

    {
        constexpr int tap = RollNote::tap;
        auto pair = song_of({note(1, 7, 0, 1, tap), note(4, 9, 0, 1, tap)});
        check(impossible_moments(pair, true).empty(), "two tapped strings can skip other strings");
        for (auto &n : pair.notes)
            n.attack = RollNote::picked;
        check(!impossible_moments(pair, true).empty(), "a pick still cannot skip strings in a sweep");
        auto seq = song_of({note(2, 8, 0, 1), note(2, 6, 1, 1, tap), note(2, 6, 2, 1, tap)});
        auto perf = compile(seq, model);
        const auto bothLand = [&perf]()
        {
            int hits = 0;
            for (const auto &e : perf->events)
                if (e.string == 2 && e.type == EventType::pluck && e.pluck.kind == Kind::land &&
                    e.pluck.fret == 6 && e.pluck.gain > 0)
                    for (int beat : {1, 2})
                        if (std::abs(e.beat - beat) < 0.05)
                            hits |= beat;
            return hits == 3;
        };
        check(bothLand() &&
              count(*perf, 2, EventType::pluck, Kind::strike) == 1, "descending and repeated taps both land");
        seq.notes.front().end = RollNote::stop;
        seq.notes.front().length = 0.1;
        perf = compile(seq, model);
        check(bothLand(), "a stopped note does not suppress later taps");
        seq.notes.front().dead = true;
        perf = compile(seq, model);
        check(bothLand(), "a dead note does not suppress later taps");
        Song copy;
        check(copy.from_text(seq.to_text()) && copy.notes.back().attack == tap, "the tap is a saved attack");
    }

    // ---- a tap: a legato note with nothing ringing before it is a finger hammering a still string
    {
        const auto perf = compile(song_of({note(4, 9, 1.0, 1.0, RollNote::legato)}), model);
        check(count(*perf, 4, EventType::pluck, Kind::strike) == 0 && count(*perf, 4, EventType::pluck, Kind::land) == 1,
              "a tap: no stroke, one finger landing");
    }

    {
        const auto &pad = m.fingers[1];
        check(pad.retain > 0 && pad.retain < 1 &&
              std::abs(pad.retain * pad.retain + pad.transfer * pad.transfer - 1) < 1e-5,
              "finger network splits the energy between retention and transfer");
        auto guitar = std::make_shared<Model>(m);
        guitar->s.finger_noises = true;
        const auto hit = FrettingHand::wire(*guitar, 1, 5, 6, pad.speed, 1, nullptr);
        guitar->s.finger_noises = false;
        const auto quiet = FrettingHand::wire(*guitar, 1, 5, 6, pad.speed, 1, nullptr);
        check(hit.gain > 0 && quiet.gain == 0,
              "wire excitation follows the finger noise switch");
    }

    // ---- a slide: the fret wires stop the string one after the other, up to the note on its beat
    {
        const auto perf = compile(song_of({note(1, 5, 0.0, 1.0), note(1, 9, 1.0, 1.0, RollNote::slide)}), model);
        std::vector<int> frets;
        std::vector<double> beats;
        for (const auto &e : perf->events)
            if (e.string == 1 && e.type == EventType::pluck && e.pluck.kind == Kind::land && e.beat > 0.5)
            {
                frets.push_back(e.pluck.fret);
                beats.push_back(e.beat);
            }
        check(frets == std::vector<int>({6, 7, 8, 9}), "a slide from the 5th to the 9th fret passes the 6th, 7th, 8th");
        check(std::is_sorted(beats.begin(), beats.end()) && !beats.empty() && beats.back() <= 1.0 + 1e-9 && beats.front() > 0.5,
              "the slide arrives on the note's beat");
        check(count(*perf, 1, EventType::pluck, Kind::strike) == 1, "a slide is no stroke");
        check(!perf->squeaks.empty() && !perf->squeaks.front().empty() && perf->squeaks.front().back() == 0,
              "wound slide releases its contact continuously");
        const auto fast = FrettingHand::wire(m, 1, 5, 6, 2 * m.fingers[1].speed, 1, nullptr);
        const auto nominal = FrettingHand::wire(m, 1, 5, 6, m.fingers[1].speed, 1, nullptr);
        check(fast.gain == nominal.gain && fast.tau < nominal.tau, "fast slides shorten contacts without increasing depth beyond full pressure");
        // down: lifts
        const auto down = compile(song_of({note(1, 9, 0.0, 1.0), note(1, 7, 1.0, 1.0, RollNote::slide)}), model);
        check(count(*down, 1, EventType::pluck, Kind::lift) >= 2, "a slide down: the string lengthens fret by fret");
        // from below, nothing before it: struck lower, then up to the note
        const auto in = compile(song_of({note(1, 7, 0.0, 1.0, RollNote::slide)}), model);
        int struck = -1, last = -1;
        for (const auto &e : in->events)
            if (e.string == 1 && e.type == EventType::pluck)
            {
                if (e.pluck.kind == Kind::strike)
                    struck = e.pluck.fret;
                else if (e.pluck.kind == Kind::land)
                    last = e.pluck.fret;
            }
        check(struck == 7 - SLIDE_IN_FRETS && last == 7, "a slide from below: struck three frets lower, slid up to the note");
    }

    // ---- a bend in the roll: its points become the finger's glides, as far as the finger reaches
    {
        RollNote n = note(3, 7, 0.0, 2.0);
        n.bend = {{0.0, 0.0}, {0.25, 2.0}, {1.0, 2.0}};
        const auto perf = compile(song_of({n}), model);
        std::vector<Event> bends;
        for (const auto &e : perf->events)
            if (e.type == EventType::bend)
                bends.push_back(e);
        check(bends.size() == 3 && std::abs(bends[1].cents - 200.0) < 1e-6 && std::abs(bends[1].seconds - 0.25) < 1e-6,
              "a bend's points: up a tone over a quarter of the note");
        // heard: the note ends a tone over the same note unbent (which a hard attack already raises a little)
        OfflineRenderer r(settings, SR);
        const double f = r.model().place[3][7].f1;
        const double up = cents(pitch(r.render_song(song_of({n}), 1, 0.1).force, 0.6, 0.95, f), f);
        const double plain = cents(pitch(r.render_song(song_of({note(3, 7, 0.0, 2.0)}), 1, 0.1).force, 0.6, 0.95, f), f);
        std::printf("bent note: %.1f cents over the unbent one (%.1f cents off its fret)\n", up - plain, plain);
        check(std::abs(up - plain - 200.0) < 3.0, "the bent note sounds a tone up");
        // too far for the finger: held to its reach
        RollNote far = note(5, 1, 0.0, 1.0);
        far.bend = {{0.0, 0.0}, {0.5, 4.0}};
        const auto clamp = compile(song_of({far}), model);
        double top = 0.0;
        for (const auto &e : clamp->events)
            if (e.type == EventType::bend)
                top = std::max(top, e.cents);
        check(m.bend_reach[5][1] < 4.0 && top > 0.0 && std::abs(top - 100.0 * m.bend_reach[5][1]) < 1e-9,
              "a bend past the finger's reach stops at it");
        // a hammer-on after a bent note starts from its fret
        RollNote after = note(3, 9, 2.0, 1.0, RollNote::legato);
        const auto line = compile(song_of({n, after}), model);
        double last_bend = -1.0;
        for (const auto &e : line->events)
            if (e.type == EventType::bend && e.beat >= 1.9)
                last_bend = e.cents;
        check(last_bend == 0.0, "a legato note after a bent one starts unbent");
    }

    // ---- a vibrato in the roll: the finger rocks at its own rate; none on an open string
    {
        RollNote n = note(3, 7, 0.0, 2.0);
        n.vibrato = 0.5;
        RollNote open = note(2, 0, 0.0, 2.0);
        open.vibrato = 0.5;
        const auto perf = compile(song_of({n, open}), model);
        int on = 0, on_open = 0;
        for (const auto &e : perf->events)
            if (e.type == EventType::vibrato && e.cents > 0)
            {
                on += e.string == 3 && std::abs(e.cents - 50.0) < 1e-6 && e.rate > 4.0 && e.rate < 7.0;
                on_open += e.string == 2;
            }
        check(on == 1, "a vibrato of half a tone at a player's rate");
        check(on_open == 0, "no vibrato on an open string");
    }

    // ---- the roll's text: articulations kept, older songs still open
    {
        RollNote n = note(3, 7, 0.5, 1.5, RollNote::slide);
        n.bend = {{0.0, 0.5}, {0.75, 1.5}};
        n.vibrato = 0.25;
        Song s = song_of({note(3, 5, 0.0, 0.5), n});
        Song back;
        check(back.from_text(s.to_text()), "an articulated song reads back");
        const auto &b = back.notes.back();
        check(b.attack == RollNote::slide && b.bend.size() == 2 && std::abs(b.bend[1].semitones - 1.5) < 1e-9 &&
                  std::abs(b.bend[1].at - 0.75) < 1e-9 && std::abs(b.vibrato - 0.25) < 1e-9,
              "attack, bend and vibrato kept");
        check(back.notes.front().attack == RollNote::picked && back.notes.front().bend.empty(), "a plain note stays plain");
        Song old;
        check(old.from_text("grm-guitar-roll 1\nbars 1 4 100\nnote 2 3 0 1 0.8 0 0 0\nnote 1 5 1 1 0.8 0 0\n") &&
                  old.notes.size() == 2 && old.notes[0].attack == RollNote::picked && old.notes[1].vibrato == 0.0,
              "an older song opens");
    }

    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
