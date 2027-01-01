#include "jubelle/tone_kernel/tone.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <type_traits>
#include <vector>

using namespace jubelle::tone_kernel;
namespace {
constexpr double tau = 2.0 * std::numbers::pi_v<double>;
std::vector<float> read(PitchedVoice& v, std::size_t n) {
    std::vector<float> out(n);
    for (auto& x : out) x=v.next();
    return out;
}
std::vector<float> read(DrumVoice& v, std::size_t n) {
    std::vector<float> out(n);
    for (auto& x : out) x=v.next();
    return out;
}
double rms(const std::vector<float>& a) {
    double sum=0;
    for (const double x : a) sum += x*x;
    return std::sqrt(sum/static_cast<double>(a.size()));
}
double bin(const std::vector<float>& a, double hz, double rate) {
    double re=0, im=0;
    for (std::size_t i=0;i<a.size();++i) {
        const double p=tau*hz*static_cast<double>(i)/rate;
        re += static_cast<double>(a[i])*std::cos(p);
        im += static_cast<double>(a[i])*std::sin(p);
    }
    return (re*re+im*im)/static_cast<double>(a.size()*a.size());
}
std::size_t crossings(const std::vector<float>& v, std::size_t from, std::size_t to) {
    std::size_t n=0;
    for (std::size_t i=from+1;i<to;++i) if (v[i-1]<0.0f && v[i]>=0.0f) ++n;
    return n;
}
} // namespace

TEST_CASE("SPEC-070-R-40 R-34 pitch equation and millibel gain at kernel boundaries", "[tone]") {
    REQUIRE(pitch_hz(69,0)); CHECK(*pitch_hz(69,0)==440);
    CHECK(std::abs(*pitch_hz(81,0)-880)<1e-9);
    CHECK(std::abs(*pitch_hz(57,0)-220)<1e-9);
    CHECK(std::abs(*pitch_hz(69,.5)-452.8929841231365)<1e-9);
    CHECK(std::abs(*pitch_hz(60,0)-261.6255653005986)<1e-9);
    CHECK_FALSE(pitch_hz(128,0));
    CHECK_FALSE(pitch_hz(69,std::numeric_limits<double>::infinity()));
    CHECK_FALSE(pitch_hz(69,std::numeric_limits<double>::quiet_NaN()));
    CHECK_FALSE(pitch_hz(69,1e300));
    CHECK_FALSE(pitch_hz(69,-1e300));
    CHECK(*loudness_gain(0)==1);
    CHECK(std::abs(*loudness_gain(600)-1.9952623149688795)<1e-12);
    CHECK(std::abs(*loudness_gain(-600)-0.5011872336272722)<1e-12);
    CHECK_FALSE(loudness_gain(max_loudness_mb+1)); CHECK_FALSE(loudness_gain(min_loudness_mb-1));
}

TEST_CASE("SPEC-070-R-42 R-34 pitched ADSR timing, harmonics and reference RMS", "[tone]") {
    struct Expect { Family family; unsigned attack_ms, decay_ms, release_ms; double sustain_db, second; };
    constexpr std::array expected{
        Expect{Family::woodwind,25,60,60,-2,.35}, Expect{Family::brass,20,80,60,-2,.80},
        Expect{Family::strings,45,80,90,-1,.55}};
    for (const auto& t : expected) {
        PitchedVoice voice;
        REQUIRE(voice.start({48000,69,0,0,t.family,101}));
        REQUIRE(voice.active()); CHECK(voice.partial_count()==8); CHECK(voice.envelope()==0);
        const unsigned a=t.attack_ms*48u, d=t.decay_ms*48u, r=t.release_ms*48u;
        CHECK(voice.next()==0.0f);
        (void)read(voice,a/2u-1u); CHECK(std::abs(voice.envelope()-.5)<1e-12);
        (void)read(voice,a/2u); CHECK(voice.envelope()==1);
        (void)read(voice,d/2u); CHECK(std::abs(voice.envelope()-std::pow(10.0,t.sustain_db/40.0))<1e-10);
        (void)read(voice,d/2u); CHECK(std::abs(voice.envelope()-std::pow(10.0,t.sustain_db/20.0))<1e-10);
        const auto samples=read(voice,48000);
        CHECK(std::abs(rms(samples)-.1)<1e-5);
        CHECK(std::abs(std::sqrt(bin(samples,880,48000)/bin(samples,440,48000))-t.second)<1e-5);
        const double release_at=voice.envelope(); voice.release(); CHECK(voice.envelope()==release_at);
        (void)read(voice,r/2u); CHECK(std::abs(voice.envelope()/release_at-std::pow(10.0,-30.0/20.0))<1e-9);
        (void)read(voice,r/2u); CHECK(std::abs(voice.envelope()/release_at-.001)<1e-9);
        REQUIRE(voice.active());
        (void)read(voice,r*2u); CHECK_FALSE(voice.active()); CHECK(voice.next()==0.0f);
    }
    PitchedVoice falling;
    REQUIRE(falling.start({48000,69,0,0,Family::falling,202}));
    CHECK(std::abs(rms(read(falling,12000))-.1)<.002);
    const double earlier=falling.envelope();
    (void)read(falling,48000); CHECK(std::abs(falling.envelope()/earlier-std::pow(10.0,-12.0/20.0))<1e-8);
    (void)read(falling,48000*8u); CHECK_FALSE(falling.active());
}

TEST_CASE("SPEC-070-R-42 R-43 seeded oscillator, cutoff and continuity at granted rates", "[tone]") {
    static_assert(std::is_trivially_copyable_v<PitchedVoice>);
    static_assert(std::is_trivially_copyable_v<DrumVoice>);
    for (const std::uint32_t rate : {16000u,44100u,48000u,96000u,384000u}) {
        PitchedVoice a,b,c;
        const auto spec=PitchedAttack{rate,69,.125,0,Family::brass,0x812345679abcdef0ULL};
        REQUIRE(a.start(spec)); REQUIRE(b.start(spec));
        auto different=spec; ++different.seed; REQUIRE(c.start(different));
        bool differs=false;
        for (std::uint32_t i=0;i<rate/3u;++i) {
            const auto x=a.next(), y=b.next(), z=c.next();
            REQUIRE(std::isfinite(x)); REQUIRE(x==y); differs |= x!=z;
        }
        CHECK(differs);
        a.release(); b.release();
        for(std::uint32_t i=0;i<rate/5u;++i) REQUIRE(a.next()==b.next());
        REQUIRE_FALSE(a.active());
    }
    // A8 (7040 Hz) at 16 kHz has exactly one permitted partial; seed 0's
    // first SplitMix64 output is the known 0xe220a8397b1dcdaf vector.
    PitchedVoice one;
    REQUIRE(one.start({16000,117,0,0,Family::woodwind,0}));
    REQUIRE(one.partial_count()==1);
    const double initial=tau*static_cast<double>(0xe220a8397b1dcdafULL>>11u)*0x1p-53;
    const double amp=.1*std::numbers::sqrt2_v<double>/std::pow(10.0,-2.0/20.0);
    for (unsigned f=0;f<400u;++f) {
        const auto expected=amp*(static_cast<double>(f)/400.0)*std::sin(initial+tau*7040.0*static_cast<double>(f)/16000.0);
        CHECK(std::abs(static_cast<double>(one.next())-expected)<1e-7);
    }
    PitchedVoice two;
    REQUIRE(two.start({48000,120,0,0,Family::brass,3})); CHECK(two.partial_count()==2);
    PitchedVoice none;
    REQUIRE(none.start({16000,127,0,0,Family::brass,3})); CHECK(none.partial_count()==0); CHECK(none.next()==0.0f);
    PitchedVoice invalid;
    REQUIRE(invalid.start({})); CHECK_FALSE(invalid.start({15999,69,0,0,Family::brass,1}));
    CHECK_FALSE(invalid.active()); CHECK(invalid.next()==0.0f);
    CHECK_FALSE(invalid.start({384001,69,0,0,Family::woodwind,0}));
    CHECK_FALSE(invalid.start({48000,69,0,0,static_cast<Family>(255),0}));
    CHECK_FALSE(invalid.start({48000,69,0,max_loudness_mb+1,Family::brass,0}));
    // A new attack must not end merely because it starts in silence.
    REQUIRE(invalid.start({48000,69,0,min_loudness_mb,Family::strings,1}));
    (void)read(invalid,48000); CHECK(invalid.active()); invalid.release(); CHECK_FALSE(invalid.active());
}

TEST_CASE("SPEC-070-R-34 R-42 loudness gain follows millibels and early release", "[tone]") {
    PitchedVoice mf, loud;
    REQUIRE(mf.start({48000,69,0,0,Family::strings,61}));
    REQUIRE(loud.start({48000,69,0,600,Family::strings,61}));
    auto x=read(mf,48000), y=read(loud,48000);
    CHECK(std::abs(rms(y)/rms(x)-*loudness_gain(600))<1e-7);
    PitchedVoice early; REQUIRE(early.start({48000,69,0,0,Family::strings,10}));
    (void)read(early,100); const double e=early.envelope();
    early.release(); CHECK(early.envelope()==e);
    (void)read(early,48); CHECK(early.envelope()<e);
    early.release(); (void)read(early,12000); CHECK_FALSE(early.active());
    REQUIRE(early.start({})); early.release(); CHECK_FALSE(early.active()); CHECK(early.next()==0.0f);
}

TEST_CASE("SPEC-070-R-44 percussion mapping, bounded duration and deterministic noise", "[tone]") {
    constexpr std::array kick{35u,36u};
    constexpr std::array toms{41u,43u,45u,47u,48u,50u};
    constexpr std::array snares{37u,38u,40u};
    constexpr std::array hats{42u,44u,46u};
    constexpr std::array cymbals{49u,51u,52u,53u,55u,57u,59u};
    auto has=[](const auto& a,unsigned k) { return std::find(a.begin(),a.end(),k)!=a.end(); };
    for (unsigned key=0;key<=127u;++key) {
        const auto shape=drum_shape(key); REQUIRE(shape);
        if (has(kick,key)) {CHECK(shape->kind==DrumKind::kick); CHECK(shape->duration_ms==180); CHECK(shape->initial_hz==120); CHECK(shape->final_hz==50);}
        else if (has(toms,key)) {CHECK(shape->kind==DrumKind::tom); CHECK(shape->duration_ms==250);}
        else if (has(snares,key)) {CHECK(shape->kind==DrumKind::snare); CHECK(shape->duration_ms==150); CHECK(shape->noise); CHECK(shape->initial_hz==190);}
        else if (has(hats,key)) {CHECK(shape->kind==DrumKind::hat); CHECK(shape->high_noise); CHECK(shape->duration_ms==(key==46u?350u:50u));}
        else if (has(cymbals,key)) {CHECK(shape->kind==DrumKind::cymbal); CHECK(shape->duration_ms==900); CHECK(shape->high_noise);}
        else {CHECK(shape->kind==DrumKind::click); CHECK(shape->duration_ms==60); CHECK(shape->initial_hz==800);}
    }
    CHECK_FALSE(drum_shape(128));
    CHECK(drum_shape(41)->initial_hz==80); CHECK(drum_shape(50)->initial_hz==200);
    for (std::size_t i=1;i<toms.size();++i) CHECK(drum_shape(toms[i])->initial_hz>drum_shape(toms[i-1])->initial_hz);
    for (const std::uint32_t rate : {16000u,44100u,48000u,384000u}) {
        for(const unsigned key : {36u,41u,50u,38u,42u,46u,49u,90u}) {
            DrumVoice a,b,c;
            REQUIRE(a.start({rate,key,0,9921})); REQUIRE(b.start({rate,key,0,9921})); REQUIRE(c.start({rate,key,0,9922}));
            const auto total=(rate*drum_shape(key)->duration_ms+500u)/1000u;
            REQUIRE(a.duration_frames()==total);
            auto first=read(a,rate/20u);
            INFO("key "<<key<<" rate "<<rate<<" rms "<<rms(first));
            CHECK(rms(first)>.085); CHECK(rms(first)<.115);
            CHECK(first==read(b,rate/20u)); CHECK(first!=read(c,rate/20u));
            auto tail=read(a,total-rate/20u);
            CHECK(tail==read(b,total-rate/20u));
            CHECK_FALSE(a.active()); CHECK(a.next()==0.0f);
            CHECK(std::all_of(first.begin(),first.end(),[](float x){return std::isfinite(x);}));
            CHECK(std::all_of(tail.begin(),tail.end(),[](float x){return std::isfinite(x);}));
        }
    }
    DrumVoice kick_voice; REQUIRE(kick_voice.start({48000,36,0,9}));
    auto k=read(kick_voice,kick_voice.duration_frames());
    CHECK(crossings(k,0,2400)>crossings(k,k.size()-2400,k.size()));
    DrumVoice hat; REQUIRE(hat.start({48000,46,0,10}));
    auto h=read(hat,4800);
    double low=0, high=0;
    for (unsigned i=1;i<=10;++i) {low+=bin(h,200.0*i,48000); high+=bin(h,6000.0+200.0*i,48000);}
    CHECK(high>10.0*low);
    DrumVoice invalid; REQUIRE(invalid.start({})); CHECK_FALSE(invalid.start({48000,128,0,1}));
    CHECK_FALSE(invalid.active()); CHECK(invalid.next()==0.0f);
    CHECK_FALSE(invalid.start({384001,49,0,1}));
    CHECK_FALSE(invalid.start({48000,49,min_loudness_mb-1,1}));
}
