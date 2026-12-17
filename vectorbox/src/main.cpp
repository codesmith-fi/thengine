#include "VectorboxGame.h"
#include "thengine/DebugLogger.h"

int main() {
  LOG_INFO() << "Starting thengine vectorbox application...";

  VectorboxGame game("thengine Vectorbox", WINDOW_WIDTH, WINDOW_HEIGHT);
  int result = game.run();

  LOG_INFO() << "Vectorbox exited with return code: " << result;
  return result;
}
