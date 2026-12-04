// SPDX-License-Identifier: GPL-3.0-or-later
// A corpus harness for tests: every file of a folder read once into one reused buffer, chunk tags counted per
// kind, bytes kept counted against a budget. Never part of an extension: it reads the disk and prints.

#pragma once

#include "wxl/formats/Chunks.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace wxl::corpus
{
    /// One file of the corpus: its path relative to the root and its bytes (valid during the callback).
    struct File
    {
        std::string path;
        std::span<const uint8_t> bytes;
    };

    /// Walks a folder's files in sorted order; `keep(path)` picks them, `fn(file)` reads each. A file that
    /// cannot be opened is skipped. Returns the number of files read, or -1 when the folder cannot be opened.
    inline long Walk(const std::string& root, const std::function<bool(const std::string&)>& keep,
                     const std::function<void(const File&)>& fn)
    {
        namespace fs = std::filesystem;
        std::error_code error;
        std::vector<std::string> paths;
        for (fs::recursive_directory_iterator it(root, error), end; !error && it != end; it.increment(error))
        {
            if (!it->is_regular_file())
                continue;
            std::string rel = fs::relative(it->path(), root, error).generic_string();
            if (keep(rel))
                paths.push_back(std::move(rel));
        }
        if (error && paths.empty())
            return -1;
        std::sort(paths.begin(), paths.end());
        std::vector<uint8_t> buffer;
        long read = 0;
        for (const std::string& rel : paths)
        {
            std::ifstream in(fs::path(root) / rel, std::ios::binary | std::ios::ate);
            if (!in)
                continue;
            const auto size = static_cast<size_t>(in.tellg());
            buffer.resize(size);
            in.seekg(0);
            in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(size));
            fn({ rel, { buffer.data(), size } });
            ++read;
        }
        return read;
    }

    /// Counts of one tag in one kind of file: occurrences, files holding it, bytes.
    struct TagCount
    {
        uint64_t count = 0;
        uint64_t files = 0;
        uint64_t bytes = 0;
    };

    /// Tags met per kind ("root", "root/MCNK", "tex0"...), and which of them a handler names.
    class Census
    {
    public:
        void Count(const std::string& kind, uint32_t tag, uint64_t bytes)
        {
            TagCount& c = m_kinds[kind][tag];
            ++c.count;
            c.bytes += bytes;
            bool& seen = m_inFile[{ kind, tag }];
            if (!seen)
            {
                ++c.files;
                seen = true;
            }
        }

        /// The file is done: its next tag counts as one more file again.
        void EndFile() { m_inFile.clear(); }

        /// Marks a tag of a kind as handled, by the handler's name.
        void Handled(const std::string& kind, uint32_t tag, const char* handler) { m_handlers[kind][tag] = handler; }

        /// Every tag met without a handler, printed; the number of them.
        int Unhandled(FILE* out) const
        {
            int missing = 0;
            char text[5];
            for (const auto& [kind, tags] : m_kinds)
                for (const auto& [tag, count] : tags)
                {
                    if (HandlerOf(kind, tag))
                        continue;
                    ++missing;
                    std::fprintf(out, "UNHANDLED %-12s %s  %llu in %llu files\n", kind.c_str(),
                                 formats::TagText(tag, text), static_cast<unsigned long long>(count.count),
                                 static_cast<unsigned long long>(count.files));
                }
            return missing;
        }

        /// The whole table: kind, tag, counts, handler.
        void Print(FILE* out) const
        {
            char text[5];
            for (const auto& [kind, tags] : m_kinds)
                for (const auto& [tag, count] : tags)
                {
                    const std::string* handler = HandlerOf(kind, tag);
                    std::fprintf(out, "%-12s %s %10llu occ %8llu files %14llu B  %s\n", kind.c_str(),
                                 formats::TagText(tag, text), static_cast<unsigned long long>(count.count),
                                 static_cast<unsigned long long>(count.files),
                                 static_cast<unsigned long long>(count.bytes), handler ? handler->c_str() : "-");
                }
        }

    private:
        const std::string* HandlerOf(const std::string& kind, uint32_t tag) const
        {
            const auto k = m_handlers.find(kind);
            if (k == m_handlers.end())
                return nullptr;
            const auto t = k->second.find(tag);
            return t == k->second.end() ? nullptr : &t->second;
        }

        std::map<std::string, std::map<uint32_t, TagCount>> m_kinds;
        std::map<std::string, std::map<uint32_t, std::string>> m_handlers;
        std::map<std::pair<std::string, uint32_t>, bool> m_inFile;
    };

    /// Bytes kept against a budget, per asset and in total; Over() lists the assets past it.
    class Budget
    {
    public:
        void Add(const std::string& asset, uint64_t fileBytes, uint64_t keptBytes, uint64_t allowedBytes)
        {
            ++m_assets;
            m_file += fileBytes;
            m_kept += keptBytes;
            m_allowed += allowedBytes;
            if (keptBytes > allowedBytes)
            {
                ++m_over;
                m_worst = std::max(m_worst, keptBytes - allowedBytes);
                if (m_examples.size() < kExamplesKept)
                    m_examples.push_back(asset);
            }
        }

        /// Prints up to `examples` of the first assets past their budget (at most 10 are kept); the number past it.
        uint64_t Over(FILE* out, size_t examples = 10) const
        {
            for (size_t i = 0; i < m_examples.size() && i < examples; ++i)
                std::fprintf(out, "OVER BUDGET %s\n", m_examples[i].c_str());
            return m_over;
        }

        void Print(FILE* out) const
        {
            const double n = m_assets ? static_cast<double>(m_assets) : 1.0;
            std::fprintf(out,
                         "budget: %llu assets, file %.1f KB, kept %.1f KB, allowed %.1f KB (averages); %llu over "
                         "(worst +%llu B)\n",
                         static_cast<unsigned long long>(m_assets), static_cast<double>(m_file) / n / 1024.0,
                         static_cast<double>(m_kept) / n / 1024.0, static_cast<double>(m_allowed) / n / 1024.0,
                         static_cast<unsigned long long>(m_over), static_cast<unsigned long long>(m_worst));
        }

    private:
        static constexpr size_t kExamplesKept = 10;

        uint64_t m_assets = 0, m_file = 0, m_kept = 0, m_allowed = 0, m_over = 0, m_worst = 0;
        std::vector<std::string> m_examples;
    };
}
