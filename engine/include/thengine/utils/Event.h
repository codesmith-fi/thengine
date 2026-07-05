#pragma once
#include <functional>
#include <unordered_map>
#include <cstdint>
#include <utility>

namespace thengine {

template<typename... Args>
class Event {
public:
    using Listener = std::function<void(Args...)>;
    using Token = std::uint64_t;

    Event() : m_nextToken(1) {}
    ~Event() = default;

    // Prevent copy/move to avoid issues with references to listeners
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;
    Event(Event&&) = delete;
    Event& operator=(Event&&) = delete;

    Token operator+=(Listener listener) {
        Token token = m_nextToken++;
        m_listeners[token] = std::move(listener);
        return token;
    }

    void operator-=(Token token) {
        m_listeners.erase(token);
    }

    void clear() {
        m_listeners.clear();
    }

    void invoke(Args... args) const {
        for (const auto& [token, listener] : m_listeners) {
            if (listener) {
                listener(args...);
            }
        }
    }

    void operator()(Args... args) const {
        invoke(args...);
    }

private:
    Token m_nextToken;
    std::unordered_map<Token, Listener> m_listeners;
};

} // namespace thengine
