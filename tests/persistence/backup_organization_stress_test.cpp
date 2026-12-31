// SPEC-010-R-63, R-67: hostile names, real folders, large collision sets and
// warning boundaries. The Unicode fixtures test the shared-policy boundary,
// not a replacement Unicode database.
#include "jubelle/persistence/backup_organization.h"
#include "jubelle/persistence/backup_write.h"
#include "../../src/persistence/backup_path_internal.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <system_error>
#if !defined(_WIN32)
#include <unistd.h>
#endif

using namespace jubelle::persistence;
namespace fs = std::filesystem;
namespace io = jubelle::platform;
using namespace std::chrono;
namespace {
#define CHECK(expr) do { if (!(expr)) { std::cerr << "failure at " << __LINE__ << '\n'; std::exit(1); } } while (false)
constexpr auto document = "00112233-4455-6677-8899-aabbccddeeff";
constexpr auto when = local_days{year{2026}/December/30} + hours{17} + minutes{4} + seconds{5};
constexpr BackupNameRequest request{when, std::nullopt};

struct Temporary {
    fs::path path;
    Temporary() : path(fs::temp_directory_path() /
        ("jubelle-backup-stress-" + std::to_string(steady_clock::now().time_since_epoch().count()))) {
        CHECK(fs::create_directory(path));
    }
    ~Temporary() { std::error_code ec; fs::remove_all(path, ec); }
};
void put(const fs::path& p, std::string_view bytes = "data") {
    std::ofstream stream(p, std::ios::binary);
    stream << bytes;
    CHECK(stream.good());
}
std::string utf8(const fs::path& p) {
    auto data = p.u8string();
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}
BackupOrganizationResult<std::string> passthrough(std::string_view input, std::size_t, std::size_t) {
    return std::string(input);
}
BackupOrganizationResult<std::string> key_passthrough(std::string_view input) {
    return std::string(input);
}
BackupOrganizationResult<std::string> empty_key(std::string_view) { return std::string{}; }
BackupOrganizationResult<std::string> nul_key(std::string_view) { return std::string("x\0y", 3); }
BackupOrganizationResult<std::size_t> fixture_nfd(std::string_view input) {
    // Explicit independent values: each precomposed É becomes E + combining
    // acute (3 UTF-8 bytes); Mandarin and emoji fixtures are unchanged in NFD.
    std::size_t bytes = input.size();
    for (std::size_t i = 0; i + 1 < input.size(); ++i) {
        if (input.substr(i, 2) == "\xc3\x89") { ++bytes; ++i; }
    }
    return bytes;
}
BackupOrganizationResult<std::size_t> over_budget(std::string_view) { return std::size_t{1000}; }
// Narrow fixture for an expanding Unicode case fold, not production data.
BackupOrganizationResult<std::string> strasse_key(std::string_view input) {
    if (input.starts_with("Stra\xc3\x9f" "e")) {
        const auto ascii_name = std::string("strasse") + std::string(input.substr(7));
        return ascii_backup_name_rules().name_key(ascii_name);
    }
    return ascii_backup_name_rules().name_key(input);
}

void unicode_and_components(const fs::path& root) {
    const BackupNameRules fixtures{passthrough, key_passthrough, fixture_nfd};
    BackupLocation loc{root, "", ".jnx", true};
    // Long names and policy-output validation even if the shared fitter errs.
    loc.folder_name = std::string(101, 'a');
    CHECK(!make_backup_filename(loc, request, 1, fixtures));
    loc.folder_name = std::string(100, 'a');
    CHECK(make_backup_filename(loc, request, 1, fixtures));
    loc.folder_name.clear();
    for (int i = 0; i < 50; ++i) loc.folder_name += "\xc3\x89"; // NFC 100, NFD 150
    auto exact = make_backup_filename(loc, request, 1, fixtures);
    CHECK(exact);
    loc.folder_name += "\xc3\x89"; // NFC still under 150; NFD exceeds it
    CHECK(!make_backup_filename(loc, request, 1, fixtures));
    const auto first = BackupNameRules{passthrough, key_passthrough};
    loc.folder_name = "\xc3\x89";
    auto no_measure = make_backup_filename(loc, request, 1, first);
    CHECK(!no_measure && no_measure.error() == BackupOrganizationError::unsupported_name);
    CHECK(!make_backup_filename(loc, request, 1, {passthrough, key_passthrough, over_budget}));

    const auto actual = root / fs::path(u8"\u97f3\u6a02-\U0001f3ba");
    CHECK(fs::create_directory(actual));
    auto settings = locate_score_backups(actual / "Score.jnx", true, {}, document);
    CHECK(settings && ensure_backup_directory(settings.value()));
    auto fallback = choose_backup_destination(settings.value(), request);
    CHECK(fallback && fallback->number == 1 && utf8(fallback->path.filename()).starts_with("Backup-"));
    auto name = choose_backup_destination(settings.value(), request, fixtures);
    CHECK(name && name->number == 1 && utf8(name->path.filename()).starts_with(settings->folder_name));
    put(name->path, "keep");
    auto next = choose_backup_destination(settings.value(), request, fixtures);
    CHECK(next && next->number == 2);
    CHECK(fs::file_size(name->path) == 4);

    const auto folded = root / "folded";
    CHECK(fs::create_directory(folded));
    BackupLocation german{folded, "Stra\xc3\x9f" "e", ".jnx", true};
    put(folded / "STRASSE 2026-12-30 17-04-05.jnx");
    auto folded_next = choose_backup_destination(german, request, {passthrough, strasse_key, fixture_nfd});
    CHECK(folded_next && folded_next->number == 2);

    // Multi-byte grapheme boundary is the fit service's responsibility; the
    // backup layer rejects byte/unit overflow or invalid UTF-8 independently.
    loc.folder_name.clear();
    for (int i = 0; i < 37; ++i) loc.folder_name += "\xf0\x9f\x8e\xba";
    CHECK(make_backup_filename(loc, request, 1, fixtures)); // 148 bytes
    loc.folder_name += "\xf0\x9f\x8e\xba";
    CHECK(!make_backup_filename(loc, request, 1, fixtures));
    loc.folder_name = "\xc3"; // truncated encoding
    CHECK(!make_backup_filename(loc, request, 1, fixtures));
    for (const auto* bad : {"../escape", "name/slash", "name\\slash", " ends", ".hidden", "~temp",
                            "COM1.txt", "LPT9.foo", "CON.", "cOnIn$.txt", "CONOUT$.x",
                            "COM\xc2\xb9.txt", "lpt\xc2\xb2.txt", "COM\xc2\xb3.txt"}) {
        loc.folder_name = bad;
        CHECK(!make_backup_filename(loc, request, 1, fixtures));
    }
    for (const auto* reserved : {"CON", "PrN.foo", "AUX", "NUL", "COM1.txt", "LPT9.foo",
                                "CONIN$.foo", "CONOUT$.txt"}) {
        loc.folder_name = reserved;
        auto result = make_backup_filename(loc, request, 1);
        CHECK(result && result->find(" -") != std::string::npos);
    }
    loc.folder_name = "CON." + std::string(98, 'x');
    auto trimmed = make_backup_filename(loc, request, 1);
    CHECK(trimmed && trimmed->starts_with("CON -.") && trimmed->size() <= 124);
}
void invalid_paths(const fs::path& root) {
    auto parent = root / "outside";
    CHECK(fs::create_directory(parent));
    auto score = parent / "Score.jnx";
    CHECK(!locate_score_backups(score, false, parent, document));
    CHECK(!locate_score_backups(score, false, parent / "", document));
    CHECK(!locate_score_backups(score, false, score / "appdata", document));
    CHECK(!fs::exists(score));
#if defined(_WIN32)
    // DOS and extended DOS aliases denote the same physical parent.
    auto alias = fs::path(LR"(\\?\)" + parent.native());
    CHECK(!locate_score_backups(score, false, alias, document));
    CHECK(!locate_score_backups(alias / "Score.jnx", false, parent, document));
#endif
    auto null_native = (parent / "hidden").native();
    null_native.push_back(fs::path::value_type{});
    null_native += fs::path("suffix").native();
    const auto null_path = fs::path(null_native);
    BackupLocation loc{null_path, "Song", ".jnx", true};
    CHECK(!ensure_backup_directory(loc));
    CHECK(!choose_backup_destination(loc, request));
    CHECK(!measure_backup_storage(null_path));
    CHECK(!locate_score_backups(null_path / "Score.jnx", true, {}, document));
    CHECK(!fs::exists(parent / "hidden"));

    // Final trailing separator must never hide a directory symlink.
    const auto elsewhere = root / "real";
    CHECK(fs::create_directory(elsewhere));
    put(elsewhere / "private");
    const auto link = parent / "shortcut";
    std::error_code ec;
    fs::create_directory_symlink(elsewhere, link, ec);
    if (!ec) {
        loc.directory = link / "";
        CHECK(!ensure_backup_directory(loc));
        CHECK(!choose_backup_destination(loc, request));
        CHECK(!measure_backup_storage(loc.directory));
        CHECK(fs::file_size(elsewhere / "private") == 4);
    }
    loc.directory = parent / "absent";
    CHECK(measure_backup_storage(loc.directory).value() == 0);
    CHECK(!choose_backup_destination(loc, request));
    CHECK(!fs::exists(loc.directory));
}
void windows_path_shapes() {
    using jubelle::persistence::detail::windows_backup_io_name;
    CHECK(windows_backup_io_name(LR"(C:\Music\Backups)").value() == LR"(C:\Music\Backups)");
    const auto drive = std::wstring(LR"(C:\Music\)") + std::wstring(250, L'x');
    CHECK(windows_backup_io_name(drive).value() == LR"(\\?\)" + drive);
    const auto unc = std::wstring(LR"(\\server\share\)") + std::wstring(250, L'y');
    CHECK(windows_backup_io_name(unc).value() == std::wstring(LR"(\\?\UNC\)") + unc.substr(2));
    const auto extended = windows_backup_io_name(unc).value();
    CHECK(windows_backup_io_name(extended).value() == extended);
    for (const auto* rejected : {LR"(C:relative)", LR"(\\.\pipe\anything)",
         LR"(\\?\GLOBALROOT\Device\file)", LR"(\\?\C:\..\Backups)",
         LR"(C:\Music\.\Backups)", LR"(C:/Music/Backups)", LR"(C:\Music\Backups\)",
         LR"(\\server)", LR"(\\server\share)", LR"(\\?\UNC\server\share)", LR"(C:\Music\Backups:stream)", LR"(C:\Music\Backups.)",
         LR"(C:\Music\Backups )", LR"(C:\Music\\Backups)", LR"(C:\Music\NUL.txt)",
         LR"(\\?\C:\Music\LPT2.foo)", LR"(\\server\share\COM1.txt)",
         L"C:\\Music\\COM\u00b9.txt", L"C:\\Music\\foo.\x01"}) {
        CHECK(!windows_backup_io_name(rejected));
    }
    CHECK(windows_backup_io_name(LR"(C:\My Music\Backups)"));
    CHECK(windows_backup_io_name(LR"(C:\Music\CON -.txt)"));
    const auto over_component = std::wstring(LR"(C:\Music\)") + std::wstring(256, L'x');
    const auto rejected_component = windows_backup_io_name(over_component);
    CHECK(!rejected_component && rejected_component.error() == BackupOrganizationError::path_too_long);
    const auto too_long = std::wstring(LR"(C:\Music\)") + std::wstring(32767, L'x');
    auto refused = windows_backup_io_name(too_long);
    CHECK(!refused && refused.error() == BackupOrganizationError::path_too_long);
}
void long_paths(const fs::path& root) {
    // Nested app-data folder forces > 260 characters; only valid components.
    auto app = root;
    for (int i = 0; i < 7; ++i) app /= std::string(42, static_cast<char>('a' + i));
    auto anchor = app.parent_path();
#if defined(_WIN32)
    anchor = fs::path(LR"(\\?\)" + anchor.native());
#endif
    CHECK(fs::create_directories(anchor));
    const auto loc = locate_score_backups(root / "Song.jnx", false, app, document);
    CHECK(loc && loc->directory.native().size() > 260);
    CHECK(ensure_backup_directory(loc.value()));
    const auto dest = choose_backup_destination(loc.value(), request);
    CHECK(dest && dest->number == 1);
#if defined(_WIN32)
    CHECK(dest->path.native().starts_with(LR"(\\?\)"));
#endif
    // Direct exclusive writer is tested separately with a verified archive;
    // here create a real file at the long chosen destination.
    put(dest->path, "long");
    CHECK(measure_backup_storage(loc->directory).value() == 4);
    CHECK(choose_backup_destination(loc.value(), request).value().number == 2);
    // Remove the nested chain with its long I/O representation on Windows.
#if defined(_WIN32)
    std::error_code ec;
    auto extended = fs::path(LR"(\\?\)");
    extended += (root / std::string(42, 'a')).native();
    fs::remove_all(extended, ec);
    CHECK(!ec);
#endif
}
void native_component_limits(const fs::path& root) {
    // Actual native round trip of a composed 255-unit/byte ASCII backup
    // name. The long destination uses the same namespace as production.
    const auto dir = root / "native-limits";
    CHECK(fs::create_directory(dir));
    BackupLocation loc{dir, std::string(100, 'x'), ".jnx", true};
    const std::string reason(200, 'r');
    const BackupNameRequest pinned{when, reason, 2};
    const auto name = make_backup_filename(loc, pinned, 2);
    CHECK(name && name->size() == 255);
    const auto first = choose_backup_destination(loc, pinned);
    CHECK(first && first->number == 2);
    put(first->path, "max");
    CHECK(fs::file_size(first->path) == 3);
    const auto second = choose_backup_destination(loc, pinned);
    CHECK(second && second->number == 3);
    CHECK(first->path != second->path);
    CHECK(fs::remove(first->path));
    // File names with right-to-left scripts must survive native encoding
    // round trips without becoming ASCII substitutions. Fixture only.
    for (const auto& original : {fs::path(u8"\u0645\u0648\u0633\u064a\u0642\u0649"),
                                 fs::path(u8"\u05de\u05d5\u05d6\u05d9\u05e7\u05d4")}) {
        const auto project = dir / original;
        CHECK(fs::create_directory(project));
        auto settings = locate_score_backups(project / "Score.jnx", true, {}, document);
        CHECK(settings && ensure_backup_directory(settings.value()));
        const BackupNameRules fixtures{passthrough, key_passthrough, fixture_nfd};
        const auto target = choose_backup_destination(settings.value(), request, fixtures);
        CHECK(target);
        put(target->path);
        CHECK(utf8(target->path.filename()).starts_with(utf8(original)));
        CHECK(choose_backup_destination(settings.value(), request, fixtures).value().number == 2);
        CHECK(measure_backup_storage(settings->directory).value() == 4);
    }
#if defined(__APPLE__)
    // Refuse the specified macOS path limit before creating directories.
    auto excessive = dir;
    while (excessive.native().size() < 1024) excessive /= std::string(60, 'x');
    const BackupLocation too_long{excessive, "Song", ".jnx", true};
    const auto rejected = ensure_backup_directory(too_long);
    CHECK(!rejected && rejected.error() == BackupOrganizationError::path_too_long);
    CHECK(!measure_backup_storage(excessive));
    CHECK(!choose_backup_destination(too_long, request));
#endif
}
void dense_collisions(const fs::path& root) {
    auto dir = root / "collisions";
    CHECK(fs::create_directory(dir));
    BackupLocation loc{dir, "Dense Song", ".jnx", true};
    constexpr std::uint32_t count = 2048;
    for (std::uint32_t i = 1; i <= count; ++i) {
        auto name = make_backup_filename(loc, request, i).value();
        if (i % 2 == 0) name[0] = 'd'; // same logical key on either FS
        put(dir / name, "x");
    }
    const auto candidate = choose_backup_destination(loc, request);
    CHECK(candidate && candidate->number == count + 1);
    CHECK(measure_backup_storage(dir).value() == count);
    CHECK(!choose_backup_destination(loc, request, {passthrough, empty_key, fixture_nfd}));
    CHECK(!choose_backup_destination(loc, request, {passthrough, nul_key, fixture_nfd}));
    CHECK(!fs::exists(candidate->path));
    // Same local wall-clock at a DST fold is handled by the collision number.
    CHECK(choose_backup_destination(loc, request).value().path == candidate->path);
}
std::string uuid(unsigned n);
void disconnected_storage(const fs::path& root) {
    const auto volume = root / "detachable";
    const auto parked = root / "detached";
    const auto project = volume / "Project";
    CHECK(fs::create_directories(project));
    const auto local = locate_score_backups(project / "Score.jnx", true, {}, document).value();
    CHECK(measure_backup_storage(local.directory).value() == 0);
    CHECK(ensure_backup_directory(local));
    put(local.directory / "previous.jnx", "123456");
    const auto appbase = volume / "AppData";
    CHECK(fs::create_directory(appbase));
    const auto external = locate_score_backups(root / "Score.jnx", false,
        appbase / "Backups", document).value();
    CHECK(ensure_backup_directory(external));
    put(external.directory / "copy.jnx", "abc");
    BackupStorageWarnings warns(5);
    CHECK(!warns.observe(document, measure_backup_storage(external.directory)).value());

    // Rename the scratch tree away to simulate an unavailable mount/path.
    // This deliberately does not claim a real disk eject or SMB disconnect.
    fs::rename(volume, parked);
    const auto unavailable = measure_backup_storage(local.directory);
    CHECK(!unavailable && unavailable.error() == BackupOrganizationError::inaccessible_folder);
    CHECK(!warns.observe(document, unavailable));
    CHECK(!measure_backup_storage(external.directory));
    CHECK(!ensure_backup_directory(external));
    CHECK(!ensure_backup_directory(local));
    CHECK(!choose_backup_destination(local, request));
    CHECK(!fs::exists(volume)); // no accidentally rebuilt local mount tree
    fs::rename(parked, volume);
    CHECK(measure_backup_storage(local.directory).value() == 6);
    CHECK(measure_backup_storage(external.directory).value() == 3);
    auto notice = warns.observe(document, measure_backup_storage(local.directory));
    CHECK(notice && notice->has_value() && notice->value().size_bytes == 6);
    fs::rename(volume, parked);
    CHECK(!warns.observe(document, measure_backup_storage(local.directory)));
    CHECK(!warns.observe(uuid(1), measure_backup_storage(local.directory)));
    fs::rename(parked, volume);
    CHECK(!warns.observe(document, measure_backup_storage(local.directory)).value());
    CHECK(warns.observe(uuid(1), measure_backup_storage(local.directory)).value());
    CHECK(choose_backup_destination(local, request));
    CHECK(fs::file_size(local.directory / "previous.jnx") == 6);
    CHECK(fs::file_size(external.directory / "copy.jnx") == 3);

    // A stale app-data backup area replaced by a directory symlink is
    // refused; no new user-folder content is created.
    const auto area = appbase / "Backups";
    const auto saved_area = appbase / "offline";
    fs::rename(area, saved_area);
    std::error_code ec;
    fs::create_directory_symlink(project, area, ec);
    if (!ec) {
        CHECK(!ensure_backup_directory(external));
        CHECK(!choose_backup_destination(external, request));
        CHECK(!measure_backup_storage(external.directory));
        CHECK(!fs::exists(project / document));
        CHECK(fs::remove(area));
    }
    fs::rename(saved_area, area);
    CHECK(measure_backup_storage(external.directory).value() == 3);
}
// Deterministic movement after the directory iterator has finished, while
// the candidate key is computed; no time-based sleeps or race assumptions.
fs::path disappearing_directory, parked_directory;
BackupOrganizationResult<std::string> disconnect_during_key(std::string_view name) {
    std::error_code ec;
    fs::rename(disappearing_directory, parked_directory, ec);
    CHECK(!ec);
    return ascii_backup_name_rules().name_key(name);
}
void disconnected_during_selection(const fs::path& root) {
    disappearing_directory = root / "scan-disconnect";
    parked_directory = root / "scan-disconnected";
    CHECK(fs::create_directory(disappearing_directory));
    BackupLocation location{disappearing_directory, "Song", ".jnx", true};
    const auto choice = choose_backup_destination(location, request,
        {ascii_backup_name_rules().fit_derived, disconnect_during_key});
    CHECK(!choice && choice.error() == BackupOrganizationError::inaccessible_folder);
    CHECK(!fs::exists(disappearing_directory));
    fs::rename(parked_directory, disappearing_directory);
    CHECK(choose_backup_destination(location, request).value().number == 1);
}
void permissions(const fs::path& root) {
    const auto denied = root / "denied";
    CHECK(fs::create_directory(denied));
    auto loc = locate_score_backups(denied / "Score.jnx", true, {}, document);
    CHECK(loc);
#if !defined(_WIN32)
    if (::geteuid() != 0) {
        fs::permissions(denied, fs::perms::owner_read | fs::perms::owner_exec);
        const auto create = ensure_backup_directory(loc.value());
        fs::permissions(denied, fs::perms::owner_all);
        CHECK(!create && create.error() == BackupOrganizationError::inaccessible_folder);
        CHECK(!fs::exists(loc->directory));
        CHECK(ensure_backup_directory(loc.value()));
        const auto nested = loc->directory / "nested";
        CHECK(fs::create_directory(nested));
        put(nested / "file");
        fs::permissions(nested, fs::perms::none);
        const auto incomplete = measure_backup_storage(loc->directory);
        fs::permissions(nested, fs::perms::owner_all);
        CHECK(!incomplete && incomplete.error() == BackupOrganizationError::inaccessible_folder);
        BackupStorageWarnings warning(3);
        CHECK(!warning.observe(document, incomplete));
        CHECK(warning.observe(document, measure_backup_storage(loc->directory)).value());
        fs::permissions(loc->directory, fs::perms::none);
        const auto inaccessible = choose_backup_destination(loc.value(), request);
        fs::permissions(loc->directory, fs::perms::owner_all);
        CHECK(!inaccessible);
        CHECK(measure_backup_storage(loc->directory).value() == 4);
    }
#else
    // Windows ACL authorization is an OS-specific manual test.
    CHECK(ensure_backup_directory(loc.value()));
#endif
}
io::IoStatus disk_full(io::FaultPoint point) {
    if (point == io::FaultPoint::temp_half_written)
        return io::IoError{io::IoErrc::disk_full, 0};
    return io::IoStatus::ok();
}
void interruption(const fs::path& root) {
    const auto project = root / "interruption";
    CHECK(fs::create_directory(project));
    const auto loc = locate_score_backups(project / "Score.jnx", true, {}, document);
    CHECK(loc && ensure_backup_directory(loc.value()));
    const auto target = choose_backup_destination(loc.value(), request);
    CHECK(target);
    const auto previous = project / "Score.jnx";
    NativeManifest manifest;
    manifest.document_id = document;
    manifest.writer = {"1.0.0", {1, 0}, "2026-12-30T17:04:05Z"};
    const std::string payload = "{\"text\":\"stress fixture\"}";
    const auto bytes = std::as_bytes(std::span(payload));
    const NativePartView parts[] = {{"score/score.json", bytes}};
    manifest.parts.push_back(make_part_record("score/score.json", "score", "json", true, bytes).value());
    manifest.content_digest = compute_content_digest(manifest.parts).value();
    const auto archive = write_native_archive(manifest, parts, 1000000).value();
    put(previous, archive);
    io::set_fault_hook(disk_full);
    auto result = write_score_backup(target->path, archive, document, manifest.content_digest, 66);
    io::set_fault_hook(nullptr);
    CHECK(!result && std::get<io::IoError>(result.error()).code == io::IoErrc::disk_full);
    CHECK(fs::is_empty(loc->directory));
    // Folder disappears after selecting but before publishing.
    CHECK(fs::remove(loc->directory));
    CHECK(!write_score_backup(target->path, archive, document, manifest.content_digest, 67));
    CHECK(!fs::exists(loc->directory));
    CHECK(fs::file_size(previous) == archive.size());
    CHECK(ensure_backup_directory(loc.value()));
    auto retry = choose_backup_destination(loc.value(), request);
    CHECK(retry && retry->number == 1);
    CHECK(write_score_backup(retry->path, archive, document, manifest.content_digest, 68));
    CHECK(measure_backup_storage(loc->directory).value() == archive.size());
}
void concurrent_publish(const fs::path& root) {
    const auto project = root / "concurrent";
    CHECK(fs::create_directory(project));
    const auto loc = locate_score_backups(project / "Score.jnx", true, {}, document);
    CHECK(loc && ensure_backup_directory(loc.value()));
    NativeManifest manifest;
    manifest.document_id = document;
    manifest.writer = {"1.0.0", {1, 0}, "2026-12-30T17:04:05Z"};
    const std::string payload = "{\"text\":\"concurrent synthetic fixture\"}";
    const auto bytes = std::as_bytes(std::span(payload));
    const NativePartView parts[] = {{"score/score.json", bytes}};
    manifest.parts.push_back(make_part_record("score/score.json", "score", "json", true, bytes).value());
    manifest.content_digest = compute_content_digest(manifest.parts).value();
    const auto archive = write_native_archive(manifest, parts, 1000000).value();
    constexpr unsigned workers = 8;
    constexpr unsigned rounds = 12;
    std::barrier start(static_cast<std::ptrdiff_t>(workers));
    std::atomic<std::uint32_t> nonce{1};
    std::atomic<unsigned> completed{0};
    std::array<std::thread, workers> threads;
    for (auto& thread : threads) {
        thread = std::thread([&] {
            for (unsigned round = 0; round < rounds; ++round) {
                BackupNameRequest local_request = request;
                // All workers deliberately inspect an identical initial snapshot
                // before attempting publication. Exclusive writer must arbitrate.
                auto destination = choose_backup_destination(loc.value(), local_request);
                CHECK(destination);
                start.arrive_and_wait();
                for (;;) {
                    const auto current = nonce.fetch_add(1);
                    const auto result = write_score_backup(destination->path, archive, document,
                                                          manifest.content_digest, current);
                    if (result) { completed.fetch_add(1); break; }
                    const auto* failure = std::get_if<io::IoError>(&result.error());
                    CHECK(failure && failure->code == io::IoErrc::already_exists);
                    CHECK(destination->number < std::numeric_limits<std::uint32_t>::max());
                    local_request.first_number = destination->number + 1;
                    destination = choose_backup_destination(loc.value(), local_request);
                    CHECK(destination);
                }
                start.arrive_and_wait();
            }
        });
    }
    for (auto& thread : threads) thread.join();
    CHECK(completed.load() == workers * rounds);
    CHECK(measure_backup_storage(loc->directory).value() == archive.size() * workers * rounds);
    unsigned entries = 0;
    for (const auto& entry : fs::directory_iterator(loc->directory)) {
        CHECK(entry.is_regular_file());
        ++entries;
    }
    CHECK(entries == workers * rounds);
    for (std::uint32_t n = 1; n <= workers * rounds; ++n) {
        const auto name = make_backup_filename(loc.value(), request, n);
        CHECK(name);
        const auto found = io::read_file(loc->directory / name.value());
        CHECK(found);
        CHECK(std::string_view(reinterpret_cast<const char*>(found.value().data()), found.value().size()) == archive);
    }
    CHECK(choose_backup_destination(loc.value(), request).value().number == workers * rounds + 1);
}
std::string uuid(unsigned n) {
    std::string key = "00112233-4455-6677-8899-aabbccdd0000";
    for (std::size_t i = 0; i < 4; ++i) {
        key[key.size() - 1 - i] = "0123456789abcdef"[n & 15u];
        n >>= 4u;
    }
    return key;
}
void actual_large_size(const fs::path& root) {
#if defined(__linux__)
    // Sparse on the Linux test filesystem: exercise real metadata at the
    // default boundary without reading or writing a gigabyte of payload.
    const auto dir = root / "sparse-storage";
    CHECK(fs::create_directory(dir));
    const auto file = dir / "large.jnx";
    put(file, "");
    fs::resize_file(file, default_backup_warning_bytes);
    BackupStorageWarnings warnings;
    CHECK(measure_backup_storage(dir).value() == default_backup_warning_bytes);
    CHECK(!warnings.observe(document, measure_backup_storage(dir).value()).value());
    fs::resize_file(file, default_backup_warning_bytes + 1);
    const auto size = measure_backup_storage(dir);
    CHECK(size && size.value() == default_backup_warning_bytes + 1);
    CHECK(warnings.observe(document, size.value()).value());
    CHECK(!warnings.observe(document, size.value()).value());
#else
    (void)root; // numeric threshold boundaries are exercised on every OS
#endif
}
void warnings() {
    constexpr std::uintmax_t thresholds[]{0, 123, 1'000'000'000, std::numeric_limits<std::uintmax_t>::max() - 1};
    for (const auto limit : thresholds) {
        BackupStorageWarnings warnings(limit);
        for (unsigned i = 0; i < 512; ++i) {
            auto id = uuid(i);
            CHECK(!warnings.observe(id, limit).value());
            if (limit != 0) CHECK(!warnings.observe(id, limit - 1).value());
            const auto notice = warnings.observe(id, limit + 1);
            CHECK(notice && notice->has_value() && notice->value().threshold_bytes == limit);
            CHECK(!warnings.observe(id, limit + 1).value());
            CHECK(!warnings.observe(id, 0).value());
            CHECK(!warnings.observe(id, std::numeric_limits<std::uintmax_t>::max()).value());
        }
        BackupStorageWarnings new_session(limit);
        CHECK(new_session.observe(uuid(0), limit + 1).value());
    }
}
} // namespace

int main() {
    Temporary temp;
    unicode_and_components(temp.path);
    invalid_paths(temp.path);
    windows_path_shapes();
    long_paths(temp.path);
    native_component_limits(temp.path);
    dense_collisions(temp.path);
    disconnected_storage(temp.path);
    disconnected_during_selection(temp.path);
    permissions(temp.path);
    interruption(temp.path);
    concurrent_publish(temp.path);
    actual_large_size(temp.path);
    warnings();
    std::cout << "Backup organization stress: 2048 collision entries; 2048 warning project/threshold combinations; 96 concurrent backup publications\n";
}
