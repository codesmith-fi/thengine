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
constexpr std::uint32_t kGeneMask = (1u << kGeneCount) - 1;
bool validBirth(const BirthRecord& r) {
    return r.id && r.parentA != r.id && r.parentB != r.id && r.generation >= 0 &&
        (!r.assisted || (r.parentA && r.parentB && r.parentA != r.parentB)) &&
        !(r.fromB & ~kGeneMask) && !(r.mutations & ~kGeneMask) &&
        (!r.fromB || r.parentB) &&
        (!r.inheritanceKnown || r.parentA) &&
        (r.inheritanceKnown || (!r.fromB && !r.mutations)) &&
        std::all_of(r.genes.begin(),r.genes.end(),[](float x){return std::isfinite(x)&&x>=0&&x<=1;});
}
bool readInheritance(std::istream& in, bool& known, std::uint32_t& fromB, std::uint32_t& mutations) {
    int k = 0;
    if (!(in >> k) || (k != 0 && k != 1) || !readUnsigned(in,fromB) || !readUnsigned(in,mutations)) return false;
    known = k != 0; return true;
}
bool valid(const Specimen& s) {
    const auto& c = s.critter;
    if (!validBirth(birthRecord(c))) return false;
    for (std::size_t i=0;i<s.ancestors.size();++i) {
        const auto& r=s.ancestors[i];
        if (!r.id) continue;
        const auto parent=i<2?birthRecord(c):s.ancestors[(i-2)/2];
        if (r.id != (i%2?parent.parentB:parent.parentA) || !validBirth(r)) return false;
    }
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

bool SpecimenName::assign(std::string_view name) {
    if (name.size() > kMaxBytes) return false;
    std::size_t count = 0;
    for (std::size_t i = 0; i < name.size();) {
        const auto a = static_cast<unsigned char>(name[i++]);
        if (a >= 0x20 && a <= 0x7e) { /* ASCII */ }
        else {
            if (a < 0xc2 || a > 0xc5 || i >= name.size()) return false;
            const auto b = static_cast<unsigned char>(name[i++]);
            if (b < 0x80 || b > 0xbf) return false;
            const unsigned cp = ((a & 0x1f) << 6) | (b & 0x3f);
            if (cp < 0xa0 || cp > 0x17f || cp == 0xad) return false;
        }
        if (++count > kMaxCharacters) return false;
    }
    std::copy(name.begin(), name.end(), m_data.begin());
    m_size = name.size(); m_data[m_size] = 0;
    return true;
}
bool SpecimenName::append(std::string_view text) {
    if (m_size + text.size() > kMaxBytes) return false;
    std::array<char, kMaxBytes> next{};
    std::copy_n(m_data.begin(), m_size, next.begin());
    std::copy(text.begin(), text.end(), next.begin() + m_size);
    return assign({next.data(), m_size + text.size()});
}
void SpecimenName::popBack() {
    if (!m_size) return;
    do { --m_size; } while (m_size && (static_cast<unsigned char>(m_data[m_size]) & 0xc0) == 0x80);
    m_data[m_size] = 0;
}

std::optional<std::size_t> Terrarium::find(std::uint64_t seed, const Critter& critter) const {
    for (std::size_t i = 0; i < m_count; ++i) {
        const auto& s = m_specimens[i];
        if (s.seed == seed && s.critter.id == critter.id && s.critter.genes == critter.genes) return i;
    }
    return {};
}

bool Terrarium::rename(std::size_t index, std::string_view name) {
    if (index >= m_count) return false;
    while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
    while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
    return m_specimens[index].name.assign(name);
}

Terrarium::AddResult Terrarium::collect(const Specimen& specimen) {
    if (!valid(specimen)) return {AddStatus::Invalid};
    // A replay of the same seed/id/genome is the same specimen. Divergent
    // genomes from an intervened replay can be collected independently.
    if (const auto index = find(specimen.seed, specimen.critter)) return {AddStatus::Duplicate, *index};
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
    snapshot.inheritanceKnown = specimen.critter.inheritanceKnown;
    snapshot.fromB = specimen.critter.fromB;
    snapshot.mutations = specimen.critter.mutations;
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
    out << "LIGHTS " << m_lighting.count << ' ' << m_lighting.nextColor << ' ' << m_lighting.flares;
    for(auto color:m_lighting.colors) out << ' ' << color;
    out << '\n';
    for (std::size_t i = 0; i < m_count; ++i) {
        const auto& s = m_specimens[i];
        const auto& c = s.critter;
        out << s.collectionId << ' ' << s.seed << ' ' << c.id << ' ' << c.generation << ' ' << c.children << ' '
            << c.parentA << ' ' << c.parentB << ' ' << c.assisted << ' ' << c.age << ' '
            << s.collectedAt << ' ' << s.wet;
        for (float g : c.genes) out << ' ' << g;
        out << ' ';
        if (s.name.empty()) out << '-';
        else {
            constexpr char hex[] = "0123456789abcdef";
            for (unsigned char ch : s.name.view()) out << hex[ch >> 4] << hex[ch & 15];
        }
        out << ' ' << c.inheritanceKnown << ' ' << c.fromB << ' ' << c.mutations;
        for (const auto& a:s.ancestors) {
            out << ' ' << a.id;
            if (!a.id) continue;
            out << ' ' << a.parentA << ' ' << a.parentB << ' ' << a.generation << ' ' << a.assisted
                << ' ' << a.inheritanceKnown << ' ' << a.fromB << ' ' << a.mutations;
            for (float g:a.genes) out << ' ' << g;
        }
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
    if (version >= 2 && (!readUnsigned(in, nextId) || nextId == 0)) return {Status::Invalid, version};
    Terrarium loaded;
    // V5 adds a bounded, validated cosmetic configuration before the specimens.
    // V1–V4 receive the original default two lamps and enabled flares.
    if(version>=5) {
        std::string tag;
        int flares=0;
        auto& lights=loaded.m_lighting;
        if(!(in>>tag)||tag!="LIGHTS"||!readUnsigned(in,lights.count)||
            !readUnsigned(in,lights.nextColor)||!(in>>flares)||(flares!=0&&flares!=1))
            return {Status::Invalid,version};
        lights.flares=flares!=0;
        for(auto& color:lights.colors) if(!readUnsigned(in,color)) return {Status::Invalid,version};
        if(!lights.valid()) return {Status::Invalid,version};
    }
    for (std::size_t i = 0; i < count; ++i) {
        Specimen s;
        auto& c = s.critter;
        std::uint64_t collectionId = 0;
        if (version >= 2 && (!readUnsigned(in, collectionId) || collectionId == 0 || collectionId >= nextId))
            return {Status::Invalid, version};
        int assisted = 0, wet = 0;
        if (!readUnsigned(in, s.seed) || !readUnsigned(in, c.id) || !(in >> c.generation >> c.children) ||
            !readUnsigned(in, c.parentA) || !readUnsigned(in, c.parentB) ||
            !(in >> assisted >> c.age >> s.collectedAt >> wet) || assisted < 0 || assisted > 1 || wet < 0 || wet > 1)
            return {Status::Invalid, version};
        c.assisted = assisted != 0;
        s.wet = wet != 0;
        for (float& g : c.genes) if (!(in >> g)) return {Status::Invalid, version};
        if (version >= 3) {
            std::string encoded;
            if (!(in >> encoded)) return {Status::Invalid, version};
            if (encoded != "-") {
                if (encoded.empty() || encoded.size() > 2*SpecimenName::kMaxBytes || encoded.size()%2) return {Status::Invalid, version};
                std::array<char, SpecimenName::kMaxBytes> decoded{};
                const auto digit = [](char ch) -> int {
                    if (ch >= '0' && ch <= '9') return ch-'0';
                    if (ch >= 'a' && ch <= 'f') return ch-'a'+10;
                    return -1;
                };
                for (std::size_t j = 0; j < encoded.size()/2; ++j) {
                    const int a = digit(encoded[j*2]), b = digit(encoded[j*2+1]);
                    if (a < 0 || b < 0) return {Status::Invalid, version};
                    decoded[j] = static_cast<char>(a*16+b);
                }
                if (!s.name.assign({decoded.data(), encoded.size()/2})) return {Status::Invalid, version};
            }
        }
        // V4 adds exact per-gene inheritance and up to six ancestor records.
        // Old snapshots retain parent IDs but have no recorded gene attribution.
        if (version >= 4) {
            if (!readInheritance(in,c.inheritanceKnown,c.fromB,c.mutations)) return {Status::Invalid,version};
            for (auto& a:s.ancestors) {
                if (!readUnsigned(in,a.id)) return {Status::Invalid,version};
                if (!a.id) continue;
                int assisted = 0;
                if (!readUnsigned(in,a.parentA) || !readUnsigned(in,a.parentB) ||
                    !(in >> a.generation >> assisted) || (assisted!=0 && assisted!=1) ||
                    !readInheritance(in,a.inheritanceKnown,a.fromB,a.mutations)) return {Status::Invalid,version};
                a.assisted=assisted!=0;
                for (auto& g:a.genes) if (!(in >> g)) return {Status::Invalid,version};
            }
        }
        if (version >= 2) {
            for (std::size_t j = 0; j < loaded.size(); ++j)
                if (loaded.at(j).collectionId == collectionId) return {Status::Invalid, version};
        }
        const auto result = loaded.collect(s);
        if (result.status != AddStatus::Added) return {Status::Invalid, version};
        if (version >= 2) loaded.m_specimens[result.index].collectionId = collectionId;
    }
    in >> std::ws;
    if (!in.eof()) return {Status::Invalid, version};
    if (version >= 2) loaded.m_nextId = nextId;
    *this = loaded;
    return {Status::Loaded, version};
}

} // namespace ottiaiset
