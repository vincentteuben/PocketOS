#include "pocketos/gui.h"

#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdio.h>
#include <string.h>
#endif

namespace pocketos {
namespace {

void fit_label(PocketOSAppContext& context, const char* text,
               PocketOSTextSize size,
               int max_width, char* output, size_t output_size) {
    snprintf(output, output_size, "%s", text ? text : "");
    if (max_width <= 0) {
        output[0] = 0;
        return;
    }
    if (context.text_width(output, size) <= max_width) return;

    constexpr const char* ELLIPSIS = "...";
    const int ellipsis_width = context.text_width(ELLIPSIS, size);
    size_t length = strlen(output);
    while (length > 0) {
        output[--length] = 0;
        if (context.text_width(output, size) + ellipsis_width <= max_width) {
            strncat(output, ELLIPSIS, output_size - strlen(output) - 1);
            return;
        }
    }
    output[0] = 0;
}

} // namespace

bool PocketGUIContainer::add_child(PocketGUIObject& object, int x_padding,
                                   int y_padding, PocketGUIAlign align) {
    if (child_count_ >= MAX_CHILDREN) return false;
    children_[child_count_++] = {&object, x_padding, y_padding, align};
    return true;
}

void PocketGUIContainer::layout() {
    for (int i = 0; i < child_count_; ++i) {
        Child& child = children_[i];
        PocketGUIRect rect = child.object->bounds();
        switch (child.align) {
            case PocketGUIAlign::NorthWest:
                rect.x = bounds_.x + child.x_padding;
                rect.y = bounds_.y + child.y_padding;
                break;
            case PocketGUIAlign::North:
                rect.x = bounds_.x + (bounds_.w - rect.w) / 2;
                rect.y = bounds_.y + child.y_padding;
                break;
            case PocketGUIAlign::NorthEast:
                rect.x = bounds_.x + bounds_.w - rect.w - child.x_padding;
                rect.y = bounds_.y + child.y_padding;
                break;
            case PocketGUIAlign::West:
                rect.x = bounds_.x + child.x_padding;
                rect.y = bounds_.y + (bounds_.h - rect.h) / 2;
                break;
            case PocketGUIAlign::Center:
                rect.x = bounds_.x + (bounds_.w - rect.w) / 2;
                rect.y = bounds_.y + (bounds_.h - rect.h) / 2;
                break;
            case PocketGUIAlign::East:
                rect.x = bounds_.x + bounds_.w - rect.w - child.x_padding;
                rect.y = bounds_.y + (bounds_.h - rect.h) / 2;
                break;
            case PocketGUIAlign::SouthWest:
                rect.x = bounds_.x + child.x_padding;
                rect.y = bounds_.y + bounds_.h - rect.h - child.y_padding;
                break;
            case PocketGUIAlign::South:
                rect.x = bounds_.x + (bounds_.w - rect.w) / 2;
                rect.y = bounds_.y + bounds_.h - rect.h - child.y_padding;
                break;
            case PocketGUIAlign::SouthEast:
                rect.x = bounds_.x + bounds_.w - rect.w - child.x_padding;
                rect.y = bounds_.y + bounds_.h - rect.h - child.y_padding;
                break;
        }
        child.object->set_bounds(rect);
    }
}

void PocketGUIContainer::render(PocketOSAppContext& context) {
    if (!visible_) return;
    layout();
    for (int i = 0; i < child_count_; ++i) {
        if (children_[i].object->visible()) children_[i].object->render(context);
    }
}

bool PocketGUIContainer::event(PocketOSAppContext& context,
                               const PocketOSEvent& event) {
    if (!visible_) return false;
    layout();
    for (int i = child_count_ - 1; i >= 0; --i) {
        if (children_[i].object->visible() &&
            children_[i].object->event(context, event)) return true;
    }
    return false;
}

void PocketGUILabel::render(PocketOSAppContext& context) {
    if (!visible_ || !text_) return;
    char fitted[64];
    fit_label(context, text_, size_, bounds_.w, fitted, sizeof(fitted));
    int x = bounds_.x;
    const int width = context.text_width(fitted, size_);
    if (align_ == PocketGUITextAlign::Center) x += (bounds_.w - width) / 2;
    if (align_ == PocketGUITextAlign::Right) x += bounds_.w - width;
    context.text(x, bounds_.y + (bounds_.h - context.text_height(size_)) / 2,
                 size_, color_, fitted);
}

void PocketGUIButton::render(PocketOSAppContext& context) {
    if (!visible_) return;
    context.gui_button(bounds_.x, bounds_.y, bounds_.w, bounds_.h,
                       label_ ? label_ : "", false, selected_);
}

bool PocketGUIButton::event(PocketOSAppContext& context,
                            const PocketOSEvent& event) {
    if (!visible_ || event.type != PocketOSEventType::Tap ||
        !bounds_.contains(event.x, event.y)) return false;
    if (action_) action_(context, user_);
    return true;
}

void PocketGUIToggle::render(PocketOSAppContext& context) {
    if (!visible_) return;
    context.gui_toggle(bounds_.x, bounds_.y, bounds_.w, value_);
}

bool PocketGUIToggle::event(PocketOSAppContext& context,
                            const PocketOSEvent& event) {
    if (!visible_ || event.type != PocketOSEventType::Tap ||
        !bounds_.contains(event.x, event.y)) return false;
    value_ = !value_;
    if (changed_) changed_(context, value_ ? 1.0f : 0.0f, user_);
    return true;
}

PocketGUIRect PocketGUIChoice::option_bounds(int index) const {
    const int count = option_count_ > 0 ? option_count_ : 1;
    int gap = 8;
    if (count > 1 && bounds_.w < count + gap * (count - 1)) {
        gap = (bounds_.w - count) / (count - 1);
        if (gap < 0) gap = 0;
    }
    int content_width = bounds_.w - gap * (count - 1);
    if (content_width < 0) content_width = 0;
    const int left = bounds_.x + content_width * index / count + gap * index;
    const int right = bounds_.x + content_width * (index + 1) / count +
                      gap * index;
    return {left, bounds_.y, right - left, bounds_.h};
}

void PocketGUIChoice::render(PocketOSAppContext& context) {
    if (!visible_ || !options_ || option_count_ <= 0) return;
    if (selected_ < 0) selected_ = 0;
    if (selected_ >= option_count_) selected_ = option_count_ - 1;
    for (int i = 0; i < option_count_; ++i) {
        const PocketGUIRect option = option_bounds(i);
        context.gui_button(option.x, option.y, option.w, option.h,
                           options_[i] ? options_[i] : "", false,
                           i == selected_);
    }
}

bool PocketGUIChoice::event(PocketOSAppContext& context,
                            const PocketOSEvent& event) {
    if (!visible_ || !options_ || option_count_ <= 0 ||
        event.type != PocketOSEventType::Tap ||
        !bounds_.contains(event.x, event.y)) return false;
    for (int i = 0; i < option_count_; ++i) {
        if (!option_bounds(i).contains(event.x, event.y)) continue;
        selected_ = i;
        if (changed_) changed_(context, static_cast<float>(i), user_);
        context.invalidate();
        return true;
    }
    return false;
}

float PocketGUISlider::normalized() const {
    const float range = maximum_ - minimum_;
    if (range <= 0.0f) return 0.0f;
    const float value = (value_ - minimum_) / range;
    return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

float PocketGUISlider::value_from_x(int x) const {
    constexpr int TRACK_INSET = 42;
    const int usable = bounds_.w > TRACK_INSET * 2
        ? bounds_.w - TRACK_INSET * 2 : 1;
    float ratio = (x - bounds_.x - TRACK_INSET) /
                  static_cast<float>(usable);
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    float value = minimum_ + ratio * (maximum_ - minimum_);
    if (step_ > 0.0f) value = minimum_ + roundf((value - minimum_) / step_) * step_;
    if (value < minimum_) value = minimum_;
    if (value > maximum_) value = maximum_;
    return value;
}

void PocketGUISlider::render(PocketOSAppContext& context) {
    if (!visible_) return;
    constexpr int TRACK_INSET = 42;
    const uint16_t track = context.theme_color(PocketOSThemeColor::Surface);
    const uint16_t accent = context.theme_color(PocketOSThemeColor::AccentBright);
    const int track_x = bounds_.x + TRACK_INSET;
    const int track_w = bounds_.w > TRACK_INSET * 2
        ? bounds_.w - TRACK_INSET * 2 : 1;
    const int track_y = bounds_.y + (bounds_.h - 20) / 2;
    const int filled = static_cast<int>(track_w * normalized());
    context.fill_rect(track_x, track_y, track_w, 20, 10, track);
    if (filled > 0) context.fill_rect(track_x, track_y, filled, 20, 10, accent);

    const int bubble_w = 84;
    const int bubble_h = 40;
    const int bubble_x = track_x + filled - bubble_w / 2;
    const int clamped_x = bubble_x < bounds_.x ? bounds_.x
        : (bubble_x + bubble_w > bounds_.x + bounds_.w
               ? bounds_.x + bounds_.w - bubble_w : bubble_x);
    const int bubble_y = bounds_.y + (bounds_.h - bubble_h) / 2;
    context.fill_rect(clamped_x, bubble_y, bubble_w, bubble_h,
                      bubble_h / 2, accent);
    char value[12];
    snprintf(value, sizeof(value), "%.0f%%", value_);
    context.text(clamped_x + (bubble_w - context.text_width(
                     value, PocketOSTextSize::Small)) / 2,
                 bubble_y + (bubble_h - context.text_height(
                     PocketOSTextSize::Small)) / 2,
                 PocketOSTextSize::Small,
                 context.rgb565(255, 255, 255), value);
}

bool PocketGUISlider::event(PocketOSAppContext& context,
                            const PocketOSEvent& event) {
    const bool pointer_release = event.type == PocketOSEventType::Tap ||
        event.type == PocketOSEventType::SwipeLeft ||
        event.type == PocketOSEventType::SwipeRight;
    if (!visible_ || !pointer_release || !bounds_.contains(event.x, event.y)) return false;
    value_ = value_from_x(event.x);
    if (changed_) changed_(context, value_, user_);
    return true;
}

} // namespace pocketos
