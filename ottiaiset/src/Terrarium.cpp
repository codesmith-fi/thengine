#include "Terrarium.h"

#include <charconv>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace ottiaiset {
namespace {
constexpr std::string_view kMagic = "OTTIAISET_TERRARIUM";
template <class UInt> bool readUnsigned(std::istream& in, UInt& value) {
    std::string token;
    if (!(in >> token)) return false;
    const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value);
    return parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size();
}
bool valid(const Specimen& s) {
    const auto& c = s.critter;
    return c.id != 0 && !c.dead && c.generation >= 0 && c.children >= 0 &&
           c.parentA != c.id && c.parentB != c.id &&
           (!c.assisted || (c.parentA && c.parentB && c.parentA != c.parentB)) &&
           std::isfinite(c.age) && c.age >= 0 && c.age <= 1000 &&
           std::isfinite(s.collectedAt) && s.collectedAt >= 0 &&
           std::all_of(c.genes.begin(), c.genes.end(), [](float x) {
               return std::isfinite(x) && x >= 0 && x <= 1;
           });
}
}

Terrarium::AddResult Terrarium::collect(const Specimen& specimen) {
    if (!valid(specimen)) return {AddStatus::Invalid};
    // A replay of the same seed/id/genome is the same specimen. Divergent
    // genomes from an intervened replay can be collected independently.
    for (std::size_t i = 0; i < m_count; ++i) {
        const auto& s = m_specimens[i];
        if (s.seed == specimen.seed && s.critter.id == specimen.critter.id &&
            s.critter.genes == specimen.critter.genes) return {AddStatus::Duplicate, i};
    }
    if (m_count == kCapacity) return {AddStatus::Full};
    if (m_nextId == std::numeric_limits<std::uint64_t>::max()) return {AddStatus::Invalid};
    auto& stored = m_specimens[m_count];
    stored = specimen;
    stored.collectionId = m_nextId++;
    // Only stable specimen data is retained. Presentation does not simulate
    // hunger, age, or collisions and never references a live world creature.
    Critter snapshot;
    snapshot.id = specimen.critter.id;
    snapshot.genes = specimen.critter.genes;
    snapshot.body = buildBody(snapshot.genes);
    snapshot.generation = specimen.critter.generation;
    snapshot.children = specimen.critter.children;
    snapshot.age = specimen.critter.age;
    snapshot.parentA = specimen.critter.parentA;
    snapshot.parentB = specimen.critter.parentB;
    snapshot.assisted = specimen.critter.assisted;
    stored.critter = snapshot;
    return {AddStatus::Added, m_count++};
}

bool Terrarium::remove(std::size_t index) {
    if (index >= m_count) return false;
    for (std::size_t i = index + 1; i < m_count; ++i) m_specimens[i - 1] = m_specimens[i];
    m_specimens[--m_count] = {};
    return true;
}

std::string Terrarium::serialize() const {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << kMagic << ' ' << kSaveVersion << '\n' << m_count << ' ' << m_nextId << '\n'
        << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (std::size_t i = 0; i < m_count; ++i) {
        const auto& s = m_specimens[i];
        const auto& c = s.critter;
        out << s.collectionId << ' ' << s.seed << ' ' << c.id << ' ' << c.generation << ' ' << c.children << ' '
            << c.parentA << ' ' << c.parentB << ' ' << c.assisted << ' ' << c.age << ' '
            << s.collectedAt << ' ' << s.wet;
        for (float g : c.genes) out << ' ' << g;
        out << '\n';
    }
    return out.str();
}

Terrarium::DecodeResult Terrarium::deserialize(std::string_view data) {
    using Status = DecodeStatus;
    if (data.size() > kMaxSaveBytes) return {Status::Invalid};
    std::istringstream in{std::string(data)};
    in.imbue(std::locale::classic());
    std::string magic;
    int version = 0;
    std::size_t count = 0;
    if (!(in >> magic >> version) || magic != kMagic || version < 1) return {Status::Invalid};
    if (version > kSaveVersion) return {Status::UnsupportedVersion, version};
    if (!readUnsigned(in, count) || count > kCapacity) return {Status::Invalid, version};

    // V1 stored only a list of snapshots. V2 adds immutable collection IDs
    // and a monotonically increasing next ID, for future specimen references.
    // Decode each supported schema here; never change old field meanings.
    std::uint64_t nextId = 1;
    if (version == 2 && (!readUnsigned(in, nextId) || nextId == 0)) return {Status::Invalid, version};
    Terrarium loaded;
    for (std::size_t i = 0; i < count; ++i) {
        Specimen s;
        auto& c = s.critter;
        std::uint64_t collectionId = 0;
        if (version == 2 && (!readUnsigned(in, collectionId) || collectionId == 0 || collectionId >= nextId))
            return {Status::Invalid, version};
        int assisted = 0, wet = 0;
        if (!readUnsigned(in, s.seed) || !readUnsigned(in, c.id) || !(in >> c.generation >> c.children) ||
            !readUnsigned(in, c.parentA) || !readUnsigned(in, c.parentB) ||
            !(in >> assisted >> c.age >> s.collectedAt >> wet) || assisted < 0 || assisted > 1 || wet < 0 || wet > 1)
            return {Status::Invalid, version};
        c.assisted = assisted != 0;
        s.wet = wet != 0;
        for (float& g : c.genes) if (!(in >> g)) return {Status::Invalid, version};
        if (version == 2) {
            for (std::size_t j = 0; j < loaded.size(); ++j)
                if (loaded.at(j).collectionId == collectionId) return {Status::Invalid, version};
        }
        const auto result = loaded.collect(s);
        if (result.status != AddStatus::Added) return {Status::Invalid, version};
        if (version == 2) loaded.m_specimens[result.index].collectionId = collectionId;
    }
    in >> std::ws;
    if (!in.eof()) return {Status::Invalid, version};
    if (version == 2) loaded.m_nextId = nextId;
    *this = loaded;
    return {Status::Loaded, version};
}

} // namespace ottiaiset
