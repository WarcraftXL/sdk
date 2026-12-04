// SPDX-License-Identifier: GPL-3.0-or-later
// FileDataID -> path: a sorted index built once from a content pack's listfile, then read in place.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

namespace wxl::formats
{
    /// The index file's header: "WXLF", version, rows, bytes of names, and the hash of the listfile it came from.
    struct FdidIndexHeader
    {
        char magic[4];
        uint32_t version;
        uint32_t count;
        uint32_t namesSize;
        uint64_t sourceHash;
    };
    static_assert(sizeof(FdidIndexHeader) == 24);

    /// One row: an id and where its zero-ended path starts in the names block.
    struct FdidRow
    {
        uint32_t id;
        uint32_t name;
    };

    inline constexpr uint32_t kFdidIndexVersion = 2;

    /// FNV-1a 64 of bytes: names the cached index of a listfile.
    inline uint64_t Fnv1a64(std::span<const uint8_t> bytes)
    {
        uint64_t hash = 0xCBF29CE484222325ULL;
        for (uint8_t b : bytes)
            hash = (hash ^ b) * 0x100000001B3ULL;
        return hash;
    }

    /// Builds the index of a listfile (`id;path` lines, '/' or '\'): rows sorted by id, paths with '\'.
    /// Lines that are not `<digits>;<path>` are left out; a later duplicate id is left out. Run once per pack.
    inline std::vector<uint8_t> BuildFdidIndex(std::string_view csv, uint64_t sourceHash)
    {
        std::vector<FdidRow> rows;
        std::vector<char> names;
        for (size_t at = 0; at < csv.size();)
        {
            size_t end = csv.find('\n', at);
            if (end == std::string_view::npos)
                end = csv.size();
            std::string_view line = csv.substr(at, end - at);
            at = end + 1;
            if (!line.empty() && line.back() == '\r')
                line.remove_suffix(1);
            const size_t semi = line.find(';');
            if (semi == 0 || semi == std::string_view::npos || semi + 1 >= line.size() || semi > 10)
                continue;
            uint64_t id = 0;
            bool digits = true;
            for (char c : line.substr(0, semi))
            {
                digits = digits && c >= '0' && c <= '9';
                id = id * 10 + static_cast<uint64_t>(c - '0');
            }
            if (!digits || id > UINT32_MAX)
                continue;
            rows.push_back({ static_cast<uint32_t>(id), static_cast<uint32_t>(names.size()) });
            for (char c : line.substr(semi + 1))
                names.push_back(c == '/' ? '\\' : c);
            names.push_back('\0');
        }
        std::stable_sort(rows.begin(), rows.end(), [](const FdidRow& a, const FdidRow& b) { return a.id < b.id; });
        rows.erase(std::unique(rows.begin(), rows.end(), [](const FdidRow& a, const FdidRow& b) { return a.id == b.id; }),
                   rows.end());
        const FdidIndexHeader header{ { 'W', 'X', 'L', 'F' }, kFdidIndexVersion, static_cast<uint32_t>(rows.size()),
                                      static_cast<uint32_t>(names.size()), sourceHash };
        const size_t rowBytes = rows.size() * sizeof(FdidRow);
        std::vector<uint8_t> out(sizeof header + rowBytes + names.size());
        std::memcpy(out.data(), &header, sizeof header);
        // memcpy with a null source is undefined even for no bytes: an empty listfile has no rows and no names.
        if (!rows.empty())
            std::memcpy(out.data() + sizeof header, rows.data(), rowBytes);
        if (!names.empty())
            std::memcpy(out.data() + sizeof header + rowBytes, names.data(), names.size());
        return out;
    }

    /// A view over an index's bytes (kept by its owner, 4-byte aligned as a vector's or a file read's are):
    /// lookups are a binary search, nothing allocated.
    class FdidIndex
    {
    public:
        /// False when the bytes are not a whole index of this version; the view is then empty.
        bool Open(std::span<const uint8_t> bytes)
        {
            m_header = {};
            m_rows = {};
            m_names = {};
            if (bytes.size() < sizeof(FdidIndexHeader))
                return false;
            FdidIndexHeader header;
            std::memcpy(&header, bytes.data(), sizeof header);
            if (std::memcmp(header.magic, "WXLF", 4) != 0 || header.version != kFdidIndexVersion)
                return false;
            // In 64 bits: a size_t of 32 bits would wrap on a count of 2^29 rows or more, and a forged header
            // could then pass the size check below.
            const uint64_t rowBytes = static_cast<uint64_t>(header.count) * sizeof(FdidRow);
            if (bytes.size() != sizeof header + rowBytes + header.namesSize || (header.namesSize && bytes.back() != 0))
                return false;
            m_header = header;
            m_rows = { reinterpret_cast<const FdidRow*>(bytes.data() + sizeof header), header.count };
            m_names = { reinterpret_cast<const char*>(bytes.data() + sizeof header + static_cast<size_t>(rowBytes)),
                        header.namesSize };
            return true;
        }

        /// The path of an id ('\' separators), or null when the listfile does not name it.
        const char* Name(uint32_t id) const
        {
            const auto it = std::lower_bound(m_rows.begin(), m_rows.end(), id,
                                             [](const FdidRow& row, uint32_t v) { return row.id < v; });
            if (it == m_rows.end() || it->id != id || it->name >= m_names.size())
                return nullptr;
            return m_names.data() + it->name;
        }

        size_t Count() const { return m_rows.size(); }
        uint64_t SourceHash() const { return m_header.sourceHash; }

    private:
        FdidIndexHeader m_header{};
        std::span<const FdidRow> m_rows;
        std::span<const char> m_names;
    };

    /// The canonical name of an id no listfile names: "fdid\<id>.<ext>", so the client's caches still share it.
    inline const char* FallbackName(uint32_t id, const char* extension, char (&out)[32])
    {
        char digits[11];
        int n = 0;
        do
            digits[n++] = static_cast<char>('0' + id % 10);
        while ((id /= 10) != 0);
        size_t at = 0;
        for (const char* p = "fdid\\"; *p;)
            out[at++] = *p++;
        while (n)
            out[at++] = digits[--n];
        out[at++] = '.';
        for (const char* p = extension; *p && at < sizeof out - 1;)
            out[at++] = *p++;
        out[at] = '\0';
        return out;
    }

    /// Lookups across the indexes of several content packs, the first pack that names an id winning.
    template <size_t N>
    class FdidResolver
    {
        static_assert(N > 0, "a resolver holds at least one pack");

    public:
        bool Add(const FdidIndex& index)
        {
            if (m_count == N)
                return false;
            m_indexes[m_count++] = &index;
            return true;
        }

        const char* Name(uint32_t id) const
        {
            for (size_t i = 0; i < m_count; ++i)
                if (const char* name = m_indexes[i]->Name(id))
                    return name;
            return nullptr;
        }

        size_t Packs() const { return m_count; }

    private:
        const FdidIndex* m_indexes[N] = {};
        size_t m_count = 0;
    };
}
