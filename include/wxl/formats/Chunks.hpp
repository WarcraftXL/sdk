// SPDX-License-Identifier: GPL-3.0-or-later
// A chunk reader: a bounds-checked walk over the tagged chunks of a file buffer, without allocation.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace wxl::formats
{
    /// How a format stores its four-character tags. Terrain, map objects and physics write them reversed
    /// ("MVER" is the bytes R E V M); models write them as read ("MD21" is the bytes M D 2 1).
    enum class TagOrder : uint8_t
    {
        Reversed,
        AsRead,
    };

    /// One character of a tag as an unsigned byte (a helper of Tag; a plain function so that no
    /// `wxl::formats::detail` hides the SDK's `wxl::detail` from code inside this namespace).
    constexpr uint32_t TagByte(char c) { return static_cast<uint32_t>(static_cast<uint8_t>(c)); }

    /// A tag's value as the file's first four bytes read as a little-endian integer; usable in a constant
    /// expression (a `case` label, a `static_assert`).
    /// Example: `Tag("MCNK")` for terrain, `Tag("MD21", TagOrder::AsRead)` for a model.
    constexpr uint32_t Tag(const char (&text)[5], TagOrder order = TagOrder::Reversed)
    {
        return order == TagOrder::Reversed
            ? (TagByte(text[0]) << 24 | TagByte(text[1]) << 16 | TagByte(text[2]) << 8 | TagByte(text[3]))
            : (TagByte(text[3]) << 24 | TagByte(text[2]) << 16 | TagByte(text[1]) << 8 | TagByte(text[0]));
    }

    /// The tag as text, as the format's documentation spells it ("MCNK"); `out` holds five bytes.
    inline const char* TagText(uint32_t tag, char (&out)[5], TagOrder order = TagOrder::Reversed)
    {
        for (int i = 0; i < 4; ++i)
        {
            const int shift = order == TagOrder::Reversed ? 24 - 8 * i : 8 * i;
            const char c = static_cast<char>(tag >> shift & 0xFF);
            out[i] = c >= 0x20 && c < 0x7F ? c : '?';
        }
        out[4] = '\0';
        return out;
    }

    /// One chunk: its tag, its data's bytes, and where its header starts in the buffer walked.
    struct Chunk
    {
        uint32_t tag = 0;
        std::span<const uint8_t> data;
        size_t offset = 0;

        uint32_t Size() const { return static_cast<uint32_t>(data.size()); }

        /// The data as one record, or null when the chunk is shorter than the record.
        template <class T>
        const T* As() const
        {
            return data.size() >= sizeof(T) ? reinterpret_cast<const T*>(data.data()) : nullptr;
        }

        /// The data as an array of records (a trailing partial record is not part of it).
        template <class T>
        std::span<const T> Array() const
        {
            return { reinterpret_cast<const T*>(data.data()), data.size() / sizeof(T) };
        }

        /// Whether the data is a whole number of records.
        template <class T>
        bool Exact() const { return data.size() % sizeof(T) == 0; }
    };

    /// Why a walk stopped before the end of its buffer.
    enum class ChunkError : uint8_t
    {
        None,
        TruncatedHeader, ///< fewer than 8 bytes left for a header
        TruncatedData,   ///< a header names more bytes than the buffer holds
    };

    /// The chunks of a buffer in order. A walk stops at the first chunk that does not fit and says why.
    /// Example: `for (const Chunk& c : Chunks(bytes)) if (c.tag == Tag("MVER")) ...`
    class Chunks
    {
    public:
        static constexpr size_t kHeaderSize = 8;

        explicit Chunks(std::span<const uint8_t> buffer, size_t start = 0) : m_buffer(buffer), m_start(start) {}

        class Iterator
        {
        public:
            Iterator(const Chunks* owner, size_t at) : m_owner(owner), m_at(at)
            {
                if (owner)
                    Read();
            }

            const Chunk& operator*() const { return m_chunk; }
            const Chunk* operator->() const { return &m_chunk; }
            Iterator& operator++()
            {
                m_at = m_next;
                Read();
                return *this;
            }
            bool operator!=(const Iterator& other) const { return m_at != other.m_at; }

        private:
            void Read()
            {
                const auto buffer = m_owner->m_buffer;
                if (m_at >= buffer.size())
                {
                    m_at = kEnd;
                    return;
                }
                if (buffer.size() - m_at < kHeaderSize)
                    return Stop(ChunkError::TruncatedHeader);
                uint32_t head[2];
                std::memcpy(head, buffer.data() + m_at, sizeof head);
                if (head[1] > buffer.size() - m_at - kHeaderSize)
                    return Stop(ChunkError::TruncatedData);
                m_chunk = { head[0], buffer.subspan(m_at + kHeaderSize, head[1]), m_at };
                m_next = m_at + kHeaderSize + head[1];
            }

            void Stop(ChunkError error)
            {
                m_owner->m_error = error;
                m_owner->m_errorAt = m_at;
                m_at = kEnd;
            }

            const Chunks* m_owner;
            size_t m_at;
            size_t m_next = 0;
            Chunk m_chunk;
        };

        Iterator begin() const
        {
            m_error = ChunkError::None;
            return { this, m_start };
        }
        Iterator end() const { return { nullptr, kEnd }; }

        /// The first chunk with that tag, or false.
        bool Find(uint32_t tag, Chunk& out) const
        {
            for (const Chunk& chunk : *this)
                if (chunk.tag == tag)
                    return out = chunk, true;
            return false;
        }

        /// What stopped the last walk early, and the offset of the header it could not read.
        ChunkError Error() const { return m_error; }
        size_t ErrorAt() const { return m_errorAt; }

    private:
        static constexpr size_t kEnd = static_cast<size_t>(-1);

        std::span<const uint8_t> m_buffer;
        size_t m_start;
        mutable ChunkError m_error = ChunkError::None;
        mutable size_t m_errorAt = 0;

        friend class Iterator;
    };

    /// The chunks inside one chunk's data, skipping `header` bytes first (a terrain chunk's fixed header).
    inline Chunks Inside(const Chunk& chunk, size_t header = 0) { return Chunks(chunk.data, header); }
}
