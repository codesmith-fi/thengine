#include "thengine/vfs/VirtualFileSystem.h"
#include "vfs/PakArchive.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <shared_mutex>

namespace thengine::vfs {

namespace {

std::filesystem::path toFsPath(const std::string& utf8Path) {
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(utf8Path.data()), utf8Path.size()));
}

std::string toUtf8String(const std::filesystem::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

void setErr(std::string* out, const std::string& msg) {
    if (out) {
        *out = msg;
    }
}

/** Direct O(1) random-access stream over a byte range [baseOffset, baseOffset + sliceSize) of a host file. */
class FileSliceStream final : public VirtualFileStream {
public:
    FileSliceStream(std::string hostPath,
                    uint64_t baseOffset,
                    uint64_t sliceSize,
                    std::atomic<uint64_t>* diskBytesCounter,
                    std::atomic<uint64_t>* readOpsCounter)
        : m_hostPath(std::move(hostPath))
        , m_baseOffset(baseOffset)
        , m_size(sliceSize)
        , m_diskBytesCounter(diskBytesCounter)
        , m_readOpsCounter(readOpsCounter) {
        m_file.open(toFsPath(m_hostPath), std::ios::binary);
        if (m_file.is_open()) {
            m_file.seekg(static_cast<std::streamoff>(m_baseOffset), std::ios::beg);
            m_valid = static_cast<bool>(m_file);
        }
    }

    bool isValid() const noexcept override { return m_valid; }
    uint64_t size() const noexcept override { return m_size; }
    int64_t tell() const noexcept override { return static_cast<int64_t>(m_pos); }

    bool seek(int64_t offset, SeekOrigin origin) override {
        if (!m_valid) {
            return false;
        }
        int64_t target = 0;
        switch (origin) {
            case SeekOrigin::Begin:
                target = offset;
                break;
            case SeekOrigin::Current:
                target = static_cast<int64_t>(m_pos) + offset;
                break;
            case SeekOrigin::End:
                target = static_cast<int64_t>(m_size) + offset;
                break;
        }
        if (target < 0 || static_cast<uint64_t>(target) > m_size) {
            return false;
        }
        m_file.clear();
        m_file.seekg(static_cast<std::streamoff>(m_baseOffset + static_cast<uint64_t>(target)),
                     std::ios::beg);
        if (!m_file) {
            return false;
        }
        m_pos = static_cast<uint64_t>(target);
        return true;
    }

    std::size_t read(void* dst, std::size_t bytes) override {
        if (!m_valid || !dst || bytes == 0 || m_pos >= m_size) {
            return 0;
        }
        const uint64_t remaining = m_size - m_pos;
        const std::size_t toRead =
            static_cast<std::size_t>(std::min<uint64_t>(remaining, bytes));
        m_file.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(toRead));
        const auto got = static_cast<std::size_t>(m_file.gcount());
        m_pos += got;
        if (got > 0) {
            if (m_diskBytesCounter) {
                m_diskBytesCounter->fetch_add(got, std::memory_order_relaxed);
            }
            if (m_readOpsCounter) {
                m_readOpsCounter->fetch_add(1, std::memory_order_relaxed);
            }
        }
        return got;
    }

    std::optional<PhysicalFileSlice> getPhysicalSlice() const override {
        if (!m_valid) {
            return std::nullopt;
        }
        return PhysicalFileSlice{m_hostPath, m_baseOffset, m_size};
    }

private:
    std::string m_hostPath;
    uint64_t m_baseOffset = 0;
    uint64_t m_size = 0;
    uint64_t m_pos = 0;
    bool m_valid = false;
    std::ifstream m_file;
    std::atomic<uint64_t>* m_diskBytesCounter = nullptr;
    std::atomic<uint64_t>* m_readOpsCounter = nullptr;
};

/** Memory-backed stream (used when streaming a Zstd-compressed PAK entry). */
class MemoryStream final : public VirtualFileStream {
public:
    explicit MemoryStream(std::vector<uint8_t> data) : m_data(std::move(data)) {}

    bool isValid() const noexcept override { return true; }
    uint64_t size() const noexcept override { return m_data.size(); }
    int64_t tell() const noexcept override { return static_cast<int64_t>(m_pos); }

    bool seek(int64_t offset, SeekOrigin origin) override {
        int64_t target = 0;
        switch (origin) {
            case SeekOrigin::Begin:
                target = offset;
                break;
            case SeekOrigin::Current:
                target = static_cast<int64_t>(m_pos) + offset;
                break;
            case SeekOrigin::End:
                target = static_cast<int64_t>(m_data.size()) + offset;
                break;
        }
        if (target < 0 || static_cast<uint64_t>(target) > m_data.size()) {
            return false;
        }
        m_pos = static_cast<std::size_t>(target);
        return true;
    }

    std::size_t read(void* dst, std::size_t bytes) override {
        if (!dst || bytes == 0 || m_pos >= m_data.size()) {
            return 0;
        }
        const std::size_t toRead = std::min(bytes, m_data.size() - m_pos);
        std::memcpy(dst, m_data.data() + m_pos, toRead);
        m_pos += toRead;
        return toRead;
    }

private:
    std::vector<uint8_t> m_data;
    std::size_t m_pos = 0;
};

/** Verify that candidatePath is strictly inside canonicalRoot (prevents symlink/traversal escapes). */
bool isPathConfinedToRoot(const std::filesystem::path& candidatePath,
                          const std::filesystem::path& canonicalRoot) {
    std::error_code ec;
    const auto canonicalCandidate = std::filesystem::weakly_canonical(candidatePath, ec);
    if (ec) {
        return false;
    }
    auto rootIt = canonicalRoot.begin();
    auto candIt = canonicalCandidate.begin();
    for (; rootIt != canonicalRoot.end(); ++rootIt, ++candIt) {
        if (candIt == canonicalCandidate.end() || *candIt != *rootIt) {
            return false;
        }
    }
    return true;
}

bool matchDirectoryPrefix(std::string_view entryPath,
                          std::string_view dirPrefix,
                          bool recursive) {
    std::string_view rel = entryPath;
    if (!dirPrefix.empty()) {
        if (entryPath.size() <= dirPrefix.size() + 1) {
            return false;
        }
        if (entryPath.compare(0, dirPrefix.size(), dirPrefix) != 0 ||
            entryPath[dirPrefix.size()] != '/') {
            return false;
        }
        rel = entryPath.substr(dirPrefix.size() + 1);
    }
    if (!recursive && rel.find('/') != std::string_view::npos) {
        return false;
    }
    return true;
}

} // namespace

struct VirtualFileSystem::Impl {
    struct PakMount {
        uint32_t id = 0;
        int priority = 0;
        uint64_t order = 0;
        std::shared_ptr<detail::PakArchive> archive;
    };

    struct DirMount {
        uint32_t id = 0;
        int priority = 0;
        uint64_t order = 0;
        std::string virtualPrefix; // normalized, empty or "assets"
        std::filesystem::path canonicalRoot;
    };

    mutable std::shared_mutex mutex;
    MountMode mode = MountMode::LooseFirst;
    uint32_t nextMountId = 1;
    uint64_t nextOrder = 1;
    std::vector<PakMount> pakMounts;
    std::vector<DirMount> dirMounts;

    mutable std::atomic<uint64_t> diskBytesRead{0};
    mutable std::atomic<uint64_t> readOperations{0};

    void sortMountsLocked() {
        auto cmp = [](const auto& a, const auto& b) {
            if (a.priority != b.priority) {
                return a.priority > b.priority;
            }
            return a.order > b.order; // later mount wins on tie
        };
        std::sort(pakMounts.begin(), pakMounts.end(), cmp);
        std::sort(dirMounts.begin(), dirMounts.end(), cmp);
    }

    std::optional<std::filesystem::path> resolveInDirMountsLocked(
        const std::string& normalizedPath) const {
        for (const auto& dm : dirMounts) {
            std::string_view rel = normalizedPath;
            if (!dm.virtualPrefix.empty()) {
                if (normalizedPath.size() <= dm.virtualPrefix.size() + 1) {
                    continue;
                }
                if (normalizedPath.compare(0, dm.virtualPrefix.size(), dm.virtualPrefix) != 0 ||
                    normalizedPath[dm.virtualPrefix.size()] != '/') {
                    continue;
                }
                rel = std::string_view(normalizedPath).substr(dm.virtualPrefix.size() + 1);
            }

            const std::filesystem::path candidate = dm.canonicalRoot / toFsPath(std::string(rel));
            std::error_code ec;
            if (!std::filesystem::is_regular_file(candidate, ec) || ec) {
                continue;
            }
            if (!isPathConfinedToRoot(candidate, dm.canonicalRoot)) {
                continue;
            }
            return candidate;
        }
        return std::nullopt;
    }

    struct PakHit {
        std::shared_ptr<detail::PakArchive> archive;
        PakEntryInfo entry;
    };

    std::optional<PakHit> resolveInPakMountsLocked(const std::string& normalizedPath) const {
        for (const auto& pm : pakMounts) {
            if (const PakEntryInfo* e = pm.archive->findEntry(normalizedPath)) {
                return PakHit{pm.archive, *e};
            }
        }
        return std::nullopt;
    }
};

VirtualFileSystem::VirtualFileSystem() : m_impl(std::make_unique<Impl>()) {}
VirtualFileSystem::~VirtualFileSystem() = default;

VirtualFileSystem& VirtualFileSystem::global() {
    static VirtualFileSystem instance;
    return instance;
}

void VirtualFileSystem::setMode(MountMode mode) noexcept {
    std::unique_lock lock(m_impl->mutex);
    m_impl->mode = mode;
}

MountMode VirtualFileSystem::getMode() const noexcept {
    std::shared_lock lock(m_impl->mutex);
    return m_impl->mode;
}

MountResult VirtualFileSystem::mountPak(const std::string& pakPath, int priority) {
    MountResult res{};
    auto archive = std::make_shared<detail::PakArchive>();
    uint64_t bytesRead = 0;
    if (!archive->open(pakPath, &bytesRead, &res.error)) {
        return res;
    }
    if (bytesRead > 0) {
        m_impl->diskBytesRead.fetch_add(bytesRead, std::memory_order_relaxed);
        m_impl->readOperations.fetch_add(1, std::memory_order_relaxed);
    }

    std::unique_lock lock(m_impl->mutex);
    const uint32_t id = m_impl->nextMountId++;
    const uint64_t order = m_impl->nextOrder++;
    res.entryCount = archive->entries().size();
    m_impl->pakMounts.push_back(Impl::PakMount{id, priority, order, std::move(archive)});
    m_impl->sortMountsLocked();

    res.ok = true;
    res.mountId = id;
    return res;
}

MountResult VirtualFileSystem::mountDirectory(const std::string& virtualPrefix,
                                              const std::string& hostDir,
                                              int priority) {
    MountResult res{};
    auto normPrefix = normalizeVirtualDirectory(virtualPrefix);
    if (!normPrefix) {
        res.error = "Invalid virtual directory prefix: '" + virtualPrefix + "'";
        return res;
    }

    std::error_code ec;
    const auto fsDir = toFsPath(hostDir);
    if (!std::filesystem::is_directory(fsDir, ec) || ec) {
        res.error = "Host directory does not exist: " + hostDir;
        return res;
    }
    const auto canonicalRoot = std::filesystem::weakly_canonical(fsDir, ec);
    if (ec) {
        res.error = "Failed to canonicalize host directory: " + hostDir;
        return res;
    }

    std::unique_lock lock(m_impl->mutex);
    const uint32_t id = m_impl->nextMountId++;
    const uint64_t order = m_impl->nextOrder++;
    m_impl->dirMounts.push_back(Impl::DirMount{id, priority, order, *normPrefix, canonicalRoot});
    m_impl->sortMountsLocked();

    res.ok = true;
    res.mountId = id;
    return res;
}

std::size_t VirtualFileSystem::mountPaksInDirectory(const std::string& dirPath,
                                                    int basePriority,
                                                    std::vector<std::string>* errorsOut) {
    std::error_code ec;
    const auto fsDir = toFsPath(dirPath);
    if (!std::filesystem::is_directory(fsDir, ec) || ec) {
        return 0;
    }

    std::vector<std::string> pakFiles;
    for (const auto& entry : std::filesystem::directory_iterator(fsDir, ec)) {
        if (ec) {
            break;
        }
        if (!entry.is_regular_file(ec) || ec) {
            continue;
        }
        const auto ext = entry.path().extension().string();
        if (ext == ".pak" || ext == ".PAK") {
            pakFiles.push_back(toUtf8String(entry.path()));
        }
    }

    std::sort(pakFiles.begin(), pakFiles.end());

    std::size_t mountedCount = 0;
    for (const auto& pak : pakFiles) {
        MountResult r = mountPak(pak, basePriority);
        if (r.ok) {
            ++mountedCount;
        } else if (errorsOut) {
            errorsOut->push_back(r.error);
        }
    }
    return mountedCount;
}

bool VirtualFileSystem::mountRequiredPaks(const std::string& dirPath,
                                          const std::vector<std::string>& packNames,
                                          int basePriority,
                                          std::vector<std::string>* errorsOut) {
    bool allOk = true;
    const auto fsDir = toFsPath(dirPath);
    for (const auto& name : packNames) {
        const std::string fullPath = toUtf8String(fsDir / toFsPath(name));
        MountResult r = mountPak(fullPath, basePriority);
        if (!r.ok) {
            allOk = false;
            if (errorsOut) {
                errorsOut->push_back(r.error);
            }
        }
    }
    return allOk;
}

bool VirtualFileSystem::unmount(uint32_t mountId) {
    std::unique_lock lock(m_impl->mutex);
    auto removeById = [mountId](auto& vec) -> bool {
        auto it = std::find_if(vec.begin(), vec.end(),
                               [mountId](const auto& m) { return m.id == mountId; });
        if (it != vec.end()) {
            vec.erase(it);
            return true;
        }
        return false;
    };
    return removeById(m_impl->pakMounts) || removeById(m_impl->dirMounts);
}

void VirtualFileSystem::unmountAll() {
    std::unique_lock lock(m_impl->mutex);
    m_impl->pakMounts.clear();
    m_impl->dirMounts.clear();
}

bool VirtualFileSystem::hasMountedPaks() const {
    std::shared_lock lock(m_impl->mutex);
    return !m_impl->pakMounts.empty();
}

bool VirtualFileSystem::hasMountedDirectories() const {
    std::shared_lock lock(m_impl->mutex);
    return !m_impl->dirMounts.empty();
}

bool VirtualFileSystem::exists(std::string_view virtualPath) const {
    auto normalized = normalizeVirtualPath(virtualPath);
    if (!normalized) {
        return false;
    }

    std::shared_lock lock(m_impl->mutex);
    const MountMode mode = m_impl->mode;

    if (mode == MountMode::LooseOnly || mode == MountMode::LooseFirst) {
        if (m_impl->resolveInDirMountsLocked(*normalized).has_value()) {
            return true;
        }
    }
    if (mode == MountMode::PakOnly || mode == MountMode::LooseFirst) {
        if (m_impl->resolveInPakMountsLocked(*normalized).has_value()) {
            return true;
        }
    }
    return false;
}

bool VirtualFileSystem::readBytes(std::string_view virtualPath,
                                  std::vector<uint8_t>& out,
                                  std::string* errorOut) const {
    out.clear();
    auto normalized = normalizeVirtualPath(virtualPath);
    if (!normalized) {
        setErr(errorOut, "Invalid or unsafe virtual path: '" + std::string(virtualPath) + "'");
        return false;
    }

    std::optional<std::filesystem::path> loosePath;
    std::optional<Impl::PakHit> pakHit;

    {
        std::shared_lock lock(m_impl->mutex);
        const MountMode mode = m_impl->mode;

        if (mode == MountMode::LooseOnly || mode == MountMode::LooseFirst) {
            loosePath = m_impl->resolveInDirMountsLocked(*normalized);
        }
        if (!loosePath && (mode == MountMode::PakOnly || mode == MountMode::LooseFirst)) {
            pakHit = m_impl->resolveInPakMountsLocked(*normalized);
        }
    }

    if (loosePath) {
        std::ifstream file(*loosePath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            setErr(errorOut, "Failed to open loose asset: " + toUtf8String(*loosePath));
            return false;
        }
        const std::streampos endPos = file.tellg();
        if (endPos < 0) {
            setErr(errorOut, "Failed to size loose asset: " + toUtf8String(*loosePath));
            return false;
        }
        const auto sz = static_cast<std::size_t>(endPos);
        file.seekg(0, std::ios::beg);
        out.resize(sz);
        if (sz > 0 && !file.read(reinterpret_cast<char*>(out.data()),
                                 static_cast<std::streamsize>(sz))) {
            out.clear();
            setErr(errorOut, "Failed to read loose asset: " + toUtf8String(*loosePath));
            return false;
        }
        m_impl->diskBytesRead.fetch_add(sz, std::memory_order_relaxed);
        m_impl->readOperations.fetch_add(1, std::memory_order_relaxed);
        return true;
    }

    if (pakHit) {
        uint64_t bytesRead = 0;
        const bool ok = pakHit->archive->readEntry(pakHit->entry, out, &bytesRead, errorOut);
        if (bytesRead > 0) {
            m_impl->diskBytesRead.fetch_add(bytesRead, std::memory_order_relaxed);
            m_impl->readOperations.fetch_add(1, std::memory_order_relaxed);
        }
        return ok;
    }

    setErr(errorOut, "Asset not found in VFS: '" + *normalized + "'");
    return false;
}

bool VirtualFileSystem::readText(std::string_view virtualPath,
                                 std::string& out,
                                 std::string* errorOut) const {
    out.clear();
    std::vector<uint8_t> bytes;
    if (!readBytes(virtualPath, bytes, errorOut)) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

std::unique_ptr<VirtualFileStream> VirtualFileSystem::openStream(
    std::string_view virtualPath,
    std::string* errorOut) const {
    auto normalized = normalizeVirtualPath(virtualPath);
    if (!normalized) {
        setErr(errorOut, "Invalid or unsafe virtual path: '" + std::string(virtualPath) + "'");
        return nullptr;
    }

    std::optional<std::filesystem::path> loosePath;
    std::optional<Impl::PakHit> pakHit;

    {
        std::shared_lock lock(m_impl->mutex);
        const MountMode mode = m_impl->mode;

        if (mode == MountMode::LooseOnly || mode == MountMode::LooseFirst) {
            loosePath = m_impl->resolveInDirMountsLocked(*normalized);
        }
        if (!loosePath && (mode == MountMode::PakOnly || mode == MountMode::LooseFirst)) {
            pakHit = m_impl->resolveInPakMountsLocked(*normalized);
        }
    }

    if (loosePath) {
        std::error_code ec;
        const uint64_t sz = std::filesystem::file_size(*loosePath, ec);
        if (ec) {
            setErr(errorOut, "Failed to stat loose asset: " + toUtf8String(*loosePath));
            return nullptr;
        }
        auto stream = std::make_unique<FileSliceStream>(
            toUtf8String(*loosePath), 0, sz, &m_impl->diskBytesRead, &m_impl->readOperations);
        if (!stream->isValid()) {
            setErr(errorOut, "Failed to open loose stream: " + toUtf8String(*loosePath));
            return nullptr;
        }
        return stream;
    }

    if (pakHit) {
        if (pakHit->entry.compression == CompressionMethod::None) {
            auto stream = std::make_unique<FileSliceStream>(
                pakHit->archive->path(),
                pakHit->entry.dataOffset,
                pakHit->entry.uncompressedSize,
                &m_impl->diskBytesRead,
                &m_impl->readOperations);
            if (!stream->isValid()) {
                setErr(errorOut, "Failed to open PAK slice stream for: " + *normalized);
                return nullptr;
            }
            return stream;
        }

        // Compressed entry fallback: decompress once into memory stream.
        std::vector<uint8_t> data;
        uint64_t bytesRead = 0;
        if (!pakHit->archive->readEntry(pakHit->entry, data, &bytesRead, errorOut)) {
            return nullptr;
        }
        if (bytesRead > 0) {
            m_impl->diskBytesRead.fetch_add(bytesRead, std::memory_order_relaxed);
            m_impl->readOperations.fetch_add(1, std::memory_order_relaxed);
        }
        return std::make_unique<MemoryStream>(std::move(data));
    }

    setErr(errorOut, "Asset not found in VFS: '" + *normalized + "'");
    return nullptr;
}

std::vector<std::string> VirtualFileSystem::listFiles(std::string_view virtualDir,
                                                      bool recursive) const {
    auto normDir = normalizeVirtualDirectory(virtualDir);
    if (!normDir) {
        return {};
    }

    std::set<std::string> results;

    std::shared_lock lock(m_impl->mutex);
    const MountMode mode = m_impl->mode;

    if (mode == MountMode::LooseOnly || mode == MountMode::LooseFirst) {
        for (const auto& dm : m_impl->dirMounts) {
            std::error_code ec;
            auto addDirEntries = [&](const std::filesystem::path& scanRoot) {
                if (!std::filesystem::is_directory(scanRoot, ec) || ec) {
                    return;
                }
                auto processEntry = [&](const std::filesystem::directory_entry& de) {
                    if (!de.is_regular_file(ec) || ec) {
                        return;
                    }
                    if (!isPathConfinedToRoot(de.path(), dm.canonicalRoot)) {
                        return;
                    }
                    const auto relFs = std::filesystem::relative(de.path(), dm.canonicalRoot, ec);
                    if (ec) {
                        return;
                    }
                    std::string vpath = toUtf8String(relFs);
                    if (!dm.virtualPrefix.empty()) {
                        vpath = dm.virtualPrefix + "/" + vpath;
                    }
                    auto norm = normalizeVirtualPath(vpath);
                    if (norm && matchDirectoryPrefix(*norm, *normDir, recursive)) {
                        results.insert(*norm);
                    }
                };

                if (recursive) {
                    for (const auto& de :
                         std::filesystem::recursive_directory_iterator(scanRoot, ec)) {
                        if (ec) break;
                        processEntry(de);
                    }
                } else {
                    for (const auto& de : std::filesystem::directory_iterator(scanRoot, ec)) {
                        if (ec) break;
                        processEntry(de);
                    }
                }
            };

            if (normDir->empty()) {
                if (dm.virtualPrefix.empty()) {
                    addDirEntries(dm.canonicalRoot);
                } else if (recursive) {
                    addDirEntries(dm.canonicalRoot);
                }
            } else if (dm.virtualPrefix.empty()) {
                addDirEntries(dm.canonicalRoot / toFsPath(*normDir));
            } else if (*normDir == dm.virtualPrefix) {
                addDirEntries(dm.canonicalRoot);
            } else if (normDir->size() > dm.virtualPrefix.size() + 1 &&
                       normDir->compare(0, dm.virtualPrefix.size(), dm.virtualPrefix) == 0 &&
                       (*normDir)[dm.virtualPrefix.size()] == '/') {
                const std::string sub = normDir->substr(dm.virtualPrefix.size() + 1);
                addDirEntries(dm.canonicalRoot / toFsPath(sub));
            } else if (recursive && dm.virtualPrefix.size() > normDir->size() + 1 &&
                       dm.virtualPrefix.compare(0, normDir->size(), *normDir) == 0 &&
                       dm.virtualPrefix[normDir->size()] == '/') {
                addDirEntries(dm.canonicalRoot);
            }
        }
    }

    if (mode == MountMode::PakOnly || mode == MountMode::LooseFirst) {
        for (const auto& pm : m_impl->pakMounts) {
            for (const auto& entry : pm.archive->entries()) {
                if (matchDirectoryPrefix(entry.path, *normDir, recursive)) {
                    results.insert(entry.path);
                }
            }
        }
    }

    return std::vector<std::string>(results.begin(), results.end());
}

bool VirtualFileSystem::verifyPakFile(const std::string& pakPath, std::string* errorOut) {
    detail::PakArchive archive;
    if (!archive.open(pakPath, nullptr, errorOut)) {
        return false;
    }
    std::vector<uint8_t> buf;
    for (const auto& entry : archive.entries()) {
        if (!archive.readEntry(entry, buf, nullptr, errorOut)) {
            return false;
        }
    }
    return true;
}

bool VirtualFileSystem::listPakEntries(const std::string& pakPath,
                                       std::vector<PakEntryInfo>& entriesOut,
                                       std::string* errorOut) {
    entriesOut.clear();
    detail::PakArchive archive;
    if (!archive.open(pakPath, nullptr, errorOut)) {
        return false;
    }
    entriesOut = archive.entries();
    return true;
}

ReadStats VirtualFileSystem::getReadStats() const noexcept {
    return ReadStats{
        m_impl->diskBytesRead.load(std::memory_order_relaxed),
        m_impl->readOperations.load(std::memory_order_relaxed),
    };
}

void VirtualFileSystem::resetReadStats() noexcept {
    m_impl->diskBytesRead.store(0, std::memory_order_relaxed);
    m_impl->readOperations.store(0, std::memory_order_relaxed);
}

} // namespace thengine::vfs
