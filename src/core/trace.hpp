#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace input_trace {
enum class State { waiting, live, paused, unavailable };
struct Sample {
    double time{};
    float throttle{}, brake{};
    bool connected{};
    std::uint32_t flat_segments{}; // Set on the first sample of each uninterrupted held input.
};
struct Point { double x{}, y{}; };

// Call from one owner thread. Copy the whole object under an explicit handoff
// protocol before reading it on a different thread; this class is not synchronized.
template<std::size_t Capacity = 8192> class Trace {
    static_assert(Capacity > 1 && Capacity <= UINT32_MAX);
public:
    explicit Trace(double history = 5) { set_history(history); }
    void set_history(double seconds) {
        history_ = std::isfinite(seconds) ? std::clamp(seconds, 2., 15.) : 5;
        evict();
    }
    void clear() {
        head_ = count_ = 0;
        state_ = State::waiting;
        clock_ = 0;
    }
    // The adapter must establish freshness. Never call this just because a
    // render callback fired, or use input-value changes as a freshness signal.
    bool append(double time, float throttle, float brake) {
        if (state_ == State::paused) return false;
        if (!std::isfinite(time) || time < 0 || !valid(throttle) || !valid(brake)) {
            unavailable();
            return false;
        }
        if (count_ && time < clock_) clear(); // rewind/restart
        if (count_ && time == clock_) return false; // duplicate source timestamp
        // A long source interval is a break, even if its latest value is valid.
        const bool join = state_ == State::live && time - clock_ <= 0.5;
        clock_ = time;
        if (count_ == Capacity) pop_front();
        const auto tail = (head_ + count_) % Capacity;
        const auto& previous = data_[(tail + Capacity - 1) % Capacity];
        if (join && previous.throttle == throttle && previous.brake == brake)
            ++data_[flat_start_].flat_segments;
        else
            flat_start_ = tail;
        data_[tail] = {time, throttle, brake, join};
        ++count_;
        state_ = State::live;
        evict();
        return true;
    }
    void unavailable() { state_ = State::unavailable; }
    // Pause must come from a verified source signal. Silence alone is not pause.
    void pause() { if (state_ == State::live) state_ = State::paused; }
    void resume() { if (state_ == State::paused) state_ = State::waiting; }
    State state() const { return state_; }
    std::size_t size() const { return count_; }
    double time() const { return clock_; }
    double history() const { return history_; }
    const Sample& operator[](std::size_t index) const { return data_[(head_ + index) % Capacity]; }
    template<class Draw>
    void for_each_segment(Draw draw) const {
        for (std::size_t i = 1; i < count_; ++i) {
            const auto& from = (*this)[i-1];
            if (from.flat_segments > 1) i += from.flat_segments - 1;
            const auto& to = (*this)[i];
            if (to.connected) draw(from, to);
        }
    }
    const Sample* latest() const { return state_ == State::live && count_ ? &(*this)[count_ - 1] : nullptr; }
    // Coordinates are relative to the graph. All retained samples lie within
    // its time range; the caller supplies a finite positive viewport.
    Point point(const Sample& sample, bool brake, double width, double height) const {
        return {width * (1 - (clock_ - sample.time) / history_),
                height * (1 - (brake ? sample.brake : sample.throttle))};
    }
private:
    static bool valid(float value) { return std::isfinite(value) && value >= 0 && value <= 1; }
    void pop_front() {
        const auto remaining = data_[head_].flat_segments;
        const auto next = (head_ + 1) % Capacity;
        if (remaining) data_[next].flat_segments = remaining - 1;
        if (flat_start_ == head_) flat_start_ = next;
        head_ = next;
        --count_;
    }
    void evict() {
        while (count_ && (*this)[0].time < clock_ - history_) pop_front();
        if (count_) data_[head_].connected = false;
    }
    std::array<Sample, Capacity> data_{};
    std::size_t head_{}, count_{}, flat_start_{};
    State state_{State::waiting};
    double history_{5}, clock_{};
};
}
