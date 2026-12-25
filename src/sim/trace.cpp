// The trace: it starts, moves to the player, and finds them.
#include "sim/mission.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>

namespace no_route_home::sim {

namespace {

constexpr std::int64_t first_speed = 2;

// A `wait` does not go on when only this time is left.
constexpr std::chrono::seconds last_seconds{15};

} // namespace

void Simulation::make_traces() {
    for (const Computer& computer : mission_.others) {
        const std::chrono::milliseconds length = computer.trace.length;
        traces_.push_back({
            .computer = &computer,
            .delay_left = computer.trace.start_delay,
            .speed = first_speed,
            .length = length.count() * first_speed,
        });
    }
}

bool Simulation::move_trace(Trace& trace) {
    if (!trace.cause) {
        trace.delay_left -= step_length;
        if (trace.delay_left > std::chrono::milliseconds{0}) {
            return false;
        }
        start_trace(trace, TraceCause::time);
        return true;
    }
    trace.way_left =
        std::max<std::int64_t>(trace.way_left - (trace.speed * step_length.count()), 0);
    if (trace.way_left == 0) {
        find_player(trace);
        return true;
    }
    return is_trace_near();
}

bool Simulation::is_trace_near() const {
    const TraceReading trace = read_trace();
    return trace.state == TraceState::running && trace.time_left <= last_seconds;
}

void Simulation::find_player(const Trace& trace) {
    for (const Task& task : tasks_) {
        if (task.number > 0) {
            new_lines_.push_back(task_line(Key{"task.stopped_too"}, task));
        }
    }
    stop();
    tasks_.clear();
    warn(texts_.get(Key{"trace.found"}, {{.place = "address", .text = trace.computer->address}}));
    connection_.reset();
    const auto open = std::ranges::find(job_.goals, false, &GoalReading::done);
    ending_ = Found{
        .cause = trace.cause.value_or(TraceCause::time),
        .more_noise = trace.speed - first_speed,
        .open_goal = open == job_.goals.end() ? std::string{} : open->text,
    };
}

void Simulation::start_trace(Trace& trace, TraceCause cause) {
    trace.cause = cause;
    warn(texts_.get(Key{"trace.started"}));
}

bool Simulation::make_noise(const Computer& computer) {
    Trace* const trace = trace_of(computer);
    if (trace != nullptr && trace->cause) {
        ++trace->speed;
        return true;
    }
    if (trace != nullptr && connection_ && connection_->computer == &computer) {
        start_trace(*trace, TraceCause::noise);
        return true;
    }
    return false;
}

Simulation::Trace* Simulation::trace_of(const Computer& computer) {
    const auto found = std::ranges::find(traces_, &computer, &Trace::computer);
    return found == traces_.end() ? nullptr : &*found;
}

TraceReading Simulation::read_trace() const {
    const auto trace = std::ranges::find(traces_, last_computer_, &Trace::computer);
    if (trace == traces_.end() || !trace->cause) {
        return {};
    }
    TraceState state = connection_ ? TraceState::running : TraceState::stopped;
    if (trace->way_left == 0) {
        state = TraceState::found;
    }
    // Rounded up, so that a trace that runs never shows 0.
    const std::int64_t time_left = (trace->way_left + trace->speed - 1) / trace->speed;
    const std::int64_t way = trace->length - trace->way_left;
    return {
        .state = state,
        .time_left = std::chrono::milliseconds{time_left},
        .way = static_cast<std::uint32_t>(way * full_way / trace->length),
    };
}

} // namespace no_route_home::sim
