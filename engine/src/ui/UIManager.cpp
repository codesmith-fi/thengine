#include "thengine/ui/UIManager.h"
#include "thengine/ui/UIWindow.h"
#include <algorithm>

namespace thengine {

void UIManager::registerWindow(UIWindow* window) {
    if (window && std::find(m_windows.begin(), m_windows.end(), window) == m_windows.end()) {
        m_windows.push_back(window);
    }
}

void UIManager::unregisterWindow(UIWindow* window) {
    m_windows.erase(std::remove(m_windows.begin(), m_windows.end(), window), m_windows.end());
}

} // namespace thengine
