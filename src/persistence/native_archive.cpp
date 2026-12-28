#include "jubelle/persistence/native_archive.h"
#include "manifest_internal.h"

#include <algorithm>
#include <new>
#include <vector>

namespace jubelle::persistence {
namespace {

bool supported(const ArchiveEntry& entry) noexcept {
    const auto& h = entry.central;
    constexpr unsigned utf8 = 1U << 11;
    // Only deflate may also carry the two compression-option bits.
    const unsigned options = h.method == 8 ? 6U : 0U;
    return (h.method == 0 || h.method == 8) && (h.flags & ~options) == utf8 &&
           h.dos_date == 0x21 && h.dos_time == 0 && entry.external_attributes == 0 &&
           entry.comment_bytes == 0;
}

bool excessive_ratio(const ArchiveHeader& h) noexcept {
    // ceil(size / 1000) avoids multiplication of an untrusted 64-bit size.
    return h.method == 8 && h.size > (1U << 20) &&
           h.compressed_size < 1 + (h.size - 1) / 1000;
}

} // namespace

core::Result<std::size_t, ArchiveError> preflight_native_archive(NativeDirectory d) try {
    using Error = ArchiveError;
    const auto fail = [](Error e) { return core::Unexpected<Error>(e); };
    if (d.declared_count > max_listed_parts + 2 || d.entries.size() > max_listed_parts + 2) {
        return fail(Error::limit_exceeded);
    }
    if (d.multi_disk || d.entries.size() != d.declared_count || d.entries.size() < 2) {
        return fail(Error::invalid_directory);
    }

    std::vector<const ArchiveEntry*> index;
    index.reserve(d.entries.size());
    std::uint64_t remaining = max_content_bytes;
    for (const auto& entry : d.entries) {
        const auto& h = entry.central;
        if (h.name.size() > 65535 || entry.local != h) {
            return fail(Error::inconsistent_headers);
        }
        if (!supported(entry)) {
            return fail(Error::unsupported_entry);
        }
        if (h.name != "mimetype" && h.name != manifest_name && !is_native_part_name(h.name)) {
            return fail(Error::invalid_name);
        }
        if (h.size > max_part_bytes || h.size > remaining || excessive_ratio(h)) {
            return fail(Error::limit_exceeded);
        }
        remaining -= h.size;
        if ((h.method == 0 && h.size != h.compressed_size) ||
            (h.method == 8 && h.compressed_size == 0)) {
            return fail(Error::invalid_extent);
        }
        index.push_back(&entry);
    }

    // Reuse one bounded pointer array for both orderings.
    std::sort(index.begin(), index.end(), [](auto a, auto b) {
        return detail::ascii_name_less(a->central.name, b->central.name);
    });
    for (std::size_t i = 1; i < index.size(); ++i) {
        if (!detail::ascii_name_less(index[i - 1]->central.name, index[i]->central.name)) {
            return fail(Error::duplicate_name);
        }
    }
    std::sort(index.begin(), index.end(), [](auto a, auto b) {
        return a->local_offset < b->local_offset;
    });
    auto boundary = d.directory_offset;
    for (auto it = index.rbegin(); it != index.rend(); ++it) {
        const auto& e = **it;
        const auto header = 30U + e.local.name.size() + e.local_extra_bytes;
        if (e.local_offset > boundary || header > boundary - e.local_offset ||
            e.local.compressed_size > boundary - e.local_offset - header) {
            return fail(Error::invalid_extent);
        }
        // [confirm] R-07/R-08: native writers have no padding. For raw
        // native archives refuse unindexed bytes so hidden local records
        // cannot escape the complete-directory checks.
        if (d.require_contiguous &&
            e.local.compressed_size != boundary - e.local_offset - header) {
            return fail(Error::invalid_extent);
        }
        boundary = e.local_offset;
    }

    const auto& first = *index.front();
    if (first.local_offset != 0 || first.local.name != "mimetype" || first.local.method != 0 ||
        first.local_extra_bytes || first.central_extra_bytes ||
        first.local.size != native_mime_type.size() || d.mime_bytes != native_mime_type) {
        return fail(Error::invalid_mimetype);
    }
    const auto* last = index.back();
    if (last->local.name != manifest_name || last->local.method != 8) {
        return fail(Error::invalid_manifest_entry);
    }
    return static_cast<std::size_t>(last - d.entries.data());
} catch (const std::bad_alloc&) {
    return core::Unexpected<ArchiveError>(ArchiveError::out_of_memory);
}

} // namespace jubelle::persistence
