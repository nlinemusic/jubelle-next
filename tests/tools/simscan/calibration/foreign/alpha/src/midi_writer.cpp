// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Writes Standard MIDI File chunks: header, tracks with delta times encoded as
// variable-length quantities, and a few meta events.

#include "alpha/midi_writer.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace alpha {

namespace {

void putBigEndian(std::vector<std::uint8_t>& out, std::uint32_t value, int bytes)
{
    for (int i = bytes - 1; i >= 0; --i) {
        out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
    }
}

} // namespace

void appendVarLen(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    // Seven bits per byte, most significant group first; every byte except
    // the last has its top bit set. Values above 0x0FFFFFFF do not fit.
    if (value > 0x0FFFFFFFu) {
        throw std::out_of_range("delta time too large for a variable-length quantity");
    }
    std::uint8_t groups[4];
    int count = 0;
    do {
        groups[count++] = static_cast<std::uint8_t>(value & 0x7F);
        value >>= 7;
    } while (value != 0);
    while (count > 1) {
        out.push_back(static_cast<std::uint8_t>(groups[--count] | 0x80));
    }
    out.push_back(groups[0]);
}

std::uint32_t readVarLen(const std::vector<std::uint8_t>& in, std::size_t& pos)
{
    std::uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
        if (pos >= in.size()) {
            throw std::runtime_error("truncated variable-length quantity");
        }
        std::uint8_t b = in[pos++];
        value = (value << 7) | (b & 0x7F);
        if ((b & 0x80) == 0) {
            return value;
        }
    }
    throw std::runtime_error("variable-length quantity longer than four bytes");
}

void TrackBuilder::add(std::uint32_t tick, std::vector<std::uint8_t> bytes, int order)
{
    events_.push_back(TimedBytes{tick, order, serial_++, std::move(bytes)});
}

void TrackBuilder::noteOn(std::uint32_t tick, int channel, int key, int velocity)
{
    add(tick, {static_cast<std::uint8_t>(0x90 | (channel & 0x0F)), static_cast<std::uint8_t>(key & 0x7F),
               static_cast<std::uint8_t>(velocity & 0x7F)}, 2);
}

void TrackBuilder::noteOff(std::uint32_t tick, int channel, int key)
{
    // Note-offs sort before note-ons at the same tick so that a repeated
    // note is released before it sounds again.
    add(tick, {static_cast<std::uint8_t>(0x80 | (channel & 0x0F)), static_cast<std::uint8_t>(key & 0x7F), 0}, 1);
}

void TrackBuilder::controller(std::uint32_t tick, int channel, int number, int value)
{
    add(tick, {static_cast<std::uint8_t>(0xB0 | (channel & 0x0F)), static_cast<std::uint8_t>(number & 0x7F),
               static_cast<std::uint8_t>(value & 0x7F)}, 0);
}

void TrackBuilder::program(std::uint32_t tick, int channel, int programNumber)
{
    add(tick, {static_cast<std::uint8_t>(0xC0 | (channel & 0x0F)), static_cast<std::uint8_t>(programNumber & 0x7F)},
        0);
}

void TrackBuilder::tempo(std::uint32_t tick, double bpm)
{
    std::uint32_t usPerQuarter = static_cast<std::uint32_t>(60000000.0 / bpm + 0.5);
    std::vector<std::uint8_t> b = {0xFF, 0x51, 0x03};
    putBigEndian(b, usPerQuarter, 3);
    add(tick, std::move(b), 0);
}

void TrackBuilder::meter(std::uint32_t tick, int upper, int lower)
{
    int power = 0;
    while ((1 << power) < lower && power < 7) {
        ++power;
    }
    add(tick, {0xFF, 0x58, 0x04, static_cast<std::uint8_t>(upper), static_cast<std::uint8_t>(power), 24, 8}, 0);
}

void TrackBuilder::text(std::uint32_t tick, std::uint8_t kind, const std::string& s)
{
    std::vector<std::uint8_t> b = {0xFF, kind};
    appendVarLen(b, static_cast<std::uint32_t>(s.size()));
    b.insert(b.end(), s.begin(), s.end());
    add(tick, std::move(b), 0);
}

std::vector<std::uint8_t> TrackBuilder::chunk(bool useRunningStatus) const
{
    std::vector<TimedBytes> sorted = events_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const TimedBytes& a, const TimedBytes& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        if (a.order != b.order) return a.order < b.order;
        return a.serial < b.serial;
    });
    std::vector<std::uint8_t> body;
    std::uint32_t last = 0;
    std::uint8_t status = 0;
    for (const TimedBytes& e : sorted) {
        appendVarLen(body, e.tick - last);
        last = e.tick;
        std::size_t skip = 0;
        if (useRunningStatus && !e.bytes.empty() && e.bytes[0] < 0xF0) {
            if (e.bytes[0] == status) {
                skip = 1;
            }
            status = e.bytes[0];
        } else {
            status = 0;
        }
        body.insert(body.end(), e.bytes.begin() + static_cast<std::ptrdiff_t>(skip), e.bytes.end());
    }
    // End of track, one tick after the last event so that players do not cut
    // off the final note.
    appendVarLen(body, 1);
    body.push_back(0xFF);
    body.push_back(0x2F);
    body.push_back(0x00);

    std::vector<std::uint8_t> out = {'M', 'T', 'r', 'k'};
    putBigEndian(out, static_cast<std::uint32_t>(body.size()), 4);
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

std::vector<std::uint8_t> MidiFileWriter::bytes() const
{
    if (tracks_.empty()) {
        throw std::logic_error("a MIDI file needs at least one track");
    }
    std::vector<std::uint8_t> out = {'M', 'T', 'h', 'd'};
    putBigEndian(out, 6, 4);
    putBigEndian(out, tracks_.size() == 1 ? 0 : 1, 2);
    putBigEndian(out, static_cast<std::uint32_t>(tracks_.size()), 2);
    putBigEndian(out, static_cast<std::uint32_t>(division_), 2);
    for (const TrackBuilder& t : tracks_) {
        std::vector<std::uint8_t> c = t.chunk(runningStatus_);
        out.insert(out.end(), c.begin(), c.end());
    }
    return out;
}

void MidiFileWriter::save(const std::string& path) const
{
    std::vector<std::uint8_t> data = bytes();
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        throw std::runtime_error("cannot open the output file");
    }
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!f) {
        throw std::runtime_error("write failed");
    }
}

std::uint32_t ticksFor(double quarters, int division)
{
    double t = quarters * static_cast<double>(division);
    if (t < 0.0) {
        return 0;
    }
    return static_cast<std::uint32_t>(t + 0.5);
}

// Humanises velocities with a small deterministic wobble, so that repeated
// notes do not all strike with the same force in an exported file.
int wobbleVelocity(int velocity, std::uint32_t tick, int key)
{
    std::uint32_t h = tick * 2654435761u ^ static_cast<std::uint32_t>(key) * 40503u;
    int delta = static_cast<int>(h % 7) - 3;
    return std::clamp(velocity + delta, 1, 127);
}

} // namespace alpha
