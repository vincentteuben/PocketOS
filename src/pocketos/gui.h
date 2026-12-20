#pragma once

#include "pocketos/app.h"

namespace pocketos {

struct PocketGUIRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool contains(int px, int py) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};

enum class PocketGUIAlign : uint8_t {
    NorthWest, North, NorthEast,
    West, Center, East,
    SouthWest, South, SouthEast
};

enum class PocketGUITextAlign : uint8_t { Left, Center, Right };

class PocketGUIObject {
public:
    explicit PocketGUIObject(PocketGUIRect bounds = {}): bounds_(bounds) {}
    virtual ~PocketGUIObject() = default;

    virtual void render(PocketOSAppContext& context) = 0;
    virtual bool event(PocketOSAppContext&, const PocketOSEvent&) { return false; }

    void set_bounds(PocketGUIRect bounds) { bounds_ = bounds; }
    PocketGUIRect bounds() const { return bounds_; }
    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

protected:
    PocketGUIRect bounds_;
    bool visible_ = true;
};

class PocketGUIContainer final : public PocketGUIObject {
public:
    static constexpr int MAX_CHILDREN = 12;
    explicit PocketGUIContainer(PocketGUIRect bounds = {}): PocketGUIObject(bounds) {}

    bool add_child(PocketGUIObject& object, int x_padding = 0,
                   int y_padding = 0,
                   PocketGUIAlign align = PocketGUIAlign::Center);
    void layout();
    void render(PocketOSAppContext& context) override;
    bool event(PocketOSAppContext& context, const PocketOSEvent& event) override;
    int child_count() const { return child_count_; }

private:
    struct Child {
        PocketGUIObject* object = nullptr;
        int x_padding = 0;
        int y_padding = 0;
        PocketGUIAlign align = PocketGUIAlign::Center;
    };

    Child children_[MAX_CHILDREN] = {};
    int child_count_ = 0;
};

class PocketGUILabel final : public PocketGUIObject {
public:
    PocketGUILabel(PocketGUIRect bounds, const char* text,
                   PocketOSTextSize size,
                   uint16_t color,
                   PocketGUITextAlign align = PocketGUITextAlign::Left)
        : PocketGUIObject(bounds), text_(text), size_(size), color_(color),
          align_(align) {}

    void render(PocketOSAppContext& context) override;
    void set_text(const char* text) { text_ = text; }

private:
    const char* text_ = nullptr;
    PocketOSTextSize size_ = PocketOSTextSize::Normal;
    uint16_t color_ = 0;
    PocketGUITextAlign align_ = PocketGUITextAlign::Left;
};

using PocketGUIActionFn = void (*)(PocketOSAppContext&, void* user);
using PocketGUIValueFn = void (*)(PocketOSAppContext&, float value, void* user);

class PocketGUIButton final : public PocketGUIObject {
public:
    PocketGUIButton(PocketGUIRect bounds, const char* label,
                    PocketGUIActionFn action = nullptr, void* user = nullptr)
        : PocketGUIObject(bounds), label_(label), action_(action), user_(user) {}

    void render(PocketOSAppContext& context) override;
    bool event(PocketOSAppContext& context, const PocketOSEvent& event) override;
    void set_selected(bool selected) { selected_ = selected; }

private:
    const char* label_ = nullptr;
    PocketGUIActionFn action_ = nullptr;
    void* user_ = nullptr;
    bool selected_ = false;
};

class PocketGUIToggle final : public PocketGUIObject {
public:
    PocketGUIToggle(PocketGUIRect bounds, bool value,
                    PocketGUIValueFn changed = nullptr, void* user = nullptr)
        : PocketGUIObject(bounds), value_(value), changed_(changed), user_(user) {}

    void render(PocketOSAppContext& context) override;
    bool event(PocketOSAppContext& context, const PocketOSEvent& event) override;
    bool value() const { return value_; }

private:
    bool value_ = false;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
};

class PocketGUIChoice final : public PocketGUIObject {
public:
    static constexpr int MAX_OPTIONS = 6;
    PocketGUIChoice(PocketGUIRect bounds, const char* const* options,
                    int option_count, int selected,
                    PocketGUIValueFn changed = nullptr, void* user = nullptr)
        : PocketGUIObject(bounds), options_(options),
          option_count_(option_count > MAX_OPTIONS ? MAX_OPTIONS : option_count),
          selected_(selected),
          changed_(changed), user_(user) {}

    void render(PocketOSAppContext& context) override;
    bool event(PocketOSAppContext& context, const PocketOSEvent& event) override;
    int selected() const { return selected_; }

private:
    PocketGUIRect option_bounds(int index) const;

    const char* const* options_ = nullptr;
    int option_count_ = 0;
    int selected_ = 0;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
};

class PocketGUISlider final : public PocketGUIObject {
public:
    PocketGUISlider(PocketGUIRect bounds, float value, float minimum,
                    float maximum, float step,
                    PocketGUIValueFn changed = nullptr, void* user = nullptr)
        : PocketGUIObject(bounds), value_(value), minimum_(minimum),
          maximum_(maximum), step_(step), changed_(changed), user_(user) {}

    void render(PocketOSAppContext& context) override;
    bool event(PocketOSAppContext& context, const PocketOSEvent& event) override;
    float value() const { return value_; }

private:
    float normalized() const;
    float value_from_x(int x) const;

    float value_ = 0.0f;
    float minimum_ = 0.0f;
    float maximum_ = 1.0f;
    float step_ = 0.0f;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
};

} // namespace pocketos
