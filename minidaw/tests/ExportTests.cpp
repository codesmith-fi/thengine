#include "ExportDialog.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <numbers>

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed line " << __LINE__ << ": " #condition << '\n'; std::exit(1); } } while (0)

using namespace minidaw;
using thengine::audio::synth::StereoFrame;

namespace {

constexpr double kTau = 2 * std::numbers::pi;

Json song() {
    auto project = newProject();
    project["bpm"] = 120;
    project["loopBeats"] = 4;
    project["volume"] = 100;
    const auto id = project.at("tracks").at(0).at("clips").empty()
        ? addPattern(project, 4) : project.at("tracks").at(0).at("clips").at(0).at("pattern").get<std::string>();
    auto& pattern = project["patterns"][id];
    pattern["length"] = 4;
    // The last note is held to the end of the song.
    pattern["notes"] = Json::array({Json::array({0, .5, 69, .8}), Json::array({3, 1, 69, .8})});
    auto& track = project["tracks"][0];
    track["clips"] = Json::array({{{"pattern", id}, {"beat", 0.0}}});
    return project;
}

float peak(std::span<const StereoFrame> frames) {
    float result = 0;
    for (const auto& frame : frames) result = std::max({result, std::abs(frame.left), std::abs(frame.right)});
    return result;
}

std::vector<StereoFrame> tone(double hz) {
    std::vector<StereoFrame> result(48000);
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i].left = result[i].right = static_cast<float>(.5 * std::sin(kTau * hz * static_cast<double>(i) / 48000));
    return result;
}

std::string contents(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), {}};
}

void rendering() {
    ExportProgress progress;
    const auto project = song();
    const auto full = renderSong(project, progress);
    CHECK(full.size() > 96000 && full.size() < 48000 * 32);
    CHECK(peak(std::span(full).subspan(96000)) > .001f); // The release rings out after the end.
    CHECK(peak(std::span(full).last(1)) >= 1e-4f || full.size() == 96000); // Trailing silence is removed.
    CHECK(peak(full) <= 1);

    // The song's Loop setting does not change the file.
    auto once = project;
    once["loop"] = false;
    const auto single = renderSong(once, progress);
    CHECK(single.size() == full.size() && std::ranges::equal(single, full, [](const auto& a, const auto& b) {
        return a.left == b.left && a.right == b.right;
    }));

    auto quiet = project;
    quiet["volume"] = 50;
    const auto half = renderSong(quiet, progress);
    CHECK(std::abs(peak(half) / peak(full) - .5f) < .01f);
    quiet["tracks"][0]["mute"] = true;
    const auto muted = renderSong(quiet, progress);
    CHECK(muted.size() == 96000 && peak(muted) == 0);

    // Too many notes at once for live synthesis still export.
    auto dense = project;
    auto& notes = dense["patterns"].begin().value()["notes"];
    for (int i = 0; i < 40; ++i) notes.push_back(Json::array({1, .25, 40 + i, .8}));
    const auto chord = renderSong(dense, progress);
    CHECK(chord.size() >= 96000 && peak(chord) > .1f && peak(chord) <= 1);

    auto empty = project;
    empty["patterns"].begin().value()["notes"] = Json::array();
    bool refused = false;
    try { (void)renderSong(empty, progress); } catch (const std::invalid_argument&) { refused = true; }
    CHECK(refused);
    progress.cancel = true;
    bool cancelled = false;
    try { (void)renderSong(project, progress); } catch (const ExportCancelled&) { cancelled = true; }
    CHECK(cancelled);
}

void resampling() {
    ExportProgress progress;
    for (const int rate : exportSampleRates()) {
        const auto output = resample(tone(1000), rate, progress);
        CHECK(output.size() == static_cast<std::size_t>(rate));
        double error = 0;
        for (std::size_t i = output.size() / 4; i < output.size() / 2; ++i)
            error = std::max(error, std::abs(output[i].left - .5 * std::sin(kTau * 1000 * static_cast<double>(i) / rate)));
        CHECK(error < .001);
        if (rate == 48000) continue;
        // A tone above the new range must disappear instead of folding back.
        const auto high = resample(tone(rate * .5 + 600), rate, progress);
        CHECK(peak(std::span(high).subspan(high.size() / 4, high.size() / 2)) < .001f);
    }
}

void files(const std::filesystem::path& folder) {
    const auto project = song();
    for (const auto& entry : audioFormats()) {
        for (const int rate : exportSampleRates()) {
            const auto path = exportPath(folder, "k\xc3\xa4vely " + std::to_string(rate), entry.format);
            CHECK(path.extension() == entry.extension);
            ExportProgress progress;
            exportSong(project, path, entry.format, rate, progress);
            const auto bytes = contents(path);
            CHECK(progress.done == 1 && bytes.size() > 1000);
            const auto little = [&](std::size_t at) {
                std::uint32_t value = 0;
                for (std::size_t i = 4; i-- > 0;) value = value << 8 | static_cast<unsigned char>(bytes[at + i]);
                return value;
            };
            if (entry.format == AudioFormat::Wav) {
                CHECK(bytes.starts_with("RIFF") && little(4) == bytes.size() - 8);
                CHECK(little(24) == static_cast<std::uint32_t>(rate) && little(40) == bytes.size() - 44);
            } else if (entry.format == AudioFormat::Ogg) {
                CHECK(bytes.starts_with("OggS") && bytes.substr(29, 6) == "vorbis");
                CHECK(little(40) == static_cast<std::uint32_t>(rate));
            } else {
                CHECK(static_cast<unsigned char>(bytes[0]) == 0xff);
                CHECK(bytes.substr(0, 200).find("Xing") != std::string::npos);
            }
        }
    }
    // A cancelled or failed export keeps the earlier file and leaves no partial one.
    const auto kept = folder / "kept.wav";
    std::ofstream(kept) << "earlier";
    ExportProgress progress;
    progress.cancel = true;
    try { exportSong(project, kept, AudioFormat::Wav, 44100, progress); CHECK(false); } catch (const ExportCancelled&) {}
    CHECK(contents(kept) == "earlier" && !std::filesystem::exists(folder / "kept.wav.tmp"));
    ExportProgress missing;
    bool failed = false;
    try { exportSong(project, folder / "none" / "a.wav", AudioFormat::Wav, 44100, missing); }
    catch (const std::runtime_error&) { failed = true; }
    CHECK(failed);

    CHECK(exportPath("a", " song.MP3 ", AudioFormat::Mp3) == std::filesystem::path("a") / "song.mp3");
    CHECK(exportPath("a", "song.v2", AudioFormat::Ogg) == std::filesystem::path("a") / "song.v2.ogg");
    for (const char* name : {"", "  ", ".wav", "../up", "a:b"}) {
        bool refused = false;
        try { (void)exportPath("a", name, AudioFormat::Wav); } catch (const std::invalid_argument&) { refused = true; }
        CHECK(refused);
    }
}

void dialog(const std::filesystem::path& folder) {
    const auto project = song();
    const auto target = folder / "dialog.wav";
    ExportDialog window;
    window.open(folder / "dialog.minidaw.json");
    int exports = 0;
    int frames = 0;
    bool asked = false;
    (void)thengine::ui::runImGuiWindow({"Export test", 1000, 700, true}, [&] {
        if (!window.frame(project).empty()) {
            CHECK(!window.shown() && contents(target).starts_with("RIFF"));
            if (++exports == 2) return false;
            std::ofstream(target) << "earlier";
            window.open(folder / "dialog.minidaw.json");
        }
        auto* popup = ImGui::FindWindowByName("Export Song");
        if (popup && popup->Active && ++frames % 3 == 0) {
            // The second export has to confirm before it replaces the file.
            if (exports == 1 && contents(target) == "earlier") {
                ImGui::ActivateItemByID(popup->GetID(asked ? "Replace" : "Export"));
                asked = true;
            } else if (exports == 0) {
                ImGui::ActivateItemByID(popup->GetID("Export"));
            }
        }
        CHECK(frames < 20000);
        return true;
    });
    CHECK(exports == 2 && asked);
}

} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    const std::filesystem::path folder(argv[1]);
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    rendering();
    resampling();
    files(folder);
    dialog(folder);
}
