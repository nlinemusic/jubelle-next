#include "plan.h"
#include <cstdio>
#include <cstdlib>
using namespace jubelle::jg1;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"Failure at %d\n",__LINE__); std::abort(); } } while(false)

static_assert(stream(Score::band,Purpose::rhythm,17,119).next() == 0x979ec40e65f72cbdULL);
static_assert(Stream::below(0x7fffffffffffffffULL,50,100));
static_assert(!Stream::below(0x8000000000000000ULL,50,100));
static_assert(!Stream::below(0,0,100));
static_assert(Stream::below(~Word{0},100,100));

int main() {
    constexpr auto band = Score::band;
    constexpr auto orch = Score::orchestra;
    CHECK(barPlan(band,120).numerator == 2 && barPlan(band,121).numerator == 4);
    CHECK(barPlan(band,97).fifths == -3 && barPlan(band,96).fifths == -2);
    CHECK(barPlan(orch,61).numerator == 3 && barPlan(orch,97).numerator == 4);
    CHECK(barPlan(orch,151).bpm == 72 && barPlan(orch,186).denominator == 8);
    CHECK(barPlan(orch,187).denominator == 4 && barPlan(orch,300).fermata);
    CHECK(barPlan(orch,241).numerator == 2 && barPlan(orch,253).numerator == 4);
    CHECK(barPlan(band,40).firstEnding && barPlan(band,41).secondEnding);
    CHECK(barPlan(band,184).dalSegno && barPlan(band,185).coda);
    CHECK(barPlan(orch,201).segno && barPlan(orch,240).toCoda);
    for (auto score : {orch,band}) {
        const unsigned count = score == orch ? 40 : 18;
        std::vector<std::vector<Cell>> reference;
        for (unsigned s = 0; s < count; ++s) reference.push_back(staffPlan(score,s));
        unsigned active = 0;
        Word fingerprint = 0;
        for (unsigned i = count; i > 0; --i) {
            const unsigned s = i-1;
            const auto cells = staffPlan(score,s);
            CHECK(cells == reference[s]);
            CHECK(cells.size() == (score == orch ? 300U : 200U));
            for (unsigned b = 0; b < cells.size(); ++b) {
                const auto& voices = cells[b].voices;
                const bool playing = !voices[0].empty();
                if (score == orch || s == 17 || (s < 13 && b >= 168 && b < 184)) CHECK(playing);
                if (playing) ++active;
                const bool two = score == orch ? s == 33 || s == 34 : s == 17;
                CHECK(!voices[1].empty() == (playing && two));
                for (const auto& voice : voices) {
                    fingerprint = scramble(fingerprint ^ 255U);
                    if (voice.empty()) continue;
                    unsigned beats = 0;
                    for (auto pattern : voice) {
                        fingerprint = scramble(fingerprint ^ (1U + static_cast<Word>(pattern)));
                        beats += pattern == Pattern::half ? 2U : 1U;
                        const bool compound = pattern == Pattern::threeEighths ||
                            pattern == Pattern::quarterEighth || pattern == Pattern::dottedQuarter;
                        CHECK(compound == (score == orch && b >= 150 && b < 186));
                        if (pattern == Pattern::slash) CHECK(score == band && s == 15);
                    }
                    const auto bar = barPlan(score,b+1);
                    CHECK(beats == (bar.denominator == 8 ? 2U : bar.numerator));
                }
            }
        }
        // Regression values for this planning stage only, not corpus manifest hashes.
        CHECK(active == (score == orch ? 12000U : 2789U));
        CHECK(fingerprint == (score == orch ? 0x96036e47a71dbfefULL : 0x01fc6e7da894ed4dULL));
        std::printf("%u active, fingerprint %llx\n",active,static_cast<unsigned long long>(fingerprint));
    }
}
