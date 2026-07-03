#pragma once
#include <vector>

namespace thengine {

class UIWindow;

class UIManager {
public:
    static UIManager& getInstance() {
        static UIManager instance;
        return instance;
    }

    void registerWindow(UIWindow* window);
    void unregisterWindow(UIWindow* window);
    const std::vector<UIWindow*>& getWindows() const { return m_windows; }

private:
    UIManager() = default;
    ~UIManager() = default;
    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;

    std::vector<UIWindow*> m_windows;
};

} // namespace thengine
