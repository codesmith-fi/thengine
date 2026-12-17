#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIFloatingCallout.h"
#include "thengine/ui/UITextLayout.h"
#include "thengine/ui/UIVectorFrame.h"

#include <array>
#include <cstdio>
#include <cstring>

namespace {

int g_failures = 0;

void expectTrue(bool cond, const char *msg) {
  if (!cond) {
    std::fprintf(stderr, "[FAIL] %s\n", msg);
    ++g_failures;
  }
}

void testWrapFixedNoHeapSemantics() {
  using thengine::ui::UITextLayout;
  const auto wrapped = UITextLayout::wrapFixed(
      "DOCKING AVAILABLE PRESS H FOR DOCKING REQUEST", 180.0f, 11.0f, 1.3f);
  expectTrue(wrapped.count >= 2u, "Long prompt must wrap into multiple lines");
  expectTrue(wrapped.count <= UITextLayout::kMaxLines, "Wrap must respect line cap");
  for (size_t i = 0; i < wrapped.count; ++i) {
    expectTrue(!wrapped.line(i).empty(), "Wrapped line must be non-empty");
  }

  const auto single = UITextLayout::wrapFixed("UNDOCK", 400.0f, 12.0f, 1.3f);
  expectTrue(single.count == 1u, "Short word must stay on one line");
  expectTrue(single.line(0) == "UNDOCK", "Short wrap must preserve text");

  const auto forced = UITextLayout::wrapFixed("LINE_A\nLINE_B", 400.0f, 12.0f, 1.3f);
  expectTrue(forced.count == 2u, "Explicit newline must force a break");
  expectTrue(forced.line(0) == "LINE_A", "First forced line");
  expectTrue(forced.line(1) == "LINE_B", "Second forced line");
}

void testVectorFrameOutline() {
  thengine::ui::UIVectorFrame frame;
  frame.x = 10.0f;
  frame.y = 20.0f;
  frame.w = 200.0f;
  frame.h = 40.0f;
  frame.chamfer = 8.0f;

  std::array<thengine::Vector2, 6> outline{};
  frame.buildOutline(outline);
  expectTrue(outline[0].x > frame.x, "Top-left chamfer inset on X");
  expectTrue(outline[0].y == frame.y, "Top edge Y");
  expectTrue(outline[2].x == frame.x + frame.w, "Right edge X");
}

void testFloatingCalloutDistanceAndScreenCull() {
  using thengine::ui::UIFloatingCallout;
  using thengine::Vector2;

  expectTrue(UIFloatingCallout::distanceAlpha(0.0f, 1000.0f) >= 0.999f,
             "At zero distance alpha is full");
  expectTrue(UIFloatingCallout::distanceAlpha(1000.0f, 1000.0f) <= 0.001f,
             "At maxRange alpha is zero");
  expectTrue(UIFloatingCallout::distanceAlpha(1001.0f, 1000.0f) <= 0.001f,
             "Beyond maxRange alpha is zero");

  // smootherstep @ mid with mult 1 → 0.5; soft edge near maxRange
  const float mid = UIFloatingCallout::distanceAlpha(500.0f, 1000.0f, 1.0f);
  expectTrue(mid > 0.45f && mid < 0.55f, "Mid-range soft fade ~0.5 with mult=1");
  const float nearEdge = UIFloatingCallout::distanceAlpha(900.0f, 1000.0f, 1.0f);
  const float linearNearEdge = 0.1f;
  expectTrue(nearEdge < linearNearEdge,
             "Smootherstep is softer than linear near maxRange (anti-pop)");

  // Default multiplier 2 keeps dock-style near-field readable
  const float midDock = UIFloatingCallout::distanceAlpha(500.0f, 1000.0f, 2.0f);
  expectTrue(midDock >= 0.999f, "Default mult=2 still full at mid-range");

  expectTrue(UIFloatingCallout::isScreenAnchorVisible(Vector2(100.0f, 100.0f),
                                                      1280.0f, 720.0f),
             "On-screen anchor visible");
  expectTrue(!UIFloatingCallout::isScreenAnchorVisible(Vector2(-500.0f, 100.0f),
                                                       1280.0f, 720.0f),
             "Far left anchor culled");
  expectTrue(!UIFloatingCallout::isScreenAnchorVisible(Vector2(100.0f, 2000.0f),
                                                       1280.0f, 720.0f),
             "Far below anchor culled");

  UIFloatingCallout plate;
  plate.applyNameplateStyle();
  plate.setTitleCStr("ACE");
  plate.setDistanceFade(100.0f, 1000.0f, 1.0f);
  expectTrue(std::strcmp(plate.title().c_str(), "ACE") == 0, "setTitleCStr stores name");
  expectTrue(plate.alpha() > 0.5f, "near nameplate fade is strong but soft");

  // setAlpha remains instant (UIAnchoredCallout open/close)
  plate.setAlphaSmoothRate(10.0f);
  plate.setAlpha(0.0f);
  expectTrue(plate.alpha() <= 0.001f, "setAlpha snaps even when smooth rate set");
  plate.setAlphaTarget(1.0f);
  expectTrue(plate.alpha() < 0.5f, "setAlphaTarget does not snap when smoothing");
  plate.update(1.0f);
  expectTrue(plate.alpha() > 0.5f, "update eases toward alpha target");

  plate.setTitleCStr("LONGER-PILOT-NAME-XX");
  expectTrue(std::strcmp(plate.title().c_str(), "LONGER-PILOT-NAME-XX") == 0,
             "setTitleCStr replaces without requiring heap beyond reserve");
}

} // namespace

int main() {
  testWrapFixedNoHeapSemantics();
  testVectorFrameOutline();
  testFloatingCalloutDistanceAndScreenCull();
  if (g_failures > 0) {
    std::fprintf(stderr, "%d UI layout test(s) failed\n", g_failures);
    return 1;
  }
  std::printf("UITextLayout / UIVectorFrame tests passed\n");
  return 0;
}
