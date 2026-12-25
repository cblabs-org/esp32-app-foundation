/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLCarouselEngine.cpp
 * Description: Implementation of U8G2GLCarouselEngine over IU8G2GLScreen pointers.
 */

#include "U8G2GLCarouselEngine.hpp"
#include "platform/LogShim.h"

static constexpr const char* TAG = "U8G2GLCarouselEngine";

void U8G2GLCarouselEngine::add(IU8G2GLScreen* screen) {
    if (screen == nullptr) {
        return;
    }
    if (contains(screen)) {
        ESP_LOGW(TAG, "Screen '%s' already in pool — ignoring duplicate", screen->getScreenName());
        return;
    }
    _pool.push_back(screen);
    ESP_LOGI(TAG, "Added screen '%s' (pool size: %u)",
             screen->getScreenName(), static_cast<unsigned>(_pool.size()));
}

bool U8G2GLCarouselEngine::remove(IU8G2GLScreen* screen) {
    if (screen == nullptr) {
        return false;
    }

    for (auto it = _pool.begin(); it != _pool.end(); ++it) {
        if (*it == screen) {
            const int removedIndex = static_cast<int>(it - _pool.begin());
            ESP_LOGI(TAG, "Removed screen '%s' (pool size: %u)",
                     screen->getScreenName(), static_cast<unsigned>(_pool.size() - 1));
            _pool.erase(it);

            if (_pool.empty()) {
                _activeIndex = 0;
            } else if (removedIndex < _activeIndex) {
                --_activeIndex;
            } else if (removedIndex == _activeIndex && _activeIndex >= static_cast<int>(_pool.size())) {
                _activeIndex = 0;
            }
            return true;
        }
    }
    return false;
}

void U8G2GLCarouselEngine::clear() {
    _pool.clear();
    _activeIndex = 0;
    _lastRotationMs = 0;
    ESP_LOGI(TAG, "Pool cleared");
}

bool U8G2GLCarouselEngine::contains(IU8G2GLScreen* screen) const {
    if (screen == nullptr) {
        return false;
    }
    for (const auto* s : _pool) {
        if (s == screen) {
            return true;
        }
    }
    return false;
}

int U8G2GLCarouselEngine::screenCount() const {
    return static_cast<int>(_pool.size());
}

IU8G2GLScreen* U8G2GLCarouselEngine::getScreen(int index) const {
    if (index < 0 || index >= static_cast<int>(_pool.size())) {
        return nullptr;
    }
    return _pool[static_cast<size_t>(index)];
}

IU8G2GLScreen* U8G2GLCarouselEngine::currentScreen() const {
    if (_pool.empty() || _activeIndex < 0 || _activeIndex >= static_cast<int>(_pool.size())) {
        return nullptr;
    }
    return _pool[static_cast<size_t>(_activeIndex)];
}

int U8G2GLCarouselEngine::activeIndex() const {
    return _pool.empty() ? -1 : _activeIndex;
}

void U8G2GLCarouselEngine::show(IU8G2GLScreen* screen, unsigned long currentMs) {
    if (screen == nullptr) {
        return;
    }

    for (size_t i = 0; i < _pool.size(); ++i) {
        if (_pool[i] == screen) {
            IU8G2GLScreen* outgoing = currentScreen();
            _activeIndex = static_cast<int>(i);
            _lastRotationMs = currentMs;
            if (outgoing != screen) {
                if (outgoing != nullptr) {
                    outgoing->onDeactivate();
                }
                screen->onActivate();
            }
            break;
        }
    }
}

void U8G2GLCarouselEngine::nextScreen(unsigned long currentMs) {
    if (_pool.empty()) {
        return;
    }
    IU8G2GLScreen* outgoing = currentScreen();
    _activeIndex = (_activeIndex + 1) % static_cast<int>(_pool.size());
    _lastRotationMs = currentMs;
    IU8G2GLScreen* incoming = currentScreen();
    if (outgoing != incoming) {
        if (outgoing != nullptr) {
            outgoing->onDeactivate();
        }
        if (incoming != nullptr) {
            incoming->onActivate();
        }
    }
}

void U8G2GLCarouselEngine::previousScreen(unsigned long currentMs) {
    if (_pool.empty()) {
        return;
    }
    IU8G2GLScreen* outgoing = currentScreen();
    const int count = static_cast<int>(_pool.size());
    _activeIndex = (_activeIndex - 1 + count) % count;
    _lastRotationMs = currentMs;
    IU8G2GLScreen* incoming = currentScreen();
    if (outgoing != incoming) {
        if (outgoing != nullptr) {
            outgoing->onDeactivate();
        }
        if (incoming != nullptr) {
            incoming->onActivate();
        }
    }
}

void U8G2GLCarouselEngine::suspend() {
    _suspended = true;
}

void U8G2GLCarouselEngine::resume() {
    _suspended = false;
}

void U8G2GLCarouselEngine::setInterval(unsigned long ms) {
    _intervalMs = ms;
}

unsigned long U8G2GLCarouselEngine::getInterval() const {
    return _intervalMs;
}

void U8G2GLCarouselEngine::setMaxHoldMs(unsigned long ms) {
    _maxHoldMs = ms;
}

unsigned long U8G2GLCarouselEngine::getMaxHoldMs() const {
    return _maxHoldMs;
}

void U8G2GLCarouselEngine::tick(unsigned long currentMs) {
    if (_suspended) {
        return;
    }

    IU8G2GLScreen* prevActive = currentScreen();
    const unsigned long heldMs = currentMs - _lastRotationMs;

    if (heldMs < _intervalMs) {
        if (_evictExpired()) {
            IU8G2GLScreen* nextActive = currentScreen();
            if (prevActive != nextActive && nextActive != nullptr) {
                nextActive->onActivate();
            }
            _lastRotationMs = currentMs;
        }
        return;
    }

    if (prevActive != nullptr && !prevActive->canAdvance()) {
        if (heldMs <= _intervalMs + _maxHoldMs) {
            if (_evictExpired()) {
                IU8G2GLScreen* nextActive = currentScreen();
                if (prevActive != nextActive && nextActive != nullptr) {
                    nextActive->onActivate();
                }
                _lastRotationMs = currentMs;
            }
            return;
        }
        ESP_LOGW(TAG, "Screen '%s' held past max hold (%lu ms) — forcing rotation",
                 prevActive->getScreenName(), _maxHoldMs);
    }

    _advance();
    _lastRotationMs = currentMs;
}

bool U8G2GLCarouselEngine::_evictExpired() {
    bool activeRemoved = false;

    for (auto it = _pool.begin(); it != _pool.end(); ) {
        if ((*it)->isExpired()) {
            const int removedIndex = static_cast<int>(it - _pool.begin());
            ESP_LOGI(TAG, "Removing expired screen: %s", (*it)->getScreenName());
            it = _pool.erase(it);

            if (removedIndex < _activeIndex) {
                --_activeIndex;
            } else if (removedIndex == _activeIndex) {
                activeRemoved = true;
                if (_activeIndex >= static_cast<int>(_pool.size()) && !_pool.empty()) {
                    _activeIndex = 0;
                }
            }
        } else {
            ++it;
        }
    }

    if (_pool.empty()) {
        _activeIndex = 0;
    }

    return activeRemoved;
}

void U8G2GLCarouselEngine::_advance() {
    if (_pool.empty()) {
        return;
    }

    IU8G2GLScreen* outgoing = currentScreen();
    const bool activeRemoved = _evictExpired();

    if (_pool.empty()) {
        return;
    }

    if (!activeRemoved) {
        _activeIndex = (_activeIndex + 1) % static_cast<int>(_pool.size());
    }

    IU8G2GLScreen* incoming = currentScreen();
    if (outgoing != incoming) {
        if (outgoing != nullptr && !activeRemoved) {
            outgoing->onDeactivate();
        }
        if (incoming != nullptr) {
            incoming->onActivate();
        }
    }
}
