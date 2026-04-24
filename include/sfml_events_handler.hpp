#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>
#include <exception>
#include <stdexec/__detail/__execution_fwd.hpp>
#include <stdexec/execution.hpp>

#include "types_core.hpp"

class SfmlEventHandler {
public:
    using sender_concept = stdexec::sender_t;

    template <typename Receiver>
    struct OperationState {
        Receiver receiver_;
        sf::RenderWindow &window_;
        RenderSettings render_settings_;
        AppState &state_;

        static constexpr float ZOOM_INTERVAL_MS = 100.0f;

        template <typename R>
        explicit OperationState(R &&r, sf::RenderWindow &window, RenderSettings render_settings, AppState &state)
            : receiver_{std::forward<R>(r)}, window_{window}, render_settings_{render_settings}, state_{state} {}

        void start() noexcept {
            try {
                HandleEvents();
                if (state_.should_exit) {
                    stdexec::set_stopped(std::move(receiver_));
                    return;
                }
                HandleAutoZoom();
                stdexec::set_value(std::move(receiver_));
            } catch (...) {
                stdexec::set_error(std::move(receiver_), std::current_exception());
            }
        }

    private:
        void HandleEvents() {
            sf::Event event;
            while (window_.pollEvent(event)) {
                switch (event.type) {
                case sf::Event::Closed:
                    state_.should_exit = true;
                    break;

                case sf::Event::MouseButtonPressed:
                    HandleMousePress(event.mouseButton);
                    break;

                case sf::Event::MouseButtonReleased:
                    HandleMouseRelease(event.mouseButton);
                    break;

                case sf::Event::KeyPressed:
                    HandleKeyPress(event.key);
                    break;

                default:
                    break;
                }
            }
        }

        void HandleKeyPress(const sf::Event::KeyEvent &key) {
            if (key.code == sf::Keyboard::X) {
                state_.auto_zoom_enabled = !state_.auto_zoom_enabled;
                state_.need_rerender = true;
            } else if (key.code == sf::Keyboard::C) {
                state_.viewport = AppState::INITIAL_VIEWPORT;
                state_.auto_zoom_enabled = false;
                state_.need_rerender = true;
            }
        }

        void HandleMousePress(const sf::Event::MouseButtonEvent &mouse) {
            if (mouse.button == sf::Mouse::Left) {
                state_.left_mouse_pressed = true;
            } else if (mouse.button == sf::Mouse::Right) {
                state_.right_mouse_pressed = true;
            } else {
                return;
            }

            if (state_.zoom_clock.getElapsedTime().asMilliseconds() >= ZOOM_INTERVAL_MS) {
                ZoomToPoint(mouse.x, mouse.y, mouse.button == sf::Mouse::Left);
                state_.zoom_clock.restart();
            }
        }

        void HandleMouseRelease(const sf::Event::MouseButtonEvent &mouse) {
            if (mouse.button == sf::Mouse::Left) {
                state_.left_mouse_pressed = false;
            } else if (mouse.button == sf::Mouse::Right) {
                state_.right_mouse_pressed = false;
            }
        }

        void HandleAutoZoom() {
            if (!state_.auto_zoom_enabled) {
                return;
            }

            if (state_.zoom_clock.getElapsedTime().asMilliseconds() < ZOOM_INTERVAL_MS) {
                return;
            }

            const int x =
                static_cast<int>(((AppState::AUTO_ZOOM_TARGET_X - state_.viewport.x_min) / state_.viewport.width()) *
                                 render_settings_.width);
            const int y =
                static_cast<int>(((AppState::AUTO_ZOOM_TARGET_Y - state_.viewport.y_min) / state_.viewport.height()) *
                                 render_settings_.height);

            ZoomToPoint(x, y, true);
        }

        void ZoomToPoint(int pixel_x, int pixel_y, bool zoom_in, double factor = 0.8) {
            const double target_x = state_.viewport.x_min +
                                    (static_cast<double>(pixel_x) / render_settings_.width) * state_.viewport.width();
            const double target_y = state_.viewport.y_min +
                                    (static_cast<double>(pixel_y) / render_settings_.height) * state_.viewport.height();

            const double zoom_factor = zoom_in ? factor : (1.0 / factor);
            const double new_width = state_.viewport.width() * zoom_factor;
            const double new_height = state_.viewport.height() * zoom_factor;

            state_.viewport.x_min = target_x - new_width / 2.0;
            state_.viewport.x_max = target_x + new_width / 2.0;
            state_.viewport.y_min = target_y - new_height / 2.0;
            state_.viewport.y_max = target_y + new_height / 2.0;

            state_.need_rerender = true;
        }
    };

    sf::RenderWindow &window_;
    RenderSettings render_settings_;
    AppState &state_;

    SfmlEventHandler(sf::RenderWindow &window, RenderSettings render_settings, AppState &state)
        : window_{window}, render_settings_{render_settings}, state_{state} {}

    template <typename Receiver>
    auto connect(Receiver &&receiver) const {
        return OperationState<std::decay_t<Receiver>>(std::forward<Receiver>(receiver), window_, render_settings_,
                                                      state_);
    }

    template <typename Env>
    auto get_completion_signatures(Env &&) const {
        return stdexec::completion_signatures<stdexec::set_value_t(), stdexec::set_stopped_t(),
                                              stdexec::set_error_t(std::exception_ptr)>{};
    }
};
