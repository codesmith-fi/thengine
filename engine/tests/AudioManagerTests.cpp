// Loop bus and per-play playback checks on SDL's dummy audio driver.
#include "thengine/audio/AudioManager.h"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

using thengine::audio::AudioManager;

namespace {

int g_failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";                \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

} // namespace

int main() {
  constexpr size_t kSlots = AudioManager::kCustomLoopCount;
  const std::vector<int16_t> segment(24000, 1000);

  AudioManager audio;
  // Without a device every call is safe.
  CHECK(!audio.queueLoopSegment(0, segment.data(), segment.size()));
  CHECK(audio.getLoopQueuedBytes(0) == 0);
  audio.playBuffer(segment.data(), segment.size(), 0.0f, 0.5f, 2.0f);
  audio.stopAllLoops();

  audio.setAmbientVolume(250);
  CHECK(audio.getAmbientVolume() == 100);
  audio.setAmbientVolume(-5);
  CHECK(audio.getAmbientVolume() == 0);
  audio.setAmbientVolume(40);
  audio.setSfxVolume(70);
  audio.setMusicVolume(250);
  CHECK(audio.getMusicVolume() == 100);
  audio.setMusicVolume(36);
  CHECK(!audio.playMusicLoop(segment));
  CHECK(audio.getMusicVolume() == 36);
  CHECK(audio.getAmbientVolume() == 40);
  CHECK(audio.getSfxVolume() == 70);

  if (!audio.initialize()) {
    std::cerr << "no audio device; playback checks skipped\n";
    return 77;
  }

  CHECK(!audio.playMusicLoop({1}));
  CHECK(audio.playMusicLoop(segment));
  audio.setMusicVolume(0);
  CHECK(audio.getSfxVolume() == 70 && audio.getAmbientVolume() == 40);
  audio.setMusicVolume(36);
  audio.stopMusic();
  CHECK(!audio.queueLoopSegment(kSlots, segment.data(), segment.size()));
  CHECK(!audio.queueLoopSegment(0, nullptr, segment.size()));
  CHECK(!audio.queueLoopSegment(0, segment.data(), 0));
  audio.setLoopGain(kSlots, 1.0f);
  audio.stopLoop(kSlots);
  CHECK(audio.getLoopQueuedBytes(kSlots) == 0);

  // Calling every frame must not pile audio up.
  int accepted = 0;
  for (size_t slot = 0; slot < kSlots; ++slot) {
    accepted = 0;
    for (int frame = 0; frame < 100; ++frame) {
      accepted += audio.queueLoopSegment(slot, segment.data(), segment.size(),
                                         0.5f, 0.3f)
                      ? 1
                      : 0;
    }
    CHECK(accepted >= 1 && accepted <= 3);
    CHECK(audio.getLoopQueuedBytes(slot) <= segment.size() * 4 * 2);
    CHECK(audio.getLoopQueuedBytes(slot) > 0);
  }

  audio.stopLoop(1);
  CHECK(audio.getLoopQueuedBytes(1) == 0);
  CHECK(audio.getLoopQueuedBytes(0) > 0);
  audio.stopAllLoops();
  CHECK(audio.getLoopQueuedBytes(0) == 0);

  CHECK(audio.queueLoopSegment(2, segment.data(), segment.size()));
  audio.stopAll();
  CHECK(audio.getLoopQueuedBytes(2) == 0);

  // More plays than channels, odd values included.
  audio.setTimeDilation(0.25f);
  for (int i = 0; i < 20; ++i) {
    audio.playBuffer(segment.data(), segment.size(), -1.0f, 2.0f, 0.5f);
    audio.playBuffer(segment.data(), segment.size(), 1.0f, -3.0f, 100.0f);
    audio.playBuffer(segment.data(), segment.size(), 0.0f);
    audio.playBuffer(segment.data(), segment.size(), 0.0f, true);
  }
  audio.update();
  audio.shutdown();
  CHECK(!audio.queueLoopSegment(0, segment.data(), segment.size()));

  CHECK(audio.getMusicBufferFrame() == 0);

  // Volumes survive a restart of the device.
  CHECK(audio.initialize());
  CHECK(audio.getAmbientVolume() == 40);
  CHECK(audio.queueLoopSegment(3, segment.data(), segment.size()));

  constexpr std::uint32_t frames = 601;
  CHECK(audio.playMusicBuffer(std::vector<int16_t>(frames * 2, 1000), false));
  for (int attempt = 0; attempt < 100 && audio.getMusicBufferFrame() < frames; ++attempt)
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  CHECK(audio.getMusicBufferFrame() == frames);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(audio.getMusicBufferFrame() == frames);
  audio.stopMusic();
  CHECK(audio.getMusicBufferFrame() == 0);

  if (g_failures != 0) {
    std::cerr << g_failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "AudioManager tests passed\n";
  return 0;
}
