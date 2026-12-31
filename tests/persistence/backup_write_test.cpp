// SPEC-010-R-63..65 and R-117. Real files with injected failures.
#include "jubelle/persistence/backup_write.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace jubelle::persistence;
namespace io = jubelle::platform;
namespace fs = std::filesystem;
namespace {
#define CHECK(expr) do { if (!(expr)) { std::cerr << "failure at " << __LINE__ << '\n'; std::exit(1); } } while (false)
io::FaultPoint stop;
fs::path staged;
fs::path target;

io::IoStatus interrupt(io::FaultPoint point) {
    if (point == stop) return io::IoError{io::IoErrc::disk_full, 0};
    return io::IoStatus::ok();
}

io::IoStatus damage(io::FaultPoint point) {
    if (point == io::FaultPoint::temp_flushed) {
        std::ofstream file(staged, std::ios::binary | std::ios::app);
        file.put('!');
        CHECK(file.good());
    }
    return io::IoStatus::ok();
}

// Change only the last byte, after the flush and immediately before replacement.
io::IoStatus damage_tail(io::FaultPoint point) {
    if (point == io::FaultPoint::before_replace) {
        std::fstream file(staged, std::ios::binary | std::ios::in | std::ios::out);
        file.seekg(-1, std::ios::end);
        const int last = file.get();
        CHECK(last != std::char_traits<char>::eof());
        file.seekp(-1, std::ios::end);
        file.put(static_cast<char>(last == 0 ? 1 : 0));
        file.close();
        CHECK(file.good());
    }
    return io::IoStatus::ok();
}

io::IoStatus collision(io::FaultPoint point) {
    if (point == io::FaultPoint::before_replace) {
        std::ofstream file(target, std::ios::binary);
        file << "other save";
        CHECK(file.good());
    }
    return io::IoStatus::ok();
}

std::string read_back(const fs::path& path) {
    auto file = io::read_file(path);
    CHECK(file);
    return {reinterpret_cast<const char*>(file.value().data()), file.value().size()};
}
} // namespace

int main() {
    const auto dir = fs::temp_directory_path() /
        ("jubelle-backup-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    target = dir / "Song 2026-12-30 11-30-00.jnx";
    staged = io::temp_name_for(dir / "stage.backup", 42);
    NativeManifest m;
    m.document_id = "00112233-4455-6677-8899-aabbccddeeff";
    m.writer = {"1.0.0", {1, 0}, "2026-12-30T17:30:00Z"};
    const std::string music = "{\"text\":\"" + std::string(70000, 'A') + "\"}";
    const auto bytes = std::as_bytes(std::span(music));
    const NativePartView parts[] = {{"score/score.json", bytes}};
    m.parts.push_back(make_part_record("score/score.json", "score", "json", true, bytes).value());
    m.content_digest = compute_content_digest(m.parts).value();
    const auto archive = write_native_archive(m, parts, 1000000).value();
    const auto save = [&] { return write_score_backup(target, archive, m.document_id, m.content_digest, 42); };
    CHECK(!write_score_backup(target, archive, "wrong", m.content_digest, 42));
    CHECK(!write_score_backup(target, archive, m.document_id, {}, 42));
    CHECK(!write_score_backup(target, "bad", m.document_id, m.content_digest, 42));
    CHECK(fs::is_empty(dir));

    std::ofstream(staged) << "reserved";
    CHECK(!save());
    CHECK(read_back(staged) == "reserved");
    CHECK(fs::remove(staged));
    io::set_fault_hook(damage);
    CHECK(!save());
    CHECK(fs::is_empty(dir));
    io::set_fault_hook(collision);
    auto race = save();
    CHECK(!race && std::get<io::IoError>(race.error()).code == io::IoErrc::already_exists);
    CHECK(read_back(target) == "other save");
    CHECK(fs::remove(target));
    CHECK(fs::is_empty(dir));

    using F = io::FaultPoint;
    io::set_fault_hook(interrupt);
    for (auto point : {F::temp_created, F::temp_half_written, F::temp_written, F::temp_flushed,
                       F::before_replace, F::after_replace, F::after_file_flush, F::after_dir_flush}) {
        stop = point;
        auto failed = save();
        CHECK(!failed && std::get<io::IoError>(failed.error()).code == io::IoErrc::disk_full);
        if (point == F::after_replace || point == F::after_file_flush || point == F::after_dir_flush) {
            CHECK(read_back(target) == archive);
            CHECK(fs::remove(target));
        }
        CHECK(fs::is_empty(dir));
    }
    io::set_fault_hook(nullptr);
    CHECK(save());
    CHECK(!save());
    const auto copy = read_back(target);
    CHECK(copy == archive);
    const auto loaded = load_native_payloads(copy);
    CHECK(loaded && loaded->integrity == PartIntegrity::intact && loaded->parts[0] == music);
    CHECK(fs::remove(target));
    // The ordinary save path still replaces an existing file.
    const auto main_file = dir / "Song.jnx";
    CHECK(io::save_file_atomically(main_file, bytes, 13));
    CHECK(io::save_file_atomically(main_file, std::as_bytes(std::span(archive)), 14));
    CHECK(read_back(main_file) == archive);
    // SPEC-010-R-41/42. Keep the previous archive intact on late damage.
    m.writer.saved_at = "2026-12-30T17:31:00Z";
    const auto next = write_native_archive(m, parts, 1000000).value();
    CHECK(next != archive && next.size() > 65536);
    staged = io::temp_name_for(main_file, 15);
    const auto replace = [&] {
        return io::save_file_atomically(main_file, std::as_bytes(std::span(next)), 15);
    };
    io::set_fault_hook(damage_tail);
    const auto failed = replace();
    io::set_fault_hook(nullptr);
    CHECK(!failed && failed.error().code == io::IoErrc::io_error);
    CHECK(!fs::exists(staged));
    const auto preserved = read_back(main_file);
    CHECK(preserved == archive);
    const auto reopened = load_native_payloads(preserved);
    CHECK(reopened && reopened->integrity == PartIntegrity::intact && reopened->parts[0] == music);
    CHECK(replace());
    CHECK(read_back(main_file) == next);
    CHECK(fs::remove(main_file));
    CHECK(fs::remove(dir));
}
