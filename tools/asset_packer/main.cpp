#include "thengine/vfs/PakFormat.h"
#include "thengine/vfs/PakWriter.h"
#include "thengine/vfs/VirtualFileSystem.h"
#include "thengine/nlohmann/json.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using namespace thengine::vfs;

namespace {

fs::path utf8ToPath(const std::string& s) {
    return fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

std::string pathToUtf8(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

/** Glob matcher supporting '*', '?', and '**' across '/'-separated virtual paths. */
bool matchGlobImpl(std::string_view pat, std::string_view str) {
    while (!pat.empty()) {
        if (pat.size() >= 2 && pat[0] == '*' && pat[1] == '*') {
            // Collapse consecutive '*'
            std::size_t skip = 2;
            while (skip < pat.size() && pat[skip] == '*') {
                ++skip;
            }
            // Handle "**/" matching zero or more directories.
            if (skip < pat.size() && pat[skip] == '/') {
                std::string_view rest = pat.substr(skip + 1);
                // Zero directory segments:
                if (matchGlobImpl(rest, str)) {
                    return true;
                }
                // One or more segments: advance to each '/' in str.
                for (std::size_t i = 0; i < str.size(); ++i) {
                    if (str[i] == '/' && matchGlobImpl(rest, str.substr(i + 1))) {
                        return true;
                    }
                }
                return false;
            }
            // Trailing "**" matches everything.
            std::string_view rest = pat.substr(skip);
            if (rest.empty()) {
                return true;
            }
            for (std::size_t i = 0; i <= str.size(); ++i) {
                if (matchGlobImpl(rest, str.substr(i))) {
                    return true;
                }
            }
            return false;
        }

        if (pat[0] == '*') {
            std::string_view rest = pat.substr(1);
            for (std::size_t i = 0; i <= str.size(); ++i) {
                if (matchGlobImpl(rest, str.substr(i))) {
                    return true;
                }
                if (i < str.size() && str[i] == '/') {
                    break; // single '*' does not cross '/'
                }
            }
            return false;
        }

        if (str.empty()) {
            return false;
        }

        if (pat[0] == '?') {
            if (str[0] == '/') {
                return false;
            }
            pat.remove_prefix(1);
            str.remove_prefix(1);
            continue;
        }

        if (pat[0] != str[0]) {
            return false;
        }
        pat.remove_prefix(1);
        str.remove_prefix(1);
    }
    return str.empty();
}

bool matchesAny(const std::vector<std::string>& patterns, std::string_view path) {
    for (const auto& p : patterns) {
        if (matchGlobImpl(p, path)) {
            return true;
        }
    }
    return false;
}

bool parseCompressionPolicy(const std::string& s, CompressionPolicy& out) {
    if (s == "auto") {
        out = CompressionPolicy::Auto;
        return true;
    }
    if (s == "none" || s == "store" || s == "stored") {
        out = CompressionPolicy::None;
        return true;
    }
    if (s == "zstd") {
        out = CompressionPolicy::Zstd;
        return true;
    }
    return false;
}

void printUsage(const char* argv0) {
    std::cout
        << "thengine AssetPacker (THPK v" << kPakFormatVersion
        << ", zstd=" << (isZstdSupported() ? "enabled" : "disabled") << ")\n\n"
        << "Usage:\n"
        << "  " << argv0 << " --manifest <manifest.json> --output-dir <dir> "
           "[--profile <name>] [--licenses-dir <dir>] [--base-dir <dir>] "
           "[--thengine-dir <dir>]\n"
        << "  " << argv0 << " --input <dir> --output <file.pak> "
           "[--prefix <vdir>] [--compress auto|zstd|none] [--level <1-19>]\n"
        << "  " << argv0 << " --list <file.pak>\n"
        << "  " << argv0 << " --verify <file.pak>\n";
}

int runList(const std::string& pakPath) {
    std::vector<PakEntryInfo> entries;
    std::string err;
    if (!VirtualFileSystem::listPakEntries(pakPath, entries, &err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    uint64_t totalRaw = 0;
    uint64_t totalStored = 0;
    for (const auto& e : entries) {
        totalRaw += e.uncompressedSize;
        totalStored += e.storedSize;
        const char* comp = (e.compression == CompressionMethod::Zstd) ? "zstd" : "none";
        std::cout << std::setw(10) << e.uncompressedSize << " -> "
                  << std::setw(10) << e.storedSize << "  [" << comp << "]  "
                  << "crc=" << std::hex << std::setw(8) << std::setfill('0') << e.crc32
                  << std::dec << std::setfill(' ') << "  " << e.path << "\n";
    }
    std::cout << "Total: " << entries.size() << " entries, "
              << totalRaw << " raw bytes -> " << totalStored << " stored bytes\n";
    return 0;
}

int runVerify(const std::string& pakPath) {
    std::string err;
    if (!VirtualFileSystem::verifyPakFile(pakPath, &err)) {
        std::cerr << "VERIFY FAILED: " << err << "\n";
        return 1;
    }
    std::cout << "VERIFY OK: " << pakPath << "\n";
    return 0;
}

int runDirectoryPack(const std::string& inputDir,
                     const std::string& outputPak,
                     const std::string& prefix,
                     CompressionPolicy policy,
                     int zstdLevel) {
    const fs::path root = utf8ToPath(inputDir);
    std::error_code ec;
    if (!fs::is_directory(root, ec) || ec) {
        std::cerr << "Error: input directory does not exist: " << inputDir << "\n";
        return 1;
    }

    auto normPrefix = normalizeVirtualDirectory(prefix);
    if (!normPrefix) {
        std::cerr << "Error: invalid virtual prefix: " << prefix << "\n";
        return 1;
    }

    std::vector<fs::path> files;
    for (const auto& entry : fs::recursive_directory_iterator(root, ec)) {
        if (ec) {
            std::cerr << "Error scanning directory: " << ec.message() << "\n";
            return 1;
        }
        if (entry.is_regular_file(ec) && !ec) {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    PakWriter writer;
    std::string err;
    for (const auto& f : files) {
        const auto rel = fs::relative(f, root, ec);
        if (ec) {
            std::cerr << "Error computing relative path: " << ec.message() << "\n";
            return 1;
        }
        std::string vpath = pathToUtf8(rel);
        if (!normPrefix->empty()) {
            vpath = *normPrefix + "/" + vpath;
        }
        if (!writer.addFile(vpath, pathToUtf8(f), policy, false, &err)) {
            std::cerr << "Error adding '" << vpath << "': " << err << "\n";
            return 1;
        }
    }

    PakWriteOptions opts{};
    opts.zstdLevel = zstdLevel;
    opts.defaultCompression = policy;

    PakWriteStats stats{};
    if (!writer.writeToFile(outputPak, opts, &stats, &err)) {
        std::cerr << "Error writing PAK: " << err << "\n";
        return 1;
    }

    std::cout << "Packed " << stats.entryCount << " files (" << stats.compressedEntries
              << " zstd) -> " << outputPak << " (" << stats.totalUncompressedBytes
              << " -> " << stats.archiveBytes << " bytes)\n";
    return 0;
}

/** A leading "@thengine" in a manifest path stands for the thengine source tree. */
bool resolveManifestPath(const std::string& raw, const fs::path& baseDir,
                         const std::string& thengineDir, fs::path& out) {
    constexpr std::string_view kToken = "@thengine";
    if (raw.rfind(kToken, 0) == 0 && (raw.size() == kToken.size() || raw[kToken.size()] == '/')) {
        if (thengineDir.empty()) {
            std::cerr << "Error: '" << raw << "' needs --thengine-dir\n";
            return false;
        }
        out = utf8ToPath(thengineDir + raw.substr(kToken.size()));
        return true;
    }
    out = utf8ToPath(raw);
    if (out.is_relative()) {
        out = baseDir / out;
    }
    return true;
}

int runManifestPack(const std::string& manifestPath,
                    const std::string& outputDir,
                    const std::string& profileName,
                    const std::string& licensesDir,
                    const std::string& baseDirOverride,
                    const std::string& thengineDir) {
    const fs::path manifestFs = utf8ToPath(manifestPath);
    std::ifstream in(manifestFs);
    if (!in.is_open()) {
        std::cerr << "Error: failed to open manifest: " << manifestPath << "\n";
        return 1;
    }

    json doc;
    try {
        in >> doc;
    } catch (const std::exception& e) {
        std::cerr << "Error parsing manifest JSON: " << e.what() << "\n";
        return 1;
    }
    if (!doc.is_object()) {
        std::cerr << "Error: manifest root must be a JSON object: " << manifestPath << "\n";
        return 1;
    }

    try {
    const fs::path baseDir = baseDirOverride.empty()
                                 ? (manifestFs.has_parent_path() ? manifestFs.parent_path()
                                                                 : fs::current_path())
                                 : utf8ToPath(baseDirOverride);

    CompressionPolicy defaultPolicy = CompressionPolicy::Auto;
    if (doc.contains("default_compression")) {
        if (!parseCompressionPolicy(doc["default_compression"].get<std::string>(), defaultPolicy)) {
            std::cerr << "Error: invalid default_compression in manifest\n";
            return 1;
        }
    }
    const int zstdLevel = doc.value("zstd_level", 6);
    if (zstdLevel < 1 || zstdLevel > 22) {
        std::cerr << "Error: manifest zstd_level must be between 1 and 22 (got "
                  << zstdLevel << ")\n";
        return 1;
    }

    std::vector<std::string> globalExclude;
    if (doc.contains("global_exclude")) {
        globalExclude = doc["global_exclude"].get<std::vector<std::string>>();
    }

    // Profile excludes
    std::vector<std::string> profileExclude;
    if (doc.contains("profiles")) {
        const auto& profiles = doc["profiles"];
        if (!profiles.contains(profileName)) {
            std::cerr << "Error: profile '" << profileName << "' not found in manifest\n";
            return 1;
        }
        const auto& prof = profiles[profileName];
        if (prof.contains("exclude")) {
            profileExclude = prof["exclude"].get<std::vector<std::string>>();
        }
    }

    // Collect all candidate files from sources (ordered; deterministic map by virtual path).
    struct CandidateFile {
        std::string virtualPath;
        std::string hostPath;
    };
    std::map<std::string, CandidateFile> catalog;

    if (!doc.contains("sources") || !doc["sources"].is_array()) {
        std::cerr << "Error: manifest missing 'sources' array\n";
        return 1;
    }

    for (const auto& src : doc["sources"]) {
        const std::string rootRel = src.at("root").get<std::string>();
        const std::string prefix = src.value("prefix", std::string{});
        const bool allowOverride = src.value("allow_override", false);
        const bool optionalSource = src.value("optional", false);

        auto normPrefix = normalizeVirtualDirectory(prefix);
        if (!normPrefix) {
            std::cerr << "Error: invalid source prefix '" << prefix << "'\n";
            return 1;
        }

        fs::path rootPath;
        if (!resolveManifestPath(rootRel, baseDir, thengineDir, rootPath)) {
            return 1;
        }

        std::error_code ec;
        if (!fs::is_directory(rootPath, ec) || ec) {
            if (optionalSource) {
                continue;
            }
            std::cerr << "Error: source root does not exist: " << pathToUtf8(rootPath) << "\n";
            return 1;
        }

        std::vector<fs::path> found;
        for (const auto& entry : fs::recursive_directory_iterator(rootPath, ec)) {
            if (ec) {
                std::cerr << "Error scanning source '" << pathToUtf8(rootPath)
                          << "': " << ec.message() << "\n";
                return 1;
            }
            if (entry.is_regular_file(ec) && !ec) {
                found.push_back(entry.path());
            }
        }
        std::sort(found.begin(), found.end());

        for (const auto& f : found) {
            const auto rel = fs::relative(f, rootPath, ec);
            if (ec) continue;
            std::string rawVpath = pathToUtf8(rel);
            if (!normPrefix->empty()) {
                rawVpath = *normPrefix + "/" + rawVpath;
            }
            auto vpath = normalizeVirtualPath(rawVpath);
            if (!vpath) {
                std::cerr << "Error: invalid virtual path '" << rawVpath << "'\n";
                return 1;
            }

            if (matchesAny(globalExclude, *vpath) || matchesAny(profileExclude, *vpath)) {
                continue;
            }

            auto it = catalog.find(*vpath);
            if (it != catalog.end() && !allowOverride) {
                std::cerr << "Error: duplicate virtual path '" << *vpath
                          << "' (set allow_override: true on overriding source)\n";
                return 1;
            }
            catalog[*vpath] = CandidateFile{*vpath, pathToUtf8(f)};
        }
    }

    if (!doc.contains("packs") || !doc["packs"].is_array()) {
        std::cerr << "Error: manifest missing 'packs' array\n";
        return 1;
    }

    const fs::path outDirFs = utf8ToPath(outputDir);
    std::error_code ec;
    fs::create_directories(outDirFs, ec);
    if (ec) {
        std::cerr << "Error creating output directory '" << outputDir << "': " << ec.message()
                  << "\n";
        return 1;
    }

    // Assign each catalog entry to the first matching pack (prevents accidental duplicates).
    struct PackPlan {
        std::string name;
        CompressionPolicy policy;
        bool allowEmpty;
        PakWriter writer;
    };
    std::vector<PackPlan> plans;
    std::set<std::string> assigned;
    for (const auto& packDef : doc["packs"]) {
        const std::string packName = packDef.at("name").get<std::string>();
        CompressionPolicy packPolicy = defaultPolicy;
        if (packDef.contains("compression")) {
            if (!parseCompressionPolicy(packDef["compression"].get<std::string>(), packPolicy)) {
                std::cerr << "Error: invalid compression in pack '" << packName << "'\n";
                return 1;
            }
        }
        const std::vector<std::string> includes =
            packDef.value("include", std::vector<std::string>{});
        const std::vector<std::string> excludes =
            packDef.value("exclude", std::vector<std::string>{});

        PackPlan plan{packName, packPolicy, packDef.value("allow_empty", true), {}};
        std::string err;
        for (const auto& [vpath, cand] : catalog) {
            if (assigned.count(vpath) != 0 || !matchesAny(includes, vpath) ||
                matchesAny(excludes, vpath)) {
                continue;
            }
            if (!plan.writer.addFile(vpath, cand.hostPath, packPolicy, false, &err)) {
                std::cerr << "Error adding '" << vpath << "' to '" << packName << "': " << err
                          << "\n";
                return 1;
            }
            assigned.insert(vpath);
        }
        plans.push_back(std::move(plan));
    }

    // A file no pack takes would only be missed at run time, so it is an error.
    if (assigned.size() != catalog.size()) {
        std::cerr << "Error: files that no pack includes (add them to a pack, or to "
                     "global_exclude or the profile's exclude):\n";
        for (const auto& [vpath, cand] : catalog) {
            if (assigned.count(vpath) == 0) {
                std::cerr << "  " << vpath << "\n";
            }
        }
        return 1;
    }

    std::set<std::string> written;
    for (const auto& plan : plans) {
        if (plan.writer.entryCount() == 0 && !plan.allowEmpty) {
            continue;
        }

        const std::string outPakPath = pathToUtf8(outDirFs / utf8ToPath(plan.name));
        PakWriteOptions opts{};
        opts.zstdLevel = zstdLevel;
        opts.defaultCompression = plan.policy;

        std::string err;
        PakWriteStats stats{};
        if (!plan.writer.writeToFile(outPakPath, opts, &stats, &err)) {
            std::cerr << "Error writing '" << outPakPath << "': " << err << "\n";
            return 1;
        }
        written.insert(plan.name);

        std::cout << "[" << profileName << "] " << plan.name << ": " << stats.entryCount
                  << " entries (" << stats.compressedEntries << " zstd), "
                  << stats.totalUncompressedBytes << " -> " << stats.archiveBytes << " bytes\n";
    }

    // The game mounts every *.pak it finds, so remove the packs an earlier run of this
    // manifest wrote and this one did not. Other files in the directory are not ours.
    const fs::path recordPath =
        outDirFs / utf8ToPath("." + pathToUtf8(manifestFs.stem()) + ".packs");
    {
        std::ifstream previous(recordPath);
        std::string name;
        while (std::getline(previous, name)) {
            if (name.empty() || written.count(name) != 0) {
                continue;
            }
            fs::remove(outDirFs / utf8ToPath(name), ec);
            if (ec) {
                std::cerr << "Error removing stale pack '" << name << "': " << ec.message()
                          << "\n";
                return 1;
            }
            std::cout << "[" << profileName << "] removed stale " << name << "\n";
        }
    }
    std::ofstream record(recordPath, std::ios::trunc);
    for (const auto& name : written) {
        record << name << "\n";
    }
    if (!record) {
        std::cerr << "Error writing pack record: " << pathToUtf8(recordPath) << "\n";
        return 1;
    }

    // Copy readable license files if requested and declared in manifest.
    if (!licensesDir.empty() && doc.contains("licenses") && doc["licenses"].is_array()) {
        const fs::path licDirFs = utf8ToPath(licensesDir);
        fs::create_directories(licDirFs, ec);
        if (ec) {
            std::cerr << "Error creating licenses directory '" << licensesDir
                      << "': " << ec.message() << "\n";
            return 1;
        }
        for (const auto& lic : doc["licenses"]) {
            fs::path srcPath;
            if (!resolveManifestPath(lic.at("src").get<std::string>(), baseDir, thengineDir,
                                     srcPath)) {
                return 1;
            }
            const std::string dstName = lic.value("dst", pathToUtf8(srcPath.filename()));
            const fs::path dstPath = licDirFs / utf8ToPath(dstName);
            if (dstPath.has_parent_path()) {
                fs::create_directories(dstPath.parent_path(), ec);
            }
            fs::copy_file(srcPath, dstPath, fs::copy_options::overwrite_existing, ec);
            if (ec) {
                std::cerr << "Error copying license '" << pathToUtf8(srcPath) << "' -> '"
                          << pathToUtf8(dstPath) << "': " << ec.message() << "\n";
                return 1;
            }
        }
    }

    return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error in manifest '" << manifestPath << "': " << e.what() << "\n";
        return 1;
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string mode;
    std::string manifestPath;
    std::string outputDir;
    std::string profileName = "full";
    std::string licensesDir;
    std::string baseDirOverride;
    std::string thengineDir;
    std::string inputDir;
    std::string outputPak;
    std::string prefix;
    std::string compressStr = "auto";
    int zstdLevel = 6;
    std::string inspectPath;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto nextArg = [&](std::string& dst) -> bool {
            if (i + 1 >= argc) {
                std::cerr << "Error: missing value for " << arg << "\n";
                return false;
            }
            dst = argv[++i];
            return true;
        };

        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--manifest") {
            mode = "manifest";
            if (!nextArg(manifestPath)) return 1;
        } else if (arg == "--output-dir") {
            if (!nextArg(outputDir)) return 1;
        } else if (arg == "--profile") {
            if (!nextArg(profileName)) return 1;
        } else if (arg == "--licenses-dir") {
            if (!nextArg(licensesDir)) return 1;
        } else if (arg == "--base-dir") {
            if (!nextArg(baseDirOverride)) return 1;
        } else if (arg == "--thengine-dir") {
            if (!nextArg(thengineDir)) return 1;
        } else if (arg == "--input") {
            mode = "dir";
            if (!nextArg(inputDir)) return 1;
        } else if (arg == "--output") {
            if (!nextArg(outputPak)) return 1;
        } else if (arg == "--prefix") {
            if (!nextArg(prefix)) return 1;
        } else if (arg == "--compress") {
            if (!nextArg(compressStr)) return 1;
        } else if (arg == "--level") {
            std::string lvl;
            if (!nextArg(lvl)) return 1;
            int parsedLevel = 0;
            const auto [ptr, ec] = std::from_chars(lvl.data(), lvl.data() + lvl.size(), parsedLevel);
            if (ec != std::errc{} || ptr != lvl.data() + lvl.size() ||
                parsedLevel < 1 || parsedLevel > 22) {
                std::cerr << "Error: invalid --level value '" << lvl
                          << "' (expected integer 1..22)\n";
                return 1;
            }
            zstdLevel = parsedLevel;
        } else if (arg == "--list") {
            mode = "list";
            if (!nextArg(inspectPath)) return 1;
        } else if (arg == "--verify") {
            mode = "verify";
            if (!nextArg(inspectPath)) return 1;
        } else {
            std::cerr << "Unknown option: " << arg << "\n";
            printUsage(argv[0]);
            return 1;
        }
    }

    if (mode == "list") {
        return runList(inspectPath);
    }
    if (mode == "verify") {
        return runVerify(inspectPath);
    }
    if (mode == "manifest") {
        if (manifestPath.empty() || outputDir.empty()) {
            std::cerr << "Error: --manifest requires --output-dir\n";
            return 1;
        }
        return runManifestPack(manifestPath, outputDir, profileName, licensesDir, baseDirOverride,
                               thengineDir);
    }
    if (mode == "dir") {
        if (inputDir.empty() || outputPak.empty()) {
            std::cerr << "Error: --input requires --output\n";
            return 1;
        }
        CompressionPolicy policy = CompressionPolicy::Auto;
        if (!parseCompressionPolicy(compressStr, policy)) {
            std::cerr << "Error: invalid --compress value '" << compressStr
                      << "' (expected auto|zstd|none)\n";
            return 1;
        }
        return runDirectoryPack(inputDir, outputPak, prefix, policy, zstdLevel);
    }

    printUsage(argv[0]);
    return 1;
}
