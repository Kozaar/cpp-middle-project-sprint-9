#include <exception>
#include <gtest/gtest.h>
#include <memory>

#include "mandelbrot_sender.hpp"
#include "sfml_display_sender.hpp"
#include "sfml_events_handler.hpp"
#include "types_sfml.hpp"

struct TestResult {
    bool valueSetted_;
    bool stopSetted_;
    bool exception_;
    FrameBuffer *value_;

    TestResult() : valueSetted_(false), stopSetted_(false), exception_(nullptr) {}
};

struct TestReceiver {
    using receiver_concept = ex::receiver_t;

    TestResult *state_;

    void set_value(FrameBuffer *value) noexcept {
        state_->valueSetted_ = true;
        state_->value_ = value;
    }

    template <typename... Values>
    void set_value(Values &&...values) noexcept {
        state_->valueSetted_ = true;
    }

    void set_error(const std::exception_ptr &e) noexcept { state_->exception_ = true; }

    void set_stopped() noexcept { state_->stopSetted_ = true; }
};

class SenderUnitTests : public ::testing::Test {
protected:
    void SetUp() override {
        sfmlState = std::make_unique<SfmlState>(
            RenderSettings{.width = 800, .height = 600, .max_iterations = 100, .escape_radius = 2.0});
    }

    std::unique_ptr<SfmlState> sfmlState;
};

TEST_F(SenderUnitTests, MandelbrotComputeSenderTest) {
    auto sender = ex::just(&sfmlState->fb) |
                  mandelbrot::MakeComputeSender(sfmlState->render_settings, sfmlState->app_state.viewport);

    TestResult state;
    auto op = ex::connect(std::move(sender), TestReceiver{&state});

    ex::start(op);

    ASSERT_TRUE(state.valueSetted_);
    ASSERT_FALSE(state.stopSetted_);
    ASSERT_FALSE(state.exception_);
    ASSERT_EQ(state.value_, &sfmlState->fb);

    bool hasNonZeroPixel = false;
    for (size_t i = 0; i < sfmlState->fb.rgba.size(); i += 4) {
        if (sfmlState->fb.rgba[i] != 0 || sfmlState->fb.rgba[i + 1] != 0 || sfmlState->fb.rgba[i + 2] != 0) {
            hasNonZeroPixel = true;
            break;
        }
    }
    ASSERT_TRUE(hasNonZeroPixel);
}

TEST_F(SenderUnitTests, SfmlDisplaySenderTest) {
    sfmlState->app_state.need_rerender = true;

    auto sender = ex::just(&sfmlState->fb) | render::MakeSfmlDisplaySender(*sfmlState);

    TestResult state;
    auto op = ex::connect(sender, TestReceiver{&state});
    ex::start(op);
    ASSERT_TRUE(state.valueSetted_);
    ASSERT_FALSE(state.stopSetted_);
    ASSERT_FALSE(state.exception_);
    ASSERT_FALSE(sfmlState->app_state.need_rerender);
}

TEST_F(SenderUnitTests, SfmlEventHandlerTest) {
    sfmlState->app_state.need_rerender = false;
    auto sender = SfmlEventHandler(sfmlState->window, sfmlState->render_settings, sfmlState->app_state);

    TestResult state;
    auto op = ex::connect(sender, TestReceiver{&state});
    ex::start(op);

    ASSERT_TRUE(state.valueSetted_);
    ASSERT_FALSE(state.stopSetted_);
    ASSERT_FALSE(state.exception_);
    // app_state не должен меняться без событий HandleEvents
    ASSERT_FALSE(sfmlState->app_state.need_rerender);
    ASSERT_FALSE(sfmlState->app_state.should_exit);
    ASSERT_FALSE(sfmlState->app_state.auto_zoom_enabled);
}

TEST_F(SenderUnitTests, SfmlEventHandlerExitTest) {
    sfmlState->app_state.should_exit = true;
    auto sender = SfmlEventHandler(sfmlState->window, sfmlState->render_settings, sfmlState->app_state);

    TestResult state;
    auto op = ex::connect(sender, TestReceiver{&state});
    ex::start(op);

    ASSERT_FALSE(state.valueSetted_);
    ASSERT_TRUE(state.stopSetted_);
    ASSERT_FALSE(state.exception_);
}

TEST_F(SenderUnitTests, ComputeAndDisplayTest) {
    sfmlState->app_state.need_rerender = true;

    auto sender = ex::just(&sfmlState->fb) |
                  mandelbrot::MakeComputeSender(sfmlState->render_settings, sfmlState->app_state.viewport) |
                  render::MakeSfmlDisplaySender(*sfmlState);

    TestResult state;
    auto op = ex::connect(sender, TestReceiver{&state});
    ex::start(op);

    EXPECT_TRUE(state.valueSetted_);
    EXPECT_FALSE(state.stopSetted_);
    EXPECT_FALSE(state.exception_);
    EXPECT_FALSE(sfmlState->app_state.need_rerender);
}