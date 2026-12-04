// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-formats-check.exe: the chunk walk, the map object format, the FileDataID index, the memory accounts and the corpus
// harness on made-up bytes; the model and terrain formats and the model extension's shared constants are checked in
// FormatsCheckModels.cpp.

#include "wxl/formats/Chunks.hpp"
#include "wxl/corpus/Corpus.hpp"
#include "wxl/formats/FileDataIds.hpp"
#include "wxl/formats/WmoFormat.hpp"
#include "wxl/mem/Accounts.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <tuple>
#include <vector>

// FormatsCheckUnit.cpp: a second translation unit that includes Accounts.hpp and registers an account of its own.
int AccountsSeenByTheOtherUnit();

// FormatsCheckModels.cpp: the model and terrain format tables, the draw tag and the skin-sheet recipe; the failures.
int ModelAndTerrainFormats();

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    namespace fmt = wxl::formats;
    namespace fs = std::filesystem;

    // A tag in a constant expression: the reversed order reads as the integer of the file's bytes.
    static_assert(fmt::Tag("MVER") == 0x4D564552);
    static_assert(fmt::Tag("MD21", fmt::TagOrder::AsRead) == 0x3132444D);

    void Put(std::vector<uint8_t>& out, const char (&tag)[5], const std::vector<uint8_t>& data,
             fmt::TagOrder order = fmt::TagOrder::Reversed)
    {
        const uint32_t head[2] = { fmt::Tag(tag, order), static_cast<uint32_t>(data.size()) };
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(head), reinterpret_cast<const uint8_t*>(head) + 8);
        out.insert(out.end(), data.begin(), data.end());
    }

    void ChunkWalk()
    {
        const uint8_t mver[4] = { 'R', 'E', 'V', 'M' };
        uint32_t read = 0;
        std::memcpy(&read, mver, 4);
        CHECK(read == fmt::Tag("MVER"));
        const uint8_t md21[4] = { 'M', 'D', '2', '1' };
        std::memcpy(&read, md21, 4);
        CHECK(read == fmt::Tag("MD21", fmt::TagOrder::AsRead));
        char text[5];
        CHECK(std::strcmp(fmt::TagText(fmt::Tag("MCNK"), text), "MCNK") == 0);
        CHECK(std::strcmp(fmt::TagText(fmt::Tag("MD21", fmt::TagOrder::AsRead), text, fmt::TagOrder::AsRead), "MD21") == 0);

        std::vector<uint8_t> file;
        Put(file, "MVER", { 18, 0, 0, 0 });
        Put(file, "MCNK", std::vector<uint8_t>(12, 7));
        Put(file, "MH2O", {});
        int n = 0;
        uint32_t sizes = 0;
        for (const fmt::Chunk& c : fmt::Chunks(file))
            ++n, sizes += c.Size();
        CHECK(n == 3 && sizes == 16); // every chunk walked, in order, with its size

        fmt::Chunk found;
        const fmt::Chunks walk(file);
        CHECK(walk.Find(fmt::Tag("MVER"), found) && *found.As<uint32_t>() == 18);
        CHECK(found.Array<uint16_t>().size() == 2 && found.Exact<uint16_t>());
        CHECK(!walk.Find(fmt::Tag("MDDF"), found));
        CHECK(found.As<uint64_t>() == nullptr); // a record longer than the chunk

        // A size past the end stops the walk at that header.
        std::vector<uint8_t> cut = file;
        cut.resize(cut.size() - 1);
        cut[12 + 4] = 200;
        const fmt::Chunks broken(cut);
        n = 0;
        for (const fmt::Chunk& c : broken)
            (void)c, ++n;
        CHECK(n == 1 && broken.Error() == fmt::ChunkError::TruncatedData && broken.ErrorAt() == 12);

        const std::vector<uint8_t> tail = { 1, 2, 3 };
        const fmt::Chunks headerless(tail);
        for (const fmt::Chunk& c : headerless)
            (void)c;
        CHECK(headerless.Error() == fmt::ChunkError::TruncatedHeader);

        // Sub-chunks after a fixed header.
        std::vector<uint8_t> mcnk(0x80, 0);
        Put(mcnk, "MCVT", std::vector<uint8_t>(8, 1));
        std::vector<uint8_t> outer;
        Put(outer, "MCNK", mcnk);
        fmt::Chunk chunk;
        fmt::Chunks(outer).Find(fmt::Tag("MCNK"), chunk);
        fmt::Chunk inner;
        CHECK(fmt::Inside(chunk, 0x80).Find(fmt::Tag("MCVT"), inner) && inner.Size() == 8);
    }

    namespace wmo = wxl::formats::wmo;

    static_assert(wmo::kMogpHeaderSize == 0x44 && wmo::kVersion == 17);
    static_assert(wmo::kBatchFlagWideMaterial == 0x2 && wmo::kPolySize == 2 && wmo::kWidePolySize == 4);
    static_assert(wmo::kGroupFlags2SplitParent == 0x40 && wmo::kGroupFlags2SplitChild == 0x80);
    static_assert(wmo::kWidePolyFlagQueryGroundType == 0x100 && wmo::kWidePolyNoMaterial == 0xFFFF);

    void WmoTables()
    {
        CHECK(wmo::Table(wmo::FileKind::Root).size() == 35);
        CHECK(wmo::Table(wmo::FileKind::Group).size() == 35 && wmo::Table(wmo::FileKind::Lod).size() == 35);
        CHECK(wmo::Table(wmo::FileKind::Count).empty() && wmo::Table(wmo::FileKind::Root, 14).empty());

        // One row per kind, scope, tag and version, each named, in the table of its own kind.
        std::set<std::tuple<wmo::FileKind, wmo::Scope, uint32_t, uint32_t>> keys;
        bool named = true, ownKind = true, sameAsGroup = true;
        for (const wmo::FileKind kind : { wmo::FileKind::Root, wmo::FileKind::Group, wmo::FileKind::Lod })
            for (const wmo::ChunkInfo& row : wmo::Table(kind))
            {
                keys.insert({ row.kind, row.scope, row.tag, row.version });
                named = named && row.name && row.name[0];
                ownKind = ownKind && row.kind == kind && row.version == wmo::kVersion;
            }
        for (size_t i = 0; i < wmo::kGroupChunks.size(); ++i)
        {
            const wmo::ChunkInfo& group = wmo::kGroupChunks[i];
            const wmo::ChunkInfo& lod = wmo::kLodChunks[i];
            sameAsGroup = sameAsGroup && group.scope == lod.scope && group.tag == lod.tag &&
                          group.recordSize == lod.recordSize && group.fixedSize == lod.fixedSize;
        }
        CHECK(keys.size() == 105 && named && ownKind && sameAsGroup);

        CHECK(wmo::Find(wmo::FileKind::Group, wmo::Scope::Mogp, fmt::Tag("MOVT")) != nullptr);
        CHECK(wmo::Find(wmo::FileKind::Lod, wmo::Scope::Mogp, fmt::Tag("MOVT")) != nullptr);
        CHECK(wmo::Find(wmo::FileKind::Root, wmo::Scope::Top, fmt::Tag("MOVT")) == nullptr);
        CHECK(wmo::Find(wmo::FileKind::Group, wmo::Scope::Top, fmt::Tag("MOVT")) == nullptr);
        CHECK(wmo::Find(wmo::FileKind::Group, wmo::Scope::Top, fmt::Tag("MOGP")) != nullptr);
        CHECK(wmo::Find(wmo::FileKind::Root, wmo::Scope::Top, fmt::Tag("MOHD"), 14) == nullptr);

        const wmo::ChunkInfo* moba = wmo::Find(wmo::FileKind::Group, wmo::Scope::Mogp, fmt::Tag("MOBA"));
        CHECK(moba && moba->recordSize == 24 && !wmo::LayoutProblem(*moba, 48) && wmo::LayoutProblem(*moba, 50));
        const wmo::ChunkInfo* mohd = wmo::Find(wmo::FileKind::Root, wmo::Scope::Top, fmt::Tag("MOHD"));
        CHECK(mohd && mohd->fixedSize == 64 && !wmo::LayoutProblem(*mohd, 64) && wmo::LayoutProblem(*mohd, 60));
        const wmo::ChunkInfo* motx = wmo::Find(wmo::FileKind::Root, wmo::Scope::Top, fmt::Tag("MOTX"));
        CHECK(motx && !wmo::LayoutProblem(*motx, 0) && !wmo::LayoutProblem(*motx, 77)); // free-sized text
        const wmo::ChunkInfo* mopy = wmo::Find(wmo::FileKind::Group, wmo::Scope::Mogp, fmt::Tag("MOPY"));
        const wmo::ChunkInfo* mpy2 = wmo::Find(wmo::FileKind::Group, wmo::Scope::Mogp, fmt::Tag("MPY2"));
        CHECK(mopy && mpy2 && mopy->recordSize == wmo::kPolySize && mpy2->recordSize == wmo::kWidePolySize);
        CHECK(std::strcmp(wmo::KindName(wmo::FileKind::Lod), "lod") == 0 && std::strcmp(wmo::KindName(wmo::FileKind::Count), "?") == 0);
    }

    void WmoNames()
    {
        wmo::FileKind kind = wmo::FileKind::Group;
        CHECK(wmo::KindOf("Stormwind.wmo", kind) && kind == wmo::FileKind::Root);
        CHECK(wmo::KindOf("stormwind_012.wmo", kind) && kind == wmo::FileKind::Group);
        CHECK(wmo::KindOf("stormwind_012_LOD1.WMO", kind) && kind == wmo::FileKind::Lod); // any letter case
        CHECK(wmo::KindOf("8hu_lod1.wmo", kind) && kind == wmo::FileKind::Root);          // _lodN without a group number
        CHECK(wmo::KindOf("a_12.wmo", kind) && kind == wmo::FileKind::Root);              // two digits are no group number
        CHECK(wmo::KindOf("_012.wmo", kind) && kind == wmo::FileKind::Group);
        CHECK(wmo::KindOf("x_001_lod3.wmo", kind) && kind == wmo::FileKind::Lod);
        CHECK(!wmo::KindOf("stormwind.blp", kind) && !wmo::KindOf("wmo", kind) && !wmo::KindOf("", kind));
        CHECK(wmo::KindOf(".wmo", kind) && kind == wmo::FileKind::Root);

        CHECK(wmo::GroupFileName("world\\wmo\\Keep", 7) == "world\\wmo\\Keep_007.wmo");
        CHECK(wmo::GroupFileName("keep.WMO", 12, 2) == "keep_012_lod2.wmo");
        CHECK(wmo::GroupFileName("keep", 1234) == "keep_1234.wmo");
        // The names it makes read back as the kind they stand for.
        CHECK(wmo::KindOf(wmo::GroupFileName("keep", 5), kind) && kind == wmo::FileKind::Group);
        CHECK(wmo::KindOf(wmo::GroupFileName("keep", 5, 1), kind) && kind == wmo::FileKind::Lod);
    }

    void WmoSniff()
    {
        std::vector<uint8_t> root;
        Put(root, "MVER", { 17, 0, 0, 0 });
        Put(root, "MOHD", std::vector<uint8_t>(64));
        std::vector<uint8_t> group;
        Put(group, "MVER", { 17, 0, 0, 0 });
        Put(group, "MOGP", std::vector<uint8_t>(wmo::kMogpHeaderSize));

        CHECK(wmo::Sniff(wmo::FileKind::Group, root) == wmo::FileKind::Root); // a root under a group's name
        CHECK(wmo::Sniff(wmo::FileKind::Lod, root) == wmo::FileKind::Root);
        CHECK(wmo::Sniff(wmo::FileKind::Root, group) == wmo::FileKind::Group);
        CHECK(wmo::Sniff(wmo::FileKind::Lod, group) == wmo::FileKind::Lod);   // a named distance group stays one
        CHECK(wmo::Sniff(wmo::FileKind::Root, {}) == wmo::FileKind::Root);    // nothing to read: the named kind
        CHECK(wmo::Sniff(wmo::FileKind::Group, std::vector<uint8_t>{ 1, 2, 3 }) == wmo::FileKind::Group);

        std::vector<uint8_t> versionOnly;
        Put(versionOnly, "MVER", { 17, 0, 0, 0 });
        CHECK(wmo::Sniff(wmo::FileKind::Lod, versionOnly) == wmo::FileKind::Lod);
        std::vector<uint8_t> other;
        Put(other, "MVER", { 17, 0, 0, 0 });
        Put(other, "MZZZ", { 1 });
        CHECK(wmo::Sniff(wmo::FileKind::Group, other) == wmo::FileKind::Group);
        std::vector<uint8_t> cut = group;
        cut.resize(cut.size() - 1); // MOGP cut short: its tag is still read
        CHECK(wmo::Sniff(wmo::FileKind::Root, cut) == wmo::FileKind::Root);
    }

    void WmoGroupIndex()
    {
        std::vector<uint8_t> mogp(wmo::kMogpHeaderSize, 0xEE);
        Put(mogp, "MOPY", { 1, 2, 3, 4 });
        for (uint8_t i = 0; i < 5; ++i) // a fifth set is left out
            Put(mogp, "MOTV", std::vector<uint8_t>(8, static_cast<uint8_t>(10 + i)));
        Put(mogp, "MOVT", std::vector<uint8_t>(24, 5));
        for (uint8_t i = 0; i < 3; ++i) // a third set is left out
            Put(mogp, "MOCV", std::vector<uint8_t>(4, static_cast<uint8_t>(20 + i)));
        Put(mogp, "MOBA", std::vector<uint8_t>(48, 6));
        Put(mogp, "MOGX", std::vector<uint8_t>(256, 7));
        Put(mogp, "MZZZ", { 9 });
        Put(mogp, "MOVT", std::vector<uint8_t>(12, 8)); // a repeated single tag: the last one stays
        std::vector<uint8_t> file;
        Put(file, "MVER", { 17, 0, 0, 0 });
        Put(file, "MOGP", mogp);

        std::span<const uint8_t> body;
        CHECK(wmo::MogpBody(file, body));
        CHECK(body.size() == mogp.size() - wmo::kMogpHeaderSize);
        CHECK(body.data() == file.data() + 12 + 8 + wmo::kMogpHeaderSize);
        const wmo::GroupIndex index = wmo::IndexGroup(body);
        CHECK(!index.cut && index.mopy && index.mopy.size == 4 && index.mopy.data[3] == 4);
        CHECK(index.motvCount == 4 && index.motv[0].data[0] == 10 && index.motv[3].data[0] == 13 && index.motv[3].size == 8);
        CHECK(index.mocvCount == 2 && index.mocv[0].data[0] == 20 && index.mocv[1].data[0] == 21);
        CHECK(index.movt.size == 12 && index.movt.data[0] == 8);
        CHECK(index.moba.size == 48 && index.mogx.size == 256);
        CHECK(!index.mpy2 && !index.movi && !index.movx && !index.monr && !index.molr && !index.modr && !index.mobn);
        CHECK(!index.mobr && !index.mliq && !index.mori && !index.morb && !index.moqg && !index.moc2);

        // A sub-chunk that runs past the data: the ones before it stay.
        std::vector<uint8_t> cutBody(body.begin(), body.end());
        cutBody.resize(cutBody.size() - 6);
        const wmo::GroupIndex cut = wmo::IndexGroup(cutBody);
        CHECK(cut.cut && cut.mopy && cut.movt.size == 24 && cut.mogx.size == 256 && cut.motvCount == 4);

        // No MOGP, or one shorter than its header.
        std::vector<uint8_t> none;
        Put(none, "MVER", { 17, 0, 0, 0 });
        CHECK(!wmo::MogpBody(none, body));
        std::vector<uint8_t> shortHeader = none;
        Put(shortHeader, "MOGP", std::vector<uint8_t>(wmo::kMogpHeaderSize - 1));
        CHECK(!wmo::MogpBody(shortHeader, body));
        std::vector<uint8_t> headerOnly = none;
        Put(headerOnly, "MOGP", std::vector<uint8_t>(wmo::kMogpHeaderSize));
        CHECK(wmo::MogpBody(headerOnly, body) && body.empty() && !wmo::IndexGroup(body).mopy);
    }

    void FileDataIds()
    {
        const std::string csv = "53188;world/maps/azeroth/azeroth_32_48.adt\r\n12;Tileset/A_s.blp\nnot;a row\n"
                                "12;duplicate\n4294967296;too big\n7;World/b.m2";
        const auto bytes = fmt::BuildFdidIndex(csv, 99);
        fmt::FdidIndex index;
        CHECK(index.Open(bytes) && index.Count() == 3); // bad lines left out
        CHECK(index.Name(12) && std::strcmp(index.Name(12), "Tileset\\A_s.blp") == 0); // the first duplicate wins
        CHECK(index.Name(53188) && std::strcmp(index.Name(53188), "world\\maps\\azeroth\\azeroth_32_48.adt") == 0);
        CHECK(index.Name(8) == nullptr && index.SourceHash() == 99);

        auto cut = bytes;
        cut.pop_back();
        CHECK(!index.Open(cut) && index.Count() == 0 && index.Name(12) == nullptr);

        // An empty listfile is a header alone, and opens as an empty index.
        fmt::FdidIndex empty;
        CHECK(empty.Open(fmt::BuildFdidIndex("", 5)) && empty.Count() == 0 && empty.Name(1) == nullptr);

        // A forged header: 2^29 rows of 8 bytes wrap to zero in a 32-bit size, and the header alone would pass.
        std::vector<uint8_t> forged(sizeof(fmt::FdidIndexHeader));
        const fmt::FdidIndexHeader header{ { 'W', 'X', 'L', 'F' }, fmt::kFdidIndexVersion, 0x20000000u, 0, 0 };
        std::memcpy(forged.data(), &header, sizeof header);
        CHECK(!empty.Open(forged));

        char out[32];
        CHECK(std::strcmp(fmt::FallbackName(3745031, "blp", out), "fdid\\3745031.blp") == 0);
        CHECK(std::strcmp(fmt::FallbackName(0, "m2", out), "fdid\\0.m2") == 0);

        const auto otherBytes = fmt::BuildFdidIndex("8;eight\n12;other twelve\n", 1);
        fmt::FdidIndex other;
        other.Open(otherBytes);
        CHECK(index.Open(bytes));
        fmt::FdidResolver<2> packs;
        CHECK(packs.Add(index) && packs.Add(other) && !packs.Add(other) && packs.Packs() == 2);
        CHECK(std::strcmp(packs.Name(12), "Tileset\\A_s.blp") == 0 && std::strcmp(packs.Name(8), "eight") == 0);
        CHECK(packs.Name(9) == nullptr);

        CHECK(fmt::Fnv1a64({}) == 0xCBF29CE484222325ULL);
        const uint8_t a = 'a';
        CHECK(fmt::Fnv1a64({ &a, 1 }) == 0xAF63DC4C8601EC8CULL);
    }

    wxl::mem::Account g_roots("test.root");
    wxl::mem::Account g_tex("test.tex0");

    void Memory()
    {
        g_roots.Load(1000, 800);
        g_roots.Load(500, 400);
        g_roots.Free(800);
        g_tex.Load(10, 10);
        const auto t = g_roots.Read();
        CHECK(t.loads == 2 && t.frees == 1 && t.fileBytes == 1500 && t.keptBytes == 1200);
        CHECK(t.liveBytes == 400 && t.peakBytes == 1200 && t.freedBytes == 800);

        // The registry is one per DLL, shared by its translation units: this unit sees the account of the
        // other one, and the other one sees ours.
        int accounts = 0;
        wxl::mem::Account::Visit([&](const wxl::mem::Account& a) { accounts += a.Kind()[0] == 't'; });
        CHECK(accounts == 3);
        CHECK(AccountsSeenByTheOtherUnit() == 3);
    }

    std::string ReadAll(std::FILE* file)
    {
        std::rewind(file);
        std::string text;
        for (int c; (c = std::fgetc(file)) != EOF;)
            text += static_cast<char>(c);
        return text;
    }

    void Census(std::FILE* sink)
    {
        wxl::corpus::Census census;
        census.Count("root", fmt::Tag("MCNK"), 10);
        census.Count("root", fmt::Tag("MCNK"), 10);
        census.Count("root", fmt::Tag("MHDR"), 64);
        census.EndFile();
        census.Count("root", fmt::Tag("MCNK"), 10);
        census.Handled("root", fmt::Tag("MCNK"), "RootChunk");
        CHECK(census.Unhandled(sink) == 1);
        CHECK(ReadAll(sink).find("MHDR  1 in 1 files") != std::string::npos);
        census.Handled("root", fmt::Tag("MHDR"), "Header");
        CHECK(census.Unhandled(sink) == 0);

        // MCNK: three occurrences in two files.
        std::rewind(sink);
        census.Print(sink);
        CHECK(ReadAll(sink).find("3 occ        2 files             30 B  RootChunk") != std::string::npos);

        wxl::corpus::Budget budget;
        budget.Add("a", 100, 90, 100);
        budget.Add("b", 100, 120, 100);
        CHECK(budget.Over(sink) == 1);
        CHECK(ReadAll(sink).find("OVER BUDGET b") != std::string::npos);
    }

    void Walk(const fs::path& root)
    {
        fs::remove_all(root);
        fs::create_directories(root / "sub");
        const auto write = [&](const char* name, const char* bytes)
        {
            std::ofstream(root / name, std::ios::binary) << bytes;
        };
        write("b.adt", "bb");
        write("a.adt", "a");
        write("sub/c.adt", "ccc");
        write("skip.txt", "x");

        std::vector<std::string> seen;
        std::size_t bytes = 0;
        const long read = wxl::corpus::Walk(root.string(), [](const std::string& path) { return path.ends_with(".adt"); },
                                            [&](const wxl::corpus::File& file)
                                            {
                                                seen.push_back(file.path);
                                                bytes += file.bytes.size();
                                            });
        CHECK(read == 3 && bytes == 6);
        CHECK(seen == std::vector<std::string>({ "a.adt", "b.adt", "sub/c.adt" })); // sorted, '/' separators
        CHECK(wxl::corpus::Walk((root / "missing").string(), [](const std::string&) { return true; },
                                [](const wxl::corpus::File&) {}) == -1);
        fs::remove_all(root);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    ChunkWalk();
    WmoTables();
    WmoNames();
    WmoSniff();
    WmoGroupIndex();
    g_failures += ModelAndTerrainFormats();
    FileDataIds();
    Memory();

    // The harness prints to a file of the temporary folder (the C runtime's tmpfile writes to a drive's root on Windows).
    const fs::path scratch = fs::temp_directory_path() / "wxl-formats-check";
    fs::remove_all(scratch);
    fs::create_directories(scratch);
    std::FILE* sink = std::fopen((scratch / "census.txt").string().c_str(), "w+");
    CHECK(sink != nullptr);
    if (sink)
    {
        Census(sink);
        std::fclose(sink);
    }
    Walk(scratch / "corpus");
    fs::remove_all(scratch);

    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
