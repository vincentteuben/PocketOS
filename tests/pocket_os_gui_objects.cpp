#include "test.h"
#include "fixture.h"
#include "pocketos/gui.h"

namespace {

class GUIProbe final : public pocketos::PocketGUIObject {
public:
    explicit GUIProbe(pocketos::PocketGUIRect bounds)
        : PocketGUIObject(bounds) {}

    void render(PocketOSAppContext& context) override {
        ++renders;
        context.pixel(bounds_.x, bounds_.y, 0xFFFF);
    }

    int renders = 0;
};

void capture_gui_value(PocketOSAppContext&, float value, void* user) {
    *static_cast<float*>(user) = value;
}

} // namespace

TEST(GUIObjects_ContainerAlignsAndRendersChildren) {
    TestPlatformState platform;
    auto os = make_os(platform);
    PocketOSAppContext context(os.get(), "VIDEO");
    pocketos::PocketGUIContainer root({10, 20, 100, 80});
    GUIProbe child({0, 0, 20, 10});
    EXPECT_TRUE(root.add_child(child, 5, 6,
                               pocketos::PocketGUIAlign::NorthEast));
    os->state_->graphics.begin_frame();
    root.render(context);
    const auto bounds = child.bounds();
    EXPECT_EQ(bounds.x, 85);
    EXPECT_EQ(bounds.y, 26);
    EXPECT_EQ(child.renders, 1);
    EXPECT_TRUE(os->state_->graphics.damage().valid);
}

TEST(GUIObjects_ToggleAndSliderDispatchValues) {
    TestPlatformState platform;
    auto os = make_os(platform);
    PocketOSAppContext context(os.get(), "VIDEO");
    float captured = -1.0f;

    pocketos::PocketGUIToggle toggle({10, 10, 94, 36}, false,
                                     capture_gui_value, &captured);
    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 20;
    tap.y = 20;
    EXPECT_TRUE(toggle.event(context, tap));
    EXPECT_TRUE(toggle.value());
    EXPECT_EQ(static_cast<int>(captured), 1);

    pocketos::PocketGUISlider slider({10, 60, 200, 52}, 50.0f,
                                     5.0f, 100.0f, 5.0f,
                                     capture_gui_value, &captured);
    tap.x = 209;
    tap.y = 80;
    EXPECT_TRUE(slider.event(context, tap));
    EXPECT_EQ(static_cast<int>(captured), 100);
}

TEST(GUIObjects_ChoiceRendersAndSelectsAnOption) {
    TestPlatformState platform;
    auto os = make_os(platform);
    PocketOSAppContext context(os.get(), "ANIMATION");
    float captured = -1.0f;
    constexpr const char* OPTIONS[] = {"DIRECT", "SMOOTH", "NONE"};
    pocketos::PocketGUIChoice choice({18, 80, 332, 56}, OPTIONS, 3, 0,
                                     capture_gui_value, &captured);

    os->state_->graphics.begin_frame();
    choice.render(context);
    EXPECT_TRUE(os->state_->graphics.damage().valid);

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 184;
    tap.y = 108;
    EXPECT_TRUE(choice.event(context, tap));
    EXPECT_EQ(choice.selected(), 1);
    EXPECT_EQ(static_cast<int>(captured), 1);
}
