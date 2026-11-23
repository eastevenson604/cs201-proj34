#ifndef SFML_COMPAT_H
#define SFML_COMPAT_H

// Thin layer over the parts of the SFML API that changed between 2.x and 3.x,
// so the GUI builds unchanged against SFML 2.6 or SFML 3.
//
// Everything else the GUI uses (sf::Color, sf::RectangleShape, sf::Clock,
// setPosition(sf::Vector2f), sf::Keyboard::Key::X, sf::Mouse::Button::Left,
// mapPixelToCoords, clear/draw/display) is the same in both versions.

#include <SFML/Config.hpp>
#include <SFML/Graphics.hpp>

#include <cstdint>
#include <string>

#if SFML_VERSION_MAJOR >= 3
#include <optional>
#endif

namespace compat {

// ---------- events ----------

struct InputEvent {
    enum Type { None, Closed, MouseMoved, MousePressed, MouseWheel, TextEntered, KeyPressed };

    Type type = None;
    sf::Vector2i position;   // pixel coords for mouse events
    bool leftButton = false; // MousePressed: was it the left button
    float wheelDelta = 0.f;  // MouseWheel: vertical scroll amount
    std::uint32_t unicode = 0;
    sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
};

// Returns false when there are no more events this frame (like pollEvent).
// Events the GUI doesn't care about come back with type == None.
inline bool pollEvent(sf::RenderWindow& window, InputEvent& out) {
    out = InputEvent();

#if SFML_VERSION_MAJOR >= 3
    const std::optional<sf::Event> ev = window.pollEvent();
    if (!ev) return false;

    if (ev->is<sf::Event::Closed>()) {
        out.type = InputEvent::Closed;
    } else if (const auto* m = ev->getIf<sf::Event::MouseMoved>()) {
        out.type = InputEvent::MouseMoved;
        out.position = m->position;
    } else if (const auto* b = ev->getIf<sf::Event::MouseButtonPressed>()) {
        out.type = InputEvent::MousePressed;
        out.position = b->position;
        out.leftButton = (b->button == sf::Mouse::Button::Left);
    } else if (const auto* w = ev->getIf<sf::Event::MouseWheelScrolled>()) {
        if (w->wheel == sf::Mouse::Wheel::Vertical) {
            out.type = InputEvent::MouseWheel;
            out.position = w->position;
            out.wheelDelta = w->delta;
        }
    } else if (const auto* t = ev->getIf<sf::Event::TextEntered>()) {
        out.type = InputEvent::TextEntered;
        out.unicode = static_cast<std::uint32_t>(t->unicode);
    } else if (const auto* k = ev->getIf<sf::Event::KeyPressed>()) {
        out.type = InputEvent::KeyPressed;
        out.key = k->code;
    }
    return true;
#else
    sf::Event ev;
    if (!window.pollEvent(ev)) return false;

    switch (ev.type) {
        case sf::Event::Closed:
            out.type = InputEvent::Closed;
            break;
        case sf::Event::MouseMoved:
            out.type = InputEvent::MouseMoved;
            out.position = {ev.mouseMove.x, ev.mouseMove.y};
            break;
        case sf::Event::MouseButtonPressed:
            out.type = InputEvent::MousePressed;
            out.position = {ev.mouseButton.x, ev.mouseButton.y};
            out.leftButton = (ev.mouseButton.button == sf::Mouse::Button::Left);
            break;
        case sf::Event::MouseWheelScrolled:
            if (ev.mouseWheelScroll.wheel == sf::Mouse::VerticalWheel) {
                out.type = InputEvent::MouseWheel;
                out.position = {ev.mouseWheelScroll.x, ev.mouseWheelScroll.y};
                out.wheelDelta = ev.mouseWheelScroll.delta;
            }
            break;
        case sf::Event::TextEntered:
            out.type = InputEvent::TextEntered;
            out.unicode = ev.text.unicode;
            break;
        case sf::Event::KeyPressed:
            out.type = InputEvent::KeyPressed;
            out.key = ev.key.code;
            break;
        default:
            break;
    }
    return true;
#endif
}

// ---------- text & fonts ----------

inline sf::Text makeText(const sf::Font& font, const std::string& s, unsigned size) {
#if SFML_VERSION_MAJOR >= 3
    return sf::Text(font, s, size);
#else
    return sf::Text(s, font, size);
#endif
}

inline float textWidth(const sf::Text& t) {
#if SFML_VERSION_MAJOR >= 3
    return t.getLocalBounds().size.x;
#else
    return t.getLocalBounds().width;
#endif
}

inline bool loadFont(sf::Font& font, const std::string& path) {
#if SFML_VERSION_MAJOR >= 3
    return font.openFromFile(path);
#else
    return font.loadFromFile(path);
#endif
}

// ---------- window ----------

inline void createWindow(sf::RenderWindow& window, unsigned w, unsigned h, const std::string& title) {
#if SFML_VERSION_MAJOR >= 3
    window.create(sf::VideoMode({w, h}), title, sf::Style::Titlebar | sf::Style::Close);
#else
    window.create(sf::VideoMode(w, h), title, sf::Style::Titlebar | sf::Style::Close);
#endif
}

}  // namespace compat

#endif
