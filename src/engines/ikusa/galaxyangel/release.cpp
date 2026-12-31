// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/release.h"

#include "common/fs.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <system_error>
#include <utility>

namespace reluva::ikusa::galaxyangel {

namespace {

struct Contents {
    uint64_t size;
    const char *md5; // of the whole file
};

struct InstalledFile {
    const char *name;
    Contents contents;
};

// The files of version 1.00, their sizes and MD5s from its CDs' data1.hdr
// (docs/engines/ikusa/games/galaxyangel/formats/files.md). Left out are
// those setup adds that the game doesn't need, and GA_config.ini, which a
// player may have changed.
constexpr InstalledFile kGame[] = {
    {"GA.exe", {970813, "e74fe7bbcdc771d8d5e0234cb2c577de"}},
    {"Iks2DGrp.dll", {688191, "1fc4e07b2458c1a9f184388e5eb11cd4"}},
    {"Iks3DGrp.dll", {524288, "31ad50a27d824ab1f8563bf457922ba9"}},
    {"IksApp.dll", {131131, "e61e94e37c0d2fed30894687b7d27c60"}},
    {"IksBase.dll", {213053, "558214303f6c040656c1e170b5ae29a7"}},
    {"IksSnd.dll", {127037, "f91613f68c3c1b0f49ed0022b8fc629e"}},
    {"Dat/gadat000.p00", {68817, "90d51428c8b6dcd4c745be7c57438d88"}},
    {"Dat/gadat000.pak", {404, "f22a971bfacacf6f9b4baa94dc10fcdc"}},
    {"Dat/gadat001.p00", {854247, "a244b3a054e014d887edd961bf770aff"}},
    {"Dat/gadat001.pak", {3968, "e0b6763b0e2a83613ee291ccad8afda9"}},
    {"Dat/gadat002.p00", {3011354, "4e95f547e30bf75791173a3b2f6d6d69"}},
    {"Dat/gadat002.pak", {5108, "a768170e91460e50536f0632c47f2c47"}},
    {"Dat/gadat010.p00", {129101636, "f59c0a3e955d9139b39048d9ffce7c0d"}},
    {"Dat/gadat010.p01", {60857040, "ffa04356689935a6a2a86807d61b78df"}},
    {"Dat/gadat010.pak", {524, "6c0da97fd55dde3ea09edf69c579c5e8"}},
    {"Dat/gadat012.p00", {4777778, "656ed1da2d2c5c927f19ed0ec843a6d9"}},
    {"Dat/gadat012.pak", {1916, "c18d66b9bf8feb743bc69e4d434a31fb"}},
    {"Dat/gadat020.p00", {48661510, "7883c0bca270e17e3b3cd7feae21e4b0"}},
    {"Dat/gadat020.pak", {42212, "173739454b414112e2fe17bdaee5f342"}},
    {"Dat/gadat030.p00", {110500750, "f60aee0cf9624717cad812536722b9c3"}},
    {"Dat/gadat030.pak", {3944, "f869b9b50342be99506b267763c139a9"}},
    {"Dat/gadat031.p00", {47621992, "fbf940567ea81f5fe58937d26bef2dc1"}},
    {"Dat/gadat031.pak", {6140, "afd24b1032d66dcefc9a90ea28799344"}},
    {"Dat/gadat032.p00", {31618749, "11cc62416602a086a46312acffd81bf0"}},
    {"Dat/gadat032.pak", {26132, "e4d3c071def5f6cc680051151f845d8b"}},
    {"Dat/gadat041.p00", {19366232, "76bfa04c6b04856b81a3d18e9330c90d"}},
    {"Dat/gadat041.pak", {6140, "4eb91ffc32448ff88e72bddda9eed44d"}},
    {"Dat/gadat042.p00", {12694735, "f1a4a76e1f17cc5e78bb24d84fcfaa35"}},
    {"Dat/gadat042.pak", {26144, "f0780bd15814a44aef52a8492b8825ae"}},
    {"Dat/gadat100.pak", {602116, "0d29cffcce0a25fbd71885028bac58c6"}},
};

constexpr InstalledFile kVoices[] = {
    {"Dat/gadat011.p00", {134189024, "afdf0dc18efff58edd4768aa663e2289"}},
    {"Dat/gadat011.p01", {134189056, "eb69f7f41459a3acb95c94f815927e3b"}},
    {"Dat/gadat011.p02", {134180912, "33e264c34e78472d0bdbaffa751abf52"}},
    {"Dat/gadat011.p03", {134179776, "53b9002283dba6cb1b85e7ad3985aa58"}},
    {"Dat/gadat011.p04", {108250456, "9baaa6fe1b94773ef8a40e3cecb423b8"}},
    {"Dat/gadat011.pak", {152744, "71efd387561180adc80181a8db395322"}},
};

// Under one name, a movie of 640 x 480 and one of 320 x 240.
struct Movie {
    const char *name;
    std::array<Contents, 2> sets;
};

constexpr Movie kMovies[] = {
    {"Dat/gadat101.pak",
     {{{86161412, "494b5696b8491e02e1b613b6a375e49a"}, {26071044, "88b3bd59eb1943e9a7611b3c8525faf9"}}}},
    {"Dat/gadat102.pak",
     {{{64028676, "d1f28ad641233bd49cd609ff0ce953c9"}, {22083588, "0310f58d43378b87955cb49590e000d1"}}}},
    {"Dat/gadat103.pak",
     {{{14141444, "04c78b067be0ddbffa5d5a250789e1ed"}, {4909060, "33fce362e222e4837c28935b5a1ddac0"}}}},
    {"Dat/gadat104.pak",
     {{{41984004, "8b1c0046f798691401de7645fa7ffd5e"}, {13338628, "a45353a4baf9b3e529f3deaf92b1e903"}}}},
    {"Dat/gadat105.pak",
     {{{47458308, "35773ddeb03b9c791b605894ffbdc94a"}, {16199684, "efef8e276c5df2f52854febff6ba238d"}}}},
    {"Dat/gadat106.pak",
     {{{21508100, "7824303a5be7c1571d94a72d41d84c65"}, {7712772, "24e3f893a049333d79f5e9741a249e6a"}}}},
    {"Dat/gadat107.pak",
     {{{15253508, "471c12fd9d810ab06820879f7f52812e"}, {5304324, "5fdc0d0fcbe9dc7ab828a3e5e82ff09e"}}}},
    {"Dat/gadat108.pak",
     {{{15263748, "22364efdaf0c4580a9545923bf858e8f"}, {5310468, "a8ebf3fa9ae409c3820d15d7709acde0"}}}},
    {"Dat/gadat109.pak",
     {{{21688324, "bb24a92c7af765b73b95a6ad5524711e"}, {7452676, "e01af6e8b1c17a6fff63001e2afa51eb"}}}},
    {"Dat/gadat110.pak",
     {{{15659012, "5e4231365cca48f178e8398a81d41850"}, {5437444, "5041df8dfb4323445b788daab4f92b77"}}}},
    {"Dat/gadat111.pak",
     {{{8359940, "837148d35adecd9ea94c2c398493ffc7"}, {2893828, "528b8377880eac2b2670bd9e41b93c7c"}}}},
    {"Dat/gadat114.pak",
     {{{23775236, "938489aa609f2b3888fcb82036d3b635"}, {8454148, "02d640e5d111b9d809b15a51a03d5b9f"}}}},
    {"Dat/gadat115.pak",
     {{{18270212, "0ee57fcf6a05746937ffda567799c312"}, {5812228, "807006b6c1ee23addf47c0b0291d5843"}}}},
    {"Dat/gadat116.pak",
     {{{22472708, "8677058886717731b3b21d32600dcf10"}, {7141380, "28a73de6ae810482d3273f70ec7f801e"}}}},
    {"Dat/gadat117.pak",
     {{{20103172, "9bd8635a62b5e8acdd797d0f652795b4"}, {6455300, "e5d69621b9a9bcd59866113b7be665b3"}}}},
    {"Dat/gadat118.pak",
     {{{27799556, "aee02912c0f413f39b1a280f8a9daa23"}, {8957956, "58480ebbe7a3bd578facc2564f5b3c43"}}}},
    {"Dat/gadat119.pak",
     {{{31156228, "ce72c4306d8124cfcdfc3797c48cb422"}, {10534916, "5123f2e10e584cd83f6f8a9b0e6d13c8"}}}},
    {"Dat/gadat120.pak",
     {{{20207620, "5cfeb40522e95fca5c136149b0c6a2d7"}, {6948868, "8abb2df13133f1ebb763415a6f235f82"}}}},
    {"Dat/gadat121.pak",
     {{{46168068, "e20f08708e05bd638508463c4b0f6516"}, {16142340, "019c021df427f3270e7d1557bff6d825"}}}},
    {"Dat/gadat122.pak",
     {{{10659844, "4a82ccd62906c8385204e9d5d192726f"}, {3596292, "cdb880fff4a2eae9af638b02545829b5"}}}},
    {"Dat/gadat123.pak",
     {{{27394052, "9e236ed371e9c965becb310cb7825c73"}, {9605124, "0f1a201fe13fcfae4ff5ffe915d4a195"}}}},
    {"Dat/gadat124.pak",
     {{{24418308, "b47862b2bccc2dcfa9893f76636ed8a2"}, {8423428, "d59f620dd82a24f9cdd71c74ed866c01"}}}},
    {"Dat/gadat126.pak",
     {{{20314116, "50780e5ebbfa1ce12b63617b653c7ba4"}, {7124996, "0722d1f5928f1dd34ac4ab6209cb45f2"}}}},
    {"Dat/gadat127.pak",
     {{{51562500, "0d7645ceb9938c9bc115c1960d3d09c6"}, {17737732, "5a607570d2bf7adf68f5e44a1cffe46e"}}}},
    {"Dat/gadat128.pak",
     {{{40761348, "42b3a6d34663b0eae370ea79c6683d0c"}, {14401540, "70812d72a8a79c1c79544c9ccd8dd71c"}}}},
    {"Dat/gadat129.pak",
     {{{28194820, "a9d7ec63f4b1e9226232f00398ad85d2"}, {9730052, "7fbb46749bbca48adac317b349863c47"}}}},
    {"Dat/gadat130.pak",
     {{{39192580, "b9f64bdf22d8efcce7e64e3504b390cb"}, {13625348, "33ade480231d03200d6177219960e4c9"}}}},
    {"Dat/gadat131.pak",
     {{{49850372, "08734439aa21a202884c0511f236c6ec"}, {17072132, "b75df04e6a28068ad5d0ed2ee5aab464"}}}},
    {"Dat/gadat132.pak",
     {{{103862276, "aa5eec93bca5d9e9dfd91a6876ce98af"}, {46823428, "9eecd56fb50e3e4b60c65e8f96478329"}}}},
};

// A movie the game was playing when it was stopped is left with its first
// 1,024 bytes unscrambled (formats/movies.md), which the game puts right.
// It then starts as MPEG-1 does.
bool leftUnscrambled(const std::filesystem::path &file) {
    std::array<char, 4> start{};
    std::ifstream(file, std::ios::binary).read(start.data(), start.size());
    return start == std::array<char, 4>{0, 0, 1, '\xba'};
}

FileTest wholeFile(std::vector<Contents> either) {
    return [either = std::move(either)](const std::filesystem::path &file) -> std::string {
        std::error_code ec;
        const auto size = std::filesystem::file_size(file, ec);
        if (ec)
            return "can't be read";
        const auto wanted =
            std::find_if(either.begin(), either.end(), [&](const Contents &c) { return c.size == size; });
        if (wanted == either.end())
            return std::to_string(size) + " bytes, not the " + std::to_string(either.front().size) +
                   " of the Japanese release";
        if (leftUnscrambled(file))
            return {};
        const auto md5 = fs::md5File(file, 0);
        if (!md5)
            return "can't be read";
        return *md5 == wanted->md5 ? std::string() : "its contents aren't the Japanese release's";
    };
}

template<class Files>
size_t missingOf(const Files &files, const std::filesystem::path &dir) {
    return size_t(std::count_if(std::begin(files), std::end(files),
                                [&](const auto &file) { return !fs::findFile(dir, file.name).has_value(); }));
}

} // namespace

// By its program, one of its libraries, and the archives of its tables and
// of its scripts.
const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = {
        {kId,
         "Galaxy Angel (Japanese 1.00)",
         "ja",
         "windows",
         {{"GA.exe", "48474ff9033d40bc9977dcf2db75517e", 970813},
          {"IksBase.dll", "92f2d27b815592e5005dcd0fbf0ac778", 213053},
          {"Dat/gadat000.pak", "f22a971bfacacf6f9b4baa94dc10fcdc", 404},
          {"Dat/gadat001.pak", "e0b6763b0e2a83613ee291ccad8afda9", 3968}}},
    };
    return kVariants;
}

std::string versionIn(const std::filesystem::path &dir) {
    return detectFromTable("", variants(), dir).empty() ? "" : "1.00";
}

std::string missingContent(const std::filesystem::path &dir) {
    std::string out;
    if (missingOf(kVoices, dir) > 0)
        out = "Its voices aren't all here. They're the six gadat011 files on its second CD: copy them into the game's "
              "Dat folder.";
    if (const size_t movies = missingOf(kMovies, dir); movies > 0)
        out += (out.empty() ? "" : " ") + std::to_string(movies) + " of its " + std::to_string(std::size(kMovies)) +
               (movies == 1 ? " movies isn't" : " movies aren't") + " here. Import the game from its CDs to have them.";
    return out;
}

std::vector<FileCheck> fileChecks(const std::filesystem::path &dir) {
    std::vector<FileCheck> checks;
    for (const InstalledFile &file : kGame)
        checks.push_back({file.name, wholeFile({file.contents})});
    for (const InstalledFile &file : kVoices)
        if (fs::findFile(dir, file.name))
            checks.push_back({file.name, wholeFile({file.contents})});
    for (const Movie &movie : kMovies)
        if (fs::findFile(dir, movie.name))
            checks.push_back({movie.name, wholeFile({movie.sets.begin(), movie.sets.end()})});
    return checks;
}

} // namespace reluva::ikusa::galaxyangel
