#pragma once

#include "saved_points.hpp"

#include <chrono>
#include <map>

namespace player_teleport {

// Point names are dynamic and may repeat across maps. Use the same input
// service as FeatureHotkeys but keep bindings with their local point records.
class PointHotkeys final {
public:
    CabbirdStatusV1 Bind(const CabbirdHostApiV1* host, cabbird::sdk::Localizer& text) {
        text_ = &text;
        input_ = cabbird::plugins::Query<CabbirdInputServiceV1>(host, CABBIRD_INPUT_SERVICE_V1_ID);
        if (!input_ || !input_->snapshot || !input_->was_pressed || !input_->register_hotkey || !input_->release_hotkey)
            return cabbird::plugins::Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        return cabbird::sdk::Ok();
    }

    // Game. No point scan and no input polling on an ordinary idle frame.
    std::shared_ptr<const SavedPoint> Update(const SavedPoints& points) {
        std::scoped_lock lock(mutex_);
        if (stopped_) return {};
        Refresh(points.Snapshot());
        const auto pressed = std::exchange(pending_, {});
        if (!recording_ && !pressed.id) return {};
        CabbirdInputSnapshotV1 sample{sizeof(sample)};
        if (!cabbird::sdk::Succeeded(input_->snapshot(input_->user, &sample))) {
            CancelLocked();
            return {};
        }
        if (recording_) {
            if (sample.capture_flags & kKeyboard) captureSeen_ = true;
            else if (captureSeen_) CancelLocked();
            return {};
        }
        for (const auto& [key, slot] : slots_) {
            if (slot.handle.id == pressed.id && slot.handle.generation == pressed.generation &&
                slot.active && !(sample.capture_flags & CaptureMask(slot.point.hotkey.virtual_key)))
                return std::make_shared<const SavedPoint>(slot.point);
        }
        return {};
    }

    // Render. The row index only identifies an immediate-mode widget, never the destination.
    void Draw(const CabbirdUiServiceV1* ui, const SavedPoint& point, const std::string& id) {
        using cabbird::sdk::StringView;
        if (!ui->button || !ui->open_popup || !ui->begin_popup_modal || !ui->end_popup || !ui->close_current_popup)
            return;
        std::scoped_lock lock(mutex_);
        if (stopped_) return;
        const auto key = point.hotkey;
        const auto label = key.virtual_key ? KeyName(key) : text_->Text("points.hotkey", "Hotkey");
        float width{}, height{};
        if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
        if (ui->same_line && width >= (label.size() > 15 ? 510.f : 370.f)) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(label + "###" + id + "-key"), 0, 0)) {
            CabbirdInputSnapshotV1 sample{sizeof(sample)};
            if (cabbird::sdk::Succeeded(input_->snapshot(input_->user, &sample))) {
                pending_ = {};
                recording_ = point;
                sequence_ = sample.sequence;
                captureSeen_ = false;
                open_ = true;
                close_ = false;
                error_.reset();
            }
        }
        if (key.virtual_key) {
            if (ui->same_line && width >= 300.f) ui->same_line(ui->user, 0, 8);
            if (ui->button(ui->user, StringView(text_->Label("hotkeys.clear", "Clear", id + "-clear")), 0, 0))
                clear_ = point;
        }
        if (error_ && SamePoint(*error_, point)) {
            ui->text(ui->user, StringView(ErrorText(errorCode_)));
        } else if (key.virtual_key) {
            const auto found = slots_.find(Code(key));
            if (found != slots_.end() && (!found->second.handle.id || !SamePoint(found->second.point, point)))
                ui->text(ui->user, StringView(ErrorText(found->second.error)));
        }
    }

    void DrawCapture(const CabbirdUiServiceV1* ui, SavedPoints& points) {
        using cabbird::sdk::StringView;
        std::scoped_lock lock(mutex_);
        if (clear_) {
            const auto point = std::exchange(clear_, {});
            Assign(points, *point, {});
        }
        if (!recording_ && !close_) return;
        const auto title = text_->Label("hotkeys.listening", "Press a key", "point-hotkey-recording");
        if (std::exchange(open_, false)) ui->open_popup(ui->user, StringView(title));
        int open = 1;
        if (ui->begin_popup_modal(ui->user, StringView(title), &open, 0)) {
            struct End { const CabbirdUiServiceV1* ui; ~End() { ui->end_popup(ui->user); } } end{ui};
            if (open && recording_) {
                ui->text(ui->user, StringView(recording_->name));
                Capture(points);
            }
            if (!recording_ || !open) {
                ui->close_current_popup(ui->user);
                close_ = false;
            }
        } else if (!recording_) close_ = false;
        if (!open) recording_.reset();
    }

    void CancelCapture() {
        std::scoped_lock lock(mutex_);
        CancelLocked();
    }
    bool Stop() noexcept {
        std::scoped_lock lock(mutex_);
        stopped_ = true;
        CancelLocked();
        std::erase_if(slots_, [&](const auto& item) { return Release(item.second.handle); });
        return slots_.empty();
    }

private:
    static constexpr std::uint32_t kKeyboard = CABBIRD_INPUT_CAPTURE_V1_KEYBOARD | CABBIRD_INPUT_CAPTURE_V1_TEXT;
    static std::uint32_t CaptureMask(std::uint32_t key) {
        return key >= 4 && key <= 6 ? CABBIRD_INPUT_CAPTURE_V1_MOUSE : kKeyboard;
    }
    static std::uint32_t Code(PointKey key) { return key.virtual_key | (key.modifiers << 8); }
    struct Slot {
        SavedPoint point;
        CabbirdGenerationHandleV1 handle{};
        std::uint32_t error{};
        bool active{};
    };
    static void CABBIRD_CALL Press(void* raw, CabbirdGenerationHandleV1 handle,
                                   const CabbirdInputSnapshotV1* sample) noexcept {
        auto& self = *static_cast<PointHotkeys*>(raw);
        try {
            std::scoped_lock lock(self.mutex_);
            if (!sample || self.stopped_ || self.recording_ || sample->sequence <= self.sequence_) return;
            // The input service owns exact modifiers, UI capture policy and key conflicts.
            self.pending_ = handle;
            self.sequence_ = sample->sequence;
        } catch (...) {}
    }
    void Register(Slot& slot) {
        const auto key = slot.point.hotkey;
        const auto id = "point-hotkey." + std::to_string(Code(key));
        CabbirdHotkeySpecV1 spec{sizeof(spec), key.modifiers, key.virtual_key, 0, cabbird::sdk::StringView(id)};
        slot.error = input_->register_hotkey(input_->user, &spec, Press, this, &slot.handle).code;
    }
    bool Release(CabbirdGenerationHandleV1 handle) const {
        if (!handle.id) return true;
        const auto status = input_->release_hotkey(input_->user, handle);
        return cabbird::sdk::Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND;
    }
    void Refresh(const std::shared_ptr<const SavedPoints::List>& points) {
        using Clock = std::chrono::steady_clock;
        if (snapshot_ == points) {
            if (!retryConflicts_ || Clock::now() < *retryConflicts_) return;
            retryConflicts_.reset();
            for (auto& [key, slot] : slots_) {
                if (!slot.active || slot.error != CABBIRD_STATUS_V1_CONFLICT) continue;
                Register(slot);
                if (slot.error == CABBIRD_STATUS_V1_CONFLICT)
                    retryConflicts_ = Clock::now() + std::chrono::seconds(1);
            }
            return;
        }
        retryConflicts_.reset();
        for (auto& [key, slot] : slots_) slot.active = false;
        for (const auto& point : *points) {
            if (!point.hotkey.virtual_key) continue;
            auto [it, added] = slots_.try_emplace(Code(point.hotkey));
            auto& slot = it->second;
            if (slot.active) continue;
            slot.active = true;
            slot.point = point;
            if (added || slot.error == CABBIRD_STATUS_V1_CONFLICT) Register(slot);
            if (slot.error == CABBIRD_STATUS_V1_CONFLICT)
                retryConflicts_ = Clock::now() + std::chrono::seconds(1);
        }
        std::erase_if(slots_, [&](const auto& item) { return !item.second.active && Release(item.second.handle); });
        snapshot_ = points;
    }

    // Reserve a new chord before changing the config. A collision leaves the
    // old shortcut live, including when the owner is a different plugin.
    void Assign(SavedPoints& points, const SavedPoint& point, PointKey key) {
        error_.reset();
        Refresh(points.Snapshot());
        if (key.virtual_key) {
            auto [it, added] = slots_.try_emplace(Code(key));
            auto& slot = it->second;
            if (!added && !SamePoint(slot.point, point)) {
                error_ = point;
                errorCode_ = CABBIRD_STATUS_V1_CONFLICT;
                return;
            }
            if (slot.handle.id) return;
            slot.point = point;
            slot.point.hotkey = key;
            Register(slot);
            if (!slot.handle.id) {
                error_ = point;
                errorCode_ = slot.error;
                if (added) slots_.erase(it);
                return;
            }
            slot.active = true;
        }
        try {
            if (points.SetHotkey(point, key)) {
                Refresh(points.Snapshot());
                return;
            }
        } catch (...) {}
        error_ = point;
        errorCode_ = CABBIRD_STATUS_V1_FAILED;
        const auto slot = slots_.find(Code(key));
        if (slot != slots_.end() && Release(slot->second.handle)) slots_.erase(slot);
    }
    void CancelLocked() {
        if (recording_) close_ = true;
        recording_.reset();
        open_ = false;
    }
    void Capture(SavedPoints& points) {
        CabbirdInputSnapshotV1 sample{sizeof(sample)};
        if (!cabbird::sdk::Succeeded(input_->snapshot(input_->user, &sample)) || sample.sequence == sequence_) return;
        for (std::uint32_t vk = 4; vk <= 254; ++vk) {
            if (!(sample.capture_flags & CaptureMask(vk))) continue;
            const bool clear = vk == 8 || vk == 0x2e;
            const PointKey binding = clear ? PointKey{} : PointKey{vk, sample.modifiers};
            if (vk != 0x1b && !cabbird::plugins::FeatureHotkeys::ValidBinding(binding, false)) continue;
            int pressed{};
            if (!cabbird::sdk::Succeeded(input_->was_pressed(input_->user, vk, &pressed)) || !pressed) continue;
            CabbirdInputSnapshotV1 confirmed{sizeof(confirmed)};
            if (!cabbird::sdk::Succeeded(input_->snapshot(input_->user, &confirmed)) || confirmed.sequence != sample.sequence)
                return;
            sequence_ = sample.sequence;
            if (vk != 0x1b) Assign(points, *recording_, binding);
            CancelLocked();
            return;
        }
        sequence_ = sample.sequence;
    }
    std::string ErrorText(std::uint32_t code) const {
        if (code == CABBIRD_STATUS_V1_FAILED) return text_->Text("points.hotkey-save", "Could not save the hotkey");
        if (code == CABBIRD_STATUS_V1_CONFLICT || !code)
            return text_->Text("points.hotkey-conflict", "Hotkey already in use, choose another");
        return text_->Text("hotkeys.unavailable", "Choose another hotkey binding");
    }
public:
    std::string KeyName(PointKey binding) const {
        std::string label;
        if (binding.modifiers & CABBIRD_INPUT_MODIFIER_V1_CONTROL) label += text_->Text("hotkeys.control", "Ctrl") + "+";
        if (binding.modifiers & CABBIRD_INPUT_MODIFIER_V1_SHIFT) label += text_->Text("hotkeys.shift", "Shift") + "+";
        if (binding.modifiers & CABBIRD_INPUT_MODIFIER_V1_ALT) label += text_->Text("hotkeys.alt", "Alt") + "+";
        if (binding.modifiers & CABBIRD_INPUT_MODIFIER_V1_SUPER) label += text_->Text("hotkeys.super", "Win") + "+";
        const auto vk = binding.virtual_key;
        if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return label + static_cast<char>(vk);
        if (vk >= 0x70 && vk <= 0x87) return label + "F" + std::to_string(vk - 0x70 + 1);
        const bool mouse = vk >= 4 && vk <= 6;
        const auto number = std::to_string(mouse ? vk - 1 : vk);
        const std::string_view args[]{number};
        return label + (mouse ? text_->Format("hotkeys.mouse", "Mouse {0}", args)
                              : text_->Format("hotkeys.key-code", "Key {0}", args));
    }

private:
    cabbird::sdk::Localizer* text_{};
    const CabbirdInputServiceV1* input_{};
    std::mutex mutex_;
    std::shared_ptr<const SavedPoints::List> snapshot_;
    std::optional<std::chrono::steady_clock::time_point> retryConflicts_;
    std::map<std::uint32_t, Slot> slots_;
    CabbirdGenerationHandleV1 pending_{};
    std::optional<SavedPoint> recording_, clear_, error_;
    std::uint32_t errorCode_{};
    std::uint64_t sequence_{};
    bool stopped_{}, open_{}, close_{}, captureSeen_{};
};
} // namespace player_teleport
