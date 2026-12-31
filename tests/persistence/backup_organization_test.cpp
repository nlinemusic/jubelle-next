// SPEC-010-R-63 and R-67. Synthetic paths and real directory metadata.
#include "jubelle/persistence/backup_organization.h"
#include "jubelle/persistence/backup_write.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>

using namespace jubelle::persistence;
namespace fs = std::filesystem;
using namespace std::chrono;
namespace {
#define CHECK(expr) do { if (!(expr)) { std::cerr << "failure at " << __LINE__ << '\n'; std::exit(1); } } while (false)

constexpr auto document = "00112233-4455-6677-8899-aabbccddeeff";
constexpr auto second_document = "00112233-4455-6677-8899-aabbccddee00";
constexpr auto when = local_days{year{2026}/December/30} + hours{17} + minutes{4} + seconds{5};

struct TempDirectory {
    fs::path path;
    TempDirectory() : path(fs::temp_directory_path() /
        ("jubelle-organization-" + std::to_string(steady_clock::now().time_since_epoch().count()))) {
        CHECK(fs::create_directory(path));
    }
    ~TempDirectory() { std::error_code ec; fs::remove_all(path, ec); }
};

void write(const fs::path& path, std::string_view contents) {
    std::ofstream file(path, std::ios::binary);
    file << contents;
    CHECK(file.good());
}

void locations(const fs::path& root) {
    const auto project = root / "Projects" / "Swing" / "Song";
    const auto outside = root / "user" / "Other";
    const auto app = root / "appdata" / "Backups";
    auto local = locate_score_backups(project / "Different title.jnx", true, {}, document);
    CHECK(local && local->directory == project / "Backups");
    CHECK(local->folder_name == "Song" && local->extension == ".jnx" && local->within_project);
    CHECK(!fs::exists(project));
    CHECK(!ensure_backup_directory(local.value())); // must not revive a vanished project
    CHECK(!fs::exists(project));
    CHECK(fs::create_directories(project));
    CHECK(ensure_backup_directory(local.value()));
    CHECK(ensure_backup_directory(local.value()));
    CHECK(fs::is_directory(local->directory));

    auto external = locate_score_backups(outside / "Score.jnx", false, app, document);
    CHECK(external && external->directory == app / document);
    CHECK(external->folder_name == "Other" && !external->within_project);
    CHECK(!fs::exists(app));
    CHECK(!ensure_backup_directory(external.value()));
    CHECK(!fs::exists(app.parent_path()));
    CHECK(fs::create_directory(app.parent_path()));
    CHECK(ensure_backup_directory(external.value()));
    CHECK(!fs::exists(outside));
    auto other = locate_score_backups(outside / "Score.jnx", false, app, second_document);
    CHECK(other && other->directory != external->directory);
    CHECK(!locate_score_backups(outside / "Score.jnx", false, app, "../escape"));
    CHECK(!locate_score_backups(outside / "Score.jnx", false, "relative", document));
    CHECK(!locate_score_backups("relative/Score.jnx", true, app, document));
    CHECK(!locate_score_backups(outside / "Score", false, app, document));
    CHECK(!locate_score_backups(outside / ".." / "Score.jnx", false, app, document));
    const auto blocked_project = root / "blocked";
    CHECK(fs::create_directory(blocked_project));
    const auto blocked = locate_score_backups(blocked_project / "Score.jnx", true, {}, document);
    CHECK(blocked);
    write(blocked->directory, "blocked");
    CHECK(!ensure_backup_directory(blocked.value()));
    CHECK(!choose_backup_destination(blocked.value(), {when, std::nullopt}));
    CHECK(fs::file_size(blocked->directory) == 7);
    CHECK(fs::remove(blocked->directory));
    std::error_code symlink_error;
    fs::create_directory_symlink(project, blocked->directory, symlink_error);
    if (!symlink_error) {
        CHECK(!ensure_backup_directory(blocked.value()));
        CHECK(!choose_backup_destination(blocked.value(), {when, std::nullopt}));
        CHECK(!measure_backup_storage(blocked->directory));
    }
}

void names(const fs::path& root) {
    const auto dir = root / "name-test";
    CHECK(fs::create_directory(dir));
    BackupLocation location{dir, "Song", ".jnx", true};
    BackupNameRequest normal{when, std::nullopt};
    const auto first = make_backup_filename(location, normal, 1);
    CHECK(first && first.value() == "Song 2026-12-30 17-04-05.jnx");
    CHECK(make_backup_filename(location, normal, 2).value() == "Song 2026-12-30 17-04-05 (2).jnx");
    const BackupNameRequest pinned{when, "before update to Jubelle 1.3"};
    CHECK(make_backup_filename(location, pinned, 1).value() ==
          "Song 2026-12-30 17-04-05 (before update to Jubelle 1.3).jnx");
    CHECK(make_backup_filename(location, pinned, 3).value() ==
          "Song 2026-12-30 17-04-05 (3) (before update to Jubelle 1.3).jnx");
    CHECK(!make_backup_filename(location, normal, 0));
    CHECK(!make_backup_filename(location, {when, "../escape"}, 1));
    CHECK(!make_backup_filename(location, {when, "2"}, 1));
    CHECK(!make_backup_filename(location, {when, ""}, 1));
    CHECK(!make_backup_filename(location, {local_days{year{10000}/January/1}, std::nullopt}, 1));
    CHECK(make_backup_filename(location, {local_days{year{2024}/February/29}, std::nullopt}, 1).value() ==
          "Song 2024-02-29 00-00-00.jnx");
    CHECK(make_backup_filename(location, {local_days{year{1}/January/1}, std::nullopt}, 1).value() ==
          "Song 0001-01-01 00-00-00.jnx");

    auto chosen = choose_backup_destination(location, normal);
    CHECK(chosen && chosen->number == 1 && chosen->path == dir / first.value());
    CHECK(fs::is_empty(dir)); // selecting a name is not a write
    write(dir / "sONG 2026-12-30 17-04-05.JNX", "existing");
    CHECK(fs::create_directory(dir / "Song 2026-12-30 17-04-05 (2).jnx"));
    chosen = choose_backup_destination(location, normal);
    CHECK(chosen && chosen->number == 3);
    normal.first_number = 4;
    CHECK(choose_backup_destination(location, normal).value().number == 4);
    CHECK(choose_backup_destination(location, pinned).value().number == 1);
    CHECK(fs::file_size(dir / "sONG 2026-12-30 17-04-05.JNX") == 8);

    normal.first_number = std::numeric_limits<std::uint32_t>::max();
    write(dir / make_backup_filename(location, normal, normal.first_number).value(), "full");
    auto exhausted = choose_backup_destination(location, normal);
    CHECK(!exhausted && exhausted.error() == BackupOrganizationError::collision_exhausted);
    normal.first_number = 1;

    location.folder_name = " .~CON.txt";
    CHECK(make_backup_filename(location, normal, 1).value().starts_with("CON -.txt "));
    location.folder_name = "My: Score?/ test";
    CHECK(make_backup_filename(location, normal, 1).value().starts_with("My-Score-test "));
    location.folder_name = std::string(300, 'a');
    CHECK(make_backup_filename(location, pinned, 1).value().size() <= 255);
    const std::string reason(200, 'r');
    auto long_name = make_backup_filename(location, {when, reason}, 2);
    CHECK(long_name && long_name->size() == 255 && long_name->ends_with(" (" + reason + ").jnx"));
    location.folder_name = "\xc3\x89"; // ASCII fallback refuses Unicode, never mangles it.
    auto unicode = make_backup_filename(location, normal, 1);
    CHECK(!unicode && unicode.error() == BackupOrganizationError::unsupported_name);
}

// Stand-in for the future common Unicode name service. The naming layer must
// call the supplied hooks; this narrow fixture is not a general Unicode implementation.
BackupOrganizationResult<std::string> fixture_fit(std::string_view name, std::size_t units,
                                                   std::size_t bytes) {
    CHECK(units <= 100 && bytes <= 150);
    if (name == "E\xcc\x81") return std::string("\xc3\x89");
    return ascii_backup_name_rules().fit_derived(name, units, bytes);
}
BackupOrganizationResult<std::string> fixture_key(std::string_view name) {
    if (name.starts_with("\xc3\x89") || name.starts_with("\xc3\xa9"))
        return std::string("e-key") + std::string(name.substr(2));
    if (name.starts_with("e\xcc\x81"))
        return std::string("e-key") + std::string(name.substr(3));
    return ascii_backup_name_rules().name_key(name);
}
BackupOrganizationResult<std::size_t> fixture_nfd_size(std::string_view name) {
    if (name == "\xc3\x89") return std::size_t{3};
    return name.size();
}
void name_service(const fs::path& root) {
    const auto dir = root / "unicode";
    CHECK(fs::create_directory(dir));
    BackupLocation location{dir, "E\xcc\x81", ".jnx", true};
    const BackupNameRules policy{fixture_fit, fixture_key, fixture_nfd_size};
    const auto existing = dir / fs::path(u8"e\u0301 2026-12-30 17-04-05.jnx");
    write(existing, "keep");
    auto next = choose_backup_destination(location, {when, std::nullopt}, policy);
    CHECK(next && next->number == 2);
    CHECK(next->path == dir / fs::path(u8"\u00c9 2026-12-30 17-04-05 (2).jnx"));
    CHECK(fs::file_size(existing) == 4);
}

// Exercise the unchanged writer with the new destination selector. Simulate
// an intervening save between selection and publication, then retry.
void writer_boundary(const fs::path& root) {
    const auto parent = root / "writer";
    CHECK(fs::create_directory(parent));
    const auto location = locate_score_backups(parent / "Score.jnx", true, {}, document);
    CHECK(location && ensure_backup_directory(location.value()));
    BackupNameRequest request{when, std::nullopt};
    const auto first = choose_backup_destination(location.value(), request);
    CHECK(first && first->number == 1);
    write(first->path, "racing writer");
    NativeManifest manifest;
    manifest.document_id = document;
    manifest.writer = {"1.0.0", {1, 0}, "2026-12-30T17:04:05Z"};
    const std::string payload = "{\"text\":\"synthetic\"}";
    const auto bytes = std::as_bytes(std::span(payload));
    const NativePartView parts[] = {{"score/score.json", bytes}};
    manifest.parts.push_back(make_part_record("score/score.json", "score", "json", true, bytes).value());
    manifest.content_digest = compute_content_digest(manifest.parts).value();
    const auto archive = write_native_archive(manifest, parts, 1000000).value();
    const auto failed = write_score_backup(first->path, archive, document, manifest.content_digest, 1);
    CHECK(!failed && std::get<jubelle::platform::IoError>(failed.error()).code ==
          jubelle::platform::IoErrc::already_exists);
    request.first_number = first->number + 1;
    const auto second = choose_backup_destination(location.value(), request);
    CHECK(second && second->number == 2);
    CHECK(write_score_backup(second->path, archive, document, manifest.content_digest, 2));
    CHECK(fs::file_size(first->path) == 13);
    const auto copied = jubelle::platform::read_file(second->path);
    CHECK(copied);
    CHECK(std::string_view(reinterpret_cast<const char*>(copied.value().data()), copied.value().size()) == archive);
}

void storage(const fs::path& root) {
    const auto dir = root / "storage";
    CHECK(measure_backup_storage(dir).value() == 0);
    CHECK(fs::create_directories(dir / "nested"));
    write(dir / "backup.jnx", "123456");
    write(dir / "unknown.txt", "ab");
    write(dir / "nested" / "copy", "xyz");
    const auto elsewhere = root / "unrelated";
    CHECK(fs::create_directory(elsewhere));
    write(elsewhere / "outside", "not included");
    std::error_code ec;
    fs::create_directory_symlink(elsewhere, dir / "symlink-dir", ec);
    ec.clear();
    fs::create_symlink(elsewhere / "outside", dir / "symlink-file", ec);
    // Symlink creation can require privileges on Windows; if supported,
    // neither symlink is included or traversed.
    CHECK(measure_backup_storage(dir).value() == 11);
    CHECK(!measure_backup_storage(dir / "backup.jnx"));

    BackupStorageWarnings warnings(10);
    CHECK(!warnings.observe(document, 10).value());
    const auto first = warnings.observe(document, measure_backup_storage(dir).value());
    CHECK(first && first->has_value() && first->value().size_bytes == 11);
    CHECK(first->value().threshold_bytes == 10);
    CHECK(first->value().action == BackupStorageNotice::Action::reduce_project_retention);
    CHECK(!warnings.observe(document, 20).value());
    CHECK(!warnings.observe(document, 0).value());
    CHECK(!warnings.observe(document, 30).value());
    CHECK(warnings.observe(second_document, 11).value());
    CHECK(!warnings.observe("not-a-uuid", 11));
    BackupStorageWarnings defaults;
    CHECK(!defaults.observe(document, default_backup_warning_bytes).value());
    CHECK(defaults.observe(document, default_backup_warning_bytes + 1).value());
    CHECK(fs::file_size(dir / "unknown.txt") == 2);
}
} // namespace

int main() {
    TempDirectory temp;
    locations(temp.path);
    names(temp.path);
    name_service(temp.path);
    writer_boundary(temp.path);
    storage(temp.path);
}
